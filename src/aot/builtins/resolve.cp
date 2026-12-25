// Source: bun-v1.5.0 src/aot/builtins/resolve.rs | Eco: decouple

import aliases_mod from "./resolve/aliases.cp";
import evaluated_text_mod from "./resolve/evaluated_text.cp";
import imports_mod from "./resolve/imports.cp";
import mention_use_mod from "./resolve/mention_use.cp";
import mentions_mod from "./resolve/mentions.cp";
import module_cache_mod from "./resolve/module_cache.cp";
import module_objects_mod from "./resolve/module_objects.cp";
import module_values_mod from "./resolve/module_values.cp";
import paths_mod from "./resolve/paths.cp";
import resolver_mod from "./resolve/resolver.cp";
import runtime_dialect_mod from "./resolve/runtime_dialect.cp";
import stores_behind_tests_mod from "./resolve/stores_behind_tests.cp";
import unnamed_uses_mod from "./resolve/unnamed_uses.cp";
import written_members_mod from "./resolve/written_members.cp";
import names_mod from "./names.cp";
import runtime_uses_mod from "./runtime_uses.cp";
import table from "./table.cp";

pub const find_module_export = imports_mod.find_module_export;
pub const KeyOfModuleCache = module_cache_mod.KeyOfModuleCache;
pub const is_module_cache = module_cache_mod.is_module_cache;
pub const is_table_of_loaders = module_cache_mod.is_table_of_loaders;
pub const commonjs_variable_builtin = module_values_mod.commonjs_variable_builtin;
pub const FileFacts = resolver_mod.FileFacts;
pub const set_natives = runtime_dialect_mod.set_natives;
pub const can_lay_key_that_native_code_asks_of_process = unnamed_uses_mod.can_lay_key_that_native_code_asks_of_process;

pub const BuiltinNames = names_mod.BuiltinNames;
pub const Atom = names_mod.Atom;
pub const Interner = names_mod.Interner;
pub const RuntimeUses = runtime_uses_mod.RuntimeUses;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinFlags = table.BuiltinFlags;
pub const Intrinsic = table.Intrinsic;
pub const Mutability = table.Mutability;
pub const Platforms = table.Platforms;
pub const RuntimeFunction = table.RuntimeFunction;
pub const RuntimeModule = table.RuntimeModule;

// --- Decoupled bun_sema interface types ---
pub const KNOWN_CONSTRUCTOR: Atom = Atom{ raw: 1 };
pub const KNOWN_DEFAULT: Atom = Atom{ raw: 2 };
pub const KNOWN_BUN_BUNDLE: Atom = Atom{ raw: 3 };
pub const KNOWN_PROTO: Atom = Atom{ raw: 4 };
pub const KNOWN_UNDEFINED: Atom = Atom{ raw: 5 };
pub const KNOWN_EXPORTS: Atom = Atom{ raw: 6 };
pub const KNOWN_GET: Atom = Atom{ raw: 7 };
pub const KNOWN_SET: Atom = Atom{ raw: 8 };
pub const KNOWN_MAIN: Atom = Atom{ raw: 9 };

pub struct ExprId {
    raw: u32 = 0,
    static const NONE: ExprId = ExprId{ raw: 0xFFFF_FFFF };
    fn idx(): usize { return usize(_.raw); }
    fn eql(other: ExprId): bool { return _.raw == other.raw; }
    fn is_none(): bool { return _.raw == 0xFFFF_FFFF; }
}

pub struct SymbolId {
    raw: u32 = 0,
    fn is_none(): bool { return _.raw == 0xFFFF_FFFF; }
    fn eql(other: SymbolId): bool { return _.raw == other.raw; }
}

pub struct CallId { raw: u32 = 0 }
pub struct PatId { raw: u32 = 0 }
pub struct StmtId { raw: u32 = 0 }
pub struct VarDeclId { raw: u32 = 0 }
pub struct ImportId { raw: u32 = 0 }
pub struct ImportEqualsId { raw: u32 = 0 }
pub struct ImportSpecId { raw: u32 = 0 }
pub struct ExportFromId { raw: u32 = 0 }
pub struct ExportSpecId { raw: u32 = 0 }
pub struct PropId { raw: u32 = 0 }
pub struct FnId { raw: u32 = 0 }
pub struct TypeNodeId { raw: u32 = 0 }
pub struct SpanRange { start: u32 = 0, end: u32 = 0 }

pub enum Chain: u8 { No, Yes }
pub enum SignatureKind: u8 { Call, Construct }
pub enum ModuleFormat: u8 { CommonJs, Esm }
pub enum CodeUnit: u8 { File, Function }
pub enum BindingStability: u8 { Stable, Stored, Mutable }
pub enum InitialState: u8 { Initialized, Undefined }
pub enum PropKind: u8 { Init, Method, Get, Set }
pub enum CommonJsVariable: u8 { Module, Exports, Require, Filename, Dirname }
pub enum Keyword: u8 {
    Any, Unknown, Never, Void, Undefined, Null, String, Number, Boolean, BigInt, Symbol, Object, This, Intrinsic,
}
pub enum BinOp: u8 { And, Or, Nullish, Comma, In, Instanceof, EqEq, NotEq, EqEqEq, NotEqEq, Other }
pub enum UnOp: u8 { Not, Typeof, Void, Delete, Other }

pub struct Flags {
    bits: u32 = 0,
    static const EXPORT: u32 = 1 << 0;
    static const ASYNC: u32 = 1 << 1;
    static const GENERATOR: u32 = 1 << 2;
    fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
}

