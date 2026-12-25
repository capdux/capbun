// Source: bun-v1.5.0 src/format/js/settled/emit/member_chain.rs | Eco: standalone
//! Member expression and call chain formatting for the settled JS formatter.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum FlatState: u8 { Off, On, Following }
pub enum Watched: u8 { Flat }
pub enum Fallback: u8 { MostExpanded }
pub type GroupId = u32;
pub struct InternedRef { handle: u32 = 0, will_break: bool = false }
pub struct VariantRef { handle: u32 = 0 }

/// Owned result of collecting member chain links (RAII via `tree.OwnedList<Id>`).
pub struct ChainMembers {
    members: tree.OwnedList<Id>,
    has_inner_call: bool = false,

    ~init() { _.members.~init(); }
}

pub struct ChainWork {
    members: []const Id, ends: []const usize, formatted: []const InternedRef?,
    begin: usize = 0, to: usize = 0, must_break: bool = false, last_group_breaks: bool = false,
    before_last: u32 = 0, first_line: u32? = null,
}

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool; pub const U32Fn = *const fn (*!?) u32;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const NodeRefFn = *const fn (*!?, Node) void;
pub const KindFn = *const fn (*!?, Id) K; pub const ListFn = *const fn (*!?, Id) []const Id;
pub const ListOfFn = *const fn (*!?, Node) []const Id; pub const StrFn = *const fn (*!?, []const u8) void;
pub const ElemFn = *const fn (*!?, InternedRef?) void; pub const BestFitFn = *const fn (*!?, []const VariantRef, Fallback) void;
pub const MustNotFitFn = *const fn (*!?, u32, u32?) void; pub const WorkCb = *const fn (*MemberChainEmitter, *ChainWork) void;
pub const IdWrapCb = *const fn (*MemberChainEmitter, Id) void; pub const IdWrapFn = *const fn (*!?, *MemberChainEmitter, Id, IdWrapCb) void;
pub const WorkWrapFn = *const fn (*!?, *MemberChainEmitter, *ChainWork, WorkCb) void;
pub const WorkGroupWithFn = *const fn (*!?, bool, GroupId?, *MemberChainEmitter, *ChainWork, WorkCb) void;
pub const WorkInternFn = *const fn (*!?, *MemberChainEmitter, *ChainWork, WorkCb) InternedRef?;
pub const WorkVariantFn = *const fn (*!?, *MemberChainEmitter, *ChainWork, WorkCb) VariantRef;
pub const FindFirstLineFn = *const fn (*!?, Watched, *MemberChainEmitter, *ChainWork, WorkCb) u32?;

pub struct MemberChainHooks {
    ctx: *!? = null,
    give_up_fn: VoidFn? = null, not_flat_fn: VoidFn? = null, force_break_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_of_fn: ListOfFn? = null, args_fn: ListFn? = null,
    is_member_expr_fn: IdBoolFn? = null, is_call_expr_fn: IdBoolFn? = null,
    is_chain_root_fn: IdBoolFn? = null, needs_parens_fn: IdBoolFn? = null,
    is_long_curried_call_fn: IdBoolFn? = null,
    token_fn: StrFn? = null, boundary_fn: VoidFn? = null, hard_line_fn: VoidFn? = null,
    soft_line_fn: VoidFn? = null, may_break_fn: VoidFn? = null, expand_parent_fn: VoidFn? = null,
    expr_fn: IdFn? = null, lookup_fn: NodeRefFn? = null, type_arguments_fn: IdFn? = null,
    arguments_fn: IdFn? = null, element_fn: ElemFn? = null, best_fitting_fn: BestFitFn? = null,
    position_fn: U32Fn? = null, is_in_flat_variant_fn: BoolFn? = null, forced_breaks_fn: U32Fn? = null,
    start_expanded_variant_fn: VoidFn? = null, start_flat_variant_fn: VoidFn? = null,
    must_fit_fn: VoidFn? = null, must_not_fit_fn: MustNotFitFn? = null,
    make_group_flat_fn: VoidFn? = null, end_group_fn: VoidFn? = null,
    id_group_fn: IdWrapFn? = null, id_soft_block_indent_fn: IdWrapFn? = null,
    group_fn: WorkWrapFn? = null, group_with_fn: WorkGroupWithFn? = null, indent_fn: WorkWrapFn? = null,
    member_chain_label_fn: WorkWrapFn? = null, intern_fn: WorkInternFn? = null,
    variant_fn: WorkVariantFn? = null, find_first_line_fn: FindFirstLineFn? = null,
}

