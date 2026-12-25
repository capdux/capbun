// Source: bun-v1.5.0 src/aot/lower/statement/loose_loops.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const ValueId = ir_ids.ValueId;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const PatId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const EXPR_NONE: ExprId = std.math.maxInt(u32);

pub struct ClosingCalls {
    start: ExprId,
    fail: ExprId,
    finish: ExprId,
}

pub enum LoopOpeningKind {
    Ahead,
    Begun,
    Given,
    Done,
}

pub struct LoopOpening {
    kind: LoopOpeningKind,
    value: ValueId = 0,
    static fn ahead(): LoopOpening {
        return LoopOpening{ kind: .Ahead };
    }
    static fn begun(): LoopOpening {
        return LoopOpening{ kind: .Begun };
    }
    static fn makeGiven(val: ValueId): LoopOpening {
        return LoopOpening{ kind: .Given, value: val };
    }
    static fn makeDone(val: ValueId): LoopOpening {
        return LoopOpening{ kind: .Done, value: val };
    }
    fn given(): ValueId? {
        if (_.kind == .Given) return _.value;
        return null;
    }
    fn list(): ValueId? {
        if (_.kind == .Done) return _.value;
        return null;
    }
}

pub struct LooseLoop {
    statement: StmtId,
    call: ExprId,
    iterated: ExprId,
    reads: std.array_list.Managed(ExprId),
    closing: ClosingCalls? = null,
    passed: ExprId = EXPR_NONE,
    opening: LoopOpening = LoopOpening.ahead(),
    element: ValueId? = null,
    ~init() { _.reads.deinit(); }
}

pub struct TestOfLooseLoop {
    target: ExprId,
    stepping: ExprId,
}

pub struct InitialValueItem {
    symbol: SymbolId,
    value: bool?,
}

pub struct MethodCallInfo {
    object: ExprId,
    name: Atom,
    args: std.array_list.Managed(ExprId),
    static fn init(object: ExprId, name: Atom, allocator: std.mem.Allocator): MethodCallInfo {
        return MethodCallInfo{
            object: object,
            name: name,
            args: std.array_list.Managed(ExprId).init(allocator),
        };
    }
    ~init() { _.args.deinit(); }
}

pub struct ExprSeq {
    items: std.array_list.Managed(ExprId),
    static fn init(allocator: std.mem.Allocator): ExprSeq {
        return ExprSeq{
            items: std.array_list.Managed(ExprId).init(allocator),
        };
    }
    ~init() { _.items.deinit(); }
}

pub struct AssignPair {
    target: SymbolId,
    value: ExprId,
}

pub struct LoopHelperHead {
    list: SymbolId,
    method: SymbolId,
}

pub enum LoopHelper {
    Loose,
    Closing,
}

fn read_method_call(allocator: std.mem.Allocator, file: auto, call: ExprId): (MethodCallInfo?)! {
    const hir = file.hir;
    const site_id = switch (hir.exprAt(call).kind) {
        .Call s => s,
        else => return null,
    };
    const site = hir.callAt(site_id);
    if (site.chain != .No) return null;
    const callee_is_plain_dot = switch (hir.exprAt(site.callee).kind) {
        .Dot dot => dot.chain == .No,
        else => false,
    };
    if (!callee_is_plain_dot) return null;
    const pair_opt = hir.member_key(site.callee);
    if (pair_opt == null) return null;
    const pair = pair_opt.?;
    const name: Atom = switch (pair.key) {
        .Name n => n,
        else => return null,
    };
    let info = MethodCallInfo.init(pair.object, name, allocator);
    for (arg of hir.ids(site.args)) { info.args.append(arg)?; }
    return move info;
}

pub fn is_name_of(file: auto, name: ExprId, symbol: SymbolId): bool {
    if (found := file.symbol_named_by(name)) { return found == symbol; }
    return false;
}

fn only_statement(file: auto, statement: StmtId): StmtId {
    switch (file.hir.stmtAt(statement).kind) {
        .Block statements => {
            if (statements.len == 1) { return file.hir.id_at(statements, 0); }
            return statement;
        }
        else => return statement,
    }
}

fn read_sequence_slice(allocator: std.mem.Allocator, file: auto, stmt_ids: []const StmtId): (ExprSeq?)! {
    const hir = file.hir;
    let found = ExprSeq.init(allocator);
    let parts = ExprSeq.init(allocator);
    const count = stmt_ids.len;
    let place: usize = 0;
    for (statement of stmt_ids) {
        let expression: ExprId = undefined;
        switch (hir.stmtAt(statement).kind) {
            .Expr expr => { expression = expr; }
            .Return returned => {
                if (place + 1 == count && returned != EXPR_NONE) {
                    expression = returned;
                } else { return null; }
            }
            else => return null,
        }
        parts.items.clearRetainingCapacity();
        let rest = expression;
        while (true) {
            switch (hir.exprAt(rest).kind) {
                .Binary bin => {
                    if (bin.op == .Comma) {
                        parts.items.append(bin.right)?;
                        rest = bin.left;
                        continue;
                    }
                    break;
                }
                else => break,
            }
        }
        parts.items.append(rest)?;
        let idx: usize = parts.items.items.len;
        while (idx > 0) {
            idx -= 1;
            found.items.append(parts.items.items[idx])?;
        }
        place += 1;
    }
    return move found;
}

fn read_assignment(file: auto, expression: ExprId): AssignPair? {
    switch (file.hir.exprAt(expression).kind) {
        .Assign assign => {
            if (assign.op != null) return null;
            if (sym := file.symbol_named_by(assign.target)) {
                return AssignPair{ target: sym, value: assign.value };
            }
            return null;
        }
        else => return null,
    }
}

fn is_true(file: auto, expression: ExprId, mods: auto): bool {
    if (c := mods.find_constant(file, expression)) {
        return switch (c) {
            .Boolean b => b,
            else => false,
        };
    }
    return false;
}

