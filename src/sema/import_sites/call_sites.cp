// Source: bun-v1.5.0 src/sema/import_sites/call_sites.rs | Eco: standalone
//! Analysis of call sites, require/import/resolve/mock/worker calls, and file-system path operands.
pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32; pub type CallId = u32;
pub type ClassId = u32; pub type PatId = u32; pub type PropId = u32; pub type DeclId = u32; pub type ParamId = u32;
pub type MemberId = u32; pub type ScopeId = u32; pub type SymbolId = u32; pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_REQUIRE: Atom = 1; pub const KNOWN_CALL: Atom = 2; pub const KNOWN_APPLY: Atom = 3;
pub const KNOWN_RESOLVE: Atom = 4; pub const KNOWN_GET_BUILTIN_MODULE: Atom = 5; pub const KNOWN_GLOBAL_THIS: Atom = 6;
pub const KNOWN_GLOBAL: Atom = 7; pub const KNOWN_SELF: Atom = 8; pub const KNOWN_MODULE: Atom = 9;
pub const KNOWN_SETUP: Atom = 10; pub const KNOWN_MOCK: Atom = 11; pub const KNOWN_DO_MOCK: Atom = 12;
pub const KNOWN_UNMOCK: Atom = 13; pub const KNOWN_DO_UNMOCK: Atom = 14; pub const KNOWN_DONT_MOCK: Atom = 15;
pub const KNOWN_JEST: Atom = 16; pub const KNOWN_VI: Atom = 17; pub const KNOWN_VITEST: Atom = 18;
pub const KNOWN_BUN_TEST: Atom = 19; pub const KNOWN_JEST_GLOBALS: Atom = 20; pub const KNOWN_IMPORT_ACTUAL: Atom = 21;
pub const KNOWN_IMPORT_MOCK: Atom = 22; pub const KNOWN_REQUIRE_ACTUAL: Atom = 23; pub const KNOWN_REQUIRE_MOCK: Atom = 24;
pub const KNOWN_CREATE_MOCK_FROM_MODULE: Atom = 25;
pub const KNOWN_TO_MATCH_INLINE_SNAPSHOT: Atom = 26;
pub const KNOWN_TO_THROW_ERROR_MATCHING_INLINE_SNAPSHOT: Atom = 27;
pub const KNOWN_PROCESS: Atom = 28; pub const KNOWN_NODE_PROCESS: Atom = 29; pub const KNOWN_WORKER_THREADS: Atom = 30;
pub const KNOWN_NODE_WORKER_THREADS: Atom = 31;
pub const KNOWN_WORKER: Atom = 32; pub const KNOWN_PROTO: Atom = 33; pub const KNOWN_WITH: Atom = 34;
pub const KNOWN_CACHE: Atom = 35; pub const KNOWN_UNDERSCORE_CACHE: Atom = 36; pub const KNOWN_NODE_MODULE: Atom = 37;
pub const KNOWN_PATHS: Atom = 38; pub const KNOWN_CREATE_REQUIRE: Atom = 39;
pub const EXPR_FLAG_OPTIONAL_CHAIN_LINK: u32 = 1 << 0;
pub const EXPR_FLAG_RESOLVED_AT_RUNTIME: u32 = 1 << 1;
pub const WORDS_THAT_MOCK_LOOKS_FOR_IN_FACTORY: [3][]const u8 = [
    "importOriginal", "importActual", "requireActual",
];
pub const UNRESOLVED_SPECIFIER_PREFIXES: [9][]const u8 = [
    "./", "../", "/", "file://", ".\\", "..\\", "\\", "node:", "bun:",
];
// ───────────────────────────── RAII Containers ─────────────────────────────
pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf { let b = ByteBuf{}; b.appendSlice(s); return b; }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 16) 16 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = b; } _.len_val += 1; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + s.len)], s); }
        _.len_val += s.len;
    }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]u8 = undefined; return empty[0..0]; }
    fn len(): usize { return _.len_val; } fn isEmpty(): bool { return _.len_val == 0; } fn clear(*_) { _.len_val = 0; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) (if (need < 8) 8 else need) else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = val; } _.len_val += 1; }
    fn extendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.ensureCap(_.len_val + items.len);
        unsafe { let p = _.ptr.?; @memcpy(p[_.len_val..(_.len_val + items.len)], items); }
        _.len_val += items.len;
    }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn last(): T? { if (_.len_val == 0) return null; return unsafe { _.ptr.?[_.len_val - 1] }; }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn get(index: usize): T { return unsafe { _.ptr.?[index] }; }
    fn set(*_, index: usize, val: T) { unsafe { _.ptr.?[index] = val; } }
    fn len(): usize { return _.len_val; } fn isEmpty(): bool { return _.len_val == 0; } fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn takeAll(*_): List<T> {
        const out = List<T>{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return out;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub struct U32Set {
    items: List<u32> = List<u32>{},
    fn contains(val: u32): bool {
        const s = _.items.slice(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i] == val) return true; }
        return false;
    }
    fn insert(*_, val: u32): bool { if (_.contains(val)) return false; _.items.push(val); return true; }
    fn isEmpty(): bool { return _.items.isEmpty(); } fn len(): usize { return _.items.len(); } fn clear(*_) { _.items.clear(); }
    ~init() { _.items.~init(); }
}
pub struct UnsureEntry { operand: ExprId = NONE_ID, has_found: bool = false, }
pub struct UnsureMap {
    entries: List<UnsureEntry> = List<UnsureEntry>{},
    fn orFlag(*_, operand: ExprId, flag: bool) {
        let s = _.entries.sliceMut(); let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i].operand == operand) { if (flag) s[i].has_found = true; return; } }
        _.entries.push(UnsureEntry{ operand: operand, has_found: flag });
    }
    fn isEmpty(): bool { return _.entries.isEmpty(); }
    ~init() { _.entries.~init(); }
}
// ───────────────────────────── Byte & Slice Helpers ─────────────────────────────
fn csBytesEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}
fn csBytesCmp(a: []const u8, b: []const u8): i32 {
    const n = if (a.len < b.len) a.len else b.len; let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] < b[i]) return -1; if (a[i] > b[i]) return 1; }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
