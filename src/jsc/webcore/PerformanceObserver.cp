// Source: bun-v1.5.0 src/jsc/webcore/PerformanceObserver.rs | Eco: bun-only

//! https://w3c.github.io/performance-timeline/#the-performanceobserver-interface

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JsObject = *!?;
pub type JsArray = *!?;
pub type JsCallable = *!?;
pub type JsAtomString = *!?;
pub type JsStructure = *!?;
pub type OwnerContextHandle = *!?;
pub type JsRefHandle = *!?;
pub type PerformanceHandle = *!?;
pub type PerformanceEntryHandle = *!?;
pub type PerformanceObserverObject = *!?;
pub type PerformanceObserverEntryListObject = *!?;
pub type QueuedEntriesHandle = *!?;
pub type SequenceHandle = *!?;

pub const DOM_EXCEPTION_INVALID_MODIFICATION: u8 = 13;

pub err PerfObserverError {
    Thrown,
    Stopped,
    InvalidModification,
    TypeError,
    OutOfMemory,
}

pub enum EntryType: u8 {
    mark = 0,
    measure = 1,
    resource = 2,
    navigation = 3,

    static fn parse(heap: JsHeap, entry_name: JsAtomString): EntryType? {
        let out_tag: u8 = 0;
        const ok = unsafe { PerfObs__EntryType__parse(heap, entry_name, &out_tag) };
        if (!ok) return null;
        if (out_tag == 0) return EntryType.mark;
        if (out_tag == 1) return EntryType.measure;
        if (out_tag == 2) return EntryType.resource;
        if (out_tag == 3) return EntryType.navigation;
        return null;
    }

    fn toJs(heap: JsHeap): JsLocal! {
        let out_val: JsLocal = 0;
        const code = unsafe { PerfObs__EntryType__toJs(heap, @intFromEnum(_), &out_val) };
        if (code != 0) return mapObsErr(code);
        return out_val;
    }
}

pub struct EntryTypes {
    mask: u8 = 0,

    fn with(kind: EntryType): EntryTypes {
        const shift: u3 = @intCast(@intFromEnum(kind));
        return EntryTypes{ mask: _.mask | (@as(u8, 1) << shift) };
    }

    fn contains(kind: EntryType): bool {
        return _.with(kind).mask == _.mask;
    }

    fn isEmpty(): bool {
        return _.mask == 0;
    }
}

/// The spec's observer type.
pub enum ObserverType: u8 {
    /// `observe({ entryTypes })`
    multiple_types = 0,
    /// `observe({ type })`
    single_type = 1,
}

pub struct PerformanceObserverInit {
    buffered: bool = false,
}