fn read_head_of_loop_helper(file: auto, function: FnId, mods: auto): LoopHelperHead? {
    const hir = file.hir;
    const bound = file.bound;
    const node = hir.fnAt(function);
    const statements = switch (node.body) {
        .Block stmts => stmts,
        else => return null,
    };
    const is_fn_kind = node.kind == .Decl || node.kind == .Expr;
    if (!is_fn_kind || node.is_async_or_generator()) { return null; }
    if (node.params.len == 0) return null;
    for (param_id of node.params) {
        const param = hir.paramAt(param_id);
        if (param.default != null || param.is_rest() || !hir.patIsIdent(param.pat)) { return null; }
    }
    const first_param = hir.paramAt(node.params[0]);
    const list: SymbolId = switch (bound.initialized_binding(first_param.pat)) {
        .Symbol sym => sym,
        else => return null,
    };
    const stmt_ids = hir.ids(statements);
    if (stmt_ids.len == 0) return null;
    const declarations = switch (hir.stmtAt(stmt_ids[0]).kind) {
        .Var decls => decls,
        else => return null,
    };
    if (declarations.len != 1) return null;
    const declaration = hir.varDeclAt(declarations[0]);
    const method: SymbolId = switch (bound.initialized_binding(declaration.pat)) {
        .Symbol sym => sym,
        else => return null,
    };
    const init_expr = declaration.init_some();
    if (init_expr == null) return null;
    const or_left: ExprId = switch (hir.exprAt(init_expr.?).kind) {
        .Binary bin => if (bin.op == .Or) bin.left else return null,
        else => return null,
    };
    const and_bin = switch (hir.exprAt(or_left).kind) {
        .Binary bin => if (bin.op == .And) bin else return null,
        else => return null,
    };
    const guard_bin = switch (hir.exprAt(and_bin.left).kind) {
        .Binary bin => if (bin.op == .NotEq || bin.op == .NotEqEq) bin else return null,
        else => return null,
    };
    const asks_for_symbol = is_typeof_symbol_check(file, guard_bin.left, guard_bin.right, mods)
        || is_typeof_symbol_check(file, guard_bin.right, guard_bin.left, mods);
    if (!asks_for_symbol) return null;
    const index_expr = switch (hir.exprAt(and_bin.right).kind) {
        .Index idx => if (idx.chain == .No) idx else return null,
        else => return null,
    };
    const iterator_key = file.symbol_key(mods.well_known_iterator());
    const locked_key = file.find_locked_symbol_key(index_expr.index);
    if (is_name_of(file, index_expr.obj, list) && locked_key != null && locked_key.? == iterator_key) {
        return LoopHelperHead{ list: list, method: method };
    }
    return null;
}

fn is_typeof_symbol_check(file: auto, text: ExprId, asked: ExprId, mods: auto): bool {
    const hir = file.hir;
    const is_undef_str = switch (hir.exprAt(text).kind) {
        .String s => s == mods.known.@"undefined",
        else => false,
    };
    if (!is_undef_str) return false;
    return switch (hir.exprAt(asked).kind) {
        .Unary un => un.op == .Typeof && is_free_name(file, un.operand, "Symbol"),
        else => false,
    };
}

fn is_free_name(file: auto, name: ExprId, spelling: []const u8): bool {
    const atoms = file.queries.files().atoms;
    const is_spelling = switch (file.hir.exprAt(name).kind) {
        .Ident atom => std.mem.eql(u8, atoms.bytes(atom), spelling),
        else => false,
    };
    return is_spelling && file.bound.binding_is_free(name);
}

fn is_rest_of_loop_helper(allocator: std.mem.Allocator, file: auto, statements: []const StmtId, list: SymbolId): bool! {
    const hir = file.hir;
    let fallback_opt: StmtId? = null;
    let thrown: StmtId = 0;
    if (statements.len == 1) {
        thrown = statements[0];
    } else if (statements.len == 2) {
        fallback_opt = statements[0];
        thrown = statements[1];
    } else { return false; }
    const throws_type_error = switch (hir.stmtAt(thrown).kind) {
        .Throw err_expr => switch (hir.exprAt(err_expr).kind) {
            .New site_id => is_free_name(file, hir.callAt(site_id).callee, "TypeError"),
            else => false,
        },
        else => false,
    };
    if (!throws_type_error) return false;
    if (fallback := fallback_opt) {
        const if_stmt = switch (hir.stmtAt(fallback).kind) {
            .If s => s,
            else => return false,
        };
        if (if_stmt.no != null) return false;
        let first = if_stmt.test_expr;
        while (true) {
            switch (hir.exprAt(first).kind) {
                .Binary bin => {
                    if (bin.op == .Or) {
                        first = bin.left;
                        continue;
                    }
                    break;
                }
                else => break,
            }
        }
        let call_opt = read_method_call(allocator, file, first)?;
        if (call_opt == null) return false;
        let call_info = move call_opt.?;
        const atoms = file.queries.files().atoms;
        return std.mem.eql(u8, atoms.bytes(call_info.name), "isArray")
            && is_free_name(file, call_info.object, "Array")
            && call_info.args.items.len == 1
            && is_name_of(file, call_info.args.items[0], list);
    }
    return true;
}

