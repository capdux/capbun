// Source: bun-v1.5.0 src/jsc/webcore/PerformanceEntry.rs | Eco: bun-only

//! https://w3c.github.io/performance-timeline/#the-performanceentry-interface and its subclasses

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JsObject = *!?;
pub type JsArray = *!?;
pub type JsString = *!?;
pub type JsAtomString = *!?;
pub type JsCallable = *!?;
pub type JsNewTarget = *!?;
pub type JsStructure = *!?;
pub type JsRefHandle = *!?;
pub type WTFStringHandle = *!?;
pub type RawMessageHandle = *!?;
pub type StringBuilderHandle = *!?;
pub type PerformanceEntryObject = *!?;
pub type PerformanceMarkObject = *!?;
pub type PerformanceMeasureObject = *!?;
pub type PerformanceEntryRc = *!?;

pub const PURPOSE_COPY: u8 = 0;

pub err PerfEntryError {
    Thrown,
    TypeError,
    DataClone,
    OutOfMemory,
}

pub enum EntryType: u8 {
    mark = 0,
    measure = 1,
    resource = 2,
    navigation = 3,

    static fn parse(heap: JsHeap, entry_name: JsAtomString): EntryType? {
        const target = unsafe { PerfEntry__JsAtomString__atom(entry_name) };
        let i: u8 = 0;
        while (i < 4) : (i += 1) {
            const candidate = unsafe { PerfEntry__EntryType__atom(heap, i) };
            if (candidate == target) {
                if (i == 0) return EntryType.mark;
                if (i == 1) return EntryType.measure;
                if (i == 2) return EntryType.resource;
                return EntryType.navigation;
            }
        }
        return null;
    }
}

pub struct PerformanceMarkOptions {
    start_time: f64? = null,
    detail: JsLocal = 0,
}

