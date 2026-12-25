// Source: bun-v1.5.0 src/runtime/webcore/DOMFormData.rs | Eco: bun-only

//! <https://xhr.spec.whatwg.org/#interface-formdata>

pub type JsHeapHandle = *!?;
pub type JsScopeHandle = *!?;
pub type JsWrapperHandle = *!?;
pub type WTFStringHandle = *!?;
pub type RefCountedBlobHandle = *!?;
pub type WeakObjectHandle = *!?;
pub type PreparedStringHandle = *!?;
pub type EntryVecHandle = *!?;
pub type JSValue = i64;
pub type JSObject = i64;
pub type JSArray = i64;
pub type JSString = i64;

pub const JSVALUE_NULL: JSValue = 2;
pub const JSVALUE_UNDEFINED: JSValue = 10;

pub err FormDataError {
    OutOfMemory,
    TypeError,
    JsThrown,
}

pub enum IterationKind: u8 {
    Keys = 0,
    Values = 1,
    Entries = 2,
}

pub enum BlobInterface: u8 {
    Blob = 0,
    File = 1,
}

pub enum ValueTag: u8 {
    String = 0,
    File = 1,
}

pub @c {
    fn Bun__FormData__wtfStringClone(s: WTFStringHandle): WTFStringHandle;
    fn Bun__FormData__wtfStringDrop(s: WTFStringHandle);
    fn Bun__FormData__wtfStringLen(s: WTFStringHandle): usize;
    fn Bun__FormData__wtfStringByteLen(s: WTFStringHandle): usize;
    fn Bun__FormData__wtfStringEqCodeUnits(a: WTFStringHandle, b: WTFStringHandle): bool;
    fn Bun__FormData__wtfStringFromBlobName(blob: RefCountedBlobHandle, out_str: *WTFStringHandle!): bool;

    fn Bun__FormData__blobDupe(blob: RefCountedBlobHandle): RefCountedBlobHandle;
    fn Bun__FormData__blobDrop(blob: RefCountedBlobHandle);
    fn Bun__FormData__blobSetInterface(blob: RefCountedBlobHandle, iface: u8);
    fn Bun__FormData__blobGetInterface(blob: RefCountedBlobHandle): u8;
    fn Bun__FormData__blobSetNameFromWtf(blob: RefCountedBlobHandle, name: WTFStringHandle);
    fn Bun__FormData__blobEstimatedSize(blob: RefCountedBlobHandle): usize;
    fn Bun__FormData__blobFromJs(value: JSValue): RefCountedBlobHandle;
    fn Bun__FormData__blobCreateJs(heap: JsHeapHandle, blob: RefCountedBlobHandle): JSValue;

    fn Bun__FormData__weakObjectGet(weak: WeakObjectHandle, heap: JsHeapHandle, out_val: *JSValue!): bool;
    fn Bun__FormData__weakObjectDowngrade(value: JSValue): WeakObjectHandle;
    fn Bun__FormData__weakObjectDrop(weak: WeakObjectHandle);
    fn Bun__FormData__isUndefined(value: JSValue): bool;
    fn Bun__FormData__isObject(value: JSValue): bool;

    fn Bun__FormData__scopeHeap(cx: JsScopeHandle): JsHeapHandle;
    fn Bun__FormData__heapAdoptString(heap: JsHeapHandle, s: WTFStringHandle): JSValue;
    fn Bun__FormData__heapPrepareString(heap: JsHeapHandle, s: WTFStringHandle): PreparedStringHandle;
    fn Bun__FormData__heapFinishString(heap: JsHeapHandle, p: PreparedStringHandle): JSValue;
    fn Bun__FormData__heapCreateEmptyObject(heap: JsHeapHandle): JSObject;
    fn Bun__FormData__heapCreatePair(wrapper: JsWrapperHandle, heap: JsHeapHandle, k: JSValue, v: JSValue, out_pair: *JSValue!): bool;
    fn Bun__FormData__heapCreateIteratorResult(heap: JsHeapHandle, has_val: bool, value: JSValue): JSObject;
    fn Bun__FormData__heapTypeError(heap: JsHeapHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__FormData__heapReleaseValue(heap: JsHeapHandle, tag: u8, str_h: WTFStringHandle, file_h: *!?): bool;
    fn Bun__FormData__stringConvertUsv(cx: JsScopeHandle, value: JSValue, out_str: *WTFStringHandle!): bool;
    fn Bun__FormData__textResolve(heap: JsHeapHandle, text: JSString, out_str: *WTFStringHandle!): bool;
    fn Bun__FormData__createArray(heap: JsHeapHandle, len: usize, out_arr: *JSArray!): bool;
    fn Bun__FormData__arrayPutIndex(heap: JsHeapHandle, arr: JSArray, idx: u32, val: JSValue): bool;
    fn Bun__FormData__webidlForEach(
        cx: JsScopeHandle,
        this_val: JsWrapperHandle,
        callback: JSValue,
        this_arg: JSValue,
        form_ptr: *!?,
    ): bool;
    fn Bun__FormData__webidlGroupByName(heap: JsHeapHandle, form_ptr: *!?, out_obj: *JSObject!): bool;

    fn Bun__FormData__fileNew(blob: RefCountedBlobHandle, name: WTFStringHandle, weak: WeakObjectHandle): *!?;
    fn Bun__FormData__fileRef(file: *!?): *!?;
    fn Bun__FormData__fileUnref(file: *!?);
    fn Bun__FormData__fileToJs(file: *!?, heap: JsHeapHandle): JSValue;
    fn Bun__FormData__fileEstimatedSize(file: *!?): usize;

    fn Bun__FormData__entriesNew(): EntryVecHandle;
    fn Bun__FormData__entriesDrop(vec: EntryVecHandle);
    fn Bun__FormData__entriesLen(vec: EntryVecHandle): usize;
    fn Bun__FormData__entriesSliceBytes(vec: EntryVecHandle): usize;
    fn Bun__FormData__entriesPush(vec: EntryVecHandle, name: WTFStringHandle, tag: u8, str_val: WTFStringHandle, file_val: *!?): bool;
    fn Bun__FormData__entriesGetName(vec: EntryVecHandle, index: usize): WTFStringHandle;
    fn Bun__FormData__entriesGetValueTag(vec: EntryVecHandle, index: usize): u8;
    fn Bun__FormData__entriesGetValueStr(vec: EntryVecHandle, index: usize): WTFStringHandle;
    fn Bun__FormData__entriesGetValueFile(vec: EntryVecHandle, index: usize): *!?;
    fn Bun__FormData__entriesReplace(
        vec: EntryVecHandle,
        index: usize,
        name: WTFStringHandle,
        tag: u8,
        str_val: WTFStringHandle,
        file_val: *!?,
        out_old_name: *WTFStringHandle!,
        out_old_tag: *u8!,
        out_old_str: *WTFStringHandle!,
        out_old_file: **!?,
    );
    fn Bun__FormData__entriesRemoveAt(
        vec: EntryVecHandle,
        index: usize,
        out_name: *WTFStringHandle!,
        out_tag: *u8!,
        out_str: *WTFStringHandle!,
        out_file: **!?,
    );

    fn Bun__FormDataIterator__create(target: JsWrapperHandle, heap: JsHeapHandle, kind: u8): JsWrapperHandle;
    fn Bun__FormDataIterator__getTarget(iter: JsWrapperHandle, heap: JsHeapHandle): *!?;
    fn Bun__FormDataIterator__clearTarget(iter: JsWrapperHandle);
}

/// Owned WTFString handle with deterministic RAII release.
pub struct OwnedWTFString {
    handle: WTFStringHandle = null,

    static fn adopt(h: WTFStringHandle): OwnedWTFString {
        return OwnedWTFString{ handle: h };
    }

    fn clone(): OwnedWTFString {
        return OwnedWTFString{ handle: unsafe { Bun__FormData__wtfStringClone(_.handle) } };
    }

    fn take(*_): WTFStringHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    fn length(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__FormData__wtfStringLen(_.handle) };
    }

    fn byteLength(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__FormData__wtfStringByteLen(_.handle) };
    }

    fn eqCodeUnits(other: WTFStringHandle): bool {
        return unsafe { Bun__FormData__wtfStringEqCodeUnits(_.handle, other) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__FormData__wtfStringDrop(h); }
        }
    }
}

