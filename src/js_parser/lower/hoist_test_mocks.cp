// Source: bun-v1.5.0 src/js_parser/lower/hoist_test_mocks.rs | Eco: decouple

/// `bun test` hoists top-level `vi.mock()`, `jest.mock()` and `vi.hoisted()` above imports,
/// which become `await import()`. A Vitest test file's imports become `await import()` even
/// without such a call, because one import may mock what the next loads.

pub enum MockApi: u8 {
    Vi,
    Jest,

    static fn fromExportName(export_name: []const u8): MockApi? {
        if (std.mem.eql(u8, export_name, "vi") || std.mem.eql(u8, export_name, "vitest")) return .Vi;
        if (std.mem.eql(u8, export_name, "jest")) return .Jest;
        return null;
    }
}

pub enum TestRunRole: u8 {
    None, EntryPoint, Preload, Helper,
    fn injectsGlobals(): bool { return _ != .None; }
}

pub enum MockHoistOrder: u8 { BeforeHoisted, Hoisted, LoweredImport, InPlace }
pub enum ExportsKind: u8 { None, Esm, Cjs, EsmWithDynamicFallback }
pub enum ImportKind: u8 { Stmt, Require, Dynamic, RequireResolve }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }
pub enum ImportRecordTag: u8 { None, Asset, Macro }
pub enum SymbolKind: u8 { Unbound, Hoisted, Constant, Other }
pub enum UnaryOp: u8 { UnNeg, UnPos, UnNot, Other }
pub enum ExprKind: u8 { Empty, EAwait, ECall, EDot, EIdentifier, EImportIdentifier, EImport, EString, ENumber, EBigInt, EBoolean, ENull, EUnary, Other }
pub enum StmtKind: u8 { SImport, SExpr, SLocal, SExportClause, Other }

pub enum LocalKind: u8 {
    KVar, KLet, KConst, KUsing, KAwaitUsing,
    fn isUsing(): bool { return _ == .KUsing || _ == .KAwaitUsing; }
}

pub fn isTestModule(path: []const u8): bool {
    return std.mem.eql(u8, path, "bun:test")
        || std.mem.eql(u8, path, "vitest")
        || std.mem.eql(u8, path, "@jest/globals");
}

pub const JEST_GLOBALS: [11][]const u8 = [
    "jest", "expect", "describe", "it", "test",
    "beforeAll", "afterAll", "beforeEach", "afterEach", "vi", "vitest",
];

pub struct Loc { start: i32 = -1, fn isEmpty(): bool { return _.start < 0; } }
pub struct Range { loc: Loc = Loc{}, len: i32 = 0, fn isEmpty(): bool { return _.len <= 0; } }

pub struct Ref {
    source_index: u32 = 0, inner_idx: u32 = 0, is_valid: bool = false,
    static fn none(): Ref { return Ref{}; }
    fn innerIndex(): usize { return _.inner_idx as usize; }
    fn eql(other: Ref): bool {
        return _.is_valid == other.is_valid && _.source_index == other.source_index && _.inner_idx == other.inner_idx;
    }
}

pub struct NamespaceAlias { namespace_ref: Ref, alias: []const u8, import_record_index: u32, was_originally_property_access: bool = false }
pub struct Symbol { original_name: []const u8, kind: SymbolKind = .Other, use_count_estimate: u32 = 0, namespace_alias: NamespaceAlias? = null }
pub struct ImportRecord { path: []const u8, range: Range = Range{}, kind: ImportKind = .Stmt, phase: ImportPhase = .Evaluation, has_loader: bool = false, tag: ImportRecordTag = .None }
pub struct ScopeMember { name: []const u8, ref_val: Ref }
pub struct ImportItem { name_ref: Ref, alias: []const u8 }
pub struct MockApiBinding { ref_val: Ref, api: MockApi }
pub struct MockCallMatch { api: MockApi, method: []const u8 }
pub struct Part { stmts: []const Stmt = [] }
pub struct ImportStmt { import_record_index: u32, namespace_ref: Ref, default_name_ref: Ref? = null, star_name_loc: Loc = Loc{}, items: []const ImportItem = [] }
pub struct Decl { binding_is_identifier: bool = true, binding_ref: Ref = Ref.none(), value_idx: u32? = null }
pub struct LoweredDynamicImport { is_side_effect_only: bool, import_record_index: u32, namespace_ref: Ref, path: []const u8, path_loc: Loc, loc: Loc }

