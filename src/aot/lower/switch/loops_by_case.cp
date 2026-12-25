// Source: bun-v1.5.0 src/aot/lower/switch/loops_by_case.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const BlockId = ir_ids.BlockId;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const StmtId = u32;

pub struct KnownCase {
    variable: SymbolId,
    keys: std.array_list.Managed(u64),
    key: u64?,
    ~init() { _.keys.deinit(); }
    fn contains_key(k: u64): bool { for (item of _.keys.items) { if (item == k) return true; } return false; }
}

pub struct Comparison { variable: SymbolId, constant: ExprId, folded_tag: u8, folded_payload: u64, key: u64, is_negated: bool }
struct CaseStart { block: BlockId, key: u64? }

pub fn is_loop_kind(kind: auto): bool {
    return switch (kind) { .For, .ForIn, .While, .DoWhile => true, .ForOf fo => !fo.is_await, else => false };
}

fn find_key(lowering: auto, test_expr: ExprId, switch_mod: auto): Comparison? {
    const folded = switch_mod.find_constant(lowering.file, test_expr);
    switch (folded) {
        .Constant constant => {
            const classified = switch_mod.classify_constant(constant);
            if (classified.is_other()) return null;
            return Comparison{ variable: 0, constant: test_expr, folded_tag: folded.tag_byte(), folded_payload: folded.payload_bits(), key: classified.encode(), is_negated: false };
        }
        else => return null,
    }
}

fn read_comparison(lowering: auto, expression: ExprId, scope_mod: auto, switch_mod: auto): Comparison? {
    const bin = switch (lowering.file.hir.exprAt(expression).kind) { .Binary b => b, else => return null };
    if (bin.op != .EqEqEq && bin.op != .NotEqEq) return null;
    const is_negated = bin.op == .NotEqEq;
    const pairs: [2][2]ExprId = [[bin.left, bin.right], [bin.right, bin.left]];
    for (pair of pairs) {
        if (variable := scope_mod.find_tested_local(lowering, pair[0])) {
            if (found := find_key(lowering, pair[1], switch_mod)) {
                return Comparison{ variable: variable, constant: found.constant, folded_tag: found.folded_tag, folded_payload: found.folded_payload, key: found.key, is_negated: is_negated };
            }
        }
    }
    return null;
}

fn read_switch(allocator: std.mem.Allocator, lowering: auto, statement: StmtId, scope_mod: auto, switch_mod: auto): (std.array_list.Managed(Comparison)?)! {
    const hir = lowering.file.hir;
    const sw = switch (hir.stmtAt(statement).kind) { .Switch s => s, else => return null };
    const var_opt = scope_mod.find_tested_local(lowering, sw.expr);
    if (var_opt == null) return null;
    const variable = var_opt.?;
    let comparisons = std.array_list.Managed(Comparison).init(allocator);
    errdefer comparisons.deinit();
    comparisons.ensureTotalCapacity(sw.cases.len)?;
    for (case_id of sw.cases.iter()) {
        const test_opt = hir.caseAt(case_id).test_expr.some();
        if (test_opt == null) continue;
        const found_opt = find_key(lowering, test_opt.?, switch_mod);
        if (found_opt == null) { comparisons.deinit(); return null; }
        const found = found_opt.?;
        comparisons.append(Comparison{ variable: variable, constant: test_opt.?, folded_tag: found.folded_tag, folded_payload: found.folded_payload, key: found.key, is_negated: false })?;
    }
    return comparisons;
}

fn is_stored_in(lowering: auto, variable: SymbolId, statement: StmtId): bool {
    const hir = lowering.file.hir;
    const stmt = hir.stmtAt(statement);
    for (store of lowering.file.bound.stores_to(variable)) {
        const pos = hir.exprAt(store.target).pos;
        if (pos >= stmt.start && pos < stmt.loc.end) return true;
    }
    return false;
}

