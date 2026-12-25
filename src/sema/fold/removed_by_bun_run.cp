// Source: bun-v1.5.0 src/sema/fold/removed_by_bun_run.rs | Eco: standalone
//! Determines which statements and unused expressions are elided by `bun run` and `bun build`.

pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type CallId = u32;
pub type FnId = u32;
pub type BranchesId = u32;
pub type SymbolId = u32;
pub type Atom = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_EMPTY: Atom = 1;
pub const KNOWN_MAIN: Atom = 2;
pub const FLAG_ASYNC: u32 = 1 << 0;
pub const FLAG_GENERATOR: u32 = 1 << 1;

pub enum Rule: u8 { UnusedValue, UndecidedTest }
pub enum Remover: u8 { BunRun, Build }
pub enum Chain: u8 { No, Start, Continue }
pub enum VarKind: u8 { Var, Let, Const }
pub enum Strictness: u8 { BySyntax, Strict }
pub enum NameKind: u8 { Identifier, StringLiteral, ComputedString, ComputedNumber }
pub enum PropKind: u8 { Normal, Spread }
pub enum BindingKind: u8 { Normal, Import }
pub enum CommonJsVariable: u8 { Module, Exports, Require, Filename, Dirname }
pub enum UnOp: u8 { Void, Not, Typeof, Other }
pub enum BinOp: u8 { EqEqEq, NotEqEq, Comma, And, Or, Nullish, EqEq, NotEq, Lt, Le, Gt, Ge, Add, Other }

pub union(enum) Binding { Free, Symbol: SymbolId, CommonJs: CommonJsVariable, Arguments: u32 }
pub union(enum) TreeNode { Stmt: StmtId, Expr: ExprId, Function: FnId, Class: u32, Pattern: PatId }
pub union(enum) PropKey { Name: Atom, Computed: ExprId }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub union(enum) DefineValue { ConstantString: Atom, ConstantOther, Data }
pub union(enum) KnownConstruction { EmptyObject, Argument: ExprId, ArrayOfArguments, LeftOutWhereUnused }
pub union(enum) PatKind { Missing, Ident: Atom, Object: IdSpan, Array: IdSpan }

pub struct IdSpan { start: u32, len: u32 }
pub struct MemberKeyResult { obj: ExprId, key: MemberKey }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct CondInfo { test_expr: ExprId, branches: BranchesId }
pub struct DotInfo { obj: ExprId, name: Atom, chain: Chain }
pub struct Branches { yes: ExprId, no: ExprId }
pub struct IfStmt { test_expr: ExprId, yes: StmtId, no: StmtId }
pub struct ForStmt { init_stmt: StmtId, body: StmtId }
pub struct ForEachStmt { left: StmtId, body: StmtId }
pub struct TryStmt { block: StmtId, handler: StmtId, finalizer: StmtId }

pub union(enum) ExprKind {
    Missing, Null, True, False, Number: f64, String: Atom, BigInt: Atom, Regex, Fn: FnId, ImportMeta, This, Ident: Atom,
    As: ExprId, Satisfies: ExprId, AsConst: ExprId, NonNull: ExprId, Spread: ExprId,
    Unary: UnaryInfo, Binary: BinaryInfo, Cond: CondInfo, Array: IdSpan, Dot: DotInfo, Call: CallId, New: CallId, Object: IdSpan, Other,
}

pub union(enum) StmtKind {
    Empty, Debugger, Expr: ExprId, Block: IdSpan, Var: IdSpan, If: IfStmt,
    While: StmtId, DoWhile: StmtId, Labeled: StmtId, For: ForStmt, ForIn: ForEachStmt, ForOf: ForEachStmt, Try: TryStmt,
    Fn: FnId, Class: u32, Interface: u32, TypeAlias: u32, Enum: u32, Return: ExprId, Throw: ExprId, Break: u32, Continue: u32, Other,
}

pub struct ExprNode { kind: ExprKind }
pub struct StmtNode { kind: StmtKind, end_pos: u32 }
pub struct PatNode { kind: PatKind }
pub struct PatPropNode { value: PatId }
pub struct PatElemNode { pat: PatId }
pub struct VarDeclNode { kind: VarKind, pat: PatId, init_expr: ExprId }
pub struct CallNode { args: IdSpan, is_pure: bool }
pub struct PropNode { value: ExprId, key: PropKey, name_kind: NameKind, kind: PropKind }
pub struct FnNode { strictness: Strictness, flags: u32 }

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
}

