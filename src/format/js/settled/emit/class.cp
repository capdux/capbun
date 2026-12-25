// Source: bun-v1.5.0 src/format/js/settled/emit/class.rs | Eco: standalone
//! Classes, interfaces, enums, type aliases and namespaces.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum Semicolons: u8 { Always, AsNeeded }
pub enum LineMode: u8 { SoftOrSpace, Soft, Hard, Empty }
pub enum TrailingCommas: u8 { None, ES5, All }
pub struct Span { start: u32 = 0, end: u32 = 0 }
pub type GroupId = u32;

/// The layout of what a class or an interface extends and implements.
enum Heritage: u8 {
    Inline,
    /// One type, which can move to the next line.
    Grouped,
    Multiple,
}

pub const VoidFn = *const fn (*!?) void; pub const IdFn = *const fn (*!?, Id) void;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const StrFn = *const fn (*!?, []const u8) void; pub const U32Fn = *const fn (*!?) u32;
pub const U32ToU32Fn = *const fn (*!?, u32) u32; pub const U32BoolFn = *const fn (*!?, u32) bool;
pub const IdBoolFn = *const fn (*!?, Id) bool; pub const EmptyLineFn = *const fn (*!?, Id, Span?) bool;
pub const LineModeFn = *const fn (*!?, LineMode) void; pub const TypeParamsFn = *const fn (*!?, Id, GroupId?) void;
pub const UnionFn = *const fn (*!?, Id, bool) void; pub const NodeRefFn = *const fn (*!?, Node) void;
pub const NodeCb = *const fn (*ClassEmitter, Id) void;
pub const WrapCb = *const fn (*ClassEmitter, Id, Heritage, bool) void;
pub const SepCb = *const fn (*ClassEmitter, Id, Id, Span?) void;
pub const TrailCb = *const fn (*ClassEmitter, Id, bool) void;
pub const WrapFn = *const fn (*!?, *ClassEmitter, Id, Heritage, bool, WrapCb) void;
pub const GroupWithFn = *const fn (*!?, bool, GroupId?, *ClassEmitter, Id, Heritage, bool, WrapCb) void;
pub const IfBreaksFn = *const fn (*!?, GroupId?, *ClassEmitter, Id, Heritage, bool, WrapCb) void;
pub const IndentIfBreaksFn = *const fn (*!?, GroupId, *ClassEmitter, Id, Heritage, bool, WrapCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *ClassEmitter, NodeCb) void;
pub const ItemsFn = *const fn (*!?, Id, u32, *ClassEmitter, SepCb, NodeCb, TrailCb) void;
pub const CommaNodesFn = *const fn (*!?, Id, TrailingCommas?, *ClassEmitter, NodeCb) void;

pub struct ClassHooks {
    ctx: *!? = null, give_up_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null, list_of_fn: ListOfFn? = null,
    params_fn: ListFn? = null, lines_after_fn: U32ToU32Fn? = null, has_line_terminator_after_fn: U32BoolFn? = null,
    has_empty_line_before_fn: EmptyLineFn? = null, should_hug_union_fn: IdBoolFn? = null,
    token_fn: StrFn? = null, keyword_fn: StrFn? = null, space_fn: VoidFn? = null,
    line_fn: VoidFn? = null, hard_line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null,
    semicolon_fn: VoidFn? = null, boundary_fn: VoidFn? = null,
    source_of_fn: IdFn? = null, string_fn: IdFn? = null, expr_fn: IdFn? = null, ty_fn: IdFn? = null,
    type_parameters_fn: TypeParamsFn? = null, type_arguments_fn: IdFn? = null,
    union_type_fn: UnionFn? = null, assignment_like_fn: IdFn? = null,
    member_modifiers_fn: NodeRefFn? = null, method_prefix_fn: NodeRefFn? = null,
    key_fn: IdFn? = null, function_body_fn: IdFn? = null, index_signature_fn: IdFn? = null,
    block_content_fn: IdFn? = null, formal_parameters_fn: IdFn? = null,
    grouped_params_ret_fn: IdFn? = null, signatures_fn: IdFn? = null,
    group_id_fn: U32Fn? = null, indented_line_group_fn: IdFn? = null,
    group_fn: WrapFn? = null, group_with_fn: GroupWithFn? = null, indent_fn: WrapFn? = null,
    block_indent_fn: WrapFn? = null, soft_line_indent_or_space_fn: WrapFn? = null,
    if_breaks_fn: IfBreaksFn? = null, indent_if_group_breaks_fn: IndentIfBreaksFn? = null,
    shortcut_fn: ShortcutFn? = null, items_fn: ItemsFn? = null, comma_separated_nodes_fn: CommaNodesFn? = null,
}

fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }

fn cbHeritageTypes(e: *ClassEmitter, owner: Id, layout: Heritage, flag: bool) { * = layout; * = flag; e.heritageTypesOf(owner); }
fn cbHeritageSoftIndent(e: *ClassEmitter, owner: Id, layout: Heritage, flag: bool) { e.softLineIndentOrSpace(owner, layout, flag, cbHeritageTypes); }
fn cbHeritageClause(e: *ClassEmitter, owner: Id, layout: Heritage, is_extends: bool) { * = layout; e.keyword(if (is_extends) "extends" else "implements"); e.heritageTypesOf(owner); }
fn cbMemberDecorators(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = layout; * = flag; e.decorators(id, e.flavor == .Oxfmt); }
fn cbClassExtends(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = layout; * = flag; const ext = e.node(id); e.keyword("extends"); e.expr(ext.a); e.typeArguments(ext.b); }
fn cbClassHeritage(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = flag;
    const n = e.node(id);
    if (n.c != NONE) {
        if (layout == .Inline) { e.space(); } else { e.line(); }
        e.groupIf(layout != .Inline, n.c, layout, false, cbClassExtends);
    }
    e.heritageClause(false, id, layout);
}
fn cbClassHeadHeritage(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = flag; e.emitClassHead(id); e.indent(id, layout, false, cbClassHeritage); }
fn cbHardLine(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = id; * = layout; * = flag; e.hardLine(); }
fn cbClassBodySep(e: *ClassEmitter, prev: Id, next: Id, comment: Span?) { * = prev; if (e.hasEmptyLineBefore(next, comment)) { e.lineOf(.Empty); } else { e.hardLine(); } }
fn cbClassMember(e: *ClassEmitter, member: Id) { e.classMember(member); }
fn cbClassBodyItem(e: *ClassEmitter, member: Id) { e.shortcut(member, cbClassMember); }
fn cbClassBodyNoop(e: *ClassEmitter, member: Id, is_last: bool) { * = e; * = member; * = is_last; }
fn cbClassBody(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = layout; * = flag; if (f := e.hooks.items_fn) f(e.hooks.ctx, id, e.node(id).start, e, cbClassBodySep, cbClassBodyItem, cbClassBodyNoop); }
fn cbFormalParams(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = layout; * = flag; e.formalParameters(id); }
fn cbMethodParamsOuter(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { e.groupWith(true, null, id, layout, flag, cbFormalParams); }
fn cbInterfaceExtends(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = flag; e.heritageClause(true, id, layout); }
fn cbInterfaceHeader(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = flag; const n = e.node(id); e.sourceOf(n.a); e.typeParameters(n.b, null); e.indentIf(layout != .Inline, id, layout, false, cbInterfaceExtends); }
fn cbInterfaceSignatures(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) { * = layout; * = flag; e.signatures(id); }
fn cbInterfaceOuter(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = flag;
    const n = e.node(id);
    e.tokenIf(n.has(Flag.DECLARE), "declare "); e.keyword("interface");
    e.groupIf(layout != .Inline, id, layout, false, cbInterfaceHeader);
    e.space(); e.token("{");
    if (e.node(n.c).len == 0) { e.blockContent(n.c); } else { e.blockIndent(n.c, layout, false, cbInterfaceSignatures); }
    e.token("}");
}
fn cbTypeAliasLeft(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = layout; * = flag;
    const n = e.node(id);
    e.tokenIf(n.has(Flag.DECLARE), "declare "); e.token("type "); e.sourceOf(n.a); e.typeParameters(n.b, null);
}
fn cbTypeAliasUnion(e: *ClassEmitter, id: Id) { e.unionType(id, true); }
fn cbTypeAliasRightInner(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = layout; * = flag;
    if (e.kind(id) == .Union) { e.shortcut(id, cbTypeAliasUnion); } else { e.ty(id); }
}
fn cbTypeAliasRightGroup(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    e.softLineIndentOrSpace(id, layout, flag, cbTypeAliasRightInner);
}
fn cbTypeAliasTy(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = layout; * = flag; e.ty(id);
}
fn cbTypeAliasOuter(e: *ClassEmitter, id: Id, layout: Heritage, breaks_left: bool) {
    const n = e.node(id); const ty_node = e.node(n.c);
    e.groupIf(!breaks_left, id, layout, false, cbTypeAliasLeft);
    e.space(); e.token("=");
    if (layout == .Multiple) {
        e.group(n.c, layout, false, cbTypeAliasRightGroup);
    } else if (breaks_left) {
        e.space(); e.group(n.c, layout, false, cbTypeAliasTy);
    } else if (e.flavor == .Oxfmt && ty_node.kind == .Union) {
        e.space(); e.ty(n.c);
    } else {
        const gid = e.groupId(); e.indentedLineGroup(gid); e.boundary();
        e.indentIfGroupBreaks(gid, n.c, layout, false, cbTypeAliasTy);
    }
}
fn cbEnumMember(e: *ClassEmitter, member: Id) {
    e.key(member);
    const val = e.node(member).b;
    if (val != NONE) { e.space(); e.keyword("="); e.expr(val); }
}
fn cbEnumBody(e: *ClassEmitter, id: Id, layout: Heritage, flag: bool) {
    * = layout; * = flag;
    if (f := e.hooks.comma_separated_nodes_fn) { f(e.hooks.ctx, id, .ES5, e, cbEnumMember); }
}

pub struct ClassEmitter {
    src: []const u8 = "", flavor: Flavor = .Prettier, semicolons: Semicolons = .Always,
    hooks: ClassHooks = ClassHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id { if (f := _.hooks.list_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn params(id: Id): []const Id { if (f := _.hooks.params_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn slice(start: u32, end: u32): []const u8 {
        const s = start as usize; const e = end as usize;
        return if (s > _.src.len || e > _.src.len || s > e) "" else _.src[s..e];
    }
    fn isBareQualifiedName(ty_id: Id): bool { const n = _.node(ty_id); return n.b == NONE && _.kind(n.a) == .QualifiedName; }
    fn hasEmptyLineBefore(id: Id, comment: Span?): bool { if (f := _.hooks.has_empty_line_before_fn) return f(_.hooks.ctx, id, comment); return false; }
    fn shouldHugUnion(id: Id): bool { if (f := _.hooks.should_hug_union_fn) return f(_.hooks.ctx, id); return false; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn keywordIf(*_, cond: bool, s: []const u8) { if (cond) _.keyword(s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn hardLine(*_) { if (f := _.hooks.hard_line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, m: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, m); }
    fn semicolon(*_) { if (f := _.hooks.semicolon_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn sourceOf(*_, id: Id) { if (f := _.hooks.source_of_fn) f(_.hooks.ctx, id); }
    fn string(*_, id: Id) { if (f := _.hooks.string_fn) f(_.hooks.ctx, id); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn ty(*_, id: Id) { if (f := _.hooks.ty_fn) f(_.hooks.ctx, id); }
    fn typeParameters(*_, id: Id, gid: GroupId?) { if (f := _.hooks.type_parameters_fn) f(_.hooks.ctx, id, gid); }
    fn typeArguments(*_, id: Id) { if (f := _.hooks.type_arguments_fn) f(_.hooks.ctx, id); }
    fn unionType(*_, id: Id, indented: bool) { if (f := _.hooks.union_type_fn) f(_.hooks.ctx, id, indented); }
    fn assignmentLike(*_, id: Id) { if (f := _.hooks.assignment_like_fn) f(_.hooks.ctx, id); }
    fn memberModifiers(*_, n: Node) { if (f := _.hooks.member_modifiers_fn) f(_.hooks.ctx, n); }
    fn methodPrefix(*_, n: Node) { if (f := _.hooks.method_prefix_fn) f(_.hooks.ctx, n); }
    fn key(*_, id: Id) { if (f := _.hooks.key_fn) f(_.hooks.ctx, id); }
    fn functionBody(*_, id: Id) { if (f := _.hooks.function_body_fn) f(_.hooks.ctx, id); }
    fn indexSignature(*_, id: Id) { if (f := _.hooks.index_signature_fn) f(_.hooks.ctx, id); }
    fn blockContent(*_, id: Id) { if (f := _.hooks.block_content_fn) f(_.hooks.ctx, id); }
    fn formalParameters(*_, id: Id) { if (f := _.hooks.formal_parameters_fn) f(_.hooks.ctx, id); }
    fn groupedParamsAndReturnType(*_, id: Id) { if (f := _.hooks.grouped_params_ret_fn) f(_.hooks.ctx, id); }
    fn signatures(*_, id: Id) { if (f := _.hooks.signatures_fn) f(_.hooks.ctx, id); }
    fn groupId(*_): GroupId { if (f := _.hooks.group_id_fn) return f(_.hooks.ctx); return 0; }
    fn indentedLineGroup(*_, gid: GroupId) { if (f := _.hooks.indented_line_group_fn) f(_.hooks.ctx, gid); }

    fn group(*_, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn groupIf(*_, cond: bool, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (cond) { _.group(id, l, b, cb); } else { cb(_, id, l, b); } }
    fn groupWith(*_, expand: bool, gid: GroupId?, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, expand, gid, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn indent(*_, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn indentIf(*_, cond: bool, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (cond) { _.indent(id, l, b, cb); } else { cb(_, id, l, b); } }
    fn blockIndent(*_, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.block_indent_fn) { f(_.hooks.ctx, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn softLineIndentOrSpace(*_, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.soft_line_indent_or_space_fn) { f(_.hooks.ctx, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn ifBreaks(*_, gid: GroupId?, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.if_breaks_fn) { f(_.hooks.ctx, gid, _, id, l, b, cb); } }
    fn indentIfGroupBreaks(*_, gid: GroupId, id: Id, l: Heritage, b: bool, cb: WrapCb) { if (f := _.hooks.indent_if_group_breaks_fn) { f(_.hooks.ctx, gid, _, id, l, b, cb); } else { cb(_, id, l, b); } }
    fn shortcut(*_, id: Id, cb: NodeCb) { if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, cb); } else { cb(_, id); } }

    fn heritageTypesOf(*_, owner: Id) {
        let i: usize = 0;
        for (ty_id of _.listOf(_.node(owner))) {
            if (i > 0) { _.token(","); _.line(); }
            if (_.kind(_.node(_.node(ty_id).a).a) == .QualifiedName) { _.giveUp(); return; }
            _.ty(ty_id);
            i += 1;
        }
    }

    /// `implements A, B` of a class, `extends A, B` of an interface
    fn heritageClause(*_, is_extends: bool, owner: Id, layout: Heritage) {
        if (_.listOf(_.node(owner)).len == 0) return;
        const kw = if (is_extends) "extends" else "implements";
        switch (layout) {
            .Inline => { _.space(); _.keyword(kw); _.heritageTypesOf(owner); },
            .Grouped => { _.line(); _.group(owner, layout, is_extends, cbHeritageClause); },
            .Multiple => { _.line(); _.token(kw); _.group(owner, layout, is_extends, cbHeritageSoftIndent); },
        }
    }

    /// With a line after each of them.
    fn decorators(*_, id: Id, keeps_empty_lines: bool) {
        let i: usize = 0;
        for (elem of _.list(id)) {
            const st = _.node(elem).start;
            const raw = _.slice(0, if (st > 0) st - 1 else 0);
            let trimmed_len = raw.len;
            while (trimmed_len > 0 && std.ascii.isWhitespace(raw[trimmed_len - 1])) { trimmed_len -= 1; }
            let lines_after: u32 = 0;
            if (f := _.hooks.lines_after_fn) { lines_after = f(_.hooks.ctx, trimmed_len as u32); }
            if (i > 0 && keeps_empty_lines && lines_after > 1) { _.lineOf(.Empty); }
            _.token("@"); _.expr(elem); _.line();
            i += 1;
        }
    }

    fn isLineBreakAfterDecorator(id: Id): bool {
        for (it of _.list(id)) {
            if (f := _.hooks.has_line_terminator_after_fn) { if (f(_.hooks.ctx, _.node(it).end)) return true; }
        }
        return false;
    }

    fn memberDecorators(*_, member: Node) {
        if (member.d != NONE) {
            _.groupWith(_.isLineBreakAfterDecorator(member.d), null, member.d, .Inline, false, cbMemberDecorators);
        }
    }

    fn emitClassHead(*_, id: Id) {
        const n = _.node(id);
        if (n.a != NONE) { _.space(); _.sourceOf(n.a); }
        _.typeParameters(n.b, null);
    }

    fn emitClass(*_, id: Id) {
        const n = _.node(id);
        const ext = _.node(n.c);
        if (n.c != NONE && _.node(n.parent).kind == .Assign) { _.giveUp(); return; }
        const impls_len = _.listOf(n).len;
        const first_impl: Id = if (impls_len == 1) _.listOf(n)[0] else NONE;
        _.keywordIf(n.has(Flag.DECLARE), "declare");
        _.keywordIf(n.has(Flag.ABSTRACT), "abstract");
        _.token("class");
        const ext_count: usize = if (n.c != NONE) 1 else 0;
        const layout: Heritage = if (ext_count + impls_len > 1) .Multiple
            else if (n.c == NONE && impls_len == 1 && _.isBareQualifiedName(first_impl)) .Grouped
            else if (n.c == NONE) .Inline
            else if (ext.b == NONE && (_.kind(ext.a) == .Dot || _.kind(ext.a) == .Index)) .Grouped
            else .Inline;
        if (layout != .Inline) {
            const gid = _.groupId();
            _.groupWith(false, gid, id, layout, false, cbClassHeadHeritage);
            if (_.node(n.d).len > 0) { _.ifBreaks(gid, NONE, layout, false, cbHardLine); }
        } else {
            _.emitClassHead(id);
            cbClassHeritage(_, id, layout, false);
        }
        _.space(); _.classBody(n.d);
    }

    fn classBody(*_, id: Id) {
        _.token("{");
        if (_.node(id).len == 0) { _.blockContent(id); } else { _.blockIndent(id, .Inline, false, cbClassBody); }
        _.token("}");
    }

    fn classMember(*_, id: Id) {
        const n = _.node(id);
        switch (n.kind) {
            .Field => {
                _.assignmentLike(id);
                if (_.semicolons == .AsNeeded && _.fieldMayNeedSemicolon(n)) { _.giveUp(); }
                _.semicolon();
            },
            .Method => {
                _.memberDecorators(n); _.memberModifiers(n); _.methodPrefix(n);
                _.key(id); _.tokenIf(n.has(Flag.OPTIONAL), "?");
                _.groupedParametersWithReturnTypeForMethod(n.b);
                if (_.node(n.b).d == NONE) { _.semicolon(); } else { _.functionBody(n.b); }
            },
            .StaticBlock => { _.keyword("static"); _.token("{"); _.blockContent(n.a); _.token("}"); },
            else => { _.indexSignature(id); _.semicolon(); },
        }
    }

    fn fieldMayNeedSemicolon(field: Node): bool {
        const members = _.list(field.parent);
        let lo: usize = 0; let hi: usize = members.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.node(members[mid]).start <= field.start) { lo = mid + 1; } else { hi = mid; }
        }
        const next = _.node(if (lo < members.len) members[lo] else NONE);
        const fop = _.node(field.a).op; const nop = _.node(next.a).op;
        return fop == .Static || fop == .Get || fop == .Set || next.kind == .IndexSignature
            || next.has(Flag.COMPUTED) || nop == .In || nop == .Instanceof
            || (next.kind == .Method && _.node(next.b).has(Flag.STAR));
    }

    fn groupedParametersWithReturnTypeForMethod(*_, function: Id) {
        _.typeParameters(_.node(function).b, null);
        const ps = _.params(function);
        const modifiers = Flag.ACCESSIBILITY | Flag.OVERRIDE | Flag.READONLY;
        let has_mod = false;
        if (ps.len > 1) { for (it of ps) { if (_.node(it).has(modifiers)) { has_mod = true; break; } } }
        if (has_mod) { _.group(function, .Inline, false, cbMethodParamsOuter); }
        else { _.groupedParamsAndReturnType(function); }
    }

    fn interfaceDeclaration(*_, id: Id) {
        const ext = _.listOf(_.node(id));
        const layout: Heritage = if (ext.len == 1 && _.isBareQualifiedName(ext[0])) .Grouped
            else if (ext.len <= 1) .Inline else .Multiple;
        _.group(id, layout, false, cbInterfaceOuter);
    }

    fn isGenericTypeNode(id: Id): bool {
        const n = _.node(id);
        return n.b != NONE && (n.kind == .TypeRef || (n.kind == .FnType && n.op != .New));
    }

    fn typeAliasDeclaration(*_, id: Id) {
        const n = _.node(id); const ty_node = _.node(n.c);
        const breaks_after = switch (ty_node.kind) {
            .Union => _.flavor == .Prettier && !_.shouldHugUnion(n.c),
            .Conditional => _.isGenericTypeNode(ty_node.a) || _.isGenericTypeNode(ty_node.b),
            else => false,
        };
        const ps = _.list(n.b);
        let has_bound = false;
        if (!breaks_after && ps.len > 1) {
            for (it of ps) { const p = _.node(it); if (p.b != NONE || p.c != NONE) { has_bound = true; break; } }
        }
        _.group(id, if (breaks_after) .Multiple else .Inline, has_bound, cbTypeAliasOuter);
        _.semicolon();
    }

    fn enumDeclaration(*_, id: Id) {
        const n = _.node(id);
        if (n.len == 0) { _.giveUp(); return; }
        _.tokenIf(n.has(Flag.DECLARE), "declare "); _.tokenIf(n.has(Flag.CONST), "const ");
        _.keyword("enum"); _.sourceOf(n.a); _.space(); _.token("{");
        _.blockIndent(id, .Inline, false, cbEnumBody);
        _.token("}");
    }

    fn moduleDeclaration(*_, id: Id) {
        const n = _.node(id);
        _.tokenIf(n.has(Flag.DECLARE), "declare ");
        switch (n.op) {
            .Global => _.token("global"),
            .Module => { _.keyword("module"); _.string(n.a); },
            else => { _.keyword("namespace"); _.sourceOf(n.a); },
        }
        _.space(); _.token("{"); _.blockContent(n.b); _.token("}");
    }
}