fn is_loose_iteration_helper(allocator: std.mem.Allocator, file: auto, function: FnId, mods: auto): bool! {
    const head_opt = read_head_of_loop_helper(file, function, mods);
    if (head_opt == null) return false;
    const head = head_opt.?;
    const hir = file.hir;
    const statements = switch (hir.fnAt(function).body) {
        .Block stmts => stmts,
        else => return false,
    };
    const stmt_ids = hir.ids(statements);
    if (stmt_ids.len < 2) return false;
    const second = stmt_ids[1];
    const if_stmt = switch (hir.stmtAt(second).kind) {
        .If s => s,
        else => return false,
    };
    if (!is_rest_of_loop_helper(allocator, file, stmt_ids[2..], head.list)?) { return false; }
    const returned: ExprId = switch (hir.stmtAt(only_statement(file, if_stmt.yes)).kind) {
        .Return ret => ret,
        else => return false,
    };
    if (!is_name_of(file, if_stmt.test_expr, head.method) || if_stmt.no != null || returned == EXPR_NONE) { return false; }
    let bind_opt = read_method_call(allocator, file, returned)?;
    if (bind_opt == null) return false;
    let bind_call = move bind_opt.?;
    if (bind_call.name != mods.known.bind || bind_call.args.items.len != 1) { return false; }
    const assignment: ExprId = switch (hir.exprAt(bind_call.object).kind) {
        .Dot dot => if (dot.name == mods.known.next && dot.chain == .No) dot.obj else return false,
        else => return false,
    };
    const assign_opt = read_assignment(file, assignment);
    if (assign_opt == null) return false;
    const assign = assign_opt.?;
    return assign.target == head.method
        && is_name_of(file, bind_call.args.items[0], head.method)
        && calls_iterator_method(allocator, file, assign.value, head.method, head.list, mods)?;
}

fn calls_iterator_method(allocator: std.mem.Allocator, file: auto, call: ExprId, method: SymbolId, list: SymbolId, mods: auto): bool! {
    let call_opt = read_method_call(allocator, file, call)?;
    if (call_opt == null) return false;
    let call_info = move call_opt.?;
    return call_info.name == mods.known.call
        && is_name_of(file, call_info.object, method)
        && call_info.args.items.len == 1
        && is_name_of(file, call_info.args.items[0], list);
}

fn is_closing_iteration_helper(allocator: std.mem.Allocator, file: auto, function: FnId, mods: auto): bool! {
    const head_opt = read_head_of_loop_helper(file, function, mods);
    if (head_opt == null) return false;
    const list = head_opt.?.list;
    const iterator = head_opt.?.method;
    const hir = file.hir;
    const statements = switch (hir.fnAt(function).body) {
        .Block stmts => stmts,
        else => return false,
    };
    const stmt_ids = hir.ids(statements);
    if (stmt_ids.len < 2) return false;
    const second = stmt_ids[1];
    const is_missing = switch (hir.stmtAt(second).kind) {
        .If if_stmt => blk: {
            if (if_stmt.no != null) break :blk false;
            const is_not_iter = switch (hir.exprAt(if_stmt.test_expr).kind) {
                .Unary un => un.op == .Not && is_name_of(file, un.operand, iterator),
                else => false,
            };
            if (!is_not_iter) break :blk false;
            switch (hir.stmtAt(if_stmt.yes).kind) {
                .Block inner_stmts => { break :blk is_rest_of_loop_helper(allocator, file, hir.ids(inner_stmts), list)?; }
                else => {
                    const single: [1]StmtId = [ if_stmt.yes ];
                    break :blk is_rest_of_loop_helper(allocator, file, single[0..], list)?;
                }
            }
        },
        else => false,
    };
    if (!is_missing) return false;
    let returned: ExprId? = null;
    let variables = std.array_list.Managed(InitialValueItem).init(allocator);
    defer variables.deinit();
    for (statement of stmt_ids[2..]) {
        switch (hir.stmtAt(statement).kind) {
            .Var declarations => {
                if (returned != null) return false;
                for (decl_id of declarations) {
                    const decl = hir.varDeclAt(decl_id);
                    let init_bool: bool? = null;
                    if (init_e := decl.init_some()) {
                        if (c := mods.find_constant(file, init_e)) {
                            switch (c) {
                                .Boolean b => { init_bool = b; }
                                else => return false,
                            }
                        } else { return false; }
                    }
                    const var_opt = file.bound.declared_symbol(mods.decl_var(decl.pat));
                    if (var_opt == null) return false;
                    const variable = var_opt.?;
                    if (variable == list || variable == iterator) return false;
                    for (existing of variables.items) { if (existing.symbol == variable) return false; }
                    variables.append(InitialValueItem{ symbol: variable, value: init_bool })?;
                }
            }
            .Return value => {
                if (returned != null || value == EXPR_NONE) return false;
                returned = value;
            }
            else => return false,
        }
    }
    if (ret := returned) { return is_closing_iterator(allocator, file, ret, iterator, list, variables.items, mods); }
    return false;
}

fn statements_of_helper_fn(hir: auto, function: FnId, param_count: usize): ([]const StmtId)? {
    const node = hir.fnAt(function);
    if (node.params.len != param_count || node.is_async_or_generator()) { return null; }
    return switch (node.body) {
        .Block stmts => hir.ids(stmts),
        else => null,
    };
}