pub @c {
    fn PerfObs__EntryType__parse(heap: JsHeap, name: JsAtomString, out_tag: *u8!): bool;
    fn PerfObs__EntryType__toJs(heap: JsHeap, tag: u8, out_val: *JsLocal!): u8;
    fn PerfObs__Entry__kind(entry: PerformanceEntryHandle): u8;
    fn PerfObs__Entry__atom(entry: PerformanceEntryHandle): usize;
    fn PerfObs__Entry__clone(entry: PerformanceEntryHandle): PerformanceEntryHandle;
    fn PerfObs__Entry__release(entry: PerformanceEntryHandle);

    fn PerfObs__Queued__create(): QueuedEntriesHandle;
    fn PerfObs__Queued__destroy(q: QueuedEntriesHandle);
    fn PerfObs__Queued__isEmpty(q: QueuedEntriesHandle): bool;
    fn PerfObs__Queued__len(q: QueuedEntriesHandle): usize;
    fn PerfObs__Queued__at(q: QueuedEntriesHandle, index: usize): PerformanceEntryHandle;
    fn PerfObs__Queued__push(q: QueuedEntriesHandle, entry: PerformanceEntryHandle);
    fn PerfObs__Queued__sortChronological(q: QueuedEntriesHandle);
    fn PerfObs__Queued__createJsArray(
        realm: JsHeap,
        q: QueuedEntriesHandle,
        out_arr: *JsArray!,
    ): u8;
    fn PerfObs__Queued__createFilteredJsArray(
        realm: JsHeap,
        q: QueuedEntriesHandle,
        has_kind: bool,
        kind: u8,
        has_name: bool,
        name_atom: usize,
        out_arr: *JsArray!,
    ): u8;

    fn PerfObs__OwnerContext__isStopped(ctx: OwnerContextHandle): bool;
    fn PerfObs__OwnerContext__isJsExecutionForbidden(ctx: OwnerContextHandle): bool;
    fn PerfObs__OwnerContext__enterScope(ctx: OwnerContextHandle): JsScope;
    fn PerfObs__OwnerContext__exitScope(ctx: OwnerContextHandle, cx: JsScope);
    fn PerfObs__OwnerContext__callCallback(
        ctx: OwnerContextHandle,
        cx: JsScope,
        callback: JsCallable,
        this_val: JsLocal,
        list_val: JsLocal,
    ): u8;
    fn PerfObs__OwnerContext__release(ctx: OwnerContextHandle);

    fn PerfObs__JsRef__empty(): JsRefHandle;
    fn PerfObs__JsRef__tryGetWrapper(ref_handle: JsRefHandle, heap: JsHeap): PerformanceObserverObject;
    fn PerfObs__JsRef__release(ref_handle: JsRefHandle);

    fn PerfObs__JsScope__heap(cx: JsScope): JsHeap;
    fn PerfObs__JsScope__inRealmOf(cx: JsScope, callable: JsCallable): JsScope;
    fn PerfObs__JsScope__exitRealm(cx: JsScope);
    fn PerfObs__WeakDomContext__isJsExecutionForbidden(heap: JsHeap): bool;
    fn PerfObs__WeakDomContext__createObserver(
        heap: JsHeap,
        structure: JsStructure,
        callback: JsCallable,
    ): PerformanceObserverObject;

    fn PerfObs__JsLocal__downcastObject(val: JsLocal): JsObject;
    fn PerfObs__JsLocal__isUndefined(val: JsLocal): bool;
    fn PerfObs__JsLocal__toAtomString(cx: JsScope, val: JsLocal, out_atom: *JsAtomString!): u8;
    fn PerfObs__JsAtomString__atom(name: JsAtomString): usize;
    fn PerfObs__JsObject__getNamed(
        cx: JsScope,
        obj: JsObject,
        name_ptr: [*]const u8!,
        name_len: usize,
        out_val: *JsLocal!,
    ): u8;
    fn PerfObs__JsObject__getTypeBuiltin(cx: JsScope, obj: JsObject, out_val: *JsLocal!): u8;

    fn PerfObs__Sequence__open(heap: JsHeap, val: JsLocal, out_seq: *SequenceHandle!): u8;
    fn PerfObs__Sequence__next(
        seq: SequenceHandle,
        cx: JsScope,
        out_val: *JsLocal!,
        out_done: *bool!,
    ): u8;
    fn PerfObs__Sequence__destroy(seq: SequenceHandle);

    fn PerfObs__JsHeap__asyncLocalStores(heap: JsHeap, out_has: *bool!): JsLocal;
    fn PerfObs__JsHeap__throwDomException(
        heap: JsHeap,
        code: u8,
        msg_ptr: [*]const u8!,
        msg_len: usize,
    );
    fn PerfObs__JsHeap__throwTypeError(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize);
    fn PerfObs__JsHeap__createSupportedEntryTypesArray(heap: JsHeap, out_arr: *JsArray!): u8;

    fn PerfObs__js__setAsyncContext(this_obj: PerformanceObserverObject, heap: JsHeap, stores: JsLocal);
    fn PerfObs__js__clearAsyncContext(this_obj: PerformanceObserverObject);
    fn PerfObs__js__asyncContext(
        this_obj: PerformanceObserverObject,
        heap: JsHeap,
        out_has: *bool!,
    ): JsLocal;
    fn PerfObs__js__callback(this_obj: PerformanceObserverObject, heap: JsHeap): JsCallable;
    fn PerfObs__js__performance(this_obj: PerformanceObserverObject, heap: JsHeap): PerformanceHandle;
    fn PerfObs__js__realm(this_obj: PerformanceObserverObject, heap: JsHeap): JsHeap;
    fn PerfObs__js__asValue(this_obj: PerformanceObserverObject): JsLocal;
    fn PerfObs__js__payload(this_obj: PerformanceObserverObject): *PerformanceObserver!;

    fn PerfObs__Performance__register(
        perf: PerformanceHandle,
        heap: JsHeap,
        observer: PerformanceObserverObject,
        out_id: *u64!,
    ): u8;
    fn PerfObs__Performance__unregister(perf: PerformanceHandle, heap: JsHeap, id: u64);
    fn PerfObs__Performance__copyBufferedEntries(
        perf: PerformanceHandle,
        kind: u8,
        dst_queue: QueuedEntriesHandle,
    );

    fn PerfObs__EntryList__intoJs(heap: JsHeap, entries: QueuedEntriesHandle): JsLocal;
    fn PerfObs__EntryList__realm(this_list: PerformanceObserverEntryListObject, heap: JsHeap): JsHeap;
}

