// Source: bun-v1.5.0 src/aot/lower/call/assignment_to_new_object.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import assign_literals from "./assignment_of_literals.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const ValueId = ir_ids.ValueId;
pub const AssignSource = assign_literals.AssignSource;
pub const ExprId = u32;
pub const SymbolId = u32;

const MOST_VALUES_THAT_WAIT_IN_REGISTERS: usize = 8;

struct PlanOfAssignment {
    arguments: std.array_list.Managed(ExprId),
    copies_first: bool,
    stores_literals: bool,

    ~init() {
        _.arguments.deinit();
    }
}

pub fn lower_assignment_to_new_object(allocator: std.mem.Allocator, func: auto, call: ExprId, site: auto, is_tail: bool): (ValueId?)! {
    const hir = func.file.hir;
    let sources_opt = find_empty_literal_sources(allocator, func, site)?;
    if (sources_opt == null) return null;
    let sources = move sources_opt.?;
    defer sources.deinit();

    func.emit_locked_builtin(BuiltinId.ObjectAssign);
    if (has_small_literal_of_plain_names(func, sources.items[1..])) {
        const copied = func.lower_expression(sources.items[0]);
        const stored = assign_literals.lower_sources_of_assignment(
            allocator,
            func,
            sources.items[1..],
            MOST_VALUES_THAT_WAIT_IN_REGISTERS,
        )?;
        func.set_position(func.file.call_position(site));
        const made = emit_copy_and_stores(func, copied, stored.items.items, is_tail);
        func.set_position(hir.exprAt(call).pos);
        return func.claim_call_result(call, made);
    }

    let written = std.array_list.Managed(ValueId).init(allocator);
    defer written.deinit();
    written.append(func.builder.emit_undefined())?;
    for (source of sources.items) {
        written.append(func.lower_expression(source))?;
    }
    func.convert_arguments(call, *written);
    func.set_position(func.file.call_position(site));
    const made = emit_assignment_to_new_object(allocator, func, written.items[1..], is_tail)?;
    func.set_position(hir.exprAt(call).pos);
    return func.claim_call_result(call, made);
}

pub fn lower_call_that_may_assign(allocator: std.mem.Allocator, func: auto, call: ExprId, site: auto, tail: auto, is_tail: bool): (ValueId?)! {
    let plan_opt = plan_call_that_may_assign(allocator, func, call, site)?;
    if (plan_opt == null) return null;
    const plan = move plan_opt.?;
    const hir = func.file.hir;

    if (!plan.stores_literals) {
        const lowered = func.lower_call_operands(call, site);
        const callee_fn = lowered.callee.function;
        func.guard_builtin(callee_fn, BuiltinId.ObjectAssign, lowered.slow_path);
        const made = if (plan.copies_first)
            emit_assignment_to_new_object(allocator, func, lowered.arguments.items[1..], is_tail)?
        else blk: {
            const outer = func.builder.set_tail_position(is_tail);
            const res = func.emit_builtin_call(BuiltinId.ObjectAssign, lowered.arguments.items);
            func.builder.set_tail_position(outer);
            break :blk res;
        };
        const claimed = func.claim_call_result(call, made);
        const joined = func.begin_slow_path(lowered, claimed);
        return func.finish_slow_path(lowered, joined, tail);
    }

    const target = plan.arguments.items[0];
    const all_sources = plan.arguments.items[1..];
    let lowered = func.lower_called_function(call, site);
    const target_val = func.lower_expression(target);
    lowered.arguments.append(target_val)?;
    const rest_sources = if (plan.copies_first) blk: {
        const copied = func.lower_expression(all_sources[0]);
        lowered.arguments.append(copied)?;
        break :blk all_sources[1..];
    } else all_sources;

    const stored = assign_literals.lower_sources_of_assignment(
        allocator,
        func,
        rest_sources,
        MOST_VALUES_THAT_WAIT_IN_REGISTERS,
    )?;
    func.set_position(hir.exprAt(call).pos);
    const callee_fn = lowered.callee.function;
    func.guard_builtin(callee_fn, BuiltinId.ObjectAssign, lowered.slow_path);
    const made = if (plan.copies_first)
        emit_copy_and_stores(func, lowered.arguments.items[1], stored.items.items, is_tail)
    else blk: {
        const outer = func.builder.set_tail_position(false);
        const res = assign_literals.store_sources_into_object(allocator, func, target_val, stored.items.items, is_tail)?;
        func.builder.set_tail_position(outer);
        break :blk res;
    };
    const claimed = func.claim_call_result(call, made);
    const joined = func.begin_slow_path(lowered, claimed);
    let made_sources = assign_literals.make_sources(allocator, func, stored.items.items)?;
    defer made_sources.deinit();
    lowered.arguments.appendSlice(made_sources.items)?;
    return func.finish_slow_path(lowered, joined, tail);
}

