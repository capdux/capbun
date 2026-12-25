// Source: bun-v1.5.0 src/aot/test_run_loads/factories_in_flight.rs | Eco: decouple

pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32; pub type CallId = u32; pub type FileId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const FN_FLAG_ASYNC: u16 = 1 << 0;
pub const FN_FLAG_GENERATOR: u16 = 1 << 1;

pub enum ExprKind: u8 { Other = 0, Object = 1, String = 2, Fn = 3, Call = 4, TypeAssertion = 5 }
pub enum StmtKind: u8 { Other = 0, Empty = 1, Expr = 2, Var = 3, Fn = 4, Return = 5 }
pub enum FnBodyKind: u8 { None = 0, Expr = 1, Block = 2 }
pub enum ImportSiteKind: u8 {
    JsxRuntime = 0, JsxPackage = 1, Import = 2, ExportFrom = 3, ExportStar = 4, ImportEquals = 5,
    Require = 6, ImportMetaRequire = 7, ImportCall = 8, RequireResolve = 9, ImportMetaResolve = 10,
    GetBuiltinModule = 11, MockModule = 12, ImportByTestRunner = 13, RequireByTestRunner = 14,
}
pub enum CodeAnswerTag: u8 { File = 0, ComputedModules = 1, ComputedAll = 2, HostModule = 3, External = 4, Erased = 5, NotFound = 6 }

pub struct HirExpr { kind: ExprKind = .Other, inner_id: u32 = EXPR_NONE }
pub struct HirStmt { kind: StmtKind = .Other, expr_id: ExprId = EXPR_NONE }
pub struct HirFn { flags: u16 = 0, body_kind: FnBodyKind = .None, body_expr: ExprId = EXPR_NONE, body_stmts: []const StmtId = "" }
pub struct HirCall { args: []const ExprId = "" }
pub struct ImportSite { kind: ImportSiteKind = .Import, call: ExprId = EXPR_NONE }
pub struct CodeAnswer { tag: CodeAnswerTag = .NotFound, file: FileId = 0, computed_files: []const FileId = "" }

pub struct HirFile {
    exprs: []const HirExpr = "", stmts: []const HirStmt = "", fns: []const HirFn = "", calls: []const HirCall = "",
    fn skipTypeAssertions(value: ExprId): ExprId {
        let cur = value;
        while (cur < _.exprs.len && _.exprs[cur].kind == .TypeAssertion) {
            const next = _.exprs[cur].inner_id;
            if (next == cur || next == EXPR_NONE) break;
            cur = next;
        }
        return cur;
    }
}
pub struct FileAnalysis {
    import_sites: []const ImportSite = "", dead_exprs: []const bool = "", plugin_mock_calls: []const bool = "",
    fn isDeadExpr(expr: ExprId): bool { return expr < _.dead_exprs.len && _.dead_exprs[expr]; }
    fn isPluginMockCall(call: ExprId): bool { return call < _.plugin_mock_calls.len && _.plugin_mock_calls[call]; }
}
pub struct CompiledFile { analysis: FileAnalysis = FileAnalysis{}, code_answers: []const CodeAnswer = "" }
pub struct FilesView { compiled_files: []const FileId = "", compiled: []const CompiledFile = "", module_count: usize = 0 }
pub struct FinishedFile { hir: HirFile = HirFile{}, analysis: FileAnalysis = FileAnalysis{} }
pub struct LoadsSitesCollector {
    sites_mocked_by_factories_that_may_wait: std.array_list.Managed(u32),
    static fn init(allocator: std.mem.Allocator): LoadsSitesCollector { return LoadsSitesCollector{ sites_mocked_by_factories_that_may_wait: std.array_list.Managed(u32).init(allocator) }; }
    ~init() { _.sites_mocked_by_factories_that_may_wait.deinit(); }
}
fn isObjectLiteral(hir: HirFile, value: ExprId): bool {
    const resolved = hir.skipTypeAssertions(value);
    return resolved < hir.exprs.len && hir.exprs[resolved].kind == .Object;
}
fn runsStraightOn(hir: HirFile, stmt: StmtId): bool {
    return stmt < hir.stmts.len && switch (hir.stmts[stmt].kind) { .Empty, .Expr, .Var, .Fn => true, else => false };
}

