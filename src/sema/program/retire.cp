// Source: bun-v1.5.0 src/sema/program/retire.rs | Eco: standalone
//! Retires parsed/bound module trees safely once all active reading tasks finish.

import builtin from "builtin";

pub type FileId = u32;
pub type SessionId = u64;

pub const WORDS: usize = 4;
pub const HERE: u8 = 0;
pub const LEAVING: u8 = 1;
pub const GONE: u8 = 2;
pub const KEPT: u8 = 3;
pub const READ_WITHOUT_REFERENCE: u32 = 1 << 31;
pub const NO_CELL: u32 = 0xFFFF_FFFF;

pub struct Bit {
    word: usize = 0,
    mask: u64 = 0,
    fn eql(other: Bit): bool { return _.word == other.word && _.mask == other.mask; }
}

pub const OUTSIDER: Bit = Bit{ word: 0, mask: 0 };
pub const KEEPS_NOTHING: Bit = Bit{ word: 1, mask: 0 };

pub struct Pin { began: u64 = 0xFFFF_FFFF_FFFF_FFFF, repins_at: u64 = 0xFFFF_FFFF_FFFF_FFFF }
pub const PIN_NONE: Pin = Pin{ began: 0xFFFF_FFFF_FFFF_FFFF, repins_at: 0xFFFF_FFFF_FFFF_FFFF };

pub enum TreeReaders: u8 { ReferencedOnly, EveryTask }
pub struct AddrRange { start: usize = 0, end: usize = 0 }
pub union(enum) Unread { Allocation: *u8!, Part: AddrRange }
pub struct UnreadBlock { time: u64 = 0, session: SessionId = 0, block: Unread = Unread{ Part: AddrRange{} } }
pub struct UnripeEntry { time: u64 = 0, cell: *const ModuleCell! }
pub struct PathFrame { file: u32 = 0, next: u32 = 0 }
pub struct ExtraRefEntry { file: FileId = 0, targets: []const FileId = [] }

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn mutSlice(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (nc < needed) nc *= 2;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.reserve(1);
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        unsafe { if (p := _.ptr) return p[_.len_val]; }
        return null;
    }
    fn swapRemove(*_, idx: usize): T {
        let items = _.mutSlice();
        const removed = items[idx];
        _.len_val -= 1;
        if (idx < _.len_val) items[idx] = items[_.len_val];
        return removed;
    }
    fn clear(*_) { _.len_val = 0; }
    fn take(*_): VecBuf<T> {
        const out = VecBuf<T>{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return out;
    }
    ~init() {
        unsafe {
            if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; }
        }
    }
}

pub struct ListBlock {
    data: ([]u8)? = null,
    fn bytes(*_): []u8 { if (d := _.data) return d; let e: [0]u8 = undefined; return e[0..0]; }
    fn isEmpty(): bool { if (d := _.data) return d.len == 0; return true; }
}

pub struct HirLazy { block: ListBlock = ListBlock{} }
pub struct HirTree {
    lazy: HirLazy = HirLazy{},
    can_list_builtin_decls: bool = false,
    long_lists_freed: bool = false,
    fn freeLongLists(*_) { _.long_lists_freed = true; }
}
pub struct BoundTree {
    block: ListBlock = ListBlock{},
    has_export_stars: bool = false,
    long_lists_freed: bool = false,
    fn freeLongLists(*_) { _.long_lists_freed = true; }
}
pub struct ModuleTrees { hir: HirTree = HirTree{}, bound: BoundTree = BoundTree{} }

pub struct ModuleWithTrees {
    file: FileId = 0,
    file_name: []const u8 = "",
    tree_readers: TreeReaders = .ReferencedOnly,
    closed: bool = true,
    imports_from_unresolved_reexports: bool = false,
    edges: []const FileId = [],
    import_targets: []const FileId = [],
    code_edges: []const FileId = [],
    trees: ModuleTrees = ModuleTrees{},
    fn isClosed(): bool { return _.closed; }
    fn fileName(): []const u8 { return _.file_name; }
}