fn plan_call_that_may_assign(allocator: std.mem.Allocator, func: auto, call: ExprId, site: auto): (PlanOfAssignment?)! {
    const hir = func.file.hir;
    let arguments = std.array_list.Managed(ExprId).init(allocator);
    errdefer arguments.deinit();
    for (arg of hir.ids(site.args)) {
        arguments.append(arg)?;
    }
    if (arguments.items.len < 2
        || !begins_with_new_object(func, site)
        || !names_same_function(func, site.callee, site.callee))
    {
        arguments.deinit();
        return null;
    }
    for (arg of arguments.items) {
        switch (hir.exprAt(arg).kind) {
            .Spread => {
                arguments.deinit();
                return null;
            }
            else => {}
        }
    }
    const is_in_loop = func.file.is_in_loop(call);
    if (!may_name_object_assign(func, site.callee, is_in_loop)) {
        arguments.deinit();
        return null;
    }
    const target = arguments.items[0];
    const sources = arguments.items[1..];
    const target_is_literal = switch (hir.exprAt(hir.skip_type_assertions(target)).kind) {
        .Object => true,
        else => false,
    };
    let copies_first = false;
    if (is_in_loop || sources.len == 1) {
        if (empty_src := find_empty_literal_sources(allocator, func, site)?) {
            let owned_empty = move empty_src;
            owned_empty.deinit();
            copies_first = true;
        }
    }
    const start_idx: usize = if (copies_first) 1 else 0;
    const has_literal = is_in_loop && has_small_literal_of_plain_names(func, sources[start_idx..]);
    if (!has_literal && !copies_first) {
        arguments.deinit();
        return null;
    }
    return PlanOfAssignment{
        arguments: move arguments,
        copies_first: copies_first,
        stores_literals: has_literal && (!target_is_literal || copies_first),
    };
}

fn has_small_literal_of_plain_names(func: auto, sources: []const ExprId): bool {
    for (source of sources) {
        if (assign_literals.is_literal_of_plain_names(func, source, MOST_VALUES_THAT_WAIT_IN_REGISTERS)) {
            return true;
        }
    }
    return false;
}

fn emit_copy_and_stores(func: auto, copied: ValueId, stored: []const AssignSource, is_tail: bool): ValueId {
    const outer = func.builder.set_tail_position(false);
    const empty_keys: [0]u32 = undefined;
    const empty_vals: [0]ValueId = undefined;
    const made = func.builder.copy_object(copied, empty_keys[0..0], empty_vals[0..0], true);
    assign_literals.store_sources(func, made, stored, is_tail);
    func.builder.set_tail_position(outer);
    return made;
}

fn begins_with_new_object(func: auto, site: auto): bool {
    const hir = func.file.hir;
    let inner = site;
    let is_nested = false;
    while (true) {
        const first_opt = hir.first_id(inner.args);
        if (first_opt == null) return false;
        const target = first_opt.?;
        switch (hir.exprAt(func.file.skip_type_syntax(target)).kind) {
            .Object properties => return is_nested || properties.len == 0,
            .Call number => {
                const next_site = hir.callAt(number);
                if (names_same_function(func, site.callee, next_site.callee)) {
                    inner = next_site;
                    is_nested = true;
                    continue;
                }
                return false;
            }
            else => return false,
        }
    }
}

fn may_name_object_assign(func: auto, raw_callee: ExprId, is_in_loop: bool): bool {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const callee = func.file.skip_type_syntax(raw_callee);
    return switch (hir.exprAt(callee).kind) {
        .Ident => switch (bound.binding(callee)) {
            .Symbol symbol => if (bound.is_import_binding(symbol))
                is_in_loop
            else
                holds_object_assign(func.file, symbol),
            .Arguments, .CommonJs, .Free => false,
        },
        .Dot => is_in_loop,
        .Binary info => if (info.op == .Comma)
            may_name_object_assign(func, info.right, is_in_loop)
        else
            false,
        else => false,
    };
}

