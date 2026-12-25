// Source: bun-v1.5.0 src/aot/test_runs/names_from_outside.rs | Eco: decouple

import builtins_table from "../builtins/table.cp";
import out_of_sight from "./out_of_sight.cp";

pub type Atom = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type StmtId = u32;
pub type ParamId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type SymbolId = u32;
pub type ImportId = u32;
pub type FileId = u32;
pub type TypeNodeId = u32;
pub type BuiltinId = builtins_table.BuiltinId;

pub const NODE_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_PROTO: Atom = 1;

pub enum ExprKind: u8 {
    Other = 0, Ident = 1, Array = 2, Object = 3, Fn = 4, Class = 5, Regex = 6, Null = 7,
    Call = 8, New = 9, Assign = 10, Unary = 11, BinaryAdd = 12, Template = 13,
    Dot = 14, Index = 15, Spread = 16, Missing = 17, Await = 18, TypeAssertion = 19,
}

pub enum UnOp: u8 { Other = 0, Delete = 1, PreInc = 2, PreDec = 3, PostInc = 4, PostDec = 5 }
pub enum StmtKind: u8 { Other = 0, ForOf = 1, ForIn = 2 }
pub enum PatKind: u8 { Other = 0, Ident = 1, Object = 2, Array = 3 }
pub enum PropKind: u8 { Init = 0, Shorthand = 1, Spread = 2, Method = 3 }
pub enum MemberKeyKind: u8 { None = 0, Name = 1, Computed = 2, PrivateName = 3 }
pub enum TypeNodeKind: u8 { Other = 0, StringLit = 1, Union = 2 }
pub enum FnKind: u8 { Other = 0, Arrow = 1 }
pub enum DeclKind: u8 { None = 0, Var = 1, Param = 2, ImportSpec = 3, ImportDefault = 4, ImportNamespace = 5 }
pub enum BindingInitKind: u8 { Opaque = 0, Expression = 1, PatternProperty = 2, NonValue = 3 }
pub enum ParentKind: u8 { None = 0, Expr = 1, Stmt = 2, VarInit = 3 }
pub enum PatParentKind: u8 { None = 0, Var = 1, Param = 2, Elem = 3, Prop = 4 }

pub struct ParentRef { kind: ParentKind = .None, id: u32 = NODE_NONE }
pub struct PatParentRef { kind: PatParentKind = .None, above: u32 = NODE_NONE, child_id: u32 = NODE_NONE }
pub struct MemberKeyInfo { kind: MemberKeyKind = .None, obj: ExprId = NODE_NONE, name_atom: Atom = 0, computed_key: ExprId = NODE_NONE }

pub struct HirExpr {
    kind: ExprKind = .Other,
    left: ExprId = NODE_NONE,
    right: ExprId = NODE_NONE,
    atom: Atom = 0,
    un_op: UnOp = .Other,
    assign_is_simple: bool = true,
    call_id: CallId = NODE_NONE,
    items: []const ExprId = "",
    props: []const PropId = "",
    template_quasis: []const Atom = "",
    member: MemberKeyInfo = MemberKeyInfo{},
}

pub struct HirCall { callee: ExprId = NODE_NONE, args: []const ExprId = "" }
pub struct HirStmt { kind: StmtKind = .Other, left_stmt: StmtId = NODE_NONE, expr: ExprId = NODE_NONE }
pub struct HirProp { kind: PropKind = .Init, key_name: Atom = 0, is_computed_string: bool = false, is_rest: bool = false, has_default: bool = false, value: ExprId = NODE_NONE, pat_value: PatId = NODE_NONE }
pub struct HirPat { kind: PatKind = .Other, is_rest: bool = false, has_default: bool = false, elems: []const PatId = "", props: []const PropId = "" }
pub struct HirParam { has_default: bool = false, is_rest: bool = false, ty_node: TypeNodeId = NODE_NONE }
pub struct HirFn { kind: FnKind = .Other, params: []const ParamId = "", owner_expr: ExprId = NODE_NONE }
pub struct HirTypeNode { kind: TypeNodeKind = .Other, text_atom: Atom = 0, parts: []const TypeNodeId = "" }
pub struct HirVarDecl { pat: PatId = NODE_NONE, init_expr: ExprId = NODE_NONE, stmt: StmtId = NODE_NONE }

pub struct SymbolInfo {
    name: Atom = 0,
    single_decl_kind: DeclKind = .None,
    single_decl_id: u32 = NODE_NONE,
    import_id: ImportId = NODE_NONE,
    has_stores: bool = false,
    visible_to_eval: bool = false,
    init_kind: BindingInitKind = .Opaque,
    init_expr: ExprId = NODE_NONE,
    init_prop_path_is_proto: bool = false,
}

pub struct SpyCallInfo {
    call: ExprId = NODE_NONE,
    object: ExprId = NODE_NONE,
    has_known_name: bool = false,
}

pub struct SiteAtomPair {
    site: u32,
    text: Atom,
}

pub struct BuiltinAtomPair {
    holder: BuiltinId,
    name: Atom,
}

pub struct FinishedFileView {
    exprs: []const HirExpr = "",
    calls: []const HirCall = "",
    stmts: []const HirStmt = "",
    props: []const HirProp = "",
    pats: []const HirPat = "",
    params: []const HirParam = "",
    fns: []const HirFn = "",
    type_nodes: []const HirTypeNode = "",
    var_decls: []const HirVarDecl = "",
    symbols: []const SymbolInfo = "",
    expr_symbol: []const SymbolId = "",
    expr_evaluated_ident: []const bool = "",
    expr_dynamic_scope: []const bool = "",
    expr_parent: []const ParentRef = "",
    stmt_parent: []const ParentRef = "",
    pat_parent: []const PatParentRef = "",
    pat_declared_symbol: []const SymbolId = "",
    param_fn: []const u32 = "",
    dead_exprs: []const bool = "",
    const_strings: []const Atom = "",
    known_string_sets: []const []const Atom = "",
    param_call_values: []const []const ExprId = "",
    expr_builtins: []const BuiltinId? = "",
    expr_has_builtin_info: []const bool = "",
    import_site_of_import: []const u32 = "",
    import_is_one_module: []const bool = "",
    import_is_non_host_file: []const bool = "",
    spy_calls: []const SpyCallInfo = "",
    atom_bytes: []const []const u8 = "",
    oos_view: out_of_sight.FinishedFileView = out_of_sight.FinishedFileView{},

