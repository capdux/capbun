// Source: bun-v1.5.0 src/aot/known_helpers/find.rs | Eco: decouple

import table from "../builtins/table.cp";
import published from "./published.cp";
import held_early from "./held_early.cp";
import quiet from "./quiet.cp";

pub const BuiltinId = table.BuiltinId;
pub const MemberLookup = table.MemberLookup;
pub const Mutability = table.Mutability;
pub const Helper = published.Helper;
pub const Shape = published.Shape;
pub const Reference = published.Reference;
pub const Wrapper = published.Wrapper;
pub const WrapperKind = published.WrapperKind;
pub const WrapperArgument = published.WrapperArgument;
pub const FileId = held_early.FileId;
pub const LoadOrder = held_early.LoadOrder;
pub const CodeAnswer = held_early.CodeAnswer;
pub const Atom = quiet.Atom;
pub const Interner = quiet.Interner;
pub const SymbolId = quiet.SymbolId;
pub const ExprId = quiet.ExprId;
pub const StmtId = quiet.StmtId;
pub const FnId = quiet.FnId;
pub const CallId = quiet.CallId;
pub const PropId = quiet.PropId;
pub const PatId = quiet.PatId;
pub const VarDeclId = quiet.VarDeclId;
pub const ParamId = quiet.ParamId;
pub const BranchesId = quiet.BranchesId;
pub const IdList = quiet.IdList;
pub const CommonJsVariable = quiet.CommonJsVariable;
pub const BinOp = quiet.BinOp;
pub const Binding = quiet.Binding;
pub const FnBody = quiet.FnBody;
pub const ResolvedBuiltins = quiet.ResolvedBuiltins;
pub const KNOWN_DEFAULT: Atom = Atom{ raw: 4 };

pub struct ImportId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct ExportId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct ExportItemId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct ImportSpecId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub enum BindingKind: u8 { Var, Let, Const, Function, FunctionName, Param, Import, Catch, Class, Other }
pub enum BindingStability: u8 { Stable, Unstable }
pub enum StoreKind: u8 { Assign, Update, Other }
pub enum ModuleFormat: u8 { Esm, CommonJs, Script }
pub enum ImportPhase: u8 { Evaluation, Defer, Source }
pub enum Decision: u8 { Unknown, KnownTrue, KnownFalse, Dead }
pub struct FindFlags {
    bits: u32 = 0,
    static const EXPORT: u32 = 1;
    static const DEFAULT: u32 = 2;
    static const REST: u32 = 4;
    fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
    fn intersects(mask: u32): bool { return (_.bits & mask) != 0; }
}
pub union(enum) PatKind { Ident: Atom, Other: void }
pub struct PatternPropInit { source: ExprId, path: []const Atom }
pub union(enum) BindingInitializer { None: void, Opaque: void, Function: FnId, Expression: ExprId, PatternProperty: PatternPropInit }
pub union(enum) FnOwner { None: void, Expr: ExprId, Stmt: StmtId, Member: u32, Type: u32 }
pub union(enum) FindParent { None: void, File: void, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Prop: PropId, FnBody: FnId }
pub union(enum) Decl { Fn: FnId, Param: PatId, Var: PatId, ImportSpec: ImportSpecId }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId, Private: Atom }
pub struct MemberKeyResult { object: ExprId, key: MemberKey }
pub struct PlainMemberResult { object: ExprId, name: Atom }
pub struct Store { target: ExprId, kind: StoreKind }
pub struct BinaryExpr { op: BinOp, left: ExprId, right: ExprId }
pub struct CondExpr { test: ExprId, branches: BranchesId }
pub struct AssignExpr { has_op: bool, target: ExprId, value: ExprId }
pub union(enum) ExprKind {
    Ident: Atom,
    This: void,
    Fn: FnId,
    Call: CallId,
    Object: IdList,
    Binary: BinaryExpr,
    Cond: CondExpr,
    Assign: AssignExpr,
    Member: MemberKeyResult,
    TypeAssertion: ExprId,
    Other: void,
}
pub struct Expr { kind: ExprKind, pos: u32 = 0, end: u32 = 0 }
pub union(enum) StmtKind { Fn: FnId, Var: IdList, Return: ExprId, ExportNamed: ExportId, Other: void }
pub struct Stmt { kind: StmtKind, start: u32 = 0, loc_end: u32 = 0 }
pub struct Call { callee: ExprId, args: IdList }
pub struct VarDecl { pat: PatId, init_expr: ExprId }
pub struct Param { pat: PatId, default_expr: ExprId, flags: FindFlags }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct HirFn { body: FnBody, params: []const ParamId, flags: FindFlags }
pub struct ExportItem { exported: Atom }
pub struct ExportNamed { has_module_specifier: bool, items: []const ExportItemId }
pub struct ImportSpec { imported: Atom }
pub struct ImportDecl { phase: ImportPhase, named: []const ImportSpecId }
pub struct HirFile {
    exprs: []const Expr,
    stmts: []const Stmt,
    fns: []const HirFn,
    calls: []const Call,
    var_decls: []const VarDecl,
    params: []const Param,
    pats: []const PatKind,
    branches_list: []const Branches,
    exports: []const ExportNamed,
    export_items: []const ExportItem,
    imports: []const ImportDecl,
    import_specs: []const ImportSpec,
    id_pool: []const u32,
    body: IdList,

    fn expr(id: ExprId): Expr { return _.exprs[id.idx()]; }
    fn stmt(id: StmtId): Stmt { return _.stmts[id.idx()]; }
    fn func(id: FnId): HirFn { return _.fns[id.idx()]; }
    fn call(id: CallId): Call { return _.calls[id.idx()]; }
    fn var_decl(id: VarDeclId): VarDecl { return _.var_decls[id.idx()]; }
    fn param(id: ParamId): Param { return _.params[id.idx()]; }
    fn pat(id: PatId): PatKind { return _.pats[id.idx()]; }
    fn branches(id: BranchesId): Branches { return _.branches_list[id.idx()]; }
    fn export_decl(id: ExportId): ExportNamed { return _.exports[id.idx()]; }
    fn export_item(id: ExportItemId): ExportItem { return _.export_items[id.idx()]; }
    fn import_decl(id: ImportId): ImportDecl { return _.imports[id.idx()]; }
    fn import_spec(id: ImportSpecId): ImportSpec { return _.import_specs[id.idx()]; }
    fn raw_ids(list: IdList): []const u32 {
        const s = usize(list.start);
        const e = s + usize(list.len);
        if (e > _.id_pool.len) return [];
        return _.id_pool[s..e];
    }
    fn id_at_expr(list: IdList, index: usize): ExprId { return ExprId{ raw: _.raw_ids(list)[index] }; }
    fn type_assertion_operand(id: ExprId): ExprId? {
        return switch (_.expr(id).kind) { .TypeAssertion inner => inner, else => null };
    }
    fn skip_type_assertions(id: ExprId): ExprId {
        let cur = id;
        while (true) { if (inner := _.type_assertion_operand(cur)) { cur = inner; } else return cur; }
    }
    fn member_key(id: ExprId): MemberKeyResult? {
        return switch (_.expr(id).kind) { .Member m => m, else => null };
    }
}
pub struct BoundFn { owner: FnOwner, returns: IdList }
pub struct Bound {
    fns: []const BoundFn,
    prop_owner: []const ExprId,
    expr_bindings: []const Binding,
    expr_parents: []const FindParent,
    stmt_parents: []const FindParent,
    expr_stmts: []const StmtId,
    symbol_kinds: []const BindingKind,
    symbol_stabilities: []const BindingStability,
    symbol_eval_visible: []const bool,
    symbol_initializers: []const BindingInitializer,
    symbol_stores: []const ([]const Store),
    fn_declared: []const SymbolId,
    pat_declared: []const SymbolId,
    import_spec_declared: []const SymbolId,
    export_item_bindings: []const Binding,
    global_exprs: []const bool,