pub struct ModuleCell {
    module: ModuleWithTrees = ModuleWithTrees{},
    unwatched: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    is_ripe: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    state: std.atomic.Value(u8) = std.atomic.Value(u8).init(HERE),
    awaits_commit: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    component: std.atomic.Value(u32) = std.atomic.Value(u32).init(NO_CELL),
    next_in_component: std.atomic.Value(u32) = std.atomic.Value(u32).init(NO_CELL),
    awaited: std.atomic.Value(u32) = std.atomic.Value(u32).init(0),
    readers: [WORDS]std.atomic.Value(u64) = [
        std.atomic.Value(u64).init(0), std.atomic.Value(u64).init(0),
        std.atomic.Value(u64).init(0), std.atomic.Value(u64).init(0),
    ],
    settling: std.Thread.Mutex = .{},

    static fn initCell(cell: *ModuleCell, module: ModuleWithTrees) {
        cell.module = module;
        cell.unwatched.store(unsafe { @intFromPtr(&cell.module.trees) }, .seq_cst);
        cell.is_ripe.store(false, .seq_cst);
        cell.state.store(HERE, .seq_cst);
        cell.awaits_commit.store(false, .seq_cst);
        cell.component.store(NO_CELL, .seq_cst);
        cell.next_in_component.store(NO_CELL, .seq_cst);
        cell.awaited.store(0, .seq_cst);
        let i: usize = 0;
        while (i < WORDS) : (i += 1) cell.readers[i].store(0, .seq_cst);
    }

    fn trees(*_): *const ModuleTrees! {
        const addr = _.unwatched.load(.acquire);
        if (addr == 0) return _.readWatched();
        return unsafe { @ptrFromInt(addr) };
    }

    fn readFromNowOn(*_, copy: *const ModuleTrees!) {
        _.unwatched.store(unsafe { @intFromPtr(copy) }, .seq_cst);
    }

    fn treesMut(*_): *ModuleTrees! {
        std.debug.assert(_.state.load(.monotonic) != GONE);
        return unsafe { &_.module.trees };
    }

    fn erased(*_): *const ModuleCell! { return unsafe { _ }; }

    fn stopAwaitingCommit(*_): bool {
        const did = _.awaits_commit.swap(false, .seq_cst);
        if (did) * = awaited_commits.fetchSub(1, .seq_cst);
        return did;
    }

    fn decrementAwaited(*_): bool { return _.awaited.fetchSub(1, .seq_cst) == 1; }

    fn beginWatch(*_) {
        _.settling.lock();
        defer _.settling.unlock();
        if (_.state.load(.monotonic) != HERE) return;
        _.unwatched.store(0, .seq_cst);
        tasks_lock.lock();
        defer tasks_lock.unlock();
        const t = tasks_state.time;
        tasks_state.time += 1;
        tasks_state.unripe.push(UnripeEntry{ time: t, cell: _.erased() });
    }

    fn endWatch(*_) {
        const trees_addr = unsafe { @intFromPtr(&_.module.trees) };
        * = _.unwatched.cmpxchgStrong(0, trees_addr, .seq_cst, .seq_cst);
    }

    fn readWatched(*_): *const ModuleTrees! {
        _.beginReading();
        return unsafe { &_.module.trees };
    }

    fn beginReading(*_) {
        const bit = tls_task;
        if (bit.eql(KEEPS_NOTHING)) return;
        if (bit.eql(OUTSIDER)) { _.keepForReader(); return; }
        if ((_.readers[bit.word].load(.monotonic) & bit.mask) != 0) return;
        * = _.readers[bit.word].fetchOr(bit.mask, .seq_cst);
        tls_read.push(_.erased());
        const st = _.state.load(.seq_cst);
        if (st == LEAVING || st == GONE) {
            _.settling.lock();
            const is_gone = _.state.load(.monotonic) == GONE;
            _.settling.unlock();
            if (is_gone) _.stopReaderOfFreedTrees();
        }
    }