fn emptyIds(): []const Id { let empty: [0]Id = undefined; return empty[0..0]; }
fn emptyUsize(): []const usize { let empty: [0]usize = undefined; return empty[0..0]; }
fn emptyRefs(): []const InternedRef? { let empty: [0]InternedRef? = undefined; return empty[0..0]; }

pub fn isFactory(name: []const u8): bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (first == '_' || first == '$') {
        for (b of name[1..]) { if (b != '_' && b != '$') return false; }
        return true;
    }
    return first >= 'A' && first <= 'Z';
}

fn countByte(s: []const u8, needle: u8): usize {
    let n: usize = 0;
    for (b of s) { if (b == needle) n += 1; }
    return n;
}

fn regexPatternWidth(pattern: []const u8, flavor: Flavor): usize {
    if (flavor == .Oxfmt) return pattern.len;
    let w: usize = 0;
    for (b of pattern) { if ((b & 0xC0) != 0x80) w += 1; }
    return w;
}

fn cbComputedExpr(e: *MemberChainEmitter, id: Id) { e.expr(id); }
fn cbComputedMember(e: *MemberChainEmitter, id: Id) {
    const n = e.node(id);
    const is_num = e.kind(n.b) == .Num;
    e.tokenIf(n.has(Flag.OPTIONAL), "?.");
    e.token("[");
    if (is_num) { e.expr(n.b); } else { e.idSoftBlockIndent(n.b, cbComputedExpr); }
    e.token("]");
}
fn cbChainSlice(e: *MemberChainEmitter, w: *ChainWork) { e.chainLinks(w.members, w.begin, w.to); }
fn cbFlatChain(e: *MemberChainEmitter, w: *ChainWork) { e.chainLinks(w.members, 0, w.to); e.mayBreak(); e.chainLinks(w.members, w.to, w.members.len); }
fn cbExpandedTail(e: *MemberChainEmitter, w: *ChainWork) {
    let i: usize = 1; while (i < w.formatted.len) : (i += 1) { e.hardLine(); e.element(w.formatted[i]); }
}
fn cbExpanded(e: *MemberChainEmitter, w: *ChainWork) { if (w.formatted.len > 0) e.element(w.formatted[0]); e.indentWork(w, cbExpandedTail); }
fn cbOneLine(e: *MemberChainEmitter, w: *ChainWork) { for (it of w.formatted) { e.element(it); } }
fn cbChainLabel(e: *MemberChainEmitter, w: *ChainWork) {
    if (w.must_break) { e.groupWork(w, cbExpanded); return; }
    if (w.last_group_breaks) e.expandParent();
    const one_line = e.variantWork(w, cbOneLine); const expanded = e.variantWork(w, cbExpanded);
    const variants: [2]VariantRef = [ one_line, expanded ];
    e.bestFitting(variants[0..2], .MostExpanded);
}
fn cbFollowExpanded(e: *MemberChainEmitter, w: *ChainWork) {
    let i: usize = 0;
    while (i + 1 < w.ends.len) : (i += 1) {
        e.softLine(); w.before_last = e.forcedBreaks(); w.begin = w.ends[i]; w.to = w.ends[i + 1];
        w.first_line = e.findFirstLine(.Flat, w, cbChainSlice);
    }
}
fn cbFollowSingleLine(e: *MemberChainEmitter, w: *ChainWork) {
    e.makeGroupFlat(); e.chainLinks(w.members, 0, w.to); e.mayBreak(); e.chainLinks(w.members, w.to, w.members.len);
}