    fn binding(id: ExprId): Binding { return if (id.idx() < _.expr_bindings.len) _.expr_bindings[id.idx()] else .Free; }
    fn parent_of_expr(id: ExprId): FindParent { return if (id.idx() < _.expr_parents.len) _.expr_parents[id.idx()] else .None; }
    fn parent_of_stmt(id: StmtId): FindParent { return if (id.idx() < _.stmt_parents.len) _.stmt_parents[id.idx()] else .None; }
    fn statement_of_expr(id: ExprId): StmtId? {
        if (id.idx() < _.expr_stmts.len) {
            const s = _.expr_stmts[id.idx()];
            if (s.is_some()) return s;
        }
        return null;
    }
    fn binding_kind(symbol: SymbolId): BindingKind { return if (usize(symbol.raw) < _.symbol_kinds.len) _.symbol_kinds[usize(symbol.raw)] else .Other; }
    fn is_stable_binding(symbol: SymbolId): bool { return usize(symbol.raw) < _.symbol_stabilities.len && _.symbol_stabilities[usize(symbol.raw)] == .Stable; }
    fn binding_stability_ignoring(symbol: SymbolId, ignore_all: bool): BindingStability {
        * = ignore_all;
        return if (usize(symbol.raw) < _.symbol_stabilities.len) _.symbol_stabilities[usize(symbol.raw)] else .Unstable;
    }
    fn is_visible_to_eval(symbol: SymbolId): bool { return usize(symbol.raw) < _.symbol_eval_visible.len && _.symbol_eval_visible[usize(symbol.raw)]; }
    fn binding_initializer(hir: *const HirFile, symbol: SymbolId): BindingInitializer {
        * = hir;
        return if (usize(symbol.raw) < _.symbol_initializers.len) _.symbol_initializers[usize(symbol.raw)] else .None;
    }
    fn stores_to(symbol: SymbolId): []const Store { return if (usize(symbol.raw) < _.symbol_stores.len) _.symbol_stores[usize(symbol.raw)] else []; }
    fn declared_symbol(decl: Decl): SymbolId {
        return switch (decl) {
            .Fn id => if (id.idx() < _.fn_declared.len) _.fn_declared[id.idx()] else SymbolId.NONE,
            .Param id => if (id.idx() < _.pat_declared.len) _.pat_declared[id.idx()] else SymbolId.NONE,
            .Var id => if (id.idx() < _.pat_declared.len) _.pat_declared[id.idx()] else SymbolId.NONE,
            .ImportSpec id => if (id.idx() < _.import_spec_declared.len) _.import_spec_declared[id.idx()] else SymbolId.NONE,
        };
    }
    fn exported_binding(item: ExportItemId): Binding { return if (item.idx() < _.export_item_bindings.len) _.export_item_bindings[item.idx()] else .Free; }
    fn is_global_name(id: ExprId): bool { return id.idx() < _.global_exprs.len && _.global_exprs[id.idx()]; }
}
pub struct FindDecisions {
    expr_decisions: []const Decision,
    dead_fns: []const bool,
    fn decision(id: ExprId): Decision { return if (id.idx() < _.expr_decisions.len) _.expr_decisions[id.idx()] else .Unknown; }
    fn is_dead_expr(id: ExprId): bool { return _.decision(id) == .Dead; }
    fn is_dead_function(id: FnId): bool { return id.idx() < _.dead_fns.len && _.dead_fns[id.idx()]; }
}
pub union(enum) FindImportSiteKind { Import: ImportId, Other: void }
pub struct FindImportSite { kind: FindImportSiteKind }
pub struct FileAnalysis {
    decisions: FindDecisions,
    module_format: ModuleFormat,
    import_sites: []const FindImportSite,
    read_without_expr: []const Binding,
    fn bindings_read_without_expression(): []const Binding { return _.read_without_expr; }
}
pub struct CompiledFile { analysis: FileAnalysis, code_answers: []const CodeAnswer }
pub struct ParsedSource { builtins: ResolvedBuiltins }
pub struct Files {
    atoms: Interner,
    hirs: []const HirFile,
    bounds: []const Bound,
    compiled_by_id: []const (CompiledFile?),
    parsed_by_id: []const (ParsedSource?),

    fn hir(file: FileId): *const HirFile { const h = _.hirs; return &h[file.idx()]; }
    fn bound(file: FileId): *const Bound { const b = _.bounds; return &b[file.idx()]; }
    fn compiled(file: FileId): CompiledFile? { return if (file.idx() < _.compiled_by_id.len) _.compiled_by_id[file.idx()] else null; }
    fn parsed(file: FileId): ParsedSource? { return if (file.idx() < _.parsed_by_id.len) _.parsed_by_id[file.idx()] else null; }
}
pub struct BuiltinAtomPair { builtin: BuiltinId, name: Atom }
pub union(enum) OuterName { Symbol: SymbolId, Global: BuiltinId, Other: void }
pub struct CanonicalFunction {
    bytes: std.array_list.Managed(u8),
    outer_names: std.array_list.Managed(OuterName),
    globals: std.array_list.Managed(ExprId),
    inner_functions: std.array_list.Managed(FnId),
    ~init() {
        _.bytes.deinit();
        _.outer_names.deinit();
        _.globals.deinit();
        _.inner_functions.deinit();
    }
}
pub struct TableEntry { shape: Shape, references: []const Reference }
pub struct TableEntryRecord { canonical_bytes: []const u8, entry: TableEntry }
pub struct Table {
    max_bytes: usize,
    entries: []const TableEntryRecord,
    fn lookup(bytes: []const u8): TableEntry? {
        for (rec of _.entries) { if (std.mem.eql(u8, rec.canonical_bytes, bytes)) return rec.entry; }
        return null;
    }
}
pub struct Signatures {
    known: []const [4]u8,
    fn note(sig: [4]u8): bool {
        for (k of _.known) { if (k[0] == sig[0] && k[1] == sig[1] && k[2] == sig[2] && k[3] == sig[3]) return true; }
        return false;
    }
}
pub fn plain_member(hir: *const HirFile, id: ExprId): PlainMemberResult? {
    if (mk := hir.member_key(id)) {
        return switch (mk.key) { .Name n => PlainMemberResult{ object: mk.object, name: n }, else => null };
    }
    return null;
}
pub fn is_in_statement_of_file(bound: *const Bound, expression: ExprId): bool {
    if (stmt := bound.statement_of_expr(expression)) {
        return switch (bound.parent_of_stmt(stmt)) { .File => true, else => false };
    }
    return false;
}
pub fn is_absent_from_object_prototype(atoms: *const Interner, names_added_to_builtins: []const BuiltinAtomPair, name: Atom,): bool {
    if (bname := table.find_name(atoms.bytes(name))) {
        switch (table.member(.ObjectPrototype, bname)) { .Found => return false, else => {} }
    }
    for (pair of names_added_to_builtins) { if (pair.builtin == .ObjectPrototype && pair.name.eql(name)) return false; }
    return true;
}
fn signature_of(hir: *const HirFile, function: FnId): [4]u8 {
    const f = hir.func(function);
    const param_count = u8(@min(f.params.len, 255));
    const stmt_count: u8 = switch (f.body) { .Block list => u8(@min(list.len, 255)), .Expr => 255, .None => 0 };
    const first_tag: u8 = switch (f.body) { .Block list => if (list.len > 0) 1 else 0, .Expr => 1, .None => 0 };
    return [ param_count, stmt_count, @as(u8, 0), first_tag ];
}
fn may_wrap_modules(hir: *const HirFile, function: FnId): bool {
    const f = hir.func(function);
    return f.params.len <= 2 && switch (f.body) { .None => false, else => true };
}

// --- Core find.rs public data structures ---

pub struct HelperRef { symbol: SymbolId, is_initialized_first: bool }
pub struct GlobalRef { symbol: SymbolId, builtin: BuiltinId, is_initialized_first: bool }
pub struct LoadedRef { symbol: SymbolId, helper: Helper }
pub struct HolderRef { symbol: SymbolId }
pub union(enum) KnownReference {
    Helper: HelperRef,
    Global: GlobalRef,
    Loaded: LoadedRef,
    Holder: HolderRef,
}
pub struct KnownFunction {
    shape: Shape,
    functions: std.array_list.Managed(FnId),
    references: std.array_list.Managed(KnownReference),
    relies_on_facts: bool,
    names_locked_globals: bool,
    is_named_only_to_be_called: bool,
    ~init() { _.functions.deinit(); _.references.deinit(); }
}
pub struct HeldFunction { definition: FnId, closure: FnId }
pub enum Certainty: u8 { MayHoldOtherValues, OnceInitialized, Always }
pub struct BindingValues {
    functions: std.array_list.Managed(HeldFunction),
    certainty: Certainty = .MayHoldOtherValues,
    holds_from_the_start: bool = false,
    defined_by: StmtId? = null,

