// Source: bun-v1.5.0 src/aot/lower/statement/suspending_loops.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_gen from "../../ir/generated.cp";

pub const BlockId = ir_ids.BlockId;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const ExprId = u32;
pub const StmtId = u32;
pub const Node = u32;

pub enum SuspendingPart { Arm, Rest }
pub struct LateContinue { test_expr: ExprId, block: BlockId }
pub struct SuspendingArm { part: SuspendingPart, statement: StmtId, loop_statement: StmtId, resumed: BlockId, late_continue: LateContinue? }
struct Contents {
    suspends: bool,
    creates_function: bool,
    can_be_repeated: bool,
    static fn init(): Contents { return Contents{ suspends: false, creates_function: false, can_be_repeated: true }; }
}
struct ContinueFrame { node: Node, is_in_inner_loop: bool }

fn find_contents(allocator: std.mem.Allocator, lowering: auto, root_node: Node): Contents! {
    const hir = lowering.file.hir;
    let contents = Contents.init();
    let open = std.array_list.Managed(Node).init(allocator);
    defer open.deinit();
    open.append(root_node)?;

    while (open.items.len > 0) {
        const node = open.pop().?;
        let skip_children = false;
        switch (hir.data(node)) {
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Await, .Yield => contents.suspends = true,
                    .Fn, .Class => {
                        contents.creates_function = true;
                        skip_children = true;
                    }
                    .Call, .New, .TaggedTemplate, .ImportCall, .Regex, .Array, .Object, .Jsx => {
                        contents.can_be_repeated = false;
                    }
                    else => {}
                }
            }
            .Stmt statement => {
                switch (hir.stmtAt(statement).kind) {
                    .ForOf fo => {
                        if (fo.is_await) {
                            contents.suspends = true;
                        }
                        contents.can_be_repeated = false;
                    }
                    .Fn, .Class => {
                        contents.creates_function = true;
                        skip_children = true;
                    }
                    .Var declarations => {
                        for (decl_id of declarations.iter()) {
                            if (hir.varDeclAt(decl_id).kind == .AwaitUsing) {
                                contents.suspends = true;
                            }
                        }
                        contents.can_be_repeated = false;
                    }
                    .Empty, .Expr, .If, .Block, .Break, .Continue, .Return, .Throw => {}
                    else => contents.can_be_repeated = false,
                }
            }
            else => {}
        }
        if (!skip_children) {
            hir.push_children(node, *open)?;
        }
    }
    contents.can_be_repeated = contents.can_be_repeated && !contents.suspends && !contents.creates_function;
    return contents;
}

fn always_leaves(lowering: auto, statement: StmtId): bool {
    const hir = lowering.file.hir;
    switch (hir.stmtAt(statement).kind) {
        .Return, .Throw, .Break => return true,
        .Block statements => {
            if (last := hir.last_id(statements)) {
                return always_leaves(lowering, last);
            }
            return false;
        }
        else => return false,
    }
}

pub fn find_suspending_arm(
    allocator: std.mem.Allocator,
    lowering: auto,
    repeated: [2]ExprId,
    body: StmtId,
): (StmtId?)! {
    if (!lowering.builder.function().flags.contains_is_async()) {
        return null;
    }
    const hir = lowering.file.hir;
    let statements = std.array_list.Managed(StmtId).init(allocator);
    defer statements.deinit();
    switch (hir.stmtAt(body).kind) {
        .Block list => {
            for (s of hir.ids(list)) {
                statements.append(s)?;
            }
        }
        .If => statements.append(body)?,
        else => return null,
    }

    let found: StmtId? = null;
    for (statement of statements.items) {
        const contents = find_contents(allocator, lowering, hir.node(statement))?;
        if (contents.creates_function) {
            return null;
        }
        if (found != null) {
            if (!contents.can_be_repeated) {
                return null;
            }
        } else if (contents.suspends) {
            const if_stmt = switch (hir.stmtAt(statement).kind) {
                .If s => s,
                else => return null,
            };
            const decisions = lowering.file.decisions();
            let other_suspends = false;
            if (lowering.stmt_some(if_stmt.no) != null) {
                const no_contents = find_contents(allocator, lowering, hir.node(if_stmt.no))?;
                other_suspends = no_contents.suspends;
            }
            const is_dead = decisions.is_dead_stmt(if_stmt.yes)
                || (lowering.stmt_some(if_stmt.no) != null && decisions.is_dead_stmt(if_stmt.no));
            const test_contents = find_contents(allocator, lowering, hir.node(if_stmt.test_expr))?;
            if (other_suspends || is_dead || test_contents.suspends || always_leaves(lowering, if_stmt.yes)) {
                return null;
            }
            found = statement;
        }
    }

    if (found == null) {
        return null;
    }
    for (expr_id of repeated) {
        if (lowering.expr_some(expr_id) != null) {
            const c = find_contents(allocator, lowering, hir.node(expr_id))?;
            if (!c.can_be_repeated) {
                return null;
            }
        }
    }
    return found;
}

