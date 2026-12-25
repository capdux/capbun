// Source: bun-v1.5.0 src/jsc/webcore/Performance.rs | Eco: bun-only

//! https://w3c.github.io/hr-time/#the-performance-attribute, https://w3c.github.io/user-timing/

import * as ordered from "./ordered.cp";

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsGlobal = *!?;
pub type JsLocal = *!?;
pub type JsArray = *!?;
pub type JsObject = *!?;
pub type NameHandle = *!?;
pub type EntryHandle = *!?;
pub type ObserverHandle = *!?;
pub type PerfObject = *!?;
pub type PerfTimingObject = *!?;
pub type EventTargetBase = *!?;
pub type StrongPerfHandle = *!?;
pub type MarkedListHandle = *!?;
pub type Slot = u32;

pub err PerformanceError {
    TypeError,
    SyntaxError,
    JsException,
    OutOfMemory,
    Stopped,
}

pub enum PerformanceEntryType: u8 {
    Mark = 0,
    Measure = 1,
    Resource = 2,
    Navigation = 3,

    static fn parse(heap: JsHeap, name_handle: NameHandle): PerformanceEntryType? {
        let out_tag: u8 = 0;
        if (unsafe { js_PerformanceEntryType__parse(heap, name_handle, &out_tag) }) {
            return @enumFromInt(out_tag);
        }
        return null;
    }
}

pub enum EventName: u8 {
    ResourceTimingBufferFull = 0,
}

pub const TASK_TAG_PERFORMANCE_OBSERVERS: u32 = 1;
pub const CONTEXT_ID_NONE: u64 = 0;

pub @c {
    fn Bun__readOriginTimer(): u64;
    fn Bun__readOriginTimerStart(): f64;

    fn js_Performance__of(heap: JsHeap): PerfObject;
    fn js_Performance__create(heap: JsHeap, target: EventTargetBase, payload: *Performance!): PerfObject;
    fn js_Performance__base(this_obj: PerfObject): EventTargetBase;
    fn js_Performance__realm(this_obj: PerfObject, heap: JsHeap): JsHeap;
    fn js_Performance__payload(this_obj: PerfObject): (*Performance!)?;
    fn js_Performance__timing(this_obj: PerfObject, heap: JsHeap): PerfTimingObject;
    fn js_Performance__set_timing(this_obj: PerfObject, heap: JsHeap, timing: PerfTimingObject);
    fn js_Performance__to_json(heap: JsHeap, time_origin: f64, timing: PerfTimingObject, out_val: *JsLocal!): bool;
    fn js_Performance__enqueue_delivery_task(this_obj: PerfObject);
    fn js_Performance__throw_no_such_mark(cx: JsScope, name: NameHandle): bool;
    fn js_Performance__throw_type_error(heap: JsHeap);

    fn js_PerformanceTiming__create(realm: JsHeap): PerfTimingObject;
    fn js_PerformanceTiming__to_json(heap: JsHeap, out_val: *JsLocal!): bool;

    fn js_PerformanceEntryType__parse(heap: JsHeap, name: NameHandle, out_tag: *u8!): bool;
    fn js_PerformanceEntry__ref(entry: EntryHandle);
    fn js_PerformanceEntry__unref(entry: EntryHandle);
    fn js_PerformanceEntry__atom(entry: EntryHandle): usize;
    fn js_PerformanceEntry__start_time(entry: EntryHandle): f64;
    fn js_PerformanceEntry__chronological(entry: EntryHandle): f64;
    fn js_PerformanceEntry__memory_cost(entry: EntryHandle): usize;
    fn js_PerformanceEntry__new_mark(
        cx: JsScope,
        name: NameHandle,
        has_start_time: bool,
        start_time: f64,
        detail: JsLocal,
        out_entry: *EntryHandle!,
    ): bool;
    fn js_PerformanceEntry__new_measure(
        cx: JsScope,
        name: NameHandle,
        start_time: f64,
        end_time: f64,
        detail: JsLocal,
        out_entry: *EntryHandle!,
    ): bool;
    fn js_PerformanceEntry__create_array(
        realm: JsHeap,
        entries: *const EntryHandle!,
        len: usize,
        out_arr: *JsArray!,
    ): bool;
    fn js_PerformanceEntry__create_first_object(
        entry: EntryHandle,
        realm: JsHeap,
        name: NameHandle,
    ): JsObject;

    fn js_Name__atom(name: NameHandle): usize;

    fn js_EventTarget__in_realm(heap: JsHeap): EventTargetBase;
    fn js_EventTarget__keep(base: EventTargetBase, heap: JsHeap, val: JsLocal, out_slot: *Slot!): bool;
    fn js_EventTarget__release(base: EventTargetBase, heap: JsHeap, slot: Slot);
    fn js_EventTarget__kept(base: EventTargetBase, heap: JsHeap, slot: Slot): JsLocal;
    fn js_EventTarget__event_handler(base: EventTargetBase, heap: JsHeap, name: u8): JsLocal;
    fn js_EventTarget__set_event_handler(base: EventTargetBase, heap: JsHeap, name: u8, value: JsLocal): bool;

    fn js_PerformanceObserver__ref(obs: ObserverHandle);
    fn js_PerformanceObserver__unref(obs: ObserverHandle);
    fn js_PerformanceObserver__payload(obs_obj: JsObject): ObserverHandle;
    fn js_PerformanceObserver__queue_if_observed(obs: ObserverHandle, heap: JsHeap, entry: EntryHandle): bool;
    fn js_PerformanceObserver__deliver_with_context(obs_obj: JsObject, cx: JsScope): bool;

    fn js_StrongPerformance__new(this_obj: PerfObject, global: JsGlobal): StrongPerfHandle;
    fn js_StrongPerformance__release(handle: StrongPerfHandle);
    fn js_StrongPerformance__deliver(handle: StrongPerfHandle, global: JsGlobal): bool;

    fn js_MarkedList__create(): MarkedListHandle;
    fn js_MarkedList__destroy(list: MarkedListHandle);
    fn js_MarkedList__push(list: MarkedListHandle, val: JsLocal);
    fn js_MarkedList__len(list: MarkedListHandle): usize;
    fn js_MarkedList__get(list: MarkedListHandle, index: usize): JsObject;

    fn js_JsScope__heap(cx: JsScope): JsHeap;
}

