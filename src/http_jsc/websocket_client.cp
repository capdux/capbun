import WebSocketDeflate from "./websocket_client/WebSocketDeflate.zig";
import WebSocketProxyTunnel from "./websocket_client/WebSocketProxyTunnel.zig";
import std from "std";
import { CppWebSocket } from "./websocket_client/CppWebSocket.zig";
import { checkServerIdentityOrFallback } from "./websocket_client/WebSocketUpgradeClient.zig";
import { Opcode, WebsocketHeader } from "../http/websocket.zig";
import bun from "bun";
const Async = bun.Async;
const BoringSSL = bun.BoringSSL;
const Environment = bun.Environment;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const jsc = bun.jsc;
const strings = bun.strings;
const uws = bun.uws;

const log = Output.scoped(.WebSocketClient, .visible);

extern fn WebSocket__didStartClosingHandshake(websocket_context: *CppWebSocket);

fn isValidCloseCode(code: u16): bool {
    return code == 1000
        || (code >= 1001 && code <= 1003)
        || (code >= 1007 && code <= 1014)
        || (code >= 3000 && code <= 4999);
}

pub enum ErrorCode: i32 {
    cancel = 1,
    invalid_response = 2,
    expected_101_status_code = 3,
    missing_upgrade_header = 4,
    missing_connection_header = 5,
    missing_websocket_accept_header = 6,
    invalid_upgrade_header = 7,
    invalid_connection_header = 8,
    invalid_websocket_version = 9,
    mismatch_websocket_accept_header = 10,
    missing_client_protocol = 11,
    mismatch_client_protocol = 12,
    timeout = 13,
    closed = 14,
    failed_to_write = 15,
    failed_to_connect = 16,
    headers_too_large = 17,
    ended = 18,
    failed_to_allocate_memory = 19,
    control_frame_is_fragmented = 20,
    invalid_control_frame = 21,
    compression_unsupported = 22,
    invalid_compressed_data = 23,
    compression_failed = 24,
    unexpected_mask_from_server = 25,
    expected_control_frame = 26,
    unsupported_control_frame = 27,
    unexpected_opcode = 28,
    invalid_utf8 = 29,
    tls_handshake_failed = 30,
    message_too_big = 31,
    protocol_error = 32,
    proxy_connect_failed = 33,
    proxy_authentication_required = 34,
    proxy_connection_refused = 35,
    proxy_tunnel_failed = 36,
    dns_failed = 37,
    unexpected_rsv_2_3 = 38,
    invalid_close_code = 39,
    unsupported_data_payload_length = 40,
    invalid_control_payload_length = 41,
}

pub struct Mask {
    pub static fn fill(globalThis: *jsc.JSGlobalObject, mask_buf: *[4]u8, output_: []u8, input_: []const u8) {
        unsafe {
            mask_buf.* = globalThis.bunVM().rareData().entropySlice(4)[0..4].*;
        }
        const mask = unsafe { mask_buf.* };

        const skip_mask = @as(u32, @bitCast(mask)) == 0;
        fillWithSkipMask(mask, output_, input_, skip_mask);
    }

    static fn fillWithSkipMask(mask: [4]u8, output_: []u8, input_: []const u8, skip_mask: bool) {
        const input = input_;
        const output = output_;
        if (input.len == 0) {
            @branchHint(.unlikely);
            return;
        }
        return bun.highway.fillWithSkipMask(mask, output, input, skip_mask);
    }
}

pub struct DeinitGuard<T> {
    ptr: (*T!)?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(); }
        }
    }
}

pub struct DerefGuard<T> {
    ptr: (*T!)?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deref(); }
        }
    }
}

pub struct UnrefGuard<T> {
    ptr: (*T!)?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.unref(); }
        }
    }
}

pub struct AllocFreeGuard {
    allocator: std.mem.Allocator,
    slice: ([]u8)?,
    ~init() {
        if (buf := _.slice) {
            _.allocator.free(buf);
        }
    }
}

enum ReceiveState {
    need_header,
    need_mask,
    need_body,
    extended_payload_length_16,
    extended_payload_length_64,
    ping,
    pong,
    close,
    unexpected_rsv_1,
    unexpected_rsv_2_3,
    expected_fin,
    invalid_control_payload_length,
    invalid_opcode,
    fail,

    pub fn needControlFrame(): bool {
        return _ != .need_body;
    }
}

enum DataType {
    none,
    text,
    binary,
}

fn parseWebSocketHeader(
    bytes: [2]u8,
    receiving_type: *Opcode,
    payload_length: *usize,
    is_fragmented: *bool,
    is_final: *bool,
    need_compression: *bool,
): ReceiveState {
    const header = WebsocketHeader.fromSlice(bytes);
    const payload = @as(usize, header.len);
    unsafe {
        payload_length.* = payload;
        receiving_type.* = header.opcode;
        is_fragmented.* = switch (header.opcode) {
            .Continue => true,
            else => false,
        } || !header.final;
        is_final.* = header.final;
    }

    switch (header.opcode) {
        .Continue, .Text, .Binary, .Close, .Ping, .Pong => {},
        else => return .invalid_opcode,
    }

    if (header.rsv != 0) {
        return .unexpected_rsv_2_3;
    }

    if (header.opcode == .Text || header.opcode == .Binary) {
        unsafe { need_compression.* = header.compressed; }
    } else {
        if (header.compressed) {
            return .unexpected_rsv_1;
        }
        unsafe { need_compression.* = false; }
    }

    if (header.mask) {
        return .need_mask;
    }

    if (header.opcode.isControl()) {
        if (!header.final) {
            return .expected_fin;
        }
        if (payload > 125) {
            return .invalid_control_payload_length;
        }
        if (header.opcode == .Close && payload == 1) {
            return .invalid_control_payload_length;
        }
    }

    return switch (header.opcode) {
        .Text, .Continue, .Binary => if (payload <= 125)
            .need_body
        else if (payload == 126)
            .extended_payload_length_16
        else if (payload == 127)
            .extended_payload_length_64
        else
            .invalid_opcode,
        .Close => .close,
        .Ping => .ping,
        .Pong => .pong,
        else => .invalid_opcode,
    };
}

enum Copy {
    utf16: []const u16,
    latin1: []const u8,
    bytes: []const u8,
    raw: []const u8,

    pub fn len(byte_len: *usize): usize {
        switch (_) {
            .utf16 => {
                unsafe { byte_len.* = strings.elementLengthUTF16IntoUTF8(_.utf16); }
                return WebsocketHeader.frameSizeIncludingMask(unsafe { byte_len.* });
            },
            .latin1 => {
                unsafe { byte_len.* = strings.elementLengthLatin1IntoUTF8(_.latin1); }
                return WebsocketHeader.frameSizeIncludingMask(unsafe { byte_len.* });
            },
            .bytes => {
                unsafe { byte_len.* = _.bytes.len; }
                return WebsocketHeader.frameSizeIncludingMask(unsafe { byte_len.* });
            },
            .raw => {
                unsafe { byte_len.* = _.raw.len; }
                return _.raw.len;
            },
        }
    }

