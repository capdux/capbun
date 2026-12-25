// Source: bun-v1.5.0 src/aot/test_runs/out_of_sight.rs | Eco: decouple

import builtins_table from "../builtins/table.cp";

pub type ExprId = u32; pub type StmtId = u32; pub type VarDeclId = u32; pub type SymbolId = u32;
pub type BuiltinId = builtins_table.BuiltinId;
pub const NODE_NONE: u32 = 0xFFFF_FFFF;

pub enum ExprKind: u8 { Other = 0, Ident = 1, Dot = 2, Index = 3, Call = 4, New = 5, TaggedTemplate = 6, Assign = 7, Unary = 8, Binary = 9, Cond = 10, Template = 11, TypeAssertion = 12 }
pub enum BinOp: u8 { Other = 0, And = 1, Or = 2, Nullish = 3, Comma = 4 }
pub enum StmtKind: u8 { Other = 0, Expr = 1, If = 2, While = 3, DoWhile = 4, For = 5 }
pub enum PatKind: u8 { Missing = 0, Ident = 1, Object = 2, Array = 3 }
pub enum ParentKind: u8 { Other = 0, Expr = 1, Stmt = 2, VarInit = 3 }

pub struct ParentRef { kind: ParentKind = .Other, id: u32 = NODE_NONE }
pub struct HirExpr { kind: ExprKind = .Other, bin_op: BinOp = .Other, left: ExprId = NODE_NONE, right: ExprId = NODE_NONE, third: ExprId = NODE_NONE, args: []const ExprId = "" }
pub struct HirStmt { kind: StmtKind = .Other, test_expr: ExprId = NODE_NONE }
pub struct VarDeclInfo { pat_kind: PatKind = .Missing, declared_symbol: SymbolId = NODE_NONE, all_named_non_rest_props: bool = false }

pub struct HirView {
    exprs: []const HirExpr = "", stmts: []const HirStmt = "", var_decls: []const VarDeclInfo = "",
    fn skipTypeAssertions(value: ExprId): ExprId {
        let cur = value;
        while (cur < _.exprs.len && _.exprs[cur].kind == .TypeAssertion) {
            const next = _.exprs[cur].left;
            if (next == cur || next == NODE_NONE) break;
            cur = next;
        }
        return cur;
    }
    fn typeAssertionOperand(expr: ExprId): ExprId? {
        return if (expr < _.exprs.len && _.exprs[expr].kind == .TypeAssertion) _.exprs[expr].left else null;
    }
}

pub struct BoundView {
    expr_parent: []const ParentRef = "", eval_scopes: []const bool = "",
    fn parentOfExpr(expr: ExprId): ParentRef { return if (expr < _.expr_parent.len) _.expr_parent[expr] else ParentRef{}; }
    fn hasEvalScope(expr: ExprId): bool { return expr < _.eval_scopes.len && _.eval_scopes[expr]; }
}

pub struct FinishedFileView { hir: HirView = HirView{}, bound: BoundView = BoundView{}, known_constants: []const bool = "" }

pub struct ResolvedBuiltinsView {
    expr_builtins: []const BuiltinId? = "", expr_dynamic_globals: []const BuiltinId? = "", symbol_has_builtin: []const bool = "",
    fn builtinOfExpression(expr: ExprId): BuiltinId? { return if (expr < _.expr_builtins.len) _.expr_builtins[expr] else null; }
    fn dynamicGlobalOfExpression(expr: ExprId): BuiltinId? { return if (expr < _.expr_dynamic_globals.len) _.expr_dynamic_globals[expr] else null; }
    fn hasSymbolBuiltin(sym: SymbolId): bool { return sym < _.symbol_has_builtin.len && _.symbol_has_builtin[sym]; }
}

fn objectHeldAt(place: BuiltinId): BuiltinId {
    return if (builtins_table.has_flag(place, builtins_table.BuiltinFlags.IS_GLOBAL_OBJECT)) .GlobalThis else builtins_table.canonical_id(place);
}

