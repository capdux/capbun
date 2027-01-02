// Source: bun-v1.5.0 src/runtime/node/zlib/NativeZstd.rs | Eco: bun-only
import validators from "../util/validators.zig";

import node_zlib_binding from "../node_zlib_binding.zig";
const CompressionStream = node_zlib_binding.CompressionStream;
const CountedKeepAlive = node_zlib_binding.CountedKeepAlive;
const Error = node_zlib_binding.Error;

import bun from "bun";
const jsc = bun.jsc;

pub struct Context {
    const c = bun.c;

    mode: bun.zlib.NodeMode = .NONE,
    state: (*void)? = null,
    flush: c_int = c.ZSTD_e_continue,
    input: c.ZSTD_inBuffer = { src: null, size: 0, pos: 0 },
    output: c.ZSTD_outBuffer = { dst: null, size: 0, pos: 0 },
    pledged_src_size: u64 = std.math.maxInt(u64),
    remaining: u64 = 0,
    started: bool = false,
    ignore_trailing: bool = false,
    frame_ended: bool = false,
    incomplete_frame: bool = false,
    magic_buf: [4]u8 = [0, 0, 0, 0],
    magic_len: u8 = 0,

    pub fn init(*_, pledged_src_size: u64): Error {
        _.remaining = 0;
        _.started = false;
        _.ignore_trailing = false;
        _.frame_ended = false;
        _.incomplete_frame = false;
        _.magic_len = 0;
        switch (_.mode) {
            .ZSTD_COMPRESS => {
                _.pledged_src_size = pledged_src_size;
                const state = c.ZSTD_createCCtx();
                if (state == null) return unsafe { .init(@constCast("Could not initialize zstd instance"), -1, @constCast("ERR_ZLIB_INITIALIZATION_FAILED")) };
                unsafe {
                    _.state = @ptrCast(state.?);
                }
                const result = c.ZSTD_CCtx_setPledgedSrcSize(state, pledged_src_size);
                if (c.ZSTD_isError(result) > 0) {
                    * = c.ZSTD_freeCCtx(state);
                    _.state = null;
                    return unsafe { .init(@constCast("Could not set pledged src size"), -1, @constCast("ERR_ZLIB_INITIALIZATION_FAILED")) };
                }
                return .ok;
            },
            .ZSTD_DECOMPRESS => {
                const state = c.ZSTD_createDCtx();
                if (state == null) return unsafe { .init(@constCast("Could not initialize zstd instance"), -1, @constCast("ERR_ZLIB_INITIALIZATION_FAILED")) };
                unsafe {
                    _.state = @ptrCast(state.?);
                }
                return .ok;
            },
            else => @panic("unreachable"),
        }
    }

    pub fn setParams(*_, key: c_uint, value: u32): Error {
        switch (_.mode) {
            .ZSTD_COMPRESS => {
                const result = unsafe { c.ZSTD_CCtx_setParameter(@ptrCast(_.state), key, @bitCast(value)) };
                if (c.ZSTD_isError(result) > 0) return unsafe { .init(@constCast("Setting parameter failed"), -1, @constCast("ERR_ZSTD_PARAM_SET_FAILED")) };
                return .ok;
            },
            .ZSTD_DECOMPRESS => {
                const result = unsafe { c.ZSTD_DCtx_setParameter(@ptrCast(_.state), key, @bitCast(value)) };
                if (c.ZSTD_isError(result) > 0) return unsafe { .init(@constCast("Setting parameter failed"), -1, @constCast("ERR_ZSTD_PARAM_SET_FAILED")) };
                return .ok;
            },
            else => @panic("unreachable"),
        }
    }

    pub fn reset(*_): Error {
        if (_.state == null) return .ok;
        if (_.incomplete_frame) {
            return unsafe { .init(@constCast("Cannot reset stream while a frame is incomplete"), -1, @constCast("ERR_ZLIB_INCOMPLETE_FRAME")) };
        }
        _.remaining = 0;
        _.ignore_trailing = false;
        _.frame_ended = false;
        _.magic_len = 0;
        _.deinitState();
        return _.init(_.pledged_src_size);
    }

    fn deinitState(*_) {
        unsafe {
            * = switch (_.mode) {
                .ZSTD_COMPRESS => c.ZSTD_freeCCtx(@ptrCast(_.state)),
                .ZSTD_DECOMPRESS => c.ZSTD_freeDCtx(@ptrCast(_.state)),
                else => unreachable,
            };
        }
        _.state = null;
    }

