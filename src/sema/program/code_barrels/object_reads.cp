// Source: bun-v1.5.0 src/sema/program/code_barrels/object_reads.rs | Eco: standalone
//! Tracks property reads, destructuring patterns, Promise.all/then chains, and holder bindings on imported namespace objects.

pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type VarDeclId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type BranchesId = u32;
pub type SymbolId = u32;
pub type Atom = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_UNDEFINED: Atom = 1;
pub const KNOWN_PROMISE: Atom = 2;
pub const KNOWN_THEN: Atom = 3;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_REST: u32 = 1 << 1;

pub enum Chain: u8 { No, Start, Continue }
pub enum VarKind: u8 { Var, Let, Const }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method }
pub enum NameKind: u8 { Identifier, StringLiteral, Computed }
pub enum UnOp: u8 { Not, Typeof, Other }
pub enum BinOp: u8 { And, EqEq, NotEq, EqEqEq, NotEqEq, Other }
pub enum Load: u8 { Import, Require }

pub union(enum) Binding { Free, Symbol: SymbolId, Other }
pub union(enum) Parent { None, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId }
pub union(enum) PropKey { Name: Atom, Computed: ExprId }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub union(enum) ImportSiteKind { ImportCall: ExprId, Require: ExprId, ImportMetaRequire: ExprId, Other }
pub union(enum) ImportSpecifier { Constant: Atom, Dynamic }
pub union(enum) StmtKind { Expr: ExprId, If: ExprId, Other }
pub union(enum) PatKind { Missing, Ident: Atom, Object: IdSpan, Array: IdSpan }

pub struct IdSpan { start: u32, len: u32 }
pub struct MemberKeyResult { of: ExprId, key: MemberKey }
pub struct DotInfo { obj: ExprId, name: Atom, chain: Chain }
pub struct IndexInfo { obj: ExprId, chain: Chain }
pub struct CondInfo { test_expr: ExprId, branches: BranchesId }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct Branches { yes: ExprId, no: ExprId }

pub union(enum) ExprKind {
    Null, Ident: Atom,
    As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Spread: ExprId, Await: ExprId,
    Array: IdSpan, Call: CallId, Fn: FnId,
    Dot: DotInfo, Index: IndexInfo, Cond: CondInfo, Unary: UnaryInfo, Binary: BinaryInfo, Other,
}

pub struct ExprNode { kind: ExprKind }
pub struct StmtNode { kind: StmtKind }
pub struct PatNode { kind: PatKind }
pub struct PatPropNode { is_rest: bool, key: PropKey, name_kind: NameKind, value: PatId, default_expr: ExprId }
pub struct PatElemNode { is_rest: bool, pat: PatId, default_expr: ExprId }
pub struct ParamNode { flags: u32, pat: PatId, default_expr: ExprId }
pub struct VarDeclNode { kind: VarKind, flags: u32, pat: PatId }
pub struct CallNode { callee: ExprId, args: IdSpan }
pub struct FnNode { kind: FnKind, params: IdSpan }
pub struct ImportSite { kind: ImportSiteKind, specifier: ImportSpecifier }
pub struct SummaryNames { all: Atom, catch_name: Atom, finally_name: Atom }
pub struct BindingName { symbol: SymbolId, name: Atom }
pub struct NodeParent { node: ExprId, parent: Parent }
pub struct CallPair { expr: ExprId, call: CallId }
pub struct ThenParam { has_pat: bool, pat: PatId }

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            let buf = (unsafe { std.heap.page_allocator.alloc(T, nc) }) catch return;
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) buf[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = buf.ptr; _.cap = nc;
        }
        if (_.ptr != null) { let p = _.ptr.?; unsafe { p[_.len] = val; } _.len += 1; }
    }
    fn extendSlice(*_, items: []const T) { for (it of items) _.push(it); }
}

pub struct ObjectReads {
    names: Buf<Atom> = .{},
    holders: Buf<SymbolId> = .{},
    names_of_bindings: Buf<BindingName> = .{},

    static fn ofName(name: Atom): ObjectReads {
        let out = ObjectReads{};
        out.names.push(name);
        return move out;
    }

    static fn ofHolder(holder: SymbolId): ObjectReads {
        let out = ObjectReads{};
        out.holders.push(holder);
        return move out;
    }

    pub fn add(*_, more: *const ObjectReads) {
        _.names.extendSlice(more.names.slice());
        _.holders.extendSlice(more.holders.slice());
        _.names_of_bindings.extendSlice(more.names_of_bindings.slice());
    }
}

