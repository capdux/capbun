// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/copier.rs | Eco: bun-only

//! `structuredClone(value)` without the bytes in between, for what takes no JavaScript to read.
//! Implements both flat fast-path cloning and full cyclic object-graph cloning with deterministic `~init()` RAII.

pub type JsHeap = *!?;
pub type DirectValue = i64;
pub type JsLocal = i64;
pub type JsObject = *!?;
pub type JsFinalObject = *!?;
pub type JsCompiledObject = *!?;
pub type JsArray = *!?;
pub type JsMap = *!?;
pub type JsSet = *!?;
pub type JsString = *!?;
pub type JsBigInt = *!?;
pub type JsArrayBuffer = *!?;
pub type JsArrayBufferView = *!?;
pub type JsRegExpObject = *!?;
pub type JsDomException = *!?;
pub type JsMapOrSetIterator = *!?;
pub type ShapeHandle = *!?;
pub type MarkedListHandle = *!?;
pub type MarkedValuesHandle = *!?;
pub type IdentitiesHandle = *!?;
pub type AddressesHandle = *!?;
pub type ScratchHandle = *!?;
pub type ResolvedStringHandle = *!?;

pub const MAX_DEPTH: u32 = 1000;
/// Half of what a message can hold.
pub const MAX_BUFFER_BYTES: u64 = 1 << 30;
/// Of long ones. A message has only one copy of those that are the same.
pub const MAX_SUBSTRING_BYTES: usize = 1 << 24;
pub const LONG_STRING: usize = 256;
pub const MAX_KEPT_ITEMS: usize = 1 << 12;
pub const STEPS_PER_POLL: u32 = 1 << 16;

pub const LISTING_OF_STRUCTURE: u8 = 0;

pub const CLASS_NONE: u8 = 0;
pub const CLASS_DATE: u8 = 1;
pub const CLASS_DOM_EXCEPTION: u8 = 2;
pub const CLASS_BOXED: u8 = 3;

pub const KIND_EMPTY: u8 = 0;
pub const KIND_IMMEDIATE: u8 = 1;
pub const KIND_STRING: u8 = 2;
pub const KIND_BIG_INT: u8 = 3;
pub const KIND_FINAL_OBJECT: u8 = 4;
pub const KIND_COMPILED_OBJECT: u8 = 5;
pub const KIND_ARRAY: u8 = 6;
pub const KIND_MAP: u8 = 7;
pub const KIND_SET: u8 = 8;
pub const KIND_BUFFER: u8 = 9;
pub const KIND_VIEW: u8 = 10;
pub const KIND_REG_EXP: u8 = 11;
pub const KIND_OTHER_OBJECT: u8 = 12;
pub const KIND_UNSUPPORTED: u8 = 13;

pub err CopyError {
    /// Nothing that JavaScript can see has happened (`GAVE_UP`).
    Suspended,
    Exception,
    Termination,
    OutOfMemory,
}

