// Source: bun-v1.5.0 src/format/js/settled/emit/binary.rs | Eco: standalone
//! Binary, logical, conditional and sequence expressions.
import tree from "../tree.cp";
import expr_mod from "./expression.cp";
import comments_mod from "./comments.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const OwnedList = tree.OwnedList; pub const Flavor = expr_mod.Flavor;
pub const DedentMode = expr_mod.DedentMode; pub const Comment = comments_mod.Comment;

/// How tightly an operator binds. Only the order matters.
pub enum Precedence: u8 {
    Comma, NullishCoalescing, LogicalOr, LogicalAnd,
    BitwiseOr, BitwiseXor, BitwiseAnd, Equals, Compare, Shift, Add, Multiply, Exponentiation,

    fn isBitwise(): bool { return switch (_) { .BitwiseOr, .BitwiseXor, .BitwiseAnd => true, else => false }; }
    fn isShift(): bool { return _ == .Shift; }
    fn isAdditive(): bool { return _ == .Add; }
}

pub enum Branch: u8 { Consequent, Alternate }
pub enum Layout: u8 { Root, NestedTest, NestedConsequent, NestedAlternate }
pub struct Branches { yes: Id = NONE, no: Id = NONE }

pub fn precedence(op: T): Precedence {
    return switch (op) {
        .QuestionQuestion => .NullishCoalescing,
        .BarBar => .LogicalOr,
        .AmpAmp => .LogicalAnd,
        .Bar => .BitwiseOr,
        .Caret => .BitwiseXor,
        .Amp => .BitwiseAnd,
        .EqEq, .BangEq, .EqEqEq, .BangEqEq => .Equals,
        .Shl, .Shr, .UShr => .Shift,
        .Plus, .Minus => .Add,
        .Star, .Slash, .Percent => .Multiply,
        .StarStar => .Exponentiation,
        else => .Compare,
    };
}

pub fn shouldFlatten(parent: T, op: T): bool {
    const level = precedence(op);
    if (precedence(parent) != level) return false;
    return switch (level) {
        .Exponentiation, .Equals, .Shift => false,
        .Multiply => parent == op && op != .Percent,
        .Comma, .NullishCoalescing, .LogicalOr, .LogicalAnd,
        .BitwiseOr, .BitwiseXor, .BitwiseAnd, .Compare, .Add => true,
    };
}

pub fn operatorAfterSpace(op: T): []const u8 {
    return switch (op) {
        .Plus => " +", .Minus => " -", .Star => " *", .Slash => " /", .Percent => " %",
        .StarStar => " **", .Shl => " <<", .Shr => " >>", .UShr => " >>>", .Amp => " &",
        .Bar => " |", .Caret => " ^", .Lt => " <", .LtEq => " <=", .Gt => " >", .GtEq => " >=",
        .EqEq => " ==", .BangEq => " !=", .EqEqEq => " ===", .BangEqEq => " !==",
        .In => " in", .Instanceof => " instanceof", .AmpAmp => " &&", .BarBar => " ||",
        else => " ??",
    };
}

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const U32Fn = *const fn (*!?) u32; pub const IdFn = *const fn (*!?, Id) void;
pub const IdBoolFn = *const fn (*!?, Id) bool; pub const NodeFn = *const fn (*!?, Id) Node;
pub const KindFn = *const fn (*!?, Id) K; pub const ListFn = *const fn (*!?, Id) []const Id;
pub const StrFn = *const fn (*!?, []const u8) void; pub const NameCheckFn = *const fn (*!?, Id, []const u8) bool;
pub const LineCommentFn = *const fn (*!?, Node, Id, []const u8) []const Comment;
pub const LeadingCommentsFn = *const fn (*!?, Node, Id) []const Comment;
pub const CommentSliceFn = *const fn (*!?, []const Comment) void;
pub const CommentSliceBoolFn = *const fn (*!?, []const Comment) bool;
pub const IdCommentsFn = *const fn (*!?, Id, []const Comment) void;

