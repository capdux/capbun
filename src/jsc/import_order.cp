// Source: bun-v1.5.0 src/jsc/import_order.rs | Eco: bun-only

//! The files that `import` statements have asked for and that are being transpiled,
//! in the order in which the statements stand.
//!
//! A CommonJS file runs as soon as the module loader gets its text, and the files are transpiled
//! on several threads. So a CommonJS file is held back until everything that stands before it
//! has been handed to the loader: `import "./a.cjs"; import "./b.cjs"` runs a first.
//!
//! What several `import()` calls lead to has its place below the first of them, like in Node.js.
//! The others wait for it there, but not for what stands behind it below the first one.
//!
//! A `Bun.ModuleGraph` loads its own instance of a file, so nothing in one graph waits for another graph.

pub type TranspilerJobPtr = *!?;
pub type HeldCommonJSFileHandle = *!?;
pub type BunStringHandle = *!?;
pub type StringMapHandle = *!?;
pub type GraphMapsHandle = *!?;
pub type ReachedMapHandle = *!?;

pub @c {
    // ── TranspilerJob / BunString / HeldCommonJSFile FFI ──
    fn IO__TranspilerJob__importNumber(job: TranspilerJobPtr): usize;
    fn IO__TranspilerJob__isCommonJS(job: TranspilerJobPtr): bool;
    fn IO__BunString__clone(s: BunStringHandle): BunStringHandle;
    fn IO__BunString__release(s: BunStringHandle);
    fn IO__BunString__toUtf8(s: BunStringHandle, out_ptr: *([*]const u8!?)!, out_len: *usize!): *!?;
    fn IO__Utf8Slice__release(token: *!?);

    // ── StringHashMap<ModuleIndex> & HashMap<GraphID, StringHashMap<ModuleIndex>> & ReachedMap ──
    fn IO__StringMap__create(): StringMapHandle;
    fn IO__StringMap__destroy(map: StringMapHandle);
    fn IO__StringMap__clear(map: StringMapHandle);
    fn IO__StringMap__get(map: StringMapHandle, ptr: [*]const u8!?, len: usize, out_found: *bool!): usize;
    fn IO__StringMap__put(map: StringMapHandle, ptr: [*]const u8!?, len: usize, value: usize);

    fn IO__GraphMaps__create(): GraphMapsHandle;
    fn IO__GraphMaps__destroy(maps: GraphMapsHandle);
    fn IO__GraphMaps__clear(maps: GraphMapsHandle);
    fn IO__GraphMaps__get(maps: GraphMapsHandle, graph_id: u32): StringMapHandle;
    fn IO__GraphMaps__getOrCreate(maps: GraphMapsHandle, graph_id: u32): StringMapHandle;

    fn IO__ReachedMap__create(): ReachedMapHandle;
    fn IO__ReachedMap__destroy(map: ReachedMapHandle);
    fn IO__ReachedMap__clear(map: ReachedMapHandle);
    fn IO__ReachedMap__len(map: ReachedMapHandle): usize;
    fn IO__ReachedMap__get(map: ReachedMapHandle, module_idx: usize, out_found: *bool!): usize;
    fn IO__ReachedMap__put(map: ReachedMapHandle, module_idx: usize, number: usize);

    // ── Typed buffer allocators (owned by RAII structs with `~init()`) ──
    fn IO__allocEvents(count: usize): [*]Event!?;
    fn IO__freeEvents(ptr: [*]Event!?, count: usize);
    fn IO__allocModules(count: usize): [*]ImportedModule!?;
    fn IO__freeModules(ptr: [*]ImportedModule!?, count: usize);
    fn IO__allocRoots(count: usize): [*]Root!?;
    fn IO__freeRoots(ptr: [*]Root!?, count: usize);
    fn IO__allocSteps(count: usize): [*]Step!?;
    fn IO__freeSteps(ptr: [*]Step!?, count: usize);
    fn IO__allocUsize(count: usize): [*]usize!?;
    fn IO__freeUsize(ptr: [*]usize!?, count: usize);
    fn IO__allocReady(count: usize): [*]ReadyEntry!?;
    fn IO__freeReady(ptr: [*]ReadyEntry!?, count: usize);
}

/// The identifier of a `Bun.ModuleGraph`'s context. 0 is the global object's loader.
pub struct GraphID {
    raw: u32 = 0,

    static const GLOBAL: GraphID = GraphID{ raw: 0 };

    fn eql(other: GraphID): bool {
        return _.raw == other.raw;
    }
}

pub struct JobNumber {
    raw: usize = 0,
}

pub struct ModuleIndex {
    raw: usize = 0,

