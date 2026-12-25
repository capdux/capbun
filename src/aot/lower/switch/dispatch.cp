// Source: bun-v1.5.0 src/aot/lower/switch/dispatch.rs | Eco: decouple

pub const Atom = u32;
pub const BlockId = u32;
pub const StringId = u32;
pub const SymbolId = u32;
pub const ValueId = u32;
const TRACKED_INTEGER_BOUND: f64 = 9007199254740992.0;
pub const SUBJECT_PROOF: [1]u32 = [0];

pub union(enum) Constant { Number: f64, String: Atom, Boolean: bool, Null: void, Undefined: void, Other: u64 }
pub union(enum) CaseKey { Integer: i64, String: Atom, Other: Constant }

pub struct CaseEdge {
    block: BlockId,
    narrowed: ValueId?,
    target: BlockId,
    fn has_proof(): bool { return _.narrowed != null; }
}

pub struct IntCase { key: i64, target: BlockId }
pub struct StrCase { key: StringId, target: BlockId }
pub struct OtherCase { constant: Constant, target: BlockId }

pub fn classify_constant(constant: Constant): CaseKey {
    switch (constant) {
        .Number num => {
            if (@trunc(num) == num && @abs(num) < TRACKED_INTEGER_BOUND) {
                return CaseKey{ Integer: @intFromFloat(num) };
            }
            return CaseKey{ Other: constant };
        }
        .String text => return CaseKey{ String: text },
        else => return CaseKey{ Other: constant },
    }
}

pub fn add_int_case(cases: *std.array_list.Managed(IntCase), seen: *std.AutoHashMap(i64, void), key: i64, target: BlockId)! {
    if (!seen.contains(key)) {
        seen.put(key, undefined)?;
        cases.append(IntCase{ key: key, target: target })?;
    }
}

pub fn add_str_case(cases: *std.array_list.Managed(StrCase), seen: *std.AutoHashMap(StringId, void), key: StringId, target: BlockId)! {
    if (!seen.contains(key)) {
        seen.put(key, undefined)?;
        cases.append(StrCase{ key: key, target: target })?;
    }
}

fn contains_symbol(list: []const SymbolId, needle: SymbolId): bool {
    for (item of list) { if (item == needle) return true; }
    return false;
}

pub fn emit_dispatch(allocator: std.mem.Allocator, lowering: auto, subject_in: auto, tests: auto, default_target: BlockId)! {
    let subject = subject_in;
    let objects_met = std.array_list.Managed(SymbolId).init(allocator);
    defer objects_met.deinit();

    let offset: usize = 0;
    while (offset < tests.len) {
        const first = tests[offset];
        if (variable := first.read_off) {
            if (!contains_symbol(objects_met.items, variable)) {
                lowering.set_position(lowering.file.hir.exprAt(first.expression).pos);
                lowering.lower_expression_for_effect(first.expression);
                objects_met.append(variable)?;
            }
        }

        let run_length: usize = 0;
        while (offset + run_length < tests.len) : (run_length += 1) {
            const candidate = tests[offset + run_length];
            let is_ready_const = false;
            switch (candidate.constant) {
                .Constant => {
                    is_ready_const = if (req_var := candidate.read_off)
                        contains_symbol(objects_met.items, req_var)
                    else
                        true;
                }
                else => {}
            }
            if (!is_ready_const) break;
        }

        if (run_length == 0) {
            emit_evaluated_test(lowering, &subject, first);
            offset += 1;
        } else {
            lowering.set_position(lowering.file.hir.exprAt(first.expression).pos);
            emit_constant_run(allocator, lowering, &subject, tests[offset..offset + run_length])?;
            offset += run_length;
        }
    }
    lowering.jump(default_target);
}

fn emit_constant_run(allocator: std.mem.Allocator, lowering: auto, subject: auto, run: auto)! {
    let integers = std.array_list.Managed(IntCase).init(allocator);
    defer integers.deinit();
    let strings = std.array_list.Managed(StrCase).init(allocator);
    defer strings.deinit();
    let others = std.array_list.Managed(OtherCase).init(allocator);
    defer others.deinit();
    let seen_integers = std.AutoHashMap(i64, void).init(allocator);
    defer seen_integers.deinit();
    let seen_strings = std.AutoHashMap(StringId, void).init(allocator);
    defer seen_strings.deinit();

    for (entry of run) {
        switch (classify_constant(entry.constant.unwrap_constant())) {
            .Integer int_val => add_int_case(&integers, &seen_integers, int_val, entry.target)?,
            .String text => add_str_case(&strings, &seen_strings, lowering.file.intern_atom(text), entry.target)?,
            .Other other_const => others.append(OtherCase{ constant: other_const, target: entry.target })?,
        }
    }

    emit_int_table_switch(allocator, lowering, subject, integers.items)?;
    emit_str_table_switch(allocator, lowering, subject, strings.items)?;
    for (entry of others.items) {
        emit_comparison(lowering, subject, lowering.emit_constant(entry.constant), entry.target);
    }
}

