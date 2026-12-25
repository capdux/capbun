// Source: bun-v1.5.0 src/format/js/settled/parser/expression.rs | Eco: standalone
//! Expression, function, parameter, binding pattern, and arrow-function parsing.

import tree_mod from "../tree.cp";
import lexer_mod from "../lexer.cp";
import parens_mod from "../emit/parentheses.cp";
import pmod from "./mod.cp";

pub const Id = tree_mod.Id;
pub const NONE = tree_mod.NONE;
pub const K = tree_mod.K;
pub const T = tree_mod.TokenKind;
pub const Flag = tree_mod.Flag;
pub const Node = tree_mod.Node;
pub const Side = tree_mod.Side;
pub const Ctx = pmod.Ctx;
pub const Gap = pmod.Gap;
pub const Name = pmod.Name;
pub const ArrowParentheses = pmod.ArrowParentheses;
pub const Parser = pmod.Parser;

/// How tightly an operator binds. Only the order matters.
pub enum Precedence: u8 {
    Comma,
    NullishCoalescing,
    LogicalOr,
    LogicalAnd,
    BitwiseOr,
    BitwiseXor,
    BitwiseAnd,
    Equals,
    Compare,
    Shift,
    Add,
    Multiply,
    Exponentiation,
}

pub fn precedence(tok: T): Precedence? {
    return switch (tok) {
        .QuestionQuestion => .NullishCoalescing,
        .BarBar => .LogicalOr,
        .AmpAmp => .LogicalAnd,
        .Bar => .BitwiseOr,
        .Caret => .BitwiseXor,
        .Amp => .BitwiseAnd,
        .EqEq, .BangEq, .EqEqEq, .BangEqEq => .Equals,
        .Lt, .Gt, .LtEq, .GtEq, .In, .Instanceof, .As, .Satisfies => .Compare,
        .Shl, .Shr, .UShr => .Shift,
        .Plus, .Minus => .Add,
        .Star, .Slash, .Percent => .Multiply,
        .StarStar => .Exponentiation,
        else => null,
    };
}

enum MetaProperty: u8 { ImportMeta, NewTarget }

/// Whose parameters are being parsed.
pub enum Owner: u8 { Function, Method, Arrow, Constructor, Signature }

pub struct KeyResult { key: Id = NONE, flags: u32 = 0 }
pub struct PrefixResult { op: T = .Unknown, flags: u32 = 0 }
pub struct SignatureResult { type_params: Id = NONE, params: Id = NONE, return_type: Id = NONE }
pub struct TryArrowResult { ok: bool = false, id: Id = NONE }

pub const VoidParserFn = *const fn (*!?, *Parser) void;
pub const U32ParserFn = *const fn (*!?, *Parser) u32;
pub const OptIdFn = *const fn (*!?, *Parser) Id?;
pub const U32OptIdFn = *const fn (*!?, *Parser, u32) Id?;
pub const U32U32OptIdFn = *const fn (*!?, *Parser, u32, u32) Id?;
pub const OptU32Fn = *const fn (*!?, *Parser) u32?;
pub const IdBoolFn = *const fn (*!?, *Parser, Id) bool;
pub const BlockFn = *const fn (*!?, *Parser, K) Id?;
pub type SubstFn = *const fn (*ExpressionParser, *Parser) Id?;

pub struct ExpressionHooks {
    ctx: *!? = null,
    rescan_greater_than_fn: VoidParserFn? = null,
    rescan_regex_fn: VoidParserFn? = null,
    rescan_template_fn: VoidParserFn? = null,
    lexer_wasted_fn: U32ParserFn? = null,
    type_in_expression_fn: OptIdFn? = null,
    type_arguments_fn: OptIdFn? = null,
    optional_type_parameters_fn: U32OptIdFn? = null,
    return_type_fn: OptIdFn? = null,
    optional_type_annotation_fn: OptIdFn? = null,
    class_fn: U32U32OptIdFn? = null,
    decorators_fn: OptIdFn? = null,
    modifiers_fn: OptU32Fn? = null,
    jsx_expression_fn: OptIdFn? = null,
    block_without_labels_fn: BlockFn? = null,
    may_be_class_function_fn: IdBoolFn? = null,
    check_classes_in_call_fn: IdBoolFn? = null,
}

fn exprSubstCb(ep: *ExpressionParser, p: *Parser): Id? {
    return ep.expression(p);
}

fn endsWithBytes(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return std.mem.eql(u8, haystack[haystack.len - suffix.len..], suffix);
}

fn binaryOperandGetsParens(op: T, n: Node, side: Side): bool {
    return switch (n.kind) {
        .Binary, .Logical => parens_mod.operandNeedsParentheses(op, n.op, side),
        .As, .Satisfies, .Await => true,
        .Unary => side == .Left && (op == .In || op == .Instanceof),
        else => false,
    };
}

fn condChildGetsParens(p: *Parser, id: Id): bool {
    const n = p.node(id);
    return n.kind == .As || n.kind == .Satisfies || n.op == .QuestionQuestion;
}

pub struct ExpressionParser {
    hooks: ExpressionHooks = ExpressionHooks{},

    fn lexerWasted(p: *Parser): u32 {
        if (f := _.hooks.lexer_wasted_fn) return f(_.hooks.ctx, p);
        return 0;
    }

    fn mayBeClassFunction(p: *Parser, callee: Id): bool {
        if (f := _.hooks.may_be_class_function_fn) return f(_.hooks.ctx, p, callee);
        return false;
    }

    fn expression(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const tok = p.token();
        const first_opt = _.assignment(p);
        if (first_opt == null) return null;
        if (p.token() != .Comma) return first_opt;
        p.unsureIf(tok == .OpenBrace || tok == .Function || tok == .Class || tok == .Async);
        const base = p.listBase();
        p.push(first_opt.?);
        while (p.eat(.Comma)) {
            const next_opt = _.assignment(p);
            if (next_opt == null) return null;
            p.push(next_opt.?);
        }
        return p.addList(.Seq, 0, start_pos, base);
    }

    fn expressionInBrackets(*_, p: *Parser): Id? {
        if (!p.enter()) return null;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        const res = _.expression(p);
        p.ctx = outer;
        if (res == null) return null;
        p.leave();
        return res;
    }

    fn assignmentInBrackets(*_, p: *Parser): Id? {
        if (!p.enter()) return null;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        const res = _.assignment(p);
        p.ctx = outer;
        if (res == null) return null;
        p.leave();
        return res;
    }

    fn assignment(*_, p: *Parser): Id? {
        const start_pos = p.start();
        let head: Id = NONE;
        const tok = p.token();
        if (tok == .Ident) { head = p.leaf(.Ident); }
        else if (tok == .Str) {
            const s_opt = p.string();
            if (s_opt == null) return null;
            head = s_opt.?;
        }
        else if (tok == .Num) { head = _.number(p); }
        else if (tok == .Null) { head = p.leaf(.Null); }
        else if (tok == .True || tok == .False) { head = p.leaf(.Bool); }
        else if (tok == .This) { head = p.leaf(.This); }
        else if (tok == .OpenBrace) {
            const o_opt = _.object(p);
            if (o_opt == null) return null;
            head = o_opt.?;
        }
        else if (tok == .OpenBracket) {
            const a_opt = _.array(p);
            if (a_opt == null) return null;
            head = a_opt.?;
        }
        else return _.otherAssignment(p, start_pos);

        if (p.token().endsExpression()) return head;
        const e1_opt = _.membersAndCalls(p, start_pos, head, true);
        if (e1_opt == null) return null;
        let e = e1_opt.?;
        if (p.token().endsExpression()) return e;
        if (!p.enter()) return null;
        const e2_opt = _.postfix(p, start_pos, e);
        if (e2_opt == null) return null;
        const e3_opt = _.binaryRest(p, start_pos, e2_opt.?, .Comma);
        if (e3_opt == null) return null;
        const e4_opt = _.assignmentRest(p, start_pos, e3_opt.?);
        if (e4_opt == null) return null;
        p.leave();
        return e4_opt;
    }

