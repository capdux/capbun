// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/deserializer.rs | Eco: bun-only

//! Structured clone wire (WebKit v14) and in-process `Message` deserializer.
//!
//! Full-fidelity port of `deserializer.rs` with deterministic `~init()` RAII, explicit
//! suspension/resume frame stack (`MAX_NESTED_CALLS = 16`, `MAX_DEPTH = 40000`),
//! shape prediction (`NameLists`), inline/dictionary object creation, `NEW_SHAPE`/`OLD_SHAPE`,
//! sparse/dense/packed arrays, Maps, Sets, BigInt, Date, RegExp, Error, DOMException,
//! CryptoKey, Blob, X509Certificate, KeyObject, ArrayBuffer/Resizable/Transferred/Attached
//! buffers, TypedArray/DataView, MessagePort, WasmModule/SharedWasmMemory, and cyclic backfills.

import * as fmt from "./format.cp";
import * as msg from "./message.cp";
import * as tbl from "./table.cp";
import * as sc_val from "./value.cp";
import * as ckey from "./crypto_key.cp";

pub type JsHeap = *!?;
pub type JsLocal = i64;
pub type JsString = *!?;
pub type JsBigInt = *!?;
pub type JsFinalObject = *!?;
pub type JsArray = *!?;
pub type JsMap = *!?;
pub type JsSet = *!?;
pub type JsArrayBuffer = *!?;
pub type JsArrayBufferView = *!?;
pub type JsRegExpObject = *!?;
pub type JsObject = *!?;
pub type JsDomException = *!?;
pub type ShapeHandle = *!?;
pub type DictionaryNamesHandle = *!?;
pub type IdentifierHandle = *!?;
pub type MarkedListHandle = *!?;
pub type MarkedValuesHandle = *!?;
pub type FillableHandle = *!?;
pub type FreshObjectHandle = *!?;
pub type ArrayBufferContentsHandle = *!?;
pub type SharedStringHandle = *!?;
pub type WTFStringImplPtr = *!?;
pub type OpaquePtr = *!?;
pub type BoolPtr = *bool!;
pub type PortAtFn = *const fn (OpaquePtr, usize, BoolPtr): JsLocal;

/// How deep the graph is followed on the native stack at a time.
pub const MAX_NESTED_CALLS: u32 = 16;
/// `minBytesOfSharedString`.
pub const LONG_STRING: usize = 256;
/// How many cheap steps there are between two looks at whether to stop.
pub const STEPS_PER_POLL: u32 = 1 << 16;
/// Of each list in `Scratch`.
pub const MAX_KEPT_ITEMS: usize = 1 << 12;
pub const MAX_KEPT_INPUT: usize = 16 * MAX_KEPT_ITEMS;

/// How many elements the vectors of arrays can have together, whatever the input has for them.
pub const FREE_ELEMENTS: usize = 1 << 22;
/// How many `values` can wait for their containers to end.
pub const MAX_PENDING_VALUES: usize = 1 << 20;
/// In bytes. A longer name is not read again for each object that has it.
pub const MAX_SHORT_NAME: usize = 128;
pub const NO_SHAPE: u32 = 0xFFFF_FFFF;
pub const UNREPORTED_MEMORY_MAX: usize = 1 << 16;
pub const WTF_STRING_IMPL_SIZE: usize = 24;

pub const ARRAY_STORAGE_UNDECIDED: u8 = 0;
pub const ARRAY_STORAGE_SPARSE: u8 = 1;
pub const ARRAY_STORAGE_FOR: u8 = 2;

pub const KEY_TYPE_PUBLIC: u8 = 0;
pub const KEY_TYPE_PRIVATE: u8 = 1;
pub const KEY_TYPE_SECRET: u8 = 2;

/// Deserialization failure modes (aligned with `structured_clone::Failure`).
pub err DeserError {
    /// Not yet: what is left to do is in the frames, to which the caller adds its own.
    Suspended,
    /// Not yet: there was a terminator in the place of a string.
    NoString,
    /// Not yet: there was `ABSENT` in the place of a value.
    Absent,
    Thrown,
    TerminationTaken,
    OutOfMemory,
    StackOverflow,
    Invalid,
    Unspecified,
    DataClone,
}

fn mapFfiErr(code: u8): DeserError {
    if (code == 2) return error.OutOfMemory;
    if (code == 3) return error.Thrown;
    if (code == 4) return error.TerminationTaken;
    if (code == 5) return error.StackOverflow;
    if (code == 6) return error.DataClone;
    if (code == 7) return error.Unspecified;
    return error.Invalid;
}

fn mapMsgFailure(e: msg.Failure): DeserError {
    if (e == error.OutOfMemory) return error.OutOfMemory;
    if (e == error.Thrown) return error.Thrown;
    if (e == error.TerminationTaken) return error.TerminationTaken;
    if (e == error.DataClone) return error.DataClone;
    if (e == error.Unspecified) return error.Unspecified;
    return error.Invalid;
}

fn mapCryptoErr(e: ckey.CloneError): DeserError {
    if (e == error.OutOfMemory) return error.OutOfMemory;
    if (e == error.Thrown) return error.Thrown;
    if (e == error.TerminationTaken) return error.TerminationTaken;
    return error.Invalid;
}

fn checkErr(ec: u8)!DeserError { if (ec != 0) return mapFfiErr(ec); }
fn rawU8Ptr(sl: []const u8): [*]const u8!? { if (sl.len > 0) return sl.ptr; return null; }
fn rawU16Ptr(sl: []const u16): [*]const u16!? { if (sl.len > 0) return sl.ptr; return null; }

/// FFI bridge to C++/JSC structured-clone runtime and allocator primitives.
pub @c {
    // ── Byte allocator for RAII Scratch/NameLists buffers ──
    fn SCD__allocBytes(byte_len: usize, alignment: usize): [*]u8!?;
    fn SCD__freeBytes(ptr: [*]u8!?, byte_len: usize, alignment: usize);

    // ── Heap, GC, termination & string memory accounting ──
    fn SCD__JsHeap__checkBeforeAllocating(heap: JsHeap): u8;
    fn SCD__JsHeap__checkTermination(heap: JsHeap): u8;
    fn SCD__JsHeap__reportExtraMemory(heap: JsHeap, cell: JsLocal, bytes: usize);
    fn SCD__JsHeap__copyText(heap: JsHeap, ptr: [*]const u8!?, len: usize, encoding: u8, out_err: *u8!): JsString;
    fn SCD__JsHeap__adoptSharedString(heap: JsHeap, shared: SharedStringHandle): JsString;

    // ── JsLocal primitives & unboxing ──
    fn SCD__JsLocal__undefined(): JsLocal;
    fn SCD__JsLocal__nullValue(): JsLocal;
    fn SCD__JsLocal__boolean(v: bool): JsLocal;
    fn SCD__JsLocal__int32(v: i32): JsLocal;
    fn SCD__JsLocal__number(v: f64): JsLocal;
    fn SCD__JsLocal__isNumber(v: JsLocal): bool;
    fn SCD__JsLocal__isEmpty(v: JsLocal): bool;
    fn SCD__JsLocal__isNull(v: JsLocal): bool;
    fn SCD__JsLocal__getInt32(v: JsLocal, out_val: *i32!): bool;
    fn SCD__JsLocal__getDouble(v: JsLocal, out_val: *f64!): bool;
    fn SCD__JsLocal__getBoolean(v: JsLocal, out_val: *bool!): bool;
    fn SCD__JsLocal__toObject(heap: JsHeap, v: JsLocal, out_err: *u8!): JsObject;
    fn SCD__JsString__asValue(s: JsString): JsLocal;
    fn SCD__JsString__resolve(heap: JsHeap, s: JsString, out_err: *u8!): WTFStringImplPtr;
    fn SCD__JsObject__asValue(obj: JsObject): JsLocal;
    fn SCD__JsFinalObject__asValue(obj: JsFinalObject): JsLocal;
    fn SCD__JsArray__asValue(arr: JsArray): JsLocal;
    fn SCD__JsBigInt__asValue(bi: JsBigInt): JsLocal;
    fn SCD__JsArrayBuffer__asValue(buf: JsArrayBuffer): JsLocal;
    fn SCD__JsArrayBufferView__asValue(view: JsArrayBufferView): JsLocal;
    fn SCD__JsRegExp__asValue(re: JsRegExpObject): JsLocal;
    fn SCD__JsDomException__asValue(ex: JsDomException): JsLocal;
    fn SCD__CryptoKey__asValue(key: ckey.JsCryptoKey): JsLocal;

    // ── Objects, Shapes, Dictionaries & Identifiers ──
    fn SCD__JsHeap__createObjectWithRoomFor(heap: JsHeap, slots: usize): JsFinalObject;
    fn SCD__JsHeap__emptyShape(heap: JsHeap, count: usize): ShapeHandle;
    fn SCD__Shape__existingWithLatin1(shape: ShapeHandle, heap: JsHeap, ptr: [*]const u8!?, len: usize): ShapeHandle;
    fn SCD__Shape__existingWithUtf16(shape: ShapeHandle, heap: JsHeap, ptr: [*]const u16!?, len: usize): ShapeHandle;
    fn SCD__Shape__slotCount(shape: ShapeHandle): usize;
    fn SCD__Shape__createBlankObject(shape: ShapeHandle, heap: JsHeap): JsFinalObject;
    fn SCD__Shape__createObject(shape: ShapeHandle, heap: JsHeap, values: MarkedValuesHandle, start: usize): JsFinalObject;
    fn SCD__Object__shape(obj: JsFinalObject): ShapeHandle;
    fn SCD__Object__inlineSlotsSet(obj: JsFinalObject, heap: JsHeap, slot: u32, value: JsLocal);
    fn SCD__Object__slotCountTotal(obj: JsFinalObject): usize;
    fn SCD__Object__deleteLatin1(obj: JsFinalObject, heap: JsHeap, ptr: [*]const u8!?, len: usize): u8;
    fn SCD__Object__deleteUtf16(obj: JsFinalObject, heap: JsHeap, ptr: [*]const u16!?, len: usize): u8;

    fn SCD__Fillable__putByIdentifier(obj: FillableHandle, heap: JsHeap, ident: IdentifierHandle, value: JsLocal): u8;
    fn SCD__Fillable__putNamedBy(obj: FillableHandle, heap: JsHeap, name: JsString, value: JsLocal): u8;
    fn SCD__Fillable__putLatin1(obj: FillableHandle, heap: JsHeap, ptr: [*]const u8!?, len: usize, value: JsLocal): u8;
    fn SCD__Fillable__putUtf16(obj: FillableHandle, heap: JsHeap, ptr: [*]const u16!?, len: usize, value: JsLocal): u8;

    fn SCD__Identifier__newLatin1(heap: JsHeap, ptr: [*]const u8!?, len: usize): IdentifierHandle;
    fn SCD__Identifier__newUtf16(heap: JsHeap, ptr: [*]const u16!?, len: usize): IdentifierHandle;
    fn SCD__Identifier__destroy(ident: IdentifierHandle);

    fn SCD__DictionaryNames__tryNew(count: usize): DictionaryNamesHandle;
    fn SCD__DictionaryNames__tryAddLatin1(dict: DictionaryNamesHandle, heap: JsHeap, ptr: [*]const u8!?, len: usize): bool;
    fn SCD__DictionaryNames__tryAddUtf16(dict: DictionaryNamesHandle, heap: JsHeap, ptr: [*]const u16!?, len: usize): bool;
    fn SCD__DictionaryNames__createObject(dict: DictionaryNamesHandle, heap: JsHeap, values: MarkedValuesHandle, start: usize): JsFinalObject;
    fn SCD__DictionaryNames__intoShape(dict: DictionaryNamesHandle, heap: JsHeap): ShapeHandle;
    fn SCD__DictionaryNames__destroy(dict: DictionaryNamesHandle);

    // ── Arrays, Maps & Sets ──
    fn SCD__JsHeap__createArrayOfHoles(heap: JsHeap, length: u32, storage_kind: u8, sample: JsLocal, out_err: *u8!): JsArray;
    fn SCD__JsArray__lengthenWithHoles(arr: JsArray, heap: JsHeap, length: u32);
    fn SCD__JsArray__putElement(arr: JsArray, heap: JsHeap, index: u32, value: JsLocal): u8;
    fn SCD__JsArray__tryPutInt32(arr: JsArray, index: u32, value: i32): bool;
    fn SCD__JsArray__tryPutDouble(arr: JsArray, index: u32, value: f64): bool;
    fn SCD__JsArray__canHoldCells(arr: JsArray): bool;
    fn SCD__JsArray__length(arr: JsArray): u32;
    fn SCD__JsHeap__tryCreateInt32Array(heap: JsHeap, ptr: [*]const u8!?, byte_len: usize): JsArray;
    fn SCD__JsHeap__tryCreateDoubleArray(heap: JsHeap, ptr: [*]const u8!?, byte_len: usize): JsArray;
    fn SCD__JsHeap__tryCreateArrayOfImmediates(heap: JsHeap, ptr: [*]const u8!?, byte_len: usize): JsArray;

    fn SCD__JsHeap__createMap(heap: JsHeap): JsMap;
    fn SCD__JsHeap__createSet(heap: JsHeap): JsSet;
    fn SCD__JsMap__addAll(map: JsMap, heap: JsHeap, values: MarkedValuesHandle, start: usize): u8;
    fn SCD__JsSet__addAll(set: JsSet, heap: JsHeap, values: MarkedValuesHandle, start: usize): u8;

    // ── Leaf values & Platform objects ──
    fn SCD__JsHeap__tryCreateBigInt(heap: JsHeap, negative: bool, ptr: [*]const u8!?, byte_len: usize): JsBigInt;
    fn SCD__JsHeap__createDate(heap: JsHeap, value: f64): JsObject;
    fn SCD__JsHeap__createRegExpObject(heap: JsHeap, pattern: JsString, flags: JsString): JsRegExpObject;
    fn SCD__DOMException__create(heap: JsHeap, message: JsString, name: JsString): JsDomException;
    fn SCD__JsHeap__createErrorFromParts(
        heap: JsHeap, error_kind: u8, has_message: bool, message: JsString,
        line: u32, column: u32, has_source_url: bool, source_url: JsString,
        has_stack: bool, stack: JsString,
    ): JsObject;
    fn SCD__Serializable__readBlob(heap: JsHeap, ptr: [*]const u8!?, len: usize, out_consumed: *usize!, out_err: *u8!): JsObject;
    fn SCD__JsHeap__tryImportCertificate(heap: JsHeap, ptr: [*]const u8!?, len: usize, out_err: *u8!): JsObject;
    fn SCD__JsHeap__tryImportKeyObject(heap: JsHeap, kind: u8, ptr: [*]const u8!?, len: usize, out_err: *u8!): JsObject;

    // ── Buffers, Views & Attachments ──
    fn SCD__JsHeap__tryCreateArrayBuffer(heap: JsHeap, ptr: [*]const u8!?, len: usize): JsArrayBuffer;
    fn SCD__JsHeap__tryCreateResizableArrayBuffer(heap: JsHeap, ptr: [*]const u8!?, len: usize, max_len: u64): JsArrayBuffer;
    fn SCD__JsArrayBuffer__hasMaxByteLength(buf: JsArrayBuffer): bool;
    fn SCD__ArrayBufferContents__tryIntoJs(contents: ArrayBufferContentsHandle, heap: JsHeap): JsArrayBuffer;
    fn SCD__ArrayBufferContents__intoView(
        contents: ArrayBufferContentsHandle, heap: JsHeap, view_type: u8,
        byte_offset: u64, length: u64, out_err: *u8!,
    ): JsArrayBufferView;
    fn SCD__JsHeap__createTypedArray(heap: JsHeap, view_type: u8, ptr: [*]const u8!?, byte_len: usize, out_err: *u8!): JsArrayBufferView;
    fn SCD__JsHeap__createView(
        heap: JsHeap, view_type: u8, buffer: JsArrayBuffer,
        byte_offset: u64, has_length: bool, length: u64, out_err: *u8!,
    ): JsArrayBufferView;
    fn SCD__Fresh__bufferIfView(fresh: FreshObjectHandle, heap: JsHeap, out_err: *u8!): JsArrayBuffer;
    fn SCD__WasmModule__toJs(module: OpaquePtr, heap: JsHeap): JsObject;
    fn SCD__JsHeap__tryCreateSharedWasmMemory(heap: JsHeap, memory: OpaquePtr): JsObject;
    fn SCD__NativeShared__toJs(shared: OpaquePtr, heap: JsHeap): JsObject;
    fn SCD__Attachments__len(list: msg.AttachmentsHandle): usize;

    // ── GC-rooted MarkedList & MarkedValues ──
    fn SCD__MarkedList__create(heap: JsHeap): MarkedListHandle;
    fn SCD__MarkedList__destroy(list: MarkedListHandle);
    fn SCD__MarkedList__len(list: MarkedListHandle): usize;
    fn SCD__MarkedList__getFresh(list: MarkedListHandle, index: usize): FreshObjectHandle;
    fn SCD__MarkedList__pushFresh(list: MarkedListHandle, obj: FreshObjectHandle);
    fn SCD__MarkedList__pushEmpty(list: MarkedListHandle);
    fn SCD__MarkedList__pushEmptySlots(list: MarkedListHandle, count: usize);
    fn SCD__MarkedList__setFresh(list: MarkedListHandle, index: usize, obj: FreshObjectHandle);
    fn SCD__MarkedList__pushNotFillableValue(list: MarkedListHandle, val: JsLocal);
    fn SCD__MarkedList__setNotFillableBuffer(list: MarkedListHandle, index: usize, buf: JsArrayBuffer);
    fn SCD__MarkedList__getShape(list: MarkedListHandle, index: usize): ShapeHandle;
    fn SCD__MarkedList__pushShape(list: MarkedListHandle, shape: ShapeHandle);
    fn SCD__MarkedList__getString(list: MarkedListHandle, index: usize): JsString;
    fn SCD__MarkedList__pushString(list: MarkedListHandle, s: JsString);
    fn SCD__MarkedList__setString(list: MarkedListHandle, index: usize, s: JsString);
    fn SCD__MarkedList__getBuffer(list: MarkedListHandle, index: usize): JsArrayBuffer;
    fn SCD__MarkedList__setBuffer(list: MarkedListHandle, index: usize, buf: JsArrayBuffer);

    fn SCD__MarkedValues__create(heap: JsHeap): MarkedValuesHandle;
    fn SCD__MarkedValues__destroy(list: MarkedValuesHandle);
    fn SCD__MarkedValues__len(list: MarkedValuesHandle): usize;
    fn SCD__MarkedValues__get(list: MarkedValuesHandle, index: usize): JsLocal;
    fn SCD__MarkedValues__push(list: MarkedValuesHandle, val: JsLocal);
    fn SCD__MarkedValues__tryPush(list: MarkedValuesHandle, val: JsLocal): u8;
    fn SCD__MarkedValues__truncate(list: MarkedValuesHandle, new_len: usize);

    // ── Fresh / Fillable casts ──
    fn SCD__Fresh__fromFinalObject(obj: JsFinalObject): FreshObjectHandle;
    fn SCD__Fresh__fromArray(arr: JsArray): FreshObjectHandle;
    fn SCD__Fresh__fromMap(map: JsMap): FreshObjectHandle;
    fn SCD__Fresh__fromSet(set: JsSet): FreshObjectHandle;
    fn SCD__Fresh__fromView(view: JsArrayBufferView): FreshObjectHandle;
    fn SCD__Fresh__asFinalObject(fresh: FreshObjectHandle): JsFinalObject;
    fn SCD__Fresh__asArray(fresh: FreshObjectHandle): JsArray;
    fn SCD__Fresh__asMap(fresh: FreshObjectHandle): JsMap;
    fn SCD__Fresh__asSet(fresh: FreshObjectHandle): JsSet;
    fn SCD__Fresh__asFillable(fresh: FreshObjectHandle): FillableHandle;
    fn SCD__Fresh__asValue(fresh: FreshObjectHandle): JsLocal;
    fn SCD__FinalObject__asFillable(obj: JsFinalObject): FillableHandle;
}