pub struct Expr {
    kind: ExprKind = .Empty,
    loc: Loc = Loc{},
    ref_val: Ref = Ref.none(),
    text: []const u8 = "",
    optional_chain: bool = false,
    unary_op: UnaryOp = .Other,
    import_record_index: u32 = 0,
    child_idx: u32? = null,
    secondary_idx: u32? = null,
    args_start: u32 = 0,
    args_len: u32 = 0,
}

pub struct Stmt {
    kind: StmtKind = .Other,
    loc: Loc = Loc{},
    expr_idx: u32? = null,
    import_stmt: ImportStmt? = null,
    local_kind: LocalKind = .KConst,
    decls: []const Decl = [],
    export_refs: []const Ref = [],
}

pub struct OwnedList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): OwnedList<T> { return OwnedList<T>{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub type HoistOrderList = OwnedList<MockHoistOrder>;
pub type PartList = OwnedList<Part>;

pub struct RefSet {
    items: OwnedList<Ref> = OwnedList<Ref>.init(),
    static fn init(): RefSet { return RefSet{}; }
    fn contains(target: Ref): bool {
        for (r of _.items.slice()) { if (r.eql(target)) return true; }
        return false;
    }
    fn insert(*_, item: Ref) { if (!_.contains(item)) _.items.push(item); }
}

pub struct TestMockHoister {
    test_role: TestRunRole = .None,
    vitest_globals: bool = false,
    has_hoisted_mock_stmt: bool = false,
    did_apply_test_feature: bool = false,
    is_control_flow_dead: bool = false,
    temp_ref_count: u32 = 0,
    top_level_await_keyword: Range = Range{},
    jest_refs: [11]Ref = [
        Ref.none(), Ref.none(), Ref.none(), Ref.none(), Ref.none(), Ref.none(),
        Ref.none(), Ref.none(), Ref.none(), Ref.none(), Ref.none(),
    ],
    imported_mock_apis: []const MockApiBinding = [],
    module_members: []const ScopeMember = [],

    /// Picks the transpiler cache key, so `bun test` and `bun run` compute the same answer.
    fn usesTestApi(import_records: []const ImportRecord, symbols: []const Symbol): bool {
        if (_.has_hoisted_mock_stmt) return true;
        for (rec of import_records) { if (isTestModule(rec.path)) return true; }
        for (global_name of JEST_GLOBALS) {
            for (member of _.module_members) {
                if (std.mem.eql(u8, member.name, global_name)) {
                    const idx = member.ref_val.innerIndex();
                    if (idx < symbols.len && symbols[idx].kind == .Unbound) return true;
                }
            }
        }
        return false;
    }

    fn importsVitest(import_records: []const ImportRecord): bool {
        for (rec of import_records) { if (std.mem.eql(u8, rec.path, "vitest")) return true; }
        return false;
    }

    fn hasGlobalsOfVitest(import_records: []const ImportRecord): bool {
        return _.vitest_globals || _.importsVitest(import_records);
    }

    /// Vitest finishes running each import before starting the next.
    fn runsImportsInTurn(stmts: []const Stmt, import_records: []const ImportRecord): bool {
        if (_.test_role != .EntryPoint || !_.hasGlobalsOfVitest(import_records)) return false;
        let count: usize = 0;
        for (stmt of stmts) {
            if (stmt.kind == .SImport) {
                if (imp := stmt.import_stmt) {
                    const idx = imp.import_record_index as usize;
                    if (idx < import_records.len && !isTestModule(import_records[idx].path)) {
                        count += 1;
                        if (count >= 2) return true;
                    }
                }
            }
        }
        return false;
    }

