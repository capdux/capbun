// Source: bun-v1.5.0 src/aot/compile/program_reach.rs | Eco: decouple

pub const TOP_LEVEL: u32 = 0;
pub const NO_EXPR: ExprId = std.math.maxInt(u32);
pub const NO_STMT: StmtId = std.math.maxInt(u32);
pub const NO_FN: FnId = std.math.maxInt(u32);
pub const NO_CLASS: ClassId = std.math.maxInt(u32);
pub const NO_SYMBOL: SymbolId = std.math.maxInt(u32);
pub const NO_ATOM: Atom = std.math.maxInt(u32);
pub const NO_MEMBER: MemberId = std.math.maxInt(u32);
pub const UNIT_NOT_ASKED: u32 = std.math.maxInt(u32);
pub const NO_UNIT: u32 = std.math.maxInt(u32) - 1;
pub const MOST_COMPARED_ONE_BY_ONE: usize = 16;
pub const REACT_COMPILER_POSITION: u32 = std.math.maxInt(u32);
pub const FEWEST_STEPS_OF_A_ROUND: usize = 512;
pub const FEWEST_STEPS_OF_A_TASK: usize = 16;
pub const TASKS_OF_A_LARGE_ROUND: usize = 4096;

pub const FileId = u32; pub const FnId = u32;
pub const ClassId = u32; pub const ExprId = u32;
pub const StmtId = u32; pub const PatId = u32;
pub const PropId = u32; pub const PatPropId = u32;
pub const PatElemId = u32; pub const MemberId = u32;
pub const ParamId = u32; pub const CallId = u32;
pub const VarDeclId = u32; pub const EnumId = u32;
pub const CaseId = u32; pub const ImportId = u32;
pub const ImportSpecId = u32; pub const ImportEqualsId = u32;
pub const ModifierId = u32; pub const SymbolId = u32;
pub const PrivateNameId = u32; pub const SyntheticExportId = u32;
pub const Atom = u32; pub const BuiltinId = u16;
pub const RuntimeModule = u16; pub const HostLoaderId = u16;

pub const KNOWN_DEFAULT: Atom = 1;
pub const KNOWN_THEN: Atom = 2;
pub const KNOWN_TYPE: Atom = 3;
pub const KNOWN_ES_MODULE: Atom = 4;
pub const KNOWN_MODULE_EXPORTS: Atom = 5;

pub const BUILTIN_NODE_MODULE: BuiltinId = 100;
pub const BUILTIN_NODE_MODULE_RESOLVE_FILENAME: BuiltinId = 101;
pub const BUILTIN_NODE_MODULE_PROTOTYPE_REQUIRE: BuiltinId = 102;

pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_STATIC: u32 = 1 << 1;
pub const FLAG_ASYNC: u32 = 1 << 2;
pub const FLAG_GENERATOR: u32 = 1 << 3;
pub const FLAG_REPLACED_BODY: u32 = 1 << 4;
pub const FN_FLAG_HAS_DIRECT_EVAL: u32 = 1 << 0;

pub struct TextRange { start: u32, end: u32, }
pub struct SpanLoc { pos: u32, end: u32, }
pub struct IdRange { start: u32, len: u32, }
pub struct Sym { file: FileId, id: SymbolId, }
pub fn sym_eql(a: Sym, b: Sym): bool {
    return a.file == b.file && a.id == b.id;
}

pub struct FunctionRef { file: FileId, function: FnId, }
pub struct FileExprPair { file: FileId, expr: ExprId, }
pub struct FileAtomPair { file: FileId, atom: Atom, }
pub struct FilePair { first: FileId, second: FileId, }
pub struct UnitPair { first: u32, second: u32, }
pub struct UnitClassPair { unit: u32, cls: ClassId, }
pub struct UnitModulePair { unit: u32, module: ModuleRef, }
pub struct ExprModulePair { expr: ExprId, module: ModuleRef, }
pub struct WorkerStart { file: FileId, at: ExprId, entry_point: FileId, }
pub struct SymFilePair { sym: Sym, file: FileId, }
pub struct FileOptAtomPair { file: FileId, name: Atom?, }
pub struct FileRuntimePair { file: FileId, runtime: RuntimeModule, }
pub struct FileModulePair { file: FileId, module: ModuleRef, }
pub struct ModulePair { referrer: ModuleRef, target: ModuleRef, }
pub struct FileItemPair { file: FileId, item: ExportedItem, }
pub struct ItemFileKey { item: ExportedItem, file: FileId, }
pub struct InnerModuleRef { file: FileId, callback: FnId, }
pub union(enum) ModuleRef {
    File: FileId, Facade: FileId,
    Inner: InnerModuleRef, Check: FileId,
    Runtime: RuntimeModule, External: u32,
    fn is_file(): bool {
        return switch (_) {
            .File => true,
            .Facade => true,
            else => false,
        };
    }
    fn file_id(): FileId? {
        return switch (_) {
            .File f => f,
            .Facade f => f,
            .Inner inner => inner.file,
            .Check f => f,
            else => null,
        };
    }
    fn hash_val(): u64 {
        return switch (_) {
            .File f => mix_u64(1, @as(u64, f)),
            .Facade f => mix_u64(2, @as(u64, f)),
            .Inner inner => mix_u64(3, (@as(u64, inner.file) << 32) | @as(u64, inner.callback)),
            .Check f => mix_u64(4, @as(u64, f)),
            .Runtime r => mix_u64(5, @as(u64, r)),
            .External e => mix_u64(6, @as(u64, e)),
        };
    }
}

pub fn module_ref_eql(a: ModuleRef, b: ModuleRef): bool {
    return switch (a) {
        .File af => switch (b) { .File bf => af == bf, else => false, },
        .Facade af => switch (b) { .Facade bf => af == bf, else => false, },
        .Inner ai => switch (b) { .Inner bi => ai.file == bi.file && ai.callback == bi.callback, else => false, },
        .Check af => switch (b) { .Check bf => af == bf, else => false, },
        .Runtime ar => switch (b) { .Runtime br => ar == br, else => false, },
        .External ae => switch (b) { .External be => ae == be, else => false, },
    };
}

pub fn mix_u64(a: u64, b: u64): u64 {
    let h: u64 = a ^ (b +% 0x9e3779b97f4a7c15);
    h = (h ^ (h >> 30)) *% 0xbf58476d1ce4e5b9;
    h = (h ^ (h >> 27)) *% 0x94d049bb133111eb;
    return h ^ (h >> 31);
}

pub fn hash_bytes_fx(bytes: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of bytes) { h ^= @as(u64, b); h *%= 0x100000001b3; }
    return h;
}

pub enum ImportPhase { Evaluation, Defer, Source, }
pub enum ModuleRequestKind { Import, Require, ExportFrom, ExportStar, DynamicStarExport, }
pub enum ModuleKind { SourceText, CommonJs, Data, Other, }
pub enum Shape { EsModule, Names, Value, AsToday, }
pub enum ExportOrigin { Own, Star, ReExport, }
pub enum ExportUse { None, Bound, ReadFromObject, }
pub enum DeclaredSideEffects { None, Some, Unknown, }
pub enum SourceKind { Program, RuntimeFunctions, RuntimeModule, Data, Other, }
pub enum Validity { Always, WhileObjectIsNotHandedOn, }
pub enum Chain { No, Optional, }
pub enum FnKind { Decl, Expr, Arrow, Method, Constructor, }
pub enum VarKind { Var, Let, Const, Using, AwaitUsing, }
pub enum MemberKind { Method, Getter, Setter, Constructor, Property, StaticBlock, Other, }
pub enum UnOp {
    Delete, PreInc,
    PreDec, PostInc,
    PostDec, Plus,
    Minus, BitNot,
    Not, Typeof,
    Void,
}

pub enum Helper { Export, ToEsModule, ImportStar, ImportDefault, Other, }
pub enum Holds { Promise, Object, }
pub enum HostLoaderKind { CodeLoader, NonCodeLoader, None, }
pub enum ModuleField { Id, Filename, Loaded, Exports, Other, }
pub enum ModuleObjectOwner { OwnFile, EntryPoint, Related, }
pub union(enum) ModuleObjectUse { Tested, HolderEscaped, ParentTested, Parent, Children, Escaped, Field: ModuleField, Object, }
pub union(enum) View { Namespace: ModuleRef, Exports: ModuleRef, }
pub union(enum) MemberLookup { Found: BuiltinId, Unknown, Absent, }
pub union(enum) CodeAnswer { HostModule: u16, File: FileId, Erased, Other, }
pub union(enum) Decision { Constant: u64, Data: u64, Unknown, GlobalPath: u64, DeferredData, }
pub union(enum) PropKey { None, Name: Atom, Private: PrivateNameId, Computed: ExprId, }
pub union(enum) MemberKey { Name: Atom, Private: PrivateNameId, Computed: ExprId, }
pub union(enum) FnBody { None, Expr: ExprId, Block: IdRange, }
pub union(enum) ModifierKind { Decorator: ExprId, Keyword, }
pub struct AssignExpr { has_op: bool, target: ExprId, value: ExprId, }
pub struct UnaryExpr { op: UnOp, operand: ExprId, }
pub struct ImportCallExpr { args: IdRange, }
pub struct DotExpr { object: ExprId, name: Atom, }
pub struct IndexExpr { object: ExprId, index: ExprId, static_name: Atom?, }
pub union(enum) ExprKind {
    Ident: Atom, String: Atom,
    Fn: FnId, Class: ClassId,
    Call: CallId, TaggedTemplate: CallId,
    ImportCall: ImportCallExpr, Object: IdRange,
    Assign: AssignExpr, Unary: UnaryExpr,
    Await: ExprId, As: ExprId,
    Satisfies: ExprId, AsConst: ExprId,
    NonNull: ExprId, Dot: DotExpr,
    Index: IndexExpr, Other,
}

pub struct ExprNode { pos: u32, end: u32, kind: ExprKind, }
pub struct CallNode { callee: ExprId, args: IdRange, chain: Chain, }
pub union(enum) StmtKind {
    Fn: FnId, Var: IdRange,
    Class: ClassId, Expr: ExprId,
    Enum: EnumId, ExportDefault: ExprId,
    Return: ExprId, Other,
}

pub struct StmtNode { loc: SpanLoc, kind: StmtKind, }
pub struct VarDeclNode { loc: SpanLoc, kind: VarKind, pat: PatId, init: ExprId, flags: u32, }
pub struct FnNode { kind: FnKind, flags: u32, body: FnBody, }
pub struct ClassNode { extends: ExprId, members: IdRange, flags: u32, }
pub struct MemberNode { loc: SpanLoc, kind: MemberKind, key: PropKey, func: FnId, flags: u32, }
pub struct EnumNode { flags: u32, }
pub struct PatPropNode { key: PropKey, value: PatId, is_rest: bool, }
pub struct PatElemNode { pat: PatId, }
pub union(enum) PatKind { Missing, Ident: Atom, Object: IdRange, Array: IdRange, }
pub struct PatNode { kind: PatKind, }
pub struct ImportSpecNode { import_id: ImportId, imported: Atom, }
pub struct ModifierNode { kind: ModifierKind, }
pub struct HirFile {
    body: IdRange, exprs: []const ExprNode,
    stmts: []const StmtNode, calls: []const CallNode,
    fns: []const FnNode, classes: []const ClassNode,
    members: []const MemberNode, var_decls: []const VarDeclNode,
    enums: []const EnumNode, pats: []const PatNode,
    pat_props: []const PatPropNode, pat_elems: []const PatElemNode,
    import_specs: []const ImportSpecNode, modifiers: []const ModifierNode,
    id_pool: []const u32,
    fn has_body(func: FnNode): bool {
        return switch (func.body) {
            .None => false,
            .Expr => true,
            .Block => true,
        };
    }
    fn skip_type_assertions(expr: ExprId): ExprId {
        let cur = expr;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) {
                .As inner => cur = inner,
                .Satisfies inner => cur = inner,
                .AsConst inner => cur = inner,
                .NonNull inner => cur = inner,
                else => return cur,
            }
        }
        return cur;
    }
    fn type_assertion_operand(expr: ExprId): ExprId? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) {
            .As inner => inner,
            .Satisfies inner => inner,
            .AsConst inner => inner,
            .NonNull inner => inner,
            else => null,
        };
    }
    fn member_key(expr: ExprId): MemberKeyResult? {
        if (expr >= _.exprs.len) return null;
        return switch (_.exprs[expr].kind) {
            .Dot d => MemberKeyResult{ object: d.object, key: MemberKey{ .Name = d.name } },
            .Index idx => if (n := idx.static_name)
                MemberKeyResult{ object: idx.object, key: MemberKey{ .Name = n } }
            else
                MemberKeyResult{ object: idx.object, key: MemberKey{ .Computed = idx.index } },
            else => null,
        };
    }
    fn id_at(range: IdRange, offset: u32): u32 {
        const idx = @as(usize, range.start) + @as(usize, offset);
        if (idx < _.id_pool.len) return _.id_pool[idx];
        return range.start + offset;
    }
    fn runtime_function_kind(func: FnId): FnKind { if (func < _.fns.len) return _.fns[func].kind; return .Decl; }
    fn is_import_attribute_settled(attrs: u32, attr_name: Atom): bool { * = _; return attrs != 0 && attr_name == KNOWN_TYPE; }
}

pub struct MemberKeyResult { object: ExprId, key: MemberKey, }
pub union(enum) Decl {
    Fn: FnId, Class: ClassId,
    Enum: EnumId, ExportExpr: StmtId,
    ImportDefault: ImportId, ImportNamespace: ImportId,
    ImportSpec: ImportSpecId, ImportEquals: ImportEqualsId,
    Var: VarDeclId, Other,
}

pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u32, Free, }
pub union(enum) BindingInitializer {
    Function: FnId, Expression: ExprId,
    Class: ClassId, Namespace: u32,
    Enum: EnumId, Other,
    fn function(hir: *const HirFile): FnId? {
        return switch (_) {
            .Function f => f,
            .Expression expr => {
                const inner = hir.skip_type_assertions(expr);
                if (inner >= hir.exprs.len) return null;
                return switch (hir.exprs[inner].kind) { .Fn f => f, else => null, };
            },
            else => null,
        };
    }
}

pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: MemberId, Type: u32, None, }
pub union(enum) ClassOwner { Expr: ExprId, Stmt: StmtId, None, }
pub union(enum) Parent {
    Expr: ExprId, Prop: PropId,
    PropKey: PropId, MethodKey: PropId,
    PatPropDefault: PatPropId, PatKey: PatPropId,
    PatElemDefault: PatElemId, Stmt: StmtId,
    VarInit: VarDeclId, Case: CaseId,
    ParamDefault: ParamId, FnBody: FnId,
    None,
}

pub union(enum) PatParent { Prop: PatId, Elem: PatId, Var: VarDeclId, Param: ParamId, None, }
pub struct SymbolInfo {
    decls: []const Decl, export_symbol: SymbolId,
    is_stable: bool, is_enum: bool,
    is_named_by_export: bool, initializer: BindingInitializer,
}

pub struct FnBoundInfo { owner: FnOwner, contains_this: bool, flags: u32, returns: IdRange, }
pub struct Bound {
    symbols: []const SymbolInfo, fns: []const FnBoundInfo,
    class_owner: []const ClassOwner, class_symbol: []const SymbolId,
    inner_class_symbols: []const SymbolId, fn_symbol: []const SymbolId,
    enum_symbol: []const SymbolId, export_expr_symbol: []const SymbolId,
    import_equals_symbol: []const SymbolId, expr_parent: []const Parent,
    stmt_parent: []const Parent, prop_owner: []const ExprId,
    var_stmt: []const StmtId, case_stmt: []const StmtId,
    param_fn: []const FnId, pat_parent: []const PatParent,
    pat_binding: []const Binding, expr_binding: []const Binding,
    evaluated_idents: []const bool, type_query_idents: []const bool,
    dynamic_lookup_exprs: []const bool, eval_scopes: []const u32,
    return_stmt_pool: []const StmtId,
    fn is_stable_binding(sym: SymbolId): bool { if (sym >= _.symbols.len) return false; return _.symbols[sym].is_stable; }
    fn symbol(sym: SymbolId): *const SymbolInfo { const s = _.symbols; return &s[sym]; }
    fn binding_initializer(hir: *const HirFile, sym: SymbolId): BindingInitializer {
        * = hir;
        if (sym >= _.symbols.len) return .Other;
        return _.symbols[sym].initializer;
    }
    fn parent_of_expr(expr: ExprId): Parent { if (expr < _.expr_parent.len) return _.expr_parent[expr]; return .None; }
    fn parent_of_stmt(stmt: StmtId): Parent { if (stmt < _.stmt_parent.len) return _.stmt_parent[stmt]; return .None; }
    fn initialized_binding(pat: PatId): Binding { if (pat < _.pat_binding.len) return _.pat_binding[pat]; return .Free; }
    fn binding(expr: ExprId): Binding { if (expr < _.expr_binding.len) return _.expr_binding[expr]; return .Free; }
    fn declared_symbol(d: Decl): SymbolId {
        return switch (d) {
            .Fn f => if (f < _.fn_symbol.len) _.fn_symbol[f] else NO_SYMBOL,
            .Class c => if (c < _.class_symbol.len) _.class_symbol[c] else NO_SYMBOL,
            .Enum e => if (e < _.enum_symbol.len) _.enum_symbol[e] else NO_SYMBOL,
            .ExportExpr s => if (s < _.export_expr_symbol.len) _.export_expr_symbol[s] else NO_SYMBOL,
            .ImportEquals ie => if (ie < _.import_equals_symbol.len) _.import_equals_symbol[ie] else NO_SYMBOL,
            else => NO_SYMBOL,
        };
    }
    fn inner_class_symbol(c: ClassId): SymbolId {
        if (c < _.inner_class_symbols.len) return _.inner_class_symbols[c];
        return NO_SYMBOL;
    }
    fn is_named_by_export(sym: SymbolId): bool { if (sym >= _.symbols.len) return false; return _.symbols[sym].is_named_by_export; }
    fn is_evaluated_ident(expr: ExprId): bool { if (expr < _.evaluated_idents.len) return _.evaluated_idents[expr]; return false; }
    fn is_in_type_query(expr: ExprId): bool { if (expr < _.type_query_idents.len) return _.type_query_idents[expr]; return false; }
    fn has_dynamic_lookup_scope(expr: ExprId): bool {
        if (expr < _.dynamic_lookup_exprs.len) return _.dynamic_lookup_exprs[expr];
        return false;
    }
    fn has_eval_scopes(): bool { return _.eval_scopes.len > 0; }
    fn function_flags(func: FnId): u32 { if (func < _.fns.len) return _.fns[func].flags; return 0; }
    fn return_stmts(range: IdRange): []const StmtId {
        const s = @as(usize, range.start);
        const e = s + @as(usize, range.len);
        if (e <= _.return_stmt_pool.len) return _.return_stmt_pool[s..e];
        return _.return_stmt_pool[0..0];
    }
}

pub fn is_enum_symbol(bound: *const Bound, sym: SymbolId): bool {
    if (sym >= bound.symbols.len) return false;
    return bound.symbols[sym].is_enum;
}

pub struct LengthOfNamedText { name: ExprId, name_runs_for_its_check: bool, }
pub struct Decisions {
    dead_stmts: []const bool, dead_exprs: []const bool,
    expr_decisions: []const Decision, named_text_lengths: []const LengthOfNamedText?,
    fn is_dead_stmt(stmt: StmtId): bool { if (stmt < _.dead_stmts.len) return _.dead_stmts[stmt]; return false; }
    fn is_dead_expr(expr: ExprId): bool { if (expr < _.dead_exprs.len) return _.dead_exprs[expr]; return false; }
    fn decision(expr: ExprId): Decision { if (expr < _.expr_decisions.len) return _.expr_decisions[expr]; return .Unknown; }
    fn length_of_named_text(expr: ExprId): LengthOfNamedText? {
        if (expr < _.named_text_lengths.len) return _.named_text_lengths[expr];
        return null;
    }
}

pub union(enum) ImportSiteKind {
    Import: ImportId, ExportStar: u32,
    ImportEquals: ImportEqualsId, MockModule: ExprId,
    ImportCall: ExprId, GetBuiltinModule: ExprId,
    RequireResolve: ExprId, ImportMetaResolve: ExprId,
    ImportByTestRunner: ExprId, RequireByTestRunner: ExprId,
    Require: ExprId, ImportMetaRequire: ExprId,
    Other: u32,
    fn call(): ExprId? {
        return switch (_) {
            .MockModule c => c,
            .ImportCall c => c,
            .GetBuiltinModule c => c,
            .RequireResolve c => c,
            .ImportMetaResolve c => c,
            .ImportByTestRunner c => c,
            .RequireByTestRunner c => c,
            .Require c => c,
            .ImportMetaRequire c => c,
            else => null,
        };
    }
}

pub union(enum) ImportSpecifier { Constant: Atom, Dynamic, }
pub struct ImportSite {
    kind: ImportSiteKind, specifier_node: ExprId,
    attributes: u32, all_alternatives_constant: bool,
    is_handed_url: bool, writes_options_without_type: bool,
}

pub struct RelativeRead { expr: ExprId, text: Atom, }
pub struct FileAnalysis {
    decisions: Decisions, import_sites: []const ImportSite,
    bindings_without_expr: []const Binding, jsx_takes_this_flag: bool,
    module_relative_reads: []const RelativeRead, reads_ruled_out: []const RelativeRead,
}

pub struct ModulePathInfo {
    text: []const u8, file_name_slice: []const u8,
    fn file_name(): []const u8 { return _.file_name_slice; }
}

pub struct CompiledInfo { loader: HostLoaderId, implied_answers: []const CodeAnswer, }
pub struct AtomTable {
    entries: []const []const u8,
    fn bytes(atom: Atom): []const u8 { if (atom < _.entries.len) return _.entries[atom]; return ""; }
    fn lookup(target: []const u8): Atom? {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) { if (std.mem.eql(u8, _.entries[i], target)) { return @intCast(i); } }
        return null;
    }
}

pub struct BuiltinMention { owner: ModuleObjectOwner, object_use: ModuleObjectUse, expr: ExprId, }
pub struct ParsedBuiltins {
    loads_unknown: bool, reaches_cache: bool,
    loses_sight_of_cache: bool, keys_taken_from_cache: []const Atom,
    mentions: []const BuiltinMention, deleted_from_cache: []const ExprId,
    stored_in_cache: []const ExprId, handed_cache_on: []const ExprId,
    loader_tables_written: []const ExprId, mentioned_ids: []const BuiltinId,
    expr_builtins: []const BuiltinId?, may_store_main_path: bool,
    has_evaluator: bool,
    fn builtin_of_expression(expr: ExprId): BuiltinId? { if (expr < _.expr_builtins.len) return _.expr_builtins[expr]; return null; }
}

pub struct ParsedNames {
    unknown_names_at: []const u32, files_missing_at_build_at: []const u32,
    loads_by_unknown_name: bool, loads_by_unknown_name_without_site: bool,
}

pub struct ParsedSource {
    has_compiled_components: bool, names: ParsedNames,
    builtins: ParsedBuiltins, resolves_through_imported_loaders: bool,
}

pub struct Files {
    hirs: []const HirFile, bounds: []const Bound,
    analyses: []const FileAnalysis, modules: []const ModulePathInfo,
    compiled_list: []const FileId, compiled_infos: []const CompiledInfo?,
    parsed_sources: []const ParsedSource?, declared_side_effects_list: []const DeclaredSideEffects,
    entry_points_list: []const FileId, atoms: AtomTable,
    may_eval_text_flag: bool,
    fn hir(file: FileId): *const HirFile { const s = _.hirs; return &s[file]; }
    fn bound(file: FileId): *const Bound { const s = _.bounds; return &s[file]; }
    fn analysis(file: FileId): *const FileAnalysis { const s = _.analyses; return &s[file]; }
    fn module(file: FileId): *const ModulePathInfo { const s = _.modules; return &s[file]; }
    fn compiled_files(): []const FileId { return _.compiled_list; }
    fn compiled(file: FileId): CompiledInfo? { if (file < _.compiled_infos.len) return _.compiled_infos[file]; return null; }
    fn parsed(file: FileId): ParsedSource? { if (file < _.parsed_sources.len) return _.parsed_sources[file]; return null; }
    fn declared_side_effects(file: FileId): DeclaredSideEffects {
        if (file < _.declared_side_effects_list.len) return _.declared_side_effects_list[file];
        return .Unknown;
    }
    fn entry_points(): []const FileId { return _.entry_points_list; }
}

pub struct EntryPoint { file: FileId, }
pub struct Sources {
    kinds: []const SourceKind, in_coverage: []const bool,
    entry_points_list: []const EntryPoint,
    fn kind(file: FileId): SourceKind { if (file < _.kinds.len) return _.kinds[file]; return .Other; }
    fn is_in_coverage_report(file: FileId): bool { if (file < _.in_coverage.len) return _.in_coverage[file]; return false; }
    fn entry_points(): []const EntryPoint { return _.entry_points_list; }
}

pub struct SyntheticExport { module: ModuleRef, name: Atom, }
pub union(enum) Member { Variable: SyntheticExportId, Copy: SyntheticExportId, Binding: Sym, Undefined, Marker: u32, OnObject, }
pub struct NamespaceImport { module: ModuleRef, phase: ImportPhase, }
pub struct NamespaceReadImport { module: ModuleRef, name: Atom, }
pub struct CapturedBuiltinImport { export_id: SyntheticExportId, builtin: BuiltinId, }
pub union(enum) ImportBinding {
    Local, Variable: Sym,
    Namespace: NamespaceImport, NamespaceRead: NamespaceReadImport,
    Synthetic: SyntheticExportId, CapturedBuiltin: CapturedBuiltinImport,
    Exports: ModuleRef, Builtin: BuiltinId,
    BuiltinMember: BuiltinId,
}

pub union(enum) ExportBinding {
    Variable: Sym, Namespace: NamespaceImport,
    Indirect: NamespaceReadImport, Synthetic: SyntheticExportId,
}

pub struct ModuleExport { name: Atom, origin: ExportOrigin, binding: ExportBinding, }
pub union(enum) ExportLookup { Found: ExportBinding, Unknown, Absent, }
pub struct ModuleRequest {
    req_kind: ModuleRequestKind, phase: ImportPhase,
    target: ModuleRef,
    fn kind(): ModuleRequestKind { return _.req_kind; }
    fn is_dynamic_star_export(): bool { return _.req_kind == .DynamicStarExport; }
}

pub struct RequiredName { module: ModuleRef, name: Atom, is_found_unless_mocked: bool, }
pub struct SiteCandidate { module: ModuleRef, is_left_to_loader: bool, }
pub union(enum) Candidates { Modules: []const SiteCandidate, All, }
pub union(enum) SiteAnswer { Module: ModuleRef, Computed: Candidates, Failed: u32, Erased, }
pub union(enum) Site { Evaluate: ModuleRef, AsToday, }
pub struct HolderInfo { view: View, is_needed_as_value: bool, copy: ExprId, call: ExprId, }
pub struct SpelledText { text: ExprId, spelled: FileId, }
pub struct SymbolImportBinding { symbol: SymbolId, binding: ImportBinding, }
pub struct SpreadNameEntry { name: Atom, symbol: SymbolId, }
pub struct ModuleMemberEntry { module: ModuleRef, member: Member, }
pub struct NamesByStar { files_list: []const FileId, }
pub struct ModuleGraph {
    file_kinds: []const ModuleKind, file_shapes: []const Shape,
    file_has_record: []const bool, file_no_side_effects: []const bool,
    file_load_failure: []const bool, file_holds_mock: []const bool,
    file_dynamic_names: []const bool, lists_files_in_cache_flag: bool,
    runs_code_out_of_sight_flag: bool, knows_spelled_files_flag: bool,
    synthetic_exports_list: []const SyntheticExport, folders_of_databases_list: []const FileId,
    importers_of_uncompiled: []const FileId, commonjs_main_file: FileId?,
    requests_by_file: []const []const ModuleRequest, exports_by_file: []const []const ModuleExport,
    required_names_by_file: []const []const RequiredName,
    import_bindings_by_file: []const []const SymbolImportBinding, inner_modules_by_file: []const []const FnId,
    holders_by_file: []const []const HolderInfo, spelled_texts_by_file: []const []const SpelledText,
    namespace_values_by_file: []const []const ModuleRef, ambiguous_names_by_file: []const []const Atom,
    object_sources_by_file: []const []const ModuleRef, name_sources_by_file: []const []const ModuleRef,
    cjs_names_bound_elsewhere: []const ModuleMemberEntry,
    fn kind(file: FileId): ModuleKind { if (file < _.file_kinds.len) return _.file_kinds[file]; return .Other; }
    fn shape(module: ModuleRef): Shape {
        if (f := module.file_id()) { if (f < _.file_shapes.len) return _.file_shapes[f]; } return .EsModule;
    }
    fn has_record(file: FileId): bool { if (file < _.file_has_record.len) return _.file_has_record[file]; return false; }
    fn has_no_side_effects(file: FileId): bool {
        if (file < _.file_no_side_effects.len) return _.file_no_side_effects[file];
        return false;
    }
    fn load_failure(file: FileId): bool { if (file < _.file_load_failure.len) return _.file_load_failure[file]; return false; }
    fn holds_mock_in_variable(file: FileId): bool { if (file < _.file_holds_mock.len) return _.file_holds_mock[file]; return false; }
    fn has_dynamic_names(file: FileId): bool { if (file < _.file_dynamic_names.len) return _.file_dynamic_names[file]; return false; }
    fn synthetic_export(id: SyntheticExportId): *const SyntheticExport { const s = _.synthetic_exports_list; return &s[id]; }
    fn requests(file: FileId): []const ModuleRequest { if (file < _.requests_by_file.len) return _.requests_by_file[file]; return []; }
    fn exports(file: FileId): []const ModuleExport { if (file < _.exports_by_file.len) return _.exports_by_file[file]; return []; }
    fn required_names(file: FileId): []const RequiredName {
        if (file < _.required_names_by_file.len) return _.required_names_by_file[file];
        return [];
    }
    fn import_bindings(file: FileId): []const SymbolImportBinding {
        if (file < _.import_bindings_by_file.len) return _.import_bindings_by_file[file];
        return [];
    }
    fn inner_modules(file: FileId): []const FnId {
        if (file < _.inner_modules_by_file.len) return _.inner_modules_by_file[file];
        return [];
    }
    fn holders(file: FileId): []const HolderInfo { if (file < _.holders_by_file.len) return _.holders_by_file[file]; return []; }
    fn texts_that_spell_files_in(file: FileId): []const SpelledText {
        if (file < _.spelled_texts_by_file.len) return _.spelled_texts_by_file[file];
        return [];
    }
    fn namespace_values(file: FileId): []const ModuleRef {
        if (file < _.namespace_values_by_file.len) return _.namespace_values_by_file[file];
        return [];
    }
    fn ambiguous_names(file: FileId): []const Atom {
        if (file < _.ambiguous_names_by_file.len) return _.ambiguous_names_by_file[file];
        return [];
    }
    fn object_sources(module: ModuleRef): []const ModuleRef {
        if (f := module.file_id()) { if (f < _.object_sources_by_file.len) return _.object_sources_by_file[f]; } return [];
    }
    fn name_sources(module: ModuleRef): []const ModuleRef {
        if (f := module.file_id()) { if (f < _.name_sources_by_file.len) return _.name_sources_by_file[f]; } return [];
    }
    fn import_binding(file: FileId, sym: SymbolId): ImportBinding {
        const list = _.import_bindings(file);
        for (entry of list) { if (entry.symbol == sym) return entry.binding; }
        return .Local;
    }
    fn find_export(module: ModuleRef, name: Atom): ExportLookup {
        const file_opt = module.file_id();
        if (file_opt == null) return .Absent;
        const file = file_opt.?;
        const list = _.exports(file);
        for (ex of list) { if (ex.name == name) return ExportLookup{ .Found = ex.binding }; }
        if (_.has_dynamic_names(file)) return .Unknown;
        return .Absent;
    }
    fn lists_export(module: ModuleRef, name: Atom): bool {
        return switch (_.find_export(module, name)) {
            .Found => true,
            else => false,
        };
    }
    fn find_site_answer(file: FileId, site_kind: ImportSiteKind): SiteAnswer? { * = _; * = file; * = site_kind; return null; }
    fn erased(file: FileId, stmt: StmtId): bool { * = _; * = file; * = stmt; return false; }
    fn wrapped_holds_modules(file: FileId, stmt: StmtId): bool { * = _; * = file; * = stmt; return false; }
    fn member(file: FileId, expr: ExprId): Member? { * = _; * = file; * = expr; return null; }
    fn member_binding(file: FileId, expr: ExprId): ImportBinding? { * = _; * = file; * = expr; return null; }
    fn holder(file: FileId, sym: SymbolId): View? { * = _; * = file; * = sym; return null; }
    fn names_of_namespace_spread(file: FileId, expr: ExprId): ([]const SpreadNameEntry)? { * = _; * = file; * = expr; return null; }
    fn site(file: FileId, expr: ExprId): Site? { * = _; * = file; * = expr; return null; }
    fn requested_module(file: FileId, expr: ExprId): Site? { * = _; * = file; * = expr; return null; }
    fn import_equals_site(file: FileId, decl_id: ImportEqualsId): Site? { * = _; * = file; * = decl_id; return null; }
    fn members_of_import_calls(file: FileId): []const ExprId { * = _; * = file; return []; }
    fn find_module_accessed(file: FileId, expr: ExprId): ModuleRef? { * = _; * = file; * = expr; return null; }
    fn names_searched_behind_stars(file: FileId): []const FileAtomPair { * = _; * = file; return []; }
    fn wrapped_requests_in(file: FileId): []const ExprId { * = _; * = file; return []; }
    fn find_referrer(file: FileId, call: ExprId): ModuleRef? { * = _; * = file; * = call; return null; }
    fn is_site_read_as_value(file: FileId, call: ExprId): bool { * = _; * = file; * = call; return true; }
    fn forms_require_checks_first(target: ModuleRef): []const FileId { * = _; * = target; return []; }
    fn destructured_holders(file: FileId): []const ExprModulePair { * = _; * = file; return []; }
    fn wrapped_enclosing_callback(file: FileId, call: ExprId): FnId? { * = _; * = file; * = call; return null; }
    fn is_every_export_asked_for(module: ModuleRef): bool { * = _; * = module; return false; }
    fn ignores_this(module: ModuleRef, name: Atom): bool { * = _; * = module; * = name; return false; }
    fn cjs_sources_of_spread_name(module: ModuleRef, name: Atom): []const ModuleRef { * = _; * = module; * = name; return []; }
    fn cjs_member_behind_getter(module: ModuleRef, name: Atom): Member? { * = _; * = module; * = name; return null; }
    fn cjs_variable_behind_getter(module: ModuleRef, name: Atom): SyntheticExportId? { * = _; * = module; * = name; return null; }
    fn cjs_member_named(module: ModuleRef, name: Atom): Member? { * = _; * = module; * = name; return null; }
    fn cjs_may_stay_empty(copy: SyntheticExportId): bool { * = _; * = copy; return false; }
    fn member_named(module: ModuleRef, name: Atom): Member? { * = _; * = module; * = name; return null; }
    fn find_what_hands_on_names(file: FileId, name: Atom): ModuleAtomPair? { * = _; * = file; * = name; return null; }
    fn unlisted_stars_that_bring(file: FileId, name: Atom): []const FileId { * = _; * = file; * = name; return []; }
    fn is_brought_by_star(file: FileId, name: Atom): bool { * = _; * = file; * = name; return false; }
    fn list_names_by_star(file: FileId): NamesByStar {
        * = _;
        * = file;
        let empty: [0]FileId = undefined;
        return NamesByStar{ files_list: empty[0..0] };
    }
    fn takes_export_from_star(file: FileId, name: Atom): bool { * = _; * = file; * = name; return false; }
    fn dynamic_stars_that_list(file: FileId, name: Atom): []const FileId { * = _; * = file; * = name; return []; }
    fn interop_kind(module: ModuleRef): ModuleKind { if (f := module.file_id()) return _.kind(f); return .Other; }
}

