// Source: bun-v1.5.0 src/format/js/settled/emit/types.rs | Eco: standalone
//! TypeScript type annotations, unions, intersections, mapped types and signatures.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum Semicolons: u8 { Always, AsNeeded }
pub enum LineMode: u8 { SoftOrSpace, Soft, Hard, Empty }
pub enum GroupMode: u8 { Flat, Expand, StaysExpanded }
pub enum TrailingCommas: u8 { None, ES5, All }
pub enum After: u8 { Anything }
pub struct Span { start: u32 = 0, end: u32 = 0 }
pub type GroupId = u32;

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const SpanFn = *const fn (*!?, u32, u32) void; pub const StrFn = *const fn (*!?, []const u8) void;
pub const U32BoolFn = *const fn (*!?, u32) bool; pub const LineModeFn = *const fn (*!?, LineMode) void;
pub const StartGroupFn = *const fn (*!?, GroupMode, GroupId?) void; pub const NodeRefFn = *const fn (*!?, Node) void;
pub const TypeParensFn = *const fn (*!?, Id, Node) bool; pub const CondFn = *const fn (*!?, Id, bool) void;
pub const UnionCommentFn = *const fn (*!?, Node, Id, Id?) void; pub const TokenBeforeFn = *const fn (*!?, []const u8, After) void;
pub const EmptyLineFn = *const fn (*!?, Id, Span?) bool;
pub const NodeCb = *const fn (*TypesEmitter, Id) void; pub const WrapCb = *const fn (*TypesEmitter, Id, bool, bool, bool) void;
pub const SepCb = *const fn (*TypesEmitter, Id, Id, Span?) void; pub const TrailCb = *const fn (*TypesEmitter, Id, bool) void;
pub const WrapFn = *const fn (*!?, *TypesEmitter, Id, bool, bool, bool, WrapCb) void;
pub const SpaceWrapFn = *const fn (*!?, bool, *TypesEmitter, Id, bool, bool, bool, WrapCb) void;
pub const AlignWrapFn = *const fn (*!?, u32, *TypesEmitter, Id, bool, bool, bool, WrapCb) void;
pub const IfBreaksFn = *const fn (*!?, GroupId?, *TypesEmitter, Id, bool, bool, bool, WrapCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *TypesEmitter, NodeCb) void;
pub const ItemsFn = *const fn (*!?, Id, u32, *TypesEmitter, SepCb, NodeCb, TrailCb) void;
pub const CommaNodesFn = *const fn (*!?, Id, TrailingCommas?, *TypesEmitter, NodeCb) void;

pub struct TypesHooks {
    ctx: *!? = null,
    is_safe_to_recurse_fn: BoolFn? = null, give_up_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null, list_of_fn: ListOfFn? = null,
    type_needs_parens_fn: TypeParensFn? = null, should_hug_type_literal_fn: IdBoolFn? = null,
    has_comments_around_items_fn: IdBoolFn? = null, has_empty_line_before_fn: EmptyLineFn? = null,
    has_line_terminator_after_fn: U32BoolFn? = null,
    preserves_expanded_objects_fn: BoolFn? = null, has_bracket_spacing_fn: BoolFn? = null,
    source_fn: SpanFn? = null, source_of_fn: IdFn? = null, string_fn: IdFn? = null,
    token_fn: StrFn? = null, keyword_fn: StrFn? = null, space_fn: VoidFn? = null,
    line_fn: VoidFn? = null, soft_line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null,
    token_if_breaks_fn: StrFn? = null, token_if_fits_fn: StrFn? = null,
    token_if_breaks_before_fn: TokenBeforeFn? = null,
    expr_without_shortcut_fn: IdFn? = null, object_like_fn: IdFn? = null,
    type_arguments_fn: IdFn? = null, signature_fn: IdFn? = null,
    conditional_like_fn: CondFn? = null, type_parameter_fn: IdFn? = null,
    template_like_fn: IdFn? = null, key_fn: IdFn? = null, method_prefix_fn: NodeRefFn? = null,
    comments_after_union_member_fn: UnionCommentFn? = null,
    start_group_of_fn: StartGroupFn? = null, end_group_fn: VoidFn? = null,
    group_fn: WrapFn? = null, indent_fn: WrapFn? = null, align_fn: AlignWrapFn? = null,
    soft_block_indent_fn: WrapFn? = null, soft_block_indent_with_space_fn: SpaceWrapFn? = null,
    if_breaks_fn: IfBreaksFn? = null, shortcut_fn: ShortcutFn? = null,
    items_fn: ItemsFn? = null, comma_separated_nodes_fn: CommaNodesFn? = null,
}

fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }

fn cbBareType(e: *TypesEmitter, id: Id) { e.bareType(id); }
fn cbTyNode(e: *TypesEmitter, id: Id) { e.ty(id); }
fn cbTyWrap(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; e.ty(id); }
fn cbIntersection(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; e.intersectionTypes(id); }
fn cbSignature(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; e.signature(id); }
fn cbFnTypeInner(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) {
    * = a; * = b; * = c;
    const n = e.node(id);
    e.tokenIf(n.has(Flag.ABSTRACT), "abstract ");
    e.keywordIf(n.op == .New, "new");
    e.group(id, false, false, false, cbSignature);
}
fn cbUnionLineBar(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = id; * = a; * = b; * = c; e.line(); e.token("| "); }
fn cbUnionPrintedInner(e: *TypesEmitter, id: Id, should_indent: bool, b: bool, c: bool) {
    * = b; * = c;
    if (should_indent && e.flavor == .Oxfmt) { e.ifBreaks(null, id, false, false, false, cbUnionLineBar); }
    else { e.tokenIfBreaksBefore("| ", .Anything); }
    e.unionMembers(id);
}
fn cbUnionPrinted(e: *TypesEmitter, id: Id, should_indent: bool, b: bool, c: bool) { e.groupIf(e.flavor == .Prettier, id, should_indent, b, c, cbUnionPrintedInner); }
fn cbUnionParensIndent(e: *TypesEmitter, id: Id, should_indent: bool, b: bool, c: bool) { if (e.flavor == .Prettier) e.softLine(); cbUnionPrinted(e, id, should_indent, b, c); }
fn cbUnionTupleOpen(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = id; * = a; * = b; * = c; e.token("("); e.softLine(); }
fn cbUnionTupleIndent(e: *TypesEmitter, id: Id, should_indent: bool, b: bool, c: bool) { e.ifBreaks(null, id, false, false, false, cbUnionTupleOpen); cbUnionPrinted(e, id, should_indent, b, c); }
fn cbUnionContent(e: *TypesEmitter, id: Id, should_indent: bool, needs_parens: bool, is_tuple_elem: bool) {
    if (needs_parens) { e.indent(id, should_indent, needs_parens, is_tuple_elem, cbUnionParensIndent); e.softLine(); }
    else if (is_tuple_elem) { e.indent(id, should_indent, needs_parens, is_tuple_elem, cbUnionTupleIndent); e.softLine(); e.tokenIfBreaks(")"); }
    else { cbUnionPrinted(e, id, should_indent, needs_parens, is_tuple_elem); }
}
fn cbUnionOxfmtIndent(e: *TypesEmitter, id: Id, s: bool, np: bool, t: bool) { e.group(id, s, np, t, cbUnionContent); }
fn cbUnionOxfmtOuter(e: *TypesEmitter, id: Id, s: bool, np: bool, t: bool) { e.indentIf(s && !np, id, s, np, t, cbUnionOxfmtIndent); }
fn cbUnionPrettierIndent(e: *TypesEmitter, id: Id, s: bool, np: bool, t: bool) { e.softLine(); cbUnionPrinted(e, id, s, np, t); }
fn cbUnionPrettierOuter(e: *TypesEmitter, id: Id, s: bool, np: bool, t: bool) { e.indent(id, s, np, t, cbUnionPrettierIndent); }
fn cbInterAmp(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; e.token(" &"); e.line(); e.ty(id); }
fn cbTupleBody(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; if (f := e.hooks.comma_separated_nodes_fn) f(e.hooks.ctx, id, .ES5, e, cbTyNode); }
fn cbTupleOuter(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { e.softBlockIndent(id, a, b, c, cbTupleBody); }
fn cbMappedKeyIndent(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) {
    * = a; * = b; * = c;
    const n = e.node(id); e.sourceOf(n.a); e.token(" in "); e.ty(n.b);
    if (n.c != NONE) { e.token(" as "); e.ty(n.c); }
}
fn cbMappedKeyGroup(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { e.token("["); e.softBlockIndent(id, a, b, c, cbMappedKeyIndent); e.token("]"); }
fn cbMappedBody(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) {
    * = a; * = b; * = c;
    const n = e.node(id);
    e.tokenIf(n.op == .Plus, "+"); e.tokenIf(n.op == .Minus, "-"); e.keywordIf(n.has(Flag.READONLY), "readonly");
    e.group(id, false, false, false, cbMappedKeyGroup);
    e.tokenIf(n.has(Flag.IN), "+"); e.tokenIf(n.has(Flag.OUT), "-"); e.tokenIf(n.has(Flag.OPTIONAL), "?");
    e.typeAnnotation(n.d);
    if (e.semicolons == .Always) e.tokenIfBreaks(";");
}
fn cbIndexSigInner(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { * = a; * = b; * = c; const p = e.node(e.node(id).a); e.sourceOf(p.a); e.typeAnnotation(p.b); }
fn cbIndexSigGroup(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) { e.softBlockIndent(id, a, b, c, cbIndexSigInner); }
fn cbSigSep(e: *TypesEmitter, prev: Id, next: Id, comment: Span?) { * = prev; if (e.hasEmptyLineBefore(next, comment)) { e.lineOf(.Empty); } else { e.line(); } }
fn cbTypeMember(e: *TypesEmitter, member: Id) { e.typeMember(member); }
fn cbSigItem(e: *TypesEmitter, member: Id) { e.shortcut(member, cbTypeMember); }
fn cbSigTrailing(e: *TypesEmitter, member: Id, is_last: bool) {
    * = member;
    if (e.semicolons == .Always) {
        if (is_last) e.tokenIfBreaks(";") else e.token(";");
    } else if (!is_last) {
        e.tokenIfFits(";");
    }
}
fn cbCallSigOuter(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) {
    * = a; * = b; * = c;
    const n = e.node(id);
    e.keywordIf(n.op == .New, "new");
    e.group(n.b, false, false, false, cbSignature);
}
fn cbMethodSig(e: *TypesEmitter, id: Id, a: bool, b: bool, c: bool) {
    * = a; * = b; * = c;
    const n = e.node(id);
    e.methodPrefix(n); e.key(id); e.tokenIf(n.has(Flag.OPTIONAL), "?"); e.signature(n.b);
}

pub struct TypesEmitter {
    flavor: Flavor = .Prettier,
    semicolons: Semicolons = .Always,
    hooks: TypesHooks = TypesHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn isSafeToRecurse(): bool { if (f := _.hooks.is_safe_to_recurse_fn) return f(_.hooks.ctx); return true; }
    fn typeNeedsParens(id: Id, n: Node): bool { if (f := _.hooks.type_needs_parens_fn) return f(_.hooks.ctx, id, n); return false; }
    fn shouldHugTypeLiteral(id: Id): bool { if (f := _.hooks.should_hug_type_literal_fn) return f(_.hooks.ctx, id); return false; }
    fn hasCommentsAroundItems(id: Id): bool { if (f := _.hooks.has_comments_around_items_fn) return f(_.hooks.ctx, id); return false; }
    fn hasEmptyLineBefore(id: Id, c: Span?): bool { if (f := _.hooks.has_empty_line_before_fn) return f(_.hooks.ctx, id, c); return false; }
    fn hasLineTerminatorAfter(pos: u32): bool { if (f := _.hooks.has_line_terminator_after_fn) return f(_.hooks.ctx, pos); return false; }
    fn preservesExpandedObjects(): bool { if (f := _.hooks.preserves_expanded_objects_fn) return f(_.hooks.ctx); return true; }
    fn hasBracketSpacing(): bool { if (f := _.hooks.has_bracket_spacing_fn) return f(_.hooks.ctx); return true; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn source(*_, s: u32, e: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, s, e); }
    fn sourceOf(*_, id: Id) { if (f := _.hooks.source_of_fn) f(_.hooks.ctx, id); }
    fn string(*_, id: Id) { if (f := _.hooks.string_fn) f(_.hooks.ctx, id); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn keywordIf(*_, cond: bool, s: []const u8) { if (cond) _.keyword(s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn softLine(*_) { if (f := _.hooks.soft_line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, m: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, m); }
    fn tokenIfBreaks(*_, s: []const u8) { if (f := _.hooks.token_if_breaks_fn) f(_.hooks.ctx, s); }
    fn tokenIfFits(*_, s: []const u8) { if (f := _.hooks.token_if_fits_fn) f(_.hooks.ctx, s); }
    fn tokenIfBreaksBefore(*_, s: []const u8, after: After) { if (f := _.hooks.token_if_breaks_before_fn) f(_.hooks.ctx, s, after); }
    fn exprWithoutShortcut(*_, id: Id) { if (f := _.hooks.expr_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn objectLike(*_, id: Id) { if (f := _.hooks.object_like_fn) f(_.hooks.ctx, id); }
    fn typeArguments(*_, id: Id) { if (f := _.hooks.type_arguments_fn) f(_.hooks.ctx, id); }
    fn signature(*_, id: Id) { if (f := _.hooks.signature_fn) f(_.hooks.ctx, id); }
    fn conditionalLike(*_, id: Id, is_jsx: bool) { if (f := _.hooks.conditional_like_fn) f(_.hooks.ctx, id, is_jsx); }
    fn typeParameter(*_, id: Id) { if (f := _.hooks.type_parameter_fn) f(_.hooks.ctx, id); }
    fn templateLike(*_, id: Id) { if (f := _.hooks.template_like_fn) f(_.hooks.ctx, id); }
    fn key(*_, id: Id) { if (f := _.hooks.key_fn) f(_.hooks.ctx, id); }
    fn methodPrefix(*_, n: Node) { if (f := _.hooks.method_prefix_fn) f(_.hooks.ctx, n); }
    fn startGroupOf(*_, mode: GroupMode, gid: GroupId?) { if (f := _.hooks.start_group_of_fn) f(_.hooks.ctx, mode, gid); }
    fn endGroup(*_) { if (f := _.hooks.end_group_fn) f(_.hooks.ctx); }

    fn group(*_, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn groupIf(*_, cond: bool, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (cond) { _.group(id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn indent(*_, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn indentIf(*_, cond: bool, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (cond) { _.indent(id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn alignCols(*_, n: u32, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.align_fn) { f(_.hooks.ctx, n, _, id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn softBlockIndent(*_, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn softBlockIndentWithSpace(*_, sp: bool, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.soft_block_indent_with_space_fn) { f(_.hooks.ctx, sp, _, id, a, b, c, cb); } else { cb(_, id, a, b, c); }
    }
    fn ifBreaks(*_, gid: GroupId?, id: Id, a: bool, b: bool, c: bool, cb: WrapCb) {
        if (f := _.hooks.if_breaks_fn) { f(_.hooks.ctx, gid, _, id, a, b, c, cb); }
    }
    fn shortcut(*_, id: Id, cb: NodeCb) {
        if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, cb); } else { cb(_, id); }
    }

    fn typeAnnotation(*_, ty_id: Id) {
        if (ty_id != NONE) { _.keyword(":"); _.ty(ty_id); }
    }

    fn ty(*_, id: Id) {
        const n = _.node(id);
        if (n.kind == .TypeKeyword) { _.source(n.start, n.end); }
        else if (n.kind == .TypeRef && n.b == NONE) { _.entityName(n.a); }
        else { _.compoundType(id); }
    }

    fn entityName(*_, id: Id) {
        const n = _.node(id);
        if (n.kind != .QualifiedName) { _.source(n.start, n.end); return; }
        _.entityName(n.a); _.token("."); _.sourceOf(n.b);
    }

    fn compoundType(*_, id: Id) {
        if (!_.isSafeToRecurse()) { _.giveUp(); return; }
        const n = _.node(id);
        const parens = _.typeNeedsParens(id, n);
        _.tokenIf(parens, "(");
        if (n.kind == .TypeLiteral && _.shouldHugTypeLiteral(id)) { _.objectLike(id); }
        else { _.shortcut(id, cbBareType); }
        _.tokenIf(parens, ")");
    }

    fn bareType(*_, id: Id) {
        const n = _.node(id);
        switch (n.kind) {
            .TypeRef => { _.entityName(n.a); _.typeArguments(n.b); },
            .LiteralType => _.exprWithoutShortcut(n.a),
            .ArrayType => { _.ty(n.a); _.token("[]"); },
            .Union => _.unionType(id, false),
            .Intersection => _.group(id, false, false, false, cbIntersection),
            .TypeLiteral => _.objectLike(id),
            .FnType => _.groupIf(n.op == .New, id, false, false, false, cbFnTypeInner),
            .IndexedAccess => { _.ty(n.a); _.token("["); _.ty(n.b); _.token("]"); },
            .TypeOperator => {
                const kw = switch (n.op) { .Keyof => "keyof", .Readonly => "readonly", else => "unique" };
                _.keyword(kw); _.ty(n.a);
            },
            .TypeQuery => { _.token("typeof "); _.entityName(n.a); _.typeArguments(n.b); },
            .Tuple => _.tupleType(id),
            .Conditional => _.conditionalLike(id, false),
            .Infer => { _.keyword("infer"); _.typeParameter(n.a); },
            .Mapped => _.mappedType(id),
            .TemplateType => _.templateLike(id),
            .Predicate => {
                _.tokenIf(n.has(Flag.ASSERTS), "asserts "); _.sourceOf(n.a);
                if (n.b != NONE) { _.space(); _.keyword("is"); _.ty(n.b); }
            },
            .ImportType => {
                _.tokenIf(n.has(Flag.TYPEOF), "typeof ");
                _.token("import("); _.string(n.a); _.token(")");
                if (n.b != NONE) { _.token("."); _.entityName(n.b); }
                _.typeArguments(n.c);
            },
            .NamedElement => {
                _.tokenIf(n.has(Flag.REST), "..."); _.sourceOf(n.a);
                _.tokenIf(n.has(Flag.OPTIONAL), "?"); _.typeAnnotation(n.b);
            },
            .RestType => { _.token("..."); _.ty(n.a); },
            .OptionalType => { _.ty(n.a); _.token("?"); },
            else => _.giveUp(),
        }
    }

    fn shouldHugUnion(id: Id): bool {
        let objects: u32 = 0;
        for (it of _.list(id)) {
            const n = _.node(it);
            if (n.kind == .TypeLiteral || n.kind == .TypeRef) {
                objects += 1;
                if (!(n.kind == .TypeRef || n.len > 0 || !n.has(Flag.COMMENT))) return false;
            } else if (!(n.kind == .TypeKeyword && (n.op == .Void || n.op == .Null))) {
                return false;
            }
        }
        return objects == 1 && !_.hasCommentsAroundItems(id);
    }

    fn unionMembers(*_, id: Id) {
        const n = _.node(id);
        const types = _.listOf(n);
        let i: usize = 0;
        for (ty_id of types) {
            if (i > 0) { _.line(); _.token("| "); }
            _.alignCols(2, ty_id, false, false, false, cbTyWrap);
            if (n.has(Flag.COMMENT)) {
                const next_id: Id? = if (i + 1 < types.len) types[i + 1] else null;
                if (f := _.hooks.comments_after_union_member_fn) f(_.hooks.ctx, n, ty_id, next_id);
            }
            i += 1;
        }
    }

    fn unionType(*_, id: Id, is_indented_by_parent: bool) {
        const n = _.node(id);
        const types = _.listOf(n);
        if (_.shouldHugUnion(id)) {
            let i: usize = 0;
            for (ty_id of types) { _.tokenIf(i > 0, " | "); _.ty(ty_id); i += 1; }
            return;
        }
        const parent = _.node(n.parent);
        const needs_parens = _.typeNeedsParens(id, n);
        const is_tuple_elem = parent.kind == .Tuple && parent.len > 1;
        const should_indent = switch (parent.kind) {
            .Tuple, .TypeArgs => false,
            .Conditional => _.flavor == .Oxfmt || (parent.c != id && parent.d != id),
            else => !is_indented_by_parent,
        };
        if (_.flavor == .Oxfmt) {
            _.group(id, should_indent, needs_parens, is_tuple_elem, cbUnionOxfmtOuter);
        } else if (needs_parens || is_tuple_elem) {
            _.group(id, should_indent, needs_parens, is_tuple_elem, cbUnionContent);
        } else if (should_indent) {
            _.group(id, should_indent, needs_parens, is_tuple_elem, cbUnionPrettierOuter);
        } else {
            cbUnionPrinted(_, id, should_indent, needs_parens, is_tuple_elem);
        }
    }

    fn intersectionTypes(*_, id: Id) {
        let prev_obj = false;
        let chain_indented = false;
        let i: usize = 0;
        for (ty_id of _.list(id)) {
            const k = _.kind(ty_id);
            const is_obj = k == .TypeLiteral || k == .Mapped;
            if (i == 0) {
                _.ty(ty_id);
            } else if (!prev_obj && !is_obj) {
                _.indent(ty_id, false, false, false, cbInterAmp);
            } else {
                chain_indented = chain_indented || (prev_obj != is_obj && i > 1);
                _.token(" & ");
                _.indentIf(chain_indented, ty_id, false, false, false, cbTyWrap);
            }
            prev_obj = is_obj;
            i += 1;
        }
    }

    fn tupleType(*_, id: Id) {
        _.token("[");
        if (_.node(id).len > 0) { _.group(id, false, false, false, cbTupleOuter); }
        _.token("]");
    }

    fn mappedType(*_, id: Id) {
        const n = _.node(id);
        const mode: GroupMode = if (!_.preservesExpandedObjects()) .Flat
            else if (_.hasLineTerminatorAfter(n.start + 1)) .Expand else .StaysExpanded;
        _.token("{");
        _.startGroupOf(mode, null);
        _.softBlockIndentWithSpace(_.hasBracketSpacing(), id, false, false, false, cbMappedBody);
        _.endGroup();
        _.token("}");
    }

    fn indexSignature(*_, id: Id) {
        const n = _.node(id);
        _.keywordIf(n.has(Flag.STATIC), "static");
        _.keywordIf(n.has(Flag.READONLY), "readonly");
        _.token("[");
        _.group(id, false, false, false, cbIndexSigGroup);
        _.token("]");
        _.typeAnnotation(n.b);
    }

    /// The members of an interface or a type literal.
    fn signatures(*_, owner: Id) {
        if (f := _.hooks.items_fn) {
            f(_.hooks.ctx, owner, _.node(owner).start, _, cbSigSep, cbSigItem, cbSigTrailing);
        }
    }

    fn typeMember(*_, id: Id) {
        const n = _.node(id);
        switch (n.kind) {
            .PropertySignature => {
                _.tokenIf(n.has(Flag.READONLY), "readonly "); _.key(id);
                _.tokenIf(n.has(Flag.OPTIONAL), "?"); _.typeAnnotation(n.b);
            },
            .IndexSignature => _.indexSignature(id),
            .CallSignature => _.groupIf(n.op == .New, id, false, false, false, cbCallSigOuter),
            else => _.group(id, false, false, false, cbMethodSig),
        }
    }
}