pub struct CbArgs {
    id: Id = NONE, a: Id = NONE, b: Id = NONE,
    flag_a: bool = false, flag_b: bool = false, flag_c: bool = false,
    group_id: u32 = 0, layout: Layout = .Root,
    chain: []const Id = undefined, comments: []const Comment = undefined,
}

pub const BinCb = *const fn (*BinaryEmitter, CbArgs) void;
pub const WrapFn = *const fn (*!?, *BinaryEmitter, CbArgs, BinCb) void;
pub const GroupWithFn = *const fn (*!?, bool, u32?, *BinaryEmitter, CbArgs, BinCb) void;
pub const IndentIfBreaksFn = *const fn (*!?, u32, *BinaryEmitter, CbArgs, BinCb) void;
pub const AlignFn = *const fn (*!?, u32, *BinaryEmitter, CbArgs, BinCb) void;
pub const DedentFn = *const fn (*!?, DedentMode, *BinaryEmitter, CbArgs, BinCb) void;

pub struct BinaryHooks {
    ctx: *!? = null, is_safe_to_recurse_fn: BoolFn? = null, give_up_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null, args_fn: ListFn? = null,
    is_name_fn: NameCheckFn? = null, is_callee_fn: IdBoolFn? = null, is_chain_root_fn: IdBoolFn? = null,
    is_flat_fn: BoolFn? = null, group_id_fn: U32Fn? = null, token_fn: StrFn? = null,
    token_if_breaks_fn: StrFn? = null, token_if_fits_fn: StrFn? = null, keyword_fn: StrFn? = null,
    space_fn: VoidFn? = null, line_fn: VoidFn? = null, soft_line_fn: VoidFn? = null,
    expr_fn: IdFn? = null, expr_or_type_fn: IdFn? = null, ty_fn: IdFn? = null,
    line_comment_after_fn: LineCommentFn? = null, comments_leading_fn: LeadingCommentsFn? = null,
    has_line_break_after_fn: CommentSliceBoolFn? = null, leading_comments_of_fn: IdCommentsFn? = null,
    comments_after_operator_fn: IdCommentsFn? = null, trailing_comments_fn: CommentSliceFn? = null,
    flush_trailing_comments_fn: CommentSliceFn? = null, group_fn: WrapFn? = null,
    group_with_fn: GroupWithFn? = null, indent_fn: WrapFn? = null, soft_block_indent_fn: WrapFn? = null,
    indent_if_group_breaks_fn: IndentIfBreaksFn? = null, align_fn: AlignFn? = null, dedent_fn: DedentFn? = null,
}

