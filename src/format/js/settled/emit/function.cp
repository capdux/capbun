// Source: bun-v1.5.0 src/format/js/settled/emit/function.rs | Eco: standalone
//! Functions, arrow functions, parameters and type parameters.

import tree from "../tree.cp";
import assignment from "./assignment.cp";
import comments_mod from "./comments.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const OwnedList = tree.OwnedList; pub const Layout = assignment.Layout;
pub const Comment = comments_mod.Comment;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum Language: u8 { Js, Jsx, Ts, Tsx, Dts }
pub enum LineMode: u8 { SoftOrSpace, Soft, Hard, Empty }
pub enum TrailingCommas: u8 { None, ES5, All, Arguments }
pub enum Fallback: u8 { Flattest, FlattestIfStable, MostExpanded }
pub type GroupId = u32; pub type Interned = u32; pub type ElemHandle = u32;
pub struct Span { start: u32 = 0, end: u32 = 0 }

pub enum Grouped: u8 { First, Last }
pub struct ArrowOptions { assignment_layout: Layout? = null, grouped: Grouped? = null, caches: bool = false }
pub enum FunctionOptions: u8 { None, Cached, Grouped }

pub union(enum) ExprOptions {
    None, Arrow: ArrowOptions, Function: FunctionOptions,
    fn ofArrow(): ArrowOptions { return switch (_) { .Arrow => |o| o, else => ArrowOptions{} }; }
    fn ofFunction(): FunctionOptions { return switch (_) { .Function => |o| o, else => .None }; }
}

pub enum Part: u8 { Head, Parameters, EmptyParameters, ReturnType, Body }
pub struct CacheEntry { id: Id = NONE, part: Part = .Head, elem: ElemHandle = 0 }

/// Owned cache mapping `(Id, Part)` to interned element handles via RAII `OwnedList`.
pub struct PartCache {
    entries: OwnedList<CacheEntry> = OwnedList<CacheEntry>.init(),
    static fn init(): PartCache { let c = PartCache{}; return move c; }
    fn clear(*_) { _.entries.clear(); }
    fn get(id: Id, part: Part): ElemHandle? {
        for (entry of _.entries.slice()) { if (entry.id == id && entry.part == part) return entry.elem; }
        return null;
    }
    fn put(*_, id: Id, part: Part, elem: ElemHandle) { _.entries.push(CacheEntry{ id: id, part: part, elem: elem }); }
}