    fn otherAssignment(*_, p: *Parser, start_pos: u32): Id? {
        if (!p.enter()) return null;
        let arrow: Id = NONE;
        const tok = p.token();
        if (tok == .OpenParen || tok == .Lt || tok == .Async) {
            const tr = _.tryArrow(p, start_pos);
            if (!tr.ok) return null;
            arrow = tr.id;
        } else if (tok == .Yield) {
            const y_opt = _.yieldExpression(p, start_pos);
            if (y_opt == null) return null;
            arrow = y_opt.?;
        }
        let e: Id = NONE;
        if (arrow != NONE) {
            e = arrow;
        } else {
            const left_opt = _.binary(p, .Comma);
            if (left_opt == null) return null;
            const rest_opt = _.assignmentRest(p, start_pos, left_opt.?);
            if (rest_opt == null) return null;
            e = rest_opt.?;
        }
        p.leave();
        return e;
    }

    fn assignmentRest(*_, p: *Parser, start_pos: u32, left: Id): Id? {
        const tok = p.token();
        if (tok == .Question) return _.conditional(p, start_pos, left);
        if (tok == .Arrow) return _.arrowAfterName(p, start_pos, left, 0);
        if (tok.isAssignment()) {
            if (tok == .Eq) {
                if (!_.toTarget(p, left)) return null;
            } else {
                if (!_.isSimpleTarget(p, left)) return null;
            }
            p.passInfix();
            const right_opt = _.assignment(p);
            if (right_opt == null) return null;
            p.oddIf(p.node(left).has(Flag.TARGET));
            const id = p.add(.Assign, tok, 0, start_pos, [left, right_opt.?, NONE, NONE]);
            p.odd();
            return id;
        }
        return left;
    }

    fn conditional(*_, p: *Parser, start_pos: u32, test_id: Id): Id? {
        p.passInfix();
        const outer = p.ctx;
        p.ctx = (outer & ~Ctx.NO_IN) | Ctx.BEFORE_COLON;
        const yes_opt = _.assignment(p);
        p.ctx = outer;
        if (yes_opt == null) return null;
        const yes = yes_opt.?;
        if (!p.eatInfix(.Colon)) return null;
        const no_opt = _.assignment(p);
        if (no_opt == null) return null;
        const no = no_opt.?;
        p.oddIf(
            condChildGetsParens(p, test_id)
                || condChildGetsParens(p, yes)
                || condChildGetsParens(p, no)
                || p.kind(test_id) == .Await
                || p.kind(yes) == .Cond
        );
        return p.add(.Cond, .Unknown, 0, start_pos, [test_id, yes, no, NONE]);
    }

    fn yieldExpression(*_, p: *Parser, start_pos: u32): Id? {
        if (!p.has(Ctx.YIELD)) return null;
        p.next();
        let flags: u32 = 0;
        let argument: Id = NONE;
        if (!p.newlineBefore()) {
            if (p.eat(.Star)) flags = Flag.STAR;
            const tok = p.token();
            const ends = tok == .CloseParen || tok == .CloseBracket || tok == .CloseBrace
                || tok == .Comma || tok == .Semicolon || tok == .Colon || tok == .Eof;
            if (flags != 0 || !ends) {
                const arg_opt = _.assignment(p);
                if (arg_opt == null) return null;
                argument = arg_opt.?;
            }
        }
        return p.add(.Yield, .Unknown, flags, start_pos, [argument, NONE, NONE, NONE]);
    }

    fn isSimpleTarget(p: *Parser, id_in: Id): bool {
        let id = id_in;
        while (true) {
            const n = p.node(id);
            switch (n.kind) {
                .Ident => return n.op != .Eval && n.op != .Arguments,
                .Dot, .Index => return !n.has(Flag.CHAIN),
                .NonNull => { id = n.a; },
                .As, .Satisfies => {
                    if (n.has(Flag.PARENS)) { id = n.a; } else return false;
                },
                else => return false,
            }
        }
    }