pub @c {
    // ── Stack & heap allocation / termination polling ──
    fn SCC__StackCheck__init(): usize;
    fn SCC__StackCheck__isSafeToRecurse(base: usize): bool;
    fn SCC__JsHeap__checkBeforeAllocating(heap: JsHeap): u8;
    fn SCC__poll(heap: JsHeap, step: u32): u8;

    // ── Thread-local Copier Scratch pool ──
    fn SCC__Scratch__take(out_err: *u8!): ScratchHandle;
    fn SCC__Scratch__put(scratch: ScratchHandle);
    fn SCC__Scratch__reset(scratch: ScratchHandle);
    fn SCC__Scratch__clear(scratch: ScratchHandle);
    fn SCC__Scratch__substringsLen(scratch: ScratchHandle): usize;
    fn SCC__Scratch__identitiesFind(scratch: ScratchHandle, sources: MarkedListHandle, addr: usize, out_found: *bool!): u32;
    fn SCC__Scratch__identitiesFindOrPush(scratch: ScratchHandle, sources: MarkedListHandle, source: JsObject, out_found: *bool!): u32;
    fn SCC__Scratch__structuresFind(scratch: ScratchHandle, id: usize, out_found: *bool!): u32;
    fn SCC__Scratch__structuresFindOrPush(scratch: ScratchHandle, id: usize, out_found: *bool!): u32;
    fn SCC__Scratch__substringsFindOrPush(scratch: ScratchHandle, addr: usize, out_found: *bool!): u32;

    // ── MarkedList / MarkedValues GC-rooted arenas ──
    fn SCC__MarkedList__create(heap: JsHeap): MarkedListHandle;
    fn SCC__MarkedList__destroy(list: MarkedListHandle);
    fn SCC__MarkedList__len(list: MarkedListHandle): usize;
    fn SCC__MarkedList__getObject(list: MarkedListHandle, index: usize, out_found: *bool!): JsLocal;
    fn SCC__MarkedList__getShape(list: MarkedListHandle, index: usize): ShapeHandle;
    fn SCC__MarkedList__getString(list: MarkedListHandle, index: usize): JsString;
    fn SCC__MarkedList__pushLocal(list: MarkedListHandle, val: JsLocal);
    fn SCC__MarkedList__pushNotFillable(list: MarkedListHandle, val: JsLocal);
    fn SCC__MarkedList__pushShape(list: MarkedListHandle, shape: ShapeHandle);
    fn SCC__MarkedList__pushString(list: MarkedListHandle, s: JsString);

    fn SCC__MarkedValues__create(heap: JsHeap): MarkedValuesHandle;
    fn SCC__MarkedValues__destroy(list: MarkedValuesHandle);
    fn SCC__MarkedValues__len(list: MarkedValuesHandle): usize;
    fn SCC__MarkedValues__tryPush(list: MarkedValuesHandle, val: JsLocal): u8;

    // ── Value classification & conversion ──
    fn SCC__Kind__ifCommon(value: DirectValue, out_ptr: *(*!?)!): u8;
    fn SCC__Kind__of(value: DirectValue, out_ptr: *(*!?)!): u8;
    fn SCC__JsLocal__number(val: f64): JsLocal;
    fn SCC__JsLocal__toObject(value: JsLocal, heap: JsHeap, out_err: *u8!): JsLocal;
    fn SCC__JsObject__address(obj: JsObject): usize;
    fn SCC__JsObject__asValue(obj: JsObject): JsLocal;
    fn SCC__JsObject__isMarkedAsUncloneable(obj: JsObject, heap: JsHeap): bool;
    fn SCC__JsObject__tryCopyEnumerableProperties(obj: JsObject, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__JsObject__mayHaveEnumerableNames(obj: JsObject): bool;

    // ── JSFinalObject / InlineSlots / JSCompiledObject ──
    fn SCC__InlineSlots__count(obj: JsFinalObject): u32;
    fn SCC__InlineSlots__areAll(obj: JsFinalObject): bool;
    fn SCC__InlineSlots__get(obj: JsFinalObject, slot: u32): DirectValue;
    fn SCC__InlineSlots__setFresh(copy: JsLocal, heap: JsHeap, slot: u32, val: JsLocal);

    fn SCC__FinalObject__structureId(obj: JsFinalObject): u32;
    fn SCC__FinalObject__shapeForCopy(obj: JsFinalObject, heap: JsHeap): ShapeHandle;
    fn SCC__FinalObject__tryCopy(obj: JsFinalObject, heap: JsHeap, shape: ShapeHandle, out_found: *bool!): JsLocal;
    fn SCC__FinalObject__tryCopySlots(obj: JsFinalObject, heap: JsHeap, shape: ShapeHandle, out_found: *bool!): JsLocal;
    fn SCC__FinalObject__listing(obj: JsFinalObject): u8;
    fn SCC__FreshFinalObject__shape(copy: JsLocal): ShapeHandle;
    fn SCC__FreshFinalObject__asSeen(copy: JsLocal): JsFinalObject;
    fn SCC__FreshFinalObject__outOfLineRange(obj: JsFinalObject, out_start: *i32!, out_end: *i32!);
    fn SCC__FinalObject__slot(obj: JsFinalObject, slot: i32): DirectValue;
    fn SCC__FreshFinalObject__setSlot(copy: JsLocal, heap: JsHeap, slot: i32, val: JsLocal);

    fn SCC__CompiledObject__tryCopyFlat(obj: JsCompiledObject, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__CompiledObject__tryCopy(obj: JsCompiledObject, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__CompiledObject__rememberStructureOfCopy(obj: JsCompiledObject, heap: JsHeap, copy: JsLocal);

    // ── JSArray ──
    fn SCC__Array__holdsNumbers(arr: JsArray): bool;
    fn SCC__Array__tryCopy(arr: JsArray, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__FreshArray__canHoldCells(copy: JsLocal): bool;
    fn SCC__FreshArray__length(copy: JsLocal): u32;
    fn SCC__FreshArray__directElement(copy: JsLocal, index: u32): DirectValue;
    fn SCC__FreshArray__putElement(copy: JsLocal, heap: JsHeap, index: u32, val: JsLocal): u8;

    // ── JSMap / JSSet / Iterator ──
    fn SCC__Map__tryCopy(map: JsMap, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__Map__entries(map: JsMap, heap: JsHeap): JsMapOrSetIterator;
    fn SCC__Heap__createMap(heap: JsHeap): JsLocal;
    fn SCC__FreshMap__addAll(copy: JsLocal, heap: JsHeap, entries: MarkedValuesHandle, start: usize): u8;
    fn SCC__Set__tryCopy(set: JsSet, heap: JsHeap, out_found: *bool!): JsLocal;
    fn SCC__Set__keys(set: JsSet, heap: JsHeap): JsMapOrSetIterator;
    fn SCC__Heap__createSet(heap: JsHeap): JsLocal;
    fn SCC__FreshSet__addAll(copy: JsLocal, heap: JsHeap, entries: MarkedValuesHandle, start: usize): u8;
    fn SCC__MapOrSetIter__nextUpcoming(iter: JsMapOrSetIterator, heap: JsHeap, out_key: *JsLocal!, out_has_val: *bool!, out_val: *JsLocal!): bool;
    fn SCC__MapOrSetIter__next(iter: JsMapOrSetIterator, heap: JsHeap, out_key: *JsLocal!, out_has_val: *bool!, out_val: *JsLocal!): bool;

    // ── RegExp / Date / DOMException / Boxed ──
    fn SCC__RegExp__copy(re: JsRegExpObject, heap: JsHeap): JsLocal;
    fn SCC__OtherObject__classify(obj: JsObject, out_time: *f64!, out_exception: *JsDomException!, out_boxed: *JsLocal!): u8;
    fn SCC__Heap__createDate(heap: JsHeap, time: f64): JsLocal;
    fn SCC__DOMException__clone(exception: JsDomException, heap: JsHeap): JsLocal;

    // ── JSString ──
    fn SCC__String__ownsItsCharacters(s: JsString): bool;
    fn SCC__String__address(s: JsString): usize;
    fn SCC__String__asValue(s: JsString): JsLocal;
    fn SCC__String__resolve(s: JsString, heap: JsHeap, out_byte_len: *usize!, out_err: *u8!): ResolvedStringHandle;
    fn SCC__String__releaseResolved(resolved: ResolvedStringHandle);
    fn SCC__Heap__copyText(heap: JsHeap, resolved: ResolvedStringHandle, out_err: *u8!): JsString;

    // ── JSArrayBuffer / JSArrayBufferView ──
    fn SCC__Buffer__isDetached(buf: JsArrayBuffer): bool;
    fn SCC__Buffer__isShared(buf: JsArrayBuffer): bool;
    fn SCC__Buffer__hasMaxByteLength(buf: JsArrayBuffer): bool;
    fn SCC__Buffer__byteLength(buf: JsArrayBuffer): u64;
    fn SCC__Buffer__tryCopy(buf: JsArrayBuffer, heap: JsHeap): JsArrayBuffer;
    fn SCC__Buffer__asValue(buf: JsArrayBuffer): JsLocal;
    fn SCC__Copy__bufferIfView(copy: JsLocal, heap: JsHeap, out_err: *u8!): JsArrayBuffer;
    fn SCC__Copy__downcastBuffer(copy: JsLocal): JsArrayBuffer;

    fn SCC__View__viewType(view: JsArrayBufferView): u8;
    fn SCC__View__isDataView(view_type: u8): bool;
    fn SCC__View__elementSize(view_type: u8): u64;
    fn SCC__View__rawByteLength(view: JsArrayBufferView): u64;
    fn SCC__View__rawByteOffset(view: JsArrayBufferView): u64;
    fn SCC__View__existingBuffer(view: JsArrayBufferView, heap: JsHeap, out_err: *u8!): JsArrayBuffer;
    fn SCC__View__copyTypedArray(view: JsArrayBufferView, heap: JsHeap, out_err: *u8!): JsLocal;
    fn SCC__Heap__createView(heap: JsHeap, view_type: u8, buf: JsArrayBuffer, offset: u64, length: u64, out_err: *u8!): JsLocal;
}

fn checkErrCode(code: u8)!CopyError {
    if (code == 0) return;
    if (code == 1) return error.Suspended;
    if (code == 2) return error.Exception;
    if (code == 3) return error.Termination;
    return error.OutOfMemory;
}

/// RAII wrapper for a resolved JSString view; releases in `~init()`.
pub struct ResolvedStringGuard {
    raw: ResolvedStringHandle = null,
    byte_length: usize = 0,

    ~init() {
        if (_.raw != null) {
            unsafe { SCC__String__releaseResolved(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII guard for the thread-local Copier `Scratch`; finishes and returns it to the pool in `~init()`.
pub struct ScratchGuard {
    raw: ScratchHandle = null,
    finished: bool = false,

    static fn take(): ScratchGuard!CopyError {
        let err_code: u8 = 0;
        const raw = unsafe { SCC__Scratch__take(&err_code) };
        checkErrCode(err_code)?;
        return ScratchGuard{ raw: raw, finished: false };
    }

    fn finish(*_, object_count: usize) {
        if (_.raw == null) return;
        const sub_len = unsafe { SCC__Scratch__substringsLen(_.raw) };
        if (object_count + sub_len > MAX_KEPT_ITEMS) {
            unsafe { SCC__Scratch__reset(_.raw); }
        } else {
            unsafe { SCC__Scratch__clear(_.raw); }
        }
        _.finished = true;
    }

    ~init() {
        if (_.raw != null) {
            if (!_.finished) {
                unsafe { SCC__Scratch__clear(_.raw); }
            }
            unsafe { SCC__Scratch__put(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII scope owning all 5 GC-rooted marked lists for a single `tryCopyGraph` invocation.
pub struct Rooted {
    sources: MarkedListHandle = null,
    copies: MarkedListHandle = null,
    shapes: MarkedListHandle = null,
    strings: MarkedListHandle = null,
    entries: MarkedValuesHandle = null,

    static fn create(heap: JsHeap): Rooted {
        return Rooted{
            sources: unsafe { SCC__MarkedList__create(heap) },
            copies: unsafe { SCC__MarkedList__create(heap) },
            shapes: unsafe { SCC__MarkedList__create(heap) },
            strings: unsafe { SCC__MarkedList__create(heap) },
            entries: unsafe { SCC__MarkedValues__create(heap) },
        };
    }

    fn sourcesLen(): usize {
        if (_.sources == null) return 0;
        return unsafe { SCC__MarkedList__len(_.sources) };
    }

    ~init() {
        if (_.entries != null) {
            unsafe { SCC__MarkedValues__destroy(_.entries); }
            _.entries = null;
        }
        if (_.strings != null) {
            unsafe { SCC__MarkedList__destroy(_.strings); }
            _.strings = null;
        }
        if (_.shapes != null) {
            unsafe { SCC__MarkedList__destroy(_.shapes); }
            _.shapes = null;
        }
        if (_.copies != null) {
            unsafe { SCC__MarkedList__destroy(_.copies); }
            _.copies = null;
        }
        if (_.sources != null) {
            unsafe { SCC__MarkedList__destroy(_.sources); }
            _.sources = null;
        }
    }
}

pub struct KindInfo {
    tag: u8 = KIND_UNSUPPORTED,
    ptr: *!? = null,
    value: DirectValue = 0,

    static fn of(value: DirectValue): KindInfo {
        let ptr: *!? = null;
        const tag = unsafe { SCC__Kind__of(value, &ptr) };
        return KindInfo{ tag: tag, ptr: ptr, value: value };
    }

    static fn ifCommon(value: DirectValue): KindInfo? {
        let ptr: *!? = null;
        const tag = unsafe { SCC__Kind__ifCommon(value, &ptr) };
        if (tag == KIND_UNSUPPORTED) return null;
        return KindInfo{ tag: tag, ptr: ptr, value: value };
    }
}

/// What x64 makes of `0 / 0`. The engine lets in no NaN from elsewhere.
fn isNegativeNan(value: JsLocal): bool {
    const bits: u64 = @bitCast(value);
    return (bits >> 48) == 0xFFFA;
}

/// Whether a copy of what holds it has the same.
fn canStay(kind: KindInfo): bool {
    if (kind.tag == KIND_IMMEDIATE) {
        return !isNegativeNan(kind.value);
    }
    if (kind.tag == KIND_EMPTY || kind.tag == KIND_BIG_INT) {
        return true;
    }
    if (kind.tag == KIND_STRING) {
        return unsafe { SCC__String__ownsItsCharacters(kind.ptr) };
    }
    return false;
}

/// `null` unless all its members can stay.
fn tryCopyFlat(heap: JsHeap, kind: KindInfo): JsLocal? {
    if (kind.tag == KIND_FINAL_OBJECT) {
        const source: JsFinalObject = kind.ptr;
        if (!unsafe { SCC__InlineSlots__areAll(source) }) {
            return null;
        }
        const count = unsafe { SCC__InlineSlots__count(source) };
        let i: u32 = 0;
        while (i < count) : (i += 1) {
            const slot_val = unsafe { SCC__InlineSlots__get(source, i) };
            if (!canStay(KindInfo.of(slot_val))) {
                return null;
            }
        }
        const shape = unsafe { SCC__FinalObject__shapeForCopy(source, heap) };
        if (shape == null) return null;
        let ok = false;
        const copy = unsafe { SCC__FinalObject__tryCopy(source, heap, shape, &ok) };
        if (!ok) return null;
        return copy;
    }
    if (kind.tag == KIND_ARRAY) {
        const source: JsArray = kind.ptr;
        if (unsafe { SCC__Array__holdsNumbers(source) } && !unsafe { SCC__JsObject__mayHaveEnumerableNames(source) }) {
            let ok = false;
            const copy = unsafe { SCC__Array__tryCopy(source, heap, &ok) };
            if (!ok) return null;
            return copy;
        }
        return null;
    }
    if (kind.tag == KIND_COMPILED_OBJECT) {
        const source: JsCompiledObject = kind.ptr;
        let ok = false;
        const copy = unsafe { SCC__CompiledObject__tryCopyFlat(source, heap, &ok) };
        if (!ok) return null;
        return copy;
    }
    return null;
}

/// `null` if it takes a `Message`.
pub fn tryCopy(heap: JsHeap, value: JsLocal): (JsLocal?)!CopyError {
    const kind = KindInfo.of(value);
    if (canStay(kind)) {
        return value;
    }
    checkErrCode(unsafe { SCC__JsHeap__checkBeforeAllocating(heap) })?;
    if (flat := tryCopyFlat(heap, kind)) {
        return flat;
    }
    return tryCopyGraph(heap, value);
}

fn tryCopyGraph(heap: JsHeap, value: JsLocal): (JsLocal?)!CopyError {
    let scratch = ScratchGuard.take()?;
    const rooted = Rooted.create(heap);
    let copier = Copier{
        heap: heap,
        stack_base: unsafe { SCC__StackCheck__init() },
        depth: 0,
        buffer_bytes: 0,
        substring_bytes: 0,
        recent_shapes: [ null, null, null, null ],
        sources: rooted.sources,
        copies: rooted.copies,
        shapes: rooted.shapes,
        strings: rooted.strings,
        entries: rooted.entries,
        scratch: scratch.raw,
    };
    const copied = copier.copyValue(value) catch |e| {
        scratch.finish(rooted.sourcesLen());
        if (e == error.Suspended) {
            return null;
        }
        return e;
    };
    scratch.finish(rooted.sourcesLen());
    return copied;
}

pub struct Copier {
    heap: JsHeap = null,
    stack_base: usize = 0,
    depth: u32 = 0,
    buffer_bytes: u64 = 0,
    substring_bytes: usize = 0,
    /// Of sources whose copies have the same.
    recent_shapes: [4]ShapeHandle = [ null, null, null, null ],
    sources: MarkedListHandle = null,
    /// As `sources`. For a buffer, it can be the typed array that has not been asked for its buffer yet.
    copies: MarkedListHandle = null,
    /// As `scratch.structures`, which are of sources whose copies cannot have the same.
    shapes: MarkedListHandle = null,
    /// For each of `scratch.substrings`, it and its copy.
    strings: MarkedListHandle = null,
    entries: MarkedValuesHandle = null,
    scratch: ScratchHandle = null,

    /// `null` if `value` can stay.
    fn copyDirect(*_, value: DirectValue): (JsLocal?)!CopyError {
        if (common := KindInfo.ifCommon(value)) {
            if (canStay(common)) return null;
            if (common.tag == KIND_FINAL_OBJECT) {
                return _.finalObject(common.ptr)?;
            }
            if (common.tag == KIND_ARRAY) {
                return _.array(common.ptr)?;
            }
        }
        return _.uncommon(value)?;
    }

    fn copyValue(*_, value: JsLocal): JsLocal!CopyError {
        const res = _.copyDirect(value)?;
        if (v := res) return v;
        return value;
    }

    /// If there is none, the next in `copies` has to be it.
    fn existingCopy(*_, source: JsObject): JsLocal? {
        let found = false;
        const index = unsafe { SCC__Scratch__identitiesFindOrPush(_.scratch, _.sources, source, &found) };
        if (!found) return null;
        let has_copy = false;
        const copy = unsafe { SCC__MarkedList__getObject(_.copies, index as usize, &has_copy) };
        if (!has_copy) return null;
        return copy;
    }

    fn remember(*_, copy: JsLocal) {
        unsafe { SCC__MarkedList__pushLocal(_.copies, copy); }
    }

    fn rememberComplete(*_, copy: JsLocal): JsLocal {
        unsafe { SCC__MarkedList__pushNotFillable(_.copies, copy); }
        return copy;
    }

    fn descend(*_)!CopyError {
        _.depth += 1;
        if (_.depth > MAX_DEPTH || !unsafe { SCC__StackCheck__isSafeToRecurse(_.stack_base) }) {
            return error.Suspended;
        }
        checkErrCode(unsafe { SCC__JsHeap__checkBeforeAllocating(_.heap) })?;
    }

    fn checkCloneable(object: JsObject)!CopyError {
        if (unsafe { SCC__JsObject__isMarkedAsUncloneable(object, _.heap) }) {
            return error.Suspended;
        }
    }

    fn finalObject(*_, source: JsFinalObject): JsLocal!CopyError {
        if (existing := _.existingCopy(source)) {
            return existing;
        }
        const id: usize = unsafe { SCC__FinalObject__structureId(source) } as usize;
        const bucket: usize = (id >> 7) % 4;
        const recent = _.recent_shapes[bucket];
        let copy: JsLocal = 0;
        let copied = false;
        if (recent != null) {
            copy = unsafe { SCC__FinalObject__tryCopy(source, _.heap, recent, &copied) };
        }
        if (!copied) {
            copy = _.copyWithoutRecentShape(source, id)?;
        }
        return _.members(copy);
    }

    fn copyWithoutRecentShape(*_, source: JsFinalObject, id: usize): JsLocal!CopyError {
        const shape = unsafe { SCC__FinalObject__shapeForCopy(source, _.heap) };
        if (shape != null) {
            _.recent_shapes[(id >> 7) % 4] = shape;
            let ok = false;
            const copy = unsafe { SCC__FinalObject__tryCopy(source, _.heap, shape, &ok) };
            if (!ok) return error.Suspended;
            return copy;
        }
        let known_found = false;
        const known_idx = unsafe { SCC__Scratch__structuresFind(_.scratch, id, &known_found) };
        if (known_found) {
            const known_shape = unsafe { SCC__MarkedList__getShape(_.shapes, known_idx as usize) };
            if (known_shape != null) {
                let ok = false;
                const copy = unsafe { SCC__FinalObject__tryCopySlots(source, _.heap, known_shape, &ok) };
                if (ok) return copy;
            }
        }
        _.checkCloneable(source)?;
        let enum_ok = false;
        const copy = unsafe { SCC__JsObject__tryCopyEnumerableProperties(source, _.heap, &enum_ok) };
        if (!enum_ok) return error.Suspended;
        if (!known_found && unsafe { SCC__FinalObject__listing(source) } == LISTING_OF_STRUCTURE) {
            const copy_shape = unsafe { SCC__FreshFinalObject__shape(copy) };
            if (copy_shape != null) {
                let pushed_found = false;
                * = unsafe { SCC__Scratch__structuresFindOrPush(_.scratch, id, &pushed_found) };
                unsafe { SCC__MarkedList__pushShape(_.shapes, copy_shape); }
            }
        }
        return copy;
    }

    fn compiledObject(*_, source: JsCompiledObject): JsLocal!CopyError {
        let ok = false;
        const fast_copy = unsafe { SCC__CompiledObject__tryCopy(source, _.heap, &ok) };
        if (ok) return fast_copy;
        _.checkCloneable(source)?;
        let enum_ok = false;
        const copy = unsafe { SCC__JsObject__tryCopyEnumerableProperties(source, _.heap, &enum_ok) };
        if (!enum_ok) return error.Suspended;
        unsafe { SCC__CompiledObject__rememberStructureOfCopy(source, _.heap, copy); }
        return copy;
    }

    fn members(*_, copy: JsLocal): JsLocal!CopyError {
        _.remember(copy);
        _.descend()?;
        const seen = unsafe { SCC__FreshFinalObject__asSeen(copy) };
        const count = unsafe { SCC__InlineSlots__count(seen) };
        let slot: u32 = 0;
        while (slot < count) : (slot += 1) {
            const val_opt = _.copyDirect(unsafe { SCC__InlineSlots__get(seen, slot) })?;
            if (val := val_opt) {
                unsafe { SCC__InlineSlots__setFresh(copy, _.heap, slot, val); }
            }
        }
        let ool_start: i32 = 0;
        let ool_end: i32 = 0;
        unsafe { SCC__FreshFinalObject__outOfLineRange(seen, &ool_start, &ool_end); }
        if (ool_start < ool_end) {
            _.slots(copy, ool_start, ool_end)?;
        }
        _.depth -= 1;
        return copy;
    }

    fn slots(*_, copy: JsLocal, start: i32, end: i32)!CopyError {
        const seen = unsafe { SCC__FreshFinalObject__asSeen(copy) };
        let slot = start;
        while (slot < end) : (slot += 1) {
            const val_opt = _.copyDirect(unsafe { SCC__FinalObject__slot(seen, slot) })?;
            if (val := val_opt) {
                unsafe { SCC__FreshFinalObject__setSlot(copy, _.heap, slot, val); }
            }
        }
    }

    fn array(*_, source: JsArray): JsLocal!CopyError {
        if (existing := _.existingCopy(source)) {
            return existing;
        }
        if (unsafe { SCC__JsObject__mayHaveEnumerableNames(source) }) {
            return error.Suspended;
        }
        let ok = false;
        const copy = unsafe { SCC__Array__tryCopy(source, _.heap, &ok) };
        if (!ok) return error.Suspended;
        _.remember(copy);
        _.descend()?;
        if (unsafe { SCC__FreshArray__canHoldCells(copy) }) {
            const len = unsafe { SCC__FreshArray__length(copy) };
            let index: u32 = 0;
            while (index < len) : (index += 1) {
                checkErrCode(unsafe { SCC__poll(_.heap, index) })?;
                const elem = unsafe { SCC__FreshArray__directElement(copy, index) };
                const val_opt = _.copyDirect(elem)?;
                if (val := val_opt) {
                    checkErrCode(unsafe { SCC__FreshArray__putElement(copy, _.heap, index, val) })?;
                }
            }
        }
        _.depth -= 1;
        return copy;
    }

    fn uncommon(*_, value: DirectValue): JsLocal!CopyError {
        const heap = _.heap;
        checkErrCode(unsafe { SCC__JsHeap__checkBeforeAllocating(heap) })?;
        const kind = KindInfo.of(value);
        if (kind.tag == KIND_IMMEDIATE) {
            return unsafe { SCC__JsLocal__number(std.math.nan(f64)) };
        }
        if (kind.tag == KIND_BIG_INT) {
            return unsafe { SCC__JsObject__asValue(kind.ptr) };
        }
        if (kind.tag == KIND_STRING) {
            const copied = _.copyString(kind.ptr)?;
            return unsafe { SCC__String__asValue(copied) };
        }
        if (kind.tag == KIND_BUFFER) {
            const copied = _.buffer(kind.ptr)?;
            return unsafe { SCC__Buffer__asValue(copied) };
        }
        if (kind.tag == KIND_VIEW) {
            return _.view(kind.ptr);
        }
        if (kind.tag == KIND_COMPILED_OBJECT) {
            const source: JsCompiledObject = kind.ptr;
            if (existing := _.existingCopy(source)) {
                return existing;
            }
            const copy = _.compiledObject(source)?;
            return _.members(copy);
        }
        if (kind.tag == KIND_MAP) {
            const source: JsMap = kind.ptr;
            if (existing := _.existingCopy(source)) {
                return existing;
            }
            if (unsafe { SCC__JsObject__mayHaveEnumerableNames(source) }) {
                return error.Suspended;
            }
            let fast_ok = false;
            const fast_copy = unsafe { SCC__Map__tryCopy(source, heap, &fast_ok) };
            if (fast_ok) {
                _.remember(fast_copy);
                return fast_copy;
            }
            const copy = unsafe { SCC__Heap__createMap(heap) };
            _.remember(copy);
            const start = _.copyEntries(unsafe { SCC__Map__entries(source, heap) })?;
            checkErrCode(unsafe { SCC__FreshMap__addAll(copy, heap, _.entries, start) })?;
            return copy;
        }
        if (kind.tag == KIND_SET) {
            const source: JsSet = kind.ptr;
            if (existing := _.existingCopy(source)) {
                return existing;
            }
            if (unsafe { SCC__JsObject__mayHaveEnumerableNames(source) }) {
                return error.Suspended;
            }
            let fast_ok = false;
            const fast_copy = unsafe { SCC__Set__tryCopy(source, heap, &fast_ok) };
            if (fast_ok) {
                _.remember(fast_copy);
                return fast_copy;
            }
            const copy = unsafe { SCC__Heap__createSet(heap) };
            _.remember(copy);
            const start = _.copyEntries(unsafe { SCC__Set__keys(source, heap) })?;
            checkErrCode(unsafe { SCC__FreshSet__addAll(copy, heap, _.entries, start) })?;
            return copy;
        }
        if (kind.tag == KIND_REG_EXP) {
            const source: JsRegExpObject = kind.ptr;
            if (existing := _.existingCopy(source)) {
                return existing;
            }
            _.checkCloneable(source)?;
            return _.rememberComplete(unsafe { SCC__RegExp__copy(source, heap) });
        }
        if (kind.tag == KIND_OTHER_OBJECT) {
            const source: JsObject = kind.ptr;
            if (existing := _.existingCopy(source)) {
                return existing;
            }
            _.checkCloneable(source)?;
            let date_time: f64 = 0.0;
            let dom_exc: JsDomException = null;
            let boxed_val: JsLocal = 0;
            const cls = unsafe { SCC__OtherObject__classify(source, &date_time, &dom_exc, &boxed_val) };
            let copy: JsLocal = 0;
            if (cls == CLASS_DATE) {
                copy = unsafe { SCC__Heap__createDate(heap, date_time) };
            } else if (cls == CLASS_DOM_EXCEPTION) {
                copy = unsafe { SCC__DOMException__clone(dom_exc, heap) };
            } else if (cls == CLASS_BOXED) {
                const cloned = _.copyValue(boxed_val)?;
                let err_code: u8 = 0;
                copy = unsafe { SCC__JsLocal__toObject(cloned, heap, &err_code) };
                checkErrCode(err_code)?;
            } else {
                return error.Suspended;
            }
            return _.rememberComplete(copy);
        }
        return error.Suspended;
    }

    /// Where their copies start in `entries`.
    fn copyEntries(*_, source: JsMapOrSetIterator): usize!CopyError {
        const start = unsafe { SCC__MarkedValues__len(_.entries) };
        _.descend()?;
        let key: JsLocal = 0;
        let has_val = false;
        let val: JsLocal = 0;
        while (unsafe { SCC__MapOrSetIter__nextUpcoming(source, _.heap, &key, &has_val, &val) }) {
            _.entry(key, has_val, val)?;
        }
        while (unsafe { SCC__MapOrSetIter__next(source, _.heap, &key, &has_val, &val) }) {
            _.entry(key, has_val, val)?;
        }
        _.depth -= 1;
        return start;
    }

    fn entry(*_, key: JsLocal, has_value: bool, value: JsLocal)!CopyError {
        const step: u32 = u32(unsafe { SCC__MarkedValues__len(_.entries) }) | 1;
        checkErrCode(unsafe { SCC__poll(_.heap, step) })?;
        const copied_key = _.copyValue(key)?;
        checkErrCode(unsafe { SCC__MarkedValues__tryPush(_.entries, copied_key) })?;
        if (has_value) {
            const copied_val = _.copyValue(value)?;
            checkErrCode(unsafe { SCC__MarkedValues__tryPush(_.entries, copied_val) })?;
        }
    }

    /// A part of another string would keep all of that alive.
    fn copyString(*_, source: JsString): JsString!CopyError {
        let byte_len: usize = 0;
        let err_code: u8 = 0;
        const resolved = ResolvedStringGuard{
            raw: unsafe { SCC__String__resolve(source, _.heap, &byte_len, &err_code) },
            byte_length: byte_len,
        };
        checkErrCode(err_code)?;
        if (unsafe { SCC__String__ownsItsCharacters(source) }) {
            return source;
        }
        let found = false;
        const addr = unsafe { SCC__String__address(source) };
        const index = unsafe { SCC__Scratch__substringsFindOrPush(_.scratch, addr, &found) };
        if (found) {
            const cached = unsafe { SCC__MarkedList__getString(_.strings, (index as usize) * 2 + 1) };
            if (cached == null) return error.Suspended;
            return cached;
        }
        if (_.substring_bytes > MAX_SUBSTRING_BYTES) {
            return error.Suspended;
        }
        if (resolved.byte_length >= LONG_STRING) {
            _.substring_bytes += resolved.byte_length;
        }
        unsafe { SCC__MarkedList__pushString(_.strings, source); }
        let copy_err: u8 = 0;
        const copy = unsafe { SCC__Heap__copyText(_.heap, resolved.raw, &copy_err) };
        checkErrCode(copy_err)?;
        unsafe { SCC__MarkedList__pushString(_.strings, copy); }
        return copy;
    }

    fn countBytes(*_, byte_length: u64)!CopyError {
        _.buffer_bytes += byte_length;
        if (_.buffer_bytes > MAX_BUFFER_BYTES) {
            return error.Suspended;
        }
    }

    static fn lengthOfPlainBuffer(source: JsArrayBuffer): u64!CopyError {
        if (unsafe { SCC__Buffer__isDetached(source) } ||
            unsafe { SCC__Buffer__isShared(source) } ||
            unsafe { SCC__Buffer__hasMaxByteLength(source) })
        {
            return error.Suspended;
        }
        return unsafe { SCC__Buffer__byteLength(source) };
    }

    fn buffer(*_, source: JsArrayBuffer): JsArrayBuffer!CopyError {
        let found = false;
        const index = unsafe { SCC__Scratch__identitiesFindOrPush(_.scratch, _.sources, source, &found) };
        if (found) {
            let has_copy = false;
            const copy = unsafe { SCC__MarkedList__getObject(_.copies, index as usize, &has_copy) };
            if (!has_copy) return error.Suspended;
            let err_code: u8 = 0;
            const view_buf = unsafe { SCC__Copy__bufferIfView(copy, _.heap, &err_code) };
            checkErrCode(err_code)?;
            if (view_buf != null) return view_buf;
            const downcast = unsafe { SCC__Copy__downcastBuffer(copy) };
            if (downcast == null) return error.Suspended;
            return downcast;
        }
        const byte_len = Copier.lengthOfPlainBuffer(source)?;
        _.countBytes(byte_len)?;
        const copy = unsafe { SCC__Buffer__tryCopy(source, _.heap) };
        if (copy == null) return error.Suspended;
        * = _.rememberComplete(unsafe { SCC__Buffer__asValue(copy) });
        return copy;
    }

    fn view(*_, source: JsArrayBufferView): JsLocal!CopyError {
        let found = false;
        const addr = unsafe { SCC__JsObject__address(source) };
        const index = unsafe { SCC__Scratch__identitiesFind(_.scratch, _.sources, addr, &found) };
        if (found) {
            let has_copy = false;
            const existing = unsafe { SCC__MarkedList__getObject(_.copies, index as usize, &has_copy) };
            if (!has_copy) return error.Suspended;
            return existing;
        }
        const view_type = unsafe { SCC__View__viewType(source) };
        const byte_length = unsafe { SCC__View__rawByteLength(source) };
        let err_code: u8 = 0;
        const existing_buf = unsafe { SCC__View__existingBuffer(source, _.heap, &err_code) };
        checkErrCode(err_code)?;
        let copy: JsLocal = 0;
        let is_fillable = false;
        if (existing_buf != null) {
            const plain_len = Copier.lengthOfPlainBuffer(existing_buf)?;
            const covers_it = plain_len == byte_length;
            let buf_known = false;
            const buf_addr = unsafe { SCC__JsObject__address(existing_buf) };
            * = unsafe { SCC__Scratch__identitiesFind(_.scratch, _.sources, buf_addr, &buf_known) };
            if (covers_it && !unsafe { SCC__View__isDataView(view_type) } && !buf_known) {
                _.countBytes(byte_length)?;
                let ta_err: u8 = 0;
                copy = unsafe { SCC__View__copyTypedArray(source, _.heap, &ta_err) };
                checkErrCode(ta_err)?;
                * = _.existingCopy(existing_buf);
                _.remember(copy);
                is_fillable = true;
            } else {
                const cloned_buf = _.buffer(existing_buf)?;
                const offset = unsafe { SCC__View__rawByteOffset(source) };
                const elem_size = unsafe { SCC__View__elementSize(view_type) };
                const length = byte_length / elem_size;
                let view_err: u8 = 0;
                copy = unsafe { SCC__Heap__createView(_.heap, view_type, cloned_buf, offset, length, &view_err) };
                checkErrCode(view_err)?;
            }
        } else {
            _.countBytes(byte_length)?;
            let ta_err: u8 = 0;
            copy = unsafe { SCC__View__copyTypedArray(source, _.heap, &ta_err) };
            checkErrCode(ta_err)?;
            is_fillable = true;
        }
        * = _.existingCopy(source);
        if (is_fillable) {
            _.remember(copy);
        } else {
            * = _.rememberComplete(copy);
        }
        return copy;
    }
}
