// Source: bun-v1.5.0 src/sema/module_format/main_module.rs | Eco: standalone
//! Recognizes `require.main === module` (and `==`, `!=`, `!==`, with either operand order or TS assertions).

pub type ExprId = u32;
pub type Atom = u32;

/// Well-known atom ID for `"main"` (callers may override via `HirMainModuleView.atom_main`).
pub const KNOWN_MAIN_ATOM: Atom = 1;

pub enum BinOp: u8 {
    EqEq,
    EqEqEq,
    NotEq,
    NotEqEq,
    Other,
}

pub enum CommonJsVariable: u8 {
    Module,
    Require,
    Exports,
}

pub enum MemberKeyKind: u8 {
    Name,
    PrivateName,
    Computed,
}

pub struct BinaryExprInfo {
    op: BinOp = .Other,
    left: ExprId = 0,
    right: ExprId = 0,
}

pub struct MemberKeyInfo {
    object: ExprId = 0,
    kind: MemberKeyKind = .Computed,
    name: Atom = 0,
}

pub struct ParentExprInfo {
    is_expr: bool = false,
    expr_id: ExprId? = null,
}

pub const TypeAssertionOperandFn = *const fn (*!?, ExprId) ExprId?;
pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;
pub const BinaryExprFn = *const fn (*!?, ExprId) BinaryExprInfo?;
pub const MemberKeyFn = *const fn (*!?, ExprId) MemberKeyInfo?;
pub const ParentOfExprFn = *const fn (*!?, ExprId) ParentExprInfo;
pub const IsFreeCommonJsFn = *const fn (*!?, *!?, ExprId, CommonJsVariable) bool;
pub const MayBeModifiedFn = *const fn (*!?, *!?, CommonJsVariable) bool;

/// Standalone read-only view of `hir::File` for main-module comparison checks.
pub struct HirMainModuleView {
    ctx: *!? = null,
    atom_main: Atom = KNOWN_MAIN_ATOM,
    type_assertion_operand_fn: TypeAssertionOperandFn? = null,
    skip_type_assertions_fn: SkipTypeAssertionsFn? = null,
    binary_expr_fn: BinaryExprFn? = null,
    member_key_fn: MemberKeyFn? = null,

    fn typeAssertionOperand(id: ExprId): ExprId? {
        if (f := _.type_assertion_operand_fn) return f(_.ctx, id);
        return null;
    }

    fn skipTypeAssertions(id: ExprId): ExprId {
        if (f := _.skip_type_assertions_fn) return f(_.ctx, id);
        return id;
    }

    fn binaryExpr(id: ExprId): BinaryExprInfo? {
        if (f := _.binary_expr_fn) return f(_.ctx, id);
        return null;
    }

    fn memberKey(id: ExprId): MemberKeyInfo? {
        if (f := _.member_key_fn) return f(_.ctx, id);
        return null;
    }
}

/// Standalone read-only view of `bind::Bound` for main-module comparison checks.
pub struct BoundMainModuleView {
    ctx: *!? = null,
    parent_of_expr_fn: ParentOfExprFn? = null,
    is_free_common_js_fn: IsFreeCommonJsFn? = null,
    may_be_modified_fn: MayBeModifiedFn? = null,

    fn parentOfExpr(id: ExprId): ParentExprInfo {
        if (f := _.parent_of_expr_fn) return f(_.ctx, id);
        return ParentExprInfo{};
    }

    fn isFreeCommonJs(hir: HirMainModuleView, id: ExprId, variable: CommonJsVariable): bool {
        if (f := _.is_free_common_js_fn) return f(hir.ctx, _.ctx, id, variable);
        return false;
    }

    fn mayBeModified(hir: HirMainModuleView, variable: CommonJsVariable): bool {
        if (f := _.may_be_modified_fn) return f(hir.ctx, _.ctx, variable);
        return true;
    }
}

/// Walks up enclosing type assertions from `module` to find a `require.main === module` comparison.
pub fn findMainModuleComparison(
    hir: HirMainModuleView,
    bound: BoundMainModuleView,
    module: ExprId,
): ExprId? {
    let operand = module;
    while (true) {
        const parent_info = bound.parentOfExpr(operand);
        if (!parent_info.is_expr) return null;
        const parent = parent_info.expr_id ?? return null;
        if (hir.typeAssertionOperand(parent) == null) {
            if (found := mainModuleOperand(hir, bound, parent)) {
                return if (found == module) parent else null;
            }
            return null;
        }
        operand = parent;
    }
}

/// Returns the `module` operand if `comparison` compares `require.main` to `module`
/// and neither `module` nor `require` may be modified.
pub fn settledMainModuleOperand(
    hir: HirMainModuleView,
    bound: BoundMainModuleView,
    comparison: ExprId,
): ExprId? {
    const module = mainModuleOperand(hir, bound, comparison) ?? return null;
    const is_settled = !bound.mayBeModified(hir, .Module) && !bound.mayBeModified(hir, .Require);
    return if (is_settled) module else null;
}

/// Returns the `module` operand of a `require.main ==/===/!=/!== module` comparison (either order).
pub fn mainModuleOperand(
    hir: HirMainModuleView,
    bound: BoundMainModuleView,
    comparison: ExprId,
): ExprId? {
    const bin = hir.binaryExpr(comparison) ?? return null;
    const is_eq_op = switch (bin.op) {
        .EqEq, .EqEqEq, .NotEq, .NotEqEq => true,
        .Other => false,
    };
    if (!is_eq_op) return null;

    const left = hir.skipTypeAssertions(bin.left);
    const right = hir.skipTypeAssertions(bin.right);
    if (bound.isFreeCommonJs(hir, left, .Module) && isRequireMain(hir, bound, right)) {
        return left;
    }
    if (bound.isFreeCommonJs(hir, right, .Module) && isRequireMain(hir, bound, left)) {
        return right;
    }
    return null;
}

fn isRequireMain(hir: HirMainModuleView, bound: BoundMainModuleView, e: ExprId): bool {
    const mk = hir.memberKey(e) ?? return false;
    if (mk.kind != .Name) return false;
    const object = hir.skipTypeAssertions(mk.object);
    return mk.name == hir.atom_main && bound.isFreeCommonJs(hir, object, .Require);
}