pub struct ModuleAtomPair { source: ModuleRef, listed: Atom, }
pub struct KnownHelpers {
    export_helper_callee: ExprId,
    fn known_callee_helper(file: FileId, callee: ExprId): Helper? {
        * = file;
        if (callee == _.export_helper_callee && callee != NO_EXPR) return .Export;
        return null;
    }
}

pub struct RemovableOptions { drop_unused: bool, }
pub struct ClassChecks {
    heritage: bool, keys: std.array_list.Managed(MemberId),
    static fn init(allocator: std.mem.Allocator): ClassChecks {
        return ClassChecks{ heritage: false, keys: std.array_list.Managed(MemberId).init(allocator), };
    }
    fn is_empty(): bool { return !_.heritage && _.keys.items.len == 0; }
    ~init() { _.keys.deinit(); }
}

pub struct ClassChecksEntry { cls: ClassId, checks: ClassChecks, }
pub struct Removable {
    allocator: std.mem.Allocator, enabled: bool,
    static fn create(allocator: std.mem.Allocator, options: RemovableOptions): Removable? {
        if (!options.drop_unused) return null;
        return Removable{ allocator: allocator, enabled: true };
    }
    fn declaration(decl_id: VarDeclId): bool { * = decl_id; return _.enabled; }
    fn find_class_of_declaration(decl_id: VarDeclId): ClassId? { * = _; * = decl_id; return null; }
    fn find_class_checks(cls: ClassId): ClassChecks? { * = cls; if (!_.enabled) return null; return ClassChecks.init(_.allocator); }
    fn statement(stmt: StmtId): bool { * = stmt; return _.enabled; }
    fn stored_value(expr: ExprId): bool { * = expr; return _.enabled; }
}

pub struct KnownMemberValues { entries_count: usize, }
pub struct DataRead { object: Sym, validity: Validity, }
pub struct DataVariableEntry { variable: Sym, declarator: VarDeclId, }
pub struct KnownObjects {
    files: *const Files, graph: *const ModuleGraph,
    known: *const KnownMemberValues,
    static fn init(files: *const Files, graph: *const ModuleGraph, known: *const KnownMemberValues): KnownObjects {
        return KnownObjects{ files: files, graph: graph, known: known };
    }
    fn knows_every_member(file: FileId, enum_id: EnumId): bool { * = _; * = file; * = enum_id; return false; }
    fn stores_under_name_laid_on_object_prototype(file: FileId, enum_id: EnumId): bool { * = _; * = file; * = enum_id; return false; }
    fn find_data_variable(named: Sym): Sym? { * = _; * = named; return null; }
    fn find_data_read(file: FileId, access: ExprId): DataRead? { * = _; * = file; * = access; return null; }
    fn find_read(file: FileId, access: ExprId): DataRead? { * = _; * = file; * = access; return null; }
    fn find_lookup(file: FileId, expr: ExprId): Sym? { * = _; * = file; * = expr; return null; }
    fn find_enum(file: FileId, expr: ExprId): Sym? { * = _; * = file; * = expr; return null; }
    fn enums_relied_on(enumeration: Sym): []const Sym { * = _; * = enumeration; return []; }
    fn find_object_with_data_member(enumeration: Sym): Sym? { * = _; * = enumeration; return null; }
    fn find_data_object_shared_by(enumeration: Sym): Sym? { * = _; * = enumeration; return null; }
    fn find_data_object(file: FileId): Sym? { * = _; * = file; return null; }
    fn data_variables(file: FileId): []const DataVariableEntry { * = _; * = file; return []; }
}

pub struct LeftOutDeclarations {
    allocator: std.mem.Allocator, declarators: std.array_list.Managed(FileDeclPair),
    classes: std.array_list.Managed(FileClassPair), statements: std.array_list.Managed(FileStmtPair),
    heritage_checks: std.array_list.Managed(FileClassPair),
    key_conversions: std.array_list.Managed(FileMemberPair), unhanded_objects: std.array_list.Managed(Sym),
    static fn init(allocator: std.mem.Allocator): LeftOutDeclarations {
        return LeftOutDeclarations{
            allocator: allocator,
            declarators: std.array_list.Managed(FileDeclPair).init(allocator),
            classes: std.array_list.Managed(FileClassPair).init(allocator),
            statements: std.array_list.Managed(FileStmtPair).init(allocator),
            heritage_checks: std.array_list.Managed(FileClassPair).init(allocator),
            key_conversions: std.array_list.Managed(FileMemberPair).init(allocator),
            unhanded_objects: std.array_list.Managed(Sym).init(allocator),
        };
    }
    fn leave_out_declarator(*_, file: FileId, decl_id: VarDeclId)! {
        _.declarators.append(FileDeclPair{ file: file, decl_id: decl_id })?;
    }
    fn leave_out_class(*_, file: FileId, cls: ClassId)! { _.classes.append(FileClassPair{ file: file, cls: cls })?; }
    fn leave_out_statement(*_, file: FileId, stmt: StmtId)! { _.statements.append(FileStmtPair{ file: file, stmt: stmt })?; }
    fn keep_heritage_check(*_, file: FileId, cls: ClassId)! {
        _.heritage_checks.append(FileClassPair{ file: file, cls: cls })?;
    }
    fn keep_key_conversion(*_, file: FileId, member: MemberId)! {
        _.key_conversions.append(FileMemberPair{ file: file, member: member })?;
    }
    fn note_object_never_handed_on(*_, file: FileId, sym: SymbolId)! {
        _.unhanded_objects.append(Sym{ file: file, id: sym })?;
    }
    fn fingerprint(path_hashes: []const u64): u64 {
        let sum: u64 = 0;
        for (d of _.declarators.items) {
            const ph = if (d.file < path_hashes.len) path_hashes[d.file] else 0;
            sum +%= mix_u64(31, mix_u64(ph, @as(u64, d.decl_id)));
        }
        for (c of _.classes.items) {
            const ph = if (c.file < path_hashes.len) path_hashes[c.file] else 0;
            sum +%= mix_u64(32, mix_u64(ph, @as(u64, c.cls)));
        }
        for (s of _.statements.items) {
            const ph = if (s.file < path_hashes.len) path_hashes[s.file] else 0;
            sum +%= mix_u64(33, mix_u64(ph, @as(u64, s.stmt)));
        }
        for (h of _.heritage_checks.items) {
            const ph = if (h.file < path_hashes.len) path_hashes[h.file] else 0;
            sum +%= mix_u64(34, mix_u64(ph, @as(u64, h.cls)));
        }
        for (k of _.key_conversions.items) {
            const ph = if (k.file < path_hashes.len) path_hashes[k.file] else 0;
            sum +%= mix_u64(35, mix_u64(ph, @as(u64, k.member)));
        }
        for (u of _.unhanded_objects.items) {
            const ph = if (u.file < path_hashes.len) path_hashes[u.file] else 0;
            sum +%= mix_u64(36, mix_u64(ph, @as(u64, u.id)));
        }
        return sum;
    }
    ~init() {
        _.declarators.deinit(); _.classes.deinit();
        _.statements.deinit(); _.heritage_checks.deinit();
        _.key_conversions.deinit(); _.unhanded_objects.deinit();
    }
}

pub struct FileDeclPair { file: FileId, decl_id: VarDeclId, }
pub struct FileClassPair { file: FileId, cls: ClassId, }
pub struct FileStmtPair { file: FileId, stmt: StmtId, }
pub struct FileMemberPair { file: FileId, member: MemberId, }
pub struct ThisPositions {
    computed: bool,
    static fn of(hir: *const HirFile, jsx_takes_this: bool): ThisPositions {
        * = hir;
        return ThisPositions{ computed: jsx_takes_this };
    }
    fn evaluates_own_this(hir: *const HirFile, func: FnId): bool { * = hir; * = func; return _.computed; }
}

pub struct ReferencesOfFile { count: usize, }
pub struct ProgramReachInput {
    files: *const Files, sources: *const Sources,
    graph: *const ModuleGraph, known_helpers: *const KnownHelpers,
    removable: RemovableOptions, counts_executions: bool,
    any_file_is_named_at_run_time: bool, files_are_named_out_of_sight: bool,
    admits_inspector: bool, isolates_code_from_disk: bool,
    mocks_any_module: bool, makes_executable: bool,
    calls_pass_namespaces: bool, files_started_by_runner: []const FileId,
    files_with_kept_imports: []const FileId, starts_of_workers: []const WorkerStart,
    fn known_objects(known: *const KnownMemberValues): KnownObjects { return KnownObjects.init(_.files, _.graph, known); }
}

pub struct Piece { written_at: TextRange, unit: u32, enclosing: u32?, }
pub struct CalledBindingInterest { defined: Sym, accessed: ModuleRef, }
pub struct RequireInterest { referrer: ModuleRef, target: ModuleRef, }
pub struct ExportInterest { module: ModuleRef, name: Atom, }
pub struct CalledBoundExportInterest { module: ModuleRef, name: Atom, variable: Sym, }
pub struct NameInterest { export_id: SyntheticExportId, accessed: ModuleRef, }
pub struct ModuleObjectInterest { owner: ModuleObjectOwner, object_use: ModuleObjectUse, }
pub struct ReplacedHookPayload { assignment: ExprId, hook: LoaderHook, }
pub union(enum) Interest {
    Unit: u32, Binding: Sym,
    TestedBinding: Sym, CalledBinding: CalledBindingInterest,
    CalledOffNamespace: CalledBindingInterest, Evaluation: ModuleRef,
    Require: RequireInterest, AnswerOfLoader: ModuleRef,
    Request: ModuleRef, Star: FileId,
    UsedImport: FileId, HandedOnNamespace: ModuleRef,
    RequiredName: FileAtomPair, Export: ExportInterest,
    CalledExport: ExportInterest, BoundExport: ExportInterest,
    CalledBoundExport: CalledBoundExportInterest, NamespaceExport: ExportInterest,
    EveryExport: ModuleRef, Name: NameInterest,
    CalledName: NameInterest, LinkedName: NameInterest,
    ModuleObject: ModuleObjectInterest, EntryOfModuleCache,
    DeletionFromModuleCache: ExprId, StoreIntoModuleCache: ExprId,
    ModuleCacheHandedOn: ExprId, LoadByUnknownName,
    NameReadFromLoadByUnknownName: Atom, LoadOfIsolatedCode,
    FileSpelled: FileId, FileLeftToLoader: FileId,
    FileThatComputedNameMayAskFor: FileId, KnownMember: Sym,
    KnownVariable: Sym, Lookup: Sym,
    HandedOnObject: Sym, Piece: u32,
    StoreOfLoaderFunction: ReplacedHookPayload?,
}

pub enum LoaderHook {
    ResolveFilename, Require,
    static fn find(builtin: BuiltinId): LoaderHook? {
        const canonical = canonical_builtin_id(builtin);
        if (canonical == BUILTIN_NODE_MODULE_RESOLVE_FILENAME) { return .ResolveFilename; }
        if (canonical == BUILTIN_NODE_MODULE_PROTOTYPE_REQUIRE) { return .Require; } return null;
    }
    fn hook_name(): []const u8 {
        return switch (_) { .ResolveFilename => "Module._resolveFilename", .Require => "Module.prototype.require", };
    }
}

pub struct ReplacedLoaderHook { file: FileId, assignment: ExprId, hook: LoaderHook, }
pub fn canonical_builtin_id(builtin: BuiltinId): BuiltinId {
    return builtin;
}

pub fn builtin_holder(builtin: BuiltinId): BuiltinId? {
    if (builtin == BUILTIN_NODE_MODULE_RESOLVE_FILENAME) return BUILTIN_NODE_MODULE;
    return null;
}

pub fn builtin_table_member(holder: BuiltinId, name_bytes: []const u8): MemberLookup {
    if (holder == BUILTIN_NODE_MODULE) {
        if (std.mem.eql(u8, name_bytes, "_resolveFilename")) {
            return MemberLookup{ .Found = BUILTIN_NODE_MODULE_RESOLVE_FILENAME };
        }
        if (std.mem.eql(u8, name_bytes, "require")) {
            return MemberLookup{ .Found = BUILTIN_NODE_MODULE_PROTOTYPE_REQUIRE };
        }
    }
    return .Unknown;
}

pub fn is_loader_function(builtin: BuiltinId): bool {
    const canonical = canonical_builtin_id(builtin);
    const holder = builtin_holder(canonical);
    if (canonical == BUILTIN_NODE_MODULE_PROTOTYPE_REQUIRE) return true;
    if (h := holder) { return canonical_builtin_id(h) == BUILTIN_NODE_MODULE; } return false;
}

pub union(enum) Part { Bodies, ClassBodies: bool, Declarator: VarDeclId, Class: ClassId, Statement: StmtId, InnerModule: u32, }
pub struct ModuleUnits {
    allocator: std.mem.Allocator, module: ModuleRef,
    body: u32,
    stores: std.AutoHashMap(Atom, std.array_list.Managed(u32)),
    parts_of_object: std.array_list.Managed(u32), is_every_export_reached: std.atomic.Value(bool),
    is_object_shown: std.atomic.Value(bool),
    static fn init(allocator: std.mem.Allocator, module: ModuleRef, body: u32): ModuleUnits {
        return ModuleUnits{
            allocator: allocator,
            module: module,
            body: body,
            stores: std.AutoHashMap(Atom, std.array_list.Managed(u32)).init(allocator),
            parts_of_object: std.array_list.Managed(u32).init(allocator),
            is_every_export_reached: std.atomic.Value(bool).init(false),
            is_object_shown: std.atomic.Value(bool).init(false),
        };
    }
    ~init() {
        let it = _.stores.valueIterator();
        while (list_ptr := it.next()) { list_ptr.deinit(); }
        _.stores.deinit(); _.parts_of_object.deinit();
    }
}

pub struct Unit {
    functions: std.array_list.Managed(FnId), part: Part,
    region_around: u32, class_checks: ClassChecksEntry?,
    static fn init(allocator: std.mem.Allocator, part: Part, region_around: u32): Unit {
        return Unit{
            functions: std.array_list.Managed(FnId).init(allocator),
            part: part,
            region_around: region_around,
            class_checks: null,
        };
    }
    ~init() {
        _.functions.deinit();
        if (_.class_checks != null) { _.class_checks.?.checks.~init(); } } }  pub struct FileUnits {
    allocator: std.mem.Allocator, units: std.array_list.Managed(Unit),
    unit_of_symbol: std.AutoHashMap(SymbolId, u32),
    unit_of_function: std.AutoHashMap(FnId, u32),
    unit_of_class: std.AutoHashMap(ClassId, u32),
    unit_of_inner_name: std.AutoHashMap(SymbolId, u32),
    enum_of_unit: std.AutoHashMap(u32, SymbolId),
    interests: std.array_list.Managed(std.array_list.Managed(Interest)),
    star_targets: std.array_list.Managed(FileId), statements_with_elements: std.array_list.Managed(UnitModulePair),
    class_expressions_in_parts: std.array_list.Managed(UnitClassPair),
    loaded_by_calls: std.array_list.Managed(FileId),
    is_region_reached: std.array_list.Managed(std.atomic.Value(bool)),
    modules: std.array_list.Managed(ModuleUnits),
    inner_modules: std.AutoHashMap(FnId, u32),
    keeps_module_object: std.atomic.Value(bool), has_object_made_by_require: std.atomic.Value(bool),
    this_positions: ThisPositions?,
    fills_of_namespaces: std.AutoHashMap(SymbolId, u32),
    static fn init(allocator: std.mem.Allocator): FileUnits {
        return FileUnits{
            allocator: allocator,
            units: std.array_list.Managed(Unit).init(allocator),
            unit_of_symbol: std.AutoHashMap(SymbolId, u32).init(allocator),
            unit_of_function: std.AutoHashMap(FnId, u32).init(allocator),
            unit_of_class: std.AutoHashMap(ClassId, u32).init(allocator),
            unit_of_inner_name: std.AutoHashMap(SymbolId, u32).init(allocator),
            enum_of_unit: std.AutoHashMap(u32, SymbolId).init(allocator),
            interests: std.array_list.Managed(std.array_list.Managed(Interest)).init(allocator),
            star_targets: std.array_list.Managed(FileId).init(allocator),
            statements_with_elements: std.array_list.Managed(UnitModulePair).init(allocator),
            class_expressions_in_parts: std.array_list.Managed(UnitClassPair).init(allocator),
            loaded_by_calls: std.array_list.Managed(FileId).init(allocator),
            is_region_reached: std.array_list.Managed(std.atomic.Value(bool)).init(allocator),
            modules: std.array_list.Managed(ModuleUnits).init(allocator),
            inner_modules: std.AutoHashMap(FnId, u32).init(allocator),
            keeps_module_object: std.atomic.Value(bool).init(false),
            has_object_made_by_require: std.atomic.Value(bool).init(false),
            this_positions: null,
            fills_of_namespaces: std.AutoHashMap(SymbolId, u32).init(allocator),
        };
    }
    fn find_unit(hir: *const HirFile, bound: *const Bound, sym: SymbolId): u32? {
        if (u := _.unit_of_symbol.get(sym)) return u;
        if (u := _.unit_of_inner_name.get(sym)) return u;
        const init_val = bound.binding_initializer(hir, sym);
        return switch (init_val) {
            .Function func => _.unit_of_function.get(func),
            .Expression expr => {
                const inner = hir.skip_type_assertions(expr);
                if (inner >= hir.exprs.len) return null;
                return switch (hir.exprs[inner].kind) {
                    .Fn func => _.unit_of_function.get(func),
                    .Class cls => _.unit_of_class.get(cls),
                    else => null,
                };
            },
            .Class cls => _.unit_of_class.get(cls),
            else => null,
        };
    }
    fn find_module_with_body(region: u32): usize? {
        if (region == 0) return 0;
        const unit_idx = @as(usize, region - 1);
        if (unit_idx >= _.units.items.len) return null;
        return switch (_.units.items[unit_idx].part) { .InnerModule index => @as(usize, index), else => null, };
    }
    ~init() {
        for (*u of _.units.items) { u.~init(); }
        _.units.deinit(); _.unit_of_symbol.deinit();
        _.unit_of_function.deinit(); _.unit_of_class.deinit();
        _.unit_of_inner_name.deinit(); _.enum_of_unit.deinit();
        for (*list of _.interests.items) { list.deinit(); }
        _.interests.deinit(); _.star_targets.deinit();
        _.statements_with_elements.deinit(); _.class_expressions_in_parts.deinit();
        _.loaded_by_calls.deinit(); _.is_region_reached.deinit();
        for (*m of _.modules.items) { m.~init(); }
        _.modules.deinit(); _.inner_modules.deinit();
        _.fills_of_namespaces.deinit();
    }
}

pub fn find_stable_function(hir: *const HirFile, bound: *const Bound, sym: SymbolId): FnId? {
    if (!bound.is_stable_binding(sym)) return null;
    return bound.binding_initializer(hir, sym).function(hir);
}

pub fn find_class_in_variable(hir: *const HirFile, bound: *const Bound, variable: SymbolId): ClassId? {
    return switch (bound.binding_initializer(hir, variable)) {
        .Class cls => cls,
        .Expression expr => {
            const inner = hir.skip_type_assertions(expr);
            if (inner >= hir.exprs.len) return null;
            return switch (hir.exprs[inner].kind) { .Class cls => cls, else => null, };
        },
        else => null,
    };
}

pub fn may_test_instances_itself(hir: *const HirFile, cls: ClassId): bool {
    if (cls >= hir.classes.len) return false;
    const node = hir.classes[cls];
    if (node.extends != NO_EXPR) return true;
    let i: u32 = 0;
    while (i < node.members.len) : (i += 1) {
        const mid = hir.id_at(node.members, i);
        if (mid < hir.members.len) {
            const member = hir.members[mid];
            if ((member.flags & FLAG_STATIC) != 0) { switch (member.key) { .Computed => return true, else => {}, } }
        }
    }
    return false;
}

pub fn module_of_view(view: View): ModuleRef {
    return switch (view) { .Namespace m => m, .Exports m => m, };
}

pub fn module_with_code(module: ModuleRef): ModuleRef {
    return switch (module) {
        .Facade file => ModuleRef{ .File = file },
        else => module,
    };
}

pub fn find_module_imported_from(input: *const ProgramReachInput, file: FileId, sym: SymbolId): ModuleRef? {
    const decls = input.files.bound(file).symbol(sym).decls;
    if (decls.len != 1) return null;
    const import_id: ImportId = switch (decls[0]) {
        .ImportDefault id => id,
        .ImportNamespace id => id,
        .ImportSpec spec => input.files.hir(file).import_specs[spec].import_id,
        else => return null,
    };
    const answer = input.graph.find_site_answer(file, ImportSiteKind{ .Import = import_id });
    if (a := answer) { return switch (a) { .Module m => m, else => null, }; }
    return null;
}

pub fn is_only_read(hir: *const HirFile, bound: *const Bound, member: ExprId): bool {
    const parent = switch (bound.parent_of_expr(member)) {
        .Expr p => p,
        else => return true,
    };
    if (parent >= hir.exprs.len) return true;
    return switch (hir.exprs[parent].kind) {
        .Assign assign => assign.target != member,
        .Unary unary => switch (unary.op) {
            .Delete, .PreInc, .PreDec, .PostInc, .PostDec => false,
            .Plus, .Minus, .BitNot, .Not, .Typeof, .Void => true,
        },
        else => true,
    };
}

pub struct ParentResult { expr: ExprId, parent: Parent, }
pub fn find_parent_past_casts(hir: *const HirFile, bound: *const Bound, start_node: ExprId): ParentResult {
    let node = start_node;
    while (true) {
        const p = bound.parent_of_expr(node);
        switch (p) {
            .Expr parent_expr => {
                if (parent_expr < hir.exprs.len) {
                    const is_cast = switch (hir.exprs[parent_expr].kind) {
                        .As => true,
                        .Satisfies => true,
                        .AsConst => true,
                        .NonNull => true,
                        else => false,
                    };
                    if (is_cast) { node = parent_expr; continue; }
                }
                return ParentResult{ expr: node, parent: p };
            },
            else => return ParentResult{ expr: node, parent: p },
        }
    }
}

