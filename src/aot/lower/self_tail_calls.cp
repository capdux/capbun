// Source: bun-v1.5.0 src/aot/lower/self_tail_calls.rs | Eco: decouple

import ir_declared from "../ir/declared.cp";
import ir_ids from "../ir/ids.cp";
import ir_ssa from "../ir/ssa.cp";
import scope_mod from "./scope.cp";

pub const PositionFlags = ir_declared.PositionFlags;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const LocalVariable = ir_ssa.LocalVariable;
pub const BindingRef = scope_mod.BindingRef;
pub const Storage = scope_mod.Storage;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub struct ParamSymbolName {
    symbol: SymbolId,
    name: Atom,
}

pub struct SelfTailLoop {
    header: BlockId,
    parameters: std.array_list.Managed(ParamSymbolName),
    calls: std.array_list.Managed(ExprId),

    static fn init(
        allocator: std.mem.Allocator,
        header: BlockId,
    ): SelfTailLoop {
        return SelfTailLoop{
            header: header,
            parameters: std.array_list.Managed(ParamSymbolName).init(allocator),
            calls: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() {
        _.parameters.deinit();
        _.calls.deinit();
    }
}

pub struct NamedCallTarget {
    function: FnId,
    symbol: SymbolId,
}

pub struct TailCallsCollected {
    calls: std.array_list.Managed(ExprId),
    number_of_calls: usize,

    ~init() {
        _.calls.deinit();
    }
}

pub struct FoundSelfTailLoop {
    parameters: std.array_list.Managed(ParamSymbolName),
    calls: std.array_list.Managed(ExprId),
    modified: std.array_list.Managed(LocalVariable),

    ~init() {
        _.parameters.deinit();
        _.calls.deinit();
        _.modified.deinit();
    }
}

pub fn function_held_by(hir: auto, bound: auto, symbol: SymbolId): FnId? {
    const decl_opt = bound.initializing_declaration(symbol);
    if (decl_opt == null) return null;
    let function: FnId = 0;
    switch (decl_opt.?) {
        .Fn fn_id => function = fn_id,
        .Var name => {
            switch (bound.pat_parent_at(name)) {
                .Var declaration => {
                    if (bound.variable_kind(hir, declaration) != .Const) return null;
                    const init_expr = hir.varDeclAt(declaration).init;
                    if (hir.is_expr_none(init_expr)) return null;
                    switch (hir.exprAt(hir.skip_type_assertions(init_expr)).kind) {
                        .Fn fn_id => function = fn_id,
                        else => return null,
                    }
                }
                else => return null,
            }
        }
        else => return null,
    }
    const is_only_a_name = bound.is_stable_binding(symbol) && !bound.is_visible_to_eval(symbol) && bound.symbol(symbol).parent == null;
    return if (is_only_a_name) function else null;
}

pub fn function_named_by_call(hir: auto, bound: auto, site: auto): NamedCallTarget? {
    const callee = hir.skip_type_assertions(site.callee);
    if (site.chain != .No || hir.exprAt(callee).kind != .Ident) return null;
    let symbol: SymbolId = 0;
    switch (bound.binding(callee)) {
        .Symbol s => symbol = s,
        else => return null,
    }
    if (bound.dynamic_lookup_scope(.{ Expr: callee }) != null) return null;
    if (fn_id := function_held_by(hir, bound, symbol)) return NamedCallTarget{ function: fn_id, symbol: symbol };
    return null;
}

fn has_names_with_defaults(hir: auto, function: FnId): bool {
    const params = hir.fnAt(function).params;
    let idx: u32 = 0;
    while (idx < params.len) : (idx += 1) {
        const node = hir.paramAt(params.at(idx));
        if (node.flags.isRest() || hir.patAt(node.pat).kind != .Ident) return false;
    }
    return true;
}

fn is_never_undefined(hir: auto, value: ExprId): bool {
    const stripped = hir.skip_type_assertions(value);
    return switch (hir.exprAt(stripped).kind) {
        .Number, .String, .BigInt, .Template, .Array, .Object, .Null, .True, .False, .New => true,
        .Binary b => b.op != .Comma && b.op != .And && b.op != .Or && b.op != .Nullish,
        else => false,
    };
}

fn is_arithmetic(hir: auto, value: ExprId): bool {
    return switch (hir.exprAt(value).kind) {
        .Binary b => switch (b.op) {
            .Add, .Sub, .Mul, .Div, .Rem, .Pow, .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor => true,
            else => false,
        },
        else => false,
    };
}

fn is_quotient(hir: auto, bound: auto, value_in: ExprId): bool {
    const value = hir.skip_type_assertions(value_in);
    return switch (hir.exprAt(value).kind) {
        .Binary b => switch (b.op) {
            .Div => true,
            .Add, .Sub, .Mul, .Rem, .Pow => is_quotient(hir, bound, b.left) || is_quotient(hir, bound, b.right),
            else => false,
        },
        .Ident => blk: {
            let symbol: SymbolId = 0;
            switch (bound.binding(value)) {
                .Symbol s => symbol = s,
                else => break :blk false,
            }
            const decl_opt = bound.initializing_declaration(symbol);
            if (decl_opt == null) {
                break :blk false;
            }
            let name: u32 = 0;
            switch (decl_opt.?) {
                .Var n => name = n,
                else => break :blk false,
            }
            let declaration: u32 = 0;
            switch (bound.pat_parent_at(name)) {
                .Var d => declaration = d,
                else => break :blk false,
            }
            const initializer = hir.varDeclAt(declaration).init;
            break :blk bound.variable_kind(hir, declaration) == .Const
                && !hir.is_expr_none(initializer)
                && hir.exprAt(initializer).end <= hir.exprAt(value).pos
                && is_quotient(hir, bound, initializer);
        },
        else => false,
    };
}

fn push_tail_calls(file: auto, value_in: ExprId, calls: *std.array_list.Managed(ExprId)) {
    const hir = file.hir;
    if (hir.is_expr_none(value_in)) {
        return;
    }
    let value = value_in;
    while (operand := file.unconverted_operand(value)) {
        value = operand;
    }
    switch (hir.exprAt(value).kind) {
        .Call => calls.append(value) catch unreachable,
        .Cond c => {
            const branches = hir.branches(c.branches);
            push_tail_calls(file, branches.yes, calls);
            push_tail_calls(file, branches.no, calls);
        }
        .Binary b => {
            if (b.op == .Comma || b.op == .And || b.op == .Or || b.op == .Nullish) {
                push_tail_calls(file, b.right, calls);
            }
        }
        else => {}
    }
}

fn collect_tail_calls(
    allocator: std.mem.Allocator,
    file: auto,
    function: FnId,
): TailCallsCollected? {
    const hir = file.hir;
    const bound = file.bound;
    let calls = std.array_list.Managed(ExprId).init(allocator);
    let number_of_calls: usize = 0;
    let pending = hir.create_tree_node_list(allocator);
    defer pending.deinit();
    switch (hir.fnAt(function).body) {
        .Block statements => {
            let idx: u32 = 0;
            while (idx < statements.len) : (idx += 1) {
                pending.append(.{ Stmt: hir.id_at(statements, @as(usize, idx)) }) catch unreachable;
            }
        }
        .Expr expression => {
            push_tail_calls(file, expression, &calls);
            pending.append(.{ Expr: expression }) catch unreachable;
        }
        .None => {
            calls.deinit();
            return null;
        }
    }
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Function, .Class => { calls.deinit(); return null; }
            .Stmt stmt => switch (hir.stmtAt(stmt).kind) {
                .Return value => push_tail_calls(file, value, &calls),
                .Var decls => {
                    let d_idx: u32 = 0;
                    while (d_idx < decls.len) : (d_idx += 1) {
                        const kind = bound.variable_kind(hir, decls.at(d_idx));
                        if (kind != .Let && kind != .Const) { calls.deinit(); return null; }
                    }
                }
                .Fn, .Class, .Enum, .Module => { calls.deinit(); return null; }
                else => {}
            },
            .Expr expression => switch (hir.exprAt(expression).kind) {
                .This, .Super, .NewTarget, .Fn, .Class, .Await, .Yield => { calls.deinit(); return null; }
                .Ident => { if (bound.binding(expression) == .Arguments) { calls.deinit(); return null; } }
                .Call site => {
                    if (bound.eval_scope(expression) != null) { calls.deinit(); return null; }
                    if (named := function_named_by_call(hir, bound, hir.callAt(site))) {
                        if (named.function == function) number_of_calls += 1;
                    }
                }
                else => {}
            },
            .Pattern => {}
        }
        hir.push_children(node, &pending);
    }
    return TailCallsCollected{ calls: calls, number_of_calls: number_of_calls };
}