pub @c {
    fn PerfEntry__EntryType__atom(heap: JsHeap, kind: u8): usize;
    fn PerfEntry__JsAtomString__atom(name: JsAtomString): usize;
    fn PerfEntry__JsAtomString__toWtf(name: JsAtomString): WTFStringHandle;
    fn PerfEntry__JsAtomString__upcast(name: JsAtomString): JsString;

    fn PerfEntry__WTFString__clone(s: WTFStringHandle): WTFStringHandle;
    fn PerfEntry__WTFString__release(s: WTFStringHandle);
    fn PerfEntry__WTFString__rawPtr(s: WTFStringHandle): usize;
    fn PerfEntry__WTFString__byteLength(s: WTFStringHandle): usize;

    fn PerfEntry__JsRef__empty(): JsRefHandle;
    fn PerfEntry__JsRef__release(r: JsRefHandle);
    fn PerfEntry__JsRef__tryGet(r: JsRefHandle, out_val: *JsLocal!): bool;

    fn PerfEntry__Message__createEmpty(): RawMessageHandle;
    fn PerfEntry__Message__destroy(msg: RawMessageHandle);
    fn PerfEntry__Message__write(
        msg: RawMessageHandle,
        cx: JsScope,
        detail: JsLocal,
        purpose: u8,
    ): u8;
    fn PerfEntry__Message__read(msg: RawMessageHandle, heap: JsHeap, out_val: *JsLocal!): u8;
    fn PerfEntry__Message__memoryCost(msg: RawMessageHandle): usize;

    fn PerfEntry__Performance__now(): f64;
    fn PerfEntry__JsScope__heap(cx: JsScope): JsHeap;
    fn PerfEntry__JsLocal__isUndefinedOrNull(val: JsLocal): bool;
    fn PerfEntry__JsLocal__null(): JsLocal;
    fn PerfEntry__JsLocal__undefined(): JsLocal;
    fn PerfEntry__JsLocal__number(n: f64): JsLocal;
    fn PerfEntry__JsLocal__toNumber(cx: JsScope, val: JsLocal, out_num: *f64!): u8;
    fn PerfEntry__JsLocal__downcastObject(val: JsLocal): JsObject;
    fn PerfEntry__JsLocal__asCallable(val: JsLocal): JsCallable;
    fn PerfEntry__JsLocal__equal(a: JsLocal, b: JsLocal): bool;

    fn PerfEntry__JsHeap__throwTypeError(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize);
    fn PerfEntry__JsHeap__createStringFromWtf(
        heap: JsHeap,
        s: WTFStringHandle,
        out_str: *JsString!,
    ): u8;
    fn PerfEntry__JsHeap__createEmptyObject(heap: JsHeap): JsObject;
    fn PerfEntry__JsHeap__utilInspectFunction(cx: JsScope, out_fn: *JsCallable!): u8;

    fn PerfEntry__JsObject__getNamed(
        cx: JsScope,
        obj: JsObject,
        key_ptr: [*]const u8!,
        key_len: usize,
        out_val: *JsLocal!,
    ): u8;
    fn PerfEntry__JsObject__getBuiltinName(cx: JsScope, obj: JsObject, out_val: *JsLocal!): u8;
    fn PerfEntry__JsObject__copyEnumerableExcludingInherited(
        cx: JsScope,
        obj: JsObject,
        out_copy: *JsObject!,
    ): u8;
    fn PerfEntry__JsObject__putDepth(cx: JsScope, obj: JsObject, depth: JsLocal);
    fn PerfEntry__JsObject__asValue(obj: JsObject): JsLocal;

    fn PerfEntry__JsCallable__call0(
        cx: JsScope,
        callable: JsCallable,
        this_val: JsLocal,
        out_res: *JsLocal!,
    ): u8;
    fn PerfEntry__JsCallable__call2(
        cx: JsScope,
        callable: JsCallable,
        this_val: JsLocal,
        arg0: JsLocal,
        arg1: JsLocal,
        out_res: *JsLocal!,
    ): u8;

    fn PerfEntry__StringBuilder__create(): StringBuilderHandle;
    fn PerfEntry__StringBuilder__destroy(sb: StringBuilderHandle);
    fn PerfEntry__StringBuilder__appendJsValueAsString(
        sb: StringBuilderHandle,
        cx: JsScope,
        val: JsLocal,
    ): u8;
    fn PerfEntry__StringBuilder__appendLchar(sb: StringBuilderHandle, ch: u8);
    fn PerfEntry__StringBuilder__toJsLocal(
        sb: StringBuilderHandle,
        cx: JsScope,
        out_val: *JsLocal!,
    ): u8;

    fn PerfEntry__js__name(this_obj: PerformanceEntryObject, heap: JsHeap): JsString;
    fn PerfEntry__js__setName(this_obj: PerformanceEntryObject, heap: JsHeap, name: JsString);
    fn PerfEntry__js__detail(
        this_obj: PerformanceEntryObject,
        heap: JsHeap,
        out_has: *bool!,
    ): JsLocal;
    fn PerfEntry__js__setDetail(this_obj: PerformanceEntryObject, heap: JsHeap, detail: JsLocal);
    fn PerfEntry__js__payload(this_obj: PerformanceEntryObject): *PerformanceEntry!;
    fn PerfEntry__js__createMarkObject(realm: JsHeap, entry: PerformanceEntryRc): PerformanceEntryObject;
    fn PerfEntry__js__createMeasureObject(realm: JsHeap, entry: PerformanceEntryRc): PerformanceEntryObject;
    fn PerfEntry__js__setWeakRef(this_obj: PerformanceEntryObject);
    fn PerfEntry__js__createArray(
        realm: JsHeap,
        entries: [*]const PerformanceEntryRc!,
        len: usize,
        out_arr: *JsArray!,
    ): u8;
    fn PerfEntry__js__entryToJson(
        heap: JsHeap,
        name: JsString,
        kind: u8,
        start_time: f64,
        duration: f64,
        out_val: *JsLocal!,
    ): u8;
    fn PerfEntry__js__userTimingToJson(
        heap: JsHeap,
        name: JsString,
        kind: u8,
        start_time: f64,
        duration: f64,
        detail: JsLocal,
        out_val: *JsLocal!,
    ): u8;

    fn PerfEntry__Mark__createFromNewTarget(
        cx: JsScope,
        new_target: JsNewTarget,
        name: JsAtomString,
        start_time: f64,
        detail_msg: RawMessageHandle,
        out_mark: *PerformanceMarkObject!,
    ): u8;
    fn PerfEntry__Mark__base(this_mark: PerformanceMarkObject): PerformanceEntryObject;
    fn PerfEntry__Measure__base(this_measure: PerformanceMeasureObject): PerformanceEntryObject;
}