/// Generic RAII growable buffer backed by `SCD__allocBytes`/`SCD__freeBytes`.
pub struct GrowBuf<T> {
    ptr: [*]T!? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): GrowBuf<T> { return GrowBuf<T>{}; }

    fn ensureCapacity(*_, needed: usize)!DeserError {
        if (needed <= _.cap_val) return;
        let nc: usize = _.cap_val * 2;
        if (nc < 16) nc = 16;
        if (nc < needed) nc = needed;
        const raw = unsafe { SCD__allocBytes(nc * @sizeOf(T), @alignOf(T)) };
        if (raw == null) return error.OutOfMemory;
        const new_ptr: [*]T! = unsafe { @ptrCast(@alignCast(raw.?)) };
        if (_.ptr != null && _.len_val > 0) unsafe { @memcpy(new_ptr[0.._.len_val], (_.ptr.?)[0.._.len_val]); }
        if (_.ptr != null && _.cap_val > 0) {
            const old_raw: [*]u8! = unsafe { @ptrCast(_.ptr.?) };
            unsafe { SCD__freeBytes(old_raw, _.cap_val * @sizeOf(T), @alignOf(T)); }
        }
        _.ptr = new_ptr;
        _.cap_val = nc;
    }

    fn push(*_, item: T)!DeserError {
        _.ensureCapacity(_.len_val + 1)?;
        let p = _.ptr.?;
        unsafe { p[_.len_val] = item; }
        _.len_val += 1;
    }

    fn extend(*_, items: []const T)!DeserError {
        if (items.len == 0) return;
        _.ensureCapacity(_.len_val + items.len)?;
        let p = _.ptr.?;
        unsafe { @memcpy(p[_.len_val.._.len_val + items.len], items); }
        _.len_val += items.len;
    }

    fn pop(*_): T? {
        if (_.len_val == 0 || _.ptr == null) return null;
        _.len_val -= 1;
        return unsafe { (_.ptr.?)[_.len_val] };
    }

    fn get(idx: usize): T? {
        if (idx >= _.len_val || _.ptr == null) return null;
        return unsafe { (_.ptr.?)[idx] };
    }

    fn at(idx: usize): T { return unsafe { (_.ptr.?)[idx] }; }
    fn set(*_, idx: usize, item: T) { let p = _.ptr.?; unsafe { p[idx] = item; } }
    fn clear(*_) { _.len_val = 0; }

    fn sliceFrom(start: usize): []const T {
        if (_.ptr == null || start >= _.len_val) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { (_.ptr.?)[start.._.len_val] };
    }

    fn subslice(start: usize, count: usize): []const T {
        if (_.ptr == null || count == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { (_.ptr.?)[start..start + count] };
    }

    fn free(*_) {
        if (_.ptr != null && _.cap_val > 0) {
            const old_raw: [*]u8! = unsafe { @ptrCast(_.ptr.?) };
            unsafe { SCD__freeBytes(old_raw, _.cap_val * @sizeOf(T), @alignOf(T)); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.free(); }
}

/// Port lookup callback pair.
pub struct Ports {
    ctx: OpaquePtr = null,
    port_at: PortAtFn? = null,
    static fn none(): Ports { return Ports{ ctx: null, port_at: null }; }
    fn get(index: usize): JsLocal? {
        if (cb := _.port_at) {
            let found = false;
            const val = unsafe { cb(_.ctx, index, &found) };
            if (found) return val;
        }
        return null;
    }
}

/// What comes with the bytes of a `Message`.
pub struct Envelope {
    attached: msg.Attached,
    ports: Ports,
    static fn init(attached: msg.Attached, ports: Ports): Envelope { return Envelope{ attached: attached, ports: ports }; }
}

/// Entry in `Scratch.strings` pointing into `CopiedNames`.
pub struct Pooled {
    start: usize = 0,
    header: u32 = 0,
    static fn noNameYet(): Pooled { return Pooled{ start: 0, header: 0 }; }
}

/// Contiguous byte buffer of copied property names with their 4-byte headers.
pub struct CopiedNames {
    ptr: [*]u8!? = null,
    cap_val: usize = 0,
    length: usize = 0,

    static fn init(): CopiedNames { return CopiedNames{}; }

    fn push(*_, first: u128, characters: fmt.RacyBytes): Pooled!DeserError {
        const start = _.length + 4;
        const header: u32 = @truncate(first);
        if (characters.len() <= 12 && _.ptr != null && _.length + 16 <= _.cap_val) {
            let dst = _.ptr.?;
            const le: [16]u8 = @bitCast(std.mem.nativeToLittle(u128, first));
            unsafe { @memcpy(dst[_.length.._.length + 16], le[0..16]); }
        } else {
            _.pushAny(header, characters)?;
        }
        _.length = start + characters.len();
        return Pooled{ start: start, header: header };
    }

    fn pushAny(*_, header: u32, characters: fmt.RacyBytes)!DeserError {
        const start = _.length + 4;
        const needed = start + characters.len() + 16;
        if (_.cap_val < needed) {
            let extra = needed;
            if (extra < 128) extra = 128;
            if (extra > 4096) extra = 4096;
            const new_cap = needed + extra;
            const new_ptr = unsafe { SCD__allocBytes(new_cap, 1) };
            if (new_ptr == null) return error.OutOfMemory;
            let dst = new_ptr.?;
            if (_.ptr != null && _.length > 0) unsafe { @memcpy(dst[0.._.length], (_.ptr.?)[0.._.length]); }
            if (_.ptr != null && _.cap_val > 0) unsafe { SCD__freeBytes(_.ptr, _.cap_val, 1); }
            _.ptr = new_ptr;
            _.cap_val = new_cap;
        }
        let dst = _.ptr.?;
        const hdr_bytes: [4]u8 = @bitCast(std.mem.nativeToLittle(u32, header));
        unsafe { @memcpy(dst[_.length..start], hdr_bytes[0..4]); }
        const chars = characters.slice();
        if (chars.len > 0) unsafe { @memcpy(dst[start..start + chars.len], chars); }
    }

    fn text(p: Pooled): fmt.Text {
        const blen = fmt.byteLength(p.header);
        const enc = fmt.encodingInHeader(p.header);
        if (_.ptr == null || blen == 0) return fmt.Text.init("", enc);
        return fmt.Text.init(unsafe { (_.ptr.?)[p.start..p.start + blen] }, enc);
    }

    fn free(*_) {
        if (_.ptr != null && _.cap_val > 0) unsafe { SCD__freeBytes(_.ptr, _.cap_val, 1); }
        _.ptr = null;
        _.cap_val = 0;
        _.length = 0;
    }

    ~init() { _.free(); }
}

pub enum Collection: u8 { set = 0, map = 1 }

pub struct Pending {
    names: u32 = 0,
    values: u32 = 0,
    static fn none(): Pending { return Pending{ names: 0xFFFF_FFFF, values: 0 }; }
    fn isNone(): bool { return _.names == 0xFFFF_FFFF; }
}

pub struct Prediction { list: u32 = 0, values: u32 = 0 }
pub struct SlotExpect { shape: u32, slot: u32 }
pub struct EntryExpect { start: u32, collection: Collection }

pub union(enum) Expects {
    element: u32,
    dense_element: u32,
    pending_property: Pending,
    predicted_property: Prediction,
    property: u32,
    slot: SlotExpect,
    entry: EntryExpect,
}

pub struct Frame { object: u32, expects: Expects }
pub struct NewShape { start_of_names: u32, count: u32, shape: u32 }
pub struct NameList { start: u32, count: u32, shape: u32, has_previous: bool, previous: u32 }
pub struct LateLength { object: u32, length: u32 }

/// The names of the objects seen so far, indexed by hash and by first property name.
pub struct NameLists {
    by_hash: [128]u64 = [0; 128],
    by_first_name: [64]u64 = [0; 64],
    base: u64 = 1,
    lists: GrowBuf<NameList> = GrowBuf<NameList>.init(),
    names: GrowBuf<u32> = GrowBuf<u32>.init(),

    static fn init(): NameLists { return NameLists{}; }
    fn namesOf(list: NameList): []const u32 { return _.names.subslice(list.start, list.count); }

    static fn slotFor(names: []const u32): usize {
        let sum: u64 = 0;
        for (name of names) sum = ((sum << 5) | (sum >> 59)) ^ @as(u64, name + 1);
        return tbl.Hash.ofNumber(sum).slotAmong(128);
    }

    fn find(names: []const u32): u32? {
        if (_.lists.len_val == 0) return null;
        const entry = _.by_hash[NameLists.slotFor(names)];
        if (entry < _.base) return null;
        const list = _.lists.at(@intCast(entry - _.base));
        const cand = _.namesOf(list);
        if (cand.len != names.len) return null;
        let i: usize = 0;
        while (i < cand.len) : (i += 1) { if (cand[i] != names[i]) return null; }
        return list.shape;
    }

    fn startingWith(name: u32): u32? {
        const entry = _.by_first_name[@as(usize, name) % 64];
        if (entry < _.base) return null;
        return @as(u32, @intCast(entry - _.base));
    }

    fn alternativeTo(list_idx: u32, count: usize, next: u32?): u32? {
        const base_list = _.lists.at(list_idx);
        const base_names = _.namesOf(base_list);
        let has_cand = base_list.has_previous;
        let cand_idx = base_list.previous;
        let tries: usize = 0;
        while (has_cand && tries < 4) : (tries += 1) {
            const other_list = _.lists.at(cand_idx);
            const other = _.namesOf(other_list);
            let next_matches = false;
            if (nv := next) { next_matches = count < other.len && other[count] == nv; } else { next_matches = count >= other.len; }
            if (next_matches && other.len >= count) {
                let prefix_ok = true;
                let i: usize = 0;
                while (i < count) : (i += 1) { if (other[i] != base_names[i]) { prefix_ok = false; break; } }
                if (prefix_ok) return cand_idx;
            }
            has_cand = other_list.has_previous;
            cand_idx = other_list.previous;
        }
        return null;
    }

    fn push(*_, names: []const u32, shape: u32)!DeserError {
        if (names.len == 0) return;
        const number: u64 = _.base + @as(u64, _.lists.len_val);
        const first = names[0];
        let has_prev = false;
        let prev_val: u32 = 0;
        if (pv := _.startingWith(first)) { has_prev = true; prev_val = pv; }
        _.lists.push(NameList{
            start: @as(u32, @intCast(_.names.len_val)),
            count: @as(u32, @intCast(names.len)),
            shape: shape,
            has_previous: has_prev,
            previous: prev_val,
        })?;
        _.names.extend(names)?;
        _.by_hash[NameLists.slotFor(names)] = number;
        _.by_first_name[@as(usize, first) % 64] = number;
    }

    fn clear(*_) { _.base += @as(u64, _.lists.len_val); _.lists.clear(); _.names.clear(); }

    fn free(*_) {
        _.lists.free();
        _.names.free();
        let i: usize = 0;
        while (i < 128) : (i += 1) _.by_hash[i] = 0;
        let j: usize = 0;
        while (j < 64) : (j += 1) _.by_first_name[j] = 0;
        _.base = 1;
    }

    ~init() { _.free(); }
}

/// Reusable scratch state across deserialization calls, with deterministic `~init()` cleanup.
pub struct Scratch {
    strings: GrowBuf<Pooled> = GrowBuf<Pooled>.init(),
    copied_names: CopiedNames = CopiedNames.init(),
    identifiers: GrowBuf<IdentifierHandle> = GrowBuf<IdentifierHandle>.init(),
    frames: GrowBuf<Frame> = GrowBuf<Frame>.init(),
    names: GrowBuf<u32> = GrowBuf<u32>.init(),
    name_lists: NameLists = NameLists.init(),
    new_shapes: GrowBuf<NewShape> = GrowBuf<NewShape>.init(),
    absent_buffers: GrowBuf<u32> = GrowBuf<u32>.init(),
    late_lengths: GrowBuf<LateLength> = GrowBuf<LateLength>.init(),

    static fn init(): Scratch { return Scratch{}; }

    fn clearIdentifiers(*_) {
        let i: usize = 0;
        while (i < _.identifiers.len_val) : (i += 1) {
            const h = _.identifiers.at(i);
            if (h != null) { unsafe { SCD__Identifier__destroy(h); } _.identifiers.set(i, null); }
        }
        _.identifiers.clear();
    }

    fn ensureIdentifiersLen(*_, count: usize)!DeserError {
        if (count <= _.identifiers.len_val) return;
        _.identifiers.ensureCapacity(count)?;
        while (_.identifiers.len_val < count) _.identifiers.push(null)?;
    }

    fn reverseFramesFrom(*_, start: usize) {
        if (_.frames.ptr == null || start >= _.frames.len_val) return;
        let lo = start;
        let hi = _.frames.len_val - 1;
        while (lo < hi) {
            const tmp = _.frames.at(lo);
            _.frames.set(lo, _.frames.at(hi));
            _.frames.set(hi, tmp);
            lo += 1;
            hi -= 1;
        }
    }

    fn hasAbsentBuffer(target: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.absent_buffers.len_val;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const v = _.absent_buffers.at(mid);
            if (v == target) return true;
            if (v < target) { lo = mid + 1; } else { hi = mid; }
        }
        return false;
    }

    fn finish(*_, input_length: usize) {
        if (input_length > MAX_KEPT_INPUT) { _.free(); return; }
        _.strings.clear();
        _.copied_names.length = 0;
        _.clearIdentifiers();
        _.frames.clear();
        _.names.clear();
        _.name_lists.clear();
        _.new_shapes.clear();
        _.absent_buffers.clear();
        _.late_lengths.clear();
    }

    fn free(*_) {
        _.strings.free();
        _.copied_names.free();
        _.clearIdentifiers();
        _.identifiers.free();
        _.frames.free();
        _.names.free();
        _.name_lists.free();
        _.new_shapes.free();
        _.absent_buffers.free();
        _.late_lengths.free();
    }

    ~init() { _.free(); }
}

/// Tracks unreported native memory of short strings for GC accounting.
pub struct UnreportedMemory {
    bytes: usize = 0,
    static fn init(): UnreportedMemory { return UnreportedMemory{ bytes: 0 }; }

    fn copy(*_, heap: JsHeap, text: fmt.RacyText): JsString!DeserError {
        const blen = text.bytes.len();
        if (blen > LONG_STRING) {
            checkErr(unsafe { SCD__JsHeap__checkBeforeAllocating(heap) })?;
        } else if (blen > 1) {
            _.bytes += WTF_STRING_IMPL_SIZE + blen;
            if (_.bytes > UNREPORTED_MEMORY_MAX) _.report(heap)?;
        }
        let out_err: u8 = 0;
        const sl = text.bytes.slice();
        const s = unsafe { SCD__JsHeap__copyText(heap, rawU8Ptr(sl), sl.len, @intFromEnum(text.encoding), &out_err) };
        checkErr(out_err)?;
        return s;
    }

    fn report(*_, heap: JsHeap)!DeserError {
        const reported = _.bytes;
        _.bytes = 0;
        unsafe { SCD__JsHeap__reportExtraMemory(heap, SCD__JsLocal__undefined(), reported); }
        checkErr(unsafe { SCD__JsHeap__checkBeforeAllocating(heap) })?;
    }
}

/// RAII guard for GC-rooted MarkedLists and MarkedValues during deserialization.
pub struct Rooted {
    objects: MarkedListHandle = null,
    values: MarkedValuesHandle = null,
    pooled: MarkedListHandle = null,
    shapes: MarkedListHandle = null,
    texts: MarkedListHandle = null,
    transferred: MarkedListHandle = null,

    static fn create(heap: JsHeap): Rooted {
        return Rooted{
            objects: unsafe { SCD__MarkedList__create(heap) },
            values: unsafe { SCD__MarkedValues__create(heap) },
            pooled: unsafe { SCD__MarkedList__create(heap) },
            shapes: unsafe { SCD__MarkedList__create(heap) },
            texts: unsafe { SCD__MarkedList__create(heap) },
            transferred: unsafe { SCD__MarkedList__create(heap) },
        };
    }

    fn destroy(*_) {
        if (_.transferred != null) { unsafe { SCD__MarkedList__destroy(_.transferred); } _.transferred = null; }
        if (_.texts != null) { unsafe { SCD__MarkedList__destroy(_.texts); } _.texts = null; }
        if (_.shapes != null) { unsafe { SCD__MarkedList__destroy(_.shapes); } _.shapes = null; }
        if (_.pooled != null) { unsafe { SCD__MarkedList__destroy(_.pooled); } _.pooled = null; }
        if (_.values != null) { unsafe { SCD__MarkedValues__destroy(_.values); } _.values = null; }
        if (_.objects != null) { unsafe { SCD__MarkedList__destroy(_.objects); } _.objects = null; }
    }

    ~init() { _.destroy(); }
}

/// RAII guard for `DictionaryNamesHandle`.
struct DictionaryGuard {
    raw: DictionaryNamesHandle = null,

    static fn tryNew(count: usize): DictionaryGuard? {
        const h = unsafe { SCD__DictionaryNames__tryNew(count) };
        if (h == null) return null;
        return DictionaryGuard{ raw: h };
    }

    fn tryAdd(*_, heap: JsHeap, text: fmt.Text): bool {
        if (text.encoding == fmt.TextEncoding.Latin1) {
            return unsafe { SCD__DictionaryNames__tryAddLatin1(_.raw, heap, rawU8Ptr(text.bytes), text.bytes.len) };
        }
        let room = fmt.AlignedU16.init();
        const u16s = text.utf16In(&room);
        return unsafe { SCD__DictionaryNames__tryAddUtf16(_.raw, heap, rawU16Ptr(u16s), u16s.len) };
    }

    fn createObject(*_, heap: JsHeap, values: MarkedValuesHandle, start: usize): JsFinalObject {
        return unsafe { SCD__DictionaryNames__createObject(_.raw, heap, values, start) };
    }

    fn intoShape(*_, heap: JsHeap): ShapeHandle {
        const h = _.raw;
        _.raw = null;
        return unsafe { SCD__DictionaryNames__intoShape(h, heap) };
    }

    ~init() {
        if (_.raw != null) { unsafe { SCD__DictionaryNames__destroy(_.raw); } _.raw = null; }
    }
}

pub enum Attempts: u8 { none = 0, one = 1, two = 2 }
struct OpenObjectResult { number: u32, pending: Pending }
struct ObjectWithShapeResult { object: JsFinalObject, shape: ShapeHandle }
struct FlatObjectResult { matched: bool, value: JsLocal }
struct StorageSelection { kind: u8, sample: JsLocal }

fn poll(heap: JsHeap, step: u32)!DeserError {
    if (step % STEPS_PER_POLL == STEPS_PER_POLL - 1) checkErr(unsafe { SCD__JsHeap__checkTermination(heap) })?;
}

fn checkHeapAlloc(heap: JsHeap)!DeserError { checkErr(unsafe { SCD__JsHeap__checkBeforeAllocating(heap) })?; }
fn purposeHasBlobs(purpose: msg.Purpose): bool { return purpose != msg.Purpose.wire; }

fn viewElementSize(kind: fmt.ViewType): u64 {
    return switch (kind) {
        .DataView, .Int8Array, .Uint8Array, .Uint8ClampedArray => @as(u64, 1),
        .Int16Array, .Uint16Array, .Float16Array => @as(u64, 2),
        .Int32Array, .Uint32Array, .Float32Array => @as(u64, 4),
        .Float64Array, .BigInt64Array, .BigUint64Array => @as(u64, 8),
    };
}

/// Deserializes a standalone wire-format byte buffer (`version:u32 Value`).
pub fn readBytes(heap: JsHeap, bytes: fmt.RacyBytes, purpose: msg.Purpose): JsLocal!DeserError {
    let input = fmt.Reader.init(bytes);
    const version = input.readU32() catch |e| return mapMsgFailure(e);
    if (version > fmt.VERSION) return error.Invalid;
    let ahead = input;
    const first_tag = ahead.readU8() catch |e| return mapMsgFailure(e);
    if (first_tag >= fmt.Tag.UNDEFINED && first_tag <= fmt.Tag.DOUBLE) {
        return input.immediate() catch |e| return mapMsgFailure(e);
    }
    if (first_tag == fmt.Tag.STRING) {
        const sh = ahead.stringHeader() catch |e| return mapMsgFailure(e);
        switch (sh) {
            .inline_header hdr => {
                let mem = UnreportedMemory.init();
                const txt = ahead.readText(hdr) catch |e| return mapMsgFailure(e);
                const s = mem.copy(heap, txt)?;
                return unsafe { SCD__JsString__asValue(s) };
            },
            else => {},
        }
    }
    let empty_env = Envelope.init(msg.Attached{}, Ports.none());
    return readInternal(heap, "", input, version, purposeHasBlobs(purpose), false, move empty_env);
}

/// Deserializes an in-process `Message` with fast paths for immediates, short strings,
/// attached text, empty objects, packed arrays, and flat objects.
pub fn readMessage(heap: JsHeap, bytes: []const u8, move envelope: Envelope): JsLocal!DeserError {
    let env = move envelope;
    let input = fmt.Reader.init(fmt.RacyBytes.fromSlice(bytes));
    let ahead = input;
    const first_tag = ahead.readU8() catch |e| return mapMsgFailure(e);
    if (first_tag >= fmt.Tag.UNDEFINED && first_tag <= fmt.Tag.DOUBLE) {
        return input.immediate() catch |e| return mapMsgFailure(e);
    }
    if (first_tag == fmt.Tag.LATIN1 || first_tag == fmt.Tag.UTF16) {
        let mem = UnreportedMemory.init();
        const txt = ahead.shortText(first_tag) catch |e| return mapMsgFailure(e);
        const s = mem.copy(heap, txt)?;
        return unsafe { SCD__JsString__asValue(s) };
    }
    if (first_tag == fmt.Tag.ATTACHED_TEXT) {
        const idx = ahead.readU32() catch |e| return mapMsgFailure(e);
        const shared = env.attached.takeString(idx) catch |e| return mapMsgFailure(e);
        return unsafe { SCD__JsString__asValue(SCD__JsHeap__adoptSharedString(heap, shared)) };
    }
    if (first_tag == fmt.Tag.OBJECT && ahead.isAtTerminator()) {
        checkHeapAlloc(heap)?;
        return unsafe { SCD__JsFinalObject__asValue(SCD__JsHeap__createObjectWithRoomFor(heap, 0)) };
    }
    if (first_tag >= fmt.Tag.INT32_ARRAY && first_tag <= fmt.Tag.IMMEDIATE_ARRAY) {
        checkHeapAlloc(heap)?;
        const arr = readPackedArray(heap, &input)?;
        return unsafe { SCD__JsArray__asValue(arr) };
    }
    if (first_tag == fmt.Tag.FLAT_OBJECT) {
        const flat = readFlatObject(heap, bytes)?;
        if (flat.matched) return flat.value;
    }
    return readInternal(heap, bytes, input, fmt.VERSION, true, true, move env);
}

/// Fast path for `FLAT_OBJECT` when an object already has a matching cached shape.
fn readFlatObject(heap: JsHeap, bytes: []const u8): FlatObjectResult!DeserError {
    const undef = unsafe { SCD__JsLocal__undefined() };
    if (bytes.len < 2) return FlatObjectResult{ matched: false, value: undef };
    const count: usize = bytes[1];
    const shape_res = existingShapeFromBytes(heap, count, bytes[2..bytes.len]);
    if (shape_res.shape == null) return FlatObjectResult{ matched: false, value: undef };
    let input = fmt.Reader.init(fmt.RacyBytes.fromSlice(shape_res.rest));
    let mem = UnreportedMemory.init();
    checkHeapAlloc(heap)?;
    const object = unsafe { SCD__Shape__createBlankObject(shape_res.shape, heap) };
    let slot: u32 = 0;
    while (@as(usize, slot) < count) : (slot += 1) {
        let ahead = input;
        const t = ahead.readU8() catch |e| return mapMsgFailure(e);
        let val: JsLocal = undef;
        if (t == fmt.Tag.LATIN1 || t == fmt.Tag.UTF16) {
            const text = ahead.shortText(t) catch |e| return mapMsgFailure(e);
            input = ahead;
            const s = mem.copy(heap, text)?;
            val = unsafe { SCD__JsString__asValue(s) };
        } else {
            val = input.immediate() catch |e| return mapMsgFailure(e);
        }
        unsafe { SCD__Object__inlineSlotsSet(object, heap, slot, val); }
    }
    return FlatObjectResult{ matched: true, value: unsafe { SCD__JsFinalObject__asValue(object) } };
}

fn readInternal(
    heap: JsHeap, message: []const u8, input: fmt.Reader, version: u32,
    has_blobs: bool, has_envelope: bool, move envelope: Envelope,
): JsLocal!DeserError {
    const length = input.rest.len();
    let scratch = Scratch.init();
    let mem = UnreportedMemory.init();
    let rooted = Rooted.create(heap);
    let deser = Deserializer{
        heap: heap, message: message, input: input, version: version,
        depth: 0, suspend_at_depth: MAX_NESTED_CALLS,
        index_width: 1, index_mask: 0xFF, object_index_width: 1, object_index_mask: 0xFF,
        recent_dictionaries: [0, 0, 0, 0], created_early: 0,
        max_unchecked_values: MAX_PENDING_VALUES, element_budget: FREE_ELEMENTS + length * 2,
        has_blobs: has_blobs, has_envelope: has_envelope, envelope: move envelope,
        objects: rooted.objects, values: rooted.values, pooled: rooted.pooled,
        shapes: rooted.shapes, texts: rooted.texts, transferred: rooted.transferred,
        memory_of_strings: &mem, scratch: &scratch,
    };
    const res = deser.run();
    scratch.finish(length);
    return res;
}

/// Core stateful structured-clone deserializer.
pub struct Deserializer {
    heap: JsHeap,
    message: []const u8,
    input: fmt.Reader,
    version: u32,
    depth: u32,
    suspend_at_depth: u32,
    index_width: u32,
    index_mask: u32,
    object_index_width: u32,
    object_index_mask: u32,
    recent_dictionaries: [4]u32,
    created_early: u32,
    max_unchecked_values: usize,
    element_budget: usize,
    has_blobs: bool,
    has_envelope: bool,
    envelope: Envelope,
    objects: MarkedListHandle,
    values: MarkedValuesHandle,
    pooled: MarkedListHandle,
    shapes: MarkedListHandle,
    texts: MarkedListHandle,
    transferred: MarkedListHandle,
    memory_of_strings: *UnreportedMemory!,
    scratch: *Scratch!,

    // ── Reader convenience wrappers (map `msg.Failure` -> `DeserError`) ──
    fn rU8(*_): u8!DeserError { return _.input.readU8() catch |e| return mapMsgFailure(e); }
    fn rU32(*_): u32!DeserError { return _.input.readU32() catch |e| return mapMsgFailure(e); }
    fn rU64(*_): u64!DeserError { return _.input.readU64() catch |e| return mapMsgFailure(e); }
    fn rF64(*_): f64!DeserError { return _.input.readF64() catch |e| return mapMsgFailure(e); }
    fn rSkip(*_, n: usize)!DeserError { _.input.skip(n) catch |e| return mapMsgFailure(e); }
    fn rTake(*_, n: u64): fmt.RacyBytes!DeserError { return _.input.take(n) catch |e| return mapMsgFailure(e); }
    fn rCounted(*_): fmt.RacyBytes!DeserError { return _.input.counted() catch |e| return mapMsgFailure(e); }

    fn run(*_): JsLocal!DeserError {
        const res = _.value(Attempts.one) catch |e| {
            if (e == error.Suspended) {
                const resumed = _.resumeLoop()?;
                return _.finishLateLengths(resumed);
            }
            return e;
        };
        return _.finishLateLengths(res);
    }

    fn finishLateLengths(*_, result: JsLocal): JsLocal {
        let i: usize = 0;
        while (i < _.scratch.late_lengths.len_val) : (i += 1) {
            const item = _.scratch.late_lengths.at(i);
            const arr = unsafe { SCD__Fresh__asArray(_.made(item.object)) };
            unsafe { SCD__JsArray__lengthenWithHoles(arr, _.heap, item.length); }
        }
        return result;
    }

    fn resumeLoop(*_): JsLocal!DeserError {
        let has_val = false;
        let last_val: JsLocal = unsafe { SCD__JsLocal__undefined() };
        let in_order: usize = 0;
        while (true) {
            _.scratch.reverseFramesFrom(in_order);
            if (frame := _.scratch.frames.pop()) {
                in_order = _.scratch.frames.len_val;
                _.suspend_at_depth = _.depth + MAX_NESTED_CALLS;
                const child_opt: JsLocal? = if (has_val) last_val else null;
                const res = _.members(frame, child_opt) catch |e| {
                    if (e == error.Suspended) {
                        has_val = false;
                        continue;
                    }
                    return e;
                };
                has_val = true;
                last_val = res;
            } else {
                break;
            }
        }
        if (has_val) return last_val;
        return error.Suspended;
    }

    /// `child` is what the frame expects. If `null`, the frame is new.
    fn members(*_, frame: Frame, child: JsLocal?): JsLocal!DeserError {
        const number = frame.object;
        switch (frame.expects) {
            .pending_property it => return _.propertiesAfter(child, number, it),
            .predicted_property it => {
                if (c := child) {
                    if (!_.isMade(number)) {
                        unsafe { SCD__MarkedValues__push(_.values, c); }
                        return _.predictedProperties(number, it);
                    }
                }
                return _.stopPredicting(number, it, child);
            },
            .entry it => {
                if (c := child) checkErr(unsafe { SCD__MarkedValues__tryPush(_.values, c) })?;
                return _.entries(number, it.start, it.collection);
            },
            .slot it => {
                const obj = unsafe { SCD__Fresh__asFinalObject(_.made(number)) };
                let advance: u32 = 0;
                if (c := child) {
                    unsafe { SCD__Object__inlineSlotsSet(obj, _.heap, it.slot, c); }
                    advance = 1;
                }
                return _.slots(obj, number, it.shape, it.slot + advance);
            },
            .element index => {
                const arr = unsafe { SCD__Fresh__asArray(_.made(number)) };
                if (c := child) checkErr(unsafe { SCD__JsArray__putElement(arr, _.heap, index, c) })?;
                return _.elements(arr, number);
            },
            .dense_element index => {
                const arr = unsafe { SCD__Fresh__asArray(_.made(number)) };
                let advance: u32 = 0;
                if (c := child) {
                    checkErr(unsafe { SCD__JsArray__putElement(arr, _.heap, index, c) })?;
                    advance = 1;
                }
                return _.denseElements(arr, number, index + advance);
            },
            .property name => {
                if (c := child) {
                    const obj = unsafe { SCD__Fresh__asFillable(_.made(number)) };
                    _.putProperty(obj, name, c)?;
                    return _.properties(number, Pending.none());
                }
                return error.Invalid;
            },
        }
    }

    fn descend(*_, expects: Expects): u32!DeserError {
        const obj_idx: u32 = @as(u32, @intCast(unsafe { SCD__MarkedList__len(_.objects) } - 1));
        _.depth += 1;
        if (_.depth == _.suspend_at_depth) {
            * = _.interrupt(error.Suspended, obj_idx, expects)?;
        }
        return obj_idx;
    }

    fn interrupt(*_, stop: DeserError, obj_idx: u32, expects: Expects): JsLocal!DeserError {
        _.scratch.frames.push(Frame{ object: obj_idx, expects: expects })?;
        if (stop == error.Absent) return error.Invalid;
        return stop;
    }

    fn closeValue(*_, val: JsLocal): JsLocal {
        _.depth -= 1;
        return val;
    }

    fn value(*_, attempts: Attempts): JsLocal!DeserError {
        if (pk := _.input.peek()) return _.valueWith(pk.tag, pk.payload, attempts);
        return _.valueCloseToTheEnd(attempts);
    }

    fn valueCloseToTheEnd(*_, attempts: Attempts): JsLocal!DeserError {
        const pk = _.input.peekLast() catch |e| return mapMsgFailure(e);
        return _.valueWith(pk.tag, pk.payload, attempts);
    }

    /// Dispatches a peeked tag + 8-byte payload.
    fn valueWith(*_, tag: u8, payload: u64, attempts: Attempts): JsLocal!DeserError {
        if (tag == fmt.Tag.STRING) return _.stringValue(payload, attempts);
        if (tag == fmt.Tag.OBJECT) {
            if (pidx := _.pooledIndex(payload)) {
                if (list := _.scratch.name_lists.startingWith(pidx)) {
                    const vals_len: u32 = @as(u32, @intCast(unsafe { SCD__MarkedValues__len(_.values) }));
                    return _.predictedProperties(null, Prediction{ list: list, values: vals_len });
                }
            }
            return _.object();
        }
        if (tag == fmt.Tag.ARRAY) return _.array(@as(u32, @truncate(payload)));
        if (tag == fmt.Tag.OBJECT_REFERENCE) return _.reference(@as(u32, @truncate(payload)));
        if (tag == fmt.Tag.MAP) return _.collection(Collection.map);
        if (tag == fmt.Tag.SET) return _.collection(Collection.set);
        if (tag == fmt.Tag.DATE) return _.date(@as(f64, @bitCast(payload)));
        if (tag == fmt.Tag.VIEW) return _.view();
        if (tag >= fmt.Tag.UNDEFINED && tag <= fmt.Tag.DOUBLE) return _.immediate(tag, payload);
        if (tag == fmt.Tag.SAME_TEXT) return _.sameText(@as(u32, @truncate(payload)));
        if (tag == fmt.Tag.ATTACHED_TEXT) return _.attachedText(@as(u32, @truncate(payload)));
        if (tag == fmt.Tag.OLD_SHAPE) return _.oldShape(@as(u32, @truncate(payload)));
        if (tag == fmt.Tag.ABSENT) {
            _.rSkip(1)?;
            return error.Absent;
        }
        if (_.isMessage()) {
            if (tag == fmt.Tag.LATIN1 || tag == fmt.Tag.UTF16) return _.shortString(tag, @as(u8, @truncate(payload)));
            if (tag == fmt.Tag.NEW_SHAPE || tag == fmt.Tag.FLAT_OBJECT) return _.newShape(@as(u8, @truncate(payload)));
            if (tag == fmt.Tag.DENSE_ARRAY) return _.denseArray(@as(u32, @truncate(payload)));
            if (tag == fmt.Tag.ALLOCATED_ARRAY) {
                const len32: u32 = @as(u32, @truncate(payload));
                _.element_budget += @as(usize, len32);
                return _.array(len32);
            }
            if (tag >= fmt.Tag.INT32_ARRAY && tag <= fmt.Tag.IMMEDIATE_ARRAY) return _.packedArray();
        }
        return _.leafValue(tag, attempts);
    }

    fn immediate(*_, tag: u8, payload: u64): JsLocal!DeserError {
        if (imm := fmt.decodeImmediate(tag, payload)) {
            _.rSkip(imm.length)?;
            return imm.value;
        }
        return error.Invalid;
    }

    fn isMessage(): bool { return _.has_envelope; }

    /// As `value`, for a loop that holds its own local copy of `input`.
    fn valueIn(*_, input: *fmt.Reader, attempts: Attempts): JsLocal!DeserError {
        if (val := input.tryImmediate()) return val;
        _.input = input.*;
        const res = _.value(attempts);
        input.* = _.input;
        return res;
    }

    fn leafValue(*_, tag: u8, attempts: Attempts): JsLocal!DeserError {
        checkHeapAlloc(_.heap)?;
        _.rSkip(1)?;
        return _.leaf(tag) catch |e| {
            if (e == error.NoString) return _.retry(attempts);
            return e;
        };
    }

    fn retry(*_, attempts: Attempts): JsLocal!DeserError {
        if (attempts == Attempts.two) return _.value(Attempts.one);
        let pk = fmt.PeekResult{ tag: 0, payload: 0 };
        if (p := _.input.peek()) {
            pk = p;
        } else {
            pk = _.input.peekLast() catch |e| return mapMsgFailure(e);
        }
        if (pk.tag == fmt.Tag.ARRAY || pk.tag == fmt.Tag.OBJECT || pk.tag == fmt.Tag.MAP || pk.tag == fmt.Tag.SET) {
            return _.valueWith(pk.tag, pk.payload, Attempts.none);
        }
        return error.Invalid;
    }

    fn checkBeforeContainer()!DeserError {
        if (_.depth > fmt.MAX_DEPTH) return error.StackOverflow;
        checkHeapAlloc(_.heap)?;
    }

    fn made(obj_idx: u32): FreshObjectHandle { return unsafe { SCD__MarkedList__getFresh(_.objects, obj_idx) }; }
    fn isMade(obj_idx: u32): bool { return unsafe { SCD__MarkedList__getFresh(_.objects, obj_idx) } != null; }

    // ── Objects ──

    fn object(*_): JsLocal!DeserError {
        _.rSkip(1)?;
        if (_.input.skipTerminator()) {
            _.checkBeforeContainer()?;
            const obj = unsafe { SCD__JsHeap__createObjectWithRoomFor(_.heap, 0) };
            unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromFinalObject(obj)); }
            return unsafe { SCD__JsFinalObject__asValue(obj) };
        }
        const opened = _.openObject()?;
        if (_.isAtIndexName()) {
            * = _.createEarly(opened.number);
            return _.properties(opened.number, Pending.none());
        }
        return _.properties(opened.number, opened.pending);
    }

    fn openObject(*_): OpenObjectResult!DeserError {
        _.checkBeforeContainer()?;
        unsafe { SCD__MarkedList__pushEmpty(_.objects); }
        const pending = Pending{
            names: @as(u32, @intCast(_.scratch.names.len_val)),
            values: @as(u32, @intCast(unsafe { SCD__MarkedValues__len(_.values) })),
        };
        const num = _.descend(Expects{ pending_property: pending })?;
        return OpenObjectResult{ number: num, pending: pending };
    }

    fn isAtIndexName(): bool {
        if (idx := _.peekPooledName(_.input)) {
            if (p := _.scratch.strings.get(idx)) return mayBeIndex(_.scratch.copied_names.text(p));
            return false;
        }
        if (first := _.input.rest.firstU128()) {
            const bytes: [16]u8 = @bitCast(std.mem.nativeToLittle(u128, first));
            const len_b = bytes[0];
            if (len_b >= 1 && len_b <= 10 && bytes[1] == 0 && bytes[2] == 0 && bytes[3] == 0x80) {
                if (bytes[4] >= '0' && bytes[4] <= '9') {
                    return mayBeIndex(fmt.Text.init(bytes[4..4 + @as(usize, len_b)], fmt.TextEncoding.Latin1));
                }
            }
        }
        return false;
    }

    /// Without a number, the object is new.
    fn predictedProperties(*_, number_opt: u32?, at_init: Prediction): JsLocal!DeserError {
        let at = at_init;
        let number: u32 = 0;
        if (n := number_opt) {
            number = n;
        } else {
            _.rSkip(1)?;
            const opened = _.openObject()?;
            number = opened.number;
        }
        while (true) {
            const list = _.scratch.name_lists.lists.at(at.list);
            const vals_len: u32 = @as(u32, @intCast(unsafe { SCD__MarkedValues__len(_.values) }));
            let left_start = list.start + (vals_len - at.values);
            const left_end = list.start + list.count;
            let input = _.input;
            while (left_start < left_end) {
                if (pk := _.peekPooledName(input)) {
                    if (pk != _.scratch.name_lists.names.at(left_start)) break;
                } else {
                    break;
                }
                left_start += 1;
                _.skipPooledName(&input);
                if (imm := input.tryImmediate()) {
                    unsafe { SCD__MarkedValues__push(_.values, imm); }
                    continue;
                }
                _.input = input;
                const val = _.value(Attempts.two) catch |stop| {
                    return _.interrupt(stop, number, Expects{ predicted_property: at });
                };
                if (_.created_early != 0 && _.isMade(number)) {
                    return _.stopPredicting(number, at, val);
                }
                unsafe { SCD__MarkedValues__push(_.values, val); }
                input = _.input;
            }
            const has_ended = (left_start >= left_end) && input.skipTerminator();
            _.input = input;
            if (has_ended) {
                const shape_idx = _.scratch.name_lists.lists.at(at.list).shape;
                const shape = unsafe { SCD__MarkedList__getShape(_.shapes, shape_idx) };
                const obj = unsafe { SCD__Shape__createObject(shape, _.heap, _.values, at.values) };
                unsafe { SCD__MarkedList__setFresh(_.objects, number, SCD__Fresh__fromFinalObject(obj)); }
                return _.closeValue(unsafe { SCD__JsFinalObject__asValue(obj) });
            }
            if (next_list := _.predictAgain(at)) {
                at.list = next_list;
            } else {
                break;
            }
        }
        return _.stopPredicting(number, at, null);
    }

    fn predictAgain(at: Prediction): u32? {
        const name = _.peekPooledName(_.input);
        if (name == null && !_.input.isAtTerminator()) return null;
        const count = unsafe { SCD__MarkedValues__len(_.values) } - @as(usize, at.values);
        if (count > fmt.MAX_NAMES_OF_SHAPE) return null;
        return _.scratch.name_lists.alternativeTo(at.list, count, name);
    }

    fn stopPredicting(*_, number: u32, at: Prediction, child: JsLocal?): JsLocal!DeserError {
        const extra: usize = if (child != null) 1 else 0;
        const count = unsafe { SCD__MarkedValues__len(_.values) } - @as(usize, at.values) + extra;
        const names_start: u32 = @as(u32, @intCast(_.scratch.names.len_val));
        const list = _.scratch.name_lists.lists.at(at.list);
        const list_names = _.scratch.name_lists.namesOf(list);
        _.scratch.names.extend(list_names[0..count])?;
        return _.propertiesAfter(child, number, Pending{ names: names_start, values: at.values });
    }

    fn properties(*_, number: u32, pending_init: Pending): JsLocal!DeserError {
        let pending = pending_init;
        let input = _.input;
        while (true) {
            const name_opt = _.nameIn(&input)?;
            if (name := name_opt) {
                if (!pending.isNone()) _.scratch.names.push(name)?;
                const val = _.valueIn(&input, Attempts.two) catch |stop| {
                    if (pending.isNone()) return _.interrupt(stop, number, Expects{ property: name });
                    return _.interrupt(stop, number, Expects{ pending_property: pending });
                };
                if (pending.isNone()) {
                    _.putProperty(unsafe { SCD__Fresh__asFillable(_.made(number)) }, name, val)?;
                } else if (_.hasStoppedWaiting(number, pending, val)?) {
                    pending = Pending.none();
                }
            } else {
                break;
            }
        }
        _.input = input;
        if (pending.isNone()) return _.closeValue(unsafe { SCD__Fresh__asValue(_.made(number)) });
        return _.closePending(number, pending);
    }

    fn propertiesAfter(*_, child: JsLocal?, number: u32, pending: Pending): JsLocal!DeserError {
        if (c := child) {
            if (_.hasStoppedWaiting(number, pending, c)?) return _.properties(number, Pending.none());
        }
        return _.properties(number, pending);
    }

    fn closePending(*_, number: u32, pending: Pending): JsLocal!DeserError {
        const names = _.scratch.names.sliceFrom(pending.names);
        let obj: JsFinalObject = null;
        if (shape_idx := _.scratch.name_lists.find(names)) {
            const shape = unsafe { SCD__MarkedList__getShape(_.shapes, shape_idx) };
            obj = if (shape != null) _.createObject(pending, shape) else _.createObjectWithNewNames(pending)?;
        } else {
            obj = _.createObjectWithNewNames(pending)?;
        }
        _.scratch.names.len_val = pending.names;
        unsafe { SCD__MarkedList__setFresh(_.objects, number, SCD__Fresh__fromFinalObject(obj)); }
        return _.closeValue(unsafe { SCD__JsFinalObject__asValue(obj) });
    }

    fn hasStoppedWaiting(*_, number: u32, pending: Pending, val: JsLocal): bool!DeserError {
        unsafe { SCD__MarkedValues__push(_.values, val); }
        if (unsafe { SCD__MarkedValues__len(_.values) } > _.max_unchecked_values) return _.stopWaiting(number, pending);
        return false;
    }

    fn stopWaiting(*_, number: u32, pending: Pending): bool!DeserError {
        const existing = unsafe { SCD__MarkedList__getFresh(_.objects, number) };
        let fillable: FillableHandle = null;
        if (existing != null) {
            _.created_early -= 1;
            if (_.created_early == 0) _.max_unchecked_values = MAX_PENDING_VALUES;
            fillable = unsafe { SCD__Fresh__asFillable(existing) };
        } else if (unsafe { SCD__MarkedValues__len(_.values) } > MAX_PENDING_VALUES) {
            fillable = _.createEarly(number);
        } else {
            return false;
        }
        _.putPendingProperties(fillable, pending)?;
        _.scratch.names.len_val = pending.names;
        return true;
    }

    fn createEarly(*_, number: usize): FillableHandle {
        const obj = unsafe { SCD__JsHeap__createObjectWithRoomFor(_.heap, 0) };
        unsafe { SCD__MarkedList__setFresh(_.objects, number, SCD__Fresh__fromFinalObject(obj)); }
        return unsafe { SCD__FinalObject__asFillable(obj) };
    }

    fn createObject(pending: Pending, shape: ShapeHandle): JsFinalObject {
        return unsafe { SCD__Shape__createObject(shape, _.heap, _.values, pending.values) };
    }

    fn createObjectWithNewNames(*_, pending: Pending): JsFinalObject!DeserError {
        const res = _.createObjectWithoutShape(pending)?;
        const names = _.scratch.names.sliceFrom(pending.names);
        if (res.shape != null && names.len > 0) {
            const shape_idx: u32 = @as(u32, @intCast(unsafe { SCD__MarkedList__len(_.shapes) }));
            _.scratch.name_lists.push(names, shape_idx)?;
            unsafe { SCD__MarkedList__pushShape(_.shapes, res.shape); }
        }
        return res.object;
    }

    fn createObjectWithoutShape(*_, pending: Pending): ObjectWithShapeResult!DeserError {
        const count = _.scratch.names.len_val - @as(usize, pending.names);
        let existing: ShapeHandle = null;
        if (count <= fmt.MAX_NAMES_OF_SHAPE) {
            existing = existingShapeFromPending(_.heap, _.scratch, pending.names);
        } else if (dict_opt := _.tryCreateDictionary(pending)) {
            let dict = move dict_opt;
            if (!_.isLikeRecentDictionary(pending)) {
                return ObjectWithShapeResult{ object: dict.createObject(_.heap, _.values, pending.values), shape: null };
            }
            existing = dict.intoShape(_.heap);
        }
        if (existing != null) {
            return ObjectWithShapeResult{ object: _.createObject(pending, existing), shape: existing };
        }
        let slot_count: usize = 0;
        for (n of _.scratch.names.sliceFrom(pending.names)) {
            if (!mayBeIndex(_.text(n))) slot_count += 1;
        }
        const obj = unsafe { SCD__JsHeap__createObjectWithRoomFor(_.heap, slot_count) };
        _.putPendingProperties(unsafe { SCD__FinalObject__asFillable(obj) }, pending)?;
        return ObjectWithShapeResult{ object: obj, shape: shapeWith(obj, count) };
    }

    fn tryCreateDictionary(pending: Pending): DictionaryGuard? {
        const names = _.scratch.names.sliceFrom(pending.names);
        if (names.len == 0 || mayBeIndex(_.text(names[0]))) return null;
        if (g := DictionaryGuard.tryNew(names.len)) {
            let dict = move g;
            for (n of names) {
                const txt = _.text(n);
                if (txt.bytes.len > MAX_SHORT_NAME || !dict.tryAdd(_.heap, txt)) return null;
            }
            return dict;
        }
        return null;
    }

    fn isLikeRecentDictionary(*_, pending: Pending): bool {
        let hash: u32 = 0;
        for (n of _.scratch.names.sliceFrom(pending.names)) {
            hash = (((hash << 5) | (hash >> 27)) ^ n) *% 0x9E37_79B9;
        }
        const is_recent = _.recent_dictionaries[0] == hash || _.recent_dictionaries[1] == hash || _.recent_dictionaries[2] == hash || _.recent_dictionaries[3] == hash;
        _.recent_dictionaries[3] = _.recent_dictionaries[2];
        _.recent_dictionaries[2] = _.recent_dictionaries[1];
        _.recent_dictionaries[1] = _.recent_dictionaries[0];
        _.recent_dictionaries[0] = hash;
        return is_recent;
    }

    fn putPendingProperties(*_, obj: FillableHandle, pending: Pending)!DeserError {
        const vals_len = unsafe { SCD__MarkedValues__len(_.values) };
        let vi: usize = pending.values;
        let ni: usize = pending.names;
        while (vi < vals_len) : (vi += 1) {
            const val = unsafe { SCD__MarkedValues__get(_.values, vi) };
            _.putProperty(obj, _.scratch.names.at(ni), val)?;
            ni += 1;
        }
        unsafe { SCD__MarkedValues__truncate(_.values, pending.values); }
    }

    fn putProperty(*_, obj: FillableHandle, name: u32, val: JsLocal)!DeserError {
        checkHeapAlloc(_.heap)?;
        if (cached := _.scratch.identifiers.get(name)) {
            if (cached != null) {
                checkErr(unsafe { SCD__Fillable__putByIdentifier(obj, _.heap, cached, val) })?;
                return;
            }
        }
        return _.putPropertyWithoutIdentifier(obj, name, val);
    }

    fn putPropertyWithoutIdentifier(*_, obj: FillableHandle, name: u32, val: JsLocal)!DeserError {
        const txt = _.text(name);
        if (txt.bytes.len > MAX_SHORT_NAME) {
            const str_name = _.pooledString(name)?;
            checkErr(unsafe { SCD__Fillable__putNamedBy(obj, _.heap, str_name, val) })?;
            return;
        }
        const is_idx = mayBeIndex(txt);
        if (txt.encoding == fmt.TextEncoding.Latin1) {
            const p = rawU8Ptr(txt.bytes);
            if (is_idx) {
                checkErr(unsafe { SCD__Fillable__putLatin1(obj, _.heap, p, txt.bytes.len, val) })?;
                return;
            }
            const ident = unsafe { SCD__Identifier__newLatin1(_.heap, p, txt.bytes.len) };
            _.scratch.ensureIdentifiersLen(_.scratch.strings.len_val)?;
            _.scratch.identifiers.set(name, ident);
            checkErr(unsafe { SCD__Fillable__putByIdentifier(obj, _.heap, ident, val) })?;
            return;
        }
        let room = fmt.AlignedU16.init();
        const u16s = txt.utf16In(&room);
        const p = rawU16Ptr(u16s);
        if (is_idx) {
            checkErr(unsafe { SCD__Fillable__putUtf16(obj, _.heap, p, u16s.len, val) })?;
            return;
        }
        const ident = unsafe { SCD__Identifier__newUtf16(_.heap, p, u16s.len) };
        _.scratch.ensureIdentifiersLen(_.scratch.strings.len_val)?;
        _.scratch.identifiers.set(name, ident);
        checkErr(unsafe { SCD__Fillable__putByIdentifier(obj, _.heap, ident, val) })?;
    }

    fn newShape(*_, count: u8): JsLocal!DeserError {
        _.checkBeforeContainer()?;
        _.rSkip(2)?;
        const start_of_names = _.message.len - _.input.rest.len();
        let new_s = NewShape{ start_of_names: @as(u32, @intCast(start_of_names)), count: count, shape: NO_SHAPE };
        if (r := advanceValidNames(_.message[start_of_names.._.message.len], new_s.count)) {
            _.input.rest = fmt.RacyBytes.fromSlice(r);
        } else {
            return error.Invalid;
        }
        const existing_res = existingShapeFromBytes(_.heap, count, _.message[start_of_names.._.message.len]);
        const obj = if (existing_res.shape != null)
            unsafe { SCD__Shape__createBlankObject(existing_res.shape, _.heap) }
        else
            _.createBlankObjectSlowly(new_s)?;
        const resolved_shape = if (existing_res.shape != null) existing_res.shape else shapeWith(obj, count);
        if (resolved_shape != null) {
            new_s.shape = @as(u32, @intCast(unsafe { SCD__MarkedList__len(_.shapes) }));
            unsafe { SCD__MarkedList__pushShape(_.shapes, resolved_shape); }
        }
        _.scratch.new_shapes.push(new_s)?;
        unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromFinalObject(obj)); }
        const shape_idx: u32 = @as(u32, @intCast(_.scratch.new_shapes.len_val - 1));
        const num = _.descend(Expects{ slot: SlotExpect{ shape: shape_idx, slot: 0 } })?;
        return _.slots(obj, num, shape_idx, 0);
    }

    fn oldShape(*_, shape_idx: u32): JsLocal!DeserError {
        if (ns := _.scratch.new_shapes.get(shape_idx)) {
            _.checkBeforeContainer()?;
            _.rSkip(5)?;
            let sh: ShapeHandle = null;
            if (ns.shape != NO_SHAPE) sh = unsafe { SCD__MarkedList__getShape(_.shapes, ns.shape) };
            const obj = if (sh != null) unsafe { SCD__Shape__createBlankObject(sh, _.heap) } else _.createBlankObjectSlowly(ns)?;
            unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromFinalObject(obj)); }
            const num = _.descend(Expects{ slot: SlotExpect{ shape: shape_idx, slot: 0 } })?;
            return _.slots(obj, num, shape_idx, 0);
        }
        return error.Invalid;
    }

    fn createBlankObjectSlowly(*_, ns: NewShape): JsFinalObject!DeserError {
        const obj = unsafe { SCD__JsHeap__createObjectWithRoomFor(_.heap, ns.count) };
        const fillable = unsafe { SCD__FinalObject__asFillable(obj) };
        const undef = unsafe { SCD__JsLocal__undefined() };
        let rest = _.message[ns.start_of_names.._.message.len];
        let i: u32 = 0;
        while (i < ns.count) : (i += 1) {
            if (sp := fmt.splitText(rest)) {
                rest = sp.rest;
                if (sp.text.encoding == fmt.TextEncoding.Latin1) {
                    checkErr(unsafe { SCD__Fillable__putLatin1(fillable, _.heap, rawU8Ptr(sp.text.bytes), sp.text.bytes.len, undef) })?;
                } else {
                    let room = fmt.AlignedU16.init();
                    const u16s = sp.text.utf16In(&room);
                    checkErr(unsafe { SCD__Fillable__putUtf16(fillable, _.heap, rawU16Ptr(u16s), u16s.len, undef) })?;
                }
            } else {
                return error.Invalid;
            }
        }
        if (unsafe { SCD__Object__slotCountTotal(obj) } != @as(usize, ns.count)) return error.Invalid;
        return obj;
    }

    fn slots(*_, obj: JsFinalObject, number: u32, shape: u32, first: u32): JsLocal!DeserError {
        const ns = _.scratch.new_shapes.at(shape);
        let input = _.input;
        let slot = first;
        while (slot < ns.count) : (slot += 1) {
            const val = _.valueIn(&input, Attempts.none) catch |stop| {
                if (stop == error.Absent) {
                    _.deleteSlot(obj, shape, slot)?;
                    continue;
                }
                return _.interrupt(stop, number, Expects{ slot: SlotExpect{ shape: shape, slot: slot } });
            };
            unsafe { SCD__Object__inlineSlotsSet(obj, _.heap, slot, val); }
        }
        _.input = input;
        return _.closeValue(unsafe { SCD__JsFinalObject__asValue(obj) });
    }

    fn deleteSlot(obj: JsFinalObject, shape: u32, slot: u32)!DeserError {
        const ns = _.scratch.new_shapes.at(shape);
        let rest = _.message[ns.start_of_names.._.message.len];
        let i: u32 = 0;
        while (i <= slot) : (i += 1) {
            if (sp := fmt.splitText(rest)) {
                rest = sp.rest;
                if (i == slot) {
                    if (sp.text.encoding == fmt.TextEncoding.Latin1) {
                        checkErr(unsafe { SCD__Object__deleteLatin1(obj, _.heap, rawU8Ptr(sp.text.bytes), sp.text.bytes.len) })?;
                        return;
                    }
                    let room = fmt.AlignedU16.init();
                    const u16s = sp.text.utf16In(&room);
                    checkErr(unsafe { SCD__Object__deleteUtf16(obj, _.heap, rawU16Ptr(u16s), u16s.len) })?;
                    return;
                }
            } else {
                return error.Invalid;
            }
        }
        return error.Invalid;
    }

    // ── Arrays, Maps & Sets ──

    fn array(*_, length: u32): JsLocal!DeserError {
        _.checkBeforeContainer()?;
        _.rSkip(5)?;
        const storage = _.storageFor(length);
        let arr: JsArray = null;
        if (storage.kind == ARRAY_STORAGE_SPARSE) {
            arr = _.sparseArray(length)?;
        } else {
            let out_err: u8 = 0;
            arr = unsafe { SCD__JsHeap__createArrayOfHoles(_.heap, length, storage.kind, storage.sample, &out_err) };
            checkErr(out_err)?;
        }
        unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromArray(arr)); }
        if (storage.kind == ARRAY_STORAGE_FOR && unsafe { SCD__JsLocal__isNumber(storage.sample) }) {
            _.numbers(arr)?;
        }
        if (_.input.skipTerminator()) return unsafe { SCD__JsArray__asValue(arr) };
        const num = _.descend(Expects{ element: 0 })?;
        return _.elements(arr, num);
    }

    fn sparseArray(*_, length: u32): JsArray!DeserError {
        const obj_idx: u32 = @as(u32, @intCast(unsafe { SCD__MarkedList__len(_.objects) }));
        _.scratch.late_lengths.push(LateLength{ object: obj_idx, length: length })?;
        let out_err: u8 = 0;
        const arr = unsafe { SCD__JsHeap__createArrayOfHoles(_.heap, 0, ARRAY_STORAGE_SPARSE, SCD__JsLocal__undefined(), &out_err) };
        checkErr(out_err)?;
        return arr;
    }

    fn storageFor(*_, length: u32): StorageSelection {
        const undef = unsafe { SCD__JsLocal__undefined() };
        if (_.element_budget < @as(usize, length)) return StorageSelection{ kind: ARRAY_STORAGE_SPARSE, sample: undef };
        _.element_budget -= @as(usize, length);
        let ahead = _.input;
        const idx = ahead.readU32() catch return StorageSelection{ kind: ARRAY_STORAGE_UNDECIDED, sample: undef };
        if (idx == fmt.TERMINATOR || idx == fmt.NON_INDEX_PROPERTIES) {
            return StorageSelection{ kind: ARRAY_STORAGE_UNDECIDED, sample: undef };
        }
        if (tag := ahead.rest.firstU8()) {
            if (tag >= fmt.Tag.UNDEFINED && tag <= fmt.Tag.DOUBLE) {
                return StorageSelection{ kind: ARRAY_STORAGE_FOR, sample: ahead.immediate() catch undef };
            }
            return StorageSelection{ kind: ARRAY_STORAGE_FOR, sample: undef };
        }
        return StorageSelection{ kind: ARRAY_STORAGE_UNDECIDED, sample: undef };
    }

    /// Fast loop filling numeric elements into an unboxed Int32/Double array storage.
    fn numbers(*_, arr: JsArray)!DeserError {
        checkErr(unsafe { SCD__JsHeap__checkTermination(_.heap) })?;
        const all = _.input.rest;
        let some = all;
        if (sp := all.splitAt(1 << 20)) some = sp.head;
        let left = fmt.Reader.init(some);
        while (left.rest.len() >= 13) {
            let ahead = left;
            const index = ahead.readU32() catch |e| return mapMsgFailure(e);
            const tag = ahead.readU8() catch |e| return mapMsgFailure(e);
            const payload = ahead.readU64() catch |e| return mapMsgFailure(e);
            let is_done = false;
            let used: usize = 0;
            if (tag == fmt.Tag.INT) {
                const iv: i32 = @bitCast(@as(u32, @truncate(payload)));
                is_done = unsafe { SCD__JsArray__tryPutInt32(arr, index, iv) };
                used = 9;
            } else if (tag == fmt.Tag.DOUBLE) {
                is_done = unsafe { SCD__JsArray__tryPutDouble(arr, index, @as(f64, @bitCast(payload))) };
                used = 13;
            } else if (tag == fmt.Tag.ZERO) {
                is_done = unsafe { SCD__JsArray__tryPutInt32(arr, index, 0) };
                used = 5;
            } else if (tag == fmt.Tag.ONE) {
                is_done = unsafe { SCD__JsArray__tryPutInt32(arr, index, 1) };
                used = 5;
            } else {
                break;
            }
            if (!is_done) break;
            left.skip(used) catch |e| return mapMsgFailure(e);
        }
        _.rSkip(some.len() - left.rest.len())?;
    }

    fn elements(*_, arr: JsArray, number: u32): JsLocal!DeserError {
        let steps: u32 = 0;
        while (true) {
            const index = _.rU32()?;
            if (index >= fmt.NON_INDEX_PROPERTIES) {
                if (index == fmt.TERMINATOR) return _.closeValue(unsafe { SCD__JsArray__asValue(arr) });
                if (index == fmt.NON_INDEX_PROPERTIES) return _.properties(number, Pending.none());
            }
            steps +%= 1;
            poll(_.heap, steps)?;
            const val = _.value(Attempts.two) catch |stop| {
                return _.interrupt(stop, number, Expects{ element: index });
            };
            checkErr(unsafe { SCD__JsArray__putElement(arr, _.heap, index, val) })?;
            if (unsafe { SCD__JsLocal__isNumber(val) } && !unsafe { SCD__JsArray__canHoldCells(arr) }) {
                _.numbers(arr)?;
            }
        }
    }

    fn denseArray(*_, length: u32): JsLocal!DeserError {
        _.checkBeforeContainer()?;
        _.rSkip(5)?;
        if (@as(usize, length) > _.input.rest.len()) return error.Invalid;
        let out_err: u8 = 0;
        const arr = unsafe { SCD__JsHeap__createArrayOfHoles(_.heap, length, ARRAY_STORAGE_FOR, SCD__JsLocal__undefined(), &out_err) };
        checkErr(out_err)?;
        unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromArray(arr)); }
        const num = _.descend(Expects{ dense_element: 0 })?;
        return _.denseElements(arr, num, 0);
    }

    fn denseElements(*_, arr: JsArray, number: u32, first: u32): JsLocal!DeserError {
        let input = _.input;
        const arr_len = unsafe { SCD__JsArray__length(arr) };
        let index = first;
        while (index < arr_len) : (index += 1) {
            poll(_.heap, index)?;
            const val = _.valueIn(&input, Attempts.none) catch |stop| {
                if (stop == error.Absent) continue;
                return _.interrupt(stop, number, Expects{ dense_element: index });
            };
            checkErr(unsafe { SCD__JsArray__putElement(arr, _.heap, index, val) })?;
        }
        const end = input.readU32() catch |e| return mapMsgFailure(e);
        _.input = input;
        if (end == fmt.NON_INDEX_PROPERTIES) return _.properties(number, Pending.none());
        return _.closeValue(unsafe { SCD__JsArray__asValue(arr) });
    }

    fn packedArray(*_): JsLocal!DeserError {
        _.checkBeforeContainer()?;
        const arr = readPackedArray(_.heap, &_.input)?;
        unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromArray(arr)); }
        return unsafe { SCD__JsArray__asValue(arr) };
    }

    fn collection(*_, col: Collection): JsLocal!DeserError {
        _.checkBeforeContainer()?;
        _.rSkip(1)?;
        if (col == Collection.map) {
            unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromMap(SCD__JsHeap__createMap(_.heap))); }
        } else {
            unsafe { SCD__MarkedList__pushFresh(_.objects, SCD__Fresh__fromSet(SCD__JsHeap__createSet(_.heap))); }
        }
        const start: u32 = @as(u32, @intCast(unsafe { SCD__MarkedValues__len(_.values) }));
        const num = _.descend(Expects{ entry: EntryExpect{ start: start, collection: col } })?;
        return _.entries(num, start, col);
    }

    fn entries(*_, number: u32, start: u32, col: Collection): JsLocal!DeserError {
        const is_map: u8 = if (col == Collection.map) 1 else 0;
        const end_tag: u8 = fmt.Tag.NON_SET_PROPERTIES - is_map;
        const mask: u32 = is_map;
        let input = _.input;
        while (true) {
            while (unsafe { SCD__MarkedValues__len(_.values) } <= MAX_PENDING_VALUES) {
                if (imm := input.tryImmediate()) {
                    checkErr(unsafe { SCD__MarkedValues__tryPush(_.values, imm) })?;
                } else {
                    break;
                }
            }
            const cur_len = unsafe { SCD__MarkedValues__len(_.values) };
            if (((@as(u32, @intCast(cur_len)) ^ start) & mask) == 0) {
                if (input.skipIf(end_tag)) break;
                if (cur_len > MAX_PENDING_VALUES) _.addEntries(number, start)?;
            }
            _.input = input;
            const val = _.value(Attempts.one) catch |stop| {
                return _.interrupt(stop, number, Expects{ entry: EntryExpect{ start: start, collection: col } });
            };
            checkErr(unsafe { SCD__MarkedValues__tryPush(_.values, val) })?;
            input = _.input;
        }
        _.input = input;
        _.addEntries(number, start)?;
        if (_.input.skipTerminator()) return _.closeValue(unsafe { SCD__Fresh__asValue(_.made(number)) });
        return _.properties(number, Pending.none());
    }

    fn addEntries(*_, number: u32, start: u32)!DeserError {
        const made_obj = _.made(number);
        const map = unsafe { SCD__Fresh__asMap(made_obj) };
        if (map != null) {
            checkErr(unsafe { SCD__JsMap__addAll(map, _.heap, _.values, start) })?;
            return;
        }
        const set = unsafe { SCD__Fresh__asSet(made_obj) };
        checkErr(unsafe { SCD__JsSet__addAll(set, _.heap, _.values, start) })?;
    }

    // ── Strings ──

    fn pooledIndex(bytes: u64): u32? {
        if (@as(u32, @truncate(bytes)) == fmt.STRING_POOL) {
            return @as(u32, @truncate(bytes >> 32)) & _.index_mask;
        }
        return null;
    }

    fn peekPooledName(input: fmt.Reader): u32? {
        if (first := input.rest.firstU64()) return _.pooledIndex(first);
        return null;
    }

    fn skipPooledName(input: *fmt.Reader) {
        if (sp := input.rest.splitAt(4 + @as(usize, _.index_width))) input.rest = sp.tail;
    }

    fn nameIn(*_, input: *fmt.Reader): u32?!DeserError {
        let first: u128 = 0;
        if (f := input.rest.firstU128()) {
            first = f;
        } else {
            first = fmt.pack(input.rest);
        }
        if (idx := _.pooledIndex(@as(u64, @truncate(first)))) {
            input.skip(4 + @as(usize, _.index_width)) catch |e| return mapMsgFailure(e);
            const resolved = _.asName(idx)?;
            return resolved;
        }
        input.skip(4) catch |e| return mapMsgFailure(e);
        const header: u32 = @truncate(first);
        if (header == fmt.TERMINATOR) return null;
        if (fmt.isInline(header)) {
            const chars = input.take(fmt.byteLength(header)) catch |e| return mapMsgFailure(e);
            const name = _.scratch.copied_names.push(first, chars)?;
            _.addToPool(name)?;
            unsafe { SCD__MarkedList__pushEmpty(_.pooled); }
            return @as(u32, @intCast(_.scratch.strings.len_val - 1));
        }
        return error.Invalid;
    }

    fn asName(*_, index: u32): u32!DeserError {
        if (s := _.scratch.strings.get(index)) {
            if (s.start == 0) _.copyNameFromValue(index)?;
            return index;
        }
        return error.Invalid;
    }

    fn copyNameFromValue(*_, index: usize)!DeserError {
        const str_handle = unsafe { SCD__MarkedList__getString(_.pooled, index) };
        let out_err: u8 = 0;
        const impl_ptr = unsafe { SCD__JsString__resolve(_.heap, str_handle, &out_err) };
        checkErr(out_err)?;
        const txt = fmt.Text.of(impl_ptr);
        const header = fmt.textHeader(txt);
        const prefix_len = if (txt.bytes.len < 12) txt.bytes.len else 12;
        const some = fmt.pack(fmt.RacyBytes.fromSlice(txt.bytes[0..prefix_len]));
        const first: u128 = (some << 32) | @as(u128, header);
        const copied = _.scratch.copied_names.push(first, fmt.RacyBytes.fromSlice(txt.bytes))?;
        _.scratch.strings.set(index, copied);
    }

    fn addToPool(*_, s: Pooled)!DeserError {
        _.scratch.strings.push(s)?;
        const count = _.scratch.strings.len_val;
        if (@as(u8, @truncate(count)) == 0) {
            _.index_width = @as(u32, @intCast(fmt.indexWidth(count)));
            _.index_mask = fmt.indexMask(_.index_width);
        }
    }

    fn string(*_): JsString!DeserError {
        const sh = _.input.stringHeader() catch |e| return mapMsgFailure(e);
        switch (sh) {
            .inline_header hdr => return _.newString(hdr),
            .pooled => {
                const idx = _.input.readIndex(_.scratch.strings.len_val) catch |e| return mapMsgFailure(e);
                return _.pooledString(@as(u32, @intCast(idx)));
            },
            .attached => return _.attachedString(_.rU32()?),
            .terminator => return error.NoString,
        }
    }

    fn newString(*_, header: u32): JsString!DeserError {
        const txt = _.input.readText(header) catch |e| return mapMsgFailure(e);
        _.addToPool(Pooled.noNameYet())?;
        const s = _.memory_of_strings.copy(_.heap, txt)?;
        unsafe { SCD__MarkedList__pushString(_.pooled, s); }
        return s;
    }

    fn pooledString(*_, index: u32): JsString!DeserError {
        const existing = unsafe { SCD__MarkedList__getString(_.pooled, index) };
        if (existing != null) return existing;
        const txt = _.scratch.copied_names.text(_.scratch.strings.at(index));
        const s = _.memory_of_strings.copy(_.heap, txt.toRacy())?;
        unsafe { SCD__MarkedList__setString(_.pooled, index, s); }
        return s;
    }

    fn shortString(*_, tag: u8, length: u8): JsLocal!DeserError {
        _.rSkip(2)?;
        const txt = fmt.RacyText{ bytes: _.rTake(length)?, encoding: fmt.encodingOfTag(tag) };
        const s = _.memory_of_strings.copy(_.heap, txt)?;
        unsafe { SCD__MarkedList__pushString(_.texts, s); }
        return unsafe { SCD__JsString__asValue(s) };
    }

    fn attachedText(*_, index: u32): JsLocal!DeserError {
        _.rSkip(5)?;
        const s = _.attachedString(index)?;
        unsafe { SCD__MarkedList__pushString(_.texts, s); }
        return unsafe { SCD__JsString__asValue(s) };
    }

    fn sameText(*_, index: u32): JsLocal!DeserError {
        const s = unsafe { SCD__MarkedList__getString(_.texts, index) };
        if (s == null) return error.Invalid;
        _.rSkip(5)?;
        return unsafe { SCD__JsString__asValue(s) };
    }

    fn stringValue(*_, payload: u64, attempts: Attempts): JsLocal!DeserError {
        if (idx := _.pooledIndex(payload)) {
            const s = unsafe { SCD__MarkedList__getString(_.pooled, idx) };
            if (s != null) {
                _.rSkip(5 + @as(usize, _.index_width))?;
                return unsafe { SCD__JsString__asValue(s) };
            }
        }
        const hdr: u32 = @truncate(payload);
        if (fmt.isInline(hdr)) {
            _.rSkip(5)?;
            return unsafe { SCD__JsString__asValue(_.newString(hdr)?) };
        }
        return _.uncommonStringValue(attempts);
    }

    fn uncommonStringValue(*_, attempts: Attempts): JsLocal!DeserError {
        _.rSkip(1)?;
        const s = _.string() catch |e| {
            if (e == error.NoString) return _.retry(attempts);
            return e;
        };
        return unsafe { SCD__JsString__asValue(s) };
    }

    fn text(name: u32): fmt.Text { return _.scratch.copied_names.text(_.scratch.strings.at(name)); }

    fn nullableString(*_): JsString?!DeserError {
        const is_null = _.input.readBool() catch |e| return mapMsgFailure(e);
        if (is_null) return null;
        const s = _.string() catch |e| {
            if (e == error.NoString) return error.Invalid;
            return e;
        };
        return s;
    }

    // ── Leaf values & References ──

    fn pooledVal(*_, val: JsLocal): JsLocal {
        unsafe { SCD__MarkedList__pushNotFillableValue(_.objects, val); }
        return val;
    }

    fn pooledSince14(*_, val: JsLocal): JsLocal {
        if (_.version >= fmt.FIRST_VERSION_WITH_ALL_OBJECTS_POOLED) return _.pooledVal(val);
        return val;
    }

    fn boxed(*_, val: JsLocal): JsLocal!DeserError {
        let out_err: u8 = 0;
        const obj = unsafe { SCD__JsLocal__toObject(_.heap, val, &out_err) };
        checkErr(out_err)?;
        return _.pooledVal(unsafe { SCD__JsObject__asValue(obj) });
    }

    fn bigInt(*_): JsBigInt!DeserError {
        const sign_byte = _.rU8()?;
        const digits = _.input.countedChunks(8) catch |e| return mapMsgFailure(e);
        const sl = digits.slice();
        const bi = unsafe { SCD__JsHeap__tryCreateBigInt(_.heap, sign_byte != 0, rawU8Ptr(sl), sl.len) };
        if (bi == null) return error.Invalid;
        return bi;
    }

    fn date(*_, ms: f64): JsLocal!DeserError {
        checkHeapAlloc(_.heap)?;
        _.rSkip(9)?;
        return _.pooledSince14(unsafe { SCD__JsObject__asValue(SCD__JsHeap__createDate(_.heap, ms)) });
    }

    fn leaf(*_, tag: u8): JsLocal!DeserError {
        if (tag == fmt.Tag.EMPTY_STRING) {
            let out_err: u8 = 0;
            const s = unsafe { SCD__JsHeap__copyText(_.heap, null, 0, @intFromEnum(fmt.TextEncoding.Latin1), &out_err) };
            checkErr(out_err)?;
            return unsafe { SCD__JsString__asValue(s) };
        }
        if (tag == fmt.Tag.BIG_INT) return unsafe { SCD__JsBigInt__asValue(_.bigInt()?) };
        if (tag == fmt.Tag.TRUE_OBJECT) return _.boxed(unsafe { SCD__JsLocal__boolean(true) });
        if (tag == fmt.Tag.FALSE_OBJECT) return _.boxed(unsafe { SCD__JsLocal__boolean(false) });
        if (tag == fmt.Tag.NUMBER_OBJECT) return _.boxed(unsafe { SCD__JsLocal__number(_.rF64()?) });
        if (tag == fmt.Tag.BIG_INT_OBJECT) return _.boxed(unsafe { SCD__JsBigInt__asValue(_.bigInt()?) });
        if (tag == fmt.Tag.EMPTY_STRING_OBJECT) {
            let out_err: u8 = 0;
            const s = unsafe { SCD__JsHeap__copyText(_.heap, null, 0, @intFromEnum(fmt.TextEncoding.Latin1), &out_err) };
            checkErr(out_err)?;
            return _.boxed(unsafe { SCD__JsString__asValue(s) });
        }
        if (tag == fmt.Tag.STRING_OBJECT) return _.boxed(unsafe { SCD__JsString__asValue(_.string()?) });
        if (tag == fmt.Tag.REG_EXP) {
            const pattern = _.string()?;
            const flags = _.string()?;
            const re = unsafe { SCD__JsHeap__createRegExpObject(_.heap, pattern, flags) };
            if (re == null) return error.Invalid;
            return _.pooledSince14(unsafe { SCD__JsRegExp__asValue(re) });
        }
        if (tag == fmt.Tag.DOM_EXCEPTION) {
            const message = _.string()?;
            const name = _.string()?;
            return _.pooledSince14(unsafe { SCD__JsDomException__asValue(SCD__DOMException__create(_.heap, message, name)) });
        }
        if (tag == fmt.Tag.ERROR) {
            const subtag: usize = _.rU8()?;
            if (subtag >= fmt.ERROR_TYPES.len) return error.Invalid;
            const kind = @intFromEnum(fmt.ERROR_TYPES[subtag].kind);
            const msg_opt = _.nullableString()?;
            const line = _.rU32()?;
            const col = _.rU32()?;
            const url_opt = _.nullableString()?;
            const stack_opt = _.nullableString()?;
            let msg_s: JsString = null;
            if (m := msg_opt) msg_s = m;
            let url_s: JsString = null;
            if (u := url_opt) url_s = u;
            let stk_s: JsString = null;
            if (st := stack_opt) stk_s = st;
            const err_obj = unsafe {
                SCD__JsHeap__createErrorFromParts(
                    _.heap, kind, msg_opt != null, msg_s, line, col,
                    url_opt != null, url_s, stack_opt != null, stk_s,
                )
            };
            return _.pooledSince14(unsafe { SCD__JsObject__asValue(err_obj) });
        }
        if (tag == fmt.Tag.BUFFER || tag == fmt.Tag.RESIZABLE_BUFFER || tag == fmt.Tag.TRANSFERRED_BUFFER || tag == fmt.Tag.ATTACHED_BUFFER) {
            return unsafe { SCD__JsArrayBuffer__asValue(_.buffer(tag)?) };
        }
        if (tag == fmt.Tag.ATTACHMENT) return _.attachedValue();
        if (tag == fmt.Tag.PORT) {
            const idx: usize = _.rU32()?;
            if (!_.has_envelope) return error.Invalid;
            if (port := _.envelope.ports.get(idx)) return port;
            return error.Invalid;
        }
        if (tag == fmt.Tag.CRYPTO_KEY) {
            const sl = (_.rCounted()?).slice();
            const raw_rec = ckey.RacyBytes{ ptr: rawU8Ptr(sl), len: sl.len };
            const key = ckey.read(_.heap, raw_rec) catch |e| return mapCryptoErr(e);
            return _.pooledSince14(unsafe { SCD__CryptoKey__asValue(key) });
        }
        if (tag == fmt.Tag.BLOB && _.has_blobs) {
            const sl = _.input.rest.slice();
            let consumed: usize = 0;
            let out_err: u8 = 0;
            const blob = unsafe { SCD__Serializable__readBlob(_.heap, rawU8Ptr(sl), sl.len, &consumed, &out_err) };
            checkErr(out_err)?;
            if (blob == null) return error.Invalid;
            _.rSkip(consumed)?;
            return _.pooledSince14(unsafe { SCD__JsObject__asValue(blob) });
        }
        if (tag == fmt.Tag.CERTIFICATE) {
            const sl = (_.rCounted()?).slice();
            let out_err: u8 = 0;
            const cert = unsafe { SCD__JsHeap__tryImportCertificate(_.heap, rawU8Ptr(sl), sl.len, &out_err) };
            checkErr(out_err)?;
            if (cert == null) return error.Invalid;
            return _.pooledSince14(unsafe { SCD__JsObject__asValue(cert) });
        }
        if (tag == fmt.Tag.KEY_OBJECT) {
            const sub = _.rU8()?;
            let kind: u8 = KEY_TYPE_PUBLIC;
            let key_bytes = fmt.RacyBytes.fromSlice("");
            if (sub == 0) {
                kind = KEY_TYPE_PUBLIC;
                key_bytes = _.longCounted()?;
            } else if (sub == 1) {
                kind = KEY_TYPE_PRIVATE;
                key_bytes = _.longCounted()?;
            } else if (sub == 2) {
                kind = KEY_TYPE_SECRET;
                key_bytes = _.rCounted()?;
            } else {
                return error.Invalid;
            }
            const sl = key_bytes.slice();
            let out_err: u8 = 0;
            const ko = unsafe { SCD__JsHeap__tryImportKeyObject(_.heap, kind, rawU8Ptr(sl), sl.len, &out_err) };
            checkErr(out_err)?;
            if (ko == null) return error.Invalid;
            return _.pooledSince14(unsafe { SCD__JsObject__asValue(ko) });
        }
        return error.Invalid;
    }

    fn longCounted(*_): fmt.RacyBytes!DeserError {
        return _.rTake(_.rU64()?);
    }

    fn reference(*_, payload: u32): JsLocal!DeserError {
        const obj_count = unsafe { SCD__MarkedList__len(_.objects) };
        if (obj_count <= @as(usize, _.object_index_mask)) {
            const obj = unsafe { SCD__MarkedList__getFresh(_.objects, payload & _.object_index_mask) };
            if (obj != null) {
                _.rSkip(1 + @as(usize, _.object_index_width))?;
                return unsafe { SCD__Fresh__asValue(obj) };
            }
        }
        _.rSkip(1)?;
        return _.anyReference();
    }

    fn anyReference(*_): JsLocal!DeserError {
        const obj_count = unsafe { SCD__MarkedList__len(_.objects) };
        const width = fmt.indexWidth(obj_count);
        _.object_index_width = @as(u32, @intCast(width));
        _.object_index_mask = fmt.indexMask(width);
        const index = _.input.readIndex(obj_count) catch |e| return mapMsgFailure(e);
        const obj = unsafe { SCD__MarkedList__getFresh(_.objects, index) };
        if (obj != null) return unsafe { SCD__Fresh__asValue(obj) };
        return _.createWhatIsReferredTo(index);
    }

    fn createWhatIsReferredTo(*_, index: usize): JsLocal!DeserError {
        if (!_.scratch.hasAbsentBuffer(@as(u32, @intCast(index)))) {
            _.created_early += 1;
            _.max_unchecked_values = 0;
            * = _.createEarly(index);
            return unsafe { SCD__Fresh__asValue(_.made(@as(u32, @intCast(index)))) };
        }
        const vw = unsafe { SCD__MarkedList__getFresh(_.objects, index + 1) };
        if (vw == null) return error.Invalid;
        let out_err: u8 = 0;
        const buf = unsafe { SCD__Fresh__bufferIfView(vw, _.heap, &out_err) };
        checkErr(out_err)?;
        if (buf == null) return error.Invalid;
        unsafe { SCD__MarkedList__setNotFillableBuffer(_.objects, index, buf); }
        return unsafe { SCD__JsArrayBuffer__asValue(buf) };
    }

    // ── Attachments & Buffers ──

    fn attachedValue(*_): JsLocal!DeserError {
        if (!_.has_envelope) return error.Invalid;
        const index: usize = _.rU32()?;
        const list = _.envelope.attached.all();
        if (list == null) return error.Invalid;
        let raw_kind: u8 = 0;
        let raw_handle: OpaquePtr = null;
        if (!unsafe { msg.SCMsg__Attachments__get(list, index, &raw_kind, &raw_handle) }) return error.Invalid;
        if (raw_kind == @intFromEnum(msg.AttachmentKind.wasm_module)) {
            return unsafe { SCD__JsObject__asValue(SCD__WasmModule__toJs(raw_handle, _.heap)) };
        }
        if (raw_kind == @intFromEnum(msg.AttachmentKind.wasm_memory)) {
            const mem = unsafe { SCD__JsHeap__tryCreateSharedWasmMemory(_.heap, raw_handle) };
            if (mem == null) return error.Invalid;
            return unsafe { SCD__JsObject__asValue(mem) };
        }
        if (raw_kind == @intFromEnum(msg.AttachmentKind.native)) {
            return _.pooledVal(unsafe { SCD__JsObject__asValue(SCD__NativeShared__toJs(raw_handle, _.heap)) });
        }
        return error.Invalid;
    }

    fn attachedContents(*_): ArrayBufferContentsHandle!DeserError {
        if (!_.has_envelope) return error.Invalid;
        const index: usize = _.rU32()?;
        return _.envelope.attached.takeContents(index) catch |e| return mapMsgFailure(e);
    }

    fn attachedString(*_, index: u32): JsString!DeserError {
        checkHeapAlloc(_.heap)?;
        if (!_.has_envelope) return error.Invalid;
        const shared = _.envelope.attached.takeString(index) catch |e| return mapMsgFailure(e);
        return unsafe { SCD__JsHeap__adoptSharedString(_.heap, shared) };
    }

    fn readLength(*_): u64!DeserError {
        if (_.version < fmt.FIRST_VERSION_WITH_64BIT_LENGTHS) return @as(u64, _.rU32()?);
        return _.rU64();
    }

    fn buffer(*_, tag: u8): JsArrayBuffer!DeserError {
        if (tag == fmt.Tag.TRANSFERRED_BUFFER) return _.transferredBuffer();
        let buf: JsArrayBuffer = null;
        if (tag == fmt.Tag.ATTACHED_BUFFER) {
            buf = unsafe { SCD__ArrayBufferContents__tryIntoJs(_.attachedContents()?, _.heap) };
            if (buf == null) return error.OutOfMemory;
        } else if (tag == fmt.Tag.RESIZABLE_BUFFER) {
            const length = _.rU64()?;
            const max_length = _.rU64()?;
            const sl = (_.rTake(length)?).slice();
            buf = unsafe { SCD__JsHeap__tryCreateResizableArrayBuffer(_.heap, rawU8Ptr(sl), sl.len, max_length) };
        } else {
            const sl = (_.rTake(_.readLength()?)?).slice();
            buf = unsafe { SCD__JsHeap__tryCreateArrayBuffer(_.heap, rawU8Ptr(sl), sl.len) };
        }
        if (buf == null) return error.Invalid;
        * = _.pooledVal(unsafe { SCD__JsArrayBuffer__asValue(buf) });
        return buf;
    }

    fn transferredBuffer(*_): JsArrayBuffer!DeserError {
        const index: usize = _.rU32()?;
        const existing = unsafe { SCD__MarkedList__getBuffer(_.transferred, index) };
        if (existing != null) return existing;
        if (!_.has_envelope) return error.Invalid;
        const contents = _.envelope.attached.takeContents(index) catch |e| return mapMsgFailure(e);
        const buf = unsafe { SCD__ArrayBufferContents__tryIntoJs(contents, _.heap) };
        if (buf == null) return error.OutOfMemory;
        if (unsafe { SCD__MarkedList__len(_.transferred) } == 0) {
            const total = unsafe { SCD__Attachments__len(_.envelope.attached.all()) };
            unsafe { SCD__MarkedList__pushEmptySlots(_.transferred, total); }
        }
        unsafe { SCD__MarkedList__setBuffer(_.transferred, index, buf); }
        return buf;
    }

    fn pooledWithoutBuffer(*_, vw: FreshObjectHandle): JsLocal {
        const obj_idx: u32 = @as(u32, @intCast(unsafe { SCD__MarkedList__len(_.objects) }));
        _.scratch.absent_buffers.push(obj_idx) catch {};
        unsafe { SCD__MarkedList__pushEmpty(_.objects); }
        unsafe { SCD__MarkedList__pushFresh(_.objects, vw); }
        return unsafe { SCD__Fresh__asValue(vw) };
    }

    fn view(*_): JsLocal!DeserError {
        checkHeapAlloc(_.heap)?;
        _.rSkip(1)?;
        const kind_opt = fmt.viewType(_.rU8()?);
        if (kind_opt == null) return error.Invalid;
        const kind = kind_opt.?;
        const elem_size = viewElementSize(kind);
        const byte_offset = _.readLength()?;
        const byte_length = _.readLength()?;
        let has_length = false;
        let elem_length: u64 = 0;
        if (byte_length != fmt.AUTO_LENGTH) {
            if (byte_length % elem_size != 0) return error.Invalid;
            has_length = true;
            elem_length = byte_length / elem_size;
        }
        const tag = _.rU8()?;
        if (tag == fmt.Tag.ATTACHED_BUFFER && has_length) {
            const contents = _.attachedContents()?;
            let out_err: u8 = 0;
            const v = unsafe { SCD__ArrayBufferContents__intoView(contents, _.heap, @intFromEnum(kind), byte_offset, elem_length, &out_err) };
            checkErr(out_err)?;
            return _.pooledWithoutBuffer(unsafe { SCD__Fresh__fromView(v) });
        }
        if (tag == fmt.Tag.BUFFER && byte_offset == 0 && kind != fmt.ViewType.DataView) {
            const before = _.input;
            if (_.readLength()? == byte_length) {
                const sl = (_.rTake(byte_length)?).slice();
                let out_err: u8 = 0;
                const v = unsafe { SCD__JsHeap__createTypedArray(_.heap, @intFromEnum(kind), rawU8Ptr(sl), sl.len, &out_err) };
                checkErr(out_err)?;
                return _.pooledWithoutBuffer(unsafe { SCD__Fresh__fromView(v) });
            }
            _.input = before;
        }
        let buf: JsArrayBuffer = null;
        if (tag == fmt.Tag.BUFFER || tag == fmt.Tag.RESIZABLE_BUFFER || tag == fmt.Tag.TRANSFERRED_BUFFER || tag == fmt.Tag.ATTACHED_BUFFER) {
            buf = _.buffer(tag)?;
        } else if (tag == fmt.Tag.OBJECT_REFERENCE) {
            switch (sc_val.Kind.of(_.anyReference()?)) {
                .buffer b => { buf = b; },
                else => return error.Invalid,
            }
        } else {
            return error.Invalid;
        }
        if (!has_length && !unsafe { SCD__JsArrayBuffer__hasMaxByteLength(buf) }) return error.Invalid;
        let out_err: u8 = 0;
        const v = unsafe { SCD__JsHeap__createView(_.heap, @intFromEnum(kind), buf, byte_offset, has_length, elem_length, &out_err) };
        checkErr(out_err)?;
        return _.pooledVal(unsafe { SCD__JsArrayBufferView__asValue(v) });
    }
}