pub struct MemberReadResult { member: ExprId, name: Atom, }
pub struct KnownObjectInterestResult { found: bool, interest: Interest?, }
pub struct HeritageSplitResult { extending: u32, needed_by_definition: Interest?, }
pub struct LiveSiteResult { call: ExprId?, region: usize, }
pub struct FileScan {
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    file: FileId, hir: *const HirFile,
    bound: *const Bound, units: FileUnits,
    pieces: std.array_list.Managed(Piece), sites: std.array_list.Managed(ExprModulePair),
    region: u32, module_idx: u32,
    known_members: KnownMemberValues, units_reached_together: std.array_list.Managed(UnitPair),
    units_placed_by_text: std.array_list.Managed(UnitPair),
    units_of_private_names: std.AutoHashMap(PrivateNameId, u32),
    units_of_references: std.array_list.Managed(u32), references: ReferencesOfFile,
    has_compiled_components: bool,
    static fn init(allocator: std.mem.Allocator, input: *const ProgramReachInput, file: FileId): FileScan! {
        let units = FileUnits.init(allocator);
        errdefer units.~init();
        units.modules.append(ModuleUnits.init(allocator, ModuleRef{ .File = file }, TOP_LEVEL))?;
        const parsed = input.files.parsed(file);
        const has_cc = if (parsed != null) parsed.?.has_compiled_components else false;
        return FileScan{
            allocator: allocator,
            input: input,
            file: file,
            hir: input.files.hir(file),
            bound: input.files.bound(file),
            units: units,
            pieces: std.array_list.Managed(Piece).init(allocator),
            sites: std.array_list.Managed(ExprModulePair).init(allocator),
            region: TOP_LEVEL,
            module_idx: 0,
            known_members: KnownMemberValues{ entries_count: 0 },
            units_reached_together: std.array_list.Managed(UnitPair).init(allocator),
            units_placed_by_text: std.array_list.Managed(UnitPair).init(allocator),
            units_of_private_names: std.AutoHashMap(PrivateNameId, u32).init(allocator),
            units_of_references: std.array_list.Managed(u32).init(allocator),
            references: ReferencesOfFile{ count: 0 },
            has_compiled_components: has_cc,
        };
    }
    ~init() {
        _.units.~init(); _.pieces.deinit();
        _.sites.deinit(); _.units_reached_together.deinit();
        _.units_placed_by_text.deinit(); _.units_of_private_names.deinit();
        _.units_of_references.deinit();
    }
    fn find_unit_of_reference(*_, sym: SymbolId): (u32?)! {
        const idx = @as(usize, sym);
        while (_.units_of_references.items.len <= idx) { _.units_of_references.append(UNIT_NOT_ASKED)?; }
        const cur = _.units_of_references.items[idx];
        if (cur == UNIT_NOT_ASKED) {
            const unit_opt = _.units.find_unit(_.hir, _.bound, sym);
            if (u := unit_opt) {
                _.units_of_references.items[idx] = u;
            } else { _.units_of_references.items[idx] = NO_UNIT; }
        }
        const final_val = _.units_of_references.items[idx];
        if (final_val == NO_UNIT) return null;
        return final_val;
    }
    fn is_stable(sym: SymbolId): bool { return sym != NO_SYMBOL && _.bound.is_stable_binding(sym); }
    fn add_unit(*_, part: Part): u32! {
        const unit_id: u32 = @intCast(_.units.units.items.len);
        _.units.units.append(Unit.init(_.allocator, part, _.region))?;
        return unit_id;
    }
    fn add_piece(*_, written_at: TextRange, unit: u32)! {
        _.pieces.append(Piece{ written_at: written_at, unit: unit, enclosing: null, })?;
    }
    fn add_function_unit(*_, func: FnId, written_at: TextRange)! {
        const unit_id = _.add_unit(.Bodies)?;
        _.units.units.items[@as(usize, unit_id)].functions.append(func)?;
        _.units.unit_of_function.put(func, unit_id)?;
        _.add_piece(written_at, unit_id)?;
    }
    fn is_name_of_one_part(sym: SymbolId): bool {
        if (!_.is_stable(sym)) return false;
        const declared = _.bound.symbol(sym);
        const exported = declared.export_symbol;
        if (declared.decls.len != 1) return false;
        if (exported == NO_SYMBOL) return true;
        return _.bound.symbol(exported).decls.len == 1;
    }
    fn add_part(*_, part: Part, written_at: TextRange, symbols: []const SymbolId): u32! {
        const unit_id = _.add_unit(part)?;
        _.add_piece(written_at, unit_id)?;
        for (sym of symbols) { _.units.unit_of_symbol.put(sym, unit_id)?; }
        return unit_id;
    }
    fn add_part_with_class_checks(
        *_,
        part: Part,
        written_at: TextRange,
        symbols: []const SymbolId,
        cls: ClassId,
        move checks: ClassChecks,
    ): u32! {
        const unit_id = _.add_unit(part)?;
        let start = written_at.start;
        if (checks.heritage && cls < _.hir.classes.len) {
            const ext_expr = _.hir.classes[cls].extends;
            if (ext_expr != NO_EXPR && ext_expr < _.hir.exprs.len) {
                _.add_piece(TextRange{ start: start, end: _.hir.exprs[ext_expr].pos }, unit_id)?;
                start = _.hir.exprs[ext_expr].end;
            }
        }
        for (mid of checks.keys.items) {
            if (mid < _.hir.members.len) {
                switch (_.hir.members[mid].key) {
                    .Computed key_expr => {
                        if (key_expr < _.hir.exprs.len) {
                            _.add_piece(TextRange{ start: start, end: _.hir.exprs[key_expr].pos }, unit_id)?;
                            start = _.hir.exprs[key_expr].end;
                        }
                    },
                    else => {},
                }
            }
        }
        _.add_piece(TextRange{ start: start, end: written_at.end }, unit_id)?;
        for (sym of symbols) { _.units.unit_of_symbol.put(sym, unit_id)?; }
        _.units.units.items[@as(usize, unit_id)].class_checks = ClassChecksEntry{ cls: cls, checks: move checks, };
        return unit_id;
    }
    fn collect_stable_names(pattern: PatId, names: *std.array_list.Managed(SymbolId)): bool! {
        if (pattern >= _.hir.pats.len) return false;
        return switch (_.hir.pats[pattern].kind) {
            .Missing => true,
            .Ident => {
                const b = _.bound.initialized_binding(pattern);
                return switch (b) {
                    .Symbol sym => {
                        if (_.is_name_of_one_part(sym)) { names.append(sym)?; return true; }
                        return false;
                    },
                    else => false,
                };
            },
            .Object props => {
                let i: u32 = 0;
                while (i < props.len) : (i += 1) {
                    const pid = _.hir.id_at(props, i);
                    if (pid < _.hir.pat_props.len) {
                        if (!_.collect_stable_names(_.hir.pat_props[pid].value, names)?) { return false; } } } return true;
            },
            .Array elems => {
                let i: u32 = 0;
                while (i < elems.len) : (i += 1) {
                    const eid = _.hir.id_at(elems, i);
                    if (eid < _.hir.pat_elems.len) {
                        if (!_.collect_stable_names(_.hir.pat_elems[eid].pat, names)?) { return false; } } } return true;
            },
        };
    }
    fn add_declarator_part(*_, removable: *const Removable, declaration: VarDeclId): bool! {
        if (declaration >= _.hir.var_decls.len) return false;
        const node = _.hir.var_decls[declaration];
        if (node.init == NO_EXPR || (node.flags & FLAG_AMBIENT) != 0) { return false; }
        let class_checks: ClassChecksEntry? = null;
        if (!removable.declaration(declaration)) {
            const cls_opt = removable.find_class_of_declaration(declaration);
            if (cls_opt == null) return false;
            const cls = cls_opt.?;
            const checks_opt = removable.find_class_checks(cls);
            if (checks_opt == null) return false;
            class_checks = ClassChecksEntry{ cls: cls, checks: checks_opt.? };
        }
        let names = std.array_list.Managed(SymbolId).init(_.allocator);
        defer names.deinit();
        if (!_.collect_stable_names(node.pat, &names)?) {
            if (class_checks != null) { class_checks.?.checks.~init(); } return false;
        }
        const part = Part{ .Declarator = declaration };
        const written_at = TextRange{ start: node.loc.pos, end: node.loc.end };
        if (class_checks != null) {
            const entry = class_checks.?;
            * = _.add_part_with_class_checks(part, written_at, names.items, entry.cls, move entry.checks)?;
        } else { * = _.add_part(part, written_at, names.items)?; }
        return true;
    }
    fn add_class_part(*_, cls: ClassId, written_at: TextRange, move checks: ClassChecks)! {
        let names_buf: [2]SymbolId = [NO_SYMBOL, NO_SYMBOL];
        let names_len: usize = 0;
        const decl_sym = _.bound.declared_symbol(Decl{ .Class = cls });
        if (decl_sym != NO_SYMBOL) { names_buf[names_len] = decl_sym; names_len += 1; }
        const inner_sym = _.bound.inner_class_symbol(cls);
        if (inner_sym != NO_SYMBOL) { names_buf[names_len] = inner_sym; names_len += 1; }
        const part = Part{ .Class = cls };
        let unit_id: u32 = 0;
        if (checks.is_empty()) {
            checks.~init();
            unit_id = _.add_part(part, written_at, names_buf[0..names_len])?;
        } else { unit_id = _.add_part_with_class_checks(part, written_at, names_buf[0..names_len], cls, move checks)?; }
        if (cls < _.hir.classes.len) {
            const members = _.hir.classes[cls].members;
            let i: u32 = 0;
            while (i < members.len) : (i += 1) {
                const mid = _.hir.id_at(members, i);
                if (mid < _.hir.members.len) {
                    const func = _.hir.members[mid].func;
                    if (func != NO_FN && func < _.hir.fns.len && _.hir.has_body(_.hir.fns[func])) {
                        _.units.units.items[@as(usize, unit_id)].functions.append(func)?;
                    }
                }
            }
        }
    }
    fn add_statement_part(*_, statement: StmtId)! {
        if (statement >= _.hir.stmts.len) return;
        const stmt_node = _.hir.stmts[statement];
        const written_at = TextRange{ start: stmt_node.loc.pos, end: stmt_node.loc.end };
        let empty_syms: [0]SymbolId = undefined;
        let name: SymbolId = NO_SYMBOL;
        let is_enum_stmt = false;
        switch (stmt_node.kind) {
            .Enum enum_id => {
                if (enum_id < _.hir.enums.len && (_.hir.enums[enum_id].flags & FLAG_AMBIENT) == 0) {
                    name = _.bound.declared_symbol(Decl{ .Enum = enum_id });
                    is_enum_stmt = true;
                } else { * = _.add_part(Part{ .Statement = statement }, written_at, empty_syms[0..0])?; return; }
            },
            .ExportDefault => { name = _.bound.declared_symbol(Decl{ .ExportExpr = statement }); },
            else => { * = _.add_part(Part{ .Statement = statement }, written_at, empty_syms[0..0])?; return; },
        }
        if (_.is_name_of_one_part(name)) {
            let one_sym: [1]SymbolId = [name];
            const unit_id = _.add_part(Part{ .Statement = statement }, written_at, one_sym[0..1])?;
            if (is_enum_stmt) { _.units.enum_of_unit.put(unit_id, name)?; } } else if (_.is_name_of_enums_alone(name)) {
            const unit_id = _.add_part(Part{ .Statement = statement }, written_at, empty_syms[0..0])?;
            _.units.enum_of_unit.put(unit_id, name)?;
            if (first := _.units.unit_of_symbol.get(name)) {
                _.units_reached_together.append(UnitPair{ first: first, second: unit_id })?;
            } else { _.units.unit_of_symbol.put(name, unit_id)?; }
        }
    }
    fn has_enums_alone(sym: SymbolId): bool {
        const decls = _.bound.symbol(sym).decls;
        for (d of decls) { switch (d) { .Enum => {}, else => return false, } }
        return true;
    }
    fn is_name_of_enums_alone(sym: SymbolId): bool {
        if (!_.is_stable(sym)) return false;
        if (!_.has_enums_alone(sym)) return false;
        const exported = _.bound.symbol(sym).export_symbol;
        if (exported == NO_SYMBOL) return true;
        return _.has_enums_alone(exported);
    }
    fn add_part_of_object(*_, statement: StmtId)! {
        if (statement >= _.hir.stmts.len) return;
        const loc = _.hir.stmts[statement].loc;
        let empty_syms: [0]SymbolId = undefined;
        const unit_id = _.add_part(Part{ .Statement = statement }, TextRange{ start: loc.pos, end: loc.end }, empty_syms[0..0])?;
        _.units.modules.items[@as(usize, _.module_idx)].parts_of_object.append(unit_id)?;
    }
    fn stands_in_front_of_variable(reference: ExprId): bool {
        const graph = _.input.graph;
        const found_member = _.find_member_read_from(reference);
        if (m := found_member) {
            if (_.is_called(m.member)) return false;
            if (graph.member_binding(_.file, m.member) != null) return false;
            const mem = graph.member(_.file, m.member);
            if (mv := mem) { return switch (mv) { .Binding => true, else => false, }; }
        }
        return false;
    }
    fn begins_as_empty_object(object: SymbolId): bool {
        const init_val = _.bound.binding_initializer(_.hir, object);
        return switch (init_val) {
            .Expression value => {
                const inner = _.hir.skip_type_assertions(value);
                if (inner >= _.hir.exprs.len) return false;
                return switch (_.hir.exprs[inner].kind) { .Object props => props.len == 0, else => false, };
            },
            else => false,
        };
    }
    fn add_fill_of_namespace(*_, removable: *const Removable, statement: StmtId): bool! {
        const ns_opt = _.find_namespace_filled_by(removable, statement);
        if (ns_opt == null) return false;
        const namespace_sym = ns_opt.?;
        const loc = _.hir.stmts[statement].loc;
        let empty_syms: [0]SymbolId = undefined;
        const fill = _.add_part(Part{ .Statement = statement }, TextRange{ start: loc.pos, end: loc.end }, empty_syms[0..0])?;
        const is_exported = _.bound.is_named_by_export(namespace_sym)
            || _.bound.symbol(namespace_sym).export_symbol != NO_SYMBOL;
        const unit_id = _.units.unit_of_symbol.get(namespace_sym).?;
        const prev = _.units.fills_of_namespaces.get(namespace_sym);
        _.units.fills_of_namespaces.put(namespace_sym, fill)?;
        if (is_exported || prev != null) {
            _.units_reached_together.append(UnitPair{ first: unit_id, second: fill })?;
            if (p := prev) { _.units_reached_together.append(UnitPair{ first: unit_id, second: p })?; } } return true;
    }
    fn find_namespace_filled_by(removable: *const Removable, statement: StmtId): SymbolId? {
        if (statement >= _.hir.stmts.len) return null;
        const expr = switch (_.hir.stmts[statement].kind) { .Expr e => e, else => return null, };
        const skipped = _.hir.skip_type_assertions(expr);
        if (skipped >= _.hir.exprs.len) return null;
        const call_id = switch (_.hir.exprs[skipped].kind) { .Call cid => cid, else => return null, };
        if (call_id >= _.hir.calls.len) return null;
        const call = _.hir.calls[call_id];
        if (call.chain != .No || call.args.len != 2) return null;
        const helper_opt = _.input.known_helpers.known_callee_helper(_.file, call.callee);
        if (helper_opt == null || helper_opt.? != .Export) return null;
        const object = _.hir.skip_type_assertions(_.hir.id_at(call.args, 0));
        const getters = _.hir.skip_type_assertions(_.hir.id_at(call.args, 1));
        if (object >= _.hir.exprs.len || getters >= _.hir.exprs.len) return null;
        switch (_.hir.exprs[object].kind) { .Ident => {}, else => return null, }
        switch (_.hir.exprs[getters].kind) { .Object => {}, else => return null, }
        const namespace_sym = switch (_.bound.binding(object)) {
            .Symbol s => s,
            else => return null,
        };
        const unit_opt = _.units.unit_of_symbol.get(namespace_sym);
        if (unit_opt == null) return null;
        const declared = &_.units.units.items[@as(usize, unit_opt.?)];
        const is_declarator = switch (declared.part) { .Declarator => true, else => false, };
        if (is_declarator
            && _.begins_as_empty_object(namespace_sym)
            && declared.region_around == _.region
            && removable.stored_value(getters))
        {
            return namespace_sym;
        }
        return null;
    }
    fn add_stored_name(node: ExprId, names: *std.array_list.Managed(Atom)): bool! {
        const graph = _.input.graph;
        const mem_opt = graph.member(_.file, node);
        if (mem_opt == null) return false;
        return switch (mem_opt.?) {
            .Variable exp_id => {
                const exp = graph.synthetic_export(exp_id);
                const own_mod = _.units.modules.items[@as(usize, _.module_idx)].module;
                const is_own = module_ref_eql(exp.module, own_mod);
                if (is_own) { names.append(exp.name)?; } return is_own;
            },
            .Undefined => true,
            else => false,
        };
    }
    fn collect_stored_names(
        removable: *const Removable,
        start_expr: ExprId,
        names: *std.array_list.Managed(Atom),
        class_checks_out: *(ClassChecksEntry?),
    ): bool! {
        let expression = _.hir.skip_type_assertions(start_expr);
        if (expression >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[expression].kind) {
            .Call cid => {
                if (!_.add_stored_name(expression, names)?) return false;
                if (cid < _.hir.calls.len) {
                    const args = _.hir.calls[cid].args;
                    let i: u32 = 1;
                    while (i < args.len) : (i += 1) {
                        const op_expr = _.hir.id_at(args, i);
                        if (!removable.stored_value(op_expr)) return false;
                    }
                }
                return true;
            },
            else => {},
        }
        let has_store = false;
        while (expression < _.hir.exprs.len) {
            switch (_.hir.exprs[expression].kind) {
                .Assign assign => {
                    if (assign.has_op) break;
                    if (!_.add_stored_name(_.hir.skip_type_assertions(assign.target), names)?) { return false; } has_store = true;
                    expression = _.hir.skip_type_assertions(assign.value);
                },
                else => break,
            }
        }
        if (!has_store || removable.stored_value(expression)) { return has_store; }
        if (expression >= _.hir.exprs.len) return false;
        const cls = switch (_.hir.exprs[expression].kind) { .Class c => c, else => return false, };
        if (checks := removable.find_class_checks(cls)) {
            class_checks_out.* = ClassChecksEntry{ cls: cls, checks: checks };
            return true;
        }
        return false;
    }
    fn add_export_store_part(*_, removable: *const Removable, statement: StmtId)! {
        if (statement >= _.hir.stmts.len) return;
        let expression: ExprId = NO_EXPR;
        switch (_.hir.stmts[statement].kind) { .Expr e => expression = e, else => { return; }, }
        let names = std.array_list.Managed(Atom).init(_.allocator);
        defer names.deinit();
        let class_checks: ClassChecksEntry? = null;
        if (!_.collect_stored_names(removable, expression, &names, &class_checks)?) {
            if (class_checks != null) { class_checks.?.checks.~init(); } return;
        }
        const loc = _.hir.stmts[statement].loc;
        const part = Part{ .Statement = statement };
        const written_at = TextRange{ start: loc.pos, end: loc.end };
        let empty_syms: [0]SymbolId = undefined;
        let unit_id: u32 = 0;
        if (class_checks != null) {
            const entry = class_checks.?;
            unit_id = _.add_part_with_class_checks(part, written_at, empty_syms[0..0], entry.cls, move entry.checks)?;
        } else { unit_id = _.add_part(part, written_at, empty_syms[0..0])?; }
        const mod_units = &_.units.modules.items[@as(usize, _.module_idx)];
        if (names.items.len == 0) { mod_units.parts_of_object.append(unit_id)?; } for (n of names.items) {
            const gop = mod_units.stores.getOrPut(n)?;
            if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(u32).init(_.allocator); }
            gop.value_ptr.append(unit_id)?;
        }
    }
    fn add_class_unit(*_, cls: ClassId)! {
        if (cls >= _.hir.classes.len) return;
        const unit_id: u32 = @intCast(_.units.units.items.len);
        let funcs = std.array_list.Managed(FnId).init(_.allocator);
        defer funcs.deinit();
        let local_pieces = std.array_list.Managed(Piece).init(_.allocator);
        defer local_pieces.deinit();
        const members = _.hir.classes[cls].members;
        let i: u32 = 0;
        while (i < members.len) : (i += 1) {
            const mid = _.hir.id_at(members, i);
            if (mid >= _.hir.members.len) continue;
            const member = _.hir.members[mid];
            let has_function = false;
            switch (member.kind) {
                .Method, .Getter, .Setter, .Constructor => {
                    has_function = member.func != NO_FN
                        && member.func < _.hir.fns.len
                        && _.hir.has_body(_.hir.fns[member.func]);
                },
                .StaticBlock => { return; },
                .Property => { if ((member.flags & FLAG_STATIC) != 0) return; },
                else => {},
            }
            const is_computed = switch (member.key) { .Computed => true, else => false, };
            if (has_function && !is_computed && _.find_private_name_of_function(mid) == null) {
                funcs.append(member.func)?;
                local_pieces.append(Piece{
                    written_at: TextRange{ start: member.loc.pos, end: member.loc.end },
                    unit: unit_id,
                    enclosing: null,
                })?;
            }
        }
        const inner_name = _.bound.inner_class_symbol(cls);
        if (inner_name != NO_SYMBOL) { _.units.unit_of_inner_name.put(inner_name, unit_id)?; }
        _.units.unit_of_class.put(cls, unit_id)?;
        const part = Part{ .ClassBodies = may_test_instances_itself(_.hir, cls) };
        const added_id = _.add_unit(part)?;
        for (f of funcs.items) { _.units.units.items[@as(usize, added_id)].functions.append(f)?; }
        for (p of local_pieces.items) { _.pieces.append(p)?; }
    }
    fn add_function_constant(*_, declaration: VarDeclId)! {
        if (declaration >= _.hir.var_decls.len) return;
        const node = _.hir.var_decls[declaration];
        if (node.init == NO_EXPR || (node.flags & FLAG_AMBIENT) != 0) return;
        const initializer = _.hir.skip_type_assertions(node.init);
        if (initializer >= _.hir.exprs.len) return;
        let func: FnId = NO_FN;
        switch (_.hir.exprs[initializer].kind) { .Fn f => func = f, else => { return; }, }
        const is_ident = if (node.pat < _.hir.pats.len) switch (_.hir.pats[node.pat].kind) {
            .Ident => true,
            else => false,
        } else false;
        const is_constant = node.kind == .Const && is_ident;
        const is_stable_val = switch (_.bound.initialized_binding(node.pat)) {
            .Symbol sym => _.is_stable(sym),
            else => false,
        };
        if (is_constant && is_stable_val) {
            _.add_function_unit(func, TextRange{ start: _.hir.exprs[initializer].pos, end: _.hir.exprs[initializer].end })?;
        }
    }
    fn collect_units_among_statements(*_, statements: IdRange, removable: (*const Removable)?, has_decorators: bool)! {
        const decisions = &_.input.files.analysis(_.file).decisions;
        let i: u32 = 0;
        while (i < statements.len) : (i += 1) {
            const statement = _.hir.id_at(statements, i);
            if (decisions.is_dead_stmt(statement)) continue;
            if (_.input.graph.erased(_.file, statement)) {
                if (!_.input.graph.wrapped_holds_modules(_.file, statement)) { _.add_part_of_object(statement)?; } continue;
            }
            if (statement >= _.hir.stmts.len) continue;
            const stmt_node = _.hir.stmts[statement];
            switch (stmt_node.kind) {
                .Fn func => {
                    if (func < _.hir.fns.len) {
                        const fn_node = _.hir.fns[func];
                        const has_code = _.hir.has_body(fn_node) && (fn_node.flags & FLAG_AMBIENT) == 0;
                        if (has_code && _.is_stable(_.bound.declared_symbol(Decl{ .Fn = func }))) {
                            _.add_function_unit(func, TextRange{ start: stmt_node.loc.pos, end: stmt_node.loc.end })?;
                        }
                    }
                },
                .Var decls => {
                    let j: u32 = 0;
                    while (j < decls.len) : (j += 1) {
                        const decl_id = _.hir.id_at(decls, j);
                        let is_part = false;
                        if (rem := removable) { is_part = _.add_declarator_part(rem, decl_id)?; }
                        if (!is_part) { _.add_function_constant(decl_id)?; } } }, .Class cls => {
                    if (cls >= _.hir.classes.len) continue;
                    const is_ambient = (_.hir.classes[cls].flags & FLAG_AMBIENT) != 0;
                    const cls_sym = _.bound.declared_symbol(Decl{ .Class = cls });
                    if (is_ambient || !_.is_stable(cls_sym)) continue;
                    const is_one_part = _.is_name_of_one_part(cls_sym);
                    let checks_opt: ClassChecks? = null;
                    if (rem := removable) { checks_opt = rem.find_class_checks(cls); } if (is_one_part && checks_opt != null) {
                        _.add_class_part(cls, TextRange{ start: stmt_node.loc.pos, end: stmt_node.loc.end }, move checks_opt.?)?;
                    } else {
                        if (checks_opt != null) { checks_opt.?.~init(); }
                        if (!has_decorators) { _.add_class_unit(cls)?; } } }, .Expr, .Enum, .ExportDefault => {
                    const members = _.input.known_objects(&_.known_members);
                    let is_enum_known_whole = false;
                    let may_run_setter = false;
                    switch (stmt_node.kind) {
                        .Enum enum_id => {
                            is_enum_known_whole = members.knows_every_member(_.file, enum_id);
                            may_run_setter = members.stores_under_name_laid_on_object_prototype(_.file, enum_id);
                        },
                        else => {},
                    }
                    if (rem := removable) {
                        if (!may_run_setter && (is_enum_known_whole || rem.statement(statement))) {
                            _.add_statement_part(statement)?;
                        } else if (!_.add_fill_of_namespace(rem, statement)?) { _.add_export_store_part(rem, statement)?; }
                    }
                },
                else => {},
            }
        }
    }
    fn add_inner_module(*_, callback: FnId, removable: (*const Removable)?, has_decorators: bool)! {
        if (callback >= _.hir.fns.len) return;
        let written_at: TextRange? = null;
        switch (_.hir.fns[callback].body) {
            .Block stmts => {
                if (stmts.len > 0) {
                    const first_id = _.hir.id_at(stmts, 0);
                    const last_id = _.hir.id_at(stmts, stmts.len - 1);
                    if (first_id < _.hir.stmts.len && last_id < _.hir.stmts.len) {
                        written_at = TextRange{ start: _.hir.stmts[first_id].loc.pos, end: _.hir.stmts[last_id].loc.end, };
                    }
                }
            },
            .Expr val => {
                if (val < _.hir.exprs.len) {
                    written_at = TextRange{ start: _.hir.exprs[val].pos, end: _.hir.exprs[val].end };
                }
            },
            .None => {},
        }
        const index: u32 = @intCast(_.units.modules.items.len);
        const unit_id = _.add_unit(Part{ .InnerModule = index })?;
        _.units.units.items[@as(usize, unit_id)].functions.append(callback)?;
        if (wa := written_at) { _.add_piece(wa, unit_id)?; }
        const mod_ref = ModuleRef{ .Inner = InnerModuleRef{ file: _.file, callback: callback } };
        _.units.modules.append(ModuleUnits.init(_.allocator, mod_ref, unit_id + 1))?;
        _.units.inner_modules.put(callback, index)?;
        switch (_.hir.fns[callback].body) {
            .Block stmts => {
                _.region = unit_id + 1;
                _.module_idx = index;
                _.collect_units_among_statements(stmts, removable, has_decorators)?;
                _.region = TOP_LEVEL;
                _.module_idx = 0;
            },
            else => {},
        }
    }
    fn link_pieces(*_)! {
        sort_pieces_by_start_desc_end(_.pieces.items);
        let open = std.array_list.Managed(u32).init(_.allocator);
        defer open.deinit();
        let idx: usize = 0;
        while (idx < _.pieces.items.len) : (idx += 1) {
            const start = _.pieces.items[idx].written_at.start;
            while (open.items.len > 0) {
                const outer = open.items[open.items.len - 1];
                if (_.pieces.items[@as(usize, outer)].written_at.end <= start) {
                    * = open.pop();
                } else { break; }
            }
            if (open.items.len > 0) {
                _.pieces.items[idx].enclosing = open.items[open.items.len - 1];
            } else { _.pieces.items[idx].enclosing = null; }
            open.append(@intCast(idx))?;
        }
    }
    fn collect_units(*_)! {
        if (_.bound.has_eval_scopes()) return;
        let has_decorators = false;
        for (m of _.hir.modifiers) {
            switch (m.kind) {
                .Decorator => { has_decorators = true; break; },
                else => {},
            }
        }
        const is_counted = _.input.counts_executions
            && _.input.sources.is_in_coverage_report(_.file);
        let removable_val: Removable? = null;
        if (!is_counted) { removable_val = Removable.create(_.allocator, _.input.removable); }
        const removable_ptr: (*const Removable)? = if (removable_val != null) &removable_val.? else null;
        _.collect_units_among_statements(_.hir.body, removable_ptr, has_decorators)?;
        for (callback of _.input.graph.inner_modules(_.file)) {
            _.add_inner_module(callback, removable_ptr, has_decorators)?;
        }
        _.collect_function_units(has_decorators)?;
        _.link_pieces()?;
        _.place_units()?;
        _.list_class_expressions_in_parts()?;
    }
    fn list_class_expressions_in_parts(*_)! {
        let idx: u32 = 0;
        while (idx < _.hir.classes.len) : (idx += 1) {
            if (idx >= _.bound.class_owner.len) continue;
            const written = switch (_.bound.class_owner[idx]) { .Expr e => e, else => continue, };
            const reg = _.region_of(written);
            if (reg == 0) continue;
            const unit_id = reg - 1;
            if (unit_id >= _.units.units.items.len) continue;
            switch (_.units.units.items[@as(usize, unit_id)].part) {
                .Declarator, .Class, .Statement => {
                    _.units.class_expressions_in_parts.append(UnitClassPair{ unit: unit_id, cls: idx, })?;
                },
                else => {},
            }
        }
    }
    fn region_of(expression: ExprId): u32 {
        if (expression >= _.hir.exprs.len) return TOP_LEVEL;
        const position = _.hir.exprs[expression].pos;
        if (_.has_compiled_components) { return _.region_below(_.bound.parent_of_expr(expression), position, null); }
        return _.region_outside(position, null);
    }
    fn region_below(start_parent: Parent, start_pos: u32, unit: u32?): u32 {
        let parent = start_parent;
        let position = start_pos;
        while (true) {
            switch (parent) {
                .Expr above => {
                    if (above < _.hir.exprs.len) { position = _.hir.exprs[above].pos; } parent = _.bound.parent_of_expr(above);
                },
                .Prop p => {
                    parent = if (p < _.bound.prop_owner.len)
                        Parent{ .Expr = _.bound.prop_owner[p] }
                    else
                        .None;
                },
                .PropKey p => {
                    parent = if (p < _.bound.prop_owner.len)
                        Parent{ .Expr = _.bound.prop_owner[p] }
                    else
                        .None;
                },
                .MethodKey p => {
                    parent = if (p < _.bound.prop_owner.len)
                        Parent{ .Expr = _.bound.prop_owner[p] }
                    else
                        .None;
                },
                .PatPropDefault p => {
                    parent = if (p < _.hir.pat_props.len)
                        _.parent_of_pattern(_.hir.pat_props[p].value)
                    else
                        .None;
                },
                .PatKey p => {
                    parent = if (p < _.hir.pat_props.len)
                        _.parent_of_pattern(_.hir.pat_props[p].value)
                    else
                        .None;
                },
                .PatElemDefault e => {
                    parent = if (e < _.hir.pat_elems.len)
                        _.parent_of_pattern(_.hir.pat_elems[e].pat)
                    else
                        .None;
                },
                .Stmt stmt => {
                    if (stmt == NO_STMT) return _.region_outside(position, unit);
                    parent = _.bound.parent_of_stmt(stmt);
                },
                .VarInit v => {
                    parent = if (v < _.bound.var_stmt.len)
                        Parent{ .Stmt = _.bound.var_stmt[v] }
                    else
                        .None;
                },
                .Case c => {
                    parent = if (c < _.bound.case_stmt.len)
                        Parent{ .Stmt = _.bound.case_stmt[c] }
                    else
                        .None;
                },
                .ParamDefault p => {
                    parent = if (p < _.bound.param_fn.len)
                        Parent{ .FnBody = _.bound.param_fn[p] }
                    else
                        .None;
                },
                .FnBody func => {
                    if (own_u := _.units.unit_of_function.get(func)) {
                        if (unit == null || unit.? != own_u) { return own_u + 1; } } if (_.units.inner_modules.contains(func)) {
                        parent = .None;
                    } else if (func < _.bound.fns.len) {
                        switch (_.bound.fns[func].owner) {
                            .Expr written => parent = Parent{ .Expr = written },
                            .Stmt declared => {
                                if (declared < _.hir.stmts.len) { position = _.hir.stmts[declared].loc.pos; }
                                parent = _.bound.parent_of_stmt(declared);
                            },
                            .Member member => {
                                if (member < _.hir.members.len) { position = _.hir.members[member].loc.pos; } parent = .None;
                            },
                            else => parent = .None,
                        }
                    } else { parent = .None; }
                },
                .None => return _.region_outside(position, unit),
            }
        }
    }
    fn parent_of_pattern(start_pat: PatId): Parent {
        let pattern = start_pat;
        while (pattern < _.bound.pat_parent.len) {
            switch (_.bound.pat_parent[pattern]) {
                .Prop outer => pattern = outer,
                .Elem outer => pattern = outer,
                .Var decl_id => return Parent{ .VarInit = decl_id },
                .Param param_id => return Parent{ .ParamDefault = param_id },
                .None => return .None,
            }
        }
        return .None;
    }
    fn region_outside(position: u32, unit: u32?): u32 {
        if (position == REACT_COMPILER_POSITION) return TOP_LEVEL;
        const following = partition_point_pieces(_.pieces.items, position);
        if (following == 0) return TOP_LEVEL;
        let candidate: usize? = following - 1;
        while (idx := candidate) {
            const piece = _.pieces.items[idx];
            if (position < piece.written_at.end && (unit == null || unit.? != piece.unit)) { return piece.unit + 1; }
            if (enc := piece.enclosing) {
                candidate = @as(usize, enc);
            } else { candidate = null; }
        }
        return TOP_LEVEL;
    }
    fn module_at(start_region: u32): ModuleRef {
        let reg = start_region;
        while (reg != TOP_LEVEL) {
            if (index := _.units.find_module_with_body(reg)) { return _.units.modules.items[index].module; }
            reg = _.units.units.items[@as(usize, reg - 1)].region_around;
        }
        return ModuleRef{ .File = _.file };
    }
    fn add_interest(*_, expression: ExprId, interest: Interest)! {
        let reg = _.region_of(expression);
        if (_.keeps_declaration_of_file(interest)) { reg = _.region_below_body(reg); }
        _.units.interests.items[@as(usize, reg)].append(interest)?;
    }
    fn find_parent(expression: ExprId): ParentResult {
        let outermost = expression;
        while (true) {
            const p = _.bound.parent_of_expr(outermost);
            switch (p) {
                .Expr parent_expr => {
                    if (op := _.hir.type_assertion_operand(parent_expr)) {
                        if (op == outermost) { outermost = parent_expr; continue; }
                    }
                    return ParentResult{ expr: outermost, parent: p };
                },
                else => return ParentResult{ expr: outermost, parent: p },
            }
        }
    }
    fn is_only_read_expr(member: ExprId): bool { return is_only_read(_.hir, _.bound, member); }
    fn is_plain_store(member: ExprId): bool {
        const parent = switch (_.bound.parent_of_expr(member)) {
            .Expr p => p,
            else => return false,
        };
        if (parent >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[parent].kind) { .Assign assign => !assign.has_op && assign.target == member, else => false, };
    }
    fn is_called(callee: ExprId): bool {
        const pr = _.find_parent(callee);
        const user = switch (pr.parent) { .Expr u => u, else => return false, };
        if (user >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[user].kind) {
            .Call cid => cid < _.hir.calls.len && _.hir.calls[cid].callee == pr.expr,
            .TaggedTemplate cid => cid < _.hir.calls.len && _.hir.calls[cid].callee == pr.expr,
            else => false,
        };
    }
    fn find_member_read_from(holder: ExprId): MemberReadResult? {
        let node = holder;
        while (true) {
            const parent = switch (_.bound.parent_of_expr(node)) {
                .Expr p => p,
                else => return null,
            };
            if (parent >= _.hir.exprs.len) return null;
            switch (_.hir.exprs[parent].kind) {
                .As, .Satisfies, .AsConst, .NonNull => node = parent,
                .Dot, .Index => {
                    if (mk := _.hir.member_key(parent)) {
                        switch (mk.key) {
                            .Name name => {
                                if (mk.object == node && _.is_only_read_expr(parent)) {
                                    return MemberReadResult{ member: parent, name: name };
                                }
                            },
                            else => {},
                        }
                    }
                    return null;
                },
                else => return null,
            }
        }
    }
    fn interest_in_module_object(module: ModuleRef, holder: ExprId): Interest {
        if (mr := _.find_member_read_from(holder)) { return _.interest_in_member_of_module(module, mr.member, mr.name); }
        return Interest{ .EveryExport = module };
    }
    fn interest_in_member_of_module(module: ModuleRef, member: ExprId, name: Atom): Interest {
        const binding_opt = _.input.graph.member_binding(_.file, member);
        let variable: Sym? = null;
        if (b := binding_opt) {
            switch (b) { .Variable v => { if (_.input.makes_executable) { variable = v; } }, else => {}, }
        }
        const called = _.is_called(member);
        if (v := variable) {
            if (called) {
                return Interest{ .CalledBoundExport = CalledBoundExportInterest{ module: module, name: name, variable: v } };
            }
            return Interest{ .BoundExport = ExportInterest{ module: module, name: name } };
        }
        if (called) { return Interest{ .CalledExport = ExportInterest{ module: module, name: name } }; }
        return Interest{ .Export = ExportInterest{ module: module, name: name } };
    }
    fn is_read_off_object(member: ExprId): bool {
        const graph = _.input.graph;
        if (graph.member_binding(_.file, member) != null) return false;
        const mem_opt = graph.member(_.file, member);
        if (mem_opt == null) return true;
        return switch (mem_opt.?) { .OnObject => true, else => false, };
    }
    fn add_module_of_object_read(*_, reference: ExprId, interest: Interest)! {
        let mod_opt: ModuleRef? = null;
        switch (interest) {
            .Export e => mod_opt = e.module,
            .CalledExport e => mod_opt = e.module,
            else => {},
        }
        if (module := mod_opt) {
            if (mr := _.find_member_read_from(reference)) {
                if (_.is_read_off_object(mr.member)) { _.add_interest(reference, Interest{ .Evaluation = module })?; }
            }
        }
    }
    fn add_names_read_from_awaited_import(module: ModuleRef, call: ExprId, interests: *std.array_list.Managed(Interest)): bool! {
        const awaited = switch (_.bound.parent_of_expr(call)) {
            .Expr e => e,
            else => return false,
        };
        if (awaited >= _.hir.exprs.len) return false;
        switch (_.hir.exprs[awaited].kind) { .Await => {}, else => return false, }
        const first = interests.items.len;
        if (_.find_member_read_from(awaited) != null) {
            interests.append(_.interest_in_module_object(module, awaited))?;
        } else {
            const decl_id = switch (_.bound.parent_of_expr(awaited)) {
                .VarInit d => d,
                else => return false,
            };
            if (decl_id >= _.hir.var_decls.len) return false;
            const pat = _.hir.var_decls[decl_id].pat;
            if (pat >= _.hir.pats.len) return false;
            const props = switch (_.hir.pats[pat].kind) { .Object p => p, else => return false, };
            let i: u32 = 0;
            while (i < props.len) : (i += 1) {
                const pid = _.hir.id_at(props, i);
                if (pid >= _.hir.pat_props.len) { interests.shrinkRetainingCapacity(first); return false; }
                const prop = _.hir.pat_props[pid];
                switch (prop.key) {
                    .Name name => {
                        if (!prop.is_rest) {
                            interests.append(Interest{ .Export = ExportInterest{ module: module, name: name } })?;
                        } else { interests.shrinkRetainingCapacity(first); return false; }
                    },
                    else => { interests.shrinkRetainingCapacity(first); return false; },
                }
            }
        }
        interests.append(Interest{ .CalledExport = ExportInterest{ module: module, name: KNOWN_THEN } })?;
        return true;
    }
    fn is_object_of_bound_member(object: ExprId): bool {
        const pr = _.find_parent(object);
        const access = switch (pr.parent) { .Expr a => a, else => return false, };
        const mk_opt = _.hir.member_key(access);
        if (mk_opt == null || mk_opt.?.object != pr.expr) return false;
        const mem_opt = _.input.graph.member(_.file, access);
        if (m := mem_opt) { return switch (m) { .OnObject => false, else => true, }; }
        return false;
    }
    fn interest_in_import(binding: ImportBinding, reference: ExprId?, imported_from: ModuleRef?): Interest? {
        return switch (binding) {
            .Variable defined => {
                if (ref_expr := reference) {
                    const f_hir = _.input.files.hir(defined.file);
                    const f_bound = _.input.files.bound(defined.file);
                    let may_test = false;
                    if (cls := find_class_in_variable(f_hir, f_bound, defined.id)) {
                        may_test = may_test_instances_itself(f_hir, cls);
                    }
                    if (_.is_only_compared(ref_expr, may_test)) { return Interest{ .TestedBinding = defined }; }
                }
                return Interest{ .Binding = defined };
            },
            .Namespace ns => {
                if (ref_expr := reference) { return _.interest_in_module_object(ns.module, ref_expr); }
                return Interest{ .EveryExport = ns.module };
            },
            .NamespaceRead nr => Interest{ .Export = ExportInterest{ module: nr.module, name: nr.name } },
            .Synthetic exp_id => {
                const owner = _.input.graph.synthetic_export(exp_id).module;
                const accessed = if (imported_from != null) imported_from.? else owner;
                return Interest{ .Name = NameInterest{ export_id: exp_id, accessed: accessed } };
            },
            .CapturedBuiltin cb => {
                const owner = _.input.graph.synthetic_export(cb.export_id).module;
                const accessed = if (imported_from != null) imported_from.? else owner;
                return Interest{ .Name = NameInterest{ export_id: cb.export_id, accessed: accessed } };
            },
            .Exports module => {
                if (ref_expr := reference) {
                    if (_.is_object_of_bound_member(ref_expr)) { return Interest{ .Evaluation = module }; }
                }
                return Interest{ .EveryExport = module };
            },
            else => null,
        };
    }
    fn find_module_imported_from_self(sym: SymbolId): ModuleRef? { return find_module_imported_from(_.input, _.file, sym); }
    fn find_use_of_import(sym: SymbolId): Interest? {
        const mod_opt = _.find_module_imported_from_self(sym);
        if (mod_opt == null) return null;
        if (quiet := find_quiet_file(_.input.graph, mod_opt.?)) { return Interest{ .UsedImport = quiet }; } return null;
    }
    fn find_file_between(binding: ImportBinding, read_off: ModuleRef?): FileId? {
        const target = switch (binding) {
            .Namespace ns => {
                if (ns.phase != .Evaluation) return null;
                switch (ns.module) { .File f => f, else => return null, }
            },
            else => return null,
        };
        if (ro := read_off) {
            return switch (ro) {
                .File holder => if (holder != target && _.input.graph.holds_mock_in_variable(target)) holder else null,
                else => null,
            };
        }
        return null;
    }
    fn find_name_read_off_file_between(sym: SymbolId, binding: ImportBinding): FileAtomPair? {
        switch (binding) { .Namespace => {}, else => return null, }
        const holder_opt = _.find_file_between(binding, _.find_module_imported_from_self(sym));
        if (holder_opt == null) return null;
        const decls = _.bound.symbol(sym).decls;
        if (decls.len != 1) return null;
        const name: Atom = switch (decls[0]) {
            .ImportSpec spec => _.hir.import_specs[spec].imported,
            .ImportDefault => KNOWN_DEFAULT,
            else => return null,
        };
        return FileAtomPair{ file: holder_opt.?, atom: name };
    }
    fn interest_in_symbol(*_, sym: SymbolId, reference: ExprId?): (Interest?)! {
        const binding = _.input.graph.import_binding(_.file, sym);
        return _.interest_in_symbol_bound_as(sym, binding, reference);
    }
    fn interest_in_symbol_bound_as(*_, sym: SymbolId, binding: ImportBinding, reference: ExprId?): (Interest?)! {
        if (view := _.input.graph.holder(_.file, sym)) {
            if (reference != null) return null;
            return Interest{ .EveryExport = module_of_view(view) };
        }
        return switch (binding) {
            .Local => {
                const unit_opt = if (reference != null)
                    _.find_unit_of_reference(sym)?
                else
                    _.units.find_unit(_.hir, _.bound, sym);
                if (unit_opt == null) return null;
                const unit_id = unit_opt.?;
                let only_compared = false;
                if (ref_expr := reference) {
                    switch (_.units.units.items[@as(usize, unit_id)].part) {
                        .ClassBodies may_test => { only_compared = _.is_only_compared(ref_expr, may_test); },
                        else => {},
                    }
                }
                if (only_compared) return null;
                return Interest{ .Unit = unit_id };
            },
            else => _.interest_in_import(binding, reference, _.find_module_imported_from_self(sym)),
        };
    }
    fn find_data_variable(sym: SymbolId): Sym? {
        const members = _.input.known_objects(&_.known_members);
        return members.find_data_variable(Sym{ file: _.file, id: sym });
    }
    fn interest_in_known_object(holder: ExprId): KnownObjectInterestResult {
        const members = _.input.known_objects(&_.known_members);
        let link = holder;
        while (true) {
            const pr = _.find_parent(link);
            const access = switch (pr.parent) { .Expr a => a, else => break, };
            const mk = _.hir.member_key(access);
            if (mk == null || mk.?.object != pr.expr) break;
            if (read := members.find_data_read(_.file, access)) {
                return KnownObjectInterestResult{
                    found: true,
                    interest: Interest{ .KnownMember = read.object },
                };
            }
            link = access;
        }
        const pr2 = _.find_parent(holder);
        const access2 = switch (pr2.parent) {
            .Expr a => a,
            else => {
                if (enumeration := members.find_lookup(_.file, holder)) {
                    return KnownObjectInterestResult{
                        found: true,
                        interest: Interest{ .Lookup = enumeration },
                    };
                }
                return KnownObjectInterestResult{ found: false, interest: null };
            },
        };
        const mk2 = _.hir.member_key(access2);
        const is_object = mk2 != null && mk2.?.object == pr2.expr;
        if (is_object) {
            if (read := members.find_read(_.file, access2)) {
                const inter: Interest? = switch (read.validity) {
                    .Always => null,
                    .WhileObjectIsNotHandedOn => Interest{ .KnownMember = read.object },
                };
                return KnownObjectInterestResult{ found: true, interest: inter };
            }
        }
        if (enumeration := members.find_lookup(_.file, holder)) {
            return KnownObjectInterestResult{
                found: true,
                interest: Interest{ .Lookup = enumeration },
            };
        }
        if (is_object && members.find_enum(_.file, access2) != null) { return _.interest_in_known_object(access2); }
        return KnownObjectInterestResult{ found: false, interest: null };
    }
    fn interest_in_member_of_plain_name(holder: ExprId): KnownObjectInterestResult {
        const pr = _.find_parent(holder);
        const access = switch (pr.parent) {
            .Expr a => a,
            else => return KnownObjectInterestResult{ found: false, interest: null },
        };
        const mk = _.hir.member_key(access);
        if (mk == null || mk.?.object != pr.expr) { return KnownObjectInterestResult{ found: false, interest: null }; }
        const members = _.input.known_objects(&_.known_members);
        if (members.find_enum(_.file, access) != null) { return _.interest_in_known_object(access); }
        return KnownObjectInterestResult{ found: false, interest: null };
    }
    fn add_name_that_is_no_expression(*_, sym: SymbolId)! {
        if (is_enum_symbol(_.bound, sym)) {
            _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .HandedOnObject = Sym{ file: _.file, id: sym } })?;
        }
        if (use_imp := _.find_use_of_import(sym)) { _.units.interests.items[@as(usize, TOP_LEVEL)].append(use_imp)?; }
        if (inter := _.interest_in_symbol(sym, null)?) { _.units.interests.items[@as(usize, TOP_LEVEL)].append(inter)?; }
    }
    fn add_references(*_)! {
        const decisions = &_.input.files.analysis(_.file).decisions;
        const graph = _.input.graph;
        let imports_quiet_file = false;
        for (req of graph.requests(_.file)) {
            if (find_quiet_file(graph, req.target) != null) { imports_quiet_file = true; break; }
        }
        const imports = graph.import_bindings(_.file);
        const has_enums = _.hir.enums.len > 0;
        const names_known_objects = has_enums || graph.kind(_.file) == .Data;
        let ref_idx: u32 = 0;
        while (ref_idx < _.hir.exprs.len) : (ref_idx += 1) {
            switch (_.hir.exprs[ref_idx].kind) { .Ident => {}, else => continue, }
            if (!_.bound.is_evaluated_ident(ref_idx) || decisions.is_dead_expr(ref_idx)) { continue; }
            const sym = switch (_.bound.binding(ref_idx)) {
                .Symbol s => s,
                else => continue,
            };
            if (_.bound.is_in_type_query(ref_idx)) continue;
            const names_spread = graph.names_of_namespace_spread(_.file, ref_idx);
            if (spread_list := names_spread) {
                for (entry of spread_list) {
                    const read_sym = entry.symbol;
                    if (u_imp := _.find_use_of_import(read_sym)) { _.add_interest(ref_idx, u_imp)?; }
                    if (inter := _.interest_in_symbol(read_sym, null)?) { _.add_interest(ref_idx, inter)?; }
                    if (fill := _.units.fills_of_namespaces.get(read_sym)) {
                        _.add_interest(ref_idx, Interest{ .Piece = fill })?;
                    }
                }
            }
            if (fill := _.units.fills_of_namespaces.get(sym)) {
                if (names_spread == null && !_.stands_in_front_of_variable(ref_idx)) {
                    _.add_interest(ref_idx, Interest{ .Piece = fill })?;
                }
            }
            switch (_.bound.parent_of_expr(ref_idx)) {
                .Expr parent_expr => {
                    if (read := decisions.length_of_named_text(parent_expr)) {
                        if (read.name == ref_idx && !read.name_runs_for_its_check && !_.is_called(parent_expr)) { continue; }
                    }
                },
                else => {},
            }
            if (imports_quiet_file) { if (u_imp := _.find_use_of_import(sym)) { _.add_interest(ref_idx, u_imp)?; } }
            let binding: ImportBinding = .Local;
            if (imports.len > 0 && imports[0].symbol <= sym && sym <= imports[imports.len - 1].symbol) {
                binding = graph.import_binding(_.file, sym);
            }
            const is_local = switch (binding) { .Local => true, else => false, };
            const is_plain_name = !names_known_objects && is_local;
            if (!is_plain_name) {
                if (variable := _.find_data_variable(sym)) {
                    _.add_interest(ref_idx, Interest{ .KnownVariable = variable })?;
                    continue;
                }
            }
            const known = if (is_plain_name)
                _.interest_in_member_of_plain_name(ref_idx)
            else
                _.interest_in_known_object(ref_idx);
            if (known.found) { if (inter := known.interest) { _.add_interest(ref_idx, inter)?; } continue; }
            if (has_enums && is_enum_symbol(_.bound, sym)) {
                _.add_interest(ref_idx, Interest{ .HandedOnObject = Sym{ file: _.file, id: sym } })?;
            }
            if (interest := _.interest_in_symbol_bound_as(sym, binding, ref_idx)?) {
                if (!_.add_names_read_off_namespace(sym, ref_idx, binding, interest)?) {
                    if (split_res := _.split_interest_of_heritage(ref_idx, interest)) {
                        _.units.interests.items[@as(usize, split_res.extending) + 1].append(interest)?;
                        if (needed := split_res.needed_by_definition) { _.add_interest(ref_idx, needed)?; }
                    } else if (!_.add_names_read_off_member(ref_idx, interest)?) { _.add_interest(ref_idx, interest)?; }
                    let target_mod: ModuleRef? = null;
                    switch (interest) {
                        .Export e => target_mod = e.module,
                        .CalledExport e => target_mod = e.module,
                        .BoundExport e => target_mod = e.module,
                        .CalledBoundExport e => target_mod = e.module,
                        .EveryExport m => target_mod = m,
                        else => {},
                    }
                    if (mod := target_mod) {
                        if (imp_from := _.find_module_imported_from_self(sym)) {
                            const mc1 = module_with_code(imp_from);
                            const mc2 = module_with_code(mod);
                            if (!module_ref_eql(mc1, mc2)) {
                                _.add_interest(ref_idx, Interest{ .HandedOnNamespace = mc2 })?;
                            }
                        }
                    }
                    _.add_module_of_object_read(ref_idx, interest)?;
                }
            }
            if (between := _.find_name_read_off_file_between(sym, binding)) {
                _.add_interest(
                    ref_idx,
                    Interest{ .Export = ExportInterest{ module: ModuleRef{ .File = between.file }, name: between.atom } },
                )?;
            }
        }
        for (entry of graph.import_bindings(_.file)) {
            switch (entry.binding) {
                .Synthetic => {
                    if (imp_from := _.find_module_imported_from_self(entry.symbol)) {
                        switch (imp_from) {
                            .File exporter => {
                                if (graph.has_record(exporter) && !graph.has_no_side_effects(exporter)) {
                                    if (inter := _.interest_in_symbol(entry.symbol, null)?) {
                                        switch (inter) {
                                            .Name ni => {
                                                _.units.interests.items[@as(usize, TOP_LEVEL)].append(
                                                    Interest{ .LinkedName = ni },
                                                )?;
                                            },
                                            else => {},
                                        }
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        if (_.bound.has_eval_scopes()) {
            for (entry of graph.import_bindings(_.file)) {
                if (inter := _.interest_in_symbol(entry.symbol, null)?) {
                    _.units.interests.items[@as(usize, TOP_LEVEL)].append(inter)?;
                }
            }
            for (req of graph.requests(_.file)) {
                if (quiet := find_quiet_file(graph, req.target)) {
                    _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .UsedImport = quiet })?;
                }
            }
        }
        const analysis = _.input.files.analysis(_.file);
        for (b of analysis.bindings_without_expr) {
            switch (b) {
                .Symbol sym => {
                    if (fill := _.units.fills_of_namespaces.get(sym)) {
                        _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .Piece = fill })?;
                    }
                    _.add_name_that_is_no_expression(sym)?;
                },
                else => {},
            }
        }
    }
    fn find_accessed_module(access: ExprId): ModuleRef? {
        const graph = _.input.graph;
        const mk = _.hir.member_key(access);
        if (mk == null) return null;
        const object = _.hir.skip_type_assertions(mk.?.object);
        if (object >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[object].kind) {
            .Ident => switch (_.bound.binding(object)) {
                .Symbol sym => {
                    if (view := graph.holder(_.file, sym)) { return module_of_view(view); }
                    return _.find_module_imported_from_self(sym);
                },
                else => null,
            },
            .Call => {
                if (s := graph.site(_.file, object)) { return switch (s) { .Evaluate target => target, .AsToday => null, }; }
                return null;
            },
            else => null,
        };
    }
    fn add_members(*_)! {
        const graph = _.input.graph;
        const decisions = &_.input.files.analysis(_.file).decisions;
        const read_off_import_calls = graph.members_of_import_calls(_.file);
        let access: u32 = 0;
        while (access < _.hir.exprs.len) : (access += 1) {
            switch (_.hir.exprs[access].kind) {
                .Dot, .Index => { if (decisions.is_dead_expr(access)) continue; },
                else => continue,
            }
            _.add_private_name_of_access(access)?;
            if (binary_search_u32(read_off_import_calls, access) != null) { continue; } let interest_opt: Interest? = null;
            const mem_opt = graph.member(_.file, access);
            if (mem := mem_opt) {
                switch (mem) {
                    .Variable exp_id => {
                        if (_.is_plain_store(access)) continue;
                        const owner = graph.synthetic_export(exp_id).module;
                        const acc_mod = _.find_accessed_module(access);
                        const accessed = if (acc_mod != null) acc_mod.? else owner;
                        const ni = NameInterest{ export_id: exp_id, accessed: accessed };
                        interest_opt = if (_.is_called(access))
                            Interest{ .CalledName = ni }
                        else
                            Interest{ .Name = ni };
                    },
                    .Copy exp_id => {
                        if (_.is_plain_store(access)) continue;
                        const owner = graph.synthetic_export(exp_id).module;
                        const acc_mod = _.find_accessed_module(access);
                        const accessed = if (acc_mod != null) acc_mod.? else owner;
                        const ni = NameInterest{ export_id: exp_id, accessed: accessed };
                        interest_opt = if (_.is_called(access))
                            Interest{ .CalledName = ni }
                        else
                            Interest{ .Name = ni };
                    },
                    .Binding defined => {
                        const known = _.interest_in_known_object(access);
                        if (known.found) {
                            if (known.interest == null) continue;
                            interest_opt = known.interest;
                        } else if (_.is_called(access)) {
                            const owner = ModuleRef{ .File = defined.file };
                            const acc_mod = _.find_accessed_module(access);
                        const accessed = if (acc_mod != null) acc_mod.? else owner;
                            const cbi = CalledBindingInterest{ defined: defined, accessed: accessed };
                            if (graph.member_binding(_.file, access) != null) {
                                interest_opt = Interest{ .CalledOffNamespace = cbi };
                            } else { interest_opt = Interest{ .CalledBinding = cbi }; }
                        } else { interest_opt = Interest{ .Binding = defined }; }
                    },
                    .Undefined, .Marker, .OnObject => continue,
                }
            } else {
                const mb_opt = graph.member_binding(_.file, access);
                const acc_opt = _.find_accessed_module(access);
                if (mb := mb_opt) {
                    switch (mb) {
                        .Synthetic exp_id => {
                            if (accessed := acc_opt) {
                                if (graph.shape(accessed) == .EsModule) {
                                    const ni = NameInterest{ export_id: exp_id, accessed: accessed };
                                    interest_opt = if (_.is_called(access))
                                        Interest{ .CalledName = ni }
                                    else
                                        Interest{ .Name = ni };
                                }
                            }
                        },
                        .CapturedBuiltin cb => {
                            if (accessed := acc_opt) {
                                if (graph.shape(accessed) == .EsModule) {
                                    const ni = NameInterest{ export_id: cb.export_id, accessed: accessed };
                                    interest_opt = if (_.is_called(access))
                                        Interest{ .CalledName = ni }
                                    else
                                        Interest{ .Name = ni };
                                }
                            }
                        },
                        .Namespace ns => {
                            if (accessed := acc_opt) {
                                const mc1 = module_with_code(accessed);
                                const mc2 = module_with_code(ns.module);
                                if (!module_ref_eql(mc1, mc2)) {
                                    _.add_interest(access, Interest{ .HandedOnNamespace = mc2 })?;
                                }
                            }
                            const written_on = graph.find_module_accessed(_.file, access);
                            if (holder := _.find_file_between(mb, written_on)) {
                                if (mk := _.hir.member_key(access)) {
                                    switch (mk.key) {
                                        .Name name => {
                                            _.add_interest(
                                                access,
                                                Interest{ .Export = ExportInterest{ module: ModuleRef{ .File = holder }, name: name } },
                                            )?;
                                        },
                                        else => {},
                                    }
                                }
                            }
                            if (_.is_object_of_bound_member(access)) {
                                interest_opt = Interest{ .Evaluation = ns.module };
                            } else { interest_opt = _.interest_in_import(mb, access, acc_opt); }
                        },
                        .NamespaceRead, .Exports => {
                            const written_on = graph.find_module_accessed(_.file, access);
                            if (holder := _.find_file_between(mb, written_on)) {
                                if (mk := _.hir.member_key(access)) {
                                    switch (mk.key) {
                                        .Name name => {
                                            _.add_interest(
                                                access,
                                                Interest{ .Export = ExportInterest{ module: ModuleRef{ .File = holder }, name: name } },
                                            )?;
                                        },
                                        else => {},
                                    }
                                }
                            }
                            interest_opt = _.interest_in_import(mb, access, acc_opt);
                        },
                        else => continue,
                    }
                } else { continue; }
            }
            if (interest := interest_opt) {
                _.add_module_of_object_read(access, interest)?;
                _.add_interest(access, interest)?;
            }
        }
    }
    fn has_found(required: RequiredName): bool {
        const graph = _.input.graph;
        const has_record = switch (required.module) { .File f => graph.has_record(f), else => false, };
        return required.is_found_unless_mocked
            || (has_record && graph.lists_export(required.module, required.name));
    }
    fn add_requests(*_)! {
        const graph = _.input.graph;
        const keeps_every_file = binary_search_u32(_.input.files_with_kept_imports, _.file) != null
            || graph.load_failure(_.file);
        const ns_vals = graph.namespace_values(_.file);
        for (req of graph.requests(_.file)) {
            if (req.kind() == .Require) continue;
            if (req.phase == .Defer) { _.add_file_loaded_by_call(req.target)?; } const is_file = req.target.is_file();
            if ((keeps_every_file && is_file)
                || runs_when_imported(graph, req.target)
                || contains_module_ref(ns_vals, req.target))
            {
                _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .Request = req.target })?;
            }
        }
        const folders = graph.folders_of_databases_list;
        if (folders.len > 0) {
            let is_entry = false;
            for (ep of _.input.sources.entry_points()) { if (ep.file == _.file) { is_entry = true; break; } }
            if (is_entry) {
                for (folder of folders) {
                    const folder_mod = ModuleRef{ .File = folder };
                    _.add_file_loaded_by_call(folder_mod)?;
                    _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .Evaluation = folder_mod })?;
                }
            }
        }
        for (site of _.input.files.analysis(_.file).import_sites) {
            switch (site.kind) {
                .ExportStar => {
                    if (ans := graph.find_site_answer(_.file, site.kind)) {
                        switch (ans) {
                            .Module target_mod => {
                                switch (target_mod) {
                                    .File target => {
                                        _.units.star_targets.append(target)?;
                                        if (graph.has_record(target) && graph.has_no_side_effects(target)) {
                                            _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .Star = target })?;
                                        }
                                    },
                                    else => {},
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        for (required of graph.required_names(_.file)) {
            switch (required.module) {
                .File exporter => {
                    _.units.interests.items[@as(usize, TOP_LEVEL)].append(
                        Interest{ .RequiredName = FileAtomPair{ file: exporter, atom: required.name } },
                    )?;
                },
                else => {},
            }
            if (!_.has_found(required)) {
                _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .Request = required.module })?;
            }
        }
        for (pair of graph.names_searched_behind_stars(_.file)) {
            _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .RequiredName = pair })?;
        }
        if (comp := _.input.files.compiled(_.file)) {
            for (answer of comp.implied_answers) {
                switch (answer) {
                    .File target => {
                        _.units.interests.items[@as(usize, TOP_LEVEL)].append(
                            Interest{ .EveryExport = ModuleRef{ .File = target } },
                        )?;
                    },
                    else => {},
                }
            }
        }
    }
    fn add_starts_of_workers(*_)! {
        const starts = _.input.starts_of_workers;
        const start_idx = partition_point_workers(starts, _.file);
        const decisions = &_.input.files.analysis(_.file).decisions;
        let idx = start_idx;
        while (idx < starts.len && starts[idx].file == _.file) : (idx += 1) {
            const ws = starts[idx];
            if (!decisions.is_dead_expr(ws.at)) {
                _.add_interest(ws.at, Interest{ .EveryExport = ModuleRef{ .File = ws.entry_point } })?;
            }
        }
    }
    fn find_sites(*_)! {
        const decisions = &_.input.files.analysis(_.file).decisions;
        let call: u32 = 0;
        while (call < _.hir.exprs.len) : (call += 1) {
            switch (_.hir.exprs[call].kind) { .Call => {}, else => continue, }
            if (decisions.is_dead_expr(call)) continue;
            if (s := _.input.graph.site(_.file, call)) {
                switch (s) {
                    .Evaluate target => { _.sites.append(ExprModulePair{ expr: call, module: target })?; },
                    .AsToday => {},
                }
            }
        }
        for (req_call of _.input.graph.wrapped_requests_in(_.file)) {
            if (decisions.is_dead_expr(req_call)) continue;
            if (s := _.input.graph.requested_module(_.file, req_call)) {
                switch (s) {
                    .Evaluate target => { _.sites.append(ExprModulePair{ expr: req_call, module: target })?; },
                    .AsToday => {},
                }
            }
        }
    }
    fn find_names_read_by_pattern(call: ExprId, out: *std.array_list.Managed(Atom))! {
        const pr = _.find_parent(call);
        let decl_id: VarDeclId = 0;
        switch (pr.parent) { .VarInit d => decl_id = d, else => { return; }, }
        if (decl_id >= _.hir.var_decls.len) return;
        const pat = _.hir.var_decls[decl_id].pat;
        if (pat >= _.hir.pats.len) return;
        let props = IdRange{ start: 0, len: 0 };
        switch (_.hir.pats[pat].kind) { .Object p => props = p, else => { return; }, }
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const pid = _.hir.id_at(props, i);
            if (pid < _.hir.pat_props.len) {
                switch (_.hir.pat_props[pid].key) { .Name name => out.append(name)?, else => {}, }
            }
        }
    }
    fn add_file_loaded_by_call(*_, target: ModuleRef)! {
        switch (target) {
            .File f => _.units.loaded_by_calls.append(f)?,
            .Facade f => _.units.loaded_by_calls.append(f)?,
            else => {},
        }
    }
    fn add_sites(*_)! {
        const graph = _.input.graph;
        let idx: usize = 0;
        while (idx < _.sites.items.len) : (idx += 1) {
            const pair = _.sites.items[idx];
            const call = pair.expr;
            const target = pair.module;
            const reg = _.region_of(call);
            const ref_opt = graph.find_referrer(_.file, call);
            const referrer = if (ref_opt != null) ref_opt.? else _.module_at(reg);
            const is_inner = switch (target) { .Inner => true, else => false, };
            const gives_object = !is_inner || graph.shape(target) != .EsModule;
            const is_read_as_value = gives_object && graph.is_site_read_as_value(_.file, call);
            _.add_file_loaded_by_call(target)?;
            _.units.interests.items[@as(usize, reg)].append(
                Interest{ .Require = RequireInterest{ referrer: referrer, target: target } },
            )?;
            if (!is_read_as_value) {
                let names = std.array_list.Managed(Atom).init(_.allocator);
                defer names.deinit();
                _.find_names_read_by_pattern(call, &names)?;
                for (name of names.items) {
                    _.units.interests.items[@as(usize, reg)].append(
                        Interest{ .Export = ExportInterest{ module: target, name: name } },
                    )?;
                }
            } else {
                let req_names = std.array_list.Managed(Atom).init(_.allocator);
                defer req_names.deinit();
                if (_.find_names_read_off_required(call, target, &req_names)?) {
                    _.add_names_that_require_looks_for(target, reg)?;
                    _.add_names_read(call, target, req_names.items)?;
                } else { _.units.interests.items[@as(usize, reg)].append(Interest{ .EveryExport = target })?; }
            }
            if (graph.forms_require_checks_first(target).len > 0) {
                _.units.interests.items[@as(usize, reg)].append(Interest{ .AnswerOfLoader = target })?;
            }
        }
        _.sites.clearRetainingCapacity();
    }
    fn add_destructured_holders(*_)! {
        const graph = _.input.graph;
        for (pair of graph.destructured_holders(_.file)) {
            let names = std.array_list.Managed(Atom).init(_.allocator);
            defer names.deinit();
            _.find_names_read_by_pattern(pair.expr, &names)?;
            for (name of names.items) {
                _.add_interest(pair.expr, Interest{ .Export = ExportInterest{ module: pair.module, name: name } })?;
            }
        }
    }
    fn add_holders(*_)! {
        for (holder of _.input.graph.holders(_.file)) {
            const module = module_of_view(holder.view);
            if (!holder.is_needed_as_value || (holder.copy == NO_EXPR && _.is_every_name_read_in_sight(holder.call, module))) {
                continue;
            }
            const interest = Interest{ .EveryExport = module };
            if (holder.call == NO_EXPR) {
                _.units.interests.items[@as(usize, TOP_LEVEL)].append(interest)?;
            } else { _.add_interest(holder.call, interest)?; }
        }
    }
    fn find_names_read_from_load(call: ExprId, out: *std.array_list.Managed(Atom)): bool! {
        let holder = call;
        let is_awaited = false;
        switch (_.bound.parent_of_expr(call)) {
            .Expr awaited => {
                if (awaited < _.hir.exprs.len) {
                    switch (_.hir.exprs[awaited].kind) {
                        .Await => { holder = awaited; is_awaited = true; },
                        else => {},
                    }
                }
            },
            else => {},
        }
        if (is_awaited) { out.append(KNOWN_THEN)?; } if (mr := _.find_member_read_from(holder)) {
            if (_.is_called(mr.member)) return false;
            out.append(mr.name)?;
            return true;
        }
        const decl_id = switch (_.bound.parent_of_expr(holder)) {
            .VarInit d => d,
            else => return false,
        };
        if (decl_id >= _.hir.var_decls.len) return false;
        const pat = _.hir.var_decls[decl_id].pat;
        if (pat >= _.hir.pats.len) return false;
        const props = switch (_.hir.pats[pat].kind) { .Object p => p, else => return false, };
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const pid = _.hir.id_at(props, i);
            if (pid >= _.hir.pat_props.len) return false;
            const prop = _.hir.pat_props[pid];
            switch (prop.key) {
                .Name name => { if (prop.is_rest) return false; out.append(name)?; },
                else => return false,
            }
        }
        return out.items.len > 0;
    }
    fn find_live_site(index: u32): LiveSiteResult? {
        const analysis = _.input.files.analysis(_.file);
        if (index >= analysis.import_sites.len) return null;
        const call = analysis.import_sites[index].kind.call();
        if (c := call) {
            if (analysis.decisions.is_dead_expr(c)) return null;
            return LiveSiteResult{ call: c, region: @as(usize, _.region_of(c)) };
        }
        return LiveSiteResult{ call: null, region: @as(usize, TOP_LEVEL) };
    }
    fn add_loads_by_unknown_names(*_)! {
        const source_opt = _.input.files.parsed(_.file);
        if (source_opt == null) { _.units.interests.items[@as(usize, TOP_LEVEL)].append(.LoadByUnknownName)?; return; }
        const source = source_opt.?;
        const names = source.names;
        for (site of names.unknown_names_at) {
            const live_opt = _.find_live_site(site);
            if (live_opt == null) continue;
            const live = live_opt.?;
            let found_names = false;
            let names_read = std.array_list.Managed(Atom).init(_.allocator);
            defer names_read.deinit();
            if (c := live.call) { found_names = _.find_names_read_from_load(c, &names_read)?; } if (found_names) {
                for (n of names_read.items) {
                    _.units.interests.items[live.region].append(Interest{ .NameReadFromLoadByUnknownName = n })?;
                }
            } else { _.units.interests.items[live.region].append(.LoadByUnknownName)?; }
        }
        const load_of_missing: Interest = if (_.input.isolates_code_from_disk)
            .LoadOfIsolatedCode
        else
            .LoadByUnknownName;
        for (site of names.files_missing_at_build_at) {
            if (live := _.find_live_site(site)) { _.units.interests.items[live.region].append(load_of_missing)?; }
        }
        const has_no_place = names.loads_by_unknown_name && names.unknown_names_at.len == 0;
        if (source.builtins.loads_unknown || has_no_place) {
            _.units.interests.items[@as(usize, TOP_LEVEL)].append(.LoadByUnknownName)?;
        }
    }
    fn add_loads(*_)! {
        const graph = _.input.graph;
        const analysis = _.input.files.analysis(_.file);
        for (site of analysis.import_sites) {
            let call_opt: ExprId? = null;
            let is_object_followed = false;
            switch (site.kind) {
                .ImportEquals decl_id => {
                    if (s := graph.import_equals_site(_.file, decl_id)) {
                        switch (s) {
                            .Evaluate target => {
                                _.add_file_loaded_by_call(target)?;
                                const referrer = ModuleRef{ .File = _.file };
                                const sym = _.bound.declared_symbol(Decl{ .ImportEquals = decl_id });
                                _.units.interests.items[@as(usize, TOP_LEVEL)].append(
                                    Interest{ .Require = RequireInterest{ referrer: referrer, target: target } },
                                )?;
                                if (graph.holder(_.file, sym) == null) {
                                    _.units.interests.items[@as(usize, TOP_LEVEL)].append(Interest{ .EveryExport = target })?;
                                }
                                continue;
                            },
                            .AsToday => {},
                        }
                    }
                },
                .MockModule call => {
                    if (analysis.decisions.is_dead_expr(call)) continue;
                    const reg = @as(usize, _.region_of(call));
                    if (ans := graph.find_site_answer(_.file, site.kind)) {
                        switch (ans) {
                            .Module target => { _.units.interests.items[reg].append(Interest{ .EveryExport = target })?; },
                            .Computed => {
                                for (f of _.input.files.compiled_files()) {
                                    _.units.interests.items[reg].append(Interest{ .EveryExport = ModuleRef{ .File = f } })?;
                                }
                            },
                            else => {},
                        }
                    }
                    continue;
                },
                .ImportCall c => call_opt = c,
                .GetBuiltinModule c => call_opt = c,
                .RequireResolve c => call_opt = c,
                .ImportMetaResolve c => call_opt = c,
                .ImportByTestRunner c => call_opt = c,
                .RequireByTestRunner c => call_opt = c,
                .Require c => {
                    if (s := graph.site(_.file, c)) { switch (s) { .Evaluate => continue, .AsToday => {}, } }
                    call_opt = c;
                    is_object_followed = true;
                },
                .ImportMetaRequire c => {
                    if (s := graph.site(_.file, c)) { switch (s) { .Evaluate => continue, .AsToday => {}, } }
                    call_opt = c;
                    is_object_followed = true;
                },
                else => continue,
            }
            if (c := call_opt) { if (analysis.decisions.is_dead_expr(c)) continue; }
            const reg: usize = if (call_opt != null) @as(usize, _.region_of(call_opt.?)) else @as(usize, TOP_LEVEL);
            const ans_opt = graph.find_site_answer(_.file, site.kind);
            if (ans_opt == null) continue;
            switch (ans_opt.?) {
                .Module target => {
                    _.add_file_loaded_by_call(target)?;
                    _.units.interests.items[reg].append(Interest{ .Evaluation = target })?;
                    switch (target) {
                        .File f => {
                            if (_.is_require_of_handed_url(site)) {
                                _.units.interests.items[reg].append(Interest{ .FileLeftToLoader = f })?;
                            }
                        },
                        else => {},
                    }
                    switch (site.kind) {
                        .ImportCall call => {
                            let one_target: [1]ModuleRef = [target];
                            _.add_forms_that_options_may_ask_for(site, reg, one_target[0..1])?;
                            switch (target) {
                                .File f => {
                                    if (!_.is_written_out(site.specifier_node) && is_code_form(_.input.files, f)) {
                                        _.units.interests.items[reg].append(Interest{ .FileLeftToLoader = f })?;
                                    }
                                },
                                else => {},
                            }
                            let promise_names = std.array_list.Managed(Atom).init(_.allocator);
                            defer promise_names.deinit();
                            if (_.find_names_read_off(call, .Promise, &promise_names)?) {
                                _.units.interests.items[reg].append(
                                    Interest{ .CalledExport = ExportInterest{ module: target, name: KNOWN_THEN } },
                                )?;
                                _.add_names_read(call, target, promise_names.items)?;
                                continue;
                            }
                            if (!_.input.makes_executable) {
                                let awaited_interests = std.array_list.Managed(Interest).init(_.allocator);
                                defer awaited_interests.deinit();
                                const is_read_by_names = _.add_names_read_from_awaited_import(target, call, &awaited_interests)?;
                                for (ai of awaited_interests.items) { _.units.interests.items[reg].append(ai)?; }
                                if (is_read_by_names) continue;
                            }
                        },
                        else => {},
                    }
                    if (call_opt != null && is_object_followed) {
                        const c = call_opt.?;
                        _.units.interests.items[reg].append(Interest{ .AnswerOfLoader = target })?;
                        let req_names = std.array_list.Managed(Atom).init(_.allocator);
                        defer req_names.deinit();
                        if (_.find_names_read_off_required(c, target, &req_names)?) {
                            _.add_names_read(c, target, req_names.items)?;
                            continue;
                        }
                        _.units.interests.items[reg].append(_.interest_in_module_object(target, c))?;
                    } else { _.units.interests.items[reg].append(Interest{ .EveryExport = target })?; }
                },
                .Computed cands => {
                    switch (cands) {
                        .Modules candidates => {
                            for (cand of candidates) { _.add_file_loaded_by_call(cand.module)?; }
                            if (is_object_followed) {
                                let referrer = ModuleRef{ .File = _.file };
                                if (c := call_opt) {
                                    if (cb := graph.wrapped_enclosing_callback(_.file, c)) {
                                        referrer = ModuleRef{
                                            .Inner = InnerModuleRef{ file: _.file, callback: cb },
                                        };
                                    }
                                }
                                for (cand of candidates) {
                                    _.units.interests.items[reg].append(
                                        Interest{ .Require = RequireInterest{ referrer: referrer, target: cand.module } },
                                    )?;
                                }
                            }
                            let has_promise_names = false;
                            let promise_names = std.array_list.Managed(Atom).init(_.allocator);
                            defer promise_names.deinit();
                            switch (site.kind) {
                                .ImportCall call => {
                                    let target_mods = std.array_list.Managed(ModuleRef).init(_.allocator);
                                    defer target_mods.deinit();
                                    for (cand of candidates) { target_mods.append(cand.module)?; }
                                    _.add_forms_that_options_may_ask_for(site, reg, target_mods.items)?;
                                    has_promise_names = _.find_names_read_off(call, .Promise, &promise_names)?;
                                },
                                else => {},
                            }
                            for (cand of candidates) {
                                if (has_promise_names && call_opt != null) {
                                    _.units.interests.items[reg].append(Interest{ .Evaluation = cand.module })?;
                                    _.units.interests.items[reg].append(
                                        Interest{ .CalledExport = ExportInterest{ module: cand.module, name: KNOWN_THEN } },
                                    )?;
                                    _.add_names_read(call_opt.?, cand.module, promise_names.items)?;
                                } else { _.units.interests.items[reg].append(Interest{ .EveryExport = cand.module })?; }
                            }
                            const is_import_call = switch (site.kind) { .ImportCall => true, else => false, };
                            const is_path_asked_for = _.is_import_call_with_options(site)
                                && !(_.input.makes_executable && _.is_choice_of_names(site));
                            const is_url_handed = _.is_require_of_handed_url(site);
                            for (cand of candidates) {
                                switch (cand.module) {
                                    .File f => {
                                        if (cand.is_left_to_loader
                                            || is_url_handed
                                            || is_path_asked_for
                                            || (is_import_call && is_code_form(_.input.files, f)))
                                        {
                                            _.units.interests.items[reg].append(Interest{ .FileLeftToLoader = f })?;
                                        }
                                        if (!is_import_call && !cand.is_left_to_loader) {
                                            _.units.interests.items[reg].append(Interest{ .FileThatComputedNameMayAskFor = f })?;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        },
                        .All => {},
                    }
                },
                else => {},
            }
        }
    }
    fn is_require_of_handed_url(site: ImportSite): bool {
        return switch (site.kind) { .Require => site.is_handed_url, else => false, };
    }
    fn is_choice_of_names(site: ImportSite): bool { * = _; return site.all_alternatives_constant; }
    fn is_import_call_with_options(site: ImportSite): bool {
        if (call := site.kind.call()) {
            if (call < _.hir.exprs.len) {
                return switch (_.hir.exprs[call].kind) { .ImportCall ic => ic.args.len > 1, else => false, };
            }
        }
        return false;
    }
    fn add_forms_that_options_may_ask_for(*_, site: ImportSite, reg: usize, targets: []const ModuleRef)! {
        if (!_.is_import_call_with_options(site)
            || _.hir.is_import_attribute_settled(site.attributes, KNOWN_TYPE)
            || site.writes_options_without_type)
        {
            return;
        }
        const files = _.input.files;
        let path_hashes = std.AutoHashMap(u64, void).init(_.allocator);
        defer path_hashes.deinit();
        for (target of targets) {
            switch (target) {
                .File f => { const text = files.module(f).text; path_hashes.put(hash_bytes_fx(text), {})?; },
                else => {},
            }
        }
        for (form of files.compiled_files()) {
            if (is_code_form(files, form)) {
                const h = hash_bytes_fx(files.module(form).text);
                if (path_hashes.contains(h)) {
                    const form_mod = ModuleRef{ .File = form };
                    _.add_file_loaded_by_call(form_mod)?;
                    _.units.interests.items[reg].append(Interest{ .FileLeftToLoader = form })?;
                    _.units.interests.items[reg].append(Interest{ .EveryExport = form_mod })?;
                }
            }
        }
    }
    fn is_written_out(specifier: ExprId): bool {
        if (specifier >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[specifier].kind) { .String => true, else => false, };
    }
    fn is_folded_away(expression: ExprId): bool {
        const decisions = &_.input.files.analysis(_.file).decisions;
        let node = expression;
        while (true) {
            switch (decisions.decision(node)) { .Constant, .Data => return true, else => {}, }
            switch (_.bound.parent_of_expr(node)) { .Expr parent => node = parent, else => return false, }
        }
    }
    fn add_module_objects(*_)! {
        const source_opt = _.input.files.parsed(_.file);
        if (source_opt == null) return;
        const builtins = source_opt.?.builtins;
        for (mention of builtins.mentions) {
            const interest = Interest{
                .ModuleObject = ModuleObjectInterest{ owner: mention.owner, object_use: mention.object_use, },
            };
            if (mention.expr == NO_EXPR) {
                _.units.interests.items[@as(usize, TOP_LEVEL)].append(interest)?;
            } else if (!_.is_folded_away(mention.expr)) { _.add_interest(mention.expr, interest)?; }
        }
        for (entry of builtins.deleted_from_cache) { _.add_interest(entry, Interest{ .DeletionFromModuleCache = entry })?; }
        for (entry of builtins.stored_in_cache) { _.add_interest(entry, Interest{ .StoreIntoModuleCache = entry })?; }
        for (place of builtins.handed_cache_on) { _.add_interest(place, Interest{ .ModuleCacheHandedOn = place })?; }
        const only_reads_entries = builtins.keys_taken_from_cache.len == 0
            && !builtins.loses_sight_of_cache;
        if (builtins.reaches_cache && (_.input.graph.lists_files_in_cache_flag || !only_reads_entries)) {
            _.units.interests.items[@as(usize, TOP_LEVEL)].append(.EntryOfModuleCache)?;
        }
    }
    fn skip_variables(expression: ExprId, seen: *std.array_list.Managed(SymbolId)): ExprId! {
        let current = _.hir.skip_type_assertions(expression);
        while (current < _.hir.exprs.len) {
            switch (_.hir.exprs[current].kind) { .Ident => {}, else => return current, }
            if (_.bound.has_dynamic_lookup_scope(current)) return current;
            const sym = switch (_.bound.binding(current)) {
                .Symbol s => s,
                else => return current,
            };
            const init_expr = switch (_.bound.binding_initializer(_.hir, sym)) {
                .Expression e => e,
                else => return current,
            };
            if (contains_u32(seen.items, sym)) return current;
            seen.append(sym)?;
            current = _.hir.skip_type_assertions(init_expr);
        }
        return current;
    }
    fn find_value_shown_as_default(object: ExprId, seen: *std.array_list.Managed(SymbolId)): (ExprId?)! {
        const skipped = _.skip_variables(object, seen)?;
        if (skipped >= _.hir.exprs.len) return null;
        const cid = switch (_.hir.exprs[skipped].kind) { .Call c => c, else => return null, };
        if (cid >= _.hir.calls.len) return null;
        const call = _.hir.calls[cid];
        const helper_opt = _.input.known_helpers.known_callee_helper(_.file, call.callee);
        if (helper_opt == null) return null;
        return switch (helper_opt.?) {
            .ToEsModule, .ImportStar, .ImportDefault => if (call.args.len > 0) _.hir.id_at(call.args, 0) else null,
            else => null,
        };
    }
    fn find_builtin_behind(source: ParsedSource, expression: ExprId, seen: *std.array_list.Managed(SymbolId)): (BuiltinId?)! {
        const written = _.hir.skip_type_assertions(expression);
        if (b := source.builtins.builtin_of_expression(written)) return b;
        const held = _.skip_variables(written, seen)?;
        if (b := source.builtins.builtin_of_expression(held)) return b;
        const mk_opt = _.hir.member_key(held);
        if (mk_opt == null) return null;
        const mk = mk_opt.?;
        const name = switch (mk.key) { .Name n => n, else => return null, };
        if (name == KNOWN_DEFAULT) {
            if (val := _.find_value_shown_as_default(mk.object, seen)?) { return _.find_builtin_behind(source, val, seen); }
        }
        const base_builtin = _.find_builtin_behind(source, mk.object, seen)?;
        if (base_builtin == null) return null;
        const holder = canonical_builtin_id(base_builtin.?);
        const name_bytes = _.input.files.atoms.bytes(name);
        return switch (builtin_table_member(holder, name_bytes)) {
            .Found m => m,
            else => null,
        };
    }
    fn add_stores_of_loader_functions(*_)! {
        const source_opt = _.input.files.parsed(_.file);
        if (source_opt == null) return;
        const source = source_opt.?;
        const decisions = &_.input.files.analysis(_.file).decisions;
        for (table_expr of source.builtins.loader_tables_written) {
            if (!decisions.is_dead_expr(table_expr) && !_.is_folded_away(table_expr)) {
                _.add_interest(table_expr, Interest{ .StoreOfLoaderFunction = null })?;
            }
        }
        let mentions_node_module = false;
        for (b of source.builtins.mentioned_ids) {
            if (canonical_builtin_id(b) == BUILTIN_NODE_MODULE) { mentions_node_module = true; break; }
        }
        if (!mentions_node_module) return;
        let expr_idx: u32 = 0;
        while (expr_idx < _.hir.exprs.len) : (expr_idx += 1) {
            const target = switch (_.hir.exprs[expr_idx].kind) { .Assign assign => assign.target, else => continue, };
            if (decisions.is_dead_expr(expr_idx)) continue;
            let seen = std.array_list.Managed(SymbolId).init(_.allocator);
            defer seen.deinit();
            const stored_opt = _.find_builtin_behind(source, target, &seen)?;
            if (stored := stored_opt) {
                if (is_loader_function(stored) && !_.is_folded_away(expr_idx)) {
                    let payload: ReplacedHookPayload? = null;
                    if (hook := LoaderHook.find(stored)) {
                        payload = ReplacedHookPayload{ assignment: expr_idx, hook: hook };
                    }
                    _.add_interest(expr_idx, Interest{ .StoreOfLoaderFunction = payload })?;
                }
            }
        }
    }
    fn add_files_spelled(*_)! {
        for (text of _.input.graph.texts_that_spell_files_in(_.file)) {
            _.add_interest(text.text, Interest{ .FileSpelled = text.spelled })?;
        }
    }
    fn scan(*_, asks_what_files_spell_flag: bool): FileUnits! {
        _.find_sites()?;
        _.collect_units()?;
        const region_count = _.units.units.items.len + 1;
        let r: usize = 0;
        while (r < region_count) : (r += 1) {
            _.units.interests.append(std.array_list.Managed(Interest).init(_.allocator))?;
            _.units.is_region_reached.append(std.atomic.Value(bool).init(false))?;
        }
        for (pair of _.units_reached_together.items) {
            _.units.interests.items[@as(usize, pair.first) + 1].append(Interest{ .Piece = pair.second })?;
        }
        _.units_reached_together.clearRetainingCapacity();
        _.add_references()?;
        _.add_members()?;
        _.add_requests()?;
        _.add_sites()?;
        _.add_holders()?;
        _.add_destructured_holders()?;
        _.add_loads()?;
        _.add_calls_off_loaded_modules()?;
        _.add_loads_by_unknown_names()?;
        if (asks_what_files_spell_flag) { _.add_files_spelled()?; } _.add_starts_of_workers()?;
        _.add_module_objects()?;
        _.add_stores_of_loader_functions()?;
        _.add_imports_of_elements()?;
        _.drop_repeated_interests()?;
        const out_units = _.units;
        _.units = FileUnits.init(_.allocator);
        return out_units;
    }
    fn drop_repeated_interests(*_)! {
        let seen = std.AutoHashMap(u64, void).init(_.allocator);
        defer seen.deinit();
        for (*interests of _.units.interests.items) {
            if (interests.items.len < 2) continue;
            if (interests.items.len <= MOST_COMPARED_ONE_BY_ONE) {
                let kept: usize = 0;
                let at: usize = 0;
                while (at < interests.items.len) : (at += 1) {
                    const inter = interests.items[at];
                    let dup = false;
                    let k: usize = 0;
                    while (k < kept) : (k += 1) { if (interest_eql(interests.items[k], inter)) { dup = true; break; } }
                    if (!dup) { interests.items[kept] = inter; kept += 1; }
                }
                interests.shrinkRetainingCapacity(kept);
                continue;
            }
            seen.clearRetainingCapacity();
            let kept: usize = 0;
            let at: usize = 0;
            while (at < interests.items.len) : (at += 1) {
                const inter = interests.items[at];
                const key = interest_hash(inter);
                const gop = seen.getOrPut(key)?;
                if (!gop.found_existing) { interests.items[kept] = inter; kept += 1; }
            }
            interests.shrinkRetainingCapacity(kept);
        }
    }
    fn find_private_name_of_function(member_id: MemberId): PrivateNameId? {
        if (member_id >= _.hir.members.len) return null;
        return switch (_.hir.members[member_id].key) { .Private p => p, else => null, };
    }
    fn collect_function_units(*_, has_decorators: bool)! { * = _; * = has_decorators; }
    fn place_units(*_)! {
        for (pair of _.units_placed_by_text.items) {
            if (@as(usize, pair.first) < _.units.units.items.len) {
                _.units.units.items[@as(usize, pair.first)].region_around = pair.second;
            }
        }
    }
    fn region_below_body(start_region: u32): u32 {
        let reg = start_region;
        while (reg != TOP_LEVEL) {
            const u_idx = @as(usize, reg - 1);
            if (u_idx >= _.units.units.items.len) break;
            switch (_.units.units.items[u_idx].part) {
                .Bodies, .ClassBodies => reg = _.units.units.items[u_idx].region_around,
                else => return reg,
            }
        }
        return reg;
    }
    fn keeps_declaration_of_file(interest: Interest): bool {
        * = _;
        return switch (interest) { .Unit, .Piece => false, else => false, };
    }
    fn is_only_compared(reference: ExprId, may_test: bool): bool { * = _; * = reference; return !may_test && false; }
    fn add_names_read_off_namespace(*_, sym: SymbolId, reference: ExprId, binding: ImportBinding, interest: Interest): bool! {
        * = _;
        * = sym;
        * = reference;
        * = binding;
        * = interest;
        return false;
    }
    fn split_interest_of_heritage(reference: ExprId, interest: Interest): HeritageSplitResult? {
        * = _;
        * = reference;
        * = interest;
        return null;
    }
    fn add_names_read_off_member(*_, reference: ExprId, interest: Interest): bool! {
        * = _;
        * = reference;
        * = interest;
        return false;
    }
    fn add_private_name_of_access(*_, access: ExprId)! {
        if (mk := _.hir.member_key(access)) {
            switch (mk.key) {
                .Private pname => {
                    if (unit_id := _.units_of_private_names.get(pname)) {
                        _.add_interest(access, Interest{ .Unit = unit_id })?;
                    }
                },
                else => {},
            }
        }
    }
    fn find_names_read_off_required(call: ExprId, target: ModuleRef, out: *std.array_list.Managed(Atom)): bool! {
        * = _;
        * = call;
        * = target;
        * = out;
        return false;
    }
    fn add_names_that_require_looks_for(*_, target: ModuleRef, reg: u32)! {
        const graph = _.input.graph;
        if (graph.lists_export(target, KNOWN_ES_MODULE)) {
            _.units.interests.items[@as(usize, reg)].append(
                Interest{ .Export = ExportInterest{ module: target, name: KNOWN_ES_MODULE } },
            )?;
        }
    }
    fn add_names_read(*_, call: ExprId, target: ModuleRef, names: []const Atom)! {
        const reg = @as(usize, _.region_of(call));
        for (name of names) {
            _.units.interests.items[reg].append(Interest{ .Export = ExportInterest{ module: target, name: name } })?;
        }
    }
    fn is_every_name_read_in_sight(call: ExprId, module: ModuleRef): bool { * = _; * = call; * = module; return false; }
    fn find_names_read_off(call: ExprId, holds: Holds, out: *std.array_list.Managed(Atom)): bool! {
        * = _;
        * = call;
        * = holds;
        * = out;
        return false;
    }
    fn add_calls_off_loaded_modules(*_)! { * = _; }
    fn add_imports_of_elements(*_)! { * = _; }
}

pub union(enum) ExportedItem {
    Variable: Sym, Name: SyntheticExportId,
    Namespace: ModuleRef,
    static fn of(binding: ExportBinding): ExportedItem {
        return switch (binding) {
            .Variable defined => ExportedItem{ .Variable = defined },
            .Namespace ns => ExportedItem{ .Namespace = module_with_code(ns.module) },
            .Indirect ind => ExportedItem{ .Namespace = module_with_code(ind.module) },
            .Synthetic exp_id => ExportedItem{ .Name = exp_id },
        };
    }
    fn hash_val(): u64 {
        return switch (_) {
            .Variable s => mix_u64(11, (@as(u64, s.file) << 32) | @as(u64, s.id)),
            .Name id => mix_u64(12, @as(u64, id)),
            .Namespace m => mix_u64(13, m.hash_val()),
        };
    }
}

pub fn exported_item_eql(a: ExportedItem, b: ExportedItem): bool {
    return switch (a) {
        .Variable av => switch (b) { .Variable bv => sym_eql(av, bv), else => false, },
        .Name an => switch (b) { .Name bn => an == bn, else => false, },
        .Namespace am => switch (b) { .Namespace bm => module_ref_eql(am, bm), else => false, },
    };
}

pub fn runs_when_imported(graph: *const ModuleGraph, module: ModuleRef): bool {
    return switch (module) {
        .File f => !graph.has_record(f) || !graph.has_no_side_effects(f),
        .Facade f => !graph.has_record(f) || !graph.has_no_side_effects(f),
        .Inner => true,
        .Check => true,
        .Runtime => false,
        .External => false,
    };
}

pub fn find_quiet_file(graph: *const ModuleGraph, module: ModuleRef): FileId? {
    return switch (module) {
        .File f => if (!runs_when_imported(graph, module)) f else null,
        .Facade f => if (!runs_when_imported(graph, module)) f else null,
        else => null,
    };
}

pub struct Exporter { file: FileId, is_by_star: bool, }
pub fn find_exporter(exporters: []const Exporter, file: FileId): Exporter? {
    let lo: usize = 0;
    let hi: usize = exporters.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = exporters[mid].file;
        if (cur == file) return exporters[mid];
        if (cur < file) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}

pub fn set_mark(mark: *std.atomic.Value(bool)): bool {
    return !mark.load(.seq_cst) && !mark.swap(true, .seq_cst);
}

pub fn is_marked(mark: *const std.atomic.Value(bool)): bool {
    return mark.load(.seq_cst);
}

pub struct EnterStep { file: FileId, region: u32, }
pub union(enum) Step { Enter: EnterStep, FollowLook: ModuleRef, }
pub struct Found {
    allocator: std.mem.Allocator, steps: std.array_list.Managed(Step),
    names_awaiting_exporter: std.array_list.Managed(FileAtomPair),
    members_read: std.array_list.Managed(SymFilePair),
    loads_by_unknown_names: std.array_list.Managed(FileOptAtomPair),
    files_spelled: std.array_list.Managed(FilePair), files_left_to_loader: std.array_list.Managed(FileId),
    loads_isolated_code: bool, files_naming_ways: std.array_list.Managed(FileId),
    files_exposing_global_object: std.array_list.Managed(FileId),
    replaced_loader_hooks: std.array_list.Managed(ReplacedLoaderHook),
    deletions_from_module_cache: std.array_list.Managed(FileExprPair),
    stores_into_module_cache: std.array_list.Managed(FileExprPair),
    places_that_hand_module_cache_on: std.array_list.Managed(FileExprPair), stores_loader_function: bool,
    files_that_computed_names_may_ask_for: std.array_list.Managed(FileId),
    readers_of_built_in_modules: std.array_list.Managed(FileRuntimePair),
    functions_given_namespaces: std.array_list.Managed(Sym),
    static fn init(allocator: std.mem.Allocator): Found {
        return Found{
            allocator: allocator,
            steps: std.array_list.Managed(Step).init(allocator),
            names_awaiting_exporter: std.array_list.Managed(FileAtomPair).init(allocator),
            members_read: std.array_list.Managed(SymFilePair).init(allocator),
            loads_by_unknown_names: std.array_list.Managed(FileOptAtomPair).init(allocator),
            files_spelled: std.array_list.Managed(FilePair).init(allocator),
            files_left_to_loader: std.array_list.Managed(FileId).init(allocator),
            loads_isolated_code: false,
            files_naming_ways: std.array_list.Managed(FileId).init(allocator),
            files_exposing_global_object: std.array_list.Managed(FileId).init(allocator),
            replaced_loader_hooks: std.array_list.Managed(ReplacedLoaderHook).init(allocator),
            deletions_from_module_cache: std.array_list.Managed(FileExprPair).init(allocator),
            stores_into_module_cache: std.array_list.Managed(FileExprPair).init(allocator),
            places_that_hand_module_cache_on: std.array_list.Managed(FileExprPair).init(allocator),
            stores_loader_function: false,
            files_that_computed_names_may_ask_for: std.array_list.Managed(FileId).init(allocator),
            readers_of_built_in_modules: std.array_list.Managed(FileRuntimePair).init(allocator),
            functions_given_namespaces: std.array_list.Managed(Sym).init(allocator),
        };
    }
    fn append_from(*_, other: *Found)! {
        _.names_awaiting_exporter.appendSlice(other.names_awaiting_exporter.items)?;
        other.names_awaiting_exporter.clearRetainingCapacity();
        _.members_read.appendSlice(other.members_read.items)?; other.members_read.clearRetainingCapacity();
        _.loads_by_unknown_names.appendSlice(other.loads_by_unknown_names.items)?;
        other.loads_by_unknown_names.clearRetainingCapacity();
        _.files_spelled.appendSlice(other.files_spelled.items)?; other.files_spelled.clearRetainingCapacity();
        _.files_left_to_loader.appendSlice(other.files_left_to_loader.items)?;
        other.files_left_to_loader.clearRetainingCapacity();
        if (other.loads_isolated_code) _.loads_isolated_code = true;
        _.files_naming_ways.appendSlice(other.files_naming_ways.items)?; other.files_naming_ways.clearRetainingCapacity();
        _.files_exposing_global_object.appendSlice(other.files_exposing_global_object.items)?;
        other.files_exposing_global_object.clearRetainingCapacity();
        _.replaced_loader_hooks.appendSlice(other.replaced_loader_hooks.items)?;
        other.replaced_loader_hooks.clearRetainingCapacity();
        _.deletions_from_module_cache.appendSlice(other.deletions_from_module_cache.items)?;
        other.deletions_from_module_cache.clearRetainingCapacity();
        _.stores_into_module_cache.appendSlice(other.stores_into_module_cache.items)?;
        other.stores_into_module_cache.clearRetainingCapacity();
        _.places_that_hand_module_cache_on.appendSlice(other.places_that_hand_module_cache_on.items)?;
        other.places_that_hand_module_cache_on.clearRetainingCapacity();
        if (other.stores_loader_function) _.stores_loader_function = true;
        _.files_that_computed_names_may_ask_for.appendSlice(other.files_that_computed_names_may_ask_for.items)?;
        other.files_that_computed_names_may_ask_for.clearRetainingCapacity();
        _.readers_of_built_in_modules.appendSlice(other.readers_of_built_in_modules.items)?;
        other.readers_of_built_in_modules.clearRetainingCapacity();
        _.functions_given_namespaces.appendSlice(other.functions_given_namespaces.items)?;
        other.functions_given_namespaces.clearRetainingCapacity();
    }
    fn holds_what_waits(): bool {
        return _.names_awaiting_exporter.items.len > 0
            || _.members_read.items.len > 0
            || _.loads_by_unknown_names.items.len > 0
            || _.files_spelled.items.len > 0
            || _.files_left_to_loader.items.len > 0
            || (_.stores_loader_function && _.files_that_computed_names_may_ask_for.items.len > 0);
    }
    ~init() {
        _.steps.deinit(); _.names_awaiting_exporter.deinit();
        _.members_read.deinit(); _.loads_by_unknown_names.deinit();
        _.files_spelled.deinit(); _.files_left_to_loader.deinit();
        _.files_naming_ways.deinit(); _.files_exposing_global_object.deinit();
        _.replaced_loader_hooks.deinit(); _.deletions_from_module_cache.deinit();
        _.stores_into_module_cache.deinit(); _.places_that_hand_module_cache_on.deinit();
        _.files_that_computed_names_may_ask_for.deinit(); _.readers_of_built_in_modules.deinit();
        _.functions_given_namespaces.deinit();
    }
}

pub enum MayBeMain { NoCommonJsFile, CommonJsEntryPoint, AnyFile, }
pub struct FoundModuleLoc { file: FileId, index: usize, }
pub struct WalkCounts { rounds: usize, steps_of_rounds: usize, other_steps: usize, }
pub struct WalkRunResult {
    found: Found, loads: LoadsByUnknownNames,
    counts: WalkCounts, not_alive_in_front: std.array_list.Managed(FileId),
    ~init() {
        _.found.~init(); _.loads.~init();
        _.not_alive_in_front.deinit();
    }
}

pub struct Walk {
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    files: std.array_list.Managed(FileUnits?),
    exporters: std.AutoHashMap(u64, std.array_list.Managed(Exporter)),
    is_barrel: std.array_list.Managed(bool), is_run_by_call: std.array_list.Managed(bool),
    waits_for_call: std.array_list.Managed(bool),
    takers: std.AutoHashMap(u64, std.array_list.Managed(ModuleRef)),
    may_be_main: MayBeMain, every_file_has_module_object: bool,
    run_by_statements: std.AutoHashMap(FilePair, void),
    followed_imports: std.AutoHashMap(u64, void),
    names_looked_for: std.AutoHashMap(FileAtomPair, void),
    names_read_from_objects: std.AutoHashMap(FileAtomPair, void),
    names_asked_of_stars: std.AutoHashMap(FileAtomPair, void),
    names_by_star: std.array_list.Managed(NamesByStar?), may_evaluate_text_cache: bool?,
    bound_variables: std.AutoHashMap(Sym, void),
    reached_bindings: std.AutoHashMap(Sym, bool),
    keeps_every_module_object: std.atomic.Value(bool),
    required: std.AutoHashMap(u64, void),
    objects_handed_on: std.AutoHashMap(Sym, void),
    partly_used_data_objects: std.AutoHashMap(Sym, void),
    members_read: std.AutoHashMap(SymFilePair, void),
    names_awaiting_exporter: std.AutoHashMap(FileId, std.array_list.Managed(Atom)),
    files_reading_members: std.AutoHashMap(Sym, std.array_list.Managed(FileId)),
    enums_relying_on: std.AutoHashMap(Sym, std.array_list.Managed(Sym)),
    static fn init(allocator: std.mem.Allocator, input: *const ProgramReachInput): Walk! {
        const num_modules = input.files.modules.len;
        let scanned_files = std.array_list.Managed(FileId).init(allocator);
        defer scanned_files.deinit();
        for (f of input.files.compiled_files()) { if (input.sources.kind(f) == .Program) { scanned_files.append(f)?; } }
        sort_files_by_expr_count_desc(scanned_files.items, input.files);
        let files = std.array_list.Managed(FileUnits?).init(allocator);
        errdefer { for (*fu of files.items) { if (fu.* != null) fu.*.?.~init(); } files.deinit(); }
        let fi: usize = 0;
        while (fi < num_modules) : (fi += 1) { files.append(null)?; }
        const asks_spelled = asks_what_files_spell(input);
        for (file of scanned_files.items) {
            let file_scan = FileScan.init(allocator, input, file)?;
            defer file_scan.~init();
            const units = file_scan.scan(asks_spelled)?;
            if (@as(usize, file) < files.items.len) { files.items[@as(usize, file)] = units; }
        }
        const is_barrel = find_barrels(allocator, input, files.items)?;
        const is_run_by_call = find_files_run_by_calls(allocator, input, files.items)?;
        const who = find_who_hands_on_what(allocator, input, files.items, scanned_files.items)?;
        let waits_for_call = std.array_list.Managed(bool).init(allocator);
        let wi: usize = 0;
        while (wi < is_run_by_call.items.len) : (wi += 1) {
            const f_id: FileId = @intCast(wi);
            const waits = is_run_by_call.items[wi]
                && find_quiet_file(input.graph, ModuleRef{ .File = f_id }) != null;
            waits_for_call.append(waits)?;
        }
        let any_stores_main = false;
        for (f of input.files.compiled_files()) {
            if (ps := input.files.parsed(f)) { if (ps.builtins.may_store_main_path) { any_stores_main = true; break; } }
        }
        let any_cjs_entry = false;
        for (ep of input.sources.entry_points()) {
            if (input.graph.kind(ep.file) == .CommonJs) { any_cjs_entry = true; break; }
        }
        const may_be_main: MayBeMain = if (any_stores_main)
            .AnyFile
        else if (any_cjs_entry)
            .CommonJsEntryPoint
        else
            .NoCommonJsFile;
        let names_by_star = std.array_list.Managed(NamesByStar?).init(allocator);
        let ni: usize = 0;
        while (ni < files.items.len) : (ni += 1) { names_by_star.append(null)?; }
        return Walk{
            allocator: allocator,
            input: input,
            files: files,
            exporters: who.exporters,
            is_barrel: is_barrel,
            is_run_by_call: is_run_by_call,
            waits_for_call: waits_for_call,
            takers: who.takers,
            may_be_main: may_be_main,
            every_file_has_module_object: input.graph.lists_files_in_cache_flag,
            run_by_statements: std.AutoHashMap(FilePair, void).init(allocator),
            followed_imports: std.AutoHashMap(u64, void).init(allocator),
            names_looked_for: std.AutoHashMap(FileAtomPair, void).init(allocator),
            names_read_from_objects: std.AutoHashMap(FileAtomPair, void).init(allocator),
            names_asked_of_stars: std.AutoHashMap(FileAtomPair, void).init(allocator),
            names_by_star: names_by_star,
            may_evaluate_text_cache: null,
            bound_variables: std.AutoHashMap(Sym, void).init(allocator),
            reached_bindings: std.AutoHashMap(Sym, bool).init(allocator),
            keeps_every_module_object: std.atomic.Value(bool).init(false),
            required: std.AutoHashMap(u64, void).init(allocator),
            objects_handed_on: std.AutoHashMap(Sym, void).init(allocator),
            partly_used_data_objects: std.AutoHashMap(Sym, void).init(allocator),
            members_read: std.AutoHashMap(SymFilePair, void).init(allocator),
            names_awaiting_exporter: std.AutoHashMap(FileId, std.array_list.Managed(Atom)).init(allocator),
            files_reading_members: std.AutoHashMap(Sym, std.array_list.Managed(FileId)).init(allocator),
            enums_relying_on: std.AutoHashMap(Sym, std.array_list.Managed(Sym)).init(allocator),
        };
    }
    ~init() {
        for (*fu of _.files.items) { if (fu.* != null) fu.*.?.~init(); }
        _.files.deinit();
        let exp_it = _.exporters.valueIterator();
        while (lst := exp_it.next()) lst.deinit();
        _.exporters.deinit(); _.is_barrel.deinit();
        _.is_run_by_call.deinit(); _.waits_for_call.deinit();
        let tak_it = _.takers.valueIterator();
        while (lst := tak_it.next()) lst.deinit();
        _.takers.deinit(); _.run_by_statements.deinit();
        _.followed_imports.deinit(); _.names_looked_for.deinit();
        _.names_read_from_objects.deinit(); _.names_asked_of_stars.deinit();
        _.names_by_star.deinit(); _.bound_variables.deinit();
        _.reached_bindings.deinit(); _.required.deinit();
        _.objects_handed_on.deinit(); _.partly_used_data_objects.deinit();
        _.members_read.deinit();
        let na_it = _.names_awaiting_exporter.valueIterator();
        while (lst := na_it.next()) lst.deinit();
        _.names_awaiting_exporter.deinit();
        let fr_it = _.files_reading_members.valueIterator();
        while (lst := fr_it.next()) lst.deinit();
        _.files_reading_members.deinit();
        let er_it = _.enums_relying_on.valueIterator();
        while (lst := er_it.next()) lst.deinit();
        _.enums_relying_on.deinit();
    }
    fn find_module(module: ModuleRef): FoundModuleLoc? {
        let file: FileId = 0;
        let callback_opt: FnId? = null;
        switch (module) {
            .File f => file = f,
            .Facade f => file = f,
            .Inner inner => { file = inner.file; callback_opt = inner.callback; },
            else => return null,
        }
        if (@as(usize, file) >= _.files.items.len) return null;
        if (_.files.items[@as(usize, file)] == null) return null;
        const units = &_.files.items[@as(usize, file)].?;
        if (cb := callback_opt) {
            if (idx := units.inner_modules.get(cb)) { return FoundModuleLoc{ file: file, index: @as(usize, idx) }; } return null;
        }
        return FoundModuleLoc{ file: file, index: 0 };
    }
    fn scanned_units(file: FileId): *const FileUnits { const items = _.files.items; return &items[@as(usize, file)].?; }
    fn scanned_units_mut(*_, file: FileId): *FileUnits { const items = _.files.items; return &items[@as(usize, file)].?; }
    fn module_units(loc: FoundModuleLoc): *const ModuleUnits {
        const mods = _.scanned_units(loc.file).modules.items; return &mods[loc.index];
    }
    fn module_units_mut(*_, loc: FoundModuleLoc): *ModuleUnits {
        const mods = _.scanned_units_mut(loc.file).modules.items; return &mods[loc.index];
    }
    fn has_stored_names(module: ModuleRef): bool {
        return switch (module) {
            .File, .Inner => switch (_.input.graph.shape(module)) { .Names, .Value => true, .EsModule, .AsToday => false, },
            else => false,
        };
    }
    fn is_request_waiting(file: FileId, target_mod: ModuleRef): bool {
        const target = switch (target_mod) { .File f => f, else => return false, };
        if (@as(usize, file) >= _.is_barrel.items.len || !_.is_barrel.items[@as(usize, file)]) { return false; }
        if (@as(usize, file) < _.files.items.len && _.files.items[@as(usize, file)] != null) {
            const units = &_.files.items[@as(usize, file)].?;
            if (contains_u32(units.star_targets.items, target)) return false;
        }
        for (ex of _.input.graph.exports(file)) {
            if (ex.origin != .Own) continue;
            switch (ex.binding) {
                .Variable defined => {
                    if (defined.file == target) return true;
                    const key = (ExportedItem{ .Variable = defined }).hash_val();
                    if (exps := _.exporters.get(key)) { if (find_exporter(exps.items, target) != null) return true; }
                },
                .Namespace ns => { if (module_ref_eql(ns.module, ModuleRef{ .File = target })) return true; },
                .Indirect ind => { if (module_ref_eql(ind.module, ModuleRef{ .File = target })) return true; },
                .Synthetic exp_id => {
                    if (module_ref_eql(_.input.graph.synthetic_export(exp_id).module, ModuleRef{ .File = target })) {
                        return true;
                    }
                },
            }
        }
        return false;
    }
    fn reads_this(*_, file: FileId, func: FnId): bool {
        const hir = _.input.files.hir(file);
        const bound = _.input.files.bound(file);
        if (hir.runtime_function_kind(func) == .Arrow) return false;
        if (func < bound.fns.len && bound.fns[func].contains_this) return true;
        if ((bound.function_flags(func) & FN_FLAG_HAS_DIRECT_EVAL) != 0) return true;
        if (@as(usize, file) < _.files.items.len && _.files.items[@as(usize, file)] != null) {
            const units = &_.files.items[@as(usize, file)].?;
            if (units.this_positions == null) {
                units.this_positions = ThisPositions.of(hir, _.input.files.analysis(file).jsx_takes_this_flag);
            }
            return units.this_positions.?.evaluates_own_this(hir, func);
        }
        const pos = ThisPositions.of(hir, _.input.files.analysis(file).jsx_takes_this_flag);
        return pos.evaluates_own_this(hir, func);
    }
    fn can_read_this(*_, defined: Sym): bool {
        const hir = _.input.files.hir(defined.file);
        const bound = _.input.files.bound(defined.file);
        if (!bound.is_stable_binding(defined.id)) return true;
        return switch (bound.binding_initializer(hir, defined.id)) {
            .Function func => _.reads_this(defined.file, func),
            .Expression expr => {
                const inner = hir.skip_type_assertions(expr);
                if (inner >= hir.exprs.len) return true;
                return switch (hir.exprs[inner].kind) {
                    .Fn func => _.reads_this(defined.file, func),
                    .Class => false,
                    .Call cid => if (cid < hir.calls.len)
                        _.can_result_read_this(defined.file, hir.calls[cid].callee)
                    else
                        true,
                    else => true,
                };
            },
            .Class, .Namespace, .Enum => false,
            .Other => true,
        };
    }
    fn can_returned_expr_read_this(*_, file: FileId, returned: ExprId): bool {
        const hir = _.input.files.hir(file);
        const bound = _.input.files.bound(file);
        const skipped = hir.skip_type_assertions(returned);
        if (skipped >= hir.exprs.len) return true;
        return switch (hir.exprs[skipped].kind) {
            .Fn func => _.reads_this(file, func),
            .Ident => switch (bound.binding(skipped)) {
                .Symbol sym => if (f := find_stable_function(hir, bound, sym))
                    _.reads_this(file, f)
                else
                    true,
                else => true,
            },
            else => true,
        };
    }
    fn can_result_read_this(*_, file: FileId, callee_expr: ExprId): bool {
        const hir = _.input.files.hir(file);
        const bound = _.input.files.bound(file);
        const callee = hir.skip_type_assertions(callee_expr);
        if (callee >= hir.exprs.len) return true;
        switch (hir.exprs[callee].kind) { .Ident => {}, else => return true, }
        const sym = switch (bound.binding(callee)) {
            .Symbol s => s,
            else => return true,
        };
        const maker: Sym = switch (_.input.graph.import_binding(file, sym)) {
            .Local => Sym{ file: file, id: sym },
            .Variable defined => if (!_.input.mocks_any_module) defined else return true,
            else => return true,
        };
        const m_hir = _.input.files.hir(maker.file);
        const m_bound = _.input.files.bound(maker.file);
        const func_opt = find_stable_function(m_hir, m_bound, maker.id);
        if (func_opt == null) return true;
        const func = func_opt.?;
        if (func >= m_hir.fns.len) return true;
        const bad_flags = FLAG_ASYNC | FLAG_GENERATOR | FLAG_AMBIENT | FLAG_REPLACED_BODY;
        if ((m_hir.fns[func].flags & bad_flags) != 0) return true;
        return switch (m_hir.fns[func].body) {
            .None => true,
            .Expr ret => _.can_returned_expr_read_this(maker.file, ret),
            .Block => {
                if (func >= m_bound.fns.len) return false;
                for (stmt of m_bound.return_stmts(m_bound.fns[func].returns)) {
                    if (stmt >= m_hir.stmts.len) return true;
                    switch (m_hir.stmts[stmt].kind) {
                        .Return ret_expr => {
                            if (ret_expr != NO_EXPR && _.can_returned_expr_read_this(maker.file, ret_expr)) { return true; }
                        },
                        else => return true,
                    }
                }
                return false;
            },
        };
    }
    fn is_body_reached(loc: FoundModuleLoc): bool {
        const units = _.scanned_units(loc.file);
        const body_reg = units.modules.items[loc.index].body;
        return is_marked(&units.is_region_reached.items[@as(usize, body_reg)]);
    }
    fn find_commonjs_main(): FileId? { return _.input.graph.commonjs_main_file; }
    fn may_have_module_object(file: FileId, units: *const FileUnits): bool {
        return _.every_file_has_module_object
            || _.input.graph.shape(ModuleRef{ .File = file }) != .EsModule
            || is_marked(&units.has_object_made_by_require);
    }
    fn loads_by_unknown_name_outside_units(file: FileId): bool {
        if (@as(usize, file) < _.files.items.len && _.files.items[@as(usize, file)] != null) { return false; }
        const ps_opt = _.input.files.parsed(file);
        if (ps_opt == null) return true;
        const ps = ps_opt.?;
        return ps.names.loads_by_unknown_name
            || ps.builtins.loads_unknown
            || ps.names.unknown_names_at.len > 0
            || (!_.input.isolates_code_from_disk && ps.names.files_missing_at_build_at.len > 0);
    }
    fn loads_isolated_code_outside_units(file: FileId): bool {
        if (!_.input.isolates_code_from_disk) return false;
        if (@as(usize, file) < _.files.items.len && _.files.items[@as(usize, file)] != null) { return false; }
        if (ps := _.input.files.parsed(file)) { return ps.names.files_missing_at_build_at.len > 0; } return false;
    }
    fn note_enums_relied_on(*_, found: *Found, enumeration: Sym)! {
        if (!is_enum_symbol(_.input.files.bound(enumeration.file), enumeration.id)) return;
        const known = KnownMemberValues{ entries_count: 0 };
        const members = _.input.known_objects(&known);
        const relied_on = members.enums_relied_on(enumeration);
        for (other of relied_on) {
            if (_.objects_handed_on.contains(other)) {
                let reacher = Reacher{ walk: _, found: found };
                reacher.hand_on_object(enumeration)?;
                return;
            }
        }
        for (other of relied_on) {
            const gop = _.enums_relying_on.getOrPut(other)?;
            if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(Sym).init(_.allocator); }
            gop.value_ptr.append(enumeration)?;
        }
    }
    fn keep_what_waits(*_, found: *Found, loads: *LoadsByUnknownNames)! {
        while (found.holds_what_waits()) {
            let awaiting = std.array_list.Managed(FileAtomPair).init(_.allocator);
            defer awaiting.deinit();
            awaiting.appendSlice(found.names_awaiting_exporter.items)?;
            found.names_awaiting_exporter.clearRetainingCapacity();
            for (pair of awaiting.items) {
                if (_.is_body_reached(FoundModuleLoc{ file: pair.file, index: 0 })) {
                    let reacher = Reacher{ walk: _, found: found };
                    * = reacher.reach_export(ModuleRef{ .File = pair.file }, pair.atom)?;
                } else {
                    const gop = _.names_awaiting_exporter.getOrPut(pair.file)?;
                    if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(Atom).init(_.allocator); }
                    gop.value_ptr.append(pair.atom)?;
                }
            }
            let members = std.array_list.Managed(SymFilePair).init(_.allocator);
            defer members.deinit();
            members.appendSlice(found.members_read.items)?;
            found.members_read.clearRetainingCapacity();
            for (pair of members.items) {
                const is_met_before = _.objects_handed_on.contains(pair.sym)
                    || _.files_reading_members.contains(pair.sym);
                if (!is_met_before) { _.note_enums_relied_on(found, pair.sym)?; }
                if (_.partly_used_data_objects.contains(pair.sym)) {
                    let reacher = Reacher{ walk: _, found: found };
                    reacher.hand_on_object(pair.sym)?;
                }
                if (_.objects_handed_on.contains(pair.sym)) {
                    let reacher = Reacher{ walk: _, found: found };
                    reacher.follow(pair.file, Interest{ .Binding = pair.sym })?;
                } else {
                    const gop = _.files_reading_members.getOrPut(pair.sym)?;
                    if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(FileId).init(_.allocator); }
                    gop.value_ptr.append(pair.file)?;
                }
            }
            let unknown_loads = std.array_list.Managed(FileOptAtomPair).init(_.allocator);
            defer unknown_loads.deinit();
            unknown_loads.appendSlice(found.loads_by_unknown_names.items)?;
            found.loads_by_unknown_names.clearRetainingCapacity();
            for (pair of unknown_loads.items) {
                let reacher = Reacher{ walk: _, found: found };
                loads.is_any_reached = true;
                loads.hand_on_files_found(&reacher, pair.file, pair.name)?;
            }
            let spelled = std.array_list.Managed(FilePair).init(_.allocator);
            defer spelled.deinit();
            spelled.appendSlice(found.files_spelled.items)?;
            found.files_spelled.clearRetainingCapacity();
            for (pair of spelled.items) {
                let reacher = Reacher{ walk: _, found: found };
                loads.note_file_spelled(&reacher, pair.first, pair.second)?;
            }
            let left_to_loader = std.array_list.Managed(FileId).init(_.allocator);
            defer left_to_loader.deinit();
            left_to_loader.appendSlice(found.files_left_to_loader.items)?;
            found.files_left_to_loader.clearRetainingCapacity();
            for (file of left_to_loader.items) {
                let reacher = Reacher{ walk: _, found: found };
                loads.take_file_found(&reacher, file)?;
            }
            if (found.stores_loader_function) {
                let computed = std.array_list.Managed(FileId).init(_.allocator);
                defer computed.deinit();
                computed.appendSlice(found.files_that_computed_names_may_ask_for.items)?;
                found.files_that_computed_names_may_ask_for.clearRetainingCapacity();
                for (file of computed.items) {
                    let reacher = Reacher{ walk: _, found: found };
                    loads.take_file_found(&reacher, file)?;
                }
            }
        }
    }
    fn may_evaluate_text(*_): bool {
        if (cached := _.may_evaluate_text_cache) return cached;
        const val = _.input.files.may_eval_text_flag;
        _.may_evaluate_text_cache = val;
        return val;
    }
    fn reach_where_the_program_starts(*_, found: *Found, loads: *LoadsByUnknownNames, seeded_last: []const FileId)! {
        const input = _.input;
        let reacher = Reacher{ walk: _, found: found };
        if (input.files_are_named_out_of_sight) {
            for (file of input.graph.importers_of_uncompiled) { loads.hand_on_files_found(&reacher, file, null)?; }
        }
        if (input.admits_inspector && input.files.entry_points().len > 0) {
            loads.hand_on_files_found(&reacher, input.files.entry_points()[0], null)?;
        }
        for (file of input.files.compiled_files()) {
            if (_.loads_by_unknown_name_outside_units(file)) { loads.hand_on_files_found(&reacher, file, null)?; }
            const module = ModuleRef{ .File = file };
            if (input.mocks_any_module || input.graph.is_every_export_asked_for(module)) {
                reacher.reach_every_export(module)?;
            }
        }
        const is_read_by_evaluated_text = _.may_evaluate_text();
        if (is_read_by_evaluated_text || input.graph.runs_code_out_of_sight_flag) { reacher.hand_on_data_objects()?; }
        const is_read_by_code_from_disk = input.files_started_by_runner.len > 0;
        let waits_for_start = std.array_list.Managed(FileId).init(_.allocator);
        defer waits_for_start.deinit();
        for (ws of input.starts_of_workers) {
            if (@as(usize, ws.file) < _.files.items.len && _.files.items[@as(usize, ws.file)] != null) {
                waits_for_start.append(ws.entry_point)?;
            } else { reacher.reach_every_export(ModuleRef{ .File = ws.entry_point })?; }
        }
        for (ep of input.sources.entry_points()) {
            if (contains_u32(seeded_last, ep.file)) continue;
            if (!contains_u32(waits_for_start.items, ep.file)) { reacher.reach_every_export(ModuleRef{ .File = ep.file })?; }
            if (is_read_by_code_from_disk || is_read_by_evaluated_text) {
                reacher.reach_module_object(ep.file, .EntryPoint, .Escaped)?;
            }
        }
    }
    fn run_round(*_, lists: []const std.array_list.Managed(Step), found: *Found): std.array_list.Managed(std.array_list.Managed(Step))! {
        let count: usize = 0;
        for (lst of lists) count += lst.items.len;
        const raw_chunk = count / TASKS_OF_A_LARGE_ROUND;
        const steps_of_a_task = if (raw_chunk > FEWEST_STEPS_OF_A_TASK) raw_chunk else FEWEST_STEPS_OF_A_TASK;
        let found_lists = std.array_list.Managed(std.array_list.Managed(Step)).init(_.allocator);
        errdefer { for (*l of found_lists.items) l.deinit(); found_lists.deinit(); }
        for (lst of lists) {
            let offset: usize = 0;
            while (offset < lst.items.len) {
                const end_off = if (offset + steps_of_a_task < lst.items.len) offset + steps_of_a_task else lst.items.len;
                let task_found = Found.init(_.allocator);
                defer task_found.~init();
                let reacher = Reacher{ walk: _, found: &task_found };
                let si = offset;
                while (si < end_off) : (si += 1) { reacher.take_step(lst.items[si])?; }
                if (task_found.steps.items.len > 0) {
                    let next_steps = std.array_list.Managed(Step).init(_.allocator);
                    next_steps.appendSlice(task_found.steps.items)?;
                    found_lists.append(next_steps)?;
                }
                found.append_from(&task_found)?;
                offset = end_off;
            }
        }
        return found_lists;
    }
    fn reach_entry_points_seeded_last(*_, found: *Found, seeded_last: []const FileId)! {
        const hands_on_module_objects = _.input.files_started_by_runner.len > 0 || _.may_evaluate_text();
        let reacher = Reacher{ walk: _, found: found };
        for (file of seeded_last) {
            reacher.reach_every_export(ModuleRef{ .File = file })?;
            if (hands_on_module_objects) { reacher.reach_module_object(file, .EntryPoint, .Escaped)?; }
        }
    }
    fn list_files_not_alive(): std.array_list.Managed(FileId)! {
        let out = std.array_list.Managed(FileId).init(_.allocator);
        errdefer out.deinit();
        let idx: usize = 0;
        while (idx < _.files.items.len) : (idx += 1) {
            if (_.files.items[idx] == null) continue;
            const units = &_.files.items[idx].?;
            if (!is_marked(&units.is_region_reached.items[@as(usize, TOP_LEVEL)])) { out.append(@intCast(idx))?; } } return out;
    }
    fn run(*_, seeded_last: []const FileId): WalkRunResult! {
        let not_alive_in_front = std.array_list.Managed(FileId).init(_.allocator);
        errdefer not_alive_in_front.deinit();
        let has_to_seed = seeded_last.len > 0;
        let found = Found.init(_.allocator);
        errdefer found.~init();
        let loads = LoadsByUnknownNames.init(_.allocator);
        errdefer loads.~init();
        let rounds: usize = 0;
        let steps_of_rounds: usize = 0;
        let other_steps: usize = 0;
        let lists = std.array_list.Managed(std.array_list.Managed(Step)).init(_.allocator);
        defer { for (*l of lists.items) l.deinit(); lists.deinit(); }
        _.reach_where_the_program_starts(&found, &loads, seeded_last)?;
        while (true) {
            _.keep_what_waits(&found, &loads)?;
            let count = found.steps.items.len;
            for (l of lists.items) count += l.items.len;
            if (count >= FEWEST_STEPS_OF_A_ROUND) {
                rounds += 1;
                steps_of_rounds += count;
                let pushed = std.array_list.Managed(Step).init(_.allocator);
                pushed.appendSlice(found.steps.items)?;
                found.steps.clearRetainingCapacity();
                lists.append(pushed)?;
                const next_lists = _.run_round(lists.items, &found)?;
                for (*l of lists.items) l.deinit();
                lists.deinit();
                lists = next_lists;
            } else if (lists.items.len > 0) {
                for (*l of lists.items) { found.steps.appendSlice(l.items)?; l.deinit(); }
                lists.clearRetainingCapacity();
            } else if (found.steps.items.len > 0) {
                const step = found.steps.pop().?;
                other_steps += 1;
                let reacher = Reacher{ walk: _, found: &found };
                reacher.take_step(step)?;
            } else {
                if (!has_to_seed) {
                    return WalkRunResult{
                        found: found,
                        loads: loads,
                        counts: WalkCounts{ rounds: rounds, steps_of_rounds: steps_of_rounds, other_steps: other_steps, },
                        not_alive_in_front: not_alive_in_front,
                    };
                }
                has_to_seed = false;
                not_alive_in_front.deinit();
                not_alive_in_front = _.list_files_not_alive()?;
                _.reach_entry_points_seeded_last(&found, seeded_last)?;
            }
        }
    }
}