fn mapObsErr(code: u8): PerfObserverError {
    if (code == 1) return PerfObserverError.Thrown;
    if (code == 2) return PerfObserverError.Stopped;
    if (code == 3) return PerfObserverError.InvalidModification;
    if (code == 4) return PerfObserverError.TypeError;
    return PerfObserverError.OutOfMemory;
}

/// RAII container for queued `PerformanceEntry` references.
pub struct QueuedEntries {
    raw: QueuedEntriesHandle = null,

    static fn init(): QueuedEntries {
        return QueuedEntries{ raw: unsafe { PerfObs__Queued__create() } };
    }

    fn isEmpty(): bool {
        if (_.raw == null) return true;
        return unsafe { PerfObs__Queued__isEmpty(_.raw) };
    }

    fn push(*_, entry: PerformanceEntryHandle) {
        if (_.raw == null) {
            _.raw = unsafe { PerfObs__Queued__create() };
        }
        if (_.raw != null && entry != null) {
            const cloned = unsafe { PerfObs__Entry__clone(entry) };
            unsafe { PerfObs__Queued__push(_.raw, cloned); }
        }
    }

    fn take(*_): QueuedEntries {
        const taken = _.raw;
        _.raw = null;
        return QueuedEntries{ raw: taken };
    }

    fn clear(*_) {
        if (_.raw != null) {
            unsafe { PerfObs__Queued__destroy(_.raw); }
            _.raw = null;
        }
    }

    fn sortChronological(*_) {
        if (_.raw != null) {
            unsafe { PerfObs__Queued__sortChronological(_.raw); }
        }
    }

    ~init() {
        _.clear();
    }
}

struct OwnedSequence {
    raw: SequenceHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe { PerfObs__Sequence__destroy(_.raw); }
            _.raw = null;
        }
    }
}

fn readEntryTypes(cx: JsScope, options: JsObject): EntryTypes?! {
    const key = "entryTypes";
    let names: JsLocal = 0;
    const get_code = unsafe { PerfObs__JsObject__getNamed(cx, options, key.ptr, key.len, &names) };
    if (get_code != 0) return mapObsErr(get_code);
    if (unsafe { PerfObs__JsLocal__isUndefined(names) }) {
        return null;
    }
    const heap = unsafe { PerfObs__JsScope__heap(cx) };
    let seq_raw: SequenceHandle = null;
    const open_code = unsafe { PerfObs__Sequence__open(heap, names, &seq_raw) };
    if (open_code != 0) return mapObsErr(open_code);
    const seq = OwnedSequence{ raw: seq_raw };
    let kinds = EntryTypes{};
    while (true) {
        let item: JsLocal = 0;
        let done: bool = false;
        const next_code = unsafe { PerfObs__Sequence__next(seq.raw, cx, &item, &done) };
        if (next_code != 0) return mapObsErr(next_code);
        if (done) break;
        let atom_name: JsAtomString = null;
        const atom_code = unsafe { PerfObs__JsLocal__toAtomString(cx, item, &atom_name) };
        if (atom_code != 0) return mapObsErr(atom_code);
        if (parsed := EntryType.parse(heap, atom_name)) {
            kinds = kinds.with(parsed);
        }
    }
    return kinds;
}

