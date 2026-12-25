// Source: bun-v1.5.0 src/runtime/webcore/serializable.rs | Eco: bun-only

//! Structured-clone serialization hooks declared by `bun_jsc::webcore_types::serializable`.

pub type JSValue = i64;
pub type JSGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type BlockListPtr = *!?;
pub type BlobPtr = *!?;
pub type HistogramPtr = *!?;
pub type WriterPtr = *!?;
pub type SharedPtr = *!?;

pub err SerializableError {
    AllocError,
}

/// Native webcore classes that participate in structured clone serialization.
pub enum Class: u8 {
    Blob = 0,
    BlockList = 1,
    Histogram = 2,
}

/// Racy byte cursor passed from structured clone deserialization.
@c pub struct RacyBytes {
    ptr: ([*]const u8!)?,
    len: usize,
    offset: usize,
}

pub @c {
    fn JSC__JsHeap__globalObject(heap: JsHeap): JSGlobalObject;
    fn JSC__JsLocal__new(heap: JsHeap, value: JSValue): JsLocal;

    fn Bun__js_Blob__fromJS(value: JSValue): BlobPtr;
    fn Bun__js_BlockList__fromJS(value: JSValue): BlockListPtr;
    fn Bun__js_BlockList__refFromJS(value: JSValue): BlockListPtr;
    fn Bun__js_BlockList__toJS(list: BlockListPtr, global: JSGlobalObject): JSValue;
    fn Bun__BlockList__ref(list: BlockListPtr): BlockListPtr;
    fn Bun__BlockList__deref(list: BlockListPtr);

    fn Bun__js_Histogram__fromJS(value: JSValue): HistogramPtr;
    fn Bun__Histogram__Shared__new(histogram: HistogramPtr, value: JSValue): SharedPtr;
    fn Bun__Shared__toJS(shared: SharedPtr, heap: JsHeap): JsLocal;
    fn Bun__Shared__drop(shared: SharedPtr);

    fn Bun__Blob__onStructuredCloneSerialize(blob: BlobPtr, writer: WriterPtr): bool;
    fn Bun__Blob__onStructuredCloneDeserialize(
        global: JSGlobalObject,
        src: *RacyBytes!,
        out_value: *JSValue!,
        out_is_oom: *bool!,
    ): bool;
}

/// Ref-counted `BlockList` wrapper cloned across structured clone realms.
pub struct SharedBlockList {
    list: BlockListPtr = null,

    static fn init(list: BlockListPtr): SharedBlockList {
        return SharedBlockList{ list: list };
    }

    fn toJs(heap: JsHeap): JsLocal {
        // SAFETY: only allocates in the target JS heap.
        const global = unsafe { JSC__JsHeap__globalObject(heap) };
        const cloned = unsafe { Bun__BlockList__ref(_.list) };
        const js_val = unsafe { Bun__js_BlockList__toJS(cloned, global) };
        return unsafe { JSC__JsLocal__new(heap, js_val) };
    }

    ~init() {
        if (_.list != null) {
            const p = _.list;
            _.list = null;
            unsafe { Bun__BlockList__deref(p); }
        }
    }
}

/// Discriminant for a boxed `dyn Shared` clone payload.
pub enum SharedKind: u8 {
    Empty = 0,
    BlockList = 1,
    Histogram = 2,
}

/// Owning handle to a shared cloneable object (`SharedBlockList` or `histogram::Shared`).
pub struct SharedClone {
    kind: SharedKind = .Empty,
    block_list: BlockListPtr = null,
    histogram_shared: SharedPtr = null,

    static fn fromBlockList(list: BlockListPtr): SharedClone {
        return SharedClone{
            kind: .BlockList,
            block_list: list,
            histogram_shared: null,
        };
    }

    static fn fromHistogram(shared: SharedPtr): SharedClone {
        return SharedClone{
            kind: .Histogram,
            block_list: null,
            histogram_shared: shared,
        };
    }

    fn toJs(heap: JsHeap): JsLocal {
        if (_.kind == .BlockList) {
            const global = unsafe { JSC__JsHeap__globalObject(heap) };
            const cloned = unsafe { Bun__BlockList__ref(_.block_list) };
            const js_val = unsafe { Bun__js_BlockList__toJS(cloned, global) };
            return unsafe { JSC__JsLocal__new(heap, js_val) };
        }
        if (_.kind == .Histogram) {
            return unsafe { Bun__Shared__toJS(_.histogram_shared, heap) };
        }
        const empty_local: JsLocal = null;
        return empty_local;
    }

    ~init() {
        if (_.kind == .BlockList && _.block_list != null) {
            const p = _.block_list;
            _.block_list = null;
            _.kind = .Empty;
            unsafe { Bun__BlockList__deref(p); }
        } else if (_.kind == .Histogram && _.histogram_shared != null) {
            const p = _.histogram_shared;
            _.histogram_shared = null;
            _.kind = .Empty;
            unsafe { Bun__Shared__drop(p); }
        }
    }
}

/// Classify a JS value into its structured-clone serializable native class, if any.
pub fn bunSerializableClass(value: JSValue): Class? {
    if (unsafe { Bun__js_Blob__fromJS(value) } != null) {
        return .Blob;
    }
    if (unsafe { Bun__js_BlockList__fromJS(value) } != null) {
        return .BlockList;
    }
    if (unsafe { Bun__js_Histogram__fromJS(value) } != null) {
        return .Histogram;
    }
    return null;
}

/// Share a cloneable JS object (`BlockList` or `Histogram`) across structured clones.
pub fn bunShareWithClones(value: JSValue): SharedClone? {
    const list = unsafe { Bun__js_BlockList__refFromJS(value) };
    if (list != null) {
        return SharedClone.fromBlockList(list);
    }
    const histogram = unsafe { Bun__js_Histogram__fromJS(value) };
    if (histogram == null) {
        return null;
    }
    const shared = unsafe { Bun__Histogram__Shared__new(histogram, value) };
    if (shared == null) {
        return null;
    }
    return SharedClone.fromHistogram(shared);
}

/// Serialize a `Blob` JS value into the structured-clone writer.
pub fn bunWriteBlob(value: JSValue, writer: WriterPtr): bool {
    const blob = unsafe { Bun__js_Blob__fromJS(value) };
    if (blob == null) {
        return false;
    }
    // The writer tracks any I/O failure internally.
    * = unsafe { Bun__Blob__onStructuredCloneSerialize(blob, writer) };
    return true;
}

/// Deserialize a `Blob` from structured-clone `RacyBytes`.
/// Returns `error.AllocError` on `OutOfMemory`, `null` on other errors, or the deserialized `JSValue`.
pub fn bunReadBlob(heap: JsHeap, src: *RacyBytes!): (JSValue?)!SerializableError {
    // SAFETY: allocates in heap and may inspect a backing file.
    const global = unsafe { JSC__JsHeap__globalObject(heap) };
    let out_value: JSValue = 0;
    let is_oom: bool = false;
    const ok = unsafe {
        Bun__Blob__onStructuredCloneDeserialize(global, src, &out_value, &is_oom)
    };
    if (!ok) {
        if (is_oom) {
            return error.AllocError;
        }
        return null;
    }
    return out_value;
}
