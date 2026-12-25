// Source: bun-v1.5.0 src/aot/lower/control.rs | Eco: decouple

pub import cleanup from "./control/cleanup.cp";

import convert_mod from "./convert.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_ssa from "../ir/ssa.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const ECMAMode = ir_gen.ECMAMode;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const FunctionKind = ir_gen.FunctionKind;
pub const TailCast = ir_gen.TailCast;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const Handler = ir_ssa.Handler;
pub const HandlerRole = ir_ssa.HandlerRole;

pub const ExprId = u32;
pub const StmtId = u32;

pub enum BreakTargetKind {
    Loop,
    Switch,
    Label,
}

pub union(enum) Exit {
    FallThrough,
    Break: StmtId,
    Continue: StmtId,
    Return: ValueId,

    fn returned(): ValueId? {
        return switch (_) {
            .Return value => value,
            .FallThrough, .Break, .Continue => null,
        };
    }

    fn eql(other: Exit): bool {
        return switch (_) {
            .FallThrough => other == .FallThrough,
            .Break a => switch (other) {
                .Break b => a == b,
                else => false,
            },
            .Continue a => switch (other) {
                .Continue b => a == b,
                else => false,
            },
            .Return a => switch (other) {
                .Return b => a.to_word() == b.to_word(),
                else => false,
            },
        };
    }

    fn has_same_target(other: Exit): bool {
        if (_ == .Return && other == .Return) {
            return true;
        }
        return _.eql(other);
    }
}

pub struct BreakTargetEntry {
    statement: StmtId,
    kind: BreakTargetKind,
    block: BlockId,
}

pub struct ContinueTargetEntry {
    statement: StmtId,
    block: BlockId,
}

pub struct HandlerEntry {
    handler: Handler,
    outer: Handler?,
}

pub struct CleanupExit {
    exit: Exit,
    block: BlockId,
}

pub struct Cleanup {
    handler: Handler,
    outer: Handler?,
    exits: std.array_list.Managed(CleanupExit),

    static fn init(allocator: std.mem.Allocator, handler: Handler, outer: Handler?): Cleanup {
        return Cleanup{
            handler: handler,
            outer: outer,
            exits: std.array_list.Managed(CleanupExit).init(allocator),
        };
    }

    ~init() {
        _.exits.deinit();
    }
}

pub union(enum) ControlEntry {
    BreakTarget: BreakTargetEntry,
    ContinueTarget: ContinueTargetEntry,
    HandlerEntry: HandlerEntry,
    CleanupEntry: Cleanup,
}

pub struct ControlState {
    entries: std.array_list.Managed(ControlEntry),

    static fn init(allocator: std.mem.Allocator): ControlState {
        return ControlState{
            entries: std.array_list.Managed(ControlEntry).init(allocator),
        };
    }

    ~init() {
        for (*entry of _.entries.items) {
            switch (entry.*) {
                .CleanupEntry *cl => cl.exits.deinit(),
                .BreakTarget, .ContinueTarget, .HandlerEntry => {}
            }
        }
        _.entries.deinit();
    }

    fn innermost_break_statement(): StmtId? {
        let idx: usize = _.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            switch (_.entries.items[idx]) {
                .BreakTarget bt => {
                    if (bt.kind == BreakTargetKind.Loop || bt.kind == BreakTargetKind.Switch) {
                        return bt.statement;
                    }
                }
                else => {}
            }
        }
        return null;
    }

    fn innermost_continue_statement(): StmtId? {
        let idx: usize = _.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            switch (_.entries.items[idx]) {
                .ContinueTarget ct => return ct.statement,
                else => {}
            }
        }
        return null;
    }
}

enum ReturnRule {
    DeclaredResult,
    ConstructorResult,
}

fn get_return_rule(kind: FunctionKind): ReturnRule {
    return switch (kind) {
        .BaseConstructor, .DerivedConstructor => ReturnRule.ConstructorResult,
        else => ReturnRule.DeclaredResult,
    };
}

pub fn emit_return(lowering: auto, value_in: ValueId, source: ExprId?) {
    const returned = lowering.returned;
    let value = value_in;
    switch (get_return_rule(lowering.builder.function().kind)) {
        .DeclaredResult => {
            lowering.describe_int32_result(returned, source);
            value = convert_mod.convert(lowering, value_in, returned, source);
        }
        .ConstructorResult => {}
    }
    emit_exit(lowering, Exit{ Return: value });
}

fn convert_to_result(lowering: auto, value: ValueId): ValueId {
    return switch (get_return_rule(lowering.builder.function().kind)) {
        .DeclaredResult => blk: {
            const returned = lowering.returned;
            const flags = returned.flags.without(PositionFlags.IS_INT32_PROMISE);
            let stripped = returned;
            stripped.flags = flags;
            break :blk convert_mod.convert(lowering, value, stripped, null);
        },
        .ConstructorResult => value,
    };
}

