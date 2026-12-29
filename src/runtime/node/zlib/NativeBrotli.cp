// Source: bun-v1.5.0 src/runtime/node/zlib/NativeBrotli.rs | Eco: bun-only
import validators from "../util/validators.zig";

import node_zlib_binding from "../node_zlib_binding.zig";
const CompressionStream = node_zlib_binding.CompressionStream;
const CountedKeepAlive = node_zlib_binding.CountedKeepAlive;
const Error = node_zlib_binding.Error;

import bun from "bun";
const jsc = bun.jsc;

pub @c union BrotliResult {
    e: c_int,
    d: bun.brotli.c.BrotliDecoderResult,
}

pub struct Context {
    const c = bun.brotli.c;
    const Op = bun.brotli.c.BrotliEncoder.Operation;

    mode: bun.zlib.NodeMode = .NONE,
    state: (*void)? = null,

    next_in: ([*]const u8)? = null,
    next_out: ([*]u8)? = null,
    avail_in: usize = 0,
    avail_out: usize = 0,

    flush: Op = .process,

    last_result: BrotliResult = std.mem.zeroes(BrotliResult),
    error_: c.BrotliDecoderErrorCode2 = .NO_ERROR,
    dict: ([]u8)? = null,
    prepared_dict: (*c.BrotliEncoderPreparedDictionary)? = null,

    fn init(*_): Error {
        switch (_.mode) {
            .BROTLI_ENCODE => {
                const alloc = &bun.brotli.BrotliAllocator.alloc;
                const free = &bun.brotli.BrotliAllocator.free;
                const state = c.BrotliEncoderCreateInstance(alloc, free, null);
                if (state == null) {
                    return unsafe { Error.init(@constCast("Could not initialize Brotli instance"), -1, @constCast("ERR_ZLIB_INITIALIZATION_FAILED")) };
                }
                _.state = unsafe { @ptrCast(state.?) };
                return Error.ok;
            },
            .BROTLI_DECODE => {
                const alloc = &bun.brotli.BrotliAllocator.alloc;
                const free = &bun.brotli.BrotliAllocator.free;
                const state = c.BrotliDecoderCreateInstance(alloc, free, null);
                if (state == null) {
                    return unsafe { Error.init(@constCast("Could not initialize Brotli instance"), -1, @constCast("ERR_ZLIB_INITIALIZATION_FAILED")) };
                }
                _.state = unsafe { @ptrCast(state.?) };
                return Error.ok;
            },
            else => unreachable,
        }
    }

    fn setParams(*_, key: c_uint, value: u32): Error {
        switch (_.mode) {
            .BROTLI_ENCODE => {
                if (unsafe { c.BrotliEncoderSetParameter(@ptrCast(_.state), key, value) } == 0) {
                    return unsafe { Error.init(@constCast("Setting parameter failed"), -1, @constCast("ERR_BROTLI_PARAM_SET_FAILED")) };
                }
                return Error.ok;
            },
            .BROTLI_DECODE => {
                if (unsafe { c.BrotliDecoderSetParameter(@ptrCast(_.state), key, value) } == 0) {
                    return unsafe { Error.init(@constCast("Setting parameter failed"), -1, @constCast("ERR_BROTLI_PARAM_SET_FAILED")) };
                }
                return Error.ok;
            },
            else => unreachable,
        }
    }

    fn reset(*_): Error {
        if (_.state != null) {
            _.deinitState();
        }
        _.error_ = .NO_ERROR;
        const e = _.init();
        if (!e.isError()) {
            if (_.mode == .BROTLI_DECODE) {
                if (buf := _.dict) {
                    if (unsafe { c.BrotliDecoderAttachDictionary(@ptrCast(_.state), @intCast(c.BROTLI_SHARED_DICTIONARY_RAW), buf.len, buf.ptr) } == 0) {
                        return unsafe { Error.init(@constCast("Failed to attach brotli dictionary"), -1, @constCast("ERR_ZLIB_DICTIONARY_LOAD_FAILED")) };
                    }
                }
            } else if (_.mode == .BROTLI_ENCODE) {
                if (pd := _.prepared_dict) {
                    if (unsafe { c.BrotliEncoderAttachPreparedDictionary(@ptrCast(_.state), pd) } == 0) {
                        return unsafe { Error.init(@constCast("Failed to attach brotli dictionary"), -1, @constCast("ERR_ZLIB_DICTIONARY_LOAD_FAILED")) };
                    }
                }
            }
        }
        return e;
    }

