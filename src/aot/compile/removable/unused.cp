// Source: bun-v1.5.0 src/aot/compile/removable/unused.rs | Eco: decouple

pub const ExprId = u32;
pub const StmtId = u32;
pub const CallId = u32;
pub const JsxId = u32;
pub const PropId = u32;
pub const NO_EXPR: ExprId = std.math.maxInt(u32);
pub const NO_STMT: StmtId = std.math.maxInt(u32);

pub enum BinOp { Comma, EqEqEq, NotEqEq, EqEq, NotEq, Lt, Gt, Le, Ge, And, Or, Nullish, Other }
pub enum UnOp { Void, Not, Typeof, Other }
pub enum PropKind { Normal, Spread }

pub struct BinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct UnaryData { op: UnOp, operand: ExprId }
pub struct CondData { test_expr: ExprId, yes: ExprId, no: ExprId }
pub struct AssignData { op: BinOp?, target: ExprId, value: ExprId }
pub struct CallNode { is_pure: bool, args: []const ExprId }
pub struct PropNode { kind: PropKind, is_computed: bool, value: ExprId }
pub struct JsxNode { tag: ExprId, attrs: []const PropId, children: []const ExprId }
pub struct StmtMeta { kind: StmtKind, parent_stmt: StmtId?, never_runs: bool }

pub union(enum) ExprKind {
    Missing, This, Null, True, False, Number, String, BigInt, Fn, ImportMeta, JsxText, Regex,
    Ident, Dot, Index, Spread: ExprId,
    Binary: BinaryData, Unary: UnaryData, Cond: CondData,
    Call: CallId, New: CallId, Jsx: JsxId,
    Array: []const ExprId, Object: []const PropId, Assign: AssignData,
    Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Instantiation: ExprId, As: ExprId,
    Other,
}

pub union(enum) StmtKind {
    Expr: ExprId,
    If: struct { test_expr: ExprId, no: StmtId, no_is_removed: bool },
    While: ExprId,
    For: struct { init: StmtId, test_expr: ExprId },
    ForInOrOf: StmtId,
    Other,
}

pub struct ExprMeta {
    kind: ExprKind,
    is_dead: bool,
    decided_removable: bool?,
    is_literal: bool,
    is_global_single_path: bool,
    has_import_site: bool,
    ident_removable: bool,
    ident_initialized: bool,
    member_removable: bool,
}

pub struct Simplified {
    in_part: std.array_list.Managed(ExprId),
    regexp_literals: std.array_list.Managed(ExprId),