/// Ref-counted FormData File entry (mirrors `struct File`, 32 bytes ABI).
pub struct File {
    ref_count: u32 = 1,
    blob: RefCountedBlobHandle = null,
    name: WTFStringHandle = null,
    object: WeakObjectHandle = null,

    static fn create(blob: RefCountedBlobHandle, name: WTFStringHandle, object: WeakObjectHandle): *!? {
        return unsafe { Bun__FormData__fileNew(blob, name, object) };
    }

    fn toJs(*_, heap: JsHeapHandle): JSValue {
        if (_.object != null) {
            let existing: JSValue = JSVALUE_UNDEFINED;
            if (unsafe { Bun__FormData__weakObjectGet(_.object, heap, &existing) }) {
                return existing;
            }
        }
        const duped = unsafe { Bun__FormData__blobDupe(_.blob) };
        unsafe { Bun__FormData__blobSetInterface(duped, @intFromEnum(BlobInterface.File)); }
        if (_.name != null && unsafe { Bun__FormData__wtfStringLen(_.name) } > 0) {
            const cloned = unsafe { Bun__FormData__wtfStringClone(_.name) };
            unsafe { Bun__FormData__blobSetNameFromWtf(duped, cloned); }
        }
        const js_obj = unsafe { Bun__FormData__blobCreateJs(heap, duped) };
        if (_.object != null) {
            unsafe { Bun__FormData__weakObjectDrop(_.object); }
        }
        _.object = unsafe { Bun__FormData__weakObjectDowngrade(js_obj) };
        return js_obj;
    }

