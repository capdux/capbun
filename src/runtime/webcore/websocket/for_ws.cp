// Source: bun-v1.5.0 src/runtime/webcore/websocket/for_ws.rs | Eco: bun-only
//! Pure CP WebSocket stream engine for `src/js/thirdparty/ws.js` / `ws.ts`.

import std from "std";
import bun from "bun";
import frame from "../../../websocket/frame.cp";
import reader_mod from "../../../websocket/reader.cp";
import deflate_mod from "../../../websocket/deflate.cp";

const jsc = bun.jsc;

pub const DEFAULT_MAX_PAYLOAD_LENGTH: u32 = 16 * 1024 * 1024;
pub const UNLIMITED_MAX_PAYLOAD: u32 = std.math.maxInt(u32);

pub enum State: u8 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

pub struct WsStreamEngine {
    state: State = .Open,
    is_server: bool = false,
    auto_pong: bool = true,
    skip_utf8_validation: bool = false,
    has_deflate: bool = false,
    sent_close: bool = false,
    max_payload: u32 = DEFAULT_MAX_PAYLOAD_LENGTH,
    buffered_amount: usize = 0,
    reader: reader_mod.Reader,
    compressor: deflate_mod.Compressor? = null,
    decompressor: deflate_mod.Decompressor? = null,
    deflate_buf: deflate_mod.ByteBuf,
    inflate_buf: deflate_mod.ByteBuf,
    scratch_in: reader_mod.ByteBuf,
    scratch_out: reader_mod.ByteBuf,
    owner: jsc.Strong? = null,
    handlers: jsc.Strong? = null,

    static fn init(
        allocator: std.mem.Allocator,
        is_server: bool,
        max_payload: u32,
        auto_pong: bool,
        skip_utf8_validation: bool,
        owner: jsc.Strong,
        handlers: jsc.Strong,
    ): WsStreamEngine {
        return WsStreamEngine{
            state: .Open,
            is_server: is_server,
            auto_pong: auto_pong,
            skip_utf8_validation: skip_utf8_validation,
            has_deflate: false,
            sent_close: false,
            max_payload: max_payload,
            buffered_amount: 0,
            reader: reader_mod.Reader.init(allocator, false, is_server),
            compressor: null,
            decompressor: null,
            deflate_buf: deflate_mod.ByteBuf.init(),
            inflate_buf: deflate_mod.ByteBuf.init(),
            scratch_in: reader_mod.ByteBuf.init(allocator),
            scratch_out: reader_mod.ByteBuf.init(allocator),
            owner: owner,
            handlers: handlers,
        };
    }

