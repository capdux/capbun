// Source: bun-v1.5.0 src/aot/known_helpers/private_state.rs | Eco: decouple

import table from "../builtins/table.cp";
import find from "./find.cp";
import resolve from "./resolve.cp";

pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;
pub const Atom = find.Atom;
pub const Interner = find.Interner;
pub const SymbolId = find.SymbolId;
pub const ExprId = find.ExprId;
pub const StmtId = find.StmtId;
pub const FnId = find.FnId;
pub const CallId = find.CallId;
pub const PatId = find.PatId;
pub const VarDeclId = find.VarDeclId;
pub const FileId = find.FileId;
pub const IdList = find.IdList;
pub const BinOp = find.BinOp;
pub const Binding = find.Binding;
pub const BindingInitializer = find.BindingInitializer;
pub const BindingKind = find.BindingKind;
pub const BindingStability = find.BindingStability;
pub const Store = find.Store;
pub const StoreKind = find.StoreKind;
pub const FnOwner = find.FnOwner;
pub const FindParent = find.FindParent;
pub const Decision = find.Decision;
pub const FindDecisions = find.FindDecisions;
pub const PatKind = find.PatKind;
pub const Chain = resolve.Chain;
pub const NodeData = resolve.NodeData;
pub const ExportBinding = resolve.ExportBinding;
pub const ResolveInput = resolve.ResolveInput;
pub const PrivateFieldAccess = resolve.PrivateFieldAccess;
pub const PrivateStateKind = resolve.PrivateStateKind;
pub const PrivateStateRole = resolve.PrivateStateRole;
pub const PrivateStateSite = resolve.PrivateStateSite;
pub const resolve_private_field_call = resolve.resolve_private_field_call;

const METHODS_OF_COLLECTIONS: [6]BuiltinId = [
    .WeakSet,
    .WeakMapPrototypeGet,
    .WeakMapPrototypeHas,
    .WeakMapPrototypeSet,
    .WeakSetPrototypeAdd,
    .WeakSetPrototypeHas,
];

fn binary_search_u32(slice: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] < target) {
            lo = mid + 1;
        } else if (slice[mid] > target) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

pub fn replaces_method_of_collections(replaced: []const u32): bool {
    for (method of METHODS_OF_COLLECTIONS) {
        const canon_raw = u32(@intFromEnum(table.canonical_id(method)));
        const raw = u32(@intFromEnum(method));
        if (binary_search_u32(replaced, canon_raw) || binary_search_u32(replaced, raw)) {
            return true;
        }
    }
    return false;
}

// --- Core private_state.rs public types ---

pub struct ClassId {
    raw: u32 = 0,
    fn idx(): usize { return usize(_.raw); }
    fn eql(other: ClassId): bool { return _.raw == other.raw; }
}

pub union(enum) StateOwner {
    Class: ClassId,
    Function: FnId,

    fn eql(other: StateOwner): bool {
        return switch (_) {
            .Class a => switch (other) { .Class b => a.raw == b.raw, else => false },
            .Function a => switch (other) { .Function b => a.raw == b.raw, else => false },
        };
    }

    fn less_than(other: StateOwner): bool {
        return switch (_) {
            .Class a => switch (other) { .Class b => a.raw < b.raw, .Function => true },
            .Function a => switch (other) { .Class => false, .Function b => a.raw < b.raw },
        };
    }
}

pub struct PrivateState {
    symbol: SymbolId,
    kind: PrivateStateKind,
    owner: StateOwner,
    creation: ExprId,
}

pub struct SymIndexEntry {
    key: SymbolId,
    index: u32,
}

pub struct ExprIndexEntry {
    key: ExprId,
    index: u32,
}

pub struct ExprSiteEntry {
    key: ExprId,
    site: PrivateStateSite,
}

pub struct FilePrivateStates {
    states: std.array_list.Managed(PrivateState),
    by_symbol: std.array_list.Managed(SymIndexEntry),
    by_creation: std.array_list.Managed(ExprIndexEntry),
    sites: std.array_list.Managed(ExprSiteEntry),

    static fn empty(allocator: std.mem.Allocator): FilePrivateStates {
        return FilePrivateStates{
            states: std.array_list.Managed(PrivateState).init(allocator),
            by_symbol: std.array_list.Managed(SymIndexEntry).init(allocator),
            by_creation: std.array_list.Managed(ExprIndexEntry).init(allocator),
            sites: std.array_list.Managed(ExprSiteEntry).init(allocator),
        };
    }

    ~init() {
        _.states.deinit();
        _.by_symbol.deinit();
        _.by_creation.deinit();
        _.sites.deinit();
    }