    ~init() {
        if (_.object != null) {
            const w = _.object;
            _.object = null;
            unsafe { Bun__FormData__weakObjectDrop(w); }
        }
        if (_.name != null) {
            const n = _.name;
            _.name = null;
            unsafe { Bun__FormData__wtfStringDrop(n); }
        }
        if (_.blob != null) {
            const b = _.blob;
            _.blob = null;
            unsafe { Bun__FormData__blobDrop(b); }
        }
    }
}

/// Owned FormData entry value (either WTFString or ref-counted File).
pub struct Value {
    tag: ValueTag = .String,
    str_handle: WTFStringHandle = null,
    file_handle: *!? = null,

    static fn fromString(move s: OwnedWTFString): Value {
        let owned = move s;
        return Value{ tag: .String, str_handle: owned.take(), file_handle: null };
    }

    static fn file(blob: RefCountedBlobHandle, move name: OwnedWTFString): Value {
        let owned = move name;
        const f = File.create(blob, owned.take(), null);
        return Value{ tag: .File, str_handle: null, file_handle: f };
    }

    static fn convert(cx: JsScopeHandle, value: JSValue, filename: JSValue?): Value!FormDataError {
        const blob = unsafe { Bun__FormData__blobFromJs(value) };
        if (blob == null) {
            if (filename != null) {
                const heap = unsafe { Bun__FormData__scopeHeap(cx) };
                const msg = "Expected argument to be a Blob.";
                unsafe { Bun__FormData__heapTypeError(heap, msg.ptr, msg.len); }
                return error.TypeError;
            }
            let out_str: WTFStringHandle = null;
            if (!unsafe { Bun__FormData__stringConvertUsv(cx, value, &out_str) }) return error.JsThrown;
            return Value{ tag: .String, str_handle: out_str, file_handle: null };
        }
        let name_h: WTFStringHandle = null;
        let weak_h: WeakObjectHandle = null;
        let has_filename = false;
        if (fn_val := filename) {
            if (!unsafe { Bun__FormData__isUndefined(fn_val) }) {
                has_filename = true;
                if (!unsafe { Bun__FormData__stringConvertUsv(cx, fn_val, &name_h) }) {
                    unsafe { Bun__FormData__blobDrop(blob); }
                    return error.JsThrown;
                }
            }
        }
        if (!has_filename) {
            if (!unsafe { Bun__FormData__wtfStringFromBlobName(blob, &name_h) }) {
                unsafe { Bun__FormData__blobDrop(blob); }
                return error.JsThrown;
            }
            const iface = unsafe { Bun__FormData__blobGetInterface(blob) };
            if (iface == @intFromEnum(BlobInterface.File) && unsafe { Bun__FormData__isObject(value) }) {
                weak_h = unsafe { Bun__FormData__weakObjectDowngrade(value) };
            }
        }
        const f = File.create(blob, name_h, weak_h);
        return Value{ tag: .File, str_handle: null, file_handle: f };
    }