pub union(enum) Constant { Undefined: void, Null: void, String: Atom, Number: f64, Boolean: bool, BigInt: u64 }
pub union(enum) FoldedValue { Unknown: void, Constant: Constant, ConstantOutsideDeadZone: Constant }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Other: void }
pub union(enum) NodeData { Expr: ExprId, Pat: PatId }
pub union(enum) TypeNodeKind { Keyword: Keyword, Other: void }
pub union(enum) ImportEqualsTarget { Entity: SpanRange, Require: ExprId }
pub union(enum) OwnRequire { OfOtherFile: u32, MadeInOtherFile: u32, Own: void }
pub struct PatternPropInit { source: ExprId, path: []const Atom }
pub union(enum) BindingInitializer { Expression: ExprId, PatternProperty: PatternPropInit, None: void }

pub union(enum) Binding {
    Symbol: SymbolId, CommonJs: CommonJsVariable, Arguments: CodeUnit, Free: void,
    fn is_free(): bool { return switch (_) { .Free => true, else => false }; }
    fn is_file_arguments(): bool { return switch (_) { .Arguments cu => cu == .File, else => false }; }
    fn is_commonjs(v: CommonJsVariable): bool { return switch (_) { .CommonJs c => c == v, else => false }; }
}

pub union(enum) Decl {
    Var: PatId, ImportNamespace: ImportId, ImportDefault: ImportId, ImportSpec: ImportSpecId, ImportEquals: ImportEqualsId,
}

pub union(enum) Parent {
    None: void, File: void, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId,
    PropKey: u32, MethodKey: u32, PatKey: u32, MemberKey: u32,
    ParamDefault: u32, PatPropDefault: u32, PatElemDefault: u32, Prop: u32,
    MemberInit: u32, FnBody: u32, EnumInit: u32, ClassExtends: u32,
    ClassDecorator: u32, MemberDecorator: u32, ParamDecorator: u32, Module: u32, Other: void,
    fn is_file(): bool { return switch (_) { .File => true, else => false }; }
}

pub union(enum) ImportSiteKind {
    Import: ImportId, ImportEquals: ImportEqualsId, JsxRuntime: void, JsxPackage: void,
    ExportFrom: ExportFromId, ExportStar: u32, ImportCall: ExprId, Require: ExprId,
    RequireResolve: ExprId, ImportMetaRequire: ExprId, ImportMetaResolve: ExprId,
    GetBuiltinModule: ExprId, MockModule: ExprId, ImportByTestRunner: ExprId, RequireByTestRunner: ExprId,

    fn sort_key(): u64 {
        const tag: u64 = @intFromEnum(_);
        const payload: u64 = switch (_) {
            .Import id => id.raw, .ImportEquals id => id.raw, .ExportFrom id => id.raw,
            .ExportStar id => id, .ImportCall id => id.raw, .Require id => id.raw,
            .RequireResolve id => id.raw, .ImportMetaRequire id => id.raw,
            .ImportMetaResolve id => id.raw, .GetBuiltinModule id => id.raw,
            .MockModule id => id.raw, .ImportByTestRunner id => id.raw,
            .RequireByTestRunner id => id.raw, else => 0,
        };
        return (tag << 32) | payload;
    }
}

pub struct AssignData { op: BinOp?, target: ExprId, value: ExprId }
pub struct BinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct CondData { test_expr: ExprId }
pub struct UnaryData { op: UnOp, operand: ExprId }
pub struct AsData { ty: TypeNodeId }
pub struct DotData { chain: Chain }
pub struct IndexData { obj: ExprId, chain: Chain }
pub struct ForData { test_expr: ExprId?, update: ExprId? }

pub union(enum) ExprKind {
    Missing: void, Ident: Atom, PrivateIdentifier: Atom, This: void, Super: void,
    Null: void, True: void, False: void, Number: f64, String: Atom, BigInt: u64,
    Regex: void, Array: void, Object: []const PropId, Fn: FnId, Class: void,
    Call: CallId, New: CallId, TaggedTemplate: CallId, Spread: ExprId,
    Assign: AssignData, Binary: BinaryData, Cond: CondData, Unary: UnaryData,
    Dot: DotData, Index: IndexData, Template: void, Await: ExprId, Yield: void,
    Jsx: void, JsxText: void, ImportCall: void, ImportMeta: void, NewTarget: void,
    As: AsData, Satisfies: void, AsConst: ExprId, NonNull: ExprId, Instantiation: void, Other: void,
}

pub union(enum) StmtKind {
    Expr: ExprId, Switch: void, If: ExprId, While: ExprId, DoWhile: ExprId,
    For: ForData, ForIn: void, With: void, Other: void,
}

pub union(enum) PatKind { Missing: void, Ident: Atom, Object: []const PropId, Array: void }