fn find_cases_of_loop(
    allocator: std.mem.Allocator,
    lowering: auto,
    statement: StmtId,
    scope_mod: auto,
    switch_mod: auto,
): (std.array_list.Managed(Comparison)?)! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let pending = std.array_list.Managed(@TypeOf(hir.stmt_tree_node(statement))).init(allocator);
    defer pending.deinit();
    hir.push_tree_children(hir.stmt_tree_node(statement), *pending)?;

    let comparisons = std.array_list.Managed(Comparison).init(allocator);
    defer comparisons.deinit();
    let declared = std.array_list.Managed(SymbolId).init(allocator);
    defer declared.deinit();
    let accesses_element = false;

    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Function, .Class => return null,
            .Pattern pattern => {
                switch (hir.patAt(pattern).kind) {
                    .Ident => {
                        if (sym := bound.static_initialized_symbol(pattern)) {
                            declared.append(sym)?;
                        }
                    }
                    else => {}
                }
            }
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Await, .Yield, .TaggedTemplate, .Regex, .ImportCall => return null,
                    .Index idx => {
                        const idx_kind = hir.exprAt(idx.index).kind;
                        if (idx_kind != .Number && idx_kind != .String) {
                            accesses_element = true;
                        }
                    }
                    .Binary => {
                        if (comp := read_comparison(lowering, expression, scope_mod, switch_mod)) {
                            comparisons.append(comp)?;
                        }
                    }
                    else => {}
                }
            }
            .Stmt inner => {
                const inner_kind = hir.stmtAt(inner).kind;
                switch (inner_kind) {
                    .Try, .With, .ForOf => return null,
                    .Switch => {
                        let sw_opt = read_switch(allocator, lowering, inner, scope_mod, switch_mod)?;
                        if (sw_opt != null) {
                            defer sw_opt.?.deinit();
                            comparisons.appendSlice(sw_opt.?.items)?;
                        }
                    }
                    else => {
                        if (is_loop_kind(inner_kind)) {
                            return null;
                        }
                    }
                }
            }
        }
        hir.push_tree_children(node, *pending)?;
    }

    switch (hir.stmtAt(statement).kind) {
        .ForOf => accesses_element = true,
        else => {}
    }
    if (!accesses_element) {
        return null;
    }

    let variables = std.array_list.Managed(SymbolId).init(allocator);
    defer variables.deinit();
    for (comp of comparisons.items) {
        if (!contains_u32(variables.items, comp.variable)) {
            variables.append(comp.variable)?;
        }
    }

    for (variable of variables.items) {
        if (contains_u32(declared.items, variable) || is_stored_in(lowering, variable, statement)) {
            continue;
        }
        let cases = std.array_list.Managed(Comparison).init(allocator);
        errdefer cases.deinit();
        for (comp of comparisons.items) {
            if (comp.variable == variable && !contains_case_key(cases.items, comp.key)) {
                cases.append(comp)?;
            }
        }
        if (cases.items.len >= 2 && is_worth_a_loop_for_each_case(allocator, lowering, statement, cases.items, scope_mod, switch_mod)?) {
            return cases;
        }
        cases.deinit();
    }
    return null;
}

fn holds_call(allocator: std.mem.Allocator, lowering: auto, initial_nodes: auto): bool! {
    const hir = lowering.file.hir;
    let pending = std.array_list.Managed(@TypeOf(initial_nodes[0])).init(allocator);
    defer pending.deinit();
    pending.appendSlice(initial_nodes)?;
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Expr expression => {
                const kind = hir.exprAt(expression).kind;
                if (kind == .Call || kind == .New) {
                    return true;
                }
            }
            else => {}
        }
        hir.push_tree_children(node, *pending)?;
    }
    return false;
}