fn cbOperandsFlat(e: *BinaryEmitter, args: CbArgs) { e.operands(args.a, args.chain, args.flag_a); }
fn cbOperandsSoftIndent(e: *BinaryEmitter, args: CbArgs) { e.softBlockIndent(args, cbOperandsFlat); }
fn cbTailRightSides(e: *BinaryEmitter, args: CbArgs) {
    let idx = args.chain.len;
    while (idx > 0) { idx -= 1; e.rightSide(args.chain[idx], false); }
}
fn cbBinaryHeadGroup(e: *BinaryEmitter, args: CbArgs) {
    e.firstOperand(args.a);
    if (args.chain.len > 0) e.indent(args, cbTailRightSides);
}
fn cbSingleRightSide(e: *BinaryEmitter, args: CbArgs) { e.rightSide(args.id, false); }
fn cbBinaryOuter(e: *BinaryEmitter, args: CbArgs) {
    e.groupWith(false, args.group_id, args, cbBinaryHeadGroup);
    if (args.flag_a) e.indentIfGroupBreaks(args.group_id, args, cbSingleRightSide);
}
fn cbFirstOperand(e: *BinaryEmitter, args: CbArgs) {
    e.expr(args.id);
    e.trailingComments(e.commentAfterOperator(e.node(e.node(args.id).parent)));
}
fn cbRightSidePlain(e: *BinaryEmitter, args: CbArgs) {
    const n = e.node(args.id);
    e.token(operatorAfterSpace(n.op));
    if (args.flag_a) { e.space(); } else { e.line(); }
    e.expr(n.b);
}
fn cbRightSideCommented(e: *BinaryEmitter, args: CbArgs) {
    const n = e.node(args.id);
    const after_left = e.commentAfterOperator(n);
    e.token(operatorAfterSpace(n.op));
    e.flushTrailingComments(after_left);
    if (args.flag_a) { e.space(); } else { e.line(); }
    e.leadingCommentsOf(n.b, args.comments);
    e.expr(n.b);
}
fn cbCondTestAlign(e: *BinaryEmitter, args: CbArgs) {
    const n = e.node(args.id);
    e.exprOrType(n.a);
    e.trailingComments(args.comments);
    if (args.flag_a) { e.space(); e.keyword("extends"); e.ty(n.b); }
}
fn cbCondTail(e: *BinaryEmitter, args: CbArgs) { e.consequentAndAlternate(e.node(args.id), args.a, args.b); }
fn cbCondDedentIndent(e: *BinaryEmitter, args: CbArgs) { e.indent(args, cbCondTail); }
fn cbCondInner(e: *BinaryEmitter, args: CbArgs) {
    const n = e.node(args.id);
    const align_width: u32 = if (args.layout == .NestedAlternate) 2 else 0;
    e.alignWrap(align_width, args, cbCondTestAlign);
    if (args.flag_b) {
        e.space(); e.keyword("?"); e.jsxChainExpression(args.a, .Consequent);
        e.space(); e.keyword(":"); e.jsxChainExpression(args.b, .Alternate);
        return;
    }
    e.flushTrailingComments(args.comments);
    switch (args.layout) {
        .Root, .NestedTest => e.indent(args, cbCondTail),
        .NestedConsequent => e.dedent(.Level, args, cbCondDedentIndent),
        .NestedAlternate => cbCondTail(e, args),
    }
    if (!args.flag_c && args.layout == .Root && e.node(n.parent).kind == .Dot) e.softLine();
}
fn cbCondGroupInner(e: *BinaryEmitter, args: CbArgs) { e.group(args, cbCondInner); }
fn cbCondSoftIndent(e: *BinaryEmitter, args: CbArgs) { e.softBlockIndent(args, cbCondGroupInner); }
fn cbCondBranch(e: *BinaryEmitter, args: CbArgs) {
    const parent_node = e.node(args.a);
    if (parent_node.kind == .Cond) e.commentsAfterOperator(args.id, e.commentsLeading(parent_node, args.id));
    const k = e.kind(args.id);
    if (k == .Cond || k == .Conditional) { e.conditionalLike(args.id, false); } else { e.exprOrType(args.id); }
    e.trailingComments(args.comments);
}
fn cbJsxChainBody(e: *BinaryEmitter, args: CbArgs) {
    e.leadingCommentsOf(args.id, args.comments);
    if (args.flag_a) { e.conditionalLike(args.id, true); } else { e.expr(args.id); }
}
fn cbSeqItem(e: *BinaryEmitter, args: CbArgs) { e.line(); e.expr(args.id); }
fn cbSeqInner(e: *BinaryEmitter, args: CbArgs) {
    const all = e.list(args.id);
    let i: usize = 0;
    while (i < all.len) : (i += 1) {
        if (i == 0) { e.expr(all[i]); continue; }
        e.token(",");
        const item_args = CbArgs{ id: all[i] };
        if (args.flag_a) { e.indent(item_args, cbSeqItem); } else { cbSeqItem(e, item_args); }
    }
}
fn cbSeqSoftIndent(e: *BinaryEmitter, args: CbArgs) { e.softBlockIndent(args, cbSeqInner); }
fn cbSeqReturnInner(e: *BinaryEmitter, args: CbArgs) {
    if (e.flavor == .Oxfmt) { e.group(args, cbSeqInner); } else { cbSeqInner(e, args); }
}
fn cbSeqReturnSoftIndent(e: *BinaryEmitter, args: CbArgs) { e.softBlockIndent(args, cbSeqReturnInner); }

