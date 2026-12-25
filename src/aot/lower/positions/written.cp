// Source: bun-v1.5.0 src/aot/lower/positions/written.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";

pub const BuiltinId = builtin_id.BuiltinId;

pub const CallId = u32;
pub const ExprId = u32;
pub const PatId = u32;
pub const StmtId = u32;

pub const NO_CLOSE_POS: u32 = 0xFFFF_FFFF;

/// Where an access to a member of `expression`, or a call of it, is reported.
pub fn last_token_position(
    hir: auto,
    expression: ExprId,
    ctx: auto,
    ends_at_callee: auto,
): u32 {
    let last = hir.skip_type_assertions(expression);
    while (true) {
        let next: ExprId = last;
        switch (hir.exprAt(last).kind) {
            .Dot => return hir.name_pos(last),
            .Index idx => next = idx.index,
            .New site => {
                if (ends_at_callee(ctx, last, site)) {
                    next = hir.callAt(site).callee;
                } else {
                    const close = hir.callAt(site).close_pos;
                    if (close == NO_CLOSE_POS) {
                        next = hir.callAt(site).callee;
                    } else {
                        return close;
                    }
                }
            }
            .Call site => {
                const close = hir.callAt(site).close_pos;
                if (close == NO_CLOSE_POS) {
                    next = hir.callAt(site).callee;
                } else {
                    return close;
                }
            }
            .Binary bin => next = bin.right,
            .Cond cond => next = hir.branches(cond.branches).no,
            .Assign assign => next = assign.value,
            .Await operand => next = operand,
            .Unary unary => next = unary.operand,
            else => return hir.exprAt(last).pos,
        }
        last = hir.skip_type_assertions(next);
    }
}

/// The engine reads a string that the program evaluates as it is. `bun run` prints the rest of the file anew.
pub fn is_in_known_evaluation(file: auto, expression: ExprId): bool {
    return file.hir.is_in_known_evaluation(file.hir.exprAt(expression).pos);
}

/// The end of the head of a loop in front of `in` or `of`.
fn end_in_known_evaluation(file: auto, left: StmtId): u32? {
    const hir = file.hir;
    const end = switch (hir.stmtAt(left).kind) {
        .Var declarations => blk: {
            if (declarations.len() == 0) {
                return null;
            }
            const first = declarations.at(0);
            break :blk hir.patAt(hir.varDeclAt(first).pat).end;
        },
        .Expr target => hir.end_of_expr(target),
        else => return null,
    };
    if (hir.is_in_known_evaluation(end)) {
        return end;
    }
    return null;
}

/// Where a read of a variable that fails is reported, and whatever else has no place of its own.
pub fn reported_position(file: auto, expression: ExprId): u32 {
    const written = file.hir.exprAt(expression);
    return switch (written.kind) {
        .Ident => if (is_in_known_evaluation(file, expression)) written.end else written.pos,
        else => written.pos,
    };
}

fn new_ends_at_callee(file: auto, construction: ExprId, site: CallId): bool {
    return is_printed_without_parentheses(file, construction, site) &&
        !is_printed_as_call(file, construction, site);
}

pub fn last_token_position_of(file: auto, expression: ExprId): u32 {
    const hir = file.hir;
    if (is_in_known_evaluation(file, expression)) {
        return hir.end_of_expr(expression);
    }
    return last_token_position(hir, expression, file, new_ends_at_callee);
}

pub fn call_position(file: auto, site: auto, skip_trivia_fn: auto): u32 {
    const hir = file.hir;
    const callee = hir.skip_type_assertions(site.callee);
    const is_fn = switch (hir.exprAt(callee).kind) {
        .Fn => true,
        else => false,
    };
    if (is_fn && !is_in_known_evaluation(file, callee)) {
        const end_off: usize = hir.end_of_expr(site.callee);
        return u32(skip_trivia_fn(hir.text, end_off));
    }
    return last_token_position_of(file, site.callee);
}

pub fn construct_position(file: auto, expression: ExprId, skip_trivia_fn: auto): u32 {
    const hir = file.hir;
    const site = switch (hir.exprAt(expression).kind) {
        .New s => s,
        else => return hir.exprAt(expression).pos,
    };
    const call = hir.callAt(site);
    if (is_in_known_evaluation(file, expression)) {
        if (call.close_pos == NO_CLOSE_POS) {
            return hir.exprAt(expression).pos;
        }
        return call_position(file, call, skip_trivia_fn);
    }
    const reports_as_call = is_printed_as_call(file, expression, site) ||
        (call.close_pos != NO_CLOSE_POS && !is_printed_without_parentheses(file, expression, site));
    if (reports_as_call) {
        return call_position(file, call, skip_trivia_fn);
    }
    return hir.exprAt(expression).pos;
}

