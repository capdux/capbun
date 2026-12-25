// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/serializer.rs | Eco: bun-only

//! Structured clone serializer: encodes JSC values, object graphs, arrays,
//! maps/sets, typed arrays, buffers, errors, crypto keys, blobs, and transfer
//! lists into WebKit v14 wire format or in-process `Message` format.

import * as fmt from "./format.cp";
import * as sc_val from "./value.cp";
import * as msg from "./message.cp";
import * as tbl from "./table.cp";
import * as nm from "./names.cp";
import * as ckey from "./crypto_key.cp";

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type DirectValue = i64;
pub type JsObject = *!?;
pub type JsFinalObject = *!?;
pub type JsCompiledObject = *!?;
pub type JsArray = *!?;
pub type JsMap = *!?;
pub type JsSet = *!?;
pub type JsArrayBuffer = *!?;
pub type JsArrayBufferView = *!?;
pub type JsString = *!?;
pub type JsBigInt = *!?;
pub type JsRegExpObject = *!?;
pub type JsErrorInstance = *!?;
pub type JsGetterSetter = *!?;
pub type JsDomException = *!?;
pub type JsCryptoKey = *!?;
pub type JsKeyObject = *!?;
pub type JsX509Certificate = *!?;
pub type JsWasmModule = *!?;
pub type JsWasmMemory = *!?;
pub type OrdinaryElements = *!?;
pub type CollectionHandle = *!?;
pub type BufferSourceHandle = *!?;
pub type MapOrSetIterator = *!?;
pub type StructureHandle = *!?;
pub type MarkedObjects = *!?;
pub type MarkedValues = *!?;
pub type MarkedIterators = *!?;
pub type MarkedStrings = *!?;
pub type MarkedStructures = *!?;
pub type WTFString = *!?;
pub type WTFStringImpl = *!?;
pub type BunStringHandle = *!?;
pub type SharedStringHandle = *!?;
pub type ArrayBufferContentsHandle = *!?;
pub type WasmModuleHandle = *!?;
pub type SharedWasmMemoryHandle = *!?;
pub type NativeSharedHandle = *!?;
pub type OpaquePtr = *!?;
pub type KeyPartsHandle = *!?;
pub type FinishWriterFn = *const fn (OpaquePtr, *fmt.Writer);

/// In bytes. The receiver of a message takes over the copy of such a buffer.
pub const LARGE_BUFFER: u64 = 2048;
/// Strings at or above this byte length are attached or long-pooled.
pub const LONG_STRING: usize = 1024;
/// Maximum recursive serializer calls before suspending to the explicit frame stack.
pub const MAX_NESTED_CALLS: u32 = 128;
/// Check for JS termination every this many loop iterations.
pub const STEPS_PER_POLL: u32 = 1024;
/// Upper bound on retained scratch capacity before freeing buffers.
pub const MAX_KEPT_ITEMS: usize = 1 << 14;
/// How many bytes come before the characters in `Pool` for names vs values.
const AS_NAME: usize = 4;
const AS_VALUE: usize = 5;
/// `Lists.names` slot for known structures.
const OF_KNOWN: usize = 0;
/// `Lists.names` slot for temporary stack frames.
const TEMPORARY: usize = 1;
/// Maximum cached known-structure + name entries.
const MAX_KNOWN_ENTRIES: usize = 1 << 14;

pub err Failure {
    DataClone,
    StackOverflow,
    PortNotListed,
    Suspended,
    Unspecified,
    OutOfMemory,
    Thrown,
    TerminationTaken,
}

pub enum Dialect: u8 {
    /// What other versions of Bun read.
    Wire = 0,
    Message = 1,
}

pub enum Context: u8 {
    Default = 0,
    WorkerPostMessage = 1,
    Storage = 2,
}

pub struct Purpose {
    context: Context = .Default,
    has_blobs_flag: bool = true,

    fn leavesMemory(): bool { return _.context == .Storage; }

    fn hasBlobs(): bool { return _.has_blobs_flag; }
}

pub enum ElementsKind: u8 {
    Int32 = 0,
    Double = 1,
    Values = 2,
}

@c pub struct ElementsView {
    kind: u8 = 0,
    ptr: ([*]const u64!)? = null,
    len: usize = 0,
}

pub enum ListingKind: u8 {
    None = 0,
    OfStructure = 1,
    OfObject = 2,
}

pub enum SerializableClass: u8 {
    None = 0,
    Blob = 1,
    Histogram = 2,
    Other = 3,
}

pub enum KeyType: u8 {
    Secret = 0,
    Public = 1,
    Private = 2,
}

pub enum BuiltinNameId: u8 {
    Name = 0,
    Message = 1,
    Line = 2,
    Column = 3,
    SourceURL = 4,
    Stack = 5,
}

pub @c {
    fn SCSer__Buf__alloc(size: usize, align_val: usize): *!?;
    fn SCSer__Buf__free(ptr: *!?, size: usize, align_val: usize);
    fn SCSer__fastRandom(): u64;
    fn SCSer__handleOom();

    // Heap / Scope / Polling
    fn SCSer__JsScope__heap(cx: JsScope): JsHeap;
    fn SCSer__JsHeap__checkTermination(heap: JsHeap): u8;
    fn SCSer__JsHeap__latin1AtomFor(heap: JsHeap, s: WTFStringImpl): WTFString;
    fn SCSer__JsHeap__shareStringInPlace(heap: JsHeap, s: WTFStringImpl): SharedStringHandle;

    // Strings
    fn SCSer__JSString__resolve(s: JsString, heap: JsHeap, out_err: *u8!): WTFStringImpl;
    fn SCSer__JSString__resolved(s: JsString, heap: JsHeap): WTFStringImpl;
    fn SCSer__WTFStringImpl__byteLen(s: WTFStringImpl): usize;
    fn SCSer__WTFStringImpl__bytePtr(s: WTFStringImpl): ([*]const u8!)?;
    fn SCSer__WTFStringImpl__is8Bit(s: WTFStringImpl): bool;
    fn SCSer__WTFStringImpl__hash(s: WTFStringImpl): u32;
    fn SCSer__WTFString__retainFromImpl(s: WTFStringImpl): WTFString;
    fn SCSer__WTFString__release(s: WTFString);
    fn SCSer__SharedString__tryCopy(s: WTFStringImpl): SharedStringHandle;
    fn SCSer__SharedString__clone(s: SharedStringHandle): SharedStringHandle;
    fn SCSer__SharedString__hash(s: SharedStringHandle): u32;
    fn SCSer__SharedString__impl(s: SharedStringHandle): WTFStringImpl;
    fn SCSer__SharedString__release(s: SharedStringHandle);
    fn SCSer__BunString__intoWtf(s: BunStringHandle): WTFString;
    fn SCSer__BunString__utf8Len(s: BunStringHandle): usize;
    fn SCSer__BunString__utf8Ptr(s: BunStringHandle): ([*]const u8!)?;
    fn SCSer__BunString__release(s: BunStringHandle);

    // JSValue / JsLocal helpers
    fn SCSer__JSValue__isCell(encoded: u64): bool;
    fn SCSer__JSValue__getNumber(v: JsLocal, out_num: *f64!): bool;
    fn SCSer__JSValue__asBoolean(v: JsLocal): bool;
    fn SCSer__JSValue__isString(v: JsLocal): bool;
    fn SCSer__JSValue__toBunString(cx: JsScope, v: JsLocal, out_err: *u8!): BunStringHandle;

    // MarkedList handles (scoped by host C++/Zig bridge)
    fn SCSer__MarkedObjects__create(): MarkedObjects;
    fn SCSer__MarkedObjects__destroy(list: MarkedObjects);
    fn SCSer__MarkedObjects__len(list: MarkedObjects): usize;
    fn SCSer__MarkedObjects__get(list: MarkedObjects, idx: usize): JsObject;
    fn SCSer__MarkedObjects__pushEmpty(list: MarkedObjects);

    fn SCSer__MarkedValues__create(): MarkedValues;
    fn SCSer__MarkedValues__destroy(list: MarkedValues);
    fn SCSer__MarkedValues__len(list: MarkedValues): usize;
    fn SCSer__MarkedValues__get(list: MarkedValues, idx: usize, out_found: *bool!): DirectValue;
    fn SCSer__MarkedValues__push(list: MarkedValues, v: DirectValue);
    fn SCSer__MarkedValues__truncate(list: MarkedValues, new_len: usize);

    fn SCSer__MarkedIterators__create(): MarkedIterators;
    fn SCSer__MarkedIterators__destroy(list: MarkedIterators);
    fn SCSer__MarkedIterators__len(list: MarkedIterators): usize;
    fn SCSer__MarkedIterators__get(list: MarkedIterators, idx: usize): MapOrSetIterator;
    fn SCSer__MarkedIterators__push(list: MarkedIterators, it: MapOrSetIterator);
    fn SCSer__MarkedIterators__truncate(list: MarkedIterators, new_len: usize);

    fn SCSer__MarkedStrings__create(): MarkedStrings;
    fn SCSer__MarkedStrings__destroy(list: MarkedStrings);
    fn SCSer__MarkedStrings__len(list: MarkedStrings): usize;
    fn SCSer__MarkedStrings__push(list: MarkedStrings, s: JsString);

    fn SCSer__MarkedStructures__create(): MarkedStructures;
    fn SCSer__MarkedStructures__destroy(list: MarkedStructures);
    fn SCSer__MarkedStructures__push(list: MarkedStructures, s: StructureHandle);

    // Objects / Structures / InlineSlots
    fn SCSer__JSObject__isMarkedAsUncloneable(obj: JsObject, heap: JsHeap): bool;
    fn SCSer__JSObject__isOrdinaryData(obj: JsObject, cx: JsScope): bool;
    fn SCSer__JSObject__address(obj: JsObject): usize;
    fn SCSer__JSObject__toJsValue(obj: JsObject): JsLocal;
    fn SCSer__JSObject__getBuiltin(cx: JsScope, obj: JsObject, name_id: u8, out_err: *u8!): JsLocal;
    fn SCSer__JSObject__getOwnDataBuiltin(cx: JsScope, obj: JsObject, name_id: u8, out_found: *bool!, out_err: *u8!): JsLocal;
    fn SCSer__JSFinalObject__structureId(obj: JsFinalObject): u32;
    fn SCSer__JSFinalObject__structure(obj: JsFinalObject): StructureHandle;
    fn SCSer__JSFinalObject__listing(obj: JsFinalObject): u8;
    fn SCSer__JSFinalObject__inlineSlotCount(obj: JsFinalObject): u32;
    fn SCSer__JSFinalObject__inlineSlotsAreAll(obj: JsFinalObject): bool;
    fn SCSer__JSFinalObject__inlineSlotGet(obj: JsFinalObject, slot: i32): DirectValue;
    fn SCSer__JSFinalObject__slot(obj: JsFinalObject, slot: i32): DirectValue;
    fn SCSer__JSFinalObject__hasElements(obj: JsFinalObject): bool;
    fn SCSer__JSFinalObject__upcastObject(obj: JsFinalObject): JsObject;
    fn SCSer__JSFinalObject__upcastOrdinary(obj: JsFinalObject): OrdinaryElements;
    fn SCSer__JSCompiledObject__upcastObject(obj: JsCompiledObject): JsObject;
    fn SCSer__OrdinaryElements__directElement(elem: OrdinaryElements, index: u32): DirectValue;
    fn SCSer__OrdinaryElements__sparseElementCount(elem: OrdinaryElements): u32;
    fn SCSer__GetterSetter__callGetter(acc: JsGetterSetter, cx: JsScope, obj: JsObject, out_err: *u8!): JsLocal;

    // Arrays
    fn SCSer__JSArray__upcastObject(arr: JsArray): JsObject;
    fn SCSer__JSArray__upcastOrdinary(arr: JsArray): OrdinaryElements;
    fn SCSer__JSArray__mayHaveEnumerableNames(arr: JsArray): bool;
    fn SCSer__JSArray__length(arr: JsArray): u32;
    fn SCSer__JSArray__vectorLength(arr: JsArray): u32;
    fn SCSer__JSArray__skipHoles(arr: JsArray, start: u32, end: u32): u32;
    fn SCSer__JSArray__elementsView(arr: JsArray, heap: JsHeap, out_view: *ElementsView!): bool;

    // Map / Set / Iterators
    fn SCSer__JSMap__upcastObject(m: JsMap): JsObject;
    fn SCSer__JSMap__entries(m: JsMap, heap: JsHeap): MapOrSetIterator;
    fn SCSer__JSMap__mayHaveEnumerableNames(m: JsMap): bool;
    fn SCSer__JSSet__upcastObject(s: JsSet): JsObject;
    fn SCSer__JSSet__keys(s: JsSet, heap: JsHeap): MapOrSetIterator;
    fn SCSer__JSSet__mayHaveEnumerableNames(s: JsSet): bool;
    fn SCSer__MapOrSetIterator__next(it: MapOrSetIterator, heap: JsHeap, out_key: *JsLocal!, out_has_val: *bool!, out_val: *JsLocal!): bool;

    // BigInt / RegExp
    fn SCSer__JSBigInt__isNegative(bi: JsBigInt): bool;
    fn SCSer__JSBigInt__digitCount(bi: JsBigInt): usize;
    fn SCSer__JSBigInt__digitAt(bi: JsBigInt, idx: usize): u64;
    fn SCSer__JSRegExp__upcastObject(re: JsRegExpObject): JsObject;
    fn SCSer__JSRegExp__pattern(re: JsRegExpObject): BunStringHandle;
    fn SCSer__JSRegExp__flags(re: JsRegExpObject, dst: [*]u8!, cap: usize): usize;

    // ArrayBuffer / TypedArray / BufferSource
    fn SCSer__JSArrayBuffer__upcastObject(buf: JsArrayBuffer): JsObject;
    fn SCSer__JSArrayBuffer__upcastSource(buf: JsArrayBuffer): BufferSourceHandle;
    fn SCSer__JSArrayBuffer__address(buf: JsArrayBuffer): usize;
    fn SCSer__JSArrayBuffer__isDetached(buf: JsArrayBuffer): bool;
    fn SCSer__JSArrayBuffer__isShared(buf: JsArrayBuffer): bool;
    fn SCSer__JSArrayBuffer__tryShareContents(buf: JsArrayBuffer): ArrayBufferContentsHandle;
    fn SCSer__JSArrayBuffer__byteLength(buf: JsArrayBuffer): u64;
    fn SCSer__JSArrayBuffer__maxByteLength(buf: JsArrayBuffer, out_has_max: *bool!): u64;
    fn SCSer__BufferSource__tryCopyContents(src: BufferSourceHandle): ArrayBufferContentsHandle;
    fn SCSer__BufferSource__copyBytesTo(src: BufferSourceHandle, dst: [*]u8!, len: usize): usize;
    fn SCSer__JSArrayBufferView__upcastObject(view: JsArrayBufferView): JsObject;
    fn SCSer__JSArrayBufferView__upcastSource(view: JsArrayBufferView): BufferSourceHandle;
    fn SCSer__JSArrayBufferView__address(view: JsArrayBufferView): usize;
    fn SCSer__JSArrayBufferView__isOutOfBounds(view: JsArrayBufferView): bool;
    fn SCSer__JSArrayBufferView__viewType(view: JsArrayBufferView): u8;
    fn SCSer__JSArrayBufferView__rawByteOffset(view: JsArrayBufferView): u64;
    fn SCSer__JSArrayBufferView__rawByteLength(view: JsArrayBufferView): u64;
    fn SCSer__JSArrayBufferView__isAutoLength(view: JsArrayBufferView): bool;
    fn SCSer__JSArrayBufferView__existingBuffer(view: JsArrayBufferView, heap: JsHeap, out_err: *u8!): JsArrayBuffer;
    fn SCSer__JSArrayBufferView__buffer(view: JsArrayBufferView, cx: JsScope, out_err: *u8!): JsArrayBuffer;

    // CryptoKey / Certificate / KeyObject / Wasm / DOMException / Error / Serializable
    fn SCSer__CryptoKey__isExtractable(key: JsCryptoKey): bool;
    fn SCSer__CryptoKey__export(key: JsCryptoKey, out_props: *ckey.CryptoKeyProperties!, out_parts: *KeyPartsHandle!): bool;
    fn SCSer__KeyParts__release(parts: KeyPartsHandle);
    fn SCSer__WasmModule__cloneHandle(m: JsWasmModule): WasmModuleHandle;
    fn SCSer__WasmMemory__isShared(m: JsWasmMemory): bool;
    fn SCSer__WasmMemory__cloneShared(m: JsWasmMemory): SharedWasmMemoryHandle;
    fn SCSer__DOMException__message(ex: JsDomException, heap: JsHeap): JsString;
    fn SCSer__DOMException__name(ex: JsDomException, heap: JsHeap): JsString;
    fn SCSer__Certificate__exportDer(cert: JsX509Certificate): KeyPartsHandle;
    fn SCSer__KeyObject__keyType(key: JsKeyObject): u8;
    fn SCSer__KeyObject__export(key: JsKeyObject): KeyPartsHandle;
    fn SCSer__ErrorInstance__materialize(err_obj: JsErrorInstance, cx: JsScope): u8;
    fn SCSer__Serializable__classOf(v: JsLocal): u8;
    fn SCSer__Serializable__writeBlob(v: JsLocal, writer: *fmt.Writer!): bool;
    fn SCSer__Serializable__share(v: JsLocal): NativeSharedHandle;

    // Transferred & Attachments lookup helpers
    fn SCSer__Addresses__find(addrs: msg.AddressesHandle, addr: usize, out_found: *bool!): u32;
    fn SCSer__Attachments__sharedStringAt(list: msg.AttachmentsHandle, idx: usize): SharedStringHandle;

    // CryptoKey writer bridge
    fn SCSer__CryptoKey__writeToWriter(writer: *fmt.Writer!, props: *const ckey.CryptoKeyProperties!, parts: KeyPartsHandle);
}

