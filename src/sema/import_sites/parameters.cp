// Source: bun-v1.5.0 src/sema/import_sites/parameters.rs | Eco: standalone
//! Traces exported names and call-site argument values passed to function parameters.

pub type Atom = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type PatId = u32;
pub type ParamId = u32;
pub type PropId = u32;
pub type StmtId = u32;
pub type SymbolId = u32;
pub type TableId = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_REST: u32 = 1 << 1;
pub const FN_FLAG_USES_ARGUMENTS: u32 = 1 << 0;
pub const FN_FLAG_HAS_DIRECT_EVAL: u32 = 1 << 1;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct ExportEntry { name: Atom = NONE_ID, symbol: SymbolId = NONE_ID }
pub struct AnnexBFn { function: FnId = NONE_ID }
pub struct PatPropParent { parent: PatId = NONE_ID, property: PropId = NONE_ID }
pub struct FnParamPlace { function: FnId = NONE_ID, place: usize = 0 }
pub enum BindingStability: u8 { Stable, NotInitializedOnce, Unstable }
pub enum FnKind: u8 { Decl, Expr, Arrow, Other }
pub union(enum) Binding { Free, Symbol: SymbolId, Other }
pub union(enum) FnOwner { Expr: ExprId, Other }
pub union(enum) Parent { VarInit: u32, Expr: ExprId, Other }
pub union(enum) PatParent { None, Param: ParamId, Prop: PatPropParent, Elem, Var }
pub union(enum) PatKind { Ident: Atom, Other }
pub union(enum) PropKey { Name: Atom, Other }
pub union(enum) StmtKind { ExportDefault: ExprId, Other }
pub union(enum) NodeData { Expr: ExprId, Pat: PatId }
pub union(enum) ExprKind { Ident: Atom, Fn: FnId, Call: u32, Spread, AssignPlain: ExprId, Other }
pub union(enum) Decl { Fn: FnId, Var: PatId, Param: PatId, ExportSpec: u32, ExportExpr: StmtId, ExportsProperty: ExprId, Other: u32 }

pub struct FnInfo { kind: FnKind = .Other, name: Atom = NONE_ID, params: IdSpan = IdSpan{} }
pub struct ParamInfo { flags: u32 = 0, default_expr: ExprId = NONE_ID }
pub struct PropInfo { is_rest: bool = false, default_expr: ExprId = NONE_ID }
pub struct CallInfo { callee: ExprId = NONE_ID, args: IdSpan = IdSpan{} }
pub struct ExportSpecInfo { export_id: u32 = NONE_ID }
pub struct ExportInfo { has_module_specifier: bool = false }
pub struct SymbolInfo { name: Atom = NONE_ID, exports: TableId = NONE_ID, decls: IdSpan = IdSpan{} }

pub const SkipTypeAssertFn = *const fn (*const void!, ExprId) ExprId;
pub const RuntimeBindingKeyFn = *const fn (*const void!, PropId) PropKey;
pub const ModifierFlagsFn = *const fn (*const void!, Decl) u32;
pub const IsNamedByExportFn = *const fn (*const void!, SymbolId) bool;
pub const TableFn = *const fn (*const void!, TableId) []const ExportEntry;
pub const BindingFn = *const fn (*const void!, ExprId) Binding;
pub const ExportedBindingFn = *const fn (*const void!, u32) Binding;
pub const InitializedBindingFn = *const fn (*const void!, PatId) Binding;
pub const DeclaredSymFn = *const fn (*const void!, Decl) SymbolId;
pub const IsStableFn = *const fn (*const void!, SymbolId) bool;
pub const BindingStabilityFn = *const fn (*const void!, SymbolId) BindingStability;
pub const HasStoresFn = *const fn (*const void!, SymbolId) bool;
pub const IsVisibleToEvalFn = *const fn (*const void!, SymbolId) bool;
pub const HasDynLookupFn = *const fn (*const void!, NodeData) bool;
pub const ParentOfExprFn = *const fn (*const void!, ExprId) Parent;
pub const FnFlagsFn = *const fn (*const void!, FnId) u32;
pub const IsEvalIdentFn = *const fn (*const void!, ExprId) bool;
pub const IsDeadExprFn = *const fn (*const void!, ExprId) bool;
pub const FindWrittenFn = *const fn (*const void!, Atom, *VecBuf<ExprId>) void;