    fn eql(other: ModuleIndex): bool {
        return _.raw == other.raw;
    }
}

pub struct RootIndex {
    raw: usize = 0,

    fn eql(other: RootIndex): bool {
        return _.raw == other.raw;
    }
}

pub union(enum) Held {
    job: TranspilerJobPtr,
    /// The loader had its text at once.
    file: HeldCommonJSFileHandle,
}

pub union(enum) ImportState {
    transpiling,
    held: Held,
    finished,
}

pub enum EventKind: u8 {
    asked = 0,
    asked_again = 1,
    finished = 2,
}

pub struct Event {
    kind: EventKind = .finished,
    graph: GraphID = GraphID.GLOBAL,
    key: BunStringHandle = null,
    has_importer: bool = false,
    importer: BunStringHandle = null,
    job_number: JobNumber = JobNumber{},

    fn releaseStrings(*_) {
        if (_.key != null) {
            unsafe { IO__BunString__release(_.key); }
            _.key = null;
        }
        if (_.importer != null) {
            unsafe { IO__BunString__release(_.importer); }
            _.importer = null;
        }
    }
}

/// RAII UTF-8 view of a `BunStringHandle`.
struct Utf8Guard {
    ptr: [*]const u8!? = null,
    len: usize = 0,
    token: *!? = null,

    static fn from(s: BunStringHandle): Utf8Guard {
        let ptr: [*]const u8!? = null;
        let len: usize = 0;
        const token = unsafe { IO__BunString__toUtf8(s, &ptr, &len) };
        return Utf8Guard{ ptr: ptr, len: len, token: token };
    }

    ~init() {
        if (_.token != null) {
            unsafe { IO__Utf8Slice__release(_.token); }
            _.token = null;
        }
    }
}

/// Entry in `ReadyHeap`. Smaller `(root, module)` has higher priority (`Reverse` in Rust).
pub struct ReadyEntry {
    root: RootIndex = RootIndex{},
    module: ModuleIndex = ModuleIndex{},

    fn comesBefore(other: ReadyEntry): bool {
        if (_.root.raw != other.root.raw) {
            return _.root.raw < other.root.raw;
        }
        return _.module.raw < other.module.raw;
    }
}

/// Binary min-heap of `ReadyEntry` with deterministic `~init()` cleanup.
pub struct ReadyHeap {
    ptr: [*]ReadyEntry!? = null,
    len: usize = 0,
    cap: usize = 0,

    fn clear(*_) {
        _.len = 0;
    }

    fn peek(): ReadyEntry? {
        if (_.len == 0) return null;
        if (p := _.ptr) {
            return unsafe { p[0] };
        }
        return null;
    }

