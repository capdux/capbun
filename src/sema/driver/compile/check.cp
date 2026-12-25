// Source: bun-v1.5.0 src/sema/driver/compile/check.rs | Eco: standalone
//! Multi-pass type checking and lowering orchestration for AOT compilation.

pub type FileId = u32;

pub const ROLE_ROUNDS: u32 = 1;
pub const LOWERING_ROUNDS: u32 = 2;
pub const MIN_TASKS: usize = 16;
pub const THREADS_OF_A_PASS: usize = 16;
pub const SLOT_NONE: u32 = 0xFFFF_FFFF;

pub enum FileKind: u8 { Json, Declaration, Code }
pub enum FileRole: u8 { Normal, TypesOnly }
pub enum FileOrigin: u8 { User, DependencySource, Library }
pub enum Requested: u8 { None, Types, All }
pub enum TreeReaders: u8 { SingleTask, EveryTask }

pub union(enum) PassCount {
    Exactly: usize,
    TwoAboveBytesOfText: u64,
}

pub struct Passes {
    count: PassCount = .Exactly(1),
    before_next_ctx: *!? = null,
    before_next_fn: (*const fn (*!?))? = null,
    fn invokeBeforeNext() { if (f := _.before_next_fn) f(_.before_next_ctx); }
}

pub struct Diagnostic {
    file: FileId? = null,
    code: u32 = 0,
    start: u32 = 0,
    length: u32 = 0,
}

pub fn equalDiagnostics(a: Diagnostic, b: Diagnostic): bool {
    let same_file = b.file == null;
    if (af := a.file) {
        if (bf := b.file) same_file = af == bf else same_file = false;
    }
    return same_file && a.code == b.code && a.start == b.start && a.length == b.length;
}

pub struct FileIdList {
    ptr: ([*]FileId!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const FileId { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]FileId = undefined; return e[0..0]; }
    fn mutSlice(*_): []FileId { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]FileId = undefined; return e[0..0]; }
    fn push(*_, id: FileId) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(FileId, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = id; } }
        _.len_val += 1;
    }
    fn extendSlice(*_, items: []const FileId) { for (it of items) _.push(it); }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct DiagList {
    ptr: ([*]Diagnostic!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const Diagnostic { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Diagnostic = undefined; return e[0..0]; }
    fn push(*_, d: Diagnostic) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(Diagnostic, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = d; } }
        _.len_val += 1;
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct LoweredEntry { file: FileId = 0, product: *!? = null }
pub struct LoweredList {
    ptr: ([*]LoweredEntry!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn push(*_, entry: LoweredEntry) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(LoweredEntry, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = entry; } }
        _.len_val += 1;
    }
    fn sortByFile(*_) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 1;
            while (i < _.len_val) : (i += 1) {
                const key = unsafe { p[i] };
                let j = i;
                while (j > 0 && unsafe { p[j - 1].file > key.file }) { unsafe { p[j] = p[j - 1]; } j -= 1; }
                unsafe { p[j] = key; }
            }
        }
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct Report {
    diagnostics: DiagList = DiagList{},
    incomplete: FileIdList = FileIdList{},
    ~init() { _.diagnostics.~init(); _.incomplete.~init(); }
}

pub struct CheckedProgram {
    lowered: LoweredList = LoweredList{},
    diagnostics: DiagList = DiagList{},
    incomplete: FileIdList = FileIdList{},
    ~init() { _.lowered.~init(); _.diagnostics.~init(); _.incomplete.~init(); }
}

pub struct RoleDecision {
    ctx: *!? = null,
    is_checked_fn: (*const fn (*!?, FileId) bool)? = null,
    diagnostics: []const Diagnostic = [],
    incomplete: []const FileId = [],

    fn isChecked(file: FileId): bool { if (f := _.is_checked_fn) return f(_.ctx, file); return false; }
    fn hasIncomplete(file: FileId): bool { for (it of _.incomplete) { if (it == file) return true; } return false; }
}