    fn stopReaderOfFreedTrees() { @panic("the trees of a module are read after they were freed"); }

    fn keepWhatIsHere(*_): bool {
        _.settling.lock();
        defer _.settling.unlock();
        const is_here = _.state.load(.monotonic) != GONE;
        if (is_here) { _.state.store(KEPT, .seq_cst); _.endWatch(); }
        return is_here;
    }

    fn keepForReader(*_) {
        if (_.state.load(.seq_cst) == KEPT) return;
        if (!_.keepWhatIsHere()) _.stopReaderOfFreedTrees();
    }

    fn letGo(*_) {
        _.settling.lock();
        defer _.settling.unlock();
        if (_.state.load(.monotonic) != HERE) return;
        _.state.store(LEAVING, .seq_cst);
        let any_reader = false;
        let w: usize = 0;
        while (w < WORDS) : (w += 1) {
            if (_.readers[w].load(.seq_cst) != 0) { any_reader = true; break; }
        }
        if (any_reader) { _.state.store(HERE, .seq_cst); return; }
        if (_.module.trees.hir.lazy.block.isEmpty() && _.module.trees.bound.block.isEmpty()) {
            _.state.store(KEPT, .seq_cst);
            _.endWatch();
            return;
        }
        if (builtin.mode == .Debug) {
            let hb = _.module.trees.hir.lazy.block.bytes();
            let i: usize = 0;
            while (i < hb.len) : (i += 1) hb[i] = 0xA5;
            let bb = _.module.trees.bound.block.bytes();
            let j: usize = 0;
            while (j < bb.len) : (j += 1) bb[j] = 0xA5;
        }
        _.module.trees.hir.freeLongLists();
        _.module.trees.bound.freeLongLists();
        _.state.store(GONE, .seq_cst);
    }

    fn isReadWithoutReference(*_): bool {
        if (_.module.tree_readers == .EveryTask || !_.module.isClosed() || _.module.imports_from_unresolved_reexports) return true;
        const t = _.trees();
        return unsafe { t.bound.has_export_stars || t.hir.can_list_builtin_decls };
    }
}

pub struct Tasks {
    time: u64 = 0,
    running: VecBuf<u64> = VecBuf<u64>{},
    taken: [WORDS]u64 = [ 0, 0, 0, 0 ],
    unripe: VecBuf<UnripeEntry> = VecBuf<UnripeEntry>{},
    unread: VecBuf<UnreadBlock> = VecBuf<UnreadBlock>{},
    unread_head: usize = 0,

    fn pin(): Pin { return Pin{ began: _.time, repins_at: tasks_ended.load(.monotonic) + u64(_.running.len()) }; }

    fn compactUnread(*_) {
        if (_.unread_head == 0) return;
        let items = _.unread.mutSlice();
        const rem = items.len - _.unread_head;
        let i: usize = 0;
        while (i < rem) : (i += 1) items[i] = items[_.unread_head + i];
        _.unread.len_val = rem;
        _.unread_head = 0;
    }

    fn retainUnreadBySession(*_, session: SessionId) {
        _.compactUnread();
        let items = _.unread.mutSlice();
        let w: usize = 0;
        let r: usize = 0;
        while (r < items.len) : (r += 1) {
            if (items[r].session != session) { items[w] = items[r]; w += 1; }
        }
        _.unread.len_val = w;
    }

    fn retainUnripeOutside(*_, start_addr: usize, end_addr: usize) {
        let items = _.unripe.mutSlice();
        let w: usize = 0;
        let r: usize = 0;
        while (r < items.len) : (r += 1) {
            const addr = unsafe { @intFromPtr(items[r].cell) };
            if (addr < start_addr || addr >= end_addr) { items[w] = items[r]; w += 1; }
        }
        _.unripe.len_val = w;
    }

    ~init() { _.running.~init(); _.unripe.~init(); _.unread.~init(); }
}