pub struct LoadsByUnknownNames {
    allocator: std.mem.Allocator, is_any_reached: bool,
    packages: std.AutoHashMap(u64, void),
    files_named_at_run_time: FilesNamedAtRunTime?, files_spelled: std.array_list.Managed(FilePair),
    looks_at_every_export: bool, names_read: std.array_list.Managed(Atom),
    files_found: std.array_list.Managed(FileId),
    is_found: std.AutoHashMap(FileId, void),
    static fn init(allocator: std.mem.Allocator): LoadsByUnknownNames {
        return LoadsByUnknownNames{
            allocator: allocator,
            is_any_reached: false,
            packages: std.AutoHashMap(u64, void).init(allocator),
            files_named_at_run_time: null,
            files_spelled: std.array_list.Managed(FilePair).init(allocator),
            looks_at_every_export: false,
            names_read: std.array_list.Managed(Atom).init(allocator),
            files_found: std.array_list.Managed(FileId).init(allocator),
            is_found: std.AutoHashMap(FileId, void).init(allocator),
        };
    }
    ~init() {
        _.packages.deinit();
        if (_.files_named_at_run_time != null) { _.files_named_at_run_time.?.~init(); } _.files_spelled.deinit();
        _.names_read.deinit(); _.files_found.deinit();
        _.is_found.deinit();
    }
    fn hand_on_files_found(*_, reacher: *Reacher, loading: FileId, name_read: Atom?)! {
        const input = reacher.walk.input;
        const pkg = package_of(input.files.module(loading).file_name());
        const is_first = _.packages.count() == 0;
        const pkg_gop = _.packages.getOrPut(hash_bytes_fx(pkg))?;
        const is_new_package = !pkg_gop.found_existing;
        if (is_first) { reacher.hand_on_data_objects()?; } if (name_read != null && !input.any_file_is_named_at_run_time) {
            const name = name_read.?;
            if (!contains_u32(_.names_read.items, name)) {
                _.names_read.append(name)?;
                if (!_.looks_at_every_export) {
                    for (file of _.files_found.items) {
                        reacher.reach_name_read_from_load(ModuleRef{ .File = file }, name)?;
                    }
                }
            }
        } else {
            if (!_.looks_at_every_export) {
                _.looks_at_every_export = true;
                for (file of _.files_found.items) { reacher.reach_every_export(ModuleRef{ .File = file })?; }
            }
        }
        if (!is_new_package || (!is_first && input.any_file_is_named_at_run_time)) { return; }
        let found_list = std.array_list.Managed(FileId).init(_.allocator);
        defer found_list.deinit();
        if (input.any_file_is_named_at_run_time) {
            for (f of input.files.compiled_files()) { if (input.sources.kind(f) == .Program) { found_list.append(f)?; } }
        } else {
            if (_.files_named_at_run_time == null) {
                let named = FilesNamedAtRunTime.init(_.allocator, input)?;
                for (pair of _.files_spelled.items) { * = named.note_spelled(input, pair.first, pair.second)?; }
                _.files_spelled.clearRetainingCapacity();
                _.files_named_at_run_time = named;
            }
            const res = _.files_named_at_run_time.?.find(pkg)?;
            defer res.deinit();
            found_list.appendSlice(res.items)?;
        }
        for (file of found_list.items) { _.take_file_found(reacher, file)?; }
    }
    fn take_file_found(*_, reacher: *Reacher, file: FileId)! {
        const gop = _.is_found.getOrPut(file)?;
        if (gop.found_existing) return;
        _.files_found.append(file)?;
        const module = ModuleRef{ .File = file };
        reacher.evaluate(module)?;
        reacher.reach_answer_of_loader(module)?;
        if (_.looks_at_every_export) {
            reacher.reach_every_export(module)?;
        } else { for (name of _.names_read.items) { reacher.reach_name_read_from_load(module, name)?; } }
    }
    fn note_file_spelled(*_, reacher: *Reacher, file: FileId, spelled: FileId)! {
        if (_.files_named_at_run_time != null) {
            if (_.files_named_at_run_time.?.note_spelled(reacher.walk.input, file, spelled)?) {
                _.take_file_found(reacher, spelled)?;
            }
        } else { _.files_spelled.append(FilePair{ first: file, second: spelled })?; }
    }
}

