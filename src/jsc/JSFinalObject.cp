// Source: bun-v1.5.0 src/jsc/JSFinalObject.rs | Eco: bun-only

//! Safe CP wrapper over JSC `JSFinalObject`, `JSCompiledObject`, `Structure`, and `PlainObjectStructure`.

pub type JsHeap = *!?;
pub type JSFinalObject = *!?;
pub type JSCompiledObject = *!?;
pub type Structure = *!?;
pub type PlainObjectStructure = *!?;
pub type Shape = PlainObjectStructure;
pub type NewFinalObject = JSFinalObject;
pub type JSObject = *!?;
pub type JSString = *!?;
pub type JSValue = i64;
pub type DirectValue = i64;
pub type JsLocal = i64;
pub type WTFString = *!?;
pub type WTFStringImplPtr = *!?;
pub type Identifier = *!?;
pub type RawMarkedList = *!?;
pub type MarkedValuesHandle = *!?;
pub type OpaquePtr = *!?;

pub const FIRST_OUT_OF_LINE_SLOT: i32 = 64;
pub const INLINE_STRING_FIELDS_CAP: usize = 16;
pub const INLINE_OWN_PROPS_CAP: usize = 32;

pub err FinalObjectError {
    AllocError,
    Thrown,
}

// ───────────────────────────── reading ─────────────────────────────

@c pub struct OwnProperty {
    name: WTFStringImplPtr = null,
    /// Where the function that listed it says that the value is.
    slot: i32 = 0,

    fn toIdentifier(): Identifier {
        return unsafe { JSC__Identifier__fromAtom(_.name) };
    }
}

@c pub struct StringField {
    name: WTFStringImplPtr = null,
    value: JSString = null,

    fn toIdentifier(): Identifier {
        return unsafe { JSC__Identifier__fromAtom(_.name) };
    }
}

@c pub struct FfiByteSlice {
    ptr: [*]const u8!? = null,
    len: usize = 0,

    static fn fromBytes(s: []const u8): FfiByteSlice {
        return FfiByteSlice{ ptr: s.ptr, len: s.len };
    }
}

@c pub struct FfiU16Slice {
    ptr: [*]const u16!? = null,
    len: usize = 0,

    static fn fromSlice(s: []const u16): FfiU16Slice {
        return FfiU16Slice{ ptr: s.ptr, len: s.len };
    }
}

@c pub struct FfiIdentifierSlice {
    ptr: [*]const Identifier!? = null,
    len: usize = 0,

    static fn fromSlice(s: []const Identifier): FfiIdentifierSlice {
        return FfiIdentifierSlice{ ptr: s.ptr, len: s.len };
    }
}

@c pub struct FfiWTFStringSlice {
    ptr: [*]const WTFString!? = null,
    len: usize = 0,

    static fn fromPtr(ptr: [*]const WTFString!?, len: usize): FfiWTFStringSlice {
        return FfiWTFStringSlice{ ptr: ptr, len: len };
    }
}

@c pub struct FfiJSValueSlice {
    ptr: [*]const JSValue!? = null,
    len: usize = 0,
}

@c pub struct EncodedSlice {
    ptr: *!? = null,
    len: usize = 0,
    is_utf16: bool = false,
}

/// What becomes of an object that has a symbol for a key, or a property that is not enumerable.
pub enum OtherProperties: u8 {
    Skip = 0,
    Refuse = 1,
}

/// What `withEnumerableSlots` is good for.
pub enum Listing: u8 {
    /// The class finds its properties in a way of its own.
    None = 0,
    /// True of every object with this structure.
    OfStructure = 1,
    /// True of this object until JavaScript runs.
    OfObject = 2,
}

pub struct SlotRange {
    start: i32 = 0,
    end: i32 = 0,

    fn isEmpty(): bool {
        return _.start >= _.end;
    }

    fn len(): usize {
        if (_.end <= _.start) return 0;
        return usize(_.end - _.start);
    }
}