pub enum MarkOrTimeTag: u8 {
    Time = 0,
    Mark = 1,
}

pub struct MarkOrTime {
    tag: MarkOrTimeTag = .Time,
    time: f64 = 0.0,
    mark: NameHandle = null,

    static fn fromTime(t: f64): MarkOrTime {
        return MarkOrTime{ tag: .Time, time: t, mark: null };
    }

    static fn fromMark(m: NameHandle): MarkOrTime {
        return MarkOrTime{ tag: .Mark, time: 0.0, mark: m };
    }
}

pub struct PerformanceMarkOptions {
    has_start_time: bool = false,
    start_time: f64 = 0.0,
    detail: JsLocal = null,
}

pub struct PerformanceMeasureOptions {
    start: MarkOrTime? = null,
    duration: f64? = null,
    end: MarkOrTime? = null,
    detail: JsLocal = null,
}

pub enum StartOrMeasureOptionsTag: u8 {
    Neither = 0,
    Mark = 1,
    Options = 2,
}

pub struct StartOrMeasureOptions {
    tag: StartOrMeasureOptionsTag = .Neither,
    mark: NameHandle = null,
    options: PerformanceMeasureOptions = PerformanceMeasureOptions{},
}

/// Recorded entry in `Buffer::by_name`, cross-referencing `Buffer::in_order` via `id`.
pub struct Recorded {
    id: u64 = 0,
    entry: EntryHandle = null,
}

/// SmallVec<[Recorded; 1]> for entries sharing the same name (non-empty when stored).
pub struct Namesakes {
    inline_buf: [1]Recorded = [Recorded{}],
    heap_ptr: ([*]Recorded!)? = null,
    heap_cap: usize = 0,
    len_val: usize = 0,

    static fn initSingle(rec: Recorded): Namesakes {
        return Namesakes{
            inline_buf: [rec],
            heap_ptr: null,
            heap_cap: 0,
            len_val: 1,
        };
    }

    fn spilled(): bool {
        return _.heap_ptr != null;
    }