// ── Packed Arrays & Shape Helpers ──

fn readPackedArray(heap: JsHeap, input: *fmt.Reader): JsArray!DeserError {
    const tag = input.readU8() catch |e| return mapMsgFailure(e);
    if (tag == fmt.Tag.INT32_ARRAY) {
        const sl = (input.countedChunks(4) catch |e| return mapMsgFailure(e)).slice();
        const fast = unsafe { SCD__JsHeap__tryCreateInt32Array(heap, rawU8Ptr(sl), sl.len) };
        if (fast != null) return fast;
        return arrayOfInt32(heap, sl);
    }
    if (tag == fmt.Tag.DOUBLE_ARRAY) {
        const sl = (input.countedChunks(8) catch |e| return mapMsgFailure(e)).slice();
        const fast = unsafe { SCD__JsHeap__tryCreateDoubleArray(heap, rawU8Ptr(sl), sl.len) };
        if (fast != null) return fast;
        return arrayOfDouble(heap, sl);
    }
    const sl = (input.countedChunks(8) catch |e| return mapMsgFailure(e)).slice();
    const fast = unsafe { SCD__JsHeap__tryCreateArrayOfImmediates(heap, rawU8Ptr(sl), sl.len) };
    if (fast != null) return fast;
    return arrayOfImmediates(heap, sl);
}