    fn site(call: ExprId): PrivateStateSite? {
        const items = _.sites.items;
        if (items.len == 0) return null;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < call.raw) {
                lo = mid + 1;
            } else if (k > call.raw) {
                hi = mid;
            } else {
                return items[mid].site;
            }
        }
        return null;
    }

    fn state(symbol: SymbolId): PrivateState? {
        const items = _.by_symbol.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < symbol.raw) {
                lo = mid + 1;
            } else if (k > symbol.raw) {
                hi = mid;
            } else {
                return _.states.items[usize(items[mid].index)];
            }
        }
        return null;
    }

    fn created_by(creation: ExprId): PrivateState? {
        const items = _.by_creation.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].key.raw;
            if (k < creation.raw) {
                lo = mid + 1;
            } else if (k > creation.raw) {
                hi = mid;
            } else {
                return _.states.items[usize(items[mid].index)];
            }
        }
        return null;
    }

    fn states_of_owner(owner: StateOwner): []const PrivateState {
        const items = _.states.items;
        let start: usize = 0;
        while (start < items.len && items[start].owner.less_than(owner)) : (start += 1) {}
        let count: usize = 0;
        while (start + count < items.len && items[start + count].owner.eql(owner)) : (count += 1) {}
        return items[start..start + count];
    }
}

// --- Decoupled HIR / Bound / ModuleGraph view for private state analysis ---

pub enum PsUnOp: u8 { Void, PreInc, PreDec, PostInc, PostDec, Other }
pub enum PsFnKind: u8 { Constructor, Decl, Expr, Arrow, Method, Getter, Setter, Other }
pub union(enum) PsCodeUnit { Function: FnId, File: void, Other: void }

pub struct PsFlags {
    bits: u32 = 0,
    static const AMBIENT: u32 = 1;
    static const ACCESSOR: u32 = 2;
    fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
}

pub struct PsMemberId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct PsClassMember { flags: PsFlags }
pub struct PsClassDecl { flags: PsFlags, members: []const PsMemberId }
pub struct PsCall { callee: ExprId, args: IdList, chain: Chain }
pub struct PsBinary { op: BinOp, left: ExprId, right: ExprId }
pub struct PsUnary { op: PsUnOp, operand: ExprId }
pub struct PsAssign { has_op: bool, target: ExprId, value: ExprId }
pub struct PsPlainMember { object: ExprId, name: Atom }
pub struct PsVarDecl { pat: PatId }
pub struct PsScopeId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }

pub union(enum) PsExprKind {
    Ident: Atom,
    This: void,
    New: CallId,
    Call: CallId,
    Fn: FnId,
    Binary: PsBinary,
    Unary: PsUnary,
    Assign: PsAssign,
    Member: PsPlainMember,
    Spread: ExprId,
    TypeAssertion: ExprId,
    Other: void,
}

pub struct PsExpr { kind: PsExprKind }
pub union(enum) PsStmtKind { Expr: ExprId, Other: void }
pub struct PsStmt { kind: PsStmtKind }

pub struct PsHirFile {
    exprs: []const PsExpr,
    stmts: []const PsStmt,
    calls: []const PsCall,
    var_decls: []const PsVarDecl,
    pats: []const PatKind,
    classes: []const PsClassDecl,
    class_members: []const PsClassMember,
    fn_kinds: []const PsFnKind,
    id_pool: []const u32,

    fn expr(id: ExprId): PsExpr { return _.exprs[id.idx()]; }
    fn stmt(id: StmtId): PsStmt { return _.stmts[id.idx()]; }
    fn call(id: CallId): PsCall { return _.calls[id.idx()]; }
    fn var_decl(id: VarDeclId): PsVarDecl { return _.var_decls[id.idx()]; }
    fn pat(id: PatId): PatKind { return _.pats[id.idx()]; }
    fn class_decl(id: ClassId): PsClassDecl { return _.classes[id.idx()]; }
    fn class_member(id: PsMemberId): PsClassMember { return _.class_members[id.idx()]; }

    fn runtime_function_kind(id: FnId): PsFnKind {
        return if (id.idx() < _.fn_kinds.len) _.fn_kinds[id.idx()] else .Other;
    }

    fn raw_ids(list: IdList): []const u32 {
        const s = usize(list.start);
        const e = s + usize(list.len);
        if (e > _.id_pool.len) return [];
        return _.id_pool[s..e];
    }

    fn type_assertion_operand(id: ExprId): ExprId? {
        return switch (_.expr(id).kind) { .TypeAssertion inner => inner, else => null };
    }