fn is_closing_iterator(
    allocator: std.mem.Allocator,
    file: auto,
    literal: ExprId,
    iterator: SymbolId,
    list: SymbolId,
    variables: []const InitialValueItem,
    mods: auto,
): bool! {
    const hir = file.hir;
    const bound = file.bound;
    const properties = switch (hir.exprAt(literal).kind) {
        .Object props => props,
        else => return false,
    };
    const atoms = file.queries.files().atoms;
    let functions: [4](FnId?) = [ null, null, null, null ];
    for (prop_id of properties) {
        const prop = hir.propAt(prop_id);
        if (prop.kind != .Init && prop.kind != .Method) return false;
        const name: Atom = switch (prop.key) {
            .Name n => n,
            else => return false,
        };
        const bytes = atoms.bytes(name);
        let place: usize = 4;
        if (std.mem.eql(u8, bytes, "s")) place = 0
        else if (std.mem.eql(u8, bytes, "n")) place = 1
        else if (std.mem.eql(u8, bytes, "e")) place = 2
        else if (std.mem.eql(u8, bytes, "f")) place = 3;
        if (place == 4) return false;
        const fn_id: FnId = switch (hir.exprAt(prop.value).kind) {
            .Fn f => f,
            else => return false,
        };
        functions[place] = fn_id;
    }
    if (functions[0] == null || functions[1] == null || functions[2] == null || functions[3] == null) { return false; }
    const start_fn = functions[0].?;
    const next_fn = functions[1].?;
    const fail_fn = functions[2].?;
    const finish_fn = functions[3].?;
    const start_body = statements_of_helper_fn(hir, start_fn, 0);
    const next_body = statements_of_helper_fn(hir, next_fn, 0);
    const fail_body = statements_of_helper_fn(hir, fail_fn, 1);
    const finish_body = statements_of_helper_fn(hir, finish_fn, 0);
    if (start_body == null || next_body == null || fail_body == null || finish_body == null) { return false; }
    let starts = false;
    if (start_seq := read_sequence_slice(allocator, file, start_body.?)?) {
        if (start_seq.items.items.len == 1) {
            if (assign := read_assignment(file, start_seq.items.items[0])) {
                starts = assign.target == iterator
                    && calls_iterator_method(allocator, file, assign.value, iterator, list, mods)?;
            }
        }
    }
    if (!starts) return false;
    const next_stmts = next_body.?;
    if (next_stmts.len == 0) return false;
    const first_decls = switch (hir.stmtAt(next_stmts[0]).kind) {
        .Var d => d,
        else => return false,
    };
    if (first_decls.len != 1) return false;
    const first_decl = hir.varDeclAt(first_decls[0]);
    const first_init = first_decl.init_some();
    if (first_init == null) return false;
    let step_call_opt = read_method_call(allocator, file, first_init.?)?;
    if (step_call_opt == null) return false;
    let step_call = move step_call_opt.?;
    if (step_call.name != mods.known.next || !is_name_of(file, step_call.object, iterator) || step_call.args.items.len != 0) {
        return false;
    }
    const step: SymbolId = switch (bound.initialized_binding(first_decl.pat)) {
        .Symbol sym => sym,
        else => return false,
    };
    let parts = ExprSeq.init(allocator);
    for (stmt of next_stmts[1..]) {
        const expr: ExprId = switch (hir.stmtAt(stmt).kind) {
            .Expr e => e,
            .Return r => if (r != EXPR_NONE) r else return false,
            else => return false,
        };
        switch (hir.exprAt(expr).kind) {
            .Binary bin => {
                if (bin.op == .Comma) {
                    parts.items.append(bin.left)?;
                    parts.items.append(bin.right)?;
                } else { parts.items.append(expr)?; }
            }
            else => { parts.items.append(expr)?; }
        }
    }
    if (parts.items.items.len != 2) return false;
    const noted = parts.items.items[0];
    const returned_expr = parts.items.items[1];
    const noted_assign = read_assignment(file, noted);
    if (noted_assign == null) return false;
    const completed = noted_assign.?.target;
    const reads_step_done = switch (hir.exprAt(noted_assign.?.value).kind) {
        .Dot dot => dot.name == mods.known.done && dot.chain == .No && is_name_of(file, dot.obj, step),
        else => false,
    };
    if (!reads_step_done || !is_name_of(file, returned_expr, step)) { return false; }
    const fail_params = hir.fnAt(fail_fn).params;
    if (fail_params.len == 0) return false;
    const fail_param = hir.paramAt(fail_params[0]);
    if (fail_param.default != null || fail_param.is_rest() || !hir.patIsIdent(fail_param.pat)) { return false; }
    const thrown: SymbolId = switch (bound.initialized_binding(fail_param.pat)) {
        .Symbol sym => sym,
        else => return false,
    };
    let fail_parts_opt = read_sequence_slice(allocator, file, fail_body.?)?;
    if (fail_parts_opt == null) return false;
    let fail_parts = move fail_parts_opt.?;
    if (fail_parts.items.items.len != 2) return false;
    const failing_opt = read_assignment(file, fail_parts.items.items[0]);
    const keeping_opt = read_assignment(file, fail_parts.items.items[1]);
    if (failing_opt == null || keeping_opt == null) return false;
    const failed = failing_opt.?.target;
    const failed_val = failing_opt.?.value;
    const err_sym = keeping_opt.?.target;
    const kept = keeping_opt.?.value;
    if (!is_true(file, failed_val, mods)
        || !is_name_of(file, kept, thrown)
        || failed == err_sym
        || failed == completed
        || err_sym == completed)
    { return false; }
    let has_failed_false = false;
    let has_err = false;
    let has_completed = false;
    for (item of variables) {
        if (item.symbol == failed && item.value != null && item.value.? == false) has_failed_false = true;
        if (item.symbol == err_sym) has_err = true;
        if (item.symbol == completed) has_completed = true;
    }
    if (!has_failed_false || !has_err || !has_completed) return false;
    const finish_stmts = finish_body.?;
    if (finish_stmts.len != 1) return false;
    const try_stmt = switch (hir.stmtAt(finish_stmts[0]).kind) {
        .Try t => t,
        else => return false,
    };
    if (try_stmt.handler != null || try_stmt.finalizer == null) return false;
    const fin_if = switch (hir.stmtAt(only_statement(file, try_stmt.finalizer.?)).kind) {
        .If s => s,
        else => return false,
    };
    const rethrown: ExprId = switch (hir.stmtAt(only_statement(file, fin_if.yes)).kind) {
        .Throw e => e,
        else => return false,
    };
    return is_name_of(file, fin_if.test_expr, failed)
        && fin_if.no == null
        && is_name_of(file, rethrown, err_sym)
        && closes_iterator(file, only_statement(file, try_stmt.block), iterator, completed);
}

fn reads_iterator_return(file: auto, read: ExprId, iterator: SymbolId): bool {
    const atoms = file.queries.files().atoms;
    return switch (file.hir.exprAt(read).kind) {
        .Dot dot => dot.chain == .No
            && is_name_of(file, dot.obj, iterator)
            && std.mem.eql(u8, atoms.bytes(dot.name), "return"),
        else => false,
    };
}

