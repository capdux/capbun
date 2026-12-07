import bun from "bun";
import WebSocketDeflate from "./WebSocketDeflate.zig";
import WsClientPkg from "../websocket_client.zig";

const ErrorCode = WsClientPkg.ErrorCode;
const jsc = bun.jsc;
const uws = bun.uws;

struct LoopExitGuard<T> {
    ptr: T,
    ~init() {
        _.ptr.exit();
    }
}

extern fn WebSocket__didConnect(websocket_context: *CppWebSocket, socket: *uws.Socket, buffered_data: ([*]u8!)?, buffered_len: usize, deflate_params: (*const WebSocketDeflate.Params)?, secure: (*uws.SslCtx)?) ;
extern fn WebSocket__didConnectWithTunnel(websocket_context: *CppWebSocket, tunnel: *!, buffered_data: ([*]u8!)?, buffered_len: usize, deflate_params: (*const WebSocketDeflate.Params)?) ;
extern fn WebSocket__didAbruptClose(websocket_context: *CppWebSocket, reason: ErrorCode) ;
extern fn WebSocket__didAbruptCloseWithReason(websocket_context: *CppWebSocket, reason: ErrorCode, msg_ptr: [*]const u8, msg_len: usize) ;
extern fn WebSocket__didClose(websocket_context: *CppWebSocket, code: u16, reason: *const bun.String) ;
extern fn WebSocket__didReceiveText(websocket_context: *CppWebSocket, clone: bool, text: *const jsc.ZigString) ;
extern fn WebSocket__didReceiveBytes(websocket_context: *CppWebSocket, bytes: [*]const u8!, byte_len: usize, opcode: u8) ;
extern fn WebSocket__rejectUnauthorized(websocket_context: *CppWebSocket): bool;
extern fn WebSocket__incrementPendingActivity(websocket_context: *CppWebSocket) ;
extern fn WebSocket__decrementPendingActivity(websocket_context: *CppWebSocket) ;
extern fn WebSocket__setProtocol(websocket_context: *CppWebSocket, protocol: *bun.String) ;
extern fn WebSocket__didReceiveHandshake(websocket_context: *CppWebSocket, status_code: u16, status_msg_ptr: [*]const u8!, status_msg_len: usize, headers_ptr: *!, header_count: usize, body_ptr: [*]const u8!, body_len: usize) ;
extern fn WebSocket__hasHandshakeListeners(websocket_context: *CppWebSocket): bool;
extern fn WebSocket__getCheckServerIdentity(websocket_context: *CppWebSocket): jsc.JSValue;
extern fn WebSocket__isVMStopping(websocket_context: *CppWebSocket): bool;

@opaque export struct CppWebSocket {
    pub fn didAbruptClose(*_, reason: ErrorCode)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didAbruptClose(_, reason); }
    }

    pub fn didAbruptCloseWithReason(*_, reason: ErrorCode, msg: []const u8)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didAbruptCloseWithReason(_, reason, msg.ptr, msg.len); }
    }

    pub fn didClose(*_, code: u16, reason: *bun.String)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didClose(_, code, reason); }
    }

    pub fn didReceiveText(*_, clone: bool, text: *const jsc.ZigString)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didReceiveText(_, clone, text); }
    }

    pub fn didReceiveBytes(*_, bytes: [*]const u8!, byte_len: usize, opcode: u8)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didReceiveBytes(_, bytes, byte_len, opcode); }
    }

    pub fn rejectUnauthorized(*_): bool {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        return unsafe { WebSocket__rejectUnauthorized(_) };
    }

    pub fn didConnect(*_, socket: *uws.Socket, buffered_data: ([*]u8!)?, buffered_len: usize, deflate_params: (*const WebSocketDeflate.Params)?, secure: (*uws.SslCtx)?)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didConnect(_, socket, buffered_data, buffered_len, deflate_params, secure); }
    }

    pub fn didConnectWithTunnel(*_, tunnel: *!, buffered_data: ([*]u8!)?, buffered_len: usize, deflate_params: (*const WebSocketDeflate.Params)?)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didConnectWithTunnel(_, tunnel, buffered_data, buffered_len, deflate_params); }
    }

    pub fn getCheckServerIdentity(*_): jsc.JSValue { return unsafe { WebSocket__getCheckServerIdentity(_) }; }
    pub fn isVMStopping(*_): bool { return unsafe { WebSocket__isVMStopping(_) }; }

    pub fn ref(*_)  {
        jsc.markBinding(@src());
        unsafe { WebSocket__incrementPendingActivity(_); }
    }

    pub fn unref(*_)  {
        jsc.markBinding(@src());
        unsafe { WebSocket__decrementPendingActivity(_); }
    }

    pub fn setProtocol(*_, protocol: *bun.String)  {
        jsc.markBinding(@src());
        unsafe { WebSocket__setProtocol(_, protocol); }
    }

    pub fn hasHandshakeListeners(*_): bool { return unsafe { WebSocket__hasHandshakeListeners(_) }; }

    pub fn didReceiveHandshake(*_, status_code: u16, status_msg: []const u8, headers_ptr: *!, header_count: usize, body: []const u8)  {
        const loop = jsc.VirtualMachine.get().eventLoop();
        loop.enter();
        const _loop_guard = LoopExitGuard<@TypeOf(loop)>{ ptr: loop };
        unsafe { WebSocket__didReceiveHandshake(_, status_code, status_msg.ptr, status_msg.len, headers_ptr, header_count, body.ptr, body.len); }
    }
}
