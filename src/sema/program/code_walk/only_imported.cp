// Source: bun-v1.5.0 src/sema/program/code_walk/only_imported.rs | Eco: standalone
//! Determines which files of a program are only ever imported (ESM) vs may be loaded by `require()`,
//! computes dominator load order, handles `await import()`, mocks, unknown-name requires, and dual-form modules.

pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32; pub type ParamId = u32;
pub type VarId = u32; pub type PropId = u32; pub type CaseId = u32; pub type MemberId = u32; pub type ClassId = u32;

pub const NOT_LOADED: u32 = 0xFFFF_FFFF; pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = std.heap.page_allocator.alloc(T, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                if (_.len_val > 0) std.mem.copyForwards(T, mem[0.._.len_val], old[0.._.len_val]);
                std.heap.page_allocator.free(old[0.._.cap_val]);
            }
            _.ptr = mem.ptr; _.cap_val = new_cap;
        }
    }

    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) _.reserve(_.len_val + 1);
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    fn fill(*_, count: usize, val: T) {
        _.clear();
        _.reserve(count);
        let i: usize = 0;
        while (i < count) : (i += 1) unsafe { _.ptr.?[i] = val; }
        _.len_val = count;
    }

    fn clone(): VecBuf<T> {
        let out = VecBuf<T>{};
        out.reserve(_.len_val);
        for (item of _.slice()) out.push(item);
        return move out;
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct U32Set {
    items: VecBuf<u32> = VecBuf<u32>{},
    fn contains(val: u32): bool { for (x of _.items.slice()) { if (x == val) return true; } return false; }
    fn insert(*_, val: u32): bool { if (_.contains(val)) return false; _.items.push(val); return true; }
    ~init() { _.items.~init(); }
}

pub enum LoadedBy: u8 {
    Require, ImportAlone, RequireAfterAll,
    fn isImportAlone(): bool { return _ == .ImportAlone; }
}

pub enum ModuleFormat: u8 { Esm, CommonJs, Unknown }
pub enum CodeImportKind: u8 { Import, Require }
pub enum HostLoader: u8 { Default, Js, Ts, Json, Text, Binary }
pub enum Naming: u8 { Sure, Guess }
pub enum SiteResolutionKind: u8 { Constant, ComputedAll, Unresolved }

pub union(enum) ImportSiteKind {
    Import: u32, ExportFrom: u32, ExportStar: StmtId, ImportCall: ExprId,
    Require: ExprId, RequireResolve: ExprId, ImportMetaResolve: ExprId, MockModule: ExprId, Other: u32,

    fn callExpr(): ExprId? {
        return switch (_) {
            .ImportCall e => e, .Require e => e, .RequireResolve e => e,
            .ImportMetaResolve e => e, .MockModule e => e, else => null,
        };
    }
    fn mayRequireFilesNoted(): bool { return switch (_) { .Require => true, else => false }; }
}

pub fn loadingKind(site: ImportSiteKind): CodeImportKind? {
    return switch (site) {
        .RequireResolve => null, .ImportMetaResolve => null, .MockModule => null,
        .Import => .Import, .ExportFrom => .Import, .ExportStar => .Import, .ImportCall => .Import,
        .Require => .Require, .Other => .Require,
    };
}

pub fn isImportStatement(site: ImportSiteKind?): bool {
    const s = site ?? return false;
    return switch (s) { .Import => true, .ExportFrom => true, .ExportStar => true, else => false };
}

// ============================================================================
// Standalone Code-Walk / HIR / Bound Types
// ============================================================================

pub struct SiteResolution { kind: SiteResolutionKind = .Unresolved, file_count: usize = 0 }
pub struct ImportSite { kind: ImportSiteKind = ImportSiteKind{ Other: 0 }, specifier_node: ExprId = EXPR_NONE, loader_attr_id: u32 = 0 }

pub struct LoaderAttributes {
    id: u32 = 0,
    fn isEmpty(): bool { return _.id == 0; }
    fn eql(other: LoaderAttributes): bool { return _.id == other.id; }
    fn requireCode(path: []const u8): bool { return _.id == 0 || path.len > 0; }
}

pub struct CodeTargetInfo { is_name_followed: bool = false }
pub struct ModuleFormats { decided_by_text: bool = false, imported_format: ModuleFormat = .Unknown, declared_format: ModuleFormat = .Unknown }
pub struct DataFileGuess { expr: ExprId = EXPR_NONE, is_guessed: bool = false }
pub struct AnalyzedCode {
    import_sites: []const ImportSite = [], module_format: ModuleFormat = .CommonJs,
    module_formats: ModuleFormats = ModuleFormats{}, names_from_data_files: []const DataFileGuess = [],
    runs_inside_require: bool = false,
}
pub struct CodeInfo { targets: []const CodeTargetInfo = [], resolutions: []const SiteResolution = [], analyzed: AnalyzedCode = AnalyzedCode{} }

pub union(enum) Parent {
    File: void, Expr: ExprId, Stmt: StmtId, VarInit: VarId, Prop: PropId, Case: CaseId,
    FnBody: FnId, ParamDefault: ParamId, MemberInit: MemberId, Other: void,
}
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: MemberId, Other: void }
pub union(enum) MemberOwner { Class: ClassId, Other: void }

pub struct Bound {
    expr_parents: []const Parent = [], stmt_parents: []const Parent = [], param_fn: []const FnId = [],
    var_stmt: []const StmtId = [], prop_owner: []const ExprId = [], case_stmt: []const StmtId = [],
    fn_owners: []const FnOwner = [], member_owners: []const MemberOwner = [], class_owners: []const Parent = [],

    fn parentOfExpr(e: ExprId): Parent { return if (@as(usize, e) < _.expr_parents.len) _.expr_parents[e] else Parent{ Other: {} }; }
    fn parentOfStmt(s: StmtId): Parent { return if (@as(usize, s) < _.stmt_parents.len) _.stmt_parents[s] else Parent{ Other: {} }; }
}

pub struct MiniExpr { pos: u32 = 0, is_await: bool = false }
pub struct MiniHir { exprs: []const MiniExpr = [] }
pub struct ParsedCodeFile { hir: MiniHir = MiniHir{}, bound: Bound = Bound{}, code: CodeInfo = CodeInfo{} }

pub struct LoadKey {
    path: []const u8 = "", loader: HostLoader = .Default,
    fn eql(other: LoadKey): bool { return _.loader == other.loader && std.mem.eql(u8, _.path, other.path); }
}