    fn skipTypeAssertions(value: ExprId): ExprId {
        let cur = value;
        while (cur < _.exprs.len && _.exprs[cur].kind == .TypeAssertion) {
            const next = _.exprs[cur].left;
            if (next == cur || next == NODE_NONE) break;
            cur = next;
        }
        return cur;
    }

    fn textOf(atom: Atom): []const u8 { return if (atom < _.atom_bytes.len) _.atom_bytes[atom] else ""; }
    fn binding(expr: ExprId): SymbolId? { return if (expr < _.expr_symbol.len && _.expr_symbol[expr] != NODE_NONE) _.expr_symbol[expr] else null; }
    fn isEvaluatedIdent(expr: ExprId): bool { return expr < _.expr_evaluated_ident.len && _.expr_evaluated_ident[expr]; }
    fn hasDynamicScope(expr: ExprId): bool { return expr < _.expr_dynamic_scope.len && _.expr_dynamic_scope[expr]; }
    fn parentOfExpr(expr: ExprId): ParentRef { return if (expr < _.expr_parent.len) _.expr_parent[expr] else ParentRef{}; }
    fn parentOfStmt(stmt: StmtId): ParentRef { return if (stmt < _.stmt_parent.len) _.stmt_parent[stmt] else ParentRef{}; }
    fn patParent(pat: PatId): PatParentRef { return if (pat < _.pat_parent.len) _.pat_parent[pat] else PatParentRef{}; }
    fn declaredSymbol(pat: PatId): SymbolId { return if (pat < _.pat_declared_symbol.len) _.pat_declared_symbol[pat] else NODE_NONE; }
    fn isDead(expr: ExprId): bool { return expr < _.dead_exprs.len && _.dead_exprs[expr]; }
    fn constString(expr: ExprId): Atom? {
        const r = _.skipTypeAssertions(expr);
        return if (r < _.const_strings.len && _.const_strings[r] != 0) _.const_strings[r] else null;
    }
    fn builtinOf(expr: ExprId): BuiltinId? { return if (expr < _.expr_builtins.len) _.expr_builtins[expr] else null; }
    fn hasBuiltinInfo(expr: ExprId): bool { return expr < _.expr_has_builtin_info.len && _.expr_has_builtin_info[expr]; }
}

fn findMemberOf(holder: BuiltinId, bytes: []const u8): BuiltinId? {
    const bn = builtins_table.find_name(bytes) ?? return null;
    const lookup = builtins_table.member(holder, bn);
    return switch (lookup) {
        .Found => |m| builtins_table.canonical_id(m),
        else => null,
    };
}

fn handsEachItemToCallback(method: BuiltinId): bool {
    return switch (method) {
        .ArrayPrototypeForEach, .ArrayPrototypeMap, .ArrayPrototypeFlatMap,
        .ArrayPrototypeFilter, .ArrayPrototypeSome, .ArrayPrototypeEvery, .ArrayPrototypeFind => true,
        else => false,
    };
}

fn leavesItsListAsItIs(method: BuiltinId): bool {
    if (handsEachItemToCallback(method)) return true;
    return switch (method) {
        .ArrayPrototypeAt, .ArrayPrototypeConcat, .ArrayPrototypeEntries,
        .ArrayPrototypeFindIndex, .ArrayPrototypeFindLast, .ArrayPrototypeIncludes,
        .ArrayPrototypeIndexOf, .ArrayPrototypeJoin, .ArrayPrototypeKeys,
        .ArrayPrototypeLastIndexOf, .ArrayPrototypeReduce, .ArrayPrototypeSlice,
        .ArrayPrototypeValues => true,
        else => false,
    };
}

struct CallbackCall {
    call: CallId,
    callback: ExprId,
}

fn findCallThatTakesCallback(req: FinishedFileView, parameter: ParamId): CallbackCall? {
    if (parameter >= req.param_fn.len) return null;
    const fn_idx = req.param_fn[parameter];
    if (fn_idx >= req.fns.len || req.fns[fn_idx].owner_expr == NODE_NONE) return null;
    let callback = req.fns[fn_idx].owner_expr;
    while (true) {
        const p = req.parentOfExpr(callback);
        if (p.kind == .Expr && p.id < req.exprs.len &&
            req.exprs[p.id].kind == .TypeAssertion && req.exprs[p.id].left == callback)
        {
            callback = p.id;
        } else break;
    }
    const up = req.parentOfExpr(callback);
    if (up.kind != .Expr || up.id >= req.exprs.len || req.exprs[up.id].kind != .Call) return null;
    const call_id = req.exprs[up.id].call_id;
    if (call_id >= req.calls.len) return null;
    for (arg of req.calls[call_id].args) {
        if (arg == callback) return CallbackCall{ call: call_id, callback: callback };
    }
    return null;
}

pub fn findItemsHandedToCallback(req: FinishedFileView, mention: ExprId): ([]const ExprId)? {
    const sym_id = req.binding(mention) ?? return null;
    if (sym_id >= req.symbols.len) return null;
    const sym = req.symbols[sym_id];
    if (sym.single_decl_kind != .Param) return null;
    const pp = req.patParent(sym.single_decl_id);
    if (pp.kind != .Param || pp.above >= req.params.len || pp.above >= req.param_fn.len) return null;
    const parameter = pp.above;
    const func = req.fns[req.param_fn[parameter]];
    const is_first = func.params.len > 0 && func.params[0] == parameter &&
        func.kind == .Arrow && !req.params[parameter].has_default && !req.params[parameter].is_rest &&
        !sym.has_stores && !sym.visible_to_eval && req.isEvaluatedIdent(mention) && !req.hasDynamicScope(mention);
    if (!is_first) return null;
    const cb = findCallThatTakesCallback(req, parameter) ?? return null;
    if (req.calls[cb.call].args.len == 0 || req.calls[cb.call].args[0] != cb.callback) return null;
    const callee = req.skipTypeAssertions(req.calls[cb.call].callee);
    if (callee >= req.exprs.len || req.exprs[callee].member.kind != .Name) return null;
    const method = findMemberOf(.ArrayPrototype, req.textOf(req.exprs[callee].member.name_atom)) ?? return null;
    if (!handsEachItemToCallback(method)) return null;
    const list_expr = req.skipTypeAssertions(req.exprs[callee].member.obj);
    if (list_expr < req.exprs.len && req.exprs[list_expr].kind == .Array) {
        return req.exprs[list_expr].items;
    }
    return null;
}