    /// Initializes zlib streams in place on the heap-pinned `WsStreamEngine` so `z_stream.state->strm == &stream`.
    fn initDeflate(*_, deflate_params: deflate_mod.Params) {
        const comp_wb_raw = if (_.is_server) deflate_params.server_max_window_bits else deflate_params.client_max_window_bits;
        const decomp_wb_raw = if (_.is_server) deflate_params.client_max_window_bits else deflate_params.server_max_window_bits;
        const comp_nct = if (_.is_server) deflate_params.server_no_context_takeover != 0 else deflate_params.client_no_context_takeover != 0;
        const decomp_nct = if (_.is_server) deflate_params.client_no_context_takeover != 0 else deflate_params.server_no_context_takeover != 0;

        const comp_wb = std.math.clamp(comp_wb_raw, deflate_mod.MIN_RAW_DEFLATE_WINDOW_BITS, 15);
        // Raw inflate in zlib-ng requires windowBits in [9, 15]; 9-bit window reads 8-bit peer streams without error.
        const decomp_wb = std.math.clamp(decomp_wb_raw, deflate_mod.MIN_RAW_DEFLATE_WINDOW_BITS, 15);
        const mem_level: u8 = if (comp_wb > 8) comp_wb - 7 else 1;

        _.compressor = deflate_mod.Compressor{
            deflater: deflate_mod.RawDeflater{
                stream: std.mem.zeroes(bun.zlib.z_stream),
                initialized: false,
            },
            no_context_takeover: comp_nct,
        };
        let comp_ok = false;
        if (_.compressor != null) {
            if (_.compressor.?.deflater != null) {
                const rc = unsafe {
                    bun.zlib.deflateInit2_(
                        &_.compressor.?.deflater.?.stream,
                        -1,
                        8,
                        -@as(c_int, comp_wb),
                        @as(c_int, mem_level),
                        0,
                        bun.zlib.zlibVersion(),
                        @sizeOf(bun.zlib.z_stream),
                    )
                };
                if (rc == .Ok) {
                    _.compressor.?.deflater.?.initialized = true;
                    comp_ok = true;
                }
            }
        }
        if (!comp_ok) {
            _.compressor = null;
        }

        _.decompressor = deflate_mod.Decompressor{
            inflater: deflate_mod.RawInflater{
                stream: std.mem.zeroes(bun.zlib.z_stream),
                initialized: false,
            },
            no_context_takeover: decomp_nct,
        };
        let decomp_ok = false;
        if (_.decompressor != null) {
            const rc = unsafe {
                bun.zlib.inflateInit2_(
                    &_.decompressor.?.inflater.stream,
                    -@as(c_int, decomp_wb),
                    bun.zlib.zlibVersion(),
                    @sizeOf(bun.zlib.z_stream),
                )
            };
            if (rc == .Ok) {
                _.decompressor.?.inflater.initialized = true;
                decomp_ok = true;
            }
        }
        if (decomp_ok) {
            _.has_deflate = true;
            _.reader.enableCompression();
        } else {
            _.decompressor = null;
        }
    }

    fn ownerValue(*_): jsc.JSValue {
        if (o := _.owner) {
            return o.get();
        }
        return jsc.JSValue.js_undefined;
    }

    fn invokeHandler(
        *_,
        globalThis: *jsc.JSGlobalObject,
        name: []const u8,
        args: []const jsc.JSValue,
    ): bun.JSError!jsc.JSValue {
        if (h := _.handlers) {
            const h_val = h.get();
            if (cb := h_val.get(globalThis, name)?) {
                if (cb.isCallable()) {
                    return jsc.JSValue.call(cb, globalThis, _.ownerValue(), args);
                }
            }
        }
        return jsc.JSValue.js_undefined;
    }

    fn encodeAndWriteFrame(
        *_,
        globalThis: *jsc.JSGlobalObject,
        opcode: frame.Opcode,
        payload: []const u8,
        fin: bool,
        compress: bool,
    ): bun.JSError!bool {
        let body = payload;
        let is_compressed = false;
        if (compress && fin && _.has_deflate && !opcode.isControl() && opcode != .Continue) {
            if (*c := _.compressor) {
                if (c.compress(payload, &_.deflate_buf)) {
                    body = _.deflate_buf.slice();
                    is_compressed = true;
                }
            }
        }

        const masked = !_.is_server;
        const total_len = frame.WebsocketHeader.frameSize(body.len, masked);
        _.scratch_out.clear();
        if (!_.scratch_out.tryReserveExact(total_len)) {
            return globalThis.throwOutOfMemory();
        }

        let head_buf: [14]u8 = undefined;
        let head_len: usize = 2;
        const b0: u8 = (if (fin) @as(u8, 0x80) else @as(u8, 0))
            | (if (is_compressed) @as(u8, 0x40) else @as(u8, 0))
            | opcode.toU8();
        const b1: u8 = (if (masked) @as(u8, 0x80) else @as(u8, 0))
            | frame.WebsocketHeader.packLength(body.len);
        head_buf[0] = b0;
        head_buf[1] = b1;

        const extra = frame.WebsocketHeader.lengthByteCount(body.len);
        if (extra == 2) {
            std.mem.writeInt(u16, head_buf[2..4], @as(u16, @intCast(body.len)), .big);
            head_len = 4;
        } else if (extra == 8) {
            std.mem.writeInt(u64, head_buf[2..10], @as(u64, @intCast(body.len)), .big);
            head_len = 10;
        }

        let mask_key: [4]u8 = [ 0, 0, 0, 0 ];
        if (masked) {
            std.crypto.random.bytes(&mask_key);
            @memcpy(head_buf[head_len .. head_len + 4], mask_key[0..4]);
            head_len += 4;
        }

        _.scratch_out.extendFromSlice(head_buf[0..head_len]);
        const payload_start = _.scratch_out.len();
        _.scratch_out.extendFromSlice(body);
        if (masked && body.len > 0) {
            unsafe {
                let dst = _.scratch_out.ptr[payload_start .. payload_start + body.len];
                let i: usize = 0;
                while (i < dst.len) : (i += 1) {
                    dst[i] ^= mask_key[i & 3];
                }
            }
        }

        const js_buf = createBufferCopy(globalThis, _.scratch_out.slice())?;
        _.buffered_amount +|= total_len;
        const call_args: [2]jsc.JSValue = [ _.ownerValue(), js_buf ];
        const res = _.invokeHandler(globalThis, "write", call_args[0..2])?;
        if (!(res.isBoolean() && !res.toBoolean())) {
            _.buffered_amount -|= total_len;
        }
        return true;
    }

