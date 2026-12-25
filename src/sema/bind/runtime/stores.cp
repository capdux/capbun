// Source: bun-v1.5.0 src/sema/bind/runtime/stores.rs | Eco: standalone
//! Store target collection, decorated class name rebinding, and `import.meta` mutation analysis.

pub type ExprId = u32;
pub type StmtId = u32;
pub type SymbolId = u32;
pub type ClassId = u32;
pub type VarDeclId = u32;
pub type CallId = u32;
pub type PatId = u32;
pub type MemberId = u32;
pub type Atom = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_LENGTH: Atom = 1;
pub const KNOWN_CALLEE: Atom = 2;
pub const KNOWN_UNDEFINED: Atom = 3;
pub const KNOWN_DEFINE_PROPERTY: Atom = 4;
pub const KNOWN_SET: Atom = 5;
pub const KNOWN_URL: Atom = 6;
pub const KNOWN_PATH: Atom = 7;
pub const KNOWN_META_DIR: Atom = 8;
pub const KNOWN_META_DIRNAME: Atom = 9;
pub const KNOWN_META_FILENAME: Atom = 10;
pub const KNOWN_REQUIRE: Atom = 11;
pub const KNOWN_RESOLVE: Atom = 12;

pub enum BinOp: u8 { Add, And, Or, Nullish, Comma, EqEq, NotEq, EqEqEq, NotEqEq, In, Other }
pub enum UnOp: u8 { PreInc, PreDec, PostInc, PostDec, Delete, Not, Typeof, Void, Other }

pub union(enum) StoreKind { Assign, CompoundAssign: BinOp, Update: UnOp, ForIn, ForOf, Destructure }
pub union(enum) Parent { None, Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId }
pub union(enum) AssignmentTarget { Assign: BinOp?, Update, ForLoop, Destructure }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub union(enum) PropKey { Name: Atom, Computed: ExprId, Private: Atom }
pub union(enum) PatKind { Ident: Atom, Object: IdSpan, Other }

pub union(enum) Binding {
    Free,
    Symbol: SymbolId,
    CommonJs: u8,
    Arguments: u32,

    fn eql(other: Binding): bool {
        return switch (_) {
            .Free => other == .Free,
            .Symbol s => switch (other) { .Symbol o => s == o, else => false },
            .CommonJs c => switch (other) { .CommonJs o => c == o, else => false },
            .Arguments a => switch (other) { .Arguments o => a == o, else => false },
        };
    }
}

pub struct IdSpan { start: u32, len: u32 }
pub struct MemberKeyResult { obj: ExprId, key: MemberKey }
pub struct AssignInfo { op: BinOp?, target: ExprId, value: ExprId }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct DotInfo { obj: ExprId, name: Atom }
pub struct IndexInfo { obj: ExprId, index: ExprId }
pub struct ForInfo { test_expr: ExprId, update_expr: ExprId }

pub union(enum) ExprKind {
    Missing, Ident: Atom, Number: f64, String: Atom, Null, This, ImportMeta,
    As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Instantiation: ExprId, Spread: ExprId,
    Assign: AssignInfo, Unary: UnaryInfo, Binary: BinaryInfo, Dot: DotInfo, Index: IndexInfo,
    Call: CallId, TaggedTemplate: CallId, Cond: ExprId, Array: IdSpan, Object: IdSpan, Other,
}

pub union(enum) StmtKind {
    Expr: ExprId, If: ExprId, While: ExprId, DoWhile: ExprId, For: ForInfo, ForIn: StmtId, ForOf: StmtId, Other,
}

pub struct ExprNode { kind: ExprKind }
pub struct StmtNode { kind: StmtKind }
pub struct PatNode { kind: PatKind }
pub struct VarDeclNode { pat: PatId }
pub struct PropNode { value: ExprId }
pub struct CallNode { callee: ExprId, args: IdSpan }
pub struct ClassNode { members: IdSpan }
pub struct SymbolPair { key: u32, sym: SymbolId }
pub struct ImportMetaState { may_be_modified: bool = false, has_path_written: bool = false }
pub struct SymbolStore { symbol: SymbolId, target: ExprId, kind: StoreKind }
pub struct UnboundStore { target: ExprId, kind: StoreKind }
pub struct IdentBindingEntry { ident: ExprId, binding: Binding }
pub struct TargetWorkItem { target: ExprId, kind: StoreKind }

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
    fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) return unsafe { p[_.len] };
        return null;
    }
    fn insertAt(*_, idx: usize, val: T) {
        _.push(val);
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i = _.len - 1;
            while (i > idx) : (i -= 1) unsafe { p[i] = p[i - 1]; }
            unsafe { p[idx] = val; }
        }
    }
}