fn csBytesContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len; let i: usize = 0;
    while (i <= limit) : (i += 1) { if (csBytesEql(haystack[i..(i + needle.len)], needle)) return true; }
    return false;
}
fn csBytesContainsChar(haystack: []const u8, ch: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) { if (haystack[i] == ch) return true; }
    return false;
}
fn csBytesHasPrefix(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) return false;
    return csBytesEql(s[0..prefix.len], prefix);
}
fn csBytesHasSuffix(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) return false;
    return csBytesEql(s[(s.len - suffix.len)..s.len], suffix);
}
fn csBytesStripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (!csBytesHasPrefix(s, prefix)) return null;
    return s[prefix.len..s.len];
}
fn csAfterLastChar(s: []const u8, ch: u8): []const u8 {
    let i: usize = s.len;
    while (i > 0) { i -= 1; if (s[i] == ch) return s[(i + 1)..s.len]; }
    return s;
}
fn atomInSlice(atom: Atom, list: []const Atom): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i] == atom) return true; }
    return false;
}
fn exprInSlice(expr: ExprId, list: []const ExprId): bool {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i] == expr) return true; }
    return false;
}
fn sortU32List(list: *List<u32>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1] > key) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
}
fn dedupU32List(list: *List<u32>) {
    if (list.len_val <= 1) return;
    let s = list.sliceMut(); let write: usize = 1; let read: usize = 1;
    while (read < s.len) : (read += 1) { if (s[read] != s[write - 1]) { s[write] = s[read]; write += 1; } }
    list.truncate(write);
}
// ───────────────────────────── Mock Word Helpers ─────────────────────────────
pub fn namesWordThatMockLooksFor(text: []const u8): bool {
    let i: usize = 0;
    while (i < WORDS_THAT_MOCK_LOOKS_FOR_IN_FACTORY.len) : (i += 1) {
        if (csBytesContains(text, WORDS_THAT_MOCK_LOOKS_FOR_IN_FACTORY[i])) return true;
    }
    return false;
}
pub fn maySpellWordThatMockLooksFor(text: []const u8): bool {
    return namesWordThatMockLooksFor(text)
        || csBytesContainsChar(text, '\\')
        || csBytesContains(text, "&#");
}
/// What the text of a file has that its comments may spell a word of `WORDS_THAT_MOCK_LOOKS_FOR_IN_FACTORY` with.
pub struct MockWordsInText {
    names_word: bool = false, has_character_reference: bool = false,
    static fn of(text: []const u8): MockWordsInText {
        return MockWordsInText{ names_word: namesWordThatMockLooksFor(text), has_character_reference: csBytesContains(text, "&#"), };
    }
    /// True if `part` of that text may spell such a word.
    fn mayBeSpelledIn(part: []const u8): bool {
        return csBytesContainsChar(part, '\\')
            || (_.names_word && namesWordThatMockLooksFor(part))
            || (_.has_character_reference && csBytesContains(part, "&#"));
    }
}
// ───────────────────────────── HIR, Bound & Interner Model ─────────────────────────────
pub struct IdList {
    start: u32 = 0, len_val: u32 = 0,
    static fn create(start: u32, len_val: u32): IdList { return IdList{ start: start, len_val: len_val }; }
    fn len(): usize { return _.len_val as usize; } fn isEmpty(): bool { return _.len_val == 0; }
}
pub struct Branches { yes: ExprId = NONE_ID, no: ExprId = NONE_ID, }
pub enum BinOp: u8 { Add, Comma, And, Or, Nullish, Other, }
pub enum UnOp: u8 { Delete, Other, }
pub enum VarKind: u8 { Var, Let, Const, Using, }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread, }
pub union(enum) PropKey {
    name: Atom, computed: ExprId, other: void,
    fn eql(other: PropKey): bool {
        switch (_) {
            .name a => switch (other) { .name b => return a == b, else => return false },
            .computed a => switch (other) { .computed b => return a == b, else => return false },
            .other => switch (other) { .other => return true, else => return false },
        }
    }
}
pub union(enum) MemberKey { name: Atom, private_name: Atom, computed: ExprId, }
pub struct MemberKeyResult { object: ExprId = NONE_ID, key: MemberKey = MemberKey{ .name = 0 }, }
pub enum MemberKind: u8 { Constructor, Method, Field, Other, }
pub union(enum) ExprKind {
    ident: Atom, string_lit: Atom, import_meta: void, super_expr: void, missing: void, spread: ExprId, import_call: IdList,
    call: CallId, new_expr: CallId, array: IdList, object: IdList, dot: DotExpr, index: IndexExpr, cond: u32,
    binary: BinaryExpr, unary: UnaryExpr, template: IdList, class_expr: ClassId, fn_expr: FnId, type_assert: ExprId,
    other: void,
}
pub struct DotExpr { obj: ExprId = NONE_ID, name: Atom = 0, }
pub struct IndexExpr { obj: ExprId = NONE_ID, index: ExprId = NONE_ID, }
pub struct BinaryExpr { op: BinOp = .Other, left: ExprId = NONE_ID, right: ExprId = NONE_ID, }
pub struct UnaryExpr { op: UnOp = .Other, operand: ExprId = NONE_ID, }
pub struct ExprNode { kind: ExprKind = ExprKind{ .other = {} }, flags: u32 = 0, }
pub struct CallNode { callee: ExprId = NONE_ID, args: IdList = IdList{}, }
pub struct ClassNode { extends_expr: ExprId = NONE_ID, members: IdList = IdList{}, text_start: u32 = 0, }
pub struct PropNode {
    kind: PropKind = .Init, key: PropKey = PropKey{ .other = {} },
    value: ExprId = NONE_ID, default_expr: ExprId = NONE_ID, is_rest: bool = false,
}
pub struct MemberNode { kind: MemberKind = .Other, }
pub struct VarDeclNode { kind: VarKind = .Const, init_expr: ExprId = NONE_ID, }
pub enum StmtKind: u8 { Expr, Block, Other, }
pub struct StmtNode { kind: StmtKind = .Other, start: u32 = 0, }
pub struct FnNode { params: IdList = IdList{}, }
pub enum CommonJsVariable: u8 { Require, Module, Exports, }
pub union(enum) Binding {
    free: void, symbol: SymbolId, common_js: CommonJsVariable, other: void,
    fn isFree(): bool { switch (_) { .free => return true, else => return false } }
    fn isCommonJs(v: CommonJsVariable): bool { switch (_) { .common_js c => return c == v, else => return false } }
}
pub union(enum) Decl { var_decl: PatId, require_decl: PatId, param: PatId, other: void, }
pub union(enum) PatParent { param: ParamId, prop: PatPropParent, var_decl: DeclId, other: void, }
pub struct PatPropParent { names: PatId = NONE_ID, property: PropId = NONE_ID, }
pub union(enum) FnOwner { expr: ExprId, member: MemberId, other: void, }
pub struct BoundFnInfo { owner: FnOwner = FnOwner{ .other = {} }, }
pub union(enum) MemberOwner { class_owner: ClassId, other: void, }
pub union(enum) Parent {
    none: void, file: void, expr: ExprId, stmt: StmtId, prop: PropId, fn_body: FnId, other: void,
    fn eql(other: Parent): bool {
        switch (_) {
            .none => switch (other) { .none => return true, else => return false },
            .file => switch (other) { .file => return true, else => return false },
            .expr a => switch (other) { .expr b => return a == b, else => return false },
            .stmt a => switch (other) { .stmt b => return a == b, else => return false },
            .prop a => switch (other) { .prop b => return a == b, else => return false },
            .fn_body a => switch (other) { .fn_body b => return a == b, else => return false },
            .other => switch (other) { .other => return true, else => return false },
        }
    }
}
pub enum ScopeKind: u8 { With, Normal, }
pub struct ScopeData { kind: ScopeKind = .Normal, parent: ScopeId = NONE_ID, }
pub struct SymbolInfo {
    decls_start: u32 = 0, decls_len: u32 = 0, init_expr: ExprId = NONE_ID, init_class: ClassId = NONE_ID,
    init_fn: FnId = NONE_ID, init_pattern_source: ExprId = NONE_ID, init_pattern_path_start: u32 = 0,
    init_pattern_path_len: u32 = 0, is_settled: bool = false, imported_specifier: Atom = 0, imported_export: Atom = 0,
    has_imported_export: bool = false, is_import_meta_require: bool = false,
}
pub union(enum) BindingInitializer {
    none: void, expression: ExprId, class_init: ClassId, function_init: FnId, pattern_property: PatternPropertyInit,
}
pub struct PatternPropertyInit { source: ExprId = NONE_ID, path_start: u32 = 0, path_len: u32 = 0, }
pub struct AtomSpan { offset: u32 = 0, len_val: u32 = 0, }
pub struct Interner {
    storage: ByteBuf = ByteBuf{}, spans: List<AtomSpan> = List<AtomSpan>{},
    fn bytes(atom: Atom): []const u8 {
        const idx = atom as usize;
        if (idx >= _.spans.len()) { let empty: [0]u8 = undefined; return empty[0..0]; }
        const sp = _.spans.get(idx); const start = sp.offset as usize; const end = start + (sp.len_val as usize);
        const all = _.storage.slice();
        if (end > all.len) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return all[start..end];
    }
    fn intern(*_, text: []const u8): Atom {
        const n = _.spans.len(); let i: usize = 0;
        while (i < n) : (i += 1) { if (csBytesEql(_.bytes(i as Atom), text)) return i as Atom; }
        const offset = _.storage.len() as u32;
        _.storage.appendSlice(text);
        _.spans.push(AtomSpan{ offset: offset, len_val: text.len as u32 });
        return n as Atom;
    }
    ~init() { _.storage.~init(); _.spans.~init(); }
}
pub struct HirFile {
    exprs: List<ExprNode> = List<ExprNode>{}, calls: List<CallNode> = List<CallNode>{}, classes: List<ClassNode> = List<ClassNode>{},
    props: List<PropNode> = List<PropNode>{}, members: List<MemberNode> = List<MemberNode>{}, vars: List<VarDeclNode> = List<VarDeclNode>{},
    stmts: List<StmtNode> = List<StmtNode>{}, fns: List<FnNode> = List<FnNode>{}, branches_list: List<Branches> = List<Branches>{},
    id_pool: List<u32> = List<u32>{},
    fn getExpr(e: ExprId): ExprNode? { const idx = e as usize; if (idx >= _.exprs.len()) return null; return _.exprs.get(idx); }
    fn exprFlags(e: ExprId): u32 { if (node := _.getExpr(e)) return node.flags; return 0; }
    fn typeAssertionOperand(e: ExprId): ExprId? {
        if (node := _.getExpr(e)) { switch (node.kind) { .type_assert inner => return inner, else => return null, } }
        return null;
    }
    fn skipTypeAssertions(e: ExprId): ExprId {
        let cur = e; let guard: u32 = 0;
        while (guard < 64) : (guard += 1) { if (inner := _.typeAssertionOperand(cur)) { cur = inner; } else { break; } }
        return cur;
    }
    fn memberKey(e: ExprId): MemberKeyResult? {
        if (node := _.getExpr(e)) {
            switch (node.kind) {
                .dot d => return MemberKeyResult{ object: d.obj, key: MemberKey{ .name = d.name } },
                .index ix => return MemberKeyResult{ object: ix.obj, key: MemberKey{ .computed = ix.index } },
                else => return null,
            }
        }
        return null;
    }
    fn idAt(list: IdList, offset: usize): ExprId {
        const idx = (list.start as usize) + offset;
        if (idx >= _.id_pool.len()) return NONE_ID;
        return _.id_pool.get(idx);
    }
    fn firstId(list: IdList): ExprId? { if (list.isEmpty()) return null; return _.idAt(list, 0); }
    fn branches(idx: u32): Branches { if ((idx as usize) >= _.branches_list.len()) return Branches{}; return _.branches_list.get(idx as usize); }
    fn importAttributeValue(options: ExprId, attr_name: Atom): ExprId? {
        if (node := _.getExpr(options)) {
            switch (node.kind) {
                .object props => {
                    let i: usize = 0;
                    while (i < props.len()) : (i += 1) {
                        const pid = _.idAt(props, i) as usize;
                        if (pid < _.props.len()) {
                            const p = _.props.get(pid);
                            switch (p.key) { .name nm => { if (nm == attr_name) return p.value; } else => {}, }
                        }
                    }
                }
                else => {},
            }
        }
        return null;
    }
    ~init() {
        _.exprs.~init(); _.calls.~init(); _.classes.~init(); _.props.~init(); _.members.~init(); _.vars.~init();
        _.stmts.~init(); _.fns.~init(); _.branches_list.~init(); _.id_pool.~init();
    }
}
pub struct Bound {
    symbols: List<SymbolInfo> = List<SymbolInfo>{}, decls_pool: List<Decl> = List<Decl>{}, path_atom_pool: List<Atom> = List<Atom>{},
    bindings: List<Binding> = List<Binding>{}, expr_parents: List<Parent> = List<Parent>{}, stmt_parents: List<Parent> = List<Parent>{},
    expr_stmts: List<StmtId> = List<StmtId>{}, pat_parents: List<PatParent> = List<PatParent>{}, param_fn: List<FnId> = List<FnId>{},
    var_stmt: List<StmtId> = List<StmtId>{}, fns: List<BoundFnInfo> = List<BoundFnInfo>{},
    member_owner: List<MemberOwner> = List<MemberOwner>{}, scopes: List<ScopeData> = List<ScopeData>{},
    dynamic_scopes: List<ScopeId> = List<ScopeId>{}, assign_targets: List<bool> = List<bool>{},
    cjs_modified_require: bool = false, cjs_redeclares_module: bool = false, cjs_require_gets_members: bool = false,
    import_meta_modified: bool = false, may_name_own_path_flag: bool = false, writes_import_meta_path_flag: bool = false,
    fn binding(e: ExprId): Binding {
        const idx = e as usize;
        if (idx >= _.bindings.len()) return Binding{ .other = {} };
        return _.bindings.get(idx);
    }
    fn symbol(sym: SymbolId): SymbolInfo {
        const idx = sym as usize;
        if (idx >= _.symbols.len()) return SymbolInfo{};
        return _.symbols.get(idx);
    }
    fn symbolDecls(sym: SymbolId): []const Decl {
        const info = _.symbol(sym); const start = info.decls_start as usize; const end = start + (info.decls_len as usize);
        const all = _.decls_pool.slice();
        if (end > all.len) { let empty: [0]Decl = undefined; return empty[0..0]; }
        return all[start..end];
    }
    fn parentOfExpr(e: ExprId): Parent {
        const idx = e as usize;
        if (idx >= _.expr_parents.len()) return Parent{ .none = {} };
        return _.expr_parents.get(idx);
    }
    fn parentOfStmt(s: StmtId): Parent {
        const idx = s as usize;
        if (idx >= _.stmt_parents.len()) return Parent{ .none = {} };
        return _.stmt_parents.get(idx);
    }
    fn statementOfExpr(e: ExprId): StmtId? {
        const idx = e as usize;
        if (idx >= _.expr_stmts.len()) return null;
        const st = _.expr_stmts.get(idx);
        if (st == NONE_ID) return null;
        return st;
    }
    fn dynamicLookupScope(e: ExprId): ScopeId? {
        const idx = e as usize;
        if (idx >= _.dynamic_scopes.len()) return null;
        const sc = _.dynamic_scopes.get(idx);
        if (sc == NONE_ID) return null;
        return sc;
    }
    fn bindingInitializer(sym: SymbolId): BindingInitializer {
        const info = _.symbol(sym);
        if (info.init_expr != NONE_ID) return BindingInitializer{ .expression = info.init_expr };
        if (info.init_class != NONE_ID) return BindingInitializer{ .class_init = info.init_class };
        if (info.init_fn != NONE_ID) return BindingInitializer{ .function_init = info.init_fn };
        if (info.init_pattern_source != NONE_ID) {
            return BindingInitializer{
                .pattern_property = PatternPropertyInit{
                    source: info.init_pattern_source, path_start: info.init_pattern_path_start,
                    path_len: info.init_pattern_path_len,
                },
            };
        }
        return BindingInitializer{ .none = {} };
    }
    fn isAssignmentTarget(e: ExprId): bool {
        const idx = e as usize;
        if (idx >= _.assign_targets.len()) return false;
        return _.assign_targets.get(idx);
    }
    fn importMetaMayBeModified(): bool { return _.import_meta_modified; }
    fn mayNameOwnPath(): bool { return _.may_name_own_path_flag; }
    fn writesImportMetaPath(): bool { return _.writes_import_meta_path_flag; }
    ~init() {
        _.symbols.~init(); _.decls_pool.~init(); _.path_atom_pool.~init(); _.bindings.~init(); _.expr_parents.~init();
        _.stmt_parents.~init(); _.expr_stmts.~init(); _.pat_parents.~init(); _.param_fn.~init(); _.var_stmt.~init();
        _.fns.~init(); _.member_owner.~init(); _.scopes.~init(); _.dynamic_scopes.~init(); _.assign_targets.~init();
    }
}
// ───────────────────────────── ImportSite, Decisions & Companion Types ─────────────────────────────
pub union(enum) ImportSiteKind {
    import_call: ExprId, require: ExprId, import_meta_require: ExprId, import_meta_resolve: ExprId, require_resolve: ExprId,
    get_builtin_module: ExprId, mock_module: ExprId, import_by_test_runner: ExprId, require_by_test_runner: ExprId,
    fn call(): ExprId? {
        switch (_) {
            .import_call c => return c,
            .require c => return c,
            .import_meta_require c => return c,
            .import_meta_resolve c => return c,
            .require_resolve c => return c,
            .get_builtin_module c => return c,
            .mock_module c => return c,
            .import_by_test_runner c => return c,
            .require_by_test_runner c => return c,
        }
    }
}
pub struct Alternatives { first: u32 = 0, count: u32 = 0, }
pub struct PatternSpecifier { prefix: Atom = 0, suffix: Atom = 0, }
pub union(enum) ImportSpecifier {
    constant: Atom, pattern: PatternSpecifier, one_of: Alternatives, unknown: void,
    fn isUnknown(): bool { switch (_) { .unknown => return true, else => return false } }
    fn isConstant(): bool { switch (_) { .constant => return true, else => return false } }
    fn isConstantOrOneOf(): bool { switch (_) { .constant => return true, .one_of => return true, else => return false, } }
}
pub struct ImportSite {
    kind: ImportSiteKind = ImportSiteKind{ .require = NONE_ID }, specifier: ImportSpecifier = ImportSpecifier{ .unknown = {} },
    specifier_node: ExprId = NONE_ID, attributes: ExprId = NONE_ID, consults_resolver: bool = false,
    is_host_value: bool = false,
}
pub enum ResolvedForm: u8 { Path, Url, UrlObject, }
pub union(enum) ResolvedFrom { file_path: Atom, path_from_own_folder: Atom, }
pub enum PathAccess: u8 { Contents, Query, }
pub struct ChangedPath {
    operand: ExprId = NONE_ID, path: ImportSpecifier = ImportSpecifier{ .unknown = {} }, reaches_below: bool = false,
}
pub struct ImportedFileChanger { start: Atom = 0, end: Atom = 0, starts_at_own_directory: bool = false, }
pub struct ExportedFileChanger {
    export_name: Atom = 0, place: u32 = 0, reaches_below: bool = false, start: Atom = 0, end: Atom = 0,
    starts_at_own_directory: bool = false,
    fn eql(other: ExportedFileChanger): bool {
        return _.export_name == other.export_name
            && _.place == other.place
            && _.reaches_below == other.reaches_below
            && _.start == other.start
            && _.end == other.end
            && _.starts_at_own_directory == other.starts_at_own_directory;
    }
}
pub struct CallerRelativeRead { function_sym: SymbolId = NONE_ID, place: u32 = 0, property: Atom? = null, path: Atom = 0, }
pub struct OwnUrlArgument { argument: ExprId = NONE_ID, function_sym: SymbolId = NONE_ID, place: u32 = 0, property: Atom? = null, }
pub struct WorkerName {
    argument: ExprId = NONE_ID, name: ImportSpecifier = ImportSpecifier{ .unknown = {} }, is_on_trust: bool = false,
}
pub struct NamedPath { operand: ExprId = NONE_ID, path: Atom = 0, }
pub struct Candidate {
    operand: ExprId = NONE_ID, argument: ExprId = NONE_ID, second_argument: ExprId? = null,
    fn findArgument(): OwnFolderArg? {
        if (_.argument == NONE_ID) return null;
        return OwnFolderArg{ first: _.argument, second: _.second_argument };
    }
}
pub struct OwnFolderArg { first: ExprId = NONE_ID, second: ExprId? = null, }
pub union(enum) PathUse { read: PathReadUse, listed: ExprId, entered: ExprId, made: ExprId, created: ExprId, }
pub struct PathReadUse { path: ExprId = NONE_ID, access: PathAccess = .Contents, }
pub struct ChangedWithAround { changed: ChangedPath = ChangedPath{}, around: ImportedFileChanger? = null, }
pub struct NamedOperands {
    used: PathUse? = null, changed: List<ChangedWithAround> = List<ChangedWithAround>{}, may_call_another_function: bool = false,
    ~init() { _.changed.~init(); }
}
pub struct FoldedConstant { string_atom: Atom? = null, }
pub struct Decisions {
    dead_exprs: List<bool> = List<bool>{}, dead_in_bun_run: List<bool> = List<bool>{}, own_dir_paths: List<bool> = List<bool>{},
    specifiers: List<ImportSpecifier> = List<ImportSpecifier>{}, constants: List<FoldedConstant> = List<FoldedConstant>{},
    fn isDeadExpr(e: ExprId): bool { const idx = e as usize; if (idx >= _.dead_exprs.len()) return false; return _.dead_exprs.get(idx); }
    fn isDeadInBunRun(e: ExprId): bool {
        const idx = e as usize;
        if (idx >= _.dead_in_bun_run.len()) return false;
        return _.dead_in_bun_run.get(idx);
    }
    fn isPathFromOwnDirectory(e: ExprId): bool {
        const idx = e as usize;
        if (idx >= _.own_dir_paths.len()) return false;
        return _.own_dir_paths.get(idx);
    }
    fn specifier(e: ExprId): ImportSpecifier {
        const idx = e as usize;
        if (idx >= _.specifiers.len()) return ImportSpecifier{ .unknown = {} };
        return _.specifiers.get(idx);
    }
    fn constantString(e: ExprId): Atom? {
        const idx = e as usize;
        if (idx >= _.constants.len()) return null;
        return _.constants.get(idx).string_atom;
    }
    ~init() { _.dead_exprs.~init(); _.dead_in_bun_run.~init(); _.own_dir_paths.~init(); _.specifiers.~init(); _.constants.~init(); }
}
pub struct FoldConfig {
    finds_only_import_sites_flag: bool = false,
    fn findsOnlyImportSites(): bool { return _.finds_only_import_sites_flag; }
}
pub struct ScanInputs {
    hir: *const HirFile!, bound: *const Bound!, decisions: *const Decisions!, fold: *const FoldConfig!, atoms: *Interner!,
}
// ───────────────────────────── Companion Require / Alternatives / Texts Helpers ─────────────────────────────
pub union(enum) OwnRequire {
    of_file: void, made: void, made_for_path: ExprId, made_for_choice: void, of_other_file: Atom, made_in_other_file: Atom,
    fn isOfFile(): bool { switch (_) { .of_file => return true, else => return false } }
}
pub struct StepsLeft {
    remaining: u8 = 8, allows_choices: bool = true, allows_late: bool = true, passes_get_builtin_module: bool = true,
    static fn all(): StepsLeft { return StepsLeft{}; }
    fn withoutChoices(): StepsLeft {
        return StepsLeft{
            remaining: _.remaining, allows_choices: false, allows_late: _.allows_late,
            passes_get_builtin_module: _.passes_get_builtin_module,
        };
    }
    fn withoutLate(): StepsLeft {
        return StepsLeft{
            remaining: _.remaining, allows_choices: _.allows_choices, allows_late: false,
            passes_get_builtin_module: _.passes_get_builtin_module,
        };
    }
}
pub struct UrlsHanded {
    found_own_file: bool = false,
    fn takeFoundOwnFile(*_): bool { const v = _.found_own_file; _.found_own_file = false; return v; }
}
pub struct TextView {
    hir: *const HirFile!, bound: *const Bound!, decisions: (*const Decisions!)? = null, urls_handed: (*UrlsHanded!)? = null,
    static fn of(hir: *const HirFile!, bound: *const Bound!, decisions: (*const Decisions!)?): TextView {
        return TextView{ hir: hir, bound: bound, decisions: decisions, urls_handed: null };
    }
    fn withUrlsHanded(urls: *UrlsHanded!): TextView { return TextView{ hir: _.hir, bound: _.bound, decisions: _.decisions, urls_handed: urls }; }
}
pub struct ImportedExport { specifier: Atom = 0, export_name: Atom? = null, }
fn settledSymbol(hir: *const HirFile!, bound: *const Bound!, e: ExprId): SymbolId? {
    const clean = unsafe { hir.skipTypeAssertions(e) };
    if (k := exprKind(hir, clean)) {
        switch (k) {
            .ident => {
                switch (unsafe { bound.binding(clean) }) {
                    .symbol sym => { if (unsafe { bound.symbol(sym).is_settled }) return sym; return null; }
                    else => return null,
                }
            }
            else => return null,
        }
    }
    return null;
}
fn followSettledBindings(hir: *const HirFile!, bound: *const Bound!, e: ExprId): ExprId {
    let cur = unsafe { hir.skipTypeAssertions(e) }; let depth: u32 = 0;
    while (depth < 32) : (depth += 1) {
        const sym = settledSymbol(hir, bound, cur);
        if (s := sym) {
            switch (unsafe { bound.bindingInitializer(s) }) {
                .expression src => { cur = unsafe { hir.skipTypeAssertions(src) }; }
                else => break,
            }
        } else { break; }
    }
    return cur;
}
fn findImportedExport(bound: *const Bound!, symbol: SymbolId): ImportedExport? {
    const info = unsafe { bound.symbol(symbol) };
    if (info.imported_specifier == 0) return null;
    const exp: Atom? = if (info.has_imported_export) info.imported_export else null;
    return ImportedExport{ specifier: info.imported_specifier, export_name: exp };
}
fn mayBeModified(bound: *const Bound!, variable: CommonJsVariable): bool {
    if (variable == .Require) return unsafe { bound.cjs_modified_require };
    return false;
}
fn redeclaresModule(bound: *const Bound!): bool { return unsafe { bound.cjs_redeclares_module }; }
fn mayRequireGetMembers(bound: *const Bound!): bool { return unsafe { bound.cjs_require_gets_members }; }
fn holdsImportMetaRequire(hir: *const HirFile!, bound: *const Bound!, e: ExprId): bool {
    const clean = unsafe { hir.skipTypeAssertions(e) };
    if (sym := settledSymbol(hir, bound, clean)) { return unsafe { bound.symbol(sym).is_import_meta_require }; }
    return false;
}
fn isNothing(hir: *const HirFile!, bound: *const Bound!, e: ExprId): bool {
    const clean = followSettledBindings(hir, bound, e);
    if (k := exprKind(hir, clean)) { switch (k) { .missing => return true, else => return false, } }
    return true;
}
fn followToOwnRequire(text: TextView, callee: ExprId, left: StepsLeft): OwnRequire? {
    if (left.remaining == 0) return null;
    const clean = unsafe { text.hir.skipTypeAssertions(callee) };
    if (isFreeCommonJs(text.hir, text.bound, clean, .Require)) { return OwnRequire{ .of_file = {} }; }
    if (sym := settledSymbol(text.hir, text.bound, clean)) {
        switch (unsafe { text.bound.bindingInitializer(sym) }) {
            .expression src => {
                const next_left = StepsLeft{
                    remaining: left.remaining - 1, allows_choices: left.allows_choices, allows_late: left.allows_late,
                    passes_get_builtin_module: left.passes_get_builtin_module,
                };
                if (mk := unsafe { text.hir.memberKey(src) }) {
                    switch (mk.key) { .name nm => { if (nm == KNOWN_CREATE_REQUIRE) return OwnRequire{ .made = {} }; } else => {}, }
                }
                return followToOwnRequire(text, src, next_left);
            }
            else => {},
        }
    }
    if (mk := unsafe { text.hir.memberKey(clean) }) {
        switch (mk.key) {
            .name nm => {
                if (nm == KNOWN_REQUIRE) {
                    const obj = unsafe { text.hir.skipTypeAssertions(mk.object) };
                    if (isFreeCommonJs(text.hir, text.bound, obj, .Module)) { return OwnRequire{ .of_file = {} }; }
                }
            }
            else => {},
        }
    }
    return null;
}
fn findOwnRequire(hir: *const HirFile!, bound: *const Bound!, decisions: (*const Decisions!)?, e: ExprId): OwnRequire? {
    const text = TextView.of(hir, bound, decisions);
    return followToOwnRequire(text, e, StepsLeft.all());
}
fn findExportOfModule(hir: *const HirFile!, bound: *const Bound!, e: ExprId, is_target_module: *const fn (Atom) bool, ): Atom? {
    const clean = followSettledBindings(hir, bound, e);
    if (sym := settledSymbol(hir, bound, clean)) {
        if (imp := findImportedExport(bound, sym)) { if (is_target_module(imp.specifier)) { return imp.export_name; } }
    }
    if (mk := unsafe { hir.memberKey(clean) }) {
        switch (mk.key) {
            .name nm => {
                const obj = followSettledBindings(hir, bound, mk.object);
                if (sym := settledSymbol(hir, bound, obj)) {
                    if (imp := findImportedExport(bound, sym)) { if (is_target_module(imp.specifier) && imp.export_name == null) { return nm; } }
                }
            }
            else => {},
        }
    }
    return null;
}
fn findMembersBelowModule(
    hir: *const HirFile!, bound: *const Bound!, e: ExprId,
    is_target_module: *const fn (Atom) bool,
): List<Atom>? {
    let out = List<Atom>{}; let cur = unsafe { hir.skipTypeAssertions(e) }; let depth: u32 = 0;
    while (depth < 16) : (depth += 1) {
        if (sym := settledSymbol(hir, bound, cur)) {
            if (imp := findImportedExport(bound, sym)) {
                if (is_target_module(imp.specifier)) { if (exp := imp.export_name) out.push(exp); return out; }
            }
        }
        if (mk := unsafe { hir.memberKey(cur) }) {
            switch (mk.key) { .name nm => { out.push(nm); cur = unsafe { hir.skipTypeAssertions(mk.object) }; } else => break, }
        } else { break; }
    }
    out.~init();
    return null;
}
// ───────────────────────────── Alternatives & Texts Support ─────────────────────────────
pub enum Folder: u8 { OfFile, WorkingDirectory, }
pub union(enum) FoundForm {
    written: void, from_own_directory: void, resolved: ResolvedForm,
    fn isFromOwnDirectory(): bool { switch (_) { .from_own_directory => return true, else => return false } }
    fn isResolved(): bool { switch (_) { .resolved => return true, else => return false } }
    fn isUrlFromOwnFile(): bool { switch (_) { .resolved rf => return rf == .Url || rf == .UrlObject, else => return false, } }
}
pub enum UnknownValues: u8 { Reject, Skip, }
pub struct Found {
    alternatives: List<ImportSpecifier> = List<ImportSpecifier>{}, form: FoundForm = FoundForm{ .written = {} },
    is_from_data_file: bool = false,
    ~init() { _.alternatives.~init(); }
}
pub struct WrittenNames {
    exported: List<Atom> = List<Atom>{},
    ~init() { _.exported.~init(); }
}
pub struct FindingsOfFile { count: usize = 0, }
pub struct AtomPair { first: Atom = 0, second: Atom = 0, }
pub struct AskedOfDataFiles {
    queries: List<AtomPair> = List<AtomPair>{},
    fn take(*_): List<AtomPair> { return _.queries.takeAll(); }
    ~init() { _.queries.~init(); }
}
pub struct AskedOfOwnExports {
    queries: List<Atom> = List<Atom>{},
    fn take(*_): List<Atom> { return _.queries.takeAll(); }
    ~init() { _.queries.~init(); }
}
pub struct PathAroundParam {
    mention: ExprId = NONE_ID, start: ByteBuf = ByteBuf{}, end: ByteBuf = ByteBuf{}, starts_at_own_directory: bool = false,
    ~init() { _.start.~init(); _.end.~init(); }
}
pub struct ParamLocation { function_sym: SymbolId = NONE_ID, place: usize = 0, }
pub struct ModuleRelativeReads {
    paths: List<Atom> = List<Atom>{}, below_working_folder: List<Atom> = List<Atom>{}, patterns: List<AtomPair> = List<AtomPair>{},
    open_parameters: List<ParamId> = List<ParamId>{},
    ~init() { _.paths.~init(); _.below_working_folder.~init(); _.patterns.~init(); _.open_parameters.~init(); }
}
pub struct ExecutedEntry {
    operand: ExprId = NONE_ID, paths: List<Atom> = List<Atom>{}, is_exact: bool = false,
    ~init() { _.paths.~init(); }
}
pub struct TextsOfFile {
    own_path_queries: List<AtomPair> = List<AtomPair>{},
    fn findKnownLoadNames(argument: ExprId): List<Atom> { * = argument; return List<Atom>{}; }
    fn isWrittenAlone(made: ExprId): bool { * = made; return false; }
    fn findModuleRelativeReads(operand: ExprId): ModuleRelativeReads { * = operand; return ModuleRelativeReads{}; }
    fn isPathFullyKnown(operand: ExprId): bool { * = operand; return true; }
    fn findFunctionOf(param: ParamId): SymbolId? { * = param; return null; }
    fn findCallerRelativeReads(operand: ExprId, param: ParamId, access: PathAccess): List<CallerRelativeRead> {
        * = operand; * = param; * = access;
        return List<CallerRelativeRead>{};
    }
    fn findFilesNamed(operand: ExprId): List<Atom> { * = operand; return List<Atom>{}; }
    fn findModuleRelativeElements(list_expr: ExprId): List<Atom> { * = list_expr; return List<Atom>{}; }
    fn takeOwnPathQueries(*_): List<AtomPair> { return _.own_path_queries.takeAll(); }
    ~init() { _.own_path_queries.~init(); }
}
fn findAlternatives(
    inputs: ScanInputs, written_names: *const WrittenNames!, asked: *const AskedOfDataFiles!, e: ExprId, folder: Folder,
): Found? {
    * = written_names; * = asked; * = folder;
    const clean = unsafe { inputs.hir.skipTypeAssertions(e) };
    if (k := exprKind(inputs.hir, clean)) {
        switch (k) {
            .string_lit atom => {
                let f = Found{ form: FoundForm{ .written = {} }, is_from_data_file: false };
                f.alternatives.push(ImportSpecifier{ .constant = atom });
                return f;
            }
            else => {},
        }
    }
    return null;
}
fn findElementsOfListThatNothingChanges(inputs: ScanInputs, list_expr: ExprId): IdList? {
    const clean = unsafe { inputs.hir.skipTypeAssertions(list_expr) };
    if (k := exprKind(inputs.hir, clean)) { switch (k) { .array elems => return elems, else => return null, } }
    return null;
}
fn findNamesAsWritten(inputs: ScanInputs, e: ExprId): List<Atom> {
    let out = List<Atom>{};
    const clean = unsafe { inputs.hir.skipTypeAssertions(e) };
    if (k := exprKind(inputs.hir, clean)) { switch (k) { .string_lit atom => out.push(atom), else => {}, } }
    return out;
}
fn findTextsOfKey(inputs: ScanInputs, key: ExprId): List<ImportSpecifier>? {
    const clean = unsafe { inputs.hir.skipTypeAssertions(key) };
    if (k := exprKind(inputs.hir, clean)) {
        switch (k) {
            .string_lit atom => { let out = List<ImportSpecifier>{}; out.push(ImportSpecifier{ .constant = atom }); return out; }
            else => {},
        }
    }
    return null;
}
fn findWorkerNames(inputs: ScanInputs, argument: ExprId, unknown_values: UnknownValues): Found? {
    * = unknown_values;
    const clean = unsafe { inputs.hir.skipTypeAssertions(argument) };
    if (k := exprKind(inputs.hir, clean)) {
        switch (k) {
            .string_lit atom => {
                let f = Found{ form: FoundForm{ .written = {} }, is_from_data_file: false };
                f.alternatives.push(ImportSpecifier{ .constant = atom });
                return f;
            }
            else => {},
        }
    }
    return null;
}
fn namesOwnUrl(hir: *const HirFile!, bound: *const Bound!, e: ExprId): bool {
    const clean = unsafe { hir.skipTypeAssertions(e) };
    if (mk := unsafe { hir.memberKey(clean) }) {
        const obj = unsafe { hir.skipTypeAssertions(mk.object) };
        if (k := exprKind(hir, obj)) { switch (k) { .import_meta => return true, else => return false, } }
    }
    * = bound;
    return false;
}
fn writesUrlPath(inputs: ScanInputs, name: ExprId): bool { * = inputs; * = name; return false; }
fn isRelativePath(path: []const u8): bool {
    return csBytesHasPrefix(path, "./")
        || csBytesHasPrefix(path, "../")
        || csBytesHasPrefix(path, ".\\")
        || csBytesHasPrefix(path, "..\\");
}
fn findPathAroundParameter(inputs: ScanInputs, operand: ExprId): PathAroundParam? { * = inputs; * = operand; return null; }
fn findParameterNamed(hir: *const HirFile!, bound: *const Bound!, mention: ExprId): ParamLocation? {
    * = hir; * = bound; * = mention;
    return null;
}
fn findNamesExportedFor(hir: *const HirFile!, bound: *const Bound!, function_sym: SymbolId): List<Atom> {
    * = hir; * = bound; * = function_sym;
    return List<Atom>{};
}
fn findFilePathOperands(inputs: ScanInputs, callee: ExprId, args: IdList): NamedOperands? { * = inputs; * = callee; * = args; return null; }
pub struct WalkedList { list_expr: ExprId = NONE_ID, access: PathAccess = .Contents, }
fn findListIteratedByRead(inputs: ScanInputs, callee: ExprId, args: IdList): WalkedList? { * = inputs; * = callee; * = args; return null; }
fn findDatabaseRead(inputs: ScanInputs, call: ExprId): ExprId? { * = inputs; * = call; return null; }
fn collectCandidates(inputs: ScanInputs, call: ExprId, candidates: *List<Candidate>, created_operands: *List<ExprId>) {
    * = inputs; * = call; * = candidates; * = created_operands;
}
fn isPathKeptForLater(inputs: ScanInputs, call: ExprId): bool { * = inputs; * = call; return false; }
fn findPathsCreated(inputs: ScanInputs, texts: *TextsOfFile, operand: ExprId, paths_created: *List<Atom>) {
    * = inputs; * = texts; * = operand; * = paths_created;
}
fn findNamedPaths(inputs: ScanInputs, texts: *TextsOfFile, candidate: Candidate, named_paths: *List<NamedPath>) {
    * = inputs; * = texts; * = candidate; * = named_paths;
}
fn addForwardingFunctions(inputs: ScanInputs, texts: *TextsOfFile, reading_functions: *List<SymbolId>) {
    * = inputs; * = texts; * = reading_functions;
}
// ───────────────────────────── Call Form & Call Site Analysis ─────────────────────────────
pub fn callSiteKind(hir: *const HirFile!, bound: *const Bound!, call: ExprId): ImportSiteKind? {
    const form = findCallForm(hir, call) ?? return null;
    if (site := findCallSite(TextView.of(hir, bound, null), call, form, StepsLeft.all())) { return site.kind; }
    return null;
}
pub fn callSiteArguments(hir: *const HirFile!, bound: *const Bound!, call: ExprId): IdList? {
    const form = findCallForm(hir, call) ?? return null;
    if (site := findCallSite(TextView.of(hir, bound, null), call, form, StepsLeft.all())) { return site.args; }
    return null;
}
pub fn findRequestOfExports(text: TextView, call: ExprId, left: StepsLeft): ExprId? {
    const form = findCallForm(text.hir, call) ?? return null;
    const site = findCallSite(text, call, form, left) ?? return null;
    switch (form) {
        .call c => { if (hasFixedCallee(text, c.callee, site.kind, left)) { return unsafe { text.hir.firstId(site.args) }; } return null; }
        else => return null,
    }
}
fn hasFixedCallee(text: TextView, callee_in: ExprId, kind: ImportSiteKind, left_in: StepsLeft): bool {
    const hir = text.hir; const bound = text.bound; const left = left_in.withoutChoices();
    const callee = unsafe { hir.skipTypeAssertions(callee_in) };
    const holds_require = !mayBeModified(bound, .Require);
    switch (kind) {
        .require => {
            if (own_req := followToOwnRequire(text, callee, left)) {
                switch (own_req) {
                    .of_file => { return holds_require && (isFreeCommonJs(hir, bound, callee, .Require) || !redeclaresModule(bound)); }
                    .made, .made_for_path, .of_other_file, .made_in_other_file => return true,
                    .made_for_choice => return false,
                }
            } else {
                if (mk := unsafe { hir.memberKey(callee) }) {
                    switch (mk.key) { .name nm => { if (nm == KNOWN_REQUIRE) return holds_require; } else => {}, }
                    const obj = unsafe { hir.skipTypeAssertions(mk.object) };
                    return isFreeCommonJs(hir, bound, obj, .Require)
                        && holds_require
                        && !mayRequireGetMembers(bound);
                }
                return false;
            }
        }
        .import_meta_require => return !unsafe { bound.importMetaMayBeModified() },
        .get_builtin_module => {
            if (!left.passes_get_builtin_module) return false;
            if (mk := unsafe { hir.memberKey(callee) }) {
                const globals: [1]Atom = [KNOWN_GLOBAL_THIS];
                const obj = unsafe { hir.skipTypeAssertions(mk.object) };
                return isProcess(hir, bound, obj, globals[0..1]);
            }
            return false;
        }
        else => return false,
    }
}
pub fn exprKind(hir: *const HirFile!, e: ExprId): ExprKind? { if (node := unsafe { hir.getExpr(e) }) return node.kind; return null; }
pub struct CallFormCall { callee: ExprId = NONE_ID, args: IdList = IdList{}, }
pub union(enum) CallForm { import_call: IdList, call: CallFormCall, }
pub fn findCallForm(hir: *const HirFile!, e: ExprId): CallForm? {
    const k = exprKind(hir, e) ?? return null;
    switch (k) {
        .import_call args => return CallForm{ .import_call = args },
        .call cid => {
            const c = unsafe { hir.calls.get(cid as usize) };
            return CallForm{ .call = CallFormCall{ callee: c.callee, args: c.args } };
        }
        else => return null,
    }
}
pub enum RequireCallForm: u8 { Direct, Call, Apply, }
pub struct RequireCall { require: ExprId = NONE_ID, form: RequireCallForm = .Direct, args: IdList = IdList{}, }
pub fn findRequireCall(
    hir: *const HirFile!, bound: *const Bound!, decisions: (*const Decisions!)?, callee: ExprId, args: IdList,
): RequireCall? { const text = TextView.of(hir, bound, decisions); return followToRequireCall(text, callee, args, StepsLeft.all()); }
fn isHoleOrSpread(hir: *const HirFile!, element: ExprId): bool {
    if (k := exprKind(hir, element)) { switch (k) { .missing, .spread => return true, else => return false, } }
    return true;
}
fn followToRequireCall(text: TextView, callee_in: ExprId, args: IdList, left: StepsLeft): RequireCall? {
    const hir = text.hir;
    const callee = unsafe { hir.skipTypeAssertions(callee_in) };
    if (followToOwnRequire(text, callee, left) != null) { return RequireCall{ require: callee, form: .Direct, args: args }; }
    const mk = unsafe { hir.memberKey(callee) } ?? return null;
    let name: Atom = 0;
    switch (mk.key) { .name nm => { name = nm; } else => return null, }
    const require_obj = unsafe { hir.skipTypeAssertions(mk.object) };
    const is_call = name == KNOWN_CALL && args.len() > 1;
    const is_apply = name == KNOWN_APPLY && args.len() == 2;
    if (!is_call && !is_apply) return null;
    if (followToOwnRequire(text, require_obj, left.withoutChoices()) == null) return null;
    if (is_call) { return RequireCall{require: require_obj, form: .Call, args: IdList.create(args.start + 1, args.len_val - 1), }; }
    if (is_apply) {
        const list_expr = unsafe { hir.skipTypeAssertions(hir.idAt(args, 1)) };
        const lk = exprKind(hir, list_expr) ?? return null;
        switch (lk) {
            .array elements => {
                if (elements.isEmpty()) return null;
                let i: usize = 0;
                while (i < elements.len()) : (i += 1) {
                    const elem = unsafe { hir.idAt(elements, i) };
                    if (isHoleOrSpread(hir, elem)) return null;
                }
                return RequireCall{ require: require_obj, form: .Apply, args: elements };
            }
            else => return null,
        }
    }
    return null;
}
pub struct CallSite {
    kind: ImportSiteKind = ImportSiteKind{ .require = NONE_ID }, args: IdList = IdList{}, module_require_object: ExprId? = null,
}
fn makeCallSite(kind: ImportSiteKind, args: IdList): CallSite { return CallSite{ kind: kind, args: args, module_require_object: null }; }
fn findCallSite(text: TextView, call: ExprId, form: CallForm, left: StepsLeft): CallSite? {
    const hir = text.hir; const bound = text.bound; let callee_raw: ExprId = NONE_ID; let args = IdList{};
    switch (form) {
        .import_call a => return makeCallSite(ImportSiteKind{ .import_call = call }, a),
        .call c => { callee_raw = c.callee; args = c.args; }
    }
    if (args.isEmpty()) return null;
    const callee = unsafe { hir.skipTypeAssertions(callee_raw) };
    if (found := followToRequireCall(text, callee, args, left)) {
        return CallSite{
            kind: ImportSiteKind{ .require = call }, args: found.args,
            module_require_object: findModulePrintedAsRequire(hir, bound, callee),
        };
    }
    if (holdsImportMetaRequire(hir, bound, callee)) { return makeCallSite(ImportSiteKind{ .import_meta_require = call }, args); }
    const mk = unsafe { hir.memberKey(callee) } ?? return null;
    let name: Atom = 0;
    switch (mk.key) { .name nm => { name = nm; } else => return null, }
    const object = unsafe { hir.skipTypeAssertions(mk.object) };
    let is_import_meta = false;
    if (ok := exprKind(hir, object)) { switch (ok) { .import_meta => { is_import_meta = true; } else => {} } }
    if (name == KNOWN_REQUIRE) {
        if (is_import_meta) return makeCallSite(ImportSiteKind{ .import_meta_require = call }, args);
        if (isFreeCommonJs(hir, bound, object, .Module)) { return makeCallSite(ImportSiteKind{ .require = call }, args); }
        return null;
    }
    if (name == KNOWN_RESOLVE) {
        if (is_import_meta) return makeCallSite(ImportSiteKind{ .import_meta_resolve = call }, args);
        if (followToOwnRequire(text, object, left.withoutChoices()) != null) {
            return makeCallSite(ImportSiteKind{ .require_resolve = call }, args);
        }
        return null;
    }
    if (name == KNOWN_GET_BUILTIN_MODULE) {
        const globals: [2]Atom = [KNOWN_GLOBAL_THIS, KNOWN_GLOBAL];
        if (isProcess(hir, bound, object, globals[0..2])) { return makeCallSite(ImportSiteKind{ .get_builtin_module = call }, args); }
        return null;
    }
    let is_written_out = false;
    if (ak := exprKind(hir, unsafe { hir.idAt(args, 0) })) { switch (ak) { .string_lit => { is_written_out = true; } else => {} } }
    if (isMockModule(hir, bound, object, name) || (is_written_out && isModuleOfPlugin(hir, bound, object, name))) {
        return makeCallSite(ImportSiteKind{ .mock_module = call }, args);
    }
    if (name == KNOWN_IMPORT_ACTUAL || name == KNOWN_IMPORT_MOCK) {
        const runners: [2]Atom = [KNOWN_VI, KNOWN_VITEST];
        if (mayBeExportOfTestRunner(hir, bound, object, runners[0..2])) {
            return makeCallSite(ImportSiteKind{ .import_by_test_runner = call }, args);
        }
    }
    if (name == KNOWN_REQUIRE_ACTUAL || name == KNOWN_REQUIRE_MOCK || name == KNOWN_CREATE_MOCK_FROM_MODULE) {
        const jest_arr: [1]Atom = [KNOWN_JEST];
        if (mayBeExportOfTestRunner(hir, bound, object, jest_arr[0..1])) {
            return makeCallSite(ImportSiteKind{ .require_by_test_runner = call }, args);
        }
    }
    return null;
}
pub fn isModuleCallOfPlugin(hir: *const HirFile!, bound: *const Bound!, call: ExprId): bool {
    const k = exprKind(hir, call) ?? return false;
    switch (k) {
        .call cid => {
            const callee = unsafe { hir.skipTypeAssertions(hir.calls.get(cid as usize).callee) };
            if (mk := unsafe { hir.memberKey(callee) }) {
                switch (mk.key) {
                    .name nm => { const obj = unsafe { hir.skipTypeAssertions(mk.object) }; return isModuleOfPlugin(hir, bound, obj, nm); }
                    else => return false,
                }
            }
            return false;
        }
        else => return false,
    }
}
fn isModuleOfPlugin(hir: *const HirFile!, bound: *const Bound!, object: ExprId, name: Atom): bool {
    if (name != KNOWN_MODULE) return false;
    const sym = settledSymbol(hir, bound, object) ?? return false;
    const decls = unsafe { bound.symbolDecls(sym) }; let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        switch (decls[i]) {
            .param pattern => {
                if ((pattern as usize) >= unsafe { bound.pat_parents.len() }) continue;
                switch (unsafe { bound.pat_parents.get(pattern as usize) }) {
                    .param parameter => {
                        if ((parameter as usize) >= unsafe { bound.param_fn.len() }) continue;
                        const fn_id = unsafe { bound.param_fn.get(parameter as usize) };
                        if ((fn_id as usize) >= unsafe { bound.fns.len() }) continue;
                        switch (unsafe { bound.fns.get(fn_id as usize).owner }) {
                            .expr val => {
                                const first_param = unsafe { hir.firstId(hir.fns.get(fn_id as usize).params) };
                                if (first_param == parameter) {
                                    switch (unsafe { bound.parentOfExpr(val) }) {
                                        .prop pid => {
                                            const pk = unsafe { hir.props.get(pid as usize).key };
                                            if (pk.eql(PropKey{ .name = KNOWN_SETUP })) return true;
                                        }
                                        else => {},
                                    }
                                }
                            }
                            else => {},
                        }
                    }
                    else => {},
                }
            }
            else => {},
        }
    }
    return false;
}
fn isMockModule(hir: *const HirFile!, bound: *const Bound!, object: ExprId, name: Atom): bool {
    if (name == KNOWN_MODULE) { const h: [1]Atom = [KNOWN_MOCK]; return mayBeExportOfTestRunner(hir, bound, object, h[0..1]); }
    if (name == KNOWN_MOCK || name == KNOWN_DO_MOCK) {
        const h: [3]Atom = [KNOWN_JEST, KNOWN_VI, KNOWN_VITEST];
        return mayBeExportOfTestRunner(hir, bound, object, h[0..3]);
    }
    return false;
}
fn isTestRunnerSpecifier(specifier: Atom): bool {
    return specifier == KNOWN_BUN_TEST || specifier == KNOWN_JEST_GLOBALS || specifier == KNOWN_VITEST;
}
fn isNameThatTranspilerKnows(hir: *const HirFile!, bound: *const Bound!, object: ExprId, holders: []const Atom): bool {
    const k = exprKind(hir, object) ?? return false;
    switch (k) {
        .ident => {
            if (sym := settledSymbol(hir, bound, object)) {
                if (imp := findImportedExport(bound, sym)) {
                    if (exp := imp.export_name) { return isTestRunnerSpecifier(imp.specifier) && atomInSlice(exp, holders); }
                }
            }
            return false;
        }
        .cond br_idx => {
            const br = unsafe { hir.branches(br_idx) };
            return isFreeName(hir, bound, br.yes, holders)
                && mayBeExportOfTestRunner(hir, bound, object, holders);
        }
        else => return false,
    }
}
fn readsFrameOfCaller(hir: *const HirFile!, bound: *const Bound!, call_id: CallId): bool {
    const callee = unsafe { hir.skipTypeAssertions(hir.calls.get(call_id as usize).callee) };
    const mk = unsafe { hir.memberKey(callee) } ?? return false;
    let name: Atom = 0;
    switch (mk.key) { .name nm => { name = nm; } else => return false, }
    if (name == KNOWN_TO_MATCH_INLINE_SNAPSHOT || name == KNOWN_TO_THROW_ERROR_MATCHING_INLINE_SNAPSHOT) { return true; }
    const obj = unsafe { hir.skipTypeAssertions(mk.object) };
    if (name == KNOWN_MOCK || name == KNOWN_DO_MOCK || name == KNOWN_UNMOCK) {
        const h: [3]Atom = [KNOWN_VI, KNOWN_VITEST, KNOWN_JEST];
        return isNameThatTranspilerKnows(hir, bound, obj, h[0..3]);
    }
    if (name == KNOWN_DO_UNMOCK || name == KNOWN_IMPORT_ACTUAL || name == KNOWN_IMPORT_MOCK) {
        const h: [2]Atom = [KNOWN_VI, KNOWN_VITEST];
        return isNameThatTranspilerKnows(hir, bound, obj, h[0..2]);
    }
    if (name == KNOWN_DONT_MOCK || name == KNOWN_REQUIRE_ACTUAL || name == KNOWN_REQUIRE_MOCK || name == KNOWN_CREATE_MOCK_FROM_MODULE) {
        const h: [1]Atom = [KNOWN_JEST];
        return isNameThatTranspilerKnows(hir, bound, obj, h[0..1]);
    }
    return false;
}
pub fn endsInCallThatReadsFrameOfCaller(hir: *const HirFile!, bound: *const Bound!, value: ExprId): bool {
    const clean = unsafe { hir.skipTypeAssertions(value) }; const k = exprKind(hir, clean) ?? return false;
    switch (k) {
        .call cid => return readsFrameOfCaller(hir, bound, cid),
        .cond br_idx => {
            const br = unsafe { hir.branches(br_idx) };
            return endsInCallThatReadsFrameOfCaller(hir, bound, br.yes)
                || endsInCallThatReadsFrameOfCaller(hir, bound, br.no);
        }
        .binary bin => {
            if (bin.op == .Comma || bin.op == .And || bin.op == .Or || bin.op == .Nullish) {
                return endsInCallThatReadsFrameOfCaller(hir, bound, bin.right);
            }
            return false;
        }
        else => return false,
    }
}
fn isHolderMembers(members: []const Atom, holders: []const Atom): bool { return members.len == 1 && atomInSlice(members[0], holders); }
fn isExportOfTestRunner(hir: *const HirFile!, bound: *const Bound!, object_in: ExprId, holders: []const Atom): bool {
    let object = findReceiverOfFirstMethod(hir, object_in) ?? return false;
    if (sym := settledSymbol(hir, bound, object)) {
        const imp = findImportedExport(bound, sym) ?? findRequiredExport(hir, bound, sym);
        if (found := imp) {
            if (exp := found.export_name) { if (isTestRunnerSpecifier(found.specifier) && atomInSlice(exp, holders)) { return true; } }
        }
    }
    if (direct := findMembersBelowModule(hir, bound, object, &isTestRunnerSpecifier)) {
        const matched = isHolderMembers(direct.slice(), holders);
        if (matched) return true;
    }
    let members = List<Atom>{}; let guard: u32 = 0;
    while (guard < 32) : (guard += 1) {
        if (mk := unsafe { hir.memberKey(object) }) {
            switch (mk.key) { .name nm => { members.push(nm); object = unsafe { hir.skipTypeAssertions(mk.object) }; } else => break, }
        } else { break; }
    }
    const sym = settledSymbol(hir, bound, object) ?? return false;
    let source: ExprId = NONE_ID;
    switch (unsafe { bound.bindingInitializer(sym) }) {
        .expression src => { source = src; }
        .pattern_property pp => {
            let idx = pp.path_len;
            while (idx > 0) {
                idx -= 1;
                const atom_idx = (pp.path_start + idx) as usize;
                if (atom_idx < unsafe { bound.path_atom_pool.len() }) { members.push(unsafe { bound.path_atom_pool.get(atom_idx) }); }
            }
            source = pp.source;
        }
        else => return false,
    }
    if (below := findMembersBelowModule(hir, bound, source, &isTestRunnerSpecifier)) {
        members.extendSlice(below.slice());
        return isHolderMembers(members.slice(), holders);
    }
    return false;
}
fn findReceiverOfFirstMethod(hir: *const HirFile!, object_in: ExprId): ExprId? {
    let object = object_in; let guard: u32 = 0;
    while (guard < 32) : (guard += 1) {
        if (k := exprKind(hir, object)) {
            switch (k) {
                .call cid => {
                    const callee = unsafe { hir.skipTypeAssertions(hir.calls.get(cid as usize).callee) };
                    const mk = unsafe { hir.memberKey(callee) } ?? return null;
                    switch (mk.key) { .name => { object = unsafe { hir.skipTypeAssertions(mk.object) }; } else => return null, }
                }
                else => return object,
            }
        } else { return object; }
    }
    return object;
}
fn findRequiredExport(hir: *const HirFile!, bound: *const Bound!, sym: SymbolId): ImportedExport? {
    const decls = unsafe { bound.symbolDecls(sym) }; let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        let pat_name: PatId = NONE_ID;
        switch (decls[i]) { .var_decl p => { pat_name = p; } .require_decl p => { pat_name = p; } else => continue, }
        if ((pat_name as usize) >= unsafe { bound.pat_parents.len() }) continue;
        let names_pat: PatId = NONE_ID; let prop_id: PropId = NONE_ID;
        switch (unsafe { bound.pat_parents.get(pat_name as usize) }) {
            .prop pp => { names_pat = pp.names; prop_id = pp.property; }
            else => continue,
        }
        if ((names_pat as usize) >= unsafe { bound.pat_parents.len() }) continue;
        let declarator: DeclId = NONE_ID;
        switch (unsafe { bound.pat_parents.get(names_pat as usize) }) { .var_decl d => { declarator = d; } else => continue, }
        const property = unsafe { hir.props.get(prop_id as usize) };
        let export_atom: Atom = 0;
        switch (property.key) { .name nm => { export_atom = nm; } else => continue, }
        if (property.is_rest || property.default_expr != NONE_ID) continue;
        const loaded = unsafe { hir.skipTypeAssertions(hir.vars.get(declarator as usize).init_expr) };
        const form = findCallForm(hir, loaded) ?? continue; let callee_raw: ExprId = NONE_ID; let raw_args = IdList{};
        switch (form) { .call c => { callee_raw = c.callee; raw_args = c.args; } else => continue, }
        const callee = unsafe { hir.skipTypeAssertions(callee_raw) };
        const text = TextView.of(hir, bound, null); let req_args = IdList{};
        if (found := followToRequireCall(text, callee, raw_args, StepsLeft.all())) {
            req_args = found.args;
        } else if (holdsImportMetaRequire(hir, bound, callee)) { req_args = raw_args; } else { continue; }
        if (req_args.isEmpty()) continue;
        const first_arg = unsafe { hir.skipTypeAssertions(hir.idAt(req_args, 0)) };
        if (ak := exprKind(hir, first_arg)) {
            switch (ak) { .string_lit spec => return ImportedExport{ specifier: spec, export_name: export_atom }, else => {}, }
        }
    }
    return null;
}
fn mayBeExportOfTestRunner(hir: *const HirFile!, bound: *const Bound!, object_in: ExprId, holders: []const Atom): bool {
    if (isExportOfTestRunner(hir, bound, object_in, holders)) return true;
    const object = findReceiverOfFirstMethod(hir, object_in) ?? return false;
    if (k := exprKind(hir, object)) {
        switch (k) {
            .cond br_idx => {
                const br = unsafe { hir.branches(br_idx) };
                if (mayBeExportOfTestRunner(hir, bound, unsafe { hir.skipTypeAssertions(br.yes) }, holders)) return true;
                return mayBeExportOfTestRunner(hir, bound, unsafe { hir.skipTypeAssertions(br.no) }, holders);
            }
            else => {},
        }
    }
    const sym = settledSymbol(hir, bound, object) ?? return false;
    const decls = unsafe { bound.symbolDecls(sym) }; let i: usize = 0;
    while (i < decls.len) : (i += 1) {
        switch (decls[i]) {
            .var_decl pattern => {
                if ((pattern as usize) >= unsafe { bound.pat_parents.len() }) continue;
                switch (unsafe { bound.pat_parents.get(pattern as usize) }) {
                    .prop pp => {
                        const def_expr = unsafe { hir.props.get(pp.property as usize).default_expr };
                        if (def_expr != NONE_ID && isExportOfTestRunner(hir, bound, unsafe { hir.skipTypeAssertions(def_expr) }, holders)) {
                            return true;
                        }
                    }
                    else => {},
                }
            }
            else => {},
        }
    }
    return false;
}
pub fn isFreeName(hir: *const HirFile!, bound: *const Bound!, e: ExprId, names: []const Atom): bool {
    const k = exprKind(hir, e) ?? return false;
    switch (k) {
        .ident nm => { return atomInSlice(nm, names) && unsafe { bound.binding(e).isFree() } && unsafe { bound.dynamicLookupScope(e) == null }; }
        else => return false,
    }
}
pub fn isProcess(hir: *const HirFile!, bound: *const Bound!, e_in: ExprId, global_objects: []const Atom): bool {
    const e = followSettledBindings(hir, bound, e_in); const proc_arr: [1]Atom = [KNOWN_PROCESS];
    if (isFreeName(hir, bound, e, proc_arr[0..1])) return true;
    if (sym := settledSymbol(hir, bound, e)) {
        if (imp := findImportedExport(bound, sym)) {
            if (imp.export_name == null) { return imp.specifier == KNOWN_PROCESS || imp.specifier == KNOWN_NODE_PROCESS; }
        }
    }
    if (mk := unsafe { hir.memberKey(e) }) {
        switch (mk.key) {
            .name nm => {
                if (nm == KNOWN_PROCESS) {
                    const obj = followSettledBindings(hir, bound, mk.object);
                    return isFreeName(hir, bound, obj, global_objects);
                }
            }
            else => {},
        }
    }
    return false;
}
pub fn isInWithScope(bound: *const Bound!, ident: ExprId): bool {
    let scope = unsafe { bound.dynamicLookupScope(ident) }; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        if (at := scope) {
            const idx = at as usize;
            if (idx >= unsafe { bound.scopes.len() }) return false;
            const data = unsafe { bound.scopes.get(idx) };
            if (data.kind == .With) return true;
            if (data.parent == NONE_ID) return false;
            scope = data.parent;
        } else { return false; }
    }
    return false;
}
pub fn isFreeCommonJs(hir: *const HirFile!, bound: *const Bound!, e: ExprId, variable: CommonJsVariable): bool {
    const k = exprKind(hir, e) ?? return false;
    switch (k) { .ident => { return unsafe { bound.binding(e).isCommonJs(variable) } && !isInWithScope(bound, e); } else => return false, }
}
pub fn findModulePrintedAsRequire(hir: *const HirFile!, bound: *const Bound!, access: ExprId): ExprId? {
    const mk = unsafe { hir.memberKey(access) } ?? return null;
    switch (mk.key) { .name nm => { if (nm != KNOWN_REQUIRE) return null; } else => return null, }
    const module_expr = unsafe { hir.skipTypeAssertions(mk.object) };
    const is_link = (unsafe { hir.exprFlags(access) } & EXPR_FLAG_OPTIONAL_CHAIN_LINK) != 0;
    if (is_link || !isFreeCommonJs(hir, bound, module_expr, .Module)) return null;
    let callee = access; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        switch (unsafe { bound.parentOfExpr(callee) }) {
            .expr parent => {
                const pk = exprKind(hir, parent) ?? return null;
                switch (pk) {
                    .call cid => { if (unsafe { hir.calls.get(cid as usize).callee } == callee) return module_expr; return null; }
                    else => { if (unsafe { hir.typeAssertionOperand(parent) } != null) { callee = parent; } else { return null; } }
                }
            }
            else => return null,
        }
    }
    return null;
}
pub fn isLinkedByBundler(hir: *const HirFile!, bound: *const Bound!, site: ImportSiteKind): bool {
    let call_expr: ExprId = NONE_ID;
    switch (site) { .import_meta_require => return false, .require c => { call_expr = c; } else => return true, }
    const k = exprKind(hir, call_expr) ?? return false;
    switch (k) {
        .call cid => {
            const c = unsafe { hir.calls.get(cid as usize) };
            const callee = unsafe { hir.skipTypeAssertions(c.callee) };
            return c.args.len() == 1
                && (isFreeCommonJs(hir, bound, callee, .Require)
                    || findModulePrintedAsRequire(hir, bound, callee) != null);
        }
        else => return false,
    }
}
pub fn isNameReadByTranspiler(
    hir: *const HirFile!, bound: *const Bound!, decisions: *const Decisions!, site: ImportSiteKind,
): bool {
    let call_expr: ExprId = NONE_ID;
    switch (site) { .import_meta_require, .get_builtin_module => return false, .require c => { call_expr = c; } else => return true, }
    const form = findCallForm(hir, call_expr) ?? return false;
    switch (form) {
        .call c => {
            if (c.args.len() != 1) return false;
            const text = TextView.of(hir, bound, decisions);
            if (own_req := followToOwnRequire(text, c.callee, StepsLeft.all().withoutChoices())) { return own_req.isOfFile(); }
            return false;
        }
        else => return false,
    }
}
pub fn isNameWrittenOut(hir: *const HirFile!, name_in: ExprId): bool {
    let name = name_in; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        const clean = unsafe { hir.skipTypeAssertions(name) }; const k = exprKind(hir, clean) ?? return false;
        switch (k) {
            .string_lit => return true,
            .template exprs => return exprs.isEmpty(),
            .binary bin => { if (bin.op == .Add && isNameWrittenOut(hir, bin.right)) { name = bin.left; } else { return false; } }
            .cond br_idx => { const br = unsafe { hir.branches(br_idx) }; if (!isNameWrittenOut(hir, br.yes)) return false; name = br.no; }
            else => return false,
        }
    }
    return false;
}
// ───────────────────────────── Resolve-From & Listed Folders ─────────────────────────────
pub struct ExprAtomPair { expr: ExprId = NONE_ID, atom: Atom = 0, }
pub struct ExprResolvedFormPair { expr: ExprId = NONE_ID, form: ResolvedForm = .Path, }
pub struct ExprAtomAtomTriple { expr: ExprId = NONE_ID, first: Atom = 0, second: Atom = 0, }
pub struct DataFileNameEntry { atom: Atom = 0, expr: ExprId = NONE_ID, is_written: bool = false, }
pub struct ListedFolderEntry { name: Atom = 0, folder: Atom = 0, node: ExprId = NONE_ID, }
pub struct CacheKeyEntry { expr: ExprId = NONE_ID, specifier: ImportSpecifier = ImportSpecifier{ .unknown = {} }, }
pub struct OtherFileRequireEntry { site_index: u32 = 0, from: ResolvedFrom = ResolvedFrom{ .file_path = 0 }, }
pub union(enum) ReadPathResult { ok: ResolvedFrom?, unread: void, }
fn readPathGivenToCreateRequire(
    inputs: ScanInputs, written_names: *const WrittenNames!, given: ExprId, paths_read: *List<ExprAtomPair>,
): ReadPathResult {
    const asked = AskedOfDataFiles{};
    const found_opt = findAlternatives(inputs, written_names, unsafe { &asked }, given, .OfFile);
    const found = found_opt ?? return ReadPathResult{ .unread = {} };
    const is_url_from_own_file = found.form.isUrlFromOwnFile();
    if (found.alternatives.len() != 1 || !(found.form.isFromOwnDirectory() || is_url_from_own_file) || found.is_from_data_file) {
        return ReadPathResult{ .unread = {} };
    }
    let path_atom: Atom = 0;
    switch (found.alternatives.get(0)) { .constant a => { path_atom = a; } else => return ReadPathResult{ .unread = {} }, }
    let from_own_folder = path_atom;
    const raw_bytes = unsafe { inputs.atoms.bytes(path_atom) };
    if (is_url_from_own_file && csBytesHasPrefix(raw_bytes, "../")) {
        let joined = ByteBuf.fromSlice("./");
        joined.appendSlice(raw_bytes);
        from_own_folder = unsafe { inputs.atoms.intern(joined.slice()) };
    }
    const text = unsafe { inputs.atoms.bytes(from_own_folder) };
    const below_opt = csBytesStripPrefix(text, "./");
    if (below := below_opt) {
        const last = csAfterLastChar(below, '/');
        if (csBytesEql(last, ".") || csBytesEql(last, "..")) { return ReadPathResult{ .unread = {} }; }
        paths_read.push(ExprAtomPair{ expr: given, atom: from_own_folder });
        if (last.len == below.len) { return ReadPathResult{ .ok = null }; }
        return ReadPathResult{ .ok = ResolvedFrom{ .path_from_own_folder = from_own_folder } };
    } else {
        paths_read.push(ExprAtomPair{ expr: given, atom: from_own_folder });
        return ReadPathResult{ .ok = ResolvedFrom{ .path_from_own_folder = from_own_folder } };
    }
}
fn findPathToResolveFrom(
    inputs: ScanInputs, written_names: *const WrittenNames!, call: ExprId, starts_at_own_directory: bool,
    paths_read: *List<ExprAtomPair>,
): ReadPathResult {
    const form = findCallForm(inputs.hir, call) ?? return ReadPathResult{ .ok = null };
    let callee_raw: ExprId = NONE_ID;
    switch (form) { .call c => { callee_raw = c.callee; } else => return ReadPathResult{ .ok = null }, }
    const callee = unsafe { inputs.hir.skipTypeAssertions(callee_raw) };
    let written: [2]ExprId = [callee, NONE_ID];
    if (mk := unsafe { inputs.hir.memberKey(callee) }) { written[1] = unsafe { inputs.hir.skipTypeAssertions(mk.object) }; }
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const req = written[i];
        if (req == NONE_ID) continue;
        if (own_req := findOwnRequire(inputs.hir, inputs.bound, inputs.decisions, req)) {
            if (!starts_at_own_directory) {
                switch (own_req) {
                    .of_other_file p => return ReadPathResult{ .ok = ResolvedFrom{ .file_path = p } },
                    .made_in_other_file p => return ReadPathResult{ .ok = ResolvedFrom{ .file_path = p } },
                    .made_for_path p => return readPathGivenToCreateRequire(inputs, written_names, p, paths_read),
                    else => {},
                }
            }
        }
    }
    return ReadPathResult{ .ok = null };
}
pub union(enum) FoldersResult {
    ok: List<Atom>, unread: void,
    ~init() { switch (*_) { .ok *list => list.~init(), else => {}, } }
}
fn findFoldersListedForResolve(inputs: ScanInputs, written_names: *const WrittenNames!, arguments: IdList, ): FoldersResult {
    if (arguments.len() < 2) return FoldersResult{ .ok = List<Atom>{} };
    const options = unsafe { inputs.hir.skipTypeAssertions(inputs.hir.idAt(arguments, 1)) };
    if (isNothing(inputs.hir, inputs.bound, options)) return FoldersResult{ .ok = List<Atom>{} };
    const ok_kind = exprKind(inputs.hir, options) ?? return FoldersResult{ .unread = {} };
    let properties = IdList{};
    switch (ok_kind) { .object props => { properties = props; } else => return FoldersResult{ .unread = {} }, }
    let i: usize = 0;
    while (i < properties.len()) : (i += 1) {
        const pid = unsafe { inputs.hir.idAt(properties, i) as usize };
        const p = unsafe { inputs.hir.props.get(pid) };
        const is_plain = p.kind == .Init || p.kind == .Shorthand;
        let is_named = false;
        switch (p.key) { .name => { is_named = true; } else => {} }
        if (!is_plain || !is_named) return FoldersResult{ .unread = {} };
    }
    const paths_atom = unsafe { inputs.atoms.intern("paths") };
    const paths_key = PropKey{ .name = paths_atom }; let found_prop: PropId? = null; let found_count: usize = 0;
    i = 0;
    while (i < properties.len()) : (i += 1) {
        const pid = unsafe { inputs.hir.idAt(properties, i) };
        if (unsafe { inputs.hir.props.get(pid as usize).key.eql(paths_key) }) { found_prop = pid; found_count += 1; }
    }
    if (found_count == 0) return FoldersResult{ .ok = List<Atom>{} };
    if (found_count > 1 || arguments.len() != 2) return FoldersResult{ .unread = {} };
    if (folders := findFoldersListedUnder(inputs, written_names, found_prop.?)) { return FoldersResult{ .ok = move folders }; }
    return FoldersResult{ .unread = {} };
}
fn findFoldersListedUnder(inputs: ScanInputs, written_names: *const WrittenNames!, property: PropId, ): List<Atom>? {
    const list_expr = unsafe { inputs.hir.props.get(property as usize).value };
    const folders = findElementsOfListThatNothingChanges(inputs, list_expr) ?? return null;
    let out = List<Atom>{}; const asked = AskedOfDataFiles{}; let i: usize = 0;
    while (i < folders.len()) : (i += 1) {
        const folder_expr = unsafe { inputs.hir.idAt(folders, i) };
        const found_opt = findAlternatives(inputs, written_names, unsafe { &asked }, folder_expr, .OfFile);
        if (found_opt == null) { out.~init(); return null; }
        const found = found_opt.?;
        if (found.alternatives.len() == 1 && found.form.isFromOwnDirectory() && !found.is_from_data_file) {
            switch (found.alternatives.get(0)) { .constant path_atom => out.push(path_atom), else => { out.~init(); return null; } }
        } else { out.~init(); return null; }
    }
    return out;
}
// ───────────────────────────── ScannedCalls & Main Scan Loop ─────────────────────────────
pub struct ScannedCalls {
    alternatives: List<ImportSpecifier> = List<ImportSpecifier>{}, paths_from_own_directory: List<ExprId> = List<ExprId>{},
    answers_of_resolvers: List<ExprResolvedFormPair> = List<ExprResolvedFormPair>{},
    names_of_workers: List<WorkerName> = List<WorkerName>{}, paths_of_changed_files: List<ChangedPath> = List<ChangedPath>{},
    module_relative_reads: List<ExprAtomPair> = List<ExprAtomPair>{},
    module_relative_patterns: List<ExprAtomAtomTriple> = List<ExprAtomAtomTriple>{},
    reads_ruled_out: List<ExprAtomPair> = List<ExprAtomPair>{},
    patterns_ruled_out: List<ExprAtomAtomTriple> = List<ExprAtomAtomTriple>{},
    caller_relative_reads: List<CallerRelativeRead> = List<CallerRelativeRead>{},
    unknown_path_reads: List<ExprId> = List<ExprId>{}, path_listings: List<ExprId> = List<ExprId>{},
    folders_entered: List<ExprAtomPair> = List<ExprAtomPair>{},
    reads_below_working_folder: List<ExprAtomPair> = List<ExprAtomPair>{},
    named_paths: List<NamedPath> = List<NamedPath>{}, kept_paths: List<ExprAtomPair> = List<ExprAtomPair>{},
    paths_created: List<Atom> = List<Atom>{}, web_assembly_names: List<ExprAtomPair> = List<ExprAtomPair>{},
    reading_functions: List<SymbolId> = List<SymbolId>{}, own_folder_arguments: List<OwnFolderArg> = List<OwnFolderArg>{},
    path_queries: List<ExprId> = List<ExprId>{}, known_load_names: List<ExprAtomPair> = List<ExprAtomPair>{},
    own_url_arguments: List<OwnUrlArgument> = List<OwnUrlArgument>{},
    exported_file_changers: List<ExportedFileChanger> = List<ExportedFileChanger>{},
    other_file_queries: List<AtomPair> = List<AtomPair>{}, data_file_queries: List<AtomPair> = List<AtomPair>{},
    own_path_queries: List<AtomPair> = List<AtomPair>{}, own_export_queries: List<Atom> = List<Atom>{},
    names_from_data_files: List<DataFileNameEntry> = List<DataFileNameEntry>{},
    names_resolved_from_listed_folders: List<ListedFolderEntry> = List<ListedFolderEntry>{},
    options_of_resolves_with_unread_folders: List<ExprId> = List<ExprId>{},
    keys_stored_in_caches: List<CacheKeyEntry> = List<CacheKeyEntry>{},
    module_require_objects: List<ExprId> = List<ExprId>{},
    requires_of_other_files: List<OtherFileRequireEntry> = List<OtherFileRequireEntry>{},
    paths_given_to_create_require: List<ExprAtomPair> = List<ExprAtomPair>{},
    ~init() {
        _.alternatives.~init(); _.paths_from_own_directory.~init(); _.answers_of_resolvers.~init();
        _.names_of_workers.~init(); _.paths_of_changed_files.~init(); _.module_relative_reads.~init();
        _.module_relative_patterns.~init(); _.reads_ruled_out.~init(); _.patterns_ruled_out.~init();
        _.caller_relative_reads.~init(); _.unknown_path_reads.~init(); _.path_listings.~init(); _.folders_entered.~init();
        _.reads_below_working_folder.~init(); _.named_paths.~init(); _.kept_paths.~init(); _.paths_created.~init();
        _.web_assembly_names.~init(); _.reading_functions.~init(); _.own_folder_arguments.~init(); _.path_queries.~init();
        _.known_load_names.~init(); _.own_url_arguments.~init(); _.exported_file_changers.~init();
        _.other_file_queries.~init(); _.data_file_queries.~init(); _.own_path_queries.~init(); _.own_export_queries.~init();
        _.names_from_data_files.~init(); _.names_resolved_from_listed_folders.~init();
        _.options_of_resolves_with_unread_folders.~init(); _.keys_stored_in_caches.~init(); _.module_require_objects.~init();
        _.requires_of_other_files.~init(); _.paths_given_to_create_require.~init();
    }
}
pub struct ReadOperand { operand: ExprId = NONE_ID, access: PathAccess = .Contents, }
pub struct FileObjectPath { path: ExprId = NONE_ID, call: ExprId = NONE_ID, }
fn sortExprAtomPairs(list: *List<ExprAtomPair>, dedup: bool) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1].expr > key.expr) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
    if (dedup && list.len_val > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < s.len) : (r += 1) { if (s[r].expr != s[w - 1].expr || s[r].atom != s[w - 1].atom) { s[w] = s[r]; w += 1; } }
        list.truncate(w);
    }
}
fn sortWorkerNames(list: *List<WorkerName>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1].argument > key.argument) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
}
fn sortCacheKeyEntries(list: *List<CacheKeyEntry>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1].expr > key.expr) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
}
fn sortResolverAnswers(list: *List<ExprResolvedFormPair>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && s[j - 1].expr > key.expr) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
}
fn changerLess(a: ExportedFileChanger, b: ExportedFileChanger): bool {
    if (a.export_name != b.export_name) return a.export_name < b.export_name;
    if (a.place != b.place) return a.place < b.place;
    return (!a.reaches_below) && b.reaches_below;
}
fn sortAndDedupChangers(list: *List<ExportedFileChanger>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && changerLess(key, s[j - 1])) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
    if (list.len_val > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < s.len) : (r += 1) { if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; } }
        list.truncate(w);
    }
}
fn callerReadLess(atoms: *const Interner!, a: CallerRelativeRead, b: CallerRelativeRead): bool {
    if (a.function_sym != b.function_sym) return a.function_sym < b.function_sym;
    if (a.place != b.place) return a.place < b.place;
    if (a.property == null && b.property != null) return true;
    if (a.property != null && b.property == null) return false;
    if (ap := a.property) {
        if (bp := b.property) {
            const cmp_p = csBytesCmp(unsafe { atoms.bytes(ap) }, unsafe { atoms.bytes(bp) });
            if (cmp_p != 0) return cmp_p < 0;
        }
    }
    return csBytesCmp(unsafe { atoms.bytes(a.path) }, unsafe { atoms.bytes(b.path) }) < 0;
}
fn sortAndDedupCallerReads(atoms: *const Interner!, list: *List<CallerRelativeRead>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j: usize = i;
        while (j > 0 && callerReadLess(atoms, key, s[j - 1])) : (j -= 1) { s[j] = s[j - 1]; }
        s[j] = key;
    }
    if (list.len_val > 1) {
        let w: usize = 1; let r: usize = 1;
        while (r < s.len) : (r += 1) {
            const same = s[r].function_sym == s[w - 1].function_sym
                && s[r].place == s[w - 1].place
                && s[r].property == s[w - 1].property
                && s[r].path == s[w - 1].path;
            if (!same) { s[w] = s[r]; w += 1; }
        }
        list.truncate(w);
    }
}
pub fn scanCalls(inputs: ScanInputs, sites: *List<ImportSite>): ScannedCalls {
    const hir = inputs.hir; const bound = inputs.bound; const decisions = inputs.decisions;
    let alternatives = FoundAlternatives{}; let urls_handed = UrlsHanded{}; let module_require_objects = List<ExprId>{};
    let requires_of_other_files = List<OtherFileRequireEntry>{};
    let paths_given_to_create_require = List<ExprAtomPair>{};
    let names_of_workers = List<WorkerName>{}; let paths_of_changed_files = List<ChangedPath>{};
    let module_relative_reads = List<ExprAtomPair>{};
    let module_relative_patterns = List<ExprAtomAtomTriple>{};
    let reads_ruled_out = List<ExprAtomPair>{}; let patterns_ruled_out = List<ExprAtomAtomTriple>{};
    let caller_relative_reads = List<CallerRelativeRead>{}; let unknown_path_reads = List<ExprId>{};
    let path_listings = List<ExprId>{}; let entered_operands = List<ExprId>{}; let folders_entered = List<ExprAtomPair>{};
    let reads_below_working_folder = List<ExprAtomPair>{}; let path_queries = List<ExprId>{}; let reads = List<ReadOperand>{};
    let file_object_paths = List<FileObjectPath>{}; let changed_operands = List<ExprId>{};
    let operands_that_may_change = List<ExprId>{}; let walked_lists = List<WalkedList>{};
    let known_load_names = List<ExprAtomPair>{}; let followed_loads = List<ExprId>{}; let has_unknown_load = false;
    let own_url_arguments = List<OwnUrlArgument>{}; let texts_of_file = TextsOfFile{};
    let exported_file_changers = List<ExportedFileChanger>{};
    let keys_stored_in_caches = List<CacheKeyEntry>{};
    let names_resolved_from_listed_folders = List<ListedFolderEntry>{};
    let options_of_resolves_with_unread_folders = List<ExprId>{};
    let candidates = List<Candidate>{}; let known_operands = U32Set{}; let named_paths = List<NamedPath>{};
    let kept_operands = List<ExprId>{}; let kept_paths = List<ExprAtomPair>{}; let created_operands = List<ExprId>{};
    let paths_created = List<Atom>{}; let web_assembly_names = List<ExprAtomPair>{}; let reading_functions = List<SymbolId>{};
    let own_folder_arguments = List<OwnFolderArg>{};
    const finds_only_sites = unsafe { inputs.fold.findsOnlyImportSites() };
    const expr_count = unsafe { hir.exprs.len() }; let index: usize = 0;
    while (index < expr_count) : (index += 1) {
        const call: ExprId = index as u32;
        if (!finds_only_sites
            && unsafe { bound.mayNameOwnPath() }
            && !unsafe { decisions.isDeadExpr(call) }
            && !unsafe { bound.parentOfExpr(call).eql(Parent{ .none = {} }) })
        { collectCandidates(inputs, call, *candidates, *created_operands); if (isPathKeptForLater(inputs, call)) kept_operands.push(call); }
        const form_opt = findCallForm(hir, call);
        if (form_opt == null) {
            const k = unsafe { hir.exprs.get(index).kind };
            switch (k) {
                .new_expr => {
                    if (!finds_only_sites) {
                        if (wname := findNameOfWorker(inputs, call, *alternatives)) { names_of_workers.push(wname); }
                        if (!unsafe { decisions.isDeadExpr(call) }) {
                            if (db_path := findDatabaseRead(inputs, call)) { reads.push(ReadOperand{ operand: db_path, access: .Contents }); }
                        }
                    }
                }
                .index => {
                    if (!finds_only_sites) {
                        if (ckey := findKeyStoredInCache(inputs, call, *alternatives)) { keys_stored_in_caches.push(ckey); }
                    }
                }
                .string_lit name => {
                    const nb = unsafe { inputs.atoms.bytes(name) };
                    if (csBytesHasSuffix(nb, ".wasm") && isRelativePath(nb) && !unsafe { decisions.isDeadExpr(call) }) {
                        web_assembly_names.push(ExprAtomPair{ expr: call, atom: name });
                    }
                }
                else => {},
            }
            continue;
        }
        const form = form_opt.?; const is_dead = unsafe { decisions.isDeadExpr(call) };
        const is_dead_in_bun_run = is_dead && unsafe { decisions.isDeadInBunRun(call) };
        if (unsafe { bound.parentOfExpr(call).eql(Parent{ .none = {} }) } || is_dead_in_bun_run) { continue; }
        switch (form) {
            .call c => {
                if (!is_dead) {
                    if (ck := exprKind(hir, c.callee)) {
                        switch (ck) {
                            .super_expr => {
                                if (!finds_only_sites) {
                                    if (wname := findNameOfWorker(inputs, call, *alternatives)) { names_of_workers.push(wname); }
                                }
                                continue;
                            }
                            else => {},
                        }
                    }
                }
                if (!is_dead && !finds_only_sites) {
                    const named_opt = findFilePathOperands(inputs, c.callee, c.args);
                    if (named := named_opt) {
                        if (used := named.used) {
                            switch (used) { .read ru => reads.push(ReadOperand{ operand: ru.path, access: ru.access }), else => {}, }
                        }
                    }
                    if (walked := findListIteratedByRead(inputs, c.callee, c.args)) {
                        const written = findElementsOfListThatNothingChanges(inputs, walked.list_expr);
                        let has_spread = false;
                        if (paths := written) {
                            let pi: usize = 0;
                            while (pi < paths.len()) : (pi += 1) {
                                const elem = unsafe { hir.idAt(paths, pi) };
                                if (ek := exprKind(hir, elem)) { switch (ek) { .spread => { has_spread = true; } else => {} } }
                            }
                            if (!has_spread) {
                                pi = 0;
                                while (pi < paths.len()) : (pi += 1) {
                                    reads.push(ReadOperand{ operand: unsafe { hir.idAt(paths, pi) }, access: walked.access });
                                }
                            } else { walked_lists.push(walked); }
                        } else { walked_lists.push(walked); }
                    }
                    if (unsafe { bound.mayNameOwnPath() }) {
                        const urls = findOwnUrlArguments(hir, bound, c.callee, c.args);
                        own_url_arguments.extendSlice(urls.slice());
                    }
                    if (named := named_opt) {
                        const ch_slice = named.changed.slice(); let ci: usize = 0;
                        while (ci < ch_slice.len) : (ci += 1) {
                            if (named.may_call_another_function) {
                                operands_that_may_change.push(ch_slice[ci].changed.operand);
                            } else { changed_operands.push(ch_slice[ci].changed.operand); }
                        }
                        if (used := named.used) {
                            switch (used) {
                                .listed op => { reads.push(ReadOperand{ operand: op, access: .Contents }); path_listings.push(op); }
                                .entered op => {
                                    reads.push(ReadOperand{ operand: op, access: .Contents });
                                    path_listings.push(op);
                                    entered_operands.push(op);
                                }
                                .made path_op => {
                                    * = known_operands.insert(path_op);
                                    let is_discarded = false;
                                    switch (unsafe { bound.parentOfExpr(call) }) {
                                        .stmt sid => { if (unsafe { hir.stmts.get(sid as usize).kind == .Expr }) is_discarded = true; }
                                        else => {},
                                    }
                                    if (!is_discarded) file_object_paths.push(FileObjectPath{ path: path_op, call: call });
                                }
                                .created op => { created_operands.push(op); * = known_operands.insert(op); }
                                .read => {},
                            }
                        }
                        ci = 0;
                        while (ci < ch_slice.len) : (ci += 1) {
                            let changed = ch_slice[ci].changed;
                            const names_len = alternatives.names_from_data_files.len();
                            changed.path = pathSpecifier(inputs, changed.operand, *alternatives);
                            alternatives.names_from_data_files.truncate(names_len);
                            if (!changed.path.isConstantOrOneOf()) {
                                if (wd_path := findPathBelowWorkingDirectory(inputs, changed.operand, *alternatives)) { changed.path = wd_path; }
                            }
                            if (around := ch_slice[ci].around) { changed.path = writeAround(inputs, changed, around, *alternatives); }
                            if (!changed.path.isUnknown()) { paths_of_changed_files.push(changed); }
                            if (changed.path.isConstantOrOneOf()) continue;
                            const exps = findExportsThatTake(inputs, unsafe { &alternatives.written_names }, changed);
                            exported_file_changers.extendSlice(exps.slice());
                        }
                    }
                }
            }
            else => {},
        }
        const text = TextView.of(hir, bound, decisions);
        const with_urls_handed = text.withUrlsHanded(unsafe { &urls_handed });
        const found_opt = findCallSite(with_urls_handed, call, form, StepsLeft.all());
        const is_url_handed = urls_handed.takeFoundOwnFile()
            && findCallSite(text, call, form, StepsLeft.all()) == null;
        const found = found_opt ?? continue;
        if (is_dead) { if (mro := found.module_require_object) module_require_objects.push(mro); continue; }
        const in_front = alternatives.lengths();
        let site = createCallSite(inputs, found, *alternatives);
        if (is_url_handed && !namesJsonAlone(inputs, site, alternatives)) { alternatives.cutBackTo(in_front); continue; }
        if (!isOrdinaryBuiltinCall(site)) {
            if (mro := found.module_require_object) module_require_objects.push(mro);
            let has_query = false;
            switch (site.specifier) {
                .constant name => { has_query = csBytesContainsChar(unsafe { inputs.atoms.bytes(name) }, '?'); }
                else => {},
            }
            const is_found_late = isLoadFoundLate(hir, bound, decisions, call);
            if (has_query && is_found_late) { site.specifier = ImportSpecifier{ .unknown = {} }; site.is_host_value = false; }
            const argument = site.specifier_node;
            if (is_found_late && !is_url_handed) {
                switch (site.specifier) {
                    .constant name => {
                        alternatives.names_from_data_files.push(DataFileNameEntry{ atom: name, expr: argument, is_written: true, });
                    }
                    else => {},
                }
            }
            const starts_at_own_directory = unsafe { decisions.isPathFromOwnDirectory(argument) }
                || alternatives.paths_from_own_directory.last() == argument;
            const res_from = findPathToResolveFrom(
                inputs,
                unsafe { &alternatives.written_names },
                call, starts_at_own_directory, *paths_given_to_create_require,
            );
            switch (res_from) {
                .ok opt_path => {
                    if (p := opt_path) { requires_of_other_files.push(OtherFileRequireEntry{ site_index: sites.len() as u32, from: p, }); }
                }
                .unread => continue,
            }
            switch (site.kind) {
                .require_resolve => {
                    const folders_res = findFoldersListedForResolve(inputs, unsafe { &alternatives.written_names }, found.args);
                    switch (folders_res) {
                        .ok folders => {
                            switch (site.specifier) {
                                .constant name => {
                                    const fs = folders.slice(); let fi: usize = 0;
                                    while (fi < fs.len) : (fi += 1) {
                                        names_resolved_from_listed_folders.push(ListedFolderEntry{
                                            name: name, folder: fs[fi], node: site.specifier_node,
                                        });
                                    }
                                }
                                else => {},
                            }
                        }
                        .unread => { options_of_resolves_with_unread_folders.push(unsafe { hir.idAt(found.args, 1) }); }
                    }
                }
                else => {},
            }
            let loads = false;
            switch (site.kind) { .require, .import_meta_require, .import_call => { loads = true; } else => {}, }
            let is_partly_unknown = false;
            switch (site.specifier) { .unknown, .pattern => { is_partly_unknown = true; } else => {}, }
            if (loads && is_partly_unknown && argument != NONE_ID && !finds_only_sites) {
                has_unknown_load = true;
                const names = texts_of_file.findKnownLoadNames(argument);
                const ns = names.slice(); let ni: usize = 0;
                while (ni < ns.len) : (ni += 1) { known_load_names.push(ExprAtomPair{ expr: argument, atom: ns[ni] }); }
            } else if (loads && alternatives.paths_from_own_directory.last() == argument) { followed_loads.push(argument); }
            sites.push(site);
        }
    }
    if (has_unknown_load) {
        const fl = followed_loads.slice(); let fi: usize = 0;
        while (fi < fl.len) : (fi += 1) {
            const names = texts_of_file.findKnownLoadNames(fl[fi]); const ns = names.slice(); let ni: usize = 0;
            while (ni < ns.len) : (ni += 1) { known_load_names.push(ExprAtomPair{ expr: fl[fi], atom: ns[ni] }); }
        }
    }
    // Retain file objects not used or written alone.
    const fops = file_object_paths.slice(); let fop_i: usize = 0;
    while (fop_i < fops.len) : (fop_i += 1) {
        const path_expr = fops[fop_i].path;
        let used = exprInSlice(path_expr, changed_operands.slice());
        if (!used) {
            const rs = reads.slice(); let ri: usize = 0;
            while (ri < rs.len) : (ri += 1) { if (rs[ri].operand == path_expr) { used = true; break; } }
        }
        if (!used && !texts_of_file.isWrittenAlone(fops[fop_i].call)) { reads.push(ReadOperand{ operand: path_expr, access: .Contents }); }
    }
    const ch_ops = changed_operands.slice(); let ci: usize = 0;
    while (ci < ch_ops.len) : (ci += 1) {
        findPathsCreated(inputs, *texts_of_file, ch_ops[ci], *paths_created);
        * = known_operands.insert(ch_ops[ci]);
    }
    const may_ch = operands_that_may_change.slice();
    ci = 0;
    while (ci < may_ch.len) : (ci += 1) { findPathsCreated(inputs, *texts_of_file, may_ch[ci], *paths_created); }
    const cr_ops = created_operands.slice();
    ci = 0;
    while (ci < cr_ops.len) : (ci += 1) { findPathsCreated(inputs, *texts_of_file, cr_ops[ci], *paths_created); }
    let unsure = UnsureMap{}; const rs_all = reads.slice(); let ri: usize = 0;
    while (ri < rs_all.len) : (ri += 1) {
        const operand = rs_all[ri].operand; const access = rs_all[ri].access;
        * = known_operands.insert(operand);
        const found_r = texts_of_file.findModuleRelativeReads(operand);
        const found_count = found_r.paths.len() + found_r.patterns.len();
        const is_known = texts_of_file.isPathFullyKnown(operand);
        if (!is_known) unknown_path_reads.push(operand);
        if (found_count > 0 || !is_known) unsure.orFlag(operand, found_count > 0);
        const is_entered = exprInSlice(operand, entered_operands.slice());
        const ps = found_r.paths.slice(); let pi: usize = 0;
        while (pi < ps.len) : (pi += 1) {
            if (is_entered) folders_entered.push(ExprAtomPair{ expr: operand, atom: ps[pi] });
            module_relative_reads.push(ExprAtomPair{ expr: operand, atom: ps[pi] });
        }
        const bw = found_r.below_working_folder.slice();
        pi = 0;
        while (pi < bw.len) : (pi += 1) { reads_below_working_folder.push(ExprAtomPair{ expr: operand, atom: bw[pi] }); }
        const pats = found_r.patterns.slice();
        pi = 0;
        while (pi < pats.len) : (pi += 1) {
            module_relative_patterns.push(ExprAtomAtomTriple{ expr: operand, first: pats[pi].first, second: pats[pi].second });
        }
        if (access == .Query) path_queries.push(operand);
        const opens = found_r.open_parameters.slice();
        pi = 0;
        while (pi < opens.len) : (pi += 1) { if (fn_sym := texts_of_file.findFunctionOf(opens[pi])) { reading_functions.push(fn_sym); } }
        if (opens.len > 0) {
            const crr = texts_of_file.findCallerRelativeReads(operand, opens[0], access);
            caller_relative_reads.extendSlice(crr.slice());
        }
    }
    const s_slice = sites.slice(); let si: usize = 0;
    while (si < s_slice.len) : (si += 1) { * = known_operands.insert(s_slice[si].specifier_node); }
    const w_slice = names_of_workers.slice();
    si = 0;
    while (si < w_slice.len) : (si += 1) { * = known_operands.insert(w_slice[si].argument); }
    const cand_slice = candidates.slice();
    si = 0;
    while (si < cand_slice.len) : (si += 1) {
        const cand = cand_slice[si];
        if (!known_operands.contains(cand.operand)) {
            if (arg := cand.findArgument()) {
                let is_text_read = false;
                if (ak := exprKind(hir, arg.first)) {
                    switch (ak) {
                        .call cid => {
                            if (first_p := unsafe { hir.firstId(hir.calls.get(cid as usize).args) }) {
                                is_text_read = known_operands.contains(first_p);
                            }
                        }
                        else => {},
                    }
                }
                if (!is_text_read) own_folder_arguments.push(arg);
            }
            findNamedPaths(inputs, *texts_of_file, cand, *named_paths);
        }
    }
    const kept_slice = kept_operands.slice();
    si = 0;
    while (si < kept_slice.len) : (si += 1) {
        if (!known_operands.contains(kept_slice[si])) {
            const paths = texts_of_file.findFilesNamed(kept_slice[si]);
            const ps = paths.slice(); let pi: usize = 0;
            while (pi < ps.len) : (pi += 1) { kept_paths.push(ExprAtomPair{ expr: kept_slice[si], atom: ps[pi] }); }
        }
    }
    sortU32List(*reading_functions); dedupU32List(*reading_functions);
    if (!reading_functions.isEmpty()) { addForwardingFunctions(inputs, *texts_of_file, *reading_functions); }
    const wl_slice = walked_lists.slice();
    si = 0;
    while (si < wl_slice.len) : (si += 1) {
        const paths = texts_of_file.findModuleRelativeElements(wl_slice[si].list_expr);
        const ps = paths.slice(); let pi: usize = 0;
        while (pi < ps.len) : (pi += 1) { module_relative_reads.push(ExprAtomPair{ expr: wl_slice[si].list_expr, atom: ps[pi] }); }
        unknown_path_reads.push(wl_slice[si].list_expr);
        if (wl_slice[si].access == .Query) path_queries.push(wl_slice[si].list_expr);
    }
    sortU32List(*unknown_path_reads); sortU32List(*module_require_objects);
    sortExprAtomPairs(*paths_given_to_create_require, true); sortU32List(*alternatives.paths_from_own_directory);
    sortResolverAnswers(*alternatives.answers_of_resolvers); sortWorkerNames(*names_of_workers);
    sortCacheKeyEntries(*keys_stored_in_caches); sortAndDedupChangers(*exported_file_changers);
    sortAndDedupCallerReads(inputs.atoms, *caller_relative_reads);
    sortU32List(*path_queries); dedupU32List(*path_queries); sortU32List(*path_listings); dedupU32List(*path_listings);
    sortExprAtomPairs(*known_load_names, false);
    return ScannedCalls{
        alternatives: alternatives.found.takeAll(),
        paths_from_own_directory: alternatives.paths_from_own_directory.takeAll(),
        answers_of_resolvers: alternatives.answers_of_resolvers.takeAll(),
        names_of_workers: names_of_workers.takeAll(), paths_of_changed_files: paths_of_changed_files.takeAll(),
        module_relative_reads: module_relative_reads.takeAll(), module_relative_patterns: module_relative_patterns.takeAll(),
        reads_ruled_out: reads_ruled_out.takeAll(), patterns_ruled_out: patterns_ruled_out.takeAll(),
        caller_relative_reads: caller_relative_reads.takeAll(), unknown_path_reads: unknown_path_reads.takeAll(),
        path_listings: path_listings.takeAll(), folders_entered: folders_entered.takeAll(),
        reads_below_working_folder: reads_below_working_folder.takeAll(),
        named_paths: named_paths.takeAll(), kept_paths: kept_paths.takeAll(), paths_created: paths_created.takeAll(),
        web_assembly_names: web_assembly_names.takeAll(), reading_functions: reading_functions.takeAll(),
        own_folder_arguments: own_folder_arguments.takeAll(), path_queries: path_queries.takeAll(),
        known_load_names: known_load_names.takeAll(), own_url_arguments: own_url_arguments.takeAll(),
        exported_file_changers: exported_file_changers.takeAll(), other_file_queries: alternatives.other_file_queries.take(),
        data_file_queries: alternatives.data_file_queries.take(), own_path_queries: texts_of_file.takeOwnPathQueries(),
        own_export_queries: alternatives.own_export_queries.take(),
        names_from_data_files: alternatives.names_from_data_files.takeAll(),
        names_resolved_from_listed_folders: names_resolved_from_listed_folders.takeAll(),
        options_of_resolves_with_unread_folders: options_of_resolves_with_unread_folders.takeAll(),
        keys_stored_in_caches: keys_stored_in_caches.takeAll(), module_require_objects: module_require_objects.takeAll(),
        requires_of_other_files: requires_of_other_files.takeAll(),
        paths_given_to_create_require: paths_given_to_create_require.takeAll(),
    };
}
// ───────────────────────────── Late Loads, Module Cache & Workers ─────────────────────────────
pub fn isSiteOfHandedUrl(hir: *const HirFile!, bound: *const Bound!, decisions: *const Decisions!, call: ExprId): bool {
    const text = TextView.of(hir, bound, decisions);
    if (form := findCallForm(hir, call)) { return findCallSite(text, call, form, StepsLeft.all()) == null; }
    return false;
}
pub fn isLoadFoundLate(hir: *const HirFile!, bound: *const Bound!, decisions: *const Decisions!, call: ExprId): bool {
    const form = findCallForm(hir, call) ?? return false; const text = TextView.of(hir, bound, decisions);
    return findCallSite(text, call, form, StepsLeft.all().withoutLate()) == null;
}
fn isModuleSpecifier(specifier: Atom): bool { return specifier == KNOWN_MODULE || specifier == KNOWN_NODE_MODULE; }
fn namesModuleCache(inputs: ScanInputs, table_in: ExprId): bool {
    const table = followSettledBindings(inputs.hir, inputs.bound, table_in);
    if (mk := unsafe { inputs.hir.memberKey(table) }) {
        switch (mk.key) {
            .name nm => {
                if (csBytesEql(unsafe { inputs.atoms.bytes(nm) }, "cache")) {
                    const obj = unsafe { inputs.hir.skipTypeAssertions(mk.object) };
                    return isFreeCommonJs(inputs.hir, inputs.bound, obj, .Require);
                }
            }
            else => {},
        }
    }
    if (exp := findExportOfModule(inputs.hir, inputs.bound, table, &isModuleSpecifier)) {
        return csBytesEql(unsafe { inputs.atoms.bytes(exp) }, "_cache");
    }
    return false;
}
fn findKeyStoredInCache(inputs: ScanInputs, entry: ExprId, alternatives: *FoundAlternatives, ): CacheKeyEntry? {
    const ek = exprKind(inputs.hir, entry) ?? return null;
    switch (ek) { .index => {}, else => return null, }
    const mk = unsafe { inputs.hir.memberKey(entry) } ?? return null;
    let key: ExprId = NONE_ID;
    switch (mk.key) { .computed k => { key = k; } else => return null, }
    let target = entry; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        switch (unsafe { inputs.bound.parentOfExpr(target) }) {
            .expr parent => { if (unsafe { inputs.hir.typeAssertionOperand(parent) } == target) { target = parent; } else { break; } }
            else => break,
        }
    }
    let is_deleted = false;
    switch (unsafe { inputs.bound.parentOfExpr(target) }) {
        .expr parent => {
            if (pk := exprKind(inputs.hir, parent)) { switch (pk) { .unary u => { if (u.op == .Delete) is_deleted = true; } else => {}, } }
        }
        else => {},
    }
    if (!is_deleted && !unsafe { inputs.bound.isAssignmentTarget(target) }) return null;
    if (unsafe { inputs.decisions.isDeadExpr(entry) } || !namesModuleCache(inputs, mk.object)) return null;
    const texts = findTextsOfKey(inputs, key) ?? return null;
    const ts = texts.slice(); let spec = ImportSpecifier{ .unknown = {} };
    if (ts.len == 1) {
        spec = ts[0];
    } else {
        const first = alternatives.found.len() as u32;
        alternatives.found.extendSlice(ts);
        spec = ImportSpecifier{ .one_of = Alternatives{ first: first, count: ts.len as u32 } };
    }
    return CacheKeyEntry{ expr: key, specifier: spec };
}
fn isWorkerThreads(specifier: Atom): bool { return specifier == KNOWN_WORKER_THREADS || specifier == KNOWN_NODE_WORKER_THREADS; }
pub union(enum) WorkerConstructor {
    worker: void, class_ctor: ClassId, other: void,
    static fn workerIf(is_worker: bool): WorkerConstructor {
        if (is_worker) return WorkerConstructor{ .worker = {} };
        return WorkerConstructor{ .other = {} };
    }
}
fn findWhetherConstructorIsWorker(hir: *const HirFile!, bound: *const Bound!, callee_in: ExprId): bool? {
    let callee = callee_in; let met = U32Set{}; let is_worker = false; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        const ctor = findConstructor(hir, bound, callee) ?? return null;
        switch (ctor) {
            .worker => { is_worker = true; break; }
            .class_ctor cid => {
                if (unsafe { hir.classes.get(cid as usize).extends_expr } != NONE_ID) {
                    if (!met.insert(cid)) return null;
                    callee = findHeritageConstructed(hir, bound, cid) ?? return null;
                } else { is_worker = false; break; }
            }
            .other => { is_worker = false; break; }
        }
    }
    if (is_worker || met.isEmpty()) return is_worker;
    return null;
}
fn findConstructor(hir: *const HirFile!, bound: *const Bound!, callee: ExprId): WorkerConstructor? {
    if (exp := findExportOfModule(hir, bound, callee, &isWorkerThreads)) { return WorkerConstructor.workerIf(exp == KNOWN_WORKER); }
    const ctor = followSettledBindings(hir, bound, callee);
    if (mk := unsafe { hir.memberKey(ctor) }) {
        switch (mk.key) {
            .name nm => {
                const obj = followSettledBindings(hir, bound, mk.object);
                const globals: [3]Atom = [KNOWN_GLOBAL_THIS, KNOWN_GLOBAL, KNOWN_SELF];
                if (isFreeName(hir, bound, obj, globals[0..3])) { return WorkerConstructor.workerIf(nm == KNOWN_WORKER); }
                return null;
            }
            else => {},
        }
    }
    const k = exprKind(hir, ctor) ?? return null;
    switch (k) {
        .class_expr cid => return WorkerConstructor{ .class_ctor = cid },
        .fn_expr => return WorkerConstructor{ .other = {} },
        .ident => {
            const w_arr: [1]Atom = [KNOWN_WORKER];
            if (isFreeName(hir, bound, ctor, w_arr[0..1])) return WorkerConstructor{ .worker = {} };
            if (unsafe { bound.binding(ctor).isFree() }) {
                if (unsafe { bound.dynamicLookupScope(ctor) == null }) { return WorkerConstructor{ .other = {} }; }
                return null;
            }
            const sym = settledSymbol(hir, bound, ctor) ?? return null;
            switch (unsafe { bound.bindingInitializer(sym) }) {
                .class_init cid => return WorkerConstructor{ .class_ctor = cid },
                .function_init => return WorkerConstructor{ .other = {} },
                else => return null,
            }
        }
        else => return null,
    }
}
/// `class A extends Worker {}`: what `new A(..)` hands its arguments to. Only a class declared before `class` counts.
pub fn findHeritageConstructed(hir: *const HirFile!, bound: *const Bound!, cid: ClassId): ExprId? {
    const cls = unsafe { hir.classes.get(cid as usize) };
    if (cls.extends_expr == NONE_ID) return null;
    const heritage = cls.extends_expr; let declares_ctor = false; let i: usize = 0;
    while (i < cls.members.len()) : (i += 1) {
        const mid = unsafe { hir.idAt(cls.members, i) as usize };
        if (unsafe { hir.members.get(mid).kind == .Constructor }) { declares_ctor = true; break; }
    }
    let is_later = false;
    if (sym := settledSymbol(hir, bound, unsafe { hir.skipTypeAssertions(heritage) })) {
        switch (unsafe { bound.bindingInitializer(sym) }) {
            .class_init ext_cid => { is_later = unsafe { hir.classes.get(ext_cid as usize).text_start } >= cls.text_start; }
            else => {},
        }
    }
    if (!declares_ctor && !is_later) return heritage;
    return null;
}
/// `super(..)`: the heritage of the class whose constructor holds the call.
pub fn findHeritageOfSuperCall(hir: *const HirFile!, bound: *const Bound!, call: ExprId): ExprId? {
    const k = exprKind(hir, call) ?? return null;
    switch (k) {
        .call cid => {
            const ck = exprKind(hir, unsafe { hir.calls.get(cid as usize).callee }) ?? return null;
            switch (ck) { .super_expr => {}, else => return null, }
        }
        else => return null,
    }
    let statement = unsafe { bound.statementOfExpr(call) } ?? return null;
    let fn_id: FnId = NONE_ID; let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        switch (unsafe { bound.parentOfStmt(statement) }) {
            .stmt above => { statement = above; }
            .fn_body f => { fn_id = f; break; }
            else => return null,
        }
    }
    if (fn_id == NONE_ID) return null;
    switch (unsafe { bound.fns.get(fn_id as usize).owner }) {
        .member mid => {
            switch (unsafe { bound.member_owner.get(mid as usize) }) {
                .class_owner cid => {
                    const ext = unsafe { hir.classes.get(cid as usize).extends_expr };
                    if (ext == NONE_ID) return null;
                    return ext;
                }
                else => return null,
            }
        }
        else => return null,
    }
}
pub fn mayConstructWorker(hir: *const HirFile!, bound: *const Bound!, callee_in: ExprId): bool {
    const callee = unsafe { hir.skipTypeAssertions(callee_in) };
    let is_called_worker = false;
    if (k := exprKind(hir, callee)) {
        switch (k) {
            .ident nm => { is_called_worker = nm == KNOWN_WORKER; }
            .dot d => { is_called_worker = d.name == KNOWN_WORKER; }
            else => {},
        }
    }
    if (res := findWhetherConstructorIsWorker(hir, bound, callee)) return res;
    return is_called_worker;
}
fn findNameOfWorker(inputs: ScanInputs, construction: ExprId, alternatives: *FoundAlternatives, ): WorkerName? {
    const hir = inputs.hir; const bound = inputs.bound; const k = exprKind(hir, construction) ?? return null;
    let cid: CallId = NONE_ID; let ctor_expr: ExprId = NONE_ID;
    switch (k) {
        .new_expr c => { cid = c; ctor_expr = unsafe { hir.calls.get(c as usize).callee }; }
        .call c => { cid = c; ctor_expr = findHeritageOfSuperCall(hir, bound, construction) ?? return null; }
        else => return null,
    }
    const is_evaluated = !unsafe { bound.parentOfExpr(construction).eql(Parent{ .none = {} }) }
        && !unsafe { inputs.decisions.isDeadExpr(construction) };
    if (!is_evaluated || !mayConstructWorker(hir, bound, ctor_expr)) return null;
    const argument = unsafe { hir.firstId(hir.calls.get(cid as usize).args) } ?? return null;
    let specifier = callSpecifier(inputs, argument, alternatives);
    const is_on_trust = specifier.isUnknown();
    if (is_on_trust) { specifier = findKnownWorkerNames(inputs, argument, alternatives); }
    switch (specifier) {
        .one_of range => {
            if (url_name := findUrlName(hir, argument)) {
                if (writesUrlPath(inputs, url_name)) {
                    const start_idx = range.first as usize; const count = range.count as usize;
                    const new_first = alternatives.found.len() as u32; let i: usize = 0;
                    while (i < count) : (i += 1) { alternatives.found.push(alternatives.found.get(start_idx + i)); }
                    alternatives.found.push(ImportSpecifier{ .unknown = {} });
                    specifier = ImportSpecifier{ .one_of = Alternatives{ first: new_first, count: (count + 1) as u32 }, };
                }
            }
        }
        else => {},
    }
    let is_known_in_part = false;
    switch (specifier) { .pattern, .one_of => { is_known_in_part = true; } else => {}, }
    if (!is_known_in_part) return null;
    return WorkerName{ argument: argument, name: specifier, is_on_trust: is_on_trust };
}
/// `url`, `url.href`, `fileURLToPath(url)`: the name of the URL.
fn findUrlName(hir: *const HirFile!, argument: ExprId): ExprId? {
    let e = argument; let guard: u32 = 0;
    while (guard < 32) : (guard += 1) {
        e = unsafe { hir.skipTypeAssertions(e) };
        const k = exprKind(hir, e) ?? return null;
        switch (k) {
            .ident => return e,
            .dot d => { e = d.obj; }
            .call cid => {
                const c = unsafe { hir.calls.get(cid as usize) };
                if (c.args.len() == 1) { e = unsafe { hir.idAt(c.args, 0) }; } else { return null; }
            }
            else => return null,
        }
    }
    return null;
}
fn findKnownWorkerNames(inputs: ScanInputs, argument: ExprId, alternatives: *FoundAlternatives, ): ImportSpecifier {
    const unknown = ImportSpecifier{ .unknown = {} };
    const whole = findWorkerNames(inputs, argument, .Reject);
    const is_whole = whole != null && !unsafe { inputs.bound.writesImportMetaPath() };
    let found = whole ?? findWorkerNames(inputs, argument, .Skip) ?? return unknown;
    if (!is_whole) found.alternatives.push(unknown);
    found.is_from_data_file = false;
    return recordAlternatives(inputs, argument, unknown, found, alternatives);
}
// ───────────────────────────── Call Site Creation & Specifier Resolution ─────────────────────────────
fn isOrdinaryBuiltinCall(site: ImportSite): bool {
    switch (site.kind) { .get_builtin_module => return !site.specifier.isConstant(), else => return false, }
}
fn isRelativeJsonAtom(atoms: *const Interner!, name: Atom): bool {
    const b = unsafe { atoms.bytes(name) };
    return (csBytesHasPrefix(b, "./") || csBytesHasPrefix(b, "../")) && csBytesHasSuffix(b, ".json");
}
fn namesJsonAlone(inputs: ScanInputs, site: ImportSite, alternatives: FoundAlternatives): bool {
    switch (site.specifier) {
        .constant name => return isRelativeJsonAtom(inputs.atoms, name),
        .one_of range => {
            const start = range.first as usize; const end = start + (range.count as usize); let i = start;
            while (i < end) : (i += 1) {
                switch (alternatives.found.get(i)) {
                    .constant name => { if (!isRelativeJsonAtom(inputs.atoms, name)) return false; }
                    else => return false,
                }
            }
            return true;
        }
        else => return false,
    }
}
fn createCallSite(inputs: ScanInputs, found: CallSite, alternatives: *FoundAlternatives): ImportSite {
    const hir = inputs.hir; const kind = found.kind;
    const spec_node_opt = unsafe { hir.firstId(found.args) };
    const options_opt: ExprId? = if (found.args.len() >= 2) unsafe { hir.idAt(found.args, 1) } else null;
    const specifier = if (arg := spec_node_opt)
        callSpecifier(inputs, arg, alternatives)
    else
        ImportSpecifier{ .unknown = {} };
    let is_resolved_at_runtime = false;
    if (c := kind.call()) { is_resolved_at_runtime = (unsafe { hir.exprFlags(c) } & EXPR_FLAG_RESOLVED_AT_RUNTIME) != 0; }
    const attrs = if (opt := options_opt) callAttributes(hir, kind, opt) else NONE_ID;
    return ImportSite{
        kind: kind, specifier: specifier, specifier_node: spec_node_opt ?? NONE_ID, attributes: attrs,
        consults_resolver: consultsResolver(inputs.atoms, kind, specifier),
        is_host_value: is_resolved_at_runtime && specifier.isConstant(),
    };
}
pub fn doesImportMetaResolveAskResolver(specifier: []const u8): bool {
    let i: usize = 0;
    while (i < UNRESOLVED_SPECIFIER_PREFIXES.len) : (i += 1) { if (csBytesHasPrefix(specifier, UNRESOLVED_SPECIFIER_PREFIXES[i])) return false; }
    return true;
}
fn consultsResolver(atoms: *const Interner!, kind: ImportSiteKind, specifier: ImportSpecifier): bool {
    switch (kind) {
        .import_meta_resolve => {
            switch (specifier) { .constant text => return doesImportMetaResolveAskResolver(unsafe { atoms.bytes(text) }), else => return false, }
        }
        else => return true,
    }
}
pub struct AltLengths { found_len: usize = 0, own_dir_len: usize = 0, resolvers_len: usize = 0, data_files_len: usize = 0, }
pub struct FoundAlternatives {
    found: List<ImportSpecifier> = List<ImportSpecifier>{}, paths_from_own_directory: List<ExprId> = List<ExprId>{},
    answers_of_resolvers: List<ExprResolvedFormPair> = List<ExprResolvedFormPair>{},
    written_names: WrittenNames = WrittenNames{}, findings: FindingsOfFile = FindingsOfFile{},
    data_file_queries: AskedOfDataFiles = AskedOfDataFiles{}, other_file_queries: AskedOfDataFiles = AskedOfDataFiles{},
    own_export_queries: AskedOfOwnExports = AskedOfOwnExports{},
    names_from_data_files: List<DataFileNameEntry> = List<DataFileNameEntry>{},
    fn lengths(): AltLengths {
        return AltLengths{
            found_len: _.found.len(), own_dir_len: _.paths_from_own_directory.len(),
            resolvers_len: _.answers_of_resolvers.len(), data_files_len: _.names_from_data_files.len(),
        };
    }
    fn cutBackTo(*_, lens: AltLengths) {
        _.found.truncate(lens.found_len);
        _.paths_from_own_directory.truncate(lens.own_dir_len);
        _.answers_of_resolvers.truncate(lens.resolvers_len);
        _.names_from_data_files.truncate(lens.data_files_len);
    }
    ~init() {
        _.found.~init(); _.paths_from_own_directory.~init(); _.answers_of_resolvers.~init(); _.written_names.~init();
        _.data_file_queries.~init(); _.other_file_queries.~init(); _.own_export_queries.~init();
        _.names_from_data_files.~init();
    }
}
fn callSpecifier(inputs: ScanInputs, argument: ExprId, alternatives: *FoundAlternatives): ImportSpecifier {
    return findSpecifier(inputs, argument, alternatives, false);
}
fn pathSpecifier(inputs: ScanInputs, argument: ExprId, alternatives: *FoundAlternatives): ImportSpecifier {
    return findSpecifier(inputs, argument, alternatives, true);
}
fn findSpecifier(
    inputs: ScanInputs, argument: ExprId, alternatives: *FoundAlternatives, reads_other_files: bool,
): ImportSpecifier {
    * = reads_other_files;
    if (k := exprKind(inputs.hir, argument)) { switch (k) { .string_lit text => return ImportSpecifier{ .constant = text }, else => {}, } }
    const folded = unsafe { inputs.decisions.specifier(argument) };
    if (folded.isConstant()) return folded;
    const found_opt = findAlternatives(
        inputs,
        unsafe { &alternatives.written_names },
        unsafe { &alternatives.data_file_queries },
        argument, .OfFile,
    );
    let is_followed = false;
    if (found := found_opt) {
        if (found.is_from_data_file) {
            is_followed = true;
        } else {
            let all_const = true; const alts = found.alternatives.slice(); let i: usize = 0;
            while (i < alts.len) : (i += 1) { if (!alts[i].isConstant()) { all_const = false; break; } }
            is_followed = all_const;
        }
    }
    if (!is_followed) {
        const written = findNamesAsWritten(inputs, argument); const ws = written.slice(); let i: usize = 0;
        while (i < ws.len) : (i += 1) {
            alternatives.names_from_data_files.push(DataFileNameEntry{ atom: ws[i], expr: argument, is_written: true, });
        }
    }
    const found = found_opt ?? return folded;
    return recordAlternatives(inputs, argument, folded, found, alternatives);
}
fn patternPrefixLen(atoms: *const Interner!, spec: ImportSpecifier): usize {
    switch (spec) { .pattern p => return unsafe { atoms.bytes(p.prefix).len }, else => return 0, }
}
fn recordAlternatives(
    inputs: ScanInputs, argument: ExprId, folded: ImportSpecifier, found: Found, alternatives: *FoundAlternatives,
): ImportSpecifier {
    if (found.is_from_data_file) {
        const alts = found.alternatives.slice(); let i: usize = 0;
        while (i < alts.len) : (i += 1) {
            switch (alts[i]) {
                .constant name => {
                    alternatives.names_from_data_files.push(DataFileNameEntry{ atom: name, expr: argument, is_written: false, });
                }
                else => {},
            }
        }
        return folded;
    }
    let only_pattern: ImportSpecifier? = null;
    if (found.alternatives.len() == 1) {
        const single = found.alternatives.get(0);
        switch (single) { .pattern => { only_pattern = single; } else => {}, }
    }
    if (pat := only_pattern) {
        if (!folded.isUnknown()
            && !found.form.isResolved()
            && patternPrefixLen(inputs.atoms, pat) <= patternPrefixLen(inputs.atoms, folded))
        { return folded; }
    }
    switch (found.form) {
        .written => {},
        .from_own_directory => alternatives.paths_from_own_directory.push(argument),
        .resolved rf => alternatives.answers_of_resolvers.push(ExprResolvedFormPair{ expr: argument, form: rf }),
    }
    if (pat := only_pattern) return pat;
    const first = alternatives.found.len() as u32;
    alternatives.found.extendSlice(found.alternatives.slice());
    return ImportSpecifier{ .one_of = Alternatives{ first: first, count: found.alternatives.len() as u32 }, };
}
// ───────────────────────────── Initialized Bindings, URL Args & Changers ─────────────────────────────
fn isDeclaredBefore(hir: *const HirFile!, bound: *const Bound!, e: ExprId, sym: SymbolId): bool {
    const decls = unsafe { bound.symbolDecls(sym) };
    if (decls.len != 1) return false;
    let pattern: PatId = NONE_ID;
    switch (decls[0]) { .var_decl p => { pattern = p; } else => return false, }
    if ((pattern as usize) >= unsafe { bound.pat_parents.len() }) return false;
    let decl_id: DeclId = NONE_ID;
    switch (unsafe { bound.pat_parents.get(pattern as usize) }) { .var_decl d => { decl_id = d; } else => return false, }
    const vkind = unsafe { hir.vars.get(decl_id as usize).kind };
    if (vkind != .Var && vkind != .Let && vkind != .Const) return false;
    const decl_stmt = unsafe { bound.var_stmt.get(decl_id as usize) };
    const stmt_list = unsafe { bound.parentOfStmt(decl_stmt) };
    let is_sequential = false;
    switch (stmt_list) {
        .file, .fn_body => { is_sequential = true; }
        .stmt owner => { is_sequential = unsafe { hir.stmts.get(owner as usize).kind == .Block }; }
        else => {},
    }
    if (!is_sequential) return false;
    let statement = unsafe { bound.statementOfExpr(e) } ?? return false;
    let guard: u32 = 0;
    while (guard < 64) : (guard += 1) {
        const above = unsafe { bound.parentOfStmt(statement) };
        if (above.eql(stmt_list)) { return unsafe { hir.stmts.get(decl_stmt as usize).start < hir.stmts.get(statement as usize).start }; }
        switch (above) { .stmt next_s => { statement = next_s; } else => return false, }
    }
    return false;
}
pub fn followInitializedBindings(hir: *const HirFile!, bound: *const Bound!, e_in: ExprId, use_site_in: ExprId, ): ExprId {
    let e = unsafe { hir.skipTypeAssertions(e_in) }; let use_site = use_site_in; let guard: u32 = 0;
    while (guard < 32) : (guard += 1) {
        const sym = settledSymbol(hir, bound, e) ?? break;
        if (!isDeclaredBefore(hir, bound, use_site, sym)) break;
        switch (unsafe { bound.bindingInitializer(sym) }) {
            .expression source => { e = unsafe { hir.skipTypeAssertions(source) }; use_site = source; }
            else => break,
        }
    }
    return e;
}
pub struct SpelledUrlArg { place: u32 = 0, property: Atom? = null, argument: ExprId = NONE_ID, }
fn isOwnUrlExpr(hir: *const HirFile!, bound: *const Bound!, e: ExprId, use_site: ExprId): bool {
    const initializer = followInitializedBindings(hir, bound, e, use_site);
    return namesOwnUrl(hir, bound, initializer);
}
fn findOwnUrlArguments(hir: *const HirFile!, bound: *const Bound!, callee_in: ExprId, args: IdList, ): List<OwnUrlArgument> {
    const callee = unsafe { hir.skipTypeAssertions(callee_in) };
    let spelled = List<SpelledUrlArg>{}; let place: u32 = 0; let i: usize = 0;
    while (i < args.len()) : (i += 1) {
        const argument = unsafe { hir.idAt(args, i) };
        if (isHoleOrSpread(hir, argument)) break;
        if (isOwnUrlExpr(hir, bound, argument, argument)) {
            spelled.push(SpelledUrlArg{ place: place, property: null, argument: argument });
            place += 1;
            continue;
        }
        let properties = IdList{}; let is_obj = false;
        if (ak := exprKind(hir, unsafe { hir.skipTypeAssertions(argument) })) {
            switch (ak) { .object props => { properties = props; is_obj = true; } else => {}, }
        }
        if (!is_obj) { place += 1; continue; }
        let any_own_url = false; let has_accessor = false; let pi: usize = 0;
        while (pi < properties.len()) : (pi += 1) {
            const prop = unsafe { hir.props.get(hir.idAt(properties, pi) as usize) };
            if (isOwnUrlExpr(hir, bound, prop.value, argument)) any_own_url = true;
            if (prop.kind == .Method || prop.kind == .Getter || prop.kind == .Setter || prop.key.eql(PropKey{ .name = KNOWN_PROTO })) {
                has_accessor = true;
            }
        }
        if (any_own_url && !has_accessor) {
            let later_keys = U32Set{}; let rev = properties.len();
            while (rev > 0) {
                rev -= 1;
                const prop = unsafe { hir.props.get(hir.idAt(properties, rev) as usize) };
                if (prop.kind == .Spread) break;
                let prop_name: Atom = 0;
                switch (prop.key) { .name nm => { prop_name = nm; } else => break, }
                const is_last_writer = later_keys.insert(prop_name);
                const is_data = prop.kind == .Init || prop.kind == .Shorthand;
                if (is_last_writer && is_data && isOwnUrlExpr(hir, bound, prop.value, argument)) {
                    spelled.push(SpelledUrlArg{ place: place, property: prop_name, argument: prop.value });
                }
            }
        }
        place += 1;
    }
    let out = List<OwnUrlArgument>{}; const ck = exprKind(hir, callee) ?? return out;
    switch (ck) { .ident => {}, else => return out, }
    let fn_sym: SymbolId = NONE_ID;
    switch (unsafe { bound.binding(callee) }) { .symbol s => { fn_sym = s; } else => return out, }
    const ss = spelled.slice(); let si: usize = 0;
    while (si < ss.len) : (si += 1) {
        out.push(OwnUrlArgument{ argument: ss[si].argument, function_sym: fn_sym, place: ss[si].place, property: ss[si].property, });
    }
    return out;
}
fn findExportsThatTake(
    inputs: ScanInputs, written_names: *const WrittenNames!, changed: ChangedPath,
): List<ExportedFileChanger> {
    * = written_names;
    let out = List<ExportedFileChanger>{};
    const path = findPathAroundParameter(inputs, changed.operand) ?? return out;
    const param_loc = findParameterNamed(inputs.hir, inputs.bound, path.mention) ?? return out;
    const exports = findNamesExportedFor(inputs.hir, inputs.bound, param_loc.function_sym);
    const es = exports.slice();
    const start_atom = unsafe { inputs.atoms.intern(path.start.slice()) };
    const end_atom = unsafe { inputs.atoms.intern(path.end.slice()) };
    let i: usize = 0;
    while (i < es.len) : (i += 1) {
        out.push(ExportedFileChanger{
            export_name: es[i], place: param_loc.place as u32, reaches_below: changed.reaches_below, start: start_atom,
            end: end_atom, starts_at_own_directory: path.starts_at_own_directory,
        });
    }
    return out;
}
fn writeAround(
    inputs: ScanInputs, changed: ChangedPath, around: ImportedFileChanger, alternatives: *FoundAlternatives,
): ImportSpecifier {
    const start = unsafe { inputs.atoms.bytes(around.start) };
    const end = unsafe { inputs.atoms.bytes(around.end) };
    if (start.len == 0 && end.len == 0) return changed.path;
    let is_written_from_somewhere = alternatives.paths_from_own_directory.last() == changed.operand
        || unsafe { inputs.decisions.isPathFromOwnDirectory(changed.operand) };
    if (!is_written_from_somewhere) {
        if (last_res := alternatives.answers_of_resolvers.last()) { if (last_res.expr == changed.operand) is_written_from_somewhere = true; }
    }
    let given = List<ImportSpecifier>{};
    switch (changed.path) {
        .one_of range => {
            const s = range.first as usize; const e = s + (range.count as usize); let i = s;
            while (i < e) : (i += 1) { given.push(alternatives.found.get(i)); }
        }
        else => given.push(changed.path),
    }
    let whole = List<ImportSpecifier>{}; const gs = given.slice(); let i: usize = 0;
    while (i < gs.len) : (i += 1) {
        switch (gs[i]) {
            .constant part => {
                let buf = ByteBuf.fromSlice(start);
                buf.appendSlice(unsafe { inputs.atoms.bytes(part) });
                buf.appendSlice(end);
                whole.push(ImportSpecifier{ .constant = unsafe { inputs.atoms.intern(buf.slice()) } });
            }
            else => return ImportSpecifier{ .unknown = {} },
        }
    }
    if (is_written_from_somewhere) return ImportSpecifier{ .unknown = {} };
    if (around.starts_at_own_directory) alternatives.paths_from_own_directory.push(changed.operand);
    const first = alternatives.found.len() as u32;
    alternatives.found.extendSlice(whole.slice());
    return ImportSpecifier{ .one_of = Alternatives{ first: first, count: whole.len() as u32 }, };
}
fn findPathBelowWorkingDirectory(inputs: ScanInputs, path_expr: ExprId, alternatives: *FoundAlternatives, ): ImportSpecifier? {
    const asked = AskedOfDataFiles{};
    const found = findAlternatives(
        inputs,
        unsafe { &alternatives.written_names },
        unsafe { &asked },
        path_expr, .WorkingDirectory,
    ) ?? return null;
    if (!found.form.isFromOwnDirectory() || found.is_from_data_file) return null;
    const first = alternatives.found.len() as u32;
    alternatives.found.extendSlice(found.alternatives.slice());
    return ImportSpecifier{ .one_of = Alternatives{ first: first, count: found.alternatives.len() as u32 }, };
}
fn callAttributes(hir: *const HirFile!, kind: ImportSiteKind, options: ExprId): ExprId {
    switch (kind) {
        .import_call => return importCallAttributes(hir, options),
        .require, .import_meta_require => { if (isObject(hir, options)) return options; return NONE_ID; }
        else => return NONE_ID,
    }
}
fn isObject(hir: *const HirFile!, e: ExprId): bool {
    if (k := exprKind(hir, e)) { switch (k) { .object => return true, else => return false } }
    return false;
}
fn importCallAttributes(hir: *const HirFile!, options: ExprId): ExprId {
    if (with_val := unsafe { hir.importAttributeValue(options, KNOWN_WITH) }) { if (isObject(hir, with_val)) return with_val; }
    return NONE_ID;
}