pub struct HirFileView {
    ctx: *const void!, fns: []const FnInfo = [], params: []const ParamInfo = [],
    props: []const PropInfo = [], pats: []const PatKind = [], stmts: []const StmtKind = [],
    exprs: []const ExprKind = [], calls: []const CallInfo = [], id_pool: []const ExprId = [],
    var_decl_pats: []const PatId = [], export_specs: []const ExportSpecInfo = [],
    exports: []const ExportInfo = [], skip_type_assertions: SkipTypeAssertFn,
    runtime_binding_key: RuntimeBindingKeyFn,
}

pub struct BoundView {
    ctx: *const void!, file_symbol: SymbolId = 0, symbols: []const SymbolInfo = [],
    decl_pool: []const Decl = [], fn_owners: []const FnOwner = [], pat_parent: []const PatParent = [],
    param_fn: []const FnId = [], annex_b_functions: []const AnnexBFn = [],
    modifier_flags: ModifierFlagsFn, is_named_by_export: IsNamedByExportFn, table_fn: TableFn,
    binding_fn: BindingFn, exported_binding: ExportedBindingFn, initialized_binding: InitializedBindingFn,
    declared_symbol: DeclaredSymFn, is_stable_binding: IsStableFn, binding_stability: BindingStabilityFn,
    has_stores_to: HasStoresFn, is_visible_to_eval: IsVisibleToEvalFn, has_dynamic_lookup: HasDynLookupFn,
    parent_of_expr: ParentOfExprFn, function_flags: FnFlagsFn, is_evaluated_ident: IsEvalIdentFn,
}

pub struct DecisionsView { ctx: *const void!, is_dead_expr: IsDeadExprFn }

pub fn isExported(hir: HirFileView, bound: BoundView, symbol: SymbolId): bool {
    * = hir;
    const range = bound.symbols[symbol].decls;
    let i = range.start;
    const end = range.start + range.len;
    while (i < end) : (i += 1) {
        if ((bound.modifier_flags(bound.ctx, bound.decl_pool[i]) & FLAG_EXPORT) != 0) return true;
    }
    return bound.is_named_by_export(bound.ctx, symbol);
}

pub struct PlaceEntry { key: u32 = NONE_ID, place: u32 = 0 }

pub struct ExportedNames {
    of_functions: VecBuf<PlaceEntry> = VecBuf<PlaceEntry>{},
    of_patterns: VecBuf<PlaceEntry> = VecBuf<PlaceEntry>{},
    of_local_names: VecBuf<PlaceEntry> = VecBuf<PlaceEntry>{},
    ~init() { _.of_functions.~init(); _.of_patterns.~init(); _.of_local_names.~init(); }

    static fn init(hir: HirFileView, bound: BoundView): ExportedNames {
        let names = ExportedNames{};
        const exports = bound.table_fn(bound.ctx, bound.symbols[bound.file_symbol].exports);
        let place: u32 = 0;
        while (place < exports.len) : (place += 1) {
            const sym = exports[place].symbol;
            const range = bound.symbols[sym].decls;
            let i = range.start;
            const end = range.start + range.len;
            while (i < end) : (i += 1) { names.note(hir, bound, bound.decl_pool[i], place); }
        }
        return move names;
    }

    fn note(*_, hir: HirFileView, bound: BoundView, declaration: Decl, place: u32) {
        let value: ExprId = NONE_ID;
        switch (declaration) {
            .Fn declared => { _.of_functions.push(PlaceEntry{ key: declared, place: place }); return; },
            .Var pattern => { _.of_patterns.push(PlaceEntry{ key: pattern, place: place }); return; },
            .ExportSpec spec => {
                if (!hir.exports[hir.export_specs[spec].export_id].has_module_specifier) {
                    switch (bound.exported_binding(bound.ctx, spec)) {
                        .Symbol local => _.of_local_names.push(PlaceEntry{ key: local, place: place }),
                        else => {},
                    }
                }
                return;
            },
            .ExportExpr stmt => switch (hir.stmts[stmt]) { .ExportDefault v => value = v, .Other => { return; } },
            .ExportsProperty assign => switch (hir.exprs[assign]) { .AssignPlain v => value = v, else => { return; } },
            else => { return; },
        }
        const unwrapped = hir.skip_type_assertions(hir.ctx, value);
        switch (hir.exprs[unwrapped]) {
            .Fn written => _.of_functions.push(PlaceEntry{ key: written, place: place }),
            .Ident => switch (bound.binding_fn(bound.ctx, unwrapped)) {
                .Symbol local => _.of_local_names.push(PlaceEntry{ key: local, place: place }),
                else => {},
            },
            else => {},
        }
    }
}