pub struct Reacher {
    walk: *Walk, found: *Found,
    fn take_step(*_, step: Step)! {
        switch (step) { .Enter es => _.enter_region(es.file, es.region)?, .FollowLook module => _.follow_look(module)?, }
    }
    fn enter_region(*_, file: FileId, region: u32)! {
        let local_interests = std.array_list.Managed(Interest).init(_.walk.allocator);
        defer local_interests.deinit();
        let body_index: usize? = null;
        {
            const units = _.walk.scanned_units(file);
            local_interests.appendSlice(units.interests.items[@as(usize, region)].items)?;
            body_index = units.find_module_with_body(region);
        }
        for (interest of local_interests.items) { _.follow(file, interest)?; }
        if (idx := body_index) { _.enter_body(FoundModuleLoc{ file: file, index: idx })?; }
    }
    fn reach_region(*_, file: FileId, region: u32)! {
        let enum_sym: SymbolId? = null;
        if (@as(usize, file) < _.walk.files.items.len && _.walk.files.items[@as(usize, file)] != null) {
            if (region > 0) {
                const units = &_.walk.files.items[@as(usize, file)].?;
                enum_sym = units.enum_of_unit.get(region - 1);
            }
        }
        if (id := enum_sym) { _.hand_on_object(Sym{ file: file, id: id })?; } _.run_region(file, region)?;
    }
    fn run_region(*_, file: FileId, start_region: u32)! {
        if (@as(usize, file) >= _.walk.files.items.len || _.walk.files.items[@as(usize, file)] == null) { return; }
        const units = &_.walk.files.items[@as(usize, file)].?;
        let reg = start_region;
        while (set_mark(&units.is_region_reached.items[@as(usize, reg)])) {
            _.found.steps.append(Step{ .Enter = EnterStep{ file: file, region: reg } })?;
            if (reg == TOP_LEVEL) break;
            reg = units.units.items[@as(usize, reg - 1)].region_around;
        }
    }
    fn evaluate(*_, module: ModuleRef)! {
        if (loc := _.walk.find_module(module)) {
            const body = _.walk.module_units(loc).body;
            _.reach_region(loc.file, body)?;
            return;
        }
        switch (module) { .Inner inner => _.reach_region(inner.file, TOP_LEVEL)?, else => {}, }
    }
    fn note_statement_runs(*_, importer: FileId, module: ModuleRef)! {
        switch (module) {
            .File target => {
                if (@as(usize, target) < _.walk.waits_for_call.items.len && _.walk.waits_for_call.items[@as(usize, target)]) {
                    _.walk.run_by_statements.put(FilePair{ first: importer, second: target }, {})?;
                }
            },
            .Facade target => {
                if (@as(usize, target) < _.walk.waits_for_call.items.len && _.walk.waits_for_call.items[@as(usize, target)]) {
                    _.walk.run_by_statements.put(FilePair{ first: importer, second: target }, {})?;
                }
            },
            else => {},
        }
    }
    fn reach_single_exporter(
        *_,
        importer: FileId,
        item: ExportedItem,
        req: ModuleRequest,
        exporter: Exporter,
        is_led_by_statement: *bool,
    )! {
        const graph = _.walk.input.graph;
        if (req.kind() == .Import) is_led_by_statement.* = true;
        const target = exporter.file;
        const run_by_call = @as(usize, target) < _.walk.is_run_by_call.items.len
            && _.walk.is_run_by_call.items[@as(usize, target)];
        if (!exporter.is_by_star || !graph.has_no_side_effects(target) || run_by_call) {
            _.note_statement_runs(importer, req.target)?;
            _.evaluate(req.target)?;
        } else { _.reach_imports_of_skipped_file(target)?; }
        _.reach_files_between(target, item)?;
    }
    fn reach_files_between(*_, importer: FileId, item: ExportedItem)! {
        const graph = _.walk.input.graph;
        const definer: ModuleRef = switch (item) {
            .Variable defined => ModuleRef{ .File = defined.file },
            .Name exp_id => graph.synthetic_export(exp_id).module,
            .Namespace module => module,
        };
        _.note_statement_runs(importer, definer)?;
        switch (item) { .Variable defined => { if (defined.file == importer) return; }, else => {}, }
        const item_key = item.hash_val();
        const exps_opt = _.walk.exporters.get(item_key);
        if (exps_opt == null) return;
        let exps_copy = std.array_list.Managed(Exporter).init(_.walk.allocator);
        defer exps_copy.deinit();
        exps_copy.appendSlice(exps_opt.?.items)?;
        const follow_key = mix_u64(@as(u64, importer), item_key);
        const gop = _.walk.followed_imports.getOrPut(follow_key)?;
        if (gop.found_existing) return;
        let is_led_by_statement = find_exporter(exps_copy.items, importer) != null;
        const requests = graph.requests(importer);
        for (req of requests) {
            let target_opt: FileId? = null;
            switch (req.target) {
                .File f => target_opt = f,
                .Facade f => target_opt = f,
                else => {},
            }
            if (target := target_opt) {
                if (exp := find_exporter(exps_copy.items, target)) {
                    _.reach_single_exporter(importer, item, req, exp, &is_led_by_statement)?;
                }
            }
        }
        switch (definer) {
            .Runtime rt_mod => {
                if (is_led_by_statement && graph.kind(importer) != .CommonJs) {
                    _.found.readers_of_built_in_modules.append(FileRuntimePair{ file: importer, runtime: rt_mod })?;
                }
            },
            else => {},
        }
    }
    fn reach_files_behind_file_read_from(*_, accessed: ModuleRef, exp_id: SyntheticExportId)! {
        switch (accessed) {
            .File f => _.reach_files_between(f, ExportedItem{ .Name = exp_id })?,
            .Facade f => _.reach_files_between(f, ExportedItem{ .Name = exp_id })?,
            else => {},
        }
    }
    fn reach_imports_of_skipped_file(*_, file: FileId)! {
        const graph = _.walk.input.graph;
        for (req of graph.requests(file)) {
            if (req.kind() != .Require && runs_when_imported(graph, req.target)) { _.evaluate(req.target)?; }
        }
    }
    fn reach_exporter(*_, module: ModuleRef, binding: ExportBinding)! {
        let file: FileId = 0;
        switch (module) { .File f => file = f, else => { return; }, }
        const item = ExportedItem.of(binding);
        const is_run_by_call = @as(usize, file) < _.walk.is_run_by_call.items.len
            && _.walk.is_run_by_call.items[@as(usize, file)];
        if (exps := _.walk.exporters.get(item.hash_val())) {
            if (exp := find_exporter(exps.items, file)) { if (!exp.is_by_star || is_run_by_call) { _.evaluate(module)?; } }
        }
        _.reach_files_between(file, item)?;
    }
    fn hand_on_object(*_, start_enum: Sym)! {
        const known = KnownMemberValues{ entries_count: 0 };
        const members = _.walk.input.known_objects(&known);
        if (_.walk.input.makes_executable) {
            if (object := members.find_object_with_data_member(start_enum)) {
                _.walk.partly_used_data_objects.put(object, {})?;
                if (!_.walk.files_reading_members.contains(object)) { return; } } } let enumeration = start_enum;
        if (shared := members.find_data_object_shared_by(start_enum)) {
            enumeration = shared;
        } else if (!is_enum_symbol(_.walk.input.files.bound(start_enum.file), start_enum.id)) { return; }
        const gop = _.walk.objects_handed_on.getOrPut(enumeration)?;
        if (gop.found_existing) return;
        let readers_copy = std.array_list.Managed(FileId).init(_.walk.allocator);
        defer readers_copy.deinit();
        if (readers := _.walk.files_reading_members.get(enumeration)) { readers_copy.appendSlice(readers.items)?; }
        for (reader of readers_copy.items) { _.follow(reader, Interest{ .Binding = enumeration })?; }
        let relying_copy = std.array_list.Managed(Sym).init(_.walk.allocator);
        defer relying_copy.deinit();
        if (relying := _.walk.enums_relying_on.get(enumeration)) { relying_copy.appendSlice(relying.items)?; }
        for (rel of relying_copy.items) { _.hand_on_object(rel)?; }
    }
    fn hand_on_data_objects(*_)! {
        const known = KnownMemberValues{ entries_count: 0 };
        const members = _.walk.input.known_objects(&known);
        for (file of _.walk.input.files.compiled_files()) {
            if (object := members.find_data_object(file)) { _.hand_on_object(object)?; }
        }
    }
    fn reach_name_read_from_load(*_, module: ModuleRef, name: Atom)! {
        if (_.walk.has_stored_names(module_with_code(module))) {
            _.reach_every_export(module)?;
        } else { * = _.reach_export(module, name)?; }
    }
    fn look_up_in(*_, enumeration: Sym)! {
        const files = _.walk.input.files;
        let unit_opt: u32? = null;
        if (@as(usize, enumeration.file) < _.walk.files.items.len && _.walk.files.items[@as(usize, enumeration.file)] != null) {
            const units = &_.walk.files.items[@as(usize, enumeration.file)].?;
            unit_opt = units.find_unit(files.hir(enumeration.file), files.bound(enumeration.file), enumeration.id);
        }
        _.walk.bound_variables.put(enumeration, {})?;
        const reg = if (unit_opt != null) unit_opt.? + 1 else TOP_LEVEL;
        _.run_region(enumeration.file, reg)?;
    }
    fn reach_binding(*_, defined: Sym): bool! {
        if (cached := _.walk.reached_bindings.get(defined)) { return cached; } _.hand_on_object(defined)?;
        const can_read = _.reach_new_binding(defined)?;
        _.walk.reached_bindings.put(defined, can_read)?;
        return can_read;
    }
    fn reach_new_binding(*_, defined: Sym): bool! {
        const file = defined.file;
        const id = defined.id;
        if (@as(usize, file) < _.walk.files.items.len && _.walk.files.items[@as(usize, file)] != null) {
            if (mod := find_module_imported_from(_.walk.input, file, id)) { _.note_statement_runs(file, mod)?; }
        }
        switch (_.walk.input.graph.import_binding(file, id)) {
            .Local, .Builtin, .BuiltinMember => {},
            .Variable elsewhere => {
                if (!sym_eql(elsewhere, defined)) {
                    _.evaluate(ModuleRef{ .File = file })?;
                    _.reach_files_between(file, ExportedItem{ .Variable = elsewhere })?;
                    return _.reach_binding(elsewhere);
                }
            },
            .Namespace ns => { _.reach_every_export(ns.module)?; return false; },
            .NamespaceRead nr => { return _.reach_export(nr.module, nr.name); },
            .Synthetic exp_id => {
                _.evaluate(ModuleRef{ .File = file })?;
                if (mod := find_module_imported_from(_.walk.input, file, id)) { _.evaluate(mod)?; }
                _.reach_files_between(file, ExportedItem{ .Name = exp_id })?;
                return _.reach_name(exp_id);
            },
            .Exports module => { _.reach_every_export(module)?; return true; },
            .CapturedBuiltin => return true,
        }
        const files = _.walk.input.files;
        let unit_opt: u32? = null;
        let fill_opt: u32? = null;
        if (@as(usize, file) < _.walk.files.items.len && _.walk.files.items[@as(usize, file)] != null) {
            const units = &_.walk.files.items[@as(usize, file)].?;
            unit_opt = units.find_unit(files.hir(file), files.bound(file), id);
            fill_opt = units.fills_of_namespaces.get(id);
        }
        _.walk.bound_variables.put(defined, {})?;
        const reg = if (unit_opt != null) unit_opt.? + 1 else TOP_LEVEL;
        _.reach_region(file, reg)?;
        if (fill := fill_opt) { _.run_region(file, fill + 1)?; } return _.walk.can_read_this(defined);
    }
    fn reach_tested_binding(*_, defined: Sym)! {
        const file = defined.file;
        const id = defined.id;
        const files = _.walk.input.files;
        let defining_region: u32? = null;
        switch (_.walk.input.graph.import_binding(file, id)) {
            .Local => {
                if (@as(usize, file) < _.walk.files.items.len && _.walk.files.items[@as(usize, file)] != null) {
                    const units = &_.walk.files.items[@as(usize, file)].?;
                    if (unit_id := units.find_unit(files.hir(file), files.bound(file), id)) {
                        const unit = &units.units.items[@as(usize, unit_id)];
                        switch (unit.part) { .ClassBodies => defining_region = unit.region_around, else => {}, }
                    }
                }
            },
            else => {},
        }
        if (reg := defining_region) {
            _.walk.bound_variables.put(defined, {})?;
            _.reach_region(file, reg)?;
        } else { * = _.reach_binding(defined)?; }
    }
    fn reach_export_binding(*_, binding: ExportBinding): bool! {
        return switch (binding) {
            .Variable defined => _.reach_binding(defined),
            .Indirect ind => _.reach_export(ind.module, ind.name),
            .Namespace ns => { _.reach_every_export(ns.module)?; return false; },
            .Synthetic exp_id => _.reach_name(exp_id),
        };
    }
    fn reach_stored_name(*_, module: ModuleRef, name: Atom): bool! {
        _.evaluate(module)?;
        switch (module) {
            .File f => _.walk.names_read_from_objects.put(FileAtomPair{ file: f, atom: name }, {})?,
            else => {},
        }
        if (loc := _.walk.find_module(module)) {
            let store_units = std.array_list.Managed(u32).init(_.walk.allocator);
            defer store_units.deinit();
            if (u_list := _.walk.module_units(loc).stores.get(name)) { store_units.appendSlice(u_list.items)?; }
            for (u of store_units.items) { _.reach_region(loc.file, u + 1)?; }
        }
        for (source of _.walk.input.graph.cjs_sources_of_spread_name(module, name)) {
            * = _.reach_named_member(source, name)?;
        }
        return !_.walk.input.graph.ignores_this(module, name);
    }
    fn reach_files_behind(*_, module: ModuleRef, member: Member)! {
        const file_opt = module.file_id();
        if (file_opt == null) return;
        const file = file_opt.?;
        switch (member) {
            .Variable exp_id => _.reach_files_between(file, ExportedItem{ .Name = exp_id })?,
            .Copy exp_id => _.reach_files_between(file, ExportedItem{ .Name = exp_id })?,
            .Binding defined => _.reach_files_between(file, ExportedItem{ .Variable = defined })?,
            else => {},
        }
    }
    fn reach_name(*_, exp_id: SyntheticExportId): bool! {
        const graph = _.walk.input.graph;
        const exp = graph.synthetic_export(exp_id).*;
        if (!_.walk.has_stored_names(exp.module)) { _.evaluate(exp.module)?; return true; }
        const can_read = _.reach_stored_name(exp.module, exp.name)?;
        const returned = graph.cjs_member_behind_getter(exp.module, exp.name);
        if (ret := returned) {
            _.reach_files_behind(exp.module, ret)?;
            return switch (ret) {
                .Variable r_exp => _.reach_name(r_exp),
                .Binding r_sym => _.reach_binding(r_sym),
                else => can_read,
            };
        }
        return can_read;
    }
    fn reach_named_member(*_, module: ModuleRef, name: Atom): bool! {
        _.evaluate(module)?;
        const graph = _.walk.input.graph;
        let mem_opt = graph.member_named(module, name);
        if (mem_opt == null) { mem_opt = graph.cjs_member_named(module, name); } if (mem := mem_opt) {
            _.reach_files_behind(module, mem)?;
            return switch (mem) {
                .Variable exp_id => _.reach_name(exp_id),
                .Copy exp_id => _.reach_name(exp_id),
                .Binding defined => _.reach_binding(defined),
                .OnObject => { _.look_at(module)?; return false; },
                else => false,
            };
        }
        return false;
    }
    fn read_name_from_object(*_, file: FileId, name: Atom)! {
        const gop = _.walk.names_read_from_objects.getOrPut(FileAtomPair{ file: file, atom: name })?;
        if (!gop.found_existing) { _.read_name_from_files_that_hand_it_on(file, name)?; }
    }
    fn read_name_from_files_that_hand_it_on(*_, start_file: FileId, start_name: Atom)! {
        const graph = _.walk.input.graph;
        let pending = std.array_list.Managed(FileAtomPair).init(_.walk.allocator);
        defer pending.deinit();
        pending.append(FileAtomPair{ file: start_file, atom: start_name })?;
        while (pending.items.len > 0) {
            const pair = pending.pop().?;
            const file = pair.file;
            const name = pair.atom;
            if (hand := graph.find_what_hands_on_names(file, name)) {
                switch (hand.source) {
                    .File src => {
                        const gop = _.walk.names_read_from_objects.getOrPut(FileAtomPair{ file: src, atom: hand.listed })?;
                        if (!gop.found_existing) { pending.append(FileAtomPair{ file: src, atom: hand.listed })?; }
                    },
                    else => {},
                }
                continue;
            }
            for (star of graph.unlisted_stars_that_bring(file, name)) {
                const gop = _.walk.names_read_from_objects.getOrPut(FileAtomPair{ file: star, atom: name })?;
                if (!gop.found_existing) { pending.append(FileAtomPair{ file: star, atom: name })?; }
            }
            if (graph.is_brought_by_star(file, name)) {
                if (@as(usize, file) < _.walk.names_by_star.items.len) {
                    if (_.walk.names_by_star.items[@as(usize, file)] == null) {
                        _.walk.names_by_star.items[@as(usize, file)] = graph.list_names_by_star(file);
                    }
                    const nbs = _.walk.names_by_star.items[@as(usize, file)].?;
                    for (it of nbs.files_list) {
                        const gop = _.walk.names_read_from_objects.getOrPut(FileAtomPair{ file: it, atom: name })?;
                        if (!gop.found_existing) { pending.append(FileAtomPair{ file: it, atom: name })?; }
                    }
                }
            }
            if (!graph.has_dynamic_names(file) || !graph.takes_export_from_star(file, name)) { continue; }
            for (star of graph.dynamic_stars_that_list(file, name)) {
                const gop = _.walk.names_read_from_objects.getOrPut(FileAtomPair{ file: star, atom: name })?;
                if (!gop.found_existing) { pending.append(FileAtomPair{ file: star, atom: name })?; }
            }
        }
    }
    fn reach_export(*_, module: ModuleRef, name: Atom): bool! {
        switch (module_with_code(module)) { .File f => _.read_name_from_object(f, name)?, else => {}, }
        return _.reach_bound_export(module, name);
    }
    fn reach_bound_export(*_, raw_module: ModuleRef, name: Atom): bool! {
        const module = module_with_code(raw_module);
        if (_.walk.has_stored_names(module)) { return _.reach_named_member(module, name); } const graph = _.walk.input.graph;
        return switch (graph.find_export(module, name)) {
            .Found binding => {
                switch (binding) {
                    .Synthetic copy => {
                        switch (module) {
                            .File f => {
                                if (graph.cjs_may_stay_empty(copy)
                                    && @as(usize, f) < _.walk.files.items.len
                                    && _.walk.files.items[@as(usize, f)] != null)
                                {
                                    let stars = std.array_list.Managed(FileId).init(_.walk.allocator);
                                    defer stars.deinit();
                                    stars.appendSlice(_.walk.files.items[@as(usize, f)].?.star_targets.items)?;
                                    if (stars.items.len > 0) {
                                        const gop = _.walk.names_asked_of_stars.getOrPut(FileAtomPair{ file: f, atom: name })?;
                                        if (!gop.found_existing) {
                                            _.evaluate(module)?;
                                            for (target of stars.items) {
                                                const tm = ModuleRef{ .File = target };
                                                _.evaluate(tm)?;
                                                * = _.reach_export(tm, name)?;
                                            }
                                        }
                                    }
                                }
                            },
                            else => {},
                        }
                    },
                    else => {},
                }
                _.reach_exporter(module, binding)?;
                return _.reach_export_binding(binding);
            },
            .Unknown => { _.reach_every_export(module)?; return false; },
            .Absent => {
                _.evaluate(module)?;
                switch (module) {
                    .File f => {
                        if (contains_u32(graph.ambiguous_names(f), name)) {
                            const gop = _.walk.names_asked_of_stars.getOrPut(FileAtomPair{ file: f, atom: name })?;
                            if (!gop.found_existing) {
                                for (req of graph.requests(f)) {
                                    if (req.is_dynamic_star_export()) { * = _.reach_export(req.target, name)?; }
                                }
                            }
                        }
                    },
                    else => {},
                }
                return false;
            },
        };
    }
    fn look_at(*_, raw_module: ModuleRef)! {
        const module = module_with_code(raw_module);
        const loc_opt = _.walk.find_module(module);
        if (loc_opt == null) return;
        const mu = _.walk.module_units_mut(loc_opt.?);
        if (set_mark(&mu.is_every_export_reached)) { _.found.steps.append(Step{ .FollowLook = module })?; }
    }
    fn reach_every_export(*_, module: ModuleRef)! { _.evaluate(module)?; _.look_at_all_of(module)?; }
    fn look_at_all_of(*_, module: ModuleRef)! {
        _.look_at(module)?;
        switch (module_with_code(module)) {
            .File f => {
                if ((@as(usize, f) >= _.walk.files.items.len || _.walk.files.items[@as(usize, f)] == null)
                    && _.walk.input.graph.has_record(f))
                {
                    for (ex of _.walk.input.graph.exports(f)) {
                        switch (ex.binding) { .Variable variable => _.hand_on_object(variable)?, else => {}, }
                    }
                }
            },
            else => {},
        }
    }
    fn reach_what_object_shows(*_, loc: FoundModuleLoc)! {
        const graph = _.walk.input.graph;
        let mod_ref = ModuleRef{ .File = loc.file };
        let units_to_reach = std.array_list.Managed(u32).init(_.walk.allocator);
        defer units_to_reach.deinit();
        {
            const shown = _.walk.module_units_mut(loc);
            if (!set_mark(&shown.is_object_shown)) return;
            mod_ref = shown.module;
            let it = shown.stores.valueIterator();
            while (lst := it.next()) { units_to_reach.appendSlice(lst.items)?; }
            units_to_reach.appendSlice(shown.parts_of_object.items)?;
        }
        for (u of units_to_reach.items) { _.reach_region(loc.file, u + 1)?; }
        for (source of graph.object_sources(mod_ref)) { _.reach_every_export(source)?; }
        if (loc.index != 0) return;
        for (ex of graph.exports(loc.file)) {
            _.read_name_from_files_that_hand_it_on(loc.file, ex.name)?;
            _.reach_files_between(loc.file, ExportedItem.of(ex.binding))?;
            * = _.reach_export_binding(ex.binding)?;
        }
        for (req of graph.requests(loc.file)) { if (req.is_dynamic_star_export()) { _.reach_every_export(req.target)?; } }
    }
    fn follow_look(*_, module: ModuleRef)! {
        if (_.walk.has_stored_names(module)) {
            let takers_copy = std.array_list.Managed(ModuleRef).init(_.walk.allocator);
            defer takers_copy.deinit();
            if (t_list := _.walk.takers.get(module.hash_val())) { takers_copy.appendSlice(t_list.items)?; }
            for (taker of takers_copy.items) { _.look_at(taker)?; }
        }
        if (loc := _.walk.find_module(module)) {
            if (_.walk.is_body_reached(loc)) { _.reach_what_object_shows(loc)?; return; }
        }
        for (source of _.walk.input.graph.object_sources(module)) { _.look_at(source)?; }
    }
    fn enter_body(*_, loc: FoundModuleLoc)! {
        if (loc.index == 0) {
            let awaited_copy = std.array_list.Managed(Atom).init(_.walk.allocator);
            defer awaited_copy.deinit();
            if (aw := _.walk.names_awaiting_exporter.get(loc.file)) { awaited_copy.appendSlice(aw.items)?; }
            for (name of awaited_copy.items) { * = _.reach_export(ModuleRef{ .File = loc.file }, name)?; }
        }
        const entered = _.walk.module_units(loc);
        const mod_ref = entered.module;
        if (is_marked(&entered.is_every_export_reached)) {
            _.reach_what_object_shows(loc)?;
        } else if (_.walk.has_stored_names(mod_ref) && _.walk.input.graph.shape(mod_ref) == .Value) { _.look_at(mod_ref)?; }
    }
    fn keep_module_object(*_, file: FileId)! {
        const units = _.walk.scanned_units_mut(file);
        if (set_mark(&units.keeps_module_object)) { _.look_at(ModuleRef{ .File = file })?; }
    }
    fn keep_every_module_object(*_, file: FileId)! { _.found.files_naming_ways.append(file)?; _.visit_module_objects()?; }
    fn visit_module_objects(*_)! {
        if (!set_mark(&_.walk.keeps_every_module_object)) return;
        let idx: usize = 0;
        while (idx < _.walk.files.items.len) : (idx += 1) {
            if (_.walk.files.items[idx] != null) {
                const file: FileId = @intCast(idx);
                const units = &_.walk.files.items[idx].?;
                if (_.walk.may_have_module_object(file, units)) { _.look_at(ModuleRef{ .File = file })?; }
            }
        }
        _.hand_on_data_objects()?;
    }
    fn note_answer_of_require(*_, referrer: ModuleRef, target: ModuleRef)! {
        if (_.walk.may_be_main == .AnyFile || _.walk.input.graph.shape(referrer) != .EsModule) {
            _.give_module_object(target)?;
        }
    }
    fn give_module_object(*_, module: ModuleRef)! {
        let file_opt: FileId? = null;
        switch (module) {
            .File f => file_opt = f,
            .Facade f => file_opt = f,
            else => {},
        }
        if (file := file_opt) {
            if (@as(usize, file) < _.walk.files.items.len && _.walk.files.items[@as(usize, file)] != null) {
                const units = &_.walk.files.items[@as(usize, file)].?;
                if (set_mark(&units.has_object_made_by_require) && is_marked(&_.walk.keeps_every_module_object)) {
                    _.look_at(ModuleRef{ .File = file })?;
                }
            }
        }
    }
    fn reach_answer_of_loader(*_, module: ModuleRef)! {
        _.reach_names_loader_looks_for(module)?;
        const graph = _.walk.input.graph;
        for (form_file of graph.forms_require_checks_first(module)) {
            const form = ModuleRef{ .File = form_file };
            if (graph.interop_kind(form) != .Data) { _.reach_names_loader_looks_for(form)?; _.look_at(form)?; }
        }
    }
    fn reach_names_loader_looks_for(*_, module: ModuleRef)! {
        _.give_module_object(module)?;
        const graph = _.walk.input.graph;
        switch (graph.find_export(module, KNOWN_ES_MODULE)) {
            .Found => { * = _.reach_export(module, KNOWN_ES_MODULE)?; },
            else => {},
        }
        if (mod_exp := _.walk.input.files.atoms.lookup("module.exports")) {
            switch (graph.find_export(module, mod_exp)) { .Found => { * = _.reach_export(module, mod_exp)?; }, else => {}, }
        }
    }
    fn reach_module_object(*_, file: FileId, owner: ModuleObjectOwner, object_use: ModuleObjectUse)! {
        if (owner == .EntryPoint && _.walk.may_be_main == .NoCommonJsFile) { return; } switch (object_use) {
            .Tested => _.found.files_naming_ways.append(file)?,
            .HolderEscaped => { _.found.files_exposing_global_object.append(file)?; _.visit_module_objects()?; },
            .ParentTested, .Parent, .Children, .Escaped => { _.keep_every_module_object(file)?; },
            .Field fld => {
                if (owner == .EntryPoint) {
                    _.keep_every_module_object(file)?;
                } else if (fld == .Id && _.walk.find_commonjs_main() == null) { _.found.files_naming_ways.append(file)?; }
            },
            .Object => {
                if (owner == .EntryPoint) {
                    _.keep_every_module_object(file)?;
                } else if (owner == .OwnFile) { _.keep_module_object(file)?; }
            },
        }
    }
    fn call_off_namespace(*_, defined: Sym, accessed: ModuleRef, can_read: bool)! {
        if (can_read) { _.found.functions_given_namespaces.append(defined)?; _.reach_every_export(accessed)?; }
    }
    fn follow(*_, file: FileId, interest: Interest)! {
        switch (interest) {
            .Unit unit => _.reach_region(file, unit + 1)?,
            .Piece unit => _.run_region(file, unit + 1)?,
            .LoadByUnknownName => { _.found.loads_by_unknown_names.append(FileOptAtomPair{ file: file, name: null })?; },
            .NameReadFromLoadByUnknownName name => {
                _.found.loads_by_unknown_names.append(FileOptAtomPair{ file: file, name: name })?;
            },
            .LoadOfIsolatedCode => _.found.loads_isolated_code = true,
            .FileSpelled spelled => { _.found.files_spelled.append(FilePair{ first: file, second: spelled })?; },
            .FileLeftToLoader found_file => { _.found.files_left_to_loader.append(found_file)?; },
            .FileThatComputedNameMayAskFor found_file => {
                _.found.files_that_computed_names_may_ask_for.append(found_file)?;
            },
            .TestedBinding defined => {
                _.reach_files_between(file, ExportedItem{ .Variable = defined })?;
                _.reach_tested_binding(defined)?;
            },
            .KnownVariable variable => { _.reach_files_between(file, ExportedItem{ .Variable = variable })?; },
            .KnownMember enumeration => {
                _.reach_files_between(file, ExportedItem{ .Variable = enumeration })?;
                if (_.walk.input.graph.kind(enumeration.file) != .Data) {
                    _.evaluate(ModuleRef{ .File = enumeration.file })?;
                }
                if (_.walk.objects_handed_on.contains(enumeration)) {
                    _.follow(file, Interest{ .Binding = enumeration })?;
                } else {
                    const pair = SymFilePair{ sym: enumeration, file: file };
                    const gop = _.walk.members_read.getOrPut(pair)?;
                    if (!gop.found_existing) { _.found.members_read.append(pair)?; } } }, .Lookup enumeration => {
                _.reach_files_between(file, ExportedItem{ .Variable = enumeration })?;
                _.look_up_in(enumeration)?;
            },
            .HandedOnObject enumeration => _.hand_on_object(enumeration)?,
            .Binding defined => {
                _.reach_files_between(file, ExportedItem{ .Variable = defined })?;
                * = _.reach_binding(defined)?;
            },
            .CalledBinding cbi => {
                _.reach_files_between(file, ExportedItem{ .Variable = cbi.defined })?;
                if (_.reach_binding(cbi.defined)?) { _.reach_every_export(cbi.accessed)?; } }, .CalledOffNamespace cbi => {
                _.reach_files_between(file, ExportedItem{ .Variable = cbi.defined })?;
                const can_read = _.reach_binding(cbi.defined)?;
                _.call_off_namespace(cbi.defined, cbi.accessed, can_read)?;
            },
            .Evaluation module => _.evaluate(module)?,
            .Require req => {
                const key = mix_u64(req.referrer.hash_val(), req.target.hash_val());
                _.walk.required.put(key, {})?;
                _.evaluate(req.target)?;
                _.note_answer_of_require(req.referrer, req.target)?;
            },
            .AnswerOfLoader target => _.reach_answer_of_loader(target)?,
            .Request module => {
                if (!_.walk.is_request_waiting(file, module)) { _.note_statement_runs(file, module)?; _.evaluate(module)?; }
            },
            .Star target => {
                if (@as(usize, target) < _.walk.is_run_by_call.items.len && _.walk.is_run_by_call.items[@as(usize, target)]) {
                    const tm = ModuleRef{ .File = target };
                    _.note_statement_runs(file, tm)?;
                    _.evaluate(tm)?;
                }
            },
            .UsedImport target => _.note_statement_runs(file, ModuleRef{ .File = target })?,
            .HandedOnNamespace module => {
                if (contains_module_ref(_.walk.input.graph.namespace_values(file), module)) { _.evaluate(module)?; }
                _.reach_files_between(file, ExportedItem{ .Namespace = module })?;
            },
            .RequiredName pair => {
                const mod_ref = ModuleRef{ .File = pair.file };
                if (loc := _.walk.find_module(mod_ref)) {
                    const gop = _.walk.names_looked_for.getOrPut(pair)?;
                    if (!gop.found_existing) {
                        if (_.walk.is_body_reached(loc)) {
                            * = _.reach_export(mod_ref, pair.atom)?;
                        } else { _.found.names_awaiting_exporter.append(pair)?; }
                    }
                }
            },
            .Export ei => { * = _.reach_export(ei.module, ei.name)?; },
            .CalledExport ei => { if (_.reach_export(ei.module, ei.name)?) { _.reach_every_export(ei.module)?; } },
            .BoundExport ei => { * = _.reach_bound_export(ei.module, ei.name)?; },
            .CalledBoundExport cbe => {
                * = _.reach_bound_export(cbe.module, cbe.name)?;
                const can_read = _.reach_binding(cbe.variable)?;
                _.call_off_namespace(cbe.variable, cbe.module, can_read)?;
            },
            .NamespaceExport ei => {
                const module = module_with_code(ei.module);
                switch (module) { .File f => _.read_name_from_object(f, ei.name)?, else => {}, }
                switch (_.walk.input.graph.find_export(module, ei.name)) {
                    .Found binding => {
                        switch (binding) {
                            .Namespace ns => { _.reach_exporter(module, binding)?; _.evaluate(ns.module)?; },
                            else => {},
                        }
                    },
                    else => {},
                }
            },
            .EveryExport module => _.reach_every_export(module)?,
            .Name ni => {
                _.evaluate(ni.accessed)?;
                _.reach_files_behind_file_read_from(ni.accessed, ni.export_id)?;
                _.reach_files_between(file, ExportedItem{ .Name = ni.export_id })?;
                * = _.reach_name(ni.export_id)?;
            },
            .LinkedName ni => { _.evaluate(ni.accessed)?; * = _.reach_name(ni.export_id)?; },
            .CalledName ni => {
                _.evaluate(ni.accessed)?;
                _.reach_files_behind_file_read_from(ni.accessed, ni.export_id)?;
                _.reach_files_between(file, ExportedItem{ .Name = ni.export_id })?;
                const is_stored = _.walk.has_stored_names(_.walk.input.graph.synthetic_export(ni.export_id).module);
                if (_.reach_name(ni.export_id)? && is_stored) { _.reach_every_export(ni.accessed)?; }
            },
            .ModuleObject mo => { _.reach_module_object(file, mo.owner, mo.object_use)?; },
            .EntryOfModuleCache => _.keep_every_module_object(file)?,
            .DeletionFromModuleCache entry => {
                _.found.deletions_from_module_cache.append(FileExprPair{ file: file, expr: entry })?;
            },
            .StoreIntoModuleCache entry => {
                _.found.stores_into_module_cache.append(FileExprPair{ file: file, expr: entry })?;
            },
            .ModuleCacheHandedOn place => {
                _.found.places_that_hand_module_cache_on.append(FileExprPair{ file: file, expr: place })?;
            },
            .StoreOfLoaderFunction replaced_opt => {
                _.keep_every_module_object(file)?;
                _.found.stores_loader_function = true;
                if (rep := replaced_opt) {
                    _.found.replaced_loader_hooks.append(ReplacedLoaderHook{
                        file: file,
                        assignment: rep.assignment,
                        hook: rep.hook,
                    })?;
                }
            },
        }
    }
}