    fn deinitState(*_) {
        switch (_.mode) {
            .BROTLI_ENCODE => unsafe { c.BrotliEncoderDestroyInstance(@ptrCast(_.state)); },
            .BROTLI_DECODE => unsafe { c.BrotliDecoderDestroyInstance(@ptrCast(_.state)); },
            else => unreachable,
        }
        _.state = null;
    }

    fn setBuffers(*_, in_buf: ([]const u8)?, out_buf: ([]u8)?) {
        let next_in: ([*]const u8)? = null;
        let avail_in: usize = 0;
        if (p := in_buf) {
            next_in = p.ptr;
            avail_in = p.len;
        }
        let next_out: ([*]u8)? = null;
        let avail_out: usize = 0;
        if (p := out_buf) {
            next_out = p.ptr;
            avail_out = p.len;
        }
        _.next_in = next_in;
        _.next_out = next_out;
        _.avail_in = avail_in;
        _.avail_out = avail_out;
    }

    fn setFlush(*_, flush: c_int) { _.flush = @enumFromInt(flush); }
    fn isEncoder(): bool { return _.mode == .BROTLI_ENCODE; }
    static fn flushValueIsValid(flush: u32): bool { return flush <= 3; }

    fn doWork(*_) {
        if (_.state == null) {
            return;
        }
        switch (_.mode) {
            .BROTLI_ENCODE => {
                let next_in = _.next_in;
                _.last_result.e = unsafe { c.BrotliEncoderCompressStream(@ptrCast(_.state), _.flush, &_.avail_in, &next_in, &_.avail_out, &_.next_out, null) };
                while (_.last_result.e != 0 && _.flush == .finish && _.avail_in == 0 && _.avail_out > 0 && unsafe { c.BrotliEncoderIsFinished(@ptrCast(_.state)) } == 0) {
                    _.last_result.e = unsafe { c.BrotliEncoderCompressStream(@ptrCast(_.state), _.flush, &_.avail_in, &next_in, &_.avail_out, &_.next_out, null) };
                }
                if (base := _.next_in) {
                    if (cur := next_in) {
                        unsafe {
                            _.next_in.? += @intFromPtr(cur) - @intFromPtr(base);
                        }
                    }
                }
            },
            .BROTLI_DECODE => {
                let next_in = _.next_in;
                _.last_result.d = unsafe { c.BrotliDecoderDecompressStream(@ptrCast(_.state), &_.avail_in, &next_in, &_.avail_out, &_.next_out, null) };
                if (base := _.next_in) {
                    if (cur := next_in) {
                        unsafe {
                            _.next_in.? += @intFromPtr(cur) - @intFromPtr(base);
                        }
                    }
                }
                if (_.last_result.d == .err) {
                    _.error_ = unsafe { c.BrotliDecoderGetErrorCode(@ptrCast(_.state)) };
                }
            },
            else => unreachable,
        }
    }

    fn updateWriteResult(*_, avail_in: *u32, avail_out: *u32) {
        avail_in.* = @intCast(_.avail_in);
        avail_out.* = @intCast(_.avail_out);
    }

    fn getErrorInfo(*_): Error {
        switch (_.mode) {
            .BROTLI_ENCODE => {
                if (_.last_result.e == 0) {
                    return unsafe { Error.init(@constCast("Compression failed"), -1, @constCast("ERR_BROTLI_COMPRESSION_FAILED")) };
                }
                return Error.ok;
            },
            .BROTLI_DECODE => {
                if (_.error_ != .NO_ERROR) {
                    return unsafe { Error.init(@constCast("Decompression failed"), @intFromEnum(_.error_), @constCast(code_for_error(_.error_).ptr)) };
                } else if (_.flush == .finish && _.last_result.d == .needs_more_input) {
                    return unsafe { Error.init(@constCast("unexpected end of file"), @intFromEnum(bun.zlib.ReturnCode.BufError), @constCast("Z_BUF_ERROR")) };
                }
                return Error.ok;
            },
            else => unreachable,
        }
    }

