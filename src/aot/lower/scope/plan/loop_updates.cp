// Source: bun-v1.5.0 src/aot/lower/scope/plan/loop_updates.rs | Eco: decouple

pub const ScopeId = u32;
pub const ExprId = u32;
pub const StmtId = u32;

pub struct LoopUpdate { scope: ScopeId, update: ExprId }

pub fn is_let_declaration(hir: auto, statement: StmtId): bool {
    if (statement == 0) return false;
    const declarations = switch (hir.stmtAt(statement).kind) {
        .Var d => d,
        else => return false,
    };
    return !declarations.is_empty() && hir.varDeclAt(declarations.at(0)).kind == .Let;
}

pub fn collect_loop_updates(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    walk: auto,
): std.array_list.Managed(LoopUpdate)! {
    let updates = std.array_list.Managed(LoopUpdate).init(allocator);
    errdefer updates.deinit();
    for (walked of walk.loops) {
        const for_stmt = switch (hir.stmtAt(walked.statement).kind) {
            .For f => f,
            else => continue,
        };
        if (!is_let_declaration(hir, for_stmt.init)) continue;
        const scope = bound.own_scope(walked.statement).some() ?? continue;
        const update = for_stmt.update.some() ?? continue;
        updates.append(LoopUpdate{ scope: scope, update: update })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(LoopUpdate, updates.items, empty_ctx, compare_loop_update);
    return updates;
}

fn compare_loop_update(_: void, a: LoopUpdate, b: LoopUpdate): bool { return a.scope < b.scope; }

fn collect_store_targets(
    allocator: std.mem.Allocator,
    context: auto,
    update: ExprId,
): (std.array_list.Managed(ExprId)?)! {
    const hir = context.input.hir;
    const bound = context.input.bound;
    let targets = std.array_list.Managed(ExprId).init(allocator);
    errdefer targets.deinit();
    let pending = std.array_list.Managed(u64).init(allocator);
    defer pending.deinit();
    pending.append(context.make_expr_node(update))?;
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        if (expr := context.as_expr_node(node)) {
            if (bound.is_store_target(expr)) targets.append(expr)?;
            context.push_children(hir, node, *pending)?;
        } else {
            targets.deinit();
            return null;
        }
    }
    return targets;
}

pub fn is_stored_only_by_own_loop_update(
    allocator: std.mem.Allocator,
    context: auto,
    binding: auto,
): bool {
    const symbol = switch (binding) {
        .Symbol s => s,
        else => return false,
    };
    const update = find_loop_update(context.loop_updates, context.scope_of(binding)) ?? return false;
    if (context.input.bound.is_visible_to_eval(symbol)) return false;
    let targets = (collect_store_targets(allocator, context, update) catch return false) ?? return false;
    defer targets.deinit();
    return context.is_stable_ignoring_targets(symbol, targets.items);
}

fn find_loop_update(updates: []const LoopUpdate, scope: ScopeId): ExprId? {
    for (entry of updates) {
        if (entry.scope == scope) return entry.update;
    }
    return null;
}