/// Decodes a single immediate JSValue bit pattern (returns `null` for a hole).
pub fn decodeElement(bits: u64): JsLocal? {
    const val: JsLocal = @bitCast(bits);
    if (unsafe { SCD__JsLocal__isEmpty(val) }) return null;
    let iv: i32 = 0;
    if (unsafe { SCD__JsLocal__getInt32(val, &iv) }) return unsafe { SCD__JsLocal__int32(iv) };
    let dv: f64 = 0.0;
    if (unsafe { SCD__JsLocal__getDouble(val, &dv) }) return unsafe { SCD__JsLocal__number(dv) };
    let bv = false;
    if (unsafe { SCD__JsLocal__getBoolean(val, &bv) }) return unsafe { SCD__JsLocal__boolean(bv) };
    if (unsafe { SCD__JsLocal__isNull(val) }) return unsafe { SCD__JsLocal__nullValue() };
    return unsafe { SCD__JsLocal__undefined() };
}

fn arrayOfInt32(heap: JsHeap, bytes: []const u8): JsArray!DeserError {
    const count: u32 = @as(u32, @intCast(bytes.len / 4));
    let out_err: u8 = 0;
    const arr = unsafe { SCD__JsHeap__createArrayOfHoles(heap, count, ARRAY_STORAGE_UNDECIDED, SCD__JsLocal__undefined(), &out_err) };
    checkErr(out_err)?;
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        const off: usize = @as(usize, i) * 4;
        const iv: i32 = @bitCast(std.mem.readInt(u32, bytes[off..off + 4], .little));
        checkErr(unsafe { SCD__JsArray__putElement(arr, heap, i, SCD__JsLocal__int32(iv)) })?;
    }
    return arr;
}