    fn globalMockApi(name: []const u8, import_records: []const ImportRecord): MockApi? {
        if (api := MockApi.fromExportName(name)) {
            if (api == .Jest && _.hasGlobalsOfVitest(import_records)) return null;
            return api;
        }
        return null;
    }

    fn mockApi(ref_val: Ref, import_records: []const ImportRecord): MockApi? {
        let idx: usize = 0;
        while (idx < _.jest_refs.len) : (idx += 1) {
            if (_.jest_refs[idx].eql(ref_val)) return _.globalMockApi(JEST_GLOBALS[idx], import_records);
        }
        for (binding of _.imported_mock_apis) {
            if (binding.ref_val.eql(ref_val)) return binding.api;
        }
        return null;
    }

    fn loadNameFromRef(symbols: []const Symbol, ref_val: Ref): []const u8 {
        const idx = ref_val.innerIndex();
        return if (idx < symbols.len) symbols[idx].original_name else "";
    }

    fn unvisitedTopLevelSymbol(symbols: []const Symbol, name: Ref): Ref? {
        const name_str = _.loadNameFromRef(symbols, name);
        for (member of _.module_members) {
            if (std.mem.eql(u8, member.name, name_str)) return member.ref_val;
        }
        return null;
    }

    /// Globals have no symbol before the visit pass, so an unbound identifier is matched by name.
    fn unvisitedTopLevelMockApi(symbols: []const Symbol, import_records: []const ImportRecord, name: Ref): MockApi? {
        if (sym := _.unvisitedTopLevelSymbol(symbols, name)) return _.mockApi(sym, import_records);
        return _.globalMockApi(_.loadNameFromRef(symbols, name), import_records);
    }

    /// Returns `(api, method)`. For a `jest.mock(...).unmock(...)` chain, returns the last method.
    fn unvisitedTopLevelMockCall(exprs: []const Expr, symbols: []const Symbol, import_records: []const ImportRecord, root_idx: u32): MockCallMatch? {
        if ((root_idx as usize) >= exprs.len) return null;
        let cur_idx = root_idx;
        if (exprs[cur_idx as usize].kind == .EAwait) {
            if (next := exprs[cur_idx as usize].child_idx) { cur_idx = next; } else return null;
        }
        let last_name: ([]const u8)? = null;
        while ((cur_idx as usize) < exprs.len) {
            const call = exprs[cur_idx as usize];
            if (call.kind != .ECall || call.optional_chain) return null;
            let target_idx: u32 = 0;
            if (ti := call.child_idx) { target_idx = ti; } else return null;
            if ((target_idx as usize) >= exprs.len) return null;
            const dot = exprs[target_idx as usize];
            if (dot.kind != .EDot || dot.optional_chain) return null;

            const is_chain = last_name != null;
            if (is_chain && !std.mem.eql(u8, dot.text, "mock") && !std.mem.eql(u8, dot.text, "unmock")) return null;
            if (last_name == null) last_name = dot.text;
            let dot_target_idx: u32 = 0;
            if (dti := dot.child_idx) { dot_target_idx = dti; } else return null;
            if ((dot_target_idx as usize) >= exprs.len) return null;
            const dot_target = exprs[dot_target_idx as usize];
            if (dot_target.kind == .EIdentifier) {
                if (api := _.unvisitedTopLevelMockApi(symbols, import_records, dot_target.ref_val)) {
                    if (is_chain && api != .Jest) return null;
                    return MockCallMatch{ api: api, method: last_name.? };
                }
                return null;
            }
            if (dot_target.kind == .ECall) { cur_idx = dot_target_idx; continue; }
            return null;
        }
        return null;
    }

