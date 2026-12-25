// Source: bun-v1.5.0 src/jsc/bindgen/cells.rs | Eco: bun-only

//! What a `JsLocal` is known to be, and the handles of what is no JS value.

pub type JsGlobalObject = *!?;
pub type StrongHandle = *!?;
pub type JsObjectPtr = *!?;

/// Opaque C++ `JSC::WeakImpl` handle.
@opaque
pub struct WeakImpl {}

/// Opaque C++ `JSC::JSGlobalObject` / `JsHeap` handle.
@opaque
pub struct JsHeap {}

/// Opaque C++ `JSC::GetterSetter` cell marker.
@opaque
pub struct GetterSetter {}

pub err CellError {
    JsException,
    OutOfMemory,
}

pub @c {
    fn JSC__WeakImpl__allocate(cell: u64): (*WeakImpl!)?;
    fn JSC__WeakImpl__get(weak: *WeakImpl!): u64;
    fn JSC__WeakImpl__deallocate(weak: *WeakImpl!);
    fn JSC__JSCellButterfly__tryCreate(heap: *const JsHeap!, count: u32): u64;
    fn JSC__JSCellButterfly__length(slots: u64): u32;
    fn JSC__JSCellButterfly__get(slots: u64, index: u32): u64;
    fn JSC__JSCellButterfly__set(slots: u64, heap: *const JsHeap!, index: u32, value: u64);

    fn JSC__JSValue__jsType(val: u64): u8;
    fn JSC__JSValue__isCell(val: u64): bool;
    fn JSC__JSValue__isEmpty(val: u64): bool;
    fn JSC__JSValue__jsBoolean(value: bool): u64;
    fn JSC__JSValue__jsNumberFromInt32(value: i32): u64;
    fn JSC__JSValue__getInt32(val: u64, out_val: *i32!): bool;
    fn JSC__JSValue__purifyNaN(val: f64): f64;
    fn JSC__JSValue__jsNumber(val: f64): u64;
    fn JSC__JSArrayBufferView__hasBuffer(val: u64): bool;

    fn JSC__Strong__create(val: u64, global: JsGlobalObject): StrongHandle;
    fn JSC__Strong__deinit(handle: StrongHandle);
    fn JSC__EnsureStillAlive(val: u64);
    fn JSC__VM__isShuttingDown(): bool;
    fn JSC__JsHeap__globalObject(heap: *const JsHeap!): JsGlobalObject;
    fn JSC__JsHeap__toJsValue(heap: *const JsHeap!): u64;
    fn JSC__JsHeap__hasException(heap: *const JsHeap!): bool;
}

/// JSC cell type tag mirroring `JSC::JSType`.
pub enum JSType: u8 {
    Cell = 0,
    String = 2,
    HeapBigInt = 3,
    GetterSetter = 11,
    Object = 22,
    FinalObject = 23,
    Array = 25,
    DerivedArray = 26,
    Map = 27,
    Set = 28,
    ArrayBuffer = 29,
    MinTypedArray = 30,
    MaxTypedArray = 42,
    RegExpObject = 43,
    ErrorInstance = 44,
    WebAssemblyModule = 45,
    CompiledObject = 46,
    WrapperObject = 47,
    MapOrSetIterator = 48,

    static fn fromRaw(raw_val: u8): JSType {
        return @enumFromInt(raw_val);
    }

    fn raw(): u8 {
        return @intFromEnum(_);
    }

    fn isObject(): bool {
        return @intFromEnum(_) >= @intFromEnum(JSType.Object);
    }

    fn isArray(): bool {
        return _ == .Array || _ == .DerivedArray;
    }

    fn isTypedArray(): bool {
        const v = @intFromEnum(_);
        return v >= @intFromEnum(JSType.MinTypedArray) && v <= @intFromEnum(JSType.MaxTypedArray);
    }

    fn isFillable(): bool {
        return _ == .FinalObject || _ == .Array || _ == .DerivedArray || _ == .Map || _ == .Set;
    }
}