fn takesNoNames(holder: BuiltinId): bool {
    return builtins_table.has_flag(holder, builtins_table.BuiltinFlags.IS_LOCKED_OBJECT) ||
        builtins_table.has_flag(holder, builtins_table.BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES);
}

fn evaluatesText(id: BuiltinId): bool {
    return builtins_table.has_flag(id, builtins_table.BuiltinFlags.EVALUATES_TEXT) ||
        builtins_table.has_flag(builtins_table.canonical_id(id), builtins_table.BuiltinFlags.EVALUATES_TEXT);
}

pub fn findOutermostAssertion(request: FinishedFileView, start: ExprId): ExprId {
    let value = start;
    while (true) {
        const p = request.bound.parentOfExpr(value);
        if (p.kind != .Expr) break;
        if (op := request.hir.typeAssertionOperand(p.id)) {
            if (op == value) { value = p.id; continue; }
        }
        break;
    }
    return value;
}

fn findWhereValueStands(request: FinishedFileView, start: ExprId): ExprId {
    let value = start;
    while (true) {
        const p = request.bound.parentOfExpr(value);
        if (p.kind != .Expr || p.id >= request.hir.exprs.len) break;
        let is_assert = false;
        if (op := request.hir.typeAssertionOperand(p.id)) is_assert = op == value;
        const pn = request.hir.exprs[p.id];
        const is_comma_right = pn.kind == .Binary && pn.bin_op == .Comma && pn.right == value;
        if (is_assert || is_comma_right) value = p.id else break;
    }
    return value;
}

pub fn isKnownConstant(request: FinishedFileView, value: ExprId): bool {
    const resolved = request.hir.skipTypeAssertions(value);
    return resolved < request.known_constants.len && request.known_constants[resolved];
}

fn isTestedOrDropped(request: FinishedFileView, stmt: StmtId, value: ExprId): bool {
    if (stmt >= request.hir.stmts.len) return false;
    const node = request.hir.stmts[stmt];
    return switch (node.kind) {
        .Expr => true,
        .If, .While, .DoWhile, .For => node.test_expr == value,
        else => false,
    };
}

fn isFollowedFromDeclaration(request: FinishedFileView, builtins: ResolvedBuiltinsView, decl_id: VarDeclId, is_whole_initializer: bool): bool {
    if (!is_whole_initializer || decl_id >= request.hir.var_decls.len) return false;
    const decl = request.hir.var_decls[decl_id];
    return switch (decl.pat_kind) {
        .Ident => decl.declared_symbol != NODE_NONE && builtins.hasSymbolBuiltin(decl.declared_symbol),
        .Object => decl.all_named_non_rest_props,
        .Array, .Missing => false,
    };
}

pub fn goesOutOfSight(request: FinishedFileView, builtins: ResolvedBuiltinsView, mention: ExprId): bool {
    let value = mention;
    let is_whole = true;
    while (true) {
        const p = request.bound.parentOfExpr(value);
        const user = switch (p.kind) {
            .Expr => p.id,
            .Stmt => return !isTestedOrDropped(request, p.id, value),
            .VarInit => return !isFollowedFromDeclaration(request, builtins, p.id, is_whole),
            .Other => return true,
        };
        if (user >= request.hir.exprs.len) return true;
        if (op := request.hir.typeAssertionOperand(user)) {
            if (op == value) { value = user; continue; }
        }
        const node = request.hir.exprs[user];
        switch (node.kind) {
            .Binary => {
                if (node.bin_op == .And && node.left == value) return false;
                if (node.bin_op == .And || node.bin_op == .Or || node.bin_op == .Nullish) {
                    is_whole = false;
                } else if (node.bin_op == .Comma && node.right == value) {
                    is_whole = false;
                } else return false;
            },
            .Cond => { if (node.left != value) is_whole = false else return false; },
            .Index => { return if (node.left == value) !isKnownConstant(request, node.right) else false; },
            .Call, .New, .TaggedTemplate => { return node.left != value; },
            .Assign => { return node.left != value; },
            .Unary, .Dot, .Template => return false,
            else => return true,
        }
        value = user;
    }
}