pub struct File {
    text: string,
    body: IdSpan,
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    pats: []const PatNode,
    pat_props: []const PatPropNode,
    pat_elems: []const PatElemNode,
    var_decls: []const VarDeclNode,
    calls: []const CallNode,
    props: []const PropNode,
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

    fn skipTypeAssertions(start: ExprId): ExprId {
        let cur = start;
        while (cur < _.exprs.len) {
            switch (_.exprs[cur].kind) {
                .As x => cur = x, .Satisfies x => cur = x, .AsConst x => cur = x, .NonNull x => cur = x,
                else => return cur,
            }
        }
        return cur;
    }

    fn memberKey(e: ExprId): MemberKeyResult? {
        if (e >= _.exprs.len) return null;
        return switch (_.exprs[e].kind) {
            .Dot d => MemberKeyResult{ obj: d.obj, key: MemberKey{ Name: d.name } },
            else => null,
        };
    }
}

pub struct Bound {
    expr_bindings: []const Binding,
    binding_kinds: []const BindingKind,
    in_with_scope: []const bool,

    fn binding(e: ExprId): Binding { return if (e < _.expr_bindings.len) _.expr_bindings[e] else .Free; }
    fn bindingKind(sym: SymbolId): BindingKind { return if (sym < _.binding_kinds.len) _.binding_kinds[sym] else .Normal; }
    fn isInWithScope(e: ExprId): bool { return e < _.in_with_scope.len && _.in_with_scope[e]; }
}

pub struct DeadRoots {
    in_bun_run: Buf<TreeNode> = .{},
    all: Buf<TreeNode> = .{},
}

struct RemovalPart { node: TreeNode, rule: Rule }
struct Removal { parts: Buf<RemovalPart> = .{}, depends_on_module_format: bool = false, remover: Remover = .BunRun }
struct CacheEntry { expr: ExprId, minify: bool, answer: bool }

pub struct FolderHooks {
    can_be_const_value_fn: *const fn (ExprId) bool,
    is_folded_by_bun_run_fn: *const fn (ExprId) bool,
    is_in_constant_prefix_fn: *const fn (ExprId) bool,
    is_test_truthy_fn: *const fn (ExprId) bool?,
    is_truthy_fn: *const fn (ExprId) bool?,
    is_nullish_fn: *const fn (ExprId) bool?,
    find_user_defined_fn: *const fn (ExprId) DefineValue?,
    is_literal_to_bun_run_fn: *const fn (ExprId) bool,
    has_known_folded_value_fn: *const fn (ExprId) bool,
    is_hot_of_import_meta_fn: *const fn (ExprId) bool,
    find_known_construction_fn: *const fn (CallId) KnownConstruction?,
    is_read_left_out_fn: *const fn ([]const string) bool,
}

pub struct Folder {
    hir: *const File,
    bound: *const Bound,
    atoms: []const string,
    hooks: FolderHooks,
    assumes_minify_syntax: bool = false,
    unused_values_cache: Buf<CacheEntry> = .{},

    fn atomBytes(atom: Atom): string { return if (atom < _.atoms.len) _.atoms[atom] else ""; }

    fn lookupCache(e: ExprId, minify: bool): bool? {
        for (c of _.unused_values_cache.slice()) {
            if (c.expr == e && c.minify == minify) return c.answer;
        }
        return null;
    }

    pub fn pushStatementsRemovedByBunRun(*_, roots: *DeadRoots) {
        let removal = Removal{};
        let rest = _.hir.ids(_.hir.body);
        while (rest.len > 0) {
            const first = rest[0];
            if (first >= _.hir.stmts.len) break;
            const kind = _.hir.stmts[first].kind;
            const count = switch (kind) { .Expr => _.statementsWrittenAsOne(rest), else => 1 };
            const written = rest[0..count];
            rest = rest[count..];
            const eligible = switch (kind) { .Expr, .Block, .If => true, else => false };
            if (!eligible) continue;
            removal.parts.len = 0;
            for (s of written) removal.parts.push(RemovalPart{ node: TreeNode{ Stmt: s }, rule: .UnusedValue });
            removal.depends_on_module_format = false;
            if (!_.removesAll(&removal)) continue;
            for (s of written) roots.in_bun_run.push(TreeNode{ Stmt: s });
            if (removal.depends_on_module_format) {
                for (s of written) roots.all.push(TreeNode{ Stmt: s });
            }
        }
    }