    fn intoJs(*_, heap: JsHeapHandle): JSValue {
        if (_.tag == .String) {
            const h = _.str_handle;
            _.str_handle = null;
            return unsafe { Bun__FormData__heapAdoptString(heap, h) };
        }
        const f = _.file_handle;
        _.file_handle = null;
        const js_val = unsafe { Bun__FormData__fileToJs(f, heap) };
        if (f != null) {
            unsafe { Bun__FormData__fileUnref(f); }
        }
        return js_val;
    }

    fn prepare(heap: JsHeapHandle): PreparedValue {
        if (_.tag == .String) {
            return PreparedValue{
                tag: .String,
                prepared_str: unsafe { Bun__FormData__heapPrepareString(heap, _.str_handle) },
                file_handle: null,
            };
        }
        return PreparedValue{
            tag: .File,
            prepared_str: null,
            file_handle: unsafe { Bun__FormData__fileRef(_.file_handle) },
        };
    }

    fn releaseToHeap(*_, heap: JsHeapHandle): void!FormDataError {
        const tag_u8 = @intFromEnum(_.tag);
        const s = _.str_handle;
        const f = _.file_handle;
        _.str_handle = null;
        _.file_handle = null;
        if (!unsafe { Bun__FormData__heapReleaseValue(heap, tag_u8, s, f) }) return error.JsThrown;
    }

    ~init() {
        if (_.tag == .String) {
            if (_.str_handle != null) {
                const s = _.str_handle;
                _.str_handle = null;
                unsafe { Bun__FormData__wtfStringDrop(s); }
            }
        } else {
            if (_.file_handle != null) {
                const f = _.file_handle;
                _.file_handle = null;
                unsafe { Bun__FormData__fileUnref(f); }
            }
        }
    }
}

/// Prepared value detached from entry list borrow so JS allocation is safe.
struct PreparedValue {
    tag: ValueTag = .String,
    prepared_str: PreparedStringHandle = null,
    file_handle: *!? = null,

    fn finish(*_, heap: JsHeapHandle): JSValue {
        if (_.tag == .String) {
            const p = _.prepared_str;
            _.prepared_str = null;
            return unsafe { Bun__FormData__heapFinishString(heap, p) };
        }
        const f = _.file_handle;
        _.file_handle = null;
        const js_val = unsafe { Bun__FormData__fileToJs(f, heap) };
        if (f != null) {
            unsafe { Bun__FormData__fileUnref(f); }
        }
        return js_val;
    }

    ~init() {
        if (_.tag == .File && _.file_handle != null) {
            const f = _.file_handle;
            _.file_handle = null;
            unsafe { Bun__FormData__fileUnref(f); }
        }
    }
}

pub struct PairJS {
    name: JSValue,
    value: JSValue,
}

/// WebIDL `FormData` container with deterministic RAII entry list.
pub struct DOMFormData {
    entries: EntryVecHandle = null,

    static fn constructor(): DOMFormData {
        return DOMFormData{ entries: unsafe { Bun__FormData__entriesNew() } };
    }

    fn ensureEntries(*_) {
        if (_.entries == null) {
            _.entries = unsafe { Bun__FormData__entriesNew() };
        }
    }

    fn getLength(): u32 {
        if (_.entries == null) return 0;
        return u32(unsafe { Bun__FormData__entriesLen(_.entries) });
    }

    fn push(*_, move name: OwnedWTFString, move value: Value): void!FormDataError {
        _.ensureEntries();
        let n = move name;
        let v = move value;
        const name_h = n.take();
        const tag_u8 = @intFromEnum(v.tag);
        const s_h = v.str_handle;
        const f_h = v.file_handle;
        v.str_handle = null;
        v.file_handle = null;
        if (!unsafe { Bun__FormData__entriesPush(_.entries, name_h, tag_u8, s_h, f_h) }) {
            if (name_h != null) unsafe { Bun__FormData__wtfStringDrop(name_h); }
            if (s_h != null) unsafe { Bun__FormData__wtfStringDrop(s_h); }
            if (f_h != null) unsafe { Bun__FormData__fileUnref(f_h); }
            return error.OutOfMemory;
        }
    }

