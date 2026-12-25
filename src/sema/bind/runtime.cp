// Source: bun-v1.5.0 src/sema/bind/runtime.rs | Eco: standalone
//! Core runtime binding data structures, flags, and orchestration entry points.

pub type PrivateNameId = u32;
pub type Atom = u32;
pub type SymbolId = u32;
pub type ScopeId = u32;
pub type FnId = u32;
pub type MemberId = u32;
pub type ClassId = u32;
pub type ModuleId = u32;
pub type EnumId = u32;
pub type ExprId = u32;
pub type ImportEqualsId = u32;
pub type PatId = u32;
pub type StmtId = u32;
pub type Decl = u32;
pub type NodeData = u32;
pub type MetadataReference = u32;

pub const SYM_NONE: SymbolId = 0xFFFF_FFFF;
pub const KNOWN_MODULE: Atom = 1;
pub const KNOWN_EXPORTS: Atom = 2;
pub const KNOWN_REQUIRE: Atom = 3;
pub const KNOWN_FILENAME: Atom = 4;
pub const KNOWN_DIRNAME: Atom = 5;
pub const PARAM_FLAG_REST: u32 = 1 << 0;

pub enum BinOp: u8 { Add, Sub, Mul, Div, Other }
pub enum UnOp: u8 { Inc, Dec, Other }
pub enum ClassSide: u8 { Instance, Static }
pub enum FunctionPosition: u8 { Normal, ImplicitBlock }

pub struct IdList {
    start: u32 = 0,
    len_val: u32 = 0,
    static fn empty(): IdList { return IdList{ start: 0, len_val: 0 }; }
}

pub struct RuntimeBindOptions {
    jsx_factory_root: Atom? = null,
    jsx_fragment_root: Atom? = null,
    jsx_paths: [2]Atom? = [null, null],
    emits_decorator_metadata: bool = false,
    hoists_top_level_variables: bool = false,
    object_prototype_takes_names: bool = false,
}

pub enum CommonJsVariable: u8 {
    Module,
    Exports,
    Require,
    Filename,
    Dirname,

    fn name(): Atom {
        switch (_) {
            .Module => return KNOWN_MODULE,
            .Exports => return KNOWN_EXPORTS,
            .Require => return KNOWN_REQUIRE,
            .Filename => return KNOWN_FILENAME,
            .Dirname => return KNOWN_DIRNAME,
        }
    }
}

pub union(enum) CodeUnit {
    File: void,
    Function: FnId,
    FieldInitializer: MemberId,
}

pub union(enum) Binding {
    Symbol: SymbolId,
    Arguments: CodeUnit,
    CommonJs: CommonJsVariable,
    Free: void,

    static fn fromSymbol(symbol: SymbolId): Binding {
        if (symbol == SYM_NONE) return .Free;
        return .Symbol(symbol);
    }
}

pub enum BindingKind: u8 {
    NoBinding,
    Import,
    TypeScriptContainer,
    Var,
    Let,
    Const,
    SimpleCatchParameter,
    Class,
    ClassInnerName,
    Function,
    FunctionName,
    Parameter,

    fn isImmutable(): bool {
        switch (_) {
            .Import => return true,
            .Const => return true,
            .ClassInnerName => return true,
            .FunctionName => return true,
            .NoBinding => return false,
            .TypeScriptContainer => return false,
            .Var => return false,
            .Let => return false,
            .SimpleCatchParameter => return false,
            .Class => return false,
            .Function => return false,
            .Parameter => return false,
        }
    }
}

pub enum InitialState: u8 { Uninitialized, Undefined, Initialized }

pub enum BindingStability: u8 {
    NoBinding,
    Stable,
    Linked,
    Stored,
    NotInitializedOnce,
    VisibleToEval,
    MappedArgument,
    ContainerMember,
}

pub struct PatternPropertyInit {
    source: ExprId = 0,
    path: [2]Atom = [0, 0],
    path_len: u8 = 0,
}

pub union(enum) BindingInitializer {
    Class: ClassId,
    Function: FnId,
    Namespace: ModuleId,
    Enum: EnumId,
    Expression: ExprId,
    PatternProperty: PatternPropertyInit,
    EntityName: ImportEqualsId,
    Import: void,
    Opaque: void,

    fn function(hir: HirRuntimeView): FnId? {
        switch (_) {
            .Function f => return f,
            .Expression value => return hir.fnOfExpr(hir.skipTypeAssertions(value)),
            .Class _ => return null,
            .Namespace _ => return null,
            .Enum _ => return null,
            .PatternProperty _ => return null,
            .EntityName _ => return null,
            .Import => return null,
            .Opaque => return null,
        }
    }
}

