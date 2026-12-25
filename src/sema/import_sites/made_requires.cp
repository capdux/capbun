// Source: bun-v1.5.0 src/sema/import_sites/made_requires.rs | Eco: standalone
//! Analysis of `createRequire`, `import.meta.require`, `module.require`, and CommonJS `require`
//! bindings, parameter flows, re-exports, and escape tracking.
pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type CallId = u32; pub type PatId = u32; pub type PropId = u32; pub type DeclId = u32;
pub type ImportId = u32; pub type ImportSpecId = u32; pub type ImportEqualsId = u32; pub type ExportId = u32;
pub type ExportSpecId = u32; pub type ParamId = u32; pub type CaseId = u32; pub type BranchesId = u32;
pub type SymbolId = u32; pub type ScopeId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const LONGEST_CHAIN_OF_BINDINGS: usize = 8;
pub const LONGEST_CHAIN_OF_PARAMETERS: usize = 3;
pub const LONGEST_CHAIN_OF_REQUESTS: usize = 3;
pub const KNOWN_MODULE: Atom = 1; pub const KNOWN_NODE_MODULE: Atom = 2; pub const KNOWN_DEFAULT: Atom = 3;
pub const KNOWN_REQUIRE: Atom = 4; pub const KNOWN_CREATE_REQUIRE: Atom = 5; pub const KNOWN_MODULE_CLASS: Atom = 6;
pub const KNOWN_DEFINE_GETTER: Atom = 7; pub const KNOWN_DEFINE_SETTER: Atom = 8; pub const KNOWN_URL: Atom = 9;
pub const KNOWN_NODE_URL: Atom = 10; pub const KNOWN_META_FILENAME: Atom = 11; pub const KNOWN_PATH: Atom = 12;
pub const KNOWN_NODE_PATH: Atom = 13; pub const KNOWN_HREF: Atom = 14; pub const KNOWN_PATH_TO_FILE_URL: Atom = 15;
pub const KNOWN_FILE_URL_TO_PATH: Atom = 16; pub const KNOWN_FILE_SCHEME: Atom = 17; pub const KNOWN_FILE_SCHEME_AND_SLASHES: Atom = 18;
pub const KNOWN_URL_CTOR: Atom = 19; pub const KNOWN_META_DIRNAME: Atom = 20; pub const KNOWN_META_DIR: Atom = 21;
pub const KNOWN_JOIN: Atom = 22; pub const KNOWN_RESOLVE: Atom = 23; pub const KNOWN_CALL: Atom = 24;
pub const KNOWN_UNDEFINED: Atom = 25;
pub const URL_MODULES: [2]Atom = [ KNOWN_URL, KNOWN_NODE_URL ];
pub const PATH_MODULES: [2]Atom = [ KNOWN_PATH, KNOWN_NODE_PATH ];
pub const FLAG_TYPE_ONLY: u16 = 1 << 0;
pub const FLAG_ASYNC: u16 = 1 << 1;
pub const FLAG_GENERATOR: u16 = 1 << 2;
pub const FLAG_REST: u16 = 1 << 3;
@tls let is_asking_whole_file: bool = false;
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need)
            else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = val; } _.len_val += 1; }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn clear(*_) { _.len_val = 0; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn get(idx: usize): T? { if (idx >= _.len_val) return null; return unsafe { _.ptr.?[idx] }; }
    fn set(*_, idx: usize, val: T) { if (idx < _.len_val) unsafe { _.ptr.?[idx] = val; } }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct IdList {
    start: u32 = 0, len_val: u32 = 0,
    static fn new(start: u32, len_val: u32): IdList { return IdList{ start: start, len_val: len_val }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
}
pub enum Chain: u8 { No, Yes }
pub enum BinOp: u8 { Add, Or, Nullish, And, Comma, Other }
pub enum UnOp: u8 { Typeof, Delete, Void, Other }
pub enum FnKind: u8 { Arrow, Expr, Decl, Method, Other }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum CodeUnit: u8 { File, Function }
pub enum CommonJsVariable: u8 { Require, Module, Exports, Filename, Dirname }
pub enum BindingKind: u8 { Var, Let, Const, Param, Import, Function, Other }
pub enum BindingStability: u8 { Stable, Linked, Stored, NotInitializedOnce, Dynamic }
pub enum InitialState: u8 { Defined, Undefined, Unknown }
pub enum StoreKind: u8 { Assign, CompoundOr, CompoundNullish, Other }
pub enum RequireOrigin: u8 { Made, OfFile }
pub enum OtherValues: u8 {
    None = 0,
    Falsy = 1,
    Any = 2,
    fn rank(): u8 { return switch (_) { .None => 0, .Falsy => 1, .Any => 2, }; }
}
pub union(enum) MemberKey { Name: Atom, Index: ExprId, Private: Atom, }
pub struct MemberAccess { object: ExprId = NONE_ID, key: MemberKey = .Index, }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Other, }
pub struct PropInfo { kind: PropKind = .Init, key: PropKey = .Other, value: ExprId = NONE_ID, }
pub struct Branches { yes: ExprId = NONE_ID, no: ExprId = NONE_ID, }
pub struct Call { callee: ExprId = NONE_ID, args: IdList = IdList{}, chain: Chain = .No, }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = NONE_ID, right: ExprId = NONE_ID, }
pub struct AssignData { op: BinOp? = null, target: ExprId = NONE_ID, value: ExprId = NONE_ID, }
pub struct DotData { obj: ExprId = NONE_ID, name: Atom = 0, chain: Chain = .No, }
pub struct CondData { test_expr: ExprId = NONE_ID, branches: BranchesId = NONE_ID, }
pub union(enum) ExprKind {
    Ident: Atom, String: Atom,
    Null, ImportMeta, Await: ExprId, ImportCall: IdList, Call: CallId, New: CallId, Fn: FnId, Unary: UnOp,
    Binary: BinaryData, Assign: AssignData, Dot: DotData, Index: ExprId, Cond: CondData, Template: IdList, Spread: ExprId,
    Object: IdList, TaggedTemplate: ExprId, TypeAssertion: ExprId,
    Other,
}
pub struct ExprInfo { kind: ExprKind = .Other, }
pub union(enum) PatKind { Ident: Atom, Other, }
pub struct PatInfo { kind: PatKind = .Other, }
pub struct VarDeclInfo { pat: PatId = NONE_ID, init_expr: ExprId = NONE_ID, }
pub struct ParamInfo { pat: PatId = NONE_ID, flags: u16 = 0, default_expr: ExprId = NONE_ID, }
pub union(enum) FnBody { Expr: ExprId, Block: IdList, None, }
pub struct FnInfo {
    kind: FnKind = .Other, flags: u16 = 0,
    params: IdList = IdList{},
    body: FnBody = .None,
}
pub struct ExportStarData { spec: Atom = 0, alias: Atom? = null, type_only: bool = false, }
pub union(enum) StmtKind {
    Expr: ExprId, Return: ExprId, ForOf: StmtId, ForIn: StmtId, ExportDefault: ExprId, ExportStar: ExportStarData,
    Other,
}
pub struct StmtInfo { kind: StmtKind = .Other, }
pub struct ImportInfo { spec: Atom = 0, type_only: bool = false, }
pub struct ImportSpecInfo { import_id: ImportId = NONE_ID, imported: Atom = 0, type_only: bool = false, }
pub struct ImportEqualsInfo { spec: Atom = 0, flags: u16 = 0, }
pub struct ExportInfo { spec: Atom = 0, type_only: bool = false, has_module_specifier: bool = false, }
pub struct ExportSpecInfo { export_id: ExportId = NONE_ID, local: Atom = 0, type_only: bool = false, }
pub struct ImportedRequire {
    specifier: Atom = 0, export_name: Atom = 0, path: Atom = 0, origin: RequireOrigin = .OfFile,
    other_values: OtherValues = .Any,
    static fn findByNames(imported: []const ImportedRequire, places: []const u32, specifier: Atom, export_name: Atom,): ImportedRequire? {
        if (places.len > 0) {
            let lo: usize = 0;
            let hi: usize = places.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const item = imported[places[mid]];
                if (item.specifier < specifier || (item.specifier == specifier && item.export_name < export_name)) {
                    lo = mid + 1;
                } else { hi = mid; }
            }
            if (lo < places.len) {
                const item = imported[places[lo]];
                if (item.specifier == specifier && item.export_name == export_name) return item;
            }
            return null;
        }
        let i: usize = 0;
        while (i < imported.len) : (i += 1) {
            if (imported[i].specifier == specifier && imported[i].export_name == export_name) { return imported[i]; }
        }
        return null;
    }
}
pub union(enum) Decl {
    ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId, ImportEquals: ImportEqualsId,
    ExportSpec: ExportSpecId, ExportExpr: StmtId, Var: PatId, Param: PatId, Fn: FnId,
    Other,
}
pub union(enum) Binding {
    Symbol: SymbolId, CommonJs: CommonJsVariable, Arguments: ScopeId,
    Free,
    fn eql(other: Binding): bool {
        return switch (_) {
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
            .CommonJs a => switch (other) { .CommonJs b => a == b, else => false },
            .Arguments a => switch (other) { .Arguments b => a == b, else => false },
            .Free => switch (other) { .Free => true, else => false },
        };
    }
}
pub struct PatternPropInit { source: ExprId = NONE_ID, path: []const Atom = [], }
pub union(enum) BindingInitializer {
    Import, Expression: ExprId, PatternProperty: PatternPropInit, Function: FnId, None,
}
pub union(enum) Parent {
    Expr: ExprId, VarInit: DeclId, FnBody: FnId, Stmt: StmtId, Case: CaseId,
    None,
}
pub union(enum) PatParent { Var: DeclId, Param: ParamId, Other, }
pub union(enum) FnOwner { Stmt: StmtId, Expr: ExprId, Other, }
pub struct FnBoundInfo { owner: FnOwner = .Other, }
pub struct SymbolStore { symbol: SymbolId = NONE_ID, target: ExprId = NONE_ID, kind: StoreKind = .Other, }
pub struct RedeclaredCommonJs { symbol: SymbolId = NONE_ID, variable: CommonJsVariable = .Require, }
pub struct UnboundNameStore { target: ExprId = NONE_ID, value: ExprId = NONE_ID, }
pub struct IdentBindingEntry { expr: ExprId = NONE_ID, binding: Binding = .Free, }
pub struct ExportEntry { name: Atom = 0, symbol: SymbolId = NONE_ID, }
pub struct SymbolInfo {
    decls: []const Decl = [], exports_start: u32 = 0, exports_len: u32 = 0, stability: BindingStability = .Dynamic,
    kind: BindingKind = .Other, initial_state: InitialState = .Unknown, visible_to_eval: bool = false, appended: bool = false,
    stored_by_fn_of_block: bool = false, initializer: BindingInitializer = .None,
}
pub struct IdentByName { name: Atom = 0, expr: ExprId = NONE_ID, }
pub struct HolderRequireEntry { symbol: SymbolId = NONE_ID, is_made: bool = false, }
pub enum OtherUse: u8 {
    Escaped = 0,
    Tracked = 1,
    OfCallResult = 2,
    fn rank(): u8 { return switch (_) { .Escaped => 0, .Tracked => 1, .OfCallResult => 2, }; }
}
pub struct OtherUseEntry { symbol: SymbolId = NONE_ID, use_kind: OtherUse = .Escaped, }
pub struct LazyCache {
    has_identifiers_by_name: bool = false,
    identifiers_by_name: List<IdentByName> = List<IdentByName>{},
    has_names_that_hold_own_requires: bool = false,
    names_that_hold_own_requires: List<HolderRequireEntry> = List<HolderRequireEntry>{},
    has_names_used_otherwise: bool = false,
    names_used_otherwise: List<OtherUseEntry> = List<OtherUseEntry>{},
    has_may_require_get_members: bool = false, may_require_get_members_val: bool = false,
    has_lets_made_requires_out_of_sight: bool = false, lets_made_requires_out_of_sight_val: bool = false,
    ~init() { _.identifiers_by_name.~init(); _.names_that_hold_own_requires.~init(); _.names_used_otherwise.~init(); }
}
pub struct ParamKeyPath {
    function: FnId = NONE_ID, place: usize = 0, path: [4]Atom = [ 0, 0, 0, 0 ], path_len: usize = 0,
}
pub struct PassedValuesResult {
    values: List<ExprId> = List<ExprId>{},
    path: [4]Atom = [ 0, 0, 0, 0 ], path_len: usize = 0, valid: bool = false,
    ~init() { _.values.~init(); }
}
pub struct Hooks {
    ctx: *!? = null, find_request_of_exports_fn: (*const fn(*!?, ExprId, StepsLeft): ExprId?)? = null,
    find_module_printed_as_require_fn: (*const fn(*!?, ExprId): Atom?)? = null,
    is_free_common_js_fn: (*const fn(*!?, ExprId, CommonJsVariable): bool)? = null,
    is_free_name_fn: (*const fn(*!?, ExprId, Atom): bool)? = null, is_only_tested_fn: (*const fn(*!?, ExprId): bool)? = null,
    names_redeclared_module_fn: (*const fn(*!?, ExprId): bool)? = null,
    names_redeclared_require_fn: (*const fn(*!?, ExprId): bool)? = null, redeclares_module_fn: (*const fn(*!?): bool)? = null,
    has_mapped_arguments_fn: (*const fn(*!?, CodeUnit): bool)? = null,
    find_parameter_key_path_fn: (*const fn(*!?, ExprId): ParamKeyPath?)? = null,
    find_values_passed_for_pattern_fn: (*const fn(*!?, ParamKeyPath, *List<ExprId>): bool)? = null,
}
pub struct FileView {
    exprs: []const ExprInfo = [], calls: []const Call = [], branches_list: []const Branches = [], pats: []const PatInfo = [],
    var_decls: []const VarDeclInfo = [], params: []const ParamInfo = [], fns: []const FnInfo = [], stmts: []const StmtInfo = [],
    props: []const PropInfo = [], imports: []const ImportInfo = [], import_specs: []const ImportSpecInfo = [],
    import_equals: []const ImportEqualsInfo = [], exports: []const ExportInfo = [], export_specs: []const ExportSpecInfo = [],
    id_pool: []const u32 = [],
    body: IdList = IdList{},
    imported_requires: []const ImportedRequire = [], places_of_imported_requires: []const u32 = [],
    fn exprKind(e: ExprId): ExprKind? { if (e >= _.exprs.len) return null; return _.exprs[e].kind; }
    fn typeAssertionOperand(e: ExprId): ExprId? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) { .TypeAssertion inner => inner, else => null, };
    }
    fn skipTypeAssertions(e: ExprId): ExprId {
        let cur = e;
        let guard: usize = 0;
        while (guard < 64) : (guard += 1) {
            if (inner := _.typeAssertionOperand(cur)) { cur = inner; } else { break; } }
        return cur;
    }
    fn memberKey(e: ExprId): MemberAccess? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .Dot d => MemberAccess{ object: d.obj, key: MemberKey{ Name: d.name } },
            .Index obj => MemberAccess{ object: obj, key: MemberKey{ Index: e } },
            else => null,
        };
    }
    fn idsSlice(list: IdList): []const u32 {
        const s: usize = list.start;
        const l: usize = list.len_val;
        if (s > _.id_pool.len || s + l > _.id_pool.len) { let empty: [0]u32 = undefined; return empty[0..0]; }
        return _.id_pool[s..(s + l)];
    }
    fn idAt(list: IdList, idx: usize): u32 { const sl = _.idsSlice(list); if (idx >= sl.len) return NONE_ID; return sl[idx]; }
    fn firstId(list: IdList): u32? { const sl = _.idsSlice(list); if (sl.len == 0) return null; return sl[0]; }
    fn callAt(id: CallId): Call { if (id >= _.calls.len) return Call{}; return _.calls[id]; }
    fn branchesAt(id: BranchesId): Branches { if (id >= _.branches_list.len) return Branches{}; return _.branches_list[id]; }
    fn fnAt(id: FnId): FnInfo { if (id >= _.fns.len) return FnInfo{}; return _.fns[id]; }
    fn paramAt(id: ParamId): ParamInfo { if (id >= _.params.len) return ParamInfo{}; return _.params[id]; }
    fn patAt(id: PatId): PatInfo { if (id >= _.pats.len) return PatInfo{}; return _.pats[id]; }
    fn varDeclAt(id: DeclId): VarDeclInfo { if (id >= _.var_decls.len) return VarDeclInfo{}; return _.var_decls[id]; }
    fn stmtAt(id: StmtId): StmtInfo { if (id >= _.stmts.len) return StmtInfo{}; return _.stmts[id]; }
    fn propAt(id: PropId): PropInfo { if (id >= _.props.len) return PropInfo{}; return _.props[id]; }
    fn importAt(id: ImportId): ImportInfo { if (id >= _.imports.len) return ImportInfo{}; return _.imports[id]; }
    fn importSpecAt(id: ImportSpecId): ImportSpecInfo {
        if (id >= _.import_specs.len) return ImportSpecInfo{};
        return _.import_specs[id];
    }
    fn importEqualsAt(id: ImportEqualsId): ImportEqualsInfo {
        if (id >= _.import_equals.len) return ImportEqualsInfo{};
        return _.import_equals[id];
    }
    fn exportAt(id: ExportId): ExportInfo { if (id >= _.exports.len) return ExportInfo{}; return _.exports[id]; }
    fn exportSpecAt(id: ExportSpecId): ExportSpecInfo {
        if (id >= _.export_specs.len) return ExportSpecInfo{};
        return _.export_specs[id];
    }
}
pub struct BoundView {
    symbols: []const SymbolInfo = [], export_entries: []const ExportEntry = [], file_symbol: SymbolId = 0,
    expr_bindings: []const Binding = [], expr_evaluated_ident: []const bool = [], expr_store_target: []const bool = [],
    expr_dynamic_lookup: []const bool = [], expr_parents: []const Parent = [], stmt_parents: []const Parent = [],
    pat_parents: []const PatParent = [], var_stmts: []const StmtId = [], param_fns: []const FnId = [],
    case_stmts: []const StmtId = [], fns: []const FnBoundInfo = [], pat_declared_symbol: []const SymbolId = [],
    fn_declared_symbol: []const SymbolId = [], export_spec_binding: []const Binding = [], stores_list: []const SymbolStore = [],
    redeclared_cjs: []const RedeclaredCommonJs = [], unbound_stores: []const UnboundNameStore = [],
    ident_bindings_list: []const IdentBindingEntry = [], has_eval_scopes: bool = false, file_uses_arguments_flag: bool = false,
    import_meta_may_be_modified_flag: bool = false, may_name_own_require_flag: bool = true,
    hooks: Hooks = Hooks{},
    fn binding(e: ExprId): Binding { if (e >= _.expr_bindings.len) return .Free; return _.expr_bindings[e]; }
    fn isEvaluatedIdent(e: ExprId): bool { if (e >= _.expr_evaluated_ident.len) return false; return _.expr_evaluated_ident[e]; }
    fn isStoreTarget(e: ExprId): bool { if (e >= _.expr_store_target.len) return false; return _.expr_store_target[e]; }
    fn hasDynamicLookupScope(e: ExprId): bool { if (e >= _.expr_dynamic_lookup.len) return false; return _.expr_dynamic_lookup[e]; }
    fn symbolAt(sym: SymbolId): SymbolInfo { if (sym >= _.symbols.len) return SymbolInfo{}; return _.symbols[sym]; }
    fn bindingStability(sym: SymbolId): BindingStability { return _.symbolAt(sym).stability; }
    fn isStableBinding(sym: SymbolId): bool { return _.bindingStability(sym) == .Stable; }
    fn bindingKind(sym: SymbolId): BindingKind { return _.symbolAt(sym).kind; }
    fn initialState(sym: SymbolId): InitialState { return _.symbolAt(sym).initial_state; }
    fn bindingInitializer(sym: SymbolId): BindingInitializer { return _.symbolAt(sym).initializer; }
    fn isVisibleToEval(sym: SymbolId): bool { return _.symbolAt(sym).visible_to_eval; }
    fn isAppendedSymbol(sym: SymbolId): bool { return _.symbolAt(sym).appended; }
    fn isStoredByFnOfBlock(sym: SymbolId): bool { return _.symbolAt(sym).stored_by_fn_of_block; }
    fn parentOfExpr(e: ExprId): Parent { if (e >= _.expr_parents.len) return .None; return _.expr_parents[e]; }
    fn parentOfStmt(s: StmtId): Parent { if (s >= _.stmt_parents.len) return .None; return _.stmt_parents[s]; }
    fn patParentAt(p: PatId): PatParent { if (p >= _.pat_parents.len) return .Other; return _.pat_parents[p]; }
    fn varStmtAt(d: DeclId): StmtId { if (d >= _.var_stmts.len) return NONE_ID; return _.var_stmts[d]; }
    fn paramFnAt(p: ParamId): FnId { if (p >= _.param_fns.len) return NONE_ID; return _.param_fns[p]; }
    fn caseStmtAt(c: CaseId): StmtId { if (c >= _.case_stmts.len) return NONE_ID; return _.case_stmts[c]; }
    fn fnOwnerAt(f: FnId): FnOwner { if (f >= _.fns.len) return .Other; return _.fns[f].owner; }
    fn declaredSymbol(d: Decl): SymbolId {
        return switch (d) {
            .Var pat => if (pat < _.pat_declared_symbol.len) _.pat_declared_symbol[pat] else NONE_ID,
            .Param pat => if (pat < _.pat_declared_symbol.len) _.pat_declared_symbol[pat] else NONE_ID,
            .Fn f => if (f < _.fn_declared_symbol.len) _.fn_declared_symbol[f] else NONE_ID,
            else => NONE_ID,
        };
    }
    fn initializedBinding(pat: PatId): Binding {
        if (pat < _.pat_declared_symbol.len) {
            const sym = _.pat_declared_symbol[pat];
            if (sym != NONE_ID) return Binding{ Symbol: sym };
        }
        return .Free;
    }
    fn exportedBinding(spec: ExportSpecId): Binding {
        if (spec >= _.export_spec_binding.len) return .Free;
        return _.export_spec_binding[spec];
    }
    fn fileExports(): []const ExportEntry {
        const info = _.symbolAt(_.file_symbol);
        const s: usize = info.exports_start;
        const l: usize = info.exports_len;
        if (s > _.export_entries.len || s + l > _.export_entries.len) { let empty: [0]ExportEntry = undefined; return empty[0..0]; }
        return _.export_entries[s..(s + l)];
    }
    fn hasStoresTo(sym: SymbolId): bool {
        let i: usize = 0;
        while (i < _.stores_list.len) : (i += 1) { if (_.stores_list[i].symbol == sym) return true; }
        return false;
    }
    fn getAssignmentTarget(hir: FileView, member: ExprId): ExprId? {
        if (_.isStoreTarget(member)) return member;
        switch (_.parentOfExpr(member)) {
            .Expr above => {
                if (k := hir.exprKind(above)) { switch (k) { .Assign a => { if (a.target == member) return member; } else => {} } } }
            else => {}
        }
        return null;
    }
}
pub struct DecisionsView {
    dead_exprs: []const bool = [],
    fn isDeadExpr(e: ExprId): bool { if (e >= _.dead_exprs.len) return false; return _.dead_exprs[e]; }
}
fn isNodeModule(specifier: Atom): bool { return specifier == KNOWN_MODULE || specifier == KNOWN_NODE_MODULE; }
fn isFreeCommonJs(bound: BoundView, e: ExprId, variable: CommonJsVariable): bool {
    if (f := bound.hooks.is_free_common_js_fn) { return f(bound.hooks.ctx, e, variable); }
    return bound.binding(e).eql(Binding{ CommonJs: variable });
}
fn isFreeName(bound: BoundView, e: ExprId, name: Atom): bool {
    if (f := bound.hooks.is_free_name_fn) { return f(bound.hooks.ctx, e, name); }
    return bound.binding(e).eql(.Free);
}
fn isOnlyTested(bound: BoundView, e: ExprId): bool {
    if (f := bound.hooks.is_only_tested_fn) { return f(bound.hooks.ctx, e); }
    return false;
}
fn namesRedeclaredModule(bound: BoundView, e: ExprId): bool {
    if (f := bound.hooks.names_redeclared_module_fn) { return f(bound.hooks.ctx, e); }
    return false;
}
fn namesRedeclaredRequire(bound: BoundView, e: ExprId): bool {
    if (f := bound.hooks.names_redeclared_require_fn) { return f(bound.hooks.ctx, e); }
    return false;
}
fn redeclaresModule(bound: BoundView): bool {
    if (f := bound.hooks.redeclares_module_fn) { return f(bound.hooks.ctx); }
    return false;
}
fn hasMappedArguments(bound: BoundView, unit: CodeUnit): bool {
    if (f := bound.hooks.has_mapped_arguments_fn) { return f(bound.hooks.ctx, unit); }
    return false;
}
fn findModulePrintedAsRequire(bound: BoundView, e: ExprId): Atom? {
    if (f := bound.hooks.find_module_printed_as_require_fn) { return f(bound.hooks.ctx, e); }
    return null;
}
fn findRequestOfExports(bound: BoundView, e: ExprId, left: StepsLeft): ExprId? {
    if (f := bound.hooks.find_request_of_exports_fn) { return f(bound.hooks.ctx, e, left); }
    return null;
}
fn outermostCast(hir: FileView, bound: BoundView, e: ExprId): ExprId {
    let cur = e;
    let guard: usize = 0;
    while (guard < 64) : (guard += 1) {
        switch (bound.parentOfExpr(cur)) {
            .Expr parent => {
                if (hir.typeAssertionOperand(parent) != null) { cur = parent; } else { break; } }
            else => break,
        }
    }
    return cur;
}
pub fn settledSymbol(hir: FileView, bound: BoundView, e: ExprId): SymbolId? {
    const kind = hir.exprKind(e);
    if (kind == null) return null;
    switch (kind.?) { .Ident => {} else => return null, }
    let sym: SymbolId = NONE_ID;
    switch (bound.binding(e)) { .Symbol s => { sym = s; } else => return null, }
    if (bound.hasDynamicLookupScope(e)) return null;
    return switch (bound.bindingStability(sym)) { .Stable => sym, .Linked => sym, else => null, };
}
pub struct ImportedExport { specifier: Atom = 0, export_name: Atom? = null, }
pub fn findImportedExport(hir: FileView, bound: BoundView, symbol: SymbolId): ImportedExport? {
    const decls = bound.symbolAt(symbol).decls;
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        switch (decls[i]) {
            .ImportDefault imp => {
                const info = hir.importAt(imp);
                if (!info.type_only && info.spec != 0) { return ImportedExport{ specifier: info.spec, export_name: null }; }
            }
            .ImportNamespace imp => {
                const info = hir.importAt(imp);
                if (!info.type_only && info.spec != 0) { return ImportedExport{ specifier: info.spec, export_name: null }; }
            }
            .ImportSpec spec_id => {
                const spec = hir.importSpecAt(spec_id);
                const imp = hir.importAt(spec.import_id);
                if (!spec.type_only && !imp.type_only && imp.spec != 0) {
                    const exp: Atom? = if (spec.imported != KNOWN_DEFAULT) spec.imported else null;
                    return ImportedExport{ specifier: imp.spec, export_name: exp };
                }
            }
            .ImportEquals imp_id => {
                const imp = hir.importEqualsAt(imp_id);
                if ((imp.flags & FLAG_TYPE_ONLY) == 0 && imp.spec != 0) { return ImportedExport{ specifier: imp.spec, export_name: null }; }
            }
            else => {}
        }
    }
    return null;
}
fn isImportMetaRequire(hir: FileView, e: ExprId): bool {
    const mk = hir.memberKey(e);
    if (mk == null) return false;
    const access = mk.?;
    switch (access.key) { .Name name => { if (name != KNOWN_REQUIRE) return false; } else => return false, }
    const obj_kind = hir.exprKind(hir.skipTypeAssertions(access.object));
    if (obj_kind == null) return false;
    return switch (obj_kind.?) { .ImportMeta => true, else => false, };
}
pub struct StepsLeft {
    parameters: usize = LONGEST_CHAIN_OF_PARAMETERS, requests: usize = LONGEST_CHAIN_OF_REQUESTS,
    bindings: usize = LONGEST_CHAIN_OF_BINDINGS, passes_get_builtin_module: bool = true, passes_choices: bool = true,
    passes_and: bool = true, passes_late: bool = true,
    static fn all(): StepsLeft { return StepsLeft{}; }
    fn proofsAlone(): StepsLeft {
        let copy = _;
        copy.passes_choices = false;
        copy.passes_and = false;
        return copy;
    }
    fn isProofsAlone(): bool { return !_.passes_choices && !_.passes_and; }
    fn mostOtherValues(): OtherValues { if (_.passes_choices) return .Any; if (_.passes_and) return .Falsy; return .None; }
    fn withoutLate(): StepsLeft { let copy = _; copy.passes_late = false; return copy; }
    fn withoutChoices(): StepsLeft { let copy = _; copy.passes_choices = false; return copy; }
    fn withBindings(b: usize): StepsLeft { let copy = _; copy.bindings = b; return copy; }
    fn withParameters(p: usize): StepsLeft { let copy = _; copy.parameters = p; return copy; }
    fn withRequests(r: usize): StepsLeft { let copy = _; copy.requests = r; return copy; }
}
pub enum ModuleFace: u8 { Namespace, Exports }
pub struct Handed {
    symbol: SymbolId = NONE_ID, key: Atom? = null,
    fn eql(other: Handed): bool {
        if (_.symbol != other.symbol) return false;
        if (a := _.key) { if (b := other.key) return a == b; return false; }
        return other.key == null;
    }
}
pub struct HandedEntry { handed: Handed = Handed{}, reaches: bool = false, }
pub struct UrlsHanded {
    known: List<HandedEntry> = List<HandedEntry>{},
    found_own_file: bool = false,
    fn getKnown(h: Handed): bool? {
        const sl = _.known.slice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].handed.eql(h)) return sl[i].reaches; }
        return null;
    }
    fn setKnown(*_, h: Handed, reaches: bool) {
        const sl = _.known.sliceMut();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].handed.eql(h)) { sl[i].reaches = reaches; return; } }
        _.known.push(HandedEntry{ handed: h, reaches: reaches });
    }
    ~init() { _.known.~init(); }
}
pub struct RequestedModule { specifier: Atom = 0, face: ModuleFace = .Exports, }
pub struct ModuleNamesResult {
    specifier: Atom = 0, face: ModuleFace = .Exports,
    names: List<Atom> = List<Atom>{},
    ~init() { _.names.~init(); }
}
pub struct Text {
    hir: FileView = FileView{},
    bound: BoundView = BoundView{},
    decisions: DecisionsView? = null, urls_handed: (*UrlsHanded!)? = null, cache: (*LazyCache!)? = null,
    static fn of(hir: FileView, bound: BoundView, decisions: DecisionsView?): Text {
        return Text{ hir: hir, bound: bound, decisions: decisions, urls_handed: null, cache: null, };
    }
    fn withUrlsHanded(urls: *UrlsHanded!): Text { let copy = _; copy.urls_handed = urls; return copy; }
    fn withCache(cache: *LazyCache!): Text { let copy = _; copy.cache = cache; return copy; }
    fn withoutDecisions(): Text { let copy = _; copy.decisions = null; return copy; }
    fn findRequestedModule(e: ExprId, left: StepsLeft): RequestedModule? {
        const kind = _.hir.exprKind(e);
        if (kind == null) return null;
        let argument: ExprId? = null;
        let face: ModuleFace = .Exports;
        switch (kind.?) {
            .Await promise => {
                const pk = _.hir.exprKind(_.hir.skipTypeAssertions(promise));
                if (pk == null) return null;
                switch (pk.?) { .ImportCall args => { argument = _.hir.firstId(args); face = .Namespace; } else => return null, }
            }
            .Call => {
                if (left.requests == 0) return null;
                const next_left = left.withRequests(left.requests - 1);
                argument = findRequestOfExports(_.bound, e, next_left);
                face = .Exports;
            }
            else => return null,
        }
        if (argument == null) return null;
        const ak = _.hir.exprKind(argument.?);
        if (ak == null) return null;
        return switch (ak.?) { .String spec => RequestedModule{ specifier: spec, face: face }, else => null, };
    }
    fn findNamesReadOffModule(e: ExprId, left: StepsLeft): ModuleNamesResult? {
        let names = List<Atom>{};
        let cur = e;
        let found = false;
        let out_spec: Atom = 0;
        let out_face: ModuleFace = .Exports;
        let step: usize = 0;
        while (step <= LONGEST_CHAIN_OF_BINDINGS) : (step += 1) {
            cur = _.hir.skipTypeAssertions(cur);
            while (true) {
                const mk = _.hir.memberKey(cur);
                if (mk == null) break;
                const access = mk.?;
                switch (access.key) {
                    .Name name => { names.push(name); cur = _.hir.skipTypeAssertions(access.object); }
                    else => return null,
                }
            }
            if (returned := iifeReturnValue(_.hir, cur)) { cur = returned; continue; }
            const sym = settledSymbol(_.hir, _.bound, cur);
            if (sym == null) {
                const req = _.findRequestedModule(cur, left);
                if (req == null) return null;
                out_spec = req.?.specifier;
                out_face = req.?.face;
                found = true;
                break;
            }
            const symbol = sym.?;
            switch (_.bound.bindingInitializer(symbol)) {
                .Import => {
                    const imp = findImportedExport(_.hir, _.bound, symbol);
                    if (imp == null) return null;
                    const ie = imp.?;
                    if (exp := ie.export_name) { names.push(exp); }
                    let is_ns = ie.export_name != null;
                    if (!is_ns) {
                        const decls = _.bound.symbolAt(symbol).decls;
                        let di: usize = 0;
                        while (di < decls.len) : (di += 1) { switch (decls[di]) { .ImportNamespace => { is_ns = true; break; } else => {} } }
                    }
                    out_spec = ie.specifier;
                    out_face = if (is_ns) .Namespace else .Exports;
                    found = true;
                    break;
                }
                .Expression source => { cur = source; }
                .PatternProperty pp => {
                    let pi: usize = pp.path.len;
                    while (pi > 0) { pi -= 1; names.push(pp.path[pi]); }
                    cur = pp.source;
                }
                else => return null,
            }
        }
        if (found) { return ModuleNamesResult{ specifier: out_spec, face: out_face, names: move names }; }
        return null;
    }
    fn findExportReadOffModule(e: ExprId, left: StepsLeft, modules: [2]Atom): Atom? {
        const res = _.findNamesReadOffModule(e, left);
        if (res == null) return null;
        const found = res.?;
        const sl = found.names.slice();
        if (sl.len == 0) return null;
        const export_atom = sl[0];
        const before_len = sl.len - 1;
        let is_export = false;
        if (before_len == 0) {
            is_export = true;
        } else if (before_len == 1) { is_export = found.face == .Namespace && sl[1] == KNOWN_DEFAULT; }
        if (is_export && (found.specifier == modules[0] || found.specifier == modules[1])) { return export_atom; }
        return null;
    }
    fn isCreateRequire(e: ExprId, left: StepsLeft): bool {
        const callee = _.hir.skipTypeAssertions(e);
        if (mk := _.hir.memberKey(callee)) {
            switch (mk.key) { .Name name => { if (name != KNOWN_CREATE_REQUIRE) return false; } else => return false, }
        }
        const res = _.findNamesReadOffModule(e, left);
        if (res == null) return false;
        const found = res.?;
        const sl = found.names.slice();
        if (sl.len == 0) return false;
        const last = sl[0];
        let before_end = sl.len;
        if (before_end > 1 && found.face == .Namespace && sl[before_end - 1] == KNOWN_DEFAULT) { before_end -= 1; }
        if (!isNodeModule(found.specifier) || last != KNOWN_CREATE_REQUIRE) return false;
        let i: usize = 1;
        while (i < before_end) : (i += 1) { if (sl[i] != KNOWN_MODULE_CLASS) return false; }
        return true;
    }
}
pub fn mayBeModified(bound: BoundView, variable: CommonJsVariable): bool {
    return isDeclaredOrAssigned(bound, variable) || (bound.file_uses_arguments_flag && hasMappedArguments(bound, .File)) || bound.has_eval_scopes;
}
/// Leaves out what a direct eval and the `arguments` of the file may do.
pub fn isDeclaredOrAssigned(bound: BoundView, variable: CommonJsVariable): bool {
    let i: usize = 0;
    while (i < bound.redeclared_cjs.len) : (i += 1) { if (bound.redeclared_cjs[i].variable == variable) return true; }
    const target_binding = Binding{ CommonJs: variable };
    let j: usize = 0;
    while (j < bound.unbound_stores.len) : (j += 1) { if (bound.binding(bound.unbound_stores[j].target).eql(target_binding)) return true; }
    return false;
}
fn isExported(bound: BoundView, holder: SymbolId): bool {
    const exports = bound.fileExports();
    const holder_binding = Binding{ Symbol: holder };
    let i: usize = 0;
    while (i < exports.len) : (i += 1) {
        const decls = bound.symbolAt(exports[i].symbol).decls;
        let j: usize = 0;
        while (j < decls.len) : (j += 1) {
            switch (decls[j]) {
                .ExportSpec spec => { if (bound.exportedBinding(spec).eql(holder_binding)) return true; }
                .Var => { if (bound.declaredSymbol(decls[j]) == holder) return true; }
                else => {}
            }
        }
    }
    return false;
}
fn isOnlyCalledOrRead(hir: FileView, bound: BoundView, function: ExprId, bindings_left: usize): bool {
    const fn_expr = outermostCast(hir, bound, function);
    let user: ExprId = NONE_ID;
    switch (bound.parentOfExpr(fn_expr)) {
        .Expr u => { user = u; }
        .VarInit decl_id => {
            if (bindings_left == 0) return false;
            const pat = hir.varDeclAt(decl_id).pat;
            const holder = bound.declaredSymbol(Decl{ Var: pat });
            switch (hir.patAt(pat).kind) { .Ident => {} else => return false, }
            if (bound.bindingStability(holder) != .Stable || isExported(bound, holder)) return false;
            const holder_binding = Binding{ Symbol: holder };
            let idx: u32 = 0;
            while (idx < hir.exprs.len) : (idx += 1) {
                if (bound.isEvaluatedIdent(idx) && bound.binding(idx).eql(holder_binding)) {
                    if (!isOnlyCalledOrRead(hir, bound, idx, bindings_left - 1)) return false;
                }
            }
            return true;
        }
        else => return false,
    }
    const uk = hir.exprKind(user);
    if (uk == null) return false;
    switch (uk.?) {
        .Call call_id => return hir.callAt(call_id).callee == fn_expr,
        .Unary op => return op == .Typeof,
        .Dot d => { if (d.obj != fn_expr) return false; return isMemberOnlyRead(hir, bound, user); }
        .Index obj => { if (obj != fn_expr) return false; return isMemberOnlyRead(hir, bound, user); }
        else => return false,
    }
}
fn isMemberOnlyRead(hir: FileView, bound: BoundView, user: ExprId): bool {
    const member = outermostCast(hir, bound, user);
    let is_deleted = false;
    switch (bound.parentOfExpr(member)) {
        .Expr above => { if (ak := hir.exprKind(above)) { switch (ak) { .Unary op => { is_deleted = op == .Delete; } else => {} } } }
        else => {}
    }
    let may_define_accessor = false;
    if (mk := hir.memberKey(user)) {
        switch (mk.key) {
            .Name name => { may_define_accessor = name == KNOWN_DEFINE_GETTER || name == KNOWN_DEFINE_SETTER; }
            else => { may_define_accessor = isMemberCallee(hir, bound, member); }
        }
    } else { may_define_accessor = isMemberCallee(hir, bound, member); }
    return !is_deleted && !may_define_accessor && bound.getAssignmentTarget(hir, member) == null;
}
fn isMemberCallee(hir: FileView, bound: BoundView, member: ExprId): bool {
    switch (bound.parentOfExpr(member)) {
        .Expr above => {
            if (ak := hir.exprKind(above)) { switch (ak) { .Call call_id => return hir.callAt(call_id).callee == member, else => {} } }
        }
        else => {}
    }
    return false;
}
pub fn mayRequireGetMembers(hir: FileView, bound: BoundView, cache: *LazyCache): bool {
    if (cache.has_may_require_get_members) return cache.may_require_get_members_val;
    const val = computeMayRequireGetMembers(hir, bound);
    cache.has_may_require_get_members = true;
    cache.may_require_get_members_val = val;
    return val;
}
fn computeMayRequireGetMembers(hir: FileView, bound: BoundView): bool {
    if (bound.import_meta_may_be_modified_flag || bound.has_eval_scopes) return true;
    const own_require = Binding{ CommonJs: .Require };
    let i: usize = 0;
    while (i < bound.ident_bindings_list.len) : (i += 1) {
        const entry = bound.ident_bindings_list[i];
        if (entry.binding.eql(own_require) && !isOnlyCalledOrRead(hir, bound, entry.expr, LONGEST_CHAIN_OF_BINDINGS)) { return true; }
    }
    let idx: u32 = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        if (isImportMetaRequire(hir, idx) && !isOnlyCalledOrRead(hir, bound, idx, LONGEST_CHAIN_OF_BINDINGS)) { return true; }
    }
    return false;
}
pub fn namesOwnFile(hir: FileView, bound: BoundView, e: ExprId): bool {
    const text = Text.of(hir, bound, null);
    return namesOwnFileBehind(text, e, LONGEST_CHAIN_OF_BINDINGS, StepsLeft.all());
}
fn namesOwnFileBehind(text: Text, e: ExprId, conversions_left: usize, left: StepsLeft): bool {
    const chain = settledChain(text.hir, text.bound, e);
    let i: usize = 0;
    while (i < chain.len) : (i += 1) { if (isWrittenAsOwnFile(text, chain.items[i], conversions_left, left)) return true; }
    return false;
}
fn isImportMetaPath(hir: FileView, e: ExprId): bool {
    const mk = hir.memberKey(e);
    if (mk == null) return false;
    const access = mk.?;
    switch (access.key) {
        .Name name => { if (name != KNOWN_URL && name != KNOWN_META_FILENAME && name != KNOWN_PATH) return false; }
        else => return false,
    }
    const ok = hir.exprKind(hir.skipTypeAssertions(access.object));
    if (ok == null) return false;
    return switch (ok.?) { .ImportMeta => true, else => false, };
}
fn isWrittenAsOwnFile(text: Text, e: ExprId, conversions_left: usize, left: StepsLeft): bool {
    const hir = text.hir;
    const bound = text.bound;
    if (isFreeCommonJs(bound, e, .Filename)) { return !mayBeModified(bound, .Filename); }
    if (isImportMetaPath(hir, e)) { return !bound.import_meta_may_be_modified_flag; }
    if (conversions_left == 0) return false;
    const next_conv = conversions_left - 1;
    if (mk := hir.memberKey(e)) {
        switch (mk.key) {
            .Name name => {
                if (name == KNOWN_HREF) {
                    const url_chain = settledChain(hir, bound, mk.object);
                    let ui: usize = 0;
                    while (ui < url_chain.len) : (ui += 1) {
                        const u = url_chain.items[ui];
                        let makes_url = false;
                        if (uk := hir.exprKind(u)) {
                            switch (uk) {
                                .New => { makes_url = true; }
                                .Call cid => {
                                    const exp = text.findExportReadOffModule(hir.callAt(cid).callee, left, URL_MODULES);
                                    if (ex := exp) { makes_url = ex == KNOWN_PATH_TO_FILE_URL; }
                                }
                                else => {}
                            }
                        }
                        if (makes_url && isWrittenAsOwnFile(text, u, next_conv, left)) return true;
                    }
                    return false;
                }
            }
            else => {}
        }
    }
    const ek = hir.exprKind(e);
    if (ek == null) return false;
    switch (ek.?) {
        .Binary b => {
            if (b.op != .Add) return false;
            const sk = hir.exprKind(hir.skipTypeAssertions(b.left));
            if (sk == null) return false;
            switch (sk.?) {
                .String scheme => { if (scheme != KNOWN_FILE_SCHEME && scheme != KNOWN_FILE_SCHEME_AND_SLASHES) return false; }
                else => return false,
            }
            const path_chain = settledChain(hir, bound, b.right);
            let pi: usize = 0;
            while (pi < path_chain.len) : (pi += 1) { if (isPathOfOwnFile(text, path_chain.items[pi], next_conv, left)) return true; }
            return false;
        }
        .Call cid => {
            const call = hir.callAt(cid);
            const exp = text.findExportReadOffModule(call.callee, left, URL_MODULES);
            if (ex := exp) {
                if (ex == KNOWN_PATH_TO_FILE_URL) {
                    if (call.args.len() != 1) return false;
                    const p_chain = settledChain(hir, bound, hir.idAt(call.args, 0));
                    let pi: usize = 0;
                    while (pi < p_chain.len) : (pi += 1) { if (isPathOfOwnFile(text, p_chain.items[pi], next_conv, left)) return true; }
                    return false;
                }
                if (ex == KNOWN_FILE_URL_TO_PATH) {
                    return call.args.len() == 1 && namesOwnFileBehind(text, hir.idAt(call.args, 0), next_conv, left);
                }
            }
            return false;
        }
        .New cid => {
            const call = hir.callAt(cid);
            const callee = hir.skipTypeAssertions(call.callee);
            return isFreeName(bound, callee, KNOWN_URL_CTOR) && call.args.len() == 1 && namesOwnFileBehind(text, hir.idAt(call.args, 0), next_conv, left);
        }
        else => return false,
    }
}
fn isPathOfOwnFile(text: Text, e: ExprId, conversions_left: usize, left: StepsLeft): bool {
    const hir = text.hir;
    let is_url = false;
    if (mk := hir.memberKey(e)) { switch (mk.key) { .Name name => { is_url = name == KNOWN_URL || name == KNOWN_HREF; } else => {} } }
    let is_path = !is_url;
    if (ek := hir.exprKind(e)) {
        switch (ek) {
            .Call cid => {
                const exp = text.findExportReadOffModule(hir.callAt(cid).callee, left, URL_MODULES);
                if (ex := exp) { is_path = ex == KNOWN_FILE_URL_TO_PATH; } else { is_path = false; }
            }
            .New => { is_path = false; }
            .Binary => { is_path = false; }
            else => {}
        }
    }
    return is_path && isWrittenAsOwnFile(text, e, conversions_left, left);
}
fn namesOwnFolder(text: Text, e: ExprId, left: StepsLeft): bool {
    const hir = text.hir;
    const bound = text.bound;
    if (isFreeCommonJs(bound, e, .Dirname)) { return !mayBeModified(bound, .Dirname); }
    const ek = hir.exprKind(e);
    if (ek == null) return false;
    switch (ek.?) {
        .Call cid => {
            const call = hir.callAt(cid);
            const exp = text.findExportReadOffModule(call.callee, left, PATH_MODULES);
            const file = hir.firstId(call.args);
            if (call.args.len() != 1 || exp == null || file == null) return false;
            return exp.? == KNOWN_META_DIRNAME && namesOwnFileBehind(text, file.?, LONGEST_CHAIN_OF_BINDINGS, left);
        }
        .Dot d => {
            if (d.chain != .No) return false;
            if (d.name != KNOWN_META_DIR && d.name != KNOWN_META_DIRNAME) return false;
            const ok = hir.exprKind(hir.skipTypeAssertions(d.obj));
            if (ok == null) return false;
            const is_meta = switch (ok.?) { .ImportMeta => true, else => false };
            return is_meta && !bound.import_meta_may_be_modified_flag;
        }
        else => return false,
    }
}
fn startsAtOwnFolder(text: Text, e: ExprId, parts_left: usize, left: StepsLeft): bool {
    if (parts_left == 0) return false;
    const next_parts = parts_left - 1;
    const hir = text.hir;
    const bound = text.bound;
    const chain = settledChain(hir, bound, e);
    let i: usize = 0;
    while (i < chain.len) : (i += 1) {
        const cur = chain.items[i];
        let first: ExprId? = null;
        let is_url_from_own_file = false;
        if (ek := hir.exprKind(cur)) {
            switch (ek) {
                .Binary b => { if (b.op == .Add) first = b.left; }
                .Template exprs => { first = hir.firstId(exprs); }
                .Call cid => {
                    const call = hir.callAt(cid);
                    const p_exp = text.findExportReadOffModule(call.callee, left, PATH_MODULES);
                    let joins = false;
                    if (pe := p_exp) { joins = pe == KNOWN_JOIN || pe == KNOWN_RESOLVE; }
                    let is_path_of_url = false;
                    if (call.args.len() == 1) {
                        const u_exp = text.findExportReadOffModule(call.callee, left, URL_MODULES);
                        if (ue := u_exp) { is_path_of_url = ue == KNOWN_FILE_URL_TO_PATH; }
                    }
                    if (joins || is_path_of_url) { first = hir.firstId(call.args); }
                }
                .New cid => {
                    const call = hir.callAt(cid);
                    if (call.args.len() == 2 && isFreeName(bound, hir.skipTypeAssertions(call.callee), KNOWN_URL_CTOR)
                        && namesOwnFileBehind(text, hir.idAt(call.args, 1), next_parts, left))
                    { is_url_from_own_file = true; }
                }
                else => {}
            }
        }
        if (namesOwnFolder(text, cur, left) || is_url_from_own_file) return true;
        if (f := first) { if (startsAtOwnFolder(text, f, next_parts, left)) return true; }
    }
    return false;
}
fn skipDiscardedComma(hir: FileView, e: ExprId): ExprId {
    let cur = e;
    let guard: usize = 0;
    while (guard < 64) : (guard += 1) {
        const ek = hir.exprKind(hir.skipTypeAssertions(cur));
        if (ek == null) break;
        switch (ek.?) {
            .Binary b => {
                if (b.op == .Comma) { cur = b.right; } else { break; } }
            else => break,
        }
    }
    return hir.skipTypeAssertions(cur);
}
fn findArgumentsOfCreateRequire(text: Text, e: ExprId, left: StepsLeft): IdList? {
    const hir = text.hir;
    const ek = hir.exprKind(hir.skipTypeAssertions(e));
    if (ek == null) return null;
    let call_id: CallId = NONE_ID;
    switch (ek.?) { .Call cid => { call_id = cid; } else => return null, }
    const call = hir.callAt(call_id);
    const callee = skipDiscardedComma(hir, call.callee);
    if (text.isCreateRequire(callee, left)) return call.args;
    const mk = hir.memberKey(callee);
    if (mk == null) return null;
    const access = mk.?;
    switch (access.key) { .Name name => { if (name != KNOWN_CALL) return null; } else => return null, }
    const receiver = hir.firstId(call.args);
    if (receiver == null) return null;
    const rk = hir.exprKind(receiver.?);
    if (rk == null) return null;
    switch (rk.?) { .Spread => return null, else => {} }
    if (text.isCreateRequire(skipDiscardedComma(hir, access.object), left)) { return IdList.new(call.args.start + 1, call.args.len_val - 1); }
    return null;
}
fn findMadeRequire(text: Text, e: ExprId, left: StepsLeft): OwnRequire? {
    const arguments = findArgumentsOfCreateRequire(text, e, left);
    if (arguments == null) return null;
    const base_opt = text.hir.firstId(arguments.?);
    if (base_opt == null) return null;
    const base = base_opt.?;
    if (namesOwnFileBehind(text, base, LONGEST_CHAIN_OF_BINDINGS, left) || isHandedOwnFileByCallsInSight(text, base, left))
    { return .Made; }
    if (startsAtOwnFolder(text, base, LONGEST_CHAIN_OF_BINDINGS, left)) { return OwnRequire{ MadeForPath: base }; }
    return null;
}
fn sortIdentByName(items: []IdentByName) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && (items[j - 1].name > key.name || (items[j - 1].name == key.name && items[j - 1].expr > key.expr))) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}
fn ensureIdentifiersByName(hir: FileView, cache: *LazyCache) {
    if (cache.has_identifiers_by_name) return;
    cache.identifiers_by_name.clear();
    let idx: u32 = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        switch (hir.exprs[idx].kind) {
            .Ident name => { cache.identifiers_by_name.push(IdentByName{ name: name, expr: idx }); }
            else => {}
        }
    }
    sortIdentByName(cache.identifiers_by_name.sliceMut());
    cache.has_identifiers_by_name = true;
}
fn findIdentifiersWritten(hir: FileView, name: Atom, cache: (*LazyCache!)?): List<ExprId> {
    let out = List<ExprId>{};
    if (c_ptr := cache) {
        unsafe {
            ensureIdentifiersByName(hir, c_ptr);
            const all = c_ptr.identifiers_by_name.slice();
            let lo: usize = 0;
            let hi: usize = all.len;
            while (lo < hi) { const mid = lo + (hi - lo) / 2; if (all[mid].name < name) { lo = mid + 1; } else { hi = mid; } }
            let cur = lo;
            while (cur < all.len && all[cur].name == name) : (cur += 1) { out.push(all[cur].expr); }
        }
        return out;
    }
    let idx: u32 = 0;
    while (idx < hir.exprs.len) : (idx += 1) { switch (hir.exprs[idx].kind) { .Ident n => { if (n == name) out.push(idx); } else => {} } }
    return out;
}
pub struct WalkedEntry { handed: Handed = Handed{}, asker: usize = 0, reaches: bool = false, }
pub struct ToAskEntry { value: ExprId = NONE_ID, asker: usize = 0, }
fn findWalkedPlace(walked: []const WalkedEntry, h: Handed): usize? {
    let i: usize = 0;
    while (i < walked.len) : (i += 1) { if (walked[i].handed.eql(h)) return i; }
    return null;
}
fn isHandedOwnFileByCallsInSight(text: Text, base: ExprId, left: StepsLeft): bool {
    if (!left.passes_late || text.decisions == null || text.urls_handed == null) return false;
    const hir = text.hir;
    const bound = text.bound;
    const urls_ptr = text.urls_handed.?;
    const SENTINEL_ASKER: usize = 0xFFFF_FFFF;
    let is_handed = false;
    let walked = List<WalkedEntry>{};
    let to_ask = List<ToAskEntry>{};
    to_ask.push(ToAskEntry{ value: base, asker: SENTINEL_ASKER });
    let refused: usize? = null;
    while (true) {
        const next_item = to_ask.pop();
        if (next_item == null) break;
        const item = next_item.?;
        let reaches_own_file = namesOwnFileBehind(text, item.value, LONGEST_CHAIN_OF_BINDINGS, StepsLeft.all());
        if (!reaches_own_file) {
            const val = hir.skipTypeAssertions(item.value);
            let mention: ExprId = val;
            let key: Atom? = null;
            if (mk := hir.memberKey(val)) {
                switch (mk.key) {
                    .Name k => { mention = hir.skipTypeAssertions(mk.object); key = k; }
                    else => { refused = item.asker; break; }
                }
            }
            const mk_kind = hir.exprKind(mention);
            if (mk_kind == null) { refused = item.asker; break; }
            let name: Atom = 0;
            switch (mk_kind.?) { .Ident n => { name = n; } else => { refused = item.asker; break; } }
            let parameter: SymbolId = NONE_ID;
            switch (bound.binding(mention)) { .Symbol s => { parameter = s; } else => { refused = item.asker; break; } }
            const handed = Handed{ symbol: parameter, key: key };
            const known: bool? = unsafe { urls_ptr.getKnown(handed) };
            const existing = findWalkedPlace(walked.slice(), handed);
            if (place := existing) {
                reaches_own_file = walked.slice()[place].reaches;
            } else if (k_val := known) {
                if (k_val) {
                    reaches_own_file = true;
                } else { refused = item.asker; break; }
            } else {
                const place = walked.len();
                walked.push(WalkedEntry{ handed: handed, asker: item.asker, reaches: false });
                if (key != null && !isOnlyReadByMember(hir, bound, parameter, name, text.cache)) { refused = place; break; }
                const kp_fn = bound.hooks.find_parameter_key_path_fn;
                const pv_fn = bound.hooks.find_values_passed_for_pattern_fn;
                if (kp_fn == null || pv_fn == null) { refused = place; break; }
                const kp = kp_fn.?(bound.hooks.ctx, mention);
                if (kp == null) { refused = place; break; }
                let passed_vals = List<ExprId>{};
                const ok_vals = pv_fn.?(bound.hooks.ctx, kp.?, *passed_vals);
                if (!ok_vals) { refused = place; break; }
                const vals_sl = passed_vals.slice();
                const kp_val = kp.?;
                let failed_write = false;
                let vi: usize = 0;
                while (vi < vals_sl.len) : (vi += 1) {
                    let cur_obj = vals_sl[vi];
                    let ok_fold = true;
                    let ki: usize = 0;
                    while (ki < kp_val.path_len) : (ki += 1) {
                        if (next_v := findValueWrittenUnder(hir, cur_obj, kp_val.path[ki])) {
                            cur_obj = next_v;
                        } else { ok_fold = false; break; }
                    }
                    if (ok_fold) {
                        if (k_atom := key) {
                            if (next_v := findValueWrittenUnder(hir, cur_obj, k_atom)) {
                                cur_obj = next_v;
                            } else { ok_fold = false; }
                        }
                    }
                    if (ok_fold) { to_ask.push(ToAskEntry{ value: cur_obj, asker: place }); } else { failed_write = true; break; } }
                if (failed_write) { refused = place; break; }
            }
        }
        if (reaches_own_file) {
            let place = item.asker;
            const w_mut = walked.sliceMut();
            while (place < w_mut.len && !w_mut[place].reaches) { w_mut[place].reaches = true; place = w_mut[place].asker; }
            if (place == SENTINEL_ASKER) is_handed = true;
        }
    }
    if (ref_place := refused) {
        let place = ref_place;
        const w_sl = walked.slice();
        while (place < w_sl.len) { unsafe { urls_ptr.setKnown(w_sl[place].handed, false); } place = w_sl[place].asker; }
        return false;
    }
    const w_sl = walked.slice();
    let wi: usize = 0;
    while (wi < w_sl.len) : (wi += 1) { if (w_sl[wi].reaches) { unsafe { urls_ptr.setKnown(w_sl[wi].handed, true); } } }
    if (is_handed) { unsafe { urls_ptr.found_own_file = true; } }
    return is_handed;
}
pub fn isOnlyReadByMember(hir: FileView, bound: BoundView, object: SymbolId, name: Atom, cache: (*LazyCache!)?): bool {
    const written_list = findIdentifiersWritten(hir, name, cache);
    const sl = written_list.slice();
    const obj_binding = Binding{ Symbol: object };
    let i: usize = 0;
    while (i < sl.len) : (i += 1) {
        const written = sl[i];
        if (!bound.isEvaluatedIdent(written) || !bound.binding(written).eql(obj_binding)) { continue; }
        let member: ExprId = NONE_ID;
        switch (bound.parentOfExpr(written)) { .Expr m => { member = m; } else => return false, }
        const mk = hir.memberKey(member);
        if (mk == null || mk.?.object != written) return false;
        if (isMemberCalleeOrTagged(hir, bound, member)) return false;
        if (!isOnlyCalledOrRead(hir, bound, written, 0)) return false;
    }
    return true;
}
fn isMemberCalleeOrTagged(hir: FileView, bound: BoundView, member: ExprId): bool {
    switch (bound.parentOfExpr(member)) {
        .Expr user => {
            const uk = hir.exprKind(user);
            if (uk == null) return true;
            return switch (uk.?) { .Call cid => hir.callAt(cid).callee == member, .TaggedTemplate => true, else => false, };
        }
        else => return false,
    }
}
/// Returns where the file mentions `object`, whose name is `name`.
pub fn findMentionsOf(hir: FileView, bound: BoundView, object: SymbolId, name: Atom, cache: (*LazyCache!)?): List<ExprId> {
    const written_list = findIdentifiersWritten(hir, name, cache);
    let out = List<ExprId>{};
    const sl = written_list.slice();
    const obj_binding = Binding{ Symbol: object };
    let i: usize = 0;
    while (i < sl.len) : (i += 1) {
        const it = sl[i];
        if (bound.isEvaluatedIdent(it) && bound.binding(it).eql(obj_binding)) { out.push(it); }
    }
    return out;
}
fn findValueWrittenUnder(hir: FileView, object: ExprId, key: Atom): ExprId? {
    const ek = hir.exprKind(hir.skipTypeAssertions(object));
    if (ek == null) return null;
    let props: IdList = IdList{};
    switch (ek.?) { .Object p => { props = p; } else => return null, }
    const sl = hir.idsSlice(props);
    let matched: ExprId? = null;
    let i: usize = 0;
    while (i < sl.len) : (i += 1) {
        const prop = hir.propAt(sl[i]);
        if (prop.kind != .Init && prop.kind != .Shorthand) return null;
        switch (prop.key) {
            .Name k => { if (k == key) { if (matched != null) return null; matched = prop.value; } }
            else => return null,
        }
    }
    return matched;
}
fn findRequireMadeForChoice(text: Text, call: ExprId, left: StepsLeft): OwnRequire? {
    if (mayUseOwnFile(text, call, left, true)) return .MadeForChoice;
    return null;
}
/// `asks_run`: where something may modify `import.meta`, the run asks whether the base is the own file.
fn mayUseOwnFile(text: Text, call: ExprId, left: StepsLeft, asks_run: bool): bool {
    if (!left.passes_choices) return false;
    const is_held = findNameThatTakes(text.hir, text.bound, call) != null;
    if (!is_held && !asks_run) return false;
    const args = findArgumentsOfCreateRequire(text, call, left);
    if (args == null) return false;
    const base = text.hir.firstId(args.?);
    if (base == null) return false;
    return mayNameOwnFile(text, base.?, LONGEST_CHAIN_OF_BINDINGS, left, is_held, asks_run);
}
fn mayNameOwnFile(text: Text, e: ExprId, steps_left: usize, left: StepsLeft, converts: bool, asks_run: bool,): bool {
    if (steps_left == 0) return false;
    const next_steps = steps_left - 1;
    const hir = text.hir;
    const bound = text.bound;
    const chain = settledChain(hir, bound, e);
    let i: usize = 0;
    while (i < chain.len) : (i += 1) {
        const cur = chain.items[i];
        if ((asks_run && isImportMetaPath(hir, cur)) || isWrittenAsOwnFile(text, cur, LONGEST_CHAIN_OF_BINDINGS, left))
        { return true; }
        let p0: ExprId? = null;
        let p1: ExprId? = null;
        if (ek := hir.exprKind(cur)) {
            switch (ek) {
                .Cond c => { const br = hir.branchesAt(c.branches); p0 = br.yes; p1 = br.no; }
                .Binary b => {
                    if (b.op == .Or || b.op == .Nullish || b.op == .And || b.op == .Comma) {
                        p0 = b.left;
                        p1 = b.right;
                    } else if (converts && b.op == .Add) { p0 = b.left; p1 = b.right; }
                }
                .Template exprs => { if (converts) p0 = hir.firstId(exprs); }
                .Dot d => { if (converts && d.name == KNOWN_HREF) p0 = d.obj; }
                .New cid => { if (converts) { const c = hir.callAt(cid); if (c.args.len() == 1) p0 = hir.idAt(c.args, 0); } }
                .Call cid => {
                    if (converts) {
                        const c = hir.callAt(cid);
                        const callee = followSettledBindings(hir, bound, c.callee);
                        if (c.args.len() == 1) p0 = hir.idAt(c.args, 0);
                        p1 = returnValueOf(hir, c, callee);
                    }
                }
                else => {}
            }
        }
        if (part := p0) { if (mayNameOwnFile(text, part, next_steps, left, converts, asks_run)) return true; }
        if (part := p1) { if (mayNameOwnFile(text, part, next_steps, left, converts, asks_run)) return true; }
    }
    return false;
}
pub fn isCallOfCreateRequire(hir: FileView, bound: BoundView, call: ExprId): bool {
    return findArgumentsOfCreateRequire(Text.of(hir, bound, null), call, StepsLeft.all()) != null;
}
pub fn isCreateRequireCalledThroughCall(hir: FileView, bound: BoundView, call: ExprId): bool {
    const ek = hir.exprKind(hir.skipTypeAssertions(call));
    if (ek == null) return false;
    let cid: CallId = NONE_ID;
    switch (ek.?) { .Call c => { cid = c; } else => return false, }
    const given = findArgumentsOfCreateRequire(Text.of(hir, bound, null), call, StepsLeft.all());
    if (g := given) { return g.len_val != hir.callAt(cid).args.len_val; }
    return false;
}
pub fn findBaseThatACallMadeOfOwnFile(hir: FileView, bound: BoundView, call: ExprId): usize? {
    const text = Text.of(hir, bound, null);
    const ek = hir.exprKind(call);
    if (ek == null) return null;
    let cid: CallId = NONE_ID;
    switch (ek.?) { .Call c => { cid = c; } else => return null, }
    const given = findArgumentsOfCreateRequire(text, call, StepsLeft.all());
    if (given == null) return null;
    const g = given.?;
    const base = hir.firstId(g);
    if (base == null) return null;
    if (namesOwnFileBehind(text, base.?, LONGEST_CHAIN_OF_BINDINGS, StepsLeft.all()) && !namesOwnFileBehind(text, base.?, 0, StepsLeft.all()))
    { return g.start - hir.callAt(cid).args.start; }
    return null;
}
pub fn mayCallHaveMadeBaseOfRequire(hir: FileView, bound: BoundView, made: ExprId): bool {
    const chain = settledChainBounded(hir, bound, made, LONGEST_CHAIN_OF_BINDINGS);
    if (chain.len == 0) return true;
    const last_call = chain.items[chain.len - 1];
    return !isCallOfCreateRequire(hir, bound, last_call) || findBaseThatACallMadeOfOwnFile(hir, bound, last_call) != null;
}
pub fn mayCallHaveMadePath(hir: FileView, bound: BoundView, path: ExprId): bool {
    return !isWrittenOutOfTexts(Text.of(hir, bound, null), path, LONGEST_CHAIN_OF_BINDINGS);
}
fn isWrittenOutOfTexts(text: Text, e: ExprId, parts_left: usize): bool {
    if (parts_left == 0) return false;
    const next_parts = parts_left - 1;
    const hir = text.hir;
    const cur = followSettledBindings(hir, text.bound, e);
    const ek = hir.exprKind(cur);
    if (ek == null) return namesOwnFolder(text, cur, StepsLeft.all());
    switch (ek.?) {
        .String => return true,
        .Binary b => {
            if (b.op == .Add) { return isWrittenOutOfTexts(text, b.left, next_parts) && isWrittenOutOfTexts(text, b.right, next_parts); }
            return namesOwnFolder(text, cur, StepsLeft.all());
        }
        .Template exprs => {
            const sl = hir.idsSlice(exprs);
            let i: usize = 0;
            while (i < sl.len) : (i += 1) { if (!isWrittenOutOfTexts(text, sl[i], next_parts)) return false; }
            return true;
        }
        .Call => return false,
        else => return namesOwnFolder(text, cur, StepsLeft.all()),
    }
}
pub fn findChosenRequireBase(hir: FileView, bound: BoundView, call: ExprId): usize? {
    const text = Text.of(hir, bound, null);
    const given = findArgumentsOfCreateRequire(text, call, StepsLeft.all());
    if (given == null) return null;
    if (findMadeRequire(text, call, StepsLeft.all()) != null) return null;
    if (findRequireMadeForChoice(text, call, StepsLeft.all()) == null) return null;
    const ek = hir.exprKind(call);
    if (ek == null) return null;
    switch (ek.?) { .Call cid => return given.?.start - hir.callAt(cid).args.start, else => return null, }
}
pub union(enum) OwnRequire {
    OfFile, Made, MadeForPath: ExprId, MadeForChoice, OfOtherFile: Atom, MadeInOtherFile: Atom,
    fn eql(other: OwnRequire): bool {
        return switch (_) {
            .OfFile => switch (other) { .OfFile => true, else => false },
            .Made => switch (other) { .Made => true, else => false },
            .MadeForPath a => switch (other) { .MadeForPath b => a == b, else => false },
            .MadeForChoice => switch (other) { .MadeForChoice => true, else => false },
            .OfOtherFile a => switch (other) { .OfOtherFile b => a == b, else => false },
            .MadeInOtherFile a => switch (other) { .MadeInOtherFile b => a == b, else => false },
        };
    }
}
fn iifeReturnValue(hir: FileView, e: ExprId): ExprId? {
    const ek = hir.exprKind(e);
    if (ek == null) return null;
    switch (ek.?) {
        .Call cid => { const call = hir.callAt(cid); return returnValueOf(hir, call, call.callee); }
        else => return null,
    }
}
fn returnValueOf(hir: FileView, call: Call, callee: ExprId): ExprId? {
    const ck = hir.exprKind(hir.skipTypeAssertions(callee));
    if (ck == null) return null;
    switch (ck.?) { .Fn fn_id => return returnValueOfFunction(hir, call, fn_id), else => return null, }
}
fn returnValueOfSettledFunction(hir: FileView, bound: BoundView, e: ExprId): ExprId? {
    const ek = hir.exprKind(e);
    if (ek == null) return null;
    let cid: CallId = NONE_ID;
    switch (ek.?) { .Call c => { cid = c; } else => return null, }
    const call = hir.callAt(cid);
    const callee = followSettledBindings(hir, bound, call.callee);
    if (sym := settledSymbol(hir, bound, callee)) {
        switch (bound.bindingInitializer(sym)) { .Function fn_id => return returnValueOfFunction(hir, call, fn_id), else => {} }
    }
    return returnValueOf(hir, call, callee);
}
fn isAnswerOfCalleeOnlyCalled(hir: FileView, bound: BoundView, e: ExprId, cache: (*LazyCache!)?): bool {
    const ek = hir.exprKind(e);
    if (ek == null) return false;
    let cid: CallId = NONE_ID;
    switch (ek.?) { .Call c => { cid = c; } else => return false, }
    const chain = settledChain(hir, bound, hir.callAt(cid).callee);
    let i: usize = 0;
    while (i < chain.len) : (i += 1) {
        if (sym := settledSymbol(hir, bound, chain.items[i])) { if (isAnswerUsedOtherwiseThanCalled(hir, bound, sym, cache)) return false; }
    }
    return true;
}
pub fn isNothing(hir: FileView, bound: BoundView, e: ExprId): bool {
    const cur = hir.skipTypeAssertions(e);
    if (ek := hir.exprKind(cur)) { switch (ek) { .Null => return true, .Unary op => { if (op == .Void) return true; } else => {} } }
    return isFreeName(bound, cur, KNOWN_UNDEFINED);
}
fn findHolderRequireEntry(entries: []const HolderRequireEntry, holder: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].symbol < holder) {
            lo = mid + 1;
        } else if (entries[mid].symbol > holder) { hi = mid; } else { return mid; } }
    return null;
}
fn findRequireAmongAllThatIsStored(text: Text, e: ExprId, left: StepsLeft): OwnRequire? {
    if (!left.passes_late || !left.passes_and || !left.passes_get_builtin_module) return null;
    const hir = text.hir;
    const bound = text.bound;
    const ek = hir.exprKind(e);
    if (ek == null) return null;
    switch (ek.?) { .Ident => {} else => return null, }
    let holder: SymbolId = NONE_ID;
    switch (bound.binding(e)) { .Symbol s => { holder = s; } else => return null, }
    if (bound.hasDynamicLookupScope(e)) return null;
    if (is_asking_whole_file) return null;
    is_asking_whole_file = true;
    let found_is_made: bool? = null;
    if (c_ptr := text.cache) {
        unsafe {
            if (!c_ptr.has_names_that_hold_own_requires) {
                let list = listNamesThatHoldOwnRequires(text);
                c_ptr.names_that_hold_own_requires.~init();
                c_ptr.names_that_hold_own_requires = move list;
                c_ptr.has_names_that_hold_own_requires = true;
            }
            const sl = c_ptr.names_that_hold_own_requires.slice();
            if (idx := findHolderRequireEntry(sl, holder)) { found_is_made = sl[idx].is_made; }
        }
    } else {
        const list = listNamesThatHoldOwnRequires(text);
        const sl = list.slice();
        if (idx := findHolderRequireEntry(sl, holder)) { found_is_made = sl[idx].is_made; }
    }
    is_asking_whole_file = false;
    if (found_is_made == null) return null;
    if (letsMadeRequiresOutOfSight(text)) return null;
    return if (found_is_made.?) .Made else .OfFile;
}
fn sortAndDedupOtherUse(list: *List<OtherUseEntry>) {
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && (items[j - 1].symbol > key.symbol || (items[j - 1].symbol == key.symbol && items[j - 1].use_kind.rank() > key.use_kind.rank())))
        { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        const prev = items[write_idx - 1];
        const cur = items[read_idx];
        if (prev.symbol != cur.symbol || prev.use_kind != cur.use_kind) { items[write_idx] = cur; write_idx += 1; }
    }
    list.len_val = write_idx;
}
fn listNamesUsedOtherwiseThanCalled(hir: FileView, bound: BoundView): List<OtherUseEntry> {
    let names = List<OtherUseEntry>{};
    let mention: u32 = 0;
    while (mention < hir.exprs.len) : (mention += 1) {
        if (!bound.isEvaluatedIdent(mention) || bound.isStoreTarget(mention)) continue;
        let name: SymbolId = NONE_ID;
        switch (bound.binding(mention)) { .Symbol s => { name = s; } else => continue, }
        const written = outermostCast(hir, bound, mention);
        let is_callee = false;
        let callee_parent: ExprId = NONE_ID;
        switch (bound.parentOfExpr(written)) {
            .Expr user => {
                if (uk := hir.exprKind(user)) {
                    switch (uk) {
                        .Call cid => { if (hir.callAt(cid).callee == written) { is_callee = true; callee_parent = user; } }
                        else => {}
                    }
                }
            }
            else => {}
        }
        if (!isCalledOrAskedToResolve(hir, bound, mention) && !isOnlyTested(bound, written)) {
            let is_tracked = false;
            switch (bound.parentOfExpr(written)) {
                .Expr member => { if (mk := hir.memberKey(member)) { is_tracked = mk.object == written; } }
                .VarInit decl_id => {
                    switch (bound.initializedBinding(hir.varDeclAt(decl_id).pat)) {
                        .Symbol taker => { is_tracked = bound.isStableBinding(taker); }
                        else => {}
                    }
                }
                else => {}
            }
            names.push(OtherUseEntry{ symbol: name, use_kind: if (is_tracked) .Tracked else .Escaped, });
        } else if (is_callee && !isCalledOrAskedToResolve(hir, bound, callee_parent) && !isOnlyTested(bound, outermostCast(hir, bound, callee_parent)))
        { names.push(OtherUseEntry{ symbol: name, use_kind: .OfCallResult }); }
    }
    sortAndDedupOtherUse(*names);
    return names;
}
fn ensureNamesUsedOtherwise(hir: FileView, bound: BoundView, cache: *LazyCache) {
    if (cache.has_names_used_otherwise) return;
    let list = listNamesUsedOtherwiseThanCalled(hir, bound);
    cache.names_used_otherwise.~init();
    cache.names_used_otherwise = move list;
    cache.has_names_used_otherwise = true;
}
fn checkOtherUseSlice(sl: []const OtherUseEntry, name: SymbolId, mode: u8): bool {
    let lo: usize = 0;
    let hi: usize = sl.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (sl[mid].symbol < name) { lo = mid + 1; } else { hi = mid; } }
    if (lo >= sl.len || sl[lo].symbol != name) return false;
    if (mode == 0) return sl[lo].use_kind != .OfCallResult;
    if (mode == 1) return sl[lo].use_kind == .Escaped;
    return true;
}
fn isUsedOtherwiseThanCalled(hir: FileView, bound: BoundView, name: SymbolId, cache: (*LazyCache!)?): bool {
    if (c_ptr := cache) {
        unsafe {
            ensureNamesUsedOtherwise(hir, bound, c_ptr);
            return checkOtherUseSlice(c_ptr.names_used_otherwise.slice(), name, 0);
        }
    }
    const list = listNamesUsedOtherwiseThanCalled(hir, bound);
    return checkOtherUseSlice(list.slice(), name, 0);
}
fn hasEscapingUse(hir: FileView, bound: BoundView, name: SymbolId, cache: (*LazyCache!)?): bool {
    if (c_ptr := cache) {
        unsafe {
            ensureNamesUsedOtherwise(hir, bound, c_ptr);
            return checkOtherUseSlice(c_ptr.names_used_otherwise.slice(), name, 1);
        }
    }
    const list = listNamesUsedOtherwiseThanCalled(hir, bound);
    return checkOtherUseSlice(list.slice(), name, 1);
}
fn isAnswerUsedOtherwiseThanCalled(hir: FileView, bound: BoundView, function: SymbolId, cache: (*LazyCache!)?): bool {
    if (c_ptr := cache) {
        unsafe {
            ensureNamesUsedOtherwise(hir, bound, c_ptr);
            return checkOtherUseSlice(c_ptr.names_used_otherwise.slice(), function, 2);
        }
    }
    const list = listNamesUsedOtherwiseThanCalled(hir, bound);
    return checkOtherUseSlice(list.slice(), function, 2);
}
fn isDirectCallee(hir: FileView, bound: BoundView, e: ExprId): bool {
    switch (bound.parentOfExpr(e)) {
        .Expr user => { if (uk := hir.exprKind(user)) { switch (uk) { .Call cid => return hir.callAt(cid).callee == e, else => {} } } }
        else => {}
    }
    return false;
}
fn isCalledOrAskedToResolve(hir: FileView, bound: BoundView, e: ExprId): bool {
    const expr = outermostCast(hir, bound, e);
    if (isDirectCallee(hir, bound, expr)) return true;
    switch (bound.parentOfExpr(expr)) {
        .Expr member => {
            if (mk := hir.memberKey(member)) {
                if (mk.object == expr) {
                    switch (mk.key) {
                        .Name name => {
                            if (name == KNOWN_RESOLVE) { return isDirectCallee(hir, bound, outermostCast(hir, bound, member)); } }
                        else => {}
                    }
                }
            }
        }
        else => {}
    }
    return false;
}
fn findChoiceThatHandsOn(hir: FileView, bound: BoundView, e: ExprId): ExprId? {
    let above: ExprId = NONE_ID;
    switch (bound.parentOfExpr(e)) { .Expr a => { above = a; } else => return null, }
    const ak = hir.exprKind(above);
    if (ak == null) return null;
    const hands_on = switch (ak.?) {
        .Cond c => c.test_expr != e,
        .Binary b => b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma,
        else => false,
    };
    if (hands_on) return outermostCast(hir, bound, above);
    return null;
}
fn nameOfFunction(hir: FileView, bound: BoundView, function: FnId): SymbolId? {
    switch (bound.fnOwnerAt(function)) {
        .Stmt => { const s = bound.declaredSymbol(Decl{ Fn: function }); if (s != NONE_ID) return s; return null; }
        .Expr written => {
            switch (bound.parentOfExpr(outermostCast(hir, bound, written))) {
                .VarInit decl_id => {
                    switch (bound.initializedBinding(hir.varDeclAt(decl_id).pat)) {
                        .Symbol name => return name,
                        else => return null,
                    }
                }
                else => return null,
            }
        }
        else => return null,
    }
}
fn isAnswerInSight(hir: FileView, bound: BoundView, function: FnId, cache: (*LazyCache!)?): bool {
    if (name := nameOfFunction(hir, bound, function)) {
        return bound.isStableBinding(name) && !isExported(bound, name) && !isAnswerUsedOtherwiseThanCalled(hir, bound, name, cache);
    }
    return false;
}
fn callWhereWritten(hir: FileView, bound: BoundView, function: FnId): ExprId? {
    switch (bound.fnOwnerAt(function)) {
        .Expr raw_written => {
            const written = outermostCast(hir, bound, raw_written);
            switch (bound.parentOfExpr(written)) {
                .Expr call_expr => {
                    if (ck := hir.exprKind(call_expr)) {
                        switch (ck) { .Call cid => { if (hir.callAt(cid).callee == written) return call_expr; } else => {} }
                    }
                }
                else => {}
            }
        }
        else => {}
    }
    return null;
}
fn goesOutOfSight(hir: FileView, bound: BoundView, made: ExprId, cache: (*LazyCache!)?): bool {
    let e = outermostCast(hir, bound, made);
    let guard: usize = 0;
    while (guard < 256) : (guard += 1) {
        if (isCalledOrAskedToResolve(hir, bound, e) || isOnlyTested(bound, e)) { return false; }
        let above: ExprId = NONE_ID;
        switch (bound.parentOfExpr(e)) {
            .Expr a => { above = a; }
            .VarInit decl_id => {
                const pat = hir.varDeclAt(decl_id).pat;
                switch (hir.patAt(pat).kind) {
                    .Ident => {
                        switch (bound.initializedBinding(pat)) {
                            .Symbol name => { return !bound.isStableBinding(name) && isUsedOtherwiseThanCalled(hir, bound, name, cache); }
                            else => return true,
                        }
                    }
                    else => return true,
                }
            }
            .FnBody function => {
                if (call_expr := callWhereWritten(hir, bound, function)) { e = outermostCast(hir, bound, call_expr); continue; }
                return !isAnswerInSight(hir, bound, function, cache);
            }
            .Stmt statement => {
                switch (hir.stmtAt(statement).kind) {
                    .Expr => return false,
                    .Return => {
                        let around = statement;
                        let enclosing_fn: FnId? = null;
                        let sguard: usize = 0;
                        while (sguard < 256) : (sguard += 1) {
                            switch (bound.parentOfStmt(around)) {
                                .Stmt up => { around = up; }
                                .Case case_id => { around = bound.caseStmtAt(case_id); }
                                .FnBody function => { enclosing_fn = function; break; }
                                else => break,
                            }
                        }
                        if (f := enclosing_fn) { return !isAnswerInSight(hir, bound, f, cache); }
                        return true;
                    }
                    else => return true,
                }
            }
            else => return true,
        }
        if (around := findChoiceThatHandsOn(hir, bound, e)) { e = around; continue; }
        const ak = hir.exprKind(above);
        if (ak == null) return true;
        switch (ak.?) {
            .Assign a => {
                let op_ok = a.op == null;
                if (op := a.op) { op_ok = op == .Or || op == .Nullish; }
                if (!op_ok || a.value != e) return true;
                const tk = hir.exprKind(a.target);
                if (tk == null) return true;
                switch (tk.?) { .Ident => {} else => return true, }
                switch (bound.binding(a.target)) {
                    .Symbol name => { if (isUsedOtherwiseThanCalled(hir, bound, name, cache) || isExported(bound, name)) { return true; } }
                    else => return true,
                }
                e = outermostCast(hir, bound, above);
            }
            else => return true,
        }
    }
    return true;
}
fn findNameThatTakes(hir: FileView, bound: BoundView, made: ExprId): SymbolId? {
    let e = outermostCast(hir, bound, made);
    let guard: usize = 0;
    while (guard < 64) : (guard += 1) {
        if (around := findChoiceThatHandsOn(hir, bound, e)) { e = around; } else { break; } }
    let taker: Binding = .Free;
    switch (bound.parentOfExpr(e)) {
        .VarInit decl_id => { taker = bound.initializedBinding(hir.varDeclAt(decl_id).pat); }
        .Expr above => {
            const ak = hir.exprKind(above);
            if (ak == null) return null;
            switch (ak.?) {
                .Assign a => {
                    if (a.value == e) { taker = bound.binding(a.target); } else { return null; } }
                else => return null,
            }
        }
        else => return null,
    }
    return switch (taker) { .Symbol name => name, else => null, };
}
fn isFollowedToEveryCall(text: Text, made: ExprId): bool {
    const hir = text.hir;
    const bound = text.bound;
    if (goesOutOfSight(hir, bound, made, text.cache)) return false;
    const is_base_read = findMadeRequire(text, made, StepsLeft.all()) != null || mayUseOwnFile(text, made, StepsLeft.all(), false);
    const holder_opt = findNameThatTakes(hir, bound, made);
    if (holder_opt == null) {
        const written = outermostCast(hir, bound, made);
        if (is_base_read || isOnlyTested(bound, written)) return true;
        switch (bound.parentOfExpr(written)) {
            .Stmt stmt_id => { return switch (hir.stmtAt(stmt_id).kind) { .Expr => true, else => false, }; }
            else => return false,
        }
    }
    const holder = holder_opt.?;
    if (bound.isStableBinding(holder)) { return is_base_read && (isExported(bound, holder) || !hasEscapingUse(hir, bound, holder, text.cache)); }
    if (is_asking_whole_file) return true;
    is_asking_whole_file = true;
    let ok = false;
    if (c_ptr := text.cache) {
        unsafe {
            if (!c_ptr.has_names_that_hold_own_requires) {
                let list = listNamesThatHoldOwnRequires(text);
                c_ptr.names_that_hold_own_requires.~init();
                c_ptr.names_that_hold_own_requires = move list;
                c_ptr.has_names_that_hold_own_requires = true;
            }
            ok = findHolderRequireEntry(c_ptr.names_that_hold_own_requires.slice(), holder) != null;
        }
    } else { const list = listNamesThatHoldOwnRequires(text); ok = findHolderRequireEntry(list.slice(), holder) != null; }
    is_asking_whole_file = false;
    return ok;
}
pub fn findMadeRequiresThatGoOutOfSight(hir: FileView, bound: BoundView, decisions: DecisionsView, cache: (*LazyCache!)?,): List<ExprId> {
    let text = Text.of(hir, bound, null);
    text.cache = cache;
    const early = StepsLeft.all().withoutLate();
    let out = List<ExprId>{};
    let e: u32 = 0;
    while (e < hir.exprs.len) : (e += 1) {
        const ek = hir.exprKind(e);
        if (ek == null) continue;
        switch (ek.?) { .Call => {} else => continue, }
        if (decisions.isDeadExpr(e)) continue;
        if (findArgumentsOfCreateRequire(text, e, early) != null) { if (!isFollowedToEveryCall(text, e)) { out.push(e); } }
    }
    return out;
}
fn letsMadeRequiresOutOfSight(text: Text): bool {
    if (is_asking_whole_file) return true;
    if (c_ptr := text.cache) { unsafe { if (c_ptr.has_lets_made_requires_out_of_sight) { return c_ptr.lets_made_requires_out_of_sight_val; } } }
    is_asking_whole_file = true;
    const no_dec = text.withoutDecisions();
    const early = StepsLeft.all().withoutLate();
    let answer = false;
    let e: u32 = 0;
    while (e < text.hir.exprs.len) : (e += 1) {
        const ek = text.hir.exprKind(e);
        if (ek == null) continue;
        switch (ek.?) { .Call => {} else => continue, }
        if (findArgumentsOfCreateRequire(no_dec, e, early) != null && goesOutOfSight(text.hir, text.bound, e, text.cache))
        { answer = true; break; }
    }
    if (c_ptr := text.cache) { unsafe { c_ptr.has_lets_made_requires_out_of_sight = true; c_ptr.lets_made_requires_out_of_sight_val = answer; } }
    is_asking_whole_file = false;
    return answer;
}
fn listNamesThatHoldOwnRequires(text: Text): List<HolderRequireEntry> {
    const clean_text = text.withoutDecisions();
    let holders = List<HolderRequireEntry>{};
    const stores = clean_text.bound.stores_list;
    let start: usize = 0;
    while (start < stores.len) {
        const sym = stores[start].symbol;
        let end = start + 1;
        while (end < stores.len && stores[end].symbol == sym) : (end += 1) {}
        if (found := findRequireInAllStores(clean_text, sym, stores[start..end])) {
            switch (found) {
                .Made => holders.push(HolderRequireEntry{ symbol: sym, is_made: true }),
                .OfFile => holders.push(HolderRequireEntry{ symbol: sym, is_made: false }),
                else => {}
            }
        }
        start = end;
    }
    return holders;
}
fn findRequireInAllStores(text: Text, holder: SymbolId, stores: []const SymbolStore): OwnRequire? {
    const hir = text.hir;
    const bound = text.bound;
    const decls = bound.symbolAt(holder).decls;
    if (decls.len != 1) return null;
    let pattern: PatId = NONE_ID;
    switch (decls[0]) { .Var p => { pattern = p; } else => return null, }
    const stab = bound.bindingStability(holder);
    const kind = bound.bindingKind(holder);
    if (stab != .Stored && stab != .NotInitializedOnce) return null;
    if (kind != .Let && kind != .Var) return null;
    switch (hir.patAt(pattern).kind) { .Ident => {} else => return null, }
    if (bound.isVisibleToEval(holder) || bound.isAppendedSymbol(holder) || bound.isStoredByFnOfBlock(holder)) { return null; }
    let ri: usize = 0;
    while (ri < bound.redeclared_cjs.len) : (ri += 1) { if (bound.redeclared_cjs[ri].symbol == holder) return null; }
    let decl_id: DeclId = NONE_ID;
    switch (bound.patParentAt(pattern)) { .Var d => { decl_id = d; } else => return null, }
    const statement = bound.varStmtAt(decl_id);
    switch (bound.parentOfStmt(statement)) {
        .Stmt above => {
            switch (hir.stmtAt(above).kind) {
                .ForOf left => { if (left == statement) return null; }
                .ForIn left => { if (left == statement) return null; }
                else => {}
            }
        }
        else => {}
    }
    const within = StepsLeft.all().proofsAlone();
    let held: OwnRequire? = null;
    const init_expr = hir.varDeclAt(decl_id).init_expr;
    if (init_expr != NONE_ID) {
        const found = followToOwnRequire(text, init_expr, within);
        if (f := found) {
            switch (f) {
                .Made => { held = f; }
                .OfFile => { held = f; }
                else => { if (!isNothing(hir, bound, init_expr)) return null; }
            }
        } else if (!isNothing(hir, bound, init_expr)) { return null; }
    }
    let si: usize = 0;
    while (si < stores.len) : (si += 1) {
        const store = stores[si];
        const is_plain = store.kind == .Assign || store.kind == .CompoundOr || store.kind == .CompoundNullish;
        if (!is_plain) return null;
        let assignment: ExprId = NONE_ID;
        switch (bound.parentOfExpr(store.target)) { .Expr a => { assignment = a; } else => return null, }
        const ak = hir.exprKind(assignment);
        if (ak == null) return null;
        switch (ak.?) {
            .Assign a => {
                if (a.target != store.target) return null;
                const found = followToOwnRequire(text, a.value, within);
                if (f := found) {
                    const is_req = switch (f) { .Made => true, .OfFile => true, else => false };
                    if (is_req) {
                        if (h := held) {
                            if (!h.eql(f)) return null;
                        } else { held = f; }
                    } else if (!isNothing(hir, bound, a.value)) { return null; }
                } else if (!isNothing(hir, bound, a.value)) { return null; }
            }
            else => return null,
        }
    }
    if (h := held) { if (!isUsedOtherwiseThanCalled(hir, bound, holder, text.cache) && !isExported(bound, holder)) { return h; } }
    return null;
}
fn returnValueOfFunction(hir: FileView, call: Call, function: FnId): ExprId? {
    const info = hir.fnAt(function);
    const is_plain = (info.kind == .Arrow || info.kind == .Expr || info.kind == .Decl) && (info.flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
    if (call.chain != .No || !is_plain) return null;
    switch (info.body) {
        .Expr val => return val,
        .Block stmts => {
            if (stmts.len() == 1) {
                switch (hir.stmtAt(hir.idAt(stmts, 0)).kind) {
                    .Return val => { if (val != NONE_ID) return val; return null; }
                    else => return null,
                }
            }
            return null;
        }
        .None => return null,
    }
}
fn liveBranch(hir: FileView, decisions: DecisionsView, e: ExprId): ExprId? {
    const ek = hir.exprKind(e);
    if (ek == null) return null;
    switch (ek.?) {
        .Cond c => {
            const br = hir.branchesAt(c.branches);
            const yes_dead = decisions.isDeadExpr(br.yes);
            const no_dead = decisions.isDeadExpr(br.no);
            if (!yes_dead && no_dead) return br.yes;
            if (yes_dead && !no_dead) return br.no;
            return null;
        }
        else => return null,
    }
}
pub fn findResultExpression(hir: FileView, decisions: DecisionsView, e: ExprId): ExprId? {
    if (br := liveBranch(hir, decisions, e)) return br;
    return iifeReturnValue(hir, e);
}
pub struct SettledParam { function: FnId = NONE_ID, index: usize = 0, }
fn findSettledParameter(hir: FileView, bound: BoundView, e: ExprId): SettledParam? {
    const ek = hir.exprKind(e);
    if (ek == null) return null;
    switch (ek.?) { .Ident => {} else => return null, }
    let sym: SymbolId = NONE_ID;
    switch (bound.binding(e)) { .Symbol s => { sym = s; } else => return null, }
    const decls = bound.symbolAt(sym).decls;
    if (decls.len != 1) return null;
    let pattern: PatId = NONE_ID;
    switch (decls[0]) { .Param p => { pattern = p; } else => return null, }
    let param_id: ParamId = NONE_ID;
    switch (bound.patParentAt(pattern)) { .Param pid => { param_id = pid; } else => return null, }
    const pinfo = hir.paramAt(param_id);
    const is_settled = !bound.hasStoresTo(sym) && !bound.isVisibleToEval(sym) && !bound.hasDynamicLookupScope(e) && (pinfo.flags & FLAG_REST) == 0
        && pinfo.default_expr == NONE_ID;
    if (!is_settled) return null;
    const function = bound.paramFnAt(param_id);
    const params = hir.idsSlice(hir.fnAt(function).params);
    let idx: usize = 0;
    while (idx < params.len) : (idx += 1) { if (params[idx] == param_id) { return SettledParam{ function: function, index: idx }; } }
    return null;
}
fn argumentAt(hir: FileView, arguments: IdList, index: usize): ExprId? {
    const sl = hir.idsSlice(arguments);
    if (index >= sl.len) return null;
    let i: usize = 0;
    while (i <= index) : (i += 1) { if (ek := hir.exprKind(sl[i])) { switch (ek) { .Spread => return null, else => {} } } }
    return sl[index];
}
pub struct CallAround { expression: ExprId = NONE_ID, call: Call = Call{}, }
fn findCallAround(hir: FileView, bound: BoundView, function: FnId): CallAround? {
    let expression: ExprId = NONE_ID;
    switch (bound.fnOwnerAt(function)) { .Expr e => { expression = e; } else => return null, }
    let above: ExprId = NONE_ID;
    switch (bound.parentOfExpr(expression)) { .Expr a => { above = a; } else => return null, }
    const ak = hir.exprKind(above);
    if (ak == null) return null;
    return switch (ak.?) { .Call cid => CallAround{ expression: expression, call: hir.callAt(cid) }, else => null, };
}
fn isArgRequireOfFile(text: Text, arguments: IdList, index: usize, left: StepsLeft): bool {
    if (arg := argumentAt(text.hir, arguments, index)) { if (found := followToOwnRequire(text, arg, left)) { return found.eql(.OfFile); } }
    return false;
}
fn isGivenRequireOfFile(text: Text, sp: SettledParam, left: StepsLeft): bool {
    const hir = text.hir;
    const bound = text.bound;
    const around = findCallAround(hir, bound, sp.function);
    if (around == null) return false;
    const ca = around.?;
    if (ca.call.callee == ca.expression) { return isArgRequireOfFile(text, ca.call.args, sp.index, left); }
    const ck = hir.exprKind(hir.skipTypeAssertions(ca.call.callee));
    if (ck == null) return false;
    let caller: FnId = NONE_ID;
    switch (ck.?) { .Fn f => { caller = f; } else => return false, }
    const args_sl = hir.idsSlice(ca.call.args);
    let place: usize? = null;
    let ai: usize = 0;
    while (ai < args_sl.len) : (ai += 1) { if (args_sl[ai] == ca.expression) { place = ai; break; } }
    if (place == null) return false;
    if (argumentAt(hir, ca.call.args, place.?) == null) return false;
    const caller_params = hir.idsSlice(hir.fnAt(caller).params);
    if (place.? >= caller_params.len) return false;
    const held_by = hir.paramAt(caller_params[place.?]);
    if ((held_by.flags & FLAG_REST) != 0) return false;
    let name: Atom = 0;
    switch (hir.patAt(held_by.pat).kind) { .Ident n => { name = n; } else => return false, }
    const held_binding = Binding{ Symbol: bound.declaredSymbol(Decl{ Param: held_by.pat }) };
    let e: u32 = 0;
    while (e < hir.exprs.len) : (e += 1) {
        const ek = hir.exprKind(e);
        if (ek == null) continue;
        let inner_cid: CallId = NONE_ID;
        switch (ek.?) { .Call c => { inner_cid = c; } else => continue, }
        const inner = hir.callAt(inner_cid);
        const ik = hir.exprKind(inner.callee);
        if (ik == null) continue;
        switch (ik.?) { .Ident it => { if (it != name) continue; } else => continue, }
        if (!bound.binding(inner.callee).eql(held_binding)) continue;
        if (dec_v := text.decisions) { if (dec_v.isDeadExpr(e)) continue; }
        if (isArgRequireOfFile(text, inner.args, sp.index, left)) return true;
    }
    return false;
}
pub fn givesFirstArgumentToOwnRequire(hir: FileView, bound: BoundView, decisions: DecisionsView, call: Call,): bool {
    const text = Text.of(hir, bound, decisions);
    const made = followSettledBindings(hir, bound, call.callee);
    const mk = hir.exprKind(made);
    if (mk == null) return false;
    let making_cid: CallId = NONE_ID;
    switch (mk.?) { .Call c => { making_cid = c; } else => return false, }
    const making = hir.callAt(making_cid);
    const maker = followSettledBindings(hir, bound, making.callee);
    const mfk = hir.exprKind(maker);
    if (mfk == null) return false;
    let maker_fn: FnId = NONE_ID;
    switch (mfk.?) { .Fn f => { maker_fn = f; } else => return false, }
    const loader_raw = returnValueOf(hir, making, maker);
    if (loader_raw == null) return false;
    const loader = hir.skipTypeAssertions(loader_raw.?);
    const lfk = hir.exprKind(loader);
    if (lfk == null) return false;
    let loading_fn: FnId = NONE_ID;
    switch (lfk.?) { .Fn f => { loading_fn = f; } else => return false, }
    const answer = returnValueOf(hir, call, loader);
    if (answer == null) return false;
    const ak = hir.exprKind(hir.skipTypeAssertions(answer.?));
    if (ak == null) return false;
    let loading_cid: CallId = NONE_ID;
    switch (ak.?) { .Call c => { loading_cid = c; } else => return false, }
    const loading = hir.callAt(loading_cid);
    const given = findSettledParameter(hir, bound, hir.skipTypeAssertions(loading.callee));
    if (given == null) return false;
    const sp = given.?;
    let names_own_param = false;
    if (arg0 := argumentAt(hir, loading.args, 0)) {
        if (p0 := findSettledParameter(hir, bound, hir.skipTypeAssertions(arg0))) { names_own_param = p0.function == loading_fn && p0.index == 0; }
    }
    let is_given_own = false;
    if (arg_p := argumentAt(hir, making.args, sp.index)) {
        if (found := followToOwnRequire(text, arg_p, StepsLeft.all().proofsAlone())) { is_given_own = found.eql(.OfFile); }
    }
    return loading.chain == .No && sp.function == maker_fn && names_own_param && is_given_own;
}
pub fn findOwnRequire(hir: FileView, bound: BoundView, decisions: DecisionsView?, e: ExprId): OwnRequire? {
    return followToOwnRequire(Text.of(hir, bound, decisions), e, StepsLeft.all());
}
pub fn findOtherValuesOfOwnRequire(hir: FileView, bound: BoundView, decisions: DecisionsView?, e: ExprId): OtherValues {
    const text = Text.of(hir, bound, decisions);
    if (followToOwnRequire(text, e, StepsLeft.all().proofsAlone()) != null) return .None;
    if (followToOwnRequire(text, e, StepsLeft.all().withoutChoices()) != null) return .Falsy;
    return .Any;
}
pub struct SideAskedEntry {
    side: ExprId = NONE_ID, passes_and: bool = false, passes_late: bool = false, parameters: usize = 0, requests: usize = 0,
    steps: usize = 0, found: OwnRequire? = null,
}
fn findSideAsked(asked: []const SideAskedEntry, side: ExprId, left: StepsLeft): usize? {
    let i: usize = 0;
    while (i < asked.len) : (i += 1) {
        const it = asked[i];
        if (it.side == side && it.passes_and == left.passes_and && it.passes_late == left.passes_late && it.parameters == left.parameters
            && it.requests == left.requests)
        { return i; }
    }
    return null;
}
pub fn followToOwnRequire(text: Text, e: ExprId, left: StepsLeft): OwnRequire? {
    let asked = List<SideAskedEntry>{};
    return followEachSideOnce(text, e, left, *asked);
}
fn areHoldersOnlyCalled(hir: FileView, bound: BoundView, holders: []const SymbolId?, cache: (*LazyCache!)?): bool {
    let i: usize = 0;
    while (i < holders.len) : (i += 1) { if (h := holders[i]) { if (isUsedOtherwiseThanCalled(hir, bound, h, cache)) return false; } }
    return true;
}
fn followOneSide(text: Text, side: ExprId, left: StepsLeft, asked: *List<SideAskedEntry>): OwnRequire? {
    if (idx := findSideAsked(asked.slice(), side, left)) {
        const entry = asked.slice()[idx];
        if (entry.steps >= left.bindings) return entry.found;
        const found = followEachSideOnce(text, side, left, asked);
        asked.set(idx, SideAskedEntry{
            side: side,
            passes_and: left.passes_and,
            passes_late: left.passes_late,
            parameters: left.parameters,
            requests: left.requests,
            steps: left.bindings,
            found: found,
        });
        return found;
    }
    const found = followEachSideOnce(text, side, left, asked);
    asked.push(SideAskedEntry{
        side: side,
        passes_and: left.passes_and,
        passes_late: left.passes_late,
        parameters: left.parameters,
        requests: left.requests,
        steps: left.bindings,
        found: found,
    });
    return found;
}
fn followEachSideOnce(text: Text, start_e: ExprId, left: StepsLeft, asked: *List<SideAskedEntry>): OwnRequire? {
    const hir = text.hir;
    const bound = text.bound;
    if (!bound.may_name_own_require_flag && hir.imported_requires.len == 0) return null;
    let e = hir.skipTypeAssertions(start_e);
    let holders: [LONGEST_CHAIN_OF_BINDINGS]SymbolId? = [ null, null, null, null, null, null, null, null ];
    let step: usize = left.bindings;
    while (step > 0) {
        step -= 1;
        const bindings = step;
        if (isFreeCommonJs(bound, e, .Require) || findModulePrintedAsRequire(bound, e) != null) { return .OfFile; }
        if (left.passes_late) {
            if (ek := hir.exprKind(e)) {
                switch (ek) { .Ident => { if (bound.binding(e).eql(Binding{ CommonJs: .Require })) return .OfFile; } else => {} }
            }
        }
        if (!left.isProofsAlone() && namesRedeclaredRequire(bound, e)) {
            if (source := settledInitializer(hir, bound, e)) {
                if (written := followEachSideOnce(text, source, left.withBindings(bindings), asked)) { return written; } }
            return .OfFile;
        }
        if (dec_v := text.decisions) { if (result := findResultExpression(hir, dec_v, e)) { e = hir.skipTypeAssertions(result); continue; } }
        if (left.passes_late) {
            if (result := returnValueOfSettledFunction(hir, bound, e)) {
                if (found := followEachSideOnce(text, result, left.withBindings(bindings), asked)) {
                    if (isAnswerOfCalleeOnlyCalled(hir, bound, e, text.cache)
                        && areHoldersOnlyCalled(hir, bound, holders[0..LONGEST_CHAIN_OF_BINDINGS], text.cache) && !letsMadeRequiresOutOfSight(text))
                    { return found; }
                }
            }
            if (ek := hir.exprKind(e)) {
                switch (ek) {
                    .Assign a => { if (tk := hir.exprKind(a.target)) { switch (tk) { .Ident => { e = a.target; continue; } else => {} } } }
                    else => {}
                }
            }
        }
        if (ek := hir.exprKind(e)) {
            switch (ek) {
                .Binary b => { if ((b.op == .Comma) || (b.op == .And && left.passes_and)) { e = hir.skipTypeAssertions(b.right); continue; } }
                else => {}
            }
        }
        if (left.passes_choices) {
            let has_sides = false;
            let side0: ExprId = NONE_ID;
            let side1: ExprId = NONE_ID;
            if (ek := hir.exprKind(e)) {
                switch (ek) {
                    .Cond c => {
                        const br = hir.branchesAt(c.branches);
                        side0 = br.yes;
                        side1 = br.no;
                        has_sides = true;
                    }
                    .Binary b => { if (b.op == .Or || b.op == .Nullish) { side0 = b.left; side1 = b.right; has_sides = true; } }
                    else => {}
                }
            }
            if (has_sides) {
                let side_left = left.withBindings(bindings + 1);
                let f0 = followOneSide(text, side0, side_left, asked);
                let f1 = followOneSide(text, side1, side_left, asked);
                if (side_left.passes_late && (f0 != null || f1 != null)
                    && !areHoldersOnlyCalled(hir, bound, holders[0..LONGEST_CHAIN_OF_BINDINGS], text.cache))
                {
                    side_left = side_left.withoutLate();
                    f0 = followOneSide(text, side0, side_left, asked);
                    f1 = followOneSide(text, side1, side_left, asked);
                }
                if (r0 := f0) { if (r0.eql(.OfFile)) return .OfFile; }
                if (r1 := f1) { if (r1.eql(.OfFile)) return .OfFile; }
                const s0_made = if (r0 := f0) r0.eql(.Made) else false;
                const s1_made = if (r1 := f1) r1.eql(.Made) else false;
                const s0_ok = s0_made || isNothing(hir, bound, side0);
                const s1_ok = s1_made || isNothing(hir, bound, side1);
                if (side_left.passes_late && s0_ok && s1_ok && (s0_made || s1_made) && !letsMadeRequiresOutOfSight(text)) { return .Made; }
                if (r0 := f0) { if (r0.eql(.MadeForChoice)) return .MadeForChoice; }
                if (r1 := f1) { if (r1.eql(.MadeForChoice)) return .MadeForChoice; }
                return null;
            }
        }
        if (mk := hir.memberKey(e)) {
            switch (mk.key) {
                .Name name => {
                    if (name == KNOWN_REQUIRE) {
                        const obj = hir.skipTypeAssertions(mk.object);
                        const is_own_module = isFreeCommonJs(bound, obj, .Module) && !mayBeModified(bound, .Module);
                        if (is_own_module || (!left.isProofsAlone() && namesRedeclaredModule(bound, obj))) { return .OfFile; }
                    }
                }
                else => {}
            }
        }
        const source_opt = settledInitializer(hir, bound, e);
        if (source_opt == null) {
            if (made := findMadeRequire(text, e, left)) return made;
            if (made := findRequireMadeForChoice(text, e, left)) return made;
            const fewer = left.withBindings(bindings);
            if (made := findRequireAmongAllThatIsStored(text, e, fewer)) {
                if (areHoldersOnlyCalled(hir, bound, holders[0..LONGEST_CHAIN_OF_BINDINGS], text.cache)) { return made; } }
            if (imported := findImportedRequire(hir, bound, e, left)) {
                return switch (imported.origin) {
                    .Made => OwnRequire{ MadeInOtherFile: imported.path },
                    .OfFile => OwnRequire{ OfOtherFile: imported.path },
                };
            }
            if (left.parameters > 0) {
                if (sp := findSettledParameter(hir, bound, e)) {
                    if (isGivenRequireOfFile(text, sp, left.withParameters(left.parameters - 1))) { return .OfFile; }
                }
            }
            return null;
        }
        const slot = if (bindings < LONGEST_CHAIN_OF_BINDINGS) bindings else LONGEST_CHAIN_OF_BINDINGS - 1;
        holders[slot] = settledSymbol(hir, bound, e);
        e = source_opt.?;
    }
    return null;
}
fn findImportedRequireNamed(hir: FileView, specifier: Atom, export_name: Atom, left: StepsLeft): ImportedRequire? {
    const found = ImportedRequire.findByNames(hir.imported_requires, hir.places_of_imported_requires, specifier, export_name);
    if (f := found) { if (f.other_values.rank() <= left.mostOtherValues().rank()) return f; }
    return null;
}
fn findRequireImportedAs(hir: FileView, bound: BoundView, symbol: SymbolId, left: StepsLeft): ImportedRequire? {
    const decls = bound.symbolAt(symbol).decls;
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        switch (decls[i]) {
            .ImportSpec spec_id => {
                const spec = hir.importSpecAt(spec_id);
                if (!spec.type_only) {
                    const imp = hir.importAt(spec.import_id);
                    if (!imp.type_only) { return findImportedRequireNamed(hir, imp.spec, spec.imported, left); }
                }
            }
            .ImportDefault imp_id => {
                const imp = hir.importAt(imp_id);
                if (!imp.type_only) { return findImportedRequireNamed(hir, imp.spec, KNOWN_DEFAULT, left); }
            }
            else => {}
        }
    }
    return null;
}
fn findImportedRequire(hir: FileView, bound: BoundView, e: ExprId, left: StepsLeft): ImportedRequire? {
    if (hir.imported_requires.len == 0) return null;
    const mk = hir.memberKey(e);
    if (mk == null) {
        const sym = settledSymbol(hir, bound, e);
        if (sym == null) return null;
        return findRequireImportedAs(hir, bound, sym.?, left);
    }
    const access = mk.?;
    let export_name: Atom = 0;
    switch (access.key) {
        .Name n => { export_name = n; }
        else => {
            const sym = settledSymbol(hir, bound, e);
            if (sym == null) return null;
            return findRequireImportedAs(hir, bound, sym.?, left);
        }
    }
    const ns = settledSymbol(hir, bound, hir.skipTypeAssertions(access.object));
    if (ns == null) return null;
    const decls = bound.symbolAt(ns.?).decls;
    let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        switch (decls[i]) {
            .ImportNamespace imp_id => {
                const imp = hir.importAt(imp_id);
                if (!imp.type_only) { return findImportedRequireNamed(hir, imp.spec, export_name, left); }
            }
            else => {}
        }
    }
    return null;
}
pub struct ExportedRequire {
    export_name: Atom = 0, path: Atom? = null, origin: RequireOrigin = .OfFile, other_values: OtherValues = .Any,
}
pub struct WrittenRequire { path: Atom? = null, origin: RequireOrigin = .OfFile, }
fn findRequireWrittenAs(hir: FileView, bound: BoundView, decisions: DecisionsView, e: ExprId, left: StepsLeft,): WrittenRequire? {
    const found = followToOwnRequire(Text.of(hir, bound, decisions), e, left);
    if (found == null) return null;
    return switch (found.?) {
        .OfFile => if (!mayBeModified(bound, .Require) && !redeclaresModule(bound))
            WrittenRequire{ path: null, origin: .OfFile }
        else
            null,
        .Made => WrittenRequire{ path: null, origin: .Made },
        .MadeForPath => null,
        .MadeForChoice => null,
        .OfOtherFile p => WrittenRequire{ path: p, origin: .OfFile },
        .MadeInOtherFile p => WrittenRequire{ path: p, origin: .Made },
    };
}
fn findRequireHeldBy(hir: FileView, bound: BoundView, decisions: DecisionsView, symbol: SymbolId, left: StepsLeft,): WrittenRequire? {
    const stab = bound.bindingStability(symbol);
    const init_v = bound.bindingInitializer(symbol);
    if (stab == .Stable) {
        switch (init_v) {
            .Expression source => return findRequireWrittenAs(hir, bound, decisions, source, left),
            else => return null,
        }
    }
    if (stab == .Linked) {
        switch (init_v) {
            .Import => {
                if (imported := findRequireImportedAs(hir, bound, symbol, left)) {
                    return WrittenRequire{ path: imported.path, origin: imported.origin };
                }
                return null;
            }
            else => return null,
        }
    }
    return null;
}
fn findWrittenForDecl(hir: FileView, bound: BoundView, decisions: DecisionsView, decl: Decl, left: StepsLeft,): WrittenRequire? {
    switch (decl) {
        .ExportSpec spec_id => {
            const item = hir.exportSpecAt(spec_id);
            const stmt = hir.exportAt(item.export_id);
            if (item.type_only || stmt.type_only) return null;
            if (stmt.has_module_specifier) {
                if (imported := findImportedRequireNamed(hir, stmt.spec, item.local, left)) {
                    return WrittenRequire{ path: imported.path, origin: imported.origin };
                }
                return null;
            }
            switch (bound.exportedBinding(spec_id)) {
                .Symbol local => return findRequireHeldBy(hir, bound, decisions, local, left),
                else => return null,
            }
        }
        .Var => { return findRequireHeldBy(hir, bound, decisions, bound.declaredSymbol(decl), left); }
        .ExportExpr stmt_id => {
            switch (hir.stmtAt(stmt_id).kind) {
                .ExportDefault val => return findRequireWrittenAs(hir, bound, decisions, val, left),
                else => return null,
            }
        }
        else => return null,
    }
}
fn findWrittenForSymbol(hir: FileView, bound: BoundView, decisions: DecisionsView, symbol: SymbolId, left: StepsLeft,): WrittenRequire? {
    const decls = bound.symbolAt(symbol).decls;
    let i: usize = 0;
    while (i < decls.len) : (i += 1) { if (w := findWrittenForDecl(hir, bound, decisions, decls[i], left)) return w; }
    return null;
}
fn containsAtom(list: []const Atom, val: Atom): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i] == val) return true; }
    return false;
}
pub fn findExportedRequires(hir: FileView, bound: BoundView, decisions: DecisionsView,): List<ExportedRequire> {
    let found = List<ExportedRequire>{};
    const exports = bound.fileExports();
    let ei: usize = 0;
    while (ei < exports.len) : (ei += 1) {
        const entry = exports[ei];
        const written = findWrittenForSymbol(hir, bound, decisions, entry.symbol, StepsLeft.all());
        if (written == null) continue;
        const w = written.?;
        let ov: OtherValues = .Any;
        if (findWrittenForSymbol(hir, bound, decisions, entry.symbol, StepsLeft.all().proofsAlone()) != null) {
            ov = .None;
        } else if (findWrittenForSymbol(hir, bound, decisions, entry.symbol, StepsLeft.all().withoutChoices()) != null) { ov = .Falsy; }
        found.push(ExportedRequire{ export_name: entry.name, path: w.path, origin: w.origin, other_values: ov, });
    }
    let taken = List<Atom>{};
    let taken_init = false;
    const body_sl = hir.idsSlice(hir.body);
    let bi: usize = 0;
    while (bi < body_sl.len) : (bi += 1) {
        switch (hir.stmtAt(body_sl[bi]).kind) {
            .ExportStar star => {
                if (star.type_only || star.alias != null) continue;
                let ii: usize = 0;
                while (ii < hir.imported_requires.len) : (ii += 1) {
                    const imp = hir.imported_requires[ii];
                    if (imp.specifier != star.spec) continue;
                    if (!taken_init) {
                        taken_init = true;
                        let k: usize = 0;
                        while (k < exports.len) : (k += 1) taken.push(exports[k].name);
                        const f_sl = found.slice();
                        let m: usize = 0;
                        while (m < f_sl.len) : (m += 1) taken.push(f_sl[m].export_name);
                    }
                    if (!containsAtom(taken.slice(), imp.export_name)) {
                        taken.push(imp.export_name);
                        found.push(ExportedRequire{
                            export_name: imp.export_name,
                            path: imp.path,
                            origin: imp.origin,
                            other_values: imp.other_values,
                        });
                    }
                }
            }
            else => {}
        }
    }
    return found;
}
fn settledInitializer(hir: FileView, bound: BoundView, e: ExprId): ExprId? {
    const sym = settledSymbol(hir, bound, e);
    if (sym == null) return null;
    return switch (bound.bindingInitializer(sym.?)) { .Expression source => hir.skipTypeAssertions(source), else => null, };
}
pub struct SettledChain { items: [LONGEST_CHAIN_OF_BINDINGS + 1]ExprId = [ 0, 0, 0, 0, 0, 0, 0, 0, 0 ], len: usize = 0, }
fn settledChainBounded(hir: FileView, bound: BoundView, e: ExprId, max_len: usize): SettledChain {
    let out = SettledChain{};
    const limit = if (max_len <= LONGEST_CHAIN_OF_BINDINGS + 1) max_len else LONGEST_CHAIN_OF_BINDINGS + 1;
    let cur: ExprId? = hir.skipTypeAssertions(e);
    while (out.len < limit) {
        if (c := cur) {
            out.items[out.len] = c;
            out.len += 1;
            cur = settledInitializer(hir, bound, c);
        } else { break; }
    }
    return out;
}
fn settledChain(hir: FileView, bound: BoundView, e: ExprId): SettledChain {
    return settledChainBounded(hir, bound, e, LONGEST_CHAIN_OF_BINDINGS + 1);
}
pub fn followSettledBindings(hir: FileView, bound: BoundView, e: ExprId): ExprId {
    const chain = settledChain(hir, bound, e);
    if (chain.len == 0) return e;
    return chain.items[chain.len - 1];
}
fn isImportMetaExpr(hir: FileView, bound: BoundView, e: ExprId): bool {
    const held = followSettledBindings(hir, bound, e);
    const ek = hir.exprKind(held);
    if (ek == null) return false;
    return switch (ek.?) { .ImportMeta => true, else => false, };
}
pub fn holdsImportMetaRequire(hir: FileView, bound: BoundView, e: ExprId): bool {
    if (!bound.may_name_own_require_flag || isImportMetaRequire(hir, e)) return false;
    const chain = settledChain(hir, bound, e);
    let i: usize = 0;
    while (i < chain.len) : (i += 1) {
        const cur = chain.items[i];
        if (mk := hir.memberKey(cur)) {
            switch (mk.key) {
                .Name name => { if (name == KNOWN_REQUIRE) return isImportMetaExpr(hir, bound, mk.object); }
                else => {}
            }
        }
        if (sym := settledSymbol(hir, bound, cur)) {
            switch (bound.bindingInitializer(sym)) {
                .PatternProperty pp => {
                    if (pp.path.len == 1 && pp.path[0] == KNOWN_REQUIRE && isImportMetaExpr(hir, bound, pp.source)) { return true; }
                }
                else => {}
            }
        }
    }
    return false;
}
pub fn isMadeRequire(hir: FileView, bound: BoundView, e: ExprId): bool {
    const text = Text.of(hir, bound, null);
    const chain = settledChainBounded(hir, bound, e, LONGEST_CHAIN_OF_BINDINGS);
    if (chain.len == 0) return false;
    return findArgumentsOfCreateRequire(text, chain.items[chain.len - 1], StepsLeft.all()) != null;
}
/// `make()` and `(() => require)()`: a function of the file answers with a `require()`.
pub fn answersWithRequire(hir: FileView, bound: BoundView, decisions: DecisionsView, e: ExprId): bool {
    let cur = followSettledBindings(hir, bound, e);
    let step: usize = 0;
    while (step < LONGEST_CHAIN_OF_BINDINGS) : (step += 1) {
        const result = returnValueOfSettledFunction(hir, bound, cur);
        if (result == null) return false;
        const r = result.?;
        if (isMadeRequire(hir, bound, r)) return true;
        if (own_req := findOwnRequire(hir, bound, decisions, r)) { if (own_req.eql(.OfFile)) return true; }
        cur = followSettledBindings(hir, bound, r);
    }
    return false;
}
pub fn isCreateRequireBehindGetBuiltinModule(hir: FileView, bound: BoundView, callee: ExprId): bool {
    const text = Text.of(hir, bound, null);
    let without = StepsLeft.all();
    without.passes_get_builtin_module = false;
    return text.isCreateRequire(callee, StepsLeft.all()) && !text.isCreateRequire(callee, without);
}
pub fn mayStillBeUndefined(hir: FileView, bound: BoundView, e: ExprId): bool {
    const chain = settledChainBounded(hir, bound, e, LONGEST_CHAIN_OF_BINDINGS);
    let end_kind: ExprKind? = null;
    let i: usize = 0;
    while (i < chain.len) : (i += 1) {
        const cur = chain.items[i];
        if (sym := settledSymbol(hir, bound, cur)) { if (bound.initialState(sym) == .Undefined) return true; }
        end_kind = hir.exprKind(cur);
    }
    if (ek := end_kind) { return switch (ek) { .Call => false, else => true, }; }
    return true;
}
pub fn isRequireMadeForOwnFile(hir: FileView, bound: BoundView, callee: ExprId): bool {
    if (found := findOwnRequire(hir, bound, null, callee)) { return found.eql(.Made); }
    return false;
}
