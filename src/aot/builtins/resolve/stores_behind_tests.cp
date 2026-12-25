// Source: bun-v1.5.0 src/aot/builtins/resolve/stores_behind_tests.rs | Eco: decouple

pub const KNOWN_UNDEFINED_ATOM: u32 = 1;
pub const BuiltinId = enum(u16) { none = 0, promise = 1, object = 2, global_this = 3 };
pub const BinOp = enum(u8) { logical_and, logical_or, nullish, eq_eq, eq_eq_eq, not_eq, not_eq_eq, in_op, other };
pub const UnOp = enum(u8) { not_op, typeof_op, void_op, other };
pub const NodeRef = union(enum) { expr: u32, stmt: u32 };
pub const ParentRef = union(enum) { none, expr: u32, stmt: u32 };

pub struct UnaryExpr { op: UnOp, operand: u32 }
pub struct BinaryExpr { op: BinOp, left: u32, right: u32 }
pub struct AssignExpr { has_op: bool, target: u32, value: u32 }
pub struct CondExpr { test_expr: u32, yes: u32, no: u32 }
pub struct MemberExpr { object: u32, name: u32 }
pub struct IfStmt { test_expr: u32, yes: u32, no: u32? }
pub struct GuardedTest { test_expr: u32, answer: bool }
pub struct RowItem { op: BinOp, left: u32, right: u32 }

pub const ExprKind = union(enum) {
    ident: u32,
    this_expr,
    null_lit,
    true_lit,
    false_lit,
    number_lit: i64,
    string_lit: u32,
    bigint_lit: i64,
    unary: UnaryExpr,
    binary: BinaryExpr,
    assign: AssignExpr,
    cond: CondExpr,
    member: MemberExpr,
    other,
};

pub const StmtKind = union(enum) { if_stmt: IfStmt, other };
pub const FoldedConst = union(enum) { none, undefined_val, null_val, string_val: u32 };

pub struct StoresBehindResolver {
    exprs: []const ExprKind,
    stmts: []const StmtKind,
    expr_parents: []const ParentRef,
    stmt_parents: []const ParentRef,
    expr_symbols: []const u32?,
    expr_builtins: []const BuiltinId?,
    expr_consts: []const FoldedConst,
    member_table_hit: BuiltinId?,

    fn findVariableNamed(expr: u32): u32? {
        const idx = @as(usize, expr);
        if (idx >= _.exprs.len || idx >= _.expr_symbols.len) return null;
        return switch (_.exprs[idx]) {
            .ident => _.expr_symbols[idx],
            else => null,
        };
    }

    fn findMemberUnder(holder: u32, name: u32): BuiltinId? {
        * = holder;
        * = name;
        return _.member_table_hit;
    }

    fn readsMember(value: u32, member: BuiltinId, filled: u32?): bool {
        let cur = value;
        while (@as(usize, cur) < _.exprs.len) {
            switch (_.exprs[@as(usize, cur)]) {
                .assign a => {
                    if (!a.has_op) { cur = a.value; continue; }
                    break;
                },
                else => break,
            }
        }
        const idx = @as(usize, cur);
        if (idx >= _.exprs.len) return false;
        if (f := filled) {
            switch (_.exprs[idx]) {
                .ident => {
                    if (v := _.findVariableNamed(cur)) return v == f;
                    return false;
                },
                else => {},
            }
        }
        if (idx < _.expr_builtins.len) {
            if (exact := _.expr_builtins[idx]) return exact == member;
        }
        switch (_.exprs[idx]) {
            .member m => {
                const obj_idx = @as(usize, m.object);
                if (obj_idx < _.exprs.len) {
                    switch (_.exprs[obj_idx]) {
                        .assign a => {
                            if (!a.has_op) {
                                if (found := _.findMemberUnder(a.value, m.name)) return found == member;
                                return false;
                            }
                        },
                        else => {},
                    }
                }
                return false;
            },
            else => return false,
        }
    }

