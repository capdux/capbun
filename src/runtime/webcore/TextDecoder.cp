// Source: bun-v1.5.0 src/runtime/webcore/TextDecoder.rs | Eco: bun-only
import {
    default_allocator,
    destroy,
    TrivialNew,
    assert,
    assertWithLocation,
    debugAssert,
    strings,
    JSError,
    jsc,
} from "bun";
import { meta } from "std";
import { TextCodec } from "../../jsc/TextCodec.zig";
const ManagedList = std.array_list.Managed;
const ArrayBuffer = jsc.ArrayBuffer;
const JSGlobalObject = jsc.JSGlobalObject;
const JSUint8Array = jsc.JSUint8Array;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const EncodingLabel = jsc.WebCore.EncodingLabel;
const encoding_mod = jsc.WebCore.encoding;

fn throwAllocationFailed(globalThis: *JSGlobalObject): JSError {
    return globalThis.ERR(.MEMORY_ALLOCATION_FAILED, "Failed to allocate memory", .{}).throw();
}
const Vector16 = meta.Vector(16, u16);
const max_16_ascii: Vector16 = @splat(@as(u16, 127));
type OutputList = ManagedList(u16);
pub type DecodeUTF16Result = [OutputList, bool];
pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

pub struct DerefGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe {
            _.ptr.deref();
        }
    }
}

pub struct Buffered {
    buf: [3]u8 = .{ 0, 0, 0 },
    len: u2 = 0,

    fn slice(): []const u8 {
        return _.buf[0.._.len];
    }
}

@root struct TextDecoder {
    buffered: Buffered = .{},

    lead_byte: u8? = null,
    lead_surrogate: u16? = null,

    ignore_bom: bool = false,
    fatal: bool = false,
    bom_seen: bool = false,
    encoding: EncodingLabel = EncodingLabel.@"UTF-8",
    codec: (*TextCodec)? = null,

    pub const js = jsc.Codegen.JSTextDecoder;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;
    pub const @"new" = TrivialNew(TextDecoder);
    fn finalize(*_) {
        if (c := _.codec) {
            c.deinit();
            _.codec = null;
        }
        destroy(_);
    }

    fn getIgnoreBOM(*_, globalThis: *JSGlobalObject): JSValue {
        * = globalThis;
        return JSValue.jsBoolean(_.ignore_bom);
    }

    fn getFatal(*_, globalThis: *JSGlobalObject): JSValue {
        * = globalThis;
        return JSValue.jsBoolean(_.fatal);
    }

    fn getEncoding(*_, globalThis: *JSGlobalObject): JSValue {
        return ZigString.init(EncodingLabel.getLabel(_.encoding)).toJS(globalThis);
    }

    fn processCodeUnitUTF16(*_, output: *ManagedList(u16), saw_error: *bool, code_unit: u16)! {
        if (lead_surrogate := _.lead_surrogate) {
            _.lead_surrogate = null;
            if (strings.u16IsTrail(code_unit)) {
                output.appendSlice(&.{ lead_surrogate, code_unit })?;
                return;
            }
            output.append(strings.unicode_replacement)?;
            saw_error.* = true;
        }
        if (strings.u16IsLead(code_unit)) {
            _.lead_surrogate = code_unit;
            return;
        }
        if (strings.u16IsTrail(code_unit)) {
            output.append(strings.unicode_replacement)?;
            saw_error.* = true;
            return;
        }
        output.append(code_unit)?;
        return;
    }

    static fn codeUnitFromBytesUTF16(first: u16, second: u16, comptime big_endian: bool): u16 {
        return if (big_endian) (first << 8) | second else first | (second << 8);
    }