pub fn begin_self_tail_loop(lowering: auto, function: FnId) {
    if (!lowering.file.scopes.calls_itself(function)) return;
    const found = find_self_tail_loop(lowering, function) ?? return;
    const header = lowering.create_block();
    lowering.builder.declare_loop_header(header, found.modified.items);
    lowering.jump(header);
    lowering.builder.switch_to(header);
    lowering.builder.loop_hint();
    lowering.self_tail_loop = SelfTailLoop{ header: header, parameters: found.parameters, calls: found.calls };
}

pub fn end_self_tail_loop(lowering: auto) {
    if (entered := lowering.self_tail_loop) {
        lowering.self_tail_loop = null;
        lowering.builder.seal(entered.header);
    }
}

fn find_self_tail_loop(lowering: auto, function: FnId): FoundSelfTailLoop? {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const written = hir.fnAt(function);
    const top = bound.fn_scope(function);
    const is_plain_kind = written.kind == .Decl || written.kind == .Expr || written.kind == .Arrow;
    const is_plain = is_plain_kind
        && written.is_strict()
        && !written.flags.isAsync()
        && !written.flags.isGenerator()
        && (bound.has_simple_parameter_list(hir, function) || has_names_with_defaults(hir, function));
    if (!is_plain || lowering.file.scopes.has_environment(top)) {
        return null;
    }
    let parameters = std.array_list.Managed(ParamSymbolName).init(lowering.allocator);
    const positions = lowering.file.function_positions(function);
    let p_idx: u32 = 0;
    while (p_idx < written.params.len) : (p_idx += 1) {
        const node = hir.paramAt(written.params.at(p_idx));
        let ident_name: Atom = 0;
        switch (hir.patAt(node.pat).kind) {
            .Ident n => ident_name = n,
            else => { parameters.deinit(); return null; }
        }
        const symbol = bound.declared_symbol(.{ Param: node.pat });
        const placement_opt = lowering.file.scopes.placement(BindingRef{ Symbol: symbol });
        if (placement_opt == null) { parameters.deinit(); return null; }
        const is_promise = positions.parameters.items[@as(usize, p_idx)].flags.contains(PositionFlags.IS_INT32_PROMISE);
        let is_named_twice = false;
        for (other of parameters.items) { if (other.symbol == symbol) { is_named_twice = true; break; } }
        if (placement_opt.?.storage != Storage.Local || is_promise || is_named_twice) { parameters.deinit(); return null; }
        parameters.append(ParamSymbolName{ symbol: symbol, name: ident_name }) catch unreachable;
    }

    let is_modified = std.array_list.Managed(bool).init(lowering.allocator);
    defer is_modified.deinit();
    for (param of parameters.items) is_modified.append(!bound.is_stable_binding(param.symbol)) catch unreachable;

    let collected_opt = collect_tail_calls(lowering.allocator, lowering.file, function);
    if (collected_opt == null) { parameters.deinit(); return null; }
    let collected = collected_opt.?;
    let write_idx: usize = 0;
    for (call_expr of collected.calls.items) {
        let keep = false;
        switch (hir.exprAt(call_expr).kind) {
            .Call site => keep = is_call_of(lowering, function, hir.callAt(site)),
            else => {}
        }
        if (keep) { collected.calls.items[write_idx] = call_expr; write_idx += 1; }
    }
    collected.calls.shrinkRetainingCapacity(write_idx);
    const empty_ctx: void = undefined;
    std.mem.sort(ExprId, collected.calls.items, empty_ctx, comptime std.sort.asc(ExprId));

    let computes_argument = false;
    let passes_quotient = false;
    for (call_expr of collected.calls.items) {
        switch (hir.exprAt(call_expr).kind) {
            .Call site => {
                const args = hir.callAt(site).args;
                let a_idx: u32 = 0;
                while (a_idx < written.params.len) : (a_idx += 1) {
                    const arg_opt: ExprId? = if (a_idx < args.len) hir.id_at(args, @as(usize, a_idx)) else null;
                    const param_sym = parameters.items[@as(usize, a_idx)].symbol;
                    const passed_on = is_passed_on(lowering, arg_opt, param_sym);
                    if (!passed_on) is_modified.items[@as(usize, a_idx)] = true;
                    if (arg := arg_opt) {
                        if (is_arithmetic(hir, arg)) computes_argument = true;
                        if (is_quotient(hir, bound, arg)) passes_quotient = true;
                    }
                    const default_expr = hir.paramAt(written.params.at(a_idx)).default;
                    if (!hir.is_expr_none(default_expr)) {
                        const held: ExprId? = if (passed_on) default_expr else arg_opt;
                        const takes_default = if (h := held) !is_never_undefined(hir, h) else true;
                        if (takes_default || !bound.is_stable_binding(param_sym)) { parameters.deinit(); return null; }
                    }
                }
            }
            else => {}
        }
    }

    let has_invariant = false;
    for (m of is_modified.items) { if (!m) { has_invariant = true; break; } }
    const keeps_types = collected.calls.items.len == collected.number_of_calls && !passes_quotient;
    if (!computes_argument || !(has_invariant || keeps_types)) { parameters.deinit(); return null; }

    let modified = std.array_list.Managed(LocalVariable).init(lowering.allocator);
    let m_idx: usize = 0;
    while (m_idx < parameters.items.len) : (m_idx += 1) {
        if (is_modified.items[m_idx]) {
            const local_opt = lowering.scopes.find_local(BindingRef{ Symbol: parameters.items[m_idx].symbol });
            if (local_opt == null) { parameters.deinit(); modified.deinit(); return null; }
            modified.append(local_opt.?.variable) catch unreachable;
        }
    }
    return FoundSelfTailLoop{ parameters: parameters, calls: collected.calls, modified: modified };
}