fn calls_iterator_return(file: auto, call: ExprId, iterator: SymbolId): bool {
    return switch (file.hir.exprAt(call).kind) {
        .Call site_id => blk: {
            const site = file.hir.callAt(site_id);
            break :blk site.chain == .No && site.args.len == 0 && reads_iterator_return(file, site.callee, iterator);
        },
        else => false,
    };
}

fn compares_return_to_null(file: auto, test_expr: ExprId, wanted_op: auto, iterator: SymbolId): bool {
    const hir = file.hir;
    const bin = switch (hir.exprAt(test_expr).kind) {
        .Binary b => if (b.op == wanted_op) b else return false,
        else => return false,
    };
    const left_null = hir.isNull(bin.left) && reads_iterator_return(file, bin.right, iterator);
    const right_null = hir.isNull(bin.right) && reads_iterator_return(file, bin.left, iterator);
    return left_null || right_null;
}

fn closes_iterator(file: auto, statement: StmtId, iterator: SymbolId, completed: SymbolId): bool {
    const hir = file.hir;
    switch (hir.stmtAt(statement).kind) {
        .Expr expression => {
            const outer = switch (hir.exprAt(expression).kind) {
                .Binary b => if (b.op == .Or) b else return false,
                else => return false,
            };
            const inner = switch (hir.exprAt(outer.left).kind) {
                .Binary b => if (b.op == .Or) b else return false,
                else => return false,
            };
            return is_name_of(file, inner.left, completed)
                && compares_return_to_null(file, inner.right, .EqEq, iterator)
                && calls_iterator_return(file, outer.right, iterator);
        }
        .If if_stmt => {
            if (if_stmt.no != null) return false;
            const bin = switch (hir.exprAt(if_stmt.test_expr).kind) {
                .Binary b => if (b.op == .And) b else return false,
                else => return false,
            };
            const called: ExprId = switch (hir.stmtAt(only_statement(file, if_stmt.yes)).kind) {
                .Expr e => e,
                else => return false,
            };
            const is_not_done = switch (hir.exprAt(bin.left).kind) {
                .Unary un => un.op == .Not && is_name_of(file, un.operand, completed),
                else => false,
            };
            return is_not_done
                && compares_return_to_null(file, bin.right, .NotEq, iterator)
                && calls_iterator_return(file, called, iterator);
        }
        else => return false,
    }
}

fn is_plain_read_of_value(file: auto, read: ExprId, mods: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    const is_value_dot = switch (hir.exprAt(read).kind) {
        .Dot dot => dot.name == mods.known.value && dot.chain == .No,
        else => false,
    };
    if (!is_value_dot) return false;
    switch (bound.parent_of_expr(read)) {
        .VarInit => return true,
        .Expr user_opt => {
            if (user := user_opt) {
                return switch (hir.exprAt(user).kind) {
                    .Call site_id => hir.callAt(site_id).callee != read,
                    .New site_id => hir.callAt(site_id).callee != read,
                    .Dot dot => dot.chain == .No && dot.obj == read,
                    .Assign assign => assign.op == null && assign.value == read,
                    .Binary => true,
                    else => false,
                };
            }
            return false;
        }
        else => return false,
    }
}

fn read_test_of_loose_loop(lowering: auto, statement: StmtId, mods: auto): TestOfLooseLoop? {
    const hir = lowering.file.hir;
    const for_stmt = switch (hir.stmtAt(statement).kind) {
        .For f => f,
        else => return null,
    };
    const test_expr = for_stmt.test_some();
    if (test_expr == null) return null;
    const done: ExprId = switch (hir.exprAt(test_expr.?).kind) {
        .Unary un => if (un.op == .Not) un.operand else return null,
        else => return null,
    };
    const stepped: ExprId = switch (hir.exprAt(done).kind) {
        .Dot dot => if (dot.name == mods.known.done && dot.chain == .No) dot.obj else return null,
        else => return null,
    };
    const assign = switch (hir.exprAt(stepped).kind) {
        .Assign a => if (a.op == null) a else return null,
        else => return null,
    };
    const site_id = switch (hir.exprAt(assign.value).kind) {
        .Call s => s,
        else => return null,
    };
    const site = hir.callAt(site_id);
    const is_plain = for_stmt.update == null
        && site.chain == .No
        && site.args.len == 0
        && lowering.file.counted_places == null
        && !lowering.file.decisions().is_dead_stmt(for_stmt.body)
        && !lowering.file.is_statically_resolved(test_expr.?)
        && !lowering.file.is_statically_resolved(done)
        && !lowering.file.is_statically_resolved(stepped)
        && !lowering.file.is_statically_resolved(assign.value)
        && lowering.find_local(assign.target) != null
        && mods.written_operands.is_loose_iteration_intact(lowering.file, mods);
    if (is_plain) {
        return TestOfLooseLoop{ target: assign.target, stepping: assign.value };
    }
    return null;
}

fn is_in_plain_function(lowering: auto, statement: StmtId): bool {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    return switch (bound.code_unit(bound.scope_of_stmt(statement))) {
        .Function around => !hir.fnAt(around).is_async_or_generator(),
        else => false,
    };
}

fn read_call_of_loop_helper(allocator: std.mem.Allocator, lowering: auto, call: ExprId, helper: LoopHelper, mods: auto): (ExprId?)! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const site_id = switch (hir.exprAt(call).kind) {
        .Call s => s,
        else => return null,
    };
    const site = hir.callAt(site_id);
    const callee_opt = lowering.file.symbol_named_by(site.callee);
    if (callee_opt == null) return null;
    const callee = callee_opt.?;
    const arg_ids = hir.ids(site.args);
    if (arg_ids.len == 0) return null;
    const iterated = arg_ids[0];
    if (hir.isSpread(iterated)) return null;
    for (extra of arg_ids[1..]) {
        const is_flag_arg = switch (hir.exprAt(extra).kind) {
            .True, .False, .Number => true,
            else => false,
        };
        if (!is_flag_arg) return null;
    }
    if (site.chain != .No
        || lowering.file.is_statically_resolved(call)
        || !bound.is_stable_binding(callee))
    { return null; }
    const function: FnId = switch (bound.binding_initializer(hir, callee)) {
        .Function f => f,
        else => return null,
    };
    const is_helper = switch (helper) {
        .Loose => is_loose_iteration_helper(allocator, lowering.file, function, mods)?,
        .Closing => is_closing_iteration_helper(allocator, lowering.file, function, mods)?,
    };
    if (is_helper) return iterated;
    return null;
}