fn is_worth_a_loop_for_each_case(
    allocator: std.mem.Allocator,
    lowering: auto,
    statement: StmtId,
    cases: []const Comparison,
    scope_mod: auto,
    switch_mod: auto,
): bool! {
    const hir = lowering.file.hir;
    const variable = cases[0].variable;
    const NodeType = @TypeOf(hir.stmt_tree_node(statement));
    let children = std.array_list.Managed(NodeType).init(allocator);
    defer children.deinit();
    let cases_without_calls: usize = 0;

    let pending_nodes = std.array_list.Managed(NodeType).init(allocator);
    defer pending_nodes.deinit();
    let pending_excl = std.array_list.Managed(usize).init(allocator);
    defer pending_excl.deinit();
    pending_nodes.append(hir.stmt_tree_node(statement))?;
    pending_excl.append(0)?;

    while (pending_nodes.items.len > 0) {
        const node = pending_nodes.pop().?;
        const excluded = pending_excl.pop().?;
        if (excluded >= cases.len) {
            continue;
        }
        let handled = false;
        switch (node) {
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Call, .New, .Array, .Object, .Template, .Jsx => return false,
                    .Cond c => {
                        if (it := read_comparison(lowering, c.test_expr, scope_mod, switch_mod)) {
                            if (it.variable == variable) {
                                const branches = hir.branches(c.branches);
                                const own_e = if (it.is_negated) branches.no else branches.yes;
                                const shared_e = if (it.is_negated) branches.yes else branches.no;
                                const single: [1]NodeType = [hir.expr_tree_node(own_e)];
                                if (!holds_call(allocator, lowering, single[0..1])?) {
                                    cases_without_calls += 1;
                                }
                                pending_nodes.append(hir.expr_tree_node(shared_e))?;
                                pending_excl.append(excluded + 1)?;
                                handled = true;
                            }
                        }
                    }
                    else => {}
                }
            }
            .Stmt inner => {
                switch (hir.stmtAt(inner).kind) {
                    .If if_s => {
                        if (it := read_comparison(lowering, if_s.test_expr, scope_mod, switch_mod)) {
                            if (it.variable == variable) {
                                const own_s = if (it.is_negated) if_s.no else if_s.yes;
                                const shared_s = if (it.is_negated) if_s.yes else if_s.no;
                                if (lowering.stmt_some(own_s) != null) {
                                    const single: [1]NodeType = [hir.stmt_tree_node(own_s)];
                                    if (!holds_call(allocator, lowering, single[0..1])?) {
                                        cases_without_calls += 1;
                                    }
                                }
                                if (lowering.stmt_some(shared_s) != null) {
                                    pending_nodes.append(hir.stmt_tree_node(shared_s))?;
                                    pending_excl.append(excluded + 1)?;
                                }
                                handled = true;
                            }
                        }
                    }
                    .Switch sw => {
                        const tested_opt = scope_mod.find_tested_local(lowering, sw.expr);
                        if (tested_opt != null && tested_opt.? == variable) {
                            let sw_opt = read_switch(allocator, lowering, inner, scope_mod, switch_mod)?;
                            if (sw_opt != null) {
                                sw_opt.?.deinit();
                                for (case_id of sw.cases.iter()) {
                                    const c = hir.caseAt(case_id);
                                    let body_nodes = std.array_list.Managed(NodeType).init(allocator);
                                    defer body_nodes.deinit();
                                    for (s_id of hir.ids(c.body)) {
                                        body_nodes.append(hir.stmt_tree_node(s_id))?;
                                    }
                                    if (c.test_expr.some() != null && body_nodes.items.len > 0) {
                                        if (!holds_call(allocator, lowering, body_nodes.items)?) {
                                            cases_without_calls += 1;
                                        }
                                    }
                                }
                                handled = true;
                            }
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
        if (!handled) {
            children.clearRetainingCapacity();
            hir.push_tree_children(node, *children)?;
            for (ch of children.items) {
                pending_nodes.append(ch)?;
                pending_excl.append(excluded)?;
            }
        }
    }
    return cases_without_calls >= 2;
}

pub fn try_lower_loop_by_case(
    allocator: std.mem.Allocator,
    lowering: auto,
    statement: StmtId,
    scope_mod: auto,
    switch_mod: auto,
): bool! {
    if (!is_loop_kind(lowering.file.hir.stmtAt(statement).kind)
        || lowering.known_case != null
        || lowering.file.counts_executions()
        || lowering.builder.is_unreachable())
    {
        return false;
    }
    let cases_opt = find_cases_of_loop(allocator, lowering, statement, scope_mod, switch_mod)?;
    if (cases_opt == null) {
        return false;
    }
    defer cases_opt.?.deinit();
    const cases = cases_opt.?.items;
    const variable = cases[0].variable;

    let tests = std.array_list.Managed(@TypeOf(switch_mod.make_case_test(0, 0, 0, undefined))).init(allocator);
    defer tests.deinit();
    for (c of cases) {
        tests.append(switch_mod.make_case_test(c.constant, c.folded_tag, c.folded_payload, lowering.create_block()))?;
    }
    const otherwise = lowering.create_block();
    const subject = switch_mod.make_subject(lowering.read_local(variable), null, null);
    lowering.emit_dispatch(subject, tests.items, otherwise);
    const after = lowering.create_block();

    let starts = std.array_list.Managed(CaseStart).init(allocator);
    defer starts.deinit();
    let idx: usize = 0;
    while (idx < cases.len) : (idx += 1) {
        starts.append(CaseStart{ block: tests.items[idx].target, key: cases[idx].key })?;
    }
    starts.append(CaseStart{ block: otherwise, key: null })?;

    for (st of starts.items) {
        lowering.continue_in(st.block);
        let keys = std.array_list.Managed(u64).init(allocator);
        for (c of cases) {
            keys.append(c.key)?;
        }
        lowering.set_known_case(KnownCase{ variable: variable, keys: keys, key: st.key });
        lowering.lower_statement(statement);
        lowering.jump(after);
    }
    lowering.clear_known_case();
    lowering.continue_in(after);
    return true;
}

pub fn find_answer_of_case(lowering: auto, test_expr: ExprId, scope_mod: auto, switch_mod: auto): bool? {
    if (lowering.known_case == null) return null;
    const comp_opt = read_comparison(lowering, test_expr, scope_mod, switch_mod);
    if (comp_opt == null) return null;
    const comp = comp_opt.?;
    const known = lowering.known_case.?;
    if (comp.variable != known.variable || !known.contains_key(comp.key)) return null;
    let matches_key = false;
    if (k := known.key) { matches_key = k == comp.key; }
    return matches_key != comp.is_negated;
}

pub fn find_target_of_case(lowering: auto, subject: ExprId, tests: auto, default_target: BlockId, scope_mod: auto, switch_mod: auto): BlockId? {
    if (lowering.known_case == null) return null;
    const var_opt = scope_mod.find_tested_local(lowering, subject);
    if (var_opt == null) return null;
    const known = lowering.known_case.?;
    if (var_opt.? != known.variable) return null;
    let found: BlockId? = null;
    for (t of tests) {
        switch (t.constant) {
            .Constant constant => {
                const key = switch_mod.classify_constant(constant).encode();
                if (t.read_off != null || !known.contains_key(key)) return null;
                if (found == null) {
                    if (k := known.key) { if (k == key) found = t.target; }
                }
            }
            else => return null,
        }
    }
    return found ?? default_target;
}

fn contains_u32(slice: []const u32, target: u32): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}

fn contains_case_key(slice: []const Comparison, key: u64): bool {
    for (c of slice) { if (c.key == key) return true; }
    return false;
}