pub const FN_FLAG_HAS_PARAMETER_EXPRESSIONS: u16 = 1 << 0;
pub const FN_FLAG_USES_ARGUMENTS: u16 = 1 << 1;
pub const FN_FLAG_HAS_DIRECT_EVAL: u16 = 1 << 2;
pub const FN_FLAG_HAS_ARGUMENTS_VARIABLE: u16 = 1 << 3;
pub const FN_FLAG_HAS_REST_PATTERN_OR_DEFAULT: u16 = 1 << 4;
pub const FN_FLAG_HANDS_ARGUMENTS_ON: u16 = 1 << 5;
pub const FN_FLAG_READS_ELEMENTS_OF_ARGUMENTS: u16 = 1 << 6;
pub const FN_FLAG_MAY_READ_ABOVE_ARGUMENTS: u16 = 1 << 7;
pub const FN_FLAG_MENTIONS_OWN_NAME: u16 = 1 << 8;

pub struct FunctionFlags {
    bits: u16 = 0,
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    fn insert(*_, mask: u16) { _.bits |= mask; }
}

pub union(enum) ImplicitReferenceKind {
    JsxFactory: void,
    JsxFragment: void,
    DefinedPath: void,
    DecoratorMetadata: MetadataReference,
}

pub union(enum) StoreKind {
    Assign: void,
    CompoundAssign: BinOp,
    Update: UnOp,
    Destructure: void,
    ForIn: void,
    ForOf: void,
}

pub struct SymbolStore { symbol: SymbolId = 0, target: ExprId = 0, kind: StoreKind = .Assign }
pub struct EarlyRedeclaration { earlier: Decl = 0, later: Decl = 0 }

pub struct EvalScope {
    scope: ScopeId = 0,
    symbols: IdList = IdList{},
    file_symbols: IdList? = null,
    constructor_symbols: IdList = IdList{},
    is_sloppy: bool = false,

    fn namesOfFile(): IdList {
        if (fs := _.file_symbols) return fs;
        return IdList.empty();
    }
}

pub struct AnnexBFunction {
    function: FnId = 0,
    block_symbol: SymbolId = 0,
    var_symbol: SymbolId = 0,
    arguments_of: CodeUnit? = null,
}

pub struct ParameterVarCopy {
    function: FnId = 0,
    parameter: SymbolId = SYM_NONE,
    variable: SymbolId = 0,
}

pub struct ImplicitReference {
    node: NodeData = 0,
    kind: ImplicitReferenceKind = .JsxFactory,
    name: Atom = 0,
    binding: Binding = .Free,
    member: Atom = 0,
}

pub struct AccessorMembers { getter: MemberId? = null, setter: MemberId? = null }

pub union(enum) PrivateMembers {
    Field: MemberId,
    Method: MemberId,
    Accessor: AccessorMembers,
    AutoAccessor: MemberId,
}

pub struct PrivateName {
    class_id: ClassId = 0,
    name: Atom = 0,
    first_member: MemberId = 0,
    members: PrivateMembers = .Field(0),
    side: ClassSide = .Instance,
}

pub struct PrivateReference {
    reference: ExprId = 0,
    name: Atom = 0,
    class_id: ClassId? = null,
}

pub struct U64List {
    ptr: ([*]u64!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn slice(): []const u64 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u64 = undefined;
        return empty[0..0];
    }
    fn push(*_, v: u64) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null)
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(u64, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = v; } }
        _.len_val += 1;
    }
    ~init() {
        unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
    }
}

pub struct RuntimeTables {
    hoists_top_level_variables: bool = false,
    jsx_paths: [2]Atom? = [null, null],
    first_appended_symbol: u32 = 0,
    appended_symbol_end: u32 = 0,
    depends_on_sloppy_mode: bool = false,
    strict_scopes: U64List = U64List{},

    fn isSorted(): bool { return true; }
    ~init() { _.strict_scopes.~init(); }
}

pub struct RuntimeBindings {
    tables: (*RuntimeTables!)? = null,

    fn ensureInit(*_) {
        if (_.tables == null) {
            unsafe {
                const ptr = std.heap.c_allocator.create(RuntimeTables) catch @panic("OOM");
                ptr.* = RuntimeTables{};
                _.tables = ptr;
            }
        }
    }
    fn get(): *const RuntimeTables! { return _.tables.?; }
    fn getMut(*_): *RuntimeTables! { return _.tables.?; }
    ~init() {
        unsafe {
            if (p := _.tables) { p.~init(); std.heap.c_allocator.destroy(p); _.tables = null; }
        }
    }
}