enum StepKind: u8 { Member = 0, AnyElement = 1, Row = 2 }
struct Step { kind: StepKind = .AnyElement, value: u32 = 0 }

fn stepsEqual(a: []const Step, b: []const Step): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i].kind != b[i].kind || a[i].value != b[i].value) return false;
    }
    return true;
}

enum ReadStatus: u8 { Whole = 0, FromOutside = 1, NotRead = 2 }

fn maxRead(a: ReadStatus, b: ReadStatus): ReadStatus {
    return if (@intFromEnum(a) >= @intFromEnum(b)) a else b;
}

struct WayEntry {
    expr: ExprId,
    path: std.array_list.Managed(Step),
    ~init() { _.path.deinit(); }
}

struct FollowingState {
    allocator: std.mem.Allocator,
    path: std.array_list.Managed(Step),
    on_the_way: std.array_list.Managed(WayEntry),
    sums_being_filled: usize = 0,
    texts: std.array_list.Managed(Atom),

    static fn init(allocator: std.mem.Allocator): FollowingState {
        return FollowingState{
            allocator: allocator,
            path: std.array_list.Managed(Step).init(allocator),
            on_the_way: std.array_list.Managed(WayEntry).init(allocator),
            texts: std.array_list.Managed(Atom).init(allocator),
        };
    }

    ~init() {
        _.path.deinit();
        for (*w of _.on_the_way.items) w.~init();
        _.on_the_way.deinit();
        _.texts.deinit();
    }
}

struct CallEntry { expr: ExprId, call: CallId }
struct SymbolImport { symbol: SymbolId, import_id: ImportId }

fn symbolImportLessThan(_: void, a: SymbolImport, b: SymbolImport): bool { return a.symbol < b.symbol; }
fn atomLessThan(_: void, a: Atom, b: Atom): bool { return a < b; }

pub struct NamesFinishOutput {
    spies_under_names_from_outside: bool = false,
    spies_under_names_that_nobody_reads: bool = false,
    spies_read: std.array_list.Managed(ExprId),
    names_of_spies_read: std.array_list.Managed(Atom),
    texts_passed: std.array_list.Managed(SiteAtomPair),
    names_stored_on_unknown_objects: std.array_list.Managed(Atom),
    names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair),

    static fn init(allocator: std.mem.Allocator): NamesFinishOutput {
        return NamesFinishOutput{
            spies_read: std.array_list.Managed(ExprId).init(allocator),
            names_of_spies_read: std.array_list.Managed(Atom).init(allocator),
            texts_passed: std.array_list.Managed(SiteAtomPair).init(allocator),
            names_stored_on_unknown_objects: std.array_list.Managed(Atom).init(allocator),
            names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair).init(allocator),
        };
    }

    ~init() {
        _.spies_read.deinit();
        _.names_of_spies_read.deinit();
        _.texts_passed.deinit();
        _.names_stored_on_unknown_objects.deinit();
        _.names_stored_above_literals.deinit();
    }
}