pub struct FileTarget { key: LoadKey = LoadKey{}, host_module: u32? = null }
pub struct WalkedFile { target: FileTarget = FileTarget{}, targets: []const u32 = [], parsed: ParsedCodeFile? = null, loaded_by: LoadedBy = .Require }
pub struct NamingLoad {
    file: u32 = 0, written_in: u32 = 0, requires: bool = false, naming: Naming = .Sure,
    fn mayBeLeftOut(): bool { return _.naming == .Guess; }
}
pub struct EntryPointInfo { key: LoadKey = LoadKey{}, file_index: u32 = 0, is_mere_guess: bool = false, loads_that_alone_name: ([]const NamingLoad)? = null }

pub struct WalkState {
    files: []WalkedFile = [],
    fn forgetParsedFile(*_, index: u32) { if (@as(usize, index) < _.files.len) _.files[index].parsed = null; }
}

pub struct CodeLoadContext {
    entries: []const EntryPointInfo = [], may_load_again: bool = false,
    has_module_form_loader: bool = false, plugin_source: bool = false,
    no_guess_called: bool = false, added_forms: u32 = 0,

    fn isEntryPoint(key: LoadKey): bool { for (ep of _.entries) { if (ep.key.eql(key)) return true; } return false; }
    fn loadsThatAloneName(key: LoadKey): ([]const NamingLoad)? { for (ep of _.entries) { if (ep.key.eql(key)) return ep.loads_that_alone_name; } return null; }
    fn letNoGuessIn(*_, path: ([]const u8)?) { * = path; _.no_guess_called = true; }
    fn leaveOutFoundEntryPoints(*_, dead: []const LoadKey) { * = dead; }
    fn addModuleForm(*_, path: []const u8): bool { * = path; _.added_forms += 1; return true; }
    fn noteFileRequiredByUnknownName(*_, requirer_path: []const u8, target_path: []const u8) { * = requirer_path; * = target_path; }
}

// ============================================================================
// NamedFiles & FileLists CSR Graphs
// ============================================================================

pub struct NamedEntry { target: u32 = NOT_LOADED, site: ImportSiteKind? = null }
pub struct U32Pair { first: u32 = 0, second: u32 = 0 }

pub struct NamedFiles {
    starts: VecBuf<u32> = VecBuf<u32>{},
    named: VecBuf<NamedEntry> = VecBuf<NamedEntry>{},
    is_followed: VecBuf<bool> = VecBuf<bool>{},

    static fn build(files: []const WalkedFile): NamedFiles {
        let starts = VecBuf<u32>{};
        let named = VecBuf<NamedEntry>{};
        let is_followed = VecBuf<bool>{};
        starts.reserve(files.len + 1);
        starts.push(0);
        for (file of files) {
            if (parsed := file.parsed) {
                let target_idx: usize = 0;
                const sites = parsed.code.analyzed.import_sites;
                const res_list = parsed.code.resolutions;
                let s_idx: usize = 0;
                while (s_idx < sites.len && s_idx < res_list.len) : (s_idx += 1) {
                    const count = res_list[s_idx].file_count;
                    let k: usize = 0;
                    while (k < count && target_idx < file.targets.len) : (k += 1) {
                        const tgt = file.targets[target_idx];
                        const followed = target_idx < parsed.code.targets.len && parsed.code.targets[target_idx].is_name_followed;
                        if (tgt != NOT_LOADED) {
                            named.push(NamedEntry{ target: tgt, site: sites[s_idx].kind });
                            is_followed.push(followed);
                        }
                        target_idx += 1;
                    }
                }
                while (target_idx < file.targets.len) : (target_idx += 1) {
                    const tgt = file.targets[target_idx];
                    if (tgt != NOT_LOADED) { named.push(NamedEntry{ target: tgt, site: null }); is_followed.push(false); }
                }
            }
            starts.push(@as(u32, @intCast(named.len())));
        }
        return NamedFiles{ starts: move starts, named: move named, is_followed: move is_followed };
    }

    fn of(file: u32): []const NamedEntry {
        const idx = @as(usize, file);
        return _.named.slice()[@as(usize, _.starts.slice()[idx])..@as(usize, _.starts.slice()[idx + 1])];
    }

    fn isFollowedOf(file: u32): []const bool {
        const idx = @as(usize, file);
        return _.is_followed.slice()[@as(usize, _.starts.slice()[idx])..@as(usize, _.starts.slice()[idx + 1])];
    }

    ~init() { _.starts.~init(); _.named.~init(); _.is_followed.~init(); }
}

pub struct FileLists {
    starts: VecBuf<u32> = VecBuf<u32>{},
    files: VecBuf<u32> = VecBuf<u32>{},

    static fn build(count: usize, pairs: []const U32Pair): FileLists {
        let starts = VecBuf<u32>{};
        starts.fill(count + 1, 0);
        for (p of pairs) unsafe { starts.ptr.?[@as(usize, p.first) + 1] += 1; }
        let i: usize = 0;
        while (i < count) : (i += 1) unsafe { starts.ptr.?[i + 1] += starts.ptr.?[i]; }
        let next = starts.clone();
        let files = VecBuf<u32>{};
        files.fill(pairs.len, 0);
        for (p of pairs) {
            const idx = @as(usize, p.first);
            const place = unsafe { next.ptr.?[idx] };
            unsafe { files.ptr.?[@as(usize, place)] = p.second; next.ptr.?[idx] = place + 1; }
        }
        return FileLists{ starts: move starts, files: move files };
    }

    fn of(file: u32): []const u32 {
        const idx = @as(usize, file);
        if (idx + 1 >= _.starts.len()) return [];
        return _.files.slice()[@as(usize, _.starts.slice()[idx])..@as(usize, _.starts.slice()[idx + 1])];
    }

    ~init() { _.starts.~init(); _.files.~init(); }
}

fn isModule(file: *const WalkedFile): bool {
    if (parsed := file.parsed) return parsed.code.analyzed.module_format == .Esm;
    return false;
}

// ============================================================================
// Behind & LoadOrder (Dominator Tree + Statement-Order Analysis)
// ============================================================================

pub struct Behind {
    lowest: u32 = NOT_LOADED,
    amid_statements: VecBuf<u32> = VecBuf<u32>{},

    fn clone(): Behind { return Behind{ lowest: _.lowest, amid_statements: _.amid_statements.clone() }; }

    fn insertSorted(*_, val: u32): bool {
        const sl = _.amid_statements.slice();
        let lo: usize = 0;
        let hi: usize = sl.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (sl[mid] < val) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo < sl.len && sl[lo] == val) return false;
        _.amid_statements.push(val);
        let j = _.amid_statements.len() - 1;
        while (j > lo) : (j -= 1) unsafe { _.amid_statements.ptr.?[j] = _.amid_statements.ptr.?[j - 1]; }
        unsafe { _.amid_statements.ptr.?[lo] = val; }
        return true;
    }

    ~init() { _.amid_statements.~init(); }
}