pub struct File {
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    pats: []const PatNode,
    pat_props: []const PatPropNode,
    pat_elems: []const PatElemNode,
    params: []const ParamNode,
    var_decls: []const VarDeclNode,
    calls: []const CallNode,
    fns: []const FnNode,
    branches_list: []const Branches,
    id_pool: []const u32,

    fn ids(span: IdSpan): []const u32 {
        const s: usize = span.start;
        const e: usize = s + span.len;
        return if (e <= _.id_pool.len) _.id_pool[s..e] else [];
    }

    fn branches(id: BranchesId): Branches {
        return if (id < _.branches_list.len) _.branches_list[id] else Branches{ yes: NONE_ID, no: NONE_ID };
    }

    fn memberKey(e: ExprId): MemberKeyResult? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .Dot d => MemberKeyResult{ of: d.obj, key: MemberKey{ Name: d.name } },
            .Index idx => MemberKeyResult{ of: idx.obj, key: MemberKey{ Computed: NONE_ID } },
            else => null,
        };
    }
}

pub struct Bound {
    expr_parents: []const Parent,
    expr_bindings: []const Binding,
    pat_bindings: []const Binding,
    stable_symbols: []const bool,

    fn parentOfExpr(e: ExprId): Parent { return if (e < _.expr_parents.len) _.expr_parents[e] else .None; }
    fn binding(e: ExprId): Binding { return if (e < _.expr_bindings.len) _.expr_bindings[e] else .Free; }
    fn initializedBinding(p: PatId): Binding { return if (p < _.pat_bindings.len) _.pat_bindings[p] else .Free; }
    fn isStableBinding(sym: SymbolId): bool { return sym < _.stable_symbols.len && _.stable_symbols[sym]; }
}

pub struct Analysis {
    import_sites: []const ImportSite,

    fn importSiteIndex(kind: ImportSiteKind): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) {
            const k = _.import_sites[i].kind;
            const matched = switch (kind) {
                .ImportCall id => switch (k) { .ImportCall o => id == o, else => false },
                .Require id => switch (k) { .Require o => id == o, else => false },
                .ImportMetaRequire id => switch (k) { .ImportMetaRequire o => id == o, else => false },
                .Other => k == .Other,
            };
            if (matched) return i;
        }
        return null;
    }
}

fn isTypeSyntax(kind: ExprKind): bool {
    return switch (kind) { .As, .Satisfies, .AsConst, .NonNull => true, else => false };
}

pub struct Summary {
    hir: *const File,
    bound: *const Bound,
    analysis: *const Analysis,
    names: SummaryNames,
    only_read_exprs: []const bool,

    fn isOnlyRead(member: ExprId): bool { return member < _.only_read_exprs.len && _.only_read_exprs[member]; }

    pub fn withTypeSyntax(start: ExprId): NodeParent {
        let node = start;
        while (true) {
            const p = _.bound.parentOfExpr(node);
            switch (p) {
                .Expr parent => {
                    if (parent < _.hir.exprs.len && isTypeSyntax(_.hir.exprs[parent].kind)) { node = parent; continue; }
                    return NodeParent{ node: node, parent: p };
                },
                else => return NodeParent{ node: node, parent: p },
            }
        }
    }

    fn withoutTypeSyntax(start: ExprId): ExprId {
        let node = start;
        while (node < _.hir.exprs.len) {
            switch (_.hir.exprs[node].kind) {
                .As e => node = e, .Satisfies e => node = e, .AsConst e => node = e, .NonNull e => node = e,
                else => return node,
            }
        }
        return node;
    }

    fn isStatement(node: ExprId, parent: Parent): bool {
        return switch (parent) {
            .Stmt s => s < _.hir.stmts.len && switch (_.hir.stmts[s].kind) { .Expr v => v == node, else => false },
            else => false,
        };
    }

    fn isNullOrUndefined(node: ExprId): bool {
        const inner = _.withoutTypeSyntax(node);
        if (inner >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[inner].kind) {
            .Null => true,
            .Ident name => name == KNOWN_UNDEFINED && _.bound.binding(inner) == .Free,
            else => false,
        };
    }

    fn findOwnBinding(name: PatId): SymbolId? {
        if (name >= _.hir.pats.len || _.hir.pats[name].kind != .Ident) return null;
        return switch (_.bound.initializedBinding(name)) {
            .Symbol sym => if (_.bound.isStableBinding(sym)) sym else null,
            else => null,
        };
    }