fn find_reads_of_step(allocator: std.mem.Allocator, lowering: auto, statement: StmtId, target: ExprId, mods: auto): (ExprSeq?)! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const for_stmt = switch (hir.stmtAt(statement).kind) {
        .For f => f,
        else => return null,
    };
    const step_opt = lowering.file.symbol_named_by(target);
    if (step_opt == null) return null;
    const step = step_opt.?;
    const range_start = hir.exprAt(for_stmt.test_expr).pos;
    const range_end = hir.stmtAt(statement).loc.end;
    const is_hoisted = bound.binding_kind_is_var(step);
    for (declaration of bound.symbol(step).decls) {
        const decl_pos: u32 = switch (declaration) {
            .Var name => hir.patAt(name).pos,
            .Param name => hir.patAt(name).pos,
            else => return null,
        };
        const outside = decl_pos < range_start || (is_hoisted && decl_pos >= range_end);
        if (!outside) return null;
    }
    if (lowering.file.scopes.is_switch_scope(bound.symbol_scope(step))) { return null; }
    let reads = ExprSeq.init(allocator);
    for (ref_entry of lowering.file.queries.references_of_binding(step)) {
        const reference = ref_entry.expr;
        if (reference == target) continue;
        const read_opt: ExprId? = switch (bound.parent_of_expr(reference)) {
            .Expr r => r,
            else => return null,
        };
        if (read_opt == null) return null;
        const read = read_opt.?;
        const read_pos = hir.exprAt(read).pos;
        if (read_pos < range_start
            || read_pos >= range_end
            || bound.static_binding(reference) == null
            || !is_plain_read_of_value(lowering.file, read, mods))
        { return null; }
        reads.items.append(read)?;
    }
    return move reads;
}

pub fn find_loose_loop(allocator: std.mem.Allocator, lowering: auto, statement: StmtId, mods: auto): (LooseLoop?)! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const test_info_opt = read_test_of_loose_loop(lowering, statement, mods);
    if (test_info_opt == null) return null;
    const test_info = test_info_opt.?;
    const site_id = switch (hir.exprAt(test_info.stepping).kind) {
        .Call s => s,
        else => return null,
    };
    const called = hir.callAt(site_id).callee;
    const iter_opt = lowering.file.symbol_named_by(called);
    if (iter_opt == null) return null;
    const iterator = iter_opt.?;
    if (lowering.find_local(called) == null || !is_in_plain_function(lowering, statement)) { return null; }
    const init_stmt_opt: StmtId? = switch (hir.stmtAt(statement).kind) {
        .For f => f.init_some(),
        else => return null,
    };
    if (init_stmt_opt == null) return null;
    const declarations = switch (hir.stmtAt(init_stmt_opt.?).kind) {
        .Var d => d,
        else => return null,
    };
    let call_opt: ExprId? = null;
    for (decl_id of declarations) {
        const decl = hir.varDeclAt(decl_id);
        if (decl.kind == .Var && hir.patIsIdent(decl.pat) && bound.initialized_binding_is_symbol(decl.pat, iterator)) {
            call_opt = decl.init_some();
            break;
        }
    }
    if (call_opt == null) return null;
    const call = call_opt.?;
    const iterated_opt = read_call_of_loop_helper(allocator, lowering, call, LoopHelper.Loose, mods)?;
    if (iterated_opt == null) return null;
    const calls = lowering.file.queries.references_of_binding(iterator);
    if (calls.len != 1 || calls[0].expr != called || bound.symbol(iterator).decls.len != 1) { return null; }
    let reads_opt = find_reads_of_step(allocator, lowering, statement, test_info.target, mods)?;
    if (reads_opt == null) return null;
    let reads = move reads_opt.?;
    let loop_reads = std.array_list.Managed(ExprId).init(allocator);
    loop_reads.appendSlice(reads.items.items)?;
    return LooseLoop{
        statement: statement,
        call: call,
        iterated: iterated_opt.?,
        reads: move loop_reads,
        closing: null,
        passed: EXPR_NONE,
        opening: LoopOpening.ahead(),
        element: null,
    };
}

pub fn note_closing_loop(allocator: std.mem.Allocator, lowering: auto, pattern: PatId, call: ExprId, behind: auto, mods: auto)! {
    if (found := find_closing_loop(allocator, lowering, pattern, call, behind, mods)?) {
        lowering.loose_loops.append(move found)?;
    }
}