fn collectPlaces(entries: []const PlaceEntry, key: u32, out: *VecBuf<u32>) {
    for (entry of entries) { if (entry.key == key) out.push(entry.place); }
}

pub fn findNamesExportedFor(hir: HirFileView, bound: BoundView, exported: ExportedNames, function: FnId, find_written_ctx: *const void!, find_written: FindWrittenFn, out: *VecBuf<Atom>) {
    let local: SymbolId? = null;
    if (name := findNameOf(hir, bound, function, find_written_ctx, find_written)) {
        if (name != NONE_ID && bound.is_stable_binding(bound.ctx, name) && !bound.is_visible_to_eval(bound.ctx, name)) local = name;
    }
    let initialized: PatId? = null;
    switch (bound.fn_owners[function]) {
        .Expr expr => switch (bound.parent_of_expr(bound.ctx, expr)) {
            .VarInit decl_id => initialized = hir.var_decl_pats[decl_id],
            else => {},
        },
        .Other => {},
    }
    let places = VecBuf<u32>{};
    collectPlaces(exported.of_functions.slice(), function, *places);
    if (pat := initialized) collectPlaces(exported.of_patterns.slice(), pat, *places);
    if (sym := local) collectPlaces(exported.of_local_names.slice(), sym, *places);
    const sort_ctx: void = undefined;
    std.mem.sortUnstable(u32, places.sliceMut(), sort_ctx, std.sort.asc(u32));
    const exports = bound.table_fn(bound.ctx, bound.symbols[bound.file_symbol].exports);
    let prev: u32 = NONE_ID;
    for (p of places.slice()) { if (p != prev) { out.push(exports[p].name); prev = p; } }
}

pub struct KeyPath {
    items: [8]Atom = [ 0, 0, 0, 0, 0, 0, 0, 0 ], len: usize = 0,
    fn isEmpty(): bool { return _.len == 0; }
    fn push(*_, key: Atom): bool {
        if (_.len >= _.items.len) return false;
        _.items[_.len] = key; _.len += 1; return true;
    }
    fn reverse(*_) {
        let i: usize = 0;
        while (i < _.len / 2) : (i += 1) {
            const tmp = _.items[i];
            _.items[i] = _.items[_.len - 1 - i];
            _.items[_.len - 1 - i] = tmp;
        }
    }
}

pub struct ParameterPlace { function: FnId = NONE_ID, place: usize = 0, path: KeyPath = KeyPath{} }

pub fn findParameterNamed(hir: HirFileView, bound: BoundView, mention: ExprId): FnParamPlace? {
    const found_opt = findParameterKeyPath(hir, bound, mention);
    if (found_opt == null) return null;
    const found = found_opt.?;
    if (!found.path.isEmpty()) return null;
    return FnParamPlace{ function: found.function, place: found.place };
}

pub fn findParameterKeyPath(hir: HirFileView, bound: BoundView, mention: ExprId): ParameterPlace? {
    const param = switch (bound.binding_fn(bound.ctx, mention)) { .Symbol s => s, else => return null };
    const found_opt = findParameterPlace(hir, bound, mention);
    if (found_opt == null) return null;
    const stab = bound.binding_stability(bound.ctx, param);
    const settled = (stab == .Stable || stab == .NotInitializedOnce) && !bound.has_stores_to(bound.ctx, param);
    return if (settled) found_opt.? else null;
}

pub fn findParameterPlace(hir: HirFileView, bound: BoundView, mention: ExprId): ParameterPlace? {
    const param = switch (bound.binding_fn(bound.ctx, mention)) { .Symbol s => s, else => return null };
    const decls = bound.symbols[param].decls;
    if (decls.len != 1) return null;
    let pattern = switch (bound.decl_pool[decls.start]) { .Param p => p, else => return null };
    let path = KeyPath{};
    let id: ParamId = NONE_ID;
    while (true) {
        switch (bound.pat_parent[pattern]) {
            .Param pid => { id = pid; break; },
            .Prop pp => {
                const key = switch (hir.runtime_binding_key(hir.ctx, pp.property)) { .Name k => k, .Other => return null };
                const info = hir.props[pp.property];
                if (info.is_rest || info.default_expr != NONE_ID || !path.push(key)) return null;
                pattern = pp.parent;
            },
            else => return null,
        }
    }
    path.reverse();
    const function = bound.param_fn[id];
    const params = hir.fns[function].params;
    if (id < params.start || id >= params.start + params.len) return null;
    const place: usize = @intCast(id - params.start);
    const is_plain = !bound.is_visible_to_eval(bound.ctx, param)
        && !bound.has_dynamic_lookup(bound.ctx, NodeData{ Expr: mention })
        && (hir.params[id].flags & FLAG_REST) == 0;
    return if (is_plain) ParameterPlace{ function: function, place: place, path: path } else null;
}