// ── Error mapping & polling helpers ──

fn mapErrCode(code: u8): Failure {
    if (code == 1) return Failure.DataClone;
    if (code == 2) return Failure.StackOverflow;
    if (code == 3) return Failure.PortNotListed;
    if (code == 4) return Failure.Suspended;
    if (code == 5) return Failure.OutOfMemory;
    if (code == 6) return Failure.Thrown;
    if (code == 7) return Failure.TerminationTaken;
    return Failure.Unspecified;
}

fn mapNamesErr(e: nm.NamesError): Failure {
    if (e == nm.NamesError.Thrown) return Failure.Thrown;
    if (e == nm.NamesError.TerminationTaken) return Failure.TerminationTaken;
    return Failure.OutOfMemory;
}

fn checkTermination(heap: JsHeap)!Failure {
    const code = unsafe { SCSer__JsHeap__checkTermination(heap) };
    if (code != 0) return mapErrCode(code);
}

fn poll(heap: JsHeap, index: u32)!Failure {
    if ((index % STEPS_PER_POLL) == (STEPS_PER_POLL - 1)) { checkTermination(heap)?; }
}

fn pollAtName(heap: JsHeap, name: *const nm.Name, index: u32)!Failure {
    const step_idx: u32 = if (name.isLong()) 0xFFFF_FFFF else index;
    poll(heap, step_idx)?;
}

fn addressOfImpl(s: WTFStringImpl): usize {
    if (s == null) return 0;
    return unsafe { @intFromPtr(s) };
}

fn fromNamesText(t: nm.Text): fmt.Text {
    const enc: fmt.TextEncoding = if (t.encoding == .Latin1) .Latin1 else .Utf16;
    return fmt.Text.init(t.bytes, enc);
}

fn implText(s: WTFStringImpl): fmt.Text {
    const is_8 = unsafe { SCSer__WTFStringImpl__is8Bit(s) };
    const enc: fmt.TextEncoding = if (is_8) .Latin1 else .Utf16;
    const n = unsafe { SCSer__WTFStringImpl__byteLen(s) };
    if (n == 0) return fmt.Text.init("", enc);
    if (p := unsafe { SCSer__WTFStringImpl__bytePtr(s) }) { return fmt.Text.init(unsafe { p[0..n] }, enc); }
    return fmt.Text.init("", enc);
}

/// Format unsigned 32-bit integer into ASCII decimal digits in `buf`.
fn formatU32(buf: *[16]u8, value: u32): []const u8 {
    if (value == 0) {
        buf[0] = '0';
        return buf[0..1];
    }
    let tmp: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let v = value;
    let n: usize = 0;
    while (v != 0) {
        tmp[n] = @as(u8, @intCast('0' + (v % 10)));
        v /= 10;
        n += 1;
    }
    let i: usize = 0;
    while (i < n) : (i += 1) { buf[i] = tmp[n - 1 - i]; }
    return buf[0..n];
}

// ── RAII generic growable vector (raw_alloc=0, zig_unmanaged=0) ──

fn SerVec(comptime T: type): type {
    return struct {
        ptr: ([*]T!)? = null,
        len: usize = 0,
        cap: usize = 0,

        static fn init(): @This() { return @This(){ ptr: null, len: 0, cap: 0 }; }

        fn isEmpty(): bool { return _.len == 0; }

        fn slice(): []const T {
            if (_.len == 0) return [];
            if (p := _.ptr) return unsafe { p[0.._.len] };
            return [];
        }

        fn sliceMut(*_): []T {
            if (_.len == 0) return [];
            if (p := _.ptr) return unsafe { p[0.._.len] };
            return [];
        }

        fn tryReserve(*_, additional: usize): bool {
            const needed = _.len + additional;
            if (needed <= _.cap) return true;
            const doubled = if (_.cap == 0) @as(usize, 8) else _.cap * 2;
            const new_cap = if (doubled > needed) doubled else needed;
            const byte_size = new_cap * @sizeOf(T);
            const raw = unsafe { SCSer__Buf__alloc(byte_size, @alignOf(T)) };
            if (raw == null) return false;
            const new_ptr: [*]T! = unsafe { @ptrCast(@alignCast(raw)) };
            if (_.len > 0) {
                if (old := _.ptr) {
                    let i: usize = 0;
                    while (i < _.len) : (i += 1) { unsafe { new_ptr[i] = old[i]; } }
                }
            }
            if (old := _.ptr) { unsafe { SCSer__Buf__free(old, _.cap * @sizeOf(T), @alignOf(T)); } }
            _.ptr = new_ptr;
            _.cap = new_cap;
            return true;
        }

        fn push(*_, item: T) {
            if (!_.tryReserve(1)) {
                unsafe { SCSer__handleOom(); }
                return;
            }
            if (p := _.ptr) {
                unsafe { p[_.len] = item; }
                _.len += 1;
            }
        }

        fn pop(*_): T? {
            if (_.len == 0) return null;
            _.len -= 1;
            if (p := _.ptr) { return unsafe { p[_.len] }; }
            return null;
        }

        fn clear(*_) { _.len = 0; }

        fn truncate(*_, new_len: usize) { if (new_len < _.len) { _.len = new_len; } }

        fn reverseRange(*_, start: usize) {
            if (start >= _.len) return;
            if (p := _.ptr) {
                let lo = start;
                let hi = _.len - 1;
                while (lo < hi) {
                    const tmp = unsafe { p[lo] };
                    unsafe {
                        p[lo] = p[hi];
                        p[hi] = tmp;
                    }
                    lo += 1;
                    hi -= 1;
                }
            }
        }

        ~init() {
            if (p := _.ptr) {
                if (_.cap > 0) { unsafe { SCSer__Buf__free(p, _.cap * @sizeOf(T), @alignOf(T)); } }
                _.ptr = null;
            }
            _.len = 0;
            _.cap = 0;
        }
    };
}

// ── Known structures & lists ──

struct RecentKnown {
    id: u32 = 0,
    index: u32 = 0,
}

struct Known {
    id: u32 = 0,
    /// In `names[OF_KNOWN]`.
    names: nm.RangeU32 = nm.RangeU32{ start: 0, end: 0 },
    /// The number of its `NEW_SHAPE`.
    shape: u32? = null,
}

struct KnownMatchCtx {
    list: []const Known,
    id: u32,
}

fn matchKnownById(raw_ctx: OpaquePtr, index: u32): bool {
    const ctx: *const KnownMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const list = unsafe { ctx.list };
    const target = unsafe { ctx.id };
    return list[index as usize].id == target;
}

/// What this call has read from structures.
struct KnownStructures {
    by_id: tbl.IndexTable = tbl.IndexTable{},
    recent: [16]RecentKnown = undefined,
    list: SerVec(Known) = SerVec(Known).init(),

    static fn init(): KnownStructures {
        let ks = KnownStructures{
            by_id: tbl.IndexTable{},
            recent: undefined,
            list: SerVec(Known).init(),
        };
        let i: usize = 0;
        while (i < 16) : (i += 1) { ks.recent[i] = RecentKnown{}; }
        return ks;
    }

    fn recentSlot(id: u32): usize { return @as(usize, (id *% 0x9E37_79B9) >> 28); }

    fn findAmongRecent(id: u32): u32? {
        const slot = _.recent[_.recentSlot(id)];
        if (slot.id == id && (slot.index as usize) < _.list.len) { return slot.index; }
        return null;
    }

    fn setRecent(*_, id: u32, index: u32) { _.recent[_.recentSlot(id)] = RecentKnown{ id: id, index: index }; }

    fn find(id: u32): u32? {
        const ctx = KnownMatchCtx{ list: _.list.slice(), id: id };
        return _.by_id.find(tbl.Hash.ofNumber(@as(u64, id)), unsafe { &ctx }, matchKnownById);
    }

    fn push(*_, known: Known): u32 {
        if (_.by_id.isFull()) {
            const count = _.list.len;
            _.by_id.emptyWithRoomForMoreThan(count) catch {
                unsafe { SCSer__handleOom(); }
                return 0;
            };
            const items = _.list.slice();
            let i: usize = 0;
            while (i < count) : (i += 1) {
                _.by_id.insert(tbl.Hash.ofNumber(@as(u64, items[i].id)), @as(u32, @intCast(i)));
            }
        }
        const index: u32 = @intCast(_.list.len);
        _.by_id.insert(tbl.Hash.ofNumber(@as(u64, known.id)), index);
        _.list.push(known);
        return index;
    }

    fn clear(*_) {
        _.by_id.clear();
        let i: usize = 0;
        while (i < 16) : (i += 1) { _.recent[i] = RecentKnown{}; }
        _.list.clear();
    }
}

/// An array with elements in a hash table.
struct Sparse {
    /// Its number.
    array: u32 = 0,
    /// Of their indices, which are the last in `names[TEMPORARY].indices`.
    start: u32 = 0,
    /// The epoch that they are from.
    listed_in: u32? = null,
    /// What it has taken to do without them.
    steps: u64 = 0,
}

union(enum) Source {
    /// With this index in `known`.
    slots_of_structure: u32,
    slots_of_object,
    held,
    found,
    lookup: u8,

    fn list(): usize {
        return switch (_) {
            .slots_of_structure => OF_KNOWN,
            .slots_of_object, .held, .found => TEMPORARY,
            .lookup => |idx| @as(usize, idx),
        };
    }
}

struct Lengths {
    names: nm.Mark = nm.MARK_END,
    held: u32 = 0xFFFF_FFFF,

    static const UNCHANGED = Lengths{
        names: nm.MARK_END,
        held: 0xFFFF_FFFF,
    };
}

struct Properties {
    /// In `names[TEMPORARY].indices`.
    indices: nm.RangeU32,
    names: nm.RangeU32,
    source: Source,
    /// The names have been written.
    is_shaped: bool,
    /// When `source` was last known to be right.
    epoch: u32,
    lengths_before: Lengths,
}

struct EntriesFrame {
    end_tag: u8,
    holds_value: bool,
}

union(enum) Members {
    elements: nm.RangeU32,
    dense_elements: nm.RangeU32,
    entries: EntriesFrame,
    properties: Properties,
}

struct Frame {
    /// Its number.
    object: u32,
    members: Members,
}

struct Lists {
    frames: SerVec(Frame) = SerVec(Frame).init(),
    names_known: nm.Names = nm.Names.init(),
    names_temp: nm.Names = nm.Names.init(),
    known: KnownStructures = KnownStructures.init(),
    sparse: SerVec(Sparse) = SerVec(Sparse).init(),

    static fn init(): Lists {
        return Lists{
            frames: SerVec(Frame).init(),
            names_known: nm.Names.init(),
            names_temp: nm.Names.init(),
            known: KnownStructures.init(),
            sparse: SerVec(Sparse).init(),
        };
    }

    /// A structure counts as four names.
    fn knownCount(): usize { return _.names_known.entries.len + 4 * _.known.list.len; }

    fn namesAt(*_, list_idx: usize): *nm.Names {
        if (list_idx == OF_KNOWN) return &_.names_known;
        return &_.names_temp;
    }
}

// ── String Pool ──

/// A string that has been written.
struct Pooled {
    start: u32 = 0,
    header: u32 = 0,
    hash: u32 = 0,

    fn text(writer: *const fmt.Writer): fmt.Text? {
        const written = writer.written();
        const st: usize = _.start;
        if (st > written.len) return null;
        const rest = written[st..written.len];
        const byte_len = fmt.byteLength(_.header);
        if (byte_len > rest.len) return null;
        return fmt.Text.init(rest[0..byte_len], fmt.encodingInHeader(_.header));
    }

    fn is(writer: *const fmt.Writer, target: fmt.Text): bool {
        if (it := _.text(writer)) { return isSameText(it, target); }
        return false;
    }

    fn isWideFormOf(writer: *const fmt.Writer, packed_val: u128, length: usize): bool {
        let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u128, &buf, packed_val, .little);
        return _.is(writer, fmt.Text.init(buf[0..length], .Latin1));
    }
}

fn isSameText(a: fmt.Text, b: fmt.Text): bool {
    if (a.encoding == b.encoding) { return std.mem.eql(u8, a.bytes, b.bytes); }
    const narrow = if (a.encoding == .Latin1) a else b;
    const wide = if (a.encoding == .Latin1) b else a;
    if (wide.bytes.len != narrow.bytes.len * 2) return false;
    let i: usize = 0;
    while (i < narrow.bytes.len) : (i += 1) {
        if (wide.bytes[i * 2] != narrow.bytes[i] || wide.bytes[i * 2 + 1] != 0) { return false; }
    }
    return true;
}

struct PoolShortMatchCtx {
    strings: []const Pooled,
    writer: *const fmt.Writer,
    header: u32,
    packed_val: u128,
    length: usize,
}

