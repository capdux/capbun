// Source: bun-v1.5.0 src/format/js/settled/emit/call.rs | Eco: standalone
//! Calls, their arguments and member accesses.

import tree from "../tree.cp";
import expr_mod from "./expression.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const Tree = tree.Tree; pub const OwnedList = tree.OwnedList;
pub const Grouped = expr_mod.Grouped; pub const ArrowOptions = expr_mod.ArrowOptions;
pub const FunctionOptions = expr_mod.FunctionOptions; pub const ExprOptions = expr_mod.ExprOptions;
pub const Flavor = expr_mod.Flavor; pub const InternedRef = expr_mod.InternedRef;

pub enum Language: u8 { Js, Cjs, Ts, Tsx, Mts, Cts, Dts, fn isJavascript(): bool { return _ == .Js || _ == .Cjs; } }
pub enum LineMode: u8 { SoftOrSpace, Soft, Hard, Empty }
pub enum CommentKind: u8 { Line, Block }
pub enum Fallback: u8 { MostExpanded, MostFlat }
pub enum Part: u8 { Parameters, EmptyParameters }
pub enum FormatTrailingCommas: u8 { Arguments }
pub enum JsLabels: u8 { MemberChain }

pub struct Span { start: u32 = 0, end: u32 = 0 }
pub struct Comment { kind: CommentKind = .Line, start: u32 = 0, end: u32 = 0 }

fn emptyComments(): []const Comment { let empty: [0]Comment = undefined; return empty[0..0]; }
fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }
fn emptyRefs(): []const InternedRef? { let empty: [0]InternedRef? = undefined; return empty[0..0]; }

pub struct ItemComments {
    before_separator: []const Comment = emptyComments(),
    at_end_of_line: []const Comment = emptyComments(),
    leading_next: []const Comment = emptyComments(),
}

pub struct CallCbState {
    call: Id = NONE, target: Id = NONE, node: Node = tree.NODE_NONE,
    flag: bool = false, index: usize = 0, last_index: usize = 0,
    elements: []const InternedRef? = emptyRefs(), options: ExprOptions = .None,
    cached_ref: InternedRef? = null, captured_ref: InternedRef? = null,
    first_line: u32? = null, breaks_in_grouped: u32 = 0,
}

pub type OptRef = InternedRef?; pub type OptU32 = u32?;
pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const U32Fn = *const fn (*!?) u32; pub const UsizeFn = *const fn (*!?) usize;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const IdUsizeBoolFn = *const fn (*!?, Id, usize) bool; pub const IdBoolBoolFn = *const fn (*!?, Id, bool) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const StrFn = *const fn (*!?, []const u8) void;
pub const SpanFn = *const fn (*!?, u32, u32) void; pub const SpanBoolFn = *const fn (*!?, u32, u32) bool;
pub const SliceFn = *const fn (*!?, u32, u32) []const u8; pub const U32BoolFn = *const fn (*!?, u32) bool;
pub const LineModeFn = *const fn (*!?, LineMode) void; pub const TrailingFn = *const fn (*!?, FormatTrailingCommas) void;
pub const ExprWithFn = *const fn (*!?, Id, ExprOptions) void; pub const GroupFromFn = *const fn (*!?, usize, bool) void;
pub const WillBreakFromFn = *const fn (*!?, usize) bool; pub const HasLabelFromFn = *const fn (*!?, usize, JsLabels) bool;
pub const CommentsBetweenFn = *const fn (*!?, u32, u32) []const Comment;
pub const CommentsAfterFn = *const fn (*!?, Node, Id, Id?) ItemComments;
pub const HasLineBreakAfterFn = *const fn (*!?, []const Comment) bool;
pub const HasEmptyLineBeforeFn = *const fn (*!?, Id, Span?) bool;
pub const ElemFn = *const fn (*!?, InternedRef?) void; pub const CacheGetFn = *const fn (*!?, Id, Part) OptRef;
pub const CacheInsertFn = *const fn (*!?, Id, Part, InternedRef) void;
pub const BestFittingFn = *const fn (*!?, []const InternedRef?, Fallback) void;
pub const MustNotFitFn = *const fn (*!?, u32, u32?) void;
pub const EmitCb = *const fn (*CallEmitter, *CallCbState) void;
pub const ItemSepCb = *const fn (*CallEmitter, Id, Id, Span?) void;
pub const ItemEmitCb = *const fn (*CallEmitter, Id) void;
pub const ItemTrailCb = *const fn (*CallEmitter, Id, bool, Id) void;
pub const WrapFn = *const fn (*!?, *CallEmitter, *CallCbState, EmitCb) void;
pub const WrapBoolFn = *const fn (*!?, bool, *CallEmitter, *CallCbState, EmitCb) void;
pub const GroupWithFn = *const fn (*!?, bool, u32?, *CallEmitter, *CallCbState, EmitCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *CallEmitter, *CallCbState, EmitCb) void;
pub const InternFn = *const fn (*!?, *CallEmitter, *CallCbState, EmitCb) OptRef;
pub const FindFirstLineFn = *const fn (*!?, Id, *CallEmitter, *CallCbState, EmitCb) OptU32;
pub const ItemsFn = *const fn (*!?, Id, u32, Id, *CallEmitter, ItemSepCb, ItemEmitCb, ItemTrailCb) void;

pub struct CallHooks {
    ctx: *!? = null, tree_ptr: *const Tree!? = null,
    give_up_fn: VoidFn? = null, not_flat_fn: VoidFn? = null,
    is_flat_fn: BoolFn? = null, flat_is_on_fn: BoolFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null,
    args_fn: ListFn? = null, params_fn: ListFn? = null, slice_fn: SliceFn? = null,
    text_of_fn: *const fn (*!?, Id) []const u8 = defaultTextOf,
    is_name_fn: *const fn (*!?, Id, []const u8) bool = defaultIsName,
    parent_kind_fn: KindFn? = null, is_chain_root_fn: IdBoolFn? = null,
    needs_parentheses_fn: IdBoolFn? = null, has_newline_fn: SpanBoolFn? = null,
    has_line_terminator_before_fn: U32BoolFn? = null, has_comments_around_items_fn: IdBoolFn? = null,
    is_next_line_empty_fn: U32BoolFn? = null, has_empty_line_before_fn: HasEmptyLineBeforeFn? = null,
    comments_between_fn: CommentsBetweenFn? = null, comments_after_item_fn: CommentsAfterFn? = null,
    has_line_break_after_fn: HasLineBreakAfterFn? = null, can_concisely_print_array_fn: IdBoolFn? = null,
    is_simple_argument_fn: IdUsizeBoolFn? = null, has_only_simple_parameters_fn: IdBoolBoolFn? = null,
    boundary_fn: VoidFn? = null, token_fn: StrFn? = null, keyword_fn: StrFn? = null,
    line_fn: VoidFn? = null, soft_line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null,
    source_fn: SpanFn? = null, expr_fn: IdFn? = null, expr_without_shortcut_fn: IdFn? = null,
    expr_with_fn: ExprWithFn? = null, type_arguments_fn: IdFn? = null,
    member_chain_fn: IdFn? = null, computed_member_fn: IdFn? = null,
    trailing_comma_fn: TrailingFn? = null, shortcut_fn: ShortcutFn? = null,
    group_fn: WrapFn? = null, group_with_fn: GroupWithFn? = null, indent_fn: WrapFn? = null,
    soft_block_indent_fn: WrapFn? = null, soft_block_indent_with_space_fn: WrapBoolFn? = null,
    exactly_fn: WrapFn? = null, items_fn: ItemsFn? = null, elements_len_fn: UsizeFn? = null,
    reserve_tag_fn: UsizeFn? = null, will_break_from_fn: WillBreakFromFn? = null,
    has_label_from_fn: HasLabelFromFn? = null, group_from_fn: GroupFromFn? = null,
    element_fn: ElemFn? = null, intern_fn: InternFn? = null, variant_fn: InternFn? = null,
    capture_fn: InternFn? = null, signature_without_lines_fn: ElemFn? = null,
    cache_get_fn: CacheGetFn? = null, cache_insert_fn: CacheInsertFn? = null,
    expand_parent_fn: VoidFn? = null, best_fitting_fn: BestFittingFn? = null,
    may_break_fn: VoidFn? = null, make_group_flat_fn: VoidFn? = null,
    position_fn: U32Fn? = null, follow_is_in_flat_variant_fn: BoolFn? = null,
    follow_forced_breaks_fn: U32Fn? = null, start_expanded_variant_fn: VoidFn? = null,
    start_flat_variant_fn: VoidFn? = null, end_group_fn: VoidFn? = null,
    may_break_in_expanded_variant_fn: VoidFn? = null, must_fit_fn: VoidFn? = null,
    must_not_fit_fn: MustNotFitFn? = null, find_first_line_fn: FindFirstLineFn? = null,
    flat_matches_and_fn: *const fn (*!?, bool) void = defaultFlatMatchesAnd,
}

