// Source: bun-v1.5.0 src/aot/lower/appended_pieces.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import member_mod from "./member.cp";
import scope_mod from "./scope.cp";

pub const ValueId = ir_ids.ValueId;
pub const KeyConversion = member_mod.KeyConversion;
pub const BindingRef = scope_mod.BindingRef;
pub const Storage = scope_mod.Storage;

pub const ExprId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const VarDeclId = u32;

pub struct AppendedPiece {
    piece: SymbolId,
    join: ExprId,
    whole: ExprId,
    whole_symbol: SymbolId,
    last_statement: StmtId,
}

pub struct JoinPair {
    join: ExprId,
    target: ExprId,
}

pub struct SumPart {
    sum: ExprId,
    right: ExprId,
}

struct PieceScanState {
    piece: SymbolId,
    whole: SymbolId,
    mentions_of_piece: usize,
    may_have_appended: bool,
    loops: u32,
    break_targets: u32,
}

fn local_named_by(file: auto, name: ExprId): SymbolId? {
    const hir = file.hir;
    const bound = file.bound;
    if (hir.exprAt(name).kind != .Ident
        || file.decisions().decision(name) == .GlobalPath
        || bound.dynamic_lookup_scope(.{ Expr: name }) != null)
    {
        return null;
    }
    return switch (bound.binding(name)) {
        .Symbol symbol => symbol,
        .Arguments, .CommonJs, .Free => null,
    };
}

fn is_empty_string(file: auto, value: ExprId): bool {
    return switch (file.hir.exprAt(value).kind) {
        .String text => file.queries.atom_bytes(text).len == 0,
        else => false,
    };
}

fn own_variable(file: auto, symbol: SymbolId): VarDeclId? {
    const bound = file.bound;
    const decls = bound.symbol(symbol).decls;
    if (decls.len != 1) return null;
    let name: u32 = 0;
    switch (decls[0]) { .Var n => name = n, else => return null }
    let declaration: VarDeclId = 0;
    switch (bound.pat_parent_at(name)) { .Var d => declaration = d, else => return null }
    const placement = file.scopes.placement(BindingRef{ Symbol: symbol }) ?? return null;
    const is_own = placement.storage == Storage.Local && !placement.is_shared
        && !bound.is_visible_to_eval(symbol) && bound.symbol(symbol).parent == null;
    return if (is_own) declaration else null;
}

fn starts_piece(file: auto, statement: StmtId): SymbolId? {
    const hir = file.hir;
    return switch (hir.stmtAt(statement).kind) {
        .Expr expression => switch (hir.exprAt(expression).kind) {
            .Assign a => if (a.op == null && is_empty_string(file, a.value)) local_named_by(file, a.target) else null,
            else => null,
        },
        .Var declarations => blk: {
            if (declarations.len != 1) break :blk null;
            const written = hir.varDeclAt(declarations.at(0));
            if (hir.patAt(written.pat).kind == .Ident && !hir.is_expr_none(written.init) && is_empty_string(file, written.init)) {
                const symbol = file.bound.declared_symbol(.{ Var: written.pat });
                if (!file.bound.is_symbol_none(symbol)) break :blk symbol;
            }
            break :blk null;
        },
        else => null,
    };
}

fn find_join_of_piece(file: auto, statement: StmtId, piece: SymbolId): JoinPair? {
    const hir = file.hir;
    let join: ExprId = 0;
    switch (hir.stmtAt(statement).kind) { .Expr e => join = e, else => return null }
    let target: ExprId = 0;
    let value: ExprId = 0;
    switch (hir.exprAt(join).kind) {
        .Assign a => {
            if (a.op == null || a.op.? != .Add) return null;
            target = a.target;
            value = a.value;
        }
        else => return null,
    }
    let front = value;
    while (true) {
        switch (hir.exprAt(front).kind) {
            .Binary b => { if (b.op != .Add) break; front = b.left; }
            else => break,
        }
    }
    return if (local_named_by(file, front) == piece) JoinPair{ join: join, target: target } else null;
}