fn matchPooledShort(raw_ctx: OpaquePtr, index: u32): bool {
    const ctx: *const PoolShortMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const writer = unsafe { ctx.writer };
    if (writer.has_failed) return true;
    const it = unsafe { ctx.strings[index as usize] };
    const hdr = unsafe { ctx.header };
    const pval = unsafe { ctx.packed_val };
    const length = unsafe { ctx.length };
    if (it.header == hdr) {
        if (got := writer.packAt(@as(usize, it.start), length)) { return got == pval; }
        return false;
    }
    return it.isWideFormOf(writer, pval, length);
}

struct PoolTextMatchCtx {
    strings: []const Pooled,
    writer: *const fmt.Writer,
    text: fmt.Text,
}

fn matchPooledText(raw_ctx: OpaquePtr, index: u32): bool {
    const ctx: *const PoolTextMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const writer = unsafe { ctx.writer };
    if (writer.has_failed) return true;
    const it = unsafe { ctx.strings[index as usize] };
    return it.is(writer, unsafe { ctx.text });
}

struct PoolAddResult {
    index: u32,
    header: u64,
}

/// The strings that `STRING_POOL` refers to.
struct Pool {
    table: tbl.IndexTable = tbl.IndexTable{},
    strings: SerVec(Pooled) = SerVec(Pooled).init(),
    index_width: usize = 1,
    seeds: [2]u64 = [0, 0],

    static fn init(): Pool {
        return Pool{
            table: tbl.IndexTable{},
            strings: SerVec(Pooled).init(),
            index_width: 1,
            seeds: [unsafe { SCSer__fastRandom() }, unsafe { SCSer__fastRandom() }],
        };
    }

    fn clear(*_) {
        _.table.clear();
        _.strings.clear();
        _.index_width = 1;
    }

    fn referTo(comptime AS: usize, writer: *fmt.Writer, index: u32) {
        if (AS == AS_NAME) {
            writer.pooledString(index, _.index_width);
        } else { writer.pooledStringValue(index, _.index_width); }
    }

    fn makeRoom(*_, writer: *fmt.Writer): bool {
        const count = _.strings.len;
        if (!writer.has_failed) {
            let grown = true;
            _.table.emptyWithRoomForMoreThan(count) catch { grown = false; };
            if (grown) {
                const items = _.strings.slice();
                let i: usize = 0;
                while (i < count) : (i += 1) { _.table.insert(tbl.Hash.ofHash(items[i].hash), @as(u32, @intCast(i))); }
                const target_room = _.table.slots_len;
                const extra = if (target_room > count) target_room - count else 1;
                if (!_.strings.tryReserve(extra)) { writer.has_failed = true; }
            } else { writer.has_failed = true; }
        }
        if (writer.has_failed) { _.table = tbl.IndexTable{}; }
        return !writer.has_failed;
    }

    fn add(*_, comptime AS: usize, writer: *const fmt.Writer, header: u32, hash: u32): PoolAddResult {
        const index = _.strings.len;
        _.strings.push(Pooled{
            start: @as(u32, @intCast(writer.len() + AS)),
            header: header,
            hash: hash,
        });
        if (@as(u8, @truncate(index)) == 0xFF) { _.index_width = fmt.indexWidth(index + 1); }
        const out_header: u64 = if (AS == AS_NAME)
            @as(u64, header)
        else
            (@as(u64, header) << 8) | @as(u64, fmt.Tag.STRING);
        return PoolAddResult{
            index: @as(u32, @intCast(index)),
            header: out_header,
        };
    }

    fn hashShort(packed_val: u128, length: usize): u32 {
        return @as(u32, @truncate(fmt.fold(packed_val, _.seeds))) +% @as(u32, @intCast(length));
    }

    fn mix(engine_hash: u32): u32 {
        const mixed = (@as(u64, engine_hash) ^ _.seeds[0]) *% (_.seeds[1] | 1);
        return @as(u32, @truncate(mixed >> 32));
    }

    fn shortLatin1(*_, comptime AS: usize, writer: *fmt.Writer, packed_val: u128, length: usize): u32 {
        const header: u32 = @as(u32, @intCast(length)) | fmt.IS_8BIT;
        const hash = _.hashShort(packed_val, length);
        if (_.table.isFull() && !_.makeRoom(writer)) { return 0; }
        const next: u32 = @intCast(_.strings.len);
        const ctx = PoolShortMatchCtx{
            strings: _.strings.slice(),
            writer: writer,
            header: header,
            packed_val: packed_val,
            length: length,
        };
        if (existing := _.table.findOrInsert(tbl.Hash.ofHash(hash), next, unsafe { &ctx }, matchPooledShort)) {
            _.referTo(AS, writer, existing);
            return existing;
        }
        const added = _.add(AS, writer, header, hash);
        writer.writePacked(AS, added.header, packed_val, length);
        return added.index;
    }

    fn otherText(
        *_,
        comptime AS: usize,
        writer: *fmt.Writer,
        text: fmt.Text,
        engine_hash: u32,
        heap: JsHeap,
        raw_impl: WTFStringImpl,
        try_narrow: bool,
    ): u32 {
        const unit_count = text.bytes.len / 2;
        let is_narrow_utf16 = false;
        if (text.encoding == .Utf16 && unit_count <= 16) {
            is_narrow_utf16 = true;
            let i: usize = 0;
            while (i < unit_count) : (i += 1) {
                if (text.bytes[i * 2 + 1] != 0) {
                    is_narrow_utf16 = false;
                    break;
                }
            }
        }
        let hash: u32 = 0;
        if (is_narrow_utf16) {
            let packed_val: u128 = 0;
            let k = unit_count;
            while (k > 0) {
                k -= 1;
                packed_val = (packed_val << 8) | @as(u128, text.bytes[k * 2]);
            }
            hash = _.hashShort(packed_val, unit_count);
        } else { hash = _.mix(engine_hash); }
        if (_.table.isFull() && !_.makeRoom(writer)) { return 0; }
        const next: u32 = @intCast(_.strings.len);
        const ctx = PoolTextMatchCtx{
            strings: _.strings.slice(),
            writer: writer,
            text: text,
        };
        if (existing := _.table.findOrInsert(tbl.Hash.ofHash(hash), next, unsafe { &ctx }, matchPooledText)) {
            _.referTo(AS, writer, existing);
            return existing;
        }
        let narrow_wtf: WTFString = null;
        if (try_narrow && raw_impl != null) { narrow_wtf = unsafe { SCSer__JsHeap__latin1AtomFor(heap, raw_impl) }; }
        defer { if (narrow_wtf != null) { unsafe { SCSer__WTFString__release(narrow_wtf); } } }
        const out_text = if (narrow_wtf != null) implText(narrow_wtf) else text;
        const added = _.add(AS, writer, fmt.textHeader(out_text), hash);
        writer.withHeader(AS, added.header, out_text.bytes);
        return added.index;
    }

    fn string(
        *_,
        comptime AS: usize,
        writer: *fmt.Writer,
        heap: JsHeap,
        s: WTFStringImpl,
        dialect: Dialect,
    ): u32 {
        const text = implText(s);
        if (text.encoding == .Latin1 && text.bytes.len <= 16) {
            return _.shortLatin1(
                AS,
                writer,
                fmt.pack(fmt.RacyBytes.fromSlice(text.bytes)),
                text.bytes.len,
            );
        }
        const try_narrow = (dialect == .Wire) && (text.encoding == .Utf16);
        const h = unsafe { SCSer__WTFStringImpl__hash(s) };
        return _.otherText(AS, writer, text, h, heap, s, try_narrow);
    }

    fn value(*_, writer: *fmt.Writer, heap: JsHeap, s: WTFStringImpl): u32 {
        return _.string(AS_VALUE, writer, heap, s, .Wire);
    }
}

// ── Strings, Graph, Scratch ──

struct CopiedEntry {
    hash: u32 = 0,
    place: u32 = 0,
}

struct Strings {
    pool: Pool = Pool.init(),
    recent: tbl.RecentAddresses = tbl.RecentAddresses{},
    long: tbl.Addresses = tbl.Addresses{},
    long_places: SerVec(u32) = SerVec(u32).init(),
    retained: SerVec(WTFString) = SerVec(WTFString).init(),
    copies: tbl.IndexTable = tbl.IndexTable{},
    copied: SerVec(CopiedEntry) = SerVec(CopiedEntry).init(),

    static fn init(): Strings {
        return Strings{
            pool: Pool.init(),
            recent: tbl.RecentAddresses{},
            long: tbl.Addresses{},
            long_places: SerVec(u32).init(),
            retained: SerVec(WTFString).init(),
            copies: tbl.IndexTable{},
            copied: SerVec(CopiedEntry).init(),
        };
    }

    fn releaseRetained(*_) {
        const items = _.retained.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i] != null) { unsafe { SCSer__WTFString__release(items[i]); } } }
        _.retained.clear();
    }

    ~init() { _.releaseRetained(); }
}

struct Graph {
    identities: tbl.Identities = tbl.Identities{},
    absent_buffers: SerVec(u32) = SerVec(u32).init(),

    static fn init(): Graph {
        return Graph{
            identities: tbl.Identities{},
            absent_buffers: SerVec(u32).init(),
        };
    }
}

pub struct Scratch {
    allocation: fmt.Allocation = fmt.Allocation.init(),
    strings: Strings = Strings.init(),
    graph: Graph = Graph.init(),
    lists: Lists = Lists.init(),

    static fn init(): Scratch {
        return Scratch{
            allocation: fmt.Allocation.init(),
            strings: Strings.init(),
            graph: Graph.init(),
            lists: Lists.init(),
        };
    }

    fn finish(*_, object_count: usize, has_failed: bool) {
        const lengths = object_count
            | _.lists.names_known.entries.cap
            | _.strings.pool.strings.len
            | _.strings.long_places.len
            | _.strings.copied.len
            | _.lists.names_temp.entries.cap
            | _.lists.names_temp.indices.cap;
        if (lengths > MAX_KEPT_ITEMS) {
            _.free();
            return;
        }
        _.strings.pool.clear();
        _.strings.recent.clear();
        if ((_.strings.long_places.len | _.strings.copied.len) != 0) {
            _.strings.long.clear();
            _.strings.long_places.clear();
            _.strings.releaseRetained();
            _.strings.copies.clear();
            _.strings.copied.clear();
        }
        _.graph.identities.clear();
        _.graph.absent_buffers.clear();
        if (!_.lists.known.list.isEmpty()) { _.lists.known.clear(); }
        _.lists.names_known.clear();
        if (has_failed) {
            _.lists.frames.clear();
            _.lists.sparse.clear();
            _.lists.names_temp.clear();
        }
    }

    fn free(*_) {
        _.strings.releaseRetained();
        _.strings = Strings.init();
        _.graph = Graph.init();
        _.lists = Lists.init();
    }
}

// ── World & Output ──

/// The only way to run JavaScript.
struct World {
    cx: JsScope,
    heap_ref: JsHeap,
    /// How many times it may have run.
    epoch: u32 = 0,
    objects: MarkedObjects,
    graph: *Graph,

    fn heap(): JsHeap { return _.heap_ref; }

    fn script(*_): JsScope!Failure {
        if (_.epoch == 0xFFFF_FFFF) return Failure.Unspecified;
        _.epoch += 1;
        if (!_.graph.absent_buffers.isEmpty()) { _.createAbsentBuffers()?; }
        return _.cx;
    }

    /// Script could get at them, and put them in what is still to be written.
    fn createAbsentBuffers(*_)!Failure {
        const items = _.graph.absent_buffers.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const index = items[i];
            const obj = unsafe { SCSer__MarkedObjects__get(_.objects, @as(usize, index) + 1) };
            if (obj != null) {
                const dv = unsafe { SCSer__JSObject__toJsValue(obj) };
                switch (sc_val.Kind.of(dv)) {
                    .view => |view| {
                        let err_code: u8 = 0;
                        const buf = unsafe { SCSer__JSArrayBufferView__buffer(view, _.cx, &err_code) };
                        if (err_code != 0) {
                            _.graph.absent_buffers.clear();
                            return mapErrCode(err_code);
                        }
                        const buf_obj = unsafe { SCSer__JSArrayBuffer__upcastObject(buf) };
                        _.graph.identities.fill(_.objects, index, buf_obj);
                    },
                    else => {},
                }
            }
        }
        _.graph.absent_buffers.clear();
    }

    fn object(index: u32): JsObject { return unsafe { SCSer__MarkedObjects__get(_.objects, @as(usize, index)) }; }
}

struct CopyMatchCtx {
    attachments: msg.AttachmentsHandle,
    copy_text: fmt.Text,
}

fn matchCopiedAttachment(raw_ctx: OpaquePtr, place: u32): bool {
    const ctx: *const CopyMatchCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const atts = unsafe { ctx.attachments };
    const sh = unsafe { SCSer__Attachments__sharedStringAt(atts, @as(usize, place)) };
    if (sh == null) return false;
    const sh_impl = unsafe { SCSer__SharedString__impl(sh) };
    return isSameText(implText(sh_impl), unsafe { ctx.copy_text });
}

struct Output {
    writer: fmt.Writer,
    dialect: Dialect,
    strings: *Strings,
    recent: MarkedStrings,
    attachments: *msg.Attachments,

    /// False, with nothing written, if it is neither an immediate value nor a string.
    fn simpleValue(*_, world: *const World, value: JsLocal): bool!Failure {
        switch (sc_val.Kind.of(value)) {
            .immediate => |imm| {
                _.writer.tagged(fmt.Tagged.immediate(imm));
                return true;
            },
            .js_string => |s| {
                _.writeString(world, s)?;
                return true;
            },
            else => return false,
        }
    }