pub struct NamesFromOutside {
    allocator: std.mem.Allocator,
    request: FinishedFileView,
    is_in_package: bool = false,
    calls: std.array_list.Managed(CallEntry),
    names_stored: std.array_list.Managed(Atom),
    names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair),

    static fn init(allocator: std.mem.Allocator, request: FinishedFileView, is_in_package: bool): NamesFromOutside {
        return NamesFromOutside{
            allocator: allocator,
            request: request,
            is_in_package: is_in_package,
            calls: std.array_list.Managed(CallEntry).init(allocator),
            names_stored: std.array_list.Managed(Atom).init(allocator),
            names_stored_above_literals: std.array_list.Managed(BuiltinAtomPair).init(allocator),
        };
    }

    ~init() {
        _.calls.deinit();
        _.names_stored.deinit();
        _.names_stored_above_literals.deinit();
    }

    fn collectTextsOfWrittenType(written: TypeNodeId, texts: *std.array_list.Managed(Atom)): bool! {
        if (written == NODE_NONE || written >= _.request.type_nodes.len) return false;
        const tn = _.request.type_nodes[written];
        if (tn.kind == .StringLit) {
            texts.append(tn.text_atom)?;
            return true;
        }
        if (tn.kind == .Union) {
            for (part of tn.parts) {
                if (!(_.collectTextsOfWrittenType(part, texts)?)) return false;
            }
            return true;
        }
        return false;
    }

    fn findTextsOfKey(key_expr: ExprId): std.array_list.Managed(Atom)! {
        let out = std.array_list.Managed(Atom).init(_.allocator);
        if (text := _.request.constString(key_expr)) {
            out.append(text)?;
        } else {
            const key = _.request.skipTypeAssertions(key_expr);
            if (key < _.request.exprs.len && _.request.exprs[key].kind == .Ident) {
                let resolved = false;
                if (key < _.request.param_call_values.len && _.request.param_call_values[key].len > 0) {
                    let all_const = true;
                    for (v of _.request.param_call_values[key]) {
                        if (t := _.request.constString(v)) out.append(t)? else { all_const = false; break; }
                    }
                    if (all_const) resolved = true else out.clearRetainingCapacity();
                }
                if (!resolved) {
                    if (sym_id := _.request.binding(key)) {
                        if (sym_id < _.request.symbols.len) {
                            const sym = _.request.symbols[sym_id];
                            if (sym.single_decl_kind == .Param && !sym.has_stores && !sym.visible_to_eval) {
                                const pp = _.request.patParent(sym.single_decl_id);
                                if (pp.kind == .Param && pp.above < _.request.params.len) {
                                    if (!(_.collectTextsOfWrittenType(_.request.params[pp.above].ty_node, *out)?)) {
                                        out.clearRetainingCapacity();
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return move out;
    }

    fn mayLieRightBelowObjectPrototype(value_expr: ExprId): bool {
        let value = _.request.skipTypeAssertions(value_expr);
        if (value < _.request.exprs.len && _.request.exprs[value].kind == .Ident) {
            if (sym_id := _.request.binding(value)) {
                if (sym_id < _.request.symbols.len) {
                    const sym = _.request.symbols[sym_id];
                    if (sym.init_kind == .Expression && !sym.has_stores && sym.init_expr != NODE_NONE) {
                        value = _.request.skipTypeAssertions(sym.init_expr);
                    }
                }
            }
        }
        if (value >= _.request.exprs.len || _.request.exprs[value].kind != .Object) return false;
        for (prop_id of _.request.exprs[value].props) {
            if (prop_id >= _.request.props.len) continue;
            const prop = _.request.props[prop_id];
            if (prop.kind == .Init && prop.key_name == ATOM_PROTO && !prop.is_computed_string) {
                const pv = _.request.skipTypeAssertions(prop.value);
                if (pv < _.request.exprs.len) {
                    const pk = _.request.exprs[pv].kind;
                    if (pk == .Null || pk == .Object || pk == .Array || pk == .Fn || pk == .Class || pk == .Regex) return false;
                }
            }
        }
        return true;
    }

    fn findClosedHolderAboveLiteral(object_expr: ExprId): BuiltinId? {
        const object = _.request.skipTypeAssertions(object_expr);
        if (object >= _.request.exprs.len || _.request.exprs[object].kind != .Ident) return null;
        const sym_id = _.request.binding(object) ?? return null;
        if (sym_id >= _.request.symbols.len) return null;
        const sym = _.request.symbols[sym_id];
        if (sym.has_stores || sym.visible_to_eval) return null;
        if (sym.init_kind == .PatternProperty) {
            return if (sym.init_prop_path_is_proto && _.mayLieRightBelowObjectPrototype(sym.init_expr)) .ObjectPrototype else null;
        }
        if (sym.init_kind != .Expression || sym.init_expr == NODE_NONE) return null;
        const read = _.request.skipTypeAssertions(sym.init_expr);
        if (read >= _.request.exprs.len) return null;
        const rn = _.request.exprs[read];
        let receiver: ExprId = NODE_NONE;
        let finds_link = false;
        if (rn.member.kind == .Name) {
            receiver = rn.member.obj;
            finds_link = rn.member.name_atom == ATOM_PROTO;
        } else if (rn.member.kind == .Computed) {
            receiver = rn.member.obj;
            const ct = _.request.constString(rn.member.computed_key);
            finds_link = ct == null || ct.? == ATOM_PROTO;
        } else if (rn.kind == .Call && rn.call_id < _.request.calls.len) {
            const c = _.request.calls[rn.call_id];
            const cb = _.request.builtinOf(c.callee) ?? return null;
            const canon = builtins_table.canonical_id(cb);
            if (canon == .ReflectGet && c.args.len == 2) {
                receiver = c.args[0];
                const ct = _.request.constString(c.args[1]);
                finds_link = ct == null || ct.? == ATOM_PROTO;
            } else if ((canon == .ObjectGetPrototypeOf || canon == .ReflectGetPrototypeOf) && c.args.len == 1) {
                receiver = c.args[0];
                finds_link = true;
            } else return null;
        } else return null;
        return if (finds_link && _.mayLieRightBelowObjectPrototype(receiver)) .ObjectPrototype else null;
    }

    fn noteStoreAboveLiteral(*_, object: ExprId, key: ExprId)! {
        if (holder := _.findClosedHolderAboveLiteral(object)) {
            let texts = _.findTextsOfKey(key)?;
            defer texts.deinit();
            for (t of texts.items) _.names_stored_above_literals.append(BuiltinAtomPair{ holder: holder, name: t })?;
        }
    }

    fn isObjectFromSomewhere(object_expr: ExprId): bool {
        const object = _.request.skipTypeAssertions(object_expr);
        if (object >= _.request.exprs.len || _.request.exprs[object].kind != .Ident || _.request.hasBuiltinInfo(object)) return false;
        const sym_id = _.request.binding(object) ?? return false;
        if (sym_id >= _.request.symbols.len) return false;
        const sym = _.request.symbols[sym_id];
        if (sym.init_kind == .Opaque || sym.init_kind == .PatternProperty) return true;
        if (sym.init_kind == .Expression && sym.init_expr != NODE_NONE) {
            const v = _.request.skipTypeAssertions(sym.init_expr);
            if (v < _.request.exprs.len) {
                const k = _.request.exprs[v].kind;
                return k != .Object && k != .Array && k != .Fn && k != .Class && k != .New;
            }
            return true;
        }
        return false;
    }

    fn isNamespaceInSight(object_expr: ExprId, depth: u32): bool {
        if (depth > 16) return false;
        const object = _.request.skipTypeAssertions(object_expr);
        if (!_.request.isEvaluatedIdent(object) || _.request.hasDynamicScope(object)) return false;
        const sym_id = _.request.binding(object) ?? return false;
        if (sym_id >= _.request.symbols.len) return false;
        const sym = _.request.symbols[sym_id];
        if (sym.single_decl_kind == .ImportNamespace) {
            return sym.import_id < _.request.import_is_one_module.len && _.request.import_is_one_module[sym.import_id];
        }
        if (sym.single_decl_kind == .Param) {
            const items = findItemsHandedToCallback(_.request, object) ?? return false;
            if (items.len == 0) return false;
            for (item of items) {
                if (!_.isNamespaceInSight(item, depth + 1)) return false;
            }
            return true;
        }
        return false;
    }

    fn lookAtStore(*_, target_expr: ExprId)! {
        const target = _.request.skipTypeAssertions(target_expr);
        if (target >= _.request.exprs.len) return;
        const m = _.request.exprs[target].member;
        if (m.kind == .None || m.kind == .PrivateName) return;
        if (m.kind == .Name) {
            if (holder := _.findClosedHolderAboveLiteral(m.obj)) {
                _.names_stored_above_literals.append(BuiltinAtomPair{ holder: holder, name: m.name_atom })?;
            }
            if (_.isObjectFromSomewhere(m.obj)) _.names_stored.append(m.name_atom)?;
        } else if (m.kind == .Computed) {
            _.noteStoreAboveLiteral(m.obj, m.computed_key)?;
            if (nm := _.request.constString(m.computed_key)) {
                if (_.isObjectFromSomewhere(m.obj)) _.names_stored.append(nm)?;
            }
        }
    }

    fn lookAtCallThatStores(*_, call_id: CallId)! {
        if (call_id >= _.request.calls.len) return;
        const c = _.request.calls[call_id];
        const cb = _.request.builtinOf(c.callee) ?? return;
        const canon = builtins_table.canonical_id(cb);
        const stores = canon == .ReflectSet || canon == .ReflectDefineProperty || canon == .ObjectDefineProperty;
        if (!stores || c.args.len < 2) return;
        _.noteStoreAboveLiteral(c.args[0], c.args[1])?;
        if (nm := _.request.constString(c.args[1])) {
            if (_.isObjectFromSomewhere(c.args[0])) _.names_stored.append(nm)?;
        }
    }

    fn lookAt(*_, expression: ExprId, kind: ExprKind)! {
        if (_.is_in_package || expression >= _.request.exprs.len) return;
        const node = _.request.exprs[expression];
        if (kind == .Call) {
            _.calls.append(CallEntry{ expr: expression, call: node.call_id })?;
            _.lookAtCallThatStores(node.call_id)?;
        } else if (kind == .Assign) {
            _.lookAtStore(node.left)?;
        }
    }

    fn findImportOf(sym_id: SymbolId): ImportId? {
        if (sym_id >= _.request.symbols.len) return null;
        const sym = _.request.symbols[sym_id];
        return switch (sym.single_decl_kind) {
            .ImportSpec, .ImportDefault, .ImportNamespace => if (sym.import_id != NODE_NONE) sym.import_id else null,
            else => null,
        };
    }

    fn findRootOf(value_expr: ExprId): SymbolId? {
        const value = _.request.skipTypeAssertions(value_expr);
        if (value >= _.request.exprs.len) return null;
        const base = if (_.request.exprs[value].member.kind != .None) _.request.exprs[value].member.obj else value;
        const name = _.request.skipTypeAssertions(base);
        if (name >= _.request.exprs.len || _.request.exprs[name].kind != .Ident) return null;
        return _.request.binding(name);
    }

    fn findWhatImportsMake(): std.array_list.Managed(SymbolImport)! {
        let made_by = std.array_list.Managed(SymbolImport).init(_.allocator);
        for (ce of _.calls.items) {
            if (ce.call >= _.request.calls.len) continue;
            const root = _.findRootOf(_.request.calls[ce.call].callee) ?? continue;
            const imp = _.findImportOf(root) ?? continue;
            let value = ce.expr;
            while (true) {
                const p = _.request.parentOfExpr(value);
                if (p.kind == .Expr && p.id < _.request.exprs.len &&
                    ((_.request.exprs[p.id].kind == .TypeAssertion && _.request.exprs[p.id].left == value) ||
                    _.request.exprs[p.id].kind == .Await))
                {
                    value = p.id;
                } else break;
            }
            const up = _.request.parentOfExpr(value);
            if (up.kind == .VarInit && up.id < _.request.var_decls.len) {
                const pat = _.request.var_decls[up.id].pat;
                if (pat < _.request.pats.len && _.request.pats[pat].kind == .Object) {
                    for (prop_id of _.request.pats[pat].props) {
                        if (prop_id < _.request.props.len) {
                            const h = _.request.declaredSymbol(_.request.props[prop_id].pat_value);
                            if (h != NODE_NONE) made_by.append(SymbolImport{ symbol: h, import_id: imp })?;
                        }
                    }
                } else {
                    const h = _.request.declaredSymbol(pat);
                    if (h != NODE_NONE) made_by.append(SymbolImport{ symbol: h, import_id: imp })?;
                }
            } else if (up.kind == .Expr && up.id < _.request.exprs.len) {
                const un = _.request.exprs[up.id];
                if (un.kind == .Assign && un.assign_is_simple && un.right == value) {
                    if (h := _.request.binding(_.request.skipTypeAssertions(un.left))) {
                        made_by.append(SymbolImport{ symbol: h, import_id: imp })?;
                    }
                }
            }
        }
        std.mem.sort(SymbolImport, made_by.items, {}, symbolImportLessThan);
        if (made_by.items.len > 1) {
            let w: usize = 1; let r: usize = 1;
            while (r < made_by.items.len) : (r += 1) {
                if (made_by.items[r].symbol != made_by.items[w - 1].symbol) { made_by.items[w] = made_by.items[r]; w += 1; }
            }
            made_by.items.len = w;
        }
        return move made_by;
    }

    fn findSourceOf(made_by: []const SymbolImport, sym_id: SymbolId): ImportId? {
        if (imp := _.findImportOf(sym_id)) return imp;
        let lo: usize = 0; let hi: usize = made_by.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (made_by[mid].symbol == sym_id) return made_by[mid].import_id;
            if (made_by[mid].symbol < sym_id) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn findSiteOfFile(imp: ImportId): u32? {
        if (imp >= _.request.import_site_of_import.len || imp >= _.request.import_is_non_host_file.len) return null;
        if (!_.request.import_is_non_host_file[imp]) return null;
        const site = _.request.import_site_of_import[imp];
        return if (site != NODE_NONE) site else null;
    }

    fn findTextsPassed(): std.array_list.Managed(SiteAtomPair)! {
        let made_by = _.findWhatImportsMake()?;
        defer made_by.deinit();
        let handed = std.array_list.Managed(ImportId).init(_.allocator);
        defer handed.deinit();
        for (ce of _.calls.items) {
            if (ce.call >= _.request.calls.len) continue;
            for (op of _.request.calls[ce.call].args) {
                if (root := _.findRootOf(op)) {
                    if (imp := _.findSourceOf(made_by.items, root)) {
                        let exists = false;
                        for (h of handed.items) { if (h == imp) { exists = true; break; } }
                        if (!exists) handed.append(imp)?;
                    }
                }
            }
        }
        let passed = std.array_list.Managed(SiteAtomPair).init(_.allocator);
        for (ce of _.calls.items) {
            if (ce.call >= _.request.calls.len) continue;
            const c = _.request.calls[ce.call];
            const root = _.findRootOf(c.callee) ?? continue;
            let single_buf: [1]ImportId = [ 0 ];
            let imports: []const ImportId = handed.items;
            if (imp := _.findSourceOf(made_by.items, root)) {
                single_buf[0] = imp;
                imports = single_buf[0..1];
            } else if (!(root < _.request.symbols.len && _.request.symbols[root].single_decl_kind == .Param)) {
                continue;
            }
            for (imp of imports) {
                const site = _.findSiteOfFile(imp) ?? continue;
                for (op of c.args) {
                    const text = _.request.constString(op) ?? continue;
                    let dup = false;
                    for (ex of passed.items) {
                        if (ex.site == site && ex.text == text) { dup = true; break; }
                    }
                    if (!dup) passed.append(SiteAtomPair{ site: site, text: text })?;
                }
            }
        }
        return move passed;
    }

    fn isLeftAsWritten(holder: SymbolId, arrived_by: ExprId): bool {
        if (holder >= _.request.symbols.len) return false;
        const sym_name = _.request.symbols[holder].name;
        let idx: u32 = 0;
        while (idx < _.request.exprs.len) : (idx += 1) {
            if (idx == arrived_by) continue;
            const node = _.request.exprs[idx];
            if (node.kind != .Ident || node.atom != sym_name || !_.request.isEvaluatedIdent(idx)) continue;
            const b = _.request.binding(idx) ?? continue;
            if (b != holder) continue;
            const mention = out_of_sight.findOutermostAssertion(_.request.oos_view, idx);
            const p = _.request.parentOfExpr(mention);
            if (p.kind == .Stmt) {
                if (!(p.id < _.request.stmts.len && _.request.stmts[p.id].kind == .ForOf && _.request.stmts[p.id].expr == mention)) return false;
                continue;
            }
            if (p.kind != .Expr || p.id >= _.request.exprs.len) return false;
            const rn = _.request.exprs[p.id];
            if (rn.member.kind == .None) {
                if (rn.kind != .Spread) return false;
                continue;
            }
            if (rn.member.obj != mention) return false;
            const up = _.request.parentOfExpr(p.id);
            if (up.kind != .Expr || up.id >= _.request.exprs.len) continue;
            const un = _.request.exprs[up.id];
            switch (un.kind) {
                .Call => {
                    if (un.call_id < _.request.calls.len && _.request.calls[un.call_id].callee == p.id) {
                        if (rn.member.kind != .Name) return false;
                        const m = findMemberOf(.ArrayPrototype, _.request.textOf(rn.member.name_atom)) ?? return false;
                        if (!leavesItsListAsItIs(m)) return false;
                    }
                },
                .Assign => { if (un.left == p.id) return false; },
                .Unary => {
                    if (un.un_op == .Delete || un.un_op == .PreInc || un.un_op == .PreDec || un.un_op == .PostInc || un.un_op == .PostDec) return false;
                },
                .Dot, .Index, .New => return false,
                else => {},
            }
        }
        return true;
    }

    fn follow(state: *FollowingState, value_expr: ExprId, depth: u32): ReadStatus! {
        if (depth > 32) return .NotRead;
        const value = _.request.skipTypeAssertions(value_expr);
        for (w of state.on_the_way.items) {
            if (w.expr == value) {
                return if (stepsEqual(w.path.items, state.path.items) && state.sums_being_filled == 0) .Whole else .NotRead;
            }
        }
        let saved_path = std.array_list.Managed(Step).init(_.allocator);
        defer saved_path.deinit();
        saved_path.appendSlice(state.path.items)?;
        let way_path = std.array_list.Managed(Step).init(_.allocator);
        way_path.appendSlice(state.path.items)?;
        state.on_the_way.append(WayEntry{ expr: value, path: move way_path })?;
        const read = _.followByKind(state, value, depth + 1)?;
        if (popped := state.on_the_way.pop()) {
            let pw = popped;
            pw.~init();
        }
        state.path.clearRetainingCapacity();
        state.path.appendSlice(saved_path.items)?;
        return read;
    }

    fn followByKind(state: *FollowingState, value: ExprId, depth: u32): ReadStatus! {
        const is_root_or_row0 = state.path.items.len == 0 ||
            (state.path.items.len == 1 && state.path.items[0].kind == .Row && state.path.items[0].value == 0);
        if (is_root_or_row0) {
            if (t := _.request.constString(value)) { state.texts.append(t)?; return .Whole; }
            if (value < _.request.known_string_sets.len && _.request.known_string_sets[value].len > 0) {
                state.texts.appendSlice(_.request.known_string_sets[value])?;
                return .Whole;
            }
        }
        if (value >= _.request.exprs.len) return .NotRead;
        const node = _.request.exprs[value];
        switch (node.kind) {
            .Ident => return _.followName(state, value, depth),
            .Array => {
                const top = state.path.pop() ?? return .NotRead;
                if (top.kind == .AnyElement) {
                    let read: ReadStatus = .Whole;
                    for (item of node.items) {
                        if (item >= _.request.exprs.len) { read = .NotRead; continue; }
                        const ik = _.request.exprs[item].kind;
                        if (ik == .Missing) {
                            read = .NotRead;
                        } else if (ik == .Spread) {
                            state.path.append(Step{ kind: .AnyElement })?;
                            read = maxRead(read, _.follow(state, _.request.exprs[item].left, depth)?);
                            * = state.path.pop();
                        } else {
                            read = maxRead(read, _.follow(state, item, depth)?);
                        }
                    }
                    return read;
                }
                const place: usize = if (top.kind == .Row) top.value else blk: {
                    const txt = _.request.textOf(top.value);
                    break :blk std.fmt.parseInt(usize, txt, 10) catch return .NotRead;
                };
                if (place >= node.items.len) return .NotRead;
                let i: usize = 0;
                while (i <= place) : (i += 1) {
                    const it = node.items[i];
                    if (it >= _.request.exprs.len || _.request.exprs[it].kind == .Spread || _.request.exprs[it].kind == .Missing) return .NotRead;
                }
                return _.follow(state, node.items[place], depth);
            },
            .Object => {
                if (state.path.items.len > 0) {
                    const last = state.path.items[state.path.items.len - 1];
                    if (last.kind == .Row && last.value == 0) * = state.path.pop();
                }
                const top = state.path.pop() ?? return .NotRead;
                if (top.kind != .Member) return .NotRead;
                let found_val: ExprId? = null;
                for (pid of node.props) {
                    if (pid >= _.request.props.len) return .NotRead;
                    const prop = _.request.props[pid];
                    if ((prop.kind == .Init || prop.kind == .Shorthand) && prop.key_name == top.value) {
                        found_val = prop.value;
                    } else if (prop.key_name != top.value && prop.kind != .Spread && prop.key_name != 0) {
                        // unrelated property
                    } else return .NotRead;
                }
                const fv = found_val ?? return .NotRead;
                return _.follow(state, fv, depth);
            },
            .Template, .BinaryAdd => {
                if (state.path.items.len == 0) return _.followSum(state, value, depth);
                return .NotRead;
            },
            .Call => return _.followCall(state, node.call_id, depth),
            else => {
                if (node.member.kind == .Name) {
                    state.path.append(Step{ kind: .Member, value: node.member.name_atom })?;
                    return _.follow(state, node.member.obj, depth);
                }
                if (node.member.kind == .Computed) {
                    state.path.append(Step{ kind: .AnyElement })?;
                    return _.follow(state, node.member.obj, depth);
                }
                return .NotRead;
            },
        }
    }

    fn followName(state: *FollowingState, mention: ExprId, depth: u32): ReadStatus! {
        const sym_id = _.request.binding(mention) ?? return .NotRead;
        if (sym_id >= _.request.symbols.len) return .NotRead;
        const sym = _.request.symbols[sym_id];
        if (sym.single_decl_kind != .Var && sym.single_decl_kind != .Param) return .NotRead;
        if (sym.has_stores || sym.visible_to_eval || !_.request.isEvaluatedIdent(mention) || _.request.hasDynamicScope(mention)) return .NotRead;
        if (state.path.items.len > 0 && !_.isLeftAsWritten(sym_id, mention)) return .NotRead;
        let pattern: PatId = sym.single_decl_id;
        const is_whole_param = _.request.patParent(pattern).kind == .Param;
        let top = _.request.patParent(pattern);
        while (top.kind == .Elem || top.kind == .Prop) {
            if (top.kind == .Elem) {
                if (top.above >= _.request.pats.len || _.request.pats[top.above].kind != .Array) return .NotRead;
                let place: u32 = 0;
                let found_pos = false;
                for (el of _.request.pats[top.above].elems) {
                    if (el == top.child_id) { found_pos = true; break; }
                    place += 1;
                }
                if (!found_pos || top.child_id >= _.request.pats.len) return .NotRead;
                if (_.request.pats[top.child_id].is_rest || _.request.pats[top.child_id].has_default) return .NotRead;
                state.path.append(Step{ kind: .Row, value: place })?;
                pattern = top.above;
            } else {
                if (top.child_id >= _.request.props.len) return .NotRead;
                const prop = _.request.props[top.child_id];
                if (prop.key_name == 0 || prop.is_rest || prop.has_default) return .NotRead;
                state.path.append(Step{ kind: .Member, value: prop.key_name })?;
                pattern = top.above;
            }
            top = _.request.patParent(pattern);
        }
        if (top.kind == .Var && top.above < _.request.var_decls.len) {
            const vd = _.request.var_decls[top.above];
            const sp = _.request.parentOfStmt(vd.stmt);
            if (sp.kind == .Stmt && sp.id < _.request.stmts.len) {
                const st = _.request.stmts[sp.id];
                if (st.kind == .ForOf && st.left_stmt == vd.stmt) {
                    state.path.append(Step{ kind: .AnyElement })?;
                    return _.follow(state, st.expr, depth);
                }
                if (st.kind == .ForIn && st.left_stmt == vd.stmt) return .NotRead;
            }
            if (vd.init_expr == NODE_NONE) return .NotRead;
            return _.follow(state, vd.init_expr, depth);
        }
        if (top.kind == .Param) return _.followParameter(state, mention, top.above, is_whole_param, depth);
        return .NotRead;
    }

    fn followParameter(state: *FollowingState, mention: ExprId, parameter: ParamId, is_whole_param: bool, depth: u32): ReadStatus! {
        if (is_whole_param && mention < _.request.param_call_values.len && _.request.param_call_values[mention].len > 0) {
            let read: ReadStatus = .Whole;
            for (v of _.request.param_call_values[mention]) {
                read = maxRead(read, _.follow(state, v, depth)?);
                if (read == .NotRead) break;
            }
            return read;
        }
        if (parameter >= _.request.param_fn.len || parameter >= _.request.params.len) return .NotRead;
        const cb = findCallThatTakesCallback(_.request, parameter) ?? return .FromOutside;
        const func = _.request.fns[_.request.param_fn[parameter]];
        let place: u32 = 0;
        let found = false;
        for (p of func.params) { if (p == parameter) { found = true; break; } place += 1; }
        if (!found || _.request.params[parameter].has_default || _.request.params[parameter].is_rest) return .NotRead;
        const callee = _.request.skipTypeAssertions(_.request.calls[cb.call].callee);
        if (callee >= _.request.exprs.len) return .NotRead;
        const cn = _.request.exprs[callee];
        if (cn.member.kind == .Name && place == 0 && _.request.calls[cb.call].args.len > 0 && _.request.calls[cb.call].args[0] == cb.callback) {
            if (m := findMemberOf(.ArrayPrototype, _.request.textOf(cn.member.name_atom))) {
                if (handsEachItemToCallback(m)) {
                    state.path.append(Step{ kind: .AnyElement })?;
                    return _.follow(state, cn.member.obj, depth);
                }
            }
        }
        if (cn.member.kind == .None && cn.kind == .Call && cn.call_id < _.request.calls.len) {
            const in_front = _.request.calls[cn.call_id];
            if (in_front.args.len == 1) {
                state.path.append(Step{ kind: .Row, value: place })?;
                state.path.append(Step{ kind: .AnyElement })?;
                return _.follow(state, in_front.args[0], depth);
            }
        }
        return .NotRead;
    }

    fn followCall(state: *FollowingState, call_id: CallId, depth: u32): ReadStatus! {
        if (call_id >= _.request.calls.len) return .NotRead;
        const c = _.request.calls[call_id];
        if (c.args.len != 1) return .NotRead;
        const callee = _.request.skipTypeAssertions(c.callee);
        if (callee >= _.request.exprs.len || _.request.exprs[callee].member.kind != .Name) return .NotRead;
        const m = _.request.exprs[callee].member;
        if (arr_m := findMemberOf(.ArrayPrototype, _.request.textOf(m.name_atom))) {
            if (arr_m == .ArrayPrototypeFilter && state.path.items.len > 0 && state.path.items[state.path.items.len - 1].kind == .AnyElement) {
                return _.follow(state, m.obj, depth);
            }
        }
        if (state.path.items.len != 1 || state.path.items[0].kind != .AnyElement) return .NotRead;
        const at = _.request.constString(c.args[0]) ?? return .NotRead;
        if (_.request.textOf(at).len == 0) return .NotRead;
        const str_m = findMemberOf(.StringPrototype, _.request.textOf(m.name_atom)) ?? return .NotRead;
        if (str_m != .StringPrototypeSplit) return .NotRead;
        let sub = FollowingState.init(_.allocator);
        const read = _.follow(*sub, m.obj, depth)?;
        if (read != .Whole) return .NotRead;
        state.texts.appendSlice(sub.texts.items)?;
        return .Whole;
    }

    fn followSum(state: *FollowingState, text_expr: ExprId, depth: u32): ReadStatus! {
        if (text_expr >= _.request.exprs.len) return .NotRead;
        const node = _.request.exprs[text_expr];
        if (node.kind == .BinaryAdd) {
            state.sums_being_filled += 1;
            let s1 = FollowingState.init(_.allocator);
            const r1 = _.follow(*s1, node.left, depth)?;
            let s2 = FollowingState.init(_.allocator);
            const r2 = _.follow(*s2, node.right, depth)?;
            state.sums_being_filled -= 1;
            if (r1 != .Whole || r2 != .Whole) return .NotRead;
            if (s1.texts.items.len > 1 && s2.texts.items.len > 1) return .NotRead;
            state.texts.appendSlice(s1.texts.items)?;
            state.texts.appendSlice(s2.texts.items)?;
            return .Whole;
        }
        if (node.kind == .Template) {
            state.sums_being_filled += 1;
            let ok = true;
            for (hole of node.items) {
                let sh = FollowingState.init(_.allocator);
                const rh = _.follow(*sh, hole, depth)?;
                if (rh != .Whole) { ok = false; break; }
                state.texts.appendSlice(sh.texts.items)?;
            }
            state.sums_being_filled -= 1;
            return if (ok) .Whole else .NotRead;
        }
        return .NotRead;
    }

    fn finish(*_): NamesFinishOutput! {
        let out = NamesFinishOutput.init(_.allocator);
        let tp = _.findTextsPassed()?;
        defer tp.deinit();
        out.texts_passed.appendSlice(tp.items)?;
        for (spy of _.request.spy_calls) {
            if (spy.has_known_name || _.request.isDead(spy.call) || _.isNamespaceInSight(spy.object, 0)) continue;
            let state = FollowingState.init(_.allocator);
            let read: ReadStatus = .NotRead;
            if (spy.call < _.request.exprs.len && _.request.exprs[spy.call].kind == .Call) {
                const cid = _.request.exprs[spy.call].call_id;
                if (cid < _.request.calls.len && _.request.calls[cid].args.len >= 2) {
                    read = _.follow(*state, _.request.calls[cid].args[1], 0)?;
                }
            }
            if (read == .FromOutside) out.spies_under_names_from_outside = true;
            if (read == .NotRead) out.spies_under_names_that_nobody_reads = true;
            if (read != .NotRead) {
                out.spies_read.append(spy.call)?;
                out.names_of_spies_read.appendSlice(state.texts.items)?;
            }
        }
        std.mem.sort(Atom, _.names_stored.items, {}, atomLessThan);
        if (_.names_stored.items.len > 1) {
            let w: usize = 1; let r: usize = 1;
            while (r < _.names_stored.items.len) : (r += 1) {
                if (_.names_stored.items[r] != _.names_stored.items[w - 1]) { _.names_stored.items[w] = _.names_stored.items[r]; w += 1; }
            }
            _.names_stored.items.len = w;
        }
        out.names_stored_on_unknown_objects.appendSlice(_.names_stored.items)?;
        out.names_stored_above_literals.appendSlice(_.names_stored_above_literals.items)?;
        return move out;
    }
}

pub struct NamesOfHelpers {
    names: std.array_list.Managed(Atom),
    texts_passed: std.array_list.Managed(usize),

    static fn init(allocator: std.mem.Allocator): NamesOfHelpers {
        return NamesOfHelpers{
            names: std.array_list.Managed(Atom).init(allocator),
            texts_passed: std.array_list.Managed(usize).init(allocator),
        };
    }

    ~init() {
        _.names.deinit();
        _.texts_passed.deinit();
    }
}

pub struct HelperFileRecord {
    export_targets: []const FileId = "",
    site_file_targets: []const FileId = "",
    texts_passed: []const SiteAtomPair = "",
}

fn findHelperIndex(helpers: []const FileId, target: FileId): usize? {
    let lo: usize = 0; let hi: usize = helpers.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (helpers[mid] == target) return mid;
        if (helpers[mid] < target) lo = mid + 1 else hi = mid;
    }
    return null;
}

fn findHelpersBehind(
    allocator: std.mem.Allocator,
    records: []const HelperFileRecord,
    taker: FileId,
    helpers: []const FileId,
): std.array_list.Managed(usize)! {
    let reached = std.array_list.Managed(FileId).init(allocator);
    defer reached.deinit();
    reached.append(taker)?;
    let looked_at: usize = 0;
    while (looked_at < reached.items.len) : (looked_at += 1) {
        const f = reached.items[looked_at];
        if (f >= records.len) continue;
        for (again of records[f].export_targets) {
            let seen = false;
            for (r of reached.items) { if (r == again) { seen = true; break; } }
            if (!seen) reached.append(again)?;
        }
    }
    let positions = std.array_list.Managed(usize).init(allocator);
    for (r of reached.items) {
        if (pos := findHelperIndex(helpers, r)) positions.append(pos)?;
    }
    return move positions;
}

pub fn settleNamesOfHelpers(
    allocator: std.mem.Allocator,
    records: []const HelperFileRecord,
    compiled_files: []const FileId,
    helpers: []const FileId,
): NamesOfHelpers! {
    if (helpers.len == 0) return NamesOfHelpers.init(allocator);
    let settled = NamesOfHelpers.init(allocator);
    settled.texts_passed.appendNTimes(0, helpers.len)?;
    for (file of compiled_files) {
        if (file >= records.len) continue;
        const rec = records[file];
        for (tp of rec.texts_passed) {
            if (tp.site >= rec.site_file_targets.len) continue;
            const taker = rec.site_file_targets[tp.site];
            if (taker == NODE_NONE) continue;
            let behind = findHelpersBehind(allocator, records, taker, helpers)?;
            defer behind.deinit();
            for (pos of behind.items) settled.texts_passed.items[pos] += 1;
            if (behind.items.len > 0) settled.names.append(tp.text)?;
        }
    }
    return move settled;
}
