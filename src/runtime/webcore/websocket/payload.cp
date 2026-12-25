// Source: bun-v1.5.0 src/runtime/webcore/websocket/payload.rs | Eco: bun-only

//! `(BufferSource or Blob or USVString)` payload extraction for WebSocket send/ping/pong.

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JSString = *!?;
pub type JSStringView = *!?;
pub type JSArrayBufferView = *!?;
pub type JSArrayBuffer = *!?;
pub type BufferSource = *!?;
pub type BlobGuard = *!?;

pub err PayloadError {
    PendingException,
    InvalidArguments,
    BlobNotInMemory,
    AllocError,
}

/// Buffer acceptance policy for WebSocket payload conversion.
pub enum Accept: u8 {
    /// As WebIDL: neither shared nor resizable.
    FixedBuffers = 0,
    AnyBuffer = 1,
}

/// Discriminant for `Payload`.
pub enum PayloadKind: u8 {
    Empty = 0,
    /// Unpaired surrogates are replaced when encoded.
    Text = 1,
    Buffer = 2,
    Blob = 3,
    Copied = 4,
}

/// Read-only view yielded to payload consumers (`Copy<'_>` equivalent).
pub enum CopyViewKind: u8 {
    Text = 0,
    Bytes = 1,
}

pub struct CopyView {
    kind: CopyViewKind = .Bytes,
    text: JSStringView = null,
    bytes_ptr: ([*]const u8!)? = null,
    bytes_len: usize = 0,

    fn contentLen(): usize {
        if (_.kind == .Text && _.text != null) {
            return unsafe { Bun__JSStringView__contentLen(_.text) };
        }
        return _.bytes_len;
    }

    fn asBytes(): []const u8 {
        if (p := _.bytes_ptr) {
            if (_.bytes_len > 0) {
                return unsafe { p[0.._.bytes_len] };
            }
        }
        return "";
    }
}

pub @c {
    fn Bun__JsScope__heap(cx: JsScope): JsHeap;
    fn Bun__JsLocal__asString(value: JsLocal): JSString;
    fn Bun__JsLocal__toUsvString(value: JsLocal, cx: JsScope): JSString;
    fn Bun__JSString__view(text: JSString, heap: JsHeap): JSStringView;
    fn Bun__JSStringView__contentLen(view: JSStringView): usize;
    fn Bun__JSStringView__drop(view: JSStringView);

    fn Bun__JsLocal__downcastArrayBufferView(value: JsLocal): JSArrayBufferView;
    fn Bun__JSArrayBufferView__isShared(view: JSArrayBufferView): bool;
    fn Bun__JSArrayBufferView__isResizable(view: JSArrayBufferView): bool;
    fn Bun__JSArrayBufferView__upcast(view: JSArrayBufferView): BufferSource;

    fn Bun__JsLocal__downcastArrayBuffer(value: JsLocal): JSArrayBuffer;
    fn Bun__JSArrayBuffer__isShared(buf: JSArrayBuffer): bool;
    fn Bun__JSArrayBuffer__hasMaxByteLength(buf: JSArrayBuffer): bool;
    fn Bun__JSArrayBuffer__upcast(buf: JSArrayBuffer): BufferSource;

    fn Bun__BufferSource__racyByteLen(buffer: BufferSource, heap: JsHeap): usize;
    fn Bun__BufferSource__copyBytesTo(buffer: BufferSource, dst: [*]u8!, len: usize): usize;
    fn Bun__BufferSource__bytesPtr(buffer: BufferSource, heap: JsHeap, out_len: *usize!): ([*]const u8!)?;
    fn Bun__BufferSource__drop(buffer: BufferSource);

    fn Bun__JsLocal__asBlobRef(value: JsLocal): BlobGuard;
    fn Bun__BlobGuard__hasInMemoryView(blob: BlobGuard): bool;
    fn Bun__BlobGuard__sharedView(blob: BlobGuard, out_len: *usize!): ([*]const u8!)?;
    fn Bun__BlobGuard__drop(blob: BlobGuard);

    fn Bun__JsHeap__throwInvalidWebSocketArg(
        heap: JsHeap,
        function_ptr: [*]const u8!,
        function_len: usize,
        expected_ptr: [*]const u8!,
        expected_len: usize,
    );
    fn Bun__JsHeap__throwBlobNotInMemory(
        heap: JsHeap,
        function_ptr: [*]const u8!,
        function_len: usize,
    );

    fn Bun__PayloadBuf__alloc(cap: usize): ([*]u8!)?;
    fn Bun__PayloadBuf__free(ptr: ([*]u8!)?, cap: usize);
}

