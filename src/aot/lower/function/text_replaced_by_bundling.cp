// Source: bun-v1.5.0 src/aot/lower/function/text_replaced_by_bundling.rs | Eco: decouple
import text_jsx from "./text_of_jsx.cp";
import text_mod from "./text.cp";

pub const ReplacedText = text_jsx.ReplacedText;
pub const ReplacedList = text_jsx.ReplacedList;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;

pub struct StmtIdList { start: u32, len: u32, }

pub struct FirstByteEntry { expr: ExprId, first: u8, }

pub enum HeadOf: u8 { Statement, ArrowBody, }

pub struct HeadEntry { head: ExprId, head_of: HeadOf, }

pub struct AtomVec {
    items: std.array_list.Managed(Atom),
    static fn init(allocator: std.mem.Allocator): AtomVec {
        return AtomVec{ items: std.array_list.Managed(Atom).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn contains(atom: Atom): bool {
        for (existing of _.items.items) if (existing == atom) return true;
        return false;
    }
    fn appendUnique(*_, atom: Atom)! { if (!_.contains(atom)) _.items.append(atom)?; }
}

pub fn find_text_replaced_by_bundling(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    decisions_raw: auto,
    atoms: auto,
    values_first_in_text: []const FirstByteEntry,
    counts_executions: bool,
    may_hide_undefined: bool,
    known_eval: Atom,
): ReplacedList! {
    const decisions = decisions_raw.as_folded_by_bun_run();
    let finder = BundlingFinder.init(allocator, values_first_in_text, may_hide_undefined, known_eval);
    defer finder.~init();
    finder.add_branches_of_statements(hir, bound, &decisions, atoms)?;
    let folded = std.array_list.Managed(ExprId).init(allocator);
    defer folded.deinit();
    if (!counts_executions) finder.find_operators_printed_as_one_operand(hir, bound, &decisions, &folded)?;
    finder.add_parentheses_at_heads(hir, bound, &decisions, atoms, folded.items)?;
    for (expression of folded.items) finder.add_operator_printed_as_one_operand(hir, bound, &decisions, expression)?;
    finder.add_defined_names(hir, bound, &decisions, atoms)?;
    finder.end_prologues(hir, &decisions, atoms)?;
    return finder.take_replaced();
}

pub struct BundlingFinder {
    allocator: std.mem.Allocator,
    replaced: ReplacedList,
    kept_alone: std.AutoHashMap(ExprId, ExprId),
    opened: std.AutoHashMap(ExprId, void),
    defined_at_heads: std.AutoHashMap(ExprId, void),
    values_first_in_text: []const FirstByteEntry,
    may_hide_undefined: bool,
    known_eval: Atom,
    static fn init(allocator: std.mem.Allocator, values_first_in_text: []const FirstByteEntry, may_hide_undefined: bool, known_eval: Atom): BundlingFinder {
        return BundlingFinder{
            allocator: allocator,
            replaced: ReplacedList.init(allocator),
            kept_alone: std.AutoHashMap(ExprId, ExprId).init(allocator),
            opened: std.AutoHashMap(ExprId, void).init(allocator),
            defined_at_heads: std.AutoHashMap(ExprId, void).init(allocator),
            values_first_in_text: values_first_in_text,
            may_hide_undefined: may_hide_undefined,
            known_eval: known_eval,
        };
    }
    ~init() {
        _.replaced.~init();
        _.kept_alone.deinit();
        _.opened.deinit();
        _.defined_at_heads.deinit();
    }
    fn take_replaced(*_): ReplacedList {
        const out = _.replaced;
        _.replaced = ReplacedList.init(_.allocator);
        return out;
    }
    fn replace(*_, start: u32, end: u32, text: []const u8)! { if (start < end || text.len > 0) _.replaced.pushCopy(start, end, text)?; }
    fn leave_out(*_, start: u32, end: u32)! { _.replace(start, end, "")?; }
    /// A line that cannot continue `a++` or `() => {}` may continue what stands in front of them.
    fn leave_out_last_operand(*_, hir: auto, start: u32, end: u32)! {
        _.leave_out(start, end)?;
        const next: u32 = @intCast(hir.skip_trivia(hir.text, @as(usize, end)));
        let would_continue = false;
        if (b := byte_at(hir, next)) {
            if (b == '-') {
                const next_b = byte_at(hir, next + 1);
                would_continue = (next_b == null || next_b.? != '-');
            } else if (b == '<') {
                would_continue = true;
            } else if (b == '(' || b == '[' || b == '`' || b == '+' || b == '*' || b == '/') {
                would_continue = true;
            }
        }
        if (start < end && would_continue) _.replace(next, next, ";")?;
    }
    /// `return!0?a:b` must not become `returna`.
    fn keep_apart_from_keyword(*_, hir: auto, start: u32)! { if (text_mod.follows_keyword(hir, start)) _.replace(start, start, " ")?; }
    fn add_branches_of_statements(*_, hir: auto, bound: auto, decisions: auto, atoms: auto)! {
        let declared = _.find_names_declared_in_branches(hir, bound, decisions)?;
        defer deinit_branch_map(&declared);
        let decl_buf = std.array_list.Managed(u8).init(_.allocator);
        defer decl_buf.deinit();
        for (branch of decisions.dead_stmts()) {
            const parent = switch (bound.parent_of_stmt(branch)) {
                .Stmt s => s,
                else => continue,
            };
            const if_stmt = switch (hir.stmtAt(parent).kind) {
                .If info => info,
                else => continue,
            };
            if (decisions.is_dead_stmt(parent)) continue;
            const names_opt = declared.getPtr(branch);
            if (branch == if_stmt.no && names_opt == null && can_lose_else(hir, bound, parent, if_stmt.yes)) {
                _.leave_out(hir.stmtAt(if_stmt.yes).loc.end, hir.stmtAt(if_stmt.no).loc.end)?;
                continue;
            }
            decl_buf.clearRetainingCapacity();
            if (names := names_opt) {
                decl_buf.appendSlice("var ")?;
                let i: usize = 0;
                while (i < names.items.items.len) : (i += 1) {
                    if (i > 0) decl_buf.appendSlice(", ")?;
                    decl_buf.appendSlice(atoms.bytes(names.items.items[i]))?;
                }
            }
            const branch_node = hir.stmtAt(branch);
            const start = branch_node.start;
            const end = branch_node.loc.end;
            switch (branch_node.kind) {
                .Block => {
                    if (decl_buf.items.len > 0) {
                        let wrapped = std.array_list.Managed(u8).init(_.allocator);
                        defer wrapped.deinit();
                        wrapped.appendSlice(" ")?;
                        wrapped.appendSlice(decl_buf.items)?;
                        wrapped.appendSlice("; ")?;
                        _.replace(start + 1, start + 1, wrapped.items)?;
                    }
                    _.leave_out(start + 1, end - 1)?;
                }
                else => {
                    if (byte_at(hir, end - 1) == ';') { _.replace(start, start, decl_buf.items)?; _.leave_out(start, end - 1)?; }
                }
            }
        }
    }
    fn find_names_declared_in_branches(hir: auto, bound: auto, decisions: auto): std.AutoHashMap(StmtId, AtomVec)! {
        let declared = std.AutoHashMap(StmtId, AtomVec).init(_.allocator);
        errdefer deinit_branch_map(&declared);
        let patterns = std.array_list.Managed(PatId).init(_.allocator);
        defer patterns.deinit();
        for (statement of decisions.dead_stmts()) {
            const declarations = switch (hir.stmtAt(statement).kind) {
                .Var d => d,
                else => continue,
            };
            patterns.clearRetainingCapacity();
            let idx: u32 = 0;
            while (idx < declarations.len) : (idx += 1) {
                const decl = hir.varDeclAt(declarations.at(idx));
                if (decl.kind == .Var) patterns.append(decl.pat)?;
            }
            if (patterns.items.len == 0) continue;
            const branch = find_branch_around(hir, bound, decisions, statement) ?? continue;
            const entry = declared.getOrPut(branch)?;
            if (!entry.found_existing) entry.value_ptr.* = AtomVec.init(_.allocator);
            reverse_pat_slice(patterns.items);
            while (patterns.items.len > 0) {
                const pat = patterns.pop().?;
                switch (hir.patAt(pat).kind) {
                    .Ident name => entry.value_ptr.appendUnique(name)?,
                    .Missing => {}
                    .Object properties => {
                        let p_idx = properties.len;
                        while (p_idx > 0) {
                            p_idx -= 1;
                            patterns.append(hir.bindingPropAt(properties.at(p_idx)).value)?;
                        }
                    }
                    .Array elements => {
                        let e_idx = elements.len;
                        while (e_idx > 0) {
                            e_idx -= 1;
                            patterns.append(hir.arrayPatElemAt(elements.at(e_idx)).pat)?;
                        }
                    }
                }
            }
        }
        for (hoisted of bound.runtime.annex_b_functions()) {
            switch (bound.fns[hoisted.function].owner) {
                .Stmt statement => {
                    if (!decisions.is_dead_stmt(statement)) continue;
                    const branch = find_branch_around(hir, bound, decisions, statement) ?? continue;
                    const name = bound.symbol(hoisted.var_symbol).name;
                    const entry = declared.getOrPut(branch)?;
                    if (!entry.found_existing) entry.value_ptr.* = AtomVec.init(_.allocator);
                    entry.value_ptr.appendUnique(name)?;
                }
                else => {}
            }
        }
        return declared;
    }
    fn find_operators_printed_as_one_operand(*_, hir: auto, bound: auto, decisions: auto, out_folded: *std.array_list.Managed(ExprId))! {
        let candidates = std.array_list.Managed(ExprId).init(_.allocator);
        defer candidates.deinit();
        for (operand of decisions.dead_exprs()) {
            switch (bound.parent_of_expr(operand)) {
                .Expr expression => { if (!decisions.is_dead_expr(expression)) candidates.append(expression)?; }
                else => {}
            }
        }
        for (expression of decisions.operators_that_go_on_to_the_right()) if (!decisions.is_dead_expr(expression)) candidates.append(expression)?;
        sort_u32(candidates.items);
        let prev: ExprId? = null;
        for (expression of candidates.items) {
            if (p := prev) if (p == expression) continue;
            prev = expression;
            const printed = decisions.find_operand_alone_in_bun_run(hir, expression) ?? continue;
            let is_left_of_binary = false;
            switch (hir.exprAt(expression).kind) {
                .Binary bin => is_left_of_binary = (bin.left == printed),
                else => {}
            }
            if (!is_left_of_binary) _.kept_alone.put(expression, printed)?;
            out_folded.append(expression)?;
        }
    }
    fn find_operand_kept(expression: ExprId): ExprId? { return _.kept_alone.get(expression); }
    fn add_operator_printed_as_one_operand(*_, hir: auto, bound: auto, decisions: auto, expression: ExprId)! {
        const kept_opt = _.find_operand_kept(expression);
        if (kept_opt == null) {
            switch (hir.exprAt(expression).kind) {
                .Binary bin => {
                    _.leave_out_last_operand(
                        hir,
                        hir.end_of_expr(bin.left),
                        hir.end_of_expr(bin.right),
                    )?;
                }
                else => {}
            }
            return;
        }
        const kept = kept_opt.?;
        const in_front: []const u8 = if (_.opened.contains(expression))
            "("
        else if (_.would_be_reference(hir, bound, expression, kept))
            "0, "
        else
            "";
        const start = hir.start_inside_parentheses(expression);
        _.keep_apart_from_keyword(hir, start)?;
        _.replace(start, hir.start_of(kept), in_front)?;
        _.leave_out_last_operand(hir, hir.end_of_expr(kept), hir.exprAt(expression).end)?;
        let loop_ops = _.find_operators_that_would_end_head_of_loop(hir, bound, decisions, expression, kept)?;
        defer loop_ops.deinit();
        for (operator of loop_ops.items) {
            const op_start = hir.start_of(operator);
            const op_end = hir.end_of_expr(operator);
            _.replace(op_start, op_start, "(")?;
            _.replace(op_end, op_end, ")")?;
        }
    }
    fn add_parentheses_at_heads(*_, hir: auto, bound: auto, decisions: auto, atoms: auto, folded: []const ExprId)! {
        let passed = std.AutoHashMap(ExprId, void).init(_.allocator);
        defer passed.deinit();
        let heads = std.array_list.Managed(HeadEntry).init(_.allocator);
        defer heads.deinit();
        for (expression of folded) if (found := _.find_head_that_starts_with(hir, bound, expression, &passed)?) heads.append(found)?;
        for (entry of decisions.decided()) {
            const is_defined = switch (entry.decision) {
                .Data => true,
                .Constant c => switch (c) {
                    .String => true,
                    .Number num => num < 0.0,
                    .Undefined => _.may_hide_undefined,
                    else => false,
                },
                else => false,
            };
            if (is_defined) if (found := _.find_head_that_starts_with(hir, bound, entry.expr, &passed)?) heads.append(found)?;
        }
        for (entry of _.values_first_in_text) if (found := _.find_head_that_starts_with(hir, bound, entry.expr, &passed)?) heads.append(found)?;
        for (item of heads.items) _.add_parentheses_at_head(hir, decisions, item.head, item.head_of)?;
        for (item of heads.items) if (item.head_of == .Statement) _.end_statement_in_front(hir, bound, decisions, atoms, item.head)?;
    }
    fn end_statement_in_front(*_, hir: auto, bound: auto, decisions: auto, atoms: auto, head: ExprId)! {
        let statement: StmtId = 0;
        switch (bound.parent_of_expr(head)) {
            .Stmt s => statement = s,
            else => { return; }
        }
        const statements = find_statements_around(hir, bound, statement) ?? return;
        const first_b = _.find_first_byte(hir, decisions, atoms, head)? ?? return;
        if (first_b != '(' && first_b != '[' && first_b != '`'
            && first_b != '+' && first_b != '-' && first_b != '/')
        {
            return;
        }
        let prev_stmt: StmtId? = null;
        for (it of hir.ids(statements)) {
            if (it == statement) break;
            if (!hir.is_erased_statement(it)) prev_stmt = it;
        }
        if (in_front := prev_stmt) {
            if (!is_ended(hir, in_front)) { const start = hir.start_of(head); _.replace(start, start, ";")?; }
        }
    }
    fn end_prologues(*_, hir: auto, decisions: auto, atoms: auto)! {
        for (function of hir.fns) {
            const statements = switch (function.body) {
                .Block stmts => stmts,
                else => continue,
            };
            let behind_prologue: StmtId? = null;
            for (it of hir.ids(statements)) {
                if (!hir.is_erased_statement(it) && hir.stmtAt(it).kind != .Directive) { behind_prologue = it; break; }
            }
            if (behind_prologue == null) continue;
            const head = switch (hir.stmtAt(behind_prologue.?).kind) {
                .Expr e => e,
                else => continue,
            };
            const first_b = _.find_first_byte(hir, decisions, atoms, head)?;
            if (first_b == '"' || first_b == '\'') {
                const directives = hir.directives(statements);
                let prev_ended = true;
                if (directives.len > 0) prev_ended = is_ended(hir, directives[directives.len - 1].stmt);
                const start = hir.start_of(head);
                if (prev_ended) { _.replace(start, start, ";")?; } else { _.replace(start, start, ";;")?; }
            }
        }
    }
    fn find_first_byte(hir: auto, decisions: auto, atoms: auto, initial: ExprId): (u8?)! {
        let first = initial;
        while (true) {
            if (hir.is_parenthesized(first) || _.opened.contains(first)) return '(';
            if (kept := _.find_operand_kept(first)) { first = kept; continue; }
            if (b := binary_search_first_byte(_.values_first_in_text, first)) return b;
            const kind = hir.exprAt(first).kind;
            const is_printable = (kind == .Ident || kind == .Dot
                || (kind == .Call && decisions.is_constant_in_bun_run(hir, first)));
            if (is_printable) {
                let printed = std.array_list.Managed(u8).init(_.allocator);
                defer printed.deinit();
                if (_.print_decision(atoms, decisions.decision(first), &printed)?) {
                    if (printed.items.len > 0) {
                        const ch = printed.items[0];
                        return if (ch == '{') '(' else ch;
                    }
                    return null;
                }
            }
            if (operand := find_first_operand(hir, first)) { first = operand; continue; }
            return byte_at(hir, hir.start_inside_parentheses(first));
        }
    }
    fn find_head_that_starts_with(hir: auto, bound: auto, initial: ExprId, passed: *std.AutoHashMap(ExprId, void)): (HeadEntry?)! {
        let first = initial;
        while (!hir.is_parenthesized(first)) {
            if (passed.contains(first)) return null;
            passed.put(first, undefined)?;
            switch (bound.parent_of_expr(first)) {
                .Expr parent => {
                    const first_of_parent = _.find_operand_kept(parent)
                        ?? find_first_operand(hir, parent);
                    if (first_of_parent == null || first_of_parent.? != first) return null;
                    first = parent;
                }
                .Stmt statement => {
                    const is_whole = (hir.stmtAt(statement).kind == .Expr);
                    if (is_whole && !is_head_of_loop(hir, bound, statement)) {
                        return HeadEntry{ head: first, head_of: .Statement };
                    }
                    return null;
                }
                .FnBody function => {
                    switch (hir.fnAt(function).body) {
                        .Expr body => {
                            if (body == first) {
                                return HeadEntry{ head: first, head_of: .ArrowBody };
                            }
                        }
                        else => {}
                    }
                    return null;
                }
                else => return null,
            }
        }
        return null;
    }
    fn add_parentheses_at_head(*_, hir: auto, decisions: auto, initial: ExprId, head_of: HeadOf)! {
        let first = initial;
        let folded: ExprId? = null;
        let assignment: ExprId? = null;
        let asserted: ExprId? = null;
        while (!hir.is_parenthesized(first)) {
            if (kept := _.find_operand_kept(first)) {
                folded = first;
                assignment = null;
                first = kept;
                continue;
            }
            switch (decisions.decision(first)) {
                .Data => { _.defined_at_heads.put(first, undefined)?; return; }
                else => {}
            }
            const needs_parens = switch (hir.exprAt(first).kind) {
                .Object => true,
                .Fn func_id => head_of == .Statement && hir.fnAt(func_id).kind != .Arrow,
                .Class => head_of == .Statement,
                else => false,
            };
            if (needs_parens) {
                if (folded_id := folded) {
                    if (asserted != null && asserted.? == first) { _.opened.put(first, undefined)?; return; }
                    const target = assignment ?? first;
                    const end = hir.exprAt(target).end;
                    _.opened.put(folded_id, undefined)?;
                    _.replace(end, end, ")")?;
                    return;
                }
            }
            asserted = null;
            if (op := hir.type_assertion_operand(first)) if (hir.exprAt(op).end == hir.exprAt(first).end) asserted = op;
            assignment = switch (hir.exprAt(first).kind) {
                .Assign => first,
                else => null,
            };
            if (operand := find_first_operand(hir, first)) { first = operand; } else { return; }
        }
    }
    fn would_be_reference(hir: auto, bound: auto, initial_expr: ExprId, initial_kept: ExprId): bool {
        let expression = initial_expr;
        while (true) {
            switch (bound.parent_of_expr(expression)) {
                .Expr parent => {
                    if (op := hir.type_assertion_operand(parent)) {
                        if (op == expression) { expression = parent; continue; }
                    }
                    break;
                }
                else => break,
            }
        }
        const parent = switch (bound.parent_of_expr(expression)) {
            .Expr p => p,
            else => return false,
        };
        const user = hir.exprAt(parent).kind;
        const is_callee = switch (user) {
            .Call call => hir.callAt(call).callee == expression,
            .TaggedTemplate call => hir.callAt(call).callee == expression,
            else => false,
        };
        let kept = initial_kept;
        while (true) {
            if (next := _.find_operand_kept(kept)) { kept = next; continue; }
            if (next := hir.type_assertion_operand(kept)) { kept = next; continue; }
            break;
        }
        switch (hir.exprAt(kept).kind) {
            .Dot, .Index => {
                switch (user) {
                    .Unary u => return u.op == .Delete,
                    else => return is_callee,
                }
            }
            .Ident name => {
                switch (user) {
                    .Call => return is_callee && name == _.known_eval,
                    .Unary u => { if (u.op == .Delete) return true; return u.op == .Typeof && bound.binding(kept) == .Free; }
                    else => return false,
                }
            }
            else => return false,
        }
    }
    fn find_operators_that_would_end_head_of_loop(hir: auto, bound: auto, decisions: auto, expression: ExprId, kept: ExprId): std.array_list.Managed(ExprId)! {
        let found = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer found.deinit();
        if (hir.exprAt(expression).kind != .Cond) return found;
        let operands = std.array_list.Managed(ExprId).init(_.allocator);
        defer operands.deinit();
        operands.append(kept)?;
        while (operands.items.len > 0) {
            const operand = operands.pop().?;
            if (hir.is_parenthesized(operand)) continue;
            switch (hir.exprAt(operand).kind) {
                .Binary bin => {
                    if (bin.op == .In) {
                        found.append(operand)?;
                    } else if (alone := decisions.find_operand_alone_in_bun_run(hir, operand)) {
                        operands.append(alone)?;
                    } else {
                        operands.append(bin.left)?;
                        operands.append(bin.right)?;
                    }
                }
                .Cond cond => {
                    if (!_.kept_alone.contains(operand)) {
                        operands.append(cond.test_expr)?;
                        operands.append(hir.branches(cond.branches).no)?;
                    }
                }
                .Assign assign => operands.append(assign.value)?,
                .Unary u => operands.append(u.operand)?,
                .Await op => operands.append(op)?,
                .Spread op => operands.append(op)?,
                .Yield y => { if (val := y.value.some()) operands.append(val)?; }
                .Fn func_id => {
                    switch (hir.fnAt(func_id).body) {
                        .Expr body => operands.append(body)?,
                        else => {}
                    }
                }
                else => { if (op := hir.type_assertion_operand(operand)) operands.append(op)?; }
            }
        }
        if (found.items.len > 0 && !_.stands_open_in_head_of_loop(hir, bound, expression)) found.clearRetainingCapacity();
        return found;
    }
    fn stands_open_in_head_of_loop(hir: auto, bound: auto, initial: ExprId): bool {
        let expression = initial;
        while (!hir.is_parenthesized(expression)) {
            let parent: ExprId = 0;
            switch (bound.parent_of_expr(expression)) {
                .Expr p => parent = p,
                .FnBody func_id => {
                    switch (bound.fns[func_id].owner) {
                        .Expr arrow => parent = arrow,
                        else => return false,
                    }
                }
                .VarInit decl_id => return is_head_of_loop(hir, bound, bound.var_stmt[decl_id]),
                .Stmt stmt => return is_head_of_loop(hir, bound, stmt),
                else => return false,
            }
            const is_open = switch (hir.exprAt(parent).kind) {
                .Binary, .Unary, .Await, .Yield, .Fn => true,
                .Assign assign => assign.value == expression,
                .Cond cond => hir.branches(cond.branches).yes != expression
                    || _.kept_alone.contains(parent),
                else => blk: {
                    if (op := hir.type_assertion_operand(parent)) break :blk op == expression;
                    break :blk false;
                },
            };
            if (!is_open) return false;
            expression = parent;
        }
        return false;
    }
    fn add_defined_names(*_, hir: auto, bound: auto, decisions: auto, atoms: auto)! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        defer buf.deinit();
        for (entry of decisions.decided()) {
            const expression = entry.expr;
            const decision = entry.decision;
            const is_printed = switch (hir.exprAt(expression).kind) {
                .Ident => blk: {
                    switch (bound.binding(expression)) {
                        .Symbol => {
                            const is_const = switch (decision) {
                                .Constant => true,
                                else => false,
                            };
                            break :blk !is_const || decisions.is_constant_in_bun_run(hir, expression);
                        }
                        else => break :blk true,
                    }
                },
                .Dot => true,
                .Call => decisions.is_constant_in_bun_run(hir, expression),
                else => false,
            };
            if (!is_printed) continue;
            let is_shorthand = false;
            switch (bound.parent_of_expr(expression)) {
                .Prop property => is_shorthand = (hir.propAt(property).kind == .Shorthand),
                else => {}
            }
            if (!is_shorthand) {
                _.add_defined(hir, bound, atoms, expression, decision)?;
            } else {
                buf.clearRetainingCapacity();
                buf.appendSlice(": ")?;
                const start_len = buf.items.len;
                if (_.print_decision(atoms, decision, &buf)?) {
                    const end = hir.exprAt(expression).end;
                    if (buf.items.len >= start_len) _.replace(end, end, buf.items)?;
                }
            }
        }
    }
    fn add_defined(*_, hir: auto, bound: auto, atoms: auto, initial_expr: ExprId, initial_decision: auto)! {
        let expression = initial_expr;
        let decision = initial_decision;
        while (true) {
            const constant = switch (decision) {
                .Constant c => c,
                else => break,
            };
            const parent = switch (bound.parent_of_expr(expression)) {
                .Expr p => p,
                else => break,
            };
            const is_not = switch (hir.exprAt(parent).kind) {
                .Unary u => u.op == .Not,
                else => false,
            };
            if (!is_not) break;
            const truthy = is_truthy(atoms, constant) ?? break;
            expression = parent;
            decision = .{ .Constant = .{ .Boolean = !truthy } };
        }
        const start = hir.start_inside_parentheses(expression);
        const end = hir.exprAt(expression).end;
        let printed = std.array_list.Managed(u8).init(_.allocator);
        defer printed.deinit();
        if (!_.print_decision(atoms, decision, &printed)?) return;
        const s_idx: usize = @intCast(start);
        const e_idx: usize = @intCast(end);
        if (s_idx > e_idx || e_idx > hir.text.len) return;
        const written = hir.text[s_idx..e_idx];
        if (std.mem.eql(u8, written, printed.items)) return;
        const in_front = byte_at(hir, start -% 1);
        const behind = byte_at(hir, hir.exprAt(skip_type_assertions_around(hir, bound, expression)).end);
        let final_buf = std.array_list.Managed(u8).init(_.allocator);
        defer final_buf.deinit();
        if (_.needs_parentheses(hir, bound, expression, printed.items)) {
            final_buf.append('(')?;
            final_buf.appendSlice(printed.items)?;
            final_buf.append(')')?;
        } else {
            if (printed.items.len > 0 && printed.items[0] == '-' && in_front == '-') final_buf.append(' ')?;
            final_buf.appendSlice(printed.items)?;
            if (all_ascii_digits(printed.items) && behind == '.') final_buf.append(' ')?;
        }
        if (b := behind) {
            if (b >= 'a' && b <= 'z') {
                const last = if (final_buf.items.len > 0) final_buf.items[final_buf.items.len - 1] else 0;
                if (last != '"' && last != ')' && last != ']' && last != '}') {
                    final_buf.append(' ')?;
                }
            }
        }
        _.keep_apart_from_keyword(hir, start)?;
        _.replace(start, end, final_buf.items)?;
    }
    fn needs_parentheses(hir: auto, bound: auto, expression: ExprId, printed: []const u8): bool {
        const asserted = skip_type_assertions_around(hir, bound, expression);
        if (hir.is_parenthesized(asserted) || printed.len == 0) return false;
        const first_b = printed[0];
        if (first_b == '{') {
            return _.defined_at_heads.contains(expression);
        }
        if (first_b == '-') {
            switch (bound.parent_of_expr(asserted)) {
                .Expr parent => {
                    switch (hir.exprAt(parent).kind) {
                        .Dot d => return d.obj == asserted,
                        .Index i => return i.obj == asserted,
                        .Binary bin => return bin.op == .Pow && bin.left == asserted,
                        else => return false,
                    }
                }
                else => return false,
            }
        }
        return false;
    }
    fn print_decision(atoms: auto, decision: auto, out: *std.array_list.Managed(u8)): bool! {
        switch (decision) {
            .Constant constant => return _.print_data(atoms, constant.to_data_value(), out),
            .Data data => return _.print_data(atoms, data, out),
            .GlobalPath path => {
                let i: usize = 0;
                while (i < path.len) : (i += 1) {
                    if (i > 0) out.append('.')?;
                    out.appendSlice(atoms.bytes(path[i]))?;
                }
                return true;
            }
            .Unknown, .DeferredData => return false,
        }
    }
    fn print_data(atoms: auto, data: auto, out: *std.array_list.Managed(u8)): bool! {
        switch (data) {
            .Undefined => {
                if (_.may_hide_undefined) { out.appendSlice("(void 0)")?; } else { out.appendSlice("undefined")?; }
                return true;
            }
            .Null => { out.appendSlice("null")?; return true; }
            .Boolean val => { out.appendSlice(if (val) "true" else "false")?; return true; }
            .Number number => {
                const abs_val = @abs(number);
                const in_range = (abs_val >= 1.0e-6 && abs_val < 1.0e15);
                const is_pos_zero = (number == 0.0 && !std.math.signbit(number));
                if (!in_range && !is_pos_zero) return false;
                let num_buf: [64]u8 = undefined;
                const formatted = std.fmt.bufPrint(&num_buf, "{d}", .{number}) catch return false;
                out.appendSlice(formatted)?;
                return true;
            }
            .BigInt, .Temporal => return false,
            .String text => return print_string(atoms.bytes(text), true, out),
            .Array elements => {
                out.append('[')?;
                let i: usize = 0;
                while (i < elements.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    if (!_.print_data(atoms, elements[i], out)?) return false;
                }
                out.append(']')?;
                return true;
            }
            .Object properties => {
                if (properties.len == 0) {
                    out.appendSlice("{}")?;
                    return true;
                }
                out.appendSlice("{ ")?;
                let i: usize = 0;
                while (i < properties.len) : (i += 1) {
                    if (i > 0) out.appendSlice(", ")?;
                    const key = atoms.bytes(properties[i].key);
                    if (is_plain_identifier(key)) {
                        out.appendSlice(key)?;
                    } else if (!print_string(key, false, out)?) {
                        return false;
                    }
                    out.appendSlice(": ")?;
                    if (!_.print_data(atoms, properties[i].value, out)?) return false;
                }
                out.appendSlice(" }")?;
                return true;
            }
        }
    }
}

fn byte_at(hir: auto, offset: u32): u8? {
    const idx: usize = @intCast(offset);
    if (idx < hir.text.len) return hir.text[idx];
    return null;
}

fn deinit_branch_map(map: *std.AutoHashMap(StmtId, AtomVec)) {
    let it = map.valueIterator();
    while (val := it.next()) val.~init();
    map.deinit();
}

fn reverse_pat_slice(slice: []PatId) {
    if (slice.len < 2) return;
    let l: usize = 0;
    let r: usize = slice.len - 1;
    while (l < r) {
        const tmp = slice[l];
        slice[l] = slice[r];
        slice[r] = tmp;
        l += 1;
        r -= 1;
    }
}

fn sort_u32(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && cur < items[j - 1]) : (j -= 1) items[j] = items[j - 1];
        items[j] = cur;
    }
}