    fn writeString(*_, world: *const World, s: JsString)!Failure {
        const heap = world.heap();
        let err_code: u8 = 0;
        const chars = unsafe { SCSer__JSString__resolve(s, heap, &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        const text = implText(chars);
        const bytes = text.bytes;
        const is_short = bytes.len >= 1 && bytes.len < LONG_STRING;
        if ((!is_short && (_.dialect == .Wire || bytes.len == 0))
            || world.epoch != 0
            || _.strings.recent.isWornOut())
        {
            _.uncommonString(heap, chars)?;
            return;
        }
        const lookup = _.strings.recent.findOrInsert(addressOfImpl(chars));
        if (_.dialect == .Message) {
            if (lookup.found) {
                _.writer.taggedU32(fmt.Tag.SAME_TEXT, lookup.number);
                return;
            }
            const num: u32 = @intCast(unsafe { SCSer__MarkedStrings__len(_.recent) });
            _.strings.recent.setNumber(lookup.slot_index, num);
            unsafe { SCSer__MarkedStrings__push(_.recent, s); }
            if (!is_short) {
                _.attachedText(heap, chars)?;
                return;
            }
            const hdr_bytes = shortStringHeader(chars);
            const hdr: u16 = std.mem.readInt(u16, &hdr_bytes, .little);
            _.writer.withHeader(2, @as(u64, hdr), bytes);
            return;
        }
        // Dialect.Wire
        if (lookup.found) {
            _.strings.pool.referTo(AS_VALUE, &_.writer, lookup.number);
            return;
        }
        unsafe { SCSer__MarkedStrings__push(_.recent, s); }
        const idx = _.strings.pool.value(&_.writer, heap, chars);
        _.strings.recent.setNumber(lookup.slot_index, idx);
    }

    fn attachedText(*_, heap: JsHeap, s: WTFStringImpl)!Failure {
        const place = _.attachString(heap, s);
        _.writer.taggedU32(fmt.Tag.ATTACHED_TEXT, place);
        checkTermination(heap)?;
    }

    fn uncommonString(*_, heap: JsHeap, s: WTFStringImpl)!Failure {
        if (unsafe { SCSer__WTFStringImpl__byteLen(s) } == 0) {
            _.writer.writeU8(fmt.Tag.EMPTY_STRING);
        } else {
            _.writer.writeU8(fmt.Tag.STRING);
            _.untaggedString(heap, s);
        }
        checkTermination(heap)?;
    }

    fn untaggedString(*_, heap: JsHeap, s: WTFStringImpl) {
        if (unsafe { SCSer__WTFStringImpl__byteLen(s) } < LONG_STRING) {
            * = _.strings.pool.string(AS_NAME, &_.writer, heap, s, _.dialect);
        } else if (_.dialect == .Wire) {
            * = _.longPooledString(heap, s);
        } else {
            _.writer.writeU32(fmt.ATTACHED_STRING);
            const place = _.attachString(heap, s);
            _.writer.writeU32(place);
        }
    }

    /// The index of a new attachment.
    fn attachShared(*_, shared: SharedStringHandle): u32 {
        if (shared == null) {
            _.writer.has_failed = true;
            _.attachments.push(msg.Attachment{ kind: .nothing, handle: null });
        } else { _.attachments.push(msg.Attachment{ kind: .shared_string, handle: shared }); }
        return @as(u32, @intCast(_.attachments.len() - 1));
    }

    /// Its characters are only read the first time.
    fn attachString(*_, heap: JsHeap, s: WTFStringImpl): u32 {
        const shared_in_place = unsafe { SCSer__JsHeap__shareStringInPlace(heap, s) };
        if (shared_in_place != null) { return _.attachShared(shared_in_place); }
        if (number := _.strings.long.findOrPush(addressOfImpl(s))) {
            const place = _.strings.long_places.slice()[number as usize];
            const existing = unsafe { SCSer__Attachments__sharedStringAt(_.attachments.raw, @as(usize, place)) };
            const again = if (existing != null) unsafe { SCSer__SharedString__clone(existing) } else null;
            return _.attachShared(again);
        }
        _.strings.retained.push(unsafe { SCSer__WTFString__retainFromImpl(s) });
        const copy = _.copyForNextAttachment(s);
        const place = _.attachShared(copy);
        _.strings.long_places.push(place);
        return place;
    }

    fn copyForNextAttachment(*_, s: WTFStringImpl): *!? {
        if (_.writer.has_failed) return null;
        const copy = unsafe { SCSer__SharedString__tryCopy(s) };
        if (copy == null) return null;
        if (_.strings.copies.isFull()) {
            const count = _.strings.copied.len;
            _.strings.copies.emptyWithRoomForMoreThan(count) catch {
                unsafe { SCSer__SharedString__release(copy); }
                return null;
            };
            const items = _.strings.copied.slice();
            let i: usize = 0;
            while (i < count) : (i += 1) { _.strings.copies.insert(tbl.Hash.ofHash(items[i].hash), items[i].place); }
        }
        const hash = _.strings.pool.mix(unsafe { SCSer__SharedString__hash(copy) });
        const next: u32 = @intCast(_.attachments.len());
        const copy_impl = unsafe { SCSer__SharedString__impl(copy) };
        const ctx = CopyMatchCtx{
            attachments: _.attachments.raw,
            copy_text: implText(copy_impl),
        };
        if (place := _.strings.copies.findOrInsert(tbl.Hash.ofHash(hash), next, unsafe { &ctx }, matchCopiedAttachment)) {
            unsafe { SCSer__SharedString__release(copy); }
            const existing = unsafe { SCSer__Attachments__sharedStringAt(_.attachments.raw, @as(usize, place)) };
            if (existing != null) return unsafe { SCSer__SharedString__clone(existing) };
            return null;
        }
        _.strings.copied.push(CopiedEntry{ hash: hash, place: next });
        return copy;
    }

    /// Its characters are only read the first time.
    fn longPooledString(*_, heap: JsHeap, s: WTFStringImpl): u32 {
        if (number := _.strings.long.findOrPush(addressOfImpl(s) | 1)) {
            const index = _.strings.long_places.slice()[number as usize];
            _.strings.pool.referTo(AS_NAME, &_.writer, index);
            return index;
        }
        const index = _.strings.pool.string(AS_NAME, &_.writer, heap, s, _.dialect);
        _.strings.long_places.push(index);
        _.strings.retained.push(unsafe { SCSer__WTFString__retainFromImpl(s) });
        return index;
    }

    fn ownedString(*_, heap: JsHeap, s: BunStringHandle) {
        if (s == null) {
            _.shortLatin1("");
            return;
        }
        const wtf = unsafe { SCSer__BunString__intoWtf(s) };
        if (wtf != null) {
            defer { unsafe { SCSer__WTFString__release(wtf); } }
            _.untaggedString(heap, wtf);
        } else { _.shortLatin1(""); }
    }

    fn nullableString(*_, heap: JsHeap, s: BunStringHandle) {
        _.writer.writeBool(s == null);
        if (s != null) { _.ownedString(heap, s); }
    }

    fn shortLatin1(*_, characters: []const u8) {
        const packed_val = fmt.pack(fmt.RacyBytes.fromSlice(characters));
        * = _.strings.pool.shortLatin1(AS_NAME, &_.writer, packed_val, characters.len);
    }

    fn writeName(*_, heap: JsHeap, names: *nm.Names, index: u32) {
        const note = names.entries.slice()[index as usize].note;
        if (note == 0xFFFF_FFFF) {
            _.newName(heap, names, index);
        } else { _.strings.pool.referTo(AS_NAME, &_.writer, note); }
    }

    fn newName(*_, heap: JsHeap, names: *nm.Names, index: u32) {
        const entry = names.entries.slice()[index as usize];
        let pooled: u32 = 0;
        if (sl := entry.shortLatin1()) {
            pooled = _.strings.pool.shortLatin1(AS_NAME, &_.writer, sl.packed_val, sl.length);
        } else if (long_wtf := names.longAtom(&entry)) {
            pooled = _.longPooledString(heap, long_wtf);
        } else {
            const txt = fromNamesText(names.text(&entry));
            pooled = _.strings.pool.otherText(AS_NAME, &_.writer, txt, entry.hash, heap, null, false);
        }
        names.entries.sliceMut()[index as usize].note = pooled;
    }

    fn bigInt(*_, tag: u8, bi: JsBigInt) {
        const count = unsafe { SCSer__JSBigInt__digitCount(bi) };
        const neg: u8 = if (unsafe { SCSer__JSBigInt__isNegative(bi) }) 1 else 0;
        _.writer.writeU8(tag);
        _.writer.taggedU32(neg, @as(u32, @intCast(count)));
        let i: usize = 0;
        while (i < count) : (i += 1) { _.writer.writeU64(unsafe { SCSer__JSBigInt__digitAt(bi, i) }); }
    }

    fn attach(*_, tag: u8, move attachment: msg.Attachment) {
        _.writer.taggedU32(tag, @as(u32, @intCast(_.attachments.len())));
        _.attachments.push(move attachment);
    }

    fn emptyObject(*_) { _.writer.taggedU32(fmt.Tag.OBJECT, fmt.TERMINATOR); }
}

// ── Request, Rooted scope, and top-level serialize entry ──

pub struct Request {
    purpose: Purpose = Purpose{},
    dialect: Dialect = .Message,
    has_version: bool = false,
    transferred: (*const msg.Transferred)? = null,
    attachments: *msg.Attachments,
}

/// RAII scope holding JSC `MarkedList` roots for the duration of one `serialize` call.
struct Rooted {
    objects: MarkedObjects = null,
    held: MarkedValues = null,
    entries: MarkedIterators = null,
    recent: MarkedStrings = null,
    structures: MarkedStructures = null,

    static fn create(): Rooted {
        return Rooted{
            objects: unsafe { SCSer__MarkedObjects__create() },
            held: unsafe { SCSer__MarkedValues__create() },
            entries: unsafe { SCSer__MarkedIterators__create() },
            recent: unsafe { SCSer__MarkedStrings__create() },
            structures: unsafe { SCSer__MarkedStructures__create() },
        };
    }

    ~init() {
        if (_.structures != null) {
            unsafe { SCSer__MarkedStructures__destroy(_.structures); }
            _.structures = null;
        }
        if (_.recent != null) {
            unsafe { SCSer__MarkedStrings__destroy(_.recent); }
            _.recent = null;
        }
        if (_.entries != null) {
            unsafe { SCSer__MarkedIterators__destroy(_.entries); }
            _.entries = null;
        }
        if (_.held != null) {
            unsafe { SCSer__MarkedValues__destroy(_.held); }
            _.held = null;
        }
        if (_.objects != null) {
            unsafe { SCSer__MarkedObjects__destroy(_.objects); }
            _.objects = null;
        }
    }
}

/// Top-level structured clone serialization entry point.
/// `finish_fn` receives the completed `Writer` before its allocation is returned to `scratch`.
pub fn serialize(
    cx: JsScope,
    value: JsLocal,
    scratch: *Scratch,
    request: Request,
    finish_ctx: OpaquePtr,
    finish_fn: FinishWriterFn,
)!Failure {
    let writer = fmt.Writer.init(&scratch.allocation);
    if (request.has_version) { writer.writeU32(fmt.VERSION); }
    const rooted = Rooted.create();
    const heap = unsafe { SCSer__JsScope__heap(cx) };
    let ser = Serializer{
        out: Output{
            writer: move writer,
            dialect: request.dialect,
            strings: &scratch.strings,
            recent: rooted.recent,
            attachments: request.attachments,
        },
        world: World{
            cx: cx,
            heap_ref: heap,
            epoch: 0,
            objects: rooted.objects,
            graph: &scratch.graph,
        },
        purpose: request.purpose,
        depth: 0,
        suspend_at_depth: MAX_NESTED_CALLS,
        shape_count: 0,
        transferred: request.transferred,
        held: rooted.held,
        entries_list: rooted.entries,
        structures: rooted.structures,
        lists: &scratch.lists,
    };
    let failed = false;
    let run_err: Failure? = null;
    ser.run(value) catch |e| {
        failed = true;
        run_err = e;
    };
    if (!failed) { finish_fn(finish_ctx, &ser.out.writer); }
    const obj_count = unsafe { SCSer__MarkedObjects__len(rooted.objects) };
    const w = move ser.out.writer;
    w.finish(&scratch.allocation);
    scratch.finish(obj_count, failed);
    if (e := run_err) { return e; }
}

// ── Fast-path & element-packing helpers ──

/// Of a string that is shorter than `LONG_STRING`.
pub fn shortStringHeader(s: WTFStringImpl): [2]u8 {
    const is_8 = unsafe { SCSer__WTFStringImpl__is8Bit(s) };
    const tag_byte: u8 = fmt.Tag.LATIN1 + (if (!is_8) @as(u8, 1) else 0);
    const len_byte: u8 = @intCast(unsafe { SCSer__WTFStringImpl__byteLen(s) });
    return [tag_byte, len_byte];
}

/// The length, if it is an immediate value or a short string, and there is room.
pub fn writeSimpleValue(heap: JsHeap, value: sc_val.Kind, to: []u8): usize? {
    switch (value) {
        .immediate => |imm| {
            if (to.len < 9) return null;
            const tagged = fmt.Tagged.immediate(imm);
            let tmp: [9]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
            tagged.writeTo(&tmp);
            let i: usize = 0;
            while (i < 9) : (i += 1) { to[i] = tmp[i]; }
            return tagged.length;
        },
        .js_string => |s| {
            const chars = unsafe { SCSer__JSString__resolved(s, heap) };
            if (chars == null) return null;
            const text = implText(chars);
            const bytes = text.bytes;
            if (to.len < 2) return null;
            const rest = to[2..to.len];
            if (rest.len >= 16 && bytes.len <= 16) {
                const packed_val = fmt.pack(fmt.RacyBytes.fromSlice(bytes));
                std.mem.writeInt(u128, rest[0..16], packed_val, .little);
            } else {
                if (bytes.len > rest.len) return null;
                if (bytes.len > 0) { @memcpy(rest[0..bytes.len], bytes); }
            }
            const hdr = shortStringHeader(chars);
            to[0] = hdr[0];
            to[1] = hdr[1];
            return 2 + bytes.len;
        },
        else => return null,
    }
}

struct FlatObjectWriteCtx {
    to: []u8,
    values: []const u8,
    count: usize,
    ok: bool,
}

fn writeFlatObjectCb(raw_ctx: OpaquePtr, props_ptr: [*]const nm.OwnProperty!, props_len: usize) {
    const ctx: *FlatObjectWriteCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const count = unsafe { ctx.count };
    if (props_len != count) return;
    let to = unsafe { ctx.to };
    if (to.len < 2) return;
    to[0] = fmt.Tag.FLAT_OBJECT;
    to[1] = @as(u8, @intCast(count));
    let pos: usize = 2;
    let slot: usize = 0;
    while (slot < count) : (slot += 1) {
        const prop = unsafe { props_ptr[slot] };
        if (prop.slot < 0 || @as(usize, @intCast(prop.slot)) != slot) return;
        const name_text = implText(prop.name);
        const needed = 4 + name_text.bytes.len;
        if (pos + needed > to.len) return;
        std.mem.writeInt(u32, to[pos .. pos + 4][0..4], fmt.textHeader(name_text), .little);
        if (name_text.bytes.len > 0) { @memcpy(to[pos + 4 .. pos + needed], name_text.bytes); }
        pos += needed;
    }
    const vals = unsafe { ctx.values };
    if (pos + vals.len > to.len) return;
    if (vals.len > 0) { @memcpy(to[pos .. pos + vals.len], vals); }
    unsafe { ctx.ok = true; }
}

/// All of a message. False unless each slot has an enumerable property with a simple value, in order.
pub fn writeFlatObject(heap: JsHeap, object: JsFinalObject, to: []u8): bool {
    if (to.len < 5 || to.len >= LONG_STRING) return false;
    if (!unsafe { SCSer__JSFinalObject__inlineSlotsAreAll(object) }) return false;
    if (unsafe { SCSer__JSFinalObject__listing(object) } != @intFromEnum(ListingKind.OfStructure)) return false;
    if (unsafe { SCSer__JSFinalObject__hasElements(object) }) return false;
    const count: usize = @intCast(unsafe { SCSer__JSFinalObject__inlineSlotCount(object) });
    if (count == 0) {
        to[0] = fmt.Tag.OBJECT;
        std.mem.writeInt(u32, to[1..5], fmt.TERMINATOR, .little);
        return true;
    }
    let values_buf: [LONG_STRING]u8 = undefined;
    let length: usize = 0;
    let slot: usize = 0;
    while (slot < count) : (slot += 1) {
        const dv = unsafe { SCSer__JSFinalObject__inlineSlotGet(object, @as(i32, @intCast(slot))) };
        if (written := writeSimpleValue(heap, sc_val.Kind.of(dv), values_buf[length..to.len])) {
            if (2 + 5 * count + length + written <= to.len) {
                length += written;
            } else { return false; }
        } else { return false; }
    }
    let ctx = FlatObjectWriteCtx{
        to: to,
        values: values_buf[0..length],
        count: count,
        ok: false,
    };
    let err_code: u8 = 0;
    const ran = unsafe { nm.JSC__JSFinalObject__withEnumerableSlots(object, heap, &ctx, writeFlatObjectCb, &err_code) };
    return ran && err_code == 0 && ctx.ok;
}

/// For `ElementsKind.Values`.
fn encodesCell(value: u64): bool { return unsafe { SCSer__JSValue__isCell(value) }; }

fn elementsSlice(view: ElementsView): []const u64 {
    if (view.len == 0) return [];
    if (p := view.ptr) return unsafe { p[0..view.len] };
    return [];
}

fn elementsPart(view: ElementsView, start: u32, max_count: u32): ElementsView {
    const st: usize = @intCast(start);
    if (st >= view.len) { return ElementsView{ kind: view.kind, ptr: null, len: 0 }; }
    const avail = view.len - st;
    const cnt: usize = @intCast(max_count);
    const take = if (avail < cnt) avail else cnt;
    if (p := view.ptr) {
        return ElementsView{
            kind: view.kind,
            ptr: unsafe { p + st },
            len: take,
        };
    }
    return ElementsView{ kind: view.kind, ptr: null, len: 0 };
}

/// With their indices, up to the first cell. Returns the index of what is next.
fn immediatesAsElements(writer: *fmt.Writer, view: ElementsView, start: u32): u32 {
    const all = elementsSlice(view);
    const max_elem_len: usize = 13;
    let offset: usize = 0;
    while (offset < all.len) {
        const rem = all.len - offset;
        const chunk_len = if (rem < 256) rem else 256;
        const first_index: u32 = start + @as(u32, @intCast(offset));
        const room_opt = writer.room(chunk_len * max_elem_len);
        if (room_opt == null) { return first_index; }
        let room = room_opt.?;
        let length: usize = 0;
        let i: usize = 0;
        while (i < chunk_len) : (i += 1) {
            const element = all[offset + i];
            const index: u32 = first_index + @as(u32, @intCast(i));
            let is_hole = false;
            let tagged = fmt.Tagged.init(0, 0, 0);
            if (view.kind == @intFromEnum(ElementsKind.Int32)) {
                is_hole = (element == 0);
                tagged = fmt.Tagged.int32(@as(i32, @bitCast(@as(u32, @truncate(element)))));
            } else if (view.kind == @intFromEnum(ElementsKind.Double)) {
                const d = @as(f64, @bitCast(element));
                is_hole = std.math.isNan(d);
                tagged = fmt.Tagged.init(fmt.Tag.DOUBLE, element, 8);
            } else {
                if (encodesCell(element)) {
                    writer.advance(length);
                    return index;
                }
                is_hole = (element == 0);
                tagged = fmt.Tagged.immediate(@as(i64, @bitCast(element)));
            }
            std.mem.writeInt(u32, room[length .. length + 4][0..4], index, .little);
            let val_buf: [9]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
            tagged.writeTo(&val_buf);
            let j: usize = 0;
            while (j < 9) : (j += 1) { room[length + 4 + j] = val_buf[j]; }
            if (!is_hole) { length += 4 + tagged.length; }
        }
        writer.advance(length);
        offset += chunk_len;
    }
    return start + @as(u32, @intCast(all.len));
}

/// Heuristic: true when an elements backing store is predominantly holes.
fn isMostlyHoles(view: ElementsView): bool {
    const all = elementsSlice(view);
    if (all.len < 1024) return false;
    const step = all.len / 16;
    const is_double = (view.kind == @intFromEnum(ElementsKind.Double));
    let holes: usize = 0;
    let i: usize = 0;
    while (i < all.len) : (i += step) {
        const it = all[i];
        const hole = if (is_double) std.math.isNan(@as(f64, @bitCast(it))) else (it == 0);
        if (hole) holes += 1;
    }
    return holes > 8;
}

/// Of `ElementsKind.Int32`, as many as fit. False if there is a hole.
fn packInt32(elements: []const u64, to: []u8): bool {
    let common_bits: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    const max_items = to.len / 4;
    const n = if (elements.len < max_items) elements.len else max_items;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const el = elements[i];
        std.mem.writeInt(u32, to[i * 4 .. i * 4 + 4][0..4], @as(u32, @truncate(el)), .little);
        common_bits &= el;
    }
    return common_bits != 0;
}

/// All of a message. False unless there is nothing but some numbers.
pub fn writeShortArray(heap: JsHeap, array: JsArray, to: []u8): bool {
    if (to.len < 5) return false;
    if (unsafe { SCSer__JSArray__mayHaveEnumerableNames(array) }) return false;
    std.mem.writeInt(u32, to[1..5], unsafe { SCSer__JSArray__length(array) }, .little);
    let view = ElementsView{};
    if (!unsafe { SCSer__JSArray__elementsView(array, heap, &view) }) return false;
    const all = elementsSlice(view);
    const body = to[5..to.len];
    if (view.kind == @intFromEnum(ElementsKind.Int32) && all.len <= body.len / 4) {
        to[0] = fmt.Tag.INT32_ARRAY;
        return packInt32(all, body);
    }
    if (view.kind == @intFromEnum(ElementsKind.Double) && all.len <= body.len / 8) {
        to[0] = fmt.Tag.DOUBLE_ARRAY;
        const byte_len = all.len * 8;
        if (byte_len > 0) {
            const raw: [*]const u8! = unsafe { @ptrCast(all.ptr) };
            @memcpy(body[0..byte_len], unsafe { raw[0..byte_len] });
        }
        return true;
    }
    return false;
}

/// False, with nothing written, if elements cannot be packed directly.
fn packElements(writer: *fmt.Writer, view: ElementsView): bool {
    const all = elementsSlice(view);
    if (view.kind == @intFromEnum(ElementsKind.Int32)) {
        const start = writer.len();
        writer.taggedU32(fmt.Tag.INT32_ARRAY, @as(u32, @intCast(all.len)));
        writer.expect(all.len * 4);
        let offset: usize = 0;
        while (offset < all.len) {
            const rem = all.len - offset;
            const chunk_len = if (rem < 1024) rem else 1024;
            const room_opt = writer.room(chunk_len * 4);
            if (room_opt == null) break;
            let room = room_opt.?;
            if (!packInt32(all[offset .. offset + chunk_len], room)) {
                writer.truncate(start);
                const as_vals = ElementsView{
                    kind: @intFromEnum(ElementsKind.Values),
                    ptr: view.ptr,
                    len: view.len,
                };
                return packElements(writer, as_vals);
            }
            writer.advance(chunk_len * 4);
            offset += chunk_len;
        }
        return true;
    }
    if (view.kind == @intFromEnum(ElementsKind.Double)) {
        writer.taggedU32(fmt.Tag.DOUBLE_ARRAY, @as(u32, @intCast(all.len)));
        if (all.len > 0) {
            const raw: [*]const u8! = unsafe { @ptrCast(all.ptr) };
            writer.writeSlice(unsafe { raw[0 .. all.len * 8] });
        }
        return true;
    }
    // ElementsKind.Values: reject if any slot encodes a JSCell
    if (all.len > 0 && encodesCell(all[0])) return false;
    let i: usize = 0;
    while (i < all.len) {
        const end = if (i + 16 < all.len) i + 16 else all.len;
        let found = false;
        let j = i;
        while (j < end) : (j += 1) { if (encodesCell(all[j])) found = true; }
        if (found) return false;
        i = end;
    }
    writer.taggedU32(fmt.Tag.IMMEDIATE_ARRAY, @as(u32, @intCast(all.len)));
    if (all.len > 0) {
        const raw: [*]const u8! = unsafe { @ptrCast(all.ptr) };
        writer.writeSlice(unsafe { raw[0 .. all.len * 8] });
    }
    return true;
}

struct BufferAppendCtx {
    source: BufferSourceHandle,
    length: usize,
}

fn appendBufferSourceCb(raw_ctx: OpaquePtr, bytes: *fmt.ByteVec) {
    const ctx: *const BufferAppendCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const src = unsafe { ctx.source };
    const length = unsafe { ctx.length };
    const old_len = bytes.len();
    bytes.resize(old_len + length, 0);
    const dst = bytes.sliceMut();
    if (length > 0) {
        const copied = unsafe { SCSer__BufferSource__copyBytesTo(src, &dst[old_len], length) };
        if (copied < length) { bytes.truncate(old_len + copied); }
    }
}

struct SimpleEntriesStep {
    has_item: bool = false,
    has_key: bool = false,
    key: JsLocal = 0,
    has_val: bool = false,
    value: JsLocal = 0,
}

// ── Main Serializer state machine ──

struct Serializer {
    out: Output,
    world: World,
    purpose: Purpose,
    /// How many containers are open.
    depth: u32 = 0,
    suspend_at_depth: u32 = MAX_NESTED_CALLS,
    shape_count: u32 = 0,
    transferred: (*const msg.Transferred)? = null,
    held: MarkedValues,
    entries_list: MarkedIterators,
    /// What keeps the ids in `lists.known` from being reused.
    structures: MarkedStructures,
    lists: *Lists,