    fn statementsWrittenAsOne(statements: []const StmtId): usize {
        let i: usize = 0;
        while (i < statements.len) : (i += 1) { if (!_.isFollowedByComma(statements[i])) return i + 1; }
        return statements.len;
    }

    fn isFollowedByComma(statement: StmtId): bool {
        if (statement >= _.hir.stmts.len) return false;
        const text = _.hir.text;
        let at: usize = _.hir.stmts[statement].end_pos;
        if (at == 0 || at > text.len || text[at - 1] == ';') return false;
        while (true) {
            at = skipTrivia(text, at);
            if (at < text.len && text[at] == ')') at += 1 else return at < text.len && text[at] == ',';
        }
    }

    pub fn isRemovedIfUnusedByBunRun(*_, e: ExprId): bool {
        if (e < _.hir.exprs.len && _.hir.exprs[e].kind == .Number) return true;
        let removal = Removal{};
        removal.parts.push(RemovalPart{ node: TreeNode{ Expr: e }, rule: .UndecidedTest });
        return _.removesAll(&removal);
    }

    pub fn removesUnusedValue(*_, e: ExprId): bool {
        if (answer := _.lookupCache(e, _.assumes_minify_syntax)) return answer;
        let removal = Removal{ remover: .Build };
        removal.parts.push(RemovalPart{ node: TreeNode{ Expr: e }, rule: .UnusedValue });
        const answer = _.removesAll(&removal);
        _.unused_values_cache.push(CacheEntry{ expr: e, minify: _.assumes_minify_syntax, answer: answer });
        return answer;
    }

    fn removesAll(*_, removal: *Removal): bool {
        while (part := removal.parts.pop()) {
            const ok = switch (part.node) {
                .Stmt s => _.pushPartsOfStatement(s, &removal.parts),
                .Expr e => _.pushPartsOfUnusedValue(e, part.rule, removal),
                .Function, .Class, .Pattern => false,
            };
            if (!ok) return false;
        }
        return true;
    }

    fn pushPartsOfStatement(statement: StmtId, parts: *Buf<RemovalPart>): bool {
        if (statement >= _.hir.stmts.len) return false;
        return switch (_.hir.stmts[statement].kind) {
            .Empty, .Interface, .TypeAlias => true,
            .Expr e => { parts.push(RemovalPart{ node: TreeNode{ Expr: e }, rule: .UnusedValue }); return true; },
            .Block list => {
                for (inner of _.hir.ids(list)) parts.push(RemovalPart{ node: TreeNode{ Stmt: inner }, rule: .UnusedValue });
                return true;
            },
            .Var decls => {
                let off: u32 = 0;
                while (off < decls.len) : (off += 1) {
                    const did = decls.start + off;
                    if (did >= _.hir.var_decls.len) return false;
                    const decl = _.hir.var_decls[did];
                    const is_ident = decl.pat < _.hir.pats.len && _.hir.pats[decl.pat].kind == .Ident;
                    if (decl.kind != .Const || !is_ident || !_.hooks.can_be_const_value_fn(decl.init_expr)
                        || !_.hooks.is_folded_by_bun_run_fn(decl.init_expr) || !_.hooks.is_in_constant_prefix_fn(decl.init_expr))
                    {
                        return false;
                    }
                }
                return true;
            },
            .If info => {
                const cond = _.hooks.is_test_truthy_fn(info.test_expr);
                const rule: Rule = if (cond != null) .UnusedValue else .UndecidedTest;
                parts.push(RemovalPart{ node: TreeNode{ Expr: info.test_expr }, rule: rule });
                if (info.yes != NONE_ID) {
                    if (cond != null && !cond.?) { if (!isRemovedWhereNeverRun(_.hir, info.yes)) return false; }
                    else parts.push(RemovalPart{ node: TreeNode{ Stmt: info.yes }, rule: .UnusedValue });
                }
                if (info.no != NONE_ID) {
                    if (cond != null && cond.?) { if (!isRemovedWhereNeverRun(_.hir, info.no)) return false; }
                    else parts.push(RemovalPart{ node: TreeNode{ Stmt: info.no }, rule: .UnusedValue });
                }
                return true;
            },
            else => false,
        };
    }