pub fn emit_empty_return(lowering: auto) {
    const undefined_val = lowering.builder.@"undefined"();
    const value = convert_to_result(lowering, undefined_val);
    emit_exit(lowering, Exit{ Return: value });
}

fn emit_function_return(lowering: auto, value: ValueId) {
    switch (get_return_rule(lowering.builder.function().kind)) {
        .DeclaredResult => {
            lowering.builder.return_value(value);
            lowering.begin_unreachable_block();
        }
        .ConstructorResult => {
            const covering = lowering.handler();
            if (covering != null) {
                lowering.leave_handler(null);
            }
            const result = lowering.emit_constructor_result(value);
            lowering.builder.return_value(result);
            if (h := covering) {
                * = lowering.enter_handler(h);
            } else {
                lowering.begin_unreachable_block();
            }
        }
    }
}

fn is_in_for_in_body(lowering: auto): bool {
    const hir = lowering.file.hir;
    for (entry of lowering.control.entries.items) {
        switch (entry) {
            .ContinueTarget ct => {
                if (hir.stmtAt(ct.statement).kind == .ForIn) {
                    return true;
                }
            }
            else => {}
        }
    }
    return false;
}

pub fn emit_return_call(
    lowering: auto,
    call: ValueId,
    casts: []const DeclaredType,
    owes_no_proof: bool,
) {
    std.debug.assert(allows_tail_call(lowering));
    const untyped = DeclaredType.untyped();
    let tail_casts = std.array_list.Managed(TailCast).init(lowering.allocator);
    defer tail_casts.deinit();
    for (declared of casts) {
        if (!declared.eql(untyped)) {
            let d = declared;
            if (owes_no_proof) {
                d.flags = d.flags.without(PositionFlags.IS_INT32_PROMISE);
            }
            tail_casts.append(TailCast{ declared: d }) catch unreachable;
        }
    }
    if (!lowering.returned.eql(untyped)) {
        let d = lowering.returned;
        if (owes_no_proof) {
            d.flags = d.flags.without(PositionFlags.IS_INT32_PROMISE);
        }
        tail_casts.append(TailCast{ declared: d }) catch unreachable;
    }
    lowering.builder.return_call(call, tail_casts.items);
    lowering.begin_unreachable_block();
}

pub fn lower_break(lowering: auto, statement: StmtId) {
    const labeled = lowering.file.bound.jump_target(statement);
    const target: StmtId? = labeled ?? lowering.control.innermost_break_statement();
    const exit_opt: Exit? = if (t := target) Exit{ Break: t } else null;
    emit_jump_exit(lowering, exit_opt);
}

pub fn lower_continue(lowering: auto, statement: StmtId) {
    const labeled = lowering.file.bound.jump_target(statement);
    if (labeled == null) {
        const inner = lowering.control.innermost_continue_statement();
        const exit_opt: Exit? = if (t := inner) Exit{ Continue: t } else null;
        emit_jump_exit(lowering, exit_opt);
        return;
    }
    let target = labeled.?;
    while (true) {
        switch (lowering.file.hir.stmtAt(target).kind) {
            .Labeled lb => target = lb.body,
            else => break,
        }
    }
    emit_jump_exit(lowering, Exit{ Continue: target });
}

fn emit_jump_exit(lowering: auto, exit_opt: Exit?) {
    if (exit := exit_opt) {
        emit_exit(lowering, exit);
    } else {
        lowering.builder.unreachable_op();
        lowering.begin_unreachable_block();
    }
}

pub fn push_break_target(
    lowering: auto,
    statement: StmtId,
    kind: BreakTargetKind,
    block: BlockId,
) {
    lowering.control.entries.append(ControlEntry{
        BreakTarget: BreakTargetEntry{
            statement: statement,
            kind: kind,
            block: block,
        },
    }) catch unreachable;
}

pub fn push_continue_target(lowering: auto, statement: StmtId, block: BlockId) {
    lowering.control.entries.append(ControlEntry{
        ContinueTarget: ContinueTargetEntry{
            statement: statement,
            block: block,
        },
    }) catch unreachable;
}

/// Returns the block that was the target.
pub fn set_continue_target(lowering: auto, target_stmt: StmtId, target: BlockId): BlockId? {
    let idx: usize = lowering.control.entries.items.len;
    while (idx > 0) {
        idx -= 1;
        switch (lowering.control.entries.items[idx]) {
            .ContinueTarget *ct => {
                if (ct.statement == target_stmt) {
                    const prev = ct.block;
                    ct.block = target;
                    return prev;
                }
            }
            else => {}
        }
    }
    return null;
}

/// Whether something is cleaned up on the way from here to the next iteration.
pub fn cleans_up_before_next_iteration(lowering: auto, target_stmt: StmtId): bool {
    let idx: usize = lowering.control.entries.items.len;
    while (idx > 0) {
        idx -= 1;
        switch (lowering.control.entries.items[idx]) {
            .ContinueTarget ct => { if (ct.statement == target_stmt) return false; }
            .CleanupEntry => return true,
            .BreakTarget, .HandlerEntry => {}
        }
    }
    return false;
}