pub struct HirExpr { kind: ExprKind, pos: u32, end: u32 }
pub struct HirStmt { kind: StmtKind }
pub struct HirPat { kind: PatKind }
pub struct HirCall { callee: ExprId, args: SpanRange }
pub struct HirProp { kind: PropKind, key: PropKey, value: ExprId, is_rest: bool }
pub struct HirVarDecl { pat: PatId, init: ExprId }
pub struct HirFn { flags: Flags, params: []const PatId }
pub struct HirImport { spec: Atom, named: []const ImportSpecId }
pub struct HirImportSpec { imported: Atom, type_only: bool }
pub struct HirImportEquals { target: ImportEqualsTarget, flags: Flags }
pub struct HirExportFrom { items: []const ExportSpecId }
pub struct HirExportSpec { local: Atom, type_only: bool }
pub struct HirTypeNode { kind: TypeNodeKind }
pub struct MemberKeyPair { object: ExprId, key: MemberKey }
pub struct StoreSite { target: ExprId }
pub struct EvalScopeSite { call: ExprId }
pub struct IdentBindingSite { ident: ExprId, binding: Binding }
pub struct RedeclaredCjsSite { symbol: SymbolId, variable: CommonJsVariable }

pub struct HirFile {
    exprs: []const HirExpr, stmts: []const HirStmt, pats: []const HirPat,
    calls: []const HirCall, props: []const HirProp, var_decls: []const HirVarDecl,
    fns: []const HirFn, imports: []const HirImport, import_specs: []const HirImportSpec,
    import_equals: []const HirImportEquals, export_froms: []const HirExportFrom,
    export_specs: []const HirExportSpec, type_nodes: []const HirTypeNode,
    arg_ids: []const ExprId, atom_texts: []const Atom,

    fn expr(id: ExprId): HirExpr { return _.exprs[id.idx()]; }
    fn stmt(id: StmtId): HirStmt { return _.stmts[usize(id.raw)]; }
    fn pat(id: PatId): HirPat { return _.pats[usize(id.raw)]; }
    fn call(id: CallId): HirCall { return _.calls[usize(id.raw)]; }
    fn prop(id: PropId): HirProp { return _.props[usize(id.raw)]; }
    fn var_decl(id: VarDeclId): HirVarDecl { return _.var_decls[usize(id.raw)]; }
    fn func(id: FnId): HirFn { return _.fns[usize(id.raw)]; }
    fn import_decl(id: ImportId): HirImport { return _.imports[usize(id.raw)]; }
    fn import_spec(id: ImportSpecId): HirImportSpec { return _.import_specs[usize(id.raw)]; }
    fn import_eq(id: ImportEqualsId): HirImportEquals { return _.import_equals[usize(id.raw)]; }
    fn export_from(id: ExportFromId): HirExportFrom { return _.export_froms[usize(id.raw)]; }
    fn export_spec(id: ExportSpecId): HirExportSpec { return _.export_specs[usize(id.raw)]; }
    fn type_node(id: TypeNodeId): HirTypeNode { return _.type_nodes[usize(id.raw)]; }
    fn exprs_len(): usize { return _.exprs.len; }
    fn pats_len(): usize { return _.pats.len; }
    fn imports_len(): usize { return _.imports.len; }
    fn import_equals_len(): usize { return _.import_equals.len; }
    fn ids(r: SpanRange): []const ExprId { return _.arg_ids[usize(r.start)..usize(r.end)]; }
    fn texts(r: SpanRange): []const Atom { return _.atom_texts[usize(r.start)..usize(r.end)]; }
    fn written_args(c: CallId): SpanRange { return _.calls[usize(c.raw)].args; }
    fn is_settled_eval(c: CallId): bool { * = c; return false; }
    fn is_type_only_import(id: ImportId): bool { * = id; return false; }
    fn template_of(c: CallId): ExprId { return _.calls[usize(c.raw)].callee; }

    fn type_assertion_operand(e: ExprId): ExprId? {
        return switch (_.exprs[e.idx()].kind) {
            .AsConst op => op, .NonNull op => op, else => null,
        };
    }

    fn skip_type_assertions(e: ExprId): ExprId {
        let cur = e;
        while (op := _.type_assertion_operand(cur)) cur = op;
        return cur;
    }

    fn member_key(e: ExprId): MemberKeyPair? {
        return switch (_.exprs[e.idx()].kind) {
            .Index ix => MemberKeyPair{ object: ix.obj, key: MemberKey{ Computed: e } },
            else => null,
        };
    }

    fn index_member_key(e: ExprId): MemberKey {
        return switch (_.exprs[e.idx()].kind) {
            .String text => MemberKey{ Name: text },
            else => MemberKey{ Computed: e },
        };
    }
}

pub struct BoundRuntime {
    stores: []const StoreSite, evals: []const EvalScopeSite, redeclared: []const RedeclaredCjsSite,
    fn unbound_name_stores(): []const StoreSite { return _.stores; }
    fn eval_scopes(): []const EvalScopeSite { return _.evals; }
    fn redeclared_commonjs_variables(): []const RedeclaredCjsSite { return _.redeclared; }
}