@tls let tls_task: Bit = OUTSIDER;
@tls let tls_pin: Pin = PIN_NONE;
@tls let tls_read: VecBuf<*const ModuleCell!> = VecBuf<*const ModuleCell!>{};

let tasks_lock: std.Thread.Mutex = .{};
let tasks_state: Tasks = Tasks{};
let tasks_ended: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
let awaited_commits: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let releasing_ripe_cells: std.Thread.RwLock = .{};
let has_unread_blocks: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

pub struct ComponentResult {
    component_of: VecBuf<u32> = VecBuf<u32>{},
    count: usize = 0,
    ~init() { _.component_of.~init(); }
}

pub fn numberComponents(starts: []const u32, targets: []const u32): ComponentResult {
    const count: usize = if (starts.len > 0) starts.len - 1 else 0;
    let found_at = VecBuf<u32>{};
    let leads_back_to = VecBuf<u32>{};
    let component_of = VecBuf<u32>{};
    found_at.reserve(count);
    leads_back_to.reserve(count);
    component_of.reserve(count);
    let init_i: usize = 0;
    while (init_i < count) : (init_i += 1) {
        found_at.push(NO_CELL);
        leads_back_to.push(0);
        component_of.push(NO_CELL);
    }
    let open = VecBuf<u32>{};
    let path = VecBuf<PathFrame>{};
    let found: u32 = 0;
    let components: u32 = 0;
    let root: usize = 0;
    while (root < count) : (root += 1) {
        if (found_at.slice()[root] != NO_CELL) continue;
        path.push(PathFrame{ file: u32(root), next: starts[root] });
        while (path.len() > 0) {
            let pslice = path.mutSlice();
            const top_idx = pslice.len - 1;
            const file = usize(pslice[top_idx].file);
            const next = pslice[top_idx].next;
            let fa2 = found_at.mutSlice();
            let lb = leads_back_to.mutSlice();
            let co = component_of.mutSlice();
            if (fa2[file] == NO_CELL) {
                fa2[file] = found;
                lb[file] = found;
                found += 1;
                open.push(u32(file));
            }
            if (next < starts[file + 1]) {
                pslice[top_idx].next += 1;
                const target = usize(targets[usize(next)]);
                if (fa2[target] == NO_CELL) {
                    path.push(PathFrame{ file: u32(target), next: starts[target] });
                } else if (co[target] == NO_CELL) {
                    if (fa2[target] < lb[file]) lb[file] = fa2[target];
                }
                continue;
            }
            * = path.pop();
            if (path.len() > 0) {
                const parent = usize(path.slice()[path.len() - 1].file);
                if (lb[file] < lb[parent]) lb[parent] = lb[file];
            }
            if (lb[file] == fa2[file]) {
                while (member := open.pop()) {
                    co[usize(member)] = components;
                    if (usize(member) == file) break;
                }
                components += 1;
            }
        }
    }
    return ComponentResult{ component_of: move component_of, count: usize(components) };
}

pub struct Files {
    modules: []ModuleCell = [],
    extra_refs: []const ExtraRefEntry = [],
    modules_with_nested_export_collisions: []const FileId = [],

    fn findExtraRefs(file: FileId): []const FileId {
        for (entry of _.extra_refs) { if (entry.file == file) return entry.targets; }
        let e: [0]FileId = undefined; return e[0..0];
    }

    fn collectTargetsOf(file: usize, out: *VecBuf<u32>) {
        const m = _.modules[file].module;
        for (t of m.edges) out.push(t);
        for (t of m.import_targets) out.push(t);
        for (t of m.code_edges) out.push(t);
        for (t of _.findExtraRefs(u32(file))) out.push(t);
    }

    fn referToFilesBesideImports(*_, refs: []const ExtraRefEntry) { if (_.extra_refs.len == 0) _.extra_refs = refs; }
    fn beginWatchOf(*_, file: u32) { if (file != 0) _.modules[usize(file)].beginWatch(); }