/// Where an error that is printed places the construction: `bun run` moves it back to `new`, where its printed source has a `new`.
pub fn construction_start(file: auto, expression: ExprId): u32? {
    const hir = file.hir;
    switch (hir.exprAt(expression).kind) {
        .New site => {
            if (is_printed_as_call(file, expression, site)) {
                return null;
            }
            return hir.exprAt(expression).pos;
        }
        else => return hir.exprAt(expression).pos,
    }
}

pub fn is_builtin_printed_as_call(id: BuiltinId): bool {
    return switch (id) {
        .Error,
        .TypeError,
        .SyntaxError,
        .RangeError,
        .ReferenceError,
        .EvalError,
        .URIError,
        .AggregateError,
        .Object,
        .Array,
        .Function,
        => true,
        else => false,
    };
}

/// `bun run` prints `new Error(x)` as `Error(x)`, but not in tail position.
pub fn is_printed_as_call(file: auto, expression: ExprId, site: CallId): bool {
    const callee = file.skip_type_syntax(file.hir.callAt(site).callee);
    const is_ident = switch (file.hir.exprAt(callee).kind) {
        .Ident => true,
        else => false,
    };
    if (!is_ident || is_in_known_evaluation(file, callee)) {
        return false;
    }
    const steps = file.builtins.global_path(file.hir, file.bound, callee) ?? return false;
    if (steps.len == 0 || !is_builtin_printed_as_call(steps[0].id)) {
        return false;
    }
    return !is_in_tail_position(file, expression);
}

/// As `Expr::any_in_tail_position` of the transpiler: by the syntax alone, whether or not a call there would be a tail call.
pub fn is_in_tail_position(file: auto, expression: ExprId): bool {
    const hir = file.hir;
    let last = expression;
    while (true) {
        let around: ExprId = 0;
        switch (file.bound.parent_of_expr(last)) {
            .Expr e => around = e,
            .Stmt statement => {
                return switch (hir.stmtAt(statement).kind) {
                    .Return => true,
                    else => false,
                };
            }
            .FnBody function => {
                return switch (hir.fnAt(function).body) {
                    .Expr body => body == last,
                    else => false,
                };
            }
            else => return false,
        }
        if (hir.type_assertion_operand(around) == last) {
            last = around;
            continue;
        }
        switch (hir.exprAt(around).kind) {
            .Cond cond => {
                if (cond.test_expr == last) {
                    return false;
                }
            }
            .Binary bin => {
                const is_tail_op = bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma;
                if (!is_tail_op || bin.right != last) {
                    return false;
                }
            }
            else => return false,
        }
        last = around;
    }
}

/// `bun run` prints `new A()` as `new A` where nothing reads or calls the result in place.
pub fn is_printed_without_parentheses(file: auto, expression: ExprId, site: CallId): bool {
    const hir = file.hir;
    if (hir.ids(hir.callAt(site).args).len > 0 || is_in_known_evaluation(file, expression)) {
        return false;
    }
    let operand = expression;
    while (true) {
        const around = switch (file.bound.parent_of_expr(operand)) {
            .Expr e => e,
            else => break,
        };
        if (hir.type_assertion_operand(around) == operand) {
            operand = around;
            continue;
        }
        switch (hir.exprAt(around).kind) {
            .Dot d => return d.obj != operand,
            .Index idx => return idx.obj != operand,
            .Call s => return hir.callAt(s).callee != operand,
            .New s => return hir.callAt(s).callee != operand,
            .TaggedTemplate s => return hir.taggedTemplateAt(s).callee != operand,
            else => break,
        }
    }
    return true;
}

/// Where a pattern reports that the value of `expression` is null or undefined: `bun run` reports at the last place that the expression can fail at.
pub fn destructured_position(file: auto, expression: ExprId, skip_trivia_fn: auto): u32? {
    const hir = file.hir;
    let last = file.skip_type_syntax(expression);
    while (true) {
        let next: ExprId = last;
        switch (hir.exprAt(last).kind) {
            .Ident, .ImportCall => return hir.exprAt(last).pos,
            .Dot d => return last_token_position_of(file, d.obj),
            .Index idx => return last_token_position_of(file, idx.obj),
            .Call site => return call_position(file, hir.callAt(site), skip_trivia_fn),
            .New => return construct_position(file, last, skip_trivia_fn),
            .Binary bin => {
                const propagates = bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma;
                if (!propagates) {
                    return null;
                }
                next = bin.right;
            }
            .Cond cond => next = hir.branches(cond.branches).no,
            .Assign assign => next = assign.value,
            .Await operand => next = operand,
            else => return null,
        }
        last = file.skip_type_syntax(next);
    }
}