fn binary_search_first_byte(entries: []const FirstByteEntry, target: ExprId): u8? {
    let low: usize = 0;
    let high: usize = entries.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = entries[mid].expr;
        if (cur == target) return entries[mid].first;
        if (cur < target) { low = mid + 1; } else { high = mid; }
    }
    return null;
}

fn find_branch_around(hir: auto, bound: auto, decisions: auto, initial: StmtId): StmtId? {
    let statement = initial;
    while (true) {
        switch (bound.parent_of_stmt(statement)) {
            .Stmt parent => {
                if (!decisions.is_dead_stmt(parent)) { if (hir.stmtAt(parent).kind == .If) return statement; return null; }
                statement = parent;
            }
            else => return null,
        }
    }
}

fn can_lose_else(hir: auto, bound: auto, initial: StmtId, yes: StmtId): bool {
    let statement = initial;
    while (true) {
        switch (bound.parent_of_stmt(statement)) {
            .Stmt parent => {
                switch (hir.stmtAt(parent).kind) {
                    .If info => {
                        if (info.no == statement) { statement = parent; continue; }
                        break;
                    }
                    else => break,
                }
            }
            else => break,
        }
    }
    return is_ended(hir, yes) && find_statements_around(hir, bound, statement) != null;
}

fn is_ended(hir: auto, initial: StmtId): bool {
    let statement = initial;
    while (true) {
        switch (hir.stmtAt(statement).kind) {
            .If info => statement = info.no.some() ?? info.yes,
            .For info => statement = info.body,
            .ForIn info => statement = info.body,
            .ForOf info => statement = info.body,
            .While info => statement = info.body,
            .Labeled info => statement = info.body,
            .With info => statement = info.body,
            .Block, .Fn, .Class, .Switch, .Try => return true,
            else => return byte_at(hir, hir.stmtAt(statement).loc.end - 1) == ';',
        }
    }
}