pub struct MemberChainEmitter {
    src: []const u8 = "", flavor: Flavor = .Prettier, flat: FlatState = .Off,
    flat_matches: bool = true, indent_width: u32 = 2, hooks: MemberChainHooks = MemberChainHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn listOf(n: Node): []const Id { if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, n); return emptyIds(); }
    fn args(id: Id): []const Id { if (f := _.hooks.args_fn) return f(_.hooks.ctx, id); return emptyIds(); }
    fn slice(s: u32, e: u32): []const u8 { const a = s as usize; const b = e as usize; return if (a > _.src.len || b > _.src.len || a > b) "" else _.src[a..b]; }
    fn textOf(id: Id): []const u8 { const n = _.node(id); return _.slice(n.start, n.end); }
    fn isFlat(): bool { return _.flat != .Off; }
    fn isMemberExpr(id: Id): bool { if (f := _.hooks.is_member_expr_fn) return f(_.hooks.ctx, id); return false; }
    fn isCallExpr(id: Id): bool { if (f := _.hooks.is_call_expr_fn) return f(_.hooks.ctx, id); return false; }
    fn isChainRoot(id: Id): bool { if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id); return false; }
    fn needsParens(id: Id): bool { if (f := _.hooks.needs_parens_fn) return f(_.hooks.ctx, id); return false; }
    fn isLongCurriedCall(id: Id): bool { if (f := _.hooks.is_long_curried_call_fn) return f(_.hooks.ctx, id); return false; }
    fn position(): u32 { if (f := _.hooks.position_fn) return f(_.hooks.ctx); return 0; }
    fn isInFlatVariant(): bool { if (f := _.hooks.is_in_flat_variant_fn) return f(_.hooks.ctx); return false; }
    fn forcedBreaks(): u32 { if (f := _.hooks.forced_breaks_fn) return f(_.hooks.ctx); return 0; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn notFlat(*_) { if (f := _.hooks.not_flat_fn) f(_.hooks.ctx); }
    fn forceBreak(*_) { if (f := _.hooks.force_break_fn) f(_.hooks.ctx); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn hardLine(*_) { if (f := _.hooks.hard_line_fn) f(_.hooks.ctx); }
    fn softLine(*_) { if (f := _.hooks.soft_line_fn) f(_.hooks.ctx); }
    fn mayBreak(*_) { if (f := _.hooks.may_break_fn) f(_.hooks.ctx); }
    fn expandParent(*_) { if (f := _.hooks.expand_parent_fn) f(_.hooks.ctx); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn lookup(*_, n: Node) { if (f := _.hooks.lookup_fn) f(_.hooks.ctx, n); }
    fn typeArguments(*_, id: Id) { if (f := _.hooks.type_arguments_fn) f(_.hooks.ctx, id); }
    fn arguments(*_, id: Id) { if (f := _.hooks.arguments_fn) f(_.hooks.ctx, id); }
    fn element(*_, r: InternedRef?) { if (f := _.hooks.element_fn) f(_.hooks.ctx, r); }
    fn bestFitting(*_, vs: []const VariantRef, fb: Fallback) { if (f := _.hooks.best_fitting_fn) f(_.hooks.ctx, vs, fb); }
    fn startExpandedVariant(*_) { if (f := _.hooks.start_expanded_variant_fn) f(_.hooks.ctx); }
    fn startFlatVariant(*_) { if (f := _.hooks.start_flat_variant_fn) f(_.hooks.ctx); }
    fn mustFit(*_) { if (f := _.hooks.must_fit_fn) f(_.hooks.ctx); }
    fn mustNotFit(*_, start: u32, fl: u32?) { if (f := _.hooks.must_not_fit_fn) f(_.hooks.ctx, start, fl); }
    fn makeGroupFlat(*_) { if (f := _.hooks.make_group_flat_fn) f(_.hooks.ctx); }
    fn endGroup(*_) { if (f := _.hooks.end_group_fn) f(_.hooks.ctx); }

    fn idGroupIf(*_, cond: bool, id: Id, cb: IdWrapCb) { if (!cond) { cb(_, id); return; } if (f := _.hooks.id_group_fn) { f(_.hooks.ctx, _, id, cb); } else { cb(_, id); } }
    fn idSoftBlockIndent(*_, id: Id, cb: IdWrapCb) { if (f := _.hooks.id_soft_block_indent_fn) { f(_.hooks.ctx, _, id, cb); } else { cb(_, id); } }
    fn groupWork(*_, w: *ChainWork, cb: WorkCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, w, cb); } else { cb(_, w); } }
    fn groupWorkIf(*_, cond: bool, w: *ChainWork, cb: WorkCb) { if (cond) { _.groupWork(w, cb); } else { cb(_, w); } }
    fn groupWithWork(*_, expand: bool, gid: GroupId?, w: *ChainWork, cb: WorkCb) { if (f := _.hooks.group_with_fn) { f(_.hooks.ctx, expand, gid, _, w, cb); } else { cb(_, w); } }
    fn indentWork(*_, w: *ChainWork, cb: WorkCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, w, cb); } else { cb(_, w); } }
    fn memberChainLabel(*_, w: *ChainWork, cb: WorkCb) { if (f := _.hooks.member_chain_label_fn) { f(_.hooks.ctx, _, w, cb); } else { cb(_, w); } }
    fn internWork(*_, w: *ChainWork, cb: WorkCb): InternedRef? { if (f := _.hooks.intern_fn) return f(_.hooks.ctx, _, w, cb); return null; }
    fn variantWork(*_, w: *ChainWork, cb: WorkCb): VariantRef { if (f := _.hooks.variant_fn) return f(_.hooks.ctx, _, w, cb); return VariantRef{}; }
    fn findFirstLine(*_, wat: Watched, w: *ChainWork, cb: WorkCb): u32? { if (f := _.hooks.find_first_line_fn) return f(_.hooks.ctx, wat, _, w, cb); return null; }

    fn startsChain(member: Node): bool { return _.flavor == .Oxfmt && member.kind == .Dot && _.kind(member.b) == .PrivateName; }

    /// Also returns true if there's another call among the links.
    fn chainMembers(root: Id): ChainMembers {
        let members = tree.OwnedList<Id>.init(); members.push(root);
        let current = _.node(root).a; let has_inner_call = false;
        while (true) {
            members.push(current);
            const n = _.node(current);
            const continues = switch (n.kind) {
                .Call => (_.isMemberExpr(n.a) && !_.startsChain(_.node(n.a))) || _.isCallExpr(n.a),
                .Dot => !_.startsChain(n), .Index, .NonNull => true, else => false,
            };
            if (!continues || (_.isChainRoot(current) && _.needsParens(current))) break;
            if (n.kind == .Call) has_inner_call = true;
            current = n.a;
        }
        let s = members.sliceMut();
        let lo: usize = 0; let hi: usize = s.len;
        while (lo + 1 < hi) { hi -= 1; const tmp = s[lo]; s[lo] = s[hi]; s[hi] = tmp; lo += 1; }
        return ChainMembers{ members: move members, has_inner_call: has_inner_call };
    }

    fn isComputedArrayMemberAccess(id: Id): bool { const n = _.node(id); return n.kind == .Index && _.kind(n.b) == .Num; }

    fn chainGroups(root: Id, members: []const Id): tree.OwnedList<usize> {
        let head_end: usize = 1;
        while (head_end < members.len) : (head_end += 1) {
            const it = members[head_end]; const k = _.kind(it);
            if (!(k == .Call || k == .NonNull || _.isComputedArrayMemberAccess(it))) break;
        }
        if (members.len == 0 || !_.isCallExpr(members[0])) {
            let idx = head_end; let found = false;
            while (idx < members.len) : (idx += 1) { const k = _.kind(members[idx]); if (k != .Dot && k != .Index) { found = true; break; } }
            const rel = idx - head_end;
            head_end += if (found) (if (rel > 0) rel - 1 else 0) else (members.len - head_end);
        }
        let ends = tree.OwnedList<usize>.init(); ends.push(head_end);
        let has_seen_call = false; let index = head_end;
        while (index < members.len) : (index += 1) {
            const member = members[index]; const k = _.kind(member);
            if (k == .Call) { has_seen_call = true; }
            else if (has_seen_call && (k == .Dot || k == .Index) && !_.isComputedArrayMemberAccess(member)) { ends.push(index); has_seen_call = false; }
        }
        if (head_end < members.len) {
            ends.push(members.len);
            if (_.shouldMergeTailWithHead(root, members, head_end)) {
                let es = ends.sliceMut();
                let j: usize = 1; while (j < es.len) : (j += 1) { es[j - 1] = es[j]; }
                ends.truncate(es.len - 1);
            }
        }
        return move ends;
    }

    fn shouldMergeTailWithHead(root: Id, members: []const Id, head_end: usize): bool {
        const at_head: Id = if (head_end < members.len) members[head_end] else NONE;
        const at_prev: Id = if (head_end > 0 && head_end - 1 < members.len) members[head_end - 1] else NONE;
        const has_computed = _.kind(at_head) == .Index;
        const last = _.node(at_prev);
        if (head_end == 1) {
            const name = _.textOf(if (members.len > 0) members[0] else NONE);
            if (last.kind == .Ident) {
                return has_computed || isFactory(name) || (name.len <= (_.indent_width as usize) && _.kind(_.node(root).parent) == .ExprStmt);
            }
            return last.kind == .This;
        }
        const has_name = _.kind(last.b) == .Ident && (last.kind == .Dot || (last.kind == .Index && _.flavor == .Prettier));
        return has_name && (has_computed || isFactory(_.textOf(last.b)));
    }

    fn isMemberCallChain(call: Id): bool {
        const res = _.chainMembers(call);
        if (!res.has_inner_call) return false;
        return _.chainGroups(call, res.members.slice()).len() > 2;
    }

    fn computedMember(*_, id: Id) { _.idGroupIf(_.kind(_.node(id).b) != .Num, id, cbComputedMember); }

    fn chainLinks(*_, members: []const Id, begin: usize, to: usize) {
        let index = begin;
        while (index < to && index < members.len) : (index += 1) {
            const member = members[index];
            if (index == 0) { _.expr(member); continue; }
            const n = _.node(member);
            switch (n.kind) {
                .Dot => _.lookup(n),
                .NonNull => _.token("!"),
                .Index => { if (_.flavor == .Oxfmt) _.boundary(); _.computedMember(member); },
                else => { _.tokenIf(n.has(Flag.OPTIONAL), "?."); _.typeArguments(n.b); _.arguments(member); },
            }
        }
    }

    fn hasEmptyLineBetweenLinks(members: []const Id): bool {
        let i: usize = 0;
        while (i + 1 < members.len) : (i += 1) {
            const end = _.node(members[i]).end;
            const next = _.node(members[i + 1]);
            const after: u32 = switch (next.kind) {
                .Dot, .Index => _.node(next.b).start,
                .Call => if (next.b != NONE) _.node(next.b).start else _.node(next.c).start,
                else => next.end,
            };
            if (after > end + 2 && countByte(_.slice(end, after), '\n') > 1) return true;
        }
        return false;
    }

    fn hasManyCallsWithComplexArguments(members: []const Id): bool {
        let call_count: usize = 0;
        let has_complex = false;
        let i: usize = 0;
        for (it of members) {
            const is_call = if (i == 0) _.isCallExpr(it) else (_.kind(it) == .Call);
            if (is_call) {
                call_count += 1;
                if (!has_complex) {
                    for (arg of _.args(it)) { if (!_.isSimpleArgument(arg, 0)) { has_complex = true; break; } }
                }
            }
            i += 1;
        }
        return call_count > 2 && has_complex;
    }

    fn memberChain(*_, root: Id) {
        const res = _.chainMembers(root);
        const members = res.members.slice();
        if (!_.isFlat() && _.hasEmptyLineBetweenLinks(members)) { _.giveUp(); return; }
        let ends_list = if (res.has_inner_call) _.chainGroups(root, members) else tree.OwnedList<usize>.init();
        const ends = ends_list.slice();
        if (ends.len <= 2) {
            let work = ChainWork{ members: members, ends: ends, formatted: emptyRefs(), begin: 0, to: members.len };
            _.groupWorkIf(!_.isLongCurriedCall(root), *work, cbChainSlice);
            return;
        }
        const must_break_init = _.hasManyCallsWithComplexArguments(members);
        const head_end: usize = if (ends.len > 0) ends[0] else 0;
        if (_.isFlat()) {
            let work = ChainWork{ members: members, ends: ends, formatted: emptyRefs(), begin: 0, to: head_end };
            _.groupWithWork(must_break_init, null, *work, cbFlatChain);
            return;
        }
        let has_fn_arg = false;
        for (it of members) {
            if (it != root && _.kind(it) == .Call && (members[0] != it || _.isCallExpr(it))) {
                for (arg of _.args(it)) {
                    const ak = _.kind(arg);
                    if (ak == .Fn || ak == .Arrow) { has_fn_arg = true; break; }
                }
                if (has_fn_arg) break;
            }
        }
        if (_.flat == .On) { _.followMemberChain(members, ends, must_break_init, has_fn_arg); return; }
        let formatted = tree.OwnedList<InternedRef?>.init();
        let start: usize = 0;
        for (end of ends) {
            let w = ChainWork{ members: members, ends: ends, formatted: emptyRefs(), begin: start, to: end };
            formatted.push(_.internWork(*w, cbChainSlice));
            start = end;
        }
        const fslice = formatted.slice();
        if (fslice.len == 0) return;
        const last_opt = fslice[fslice.len - 1];
        const last_breaks = if (r := last_opt) r.will_break else false;
        let others_break = false;
        let idx: usize = 0;
        while (idx + 1 < fslice.len) : (idx += 1) {
            if (r := fslice[idx]) { if (r.will_break) { others_break = true; break; } }
        }
        const must_break = must_break_init || others_break || (last_breaks && has_fn_arg);
        let label_work = ChainWork{
            members: members, ends: ends, formatted: fslice,
            must_break: must_break, last_group_breaks: last_breaks,
        };
        _.memberChainLabel(*label_work, cbChainLabel);
    }

    fn followMemberChain(*_, members: []const Id, ends: []const usize, must_break: bool, has_fn_arg: bool) {
        if (ends.len < 2) { _.notFlat(); return; }
        const head_end = ends[0]; const last_start = ends[ends.len - 2];
        const head = _.node(if (head_end > 0 && head_end - 1 < members.len) members[head_end - 1] else NONE);
        const root = _.node(if (members.len > 0) members[members.len - 1] else NONE);
        const after_head = head.end + (if (head_end == 1 && head.has(Flag.PARENS)) @as(u32, 1) else @as(u32, 0));
        const start = _.position(); const is_in_flat = _.isInFlatVariant(); const before = _.forcedBreaks();
        const ah = after_head as usize;
        if (ah < _.src.len && _.src[ah] == '\n') {
            _.startExpandedVariant(); _.chainLinks(members, 0, head_end);
            let w = ChainWork{ members: members, ends: ends, formatted: emptyRefs(), before_last: before };
            _.indentWork(*w, cbFollowExpanded); _.endGroup();
            const last_breaks = _.forcedBreaks() != w.before_last;
            if (must_break || w.before_last != before || (last_breaks && has_fn_arg)) { _.forceBreak(); return; }
            _.flat_matches = _.flat_matches && !is_in_flat;
            _.mustNotFit(start, if (last_breaks) w.first_line else null);
            return;
        }
        _.flat_matches = _.flat_matches && !must_break;
        if (!root.has(Flag.MULTILINE)) {
            let w = ChainWork{ members: members, ends: ends, formatted: emptyRefs(), to: head_end };
            _.groupWork(*w, cbFollowSingleLine); return;
        }
        _.startFlatVariant(); if (!is_in_flat) _.mustFit();
        _.chainLinks(members, 0, head_end); _.mayBreak(); _.chainLinks(members, head_end, last_start);
        _.flat_matches = _.flat_matches && _.forcedBreaks() == before && !has_fn_arg;
        _.chainLinks(members, last_start, members.len); _.endGroup();
    }

    fn areSimpleArgs(call: Id, depth: usize): bool {
        const call_args = _.args(call);
        if (call_args.len + depth > 2) return false;
        for (it of call_args) { if (!_.isSimpleArgument(it, depth + 1)) return false; }
        return true;
    }

    fn isSimpleArgument(start_id: Id, depth: usize): bool {
        if (depth >= 2) return false;
        let id = start_id;
        while (true) {
            const n = _.node(id);
            const items = _.listOf(n);
            switch (n.kind) {
                .Null, .Bool, .Str, .Num, .BigInt, .This, .Ident, .PrivateName, .Super => return true,
                .Regex => {
                    const text = _.textOf(id);
                    const end = std.mem.lastIndexOfScalar(u8, text, '/') ?? 0;
                    const pat = if (1 <= end && end <= text.len) text[1..end] else "";
                    return regexPatternWidth(pat, _.flavor) <= 5;
                },
                .Template => {
                    for (it of items) {
                        if (_.kind(it) == .Quasi) {
                            if (std.mem.indexOfScalar(u8, _.textOf(it), '\n') != null) return false;
                        } else if (!_.isSimpleArgument(it, depth + 1)) { return false; }
                    }
                    return true;
                },
                .Object => {
                    for (it of items) {
                        const prop = _.node(it);
                        const ok = prop.op == .Ident
                            || (prop.op == .Colon && !prop.has(Flag.COMPUTED) && _.isSimpleArgument(prop.b, depth + 1));
                        if (!ok) return false;
                    }
                    return true;
                },
                .Array => {
                    for (it of items) {
                        if (_.kind(it) != .Hole && !_.isSimpleArgument(it, depth + 1)) return false;
                    }
                    return true;
                },
                .Unary => { if (!(n.op == .Bang || n.op == .Minus || n.op == .Plus || n.op == .Tilde)) return false; },
                .Update => { if (!(_.flavor == .Prettier || _.kind(n.a) == .Ident)) return false; },
                .NonNull, .Dot => {},
                .Index => { if (!_.isSimpleArgument(n.b, depth)) return false; },
                .New, .Call => { if (!_.areSimpleArgs(id, depth)) return false; },
                .ImportCall => return _.areSimpleArgs(id, depth),
                else => return false,
            }
            id = n.a;
        }
    }
}