    fn findReadsOfPattern(properties: IdSpan, keeps_all: bool): ObjectReads? {
        let reads = ObjectReads{};
        let seen: Buf<Atom> = .{};
        const last_id: u32 = if (properties.len > 0) properties.start + properties.len - 1 else NONE_ID;
        let off: u32 = 0;
        while (off < properties.len) : (off += 1) {
            const prop_id = properties.start + off;
            if (prop_id >= _.hir.pat_props.len) return null;
            const node = _.hir.pat_props[prop_id];
            if (node.is_rest) {
                if (prop_id != last_id || keeps_all) return null;
                if (holder := _.findOwnBinding(node.value)) { reads.holders.push(holder); continue; }
                return null;
            }
            if (node.name_kind != .Identifier && node.name_kind != .StringLiteral) return null;
            const name = switch (node.key) { .Name n => n, else => return null };
            let dup = false;
            for (s of seen.slice()) { if (s == name) { dup = true; break; } }
            if (binding := _.findOwnBinding(node.value)) {
                if (!keeps_all && node.default_expr == NONE_ID && !dup) {
                    reads.names_of_bindings.push(BindingName{ symbol: binding, name: name });
                } else {
                    reads.names.push(name);
                }
            } else {
                reads.names.push(name);
            }
            seen.push(name);
        }
        return move reads;
    }

    fn findReadsOfDeclaration(declaration: VarDeclId, is_copy: bool): ObjectReads? {
        if (declaration >= _.hir.var_decls.len) return null;
        const node = _.hir.var_decls[declaration];
        const is_exported = (node.flags & FLAG_EXPORT) != 0;
        if (node.pat >= _.hir.pats.len) return null;
        return switch (_.hir.pats[node.pat].kind) {
            .Object props => _.findReadsOfPattern(props, is_exported),
            .Ident => {
                if ((node.kind == .Let || node.kind == .Const) && !is_exported && !is_copy) {
                    if (holder := _.findOwnBinding(node.pat)) return ObjectReads.ofHolder(holder);
                }
                return null;
            },
            else => null,
        };
    }

    fn findReadsOfBindingPattern(pattern: PatId): ObjectReads? {
        if (pattern >= _.hir.pats.len) return null;
        return switch (_.hir.pats[pattern].kind) {
            .Object props => _.findReadsOfPattern(props, false),
            .Ident => if (holder := _.findOwnBinding(pattern)) ObjectReads.ofHolder(holder) else null,
            .Missing, .Array => null,
        };
    }

    fn findCallOf(callee: ExprId): CallPair? {
        const parent = switch (_.bound.parentOfExpr(callee)) { .Expr p => p, else => return null };
        if (parent >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[parent].kind) {
            .Call c => if (c < _.hir.calls.len && _.hir.calls[c].callee == callee) CallPair{ expr: parent, call: c } else null,
            else => null,
        };
    }

    fn findThenParameter(member: ExprId): ThenParam? {
        const cp_opt = _.findCallOf(member);
        if (cp_opt == null) return null;
        const cp = cp_opt.?;
        const args = _.hir.ids(_.hir.calls[cp.call].args);
        if (args.len == 0 || args.len > 2 || args[0] >= _.hir.exprs.len) return null;
        const cb = switch (_.hir.exprs[args[0]].kind) { .Fn f => f, else => return null };
        if (cb >= _.hir.fns.len || _.hir.fns[cb].kind != .Arrow) return null;
        const params = _.hir.fns[cb].params;
        let off: u32 = 0;
        while (off < params.len) : (off += 1) {
            const pid = params.start + off;
            if (pid < _.hir.params.len && (_.hir.params[pid].flags & FLAG_REST) != 0) return null;
        }
        if (params.len == 0) return ThenParam{ has_pat: false, pat: NONE_ID };
        if (params.start >= _.hir.params.len || _.hir.params[params.start].default_expr != NONE_ID) return null;
        return ThenParam{ has_pat: true, pat: _.hir.params[params.start].pat };
    }

    fn findReadsOfElement(pattern: PatId, place: usize): ObjectReads? {
        if (pattern >= _.hir.pats.len) return null;
        const elems = switch (_.hir.pats[pattern].kind) { .Array span => span, else => return null };
        let off: u32 = 0;
        while (off < elems.len) : (off += 1) {
            const eid = elems.start + off;
            if (eid < _.hir.pat_elems.len && _.hir.pat_elems[eid].is_rest) return null;
        }
        if (place >= elems.len) return ObjectReads{};
        const elem_id = elems.start + @as(u32, @intCast(place));
        if (elem_id >= _.hir.pat_elems.len) return null;
        const elem = _.hir.pat_elems[elem_id];
        if (elem.default_expr != NONE_ID || elem.pat >= _.hir.pats.len) return null;
        return switch (_.hir.pats[elem.pat].kind) {
            .Missing => ObjectReads{},
            .Ident, .Object => _.findReadsOfBindingPattern(elem.pat),
            .Array => null,
        };
    }