    fn isHoistedMockStmt(exprs: []const Expr, symbols: []const Symbol, import_records: []const ImportRecord, stmt: Stmt): bool {
        if (stmt.kind == .SExpr) {
            if (ei := stmt.expr_idx) {
                if (m := _.unvisitedTopLevelMockCall(exprs, symbols, import_records, ei)) {
                    if (std.mem.eql(u8, m.method, "mock") || std.mem.eql(u8, m.method, "unmock")) return true;
                    if (m.api == .Vi && std.mem.eql(u8, m.method, "hoisted")) return true;
                }
            }
            return false;
        }
        if (stmt.kind == .SLocal && !stmt.local_kind.isUsing()) {
            for (decl of stmt.decls) {
                if (vi := decl.value_idx) {
                    if (m := _.unvisitedTopLevelMockCall(exprs, symbols, import_records, vi)) {
                        if (m.api == .Vi && std.mem.eql(u8, m.method, "hoisted")) return true;
                    }
                }
            }
        }
        return false;
    }

    fn isUnvisitedPrimitiveLiteral(exprs: []const Expr, symbols: []const Symbol, expr_idx: u32): bool {
        if ((expr_idx as usize) >= exprs.len) return false;
        const e = exprs[expr_idx as usize];
        switch (e.kind) {
            .EString, .ENumber, .EBigInt, .EBoolean, .ENull => return true,
            .EUnary => {
                if (e.unary_op != .UnNeg) return false;
                if (ci := e.child_idx) {
                    if ((ci as usize) < exprs.len) {
                        const k = exprs[ci as usize].kind;
                        return k == .ENumber || k == .EBigInt;
                    }
                }
                return false;
            },
            .EIdentifier => {
                return std.mem.eql(u8, _.loadNameFromRef(symbols, e.ref_val), "undefined")
                    && _.unvisitedTopLevelSymbol(symbols, e.ref_val) == null;
            },
            else => return false,
        }
    }

    /// Like babel-jest, `const a = "a"` is hoisted with the mocks so their factories can read it.
    fn isPrimitiveLiteralDeclaration(exprs: []const Expr, symbols: []const Symbol, stmt: Stmt): bool {
        if (stmt.kind != .SLocal || (stmt.local_kind != .KConst && stmt.local_kind != .KLet) || stmt.decls.len == 0) return false;
        for (decl of stmt.decls) {
            if (!decl.binding_is_identifier) return false;
            if (vi := decl.value_idx) {
                if (!_.isUnvisitedPrimitiveLiteral(exprs, symbols, vi)) return false;
            } else return false;
        }
        return true;
    }

    /// Must run before the visit pass.
    fn planMockHoisting(*_, stmts: []const Stmt, exprs: []const Expr, symbols: []Symbol, import_records: []const ImportRecord): HoistOrderList? {
        let has_mock = false;
        for (stmt of stmts) {
            if (_.isHoistedMockStmt(exprs, symbols, import_records, stmt)) { has_mock = true; break; }
        }
        _.has_hoisted_mock_stmt = has_mock;
        if (!_.test_role.injectsGlobals() || !(_.has_hoisted_mock_stmt || _.runsImportsInTurn(stmts, import_records))) {
            return null;
        }
        _.did_apply_test_feature = true;

        let exported = RefSet.init();
        for (stmt of stmts) {
            if (stmt.kind == .SExportClause) {
                for (exp_ref of stmt.export_refs) {
                    if (sym_ref := _.unvisitedTopLevelSymbol(symbols, exp_ref)) exported.insert(sym_ref);
                }
            }
        }

        let order = HoistOrderList.init();
        for (stmt of stmts) {
            if (stmt.kind == .SImport) {
                if (imp := stmt.import_stmt) {
                    order.push(_.planImport(imp, exported, symbols, import_records));
                } else order.push(.InPlace);
            } else if (_.isHoistedMockStmt(exprs, symbols, import_records, stmt) || _.isPrimitiveLiteralDeclaration(exprs, symbols, stmt)) {
                order.push(.Hoisted);
            } else {
                order.push(.InPlace);
            }
        }
        return move order;
    }