fn emit_evaluated_test(lowering: auto, subject: auto, test_case: auto) {
    switch (test_case.constant) {
        .Unknown, .ConstantOutsideDeadZone => {}
        .Constant => unreachable,
    }
    const before = if (loc := subject.local) lowering.read_local(loc) else null;
    const tested = lowering.lower_expression(test_case.expression);
    const after = if (loc := subject.local) lowering.read_local(loc) else null;
    if (before != after) subject.local = null;
    if (field := subject.field) {
        if (!lowering.is_holder_unchanged(field)) subject.field = null;
    }
    lowering.set_position(lowering.file.hir.exprAt(test_case.expression).pos);
    emit_comparison(lowering, subject, tested, test_case.target);
}

fn create_case_edge(lowering: auto, subject: auto, target: BlockId): CaseEdge {
    if (!subject.is_narrowed_on_edges()) return CaseEdge{ block: target, narrowed: null, target: target };
    const block = lowering.create_block();
    return CaseEdge{ block: block, narrowed: lowering.builder.add_edge_result(block), target: target };
}

fn finish_case_edges(lowering: auto, subject: auto, edges: []const CaseEdge) {
    for (edge of edges) {
        const narrowed = edge.narrowed ?? continue;
        lowering.continue_in(edge.block);
        if (loc := subject.local) lowering.rebind_local(loc, narrowed);
        if (field := subject.field) * = lowering.narrow_holder(field, narrowed);
        lowering.jump(edge.target);
    }
}

fn emit_int_table_switch(allocator: std.mem.Allocator, lowering: auto, subject: auto, cases: []const IntCase)! {
    if (cases.len == 0) return;
    const next = lowering.create_block();
    let case_edges = std.array_list.Managed(CaseEdge).init(allocator);
    defer case_edges.deinit();
    let keys = std.array_list.Managed(i64).init(allocator);
    defer keys.deinit();
    for (c of cases) {
        case_edges.append(create_case_edge(lowering, subject, c.target))?;
        keys.append(c.key)?;
    }
    lowering.builder.switch_int_cases(subject.value, keys.items, case_edges.items, next);
    finish_case_edges(lowering, subject, case_edges.items);
    lowering.continue_in(next);
}

fn emit_str_table_switch(allocator: std.mem.Allocator, lowering: auto, subject: auto, cases: []const StrCase)! {
    if (cases.len == 0) return;
    const next = lowering.create_block();
    let case_edges = std.array_list.Managed(CaseEdge).init(allocator);
    defer case_edges.deinit();
    let keys = std.array_list.Managed(StringId).init(allocator);
    defer keys.deinit();
    for (c of cases) {
        case_edges.append(create_case_edge(lowering, subject, c.target))?;
        keys.append(c.key)?;
    }
    lowering.builder.switch_str_cases(subject.value, keys.items, case_edges.items, next);
    finish_case_edges(lowering, subject, case_edges.items);
    lowering.continue_in(next);
}

fn emit_comparison(lowering: auto, subject: auto, tested: ValueId, target: BlockId) {
    const is_equal = lowering.builder.strict_eq(subject.value, tested);
    const taken = create_case_edge(lowering, subject, target);
    const next = lowering.create_block();
    if (!subject.is_narrowed_on_edges()) {
        lowering.builder.branch_case_edge(is_equal, taken, next, false);
        lowering.continue_in(next);
        return;
    }
    const remaining = lowering.builder.add_edge_result(next);
    lowering.builder.branch_case_edge(is_equal, taken, next, true);
    const taken_slice: [1]CaseEdge = [taken];
    finish_case_edges(lowering, subject, taken_slice[0..]);
    lowering.continue_in(next);
    if (loc := subject.local) lowering.rebind_local(loc, remaining);
    if (field := subject.field) subject.field = lowering.narrow_holder(field, remaining);
    subject.value = remaining;
}