fn is_string_literal(file: auto, value: ExprId): bool {
    const k = file.hir.exprAt(value).kind;
    return k == .String || k == .Template;
}

fn always_holds_string(file: auto, symbol: SymbolId, declaration: VarDeclId): bool {
    const hir = file.hir;
    const bound = file.bound;
    const initializer = hir.varDeclAt(declaration).init;
    if (hir.is_expr_none(initializer) || !is_string_literal(file, initializer)) return false;
    for (entry of bound.assignments_to(symbol)) {
        const target = entry.target;
        let assignment: ExprId = 0;
        switch (bound.parent_of_expr(target)) { .Expr a => assignment = a, else => return false }
        switch (hir.exprAt(assignment).kind) {
            .Assign a => {
                if (a.target != target) return false;
                if (op := a.op) { if (op != .Add) return false; } else { if (!is_string_literal(file, a.value)) return false; }
            }
            else => return false,
        }
    }
    return true;
}

fn outermost_loop_behind(file: auto, declaration: VarDeclId, statement: StmtId): StmtId? {
    const hir = file.hir;
    const bound = file.bound;
    const declaring = bound.var_stmt_at(declaration) ?? return null;
    const var_kind = bound.variable_kind(hir, declaration);
    const is_in_own_list = switch (bound.parent_of_stmt(declaring)) {
        .FnBody => true,
        .Stmt list => hir.stmtAt(list).kind == .Block && var_kind == .Let,
        else => false,
    };
    if (!is_in_own_list || (var_kind != .Let && var_kind != .Var) || hir.stmtAt(declaring).loc.end > hir.stmtAt(statement).start) return null;
    let outermost: StmtId? = null;
    let above = bound.parent_of_stmt(statement);
    while (true) {
        let around: StmtId = 0;
        switch (above) { .Stmt s => around = s, .FnBody => return outermost, else => return null }
        if (hir.stmtAt(around).start <= hir.stmtAt(declaring).start && hir.stmtAt(declaring).loc.end <= hir.stmtAt(around).loc.end) return outermost;
        switch (hir.stmtAt(around).kind) {
            .For, .ForIn, .ForOf, .While, .DoWhile => outermost = around,
            .Block, .If, .Labeled => {}
            else => return null,
        }
        above = bound.parent_of_stmt(around);
    }
}

fn names_symbol(file: auto, name: ExprId, symbol: SymbolId): bool {
    return switch (file.bound.binding(name)) {
        .Symbol named => named == symbol,
        else => false,
    };
}

fn is_only_appended_to(allocator: std.mem.Allocator, file: auto, symbol: SymbolId, loop_statement: StmtId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let pending = hir.create_tree_node_list(allocator);
    defer pending.deinit();
    pending.append(.{ Stmt: loop_statement }) catch unreachable;
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Function => continue,
            .Class => return false,
            .Expr expression => {
                if (hir.exprAt(expression).kind == .Ident && names_symbol(file, expression, symbol)) {
                    let append_expr: ExprId = 0;
                    switch (bound.parent_of_expr(expression)) {
                        .Expr a => append_expr = a,
                        else => return false,
                    }
                    let ok_assign = false;
                    switch (hir.exprAt(append_expr).kind) {
                        .Assign a => {
                            if (a.op != null && a.op.? == .Add && a.target == expression) {
                                ok_assign = true;
                            }
                        }
                        else => {}
                    }
                    if (!ok_assign) {
                        return false;
                    }
                    let ok_stmt = false;
                    switch (bound.parent_of_expr(append_expr)) {
                        .Stmt s => {
                            switch (hir.stmtAt(s).kind) {
                                .Expr written => ok_stmt = written == append_expr,
                                else => {}
                            }
                        }
                        else => {}
                    }
                    if (!ok_stmt) {
                        return false;
                    }
                }
            }
            .Stmt, .Pattern => {}
        }
        hir.push_children(node, &pending);
    }
    return true;
}