    fn prepareValueAt(heap: JsHeapHandle, index: usize): PreparedValue? {
        if (_.entries == null) return null;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        if (index >= len) return null;
        const tag_u8 = unsafe { Bun__FormData__entriesGetValueTag(_.entries, index) };
        if (tag_u8 == @intFromEnum(ValueTag.String)) {
            const s = unsafe { Bun__FormData__entriesGetValueStr(_.entries, index) };
            return PreparedValue{
                tag: .String,
                prepared_str: unsafe { Bun__FormData__heapPrepareString(heap, s) },
                file_handle: null,
            };
        }
        const f = unsafe { Bun__FormData__entriesGetValueFile(_.entries, index) };
        return PreparedValue{
            tag: .File,
            prepared_str: null,
            file_handle: unsafe { Bun__FormData__fileRef(f) },
        };
    }

    fn nameAndValueAt(heap: JsHeapHandle, index: usize): PairJS? {
        if (_.entries == null) return null;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        if (index >= len) return null;
        const name_h = unsafe { Bun__FormData__entriesGetName(_.entries, index) };
        const prep_name = unsafe { Bun__FormData__heapPrepareString(heap, name_h) };
        let prep_val_opt = _.prepareValueAt(heap, index);
        if (prep_val_opt == null) return null;
        let prep_val = move prep_val_opt.?;
        const js_name = unsafe { Bun__FormData__heapFinishString(heap, prep_name) };
        const js_val = prep_val.finish(heap);
        return PairJS{ name: js_name, value: js_val };
    }