fn settlesAtOnce(hir: HirFile, factory: ExprId): bool {
    const resolved = hir.skipTypeAssertions(factory);
    if (resolved >= hir.exprs.len || hir.exprs[resolved].kind != .Fn) return false;
    const fn_id = hir.exprs[resolved].inner_id;
    if (fn_id >= hir.fns.len) return false;
    const func = hir.fns[fn_id];
    if ((func.flags & (FN_FLAG_ASYNC | FN_FLAG_GENERATOR)) != 0) return false;
    if (func.body_kind == .None) return false;
    if (func.body_kind == .Expr) return isObjectLiteral(hir, func.body_expr);
    if (func.body_stmts.len == 0) return false;
    const last = func.body_stmts[func.body_stmts.len - 1];
    if (last >= hir.stmts.len || hir.stmts[last].kind != .Return) return false;
    const ret_val = hir.stmts[last].expr_id;
    if (ret_val == EXPR_NONE || !isObjectLiteral(hir, ret_val)) return false;
    let i: usize = 0;
    while (i + 1 < func.body_stmts.len) : (i += 1) {
        if (!runsStraightOn(hir, func.body_stmts[i])) return false;
    }
    return true;
}

fn hasFactoryThatMayWait(hir: HirFile, call_expr: ExprId): bool {
    if (call_expr >= hir.exprs.len || hir.exprs[call_expr].kind != .Call) return true;
    const call_id = hir.exprs[call_expr].inner_id;
    if (call_id >= hir.calls.len) return true;
    const args = hir.calls[call_id].args;
    if (args.len < 2) return false;
    const factory = hir.skipTypeAssertions(args[1]);
    if (factory < hir.exprs.len && (hir.exprs[factory].kind == .Object || hir.exprs[factory].kind == .String)) return false;
    return !settlesAtOnce(hir, args[1]);
}

pub fn lookAtFactoriesThatMayWait(request: FinishedFile, found: *LoadsSitesCollector)! {
    let idx: usize = 0;
    for (site of request.analysis.import_sites) {
        if (site.kind == .MockModule && !request.analysis.isDeadExpr(site.call) &&
            !request.analysis.isPluginMockCall(site.call) && hasFactoryThatMayWait(request.hir, site.call))
        {
            found.sites_mocked_by_factories_that_may_wait.append(@intCast(idx))?;
        }
        idx += 1;
    }
}

pub struct FileIdPair { target: FileId, importer: FileId }
fn pairLessThan(_: void, a: FileIdPair, b: FileIdPair): bool {
    return if (a.target != b.target) a.target < b.target else a.importer < b.importer;
}
fn fileIdLessThan(_: void, a: FileId, b: FileId): bool { return a < b; }

pub struct LoadsByCalls {
    importers_by_statements: std.array_list.Managed(FileIdPair),
    required: std.array_list.Managed(FileId),
    imported: std.array_list.Managed(FileId),
    requires_what_build_cannot_tell: bool = false,
    static fn init(allocator: std.mem.Allocator): LoadsByCalls {
        return LoadsByCalls{
            importers_by_statements: std.array_list.Managed(FileIdPair).init(allocator),
            required: std.array_list.Managed(FileId).init(allocator),
            imported: std.array_list.Managed(FileId).init(allocator),
        };
    }
    ~init() { _.importers_by_statements.deinit(); _.required.deinit(); _.imported.deinit(); }
}

fn addFilesNamed(answer: CodeAnswer, found: *std.array_list.Managed(FileId)): bool! {
    switch (answer.tag) {
        .File => found.append(answer.file)?,
        .ComputedModules => found.appendSlice(answer.computed_files)?,
        .ComputedAll => return false,
        .HostModule, .External, .Erased, .NotFound => {},
    }
    return true;
}