fn number_of_mentions(allocator: std.mem.Allocator, file: auto, symbol: SymbolId): usize? {
    const hir = file.hir;
    const bound = file.bound;
    let function: u32 = 0;
    switch (bound.code_unit(bound.symbol_scope(symbol))) {
        .Function f => function = f,
        else => return null,
    }
    let statements: @TypeOf(hir.body) = undefined;
    switch (hir.fnAt(function).body) {
        .Block stmts => statements = stmts,
        else => return null,
    }
    let mentions: usize = 0;
    let pending = hir.create_tree_node_list(allocator);
    defer pending.deinit();
    let idx: u32 = 0;
    while (idx < statements.len) : (idx += 1) {
        pending.append(.{ Stmt: hir.id_at(statements, @as(usize, idx)) }) catch unreachable;
    }
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Function => continue,
            .Class => return null,
            .Expr expression => {
                if (hir.exprAt(expression).kind == .Ident && names_symbol(file, expression, symbol)) {
                    mentions += 1;
                }
            }
            .Stmt, .Pattern => {}
        }
        hir.push_children(node, &pending);
    }
    return mentions;
}

fn scan_nodes(allocator: std.mem.Allocator, file: auto, scan: PieceScanState, initial: auto): bool {
    const hir = file.hir;
    let pending = hir.create_tree_node_list(allocator);
    defer pending.deinit();
    pending.append(initial) catch unreachable;
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        switch (node) {
            .Function => continue,
            .Class => return false,
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Await, .Yield => return false,
                    .Ident => {
                        if (names_symbol(file, expression, scan.piece)
                            || names_symbol(file, expression, scan.whole))
                        {
                            return false;
                        }
                    }
                    else => {}
                }
            }
            .Stmt, .Pattern => {}
        }
        hir.push_children(node, &pending);
    }
    return true;
}

fn scan_value(allocator: std.mem.Allocator, file: auto, scan: PieceScanState, value: ExprId): bool {
    if (file.hir.is_expr_none(value)) {
        return true;
    }
    return scan_nodes(allocator, file, scan, .{ Expr: value });
}

fn scan_effect(allocator: std.mem.Allocator, file: auto, scan: *PieceScanState, expression: ExprId): bool {
    const hir = file.hir;
    if (hir.is_expr_none(expression)) {
        return true;
    }
    switch (hir.exprAt(expression).kind) {
        .Assign a => {
            if (a.op != null && a.op.? == .Add) {
                const named = local_named_by(file, a.target);
                if (named != null && named.? == scan.piece) {
                    scan.mentions_of_piece += 1;
                    const appends = scan_value(allocator, file, scan.*, a.value);
                    scan.may_have_appended = true;
                    return appends;
                }
            }
            return scan_value(allocator, file, scan.*, expression);
        }
        .Binary b => {
            if (b.op == .Comma) {
                return scan_effect(allocator, file, scan, b.left)
                    && scan_effect(allocator, file, scan, b.right);
            }
            if (b.op == .And || b.op == .Or || b.op == .Nullish) {
                return scan_value(allocator, file, scan.*, b.left)
                    && scan_effect(allocator, file, scan, b.right);
            }
            return scan_value(allocator, file, scan.*, expression);
        }
        .Cond c => {
            const branches = hir.branches(c.branches);
            return scan_value(allocator, file, scan.*, c.test_expr)
                && scan_effect(allocator, file, scan, branches.yes)
                && scan_effect(allocator, file, scan, branches.no);
        }
        else => return scan_value(allocator, file, scan.*, expression),
    }
}