    fn findVariableFilledWithMember(test_expr: u32, member: BuiltinId): u32? {
        const idx = @as(usize, test_expr);
        if (idx >= _.exprs.len) return null;
        switch (_.exprs[idx]) {
            .binary b => {
                const right_runs = b.op != .logical_and && b.op != .logical_or && b.op != .nullish;
                const operands: [2]u32? = [ b.left, if (right_runs) b.right else null ];
                for (opt of operands) {
                    const op_id = opt ?? continue;
                    const op_idx = @as(usize, op_id);
                    if (op_idx >= _.exprs.len) continue;
                    switch (_.exprs[op_idx]) {
                        .assign a => {
                            if (!a.has_op) {
                                if (sym := _.findVariableNamed(a.target)) {
                                    if (_.readsMember(a.value, member, null)) return sym;
                                }
                            }
                        },
                        else => {},
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    fn leavesVariableFilled(test_expr: u32, member: BuiltinId, variable: u32): bool {
        let cur = test_expr;
        while (@as(usize, cur) < _.exprs.len) {
            switch (_.exprs[@as(usize, cur)]) {
                .binary b => {
                    const ok_op = b.op == .logical_and || b.op == .logical_or ||
                        b.op == .nullish || b.op == .eq_eq_eq || b.op == .not_eq_eq;
                    if (!ok_op) break;
                    if (!_.leavesVariableFilled(b.right, member, variable)) return false;
                    cur = b.left;
                },
                else => break,
            }
        }
        const idx = @as(usize, cur);
        if (idx >= _.exprs.len) return false;
        return switch (_.exprs[idx]) {
            .ident => _.findVariableNamed(cur) != null,
            .this_expr, .null_lit, .true_lit, .false_lit, .number_lit, .string_lit, .bigint_lit => true,
            .unary u => switch (u.op) {
                .not_op, .typeof_op, .void_op => _.leavesVariableFilled(u.operand, member, variable),
                .other => false,
            },
            .assign a => blk: {
                if (a.has_op) break :blk false;
                if (stored := _.findVariableNamed(a.target)) {
                    if (stored == variable) break :blk _.readsMember(a.value, member, null);
                    break :blk _.leavesVariableFilled(a.value, member, variable);
                }
                break :blk false;
            },
            else => false,
        };
    }

    fn isMemberBesideWhatSaysMissing(value: u32, with_expr: u32, member: BuiltinId, filled: u32?): bool {
        const v_idx = @as(usize, value);
        const w_idx = @as(usize, with_expr);
        if (v_idx >= _.exprs.len || w_idx >= _.expr_consts.len) return false;
        const c = _.expr_consts[w_idx];
        switch (_.exprs[v_idx]) {
            .unary u => {
                if (u.op == .typeof_op) {
                    switch (c) {
                        .string_val atom => return atom == KNOWN_UNDEFINED_ATOM && _.readsMember(u.operand, member, filled),
                        else => {},
                    }
                }
            },
            else => {},
        }
        return switch (c) {
            .undefined_val, .null_val => _.readsMember(value, member, filled),
            else => false,
        };
    }

    fn findAnswerOfSingleTest(test_expr: u32, member: BuiltinId, filled: u32?): bool? {
        if (_.readsMember(test_expr, member, filled)) return true;
        const idx = @as(usize, test_expr);
        if (idx >= _.exprs.len) return null;
        return switch (_.exprs[idx]) {
            .unary u => blk: {
                if (u.op != .not_op) break :blk null;
                if (inner := _.findAnswerWhereMemberIsThere(u.operand, member, filled)) break :blk !inner;
                break :blk null;
            },
            .binary b => blk: {
                if (b.op == .eq_eq || b.op == .eq_eq_eq || b.op == .not_eq || b.op == .not_eq_eq) {
                    const says_missing =
                        _.isMemberBesideWhatSaysMissing(b.left, b.right, member, filled) ||
                        _.isMemberBesideWhatSaysMissing(b.right, b.left, member, filled);
                    if (!says_missing) break :blk null;
                    break :blk b.op == .not_eq || b.op == .not_eq_eq;
                }
                if (b.op == .in_op) {
                    const l_idx = @as(usize, b.left);
                    if (l_idx < _.expr_consts.len) {
                        switch (_.expr_consts[l_idx]) {
                            .string_val name => {
                                if (found := _.findMemberUnder(b.right, name)) {
                                    if (found == member) break :blk true;
                                }
                            },
                            else => {},
                        }
                    }
                }
                break :blk null;
            },
            else => null,
        };
    }

    fn findAnswerWhereMemberIsThere(test_expr: u32, member: BuiltinId, filled: u32?): bool? {
        let row: [16]RowItem = undefined;
        let row_len: usize = 0;
        let first = test_expr;
        while (@as(usize, first) < _.exprs.len && row_len < row.len) {
            switch (_.exprs[@as(usize, first)]) {
                .binary b => {
                    if (b.op != .logical_and && b.op != .logical_or) break;
                    row[row_len] = RowItem{ op: b.op, left: b.left, right: b.right };
                    row_len += 1;
                    first = b.left;
                },
                else => break,
            }
        }
        let answer: bool? = _.findAnswerOfSingleTest(first, member, filled);
        while (row_len > 0) {
            row_len -= 1;
            const item = row[row_len];
            let next_filled: u32? = _.findVariableFilledWithMember(item.left, member);
            if (next_filled == null) next_filled = filled;
            if (v := next_filled) {
                if (!_.leavesVariableFilled(item.left, member, v)) next_filled = null;
            }
            const behind = _.findAnswerWhereMemberIsThere(item.right, member, next_filled);
            const settles = item.op == .logical_or;
            if (a := answer) {
                if (a == settles) {
                    answer = settles;
                } else if (b := behind) {
                    answer = if (b == settles) settles else !settles;
                } else {
                    answer = null;
                }
            } else if (b := behind) {
                answer = if (b == settles) settles else null;
            } else {
                answer = null;
            }
        }
        return answer;
    }

    pub fn isBehindTestThatFindsMemberMissing(write: u32, member: BuiltinId): bool {
        let node = NodeRef{ expr: write };
        while (true) {
            const parent = switch (node) {
                .expr e => if (@as(usize, e) < _.expr_parents.len) _.expr_parents[@as(usize, e)] else ParentRef.none,
                .stmt s => if (@as(usize, s) < _.stmt_parents.len) _.stmt_parents[@as(usize, s)] else ParentRef.none,
            };
            let guarded: GuardedTest? = null;
            switch (parent) {
                .expr p => switch (node) {
                    .expr sub => {
                        const p_idx = @as(usize, p);
                        if (p_idx < _.exprs.len) {
                            switch (_.exprs[p_idx]) {
                                .cond c => {
                                    if (sub == c.yes) guarded = GuardedTest{ test_expr: c.test_expr, answer: false };
                                    if (sub == c.no) guarded = GuardedTest{ test_expr: c.test_expr, answer: true };
                                },
                                .binary b => {
                                    if (sub == b.right && (b.op == .logical_or || b.op == .nullish)) {
                                        guarded = GuardedTest{ test_expr: b.left, answer: true };
                                    } else if (sub == b.right && b.op == .logical_and) {
                                        guarded = GuardedTest{ test_expr: b.left, answer: false };
                                    }
                                },
                                else => {},
                            }
                        }
                    },
                    .stmt => {},
                },
                .stmt p => switch (node) {
                    .stmt sub => {
                        const p_idx = @as(usize, p);
                        if (p_idx < _.stmts.len) {
                            switch (_.stmts[p_idx]) {
                                .if_stmt i => {
                                    if (sub == i.yes) guarded = GuardedTest{ test_expr: i.test_expr, answer: false };
                                    if (no_id := i.no) {
                                        if (sub == no_id) guarded = GuardedTest{ test_expr: i.test_expr, answer: true };
                                    }
                                },
                                .other => {},
                            }
                        }
                    },
                    .expr => {},
                },
                .none => return false,
            }
            if (g := guarded) {
                if (ans := _.findAnswerWhereMemberIsThere(g.test_expr, member, null)) {
                    if (ans == g.answer) return true;
                }
            }
            node = switch (parent) {
                .expr p => NodeRef{ expr: p },
                .stmt p => NodeRef{ stmt: p },
                .none => return false,
            };
        }
    }
}