fn defaultTextOf(ctx: *!?, id: Id): []const u8 { * = ctx; * = id; return ""; }
fn defaultIsName(ctx: *!?, id: Id, name: []const u8): bool { * = ctx; * = id; * = name; return false; }
fn defaultFlatMatchesAnd(ctx: *!?, cond: bool) { * = ctx; * = cond; }
fn countByte(haystack: []const u8, needle: u8): usize { let n: usize = 0; for (b of haystack) { if (b == needle) n += 1; } return n; }
fn isAsciiAlpha(b: u8): bool { return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z'); }
fn containsSlice(haystack: []const u8, needle: []const u8): bool { return std.mem.indexOf(u8, haystack, needle) != null; }

fn cbCallExprBody(e: *CallEmitter, st: *CallCbState) { e.callHead(st.node); e.arguments(st.call); }
fn cbNewExprBody(e: *CallEmitter, st: *CallCbState) { e.keyword("new"); e.callHead(st.node); e.arguments(st.call); }
fn cbImportExprBody(e: *CallEmitter, st: *CallCbState) { e.token("import"); e.arguments(st.call); }
fn cbNonemptyArgs(e: *CallEmitter, st: *CallCbState) { e.nonemptyArguments(st.call); }
fn cbPlainArgs(e: *CallEmitter, st: *CallCbState) { e.plainArguments(st.call); }
fn cbArgsCommentsItem(e: *CallEmitter, item: Id) { e.expr(item); }
fn cbArgsCommentsTrail(e: *CallEmitter, item: Id, is_last: bool, call: Id) { * = item; if (is_last) { e.trailingCommaAfterArguments(call); } else { e.token(","); } }
fn cbVariantAllElems(e: *CallEmitter, st: *CallCbState) { e.allElementsBrokenOut(st.call, st.elements); }
fn cbEmitSingleElem(e: *CallEmitter, st: *CallCbState) { e.element(st.cached_ref); }
fn cbFollowExprTarget(e: *CallEmitter, st: *CallCbState) { e.expr(st.target); }
fn cbCaptureCached(e: *CallEmitter, st: *CallCbState) { e.element(st.cached_ref); }
fn cbSigWithoutLines(e: *CallEmitter, st: *CallCbState) { if (f := e.hooks.signature_without_lines_fn) f(e.hooks.ctx, st.captured_ref); }
fn cbExactlyExpr(e: *CallEmitter, st: *CallCbState) { e.expr(st.target); }
fn cbMemberLookupIndent(e: *CallEmitter, st: *CallCbState) { e.softLine(); e.lookup(st.node); }
fn cbMemberLookupGroup(e: *CallEmitter, st: *CallCbState) { e.indent(st, cbMemberLookupIndent); }

fn cbPlainArgsInner(e: *CallEmitter, st: *CallCbState) {
    let i: usize = 0;
    for (argument of e.args(st.call)) {
        if (i > 0) { e.token(","); e.line(); }
        e.expr(argument);
        i += 1;
    }
    e.trailingCommaAfterArguments(st.call);
}

fn cbArgsCommentsSep(e: *CallEmitter, previous: Id, next: Id, comment: Span?) {
    const keeps_empty = if (e.flavor == .Oxfmt) e.hasEmptyLineBefore(next, comment) else e.isNextLineEmpty(e.node(previous).end);
    if (keeps_empty) { e.lineOf(.Empty); } else { e.line(); }
}

fn cbArgsCommentsInner(e: *CallEmitter, st: *CallCbState) {
    const list_id = e.node(st.call).c;
    if (f := e.hooks.items_fn) f(e.hooks.ctx, list_id, e.node(list_id).start, st.call, e, cbArgsCommentsSep, cbArgsCommentsItem, cbArgsCommentsTrail);
}

fn cbArgsCommentsWrite(e: *CallEmitter, st: *CallCbState) {
    e.token("(");
    e.softBlockIndentWithSpace(st.flag && e.flavor == .Prettier, st, cbArgsCommentsInner);
    e.token(")");
}

fn cbAllArgsInner(e: *CallEmitter, st: *CallCbState) {
    const args = e.args(st.call);
    let i: usize = 0;
    for (argument of args) {
        e.expr(argument);
        if (i + 1 >= args.len) break;
        const next_arg = args[i + 1];
        e.token(",");
        const keeps_empty = if (e.flavor == .Oxfmt) e.hasEmptyLineBefore(next_arg, null) else e.isNextLineEmpty(e.node(argument).end);
        if (keeps_empty) { e.lineOf(.Empty); } else { e.line(); }
        i += 1;
    }
    e.trailingCommaAfterArguments(st.call);
}

fn cbAllArgsOuter(e: *CallEmitter, st: *CallCbState) {
    e.token("("); e.softBlockIndentWithSpace(e.flavor == .Prettier, st, cbAllArgsInner); e.token(")");
}

fn cbAllElemsInner(e: *CallEmitter, st: *CallCbState) {
    let i: usize = 0;
    for (elem of st.elements) { if (i > 0) e.line(); e.element(elem); i += 1; }
    e.trailingCommaAfterArguments(st.call);
}

fn cbAllElemsOuter(e: *CallEmitter, st: *CallCbState) {
    e.token("("); e.softBlockIndentWithSpace(e.flavor == .Prettier, st, cbAllElemsInner); e.token(")");
}

fn cbInternGroupedArg(e: *CallEmitter, st: *CallCbState) {
    if (st.flag) { e.exprWith(st.target, st.options); } else { e.expr(st.target); }
    if (st.index != st.last_index) e.token(",");
}

fn cbGroupedOnOneLine(e: *CallEmitter, st: *CallCbState) {
    e.token("(");
    let i: usize = 0;
    for (elem of st.elements) {
        if (i > 0) e.line();
        if (st.flag && i == st.index) {
            let sub = CallCbState{ cached_ref: elem };
            e.groupWith(true, null, &sub, cbEmitSingleElem);
        } else {
            e.element(elem);
        }
        i += 1;
    }
    e.token(")");
}

fn cbFollowFlatGroup(e: *CallEmitter, st: *CallCbState) {
    e.token("(");
    if (f := e.hooks.may_break_fn) f(e.hooks.ctx);
    if (f := e.hooks.make_group_flat_fn) f(e.hooks.ctx);
    let i: usize = 0;
    for (argument of e.args(st.call)) { if (i > 0) e.keyword(","); e.expr(argument); i += 1; }
    e.token(")");
}

fn cbFollowExpandedInner(e: *CallEmitter, st: *CallCbState) {
    let i: usize = 0;
    for (argument of e.args(st.call)) {
        if (i > 0) { e.token(","); e.line(); }
        if (argument != st.target) {
            e.expr(argument);
        } else {
            const before = e.followForcedBreaks();
            let sub = CallCbState{ target: argument };
            if (f := e.hooks.find_first_line_fn) st.first_line = f(e.hooks.ctx, st.target, e, &sub, cbFollowExprTarget);
            st.breaks_in_grouped = e.followForcedBreaks() - before;
        }
        i += 1;
    }
    e.trailingCommaAfterArguments(st.call);
}

pub struct CallEmitter {
    flavor: Flavor = .Prettier,
    language: Language = .Tsx,
    src: []const u8 = "",
    hooks: CallHooks = CallHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn args(call: Id): []const Id { if (f := _.hooks.args_fn) return f(_.hooks.ctx, call); return emptyIds(); }
    fn params(func: Id): []const Id { if (f := _.hooks.params_fn) return f(_.hooks.ctx, func); return emptyIds(); }
    fn slice(start: u32, end: u32): []const u8 { if (f := _.hooks.slice_fn) return f(_.hooks.ctx, start, end); return ""; }
    fn textOf(id: Id): []const u8 { return _.hooks.text_of_fn(_.hooks.ctx, id); }
    fn isName(id: Id, name: []const u8): bool { return _.hooks.is_name_fn(_.hooks.ctx, id, name); }
    fn parentKind(id: Id): K { if (f := _.hooks.parent_kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn isChainRoot(id: Id): bool { if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id); return false; }
    fn needsParentheses(id: Id): bool { if (f := _.hooks.needs_parentheses_fn) return f(_.hooks.ctx, id); return false; }
    fn hasNewline(start: u32, end: u32): bool { if (f := _.hooks.has_newline_fn) return f(_.hooks.ctx, start, end); return false; }
    fn hasLineTerminatorBefore(pos: u32): bool { if (f := _.hooks.has_line_terminator_before_fn) return f(_.hooks.ctx, pos); return false; }
    fn hasCommentsAroundItems(id: Id): bool { if (f := _.hooks.has_comments_around_items_fn) return f(_.hooks.ctx, id); return false; }
    fn isNextLineEmpty(pos: u32): bool { if (f := _.hooks.is_next_line_empty_fn) return f(_.hooks.ctx, pos); return false; }
    fn hasEmptyLineBefore(id: Id, comment: Span?): bool { if (f := _.hooks.has_empty_line_before_fn) return f(_.hooks.ctx, id, comment); return false; }
    fn commentsBetween(start: u32, end: u32): []const Comment { if (f := _.hooks.comments_between_fn) return f(_.hooks.ctx, start, end); return emptyComments(); }
    fn commentsAfterItem(n: Node, item: Id, next: Id?): ItemComments { if (f := _.hooks.comments_after_item_fn) return f(_.hooks.ctx, n, item, next); return ItemComments{}; }
    fn hasLineBreakAfter(comments: []const Comment): bool { if (f := _.hooks.has_line_break_after_fn) return f(_.hooks.ctx, comments); return false; }
    fn canConciselyPrintArray(id: Id): bool { if (f := _.hooks.can_concisely_print_array_fn) return f(_.hooks.ctx, id); return false; }
    fn isSimpleArgument(id: Id, depth: usize): bool { if (f := _.hooks.is_simple_argument_fn) return f(_.hooks.ctx, id, depth); return false; }
    fn hasOnlySimpleParameters(id: Id, flag: bool): bool { if (f := _.hooks.has_only_simple_parameters_fn) return f(_.hooks.ctx, id, flag); return false; }
    fn isFlat(): bool { if (f := _.hooks.is_flat_fn) return f(_.hooks.ctx); return false; }
    fn flatIsOn(): bool { if (f := _.hooks.flat_is_on_fn) return f(_.hooks.ctx); return false; }
    fn followForcedBreaks(): u32 { if (f := _.hooks.follow_forced_breaks_fn) return f(_.hooks.ctx); return 0; }
    fn reserveTag(): usize { if (f := _.hooks.reserve_tag_fn) return f(_.hooks.ctx); return 0; }
    fn willBreakFrom(start: usize): bool { if (f := _.hooks.will_break_from_fn) return f(_.hooks.ctx, start); return false; }
    fn elementsLen(): usize { if (f := _.hooks.elements_len_fn) return f(_.hooks.ctx); return 0; }
    fn hasLabelFrom(start: usize, label: JsLabels): bool { if (f := _.hooks.has_label_from_fn) return f(_.hooks.ctx, start, label); return false; }
    fn position(): u32 { if (f := _.hooks.position_fn) return f(_.hooks.ctx); return 0; }
    fn followIsInFlatVariant(): bool { if (f := _.hooks.follow_is_in_flat_variant_fn) return f(_.hooks.ctx); return false; }
    fn cacheGet(func_id: Id, part: Part): InternedRef? { if (f := _.hooks.cache_get_fn) return f(_.hooks.ctx, func_id, part); return null; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn notFlat(*_) { if (f := _.hooks.not_flat_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn softLine(*_) { if (f := _.hooks.soft_line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, mode: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, mode); }
    fn source(*_, start: u32, end: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, start, end); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn exprWithoutShortcut(*_, id: Id) { if (f := _.hooks.expr_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn exprWith(*_, id: Id, opts: ExprOptions) { if (f := _.hooks.expr_with_fn) f(_.hooks.ctx, id, opts); }
    fn typeArguments(*_, id: Id) { if (f := _.hooks.type_arguments_fn) f(_.hooks.ctx, id); }
    fn memberChain(*_, id: Id) { if (f := _.hooks.member_chain_fn) f(_.hooks.ctx, id); }
    fn computedMember(*_, id: Id) { if (f := _.hooks.computed_member_fn) f(_.hooks.ctx, id); }
    fn trailingComma(*_, tc_kind: FormatTrailingCommas) { if (f := _.hooks.trailing_comma_fn) f(_.hooks.ctx, tc_kind); }
    fn element(*_, elem: InternedRef?) { if (f := _.hooks.element_fn) f(_.hooks.ctx, elem); }

    fn group(*_, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, st, cb); } else { cb(_, st); } }
    fn groupIf(*_, cond: bool, st: *CallCbState, cb: EmitCb) { if (cond) { _.group(st, cb); } else { cb(_, st); } }
    fn groupWith(*_, should_expand: bool, gid: u32?, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, should_expand, gid, _, st, cb); } else { cb(_, st); } }
    fn indent(*_, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, st, cb); } else { cb(_, st); } }
    fn softBlockIndent(*_, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, st, cb); } else { cb(_, st); } }
    fn softBlockIndentWithSpace(*_, with_space: bool, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.soft_block_indent_with_space_fn) { f(_.hooks.ctx, with_space, _, st, cb); } else { cb(_, st); } }
    fn exactly(*_, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.exactly_fn) { f(_.hooks.ctx, _, st, cb); } else { cb(_, st); } }
    fn shortcut(*_, id: Id, st: *CallCbState, cb: EmitCb) { if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, st, cb); } else { cb(_, st); } }
    fn intern(*_, st: *CallCbState, cb: EmitCb): InternedRef? { if (f := _.hooks.intern_fn) return f(_.hooks.ctx, _, st, cb); cb(_, st); return null; }
    fn variant(*_, st: *CallCbState, cb: EmitCb): InternedRef? { if (f := _.hooks.variant_fn) return f(_.hooks.ctx, _, st, cb); cb(_, st); return null; }
    fn capture(*_, st: *CallCbState, cb: EmitCb): InternedRef? { if (f := _.hooks.capture_fn) return f(_.hooks.ctx, _, st, cb); cb(_, st); return null; }

    fn boundaryAfterObject(*_) { if (_.flavor == .Prettier) _.boundary(); }
    fn isCallExpression(id: Id): bool { return _.kind(id) == .Call && (_.language.isJavascript() || !_.isChainRoot(id)); }
    fn isMemberExpression(id: Id): bool { const k = _.kind(id); return (k == .Dot || k == .Index) && (_.language.isJavascript() || !_.isChainRoot(id)); }
    fn stripNonNull(id_in: Id): Id { let id = id_in; while (_.kind(id) == .NonNull) { id = _.node(id).a; } return id; }
    fn isFunctionLike(id: Id): bool { const k = _.kind(id); return k == .Fn || k == .Arrow; }

    fn callHead(*_, n: Node) {
        if (_.kind(n.a) == .Call) { _.exprWithoutShortcut(n.a); } else { _.expr(n.a); }
        _.boundaryAfterObject();
        _.tokenIf(n.has(Flag.OPTIONAL), "?.");
        if (n.b != NONE) { _.typeArguments(n.b); _.boundaryAfterObject(); }
    }

    fn callExpression(*_, id: Id) {
        const n = _.node(id);
        if (_.keepsArgumentsOnOneLine(id)) { _.callHead(n); _.argumentsOnOneLine(id); return; }
        const ck = _.kind(n.a);
        if ((ck == .Dot || ck == .Index) && (!_.isChainRoot(n.a) || (_.language.isJavascript() && !_.needsParentheses(n.a)))) {
            _.memberChain(id);
            return;
        }
        let st = CallCbState{ call: id, node: n };
        _.groupIf(_.isCallExpression(n.a), &st, cbCallExprBody);
    }

    fn newExpression(*_, id: Id) {
        const n = _.node(id);
        if (_.isTemplateOnItsOwnLineOnlyArgument(id)) { _.keyword("new"); _.callHead(n); _.argumentsOnOneLine(id); return; }
        let st = CallCbState{ call: id, node: n };
        _.groupIf(_.isCallExpression(n.a), &st, cbNewExprBody);
    }

    fn importExpression(*_, id: Id) {
        if (_.isTemplateOnItsOwnLineOnlyArgument(id) || (_.isLoneString(id) && !_.node(id).has(Flag.COMMENT))) {
            _.token("import");
            _.argumentsOnOneLine(id);
            return;
        }
        let st = CallCbState{ call: id };
        _.group(&st, cbImportExprBody);
    }

    fn argumentsOnOneLine(*_, call: Id) {
        _.token("(");
        let i: usize = 0;
        for (argument of _.args(call)) { if (i > 0) _.keyword(","); _.expr(argument); i += 1; }
        _.token(")");
    }

    fn isMultilineTemplateStartingOnSameLine(id: Id): bool {
        const n = _.node(id);
        const tpl: Id = if (n.kind == .Template) id else if (n.kind == .Tagged) n.c else return false;
        if (!n.has(Flag.MULTILINE) || _.hasLineTerminatorBefore(n.start)) return false;
        const items = _.list(tpl);
        let i: usize = 0;
        while (i < items.len) : (i += 2) {
            const q = _.node(items[i]);
            if (_.hasNewline(q.start, q.end)) return true;
        }
        return false;
    }

    fn isTemplateOnItsOwnLineOnlyArgument(call: Id): bool {
        const a = _.args(call);
        return a.len == 1 && _.isMultilineTemplateStartingOnSameLine(a[0]);
    }

    fn isLoneString(call: Id): bool {
        const a = _.args(call);
        return a.len == 1 && _.kind(a[0]) == .Str;
    }

    fn keepsArgumentsOnOneLine(*_, id: Id): bool {
        const n = _.node(id);
        const a = _.args(id);
        if (a.len == 0) return false;
        const callee = _.node(n.a);
        const first = _.kind(a[0]);
        if (callee.kind == .Ident) {
            const name = _.textOf(n.a);
            if (std.mem.eql(u8, name, "require")) {
                if (n.has(Flag.CHAIN)) { _.giveUp(); } else if (first == .Str || a.len > 1) return true;
            } else if (std.mem.eql(u8, name, "define") && _.kind(n.parent) == .ExprStmt) {
                _.giveUp();
            } else if ((std.mem.eql(u8, name, "async") || std.mem.eql(u8, name, "inject")
                || std.mem.eql(u8, name, "fakeAsync") || std.mem.eql(u8, name, "waitForAsync"))
                && _.parentKind(id) == .Call)
            {
                _.giveUp();
            }
        }
        if (a.len == 1) {
            if (first == .Template || first == .Tagged) return _.isTemplateOnItsOwnLineOnlyArgument(id);
            if (first == .Str) return _.isSimpleModuleImport(n);
            return false;
        }
        if ((a.len == 2 || a.len == 3) && (first == .Str || first == .Template)) return _.isTestCall(id);
        return false;
    }

    fn isSimpleModuleImport(call: Node): bool {
        const callee = _.node(call.a);
        if (callee.kind != .Dot || call.has(Flag.CHAIN)) return false;
        const obj = _.node(callee.a);
        if (obj.kind == .Meta) return std.mem.eql(u8, _.textOf(callee.a), "import.meta") && _.isName(callee.b, "resolve");
        if (obj.kind == .Ident) return obj.op == .Require && _.isName(callee.b, "resolve");
        if (obj.kind == .Dot) {
            const root = _.node(obj.a);
            return root.kind == .Ident && root.op == .Require && _.isName(obj.b, "resolve") && _.isName(callee.b, "paths");
        }
        return false;
    }

    /// Angular's wrappers aren't handled: a call of one gives up.
    fn isTestCall(id: Id): bool {
        const n = _.node(id);
        const a = _.args(id);
        if (a.len != 2 && a.len != 3) return false;
        const first = a[0]; const second = a[1];
        const third: Id = if (a.len == 3) a[2] else NONE;
        const fk = _.kind(first);
        return !n.has(Flag.OPTIONAL)
            && (fk == .Str || fk == .Template)
            && _.isFunctionLike(second)
            && (third == NONE || (_.kind(third) == .Num && _.params(second).len <= 1 && _.kind(_.node(second).d) == .Body))
            && _.isTestCallee(n.a)
            && !(_.flavor == .Oxfmt && _.hasCommentsAroundItems(n.c));
    }

    fn isTestCallee(callee: Id): bool {
        let names: [3][]const u8 = ["", "", ""];
        let count: usize = 0;
        let current = callee;
        while (_.kind(current) == .Dot && !_.isChainRoot(current) && count < 3) {
            names[count] = _.textOf(_.node(current).b);
            count += 1;
            current = _.node(current).a;
        }
        if (_.kind(current) != .Ident) return false;
        const root = _.textOf(current);
        const n0: []const u8 = if (count >= 1) names[count - 1] else "";
        const n1: []const u8 = if (count >= 2) names[count - 2] else "";
        const n2: []const u8 = if (count >= 3) names[count - 3] else "";
        if (count == 0) {
            if (std.mem.eql(u8, root, "it") || std.mem.eql(u8, root, "describe") || std.mem.eql(u8, root, "test")
                || std.mem.eql(u8, root, "skip") || std.mem.eql(u8, root, "xit") || std.mem.eql(u8, root, "xdescribe")
                || std.mem.eql(u8, root, "xtest") || std.mem.eql(u8, root, "fit") || std.mem.eql(u8, root, "fdescribe")
                || std.mem.eql(u8, root, "ftest")) return true;
            return std.mem.eql(u8, root, "bench") && _.flavor == .Oxfmt;
        }
        if (count == 1) {
            const is_it_or_desc = std.mem.eql(u8, root, "it") || std.mem.eql(u8, root, "describe");
            const is_test = std.mem.eql(u8, root, "test");
            if (is_it_or_desc && (std.mem.eql(u8, n0, "only") || std.mem.eql(u8, n0, "skip"))) return true;
            if (is_test && (std.mem.eql(u8, n0, "only") || std.mem.eql(u8, n0, "skip") || std.mem.eql(u8, n0, "fixme")
                || std.mem.eql(u8, n0, "step") || std.mem.eql(u8, n0, "describe"))) return true;
            if ((is_it_or_desc || is_test) && (std.mem.eql(u8, n0, "skipIf") || std.mem.eql(u8, n0, "runIf")
                || std.mem.eql(u8, n0, "concurrent") || std.mem.eql(u8, n0, "sequential") || std.mem.eql(u8, n0, "todo"))) return _.flavor == .Oxfmt;
            if ((std.mem.eql(u8, root, "it") || is_test) && std.mem.eql(u8, n0, "fails")) return _.flavor == .Oxfmt;
            if (std.mem.eql(u8, root, "describe") && std.mem.eql(u8, n0, "shuffle")) return _.flavor == .Oxfmt;
            if (is_test && std.mem.eql(u8, n0, "extend")) return _.flavor == .Oxfmt;
            if (std.mem.eql(u8, root, "bench") && (std.mem.eql(u8, n0, "only") || std.mem.eql(u8, n0, "skip") || std.mem.eql(u8, n0, "todo"))) return _.flavor == .Oxfmt;
            return std.mem.eql(u8, root, "Deno") && std.mem.eql(u8, n0, "test") && _.flavor == .Oxfmt;
        }
        if (count == 2 && std.mem.eql(u8, root, "test") && std.mem.eql(u8, n0, "describe")) {
            return std.mem.eql(u8, n1, "only") || std.mem.eql(u8, n1, "skip") || std.mem.eql(u8, n1, "fixme")
                || std.mem.eql(u8, n1, "parallel") || std.mem.eql(u8, n1, "serial");
        }
        return count == 3 && std.mem.eql(u8, root, "test") && std.mem.eql(u8, n0, "describe")
            && (std.mem.eql(u8, n1, "parallel") || std.mem.eql(u8, n1, "serial")) && std.mem.eql(u8, n2, "only");
    }

    fn isLongCurriedCall(id: Id): bool {
        const n = _.node(id);
        const count = _.args(id).len;
        const p = _.node(n.parent);
        const p_len = _.list(p.c).len;
        return count > 1 && p.kind == .Call && p.a == id && (_.language.isJavascript() || !_.isChainRoot(id)) && p_len >= 1 && p_len < count;
    }

    // ───────────────────────────── arguments ─────────────────────────────

    fn arguments(*_, call: Id) {
        const list_id = _.node(call).c;
        if (_.node(list_id).len == 0) { _.token("()"); } else {
            let st = CallCbState{ call: call };
            _.shortcut(list_id, &st, cbNonemptyArgs);
        }
    }

    fn trailingCommaAfterArguments(*_, call: Id) {
        if (_.kind(call) != .ImportCall) _.trailingComma(.Arguments);
    }

    fn hasEmptyLineInArgs(call: Id): bool {
        const a = _.args(call);
        let i: usize = 0;
        while (i + 1 < a.len) : (i += 1) {
            if (_.isEmptyLineBetween(a[i], a[i + 1])) return true;
        }
        return false;
    }

    fn nonemptyArguments(*_, call: Id) {
        if (_.hasCommentsAroundItems(_.node(call).c)) { _.argumentsWithComments(call); return; }
        if (_.args(call).len > 1 && _.isReactHookWithDepsArray(_.args(call))) { _.argumentsOnOneLine(call); return; }
        if (_.isFlat()) {
            if (_.isFunctionComposition(call)) { _.notFlat(); return; }
            const is_loose = _.kind(call) == .Call && _.isLongCurriedCall(call) && _.groupedLayout(_.args(call)) == null;
            let st = CallCbState{ call: call };
            _.groupIf(!is_loose, &st, cbPlainArgs);
            return;
        }
        if (_.flavor == .Oxfmt && _.isTemplateOnItsOwnLineOnlyArgument(call)) { _.argumentsOnOneLine(call); return; }
        if (_.hasEmptyLineInArgs(call) || _.isFunctionComposition(call)) { _.allArgsBrokenOut(call); return; }
        if (layout := _.groupedLayout(_.args(call))) { _.groupedArguments(call, layout); return; }
        if (_.kind(call) == .Call && _.isLongCurriedCall(call)) { _.plainArguments(call); return; }
        if (_.flatIsOn()) { let st = CallCbState{ call: call }; _.group(&st, cbPlainArgs); return; }
        const start_tag = _.reserveTag();
        _.plainArguments(call);
        const should_expand = _.willBreakFrom(start_tag + 1);
        if (f := _.hooks.group_from_fn) f(_.hooks.ctx, start_tag, should_expand);
    }

    fn isFunctionComposition(call: Id): bool {
        if (_.kind(_.node(call).parent) == .Decorators) return false;
        if (tp := _.hooks.tree_ptr) return unsafe { tp.isFunctionComposition(_.args(call)) };
        return false;
    }

    fn argumentsWithComments(*_, call: Id) {
        const list_id = _.node(call).c;
        if (_.flavor == .Oxfmt && _.isTemplateOnItsOwnLineOnlyArgument(call)) { _.giveUp(); return; }
        if (_.hasEmptyLineInArgs(call) || _.isFunctionComposition(call)) {
            let st = CallCbState{ call: call, flag: true };
            _.groupWith(true, null, &st, cbArgsCommentsWrite);
            return;
        }
        if (grouped := _.groupedArgumentAmongComments(list_id)) {
            const gn = _.node(grouped); const ln = _.node(list_id);
            const cur_args = _.args(call);
            const last_end = if (cur_args.len > 0) _.node(cur_args[cur_args.len - 1]).end else gn.end;
            const is_broken = _.isGroupedCommentBroken(ln, gn, last_end);
            if (is_broken) {
                let st = CallCbState{ call: call, flag: true };
                _.groupWith(true, null, &st, cbArgsCommentsWrite);
            } else { _.giveUp(); }
            return;
        }
        if (_.kind(call) == .Call && _.isLongCurriedCall(call)) {
            let st = CallCbState{ call: call, flag: false };
            cbArgsCommentsWrite(_, &st);
            return;
        }
        if (_.flatIsOn()) {
            let st = CallCbState{ call: call, flag: false };
            _.group(&st, cbArgsCommentsWrite);
            return;
        }
        const start_tag = _.reserveTag();
        let st = CallCbState{ call: call, flag: false };
        cbArgsCommentsWrite(_, &st);
        const should_expand = _.willBreakFrom(start_tag + 1);
        if (f := _.hooks.group_from_fn) f(_.hooks.ctx, start_tag, should_expand);
    }

    fn isGroupedCommentBroken(ln: Node, gn: Node, last_end: u32): bool {
        const c_before = _.commentsBetween(ln.start, gn.start);
        const c_after = _.commentsBetween(gn.end, last_end);
        const at_end = _.commentsBetween(last_end, ln.end);
        let has_end_line_comment = false;
        for (c of at_end) { if (c.kind == .Line) { has_end_line_comment = true; break; } }
        return _.hasLineBreakAfter(c_before) || _.hasLineBreakAfter(c_after) || has_end_line_comment;
    }

    /// The argument that's grouped. It has no comments.
    fn groupedArgumentAmongComments(list_id: Id): Id? {
        const ln = _.node(list_id);
        const a = _.list(list_id);
        if (a.len == 0) return null;
        const last = a[a.len - 1];
        const before_last = if (a.len >= 2)
            _.commentsAfterItem(ln, a[a.len - 2], last).leading_next
        else
            _.commentsBetween(ln.start, _.node(last).start);
        const has_comments = before_last.len > 0 || _.commentsBetween(_.node(last).end, ln.end).len > 0;
        const lk = _.kind(last);
        if (has_comments && (_.canGroupExpressionArgument(last) || ((lk == .Object || lk == .Array) && _.flavor == .Prettier))) return null;
        const layout_opt = _.groupedLayout(a);
        if (layout_opt == null) return null;
        if (layout_opt.? == .Last) return last;
        const first = a[0];
        const after = _.commentsAfterItem(ln, first, last);
        const first_has_comments = _.commentsBetween(ln.start, _.node(first).start).len > 0
            || after.before_separator.len > 0 || after.at_end_of_line.len > 0
            || (_.flavor == .Oxfmt && _.hasLineBreakAfter(after.leading_next));
        return if (!first_has_comments) first else null;
    }

    fn plainArguments(*_, call: Id) {
        _.token("(");
        let st = CallCbState{ call: call };
        _.softBlockIndent(&st, cbPlainArgsInner);
        _.token(")");
    }

    fn isEmptyLineBetween(argument: Id, next: Id): bool {
        const end_pos = _.node(argument).end;
        if (_.flavor == .Oxfmt) {
            const between = _.slice(end_pos, _.node(next).start);
            return between.len > 2 && countByte(between, '\n') >= 2;
        }
        return _.isNextLineEmpty(end_pos);
    }

    fn allArgsBrokenOut(*_, call: Id) {
        let st = CallCbState{ call: call };
        _.groupWith(true, null, &st, cbAllArgsOuter);
    }

    fn allElementsBrokenOut(*_, call: Id, elements: []const InternedRef?) {
        let st = CallCbState{ call: call, elements: elements };
        _.groupWith(true, null, &st, cbAllElemsOuter);
    }

    fn groupedLayout(a: []const Id): Grouped? {
        if (a.len == 0) return null;
        const last = a[a.len - 1];
        const penultimate: Id = if (a.len >= 2) a[a.len - 2] else NONE;
        if (_.canGroupExpressionArgument(last)) return if (_.shouldGroupLast(a.len, penultimate, last)) .Last else null;
        return if (a.len == 2 && _.shouldGroupFirst(penultimate, last)) .First else null;
    }

    fn shouldGroupFirst(first: Id, second: Id): bool {
        const n = _.node(first);
        const sk = _.kind(second);
        return _.isFunctionLike(first) && _.kind(n.d) == .Body
            && sk != .Fn && sk != .Arrow && sk != .Cond && sk != .Spread
            && !(n.has(Flag.PARENS) && _.flavor == .Oxfmt)
            && _.isHopefullyShortCallArgument(second);
    }

    fn shouldGroupLast(count: usize, penultimate: Id, last: Id): bool {
        const k = _.kind(last);
        if (k == _.kind(penultimate)) return false;
        return k != .Array || count == 1 || !((count == 2 && _.kind(penultimate) == .Arrow) || _.canConciselyPrintArray(last));
    }

    fn isSimpleTsType(ty: Id): bool {
        let n = _.node(ty);
        if (n.kind == .ArrayType) n = _.node(n.a);
        if (n.kind == .ArrayType) n = _.node(n.a);
        if (n.kind == .TypeRef) {
            const type_args = _.list(n.b);
            if (type_args.len == 1) n = _.node(type_args[0]);
        }
        if (n.kind == .TypeRef) return n.b == NONE;
        return n.kind == .TypeKeyword || n.kind == .LiteralType || n.kind == .TemplateType;
    }

    fn isHopefullyShortCallArgument(id: Id): bool {
        const n = _.node(id);
        return switch (n.kind) {
            .As, .Satisfies => _.isSimpleTsType(n.b) && _.isSimpleArgument(n.a, 1),
            .Call => if (_.args(id).len > 1 && _.isCallExpression(id)) false else _.isSimpleArgument(id, 0),
            .New, .ImportCall => if (_.args(id).len > 1) false else _.isSimpleArgument(id, 0),
            .Binary, .Logical => _.isSimpleArgument(n.a, 1) && _.isSimpleArgument(n.b, 1),
            .Regex => true,
            else => _.isSimpleArgument(id, 0),
        };
    }

    fn canGroupExpressionArgument(id_in: Id): bool {
        let id = id_in;
        while (true) {
            const n = _.node(id);
            switch (n.kind) {
                .Object, .Array => return n.len > 0 || n.has(Flag.COMMENT),
                .As, .Satisfies => { id = n.a; },
                .Arrow => break,
                else => return n.kind == .Fn,
            }
        }
        let is_recursion = false;
        while (true) {
            const body = _.node(id).d;
            switch (_.kind(body)) {
                .Body, .Object, .Array, .Jsx => return true,
                .Arrow => { id = body; is_recursion = true; },
                .Cond => return !is_recursion,
                else => return !is_recursion && _.kind(_.stripNonNull(body)) == .Call,
            }
        }
    }

    fn makeGroupedOptions(k: K, grouped: Grouped?): ExprOptions {
        if (k == .Arrow) return ExprOptions{ Arrow: ArrowOptions{ caches: true, grouped: grouped, assignment_layout: null } };
        return ExprOptions{ Function: .Cached };
    }

    fn groupedArguments(*_, call: Id, layout: Grouped) {
        const arg_count = _.args(call).len;
        if (arg_count == 0) return;
        const last_index = arg_count - 1;
        const grouped_index: usize = if (layout == .First) 0 else last_index;
        const argument = _.args(call)[grouped_index];
        const n = _.node(argument);
        const ck = _.kind(call);
        const is_call = if (ck == .New) _.flavor == .Oxfmt else ck == .Call;
        const caches: bool = switch (n.kind) {
            .Fn => layout == .Last && is_call && (last_index != 0 || _.hasOnlySimpleParameters(argument, false)),
            .Arrow => _.kind(n.d) != .Body || _.params(argument).len > 0 || n.b != NONE || n.c != NONE,
            else => false,
        };
        if (_.flatIsOn()) {
            const opts: ExprOptions = if (!caches) .None
                else if (n.kind == .Arrow) ExprOptions{ Arrow: ArrowOptions{ grouped: layout } }
                else ExprOptions{ Function: .Grouped };
            if (caches && _.mayBeDecoratedFunction(call, argument)) { _.giveUp(); return; }
            _.followGroupedArguments(call, argument, opts);
            return;
        }
        let elements = OwnedList<InternedRef?>.init();
        let grouped_breaks = false;
        let non_grouped_breaks = false;
        let i: usize = 0;
        while (i < arg_count) : (i += 1) {
            const it = _.args(call)[i];
            let st = CallCbState{ target: it, flag: i == grouped_index && caches, index: i, last_index: last_index, options: _.makeGroupedOptions(n.kind, null) };
            const elem = _.intern(&st, cbInternGroupedArg);
            const breaks = if (e_ref := elem) e_ref.will_break else false;
            if (i == grouped_index) { grouped_breaks = breaks; } else { non_grouped_breaks = non_grouped_breaks || breaks; }
            elements.push(elem);
        }
        if (non_grouped_breaks) { _.allElementsBrokenOut(call, elements.slice()); return; }
        let v_st = CallCbState{ call: call, elements: elements.slice() };
        const most_expanded = _.variant(&v_st, cbVariantAllElems);
        if (caches) {
            if (_.mayBeDecoratedFunction(call, argument)) { _.giveUp(); return; }
            let function_id = argument;
            while (true) {
                const has_parameters = _.params(function_id).len > 0;
                if ((has_parameters || _.kind(function_id) == .Arrow)
                    && (!_.removeSoftLinesOfCached(function_id, .Parameters)
                        || (!has_parameters && _.flavor == .Oxfmt && !_.removeSoftLinesOfCached(function_id, .EmptyParameters))))
                {
                    _.allElementsBrokenOut(call, elements.slice());
                    return;
                }
                function_id = _.node(function_id).d;
                if (layout == .First || _.kind(function_id) != .Arrow) break;
            }
            let re_st = CallCbState{ target: argument, flag: true, index: grouped_index, last_index: last_index, options: _.makeGroupedOptions(n.kind, layout) };
            const re_elem = _.intern(&re_st, cbInternGroupedArg);
            grouped_breaks = if (e_ref := re_elem) e_ref.will_break else false;
            if (grouped_index < elements.len()) {
                let elems_mut = elements.sliceMut();
                elems_mut[grouped_index] = re_elem;
            }
        }
        let mid_st = CallCbState{ flag: true, index: grouped_index, elements: elements.slice() };
        const middle = _.variant(&mid_st, cbGroupedOnOneLine);
        if (grouped_breaks) {
            if (f := _.hooks.expand_parent_fn) f(_.hooks.ctx);
            const pair: [2]InternedRef? = [middle, most_expanded];
            if (f := _.hooks.best_fitting_fn) f(_.hooks.ctx, pair[0..2], .MostExpanded);
            return;
        }
        let flat_st = CallCbState{ flag: false, index: grouped_index, elements: elements.slice() };
        const most_flat = _.variant(&flat_st, cbGroupedOnOneLine);
        const triple: [3]InternedRef? = [most_flat, middle, most_expanded];
        if (f := _.hooks.best_fitting_fn) f(_.hooks.ctx, triple[0..3], .MostExpanded);
    }

    fn followGroupedArguments(*_, call: Id, grouped: Id, opts: ExprOptions) {
        const list_node = _.node(_.node(call).c);
        if (!list_node.has(Flag.MULTILINE)) {
            let st = CallCbState{ call: call };
            _.group(&st, cbFollowFlatGroup);
            return;
        }
        const start_pos = _.position();
        const is_in_flat_variant = _.followIsInFlatVariant();
        const before = _.followForcedBreaks();
        let breaks_in_grouped: u32 = 0;
        const next_byte_idx: usize = @intCast(list_node.start + 1);
        if (next_byte_idx < _.src.len && _.src[next_byte_idx] == '\n') {
            const is_chain = _.kind(grouped) == .Arrow && _.kind(_.node(grouped).d) == .Arrow;
            if (f := _.hooks.start_expanded_variant_fn) f(_.hooks.ctx);
            _.token("(");
            let st = CallCbState{ call: call, target: grouped };
            _.softBlockIndent(&st, cbFollowExpandedInner);
            breaks_in_grouped = st.breaks_in_grouped;
            _.token(")");
            if (f := _.hooks.end_group_fn) f(_.hooks.ctx);
            if (_.followForcedBreaks() - before == breaks_in_grouped) {
                _.hooks.flat_matches_and_fn(_.hooks.ctx, !is_chain && !is_in_flat_variant);
                if (f := _.hooks.must_not_fit_fn) f(_.hooks.ctx, start_pos, st.first_line);
            }
            return;
        }
        _.token("(");
        if (f := _.hooks.may_break_in_expanded_variant_fn) f(_.hooks.ctx);
        if (f := _.hooks.start_flat_variant_fn) f(_.hooks.ctx);
        const arg_count = _.args(call).len;
        let i: usize = 0;
        while (i < arg_count) : (i += 1) {
            const argument = _.args(call)[i];
            if (i > 0) _.keyword(",");
            if (argument != grouped) {
                _.expr(argument);
            } else {
                const inner_before = _.followForcedBreaks();
                if (f := _.hooks.start_expanded_variant_fn) f(_.hooks.ctx);
                if (!is_in_flat_variant) { if (f := _.hooks.must_fit_fn) f(_.hooks.ctx); }
                _.exprWith(argument, opts);
                if (f := _.hooks.end_group_fn) f(_.hooks.ctx);
                breaks_in_grouped = _.followForcedBreaks() - inner_before;
            }
        }
        _.token(")");
        if (f := _.hooks.end_group_fn) f(_.hooks.ctx);
        _.hooks.flat_matches_and_fn(_.hooks.ctx, _.followForcedBreaks() - before == breaks_in_grouped);
        if (breaks_in_grouped == 0) {
            _.hooks.flat_matches_and_fn(_.hooks.ctx, !is_in_flat_variant);
            if (f := _.hooks.must_not_fit_fn) f(_.hooks.ctx, start_pos, null);
        }
    }

    fn removeSoftLinesOfCached(*_, func_id: Id, part: Part): bool {
        const cached_opt = _.cacheGet(func_id, part);
        if (cached_opt == null) return true;
        let cap_st = CallCbState{ cached_ref: cached_opt };
        const captured = _.capture(&cap_st, cbCaptureCached);
        let clean_st = CallCbState{ captured_ref: captured };
        const cleaned_opt = _.intern(&clean_st, cbSigWithoutLines);
        if (cleaned_opt == null) return true;
        const cleaned = cleaned_opt.?;
        if (cleaned.will_break) return false;
        if (f := _.hooks.cache_insert_fn) f(_.hooks.ctx, func_id, part, cleaned);
        return true;
    }

    fn isReactHookWithDepsArray(a: []const Id): bool {
        let callback: Id = NONE;
        let deps: Id = NONE;
        if (a.len == 2) { callback = a[0]; deps = a[1]; }
        else if (a.len == 3 && _.kind(a[0]) == .Ident) { callback = a[1]; deps = a[2]; }
        else return false;
        const dn = _.node(deps);
        return dn.kind == .Array && _.kind(callback) == .Arrow && _.params(callback).len == 0
            && _.kind(_.node(callback).d) == .Body && !(dn.len == 0 && dn.has(Flag.COMMENT));
    }

    // ───────────────────────────── members ─────────────────────────────

    fn memberExpression(*_, id: Id) {
        const n = _.node(id);
        const start_elems = _.elementsLen();
        const needs_label = n.kind == .Dot && _.mayNeedLabelOfObject(id);
        if (needs_label) {
            if (_.flatIsOn()) { _.notFlat(); return; }
            let ex_st = CallCbState{ target: n.a };
            _.exactly(&ex_st, cbExactlyExpr);
        } else { _.expr(n.a); }
        _.boundaryAfterObject();
        if (n.kind == .Index) { _.computedMember(id); return; }
        if (_.shouldInlineMember(id, start_elems, needs_label)) { _.lookup(n); return; }
        let st = CallCbState{ node: n };
        _.group(&st, cbMemberLookupGroup);
    }

    fn lookup(*_, member: Node) {
        const name = _.node(member.b);
        _.token(if (member.has(Flag.OPTIONAL)) "?." else ".");
        _.source(name.start, name.end);
    }

    fn mayNeedLabelOfObject(id: Id): bool {
        if (_.isFlat()) return false;
        let outer = _.node(_.node(id).parent);
        while (outer.kind == .NonNull) outer = _.node(outer.parent);
        if (outer.kind != .Assign && outer.kind != .Declarator) return false;
        let obj = _.node(_.node(id).a);
        while (true) {
            switch (obj.kind) {
                .Dot, .Index => { obj = _.node(obj.a); },
                .NonNull => { if (_.flavor == .Oxfmt) { obj = _.node(obj.a); } else return false; },
                .Call => { const ck = _.kind(obj.a); return ck == .Dot || ck == .Index; },
                else => return false,
            }
        }
    }

    fn shouldInlineMember(id: Id, start_elems: usize, needs_label: bool): bool {
        const n = _.node(id);
        const is_private = _.kind(n.b) == .PrivateName;
        if (is_private && _.flavor == .Oxfmt) return true;
        let outer = _.node(n.parent);
        while (outer.kind == .NonNull) outer = _.node(outer.parent);
        if (outer.kind != .Dot && outer.kind != .Index && !is_private && _.kind(n.a) == .Ident) return true;
        const outer_is_assign = outer.kind == .Assign && !outer.has(Flag.TARGET);
        if (outer_is_assign || outer.kind == .Declarator) {
            const obj = _.stripNonNull(n.a);
            if ((_.kind(obj) == .Call && _.args(obj).len > 0) || (needs_label && _.hasLabelFrom(start_elems, .MemberChain))) return true;
        }
        const looks_through_chains = _.language.isJavascript() || _.flavor == .Oxfmt;
        let child = id;
        let is_on_left_edge = true;
        while (true) {
            if (!looks_through_chains && _.isChainRoot(child)) return false;
            const parent_id = _.node(child).parent;
            const above = _.node(parent_id);
            switch (above.kind) {
                .Dot, .Index, .NonNull => { is_on_left_edge = is_on_left_edge && above.a == child; child = parent_id; },
                .New => return is_on_left_edge,
                else => return above.kind == .Assign && !above.has(Flag.TARGET) && _.kind(above.a) != .Ident,
            }
        }
    }

    fn mayHaveEmbeddedLanguage(template: Id): bool {
        const parent = _.node(_.node(template).parent);
        if (parent.kind == .Tagged && parent.c == template) {
            const tag = _.textOf(parent.a);
            let root_len: usize = 0;
            while (root_len < tag.len && isAsciiAlpha(tag[root_len])) : (root_len += 1) {}
            const prefix = tag[0..root_len];
            const is_known_root = prefix.len == 0
                || std.mem.eql(u8, prefix, "css") || std.mem.eql(u8, prefix, "styled")
                || std.mem.eql(u8, prefix, "gql") || std.mem.eql(u8, prefix, "graphql")
                || std.mem.eql(u8, prefix, "html") || std.mem.eql(u8, prefix, "md")
                || std.mem.eql(u8, prefix, "markdown");
            return (is_known_root && !std.mem.eql(u8, tag, "$"))
                || containsSlice(tag, "extend") || std.mem.endsWith(u8, tag, "each");
        }
        if (parent.kind == .JsxContainer) {
            const above = _.node(parent.parent);
            if (above.kind == .JsxAttr) return std.mem.eql(u8, _.textOf(above.a), "css");
            return std.mem.eql(u8, _.textOf(_.node(above.a).a), "style");
        }
        if (parent.kind == .Args) return _.isName(_.node(parent.parent).a, "graphql");
        return false;
    }

    fn mayBeDecoratedFunction(call: Id, argument: Id): bool {
        if (tp := _.hooks.tree_ptr) return unsafe { mayBeDecoratedFunctionTree(tp, call, argument) };
        const n = _.node(call);
        if (n.kind != .Call || _.kind(n.a) != .Call || _.kind(argument) != .Arrow) return false;
        if (_.kind(_.node(argument).d) != .Body || _.list(n.c).len != 1) return false;
        const pk = _.kind(n.parent);
        return pk == .Declarator || pk == .ExportDefault || pk == .Assign;
    }
}

pub fn mayBeDecoratedFunctionTree(t: *const Tree!, call: Id, argument: Id): bool {
    const n = unsafe { t.node(call) };
    if (n.kind != .Call || unsafe { t.kind(n.a) } != .Call || unsafe { t.kind(argument) } != .Arrow) return false;
    if (unsafe { t.kind(t.node(argument).d) } != .Body || unsafe { t.list(n.c) }.len != 1) return false;
    const pk = unsafe { t.kind(n.parent) };
    return pk == .Declarator || pk == .ExportDefault || pk == .Assign;
}