    /// Aliases a lowered import's names to its namespace, so `a` prints as `ns.a`.
    fn planImport(*_, imp: ImportStmt, exported: RefSet, symbols: []Symbol, import_records: []const ImportRecord): MockHoistOrder {
        const rec_idx = imp.import_record_index as usize;
        if (rec_idx >= import_records.len) return .InPlace;
        const rec = import_records[rec_idx];
        if (isTestModule(rec.path) || std.mem.eql(u8, rec.path, "bun")) return .BeforeHoisted;
        if (rec.phase != .Evaluation || rec.has_loader || rec.tag != .None) return .InPlace;
        if (def_ref := imp.default_name_ref) { if (exported.contains(def_ref)) return .InPlace; }
        for (item of imp.items) { if (exported.contains(item.name_ref)) return .InPlace; }

        if (imp.star_name_loc.isEmpty() && (imp.default_name_ref != null || imp.items.len > 0)) {
            _.temp_ref_count += 1;
        }
        if (def_ref := imp.default_name_ref) {
            const idx = def_ref.innerIndex();
            if (idx < symbols.len) {
                symbols[idx].namespace_alias = NamespaceAlias{
                    namespace_ref: imp.namespace_ref, alias: "default",
                    import_record_index: imp.import_record_index, was_originally_property_access: false,
                };
            }
        }
        for (item of imp.items) {
            const idx = item.name_ref.innerIndex();
            if (idx < symbols.len) {
                symbols[idx].namespace_alias = NamespaceAlias{
                    namespace_ref: imp.namespace_ref, alias: item.alias,
                    import_record_index: imp.import_record_index, was_originally_property_access: false,
                };
            }
        }
        return .LoweredImport;
    }

    /// `ImportKind.Dynamic` on an `SImport`'s record tells `ImportScanner` to lower it.
    static fn appendHoistedMocks(before: *PartList, hoisted: *PartList, imports: *PartList, import_records: []ImportRecord, exports_kind: ExportsKind) {
        if (exports_kind != .Cjs) {
            for (part of imports.slice()) {
                for (stmt of part.stmts) {
                    if (stmt.kind == .SImport) {
                        if (imp := stmt.import_stmt) {
                            const idx = imp.import_record_index as usize;
                            if (idx < import_records.len) import_records[idx].kind = .Dynamic;
                        }
                    }
                }
            }
        }
        for (p of hoisted.slice()) { before.push(p); }
        hoisted.clear();
        for (p of imports.slice()) { before.push(p); }
        imports.clear();
    }

    fn lowerImportToDynamic(*_, imp: ImportStmt, loc: Loc, import_records: []const ImportRecord): LoweredDynamicImport {
        const rec_idx = imp.import_record_index as usize;
        const path = if (rec_idx < import_records.len) import_records[rec_idx].path else "";
        const path_loc = if (rec_idx < import_records.len) import_records[rec_idx].range.loc else loc;
        if (_.top_level_await_keyword.isEmpty()) _.top_level_await_keyword = Range{ loc: loc, len: 6 };
        return LoweredDynamicImport{
            is_side_effect_only: imp.default_name_ref == null && imp.items.len == 0 && imp.star_name_loc.isEmpty(),
            import_record_index: imp.import_record_index,
            namespace_ref: imp.namespace_ref,
            path: path, path_loc: path_loc, loc: loc,
        };
    }