fn findsItself(hir: HirFileView, bound: BoundView, function: FnId, find_written_ctx: *const void!, find_written: FindWrittenFn): bool {
    const info = hir.fns[function];
    if (info.kind == .Arrow) return false;
    if ((bound.function_flags(bound.ctx, function) & (FN_FLAG_USES_ARGUMENTS | FN_FLAG_HAS_DIRECT_EVAL)) != 0) return true;
    if (info.name == NONE_ID) return false;
    const own_sym = bound.declared_symbol(bound.ctx, Decl{ Fn: function });
    let written = VecBuf<ExprId>{};
    find_written(find_written_ctx, info.name, *written);
    for (ident of written.slice()) {
        if (bound.is_evaluated_ident(bound.ctx, ident)) {
            switch (bound.binding_fn(bound.ctx, ident)) {
                .Symbol s => { if (s == own_sym) return true; },
                else => {},
            }
        }
    }
    return false;
}

pub fn findNameOf(hir: HirFileView, bound: BoundView, function: FnId, find_written_ctx: *const void!, find_written: FindWrittenFn): SymbolId? {
    const kind = hir.fns[function].kind;
    if (kind == .Decl) return bound.declared_symbol(bound.ctx, Decl{ Fn: function });
    if (kind != .Expr && kind != .Arrow) return null;
    const expr = switch (bound.fn_owners[function]) { .Expr e => e, .Other => return null };
    if (findsItself(hir, bound, function, find_written_ctx, find_written)) return null;
    const decl_id = switch (bound.parent_of_expr(bound.ctx, expr)) { .VarInit d => d, else => return null };
    const pattern = hir.var_decl_pats[decl_id];
    if (hir.pats[pattern] != .Ident) return null;
    return switch (bound.initialized_binding(bound.ctx, pattern)) {
        .Symbol name => if (!bound.has_dynamic_lookup(bound.ctx, NodeData{ Pat: pattern })) name else null,
        else => null,
    };
}

pub fn findOnlyNameOf(hir: HirFileView, bound: BoundView, function: FnId, find_written_ctx: *const void!, find_written: FindWrittenFn, may_be_exported: bool): SymbolId? {
    const name_opt = findNameOf(hir, bound, function, find_written_ctx, find_written);
    if (name_opt == null) return null;
    const name = name_opt.?;
    if (name == NONE_ID) return null;
    if ((bound.function_flags(bound.ctx, function) & (FN_FLAG_USES_ARGUMENTS | FN_FLAG_HAS_DIRECT_EVAL)) != 0) return null;
    if (!bound.is_stable_binding(bound.ctx, name) || bound.is_visible_to_eval(bound.ctx, name)) return null;
    for (hoisted of bound.annex_b_functions) { if (hoisted.function == function) return null; }
    if (!may_be_exported && isExported(hir, bound, name)) return null;
    return name;
}

pub fn findArgumentsWhereWritten(hir: HirFileView, bound: BoundView, function: FnId, find_written_ctx: *const void!, find_written: FindWrittenFn): IdSpan? {
    const kind = hir.fns[function].kind;
    if (kind != .Expr && kind != .Arrow) return null;
    const expr = switch (bound.fn_owners[function]) { .Expr e => e, .Other => return null };
    const above = switch (bound.parent_of_expr(bound.ctx, expr)) { .Expr e => e, else => return null };
    const call = switch (hir.exprs[above]) { .Call c => c, else => return null };
    if (hir.calls[call].callee != expr || findsItself(hir, bound, function, find_written_ctx, find_written)) return null;
    return hir.calls[call].args;
}

pub struct ValuesPassed {
    values: VecBuf<ExprId> = VecBuf<ExprId>{}, path: KeyPath = KeyPath{}, is_left_out: bool = false,
    ~init() { _.values.~init(); }
}

fn scanAllWrittenIdents(raw_ctx: *const void!, name: Atom, out: *VecBuf<ExprId>) {
    const hir = unsafe { @as(*const HirFileView, @ptrCast(raw_ctx)) };
    let i: usize = 0;
    while (i < hir.exprs.len) : (i += 1) {
        switch (hir.exprs[i]) { .Ident it => { if (it == name) out.push(@intCast(i)); }, else => {} }
    }
}