    fn skip_type_assertions(id: ExprId): ExprId {
        let cur = id;
        while (true) {
            if (inner := _.type_assertion_operand(cur)) { cur = inner; } else return cur;
        }
    }

    fn plain_member(id: ExprId): PsPlainMember? {
        return switch (_.expr(id).kind) { .Member m => m, else => null };
    }
}

pub struct PsBoundFn {
    owner: FnOwner,
    class_id: ClassId?,
}

pub struct PsBound {
    fns: []const PsBoundFn,
    var_stmt: []const StmtId,
    expr_bindings: []const Binding,
    expr_parents: []const FindParent,
    stmt_parents: []const FindParent,
    expr_stmts: []const StmtId,
    expr_global: []const bool,
    expr_fixed_binding: []const bool,
    expr_evaluated_ident: []const bool,
    expr_dynamic_scope: []const bool,
    pat_dynamic_scope: []const bool,
    pat_init_bindings: []const Binding,
    symbol_kinds: []const BindingKind,
    symbol_stabilities: []const BindingStability,
    symbol_eval_visible: []const bool,
    symbol_initializers: []const BindingInitializer,
    symbol_stores: []const ([]const Store),
    symbol_scopes: []const PsScopeId,
    scope_code_units: []const PsCodeUnit,
    class_private_name_counts: []const usize,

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
    fn is_global_name(id: ExprId): bool { return id.idx() < _.expr_global.len && _.expr_global[id.idx()]; }
    fn has_fixed_binding(id: ExprId): bool { return id.idx() < _.expr_fixed_binding.len && _.expr_fixed_binding[id.idx()]; }
    fn is_evaluated_ident(id: ExprId): bool { return id.idx() < _.expr_evaluated_ident.len && _.expr_evaluated_ident[id.idx()]; }
    fn has_dynamic_lookup_scope_expr(id: ExprId): bool { return id.idx() < _.expr_dynamic_scope.len && _.expr_dynamic_scope[id.idx()]; }
    fn has_dynamic_lookup_scope_pat(id: PatId): bool { return id.idx() < _.pat_dynamic_scope.len && _.pat_dynamic_scope[id.idx()]; }
    fn initialized_binding(pat: PatId): Binding { return if (pat.idx() < _.pat_init_bindings.len) _.pat_init_bindings[pat.idx()] else .Free; }
    fn binding_kind(symbol: SymbolId): BindingKind { return if (usize(symbol.raw) < _.symbol_kinds.len) _.symbol_kinds[usize(symbol.raw)] else .Other; }
    fn binding_stability(symbol: SymbolId): BindingStability { return if (usize(symbol.raw) < _.symbol_stabilities.len) _.symbol_stabilities[usize(symbol.raw)] else .Unstable; }
    fn is_visible_to_eval(symbol: SymbolId): bool { return usize(symbol.raw) < _.symbol_eval_visible.len && _.symbol_eval_visible[usize(symbol.raw)]; }
    fn binding_initializer(symbol: SymbolId): BindingInitializer { return if (usize(symbol.raw) < _.symbol_initializers.len) _.symbol_initializers[usize(symbol.raw)] else .None; }
    fn stores_to(symbol: SymbolId): []const Store { return if (usize(symbol.raw) < _.symbol_stores.len) _.symbol_stores[usize(symbol.raw)] else []; }
    fn symbol_scope(symbol: SymbolId): PsScopeId { return if (usize(symbol.raw) < _.symbol_scopes.len) _.symbol_scopes[usize(symbol.raw)] else PsScopeId{ raw: 0 }; }
    fn code_unit(scope: PsScopeId): PsCodeUnit { return if (scope.idx() < _.scope_code_units.len) _.scope_code_units[scope.idx()] else .Other; }
    fn function_class(function: FnId): ClassId? { return if (function.idx() < _.fns.len) _.fns[function.idx()].class_id else null; }
    fn private_names_count(cls_id: ClassId): usize { return if (cls_id.idx() < _.class_private_name_counts.len) _.class_private_name_counts[cls_id.idx()] else 0; }
}

pub struct PsFileAnalysis {
    decisions: FindDecisions,
    read_without_expr: []const Binding,
    fn bindings_read_without_expression(): []const Binding { return _.read_without_expr; }
}

pub struct PsCompiledFile {
    analysis: PsFileAnalysis,
}

pub struct PsExportRecord {
    binding: ExportBinding,
}

pub struct PsWrappedCallback {
    file: FileId,
    function: FnId,
}

pub struct PsModuleRecords {
    has_records: []const bool,
    exports_by_file: []const ([]const PsExportRecord),
    wrapped_callbacks: []const PsWrappedCallback,

