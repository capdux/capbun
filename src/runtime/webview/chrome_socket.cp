// Source: bun-v1.5.0 src/runtime/webview/chrome_socket.rs | Eco: bun-only

//! Connection to an already-running Chrome instance for `CDP::Transport` (`ChromeBackend.cpp`).

import native_ws from "../webcore/websocket/native.cp";

pub type JsHeap = *!?;
pub type BunString = *!?;
pub type WeakDomContext = *!?;

pub @c {
    fn ChromeSocket__didOpen(cx: *!?);
    fn ChromeSocket__didReceive(cx: *!?, utf8_ptr: ([*]const u8)?, utf8_len: usize);
    fn ChromeSocket__didClose(cx: *!?, code: u16);
    fn Bun__WeakDomContext__ofRealm(heap: JsHeap): WeakDomContext;
    fn Bun__WeakDomContext__deref(ctx: WeakDomContext);
}

/// Owned `ChromeSocket` wrapping a `NativeWebSocket` with deterministic `~init()` teardown.
pub struct ChromeSocket {
    socket: native_ws.NativeWebSocket,

    static fn connect(heap: JsHeap, url: BunString): ChromeSocket? {
        const ctx = unsafe { Bun__WeakDomContext__ofRealm(heap) };
        defer {
            if (ctx != null) { unsafe { Bun__WeakDomContext__deref(ctx); } }
        }
        const handlers = native_ws.NativeHandlers{
            on_open: &onOpen,
            on_text: &onText,
            on_close: &onClose,
        };
        const ws = native_ws.NativeWebSocket.connect(ctx, url, &handlers) ?? return null;
        return ChromeSocket{ socket: move ws };
    }

    fn send(text: BunString) {
        _.socket.sendText(text);
    }

    ~init() {
        _.socket.close();
    }
}

fn onOpen(cx: *!?) {
    unsafe { ChromeSocket__didOpen(cx); }
}

fn onText(cx: *!?, utf8: []const u8) {
    const p: ([*]const u8)? = if (utf8.len == 0) null else utf8.ptr;
    unsafe { ChromeSocket__didReceive(cx, p, utf8.len); }
}

fn onClose(cx: *!?, code: u16) {
    unsafe { ChromeSocket__didClose(cx, code); }
}