    static fn empty(allocator: std.mem.Allocator): BindingValues {
        return BindingValues{
            functions: std.array_list.Managed(HeldFunction).init(allocator),
            certainty: .MayHoldOtherValues,
            holds_from_the_start: false,
            defined_by: null,
        };
    }
    fn clone(allocator: std.mem.Allocator): BindingValues! {
        let copy = std.array_list.Managed(HeldFunction).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(_.functions.items)?;
        return BindingValues{
            functions: move copy,
            certainty: _.certainty,
            holds_from_the_start: _.holds_from_the_start,
            defined_by: _.defined_by,
        };
    }
    ~init() { _.functions.deinit(); }
}
pub struct FnKnownEntry { key: FnId, value: KnownFunction, ~init() { _.value.~init(); } }
pub struct SymBindingEntry { key: SymbolId, value: BindingValues, ~init() { _.value.~init(); } }
pub struct SymImportEntry { key: SymbolId, file: FileId, function: FnId }
pub struct FileFnPair { file: FileId, function: FnId }
pub struct FileHelpers {
    functions_list: std.array_list.Managed(FnKnownEntry),
    bindings_list: std.array_list.Managed(SymBindingEntry),
    imports_list: std.array_list.Managed(SymImportEntry),
    functions_may_run_early_flag: bool = false,
    head_allows_reads_of_open_globals_flag: bool = false,

    static fn empty(allocator: std.mem.Allocator): FileHelpers {
        return FileHelpers{
            functions_list: std.array_list.Managed(FnKnownEntry).init(allocator),
            bindings_list: std.array_list.Managed(SymBindingEntry).init(allocator),
            imports_list: std.array_list.Managed(SymImportEntry).init(allocator),
            functions_may_run_early_flag: false,
            head_allows_reads_of_open_globals_flag: false,
        };
    }
    ~init() {
        for (*e of _.functions_list.items) e.~init();
        _.functions_list.deinit();
        for (*b of _.bindings_list.items) b.~init();
        _.bindings_list.deinit();
        _.imports_list.deinit();
    }
    fn head_allows_reads_of_open_globals(): bool { return _.head_allows_reads_of_open_globals_flag; }
    fn function(func_id: FnId): (*const KnownFunction)? {
        const items = _.functions_list.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < func_id.raw) { lo = mid + 1; } else if (k > func_id.raw) { hi = mid; } else return &items[mid].value;
        }
        return null;
    }
    fn binding(symbol: SymbolId): (*const BindingValues)? {
        const items = _.bindings_list.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < symbol.raw) { lo = mid + 1; } else if (k > symbol.raw) { hi = mid; } else return &items[mid].value;
        }
        return null;
    }

    /// The function of another file that an imported name holds.
    fn imported_function(symbol: SymbolId): FileFnPair? {
        const items = _.imports_list.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < symbol.raw) {
                lo = mid + 1;
            } else if (k > symbol.raw) {
                hi = mid;
            } else { return FileFnPair{ file: items[mid].file, function: items[mid].function }; }
        }
        return null;
    }
    fn has_imports(): bool { return _.imports_list.items.len > 0; }
    fn set_imports(*_, move imports: std.array_list.Managed(SymImportEntry), may_run_early: bool) {
        _.imports_list.deinit();
        _.imports_list = move imports;
        _.functions_may_run_early_flag = may_run_early;
    }

    /// The file imports helpers, and its functions may be called before its body runs.
    fn functions_may_run_early(): bool { return _.functions_may_run_early_flag; }
    fn find_permanently_held_function(symbol: SymbolId): FnId? {
        if (values := _.binding(symbol)) {
            if (values.functions.items.len != 1) return null;
            const held = values.functions.items[0];
            if (known := _.function(held.definition)) {
                if (values.holds_from_the_start && known.relies_on_facts) return held.definition;
            }
        }
        return null;
    }
    fn functions(): []const FnKnownEntry { return _.functions_list.items; }
    fn bindings(): []const SymBindingEntry { return _.bindings_list.items; }
    fn leave_replaceable_variables(*_, allocator: std.mem.Allocator, replaceable_symbols: []const SymbolId)! {
        for (*entry of _.bindings_list.items) {
            if (contains_symbol(replaceable_symbols, entry.key)) {
                entry.value.certainty = .MayHoldOtherValues;
                entry.value.holds_from_the_start = false;
            }
        }
        let left = std.array_list.Managed(FnId).init(allocator);
        defer left.deinit();
        while (true) {
            const count = left.items.len;
            for (*entry of _.functions_list.items) {
                if (contains_fn(left.items, entry.key)) continue;
                let names_rep = false;
                for (kref of entry.value.references.items) {
                    switch (kref) {
                        .Helper href => {
                            if (contains_symbol(replaceable_symbols, href.symbol)) { names_rep = true; break; }
                            if (vals := find_binding_entry(_.bindings_list.items, href.symbol)) {
                                for (held of vals.functions.items) {
                                    if (contains_fn(left.items, held.definition)) { names_rep = true; break; }
                                }
                                if (names_rep) break;
                            }
                        },
                        .Global gref => { if (contains_symbol(replaceable_symbols, gref.symbol)) { names_rep = true; break; } },
                        .Holder h => { if (contains_symbol(replaceable_symbols, h.symbol)) { names_rep = true; break; } },
                        .Loaded => {},
                    }
                }
                if (!names_rep) continue;
                entry.value.relies_on_facts = false;
                left.append(entry.key)?;
            }
            if (left.items.len == count) return;
        }
    }
}
fn contains_symbol(list: []const SymbolId, target: SymbolId): bool {
    for (s of list) { if (s.eql(target)) return true; }
    return false;
}
fn contains_fn(list: []const FnId, target: FnId): bool {
    for (f of list) { if (f.eql(target)) return true; }
    return false;
}
fn find_binding_entry(entries: []const SymBindingEntry, symbol: SymbolId): (*const BindingValues)? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const k = entries[mid].key.raw;
        if (k < symbol.raw) { lo = mid + 1; } else if (k > symbol.raw) { hi = mid; } else return &entries[mid].value;
    }
    return null;
}
enum Verdict: u8 { Unknown, InProgress, Accepted, Rejected }

struct Matched {
    key: FnId,
    entry: TableEntry,
    canonical: CanonicalFunction,
    references: std.array_list.Managed(KnownReference),
    verdict: Verdict,
    relies_on_facts: bool?,
    ~init() { _.canonical.~init(); _.references.deinit(); }
}
struct Definition { value: ExprId, statement: StmtId?, is_stored_again: bool, is_taken_apart: bool }

pub struct FindInput {
    atoms: *const Interner,
    hir: *const HirFile,
    bound: *const Bound,
    analysis: *const FileAnalysis,
    decisions: *const FindDecisions,
    builtins: *const ResolvedBuiltins,
    module_format: ModuleFormat,
    names_added_to_builtins: []const BuiltinAtomPair,
    is_held_early_flag: bool,
}
pub fn find_global(path: []const ([]const u8)): BuiltinId? {
    if (path.len == 0) return null;
    const root_name_opt = table.find_name(path[0]);
    if (root_name_opt == null) return null;
    const builtin_opt = table.global(root_name_opt.?);
    if (builtin_opt == null) return null;
    let builtin = builtin_opt.?;
    let i: usize = 1;
    while (i < path.len) : (i += 1) {
        const mname_opt = table.find_name(path[i]);
        if (mname_opt == null) return null;
        switch (table.member(builtin, mname_opt.?)) {
            .Found found => { builtin = found; },
            else => return null,
        }
    }
    return builtin;
}
pub fn names_global(file: *const FindInput, expression: ExprId, path: []const ([]const u8)): bool {
    if (path.len == 0) return false;
    const last = path[path.len - 1];
    const holders = path[0..path.len - 1];
    const expr_id = file.hir.skip_type_assertions(expression);
    if (file.decisions.decision(expr_id) != .Unknown) return false;
    switch (file.hir.expr(expr_id).kind) {
        .Ident name => {
            return holders.len == 0
                && std.mem.eql(u8, file.atoms.bytes(name), last)
                && file.bound.is_global_name(expr_id);
        },
        else => {
            if (pm := plain_member(file.hir, expr_id)) {
                return std.mem.eql(u8, file.atoms.bytes(pm.name), last)
                    && names_global(file, pm.object, holders);
            }
            return false;
        },
    }
}