    fn run(*_, root_value: JsLocal)!Failure {
        _.writeValue(sc_val.Kind.of(root_value)) catch |stop| { _.resumeLoop(stop)?; };
        if (_.out.writer.has_failed) { return Failure.Unspecified; }
    }

    fn resumeLoop(*_, initial_stop: Failure)!Failure {
        let stop_opt: Failure? = initial_stop;
        let in_order: usize = 0;
        while (true) {
            if (e := stop_opt) { if (e != Failure.Suspended) return e; }
            // The innermost call was the first to return.
            _.lists.frames.reverseRange(in_order);
            const frame_opt = _.lists.frames.pop();
            if (frame_opt == null) return;
            const frame = frame_opt.?;
            in_order = _.lists.frames.len;
            _.suspend_at_depth = _.depth + MAX_NESTED_CALLS;
            stop_opt = null;
            _.members(frame.object, frame.members) catch |e| { stop_opt = e; };
        }
    }

    fn members(*_, object: u32, m: Members)!Failure {
        switch (m) {
            .properties => |props| _.properties(object, props)?,
            .elements => |range| _.elements(object, range)?,
            .dense_elements => |range| _.denseElements(object, range)?,
            .entries => |ef| _.entries(object, ef.end_tag, ef.holds_value)?,
        }
    }

    /// Of the object that was recorded last.
    fn descend(*_, m: Members)!Failure {
        const object: u32 = @intCast(unsafe { SCSer__MarkedObjects__len(_.world.objects) } - 1);
        _.depth += 1;
        if (_.depth == _.suspend_at_depth) { return _.interrupt(Failure.Suspended, object, m); }
        return _.members(object, m);
    }

    fn interrupt(*_, stop: Failure, object: u32, m: Members)!Failure {
        _.lists.frames.push(Frame{ object: object, members: m });
        return stop;
    }

    fn close(*_) {
        _.out.writer.writeU32(fmt.TERMINATOR);
        _.depth -= 1;
    }

    fn writeValue(*_, value: sc_val.Kind)!Failure {
        switch (value) {
            .immediate => |imm| { _.out.writer.tagged(fmt.Tagged.immediate(imm)); },
            .js_string => |s| { _.out.writeString(&_.world, s)?; },
            .final_object => |obj| { _.finalObject(obj)?; },
            .array => |arr| { _.array(arr)?; },
            else => { _.uncommonValue(value)?; },
        }
    }

    fn uncommonValue(*_, value: sc_val.Kind)!Failure {
        checkTermination(_.world.heap())?;
        switch (value) {
            .compiled_object => |obj| {
                _.compiledObject(obj)?;
                return;
            },
            .other_object => |obj| {
                _.otherObject(obj)?;
                return;
            },
            .map => |m| {
                const map_obj = unsafe { SCSer__JSMap__upcastObject(m) };
                if (_.open(map_obj, fmt.Tag.MAP)?) {
                    const it = unsafe { SCSer__JSMap__entries(m, _.world.heap()) };
                    _.descendIntoEntries(it, fmt.Tag.NON_MAP_PROPERTIES)?;
                    return;
                }
            },
            .set => |s| {
                const set_obj = unsafe { SCSer__JSSet__upcastObject(s) };
                if (_.open(set_obj, fmt.Tag.SET)?) {
                    const it = unsafe { SCSer__JSSet__keys(s, _.world.heap()) };
                    _.descendIntoEntries(it, fmt.Tag.NON_SET_PROPERTIES)?;
                    return;
                }
            },
            .buffer => |buf| { _.buffer(buf)?; },
            .view => |v| { _.view(v)?; },
            .big_int => |bi| { _.out.bigInt(fmt.Tag.BIG_INT, bi); },
            .reg_exp => |re| {
                const re_obj = unsafe { SCSer__JSRegExp__upcastObject(re) };
                _.checkCloneable(re_obj)?;
                if (_.record(re_obj)) {
                    _.out.writer.writeU8(fmt.Tag.REG_EXP);
                    const pat = unsafe { SCSer__JSRegExp__pattern(re) };
                    _.out.ownedString(_.world.heap(), pat);
                    let flags_buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
                    const flags_len = unsafe { SCSer__JSRegExp__flags(re, &flags_buf[0], 16) };
                    _.out.shortLatin1(flags_buf[0..flags_len]);
                }
            },
            .symbol => { return Failure.DataClone; },
            .empty, .accessor, .custom_accessor, .other_cell => { _.out.writer.writeU8(fmt.Tag.NULL); },
            .immediate, .js_string, .final_object, .array => { unreachable; },
        }
    }

    fn checkCloneable(object: JsObject)!Failure {
        if (unsafe { SCSer__JSObject__isMarkedAsUncloneable(object, _.world.heap()) }) { return Failure.DataClone; }
    }

    fn reference(*_, index: u32) {
        const total = unsafe { SCSer__MarkedObjects__len(_.world.objects) };
        _.out.writer.objectReference(index, total);
    }

    /// False if `object` has been written before: it has been referred to.
    fn record(*_, object: JsObject): bool {
        if (index := _.world.graph.identities.findOrPush(_.world.objects, object)) {
            _.reference(index);
            return false;
        }
        return true;
    }

    /// As `record`, for containers with members.
    fn enter(*_, object: JsObject): bool!Failure {
        if (_.depth > fmt.MAX_DEPTH) { return Failure.StackOverflow; }
        checkTermination(_.world.heap())?;
        return _.record(object);
    }

    fn open(*_, object: JsObject, tag: u8): bool!Failure {
        _.checkCloneable(object)?;
        const is_new = _.enter(object)?;
        if (is_new) { _.out.writer.writeU8(tag); }
        return is_new;
    }

    // ── objects ──

    fn lengths(): Lengths {
        return Lengths{
            names: _.lists.names_temp.mark(),
            held: @as(u32, @intCast(unsafe { SCSer__MarkedValues__len(_.held) })),
        };
    }

    fn propertiesSince(before: Lengths, names: nm.RangeU32, source: Source): Members {
        return Members{
            properties: Properties{
                indices: nm.RangeU32{
                    start: before.names.indices,
                    end: @as(u32, @intCast(_.lists.names_temp.indices.len)),
                },
                names: names,
                source: source,
                is_shaped: false,
                epoch: _.world.epoch,
                lengths_before: before,
            },
        };
    }