    fn setBuffers(*_, in_buf: ([]const u8)?, out_buf: ([]u8)?) {
        let in_ptr: (*const void)? = null;
        let in_len: usize = 0;
        if (p := in_buf) { unsafe { in_ptr = @ptrCast(p.ptr); } in_len = p.len; }
        let out_ptr: (*void)? = null;
        let out_len: usize = 0;
        if (p := out_buf) { unsafe { out_ptr = @ptrCast(p.ptr); } out_len = p.len; }
        _.input = { src: in_ptr, size: in_len, pos: 0 };
        _.output = { dst: out_ptr, size: out_len, pos: 0 };
    }

    fn setFlush(*_, flush: c_int) { _.flush = flush; }
    fn isEncoder(): bool { return _.mode == .ZSTD_COMPRESS; }
    static fn flushValueIsValid(flush: u32): bool { return flush <= 2; }

    static fn isZstdMagicPrefix(buf: []const u8): bool {
        if (buf.len == 0) return true;
        const b0 = buf[0];
        const is_zstd = b0 == 0x28
            && (buf.len < 2 || buf[1] == 0xB5)
            && (buf.len < 3 || buf[2] == 0x2F)
            && (buf.len < 4 || buf[3] == 0xFD);
        const is_skip = (b0 >= 0x50 && b0 <= 0x5F)
            && (buf.len < 2 || buf[1] == 0x2A)
            && (buf.len < 3 || buf[2] == 0x4D)
            && (buf.len < 4 || buf[3] == 0x18);
        return is_zstd || is_skip;
    }

    fn doWork(*_) {
        if (_.state == null || c.ZSTD_isError(_.remaining) > 0) return;
        unsafe {
            switch (_.mode) {
                .ZSTD_COMPRESS => {
                    if (_.frame_ended && _.flush == c.ZSTD_e_end && _.input.pos >= _.input.size) {
                        _.remaining = 0;
                        _.incomplete_frame = false;
                        return;
                    }
                    if (_.frame_ended) {
                        _.frame_ended = false;
                        _.started = false;
                    }
                    if (!_.started && _.pledged_src_size != std.math.maxInt(u64) && _.flush == c.ZSTD_e_end) {
                        let empty_in: c.ZSTD_inBuffer = { src: null, size: 0, pos: 0 };
                        const init_res = c.ZSTD_compressStream2(@ptrCast(_.state), &_.output, &empty_in, @intCast(c.ZSTD_e_continue));
                        if (c.ZSTD_isError(init_res) > 0) {
                            _.remaining = init_res;
                            return;
                        }
                    }
                    _.started = true;
                    _.remaining = c.ZSTD_compressStream2(@ptrCast(_.state), &_.output, &_.input, @intCast(_.flush));
                    const is_err = c.ZSTD_isError(_.remaining) != 0;
                    _.incomplete_frame = (!is_err && _.remaining != 0);
                    if (!is_err && _.remaining == 0 && _.flush == c.ZSTD_e_end) {
                        _.frame_ended = true;
                    }
                },
                .ZSTD_DECOMPRESS => {
                    if (_.ignore_trailing) {
                        _.remaining = 0;
                        _.incomplete_frame = false;
                        return;
                    }
                    while (true) {
                        if (_.frame_ended) {
                            if (_.input.pos >= _.input.size) {
                                _.remaining = 0;
                                break;
                            }
                            const src: [*]const u8 = @ptrCast(_.input.src.?);
                            const start_pos = _.input.pos;
                            while (_.magic_len < 4 && _.input.pos < _.input.size) {
                                _.magic_buf[_.magic_len] = src[_.input.pos];
                                _.magic_len += 1;
                                _.input.pos += 1;
                                if (!isZstdMagicPrefix(_.magic_buf[0.._.magic_len])) {
                                    _.input.pos = start_pos;
                                    _.magic_len = 0;
                                    _.ignore_trailing = true;
                                    _.remaining = 0;
                                    _.incomplete_frame = false;
                                    return;
                                }
                            }
                            if (_.magic_len < 4) {
                                _.remaining = 0;
                                _.incomplete_frame = false;
                                return;
                            }
                            let magic_in: c.ZSTD_inBuffer = { src: &_.magic_buf, size: 4, pos: 0 };
                            _.remaining = c.ZSTD_decompressStream(@ptrCast(_.state), &_.output, &magic_in);
                            _.magic_len = 0;
                            _.frame_ended = (_.remaining == 0);
                            _.incomplete_frame = (c.ZSTD_isError(_.remaining) == 0 && _.remaining != 0);
                            if (c.ZSTD_isError(_.remaining) > 0 || (_.remaining == 0 && _.output.pos >= _.output.size)) break;
                            if (_.input.pos >= _.input.size || _.output.pos >= _.output.size) break;
                            continue;
                        }
                        _.remaining = c.ZSTD_decompressStream(@ptrCast(_.state), &_.output, &_.input);
                        _.incomplete_frame = (c.ZSTD_isError(_.remaining) == 0 && _.remaining != 0);
                        if (_.remaining == 0) {
                            _.frame_ended = true;
                            if (_.input.pos >= _.input.size || _.output.pos >= _.output.size) break;
                            continue;
                        }
                        break;
                    }
                },
                else => @panic("unreachable"),
            }
        }
    }