/// The functions with the signature of a published function.
pub fn find_candidates(allocator: std.mem.Allocator, hir: *const HirFile, signatures: *const Signatures): std.array_list.Managed(FnId)! {
    let candidates = std.array_list.Managed(FnId).init(allocator);
    errdefer candidates.deinit();
    let idx: usize = 0;
    while (idx < hir.fns.len) : (idx += 1) {
        const function = FnId{ raw: u32(idx) };
        const has_body = switch (hir.func(function).body) { .None => false, else => true };
        if (has_body && (signatures.note(signature_of(hir, function)) || may_wrap_modules(hir, function))) {
            candidates.append(function)?;
        }
    }
    return move candidates;
}
pub fn find_candidates_in_file(allocator: std.mem.Allocator, files: *const Files, file: FileId, signatures: *const Signatures): std.array_list.Managed(FnId)! {
    if (files.parsed(file) != null && files.compiled(file) != null) {
        return find_candidates(allocator, files.hir(file), signatures);
    }
    return std.array_list.Managed(FnId).init(allocator);
}
pub fn find_in_file(
    allocator: std.mem.Allocator,
    files: *const Files,
    file: FileId,
    table_ref: *const Table,
    candidates: []const FnId,
    names_added_to_builtins: []const BuiltinAtomPair,
    is_held_early_flag: bool,
): FileHelpers! {
    const compiled_opt = files.compiled(file);
    if (compiled_opt == null) return FileHelpers.empty(allocator);
    const source_opt = files.parsed(file);
    if (source_opt == null) return FileHelpers.empty(allocator);
    const compiled = compiled_opt.?;
    const source = source_opt.?;
    const input = FindInput{
        atoms: &files.atoms,
        hir: files.hir(file),
        bound: files.bound(file),
        analysis: &compiled.analysis,
        decisions: &compiled.analysis.decisions,
        builtins: &source.builtins,
        module_format: compiled.analysis.module_format,
        names_added_to_builtins: names_added_to_builtins,
        is_held_early_flag: is_held_early_flag,
    };
    return find(allocator, &input, table_ref, candidates);
}
pub fn find(allocator: std.mem.Allocator, input: *const FindInput, table_ref: *const Table, candidates: []const FnId): FileHelpers! {
    let finder = Finder.init(allocator, input);
    errdefer finder.~init();
    let functions = finder.match_functions(table_ref, candidates)?;
    defer functions.deinit();
    if (functions.items.len == 0) {
        finder.~init();
        return FileHelpers.empty(allocator);
    }
    for (function of functions.items) { * = finder.verify(function)?; }
    for (function of functions.items) {
        if (m := finder.get_matched(function)) {
            if (m.verdict == .Accepted) {
                if (owner := finder.find_owner(function)) {
                    let vals = finder.values_of(owner)?;
                    vals.~init();
                }
            }
        }
    }
    for (function of functions.items) { * = finder.relies_on_facts(function)?; }
    return finder.finish();
}
union(enum) Alternative { Function: HeldFunction, Undefined: void, Other: void }

pub fn exports_function_declaration(hir: *const HirFile, bound: *const Bound): bool {
    for (raw_stmt of hir.raw_ids(hir.body)) {
        const statement = StmtId{ raw: raw_stmt };
        switch (hir.stmt(statement).kind) {
            .Fn function => { if (hir.func(function).flags.intersects(FindFlags.EXPORT | FindFlags.DEFAULT)) return true; },
            .ExportNamed export_id => {
                const exp = hir.export_decl(export_id);
                if (!exp.has_module_specifier) {
                    for (item of exp.items) {
                        switch (bound.exported_binding(item)) {
                            .Symbol symbol => { if (bound.binding_kind(symbol) == .Function) return true; },
                            else => {},
                        }
                    }
                }
            },
            else => {},
        }
    }
    return false;
}
fn find_exported_symbol(files: *const Files, file: FileId, name: Atom): SymbolId? {
    const hir = files.hir(file);
    const bound = files.bound(file);
    for (raw_stmt of hir.raw_ids(hir.body)) {
        const statement = StmtId{ raw: raw_stmt };
        switch (hir.stmt(statement).kind) {
            .ExportNamed export_id => {
                const exp = hir.export_decl(export_id);
                if (exp.has_module_specifier) continue;
                for (item of exp.items) {
                    if (hir.export_item(item).exported.eql(name)) {
                        return switch (bound.exported_binding(item)) { .Symbol symbol => symbol, else => null };
                    }
                }
            },
            else => {},
        }
    }
    return null;
}

/// The names that an ES module imports and that hold helpers of other files before the body of the module runs.
pub fn find_imported_helpers(
    allocator: std.mem.Allocator,
    files: *const Files,
    file: FileId,
    helpers: []const FileHelpers,
    order: *const LoadOrder,
): std.array_list.Managed(SymImportEntry)! {
    let found = std.array_list.Managed(SymImportEntry).init(allocator);
    errdefer found.deinit();
    if (compiled := files.compiled(file)) {
        if (files.parsed(file) != null && compiled.analysis.module_format == .Esm) {
            const hir = files.hir(file);
            const bound = files.bound(file);
            const n = @min(compiled.analysis.import_sites.len, compiled.code_answers.len);
            let idx: usize = 0;
            while (idx < n) : (idx += 1) {
                const site = compiled.analysis.import_sites[idx];
                const answer = compiled.code_answers[idx];
                let import_id_opt: ImportId? = null;
                switch (site.kind) { .Import id => { import_id_opt = id; }, else => {} }
                let imported_opt: FileId? = null;
                switch (answer) { .File f => { imported_opt = f; }, else => {} }
                if (import_id_opt == null || imported_opt == null) continue;
                const import_id = import_id_opt.?;
                const imported = imported_opt.?;
                const imp = hir.import_decl(import_id);
                if (imp.phase != .Evaluation || helpers[imported.idx()].bindings_list.items.len == 0) continue;
                const before = found.items.len;
                for (specifier of imp.named) {
                    let held: FnId? = null;
                    if (sym := find_exported_symbol(files, imported, hir.import_spec(specifier).imported)) {
                        held = helpers[imported.idx()].find_permanently_held_function(sym);
                    }
                    const local_sym = bound.declared_symbol(Decl{ .ImportSpec = specifier });
                    if (h := held) {
                        if (!local_sym.is_none()) {
                            found.append(SymImportEntry{ key: local_sym, file: imported, function: h })?;
                        }
                    }
                }
                if (found.items.len > before && !order.runs_ahead(imported, file)) { found.shrinkRetainingCapacity(before); }
            }
            sort_sym_imports(found.items);
        }
    }
    return move found;
}
fn sort_sym_imports(items: []SymImportEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].key.raw > key.key.raw) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key;
    }
}
fn sort_fn_entries(items: []FnKnownEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && items[j - 1].key.raw > items[j].key.raw) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}
fn sort_sym_bindings(items: []SymBindingEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && items[j - 1].key.raw > items[j].key.raw) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}
struct Finder {
    allocator: std.mem.Allocator,
    file: *const FindInput,
    matched: std.array_list.Managed(Matched),
    bindings: std.array_list.Managed(SymBindingEntry),
    end_of_head_cache: u32?,
    end_of_silent_head_cache: u32?,
    may_start_early_cache: bool?,