    fn sendCloseFrame(
        *_,
        globalThis: *jsc.JSGlobalObject,
        code: u16,
        reason: []const u8,
    ): bun.JSError!void {
        if (_.sent_close) return;
        _.sent_close = true;
        if (code == 1005) {
            * = _.encodeAndWriteFrame(globalThis, .Close, "", true, false)?;
            return;
        }
        let payload_buf: [frame.MAX_CONTROL_PAYLOAD]u8 = undefined;
        std.mem.writeInt(u16, payload_buf[0..2], code, .big);
        const reason_len = @min(reason.len, frame.MAX_CONTROL_PAYLOAD - 2);
        if (reason_len > 0) {
            @memcpy(payload_buf[2 .. 2 + reason_len], reason[0..reason_len]);
        }
        * = _.encodeAndWriteFrame(globalThis, .Close, payload_buf[0 .. 2 + reason_len], true, false)?;
    }

    fn handleFailure(
        *_,
        globalThis: *jsc.JSGlobalObject,
        fail: reader_mod.Failure,
    ): bun.JSError!void {
        if (_.state == .Closed) return;
        _.state = .Closed;
        const ci = fail.close();
        const wi = fail.forWsPackage();

        _.sendCloseFrame(globalThis, ci.code, "") catch {};

        const detail_val = if (d := wi.detail) jsc.JSValue.jsNumber(d) else jsc.JSValue.js_undefined;
        const err_args: [3]jsc.JSValue = [ _.ownerValue(), jsc.JSValue.jsNumber(wi.key), detail_val ];
        * = _.invokeHandler(globalThis, "error", err_args[0..3])?;

        const reason_js = bun.String.createUTF8ForJS(globalThis, ci.reason)?;
        const close_args: [3]jsc.JSValue = [ _.ownerValue(), jsc.JSValue.jsNumber(ci.code), reason_js ];
        * = _.invokeHandler(globalThis, "close", close_args[0..3])?;

        const destroy_args: [1]jsc.JSValue = [ _.ownerValue() ];
        * = _.invokeHandler(globalThis, "destroy", destroy_args[0..1])?;
    }