fn scan_declarations(allocator: std.mem.Allocator, file: auto, scan: *PieceScanState, declarations: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    let idx: u32 = 0;
    while (idx < declarations.len) : (idx += 1) {
        const decl_id = declarations.at(idx);
        const written = hir.varDeclAt(decl_id);
        const vk = bound.variable_kind(hir, decl_id);
        if (vk == .Using || vk == .AwaitUsing) {
            return false;
        }
        if (!scan_value(allocator, file, scan.*, written.init)
            || !scan_nodes(allocator, file, scan.*, .{ Pattern: written.pat }))
        {
            return false;
        }
    }
    return true;
}

fn scan_loop_parts(
    allocator: std.mem.Allocator,
    file: auto,
    scan: *PieceScanState,
    loop_statement: StmtId,
    body: StmtId,
    update: ExprId,
): bool {
    if (!scan_nodes(allocator, file, scan.*, .{ Stmt: loop_statement })) {
        scan.may_have_appended = true;
    }
    scan.loops += 1;
    scan.break_targets += 1;
    const fits = scan_statement(allocator, file, scan, body)
        && scan_effect(allocator, file, scan, update);
    scan.loops -= 1;
    scan.break_targets -= 1;
    return fits;
}

fn scan_exit(scan: PieceScanState, stays: bool): bool {
    return stays || !scan.may_have_appended;
}

fn scan_statement(allocator: std.mem.Allocator, file: auto, scan: *PieceScanState, statement: StmtId): bool {
    const hir = file.hir;
    if (hir.is_stmt_none(statement)) {
        return true;
    }
    return switch (hir.stmtAt(statement).kind) {
        .Empty, .Debugger, .Fn, .Interface, .TypeAlias => true,
        .Expr expression => scan_effect(allocator, file, scan, expression),
        .Var declarations => scan_declarations(allocator, file, scan, declarations),
        .Return value => scan_value(allocator, file, scan.*, value),
        .Throw value => scan_value(allocator, file, scan.*, value),
        .If cond => blk: {
            const before = scan.may_have_appended;
            const yes_fits = scan_value(allocator, file, scan.*, cond.test_expr)
                && scan_statement(allocator, file, scan, cond.yes);
            const behind_yes = scan.may_have_appended;
            scan.may_have_appended = before;
            const fits = yes_fits && scan_statement(allocator, file, scan, cond.no);
            if (behind_yes) {
                scan.may_have_appended = true;
            }
            break :blk fits;
        },
        .For f => scan_statement(allocator, file, scan, f.init)
            && scan_value(allocator, file, scan.*, f.test_expr)
            && scan_loop_parts(allocator, file, scan, statement, f.body, f.update),
        .While w => scan_value(allocator, file, scan.*, w.test_expr)
            && scan_loop_parts(allocator, file, scan, statement, w.body, hir.none_expr()),
        .DoWhile dw => scan_value(allocator, file, scan.*, dw.test_expr)
            && scan_loop_parts(allocator, file, scan, statement, dw.body, hir.none_expr()),
        .ForIn fi => scan_nodes(allocator, file, scan.*, .{ Stmt: fi.left })
            && scan_value(allocator, file, scan.*, fi.expr)
            && scan_loop_parts(allocator, file, scan, statement, fi.body, hir.none_expr()),
        .ForOf fo => !fo.is_await
            && scan_nodes(allocator, file, scan.*, .{ Stmt: fo.left })
            && scan_value(allocator, file, scan.*, fo.expr)
            && scan_loop_parts(allocator, file, scan, statement, fo.body, hir.none_expr()),
        .Block statements => blk: {
            let idx: u32 = 0;
            while (idx < statements.len) : (idx += 1) {
                if (!scan_statement(allocator, file, scan, hir.id_at(statements, @as(usize, idx)))) {
                    break :blk false;
                }
            }
            break :blk true;
        },
        .Switch sw => blk: {
            scan.break_targets += 1;
            let fits = scan_value(allocator, file, scan.*, sw.expr);
            if (fits) {
                let c_idx: u32 = 0;
                while (c_idx < sw.cases.len) : (c_idx += 1) {
                    const c = hir.switchCaseAt(sw.cases.at(c_idx));
                    if (!scan_value(allocator, file, scan.*, c.test_expr)) {
                        fits = false;
                        break;
                    }
                    let b_idx: u32 = 0;
                    while (b_idx < c.body.len) : (b_idx += 1) {
                        if (!scan_statement(allocator, file, scan, hir.id_at(c.body, @as(usize, b_idx)))) {
                            fits = false;
                            break;
                        }
                    }
                    if (!fits) {
                        break;
                    }
                }
            }
            scan.break_targets -= 1;
            break :blk fits;
        },
        .Break label => scan_exit(scan.*, label == null && scan.break_targets != 0),
        .Continue label => scan_exit(scan.*, label == null && scan.loops != 0),
        .Labeled lb => scan_statement(allocator, file, scan, lb.body),
        else => false,
    };
}