pub fn package_of(path: []const u8): []const u8 {
    const folder = "/node_modules/";
    const at_opt = std.mem.lastIndexOf(u8, path, folder);
    if (at_opt == null) return "";
    const name_start = at_opt.? + folder.len;
    const parts: usize = if (name_start < path.len && path[name_start] == '@') 2 else 1;
    let found_slashes: usize = 0;
    let last_slash: usize = path.len;
    let idx = name_start;
    while (idx < path.len) : (idx += 1) {
        if (path[idx] == '/') {
            found_slashes += 1;
            last_slash = idx;
            if (found_slashes == parts) break;
        }
    }
    return path[0..last_slash];
}

pub fn directory_of_path(path: []const u8): []const u8 {
    if (pos := std.mem.lastIndexOfScalar(u8, path, '/')) { return path[0..pos]; } return "";
}

pub fn split_slash(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed([]const u8)! {
    let out = std.array_list.Managed([]const u8).init(allocator);
    errdefer out.deinit();
    let start: usize = 0;
    let idx: usize = 0;
    while (idx <= text.len) : (idx += 1) {
        if (idx == text.len || text[idx] == '/') { out.append(text[start..idx])?; start = idx + 1; }
    }
    return out;
}

pub fn find_root_folders_spelled(
    allocator: std.mem.Allocator, files: *const Files,
    sources: *const Sources, raw_root: []const u8,
): std.array_list.Managed(u8)! {
    let root_dir = raw_root;
    if (root_dir.len > 0 && root_dir[root_dir.len - 1] == '/') { root_dir = root_dir[0 .. root_dir.len - 1]; }
    let folders_of_root = split_slash(allocator, root_dir)?;
    defer folders_of_root.deinit();
    let most: usize = 0;
    for (file of files.compiled_files()) {
        if (sources.kind(file) == .Program) {
            const c = count_root_folders_spelled(allocator, files, file, folders_of_root.items)?;
            if (c > most) most = c;
        }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const start_idx = if (most <= folders_of_root.items.len) folders_of_root.items.len - most else 0;
    let i = start_idx;
    while (i < folders_of_root.items.len) : (i += 1) {
        if (i > start_idx) out.append('/')?;
        out.appendSlice(folders_of_root.items[i])?;
    }
    return out;
}

pub fn count_root_folders_spelled(
    allocator: std.mem.Allocator, files: *const Files,
    file: FileId, folders_of_root: []const []const u8,
): usize! {
    const dir = directory_of_path(files.module(file).file_name());
    let folders_of_file = split_slash(allocator, dir)?;
    defer folders_of_file.deinit();
    let texts = std.array_list.Managed(Atom).init(allocator);
    defer texts.deinit();
    for (expr of files.hir(file).exprs) { switch (expr.kind) { .String s => texts.append(s)?, else => {}, } }
    const analysis = files.analysis(file);
    for (r of analysis.module_relative_reads) { texts.append(r.text)?; }
    for (r of analysis.reads_ruled_out) { texts.append(r.text)?; }
    let most: usize = 0;
    for (atom of texts.items) {
        let text = files.atoms.bytes(atom);
        if (text.len >= 2 && text[0] == '.' && text[1] == '/') { text = text[2..]; }
        if (text.len < 3 || text[0] != '.' || text[1] != '.' || text[2] != '/') { continue; }
        let parts = split_slash(allocator, text)?;
        defer parts.deinit();
        let ups: usize = 0;
        while (ups < parts.items.len && std.mem.eql(u8, parts.items[ups], "..")) : (ups += 1) {}
        if (ups > folders_of_file.items.len) continue;
        const top = folders_of_file.items.len - ups;
        if (top >= folders_of_root.len) continue;
        let prefix_eq = true;
        let k: usize = 0;
        while (k < top) : (k += 1) {
            if (!std.mem.eql(u8, folders_of_file.items[k], folders_of_root[k])) { prefix_eq = false; break; }
        }
        if (!prefix_eq) continue;
        const above = folders_of_root.len - top;
        if (above > most && ups + above <= parts.items.len) {
            let suffix_eq = true;
            let j: usize = 0;
            while (j < above) : (j += 1) {
                if (!std.mem.eql(u8, parts.items[ups + j], folders_of_root[top + j])) { suffix_eq = false; break; }
            }
            if (suffix_eq) most = above;
        }
    }
    return most;
}

pub fn host_loader_kind(loader: HostLoaderId): HostLoaderKind {
    if (loader == 1 || loader == 2 || loader == 3) return .CodeLoader;
    if (loader == 0) return .None;
    return .NonCodeLoader;
}

pub fn is_code_form(files: *const Files, file: FileId): bool {
    if (comp := files.compiled(file)) { return host_loader_kind(comp.loader) == .CodeLoader; } return false;
}

pub struct FilesNamedAtRunTime {
    allocator: std.mem.Allocator,
    numbers_of_packages: std.AutoHashMap(u64, u32),
    files_spelled: std.array_list.Managed(std.array_list.Managed(FileId)),
    files_beside: std.array_list.Managed(std.array_list.Managed(u32)),
    packages_beside: std.array_list.Managed(std.array_list.Managed(u32)), is_asked: std.array_list.Managed(bool),
    static fn init(allocator: std.mem.Allocator, input: *const ProgramReachInput): FilesNamedAtRunTime! {
        const files = input.files;
        let numbers_of_packages = std.AutoHashMap(u64, u32).init(allocator);
        errdefer numbers_of_packages.deinit();
        let package_by_file = std.array_list.Managed(u32).init(allocator);
        defer package_by_file.deinit();
        let fi: usize = 0;
        while (fi < files.modules.len) : (fi += 1) { package_by_file.append(std.math.maxInt(u32))?; }
        let files_beside = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*l of files_beside.items) l.deinit(); files_beside.deinit(); }
        let packages_beside = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*l of packages_beside.items) l.deinit(); packages_beside.deinit(); }
        for (file of files.compiled_files()) {
            if (input.sources.kind(file) != .Program) continue;
            let touched = std.array_list.Managed(u32).init(allocator);
            errdefer touched.deinit();
            const f_num = get_or_assign_package_num(files, &numbers_of_packages, package_by_file.items, file)?;
            touched.append(f_num)?;
            for (req of input.graph.requests(file)) {
                switch (req.target) {
                    .File t => {
                        const t_num = get_or_assign_package_num(files, &numbers_of_packages, package_by_file.items, t)?;
                        touched.append(t_num)?;
                    },
                    .Facade t => {
                        const t_num = get_or_assign_package_num(files, &numbers_of_packages, package_by_file.items, t)?;
                        touched.append(t_num)?;
                    },
                    else => {},
                }
            }
            sort_and_dedup_u32(&touched);
            if (touched.items.len > 0) {
                const highest = @as(usize, touched.items[touched.items.len - 1]);
                while (files_beside.items.len <= highest) {
                    files_beside.append(std.array_list.Managed(u32).init(allocator))?;
                }
            }
            const pb_idx: u32 = @intCast(packages_beside.items.len);
            for (pkg of touched.items) { files_beside.items[@as(usize, pkg)].append(pb_idx)?; }
            packages_beside.append(touched)?;
        }
        let is_asked = std.array_list.Managed(bool).init(allocator);
        errdefer is_asked.deinit();
        let files_spelled = std.array_list.Managed(std.array_list.Managed(FileId)).init(allocator);
        errdefer { for (*l of files_spelled.items) l.deinit(); files_spelled.deinit(); }
        let i: usize = 0;
        while (i < files_beside.items.len) : (i += 1) {
            is_asked.append(false)?;
            files_spelled.append(std.array_list.Managed(FileId).init(allocator))?;
        }
        return FilesNamedAtRunTime{
            allocator: allocator,
            numbers_of_packages: numbers_of_packages,
            files_spelled: files_spelled,
            files_beside: files_beside,
            packages_beside: packages_beside,
            is_asked: is_asked,
        };
    }
    ~init() {
        _.numbers_of_packages.deinit();
        for (*l of _.files_spelled.items) l.deinit();
        _.files_spelled.deinit();
        for (*l of _.files_beside.items) l.deinit();
        _.files_beside.deinit();
        for (*l of _.packages_beside.items) l.deinit();
        _.packages_beside.deinit(); _.is_asked.deinit();
    }
    fn note_spelled(*_, input: *const ProgramReachInput, file: FileId, spelled: FileId): bool! {
        const pkg = package_of(input.files.module(file).file_name());
        const num_opt = _.numbers_of_packages.get(hash_bytes_fx(pkg));
        if (num_opt == null) return false;
        const number = @as(usize, num_opt.?);
        if (number >= _.is_asked.items.len) return false;
        if (!_.is_asked.items[number]) { _.files_spelled.items[number].append(spelled)?; } return _.is_asked.items[number];
    }
    fn find(*_, pkg: []const u8): std.array_list.Managed(FileId)! {
        let found = std.array_list.Managed(FileId).init(_.allocator);
        errdefer found.deinit();
        const num_opt = _.numbers_of_packages.get(hash_bytes_fx(pkg));
        if (num_opt == null) return found;
        const number = @as(usize, num_opt.?);
        if (number >= _.files_beside.items.len) return found;
        let beside_copy = std.array_list.Managed(u32).init(_.allocator);
        defer beside_copy.deinit();
        beside_copy.appendSlice(_.files_beside.items[number].items)?;
        _.files_beside.items[number].clearRetainingCapacity();
        for (beside of beside_copy.items) {
            const pb = &_.packages_beside.items[@as(usize, beside)];
            for (neighbor of pb.items) {
                const n_idx = @as(usize, neighbor);
                if (_.is_asked.items[n_idx]) continue;
                _.is_asked.items[n_idx] = true;
                found.appendSlice(_.files_spelled.items[n_idx].items)?;
                _.files_spelled.items[n_idx].clearRetainingCapacity();
            }
            pb.clearRetainingCapacity();
        }
        sort_and_dedup_u32(&found);
        return found;
    }
}