fn arrayOfDouble(heap: JsHeap, bytes: []const u8): JsArray!DeserError {
    const count: u32 = @as(u32, @intCast(bytes.len / 8));
    let out_err: u8 = 0;
    const arr = unsafe { SCD__JsHeap__createArrayOfHoles(heap, count, ARRAY_STORAGE_UNDECIDED, SCD__JsLocal__undefined(), &out_err) };
    checkErr(out_err)?;
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        const off: usize = @as(usize, i) * 8;
        const dv = @as(f64, @bitCast(std.mem.readInt(u64, bytes[off..off + 8], .little)));
        if (!std.math.isNan(dv)) {
            checkErr(unsafe { SCD__JsArray__putElement(arr, heap, i, SCD__JsLocal__number(dv)) })?;
        }
    }
    return arr;
}

fn arrayOfImmediates(heap: JsHeap, bytes: []const u8): JsArray!DeserError {
    const count: u32 = @as(u32, @intCast(bytes.len / 8));
    let out_err: u8 = 0;
    const arr = unsafe { SCD__JsHeap__createArrayOfHoles(heap, count, ARRAY_STORAGE_UNDECIDED, SCD__JsLocal__undefined(), &out_err) };
    checkErr(out_err)?;
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        const off: usize = @as(usize, i) * 8;
        const bits = std.mem.readInt(u64, bytes[off..off + 8], .little);
        if (elem := decodeElement(bits)) {
            checkErr(unsafe { SCD__JsArray__putElement(arr, heap, i, elem) })?;
        }
    }
    return arr;
}