pub struct Bound {
    runtime: BoundRuntime, ident_binds: []const IdentBindingSite,
    fn ident_bindings(): []const IdentBindingSite { return _.ident_binds; }
    fn binding(e: ExprId): Binding { * = e; return .Free; }
    fn parent_of_expr(e: ExprId): Parent { * = e; return .None; }
    fn parent_of_stmt(s: StmtId): Parent { * = s; return .None; }
    fn var_stmt_of(d: VarDeclId): StmtId { * = d; return StmtId{ raw: 0 }; }
    fn eval_scope(e: ExprId): u32? { * = e; return null; }
    fn dynamic_lookup_scope(n: NodeData): u32? { * = n; return null; }
    fn is_evaluated_ident(e: ExprId): bool { * = e; return true; }
    fn declared_symbol(d: Decl): SymbolId { * = d; return SymbolId{ raw: 0xFFFF_FFFF }; }
    fn initialized_binding(p: PatId): Binding { * = p; return .Free; }
    fn binding_stability(s: SymbolId): BindingStability { * = s; return .Stable; }
    fn binding_stability_ignoring_dead(s: SymbolId, decs: *const Decisions): BindingStability { * = s; * = decs; return .Stable; }
    fn binding_initializer(h: *const HirFile, s: SymbolId): BindingInitializer { * = h; * = s; return .None; }
    fn initializing_declaration(s: SymbolId): ExprId? { * = s; return null; }
    fn initial_state(s: SymbolId): InitialState { * = s; return .Initialized; }
    fn stores_to(s: SymbolId): []const StoreSite { * = s; return []; }
    fn is_visible_to_eval(s: SymbolId): bool { * = s; return false; }
    fn modifier_flags(h: *const HirFile, d: Decl): Flags { * = h; * = d; return Flags{}; }
    fn has_runtime_value(s: SymbolId): bool { * = s; return true; }
    fn entity_root_binding(id: ImportEqualsId): Binding { * = id; return .Free; }
    fn get_assignment_target(h: *const HirFile, e: ExprId): ExprId? { * = h; * = e; return null; }
    fn is_stored_to(h: *const HirFile, e: ExprId): bool { * = h; * = e; return false; }
    fn is_store_target(e: ExprId): bool { * = e; return false; }
}

pub struct Decisions {
    fn constant(h: *const HirFile, e: ExprId): FoldedValue { * = h; * = e; return .Unknown; }
    fn is_dead_expr(e: ExprId): bool { * = e; return false; }
}

pub fn has_mapped_arguments(h: *const HirFile, cu: CodeUnit): bool { * = h; * = cu; return false; }
pub fn reads_what_wrapper_hands_in(h: *const HirFile, b: *const Bound, s: SymbolId): bool { * = h; * = b; * = s; return false; }
pub fn redeclares_what_wrapper_hands_in(h: *const HirFile, b: *const Bound, s: SymbolId): bool { * = h; * = b; * = s; return false; }
pub fn is_condition_or_unused(h: *const HirFile, e: ExprId, s: StmtId): bool { * = h; * = e; * = s; return false; }
pub fn answers_with_require(h: *const HirFile, b: *const Bound, d: *const Decisions, e: ExprId): bool { * = h; * = b; * = d; * = e; return false; }
pub fn find_own_require(h: *const HirFile, b: *const Bound, d: (*const Decisions)?, e: ExprId): OwnRequire? { * = h; * = b; * = d; * = e; return null; }
pub fn is_made_require(h: *const HirFile, b: *const Bound, e: ExprId): bool { * = h; * = b; * = e; return false; }

// --- Core resolve.rs types and logic ---
pub enum SourceDialect: u8 { Program, Runtime }
pub enum EvaluatedTextForm: u8 { FunctionBody, Script }
pub enum ModuleObjectOwner: u8 { OwnFile, EntryPoint, Related }
pub enum ModuleField: u8 { Id, Filename, Path, Loaded }
pub enum LanguageMembers: u8 { Held, AskedOfText, LeftToUnseenCode }
pub enum UnknownLoads: u8 { None, OfBuiltinModules, OfPaths }

pub struct BuiltinPath {
    id: BuiltinId,
    mutability: Mutability,

    fn locked_builtin(): BuiltinId? {
        if (_.mutability == .AlwaysLocked && table.is_legal_builtin_constant(_.id)) return _.id;
        return null;
    }

    fn locked_number(): f64? {
        if (_.mutability != .AlwaysLocked) return null;
        return table.number_constant(_.id);
    }
}

pub union(enum) Resolved { Builtin: BuiltinPath, DynamicGlobal: BuiltinPath, Intrinsic: Intrinsic }

pub struct EvaluatedText {
    call: ExprId, form: EvaluatedTextForm, callee: BuiltinPath, texts: std.array_list.Managed(Atom),
    ~init() { _.texts.deinit(); }
}

pub union(enum) ModuleExport {
    Unknown: void, Absent: void, HeldByNamespace: void, PropertyOfNamespace: BuiltinId, Found: BuiltinId,
}

pub union(enum) ModuleObjectUse {
    Field: ModuleField, Tested: void, ParentTested: void, Parent: void,
    Children: void, Object: void, Escaped: void, HolderEscaped: void,
}

pub struct ModuleObjectMention { expr: ExprId, owner: ModuleObjectOwner, object_use: ModuleObjectUse }
pub struct SpyCall { call: ExprId, object: ExprId, name: Atom? }
pub struct ImportTargetEntry { site: ImportSiteKind, module: RuntimeModule? }

pub struct ImportTargets {
    targets: std.array_list.Managed(ImportTargetEntry),
    ~init() { _.targets.deinit(); }

    static fn new(allocator: std.mem.Allocator, items: []const ImportTargetEntry): ImportTargets! {
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            std.debug.assert(items[i - 1].site.sort_key() < items[i].site.sort_key());
        }
        let list = std.array_list.Managed(ImportTargetEntry).init(allocator);
        errdefer list.deinit();
        list.appendSlice(items)?;
        return ImportTargets{ targets: list };
    }

    fn find_site_index(site: ImportSiteKind): usize? {
        const key = site.sort_key();
        let lo: usize = 0;
        let hi: usize = _.targets.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.targets.items[mid].site.sort_key();
            if (cur == key) return mid;
            if (cur < key) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn module_at(site: ImportSiteKind): RuntimeModule? {
        const items = _.targets.items;
        if (items.len == 0 || items[items.len - 1].site.sort_key() < site.sort_key()) return null;
        if (at := _.find_site_index(site)) return items[at].module;
        return null;
    }

    fn has_site(site: ImportSiteKind): bool { return _.find_site_index(site) != null; }
}