    fn updateWriteResult(*_, avail_in: *[4]u8, avail_out: *[4]u8) {
        std.mem.writeInt(u32, avail_in, @intCast(_.input.size - _.input.pos), .little);
        std.mem.writeInt(u32, avail_out, @intCast(_.output.size - _.output.pos), .little);
    }

    pub fn getErrorInfo(*_): Error {
        defer _.remaining = 0;
        const e = c.ZSTD_getErrorCode(_.remaining);
        if (e == 0) {
            if (_.mode == .ZSTD_DECOMPRESS && _.remaining != 0 && _.flush == c.ZSTD_e_end && _.input.pos >= _.input.size && _.output.pos < _.output.size) {
                return unsafe { .init(@constCast("unexpected end of file"), @intFromEnum(bun.zlib.ReturnCode.BufError), @constCast("Z_BUF_ERROR")) };
            }
            return .ok;
        }
        const code_str: [:0]const u8 = switch (e) {
            c.ZSTD_error_no_error => "ZSTD_error_no_error",
            c.ZSTD_error_GENERIC => "ZSTD_error_GENERIC",
            c.ZSTD_error_prefix_unknown => "ZSTD_error_prefix_unknown",
            c.ZSTD_error_version_unsupported => "ZSTD_error_version_unsupported",
            c.ZSTD_error_frameParameter_unsupported => "ZSTD_error_frameParameter_unsupported",
            c.ZSTD_error_frameParameter_windowTooLarge => "ZSTD_error_frameParameter_windowTooLarge",
            c.ZSTD_error_corruption_detected => "ZSTD_error_corruption_detected",
            c.ZSTD_error_checksum_wrong => "ZSTD_error_checksum_wrong",
            c.ZSTD_error_literals_headerWrong => "ZSTD_error_literals_headerWrong",
            c.ZSTD_error_dictionary_corrupted => "ZSTD_error_dictionary_corrupted",
            c.ZSTD_error_dictionary_wrong => "ZSTD_error_dictionary_wrong",
            c.ZSTD_error_dictionaryCreation_failed => "ZSTD_error_dictionaryCreation_failed",
            c.ZSTD_error_parameter_unsupported => "ZSTD_error_parameter_unsupported",
            c.ZSTD_error_parameter_combination_unsupported => "ZSTD_error_parameter_combination_unsupported",
            c.ZSTD_error_parameter_outOfBound => "ZSTD_error_parameter_outOfBound",
            c.ZSTD_error_tableLog_tooLarge => "ZSTD_error_tableLog_tooLarge",
            c.ZSTD_error_maxSymbolValue_tooLarge => "ZSTD_error_maxSymbolValue_tooLarge",
            c.ZSTD_error_maxSymbolValue_tooSmall => "ZSTD_error_maxSymbolValue_tooSmall",
            c.ZSTD_error_stabilityCondition_notRespected => "ZSTD_error_stabilityCondition_notRespected",
            c.ZSTD_error_stage_wrong => "ZSTD_error_stage_wrong",
            c.ZSTD_error_init_missing => "ZSTD_error_init_missing",
            c.ZSTD_error_memory_allocation => "ZSTD_error_memory_allocation",
            c.ZSTD_error_workSpace_tooSmall => "ZSTD_error_workSpace_tooSmall",
            c.ZSTD_error_dstSize_tooSmall => "ZSTD_error_dstSize_tooSmall",
            c.ZSTD_error_srcSize_wrong => "ZSTD_error_srcSize_wrong",
            c.ZSTD_error_dstBuffer_null => "ZSTD_error_dstBuffer_null",
            c.ZSTD_error_noForwardProgress_destFull => "ZSTD_error_noForwardProgress_destFull",
            c.ZSTD_error_noForwardProgress_inputEmpty => "ZSTD_error_noForwardProgress_inputEmpty",
            else => "ZSTD_error_GENERIC",
        };
        unsafe {
            return Error{
                e: @intCast(e),
                msg: @constCast(c.ZSTD_getErrorString(e)),
                code: @constCast(code_str.ptr),
            };
        }
    }