    fn pushOperand(parts: *Buf<RemovalPart>, operand: ExprId, rule: Rule) {
        if (operand != NONE_ID) parts.push(RemovalPart{ node: TreeNode{ Expr: operand }, rule: rule });
    }

    fn pushPartsOfUnusedValue(raw_e: ExprId, rule: Rule, removal: *Removal): bool {
        if (removal.remover == .Build && rule == .UnusedValue) {
            if (answer := _.lookupCache(raw_e, _.assumes_minify_syntax)) return answer;
        }
        const e = _.hir.skipTypeAssertions(raw_e);
        if (e >= _.hir.exprs.len) return false;
        if (_.hooks.find_user_defined_fn(e) != null || _.hooks.is_literal_to_bun_run_fn(e)) return true;

        return switch (_.hir.exprs[e].kind) {
            .Missing, .Null, .True, .False, .Number, .String, .BigInt, .Regex, .Fn, .ImportMeta => true,
            .This => { removal.depends_on_module_format = true; return true; },
            .Ident => {
                if (_.bound.isInWithScope(e)) return false;
                return switch (_.bound.binding(e)) {
                    .Symbol sym => _.bound.bindingKind(sym) != .Import,
                    .Free => (_.hooks.has_known_folded_value_fn(e) && _.hooks.is_folded_by_bun_run_fn(e)) || _.isListedRead(e),
                    .CommonJs v => {
                        if (v == .Module || v == .Exports) { removal.depends_on_module_format = true; return true; }
                        return false;
                    },
                    .Arguments => false,
                };
            },
            .Unary u => {
                let is_import_sym = false;
                switch (_.bound.binding(u.operand)) { .Symbol s => is_import_sym = _.bound.bindingKind(s) == .Import, else => {} }
                const is_ident = u.operand < _.hir.exprs.len && _.hir.exprs[u.operand].kind == .Ident;
                if (u.op == .Typeof && is_ident && !is_import_sym) {
                    switch (_.bound.binding(u.operand)) {
                        .CommonJs v => { if (v == .Module || v == .Exports) removal.depends_on_module_format = true; },
                        else => {},
                    }
                } else {
                    _.pushOperand(&removal.parts, u.operand, rule);
                }
                return u.op == .Void || u.op == .Not || u.op == .Typeof;
            },
            .Binary b => {
                let decided_by_left = false;
                if (b.op == .And) { const t = _.hooks.is_truthy_fn(b.left); decided_by_left = t != null && !t.?; }
                else if (b.op == .Or) { const t = _.hooks.is_truthy_fn(b.left); decided_by_left = t != null && t.?; }
                else if (b.op == .Nullish) { const t = _.hooks.is_nullish_fn(b.left); decided_by_left = t != null && !t.?; }
                _.pushOperand(&removal.parts, b.left, rule);
                if (!decided_by_left) _.pushOperand(&removal.parts, b.right, rule);
                return switch (b.op) {
                    .EqEqEq, .NotEqEq, .Comma, .And, .Or, .Nullish => true,
                    .EqEq, .NotEq, .Lt, .Le, .Gt, .Ge => switch (rule) {
                        .UnusedValue => _.isAlwaysPrimitive(b.left) && _.isAlwaysPrimitive(b.right),
                        .UndecidedTest => _.isAlwaysString(b.left) && _.isAlwaysString(b.right),
                    },
                    .Add => _.isStringPlusEmpty(b.left, b.right) || _.isStringPlusEmpty(b.right, b.left),
                    else => false,
                };
            },
            .Cond c => {
                const br = _.hir.branches(c.branches);
                _.pushOperand(&removal.parts, c.test_expr, rule);
                if (t := _.hooks.is_test_truthy_fn(c.test_expr)) {
                    _.pushOperand(&removal.parts, if (t) br.yes else br.no, rule);
                } else {
                    _.pushOperand(&removal.parts, br.yes, rule);
                    _.pushOperand(&removal.parts, br.no, rule);
                }
                return true;
            },
            .Array items_span => {
                const items = _.hir.ids(items_span);
                let inlines = false;
                if (removal.remover == .BunRun || _.assumes_minify_syntax) {
                    for (item of items) {
                        if (inner := _.spreadArrayInner(item)) {
                            switch (_.hir.exprs[inner].kind) {
                                .Array s => { if (s.len > 0) { inlines = true; break; } },
                                else => {},
                            }
                        }
                    }
                }
                for (item of items) {
                    const part_e = if (inlines) (_.spreadArrayInner(item) ?? item) else item;
                    removal.parts.push(RemovalPart{ node: TreeNode{ Expr: part_e }, rule: rule });
                }
                return true;
            },
            .Dot d => {
                if (d.chain == .No && d.obj < _.hir.exprs.len && _.hir.exprs[d.obj].kind == .ImportMeta) {
                    let is_main = false;
                    if (mk := _.hir.memberKey(e)) { switch (mk.key) { .Name n => is_main = n == KNOWN_MAIN, else => {} } }
                    return !is_main && !_.hooks.is_hot_of_import_meta_fn(e);
                }
                return _.isListedRead(e);
            },
            .New c => {
                if (c >= _.hir.calls.len) return false;
                if (_.hir.calls[c].is_pure) {
                    for (arg of _.hir.ids(_.hir.calls[c].args)) removal.parts.push(RemovalPart{ node: TreeNode{ Expr: arg }, rule: rule });
                    return true;
                }
                if (removal.remover != .BunRun && !_.assumes_minify_syntax) return false;
                const kc_opt = _.hooks.find_known_construction_fn(c);
                if (kc_opt == null) return false;
                switch (kc_opt.?) {
                    .EmptyObject => {},
                    .Argument arg => _.pushOperand(&removal.parts, arg, rule),
                    .ArrayOfArguments, .LeftOutWhereUnused => {
                        for (arg of _.hir.ids(_.hir.calls[c].args)) removal.parts.push(RemovalPart{ node: TreeNode{ Expr: arg }, rule: rule });
                    },
                }
                return true;
            },
            .Call c => {
                if (c >= _.hir.calls.len || !_.hir.calls[c].is_pure) return false;
                for (arg of _.hir.ids(_.hir.calls[c].args)) removal.parts.push(RemovalPart{ node: TreeNode{ Expr: arg }, rule: rule });
                return true;
            },
            .Object props => {
                let off: u32 = 0;
                while (off < props.len) : (off += 1) {
                    const pid = props.start + off;
                    if (pid >= _.hir.props.len) return false;
                    const prop = _.hir.props[pid];
                    _.pushOperand(&removal.parts, prop.value, rule);
                    const is_comp = prop.key == .Computed || prop.name_kind == .ComputedString || prop.name_kind == .ComputedNumber;
                    if (prop.kind == .Spread || is_comp) return false;
                }
                return true;
            },
            else => false,
        };
    }