pub const LOADED_BELOW_VITEST: []const u8 = "%loaded-below-vitest";
pub const LOADED_BY_WORKER: []const u8 = "%loaded-by-worker";
pub const GLOBALS_LEFT_ALONE: []const u8 = "%globals-left-alone";
pub const BUN_OF_TEST_FILE: []const u8 = "%bun";

pub struct ImportPhaseHelper { name: []const u8, id: BuiltinId }

pub const HELPERS_OF_IMPORT_PHASES: [3]ImportPhaseHelper = [
    ImportPhaseHelper{ name: "%importDeferredByName", id: .CompilerHelpersImportDeferredByName },
    ImportPhaseHelper{ name: "%loadModuleSource", id: .CompilerHelpersLoadModuleSource },
    ImportPhaseHelper{ name: "%throwWithoutModuleSource", id: .CompilerHelpersThrowWithoutModuleSource },
];

fn keyword_accepts(keyword: Keyword, constant: Constant): bool {
    if (keyword == .Any || keyword == .Unknown) return true;
    return switch (constant) {
        .Undefined, .Null => true,
        .String => keyword == .String,
        .Number => keyword == .Number,
        .Boolean => keyword == .Boolean,
        .BigInt => keyword == .BigInt,
    };
}

pub fn passes_every_assertion(hir: *const HirFile, expression: ExprId, constant: Constant?): bool {
    let current = expression;
    while (operand := hir.type_assertion_operand(current)) {
        switch (hir.expr(current).kind) {
            .As as_data => {
                const kw = switch (hir.type_node(as_data.ty).kind) {
                    .Keyword k => k,
                    .Other => return false,
                };
                if (c := constant) { if (!keyword_accepts(kw, c)) return false; }
            },
            else => {},
        }
        current = operand;
    }
    return true;
}

pub struct ResolveInput {
    hir: *const HirFile, bound: *const Bound, decisions: *const Decisions,
    atoms: *const Interner, module_format: ModuleFormat, targets: *const ImportTargets,
    names: *const BuiltinNames, platform: Platforms, dialect: SourceDialect,
    replaced: []const u32, runs_tests: bool, language_members: LanguageMembers,
}

pub struct CommonJsBuiltins {
    module: BuiltinPath? = null, exports: BuiltinPath? = null, require: BuiltinPath? = null,
    filename: BuiltinPath? = null, dirname: BuiltinPath? = null,

    fn get(variable: CommonJsVariable): BuiltinPath? {
        return switch (variable) {
            .Module => _.module, .Exports => _.exports, .Require => _.require,
            .Filename => _.filename, .Dirname => _.dirname,
        };
    }

    fn set(*_, variable: CommonJsVariable, path: BuiltinPath?) {
        switch (variable) {
            .Module => { _.module = path; }, .Exports => { _.exports = path; },
            .Require => { _.require = path; }, .Filename => { _.filename = path; },
            .Dirname => { _.dirname = path; },
        }
    }
}

pub struct WhereMoreIsHandedOn { uses: RuntimeUses, unknown_loads: UnknownLoads = .None }

pub struct ExposedReceivers {
    held: WhereMoreIsHandedOn,
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    stores_loader_functions: bool = false,
    ~init() { _.replaced_members.deinit(); _.opened_holders.deinit(); }
}

pub struct NameAddedEntry { id: BuiltinId, name: Atom }
pub struct ImportedReplacementEntry { id: BuiltinId, expr: ExprId }
pub struct ExprResolvedEntry { expr: ExprId, resolved: Resolved }
pub struct SymbolBuiltinEntry { symbol: SymbolId, path: BuiltinPath }

pub struct WhereTestsLayNamesAbove {
    names_asked_for: std.array_list.Managed(NameAddedEntry),
    held: WhereMoreIsHandedOn,
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    stores_loader_functions: bool = false,
    ~init() { _.names_asked_for.deinit(); _.replaced_members.deinit(); _.opened_holders.deinit(); }
}

pub struct ExposedChanges {
    replaced_members: []const BuiltinId,
    opened_holders: []const BuiltinId,
    stores_loader_functions: bool,
}

fn binary_search_u32_sorted(slice: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid];
        if (val == needle) return true;
        if (val < needle) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn binary_search_expr_id(slice: []const ExprId, needle: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid].raw;
        if (val == needle.raw) return true;
        if (val < needle.raw) lo = mid + 1 else hi = mid;
    }
    return false;
}