    fn has_record(file: FileId): bool {
        return file.idx() < _.has_records.len && _.has_records[file.idx()];
    }

    fn exports(file: FileId): []const PsExportRecord {
        return if (file.idx() < _.exports_by_file.len) _.exports_by_file[file.idx()] else [];
    }

    fn is_wrapped_callback(file: FileId, function: FnId): bool {
        for (cb of _.wrapped_callbacks) {
            if (cb.file.raw == file.raw && cb.function.eql(function)) return true;
        }
        return false;
    }
}

pub struct PsFiles {
    atoms: Interner,
    hirs: []const PsHirFile,
    bounds: []const PsBound,
    compiled_by_id: []const (PsCompiledFile?),

    fn hir(file: FileId): *const PsHirFile { const h = _.hirs; return &h[file.idx()]; }
    fn bound(file: FileId): *const PsBound { const b = _.bounds; return &b[file.idx()]; }
    fn compiled(file: FileId): PsCompiledFile? { return if (file.idx() < _.compiled_by_id.len) _.compiled_by_id[file.idx()] else null; }
}

pub struct PsInput {
    resolve_input: *const ResolveInput,
    files: *const PsFiles,
    module_records: *const PsModuleRecords,
}

// --- Internal candidate tracking & PrivateStateFinder ---

union(enum) Owner {
    Unknown: void,
    One: StateOwner,
    Several: void,
}

struct ExprRoleEntry {
    call: ExprId,
    role: PrivateStateRole,
}

struct FoundSite {
    call: ExprId,
    role: PrivateStateRole,
    defined: ExprId?,
}

struct HolderMatch {
    symbol: SymbolId,
    stored_name: ExprId?,
}

struct Candidate {
    symbol: SymbolId,
    kind: PrivateStateKind,
    creation: ExprId,
    stored_name: ExprId?,
    owner: Owner,
    sites: std.array_list.Managed(ExprRoleEntry),
    has_other_mention: bool,

    ~init() {
        _.sites.deinit();
    }
}

struct AcceptedPair {
    owner: StateOwner,
    candidate_index: usize,
}

pub fn find_in_file(
    allocator: std.mem.Allocator,
    input: *const PsInput,
    file: FileId,
): FilePrivateStates! {
    const compiled_opt = input.files.compiled(file);
    if (compiled_opt == null) return FilePrivateStates.empty(allocator);
    if (!input.module_records.has_record(file)) return FilePrivateStates.empty(allocator);
    for (method of METHODS_OF_COLLECTIONS) {
        if (table.entry(method).mutability != .AlwaysLocked) {
            return FilePrivateStates.empty(allocator);
        }
    }
    const compiled = compiled_opt.?;
    let finder = PrivateStateFinder{
        allocator: allocator,
        input: input,
        file: file,
        hir: input.files.hir(file),
        bound: input.files.bound(file),
        decisions: &compiled.analysis.decisions,
        candidates: std.array_list.Managed(Candidate).init(allocator),
    };
    errdefer finder.~init();
    let idx: usize = 0;
    while (idx < finder.hir.exprs.len) : (idx += 1) {
        const is_new = switch (finder.hir.exprs[idx].kind) { .New => true, else => false };
        if (is_new) {
            if (cand := finder.find_candidate(ExprId{ raw: u32(idx) })) {
                finder.candidates.append(move cand)?;
            }
        }
    }
    sort_candidates_by_symbol(finder.candidates.items);
    if (finder.candidates.items.len == 0) {
        finder.~init();
        return FilePrivateStates.empty(allocator);
    }
    finder.classify_mentions(&compiled.analysis)?;
    return finder.finish();
}

struct PrivateStateFinder {
    allocator: std.mem.Allocator,
    input: *const PsInput,
    file: FileId,
    hir: *const PsHirFile,
    bound: *const PsBound,
    decisions: *const FindDecisions,
    candidates: std.array_list.Managed(Candidate),

    ~init() {
        for (*c of _.candidates.items) c.~init();
        _.candidates.deinit();
    }

    fn find_candidate(creation: ExprId): Candidate? {
        const site = switch (_.hir.expr(creation).kind) { .New s => s, else => return null };
        if (_.decisions.is_dead_expr(creation)) return null;
        const kind_opt = _.find_created_kind(_.hir.call(site));
        if (kind_opt == null) return null;
        const holder_opt = _.find_holder(creation);
        if (holder_opt == null) return null;
        const holder = holder_opt.?;
        if (!_.is_only_value(holder.symbol, creation, holder.stored_name) || _.is_exported(holder.symbol)) {
            return null;
        }
        return Candidate{
            symbol: holder.symbol,
            kind: kind_opt.?,
            creation: creation,
            stored_name: holder.stored_name,
            owner: .Unknown,
            sites: std.array_list.Managed(ExprRoleEntry).init(_.allocator),
            has_other_mention: false,
        };
    }