pub struct File {
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    pats: []const PatNode,
    var_decls: []const VarDeclNode,
    props: []const PropNode,
    calls: []const CallNode,
    classes: []const ClassNode,
    id_pool: []const u32,
    member_keys: []const PropKey,

    fn ids(span: IdSpan): []const u32 {
        const s: usize = span.start;
        const e: usize = s + span.len;
        return if (e <= _.id_pool.len) _.id_pool[s..e] else [];
    }

    fn typeAssertionOperand(e: ExprId): ExprId? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .As x => x, .Satisfies x => x, .AsConst x => x, .NonNull x => x,
            else => null,
        };
    }

    fn skipTypeAssertions(start: ExprId): ExprId {
        let cur = start;
        while (inner := _.typeAssertionOperand(cur)) cur = inner;
        return cur;
    }

    fn memberKey(e: ExprId): MemberKeyResult? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .Dot d => MemberKeyResult{ obj: d.obj, key: MemberKey{ Name: d.name } },
            .Index idx => MemberKeyResult{ obj: idx.obj, key: MemberKey{ Computed: idx.index } },
            else => null,
        };
    }

    fn runtimeMemberKey(member: MemberId): PropKey {
        return if (member < _.member_keys.len) _.member_keys[member] else PropKey{ Name: 0 };
    }
}

pub struct BoundBuilder {
    expr_parents: []const Parent,
    stmt_parents: []const Parent,
    shorthand_assigns: []const u64,
    assignment_targets: []const AssignmentTarget?,
    default_bindings: []const Binding,
    own_bindings_of_decorated_classes: []const SymbolPair,
    inner_class_symbols: []const SymbolPair,

    fn parentOfExpr(e: ExprId): Parent { return if (e < _.expr_parents.len) _.expr_parents[e] else .None; }
    fn parentOfStmt(s: StmtId): Parent { return if (s < _.stmt_parents.len) _.stmt_parents[s] else .None; }
    fn isShorthandPropertyAssignment(e: ExprId): bool { return hasBit(_.shorthand_assigns, e); }
    fn getAssignmentTarget(e: ExprId): AssignmentTarget? { return if (e < _.assignment_targets.len) _.assignment_targets[e] else null; }
    fn defaultBinding(ident: ExprId): Binding { return if (ident < _.default_bindings.len) _.default_bindings[ident] else .Free; }
    fn ownBindingOfDecoratedClass(named: SymbolId): SymbolId? { return findSymbol(_.own_bindings_of_decorated_classes, named); }
}

pub struct References {
    evaluated_idents: []const u64,
    store_targets: Buf<u64> = .{},
    stores: Buf<SymbolStore> = .{},
    unbound_name_stores: Buf<UnboundStore> = .{},
    ident_bindings: Buf<IdentBindingEntry> = .{},
}

pub struct ReferencePass {
    hir: *const File,
    bound: *const BoundBuilder,
    references: *References,
    import_meta: ImportMetaState? = null,