/// Transparent encoded `JSValue` wrapper.
@c
pub struct JSValue {
    raw: u64 = 0,

    static fn zero(): JSValue {
        return JSValue{ raw: 0 };
    }

    static fn undefinedVal(): JSValue {
        return JSValue{ raw: 0x0a };
    }

    static fn falseVal(): JSValue {
        return JSValue{ raw: 0x06 };
    }

    static fn trueVal(): JSValue {
        return JSValue{ raw: 0x07 };
    }

    static fn fromEncoded(bits: u64): JSValue {
        return JSValue{ raw: bits };
    }

    fn encoded(): u64 {
        return _.raw;
    }

    fn isEmpty(): bool {
        if (_.raw == 0) return true;
        return unsafe { JSC__JSValue__isEmpty(_.raw) };
    }

    fn isCell(): bool {
        return unsafe { JSC__JSValue__isCell(_.raw) };
    }

    fn jsType(): JSType {
        const tag = unsafe { JSC__JSValue__jsType(_.raw) };
        return JSType.fromRaw(tag);
    }

    static fn jsBoolean(value: bool): JSValue {
        return JSValue{ raw: unsafe { JSC__JSValue__jsBoolean(value) } };
    }

    static fn jsNumberFromInt32(value: i32): JSValue {
        return JSValue{ raw: unsafe { JSC__JSValue__jsNumberFromInt32(value) } };
    }

    fn getInt32(): i32? {
        let out_v: i32 = 0;
        if (unsafe { JSC__JSValue__getInt32(_.raw, &out_v) }) {
            return out_v;
        }
        return null;
    }

    static fn purifyNaN(value: f64): f64 {
        return unsafe { JSC__JSValue__purifyNaN(value) };
    }

    static fn jsNumber(value: f64): JSValue {
        return JSValue{ raw: unsafe { JSC__JSValue__jsNumber(value) } };
    }
}

/// Owned GC root (`Strong`) deterministically released in `~init()`.
pub struct Strong {
    handle: StrongHandle = null,

    static fn create(val: JSValue, global: JsGlobalObject): Strong {
        const h = unsafe { JSC__Strong__create(val.encoded(), global) };
        return Strong{ handle: h };
    }

    fn deinit(*_) {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { JSC__Strong__deinit(h); }
        }
    }

    ~init() {
        _.deinit();
    }
}

/// Class of cells that are JS values (mirrors `JsCellClass` trait).
pub enum CellClass: u8 {
    JSString = 0,
    JSBigInt = 1,
    JSObject = 2,
    JSFinalObject = 3,
    JSCompiledObject = 4,
    JSArray = 5,
    JSMap = 6,
    JSSet = 7,
    JSArrayBuffer = 8,
    JSArrayBufferView = 9,
    RegExpObject = 10,
    ErrorInstance = 11,
    JSWebAssemblyModule = 12,
    JSAtomString = 13,
    JSWrapperObject = 14,
    JSMapOrSetIterator = 15,
    Callable = 16,

    /// Dynamic type test matching `dynamicDowncast` (JSCast.h) and `isErrorInstance()`.
    fn isInstance(value: JSValue): bool {
        const kind = value.jsType();
        return switch (_) {
            .JSString => kind == .String,
            .JSAtomString => kind == .String,
            .JSBigInt => kind == .HeapBigInt,
            .JSObject => kind.isObject(),
            .JSFinalObject => kind == .FinalObject,
            .JSCompiledObject => kind == .CompiledObject,
            .JSArray => kind.isArray(),
            .JSMap => kind == .Map,
            .JSSet => kind == .Set,
            .JSArrayBuffer => kind == .ArrayBuffer,
            .JSArrayBufferView => kind.isTypedArray(),
            .RegExpObject => kind == .RegExpObject,
            .ErrorInstance => kind == .ErrorInstance,
            .JSWebAssemblyModule => kind == .WebAssemblyModule,
            .JSWrapperObject => kind == .WrapperObject,
            .JSMapOrSetIterator => kind == .MapOrSetIterator,
            .Callable => kind.isObject(),
        };
    }
}