    fn close(*_) {
        if (_.state != null) {
            _.deinitState();
        }
        if (pd := _.prepared_dict) {
            unsafe { c.BrotliEncoderDestroyPreparedDictionary(pd); }
            _.prepared_dict = null;
        }
        if (buf := _.dict) {
            bun.default_allocator.free(buf);
            _.dict = null;
        }
        _.mode = .NONE;
    }

    fn code_for_error(err_code: c.BrotliDecoderErrorCode2): [:0]const u8 {
        const E = c.BrotliDecoderErrorCode2;
        const names = comptime std.meta.fieldNames(E);
        const values = comptime std.enums.values(E);
        inline for (i of 0..names.len) {
            if (err_code == values[i]) {
                return comptime std.fmt.comptimePrint("ERR__{s}", [names[i]]);
            }
        }
        unreachable;
    }
}

@root struct NativeBrotli {
    const RefCount = bun.ptr.RefCount(NativeBrotli, "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub const js = jsc.Codegen.JSNativeBrotli;
    pub const toJS = js.toJS;
    pub const fromJS = js.fromJS;
    pub const fromJSDirect = js.fromJSDirect;

    const StreamImpl = CompressionStream(NativeBrotli);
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
    estimated_size: usize = @sizeOf(NativeBrotli),
    stream: Context = {},
    write_result: ([*]u32)? = null,
    poll_ref: CountedKeepAlive = {},
    this_value: jsc.Strong.Optional = .empty,
    write_in_progress: bool = false,
    pending_close: bool = false,
    pending_reset: bool = false,
    closed: bool = false,
    wasm_in_buf: ([]u8)? = null,
    ticket: jsc.Ticket? = null,
    task: jsc.WorkPoolTask = { callback: undefined },

    static fn constructor(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!*NativeBrotli {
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
        if (mode_int < 8 || mode_int > 9) {
            return globalThis.throwRangeError(mode_int, { field_name: "mode", min: 8, max: 9 });
        }

        const mode_enum: bun.zlib.NodeMode = @enumFromInt(mode_int);
        const extra: usize = switch (mode_enum) {
            .BROTLI_ENCODE => 5143,
            .BROTLI_DECODE => 855,
            else => 0,
        };
        const ptr = bun.new(NativeBrotli, {
            ref_count: RefCount.init(),
            globalThis: globalThis,
            estimated_size: @sizeOf(NativeBrotli) + extra,
        });
        ptr.stream.mode = mode_enum;
        return ptr;
    }

    fn estimatedSize(*_): usize {
        return _.estimated_size;
    }

    fn init(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        const arguments = callframe.argumentsUndef(4).slice();
        const this_value = callframe.this();
        if (arguments.len < 3 || arguments.len > 4) {
            return globalThis.ERR(.MISSING_ARGS, "init(params, writeResult, writeCallback[, dictionary])", {}).throw();
        }
        StreamImpl.throwUnlessIdle(_, globalThis)?;

        const writeResult_value = arguments[1];
        const writeResult_ab = writeResult_value.asArrayBuffer(globalThis) ?? return globalThis.throwInvalidArgumentTypeValue("writeResult", "Uint32Array", writeResult_value);
        if (writeResult_ab.typed_array_type != .Uint32Array) {
            return globalThis.throwInvalidArgumentTypeValue("writeResult", "Uint32Array", writeResult_value);
        }
        const writeResult_slice = writeResult_ab.asU32();
        if (writeResult_slice.len < 2) {
            return globalThis.ERR(.INVALID_ARG_VALUE, "writeResult must be a Uint32Array with at least 2 elements", .{}).throw();
        }
        const writeResult = writeResult_slice.ptr;
        const writeCallback = validators.validateFunction(globalThis, "writeCallback", arguments[2])?;

        const params_value = arguments[0];
        const params_ab = params_value.asArrayBuffer(globalThis) ?? return globalThis.throwInvalidArgumentTypeValue("params", "Uint32Array", params_value);
        if (params_ab.typed_array_type != .Uint32Array) {
            return globalThis.throwInvalidArgumentTypeValue("params", "Uint32Array", params_value);
        }

        _.write_result = writeResult;
        this_value.put(globalThis, "_writeState", writeResult_value);

        js.writeCallbackSetCached(this_value, globalThis, writeCallback.withAsyncContextIfNeeded(globalThis));

        let e = _.stream.init();
        if (e.isError()) {
            StreamImpl.emitError(_, globalThis, this_value, e);
            return jsc.JSValue.false;
        }

        const params_ = params_ab.asU32();

        for (i of 0..params_.len) {
            const d = params_[i];
            if (d == std.math.maxInt(u32)) {
                continue;
            }
            e = _.stream.setParams(@intCast(i), d);
            if (e.isError()) {
                _.stream.close();
                _.closed = true;
                return jsc.JSValue.false;
            }
        }

        if (arguments.len == 4 && !arguments[3].isUndefined() && !arguments[3].isNull()) {
            const dict_ab = arguments[3].asArrayBuffer(globalThis) ?? return globalThis.throwInvalidArgumentTypeValue("dictionary", "Buffer, TypedArray, or DataView", arguments[3]);
            let ok = dict_ab.byte_len <= (1 << 30);
            if (ok && dict_ab.byte_len > 0) {
                const buf = bun.default_allocator.dupe(u8, dict_ab.byteSlice()) catch {
                    const msg = if (_.stream.mode == .BROTLI_ENCODE) "Failed to prepare brotli dictionary" else "Failed to attach brotli dictionary";
                    StreamImpl.emitError(_, globalThis, this_value, unsafe { Error.init(@constCast(msg), -1, @constCast("ERR_ZLIB_DICTIONARY_LOAD_FAILED")) });
                    _.stream.deinitState();
                    return jsc.JSValue.false;
                };
                _.stream.dict = buf;
                if (_.stream.mode == .BROTLI_DECODE) {
                    ok = unsafe { Context.c.BrotliDecoderAttachDictionary(@ptrCast(_.stream.state), @intCast(Context.c.BROTLI_SHARED_DICTIONARY_RAW), buf.len, buf.ptr) } != 0;
                } else if (_.stream.mode == .BROTLI_ENCODE) {
                    const alloc = &bun.brotli.BrotliAllocator.alloc;
                    const free = &bun.brotli.BrotliAllocator.free;
                    if (pd := unsafe { Context.c.BrotliEncoderPrepareDictionary(@intCast(Context.c.BROTLI_SHARED_DICTIONARY_RAW), buf.len, buf.ptr, Context.c.BROTLI_MAX_QUALITY, alloc, free, null) }) {
                        _.stream.prepared_dict = pd;
                        ok = unsafe { Context.c.BrotliEncoderAttachPreparedDictionary(@ptrCast(_.stream.state), pd) } != 0;
                    } else {
                        ok = false;
                    }
                }
            }
            if (!ok) {
                const msg = if (_.stream.mode == .BROTLI_ENCODE) "Failed to prepare brotli dictionary" else "Failed to attach brotli dictionary";
                StreamImpl.emitError(_, globalThis, this_value, unsafe { Error.init(@constCast(msg), -1, @constCast("ERR_ZLIB_DICTIONARY_LOAD_FAILED")) });
                if (pd := _.stream.prepared_dict) {
                    unsafe { Context.c.BrotliEncoderDestroyPreparedDictionary(pd); }
                    _.stream.prepared_dict = null;
                }
                if (buf := _.stream.dict) {
                    bun.default_allocator.free(buf);
                    _.stream.dict = null;
                }
                _.stream.deinitState();
                return jsc.JSValue.false;
            }
        }

        return jsc.JSValue.true;
    }

    fn params(*_, _: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!jsc.JSValue {
        return jsc.JSValue.js_undefined;
    }

    fn deinit(*_) {
        if (*t := _.ticket) { t.deinit(); _.ticket = null; }
        if (wasm_buf := _.wasm_in_buf) {
            bun.freeSensitive(bun.default_allocator, wasm_buf);
            _.wasm_in_buf = null;
        }
        _.this_value.deinit();
        _.poll_ref.deinit();
        switch (_.stream.mode) {
            .BROTLI_ENCODE, .BROTLI_DECODE => _.stream.close(),
            else => {},
        }
        bun.destroy(_);
    }
}