    pub fn collectStores(*_) {
        const hir = _.hir;
        const bound = _.bound;
        let idx: usize = 0;
        while (idx < hir.exprs.len) : (idx += 1) {
            const e: ExprId = @intCast(idx);
            switch (hir.exprs[idx].kind) {
                .Assign a => {
                    if (bound.parentOfExpr(e) == .None) continue;
                    const is_pat_def = bound.isShorthandPropertyAssignment(e) || bound.getAssignmentTarget(e) != null;
                    if (!is_pat_def) {
                        const sk: StoreKind = if (op := a.op) StoreKind{ CompoundAssign: op } else StoreKind.Assign;
                        _.collectStoreTargets(a.target, sk);
                    }
                },
                .Unary u => {
                    if ((u.op == .PreInc || u.op == .PreDec || u.op == .PostInc || u.op == .PostDec)
                        && bound.parentOfExpr(e) != .None)
                    {
                        _.collectStoreTargets(u.operand, StoreKind{ Update: u.op });
                    }
                },
                .ImportMeta => {
                    let im = _.import_meta ?? ImportMetaState{};
                    if (bound.parentOfExpr(e) != .None) {
                        im.may_be_modified = im.may_be_modified || mayModifyImportMeta(hir, bound, e);
                        im.has_path_written = im.has_path_written || writesImportMetaPath(hir, bound, e);
                    }
                    _.import_meta = im;
                },
                else => {},
            }
        }
        if (im := _.import_meta) {
            if (im.may_be_modified && !im.has_path_written) {
                let next_im = im;
                next_im.has_path_written = mayWritePathUnderAlias(hir, bound);
                _.import_meta = next_im;
            }
        }
        let s_idx: usize = 0;
        while (s_idx < hir.stmts.len) : (s_idx += 1) {
            let left: StmtId = NONE_ID;
            let is_for_in = false;
            switch (hir.stmts[s_idx].kind) {
                .ForIn l => { left = l; is_for_in = true; },
                .ForOf l => { left = l; is_for_in = false; },
                else => continue,
            }
            if (bound.parentOfStmt(@intCast(s_idx)) == .None || left >= hir.stmts.len) continue;
            switch (hir.stmts[left].kind) {
                .Expr target => _.collectStoreTargets(target, if (is_for_in) .ForIn else .ForOf),
                else => {},
            }
        }
    }

    fn collectStoreTargets(*_, root: ExprId, root_kind: StoreKind) {
        const hir = _.hir;
        let targets: Buf<TargetWorkItem> = .{};
        let next_item: TargetWorkItem? = TargetWorkItem{ target: root, kind: root_kind };
        while (true) {
            let cur: TargetWorkItem = undefined;
            if (n := next_item) { cur = n; next_item = null; }
            else if (popped := targets.pop()) { cur = popped; }
            else break;
            if (cur.target >= hir.exprs.len) continue;
            switch (hir.exprs[cur.target].kind) {
                .As x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .Satisfies x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .AsConst x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .NonNull x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .Instantiation x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .Spread x => next_item = TargetWorkItem{ target: x, kind: cur.kind },
                .Assign a => { if (a.op == null) next_item = TargetWorkItem{ target: a.target, kind: cur.kind }; },
                .Ident => _.recordStore(cur.target, cur.kind),
                .Array items => {
                    for (item of hir.ids(items)) targets.push(TargetWorkItem{ target: item, kind: .Destructure });
                },
                .Object props => {
                    let p_idx: u32 = 0;
                    while (p_idx < props.len) : (p_idx += 1) {
                        const pid = props.start + p_idx;
                        if (pid < hir.props.len && hir.props[pid].value != NONE_ID) {
                            targets.push(TargetWorkItem{ target: hir.props[pid].value, kind: .Destructure });
                        }
                    }
                },
                else => {},
            }
        }
    }

    fn recordStore(*_, target: ExprId, kind: StoreKind) {
        if (!hasBit(_.references.evaluated_idents, target)) return;
        const binding = _.evaluatedIdentBinding(target);
        insertBit(&_.references.store_targets, target);
        switch (binding) {
            .Symbol sym => {
                const resolved = _.findBindingThatTakesStore(target, sym);
                _.references.stores.push(SymbolStore{ symbol: resolved, target: target, kind: kind });
            },
            .Free, .CommonJs, .Arguments => {
                _.references.unbound_name_stores.push(UnboundStore{ target: target, kind: kind });
            },
        }
    }