    fn finalObject(*_, object: JsFinalObject)!Failure {
        const id = unsafe { SCSer__JSFinalObject__structureId(object) };
        let index: u32 = 0;
        if (recent_idx := _.lists.known.findAmongRecent(id)) {
            index = recent_idx;
        } else {
            const looked = _.lookUpStructure(object, id)?;
            if (found_idx := looked) {
                index = found_idx;
            } else {
                _.objectOfUnknownStructure(object)?;
                return;
            }
        }
        const obj_base = unsafe { SCSer__JSFinalObject__upcastObject(object) };
        if (!_.enter(obj_base)?) return;
        const known = _.lists.known.list.slice()[index as usize];
        const names = known.names;
        const shape = known.shape;
        if (unsafe { SCSer__JSFinalObject__hasElements(object) }) {
            _.objectWithElements(object, names, Source{ slots_of_structure: index })?;
            return;
        }
        if (names.start == names.end) {
            _.out.emptyObject();
            return;
        }
        const name_count: usize = @intCast(names.end - names.start);
        if (_.out.dialect == .Message && name_count <= fmt.MAX_NAMES_OF_SHAPE) {
            if (shape_id := shape) {
                _.out.writer.taggedU32(fmt.Tag.OLD_SHAPE, shape_id);
            } else { _.newShape(index); }
            _.slots(true, OF_KNOWN, object, index, names, Lengths.UNCHANGED)?;
            return;
        }
        _.out.writer.writeU8(fmt.Tag.OBJECT);
        _.slots(false, OF_KNOWN, object, index, names, Lengths.UNCHANGED)?;
    }

    fn newShape(*_, known_idx: u32) {
        const ks = _.lists.known.list.sliceMut();
        ks[known_idx as usize].shape = _.shape_count;
        const names_range = ks[known_idx as usize].names;
        _.shape_count += 1;
        const hdr: [2]u8 = [fmt.Tag.NEW_SHAPE, @as(u8, @intCast(names_range.end - names_range.start))];
        _.out.writer.writeSlice(hdr[0..2]);
        const name_entries = _.lists.names_known.entries.slice();
        let i = names_range.start;
        while (i < names_range.end) : (i += 1) {
            const txt = fromNamesText(_.lists.names_known.text(&name_entries[i as usize]));
            _.out.writer.writeText(txt);
        }
    }

    /// `null` if what it says is not true of all its objects, or if they cannot be cloned.
    fn lookUpStructure(*_, object: JsFinalObject, id: u32): u32?!Failure {
        let index = _.lists.known.find(id);
        if (index == null) { index = _.learnStructure(object, id)?; }
        if (idx := index) { _.lists.known.setRecent(id, idx); }
        return index;
    }

    fn learnStructure(*_, object: JsFinalObject, id: u32): u32?!Failure {
        if (unsafe { SCSer__JSFinalObject__listing(object) } != @intFromEnum(ListingKind.OfStructure)) { return null; }
        if (_.lists.knownCount() > MAX_KNOWN_ENTRIES) { return null; }
        const obj_base = unsafe { SCSer__JSFinalObject__upcastObject(object) };
        if (unsafe { SCSer__JSObject__isMarkedAsUncloneable(obj_base, _.world.heap()) }) { return null; }
        const before = _.lists.names_known.mark();
        const names = _.lists.names_known.addSlotsOf(_.world.heap(), object) catch |e| { return mapNamesErr(e); };
        const name_entries = _.lists.names_known.entries.slice();
        let i = names.start;
        while (i < names.end) : (i += 1) {
            if (name_entries[i as usize].isLong()) {
                _.lists.names_known.rewind(before);
                return null;
            }
        }
        unsafe { SCSer__MarkedStructures__push(_.structures, SCSer__JSFinalObject__structure(object)); }
        return _.lists.known.push(Known{
            id: id,
            names: names,
            shape: null,
        });
    }

    /// As `properties`, up to the first slot that is not a plain value.
    fn slots(
        *_,
        comptime IS_SHAPED: bool,
        comptime LIST: usize,
        object: JsFinalObject,
        known: u32,
        initial_names: nm.RangeU32,
        before: Lengths,
    )!Failure {
        const number: u32 = @intCast(unsafe { SCSer__MarkedObjects__len(_.world.objects) } - 1);
        const epoch = _.world.epoch;
        let names = initial_names;
        _.depth += 1;
        let stop_opt: Failure? = if (_.depth == _.suspend_at_depth) Failure.Suspended else null;
        after_cell: while (stop_opt == null && epoch == _.world.epoch) {
            const list_ptr = _.lists.namesAt(LIST);
            const heap = _.world.heap();
            while (names.start < names.end) {
                const entry = list_ptr.entries.slice()[names.start as usize];
                if (LIST == TEMPORARY) { pollAtName(heap, &entry, names.start)?; }
                const dv = unsafe { SCSer__JSFinalObject__inlineSlotGet(object, entry.slot) };
                const kind = sc_val.Kind.of(dv);
                switch (kind) {
                    .empty, .accessor, .custom_accessor => break :after_cell,
                    else => {},
                }
                if (!IS_SHAPED) { _.out.writeName(heap, list_ptr, names.start); }
                names.start += 1;
                switch (kind) {
                    .immediate => |imm| { _.out.writer.tagged(fmt.Tagged.immediate(imm)); },
                    .js_string => |s| { _.out.writeString(&_.world, s)?; },
                    else => {
                        _.writeValue(kind) catch |e| { stop_opt = e; };
                        continue :after_cell;
                    },
                }
            }
            if (LIST == TEMPORARY) { list_ptr.rewind(before.names); }
            _.closeObject(IS_SHAPED);
            return;
        }
        const src: Source = if (LIST == OF_KNOWN)
            Source{ slots_of_structure: known }
        else
            Source.slots_of_object;
        const left = Properties{
            indices: nm.RangeU32{ start: 0, end: 0 },
            names: names,
            source: src,
            is_shaped: IS_SHAPED,
            epoch: epoch,
            lengths_before: before,
        };
        if (stop := stop_opt) { return _.interrupt(stop, number, Members{ properties: left }); }
        return _.properties(number, left);
    }

    fn closeObject(*_, is_shaped: bool) {
        if (is_shaped) {
            _.depth -= 1;
            return;
        }
        _.close();
    }

    fn objectWithElements(
        *_,
        object: JsFinalObject,
        names: nm.RangeU32,
        source: Source,
    )!Failure {
        const before = _.lengths();
        _.out.writer.writeU8(fmt.Tag.OBJECT);
        _.lists.names_temp.addIndicesOf(object) catch |e| { return mapNamesErr(e); };
        return _.descend(_.propertiesSince(before, names, source));
    }

    fn objectOfUnknownStructure(*_, object: JsFinalObject)!Failure {
        const obj_base = unsafe { SCSer__JSFinalObject__upcastObject(object) };
        if (!_.open(obj_base, fmt.Tag.OBJECT)?) return;
        if (unsafe { SCSer__JSFinalObject__listing(object) } == @intFromEnum(ListingKind.None)) {
            return _.descendByLookup(obj_base);
        }
        const before = _.lengths();
        const names = _.lists.names_temp.addSlotsOf(_.world.heap(), object) catch |e| { return mapNamesErr(e); };
        if (!unsafe { SCSer__JSFinalObject__hasElements(object) }) {
            return _.slots(false, TEMPORARY, object, 0, names, before);
        }
        _.lists.names_temp.addIndicesOf(object) catch |e| { return mapNamesErr(e); };
        return _.descend(_.propertiesSince(before, names, Source.slots_of_object));
    }

    fn compiledObject(*_, object: JsCompiledObject)!Failure {
        const obj_base = unsafe { SCSer__JSCompiledObject__upcastObject(object) };
        if (!_.open(obj_base, fmt.Tag.OBJECT)?) return;
        const before = _.lengths();
        const names_opt = _.lists.names_temp.addFieldsOf(_.world.heap(), object, _.held) catch |e| {
            return mapNamesErr(e);
        };
        if (names := names_opt) { return _.descend(_.propertiesSince(before, names, Source.held)); }
        return _.descendByLookup(obj_base);
    }

    fn descendByLookup(*_, object: JsObject)!Failure {
        const m = _.lookedUp(object, _.lengths())?;
        return _.descend(m);
    }

    fn lookedUp(*_, object: JsObject, before: Lengths): Members!Failure {
        const cx = _.world.script()?;
        const names = _.lists.names_temp.addNamesOf(cx, object) catch |e| { return mapNamesErr(e); };
        return _.propertiesSince(before, names, Source.found);
    }

    /// JavaScript may have changed `object` since its properties were listed.
    fn revalidate(object: JsObject, props: *Properties) {
        props.epoch = _.world.epoch;
        switch (props.source) {
            .found => { return; },
            .slots_of_structure => |known_idx| {
                const dv = unsafe { SCSer__JSObject__toJsValue(object) };
                switch (sc_val.Kind.of(dv)) {
                    .final_object => |fo| {
                        if (_.lists.known.list.slice()[known_idx as usize].id == unsafe { SCSer__JSFinalObject__structureId(fo) }) {
                            return;
                        }
                    },
                    else => {},
                }
            },
            else => {},
        }
        const list_id: u8 = @intCast(props.source.list());
        props.source = Source{ lookup: list_id };
    }

    fn properties(*_, number: u32, initial_left: Properties)!Failure {
        let left = initial_left;
        const object = _.world.object(number);
        if (left.indices.start < left.indices.end) {
            _.indexedProperties(object, &left) catch |stop| {
                return _.interrupt(stop, number, Members{ properties: left });
            };
        }
        const obj_dv = unsafe { SCSer__JSObject__toJsValue(object) };
        let final_obj: JsFinalObject = null;
        switch (sc_val.Kind.of(obj_dv)) {
            .final_object => |fo| { final_obj = fo; },
            else => {},
        }
        const list_idx = left.source.list();
        while (left.names.start < left.names.end) {
            const index = left.names.start;
            left.names.start += 1;
            if (left.epoch != _.world.epoch) { _.revalidate(object, &left); }
            const list_ptr = _.lists.namesAt(list_idx);
            const entry = list_ptr.entries.slice()[index as usize];
            pollAtName(_.world.heap(), &entry, index)?;
            let value = sc_val.Kind.empty;
            switch (left.source) {
                .slots_of_structure, .slots_of_object => {
                    if (final_obj != null) {
                        value = sc_val.Kind.of(unsafe { SCSer__JSFinalObject__slot(final_obj, entry.slot) });
                    }
                },
                .held => {
                    let found_held = false;
                    const held_dv = unsafe {
                        SCSer__MarkedValues__get(_.held, @as(usize, @intCast(entry.slot)), &found_held)
                    };
                    if (found_held) {
                        const hk = sc_val.Kind.of(held_dv);
                        switch (hk) {
                            .accessor => {},
                            else => { value = hk; },
                        }
                    }
                },
                else => {},
            }
            switch (value) {
                .accessor => |acc| {
                    const cx = _.world.script()?;
                    let err_code: u8 = 0;
                    const res = unsafe { SCSer__GetterSetter__callGetter(acc, cx, object, &err_code) };
                    if (err_code != 0) return mapErrCode(err_code);
                    value = sc_val.Kind.of(res);
                },
                .empty, .custom_accessor => {
                    const cx = _.world.script()?;
                    let got: nm.JSValue? = null;
                    switch (left.source) {
                        .found => {
                            got = list_ptr.getFoundProperty(cx, object, left.lengths_before.names, &entry) catch |e| {
                                return mapNamesErr(e);
                            };
                        },
                        else => {
                            got = list_ptr.getOwnProperty(cx, object, &entry) catch |e| { return mapNamesErr(e); };
                        },
                    }
                    if (v := got) {
                        value = sc_val.Kind.of(v);
                    } else {
                        if (left.is_shaped) { _.out.writer.writeU8(fmt.Tag.ABSENT); }
                        continue;
                    }
                },
                else => {},
            }
            if (!left.is_shaped) { _.out.writeName(_.world.heap(), list_ptr, index); }
            _.writeValue(value) catch |stop| { return _.interrupt(stop, number, Members{ properties: left }); };
        }
        const before = left.lengths_before;
        // Releasing the name of a deleted property can run an addon finalizer.
        if (_.lists.names_temp.hasAtomsSince(before.names)) { * = _.world.script()?; }
        _.lists.names_temp.rewind(before.names);
        unsafe { SCSer__MarkedValues__truncate(_.held, @as(usize, before.held)); }
        _.closeObject(left.is_shaped);
    }

    fn indexedProperties(*_, object: JsObject, left: *Properties)!Failure {
        const obj_dv = unsafe { SCSer__JSObject__toJsValue(object) };
        let indexed: OrdinaryElements = null;
        switch (sc_val.Kind.of(obj_dv)) {
            .final_object => |fo| { indexed = unsafe { SCSer__JSFinalObject__upcastOrdinary(fo) }; },
            .array => |arr| { indexed = unsafe { SCSer__JSArray__upcastOrdinary(arr) }; },
            else => unreachable,
        }
        while (left.indices.start < left.indices.end) {
            const position = left.indices.start;
            left.indices.start += 1;
            poll(_.world.heap(), position)?;
            const index = _.lists.names_temp.indices.slice()[position as usize];
            const elem_kind = sc_val.Kind.of(unsafe { SCSer__OrdinaryElements__directElement(indexed, index) });
            let value = elem_kind;
            switch (elem_kind) {
                .empty => continue,
                .accessor => |acc| {
                    const cx = _.world.script()?;
                    let err_code: u8 = 0;
                    const res = unsafe { SCSer__GetterSetter__callGetter(acc, cx, object, &err_code) };
                    if (err_code != 0) return mapErrCode(err_code);
                    value = sc_val.Kind.of(res);
                },
                else => {},
            }
            let digits: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
            _.out.shortLatin1(formatU32(&digits, index));
            _.writeValue(value)?;
        }
    }

    // ── arrays, maps and sets ──

    fn array(*_, arr: JsArray)!Failure {
        const may_have_names = unsafe { SCSer__JSArray__mayHaveEnumerableNames(arr) };
        const arr_obj = unsafe { SCSer__JSArray__upcastObject(arr) };
        if (may_have_names) { _.checkCloneable(arr_obj)?; }
        if (!_.enter(arr_obj)?) return;
        const length = unsafe { SCSer__JSArray__length(arr) };
        if (length == 0 && !may_have_names) {
            _.out.writer.taggedU64(fmt.Tag.ARRAY, @as(u64, fmt.TERMINATOR) << 32);
            return;
        }
        const with_indices: u8 = if (_.out.dialect == .Message && unsafe { SCSer__JSArray__vectorLength(arr) } >= length)
            fmt.Tag.ALLOCATED_ARRAY
        else
            fmt.Tag.ARRAY;
        let elem_view = ElementsView{};
        if (unsafe { SCSer__JSArray__elementsView(arr, _.world.heap(), &elem_view) }) {
            const mostly_holes = isMostlyHoles(elem_view);
            if (may_have_names || _.out.dialect == .Wire || mostly_holes) {
                _.out.writer.taggedU32(with_indices, length);
                if (!mostly_holes) {
                    if (elem_view.kind == @intFromEnum(ElementsKind.Int32)) {
                        const cap_tail = if (elem_view.len < 256) elem_view.len else 256;
                        _.out.writer.expect(elem_view.len * 9 + cap_tail * 4);
                    } else if (elem_view.kind == @intFromEnum(ElementsKind.Double)) {
                        _.out.writer.expect(elem_view.len * 13);
                    }
                }
                const first = elementsPart(elem_view, 0, STEPS_PER_POLL - 1);
                const next_idx = immediatesAsElements(&_.out.writer, first, 0);
                if (next_idx >= length && !may_have_names) {
                    _.out.writer.writeU32(fmt.TERMINATOR);
                    return;
                }
                return _.descend(Members{
                    elements: nm.RangeU32{ start: next_idx, end: length },
                });
            }
            if (packElements(&_.out.writer, elem_view)) { return; }
            _.out.writer.taggedU32(fmt.Tag.DENSE_ARRAY, length);
            return _.descend(Members{
                dense_elements: nm.RangeU32{ start: 0, end: length },
            });
        }
        _.out.writer.taggedU32(with_indices, length);
        return _.descend(Members{
            elements: nm.RangeU32{ start: 0, end: length },
        });
    }