    fn push(*_, entry: ReadyEntry) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const new_ptr = unsafe { IO__allocReady(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeReady(_.ptr, _.cap); }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        let p = _.ptr.?;
        let idx = _.len;
        unsafe { p[idx] = entry; }
        _.len += 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            const cur_val = unsafe { p[idx] };
            let par_val = unsafe { p[parent] };
            if (cur_val.comesBefore(par_val)) {
                unsafe {
                    p[idx] = par_val;
                    p[parent] = cur_val;
                }
                idx = parent;
            } else {
                break;
            }
        }
    }

    fn pop(*_): ReadyEntry? {
        if (_.len == 0) return null;
        let p = _.ptr.?;
        const top = unsafe { p[0] };
        _.len -= 1;
        if (_.len > 0) {
            unsafe { p[0] = p[_.len]; }
            let idx: usize = 0;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let smallest = idx;
                if (left < _.len) {
                    const l_val = unsafe { p[left] };
                    const s_val = unsafe { p[smallest] };
                    if (l_val.comesBefore(s_val)) {
                        smallest = left;
                    }
                }
                if (right < _.len) {
                    const r_val = unsafe { p[right] };
                    const s_val = unsafe { p[smallest] };
                    if (r_val.comesBefore(s_val)) {
                        smallest = right;
                    }
                }
                if (smallest == idx) break;
                const a = unsafe { p[idx] };
                const b = unsafe { p[smallest] };
                unsafe {
                    p[idx] = b;
                    p[smallest] = a;
                }
                idx = smallest;
            }
        }
        return top;
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { IO__freeReady(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// RAII dynamic vector of `usize` (used for `ModuleIndex`, `RootIndex`, `JobNumber`).
pub struct UsizeVec {
    ptr: [*]usize!? = null,
    len: usize = 0,
    cap: usize = 0,

    fn clear(*_) {
        _.len = 0;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
        }
    }

    fn get(index: usize): usize {
        const p = _.ptr.?;
        return unsafe { p[index] };
    }

    fn push(*_, val: usize) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const new_ptr = unsafe { IO__allocUsize(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeUsize(_.ptr, _.cap); }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        let p = _.ptr.?;
        unsafe { p[_.len] = val; }
        _.len += 1;
    }

    fn pop(*_): usize? {
        if (_.len == 0) return null;
        _.len -= 1;
        const p = _.ptr.?;
        return unsafe { p[_.len] };
    }

    fn appendFrom(*_, other: *UsizeVec) {
        let i: usize = 0;
        while (i < other.len) : (i += 1) {
            _.push(other.get(i));
        }
        other.len = 0;
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { IO__freeUsize(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct Step {
    module: ModuleIndex = ModuleIndex{},
    /// Its number in `reached`.
    number: usize = 0,
    /// Which of its imports is next.
    place: usize = 0,
    /// The lowest number that something below it leads back to, or its own.
    leads_back_to: usize = 0,
    /// Where the modules below it begin in `open`.
    open: usize = 0,
}

/// RAII dynamic vector of `Step`.
pub struct StepVec {
    ptr: [*]Step!? = null,
    len: usize = 0,
    cap: usize = 0,

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn clear(*_) {
        _.len = 0;
    }

    fn push(*_, step: Step) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const new_ptr = unsafe { IO__allocSteps(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeSteps(_.ptr, _.cap); }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        let p = _.ptr.?;
        unsafe { p[_.len] = step; }
        _.len += 1;
    }

    fn pop(*_) {
        if (_.len > 0) {
            _.len -= 1;
        }
    }

    fn lastPtr(): (*Step!)? {
        if (_.len == 0) return null;
        const p = _.ptr.?;
        return unsafe { &p[_.len - 1] };
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { IO__freeSteps(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// RAII dynamic vector of `Event`.
pub struct EventVec {
    ptr: [*]Event!? = null,
    len: usize = 0,
    cap: usize = 0,

    fn push(*_, ev: Event) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const new_ptr = unsafe { IO__allocEvents(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeEvents(_.ptr, _.cap); }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        let p = _.ptr.?;
        unsafe { p[_.len] = ev; }
        _.len += 1;
    }

    fn clear(*_) {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i].releaseStrings(); }
            }
        }
        _.len = 0;
    }

    fn takeAll(*_): EventVec {
        const out = EventVec{ ptr: _.ptr, len: _.len, cap: _.cap };
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
        return out;
    }

    ~init() {
        _.clear();
        if (_.ptr != null) {
            unsafe { IO__freeEvents(_.ptr, _.cap); }
            _.ptr = null;
            _.cap = 0;
        }
    }
}

/// The way through the modules below a root, in the order of the `import` statements, as far as everything is finished.
pub struct Root {
    module: ModuleIndex = ModuleIndex{},
    /// Each module on the way to where it stops. It begins anew if a module that a way has left behind asks for more.
    way: StepVec = StepVec{},
    /// The modules that it has come to, numbered in that order.
    reached: ReachedMapHandle = null,
    /// Those that it has left behind and that lead back to a module on the way: they are through together with that one.
    open: UsizeVec = UsizeVec{},

    static fn create(module: ModuleIndex): Root {
        return Root{
            module: module,
            way: StepVec{},
            reached: unsafe { IO__ReachedMap__create() },
            open: UsizeVec{},
        };
    }

    fn goTo(*_, module: ModuleIndex, place: usize) {
        if (_.reached == null) {
            _.reached = unsafe { IO__ReachedMap__create() };
        }
        const number = unsafe { IO__ReachedMap__len(_.reached) };
        unsafe { IO__ReachedMap__put(_.reached, module.raw, number); }
        _.way.push(Step{
            module: module,
            number: number,
            place: place,
            leads_back_to: number,
            open: _.open.len,
        });
    }

    fn resetReached(*_) {
        if (_.reached != null) {
            unsafe { IO__ReachedMap__destroy(_.reached); }
            _.reached = null;
        }
    }

    fn releaseInner(*_) {
        _.way.~init();
        _.resetReached();
        _.open.~init();
    }

    ~init() {
        _.releaseInner();
    }
}

pub struct ImportedModule {
    /// The first one that leads to it.
    root: RootIndex = RootIndex{},
    /// What its `import` statements ask for.
    imports: UsizeVec = UsizeVec{},
    state: ImportState = ImportState.transpiling,
    /// The root whose way goes through what stands below it. The ways of later ones wait here until it is through.
    has_walked_by: bool = false,
    walked_by: RootIndex = RootIndex{},
    /// The roots whose ways stop here.
    waiting: UsizeVec = UsizeVec{},
    is_imported: bool = false,
    /// A way has left it behind, with all of its imports.
    is_left: bool = false,
    /// It has finished, with everything that stands below it.
    is_through: bool = false,

    fn releaseInner(*_) {
        _.imports.~init();
        _.waiting.~init();
    }

    ~init() {
        _.releaseInner();
    }
}

pub struct ImportOrder {
    /// What has happened since `modules` was last brought up to date. Only a CommonJS file needs that.
    events: EventVec = EventVec{},
    modules_ptr: [*]ImportedModule!? = null,
    modules_len: usize = 0,
    modules_cap: usize = 0,
    /// Those of the global object's loader.
    by_key: StringMapHandle = null,
    by_key_in_graphs: GraphMapsHandle = null,
    by_job: UsizeVec = UsizeVec{},
    /// The modules that no `import` statement in `modules` asked for, with what stands below them.
    roots_ptr: [*]Root!? = null,
    roots_len: usize = 0,
    roots_cap: usize = 0,
    /// Those whose ways can go on.
    movable: UsizeVec = UsizeVec{},
    /// What is held and has nothing unfinished before it.
    ready_jobs: ReadyHeap = ReadyHeap{},
    ready_files: ReadyHeap = ReadyHeap{},
    jobs: usize = 0,
    unfinished: usize = 0,
    may_go_on_flag: bool = false,
    held: usize = 0,
    /// ES modules whose text the loader had at once. Their `import` statements are yet to be heard of.
    fetched: UsizeVec = UsizeVec{},
    has_file_to_hold: bool = false,
    file_to_hold: ModuleIndex = ModuleIndex{},

    static fn create(): ImportOrder {
        return ImportOrder{
            by_key: unsafe { IO__StringMap__create() },
            by_key_in_graphs: unsafe { IO__GraphMaps__create() },
        };
    }

    fn ensureMaps(*_) {
        if (_.by_key == null) {
            _.by_key = unsafe { IO__StringMap__create() };
        }
        if (_.by_key_in_graphs == null) {
            _.by_key_in_graphs = unsafe { IO__GraphMaps__create() };
        }
    }

    fn pushModuleSlot(*_, mod: ImportedModule) {
        if (_.modules_len == _.modules_cap) {
            const new_cap: usize = if (_.modules_cap == 0) 8 else _.modules_cap * 2;
            const new_ptr = unsafe { IO__allocModules(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.modules_ptr) {
                let i: usize = 0;
                while (i < _.modules_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeModules(_.modules_ptr, _.modules_cap); }
            }
            _.modules_ptr = new_ptr;
            _.modules_cap = new_cap;
        }
        let p = _.modules_ptr.?;
        unsafe { p[_.modules_len] = mod; }
        _.modules_len += 1;
    }

    fn pushRootSlot(*_, root: Root) {
        if (_.roots_len == _.roots_cap) {
            const new_cap: usize = if (_.roots_cap == 0) 8 else _.roots_cap * 2;
            const new_ptr = unsafe { IO__allocRoots(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old := _.roots_ptr) {
                let i: usize = 0;
                while (i < _.roots_len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { IO__freeRoots(_.roots_ptr, _.roots_cap); }
            }
            _.roots_ptr = new_ptr;
            _.roots_cap = new_cap;
        }
        let p = _.roots_ptr.?;
        unsafe { p[_.roots_len] = root; }
        _.roots_len += 1;
    }

    /// `importer` is the module with the `import` statement.
    fn add(*_, graph: GraphID, key: BunStringHandle, has_importer: bool, importer: BunStringHandle): JobNumber {
        const number = JobNumber{ raw: _.jobs };
        _.jobs += 1;
        _.unfinished += 1;
        _.may_go_on_flag = false;
        _.events.push(Event{
            kind: .asked,
            graph: graph,
            key: key,
            has_importer: has_importer,
            importer: importer,
            job_number: number,
        });
        return number;
    }

    /// Another `import` statement asked for a module.
    fn addImporter(*_, graph: GraphID, key: BunStringHandle, importer: BunStringHandle) {
        if (_.unfinished > 0 || _.may_go_on_flag) {
            const key_clone = unsafe { IO__BunString__clone(key) };
            const imp_clone = unsafe { IO__BunString__clone(importer) };
            _.events.push(Event{
                kind: .asked_again,
                graph: graph,
                key: key_clone,
                has_importer: true,
                importer: imp_clone,
            });
        }
    }

    /// Gives `job` back if its result can go to the module loader now. Otherwise `takeNext` does, later.
    fn admit(*_, job: TranspilerJobPtr): TranspilerJobPtr? {
        const number = JobNumber{ raw: unsafe { IO__TranspilerJob__importNumber(job) } };
        const is_cjs = unsafe { IO__TranspilerJob__isCommonJS(job) };
        if (is_cjs) {
            _.update();
            const index = ModuleIndex{ raw: _.by_job.get(number.raw) };
            if (!_.isFirst(index)) {
                _.hold(index, Held{ job: job });
                return null;
            }
        }
        if (is_cjs || _.unfinished > 1) {
            _.finish(number);
        } else {
            // It is the last one, but asks for what it imports only after this.
            _.unfinished = 0;
            _.may_go_on_flag = true;
            _.events.push(Event{
                kind: .finished,
                job_number: number,
            });
        }
        return job;
    }

    /// The last module has been handed to the loader. `forgetFinished` is to be called when it has asked for what it imports.
    fn mayGoOn(): bool {
        return _.may_go_on_flag && _.unfinished == 0;
    }

    fn forgetFinished(*_) {
        if (_.unfinished == 0) {
            _.clear();
        }
    }

    /// Whether it is the first since `finishFetched`.
    fn addFetched(*_, graph: GraphID, key: BunStringHandle, importer: BunStringHandle): bool {
        const number = _.add(graph, key, true, importer);
        _.fetched.push(number.raw);
        return _.fetched.len == 1;
    }

    /// The modules that `fetched` lists have asked for what they import.
    fn finishFetched(*_) {
        let taken = UsizeVec{
            ptr: _.fetched.ptr,
            len: _.fetched.len,
            cap: _.fetched.cap,
        };
        _.fetched.ptr = null;
        _.fetched.len = 0;
        _.fetched.cap = 0;
        let i: usize = 0;
        while (i < taken.len) : (i += 1) {
            _.finish(JobNumber{ raw: taken.get(i) });
        }
        taken.~init();
    }

    /// A CommonJS file whose text the loader had at once. If it has to wait, `holdFile` is next.
    fn addFile(*_, graph: GraphID, key: BunStringHandle, importer: BunStringHandle): bool {
        const number = _.add(graph, key, true, importer);
        _.update();
        const index = ModuleIndex{ raw: _.by_job.get(number.raw) };
        const waits = !_.isFirst(index);
        if (waits) {
            _.has_file_to_hold = true;
            _.file_to_hold = index;
        } else {
            _.finish(number);
        }
        return waits;
    }

    fn holdFile(*_, file: HeldCommonJSFileHandle) {
        if (_.has_file_to_hold) {
            const index = _.file_to_hold;
            _.has_file_to_hold = false;
            _.hold(index, Held{ file: file });
        }
    }

    fn hold(*_, index: ModuleIndex, held: Held) {
        const mods = _.modules_ptr.?;
        unsafe { mods[index.raw].state = ImportState{ held: held }; }
        _.held += 1;
    }

    fn finish(*_, number: JobNumber) {
        _.unfinished -= 1;
        if (_.unfinished == 0) {
            _.clear();
        } else {
            _.events.push(Event{
                kind: .finished,
                job_number: number,
            });
        }
    }

    fn hasHeld(): bool {
        return _.held > 0;
    }

    /// What was held and that nothing unfinished stands before anymore.
    fn takeNext(*_): Held? {
        _.findReady();
        const job_top = _.ready_jobs.peek();
        const file_top = _.ready_files.peek();
        let chosen: ModuleIndex? = null;
        if (jt := job_top) {
            if (ft := file_top) {
                chosen = if (jt.comesBefore(ft)) jt.module else ft.module;
            } else {
                chosen = jt.module;
            }
        } else if (ft := file_top) {
            chosen = ft.module;
        }
        if (idx := chosen) {
            return _.takeReady(idx);
        }
        return null;
    }

    fn takeNextFile(*_): HeldCommonJSFileHandle? {
        _.findReady();
        if (ft := _.ready_files.peek()) {
            if (held := _.takeReady(ft.module)) {
                switch (held) {
                    .file f => return f,
                    .job => unreachable,
                }
            }
        }
        return null;
    }

    fn isEntryReady(entry: ReadyEntry): bool {
        const mods = _.modules_ptr.?;
        const root_eq = unsafe { mods[entry.module.raw].root.raw == entry.root.raw };
        if (!root_eq) return false;
        const st = unsafe { mods[entry.module.raw].state };
        switch (st) {
            .held => return true,
            else => return false,
        }
    }

    fn findReady(*_) {
        if (_.held == 0) return;
        _.update();
        while (top := _.ready_jobs.peek()) {
            if (_.isEntryReady(top)) break;
            * = _.ready_jobs.pop();
        }
        while (top := _.ready_files.peek()) {
            if (_.isEntryReady(top)) break;
            * = _.ready_files.pop();
        }
    }

    fn takeReady(*_, index: ModuleIndex): Held? {
        if (held := _.takeHeld(index)) {
            switch (held) {
                .file => {
                    _.setFinished(index);
                    _.unfinished -= 1;
                    if (_.unfinished == 0) {
                        _.clear();
                    }
                },
                .job => {},
            }
            return held;
        }
        return null;
    }

    /// VM teardown: everything that is held.
    fn takeAny(*_): Held? {
        let i: usize = 0;
        while (i < _.modules_len) : (i += 1) {
            if (held := _.takeHeld(ModuleIndex{ raw: i })) {
                return held;
            }
        }
        return null;
    }

    fn clear(*_) {
        std.debug.assert(_.held == 0);
        _.events.clear();
        if (mods := _.modules_ptr) {
            let i: usize = 0;
            while (i < _.modules_len) : (i += 1) {
                unsafe { mods[i].releaseInner(); }
            }
        }
        _.modules_len = 0;
        if (_.by_key != null) {
            unsafe { IO__StringMap__clear(_.by_key); }
        }
        if (_.by_key_in_graphs != null) {
            unsafe { IO__GraphMaps__clear(_.by_key_in_graphs); }
        }
        _.by_job.clear();
        if (roots := _.roots_ptr) {
            let i: usize = 0;
            while (i < _.roots_len) : (i += 1) {
                unsafe { roots[i].releaseInner(); }
            }
        }
        _.roots_len = 0;
        _.movable.clear();
        _.ready_jobs.clear();
        _.ready_files.clear();
        _.jobs = 0;
        _.may_go_on_flag = false;
        _.has_file_to_hold = false;
    }

    fn update(*_) {
        let taken = _.events.takeAll();
        if (p := taken.ptr) {
            let i: usize = 0;
            while (i < taken.len) : (i += 1) {
                const ev = unsafe { p[i] };
                switch (ev.kind) {
                    .asked => {
                        let imp_idx: ModuleIndex? = null;
                        if (ev.has_importer && ev.importer != null) {
                            const imp_utf8 = Utf8Guard.from(ev.importer);
                            imp_idx = _.moduleNamed(ev.graph, imp_utf8.ptr, imp_utf8.len);
                        }
                        const key_utf8 = Utf8Guard.from(ev.key);
                        const index = _.push(ev.graph, key_utf8.ptr, key_utf8.len, imp_idx, ImportState.transpiling);
                        _.by_job.push(index.raw);
                    },
                    .asked_again => {
                        const key_utf8 = Utf8Guard.from(ev.key);
                        const imp_utf8 = Utf8Guard.from(ev.importer);
                        if (index := _.find(ev.graph, key_utf8.ptr, key_utf8.len)) {
                            const imp_idx = _.moduleNamed(ev.graph, imp_utf8.ptr, imp_utf8.len);
                            _.addImport(imp_idx, index);
                        }
                    },
                    .finished => {
                        _.setFinished(ModuleIndex{ raw: _.by_job.get(ev.job_number.raw) });
                    },
                }
            }
        }
        taken.~init();
        while (root_raw := _.movable.pop()) {
            _.goOn(RootIndex{ raw: root_raw });
        }
    }

    fn setFinished(*_, index: ModuleIndex) {
        const mods = _.modules_ptr.?;
        unsafe {
            mods[index.raw].state = ImportState.finished;
            _.movable.appendFrom(&mods[index.raw].waiting);
        }
    }

    fn find(graph: GraphID, key_ptr: [*]const u8!?, key_len: usize): ModuleIndex? {
        let map: StringMapHandle = null;
        if (graph.eql(GraphID.GLOBAL)) {
            map = _.by_key;
        } else if (_.by_key_in_graphs != null) {
            map = unsafe { IO__GraphMaps__get(_.by_key_in_graphs, graph.raw) };
        }
        if (map == null) return null;
        let found = false;
        const idx = unsafe { IO__StringMap__get(map, key_ptr, key_len, &found) };
        if (!found) return null;
        return ModuleIndex{ raw: idx };
    }

    fn moduleNamed(*_, graph: GraphID, key_ptr: [*]const u8!?, key_len: usize): ModuleIndex {
        if (index := _.find(graph, key_ptr, key_len)) {
            return index;
        }
        return _.push(graph, key_ptr, key_len, null, ImportState.finished);
    }

    fn push(
        *_,
        graph: GraphID,
        key_ptr: [*]const u8!?,
        key_len: usize,
        importer: ModuleIndex?,
        state: ImportState,
    ): ModuleIndex {
        _.ensureMaps();
        const index = ModuleIndex{ raw: _.modules_len };
        let root = RootIndex{};
        if (imp := importer) {
            const mods = _.modules_ptr.?;
            root = unsafe { mods[imp.raw].root };
        } else {
            _.pushRootSlot(Root.create(index));
            root = RootIndex{ raw: _.roots_len - 1 };
            _.movable.push(root.raw);
        }
        _.pushModuleSlot(ImportedModule{
            root: root,
            imports: UsizeVec{},
            state: state,
            has_walked_by: false,
            walked_by: RootIndex{},
            waiting: UsizeVec{},
            is_imported: false,
            is_left: false,
            is_through: false,
        });
        const map = if (graph.eql(GraphID.GLOBAL))
            _.by_key
        else
            unsafe { IO__GraphMaps__getOrCreate(_.by_key_in_graphs, graph.raw) };
        unsafe { IO__StringMap__put(map, key_ptr, key_len, index.raw); }
        if (imp := importer) {
            _.addImport(imp, index);
        }
        return index;
    }

    fn addImport(*_, importer: ModuleIndex, index: ModuleIndex) {
        const mods = _.modules_ptr.?;
        unsafe { mods[index.raw].is_imported = true; }
        const is_through = unsafe { mods[index.raw].is_through };
        const place = unsafe { mods[importer.raw].imports.len };
        unsafe { mods[importer.raw].imports.push(index.raw); }
        const root = unsafe { mods[importer.raw].root };
        const imp_is_left = unsafe { mods[importer.raw].is_left };
        if (imp_is_left && !is_through) {
            if (unsafe { mods[importer.raw].is_imported }) {
                _.beginWaysAnew();
            } else {
                // Only the way that begins here has come to it, and that one is through.
                unsafe {
                    mods[importer.raw].is_left = false;
                    mods[importer.raw].is_through = false;
                }
                const roots = _.roots_ptr.?;
                unsafe { roots[root.raw].goTo(importer, place); }
                _.movable.push(root.raw);
            }
        }
        let below = UsizeVec{};
        below.push(index.raw);
        while (cur_raw := below.pop()) {
            const cur_root = unsafe { mods[cur_raw].root };
            if (cur_root.raw > root.raw) {
                unsafe { mods[cur_raw].root = root; }
                const imp_len = unsafe { mods[cur_raw].imports.len };
                let j: usize = 0;
                while (j < imp_len) : (j += 1) {
                    below.push(unsafe { mods[cur_raw].imports.get(j) });
                }
            }
        }
    }

    fn beginWaysAnew(*_) {
        _.ready_jobs.clear();
        _.ready_files.clear();
        _.movable.clear();
        if (roots := _.roots_ptr) {
            let i: usize = 0;
            while (i < _.roots_len) : (i += 1) {
                unsafe {
                    roots[i].way.clear();
                    if (roots[i].reached != null) {
                        IO__ReachedMap__clear(roots[i].reached);
                    }
                    roots[i].open.clear();
                }
                _.movable.push(i);
            }
        }
        if (mods := _.modules_ptr) {
            let i: usize = 0;
            while (i < _.modules_len) : (i += 1) {
                unsafe {
                    mods[i].has_walked_by = false;
                    mods[i].waiting.clear();
                    mods[i].is_left = false;
                    mods[i].is_through = false;
                }
            }
        }
    }

    fn takeHeld(*_, index: ModuleIndex): Held? {
        const mods = _.modules_ptr.?;
        const cur = unsafe { mods[index.raw].state };
        switch (cur) {
            .held h => {
                unsafe { mods[index.raw].state = ImportState.transpiling; }
                _.held -= 1;
                return h;
            },
            else => return null,
        }
    }

    /// Nothing unfinished stands before it.
    fn isFirst(index: ModuleIndex): bool {
        const mods = _.modules_ptr.?;
        const root_idx = unsafe { mods[index.raw].root };
        const roots = _.roots_ptr.?;
        const last_opt = unsafe { roots[root_idx.raw].way.lastPtr() };
        if (step := last_opt) {
            return unsafe { step.module.raw == index.raw };
        }
        return false;
    }

    /// Goes on from where the way stopped the last time.
    /// Whatever lies before that has finished, and has asked for all that it imports.
    fn goOn(*_, root_index: RootIndex) {
        const roots = _.roots_ptr.?;
        const mods = _.modules_ptr.?;
        if (unsafe { roots[root_index.raw].way.isEmpty() }) {
            const root_mod = unsafe { roots[root_index.raw].module };
            unsafe { roots[root_index.raw].goTo(root_mod, 0); }
        }
        while (step := unsafe { roots[root_index.raw].way.lastPtr() }) {
            const step_mod = unsafe { step.module };
            if (unsafe { mods[step_mod.raw].is_through }) {
                const open_mark = unsafe { step.open };
                unsafe {
                    roots[root_index.raw].open.truncate(open_mark);
                    roots[root_index.raw].way.pop();
                }
                continue;
            }
            const st = unsafe { mods[step_mod.raw].state };
            let is_finished = false;
            switch (st) {
                .finished => { is_finished = true; },
                else => {},
            }
            const walked_earlier = unsafe {
                mods[step_mod.raw].has_walked_by && mods[step_mod.raw].walked_by.raw < root_index.raw
            };
            if (!is_finished || walked_earlier) {
                unsafe { mods[step_mod.raw].waiting.push(root_index.raw); }
                const entry = ReadyEntry{ root: root_index, module: step_mod };
                switch (st) {
                    .held h => {
                        switch (h) {
                            .job => _.ready_jobs.push(entry),
                            .file => _.ready_files.push(entry),
                        }
                    },
                    else => {},
                }
                return;
            }
            unsafe {
                mods[step_mod.raw].has_walked_by = true;
                mods[step_mod.raw].walked_by = root_index;
            }
            const place = unsafe { step.place };
            const imp_len = unsafe { mods[step_mod.raw].imports.len };
            if (place < imp_len) {
                const next = ModuleIndex{ raw: unsafe { mods[step_mod.raw].imports.get(place) } };
                unsafe { step.place = place + 1; }
                if (unsafe { mods[next.raw].is_through }) {
                    continue;
                }
                let found_reached = false;
                const reached_map = unsafe { roots[root_index.raw].reached };
                const reached_num = unsafe { IO__ReachedMap__get(reached_map, next.raw, &found_reached) };
                if (found_reached) {
                    const cur_back = unsafe { step.leads_back_to };
                    if (reached_num < cur_back) {
                        unsafe { step.leads_back_to = reached_num; }
                    }
                } else {
                    unsafe { roots[root_index.raw].goTo(next, 0); }
                }
                continue;
            }
            unsafe { mods[step_mod.raw].is_left = true; }
            const leads_back_to = unsafe { step.leads_back_to };
            const step_num = unsafe { step.number };
            const open_pos = unsafe { step.open };
            const leads_back = leads_back_to < step_num;
            unsafe { roots[root_index.raw].way.pop(); }
            if (leads_back) {
                if (importer_step := unsafe { roots[root_index.raw].way.lastPtr() }) {
                    const imp_back = unsafe { importer_step.leads_back_to };
                    if (leads_back_to < imp_back) {
                        unsafe { importer_step.leads_back_to = leads_back_to; }
                    }
                    unsafe { roots[root_index.raw].open.push(step_mod.raw); }
                    continue;
                }
            }
            const open_len = unsafe { roots[root_index.raw].open.len };
            let k = open_pos;
            while (k < open_len) : (k += 1) {
                const idx = unsafe { roots[root_index.raw].open.get(k) };
                unsafe {
                    mods[idx].is_through = true;
                    _.movable.appendFrom(&mods[idx].waiting);
                }
            }
            unsafe { roots[root_index.raw].open.truncate(open_pos); }
            unsafe {
                mods[step_mod.raw].is_through = true;
                _.movable.appendFrom(&mods[step_mod.raw].waiting);
            }
        }
        unsafe { roots[root_index.raw].resetReached(); }
    }

    ~init() {
        _.events.~init();
        if (mods := _.modules_ptr) {
            let i: usize = 0;
            while (i < _.modules_len) : (i += 1) {
                unsafe { mods[i].releaseInner(); }
            }
            unsafe { IO__freeModules(_.modules_ptr, _.modules_cap); }
            _.modules_ptr = null;
            _.modules_len = 0;
            _.modules_cap = 0;
        }
        if (_.by_key != null) {
            unsafe { IO__StringMap__destroy(_.by_key); }
            _.by_key = null;
        }
        if (_.by_key_in_graphs != null) {
            unsafe { IO__GraphMaps__destroy(_.by_key_in_graphs); }
            _.by_key_in_graphs = null;
        }
        _.by_job.~init();
        if (roots := _.roots_ptr) {
            let i: usize = 0;
            while (i < _.roots_len) : (i += 1) {
                unsafe { roots[i].releaseInner(); }
            }
            unsafe { IO__freeRoots(_.roots_ptr, _.roots_cap); }
            _.roots_ptr = null;
            _.roots_len = 0;
            _.roots_cap = 0;
        }
        _.movable.~init();
        _.ready_jobs.~init();
        _.ready_files.~init();
        _.fetched.~init();
    }
}