fn readType(cx: JsScope, options: JsObject): JsAtomString?! {
    let name: JsLocal = 0;
    const get_code = unsafe { PerfObs__JsObject__getTypeBuiltin(cx, options, &name) };
    if (get_code != 0) return mapObsErr(get_code);
    if (unsafe { PerfObs__JsLocal__isUndefined(name) }) {
        return null;
    }
    let atom_name: JsAtomString = null;
    const atom_code = unsafe { PerfObs__JsLocal__toAtomString(cx, name, &atom_name) };
    if (atom_code != 0) return mapObsErr(atom_code);
    return atom_name;
}

pub struct PerformanceObserver {
    context: OwnerContextHandle = null,
    this_value: JsRefHandle = null,
    queued: QueuedEntries = QueuedEntries{},
    observed: EntryTypes = EntryTypes{},
    /// What `Performance.register` returned.
    registration: u64? = null,
    observer_type: ObserverType = ObserverType.multiple_types,

    /// ActiveObject::stop — the realm can outlive a `Bun.ModuleGraph`.
    fn stop(*_) {
        if (_.context == null) return;
        const cx = unsafe { PerfObs__OwnerContext__enterScope(_.context) };
        if (cx == null) return;
        defer unsafe { PerfObs__OwnerContext__exitScope(_.context, cx); }
        const heap = unsafe { PerfObs__JsScope__heap(cx) };
        const this_obj = unsafe { PerfObs__JsRef__tryGetWrapper(_.this_value, heap) };
        if (this_obj != null) {
            _.disconnect(this_obj, heap);
        }
    }

    fn queueIfObserved(*_, heap: JsHeap, entry: PerformanceEntryHandle): bool {
        const tag = unsafe { PerfObs__Entry__kind(entry) };
        const kind = if (tag == 0) EntryType.mark else if (tag == 1) EntryType.measure else if (tag == 2) EntryType.resource else EntryType.navigation;
        const is_observed = _.observed.contains(kind);
        if (is_observed) {
            if (_.queued.isEmpty()) {
                _.keepStores(heap);
            }
            _.queued.push(entry);
        }
        return is_observed;
    }

    /// What `AsyncLocalStorage` holds when the first of `queued` is made.
    fn keepStores(heap: JsHeap) {
        const this_obj = unsafe { PerfObs__JsRef__tryGetWrapper(_.this_value, heap) };
        if (this_obj == null) return;
        let has_stores: bool = false;
        const stores = unsafe { PerfObs__JsHeap__asyncLocalStores(heap, &has_stores) };
        if (has_stores) {
            unsafe { PerfObs__js__setAsyncContext(this_obj, heap, stores); }
        } else {
            unsafe { PerfObs__js__clearAsyncContext(this_obj); }
        }
    }

    static fn takeStores(this_obj: PerformanceObserverObject, heap: JsHeap): JsLocal? {
        let has_stores: bool = false;
        const stores = unsafe { PerfObs__js__asyncContext(this_obj, heap, &has_stores) };
        unsafe { PerfObs__js__clearAsyncContext(this_obj); }
        if (!has_stores) return null;
        return stores;
    }