fn scan_parts_of_join(allocator: std.mem.Allocator, file: auto, scan: *PieceScanState, join: ExprId): bool {
    const hir = file.hir;
    let value: ExprId = 0;
    switch (hir.exprAt(join).kind) {
        .Assign a => value = a.value,
        else => return false,
    }
    scan.mentions_of_piece += 1;
    let front = value;
    while (true) {
        switch (hir.exprAt(front).kind) {
            .Binary b => {
                if (!scan_value(allocator, file, scan.*, b.right)) {
                    return false;
                }
                front = b.left;
            }
            else => break,
        }
    }
    return true;
}

fn find_appended_piece(
    allocator: std.mem.Allocator,
    file: auto,
    statements: auto,
    index: u32,
    piece: SymbolId,
): AppendedPiece? {
    const hir = file.hir;
    let found_behind: u32? = null;
    let found_pair: JoinPair = undefined;
    let behind = index + 1;
    while (behind < statements.len) : (behind += 1) {
        const stmt = hir.id_at(statements, @as(usize, behind));
        if (pair := find_join_of_piece(file, stmt, piece)) {
            found_behind = behind;
            found_pair = pair;
            break;
        }
    }
    const behind_idx = found_behind ?? return null;
    const first_statement = hir.id_at(statements, @as(usize, index));
    const last_statement = hir.id_at(statements, @as(usize, behind_idx));
    const whole_symbol = local_named_by(file, found_pair.target) ?? return null;
    const declaration = own_variable(file, whole_symbol) ?? return null;
    if (whole_symbol == piece || file.decisions().is_dead_stmt(last_statement)
        || own_variable(file, piece) == null || !always_holds_string(file, whole_symbol, declaration))
    {
        return null;
    }
    const loop_stmt = outermost_loop_behind(file, declaration, first_statement) ?? return null;
    let scan = PieceScanState{
        piece: piece, whole: whole_symbol, mentions_of_piece: 0,
        may_have_appended: false, loops: 0, break_targets: 0,
    };
    let at = index + 1;
    while (at < behind_idx) : (at += 1) {
        if (!scan_statement(allocator, file, &scan, hir.id_at(statements, @as(usize, at)))) return null;
    }
    if (!scan_parts_of_join(allocator, file, &scan, found_pair.join)
        || !is_only_appended_to(allocator, file, whole_symbol, loop_stmt)) return null;
    const mentions_at_start: usize = if (hir.stmtAt(first_statement).kind == .Expr) 1 else 0;
    const mentions = scan.mentions_of_piece + mentions_at_start;
    if (number_of_mentions(allocator, file, piece) == mentions) {
        return AppendedPiece{ piece: piece, join: found_pair.join, whole: found_pair.target, whole_symbol: whole_symbol, last_statement: last_statement };
    }
    return null;
}