fn continues_loop(
    allocator: std.mem.Allocator,
    lowering: auto,
    loop_statement: StmtId,
    statement: StmtId,
): bool! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let open = std.array_list.Managed(ContinueFrame).init(allocator);
    defer open.deinit();
    open.append(ContinueFrame{ node: hir.node(statement), is_in_inner_loop: false })?;

    while (open.items.len > 0) {
        const frame = open.pop().?;
        let is_in_inner_loop = frame.is_in_inner_loop;
        let skip_children = false;
        switch (hir.data(frame.node)) {
            .Expr => skip_children = true,
            .Stmt stmt_id => {
                switch (hir.stmtAt(stmt_id).kind) {
                    .Continue => {
                        if (target_init := bound.jump_target(stmt_id)) {
                            let target = target_init;
                            while (true) {
                                switch (hir.stmtAt(target).kind) {
                                    .Labeled lbl => target = lbl.body,
                                    else => break,
                                }
                            }
                            if (target == loop_statement) {
                                return true;
                            }
                        } else {
                            if (is_in_inner_loop) {
                                skip_children = true;
                            } else {
                                return true;
                            }
                        }
                    }
                    .Fn, .Class => skip_children = true,
                    .For, .ForIn, .ForOf, .While, .DoWhile => is_in_inner_loop = true,
                    else => {}
                }
            }
            else => {}
        }
        if (!skip_children) {
            hir.push_children_with_flag(frame.node, is_in_inner_loop, *open)?;
        }
    }
    return false;
}

pub fn find_suspending_rest(
    allocator: std.mem.Allocator,
    lowering: auto,
    loop_statement: StmtId,
    test_expr: ExprId,
    repeated: [2]ExprId,
    body: StmtId,
): (StmtId?)! {
    const hir = lowering.file.hir;
    const statements = switch (hir.stmtAt(body).kind) {
        .Block list => list,
        else => return null,
    };
    const flags = lowering.builder.function().flags;
    if (!flags.contains_is_async() && !flags.contains_is_generator()) {
        return null;
    }
    let some_iteration_continues = false;
    for (statement of hir.ids(statements)) {
        const c = find_contents(allocator, lowering, hir.node(statement))?;
        if (c.suspends) {
            if (!some_iteration_continues) {
                return null;
            }
            if (lowering.expr_some(test_expr) != null) {
                const tc = find_contents(allocator, lowering, hir.node(test_expr))?;
                if (tc.suspends) {
                    return null;
                }
            }
            for (expr_id of repeated) {
                if (lowering.expr_some(expr_id) != null) {
                    const rc = find_contents(allocator, lowering, hir.node(expr_id))?;
                    if (!rc.can_be_repeated) {
                        return null;
                    }
                }
            }
            return statement;
        }
        if (!some_iteration_continues) {
            some_iteration_continues = continues_loop(allocator, lowering, loop_statement, statement)?;
        }
    }
    return null;
}

pub fn enter_suspending_rest(lowering: auto, statement: StmtId) {
    if (arm := lowering.suspending_arm) {
        if (arm.part == .Rest && arm.statement == statement) {
            * = lowering.set_continue_target(arm.loop_statement, arm.resumed);
        }
    }
}