    fn capacity(): usize {
        if (_.heap_ptr != null) return _.heap_cap;
        return 1;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const Recorded {
        if (p := _.heap_ptr) return unsafe { p[0.._.len_val] };
        return _.inline_buf[0.._.len_val];
    }

    fn atom(): usize {
        const s = _.slice();
        if (s.len == 0) return 0;
        return unsafe { js_PerformanceEntry__atom(s[0].entry) };
    }

    fn push(*_, rec: Recorded)!PerformanceError {
        if (_.heap_ptr == null) {
            if (_.len_val == 0) {
                _.inline_buf[0] = rec;
                _.len_val = 1;
                return;
            }
            let buf = unsafe { std.heap.c_allocator.alloc(Recorded, 4) catch return error.OutOfMemory };
            buf[0] = _.inline_buf[0];
            buf[1] = rec;
            _.heap_ptr = buf.ptr;
            _.heap_cap = 4;
            _.len_val = 2;
            return;
        }
        if (_.len_val == _.heap_cap) {
            const new_cap = _.heap_cap * 2;
            const buf = unsafe { std.heap.c_allocator.alloc(Recorded, new_cap) catch return error.OutOfMemory };
            const old = _.heap_ptr.?;
            unsafe {
                @memcpy(buf[0.._.len_val], old[0.._.len_val]);
                std.heap.c_allocator.free(old[0.._.heap_cap]);
            }
            _.heap_ptr = buf.ptr;
            _.heap_cap = new_cap;
        }
        unsafe { _.heap_ptr.?[_.len_val] = rec; }
        _.len_val += 1;
    }

    fn releaseEntriesAndFree(*_) {
        const s = _.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].entry != null) {
                unsafe { js_PerformanceEntry__unref(s[i].entry); }
            }
        }
        if (p := _.heap_ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.heap_cap]); }
            _.heap_ptr = null;
            _.heap_cap = 0;
        }
        _.len_val = 0;
    }

    ~init() {
        _.releaseEntriesAndFree();
    }
}

/// Slot in the open-addressing `ByNameTable`.
pub struct NameBucket {
    state: u8 = 0, // 0 = empty, 1 = occupied, 2 = tombstone
    hash_val: u64 = 0,
    atom_val: usize = 0,
    namesakes: Namesakes = Namesakes{},
}

fn perfHashAtom(atom: usize): u64 {
    let x: u64 = @intCast(atom);
    x ^= x >> 33;
    x *%= 0xff51afd7ed558ccd;
    x ^= x >> 33;
    x *%= 0xc4ceb9fe1a85ec53;
    x ^= x >> 33;
    return x;
}

/// Open-addressing hash table mapping `atom -> Namesakes` with deterministic `~init()`.
pub struct ByNameTable {
    buckets: ([*]NameBucket!)? = null,
    cap_val: usize = 0,
    len_val: usize = 0,
    tombstones: usize = 0,