pub struct ResolvedBuiltins {
    exprs: std.array_list.Managed(ExprResolvedEntry),
    expr_bits: std.array_list.Managed(u64),
    exprs_with_side_effects: std.array_list.Managed(ExprId),
    symbols: std.array_list.Managed(SymbolBuiltinEntry),
    names_in_patterns: std.array_list.Managed(SymbolBuiltinEntry),
    commonjs: CommonJsBuiltins = CommonJsBuiltins{},
    evaluated_texts: std.array_list.Managed(EvaluatedText),
    module_object_mentions: std.array_list.Managed(ModuleObjectMention),
    may_store_path_of_main_module: bool = false,
    exposes_global_object: bool = false,
    stores_with_module_exports: std.array_list.Managed(ExprId),
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    replaces_promise: bool = false,
    names_added: std.array_list.Managed(NameAddedEntry),
    spy_calls: std.array_list.Managed(SpyCall),
    hands_spy_on: bool = false,
    hands_mock_on: bool = false,
    resets_modules: bool = false,
    stores_loader_functions: bool = false,
    process_reaches_code_on_its_prototypes: bool = false,
    inspects_prototype_chain_of_process: bool = false,
    method_that_hands_out_global_object_may_come_out: bool = false,
    tables_of_loaders_written: std.array_list.Managed(ExprId),
    unlocked: ([]const u32)? = null,
    mentioned: std.array_list.Managed(BuiltinId),
    source_evaluator_escapes: bool = false,
    may_call_unnamed_evaluator: bool = false,
    exposed: std.array_list.Managed(BuiltinId),
    uses: RuntimeUses,
    unknown_loads: UnknownLoads = .None,
    where_hooks_of_instanceof_exist: WhereMoreIsHandedOn? = null,
    hooks_of_instanceof_may_exist: bool = false,
    where_tests_lay_names_above: WhereTestsLayNamesAbove? = null,
    tests_lay_names_above: bool = false,
    imported_replacements: std.array_list.Managed(ImportedReplacementEntry),
    exposed_receivers: ExposedReceivers? = null,
    are_receivers_exposed_flag: bool = false,
    can_come_by_hook_of_instanceof: bool = false,
    keys_taken_out_of_module_cache: std.array_list.Managed(KeyOfModuleCache),
    entries_deleted_from_module_cache: std.array_list.Managed(ExprId),
    entries_stored_in_module_cache: std.array_list.Managed(ExprId),
    places_that_hand_module_cache_on: std.array_list.Managed(ExprId),
    passed_module_caches: std.array_list.Managed(ExprId),
    keys_of_entries_handed_on: std.array_list.Managed(KeyOfModuleCache),
    loses_sight_of_module_cache: bool = false,
    hands_module_cache_on: bool = false,
    names_plugin: bool = false,
    reaches_module_cache: bool = false,

    ~init() {
        _.exprs.deinit();
        _.expr_bits.deinit();
        _.exprs_with_side_effects.deinit();
        _.symbols.deinit();
        _.names_in_patterns.deinit();
        for (*et of _.evaluated_texts.items) et.~init();
        _.evaluated_texts.deinit();
        _.module_object_mentions.deinit();
        _.stores_with_module_exports.deinit();
        _.replaced_members.deinit();
        _.opened_holders.deinit();
        _.names_added.deinit();
        _.spy_calls.deinit();
        _.tables_of_loaders_written.deinit();
        _.mentioned.deinit();
        _.exposed.deinit();
        if (*wt := _.where_tests_lay_names_above) wt.~init();
        _.imported_replacements.deinit();
        if (*er := _.exposed_receivers) er.~init();
        _.keys_taken_out_of_module_cache.deinit();
        _.entries_deleted_from_module_cache.deinit();
        _.entries_stored_in_module_cache.deinit();
        _.places_that_hand_module_cache_on.deinit();
        _.passed_module_caches.deinit();
        _.keys_of_entries_handed_on.deinit();
    }

    fn unlock(*_, members: []const u32) {
        let i: usize = 1;
        while (i < members.len) : (i += 1) std.debug.assert(members[i - 1] < members[i]);
        std.debug.assert(_.unlocked == null);
        _.unlocked = members;
    }

    fn apply_unlocked_list(path: BuiltinPath): BuiltinPath {
        let out = path;
        if (members := _.unlocked) {
            if (binary_search_u32_sorted(members, out.id.to_wire())) {
                out.mutability = out.mutability.min(.ConstantUnlessWritten);
            }
        }
        return out;
    }

    fn for_each_locked_builtin(ctx: *void, take: *const fn (*void, BuiltinId)) {
        for (entry of _.exprs.items) {
            const path_opt: BuiltinPath? = switch (entry.resolved) {
                .Builtin p => p, .DynamicGlobal p => p, .Intrinsic => null,
            };
            if (p := path_opt) { if (b := _.apply_unlocked_list(p).locked_builtin()) take(ctx, b); }
        }
        for (entry of _.symbols.items) {
            if (b := _.apply_unlocked_list(entry.path).locked_builtin()) take(ctx, b);
        }
        for (entry of _.names_in_patterns.items) {
            if (b := _.apply_unlocked_list(entry.path).locked_builtin()) take(ctx, b);
        }
    }

    fn is_unlocked(place: BuiltinId): bool {
        const members = _.unlocked;
        if (members == null) return false;
        const m = members.?;
        return binary_search_u32_sorted(m, table.canonical_id(place).to_wire()) ||
            binary_search_u32_sorted(m, place.to_wire());
    }

    fn of_expr(expr: ExprId): Resolved? {
        const index = expr.idx();
        const word_idx = index / 64;
        if (word_idx >= _.expr_bits.items.len) return null;
        const shift: u6 = @intCast(index % 64);
        if ((_.expr_bits.items[word_idx] & (@as(u64, 1) << shift)) == 0) return null;
        return _.find_listed_expr(expr);
    }