/// Base class hierarchy categories (mirrors `Inherits<Base>`).
pub enum CellBase: u8 {
    JSObject = 0,
    JSString = 1,
    BufferSource = 2,
    OrdinaryElements = 3,
    Collection = 4,
    Fillable = 5,
}

/// Compile-time / runtime check mirroring `inherits! { ... }`.
pub fn classInherits(cls: CellClass, base: CellBase): bool {
    return switch (base) {
        .JSObject => switch (cls) {
            .JSFinalObject, .JSArray, .JSMap, .JSSet, .JSArrayBuffer,
            .JSArrayBufferView, .RegExpObject, .JSCompiledObject,
            .ErrorInstance, .JSWrapperObject, .JSMapOrSetIterator, .Callable => true,
            else => false,
        },
        .JSString => cls == .JSAtomString,
        .BufferSource => cls == .JSArrayBuffer || cls == .JSArrayBufferView,
        .OrdinaryElements => cls == .JSFinalObject || cls == .JSArray,
        .Collection => cls == .JSArray || cls == .JSMap || cls == .JSSet,
        .Fillable => cls == .JSFinalObject || cls == .JSArray || cls == .JSMap || cls == .JSSet,
    };
}

/// Marks a final object or an array: its elements are in its butterfly.
pub struct OrdinaryElements {}

/// Marks an array, a `Map` or a `Set`.
pub struct Collection {}

/// Marks a final object, an array, a `Map` or a `Set`: what is filled after creation.
pub struct Fillable {}

/// Transparent local JS value handle.
@c
pub struct JsLocal {
    raw: JSValue = JSValue.zero(),

    static fn fromRaw(val: JSValue): JsLocal {
        return JsLocal{ raw: val };
    }

    static fn undefinedVal(): JsLocal {
        return JsLocal{ raw: JSValue.undefinedVal() };
    }

    fn toJs(): JSValue {
        return _.raw;
    }

    fn downcast(cls: CellClass): JsLocal? {
        if (cls.isInstance(_.raw)) return JsLocal{ raw: _.raw };
        return null;
    }

    fn upcast(from_cls: CellClass, to_base: CellBase): JsLocal {
        std.debug.assert(classInherits(from_cls, to_base));
        return JsLocal{ raw: _.raw };
    }

    /// Creates a GC root (`Strong`) for this value.
    fn toStrong(heap: *const JsHeap!): Strong {
        const global = unsafe { JSC__JsHeap__globalObject(heap) };
        return Strong.create(_.raw, global);
    }

    /// What tells one cell from another while both are alive.
    fn address(): usize {
        return @intCast(_.raw.encoded());
    }

    static fn boolean(value: bool): JsLocal {
        return JsLocal.fromRaw(JSValue.jsBoolean(value));
    }

    static fn int32(value: i32): JsLocal {
        return JsLocal.fromRaw(JSValue.jsNumberFromInt32(value));
    }

    fn asInt32(): i32? {
        return _.raw.getInt32();
    }

    fn isFalse(): bool {
        return _.raw.encoded() == JSValue.falseVal().encoded();
    }

    /// Of any bits. There is only one NaN.
    static fn number(value: f64): JsLocal {
        return JsLocal.fromRaw(JSValue.jsNumber(JSValue.purifyNaN(value)));
    }

    fn hasBuffer(): bool {
        return unsafe { JSC__JSArrayBufferView__hasBuffer(_.raw.encoded()) };
    }
}

// ───────────────────────────── new objects ─────────────────────────────

/// Marks an object that no script has seen while the heap is borrowed.
@c
pub struct Fresh {
    raw: JSValue = JSValue.zero(),

    /// To read it as a regular `JsLocal`.
    fn asSeen(): JsLocal {
        return JsLocal.fromRaw(_.raw);
    }
}