    fn find_created_kind(site: PsCall): PrivateStateKind? {
        const name = switch (_.hir.expr(site.callee).kind) { .Ident n => n, else => return null };
        if (!site.args.is_empty()
            || !_.bound.is_global_name(site.callee)
            || _.decisions.decision(site.callee) != .Unknown)
        {
            return null;
        }
        const bname_opt = table.find_name(_.input.files.atoms.bytes(name));
        if (bname_opt == null) return null;
        const global_opt = table.global(bname_opt.?);
        if (global_opt == null) return null;
        return switch (global_opt.?) {
            .WeakMap => .Field,
            .WeakSet => .Brand,
            else => null,
        };
    }

    fn is_value_unused(expression: ExprId): bool {
        const hir = _.hir;
        let cur = expression;
        while (true) {
            const parent = switch (_.bound.parent_of_expr(cur)) {
                .Expr p => p,
                .Stmt statement => return switch (hir.stmt(statement).kind) { .Expr => true, else => false },
                else => return false,
            };
            switch (hir.expr(parent).kind) {
                .Binary bin => {
                    if (bin.op != .Comma) return false;
                    if (bin.left.eql(cur)) return true;
                    cur = parent;
                },
                .Unary un => return un.op == .Void,
                else => return false,
            }
        }
    }

    /// In a statement of the file, or of a function that is called in place there or handed to one.
    fn runs_once(start_expr: ExprId): bool {
        const hir = _.hir;
        const bound = _.bound;
        let expression = start_expr;
        while (true) {
            const stmt_opt = bound.statement_of_expr(expression);
            if (stmt_opt == null) return false;
            const function = switch (bound.parent_of_stmt(stmt_opt.?)) {
                .File => return true,
                .FnBody f => f,
                else => return false,
            };
            if (_.is_body_of_module(function)) return true;
            const written = switch (bound.fns[function.idx()].owner) { .Expr e => e, else => return false };
            let callee = written;
            while (true) {
                const parent = switch (bound.parent_of_expr(callee)) { .Expr p => p, else => break };
                if (op := hir.type_assertion_operand(parent)) {
                    if (op.eql(callee)) { callee = parent; continue; }
                }
                break;
            }
            const call = switch (bound.parent_of_expr(callee)) { .Expr c => c, else => return false };
            const site = switch (hir.expr(call).kind) { .Call s => s, else => return false };
            const called = hir.skip_type_assertions(hir.call(site).callee);
            const called_is_fn = switch (hir.expr(called).kind) { .Fn => true, else => false };
            if (!called.eql(written) && !called_is_fn) return false;
            expression = call;
        }
    }

    fn is_body_of_module(function: FnId): bool {
        return _.input.module_records.is_wrapped_callback(_.file, function);
    }

    fn find_holder(creation: ExprId): HolderMatch? {
        const hir = _.hir;
        const bound = _.bound;
        if (!_.runs_once(creation)) return null;
        switch (bound.parent_of_expr(creation)) {
            .VarInit declaration => {
                const name = hir.var_decl(declaration).pat;
                const is_ident = switch (hir.pat(name)) { .Ident => true, else => false };
                const is_name = is_ident && !bound.has_dynamic_lookup_scope_pat(name);
                if (!is_name) return null;
                return switch (bound.initialized_binding(name)) {
                    .Symbol sym => HolderMatch{ symbol: sym, stored_name: null },
                    else => null,
                };
            },
            .Expr assignment => {
                const assign = switch (hir.expr(assignment).kind) { .Assign a => a, else => return null };
                if (assign.has_op) return null;
                const is_ident = switch (hir.expr(assign.target).kind) { .Ident => true, else => false };
                const is_name = is_ident && !bound.has_dynamic_lookup_scope_expr(assign.target);
                if (!assign.value.eql(creation) || !is_name || !_.is_value_unused(assignment)) return null;
                return switch (bound.binding(assign.target)) {
                    .Symbol sym => HolderMatch{ symbol: sym, stored_name: assign.target },
                    else => null,
                };
            },
            else => return null,
        }
    }