    static fn deliver(this_obj: PerformanceObserverObject, cx: JsScope)! {
        const observer = unsafe { PerfObs__js__payload(this_obj) };
        let entries = unsafe { observer.queued.take() };
        const ctx = unsafe { observer.context };
        if (entries.isEmpty() || unsafe { PerfObs__OwnerContext__isStopped(ctx) } || unsafe { PerfObs__OwnerContext__isJsExecutionForbidden(ctx) }) {
            return;
        }
        const heap = unsafe { PerfObs__JsScope__heap(cx) };
        const callback = unsafe { PerfObs__js__callback(this_obj, heap) };
        if (callback == null) return;
        const realm_cx = unsafe { PerfObs__JsScope__inRealmOf(cx, callback) };
        if (realm_cx == null) return;
        defer unsafe { PerfObs__JsScope__exitRealm(realm_cx); }
        const realm_heap = unsafe { PerfObs__JsScope__heap(realm_cx) };
        if (unsafe { PerfObs__WeakDomContext__isJsExecutionForbidden(realm_heap) }) {
            return;
        }
        entries.sortChronological();
        const raw_entries = entries.raw;
        entries.raw = null;
        const list_val = unsafe { PerfObs__EntryList__intoJs(realm_heap, raw_entries) };
        const this_val = unsafe { PerfObs__js__asValue(this_obj) };
        const call_code = unsafe { PerfObs__OwnerContext__callCallback(ctx, realm_cx, callback, this_val, list_val) };
        if (call_code != 0) return mapObsErr(call_code);
    }

    fn refuseChange(heap: JsHeap, requested: ObserverType)! {
        if (_.registration != null && _.observer_type != requested) {
            const msg = "observer type can't be changed once registered";
            unsafe { PerfObs__JsHeap__throwDomException(heap, DOM_EXCEPTION_INVALID_MODIFICATION, msg.ptr, msg.len); }
            return PerfObserverError.InvalidModification;
        }
    }

    // ── bindings ──

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        callback: JsCallable,
    ): PerformanceObserverObject {
        return unsafe { PerfObs__WeakDomContext__createObserver(heap, structure, callback) };
    }

    fn observe(
        *_,
        this_obj: PerformanceObserverObject,
        cx: JsScope,
        init: PerformanceObserverInit,
        options: JsLocal,
    )! {
        let kinds: EntryTypes? = null;
        let kind_name: JsAtomString? = null;
        const obj = unsafe { PerfObs__JsLocal__downcastObject(options) };
        if (obj != null) {
            kinds = readEntryTypes(cx, obj)?;
            kind_name = readType(cx, obj)?;
        }
        const heap = unsafe { PerfObs__JsScope__heap(cx) };
        let next_kinds = EntryTypes{};
        let buffered: EntryType? = null;
        if (kinds != null && kind_name != null) {
            const msg = "either entryTypes or type must be provided";
            unsafe { PerfObs__JsHeap__throwTypeError(heap, msg.ptr, msg.len); }
            return PerfObserverError.TypeError;
        } else if (kinds == null && kind_name == null) {
            const msg = "no type or entryTypes were provided";
            unsafe { PerfObs__JsHeap__throwTypeError(heap, msg.ptr, msg.len); }
            return PerfObserverError.TypeError;
        } else if (k := kinds) {
            _.refuseChange(heap, ObserverType.multiple_types)?;
            if (k.isEmpty()) return;
            next_kinds = k;
        } else if (kn := kind_name) {
            _.refuseChange(heap, ObserverType.single_type)?;
            _.observer_type = ObserverType.single_type;
            if (parsed := EntryType.parse(heap, kn)) {
                next_kinds = _.observed.with(parsed);
                if (init.buffered) {
                    buffered = parsed;
                }
            } else {
                return;
            }
        }
        const performance = unsafe { PerfObs__js__performance(this_obj, heap) };
        if (performance == null) return;
        if (_.registration == null) {
            let id: u64 = 0;
            const reg_code = unsafe { PerfObs__Performance__register(performance, heap, this_obj, &id) };
            if (reg_code != 0) return mapObsErr(reg_code);
            _.registration = id;
        }
        _.observed = next_kinds;
        if (buf_kind := buffered) {
            if (_.queued.raw == null) {
                _.queued.raw = unsafe { PerfObs__Queued__create() };
            }
            if (_.queued.raw != null) {
                unsafe { PerfObs__Performance__copyBufferedEntries(performance, @intFromEnum(buf_kind), _.queued.raw); }
            }
            PerformanceObserver.deliver(this_obj, cx)?;
        }
    }

    fn disconnect(*_, this_obj: PerformanceObserverObject, heap: JsHeap) {
        if (id := _.registration) {
            _.registration = null;
            const performance = unsafe { PerfObs__js__performance(this_obj, heap) };
            if (performance != null) {
                unsafe { PerfObs__Performance__unregister(performance, heap, id); }
            }
        }
        _.queued.clear();
        unsafe { PerfObs__js__clearAsyncContext(this_obj); }
        _.observed = EntryTypes{};
    }

    fn takeRecords(*_, this_obj: PerformanceObserverObject, heap: JsHeap): JsArray! {
        const taken = _.queued.take();
        const realm = unsafe { PerfObs__js__realm(this_obj, heap) };
        let out_arr: JsArray = null;
        const code = unsafe { PerfObs__Queued__createJsArray(realm, taken.raw, &out_arr) };
        if (code != 0) return mapObsErr(code);
        return out_arr;
    }

    static fn getSupportedEntryTypes(heap: JsHeap): JsArray! {
        let out_arr: JsArray = null;
        const code = unsafe { PerfObs__JsHeap__createSupportedEntryTypesArray(heap, &out_arr) };
        if (code != 0) return mapObsErr(code);
        return out_arr;
    }

    ~init() {
        _.queued.clear();
        if (_.this_value != null) {
            unsafe { PerfObs__JsRef__release(_.this_value); }
            _.this_value = null;
        }
        if (_.context != null) {
            unsafe { PerfObs__OwnerContext__release(_.context); }
            _.context = null;
        }
    }
}