    fn letTreesGoBehind(*_, files: []const FileId) {
        const count = _.modules.len;
        let starts = VecBuf<u32>{};
        let targets = VecBuf<u32>{};
        starts.reserve(count + 1);
        let fi: usize = 0;
        while (fi < count) : (fi += 1) {
            starts.push(u32(targets.len()));
            _.collectTargetsOf(fi, *targets);
        }
        starts.push(u32(targets.len()));
        const s_slice = starts.slice();
        const t_slice = targets.slice();
        const comp = numberComponents(s_slice, t_slice);
        const comp_of = comp.component_of.slice();
        const comp_count = comp.count;

        let first_of = VecBuf<u32>{};
        let awaited_arr = VecBuf<u32>{};
        first_of.reserve(comp_count);
        awaited_arr.reserve(comp_count);
        let ci: usize = 0;
        while (ci < comp_count) : (ci += 1) { first_of.push(NO_CELL); awaited_arr.push(0); }
        let fo = first_of.mutSlice();
        let rev_f: usize = count;
        while (rev_f > 0) {
            rev_f -= 1;
            const c = usize(comp_of[rev_f]);
            _.modules[rev_f].next_in_component.store(fo[c], .monotonic);
            fo[c] = u32(rev_f);
        }
        let aw = awaited_arr.mutSlice();
        let f: usize = 0;
        while (f < count) : (f += 1) {
            const c = comp_of[f];
            _.modules[f].component.store(fo[usize(c)], .monotonic);
            if (_.modules[f].state.load(.monotonic) != GONE && _.modules[f].isReadWithoutReference()) {
                aw[usize(c)] |= READ_WITHOUT_REFERENCE;
            }
            let ti: usize = usize(s_slice[f]);
            const t_end = usize(s_slice[f + 1]);
            while (ti < t_end) : (ti += 1) {
                const other = comp_of[usize(t_slice[ti])];
                if (other != c) aw[usize(other)] += 1;
            }
        }
        for (cf of _.modules_with_nested_export_collisions) aw[usize(comp_of[usize(cf)])] |= READ_WITHOUT_REFERENCE;
        let listed: usize = 0;
        for (fid of files) {
            if (!_.modules[usize(fid)].awaits_commit.swap(true, .monotonic)) {
                aw[usize(comp_of[usize(fid)])] += 1;
                listed += 1;
            }
        }
        * = awaited_commits.fetchAdd(listed, .seq_cst);
        let rc: usize = comp_count;
        while (rc > 0) {
            rc -= 1;
            const first = fo[rc];
            _.modules[usize(first)].awaited.store(aw[rc], .monotonic);
            if (aw[rc] != 0) continue;
            let member = first;
            while (member != NO_CELL) {
                const m_idx = usize(member);
                let ti: usize = usize(s_slice[m_idx]);
                const t_end = usize(s_slice[m_idx + 1]);
                while (ti < t_end) : (ti += 1) {
                    const other = usize(comp_of[usize(t_slice[ti])]);
                    if (other != rc) aw[other] -= 1;
                }
                _.beginWatchOf(member);
                member = _.modules[m_idx].next_in_component.load(.monotonic);
            }
        }
    }

    fn noteCommit(*_, file: FileId) {
        const idx = usize(file);
        if (!_.modules[idx].stopAwaitingCommit()) return;
        _.modules[idx].beginReading();
        const first = _.modules[idx].component.load(.monotonic);
        if (!_.modules[usize(first)].decrementAwaited()) return;
        let done = VecBuf<u32>{};
        let scratch = VecBuf<u32>{};
        done.push(first);
        while (cur := done.pop()) {
            let member = cur;
            while (member != NO_CELL) {
                _.beginWatchOf(member);
                scratch.clear();
                _.collectTargetsOf(usize(member), *scratch);
                for (target of scratch.slice()) {
                    const other = _.modules[usize(target)].component.load(.monotonic);
                    if (other != cur && _.modules[usize(other)].decrementAwaited()) done.push(other);
                }
                member = _.modules[usize(member)].next_in_component.load(.monotonic);
            }
        }
    }