    fn findReadsThroughPromiseAll(promise: ExprId, list: ExprId): ObjectReads? {
        if (list >= _.hir.exprs.len) return null;
        const items_span = switch (_.hir.exprs[list].kind) { .Array s => s, else => return null };
        const items = _.hir.ids(items_span);
        let place_opt: usize? = null;
        let idx: usize = 0;
        while (idx < items.len) : (idx += 1) {
            const item = items[idx];
            if (item < _.hir.exprs.len && _.hir.exprs[item].kind == .Spread) return null;
            if (item == promise && place_opt == null) place_opt = idx;
        }
        if (place_opt == null) return null;
        const place = place_opt.?;
        const all = switch (_.bound.parentOfExpr(list)) { .Expr p => p, else => return null };
        if (all >= _.hir.exprs.len) return null;
        const c = switch (_.hir.exprs[all].kind) { .Call id => id, else => return null };
        if (c >= _.hir.calls.len || _.hir.calls[c].args.len != 1) return null;
        const callee = _.hir.calls[c].callee;
        if (callee >= _.hir.exprs.len) return null;
        const dot = switch (_.hir.exprs[callee].kind) { .Dot d => d, else => return null };
        if (dot.chain != .No || dot.name != _.names.all || dot.obj >= _.hir.exprs.len) return null;
        const is_promise = switch (_.hir.exprs[dot.obj].kind) { .Ident n => n == KNOWN_PROMISE, else => false };
        if (!is_promise || _.bound.binding(dot.obj) != .Free) return null;

        const np = _.withTypeSyntax(all);
        const parent = switch (np.parent) { .Expr p => p, else => return null };
        if (parent >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[parent].kind) {
            .Await => {
                const aw = _.withTypeSyntax(parent);
                const decl = switch (aw.parent) { .VarInit d => d, else => return null };
                if (decl >= _.hir.var_decls.len) return null;
                const vnode = _.hir.var_decls[decl];
                if ((vnode.kind == .Let || vnode.kind == .Const) && (vnode.flags & FLAG_EXPORT) == 0) {
                    return _.findReadsOfElement(vnode.pat, place);
                }
                return null;
            },
            .Dot d => {
                if (d.chain == .No && d.obj == np.node && d.name == KNOWN_THEN) {
                    if (tp := _.findThenParameter(parent)) {
                        return if (!tp.has_pat) ObjectReads{} else _.findReadsOfElement(tp.pat, place);
                    }
                }
                return null;
            },
            else => null,
        };
    }

    fn isConstantSite(kind: ImportSiteKind): bool {
        if (idx := _.analysis.importSiteIndex(kind)) {
            return switch (_.analysis.import_sites[idx].specifier) { .Constant => true, .Dynamic => false };
        }
        return false;
    }

    fn holdsObjectsOrNothing(value: ExprId): bool {
        const inner = _.withoutTypeSyntax(value);
        if (inner >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[inner].kind) {
            .Cond c => {
                const b = _.hir.branches(c.branches);
                return _.holdsObjectsOrNothing(b.yes) && _.holdsObjectsOrNothing(b.no);
            },
            .Call => _.isConstantSite(ImportSiteKind{ Require: inner })
                || _.isConstantSite(ImportSiteKind{ ImportMetaRequire: inner }),
            .Await p => _.isConstantSite(ImportSiteKind{ ImportCall: _.withoutTypeSyntax(p) }),
            else => _.isNullOrUndefined(inner),
        };
    }

    fn findReadsOfBranch(start: ExprId): ObjectReads? {
        let cond = start;
        while (true) {
            const np = _.withTypeSyntax(cond);
            switch (np.parent) {
                .Expr parent => {
                    if (parent >= _.hir.exprs.len) return null;
                    switch (_.hir.exprs[parent].kind) {
                        .Cond c => { if (c.test_expr != np.node) { cond = parent; continue; } return null; },
                        else => return null,
                    }
                },
                .VarInit decl => {
                    if (decl >= _.hir.var_decls.len) return null;
                    const pat = _.hir.var_decls[decl].pat;
                    if (pat < _.hir.pats.len && _.hir.pats[pat].kind == .Ident && _.holdsObjectsOrNothing(np.node)) {
                        return _.findReadsOfDeclaration(decl, false);
                    }
                    return null;
                },
                else => return null,
            }
        }
    }