pub struct ParamNode { is_ident_pat: bool = true, has_default: bool = false, flags: u32 = 0 }

pub struct HirRuntimeView {
    ctx: *!? = null,
    is_file_strict: bool = false,
    skip_type_assertions_fn: (*const fn (*!?, ExprId) ExprId)? = null,
    fn_of_expr_fn: (*const fn (*!?, ExprId) FnId?)? = null,
    fn_is_strict_fn: (*const fn (*!?, FnId) bool)? = null,
    fn_params_fn: (*const fn (*!?, FnId) []const ParamNode)? = null,
    is_block_fn_decl_fn: (*const fn (*!?, FnId) bool)? = null,

    fn skipTypeAssertions(id: ExprId): ExprId { if (f := _.skip_type_assertions_fn) return f(_.ctx, id); return id; }
    fn fnOfExpr(id: ExprId): FnId? { if (f := _.fn_of_expr_fn) return f(_.ctx, id); return null; }
    fn fnIsStrict(id: FnId): bool { if (f := _.fn_is_strict_fn) return f(_.ctx, id); return false; }
    fn fnParams(id: FnId): []const ParamNode {
        if (f := _.fn_params_fn) return f(_.ctx, id);
        let empty: [0]ParamNode = undefined;
        return empty[0..0];
    }
    fn isBlockFnDecl(id: FnId): bool { if (f := _.is_block_fn_decl_fn) return f(_.ctx, id); return false; }
}

pub struct RuntimePipeline {
    ctx: *!? = null,
    symbol_count_fn: (*const fn (*!?) u32)? = null,
    compute_declarations_fn: (*const fn (*!?) U64List)? = null,
    compute_references_fn: (*const fn (*!?, []const u64))? = null,
    compute_private_names_fn: (*const fn (*!?, []const PrivateReference))? = null,
    compute_stability_fn: (*const fn (*!?))? = null,
    has_sloppy_labeled_fn: (*const fn (*!?, []const u64) bool)? = null,
    stmt_position_fn: (*const fn (*!?, StmtId) FunctionPosition)? = null,

    fn symbolCount(): u32 { if (f := _.symbol_count_fn) return f(_.ctx); return 0; }
}

pub fn compute(
    bindings: *RuntimeBindings,
    options: RuntimeBindOptions,
    pipeline: RuntimePipeline,
    private_references: []const PrivateReference,
) {
    bindings.ensureInit();
    const rt = bindings.getMut();
    unsafe {
        rt.hoists_top_level_variables = options.hoists_top_level_variables;
        rt.jsx_paths = options.jsx_paths;
        rt.first_appended_symbol = pipeline.symbolCount();
    }
    let strict_scopes = U64List{};
    if (f := pipeline.compute_declarations_fn) strict_scopes = f(pipeline.ctx);
    if (f := pipeline.compute_references_fn) f(pipeline.ctx, strict_scopes.slice());
    unsafe { rt.appended_symbol_end = pipeline.symbolCount(); }
    if (f := pipeline.compute_private_names_fn) f(pipeline.ctx, private_references);
    if (f := pipeline.compute_stability_fn) f(pipeline.ctx);
    let has_sloppy_label = false;
    if (f := pipeline.has_sloppy_labeled_fn) has_sloppy_label = f(pipeline.ctx, strict_scopes.slice());
    unsafe {
        rt.depends_on_sloppy_mode = rt.depends_on_sloppy_mode || has_sloppy_label;
        rt.strict_scopes = move strict_scopes;
    }
}

pub fn hasImplicitBlock(hir: HirRuntimeView, pipeline: RuntimePipeline, statement: StmtId, function: FnId): bool {
    if (!hir.isBlockFnDecl(function)) return false;
    if (f := pipeline.stmt_position_fn) return f(pipeline.ctx, statement) == .ImplicitBlock;
    return false;
}

pub fn hasSimpleParameterList(hir: HirRuntimeView, function: FnId): bool {
    for (node of hir.fnParams(function)) {
        if (!node.is_ident_pat || node.has_default || (node.flags & PARAM_FLAG_REST) != 0) return false;
    }
    return true;
}

pub fn hasMappedArguments(hir: HirRuntimeView, unit: CodeUnit): bool {
    switch (unit) {
        .File => return !hir.is_file_strict,
        .Function f => return !hir.fnIsStrict(f) && hasSimpleParameterList(hir, f),
        .FieldInitializer _ => return false,
    }
}