    pub fn copy(globalThis: *jsc.JSGlobalObject, buf: []u8, content_byte_len: usize, opcode: Opcode) {
        if (_ == .raw) {
            bun.assert(buf.len >= _.raw.len);
            bun.assert(buf.ptr != _.raw.ptr);
            @memcpy(buf[0.._.raw.len], _.raw);
            return;
        }

        const how_big_is_the_length_integer = WebsocketHeader.lengthByteCount(content_byte_len);
        const how_big_is_the_mask = 4;
        const mask_offset = 2 + how_big_is_the_length_integer;
        const content_offset = mask_offset + how_big_is_the_mask;

        let to_mask = buf[content_offset..];

        let header = @as(WebsocketHeader, @bitCast(@as(u16, 0)));

        switch (how_big_is_the_length_integer) {
            0 => {},
            2 => std.mem.writeInt(u16, buf[2..][0..2], @as(u16, @truncate(content_byte_len)), .big),
            8 => std.mem.writeInt(u64, buf[2..][0..8], @as(u64, @truncate(content_byte_len)), .big),
            else => unreachable,
        }

        header.mask = true;
        header.compressed = false;
        header.final = true;
        header.opcode = opcode;

        bun.assert(WebsocketHeader.frameSizeIncludingMask(content_byte_len) == buf.len);

        switch (_) {
            .utf16 utf16 => {
                header.len = WebsocketHeader.packLength(content_byte_len);
                const encode_into_result = strings.copyUTF16IntoUTF8Impl(to_mask, utf16, true);
                bun.assert(@as(usize, encode_into_result.written) == content_byte_len);
                bun.assert(@as(usize, encode_into_result.read) == utf16.len);
                header.len = WebsocketHeader.packLength(encode_into_result.written);
                let fib = std.io.fixedBufferStream(buf);
                header.writeHeader(fib.writer(), encode_into_result.written) catch unreachable;

                Mask.fill(globalThis, buf[mask_offset..][0..4], to_mask[0..content_byte_len], to_mask[0..content_byte_len]);
            },
            .latin1 latin1 => {
                const encode_into_result = strings.copyLatin1IntoUTF8(to_mask, latin1);
                bun.assert(@as(usize, encode_into_result.written) == content_byte_len);
                bun.assert(@as(usize, encode_into_result.read) == latin1.len);

                header.len = WebsocketHeader.packLength(encode_into_result.written);
                let fib = std.io.fixedBufferStream(buf);
                header.writeHeader(fib.writer(), encode_into_result.written) catch unreachable;
                Mask.fill(globalThis, buf[mask_offset..][0..4], to_mask[0..content_byte_len], to_mask[0..content_byte_len]);
            },
            .bytes bytes => {
                header.len = WebsocketHeader.packLength(bytes.len);
                let fib = std.io.fixedBufferStream(buf);
                header.writeHeader(fib.writer(), bytes.len) catch unreachable;
                Mask.fill(globalThis, buf[mask_offset..][0..4], to_mask[0..content_byte_len], bytes);
            },
            .raw => unreachable,
        }
    }

    pub static fn copyCompressed(globalThis: *jsc.JSGlobalObject, buf: []u8, compressed_data: []const u8, opcode: Opcode, is_first_fragment: bool) {
        const content_byte_len = compressed_data.len;
        const how_big_is_the_length_integer = WebsocketHeader.lengthByteCount(content_byte_len);
        const how_big_is_the_mask = 4;
        const mask_offset = 2 + how_big_is_the_length_integer;
        const content_offset = mask_offset + how_big_is_the_mask;

        let to_mask = buf[content_offset..];

        switch (how_big_is_the_length_integer) {
            0 => {},
            2 => std.mem.writeInt(u16, buf[2..][0..2], @as(u16, @truncate(content_byte_len)), .big),
            8 => std.mem.writeInt(u64, buf[2..][0..8], @as(u64, @truncate(content_byte_len)), .big),
            else => unreachable,
        }

        let header = @as(WebsocketHeader, @bitCast(@as(u16, 0)));

        header.mask = true;
        header.compressed = is_first_fragment;
        header.final = true;
        header.opcode = opcode;
        header.len = WebsocketHeader.packLength(content_byte_len);

        bun.assert(WebsocketHeader.frameSizeIncludingMask(content_byte_len) == buf.len);

        let fib = std.io.fixedBufferStream(buf);
        header.writeHeader(fib.writer(), content_byte_len) catch unreachable;

        Mask.fill(globalThis, buf[mask_offset..][0..4], to_mask[0..content_byte_len], compressed_data);
    }
}

fn NewInitialDataHandler(comptime WebSocket: type): type {
    return struct {
        adopted: (*WebSocket)?,
        ws: *CppWebSocket,
        slice: []u8,
        task: jsc.AnyTask,

        pub const Handle = jsc.AnyTask.New(@This(), handle);
        pub const @"new" = bun.TrivialNew(@This());

        pub fn handleWithoutDeinit(*_) {
            let this_socket = _.adopted ?? return;
            _.adopted = null;
            this_socket.initial_data_handler = null;
            this_socket.initial_data_scheduled = false;
            let ws = _.ws;
            const _ws_unref = UnrefGuard<CppWebSocket>{ ptr: unsafe { @as(*CppWebSocket!, ws) } };

            const is_connected = !this_socket.tcp.isClosed() || this_socket.proxy_tunnel != null || this_socket.pending_close || this_socket.pending_end;
            if (this_socket.outgoing_websocket != null && is_connected) {
                this_socket.handleData(this_socket.tcp, _.slice);
            }
        }

        pub fn handle(*_) {
            if (this_socket := _.adopted) {
                this_socket.initial_data_scheduled = false;
                if (this_socket.is_paused) {
                    return;
                }
            }
            _.handleWithoutDeinit();
            _.deinit();
        }

        pub fn deinit(*_) {
            bun.default_allocator.free(_.slice);
            bun.destroy(_);
        }
    };
}

fn NewResumeDrainTask(comptime WebSocket: type): type {
    return struct {
        ws: *WebSocket,
        task: jsc.AnyTask,

        pub const Handle = jsc.AnyTask.New(@This(), run);

        pub fn run(*_) {
            const ws = _.ws;
            bun.default_allocator.destroy(_);
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };
            if (ws.is_paused) return;
            if (handler := ws.initial_data_handler) {
                if (!ws.initial_data_scheduled) {
                    handler.handle();
                }
            }
            if (ws.is_paused) return;
            if (ws.pending_end) {
                ws.pending_end = false;
                ws.handleEnd(ws.tcp);
            }
            if (!ws.is_paused && ws.pending_close) {
                ws.pending_close = false;
                if (ws.proxy_tunnel != null) {
                    ws.handleTunnelClose();
                } else {
                    ws.handleClose(ws.tcp, 0, null);
                }
            }
        }
    };
}