    fn spreadArrayInner(item: ExprId): ExprId? {
        if (item >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[item].kind) {
            .Spread inner => if (inner < _.hir.exprs.len && _.hir.exprs[inner].kind == .Array) inner else null,
            else => null,
        };
    }

    fn isStringPlusEmpty(text_e: ExprId, empty_e: ExprId): bool {
        if (!_.isAlwaysString(text_e) || empty_e >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[empty_e].kind) { .String s => s == KNOWN_EMPTY, else => false };
    }

    fn isListedRead(start: ExprId): bool {
        let path_buf: [16]string = undefined;
        let path_len: usize = 0;
        let cur = start;
        while (cur < _.hir.exprs.len) {
            switch (_.hir.exprs[cur].kind) {
                .Dot d => {
                    const mk_opt = _.hir.memberKey(cur);
                    if (mk_opt == null) return false;
                    const name = switch (mk_opt.?.key) { .Name n => n, else => return false };
                    if (path_len >= path_buf.len) return false;
                    path_buf[path_len] = _.atomBytes(name);
                    path_len += 1;
                    cur = d.obj;
                },
                .Ident name => {
                    if (_.bound.binding(cur) != .Free || _.bound.isInWithScope(cur) || path_len >= path_buf.len) return false;
                    path_buf[path_len] = _.atomBytes(name);
                    path_len += 1;
                    break;
                },
                else => return false,
            }
        }
        if (path_len == 0) return false;
        let lo: usize = 0; let hi: usize = path_len - 1;
        while (lo < hi) {
            const tmp = path_buf[lo]; path_buf[lo] = path_buf[hi]; path_buf[hi] = tmp;
            lo += 1; hi -= 1;
        }
        return _.hooks.is_read_left_out_fn(path_buf[0..path_len]);
    }