pub fn get_or_assign_package_num(
    files: *const Files,
    numbers: *std.AutoHashMap(u64, u32),
    package_by_file: []u32, file: FileId,
): u32! {
    const idx = @as(usize, file);
    if (idx < package_by_file.len && package_by_file[idx] != std.math.maxInt(u32)) { return package_by_file[idx]; }
    const pkg = package_of(files.module(file).file_name());
    const h = hash_bytes_fx(pkg);
    const next: u32 = @intCast(numbers.count());
    const gop = numbers.getOrPut(h)?;
    if (!gop.found_existing) { gop.value_ptr.* = next; } const assigned = gop.value_ptr.*;
    if (idx < package_by_file.len) { package_by_file[idx] = assigned; } return assigned;
}

pub fn asks_what_files_spell(input: *const ProgramReachInput): bool {
    return !input.any_file_is_named_at_run_time && input.graph.knows_spelled_files_flag;
}

pub struct WhoHandsOnWhatResult {
    exporters: std.AutoHashMap(u64, std.array_list.Managed(Exporter)),
    takers: std.AutoHashMap(u64, std.array_list.Managed(ModuleRef)),
}

pub struct AddedExporterEntry { item_key: u64, file: FileId, is_by_star: bool, }
pub struct ItemFilePairKey { item_key: u64, file: FileId, }
pub fn find_who_hands_on_what(
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    files: []const FileUnits?, scanned_files: []const FileId,
): WhoHandsOnWhatResult! {
    let exporters = std.AutoHashMap(u64, std.array_list.Managed(Exporter)).init(allocator);
    errdefer {
        let it = exporters.valueIterator();
        while (l := it.next()) l.deinit();
        exporters.deinit();
    }
    let takers = std.AutoHashMap(u64, std.array_list.Managed(ModuleRef)).init(allocator);
    errdefer {
        let it = takers.valueIterator();
        while (l := it.next()) l.deinit();
        takers.deinit();
    }
    for (file of scanned_files) {
        if (@as(usize, file) < files.len && files[@as(usize, file)] != null) {
            const units = &files[@as(usize, file)].?;
            for (taker of units.modules.items) {
                for (source of input.graph.name_sources(taker.module)) {
                    const src_key = module_with_code(source).hash_val();
                    const gop = takers.getOrPut(src_key)?;
                    if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(ModuleRef).init(allocator); }
                    gop.value_ptr.append(taker.module)?;
                }
            }
        }
        for (ex of input.graph.exports(file)) {
            const item = ExportedItem.of(ex.binding);
            switch (item) { .Variable defined => { if (defined.file == file) continue; }, else => {}, }
            const is_by_star = ex.origin != .Own;
            let behind_opt: ExportedItem? = null;
            switch (ex.binding) {
                .Synthetic shown_id => {
                    const shown = input.graph.synthetic_export(shown_id);
                    if (v := input.graph.cjs_variable_behind_getter(shown.module, shown.name)) {
                        behind_opt = ExportedItem{ .Name = v };
                    }
                },
                else => {},
            }
            append_or_merge_exporter(allocator, &exporters, item.hash_val(), file, is_by_star)?;
            if (behind := behind_opt) {
                append_or_merge_exporter(allocator, &exporters, behind.hash_val(), file, is_by_star)?;
            }
        }
    }
    {
        let it = exporters.valueIterator();
        while (lst := it.next()) { sort_exporters_by_file(lst.items); }
    }
    let added = std.AutoHashMap(ItemFilePairKey, bool).init(allocator);
    defer added.deinit();
    let commonjs_items = std.array_list.Managed(ItemFilePairKey).init(allocator);
    defer commonjs_items.deinit();
    for (entry of input.graph.cjs_names_bound_elsewhere) {
        let item_opt: ExportedItem? = null;
        switch (entry.member) {
            .Variable exp_id => item_opt = ExportedItem{ .Name = exp_id },
            .Binding defined => item_opt = ExportedItem{ .Variable = defined },
            else => continue,
        }
        const item = item_opt.?;
        const item_key = item.hash_val();
        switch (entry.module) {
            .File f => {
                let is_self_var = false;
                switch (item) { .Variable defined => is_self_var = defined.file == f, else => {}, }
                if (is_self_var || try_add_exporter(&exporters, &added, item_key, f, false)?) {
                    commonjs_items.append(ItemFilePairKey{ item_key: item_key, file: f })?;
                }
            },
            else => {},
        }
    }
    let syn_idx: u32 = 0;
    while (syn_idx < input.graph.synthetic_exports_list.len) : (syn_idx += 1) {
        const exp = input.graph.synthetic_exports_list[syn_idx];
        switch (exp.module) {
            .File f => {
                if (exp.name != KNOWN_DEFAULT) {
                    const item_key = (ExportedItem{ .Name = syn_idx }).hash_val();
                    commonjs_items.append(ItemFilePairKey{ item_key: item_key, file: f })?;
                }
            },
            else => {},
        }
    }
    if (commonjs_items.items.len > 0) {
        let takers_by_star = std.AutoHashMap(FileId, std.array_list.Managed(FileId)).init(allocator);
        defer {
            let it = takers_by_star.valueIterator();
            while (l := it.next()) l.deinit();
            takers_by_star.deinit();
        }
        let fi: usize = 0;
        while (fi < files.len) : (fi += 1) {
            if (files[fi] == null) continue;
            const taker: FileId = @intCast(fi);
            for (req of input.graph.requests(taker)) {
                if (!req.is_dynamic_star_export()) continue;
                switch (req.target) {
                    .File target => {
                        const gop = takers_by_star.getOrPut(target)?;
                        if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(FileId).init(allocator); }
                        gop.value_ptr.append(taker)?;
                    },
                    .Facade target => {
                        const gop = takers_by_star.getOrPut(target)?;
                        if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(FileId).init(allocator); }
                        gop.value_ptr.append(taker)?;
                    },
                    else => {},
                }
            }
        }
        let followed = std.AutoHashMap(ItemFilePairKey, void).init(allocator);
        defer followed.deinit();
        while (commonjs_items.items.len > 0) {
            const cur = commonjs_items.pop().?;
            if (t_list := takers_by_star.get(cur.file)) {
                for (taker_file of t_list.items) {
                    * = try_add_exporter(&exporters, &added, cur.item_key, taker_file, true)?;
                    const next_key = ItemFilePairKey{ item_key: cur.item_key, file: taker_file };
                    const gop = followed.getOrPut(next_key)?;
                    if (!gop.found_existing) { commonjs_items.append(next_key)?; }
                }
            }
        }
    }
    let grown = std.AutoHashMap(u64, void).init(allocator);
    defer grown.deinit();
    let add_it = added.iterator();
    while (kv := add_it.next()) {
        const gop = exporters.getOrPut(kv.key_ptr.item_key)?;
        if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(Exporter).init(allocator); }
        gop.value_ptr.append(Exporter{ file: kv.key_ptr.file, is_by_star: kv.value_ptr.* })?;
        grown.put(kv.key_ptr.item_key, {})?;
    }
    let g_it = grown.keyIterator();
    while (item_key_ptr := g_it.next()) {
        if (lst_ptr := exporters.getPtr(item_key_ptr.*)) { sort_exporters_by_file(lst_ptr.items); }
    }
    return WhoHandsOnWhatResult{ exporters: exporters, takers: takers };
}

