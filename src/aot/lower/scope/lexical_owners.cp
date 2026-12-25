// Source: bun-v1.5.0 src/aot/lower/scope/lexical_owners.rs | Eco: decouple

pub const ScopeId = u32;
pub const SymbolId = u32;
pub const FnId = u32;

pub struct ScopeObjectSearch {
    start: ScopeId,
    until: ScopeId,
    declaring_scope: ScopeId,
    pos: u32,
    asks_with_objects_alone: bool,
}

pub fn parent_scope(bound: auto, scope: ScopeId): ScopeId? {
    return bound.scopes[scope].parent.some();
}

pub fn compute_lexical_owners(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
): std.array_list.Managed(ScopeId)! {
    let owners = std.array_list.Managed(ScopeId).init(allocator);
    errdefer owners.deinit();
    owners.ensureTotalCapacity(bound.scopes.len)?;
    let idx: u32 = 0;
    while (idx < bound.scopes.len) : (idx += 1) {
        const id: ScopeId = idx;
        const parent = bound.scopes[idx].parent.some();
        if (p := parent) std.debug.assert(p < id);
        const unit = bound.code_unit(id);
        let starts_unit = true;
        if (p := parent) starts_unit = bound.code_unit(p) != unit;
        const is_lexical_owner: bool = switch (unit) {
            .File => starts_unit,
            .FieldInitializer member => starts_unit && !bound.is_field_assigned_behind_class(member),
            .Function function => starts_unit && hir.fnAt(function).kind != .Arrow,
        };
        let owner: ScopeId = id;
        if (!is_lexical_owner) {
            if (p := parent) owner = owners.items[p];
        }
        owners.appendAssumeCapacity(owner);
    }
    return owners;
}

pub fn find_container_binding(bound: auto, from_scope: ScopeId, container: SymbolId): SymbolId {
    let cur: ScopeId? = from_scope;
    while (scope := cur) {
        const decl_opt = switch (bound.scopes[scope].kind) {
            .Module module => .{ Module: module },
            .Enum decl => .{ Enum: decl },
            else => null,
        };
        if (declaration := decl_opt) {
            if (binding := bound.declared_symbol(declaration).some()) {
                const names_container = bound.exported_value(binding) == container
                    || bound.symbol_of_declaration(declaration) == container;
                if (names_container) {
                    if (parameter := bound.container_parameter(scope).some()) return parameter;
                }
            }
        }
        cur = parent_scope(bound, scope);
    }
    return bound.file_binding(container);
}

pub fn find_binding_looked_for(bound: auto, from_scope: ScopeId, binding: auto): @TypeOf(binding) {
    const symbol = switch (binding) {
        .Symbol s => s,
        else => return binding,
    };
    if (container := bound.symbol(symbol).parent.some()) {
        if (container != bound.file_symbol) {
            return .{ Symbol: find_container_binding(bound, from_scope, container) };
        }
    }
    return binding;
}

/// Whether the code at `pos` is in the text of the only eval of `function`, which runs once in an activation.
fn is_in_only_eval(hir: auto, bound: auto, function: FnId, pos: u32): bool {
    let found_call: u32? = null;
    for (it of hir.known_evaluations) {
        if (!it.is_in_global_scope() && pos >= it.start && pos < it.end) {
            found_call = it.call;
            break;
        }
    }
    const eval_call = found_call ?? return false;
    let only_eval: u32? = null;
    for (entry of bound.runtime.eval_scopes()) {
        if (bound.code_unit(entry.eval.scope) == .{ Function: function }) {
            if (only_eval != null) return false;
            only_eval = entry.call;
        }
    }
    const eval_expr = only_eval ?? return false;
    const is_matching_call = switch (hir.exprAt(eval_expr).kind) {
        .Call call => call == eval_call,
        else => false,
    };
    if (!is_matching_call) return false;
    const at = hir.exprAt(eval_expr).pos;
    const fn_start = hir.fnAt(function).start;
    for (statement of hir.stmts) {
        const is_loop = switch (statement.kind) {
            .For, .While, .DoWhile, .ForOf, .ForIn => true,
            else => false,
        };
        if (is_loop && at >= statement.start && at < statement.loc.end && statement.start > fn_start) {
            return false;
        }
    }
    return true;
}

pub fn for_each_scope_object(
    hir: auto,
    bound: auto,
    search: ScopeObjectSearch,
    ctx: auto,
    visit: auto,
) {
    let from_kind = bound.block_scope_kind();
    let cur: ScopeId? = search.start;
    while (scope := cur) {
        if (scope == search.until) break;
        const kind = bound.scopes[scope].kind;
        switch (kind) {
            .With => visit(ctx, bound.make_slot_ref(scope, .WithObject)),
            .Fn function => {
                if (!search.asks_with_objects_alone) {
                    if (!bound.is_among_parameters(hir, function, from_kind, search.pos)
                        && !is_in_only_eval(hir, bound, function, search.pos))
                    {
                        visit(ctx, bound.make_slot_ref(scope, .EvalVariables));
                    }
                    if (scope != search.declaring_scope) {
                        visit(ctx, bound.make_slot_ref(scope, .ParameterEvalVariables));
                    }
                }
            }
            else => {
                if (!search.asks_with_objects_alone) {
                    visit(ctx, bound.make_slot_ref(scope, .EvalVariables));
                }
            }
        }
        from_kind = kind;
        cur = parent_scope(bound, scope);
    }
}