fn builtinIdLessThan(_: void, a: BuiltinId, b: BuiltinId): bool { return @intFromEnum(a) < @intFromEnum(b); }

pub struct ObjectsOutOfSight {
    request: FinishedFileView,
    builtins: ResolvedBuiltinsView,
    evaluates_unknown_text: bool = false,
    evaluates_unknown_text_among_its_names: bool = false,
    closed_holders: std.array_list.Managed(BuiltinId),

    static fn init(allocator: std.mem.Allocator, request: FinishedFileView, builtins: ResolvedBuiltinsView): ObjectsOutOfSight {
        return ObjectsOutOfSight{
            request: request,
            builtins: builtins,
            closed_holders: std.array_list.Managed(BuiltinId).init(allocator),
        };
    }

    ~init() { _.closed_holders.deinit(); }

    fn isOfExpect(callee: ExprId): bool {
        let part = callee;
        while (true) {
            part = _.request.hir.skipTypeAssertions(part);
            if (known := _.builtins.builtinOfExpression(part)) return builtins_table.is_of_expect(known);
            if (part >= _.request.hir.exprs.len) return false;
            const node = _.request.hir.exprs[part];
            if (node.kind == .Dot || node.kind == .Call) part = node.left else return false;
        }
    }

    fn isCalledAsDirectEval(mention: ExprId): bool {
        const p = _.request.bound.parentOfExpr(findOutermostAssertion(_.request, mention));
        return p.kind == .Expr && _.request.bound.hasEvalScope(p.id);
    }

    fn mayEvaluateUnknownText(mention: ExprId, evaluator: BuiltinId): bool {
        const callee = findWhereValueStands(_.request, mention);
        const p = _.request.bound.parentOfExpr(callee);
        if (p.kind != .Expr || p.id >= _.request.hir.exprs.len) return goesOutOfSight(_.request, _.builtins, mention);
        const node = _.request.hir.exprs[p.id];
        if (node.kind != .Call && node.kind != .New) return goesOutOfSight(_.request, _.builtins, mention);
        if (node.left != callee) return !_.isOfExpect(node.left);
        if (builtins_table.canonical_id(evaluator) == builtins_table.canonical_id(.Function)) {
            for (op of node.args) { if (!isKnownConstant(_.request, op)) return true; }
            return false;
        }
        return node.args.len > 0 && !isKnownConstant(_.request, node.args[0]);
    }

    fn lookAt(*_, expression: ExprId, kind: ExprKind)! {
        if (kind != .Ident && kind != .Dot && kind != .Index) return;
        const id_opt = _.builtins.dynamicGlobalOfExpression(expression) ?? _.builtins.builtinOfExpression(expression);
        const id = id_opt ?? return;
        if (evaluatesText(id)) {
            const may_eval = _.mayEvaluateUnknownText(expression, id);
            if (may_eval) {
                _.evaluates_unknown_text = true;
                if (_.isCalledAsDirectEval(expression)) _.evaluates_unknown_text_among_its_names = true;
            }
        }
        const obj = objectHeldAt(id);
        if (takesNoNames(obj) && goesOutOfSight(_.request, _.builtins, expression)) _.closed_holders.append(obj)?;
    }

    fn takeClosedHolders(*_, allocator: std.mem.Allocator): std.array_list.Managed(BuiltinId)! {
        let out = std.array_list.Managed(BuiltinId).init(allocator);
        out.appendSlice(_.closed_holders.items)?;
        _.closed_holders.clearRetainingCapacity();
        std.mem.sort(BuiltinId, out.items, {}, builtinIdLessThan);
        if (out.items.len > 1) {
            let w: usize = 1;
            let r: usize = 1;
            while (r < out.items.len) : (r += 1) {
                if (out.items[r] != out.items[w - 1]) { out.items[w] = out.items[r]; w += 1; }
            }
            out.items.len = w;
        }
        return move out;
    }
}