    pub fn isAlwaysString(e: ExprId): bool {
        if (e < _.hir.exprs.len) {
            switch (_.hir.exprs[e].kind) {
                .String => return true,
                .Unary u => { if (u.op == .Typeof) return true; },
                else => {},
            }
        }
        if (defined := _.hooks.find_user_defined_fn(e)) {
            return switch (defined) { .ConstantString => true, else => false };
        }
        return false;
    }

    fn isAlwaysPrimitive(start: ExprId): bool {
        let pending: Buf<ExprId> = .{};
        pending.push(start);
        while (raw := pending.pop()) {
            const e = _.hir.skipTypeAssertions(raw);
            if (e >= _.hir.exprs.len) return false;
            if (defined := _.hooks.find_user_defined_fn(e)) {
                switch (defined) { .ConstantString, .ConstantOther => continue, .Data => {} }
            }
            switch (_.hir.exprs[e].kind) {
                .Null, .True, .False, .Number, .String, .BigInt, .Unary => {},
                .Binary b => switch (b.op) {
                    .And, .Or, .Nullish => { pending.push(b.left); pending.push(b.right); },
                    .Comma => pending.push(b.right),
                    else => {},
                },
                .Cond c => { const br = _.hir.branches(c.branches); pending.push(br.yes); pending.push(br.no); },
                else => return false,
            }
        }
        return true;
    }
}

fn skipTrivia(text: string, start: usize): usize {
    let i = start;
    while (i < text.len) {
        const c = text[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { i += 1; }
        else if (c == '/' && i + 1 < text.len && text[i + 1] == '/') { i += 2; while (i < text.len && text[i] != '\n') i += 1; }
        else if (c == '/' && i + 1 < text.len && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.len && !(text[i] == '*' && text[i + 1] == '/')) i += 1;
            if (i + 1 < text.len) i += 2;
        } else break;
    }
    return i;
}

fn bindsAName(hir: *const File, pattern: PatId): bool {
    if (pattern >= hir.pats.len) return false;
    return switch (hir.pats[pattern].kind) {
        .Missing => false,
        .Ident => true,
        .Object props => {
            let off: u32 = 0;
            while (off < props.len) : (off += 1) {
                const pid = props.start + off;
                if (pid < hir.pat_props.len && bindsAName(hir, hir.pat_props[pid].value)) return true;
            }
            return false;
        },
        .Array elems => {
            let off: u32 = 0;
            while (off < elems.len) : (off += 1) {
                const eid = elems.start + off;
                if (eid < hir.pat_elems.len && bindsAName(hir, hir.pat_elems[eid].pat)) return true;
            }
            return false;
        },
    };
}

fn isRemovedPart(hir: *const File, part: StmtId): bool {
    return part == NONE_ID || isRemovedWhereNeverRun(hir, part);
}

pub fn isRemovedWhereNeverRun(hir: *const File, statement: StmtId): bool {
    if (statement >= hir.stmts.len) return false;
    return switch (hir.stmts[statement].kind) {
        .Empty, .Debugger, .Expr, .Class, .Interface, .TypeAlias, .Enum, .Return, .Throw, .Break, .Continue => true,
        .Var decls => {
            let off: u32 = 0;
            while (off < decls.len) : (off += 1) {
                const did = decls.start + off;
                if (did >= hir.var_decls.len) return false;
                if (hir.var_decls[did].kind == .Var && bindsAName(hir, hir.var_decls[did].pat)) return false;
            }
            return true;
        },
        .Fn f => f < hir.fns.len && hir.fns[f].strictness == .BySyntax && (hir.fns[f].flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0,
        .Block list => { for (inner of hir.ids(list)) { if (!isRemovedPart(hir, inner)) return false; } return true; },
        .If info => isRemovedPart(hir, info.yes) && isRemovedPart(hir, info.no),
        .While body => isRemovedPart(hir, body),
        .DoWhile body => isRemovedPart(hir, body),
        .Labeled body => isRemovedPart(hir, body),
        .For f => isRemovedPart(hir, f.init_stmt) && isRemovedPart(hir, f.body),
        .ForIn f => isRemovedPart(hir, f.left) && isRemovedPart(hir, f.body),
        .ForOf f => isRemovedPart(hir, f.left) && isRemovedPart(hir, f.body),
        .Try t => isRemovedPart(hir, t.block) && isRemovedPart(hir, t.handler) && isRemovedPart(hir, t.finalizer),
        else => false,
    };
}