pub struct BehindVec {
    ptr: ([*]Behind!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn initCount(count: usize): BehindVec {
        if (count == 0) return BehindVec{};
        let mem = unsafe { std.heap.page_allocator.alloc(Behind, count) } catch @panic("OOM");
        let i: usize = 0;
        while (i < count) : (i += 1) mem[i] = Behind{};
        return BehindVec{ ptr: mem.ptr, len_val: count, cap_val: count };
    }

    fn at(idx: usize): *const Behind { return unsafe { &_.ptr.?[idx] }; }
    fn atMut(*_, idx: usize): *Behind { return unsafe { &_.ptr.?[idx] }; }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) unsafe { p[i].~init(); }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

struct WayStep { file: u32 = 0, next: usize = 0 }

struct StatementsFollowed {
    importers: FileLists = FileLists{}, imported_in_order: FileLists = FileLists{},
    may_be_mocked: VecBuf<bool> = VecBuf<bool>{}, run_by_statements: VecBuf<u32> = VecBuf<u32>{},
    ~init() { _.importers.~init(); _.imported_in_order.~init(); _.may_be_mocked.~init(); _.run_by_statements.~init(); }
}

pub struct LoadOrder {
    above: VecBuf<u32> = VecBuf<u32>{},
    left_at: VecBuf<u32> = VecBuf<u32>{},
    importers: FileLists = FileLists{},
    imported_in_order: FileLists = FileLists{},
    loaders: FileLists = FileLists{},
    runs_amid_statements: VecBuf<bool> = VecBuf<bool>{},
    may_be_mocked: VecBuf<bool> = VecBuf<bool>{},

    fn anyFile(): u32 { return @as(u32, @intCast(_.above.len())) - 2; }
    fn host(): u32 { return @as(u32, @intCast(_.above.len())) - 1; }

    static fn build(context: *const CodeLoadContext, state: *const WalkState, is_of_program: []const bool, named: *const NamedFiles): LoadOrder {
        const files = state.files;
        const count = files.len + 2;
        let followed = followStatements(files, is_of_program, named);
        let above = VecBuf<u32>{}; above.fill(count, NOT_LOADED);
        let left_at = VecBuf<u32>{}; left_at.fill(count, NOT_LOADED);
        let runs_amid = VecBuf<bool>{}; runs_amid.fill(count, false);

        let order = LoadOrder{
            above: move above, left_at: move left_at,
            importers: move followed.importers, imported_in_order: move followed.imported_in_order,
            loaders: FileLists{}, runs_amid_statements: move runs_amid, may_be_mocked: move followed.may_be_mocked,
        };
        const any_file = order.anyFile();
        const host_id = order.host();
        let load_pairs = VecBuf<U32Pair>{};
        let idx: usize = 0;
        while (idx < files.len) : (idx += 1) {
            if (!is_of_program[idx]) continue;
            const file_u32 = @as(u32, @intCast(idx));
            for (tgt of files[idx].targets) { if (tgt != NOT_LOADED) load_pairs.push(U32Pair{ first: file_u32, second: tgt }); }
            if (loadsUnderUnknownName(&files[idx])) load_pairs.push(U32Pair{ first: file_u32, second: any_file });
        }
        let f_idx: u32 = 0;
        while (f_idx < any_file) : (f_idx += 1) {
            if (is_of_program[@as(usize, f_idx)]) load_pairs.push(U32Pair{ first: any_file, second: f_idx });
        }
        for (ep of context.entries) load_pairs.push(U32Pair{ first: host_id, second: ep.file_index });
        let loads = FileLists.build(count, load_pairs.slice());

        let in_order_left = VecBuf<u32>{}; in_order_left.reserve(count);
        let loader_pairs = VecBuf<U32Pair>{}; loader_pairs.reserve(loads.files.len());
        let is_met = VecBuf<bool>{}; is_met.fill(count, false);
        unsafe { is_met.ptr.?[@as(usize, host_id)] = true; }
        let way = VecBuf<WayStep>{};
        way.push(WayStep{ file: host_id, next: 0 });
        while (!way.isEmpty()) {
            const top_idx = way.len() - 1;
            const cur_file = unsafe { way.ptr.?[top_idx].file };
            const cur_next = unsafe { way.ptr.?[top_idx].next };
            const targets = loads.of(cur_file);
            if (cur_next >= targets.len) {
                unsafe { order.left_at.ptr.?[@as(usize, cur_file)] = @as(u32, @intCast(in_order_left.len())); }
                in_order_left.push(cur_file);
                * = way.pop();
                continue;
            }
            const target = targets[cur_next];
            unsafe { way.ptr.?[top_idx].next = cur_next + 1; }
            loader_pairs.push(U32Pair{ first: target, second: cur_file });
            const was_met = unsafe { is_met.ptr.?[@as(usize, target)] };
            unsafe { is_met.ptr.?[@as(usize, target)] = true; }
            if (!was_met) way.push(WayStep{ file: target, next: 0 });
        }
        let loaders = FileLists.build(count, loader_pairs.slice());

        unsafe { order.above.ptr.?[@as(usize, host_id)] = host_id; }
        let has_changed = true;
        while (has_changed) {
            has_changed = false;
            if (in_order_left.len() > 1) {
                let k = in_order_left.len() - 1;
                while (k > 0) {
                    k -= 1;
                    const file = in_order_left.slice()[k];
                    let lowest: u32 = NOT_LOADED;
                    for (ldr of loaders.of(file)) {
                        if (order.above.slice()[@as(usize, ldr)] == NOT_LOADED) continue;
                        lowest = if (lowest == NOT_LOADED) ldr else order.lowestAboveBoth(lowest, ldr);
                    }
                    if (lowest != NOT_LOADED) {
                        const prev = order.above.slice()[@as(usize, file)];
                        unsafe { order.above.ptr.?[@as(usize, file)] = lowest; }
                        if (prev != lowest) has_changed = true;
                    }
                }
            }
        }
        order.loaders = move loaders;
        order.followLoadsAmidStatements(&loads, move followed.run_by_statements);
        return move order;
    }

    fn followLoadsAmidStatements(*_, loads: *const FileLists, move to_visit_in: VecBuf<u32>) {
        let to_visit = move to_visit_in;
        const any_file = _.anyFile();
        while (file := to_visit.pop()) {
            if (file != any_file) {
                const already = _.runs_amid_statements.slice()[@as(usize, file)];
                unsafe { _.runs_amid_statements.ptr.?[@as(usize, file)] = true; }
                if (!already) {
                    for (tgt of loads.of(file)) { if (!_.standsAbove(tgt, file)) to_visit.push(tgt); }
                }
            }
        }
    }

    fn standsAbove(upper: u32, start_file: u32): bool {
        let file = start_file;
        while (file != _.host() && _.above.slice()[@as(usize, file)] != NOT_LOADED) {
            file = _.above.slice()[@as(usize, file)];
            if (file == upper) return true;
        }
        return false;
    }