    fn feedBytes(*_, globalThis: *jsc.JSGlobalObject, raw: []const u8): bun.JSError!void {
        if (_.state == .Closed || raw.len == 0) return;

        _.scratch_in.clear();
        if (!_.scratch_in.tryReserveExact(raw.len)) {
            _.handleFailure(globalThis, reader_mod.Failure{ OutOfMemory: undefined })?;
            return;
        }
        _.scratch_in.extendFromSlice(raw);

        let input = reader_mod.SliceCursor{ bytes: unsafe { _.scratch_in.ptr[0.._.scratch_in.len()] } };
        let room: reader_mod.ControlFrameRoom = undefined;

        while (_.state != .Closed) {
            const res = _.reader.readFrame(&input, _.max_payload, &room);
            switch (res) {
                .More => break,
                .Err => |fail| {
                    _.handleFailure(globalThis, fail)?;
                    break;
                },
                .Ready => |msg_val| {
                    let msg = move msg_val;
                    defer msg.~init();
                    const op = msg.opcode;
                    if (op == .Ping) {
                        const bytes = msg.bytes();
                        if (_.auto_pong && _.state == .Open && _.buffered_amount <= frame.AUTO_PONG_BACKPRESSURE_LIMIT) {
                            * = _.encodeAndWriteFrame(globalThis, .Pong, bytes, true, false)?;
                        }
                        const js_buf = createBufferCopy(globalThis, bytes)?;
                        const args: [2]jsc.JSValue = [ _.ownerValue(), js_buf ];
                        * = _.invokeHandler(globalThis, "ping", args[0..2])?;
                    } else if (op == .Pong) {
                        const js_buf = createBufferCopy(globalThis, msg.bytes())?;
                        const args: [2]jsc.JSValue = [ _.ownerValue(), js_buf ];
                        * = _.invokeHandler(globalThis, "pong", args[0..2])?;
                    } else if (op == .Close) {
                        switch (reader_mod.parseClose(msg.bytes(), !_.skip_utf8_validation)) {
                            .Err => |fail| {
                                _.handleFailure(globalThis, fail)?;
                                break;
                            },
                            .Ok => |ci| {
                                if (!_.sent_close) {
                                    _.sendCloseFrame(globalThis, ci.code, ci.reason) catch {};
                                }
                                _.state = .Closed;
                                const reason_js = bun.String.createUTF8ForJS(globalThis, ci.reason)?;
                                const close_args: [3]jsc.JSValue = [ _.ownerValue(), jsc.JSValue.jsNumber(ci.code), reason_js ];
                                * = _.invokeHandler(globalThis, "close", close_args[0..3])?;
                                const end_args: [1]jsc.JSValue = [ _.ownerValue() ];
                                * = _.invokeHandler(globalThis, "end", end_args[0..1])?;
                                break;
                            },
                        }
                    } else if (op == .Text || op == .Binary) {
                        let payload = msg.bytes();
                        let failed = false;
                        if (msg.is_compressed) {
                            if (*d := _.decompressor) {
                                d.decompress(payload, &_.inflate_buf, usize(_.max_payload)) catch e => {
                                    if (e == error.TooLarge) {
                                        _.handleFailure(globalThis, reader_mod.Failure{ MessageTooBig: undefined })?;
                                    } else if (e == error.OutOfMemory) {
                                        _.handleFailure(globalThis, reader_mod.Failure{ OutOfMemory: undefined })?;
                                    } else {
                                        _.handleFailure(globalThis, reader_mod.Failure{ CompressedData: undefined })?;
                                    }
                                    failed = true;
                                };
                                if (!failed) {
                                    payload = _.inflate_buf.slice();
                                }
                            } else {
                                _.handleFailure(globalThis, reader_mod.Failure{ Rsv1: undefined })?;
                                failed = true;
                            }
                        }
                        if (!failed) {
                            if (op == .Text) {
                                if (!_.skip_utf8_validation && !std.unicode.utf8ValidateSlice(payload)) {
                                    _.handleFailure(globalThis, reader_mod.Failure{ Text: undefined })?;
                                    failed = true;
                                } else {
                                    const js_buf = createBufferCopy(globalThis, payload)?;
                                    const args: [3]jsc.JSValue = [ _.ownerValue(), js_buf, jsc.JSValue.false ];
                                    * = _.invokeHandler(globalThis, "message", args[0..3])?;
                                }
                            } else {
                                const js_buf = createBufferCopy(globalThis, payload)?;
                                const args: [3]jsc.JSValue = [ _.ownerValue(), js_buf, jsc.JSValue.true ];
                                * = _.invokeHandler(globalThis, "message", args[0..3])?;
                            }
                        }
                        if (msg.data == .Owned) {
                            let reused = move msg.data.Owned;
                            msg.data = reader_mod.MessageData{ Borrowed: "" };
                            _.reader.reuse(move reused);
                        }
                        if (failed) break;
                    }
                },
            }
        }
    }