/// Marks a value that is `Fresh` if it is `Fillable`, or a view without a buffer.
@c
pub struct FreshIfFillable {
    raw: JSValue = JSValue.zero(),

    /// Panics if `value` is fillable or a bufferless view.
    static fn notFillable(value: JsLocal): FreshIfFillable {
        const inst = FreshIfFillable{ raw: value.toJs() };
        const view = value.downcast(.JSArrayBufferView);
        const view_ok = if (v := view) v.hasBuffer() else true;
        std.debug.assert(inst.fillable() == null && view_ok);
        return inst;
    }

    fn fillable(): Fresh? {
        if (_.raw.jsType().isFillable()) {
            return Fresh{ raw: _.raw };
        }
        return null;
    }

    fn fresh(cls: CellClass): Fresh? {
        std.debug.assert(classInherits(cls, .Fillable));
        if (cls.isInstance(_.raw)) {
            return Fresh{ raw: _.raw };
        }
        return null;
    }
}

// ───────────────────────────── other handles ─────────────────────────────

/// A cell of class `T`, held by a host call. It is no JS value.
pub fn JsHidden(comptime T: type): type {
    return struct {
        raw: JSValue = JSValue.zero(),

        static fn fromRaw(val: JSValue): @This() {
            return @This(){ raw: val };
        }

        fn toRaw(): JSValue {
            return _.raw;
        }

        /// The collector sees the cell up to here.
        fn keepAlive() {
            unsafe { JSC__EnsureStillAlive(_.raw.encoded()); }
        }

        fn markerType(): type {
            return T;
        }
    };
}

/// Owning wrapper around `JSC::WeakImpl` with deterministic `~init()` deallocation.
pub struct OwnedWeakImpl {
    ptr: (*WeakImpl!)? = null,

    static fn allocate(cell: JSValue): OwnedWeakImpl {
        const p = unsafe { JSC__WeakImpl__allocate(cell.encoded()) };
        return OwnedWeakImpl{ ptr: p };
    }

    /// Empty once the cell is dead.
    fn get(heap: *const JsHeap!): JSValue {
        * = heap;
        if (p := _.ptr) {
            return JSValue.fromEncoded(unsafe { JSC__WeakImpl__get(p) });
        }
        return JSValue.zero();
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            _.ptr = null;
            // The heap frees what is left when it shuts down.
            if (!unsafe { JSC__VM__isShuttingDown() }) {
                unsafe { JSC__WeakImpl__deallocate(p); }
            }
        }
    }

    ~init() {
        _.deinit();
    }
}

/// A global object that outlives its call, and is not kept alive.
pub struct WeakRealm {
    weak: OwnedWeakImpl = OwnedWeakImpl{},

    static fn downgrade(heap: *const JsHeap!): WeakRealm {
        const val = JSValue.fromEncoded(unsafe { JSC__JsHeap__toJsValue(heap) });
        return WeakRealm{ weak: OwnedWeakImpl.allocate(val) };
    }

    fn realm(heap: *const JsHeap!): (*const JsHeap!)? {
        const bits = _.weak.get(heap).encoded();
        if (bits == 0) return null;
        return unsafe { @ptrFromInt(@as(usize, @intCast(bits))) };
    }

    fn deinit(*_) {
        _.weak.deinit();
    }

    ~init() {
        _.deinit();
    }
}

/// Transparent wrapper handle for a native payload attached to a JS cell.
pub fn JsWrapper(comptime T: type): type {
    return struct {
        cell: *!? = null,

        static fn fromRaw(val: JSValue): @This() {
            const addr: usize = @intCast(val.encoded());
            if (addr == 0) return @This(){ cell: null };
            return @This(){ cell: unsafe { @ptrFromInt(addr) } };
        }

        fn toJs(): JSValue {
            if (_.cell == null) return JSValue.zero();
            return JSValue.fromEncoded(@intCast(unsafe { @intFromPtr(_.cell.?) }));
        }

        fn downgrade(): WeakWrapper(T) {
            return WeakWrapper(T){ weak: OwnedWeakImpl.allocate(_.toJs()) };
        }

        fn payloadType(): type {
            return T;
        }
    };
}