    fn find_listed_expr(expr: ExprId): Resolved? {
        const items = _.exprs.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = items[mid].expr.raw;
            if (cur == expr.raw) {
                return switch (items[mid].resolved) {
                    .Builtin p => Resolved{ Builtin: _.apply_unlocked_list(p) },
                    .DynamicGlobal p => Resolved{ DynamicGlobal: _.apply_unlocked_list(p) },
                    .Intrinsic intr => Resolved{ Intrinsic: intr },
                };
            }
            if (cur < expr.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn of_pure_expr(expr: ExprId): Resolved? {
        const resolved = _.of_expr(expr);
        if (resolved == null) return null;
        if (binary_search_expr_id(_.exprs_with_side_effects.items, expr)) return null;
        return resolved;
    }

    fn global_path(
        allocator: std.mem.Allocator,
        hir: *const HirFile,
        bound: *const Bound,
        expr: ExprId,
    ): (std.array_list.Managed(BuiltinPath)?)! {
        let steps = std.array_list.Managed(BuiltinPath).init(allocator);
        errdefer steps.deinit();
        let current = hir.skip_type_assertions(expr);
        while (true) {
            const res_opt = _.of_pure_expr(current);
            if (res_opt == null) { steps.deinit(); return null; }
            const path = switch (res_opt.?) {
                .Builtin p => p,
                else => { steps.deinit(); return null; },
            };
            steps.append(path)?;
            switch (hir.expr(current).kind) {
                .Dot d => {
                    if (d.chain != .No) { steps.deinit(); return null; }
                    const mk = hir.member_key(current);
                    if (mk == null) { steps.deinit(); return null; }
                    switch (mk.?.key) {
                        .Name => { current = hir.skip_type_assertions(mk.?.object); },
                        .PrivateName, .Computed => { steps.deinit(); return null; },
                    }
                },
                .Index ix => {
                    if (ix.chain != .No) { steps.deinit(); return null; }
                    const mk = hir.member_key(current);
                    if (mk == null) { steps.deinit(); return null; }
                    switch (mk.?.key) {
                        .Name => { current = hir.skip_type_assertions(mk.?.object); },
                        .PrivateName, .Computed => { steps.deinit(); return null; },
                    }
                },
                .Ident => {
                    const is_free = bound.is_evaluated_ident(current) &&
                        bound.dynamic_lookup_scope(NodeData{ Expr: current }) == null &&
                        bound.binding(current).is_free();
                    if (is_free) return steps;
                    steps.deinit();
                    return null;
                },
                else => { steps.deinit(); return null; },
            }
        }
    }

    fn builtin_of_expression(expr: ExprId): BuiltinId? {
        const res = _.of_expr(expr);
        if (res == null) return null;
        return switch (res.?) {
            .Builtin p => p.id,
            .Intrinsic intr => switch (intr) { .Builtin id => id, else => null },
            .DynamicGlobal => null,
        };
    }

    fn find_symbol_in(items: []const SymbolBuiltinEntry, symbol: SymbolId): BuiltinPath? {
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = items[mid].symbol.raw;
            if (cur == symbol.raw) return _.apply_unlocked_list(items[mid].path);
            if (cur < symbol.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn of_symbol(symbol: SymbolId): BuiltinPath? { return _.find_symbol_in(_.symbols.items, symbol); }
    fn of_name_in_pattern(symbol: SymbolId): BuiltinPath? { return _.find_symbol_in(_.names_in_patterns.items, symbol); }

    fn commonjs_variable(variable: CommonJsVariable): BuiltinPath? {
        const path = _.commonjs.get(variable);
        if (path == null) return null;
        return _.apply_unlocked_list(path.?);
    }

    fn evaluated_text(call: ExprId): (*const EvaluatedText)? {
        const items = _.evaluated_texts.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = items[mid].call.raw;
            if (cur == call.raw) return &items[mid];
            if (cur < call.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn evaluated_texts_slice(): []const EvaluatedText { return _.evaluated_texts.items; }
    fn module_object_mentions_slice(): []const ModuleObjectMention { return _.module_object_mentions.items; }

    fn module_object_mention(expr: ExprId): ModuleObjectMention? {
        const items = _.module_object_mentions.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = items[mid].expr.raw;
            if (cur == expr.raw) return items[mid];
            if (cur < expr.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn is_stored_with_module_exports(target: ExprId): bool {
        for (item of _.stores_with_module_exports.items) { if (item.eql(target)) return true; }
        return false;
    }

    fn replaced_members_slice(): []const BuiltinId { return _.replaced_members.items; }
    fn opened_holders_slice(): []const BuiltinId { return _.opened_holders.items; }
    fn names_added_slice(): []const NameAddedEntry { return _.names_added.items; }
    fn spy_calls_slice(): []const SpyCall { return _.spy_calls.items; }
    fn tables_of_loaders_written_slice(): []const ExprId { return _.tables_of_loaders_written.items; }
    fn mentioned_slice(): []const BuiltinId { return _.mentioned.items; }
    fn exposed_slice(): []const BuiltinId { return _.exposed.items; }
    fn mentions_evaluator(): bool { return _.mentions_any_of(BuiltinFlags.EVALUATES_TEXT | BuiltinFlags.RUNS_UNSEEN_CODE); }
    fn evaluator_comes_out(): bool { return _.source_evaluator_escapes || _.mentions_any_of(BuiltinFlags.RUNS_UNSEEN_CODE); }

    fn may_call_unnamed_evaluator_in(hir: *const HirFile): bool {
        if (_.may_call_unnamed_evaluator) return true;
        for (e of hir.exprs) {
            switch (e.kind) {
                .String s => { if (s.eql(KNOWN_CONSTRUCTOR)) return true; },
                else => {},
            }
        }
        return false;
    }

    fn mentions_any_of(evaluators: u32): bool {
        const c_req = table.canonical_id(.ModuleRequire);
        const c_meta = table.canonical_id(.ImportMetaRequire);
        const c_get = table.canonical_id(.ProcessGetBuiltinModule);
        for (id of _.mentioned.items) {
            const is_of_vm = table.entry(table.root_of(id)).module == .NodeVm;
            const has_eval = (table.entry(id).flags.bits & evaluators) != 0;
            const canon = table.canonical_id(id);
            if ((is_of_vm || has_eval) && canon != c_req && canon != c_meta && canon != c_get) return true;
        }
        return false;
    }

    fn find_what_holds_where_more_is_handed_on(*_): (*const WhereMoreIsHandedOn)? {
        if (_.are_receivers_exposed_flag) {
            if (_.exposed_receivers != null) return &_.exposed_receivers.?.held;
            return null;
        }
        if (_.tests_lay_names_above) {
            if (_.where_tests_lay_names_above != null) return &_.where_tests_lay_names_above.?.held;
            return null;
        }
        if (!_.hooks_of_instanceof_may_exist) return null;
        if (_.where_hooks_of_instanceof_exist != null) return &_.where_hooks_of_instanceof_exist.?;
        return null;
    }

    fn hands_builtins_to_hooks_of_instanceof(): bool { return _.where_hooks_of_instanceof_exist != null; }
    fn note_that_hooks_of_instanceof_may_exist(*_) { _.hooks_of_instanceof_may_exist = true; }

    fn names_asked_for_that_are_not_listed(): []const NameAddedEntry {
        if (_.where_tests_lay_names_above != null) return _.where_tests_lay_names_above.?.names_asked_for.items;
        return [];
    }

    fn imported_replacements_slice(): []const ImportedReplacementEntry { return _.imported_replacements.items; }

    fn expose_receivers(*_): ExposedChanges {
        _.are_receivers_exposed_flag = true;
        if (_.exposed_receivers != null) {
            return ExposedChanges{
                replaced_members: _.exposed_receivers.?.replaced_members.items,
                opened_holders: _.exposed_receivers.?.opened_holders.items,
                stores_loader_functions: _.exposed_receivers.?.stores_loader_functions,
            };
        }
        return ExposedChanges{ replaced_members: [], opened_holders: [], stores_loader_functions: false };
    }

    fn are_receivers_exposed(): bool { return _.are_receivers_exposed_flag; }

    fn note_that_tests_lay_names_above(*_): ExposedChanges {
        _.tests_lay_names_above = true;
        if (_.where_tests_lay_names_above != null) {
            return ExposedChanges{
                replaced_members: _.where_tests_lay_names_above.?.replaced_members.items,
                opened_holders: _.where_tests_lay_names_above.?.opened_holders.items,
                stores_loader_functions: _.where_tests_lay_names_above.?.stores_loader_functions,
            };
        }
        return ExposedChanges{ replaced_members: [], opened_holders: [], stores_loader_functions: false };
    }

    fn is_told_that_tests_lay_names_above(): bool { return _.tests_lay_names_above; }
    fn is_told_that_hooks_of_instanceof_may_exist(): bool { return _.hooks_of_instanceof_may_exist; }

    fn active_uses(*_): *const RuntimeUses {
        if (held := _.find_what_holds_where_more_is_handed_on()) return &held.uses;
        return &_.uses;
    }

    fn into_uses(move _): RuntimeUses { return _.uses; }

    fn active_unknown_loads(*_): UnknownLoads {
        if (held := _.find_what_holds_where_more_is_handed_on()) return held.unknown_loads;
        return _.unknown_loads;
    }

    fn loads_unknown_modules(*_): bool { return _.active_unknown_loads() != .None; }
    fn hands_on_loader_of_paths(*_): bool { return _.active_unknown_loads() == .OfPaths; }
    fn keys_of_entries_handed_on_slice(): []const KeyOfModuleCache { return _.keys_of_entries_handed_on.items; }
    fn keys_taken_out_of_module_cache_slice(): []const KeyOfModuleCache { return _.keys_taken_out_of_module_cache.items; }
    fn entries_deleted_from_module_cache_slice(): []const ExprId { return _.entries_deleted_from_module_cache.items; }
    fn entries_stored_in_module_cache_slice(): []const ExprId { return _.entries_stored_in_module_cache.items; }
    fn places_that_hand_module_cache_on_slice(): []const ExprId { return _.places_that_hand_module_cache_on.items; }

    fn passes_module_cache(place: ExprId): bool {
        for (item of _.passed_module_caches.items) { if (item.eql(place)) return true; }
        return false;
    }

    fn loaded_modules(*_): []const RuntimeModule { return _.active_uses().modules.items; }
    fn called_functions(*_): []const RuntimeFunction { return _.active_uses().functions.items; }
}

pub fn resolve_file(allocator: std.mem.Allocator, input: *const ResolveInput): ResolvedBuiltins! {
    return resolver_mod.run(allocator, input, null);
}

pub fn resolve_within(
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
    ranges: []const SpanRange,
    facts: *const FileFacts,
): ResolvedBuiltins! {
    return resolver_mod.run(allocator, input, resolver_mod.PartOfFile.new(ranges, facts));
}