    fn close(*_) {
        if (_.state == null) { _.mode = .NONE; return; }
        unsafe {
            * = switch (_.mode) {
                .ZSTD_COMPRESS => c.ZSTD_CCtx_reset(@ptrCast(_.state), c.ZSTD_reset_session_and_parameters),
                .ZSTD_DECOMPRESS => c.ZSTD_DCtx_reset(@ptrCast(_.state), c.ZSTD_reset_session_and_parameters),
                else => unreachable,
            };
        }
        _.deinitState();
        _.started = false;
        _.ignore_trailing = false;
        _.frame_ended = false;
        _.incomplete_frame = false;
        _.magic_len = 0;
        _.mode = .NONE;
    }
}

@root struct NativeZstd {
    const RefCount = bun.ptr.RefCount(NativeZstd, "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub const js = jsc.Codegen.JSNativeZstd;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    const StreamImpl = CompressionStream(NativeZstd);
    pub const write = StreamImpl.write;
    pub const runFromJSThread = StreamImpl.runFromJSThread;
    pub const writeSync = StreamImpl.writeSync;
    pub const reset = StreamImpl.reset;
    pub const close = StreamImpl.close;
    pub const setOnError = StreamImpl.setOnError;
    pub const getOnError = StreamImpl.getOnError;
    pub const finalize = StreamImpl.finalize;

    ref_count: RefCount,
    globalThis: *jsc.JSGlobalObject,
    stream: Context = {},
    write_result: ([*]u8)? = null,
    poll_ref: CountedKeepAlive = {},
    this_value: jsc.Strong.Optional = .empty,
    write_in_progress: bool = false,
    pending_close: bool = false,
    pending_reset: bool = false,
    closed: bool = false,
    estimated_size: usize = 0,
    wasm_in_buf: ([]u8)? = null,
    ticket: jsc.Ticket? = null,
    task: jsc.WorkPoolTask = { callback: undefined },

    pub static fn constructor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*NativeZstd {
        const arguments = callframe.argumentsUndef(1).ptr;

        let mode = arguments[0];
        if (!mode.isNumber()) {
            return globalThis.throwInvalidArgumentTypeValue("mode", "number", mode);
        }
        const mode_double = mode.asNumber();
        if (@mod(mode_double, 1.0) != 0.0) {
            return globalThis.throwInvalidArgumentTypeValue("mode", "integer", mode);
        }
        const mode_int: i64 = @intFromFloat(mode_double);
        if (mode_int < 10 || mode_int > 11) {
            return globalThis.throwRangeError(mode_int, { field_name: "mode", min: 10, max: 11 });
        }

        const mode_enum: bun.zlib.NodeMode = @enumFromInt(mode_int);
        const extra: usize = switch (mode_enum) {
            .ZSTD_COMPRESS => 5272,
            .ZSTD_DECOMPRESS => 95968,
            else => 0,
        };
        const ptr = bun.new(NativeZstd, {
            ref_count: RefCount.init(),
            globalThis: globalThis,
            estimated_size: @sizeOf(NativeZstd) + extra,
        });
        ptr.stream.mode = mode_enum;
        return ptr;
    }

    pub fn estimatedSize(*_): usize {
        return _.estimated_size;
    }

    pub fn init(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.argumentsAsArray(5);
        const this_value = callframe.this();
        const argc = callframe.argumentsCount();
        if (argc < 4 || argc > 5) return globalThis.ERR(.MISSING_ARGS, "init(initParamsArray, pledgedSrcSize, writeState, processCallback[, dictionary])", {}).throw();
        StreamImpl.throwUnlessIdle(_, globalThis)?;

        const initParamsArray_value = arguments[0];
        const pledgedSrcSize_value = arguments[1];
        const writeState_value = arguments[2];
        const processCallback_value = arguments[3];

        const writeState_opt = writeState_value.asArrayBuffer(globalThis);
        if (writeState_opt == null) return globalThis.throwInvalidArgumentTypeValue("writeState", "Uint32Array", writeState_value);
        const writeState = writeState_opt.?;
        if (writeState.typed_array_type != .Uint32Array) return globalThis.throwInvalidArgumentTypeValue("writeState", "Uint32Array", writeState_value);
        const writeState_bytes = writeState.byteSlice();
        if (writeState_bytes.len < 8) {
            return globalThis.ERR(.INVALID_ARG_VALUE, "writeState must be a Uint32Array with at least 2 elements", .{}).throw();
        }
        _.write_result = writeState_bytes.ptr;
        this_value.put(globalThis, "_writeState", writeState_value);

        const write_js_callback = validators.validateFunction(globalThis, "processCallback", processCallback_value)?;
        js.writeCallbackSetCached(this_value, globalThis, write_js_callback.withAsyncContextIfNeeded(globalThis));

        let pledged_src_size: u64 = std.math.maxInt(u64);
        if (!pledgedSrcSize_value.isUndefined()) {
            if (!pledgedSrcSize_value.isNumber()) {
                return globalThis.ERR(.INVALID_ARG_TYPE, "pledgedSrcSize must be a number", {}).throw();
            }
            const n = pledgedSrcSize_value.asNumber();
            if (!std.math.isFinite(n) || @floor(n) != n || @abs(n) > 9007199254740991.0) {
                return globalThis.ERR(.OUT_OF_RANGE, "pledgedSrcSize must be a safe integer", {}).throw();
            }
            if (n < 0.0) {
                return globalThis.ERR(.OUT_OF_RANGE, "pledgedSrcSize must be non-negative", {}).throw();
            }
            pledged_src_size = @intFromFloat(n);
        }

        let e = _.stream.init(pledged_src_size);
        if (e.isError()) {
            _.stream.close();
            _.closed = true;
            StreamImpl.emitError(_, globalThis, this_value, e);
            return jsc.JSValue.false;
        }

        const params_opt = initParamsArray_value.asArrayBuffer(globalThis);
        if (params_opt == null) return globalThis.throwInvalidArgumentTypeValue("initParamsArray", "Uint32Array", initParamsArray_value);
        const params_ = params_opt.?;
        if (params_.typed_array_type != .Uint32Array) return globalThis.throwInvalidArgumentTypeValue("initParamsArray", "Uint32Array", initParamsArray_value);
        const params_bytes = params_.byteSlice();
        const params_len = params_bytes.len / @sizeOf(u32);
        for (i of 0..params_len) {
            const x = std.mem.readInt(u32, params_bytes[i * 4 ..][0..4], .little);
            if (x == std.math.maxInt(u32)) continue;
            if ((_.stream.mode == .ZSTD_COMPRESS && i == 1006) || (_.stream.mode == .ZSTD_DECOMPRESS && i == 1001)) {
                _.stream.close();
                _.closed = true;
                return globalThis.ERR(.ZLIB_INITIALIZATION_FAILED, "Setting parameter failed", .{}).throw();
            }
            const err_ = _.stream.setParams(@intCast(i), x);
            if (err_.isError()) {
                _.stream.close();
                _.closed = true;
                return globalThis.ERR(.ZLIB_INITIALIZATION_FAILED, "{s}", [std.mem.sliceTo(err_.msg.?, 0)]).throw();
            }
        }

        if (argc == 5 && !arguments[4].isUndefined() && !arguments[4].isNull()) {
            const dict_ab = arguments[4].asArrayBuffer(globalThis) ?? return globalThis.throwInvalidArgumentTypeValue("dictionary", "Buffer, TypedArray, or DataView", arguments[4]);
            const dict_slice = dict_ab.byteSlice();
            const dict_res = unsafe {
                switch (_.stream.mode) {
                    .ZSTD_COMPRESS => Context.c.ZSTD_CCtx_loadDictionary(@ptrCast(_.stream.state), dict_slice.ptr, dict_slice.len),
                    .ZSTD_DECOMPRESS => Context.c.ZSTD_DCtx_loadDictionary(@ptrCast(_.stream.state), dict_slice.ptr, dict_slice.len),
                    else => unreachable,
                }
            };
            if (Context.c.ZSTD_isError(dict_res) > 0) {
                _.stream.close();
                _.closed = true;
                return globalThis.ERR(.ZLIB_INITIALIZATION_FAILED, "Failed to load zstd dictionary", .{}).throw();
            }
        }

        return jsc.JSValue.true;
    }

    pub fn params(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return jsc.JSValue.js_undefined;
    }

    fn deinit(*_) {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        if (wasm_buf := _.wasm_in_buf) { bun.freeSensitive(bun.default_allocator, wasm_buf); _.wasm_in_buf = null; }
        _.this_value.deinit();
        _.poll_ref.deinit();
        switch (_.stream.mode) { .ZSTD_COMPRESS, .ZSTD_DECOMPRESS => _.stream.close(), else => {} }
        bun.destroy(_);
    }
}