/// Weak reference to a `JsWrapper(T)` with deterministic `~init()` release.
pub fn WeakWrapper(comptime T: type): type {
    return struct {
        weak: OwnedWeakImpl = OwnedWeakImpl{},

        fn get(heap: *const JsHeap!): JsWrapper(T)? {
            const bits = _.weak.get(heap).encoded();
            if (bits == 0) return null;
            const addr: usize = @intCast(bits);
            const ptr: *!? = unsafe { @ptrFromInt(addr) };
            return JsWrapper(T){ cell: ptr };
        }

        fn deinit(*_) {
            _.weak.deinit();
        }

        ~init() {
            _.deinit();
        }
    };
}

/// Weak reference to any `JSObject` with deterministic `~init()` release.
pub struct WeakObject {
    weak: OwnedWeakImpl = OwnedWeakImpl{},

    static fn downgrade(obj: JsLocal): WeakObject {
        return WeakObject{ weak: OwnedWeakImpl.allocate(obj.toJs()) };
    }

    fn get(heap: *const JsHeap!): JsLocal? {
        const obj = _.weak.get(heap);
        if (obj.isEmpty()) return null;
        return JsLocal.fromRaw(obj);
    }

    fn deinit(*_) {
        _.weak.deinit();
    }

    ~init() {
        _.deinit();
    }
}

/// Weak reference to any `JSValue`. Non-cell immediates do not go away.
pub struct WeakValue {
    is_cell: bool = false,
    weak: OwnedWeakImpl = OwnedWeakImpl{},
    immediate: JSValue = JSValue.undefinedVal(),

    static fn undefinedVal(): WeakValue {
        return WeakValue{
            is_cell: false,
            weak: OwnedWeakImpl{},
            immediate: JSValue.undefinedVal(),
        };
    }

    static fn init(value: JsLocal): WeakValue {
        const raw = value.toJs();
        if (raw.isCell()) {
            return WeakValue{
                is_cell: true,
                weak: OwnedWeakImpl.allocate(raw),
                immediate: JSValue.zero(),
            };
        }
        return WeakValue{
            is_cell: false,
            weak: OwnedWeakImpl{},
            immediate: raw,
        };
    }

    fn get(heap: *const JsHeap!): JsLocal? {
        const val = if (_.is_cell) _.weak.get(heap) else _.immediate;
        if (val.isEmpty()) return null;
        return JsLocal.fromRaw(val);
    }

    fn deinit(*_) {
        if (_.is_cell) {
            _.weak.deinit();
            _.is_cell = false;
        }
    }

    ~init() {
        _.deinit();
    }
}

/// A `JSC::JSCellButterfly`: a fixed number of slots, each for a `JsLocal`.
pub struct Slots {
    raw: JSValue = JSValue.zero(),

    /// Returns `null` if there is no memory.
    static fn tryCreate(heap: *const JsHeap!, slot_count: u32): Slots? {
        const bits = unsafe { JSC__JSCellButterfly__tryCreate(heap, slot_count) };
        const val = JSValue.fromEncoded(bits);
        if (val.isEmpty()) return null;
        return Slots{ raw: val };
    }

    fn count(): u32 {
        return unsafe { JSC__JSCellButterfly__length(_.raw.encoded()) };
    }

    fn get(index: u32): JsLocal? {
        const val = JSValue.fromEncoded(unsafe { JSC__JSCellButterfly__get(_.raw.encoded(), index) });
        if (val.isEmpty()) return null;
        return JsLocal.fromRaw(val);
    }

    /// Aborts if there is no such slot.
    fn set(heap: *const JsHeap!, index: u32, value: JsLocal) {
        unsafe { JSC__JSCellButterfly__set(_.raw.encoded(), heap, index, value.toJs().encoded()); }
    }