pub fn reads_only_variables(lowering: auto, expression: ExprId): bool {
    const hir = lowering.file.hir;
    switch (hir.exprAt(expression).kind) {
        .Ident, .This, .Null, .True, .False, .Number, .String => return true,
        .Unary un => {
            if (un.op == .Not || un.op == .Typeof || un.op == .Void) {
                return reads_only_variables(lowering, un.operand);
            }
            return false;
        }
        .NonNull operand => return reads_only_variables(lowering, operand),
        .AsConst operand => return reads_only_variables(lowering, operand),
        .As a => return reads_only_variables(lowering, a.expr),
        .Satisfies s => return reads_only_variables(lowering, s.expr),
        .Binary bin => {
            return bin.op != .In
                && bin.op != .Instanceof
                && reads_only_variables(lowering, bin.left)
                && reads_only_variables(lowering, bin.right);
        }
        else => return false,
    }
}

pub fn begin_late_continue(lowering: auto, test_expr: ExprId, yes: StmtId) {
    const hir = lowering.file.hir;
    let continues = false;
    switch (hir.stmtAt(yes).kind) {
        .Continue => continues = true,
        .Block statements => {
            if (statements.len == 1) {
                const first_stmt = hir.id_at(statements, 0);
                switch (hir.stmtAt(first_stmt).kind) {
                    .Continue => continues = true,
                    else => {}
                }
            }
        }
        else => {}
    }
    if (!continues) {
        return;
    }
    let is_rest = false;
    if (arm := lowering.suspending_arm) {
        is_rest = arm.part == .Rest;
    }
    if (!is_rest) {
        return;
    }
    let is_or = false;
    switch (hir.exprAt(test_expr).kind) {
        .Binary bin => is_or = bin.op == .Or,
        else => {}
    }
    if (!is_or || lowering.file.is_statically_resolved(test_expr)) {
        return;
    }
    const operands = lowering.file.collect_logical_operands(test_expr, .Or);
    if (operands.len == 0 || !reads_only_variables(lowering, operands[0])) {
        return;
    }
    let all_read_only = true;
    for (op of operands) {
        if (!reads_only_variables(lowering, op)) {
            all_read_only = false;
            break;
        }
    }
    if (all_read_only) {
        return;
    }
    const block = lowering.create_block();
    if (arm := lowering.suspending_arm) {
        let updated = arm;
        updated.late_continue = LateContinue{ test_expr: test_expr, block: block };
        lowering.suspending_arm = updated;
    }
}

pub fn end_late_continue(lowering: auto, test_expr: ExprId, yes: StmtId) {
    const arm_opt = lowering.suspending_arm;
    if (arm_opt == null) {
        return;
    }
    const arm = arm_opt.?;
    const late_opt = arm.late_continue;
    if (late_opt == null) {
        return;
    }
    const late = late_opt.?;
    if (late.test_expr != test_expr) {
        return;
    }
    lowering.continue_in(late.block);
    const target = lowering.set_continue_target(arm.loop_statement, arm.resumed);
    lowering.lower_statement(yes);
    if (prev := target) {
        * = lowering.set_continue_target(arm.loop_statement, prev);
    }
    let cleared = arm;
    cleared.late_continue = null;
    lowering.suspending_arm = cleared;
}

pub fn lower_suspending_arm(
    lowering: auto,
    arm: SuspendingArm,
    test_expr: ExprId,
    yes: StmtId,
    no: StmtId,
    behind: auto,
) {
    const suspending = lowering.create_block();
    const other = lowering.create_block();
    lowering.lower_condition(test_expr, suspending, other);
    lowering.continue_in(suspending);
    const cleans_up = lowering.cleans_up_before_next_iteration(arm.loop_statement);
    const target = lowering.set_continue_target(arm.loop_statement, arm.resumed);
    lowering.lower_statement(yes);
    lowering.lower_statements(behind);
    lowering.emit_continue(arm.loop_statement);
    if (!cleans_up) {
        if (prev := target) {
            * = lowering.set_continue_target(arm.loop_statement, prev);
        }
    }
    lowering.continue_in(other);
    if (lowering.stmt_some(no) != null) {
        lowering.lower_statement(no);
    }
}