pub struct LeftOutBodies {
    files: []const FileId = [],
    fn containsFile(file: FileId): bool { for (it of _.files) { if (it == file) return true; } return false; }
}

pub struct CompileRequest {
    checks_dependency_sources: bool = false,
    looks_for_type_errors: bool = false,
    left_out_bodies: LeftOutBodies? = null,
}

pub struct FilesView {
    ctx: *!? = null,
    module_count: usize = 0,
    skip_lib_check: bool = false,
    skip_default_lib_check: bool = false,
    rank_of_file_fn: (*const fn (*!?, FileId) u64)? = null,
    cost_of_file_fn: (*const fn (*!?, FileId) usize)? = null,
    text_len_fn: (*const fn (*!?, FileId) usize)? = null,
    is_js_fn: (*const fn (*!?, FileId) bool)? = null,
    is_compiled_fn: (*const fn (*!?, FileId) bool)? = null,
    is_lib_fn: (*const fn (*!?, FileId) bool)? = null,
    file_kind_fn: (*const fn (*!?, FileId) FileKind)? = null,
    has_parse_diags_fn: (*const fn (*!?, FileId) bool)? = null,
    keeps_type_errors_fn: (*const fn (*!?, FileId) bool)? = null,
    needs_another_program_fn: (*const fn (*!?, FileId) bool)? = null,
    matches_own_checks_fn: (*const fn (*!?, FileId) bool)? = null,
    has_syntax_errors_fn: (*const fn (*!?, FileId) bool)? = null,
    tree_readers_fn: (*const fn (*!?, FileId) TreeReaders)? = null,
    edges_fn: (*const fn (*!?, FileId) []const FileId)? = null,
    code_edges_fn: (*const fn (*!?, FileId) []const FileId)? = null,
    is_reached_fn: (*const fn (*!?, FileId) bool)? = null,
    let_trees_go_fn: (*const fn (*!?, []const FileId))? = null,
    watch_no_more_fn: (*const fn (*!?))? = null,
    free_tree_fn: (*const fn (*!?, FileId))? = null,

    fn rankOfFile(file: FileId): u64 { if (f := _.rank_of_file_fn) return f(_.ctx, file); return @as(u64, file); }
    fn costOfFile(file: FileId): usize { if (f := _.cost_of_file_fn) return f(_.ctx, file); return _.textLen(file); }
    fn textLen(file: FileId): usize { if (f := _.text_len_fn) return f(_.ctx, file); return 0; }
    fn isJs(file: FileId): bool { if (f := _.is_js_fn) return f(_.ctx, file); return false; }
    fn isCompiled(file: FileId): bool { if (f := _.is_compiled_fn) return f(_.ctx, file); return false; }
    fn isLib(file: FileId): bool { if (f := _.is_lib_fn) return f(_.ctx, file); return false; }
    fn fileKind(file: FileId): FileKind { if (f := _.file_kind_fn) return f(_.ctx, file); return .Code; }
    fn hasParseDiagnostics(file: FileId): bool { if (f := _.has_parse_diags_fn) return f(_.ctx, file); return false; }
    fn keepsTypeErrorsToItself(file: FileId): bool { if (f := _.keeps_type_errors_fn) return f(_.ctx, file); return false; }
    fn needsAnotherProgram(file: FileId): bool { if (f := _.needs_another_program_fn) return f(_.ctx, file); return false; }
    fn matchesOwnProjectChecks(file: FileId): bool { if (f := _.matches_own_checks_fn) return f(_.ctx, file); return false; }
    fn hasSyntaxErrors(file: FileId): bool { if (f := _.has_syntax_errors_fn) return f(_.ctx, file); return false; }
    fn treeReaders(file: FileId): TreeReaders { if (f := _.tree_readers_fn) return f(_.ctx, file); return .SingleTask; }
    fn edges(file: FileId): []const FileId { if (f := _.edges_fn) return f(_.ctx, file); let e: [0]FileId = undefined; return e[0..0]; }
    fn codeEdges(file: FileId): []const FileId { if (f := _.code_edges_fn) return f(_.ctx, file); let e: [0]FileId = undefined; return e[0..0]; }
    fn isReached(file: FileId): bool { if (f := _.is_reached_fn) return f(_.ctx, file); return true; }
    fn letTreesGoBehind(part: []const FileId) { if (f := _.let_trees_go_fn) f(_.ctx, part); }
    fn watchNoMore() { if (f := _.watch_no_more_fn) f(_.ctx); }
    fn freeTree(file: FileId) { if (f := _.free_tree_fn) f(_.ctx, file); }
}

