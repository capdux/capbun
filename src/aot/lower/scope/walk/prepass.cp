// Source: bun-v1.5.0 src/aot/lower/scope/walk/prepass.rs | Eco: decouple

import lexical_owners from "../lexical_owners.cp";

pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const ParamId = u32;

pub struct EvalVariableScopes {
    scopes: std.array_list.Managed(ScopeId),
    parameter_scopes: std.array_list.Managed(ScopeId),
    ~init() { _.scopes.deinit(); _.parameter_scopes.deinit(); }
}

pub struct ExprBindingUse { expr: ExprId, binding: u64 }
pub struct ClassBindingUse { class_id: ClassId, binding: u64 }
pub struct ClassDecorator { class_id: ClassId, expression: ExprId }

pub struct ImplicitUses {
    jsx_uses: std.array_list.Managed(ExprBindingUse),
    metadata_uses: std.array_list.Managed(ClassBindingUse),
    ~init() { _.jsx_uses.deinit(); _.metadata_uses.deinit(); }
}

fn find_parameter_class(bound: auto, parameter: ParamId): ClassId? {
    const fn_id = bound.param_fn[parameter].some() ?? return null;
    return bound.function_class(fn_id);
}

fn is_variable_scope(kind: auto): bool {
    return switch (kind) { .File, .Fn, .Module, .Enum => true, else => false };
}

pub fn collect_eval_variable_scopes(allocator: std.mem.Allocator, hir: auto, bound: auto, decisions: auto): EvalVariableScopes! {
    let scopes = std.array_list.Managed(ScopeId).init(allocator);
    errdefer scopes.deinit();
    let parameter_scopes = std.array_list.Managed(ScopeId).init(allocator);
    errdefer parameter_scopes.deinit();
    for (entry of bound.runtime.eval_scopes()) {
        if (!entry.eval.is_sloppy || decisions.is_dead_expr(entry.call)) continue;
        let from_kind = bound.block_scope_kind();
        let cur: ScopeId? = entry.eval.scope;
        while (scope := cur) {
            const kind = bound.scopes[scope].kind;
            if (is_variable_scope(kind)) {
                switch (kind) {
                    .Fn function => {
                        if (bound.is_among_parameters(hir, function, from_kind, hir.exprAt(entry.call).pos)) parameter_scopes.append(scope)?
                        else scopes.append(scope)?;
                    }
                    else => scopes.append(scope)?,
                }
                break;
            }
            from_kind = kind;
            cur = lexical_owners.parent_scope(bound, scope);
        }
    }
    sort_unique_u32(*scopes);
    sort_unique_u32(*parameter_scopes);
    return EvalVariableScopes{ scopes: move scopes, parameter_scopes: move parameter_scopes };
}

pub fn collect_inner_module_parameters(allocator: std.mem.Allocator, hir: auto, bound: auto, callbacks: []const FnId): std.array_list.Managed(SymbolId)! {
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    errdefer symbols.deinit();
    for (callback of callbacks) {
        for (parameter of hir.fnAt(callback).params.iter()) {
            const sym = bound.declared_symbol(.{ Param: hir.paramAt(parameter).pat });
            if (sym.is_some()) symbols.append(sym)?;
        }
    }
    sort_unique_u32(*symbols);
    return symbols;
}

pub fn collect_implicit_uses(allocator: std.mem.Allocator, bound: auto): ImplicitUses! {
    let jsx_uses = std.array_list.Managed(ExprBindingUse).init(allocator);
    errdefer jsx_uses.deinit();
    let metadata_uses = std.array_list.Managed(ClassBindingUse).init(allocator);
    errdefer metadata_uses.deinit();
    for (reference of bound.runtime.implicit_references()) {
        const binding = switch (reference.binding) {
            .Symbol, .Arguments, .CommonJs => reference.binding.encode(),
            .Free => continue,
        };
        const class_opt: ClassId? = switch (reference.node) {
            .Expr expression => { jsx_uses.append(ExprBindingUse{ expr: expression, binding: binding })?; continue; }
            .Member member => bound.member_class(member),
            .Param parameter => find_parameter_class(bound, parameter),
            else => null,
        };
        std.debug.assert(class_opt != null);
        if (cid := class_opt) metadata_uses.append(ClassBindingUse{ class_id: cid, binding: binding })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(ExprBindingUse, jsx_uses.items, empty_ctx, compare_expr_use);
    std.mem.sort(ClassBindingUse, metadata_uses.items, empty_ctx, compare_class_use);
    return ImplicitUses{ jsx_uses: move jsx_uses, metadata_uses: move metadata_uses };
}

pub fn collect_class_decorators(allocator: std.mem.Allocator, hir: auto, bound: auto): std.array_list.Managed(ClassDecorator)! {
    let decorators = std.array_list.Managed(ClassDecorator).init(allocator);
    errdefer decorators.deinit();
    decorators.ensureTotalCapacity(hir.decorators.len)?;
    for (entry of hir.decorators) {
        const class_opt: ClassId? = switch (entry.owner) {
            .Class cid => cid,
            .Member member => bound.member_class(member),
            .Param parameter => find_parameter_class(bound, parameter),
        };
        if (cid := class_opt) decorators.appendAssumeCapacity(ClassDecorator{ class_id: cid, expression: entry.expression });
    }
    const empty_ctx: void = undefined;
    std.mem.sort(ClassDecorator, decorators.items, empty_ctx, compare_class_decorator);
    return decorators;
}

fn compare_u32(_: void, a: u32, b: u32): bool { return a < b; }
fn compare_expr_use(_: void, a: ExprBindingUse, b: ExprBindingUse): bool { return a.expr < b.expr; }
fn compare_class_use(_: void, a: ClassBindingUse, b: ClassBindingUse): bool { return a.class_id < b.class_id; }
fn compare_class_decorator(_: void, a: ClassDecorator, b: ClassDecorator): bool { return a.class_id < b.class_id; }
fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    const empty_ctx: void = undefined;
    std.mem.sort(u32, list.items, empty_ctx, compare_u32);
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    list.shrinkRetainingCapacity(w);
}