fn find_closing_loop(allocator: std.mem.Allocator, lowering: auto, pattern: PatId, call: ExprId, behind: auto, mods: auto): (LooseLoop?)! {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const behind_ids = hir.ids(behind);
    if (behind_ids.len == 0) return null;
    const try_stmt = switch (hir.stmtAt(behind_ids[0]).kind) {
        .Try t => t,
        else => return null,
    };
    if (try_stmt.handler == null || try_stmt.finalizer == null || !hir.patIsIdent(pattern)) { return null; }
    let statement = only_statement(lowering.file, try_stmt.block);
    switch (hir.stmtAt(statement).kind) {
        .Labeled lab => { statement = lab.body; }
        else => {},
    }
    const iterator: SymbolId = switch (bound.initialized_binding(pattern)) {
        .Symbol sym => sym,
        else => return null,
    };
    const test_info_opt = read_test_of_loose_loop(lowering, statement, mods);
    if (test_info_opt == null) return null;
    const test_info = test_info_opt.?;
    const init_stmt_opt: StmtId? = switch (hir.stmtAt(statement).kind) {
        .For f => f.init_some(),
        else => return null,
    };
    if (init_stmt_opt == null) return null;
    const start: ExprId = switch (hir.stmtAt(init_stmt_opt.?).kind) {
        .Expr e => e,
        else => return null,
    };
    const fail: ExprId = switch (hir.stmtAt(only_statement(lowering.file, try_stmt.handler.?)).kind) {
        .Expr e => e,
        else => return null,
    };
    const finish: ExprId = switch (hir.stmtAt(only_statement(lowering.file, try_stmt.finalizer.?)).kind) {
        .Expr e => e,
        else => return null,
    };
    const atoms = lowering.file.queries.files().atoms;
    const check_calls: [4]ExprId = [ start, test_info.stepping, fail, finish ];
    const check_names: [4][]const u8 = [ "s", "n", "e", "f" ];
    let names: [4]ExprId = undefined;
    let fail_arg_opt: ExprId? = null;
    let idx: usize = 0;
    while (idx < 4) : (idx += 1) {
        const c = check_calls[idx];
        let info_opt = read_method_call(allocator, lowering.file, c)?;
        if (info_opt == null) return null;
        let info = move info_opt.?;
        if (!std.mem.eql(u8, atoms.bytes(info.name), check_names[idx])
            || !is_name_of(lowering.file, info.object, iterator)
            || lowering.file.is_statically_resolved(c))
        { return null; }
        names[idx] = info.object;
        if (c == fail) {
            if (info.args.items.len != 1) return null;
            fail_arg_opt = info.args.items[0];
        } else if (info.args.items.len != 0) { return null; }
    }
    if (fail_arg_opt == null) return null;
    const err_expr = fail_arg_opt.?;
    if (!hir.isIdent(err_expr)) return null;
    if (try_stmt.param == null) return null;
    const caught_pat = hir.paramAt(try_stmt.param.?).pat;
    if (!bound.initialized_binding_matches_expr(caught_pat, err_expr)) { return null; }
    if (lowering.find_local(names[0]) == null || !is_in_plain_function(lowering, statement)) { return null; }
    const iterated_opt = read_call_of_loop_helper(allocator, lowering, call, LoopHelper.Closing, mods)?;
    if (iterated_opt == null) return null;
    const references = lowering.file.queries.references_of_binding(iterator);
    if (references.len != 4 || bound.symbol(iterator).decls.len != 1) { return null; }
    for (ref_entry of references) {
        const ref_expr = ref_entry.expr;
        if (ref_expr != names[0] && ref_expr != names[1] && ref_expr != names[2] && ref_expr != names[3]) { return null; }
    }
    let reads_opt = find_reads_of_step(allocator, lowering, statement, test_info.target, mods)?;
    if (reads_opt == null) return null;
    let reads = move reads_opt.?;
    let loop_reads = std.array_list.Managed(ExprId).init(allocator);
    loop_reads.appendSlice(reads.items.items)?;
    return LooseLoop{
        statement: statement,
        call: call,
        iterated: iterated_opt.?,
        reads: move loop_reads,
        closing: ClosingCalls{ start: start, fail: fail, finish: finish },
        passed: EXPR_NONE,
        opening: LoopOpening.ahead(),
        element: null,
    };
}

pub fn try_lower_in_loose_loop(lowering: auto, expression: ExprId, mods: auto): ValueId? {
    const loops = lowering.loose_loops.items;
    let place_opt: usize? = null;
    let idx: usize = loops.len;
    while (idx > 0) {
        idx -= 1;
        const item = loops[idx];
        let matched = item.call == expression || item.iterated == expression;
        if (!matched) {
            for (r of item.reads.items) {
                if (r == expression) {
                    matched = true;
                    break;
                }
            }
        }
        if (matched) {
            place_opt = idx;
            break;
        }
    }
    if (place_opt == null) return null;
    const place = place_opt.?;
    const innermost = loops[place];
    if (innermost.iterated == expression) { return innermost.opening.given(); }
    if (innermost.call != expression) { return read_value_of_loose_loop(lowering, place, expression, mods); }
    return switch (innermost.opening.kind) {
        .Ahead => open_loose_loop(lowering, place, mods),
        .Begun, .Given, .Done => null,
    };
}

pub fn try_lower_closing_call(lowering: auto, call: ExprId): ValueId? {
    const loops = lowering.loose_loops.items;
    let place_opt: usize? = null;
    let idx: usize = loops.len;
    while (idx > 0) {
        idx -= 1;
        if (c := loops[idx].closing) {
            if (c.start == call || c.fail == call || c.finish == call) {
                place_opt = idx;
                break;
            }
        }
    }
    if (place_opt == null) return null;
    const place = place_opt.?;
    const list_opt = loops[place].opening.list();
    const closing_opt = loops[place].closing;
    if (list_opt == null || closing_opt == null) return null;
    if (loops[place].passed == call) return null;
    const after = lowering.create_block();
    const split = lowering.split_on_type(list_opt.?, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.taken);
    lowering.loose_loops.items[place].passed = call;
    lowering.lower_expression_for_effect(call);
    lowering.loose_loops.items[place].passed = EXPR_NONE;
    lowering.jump(after);
    lowering.builder.switch_to(split.not_taken);
    if (call == closing_opt.?.fail) {
        const hir = lowering.file.hir;
        const site_id = switch (hir.exprAt(call).kind) {
            .Call s => s,
            else => unreachable,
        };
        const err_val = lowering.lower_expression(hir.id_at(hir.callAt(site_id).args, 0));
        lowering.emit_throw(err_val);
    }
    lowering.jump(after);
    lowering.continue_in(after);
    return lowering.builder.@"undefined"();
}