pub struct BinaryEmitter {
    flavor: Flavor = .Prettier, is_typescript: bool = false,
    indent_is_space: bool = true, hooks: BinaryHooks = BinaryHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn parentOf(id: Id): Id { return _.node(id).parent; }
    fn parentKind(id: Id): K { return _.kind(_.parentOf(id)); }
    fn list(id: Id): []const Id {
        if (f := _.hooks.list_fn) return f(_.hooks.ctx, id);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn argsOf(id: Id): []const Id {
        if (f := _.hooks.args_fn) return f(_.hooks.ctx, id);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn isName(id: Id, name: []const u8): bool { if (f := _.hooks.is_name_fn) return f(_.hooks.ctx, id, name); return false; }
    fn isCallee(id: Id): bool { if (f := _.hooks.is_callee_fn) return f(_.hooks.ctx, id); return false; }
    fn isChainRoot(id: Id): bool { if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id); return false; }
    fn isFlat(): bool { if (f := _.hooks.is_flat_fn) return f(_.hooks.ctx); return false; }
    fn groupId(*_): u32 { if (f := _.hooks.group_id_fn) return f(_.hooks.ctx); return 0; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIfBreaks(*_, s: []const u8) { if (f := _.hooks.token_if_breaks_fn) f(_.hooks.ctx, s); }
    fn tokenIfFits(*_, s: []const u8) { if (f := _.hooks.token_if_fits_fn) f(_.hooks.ctx, s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn softLine(*_) { if (f := _.hooks.soft_line_fn) f(_.hooks.ctx); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn exprOrType(*_, id: Id) { if (f := _.hooks.expr_or_type_fn) f(_.hooks.ctx, id); }
    fn ty(*_, id: Id) { if (f := _.hooks.ty_fn) f(_.hooks.ctx, id); }

    fn lineCommentAfter(parent: Node, id: Id, gap: []const u8): []const Comment {
        if (f := _.hooks.line_comment_after_fn) return f(_.hooks.ctx, parent, id, gap);
        let empty: [0]Comment = undefined; return empty[0..0];
    }
    fn commentsLeading(parent: Node, id: Id): []const Comment {
        if (f := _.hooks.comments_leading_fn) return f(_.hooks.ctx, parent, id);
        let empty: [0]Comment = undefined; return empty[0..0];
    }
    fn hasLineBreakAfter(cs: []const Comment): bool { if (f := _.hooks.has_line_break_after_fn) return f(_.hooks.ctx, cs); return false; }
    fn leadingCommentsOf(*_, id: Id, cs: []const Comment) { if (f := _.hooks.leading_comments_of_fn) f(_.hooks.ctx, id, cs); }
    fn commentsAfterOperator(*_, id: Id, cs: []const Comment) { if (f := _.hooks.comments_after_operator_fn) f(_.hooks.ctx, id, cs); }
    fn trailingComments(*_, cs: []const Comment) { if (f := _.hooks.trailing_comments_fn) f(_.hooks.ctx, cs); }
    fn flushTrailingComments(*_, cs: []const Comment) { if (f := _.hooks.flush_trailing_comments_fn) f(_.hooks.ctx, cs); }

    fn group(*_, args: CbArgs, cb: BinCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); } }
    fn groupIf(*_, cond: bool, args: CbArgs, cb: BinCb) { if (cond) { _.group(args, cb); } else { cb(_, args); } }
    fn groupWith(*_, should_break: bool, gid: u32?, args: CbArgs, cb: BinCb) {
        if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, should_break, gid, _, args, cb); } else { cb(_, args); }
    }
    fn indent(*_, args: CbArgs, cb: BinCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); } }
    fn softBlockIndent(*_, args: CbArgs, cb: BinCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn indentIfGroupBreaks(*_, gid: u32, args: CbArgs, cb: BinCb) {
        if (f := _.hooks.indent_if_group_breaks_fn) { f(_.hooks.ctx, gid, _, args, cb); } else { cb(_, args); }
    }
    fn alignWrap(*_, spaces: u32, args: CbArgs, cb: BinCb) {
        if (f := _.hooks.align_fn) { f(_.hooks.ctx, spaces, _, args, cb); } else { cb(_, args); }
    }
    fn dedent(*_, mode: DedentMode, args: CbArgs, cb: BinCb) {
        if (f := _.hooks.dedent_fn) { f(_.hooks.ctx, mode, _, args, cb); } else { cb(_, args); }
    }

    fn isBinaryish(id: Id): bool { const k = _.kind(id); return k == .Binary || k == .Logical; }

    fn isInlinedOperand(right: Id): bool {
        const n = _.node(right);
        return switch (n.kind) { .Object, .Array => n.len > 0, else => n.kind == .Jsx };
    }

    fn shouldInlineLogicalExpression(id: Id): bool {
        const n = _.node(id); return n.kind == .Logical && _.isInlinedOperand(n.b);
    }

    fn isInsideCondition(id: Id): bool {
        const parent = _.node(_.node(id).parent);
        return switch (parent.kind) { .If, .While, .Switch => parent.a == id, .DoWhile => parent.b == id, else => false };
    }

    fn shouldNotIndentIfParentIndents(id: Id, parent: Id): bool {
        const n = _.node(parent);
        return switch (n.kind) {
            .Return, .Throw, .For, .Template, .Arrow => true,
            .JsxContainer => _.kind(n.parent) == .JsxAttr,
            .Cond => switch (_.parentKind(parent)) { .Return, .Throw, .Call, .New => false, else => true },
            .Call => n.a != id && !n.has(Flag.OPTIONAL) && _.argsOf(parent).len == 1 && _.isName(n.a, "Boolean"),
            else => false,
        };
    }

    fn shouldIndentIfParentInlines(parent: Id): bool {
        const n = _.node(parent);
        return switch (n.kind) {
            .Prop => if (n.op == .Ident) false else (n.op == .Colon || _.flavor == .Oxfmt),
            .Assign => !n.has(Flag.TARGET),
            .Declarator, .Field => true,
            else => false,
        };
    }

    fn binary(*_, id: Id) {
        // The chain from its end to its start (RAII OwnedList<Id> auto-freed on return).
        let chain = OwnedList<Id>.init();
        let current = id;
        while (true) {
            chain.push(current);
            const n = _.node(current);
            const right = _.node(n.b);
            if (right.kind == .Logical && right.op == n.op) { _.giveUp(); return; }
            const left = _.node(n.a);
            if (_.isBinaryish(n.a) && shouldFlatten(n.op, left.op)) { current = n.a; } else { break; }
        }
        const first = _.node(current).a;
        const chain_slice = chain.slice();
        if (_.isInsideCondition(id)) { _.operands(first, chain_slice, true); return; }
        const parent = _.parentOf(id);
        const pk = _.kind(parent);
        if (pk == .Dot || pk == .Unary || _.isCallee(id)) {
            _.group(CbArgs{ a: first, flag_a: false, chain: chain_slice }, cbOperandsSoftIndent);
            return;
        }
        const is_inlined = _.shouldInlineLogicalExpression(id);
        if (_.isFlat() || _.shouldNotIndentIfParentIndents(id, parent)
            || (is_inlined && chain_slice.len == 1)
            || (!is_inlined && _.shouldIndentIfParentInlines(parent)))
        {
            _.group(CbArgs{ a: first, flag_a: false, chain: chain_slice }, cbOperandsFlat);
            return;
        }
        const ends_with_jsx = _.kind(_.node(id).b) == .Jsx;
        const tail_start: usize = if (ends_with_jsx && chain_slice.len > 0) 1 else 0;
        const gid = _.groupId();
        _.groupIf(ends_with_jsx, CbArgs{
            id: id, a: first, flag_a: ends_with_jsx, group_id: gid, chain: chain_slice[tail_start..],
        }, cbBinaryOuter);
    }

    fn operands(*_, first: Id, chain: []const Id, is_inside_condition: bool) {
        _.firstOperand(first);
        let idx = chain.len;
        while (idx > 0) { idx -= 1; _.rightSide(chain[idx], is_inside_condition); }
    }

    fn firstOperand(*_, id: Id) { _.group(CbArgs{ id: id }, cbFirstOperand); }

    fn commentAfterOperator(bin: Node): []const Comment {
        return _.lineCommentAfter(bin, bin.a, operatorAfterSpace(bin.op));
    }

    fn rightSideWithComments(*_, id: Id, should_group: bool, is_inlined: bool) {
        const n = _.node(id);
        const after_left = _.commentAfterOperator(n);
        const parent = _.node(n.parent);
        let empty: [0]Comment = undefined;
        const raw_leading = if (_.kind(n.b) == .Jsx) empty[0..0] else _.commentsLeading(n, n.b);
        const leading = if (after_left.len <= raw_leading.len) raw_leading[after_left.len..] else empty[0..0];
        if ((after_left.len > 0 && (is_inlined || _.isChainRoot(n.a) || _.kind(n.a) == .Jsx))
            || (is_inlined && _.hasLineBreakAfter(leading)))
        {
            _.giveUp(); return;
        }
        const args = CbArgs{ id: id, flag_a: is_inlined, comments: leading };
        if (should_group) { _.groupWith(after_left.len > 0, null, args, cbRightSideCommented); }
        else { cbRightSideCommented(_, args); }
        if (parent.a == id && _.isBinaryish(n.parent) && shouldFlatten(parent.op, n.op)) {
            _.trailingComments(_.commentAfterOperator(parent));
        }
    }

    fn rightSide(*_, id: Id, is_inside_condition: bool) {
        const n = _.node(id); const left = _.node(n.a); const right = _.node(n.b);
        const should_group = !(_.kind(n.parent) == n.kind || left.kind == n.kind
            || right.kind == n.kind || (is_inside_condition && n.kind == .Logical));
        const would_end_type_args = n.op == .Gt && left.kind == .Binary && left.op == .Lt && _.is_typescript;
        const is_inlined = _.shouldInlineLogicalExpression(id) || would_end_type_args;
        if (((n.flags | _.node(n.parent).flags) & Flag.COMMENT) != 0) {
            _.rightSideWithComments(id, should_group, is_inlined); return;
        }
        _.groupIf(should_group, CbArgs{ id: id, flag_a: is_inlined }, cbRightSidePlain);
    }

    fn shouldExtraIndent(conditional: Id): bool {
        let cur = conditional;
        while (true) {
            const parent = _.node(cur).parent; const n = _.node(parent);
            if ((n.kind == .Dot || n.kind == .Index || n.kind == .Call || n.kind == .NonNull) && n.a == cur) {
                cur = parent;
            } else if ((n.kind == .New || n.kind == .As || n.kind == .Satisfies) && n.a == cur) {
                cur = parent; break;
            } else { break; }
        }
        const parent = _.node(_.node(cur).parent);
        if (cur == conditional) return false;
        return switch (parent.kind) {
            .Declarator => parent.c == cur,
            .Return, .Throw, .Unary, .Yield, .Await => true,
            .Assign => parent.b == cur && !parent.has(Flag.TARGET),
            else => false,
        };
    }

    fn isJsxConditionalChain(id: Id): bool {
        const n = _.node(id);
        const parts: [3]Id = [n.a, n.b, n.c];
        for (it of parts) {
            const k = _.kind(it);
            if (k == .Jsx) return true;
            if (k == .Cond && _.isJsxConditionalChain(it)) return true;
        }
        return false;
    }

    fn conditionalLike(*_, id: Id, is_in_jsx_chain: bool) {
        if (f := _.hooks.is_safe_to_recurse_fn) { if (!f(_.hooks.ctx)) { _.giveUp(); return; } }
        const n = _.node(id);
        const is_type = n.kind == .Conditional;
        const br = if (is_type) Branches{ yes: n.c, no: n.d } else Branches{ yes: n.b, no: n.c };
        const parent = _.node(n.parent);
        const pbr = if (is_type) Branches{ yes: parent.c, no: parent.d } else Branches{ yes: parent.b, no: parent.c };
        let layout: Layout = .Root;
        if (parent.kind == n.kind) {
            if (pbr.yes == id) { layout = .NestedConsequent; }
            else if (pbr.no == id) { layout = .NestedAlternate; }
            else { layout = .NestedTest; }
        }
        const is_head = layout == .Root || layout == .NestedTest;
        const should_extra = layout == .Root && !is_type && _.shouldExtraIndent(id);
        const is_jsx_chain = is_in_jsx_chain || (is_head && !is_type && _.isJsxConditionalChain(id));
        let empty: [0]Comment = undefined;
        const after_test = if (is_type || is_jsx_chain) empty[0..0] else _.lineCommentAfter(n, n.a, "");
        const args = CbArgs{
            id: id, a: br.yes, b: br.no, flag_a: is_type, flag_b: is_jsx_chain,
            flag_c: should_extra, layout: layout, comments: after_test,
        };
        if (layout == .NestedTest || should_extra) { _.group(args, cbCondSoftIndent); }
        else { _.groupIf(is_head, args, cbCondInner); }
    }

    fn emitBranch(*_, parent_id: Id, branch_id: Id, trailing: []const Comment) {
        const args = CbArgs{ id: branch_id, a: parent_id, comments: trailing };
        if (_.indent_is_space) { _.alignWrap(2, args, cbCondBranch); } else { _.indent(args, cbCondBranch); }
    }

    fn consequentAndAlternate(*_, n: Node, yes: Id, no: Id) {
        const yk = _.kind(yes);
        const is_nested = yk == .Cond || yk == .Conditional;
        _.line(); _.keyword("?");
        if (is_nested) _.tokenIfFits("(");
        let empty: [0]Comment = undefined;
        const after_yes = if (is_nested || n.kind != .Cond) empty[0..0] else _.lineCommentAfter(n, yes, "");
        const parent_id = _.node(yes).parent;
        _.emitBranch(parent_id, yes, after_yes);
        _.flushTrailingComments(after_yes);
        if (is_nested) _.tokenIfFits(")");
        _.line(); _.keyword(":");
        _.emitBranch(parent_id, no, empty[0..0]);
    }

    fn jsxChainExpression(*_, id: Id, branch: Branch) {
        const n = _.node(id); const is_cond = n.kind == .Cond;
        const is_bare = switch (n.kind) {
            .Ident => n.op == .Undefined, .Null => true,
            else => is_cond && branch == .Alternate,
        };
        if (is_bare) { if (is_cond) { _.conditionalLike(id, true); } else { _.expr(id); } return; }
        const cs = _.commentsLeading(_.node(n.parent), id);
        for (it of cs) { if (!it.is_first_on_line) { _.giveUp(); return; } }
        _.tokenIfBreaks("(");
        _.softBlockIndent(CbArgs{ id: id, flag_a: is_cond, comments: cs }, cbJsxChainBody);
        _.tokenIfBreaks(")");
    }

    fn sequence(*_, id: Id) {
        const pk = _.parentKind(id);
        const args = CbArgs{ id: id, flag_a: pk == .For || pk == .ExprStmt };
        switch (pk) {
            .Arrow => _.group(args, cbSeqSoftIndent),
            .Return, .Throw => _.group(args, cbSeqReturnSoftIndent),
            else => _.group(args, cbSeqInner),
        }
    }
}