/// Owned byte buffer (`Vec<u8>`) for snapshotting shared buffers safely, freed in `~init()`.
pub struct CopiedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): CopiedBytes {
        return CopiedBytes{ ptr: null, len: 0, cap: 0 };
    }

    static fn tryAllocExact(cap: usize): CopiedBytes!PayloadError {
        if (cap == 0) {
            return CopiedBytes.empty();
        }
        const mem = unsafe { Bun__PayloadBuf__alloc(cap) };
        if (mem == null) {
            return error.AllocError;
        }
        return CopiedBytes{ ptr: mem, len: 0, cap: cap };
    }

    fn asSlice(): []const u8 {
        if (p := _.ptr) {
            if (_.len > 0) {
                return unsafe { p[0.._.len] };
            }
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            const cap = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            if (cap > 0) {
                unsafe { Bun__PayloadBuf__free(p, cap); }
            }
        }
    }
}

/// Normalized WebSocket payload (`Text | Buffer | Blob | Copied`, corresponding to Rust `Payload`)
/// with deterministic RAII cleanup.
pub struct WebSocketPayload {
    kind: PayloadKind = .Empty,
    text: JSStringView = null,
    buffer: BufferSource = null,
    blob: BlobGuard = null,
    copied: CopiedBytes = CopiedBytes.empty(),

    static fn fromJs(
        cx: JsScope,
        value: JsLocal,
        function_name: string,
        accept: Accept,
    ): WebSocketPayload!PayloadError {
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const str_val = unsafe { Bun__JsLocal__asString(value) };
        if (str_val != null) {
            const str_view = unsafe { Bun__JSString__view(str_val, heap) };
            if (str_view == null) {
                return error.PendingException;
            }
            return WebSocketPayload{
                kind: .Text,
                text: str_view,
                buffer: null,
                blob: null,
                copied: CopiedBytes.empty(),
            };
        }

        let buffer: BufferSource = null;
        let is_shared: bool = false;
        let is_resizable: bool = false;
        let expected: string = "";

        const ab_view = unsafe { Bun__JsLocal__downcastArrayBufferView(value) };
        if (ab_view != null) {
            is_shared = unsafe { Bun__JSArrayBufferView__isShared(ab_view) };
            is_resizable = unsafe { Bun__JSArrayBufferView__isResizable(ab_view) };
            buffer = unsafe { Bun__JSArrayBufferView__upcast(ab_view) };
            expected = "ArrayBufferView";
        } else {
            const ab = unsafe { Bun__JsLocal__downcastArrayBuffer(value) };
            if (ab != null) {
                is_shared = unsafe { Bun__JSArrayBuffer__isShared(ab) };
                is_resizable = unsafe { Bun__JSArrayBuffer__hasMaxByteLength(ab) };
                buffer = unsafe { Bun__JSArrayBuffer__upcast(ab) };
                expected = "ArrayBuffer";
            } else {
                return WebSocketPayload.fromBlobOrOther(cx, value, function_name);
            }
        }

        if (accept == .FixedBuffers && (is_shared || is_resizable)) {
            unsafe {
                Bun__JsHeap__throwInvalidWebSocketArg(
                    heap,
                    function_name.ptr,
                    function_name.len,
                    expected.ptr,
                    expected.len,
                );
                if (buffer != null) {
                    Bun__BufferSource__drop(buffer);
                }
            }
            return error.InvalidArguments;
        }

        if (!is_shared) {
            return WebSocketPayload{
                kind: .Buffer,
                text: null,
                buffer: buffer,
                blob: null,
                copied: CopiedBytes.empty(),
            };
        }

        const length = unsafe { Bun__BufferSource__racyByteLen(buffer, heap) };
        let copy = CopiedBytes.tryAllocExact(length) catch |e| {
            if (buffer != null) {
                unsafe { Bun__BufferSource__drop(buffer); }
            }
            return e;
        };
        if (p := copy.ptr) {
            copy.len = unsafe { Bun__BufferSource__copyBytesTo(buffer, p, length) };
        }
        if (buffer != null) {
            unsafe { Bun__BufferSource__drop(buffer); }
        }
        return WebSocketPayload{
            kind: .Copied,
            text: null,
            buffer: null,
            blob: null,
            copied: move copy,
        };
    }

