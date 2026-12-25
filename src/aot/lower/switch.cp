// Source: bun-v1.5.0 src/aot/lower/switch.rs | Eco: decouple

pub import dispatch from "./switch/dispatch.cp";
pub import loops_by_case from "./switch/loops_by_case.cp";

import ir_ids from "../ir/ids.cp";
import ir_types from "../ir/types.cp";

pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const CaseId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub const KnownCase = loops_by_case.KnownCase;

pub struct ClauseGroup {
    first: u32,
    end: u32,
    body: BlockId,
}

pub struct CaseTest {
    expression: ExprId,
    constant_tag: u8,
    constant_payload: u64,
    read_off: SymbolId?,
    target: BlockId,
}

pub struct TypeofCaseName {
    name: Atom,
    target: BlockId,
}

pub struct SwitchSubject {
    value: ValueId,
    local: SymbolId?,
    field: u64?,

    fn is_narrowed_on_edges(): bool {
        return _.local != null || _.field != null;
    }
}

pub fn lower_switch(
    allocator: std.mem.Allocator,
    lowering: auto,
    statement: StmtId,
    expr: ExprId,
    cases: auto,
    scope_mod: auto,
): void! {
    const switched_by_kind = find_operand_switched_by_kind(lowering, expr, cases);
    let subject = SwitchSubject{ value: 0, local: null, field: null };
    if (operand := switched_by_kind) {
        const value = lowering.lower_typeof_operand(operand);
        let local = scope_mod.find_tested_local(lowering, operand);
        if (loc := local) {
            if (lowering.read_local(loc) != value) local = null;
        }
        subject = SwitchSubject{ value: value, local: local, field: null };
    } else {
        subject = SwitchSubject{
            value: lowering.lower_expression(expr),
            local: scope_mod.find_tested_local(lowering, expr),
            field: lowering.find_tested_field(expr),
        };
    }

    const scope = lowering.enter_own_scope(statement);
    const after = lowering.create_block();
    lowering.push_break_target(statement, .Switch, after);

    let groups = create_clause_groups(allocator, lowering, cases)?;
    defer groups.deinit();
    const hir = lowering.file.hir;
    let tests = std.array_list.Managed(CaseTest).init(allocator);
    defer tests.deinit();
    let default_target = after;

    for (group of groups.items) {
        let index: u32 = group.first;
        while (index < group.end) : (index += 1) {
            const case_node = hir.caseAt(cases.at(@as(usize, @intCast(index))));
            if (expression := lowering.expr_some(case_node.test_expr)) {
                let folded = find_constant(lowering.file, expression);
                let read_off: SymbolId? = null;
                if (folded.is_unknown()) {
                    if (born := lowering.file.find_member_of_enum_that_stays_as_born(expression)) {
                        folded = born.as_folded();
                        read_off = born.variable;
                    }
                }
                tests.append(CaseTest{
                    expression: expression,
                    constant_tag: folded.tag,
                    constant_payload: folded.payload,
                    read_off: read_off,
                    target: group.body,
                })?;
            } else {
                default_target = group.body;
            }
        }
    }

    const target_of_case = if (switched_by_kind != null)
        null
    else
        lowering.find_target_of_case(expr, tests.items, default_target);

    if (switched_by_kind != null) {
        let names = std.array_list.Managed(TypeofCaseName).init(allocator);
        defer names.deinit();
        for (test_case of tests.items) {
            if (name := lowering.file.folded_string_atom(test_case.constant_tag, test_case.constant_payload)) {
                names.append(TypeofCaseName{ name: name, target: test_case.target })?;
            }
        }
        lowering.jump_by_typeof(subject.value, subject.local, names.items, default_target);
    } else if (target := target_of_case) {
        lowering.jump(target);
    } else {
        lowering.emit_dispatch(subject, tests.items, default_target);
    }

    let idx: usize = 0;
    while (idx < groups.items.len) : (idx += 1) {
        const group = groups.items[idx];
        lowering.continue_in(group.body);
        const last_case = cases.at(@as(usize, @intCast(group.end - 1)));
        lowering.count_case(last_case);
        if (target_of_case == null || !lowering.builder.is_unreachable()) {
            lowering.lower_statements(hir.caseAt(last_case).body);
        }
        const next = if (idx + 1 < groups.items.len) groups.items[idx + 1].body else after;
        lowering.jump(next);
    }

    lowering.pop_jump_target();
    lowering.continue_in(after);
    lowering.leave_own_scope(scope);
}

fn find_operand_switched_by_kind(lowering: auto, subject: ExprId, cases: auto): ExprId? {
    const operand = lowering.find_typeof_operand(subject);
    if (operand == null) return null;
    const hir = lowering.file.hir;
    for (case_id of cases.iter()) {
        if (test_expr := lowering.expr_some(hir.caseAt(case_id).test_expr)) {
            const folded = find_constant(lowering.file, test_expr);
            if (!folded.is_string_constant()) return null;
        }
    }
    return operand;
}

fn create_clause_groups(
    allocator: std.mem.Allocator,
    lowering: auto,
    cases: auto,
): std.array_list.Managed(ClauseGroup)! {
    const hir = lowering.file.hir;
    let groups = std.array_list.Managed(ClauseGroup).init(allocator);
    errdefer groups.deinit();
    let first: u32 = 0;
    while (first < cases.len) {
        let end: u32 = first + 1;
        while (end < cases.len &&
            hir.caseAt(cases.at(@as(usize, @intCast(end - 1)))).body.is_empty() &&
            !lowering.file.counts_executions())
        {
            end += 1;
        }
        const body = lowering.create_block();
        groups.append(ClauseGroup{ first: first, end: end, body: body })?;
        first = end;
    }
    return groups;
}

fn fits_every_asserted_type(file: auto, expression: ExprId, constant: auto): bool {
    let current = expression;
    while (operand := file.hir.type_assertion_operand(current)) {
        switch (file.hir.exprAt(current).kind) {
            .As as_node => {
                const asserted = file.assertion_position(as_node.ty).ty;
                let fits = false;
                switch (constant) {
                    .Number num => {
                        if (asserted == TypeTable.NUMBER) {
                            fits = true;
                        } else if (asserted == TypeTable.INT32) {
                            const num_i32 = @as(i32, @intFromFloat(num));
                            const back = @as(f64, @floatFromInt(num_i32));
                            fits = @as(u64, @bitCast(back)) == @as(u64, @bitCast(num));
                        }
                    }
                    .String => fits = asserted == TypeTable.STRING,
                    else => fits = false,
                }
                if (!fits) return false;
            }
            else => {}
        }
        current = operand;
    }
    return true;
}

pub fn find_constant(file: auto, expression: ExprId): @TypeOf(file.decisions().constant(file.hir, expression)) {
    const inner = file.skip_type_syntax(expression);
    let folded = file.decisions().constant(file.hir, inner);
    if (folded.is_unknown()) {
        if (val := file.find_enum_member_read(inner)) {
            if (file.find_member_of_loaded_module(inner) == null) {
                folded = file.folded_constant(val);
            }
        }
    }
    if (constant := folded.as_constant()) {
        if (!file.passes_every_assertion(expression, constant) &&
            !fits_every_asserted_type(file, expression, constant))
        {
            return file.folded_unknown();
        }
    }
    return folded;
}