pub type EnumerableSlotsFn = *const fn (OpaquePtr, [*]const OwnProperty!?, usize);

pub @c {
    // ── reading ──
    fn JSC__JSFinalObject__structureID(object: JSFinalObject): u32;
    fn JSC__JSFinalObject__structure(object: JSFinalObject): Structure;
    fn JSC__JSFinalObject__listing(object: JSFinalObject): Listing;
    fn JSC__JSFinalObject__hasOnlyEnumerableSlots(object: JSFinalObject): bool;
    fn JSC__JSFinalObject__createWithoutPrototype(heap: JsHeap): NewFinalObject;
    fn JSC__JSFinalObject__createWithPrototype(heap: JsHeap, prototype: JSObject): NewFinalObject;
    fn JSC__JSFinalObject__slotCount(object: JSFinalObject): usize;
    fn JSC__JSFinalObject__copyEnumerableSlots(
        object: JSFinalObject,
        heap: JsHeap,
        properties: [*]OwnProperty!,
    ): usize;
    fn JSC__CompiledObject__copyEnumerableFields(
        object: JSCompiledObject,
        heap: JsHeap,
        properties: [*]OwnProperty!,
        capacity: usize,
        values: RawMarkedList,
        others: OtherProperties,
    ): isize;
    fn JSC__CompiledObject__stringFields(
        object: JSCompiledObject,
        fields: [*]StringField!,
        capacity: usize,
    ): isize;
    fn JSC__JSFinalObject__slot(object: JSFinalObject, slot: i32): DirectValue;
    fn JSC__JSFinalObject__inlineSize(object: JSFinalObject): u32;
    fn JSC__JSFinalObject__outOfLineSize(object: JSFinalObject): u32;
    fn JSC__JSFinalObject__inlineSlot(object: JSFinalObject, index: u32): DirectValue;
    fn JSC__JSFinalObject__setInlineSlot(
        object: NewFinalObject,
        heap: JsHeap,
        index: u32,
        value: JsLocal,
    );
    fn JSC__JSFinalObject__setSlot(
        object: NewFinalObject,
        heap: JsHeap,
        slot: i32,
        value: JsLocal,
    );

    // ── creating ──
    fn JSC__JSFinalObject__createWithRoomFor(heap: JsHeap, property_count: usize): NewFinalObject;
    fn JSC__JSFinalObject__createBlank(heap: JsHeap, shape: Shape): NewFinalObject;
    fn JSC__JSFinalObject__createWithValues(
        heap: JsHeap,
        shape: Shape,
        values: *const FfiJSValueSlice!,
        count: usize,
    ): NewFinalObject;
    fn JSC__JSFinalObject__deleteProperty(
        object: NewFinalObject,
        heap: JsHeap,
        name: *const EncodedSlice!,
    ): bool;
    fn JSC__JSFinalObject__shape(object: NewFinalObject): Shape;
    fn JSC__Structure__emptyWithRoomFor(heap: JsHeap, property_count: usize): Shape;
    fn JSC__Structure__forRequestHeaders(heap: JsHeap, names: *const FfiByteSlice!): Shape;
    fn JSC__Structure__rememberForRequestHeaders(
        heap: JsHeap,
        names: *const FfiByteSlice!,
        object: NewFinalObject,
    );
    fn JSC__Structure__createWithPermanentProperties(
        heap: JsHeap,
        prototype: JSObject,
        names: *const FfiIdentifierSlice!,
    ): Shape;
    fn JSC__Structure__existingTransitionLatin1(
        shape: Shape,
        heap: JsHeap,
        name: *const FfiByteSlice!,
    ): Shape;
    fn JSC__Structure__existingTransitionUTF16(
        shape: Shape,
        heap: JsHeap,
        name: *const FfiU16Slice!,
    ): Shape;
    fn JSC__Structure__slotCount(shape: Shape): usize;
    fn JSC__Structure__inlineCapacity(shape: Shape): usize;
    fn JSC__Structure__makesDictionary(property_count: usize): bool;
    fn JSC__Structure__createDictionary(
        heap: JsHeap,
        names: *const FfiWTFStringSlice!,
    ): Shape;
    fn JSC__JSFinalObject__createDictionary(
        heap: JsHeap,
        names: *const FfiWTFStringSlice!,
        values: *const FfiJSValueSlice!,
    ): NewFinalObject;
    fn JSC__Identifier__createUnlessIndex(
        heap: JsHeap,
        name: *const EncodedSlice!,
    ): WTFString;

    // ── copying ──
    fn JSC__JSFinalObject__shapeForCopy(source: JSFinalObject, heap: JsHeap): Shape;
    fn JSC__JSFinalObject__tryCopy(
        source: JSFinalObject,
        heap: JsHeap,
        shape: Shape,
    ): NewFinalObject;
    fn JSC__JSFinalObject__tryCopySlots(
        source: JSFinalObject,
        heap: JsHeap,
        shape: Shape,
    ): NewFinalObject;
    fn JSC__JSObject__tryCopyEnumerableProperties(
        source: JSObject,
        heap: JsHeap,
    ): NewFinalObject;
    fn JSC__CompiledObject__tryCopy(
        source: JSCompiledObject,
        heap: JsHeap,
        only_if_flat: bool,
    ): NewFinalObject;
    fn JSC__CompiledObject__rememberStructureOfCopy(
        source: JSCompiledObject,
        heap: JsHeap,
        copy: NewFinalObject,
    );

    // ── runtime helpers & RAII buffer primitives ──
    fn JSC__Identifier__fromAtom(atom: WTFStringImplPtr): Identifier;
    fn JSC__JSFinalObject__keepAlive(object: JSFinalObject);
    fn JSC__CompiledObject__keepAlive(object: JSCompiledObject);
    fn JSC__MarkedList__len(list: RawMarkedList): usize;
    fn JSC__MarkedList__truncate(list: RawMarkedList, new_len: usize);
    fn JSC__MarkedValues__len(values: MarkedValuesHandle): usize;
    fn JSC__MarkedValues__takeSlice(
        values: MarkedValuesHandle,
        start: usize,
        padding: usize,
        out_slice: *FfiJSValueSlice!,
    );
    fn JSC__MarkedValues__finishTake(values: MarkedValuesHandle, start: usize);
    fn JSC__WTFString__addr(s: WTFString): usize;
    fn JSC__WTFString__deref(s: WTFString);
    fn JSC__OwnPropBuf__alloc(cap: usize): [*]OwnProperty!?;
    fn JSC__OwnPropBuf__free(ptr: [*]OwnProperty!?, cap: usize);
    fn JSC__DictNames__allocNames(cap: usize): [*]WTFString!?;
    fn JSC__DictNames__freeNames(ptr: [*]WTFString!?, cap: usize);
    fn JSC__DictNames__allocSeen(cap: usize): [*]usize!?;
    fn JSC__DictNames__freeSeen(ptr: [*]usize!?, cap: usize);
}