fn find_statements_around(hir: auto, bound: auto, statement: StmtId): StmtIdList? {
    switch (bound.parent_of_stmt(statement)) {
        .Stmt parent => {
            switch (hir.stmtAt(parent).kind) {
                .Block statements => return statements,
                .Switch sw => {
                    let idx: u32 = 0;
                    while (idx < sw.cases.len) : (idx += 1) {
                        const body = hir.caseAt(sw.cases.at(idx)).body;
                        for (it of hir.ids(body)) if (it == statement) return body;
                    }
                    return null;
                }
                else => return null,
            }
        }
        .FnBody function => {
            switch (hir.fnAt(function).body) {
                .Block statements => return statements,
                else => return null,
            }
        }
        .File => return hir.body,
        else => return null,
    }
}

fn is_head_of_loop(hir: auto, bound: auto, statement: StmtId): bool {
    switch (bound.parent_of_stmt(statement)) {
        .Stmt parent => {
            switch (hir.stmtAt(parent).kind) {
                .For info => return info.init == statement,
                else => return false,
            }
        }
        else => return false,
    }
}

fn skip_type_assertions_around(hir: auto, bound: auto, initial: ExprId): ExprId {
    let expression = initial;
    while (!hir.is_parenthesized(expression)) {
        switch (bound.parent_of_expr(expression)) {
            .Expr parent => {
                if (op := hir.type_assertion_operand(parent)) {
                    if (op == expression) { expression = parent; continue; }
                }
                break;
            }
            else => break,
        }
    }
    return expression;
}