    fn isImportedInFront(file: u32, loader: u32): bool {
        let first_to_run = loader;
        while (_.runs_amid_statements.slice()[@as(usize, _.above.slice()[@as(usize, first_to_run)])]) {
            first_to_run = _.above.slice()[@as(usize, first_to_run)];
        }
        for (ldr of _.loaders.of(first_to_run)) {
            if (_.runs_amid_statements.slice()[@as(usize, ldr)]) {
                let cur = ldr;
                while (cur != first_to_run && cur != _.host()) cur = _.above.slice()[@as(usize, cur)];
                if (cur != first_to_run) return false;
            }
        }
        let mod_file = _.above.slice()[@as(usize, first_to_run)];
        const imported = _.imported_in_order.of(mod_file);
        const pos_file = indexOfU32(imported, file);
        const pos_behind = indexOfU32(imported, first_to_run);
        if (pos_file != null && pos_behind != null && pos_file.? < pos_behind.?) return true;
        while (mod_file != _.host()) {
            mod_file = _.above.slice()[@as(usize, mod_file)];
            if (indexOfU32(_.imported_in_order.of(mod_file), file) != null) return true;
        }
        return false;
    }

    fn isLoadedByImportOfAwaited(file: u32, walked_file: *const WalkedFile, site: ImportSiteKind, awaited_map: *const AwaitedMap): bool {
        let is_met = U32Set{};
        let to_visit = VecBuf<u32>{};
        to_visit.push(file);
        while (loaded := to_visit.pop()) {
            if (!_.may_be_mocked.slice()[@as(usize, loaded)]) {
                for (entry of awaited_map.entries.slice()) {
                    if (entry.imported_file == loaded && runsBehind(walked_file, site, &entry.item)) return true;
                }
            }
            for (imp of _.importers.of(loaded)) { if (is_met.insert(imp)) to_visit.push(imp); }
        }
        return false;
    }

    fn lowestAboveBoth(a_in: u32, b_in: u32): u32 {
        let one = a_in;
        let other = b_in;
        while (one != other) {
            while (_.left_at.slice()[@as(usize, one)] < _.left_at.slice()[@as(usize, other)]) one = _.above.slice()[@as(usize, one)];
            while (_.left_at.slice()[@as(usize, other)] < _.left_at.slice()[@as(usize, one)]) other = _.above.slice()[@as(usize, other)];
        }
        return one;
    }

    fn loadIn(file: u32): Behind {
        const lowest: u32 = if (_.left_at.slice()[@as(usize, file)] == NOT_LOADED) _.host() else file;
        let amid = VecBuf<u32>{};
        if (_.runs_amid_statements.slice()[@as(usize, file)]) amid.push(lowest);
        return Behind{ lowest: lowest, amid_statements: move amid };
    }

    fn note(load: *const Behind, behind: *Behind): bool {
        const lowest: u32 = if (behind.lowest == NOT_LOADED) load.lowest
            else if (load.lowest == NOT_LOADED) behind.lowest
            else _.lowestAboveBoth(behind.lowest, load.lowest);
        let has_changed = behind.lowest != lowest;
        behind.lowest = lowest;
        for (ldr of load.amid_statements.slice()) { if (behind.insertSorted(ldr)) has_changed = true; }
        return has_changed;
    }

    fn listFilesAbove(behind: *const Behind): U32Set {
        let above = U32Set{};
        let lower = behind.lowest;
        while (above.insert(lower)) lower = _.above.slice()[@as(usize, lower)];
        return move above;
    }

    fn isLoadedWith(file: u32, behind: *const Behind): bool {
        let above = _.listFilesAbove(behind);
        if (above.contains(file)) return true;
        for (ldr of behind.amid_statements.slice()) { if (!_.isImportedInFront(file, ldr)) return false; }
        return _.isImportedByStatements(file, &above);
    }

    fn isImportedByStatements(file: u32, above: *const U32Set): bool {
        let is_met = U32Set{};
        let to_visit = VecBuf<u32>{};
        to_visit.push(file);
        while (imported := to_visit.pop()) {
            for (imp of _.importers.of(imported)) {
                if (above.contains(imp)) return true;
                if (is_met.insert(imp)) to_visit.push(imp);
            }
        }
        return false;
    }

