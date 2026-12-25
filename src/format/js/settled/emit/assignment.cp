// Source: bun-v1.5.0 src/format/js/settled/emit/assignment.rs | Eco: standalone
//! Assignments, declarators, object properties, class fields, and assignment-like layout rules.

import tree from "../tree.cp";
import comments_mod from "./comments.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const OwnedList = tree.OwnedList; pub const Comment = comments_mod.Comment;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum Language: u8 { Js, Jsx, Ts, Tsx, Dts }
pub enum QuoteProperties: u8 { AsNeeded, Consistent, Preserve }
pub type GroupId = u32;
pub struct Span { start: u32 = 0, end: u32 = 0 }

pub enum Layout: u8 {
    Fluid, BreakAfterOperator, NeverBreakAfterOperator, Chain, ChainTail, BreakLeftHandSide, ChainTailArrowFunction,

    fn hasGroupAroundIt(is_left_text: bool): bool {
        return switch (_) {
            .Chain, .ChainTail, .ChainTailArrowFunction => false,
            .BreakAfterOperator => !is_left_text,
            else => true,
        };
    }
}

pub fn operator(node: Node): []const u8 {
    if (node.kind == .Prop || node.kind == .PatternProp) return ":";
    return switch (node.op) {
        .PlusEq => " +=", .MinusEq => " -=", .StarEq => " *=", .StarStarEq => " **=",
        .SlashEq => " /=", .PercentEq => " %=", .ShlEq => " <<=", .ShrEq => " >>=",
        .UShrEq => " >>>=", .AmpEq => " &=", .BarEq => " |=", .CaretEq => " ^=",
        .AmpAmpEq => " &&=", .BarBarEq => " ||=", .QuestionQuestionEq => " ??=",
        else => " =",
    };
}

fn indexOfAny(haystack: []const u8, needles: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        for (n of needles) { if (haystack[i] == n) return i; }
    }
    return null;
}

fn containsChar(haystack: []const u8, needle: u8): bool {
    for (b of haystack) { if (b == needle) return true; }
    return false;
}

fn lastIndexOfChar(haystack: []const u8, needle: u8): usize? {
    let i = haystack.len;
    while (i > 0) { i -= 1; if (haystack[i] == needle) return i; }
    return null;
}

fn stringWidth(text: []const u8): usize {
    let w: usize = 0; let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) { w += 1; i += 1; }
        else { const seq: usize = if (b < 0xE0) 2 else if (b < 0xF0) 3 else 4; w += 1; i += if (i + seq <= text.len) seq else 1; }
    }
    return w;
}

fn wtf8LenUtf16(text: []const u8): usize {
    let units: usize = 0; let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b < 0x80) { units += 1; i += 1; }
        else if (b < 0xE0) { units += 1; i += if (i + 2 <= text.len) 2 else 1; }
        else if (b < 0xF0) { units += 1; i += if (i + 3 <= text.len) 3 else 1; }
        else { units += 2; i += if (i + 4 <= text.len) 4 else 1; }
    }
    return units;
}