fn names_same_function(func: auto, raw_one: ExprId, raw_other: ExprId): bool {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const one = func.file.skip_type_syntax(raw_one);
    const other = func.file.skip_type_syntax(raw_other);
    return switch (hir.exprAt(one).kind) {
        .Ident name => switch (hir.exprAt(other).kind) {
            .Ident other_name => name == other_name && bound.binding(one).eql(bound.binding(other)),
            else => false,
        },
        .Dot info => switch (hir.exprAt(other).kind) {
            .Dot other_info => info.name == other_info.name && names_same_function(func, info.obj, other_info.obj),
            else => false,
        },
        .Binary info => if (info.op == .Comma) switch (hir.exprAt(other).kind) {
            .Binary other_info => other_info.op == .Comma && names_same_function(func, info.right, other_info.right),
            else => false,
        } else false,
        else => false,
    };
}

fn find_empty_literal_sources(
    allocator: std.mem.Allocator,
    func: auto,
    site: auto,
): (std.array_list.Managed(ExprId)?)! {
    const hir = func.file.hir;
    let all = std.array_list.Managed(ExprId).init(allocator);
    defer all.deinit();
    for (arg of hir.ids(site.args)) {
        all.append(arg)?;
    }
    if (all.items.len < 2) return null;
    const target = all.items[0];
    const is_empty_literal = switch (hir.exprAt(target).kind) {
        .Object properties => properties.len == 0,
        else => false,
    };
    if (!is_empty_literal) return null;
    for (src of all.items[1..]) {
        switch (hir.exprAt(src).kind) {
            .Spread => return null,
            else => {}
        }
    }
    if (!func.file.has_names_known_only_at_run_time(all.items[1])) {
        return null;
    }
    let sources = std.array_list.Managed(ExprId).init(allocator);
    errdefer sources.deinit();
    sources.appendSlice(all.items[1..])?;
    return sources;
}

fn emit_assignment_to_new_object(
    allocator: std.mem.Allocator,
    func: auto,
    sources: []const ValueId,
    is_tail: bool,
): ValueId! {
    const outer = func.builder.set_tail_position(is_tail && sources.len == 1);
    const empty_keys: [0]u32 = undefined;
    const empty_vals: [0]ValueId = undefined;
    let made = func.builder.copy_object(sources[0], empty_keys[0..0], empty_vals[0..0], true);
    if (sources.len > 1) {
        let written = std.array_list.Managed(ValueId).init(allocator);
        defer written.deinit();
        written.appendSlice(sources)?;
        written.items[0] = made;
        func.builder.set_tail_position(is_tail);
        made = func.emit_builtin_call(BuiltinId.ObjectAssign, written.items);
    }
    func.builder.set_tail_position(outer);
    return made;
}

pub fn holds_object_assign(file: auto, symbol: SymbolId): bool {
    const hir = file.hir;
    const bound = file.bound;
    switch (bound.binding_initializer(hir, symbol)) {
        .Expression value => {
            if (may_yield_object_assign(file, value)) return true;
        }
        else => {}
    }
    for (store of bound.stores_to(symbol)) {
        switch (bound.parent_of_expr(store.target)) {
            .Expr assignment => switch (hir.exprAt(assignment).kind) {
                .Assign info => {
                    if (may_yield_object_assign(file, info.value)) return true;
                }
                else => {}
            },
            else => {}
        }
    }
    return false;
}

fn may_yield_object_assign(file: auto, raw_value: ExprId): bool {
    const value = file.skip_type_syntax(raw_value);
    return switch (file.hir.exprAt(value).kind) {
        .Binary info => switch (info.op) {
            .Or, .Nullish => may_yield_object_assign(file, info.left) || may_yield_object_assign(file, info.right),
            else => file.builtins.builtin_of_expression(value) == BuiltinId.ObjectAssign,
        },
        else => file.builtins.builtin_of_expression(value) == BuiltinId.ObjectAssign,
    };
}