    fn arrayAt(number: u32): JsArray {
        const dv = unsafe { SCSer__JSObject__toJsValue(_.world.object(number)) };
        switch (sc_val.Kind.of(dv)) {
            .array => |arr| return arr,
            else => unreachable,
        }
    }

    fn callGetterOf(*_, arr: JsArray, acc: JsGetterSetter): JsLocal!Failure {
        const cx = _.world.script()?;
        let err_code: u8 = 0;
        const arr_obj = unsafe { SCSer__JSArray__upcastObject(arr) };
        const res = unsafe { SCSer__GetterSetter__callGetter(acc, cx, arr_obj, &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        return res;
    }

    fn elements(*_, number: u32, initial_left: nm.RangeU32)!Failure {
        const arr = _.arrayAt(number);
        const ord = unsafe { SCSer__JSArray__upcastOrdinary(arr) };
        let left = initial_left;
        let by_name = nm.RangeU32{ start: 0, end: 0 };
        while (left.start < left.end) {
            const index = left.start;
            left.start += 1;
            if ((index % STEPS_PER_POLL) == (STEPS_PER_POLL - 1)) {
                const next = _.moreImmediates(arr, nm.RangeU32{ start: index, end: left.end })?;
                if (next != index) {
                    left.start = next;
                    continue;
                }
            }
            const elem_kind = sc_val.Kind.of(unsafe { SCSer__OrdinaryElements__directElement(ord, index) });
            let value = elem_kind;
            switch (elem_kind) {
                .empty => {
                    left.start = _.skipHoles(number, arr, left)?;
                    continue;
                },
                else => {
                    if (index == fmt.NON_INDEX_PROPERTIES) {
                        by_name = nm.RangeU32{ start: index, end: left.end };
                        break;
                    }
                    switch (elem_kind) {
                        .accessor => |acc| { value = sc_val.Kind.of(_.callGetterOf(arr, acc)?); },
                        else => {},
                    }
                },
            }
            _.out.writer.writeU32(index);
            _.writeValue(value) catch |stop| { return _.interrupt(stop, number, Members{ elements: left }); };
        }
        if (_.lists.sparse.len > 0) {
            const last = _.lists.sparse.slice()[_.lists.sparse.len - 1];
            if (last.array == number) {
                * = _.lists.sparse.pop();
                _.lists.names_temp.indices.truncate(@as(usize, last.start));
            }
        }
        return _.afterElements(number, arr, by_name);
    }

    /// The index of what is next.
    fn moreImmediates(*_, arr: JsArray, left: nm.RangeU32): u32!Failure {
        const heap = _.world.heap();
        checkTermination(heap)?;
        let elem_view = ElementsView{};
        if (!unsafe { SCSer__JSArray__elementsView(arr, heap, &elem_view) }) { return left.start; }
        if (@as(usize, left.start) >= elem_view.len) { return left.start; }
        const span = left.end - left.start;
        const count = if (STEPS_PER_POLL < span) STEPS_PER_POLL else span;
        return immediatesAsElements(&_.out.writer, elementsPart(elem_view, left.start, count), left.start);
    }

    /// There is no element before the index that it returns.
    fn skipHoles(*_, number: u32, arr: JsArray, left: nm.RangeU32): u32!Failure {
        checkTermination(_.world.heap())?;
        const vec_len = unsafe { SCSer__JSArray__vectorLength(arr) };
        const end_of_vector = if (vec_len < left.end) vec_len else left.end;
        if (left.start < end_of_vector) {
            const sat = if (left.start > 0xFFFF_FFFF - STEPS_PER_POLL) 0xFFFF_FFFF else left.start + STEPS_PER_POLL;
            const end = if (end_of_vector < sat) end_of_vector else sat;
            return unsafe { SCSer__JSArray__skipHoles(arr, left.start, end) };
        }
        const epoch = _.world.epoch;
        if (_.lists.sparse.len == 0 || _.lists.sparse.slice()[_.lists.sparse.len - 1].array != number) {
            _.lists.sparse.push(Sparse{
                array: number,
                start: @as(u32, @intCast(_.lists.names_temp.indices.len)),
                listed_in: null,
                steps: 0,
            });
        }
        const sp_idx = _.lists.sparse.len - 1;
        const sp_slice = _.lists.sparse.sliceMut();
        let already_listed = false;
        if (li := sp_slice[sp_idx].listed_in) { already_listed = (li == epoch); }
        if (!already_listed) {
            const next = unsafe { SCSer__JSArray__skipHoles(arr, left.start, left.end) };
            const ord = unsafe { SCSer__JSArray__upcastOrdinary(arr) };
            const count = unsafe { SCSer__OrdinaryElements__sparseElementCount(ord) };
            const delta = next - left.start;
            const inc = if (count < delta) count else delta;
            sp_slice[sp_idx].steps += @as(u64, inc);
            // Sorting them is wasted if JavaScript runs soon.
            if (sp_slice[sp_idx].steps > 16 * @as(u64, count)) {
                sp_slice[sp_idx].listed_in = epoch;
                sp_slice[sp_idx].steps = 0;
                _.lists.names_temp.indices.truncate(@as(usize, sp_slice[sp_idx].start));
                _.lists.names_temp.addSparseIndicesOf(ord, nm.SparseIndices.All) catch |e| { return mapNamesErr(e); };
            }
            return next;
        }
        const start_pos: usize = @intCast(sp_slice[sp_idx].start);
        const indices = _.lists.names_temp.indices.slice();
        let lo = start_pos;
        let hi = indices.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (indices[mid] < left.start) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < indices.len) return indices[lo];
        return left.end;
    }

    fn denseElements(*_, number: u32, initial_left: nm.RangeU32)!Failure {
        const arr = _.arrayAt(number);
        const ord = unsafe { SCSer__JSArray__upcastOrdinary(arr) };
        let left = initial_left;
        while (left.start < left.end) {
            const index = left.start;
            left.start += 1;
            poll(_.world.heap(), index)?;
            const elem_kind = sc_val.Kind.of(unsafe { SCSer__OrdinaryElements__directElement(ord, index) });
            let value = elem_kind;
            switch (elem_kind) {
                .empty => {
                    _.out.writer.writeU8(fmt.Tag.ABSENT);
                    continue;
                },
                .immediate => |imm| {
                    _.out.writer.tagged(fmt.Tagged.immediate(imm));
                    continue;
                },
                .js_string => |s| {
                    _.out.writeString(&_.world, s)?;
                    continue;
                },
                .accessor => |acc| { value = sc_val.Kind.of(_.callGetterOf(arr, acc)?); },
                else => {},
            }
            _.writeValue(value) catch |stop| { return _.interrupt(stop, number, Members{ dense_elements: left }); };
        }
        return _.afterElements(number, arr, nm.RangeU32{ start: 0, end: 0 });
    }

    fn afterElements(*_, number: u32, arr: JsArray, by_name: nm.RangeU32)!Failure {
        if (by_name.start == by_name.end && !unsafe { SCSer__JSArray__mayHaveEnumerableNames(arr) }) {
            _.close();
            return;
        }
        return _.namesOfArray(number, arr, by_name);
    }

    fn namesOfArray(*_, number: u32, arr: JsArray, by_name: nm.RangeU32)!Failure {
        const before = _.lengths();
        let idx = by_name.start;
        while (idx < by_name.end) : (idx += 1) {
            _.lists.names_temp.indices.push(idx) catch |e| { return mapNamesErr(e); };
        }
        const arr_obj = unsafe { SCSer__JSArray__upcastObject(arr) };
        const may_have = unsafe { SCSer__JSArray__mayHaveEnumerableNames(arr) };
        const m_opt = _.namesOf(arr_obj, may_have, before)?;
        if (m := m_opt) {
            _.out.writer.writeU32(fmt.NON_INDEX_PROPERTIES);
            return _.members(number, m);
        }
        _.close();
    }

    /// `null` if there is nothing to write by name.
    fn namesOf(*_, object: JsObject, may_have_names: bool, before: Lengths): Members?!Failure {
        if (!may_have_names && _.lengths().names.eql(before.names)) { return null; }
        const m = _.lookedUp(object, before)?;
        if (!_.lengths().names.eql(before.names)) { return m; }
        return null;
    }

    fn descendIntoEntries(*_, it: MapOrSetIterator, end_tag: u8)!Failure {
        unsafe { SCSer__MarkedIterators__push(_.entries_list, it); }
        return _.descend(Members{
            entries: EntriesFrame{
                end_tag: end_tag,
                holds_value: false,
            },
        });
    }

    fn entries(*_, number: u32, end_tag: u8, holds_value: bool)!Failure {
        if (holds_value) {
            const last_held = unsafe { SCSer__MarkedValues__len(_.held) } - 1;
            let found = false;
            const held_dv = unsafe { SCSer__MarkedValues__get(_.held, last_held, &found) };
            unsafe { SCSer__MarkedValues__truncate(_.held, last_held); }
            const hv = if (found) sc_val.Kind.of(held_dv) else sc_val.Kind.empty;
            _.writeValue(hv) catch |stop| {
                return _.interrupt(stop, number, Members{
                    entries: EntriesFrame{ end_tag: end_tag, holds_value: false },
                });
            };
        }
        const last_it = unsafe { SCSer__MarkedIterators__len(_.entries_list) } - 1;
        const it = unsafe { SCSer__MarkedIterators__get(_.entries_list, last_it) };
        while (true) {
            const step = _.simpleEntries(it)?;
            if (!step.has_item) break;
            if (step.has_key) {
                const len_before = unsafe { SCSer__MarkedValues__len(_.held) };
                if (step.has_val) { unsafe { SCSer__MarkedValues__push(_.held, step.value); } }
                _.writeValue(sc_val.Kind.of(step.key)) catch |stop| {
                    return _.interrupt(stop, number, Members{
                        entries: EntriesFrame{ end_tag: end_tag, holds_value: step.has_val },
                    });
                };
                unsafe { SCSer__MarkedValues__truncate(_.held, len_before); }
            }
            if (step.has_val) {
                _.writeValue(sc_val.Kind.of(step.value)) catch |stop| {
                    return _.interrupt(stop, number, Members{
                        entries: EntriesFrame{ end_tag: end_tag, holds_value: false },
                    });
                };
            }
        }
        unsafe { SCSer__MarkedIterators__truncate(_.entries_list, last_it); }
        const object = _.world.object(number);
        const obj_dv = unsafe { SCSer__JSObject__toJsValue(object) };
        let may_have = false;
        switch (sc_val.Kind.of(obj_dv)) {
            .map => |m| { may_have = unsafe { SCSer__JSMap__mayHaveEnumerableNames(m) }; },
            .set => |s| { may_have = unsafe { SCSer__JSSet__mayHaveEnumerableNames(s) }; },
            else => unreachable,
        }
        const m_opt = _.namesOf(object, may_have, _.lengths())?;
        _.out.writer.writeU8(end_tag);
        if (m := m_opt) { return _.members(number, m); }
        _.close();
    }

    /// Consumes up to `STEPS_PER_POLL` simple entries and returns the first non-simple entry (if any).
    fn simpleEntries(*_, it: MapOrSetIterator): SimpleEntriesStep!Failure {
        const heap = _.world.heap();
        checkTermination(heap)?;
        let step_count: u32 = 0;
        while (step_count < STEPS_PER_POLL) : (step_count += 1) {
            let k: JsLocal = 0;
            let has_v = false;
            let v: JsLocal = 0;
            if (!unsafe { SCSer__MapOrSetIterator__next(it, heap, &k, &has_v, &v) }) { return SimpleEntriesStep{}; }
            if (!_.out.simpleValue(&_.world, k)?) {
                return SimpleEntriesStep{
                    has_item: true,
                    has_key: true,
                    key: k,
                    has_val: has_v,
                    value: v,
                };
            }
            if (has_v && !_.out.simpleValue(&_.world, v)?) {
                return SimpleEntriesStep{
                    has_item: true,
                    has_key: false,
                    key: 0,
                    has_val: true,
                    value: v,
                };
            }
        }
        let nk: JsLocal = 0;
        let nhas_v = false;
        let nv: JsLocal = 0;
        if (unsafe { SCSer__MapOrSetIterator__next(it, heap, &nk, &nhas_v, &nv) }) {
            return SimpleEntriesStep{
                has_item: true,
                has_key: true,
                key: nk,
                has_val: nhas_v,
                value: nv,
            };
        }
        return SimpleEntriesStep{};
    }

    // ── buffers & views ──

    fn buffer(*_, buf: JsArrayBuffer)!Failure {
        if (unsafe { SCSer__JSArrayBuffer__isDetached(buf) }) { return Failure.DataClone; }
        if (tr := _.transferred) {
            if (tr.buffers != null) {
                let found = false;
                const idx = unsafe { SCSer__Addresses__find(tr.buffers, SCSer__JSArrayBuffer__address(buf), &found) };
                if (found) {
                    _.out.writer.taggedU32(fmt.Tag.TRANSFERRED_BUFFER, idx);
                    return;
                }
            }
        }
        const buf_obj = unsafe { SCSer__JSArrayBuffer__upcastObject(buf) };
        if (!_.record(buf_obj)) return;
        if (unsafe { SCSer__JSArrayBuffer__isShared(buf) } && _.purpose.context == .WorkerPostMessage) {
            const shared = unsafe { SCSer__JSArrayBuffer__tryShareContents(buf) };
            if (shared == null) return Failure.DataClone;
            _.out.attach(fmt.Tag.ATTACHED_BUFFER, msg.Attachment{ kind: .buffer, handle: shared });
            return;
        }
        const byte_len = unsafe { SCSer__JSArrayBuffer__byteLength(buf) };
        let has_max = false;
        const max_len = unsafe { SCSer__JSArrayBuffer__maxByteLength(buf, &has_max) };
        const max_opt: u64? = if (has_max) max_len else null;
        const src = unsafe { SCSer__JSArrayBuffer__upcastSource(buf) };
        return _.contents(src, byte_len, max_opt);
    }

    fn contents(*_, source: BufferSourceHandle, byte_length: u64, max_byte_length: u64?)!Failure {
        const overhead: u64 = if (max_byte_length != null) 17 else 9;
        const total = byte_length + overhead;
        if (!_.out.writer.canTake(total)) { return Failure.DataClone; }
        if (_.out.dialect == .Message && byte_length >= LARGE_BUFFER && max_byte_length == null) {
            _.out.writer.countAttached(@as(usize, @intCast(byte_length)));
            const copy = unsafe { SCSer__BufferSource__tryCopyContents(source) };
            if (copy == null) return Failure.DataClone;
            _.out.attach(fmt.Tag.ATTACHED_BUFFER, msg.Attachment{ kind: .buffer, handle: copy });
            return;
        }
        if (max_len := max_byte_length) {
            _.out.writer.taggedU64(fmt.Tag.RESIZABLE_BUFFER, byte_length);
            _.out.writer.writeU64(max_len);
        } else { _.out.writer.taggedU64(fmt.Tag.BUFFER, byte_length); }
        const length: usize = @intCast(byte_length);
        if (length > fmt.Writer.ROOM_STEP) {
            const ctx = BufferAppendCtx{ source: source, length: length };
            if (!_.out.writer.appendWith(length, unsafe { &ctx }, appendBufferSourceCb)) { return Failure.DataClone; }
            return;
        }
        const room_opt = _.out.writer.room(length);
        if (room_opt == null) return Failure.DataClone;
        let room = room_opt.?;
        if (length > 0) {
            const copied = unsafe { SCSer__BufferSource__copyBytesTo(source, &room[0], length) };
            _.out.writer.advance(copied);
        }
    }

    fn view(*_, v: JsArrayBufferView)!Failure {
        const addr = unsafe { SCSer__JSArrayBufferView__address(v) };
        if (index := _.world.graph.identities.find(_.world.objects, addr)) {
            _.reference(index);
            return;
        }
        if (unsafe { SCSer__JSArrayBufferView__isOutOfBounds(v) }) { return Failure.DataClone; }
        const subtag = unsafe { SCSer__JSArrayBufferView__viewType(v) };
        _.out.writer.taggedU8(fmt.Tag.VIEW, subtag);
        _.out.writer.writeU64(unsafe { SCSer__JSArrayBufferView__rawByteOffset(v) });
        const raw_len = unsafe { SCSer__JSArrayBufferView__rawByteLength(v) };
        const encoded_len = if (unsafe { SCSer__JSArrayBufferView__isAutoLength(v) })
            fmt.AUTO_LENGTH
        else
            raw_len;
        _.out.writer.writeU64(encoded_len);
        let err_code: u8 = 0;
        const existing_buf = unsafe { SCSer__JSArrayBufferView__existingBuffer(v, _.world.heap(), &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        if (existing_buf != null) {
            _.buffer(existing_buf)?;
        } else {
            const placeholder: u32 = @intCast(unsafe { SCSer__MarkedObjects__len(_.world.objects) });
            _.world.graph.absent_buffers.push(placeholder);
            unsafe { SCSer__MarkedObjects__pushEmpty(_.world.objects); }
            const src = unsafe { SCSer__JSArrayBufferView__upcastSource(v) };
            _.contents(src, raw_len, null)?;
        }
        * = _.record(unsafe { SCSer__JSArrayBufferView__upcastObject(v) });
    }

    // ── everything else ──

    fn otherObject(*_, object: JsObject)!Failure {
        const cls = sc_val.Class.of(object);
        switch (cls) {
            .port => {
                if (tr := _.transferred) {
                    if (tr.ports != null) {
                        let found = false;
                        const idx = unsafe {
                            SCSer__Addresses__find(tr.ports, SCSer__JSObject__address(object), &found)
                        };
                        if (found) {
                            _.out.writer.taggedU32(fmt.Tag.PORT, idx);
                            return;
                        }
                    }
                }
            },
            else => {},
        }
        _.checkCloneable(object)?;
        switch (cls) {
            .date => |time| {
                if (_.record(object)) { _.out.writer.taggedU64(fmt.Tag.DATE, @as(u64, @bitCast(time))); }
            },
            .boxed => |inner| { if (_.record(object)) { _.boxed(inner)?; } },
            .error_instance => |err_inst| { if (_.record(object)) { _.serializeError(err_inst, object)?; } },
            .port => { return Failure.PortNotListed; },
            .crypto_key => |key| {
                if (_.purpose.leavesMemory() && !unsafe { SCSer__CryptoKey__isExtractable(key) }) {
                    return Failure.DataClone;
                }
                if (_.record(object)) {
                    let props = ckey.CryptoKeyProperties{
                        class: 0,
                        algorithm: 0,
                        usages: 0,
                        extractable: false,
                        has_hash: false,
                        hash: 0,
                        has_length: false,
                        length: 0,
                        has_curve: false,
                        curve: 0,
                    };
                    let parts: KeyPartsHandle = null;
                    if (!unsafe { SCSer__CryptoKey__export(key, &props, &parts) }) { return Failure.DataClone; }
                    defer { if (parts != null) { unsafe { SCSer__KeyParts__release(parts); } } }
                    _.out.writer.holds_secret = true;
                    _.out.writer.writeU8(fmt.Tag.CRYPTO_KEY);
                    unsafe { SCSer__CryptoKey__writeToWriter(&_.out.writer, &props, parts); }
                }
            },
            .wasm_module => |m| {
                if (_.purpose.context == .Default) { return _.plainObject(object); }
                const mod_handle = unsafe { SCSer__WasmModule__cloneHandle(m) };
                _.out.attach(fmt.Tag.ATTACHMENT, msg.Attachment{ kind: .wasm_module, handle: mod_handle });
            },
            .wasm_memory => |m| {
                if (!unsafe { SCSer__WasmMemory__isShared(m) } || _.purpose.context != .WorkerPostMessage) {
                    return Failure.DataClone;
                }
                const mem_handle = unsafe { SCSer__WasmMemory__cloneShared(m) };
                _.out.attach(fmt.Tag.ATTACHMENT, msg.Attachment{ kind: .wasm_memory, handle: mem_handle });
            },
            .dom_exception => |ex| {
                if (_.record(object)) {
                    _.out.writer.writeU8(fmt.Tag.DOM_EXCEPTION);
                    const heap = _.world.heap();
                    const msg_s = unsafe { SCSer__DOMException__message(ex, heap) };
                    let err_code: u8 = 0;
                    const msg_impl = unsafe { SCSer__JSString__resolve(msg_s, heap, &err_code) };
                    if (err_code != 0) return mapErrCode(err_code);
                    _.out.untaggedString(heap, msg_impl);

                    const name_s = unsafe { SCSer__DOMException__name(ex, heap) };
                    err_code = 0;
                    const name_impl = unsafe { SCSer__JSString__resolve(name_s, heap, &err_code) };
                    if (err_code != 0) return mapErrCode(err_code);
                    _.out.untaggedString(heap, name_impl);
                }
            },
            .certificate => |cert| {
                if (_.record(object)) {
                    const parts = unsafe { SCSer__Certificate__exportDer(cert) };
                    if (parts == null) return Failure.DataClone;
                    defer { unsafe { SCSer__KeyParts__release(parts); } }
                    const der = unsafe { ckey.SC__KeyParts__at(parts, 0) };
                    _.out.writer.writeU8(fmt.Tag.CERTIFICATE);
                    if (der.len > 0) {
                        _.out.writer.counted(unsafe { der.ptr[0..der.len] });
                    } else { _.out.writer.counted(""); }
                }
            },
            .key_object => |key| {
                if (_.record(object)) {
                    const kind = unsafe { SCSer__KeyObject__keyType(key) };
                    const parts = unsafe { SCSer__KeyObject__export(key) };
                    if (parts == null) return Failure.DataClone;
                    defer { unsafe { SCSer__KeyParts__release(parts); } }
                    const raw = unsafe { ckey.SC__KeyParts__at(parts, 0) };
                    _.out.writer.holds_secret = true;
                    _.out.writer.taggedU8(fmt.Tag.KEY_OBJECT, kind);
                    if (kind == @intFromEnum(KeyType.Secret)) {
                        if (raw.len > 0) {
                            _.out.writer.counted(unsafe { raw.ptr[0..raw.len] });
                        } else { _.out.writer.counted(""); }
                    } else {
                        _.out.writer.writeU64(@as(u64, raw.len));
                        if (raw.len > 0) { _.out.writer.writeSlice(unsafe { raw.ptr[0..raw.len] }); }
                    }
                }
            },
            .other => { return _.nativeOrPlainObject(object); },
        }
    }

    fn nativeOrPlainObject(*_, object: JsObject)!Failure {
        const js_val = unsafe { SCSer__JSObject__toJsValue(object) };
        const cls_code = unsafe { SCSer__Serializable__classOf(js_val) };
        if (cls_code == @intFromEnum(SerializableClass.None)) { return _.plainObject(object); }
        const leaves = _.purpose.leavesMemory();
        if (cls_code == @intFromEnum(SerializableClass.Histogram) && leaves) { return Failure.DataClone; }
        if (!_.record(object)) return;
        if (cls_code == @intFromEnum(SerializableClass.Blob) && _.purpose.hasBlobs()) {
            _.out.writer.writeU8(fmt.Tag.BLOB);
            if (!unsafe { SCSer__Serializable__writeBlob(js_val, &_.out.writer) }) { return Failure.DataClone; }
            return;
        }
        if (leaves) {
            _.out.emptyObject();
            return;
        }
        const shared = unsafe { SCSer__Serializable__share(js_val) };
        if (shared == null) return Failure.DataClone;
        _.out.attach(fmt.Tag.ATTACHMENT, msg.Attachment{ kind: .native, handle: shared });
    }

    fn plainObject(*_, object: JsObject)!Failure {
        if (!_.open(object, fmt.Tag.OBJECT)?) return;
        const cx = _.world.script()?;
        if (!unsafe { SCSer__JSObject__isOrdinaryData(object, cx) }) { return Failure.DataClone; }
        return _.descendByLookup(object);
    }

    fn boxed(*_, inner: JsLocal)!Failure {
        switch (sc_val.Kind.of(inner)) {
            .big_int => |bi| {
                _.out.bigInt(fmt.Tag.BIG_INT_OBJECT, bi);
                return;
            },
            .js_string => |s| {
                let err_code: u8 = 0;
                const resolved = unsafe { SCSer__JSString__resolve(s, _.world.heap(), &err_code) };
                if (err_code != 0) return mapErrCode(err_code);
                if (unsafe { SCSer__WTFStringImpl__byteLen(resolved) } == 0) {
                    _.out.writer.writeU8(fmt.Tag.EMPTY_STRING_OBJECT);
                } else {
                    _.out.writer.writeU8(fmt.Tag.STRING_OBJECT);
                    _.out.untaggedString(_.world.heap(), resolved);
                }
                return;
            },
            else => {},
        }
        let num: f64 = 0.0;
        if (unsafe { SCSer__JSValue__getNumber(inner, &num) }) {
            _.out.writer.taggedU64(fmt.Tag.NUMBER_OBJECT, @as(u64, @bitCast(num)));
            return;
        }
        if (unsafe { SCSer__JSValue__asBoolean(inner) }) {
            _.out.writer.writeU8(fmt.Tag.TRUE_OBJECT);
        } else { _.out.writer.writeU8(fmt.Tag.FALSE_OBJECT); }
    }

    fn serializeError(*_, err_inst: JsErrorInstance, object: JsObject)!Failure {
        const cx = _.world.script()?;
        let err_code: u8 = 0;

        const name_val = unsafe { SCSer__JSObject__getBuiltin(cx, object, @intFromEnum(BuiltinNameId.Name), &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        const name_str = unsafe { SCSer__JSValue__toBunString(cx, name_val, &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        defer { if (name_str != null) { unsafe { SCSer__BunString__release(name_str); } } }

        // As in Node, only `name` and `stack` can be inherited or have a getter.
        let has_msg = false;
        const msg_val = unsafe {
            SCSer__JSObject__getOwnDataBuiltin(cx, object, @intFromEnum(BuiltinNameId.Message), &has_msg, &err_code)
        };
        if (err_code != 0) return mapErrCode(err_code);
        let msg_str: BunStringHandle = null;
        if (has_msg) {
            msg_str = unsafe { SCSer__JSValue__toBunString(cx, msg_val, &err_code) };
            if (err_code != 0) return mapErrCode(err_code);
        }
        defer { if (msg_str != null) { unsafe { SCSer__BunString__release(msg_str); } } }

        const mat_err = unsafe { SCSer__ErrorInstance__materialize(err_inst, cx) };
        if (mat_err != 0) return mapErrCode(mat_err);

        let has_line = false;
        const line_val = unsafe {
            SCSer__JSObject__getOwnDataBuiltin(cx, object, @intFromEnum(BuiltinNameId.Line), &has_line, &err_code)
        };
        if (err_code != 0) return mapErrCode(err_code);
        let line: u32 = 0;
        if (has_line) {
            let num: f64 = 0.0;
            if (unsafe { SCSer__JSValue__getNumber(line_val, &num) }) { line = @intFromFloat(num); }
        }

        let has_col = false;
        const col_val = unsafe {
            SCSer__JSObject__getOwnDataBuiltin(cx, object, @intFromEnum(BuiltinNameId.Column), &has_col, &err_code)
        };
        if (err_code != 0) return mapErrCode(err_code);
        let column: u32 = 0;
        if (has_col) {
            let num: f64 = 0.0;
            if (unsafe { SCSer__JSValue__getNumber(col_val, &num) }) { column = @intFromFloat(num); }
        }

        let has_src = false;
        const src_val = unsafe {
            SCSer__JSObject__getOwnDataBuiltin(cx, object, @intFromEnum(BuiltinNameId.SourceURL), &has_src, &err_code)
        };
        if (err_code != 0) return mapErrCode(err_code);
        let src_str: BunStringHandle = null;
        if (has_src && unsafe { SCSer__JSValue__isString(src_val) }) {
            src_str = unsafe { SCSer__JSValue__toBunString(cx, src_val, &err_code) };
            if (err_code != 0) return mapErrCode(err_code);
        }
        defer { if (src_str != null) { unsafe { SCSer__BunString__release(src_str); } } }

        const stack_val = unsafe {
            SCSer__JSObject__getBuiltin(cx, object, @intFromEnum(BuiltinNameId.Stack), &err_code)
        };
        if (err_code != 0) return mapErrCode(err_code);
        let stack_str: BunStringHandle = null;
        if (unsafe { SCSer__JSValue__isString(stack_val) }) {
            stack_str = unsafe { SCSer__JSValue__toBunString(cx, stack_val, &err_code) };
            if (err_code != 0) return mapErrCode(err_code);
        }
        defer { if (stack_str != null) { unsafe { SCSer__BunString__release(stack_str); } } }

        let subtag: u8 = 0;
        if (name_str != null) {
            const name_len = unsafe { SCSer__BunString__utf8Len(name_str) };
            if (name_ptr := unsafe { SCSer__BunString__utf8Ptr(name_str) }) {
                const name_bytes = unsafe { name_ptr[0..name_len] };
                let i: usize = 0;
                while (i < fmt.ERROR_TYPES.len) : (i += 1) {
                    const cand = fmt.ERROR_TYPES[i].name;
                    if (name_bytes.len == cand.len && std.ascii.eqlIgnoreCase(cand, name_bytes)) {
                        subtag = @intCast(i);
                        break;
                    }
                }
            }
        }
        const heap = _.world.heap();
        _.out.writer.taggedU8(fmt.Tag.ERROR, subtag);
        _.out.nullableString(heap, msg_str);
        _.out.writer.writeU64((@as(u64, column) << 32) | @as(u64, line));
        _.out.nullableString(heap, src_str);
        _.out.nullableString(heap, stack_str);
    }
}