pub struct FnCbArgs {
    id: Id = NONE, aux: Id = NONE, tail: Id = NONE, group_id: GroupId? = null,
    flag_a: bool = false, flag_b: bool = false, flag_c: bool = false, flag_d: bool = false,
    interned_a: Interned = 0, interned_b: Interned = 0,
    arrow_opts: ArrowOptions = ArrowOptions{}, node: Node = tree.NODE_NONE,
}

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const U32Fn = *const fn (*!?) u32; pub const IdFn = *const fn (*!?, Id) void;
pub const IdBoolFn = *const fn (*!?, Id) bool; pub const U32BoolFn = *const fn (*!?, u32) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const StrFn = *const fn (*!?, []const u8) void; pub const LineModeFn = *const fn (*!?, LineMode) void;
pub const TrailingFn = *const fn (*!?, TrailingCommas) void; pub const NodeRefFn = *const fn (*!?, Node) void;
pub const DecoratorsFn = *const fn (*!?, Id, bool) void; pub const EmptyLineFn = *const fn (*!?, Id, Span?) bool;
pub const CommentsLeadingFn = *const fn (*!?, Node, Id) []const Comment;
pub const CommentsBoolFn = *const fn (*!?, []const Comment) bool;
pub const LeadingCommentsOfFn = *const fn (*!?, Id, []const Comment) void;
pub const InternedFn = *const fn (*!?, Interned) void; pub const InternedBoolFn = *const fn (*!?, Interned) bool;
pub const ElemFn = *const fn (*!?, ElemHandle?) void;
pub const BestFittingFn = *const fn (*!?, []const Interned, Fallback) void;
pub const FnCb = *const fn (*FunctionEmitter, FnCbArgs) void;
pub const WrapFn = *const fn (*!?, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const GroupIfFn = *const fn (*!?, bool, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const GroupWithFn = *const fn (*!?, bool, GroupId?, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const IndentIfBreaksFn = *const fn (*!?, GroupId, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const IfBreaksFn = *const fn (*!?, GroupId?, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const ShortcutInGroupFn = *const fn (*!?, Id, Id, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const CaptureFn = *const fn (*!?, *FunctionEmitter, FnCbArgs, FnCb) Interned;
pub const InternFn = *const fn (*!?, *FunctionEmitter, FnCbArgs, FnCb) ElemHandle?;
pub const WatchedSigFn = *const fn (*!?, Id, *FunctionEmitter, FnCbArgs, FnCb) void;
pub const SepCb = *const fn (*FunctionEmitter, Id, Id, Span?) void;
pub const ItemCb = *const fn (*FunctionEmitter, Id) void;
pub const TrailCb = *const fn (*FunctionEmitter, Id, bool) void;
pub const ItemsFn = *const fn (*!?, Id, u32, *FunctionEmitter, SepCb, ItemCb, TrailCb) void;
pub const CommaSepFn = *const fn (*!?, Id, TrailingCommas?, *FunctionEmitter, ItemCb) void;
pub const CanAvoidParensFn = *const fn (*!?, Id, Id, Id) bool;

pub struct FunctionHooks {
    ctx: *!? = null, give_up_fn: VoidFn? = null, is_safe_to_recurse_fn: BoolFn? = null,
    is_flat_fn: BoolFn? = null, flat_is_on_fn: BoolFn? = null, flat_is_following_fn: BoolFn? = null,
    flat_cursor_fn: U32Fn? = null, follow_forced_breaks_fn: U32Fn? = null,
    set_flat_matches_and_fn: *const fn (*!?, bool) void = cbNoopBool,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, parent_fn: *const fn (*!?, Id) Id = cbNoopParent,
    parent_kind_fn: KindFn? = null, list_fn: ListFn? = null, list_of_fn: ListOfFn? = null, params_fn: ListFn? = null,
    is_on_long_line_fn: U32BoolFn? = null, is_test_call_fn: IdBoolFn? = null, is_callee_fn: IdBoolFn? = null,
    is_line_break_after_decorator_fn: IdBoolFn? = null, is_multiline_template_same_line_fn: IdBoolFn? = null,
    should_hug_union_fn: IdBoolFn? = null, has_comments_around_items_fn: IdBoolFn? = null,
    has_empty_line_before_fn: EmptyLineFn? = null, can_avoid_parens_fn: CanAvoidParensFn? = null,
    comments_leading_fn: CommentsLeadingFn? = null, has_line_break_after_fn: CommentsBoolFn? = null,
    leading_comments_of_fn: LeadingCommentsOfFn? = null, token_fn: StrFn? = null, empty_token_fn: VoidFn? = null,
    keyword_fn: StrFn? = null, space_fn: VoidFn? = null, line_fn: VoidFn? = null, soft_line_fn: VoidFn? = null,
    hard_line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null, expand_parent_fn: VoidFn? = null,
    boundary_fn: VoidFn? = null, semicolon_fn: VoidFn? = null, trailing_comma_fn: TrailingFn? = null,
    token_if_fits_fn: StrFn? = null, may_break_unless_flat_fn: VoidFn? = null, write_nop_fn: VoidFn? = null,
    source_of_fn: IdFn? = null, expr_fn: IdFn? = null, ty_fn: IdFn? = null, pattern_fn: IdFn? = null,
    pattern_without_shortcut_fn: IdFn? = null, type_annotation_fn: IdFn? = null, block_content_fn: IdFn? = null,
    member_modifiers_fn: NodeRefFn? = null, decorators_fn: DecoratorsFn? = null,
    signature_without_lines_fn: InternedFn? = null, captured_fn: InternedFn? = null, will_break_fn: InternedBoolFn? = null,
    element_fn: ElemFn? = null, best_fitting_fn: BestFittingFn? = null, group_id_fn: U32Fn? = null,
    indented_line_group_fn: IdFn? = null, group_fn: WrapFn? = null, group_if_fn: GroupIfFn? = null,
    group_with_fn: GroupWithFn? = null, indent_fn: WrapFn? = null, indent_if_fn: GroupIfFn? = null,
    soft_block_indent_fn: WrapFn? = null, soft_line_indent_or_space_fn: WrapFn? = null,
    indent_if_group_breaks_fn: IndentIfBreaksFn? = null, if_breaks_fn: IfBreaksFn? = null,
    unbreakable_fn: WrapFn? = null, exactly_fn: WrapFn? = null, shortcut_fn: ShortcutFn? = null,
    shortcut_in_group_fn: ShortcutInGroupFn? = null, capture_fn: CaptureFn? = null, variant_fn: CaptureFn? = null,
    intern_fn: InternFn? = null, watched_signature_fn: WatchedSigFn? = null, items_fn: ItemsFn? = null,
    comma_separated_fn: CommaSepFn? = null,
}

fn cbNoopBool(ctx: *!?, ok: bool) { * = ctx; * = ok; }
fn cbNoopParent(ctx: *!?, id: Id): Id { * = ctx; * = id; return NONE; }
fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }
fn emptyComments(): []const Comment { let empty: [0]Comment = undefined; return empty[0..0]; }
fn containsChar(s: []const u8, ch: u8): bool { for (b of s) { if (b == ch) return true; } return false; }
fn containsAnyChar(s: []const u8, needles: []const u8): bool {
    for (b of s) { for (n of needles) { if (b == n) return true; } }
    return false;
}

// ───────────────────────────── callback trampolines ─────────────────────────────

fn cbTypeParamsNone(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameters(a.id, null); }
fn cbFunctionHead(e: *FunctionEmitter, a: FnCbArgs) {
    const n = a.node;
    e.tokenIf(n.has(Flag.DECLARE), "declare "); e.tokenIf(n.has(Flag.ASYNC), "async ");
    e.token("function"); e.tokenIf(n.has(Flag.STAR), "*"); e.space();
    if (n.a != NONE) e.sourceOf(n.a);
    e.groupIf(e.flavor == .Oxfmt, FnCbArgs{ id: n.b }, cbTypeParamsNone);
}
fn cbParamsAndRet(e: *FunctionEmitter, a: FnCbArgs) { e.parametersAndReturnType(a.id, a.flag_a); }
fn cbParamsAndRetExact(e: *FunctionEmitter, a: FnCbArgs) { e.exactly(a, cbParamsAndRet); }
fn cbParamsAndRetOneLine(e: *FunctionEmitter, a: FnCbArgs) { e.signatureOnOneLine(a.node, a, cbParamsAndRet); }
fn cbParamsAndRetShortcut(e: *FunctionEmitter, a: FnCbArgs) { e.shortcutInGroup(a.aux, a.tail, a, cbParamsAndRet); }
fn cbFunctionBody(e: *FunctionEmitter, a: FnCbArgs) { e.functionBody(a.id); }
fn cbFormalParams(e: *FunctionEmitter, a: FnCbArgs) { e.formalParameters(a.id); }
fn cbCachedFormalParams(e: *FunctionEmitter, a: FnCbArgs) { e.cached(a.flag_a, a.id, .Parameters, a, cbFormalParams); }
fn cbTypeAnnotation(e: *FunctionEmitter, a: FnCbArgs) { e.typeAnnotation(a.id); }
fn cbCachedReturnType(e: *FunctionEmitter, a: FnCbArgs) { e.cached(a.flag_a, a.id, .ReturnType, FnCbArgs{ id: a.aux }, cbTypeAnnotation); }
fn cbSigParams(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameters(a.node.b, null); e.formalParameters(a.id); }
fn cbSigReturnType(e: *FunctionEmitter, a: FnCbArgs) {
    const n = a.node;
    if (n.kind == .FnType) { e.space(); e.keyword("=>"); e.ty(n.c); }
    else if (e.kind(n.parent) == .MethodSignature) { e.group(FnCbArgs{ id: n.c }, cbTypeAnnotation); }
    else { e.typeAnnotation(n.c); }
}
fn cbCapturedOnly(e: *FunctionEmitter, a: FnCbArgs) { e.captured(a.interned_a); }
fn cbWriteCapturedPair(e: *FunctionEmitter, a: FnCbArgs) { e.groupIf(a.flag_a, a, cbCapturedOnly); e.captured(a.interned_b); }
fn cbParamSepWithMods(e: *FunctionEmitter, prev: Id, next: Id, comment: Span?) { * = prev; if (e.hasEmptyLineBefore(next, comment)) { e.lineOf(.Empty); } else { e.hardLine(); } }
fn cbParamSepPlain(e: *FunctionEmitter, prev: Id, next: Id, comment: Span?) { * = prev; if (e.hasEmptyLineBefore(next, comment)) { e.lineOf(.Empty); } else { e.line(); } }
fn cbFormalParamSingle(e: *FunctionEmitter, a: FnCbArgs) { e.formalParameter(a.id, false); }
fn cbParamItem(e: *FunctionEmitter, param: Id) { e.shortcut(param, FnCbArgs{ id: param }, cbFormalParamSingle); }
fn cbParamTrailRest(e: *FunctionEmitter, param: Id, is_last: bool) { * = param; if (!is_last) e.token(","); }
fn cbParamTrailArgs(e: *FunctionEmitter, param: Id, is_last: bool) { * = param; if (!is_last) { e.token(","); } else { e.trailingComma(.Arguments); } }
fn cbFormalParamsItems(e: *FunctionEmitter, a: FnCbArgs) {
    const sep: SepCb = if (a.flag_a) cbParamSepWithMods else cbParamSepPlain;
    const trail: TrailCb = if (a.flag_b) cbParamTrailRest else cbParamTrailArgs;
    if (f := e.hooks.items_fn) f(e.hooks.ctx, a.id, e.node(a.id).start, e, sep, cbParamItem, trail);
}
fn cbParamDecorators(e: *FunctionEmitter, a: FnCbArgs) { if (e.isLineBreakAfterDecorator(a.id)) e.expandParent(); e.decorators(a.id, false); }
fn cbUndecoratedHugged(e: *FunctionEmitter, a: FnCbArgs) { e.undecoratedParameter(a.node, true); }
fn cbDecoratedParam(e: *FunctionEmitter, a: FnCbArgs) { e.groupIf(e.flavor == .Oxfmt, FnCbArgs{ id: a.node.d }, cbParamDecorators); e.group(a, cbUndecoratedHugged); }
fn cbUndecParamLeft(e: *FunctionEmitter, a: FnCbArgs) { e.patternWithoutShortcut(a.node.a); e.tokenIf(a.node.has(Flag.OPTIONAL), "?"); e.typeAnnotation(a.node.b); }
fn cbUndecParamGroup(e: *FunctionEmitter, a: FnCbArgs) {
    e.memberModifiers(a.node);
    e.groupIf(a.flag_a && a.node.c != NONE, a, cbUndecParamLeft);
    if (a.node.c != NONE) { e.space(); e.keyword("="); e.expr(a.node.c); }
}
fn cbArrowBodyCall(e: *FunctionEmitter, a: FnCbArgs) { e.arrowBody(a.tail, a.arrow_opts); }
fn cbArrowBodyParensFits(e: *FunctionEmitter, a: FnCbArgs) { e.tokenIfFits("("); e.arrowBody(a.tail, a.arrow_opts); e.tokenIfFits(")"); }
fn cbArrowBodySoftIndent(e: *FunctionEmitter, a: FnCbArgs) { e.softLine(); e.arrowBody(a.tail, a.arrow_opts); }
fn cbArrowBodySameLineGroup(e: *FunctionEmitter, a: FnCbArgs) {
    e.mayBreakUnlessFlat(); e.tokenIfFits("("); e.indent(a, cbArrowBodySoftIndent); e.tokenIfFits(")"); e.arrowBodyEnd(a.node, a.flag_a);
}
fn cbArrowFormatBody(e: *FunctionEmitter, a: FnCbArgs) {
    if (a.flag_b && !a.flag_c) { e.space(); e.arrowBody(a.tail, a.arrow_opts); return; }
    if (a.flag_d) { e.softLineIndentOrSpace(a, cbArrowBodyParensFits); e.arrowBodyEnd(a.node, a.flag_a); }
    else if (a.flag_b) { e.space(); e.group(a, cbArrowBodySameLineGroup); }
    else { e.softLineIndentOrSpace(a, cbArrowBodyCall); e.arrowBodyEnd(a.node, a.flag_a); }
}
fn cbArrowSig(e: *FunctionEmitter, a: FnCbArgs) { e.arrowSignature(a.id, a.flag_a, a.flag_b); }
fn cbArrowSigOneLine(e: *FunctionEmitter, a: FnCbArgs) { e.signatureOnOneLine(a.node, a, cbArrowSig); }
fn cbArrowChainRest(e: *FunctionEmitter, a: FnCbArgs) {
    let cur = a.id;
    while (cur != a.tail) { cur = e.node(cur).d; e.space(); e.token("=>"); e.line(); e.arrowSignature(cur, a.arrow_opts.caches, false); }
}
fn cbArrowChainFirstAndRest(e: *FunctionEmitter, a: FnCbArgs) {
    e.arrowSignature(a.id, a.arrow_opts.caches, false);
    e.indentIf(!a.flag_a && !a.flag_b, a, cbArrowChainRest);
}
fn cbArrowChainInnerGroup(e: *FunctionEmitter, a: FnCbArgs) { e.indentIf(!a.flag_a && a.flag_b, a, cbArrowChainFirstAndRest); }
fn cbArrowChainSigIndent(e: *FunctionEmitter, a: FnCbArgs) {
    if (a.flag_c) { e.emptyToken(); e.softLine(); }
    e.groupWith(a.flag_d, null, a, cbArrowChainInnerGroup);
}
fn cbArrowChainSigGroup(e: *FunctionEmitter, a: FnCbArgs) { e.indentIf(a.flag_a, a, cbArrowChainSigIndent); }
fn cbArrowCalleeBreaks(e: *FunctionEmitter, a: FnCbArgs) { * = a; e.softLine(); e.emptyToken(); }
fn cbArrowSigWrite(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameters(a.node.b, null); e.formalParameters(a.id); e.typeAnnotation(a.node.c); }
fn cbArrowSigParamsCached(e: *FunctionEmitter, a: FnCbArgs) {
    const n = a.node;
    if (!a.flag_a) { if (n.c == NONE && a.flag_b) e.writeNop(); e.typeAnnotation(n.c); return; }
    const inside = e.slice(e.node(n.params()).start + 1, e.node(a.tail).end);
    if (a.flag_b && e.flavor == .Prettier && containsChar(inside, '(')) { e.exactly(a, cbArrowSigWrite); }
    else { e.shortcutInGroup(a.aux, a.tail, a, cbArrowSigWrite); }
}
fn cbArrowSigFlattened(e: *FunctionEmitter, a: FnCbArgs) { e.cached(a.flag_b, a.id, .Parameters, a, cbArrowSigParamsCached); }
fn cbArrowEmptyParams(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameters(a.node.b, null); e.token("()"); }
fn cbArrowSigOuter(e: *FunctionEmitter, a: FnCbArgs) {
    e.tokenIf(a.node.has(Flag.ASYNC), "async ");
    if (!a.flag_a) e.cached(a.flag_b, a.id, .EmptyParameters, a, cbArrowEmptyParams);
    if (a.flag_c) { const content = e.capture(a, cbArrowSigFlattened); e.signatureWithoutLines(content); }
    else { cbArrowSigFlattened(e, a); }
}
fn cbArrowBodyCached(e: *FunctionEmitter, a: FnCbArgs) {
    const body = a.aux;
    switch (e.kind(body)) {
        .Body => e.functionBody(a.id),
        .Seq => { e.token("("); e.expr(body); e.token(")"); },
        .Jsx => e.expr(body),
        else => { e.leadingCommentsOf(body, e.commentsLeading(e.node(a.id), body)); e.expr(body); },
    }
}
fn cbTypeParamRight(e: *FunctionEmitter, a: FnCbArgs) { if (e.kind(a.id) == .Union) e.emptyToken(); e.ty(a.id); }
fn cbTypeParamList(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameterList(a.id, a.group_id); }
fn cbTypeParamSep(e: *FunctionEmitter, prev: Id, next: Id, comment: Span?) { * = prev; * = next; * = comment; e.line(); }
fn cbTypeParamSingle(e: *FunctionEmitter, a: FnCbArgs) { e.typeParameter(a.id); }
fn cbTypeParamItem(e: *FunctionEmitter, param: Id) { e.shortcut(param, FnCbArgs{ id: param }, cbTypeParamSingle); }
fn cbTypeParamTrailComma(e: *FunctionEmitter, param: Id, is_last: bool) { * = param; * = is_last; e.token(","); }
fn cbTypeParamTrailEs5(e: *FunctionEmitter, param: Id, is_last: bool) { * = param; if (!is_last) { e.token(","); } else { e.trailingComma(.ES5); } }
fn cbTypeParamItems(e: *FunctionEmitter, a: FnCbArgs) {
    const trail: TrailCb = if (a.flag_a) cbTypeParamTrailComma else cbTypeParamTrailEs5;
    if (f := e.hooks.items_fn) f(e.hooks.ctx, a.id, e.node(a.id).start, e, cbTypeParamSep, cbTypeParamItem, trail);
}
fn cbTypeParamGroup(e: *FunctionEmitter, a: FnCbArgs) { e.token("<"); e.softBlockIndent(a, cbTypeParamItems); e.token(">"); }
fn cbTypeArgList(e: *FunctionEmitter, a: FnCbArgs) { e.typeArgumentList(a.id); }
fn cbTyItem(e: *FunctionEmitter, id: Id) { e.ty(id); }
fn cbTypeArgsComma(e: *FunctionEmitter, a: FnCbArgs) { if (f := e.hooks.comma_separated_fn) f(e.hooks.ctx, a.id, null, e, cbTyItem); }
fn cbTypeArgsGroup(e: *FunctionEmitter, a: FnCbArgs) { e.token("<"); e.softBlockIndent(a, cbTypeArgsComma); e.token(">"); }

pub struct FunctionEmitter {
    src: []const u8 = "", flavor: Flavor = .Prettier, language: Language = .Tsx,
    arrow_parens_as_needed: bool = false, cache: PartCache = PartCache.init(),
    hooks: FunctionHooks = FunctionHooks{},

    static fn init(src: []const u8, flavor: Flavor, language: Language, arrow_parens_as_needed: bool, hooks: FunctionHooks): FunctionEmitter {
        let c = PartCache.init();
        let e = FunctionEmitter{ src: src, flavor: flavor, language: language, arrow_parens_as_needed: arrow_parens_as_needed, cache: move c, hooks: hooks };
        return move e;
    }

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn parent(id: Id): Id { return _.hooks.parent_fn(_.hooks.ctx, id); }
    fn parentKind(id: Id): K { if (f := _.hooks.parent_kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn params(id: Id): []const Id { if (f := _.hooks.params_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn slice(start: u32, end: u32): []const u8 {
        const s: usize = @intCast(start); const e: usize = @intCast(end);
        return if (s > _.src.len || e > _.src.len || s > e) "" else _.src[s..e];
    }
    fn textOf(id: Id): []const u8 { const n = _.node(id); return _.slice(n.start, n.end); }
    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn isSafeToRecurse(): bool { if (f := _.hooks.is_safe_to_recurse_fn) return f(_.hooks.ctx); return true; }
    fn isFlat(): bool { if (f := _.hooks.is_flat_fn) return f(_.hooks.ctx); return false; }
    fn flatIsOn(): bool { if (f := _.hooks.flat_is_on_fn) return f(_.hooks.ctx); return false; }
    fn flatIsFollowing(): bool { if (f := _.hooks.flat_is_following_fn) return f(_.hooks.ctx); return false; }
    fn flatCursor(): u32 { if (f := _.hooks.flat_cursor_fn) return f(_.hooks.ctx); return 0; }
    fn followForcedBreaks(): u32 { if (f := _.hooks.follow_forced_breaks_fn) return f(_.hooks.ctx); return 0; }
    fn isOnLongLine(at: u32): bool { if (f := _.hooks.is_on_long_line_fn) return f(_.hooks.ctx, at); return false; }
    fn isTestCall(id: Id): bool { if (f := _.hooks.is_test_call_fn) return f(_.hooks.ctx, id); return false; }
    fn isCallee(id: Id): bool { if (f := _.hooks.is_callee_fn) return f(_.hooks.ctx, id); return false; }
    fn isLineBreakAfterDecorator(id: Id): bool { if (f := _.hooks.is_line_break_after_decorator_fn) return f(_.hooks.ctx, id); return false; }
    fn isMultilineTemplateStartingOnSameLine(id: Id): bool { if (f := _.hooks.is_multiline_template_same_line_fn) return f(_.hooks.ctx, id); return false; }
    fn shouldHugUnion(id: Id): bool { if (f := _.hooks.should_hug_union_fn) return f(_.hooks.ctx, id); return false; }
    fn hasCommentsAroundItems(id: Id): bool { if (f := _.hooks.has_comments_around_items_fn) return f(_.hooks.ctx, id); return false; }
    fn hasEmptyLineBefore(next: Id, comment: Span?): bool { if (f := _.hooks.has_empty_line_before_fn) return f(_.hooks.ctx, next, comment); return false; }
    fn commentsLeading(n: Node, child: Id): []const Comment { if (f := _.hooks.comments_leading_fn) return f(_.hooks.ctx, n, child); return emptyComments(); }
    fn hasLineBreakAfter(cs: []const Comment): bool { if (f := _.hooks.has_line_break_after_fn) return f(_.hooks.ctx, cs); return false; }
    fn leadingCommentsOf(*_, id: Id, cs: []const Comment) { if (f := _.hooks.leading_comments_of_fn) f(_.hooks.ctx, id, cs); }
    fn token(*_, tok: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, tok); }
    fn tokenIf(*_, cond: bool, tok: []const u8) { if (cond) _.token(tok); }
    fn emptyToken(*_) { if (f := _.hooks.empty_token_fn) f(_.hooks.ctx); }
    fn keyword(*_, w: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, w); }
    fn keywordIf(*_, cond: bool, w: []const u8) { if (cond) _.keyword(w); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn softLine(*_) { if (f := _.hooks.soft_line_fn) f(_.hooks.ctx); }
    fn hardLine(*_) { if (f := _.hooks.hard_line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, m: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, m); }
    fn expandParent(*_) { if (f := _.hooks.expand_parent_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn semicolon(*_) { if (f := _.hooks.semicolon_fn) f(_.hooks.ctx); }
    fn trailingComma(*_, tc: TrailingCommas) { if (f := _.hooks.trailing_comma_fn) f(_.hooks.ctx, tc); }
    fn tokenIfFits(*_, tok: []const u8) { if (f := _.hooks.token_if_fits_fn) f(_.hooks.ctx, tok); }
    fn mayBreakUnlessFlat(*_) { if (f := _.hooks.may_break_unless_flat_fn) f(_.hooks.ctx); }
    fn writeNop(*_) { if (f := _.hooks.write_nop_fn) f(_.hooks.ctx); }
    fn sourceOf(*_, id: Id) { if (f := _.hooks.source_of_fn) f(_.hooks.ctx, id); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn ty(*_, id: Id) { if (f := _.hooks.ty_fn) f(_.hooks.ctx, id); }
    fn pattern(*_, id: Id) { if (f := _.hooks.pattern_fn) f(_.hooks.ctx, id); }
    fn patternWithoutShortcut(*_, id: Id) { if (f := _.hooks.pattern_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn typeAnnotation(*_, id: Id) { if (f := _.hooks.type_annotation_fn) f(_.hooks.ctx, id); }
    fn blockContent(*_, id: Id) { if (f := _.hooks.block_content_fn) f(_.hooks.ctx, id); }
    fn memberModifiers(*_, n: Node) { if (f := _.hooks.member_modifiers_fn) f(_.hooks.ctx, n); }
    fn decorators(*_, id: Id, on_line: bool) { if (f := _.hooks.decorators_fn) f(_.hooks.ctx, id, on_line); }
    fn signatureWithoutLines(*_, content: Interned) { if (f := _.hooks.signature_without_lines_fn) f(_.hooks.ctx, content); }
    fn captured(*_, content: Interned) { if (f := _.hooks.captured_fn) f(_.hooks.ctx, content); }
    fn willBreak(content: Interned): bool { if (f := _.hooks.will_break_fn) return f(_.hooks.ctx, content); return false; }
    fn element(*_, el: ElemHandle?) { if (f := _.hooks.element_fn) f(_.hooks.ctx, el); }
    fn bestFitting(*_, variants: []const Interned, fb: Fallback) { if (f := _.hooks.best_fitting_fn) f(_.hooks.ctx, variants, fb); }
    fn groupId(*_): GroupId { if (f := _.hooks.group_id_fn) return f(_.hooks.ctx); return 0; }
    fn indentedLineGroup(*_, gid: GroupId) { if (f := _.hooks.indented_line_group_fn) f(_.hooks.ctx, gid); }
    fn group(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn groupIf(*_, cond: bool, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.group_if_fn) { f(_.hooks.ctx, cond, _, a, cb); } else { cb(_, a); } }
    fn groupWith(*_, expand: bool, gid: GroupId?, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, expand, gid, _, a, cb); } else { cb(_, a); } }
    fn indent(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn indentIf(*_, cond: bool, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.indent_if_fn) { f(_.hooks.ctx, cond, _, a, cb); } else { cb(_, a); } }
    fn softBlockIndent(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn softLineIndentOrSpace(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.soft_line_indent_or_space_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn indentIfGroupBreaks(*_, gid: GroupId, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.indent_if_group_breaks_fn) { f(_.hooks.ctx, gid, _, a, cb); } else { cb(_, a); } }
    fn ifBreaks(*_, gid: GroupId?, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.if_breaks_fn) { f(_.hooks.ctx, gid, _, a, cb); } else { cb(_, a); } }
    fn unbreakable(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.unbreakable_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn exactly(*_, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.exactly_fn) { f(_.hooks.ctx, _, a, cb); } else { cb(_, a); } }
    fn shortcut(*_, id: Id, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, a, cb); } else { cb(_, a); } }
    fn shortcutInGroup(*_, first: Id, last: Id, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.shortcut_in_group_fn) { f(_.hooks.ctx, first, last, _, a, cb); } else { cb(_, a); } }
    fn capture(*_, a: FnCbArgs, cb: FnCb): Interned { if (f := _.hooks.capture_fn) return f(_.hooks.ctx, _, a, cb); cb(_, a); return 0; }
    fn variant(*_, a: FnCbArgs, cb: FnCb): Interned { if (f := _.hooks.variant_fn) return f(_.hooks.ctx, _, a, cb); cb(_, a); return 0; }
    fn intern(*_, a: FnCbArgs, cb: FnCb): ElemHandle? { if (f := _.hooks.intern_fn) return f(_.hooks.ctx, _, a, cb); cb(_, a); return null; }
    fn watchedSignature(*_, id: Id, a: FnCbArgs, cb: FnCb) { if (f := _.hooks.watched_signature_fn) { f(_.hooks.ctx, id, _, a, cb); } else { cb(_, a); } }

    fn cached(*_, caches: bool, id: Id, part: Part, a: FnCbArgs, cb: FnCb) {
        if (!caches) { cb(_, a); return; }
        let el = _.cache.get(id, part);
        if (el == null) {
            el = _.intern(a, cb);
            if (handle := el) _.cache.put(id, part, handle);
        }
        _.element(el);
    }

    /// `AstNodes::Function`
    fn isFunctionNode(id: Id): bool {
        const n = _.node(id); const pk = _.kind(n.parent);
        return n.kind == .Fn && pk != .MethodSignature && pk != .CallSignature;
    }

    fn functionBody(*_, function_id: Id) { _.space(); _.token("{"); _.blockContent(_.node(function_id).d); _.token("}"); }

    fn function(*_, id: Id, options: FunctionOptions) {
        const n = _.node(id); const caches = options == .Cached;
        _.cached(caches, id, .Head, FnCbArgs{ id: id, node: n }, cbFunctionHead);
        switch (options) {
            .Grouped => _.group(FnCbArgs{ id: id, flag_a: false, node: n }, cbParamsAndRetOneLine),
            .Cached => _.group(FnCbArgs{ id: id, flag_a: true, node: n }, cbParamsAndRetExact),
            .None => _.groupedParametersAndReturnType(id),
        }
        if (n.d == NONE) { _.semicolon(); } else { _.cached(caches, id, .Body, FnCbArgs{ id: id }, cbFunctionBody); }
    }

    /// During a comparison, for a signature whose soft line breaks are removed.
    fn signatureOnOneLine(*_, func: Node, a: FnCbArgs, cb: FnCb) {
        _.hooks.set_flat_matches_and_fn(_.hooks.ctx, _.staysOnOneLine(func));
        _.unbreakable(a, cb);
    }

    /// After `removeLines` the printer still chooses how to lay out a call.
    fn staysOnOneLine(func: Node): bool {
        const params_text = _.textOf(func.params());
        const tail: []const u8 = if (params_text.len > 1) params_text[1..] else "";
        return (_.flavor == .Oxfmt && func.kind == .Arrow) || !_.isOnLongLine(_.flatCursor())
            || (func.c == NONE && !containsChar(tail, '('));
    }

    fn groupedParametersAndReturnType(*_, id: Id) {
        const n = _.node(id);
        const last = if (n.c == NONE) n.params() else n.c;
        _.group(FnCbArgs{ id: id, aux: n.params(), tail: last, flag_a: false }, cbParamsAndRetShortcut);
    }

    fn canGroupFunctionParameters(n: Node): bool {
        if (n.c == NONE || _.node(n.params()).len != 1) return false;
        const tparams = _.list(n.b);
        if (tparams.len == 0) return true;
        if (tparams.len == 1) { const only = _.node(tparams[0]); return only.b == NONE && only.c == NONE; }
        return false;
    }

    fn parametersAndReturnType(*_, id: Id, caches: bool) {
        const n = _.node(id);
        const p_args = FnCbArgs{ id: id, flag_a: caches };
        const r_args = FnCbArgs{ id: id, aux: n.c, flag_a: caches };
        if (_.isFlat() || !_.canGroupFunctionParameters(n)) {
            cbCachedFormalParams(_, p_args); cbCachedReturnType(_, r_args);
            return;
        }
        if (_.flatIsOn()) {
            const groups = _.groupsParameters(n.c);
            _.groupIf(groups, p_args, cbCachedFormalParams);
            const before = _.followForcedBreaks();
            cbCachedReturnType(_, r_args);
            _.hooks.set_flat_matches_and_fn(_.hooks.ctx, groups || before == _.followForcedBreaks());
            return;
        }
        const p_cap = _.capture(p_args, cbCachedFormalParams);
        const r_cap = _.capture(r_args, cbCachedReturnType);
        _.capturedParametersAndReturnType(n.c, p_cap, r_cap);
    }

    /// Of a function type, or of a member of an interface or a type literal.
    fn signature(*_, id: Id) {
        const n = _.node(id); const s_args = FnCbArgs{ id: id, node: n };
        if (_.isFlat() || !_.canGroupFunctionParameters(n)) {
            cbSigParams(_, s_args); cbSigReturnType(_, s_args);
            return;
        }
        if (_.flatIsOn()) {
            const groups = _.groupsParameters(n.c);
            _.groupIf(groups, s_args, cbSigParams);
            const before = _.followForcedBreaks();
            cbSigReturnType(_, s_args);
            _.hooks.set_flat_matches_and_fn(_.hooks.ctx, groups || before == _.followForcedBreaks());
            return;
        }
        const p_cap = _.capture(s_args, cbSigParams);
        const r_cap = _.capture(s_args, cbSigReturnType);
        _.capturedParametersAndReturnType(n.c, p_cap, r_cap);
    }

    /// During a comparison, for a function whose parameters can be grouped.
    fn groupsParameters(*_, return_type: Id): bool {
        const rk = _.kind(return_type);
        const is_object = rk == .TypeLiteral || rk == .Mapped;
        _.hooks.set_flat_matches_and_fn(_.hooks.ctx, is_object || !containsAnyChar(_.textOf(return_type), "{`/"));
        return is_object;
    }

    /// The end of `write_parameters_and_return_type`, for a function whose parameters can be grouped.
    fn capturedParametersAndReturnType(*_, ret_ty: Id, parameters: Interned, return_type: Interned) {
        const tk = _.kind(ret_ty);
        if (tk == .TypeLiteral || tk == .Mapped || _.willBreak(return_type)) {
            cbWriteCapturedPair(_, FnCbArgs{ flag_a: true, interned_a: parameters, interned_b: return_type });
            return;
        }
        if (_.willBreak(parameters) || !containsChar(_.textOf(ret_ty), '{')) {
            cbWriteCapturedPair(_, FnCbArgs{ flag_a: false, interned_a: parameters, interned_b: return_type });
            return;
        }
        if (_.node(_.node(_.node(ret_ty).parent).params()).has(Flag.COMMENT)) { _.giveUp(); return; }
        const v0 = _.variant(FnCbArgs{ flag_a: false, interned_a: parameters, interned_b: return_type }, cbWriteCapturedPair);
        const v1 = _.variant(FnCbArgs{ flag_a: true, interned_a: parameters, interned_b: return_type }, cbWriteCapturedPair);
        const variants: [2]Interned = [v0, v1];
        _.bestFitting(variants[0..2], .FlattestIfStable);
    }

    fn canAvoidParentheses(arrow_node: Node): bool {
        if (!_.arrow_parens_as_needed || arrow_node.kind != .Arrow || _.node(arrow_node.params()).has(Flag.COMMENT)) return false;
        if (f := _.hooks.can_avoid_parens_fn) return f(_.hooks.ctx, arrow_node.b, arrow_node.params(), arrow_node.c);
        return false;
    }

    fn shouldHugFunctionParameters(id: Id, has_no_parentheses: bool): bool {
        const ps = _.params(id);
        if (ps.len != 1) return false;
        const param = _.node(ps[0]);
        const bk = _.kind(param.b);
        const has_object_type = bk == .TypeLiteral || bk == .Mapped;
        const disallow = Flag.REST | Flag.ACCESSIBILITY | Flag.OVERRIDE | Flag.READONLY;
        if ((param.flags & disallow) != 0 || _.hasCommentsAroundItems(param.parent)) return false;
        const ak = _.kind(param.a);
        if (ak == .This) return has_object_type;
        if (ak == .Ident) return param.c == NONE && (has_no_parentheses || has_object_type);
        const ck = _.kind(param.c);
        if (ck == .Object || ck == .Array) return _.node(param.c).len == 0;
        return ck == .None || ck == .Ident;
    }

    fn hasOnlySimpleParameters(id: Id, allows_types: bool): bool {
        for (it of _.params(id)) {
            const param = _.node(it); const ak = _.kind(param.a);
            if (param.has(Flag.REST) || (ak != .Ident && ak != .This) || param.c != NONE) return false;
            if (!allows_types && param.b != NONE) return false;
        }
        return true;
    }

    fn isInTestCall(function_id: Id): bool {
        const p = _.parent(function_id);
        return _.kind(p) == .Call && _.isTestCall(p);
    }

    fn hasParamModifiers(params_id: Id): bool {
        const modifiers = Flag.ACCESSIBILITY | Flag.OVERRIDE | Flag.READONLY;
        for (it of _.list(params_id)) { if (_.node(it).has(modifiers)) return true; }
        return false;
    }

    fn formalParameters(*_, id: Id) {
        const n = _.node(id);
        const params_id = n.params();
        const ps_len = _.list(params_id).len;
        if (ps_len == 0) { _.token("()"); return; }
        const last = _.list(params_id)[ps_len - 1];
        if (_.canAvoidParentheses(n)) { _.sourceOf(last); return; }
        _.token("(");
        const hugs = _.shouldHugFunctionParameters(id, false) && _.node(last).d == NONE;
        if (hugs || _.isInTestCall(id)) {
            let i: usize = 0;
            while (i < ps_len) : (i += 1) {
                if (i > 0) _.keyword(",");
                const param_id = _.list(params_id)[i];
                _.formalParameter(param_id, hugs);
            }
            _.token(")");
            return;
        }
        const has_modifiers = _.hasParamModifiers(params_id);
        const has_rest = _.node(last).has(Flag.REST);
        _.softBlockIndent(FnCbArgs{ id: params_id, flag_a: has_modifiers, flag_b: has_rest }, cbFormalParamsItems);
        _.token(")");
    }

    fn formalParameter(*_, id: Id, is_hugged: bool) {
        const n = _.node(id);
        if (n.d == NONE) { _.undecoratedParameter(n, is_hugged); return; }
        _.groupIf(_.flavor == .Prettier, FnCbArgs{ id: id, node: n }, cbDecoratedParam);
    }

    fn undecoratedParameter(*_, n: Node, is_hugged: bool) {
        const pat = _.kind(n.a);
        if (pat == .This || n.has(Flag.REST)) {
            _.tokenIf(n.has(Flag.REST), "..."); _.pattern(n.a); _.typeAnnotation(n.b);
            return;
        }
        const is_group = pat != .Ident || _.flavor == .Oxfmt;
        const ty_node = _.node(n.b);
        const simple_ty = (ty_node.kind == .TypeRef && ty_node.b == NONE) || ty_node.kind == .None || ty_node.kind == .TypeKeyword;
        const cannot_break = n.c == NONE && pat == .Ident && simple_ty;
        _.groupIf(is_group && !cannot_break && !is_hugged, FnCbArgs{ flag_a: is_group, node: n }, cbUndecParamGroup);
    }

    // ───────────────────────────── arrow functions ─────────────────────────────

    fn arrowFunction(*_, id: Id, options: ArrowOptions) { _.arrow(id, options, false); }

    fn hasComplexSignature(id: Id): bool {
        const n = _.node(id);
        return n.b != NONE || !_.hasOnlySimpleParameters(id, true) || (n.c != NONE && _.params(id).len > 0);
    }

    fn shouldAddParensIfNotBreak(body: Id): bool {
        if (_.kind(body) != .Cond) return false;
        let leftmost = _.node(body);
        while (true) {
            switch (leftmost.kind) {
                .Seq => { const items = _.listOf(leftmost); leftmost = _.node(if (items.len > 0) items[0] else NONE); },
                .Update => { if (leftmost.has(Flag.PREFIX)) return true; leftmost = _.node(leftmost.a); },
                .Assign => { if (_.kind(leftmost.a) == .Object) return true; leftmost = _.node(leftmost.a); },
                .Binary, .Logical, .Dot, .Index, .Tagged, .Call, .Cond, .As, .Satisfies, .NonNull => { leftmost = _.node(leftmost.a); },
                else => return leftmost.kind != .Object,
            }
        }
    }

    fn arrowBodyEnd(*_, n: Node, expand_last_arg: bool) {
        if (expand_last_arg) _.trailingComma(.All);
        if (expand_last_arg || _.kind(n.parent) == .JsxContainer) _.softLine();
    }

    fn computeArrowBodySameLine(body: Id, adds_parens: bool, expand_last_arg: bool, should_break_chain: bool, has_own_line_comment: bool): bool {
        const bk = _.kind(body);
        if (has_own_line_comment) return adds_parens && expand_last_arg && _.flavor == .Oxfmt;
        if (bk == .Body || bk == .Seq || bk == .Array || bk == .Object || bk == .Jsx || bk == .Arrow) return true;
        if (bk == .Template || bk == .Tagged) return _.isMultilineTemplateStartingOnSameLine(body);
        return adds_parens && (!should_break_chain || (expand_last_arg && _.flavor == .Oxfmt));
    }

    fn arrow(*_, id: Id, options: ArrowOptions, is_nested: bool) {
        if (!_.isSafeToRecurse()) { _.giveUp(); return; }
        const n = _.node(id);
        const expand_last_arg = options.grouped == .Last;
        const is_chain = !expand_last_arg && _.kind(n.d) == .Arrow;
        let tail = id; let should_break_chain = false;
        if (is_chain) {
            should_break_chain = _.hasComplexSignature(tail);
            while (_.kind(_.node(tail).d) == .Arrow) {
                tail = _.node(tail).d;
                should_break_chain = should_break_chain || _.hasComplexSignature(tail);
            }
        }
        const body = _.node(tail).d; const bk = _.kind(body);
        const adds_parens = _.shouldAddParensIfNotBreak(body);
        const comments = if (bk == .Jsx) emptyComments() else _.commentsLeading(_.node(tail), body);
        if ((comments.len > 0 && (bk == .Body || bk == .Seq || bk == .Arrow))
            || (bk == .Seq && _.node(tail).has(Flag.COMMENT)))
        {
            _.giveUp(); return;
        }
        const is_body_on_same_line = _.computeArrowBodySameLine(body, adds_parens, expand_last_arg, should_break_chain, _.hasLineBreakAfter(comments));
        const breaks_with_chain = is_chain && is_body_on_same_line && adds_parens && _.flavor == .Oxfmt;
        const body_args = FnCbArgs{
            id: id, tail: tail, flag_a: expand_last_arg, flag_b: is_body_on_same_line,
            flag_c: adds_parens, flag_d: breaks_with_chain, arrow_opts: options, node: n,
        };
        if (!is_chain) {
            const ok = !_.flatIsFollowing() || _.flavor == .Oxfmt || n.b == NONE || _.kind(n.parent) != .Args || _.params(id).len > 0;
            _.hooks.set_flat_matches_and_fn(_.hooks.ctx, ok);
            if (_.flatIsOn() && options.grouped != null) {
                _.group(FnCbArgs{ id: id, flag_a: false, flag_b: false, node: n }, cbArrowSigOneLine);
            } else {
                _.watchedSignature(id, FnCbArgs{ id: id, flag_a: options.caches, flag_b: is_nested }, cbArrowSig);
            }
            _.space(); _.token("=>");
            _.groupIf(!is_body_on_same_line || adds_parens, body_args, cbArrowFormatBody);
            return;
        }
        const is_callee = _.isCallee(id);
        const should_break_sigs = is_callee && (!is_body_on_same_line || breaks_with_chain);
        const gid = _.groupId();
        _.group(FnCbArgs{
            id: id, tail: tail, group_id: gid, flag_a: should_break_sigs,
            flag_b: is_callee, flag_c: should_break_chain, arrow_opts: options, node: n,
        }, cbArrowChainOuter);
    }

    fn arrowSignature(*_, id: Id, caches: bool, should_remove_soft_lines: bool) {
        const n = _.node(id);
        const first = if (n.b == NONE) n.params() else n.b;
        const last = if (n.c == NONE) n.params() else n.c;
        _.group(FnCbArgs{
            id: id, aux: first, tail: last, flag_a: _.params(id).len > 0,
            flag_b: caches, flag_c: should_remove_soft_lines, node: n,
        }, cbArrowSigOuter);
    }

    fn arrowBody(*_, arrow_id: Id, options: ArrowOptions) {
        const body = _.node(arrow_id).d;
        if (_.kind(body) == .Arrow) { _.arrow(body, options, true); }
        else { _.cached(options.caches, arrow_id, .Body, FnCbArgs{ id: arrow_id, aux: body }, cbArrowBodyCached); }
    }

    // ───────────────────────────── type parameters and arguments ─────────────────────────────

    fn typeParameter(*_, id: Id) {
        const n = _.node(id);
        _.keywordIf(n.has(Flag.CONST), "const"); _.keywordIf(n.has(Flag.IN), "in"); _.keywordIf(n.has(Flag.OUT), "out");
        _.sourceOf(n.a);
        const ops: [2][]const u8 = ["extends", "="];
        const tys: [2]Id = [n.b, n.c];
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            const clause_ty = tys[i];
            if (clause_ty != NONE) {
                const gid = _.groupId();
                _.space(); _.token(ops[i]); _.indentedLineGroup(gid); _.boundary();
                _.indentIfGroupBreaks(gid, FnCbArgs{ id: clause_ty }, cbTypeParamRight);
            }
        }
    }

    fn typeParameters(*_, id: Id, group_id: GroupId?) {
        if (id == NONE) return;
        if (group_id == null) { _.shortcut(id, FnCbArgs{ id: id, group_id: null }, cbTypeParamList); }
        else { _.typeParameterList(id, group_id); }
    }

    fn typeParameterList(*_, id: Id, group_id: GroupId?) {
        const ps = _.list(id); const owner = _.node(id).parent;
        if (_.isInTestCall(owner)) { _.giveUp(); return; }
        const needs_comma = _.language != .Ts && _.language != .Dts && _.kind(owner) == .Arrow
            && ps.len == 1 && _.node(ps[0]).b == NONE;
        _.groupWith(false, group_id, FnCbArgs{ id: id, flag_a: needs_comma }, cbTypeParamGroup);
    }

    fn typeArguments(*_, id: Id) { if (id != NONE) _.shortcut(id, FnCbArgs{ id: id }, cbTypeArgList); }

    fn typeArgumentList(*_, id: Id) {
        const args = _.list(id);
        if (args.len == 1 && _.shouldInlineTypeArgument(id, args[0])) {
            _.token("<"); _.ty(args[0]); _.token(">");
            return;
        }
        _.group(FnCbArgs{ id: id }, cbTypeArgsGroup);
    }

    fn shouldInlineTypeArgument(list_id: Id, only: Id): bool {
        const n = _.node(only);
        switch (n.kind) {
            .TypeLiteral, .Mapped => return true,
            .TypeKeyword, .TemplateType, .LiteralType => {},
            .TypeRef => { if (n.b != NONE) return false; },
            .Union => { if (!_.shouldHugUnion(only)) return false; },
            else => return false,
        }
        const list_parent = _.node(list_id).parent;
        const declarator = _.node(_.node(list_parent).parent);
        return !(declarator.kind == .Declarator && declarator.b == list_parent && _.kind(declarator.c) == .Arrow);
    }
}

fn cbArrowChainOuter(e: *FunctionEmitter, a: FnCbArgs) {
    const id = a.id; const tail = a.tail; const options = a.arrow_opts; const gid = a.group_id ?? 0;
    const expand_last_arg = options.grouped == .Last;
    const body = e.node(tail).d; const bk = e.kind(body);
    const adds_parens = e.shouldAddParensIfNotBreak(body);
    const comments = if (bk == .Jsx) emptyComments() else e.commentsLeading(e.node(tail), body);
    const is_body_on_same_line = e.computeArrowBodySameLine(body, adds_parens, expand_last_arg, a.flag_c, e.hasLineBreakAfter(comments));
    const breaks_with_chain = is_body_on_same_line && adds_parens && e.flavor == .Oxfmt;
    const is_callee = a.flag_b;
    const should_indent_sigs = is_callee || options.assignment_layout != null;
    const should_print_soft_line = should_indent_sigs && options.assignment_layout != .BreakAfterOperator;
    const pk = e.parentKind(id);
    const is_first_indented = e.flavor == .Prettier && pk != .Call && pk != .New && pk != .ImportCall && pk != .Binary && pk != .Logical;
    const sig_args = FnCbArgs{
        id: id, tail: tail, group_id: gid, flag_a: should_indent_sigs, flag_b: is_first_indented,
        flag_c: should_print_soft_line, flag_d: a.flag_c, arrow_opts: options,
    };
    const body_args = FnCbArgs{
        id: id, tail: tail, flag_a: expand_last_arg, flag_b: is_body_on_same_line,
        flag_c: adds_parens, flag_d: breaks_with_chain, arrow_opts: options, node: a.node,
    };
    e.groupWith(a.flag_a, gid, sig_args, cbArrowChainSigGroup);
    e.space(); e.token("=>");
    e.indentIfGroupBreaks(gid, body_args, cbArrowFormatBody);
    if (is_callee) e.ifBreaks(gid, FnCbArgs{}, cbArrowCalleeBreaks);
}