    /// `id` turns out to be the left side of an assignment.
    fn toTarget(*_, p: *Parser, id: Id): bool {
        const n = p.node(id);
        if (n.kind != .Array && n.kind != .Object) {
            return _.isSimpleTarget(p, id);
        }
        if (n.has(Flag.PARENS)) return false;
        p.flag(id, Flag.TARGET | Flag.ODD);
        const count: usize = @intCast(n.len);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const items = p.tree.listOf(n);
            if (i >= items.len) return false;
            const item = items[i];
            const child = p.node(item);
            if (child.kind == .Hole) {
                // ok
            } else if (child.kind == .Spread) {
                const is_last = (i + 1 == count) && !n.has(Flag.TRAILING_COMMA);
                const ca_kind = p.kind(child.a);
                const is_nested = ca_kind == .Array || ca_kind == .Object;
                if (!is_last || (is_nested && n.kind == .Object)) return false;
                p.flag(item, Flag.TARGET | Flag.ODD);
                if (!_.toTarget(p, child.a)) return false;
            } else if (child.kind == .Prop) {
                p.flag(item, Flag.TARGET | Flag.ODD);
                if (child.op == .Colon) {
                    if (!_.toTargetWithDefault(p, child.b)) return false;
                } else if (child.op == .Ident && child.b != NONE) {
                    p.shorthand_defaults -= 1;
                } else if (child.op == .Ident) {
                    if (!_.isSimpleTarget(p, child.a)) return false;
                } else return false;
            } else {
                if (!_.toTargetWithDefault(p, item)) return false;
            }
        }
        return true;
    }

    fn toTargetWithDefault(*_, p: *Parser, id: Id): bool {
        const n = p.node(id);
        if (n.kind == .Assign) {
            p.flag(id, Flag.TARGET | Flag.ODD);
            return n.op == .Eq && !n.has(Flag.PARENS);
        }
        return _.toTarget(p, id);
    }

    fn binary(*_, p: *Parser, min: Precedence): Id? {
        const start_pos = p.start();
        let left: Id = NONE;
        if (p.token() == .PrivateName) {
            const name_opt = _.privateNameUse(p);
            if (name_opt == null) return null;
            if (p.token() != .In || @intFromEnum(min) >= @intFromEnum(Precedence.Compare) || p.has(Ctx.NO_IN)) {
                return null;
            }
            left = name_opt.?;
        } else {
            const u_opt = _.unary(p);
            if (u_opt == null) return null;
            left = u_opt.?;
        }
        return _.binaryRest(p, start_pos, left, min);
    }

    fn binaryRest(*_, p: *Parser, start_pos: u32, left_in: Id, min: Precedence): Id? {
        let left = left_in;
        let count: u32 = 0;
        while (true) {
            if (p.token() == .Gt) {
                if (f := _.hooks.rescan_greater_than_fn) f(_.hooks.ctx, p);
            }
            const op = p.token();
            const level_opt = precedence(op);
            if (level_opt == null) return left;
            const level = level_opt.?;
            if (@intFromEnum(level) <= @intFromEnum(min) && op != .StarStar) return left;
            if (!p.addLink(*count)) return null;
            if (op == .As || op == .Satisfies) {
                if (p.newlineBefore()) return left;
                if (!p.requireTypescript()) return null;
                p.passInfix();
                const lk = p.kind(left);
                p.oddIf(lk == .Binary || lk == .Await);
                let kind: K = .Satisfies;
                let ty: Id = NONE;
                if (op == .As && p.token() == .Const) {
                    kind = .As;
                    ty = p.leaf(.TypeKeyword);
                } else {
                    if (op == .As) kind = .As;
                    if (f := _.hooks.type_in_expression_fn) {
                        const ty_opt = f(_.hooks.ctx, p);
                        if (ty_opt == null) return null;
                        ty = ty_opt.?;
                    } else return null;
                }
                left = p.add2(kind, start_pos, left, ty);
                continue;
            }
            if (op == .In && p.has(Ctx.NO_IN)) return left;
            if (op == .In) p.unsureIf(p.has(Ctx.FOR_INIT));
            if (op == .StarStar) {
                const base = p.node(left);
                const is_unary = base.kind == .Unary || base.kind == .Await;
                if (is_unary && !base.has(Flag.PARENS)) return null;
            }
            p.passInfix();
            if (!p.enter()) return null;
            const right_opt = _.binary(p, level);
            if (right_opt == null) return null;
            const right = right_opt.?;
            p.leave();
            const ln = p.node(left);
            const rn = p.node(right);
            p.oddIf(
                binaryOperandGetsParens(op, ln, .Left)
                    || binaryOperandGetsParens(op, rn, .Right)
                    || op == .StarStar
            );
            const kind: K = if (@intFromEnum(level) <= @intFromEnum(Precedence.LogicalAnd)) .Logical else .Binary;
            if (op == .QuestionQuestion) {
                const l_mixed = ln.kind == .Logical && ln.op != op && !ln.has(Flag.PARENS);
                const r_mixed = rn.kind == .Logical && rn.op != op && !rn.has(Flag.PARENS);
                if (l_mixed || r_mixed) return null;
            }
            left = p.add(kind, op, 0, start_pos, [left, right, NONE, NONE]);
        }
    }

    fn unary(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const op = p.token();
        if (op == .Bang || op == .Tilde || op == .Plus || op == .Minus
            || op == .Typeof || op == .Void || op == .Delete)
        {
            const op_opt = _.operand(p);
            if (op_opt == null) return null;
            const operand_id = op_opt.?;
            p.oddIf(p.kind(operand_id) == .Await);
            if (op == .Delete) {
                const n = p.node(operand_id);
                const is_member = n.kind == .Index || (n.kind == .Dot && p.kind(n.b) != .PrivateName);
                p.unsureIf(!is_member);
            }
            return p.add(.Unary, op, 0, start_pos, [operand_id, NONE, NONE, NONE]);
        }
        if (op == .PlusPlus || op == .MinusMinus) {
            const op_opt = _.operand(p);
            if (op_opt == null) return null;
            const operand_id = op_opt.?;
            if (!_.isSimpleTarget(p, operand_id)) return null;
            return p.add(.Update, op, Flag.PREFIX, start_pos, [operand_id, NONE, NONE, NONE]);
        }
        if (op == .Await) {
            if (!p.has(Ctx.AWAIT)) return null;
            if (!p.has(Ctx.RETURN)) {
                p.is_module_without_module_syntax = p.is_module_without_module_syntax || !p.has_module_syntax;
                const pk = p.peek();
                const is_clear = pk.token.isIdentifier() || pk.token == .New || pk.token == .Import || pk.token == .This;
                const is_op = pk.token == .As || pk.token == .Satisfies || pk.token == .Of || pk.token == .Using;
                if (!is_clear || is_op || pk.newline_before) return null;
            }
            const op_opt = _.operand(p);
            if (op_opt == null) return null;
            return p.add1(.Await, start_pos, op_opt.?);
        }
        const lhs_opt = _.leftHandSide(p);
        if (lhs_opt == null) return null;
        return _.postfix(p, start_pos, lhs_opt.?);
    }

    fn postfix(*_, p: *Parser, start_pos: u32, operand_id: Id): Id? {
        const op = p.token();
        if ((op != .PlusPlus && op != .MinusMinus) || p.newlineBefore()) return operand_id;
        if (!_.isSimpleTarget(p, operand_id)) return null;
        p.pass(.None, .Open);
        return p.add(.Update, op, 0, start_pos, [operand_id, NONE, NONE, NONE]);
    }

    fn operand(*_, p: *Parser): Id? {
        if (p.token().isWord()) { p.passKeyword(); } else { p.passPrefix(); }
        if (!p.enter()) return null;
        const operand_opt = _.unary(p);
        if (operand_opt == null) return null;
        p.leave();
        return operand_opt;
    }

    fn leftHandSide(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const head_opt = _.primary(p);
        if (head_opt == null) return null;
        return _.membersAndCalls(p, start_pos, head_opt.?, true);
    }

    fn membersAndCalls(*_, p: *Parser, start_pos: u32, e_in: Id, allows_calls: bool): Id? {
        let e = e_in;
        let chain: u32 = 0;
        let count: u32 = 0;
        let calls: u32 = 0;
        while (true) {
            const tok = p.token();
            if (tok == .Dot) {
                p.pass(.None, .None);
                const name_opt = _.memberName(p, chain);
                if (name_opt == null) return null;
                e = p.add(.Dot, .Unknown, chain, start_pos, [e, name_opt.?, NONE, NONE]);
            } else if (tok == .OpenParen && allows_calls) {
                const c_opt = _.call(p, start_pos, e, NONE, chain, *calls);
                if (c_opt == null) return null;
                e = c_opt.?;
            } else if (tok == .OpenBracket) {
                const idx_opt = _.index(p, start_pos, e, chain);
                if (idx_opt == null) return null;
                e = idx_opt.?;
            } else if (tok == .Bang && !p.newlineBefore()) {
                if (!p.requireTypescript()) return null;
                p.unsureIf(p.kind(e) == .NonNull);
                p.pass(.None, .Open);
                e = p.add1(.NonNull, start_pos, e);
            } else if (tok == .QuestionDot) {
                if (!allows_calls) return null;
                p.pass(.None, .None);
                chain = Flag.CHAIN;
                const flags = Flag.CHAIN | Flag.OPTIONAL;
                if (p.token() == .OpenParen) {
                    const c_opt = _.call(p, start_pos, e, NONE, flags, *calls);
                    if (c_opt == null) return null;
                    e = c_opt.?;
                } else if (p.token() == .OpenBracket) {
                    const idx_opt = _.index(p, start_pos, e, flags);
                    if (idx_opt == null) return null;
                    e = idx_opt.?;
                } else {
                    const name_opt = _.memberName(p, chain);
                    if (name_opt == null) return null;
                    e = p.add(.Dot, .Unknown, flags, start_pos, [e, name_opt.?, NONE, NONE]);
                }
            } else if (tok == .Template || tok == .TemplateHead) {
                if (chain != 0 || _.mayBeClassFunction(p, e)) return null;
                const tpl_opt = _.template(p, true);
                if (tpl_opt == null) return null;
                e = p.add(.Tagged, .Unknown, 0, start_pos, [e, NONE, tpl_opt.?, NONE]);
            } else if ((tok == .Lt || tok == .Shl) && p.start() > p.lx.at.prev_end) {
                if (_.mayBeTypeArguments(p)) return null;
                return e;
            } else if (tok == .Shl) {
                return null;
            } else if (tok == .Lt) {
                if (!allows_calls) return e;
                const ta_opt = _.typeArgumentsInExpression(p);
                if (ta_opt == null) return null;
                const type_args = ta_opt.?;
                const after = p.token();
                if (after == .OpenParen) {
                    const c_opt = _.call(p, start_pos, e, type_args, chain, *calls);
                    if (c_opt == null) return null;
                    e = c_opt.?;
                } else if ((after == .Template || after == .TemplateHead) && chain == 0) {
                    if (_.mayBeClassFunction(p, e)) return null;
                    const tpl_opt = _.template(p, true);
                    if (tpl_opt == null) return null;
                    e = p.add(.Tagged, .Unknown, 0, start_pos, [e, type_args, tpl_opt.?, NONE]);
                } else return null;
            } else return e;

            if (!p.addLink(*count)) return null;
        }
    }

    /// `calls` is the number of calls that `callee` starts with.
    fn call(*_, p: *Parser, start_pos: u32, callee: Id, type_args: Id, flags: u32, calls: *u32): Id? {
        const args_opt = _.arguments(p);
        if (args_opt == null) return null;
        const args = args_opt.?;
        calls.* += 1;
        const n = p.node(callee);
        if (n.kind == .Ident && (n.op == .Require || n.op == .Async)) {
            p.odd();
        } else if (n.kind == .Ident) {
            const s = p.slice(Name{ start: n.start, end: n.end });
            if (std.mem.eql(u8, s, "define") || std.mem.eql(u8, s, "inject")
                || std.mem.eql(u8, s, "fakeAsync") || std.mem.eql(u8, s, "waitForAsync"))
            {
                p.odd();
            } else if (std.mem.eql(u8, s, "graphql")) {
                _.mayHaveGraphql(p, args);
            }
        } else if (n.kind == .Call) {
            p.flag(callee, Flag.ODD);
            p.flag(n.c, Flag.ODD);
            p.odd();
        } else {
            p.oddIf(calls.* > 2);
        }
        const id = p.add(.Call, .Unknown, flags, start_pos, [callee, type_args, args, NONE]);
        if (p.has_tailwind) {
            if (f := _.hooks.check_classes_in_call_fn) {
                if (!f(_.hooks.ctx, p, id)) return null;
            }
        }
        return id;
    }

    fn mayHaveGraphql(*_, p: *Parser, args: Id) {
        const count: usize = @intCast(p.node(args).len);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const items = p.tree.list(args);
            const item: Id = if (i < items.len) items[i] else NONE;
            p.flag(item, Flag.ODD);
        }
        p.flag(args, Flag.ODD);
        p.odd();
    }

    fn typeArgumentsInExpression(*_, p: *Parser): Id? {
        let ta_opt: Id? = null;
        if (f := _.hooks.type_arguments_fn) { ta_opt = f(_.hooks.ctx, p); } else return null;
        if (ta_opt == null) return null;
        const prev_idx: usize = @intCast(p.lx.at.prev_end);
        if (prev_idx < p.lx.src.len) {
            const c = p.lx.src[prev_idx];
            if (c == '=' || c == '>') return null;
        }
        return ta_opt;
    }

    /// At a `<` or `<<` after a space. False if it's certain to be an operator.
    fn mayBeTypeArguments(*_, p: *Parser): bool {
        const less_than: usize = @intCast(p.start());
        let ends_early = false;
        if (p.token() == .Lt) {
            const saved_at = p.lx.at;
            let k: usize = 0;
            while (k < 8) : (k += 1) {
                if (ans := _.endsTypeArgumentsEarly(p)) {
                    ends_early = ans;
                    break;
                }
            }
            p.lx.at = saved_at;
        }
        return !ends_early && mayHaveEndOfTypeArguments(p.lx.src, less_than);
    }

    /// At the `<` or a `,`. `null` if a type and another comma follow.
    fn endsTypeArgumentsEarly(*_, p: *Parser): bool? {
        const is_first = p.token() == .Lt;
        p.next();
        const tok = p.token();
        if (tok == .CloseParen || tok == .CloseBracket || tok == .CloseBrace) return !is_first;
        if (tok == .Num || tok == .Str || tok == .This) {
            p.next();
        } else if (tok == .Minus && p.peek().token == .Num) {
            p.next();
            p.next();
        } else if (tok == .Ident) {
            p.next();
            while (p.eat(.Dot)) {
                if (!p.token().isWord()) return false;
                p.next();
            }
        } else return false;

        const next_tok = p.token();
        if (next_tok == .Comma) return null;
        if (next_tok == .Question) {
            p.next();
            const q = p.token();
            return q.isIdentifier() || switch (q) {
                .Str, .Num, .OpenBrace, .OpenBracket, .OpenParen, .Lt, .This, .Null,
                .True, .False, .Minus, .New, .Await, .Template, .TemplateHead => true,
                else => false,
            };
        }
        return switch (next_tok) {
            .AmpAmp, .BarBar, .CloseParen, .CloseBracket, .CloseBrace, .Semicolon,
            .Colon, .Eq, .OpenParen, .Dot, .QuestionDot, .Plus, .Minus, .Star, .Slash, .Percent => true,
            else => false,
        };
    }

    fn memberName(*_, p: *Parser, chain: u32): Id? {
        if (p.token() == .PrivateName && chain == 0) return _.privateNameUse(p);
        if (p.newlineBefore()) return null;
        return p.word();
    }

    fn privateNameUse(*_, p: *Parser): Id? {
        if (p.class_depth == 0) return null;
        p.buffers.private_uses.push(Name{ start: p.start(), end: p.lx.at.end });
        return p.leaf(.PrivateName);
    }

    fn index(*_, p: *Parser, start_pos: u32, obj: Id, flags: u32): Id? {
        p.pass(.None, .None);
        const idx_opt = _.expressionInBrackets(p);
        if (idx_opt == null) return null;
        if (!p.eatSuffix(.CloseBracket)) return null;
        return p.add(.Index, .Unknown, flags, start_pos, [obj, idx_opt.?, NONE, NONE]);
    }

    fn arguments(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        p.pass(.None, .None);
        if (p.eatSuffix(.CloseParen)) return p.add1(.Args, start_pos, NONE);
        if (!p.enter()) return null;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        let flags: u32 = 0;
        let ok = true;
        if (!p.eatSuffix(.CloseParen)) {
            while (true) {
                const el_opt = _.element(p);
                if (el_opt == null) { ok = false; break; }
                p.push(el_opt.?);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(.None, .CloseParen, .Open)) { ok = false; }
                    break;
                }
                if (p.eat(.CloseParen)) {
                    p.odd();
                    flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        p.ctx = outer;
        if (!ok) return null;
        p.leave();
        const stack_slice = p.buffers.stack.slice();
        if (base > stack_slice.len) return null;
        p.oddIf(p.tree.isFunctionComposition(stack_slice[base..]));
        return p.addList(.Args, flags, start_pos, base);
    }

    fn element(*_, p: *Parser): Id? {
        if (p.token() != .DotDotDot) return _.assignment(p);
        const start_pos = p.start();
        p.passPrefix();
        const arg_opt = _.spreadArgument(p);
        if (arg_opt == null) return null;
        return p.add1(.Spread, start_pos, arg_opt.?);
    }

    fn spreadArgument(*_, p: *Parser): Id? {
        const arg_opt = _.assignment(p);
        if (arg_opt == null) return null;
        const arg = arg_opt.?;
        const ak = p.kind(arg);
        p.oddIf(ak == .Binary || ak == .Logical || ak == .As || ak == .Satisfies
            || ak == .Await || ak == .Yield || ak == .Cond);
        return arg;
    }

    fn primary(*_, p: *Parser): Id? {
        return switch (p.token()) {
            .Ident => p.leaf(.Ident),
            .Str => p.string(),
            .Num => _.number(p),
            .This => p.leaf(.This),
            .Null => p.leaf(.Null),
            .True, .False => p.leaf(.Bool),
            .OpenBrace => _.object(p),
            .OpenBracket => _.array(p),
            .OpenParen => _.parenthesized(p),
            else => _.lessCommonPrimary(p, p.token()),
        };
    }

    fn number(*_, p: *Parser): Id {
        const id = p.leaf(.Num);
        const tok = p.token();
        p.oddIf(tok == .Dot || tok == .QuestionDot || tok == .OpenBracket);
        return id;
    }

    fn lessCommonPrimary(*_, p: *Parser, tok: T): Id? {
        const start_pos = p.start();
        if (tok == .BigInt) return p.leaf(.BigInt);
        if (tok == .Template || tok == .TemplateHead) return _.template(p, false);
        if (tok == .Slash || tok == .SlashEq) {
            if (f := _.hooks.rescan_regex_fn) f(_.hooks.ctx, p);
            if (p.token() != .Regex || _.lexerWasted(p) >= p.budget) return null;
            return p.leaf(.Regex);
        }
        if (tok == .Function) return _.function(p, start_pos, 0);
        if (tok == .Async) {
            const pk = p.peek();
            if (pk.token == .Function && !pk.newline_before) {
                p.next();
                return _.function(p, start_pos, Flag.ASYNC);
            }
            return p.leaf(.Ident);
        }
        if (tok == .Class) {
            if (f := _.hooks.class_fn) return f(_.hooks.ctx, p, start_pos, 0);
            return null;
        }
        if (tok == .New) return _.newExpression(p, start_pos);
        if (tok == .Lt && p.language.hasJsx()) {
            if (f := _.hooks.jsx_expression_fn) return f(_.hooks.ctx, p);
            return null;
        }
        if (tok == .Super) {
            const id = p.leaf(.Super);
            const after = p.token();
            const is_allowed = if (after == .OpenParen) p.has(Ctx.SUPER_CALL)
                else if (after == .Dot) p.has(Ctx.SUPER_MEMBER) && p.peek().token.isWord()
                else if (after == .OpenBracket) p.has(Ctx.SUPER_MEMBER)
                else false;
            return if (is_allowed) id else null;
        }
        if (tok == .Import) return _.importExpression(p, start_pos);
        if (tok == .Arguments && !p.has(Ctx.NO_ARGUMENTS)) return p.leaf(.Ident);
        if (tok.isIdentifier()) return p.leaf(.Ident);
        return null;
    }

    fn parenthesized(*_, p: *Parser): Id? {
        p.next();
        const start_pos = p.start();
        const tok = p.token();
        const e_opt = _.expressionInBrackets(p);
        if (e_opt == null) return null;
        const e = e_opt.?;
        if (!p.expect(.CloseParen)) return null;
        p.flag(e, Flag.PARENS | Flag.ODD);
        if (tok == .OpenBrace || tok == .Function || tok == .Class || tok == .Async) {
            let left = p.node(e).a;
            while (left != NONE && p.node(left).start == start_pos) {
                p.flag(left, Flag.ODD);
                left = p.node(left).a;
            }
        }
        return e;
    }

    fn metaProperty(*_, p: *Parser, start_pos: u32, meta: MetaProperty): Id? {
        const name: []const u8 = if (meta == .ImportMeta) "meta" else "target";
        const expected_len: usize = if (meta == .ImportMeta) 11 else 10;
        if (!p.eatBetween(.None, .Dot, .None)) return null;
        if (!std.mem.eql(u8, p.slice(Name{ start: p.start(), end: p.lx.at.end }), name)) return null;
        p.next();
        if (!p.has_module_syntax && meta == .ImportMeta) p.is_module_without_module_syntax = true;
        const id = p.add1(.Meta, start_pos, NONE);
        if ((@as(usize, @intCast(p.node(id).end - start_pos))) != expected_len) return null;
        return id;
    }

    fn importExpression(*_, p: *Parser, start_pos: u32): Id? {
        p.next();
        if (p.token() != .OpenParen) {
            if (!p.language.allowsModuleSyntax()) return null;
            return _.metaProperty(p, start_pos, .ImportMeta);
        }
        const args_opt = _.arguments(p);
        if (args_opt == null) return null;
        const args = args_opt.?;
        const list = p.tree.list(args);
        if (list.len != 1 && list.len != 2) return null;
        for (it of list) {
            const k = p.kind(it);
            if (k == .Spread || k == .Jsx) return null;
        }
        return p.add(.ImportCall, .Unknown, 0, start_pos, [NONE, NONE, args, NONE]);
    }

    fn newExpression(*_, p: *Parser, start_pos: u32): Id? {
        p.passKeyword();
        if (p.token() == .Dot) {
            if (!p.has(Ctx.NEW_TARGET)) return null;
            return _.metaProperty(p, start_pos, .NewTarget);
        }
        const tok = p.token();
        if (tok == .Import || tok == .Super || tok == .Lt) return null;
        if (!p.enter()) return null;
        const callee_start = p.start();
        const head_opt = _.primary(p);
        if (head_opt == null) return null;
        const callee_opt = _.membersAndCalls(p, callee_start, head_opt.?, false);
        if (callee_opt == null) return null;
        const callee = callee_opt.?;
        p.leave();
        let type_args: Id = NONE;
        if (p.token() == .Lt && p.start() == p.lx.at.prev_end) {
            const ta_opt = _.typeArgumentsInExpression(p);
            if (ta_opt == null) return null;
            type_args = ta_opt.?;
        }
        if (p.token() != .OpenParen) return null;
        const args_opt = _.arguments(p);
        if (args_opt == null) return null;
        const args = args_opt.?;
        if (std.mem.eql(u8, p.text(callee), "graphql")) _.mayHaveGraphql(p, args);
        return p.add(.New, .Unknown, 0, start_pos, [callee, type_args, args, NONE]);
    }

    fn template(*_, p: *Parser, is_tagged: bool): Id? {
        const id_opt = _.templateOf(p, .Template, is_tagged, exprSubstCb);
        if (id_opt == null) return null;
        const id = id_opt.?;
        if (is_tagged) {
            p.flag(id, Flag.ODD);
            p.odd();
        }
        return id;
    }

    fn templateOf(*_, p: *Parser, kind: K, is_tagged: bool, substitution: SubstFn): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        const markup_depth = p.lx.markup_depth;
        let before: Gap = .Open;
        while (true) {
            if (_.lexerWasted(p) >= p.budget) return null;
            if (!is_tagged && p.hasEscape()) return null;
            const tok = p.token();
            if (tok != .Template && tok != .TemplateHead) return null;
            const quasi = p.leafWithoutNext(.Quasi);
            p.push(quasi);
            if (tok == .Template) {
                p.lx.markup_depth = markup_depth;
                p.pass(before, .Open);
                return p.addList(kind, 0, start_pos, base);
            }
            p.lx.markup_depth = markup_depth + 1;
            p.pass(before, .None);
            before = .None;
            if (!p.enter()) return null;
            const outer = p.ctx;
            p.ctx = outer & ~Ctx.UNTIL_BRACKET;
            const e_opt = substitution(_, p);
            p.ctx = outer;
            if (e_opt == null) return null;
            p.leave();
            p.push(e_opt.?);
            if (p.token() != .CloseBrace) return null;
            if (f := _.hooks.rescan_template_fn) f(_.hooks.ctx, p);
        }
    }

    fn array(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        p.passPrefix();
        if (!p.enter()) return null;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        let flags: u32 = 0;
        let ok = true;
        if (!p.eatSuffix(.CloseBracket)) {
            while (true) {
                const item_opt: Id? = if (p.token() == .Comma) _.hole(p) else _.element(p);
                if (item_opt == null) { ok = false; break; }
                p.push(item_opt.?);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(.None, .CloseBracket, .Open)) { ok = false; }
                    break;
                }
                if (p.eat(.CloseBracket)) {
                    p.odd();
                    flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        p.ctx = outer;
        if (!ok) return null;
        p.leave();
        const stack_slice = p.buffers.stack.slice();
        if (base > stack_slice.len) return null;
        p.oddIf(p.tree.shouldBreakArray(stack_slice[base..]));
        return p.addList(.Array, flags, start_pos, base);
    }

    fn hole(*_, p: *Parser): Id {
        p.odd();
        const id = p.leafWithoutNext(.Hole);
        const idx: usize = @intCast(id);
        let nodes = p.tree.nodes.sliceMut();
        if (idx < nodes.len) nodes[idx].end = nodes[idx].start;
        return id;
    }

    fn object(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        p.passOpenBrace();
        let has_proto = false;
        if (!p.enter()) return null;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        let flags: u32 = 0;
        let ok = true;
        if (!p.eatSuffix(.CloseBrace)) {
            while (true) {
                const prop_opt = _.property(p);
                if (prop_opt == null) { ok = false; break; }
                const prop_id = prop_opt.?;
                const key_id = p.node(prop_id).a;
                const key_txt = p.text(key_id);
                const is_proto = endsWithBytes(key_txt, "__proto__")
                    || (key_txt.len >= 4 && std.mem.eql(u8, key_txt[1..4], "__p"));
                if (is_proto) {
                    if (has_proto) { ok = false; break; }
                    has_proto = true;
                }
                p.push(prop_id);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(p.style.inside_braces, .CloseBrace, .Open)) { ok = false; }
                    break;
                }
                if (p.eat(.CloseBrace)) {
                    p.odd();
                    flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        p.ctx = outer;
        if (!ok) return null;
        p.leave();
        return p.addList(.Object, flags, start_pos, base);
    }

    /// Returns the key and `Flag.COMPUTED` or 0.
    fn propertyKey(*_, p: *Parser): KeyResult? {
        const tok = p.token();
        if (tok == .Str) {
            const key_opt = p.string();
            if (key_opt == null) return null;
            const key = key_opt.?;
            const txt = p.text(key);
            const has_dash = std.mem.indexOfScalar(u8, txt, '-') != null;
            const has_slash = std.mem.indexOfScalar(u8, txt, '/') != null;
            p.oddIf(p.style.has_consistent_keys || (!has_dash && !has_slash));
            return KeyResult{ key: key, flags: 0 };
        }
        if (tok == .Num) return KeyResult{ key: p.leaf(.Num), flags: 0 };
        if (tok == .OpenBracket) {
            p.passPrefix();
            const key_opt = _.assignmentInBrackets(p);
            if (key_opt == null || !p.eatSuffix(.CloseBracket)) return null;
            return KeyResult{ key: key_opt.?, flags: Flag.COMPUTED };
        }
        const w_opt = p.word();
        if (w_opt == null) return null;
        return KeyResult{ key: w_opt.?, flags: 0 };
    }

    /// At `get`, `set` or `async`. True if the name of a method follows.
    fn isFollowedByKey(*_, p: *Parser): bool? {
        const pk = p.peek();
        const is_key = pk.token.isWord() || switch (pk.token) {
            .Str, .Num, .BigInt, .OpenBracket, .PrivateName, .Star => true,
            else => false,
        };
        if (is_key && pk.newline_before) return null;
        return is_key;
    }

    /// `async`, `*`, `get` and `set` before a key.
    fn methodPrefix(*_, p: *Parser): PrefixResult? {
        let op: T = .Unknown;
        let flags: u32 = 0;
        const tok = p.token();
        if (tok == .Async || tok == .Get || tok == .Set) {
            const fk_opt = _.isFollowedByKey(p);
            if (fk_opt == null) return null;
            if (fk_opt.?) {
                p.next();
                if (tok != .Async) return PrefixResult{ op: tok, flags: 0 };
                op = .OpenParen;
                flags = Flag.ASYNC;
            }
        }
        if (p.eat(.Star)) {
            op = .OpenParen;
            flags |= Flag.STAR;
        }
        return PrefixResult{ op: op, flags: flags };
    }

    fn property(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const tok0 = p.token();
        if (tok0 == .DotDotDot) return _.element(p);
        let op: T = .Unknown;
        let fn_flags: u32 = 0;
        if (tok0 == .Async || tok0 == .Get || tok0 == .Set || tok0 == .Star) {
            const mp_opt = _.methodPrefix(p);
            if (mp_opt == null) return null;
            op = mp_opt.?.op;
            fn_flags = mp_opt.?.flags;
        }
        const tok = p.token();
        const kr_opt = _.propertyKey(p);
        if (kr_opt == null) return null;
        const key = kr_opt.?.key;
        const flags = kr_opt.?.flags;
        const after = p.token();
        if (after == .Colon && op == .Unknown) {
            p.pass(.None, .Space);
            const val_opt = _.assignment(p);
            if (val_opt == null) return null;
            return p.add(.Prop, .Colon, flags, start_pos, [key, val_opt.?, NONE, NONE]);
        }
        if (after == .OpenParen || after == .Lt) {
            const method_op: T = if (op == .Unknown) .OpenParen else op;
            const val_opt = _.methodValue(p, method_op, fn_flags, Ctx.SUPER_MEMBER, .Function);
            if (val_opt == null) return null;
            if (p.node(val_opt.?).d == NONE) return null;
            return p.add(.Prop, method_op, flags, start_pos, [key, val_opt.?, NONE, NONE]);
        }
        if (op != .Unknown || flags != 0 || !tok.isIdentifier()) return null;
        let default_val: Id = NONE;
        if (p.eat(.Eq)) {
            if (tok == .Eval) return null;
            const d_opt = _.assignment(p);
            if (d_opt == null) return null;
            default_val = d_opt.?;
            p.shorthand_defaults += 1;
        }
        return p.add(.Prop, .Ident, 0, start_pos, [key, default_val, NONE, NONE]);
    }

    // ───────────────────────────── functions ─────────────────────────────

    /// At the `function`.
    fn function(*_, p: *Parser, start_pos: u32, flags_in: u32): Id? {
        let flags = flags_in;
        p.next();
        if (p.eat(.Star)) flags |= Flag.STAR;
        let name: Id = NONE;
        const tok = p.token();
        if (tok != .OpenParen && tok != .Lt) {
            const n_opt = p.bindingName();
            if (n_opt == null) return null;
            name = n_opt.?;
        }
        const id_opt = _.functionRest(p, start_pos, name, flags, 0, .Function);
        if (id_opt == null) return null;
        const id = id_opt.?;
        if (p.node(id).d == NONE) {
            const is_plain = (flags & (Flag.ASYNC | Flag.STAR)) == 0;
            if ((flags & Flag.DECLARATION) == 0 || !is_plain) return null;
        }
        return id;
    }

    /// At the type parameters or the parameters of a method.
    fn methodValue(*_, p: *Parser, op: T, flags: u32, ctx: u32, owner: Owner): Id? {
        const id_opt = _.functionRest(p, p.start(), NONE, flags, ctx, owner);
        if (id_opt == null) return null;
        const id = id_opt.?;
        if (!_.checkAccessor(p, op, id)) return null;
        return id;
    }

    fn checkAccessor(p: *Parser, op: T, function_id: Id): bool {
        const n = p.node(function_id);
        const params = p.tree.list(n.params());
        if (op == .Get) return params.len == 0 && n.b == NONE;
        if (op == .Set) {
            if (params.len != 1) return false;
            const param = p.node(params[0]);
            return !param.has(Flag.REST | Flag.OPTIONAL)
                && p.kind(param.a) != .This
                && (param.c == NONE || !p.language.isTypescript())
                && n.b == NONE && n.c == NONE;
        }
        return true;
    }

    fn functionRest(*_, p: *Parser, start_pos: u32, name: Id, flags: u32, ctx_in: u32, owner: Owner): Id? {
        const ctx = ctx_in | Ctx.NEW_TARGET | (p.ctx & (Ctx.FOR_INIT | Ctx.AMBIENT));
        const outer = p.ctx;
        p.ctx = ctx;
        const sig_opt = _.signature(p, .None, owner);
        p.ctx = outer;
        if (sig_opt == null) return null;
        const sig = sig_opt.?;
        p.odd();
        let body: Id = NONE;
        if (p.token() == .OpenBrace) {
            if (p.has(Ctx.AMBIENT)) return null;
            const body_opt = _.functionBody(p, ctx, flags, sig.params);
            if (body_opt == null) return null;
            body = body_opt.?;
        } else {
            if (!p.requireTypescript()) return null;
            for (it of p.tree.list(sig.params)) {
                const param = p.node(it);
                if (param.c != NONE || param.has(Flag.ACCESSIBILITY | Flag.READONLY | Flag.OVERRIDE)) {
                    return null;
                }
            }
            if ((flags & Flag.DECLARATION) != 0) {
                if (!p.semicolon()) return null;
            }
        }
        return _.addFunction(p, .Fn, .Unknown, flags, start_pos, [name, sig.type_params, sig.return_type, body], sig.params);
    }

    fn addFunction(*_, p: *Parser, kind: K, op: T, flags: u32, start_pos: u32, children: [4]Id, params: Id): Id {
        const id = p.add(kind, op, flags, start_pos, children);
        p.adopt(params, id);
        const idx: usize = @intCast(id);
        let nodes = p.tree.nodes.sliceMut();
        if (idx < nodes.len) nodes[idx].list = params;
        return id;
    }

    /// Type parameters, parameters and return type.
    fn signature(*_, p: *Parser, before: Gap, owner: Owner): SignatureResult? {
        let type_params: Id = NONE;
        if (f := _.hooks.optional_type_parameters_fn) {
            const tp_opt = f(_.hooks.ctx, p, Flag.CONST);
            if (tp_opt == null) return null;
            type_params = tp_opt.?;
        }
        const params_opt = _.parameters(p, before, owner);
        if (params_opt == null) return null;
        let return_type: Id = NONE;
        if (p.eatSeparator(.Colon)) {
            if (f := _.hooks.return_type_fn) {
                const rt_opt = f(_.hooks.ctx, p);
                if (rt_opt == null) return null;
                return_type = rt_opt.?;
            } else return null;
        }
        return SignatureResult{ type_params: type_params, params: params_opt.?, return_type: return_type };
    }

    fn functionBody(*_, p: *Parser, ctx_in: u32, flags: u32, params: Id): Id? {
        let ctx = ctx_in | Ctx.RETURN;
        if ((flags & Flag.ASYNC) != 0) ctx |= Ctx.AWAIT;
        if ((flags & Flag.STAR) != 0) ctx |= Ctx.YIELD;
        const outer = p.ctx;
        p.ctx = ctx;
        let body_opt: Id? = null;
        if (f := _.hooks.block_without_labels_fn) { body_opt = f(_.hooks.ctx, p, .Body); }
        p.ctx = outer;
        if (body_opt == null) return null;
        const body = body_opt.?;
        const body_list = p.tree.list(body);
        if (body_list.len > 0 && p.kind(body_list[0]) == .Directive) {
            for (it of p.tree.list(params)) {
                const param = p.node(it);
                if (p.kind(param.a) != .Ident || param.c != NONE || param.has(Flag.REST)) return null;
            }
        }
        return body;
    }

    fn parameters(*_, p: *Parser, before_gap: Gap, owner: Owner): Id? {
        const start_pos = p.start();
        const base = p.listBase();
        if (!p.eatBetween(before_gap, .OpenParen, .None)) return null;
        let before_flags: u32 = 0;
        const outer = p.ctx;
        p.ctx = outer & ~(Ctx.NO_IN | Ctx.BEFORE_COLON);
        let flags: u32 = 0;
        let ok = true;
        if (!p.eatSuffix(.CloseParen)) {
            while (true) {
                const is_first = p.listBase() == base;
                const param_opt = _.parameter(p, owner, is_first);
                if (param_opt == null) { ok = false; break; }
                const pid = param_opt.?;
                const param = p.node(pid);
                const is_required = !param.has(Flag.OPTIONAL | Flag.REST) && param.c == NONE;
                if ((before_flags & Flag.REST) != 0) { ok = false; break; }
                if ((before_flags & Flag.OPTIONAL) != 0 && is_required) { ok = false; break; }
                before_flags |= param.flags;
                p.push(pid);
                if (!p.eatSeparator(.Comma)) {
                    if (!p.eatBetween(.None, .CloseParen, .Open)) { ok = false; }
                    break;
                }
                if (p.eat(.CloseParen)) {
                    p.odd();
                    flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        p.ctx = outer;
        if (!ok) return null;
        if (flags != 0 && (before_flags & Flag.REST) != 0) return null;
        return p.addList(.Params, flags, start_pos, base);
    }

    fn parameter(*_, p: *Parser, owner: Owner, is_first: bool): Id? {
        const start_pos = p.start();
        let flags: u32 = 0;
        let decorators: Id = NONE;
        if (p.token() == .At) {
            if (!p.requireTypescript()) return null;
            if (owner != .Method && owner != .Constructor) return null;
            if (f := _.hooks.decorators_fn) {
                const d_opt = f(_.hooks.ctx, p);
                if (d_opt == null) return null;
                decorators = d_opt.?;
            } else return null;
            if (p.token() == .This) return null;
        }
        if (owner == .Constructor && p.language.isTypescript()) {
            if (f := _.hooks.modifiers_fn) {
                const m_opt = f(_.hooks.ctx, p);
                if (m_opt == null) return null;
                flags = m_opt.?;
            }
            p.oddIf(flags != 0);
            if ((flags & ~(Flag.ACCESSIBILITY | Flag.READONLY | Flag.OVERRIDE)) != 0) return null;
            const tok = p.token();
            if (flags != 0 && (!tok.isIdentifier() || tok == .Constructor)) return null;
        }
        if (p.eatBetween(.Open, .DotDotDot, .None)) flags |= Flag.REST;
        let pattern: Id = NONE;
        if (p.token() == .This) {
            const is_allowed = owner == .Function || owner == .Method || owner == .Signature;
            if (!is_first || flags != 0 || !is_allowed || !p.requireTypescript()) return null;
            pattern = p.leaf(.This);
            if (p.token() != .Colon) return null;
        } else {
            const pat_opt = _.bindingPattern(p);
            if (pat_opt == null) return null;
            pattern = pat_opt.?;
        }
        if (p.eatSuffix(.Question)) {
            if (!p.requireTypescript()) return null;
            if ((flags & Flag.REST) != 0 || p.kind(pattern) != .Ident) return null;
            flags |= Flag.OPTIONAL;
        }
        let ty: Id = NONE;
        if (f := _.hooks.optional_type_annotation_fn) {
            const ty_opt = f(_.hooks.ctx, p);
            if (ty_opt == null) return null;
            ty = ty_opt.?;
        }
        let default_val: Id = NONE;
        if (p.eatInfix(.Eq)) {
            if ((flags & (Flag.REST | Flag.OPTIONAL)) != 0) return null;
            if (owner == .Signature || p.kind(pattern) == .This) return null;
            const d_opt = _.assignment(p);
            if (d_opt == null) return null;
            default_val = d_opt.?;
        }
        return p.add(.Param, .Unknown, flags, start_pos, [pattern, ty, default_val, decorators]);
    }

    fn bindingPattern(*_, p: *Parser): Id? {
        const tok = p.token();
        let kind: K = .ObjectPattern;
        let close: T = .CloseBrace;
        if (tok == .OpenBrace) {
            kind = .ObjectPattern;
            close = .CloseBrace;
        } else if (tok == .OpenBracket) {
            kind = .ArrayPattern;
            close = .CloseBracket;
        } else return p.bindingName();

        if (!p.enter()) return null;
        const start_pos = p.start();
        const base = p.listBase();
        if (kind == .ObjectPattern) { p.passOpenBrace(); } else { p.passPrefix(); }
        let has_rest = false;
        const outer = p.ctx;
        p.ctx = outer & ~Ctx.UNTIL_BRACKET;
        let flags: u32 = 0;
        let ok = true;
        if (!p.eatSuffix(close)) {
            while (true) {
                if (has_rest) { ok = false; break; }
                const item_start = p.start();
                let item_opt: Id? = null;
                if (p.token() == .DotDotDot) {
                    has_rest = true;
                    p.passPrefix();
                    const arg_opt = if (kind == .ObjectPattern) p.bindingName() else _.bindingPattern(p);
                    if (arg_opt != null) item_opt = p.add1(.Rest, item_start, arg_opt.?);
                } else if (kind == .ObjectPattern) {
                    item_opt = _.bindingProperty(p);
                } else if (p.token() == .Comma) {
                    item_opt = _.hole(p);
                } else {
                    item_opt = _.bindingElement(p);
                }
                if (item_opt == null) { ok = false; break; }
                p.push(item_opt.?);
                if (!p.eatSeparator(.Comma)) {
                    const before_close: Gap = if (close == .CloseBrace) p.style.inside_braces else .None;
                    if (!p.eatBetween(before_close, close, .Open)) { ok = false; }
                    break;
                }
                if (p.eat(close)) {
                    p.odd();
                    flags = Flag.TRAILING_COMMA;
                    break;
                }
            }
        }
        p.ctx = outer;
        if (!ok) return null;
        if (flags != 0 && has_rest) return null;
        p.leave();
        return p.addList(kind, flags, start_pos, base);
    }

    fn bindingElement(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const pat_opt = _.bindingPattern(p);
        if (pat_opt == null) return null;
        return _.withDefault(p, start_pos, pat_opt.?);
    }

    fn withDefault(*_, p: *Parser, start_pos: u32, pattern: Id): Id? {
        if (!p.eatInfix(.Eq)) return pattern;
        const def_opt = _.assignment(p);
        if (def_opt == null) return null;
        return p.add2(.AssignPattern, start_pos, pattern, def_opt.?);
    }

    fn bindingProperty(*_, p: *Parser): Id? {
        const start_pos = p.start();
        const tok = p.token();
        const kr_opt = _.propertyKey(p);
        if (kr_opt == null) return null;
        const key = kr_opt.?.key;
        const flags = kr_opt.?.flags;
        if (p.eatSeparator(.Colon)) {
            const val_opt = _.bindingElement(p);
            if (val_opt == null) return null;
            const vk = p.kind(val_opt.?);
            p.oddIf(vk == .ObjectPattern || vk == .ArrayPattern);
            return p.add(.PatternProp, .Colon, flags, start_pos, [key, val_opt.?, NONE, NONE]);
        }
        if (flags != 0 || !tok.isIdentifier() || tok == .Eval) return null;
        const val_opt = _.withDefault(p, start_pos, key);
        if (val_opt == null) return null;
        return p.add(.PatternProp, .Ident, 0, start_pos, [NONE, val_opt.?, NONE, NONE]);
    }

    // ───────────────────────────── arrow functions ─────────────────────────────

    /// At a `(`, `<` or `async`. `TryArrowResult{ ok: true, id: NONE }` if this isn't an arrow function.
    fn tryArrow(*_, p: *Parser, start_pos: u32): TryArrowResult {
        const snap = p.snapshot();
        let flags: u32 = 0;
        if (p.eatBetween(.Open, .Async, .Space)) {
            flags = Flag.ASYNC;
            const tok = p.token();
            if (p.newlineBefore() || (tok != .OpenParen && tok != .Lt)) {
                if (tok.isIdentifier() && !p.newlineBefore() && p.peek().token == .Arrow) {
                    const name = p.leaf(.Ident);
                    const id_opt = _.arrowAfterName(p, start_pos, name, flags);
                    if (id_opt == null) return TryArrowResult{ ok: false, id: NONE };
                    return TryArrowResult{ ok: true, id: id_opt.? };
                }
                p.rewind(snap);
                return TryArrowResult{ ok: true, id: NONE };
            }
        }
        const is_generic = p.token() == .Lt;
        if (is_generic) {
            const can_opt = _.canBeTypeParametersOfArrow(p);
            if (can_opt == null) return TryArrowResult{ ok: false, id: NONE };
            if (!can_opt.?) {
                p.rewind(snap);
                return TryArrowResult{ ok: true, id: NONE };
            }
        }
        if (p.budget == 0) return TryArrowResult{ ok: false, id: NONE };
        const outer = p.ctx;
        p.ctx = outer & Ctx.LEXICAL;
        const head_opt = _.signature(p, .Open, .Arrow);
        p.ctx = outer;
        if (head_opt != null && p.token() == .Arrow) {
            const head = head_opt.?;
            if (head.return_type != NONE && p.has(Ctx.BEFORE_COLON)
                && (head.type_params != NONE || !_.canOnlyBeParameters(p, head.params)))
            {
                return TryArrowResult{ ok: false, id: NONE };
            }
            if (p.style.arrow_parentheses == .AsNeeded && p.node(head.params).len == 1) {
                p.oddIf(p.tree.canAvoidParentheses(head.type_params, head.params, head.return_type));
            }
            p.oddIf(p.kind(head.return_type) == .FnType);
            const id_opt = _.arrowBody(p, start_pos, flags, head);
            if (id_opt == null) return TryArrowResult{ ok: false, id: NONE };
            return TryArrowResult{ ok: true, id: id_opt.? };
        }
        if (is_generic && p.language.hasJsx()) return TryArrowResult{ ok: false, id: NONE };
        if (head_opt != null && p.token() == .OpenBrace) return TryArrowResult{ ok: false, id: NONE };
        p.rewind(snap);
        p.unsureIf(flags != 0);
        return TryArrowResult{ ok: true, id: NONE };
    }

    /// `()`, `(a: T`
    fn canOnlyBeParameters(p: *Parser, params: Id): bool {
        const items = p.tree.list(params);
        if (items.len == 0) return true;
        const param = p.node(items[0]);
        return p.kind(param.a) == .Ident && param.b != NONE && !param.has(Flag.OPTIONAL | Flag.REST);
    }

    fn canBeTypeParametersOfArrow(*_, p: *Parser): bool? {
        const lang = p.language;
        if (!lang.isTypescript()) return false;
        if (!lang.hasJsx() && !lang.reservesAngleBrackets()) return true;
        const saved_at = p.lx.at;
        p.next();
        let res: bool? = false;
        if (p.token() == .Const) {
            res = null;
        } else {
            p.next();
            const tok = p.token();
            if (tok == .Comma) {
                res = true;
            } else if (tok == .Extends) {
                p.next();
                const after = p.token();
                res = if (after != .Eq && after != .Gt && after != .Slash) true else null;
            } else if (tok == .Eq) {
                res = null;
            } else {
                res = false;
            }
        }
        p.lx.at = saved_at;
        return res;
    }

    fn arrowAfterName(*_, p: *Parser, start_pos: u32, name: Id, flags: u32): Id? {
        const n = p.node(name);
        const is_name = n.kind == .Ident && !n.has(Flag.PARENS);
        if (!is_name || n.op == .Eval || n.op == .Arguments || n.op == .Async) return null;
        const base = p.listBase();
        const param = p.add1(.Param, n.start, name);
        p.push(param);
        const empty_children: [4]Id = [NONE, NONE, NONE, NONE];
        const params = p.add(.Params, .Ident, 0, n.start, empty_children);
        if (p.takeList(params, base) == null) return null;
        p.oddIf(p.style.arrow_parentheses == .Always);
        return _.arrowBody(p, start_pos, flags, SignatureResult{ type_params: NONE, params: params, return_type: NONE });
    }

    fn arrowBody(*_, p: *Parser, start_pos: u32, flags: u32, head: SignatureResult): Id? {
        if (p.newlineBefore()) return null;
        p.passInfix();
        const lex_ctx = p.ctx & Ctx.LEXICAL;
        let body: Id = NONE;
        if (p.token() == .OpenBrace) {
            const body_opt = _.functionBody(p, lex_ctx, flags, head.params);
            if (body_opt == null) return null;
            body = body_opt.?;
            const tok = p.token();
            const ok_end = tok == .Comma || tok == .CloseParen || tok == .CloseBracket
                || tok == .CloseBrace || tok == .Semicolon || tok == .Colon || tok == .Eof;
            const ok_word = p.newlineBefore() && tok.isWord() && precedence(tok) == null;
            if (!ok_end && !ok_word) return null;
        } else {
            let body_ctx = lex_ctx | Ctx.RETURN | (p.ctx & Ctx.UNTIL_BRACKET);
            if ((flags & Flag.ASYNC) != 0) body_ctx |= Ctx.AWAIT;
            const outer = p.ctx;
            p.ctx = body_ctx;
            const body_opt = _.assignment(p);
            p.ctx = outer;
            if (body_opt == null) return null;
            body = body_opt.?;
            const bk = p.kind(body);
            p.oddIf(bk == .Arrow || bk == .Cond);
        }
        return _.addFunction(p, .Arrow, .Unknown, flags, start_pos, [NONE, head.type_params, head.return_type, body], head.params);
    }
}

fn byteAt(src: []const u8, at: usize): u8 {
    return if (at < src.len) src[at] else 0;
}

/// True if a `>` after `less_than` could close it.
pub fn mayHaveEndOfTypeArguments(src: []const u8, less_than: usize): bool {
    let at = less_than;
    let depth: u32 = 0;
    const limit = less_than + 600;
    while (at < limit) {
        at += 1;
        const c = byteAt(src, at);
        if (c == '(' || c == '[' || c == '{') {
            depth += 1;
        } else if ((c == ')' || c == ']' || c == '}' || c == ';' || c == 0) && depth == 0) {
            return false;
        } else if (c == ')' || c == ']' || c == '}') {
            depth -= 1;
        } else if (c == '`') {
            return true;
        } else if (c == '/' && (byteAt(src, at + 1) == '/' || byteAt(src, at + 1) == '*')) {
            return true;
        } else if (c == '"' || c == '\'') {
            const quote = c;
            while (true) {
                at += 1;
                const sc = byteAt(src, at);
                if (sc == quote) break;
                if (sc == '(' || sc == '[' || sc == '{' || sc == ')' || sc == ']' || sc == '}'
                    || sc == '>' || sc == ';' || sc == '\\' || sc < 0x20)
                {
                    return true;
                }
            }
        } else if (c == '>') {
            const prev = byteAt(src, at - 1);
            const after = byteAt(src, at + 1);
            if (prev != '=' && after != '>' && after != '=') {
                const next_pos = at + 1 + (if (after == ' ') @as(usize, 1) else @as(usize, 0));
                const nc = byteAt(src, next_pos);
                let starts_expr = false;
                if ((nc >= '0' && nc <= '9') || (nc >= 'A' && nc <= 'Z')
                    || nc == '_' || nc == '$' || nc == '"' || nc == '\''
                    || nc == '[' || nc == '{' || nc == '-')
                {
                    starts_expr = true;
                } else if (nc >= 'a' && nc <= 'z') {
                    starts_expr = lexer_mod.isPlainNameAt(src, next_pos);
                }
                if (!starts_expr) return true;
            }
        }
    }
    return true;
}