    /// These find the file or the position of the call in the frame of their caller, which a tail call drops.
    fn readsFrameOfCaller(exprs: []const Expr, import_records: []const ImportRecord, call: Expr): bool {
        let target_idx: u32 = 0;
        if (ti := call.child_idx) { target_idx = ti; } else return false;
        if ((target_idx as usize) >= exprs.len) return false;
        const dot = exprs[target_idx as usize];
        if (dot.kind != .EDot) return false;
        if (std.mem.eql(u8, dot.text, "toMatchInlineSnapshot") || std.mem.eql(u8, dot.text, "toThrowErrorMatchingInlineSnapshot")) return true;

        let expected: MockApi? = null;
        let is_known = false;
        if (std.mem.eql(u8, dot.text, "mock") || std.mem.eql(u8, dot.text, "doMock") || std.mem.eql(u8, dot.text, "unmock")) {
            is_known = true;
        } else if (std.mem.eql(u8, dot.text, "doUnmock") || std.mem.eql(u8, dot.text, "importActual") || std.mem.eql(u8, dot.text, "importMock")) {
            expected = .Vi; is_known = true;
        } else if (std.mem.eql(u8, dot.text, "dontMock") || std.mem.eql(u8, dot.text, "requireActual") || std.mem.eql(u8, dot.text, "requireMock") || std.mem.eql(u8, dot.text, "createMockFromModule")) {
            expected = .Jest; is_known = true;
        }
        if (!is_known) return false;

        let recv_idx: u32 = 0;
        if (ri := dot.child_idx) { recv_idx = ri; } else return false;
        if ((recv_idx as usize) >= exprs.len) return false;
        const recv = exprs[recv_idx as usize];
        if (recv.kind != .EIdentifier && recv.kind != .EImportIdentifier) return false;
        if (found := _.mockApi(recv.ref_val, import_records)) {
            if (req := expected) return found == req;
            return true;
        }
        return false;
    }

    /// Splits `return vi.importActual("./a")` into `const value = vi.importActual("./a"); return value`.
    fn keepFrameForReturnedCall(*_, exprs: []const Expr, import_records: []const ImportRecord, returned: *Expr, temp_ref: Ref): Expr? {
        if (_.is_control_flow_dead || !_.test_role.injectsGlobals()) return null;
        if (returned.kind != .ECall || !_.readsFrameOfCaller(exprs, import_records, returned.*)) return null;
        _.did_apply_test_feature = true;
        const original = returned.*;
        returned.* = Expr{ kind: .EIdentifier, loc: original.loc, ref_val: temp_ref };
        return original;
    }

    /// Rewrites `vi.mock(import("./a"))` to `vi.mock("./a")`. Returns true if rewritten.
    fn visitImportInMockPath(*_, exprs: []Expr, import_records: []const ImportRecord, call: *Expr): bool {
        if (_.is_control_flow_dead || call.kind != .ECall || call.args_len == 0) return false;
        let target_idx: u32 = 0;
        if (ti := call.child_idx) { target_idx = ti; } else return false;
        if ((target_idx as usize) >= exprs.len) return false;
        const dot = exprs[target_idx as usize];
        if (dot.kind != .EDot) return false;
        let recv_idx: u32 = 0;
        if (ri := dot.child_idx) { recv_idx = ri; } else return false;
        if ((recv_idx as usize) >= exprs.len) return false;
        const recv = exprs[recv_idx as usize];
        if (recv.kind != .EIdentifier && recv.kind != .EImportIdentifier) return false;

        if (!std.mem.eql(u8, dot.text, "mock") && !std.mem.eql(u8, dot.text, "unmock")
            && !std.mem.eql(u8, dot.text, "doMock") && !std.mem.eql(u8, dot.text, "doUnmock")) return false;
        if (_.mockApi(recv.ref_val, import_records) == null) return false;

        let path_idx = call.args_start as usize;
        if (path_idx >= exprs.len) return false;
        if (exprs[path_idx].kind == .EAwait) {
            if (inner := exprs[path_idx].child_idx) {
                if ((inner as usize) < exprs.len) path_idx = inner as usize;
            }
        }
        if (exprs[path_idx].kind != .EImport) return false;
        let imp_expr_idx: u32 = 0;
        if (ii := exprs[path_idx].child_idx) { imp_expr_idx = ii; } else return false;
        if ((imp_expr_idx as usize) >= exprs.len) return false;

        const was_dead = _.is_control_flow_dead;
        _.is_control_flow_dead = true;
        exprs[path_idx] = exprs[imp_expr_idx as usize];
        _.is_control_flow_dead = was_dead;
        _.did_apply_test_feature = true;
        return true;
    }
}