fn mapEntryErr(code: u8): PerfEntryError {
    if (code == 1) return PerfEntryError.Thrown;
    if (code == 2) return PerfEntryError.TypeError;
    if (code == 3) return PerfEntryError.DataClone;
    return PerfEntryError.OutOfMemory;
}

/// RAII wrapper for a structured-cloned `detail` message.
pub struct DetailMessage {
    raw: RawMessageHandle = null,

    fn memoryCost(): usize {
        if (_.raw == null) return 0;
        return unsafe { PerfEntry__Message__memoryCost(_.raw) };
    }

    fn read(heap: JsHeap): JsLocal! {
        let out_val: JsLocal = 0;
        const code = unsafe { PerfEntry__Message__read(_.raw, heap, &out_val) };
        if (code != 0) return mapEntryErr(code);
        return out_val;
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { PerfEntry__Message__destroy(_.raw); }
            _.raw = null;
        }
    }

    ~init() {
        _.clear();
    }
}

/// RAII wrapper for an owned `WTFString` atom.
pub struct OwnedWtfString {
    raw: WTFStringHandle = null,

    fn atom(): usize {
        if (_.raw == null) return 0;
        return unsafe { PerfEntry__WTFString__rawPtr(_.raw) };
    }

    fn byteLength(): usize {
        if (_.raw == null) return 0;
        return unsafe { PerfEntry__WTFString__byteLength(_.raw) };
    }