/// Checks whether a property name consists of 1..=10 ASCII digits (potential array index).
pub fn mayBeIndex(name: fmt.Text): bool {
    if (name.encoding != fmt.TextEncoding.Latin1) return false;
    const digits = name.bytes;
    if (digits.len < 1 || digits.len > 10) return false;
    for (b of digits) { if (b < '0' || b > '9') return false; }
    return true;
}

struct ExistingShapeBytesResult { shape: ShapeHandle, rest: []const u8 }

fn advanceShapeTransition(heap: JsHeap, shape: ShapeHandle, name: fmt.Text): ShapeHandle {
    const no_shape: ShapeHandle = null;
    if (shape == null || name.bytes.len > MAX_SHORT_NAME) return no_shape;
    if (name.encoding == fmt.TextEncoding.Latin1) return unsafe { SCD__Shape__existingWithLatin1(shape, heap, rawU8Ptr(name.bytes), name.bytes.len) };
    let room = fmt.AlignedU16.init();
    const u16s = name.utf16In(&room);
    return unsafe { SCD__Shape__existingWithUtf16(shape, heap, rawU16Ptr(u16s), u16s.len) };
}

fn existingShapeFromBytes(heap: JsHeap, count: usize, bytes: []const u8): ExistingShapeBytesResult {
    let shape = unsafe { SCD__JsHeap__emptyShape(heap, count) };
    let rest = bytes;
    if (shape == null) return ExistingShapeBytesResult{ shape: null, rest: rest };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (sp := fmt.splitText(rest)) {
            rest = sp.rest;
            shape = advanceShapeTransition(heap, shape, sp.text);
            if (shape == null) return ExistingShapeBytesResult{ shape: null, rest: rest };
        } else return ExistingShapeBytesResult{ shape: null, rest: rest };
    }
    if (unsafe { SCD__Shape__slotCount(shape) } != count) return ExistingShapeBytesResult{ shape: null, rest: rest };
    return ExistingShapeBytesResult{ shape: shape, rest: rest };
}

fn existingShapeFromPending(heap: JsHeap, scratch: *Scratch!, pending_start: u32): ShapeHandle {
    const no_shape: ShapeHandle = null;
    const names = scratch.names.sliceFrom(pending_start);
    let shape = unsafe { SCD__JsHeap__emptyShape(heap, names.len) };
    if (shape == null) return no_shape;
    for (name_idx of names) {
        shape = advanceShapeTransition(heap, shape, scratch.copied_names.text(scratch.strings.at(name_idx)));
        if (shape == null) return no_shape;
    }
    if (unsafe { SCD__Shape__slotCount(shape) } != names.len) return no_shape;
    return shape;
}

fn advanceValidNames(bytes: []const u8, count: u32): ([]const u8)? {
    let rest = bytes;
    let i: u32 = 0;
    while (i < count) : (i += 1) {
        if (sp := fmt.splitText(rest)) { rest = sp.rest; } else return null;
    }
    return rest;
}

fn shapeWith(object: JsFinalObject, count: usize): ShapeHandle {
    const no_shape: ShapeHandle = null;
    const shape = unsafe { SCD__Object__shape(object) };
    if (shape != null && unsafe { SCD__Shape__slotCount(shape) } == count) return shape;
    return no_shape;
}