fn open_loose_loop(lowering: auto, place: usize, mods: auto): ValueId {
    const call = lowering.loose_loops.items[place].call;
    const iterated_expr = lowering.loose_loops.items[place].iterated;
    lowering.loose_loops.items[place].opening = LoopOpening.begun();
    const iterated = lowering.lower_expression(iterated_expr);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    const uses_helper = lowering.create_block();
    const opened = lowering.create_block();
    const list = lowering.builder.add_parameter(opened, null);
    const iterator = lowering.builder.add_parameter(opened, null);
    const split = lowering.split_on_type(iterated, TypeTable.ARRAY);
    lowering.builder.switch_to(split.not_taken);
    lowering.jump(uses_helper);
    lowering.builder.switch_to(split.taken);
    const is_pristine = lowering.builder.is_pristine_array(split.taken_value);
    const uses_list = lowering.create_block();
    lowering.builder.branch(is_pristine, mods.edge_to(uses_list), mods.edge_to(uses_helper));
    lowering.continue_in(uses_list);
    const no_iterator = lowering.builder.@"undefined"();
    const list_args: [2]ValueId = [ split.taken_value, no_iterator ];
    lowering.jump_with(opened, list_args[0..]);
    lowering.continue_in(uses_helper);
    lowering.loose_loops.items[place].opening = LoopOpening.makeGiven(iterated);
    const made = lowering.lower_expression(call);
    lowering.loose_loops.items[place].opening = LoopOpening.begun();
    const no_list = lowering.builder.@"undefined"();
    const helper_args: [2]ValueId = [ no_list, made ];
    lowering.jump_with(opened, helper_args[0..]);
    lowering.continue_in(opened);
    lowering.loose_loops.items[place].opening = LoopOpening.makeDone(list);
    lowering.file.known_helpers_lowered.calls += 1;
    return iterator;
}

fn read_value_of_loose_loop(lowering: auto, place: usize, read: ExprId, mods: auto): ValueId? {
    const hir = lowering.file.hir;
    const list_opt = lowering.loose_loops.items[place].opening.list();
    const element_opt = lowering.loose_loops.items[place].element;
    if (list_opt == null || element_opt == null) return null;
    const obj: ExprId = switch (hir.exprAt(read).kind) {
        .Dot dot => dot.obj,
        else => unreachable,
    };
    const is_read = lowering.create_block();
    const value = lowering.builder.add_parameter(is_read, null);
    const split = lowering.split_on_type(list_opt.?, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    const elem_arg: [1]ValueId = [ element_opt.? ];
    lowering.jump_with(is_read, elem_arg[0..]);
    lowering.builder.switch_to(split.taken);
    const step = lowering.lower_expression(obj);
    lowering.set_position(hir.exprAt(read).pos);
    const key = lowering.file.name_key(mods.known.value);
    const stepped = lowering.emit_get(step, mods.make_constant_property_name(key));
    const stepped_arg: [1]ValueId = [ stepped ];
    lowering.jump_with(is_read, stepped_arg[0..]);
    lowering.continue_in(is_read);
    return value;
}

pub fn lower_loose_loop(lowering: auto, statement: StmtId, mods: auto): bool {
    const hir = lowering.file.hir;
    const for_stmt = switch (hir.stmtAt(statement).kind) {
        .For f => f,
        else => unreachable,
    };
    const loops = lowering.loose_loops.items;
    let place_opt: usize? = null;
    let idx: usize = loops.len;
    while (idx > 0) {
        idx -= 1;
        if (loops[idx].statement == statement) {
            place_opt = idx;
            break;
        }
    }
    if (place_opt == null) return false;
    const place = place_opt.?;
    const list_opt = loops[place].opening.list();
    if (list_opt == null) return false;
    const body_block = lowering.create_block();
    const element = lowering.builder.add_parameter(body_block, null);
    const next = lowering.builder.add_parameter(body_block, null);
    const update_block = lowering.create_block();
    const after = lowering.create_block();
    const first = lowering.builder.integer(0);
    const header = lowering.create_loop_header(statement);
    const index = lowering.builder.add_parameter(header, null);
    const first_arg: [1]ValueId = [ first ];
    lowering.jump_with(header, first_arg[0..]);
    lowering.builder.switch_to(header);
    lowering.builder.loop_hint();
    lowering.set_position(hir.exprAt(for_stmt.test_expr).pos);
    const split = lowering.split_on_type(list_opt.?, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    const array = split.not_taken_value;
    const length_key = lowering.file.name_key(mods.known.length);
    const length = lowering.emit_get(array, mods.make_constant_property_name(length_key));
    const is_inside = lowering.builder.less(index, length);
    const inside = lowering.create_block();
    lowering.builder.branch(is_inside, mods.edge_to(inside), mods.edge_to(after));
    lowering.continue_in(inside);
    const read = lowering.builder.elem_get(array, index);
    const one = lowering.builder.integer(1);
    const following = lowering.builder.add(index, one);
    const body_args: [2]ValueId = [ read, following ];
    lowering.jump_with(body_block, body_args[0..]);
    lowering.builder.switch_to(split.taken);
    const stepped = lowering.create_block();
    lowering.lower_condition(for_stmt.test_expr, stepped, after);
    lowering.continue_in(stepped);
    const no_element = lowering.builder.@"undefined"();
    const fallback_args: [2]ValueId = [ no_element, index ];
    lowering.jump_with(body_block, fallback_args[0..]);
    lowering.continue_in(body_block);
    lowering.loose_loops.items[place].element = element;
    const enclosing = lowering.take_suspending_arm();
    lowering.lower_loop_body(statement, for_stmt.body, after, update_block);
    lowering.restore_suspending_arm(enclosing);
    lowering.jump(update_block);
    lowering.continue_in(update_block);
    const next_arg: [1]ValueId = [ next ];
    lowering.jump_with(header, next_arg[0..]);
    lowering.builder.seal(header);
    lowering.continue_in(after);
    return true;
}