pub struct LoadedProgramView {
    ctx: *!? = null,
    files: FilesView = FilesView{},
    is_excluded_fn: (*const fn (*!?, FileId) bool)? = null,
    origin_fn: (*const fn (*!?, FileId) FileOrigin)? = null,
    renew_checker_fn: (*const fn (*!?))? = null,
    run_queue_fn: (*const fn (*!?, []const FileId, u32) Report)? = null,

    fn isExcludedByProject(file: FileId): bool { if (f := _.is_excluded_fn) return f(_.ctx, file); return false; }
    fn origin(file: FileId): FileOrigin { if (f := _.origin_fn) return f(_.ctx, file); return .User; }
    fn renewChecker() { if (f := _.renew_checker_fn) f(_.ctx); }
    fn runQueue(part: []const FileId, round: u32): Report { if (f := _.run_queue_fn) return f(_.ctx, part, round); return Report{}; }
}

fn canLoseTrust(origin: FileOrigin): bool { return origin == .DependencySource; }
fn requestedDiagnostics(origin: FileOrigin, is_asked: bool): Requested {
    if (!is_asked || origin == .Library) return .Types;
    return .All;
}

fn sortFilesByRank(files: FilesView, list: *FileIdList) {
    let items = list.mutSlice();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        const key_rank = files.rankOfFile(key);
        let j = i;
        while (j > 0 && files.rankOfFile(items[j - 1]) > key_rank) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

pub fn checkWholeFiles(loaded: LoadedProgramView, files_to_check_in: []const FileId): Report {
    let to_check = FileIdList{};
    to_check.extendSlice(files_to_check_in);
    sortFilesByRank(loaded.files, *to_check);
    return loaded.runQueue(to_check.slice(), ROLE_ROUNDS);
}

pub fn requestedForFile(loaded: LoadedProgramView, request: CompileRequest, file: FileId): Requested {
    if (isLeftOut(request, file)) return .Types;
    const files = loaded.files;
    const is_asked = !files.keepsTypeErrorsToItself(file)
        && !loaded.isExcludedByProject(file)
        && !files.hasSyntaxErrors(file);
    const origin = loaded.origin(file);
    if (request.checks_dependency_sources && is_asked && origin == .DependencySource && files.matchesOwnProjectChecks(file)) {
        return .All;
    }
    return requestedDiagnostics(origin, is_asked && !files.needsAnotherProgram(file));
}

pub fn checkAndLowerNotingCommits(
    loaded: LoadedProgramView,
    request: CompileRequest,
    roles: RoleDecision,
    files_to_lower: []const FileId,
    lower_ctx: *!?,
    lower_fn: (*const fn (*!?, FileId) *!?)?,
    note_commit_ctx: *!?,
    note_commit_fn: (*const fn (*!?, FileId, *!?))?,
    passes: Passes,
): CheckedProgram {
    const files = loaded.files;
    let to_check = filesToCheck(loaded, request, files_to_lower);
    let read_by_every = FileIdList{};
    for (file of to_check.slice()) {
        if (files.treeReaders(file) == .EveryTask) read_by_every.push(file);
    }
    let pass_count: usize = 1;
    switch (passes.count) {
        .Exactly c => { pass_count = c; }
        .TwoAboveBytesOfText fits => {
            let total: u64 = 0;
            for (file of to_check.slice()) total += @as(u64, @intCast(files.textLen(file)));
            pass_count = if (total > fits) passesThatWaitForNoFile(files, to_check.slice(), 2) else 1;
        }
    }
    let cuts: [16]usize = undefined;
    const cut_count = computePassCuts(files, *to_check, pass_count, cuts[0..16]);
    let combined = Report{};
    let start: usize = 0;
    let part_idx: usize = 0;
    const total_parts = cut_count + 1;
    while (part_idx < total_parts) : (part_idx += 1) {
        const end = if (part_idx < cut_count) cuts[part_idx] else to_check.len_val;
        const part = to_check.slice()[start..end];
        if (part_idx + 1 == total_parts) files.letTreesGoBehind(part);
        if (part_idx > 0) { loaded.renewChecker(); passes.invokeBeforeNext(); }
        const next = loaded.runQueue(part, LOWERING_ROUNDS);
        for (diag of next.diagnostics.slice()) {
            let is_known = false;
            if (diag.file == null) {
                for (existing of combined.diagnostics.slice()) {
                    if (equalDiagnostics(existing, diag)) { is_known = true; break; }
                }
            }
            if (!is_known) combined.diagnostics.push(diag);
        }
        combined.incomplete.extendSlice(next.incomplete.slice());
        start = end;
    }
    files.watchNoMore();
    for (file of read_by_every.slice()) files.freeTree(file);

    let lowered = LoweredList{};
    for (file of files_to_lower) {
        let prod: *!? = null;
        if (f := lower_fn) prod = f(lower_ctx, file);
        if (nc := note_commit_fn) nc(note_commit_ctx, file, prod);
        lowered.push(LoweredEntry{ file: file, product: prod });
    }
    lowered.sortByFile();

    let filtered_diags = DiagList{};
    for (diag of combined.diagnostics.slice()) {
        if (isReportedWithRoles(roles, diag)) continue;
        if (f := diag.file) { if (isLeftOut(request, f)) continue; }
        filtered_diags.push(diag);
    }
    let filtered_inc = FileIdList{};
    for (file of combined.incomplete.slice()) {
        if (!roles.hasIncomplete(file)) filtered_inc.push(file);
    }
    return CheckedProgram{ lowered: move lowered, diagnostics: move filtered_diags, incomplete: move filtered_inc };
}

pub fn passesThatWaitForNoFile(files: FilesView, to_check: []const FileId, most: usize): usize {
    let largest: usize = 1;
    let total: usize = 0;
    for (file of to_check) {
        const sz = files.textLen(file);
        if (sz > largest) largest = sz;
        total += sz;
    }
    const raw = total / (largest * THREADS_OF_A_PASS);
    const upper = if (most > 1) most else 1;
    if (raw < 1) return 1;
    if (raw > upper) return upper;
    return raw;
}

fn markEdges(pos_of: []const u32, across: []i64, pos: u32, edges: []const FileId) {
    for (other of edges) {
        if (@as(usize, other) < pos_of.len) {
            const op = pos_of[@as(usize, other)];
            if (op != SLOT_NONE && op != pos) {
                const lo = if (pos < op) pos else op;
                const hi = if (pos > op) pos else op;
                across[@as(usize, lo) + 1] += 1;
                across[@as(usize, hi) + 1] -= 1;
            }
        }
    }
}

fn computePassCuts(files: FilesView, to_check: *FileIdList, count: usize, out_cuts: []usize): usize {
    if (count < 2 || to_check.len_val < 2 || out_cuts.len == 0) return 0;
    let total_cost: usize = 0;
    for (file of to_check.slice()) total_cost += files.costOfFile(file);
    const least_cost = total_cost / MIN_TASKS;
    let large_scripts = FileIdList{};
    let remaining = FileIdList{};
    for (file of to_check.slice()) {
        if (files.isJs(file) && files.costOfFile(file) >= least_cost) large_scripts.push(file) else remaining.push(file);
    }
    const n = remaining.len_val;
    if (n < 2) return 0;
    const mod_count = files.module_count;
    let pos_of = unsafe { std.heap.c_allocator.alloc(u32, mod_count) catch @panic("OOM") };
    defer unsafe { std.heap.c_allocator.free(pos_of); }
    for (*p of pos_of) p.* = SLOT_NONE;
    let idx: usize = 0;
    while (idx < n) : (idx += 1) {
        const f = remaining.slice()[idx];
        if (@as(usize, f) < mod_count) pos_of[@as(usize, f)] = @as(u32, @intCast(idx));
    }
    let across = unsafe { std.heap.c_allocator.alloc(i64, n + 1) catch @panic("OOM") };
    defer unsafe { std.heap.c_allocator.free(across); }
    for (*a of across) a.* = 0;
    let sizes_so_far = unsafe { std.heap.c_allocator.alloc(usize, n + 1) catch @panic("OOM") };
    defer unsafe { std.heap.c_allocator.free(sizes_so_far); }
    let so_far: usize = 0;
    for (file of large_scripts.slice()) so_far += files.textLen(file);
    idx = 0;
    while (idx < n) : (idx += 1) {
        const file = remaining.slice()[idx];
        sizes_so_far[idx] = so_far;
        so_far += files.textLen(file);
        const pos = @as(u32, @intCast(idx));
        markEdges(pos_of, across, pos, files.edges(file));
        markEdges(pos_of, across, pos, files.codeEdges(file));
    }
    sizes_so_far[n] = so_far;
    let at: usize = 1;
    while (at <= n) : (at += 1) across[at] += across[at - 1];
    const share = if (so_far / count > 0) so_far / count else 1;
    let cut_count: usize = 0;
    let cut: usize = 1;
    while (cut < count && cut_count < out_cuts.len) : (cut += 1) {
        const least = share * cut - share / 6;
        const most = share * cut + share / 10;
        let first: usize = 0;
        while (first <= n && sizes_so_far[first] < least) first += 1;
        let last: usize = 0;
        while (last <= n && sizes_so_far[last] <= most) last += 1;
        const min_first = if (cut_count > 0) out_cuts[cut_count - 1] + 1 else 1;
        if (first < min_first) first = min_first;
        const limit = if (last < n) last else n;
        if (first < limit) {
            let best = first;
            let k = first + 1;
            while (k < limit) : (k += 1) { if (across[k] < across[best]) best = k; }
            out_cuts[cut_count] = best;
            cut_count += 1;
        }
    }
    return cut_count;
}

pub fn isLeftOut(request: CompileRequest, file: FileId): bool {
    if (left_out := bodiesLeftOutOfCheck(request)) return left_out.containsFile(file);
    return false;
}

pub fn bodiesLeftOutOfCheck(request: CompileRequest): LeftOutBodies? {
    if (request.looks_for_type_errors) return null;
    return request.left_out_bodies;
}

pub fn isReportedWithRoles(roles: RoleDecision, diag: Diagnostic): bool {
    if (file := diag.file) return roles.isChecked(file);
    for (known of roles.diagnostics) { if (equalDiagnostics(known, diag)) return true; }
    return false;
}

fn filesToCheck(loaded: LoadedProgramView, request: CompileRequest, files_to_lower: []const FileId): FileIdList {
    const files = loaded.files;
    let to_check = FileIdList{};
    let idx: usize = 0;
    while (idx < files.module_count) : (idx += 1) {
        const file = @as(FileId, @intCast(idx));
        let in_lower = false;
        for (lf of files_to_lower) { if (lf == file) { in_lower = true; break; } }
        const reports = files.isReached(file)
            && !canLoseTrust(loaded.origin(file))
            && requestedForFile(loaded, request, file) != .Types
            && isCheckedByKind(files, file)
            && !isLeftOut(request, file);
        if (in_lower || reports) to_check.push(file);
    }
    sortFilesByRank(files, *to_check);
    return to_check;
}

pub fn isCheckedByKind(files: FilesView, file: FileId): bool {
    switch (files.fileKind(file)) {
        .Json => return files.hasParseDiagnostics(file),
        .Declaration => return !files.skip_lib_check && !(files.skip_default_lib_check && files.isLib(file)),
        .Code => return files.isCompiled(file),
    }
}