    static fn fromBlobOrOther(
        cx: JsScope,
        value: JsLocal,
        function_name: string,
    ): WebSocketPayload!PayloadError {
        const heap = unsafe { Bun__JsScope__heap(cx) };
        const blob = unsafe { Bun__JsLocal__asBlobRef(value) };
        if (blob != null) {
            if (unsafe { Bun__BlobGuard__hasInMemoryView(blob) }) {
                return WebSocketPayload{
                    kind: .Blob,
                    text: null,
                    buffer: null,
                    blob: blob,
                    copied: CopiedBytes.empty(),
                };
            }
            unsafe {
                Bun__BlobGuard__drop(blob);
                Bun__JsHeap__throwBlobNotInMemory(heap, function_name.ptr, function_name.len);
            }
            return error.BlobNotInMemory;
        }

        const usv = unsafe { Bun__JsLocal__toUsvString(value, cx) };
        if (usv == null) {
            return error.PendingException;
        }
        const str_view = unsafe { Bun__JSString__view(usv, heap) };
        if (str_view == null) {
            return error.PendingException;
        }
        return WebSocketPayload{
            kind: .Text,
            text: str_view,
            buffer: null,
            blob: null,
            copied: CopiedBytes.empty(),
        };
    }

    /// Borrow a read-only `CopyView` of this payload for encoding or inspection.
    fn view(heap: JsHeap): CopyView {
        if (_.kind == .Text) {
            return CopyView{
                kind: .Text,
                text: _.text,
                bytes_ptr: null,
                bytes_len: 0,
            };
        }
        if (_.kind == .Buffer) {
            let out_len: usize = 0;
            const ptr = unsafe { Bun__BufferSource__bytesPtr(_.buffer, heap, &out_len) };
            return CopyView{
                kind: .Bytes,
                text: null,
                bytes_ptr: ptr,
                bytes_len: out_len,
            };
        }
        if (_.kind == .Blob) {
            let out_len: usize = 0;
            const ptr = unsafe { Bun__BlobGuard__sharedView(_.blob, &out_len) };
            return CopyView{
                kind: .Bytes,
                text: null,
                bytes_ptr: ptr,
                bytes_len: out_len,
            };
        }
        if (_.kind == .Copied) {
            const slice = _.copied.asSlice();
            return CopyView{
                kind: .Bytes,
                text: null,
                bytes_ptr: slice.ptr,
                bytes_len: slice.len,
            };
        }
        return CopyView{
            kind: .Bytes,
            text: null,
            bytes_ptr: null,
            bytes_len: 0,
        };
    }

    fn byteLength(heap: JsHeap): usize {
        const v = _.view(heap);
        return v.contentLen();
    }

    ~init() {
        if (_.kind == .Text && _.text != null) {
            const t = _.text;
            _.text = null;
            _.kind = .Empty;
            unsafe { Bun__JSStringView__drop(t); }
        } else if (_.kind == .Buffer && _.buffer != null) {
            const b = _.buffer;
            _.buffer = null;
            _.kind = .Empty;
            unsafe { Bun__BufferSource__drop(b); }
        } else if (_.kind == .Blob && _.blob != null) {
            const bl = _.blob;
            _.blob = null;
            _.kind = .Empty;
            unsafe { Bun__BlobGuard__drop(bl); }
        } else if (_.kind == .Copied) {
            _.kind = .Empty;
            _.copied.~init();
        }
    }
}