    fn clone(): OwnedWtfString {
        if (_.raw == null) return OwnedWtfString{};
        return OwnedWtfString{ raw: unsafe { PerfEntry__WTFString__clone(_.raw) } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { PerfEntry__WTFString__release(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII wrapper for `JsRef`.
pub struct OwnedJsRef {
    raw: JsRefHandle = null,

    static fn empty(): OwnedJsRef {
        return OwnedJsRef{ raw: unsafe { PerfEntry__JsRef__empty() } };
    }

    fn tryGet(): JsLocal? {
        if (_.raw == null) return null;
        let out_val: JsLocal = 0;
        if (unsafe { PerfEntry__JsRef__tryGet(_.raw, &out_val) }) {
            return out_val;
        }
        return null;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { PerfEntry__JsRef__release(_.raw); }
            _.raw = null;
        }
    }
}

struct OwnedStringBuilder {
    raw: StringBuilderHandle = null,

    static fn init(): OwnedStringBuilder {
        return OwnedStringBuilder{ raw: unsafe { PerfEntry__StringBuilder__create() } };
    }

    fn appendJsValue(*_, cx: JsScope, val: JsLocal)! {
        const code = unsafe { PerfEntry__StringBuilder__appendJsValueAsString(_.raw, cx, val) };
        if (code != 0) return mapEntryErr(code);
    }

    fn appendLchar(*_, ch: u8) {
        unsafe { PerfEntry__StringBuilder__appendLchar(_.raw, ch); }
    }

    fn toJsLocal(cx: JsScope): JsLocal! {
        let out_val: JsLocal = 0;
        const code = unsafe { PerfEntry__StringBuilder__toJsLocal(_.raw, cx, &out_val) };
        if (code != 0) return mapEntryErr(code);
        return out_val;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { PerfEntry__StringBuilder__destroy(_.raw); }
            _.raw = null;
        }
    }
}

fn cloneDetail(cx: JsScope, detail: JsLocal): DetailMessage?! {
    if (unsafe { PerfEntry__JsLocal__isUndefinedOrNull(detail) }) {
        return null;
    }
    let msg = DetailMessage{ raw: unsafe { PerfEntry__Message__createEmpty() } };
    if (msg.raw == null) return PerfEntryError.OutOfMemory;
    const code = unsafe { PerfEntry__Message__write(msg.raw, cx, detail, PURPOSE_COPY) };
    if (code != 0) return mapEntryErr(code);
    return move msg;
}

pub struct PerformanceEntry {
    this_value: OwnedJsRef = OwnedJsRef{},
    /// An atom.
    name: OwnedWtfString = OwnedWtfString{},
    kind: EntryType = EntryType.mark,
    start_time: f64 = 0.0,
    duration: f64 = 0.0,
    detail: DetailMessage? = null,

    static fn create(
        name: JsAtomString,
        kind: EntryType,
        start: f64,
        end: f64,
        move detail: DetailMessage?,
    ): PerformanceEntry {
        return PerformanceEntry{
            this_value: OwnedJsRef.empty(),
            name: OwnedWtfString{ raw: unsafe { PerfEntry__JsAtomString__toWtf(name) } },
            kind: kind,
            start_time: start,
            duration: end - start,
            detail: move detail,
        };
    }

    static fn newMark(
        cx: JsScope,
        name: JsAtomString,
        options: PerformanceMarkOptions,
    ): PerformanceEntry! {
        let time: f64 = 0.0;
        if (t := options.start_time) {
            time = t;
        } else {
            time = unsafe { PerfEntry__Performance__now() };
        }
        if (time < 0.0) {
            const heap = unsafe { PerfEntry__JsScope__heap(cx) };
            const msg = "startTime cannot be negative";
            unsafe { PerfEntry__JsHeap__throwTypeError(heap, msg.ptr, msg.len); }
            return PerfEntryError.TypeError;
        }
        const detail = cloneDetail(cx, options.detail)?;
        return PerformanceEntry.create(name, EntryType.mark, time, time, move detail);
    }

    static fn newMeasure(
        cx: JsScope,
        name: JsAtomString,
        start: f64,
        end: f64,
        detail_val: JsLocal,
    ): PerformanceEntry! {
        const detail = cloneDetail(cx, detail_val)?;
        return PerformanceEntry.create(name, EntryType.measure, start, end, move detail);
    }

    fn getKind(): EntryType {
        return _.kind;
    }

    fn atom(): usize {
        return _.name.atom();
    }

    /// A number that is ordered as the start time is.
    fn chronological(): u64 {
        const sign: u64 = @as(u64, 1) << 63;
        // There is no -0 after the addition.
        const bits = @as(u64, @bitCast(_.start_time + 0.0));
        if ((bits & sign) == 0) {
            return bits | sign;
        }
        return ~bits;
    }

    fn memoryCost(): usize {
        let detail_cost: usize = 0;
        if (d := _.detail) {
            detail_cost = d.memoryCost();
        }
        return @sizeOf(PerformanceEntry) + _.name.byteLength() + detail_cost;
    }

    static fn createObject(
        entry_rc: PerformanceEntryRc,
        kind: EntryType,
        realm: JsHeap,
    ): PerformanceEntryObject {
        const object = if (kind == EntryType.mark)
            unsafe { PerfEntry__js__createMarkObject(realm, entry_rc) }
        else
            unsafe { PerfEntry__js__createMeasureObject(realm, entry_rc) };
        unsafe { PerfEntry__js__setWeakRef(object); }
        return object;
    }

    static fn createFirstObject(
        entry_rc: PerformanceEntryRc,
        kind: EntryType,
        realm: JsHeap,
        name: JsAtomString,
    ): PerformanceEntryObject {
        const object = PerformanceEntry.createObject(entry_rc, kind, realm);
        const js_name = unsafe { PerfEntry__JsAtomString__upcast(name) };
        unsafe { PerfEntry__js__setName(object, realm, js_name); }
        return object;
    }

    static fn createArray(
        realm: JsHeap,
        entries: []const PerformanceEntryRc,
    ): JsArray! {
        let out_arr: JsArray = null;
        const code = unsafe { PerfEntry__js__createArray(realm, entries.ptr, entries.len, &out_arr) };
        if (code != 0) return mapEntryErr(code);
        return out_arr;
    }

    static fn readDetail(this_obj: PerformanceEntryObject, heap: JsHeap): JsLocal! {
        let has_cached: bool = false;
        const cached = unsafe { PerfEntry__js__detail(this_obj, heap, &has_cached) };
        if (has_cached) return cached;
        const entry = unsafe { PerfEntry__js__payload(this_obj) };
        let val = unsafe { PerfEntry__JsLocal__null() };
        if (d := unsafe { entry.detail }) {
            val = d.read(heap)?;
        }
        unsafe { PerfEntry__js__setDetail(this_obj, heap, val); }
        return val;
    }

    static fn toJsonWithDetail(this_obj: PerformanceEntryObject, heap: JsHeap): JsLocal! {
        const entry = unsafe { PerfEntry__js__payload(this_obj) };
        const name = unsafe { entry.getName(this_obj, heap)? };
        const det = PerformanceEntry.readDetail(this_obj, heap)?;
        let out_val: JsLocal = 0;
        const code = unsafe {
            PerfEntry__js__userTimingToJson(
                heap,
                name,
                @intFromEnum(entry.kind),
                entry.start_time,
                entry.duration,
                det,
                &out_val,
            )
        };
        if (code != 0) return mapEntryErr(code);
        return out_val;
    }

    // ── bindings ──

    fn getName(this_obj: PerformanceEntryObject, heap: JsHeap): JsString! {
        const existing = unsafe { PerfEntry__js__name(this_obj, heap) };
        if (existing != null) return existing;
        const cloned = _.name.clone();
        let out_str: JsString = null;
        const code = unsafe { PerfEntry__JsHeap__createStringFromWtf(heap, cloned.raw, &out_str) };
        if (code != 0) return mapEntryErr(code);
        unsafe { PerfEntry__js__setName(this_obj, heap, out_str); }
        return out_str;
    }

    fn getEntryType(): EntryType {
        return _.kind;
    }

    fn getStartTime(): f64 {
        return _.start_time;
    }

    fn getDuration(): f64 {
        return _.duration;
    }

    fn toJson(this_obj: PerformanceEntryObject, heap: JsHeap): JsLocal! {
        const name = _.getName(this_obj, heap)?;
        let out_val: JsLocal = 0;
        const code = unsafe {
            PerfEntry__js__entryToJson(
                heap,
                name,
                @intFromEnum(_.kind),
                _.start_time,
                _.duration,
                &out_val,
            )
        };
        if (code != 0) return mapEntryErr(code);
        return out_val;
    }

    /// As in Node's lib/internal/perf/performance_entry.js.
    static fn inspectCustom(
        this_val: JsLocal,
        cx: JsScope,
        depth: JsLocal,
        options: JsLocal,
        inspect_arg: JsLocal,
    ): JsLocal! {
        let depth_num: f64 = 0.0;
        const d_code = unsafe { PerfEntry__JsLocal__toNumber(cx, depth, &depth_num) };
        if (d_code != 0) return mapEntryErr(d_code);
        const entry = unsafe { PerfEntry__JsLocal__downcastObject(this_val) };
        if (entry == null || depth_num < 0.0) {
            return this_val;
        }
        let name = unsafe { PerfEntry__JsLocal__undefined() };
        const ctor_key = "constructor";
        let ctor_val: JsLocal = 0;
        const ctor_code = unsafe { PerfEntry__JsObject__getNamed(cx, entry, ctor_key.ptr, ctor_key.len, &ctor_val) };
        if (ctor_code != 0) return mapEntryErr(ctor_code);
        const class_obj = unsafe { PerfEntry__JsLocal__downcastObject(ctor_val) };
        if (class_obj != null) {
            const proto_key = "prototype";
            let proto_val: JsLocal = 0;
            const proto_code = unsafe { PerfEntry__JsObject__getNamed(cx, class_obj, proto_key.ptr, proto_key.len, &proto_val) };
            if (proto_code != 0) return mapEntryErr(proto_code);
            if (unsafe { PerfEntry__JsLocal__equal(proto_val, this_val) }) {
                return this_val;
            }
            const name_code = unsafe { PerfEntry__JsObject__getBuiltinName(cx, class_obj, &name) };
            if (name_code != 0) return mapEntryErr(name_code);
        }
        let inspect_fn = unsafe { PerfEntry__JsLocal__asCallable(inspect_arg) };
        if (inspect_fn == null) {
            const fn_code = unsafe { PerfEntry__JsHeap__utilInspectFunction(cx, &inspect_fn) };
            if (fn_code != 0) return mapEntryErr(fn_code);
        }

        const heap = unsafe { PerfEntry__JsScope__heap(cx) };
        let inner_depth = unsafe { PerfEntry__JsLocal__null() };
        let inner_options: JsObject = null;
        const opts_obj = unsafe { PerfEntry__JsLocal__downcastObject(options) };
        if (opts_obj == null) {
            inner_options = unsafe { PerfEntry__JsHeap__createEmptyObject(heap) };
        } else {
            const cp_code = unsafe { PerfEntry__JsObject__copyEnumerableExcludingInherited(cx, opts_obj, &inner_options) };
            if (cp_code != 0) return mapEntryErr(cp_code);
            const depth_key = "depth";
            let opt_depth: JsLocal = 0;
            const od_code = unsafe { PerfEntry__JsObject__getNamed(cx, opts_obj, depth_key.ptr, depth_key.len, &opt_depth) };
            if (od_code != 0) return mapEntryErr(od_code);
            if (!unsafe { PerfEntry__JsLocal__isUndefinedOrNull(opt_depth) }) {
                let od_num: f64 = 0.0;
                const on_code = unsafe { PerfEntry__JsLocal__toNumber(cx, opt_depth, &od_num) };
                if (on_code != 0) return mapEntryErr(on_code);
                inner_depth = unsafe { PerfEntry__JsLocal__number(od_num - 1.0) };
            }
        }
        unsafe { PerfEntry__JsObject__putDepth(cx, inner_options, inner_depth); }

        const to_json_key = "toJSON";
        let to_json_val: JsLocal = 0;
        const tj_code = unsafe { PerfEntry__JsObject__getNamed(cx, entry, to_json_key.ptr, to_json_key.len, &to_json_val) };
        if (tj_code != 0) return mapEntryErr(tj_code);
        const to_json_fn = unsafe { PerfEntry__JsLocal__asCallable(to_json_val) };
        if (to_json_fn == null) {
            const err_msg = "this.toJSON is not a function";
            unsafe { PerfEntry__JsHeap__throwTypeError(heap, err_msg.ptr, err_msg.len); }
            return PerfEntryError.TypeError;
        }
        let json_res: JsLocal = 0;
        const entry_val = unsafe { PerfEntry__JsObject__asValue(entry) };
        const c0_code = unsafe { PerfEntry__JsCallable__call0(cx, to_json_fn, entry_val, &json_res) };
        if (c0_code != 0) return mapEntryErr(c0_code);
        let inspected: JsLocal = 0;
        const inner_val = unsafe { PerfEntry__JsObject__asValue(inner_options) };
        const undef = unsafe { PerfEntry__JsLocal__undefined() };
        const c2_code = unsafe { PerfEntry__JsCallable__call2(cx, inspect_fn, undef, json_res, inner_val, &inspected) };
        if (c2_code != 0) return mapEntryErr(c2_code);

        let text = OwnedStringBuilder.init();
        text.appendJsValue(cx, name)?;
        text.appendLchar(' ');
        text.appendJsValue(cx, inspected)?;
        return text.toJsLocal(cx);
    }

    ~init() {
        if (_.detail != null) {
            _.detail.?.clear();
            _.detail = null;
        }
    }
}

/// https://w3c.github.io/user-timing/#performancemark
pub struct PerformanceMark {
    static fn constructor(
        cx: JsScope,
        new_target: JsNewTarget,
        name: JsAtomString,
        options: PerformanceMarkOptions,
    ): PerformanceMarkObject! {
        let time: f64 = 0.0;
        if (t := options.start_time) {
            time = t;
        } else {
            time = unsafe { PerfEntry__Performance__now() };
        }
        if (time < 0.0) {
            const heap = unsafe { PerfEntry__JsScope__heap(cx) };
            const msg = "startTime cannot be negative";
            unsafe { PerfEntry__JsHeap__throwTypeError(heap, msg.ptr, msg.len); }
            return PerfEntryError.TypeError;
        }
        let detail = cloneDetail(cx, options.detail)?;
        let raw_detail: RawMessageHandle = null;
        if (detail != null) {
            raw_detail = detail.?.raw;
            detail.?.raw = null;
        }
        let out_mark: PerformanceMarkObject = null;
        const code = unsafe {
            PerfEntry__Mark__createFromNewTarget(cx, new_target, name, time, raw_detail, &out_mark)
        };
        if (code != 0) {
            if (raw_detail != null) {
                unsafe { PerfEntry__Message__destroy(raw_detail); }
            }
            return mapEntryErr(code);
        }
        const heap = unsafe { PerfEntry__JsScope__heap(cx) };
        const js_name = unsafe { PerfEntry__JsAtomString__upcast(name) };
        unsafe { PerfEntry__js__setName(PerfEntry__Mark__base(out_mark), heap, js_name); }
        return out_mark;
    }

    static fn getDetail(this_mark: PerformanceMarkObject, heap: JsHeap): JsLocal! {
        return PerformanceEntry.readDetail(unsafe { PerfEntry__Mark__base(this_mark) }, heap);
    }

    static fn toJson(this_mark: PerformanceMarkObject, heap: JsHeap): JsLocal! {
        return PerformanceEntry.toJsonWithDetail(unsafe { PerfEntry__Mark__base(this_mark) }, heap);
    }
}

/// https://w3c.github.io/user-timing/#performancemeasure
pub struct PerformanceMeasure {
    static fn getDetail(this_measure: PerformanceMeasureObject, heap: JsHeap): JsLocal! {
        return PerformanceEntry.readDetail(unsafe { PerfEntry__Measure__base(this_measure) }, heap);
    }

    static fn toJson(this_measure: PerformanceMeasureObject, heap: JsHeap): JsLocal! {
        return PerformanceEntry.toJsonWithDetail(unsafe { PerfEntry__Measure__base(this_measure) }, heap);
    }
}

/// Nothing makes one.
pub struct PerformanceResourceTiming {
    static fn getServerTiming(): JsArray! {
        unreachable;
    }

    static fn toJson(): JsObject! {
        unreachable;
    }
}

/// Nothing makes one.
pub struct PerformanceServerTiming {
    static fn toJson(): JsObject {
        unreachable;
    }
}