    static fn init(allocator: std.mem.Allocator): Simplified {
        return Simplified{
            in_part: std.array_list.Managed(ExprId).init(allocator),
            regexp_literals: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() { _.in_part.deinit(); _.regexp_literals.deinit(); }
}

fn sort_and_dedup(list: *std.array_list.Managed(ExprId)) {
    const empty_ctx: void = undefined;
    std.mem.sort(ExprId, list.items, empty_ctx, std.sort.asc(ExprId));
    let write_i: usize = 0;
    for (v of list.items) {
        if (write_i == 0 || list.items[write_i - 1] != v) { list.items[write_i] = v; write_i += 1; }
    }
    list.items.len = write_i;
}

pub struct UnusedContext {
    ignores_pure_annotations: bool,
    jsx_has_side_effects: bool,
    exprs: []const ExprMeta,
    stmts: []const StmtMeta,
    calls: []const CallNode,
    props: []const PropNode,
    jsx_nodes: []const JsxNode,

    fn skip_type_assertions(initial: ExprId): ExprId {
        let cur = initial;
        while (true) {
            switch (_.exprs[cur].kind) {
                .Satisfies, .AsConst, .NonNull, .Instantiation, .As => |inner| cur = inner,
                else => return cur,
            }
        }
    }

    fn is_in_loop_head(statement: StmtId): bool {
        const parent = _.stmts[statement].parent_stmt ?? return false;
        return switch (_.stmts[parent].kind) {
            .For => |f| f.init == statement,
            .ForInOrOf => |left| left == statement,
            else => false,
        };
    }

    fn simplify_unused_expressions(allocator: std.mem.Allocator): Simplified! {
        let simplified = Simplified.init(allocator);
        errdefer simplified.~init();
        let si: usize = 0;
        while (si < _.stmts.len) : (si += 1) {
            const stmt_id: StmtId = @intCast(si);
            const meta = _.stmts[si];
            if (meta.kind == .Expr && !meta.never_runs && !_.is_in_loop_head(stmt_id)) {
                * = _.simplify_unused(meta.kind.Expr, &simplified)?;
            }
        }
        let ei: usize = 0;
        while (ei < _.exprs.len) : (ei += 1) {
            const meta = _.exprs[ei];
            if (meta.kind == .Cond && !meta.is_dead) {
                const c = meta.kind.Cond;
                if (_.exprs[c.yes].is_dead || _.exprs[c.no].is_dead) {
                    * = _.simplify_unused(c.test_expr, &simplified)?;
                }
            }
        }
        return simplified;
    }

    fn find_simplified_expressions(allocator: std.mem.Allocator): (std.array_list.Managed(ExprId))! {
        let has_pure_call = false;
        for (c of _.calls) { if (c.is_pure) { has_pure_call = true; break; } }
        const has_marks = !_.ignores_pure_annotations
            && (has_pure_call || (!_.jsx_has_side_effects && _.jsx_nodes.len > 0));
        if (!has_marks) return std.array_list.Managed(ExprId).init(allocator);
        let simplified = _.simplify_unused_expressions(allocator)?;
        defer simplified.regexp_literals.deinit();
        sort_and_dedup(&simplified.in_part);
        return move simplified.in_part;
    }

    fn skip_operands_that_never_run(expression: ExprId): ExprId {
        let current = _.skip_type_assertions(expression);
        while (_.exprs[current].kind == .Binary) {
            const bin = _.exprs[current].kind.Binary;
            if ((bin.op == .Or || bin.op == .Nullish) && _.exprs[bin.right].is_dead) {
                current = _.skip_type_assertions(bin.left);
            } else {
                break;
            }
        }
        return current;
    }

    fn find_regexp_literal(expression: ExprId): ExprId? {
        const value = _.skip_operands_that_never_run(expression);
        if (_.exprs[value].kind == .Regex) return value;
        return null;
    }

    fn is_written_as_object(expression: ExprId): bool {
        const k = _.exprs[_.skip_operands_that_never_run(expression)].kind;
        return k == .Regex || k == .Fn || k == .Array || k == .Object;
    }

    fn simplify_unused_if_nothing_is_left(expression: ExprId, simplified: *Simplified)! {
        const found_before = simplified.regexp_literals.items.len;
        if (!_.simplify_unused(expression, simplified)?) {
            simplified.regexp_literals.items.len = found_before;
        }
    }

    fn find_regexp_literals_left_out(allocator: std.mem.Allocator): (std.array_list.Managed(ExprId))! {
        let simplified = _.simplify_unused_expressions(allocator)?;
        defer simplified.in_part.deinit();
        for (stmt of _.stmts) {
            switch (stmt.kind) {
                .If => |inf| {
                    if (_.is_written_as_object(inf.test_expr) && (inf.no == NO_STMT || inf.no_is_removed)) {
                        * = _.simplify_unused(inf.test_expr, &simplified)?;
                    }
                },
                .While => |t| {
                    if (t != NO_EXPR) {
                        if (lit := _.find_regexp_literal(t)) simplified.regexp_literals.append(lit)?;
                    }
                },
                .For => |f| {
                    if (f.test_expr != NO_EXPR) {
                        if (lit := _.find_regexp_literal(f.test_expr)) simplified.regexp_literals.append(lit)?;
                    }
                },
                else => {},
            }
        }
        for (expr of _.exprs) {
            switch (expr.kind) {
                .Unary => |u| switch (u.op) {
                    .Void => _.simplify_unused_if_nothing_is_left(u.operand, &simplified)?,
                    .Not => {
                        if (_.is_written_as_object(u.operand)) _.simplify_unused_if_nothing_is_left(u.operand, &simplified)?;
                    },
                    .Typeof => {
                        if (lit := _.find_regexp_literal(u.operand)) simplified.regexp_literals.append(lit)?;
                    },
                    .Other => {},
                },
                .Binary => |bin| switch (bin.op) {
                    .And => {
                        if (lit := _.find_regexp_literal(bin.left)) simplified.regexp_literals.append(lit)?;
                    },
                    .Comma => {
                        let unused = bin.left;
                        if (_.exprs[bin.left].kind == .Binary && _.exprs[bin.left].kind.Binary.op == .Comma) {
                            unused = _.exprs[bin.left].kind.Binary.right;
                        }
                        * = _.simplify_unused(unused, &simplified)?;
                    },
                    else => {},
                },
                else => {},
            }
        }
        sort_and_dedup(&simplified.regexp_literals);
        return move simplified.regexp_literals;
    }

    fn simplify_all_unused(expressions: []const ExprId, simplified: *Simplified): bool! {
        let is_nothing_left = true;
        for (e of expressions) {
            if (!_.simplify_unused(e, simplified)?) is_nothing_left = false;
        }
        return is_nothing_left;
    }

    fn simplify_unused(initial: ExprId, simplified: *Simplified): bool! {
        let expression = initial;
        let is_right_removable = true;
        while (true) {
            if (decided := _.exprs[expression].decided_removable) return decided && is_right_removable;
            if (_.exprs[expression].kind != .Binary) {
                return _.simplify_unused_operand(expression, simplified)? && is_right_removable;
            }
            const bin = _.exprs[expression].kind.Binary;
            const is_short = bin.op == .And || bin.op == .Or || bin.op == .Nullish;
            let is_simplified = false;
            switch (bin.op) {
                .Comma, .EqEqEq, .NotEqEq => is_simplified = true,
                .EqEq, .NotEq, .Lt, .Gt, .Le, .Ge => {
                    is_simplified = _.is_primitive_whatever_it_does(bin.left)
                        && _.is_primitive_whatever_it_does(bin.right);
                },
                .And, .Or, .Nullish => is_simplified = _.simplify_unused(bin.right, simplified)?,
                .Other => is_simplified = false,
            }
            if (!is_simplified) return false;
            if (bin.op != .Comma) simplified.in_part.append(expression)?;
            if (!is_short) {
                if (!_.simplify_unused(bin.right, simplified)?) is_right_removable = false;
            }
            expression = bin.left;
        }
    }

    fn simplify_unused_operand(expression: ExprId, simplified: *Simplified): bool! {
        const meta = _.exprs[expression];
        return switch (meta.kind) {
            .Missing, .This, .Null, .True, .False, .Number, .String, .BigInt, .Fn, .ImportMeta, .JsxText => true,
            .Regex => { simplified.regexp_literals.append(expression)?; return true; },
            .Ident => meta.ident_removable,
            .Dot, .Index => meta.member_removable,
            .Cond => |c| {
                const pair: [2]ExprId = [ c.yes, c.no ];
                if (!_.simplify_all_unused(pair[0..], simplified)?) return false;
                simplified.in_part.append(expression)?;
                return _.simplify_unused(c.test_expr, simplified)?;
            },
            .Unary => |u| switch (u.op) {
                .Void, .Not => _.simplify_unused(u.operand, simplified)?,
                .Typeof => {
                    const name = _.skip_type_assertions(u.operand);
                    if (_.exprs[name].kind == .Ident) return _.exprs[name].ident_initialized;
                    if (_.exprs[name].is_global_single_path) return false;
                    simplified.in_part.append(expression)?;
                    return _.simplify_unused(u.operand, simplified)?;
                },
                .Other => false,
            },
            .Call, .New => |call_id| {
                const call = _.calls[call_id];
                if (!call.is_pure || _.ignores_pure_annotations || meta.has_import_site) return false;
                for (arg of call.args) { if (_.exprs[arg].kind == .Spread) return false; }
                simplified.in_part.append(expression)?;
                return _.simplify_all_unused(call.args, simplified)?;
            },
            .Jsx => |el| _.simplify_unused_element(expression, el, simplified)?,
            .Array => |items| {
                for (item of items) { if (_.exprs[item].kind == .Spread) return false; }
                simplified.in_part.append(expression)?;
                return _.simplify_all_unused(items, simplified)?;
            },
            .Object => |prop_ids| {
                let has_spread = false;
                for (pid of prop_ids) { if (_.props[pid].kind == .Spread) { has_spread = true; break; } }
                if (has_spread) {
                    const before = simplified.in_part.items.len;
                    for (pid of prop_ids) {
                        if (_.props[pid].kind != .Spread) * = _.simplify_unused(_.props[pid].value, simplified)?;
                    }
                    simplified.in_part.items.len = before;
                    return false;
                }
                simplified.in_part.append(expression)?;
                let all_ok = true;
                let has_computed = false;
                for (pid of prop_ids) {
                    const p = _.props[pid];
                    if (p.is_computed) has_computed = true;
                    if (!_.simplify_unused(p.value, simplified)?) all_ok = false;
                }
                return all_ok && !has_computed;
            },
            .Satisfies, .AsConst, .NonNull, .Instantiation => |inner| _.simplify_unused(inner, simplified)?,
            .As => |inner| {
                const listed = simplified.in_part.items.len;
                const literals = simplified.regexp_literals.items.len;
                const is_nothing_left = _.simplify_unused(inner, simplified)?;
                if (simplified.in_part.items.len == listed) {
                    simplified.regexp_literals.items.len = literals;
                    return false;
                }
                simplified.in_part.append(expression)?;
                return is_nothing_left;
            },
            else => false,
        };
    }

    fn simplify_unused_element(expression: ExprId, element: JsxId, simplified: *Simplified): bool! {
        const node = _.jsx_nodes[element];
        if (_.ignores_pure_annotations || _.jsx_has_side_effects) return false;
        for (aid of node.attrs) { if (_.props[aid].kind == .Spread) return false; }
        simplified.in_part.append(expression)?;
        let ok = _.simplify_unused(node.tag, simplified)?;
        for (aid of node.attrs) {
            if (!_.simplify_unused(_.props[aid].value, simplified)?) ok = false;
        }
        if (!_.simplify_all_unused(node.children, simplified)?) ok = false;
        return ok;
    }

    fn is_primitive_whatever_it_does(initial: ExprId): bool {
        let expression = initial;
        while (true) {
            expression = _.skip_type_assertions(expression);
            if (_.exprs[expression].is_literal) return true;
            if (_.exprs[expression].kind != .Binary) return _.is_primitive_operand(expression);
            const bin = _.exprs[expression].kind.Binary;
            switch (bin.op) {
                .And, .Or, .Nullish => {
                    if (!_.is_primitive_whatever_it_does(bin.right)) return false;
                    expression = bin.left;
                },
                .Comma => expression = bin.right,
                else => return true,
            }
        }
    }

    fn is_primitive_operand(expression: ExprId): bool {
        return switch (_.exprs[expression].kind) {
            .Unary => true,
            .Assign => |a| if (op := a.op)
                if (op == .And || op == .Or || op == .Nullish)
                    _.is_primitive_whatever_it_does(a.target) && _.is_primitive_whatever_it_does(a.value)
                else
                    true
            else
                false,
            .Cond => |c| _.is_primitive_whatever_it_does(c.yes) && _.is_primitive_whatever_it_does(c.no),
            else => false,
        };
    }
}