    fn is_only_value(symbol: SymbolId, creation: ExprId, stored_name: ExprId?): bool {
        const bound = _.bound;
        const bkind = bound.binding_kind(symbol);
        const is_variable = bkind == .Var || bkind == .Let || bkind == .Const;
        if (!is_variable || bound.binding_stability(symbol) != .Stable || bound.is_visible_to_eval(symbol)) {
            return false;
        }
        const stores = bound.stores_to(symbol);
        const initializer = bound.binding_initializer(symbol);
        if (name := stored_name) {
            let first_store: Store? = null;
            for (st of stores) {
                if (!_.decisions.is_dead_expr(st.target)) {
                    if (first_store != null) return false;
                    first_store = st;
                }
            }
            if (first_store == null) return false;
            const store = first_store.?;
            const is_opaque = switch (initializer) { .Opaque => true, else => false };
            return store.target.eql(name) && store.kind == .Assign && is_opaque;
        } else {
            for (st of stores) {
                if (!_.decisions.is_dead_expr(st.target)) return false;
            }
            return switch (initializer) { .Expression e => e.eql(creation), else => false };
        }
    }

    fn is_exported(symbol: SymbolId): bool {
        for (exp of _.input.module_records.exports(_.file)) {
            switch (exp.binding) {
                .Variable variable => {
                    if (variable.file.raw == _.file.raw && variable.id.eql(symbol)) return true;
                },
                else => {},
            }
        }
        return false;
    }