/// Inline buffer for up to 16 `StringField` entries (`SmallVec<[StringField; 16]>`).
pub struct StringFields {
    inline_buf: [16]StringField = undefined,
    length: usize = 0,

    static fn initEmpty(): StringFields {
        return StringFields{ inline_buf: undefined, length: 0 };
    }

    fn len(): usize {
        return _.length;
    }

    fn capacity(): usize {
        return INLINE_STRING_FIELDS_CAP;
    }

    fn asMutPtr(*_): [*]StringField! {
        return unsafe { &_.inline_buf[0] as [*]StringField! };
    }

    fn setLen(*_, new_len: usize) {
        _.length = new_len;
    }
}

/// Small-vector RAII buffer for `OwnProperty` (32 inline, spills to heap with deterministic `~init()`).
pub struct OwnProperties {
    inline_buf: [32]OwnProperty = undefined,
    heap_ptr: [*]OwnProperty!? = null,
    heap_cap: usize = 0,
    length: usize = 0,

    static fn initEmpty(): OwnProperties {
        return OwnProperties{
            inline_buf: undefined,
            heap_ptr: null,
            heap_cap: 0,
            length: 0,
        };
    }

    fn capacity(): usize {
        if (_.heap_ptr != null) return _.heap_cap;
        return INLINE_OWN_PROPS_CAP;
    }

