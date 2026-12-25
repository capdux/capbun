// Source: bun-v1.5.0 src/jsc/JSArrayBuffer.rs | Eco: bun-only

//! Safe CP wrapper over JSC `JSArrayBuffer`, `JSArrayBufferView`, `BufferSource`, and `ArrayBufferContents`.

pub type JSGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JSArrayBuffer = *!?;
pub type JSArrayBufferView = *!?;
pub type RawArrayBufferContents = *!?;
pub type BufferSource = *!?;
pub type JSStringView = *!?;
pub type OpaquePtr = *!?;

pub const JS_EMPTY: JsLocal = 0;
pub const JS_TYPE_MIN_TYPED_ARRAY: u8 = 0x26;
pub const JS_TYPE_MAX_TYPED_ARRAY: u8 = 0x34;
pub const JS_TYPE_DATA_VIEW: u8 = 0x34;

pub err JsError {
    Thrown,
    OutOfMemory,
    Terminated,
}

@c pub struct RacyBytes {
    ptr: [*]const u8!? = null,
    len: usize = 0,

    static fn empty(): RacyBytes {
        return RacyBytes{ ptr: null, len: 0 };
    }
}

@c pub struct FfiSlice {
    ptr: [*]const u8!? = null,
    len: usize = 0,

    static fn create(ptr: [*]const u8!?, len: usize): FfiSlice {
        return FfiSlice{ ptr: ptr, len: len };
    }
}

@c pub struct EncodeIntoResult {
    read: usize = 0,
    written: usize = 0,
}

/// The `JSType` of a `JSArrayBufferView`.
@c pub struct ViewType {
    kind: u8 = 0,

    static fn fromJsType(kind: u8): ViewType? {
        if (kind >= JS_TYPE_MIN_TYPED_ARRAY && kind <= JS_TYPE_MAX_TYPED_ARRAY) {
            return ViewType{ kind: kind };
        }
        return null;
    }

    fn elementSize(): u64 {
        return unsafe { JSC__elementSize(_) };
    }

    fn isDataView(): bool {
        return _.kind == JS_TYPE_DATA_VIEW;
    }
}

/// What JavaScript gets for shared memory.
pub enum SharedBytesAs: u8 {
    SharedArrayBuffer = 0,
    Buffer = 1,
}

pub type RacyBytesFn = *const fn (OpaquePtr, RacyBytes);
pub type FillCursorFn = *const fn (OpaquePtr, [*]u8!, usize): usize;

