// Source: bun-v1.5.0 src/runtime/webcore/websocket/native.rs | Eco: bun-only

//! A socket that native code has to itself. It has no JS object and fires no events.

pub type JsScope = *!?;
pub type WeakDomContext = *!?;
pub type BunString = *!?;
pub type WebSocketRc = *!?;
pub type RequestHandle = *!?;

pub const OnOpenFn = *const fn (scope: JsScope) callconv(.c) void;
pub const OnTextFn = *const fn (scope: JsScope, ptr: [*]const u8!, len: usize) callconv(.c) void;
pub const OnCloseFn = *const fn (scope: JsScope, code: u16) callconv(.c) void;

/// WebSocket frame opcodes matching `bun_websocket::frame::Opcode`.
pub enum Opcode: u8 {
    Continuation = 0,
    Text = 1,
    Binary = 2,
    Close = 8,
    Ping = 9,
    Pong = 10,
}

/// WebSocket connection lifecycle state.
pub enum State: u8 {
    Connecting = 0,
    Open = 1,
    Closing = 2,
    Closed = 3,
}

/// Callbacks invoked by a `NativeWebSocket` without creating a JS wrapper object.
@c pub struct NativeHandlers {
    on_open: OnOpenFn,
    /// UTF-8 text payload. Other frames are dropped.
    on_text: OnTextFn,
    on_close: OnCloseFn,
}

fn nobodyOnOpen(scope: JsScope) callconv(.c) {
    * = scope;
}

fn nobodyOnText(scope: JsScope, ptr: [*]const u8!, len: usize) callconv(.c) {
    * = scope;
    * = ptr;
    * = len;
}

fn nobodyOnClose(scope: JsScope, code: u16) callconv(.c) {
    * = scope;
    * = code;
}

/// Sentinel handlers installed on drop so callbacks hear no further events.
pub const NOBODY: NativeHandlers = NativeHandlers{
    on_open: &nobodyOnOpen,
    on_text: &nobodyOnText,
    on_close: &nobodyOnClose,
};

pub @c {
    fn Bun__WeakDomContext__hasStoppedActiveObjects(context: WeakDomContext): bool;
    fn Bun__WebSocket__newClosed(context: WeakDomContext): WebSocketRc;
    fn Bun__WebSocket__buildDefaultRequest(url: BunString): RequestHandle;
    fn Bun__WebSocket__newForDefaultOptions(context: WeakDomContext, request: RequestHandle): WebSocketRc;
    fn Bun__WebSocket__connect(socket: WebSocketRc, request: RequestHandle);
    fn Bun__WebSocket__rcClone(socket: WebSocketRc): WebSocketRc;
    fn Bun__WebSocket__rcDrop(socket: WebSocketRc);
    fn Bun__WebSocket__setNativeHandlers(socket: WebSocketRc, handlers: (*const NativeHandlers!)?);
    fn Bun__WebSocket__setNativeSocket(socket: WebSocketRc, held_socket: WebSocketRc);
    fn Bun__WebSocket__state(socket: WebSocketRc): u8;
    fn Bun__WebSocket__sendEncodedFrame(
        socket: WebSocketRc,
        text: BunString,
        opcode: u8,
        inline_buf: [*]u8!,
        inline_len: usize,
    );
    fn Bun__WebSocket__close(socket: WebSocketRc, has_code: bool, code: u16, reason_ptr: [*]const u8!, reason_len: usize);
}

/// Native-side state embedded in a `WebSocket` (handlers + self-reference for closing handshake).
pub struct Native {
    handlers: (*const NativeHandlers!)? = null,
    /// Self-reference kept alive for the closing handshake, which nobody waits for.
    socket: WebSocketRc = null,

    static fn init(): Native {
        return Native{
            handlers: null,
            socket: null,
        };
    }

    fn getHandlers(): (*const NativeHandlers!)? {
        return _.handlers;
    }

    fn setHandlers(*_, handlers: (*const NativeHandlers!)?) {
        _.handlers = handlers;
    }

    fn setSocket(*_, socket: WebSocketRc) {
        if (_.socket != null) {
            const old = _.socket;
            _.socket = null;
            unsafe { Bun__WebSocket__rcDrop(old); }
        }
        _.socket = socket;
    }

    /// Release the self-held `Rc<WebSocket>`; caller already holds a ref.
    fn releaseSocket(*_) {
        if (_.socket != null) {
            const held = _.socket;
            _.socket = null;
            unsafe { Bun__WebSocket__rcDrop(held); }
        }
    }

    ~init() {
        _.releaseSocket();
    }
}

/// Native-owned WebSocket handle with deterministic close-on-drop semantics.
pub struct NativeWebSocket {
    socket: WebSocketRc = null,

    /// Connect to `url` with `handlers`. Returns `null` if `url` is not a valid WebSocket URL.
    static fn connect(
        context: WeakDomContext,
        url: BunString,
        handlers: *const NativeHandlers!,
    ): NativeWebSocket? {
        if (unsafe { Bun__WeakDomContext__hasStoppedActiveObjects(context) }) {
            const closed = unsafe { Bun__WebSocket__newClosed(context) };
            return NativeWebSocket{ socket: closed };
        }
        const request = unsafe { Bun__WebSocket__buildDefaultRequest(url) };
        if (request == null) {
            return null;
        }
        const socket = unsafe { Bun__WebSocket__newForDefaultOptions(context, request) };
        if (socket == null) {
            return null;
        }
        unsafe {
            Bun__WebSocket__setNativeHandlers(socket, handlers);
            const self_ref = Bun__WebSocket__rcClone(socket);
            Bun__WebSocket__setNativeSocket(socket, self_ref);
            Bun__WebSocket__connect(socket, request);
        }
        return NativeWebSocket{ socket: socket };
    }

    /// Send a UTF-8 text frame; dropped silently unless the socket is currently `Open`.
    fn sendText(text: BunString) {
        if (_.socket == null) {
            return;
        }
        const cur_state = unsafe { Bun__WebSocket__state(_.socket) };
        if (cur_state != @intFromEnum(State.Open)) {
            return;
        }
        let inline_buf: [1024]u8 = undefined;
        unsafe {
            Bun__WebSocket__sendEncodedFrame(
                _.socket,
                text,
                @intFromEnum(Opcode.Text),
                &inline_buf[0],
                inline_buf.len,
            );
        }
    }

    /// Closes the socket and swaps handlers to `NOBODY` so callbacks hear no more of it.
    ~init() {
        if (_.socket != null) {
            const sock = _.socket;
            _.socket = null;
            const empty_reason: string = "";
            unsafe {
                Bun__WebSocket__setNativeHandlers(sock, &NOBODY);
                Bun__WebSocket__close(sock, false, 0, empty_reason.ptr, 0);
                Bun__WebSocket__rcDrop(sock);
            }
        }
    }
}