    fn decodeUTF16(*_, bytes: []const u8, comptime big_endian: bool, comptime flush: bool): DecodeUTF16Result! {
        const bytes_to_pair = bytes.len + @as(usize, @intFromBool(_.lead_byte != null));
        const capacity = @divFloor(bytes_to_pair + @as(usize, @intFromBool(flush)), 2) + @as(usize, @intFromBool(_.lead_surrogate != null));
        let output = ManagedList(u16).initCapacity(default_allocator, capacity)?;
        errdefer output.deinit();
        let remain = bytes;
        let saw_error = false;
        if (lead_byte := _.lead_byte) {
            if (remain.len > 0) {
                _.lead_byte = null;
                _.processCodeUnitUTF16(
                    &output,
                    &saw_error,
                    codeUnitFromBytesUTF16(@intCast(lead_byte), @intCast(remain[0]), big_endian),
                )?;
                remain = remain[1..];
            }
        }

        let i: usize = 0;
        while (i + 1 < remain.len) {
            _.processCodeUnitUTF16(
                &output,
                &saw_error,
                codeUnitFromBytesUTF16(@intCast(remain[i]), @intCast(remain[i + 1]), big_endian),
            )?;
            i += 2;
        }

        if (remain.len != 0 && i == remain.len - 1) {
            _.lead_byte = remain[i];
        } else {
            assertWithLocation(i == remain.len, @src());
        }

        if (flush) {
            if (_.lead_byte != null || _.lead_surrogate != null) {
                _.lead_byte = null;
                _.lead_surrogate = null;
                output.append(strings.unicode_replacement)?;
                saw_error = true;
                return .{ output, saw_error };
            }
        }

        return .{ output, saw_error };
    }

    fn decode(*_, globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): JSValue ! JSError {
        let arguments = callframe.arguments_old(2).slice();
        let stream = false;
        if (arguments.len > 1 && !arguments[1].isUndefinedOrNull()) {
            if (!arguments[1].isObject()) {
                return globalThis.throwInvalidArgumentTypeValue("options", "object", arguments[1]);
            }
            if (stream_value := arguments[1].fastGet(globalThis, .stream)?) {
                stream = stream_value.toBoolean();
            }
        }

        let input_slice: []const u8 = "";
        let shared_buf = ManagedList(u8).init(default_allocator);
        const _shared_guard = DeinitGuard<@TypeOf(shared_buf)>{ ptr: unsafe { &shared_buf } };
        * = &_shared_guard;
        if (arguments.len > 0 && !arguments[0].isUndefined()) {
            if (array_buffer := arguments[0].asArrayBuffer(globalThis)) {
                const raw_slice = array_buffer.slice();
                if (array_buffer.shared && raw_slice.len > 0) {
                    shared_buf.appendSlice(raw_slice) catch return throwAllocationFailed(globalThis);
                    input_slice = shared_buf.items;
                } else {
                    input_slice = raw_slice;
                }
            } else {
                return globalThis.throwInvalidArguments("TextDecoder.decode expects an ArrayBuffer or TypedArray", .{});
            }
        }

        if (!stream) {
            return _.decodeSlice(globalThis, input_slice, true);
        } else {
            return _.decodeSlice(globalThis, input_slice, false);
        }
    }

    fn decodeWithoutTypeChecks(*_, globalThis: *JSGlobalObject, uint8array: *jsc.JSUint8Array): JSValue ! JSError {
        return _.decodeSlice(globalThis, uint8array.slice(), false);
    }

    fn stripUTF16BOM(*_, buffer_slice: []const u8, comptime b0: u8, comptime b1: u8): []const u8 {
        if (_.ignore_bom || _.bom_seen) return buffer_slice;
        if (lead := _.lead_byte) {
            if (buffer_slice.len > 0) {
                _.bom_seen = true;
                if (lead == b0 && buffer_slice[0] == b1) {
                    _.lead_byte = null;
                    return buffer_slice[1..];
                }
            }
        } else if (buffer_slice.len >= 2) {
            _.bom_seen = true;
            if (buffer_slice[0] == b0 && buffer_slice[1] == b1) return buffer_slice[2..];
        } else if (buffer_slice.len == 1 && buffer_slice[0] != b0) {
            _.bom_seen = true;
        }
        return buffer_slice;
    }