fn dedupPairs(list: *std.array_list.Managed(FileIdPair)) {
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r].target != list.items[w - 1].target || list.items[r].importer != list.items[w - 1].importer) {
            list.items[w] = list.items[r]; w += 1;
        }
    }
    list.items.len = w;
}

fn dedupFileIds(list: *std.array_list.Managed(FileId)) {
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.items.len = w;
}

fn findLoadsByCalls(allocator: std.mem.Allocator, files: FilesView): LoadsByCalls! {
    let loads = LoadsByCalls.init(allocator);
    for (file of files.compiled_files) {
        if (file >= files.compiled.len) continue;
        const comp = files.compiled[file];
        const n = @min(comp.analysis.import_sites.len, comp.code_answers.len);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const site = comp.analysis.import_sites[i]; const answer = comp.code_answers[i];
            switch (site.kind) {
                .JsxRuntime, .JsxPackage, .Import, .ExportFrom, .ExportStar, .ImportEquals => {
                    if (answer.tag == .File) loads.importers_by_statements.append(FileIdPair{ target: answer.file, importer: file })?;
                },
                .Require, .ImportMetaRequire => {
                    if (!comp.analysis.isDeadExpr(site.call) && !(addFilesNamed(answer, *loads.required)?)) loads.requires_what_build_cannot_tell = true;
                },
                .ImportCall => { if (!comp.analysis.isDeadExpr(site.call)) * = addFilesNamed(answer, *loads.imported)?; },
                else => {},
            }
        }
    }
    std.mem.sort(FileIdPair, loads.importers_by_statements.items, {}, pairLessThan);
    dedupPairs(*loads.importers_by_statements);
    return move loads;
}

fn partitionPointPairs(importers: []const FileIdPair, target: FileId): usize {
    let lo: usize = 0; let hi: usize = importers.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (importers[mid].target < target) lo = mid + 1 else hi = mid;
    }
    return lo;
}

pub fn findFilesTakenOutBehindFactories(allocator: std.mem.Allocator, files: FilesView, mocked: []const FileId): std.array_list.Managed(FileId)! {
    if (mocked.len == 0) return std.array_list.Managed(FileId).init(allocator);
    let loads = findLoadsByCalls(allocator, files)?;
    if (loads.required.items.len == 0 && !loads.requires_what_build_cannot_tell) return std.array_list.Managed(FileId).init(allocator);
    let taken_out = std.array_list.Managed(FileId).init(allocator);
    const importers = loads.importers_by_statements.items;
    let comes_to_mock = std.array_list.Managed(bool).init(allocator);
    defer comes_to_mock.deinit();
    comes_to_mock.appendNTimes(false, files.module_count)?;
    let to_follow = std.array_list.Managed(FileId).init(allocator);
    defer to_follow.deinit();
    for (m of mocked) {
        @memset(comes_to_mock.items, false);
        to_follow.clearRetainingCapacity();
        to_follow.append(m)?;
        while (file := to_follow.pop()) {
            if (file >= comes_to_mock.items.len || comes_to_mock.items[file]) continue;
            comes_to_mock.items[file] = true;
            let idx = partitionPointPairs(importers, file);
            while (idx < importers.len && importers[idx].target == file) : (idx += 1) to_follow.append(importers[idx].importer)?;
        }
        if (m < comes_to_mock.items.len) comes_to_mock.items[m] = false;
        let has_req = loads.requires_what_build_cannot_tell;
        if (!has_req) {
            for (req of loads.required.items) { if (req < comes_to_mock.items.len && comes_to_mock.items[req]) { has_req = true; break; } }
        }
        if (has_req) {
            for (req of loads.required.items) { if (req < comes_to_mock.items.len && comes_to_mock.items[req]) taken_out.append(req)?; }
            for (imp of loads.imported.items) { if (imp < comes_to_mock.items.len && comes_to_mock.items[imp]) taken_out.append(imp)?; }
        }
    }
    std.mem.sort(FileId, taken_out.items, {}, fileIdLessThan);
    dedupFileIds(*taken_out);
    return move taken_out;
}