    fn onStreamClosed(*_, globalThis: *jsc.JSGlobalObject): bun.JSError!void {
        if (_.state == .Closed) return;
        _.state = .Closed;
        const empty_reason = bun.String.createUTF8ForJS(globalThis, "")?;
        const close_args: [3]jsc.JSValue = [ _.ownerValue(), jsc.JSValue.jsNumber(1006), empty_reason ];
        * = _.invokeHandler(globalThis, "close", close_args[0..3])?;
    }

    fn doClose(*_, globalThis: *jsc.JSGlobalObject, has_code: bool, code: u16, reason: []const u8): bun.JSError!void {
        if (_.state == .Closed || _.state == .Closing) return;
        _.state = .Closing;
        const send_code: u16 = if (has_code) code else 1005;
        _.sendCloseFrame(globalThis, send_code, reason)?;
    }

    fn doTerminate(*_, globalThis: *jsc.JSGlobalObject): bun.JSError!void {
        if (_.state == .Closed) return;
        _.state = .Closed;
        const args: [1]jsc.JSValue = [ _.ownerValue() ];
        * = _.invokeHandler(globalThis, "destroy", args[0..1])?;
    }

    fn clearRefs(*_) {
        if (*o := _.owner) {
            o.deinit();
            _.owner = null;
        }
        if (*h := _.handlers) {
            h.deinit();
            _.handlers = null;
        }
    }

    ~init() {
        _.clearRefs();
        _.reader.~init();
        if (*c := _.compressor) c.~init();
        if (*d := _.decompressor) d.~init();
        _.deflate_buf.~init();
        _.inflate_buf.~init();
        _.scratch_in.~init();
        _.scratch_out.~init();
    }
}

type EnginePtr = *WsStreamEngine!;

let g_engines: std.AutoHashMapUnmanaged(u32, EnginePtr) = .{};
let g_next_engine_id: u32 = 1;

fn registerEngine(engine: EnginePtr): u32? {
    const id = g_next_engine_id;
    g_next_engine_id +%= 1;
    if (g_next_engine_id == 0) g_next_engine_id = 1;
    g_engines.put(bun.default_allocator, id, engine) catch return null;
    return id;
}

fn lookupEngine(id: u32): EnginePtr? {
    return g_engines.get(id);
}

fn removeEngine(id: u32): EnginePtr? {
    if (kv := g_engines.fetchRemove(id)) {
        return kv.value;
    }
    return null;
}

fn extractEngineId(globalThis: *jsc.JSGlobalObject, val: jsc.JSValue): bun.JSError!u32? {
    if (val.isEmptyOrUndefinedOrNull()) return null;
    if (n := val.getInt32()) {
        if (n > 0) return @as(u32, @intCast(n));
        return null;
    }
    if (val.isObject()) {
        if (id_val := val.get(globalThis, "_wsEngineId")?) {
            if (n := id_val.getInt32()) {
                if (n > 0) return @as(u32, @intCast(n));
            }
        }
    }
    return null;
}

fn createBufferCopy(globalThis: *jsc.JSGlobalObject, data: []const u8): bun.JSError!jsc.JSValue {
    const js_buf = jsc.JSValue.createBufferFromLength(globalThis, data.len)?;
    if (data.len > 0) {
        if (ab := js_buf.asArrayBuffer(globalThis)) {
            @memcpy(ab.slice()[0..data.len], data);
        }
    }
    return js_buf;
}