    static fn init(): ByNameTable {
        return ByNameTable{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn capacity(): usize {
        return _.cap_val;
    }

    fn allocationSize(): usize {
        return _.cap_val * @sizeOf(NameBucket);
    }

    fn rehashTo(*_, new_cap: usize)!PerformanceError {
        let target: usize = 8;
        while (target < new_cap) {
            target *= 2;
        }
        let buf = unsafe { std.heap.c_allocator.alloc(NameBucket, target) catch return error.OutOfMemory };
        let i: usize = 0;
        while (i < target) : (i += 1) {
            buf[i] = NameBucket{};
        }
        const mask = target - 1;
        if (old := _.buckets) {
            let j: usize = 0;
            while (j < _.cap_val) : (j += 1) {
                const slot = unsafe { old[j] };
                if (slot.state == 1) {
                    let idx: usize = @intCast(slot.hash_val & mask);
                    while (buf[idx].state == 1) {
                        idx = (idx + 1) & mask;
                    }
                    buf[idx] = slot;
                }
            }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.buckets = buf.ptr;
        _.cap_val = target;
        _.tombstones = 0;
    }

    fn findIndex(atom: usize): usize? {
        if (_.len_val == 0 || _.buckets == null) return null;
        const h = perfHashAtom(atom);
        const mask = _.cap_val - 1;
        let idx: usize = @intCast(h & mask);
        let ptr = _.buckets.?;
        let probes: usize = 0;
        while (probes < _.cap_val) : (probes += 1) {
            const st = unsafe { ptr[idx].state };
            if (st == 0) return null;
            if (st == 1 && unsafe { ptr[idx].atom_val } == atom) return idx;
            idx = (idx + 1) & mask;
        }
        return null;
    }

    fn find(atom: usize): []const Recorded {
        const idx = _.findIndex(atom) ?? return [];
        return unsafe { _.buckets.?[idx].namesakes.slice() };
    }

    fn insertRecorded(*_, atom: usize, rec: Recorded)!PerformanceError {
        if (idx := _.findIndex(atom)) {
            unsafe { _.buckets.?[idx].namesakes.push(rec)?; }
            return;
        }
        if (_.cap_val == 0 || (_.len_val + _.tombstones + 1) * 4 >= _.cap_val * 3) {
            const next_cap = if (_.cap_val == 0) 8 else _.cap_val * 2;
            _.rehashTo(next_cap)?;
        }
        const h = perfHashAtom(atom);
        const mask = _.cap_val - 1;
        let idx: usize = @intCast(h & mask);
        let ptr = _.buckets.?;
        while (unsafe { ptr[idx].state } == 1) {
            idx = (idx + 1) & mask;
        }
        if (unsafe { ptr[idx].state } == 2) {
            _.tombstones -= 1;
        }
        unsafe {
            ptr[idx] = NameBucket{
                state: 1,
                hash_val: h,
                atom_val: atom,
                namesakes: Namesakes.initSingle(rec),
            };
        }
        _.len_val += 1;
    }

    fn removeAtom(*_, atom: usize): Namesakes? {
        const idx = _.findIndex(atom) ?? return null;
        let ptr = _.buckets.?;
        const removed = unsafe { ptr[idx].namesakes };
        unsafe {
            ptr[idx].namesakes = Namesakes{};
            ptr[idx].state = 2;
        }
        _.len_val -= 1;
        _.tombstones += 1;
        return removed;
    }

    fn shrinkTo(*_, target: usize) {
        _.rehashTo(target) catch {};
    }

    fn spilledBytes(): usize {
        if (_.buckets == null) return 0;
        let total: usize = 0;
        const ptr = _.buckets.?;
        let i: usize = 0;
        while (i < _.cap_val) : (i += 1) {
            if (unsafe { ptr[i].state } == 1 && unsafe { ptr[i].namesakes.spilled() }) {
                total += unsafe { ptr[i].namesakes.capacity() } * @sizeOf(Recorded);
            }
        }
        return total;
    }

    fn deinit(*_) {
        if (ptr := _.buckets) {
            let i: usize = 0;
            while (i < _.cap_val) : (i += 1) {
                if (unsafe { ptr[i].state } == 1) {
                    unsafe { ptr[i].namesakes.releaseEntriesAndFree(); }
                }
            }
            unsafe { std.heap.c_allocator.free(ptr[0.._.cap_val]); }
            _.buckets = null;
            _.cap_val = 0;
            _.len_val = 0;
            _.tombstones = 0;
        }
    }

    ~init() {
        _.deinit();
    }
}

/// Owned temporary vector of `EntryHandle` references sorted chronologically.
pub struct EntryList {
    ptr: ([*]EntryHandle!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): EntryList {
        return EntryList{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const EntryHandle {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn reserve(*_, additional: usize)!PerformanceError {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const buf = unsafe { std.heap.c_allocator.alloc(EntryHandle, new_cap) catch return error.OutOfMemory };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn push(*_, item: EntryHandle)!PerformanceError {
        if (_.len_val == _.cap_val) {
            _.reserve(1)?;
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    /// Stable insertion sort by `chronological()` preserving creation order on ties.
    fn sortChronological(*_) {
        if (_.len_val <= 1 || _.ptr == null) return;
        let arr = unsafe { _.ptr.?[0.._.len_val] };
        let i: usize = 1;
        while (i < arr.len) : (i += 1) {
            const key = arr[i];
            const key_t = unsafe { js_PerformanceEntry__chronological(key) };
            let j: usize = i;
            while (j > 0 && unsafe { js_PerformanceEntry__chronological(arr[j - 1]) } > key_t) {
                arr[j] = arr[j - 1];
                j -= 1;
            }
            arr[j] = key;
        }
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    ~init() {
        _.deinit();
    }
}

/// Chronological + name-indexed performance entry buffer.
pub struct Buffer {
    in_order: ordered.Ordered(EntryHandle, 0) = ordered.Ordered(EntryHandle, 0).init(),
    by_name: ByNameTable = ByNameTable.init(),
    next_id: u64 = 0,

    static fn init(): Buffer {
        return Buffer{
            in_order: ordered.Ordered(EntryHandle, 0).init(),
            by_name: ByNameTable.init(),
            next_id: 0,
        };
    }

    fn add(*_, entry: EntryHandle)!PerformanceError {
        const atom = unsafe { js_PerformanceEntry__atom(entry) };
        const id = _.next_id;
        unsafe {
            js_PerformanceEntry__ref(entry);
            js_PerformanceEntry__ref(entry);
        }
        _.in_order.push(id, entry) catch {
            unsafe {
                js_PerformanceEntry__unref(entry);
                js_PerformanceEntry__unref(entry);
            }
            return error.OutOfMemory;
        };
        _.by_name.insertRecorded(atom, Recorded{ id: id, entry: entry }) catch {
            * = _.in_order.remove(id);
            unsafe {
                js_PerformanceEntry__unref(entry);
                js_PerformanceEntry__unref(entry);
            }
            return error.OutOfMemory;
        };
        _.next_id += 1;
    }

    fn named(name: NameHandle): []const Recorded {
        const atom = unsafe { js_Name__atom(name) };
        return _.by_name.find(atom);
    }

    fn clear(*_, name: NameHandle?) {
        if (n := name) {
            _.remove(unsafe { js_Name__atom(n) });
        } else {
            // Release outside borrow: releasing a name can run an addon finalizer.
            _.clearAll();
        }
    }

    fn remove(*_, atom: usize) {
        if (found_val := _.by_name.removeAtom(atom)) {
            let found = found_val;
            const items = found.slice();
            let i: usize = items.len;
            while (i > 0) {
                i -= 1;
                if (removed_entry := _.in_order.remove(items[i].id)) {
                    unsafe { js_PerformanceEntry__unref(removed_entry); }
                }
            }
            found.releaseEntriesAndFree();
        }
        const few: usize = 64;
        const names = if (_.by_name.len() > few) _.by_name.len() else few;
        if (_.by_name.capacity() > 8 * names) {
            _.by_name.shrinkTo(2 * names);
        }
    }

    fn clearAll(*_) {
        let it = _.in_order.iter();
        while (item := it.next()) {
            const h = item.value.*;
            if (h != null) unsafe { js_PerformanceEntry__unref(h); }
        }
        _.in_order.~init();
        _.in_order = ordered.Ordered(EntryHandle, 0).init();
        _.by_name.deinit();
        _.next_id = 0;
    }

    /// In chronological order, and in that of their creation where that does not decide.
    fn entries(name: NameHandle?): EntryList!PerformanceError {
        let out = EntryList.init();
        if (n := name) {
            const recs = _.named(n);
            out.reserve(recs.len)?;
            let i: usize = 0;
            while (i < recs.len) : (i += 1) {
                out.push(recs[i].entry)?;
            }
        } else {
            out.reserve(_.in_order.len())?;
            let it = _.in_order.iter();
            while (item := it.next()) {
                out.push(item.value.*)?;
            }
        }
        out.sortChronological();
        return out;
    }

    fn memoryCost(): usize {
        let entry_bytes: usize = 0;
        let it = _.in_order.iter();
        while (item := it.next()) {
            entry_bytes += unsafe { js_PerformanceEntry__memory_cost(item.value.*) };
        }
        return _.in_order.bytesOnHeap() + _.by_name.allocationSize() + _.by_name.spilledBytes() + entry_bytes;
    }

    ~init() {
        _.clearAll();
    }
}

/// A mark comes before a measure that starts at the same time.
pub fn mergeEntries(marks: []const EntryHandle, measures: []const EntryHandle): EntryList!PerformanceError {
    let merged = EntryList.init();
    merged.reserve(marks.len + measures.len)?;
    let mi: usize = 0;
    let i: usize = 0;
    while (i < marks.len) : (i += 1) {
        const mark_t = unsafe { js_PerformanceEntry__chronological(marks[i]) };
        while (mi < measures.len && unsafe { js_PerformanceEntry__chronological(measures[mi]) } < mark_t) {
            merged.push(measures[mi])?;
            mi += 1;
        }
        merged.push(marks[i])?;
    }
    while (mi < measures.len) : (mi += 1) {
        merged.push(measures[mi])?;
    }
    return merged;
}

pub struct Registered {
    observer: ObserverHandle = null,
    object_slot: Slot = 0,
}

fn unlessNegative(heap: JsHeap, time: f64): f64!PerformanceError {
    if (time < 0.0) {
        unsafe { js_Performance__throw_type_error(heap); }
        return error.TypeError;
    }
    return time;
}

/// W3C `Performance` object managing marks, measures, observers, and timing.
pub struct Performance {
    marks: Buffer = Buffer.init(),
    measures: Buffer = Buffer.init(),
    observers: ordered.Ordered(Registered, 0) = ordered.Ordered(Registered, 0).init(),
    next_observer_id: u64 = 0,
    is_delivery_queued: bool = false,

    static fn init(): Performance {
        return Performance{
            marks: Buffer.init(),
            measures: Buffer.init(),
            observers: ordered.Ordered(Registered, 0).init(),
            next_observer_id: 0,
            is_delivery_queued: false,
        };
    }

    static fn of(heap: JsHeap): PerfObject {
        return unsafe { js_Performance__of(heap) };
    }

    fn collectEntries(kind: PerformanceEntryType?, name: NameHandle?): EntryList!PerformanceError {
        if (k := kind) {
            return switch (k) {
                .Mark => _.marks.entries(name),
                .Measure => _.measures.entries(name),
                .Resource, .Navigation => EntryList.init(),
            };
        }
        const marks_list = _.marks.entries(name)?;
        const measures_list = _.measures.entries(name)?;
        if (measures_list.isEmpty()) return marks_list;
        return mergeEntries(marks_list.slice(), measures_list.slice());
    }

    fn list(this_obj: PerfObject, heap: JsHeap, kind_name: NameHandle?, name: NameHandle?): JsArray!PerformanceError {
        const realm = unsafe { js_Performance__realm(this_obj, heap) };
        let parsed_kind: PerformanceEntryType? = null;
        if (kn := kind_name) {
            parsed_kind = PerformanceEntryType.parse(heap, kn);
            if (parsed_kind == null) {
                let empty_arr: JsArray = null;
                const dummy: [0]EntryHandle = undefined;
                if (!unsafe { js_PerformanceEntry__create_array(realm, &dummy, 0, &empty_arr) }) {
                    return error.JsException;
                }
                return empty_arr;
            }
        }
        const collected = _.collectEntries(parsed_kind, name)?;
        const s = collected.slice();
        let out_arr: JsArray = null;
        if (!unsafe { js_PerformanceEntry__create_array(realm, s.ptr, s.len, &out_arr) }) {
            return error.JsException;
        }
        return out_arr;
    }

    fn record(*_, this_obj: PerfObject, heap: JsHeap, is_mark: bool, entry: EntryHandle, name: NameHandle): JsObject!PerformanceError {
        if (is_mark) {
            _.marks.add(entry)?;
        } else {
            _.measures.add(entry)?;
        }
        let is_observed = false;
        let it = _.observers.iter();
        while (item := it.next()) {
            const queued = unsafe { js_PerformanceObserver__queue_if_observed(item.value.observer, heap, entry) };
            if (queued) is_observed = true;
        }
        if (is_observed && !_.is_delivery_queued) {
            _.is_delivery_queued = true;
            unsafe { js_Performance__enqueue_delivery_task(this_obj); }
        }
        const realm = unsafe { js_Performance__realm(this_obj, heap) };
        return unsafe { js_PerformanceEntry__create_first_object(entry, realm, name) };
    }

    fn timeOf(cx: JsScope, mark_or_time: MarkOrTime): f64!PerformanceError {
        const heap = unsafe { js_JsScope__heap(cx) };
        if (mark_or_time.tag == .Time) {
            return unlessNegative(heap, mark_or_time.time);
        }
        const recs = _.marks.named(mark_or_time.mark);
        if (recs.len > 0) {
            return unsafe { js_PerformanceEntry__start_time(recs[recs.len - 1].entry) };
        }
        * = unsafe { js_Performance__throw_no_such_mark(cx, mark_or_time.mark) };
        return error.SyntaxError;
    }

    // ── observers ──

    fn register(*_, this_obj: PerfObject, heap: JsHeap, obs_obj: JsObject): u64!PerformanceError {
        const base = unsafe { js_Performance__base(this_obj) };
        let slot: Slot = 0;
        if (!unsafe { js_EventTarget__keep(base, heap, obs_obj, &slot) }) {
            return error.OutOfMemory;
        }
        const obs = unsafe { js_PerformanceObserver__payload(obs_obj) };
        unsafe { js_PerformanceObserver__ref(obs); }
        const id = _.next_observer_id;
        _.next_observer_id += 1;
        _.observers.push(id, Registered{ observer: obs, object_slot: slot }) catch {
            unsafe {
                js_PerformanceObserver__unref(obs);
                js_EventTarget__release(base, heap, slot);
            }
            return error.OutOfMemory;
        };
        return id;
    }

    fn unregister(*_, this_obj: PerfObject, heap: JsHeap, id: u64) {
        if (removed := _.observers.remove(id)) {
            const base = unsafe { js_Performance__base(this_obj) };
            unsafe {
                js_EventTarget__release(base, heap, removed.object_slot);
                js_PerformanceObserver__unref(removed.observer);
            }
        }
    }

    fn deliver(*_, this_obj: PerfObject, cx: JsScope)!PerformanceError {
        _.is_delivery_queued = false;
        const heap = unsafe { js_JsScope__heap(cx) };
        const base = unsafe { js_Performance__base(this_obj) };
        const list_handle = unsafe { js_MarkedList__create() };
        defer unsafe { js_MarkedList__destroy(list_handle); }

        let it = _.observers.iter();
        while (item := it.next()) {
            const kept = unsafe { js_EventTarget__kept(base, heap, item.value.object_slot) };
            if (kept != null) {
                unsafe { js_MarkedList__push(list_handle, kept); }
            }
        }
        const count = unsafe { js_MarkedList__len(list_handle) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const obs_obj = unsafe { js_MarkedList__get(list_handle, i) };
            if (obs_obj != null) {
                if (!unsafe { js_PerformanceObserver__deliver_with_context(obs_obj, cx) }) {
                    return error.Stopped;
                }
            }
        }
    }

    // ── bindings ──

    static fn createForRealm(heap: JsHeap, payload: *Performance!): PerfObject {
        const target = unsafe { js_EventTarget__in_realm(heap) };
        return unsafe { js_Performance__create(heap, target, payload) };
    }

    fn memoryCost(): usize {
        return _.marks.memoryCost() + _.measures.memoryCost();
    }

    static fn now(): f64 {
        const ns = unsafe { Bun__readOriginTimer() };
        return @as(f64, @floatFromInt(ns)) / 1000000.0;
    }

    fn getTimeOrigin(): f64 {
        return unsafe { Bun__readOriginTimerStart() };
    }

    fn getTiming(this_obj: PerfObject, heap: JsHeap): PerfTimingObject {
        const existing = unsafe { js_Performance__timing(this_obj, heap) };
        if (existing != null) return existing;
        const realm = unsafe { js_Performance__realm(this_obj, heap) };
        const timing = unsafe { js_PerformanceTiming__create(realm) };
        unsafe { js_Performance__set_timing(this_obj, heap, timing); }
        return timing;
    }

    fn getOnResourceTimingBufferFull(this_obj: PerfObject, heap: JsHeap): JsLocal {
        const base = unsafe { js_Performance__base(this_obj) };
        return unsafe { js_EventTarget__event_handler(base, heap, @intFromEnum(EventName.ResourceTimingBufferFull)) };
    }

    fn setOnResourceTimingBufferFull(this_obj: PerfObject, heap: JsHeap, value: JsLocal)!PerformanceError {
        const base = unsafe { js_Performance__base(this_obj) };
        if (!unsafe { js_EventTarget__set_event_handler(base, heap, @intFromEnum(EventName.ResourceTimingBufferFull), value) }) {
            return error.JsException;
        }
    }

    fn toJson(this_obj: PerfObject, heap: JsHeap): JsLocal!PerformanceError {
        const origin = _.getTimeOrigin();
        const timing = _.getTiming(this_obj, heap);
        let out_val: JsLocal = null;
        if (!unsafe { js_Performance__to_json(heap, origin, timing, &out_val) }) {
            return error.JsException;
        }
        return out_val;
    }

    fn getEntries(this_obj: PerfObject, heap: JsHeap): JsArray!PerformanceError {
        return _.list(this_obj, heap, null, null);
    }

    fn getEntriesByType(this_obj: PerfObject, heap: JsHeap, kind: NameHandle): JsArray!PerformanceError {
        return _.list(this_obj, heap, kind, null);
    }

    fn getEntriesByName(this_obj: PerfObject, heap: JsHeap, name: NameHandle, kind: NameHandle?): JsArray!PerformanceError {
        return _.list(this_obj, heap, kind, name);
    }

    fn clearResourceTimings() {}

    fn setResourceTimingBufferSize(size: u32) {
        * = size;
    }

    fn markResourceTiming() {}

    fn mark(*_, this_obj: PerfObject, cx: JsScope, name: NameHandle, options: PerformanceMarkOptions): JsObject!PerformanceError {
        let entry: EntryHandle = null;
        if (!unsafe {
            js_PerformanceEntry__new_mark(cx, name, options.has_start_time, options.start_time, options.detail, &entry)
        }) {
            return error.JsException;
        }
        defer unsafe { js_PerformanceEntry__unref(entry); }
        const heap = unsafe { js_JsScope__heap(cx) };
        return _.record(this_obj, heap, true, entry, name);
    }

    fn clearMarks(*_, name: NameHandle?) {
        _.marks.clear(name);
    }

    fn measure(
        *_,
        this_obj: PerfObject,
        cx: JsScope,
        name: NameHandle,
        start_or_options: StartOrMeasureOptions,
        end_mark_in: NameHandle?,
    ): JsObject!PerformanceError {
        const heap = unsafe { js_JsScope__heap(cx) };
        const end_mark: MarkOrTime? = if (em := end_mark_in) MarkOrTime.fromMark(em) else null;

        let options = PerformanceMeasureOptions{};
        if (start_or_options.tag == .Neither) {
            options.end = end_mark;
        } else if (start_or_options.tag == .Mark) {
            options.start = MarkOrTime.fromMark(start_or_options.mark);
            options.end = end_mark;
        } else {
            const it = start_or_options.options;
            if (it.start == null && it.end == null) {
                // As in Node, `detail` and `duration` do not rule out `endMark`.
                options = PerformanceMeasureOptions{
                    start: null,
                    duration: null,
                    end: end_mark,
                    detail: it.detail,
                };
            } else {
                const has_all = it.start != null && it.duration != null && it.end != null;
                if (end_mark != null || has_all) {
                    unsafe { js_Performance__throw_type_error(heap); }
                    return error.TypeError;
                }
                options = it;
            }
        }

        let end_time: f64 = 0.0;
        if (e := options.end) {
            end_time = _.timeOf(cx, e)?;
        } else if (options.start != null && options.duration != null) {
            const st = _.timeOf(cx, options.start.?)?;
            const dur = unlessNegative(heap, options.duration.?)?;
            end_time = st + dur;
        } else {
            end_time = Performance.now();
        }

        let start_time: f64 = 0.0;
        if (s := options.start) {
            start_time = _.timeOf(cx, s)?;
        } else if (dur := options.duration) {
            start_time = end_time - unlessNegative(heap, dur)?;
        } else {
            start_time = 0.0;
        }

        let entry: EntryHandle = null;
        if (!unsafe { js_PerformanceEntry__new_measure(cx, name, start_time, end_time, options.detail, &entry) }) {
            return error.JsException;
        }
        defer unsafe { js_PerformanceEntry__unref(entry); }
        return _.record(this_obj, heap, false, entry, name);
    }

    fn clearMeasures(*_, name: NameHandle?) {
        _.measures.clear(name);
    }

    ~init() {
        let it = _.observers.iter();
        while (item := it.next()) {
            if (item.value.observer != null) {
                unsafe { js_PerformanceObserver__unref(item.value.observer); }
            }
        }
        _.observers.~init();
        _.marks.clearAll();
        _.measures.clearAll();
    }
}

/// Calls the observers for which there are entries.
pub struct PerformanceTask {
    strong: StrongPerfHandle = null,

    static fn init(this_obj: PerfObject, global: JsGlobal): PerformanceTask {
        return PerformanceTask{
            strong: unsafe { js_StrongPerformance__new(this_obj, global) },
        };
    }

    static fn tag(): u32 {
        return TASK_TAG_PERFORMANCE_OBSERVERS;
    }

    /// An observer is called in its own context.
    fn context(): u64 {
        return CONTEXT_ID_NONE;
    }

    fn releaseUnrun(move _) {
        let t = move _;
        t.deinit();
    }

    fn run(move _, global: JsGlobal)!PerformanceError {
        let t = move _;
        defer t.deinit();
        if (t.strong != null) {
            if (!unsafe { js_StrongPerformance__deliver(t.strong, global) }) {
                return error.JsException;
            }
        }
    }

    fn deinit(*_) {
        if (_.strong != null) {
            const h = _.strong;
            _.strong = null;
            unsafe { js_StrongPerformance__release(h); }
        }
    }

    ~init() {
        _.deinit();
    }
}

/// https://w3c.github.io/navigation-timing/#the-performancetiming-interface, where no page is loaded.
pub struct PerformanceTiming {
    fn getMoment(): u32 {
        return 0;
    }

    fn toJson(heap: JsHeap): JsLocal!PerformanceError {
        let out_val: JsLocal = null;
        if (!unsafe { js_PerformanceTiming__to_json(heap, &out_val) }) {
            return error.JsException;
        }
        return out_val;
    }
}