fn is_passed_on(lowering: auto, argument: ExprId?, parameter: SymbolId): bool {
    if (arg := argument) {
        if (lowering.file.hir.exprAt(arg).kind != .Ident) {
            return false;
        }
        return switch (lowering.file.bound.binding(arg)) {
            .Symbol named => named == parameter,
            else => false,
        };
    }
    return false;
}

fn is_call_of(lowering: auto, function: FnId, site: auto): bool {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const target_opt = function_named_by_call(hir, bound, site);
    if (target_opt == null) {
        return false;
    }
    const target = target_opt.?;
    const may_be_mocked = lowering.file.inputs.options.runs_tests && lowering.file.is_exported(hir, bound, target.symbol);
    let has_spread = false;
    let idx: u32 = 0;
    while (idx < site.args.len) : (idx += 1) {
        if (hir.exprAt(hir.id_at(site.args, @as(usize, idx))).kind == .Spread) {
            has_spread = true;
            break;
        }
    }
    return target.function == function && !has_spread && !may_be_mocked;
}

fn binary_search_expr(slice: []const ExprId, target: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) {
            return true;
        } else if (slice[mid] < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

pub fn try_lower_self_tail_call(lowering: auto, call: ExprId, site: auto): ValueId? {
    if (lowering.self_tail_loop == null) {
        return null;
    }
    if (!binary_search_expr(lowering.self_tail_loop.?.calls.items, call)) {
        return null;
    }
    const hir = lowering.file.hir;
    const lowered_args = lowering.lower_arguments(site.args);
    let values: []const ValueId = undefined;
    switch (lowered_args) {
        .Values vals => values = vals,
        else => unreachable,
    }
    const entered = lowering.self_tail_loop.?;
    lowering.self_tail_loop = null;
    let idx: usize = 0;
    while (idx < entered.parameters.items.len) : (idx += 1) {
        const param = entered.parameters.items[idx];
        const source: ExprId? = if (idx < site.args.len) hir.id_at(site.args, idx) else null;
        const is_unchanged = lowering.file.bound.is_stable_binding(param.symbol);
        if (is_unchanged && is_passed_on(lowering, source, param.symbol)) {
            continue;
        }
        const value = if (idx < values.len) values[idx] else lowering.builder.@"undefined"();
        lowering.store_parameter(param.symbol, param.name, value, source);
    }
    lowering.jump(entered.header);
    lowering.self_tail_loop = entered;
    lowering.begin_unreachable_block();
    return lowering.builder.@"undefined"();
}