    ~init() {
        _.above.~init(); _.left_at.~init(); _.importers.~init(); _.imported_in_order.~init();
        _.loaders.~init(); _.runs_amid_statements.~init(); _.may_be_mocked.~init();
    }
}

fn followStatements(files: []const WalkedFile, is_of_program: []const bool, named: *const NamedFiles): StatementsFollowed {
    const count = files.len + 2;
    let may_be_mocked = VecBuf<bool>{};
    may_be_mocked.fill(count, false);
    let is_any_file_mocked = false;
    let idx: usize = 0;
    while (idx < files.len) : (idx += 1) {
        if (!is_of_program[idx]) continue;
        if (namesUnknownMock(&files[idx])) is_any_file_mocked = true;
        for (entry of named.of(@as(u32, @intCast(idx)))) {
            if (s := entry.site) {
                switch (s) {
                    .MockModule => { unsafe { may_be_mocked.ptr.?[@as(usize, entry.target)] = true; } },
                    else => {},
                }
            }
        }
    }
    let run_by_statements = VecBuf<u32>{};
    let imported_in_order = VecBuf<U32Pair>{};
    idx = 0;
    while (idx < files.len) : (idx += 1) {
        if (!is_of_program[idx]) continue;
        for (entry of named.of(@as(u32, @intCast(idx)))) {
            if (!isImportStatement(entry.site)) continue;
            if (!is_any_file_mocked && !may_be_mocked.slice()[@as(usize, entry.target)]) {
                imported_in_order.push(U32Pair{ first: @as(u32, @intCast(idx)), second: entry.target });
            }
            const imp_file = &files[@as(usize, entry.target)];
            if (!isModule(imp_file) && imp_file.target.host_module == null) run_by_statements.push(entry.target);
        }
    }
    let importers = VecBuf<U32Pair>{};
    for (p of imported_in_order.slice()) importers.push(U32Pair{ first: p.second, second: p.first });
    if (is_any_file_mocked) {
        let j: usize = 0;
        while (j < files.len) : (j += 1) unsafe { may_be_mocked.ptr.?[j] = true; }
    }
    return StatementsFollowed{
        importers: FileLists.build(count, importers.slice()),
        imported_in_order: FileLists.build(count, imported_in_order.slice()),
        may_be_mocked: move may_be_mocked,
        run_by_statements: move run_by_statements,
    };
}

// ============================================================================
// Awaited Imports & Unknown-Name Requires
// ============================================================================

struct AwaitedImport { place: u32 = 0, body: FnId? = null }
struct AwaitedMapEntry { imported_file: u32 = 0, item: AwaitedImport = AwaitedImport{} }
struct AwaitedMap { entries: VecBuf<AwaitedMapEntry> = VecBuf<AwaitedMapEntry>{}, fn isEmpty(): bool { return _.entries.isEmpty(); } ~init() { _.entries.~init(); } }
struct PlaceCount { place: u32 = 0, count: u32 = 0 }

fn isTargetBody(parent: Parent, body: FnId?): bool {
    return switch (parent) { .File => body == null, .FnBody f => body == f, else => false };
}

fn standsInBody(bound: *const Bound, expression: ExprId, body: FnId?): bool {
    let parent = bound.parentOfExpr(expression);
    while (!isTargetBody(parent, body)) {
        let fn_opt: FnId? = null;
        switch (parent) {
            .FnBody f => { fn_opt = f; },
            .ParamDefault p => { if (@as(usize, p) < bound.param_fn.len) fn_opt = bound.param_fn[p]; },
            else => {},
        }
        let fn_owner: FnOwner? = null;
        if (f := fn_opt) { if (@as(usize, f) < bound.fn_owners.len) fn_owner = bound.fn_owners[f]; }
        let member_opt: MemberId? = null;
        switch (parent) {
            .MemberInit m => { member_opt = m; },
            else => { if (fo := fn_owner) { switch (fo) { .Member m => { member_opt = m; }, else => {} } } },
        }
        switch (parent) {
            .Expr outer => { if (outer != EXPR_NONE) { parent = bound.parentOfExpr(outer); continue; } },
            .Stmt st => { if (st != STMT_NONE) { parent = bound.parentOfStmt(st); continue; } },
            .VarInit v => { parent = Parent{ Stmt: bound.var_stmt[v] }; continue; },
            .Prop p => { parent = Parent{ Expr: bound.prop_owner[p] }; continue; },
            .Case c => { parent = Parent{ Stmt: bound.case_stmt[c] }; continue; },
            else => {},
        }
        if (fo := fn_owner) {
            switch (fo) {
                .Expr made_by => { parent = Parent{ Expr: made_by }; continue; },
                .Stmt decl_by => {
                    const outer = bound.parentOfStmt(decl_by);
                    if (isTargetBody(outer, body)) return false;
                    parent = outer;
                    continue;
                },
                else => {},
            }
        }
        if (m := member_opt) {
            if (@as(usize, m) < bound.member_owners.len) {
                switch (bound.member_owners[m]) {
                    .Class cid => { parent = bound.class_owners[cid]; continue; },
                    .Other => return false,
                }
            }
        }
        return false;
    }
    return true;
}

fn findAwaitedImports(file: *const WalkedFile, named: []const NamedEntry): AwaitedMap {
    const parsed = file.parsed ?? return AwaitedMap{};
    let out = AwaitedMap{};
    const hir = &parsed.hir;
    const bound = &parsed.bound;
    let counts = VecBuf<PlaceCount>{};
    for (entry of named) {
        const site = entry.site ?? continue;
        const call_expr: ExprId = switch (site) { .ImportCall c => c, else => continue };
        const outer: ExprId = switch (bound.parentOfExpr(call_expr)) { .Expr e => e, else => continue };
        const statement: StmtId = switch (bound.parentOfExpr(outer)) { .Stmt s => s, .VarInit v => bound.var_stmt[v], else => continue };
        let body: FnId? = null;
        switch (bound.parentOfStmt(statement)) { .File => { body = null; }, .FnBody f => { body = f; }, else => continue }
        if (@as(usize, outer) < hir.exprs.len && hir.exprs[outer].is_await) {
            const place = hir.exprs[call_expr].pos;
            incrementPlaceCount(*counts, place);
            out.entries.push(AwaitedMapEntry{ imported_file: entry.target, item: AwaitedImport{ place: place, body: body } });
        }
    }
    let write: usize = 0;
    let read: usize = 0;
    while (read < out.entries.len_val) : (read += 1) {
        const cur = unsafe { out.entries.ptr.?[read] };
        if (getPlaceCount(counts.slice(), cur.item.place) == 1) {
            unsafe { out.entries.ptr.?[write] = cur; }
            write += 1;
        }
    }
    out.entries.len_val = write;
    return move out;
}

fn runsBehind(file: *const WalkedFile, site: ImportSiteKind, awaited: *const AwaitedImport): bool {
    const parsed = file.parsed ?? return false;
    const call = site.callExpr() ?? return false;
    if (@as(usize, call) >= parsed.hir.exprs.len) return false;
    return awaited.place < parsed.hir.exprs[call].pos && standsInBody(&parsed.bound, call, awaited.body);
}

fn namesUnknownMock(file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    const sites = parsed.code.analyzed.import_sites;
    const res = parsed.code.resolutions;
    let i: usize = 0;
    while (i < sites.len && i < res.len) : (i += 1) {
        if (res[i].kind == .ComputedAll) { switch (sites[i].kind) { .MockModule => return true, else => {} } }
    }
    return false;
}

fn namesUnknownAny(file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    const sites = parsed.code.analyzed.import_sites;
    const res = parsed.code.resolutions;
    let i: usize = 0;
    while (i < sites.len && i < res.len) : (i += 1) { if (res[i].kind == .ComputedAll) return true; }
    return false;
}

fn loadsUnderUnknownName(file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    const sites = parsed.code.analyzed.import_sites;
    const res = parsed.code.resolutions;
    let i: usize = 0;
    while (i < sites.len && i < res.len) : (i += 1) {
        if (res[i].kind == .ComputedAll && loadingKind(sites[i].kind) != null) return true;
    }
    return false;
}

struct RequirerInfo {
    path: []const u8 = "", loader: HostLoader = .Default, index: u32 = 0,
    fn isLessThan(other: RequirerInfo): bool {
        const cmp = compareBytes(_.path, other.path);
        if (cmp != 0) return cmp < 0;
        if (@intFromEnum(_.loader) != @intFromEnum(other.loader)) return @intFromEnum(_.loader) < @intFromEnum(other.loader);
        return _.index < other.index;
    }
}

struct RequiresOfUnknownNames {
    attributes: LoaderAttributes = LoaderAttributes{}, behind: Behind = Behind{}, requirer: RequirerInfo? = null,
    ~init() { _.behind.~init(); }
}

struct RequiresList {
    ptr: ([*]RequiresOfUnknownNames!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const RequiresOfUnknownNames {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let e: [0]RequiresOfUnknownNames = undefined;
        return e[0..0];
    }

    fn push(*_, move item: RequiresOfUnknownNames): usize {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.page_allocator.alloc(RequiresOfUnknownNames, nc) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(RequiresOfUnknownNames, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr; _.cap_val = nc;
            }
        }
        const idx = _.len_val;
        unsafe { _.ptr.?[idx] = move item; }
        _.len_val += 1;
        return idx;
    }

