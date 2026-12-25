// Source: bun-v1.5.0 src/aot/lower/control/cleanup.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_ssa from "../../ir/ssa.cp";

pub const IteratorCompletion = ir_gen.IteratorCompletion;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const Edge = ir_ssa.Edge;

pub fn pop_cleanup(lowering: auto): @TypeOf(lowering.make_popped_cleanup()) {
    const entry = lowering.control.entries.pop().?;
    let cleanup = switch (entry) {
        .Cleanup c => c,
        else => unreachable,
    };
    if (!lowering.builder.is_unreachable()) {
        const block = lowering.create_block_under(cleanup.outer);
        lowering.jump(block);
        cleanup.insert_fallthrough_exit(block);
    }
    lowering.leave_handler(cleanup.outer);
    const after = lowering.create_block();
    return .{ cleanup: cleanup, after: after };
}

pub fn continue_exit(lowering: auto, exit: auto, after: BlockId) {
    switch (exit) {
        .FallThrough => lowering.jump(after),
        .Break, .Continue, .Return => lowering.emit_exit(exit),
    }
}

/// Continues in the handler, and answers the block behind the cleanup.
pub fn end_cleanup_per_exit(lowering: auto, ctx: auto, emit: auto): BlockId {
    const popped = pop_cleanup(lowering);
    for (exit of popped.cleanup.exits.items) {
        lowering.continue_in(exit.block);
        emit(ctx, lowering);
        continue_exit(lowering, exit.exit, popped.after);
    }
    lowering.continue_in(popped.cleanup.handler.block());
    return popped.after;
}

pub fn end_cleanup_keeping_exception(lowering: auto, ctx: auto, emit: auto) {
    const popped = pop_cleanup(lowering);
    for (exit of popped.cleanup.exits.items) {
        lowering.continue_in(exit.block);
        emit(ctx, lowering, IteratorCompletion.Normal);
        continue_exit(lowering, exit.exit, popped.after);
    }
    lowering.continue_in(popped.cleanup.handler.block());
    const exception = lowering.builder.catch_exception();
    emit(ctx, lowering, IteratorCompletion.Throw);
    lowering.builder.rethrow(exception);
    lowering.continue_in(popped.after);
}

pub fn end_cleanup_taking_thrown_value(lowering: auto, ctx: auto, emit: auto) {
    const popped = pop_cleanup(lowering);
    for (exit of popped.cleanup.exits.items) {
        lowering.continue_in(exit.block);
        emit(ctx, lowering, null);
        continue_exit(lowering, exit.exit, popped.after);
    }
    lowering.continue_in(popped.cleanup.handler.block());
    const thrown = lowering.builder.catch_value();
    emit(ctx, lowering, thrown);
    if (!lowering.builder.is_unreachable()) lowering.emit_throw(thrown);
    lowering.continue_in(popped.after);
}

pub fn end_cleanup_shared(allocator: std.mem.Allocator, lowering: auto, ctx: auto, body: auto)! {
    const popped = pop_cleanup(lowering);
    const exits = popped.cleanup.exits.items;
    const shared = lowering.create_block();
    const selector: ValueId? = if (exits.len > 0) lowering.builder.add_parameter(shared, null) else null;
    let has_return_path = false;
    for (path of exits) {
        if (path.exit.returned() != null) { has_return_path = true; break; }
    }
    const shared_returned: ValueId? = if (has_return_path) lowering.builder.add_parameter(shared, null) else null;
    const shared_thrown = lowering.builder.add_parameter(shared, null);

    let path_idx: usize = 0;
    while (path_idx <= exits.len) : (path_idx += 1) {
        const is_landing = path_idx == exits.len;
        const block = if (is_landing) popped.cleanup.handler.block() else exits[path_idx].block;
        const returned: ValueId? = if (is_landing) null else exits[path_idx].exit.returned();
        lowering.continue_in(block);
        const thrown: ValueId? = if (is_landing) lowering.builder.catch_value() else null;
        let args: [3]ValueId = undefined;
        let argc: usize = 0;
        if (selector != null) {
            args[argc] = lowering.builder.integer(@as(i64, @intCast(path_idx)));
            argc += 1;
        }
        if (shared_returned != null) {
            args[argc] = returned ?? lowering.builder.@"undefined"();
            argc += 1;
        }
        args[argc] = thrown ?? lowering.builder.@"undefined"();
        argc += 1;
        lowering.jump_with(shared, args[0..argc]);
    }

    lowering.continue_in(shared);
    body(ctx, lowering);

    let exit_paths = std.array_list.Managed(BlockId).init(allocator);
    defer exit_paths.deinit();
    exit_paths.ensureTotalCapacity(exits.len)?;
    let create_idx: usize = 0;
    while (create_idx < exits.len) : (create_idx += 1) {
        exit_paths.appendAssumeCapacity(lowering.create_block());
    }
    const landing_path = lowering.create_block();
    if (sel := selector) {
        let cases = std.array_list.Managed(i64).init(allocator);
        defer cases.deinit();
        let edges = std.array_list.Managed(Edge).init(allocator);
        defer edges.deinit();
        cases.ensureTotalCapacity(exit_paths.items.len)?;
        edges.ensureTotalCapacity(exit_paths.items.len)?;
        let idx: usize = 0;
        while (idx < exit_paths.items.len) : (idx += 1) {
            cases.appendAssumeCapacity(@as(i64, @intCast(idx)));
            edges.appendAssumeCapacity(Edge.to(exit_paths.items[idx]));
        }
        lowering.builder.switch_inst(sel, cases.items, edges.items, Edge.to(landing_path));
    } else {
        lowering.jump(landing_path);
    }

    let idx: usize = 0;
    while (idx < exits.len) : (idx += 1) {
        lowering.continue_in(exit_paths.items[idx]);
        if (exits[idx].exit.returned() != null) {
            if (sr := shared_returned) {
                continue_exit(lowering, .{ Return: lowering.convert_to_result(sr) }, popped.after);
                continue;
            }
        }
        continue_exit(lowering, exits[idx].exit, popped.after);
    }
    lowering.continue_in(landing_path);
    lowering.emit_throw(shared_thrown);
    lowering.continue_in(popped.after);
}