    fn findBindingThatTakesStore(*_, target: ExprId, named: SymbolId): SymbolId {
        let own_sym: SymbolId = named;
        if (found := _.bound.ownBindingOfDecoratedClass(named)) own_sym = found else return named;
        const items = _.references.ident_bindings.slice();
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].ident < target) lo = mid + 1 else hi = mid;
        }
        if (lo < items.len && items[lo].ident == target) {
            if (_.references.ident_bindings.ptr != null) { let p = _.references.ident_bindings.ptr.?; unsafe { p[lo].binding = Binding{ Symbol: own_sym }; } }
        } else {
            _.references.ident_bindings.insertAt(lo, IdentBindingEntry{ ident: target, binding: Binding{ Symbol: own_sym } });
        }
        return own_sym;
    }

    pub fn bindNamesInKeysOfDecoratedClasses(*_) {
        const hir = _.hir;
        const bound = _.bound;
        if (bound.own_bindings_of_decorated_classes.len == 0) return;
        let c_idx: usize = 0;
        while (c_idx < hir.classes.len) : (c_idx += 1) {
            const inner_opt = findSymbol(bound.inner_class_symbols, @intCast(c_idx));
            if (inner_opt == null) continue;
            const inner = inner_opt.?;
            const cls = hir.classes[c_idx];
            let m_off: u32 = 0;
            while (m_off < cls.members.len) : (m_off += 1) {
                const key = switch (hir.runtimeMemberKey(cls.members.start + m_off)) {
                    .Computed k => k,
                    else => continue,
                };
                let root = hir.skipTypeAssertions(key);
                while (root < hir.exprs.len) {
                    switch (hir.exprs[root].kind) {
                        .Dot d => root = hir.skipTypeAssertions(d.obj),
                        else => break,
                    }
                }
                if (hasBit(_.references.evaluated_idents, root) && _.evaluatedIdentBinding(root).eql(Binding{ Symbol: inner })) {
                    * = _.findBindingThatTakesStore(root, inner);
                }
            }
        }
    }

    fn evaluatedIdentBinding(ident: ExprId): Binding {
        if (found := findEntry(_.references.ident_bindings.slice(), ident)) return found;
        return _.bound.defaultBinding(ident);
    }
}

pub fn hasBit(bits: []const u64, idx: usize): bool {
    const word = idx >> 6;
    if (word >= bits.len) return false;
    const shift: u6 = @intCast(idx & 63);
    return (bits[word] & (@as(u64, 1) << shift)) != 0;
}

pub fn insertBit(bits: *Buf<u64>, idx: usize) {
    const word = idx >> 6;
    while (bits.len <= word) bits.push(0);
    const shift: u6 = @intCast(idx & 63);
    if (bits.ptr != null) { let p = bits.ptr.?; unsafe { p[word] |= (@as(u64, 1) << shift); } }
}

fn findSymbol(table: []const SymbolPair, key: u32): SymbolId? {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (table[mid].key < key) lo = mid + 1
        else if (table[mid].key > key) hi = mid
        else return table[mid].sym;
    }
    return null;
}

fn findEntry(entries: []const IdentBindingEntry, ident: ExprId): Binding? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].ident < ident) lo = mid + 1
        else if (entries[mid].ident > ident) hi = mid
        else return entries[mid].binding;
    }
    return null;
}

pub fn findOutermostCast(hir: *const File, bound: *const BoundBuilder, e: ExprId): ExprId {
    let outermost = e;
    while (true) {
        switch (bound.parentOfExpr(outermost)) {
            .Expr parent => {
                if (hir.typeAssertionOperand(parent) != null) { outermost = parent; continue; }
            },
            else => {},
        }
        break;
    }
    return outermost;
}

pub fn isObjectOfElement(hir: *const File, bound: *const BoundBuilder, object: ExprId): bool {
    const obj = findOutermostCast(hir, bound, object);
    return switch (bound.parentOfExpr(obj)) {
        .Expr p => p != NONE_ID && p < hir.exprs.len && switch (hir.exprs[p].kind) {
            .Index idx => idx.obj == obj,
            else => false,
        },
        else => false,
    };
}

pub fn isObjectOfOwnMemberOfArguments(hir: *const File, bound: *const BoundBuilder, object: ExprId): bool {
    const obj = findOutermostCast(hir, bound, object);
    const access = switch (bound.parentOfExpr(obj)) { .Expr p => p, else => return false };
    if (access >= hir.exprs.len) return false;
    return switch (hir.exprs[access].kind) {
        .Dot d => d.obj == obj && (d.name == KNOWN_LENGTH || d.name == KNOWN_CALLEE),
        .Index idx => idx.obj == obj && idx.index < hir.exprs.len && hir.exprs[idx.index].kind == .Number,
        else => false,
    };
}

pub fn isObjectOfRead(hir: *const File, bound: *const BoundBuilder, object: ExprId): bool {
    const obj = findOutermostCast(hir, bound, object);
    const access0 = switch (bound.parentOfExpr(obj)) {
        .Expr p => if (p != NONE_ID) p else return false,
        else => return false,
    };
    if (access0 >= hir.exprs.len) return false;
    const base_obj = switch (hir.exprs[access0].kind) {
        .Dot d => d.obj, .Index idx => idx.obj, else => return false,
    };
    if (base_obj != obj) return false;
    const access = findOutermostCast(hir, bound, access0);
    if (bound.getAssignmentTarget(access) != null) return false;
    const user = switch (bound.parentOfExpr(access)) { .Expr p => p, else => return true };
    if (user >= hir.exprs.len) return true;
    return switch (hir.exprs[user].kind) {
        .Unary u => u.op != .Delete,
        .Call c => c < hir.calls.len && hir.calls[c].callee != access,
        .TaggedTemplate c => c < hir.calls.len && hir.calls[c].callee != access,
        else => true,
    };
}