fn parseMaxPayload(globalThis: *jsc.JSGlobalObject, opts: jsc.JSValue): bun.JSError!u32 {
    if (mp := opts.get(globalThis, "maxPayload")?) {
        if (!mp.isUndefinedOrNull()) {
            if (num := mp.getNumber()) {
                if (num <= 0.0) return UNLIMITED_MAX_PAYLOAD;
                if (num >= 4294967295.0) return UNLIMITED_MAX_PAYLOAD;
                return @as(u32, @intFromFloat(num));
            }
        }
    }
    return DEFAULT_MAX_PAYLOAD_LENGTH;
}

fn parseWindowBits(globalThis: *jsc.JSGlobalObject, obj: jsc.JSValue, key: []const u8): bun.JSError!u8 {
    if (v := obj.get(globalThis, key)?) {
        if (!v.isUndefinedOrNull()) {
            if (n := v.getNumber()) {
                if (n >= 8.0 && n <= 15.0) {
                    return @as(u8, @intFromFloat(n));
                }
            }
        }
    }
    return 15;
}

fn parseDeflateParams(globalThis: *jsc.JSGlobalObject, opts: jsc.JSValue): bun.JSError!deflate_mod.Params? {
    if (d_val := opts.get(globalThis, "deflate")?) {
        if (d_val.isObject()) {
            let params = deflate_mod.Params.init();
            params.server_max_window_bits = parseWindowBits(globalThis, d_val, "serverMaxWindowBits")?;
            params.client_max_window_bits = parseWindowBits(globalThis, d_val, "clientMaxWindowBits")?;
            if (snct := d_val.get(globalThis, "serverNoContextTakeover")?) {
                params.server_no_context_takeover = if (snct.toBoolean()) 1 else 0;
            }
            if (cnct := d_val.get(globalThis, "clientNoContextTakeover")?) {
                params.client_no_context_takeover = if (cnct.toBoolean()) 1 else 0;
            }
            return params;
        }
    }
    return null;
}

/// Exported: `createWebSocketOverStream(options, owner, handlers)`
pub fn createWebSocketOverStream(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(3).slice();
    if (args.len < 3) {
        return globalThis.throwNotEnoughArguments("createWebSocketOverStream", 3, args.len);
    }
    const opts = args[0];
    const owner_val = args[1];
    const handlers_val = args[2];

    let is_server = false;
    let auto_pong = true;
    let skip_utf8 = false;
    let max_payload: u32 = DEFAULT_MAX_PAYLOAD_LENGTH;
    let has_deflate = false;
    let deflate_params = deflate_mod.Params.init();

    if (opts.isObject()) {
        if (v := opts.get(globalThis, "isServer")?) {
            is_server = v.toBoolean();
        }
        if (v := opts.get(globalThis, "autoPong")?) {
            if (!v.isUndefined()) auto_pong = v.toBoolean();
        }
        if (v := opts.get(globalThis, "skipUTF8Validation")?) {
            skip_utf8 = v.toBoolean();
        }
        max_payload = parseMaxPayload(globalThis, opts)?;
        if (dp := parseDeflateParams(globalThis, opts)?) {
            has_deflate = true;
            deflate_params = dp;
        }
    }

    const engine_ptr: *WsStreamEngine! = bun.new(WsStreamEngine, WsStreamEngine.init(
        bun.default_allocator,
        is_server,
        max_payload,
        auto_pong,
        skip_utf8,
        jsc.Strong.create(owner_val, globalThis),
        jsc.Strong.create(handlers_val, globalThis),
    ));
    if (has_deflate) {
        unsafe { engine_ptr.initDeflate(deflate_params); }
    }

    const id = registerEngine(engine_ptr) ?? {
        unsafe {
            engine_ptr.~init();
            bun.destroy(engine_ptr);
        }
        return globalThis.throwOutOfMemory();
    };

    const obj = jsc.JSValue.createEmptyObject(globalThis, 6);
    obj.put(globalThis, jsc.ZigString.static("_wsEngineId"), jsc.JSValue.jsNumber(id));
    obj.put(globalThis, jsc.ZigString.static("readyState"), jsc.JSValue.jsNumber(@intFromEnum(State.Open)));
    obj.put(globalThis, jsc.ZigString.static("bufferedAmount"), jsc.JSValue.jsNumber(0));
    if (opts.isObject()) {
        if (u := opts.get(globalThis, "url")?) {
            if (!u.isUndefined()) obj.put(globalThis, jsc.ZigString.static("url"), u);
        }
        if (p := opts.get(globalThis, "protocol")?) {
            if (!p.isUndefined()) obj.put(globalThis, jsc.ZigString.static("protocol"), p);
        }
        if (ext := opts.get(globalThis, "extensions")?) {
            if (!ext.isUndefined()) obj.put(globalThis, jsc.ZigString.static("extensions"), ext);
        }
    }
    return obj;
}