/// Checks if a string key's unquoted content is a valid JS identifier name.
pub fn isNameWithoutQuotes(content: []const u8, flavor: Flavor): bool {
    * = flavor;
    if (content.len == 0) return false;
    const f = content[0];
    if (!((f >= 'a' && f <= 'z') || (f >= 'A' && f <= 'Z') || f == '_' || f == '$')) return false;
    let i: usize = 1;
    while (i < content.len) : (i += 1) {
        const b = content[i];
        if (!((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_' || b == '$')) return false;
    }
    return true;
}

/// Checks if a string key's content is a simple non-negative canonical integer literal.
pub fn isSimpleNumber(content: []const u8): bool {
    if (content.len == 0) return false;
    if (content.len == 1) return content[0] >= '0' && content[0] <= '9';
    if (content[0] < '1' || content[0] > '9') return false;
    for (b of content) { if (b < '0' || b > '9') return false; }
    return true;
}

fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }
fn emptyComments(): []const Comment { let empty: [0]Comment = undefined; return empty[0..0]; }

pub struct AssignCbArgs { id: Id = NONE, right: Id = NONE, layout: Layout = .Fluid, node: Node = tree.NODE_NONE }

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const UsizeFn = *const fn (*!?) usize; pub const GroupIdFn = *const fn (*!?) GroupId;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const SpanFn = *const fn (*!?, u32, u32) void; pub const SpanWidthFn = *const fn (*!?, Span) usize;
pub const StrFn = *const fn (*!?, []const u8) void; pub const NodeRefFn = *const fn (*!?, Node) void;
pub const GroupFromFn = *const fn (*!?, usize, bool) void;
pub const CommentsLeadingFn = *const fn (*!?, Node, Id) []const Comment;
pub const CommentsBoolFn = *const fn (*!?, []const Comment) bool;
pub const LeadingCommentsOfFn = *const fn (*!?, Id, []const Comment) void;
pub const ArrowWithLayoutFn = *const fn (*!?, Id, Layout) void;
pub const LeftTextCheckFn = *const fn (*!?, usize) bool;
pub const LeftBreakCheckFn = *const fn (*!?, usize, Flavor) bool;
pub const TypeArgsWillBreakFn = *const fn (*!?, Id) bool;
pub const AssignCb = *const fn (*AssignmentEmitter, AssignCbArgs) void;
pub const WrapFn = *const fn (*!?, *AssignmentEmitter, AssignCbArgs, AssignCb) void;
pub const WrapBoolFn = *const fn (*!?, *AssignmentEmitter, AssignCbArgs, AssignCb) bool;
pub const GroupIfFn = *const fn (*!?, bool, *AssignmentEmitter, AssignCbArgs, AssignCb) void;
pub const IndentIfBreaksFn = *const fn (*!?, GroupId, *AssignmentEmitter, AssignCbArgs, AssignCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *AssignmentEmitter, AssignCbArgs, AssignCb) void;

pub struct AssignmentHooks {
    ctx: *!? = null, give_up_fn: VoidFn? = null, not_flat_fn: VoidFn? = null,
    is_flat_fn: BoolFn? = null, flat_is_on_fn: BoolFn? = null,
    set_flat_matches_and_fn: *const fn (*!?, bool) void = cbNoopSetFlat,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null,
    list_of_fn: ListOfFn? = null, args_fn: ListFn? = null, span_width_fn: SpanWidthFn? = null,
    token_fn: StrFn? = null, space_fn: VoidFn? = null, line_fn: VoidFn? = null, boundary_fn: VoidFn? = null,
    source_fn: SpanFn? = null, source_of_fn: IdFn? = null, string_fn: IdFn? = null, number_fn: IdFn? = null,
    expr_fn: IdFn? = null, expr_without_shortcut_fn: IdFn? = null,
    pattern_fn: IdFn? = null, pattern_without_shortcut_fn: IdFn? = null,
    type_annotation_fn: IdFn? = null, member_decorators_fn: NodeRefFn? = null,
    arrow_with_layout_fn: ArrowWithLayoutFn? = null, is_chain_root_fn: IdBoolFn? = null,
    should_inline_logical_fn: IdBoolFn? = null, has_comments_around_items_fn: IdBoolFn? = null,
    is_member_call_chain_fn: IdBoolFn? = null, comments_leading_fn: CommentsLeadingFn? = null,
    has_line_break_after_fn: CommentsBoolFn? = null, has_indentable_block_fn: CommentsBoolFn? = null,
    leading_comments_of_fn: LeadingCommentsOfFn? = null, group_id_fn: GroupIdFn? = null,
    indented_line_group_fn: IdFn? = null, reserve_tag_fn: UsizeFn? = null, group_from_fn: GroupFromFn? = null,
    is_left_text_fn: LeftTextCheckFn? = null, left_may_directly_break_fn: LeftBreakCheckFn? = null,
    type_args_will_break_fn: TypeArgsWillBreakFn? = null,
    group_fn: WrapFn? = null, group_if_fn: GroupIfFn? = null, exactly_fn: WrapFn? = null,
    has_line_fn: WrapBoolFn? = null, soft_line_indent_or_space_fn: WrapFn? = null,
    indent_if_group_breaks_fn: IndentIfBreaksFn? = null, shortcut_fn: ShortcutFn? = null,
}

fn cbNoopSetFlat(ctx: *!?, ok: bool) { * = ctx; * = ok; }
fn cbFlatAssign(e: *AssignmentEmitter, a: AssignCbArgs) { e.leftSide(a.id); e.token(operator(a.node)); e.line(); e.rightSideOfAssignment(a.node, a.right, .Fluid); }
fn cbNameAssign(e: *AssignmentEmitter, a: AssignCbArgs) { e.sourceOf(a.node.a); e.token(operator(a.node)); e.afterOperator(a.node, a.right, a.layout); }
fn cbLeftSide(e: *AssignmentEmitter, a: AssignCbArgs) { e.leftSide(a.id); }
fn cbFlatOnAssign(e: *AssignmentEmitter, a: AssignCbArgs) { e.groupIf(a.layout != .BreakLeftHandSide, a, cbLeftSide); e.token(operator(a.node)); e.afterOperator(a.node, a.right, a.layout); }
fn cbRightSide(e: *AssignmentEmitter, a: AssignCbArgs) { e.rightSideOfAssignment(a.node, a.right, a.layout); }
fn cbSoftLineRight(e: *AssignmentEmitter, a: AssignCbArgs) { e.softLineIndentOrSpace(a, cbRightSide); }
fn cbArrowWithLayout(e: *AssignmentEmitter, a: AssignCbArgs) { if (f := e.hooks.arrow_with_layout_fn) f(e.hooks.ctx, a.right, a.layout); }

pub struct AssignmentEmitter {
    src: []const u8 = "", flavor: Flavor = .Prettier, language: Language = .Tsx,
    quote_properties: QuoteProperties = .AsNeeded, indent_width: usize = 2, line_width: usize = 80,
    hooks: AssignmentHooks = AssignmentHooks{},

    fn isTypescript(): bool { return _.language == .Ts || _.language == .Tsx || _.language == .Dts; }
    fn isJavascript(): bool { return _.language == .Js || _.language == .Jsx; }
    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn args(id: Id): []const Id { if (f := _.hooks.args_fn) return f(_.hooks.ctx, id); return emptyIds(); }

    fn textOf(id: Id): []const u8 {
        const n = _.node(id); const s: usize = @intCast(n.start); const e: usize = @intCast(n.end);
        return if (s > _.src.len || e > _.src.len || s > e) "" else _.src[s..e];
    }

    fn span(id: Id): Span { const n = _.node(id); return Span{ start: n.start, end: n.end }; }

    fn spanWidth(sp: Span): usize {
        if (f := _.hooks.span_width_fn) return f(_.hooks.ctx, sp);
        const s: usize = @intCast(sp.start); const e: usize = @intCast(sp.end);
        return if (s > _.src.len || e > _.src.len || s > e) 0 else stringWidth(_.src[s..e]);
    }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn notFlat(*_) { if (f := _.hooks.not_flat_fn) f(_.hooks.ctx); }
    fn isFlat(): bool { if (f := _.hooks.is_flat_fn) return f(_.hooks.ctx); return false; }
    fn flatIsOn(): bool { if (f := _.hooks.flat_is_on_fn) return f(_.hooks.ctx); return false; }
    fn reserveTag(*_): usize { if (f := _.hooks.reserve_tag_fn) return f(_.hooks.ctx); return 0; }
    fn isLeftText(from_idx: usize): bool { if (f := _.hooks.is_left_text_fn) return f(_.hooks.ctx, from_idx); return false; }
    fn leftMayDirectlyBreak(from_idx: usize): bool { if (f := _.hooks.left_may_directly_break_fn) return f(_.hooks.ctx, from_idx, _.flavor); return false; }
    fn token(*_, tok: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, tok); }
    fn tokenIf(*_, cond: bool, tok: []const u8) { if (cond) _.token(tok); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn source(*_, s: u32, e: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, s, e); }
    fn sourceOf(*_, id: Id) { if (f := _.hooks.source_of_fn) f(_.hooks.ctx, id); }
    fn string(*_, id: Id) { if (f := _.hooks.string_fn) f(_.hooks.ctx, id); }
    fn number(*_, id: Id) { if (f := _.hooks.number_fn) f(_.hooks.ctx, id); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn exprWithoutShortcut(*_, id: Id) { if (f := _.hooks.expr_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn pattern(*_, id: Id) { if (f := _.hooks.pattern_fn) f(_.hooks.ctx, id); }
    fn patternWithoutShortcut(*_, id: Id) { if (f := _.hooks.pattern_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn typeAnnotation(*_, id: Id) { if (f := _.hooks.type_annotation_fn) f(_.hooks.ctx, id); }
    fn memberDecorators(*_, n: Node) { if (f := _.hooks.member_decorators_fn) f(_.hooks.ctx, n); }
    fn isChainRoot(id: Id): bool { if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id); return false; }
    fn shouldInlineLogical(id: Id): bool { if (f := _.hooks.should_inline_logical_fn) return f(_.hooks.ctx, id); return false; }
    fn hasCommentsAroundItems(id: Id): bool { if (f := _.hooks.has_comments_around_items_fn) return f(_.hooks.ctx, id); return false; }
    fn isMemberCallChain(id: Id): bool { if (f := _.hooks.is_member_call_chain_fn) return f(_.hooks.ctx, id); return false; }
    fn commentsLeading(n: Node, child: Id): []const Comment { if (f := _.hooks.comments_leading_fn) return f(_.hooks.ctx, n, child); return emptyComments(); }
    fn hasLineBreakAfter(cs: []const Comment): bool { if (f := _.hooks.has_line_break_after_fn) return f(_.hooks.ctx, cs); return false; }
    fn hasIndentableBlock(cs: []const Comment): bool { if (f := _.hooks.has_indentable_block_fn) return f(_.hooks.ctx, cs); return false; }
    fn leadingCommentsOf(*_, id: Id, cs: []const Comment) { if (f := _.hooks.leading_comments_of_fn) f(_.hooks.ctx, id, cs); }
    fn groupId(*_): GroupId { if (f := _.hooks.group_id_fn) return f(_.hooks.ctx); return 0; }
    fn indentedLineGroup(*_, gid: GroupId) { if (f := _.hooks.indented_line_group_fn) f(_.hooks.ctx, gid); }
    fn group(*_, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn groupIf(*_, cond: bool, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.group_if_fn) { f(_.hooks.ctx, cond, _, a, cb); } else { cb(_, a); } }
    fn exactly(*_, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.exactly_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn hasLine(*_, a: AssignCbArgs, cb: AssignCb): bool { if (f := _.hooks.has_line_fn) return f(_.hooks.ctx, _, a, cb); return false; }
    fn softLineIndentOrSpace(*_, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.soft_line_indent_or_space_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn indentIfGroupBreaks(*_, gid: GroupId, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.indent_if_group_breaks_fn) { f(_.hooks.ctx, gid, _, a, cb); } else { cb(_, a); } }
    fn shortcut(*_, id: Id, a: AssignCbArgs, cb: AssignCb) { if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, a, cb); } else { cb(_, a); } }

    /// The key of `owner`, a property or member, with its brackets.
    fn key(*_, owner: Id) {
        const n = _.node(owner);
        if (n.has(Flag.COMPUTED)) { _.token("["); _.expr(n.a); _.token("]"); return; }
        const k = _.node(n.a);
        switch (k.kind) {
            .Str => _.stringKey(n),
            .Num => _.number(n.a),
            else => _.source(k.start, k.end),
        }
    }

    fn isConsistentKeyCandidate(it: Node): bool {
        if (it.has(Flag.COMPUTED)) return false;
        return switch (it.kind) {
            .Prop, .PatternProp => it.op != .Ident,
            .PropertySignature, .MethodSignature, .EnumMember => true,
            else => false,
        };
    }

    /// True if all the keys next to that of `owner` are strings, and one of them needs its quotes.
    fn areKeysConsistentlyQuoted(owner: Node): bool {
        let found_first = false; let all_str = true; let any_needs_quotes = false;
        for (sid of _.list(owner.parent)) {
            const it = _.node(sid);
            if (!_.isConsistentKeyCandidate(it)) continue;
            if (!found_first) {
                found_first = true;
                if (it.a != owner.a) return _.kind(it.a) == .Str;
            }
            if (_.kind(it.a) != .Str) all_str = false;
            const text = _.textOf(it.a);
            if (indexOfAny(text, "-/ :@") != null && !containsChar(text, '\\')) any_needs_quotes = true;
        }
        return found_first && all_str && any_needs_quotes;
    }

    fn stringKey(*_, owner: Node) {
        if (_.quote_properties == .Consistent && !_.areKeysConsistentlyQuoted(owner)) { _.giveUp(); return; }
        if (_.quote_properties == .AsNeeded) {
            const text = _.textOf(owner.a);
            const content: []const u8 = if (text.len >= 2) text[1..text.len - 1] else "";
            let keeps_quotes = false;
            if (owner.kind == .MethodSignature && std.mem.eql(u8, content, "new")) {
                keeps_quotes = true;
            } else if (owner.kind == .Field && _.isTypescript() && !owner.has(Flag.ABSTRACT)) {
                keeps_quotes = true;
            } else {
                keeps_quotes = !isNameWithoutQuotes(content, _.flavor) && !(_.isJavascript() && isSimpleNumber(content));
            }
            if (!keeps_quotes) { _.giveUp(); return; }
        }
        _.string(owner.a);
    }

    fn isShortKey(*_, owner: Node): bool {
        const limit = _.indent_width + 3;
        const text = _.textOf(owner.a);
        if (!owner.has(Flag.COMPUTED)) return text.len < limit || stringWidth(text) < limit;
        if (_.spanWidth(_.span(owner.a)) + 2 >= limit) return false;
        const k = _.kind(owner.a);
        if (k == .Ident || k == .Num || k == .Str || _.flavor == .Oxfmt) return true;
        if (k == .Dot || k == .Index || k == .Call || k == .Template || k == .Binary) return false;
        _.giveUp();
        return false;
    }

    fn memberModifiers(*_, n: Node) {
        if ((n.flags & ~Flag.ODD) < Flag.DECLARE) return;
        _.tokenIf(n.has(Flag.DECLARE), "declare "); _.tokenIf(n.has(Flag.PUBLIC), "public ");
        _.tokenIf(n.has(Flag.PROTECTED), "protected "); _.tokenIf(n.has(Flag.PRIVATE), "private ");
        _.tokenIf(n.has(Flag.STATIC), "static "); _.tokenIf(n.has(Flag.ABSTRACT), "abstract ");
        _.tokenIf(n.has(Flag.OVERRIDE), "override "); _.tokenIf(n.has(Flag.READONLY), "readonly ");
    }

    fn leftSide(*_, id: Id) {
        const n = _.node(id);
        switch (n.kind) {
            .Declarator => {
                _.patternWithoutShortcut(n.a);
                _.tokenIf(n.has(Flag.DEFINITE), "!");
                _.typeAnnotation(n.b);
            },
            .Assign => _.expr(n.a),
            .Field => {
                _.memberDecorators(n); _.memberModifiers(n); _.key(id);
                _.tokenIf(n.has(Flag.OPTIONAL), "?"); _.tokenIf(n.has(Flag.DEFINITE), "!");
                _.typeAnnotation(n.b);
            },
            else => _.key(id),
        }
    }

    /// A `Declarator`, `Assign` or `Field`, or a `Prop` or `PatternProp` with a colon.
    fn assignmentLike(*_, id: Id) {
        const n = _.node(id);
        const right = if (n.kind == .Declarator || n.kind == .Field) n.c else n.b;
        if (right == NONE) { _.leftSide(id); return; }
        if (_.isFlat()) {
            const pk = _.kind(n.parent);
            const is_in_chain = n.kind == .Assign && (pk == .Declarator || pk == .Assign);
            _.groupIf(!is_in_chain, AssignCbArgs{ id: id, right: right, layout: .Fluid, node: n }, cbFlatAssign);
            return;
        }
        const is_key = n.kind == .Prop || n.kind == .PatternProp;
        const is_name = _.kind(n.a) == .Ident && switch (n.kind) {
            .Declarator => n.b == NONE,
            .Field => false,
            else => !n.has(Flag.COMPUTED),
        };
        const is_left_short = is_key && _.isShortKey(n);
        if (is_name) {
            const layout = _.assignmentLayout(id, right, is_left_short, false);
            _.groupIf(layout.hasGroupAroundIt(true), AssignCbArgs{ id: id, right: right, layout: layout, node: n }, cbNameAssign);
            return;
        }
        if (_.flatIsOn()) {
            const left_may_break = _.leftSideMayBreak(id);
            const layout = _.assignmentLayout(id, right, is_left_short, left_may_break);
            _.groupIf(layout.hasGroupAroundIt(false), AssignCbArgs{ id: id, right: right, layout: layout, node: n }, cbFlatOnAssign);
            return;
        }
        const outer_group = _.reserveTag();
        const left_group = _.reserveTag();
        _.exactly(AssignCbArgs{ id: id, right: right, layout: .Fluid, node: n }, cbLeftSide);
        const is_left_text = _.isLeftText(left_group + 1);
        const left_may_break = !is_left_text && _.leftMayDirectlyBreak(left_group + 1);
        const layout = _.assignmentLayout(id, right, is_left_short, left_may_break);
        const groups_left = layout != .BreakLeftHandSide && !(is_left_text && layout.hasGroupAroundIt(false));
        if (groups_left) { if (f := _.hooks.group_from_fn) f(_.hooks.ctx, left_group, false); }
        _.token(operator(n));
        _.afterOperator(n, right, layout);
        if (layout.hasGroupAroundIt(is_left_text)) { if (f := _.hooks.group_from_fn) f(_.hooks.ctx, outer_group, false); }
    }

    /// `may_directly_break`, during a comparison.
    fn leftSideMayBreak(*_, id: Id): bool {
        const n = _.node(id); const target = _.node(n.a);
        const is_pattern = target.kind == .ObjectPattern || target.kind == .ArrayPattern || target.kind == .Object || target.kind == .Array;
        if ((is_pattern && target.len > 0 && !n.has(Flag.COMPUTED)) || (n.kind == .Field && n.d != NONE)) return true;
        const ty = if (n.kind == .Declarator || n.kind == .Field) n.b else NONE;
        const ty_node = _.node(ty);
        if (ty_node.has(Flag.MULTILINE)) {
            _.hooks.set_flat_matches_and_fn(_.hooks.ctx, !containsChar(_.textOf(ty), '`'));
            return true;
        }
        if ((ty_node.kind == .None || ty_node.kind == .TypeKeyword)
            && (target.kind == .Ident || target.kind == .Str || target.kind == .Num || target.kind == .PrivateName))
        {
            return false;
        }
        if (indexOfAny(_.textOf(n.a), "(\n") != null) { _.notFlat(); return false; }
        return _.hasLine(AssignCbArgs{ id: id, right: NONE, layout: .Fluid, node: n }, cbLeftSide);
    }

    fn commentsBeforeRightSide(n: Node, right: Id): []const Comment {
        return if (n.kind == .PatternProp || _.kind(right) == .Jsx) emptyComments() else _.commentsLeading(n, right);
    }

    fn rightSideOfAssignment(*_, n: Node, right: Id, layout: Layout) {
        const comments = _.commentsBeforeRightSide(n, right);
        if (comments.len > 0) {
            const val = _.node(right);
            if (val.kind == .Assign || (val.kind == .Arrow && _.kind(val.d) == .Arrow)) { _.giveUp(); return; }
            _.leadingCommentsOf(right, comments);
        }
        if (n.kind == .PatternProp) { _.pattern(right); return; }
        const rk = _.kind(right);
        if (rk == .Arrow) {
            if (layout == .ChainTailArrowFunction) { _.giveUp(); }
            else { _.shortcut(right, AssignCbArgs{ id: NONE, right: right, layout: layout, node: n }, cbArrowWithLayout); }
        } else if (rk == .Assign) {
            _.exprWithoutShortcut(right);
        } else {
            _.expr(right);
        }
    }

    fn afterOperator(*_, n: Node, right: Id, layout: Layout) {
        const cb_args = AssignCbArgs{ id: NONE, right: right, layout: layout, node: n };
        switch (layout) {
            .Fluid => {
                const gid = _.groupId();
                _.indentedLineGroup(gid); _.boundary();
                _.indentIfGroupBreaks(gid, cb_args, cbRightSide);
            },
            .BreakAfterOperator => _.group(cb_args, cbSoftLineRight),
            .NeverBreakAfterOperator => { _.space(); _.rightSideOfAssignment(n, right, layout); },
            .ChainTailArrowFunction => _.rightSideOfAssignment(n, right, layout),
            .BreakLeftHandSide => { _.space(); _.group(cb_args, cbRightSide); },
            .Chain => { _.line(); _.rightSideOfAssignment(n, right, layout); },
            .ChainTail => _.softLineIndentOrSpace(cb_args, cbRightSide),
        }
    }

    fn assignmentLayout(*_, id: Id, right: Id, is_left_short: bool, left_may_break: bool): Layout {
        const n = _.node(id); const val = _.node(right);
        const is_expression = n.kind != .PatternProp;
        const is_default = val.kind == .Assign && val.has(Flag.TARGET);
        if (is_expression) {
            if (cl := _.chainLayout(id, val)) return cl;
            if (val.kind == .Assign && !is_default && _.kind(val.b) == .Assign) return .BreakAfterOperator;
            const comments = _.commentsBeforeRightSide(n, right);
            if (_.hasLineBreakAfter(comments) || _.hasIndentableBlock(comments)) return .BreakAfterOperator;
            if (val.kind == .Call && _.node(val.a).op == .Require && _.kind(val.a) == .Ident && !_.isChainRoot(right)) {
                return .NeverBreakAfterOperator;
            }
        }
        if (_.isComplexDestructuring(n)
            || (n.kind == .Declarator && (_.isComplexTypeAnnotation(n.b) || (left_may_break && val.kind == .Arrow))))
        {
            return .BreakLeftHandSide;
        }
        if (is_expression && _.shouldBreakAfterOperator(right, is_left_short)) return .BreakAfterOperator;
        const stays_on_line = is_expression
            && (val.kind == .Class || val.kind == .Template || val.kind == .Tagged || val.kind == .Bool || val.kind == .Num);
        return if (!left_may_break && (is_left_short || stays_on_line)) .NeverBreakAfterOperator else .Fluid;
    }

    fn chainLayout(id: Id, right: Node): Layout? {
        const n = _.node(id);
        if (n.kind != .Assign) return null;
        const parent = _.node(n.parent);
        const right_is_tail = right.kind != .Assign;
        let is_eligible = false;
        if (parent.kind == .Declarator) { is_eligible = !right_is_tail; }
        else if (parent.kind == .Assign) { is_eligible = !parent.has(Flag.TARGET) && (!right_is_tail || _.kind(parent.parent) != .ExprStmt); }
        if (!is_eligible) return null;
        if (right.kind == .Assign) return .Chain;
        if (right.kind == .Arrow && _.kind(right.d) == .Arrow) return .ChainTailArrowFunction;
        return .ChainTail;
    }

    fn isComplexDestructuring(n: Node): bool {
        const left = _.node(n.a);
        const ok_pair = (n.kind == .Declarator && left.kind == .ObjectPattern) || (n.kind == .Assign && left.kind == .Object);
        if (!ok_pair || left.len <= 2) return false;
        for (it of _.listOf(left)) {
            const prop = _.node(it);
            if (prop.kind == .PatternProp) { if (prop.op != .Ident || _.kind(prop.b) == .AssignPattern) return true; }
            else if (prop.kind == .Prop) { if (prop.op != .Ident || prop.b != NONE) return true; }
        }
        return false;
    }

    fn isComplexTypeAnnotation(ty: Id): bool {
        const n = _.node(ty);
        if (n.kind != .TypeRef) return false;
        const type_args = _.list(n.b);
        if (type_args.len <= 1) return false;
        for (it of type_args) {
            const k = _.kind(it);
            if (k == .Conditional || (k == .TypeRef && _.node(it).b != NONE)) return true;
        }
        return false;
    }

    fn breaksAsBinary(id: Id): bool {
        const k = _.kind(id);
        return if (k == .Logical) !_.shouldInlineLogical(id) else k == .Binary;
    }

    fn shouldBreakAfterOperator(*_, right: Id, is_left_short: bool): bool {
        switch (_.kind(right)) {
            .Binary, .Logical => return _.breaksAsBinary(right),
            .Seq => return true,
            .Cond => return _.breaksAsBinary(_.node(right).a),
            .Class => return false,
            else => {},
        }
        if (is_left_short) return false;
        let inner = right;
        while (true) {
            const n = _.node(inner);
            if (n.kind == .Unary || n.kind == .Await || (n.kind == .Yield && n.a != NONE)
                || (n.kind == .NonNull && !_.isChainRoot(inner)))
            {
                inner = n.a;
            } else {
                break;
            }
        }
        return _.kind(inner) == .Str || _.isPoorlyBreakableMemberOrCallChain(inner);
    }

    fn isPoorlyBreakableMemberOrCallChain(*_, id: Id): bool {
        const threshold = _.line_width / 4;
        let calls = OwnedList<Id>.init();
        let current = id; let is_chain = false;
        while (true) {
            const n = _.node(current);
            if (n.kind == .NonNull) {}
            else if (n.kind == .Call) {
                const call_args = _.args(current);
                if (call_args.len == 0) {}
                else if (call_args.len == 1 && _.isShortArgument(call_args[0], threshold) && !_.hasCommentsAroundItems(n.c)) {}
                else { return false; }
                is_chain = true; calls.push(current);
            } else if (n.kind == .Dot || n.kind == .Index) { is_chain = true; }
            else if (n.kind == .Ident || n.kind == .This) { break; }
            else { return false; }
            current = n.a;
        }
        const call_slice = calls.slice();
        if (call_slice.len == 0) return is_chain;
        if (_.flavor == .Oxfmt && _.node(call_slice[0]).has(Flag.COMMENT)) return false;
        for (call of call_slice) { if (_.isComplexTypeArguments(_.node(call).b)) return false; }
        const checked: usize = if (_.flavor == .Oxfmt) 1 else call_slice.len;
        let i: usize = 0;
        while (i < checked) : (i += 1) {
            const call = call_slice[i];
            const callee = _.node(call).a;
            const ck = _.kind(callee);
            const is_chain_callee = ck == .Dot || ck == .Index || (ck == .Call && _.flavor == .Oxfmt);
            if (!_.isChainRoot(callee) && is_chain_callee && _.isMemberCallChain(call)) return false;
        }
        return true;
    }

    fn textLenForFlavor(text: []const u8): usize { return if (_.flavor == .Oxfmt) text.len else wtf8LenUtf16(text); }

    fn isShortArgument(id: Id, threshold: usize): bool {
        let cur = id;
        while (_.kind(cur) == .Unary) cur = _.node(cur).a;
        const n = _.node(cur); const text = _.textOf(cur);
        return switch (n.kind) {
            .Ident => text.len <= threshold,
            .Regex => {
                const end = lastIndexOfChar(text, '/') ?? 0;
                const inner: []const u8 = if (end >= 1) text[1..end] else "";
                return _.textLenForFlavor(inner) <= threshold;
            },
            .Str => if (_.flavor == .Oxfmt) stringWidth(text) <= threshold else _.textLenForFlavor(text) <= threshold,
            .Template => n.len == 1 && _.textLenForFlavor(text) <= threshold + 2 && !n.has(Flag.MULTILINE),
            .Call => {
                const limit: usize = if (threshold >= 2) threshold - 2 else 0;
                return _.args(cur).len == 0 && _.kind(n.a) == .Ident && _.textOf(n.a).len <= limit && !_.isChainRoot(cur);
            },
            .This, .Null, .BigInt, .Bool, .Num => true,
            else => false,
        };
    }

    fn isComplexTypeArguments(*_, type_args: Id): bool {
        const items = _.list(type_args);
        if (items.len == 0) return false;
        if (items.len > 1) return true;
        const ok = _.kind(items[0]);
        if (ok == .Union || ok == .Intersection || ok == .TypeLiteral) return true;
        if (_.flatIsOn()) {
            _.hooks.set_flat_matches_and_fn(_.hooks.ctx, !_.node(type_args).has(Flag.MULTILINE));
            return false;
        }
        if (f := _.hooks.type_args_will_break_fn) return f(_.hooks.ctx, type_args);
        return false;
    }
}