    static fn init(allocator: std.mem.Allocator, file: *const FindInput): Finder {
        return Finder{
            allocator: allocator,
            file: file,
            matched: std.array_list.Managed(Matched).init(allocator),
            bindings: std.array_list.Managed(SymBindingEntry).init(allocator),
            end_of_head_cache: null,
            end_of_silent_head_cache: null,
            may_start_early_cache: null,
        };
    }
    ~init() {
        for (*m of _.matched.items) m.~init();
        _.matched.deinit();
        for (*b of _.bindings.items) b.~init();
        _.bindings.deinit();
    }
    fn get_matched(func_id: FnId): (*const Matched)? {
        const items = _.matched.items;
        let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i].key.eql(func_id)) return &items[i]; }
        return null;
    }
    fn find_matched_index(func_id: FnId): usize? {
        let i: usize = 0;
        while (i < _.matched.items.len) : (i += 1) { if (_.matched.items[i].key.eql(func_id)) return i; }
        return null;
    }
    fn find_binding_index(symbol: SymbolId): usize? {
        let i: usize = 0;
        while (i < _.bindings.items.len) : (i += 1) { if (_.bindings.items[i].key.eql(symbol)) return i; }
        return null;
    }
    fn match_functions(*_, table_ref: *const Table, candidates: []const FnId): std.array_list.Managed(FnId)! {
        let functions = std.array_list.Managed(FnId).init(_.allocator);
        errdefer functions.deinit();
        for (function of candidates) {
            if (_.file.decisions.is_dead_function(function)) continue;
            if (_.stores_to_name_of_expression(function)) continue;
            const sig = signature_of(_.file.hir, function);
            if (entry := table_ref.lookup(sig[0..])) {
                let canon = CanonicalFunction{
                    bytes: std.array_list.Managed(u8).init(_.allocator),
                    outer_names: std.array_list.Managed(OuterName).init(_.allocator),
                    globals: std.array_list.Managed(ExprId).init(_.allocator),
                    inner_functions: std.array_list.Managed(FnId).init(_.allocator),
                };
                if (entry.references.len != canon.outer_names.items.len) {
                    canon.~init();
                    continue;
                }
                functions.append(function)?;
                _.matched.append(Matched{
                    key: function,
                    entry: entry,
                    canonical: move canon,
                    references: std.array_list.Managed(KnownReference).init(_.allocator),
                    verdict: .Unknown,
                    relies_on_facts: null,
                })?;
            }
        }
        return move functions;
    }
    fn stores_to_name_of_expression(function: FnId): bool {
        const bound = _.file.bound;
        const own_name = bound.declared_symbol(Decl{ .Fn = function });
        return bound.binding_kind(own_name) == .FunctionName && bound.stores_to(own_name).len > 0;
    }
    fn verify(*_, function: FnId): bool! {
        const idx_opt = _.find_matched_index(function);
        if (idx_opt == null) return false;
        const idx = idx_opt.?;
        switch (_.matched.items[idx].verdict) {
            .Accepted => return true,
            .Rejected, .InProgress => return false,
            .Unknown => { _.matched.items[idx].verdict = .InProgress; },
        }
        const entry_refs = _.matched.items[idx].entry.references;
        const outer_len = _.matched.items[idx].canonical.outer_names.items.len;
        let outers = std.array_list.Managed(OuterName).init(_.allocator);
        defer outers.deinit();
        outers.appendSlice(_.matched.items[idx].canonical.outer_names.items)?;
        let verified = std.array_list.Managed(KnownReference).init(_.allocator);
        errdefer verified.deinit();
        let all_ok = entry_refs.len == outer_len;
        let i: usize = 0;
        while (all_ok && i < entry_refs.len) : (i += 1) {
            const maybe_ref = _.verify_reference(function, entry_refs[i], outers.items[i])?;
            if (kr := maybe_ref) { verified.append(kr)?; } else { all_ok = false; }
        }
        const midx_opt = _.find_matched_index(function);
        if (midx_opt == null) { verified.deinit(); return false; }
        const midx = midx_opt.?;
        if (all_ok) {
            _.matched.items[midx].verdict = .Accepted;
            _.matched.items[midx].references.deinit();
            _.matched.items[midx].references = move verified;
            return true;
        } else {
            verified.deinit();
            _.matched.items[midx].verdict = .Rejected;
            _.matched.items[midx].references.clearRetainingCapacity();
            return false;
        }
    }
    fn verify_reference(*_, function: FnId, reference: Reference, outer: OuterName): (KnownReference?)! {
        const symbol = switch (outer) { .Symbol s => s, else => return null };
        switch (reference) {
            .Holder => return KnownReference{ .Holder = HolderRef{ symbol: symbol } },
            .Helper helper => {
                if (_.is_loaded_from_another_file(symbol)) {
                    return KnownReference{ .Loaded = LoadedRef{ symbol: symbol, helper: helper } };
                }
                let values = _.values_of(symbol)?;
                defer values.~init();
                if (values.functions.items.len == 0) return null;
                for (held of values.functions.items) {
                    if (m := _.get_matched(held.definition)) {
                        if (m.entry.shape.helper() != helper) return null;
                    } else return null;
                }
                return KnownReference{
                    .Helper = HelperRef{ symbol: symbol, is_initialized_first: _.is_initialized_before(symbol, function) },
                };
            },
            .Global path => {
                const builtin_opt = find_global(path);
                if (builtin_opt == null) return null;
                if (!_.is_alias_of_global(symbol, path)) return null;
                return KnownReference{
                    .Global = GlobalRef{
                        symbol: symbol,
                        builtin: builtin_opt.?,
                        is_initialized_first: _.is_initialized_before(symbol, function),
                    },
                };
            },
        }
    }
    fn is_loaded_from_another_file(symbol: SymbolId): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        if (bound.binding_kind(symbol) == .Import) return true;
        const init_val = switch (bound.binding_initializer(hir, symbol)) { .Expression v => v, else => return false };
        let value = hir.skip_type_assertions(init_val);
        if (mk := hir.member_key(value)) {
            switch (mk.key) {
                .Name n => { if (n.eql(KNOWN_DEFAULT)) value = hir.skip_type_assertions(mk.object); },
                else => {},
            }
        }
        const site = switch (hir.expr(value).kind) { .Call c => c, else => return false };
        const callee = hir.skip_type_assertions(hir.call(site).callee);
        if (!bound.is_stable_binding(symbol)) return false;
        return switch (bound.binding(callee)) { .CommonJs cjs => cjs == .Require, else => false };
    }
    fn is_alias_of_global(symbol: SymbolId, path: []const ([]const u8)): bool {
        const recorded = _.file.bound.binding_stability_ignoring(symbol, true);
        if (def := _.find_definition(symbol)) {
            return !def.is_stored_again && recorded == .Stable && _.takes_global(symbol, def.value, path);
        }
        return false;
    }
    fn takes_global(symbol: SymbolId, value: ExprId, path: []const ([]const u8)): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        switch (bound.binding_initializer(hir, symbol)) {
            .PatternProperty pp => {
                if (path.len < pp.path.len) return false;
                const count = path.len - pp.path.len;
                const holder = path[0..count];
                const members = path[count..];
                let i: usize = 0;
                while (i < members.len) : (i += 1) {
                    if (!std.mem.eql(u8, _.file.atoms.bytes(pp.path[i]), members[i])) return false;
                }
                return names_global(_.file, value, holder);
            },
            else => return names_global(_.file, value, path),
        }
    }
    fn find_owner(function: FnId): SymbolId? {
        const hir = _.file.hir;
        const bound = _.file.bound;
        let current = switch (bound.fns[function.idx()].owner) {
            .Expr expression => expression,
            .Stmt => {
                const sym = bound.declared_symbol(Decl{ .Fn = function });
                return if (sym.is_none()) null else sym;
            },
            else => return null,
        };
        while (true) {
            const parent = switch (bound.parent_of_expr(current)) {
                .Expr p => p,
                .VarInit decl_id => {
                    const sym = bound.declared_symbol(Decl{ .Var = hir.var_decl(decl_id).pat });
                    return if (sym.is_none()) null else sym;
                },
                else => return null,
            };
            switch (hir.expr(parent).kind) {
                .Binary bin => { if (bin.op != .Or && bin.op != .And && bin.op != .Nullish && bin.op != .Comma) return null; },
                .Cond cond => { if (cond.test.eql(current)) return null; },
                .Call call_id => {
                    const call = hir.call(call_id);
                    if (!call.callee.eql(current) || !call.args.is_empty()) return null;
                },
                .Assign assign => {
                    if (assign.has_op || !assign.value.eql(current)) return null;
                    switch (hir.expr(assign.target).kind) {
                        .Ident => return switch (bound.binding(assign.target)) { .Symbol sym => sym, else => null },
                        else => return null,
                    }
                },
                else => {
                    if (op_inner := hir.type_assertion_operand(parent)) {
                        if (!op_inner.eql(current)) return null;
                    } else return null;
                },
            }
            current = parent;
        }
    }
    fn is_initialized_before(symbol: SymbolId, function: FnId): bool {
        const def_opt = _.find_definition(symbol);
        if (def_opt == null) return false;
        const def = def_opt.?;
        const hir = _.file.hir;
        const bound = _.file.bound;
        const written = switch (bound.fns[function.idx()].owner) { .Expr e => e, else => return false };
        if (def.statement == null) return false;
        const defined = def.statement.?;
        const created_opt = bound.statement_of_expr(written);
        if (created_opt == null) return false;
        const created = created_opt.?;
        const parent = bound.parent_of_stmt(defined);
        const created_parent = bound.parent_of_stmt(created);
        const same_parent = switch (parent) {
            .File => switch (created_parent) { .File => true, else => false },
            .FnBody fn_a => switch (created_parent) { .FnBody fn_b => fn_a.eql(fn_b), else => false },
            else => false,
        };
        if (!same_parent) return false;
        if (hir.stmt(defined).start < hir.stmt(created).start) return true;
        if (defined.eql(created)) {
            const is_var = switch (hir.stmt(defined).kind) { .Var => true, else => false };
            return is_var && hir.expr(def.value).end <= hir.expr(written).pos;
        }
        return false;
    }
    fn find_definition(symbol: SymbolId): Definition? {
        const hir = _.file.hir;
        const bound = _.file.bound;
        const stores = bound.stores_to(symbol);
        switch (bound.binding_initializer(hir, symbol)) {
            .Expression value => {
                let stored_again = false;
                for (st of stores) { if (!_.file.decisions.is_dead_expr(st.target)) { stored_again = true; break; } }
                return Definition{ value: value, statement: bound.statement_of_expr(value), is_stored_again: stored_again, is_taken_apart: false };
            },
            .PatternProperty pp => {
                let stored_again = false;
                for (st of stores) { if (!_.file.decisions.is_dead_expr(st.target)) { stored_again = true; break; } }
                return Definition{ value: pp.source, statement: bound.statement_of_expr(pp.source), is_stored_again: stored_again, is_taken_apart: true };
            },
            .Opaque => {
                if (bound.binding_kind(symbol) != .Var) return null;
                let first_store: Store? = null;
                for (st of stores) {
                    if (!_.file.decisions.is_dead_expr(st.target)) {
                        if (first_store != null) return null;
                        first_store = st;
                    }
                }
                if (first_store == null) return null;
                const store = first_store.?;
                if (store.kind != .Assign) return null;
                const assignment = switch (bound.parent_of_expr(store.target)) { .Expr a => a, else => return null };
                const assign = switch (hir.expr(assignment).kind) { .Assign a => a, else => return null };
                if (assign.has_op) return null;
                const statement = switch (bound.parent_of_expr(assignment)) { .Stmt s => s, else => return null };
                if (!assign.target.eql(store.target)) return null;
                return Definition{ value: assign.value, statement: statement, is_stored_again: false, is_taken_apart: false };
            },
            else => return null,
        }
    }
    fn is_undefined_this(expression: ExprId): bool {
        if (_.file.module_format != .Esm) return false;
        const is_this = switch (_.file.hir.expr(expression).kind) { .This => true, else => false };
        return is_this && is_in_statement_of_file(_.file.bound, expression);
    }
    fn is_call_of_require_factory(call_id: CallId): bool {
        const hir = _.file.hir;
        const callee = hir.skip_type_assertions(hir.call(call_id).callee);
        return switch (hir.expr(callee).kind) {
            .Fn function => {
                if (m := _.get_matched(function)) {
                    return switch (m.entry.shape) { .RequireFactoryPrefersRequire => true, else => false };
                }
                return false;
            },
            else => false,
        };
    }
    fn may_start_early(*_): bool {
        if (cached := _.may_start_early_cache) return cached;
        const val = _.file.module_format == .Esm
            && exports_function_declaration(_.file.hir, _.file.bound)
            && _.file.is_held_early_flag;
        _.may_start_early_cache = val;
        return val;
    }
    fn end_of_head(*_): u32 {
        if (cached := _.end_of_head_cache) return cached;
        let end_pos: u32 = 0;
        const hir = _.file.hir;
        for (raw_stmt of hir.raw_ids(hir.body)) { end_pos = hir.stmt(StmtId{ raw: raw_stmt }).loc_end; }
        _.end_of_head_cache = end_pos;
        return end_pos;
    }
    fn is_in_head(*_, def: Definition): bool {
        const hir = _.file.hir;
        if (def.statement == null) return false;
        const statement = def.statement.?;
        switch (_.file.bound.parent_of_stmt(statement)) {
            .File => {},
            .FnBody body => {
                const is_var = switch (hir.stmt(statement).kind) { .Var => true, else => false };
                return is_var && _.is_in_head_of_wrapped_body(body, def.value);
            },
            else => return false,
        }
        const eoh = _.end_of_head();
        return switch (hir.stmt(statement).kind) {
            .Var => hir.expr(def.value).pos < eoh,
            else => hir.stmt(statement).start <= eoh,
        };
    }

    /// The variable that holds the new exports of a module when a wrapper enters `body`.
    fn find_exports_of_wrapped_body(body: FnId): SymbolId? {
        const hir = _.file.hir;
        const bound = _.file.bound;
        const written = switch (bound.fns[body.idx()].owner) { .Expr e => e, else => return null };
        let argument = outermost_expr(hir, bound, written);
        let lies_in_literal = false;
        switch (bound.parent_of_expr(argument)) {
            .Prop prop_id => {
                const literal = bound.prop_owner[prop_id.idx()];
                const props = switch (hir.expr(literal).kind) { .Object list => list, else => return null };
                if (props.len != 1) return null;
                argument = outermost_expr(hir, bound, literal);
                lies_in_literal = true;
            },
            else => {},
        }
        const user = switch (bound.parent_of_expr(argument)) { .Expr u => u, else => return null };
        if (user.is_none()) return null;
        const call_id = switch (hir.expr(user).kind) { .Call c => c, else => return null };
        const call = hir.call(call_id);
        if (call.args.len != 1 || !hir.id_at_expr(call.args, 0).eql(argument)) return null;
        const wrapper = switch (bound.binding(hir.skip_type_assertions(call.callee))) { .Symbol sym => sym, else => return null };
        const function = switch (bound.binding_initializer(hir, wrapper)) {
            .Function f => f,
            .Expression v => switch (hir.expr(hir.skip_type_assertions(v)).kind) { .Fn f => f, else => return null },
            else => return null,
        };
        const matched_opt = _.get_matched(function);
        if (matched_opt == null) return null;
        const wshape = switch (matched_opt.?.entry.shape) { .Wrapper w => w, else => return null };
        let place: usize? = null;
        let idx: usize = 0;
        while (idx < wshape.arguments.len) : (idx += 1) {
            if (wshape.arguments[idx] == .Exports) { place = idx; break; }
        }
        if (place == null) return null;
        const pos = place.?;
        const body_params = hir.func(body).params;
        if (pos >= body_params.len) return null;
        const parameter = hir.param(body_params[pos]);
        const exports_sym = bound.declared_symbol(Decl{ .Param = parameter.pat });
        if (exports_sym.is_none()) return null;
        const is_ident_pat = switch (hir.pat(parameter.pat)) { .Ident => true, else => false };
        if (wshape.kind == .CommonJs
            && wshape.takes_literal == lies_in_literal
            && bound.is_stable_binding(wrapper)
            && is_ident_pat
            && parameter.default_expr.is_none()
            && !parameter.flags.contains(FindFlags.REST)
            && bound.is_stable_binding(exports_sym)
            && !bound.is_visible_to_eval(exports_sym))
        { return exports_sym; }
        return null;
    }
    fn is_in_head_of_wrapped_body(body: FnId, expression: ExprId): bool {
        if (_.find_exports_of_wrapped_body(body) == null) return false;
        const statements = switch (_.file.hir.func(body).body) { .Block list => list, else => return false };
        let end_pos: u32 = 0;
        for (raw_stmt of _.file.hir.raw_ids(statements)) { end_pos = _.file.hir.stmt(StmtId{ raw: raw_stmt }).loc_end; }
        return _.file.hir.expr(expression).pos < end_pos;
    }

    /// The `exports && exports.__exportStar` at the head of a module in a wrapper.
    fn reads_untouched_exports_of_wrapped_body(tested_raw: ExprId, member_raw: ExprId): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        const tested = hir.skip_type_assertions(tested_raw);
        const member = hir.skip_type_assertions(member_raw);
        const pm_opt = plain_member(hir, member);
        if (pm_opt == null) return false;
        const pm = pm_opt.?;
        const object = hir.skip_type_assertions(pm.object);
        const tested_is_ident = switch (hir.expr(tested).kind) { .Ident => true, else => false };
        const obj_is_ident = switch (hir.expr(object).kind) { .Ident => true, else => false };
        if (!tested_is_ident || !obj_is_ident) return false;
        const stmt_opt = bound.statement_of_expr(member);
        if (stmt_opt == null) return false;
        const body = switch (bound.parent_of_stmt(stmt_opt.?)) { .FnBody b => b, else => return false };
        const exports_opt = _.find_exports_of_wrapped_body(body);
        if (exports_opt == null) return false;
        const tested_sym = switch (bound.binding(tested)) { .Symbol s => s, else => return false };
        const obj_sym = switch (bound.binding(object)) { .Symbol s => s, else => return false };
        return tested_sym.eql(obj_sym)
            && obj_sym.eql(exports_opt.?)
            && is_absent_from_object_prototype(_.file.atoms, _.file.names_added_to_builtins, pm.name)
            && _.is_in_head_of_wrapped_body(body, member);
    }
    fn is_in_silent_head(*_, expression: ExprId): bool {
        let end_pos: u32 = 0;
        if (cached := _.end_of_silent_head_cache) {
            end_pos = cached;
        } else {
            for (raw_stmt of _.file.hir.raw_ids(_.file.hir.body)) {
                end_pos = _.file.hir.stmt(StmtId{ raw: raw_stmt }).loc_end;
            }
            _.end_of_silent_head_cache = end_pos;
        }
        return is_in_statement_of_file(_.file.bound, expression) && _.file.hir.expr(expression).pos < end_pos;
    }
    fn is_defined_in_head(*_, symbol: SymbolId): bool {
        if (_.may_start_early()) return false;
        if (def := _.find_definition(symbol)) return _.is_in_head(def);
        return false;
    }
    fn reads_untouched_exports(*_, this_expr: ExprId, member_raw: ExprId): bool {
        if (_.file.module_format == .Esm) return false;
        const hir = _.file.hir;
        const member = hir.skip_type_assertions(member_raw);
        const pm_opt = plain_member(hir, member);
        if (pm_opt == null) return false;
        const pm = pm_opt.?;
        return _.is_this_of_file(this_expr)
            && _.is_this_of_file(pm.object)
            && is_absent_from_object_prototype(_.file.atoms, _.file.names_added_to_builtins, pm.name)
            && _.is_in_silent_head(member);
    }
    fn is_this_of_file(expression: ExprId): bool {
        const expr_id = _.file.hir.skip_type_assertions(expression);
        const is_this = switch (_.file.hir.expr(expr_id).kind) { .This => true, else => false };
        return is_this && is_in_statement_of_file(_.file.bound, expr_id);
    }
    fn is_written_in(function: FnId, expression: ExprId): bool {
        const hir = _.file.hir;
        let start: u32 = 0;
        let end: u32 = 0;
        switch (_.file.bound.fns[function.idx()].owner) {
            .Expr owner => { start = hir.expr(owner).pos; end = hir.expr(owner).end; },
            .Stmt owner => { start = hir.stmt(owner).start; end = hir.stmt(owner).loc_end; },
            else => return false,
        }
        const pos = hir.expr(expression).pos;
        return pos >= start && pos < end;
    }
    fn collect_alternatives(
        *_,
        expression_raw: ExprId,
        drops_undefined: bool,
        alternatives: *std.array_list.Managed(Alternative),
        depth: u32,
    ): bool! {
        const hir = _.file.hir;
        if (_.file.decisions.is_dead_expr(expression_raw)) return false;
        if (depth >= 256) { alternatives.append(.Other)?; return true; }
        const expression = hir.skip_type_assertions(expression_raw);
        switch (hir.expr(expression).kind) {
            .Fn function => {
                alternatives.append(Alternative{ .Function = HeldFunction{ definition: function, closure: function } })?;
                return true;
            },
            .Binary bin => {
                if (bin.op == .And) {
                    if (_.is_undefined_this(hir.skip_type_assertions(bin.left))
                        || _.reads_untouched_exports(bin.left, bin.right)
                        || _.reads_untouched_exports_of_wrapped_body(bin.left, bin.right))
                    {
                        if (!drops_undefined) alternatives.append(.Undefined)?;
                        return false;
                    }
                    let of_left = std.array_list.Managed(Alternative).init(_.allocator);
                    defer of_left.deinit();
                    const reaches_right = _.collect_alternatives(bin.left, drops_undefined, *of_left, depth + 1)?;
                    for (held of of_left.items) {
                        switch (held) { .Function => {}, else => alternatives.append(held)? }
                    }
                    if (reaches_right) * = _.collect_alternatives(bin.right, drops_undefined, alternatives, depth + 1)?;
                    return reaches_right;
                }
                if (bin.op == .Or || bin.op == .Nullish) {
                    const left_ok = _.collect_alternatives(bin.left, true, alternatives, depth + 1)?;
                    const right_ok = _.collect_alternatives(bin.right, drops_undefined, alternatives, depth + 1)?;
                    return right_ok || left_ok;
                }
                if (bin.op == .Comma) return _.collect_alternatives(bin.right, drops_undefined, alternatives, depth + 1);
                alternatives.append(.Other)?;
                return true;
            },
            .Cond cond => {
                const br = hir.branches(cond.branches);
                const yes = _.collect_alternatives(br.yes, drops_undefined, alternatives, depth + 1)?;
                const no = _.collect_alternatives(br.no, drops_undefined, alternatives, depth + 1)?;
                return no || yes;
            },
            .Call call_id => {
                const call = hir.call(call_id);
                if (call.args.is_empty()) {
                    const callee = hir.skip_type_assertions(call.callee);
                    switch (hir.expr(callee).kind) {
                        .Fn definition => {
                            if (closure := _.returned_function(definition)) {
                                alternatives.append(Alternative{ .Function = HeldFunction{ definition: definition, closure: closure } })?;
                                return true;
                            }
                        },
                        else => {},
                    }
                }
                alternatives.append(.Other)?;
                return true;
            },
            else => { alternatives.append(.Other)?; return true; },
        }
    }
    fn returned_function(function: FnId): FnId? {
        const hir = _.file.hir;
        const statements = switch (hir.func(function).body) { .Block list => list, else => return null };
        const raw = hir.raw_ids(statements);
        if (raw.len == 0) return null;
        const value = switch (hir.stmt(StmtId{ raw: raw[raw.len - 1] }).kind) { .Return v => v, else => return null };
        if (_.file.bound.fns[function.idx()].returns.len != 1 || value.is_none()) return null;
        return switch (hir.expr(hir.skip_type_assertions(value)).kind) { .Fn returned => returned, else => null };
    }
    fn values_of(*_, symbol: SymbolId): BindingValues! {
        if (idx := _.find_binding_index(symbol)) return _.bindings.items[idx].value.clone(_.allocator);
        let values = _.compute_values(symbol)?;
        let copy = values.clone(_.allocator)?;
        errdefer copy.~init();
        _.bindings.append(SymBindingEntry{ key: symbol, value: move values })?;
        return move copy;
    }
    fn compute_values(*_, symbol: SymbolId): BindingValues! {
        const hir = _.file.hir;
        const bound = _.file.bound;
        switch (bound.binding_initializer(hir, symbol)) {
            .Function function => {
                if (!_.verify(function)?) return BindingValues.empty(_.allocator);
                const is_stable = bound.binding_stability_ignoring(symbol, false) == .Stable;
                const is_declaration = bound.binding_kind(symbol) == .Function;
                let fns = std.array_list.Managed(HeldFunction).init(_.allocator);
                errdefer fns.deinit();
                fns.append(HeldFunction{ definition: function, closure: function })?;
                return BindingValues{
                    functions: move fns,
                    certainty: if (is_stable && is_declaration) .Always else .MayHoldOtherValues,
                    holds_from_the_start: is_stable && is_declaration,
                    defined_by: null,
                };
            },
            else => {},
        }
        const def_opt = _.find_definition(symbol);
        if (def_opt == null) return BindingValues.empty(_.allocator);
        const def = def_opt.?;
        if (def.is_taken_apart) return BindingValues.empty(_.allocator);
        let alternatives = std.array_list.Managed(Alternative).init(_.allocator);
        defer alternatives.deinit();
        * = _.collect_alternatives(def.value, false, *alternatives, 0)?;
        let values = BindingValues.empty(_.allocator);
        errdefer values.~init();
        let has_other = def.is_stored_again;
        for (held of alternatives.items) {
            switch (held) {
                .Function h => {
                    if (_.verify(h.definition)?) { values.functions.append(h)?; } else { has_other = true; }
                },
                else => { has_other = true; },
            }
        }
        if (bound.binding_stability_ignoring(symbol, true) != .Stable) has_other = true;
        const bkind = bound.binding_kind(symbol);
        if (has_other) {
            values.certainty = .MayHoldOtherValues;
        } else if (bkind == .Let || bkind == .Const) {
            values.certainty = .Always;
        } else { values.certainty = .OnceInitialized; }
        values.holds_from_the_start = !has_other && !_.may_start_early() && _.is_in_head(def);
        values.defined_by = def.statement;
        return move values;
    }
    fn names_only_locked_globals(globals: []const ExprId): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        for (global_expr of globals) {
            const name = switch (hir.expr(global_expr).kind) { .Ident n => n, else => return false };
            const bname_opt = table.find_name(_.file.atoms.bytes(name));
            if (bname_opt == null) return false;
            const builtin_opt = table.global(bname_opt.?);
            if (builtin_opt == null) return false;
            let builtin = builtin_opt.?;
            if (!table.is_locked(builtin) || _.file.builtins.is_unlocked(builtin)) return false;
            let object = global_expr;
            while (true) {
                const parent = switch (bound.parent_of_expr(object)) { .Expr p => p, else => break };
                const mk_opt = hir.member_key(parent);
                if (mk_opt == null) break;
                const mk = mk_opt.?;
                if (!mk.object.eql(object)) break;
                const m_atom = switch (mk.key) { .Name mn => mn, else => break };
                const m_bname_opt = table.find_name(_.file.atoms.bytes(m_atom));
                if (m_bname_opt == null) break;
                const member = switch (table.member(builtin, m_bname_opt.?)) { .Found found => found, else => break };
                if (table.entry(member).mutability != .AlwaysLocked || _.file.builtins.is_unlocked(member)) return false;
                builtin = member;
                object = parent;
            }
        }
        return true;
    }
    fn finds_locked_members(shape: Shape): bool {
        return switch (shape) {
            .ExportStarOfKeysIfMissing => table.is_locked(.ArrayPrototypeForEach)
                && table.entry(.ArrayPrototypeForEach).mutability == .AlwaysLocked
                && !_.file.builtins.is_unlocked(.ArrayPrototypeForEach),
            else => true,
        };
    }
    fn is_fact(*_, reference: KnownReference): bool! {
        switch (reference) {
            .Helper href => {
                let values = _.values_of(href.symbol)?;
                defer values.~init();
                if (values.functions.items.len != 1) return false;
                const held = values.functions.items[0];
                const is_settled = values.holds_from_the_start
                    || (href.is_initialized_first && values.certainty != .MayHoldOtherValues);
                return is_settled && _.relies_on_facts(held.definition)?;
            },
            .Global gref => {
                return table.is_locked(gref.builtin)
                    && !_.file.builtins.is_unlocked(gref.builtin)
                    && (gref.is_initialized_first || _.is_defined_in_head(gref.symbol));
            },
            .Loaded => return false,
            .Holder => return true,
        }
    }
    fn relies_on_facts(*_, function: FnId): bool! {
        const idx_opt = _.find_matched_index(function);
        if (idx_opt == null) return false;
        const idx = idx_opt.?;
        if (known := _.matched.items[idx].relies_on_facts) return known;
        let refs_copy = std.array_list.Managed(KnownReference).init(_.allocator);
        defer refs_copy.deinit();
        refs_copy.appendSlice(_.matched.items[idx].references.items)?;
        let answer = _.matched.items[idx].verdict == .Accepted
            && _.finds_locked_members(_.matched.items[idx].entry.shape)
            && _.names_only_locked_globals(_.matched.items[idx].canonical.globals.items);
        if (answer) {
            for (kref of refs_copy.items) { if (!_.is_fact(kref)?) { answer = false; break; } }
        }
        if (midx := _.find_matched_index(function)) { _.matched.items[midx].relies_on_facts = answer; }
        return answer;
    }
    fn is_named_only_to_be_called(function: FnId): bool {
        const hir = _.file.hir;
        const bound = _.file.bound;
        const owner_opt = _.find_owner(function);
        if (owner_opt == null) return false;
        const owner = owner_opt.?;
        if (bound.is_visible_to_eval(owner) || exports_function_declaration(hir, bound)) return false;
        for (b of _.file.analysis.bindings_read_without_expression()) {
            switch (b) { .Symbol sym => { if (sym.eql(owner)) return false; }, else => {} }
        }
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const name = ExprId{ raw: u32(idx) };
            const is_ident = switch (hir.expr(name).kind) { .Ident => true, else => false };
            const is_owner = switch (bound.binding(name)) { .Symbol sym => sym.eql(owner), else => false };
            if (!is_ident || !is_owner || _.is_written_in(function, name)) continue;
            switch (bound.parent_of_expr(name)) {
                .Expr call_expr => {
                    switch (hir.expr(call_expr).kind) {
                        .Call site => { if (!hir.call(site).callee.eql(name)) return false; },
                        else => return false,
                    }
                },
                else => return false,
            }
        }
        return true;
    }
    fn finish(move _): FileHelpers! {
        const head_allows = !_.may_start_early();
        let only_called = std.array_list.Managed(FnId).init(_.allocator);
        defer only_called.deinit();
        let names_locked = std.array_list.Managed(FnId).init(_.allocator);
        defer names_locked.deinit();
        for (*m of _.matched.items) {
            if (m.verdict == .Accepted && m.entry.shape.replaces_itself()) {
                if (_.is_named_only_to_be_called(m.key)) only_called.append(m.key)?;
            }
            if (_.names_only_locked_globals(m.canonical.globals.items)) names_locked.append(m.key)?;
        }
        let functions_out = std.array_list.Managed(FnKnownEntry).init(_.allocator);
        errdefer { for (*e of functions_out.items) e.~init(); functions_out.deinit(); }
        for (*m of _.matched.items) {
            if (m.verdict != .Accepted) continue;
            let inner_copy = std.array_list.Managed(FnId).init(_.allocator);
            errdefer inner_copy.deinit();
            inner_copy.appendSlice(m.canonical.inner_functions.items)?;
            let refs_copy = std.array_list.Managed(KnownReference).init(_.allocator);
            errdefer refs_copy.deinit();
            refs_copy.appendSlice(m.references.items)?;
            const rof = m.relies_on_facts ?? false;
            const known = KnownFunction{
                shape: m.entry.shape,
                functions: move inner_copy,
                references: move refs_copy,
                relies_on_facts: rof,
                names_locked_globals: contains_fn(names_locked.items, m.key),
                is_named_only_to_be_called: contains_fn(only_called.items, m.key),
            };
            functions_out.append(FnKnownEntry{ key: m.key, value: move known })?;
        }
        sort_fn_entries(functions_out.items);
        let bindings_out = std.array_list.Managed(SymBindingEntry).init(_.allocator);
        errdefer { for (*b of bindings_out.items) b.~init(); bindings_out.deinit(); }
        for (*b of _.bindings.items) {
            if (b.value.functions.items.len == 0) continue;
            let vcopy = b.value.clone(_.allocator)?;
            bindings_out.append(SymBindingEntry{ key: b.key, value: move vcopy })?;
        }
        sort_sym_bindings(bindings_out.items);
        _.~init();
        return FileHelpers{
            functions_list: move functions_out,
            bindings_list: move bindings_out,
            imports_list: std.array_list.Managed(SymImportEntry).init(_.allocator),
            functions_may_run_early_flag: false,
            head_allows_reads_of_open_globals_flag: head_allows,
        };
    }
}
fn outermost_expr(hir: *const HirFile, bound: *const Bound, start: ExprId): ExprId {
    let expression = start;
    while (true) {
        const user = switch (bound.parent_of_expr(expression)) { .Expr u => u, else => return expression };
        if (op := hir.type_assertion_operand(user)) { if (op.eql(expression)) { expression = user; continue; } }
        return expression;
    }
}