/// Exported: `feed(socket, chunk)`
pub fn feed(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(2).slice();
    if (args.len < 2) {
        return globalThis.throwNotEnoughArguments("feed", 2, args.len);
    }
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.js_undefined;
    const engine_opt = lookupEngine(id_opt.?);
    if (engine_opt == null) return jsc.JSValue.js_undefined;
    const engine = engine_opt.?;

    const chunk_val = args[1];
    if (ab := chunk_val.asArrayBuffer(globalThis)) {
        unsafe { engine.feedBytes(globalThis, ab.slice())?; }
        return jsc.JSValue.js_undefined;
    }
    return globalThis.throwInvalidArgumentTypeValue("chunk", "Uint8Array", chunk_val);
}

/// Exported: `streamClosed(socket)`
pub fn streamClosed(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(1).slice();
    if (args.len < 1) return jsc.JSValue.js_undefined;
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.js_undefined;
    if (engine := lookupEngine(id_opt.?)) {
        unsafe { engine.onStreamClosed(globalThis)?; }
    }
    return jsc.JSValue.js_undefined;
}

/// Exported: `sendFrame(socket, data, opcode, fin, compress)`
pub fn sendFrame(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(5).slice();
    if (args.len < 5) {
        return globalThis.throwNotEnoughArguments("sendFrame", 5, args.len);
    }
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.false;
    const engine_opt = lookupEngine(id_opt.?);
    if (engine_opt == null) return jsc.JSValue.false;
    const engine = engine_opt.?;

    const opcode_raw = args[2].coerceToInt64(globalThis)?;
    if (opcode_raw < 0 || opcode_raw > 15) {
        return globalThis.throwInvalidArguments("Invalid opcode", .{});
    }
    const op_opt = frame.Opcode.fromRaw(@as(u8, @intCast(opcode_raw)));
    if (op_opt == null) {
        return globalThis.throwInvalidArguments("Invalid opcode", .{});
    }
    const opcode = op_opt.?;
    const fin = args[3].toBoolean();
    const compress = args[4].toBoolean();

    const cur_state = unsafe { engine.state };
    if (cur_state != .Open && !(cur_state == .Closing && opcode == .Close)) {
        return jsc.JSValue.false;
    }

    const data_val = args[1];
    let ok = false;
    if (data_val.isEmptyOrUndefinedOrNull()) {
        ok = unsafe { engine.encodeAndWriteFrame(globalThis, opcode, "", fin, compress)? };
    } else if (blob := data_val.@"as"(jsc.WebCore.Blob)) {
        if (blob.needsToReadFile()) {
            return globalThis.throwInvalidArguments("Sending a file-backed Blob is not supported", .{});
        }
        ok = unsafe { engine.encodeAndWriteFrame(globalThis, opcode, blob.sharedView(), fin, compress)? };
    } else if (ab := data_val.asArrayBuffer(globalThis)) {
        ok = unsafe { engine.encodeAndWriteFrame(globalThis, opcode, ab.slice(), fin, compress)? };
    } else {
        let slice = data_val.toSlice(globalThis, bun.default_allocator)?;
        defer slice.deinit();
        ok = unsafe { engine.encodeAndWriteFrame(globalThis, opcode, slice.slice(), fin, compress)? };
    }

    if (ok && opcode == .Close) {
        unsafe {
            engine.sent_close = true;
            if (engine.state == .Open) engine.state = .Closing;
        }
    }
    return jsc.JSValue.jsBoolean(ok);
}