    fn keepAlive() {
        unsafe { JSC__EnsureStillAlive(_.raw.encoded()); }
    }
}

/// As `Slots`, for cells that are no JS values (`JsHidden`).
pub fn HiddenSlots(comptime T: type): type {
    return struct {
        raw: JSValue = JSValue.zero(),

        static fn tryCreate(heap: *const JsHeap!, slot_count: u32): @This()? {
            const slots = Slots.tryCreate(heap, slot_count) ?? return null;
            return @This(){ raw: slots.raw };
        }

        fn count(): u32 {
            return unsafe { JSC__JSCellButterfly__length(_.raw.encoded()) };
        }

        fn get(index: u32): JsHidden(T)? {
            const cell = JSValue.fromEncoded(unsafe { JSC__JSCellButterfly__get(_.raw.encoded(), index) });
            if (cell.isEmpty()) return null;
            return JsHidden(T).fromRaw(cell);
        }

        /// Aborts if there is no such slot.
        fn set(heap: *const JsHeap!, index: u32, cell: JsHidden(T)) {
            unsafe { JSC__JSCellButterfly__set(_.raw.encoded(), heap, index, cell.toRaw().encoded()); }
        }
    };
}

/// What an object stores for a property: its value, a cell for accessors, or nothing.
@c
pub struct DirectValue {
    raw: JSValue = JSValue.zero(),

    static fn fromLocal(value: JsLocal): DirectValue {
        return DirectValue{ raw: value.toJs() };
    }

    fn toRaw(): JSValue {
        return _.raw;
    }

    fn isEmpty(): bool {
        return _.raw.isEmpty();
    }

    fn jsType(): JSType {
        return _.raw.jsType();
    }

    /// A number, a boolean, `null` or `undefined`.
    fn immediate(): JsLocal? {
        if (!_.raw.isEmpty() && !_.raw.isCell()) {
            return JsLocal.fromRaw(_.raw);
        }
        return null;
    }

    fn downcast(cls: CellClass): JsLocal? {
        if (cls.isInstance(_.raw)) return JsLocal.fromRaw(_.raw);
        return null;
    }

    fn accessor(): JsHidden(GetterSetter)? {
        if (_.raw.jsType() == .GetterSetter) {
            return JsHidden(GetterSetter).fromRaw(_.raw);
        }
        return null;
    }
}

/// The result of a C++ function that can leave it empty.
@c
pub struct OrEmpty {
    raw: JSValue = JSValue.zero(),

    static fn empty(): OrEmpty {
        return OrEmpty{ raw: JSValue.zero() };
    }

    static fn fromOpt(value: JsLocal?): OrEmpty {
        if (v := value) return OrEmpty{ raw: v.toJs() };
        return OrEmpty{ raw: JSValue.zero() };
    }

    fn get(): JsLocal? {
        if (_.raw.isEmpty()) return null;
        return JsLocal.fromRaw(_.raw);
    }
}

pub type Maybe = OrEmpty;

/// Exception-checking helpers around C++ calls that can throw on `JsHeap`.
pub fn heapEmptyIsThrow(heap: *const JsHeap!, res: OrEmpty): JsLocal!CellError {
    if (v := res.get()) return v;
    if (unsafe { JSC__JsHeap__hasException(heap) }) return error.JsException;
    return error.JsException;
}

pub fn heapNullIsThrow(comptime T: type, heap: *const JsHeap!, res: T?): T!CellError {
    if (v := res) return v;
    if (unsafe { JSC__JsHeap__hasException(heap) }) return error.JsException;
    return error.JsException;
}

pub fn heapFalseIsThrow(heap: *const JsHeap!, ok: bool)!CellError {
    if (ok) return;
    if (unsafe { JSC__JsHeap__hasException(heap) }) return error.JsException;
    return error.JsException;
}

pub fn heapUnlessThrown(comptime T: type, heap: *const JsHeap!, val: T): T!CellError {
    if (unsafe { JSC__JsHeap__hasException(heap) }) return error.JsException;
    return val;
}