    fn sortEntries(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) : (j -= 1) {
                if (requiresGreater(unsafe { &_.ptr.?[j - 1] }, unsafe { &_.ptr.?[j] })) {
                    unsafe { const tmp = _.ptr.?[j - 1]; _.ptr.?[j - 1] = _.ptr.?[j]; _.ptr.?[j] = tmp; }
                } else break;
            }
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) unsafe { p[i].~init(); }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

fn requiresGreater(a: *const RequiresOfUnknownNames, b: *const RequiresOfUnknownNames): bool {
    const a_ne = !a.attributes.isEmpty();
    const b_ne = !b.attributes.isEmpty();
    if (a_ne != b_ne) return a_ne && !b_ne;
    if (a.requirer != null && b.requirer != null) return b.requirer.?.isLessThan(a.requirer.?);
    return a.requirer != null && b.requirer == null;
}

fn findRequiresOfUnknownNames(files: []const WalkedFile, is_of_program: []const bool, order: *const LoadOrder): RequiresList {
    let found = RequiresList{};
    let idx: usize = 0;
    while (idx < files.len) : (idx += 1) {
        if (!is_of_program[idx]) continue;
        const parsed = files[idx].parsed ?? continue;
        const key = files[idx].target.key;
        const req_info = RequirerInfo{ path: key.path, loader: key.loader, index: @as(u32, @intCast(idx)) };
        const sites = parsed.code.analyzed.import_sites;
        const res = parsed.code.resolutions;
        let s_idx: usize = 0;
        while (s_idx < sites.len && s_idx < res.len) : (s_idx += 1) {
            if (res[s_idx].kind != .ComputedAll || loadingKind(sites[s_idx].kind) != .Require) continue;
            const attrs = LoaderAttributes{ id: sites[s_idx].loader_attr_id };
            let place: usize? = null;
            let k: usize = 0;
            while (k < found.len_val) : (k += 1) {
                if (unsafe { found.ptr.?[k].attributes.eql(attrs) }) { place = k; break; }
            }
            const target_idx = place ?? found.push(RequiresOfUnknownNames{ attributes: attrs, behind: Behind{}, requirer: null });
            let load_behind = order.loadIn(@as(u32, @intCast(idx)));
            * = order.note(&load_behind, unsafe { &found.ptr.?[target_idx].behind });
            if (sites[s_idx].kind.mayRequireFilesNoted()) {
                const prev_opt = unsafe { found.ptr.?[target_idx].requirer };
                if (prev := prev_opt) {
                    if (req_info.isLessThan(prev)) unsafe { found.ptr.?[target_idx].requirer = req_info; }
                } else {
                    unsafe { found.ptr.?[target_idx].requirer = req_info; }
                }
            }
        }
    }
    found.sortEntries();
    return move found;
}

// ============================================================================
// Core Require / Import Resolution Analysis
// ============================================================================

pub struct LoadsOfFile {
    may_be_required: bool = false,
    runs_inside_require: bool = false,
    first_load_decides: bool = false,
    requirer_by_unknown_name: u32? = null,
}

fn findFilesThatRequireMayLoad(context: *const CodeLoadContext, state: *const WalkState, asked: []const u32): VecBuf<LoadsOfFile> {
    const files = state.files;
    let is_of_program = findFilesOfProgram(context, state);
    let named = NamedFiles.build(files);
    let order = LoadOrder.build(context, state, is_of_program.slice(), &named);
    let named_behind = BehindVec.initCount(files.len);
    let required_behind = BehindVec.initCount(files.len);
    let imported_behind = BehindVec.initCount(files.len);
    let to_visit = VecBuf<u32>{};

    let imported_flags = VecBuf<bool>{}; imported_flags.fill(files.len, false);
    let resolved_flags = VecBuf<bool>{}; resolved_flags.fill(files.len, false);
    let f_idx: usize = 0;
    while (f_idx < files.len) : (f_idx += 1) {
        if (!is_of_program.slice()[f_idx]) continue;
        for (entry of named.of(@as(u32, @intCast(f_idx)))) {
            if (s := entry.site) {
                if (loadingKind(s) == .Import) unsafe { imported_flags.ptr.?[@as(usize, entry.target)] = true; }
                switch (s) {
                    .RequireResolve => { unsafe { resolved_flags.ptr.?[@as(usize, entry.target)] = true; } },
                    else => {},
                }
            }
        }
    }

    for (ep of context.entries) {
        const idx = @as(usize, ep.file_index);
        if (loads := ep.loads_that_alone_name) {
            for (load of loads) {
                if (!load.requires) continue;
                const w = @as(usize, load.written_in);
                if (w >= is_of_program.len() || !is_of_program.slice()[w]) continue;
                let behind = order.loadIn(load.file);
                * = order.note(&behind, required_behind.atMut(idx));
                if (load.naming != .Sure && imported_flags.slice()[idx]) continue;
                * = order.note(&behind, named_behind.atMut(idx));
                if (isModule(&files[idx]) && order.note(&behind, imported_behind.atMut(idx))) to_visit.push(ep.file_index);
            }
        } else {
            let host_behind = order.loadIn(order.host());
            named_behind.atMut(idx).~init();
            unsafe { named_behind.ptr.?[idx] = move host_behind; }
        }
    }

    f_idx = 0;
    while (f_idx < files.len) : (f_idx += 1) {
        if (!is_of_program.slice()[f_idx]) continue;
        const file_u32 = @as(u32, @intCast(f_idx));
        const entries = named.of(file_u32);
        const followed = named.isFollowedOf(file_u32);
        let awaited = findAwaitedImports(&files[f_idx], entries);
        let j: usize = 0;
        while (j < entries.len) : (j += 1) {
            const target = entries[j].target;
            const site = entries[j].site;
            let kind: CodeImportKind? = null;
            if (s := site) { kind = loadingKind(s); if (kind == null) continue; }
            if (kind == .Import) continue;
            if (s := site) {
                if (!awaited.isEmpty() && order.isLoadedByImportOfAwaited(target, &files[f_idx], s, &awaited)) continue;
            }
            let cur_behind = order.loadIn(file_u32);
            const t_idx = @as(usize, target);
            * = order.note(&cur_behind, required_behind.atMut(t_idx));
            if (followed[j] && imported_flags.slice()[t_idx]) continue;
            * = order.note(&cur_behind, named_behind.atMut(t_idx));
            if (kind == .Require && isModule(&files[t_idx]) && order.note(&cur_behind, imported_behind.atMut(t_idx))) {
                to_visit.push(target);
            }
        }
    }

    let requires_of_unknown = findRequiresOfUnknownNames(files, is_of_program.slice(), &order);
    let req_by_unknown = VecBuf<U32Pair>{};
    for (file of asked) {
        const f_i = @as(usize, file);
        const path = files[f_i].target.key.path;
        let behind = required_behind.atMut(f_i);
        const alone = behind.lowest == NOT_LOADED;
        let requirer: RequirerInfo? = null;
        for (req of requires_of_unknown.slice()) {
            if (req.attributes.requireCode(path)) {
                * = order.note(&req.behind, behind);
                if (requirer == null) requirer = req.requirer;
            }
        }
        if (alone) { if (r := requirer) req_by_unknown.push(U32Pair{ first: file, second: r.index }); }
    }

    while (file := to_visit.pop()) {
        let behind = imported_behind.at(@as(usize, file)).clone();
        for (entry of named.of(file)) {
            let kind: CodeImportKind? = null;
            if (s := entry.site) { kind = loadingKind(s); if (kind == null) continue; }
            if (kind != .Require && order.note(&behind, imported_behind.atMut(@as(usize, entry.target)))) to_visit.push(entry.target);
        }
    }

    let out = VecBuf<LoadsOfFile>{};
    for (file of asked) {
        const f_i = @as(usize, file);
        const imp_b = imported_behind.at(f_i);
        const nam_b = named_behind.at(f_i);
        const req_b = required_behind.at(f_i);
        const runs_inside_require = imp_b.lowest != NOT_LOADED && !order.isLoadedWith(file, imp_b);
        const is_named_first = nam_b.lowest != NOT_LOADED && !order.isLoadedWith(file, nam_b);
        const req_first = req_b.lowest != NOT_LOADED && !order.isLoadedWith(file, req_b);
        let above_req = order.listFilesAbove(req_b);
        const first_load_decides = !runs_inside_require && req_first
            && !order.isImportedByStatements(file, &above_req)
            && imported_flags.slice()[f_i] && !order.may_be_mocked.slice()[f_i];
        const is_only_resolved = resolved_flags.slice()[f_i] && !imported_flags.slice()[f_i];
        let req_unknown: u32? = null;
        for (p of req_by_unknown.slice()) { if (p.first == file) { req_unknown = p.second; break; } }
        out.push(LoadsOfFile{
            may_be_required: is_named_first || runs_inside_require || is_only_resolved,
            runs_inside_require: runs_inside_require,
            first_load_decides: first_load_decides,
            requirer_by_unknown_name: req_unknown,
        });
    }
    return move out;
}

// ============================================================================
// Program Reachability, Guesses, & Dual-Form Modules
// ============================================================================

fn mayHaveBothForms(context: *const CodeLoadContext, file: *const WalkedFile): bool {
    const key = file.target.key;
    const is_started_by_host = context.isEntryPoint(key) && context.loadsThatAloneName(key) == null;
    const parsed = file.parsed ?? return false;
    return !is_started_by_host && key.loader == .Default
        && parsed.code.analyzed.module_formats.imported_format == .Esm
        && context.has_module_form_loader;
}

fn isAnotherFormatWhereImported(context: *const CodeLoadContext, file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    const analysis = &parsed.code.analyzed;
    return !analysis.module_formats.decided_by_text && file.target.host_module == null
        && !context.plugin_source && analysis.module_formats.imported_format != analysis.module_format;
}

fn isOfKindThatLoaderDecides(context: *const CodeLoadContext, file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    const formats = &parsed.code.analyzed.module_formats;
    return !formats.decided_by_text && file.target.host_module == null
        && !context.plugin_source && formats.imported_format != formats.declared_format;
}

pub fn findFilesOfProgram(context: *const CodeLoadContext, state: *const WalkState): VecBuf<bool> {
    return findFilesReached(context, state, false);
}

fn findFilesReached(context: *const CodeLoadContext, state: *const WalkState, only_sure: bool): VecBuf<bool> {
    let written = VecBuf<u32>{};
    let named_pairs = VecBuf<U32Pair>{};
    for (ep of context.entries) {
        if (loads := ep.loads_that_alone_name) {
            for (load of loads) {
                if (only_sure && load.mayBeLeftOut()) continue;
                if (@as(usize, load.written_in) < state.files.len) named_pairs.push(U32Pair{ first: load.written_in, second: ep.file_index });
            }
        } else {
            written.push(ep.file_index);
        }
    }
    let named_from = FileLists.build(state.files.len, named_pairs.slice());
    let is_reached = VecBuf<bool>{}; is_reached.fill(state.files.len, false);
    reach(state.files, &named_from, move written, is_reached.sliceMut());
    return move is_reached;
}

pub fn programRulesOutGuesses(context: *const CodeLoadContext, state: *const WalkState): bool {
    let is_of_program = findFilesOfProgram(context, state);
    let is_sure = findFilesReached(context, state, true);
    let i: usize = 0;
    while (i < state.files.len) : (i += 1) {
        if (!is_of_program.slice()[i]) continue;
        const file = &state.files[i];
        if (is_sure.slice()[i]) { if (namesUnknownFileWhereNothingIsWritten(file)) return true; }
        else { if (namesUnknownAny(file) || isTypescriptFileName(file.target.key.path)) return true; }
    }
    return false;
}

fn namesUnknownFileWhereNothingIsWritten(file: *const WalkedFile): bool {
    const parsed = file.parsed ?? return false;
    let guessed = U32Set{};
    for (g of parsed.code.analyzed.names_from_data_files) { if (g.is_guessed) * = guessed.insert(g.expr); }
    const sites = parsed.code.analyzed.import_sites;
    const res = parsed.code.resolutions;
    let i: usize = 0;
    while (i < sites.len && i < res.len) : (i += 1) {
        if (res[i].kind == .ComputedAll && !guessed.contains(sites[i].specifier_node)) return true;
    }
    return false;
}

fn reach(files: []const WalkedFile, named_from: *const FileLists, move to_visit_in: VecBuf<u32>, is_reached: []bool) {
    let to_visit = move to_visit_in;
    while (file := to_visit.pop()) {
        const idx = @as(usize, file);
        if (idx >= is_reached.len || is_reached[idx]) continue;
        is_reached[idx] = true;
        for (tgt of files[idx].targets) { if (tgt != NOT_LOADED) to_visit.push(tgt); }
        for (n of named_from.of(file)) to_visit.push(n);
    }
}

pub fn findFileOfKindThatLoaderDecides(context: *const CodeLoadContext, state: *const WalkState): ([]const u8)? {
    let is_of_program = findFilesOfProgram(context, state);
    let guesses = VecBuf<u32>{};
    for (ep of context.entries) { if (ep.is_mere_guess) guesses.push(ep.file_index); }
    let is_reached_by_guess = VecBuf<bool>{}; is_reached_by_guess.fill(state.files.len, false);
    let empty_pairs: [0]U32Pair = undefined;
    let named_by_nobody = FileLists.build(state.files.len, empty_pairs[0..0]);
    reach(state.files, &named_by_nobody, move guesses, is_reached_by_guess.sliceMut());

    let best: ([]const u8)? = null;
    let i: usize = 0;
    while (i < state.files.len) : (i += 1) {
        if (is_of_program.slice()[i] && is_reached_by_guess.slice()[i] && isOfKindThatLoaderDecides(context, &state.files[i])) {
            const path = state.files[i].target.key.path;
            if (cur := best) { if (compareBytes(path, cur) < 0) best = path; } else { best = path; }
        }
    }
    return best;
}

pub fn leaveOutGuessesThatDecideFormats(context: *CodeLoadContext, state: *WalkState): bool {
    let has_guess = false;
    for (ep of context.entries) {
        if (loads := ep.loads_that_alone_name) {
            for (load of loads) { if (load.mayBeLeftOut()) { has_guess = true; break; } }
        }
        if (has_guess) break;
    }
    if (!has_guess) return false;
    const file = findFileOfKindThatLoaderDecides(context, state) ?? return false;
    return letAllGuessesGo(context, state, file);
}

pub fn letAllGuessesGo(context: *CodeLoadContext, state: *WalkState, file_whose_loader_decides_its_kind: ([]const u8)?): bool {
    context.letNoGuessIn(file_whose_loader_decides_its_kind);
    let is_of_program = findFilesOfProgram(context, state);
    let dead = VecBuf<LoadKey>{};
    for (ep of context.entries) {
        if (ep.loads_that_alone_name != null && !is_of_program.slice()[@as(usize, ep.file_index)]) dead.push(ep.key);
    }
    context.leaveOutFoundEntryPoints(dead.slice());
    return true;
}

fn listFilesDecidedByLoader(context: *const CodeLoadContext, state: *const WalkState): VecBuf<u32> {
    let out = VecBuf<u32>{};
    let i: usize = 0;
    while (i < state.files.len) : (i += 1) {
        const file = &state.files[i];
        const depends = switch (file.loaded_by) {
            .Require => isAnotherFormatWhereImported(context, file),
            .RequireAfterAll => isAnotherFormatWhereImported(context, file),
            .ImportAlone => true,
        };
        if (depends) out.push(@as(u32, @intCast(i)));
    }
    return move out;
}

pub fn forgetFilesThatAnotherLoaderReads(context: *const CodeLoadContext, state: *WalkState): bool {
    let candidates = listFilesDecidedByLoader(context, state);
    if (candidates.isEmpty()) return false;
    let answers = findFilesThatRequireMayLoad(context, state, candidates.slice());
    let has_changed = false;
    let i: usize = 0;
    while (i < candidates.len()) : (i += 1) {
        const index = candidates.slice()[i];
        const loads = answers.slice()[i];
        let file = &state.files[@as(usize, index)];
        if (file.parsed != null) {
            file.parsed.?.code.analyzed.runs_inside_require = loads.runs_inside_require;
        }
        if (file.loaded_by == .Require && !loads.may_be_required) {
            file.loaded_by = .ImportAlone; state.forgetParsedFile(index); has_changed = true;
        } else if (file.loaded_by == .ImportAlone && loads.may_be_required) {
            file.loaded_by = .RequireAfterAll; state.forgetParsedFile(index); has_changed = true;
        }
    }
    return has_changed;
}

pub fn addBothModuleForms(context: *CodeLoadContext, state: *WalkState): bool {
    if (context.may_load_again) return false;
    let raw_candidates = listFilesDecidedByLoader(context, state);
    let candidates = VecBuf<u32>{};
    for (idx of raw_candidates.slice()) {
        if (mayHaveBothForms(context, &state.files[@as(usize, idx)])) candidates.push(idx);
    }
    if (candidates.isEmpty()) return false;
    let answers = findFilesThatRequireMayLoad(context, state, candidates.slice());
    let given = VecBuf<u32>{};
    let asked_again = VecBuf<u32>{};
    let i: usize = 0;
    while (i < candidates.len()) : (i += 1) {
        const index = candidates.slice()[i];
        const loads = answers.slice()[i];
        const path = state.files[@as(usize, index)].target.key.path;
        if (loads.first_load_decides && context.addModuleForm(path)) {
            given.push(index);
            if (req := loads.requirer_by_unknown_name) {
                context.noteFileRequiredByUnknownName(state.files[@as(usize, req)].target.key.path, path);
                asked_again.push(req);
            }
        }
    }
    for (index of given.slice()) {
        let file = &state.files[@as(usize, index)];
        if (file.loaded_by == .ImportAlone) { file.loaded_by = .RequireAfterAll; state.forgetParsedFile(index); }
    }
    const has_forgotten = forgetImporters(state, given.slice());
    for (req of asked_again.slice()) { if (state.files[@as(usize, req)].parsed != null) state.forgetParsedFile(req); }
    return has_forgotten || !given.isEmpty();
}

fn forgetImporters(state: *WalkState, imported: []const u32): bool {
    if (imported.len == 0) return false;
    let is_imported = VecBuf<bool>{}; is_imported.fill(state.files.len, false);
    for (f of imported) unsafe { is_imported.ptr.?[@as(usize, f)] = true; }
    let named = NamedFiles.build(state.files);
    let importers = VecBuf<u32>{};
    let i: usize = 0;
    while (i < state.files.len) : (i += 1) {
        for (entry of named.of(@as(u32, @intCast(i)))) {
            if (s := entry.site) {
                if (loadingKind(s) == .Import && is_imported.slice()[@as(usize, entry.target)]) {
                    importers.push(@as(u32, @intCast(i)));
                    break;
                }
            }
        }
    }
    for (imp of importers.slice()) state.forgetParsedFile(imp);
    return !importers.isEmpty();
}

// ============================================================================
// Small Utility Helpers
// ============================================================================

fn indexOfU32(hay: []const u32, needle: u32): usize? {
    let i: usize = 0;
    while (i < hay.len) : (i += 1) { if (hay[i] == needle) return i; }
    return null;
}

fn incrementPlaceCount(counts: *VecBuf<PlaceCount>, place: u32) {
    for (*entry of counts.sliceMut()) { if (entry.place == place) { entry.count += 1; return; } }
    counts.push(PlaceCount{ place: place, count: 1 });
}

fn getPlaceCount(counts: []const PlaceCount, place: u32): u32 {
    for (entry of counts) { if (entry.place == place) return entry.count; }
    return 0;
}

fn compareBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) { if (a[i] < b[i]) return -1; if (a[i] > b[i]) return 1; }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn isTypescriptFileName(path: []const u8): bool {
    return endsWith(path, ".ts") || endsWith(path, ".tsx") || endsWith(path, ".mts") || endsWith(path, ".cts");
}

fn endsWith(hay: []const u8, suffix: []const u8): bool {
    return hay.len >= suffix.len && std.mem.eql(u8, hay[hay.len - suffix.len..], suffix);
}