pub fn append_or_merge_exporter(
    allocator: std.mem.Allocator,
    exporters: *std.AutoHashMap(u64, std.array_list.Managed(Exporter)),
    item_key: u64, file: FileId,
    is_by_star: bool,
)! {
    const gop = exporters.getOrPut(item_key)?;
    if (!gop.found_existing) { gop.value_ptr.* = std.array_list.Managed(Exporter).init(allocator); } const list = gop.value_ptr;
    if (list.items.len > 0 && list.items[list.items.len - 1].file == file) {
        list.items[list.items.len - 1].is_by_star = list.items[list.items.len - 1].is_by_star && is_by_star;
    } else { list.append(Exporter{ file: file, is_by_star: is_by_star })?; }
}

pub fn try_add_exporter(
    exporters: *const std.AutoHashMap(u64, std.array_list.Managed(Exporter)),
    added: *std.AutoHashMap(ItemFilePairKey, bool),
    item_key: u64, file: FileId,
    is_by_star: bool,
): bool! {
    if (listed := exporters.get(item_key)) { if (find_exporter(listed.items, file) != null) return false; }
    const key = ItemFilePairKey{ item_key: item_key, file: file };
    if (added.contains(key)) return false;
    added.put(key, is_by_star)?;
    return true;
}

pub fn find_barrels(
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    files: []const FileUnits?,
): std.array_list.Managed(bool)! {
    const graph = input.graph;
    let is_barrel = std.array_list.Managed(bool).init(allocator);
    errdefer is_barrel.deinit();
    let fi: usize = 0;
    while (fi < files.len) : (fi += 1) {
        const file: FileId = @intCast(fi);
        let barrel = false;
        if (files[fi] != null
            && graph.has_record(file)
            && graph.has_no_side_effects(file)
            && input.files.declared_side_effects(file) == .None)
        {
            const reqs = graph.requests(file);
            const exps = graph.exports(file);
            if (reqs.len > 0 && exps.len > 0) {
                barrel = true;
                for (ex of exps) {
                    if (ex.origin != .Own) continue;
                    switch (ex.binding) {
                        .Variable defined => { if (defined.file == file) { barrel = false; break; } },
                        else => {},
                    }
                }
            }
        }
        is_barrel.append(barrel)?;
    }
    for (ep of input.sources.entry_points()) {
        if (@as(usize, ep.file) < is_barrel.items.len) { is_barrel.items[@as(usize, ep.file)] = false; } } for (fu_opt of files) {
        if (fu_opt == null) continue;
        const units = &fu_opt.?;
        for (target of units.star_targets.items) {
            if (@as(usize, target) < is_barrel.items.len) { is_barrel.items[@as(usize, target)] = false; } } } return is_barrel;
}

pub fn find_files_run_by_calls(
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    files: []const FileUnits?,
): std.array_list.Managed(bool)! {
    let is_run_by_call = std.array_list.Managed(bool).init(allocator);
    errdefer is_run_by_call.deinit();
    let i: usize = 0;
    while (i < files.len) : (i += 1) { is_run_by_call.append(false)?; }
    let pending = std.array_list.Managed(FileId).init(allocator);
    defer pending.deinit();
    for (fu_opt of files) { if (fu_opt == null) continue; pending.appendSlice(fu_opt.?.loaded_by_calls.items)?; }
    while (pending.items.len > 0) {
        const file = pending.pop().?;
        const idx = @as(usize, file);
        if (idx >= files.len || files[idx] == null || is_run_by_call.items[idx]) { continue; } is_run_by_call.items[idx] = true;
        for (req of input.graph.requests(file)) {
            switch (req.target) {
                .File target => pending.append(target)?,
                .Facade target => pending.append(target)?,
                else => {},
            }
        }
    }
    return is_run_by_call;
}

pub struct LeftOutCode {
    allocator: std.mem.Allocator,
    functions: std.AutoHashMap(FunctionRef, void),
    declarations: LeftOutDeclarations, files: std.array_list.Managed(FileId),
    files_read_by_name: std.array_list.Managed(FileId),
    data_files_read_as_constants: std.array_list.Managed(FileId),
    names_read_from_objects: std.AutoHashMap(FileAtomPair, void),
    bound_variables: std.AutoHashMap(Sym, void),
    holds_every_load_by_unknown_name: bool, files_alive_through_last_seeds_alone: std.array_list.Managed(FileId),
    static fn init(allocator: std.mem.Allocator): LeftOutCode {
        return LeftOutCode{
            allocator: allocator,
            functions: std.AutoHashMap(FunctionRef, void).init(allocator),
            declarations: LeftOutDeclarations.init(allocator),
            files: std.array_list.Managed(FileId).init(allocator),
            files_read_by_name: std.array_list.Managed(FileId).init(allocator),
            data_files_read_as_constants: std.array_list.Managed(FileId).init(allocator),
            names_read_from_objects: std.AutoHashMap(FileAtomPair, void).init(allocator),
            bound_variables: std.AutoHashMap(Sym, void).init(allocator),
            holds_every_load_by_unknown_name: false,
            files_alive_through_last_seeds_alone: std.array_list.Managed(FileId).init(allocator),
        };
    }
    fn find_export_use(file: FileId, ex: ModuleExport): ExportUse {
        const is_read_from_object = _.names_read_from_objects.contains(FileAtomPair{ file: file, atom: ex.name });
        if (!is_read_from_object && binary_search_u32(_.data_files_read_as_constants.items, file) != null) { return .Bound; }
        if (is_read_from_object || binary_search_u32(_.files_read_by_name.items, file) == null) { return .ReadFromObject; }
        return switch (ex.binding) {
            .Variable defined => if (defined.file == file && _.bound_variables.contains(defined))
                .Bound
            else
                .None,
            else => .None,
        };
    }
    ~init() {
        _.functions.deinit(); _.declarations.~init();
        _.files.deinit(); _.files_read_by_name.deinit();
        _.data_files_read_as_constants.deinit(); _.names_read_from_objects.deinit();
        _.bound_variables.deinit(); _.files_alive_through_last_seeds_alone.deinit();
    }
}

pub struct ReachedModules {
    allocator: std.mem.Allocator, looked_at: std.array_list.Managed(ModuleRef),
    with_module_objects: std.array_list.Managed(ModuleRef), naming_ways: std.array_list.Managed(ModuleRef),
    exposing_global_object: std.array_list.Managed(ModuleRef), found_by_name: std.array_list.Managed(ModuleRef),
    data_found_by_name: std.array_list.Managed(ModuleRef),
    left_out_inner_modules: std.array_list.Managed(ModuleRef),
    readers_of_built_in_modules: std.array_list.Managed(FileModulePair),
    functions_given_namespaces: std.array_list.Managed(Sym)?,
    replaced_loader_hooks: std.array_list.Managed(ReplacedLoaderHook),
    deletions_from_module_cache: std.array_list.Managed(FileExprPair),
    stores_into_module_cache: std.array_list.Managed(FileExprPair),
    places_that_hand_module_cache_on: std.array_list.Managed(FileExprPair), stores_loader_function: bool,
    required: std.AutoHashMap(u64, void),
    left_to_calls: std.AutoHashMap(FilePair, void),
    left_with_elements: std.AutoHashMap(u64, void),
    static fn init(allocator: std.mem.Allocator): ReachedModules {
        return ReachedModules{
            allocator: allocator,
            looked_at: std.array_list.Managed(ModuleRef).init(allocator),
            with_module_objects: std.array_list.Managed(ModuleRef).init(allocator),
            naming_ways: std.array_list.Managed(ModuleRef).init(allocator),
            exposing_global_object: std.array_list.Managed(ModuleRef).init(allocator),
            found_by_name: std.array_list.Managed(ModuleRef).init(allocator),
            data_found_by_name: std.array_list.Managed(ModuleRef).init(allocator),
            left_out_inner_modules: std.array_list.Managed(ModuleRef).init(allocator),
            readers_of_built_in_modules: std.array_list.Managed(FileModulePair).init(allocator),
            functions_given_namespaces: null,
            replaced_loader_hooks: std.array_list.Managed(ReplacedLoaderHook).init(allocator),
            deletions_from_module_cache: std.array_list.Managed(FileExprPair).init(allocator),
            stores_into_module_cache: std.array_list.Managed(FileExprPair).init(allocator),
            places_that_hand_module_cache_on: std.array_list.Managed(FileExprPair).init(allocator),
            stores_loader_function: false,
            required: std.AutoHashMap(u64, void).init(allocator),
            left_to_calls: std.AutoHashMap(FilePair, void).init(allocator),
            left_with_elements: std.AutoHashMap(u64, void).init(allocator),
        };
    }
    fn drops_imports(): bool { return _.left_to_calls.count() > 0 || _.left_with_elements.count() > 0; }
    fn keeps_request(referrer: ModuleRef, req: ModuleRequest): bool {
        if (req.kind() == .Require) { return _.required.contains(mix_u64(referrer.hash_val(), req.target.hash_val())); }
        const importer = switch (referrer) { .File f => f, else => return true, };
        if (_.left_with_elements.contains(mix_u64(@as(u64, importer), req.target.hash_val()))) { return false; }
        const target = switch (req.target) {
            .File f => f,
            .Facade f => f,
            else => return true,
        };
        return req.is_dynamic_star_export()
            || req.phase == .Defer
            || !_.left_to_calls.contains(FilePair{ first: importer, second: target });
    }
    ~init() {
        _.looked_at.deinit(); _.with_module_objects.deinit();
        _.naming_ways.deinit(); _.exposing_global_object.deinit();
        _.found_by_name.deinit(); _.data_found_by_name.deinit();
        _.left_out_inner_modules.deinit(); _.readers_of_built_in_modules.deinit();
        if (_.functions_given_namespaces != null) { _.functions_given_namespaces.?.deinit(); } _.replaced_loader_hooks.deinit();
        _.deletions_from_module_cache.deinit(); _.stores_into_module_cache.deinit();
        _.places_that_hand_module_cache_on.deinit(); _.required.deinit();
        _.left_to_calls.deinit(); _.left_with_elements.deinit();
    }
}

pub struct ProgramReachResult {
    left_out: LeftOutCode, reached: ReachedModules,
    ~init() { _.left_out.~init(); _.reached.~init(); }
}

pub fn fingerprint_hash_of(paths: []const u64, kind: u8, file: FileId, rest: u64): u64 {
    const ph = if (@as(usize, file) < paths.len) paths[@as(usize, file)] else 0;
    return mix_u64(@as(u64, kind), mix_u64(ph, rest));
}

pub fn fingerprint(
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    left_out: *const LeftOutCode, reached: *const ReachedModules,
): u64! {
    const files = input.files;
    let paths = std.array_list.Managed(u64).init(allocator);
    defer paths.deinit();
    let fi: usize = 0;
    while (fi < files.modules.len) : (fi += 1) { paths.append(hash_bytes_fx(files.module(@intCast(fi)).file_name()))?; }
    let sum: u64 = 0;
    let fn_it = left_out.functions.keyIterator();
    while (fref := fn_it.next()) { sum +%= fingerprint_hash_of(paths.items, 0, fref.file, @as(u64, fref.function)); }
    for (file of left_out.files.items) { sum +%= fingerprint_hash_of(paths.items, 1, file, 0); }
    for (file of left_out.files_read_by_name.items) { sum +%= fingerprint_hash_of(paths.items, 2, file, 0); }
    for (module of reached.exposing_global_object.items) {
        switch (module) { .File f => sum +%= fingerprint_hash_of(paths.items, 20, f, 0), else => {}, }
    }
    const mod_lists: [6][]const ModuleRef = [
        reached.looked_at.items,
        reached.with_module_objects.items,
        reached.naming_ways.items,
        reached.found_by_name.items,
        reached.data_found_by_name.items,
        reached.left_out_inner_modules.items,
    ];
    let li: usize = 0;
    while (li < 6) : (li += 1) {
        const kind: u8 = @intCast(3 + li);
        for (module of mod_lists[li]) {
            switch (module) {
                .File f => sum +%= fingerprint_hash_of(paths.items, kind, f, 0),
                .Inner inner => sum +%= fingerprint_hash_of(paths.items, kind, inner.file, 1 + @as(u64, inner.callback)),
                else => {},
            }
        }
    }
    for (rep of reached.replaced_loader_hooks.items) {
        sum +%= fingerprint_hash_of(paths.items, 9, rep.file, @as(u64, rep.assignment));
    }
    for (pair of reached.deletions_from_module_cache.items) {
        sum +%= fingerprint_hash_of(paths.items, 10, pair.file, @as(u64, pair.expr));
    }
    for (pair of reached.stores_into_module_cache.items) {
        sum +%= fingerprint_hash_of(paths.items, 11, pair.file, @as(u64, pair.expr));
    }
    for (pair of reached.places_that_hand_module_cache_on.items) {
        sum +%= fingerprint_hash_of(paths.items, 16, pair.file, @as(u64, pair.expr));
    }
    for (pair of reached.readers_of_built_in_modules.items) {
        sum +%= fingerprint_hash_of(paths.items, 15, pair.file, pair.module.hash_val());
    }
    for (file of files.compiled_files()) {
        if (input.sources.kind(file) != .Program) continue;
        for (ex of input.graph.exports(file)) {
            const name_h = hash_bytes_fx(files.atoms.bytes(ex.name));
            const use_val = left_out.find_export_use(file, ex);
            const use_code: u8 = switch (use_val) {
                .None => 0,
                .Bound => 1,
                .ReadFromObject => 2,
            };
            sum +%= fingerprint_hash_of(paths.items, 10 + use_code, file, name_h);
        }
        const reqs = input.graph.requests(file);
        let ri: usize = 0;
        while (ri < reqs.len) : (ri += 1) {
            const kept = reached.keeps_request(ModuleRef{ .File = file }, reqs[ri]);
            const k_off: u8 = if (kept) 14 else 13;
            sum +%= fingerprint_hash_of(paths.items, k_off, file, @as(u64, ri));
        }
    }
    sum +%= left_out.declarations.fingerprint(paths.items);
    if (left_out.holds_every_load_by_unknown_name) sum +%= 1;
    return sum;
}

pub fn find_left_out_code(allocator: std.mem.Allocator, input: *const ProgramReachInput): ProgramReachResult! {
    let empty_seed: [0]FileId = undefined;
    return find_left_out_code_seeding_last(allocator, input, empty_seed[0..0]);
}

pub fn find_left_out_code_seeding_last(
    allocator: std.mem.Allocator, input: *const ProgramReachInput,
    seeded_last: []const FileId,
): ProgramReachResult! {
    let walk = Walk.init(allocator, input)?;
    defer walk.~init();
    let run_res = walk.run(seeded_last)?;
    defer run_res.~init();
    const loads_isolated_code = run_res.found.loads_isolated_code;
    let left_out = LeftOutCode.init(allocator);
    errdefer left_out.~init();
    let reached_modules = ReachedModules.init(allocator);
    errdefer reached_modules.~init();
    let index: usize = 0;
    while (index < walk.files.items.len) : (index += 1) {
        if (walk.files.items[index] == null) continue;
        const units = &walk.files.items[index].?;
        const file: FileId = @intCast(index);
        for (req of input.graph.requests(file)) {
            let target_opt: FileId? = null;
            switch (req.target) {
                .File t => target_opt = t,
                .Facade t => target_opt = t,
                else => {},
            }
            if (target := target_opt) {
                if (@as(usize, target) < walk.waits_for_call.items.len
                    && walk.waits_for_call.items[@as(usize, target)]
                    && !walk.run_by_statements.contains(FilePair{ first: file, second: target }))
                {
                    reached_modules.left_to_calls.put(FilePair{ first: file, second: target }, {})?;
                }
            }
        }
        if (!is_marked(&units.is_region_reached.items[@as(usize, TOP_LEVEL)])) {
            left_out.files.append(file)?;
            let mi: usize = 1;
            while (mi < units.modules.items.len) : (mi += 1) {
                reached_modules.left_out_inner_modules.append(units.modules.items[mi].module)?;
            }
            continue;
        }
        for (elem of units.statements_with_elements.items) {
            const target = elem.module;
            let runs_at_first = true;
            switch (target) {
                .File it => {
                    runs_at_first = input.graph.kind(it) == .CommonJs
                        || (@as(usize, it) < walk.is_run_by_call.items.len && walk.is_run_by_call.items[@as(usize, it)]);
                },
                .Facade it => {
                    runs_at_first = input.graph.kind(it) == .CommonJs
                        || (@as(usize, it) < walk.is_run_by_call.items.len && walk.is_run_by_call.items[@as(usize, it)]);
                },
                else => {},
            }
            if (runs_at_first) {
                let any_reached = false;
                for (cand of units.statements_with_elements.items) {
                    if (module_ref_eql(cand.module, target)) {
                        if (is_marked(&units.is_region_reached.items[@as(usize, cand.unit)])) { any_reached = true; break; }
                    }
                }
                if (!any_reached) {
                    reached_modules.left_with_elements.put(mix_u64(@as(u64, file), target.hash_val()), {})?;
                }
            }
        }
        if (!is_marked(&units.modules.items[0].is_every_export_reached)) { left_out.files_read_by_name.append(file)?; }
        for (mod_u of units.modules.items) {
            if (!is_marked(&units.is_region_reached.items[@as(usize, mod_u.body)])) {
                reached_modules.left_out_inner_modules.append(mod_u.module)?;
            } else if (is_marked(&mod_u.is_every_export_reached)) { reached_modules.looked_at.append(mod_u.module)?; }
        }
        if ((is_marked(&walk.keeps_every_module_object) && walk.may_have_module_object(file, units))
            || is_marked(&units.keeps_module_object))
        {
            reached_modules.with_module_objects.append(ModuleRef{ .File = file })?;
        }
        let ui: usize = 0;
        while (ui < units.units.items.len) : (ui += 1) {
            if (is_marked(&units.is_region_reached.items[ui + 1])) continue;
            const unit = &units.units.items[ui];
            for (func of unit.functions.items) { left_out.functions.put(FunctionRef{ file: file, function: func }, {})?; }
            if (unit.class_checks != null) {
                const cc = &unit.class_checks.?;
                left_out.declarations.leave_out_class(file, cc.cls)?;
                if (cc.checks.heritage) { left_out.declarations.keep_heritage_check(file, cc.cls)?; }
                for (member of cc.checks.keys.items) { left_out.declarations.keep_key_conversion(file, member)?; }
            }
            switch (unit.part) {
                .Bodies, .ClassBodies, .InnerModule => {},
                .Declarator decl_id => left_out.declarations.leave_out_declarator(file, decl_id)?,
                .Class cls => left_out.declarations.leave_out_class(file, cls)?,
                .Statement stmt => left_out.declarations.leave_out_statement(file, stmt)?,
            }
        }
        for (pair of units.class_expressions_in_parts.items) {
            if (!is_marked(&units.is_region_reached.items[@as(usize, pair.unit) + 1])) {
                left_out.declarations.leave_out_class(file, pair.cls)?;
            }
        }
    }
    collect_ordered_file_modules(&run_res.found.files_naming_ways, &reached_modules.naming_ways)?;
    collect_ordered_file_modules(&run_res.found.files_exposing_global_object, &reached_modules.exposing_global_object)?;
    collect_ordered_file_modules(&run_res.loads.files_found, &reached_modules.found_by_name)?;
    reached_modules.replaced_loader_hooks.appendSlice(run_res.found.replaced_loader_hooks.items)?;
    sort_replaced_loader_hooks(reached_modules.replaced_loader_hooks.items);
    reached_modules.stores_loader_function = run_res.found.stores_loader_function;
    sort_and_dedup_file_runtime(&run_res.found.readers_of_built_in_modules);
    for (pair of run_res.found.readers_of_built_in_modules.items) {
        reached_modules.readers_of_built_in_modules.append(
            FileModulePair{ file: pair.file, module: ModuleRef{ .Runtime = pair.runtime } },
        )?;
    }
    if (!input.calls_pass_namespaces) {
        let funcs = std.array_list.Managed(Sym).init(allocator);
        errdefer funcs.deinit();
        funcs.appendSlice(run_res.found.functions_given_namespaces.items)?;
        sort_and_dedup_syms(&funcs);
        reached_modules.functions_given_namespaces = funcs;
    }
    reached_modules.deletions_from_module_cache.appendSlice(run_res.found.deletions_from_module_cache.items)?;
    sort_and_dedup_file_expr(&reached_modules.deletions_from_module_cache);
    reached_modules.stores_into_module_cache.appendSlice(run_res.found.stores_into_module_cache.items)?;
    sort_and_dedup_file_expr(&reached_modules.stores_into_module_cache);
    reached_modules.places_that_hand_module_cache_on.appendSlice(run_res.found.places_that_hand_module_cache_on.items)?;
    sort_and_dedup_file_expr(&reached_modules.places_that_hand_module_cache_on);
    if (run_res.loads.packages.count() > 0) {
        for (f of input.files.compiled_files()) {
            if (input.sources.kind(f) == .Data) { reached_modules.data_found_by_name.append(ModuleRef{ .File = f })?; }
        }
    }
    let fr_it = walk.files_reading_members.keyIterator();
    while (enum_ptr := fr_it.next()) {
        if (!walk.objects_handed_on.contains(enum_ptr.*)) {
            left_out.declarations.note_object_never_handed_on(enum_ptr.file, enum_ptr.id)?;
        }
    }
    const known = KnownMemberValues{ entries_count: 0 };
    const members = input.known_objects(&known);
    for (file of input.files.compiled_files()) {
        if (object := members.find_data_object(file)) {
            if (!walk.objects_handed_on.contains(object)) {
                if (input.makes_executable) { left_out.data_files_read_as_constants.append(file)?; }
                left_out.declarations.note_object_never_handed_on(file, object.id)?;
                for (dv of members.data_variables(file)) {
                    if (!walk.reached_bindings.contains(dv.variable)) {
                        left_out.declarations.leave_out_declarator(file, dv.declarator)?;
                    }
                }
            }
        }
    }
    sort_u32(left_out.data_files_read_as_constants.items);
    let holds_every = !run_res.loads.is_any_reached && !loads_isolated_code;
    if (holds_every) {
        for (file of input.files.compiled_files()) {
            if (walk.loads_by_unknown_name_outside_units(file) || walk.loads_isolated_code_outside_units(file)) {
                holds_every = false;
                break;
            }
            const is_alive = binary_search_u32(left_out.files.items, file) == null;
            if (is_alive) {
                if (ps := input.files.parsed(file)) {
                    if (ps.builtins.has_evaluator
                        || ps.resolves_through_imported_loaders
                        || ps.names.loads_by_unknown_name_without_site)
                    {
                        holds_every = false;
                        break;
                    }
                }
            }
        }
    }
    left_out.holds_every_load_by_unknown_name = holds_every;
    for (file of run_res.not_alive_in_front.items) {
        if (binary_search_u32(left_out.files.items, file) == null) {
            left_out.files_alive_through_last_seeds_alone.append(file)?;
        }
    }
    let nr_it = walk.names_read_from_objects.keyIterator();
    while (k := nr_it.next()) { left_out.names_read_from_objects.put(k.*, {})?; }
    let bv_it = walk.bound_variables.keyIterator();
    while (k := bv_it.next()) { left_out.bound_variables.put(k.*, {})?; }
    let req_it = walk.required.keyIterator();
    while (k := req_it.next()) { reached_modules.required.put(k.*, {})?; }
    return ProgramReachResult{ left_out: left_out, reached: reached_modules, };
}

pub fn collect_ordered_file_modules(files: *std.array_list.Managed(FileId), out: *std.array_list.Managed(ModuleRef))! {
    sort_and_dedup_u32(files);
    for (f of files.items) { out.append(ModuleRef{ .File = f })?; }
}

pub fn contains_u32(slice: []const u32, target: u32): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}

pub fn contains_module_ref(slice: []const ModuleRef, target: ModuleRef): bool {
    for (m of slice) { if (module_ref_eql(m, target)) return true; }
    return false;
}

pub fn binary_search_u32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid];
        if (val == target) return mid;
        if (val < target) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}

pub fn partition_point_pieces(slice: []const Piece, position: u32): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].written_at.start <= position) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return lo;
}

pub fn partition_point_workers(slice: []const WorkerStart, file: FileId): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].file < file) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return lo;
}

pub fn sort_pieces_by_start_desc_end(slice: []Piece) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0) {
            const prev = slice[j - 1];
            const gt = prev.written_at.start > key.written_at.start
                || (prev.written_at.start == key.written_at.start && prev.written_at.end < key.written_at.end);
            if (!gt) break;
            slice[j] = prev;
            j -= 1;
        }
        slice[j] = key;
    }
}

pub fn sort_files_by_expr_count_desc(slice: []FileId, files: *const Files) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        const key_len = files.hir(key).exprs.len;
        let j = i;
        while (j > 0) {
            const prev = slice[j - 1];
            const prev_len = files.hir(prev).exprs.len;
            const gt = prev_len < key_len || (prev_len == key_len && prev > key);
            if (!gt) break;
            slice[j] = prev;
            j -= 1;
        }
        slice[j] = key;
    }
}

pub fn sort_u32(slice: []u32) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0 && slice[j - 1] > key) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}

pub fn sort_and_dedup_u32(list: *std.array_list.Managed(u32)) {
    if (list.items.len < 2) return;
    sort_u32(list.items);
    let kept: usize = 1;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i] != list.items[kept - 1]) { list.items[kept] = list.items[i]; kept += 1; }
    }
    list.shrinkRetainingCapacity(kept);
}

pub fn sort_exporters_by_file(slice: []Exporter) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0 && slice[j - 1].file > key.file) { slice[j] = slice[j - 1]; j -= 1; }
        slice[j] = key;
    }
}

pub fn sort_replaced_loader_hooks(slice: []ReplacedLoaderHook) {
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j = i;
        while (j > 0) {
            const prev = slice[j - 1];
            const gt = prev.file > key.file || (prev.file == key.file && prev.assignment > key.assignment);
            if (!gt) break;
            slice[j] = prev;
            j -= 1;
        }
        slice[j] = key;
    }
}

pub fn sort_and_dedup_file_runtime(list: *std.array_list.Managed(FileRuntimePair)) {
    if (list.items.len < 2) return;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0) {
            const prev = list.items[j - 1];
            const gt = prev.file > key.file || (prev.file == key.file && prev.runtime > key.runtime);
            if (!gt) break;
            list.items[j] = prev;
            j -= 1;
        }
        list.items[j] = key;
    }
    let kept: usize = 1;
    let k: usize = 1;
    while (k < list.items.len) : (k += 1) {
        const cur = list.items[k];
        const last = list.items[kept - 1];
        if (cur.file != last.file || cur.runtime != last.runtime) { list.items[kept] = cur; kept += 1; }
    }
    list.shrinkRetainingCapacity(kept);
}

pub fn sort_and_dedup_syms(list: *std.array_list.Managed(Sym)) {
    if (list.items.len < 2) return;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0) {
            const prev = list.items[j - 1];
            const gt = prev.file > key.file || (prev.file == key.file && prev.id > key.id);
            if (!gt) break;
            list.items[j] = prev;
            j -= 1;
        }
        list.items[j] = key;
    }
    let kept: usize = 1;
    let k: usize = 1;
    while (k < list.items.len) : (k += 1) {
        if (!sym_eql(list.items[k], list.items[kept - 1])) { list.items[kept] = list.items[k]; kept += 1; }
    }
    list.shrinkRetainingCapacity(kept);
}

pub fn sort_and_dedup_file_expr(list: *std.array_list.Managed(FileExprPair)) {
    if (list.items.len < 2) return;
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key = list.items[i];
        let j = i;
        while (j > 0) {
            const prev = list.items[j - 1];
            const gt = prev.file > key.file || (prev.file == key.file && prev.expr > key.expr);
            if (!gt) break;
            list.items[j] = prev;
            j -= 1;
        }
        list.items[j] = key;
    }
    let kept: usize = 1;
    let k: usize = 1;
    while (k < list.items.len) : (k += 1) {
        const cur = list.items[k];
        const last = list.items[kept - 1];
        if (cur.file != last.file || cur.expr != last.expr) { list.items[kept] = cur; kept += 1; }
    }
    list.shrinkRetainingCapacity(kept);
}

pub fn interest_hash(interest: Interest): u64 {
    return switch (interest) {
        .Unit u => mix_u64(101, @as(u64, u)),
        .Binding s => mix_u64(102, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .TestedBinding s => mix_u64(103, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .CalledBinding c => mix_u64(104, mix_u64((@as(u64, c.defined.file) << 32) | @as(u64, c.defined.id), c.accessed.hash_val())),
        .CalledOffNamespace c => mix_u64(105, mix_u64((@as(u64, c.defined.file) << 32) | @as(u64, c.defined.id), c.accessed.hash_val())),
        .Evaluation m => mix_u64(106, m.hash_val()),
        .Require r => mix_u64(107, mix_u64(r.referrer.hash_val(), r.target.hash_val())),
        .AnswerOfLoader m => mix_u64(108, m.hash_val()),
        .Request m => mix_u64(109, m.hash_val()),
        .Star f => mix_u64(110, @as(u64, f)),
        .UsedImport f => mix_u64(111, @as(u64, f)),
        .HandedOnNamespace m => mix_u64(112, m.hash_val()),
        .RequiredName p => mix_u64(113, (@as(u64, p.file) << 32) | @as(u64, p.atom)),
        .Export e => mix_u64(114, mix_u64(e.module.hash_val(), @as(u64, e.name))),
        .CalledExport e => mix_u64(115, mix_u64(e.module.hash_val(), @as(u64, e.name))),
        .BoundExport e => mix_u64(116, mix_u64(e.module.hash_val(), @as(u64, e.name))),
        .CalledBoundExport c => mix_u64(117, mix_u64(mix_u64(c.module.hash_val(), @as(u64, c.name)), (@as(u64, c.variable.file) << 32) | @as(u64, c.variable.id))),
        .NamespaceExport e => mix_u64(118, mix_u64(e.module.hash_val(), @as(u64, e.name))),
        .EveryExport m => mix_u64(119, m.hash_val()),
        .Name n => mix_u64(120, mix_u64(@as(u64, n.export_id), n.accessed.hash_val())),
        .CalledName n => mix_u64(121, mix_u64(@as(u64, n.export_id), n.accessed.hash_val())),
        .LinkedName n => mix_u64(122, mix_u64(@as(u64, n.export_id), n.accessed.hash_val())),
        .ModuleObject mo => mix_u64(123, @as(u64, @intFromEnum(mo.owner))),
        .EntryOfModuleCache => 124,
        .DeletionFromModuleCache e => mix_u64(125, @as(u64, e)),
        .StoreIntoModuleCache e => mix_u64(126, @as(u64, e)),
        .ModuleCacheHandedOn e => mix_u64(127, @as(u64, e)),
        .LoadByUnknownName => 128,
        .NameReadFromLoadByUnknownName a => mix_u64(129, @as(u64, a)),
        .LoadOfIsolatedCode => 130,
        .FileSpelled f => mix_u64(131, @as(u64, f)),
        .FileLeftToLoader f => mix_u64(132, @as(u64, f)),
        .FileThatComputedNameMayAskFor f => mix_u64(133, @as(u64, f)),
        .KnownMember s => mix_u64(134, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .KnownVariable s => mix_u64(135, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .Lookup s => mix_u64(136, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .HandedOnObject s => mix_u64(137, (@as(u64, s.file) << 32) | @as(u64, s.id)),
        .Piece u => mix_u64(138, @as(u64, u)),
        .StoreOfLoaderFunction rep_opt => if (rep := rep_opt)
            mix_u64(139, (@as(u64, rep.assignment) << 8) | @as(u64, @intFromEnum(rep.hook)))
        else
            140,
    };
}

pub fn interest_eql(a: Interest, b: Interest): bool {
    return interest_hash(a) == interest_hash(b);
}