pub fn findValuesOfParameter(hir: HirFileView, bound: BoundView, decisions: DecisionsView, mention: ExprId): ValuesPassed? {
    const raw: *const void! = unsafe { @ptrCast(&hir) };
    return findValuesPassedFor(hir, bound, decisions, mention, raw, scanAllWrittenIdents);
}

pub fn findValuesPassedFor(hir: HirFileView, bound: BoundView, decisions: DecisionsView, mention: ExprId, find_written_ctx: *const void!, find_written: FindWrittenFn): ValuesPassed? {
    const place_opt = findParameterKeyPath(hir, bound, mention);
    if (place_opt == null) return null;
    const passed_opt = findValuesPassedForPattern(hir, bound, decisions, place_opt.?, find_written_ctx, find_written, false);
    if (passed_opt == null) return null;
    let passed = passed_opt.?;
    if (!passed.path.isEmpty()) return null;
    return move passed;
}

pub fn findValuesPassedByCall(hir: HirFileView, place: ParameterPlace, arguments: IdSpan): ValuesPassed? {
    const params = hir.fns[place.function].params;
    if (place.place >= params.len) return null;
    const default_expr = hir.params[@as(usize, @intCast(params.start)) + place.place].default_expr;
    const check_len = @min(@as(usize, @intCast(arguments.len)), place.place + 1);
    let i: usize = 0;
    while (i < check_len) : (i += 1) {
        if (hir.exprs[hir.id_pool[@as(usize, @intCast(arguments.start)) + i]] == .Spread) return null;
    }
    const has_value = place.place < arguments.len;
    let res = ValuesPassed{ path: place.path, is_left_out: !has_value && default_expr == NONE_ID };
    if (default_expr != NONE_ID) res.values.push(default_expr);
    if (has_value) res.values.push(hir.id_pool[@as(usize, @intCast(arguments.start)) + place.place]);
    return move res;
}

pub fn findValuesPassedForPattern(hir: HirFileView, bound: BoundView, decisions: DecisionsView, place: ParameterPlace, find_written_ctx: *const void!, find_written: FindWrittenFn, may_be_exported: bool): ValuesPassed? {
    const name_opt = findOnlyNameOf(hir, bound, place.function, find_written_ctx, find_written, may_be_exported);
    if (name_opt == null) {
        const args_opt = findArgumentsWhereWritten(hir, bound, place.function, find_written_ctx, find_written);
        if (args_opt == null) return null;
        return findValuesPassedByCall(hir, place, args_opt.?);
    }
    return findValuesPassedUnderName(hir, bound, decisions, place, name_opt.?, find_written_ctx, find_written);
}

pub fn findValuesPassedUnderName(hir: HirFileView, bound: BoundView, decisions: DecisionsView, place: ParameterPlace, name: SymbolId, find_written_ctx: *const void!, find_written: FindWrittenFn): ValuesPassed? {
    const params = hir.fns[place.function].params;
    if (place.place >= params.len) return null;
    const param_id: usize = @as(usize, @intCast(params.start)) + place.place;
    const default_expr = hir.params[param_id].default_expr;
    const has_default = default_expr != NONE_ID;
    let res = ValuesPassed{ path: place.path, is_left_out: false };
    if (has_default) res.values.push(default_expr);
    let written = VecBuf<ExprId>{};
    find_written(find_written_ctx, bound.symbols[name].name, *written);
    for (callee of written.slice()) {
        if (!bound.is_evaluated_ident(bound.ctx, callee) || decisions.is_dead_expr(decisions.ctx, callee)) continue;
        const bound_sym = switch (bound.binding_fn(bound.ctx, callee)) { .Symbol s => s, else => continue };
        if (bound_sym != name) continue;
        const above = switch (bound.parent_of_expr(bound.ctx, callee)) { .Expr e => e, else => return null };
        const call = switch (hir.exprs[above]) { .Call c => c, else => return null };
        const cinfo = hir.calls[call];
        if (cinfo.callee != callee) return null;
        const check_len = @min(@as(usize, @intCast(cinfo.args.len)), place.place + 1);
        let i: usize = 0;
        while (i < check_len) : (i += 1) {
            if (hir.exprs[hir.id_pool[@as(usize, @intCast(cinfo.args.start)) + i]] == .Spread) return null;
        }
        if (place.place < cinfo.args.len) {
            res.values.push(hir.id_pool[@as(usize, @intCast(cinfo.args.start)) + place.place]);
        } else if (!has_default) {
            res.is_left_out = true;
        }
    }
    return move res;
}