    fn isTreeGone(file: FileId): bool { return _.modules[usize(file)].state.load(.seq_cst) == GONE; }
    fn isTreeKept(file: FileId): bool { return _.modules[usize(file)].state.load(.seq_cst) == KEPT; }
    fn keepTree(*_, file: FileId) { _.modules[usize(file)].keepForReader(); }

    fn letNoMoreTreesGo(*_) {
        let i: usize = 0;
        while (i < _.modules.len) : (i += 1) * = _.modules[i].keepWhatIsHere();
    }

    fn watchNoMore(*_) {
        const start_addr = if (_.modules.len > 0) unsafe { @intFromPtr(&_.modules[0]) } else 0;
        const end_addr = start_addr + _.modules.len * @sizeOf(ModuleCell);
        releasing_ripe_cells.lock();
        tasks_lock.lock();
        tasks_state.retainUnripeOutside(start_addr, end_addr);
        tasks_lock.unlock();
        releasing_ripe_cells.unlock();
        let i: usize = 0;
        while (i < _.modules.len) : (i += 1) {
            * = _.modules[i].stopAwaitingCommit();
            _.modules[i].awaited.store(0, .monotonic);
            _.modules[i].component.store(NO_CELL, .monotonic);
            _.modules[i].next_in_component.store(NO_CELL, .monotonic);
            * = _.modules[i].keepWhatIsHere();
        }
    }

    fn forgetWhatWent(*_, index: usize) {
        _.modules[index].state.store(KEPT, .seq_cst);
        _.modules[index].endWatch();
    }
}

pub struct ReadingWithoutKeeping {
    prev: Bit = OUTSIDER,
    static fn begin(): ReadingWithoutKeeping {
        const prev = tls_task;
        tls_task = KEEPS_NOTHING;
        return ReadingWithoutKeeping{ prev: prev };
    }
    ~init() { tls_task = _.prev; }
}

pub struct ReplacedBlock { ptr: (*u8!)? = null, session_readers_are_tasks: SessionId? = null }

pub fn freeAfterTasks(block: *ReplacedBlock): bool {
    if (block.session_readers_are_tasks == null || block.ptr == null) return false;
    const session = block.session_readers_are_tasks.?;
    const raw = block.ptr.?;
    block.ptr = null;
    let one: [1]Unread = [ Unread{ Allocation: raw } ];
    releaseAfterTasks(session, one[0..1]);
    return true;
}

pub fn discardAfterTasks(session: SessionId, parts: []const AddrRange) {
    let items = VecBuf<Unread>{};
    items.reserve(parts.len);
    for (p of parts) items.push(Unread{ Part: p });
    releaseAfterTasks(session, items.slice());
}

fn releaseAfterTasks(session: SessionId, blocks: []const Unread) {
    tasks_lock.lock();
    defer tasks_lock.unlock();
    const t = tasks_state.time;
    tasks_state.time += 1;
    for (b of blocks) tasks_state.unread.push(UnreadBlock{ time: t, session: session, block: b });
    has_unread_blocks.store(true, .seq_cst);
}

pub fn forgetBlocksOf(session: SessionId) {
    if (has_unread_blocks.load(.seq_cst)) {
        releasing_ripe_cells.lock();
        defer releasing_ripe_cells.unlock();
        tasks_lock.lock();
        defer tasks_lock.unlock();
        tasks_state.retainUnreadBySession(session);
    }
}

pub struct ReadingTask {
    bit: Bit = OUTSIDER,
    outer: Bit = OUTSIDER,
    outer_pin: Pin = PIN_NONE,
    read_by_outer: VecBuf<*const ModuleCell!> = VecBuf<*const ModuleCell!>{},