    fn memoryCost(): usize {
        if (_.entries == null) return 0;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        let total = unsafe { Bun__FormData__entriesSliceBytes(_.entries) };
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const name_h = unsafe { Bun__FormData__entriesGetName(_.entries, i) };
            total += unsafe { Bun__FormData__wtfStringByteLen(name_h) };
            const tag_u8 = unsafe { Bun__FormData__entriesGetValueTag(_.entries, i) };
            if (tag_u8 == @intFromEnum(ValueTag.String)) {
                const s = unsafe { Bun__FormData__entriesGetValueStr(_.entries, i) };
                total += unsafe { Bun__FormData__wtfStringByteLen(s) };
            } else {
                const f = unsafe { Bun__FormData__entriesGetValueFile(_.entries, i) };
                total += unsafe { Bun__FormData__fileEstimatedSize(f) };
            }
        }
        return total;
    }

    fn append(*_, cx: JsScopeHandle, move name: OwnedWTFString, value: JSValue, filename: JSValue?): void!FormDataError {
        let converted = Value.convert(cx, value, filename)?;
        return _.push(move name, move converted);
    }

    fn set(*_, cx: JsScopeHandle, move name: OwnedWTFString, value: JSValue, filename: JSValue?): void!FormDataError {
        let converted = Value.convert(cx, value, filename)?;
        _.ensureEntries();
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        let first_idx: usize? = null;
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const entry_name = unsafe { Bun__FormData__entriesGetName(_.entries, i) };
            if (name.eqCodeUnits(entry_name)) {
                first_idx = i;
                break;
            }
        }
        if (first := first_idx) {
            const heap = unsafe { Bun__FormData__scopeHeap(cx) };
            let n = move name;
            let v = move converted;
            const new_name = n.take();
            const new_tag = @intFromEnum(v.tag);
            const new_str = v.str_handle;
            const new_file = v.file_handle;
            v.str_handle = null;
            v.file_handle = null;

            let old_name: WTFStringHandle = null;
            let old_tag: u8 = 0;
            let old_str: WTFStringHandle = null;
            let old_file: *!? = null;
            unsafe {
                Bun__FormData__entriesReplace(
                    _.entries,
                    first,
                    new_name,
                    new_tag,
                    new_str,
                    new_file,
                    &old_name,
                    &old_tag,
                    &old_str,
                    &old_file,
                );
            }
            let scan = first + 1;
            while (scan < unsafe { Bun__FormData__entriesLen(_.entries) }) {
                const cur_name = unsafe { Bun__FormData__entriesGetName(_.entries, scan) };
                if (unsafe { Bun__FormData__wtfStringEqCodeUnits(cur_name, old_name) }) {
                    let rem_name: WTFStringHandle = null;
                    let rem_tag: u8 = 0;
                    let rem_str: WTFStringHandle = null;
                    let rem_file: *!? = null;
                    unsafe {
                        Bun__FormData__entriesRemoveAt(_.entries, scan, &rem_name, &rem_tag, &rem_str, &rem_file);
                    }
                    if (rem_name != null) unsafe { Bun__FormData__wtfStringDrop(rem_name); }
                    if (!unsafe { Bun__FormData__heapReleaseValue(heap, rem_tag, rem_str, rem_file) }) {
                        if (old_name != null) unsafe { Bun__FormData__wtfStringDrop(old_name); }
                        * = unsafe { Bun__FormData__heapReleaseValue(heap, old_tag, old_str, old_file) };
                        return error.JsThrown;
                    }
                } else {
                    scan += 1;
                }
            }
            if (old_name != null) unsafe { Bun__FormData__wtfStringDrop(old_name); }
            if (!unsafe { Bun__FormData__heapReleaseValue(heap, old_tag, old_str, old_file) }) return error.JsThrown;
        } else {
            return _.push(move name, move converted);
        }
    }

    fn delete(*_, heap: JsHeapHandle, name_text: JSString): void!FormDataError {
        let name_h: WTFStringHandle = null;
        if (!unsafe { Bun__FormData__textResolve(heap, name_text, &name_h) }) return error.JsThrown;
        const name = OwnedWTFString.adopt(name_h);
        if (_.entries == null) return;
        let scan: usize = 0;
        while (scan < unsafe { Bun__FormData__entriesLen(_.entries) }) {
            const cur_name = unsafe { Bun__FormData__entriesGetName(_.entries, scan) };
            if (name.eqCodeUnits(cur_name)) {
                let rem_name: WTFStringHandle = null;
                let rem_tag: u8 = 0;
                let rem_str: WTFStringHandle = null;
                let rem_file: *!? = null;
                unsafe {
                    Bun__FormData__entriesRemoveAt(_.entries, scan, &rem_name, &rem_tag, &rem_str, &rem_file);
                }
                if (rem_name != null) unsafe { Bun__FormData__wtfStringDrop(rem_name); }
                if (!unsafe { Bun__FormData__heapReleaseValue(heap, rem_tag, rem_str, rem_file) }) return error.JsThrown;
            } else {
                scan += 1;
            }
        }
    }

    fn get(heap: JsHeapHandle, name_text: JSString): JSValue!FormDataError {
        let name_h: WTFStringHandle = null;
        if (!unsafe { Bun__FormData__textResolve(heap, name_text, &name_h) }) return error.JsThrown;
        const name = OwnedWTFString.adopt(name_h);
        if (_.entries == null) return JSVALUE_NULL;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const cur_name = unsafe { Bun__FormData__entriesGetName(_.entries, i) };
            if (name.eqCodeUnits(cur_name)) {
                let prep_opt = _.prepareValueAt(heap, i);
                if (prep_opt != null) {
                    let prep = move prep_opt.?;
                    return prep.finish(heap);
                }
            }
        }
        return JSVALUE_NULL;
    }

    fn getAll(heap: JsHeapHandle, name_text: JSString): JSArray!FormDataError {
        let name_h: WTFStringHandle = null;
        if (!unsafe { Bun__FormData__textResolve(heap, name_text, &name_h) }) return error.JsThrown;
        const name = OwnedWTFString.adopt(name_h);
        let arr: JSArray = JSVALUE_UNDEFINED;
        if (!unsafe { Bun__FormData__createArray(heap, 0, &arr) }) return error.JsThrown;
        if (_.entries == null) return arr;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        let out_idx: u32 = 0;
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const cur_name = unsafe { Bun__FormData__entriesGetName(_.entries, i) };
            if (name.eqCodeUnits(cur_name)) {
                let prep_opt = _.prepareValueAt(heap, i);
                if (prep_opt != null) {
                    let prep = move prep_opt.?;
                    const js_val = prep.finish(heap);
                    if (!unsafe { Bun__FormData__arrayPutIndex(heap, arr, out_idx, js_val) }) return error.JsThrown;
                    out_idx += 1;
                }
            }
        }
        return arr;
    }

    fn has(heap: JsHeapHandle, name_text: JSString): bool!FormDataError {
        let name_h: WTFStringHandle = null;
        if (!unsafe { Bun__FormData__textResolve(heap, name_text, &name_h) }) return error.JsThrown;
        const name = OwnedWTFString.adopt(name_h);
        if (_.entries == null) return false;
        const len = unsafe { Bun__FormData__entriesLen(_.entries) };
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const cur_name = unsafe { Bun__FormData__entriesGetName(_.entries, i) };
            if (name.eqCodeUnits(cur_name)) return true;
        }
        return false;
    }

    fn entriesIter(this_wrapper: JsWrapperHandle, heap: JsHeapHandle): JsWrapperHandle {
        return FormDataIterator.create(this_wrapper, heap, .Entries);
    }

    fn keysIter(this_wrapper: JsWrapperHandle, heap: JsHeapHandle): JsWrapperHandle {
        return FormDataIterator.create(this_wrapper, heap, .Keys);
    }

    fn valuesIter(this_wrapper: JsWrapperHandle, heap: JsHeapHandle): JsWrapperHandle {
        return FormDataIterator.create(this_wrapper, heap, .Values);
    }

    fn forEach(*_, this_wrapper: JsWrapperHandle, cx: JsScopeHandle, callback: JSValue, this_arg: JSValue): void!FormDataError {
        const self_ptr: *!? = unsafe { @ptrCast(_) };
        if (!unsafe { Bun__FormData__webidlForEach(cx, this_wrapper, callback, this_arg, self_ptr) }) return error.JsThrown;
    }

    fn toJson(*_, heap: JsHeapHandle): JSObject!FormDataError {
        if (_.getLength() == 0) {
            return unsafe { Bun__FormData__heapCreateEmptyObject(heap) };
        }
        let obj: JSObject = JSVALUE_UNDEFINED;
        const self_ptr: *!? = unsafe { @ptrCast(_) };
        if (!unsafe { Bun__FormData__webidlGroupByName(heap, self_ptr, &obj) }) return error.JsThrown;
        return obj;
    }

    ~init() {
        if (_.entries != null) {
            const e = _.entries;
            _.entries = null;
            unsafe { Bun__FormData__entriesDrop(e); }
        }
    }
}