    pub fn findMemberRead(object: ExprId, member: ExprId): Atom? {
        if (mk := _.hir.memberKey(member)) {
            if (mk.of == object && _.isOnlyRead(member)) {
                return switch (mk.key) { .Name n => n, else => null };
            }
        }
        return null;
    }

    fn findReadsOfObject(object: ExprId, parent: Parent, load: Load): ObjectReads? {
        if (_.isStatement(object, parent)) return ObjectReads{};
        const parent_e = switch (parent) {
            .VarInit decl => return _.findReadsOfDeclaration(decl, false),
            .Expr p => p,
            else => return null,
        };
        if (parent_e >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[parent_e].kind) {
            .Dot d => if (d.chain == .No) (if (n := _.findMemberRead(object, parent_e)) ObjectReads.ofName(n) else null) else null,
            .Index idx => if (idx.chain == .No) (if (n := _.findMemberRead(object, parent_e)) ObjectReads.ofName(n) else null) else null,
            .Cond c => if (c.test_expr != object) _.findReadsOfBranch(parent_e) else null,
            .Await => {
                if (load != .Require) return null;
                const aw = _.withTypeSyntax(parent_e);
                return if (_.isStatement(aw.node, aw.parent)) ObjectReads.ofName(KNOWN_THEN) else null;
            },
            else => null,
        };
    }

    fn findReadsOfPromise(call: ExprId): ObjectReads? {
        const np = _.withTypeSyntax(call);
        if (_.isStatement(np.node, np.parent)) return ObjectReads{};
        const parent = switch (np.parent) { .Expr p => p, else => return null };
        if (parent >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[parent].kind) {
            .Await => { const aw = _.withTypeSyntax(parent); return _.findReadsOfObject(aw.node, aw.parent, .Import); },
            .Dot d => {
                if (d.name == KNOWN_THEN) {
                    if (tp := _.findThenParameter(parent)) {
                        return if (!tp.has_pat) ObjectReads{} else _.findReadsOfBindingPattern(tp.pat);
                    }
                    return null;
                }
                if (d.name == _.names.catch_name || d.name == _.names.finally_name) {
                    if (cp := _.findCallOf(parent)) {
                        let cur = _.withTypeSyntax(cp.expr);
                        switch (cur.parent) {
                            .Expr aw => { if (aw < _.hir.exprs.len && _.hir.exprs[aw].kind == .Await) cur = _.withTypeSyntax(aw); },
                            else => {},
                        }
                        if (_.isStatement(cur.node, cur.parent)) return ObjectReads{};
                    }
                }
                return null;
            },
            .Array => _.findReadsThroughPromiseAll(np.node, parent),
            else => null,
        };
    }

    pub fn findReadsOfSite(site: *const ImportSite): ObjectReads? {
        return switch (site.kind) {
            .ImportCall call => _.findReadsOfPromise(call),
            .Require call => { const np = _.withTypeSyntax(call); return _.findReadsOfObject(np.node, np.parent, .Require); },
            .ImportMetaRequire call => { const np = _.withTypeSyntax(call); return _.findReadsOfObject(np.node, np.parent, .Require); },
            .Other => null,
        };
    }

    pub fn findReadsOfMention(mention: ExprId): ObjectReads? {
        const np = _.withTypeSyntax(mention);
        const parent = switch (np.parent) {
            .VarInit decl => return _.findReadsOfDeclaration(decl, true),
            .Stmt s => {
                if (s < _.hir.stmts.len) {
                    switch (_.hir.stmts[s].kind) { .If t => { if (t == np.node) return ObjectReads{}; }, else => {} }
                }
                return null;
            },
            .Expr p => p,
            else => return null,
        };
        if (parent >= _.hir.exprs.len) return null;
        const is_test = switch (_.hir.exprs[parent].kind) {
            .Dot d => {
                if (d.chain == .No || d.chain == .Start) {
                    if (n := _.findMemberRead(np.node, parent)) return ObjectReads.ofName(n);
                }
                return null;
            },
            .Index idx => {
                if (idx.chain == .No) {
                    if (n := _.findMemberRead(np.node, parent)) return ObjectReads.ofName(n);
                }
                return null;
            },
            .Unary u => u.op == .Not || u.op == .Typeof,
            .Binary b => switch (b.op) {
                .And => b.left == np.node,
                .EqEq, .NotEq, .EqEqEq, .NotEqEq => _.isNullOrUndefined(if (b.left == np.node) b.right else b.left),
                else => false,
            },
            .Cond c => c.test_expr == np.node,
            else => false,
        };
        return if (is_test) ObjectReads{} else null;
    }
}