    static fn begin(): ReadingTask {
        tasks_lock.lock();
        let bit = OUTSIDER;
        let w: usize = 0;
        while (w < WORDS) : (w += 1) {
            if (tasks_state.taken[w] != 0xFFFF_FFFF_FFFF_FFFF) {
                const shift: u6 = u6(@ctz(~tasks_state.taken[w]));
                const mask: u64 = (@as(u64, 1)) << shift;
                tasks_state.taken[w] |= mask;
                bit = Bit{ word: w, mask: mask };
                break;
            }
        }
        const began = tasks_state.time;
        tasks_state.running.push(began);
        const new_pin = tasks_state.pin();
        tasks_lock.unlock();

        const outer = tls_task;
        tls_task = bit;
        const outer_pin = tls_pin;
        tls_pin = new_pin;
        let read_by_outer = tls_read.take();
        return ReadingTask{ bit: bit, outer: outer, outer_pin: outer_pin, read_by_outer: move read_by_outer };
    }

    static fn repin() {
        if (tasks_ended.load(.monotonic) >= tls_pin.repins_at) ReadingTask.repinNow();
    }

    static fn repinNow() {
        tasks_lock.lock();
        defer tasks_lock.unlock();
        const began = tls_pin.began;
        let running = tasks_state.running.mutSlice();
        let i: usize = 0;
        while (i < running.len) : (i += 1) {
            if (running[i] == began) { running[i] = tasks_state.time; break; }
        }
        tls_pin = tasks_state.pin();
    }

    ~init() {
        const read = tls_read.take();
        tls_read = _.read_by_outer.take();
        tls_task = _.outer;
        const word = _.bit.word;
        const mask = _.bit.mask;
        const is_more_to_lower = awaited_commits.load(.seq_cst) != 0;
        for (raw_cell of read.slice()) {
            const cell: *ModuleCell! = unsafe { @constCast(raw_cell) };
            unsafe {
                * = cell.readers[word].fetchAnd(~mask, .seq_cst);
                if (is_more_to_lower && cell.is_ripe.load(.seq_cst)) cell.letGo();
            }
        }

        releasing_ripe_cells.lockShared();
        defer releasing_ripe_cells.unlockShared();

        let ripe = VecBuf<*const ModuleCell!>{};
        let unread_out = VecBuf<UnreadBlock>{};
        {
            tasks_lock.lock();
            defer tasks_lock.unlock();
            tasks_state.taken[word] &= ~mask;
            const began = tls_pin.began;
            tls_pin = _.outer_pin;
            const running = tasks_state.running.slice();
            let at: usize = 0;
            while (at < running.len) : (at += 1) {
                if (running[at] == began) { * = tasks_state.running.swapRemove(at); break; }
            }
            * = tasks_ended.fetchAdd(1, .monotonic);
            let first: u64 = 0xFFFF_FFFF_FFFF_FFFF;
            for (t of tasks_state.running.slice()) { if (t < first) first = t; }
            let unripe_items = tasks_state.unripe.mutSlice();
            let w: usize = 0;
            let r: usize = 0;
            while (r < unripe_items.len) : (r += 1) {
                if (unripe_items[r].time < first) ripe.push(unripe_items[r].cell)
                else { unripe_items[w] = unripe_items[r]; w += 1; }
            }
            tasks_state.unripe.len_val = w;
            const unread_items = tasks_state.unread.slice();
            while (tasks_state.unread_head < unread_items.len && unread_items[tasks_state.unread_head].time < first) {
                unread_out.push(unread_items[tasks_state.unread_head]);
                tasks_state.unread_head += 1;
            }
            if (tasks_state.unread_head == unread_items.len) {
                tasks_state.unread.clear();
                tasks_state.unread_head = 0;
            }
        }
        for (entry of unread_out.slice()) {
            switch (entry.block) {
                .Allocation ptr => unsafe { const sl: [*]u8! = @ptrCast(ptr); std.heap.c_allocator.free(sl[0..1]); },
                .Part _ => {},
            }
        }
        for (raw_cell of ripe.slice()) {
            const cell: *ModuleCell! = unsafe { @constCast(raw_cell) };
            unsafe {
                cell.is_ripe.store(true, .seq_cst);
                if (is_more_to_lower) cell.letGo();
            }
        }
    }
}