pub @c {
    fn JSC__elementSize(kind: ViewType): u64;
    fn JSC__JSArrayBuffer__byteLength(buffer: JSArrayBuffer): u64;
    fn JSC__JSArrayBuffer__maxByteLength(buffer: JSArrayBuffer): u64;
    fn JSC__JSArrayBuffer__isDetached(buffer: JSArrayBuffer): bool;
    fn JSC__JSArrayBuffer__isShared(buffer: JSArrayBuffer): bool;
    fn JSC__JSArrayBuffer__isResizableOrGrowableShared(buffer: JSArrayBuffer): bool;
    fn JSC__JSArrayBuffer__isWasmMemory(buffer: JSArrayBuffer): bool;
    fn JSC__JSArrayBuffer__tryCopy(buffer: JSArrayBuffer, heap: JsHeap): JSArrayBuffer;
    fn JSC__JSArrayBuffer__tryShareContents(buffer: JSArrayBuffer): RawArrayBufferContents;
    fn JSC__JSArrayBuffer__tryTransferContents(buffer: JSArrayBuffer, global: JSGlobalObject): RawArrayBufferContents;
    fn JSC__JSArrayBuffer__tryCreate(heap: JsHeap, bytes: *const RacyBytes!): JSArrayBuffer;
    fn JSC__JSArrayBuffer__tryCreateResizable(
        heap: JsHeap,
        bytes: *const RacyBytes!,
        max_byte_length: u64,
    ): JSArrayBuffer;
    fn JSC__JSArrayBuffer__tryAdopt(heap: JsHeap, contents: RawArrayBufferContents): JSArrayBuffer;

    fn JSC__JSArrayBufferView__byteOffsetRaw(view: JSArrayBufferView): u64;
    fn JSC__JSArrayBufferView__byteLengthRaw(view: JSArrayBufferView): u64;
    fn JSC__JSArrayBufferView__isDetached(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__isShared(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__isResizableOrGrowableShared(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__isOutOfBounds(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__isAutoLength(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__hasArrayBuffer(view: JSArrayBufferView): bool;
    fn JSC__JSArrayBufferView__buffer(view: JSArrayBufferView, heap: JsHeap): JSArrayBuffer;
    fn JSC__JSArrayBufferView__create(
        heap: JsHeap,
        kind: ViewType,
        buffer: JSArrayBuffer,
        byte_offset: u64,
        length: *const u64!?,
    ): JsLocal;
    fn JSC__JSArrayBufferView__createOfContents(
        heap: JsHeap,
        kind: ViewType,
        contents: RawArrayBufferContents,
        byte_offset: u64,
        length: u64,
    ): JsLocal;
    fn JSC__JSTypedArray__createFromBytes(
        heap: JsHeap,
        kind: ViewType,
        bytes: *const RacyBytes!,
    ): JSArrayBufferView;
    fn JSC__JSTypedArray__copy(source: JSArrayBufferView, heap: JsHeap): JSArrayBufferView;

    fn JSC__BufferSource__copyBytes(source: BufferSource, destination: [*]u8!, capacity: usize): usize;
    fn JSC__BufferSource__contents(source: BufferSource, contents: *RacyBytes!);
    fn JSC__JSArrayBufferView__bytes(view: JSArrayBufferView, length: *usize!): [*]u8!?;
    fn JSC__JSArrayBuffer__adoptAsShared(
        default_realm: JsHeap,
        bytes: *const FfiSlice!,
        as_node_buffer: bool,
    ): JsLocal;
    fn JSC__BufferSource__tryCopyContents(source: BufferSource): RawArrayBufferContents;
    fn JSC__ArrayBufferContents__tryClone(contents: RawArrayBufferContents): RawArrayBufferContents;
    fn JSC__ArrayBufferContents__byteLength(contents: RawArrayBufferContents): usize;
    fn JSC__ArrayBufferContents__delete(contents: RawArrayBufferContents);

    fn Bun__allocUint8ArrayForCopy(global: JSGlobalObject, length: usize, out_ptr: *([*]u8!?)!): JsLocal;

    fn JSC__JSArrayBufferView__jsType(view: JSArrayBufferView): u8;
    fn JSC__JSArrayBufferView__keepAlive(view: JSArrayBufferView);
    fn JSC__BufferSource__keepAlive(source: BufferSource);
    fn JSC__JsLocal__keepAlive(val: JsLocal);
    fn JSC__JsLocal__downcastView(val: JsLocal): JSArrayBufferView;
    fn JSC__JsScope__heap(cx: JsScope): JsHeap;
    fn JSC__JsScope__global(cx: JsScope): JSGlobalObject;
    fn JSC__JsHeap__defaultRealm(heap: JsHeap): JsHeap;
    fn JSC__JsHeap__global(heap: JsHeap): JSGlobalObject;
    fn JSC__JsHeap__takeErrorKind(heap: JsHeap): u8;
    fn JSC__JSStringView__writeUtf8Into(text: JSStringView, dst: [*]u8!?, dst_len: usize): EncodeIntoResult;
    fn JSC__ByteVec__sparePtr(vec: OpaquePtr, out_len: *usize!): [*]u8!?;
    fn JSC__ByteVec__advanceLen(vec: OpaquePtr, written: usize);
}

fn checkHeapError(heap: JsHeap): JsError {
    const code = unsafe { JSC__JsHeap__takeErrorKind(heap) };
    if (code == 2) return error.OutOfMemory;
    if (code == 3) return error.Terminated;
    return error.Thrown;
}

/// The owned memory of an `ArrayBuffer`, between two owners, with deterministic `~init()` cleanup.
pub struct ArrayBufferContents {
    raw: RawArrayBufferContents = null,

    static fn fromRaw(raw: RawArrayBufferContents): ArrayBufferContents? {
        if (raw == null) return null;
        return ArrayBufferContents{ raw: raw };
    }

    fn takeRaw(*_): RawArrayBufferContents {
        const raw = _.raw;
        _.raw = null;
        return raw;
    }

    fn byteLength(): usize {
        if (_.raw == null) return 0;
        return unsafe { JSC__ArrayBufferContents__byteLength(_.raw) };
    }

    /// The same memory if it is shared, a copy if not.
    fn tryClone(): ArrayBufferContents? {
        if (_.raw == null) return null;
        return ArrayBufferContents.fromRaw(unsafe { JSC__ArrayBufferContents__tryClone(_.raw) });
    }

    fn tryIntoJs(*_, heap: JsHeap): BufferHandle? {
        const raw = _.raw;
        _.raw = null;
        if (raw == null) return null;
        const adopted = unsafe { JSC__JSArrayBuffer__tryAdopt(heap, raw) };
        if (adopted == null) return null;
        return BufferHandle{ raw: adopted };
    }

    /// As `ArrayBufferHeap.createView`. The object for its buffer is created when something asks for it.
    fn intoView(
        *_,
        heap: JsHeap,
        kind: ViewType,
        byte_offset: u64,
        length: u64,
    ): JsLocal!JsError {
        const raw = _.raw;
        _.raw = null;
        const val = unsafe {
            JSC__JSArrayBufferView__createOfContents(heap, kind, raw, byte_offset, length)
        };
        if (val == JS_EMPTY) return checkHeapError(heap);
        return val;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { JSC__ArrayBufferContents__delete(_.raw); }
            _.raw = null;
        }
    }
}

/// Handle over a JSC `ArrayBuffer` or `SharedArrayBuffer`.
pub struct BufferHandle {
    raw: JSArrayBuffer = null,

    fn byteLength(): u64 {
        return unsafe { JSC__JSArrayBuffer__byteLength(_.raw) };
    }

    /// `null` if it cannot change its length.
    fn maxByteLength(): u64? {
        if (unsafe { JSC__JSArrayBuffer__isResizableOrGrowableShared(_.raw) }) {
            return unsafe { JSC__JSArrayBuffer__maxByteLength(_.raw) };
        }
        return null;
    }

    fn isDetached(): bool {
        return unsafe { JSC__JSArrayBuffer__isDetached(_.raw) };
    }

    fn isShared(): bool {
        return unsafe { JSC__JSArrayBuffer__isShared(_.raw) };
    }

    fn isWasmMemory(): bool {
        return unsafe { JSC__JSArrayBuffer__isWasmMemory(_.raw) };
    }

    fn tryCopy(heap: JsHeap): BufferHandle? {
        const copied = unsafe { JSC__JSArrayBuffer__tryCopy(_.raw, heap) };
        if (copied == null) return null;
        return BufferHandle{ raw: copied };
    }

    /// Of a `SharedArrayBuffer`.
    fn tryShareContents(): ArrayBufferContents? {
        return ArrayBufferContents.fromRaw(unsafe { JSC__JSArrayBuffer__tryShareContents(_.raw) });
    }

    /// Detaches it, unless native code has pinned it. Then it is a copy.
    fn tryTransferContents(cx: JsScope): ArrayBufferContents? {
        const global = unsafe { JSC__JsScope__global(cx) };
        return ArrayBufferContents.fromRaw(unsafe {
            JSC__JSArrayBuffer__tryTransferContents(_.raw, global)
        });
    }
}

/// Handle over a JSC typed array or `DataView`.
pub struct ViewHandle {
    raw: JSArrayBufferView = null,

    fn viewType(): ViewType {
        return ViewType{ kind: unsafe { JSC__JSArrayBufferView__jsType(_.raw) } };
    }

    /// As it was created.
    fn rawByteOffset(): u64 {
        return unsafe { JSC__JSArrayBufferView__byteOffsetRaw(_.raw) };
    }

    /// As it was created.
    fn rawByteLength(): u64 {
        return unsafe { JSC__JSArrayBufferView__byteLengthRaw(_.raw) };
    }

    fn isDetached(): bool {
        return unsafe { JSC__JSArrayBufferView__isDetached(_.raw) };
    }

    fn isShared(): bool {
        return unsafe { JSC__JSArrayBufferView__isShared(_.raw) };
    }

    /// Whether its buffer can change its length.
    fn isResizable(): bool {
        return unsafe { JSC__JSArrayBufferView__isResizableOrGrowableShared(_.raw) };
    }

    fn isOutOfBounds(): bool {
        return unsafe { JSC__JSArrayBufferView__isOutOfBounds(_.raw) };
    }

    fn isAutoLength(): bool {
        return unsafe { JSC__JSArrayBufferView__isAutoLength(_.raw) };
    }

    /// A typed array gets its `ArrayBuffer` when something asks for it, and its bytes can move there.
    fn hasBuffer(): bool {
        return unsafe { JSC__JSArrayBufferView__hasArrayBuffer(_.raw) };
    }

    fn buffer(cx: JsScope): BufferHandle!JsError {
        const heap = unsafe { JSC__JsScope__heap(cx) };
        return _.askForBuffer(heap);
    }

    fn existingBuffer(heap: JsHeap): (BufferHandle?)!JsError {
        if (!_.hasBuffer()) return null;
        return _.askForBuffer(heap)?;
    }

    fn askForBuffer(heap: JsHeap): BufferHandle!JsError {
        const buf = unsafe { JSC__JSArrayBufferView__buffer(_.raw, heap) };
        if (buf == null) return checkHeapError(heap);
        return BufferHandle{ raw: buf };
    }

    /// As many characters as fit. Unpaired surrogates become U+FFFD.
    fn writeUtf8(cx: JsScope, text: JSStringView): EncodeIntoResult {
        * = cx;
        let length: usize = 0;
        const start = unsafe { JSC__JSArrayBufferView__bytes(_.raw, &length) };
        const result = unsafe { JSC__JSStringView__writeUtf8Into(text, start, length) };
        unsafe { JSC__JSArrayBufferView__keepAlive(_.raw); }
        return result;
    }

    /// Without an `ArrayBuffer`. Aborts if it is a `DataView`, or if its buffer can change its length.
    fn copyTypedArray(heap: JsHeap): ViewHandle!JsError {
        const copied = unsafe { JSC__JSTypedArray__copy(_.raw, heap) };
        if (copied == null) return checkHeapError(heap);
        return ViewHandle{ raw: copied };
    }
}

/// Helper for `JsLocal<FreshIfFillable>`.
pub struct FreshIfFillableHandle {
    raw: JsLocal = JS_EMPTY,

    fn bufferIfView(heap: JsHeap): (BufferHandle?)!JsError {
        const view_raw = unsafe { JSC__JsLocal__downcastView(_.raw) };
        if (view_raw == null) return null;
        const view = ViewHandle{ raw: view_raw };
        return view.askForBuffer(heap)?;
    }
}

/// For bytes that another thread can write meanwhile.
pub struct BufferSourceHandle {
    raw: BufferSource = null,

    fn withRacyBytes(heap: JsHeap, ctx: OpaquePtr, callback: RacyBytesFn) {
        * = heap;
        let bytes = RacyBytes.empty();
        unsafe { JSC__BufferSource__contents(_.raw, &bytes); }
        unsafe { callback(ctx, bytes); }
        unsafe { JSC__BufferSource__keepAlive(_.raw); }
    }

    /// As many as fit. Returns how many.
    fn copyBytesTo(to: []u8): usize {
        if (to.len == 0) return 0;
        return unsafe { JSC__BufferSource__copyBytes(_.raw, to.ptr, to.len) };
    }

    /// As many as `to_vec` has room for, and `max` at most.
    fn appendBytesTo(to_vec: OpaquePtr, max: usize) {
        let spare_len: usize = 0;
        const spare_ptr = unsafe { JSC__ByteVec__sparePtr(to_vec, &spare_len) };
        const room = if (max < spare_len) max else spare_len;
        if (room == 0) return;
        if (dst := spare_ptr) {
            const written = unsafe { JSC__BufferSource__copyBytes(_.raw, dst, room) };
            unsafe { JSC__ByteVec__advanceLen(to_vec, written); }
        }
    }

    fn tryCopyContents(): ArrayBufferContents? {
        return ArrayBufferContents.fromRaw(unsafe { JSC__BufferSource__tryCopyContents(_.raw) });
    }
}

pub struct AllocatedUint8Array {
    array: JsLocal = JS_EMPTY,
    ptr: [*]u8!? = null,
    len: usize = 0,
}

/// Heap-level `ArrayBuffer` and typed-array factory methods.
pub struct ArrayBufferHeap {
    raw: JsHeap = null,

    /// It takes over the allocation of `bytes`, of which there are some.
    fn shareBytes(ptr: [*]const u8!, len: usize, kind: SharedBytesAs): JsLocal!JsError {
        std.debug.assert(len > 0);
        const realm = unsafe { JSC__JsHeap__defaultRealm(_.raw) };
        const slice = FfiSlice.create(ptr, len);
        const val = unsafe {
            JSC__JSArrayBuffer__adoptAsShared(realm, &slice, kind == .Buffer)
        };
        if (val == JS_EMPTY) return checkHeapError(_.raw);
        return val;
    }

    fn tryCreateArrayBuffer(bytes: RacyBytes): BufferHandle? {
        const buf = unsafe { JSC__JSArrayBuffer__tryCreate(_.raw, &bytes) };
        if (buf == null) return null;
        return BufferHandle{ raw: buf };
    }

    fn tryCreateResizableArrayBuffer(bytes: RacyBytes, max_byte_length: u64): BufferHandle? {
        const buf = unsafe { JSC__JSArrayBuffer__tryCreateResizable(_.raw, &bytes, max_byte_length) };
        if (buf == null) return null;
        return BufferHandle{ raw: buf };
    }

    /// `null` if that is no part of `buffer`. Aborts without a `length` unless `buffer` can change its length.
    fn createView(
        kind: ViewType,
        buffer: BufferHandle,
        byte_offset: u64,
        length: u64?,
    ): JsLocal!JsError {
        let len_storage: u64 = 0;
        let len_ptr: *const u64!? = null;
        if (l := length) {
            len_storage = l;
            len_ptr = unsafe { &len_storage };
        }
        const val = unsafe {
            JSC__JSArrayBufferView__create(_.raw, kind, buffer.raw, byte_offset, len_ptr)
        };
        if (val == JS_EMPTY) return checkHeapError(_.raw);
        return val;
    }

    /// JavaScript only gets the array once all of the bytes are written.
    fn allocateUint8Array(length: usize): AllocatedUint8Array!JsError {
        let start: [*]u8!? = null;
        const global = unsafe { JSC__JsHeap__global(_.raw) };
        const array = unsafe { Bun__allocUint8ArrayForCopy(global, length, &start) };
        if (array == JS_EMPTY) return checkHeapError(_.raw);
        return AllocatedUint8Array{ array: array, ptr: start, len: length };
    }

    /// Aborts unless `fill` writes `length` bytes.
    fn createUint8ArrayWith(length: usize, ctx: OpaquePtr, fill: FillCursorFn): JsLocal!JsError {
        const allocated = _.allocateUint8Array(length)?;
        let written: usize = 0;
        if (dst := allocated.ptr) {
            written = unsafe { fill(ctx, dst, allocated.len) };
        }
        std.debug.assert(written == length);
        unsafe { JSC__JsLocal__keepAlive(allocated.array); }
        return allocated.array;
    }

    /// Without an `ArrayBuffer`. Aborts if `kind` is that of a `DataView`.
    fn createTypedArray(kind: ViewType, bytes: RacyBytes): ViewHandle!JsError {
        const view = unsafe { JSC__JSTypedArray__createFromBytes(_.raw, kind, &bytes) };
        if (view == null) return checkHeapError(_.raw);
        return ViewHandle{ raw: view };
    }
}