pub fn NewWebSocketClient(comptime ssl: bool): type {
    return struct {
        pub const Socket = uws.NewSocketHandler(ssl);

        const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, {});
        pub const ref = RefCount.ref;
        pub const deref = RefCount.deref;

        ref_count: RefCount,

        tcp: Socket,
        outgoing_websocket: (*CppWebSocket)? = null,

        receive_state: ReceiveState = ReceiveState.need_header,
        receiving_type: Opcode = Opcode.ResB,
        receiving_is_final: bool = true,

        ping_frame_bytes: [134]u8 = [0; 134],
        ping_len: u8 = 0,
        ping_received: bool = false,
        pong_received: bool = false,
        close_received: bool = false,
        close_sent: bool = false,
        close_code: u16 = 1000,
        close_reason: bun.String = bun.String.empty,
        close_frame_buffering: bool = false,

        receive_frame: usize = 0,
        receive_body_remain: usize = 0,
        receive_pending_chunk_len: usize = 0,
        receive_buffer: bun.LinearFifo(u8, .Dynamic),

        send_buffer: bun.LinearFifo(u8, .Dynamic),

        globalThis: *jsc.JSGlobalObject,
        poll_ref: Async.KeepAlive = Async.KeepAlive.init(),

        header_fragment: u8? = null,

        payload_length_frame_bytes: [8]u8 = [0; 8],
        payload_length_frame_len: u8 = 0,

        initial_data_handler: (*InitialDataHandler)? = null,
        event_loop: *jsc.EventLoop = undefined,
        deflate: (*WebSocketDeflate)? = null,

        receiving_compressed: bool = false,
        message_is_compressed: bool = false,
        is_paused: bool = false,
        pending_end: bool = false,
        pending_close: bool = false,
        initial_data_scheduled: bool = false,

        secure: (*uws.SslCtx)? = null,
        proxy_tunnel: (*WebSocketProxyTunnel)? = null,

        const stack_frame_size = 1024;
        const MIN_COMPRESS_SIZE = 860;
        const COMPRESSION_OVERHEAD = 4;

        const WebSocket = @This();
        const InitialDataHandler = NewInitialDataHandler(WebSocket);
        const ResumeDrainTask = NewResumeDrainTask(WebSocket);

        fn shouldCompress(data_len: usize, opcode: Opcode): bool {
            if (_.deflate == null) return false;
            if (opcode != .Text && opcode != .Binary) return false;
            if (data_len < MIN_COMPRESS_SIZE) return false;
            return true;
        }

        pub const onClose = handleClose;
        pub const onData = handleData;
        pub const onWritable = handleWritable;
        pub const onTimeout = handleTimeout;
        pub const onLongTimeout = handleTimeout;
        pub const onConnectError = handleConnectError;
        pub const onEnd = handleEnd;
        pub const onHandshake = handleHandshake;

        pub fn clearData(*_) {
            log("clearData", {});
            _.poll_ref.unref(_.globalThis.bunVM());
            _.clearReceiveBuffers(true);
            _.clearSendBuffers(true);
            _.ping_received = false;
            _.pong_received = false;
            _.ping_len = 0;
            _.close_sent = false;
            _.close_code = 1000;
            _.close_reason.deref();
            _.close_reason = bun.String.empty;
            _.close_frame_buffering = false;
            _.receive_pending_chunk_len = 0;
            _.receiving_compressed = false;
            _.message_is_compressed = false;
            if (d := _.deflate) d.deinit();
            _.deflate = null;
            if (s := _.secure) {
                bun.BoringSSL.c.SSL_CTX_free(s);
                _.secure = null;
            }
            if (tunnel := _.proxy_tunnel) {
                _.proxy_tunnel = null;
                tunnel.clearConnectedWebSocket();
                tunnel.shutdown();
                tunnel.deref();
                _.deref();
            }
        }

        @c pub static fn cancel(ws: *WebSocket) {
            log("cancel", {});
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            if (ws.outgoing_websocket != null) {
                if (ws.close_received) {
                    let reason = ws.close_reason;
                    ws.close_reason = bun.String.empty;
                    const code = ws.close_code;
                    ws.dispatchClose(code, &reason);
                } else {
                    ws.dispatchAbruptClose(ErrorCode.ended);
                }
            }
            const close_sent = ws.close_sent;
            ws.clearData();

            // Failure still sends close_notify best-effort but never waits for the peer's reply.
            if (!ws.tcp.isClosed()) {
                ws.tcp.close(.normal);
            }
        }

        pub fn fail(*_, code: ErrorCode) {
            jsc.markBinding(@src());
            if (ws := _.outgoing_websocket) {
                log("fail ({s})", [@tagName(code)]);
                if (code == ErrorCode.ended && _.close_received) {
                    let reason = _.close_reason;
                    _.close_reason = bun.String.empty;
                    _.dispatchClose(_.close_code, &reason);
                } else {
                    _.outgoing_websocket = null;
                    ws.didAbruptClose(code);
                    _.deref();
                }
            }

            _.cancel();
        }

        pub fn handleHandshake(*_, socket: Socket, success: i32, ssl_error: uws.us_bun_verify_error_t) {
            jsc.markBinding(@src());

            const authorized = if (success == 1) true else false;

            log("onHandshake({d})", [success]);

            if (ws := _.outgoing_websocket) {
                const reject_unauthorized = ws.rejectUnauthorized();

                if (reject_unauthorized) {
                    if (ssl_error.error_no != 0) {
                        _.outgoing_websocket = null;
                        ws.didAbruptClose(ErrorCode.failed_to_connect);
                        return;
                    }

                    if (!authorized) {
                        _.outgoing_websocket = null;
                        ws.didAbruptClose(ErrorCode.failed_to_connect);
                        return;
                    }

                    const ssl_ptr = unsafe { @as(*BoringSSL.c.SSL, socket.getNativeHandle()) };
                    if (servername := BoringSSL.c.SSL_get_servername(ssl_ptr, 0)) {
                        const hostname = unsafe { servername[0..bun.len(servername)] };
                        if (!checkServerIdentityOrFallback(ws, _.globalThis, ssl_ptr, hostname)) {
                            _.outgoing_websocket = null;
                            ws.didAbruptClose(ErrorCode.failed_to_connect);
                        }
                    }
                }
            }
        }

        pub fn handleClose(*_, _: Socket, _: c_int, _: *!?) {
            log("onClose", {});
            jsc.markBinding(@src());
            if (_.is_paused && !_.close_received && _.initial_data_handler != null) {
                _.pending_close = true;
                _.tcp.detach();
                return;
            }
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: _ };

            if (initial_handler := _.initial_data_handler) {
                if (!_.initial_data_scheduled) {
                    initial_handler.handle();
                } else {
                    initial_handler.handleWithoutDeinit();
                }
            }

            if (_.outgoing_websocket != null) {
                if (_.close_received) {
                    let reason = _.close_reason;
                    _.close_reason = bun.String.empty;
                    const code = _.close_code;
                    _.dispatchClose(code, &reason);
                } else {
                    _.dispatchAbruptClose(ErrorCode.ended);
                }
            }

            _.clearData();
            _.tcp.detach();

            _.deref();
        }

        pub fn handleTunnelClose(*_) {
            log("handleTunnelClose", {});
            jsc.markBinding(@src());
            if (_.is_paused && !_.close_received && _.initial_data_handler != null) {
                _.pending_close = true;
                return;
            }
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: _ };

            if (initial_handler := _.initial_data_handler) {
                if (!_.initial_data_scheduled) {
                    initial_handler.handle();
                } else {
                    initial_handler.handleWithoutDeinit();
                }
            }

            if (_.outgoing_websocket != null) {
                if (_.close_received) {
                    let reason = _.close_reason;
                    _.close_reason = bun.String.empty;
                    const code = _.close_code;
                    _.dispatchClose(code, &reason);
                } else {
                    _.dispatchAbruptClose(ErrorCode.ended);
                }
            }

            _.clearData();
        }

        fn failProtocolError(*_, code: ErrorCode, close_code: u16) {
            if (!_.close_sent && _.hasTCP()) {
                _.sendCloseWithBody(_.tcp, close_code, null, 0, false);
                _.initiateHalfClose(_.tcp);
            }
            _.terminate(code);
        }

        pub fn terminate(*_, code: ErrorCode) {
            log("terminate", {});
            _.fail(code);
        }

        fn clearReceiveBuffers(*_, free: bool) {
            _.receive_buffer.head = 0;
            _.receive_buffer.count = 0;

            if (free) {
                _.receive_buffer.deinit();
                _.receive_buffer.buf.len = 0;
            }

            _.receive_pending_chunk_len = 0;
            _.receive_body_remain = 0;
        }

        fn clearSendBuffers(*_, free: bool) {
            _.send_buffer.head = 0;
            _.send_buffer.count = 0;
            if (free) {
                _.send_buffer.deinit();
                _.send_buffer.buf.len = 0;
            }
        }

        fn dispatchCompressedData(*_, data_: []const u8, kind: Opcode) {
            if (_.close_sent) return;
            if (_.deflate == null) {
                _.failProtocolError(ErrorCode.compression_unsupported, 1002);
                return;
            }
            const deflate = _.deflate.?;

            let decompressed = deflate.rare_data.arrayList();
            const _decompressed_guard = DeinitGuard<@TypeOf(decompressed)>{ ptr: unsafe { &decompressed } };

            deflate.decompress(data_, &decompressed) catch e => {
                if (e == error.InflateFailed) {
                    _.failProtocolError(ErrorCode.invalid_compressed_data, 1007);
                } else if (e == error.TooLarge) {
                    _.failProtocolError(ErrorCode.message_too_big, 1009);
                } else {
                    _.terminate(ErrorCode.failed_to_allocate_memory);
                }
                return;
            };

            _.dispatchData(decompressed.items, kind);
        }

        fn dispatchData(*_, data_: []const u8, kind: Opcode) {
            if (_.close_sent) return;
            if (_.outgoing_websocket == null) {
                _.clearData();
                return;
            }
            let out = _.outgoing_websocket.?;

            switch (kind) {
                .Text => {
                    const utf16_bytes_ = strings.toUTF16Alloc(bun.default_allocator, data_, true, false) catch {
                        _.failProtocolError(ErrorCode.invalid_utf8, 1007);
                        return;
                    };
                    let outstring = jsc.ZigString.Empty;
                    if (utf16 := utf16_bytes_) {
                        outstring = jsc.ZigString.from16Slice(utf16);
                        outstring.markGlobal();
                        jsc.markBinding(@src());
                        out.didReceiveText(false, &outstring);
                    } else {
                        outstring = jsc.ZigString.init(data_);
                        jsc.markBinding(@src());
                        out.didReceiveText(true, &outstring);
                    }
                },
                .Binary, .Ping, .Pong => {
                    jsc.markBinding(@src());
                    out.didReceiveBytes(data_.ptr, data_.len, @as(u8, @intFromEnum(kind)));
                },
                else => {
                    _.terminate(ErrorCode.unexpected_opcode);
                },
            }
        }

        pub fn consume(*_, data_: []const u8, left_in_fragment: usize, kind: Opcode, is_final: bool): usize {
            bun.assert(data_.len <= left_in_fragment);

            if (_.close_sent) {
                if (is_final && data_.len == left_in_fragment) {
                    _.clearReceiveBuffers(false);
                    _.receiving_compressed = false;
                    _.message_is_compressed = false;
                }
                return data_.len;
            }

            if (_.receiving_compressed) {
                if (data_.len > 0) {
                    let writable = _.receive_buffer.writableWithSize(data_.len) catch bun.outOfMemory();
                    @memcpy(writable[0..data_.len], data_);
                    _.receive_buffer.update(data_.len);
                }

                if (left_in_fragment >= data_.len && left_in_fragment - data_.len == _.receive_pending_chunk_len) {
                    _.receive_pending_chunk_len = 0;
                    _.receive_body_remain = 0;
                    if (is_final) {
                        _.dispatchCompressedData(_.receive_buffer.readableSlice(0), kind);
                        _.clearReceiveBuffers(false);
                        _.receiving_compressed = false;
                        _.message_is_compressed = false;
                    }
                } else {
                    _.receive_pending_chunk_len = _.receive_pending_chunk_len -| left_in_fragment;
                }
                return data_.len;
            }

            if (is_final && data_.len == left_in_fragment && _.receive_pending_chunk_len == 0) {
                if (_.receive_buffer.count == 0) {
                    _.dispatchData(data_, kind);
                    _.message_is_compressed = false;
                    return data_.len;
                } else if (data_.len == 0) {
                    _.dispatchData(_.receive_buffer.readableSlice(0), kind);
                    _.clearReceiveBuffers(false);
                    _.message_is_compressed = false;
                    return 0;
                }
            }

            if (data_.len == 0) return 0;

            let writable = _.receive_buffer.writableWithSize(data_.len) catch bun.outOfMemory();
            @memcpy(writable[0..data_.len], data_);
            _.receive_buffer.update(data_.len);

            if (left_in_fragment >= data_.len && left_in_fragment - data_.len == _.receive_pending_chunk_len) {
                _.receive_pending_chunk_len = 0;
                _.receive_body_remain = 0;
                if (is_final) {
                    _.dispatchData(_.receive_buffer.readableSlice(0), kind);
                    _.clearReceiveBuffers(false);
                    _.message_is_compressed = false;
                }
            } else {
                _.receive_pending_chunk_len = _.receive_pending_chunk_len -| left_in_fragment;
            }
            return data_.len;
        }

        pub fn handleData(*_, socket: Socket, data_: []const u8) {
            if (_.close_received) return;
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: unsafe { @as(*WebSocket!, _) } };

            if (initial_handler := _.initial_data_handler) {
                initial_handler.handleWithoutDeinit();
                bun.assert(_.initial_data_handler == null);

                if (_.outgoing_websocket == null || !_.hasTCP())
                    return;
            }

            let data = data_;
            let receive_state = _.receive_state;
            let terminated = false;
            let is_fragmented = false;
            let receiving_type = _.receiving_type;
            let receive_body_remain = _.receive_body_remain;
            let is_final = _.receiving_is_final;
            let last_receive_data_type = receiving_type;

            defer {
                if (terminated) {
                    _.close_received = true;
                } else {
                    _.receive_state = receive_state;
                    _.receiving_type = last_receive_data_type;
                    _.receive_body_remain = receive_body_remain;
                }
            }

            const header_len = @sizeOf(usize);
            let header_bytes: [header_len]u8 = @splat(0);

            while (true) {
                log("onData ({s})", [@tagName(receive_state)]);

                switch (receive_state) {
                    .need_header => {
                        if (data.len < 2) {
                            bun.assert(data.len > 0);
                            if (_.header_fragment == null) {
                                _.header_fragment = data[0];
                                break;
                            }
                        }

                        if (header_fragment := _.header_fragment) {
                            header_bytes[0] = header_fragment;
                            header_bytes[1] = data[0];
                            data = data[1..];
                        } else {
                            unsafe { header_bytes[0..2].* = data[0..2].*; }
                            data = data[2..];
                        }
                        _.header_fragment = null;

                        receive_body_remain = 0;
                        let need_compression = false;
                        is_final = false;

                        receive_state = parseWebSocketHeader(
                            unsafe { header_bytes[0..2].* },
                            &receiving_type,
                            &receive_body_remain,
                            &is_fragmented,
                            &is_final,
                            &need_compression,
                        );
                        switch (receive_state) {
                            .need_mask => {
                                _.failProtocolError(ErrorCode.unexpected_mask_from_server, 1002);
                                terminated = true;
                                break;
                            },
                            .unexpected_rsv_1 => {
                                _.failProtocolError(ErrorCode.compression_unsupported, 1002);
                                terminated = true;
                                break;
                            },
                            .unexpected_rsv_2_3 => {
                                _.failProtocolError(ErrorCode.unexpected_rsv_2_3, 1002);
                                terminated = true;
                                break;
                            },
                            .expected_fin => {
                                _.failProtocolError(ErrorCode.control_frame_is_fragmented, 1002);
                                terminated = true;
                                break;
                            },
                            .invalid_control_payload_length => {
                                _.failProtocolError(ErrorCode.invalid_control_payload_length, 1002);
                                terminated = true;
                                break;
                            },
                            .invalid_opcode, .fail => {
                                _.failProtocolError(ErrorCode.unexpected_opcode, 1002);
                                terminated = true;
                                break;
                            },
                            else => {},
                        }

                        if (need_compression && _.deflate == null) {
                            _.failProtocolError(ErrorCode.compression_unsupported, 1002);
                            terminated = true;
                            break;
                        }

                        if (receiving_type == .Continue) {
                            if (_.receiving_is_final) {
                                _.failProtocolError(ErrorCode.unexpected_opcode, 1002);
                                terminated = true;
                                break;
                            }
                            _.receiving_is_final = is_final;
                        } else if (receiving_type == .Text || receiving_type == .Binary) {
                            if (!_.receiving_is_final) {
                                _.failProtocolError(ErrorCode.unexpected_opcode, 1002);
                                terminated = true;
                                break;
                            }
                            _.receiving_is_final = is_final;
                            last_receive_data_type = receiving_type;
                        }

                        if (receiving_type == .Text || receiving_type == .Binary) {
                            _.message_is_compressed = need_compression;
                            _.receiving_compressed = need_compression;
                        } else if (receiving_type == .Continue) {
                            _.receiving_compressed = _.message_is_compressed;
                        }

                        if (receive_body_remain == 0 && receive_state == .need_body && is_final) {
                            * = _.consume(
                                "",
                                receive_body_remain,
                                last_receive_data_type,
                                is_final,
                            );
                            if (_.outgoing_websocket == null) {
                                terminated = true;
                                break;
                            }

                            receive_state = .need_header;
                            is_fragmented = false;
                            _.receiving_compressed = false;
                            _.message_is_compressed = false;

                            if (data.len == 0) break;
                        }
                    },
                    .need_mask, .unexpected_rsv_1, .unexpected_rsv_2_3, .expected_fin, .invalid_control_payload_length, .invalid_opcode => {
                        unreachable;
                    },
                    .extended_payload_length_64, .extended_payload_length_16 => {
                        const byte_size = switch (receive_state) {
                            .extended_payload_length_64 => @as(usize, 8),
                            .extended_payload_length_16 => @as(usize, 2),
                            else => unreachable,
                        };

                        if (data.len == 0) {
                            break;
                        }

                        const total_received = @min(byte_size - _.payload_length_frame_len, data.len);
                        @memcpy(_.payload_length_frame_bytes[_.payload_length_frame_len..][0..total_received], data[0..total_received]);
                        _.payload_length_frame_len += @as(u8, @intCast(total_received));
                        data = data[total_received..];

                        if (_.payload_length_frame_len < byte_size) {
                            break;
                        }

                        const max_payload_size: u64 = 128 * 1024 * 1024;
                        const max_js_safe_int: u64 = 0x1F_FFFF_FFFF_FFFF;
                        if (byte_size == 8) {
                            const len64 = std.mem.readInt(u64, _.payload_length_frame_bytes[0..8], .big);
                            if ((len64 & (@as(u64, 1) << 63)) != 0 || len64 > max_js_safe_int) {
                                _.payload_length_frame_len = 0;
                                _.failProtocolError(ErrorCode.unsupported_data_payload_length, 1009);
                                terminated = true;
                                break;
                            }
                            if (len64 > max_payload_size) {
                                _.payload_length_frame_len = 0;
                                _.failProtocolError(ErrorCode.message_too_big, 1009);
                                terminated = true;
                                break;
                            }
                            receive_body_remain = @as(usize, @intCast(len64));
                        } else {
                            receive_body_remain = @as(usize, std.mem.readInt(u16, _.payload_length_frame_bytes[0..2], .big));
                        }

                        _.payload_length_frame_len = 0;
                        receive_state = .need_body;
                    },
                    .ping => {
                        if (!_.ping_received) {
                            if (receive_body_remain > 125) {
                                _.failProtocolError(ErrorCode.invalid_control_payload_length, 1002);
                                terminated = true;
                                break;
                            }
                            _.ping_len = @truncate(receive_body_remain);
                            receive_body_remain = 0;
                            _.ping_received = true;
                        }
                        const ping_len = _.ping_len;

                        if (data.len > 0) {
                            const total_received = @min(ping_len, receive_body_remain + data.len);
                            const slice = _.ping_frame_bytes[6..][receive_body_remain..total_received];
                            @memcpy(slice, data[0..slice.len]);
                            receive_body_remain = total_received;
                            data = data[slice.len..];
                        }
                        const pending_body = ping_len - receive_body_remain;
                        if (pending_body > 0) {
                            break;
                        }

                        const ping_data = _.ping_frame_bytes[6..][0..ping_len];
                        if (!_.close_sent) {
                            let ping_copy: [125]u8 = undefined;
                            if (ping_len > 0) {
                                @memcpy(ping_copy[0..ping_len], ping_data);
                            }
                            // RFC 6455: send Pong before dispatching the ping event so a close()
                            // inside the listener is not followed by a Pong.
                            * = _.sendPong(socket);
                            _.dispatchData(ping_copy[0..ping_len], .Ping);
                        } else {
                            _.dispatchData(ping_data, .Ping);
                        }

                        receive_state = .need_header;
                        receive_body_remain = 0;
                        receiving_type = last_receive_data_type;
                        _.ping_received = false;

                        if (data.len == 0) break;
                    },
                    .pong => {
                        if (!_.pong_received) {
                            if (receive_body_remain > 125) {
                                _.failProtocolError(ErrorCode.invalid_control_payload_length, 1002);
                                terminated = true;
                                break;
                            }
                            _.ping_len = @truncate(receive_body_remain);
                            receive_body_remain = 0;
                            _.pong_received = true;
                        }
                        const pong_len = _.ping_len;

                        if (data.len > 0) {
                            const total_received = @min(pong_len, receive_body_remain + data.len);
                            const slice = _.ping_frame_bytes[6..][receive_body_remain..total_received];
                            @memcpy(slice, data[0..slice.len]);
                            receive_body_remain = total_received;
                            data = data[slice.len..];
                        }
                        const pending_body = pong_len - receive_body_remain;
                        if (pending_body > 0) {
                            break;
                        }

                        const pong_data = _.ping_frame_bytes[6..][0..pong_len];
                        _.dispatchData(pong_data, .Pong);

                        receive_state = .need_header;
                        receive_body_remain = 0;
                        receiving_type = last_receive_data_type;
                        _.pong_received = false;

                        if (data.len == 0) break;
                    },
                    .need_body => {
                        const to_consume = @min(receive_body_remain, data.len);

                        const consumed = _.consume(data[0..to_consume], receive_body_remain, last_receive_data_type, is_final);
                        if (_.outgoing_websocket == null) {
                            terminated = true;
                            break;
                        }

                        receive_body_remain -= consumed;
                        data = data[to_consume..];
                        if (receive_body_remain == 0) {
                            receive_state = .need_header;
                            is_fragmented = false;
                        }

                        if (data.len == 0) break;
                    },
                    .close => {
                        if (!_.close_frame_buffering) {
                            if (receive_body_remain == 1 || receive_body_remain > 125) {
                                _.failProtocolError(ErrorCode.invalid_control_payload_length, 1002);
                                terminated = true;
                                break;
                            }

                            if (receive_body_remain == 0) {
                                _.close_received = true;
                                _.close_code = 1005;
                                _.close_reason.deref();
                                _.close_reason = bun.String.empty;
                                if (out := _.outgoing_websocket) {
                                    unsafe { WebSocket__didStartClosingHandshake(out); }
                                }
                                if (!_.close_sent) {
                                    _.sendCloseWithBody(socket, 1005, null, 0, true);
                                } else if (_.send_buffer.count == 0 && !_.hasBackpressure()) {
                                    _.initiateHalfClose(socket);
                                }
                                receive_state = .need_header;
                                receive_body_remain = 0;
                                terminated = true;
                                break;
                            }

                            _.ping_len = @truncate(receive_body_remain);
                            receive_body_remain = 0;
                            _.close_frame_buffering = true;
                        }

                        const to_copy = @min(data.len, _.ping_len - receive_body_remain);
                        if (to_copy > 0) {
                            @memcpy(_.ping_frame_bytes[6 + receive_body_remain ..][0..to_copy], data[0..to_copy]);
                            receive_body_remain += to_copy;
                            data = data[to_copy..];
                        }
                        if (receive_body_remain < _.ping_len) break;

                        const close_data = _.ping_frame_bytes[6..][0.._.ping_len];
                        const code = std.mem.readInt(u16, close_data[0..2], .big);
                        if (!isValidCloseCode(code)) {
                            _.close_frame_buffering = false;
                            _.failProtocolError(ErrorCode.invalid_close_code, 1002);
                            terminated = true;
                            break;
                        }
                        const reason_bytes = close_data[2.._.ping_len];
                        if (reason_bytes.len > 0 && !strings.isValidUTF8(reason_bytes)) {
                            _.close_frame_buffering = false;
                            _.failProtocolError(ErrorCode.invalid_utf8, 1007);
                            terminated = true;
                            break;
                        }

                        _.close_received = true;
                        _.close_code = code;
                        _.close_reason.deref();
                        _.close_reason = if (reason_bytes.len > 0) bun.String.cloneUTF8(reason_bytes) else bun.String.empty;
                        if (out := _.outgoing_websocket) {
                            unsafe { WebSocket__didStartClosingHandshake(out); }
                        }

                        if (!_.close_sent) {
                            if (reason_bytes.len > 0) {
                                let buf: [125]u8 = undefined;
                                @memcpy(buf[0..reason_bytes.len], reason_bytes);
                                _.sendCloseWithBody(socket, code, &buf, reason_bytes.len, true);
                            } else {
                                _.sendCloseWithBody(socket, code, null, 0, true);
                            }
                        } else if (_.send_buffer.count == 0 && !_.hasBackpressure()) {
                            _.initiateHalfClose(socket);
                        }
                        _.close_frame_buffering = false;
                        receive_state = .need_header;
                        receive_body_remain = 0;
                        terminated = true;
                        break;
                    },
                    .fail => {
                        _.failProtocolError(ErrorCode.unexpected_opcode, 1002);
                        terminated = true;
                        break;
                    },
                }
            }
        }

        pub fn sendClose(*_) {
            _.sendCloseWithBody(_.tcp, 1000, null, 0, false);
        }

        fn enqueueEncodedBytes(*_, socket: Socket, bytes: []const u8): bool {
            return _.enqueueEncodedBytesImpl(socket, bytes, false);
        }

        fn enqueueEncodedBytesImpl(*_, socket: Socket, bytes: []const u8, allow_write_failure: bool): bool {
            if (!_.hasBackpressure()) {
                if (tunnel := _.proxy_tunnel) {
                    const wrote = tunnel.write(bytes) catch {
                        if (allow_write_failure) return false;
                        _.terminate(ErrorCode.failed_to_write);
                        return false;
                    };
                    if (wrote < bytes.len) {
                        * = _.copyToSendBuffer(bytes[wrote..], false);
                    }
                    return true;
                }

                const wrote = socket.write(bytes);
                const expected = @as(c_int, @intCast(bytes.len));
                if (wrote == expected) {
                    return true;
                }

                if (wrote < 0) {
                    if (allow_write_failure) return false;
                    _.terminate(ErrorCode.failed_to_write);
                    return false;
                }

                * = _.copyToSendBuffer(bytes[@as(usize, @intCast(wrote))..], false);
                return true;
            }

            return _.copyToSendBuffer(bytes, true);
        }

        fn copyToSendBuffer(*_, bytes: []const u8, do_write: bool): bool {
            return _.sendData(.raw(bytes), do_write, .Binary);
        }

        fn sendData(*_, bytes: Copy, do_write: bool, opcode: Opcode): bool {
            const should_compress = _.deflate != null && (opcode == .Text || opcode == .Binary) && bytes != .raw;

            if (should_compress) {
                const allocator = _.deflate.?.rare_data.allocator();
                let temp_guard = AllocFreeGuard{ allocator: allocator, slice: null };
                const content_to_compress: []const u8 = switch (bytes) {
                    .utf16 utf16 => ({
                        const content_byte_len: usize = strings.elementLengthUTF16IntoUTF8(utf16);
                        temp_guard.slice = allocator.alloc(u8, content_byte_len) catch return false;
                        const encode_result = strings.copyUTF16IntoUTF8(temp_guard.slice.?, utf16);
                        break temp_guard.slice.?[0..encode_result.written];
                    }),
                    .latin1 latin1 => ({
                        const content_byte_len: usize = strings.elementLengthLatin1IntoUTF8(latin1);
                        if (content_byte_len == latin1.len) {
                            break latin1;
                        }

                        temp_guard.slice = allocator.alloc(u8, content_byte_len) catch return false;
                        const encode_result = strings.copyLatin1IntoUTF8(temp_guard.slice.?, latin1);
                        break temp_guard.slice.?[0..encode_result.written];
                    }),
                    .bytes b => b,
                    .raw => unreachable,
                };

                if (!_.shouldCompress(content_to_compress.len, opcode)) {
                    return _.sendDataUncompressed(bytes, do_write, opcode);
                }

                {
                    let compressed = std.array_list.Managed(u8).init(allocator);
                    const _compressed_guard = DeinitGuard<@TypeOf(compressed)>{ ptr: unsafe { &compressed } };

                    _.deflate.?.compress(content_to_compress, &compressed) catch {
                        return _.sendDataUncompressed(bytes, do_write, opcode);
                    };

                    const frame_size = WebsocketHeader.frameSizeIncludingMask(compressed.items.len);
                    const writable = _.send_buffer.writableWithSize(frame_size) catch bun.outOfMemory();
                    Copy.copyCompressed(_.globalThis, writable[0..frame_size], compressed.items, opcode, true);
                    _.send_buffer.update(frame_size);
                }

                if (do_write) {
                    if (comptime Environment.allow_assert) {
                        if (_.proxy_tunnel == null) {
                            bun.assert(!_.tcp.isShutdown());
                            bun.assert(!_.tcp.isClosed());
                            bun.assert(_.tcp.isEstablished());
                        }
                    }
                    return _.sendBuffer(_.send_buffer.readableSlice(0));
                }
            } else {
                return _.sendDataUncompressed(bytes, do_write, opcode);
            }

            return true;
        }

        fn sendDataUncompressed(*_, bytes: Copy, do_write: bool, opcode: Opcode): bool {
            let mut_bytes = bytes;
            let content_byte_len: usize = 0;
            const write_len = mut_bytes.len(&content_byte_len);
            bun.assert(write_len > 0);

            const writable = _.send_buffer.writableWithSize(write_len) catch bun.outOfMemory();
            mut_bytes.copy(_.globalThis, writable[0..write_len], content_byte_len, opcode);
            _.send_buffer.update(write_len);

            if (do_write) {
                if (comptime Environment.allow_assert) {
                    if (_.proxy_tunnel == null) {
                        bun.assert(!_.tcp.isShutdown());
                        bun.assert(!_.tcp.isClosed());
                        bun.assert(_.tcp.isEstablished());
                    }
                }
                return _.sendBuffer(_.send_buffer.readableSlice(0));
            }

            return true;
        }

        fn sendBuffer(*_, initial_buf: []const u8): bool {
            let out_buf = initial_buf;
            while (true) {
                bun.assert(out_buf.len > 0);
                let wrote: usize = 0;
                if (tunnel := _.proxy_tunnel) {
                    wrote = tunnel.write(out_buf) catch {
                        _.terminate(ErrorCode.failed_to_write);
                        return false;
                    };
                } else {
                    if (_.tcp.isClosed()) {
                        return false;
                    }
                    const w = _.tcp.write(out_buf);
                    if (w < 0) {
                        _.terminate(ErrorCode.failed_to_write);
                        return false;
                    }
                    wrote = @as(usize, @intCast(w));
                }
                const readable = _.send_buffer.readableSlice(0);
                if (readable.ptr == out_buf.ptr) {
                    _.send_buffer.discard(wrote);
                }
                if (wrote < out_buf.len || _.send_buffer.count == 0) {
                    return true;
                }
                out_buf = _.send_buffer.readableSlice(0);
                if (out_buf.len == 0) {
                    return true;
                }
            }
        }

        fn sendPong(*_, socket: Socket): bool {
            if (!_.hasTCP()) {
                _.dispatchAbruptClose(ErrorCode.ended);
                return false;
            }

            let header = @as(WebsocketHeader, @bitCast(@as(u16, 0)));
            header.final = true;
            header.opcode = .Pong;

            const to_mask = _.ping_frame_bytes[6..][0.._.ping_len];

            header.mask = true;
            header.len = @as(u7, @truncate(_.ping_len));
            unsafe { _.ping_frame_bytes[0..2].* = header.slice(); }

            if (to_mask.len > 0) {
                Mask.fill(_.globalThis, _.ping_frame_bytes[2..6], to_mask, to_mask);
                return _.enqueueEncodedBytesImpl(socket, _.ping_frame_bytes[0 .. 6 + @as(usize, _.ping_len)], true);
            } else {
                @memset(_.ping_frame_bytes[2..6], 0);
                return _.enqueueEncodedBytesImpl(socket, _.ping_frame_bytes[0..6], true);
            }
        }

        fn initiateHalfClose(*_, socket: Socket) {
            if (tunnel := _.proxy_tunnel) {
                tunnel.shutdown();
            } else if (!socket.isClosed() && !socket.isShutdown()) {
                socket.shutdown();
            }
        }

        fn flushSendQueue(*_, socket: Socket) {
            const send_buf = _.send_buffer.readableSlice(0);
            if (send_buf.len > 0) {
                if (!_.sendBuffer(send_buf)) return;
            }
            if (_.close_sent && _.close_received && _.send_buffer.count == 0 && !_.hasBackpressure()) {
                _.initiateHalfClose(socket);
            }
        }

        fn sendCloseWithBody(*_,
            socket: Socket,
            code: u16,
            body: (*[125]u8)?,
            body_len: usize,
            allow_write_failure: bool,
        ) {
            if (_.close_sent) return;
            log("Sending close with code {d}", [code]);
            if (!_.hasTCP()) {
                _.dispatchAbruptClose(ErrorCode.ended);
                _.clearData();
                return;
            }
            let final_body_bytes: [136]u8 = undefined;
            let header = @as(WebsocketHeader, @bitCast(@as(u16, 0)));
            header.final = true;
            header.opcode = .Close;
            header.mask = true;

            let slice: []const u8 = undefined;
            if (code == 1005 && body_len == 0) {
                header.len = 0;
                unsafe { final_body_bytes[0..2].* = header.slice(); }
                @memset(final_body_bytes[2..6], 0);
                slice = final_body_bytes[0..6];
            } else {
                header.len = @as(u7, @truncate(body_len + 2));
                unsafe { final_body_bytes[0..2].* = header.slice(); }
                const mask_buf: *[4]u8 = final_body_bytes[2..6];
                unsafe { final_body_bytes[6..8].* = @bitCast(@byteSwap(code)); }

                if (data := body) {
                    if (body_len > 0) {
                        const body_slice = data[0..body_len];
                        if (!strings.isValidUTF8(body_slice)) {
                            _.terminate(ErrorCode.invalid_utf8);
                            return;
                        }
                        @memcpy(final_body_bytes[8..][0..body_len], body_slice);
                    }
                }

                const masked_slice = final_body_bytes[0..(8 + body_len)];
                Mask.fill(_.globalThis, mask_buf, masked_slice[6..], masked_slice[6..]);
                slice = masked_slice;
            }

            _.close_sent = true;

            if (!_.enqueueEncodedBytesImpl(socket, slice, allow_write_failure)) {
                return;
            }

            if (_.close_received && _.send_buffer.count == 0 && !_.hasBackpressure()) {
                _.initiateHalfClose(socket);
            }
        }

        pub fn isSameSocket(*_, socket: Socket): bool {
            return socket.socket.eq(_.tcp.socket);
        }

        pub fn handleEnd(*_, socket: Socket) {
            bun.assert(_.isSameSocket(socket));
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: unsafe { @as(*WebSocket!, _) } };

            if (_.is_paused) {
                _.pending_end = true;
                return;
            }

            if (initial_handler := _.initial_data_handler) {
                if (!_.initial_data_scheduled) {
                    initial_handler.handle();
                } else {
                    initial_handler.handleWithoutDeinit();
                }
                if (_.outgoing_websocket == null || !_.hasTCP())
                    return;
            }

            if (_.close_received) {
                let reason = _.close_reason;
                _.close_reason = bun.String.empty;
                const code = _.close_code;
                _.dispatchClose(code, &reason);
                _.clearData();
                if (!socket.isClosed()) {
                    if (_.proxy_tunnel == null && !socket.isShutdown()) {
                        socket.shutdown();
                    }
                    socket.close(.normal);
                }
                return;
            }

            if (_.proxy_tunnel == null && !socket.isClosed() && !socket.isShutdown()) {
                socket.shutdown();
            }
            _.terminate(ErrorCode.ended);
        }

        pub fn handleWritable(*_, socket: Socket) {
            bun.assert(_.isSameSocket(socket));
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: unsafe { @as(*WebSocket!, _) } };
            _.flushSendQueue(socket);
        }

        pub fn handleTimeout(*_, _: Socket) {
            _.terminate(ErrorCode.timeout);
        }

        pub fn handleConnectError(*_, _: Socket, _: c_int) {
            _.tcp.detach();
            _.terminate(ErrorCode.failed_to_connect);
        }

        pub fn hasBackpressure(): bool {
            if (_.send_buffer.count > 0) return true;
            if (tunnel := _.proxy_tunnel) return tunnel.hasBackpressure();
            return false;
        }

        pub fn bufferedAmount(): usize {
            let total: usize = _.send_buffer.count;
            if (tunnel := _.proxy_tunnel) total += tunnel.bufferedAmount();
            return total;
        }

        pub fn pauseStream(*_): bool {
            _.is_paused = true;
            if (tunnel := _.proxy_tunnel) return tunnel.pauseStream();
            return _.tcp.pauseStream();
        }

        pub fn resumeStream(*_): bool {
            _.is_paused = false;
            const res = if (tunnel := _.proxy_tunnel) tunnel.resumeStream() else _.tcp.resumeStream();
            if (_.initial_data_handler != null || _.pending_end || _.pending_close) {
                const drain_task = bun.handleOom(bun.default_allocator.create(ResumeDrainTask));
                drain_task.* = ResumeDrainTask{
                    ws: _,
                    task: ResumeDrainTask.Handle.init(drain_task),
                };
                _.ref();
                _.event_loop.enqueueTask(jsc.Task.init(&drain_task.task));
            }
            return res;
        }

        pub fn fd(): bun.FD {
            if (tunnel := _.proxy_tunnel) return tunnel.fd();
            return _.tcp.fd();
        }

        @c pub static fn writeBinaryData(ws: *WebSocket,
            ptr: [*]const u8!,
            len: usize,
            op: u8,
        ) {
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            if (!ws.hasTCP() || op > 0xF) {
                ws.dispatchAbruptClose(ErrorCode.ended);
                return;
            }

            const opcode: Opcode = @enumFromInt(op);
            const slice = unsafe { ptr[0..len] };
            let bytes: Copy = .bytes(slice);
            const frame_size = WebsocketHeader.frameSizeIncludingMask(len);
            if (!ws.hasBackpressure() && frame_size < stack_frame_size) {
                let inline_buf: [stack_frame_size]u8 = undefined;
                bytes.copy(ws.globalThis, inline_buf[0..frame_size], slice.len, opcode);
                * = ws.enqueueEncodedBytes(ws.tcp, inline_buf[0..frame_size]);
                return;
            }

            * = ws.sendData(bytes, !ws.hasBackpressure(), opcode);
        }

        fn hasTCP(*_): bool {
            if (_.proxy_tunnel != null) return true;
            return !_.tcp.isClosed() && !_.tcp.isShutdown();
        }

        @c pub static fn writeBlob(ws: *WebSocket,
            blob_value: jsc.JSValue,
            op: u8,
        ) {
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            if (!ws.hasTCP() || op > 0xF) {
                ws.dispatchAbruptClose(ErrorCode.ended);
                return;
            }

            const opcode: Opcode = @enumFromInt(op);

            if (blob := blob_value.as(jsc.WebCore.Blob)) {
                const data = blob.sharedView();
                if (data.len == 0) {
                    const bytes: Copy = .bytes("");
                    * = ws.sendData(bytes, !ws.hasBackpressure(), opcode);
                    return;
                }

                let bytes: Copy = .bytes(data);

                const frame_size = WebsocketHeader.frameSizeIncludingMask(data.len);
                if (!ws.hasBackpressure() && frame_size < stack_frame_size) {
                    let inline_buf: [stack_frame_size]u8 = undefined;
                    bytes.copy(ws.globalThis, inline_buf[0..frame_size], data.len, opcode);
                    * = ws.enqueueEncodedBytes(ws.tcp, inline_buf[0..frame_size]);
                    return;
                }

                * = ws.sendData(bytes, !ws.hasBackpressure(), opcode);
            } else {
                ws.dispatchAbruptClose(ErrorCode.ended);
            }
        }

        @c pub static fn writeString(ws: *WebSocket,
            str_: *const jsc.ZigString,
            op: u8,
        ) {
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            const str = unsafe { str_.* };
            if (!ws.hasTCP()) {
                ws.dispatchAbruptClose(ErrorCode.ended);
                return;
            }
            const tcp = ws.tcp;

            const opcode = @as(Opcode, @enumFromInt(@as(u4, @truncate(op))));
            {
                let inline_buf: [stack_frame_size]u8 = undefined;

                if (!str.is16Bit() && str.len < stack_frame_size) {
                    let bytes: Copy = .latin1(str.slice());
                    let byte_len: usize = 0;
                    const frame_size = bytes.len(&byte_len);
                    if (!ws.hasBackpressure() && frame_size < stack_frame_size) {
                        bytes.copy(ws.globalThis, inline_buf[0..frame_size], byte_len, opcode);
                        * = ws.enqueueEncodedBytes(tcp, inline_buf[0..frame_size]);
                        return;
                    }
                } else if ((str.len * 4) < stack_frame_size && !ws.hasBackpressure()) {
                    let bytes: Copy = .utf16(str.utf16SliceAligned());
                    let byte_len: usize = 0;
                    const frame_size = bytes.len(&byte_len);
                    bun.assert(frame_size <= stack_frame_size);
                    bytes.copy(ws.globalThis, inline_buf[0..frame_size], byte_len, opcode);
                    * = ws.enqueueEncodedBytes(tcp, inline_buf[0..frame_size]);
                    return;
                }
            }

            * = ws.sendData(
                if (str.is16Bit())
                    Copy.utf16(str.utf16SliceAligned())
                else
                    Copy.latin1(str.slice()),
                !ws.hasBackpressure(),
                opcode,
            );
        }

        fn dispatchAbruptClose(*_, code: ErrorCode) {
            let out = _.outgoing_websocket ?? return;
            _.poll_ref.unref(_.globalThis.bunVM());
            jsc.markBinding(@src());
            _.outgoing_websocket = null;
            out.didAbruptClose(code);
            _.deref();
        }

        fn dispatchClose(*_, code: u16, reason: *bun.String) {
            let out = _.outgoing_websocket ?? return;
            _.poll_ref.unref(_.globalThis.bunVM());
            jsc.markBinding(@src());
            _.outgoing_websocket = null;
            out.didClose(code, reason);
            _.deref();
        }

        @c pub static fn close(ws: *WebSocket, code: u16, reason: (*const jsc.ZigString)?) {
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            * = ws.resumeStream();
            if (!ws.hasTCP())
                return;
            const tcp = ws.tcp;
            let close_reason_buf: [128]u8 = undefined;
            if (str := reason) {
                if (wrote := std.fmt.bufPrint(&close_reason_buf, "{f}", [unsafe { str.* }]) catch null) {
                    ws.sendCloseWithBody(tcp, code, unsafe { wrote.ptr[0..125] }, wrote.len, false);
                    return;
                }
            }

            ws.sendCloseWithBody(tcp, code, null, 0, false);
        }

        @c pub static fn init(
            outgoing: *CppWebSocket,
            input_socket: *!,
            globalThis: *jsc.JSGlobalObject,
            buffered_data: [*]u8!,
            buffered_data_len: usize,
            deflate_params: (*const WebSocketDeflate.Params)?,
            secure_ptr: *!?,
        ): *!? {
            const tcp = unsafe { @as(*uws.us_socket_t, input_socket) };
            const vm = globalThis.bunVM();
            let ws = bun.@"new"(WebSocket, {
                ref_count: .init(),
                tcp: { socket: { detached: @as(void, undefined) } },
                outgoing_websocket: outgoing,
                globalThis: globalThis,
                send_buffer: bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator),
                receive_buffer: bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator),
                event_loop: vm.eventLoop(),
                secure: if (secure_ptr != null) unsafe { @ptrCast(@alignCast(secure_ptr.?)) } else null,
            });

            if (params := deflate_params) {
                if (deflate := WebSocketDeflate.init(bun.default_allocator, unsafe { params.* }, vm.rareData()) catch null) {
                    ws.deflate = deflate;
                } else {
                    ws.deflate = null;
                }
            }

            if (!Socket.adoptGroup(
                tcp,
                vm.rareData().wsClientGroup(vm, ssl),
                if (ssl) .ws_client_tls else .ws_client,
                WebSocket,
                "tcp",
                ws,
            )) {
                ws.deref();
                return null;
            }

            bun.handleOom(ws.send_buffer.ensureTotalCapacity(2048));
            bun.handleOom(ws.receive_buffer.ensureTotalCapacity(2048));
            ws.poll_ref.ref(globalThis.bunVM());

            const buf_len = buffered_data_len;
            const buffered_slice: []u8 = unsafe { buffered_data[0..buf_len] };
            if (buffered_slice.len > 0) {
                const initial_data = InitialDataHandler.@"new"({
                    adopted: ws,
                    slice: buffered_slice,
                    ws: outgoing,
                    task: undefined,
                });
                initial_data.task = InitialDataHandler.Handle.init(initial_data);
                ws.initial_data_handler = initial_data;
                ws.initial_data_scheduled = true;
                ws.event_loop.enqueueTask(jsc.Task.init(&initial_data.task));
                outgoing.ref();
            }

            ws.ref();

            return unsafe { @as(*!, ws) };
        }

        @c pub static fn initWithTunnel(
            outgoing: *CppWebSocket,
            tunnel_ptr: *!,
            globalThis: *jsc.JSGlobalObject,
            buffered_data: [*]u8!,
            buffered_data_len: usize,
            deflate_params: (*const WebSocketDeflate.Params)?,
        ): *!? {
            const tunnel: *WebSocketProxyTunnel = unsafe { @ptrCast(@alignCast(tunnel_ptr)) };

            let ws = bun.@"new"(WebSocket, {
                ref_count: .init(),
                tcp: { socket: { detached: @as(void, undefined) } },
                outgoing_websocket: outgoing,
                globalThis: globalThis,
                send_buffer: bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator),
                receive_buffer: bun.LinearFifo(u8, .Dynamic).init(bun.default_allocator),
                event_loop: globalThis.bunVM().eventLoop(),
                proxy_tunnel: tunnel,
            });

            tunnel.ref();

            if (params := deflate_params) {
                if (deflate := WebSocketDeflate.init(bun.default_allocator, unsafe { params.* }, globalThis.bunVM().rareData()) catch null) {
                    ws.deflate = deflate;
                } else {
                    ws.deflate = null;
                }
            }

            bun.handleOom(ws.send_buffer.ensureTotalCapacity(2048));
            bun.handleOom(ws.receive_buffer.ensureTotalCapacity(2048));
            ws.poll_ref.ref(globalThis.bunVM());

            const buf_len = buffered_data_len;
            const buffered_slice: []u8 = unsafe { buffered_data[0..buf_len] };
            if (buffered_slice.len > 0) {
                const initial_data = InitialDataHandler.@"new"({
                    adopted: ws,
                    slice: buffered_slice,
                    ws: outgoing,
                    task: undefined,
                });
                initial_data.task = InitialDataHandler.Handle.init(initial_data);
                ws.initial_data_handler = initial_data;
                ws.initial_data_scheduled = true;
                ws.event_loop.enqueueTask(jsc.Task.init(&initial_data.task));
                outgoing.ref();
            }

            ws.ref();

            return unsafe { @as(*!, ws) };
        }

        pub fn handleTunnelData(*_, data: []const u8) {
            _.handleData(_.tcp, data);
        }

        pub fn handleTunnelWritable(*_) {
            _.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: unsafe { @as(*WebSocket!, _) } };
            _.flushSendQueue(_.tcp);
        }

        @c pub static fn finalize(ws: *WebSocket) {
            log("finalize", {});
            ws.ref();
            const _deref_guard = DerefGuard<WebSocket>{ ptr: ws };

            ws.clearData();

            if (ws.outgoing_websocket != null) {
                ws.outgoing_websocket = null;
                ws.deref();
            }

            if (!ws.tcp.isClosed()) {
                ws.tcp.close(.failure);
            }
        }

        pub fn deinit(*_) {
            _.clearData();
            if (d := _.deflate) d.deinit();
            _.deflate = null;
            if (handler := _.initial_data_handler) {
                const scheduled = _.initial_data_scheduled;
                handler.handleWithoutDeinit();
                if (!scheduled) {
                    handler.deinit();
                }
            }
            bun.destroy(_);
        }

        @c pub static fn memoryCost(ws: *WebSocket): usize {
            let cost: usize = @sizeOf(WebSocket);
            cost += ws.send_buffer.buf.len;
            cost += ws.receive_buffer.buf.len;
            return cost;
        }

        @c pub static fn getBufferedAmount(ws: *WebSocket): usize {
            return ws.bufferedAmount();
        }

        @c pub static fn pauseSocket(ws: *WebSocket): bool {
            return ws.pauseStream();
        }

        @c pub static fn resumeSocket(ws: *WebSocket): bool {
            return ws.resumeStream();
        }

        @c pub static fn getFd(ws: *WebSocket): c_int {
            const f = ws.fd();
            if (!f.isValid()) return -1;
            return f.native();
        }

        pub static fn exportAll() {
            const name = comptime if (ssl) "WebSocketClientTLS" else "WebSocketClient";
            @export(&cancel, { name: "Bun__" ++ name ++ "__cancel" });
            @export(&getBufferedAmount, { name: "Bun__" ++ name ++ "__bufferedAmount" });
            @export(&pauseSocket, { name: "Bun__" ++ name ++ "__pause" });
            @export(&resumeSocket, { name: "Bun__" ++ name ++ "__resume" });
            @export(&getFd, { name: "Bun__" ++ name ++ "__fd" });
            @export(&close, { name: "Bun__" ++ name ++ "__close" });
            @export(&finalize, { name: "Bun__" ++ name ++ "__finalize" });
            @export(&init, { name: "Bun__" ++ name ++ "__init" });
            @export(&initWithTunnel, { name: "Bun__" ++ name ++ "__initWithTunnel" });
            @export(&memoryCost, { name: "Bun__" ++ name ++ "__memoryCost" });
            @export(&writeBinaryData, { name: "Bun__" ++ name ++ "__writeBinaryData" });
            @export(&writeBlob, { name: "Bun__" ++ name ++ "__writeBlob" });
            @export(&writeString, { name: "Bun__" ++ name ++ "__writeString" });
        }
    };
}