    fn decodeSlice(*_, globalThis: *JSGlobalObject, buffer_slice: []const u8, comptime flush: bool): JSValue ! JSError {
        if (buffer_slice.len > std.math.maxInt(i32)) {
            if (flush) {
                _.buffered.len = 0;
                _.bom_seen = false;
                _.lead_byte = null;
                _.lead_surrogate = null;
            }
            return throwAllocationFailed(globalThis);
        }
        switch (_.encoding) {
            EncodingLabel.latin1 => {
                if (strings.isAllASCII(buffer_slice)) {
                    return encoding_mod.toStringComptime(buffer_slice, globalThis, .latin1);
                }

                let out_length = strings.elementLengthCP1252IntoUTF16(buffer_slice);
                let out_buf = ManagedList(u16).initCapacity(default_allocator, out_length) catch return throwAllocationFailed(globalThis);
                out_buf.items.len = out_length;
                let out = strings.copyCP1252IntoUTF16(out_buf.items, buffer_slice);
                return ZigString.toExternalU16(out_buf.items.ptr, out.written, globalThis);
            },
            EncodingLabel.@"UTF-8" => {
                let input = buffer_slice;
                let joined_buf = ManagedList(u8).init(default_allocator);
                const _joined_guard = DeinitGuard<@TypeOf(joined_buf)>{ ptr: unsafe { &joined_buf } };
                * = &_joined_guard;
                if (_.buffered.len > 0) {
                    if (buffer_slice.len + _.buffered.len > std.math.maxInt(i32)) {
                        if (flush) {
                            _.buffered.len = 0;
                            _.bom_seen = false;
                        }
                        return throwAllocationFailed(globalThis);
                    }
                    joined_buf.ensureTotalCapacityPrecise(buffer_slice.len + _.buffered.len) catch {
                        if (flush) {
                            _.buffered.len = 0;
                            _.bom_seen = false;
                        }
                        return throwAllocationFailed(globalThis);
                    };
                    joined_buf.appendSliceAssumeCapacity(_.buffered.slice());
                    joined_buf.appendSliceAssumeCapacity(buffer_slice);
                    input = joined_buf.items;
                }

                const prev_bom_seen = _.bom_seen;
                if (!_.ignore_bom && !_.bom_seen) {
                    if (strings.hasPrefixComptime(input, "\xef\xbb\xbf")) {
                        input = input[3..];
                        _.bom_seen = true;
                    } else if (input.len >= 3 || (input.len > 0 && !(input[0] == 0xef && (input.len == 1 || input[1] == 0xbb)))) {
                        _.bom_seen = true;
                    }
                }

                let maybe_decode_result = if (_.fatal) {
                    strings.toUTF16AllocMaybeBuffered(default_allocator, input, true, flush) catch e => {
                        if (flush) {
                            _.buffered.len = 0;
                            _.bom_seen = false;
                        } else {
                            _.bom_seen = prev_bom_seen;
                        }
                        if (e == error.InvalidByteSequence) {
                            return globalThis.ERR(.ENCODING_INVALID_ENCODED_DATA, "Invalid byte sequence", .{}).throw();
                        }

                        assert(e == error.OutOfMemory);
                        return throwAllocationFailed(globalThis);
                    }
                } else {
                    strings.toUTF16AllocMaybeBuffered(default_allocator, input, false, flush) catch e => {
                        if (flush) {
                            _.buffered.len = 0;
                            _.bom_seen = false;
                        } else {
                            _.bom_seen = prev_bom_seen;
                        }
                        assert(e == error.OutOfMemory);
                        return throwAllocationFailed(globalThis);
                    }
                };

                if (decode_result := maybe_decode_result) {
                    const decoded = decode_result[0];
                    const leftover = decode_result[1];
                    const leftover_len = decode_result[2];
                    const max_len: usize = @min(jsc.VirtualMachine.string_allocation_limit, std.math.maxInt(i32));
                    if (decoded.len > max_len) {
                        unsafe { default_allocator.free(decoded); }
                        if (flush) {
                            _.buffered.len = 0;
                            _.bom_seen = false;
                        } else {
                            _.bom_seen = prev_bom_seen;
                        }
                        return globalThis.ERR(.STRING_TOO_LONG, "Cannot create a string longer than {d} characters", .{ max_len }).throw();
                    }
                    _.buffered.len = 0;
                    if (!flush) {
                        if (leftover_len != 0) {
                            _.buffered.buf = leftover;
                            _.buffered.len = leftover_len;
                        }
                    } else {
                        _.bom_seen = false;
                    }
                    let bun_str = encoding_mod.createFromUTF16NarrowingLatin1(decoded);
                    return bun_str.transferToJS(globalThis);
                }

                const js_ascii = encoding_mod.toStringComptime(input, globalThis, .latin1) catch e => {
                    if (flush) {
                        _.buffered.len = 0;
                        _.bom_seen = false;
                    } else {
                        _.bom_seen = prev_bom_seen;
                    }
                    return e;
                };
                _.buffered.len = 0;
                if (flush) _.bom_seen = false;
                return js_ascii;
            },

            .@"UTF-16LE" => {
                const prev_bom_seen = _.bom_seen;
                const prev_lead_byte = _.lead_byte;
                const prev_lead_surrogate = _.lead_surrogate;
                const input = _.stripUTF16BOM(buffer_slice, 0xff, 0xfe);

                const res_le = _.decodeUTF16(input, false, flush) catch {
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return throwAllocationFailed(globalThis);
                };
                let decoded = res_le[0];
                const saw_error = res_le[1];

                if (saw_error && _.fatal) {
                    decoded.deinit();
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return globalThis.ERR(.ENCODING_INVALID_ENCODED_DATA, "The encoded data was not valid UTF-16LE data", .{}).throw();
                }

                const max_len_le: usize = @min(jsc.VirtualMachine.string_allocation_limit, std.math.maxInt(i32));
                if (decoded.items.len > max_len_le) {
                    decoded.deinit();
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return globalThis.ERR(.STRING_TOO_LONG, "Cannot create a string longer than {d} characters", .{max_len_le}).throw();
                }

                if (flush) _.bom_seen = false;
                if (decoded.items.len == 0) {
                    decoded.deinit();
                    return ZigString.Empty.toJS(globalThis);
                }

                return ZigString.toExternalU16(decoded.items.ptr, decoded.items.len, globalThis);
            },
            .@"UTF-16BE" => {
                const prev_bom_seen = _.bom_seen;
                const prev_lead_byte = _.lead_byte;
                const prev_lead_surrogate = _.lead_surrogate;
                const input = _.stripUTF16BOM(buffer_slice, 0xfe, 0xff);

                const res_be = _.decodeUTF16(input, true, flush) catch {
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return throwAllocationFailed(globalThis);
                };
                let decoded = res_be[0];
                const saw_error = res_be[1];

                if (saw_error && _.fatal) {
                    decoded.deinit();
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return globalThis.ERR(.ENCODING_INVALID_ENCODED_DATA, "The encoded data was not valid UTF-16BE data", .{}).throw();
                }

                const max_len_be: usize = @min(jsc.VirtualMachine.string_allocation_limit, std.math.maxInt(i32));
                if (decoded.items.len > max_len_be) {
                    decoded.deinit();
                    _.bom_seen = if (flush) false else prev_bom_seen;
                    _.lead_byte = if (flush) null else prev_lead_byte;
                    _.lead_surrogate = if (flush) null else prev_lead_surrogate;
                    return globalThis.ERR(.STRING_TOO_LONG, "Cannot create a string longer than {d} characters", .{max_len_be}).throw();
                }

                if (flush) _.bom_seen = false;
                if (decoded.items.len == 0) {
                    decoded.deinit();
                    return ZigString.Empty.toJS(globalThis);
                }

                return ZigString.toExternalU16(decoded.items.ptr, decoded.items.len, globalThis);
            },

            else => {
                let encoding_name = EncodingLabel.getLabel(_.encoding);

                if (_.codec == null) {
                    const codec_opt = TextCodec.create(encoding_name);
                    if (codec_opt == null) {
                        return ZigString.init("").toJS(globalThis);
                    }
                    _.codec = codec_opt;
                    if (!_.ignore_bom && !_.bom_seen) {
                        _.codec.?.stripBOM();
                    }
                }
                let codec = _.codec.?;

                let result = codec.decode(buffer_slice, flush, _.fatal);
                const result_guard = DerefGuard<@TypeOf(result.result)>{ ptr: unsafe { &result.result } };
                * = &result_guard;

                if (result.result.tag == .Dead) {
                    if (flush) {
                        codec.deinit();
                        _.codec = null;
                        _.bom_seen = false;
                    }
                    return throwAllocationFailed(globalThis);
                }

                if (result.sawError && _.fatal) {
                    codec.deinit();
                    _.codec = null;
                    _.bom_seen = false;
                    return globalThis.ERR(.ENCODING_INVALID_ENCODED_DATA, "The encoded data was not valid for encoding {s}", .{encoding_name}).throw();
                }

                const max_len_legacy: usize = @min(jsc.VirtualMachine.string_allocation_limit, std.math.maxInt(i32));
                if (result.result.length() > max_len_legacy) {
                    if (flush) {
                        codec.deinit();
                        _.codec = null;
                        _.bom_seen = false;
                    }
                    return globalThis.ERR(.STRING_TOO_LONG, "Cannot create a string longer than {d} characters", .{max_len_legacy}).throw();
                }

                if (flush) {
                    codec.deinit();
                    _.codec = null;
                    _.bom_seen = false;
                } else {
                    _.bom_seen = true;
                }

                return result.result.toJS(globalThis);
            },
        }
    }