pub struct FormDataIterator {
    kind: IterationKind = .Entries,
    index: usize = 0,

    static fn create(target: JsWrapperHandle, heap: JsHeapHandle, kind: IterationKind): JsWrapperHandle {
        return unsafe { Bun__FormDataIterator__create(target, heap, @intFromEnum(kind)) };
    }

    fn next(*_, this_wrapper: JsWrapperHandle, heap: JsHeapHandle): JSObject!FormDataError {
        const target_ptr = unsafe { Bun__FormDataIterator__getTarget(this_wrapper, heap) };
        if (target_ptr == null) {
            return unsafe { Bun__FormData__heapCreateIteratorResult(heap, false, JSVALUE_UNDEFINED) };
        }
        const form: *DOMFormData! = unsafe { @ptrCast(@alignCast(target_ptr)) };
        const idx = _.index;
        _.index += 1;

        let has_val = false;
        let out_val: JSValue = JSVALUE_UNDEFINED;
        if (_.kind == .Keys) {
            if (form.entries != null && idx < unsafe { Bun__FormData__entriesLen(form.entries) }) {
                const name_h = unsafe { Bun__FormData__entriesGetName(form.entries, idx) };
                const prep = unsafe { Bun__FormData__heapPrepareString(heap, name_h) };
                out_val = unsafe { Bun__FormData__heapFinishString(heap, prep) };
                has_val = true;
            }
        } else if (_.kind == .Values) {
            let prep_opt = form.prepareValueAt(heap, idx);
            if (prep_opt != null) {
                let prep = move prep_opt.?;
                out_val = prep.finish(heap);
                has_val = true;
            }
        } else {
            if (pair := form.nameAndValueAt(heap, idx)) {
                if (!unsafe { Bun__FormData__heapCreatePair(this_wrapper, heap, pair.name, pair.value, &out_val) }) {
                    return error.JsThrown;
                }
                has_val = true;
            }
        }
        if (!has_val) {
            unsafe { Bun__FormDataIterator__clearTarget(this_wrapper); }
        }
        return unsafe { Bun__FormData__heapCreateIteratorResult(heap, has_val, out_val) };
    }
}