    fn len(): usize {
        return _.length;
    }

    fn dataPtr(): [*]const OwnProperty!? {
        if (_.heap_ptr != null) return _.heap_ptr;
        return unsafe { &_.inline_buf[0] as [*]const OwnProperty!? };
    }

    fn asMutPtr(*_): [*]OwnProperty! {
        if (p := _.heap_ptr) return p;
        return unsafe { &_.inline_buf[0] as [*]OwnProperty! };
    }

    fn tryReserve(*_, needed: usize)!FinalObjectError {
        if (needed <= _.capacity()) return;
        const new_ptr = unsafe { JSC__OwnPropBuf__alloc(needed) };
        if (new_ptr == null) return error.AllocError;
        if (_.heap_ptr != null) {
            unsafe { JSC__OwnPropBuf__free(_.heap_ptr, _.heap_cap); }
        }
        _.heap_ptr = new_ptr;
        _.heap_cap = needed;
    }

    fn setLen(*_, new_len: usize) {
        _.length = new_len;
    }

    ~init() {
        if (_.heap_ptr != null) {
            unsafe { JSC__OwnPropBuf__free(_.heap_ptr, _.heap_cap); }
            _.heap_ptr = null;
            _.heap_cap = 0;
        }
        _.length = 0;
    }
}

/// Safe wrapper over `JsLocal<'a, JSFinalObject>`.
pub struct FinalObjectRef {
    raw: JSFinalObject = null,

    static fn fromRaw(raw: JSFinalObject): FinalObjectRef {
        return FinalObjectRef{ raw: raw };
    }

    /// No other structure has it while this one is alive.
    fn structureId(): u32 {
        return unsafe { JSC__JSFinalObject__structureID(_.raw) };
    }

    fn structure(): Structure {
        return unsafe { JSC__JSFinalObject__structure(_.raw) };
    }

    fn listing(): Listing {
        return unsafe { JSC__JSFinalObject__listing(_.raw) };
    }

    /// It has no elements, accessors, symbols for keys or hidden properties.
    fn hasOnlyEnumerableSlots(): bool {
        return unsafe { JSC__JSFinalObject__hasOnlyEnumerableSlots(_.raw) };
    }

    /// `properties` is empty.
    fn copyEnumerableSlots(heap: JsHeap, properties: *OwnProperties)!FinalObjectError {
        const count = unsafe { JSC__JSFinalObject__slotCount(_.raw) };
        properties.tryReserve(count)?;
        const room = properties.asMutPtr();
        const written = unsafe { JSC__JSFinalObject__copyEnumerableSlots(_.raw, heap, room) };
        properties.setLen(written);
    }

    /// The enumerable properties that are no elements, for `slot()`.
    fn withEnumerableSlots(
        heap: JsHeap,
        ctx: OpaquePtr,
        callback: EnumerableSlotsFn,
    )!FinalObjectError {
        let properties = OwnProperties.initEmpty();
        _.copyEnumerableSlots(heap, *properties)?;
        unsafe {
            callback(ctx, properties.dataPtr(), properties.len());
            JSC__JSFinalObject__keepAlive(_.raw);
        }
    }

    fn slot(slot_idx: i32): DirectValue {
        return unsafe { JSC__JSFinalObject__slot(_.raw, slot_idx) };
    }