/// In chronological order.
pub struct PerformanceObserverEntryList {
    entries: QueuedEntries = QueuedEntries{},

    fn list(
        this_list: PerformanceObserverEntryListObject,
        heap: JsHeap,
        kind: JsAtomString?,
        name: JsAtomString?,
    ): JsArray! {
        let has_kind: bool = false;
        let kind_tag: u8 = 0;
        if (k := kind) {
            has_kind = true;
            if (parsed := EntryType.parse(heap, k)) {
                kind_tag = @intFromEnum(parsed);
            } else {
                kind_tag = 255;
            }
        }
        let has_name: bool = false;
        let name_atom: usize = 0;
        if (n := name) {
            has_name = true;
            name_atom = unsafe { PerfObs__JsAtomString__atom(n) };
        }
        const realm = unsafe { PerfObs__EntryList__realm(this_list, heap) };
        let out_arr: JsArray = null;
        const code = unsafe {
            PerfObs__Queued__createFilteredJsArray(
                realm,
                _.entries.raw,
                has_kind,
                kind_tag,
                has_name,
                name_atom,
                &out_arr,
            )
        };
        if (code != 0) return mapObsErr(code);
        return out_arr;
    }

    fn getEntries(this_list: PerformanceObserverEntryListObject, heap: JsHeap): JsArray! {
        const realm = unsafe { PerfObs__EntryList__realm(this_list, heap) };
        let out_arr: JsArray = null;
        const code = unsafe { PerfObs__Queued__createJsArray(realm, _.entries.raw, &out_arr) };
        if (code != 0) return mapObsErr(code);
        return out_arr;
    }

    fn getEntriesByType(
        this_list: PerformanceObserverEntryListObject,
        heap: JsHeap,
        kind: JsAtomString,
    ): JsArray! {
        return _.list(this_list, heap, kind, null);
    }

    fn getEntriesByName(
        this_list: PerformanceObserverEntryListObject,
        heap: JsHeap,
        name: JsAtomString,
        kind: JsAtomString?,
    ): JsArray! {
        return _.list(this_list, heap, kind, name);
    }

    ~init() {
        _.entries.clear();
    }
}