    fn find_candidate_by_symbol(symbol: SymbolId): usize? {
        const items = _.candidates.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const k = items[mid].symbol.raw;
            if (k < symbol.raw) {
                lo = mid + 1;
            } else if (k > symbol.raw) {
                hi = mid;
            } else {
                return mid;
            }
        }
        return null;
    }

    fn classify_mentions(*_, analysis: *const PsFileAnalysis)! {
        let index: usize = 0;
        while (index < _.hir.exprs.len) : (index += 1) {
            const mention = ExprId{ raw: u32(index) };
            const is_ident = switch (_.hir.expr(mention).kind) { .Ident => true, else => false };
            if (!is_ident || !_.bound.is_evaluated_ident(mention) || _.decisions.is_dead_expr(mention)) {
                continue;
            }
            const symbol = switch (_.bound.binding(mention)) { .Symbol s => s, else => continue };
            if (cand_idx := _.find_candidate_by_symbol(symbol)) {
                _.classify_mention(cand_idx, mention)?;
            }
        }
        for (binding of analysis.bindings_read_without_expression()) {
            switch (binding) {
                .Symbol symbol => {
                    if (cand_idx := _.find_candidate_by_symbol(symbol)) {
                        _.candidates.items[cand_idx].has_other_mention = true;
                    }
                },
                else => {},
            }
        }
    }

    fn classify_mention(*_, cand_idx: usize, mention: ExprId)! {
        const kind = _.candidates.items[cand_idx].kind;
        if (sn := _.candidates.items[cand_idx].stored_name) {
            if (sn.eql(mention)) return;
        }
        const is_looked_up = !_.bound.has_fixed_binding(mention);
        const found_opt = _.find_site(mention, kind)?;
        if (is_looked_up || found_opt == null) {
            _.candidates.items[cand_idx].has_other_mention = true;
            return;
        }
        const found = found_opt.?;
        let constructed: StateOwner? = null;
        if (obj := found.defined) {
            constructed = _.find_constructed_owner(obj);
        }
        _.candidates.items[cand_idx].sites.append(ExprRoleEntry{ call: found.call, role: found.role })?;
        if (owner_found := constructed) {
            switch (_.candidates.items[cand_idx].owner) {
                .Unknown => { _.candidates.items[cand_idx].owner = Owner{ .One = owner_found }; },
                .One existing => {
                    if (!existing.eql(owner_found)) {
                        _.candidates.items[cand_idx].owner = .Several;
                    }
                },
                .Several => {},
            }
        }
    }

    /// The call that names the state, and the object to which it adds the state.
    fn find_site(mention: ExprId, kind: PrivateStateKind): (FoundSite?)! {
        if (mc := _.find_method_call(mention, kind)) {
            const site = switch (_.hir.expr(mc.call).kind) { .Call s => s, else => return null };
            const args = _.hir.raw_ids(_.hir.call(site).args);
            let defined: ExprId? = null;
            if (mc.role == .Definition && args.len > 0) {
                defined = ExprId{ raw: args[0] };
            }
            return FoundSite{ call: mc.call, role: mc.role, defined: defined };
        }
        return _.find_helper_call(mention, kind);
    }

    fn find_method_call(mention: ExprId, kind: PrivateStateKind): ExprRoleEntry? {
        const hir = _.hir;
        const bound = _.bound;
        const method = switch (bound.parent_of_expr(mention)) { .Expr m => m, else => return null };
        const pm_opt = hir.plain_member(method);
        if (pm_opt == null) return null;
        const pm = pm_opt.?;
        const call = switch (bound.parent_of_expr(method)) { .Expr c => c, else => return null };
        const site_id = switch (hir.expr(call).kind) { .Call s => s, else => return null };
        const site = hir.call(site_id);
        const defining_method: BuiltinId = if (kind == .Field) .WeakMapPrototypeSet else .WeakSetPrototypeAdd;
        const argument_count: u32 = if (kind == .Field) 2 else 1;
        const bname_opt = table.find_name(_.input.files.atoms.bytes(pm.name));
        if (bname_opt == null) return null;
        const bname = bname_opt.?;
        let has_spread = false;
        for (raw_arg of hir.raw_ids(site.args)) {
            switch (hir.expr(ExprId{ raw: raw_arg }).kind) { .Spread => { has_spread = true; break; }, else => {} }
        }
        if (!pm.object.eql(mention) || !site.callee.eql(method) || site.chain != .No || has_spread) {
            return null;
        }
        if (bname == table.entry(.WeakMapPrototypeHas).name) {
            return if (site.args.len == 1) ExprRoleEntry{ call: call, role: .Test } else null;
        }
        if (bname == table.entry(defining_method).name && site.args.len == argument_count && _.is_value_unused(call)) {
            return ExprRoleEntry{ call: call, role: .Definition };
        }
        return null;
    }

    fn find_helper_call(mention: ExprId, kind: PrivateStateKind): (FoundSite?)! {
        const hir = _.hir;
        const call = switch (_.bound.parent_of_expr(mention)) { .Expr c => c, else => return null };
        const site_id = switch (hir.expr(call).kind) { .Call s => s, else => return null };
        const helper_opt = resolve_private_field_call(_.allocator, _.input.resolve_input, _.file, call)?;
        if (helper_opt == null) return null;
        let helper_call = helper_opt.?;
        defer helper_call.~init();
        const raw_args = hir.raw_ids(hir.call(site_id).args);
        if (!helper_call.supports_private_state(kind)
            || helper_call.state >= raw_args.len
            || raw_args[helper_call.state] != mention.raw)
        {
            return null;
        }
        const access_opt = helper_call.access(kind);
        if (access_opt == null) return null;
        switch (access_opt.?) {
            .Add => {
                const defined: ExprId? = if (helper_call.receiver < raw_args.len)
                    ExprId{ raw: raw_args[helper_call.receiver] }
                else
                    null;
                return FoundSite{ call: call, role: .HelperArgument, defined: defined };
            },
            .Update => {
                if (_.is_stepped_member(call)) {
                    return FoundSite{ call: call, role: .Update, defined: null };
                }
                return null;
            },
            else => return FoundSite{ call: call, role: .HelperArgument, defined: null },
        }
    }

    /// `call._++`
    fn is_stepped_member(call: ExprId): bool {
        const hir = _.hir;
        const bound = _.bound;
        const member = switch (bound.parent_of_expr(call)) { .Expr m => m, else => return false };
        const pm_opt = hir.plain_member(member);
        if (pm_opt == null) return false;
        const pm = pm_opt.?;
        const update = switch (bound.parent_of_expr(member)) { .Expr u => u, else => return false };
        if (!pm.object.eql(call) || !std.mem.eql(u8, _.input.files.atoms.bytes(pm.name), "_")) return false;
        return switch (hir.expr(update).kind) {
            .Unary un => un.op == .PreInc || un.op == .PreDec || un.op == .PostInc || un.op == .PostDec,
            else => false,
        };
    }

    fn enclosing_function(expression: ExprId): FnId? {
        const bound = _.bound;
        let parent = bound.parent_of_expr(expression);
        while (true) {
            switch (parent) {
                .Expr e => { parent = bound.parent_of_expr(e); },
                .Stmt s => {
                    if (s.is_none()) return null;
                    parent = bound.parent_of_stmt(s);
                },
                .VarInit decl_id => {
                    parent = FindParent{ .Stmt = bound.var_stmt[decl_id.idx()] };
                },
                .FnBody f => return f,
                else => return null,
            }
        }
    }

    fn can_own_states(owner: StateOwner): bool {
        const hir = _.hir;
        const bound = _.bound;
        const cls_id = switch (owner) { .Class c => c, .Function => return true };
        const cls = hir.class_decl(cls_id);
        if (cls.flags.contains(PsFlags.AMBIENT) || bound.private_names_count(cls_id) != 0) return false;
        for (member of cls.members) {
            if (hir.class_member(member).flags.contains(PsFlags.ACCESSOR)) return false;
        }
        return true;
    }

    /// The class or the function that adds state to `this`, or to the variable that holds its result of `super`.
    fn find_constructed_owner(object: ExprId): StateOwner? {
        const hir = _.hir;
        const bound = _.bound;
        const fn_opt = _.enclosing_function(object);
        if (fn_opt == null) return null;
        const function = fn_opt.?;
        let is_this = false;
        switch (hir.expr(object).kind) {
            .This => { is_this = true; },
            .Ident => {
                const symbol = switch (bound.binding(object)) { .Symbol s => s, else => return null };
                const scope = bound.symbol_scope(symbol);
                const is_variable = bound.binding_kind(symbol) == .Var;
                const in_same_fn = switch (bound.code_unit(scope)) {
                    .Function f => f.eql(function),
                    else => false,
                };
                if (!is_variable || !in_same_fn) return null;
                is_this = false;
            },
            else => return null,
        }
        return switch (hir.runtime_function_kind(function)) {
            .Constructor => {
                if (!is_this) return null;
                if (cls_id := bound.function_class(function)) return StateOwner{ .Class = cls_id };
                return null;
            },
            .Decl, .Expr => StateOwner{ .Function = function },
            else => null,
        };
    }

    fn finish(move _): FilePrivateStates! {
        let accepted = std.array_list.Managed(AcceptedPair).init(_.allocator);
        defer accepted.deinit();
        let ci: usize = 0;
        while (ci < _.candidates.items.len) : (ci += 1) {
            const cand = &_.candidates.items[ci];
            switch (cand.owner) {
                .One owner => {
                    if (!cand.has_other_mention && _.can_own_states(owner)) {
                        accepted.append(AcceptedPair{ owner: owner, candidate_index: ci })?;
                    }
                },
                else => {},
            }
        }
        sort_accepted(accepted.items, _.candidates.items);
        let states = std.array_list.Managed(PrivateState).init(_.allocator);
        errdefer states.deinit();
        let sites = std.array_list.Managed(ExprSiteEntry).init(_.allocator);
        errdefer sites.deinit();
        for (pair of accepted.items) {
            const cand = &_.candidates.items[pair.candidate_index];
            states.append(PrivateState{
                symbol: cand.symbol,
                kind: cand.kind,
                owner: pair.owner,
                creation: cand.creation,
            })?;
            for (s of cand.sites.items) {
                sites.append(ExprSiteEntry{
                    key: s.call,
                    site: PrivateStateSite{ state: cand.symbol, kind: cand.kind, role: s.role },
                })?;
            }
        }
        let by_symbol = std.array_list.Managed(SymIndexEntry).init(_.allocator);
        errdefer by_symbol.deinit();
        let by_creation = std.array_list.Managed(ExprIndexEntry).init(_.allocator);
        errdefer by_creation.deinit();
        let si: usize = 0;
        while (si < states.items.len) : (si += 1) {
            by_symbol.append(SymIndexEntry{ key: states.items[si].symbol, index: u32(si) })?;
            by_creation.append(ExprIndexEntry{ key: states.items[si].creation, index: u32(si) })?;
        }
        sort_sym_index(by_symbol.items);
        sort_expr_index(by_creation.items);
        sort_expr_sites(sites.items);
        _.~init();
        return FilePrivateStates{
            states: move states,
            by_symbol: move by_symbol,
            by_creation: move by_creation,
            sites: move sites,
        };
    }
}

fn sort_candidates_by_symbol(items: []Candidate) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && items[j - 1].symbol.raw > items[j].symbol.raw) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}

fn accepted_less(a: AcceptedPair, b: AcceptedPair, candidates: []const Candidate): bool {
    if (a.owner.less_than(b.owner)) return true;
    if (b.owner.less_than(a.owner)) return false;
    return candidates[a.candidate_index].symbol.raw < candidates[b.candidate_index].symbol.raw;
}

fn sort_accepted(items: []AcceptedPair, candidates: []const Candidate) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && accepted_less(key, items[j - 1], candidates)) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn sort_sym_index(items: []SymIndexEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].key.raw > key.key.raw || (items[j - 1].key.raw == key.key.raw && items[j - 1].index > key.index))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn sort_expr_index(items: []ExprIndexEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].key.raw > key.key.raw || (items[j - 1].key.raw == key.key.raw && items[j - 1].index > key.index))) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn sort_expr_sites(items: []ExprSiteEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].key.raw > key.key.raw) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}