    /// Those that are no `InlineSlots`.
    fn outOfLineSlots(): SlotRange {
        const ool = unsafe { JSC__JSFinalObject__outOfLineSize(_.raw) };
        return SlotRange{
            start: FIRST_OUT_OF_LINE_SLOT,
            end: FIRST_OUT_OF_LINE_SLOT + i32(ool),
        };
    }

    /// Its structure, if a plain object of this realm can have it.
    fn shapeForCopy(heap: JsHeap): Shape {
        return unsafe { JSC__JSFinalObject__shapeForCopy(_.raw, heap) };
    }

    /// If `shape` is its structure.
    fn tryCopy(heap: JsHeap, shape: Shape): NewFinalObject {
        return unsafe { JSC__JSFinalObject__tryCopy(_.raw, heap, shape) };
    }

    /// Slot by slot, if every slot has an enumerable property, in order, and `shape` has as many.
    fn tryCopySlots(heap: JsHeap, shape: Shape): NewFinalObject {
        return unsafe { JSC__JSFinalObject__tryCopySlots(_.raw, heap, shape) };
    }
}

/// Safe wrapper over `JsLocal<'a, JSCompiledObject>`.
pub struct CompiledObjectRef {
    raw: JSCompiledObject = null,

    static fn fromRaw(raw: JSCompiledObject): CompiledObjectRef {
        return CompiledObjectRef{ raw: raw };
    }

    /// Adds all of its properties to `fields`, which is empty, if they are few and strings.
    fn listStringFields(fields: *StringFields): bool {
        const room = fields.asMutPtr();
        const cap = fields.capacity();
        const count = unsafe { JSC__CompiledObject__stringFields(_.raw, room, cap) };
        if (count < 0) {
            fields.setLen(0);
            return false;
        }
        fields.setLen(usize(count));
        return true;
    }

    fn enumerableFields(
        heap: JsHeap,
        values: RawMarkedList,
        others: OtherProperties,
        out_properties: *OwnProperties,
    ): bool!FinalObjectError {
        const initial_len = unsafe { JSC__MarkedList__len(values) };
        while (true) {
            const room = out_properties.asMutPtr();
            const cap = out_properties.capacity();
            const count = unsafe {
                JSC__CompiledObject__copyEnumerableFields(_.raw, heap, room, cap, values, others)
            };
            if (count < 0) {
                unsafe { JSC__MarkedList__truncate(values, initial_len); }
                return false;
            }
            const ucount = usize(count);
            if (ucount <= cap) {
                out_properties.setLen(ucount);
                return true;
            }
            unsafe { JSC__MarkedList__truncate(values, initial_len); }
            out_properties.tryReserve(ucount)?;
        }
    }

    /// As for a final object, but a slot is an index in `values`. Returns false if it needs `own_enumerable_names`.
    fn withEnumerableFields(
        heap: JsHeap,
        values: RawMarkedList,
        others: OtherProperties,
        ctx: OpaquePtr,
        callback: EnumerableSlotsFn,
    ): bool!FinalObjectError {
        let properties = OwnProperties.initEmpty();
        const ok = _.enumerableFields(heap, values, others, *properties)?;
        if (ok) {
            unsafe { callback(ctx, properties.dataPtr(), properties.len()); }
        }
        unsafe { JSC__CompiledObject__keepAlive(_.raw); }
        return ok;
    }

    /// Null if it takes `tryCopyEnumerableProperties`.
    fn tryCopy(heap: JsHeap): NewFinalObject {
        return unsafe { JSC__CompiledObject__tryCopy(_.raw, heap, false) };
    }

    /// As `tryCopy()`. Null as well if a value cannot stay in a clone.
    fn tryCopyFlat(heap: JsHeap): NewFinalObject {
        return unsafe { JSC__CompiledObject__tryCopy(_.raw, heap, true) };
    }

    /// `copy` has its enumerable properties.
    fn rememberStructureOfCopy(heap: JsHeap, copy: NewFinalObject) {
        unsafe { JSC__CompiledObject__rememberStructureOfCopy(_.raw, heap, copy); }
    }
}