fn is_truthy(atoms: auto, constant: auto): bool? {
    switch (constant) {
        .Undefined, .Null => return false,
        .Boolean value => return value,
        .Number number => return number != 0.0 && !std.math.isNan(number),
        .String text => return atoms.bytes(text).len > 0,
        .BigInt => return null,
    }
}

fn all_ascii_digits(bytes: []const u8): bool {
    for (b of bytes) if (b < '0' || b > '9') return false;
    return true;
}

pub fn find_first_operand(hir: auto, expression: ExprId): ExprId? {
    switch (hir.exprAt(expression).kind) {
        .Dot d => return d.obj,
        .Index i => return i.obj,
        .Binary bin => return bin.left,
        .Assign assign => return assign.target,
        .Cond cond => return cond.test_expr,
        .Unary u => { if (u.op == .PostInc || u.op == .PostDec) return u.operand; return null; }
        .As a => return a.expr,
        .Satisfies s => return s.expr,
        .Instantiation inst => return inst.expr,
        .AsConst first => return first,
        .NonNull first => return first,
        .Call call => return hir.callAt(call).callee,
        .TaggedTemplate call => return hir.callAt(call).callee,
        else => return null,
    }
}

fn is_ident_start(byte: u8): bool { return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_' || byte == '$'; }

pub fn is_plain_identifier(name: []const u8): bool {
    if (name.len == 0 || !is_ident_start(name[0])) return false;
    for (b of name[1..]) if (!is_ident_start(b) && !(b >= '0' && b <= '9')) return false;
    return true;
}

pub fn print_string(text: []const u8, allows_backtick: bool, printed: *std.array_list.Managed(u8)): bool! {
    if (!std.unicode.utf8ValidateSlice(text)) return false;
    let single: usize = 0;
    let double: usize = 0;
    let backtick: usize = 0;
    let idx: usize = 0;
    while (idx < text.len) : (idx += 1) {
        const b = text[idx];
        if (b == '\'') single += 1;
        if (b == '"') double += 1;
        if (b == '`') backtick += 1;
        if (b == '$' && idx + 1 < text.len && text[idx + 1] == '{') {
            backtick += 1;
        }
    }
    const min_sd = if (single < double) single else double;
    const quote: u8 = if (allows_backtick && backtick < min_sd)
        '`'
    else if (single < double)
        '\''
    else
        '"';
    printed.append(quote)?;
    let pos: usize = 0;
    while (pos < text.len) {
        const cp_len = std.unicode.utf8ByteSequenceLength(text[pos]) catch return false;
        if (pos + cp_len > text.len) return false;
        const cp = std.unicode.utf8Decode(text[pos..pos + cp_len]) catch return false;
        const next_pos = pos + cp_len;
        if (cp == '\\') {
            printed.appendSlice("\\\\")?;
        } else if (cp == '$' && quote == '`' && next_pos < text.len && text[next_pos] == '{') {
            printed.appendSlice("\\$")?;
        } else if (cp == @as(u21, quote)) {
            printed.append('\\')?;
            printed.append(quote)?;
        } else if (cp >= ' ' && cp <= '~') {
            printed.append(@intCast(cp))?;
        } else if (cp < 0xA0) {
            return false;
        } else if (cp <= 0xFF) {
            let esc_buf: [4]u8 = undefined;
            const hex = std.fmt.bufPrint(&esc_buf, "\\x{X:0>2}", .{cp}) catch return false;
            printed.appendSlice(hex)?;
        } else if (cp <= 0xFFFF) {
            let u_buf: [6]u8 = undefined;
            const hex = std.fmt.bufPrint(&u_buf, "\\u{X:0>4}", .{cp}) catch return false;
            printed.appendSlice(hex)?;
        } else {
            const adjusted = cp - 0x10000;
            const high: u16 = @intCast(0xD800 + (adjusted >> 10));
            const low: u16 = @intCast(0xDC00 + (adjusted & 0x3FF));
            let s_buf: [12]u8 = undefined;
            const hex = std.fmt.bufPrint(&s_buf, "\\u{X:0>4}\\u{X:0>4}", .{ high, low }) catch return false;
            printed.appendSlice(hex)?;
        }
        pos = next_pos;
    }
    printed.append(quote)?;
    return true;
}
