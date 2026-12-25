// Source: bun-v1.5.0 src/format/js/settled/emit/object.rs | Eco: standalone
//! Objects, arrays and patterns.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum FlatState: u8 { Off, On, Following }
pub enum LineMode: u8 { SoftOrSpace, SoftOrSpaceEmpty, Soft, Hard, Empty }
pub enum GroupMode: u8 { Flat, Expand, StaysExpanded }
pub enum TrailingCommas: u8 { None, ES5, All }
pub struct Span { start: u32 = 0, end: u32 = 0 }
pub type GroupId = u32;

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const SpanFn = *const fn (*!?, u32, u32) void; pub const SpanBoolFn = *const fn (*!?, u32, u32) bool;
pub const StrFn = *const fn (*!?, []const u8) void; pub const U32Fn = *const fn (*!?) u32;
pub const LineModeFn = *const fn (*!?, LineMode) void; pub const TrailFn = *const fn (*!?, TrailingCommas) void;
pub const StartGroupFn = *const fn (*!?, GroupMode, GroupId?) void; pub const LinesBeforeFn = *const fn (*!?, Span, Span?, bool) u32;
pub const HugParamsFn = *const fn (*!?, Id, bool) bool; pub const EmptyAfterFn = *const fn (*!?, []const u8, usize) bool;
pub const ArrayBreakFn = *const fn (*!?, []const Id) bool;
pub const ItemCb = *const fn (*ObjectEmitter, Id) void; pub const SepCb = *const fn (*ObjectEmitter, Id, Id, Span?) void;
pub const TrailCb = *const fn (*ObjectEmitter, Id, bool, TrailingCommas?, bool) void;
pub const WrapCb = *const fn (*ObjectEmitter, Id, GroupId, TrailingCommas?, bool) void;
pub const WrapFn = *const fn (*!?, *ObjectEmitter, Id, GroupId, TrailingCommas?, bool, WrapCb) void;
pub const SpaceWrapFn = *const fn (*!?, bool, *ObjectEmitter, Id, GroupId, TrailingCommas?, bool, WrapCb) void;
pub const GroupWithFn = *const fn (*!?, bool, GroupId?, *ObjectEmitter, Id, GroupId, TrailingCommas?, bool, WrapCb) void;
pub const IfBreaksFn = *const fn (*!?, GroupId?, *ObjectEmitter, Id, GroupId, TrailingCommas?, bool, WrapCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *ObjectEmitter, ItemCb) void;
pub const ItemsFn = *const fn (*!?, Id, u32, TrailingCommas?, bool, *ObjectEmitter, SepCb, ItemCb, TrailCb) void;

pub struct ObjectHooks {
    ctx: *!? = null,
    is_safe_to_recurse_fn: BoolFn? = null, give_up_fn: VoidFn? = null, not_flat_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null, list_of_fn: ListOfFn? = null,
    get_lines_before_fn: LinesBeforeFn? = null, has_newline_fn: SpanBoolFn? = null,
    has_bracket_spacing_fn: BoolFn? = null, preserves_expanded_objects_fn: BoolFn? = null,
    is_function_node_fn: IdBoolFn? = null, should_hug_fn_params_fn: HugParamsFn? = null,
    should_break_array_fn: ArrayBreakFn? = null, is_line_after_elem_empty_fn: EmptyAfterFn? = null,
    token_fn: StrFn? = null, keyword_fn: StrFn? = null, space_fn: VoidFn? = null,
    line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null, trailing_comma_fn: TrailFn? = null,
    source_fn: SpanFn? = null, source_of_fn: IdFn? = null, expr_fn: IdFn? = null,
    assignment_like_fn: IdFn? = null, key_fn: IdFn? = null, signatures_fn: IdFn? = null,
    dangling_comments_fn: IdFn? = null, grouped_method_params_fn: IdFn? = null, function_body_fn: IdFn? = null,
    group_id_fn: U32Fn? = null, start_group_of_fn: StartGroupFn? = null, end_group_fn: VoidFn? = null,
    start_fill_fn: VoidFn? = null, end_fill_fn: VoidFn? = null,
    group_fn: WrapFn? = null, group_with_fn: GroupWithFn? = null,
    soft_block_indent_fn: WrapFn? = null, soft_block_indent_with_space_fn: SpaceWrapFn? = null,
    entry_fn: WrapFn? = null, exactly_fn: WrapFn? = null, if_breaks_fn: IfBreaksFn? = null,
    shortcut_fn: ShortcutFn? = null, items_fn: ItemsFn? = null,
}

fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }

fn cbCommaNodesSep(e: *ObjectEmitter, prev: Id, next: Id, comment: Span?) {
    * = prev; if (e.hasEmptyLineBefore(next, comment)) { e.lineOf(.Empty); } else { e.line(); }
}
fn cbCommaPlainSep(e: *ObjectEmitter, prev: Id, next: Id, comment: Span?) { * = prev; * = next; * = comment; e.line(); }
fn cbCommaTrailing(e: *ObjectEmitter, elem: Id, is_last: bool, trailing: TrailingCommas?, flag: bool) {
    * = elem; * = flag; if (!is_last) { e.token(","); } else if (kind := trailing) { e.trailingComma(kind); }
}
fn cbProperty(e: *ObjectEmitter, id: Id) { e.property(id); }
fn cbBindingProperty(e: *ObjectEmitter, id: Id) { e.bindingProperty(id); }
fn cbAssignShortcut(e: *ObjectEmitter, id: Id) { e.assignmentLike(id); }
fn cbPatternShortcut(e: *ObjectEmitter, id: Id) { e.patternWithoutShortcut(id); }

fn cbObjectBody(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) {
    * = gid; * = trailing; * = flag;
    if (e.kind(id) == .Object) { e.commaSeparatedNodes(id, .ES5, cbProperty); } else { e.signatures(id); }
}
fn cbObjectInner(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) {
    e.softBlockIndentWithSpace(e.hasBracketSpacing(), id, gid, trailing, flag, cbObjectBody);
}
fn cbPatternGroup(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { * = gid; * = trailing; * = flag; e.pattern(id); }
fn cbObjectPatternBody(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { * = gid; * = flag; e.commaSeparatedNodes(id, trailing, cbBindingProperty); }
fn cbObjectPatternInner(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) {
    e.softBlockIndentWithSpace(e.hasBracketSpacing(), id, gid, trailing, flag, cbObjectPatternBody);
}
fn cbArrayElementsWrap(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { * = gid; * = trailing; * = flag; e.arrayElements(id); }
fn cbArrayPatternGroup(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { e.softBlockIndent(id, gid, trailing, flag, cbArrayElementsWrap); }
fn cbArrayMainBody(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) {
    * = trailing; * = flag;
    if (!e.isFlat() && e.canConciselyPrintArray(id)) {
        if (e.flat == .On) { e.notFlat(); } else { e.filledArrayElements(id, gid); }
    } else { e.arrayElements(id); }
}
fn cbArrayMainGroup(e: *ObjectEmitter, id: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { e.softBlockIndent(id, gid, trailing, flag, cbArrayMainBody); }
fn cbFillSep(e: *ObjectEmitter, prev_end: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) {
    * = gid; * = trailing; * = flag;
    if (e.isLineAfterElementEmpty(prev_end as usize)) { e.lineOf(.Empty); } else { e.line(); }
}
fn cbFillExactExpr(e: *ObjectEmitter, elem: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { * = gid; * = trailing; * = flag; e.expr(elem); }
fn cbFillCommaToken(e: *ObjectEmitter, elem: Id, gid: GroupId, trailing: TrailingCommas?, flag: bool) { * = elem; * = gid; * = trailing; * = flag; e.token(","); }
fn cbFillEntry(e: *ObjectEmitter, elem: Id, gid: GroupId, trailing: TrailingCommas?, is_last: bool) {
    e.exactly(elem, gid, trailing, is_last, cbFillExactExpr);
    if (!is_last) { e.token(","); } else if (trailing != null) { e.ifBreaks(gid, elem, gid, trailing, is_last, cbFillCommaToken); }
}
fn cbArrayElemSep(e: *ObjectEmitter, prev: Id, next: Id, comment: Span?) {
    * = next; * = comment;
    if (!e.isFlat() && e.isLineAfterElementEmpty(e.node(prev).end as usize)) {
        if (e.flavor == .Oxfmt) { e.lineOf(.Empty); } else { e.lineOf(.SoftOrSpaceEmpty); }
    } else { e.line(); }
}
fn cbArrayElemPatternItem(e: *ObjectEmitter, elem: Id) { if (e.kind(elem) != .Hole) e.pattern(elem); }
fn cbArrayElemExprItem(e: *ObjectEmitter, elem: Id) { if (e.kind(elem) != .Hole) e.expr(elem); }
fn cbArrayElemTrailing(e: *ObjectEmitter, elem: Id, is_last: bool, trailing: TrailingCommas?, is_target: bool) {
    * = trailing;
    switch (e.kind(elem)) {
        .Hole => e.token(","),
        .Rest => {},
        .Spread => { if (!is_target) { if (is_last) e.trailingComma(.ES5) else e.token(","); } },
        else => { if (is_last) e.trailingComma(.ES5) else e.token(","); },
    }
}

pub struct ObjectEmitter {
    src: []const u8 = "",
    flavor: Flavor = .Prettier,
    flat: FlatState = .Off,
    trailing_commas: TrailingCommas = .ES5,
    hooks: ObjectHooks = ObjectHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn span(id: Id): Span { const n = _.node(id); return Span{ start: n.start, end: n.end }; }
    fn isFlat(): bool { return _.flat != .Off; }
    fn isSafeToRecurse(): bool { if (f := _.hooks.is_safe_to_recurse_fn) return f(_.hooks.ctx); return true; }
    fn hasBracketSpacing(): bool { if (f := _.hooks.has_bracket_spacing_fn) return f(_.hooks.ctx); return true; }
    fn preservesExpandedObjects(): bool { if (f := _.hooks.preserves_expanded_objects_fn) return f(_.hooks.ctx); return true; }
    fn hasNewline(s: u32, e: u32): bool { if (f := _.hooks.has_newline_fn) return f(_.hooks.ctx, s, e); return false; }
    fn isFunctionNode(id: Id): bool { if (f := _.hooks.is_function_node_fn) return f(_.hooks.ctx, id); return false; }
    fn shouldHugFnParams(id: Id, b: bool): bool { if (f := _.hooks.should_hug_fn_params_fn) return f(_.hooks.ctx, id, b); return false; }
    fn shouldBreakArray(elems: []const Id): bool { if (f := _.hooks.should_break_array_fn) return f(_.hooks.ctx, elems); return false; }

    fn isLineAfterElementEmpty(end: usize): bool {
        if (f := _.hooks.is_line_after_elem_empty_fn) return f(_.hooks.ctx, _.src, end);
        let at = end;
        while (at < _.src.len && _.src[at] != ',') { at += 1; }
        if (at < _.src.len && _.src[at] == ',') { at += 1; }
        let newlines: u32 = 0;
        while (at < _.src.len) : (at += 1) {
            const b = _.src[at];
            if (b == '\n') { newlines += 1; if (newlines >= 2) return true; }
            else if (b != ' ' && b != '\t' && b != '\r') { break; }
        }
        return false;
    }

    fn hasEmptyLineBefore(id: Id, first_comment: Span?): bool {
        if (_.isFlat()) return false;
        if (f := _.hooks.get_lines_before_fn) {
            return f(_.hooks.ctx, _.span(id), first_comment, _.flavor == .Prettier) > 1;
        }
        return false;
    }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn notFlat(*_) { if (f := _.hooks.not_flat_fn) f(_.hooks.ctx); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn keywordIf(*_, cond: bool, s: []const u8) { if (cond) _.keyword(s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, m: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, m); }
    fn trailingComma(*_, k: TrailingCommas) { if (f := _.hooks.trailing_comma_fn) f(_.hooks.ctx, k); }
    fn source(*_, s: u32, e: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, s, e); }
    fn sourceOf(*_, id: Id) { if (f := _.hooks.source_of_fn) f(_.hooks.ctx, id); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn assignmentLike(*_, id: Id) { if (f := _.hooks.assignment_like_fn) f(_.hooks.ctx, id); }
    fn key(*_, id: Id) { if (f := _.hooks.key_fn) f(_.hooks.ctx, id); }
    fn signatures(*_, id: Id) { if (f := _.hooks.signatures_fn) f(_.hooks.ctx, id); }
    fn danglingComments(*_, id: Id) { if (f := _.hooks.dangling_comments_fn) f(_.hooks.ctx, id); }
    fn groupedMethodParams(*_, id: Id) { if (f := _.hooks.grouped_method_params_fn) f(_.hooks.ctx, id); }
    fn functionBody(*_, id: Id) { if (f := _.hooks.function_body_fn) f(_.hooks.ctx, id); }
    fn groupId(*_): GroupId { if (f := _.hooks.group_id_fn) return f(_.hooks.ctx); return 0; }
    fn startGroupOf(*_, mode: GroupMode, gid: GroupId?) { if (f := _.hooks.start_group_of_fn) f(_.hooks.ctx, mode, gid); }
    fn endGroup(*_) { if (f := _.hooks.end_group_fn) f(_.hooks.ctx); }
    fn startFill(*_) { if (f := _.hooks.start_fill_fn) f(_.hooks.ctx); }
    fn endFill(*_) { if (f := _.hooks.end_fill_fn) f(_.hooks.ctx); }

    fn group(*_, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn groupWith(*_, expand: bool, ogid: GroupId?, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, expand, ogid, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn softBlockIndent(*_, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn softBlockIndentWithSpace(*_, sp: bool, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.soft_block_indent_with_space_fn) { f(_.hooks.ctx, sp, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn entry(*_, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.entry_fn) { f(_.hooks.ctx, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn exactly(*_, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.exactly_fn) { f(_.hooks.ctx, _, id, gid, t, b, cb); } else { cb(_, id, gid, t, b); }
    }
    fn ifBreaks(*_, ogid: GroupId?, id: Id, gid: GroupId, t: TrailingCommas?, b: bool, cb: WrapCb) {
        if (f := _.hooks.if_breaks_fn) { f(_.hooks.ctx, ogid, _, id, gid, t, b, cb); }
    }
    fn shortcut(*_, id: Id, cb: ItemCb) {
        if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, cb); } else { cb(_, id); }
    }

    /// `join_nodes_with_soft_line().entries_with_trailing_separator(.., ",", ..)`
    fn commaSeparatedNodes(*_, owner: Id, trailing_comma: TrailingCommas?, item: ItemCb) {
        if (f := _.hooks.items_fn) {
            f(_.hooks.ctx, owner, _.node(owner).start, trailing_comma, false, _, cbCommaNodesSep, item, cbCommaTrailing);
        }
    }

    /// The same, without empty lines.
    fn commaSeparated(*_, owner: Id, trailing_comma: TrailingCommas?, item: ItemCb) {
        if (f := _.hooks.items_fn) {
            f(_.hooks.ctx, owner, _.node(owner).start, trailing_comma, false, _, cbCommaPlainSep, item, cbCommaTrailing);
        }
    }

    /// An object literal or a type literal.
    fn objectLike(*_, id: Id) {
        const n = _.node(id);
        _.token("{");
        const items = _.listOf(n);
        if (items.len == 0) {
            if (n.has(Flag.COMMENT) && n.kind == .TypeLiteral && _.shouldHugTypeLiteral(id)) {
                _.giveUp();
            } else {
                _.danglingComments(id);
            }
        } else {
            const first = items[0];
            if (n.kind == .TypeLiteral && _.shouldHugTypeLiteral(id)) {
                cbObjectInner(_, id, 0, null, false);
            } else {
                const mode: GroupMode = if (!_.preservesExpandedObjects()) .Flat
                    else if (n.has(Flag.MULTILINE) && _.hasNewline(n.start, _.node(first).start)) .Expand
                    else .StaysExpanded;
                _.startGroupOf(mode, null);
                cbObjectInner(_, id, 0, null, false);
                _.endGroup();
            }
        }
        _.token("}");
    }

    fn shouldHugTypeLiteral(id: Id): bool {
        const param = _.node(_.node(id).parent);
        if (param.kind != .Param || param.c != NONE || param.has(Flag.REST)) return false;
        const params = _.node(param.parent);
        return params.kind == .Params
            && (_.kind(param.a) != .This || _.isFunctionNode(params.parent))
            && _.shouldHugFnParams(params.parent, false);
    }

    fn property(*_, id: Id) {
        const n = _.node(id);
        if (n.kind == .Spread) { _.token("..."); _.expr(n.a); return; }
        if (n.op == .Ident) {
            _.sourceOf(n.a);
            if (n.b != NONE) { _.space(); _.keyword("="); _.expr(n.b); }
        } else if (n.op == .Colon) {
            _.shortcut(id, cbAssignShortcut);
        } else {
            _.methodPrefix(n); _.key(id); _.groupedMethodParams(n.b); _.functionBody(n.b);
        }
    }

    fn methodPrefix(*_, n: Node) {
        const function = _.node(n.b);
        _.keywordIf(n.op == .Get, "get");
        _.keywordIf(n.op == .Set, "set");
        _.tokenIf(function.has(Flag.ASYNC), "async ");
        _.tokenIf(function.has(Flag.STAR), "*");
    }

    // ───────────────────────────── patterns ─────────────────────────────

    fn pattern(*_, id: Id) {
        const k = _.kind(id);
        if (k == .Ident || k == .This) { _.sourceOf(id); }
        else { _.shortcut(id, cbPatternShortcut); }
    }

    fn patternWithoutShortcut(*_, id: Id) {
        if (!_.isSafeToRecurse()) { _.giveUp(); return; }
        const n = _.node(id);
        switch (n.kind) {
            .ObjectPattern => _.objectPattern(id),
            .ArrayPattern => _.arrayPattern(id),
            .AssignPattern => { _.group(n.a, 0, null, false, cbPatternGroup); _.space(); _.keyword("="); _.expr(n.b); },
            .Rest => { _.token("..."); _.pattern(n.a); },
            else => _.source(n.start, n.end),
        }
    }

    fn bindingProperty(*_, id: Id) {
        const n = _.node(id);
        if (n.kind == .PatternProp && n.op == .Ident) { _.pattern(n.b); }
        else if (n.kind == .PatternProp) { _.shortcut(id, cbAssignShortcut); }
        else if (n.kind == .Rest) { _.pattern(id); }
        else { _.property(id); }
    }

    /// An `ObjectPattern`, or an `Object` that's assigned to.
    fn objectPattern(*_, id: Id) {
        if (!_.isSafeToRecurse()) { _.giveUp(); return; }
        const n = _.node(id);
        const props = _.listOf(n);
        _.token("{");
        if (props.len == 0) { _.token("}"); return; }
        const last = props[props.len - 1];
        const parent = _.node(n.parent);
        const function: Id = if (parent.kind == .Param && _.kind(parent.parent) == .Params && !parent.has(Flag.REST))
            _.node(parent.parent).parent else NONE;
        const is_exempt = switch (parent.kind) {
            .AssignPattern => true,
            .Param => if (parent.has(Flag.REST)) false else (function == NONE || parent.c != NONE || _.node(function).d != NONE),
            else => false,
        };
        let has_pat_val = false;
        if (!is_exempt) {
            for (it of props) {
                const prop = _.node(it);
                const val = _.node(prop.b);
                if (prop.op == .Colon) {
                    const is_pat = switch (val.kind) {
                        .ObjectPattern, .ArrayPattern => true,
                        .Object, .Array => val.has(Flag.TARGET),
                        else => false,
                    };
                    if (is_pat) { has_pat_val = true; break; }
                }
            }
        }
        const should_break = !is_exempt && has_pat_val;
        const is_inline = if (should_break) (function != NONE && _.shouldHugFnParams(function, false))
            else (function != NONE || parent.kind == .Declarator || (parent.kind == .Assign && !parent.has(Flag.TARGET)));
        const lk = _.kind(last);
        const comma: TrailingCommas? = if (lk == .Rest || lk == .Spread) null else .ES5;
        if (is_inline) { cbObjectPatternInner(_, id, 0, comma, false); }
        else { _.groupWith(should_break, null, id, 0, comma, false, cbObjectPatternInner); }
        _.token("}");
    }

    /// An `ArrayPattern`, or an `Array` that's assigned to.
    fn arrayPattern(*_, id: Id) {
        if (!_.isSafeToRecurse()) { _.giveUp(); return; }
        _.token("[");
        if (_.node(id).len > 0) { _.group(id, 0, null, false, cbArrayPatternGroup); }
        _.token("]");
    }

    fn array(*_, id: Id) {
        const elems = _.list(id);
        _.token("[");
        if (elems.len == 0) { _.danglingComments(id); _.token("]"); return; }
        const should_break = _.shouldBreakArray(elems);
        if (_.isFlat()) {
            _.groupWith(should_break, null, id, 0, null, false, cbArrayPatternGroup);
            _.token("]"); return;
        }
        const gid = _.groupId();
        _.groupWith(should_break, gid, id, gid, null, false, cbArrayMainGroup);
        _.token("]");
    }

    fn canConciselyPrintArray(*_, id: Id): bool {
        const elems = _.list(id);
        let are_numbers = elems.len > 0;
        for (it of elems) {
            const n = _.node(it);
            const ok = if (n.kind == .Unary) ((n.op == .Plus || n.op == .Minus) && _.kind(n.a) == .Num) else (n.kind == .Num);
            if (!ok) { are_numbers = false; break; }
        }
        if (are_numbers && _.node(id).has(Flag.COMMENT)) { _.giveUp(); }
        return are_numbers;
    }

    fn filledArrayElements(*_, id: Id, gid: GroupId) {
        const elems = _.list(id);
        const trail: TrailingCommas? = if (_.trailing_commas != .None) _.trailing_commas else null;
        _.startFill();
        let prev_end: u32 = 0;
        let i: usize = 0;
        for (elem of elems) {
            if (i > 0) { _.entry(prev_end, gid, trail, false, cbFillSep); }
            _.entry(elem, gid, trail, i + 1 >= elems.len, cbFillEntry);
            prev_end = _.node(elem).end;
            i += 1;
        }
        _.endFill();
    }

    /// `write_array_node`, and the rest element after it.
    fn arrayElements(*_, id: Id) {
        const n = _.node(id);
        const is_pattern = n.kind == .ArrayPattern;
        const is_target = n.has(Flag.TARGET);
        let has_hole = false;
        for (it of _.listOf(n)) { if (_.kind(it) == .Hole) { has_hole = true; break; } }
        if (has_hole && n.has(Flag.MULTILINE | Flag.COMMENT)) { _.giveUp(); return; }
        const item_cb: ItemCb = if (is_pattern) cbArrayElemPatternItem else cbArrayElemExprItem;
        if (f := _.hooks.items_fn) {
            f(_.hooks.ctx, id, n.start, null, is_target, _, cbArrayElemSep, item_cb, cbArrayElemTrailing);
        }
    }
}