/// The first slots of an object, which are in its cell. A cell keeps its size.
pub struct InlineSlots {
    object: FinalObjectRef = FinalObjectRef{},
    count: u32 = 0,

    static fn of(object: FinalObjectRef): InlineSlots {
        const count = unsafe { JSC__JSFinalObject__inlineSize(object.raw) };
        return InlineSlots{ object: object, count: count };
    }

    /// As `slot()`, unless JavaScript has changed the object since.
    fn get(slot_idx: i32): DirectValue {
        if (slot_idx >= 0 && u32(slot_idx) < _.count) {
            return unsafe { JSC__JSFinalObject__inlineSlot(_.object.raw, u32(slot_idx)) };
        }
        return _.object.slot(slot_idx);
    }

    fn range(): SlotRange {
        return SlotRange{ start: 0, end: i32(_.count) };
    }

    /// Whether the object has no others.
    fn areAll(): bool {
        return _.object.outOfLineSlots().isEmpty();
    }
}

/// Inline slot writer for a freshly allocated `JSFinalObject`.
pub struct FreshInlineSlots {
    object: NewFinalObject = null,
    count: u32 = 0,

    static fn ofFresh(object: NewFinalObject): FreshInlineSlots {
        const count = unsafe { JSC__JSFinalObject__inlineSize(object) };
        return FreshInlineSlots{ object: object, count: count };
    }

    /// Those outside of the cell are numbered as if they followed.
    fn set(heap: JsHeap, number: u32, value: JsLocal) {
        if (number < _.count) {
            unsafe { JSC__JSFinalObject__setInlineSlot(_.object, heap, number, value); }
            return;
        }
        const slot_idx = FIRST_OUT_OF_LINE_SLOT + i32(number - _.count);
        unsafe { JSC__JSFinalObject__setSlot(_.object, heap, slot_idx, value); }
    }
}

// ───────────────────────────── creating ─────────────────────────────

/// Heap factory methods for `JSFinalObject` and `PlainObjectStructure`.
pub struct FinalObjectHeap {
    heap: JsHeap = null,

    static fn fromRaw(heap: JsHeap): FinalObjectHeap {
        return FinalObjectHeap{ heap: heap };
    }

    /// `Object.create(null)`
    fn createObjectWithoutPrototype(): NewFinalObject {
        return unsafe { JSC__JSFinalObject__createWithoutPrototype(_.heap) };
    }

    /// `Object.create(prototype)`
    fn createObjectWithPrototype(prototype: JSObject): NewFinalObject {
        return unsafe { JSC__JSFinalObject__createWithPrototype(_.heap, prototype) };
    }

    fn createObjectWithRoomFor(property_count: usize): NewFinalObject {
        return unsafe { JSC__JSFinalObject__createWithRoomFor(_.heap, property_count) };
    }

    fn emptyShape(property_count: usize): Shape {
        return unsafe { JSC__Structure__emptyWithRoomFor(_.heap, property_count) };
    }

    fn shapeForRequestHeaders(names: []const u8): Shape {
        const slice = FfiByteSlice.fromBytes(names);
        return unsafe { JSC__Structure__forRequestHeaders(_.heap, &slice) };
    }

    fn rememberShapeForRequestHeaders(names: []const u8, object: NewFinalObject) {
        const slice = FfiByteSlice.fromBytes(names);
        unsafe { JSC__Structure__rememberForRequestHeaders(_.heap, &slice, object); }
    }

    fn createPermanentShape(prototype: JSObject, names: []const Identifier): Shape {
        const slice = FfiIdentifierSlice.fromSlice(names);
        return unsafe { JSC__Structure__createWithPermanentProperties(_.heap, prototype, &slice) };
    }
}

/// Safe wrapper over `Shape` (`JsHidden<'a, PlainObjectStructure>`).
pub struct ShapeRef {
    raw: Shape = null,

    static fn fromRaw(raw: Shape): ShapeRef {
        return ShapeRef{ raw: raw };
    }