pub fn isConditionOrUnused(hir: *const File, node: ExprId, statement: StmtId): bool {
    if (statement >= hir.stmts.len) return false;
    return switch (hir.stmts[statement].kind) {
        .Expr => true,
        .If t => node == t, .While t => node == t, .DoWhile t => node == t,
        .For f => node == f.test_expr || node == f.update_expr,
        else => false,
    };
}

fn isOnlyTested(hir: *const File, bound: *const BoundBuilder, value: ExprId): bool {
    let node = value;
    while (true) {
        node = findOutermostCast(hir, bound, node);
        const parent = switch (bound.parentOfExpr(node)) {
            .Expr p => if (p != NONE_ID) p else return false,
            .Stmt s => return isConditionOrUnused(hir, node, s),
            else => return false,
        };
        if (parent >= hir.exprs.len) return false;
        switch (hir.exprs[parent].kind) {
            .Unary u => return u.op == .Not || u.op == .Typeof || u.op == .Void,
            .Binary b => {
                if (b.op == .EqEqEq || b.op == .NotEqEq) return true;
                if (b.op == .EqEq || b.op == .NotEq) {
                    const other = hir.skipTypeAssertions(if (node == b.left) b.right else b.left);
                    if (other >= hir.exprs.len) return false;
                    return switch (hir.exprs[other].kind) {
                        .Null => true, .Ident name => name == KNOWN_UNDEFINED, else => false,
                    };
                }
                if (b.op == .In) return node == b.right;
                if ((b.op == .And || b.op == .Comma) && node == b.left) return true;
                if (b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma) { node = parent; continue; }
                return false;
            },
            .Cond test_expr => { if (node == test_expr) return true; node = parent; },
            else => return false,
        }
    }
}

fn writesImportMetaPath(hir: *const File, bound: *const BoundBuilder, import_meta: ExprId): bool {
    const object = findOutermostCast(hir, bound, import_meta);
    const user = switch (bound.parentOfExpr(object)) {
        .Expr p => if (p != NONE_ID) p else return false,
        else => return false,
    };
    if (user >= hir.exprs.len) return false;
    switch (hir.exprs[user].kind) {
        .Call c => {
            if (c >= hir.calls.len) return false;
            const args = hir.ids(hir.calls[c].args);
            const is_target = args.len >= 1 && args[0] == object;
            let defines = false;
            if (mk := hir.memberKey(hir.calls[c].callee)) {
                switch (mk.key) { .Name n => defines = n == KNOWN_DEFINE_PROPERTY || n == KNOWN_SET, else => {} }
            }
            let non_path_str = false;
            if (args.len >= 2 && args[1] < hir.exprs.len) {
                switch (hir.exprs[args[1]].kind) { .String s => non_path_str = !holdsPath(s), else => {} }
            }
            return is_target && defines && !non_path_str;
        },
        else => {},
    }
    let is_path = false;
    if (mk := hir.memberKey(user)) {
        if (mk.obj == object) is_path = switch (mk.key) { .Name n => holdsPath(n), .Computed => true };
    }
    const access = findOutermostCast(hir, bound, user);
    let is_deleted = false;
    switch (bound.parentOfExpr(access)) {
        .Expr del_u => {
            if (del_u < hir.exprs.len) {
                switch (hir.exprs[del_u].kind) { .Unary u => is_deleted = u.op == .Delete, else => {} }
            }
        },
        else => {},
    }
    return is_path && (is_deleted || storesPath(hir, bound, access));
}

fn holdsPath(name: Atom): bool {
    return name == KNOWN_URL || name == KNOWN_PATH || name == KNOWN_META_DIR
        || name == KNOWN_META_DIRNAME || name == KNOWN_META_FILENAME;
}

fn storesPath(hir: *const File, bound: *const BoundBuilder, member: ExprId): bool {
    if (tgt := bound.getAssignmentTarget(member)) {
        return switch (tgt) {
            .Assign op_opt => if (op_opt != null) (op_opt.? != .Nullish && op_opt.? != .Or) else !storesOwnValue(hir, bound, member),
            else => true,
        };
    }
    return false;
}