pub fn emit_continue(lowering: auto, target_stmt: StmtId) { emit_exit(lowering, Exit{ Continue: target_stmt }); }

pub fn stands_in_loop(lowering: auto): bool {
    for (entry of lowering.control.entries.items) { if (entry == .ContinueTarget) return true; }
    return false;
}

pub fn pop_jump_target(lowering: auto) {
    const entry = lowering.control.entries.pop();
    std.debug.assert(entry != null && (entry.? == .BreakTarget || entry.? == .ContinueTarget));
}

pub fn begin_handler(lowering: auto): Handler { return begin_handler_made(lowering, lowering.create_handler(HandlerRole.Catch)); }
pub fn begin_handler_that_reads_fields(lowering: auto): Handler { return begin_handler_made(lowering, lowering.create_handler(HandlerRole.Catch).reading_fields()); }

fn begin_handler_made(lowering: auto, handler: Handler): Handler {
    const outer = lowering.enter_handler(handler);
    lowering.control.entries.append(ControlEntry{ HandlerEntry: HandlerEntry{ handler: handler, outer: outer } }) catch unreachable;
    return handler;
}

pub fn end_handler(lowering: auto, handler: Handler) {
    const entry_opt = lowering.control.entries.pop();
    if (entry_opt == null) unreachable;
    switch (entry_opt.?) {
        .HandlerEntry he => { std.debug.assert(he.handler.eql(handler)); lowering.leave_handler(he.outer); }
        else => unreachable,
    }
}

pub fn begin_cleanup(lowering: auto, role: HandlerRole) { begin_cleanup_made(lowering, lowering.create_handler(role)); }
pub fn begin_cleanup_that_reads_fields(lowering: auto) { begin_cleanup_made(lowering, lowering.create_handler(HandlerRole.Cleanup).reading_fields()); }

fn begin_cleanup_made(lowering: auto, handler: Handler) {
    const outer = lowering.enter_handler(handler);
    lowering.control.entries.append(ControlEntry{ CleanupEntry: Cleanup.init(lowering.allocator, handler, outer) }) catch unreachable;
}

fn emit_exit(lowering: auto, exit: Exit) {
    std.debug.assert(exit != .FallThrough);
    if (lowering.builder.is_unreachable()) {
        return;
    }
    const block_opt = resolve_exit_block(lowering, exit);
    const ret_opt = exit.returned();
    if (block := block_opt) {
        if (val := ret_opt) {
            const args: [1]ValueId = [val];
            lowering.jump_with(block, args[0..]);
        } else {
            lowering.jump(block);
        }
    } else {
        if (val := ret_opt) {
            emit_function_return(lowering, val);
            return;
        } else {
            lowering.builder.unreachable_op();
        }
    }
    lowering.begin_unreachable_block();
}

fn resolve_exit_block(lowering: auto, exit: Exit): BlockId? {
    let idx: usize = lowering.control.entries.items.len;
    while (idx > 0) {
        idx -= 1;
        switch (lowering.control.entries.items[idx]) {
            .BreakTarget bt => {
                if (exit.eql(Exit{ Break: bt.statement })) {
                    return bt.block;
                }
            }
            .ContinueTarget ct => {
                if (exit.eql(Exit{ Continue: ct.statement })) {
                    return ct.block;
                }
            }
            .CleanupEntry *cl => {
                for (known of cl.exits.items) {
                    if (known.exit.has_same_target(exit)) {
                        return known.block;
                    }
                }
                const block = lowering.builder.create_block(cl.outer);
                const recorded_exit: Exit = switch (exit) {
                    .Return => Exit{ Return: lowering.builder.add_parameter(block, null) },
                    .FallThrough, .Break, .Continue => exit,
                };
                cl.exits.append(CleanupExit{ exit: recorded_exit, block: block }) catch unreachable;
                return block;
            }
            .HandlerEntry => {}
        }
    }
    return null;
}

pub fn allows_tail_call_of(lowering: auto, value: ExprId): bool {
    const file = lowering.file;
    const keeps_frame = file.inputs.options.runs_tests
        && file.ends_in_call_that_reads_frame_of_caller(file.hir, file.bound, value);
    return !keeps_frame && allows_tail_call(lowering);
}

fn allows_tail_call(lowering: auto): bool {
    const function = lowering.builder.function();
    const has_ordinary_return = switch (function.kind) {
        .Plain, .Arrow, .Method, .Getter, .Setter => true,
        else => false,
    };
    const suspends = function.flags.contains(FunctionFlags.IS_ASYNC)
        || function.flags.contains(FunctionFlags.IS_GENERATOR);
    return has_ordinary_return
        && !suspends
        && lowering.mode() == ECMAMode.Strict
        && lowering.handler() == null
        && !is_in_for_in_body(lowering);
}