    fn slotCount(): usize {
        return unsafe { JSC__Structure__slotCount(_.raw) };
    }

    fn existingWithLatin1(heap: JsHeap, name: []const u8): Shape {
        const slice = FfiByteSlice.fromBytes(name);
        return unsafe { JSC__Structure__existingTransitionLatin1(_.raw, heap, &slice) };
    }

    fn existingWithUtf16(heap: JsHeap, name: []const u16): Shape {
        const slice = FfiU16Slice.fromSlice(name);
        return unsafe { JSC__Structure__existingTransitionUTF16(_.raw, heap, &slice) };
    }

    /// All properties are `undefined`.
    fn createBlankObject(heap: JsHeap): NewFinalObject {
        return unsafe { JSC__JSFinalObject__createBlank(heap, _.raw) };
    }

    /// Takes the values from `start` on. Aborts unless there is one for each slot.
    fn createObject(heap: JsHeap, values: MarkedValuesHandle, start: usize): NewFinalObject {
        const total = unsafe { JSC__MarkedValues__len(values) };
        const count = total - start;
        const inline_cap = unsafe { JSC__Structure__inlineCapacity(_.raw) };
        const padding = if (inline_cap > count) inline_cap - count else 0;
        let val_slice = FfiJSValueSlice{};
        unsafe { JSC__MarkedValues__takeSlice(values, start, padding, &val_slice); }
        const obj = unsafe { JSC__JSFinalObject__createWithValues(heap, _.raw, &val_slice, count) };
        unsafe { JSC__MarkedValues__finishTake(values, start); }
        return obj;
    }
}

/// Safe wrapper over `New<'_, 'a>` (`JsLocal<'a, Fresh<'h, JSFinalObject>>`).
pub struct FreshFinalObject {
    raw: NewFinalObject = null,

    static fn fromRaw(raw: NewFinalObject): FreshFinalObject {
        return FreshFinalObject{ raw: raw };
    }

    /// For more objects with the same properties.
    fn shape(): Shape {
        return unsafe { JSC__JSFinalObject__shape(_.raw) };
    }

    /// Aborts if there is no such slot.
    fn setSlot(heap: JsHeap, slot_idx: i32, value: JsLocal) {
        unsafe { JSC__JSFinalObject__setSlot(_.raw, heap, slot_idx, value); }
    }

    fn delete(heap: JsHeap, name: EncodedSlice)!FinalObjectError {
        const ok = unsafe { JSC__JSFinalObject__deleteProperty(_.raw, heap, &name) };
        if (!ok) return error.Thrown;
    }
}

/// Next power of two >= `n`, returning null on overflow.
fn checkedNextPowerOfTwo(n: usize): usize? {
    if (n <= 1) return 1;
    let p: usize = 1;
    while (p < n) {
        if (p > (usize(1) << 62)) return null;
        p = p << 1;
    }
    return p;
}

/// The names for an object with too many properties to share its structure.
/// Deterministically releases all `WTFString` references and buffers in `~init()`.
pub struct DictionaryNames {
    /// Atoms that differ, none of which names an element.
    names_ptr: [*]WTFString!? = null,
    names_len: usize = 0,
    names_cap: usize = 0,
    /// Their addresses. The length is a power of two, and half of them at least are 0.
    seen_ptr: [*]usize!? = null,
    seen_len: usize = 0,