/// Exported: `close(socket, code?, reason?)`
pub fn close(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(3).slice();
    if (args.len < 1) return jsc.JSValue.js_undefined;
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.js_undefined;
    const engine_opt = lookupEngine(id_opt.?);
    if (engine_opt == null) return jsc.JSValue.js_undefined;
    const engine = engine_opt.?;

    let has_code = false;
    let code: u16 = 1005;
    if (args.len >= 2 && !args[1].isUndefinedOrNull()) {
        const c_i64 = args[1].coerceToInt64(globalThis)?;
        if (c_i64 < 0 || c_i64 > 65535 || !frame.isValidCloseCode(@as(u16, @intCast(c_i64)))) {
            return globalThis.throwInvalidArguments("Invalid WebSocket close code", .{});
        }
        has_code = true;
        code = @as(u16, @intCast(c_i64));
    }
    if (args.len >= 3 && !args[2].isUndefinedOrNull()) {
        let reason_slice = args[2].toSlice(globalThis, bun.default_allocator)?;
        defer reason_slice.deinit();
        unsafe { engine.doClose(globalThis, has_code, code, reason_slice.slice())?; }
    } else {
        unsafe { engine.doClose(globalThis, has_code, code, "")?; }
    }
    return jsc.JSValue.js_undefined;
}

/// Exported: `terminate(socket)`
pub fn terminate(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(1).slice();
    if (args.len < 1) return jsc.JSValue.js_undefined;
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.js_undefined;
    if (engine := lookupEngine(id_opt.?)) {
        unsafe { engine.doTerminate(globalThis)?; }
    }
    return jsc.JSValue.js_undefined;
}

/// Exported: `bufferedAmount(socket)`
pub fn bufferedAmount(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(1).slice();
    if (args.len < 1) return jsc.JSValue.jsNumber(0);
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.jsNumber(0);
    if (engine := lookupEngine(id_opt.?)) {
        const amt = unsafe { engine.buffered_amount };
        return jsc.JSValue.jsNumber(amt);
    }
    return jsc.JSValue.jsNumber(0);
}

/// Exported: `detach(socket)`
pub fn detach(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    const args = callframe.arguments_old(1).slice();
    if (args.len < 1) return jsc.JSValue.js_undefined;
    const id_opt = extractEngineId(globalThis, args[0])?;
    if (id_opt == null) return jsc.JSValue.js_undefined;
    if (engine := removeEngine(id_opt.?)) {
        unsafe {
            engine.~init();
            bun.destroy(engine);
        }
    }
    return jsc.JSValue.js_undefined;
}

/// Exported fallback: `createWebSocket`
pub fn createWebSocket(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return jsc.JSValue.js_undefined;
}

/// Exported fallback: `wsSetRef`
pub fn wsSetRef(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return jsc.JSValue.js_undefined;
}

/// Exported fallback: `remoteAddress`
pub fn remoteAddress(
    globalThis: *jsc.JSGlobalObject,
    callframe: *jsc.CallFrame,
): bun.JSError!jsc.JSValue {
    * = globalThis;
    * = callframe;
    return jsc.JSValue.js_undefined;
}