    static fn constructor(globalThis: *JSGlobalObject, callframe: *jsc.CallFrame): (*TextDecoder) ! JSError {
        const args = callframe.argumentsAsArray(2);
        const encoding_value = args[0];
        const options_value = args[1];

        let decoder = TextDecoder{};

        if (!options_value.isUndefinedOrNull()) {
            if (!options_value.isObject()) {
                return globalThis.throwInvalidArgumentTypeValue("options", "object", options_value);
            }

            if (fatal := options_value.get(globalThis, "fatal")?) {
                decoder.fatal = fatal.toBoolean();
            }

            if (ignoreBOM := options_value.get(globalThis, "ignoreBOM")?) {
                decoder.ignore_bom = ignoreBOM.toBoolean();
            }
        }

        if (encoding_value.isUndefined()) {
            decoder.encoding = EncodingLabel.@"UTF-8";
        } else {
            let str = encoding_value.toSlice(globalThis, default_allocator)?;
            const str_guard = DeinitGuard<@TypeOf(str)>{ ptr: unsafe { &str } };
            * = &str_guard;

            if (label := EncodingLabel.which(str.slice())) {
                if (label == .replacement) {
                    return globalThis.ERR(.ENCODING_NOT_SUPPORTED, "Unsupported encoding label \"{s}\"", .{str.slice()}).throw();
                }
                decoder.encoding = label;
            } else {
                return globalThis.ERR(.ENCODING_NOT_SUPPORTED, "Unsupported encoding label \"{s}\"", .{str.slice()}).throw();
            }
        }

        return TextDecoder.@"new"(decoder);
    }
}