    /// Null unless that many properties make a dictionary, or if there is no memory.
    static fn tryNew(property_count: usize): DictionaryNames? {
        if (!unsafe { JSC__Structure__makesDictionary(property_count) }) {
            return null;
        }
        const pow2 = checkedNextPowerOfTwo(property_count);
        if (p2 := pow2) {
            if (p2 > (usize(1) << 62)) return null;
            const seen_size = p2 * 2;
            const names_cap = p2;
            const names_ptr = unsafe { JSC__DictNames__allocNames(names_cap) };
            if (names_ptr == null) return null;
            const seen_ptr = unsafe { JSC__DictNames__allocSeen(seen_size) };
            if (seen_ptr == null) {
                unsafe { JSC__DictNames__freeNames(names_ptr, names_cap); }
                return null;
            }
            let i: usize = 0;
            while (i < seen_size) : (i += 1) {
                unsafe { seen_ptr.?[i] = 0; }
            }
            return DictionaryNames{
                names_ptr: names_ptr,
                names_len: 0,
                names_cap: names_cap,
                seen_ptr: seen_ptr,
                seen_len: seen_size,
            };
        }
        return null;
    }

    /// False if `name` is that of an element, comes twice or has no room.
    fn tryAdd(*_, heap: JsHeap, name: EncodedSlice): bool {
        if (_.names_len * 2 == _.seen_len) return false;
        const atom = unsafe { JSC__Identifier__createUnlessIndex(heap, &name) };
        if (atom == null) return false;
        const address = unsafe { JSC__WTFString__addr(atom) };
        const mask = _.seen_len - 1;
        const mul_const: u64 = ((0x9E37_79B9 as u64) << 32) | (0x7F4A_7C15 as u64);
        const hashed = u64(address) *% mul_const;
        let index: usize = usize(hashed >> 24) & mask;
        while (true) {
            const cur = unsafe { _.seen_ptr.?[index] };
            if (cur == 0) break;
            if (cur == address) {
                unsafe { JSC__WTFString__deref(atom); }
                return false;
            }
            index = (index + 1) & mask;
        }
        unsafe {
            _.seen_ptr.?[index] = address;
            _.names_ptr.?[_.names_len] = atom;
        }
        _.names_len += 1;
        return true;
    }

    /// As `ShapeRef::createObject`. Aborts unless there is a name for each value.
    fn createObject(move _, heap: JsHeap, values: MarkedValuesHandle, start: usize): NewFinalObject {
        const names_slice = FfiWTFStringSlice.fromPtr(_.names_ptr, _.names_len);
        let val_slice = FfiJSValueSlice{};
        unsafe { JSC__MarkedValues__takeSlice(values, start, 0, &val_slice); }
        const obj = unsafe { JSC__JSFinalObject__createDictionary(heap, &names_slice, &val_slice) };
        unsafe { JSC__MarkedValues__finishTake(values, start); }
        return obj;
    }

    /// For many objects. Aborts if there are too few names for a dictionary.
    fn intoShape(move _, heap: JsHeap): Shape {
        const names_slice = FfiWTFStringSlice.fromPtr(_.names_ptr, _.names_len);
        return unsafe { JSC__Structure__createDictionary(heap, &names_slice) };
    }

    ~init() {
        if (_.names_ptr != null) {
            let i: usize = 0;
            while (i < _.names_len) : (i += 1) {
                const s = unsafe { _.names_ptr.?[i] };
                if (s != null) {
                    unsafe { JSC__WTFString__deref(s); }
                }
            }
            unsafe { JSC__DictNames__freeNames(_.names_ptr, _.names_cap); }
            _.names_ptr = null;
            _.names_len = 0;
            _.names_cap = 0;
        }
        if (_.seen_ptr != null) {
            unsafe { JSC__DictNames__freeSeen(_.seen_ptr, _.seen_len); }
            _.seen_ptr = null;
            _.seen_len = 0;
        }
    }
}

/// Safe wrapper over `JsLocal<'a, JSObject>` for enumerable property copying.
pub struct ObjectCopyRef {
    raw: JSObject = null,

    static fn fromRaw(raw: JSObject): ObjectCopyRef {
        return ObjectCopyRef{ raw: raw };
    }

    /// One by one, of a final or a compiled object.
    fn tryCopyEnumerableProperties(heap: JsHeap): NewFinalObject {
        return unsafe { JSC__JSObject__tryCopyEnumerableProperties(_.raw, heap) };
    }
}