/// The position of the async frame that awaits `operand`: `bun run` reports the last place that the operand can fail at.
pub fn awaited_position(file: auto, operand: ExprId, skip_trivia_fn: auto): u32? {
    const hir = file.hir;
    let last = file.skip_type_syntax(operand);
    while (true) {
        let next: ExprId = last;
        switch (hir.exprAt(last).kind) {
            .Dot d => return last_token_position_of(file, d.obj),
            .Index idx => return last_token_position_of(file, idx.obj),
            .Call site => return call_position(file, hir.callAt(site), skip_trivia_fn),
            .Binary bin => {
                const propagates = bin.op == .And || bin.op == .Or || bin.op == .Nullish || bin.op == .Comma;
                if (!propagates) {
                    return null;
                }
                next = bin.right;
            }
            .Cond cond => next = hir.branches(cond.branches).no,
            .Await inner => next = inner,
            else => return null,
        }
        last = file.skip_type_syntax(next);
    }
}

/// Whether the member or the call around `expression` reports at its last token too. One position quotes one expression.
pub fn shares_last_token(file: auto, expression: ExprId): bool {
    const hir = file.hir;
    let last = expression;
    while (true) {
        const around = switch (file.bound.parent_of_expr(last)) {
            .Expr e => e,
            else => break,
        };
        if (hir.type_assertion_operand(around) == last) {
            last = around;
            continue;
        }
        switch (hir.exprAt(around).kind) {
            .Dot => return true,
            .Index idx => {
                if (idx.obj == last) {
                    return true;
                }
            }
            .Call site => return hir.callAt(site).callee == last,
            .New site => return hir.callAt(site).callee == last,
            .TaggedTemplate site => return hir.taggedTemplateAt(site).callee == last,
            .Binary bin => {
                if (bin.right != last) {
                    return false;
                }
            }
            .Cond cond => {
                if (hir.branches(cond.branches).no != last) {
                    return false;
                }
            }
            .Assign assign => {
                if (assign.value != last) {
                    return false;
                }
            }
            .Await, .Unary => {},
            else => return false,
        }
        last = around;
    }
    return false;
}

/// The last name that a pattern binds, where nothing stands behind it.
fn last_name_of_pattern(file: auto, pattern: PatId): PatId? {
    const hir = file.hir;
    let last = pattern;
    while (true) {
        let inner: PatId = last;
        let has_default = false;
        switch (hir.patAt(last).kind) {
            .Ident => return last,
            .Object list => {
                if (list.len() == 0) {
                    return null;
                }
                const prop = hir.objPatPropAt(list.at(list.len() - 1));
                inner = prop.value;
                has_default = prop.default != null;
            }
            .Array list => {
                if (list.len() == 0) {
                    return null;
                }
                const elem = hir.arrPatElemAt(list.at(list.len() - 1));
                inner = elem.pat;
                has_default = elem.default != null;
            }
            .Missing => return null,
        }
        if (has_default) {
            return null;
        }
        last = inner;
    }
}

fn is_ascii_whitespace(byte: u8): bool {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == 0x0C;
}

/// Where a `for`-`of` loop reports what its subject refuses: at the last name in what the head declares or assigns to.
pub fn loop_head_position(file: auto, statement: StmtId, left: StmtId): u32 {
    const hir = file.hir;
    if (end := end_in_known_evaluation(file, left)) {
        const rest = hir.text[end..];
        let blanks: u32 = 0;
        for (byte of rest) {
            if (!is_ascii_whitespace(byte)) {
                break;
            }
            blanks += 1;
        }
        return end + blanks;
    }
    return switch (hir.stmtAt(left).kind) {
        .Var declarations => blk: {
            if (declarations.len() == 0) {
                break :blk hir.stmtAt(statement).start;
            }
            const first = declarations.at(0);
            if (name := last_name_of_pattern(file, hir.varDeclAt(first).pat)) {
                break :blk hir.patAt(name).pos;
            }
            break :blk hir.stmtAt(statement).start;
        },
        .Expr target => switch (hir.exprAt(file.skip_type_syntax(target)).kind) {
            .Ident, .Dot, .Index => last_token_position_of(file, target),
            else => hir.stmtAt(statement).start,
        },
        else => hir.stmtAt(statement).start,
    };
}

pub fn load_position(file: auto, call_expr: ExprId, skip_trivia_fn: auto): u32 {
    const hir = file.hir;
    return switch (hir.exprAt(call_expr).kind) {
        .Call site => call_position(file, hir.callAt(site), skip_trivia_fn),
        else => hir.exprAt(call_expr).pos,
    };
}

pub fn offset_of_text(source: []const u8, needle: []const u8): u32? {
    if (idx := std.mem.indexOf(u8, source, needle)) {
        return u32(idx);
    }
    return null;
}

pub fn collect_reported_positions(
    allocator: std.mem.Allocator,
    lowered_fragments: auto,
    opcode: auto,
): std.array_list.Managed(u32)! {
    let out = std.array_list.Managed(u32).init(allocator);
    errdefer out.deinit();
    for (fragment of lowered_fragments) {
        for (func of fragment.functions) {
            for (block of func.body.blocks()) {
                for (value of block.values()) {
                    if (value.opcode == opcode) {
                        if (pos := value.position) {
                            out.append(pos)?;
                        }
                    }
                }
            }
        }
    }
    return out;
}