pub fn begin_appended_piece(lowering: auto, statements: auto, index: u32) {
    const statement = lowering.file.hir.id_at(statements, @as(usize, index));
    const piece = starts_piece(lowering.file, statement) ?? return;
    if (lowering.file.counted_places != null) return;
    let found = find_appended_piece(lowering.allocator, lowering.file, statements, index, piece) ?? return;
    let idx: usize = lowering.appended_pieces.items.len;
    while (idx > 0) {
        idx -= 1;
        const around = lowering.appended_pieces.items[idx];
        if (around.piece == found.whole_symbol) {
            found.whole = around.whole;
            found.whole_symbol = around.whole_symbol;
            break;
        }
    }
    lowering.appended_pieces.append(found) catch unreachable;
}

pub fn end_appended_piece(lowering: auto, statement: StmtId) {
    let write_idx: usize = 0;
    for (piece of lowering.appended_pieces.items) {
        if (piece.last_statement != statement) {
            lowering.appended_pieces.items[write_idx] = piece;
            write_idx += 1;
        }
    }
    lowering.appended_pieces.shrinkRetainingCapacity(write_idx);
}

fn contains_binding_ref(slice: []const BindingRef, target: BindingRef): bool {
    for (item of slice) {
        if (item == .Symbol && target == .Symbol && item.Symbol == target.Symbol) {
            return true;
        }
    }
    return false;
}

pub fn whole_strings_of(
    allocator: std.mem.Allocator,
    lowering: auto,
    stored: []const BindingRef,
): std.array_list.Managed(BindingRef)! {
    let result = std.array_list.Managed(BindingRef).init(allocator);
    for (piece of lowering.appended_pieces.items) {
        const piece_ref = BindingRef{ Symbol: piece.piece };
        const whole_ref = BindingRef{ Symbol: piece.whole_symbol };
        if (contains_binding_ref(stored, piece_ref) && !contains_binding_ref(stored, whole_ref)) {
            result.append(whole_ref)?;
        }
    }
    return result;
}

pub fn try_lower_append_to_piece(
    lowering: auto,
    append: ExprId,
    target: ExprId,
    value: ExprId,
): ValueId? {
    if (lowering.appended_pieces.items.len == 0) {
        return null;
    }
    for (piece of lowering.appended_pieces.items) {
        if (piece.join == append) {
            return lower_parts_behind_piece(lowering, append, piece.whole, value);
        }
    }
    const named_opt = local_named_by(lowering.file, target);
    if (named_opt == null) {
        return null;
    }
    const named = named_opt.?;
    let whole: ExprId? = null;
    for (piece of lowering.appended_pieces.items) {
        if (piece.piece == named) {
            whole = piece.whole;
            break;
        }
    }
    if (whole == null) {
        return null;
    }
    const member_ref = lowering.lower_reference(whole.?, KeyConversion.Once);
    const old = lowering.get_reference(&member_ref);
    const part = lowering.lower_expression(value);
    const updated = lowering.builder.add(old, part);
    lowering.set_position(lowering.file.hir.exprAt(target).pos);
    return lowering.put_reference(&member_ref, updated, append);
}

fn lower_parts_behind_piece(lowering: auto, join: ExprId, whole: ExprId, value: ExprId): ValueId {
    const hir = lowering.file.hir;
    const member_ref = lowering.lower_reference(whole, KeyConversion.Once);
    let updated = lowering.get_reference(&member_ref);
    let parts = std.array_list.Managed(SumPart).init(lowering.allocator);
    defer parts.deinit();
    let front = value;
    while (true) {
        switch (hir.exprAt(front).kind) {
            .Binary b => { parts.append(SumPart{ sum: front, right: b.right }) catch unreachable; front = b.left; }
            else => break,
        }
    }
    if (parts.items.len == 0) return updated;
    let idx: usize = parts.items.len;
    while (idx > 0) {
        idx -= 1;
        const entry = parts.items[idx];
        const part = lowering.lower_expression(entry.right);
        lowering.set_position(hir.exprAt(entry.sum).pos);
        updated = lowering.builder.add(updated, part);
    }
    lowering.set_position(hir.exprAt(whole).pos);
    return lowering.put_reference(&member_ref, updated, join);
}