fn importMetaMemberName(hir: *const File, member: ExprId): Atom? {
    if (mk := hir.memberKey(hir.skipTypeAssertions(member))) {
        const obj_id = hir.skipTypeAssertions(mk.obj);
        if (obj_id < hir.exprs.len && hir.exprs[obj_id].kind == .ImportMeta) {
            return switch (mk.key) { .Name n => n, else => null };
        }
    }
    return null;
}

fn storesOwnValue(hir: *const File, bound: *const BoundBuilder, member: ExprId): bool {
    const assignment = switch (bound.parentOfExpr(member)) { .Expr p => p, else => return false };
    if (assignment >= hir.exprs.len) return false;
    const assign = switch (hir.exprs[assignment].kind) { .Assign a => a, else => return false };
    if (assign.target != member) return false;
    const lhs = importMetaMemberName(hir, assign.target);
    const rhs = importMetaMemberName(hir, assign.value);
    return lhs != null && rhs != null && lhs.? == rhs.?;
}

fn mayWritePathUnderAlias(hir: *const File, bound: *const BoundBuilder): bool {
    let idx: usize = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        const member: ExprId = @intCast(idx);
        const mk_opt = hir.memberKey(member);
        if (mk_opt == null) continue;
        const mk = mk_opt.?;
        const name = switch (mk.key) { .Name n => n, else => continue };
        if (name == KNOWN_DEFINE_PROPERTY || name == KNOWN_SET) {
            switch (bound.parentOfExpr(member)) {
                .Expr call_e => {
                    if (call_e < hir.exprs.len) {
                        switch (hir.exprs[call_e].kind) {
                            .Call c => {
                                if (c < hir.calls.len && hir.calls[c].callee == member) {
                                    const args = hir.ids(hir.calls[c].args);
                                    if (args.len >= 2 && args[1] < hir.exprs.len) {
                                        switch (hir.exprs[args[1]].kind) { .String s => { if (holdsPath(s)) return true; }, else => {} }
                                    }
                                    continue;
                                }
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        const obj_id = hir.skipTypeAssertions(mk.obj);
        if (obj_id >= hir.exprs.len) continue;
        const skip_obj = hir.exprs[obj_id].kind == .This || hir.exprs[obj_id].kind == .ImportMeta;
        if (holdsPath(name) && !skip_obj && bound.parentOfExpr(member) != .None
            && storesPath(hir, bound, findOutermostCast(hir, bound, member)))
        {
            return true;
        }
    }
    return false;
}

fn mayModifyImportMeta(hir: *const File, bound: *const BoundBuilder, import_meta: ExprId): bool {
    const object = findOutermostCast(hir, bound, import_meta);
    const access0 = switch (bound.parentOfExpr(object)) {
        .Expr p => if (p != NONE_ID) p else return !isOnlyTested(hir, bound, object),
        .VarInit decl => {
            if (decl >= hir.var_decls.len) return true;
            const pat = hir.var_decls[decl].pat;
            return pat >= hir.pats.len || hir.pats[pat].kind != .Object;
        },
        else => return !isOnlyTested(hir, bound, object),
    };
    if (access0 >= hir.exprs.len) return !isOnlyTested(hir, bound, object);
    let dot_name: Atom? = null;
    switch (hir.exprs[access0].kind) {
        .Dot d => { if (d.obj != object) return !isOnlyTested(hir, bound, object); dot_name = d.name; },
        .Index idx => { if (idx.obj != object) return !isOnlyTested(hir, bound, object); },
        else => return !isOnlyTested(hir, bound, object),
    }
    const access = findOutermostCast(hir, bound, access0);
    if (bound.getAssignmentTarget(access) != null) return true;
    const user = switch (bound.parentOfExpr(access)) { .Expr p => p, else => return false };
    if (user >= hir.exprs.len) return false;
    return switch (hir.exprs[user].kind) {
        .Unary u => u.op == .Delete,
        .TaggedTemplate c => c < hir.calls.len && hir.calls[c].callee == access,
        .Call c => {
            if (c >= hir.calls.len || hir.calls[c].callee != access) return false;
            return if (dot_name != null) (dot_name.? != KNOWN_REQUIRE && dot_name.? != KNOWN_RESOLVE) else true;
        },
        else => false,
    };
}
