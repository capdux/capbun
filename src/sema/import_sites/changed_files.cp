// Source: bun-v1.5.0 src/sema/import_sites/changed_files.rs | Eco: standalone
//! Analysis of file-system reads, writes, directory listings, globs, and module-relative path flows.
pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type CallId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type DeclId = u32;
pub type ExportId = u32;
pub type ParamId = u32;
pub type MemberId = u32;
pub type SymbolId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_UNDEFINED: Atom = 2;
pub const KNOWN_GLOBAL_THIS: Atom = 3;
pub const KNOWN_GLOBAL: Atom = 4;
pub const KNOWN_PROTO: Atom = 5;
pub const KNOWN_EVAL: Atom = 6;
pub const FLAG_REST: u16 = 1 << 0;
pub const FLAG_ASYNC: u16 = 1 << 1;
pub const FLAG_GENERATOR: u16 = 1 << 2;
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = b; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; p[_.len_val] = val; }
        _.len_val += 1;
    }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}
fn bytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn bytesCmp(a: []const u8, b: []const u8): i32 {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] < b[i]) return -1; if (a[i] > b[i]) return 1; }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool { if (s.len < prefix.len) return false; return bytesEql(s[0..prefix.len], prefix); }
fn indexOfAnyByte(s: []const u8, chars: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        for (c of chars) { if (s[i] == c) return i; }
    }
    return null;
}
fn lastIndexOfByte(s: []const u8, needle: u8): usize? {
    let i = s.len;
    while (i > 0) { i -= 1; if (s[i] == needle) return i; }
    return null;
}
fn isRelativePath(s: []const u8): bool { if (s.len == 0) return false; if (s[0] == '/') return false; if (s.len >= 3 && s[1] == ':' && (s[2] == '/' || s[2] == '\\')) return false; return true; }
fn isListWalk(name: []const u8): bool {
    return bytesEql(name, "forEach") || bytesEql(name, "map") || bytesEql(name, "filter") || bytesEql(name, "find")
        || bytesEql(name, "findIndex") || bytesEql(name, "some") || bytesEql(name, "every") || bytesEql(name, "flatMap");
}
pub enum Holder: u8 { Fs, FsPromises, Bun, }
pub union(enum) Reach { File, Below, BelowIfRecursive: usize, }
pub struct OperandReach { place: usize = 0, reach: Reach = Reach.File, }
pub enum PathAccess: u8 { Contents, Query, }
pub enum Folder: u8 { OfFile, Working, }
pub enum ResolvedForm: u8 { Path, Url, UrlObject, }
pub union(enum) FoundForm {
    Written,
    FromOwnDirectory,
    Resolved: ResolvedForm,
    fn isWritten(): bool {
        return switch (_) { .Written => true, else => false, };
    }
    fn isFromOwnDir(): bool {
        return switch (_) { .FromOwnDirectory => true, else => false, };
    }
}
pub struct PatternSpec { prefix: Atom = NONE_ID, suffix: Atom = NONE_ID, }
pub union(enum) ImportSpecifier { Constant: Atom, Pattern: PatternSpec, OneOf: u32, Unknown, }
pub struct Found { alternatives: []const ImportSpecifier = [], form: FoundForm = FoundForm.Written, is_from_data_file: bool = false, }
pub struct OpenParameter { mention: ExprId = NONE_ID, destructured_key: Atom? = null, }
pub struct CallerRelativeRead { function: SymbolId = NONE_ID, place: u32 = 0, property: Atom? = null, path: Atom = NONE_ID, access: PathAccess = .Contents, }
pub struct ExportedText { export_name: Atom = NONE_ID, text: Atom = NONE_ID, starts_at_own_directory: bool = false, }
pub struct ChangedPath { operand: ExprId = NONE_ID, path: ImportSpecifier = ImportSpecifier.Unknown, reaches_below: bool = false, }
pub struct ImportedFileChanger { specifier: Atom = NONE_ID, export_name: Atom = NONE_ID, place: u32 = 0, reaches_below: bool = false, }
pub enum BinOp: u8 { BitOr, Nullish, Comma, Other, }
pub enum PropKind: u8 { Init, Shorthand, Spread, Method, Getter, Setter, }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private: Atom, }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId, }
pub struct MemberKeyResult {
    object: ExprId = NONE_ID,
    key: MemberKey = MemberKey{ Name: NONE_ID },
}
pub struct IdList { start: u32 = 0, len: u32 = 0, }
pub struct BinaryInfo { op: BinOp = .Other, left: ExprId = NONE_ID, right: ExprId = NONE_ID, }
pub struct AssignInfo { has_op: bool = false, value: ExprId = NONE_ID, }
pub union(enum) ExprKind {
    Ident: Atom, String: Atom,
    Number,
    Object: IdList, Array: IdList, Call: CallId, New: CallId, Fn: FnId,
    Class,
    Spread: ExprId, Binary: BinaryInfo, Assign: AssignInfo,
    Other,
}
pub union(enum) StmtKind { Return: ExprId, ExportDefault: ExprId, Other, }
pub union(enum) PatKind { Ident: Atom, Object: IdList, Other, }
pub struct PatPropInfo { is_rest: bool = false, }
pub struct PropInfo {
    kind: PropKind = .Init,
    key: PropKey = PropKey{ Name: NONE_ID },
    value: ExprId = NONE_ID,
}
pub struct MemberInitInfo {
    key: PropKey = PropKey{ Name: NONE_ID },
}
pub struct CallInfo {
    callee: ExprId = NONE_ID,
    args: IdList = IdList{},
}
pub struct ParamInfo { pat: PatId = NONE_ID, default_expr: ExprId = NONE_ID, flags: u16 = 0, }
pub struct FnInfo {
    params: IdList = IdList{},
    flags: u16 = 0,
}
pub struct VarDeclInfo { pat: PatId = NONE_ID, init_expr: ExprId = NONE_ID, }
pub struct ExportSpecInfo { has_module_specifier: bool = false, }
pub union(enum) Constant { Boolean: bool, String: Atom, Number: f64, Undefined, Other, }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown, }
pub enum BindingStability: u8 { Stable, NotInitializedOnce, Unstable, }
pub union(enum) Binding { Symbol: SymbolId, Free, Other, }
pub union(enum) Decl { Var: PatId, Param: PatId, ExportSpec: ExportId, ExportExpr: StmtId, ExportsProperty: ExprId, Other, }
pub union(enum) PatParent { Var: DeclId, Other, }
pub union(enum) Parent { Expr: ExprId, VarInit: DeclId, FnBody: FnId, Stmt: StmtId, Prop: PropId, MemberInit: MemberId, Other, }
pub struct Passes { awaited_imports: bool = false, wrappers: bool = false, variables_assigned_once: bool = false, }
pub struct SymbolInfo {
    name: Atom = NONE_ID, decls: []const Decl = [], exports: []const ExportEntry = [], has_stores: bool = false,
    visible_to_eval: bool = false, stability: BindingStability = .Unstable,
}
pub struct ExportEntry { export_name: Atom = NONE_ID, symbol: SymbolId = NONE_ID, }
pub struct ParamKeyPath { function: FnId = NONE_ID, place: usize = 0, path: []const Atom = [], }
pub struct HolderMembersResult {
    holder: Holder = .Fs,
    members: List<Atom> = List<Atom>{},
    ~init() { _.members.~init(); }
}
pub struct KnownAltsResult {
    found: List<Found> = List<Found>{},
    open_parameters: List<OpenParameter> = List<OpenParameter>{},
    ~init() { _.found.~init(); _.open_parameters.~init(); }
}
pub struct ExecutedOperandEntry { operand: ExprId = NONE_ID, flag: bool = false, }
pub struct ExecutedReadResult {
    operand: ExprId = NONE_ID,
    paths: List<Atom> = List<Atom>{},
    are_all: bool = false,
    ~init() { _.paths.~init(); }
}
pub struct AtomPair { first: Atom = NONE_ID, second: Atom = NONE_ID, }
pub struct ExprPair { first: ExprId = NONE_ID, second: ExprId = NONE_ID, }
pub struct ListReadResult { list: ExprId = NONE_ID, access: PathAccess = .Contents, }
pub type OptExprId = ExprId?;
pub type OptFnId = FnId?;
pub type OptSymbolId = SymbolId?;
pub type OptMemberKey = MemberKeyResult?;
pub type OptParamKeyPath = ParamKeyPath?;
pub type OptIdList = IdList?;
pub type OptFound = Found?;
pub const AtomBytesFn = *const fn (*const void!, Atom) []const u8;
pub const AtomInternFn = *const fn (*const void!, []const u8) Atom;
pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const TypeAssertOpFn = *const fn (*const void!, ExprId) OptExprId;
pub const MemberKeyFn = *const fn (*const void!, ExprId) OptMemberKey;
pub const RuntimePropKeyFn = *const fn (*const void!, PropId) PropKey;
pub const DecisionConstFn = *const fn (*const void!, ExprId) FoldedValue;
pub const FollowSettledFn = *const fn (*const void!, ExprId) ExprId;
pub const IsFreeNameFn = *const fn (*const void!, ExprId, []const Atom) bool;
pub const IsProcessFn = *const fn (*const void!, ExprId, []const Atom) bool;
pub const MayLeadOwnFolderFn = *const fn (*const void!, ExprId) bool;
pub const FindParamKeyPathFn = *const fn (*const void!, ExprId) OptParamKeyPath;
pub const FindArgsWrittenFn = *const fn (*const void!, FnId) OptIdList;
pub const FindOnlyNameFn = *const fn (*const void!, FnId, bool) OptSymbolId;
pub const IsExportedFn = *const fn (*const void!, SymbolId) bool;
pub const IsOnlyReadByMemberFn = *const fn (*const void!, SymbolId, Atom) bool;
pub const FindMembersBelowFn = *const fn (*const void!, ExprId, Passes, *Atom, *[]const Atom) bool;
pub const ParentOfExprFn = *const fn (*const void!, ExprId) Parent;
pub const ParentOfStmtFn = *const fn (*const void!, StmtId) Parent;
pub const InitBindingFn = *const fn (*const void!, PatId) Binding;
pub const ExprBindingFn = *const fn (*const void!, ExprId) Binding;
pub const IsEvalIdentFn = *const fn (*const void!, ExprId) bool;
pub const BindingInitFnFn = *const fn (*const void!, SymbolId) OptFnId;
pub const DeclaredSymbolFn = *const fn (*const void!, PatId) SymbolId;
pub const ExportedBindingFn = *const fn (*const void!, ExportId) Binding;
pub const WrittenExprsFn = *const fn (*const void!, Atom) []const ExprId;
pub const FindAltsFn = *const fn (*const void!, ExprId, Folder) OptFound;
pub const FindKnownAltsFn = *const fn (*const void!, ExprId, *List<Found>, *List<OpenParameter>) void;
pub const FindKnownElemsFn = *const fn (*const void!, ExprId) OptFound;
pub const IsFullyKnownFn = *const fn (*const void!, ExprId) bool;
pub const FindKnownLoadNamesFn = *const fn (*const void!, ExprId, *List<Found>) void;
pub const FindCallerRelAltsFn = *const fn (*const void!, ExprId, ExprId, Atom?) OptFound;
pub const FindExecutedAltsFn = *const fn (*const void!, ExprId, *List<Found>) bool;
pub struct InternerView {
    ctx: *const void!, bytes_fn: AtomBytesFn, intern_fn: AtomInternFn,
    fn bytes(a: Atom): []const u8 { return _.bytes_fn(_.ctx, a); }
    fn intern(s: []const u8): Atom { return _.intern_fn(_.ctx, s); }
}
pub struct HirView {
    ctx: *const void!, exprs: []const ExprKind = [], stmts: []const StmtKind = [], props: []const PropInfo = [],
    calls: []const CallInfo = [], fns: []const FnInfo = [], params: []const ParamInfo = [], pats: []const PatKind = [],
    pat_props: []const PatPropInfo = [], var_decls: []const VarDeclInfo = [], export_specs: []const ExportSpecInfo = [],
    member_inits: []const MemberInitInfo = [], expr_ids: []const ExprId = [], imported_file_changers: []const ImportedFileChanger = [],
    skip_type_assertions_fn: SkipTypeAssertFn, type_assertion_operand_fn: TypeAssertOpFn, member_key_fn: MemberKeyFn,
    runtime_prop_key_fn: RuntimePropKeyFn,
    fn exprKind(id: ExprId): ExprKind { if (id == NONE_ID || id >= _.exprs.len) return ExprKind.Other; return _.exprs[id]; }
    fn stmtKind(id: StmtId): StmtKind { if (id == NONE_ID || id >= _.stmts.len) return StmtKind.Other; return _.stmts[id]; }
    fn patKind(id: PatId): PatKind { if (id == NONE_ID || id >= _.pats.len) return PatKind.Other; return _.pats[id]; }
    fn skipTypeAssertions(id: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, id); }
    fn typeAssertionOperand(id: ExprId): ExprId? { return _.type_assertion_operand_fn(_.ctx, id); }
    fn memberKey(id: ExprId): MemberKeyResult? { return _.member_key_fn(_.ctx, id); }
    fn runtimePropertyKey(id: PropId): PropKey { return _.runtime_prop_key_fn(_.ctx, id); }
    fn idsSlice(list: IdList): []const ExprId {
        const start: usize = list.start;
        const end: usize = start + list.len;
        if (end > _.expr_ids.len) { let empty: [0]ExprId = undefined; return empty[0..0]; }
        return _.expr_ids[start..end];
    }
    fn idAt(list: IdList, index: usize): ExprId { const sl = _.idsSlice(list); if (index >= sl.len) return NONE_ID; return sl[index]; }
    fn nthId(list: IdList, index: usize): ExprId? { const sl = _.idsSlice(list); if (index >= sl.len) return null; return sl[index]; }
}
pub struct BoundView {
    ctx: *const void!, file_symbol: SymbolId = 0, symbols: []const SymbolInfo = [], pat_parent: []const PatParent = [],
    prop_owner: []const ExprId = [], parent_of_expr_fn: ParentOfExprFn, parent_of_stmt_fn: ParentOfStmtFn,
    init_binding_fn: InitBindingFn, expr_binding_fn: ExprBindingFn, is_eval_ident_fn: IsEvalIdentFn,
    binding_init_fn_fn: BindingInitFnFn, declared_symbol_fn: DeclaredSymbolFn, exported_binding_fn: ExportedBindingFn,
    fn symbol(id: SymbolId): SymbolInfo {
        if (id >= _.symbols.len) return SymbolInfo{};
        return _.symbols[id];
    }
    fn parentOfExpr(id: ExprId): Parent { return _.parent_of_expr_fn(_.ctx, id); }
    fn parentOfStmt(id: StmtId): Parent { return _.parent_of_stmt_fn(_.ctx, id); }
    fn initializedBinding(pat: PatId): Binding { return _.init_binding_fn(_.ctx, pat); }
    fn binding(expr: ExprId): Binding { return _.expr_binding_fn(_.ctx, expr); }
    fn isEvaluatedIdent(expr: ExprId): bool { return _.is_eval_ident_fn(_.ctx, expr); }
    fn bindingInitializerFn(sym: SymbolId): FnId? { return _.binding_init_fn_fn(_.ctx, sym); }
    fn declaredSymbol(pat: PatId): SymbolId { return _.declared_symbol_fn(_.ctx, pat); }
    fn exportedBinding(spec: ExportId): Binding { return _.exported_binding_fn(_.ctx, spec); }
}
pub struct ScanInputs {
    ctx: *const void!, hir: HirView, bound: BoundView, atoms: InternerView, decision_const_fn: DecisionConstFn,
    follow_settled_fn: FollowSettledFn, is_free_name_fn: IsFreeNameFn, is_process_fn: IsProcessFn,
    may_lead_own_folder_fn: MayLeadOwnFolderFn, find_param_key_path_fn: FindParamKeyPathFn, find_args_written_fn: FindArgsWrittenFn,
    find_only_name_fn: FindOnlyNameFn, is_exported_fn: IsExportedFn, is_only_read_by_member_fn: IsOnlyReadByMemberFn,
    find_members_below_fn: FindMembersBelowFn, written_exprs_fn: WrittenExprsFn, find_alts_fn: FindAltsFn,
    find_known_alts_fn: FindKnownAltsFn, find_known_elems_fn: FindKnownElemsFn, is_fully_known_fn: IsFullyKnownFn,
    find_known_load_names_fn: FindKnownLoadNamesFn, find_caller_rel_alts_fn: FindCallerRelAltsFn,
    find_executed_alts_fn: FindExecutedAltsFn,
}
pub struct OperandReachPair {
    items: [2]OperandReach = [ OperandReach{}, OperandReach{} ],
    count: usize = 0,
}
fn operandsChangedByFunctionOfFs(name: []const u8): OperandReachPair {
    let out = OperandReachPair{};
    if (bytesEql(name, "writeFile") || bytesEql(name, "writeFileSync") || bytesEql(name, "appendFile") || bytesEql(name, "appendFileSync")
        || bytesEql(name, "truncate") || bytesEql(name, "truncateSync") || bytesEql(name, "unlink") || bytesEql(name, "unlinkSync")
        || bytesEql(name, "createWriteStream"))
    {
        out.items[0] = OperandReach{ place: 0, reach: Reach.File };
        out.count = 1;
    } else if (bytesEql(name, "rm") || bytesEql(name, "rmSync")) {
        out.items[0] = OperandReach{ place: 0, reach: Reach{ BelowIfRecursive: 1 } };
        out.count = 1;
    } else if (bytesEql(name, "copyFile") || bytesEql(name, "copyFileSync") || bytesEql(name, "link") || bytesEql(name, "linkSync")
        || bytesEql(name, "symlink") || bytesEql(name, "symlinkSync"))
    {
        out.items[0] = OperandReach{ place: 1, reach: Reach.File };
        out.count = 1;
    } else if (bytesEql(name, "cp") || bytesEql(name, "cpSync")) {
        out.items[0] = OperandReach{ place: 1, reach: Reach{ BelowIfRecursive: 2 } };
        out.count = 1;
    } else if (bytesEql(name, "rename") || bytesEql(name, "renameSync")) {
        out.items[0] = OperandReach{ place: 0, reach: Reach.Below };
        out.items[1] = OperandReach{ place: 1, reach: Reach.Below };
        out.count = 2;
    }
    return out;
}
/// `new Database(path, { readonly: true })`: any other creates a file that isn't there.
pub fn opensForReadingOnly(inputs: ScanInputs, options: ExprId?): bool {
    if (options == null) return false;
    const opt_id = inputs.hir.skipTypeAssertions(options.?);
    let props_list = IdList{};
    switch (inputs.hir.exprKind(opt_id)) { .Object r => { props_list = r; } else => return false, }
    const start: usize = props_list.start;
    const end: usize = start + props_list.len;
    let i = start;
    while (i < end && i < inputs.hir.props.len) : (i += 1) {
        const prop_id: PropId = @intCast(i);
        switch (inputs.hir.runtimePropertyKey(prop_id)) {
            .Name name => {
                const nb = inputs.atoms.bytes(name);
                if (bytesEql(nb, "readonly") || bytesEql(nb, "readOnly")) {
                    if (c := findConstant(inputs, inputs.hir.props[i].value)) {
                        switch (c) { .Boolean b => { if (b) return true; } else => {} }
                    }
                }
            }
            else => {}
        }
    }
    return false;
}
fn isFsFolderCreator(name: []const u8): bool { return bytesEql(name, "mkdir") || bytesEql(name, "mkdirSync") || bytesEql(name, "mkdtemp") || bytesEql(name, "mkdtempSync"); }
fn isMethodOfFileThatChangesIt(name: []const u8): bool { return bytesEql(name, "write") || bytesEql(name, "writer") || bytesEql(name, "delete") || bytesEql(name, "unlink"); }
/// Functions of `node:fs` that read the file at their first argument, or query whether it exists.
fn isFsReadFunction(name: []const u8): bool {
    return bytesEql(name, "readFile") || bytesEql(name, "readFileSync") || bytesEql(name, "createReadStream") || bytesEql(name, "openAsBlob")
        || bytesEql(name, "exists") || bytesEql(name, "existsSync") || bytesEql(name, "stat") || bytesEql(name, "statSync")
        || bytesEql(name, "lstat") || bytesEql(name, "lstatSync") || bytesEql(name, "access") || bytesEql(name, "accessSync")
        || bytesEql(name, "realpath") || bytesEql(name, "realpathSync");
}
fn accessOfFsFunction(name: []const u8): PathAccess {
    if (bytesEql(name, "exists") || bytesEql(name, "existsSync") || bytesEql(name, "stat") || bytesEql(name, "statSync")
        || bytesEql(name, "lstat") || bytesEql(name, "lstatSync") || bytesEql(name, "access") || bytesEql(name, "accessSync")
        || bytesEql(name, "realpath") || bytesEql(name, "realpathSync"))
    { return .Query; }
    return .Contents;
}
/// Functions of `node:fs` that list the folder at their first argument.
fn isFsListingFunction(name: []const u8): bool { return bytesEql(name, "readdir") || bytesEql(name, "readdirSync") || bytesEql(name, "opendir") || bytesEql(name, "opendirSync"); }
/// Functions of `node:fs` that list what matches a pattern below `options.cwd`.
fn isFsGlobFunction(name: []const u8): bool { return bytesEql(name, "glob") || bytesEql(name, "globSync"); }
/// `new Bun.Glob(pattern).scanSync(folder)`
fn isGlobMethod(name: []const u8): bool { return bytesEql(name, "scan") || bytesEql(name, "scanSync"); }
/// Returns the folder that a glob is scanned in: `folder` itself, or its property `cwd`.
fn findScannedFolder(inputs: ScanInputs, folder: ExprId): ExprId? {
    const skipped = inputs.hir.skipTypeAssertions(folder);
    let props_list = IdList{};
    switch (inputs.hir.exprKind(skipped)) { .Object r => { props_list = r; } else => return skipped, }
    let last_cwd: ExprId? = null;
    const start: usize = props_list.start;
    const end: usize = start + props_list.len;
    let i = start;
    while (i < end && i < inputs.hir.props.len) : (i += 1) {
        const prop_id: PropId = @intCast(i);
        switch (inputs.hir.runtimePropertyKey(prop_id)) {
            .Name name => {
                if (bytesEql(inputs.atoms.bytes(name), "cwd")) { last_cwd = inputs.hir.props[i].value; }
            }
            else => {}
        }
    }
    return last_cwd;
}
fn isGlob(inputs: ScanInputs, object: ExprId): bool {
    const settled = inputs.follow_settled_fn(inputs.ctx, inputs.hir.skipTypeAssertions(object));
    let call_id: CallId = NONE_ID;
    switch (inputs.hir.exprKind(inputs.hir.skipTypeAssertions(settled))) { .New c => { call_id = c; } else => return false, }
    if (call_id >= inputs.hir.calls.len) return false;
    const callee = inputs.hir.skipTypeAssertions(inputs.hir.calls[call_id].callee);
    if (found := findFunction(inputs, callee)) { return found.holder == .Bun && bytesEql(inputs.atoms.bytes(found.name), "Glob"); }
    return false;
}
fn isFileReadMethod(name: []const u8): bool {
    return bytesEql(name, "text") || bytesEql(name, "json") || bytesEql(name, "bytes") || bytesEql(name, "arrayBuffer")
        || bytesEql(name, "stream") || bytesEql(name, "exists") || bytesEql(name, "stat");
}
pub fn findConstant(inputs: ScanInputs, e: ExprId): Constant? {
    return switch (inputs.decision_const_fn(inputs.ctx, e)) { .Constant c => c, .ConstantOutsideDeadZone c => c, .Unknown => null, };
}
pub struct HolderName { holder: Holder = .Fs, name: Atom = NONE_ID, }
fn findFunction(inputs: ScanInputs, callee: ExprId): HolderName? {
    if (f := findFunctionNamed(inputs, callee)) return f;
    if (bound_fn := findFunctionBound(inputs, callee)) { if (f := findFunctionNamed(inputs, bound_fn)) return f; }
    return findFunctionPassed(inputs, callee);
}
pub union(enum) Given { Nothing, Function: HolderName, Another, Unknown, }
pub struct FunctionsOfParameter { given: Given = Given.Unknown, default_fn: HolderName? = null, }
/// `read` in `(read => read(path))(fs.readFileSync)` and `(read = fs.readFileSync) => read(path)`.
fn findFunctionPassed(inputs: ScanInputs, callee: ExprId): HolderName? {
    const fop = findFunctionsOfParameter(inputs, callee);
    if (fop == null) return null;
    const info = fop.?;
    switch (info.given) {
        .Function f => return f,
        .Nothing => return info.default_fn,
        .Unknown => {
            if (d := info.default_fn) { if (readsOperand(d.holder, inputs.atoms.bytes(d.name))) return d; }
            return null;
        }
        .Another => {
            if (d := info.default_fn) { if (readsOperand(d.holder, inputs.atoms.bytes(d.name))) return d; }
            return null;
        }
    }
}
fn findWritingDefault(inputs: ScanInputs, callee: ExprId): HolderName? {
    const fop = findFunctionsOfParameter(inputs, callee);
    if (fop == null) return null;
    const info = fop.?;
    switch (info.given) { .Unknown => { if (d := info.default_fn) { if (!readsOperand(d.holder, inputs.atoms.bytes(d.name))) return d; } return null; }
        else => return null,
    }
}
fn hasSpreadBefore(hir: HirView, args: IdList, limit: usize): bool {
    const sl = hir.idsSlice(args);
    const n = if (limit < sl.len) limit else sl.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        switch (hir.exprKind(sl[i])) { .Spread => return true, else => {} }
    }
    return false;
}
fn isUndefinedExpr(inputs: ScanInputs, id: ExprId): bool {
    const written = inputs.hir.skipTypeAssertions(id);
    if (c := findConstant(inputs, written)) {
        switch (c) { .Undefined => return true, else => {} }
    }
    const undef_names: [1]Atom = [ KNOWN_UNDEFINED ];
    return inputs.is_free_name_fn(inputs.ctx, written, undef_names[0..1]);
}
fn findFunctionsOfParameter(inputs: ScanInputs, callee: ExprId): FunctionsOfParameter? {
    switch (inputs.hir.exprKind(callee)) { .Ident => {} else => return null, }
    const kp = inputs.find_param_key_path_fn(inputs.ctx, callee);
    if (kp == null) return null;
    const key_path = kp.?;
    if (key_path.path.len > 0) return null;
    if (key_path.function >= inputs.hir.fns.len) return null;
    const fn_info = inputs.hir.fns[key_path.function];
    if (key_path.place >= fn_info.params.len) return null;
    const param_idx: usize = fn_info.params.start + key_path.place;
    if (param_idx >= inputs.hir.params.len) return null;
    const param_info = inputs.hir.params[param_idx];
    let passed: IdList? = inputs.find_args_written_fn(inputs.ctx, key_path.function);
    if (p := passed) {
        if (hasSpreadBefore(inputs.hir, p, key_path.place + 1)) { passed = null; }
    }
    let given: Given = .Unknown;
    if (p := passed) {
        const arg = inputs.hir.nthId(p, key_path.place);
        if (arg == null) {
            given = .Nothing;
        } else if (isUndefinedExpr(inputs, arg.?)) {
            given = .Nothing;
        } else {
            const arg_skipped = inputs.hir.skipTypeAssertions(arg.?);
            if (named := findFunctionNamed(inputs, arg_skipped)) {
                given = Given{ Function: named };
            } else {
                given = switch (inputs.hir.exprKind(arg_skipped)) { .Fn => .Another, .Class => .Another, else => .Unknown, };
            }
        }
    }
    let default_fn: HolderName? = null;
    if (param_info.default_expr != NONE_ID) { default_fn = findFunctionNamed(inputs, inputs.hir.skipTypeAssertions(param_info.default_expr)); }
    return FunctionsOfParameter{ given: given, default_fn: default_fn };
}
fn readsOperand(holder: Holder, name: []const u8): bool {
    if (holder == .Bun) return !bytesEql(name, "write");
    const changed = operandsChangedByFunctionOfFs(name);
    let i: usize = 0;
    while (i < changed.count) : (i += 1) { if (changed.items[i].place == 0) return false; }
    return true;
}
/// `fs.readFileSync` in `const read = fs.readFileSync.bind(fs)`.
fn findFunctionBound(inputs: ScanInputs, callee: ExprId): ExprId? {
    const made = inputs.follow_settled_fn(inputs.ctx, callee);
    let call_id: CallId = NONE_ID;
    switch (inputs.hir.exprKind(inputs.hir.skipTypeAssertions(made))) { .Call c => { call_id = c; } else => return null, }
    if (call_id >= inputs.hir.calls.len) return null;
    const call = inputs.hir.calls[call_id];
    if (call.args.len != 1) return null;
    if (mk := inputs.hir.memberKey(inputs.hir.skipTypeAssertions(call.callee))) {
        switch (mk.key) { .Name name => { if (bytesEql(inputs.atoms.bytes(name), "bind")) { return inputs.hir.skipTypeAssertions(mk.object); } }
            else => {}
        }
    }
    return null;
}
fn findFunctionNamed(inputs: ScanInputs, callee: ExprId): HolderName? {
    if (mk := inputs.hir.memberKey(callee)) {
        switch (mk.key) {
            .Name name => {
                const obj = inputs.follow_settled_fn(inputs.ctx, inputs.hir.skipTypeAssertions(mk.object));
                const bun_names: [1]Atom = [ inputs.atoms.intern("Bun") ];
                if (inputs.is_free_name_fn(inputs.ctx, obj, bun_names[0..1])) {
                    return HolderName{ holder: .Bun, name: name };
                }
            }
            else => {}
        }
    }
    let found = findMembersBelowHolder(inputs, callee);
    if (found == null) return null;
    const hm = found.?;
    let members = hm.members.slice();
    if (members.len > 1 && members[members.len - 1] == KNOWN_DEFAULT) { members = members[0..(members.len - 1)]; }
    if (members.len == 1) {
        return HolderName{ holder: hm.holder, name: members[0] };
    }
    if (hm.holder == .Fs && members.len == 2 && bytesEql(inputs.atoms.bytes(members[1]), "promises")) {
        return HolderName{ holder: .FsPromises, name: members[0] };
    }
    return null;
}
fn holderOfModule(inputs: ScanInputs, specifier: Atom): Holder? {
    const b = inputs.atoms.bytes(specifier);
    if (bytesEql(b, "fs") || bytesEql(b, "node:fs")) return .Fs;
    if (bytesEql(b, "fs/promises") || bytesEql(b, "node:fs/promises")) return .FsPromises;
    if (bytesEql(b, "bun")) return .Bun;
    return null;
}
fn findMembersBelowHolder(inputs: ScanInputs, e: ExprId): HolderMembersResult? {
    let mod_spec: Atom = NONE_ID;
    let raw_members: []const Atom = [];
    const passes = Passes{ awaited_imports: true, wrappers: true, variables_assigned_once: false, };
    if (!inputs.find_members_below_fn(inputs.ctx, e, passes, *mod_spec, *raw_members)) { return null; }
    const h = holderOfModule(inputs, mod_spec);
    if (h == null) return null;
    let list = List<Atom>{};
    for (m of raw_members) { list.push(m); }
    return HolderMembersResult{ holder: h.?, members: move list };
}
fn containsSlice(haystack: []const []const u8, needle: []const u8): bool {
    for (item of haystack) { if (bytesEql(item, needle)) return true; }
    return false;
}
pub fn isBunFunction(inputs: ScanInputs, callee: ExprId, names: []const []const u8): bool {
    if (f := findFunction(inputs, callee)) { return f.holder == .Bun && containsSlice(names, inputs.atoms.bytes(f.name)); }
    return false;
}
pub fn isFsFunction(inputs: ScanInputs, callee: ExprId, names: []const []const u8): bool {
    if (f := findFunction(inputs, callee)) { return (f.holder == .Fs || f.holder == .FsPromises) && containsSlice(names, inputs.atoms.bytes(f.name)); }
    return false;
}
/// `process.chdir`
pub fn isProcessFunction(inputs: ScanInputs, callee: ExprId, function: []const u8): bool {
    const settled = inputs.follow_settled_fn(inputs.ctx, inputs.hir.skipTypeAssertions(callee));
    if (mk := inputs.hir.memberKey(settled)) {
        switch (mk.key) {
            .Name name => {
                const globals: [2]Atom = [ KNOWN_GLOBAL_THIS, KNOWN_GLOBAL ];
                return bytesEql(inputs.atoms.bytes(name), function) && inputs.is_process_fn(inputs.ctx, mk.object, globals[0..2]);
            }
            else => {}
        }
    }
    let mod_spec: Atom = NONE_ID;
    let raw_members: []const Atom = [];
    if (!inputs.find_members_below_fn(inputs.ctx, settled, Passes{}, *mod_spec, *raw_members)) { return false; }
    const spec_bytes = inputs.atoms.bytes(mod_spec);
    if (!bytesEql(spec_bytes, "process") && !bytesEql(spec_bytes, "node:process")) return false;
    return raw_members.len == 1 && bytesEql(inputs.atoms.bytes(raw_members[0]), function);
}
/// `fetch(new URL("./a.wasm", import.meta.url))`, `process.loadEnvFile(path.join(__dirname, "a.env"))`
fn readsOwnFile(inputs: ScanInputs, callee: ExprId, path: ExprId?): bool {
    const globals: [2]Atom = [ KNOWN_GLOBAL_THIS, KNOWN_GLOBAL ];
    let is_reader = false;
    if (mk := inputs.hir.memberKey(callee)) {
        switch (mk.key) {
            .Name name => {
                const nb = inputs.atoms.bytes(name);
                if (bytesEql(nb, "loadEnvFile")) {
                    is_reader = inputs.is_process_fn(inputs.ctx, mk.object, globals[0..2]);
                } else if (bytesEql(nb, "fetch")) {
                    const obj = inputs.follow_settled_fn(inputs.ctx, inputs.hir.skipTypeAssertions(mk.object));
                    const fetch_arr: [1][]const u8 = [ "fetch" ];
                    is_reader = inputs.is_free_name_fn(inputs.ctx, obj, globals[0..2]) || isBunFunction(inputs, callee, fetch_arr[0..1]);
                }
            }
            else => {}
        }
    } else {
        switch (inputs.hir.exprKind(callee)) {
            .Ident name => { const one_name: [1]Atom = [ name ]; is_reader = bytesEql(inputs.atoms.bytes(name), "fetch") && inputs.is_free_name_fn(inputs.ctx, callee, one_name[0..1]); }
            else => {}
        }
    }
    if (!is_reader) return false;
    if (p := path) return inputs.may_lead_own_folder_fn(inputs.ctx, p);
    return false;
}
/// `Bun.resolveSync("./a.txt", import.meta.dir)`: the name and the folder that it is resolved from.
pub fn findNameResolvedAtRunTime(inputs: ScanInputs, callee: ExprId, args: IdList): ExprPair? {
    if (args.len != 2 || hasSpreadBefore(inputs.hir, args, 2)) return null;
    const folder = inputs.hir.idAt(args, 1);
    const resolve_names: [2][]const u8 = [ "resolveSync", "resolve" ];
    if (inputs.may_lead_own_folder_fn(inputs.ctx, folder) && isBunFunction(inputs, inputs.hir.skipTypeAssertions(callee), resolve_names[0..2]))
    {
        return ExprPair{ first: inputs.hir.idAt(args, 0), second: folder };
    }
    return null;
}
fn findFunctionsOfOtherFilesCalled(inputs: ScanInputs, callee: ExprId): List<ImportedFileChanger> {
    let out = List<ImportedFileChanger>{};
    const known = inputs.hir.imported_file_changers;
    if (known.len == 0) return out;
    let mod_spec: Atom = NONE_ID;
    let raw_members: []const Atom = [];
    const passes = Passes{ awaited_imports: true, wrappers: false, variables_assigned_once: false, };
    if (!inputs.find_members_below_fn(inputs.ctx, callee, passes, *mod_spec, *raw_members)) { return out; }
    let export_name: Atom = NONE_ID;
    if (raw_members.len == 0) {
        export_name = KNOWN_DEFAULT;
    } else if (raw_members.len == 1) {
        export_name = raw_members[0];
    } else { return out; }
    for (item of known) {
        if (item.specifier == mod_spec && item.export_name == export_name) { out.push(item); }
    }
    return out;
}
fn findPathOfFileObject(inputs: ScanInputs, file: ExprId): ExprId? {
    const settled = inputs.follow_settled_fn(inputs.ctx, inputs.hir.skipTypeAssertions(file));
    let call_id: CallId = NONE_ID;
    switch (inputs.hir.exprKind(settled)) { .Call c => { call_id = c; } else => return null, }
    if (call_id >= inputs.hir.calls.len) return null;
    const call = inputs.hir.calls[call_id];
    const callee = inputs.hir.skipTypeAssertions(call.callee);
    if (f := findFunction(inputs, callee)) {
        if (f.holder == .Bun && bytesEql(inputs.atoms.bytes(f.name), "file")) { return inputs.hir.nthId(call.args, 0); }
    }
    return null;
}
fn opensForWriting(inputs: ScanInputs, flags: ExprId?): bool {
    if (flags == null) return false;
    if (c := findConstant(inputs, flags.?)) {
        switch (c) { .String s => return indexOfAnyByte(inputs.atoms.bytes(s), "wa+") != null, else => return false, }
    }
    return false;
}
fn opensForReading(inputs: ScanInputs, flags: ExprId?): bool {
    if (flags == null) return true;
    if (c := findConstant(inputs, flags.?)) {
        switch (c) { .String s => return indexOfAnyByte(inputs.atoms.bytes(s), "wa+") == null, else => return false, }
    }
    return hasOnlyFlags(inputs, flags.?, isReadOnlyFlag);
}
/// An embedded file is never writable, so `--asset` cannot satisfy `fs.access(path, W_OK)`.
fn checksReadAccess(inputs: ScanInputs, mode: ExprId?): bool {
    if (mode == null) return true;
    const skipped = inputs.hir.skipTypeAssertions(mode.?);
    switch (inputs.hir.exprKind(skipped)) { .Fn => return true, else => {} }
    if (c := findConstant(inputs, skipped)) {
        return switch (c) { .Undefined => true, else => false, };
    }
    return hasOnlyFlags(inputs, skipped, isReadAccessFlag);
}
fn isReadAccessFlag(name: []const u8): bool { return bytesEql(name, "F_OK") || bytesEql(name, "R_OK"); }
fn isReadOnlyFlag(name: []const u8): bool {
    return bytesEql(name, "O_RDONLY") || bytesEql(name, "O_NONBLOCK") || bytesEql(name, "O_NOFOLLOW") || bytesEql(name, "O_NOATIME")
        || bytesEql(name, "O_NOCTTY") || bytesEql(name, "O_SYMLINK") || bytesEql(name, "O_DIRECT") || bytesEql(name, "O_SYNC")
        || bytesEql(name, "O_DSYNC");
}
pub const FlagAllowedFn = *const fn ([]const u8) bool;
/// `fs.constants.O_RDONLY | (fs.constants.O_NONBLOCK ?? 0)`
fn hasOnlyFlags(inputs: ScanInputs, flags: ExprId, is_allowed: FlagAllowedFn): bool {
    let parts = List<ExprId>{};
    parts.push(flags);
    while (part := parts.pop()) {
        const skipped = inputs.hir.skipTypeAssertions(part);
        switch (inputs.hir.exprKind(skipped)) {
            .Binary bin => {
                if (bin.op == .BitOr) { parts.push(bin.left); parts.push(bin.right); continue; }
                if (bin.op == .Nullish) {
                    let is_zero = false;
                    if (c := findConstant(inputs, bin.right)) {
                        switch (c) { .Number n => { is_zero = n == 0.0; } else => {} }
                    }
                    if (is_zero) { parts.push(bin.left); continue; }
                }
                return false;
            }
            else => {
                let hm_opt = findMembersBelowHolder(inputs, skipped);
                if (hm_opt == null) return false;
                const hm = hm_opt.?;
                if (hm.holder != .Fs && hm.holder != .FsPromises) return false;
                const mems = hm.members.slice();
                if (mems.len != 2) return false;
                if (!bytesEql(inputs.atoms.bytes(mems[1]), "constants") || !is_allowed(inputs.atoms.bytes(mems[0])))
                { return false; }
            }
        }
    }
    return true;
}
fn maySayRecursive(inputs: ScanInputs, options: ExprId): bool {
    const skipped = inputs.hir.skipTypeAssertions(options);
    let props_list = IdList{};
    switch (inputs.hir.exprKind(skipped)) {
        .Object r => { props_list = r; }
        .Fn => return false,
        else => {
            if (c := findConstant(inputs, skipped)) {
                return switch (c) { .Undefined => false, else => true, };
            }
            return true;
        }
    }
    let says_so = false;
    const start: usize = props_list.start;
    const end: usize = start + props_list.len;
    let i = start;
    while (i < end && i < inputs.hir.props.len) : (i += 1) {
        const prop = inputs.hir.props[i];
        switch (prop.key) {
            .Name name => {
                if (!bytesEql(inputs.atoms.bytes(name), "recursive")) continue;
                if (prop.kind == .Init) {
                    let is_false_or_undef = false;
                    if (c := findConstant(inputs, prop.value)) {
                        switch (c) { .Boolean b => { is_false_or_undef = !b; } .Undefined => { is_false_or_undef = true; } else => {} }
                    }
                    says_so = !is_false_or_undef;
                } else { return true; }
            }
            else => return true,
        }
    }
    return says_so;
}
fn valueOfVariable(hir: HirView, bound: BoundView, pattern: PatId): ExprId? {
    if (pattern >= bound.pat_parent.len) return null;
    switch (bound.pat_parent[pattern]) {
        .Var decl_id => {
            switch (hir.patKind(pattern)) {
                .Ident => {
                    if (decl_id < hir.var_decls.len && hir.var_decls[decl_id].init_expr != NONE_ID) { return hir.var_decls[decl_id].init_expr; }
                    return null;
                }
                else => return null,
            }
        }
        else => return null,
    }
}
pub fn findValueOfExport(hir: HirView, bound: BoundView, export_sym: SymbolId): ExprId? {
    const sym_info = bound.symbol(export_sym);
    for (declaration of sym_info.decls) {
        switch (declaration) {
            .Var pat => { if (v := valueOfVariable(hir, bound, pat)) return v; }
            .ExportSpec spec_id => {
                if (spec_id < hir.export_specs.len && !hir.export_specs[spec_id].has_module_specifier) {
                    switch (bound.exportedBinding(spec_id)) {
                        .Symbol local => {
                            const local_decls = bound.symbol(local).decls;
                            if (local_decls.len == 1) {
                                switch (local_decls[0]) { .Var pat => { if (v := valueOfVariable(hir, bound, pat)) return v; } else => {} }
                            }
                        }
                        else => {}
                    }
                }
            }
            .ExportExpr stmt => {
                switch (hir.stmtKind(stmt)) { .ExportDefault val => return val, else => {} }
            }
            .ExportsProperty assign_expr => {
                switch (hir.exprKind(assign_expr)) { .Assign info => { if (!info.has_op) return info.value; } else => {} }
            }
            else => {}
        }
    }
    return null;
}
pub struct ModuleRelativeReads {
    paths: List<Atom> = List<Atom>{},
    /// The start and the end of each path that is not known in between.
    patterns: List<AtomPair> = List<AtomPair>{},
    /// The paths that start at the working directory.
    below_working_folder: List<Atom> = List<Atom>{},
    /// The parameters in between that no visible call provides.
    open_parameters: List<OpenParameter> = List<OpenParameter>{},
    ~init() { _.paths.~init(); _.patterns.~init(); _.below_working_folder.~init(); _.open_parameters.~init(); }
}
pub union(enum) FoundPath { Written: Atom, FromOwnDirectory: Atom, }
pub struct OneFound { text: Atom = NONE_ID, form: FoundForm = FoundForm.Written, }
enum MentionCheckKind: u8 { DirectWrite, CallResultWrite, PropertyWrite, }
fn sortAndDedupAtoms(list: *List<Atom>, atoms: InternerView) {
    let sl = list.sliceMut();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const cur = sl[i];
        const cur_bytes = atoms.bytes(cur);
        let j = i;
        while (j > 0 && bytesCmp(atoms.bytes(sl[j - 1]), cur_bytes) > 0) { sl[j] = sl[j - 1]; j -= 1; }
        sl[j] = cur;
    }
    if (sl.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < sl.len) : (r += 1) {
        if (sl[r] != sl[w - 1]) { sl[w] = sl[r]; w += 1; }
    }
    list.truncate(w);
}
fn sortAndDedupAtomPairs(list: *List<AtomPair>, atoms: InternerView) {
    let sl = list.sliceMut();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const cur = sl[i];
        const cur0 = atoms.bytes(cur.first);
        const cur1 = atoms.bytes(cur.second);
        let j = i;
        while (j > 0) {
            const c0 = bytesCmp(atoms.bytes(sl[j - 1].first), cur0);
            const gt = if (c0 != 0) c0 > 0 else bytesCmp(atoms.bytes(sl[j - 1].second), cur1) > 0;
            if (!gt) break;
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = cur;
    }
    if (sl.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < sl.len) : (r += 1) {
        if (sl[r].first != sl[w - 1].first || sl[r].second != sl[w - 1].second) { sl[w] = sl[r]; w += 1; }
    }
    list.truncate(w);
}
pub struct TextsOfFile {
    inputs: ScanInputs,
    own_path_queries: List<AtomPair> = List<AtomPair>{},
    ~init() { _.own_path_queries.~init(); }
    static fn init(inputs: ScanInputs): TextsOfFile {
        return TextsOfFile{ inputs: inputs };
    }
    fn takeOwnPathQueries(*_): List<AtomPair> {
        let out = List<AtomPair>{};
        for (q of _.own_path_queries.slice()) { out.push(q); }
        _.own_path_queries.clear();
        return out;
    }
    fn findOne(value: ExprId): OneFound? {
        const found_opt = _.inputs.find_alts_fn(_.inputs.ctx, value, .OfFile);
        if (found_opt == null) return null;
        const found = found_opt.?;
        if (found.is_from_data_file || found.alternatives.len != 1) return null;
        return switch (found.alternatives[0]) { .Constant text => OneFound{ text: text, form: found.form }, else => null, };
    }
    fn isWrittenFromFolder(text: Atom): bool { const b = _.inputs.atoms.bytes(text); return bytesHasPrefix(b, "./") || bytesHasPrefix(b, "../"); }
    fn findPath(value: ExprId): FoundPath? {
        const one_opt = _.findOne(value);
        if (one_opt == null) return null;
        const one = one_opt.?;
        return switch (one.form) {
            .Written => FoundPath{ Written: one.text },
            .FromOwnDirectory => FoundPath{ FromOwnDirectory: one.text },
            .Resolved rf => switch (rf) {
                .Path => if (_.isWrittenFromFolder(one.text)) FoundPath{ FromOwnDirectory: one.text } else null,
                .Url => null,
                .UrlObject => null,
            },
        };
    }
    /// `text` is one of `found`, or the start of one.
    fn startsAtOwnFolder(found: Found, text: Atom): bool {
        if (found.is_from_data_file) return false;
        return switch (found.form) {
            .FromOwnDirectory => true,
            .Resolved rf => switch (rf) { .Path => _.isWrittenFromFolder(text), .UrlObject => _.isWrittenFromFolder(text), .Url => false, },
            .Written => false,
        };
    }
    fn appendModuleRelativePaths(found: Found, out: *List<Atom>) {
        for (alt of found.alternatives) {
            switch (alt) { .Constant text => { if (_.startsAtOwnFolder(found, text)) out.push(text); } else => {} }
        }
    }
    /// `value` is a path argument of `node:fs`: a string or a `URL`.
    fn findModuleRelativeReads(value: ExprId): ModuleRelativeReads {
        let found_list = List<Found>{};
        let open_parameters = List<OpenParameter>{};
        _.inputs.find_known_alts_fn(_.inputs.ctx, value, *found_list, *open_parameters);
        let paths = List<Atom>{};
        let patterns = List<AtomPair>{};
        let below_working = List<Atom>{};
        for (found of found_list.slice()) {
            _.appendModuleRelativePaths(found, *paths);
            if (found.form.isWritten()) {
                for (alt of found.alternatives) {
                    switch (alt) { .Constant text => { if (isRelativePath(_.inputs.atoms.bytes(text))) { below_working.push(text); } }
                        else => {}
                    }
                }
            }
            for (alt of found.alternatives) {
                switch (alt) {
                    .Pattern pat => {
                        if (_.startsAtOwnFolder(found, pat.prefix)) {
                            patterns.push(AtomPair{ first: pat.prefix, second: pat.suffix });
                        }
                    }
                    else => {}
                }
            }
        }
        sortAndDedupAtoms(*paths, _.inputs.atoms);
        sortAndDedupAtomPairs(*patterns, _.inputs.atoms);
        sortAndDedupAtoms(*below_working, _.inputs.atoms);
        return ModuleRelativeReads{ paths: move paths, patterns: move patterns, below_working_folder: move below_working, open_parameters: move open_parameters, };
    }
    /// What the reads at `operands` read, for those of which the statements of the file tell, and whether they read nothing else.
    fn findExecutedReads(operands: []const ExecutedOperandEntry): List<ExecutedReadResult> {
        let out = List<ExecutedReadResult>{};
        for (op_ent of operands) {
            let found_list = List<Found>{};
            const are_all = _.inputs.find_executed_alts_fn(_.inputs.ctx, op_ent.operand, *found_list);
            let paths = List<Atom>{};
            for (found of found_list.slice()) { _.appendModuleRelativePaths(found, *paths); }
            sortAndDedupAtoms(*paths, _.inputs.atoms);
            out.push(ExecutedReadResult{ operand: op_ent.operand, paths: move paths, are_all: are_all, });
        }
        return out;
    }
    /// The paths that `value` can be, without the module's own folder.
    fn findFilesNamed(value: ExprId): List<Atom> {
        let reads = _.findModuleRelativeReads(value);
        let filtered = List<Atom>{};
        for (p of reads.paths.slice()) {
            if (!bytesEql(_.inputs.atoms.bytes(p), ".")) { filtered.push(p); }
        }
        return filtered;
    }
    fn findModuleRelativeElements(list_expr: ExprId): List<Atom> {
        let out = List<Atom>{};
        if (found := _.inputs.find_known_elems_fn(_.inputs.ctx, list_expr)) { _.appendModuleRelativePaths(found, *out); }
        return out;
    }
    /// Whether all that the program can do with the file object `made` is to write the whole file.
    fn isWrittenAlone(made: ExprId): bool {
        let seen = List<SymbolId>{};
        return _.areAllUsesWrites(made, *seen);
    }
    /// `seen`: the names whose mentions are looked at already.
    fn areAllUsesWrites(value: ExprId, seen: *List<SymbolId>): bool {
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        const atoms = _.inputs.atoms;
        const parent = bound.parentOfExpr(value);
        switch (parent) {
            .Expr above => {
                if (hir.typeAssertionOperand(above) != null) { return _.areAllUsesWrites(above, seen); }
                if (mk := hir.memberKey(above)) {
                    switch (mk.key) {
                        .Name method => {
                            const mb = atoms.bytes(method);
                            const writes = bytesEql(mb, "write") || bytesEql(mb, "delete") || bytesEql(mb, "unlink");
                            return mk.object == value && writes && _.isCallee(above);
                        }
                        else => {}
                    }
                }
                let call_id: CallId = NONE_ID;
                switch (hir.exprKind(above)) { .Call c => { call_id = c; } else => return false, }
                if (call_id >= hir.calls.len) return false;
                const call = hir.calls[call_id];
                const arg_slice = hir.idsSlice(call.args);
                let place: usize? = null;
                let idx: usize = 0;
                while (idx < arg_slice.len) : (idx += 1) {
                    if (arg_slice[idx] == value) { place = idx; break; }
                }
                if (place == null) return false;
                if (hasSpreadBefore(hir, call.args, place.?)) return false;
                if (f := findFunction(_.inputs, call.callee)) { return f.holder == .Bun && bytesEql(atoms.bytes(f.name), "write") && place.? == 0; }
                if (param := _.findParameter(call.callee, place.?)) { return _.isEveryMention(param, seen, .DirectWrite, NONE_ID); }
                return false;
            }
            .VarInit decl_id => {
                if (decl_id >= hir.var_decls.len) return false;
                const pattern = hir.var_decls[decl_id].pat;
                switch (bound.initializedBinding(pattern)) {
                    .Symbol sym => {
                        return switch (hir.patKind(pattern)) { .Ident => _.isEveryMention(sym, seen, .DirectWrite, NONE_ID), else => false, };
                    }
                    else => return false,
                }
            }
            .FnBody => {
                if (func := _.findReturningFunction(parent)) {
                    if (sym := _.findOnlyName(func)) { return _.isEveryMention(sym, seen, .CallResultWrite, NONE_ID); }
                }
                return false;
            }
            .Stmt => {
                if (func := _.findReturningFunction(parent)) {
                    if (sym := _.findOnlyName(func)) { return _.isEveryMention(sym, seen, .CallResultWrite, NONE_ID); }
                }
                return false;
            }
            .Prop property => return _.isPropertyWrittenAlone(property, seen),
            .MemberInit member => {
                if (member >= hir.member_inits.len) return false;
                let priv_name: Atom = NONE_ID;
                switch (hir.member_inits[member].key) { .Private n => { priv_name = n; } else => return false, }
                // Another class may have a field of the same name, and `eval()` reaches each of them.
                let i: usize = 0;
                while (i < hir.exprs.len) : (i += 1) {
                    const eid: ExprId = @intCast(i);
                    switch (hir.exprs[i]) {
                        .Ident n => { if (n == KNOWN_EVAL) return false; }
                        else => {
                            if (mk := hir.memberKey(eid)) {
                                switch (mk.key) { .PrivateName pn => { if (pn == priv_name && !_.areAllUsesWrites(eid, seen)) { return false; } }
                                    else => {}
                                }
                            }
                        }
                    }
                }
                return true;
            }
            else => return false,
        }
    }
    /// `{ log: Bun.file(path) }`, held by a name that is only asked for its properties.
    fn isPropertyWrittenAlone(property: PropId, seen: *List<SymbolId>): bool {
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        if (property >= bound.prop_owner.len || property >= hir.props.len) return false;
        const literal = bound.prop_owner[property];
        let key_atom: Atom = NONE_ID;
        switch (hir.props[property].key) { .Name k => { key_atom = k; } else => return false, }
        let props_list = IdList{};
        switch (hir.exprKind(literal)) { .Object r => { props_list = r; } else => return false, }
        // A method or a getter has the object as `this`.
        const start: usize = props_list.start;
        const end: usize = start + props_list.len;
        let i = start;
        while (i < end && i < hir.props.len) : (i += 1) {
            const p = hir.props[i];
            if (p.kind != .Init && p.kind != .Shorthand) return false;
            switch (p.key) { .Name k => { if (k == KNOWN_PROTO) return false; } else => return false, }
        }
        let decl_id: DeclId = NONE_ID;
        switch (bound.parentOfExpr(literal)) { .VarInit d => { decl_id = d; } else => return false, }
        if (decl_id >= hir.var_decls.len) return false;
        const pattern = hir.var_decls[decl_id].pat;
        switch (hir.patKind(pattern)) { .Ident => {} else => return false, }
        switch (bound.initializedBinding(pattern)) { .Symbol sym => return _.isEveryMention(sym, seen, .PropertyWrite, key_atom), else => return false, }
    }
    /// Whether all that mentions `name` is known, and the write predicate holds for each of them.
    fn isEveryMention(name: SymbolId, seen: *List<SymbolId>, mode: MentionCheckKind, prop_key: Atom): bool {
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        for (s of seen.slice()) { if (s == name) return true; }
        seen.push(name);
        const sym_info = bound.symbol(name);
        const is_settled = (sym_info.stability == .Stable || sym_info.stability == .NotInitializedOnce) && !sym_info.has_stores;
        if (!is_settled || sym_info.visible_to_eval || _.inputs.is_exported_fn(_.inputs.ctx, name)) { return false; }
        const mentions = _.inputs.written_exprs_fn(_.inputs.ctx, sym_info.name);
        for (mention of mentions) {
            let matches_sym = false;
            switch (bound.binding(mention)) { .Symbol s => { matches_sym = s == name; } else => {} }
            if (!matches_sym || !bound.isEvaluatedIdent(mention)) continue;
            if (mode == .DirectWrite) {
                if (!_.areAllUsesWrites(mention, seen)) return false;
            } else if (mode == .CallResultWrite) {
                const call_opt = _.findCallOf(mention);
                if (call_opt == null || !_.areAllUsesWrites(call_opt.?, seen)) return false;
            } else {
                switch (bound.parentOfExpr(mention)) {
                    .Expr member => {
                        if (mk := hir.memberKey(member)) {
                            switch (mk.key) {
                                .Name asked => {
                                    if (mk.object != mention) return false;
                                    if (asked == prop_key) {
                                        if (!_.areAllUsesWrites(member, seen)) return false;
                                    } else { if (_.isCallee(member)) return false; }
                                }
                                else => return false,
                            }
                        } else { return false; }
                    }
                    else => return false,
                }
            }
        }
        return true;
    }
    fn isCallee(value: ExprId): bool { return _.findCallOf(value) != null; }
    fn findCallOf(callee: ExprId): ExprId? {
        switch (_.inputs.bound.parentOfExpr(callee)) {
            .Expr above => {
                switch (_.inputs.hir.exprKind(above)) {
                    .Call call_id => {
                        if (call_id < _.inputs.hir.calls.len && _.inputs.hir.calls[call_id].callee == callee) { return above; }
                        return null;
                    }
                    else => return null,
                }
            }
            else => return null,
        }
    }
    fn findOnlyName(function: FnId): SymbolId? { return _.inputs.find_only_name_fn(_.inputs.ctx, function, false); }
    /// The parameter at `place` of the function of the file that `callee` names.
    fn findParameter(callee: ExprId, place: usize): SymbolId? {
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        const skipped = hir.skipTypeAssertions(callee);
        switch (hir.exprKind(skipped)) { .Ident => {} else => return null, }
        let sym: SymbolId = NONE_ID;
        switch (bound.binding(skipped)) { .Symbol s => { sym = s; } else => return null, }
        const func_opt = bound.bindingInitializerFn(sym);
        if (func_opt == null) return null;
        const function = func_opt.?;
        const only_name = _.inputs.find_only_name_fn(_.inputs.ctx, function, true);
        if (only_name == null || only_name.? != sym) return null;
        if (function >= hir.fns.len) return null;
        const fn_info = hir.fns[function];
        if (place >= fn_info.params.len) return null;
        const p_idx: usize = fn_info.params.start + place;
        if (p_idx >= hir.params.len) return null;
        const param = hir.params[p_idx];
        if ((param.flags & FLAG_REST) != 0) return null;
        return switch (hir.patKind(param.pat)) { .Ident => bound.declaredSymbol(param.pat), else => null, };
    }
    /// The function whose answer is the value below `parent`.
    fn findReturningFunction(parent: Parent): FnId? {
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        let function: FnId = NONE_ID;
        switch (parent) { .FnBody f => { function = f; } .Stmt stmt_in => { switch (hir.stmtKind(stmt_in)) { .Return => {} else => return null, }
                let cur_stmt = stmt_in;
                while (true) {
                    switch (bound.parentOfStmt(cur_stmt)) {
                        .Stmt above => { cur_stmt = above; }
                        .FnBody f => { function = f; break; }
                        else => return null,
                    }
                }
            }
            else => return null,
        }
        if (function >= hir.fns.len) return null;
        const flags = hir.fns[function].flags;
        if ((flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) return null;
        return function;
    }
    /// Returns false if `findModuleRelativeReads()` skips a value of `value`.
    fn isPathFullyKnown(value: ExprId): bool { return _.inputs.is_fully_known_fn(_.inputs.ctx, value); }
    /// `value` is the specifier of a load. A string that does not start at a folder is resolved as by `require()`.
    fn findKnownLoadNames(value: ExprId): List<Atom> {
        let found_list = List<Found>{};
        _.inputs.find_known_load_names_fn(_.inputs.ctx, value, *found_list);
        let load_names = List<Atom>{};
        for (found of found_list.slice()) {
            if (!found.form.isWritten()) {
                _.appendModuleRelativePaths(found, *load_names);
            } else if (!found.is_from_data_file) {
                for (alt of found.alternatives) {
                    switch (alt) { .Constant text => load_names.push(text), else => {} }
                }
            }
        }
        sortAndDedupAtoms(*load_names, _.inputs.atoms);
        return load_names;
    }
    /// The name of the function that has the parameter.
    fn findFunctionOf(open: OpenParameter): SymbolId? {
        const kp = _.inputs.find_param_key_path_fn(_.inputs.ctx, open.mention);
        if (kp == null) return null;
        return _.inputs.find_only_name_fn(_.inputs.ctx, kp.?.function, true);
    }
    /// `open` is the parameter that `value` depends on.
    fn findCallerRelativeReads(value: ExprId, open: OpenParameter, access: PathAccess): List<CallerRelativeRead> {
        let out = List<CallerRelativeRead>{};
        const hir = _.inputs.hir;
        const bound = _.inputs.bound;
        const mention = open.mention;
        const kp_opt = _.inputs.find_param_key_path_fn(_.inputs.ctx, mention);
        if (kp_opt == null) return out;
        const kp = kp_opt.?;
        const fn_sym = _.inputs.find_only_name_fn(_.inputs.ctx, kp.function, true);
        if (fn_sym == null) return out;
        let member_read: Atom? = null;
        switch (bound.parentOfExpr(mention)) {
            .Expr member => {
                if (mk := hir.memberKey(member)) {
                    switch (mk.key) { .Name n => { if (mk.object == mention) member_read = n; } else => {} }
                }
            }
            else => {}
        }
        if (member_read == null) member_read = open.destructured_key;
        let property: Atom? = null;
        let eff_member_read: Atom? = null;
        if (kp.path.len == 0) {
            property = member_read;
            eff_member_read = member_read;
        } else if (kp.path.len == 1) {
            property = kp.path[0];
            eff_member_read = null;
        } else { return out; }
        if (eff_member_read != null) {
            switch (bound.binding(mention)) {
                .Symbol param_sym => {
                    const param_name = bound.symbol(param_sym).name;
                    if (!_.inputs.is_only_read_by_member_fn(_.inputs.ctx, param_sym, param_name)) { return out; }
                }
                else => {}
            }
        }
        if (found := _.inputs.find_caller_rel_alts_fn(_.inputs.ctx, value, mention, eff_member_read)) {
            let paths = List<Atom>{};
            _.appendModuleRelativePaths(found, *paths);
            for (path of paths.slice()) {
                out.push(CallerRelativeRead{ function: fn_sym.?, place: @intCast(kp.place), property: property, path: path, access: access, });
            }
        }
        return out;
    }
    fn writesSecondOperandIntoFile(callee: ExprId): bool {
        let f_opt = findFunction(_.inputs, callee);
        if (f_opt == null) f_opt = findWritingDefault(_.inputs, callee);
        if (f_opt == null) return false;
        const f = f_opt.?;
        const nb = _.inputs.atoms.bytes(f.name);
        if (f.holder == .Fs) { return bytesEql(nb, "writeFile") || bytesEql(nb, "writeFileSync") || bytesEql(nb, "appendFile") || bytesEql(nb, "appendFileSync"); }
        if (f.holder == .FsPromises) { return bytesEql(nb, "writeFile") || bytesEql(nb, "appendFile"); }
        return bytesEql(nb, "write");
    }
}
pub fn findTextsOfExports(inputs: ScanInputs): List<ExportedText> {
    let out = List<ExportedText>{};
    const texts_of_file = TextsOfFile.init(inputs);
    const exports = inputs.bound.symbol(inputs.bound.file_symbol).exports;
    for (ent of exports) {
        const val_opt = findValueOfExport(inputs.hir, inputs.bound, ent.symbol);
        if (val_opt == null) continue;
        const val = inputs.hir.skipTypeAssertions(val_opt.?);
        const may_be_text = switch (inputs.hir.exprKind(val)) { .Fn => false, .Class => false, .Object => false, .Array => false, else => true, };
        if (!may_be_text) continue;
        if (one := texts_of_file.findOne(val)) {
            if (one.form.isWritten() || one.form.isFromOwnDir()) {
                out.push(ExportedText{ export_name: ent.export_name, text: one.text, starts_at_own_directory: one.form.isFromOwnDir(), });
            }
        }
    }
    return out;
}
fn isPathSep(b: u8): bool { return b == '/'; }
fn pushPathParts(src: []const u8, whole: *List<[]const u8>): bool {
    let pos: usize = 0;
    while (pos <= src.len) {
        const start = pos;
        while (pos < src.len && !isPathSep(src[pos])) pos += 1;
        const part = src[start..pos];
        if (part.len > 0 && !bytesEql(part, ".")) {
            if (bytesEql(part, "..")) {
                if (whole.pop() == null) return false;
            } else { whole.push(part); }
        }
        if (pos == src.len) break;
        pos += 1;
    }
    return true;
}
pub fn writeFromOtherFolder(text: []const u8, folder: []const u8, other: []const u8): ByteBuf? {
    let whole = List<[]const u8>{};
    if (!pushPathParts(folder, *whole)) return null;
    if (!pushPathParts(text, *whole)) return null;
    let other_parts = List<[]const u8>{};
    let pos: usize = 0;
    while (pos < other.len) {
        while (pos < other.len && isPathSep(other[pos])) pos += 1;
        const start = pos;
        while (pos < other.len && !isPathSep(other[pos])) pos += 1;
        if (pos > start) other_parts.push(other[start..pos]);
    }
    const w_sl = whole.slice();
    const o_sl = other_parts.slice();
    let shared: usize = 0;
    while (shared < w_sl.len && shared < o_sl.len && bytesEql(w_sl[shared], o_sl[shared])) { shared += 1; }
    let written = ByteBuf.fromSlice(".");
    let up = shared;
    while (up < o_sl.len) : (up += 1) { written.appendSlice("/.."); }
    let down = shared;
    while (down < w_sl.len) : (down += 1) { written.push('/'); written.appendSlice(w_sl[down]); }
    return written;
}
pub fn writeStartFromOtherFolder(start: []const u8, folder: []const u8, other: []const u8): ByteBuf? {
    const slash = lastIndexOfByte(start, '/');
    if (slash == null) return null;
    let written_opt = writeFromOtherFolder(start[0..slash.?], folder, other);
    if (written_opt == null) return null;
    let written = move written_opt.?;
    written.appendSlice(start[slash.?..start.len]);
    return written;
}
/// `list.find(fs.existsSync)`: returns `list`, whose elements a function of `node:fs` is handed, and what it does with them.
pub fn findListIteratedByRead(inputs: ScanInputs, callee: ExprId, args: IdList): ListReadResult? {
    const mk = inputs.hir.memberKey(inputs.hir.skipTypeAssertions(callee));
    if (mk == null) return null;
    let walk: Atom = NONE_ID;
    switch (mk.?.key) { .Name n => { walk = n; } else => return null, }
    const first_arg = inputs.hir.nthId(args, 0);
    if (first_arg == null) return null;
    const handed = inputs.hir.skipTypeAssertions(first_arg.?);
    const is_literal = switch (inputs.hir.exprKind(handed)) { .Fn => true, .String => true, .Number => true, .Object => true, .Array => true, else => false, };
    if (is_literal || !isListWalk(inputs.atoms.bytes(walk))) return null;
    const f = findFunction(inputs, handed);
    if (f == null || f.?.holder != .Fs) return null;
    const fn_bytes = inputs.atoms.bytes(f.?.name);
    if (!isFsReadFunction(fn_bytes)) return null;
    return ListReadResult{ list: mk.?.object, access: accessOfFsFunction(fn_bytes) };
}
pub struct ReadUseInfo { path: ExprId = NONE_ID, access: PathAccess = .Contents, }
pub union(enum) PathUse {
    Read: ReadUseInfo, Listed: ExprId, Created: ExprId,
    /// The path of the file object that the call makes.
    Made: ExprId,
    /// It becomes the working directory, and counts as listed.
    Entered: ExprId,
}
pub struct ChangedEntry {
    changed: ChangedPath = ChangedPath{},
    changer: ImportedFileChanger? = null,
}
pub struct FilePathOperands {
    changed: List<ChangedEntry> = List<ChangedEntry>{},
    may_call_another_function: bool = false, used: PathUse? = null,
    fn isEmpty(): bool { return _.changed.isEmpty() && _.used == null; }
    ~init() { _.changed.~init(); }
}
pub struct CalledResult {
    callee: ExprId = NONE_ID,
    args: IdList = IdList{},
}
/// What `callee` calls, and with which arguments: `fs.readFileSync.call(fs, path)` calls `fs.readFileSync` with what follows the first argument.
fn findCalled(inputs: ScanInputs, callee_in: ExprId, args: IdList): CalledResult {
    const callee = skipToCalled(inputs.hir, callee_in);
    const mk = inputs.hir.memberKey(callee);
    if (mk == null) return CalledResult{ callee: callee, args: args };
    let method: Atom = NONE_ID;
    switch (mk.?.key) { .Name n => { method = n; } else => return CalledResult{ callee: callee, args: args }, }
    const function = skipToCalled(inputs.hir, mk.?.object);
    const mb = inputs.atoms.bytes(method);
    if (bytesEql(mb, "call") && args.len > 0 && !hasSpreadBefore(inputs.hir, args, 1)) {
        return CalledResult{ callee: function, args: IdList{ start: args.start + 1, len: args.len - 1 } };
    }
    if (bytesEql(mb, "apply") && args.len == 2) {
        const second = inputs.hir.skipTypeAssertions(inputs.hir.idAt(args, 1));
        switch (inputs.hir.exprKind(second)) { .Array passed => return CalledResult{ callee: function, args: passed }, else => {} }
    }
    return CalledResult{ callee: callee, args: args };
}
/// `(0, fs.readFile)(..)` calls what `fs.readFile(..)` calls.
pub fn skipToCalled(hir: HirView, callee_in: ExprId): ExprId {
    let callee = hir.skipTypeAssertions(callee_in);
    while (true) {
        switch (hir.exprKind(callee)) { .Binary bin => { if (bin.op == .Comma) { callee = hir.skipTypeAssertions(bin.right); continue; } break; }
            else => break,
        }
    }
    return callee;
}
fn mayBeNamedFsOp(name: []const u8): bool {
    return operandsChangedByFunctionOfFs(name).count > 0 || isMethodOfFileThatChangesIt(name) || isFsReadFunction(name)
        || isFsListingFunction(name) || isFsGlobFunction(name) || isGlobMethod(name) || isFileReadMethod(name) || isFsFolderCreator(name)
        || bytesEql(name, "open") || bytesEql(name, "openSync") || bytesEql(name, "file") || bytesEql(name, "fetch")
        || bytesEql(name, "loadEnvFile") || bytesEql(name, "chdir");
}
fn getOperandAt(hir: HirView, args: IdList, place: usize): ExprId? { if (hasSpreadBefore(hir, args, place + 1)) return null; return hir.nthId(args, place); }
fn evalReachesBelow(inputs: ScanInputs, args: IdList, reach: Reach): bool {
    return switch (reach) {
        .File => false,
        .Below => true,
        .BelowIfRecursive opt_place => {
            if (opts := getOperandAt(inputs.hir, args, opt_place)) {
                maySayRecursive(inputs, opts)
            } else { hasSpreadBefore(inputs.hir, args, args.len) }
        }
    };
}
pub fn findFilePathOperands(inputs: ScanInputs, callee_in: ExprId, args_in: IdList): FilePathOperands? {
    const hir = inputs.hir;
    const atoms = inputs.atoms;
    const called_res = findCalled(inputs, callee_in, args_in);
    const callee = called_res.callee;
    const args = called_res.args;
    let written_name: ([]const u8)? = null;
    if (mk := hir.memberKey(callee)) {
        switch (mk.key) { .Name n => { written_name = atoms.bytes(n); } else => return null, }
    }
    const may_be_of_other_file = hir.imported_file_changers.len > 0;
    if (!may_be_of_other_file) {
        if (wn := written_name) {
            if (!mayBeNamedFsOp(wn)) return null;
        } else {
            const is_ident_or_call = switch (hir.exprKind(callee)) { .Ident => true, .Call => true, else => false, };
            if (!is_ident_or_call) return null;
        }
    } else if (written_name == null) {
        const is_ident_or_call = switch (hir.exprKind(callee)) { .Ident => true, .Call => true, else => false, };
        if (!is_ident_or_call) return null;
    }
    let found = FilePathOperands{};
    let may_be_chdir = false;
    switch (hir.exprKind(callee)) {
        .Ident n => { may_be_chdir = bytesEql(atoms.bytes(n), "chdir"); }
        else => { if (wn := written_name) may_be_chdir = bytesEql(wn, "chdir"); }
    }
    if (may_be_of_other_file) {
        const other_called = findFunctionsOfOtherFilesCalled(inputs, callee);
        for (called of other_called.slice()) {
            let reach: Reach = .File;
            if (called.reaches_below) reach = .Below;
            if (given := getOperandAt(hir, args, called.place)) {
                found.changed.push(ChangedEntry{
                    changed: ChangedPath{ operand: given, path: ImportSpecifier.Unknown, reaches_below: evalReachesBelow(inputs, args, reach), },
                    changer: called,
                });
            }
        }
        let not_named = false;
        if (wn := written_name) not_named = !mayBeNamedFsOp(wn);
        if (!found.changed.isEmpty() || not_named) { return found; }
    }
    const fn_found = findFunction(inputs, callee);
    if (ff := fn_found) {
        if (ff.holder == .Fs || ff.holder == .FsPromises) {
            const name = atoms.bytes(ff.name);
            const places = operandsChangedByFunctionOfFs(name);
            let pi: usize = 0;
            while (pi < places.count) : (pi += 1) {
                const pr = places.items[pi];
                if (op := getOperandAt(hir, args, pr.place)) {
                    found.changed.push(ChangedEntry{
                        changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: evalReachesBelow(inputs, args, pr.reach), },
                        changer: null,
                    });
                }
            }
            const opens = bytesEql(name, "open") || bytesEql(name, "openSync");
            const reads = if (bytesEql(name, "copyFile") || bytesEql(name, "copyFileSync"))
                true
            else if (opens)
                opensForReading(inputs, getOperandAt(hir, args, 1))
            else if (bytesEql(name, "access") || bytesEql(name, "accessSync"))
                checksReadAccess(inputs, getOperandAt(hir, args, 1))
            else
                isFsReadFunction(name);
            if (isFsFolderCreator(name)) {
                if (op := getOperandAt(hir, args, 0)) found.used = PathUse{ Created: op };
            } else if (opens && opensForWriting(inputs, getOperandAt(hir, args, 1))) {
                if (op := getOperandAt(hir, args, 0)) {
                    found.changed.push(ChangedEntry{
                        changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: false },
                        changer: null,
                    });
                }
            } else if (reads) {
                if (op := getOperandAt(hir, args, 0)) {
                    found.used = PathUse{ Read: ReadUseInfo{ path: op, access: accessOfFsFunction(name) } };
                }
            } else if (isFsListingFunction(name) || bytesEql(name, "cp") || bytesEql(name, "cpSync")) {
                if (op := getOperandAt(hir, args, 0)) found.used = PathUse{ Listed: op };
            } else if (isFsGlobFunction(name)) {
                if (opt1 := getOperandAt(hir, args, 1)) {
                    switch (hir.exprKind(hir.skipTypeAssertions(opt1))) {
                        .Object => {
                            if (folder := findScannedFolder(inputs, opt1)) {
                                found.used = PathUse{ Listed: folder };
                            }
                        }
                        else => {}
                    }
                }
            }
        } else if (bytesEql(atoms.bytes(ff.name), "write")) {
            const target = getOperandAt(hir, args, 0);
            let chosen = target;
            if (t := target) { if (p := findPathOfFileObject(inputs, t)) chosen = p; }
            if (op := chosen) {
                found.changed.push(ChangedEntry{
                    changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: false },
                    changer: null,
                });
            }
        } else if (bytesEql(atoms.bytes(ff.name), "file")) {
            if (op := getOperandAt(hir, args, 0)) found.used = PathUse{ Made: op };
        } else if (readsOwnFile(inputs, callee, getOperandAt(hir, args, 0))) {
            if (op := getOperandAt(hir, args, 0)) {
                found.used = PathUse{ Read: ReadUseInfo{ path: op, access: .Contents } };
            }
        }
    } else if (readsOwnFile(inputs, callee, getOperandAt(hir, args, 0))) {
        if (op := getOperandAt(hir, args, 0)) {
            found.used = PathUse{ Read: ReadUseInfo{ path: op, access: .Contents } };
        }
    } else if (may_be_chdir && isProcessFunction(inputs, callee, "chdir")) {
        if (op := getOperandAt(hir, args, 0)) found.used = PathUse{ Entered: op };
    } else {
        if (wd := findWritingDefault(inputs, callee)) {
            if (wd.holder == .Bun) {
                const target = getOperandAt(hir, args, 0);
                let chosen = target;
                if (t := target) { if (p := findPathOfFileObject(inputs, t)) chosen = p; }
                if (op := chosen) {
                    found.changed.push(ChangedEntry{
                        changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: false },
                        changer: null,
                    });
                }
            } else {
                const places = operandsChangedByFunctionOfFs(atoms.bytes(wd.name));
                let pi: usize = 0;
                while (pi < places.count) : (pi += 1) {
                    const pr = places.items[pi];
                    if (op := getOperandAt(hir, args, pr.place)) {
                        found.changed.push(ChangedEntry{
                            changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: evalReachesBelow(inputs, args, pr.reach), },
                            changer: null,
                        });
                    }
                }
            }
        }
        found.may_call_another_function = !found.changed.isEmpty();
        if (mk := hir.memberKey(callee)) {
            switch (mk.key) {
                .Name n => {
                    const name = atoms.bytes(n);
                    if (isMethodOfFileThatChangesIt(name)) {
                        if (op := findPathOfFileObject(inputs, mk.object)) {
                            found.changed.push(ChangedEntry{
                                changed: ChangedPath{ operand: op, path: ImportSpecifier.Unknown, reaches_below: false },
                                changer: null,
                            });
                        }
                    } else if (isFileReadMethod(name)) {
                        if (op := findPathOfFileObject(inputs, mk.object)) {
                            found.used = PathUse{ Read: ReadUseInfo{ path: op, access: .Contents } };
                        }
                    } else if (isGlobMethod(name) && isGlob(inputs, mk.object)) {
                        if (op := getOperandAt(hir, args, 0)) {
                            if (folder := findScannedFolder(inputs, op)) {
                                found.used = PathUse{ Listed: folder };
                            }
                        }
                    }
                }
                else => {}
            }
        }
    }
    if (found.isEmpty()) return null;
    return found;
}
