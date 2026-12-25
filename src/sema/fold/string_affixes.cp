// Source: bun-v1.5.0 src/sema/fold/string_affixes.rs | Eco: standalone
//! String prefix/suffix extraction, own-directory path folding, and module-export resolution.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type CallId = u32; pub type BranchesId = u32; pub type SymbolId = u32;
pub type PatId = u32; pub type PropId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const UNREACHABLE: u32 = 0xFFFF_FFFE;
pub const ATOM_NONE: Atom = 0; pub const ATOM_RESOLVE: Atom = 1; pub const ATOM_JOIN: Atom = 2;
pub const ATOM_GLOBAL_THIS: Atom = 3; pub const ATOM_GLOBAL: Atom = 4;
pub const ATOM_META_DIR: Atom = 5; pub const ATOM_META_DIRNAME: Atom = 6;
pub const ATOM_DEFAULT: Atom = 7; pub const ATOM_PATH: Atom = 8;
pub const ATOM_NODE_PATH: Atom = 9; pub const ATOM_CWD: Atom = 10;
pub const FLAG_ASYNC: u32 = 1 << 0; pub const FLAG_GENERATOR: u32 = 1 << 1;

pub struct ByteBuf {
    ptr: ([*]u8)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const u8): ByteBuf { let b = ByteBuf{}; b.appendSlice(s); return b; }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, b: u8) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = b; } _.len_val += 1; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn drainFront(*_, count: usize) {
        if (count == 0) return;
        if (count >= _.len_val) { _.len_val = 0; return; }
        const rem = _.len_val - count;
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < rem) : (i += 1) p[i] = p[count + i]; }
        _.len_val = rem;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct List<T> {
    ptr: ([*]T)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = val; } _.len_val += 1; }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn truncate(*_, n: usize) { if (n < _.len_val) _.len_val = n; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined; return empty[0..0];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined; return empty[0..0];
    }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ByteSpan { start: usize = 0, end: usize = 0 }

/// Flat arena-backed list of byte slices (equivalent to `Vec<Vec<u8>>` without nested RAII).
pub struct FlatBytesList {
    data: ByteBuf = ByteBuf{}, spans: List<ByteSpan> = List<ByteSpan>{},
    fn len(): usize { return _.spans.len_val; }
    fn isEmpty(): bool { return _.spans.len_val == 0; }
    fn pushBytes(*_, s: []const u8) {
        const start = _.data.len_val; _.data.appendSlice(s);
        _.spans.push(ByteSpan{ start: start, end: _.data.len_val });
    }
    fn at(idx: usize): []const u8 { const sp = _.spans.slice()[idx]; return _.data.slice()[sp.start..sp.end]; }
    fn last(): ([]const u8)? { return if (_.spans.len_val == 0) null else _.at(_.spans.len_val - 1); }
    fn first(): ([]const u8)? { return if (_.spans.len_val == 0) null else _.at(0); }
    fn pop(*_) { if (_.spans.len_val > 0) _.spans.len_val -= 1; }
    fn truncate(*_, n: usize) { _.spans.truncate(n); }
    ~init() {}
}

pub struct AtomInterner {
    buf: ByteBuf = ByteBuf{}, spans: List<ByteSpan> = List<ByteSpan>{},
    fn bytes(atom: Atom): []const u8 {
        const idx = @as(usize, atom);
        if (idx >= _.spans.len_val) return "";
        const sp = _.spans.slice()[idx];
        return _.buf.slice()[sp.start..sp.end];
    }
    fn intern(*_, text: []const u8): Atom {
        const cur = _.spans.slice(); const all = _.buf.slice();
        let i: usize = 0;
        while (i < cur.len) : (i += 1) {
            if (std.mem.eql(u8, all[cur[i].start..cur[i].end], text)) return @as(Atom, @intCast(i));
        }
        const start = _.buf.len_val; _.buf.appendSlice(text);
        const id = @as(Atom, @intCast(_.spans.len_val));
        _.spans.push(ByteSpan{ start: start, end: _.buf.len_val });
        return id;
    }
    ~init() {}
}

pub enum BinOp: u8 { Add, Or, Comma, Other }
pub enum Chain: u8 { No, Start, Continue }
pub enum CommonJsVariable: u8 { Dirname, Filename, Require, Exports, Module }
pub enum BindingStability: u8 { Stable, Stored, VisibleToEval, Dynamic }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum ImportSiteKind: u8 {
    Require, ImportMetaRequire, GetBuiltinModule, ImportCall,
    JsxRuntime, JsxPackage, ImportDecl, ExportFrom, ExportStar,
    ImportEquals, RequireResolve, ImportMetaResolve, MockModule,
    ImportByTestRunner, RequireByTestRunner,
}

pub union(enum) Constant { Undefined, Null, Boolean: bool, Number: f64, String: Atom, BigInt: u64 }
pub union(enum) Primitive { ConstantVal: Constant, Other }
pub union(enum) EvalValue { Known: Primitive, Unknown }
pub struct Folded { value: EvalValue = .Unknown }
pub struct PatternPair { prefix: Atom = ATOM_NONE, suffix: Atom = ATOM_NONE }
pub union(enum) ImportSpecifier { ConstantVal: Atom, Pattern: PatternPair, Unknown }
pub struct IdRange {
    start: u32 = 0, len_val: u32 = 0,
    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return @as(usize, _.len_val); }
}
pub struct Branches { yes: ExprId = ID_NONE, no: ExprId = ID_NONE }
pub struct HirCall { callee: ExprId = ID_NONE, args: IdRange = IdRange{}, chain: Chain = .No }
pub union(enum) FnBody { Expr: ExprId, Block: IdRange, None }
pub struct HirFn { flags: u32 = 0, params: IdRange = IdRange{}, body: FnBody = .None }
pub struct HirParam { pat: PatId = ID_NONE }
pub struct HirProp { kind: PropKind = .Init, key: Atom = ATOM_NONE, value: ExprId = ID_NONE }
pub union(enum) PropKey { Name: Atom, Computed }
pub struct MemberKeyInfo { object: ExprId = ID_NONE, key_kind: u8 = 0, name: Atom = ATOM_NONE }
pub struct DotData { object: ExprId = ID_NONE, name: Atom = ATOM_NONE, chain: Chain = .No }
pub struct IndexData { object: ExprId = ID_NONE, index_expr: ExprId = ID_NONE, chain: Chain = .No }
pub struct BinaryData { op: BinOp = .Other, left: ExprId = ID_NONE, right: ExprId = ID_NONE }
pub struct AssignData { has_op: bool = false, target: ExprId = ID_NONE, value: ExprId = ID_NONE }

pub union(enum) ExprKind {
    Missing, Ident: Atom, String: Atom, Number: f64, Template: IdRange,
    Dot: DotData, Index: IndexData, Binary: BinaryData, Assign: AssignData,
    Call: CallId, Cond: BranchesId, Await: ExprId, Fn: FnId, Object: IdRange,
    ImportMeta, TypeAssert: ExprId, Other,
}

pub struct HirExpr { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub union(enum) StmtKind { Return: ExprId, Other }
pub struct HirStmt { kind: StmtKind = .Other }
pub union(enum) Binding { Free, Symbol: SymbolId, Other }
pub union(enum) Decl { Var: PatId, Param: PatId, Fn: FnId, Other }
pub union(enum) Parent { None, Expr: ExprId, Stmt: StmtId }
pub struct StoreInfo { target: ExprId = ID_NONE }
pub struct FnBindInfo { returns: IdRange = IdRange{}, end: u32 = 0 }
pub struct PatternPropInit { source: ExprId = ID_NONE, path_start: u32 = 0, path_len: u32 = 0 }
pub union(enum) BindingInitializer { None, Function: FnId, Expression: ExprId, PatternProperty: PatternPropInit, Import }

pub struct SymbolInfo {
    decls_start: u32 = 0, decls_len: u32 = 0, stores_start: u32 = 0, stores_len: u32 = 0,
    stability: BindingStability = .Stable, visible_to_eval: bool = false,
    initializer: BindingInitializer = .None, imported_specifier: Atom = ATOM_NONE,
    imported_export: Atom = ATOM_NONE, has_imported_export: bool = false,
}

pub struct HirFile {
    exprs: []const HirExpr = [], stmts: []const HirStmt = [], calls: []const HirCall = [],
    fns: []const HirFn = [], params: []const HirParam = [], props: []const HirProp = [],
    branches_list: []const Branches = [], id_pool: []const u32 = [],
    template_text_ranges: []const IdRange = [],

    fn skipTypeAssertions(start: ExprId): ExprId {
        let e = start;
        while (@as(usize, e) < _.exprs.len) {
            switch (_.exprs[@as(usize, e)].kind) { .TypeAssert inner => { e = inner; }, else => return e }
        }
        return e;
    }
    fn ids(r: IdRange): []const u32 {
        const s = @as(usize, r.start); const l = @as(usize, r.len_val);
        if (s + l > _.id_pool.len) { let empty: [0]u32 = undefined; return empty[0..0]; }
        return _.id_pool[s..s + l];
    }
    fn idAt(r: IdRange, idx: usize): u32 { const s = _.ids(r); return if (idx >= s.len) ID_NONE else s[idx]; }
    fn templateTexts(exprs: IdRange): IdRange {
        const s = @as(usize, exprs.start);
        return if (s < _.template_text_ranges.len) _.template_text_ranges[s] else IdRange{};
    }
    fn getBranches(id: BranchesId): Branches {
        const idx = @as(usize, id);
        return if (idx >= _.branches_list.len) Branches{} else _.branches_list[idx];
    }
    fn memberKey(e: ExprId): MemberKeyInfo? {
        if (@as(usize, e) >= _.exprs.len) return null;
        return switch (_.exprs[@as(usize, e)].kind) {
            .Dot d => MemberKeyInfo{ object: d.object, key_kind: 0, name: d.name },
            .Index idx => {
                const k = _.skipTypeAssertions(idx.index_expr);
                if (@as(usize, k) < _.exprs.len) {
                    switch (_.exprs[@as(usize, k)].kind) {
                        .String atom => return MemberKeyInfo{ object: idx.object, key_kind: 0, name: atom },
                        else => {},
                    }
                }
                return MemberKeyInfo{ object: idx.object, key_kind: 2, name: ATOM_NONE };
            },
            else => null,
        };
    }
    fn endsBefore(a: ExprId, b: ExprId): bool {
        if (@as(usize, a) >= _.exprs.len || @as(usize, b) >= _.exprs.len) return false;
        return _.exprs[@as(usize, a)].end <= _.exprs[@as(usize, b)].pos;
    }
    fn runtimePropertyKey(prop: PropId): PropKey {
        if (@as(usize, prop) >= _.props.len) return .Computed;
        const k = _.props[@as(usize, prop)].key;
        return if (k != ATOM_NONE) .Name(k) else .Computed;
    }
}

pub struct BoundView {
    expr_bindings: []const Binding = [], expr_parents: []const Parent = [],
    expr_dynamic_scope: []const bool = [], expr_import_site: []const ImportSiteKind? = [],
    pat_declared_symbol: []const SymbolId = [], pat_has_initializer: []const bool = [],
    symbols: []const SymbolInfo = [], decls_pool: []const Decl = [],
    stores_pool: []const StoreInfo = [], path_atoms_pool: []const Atom = [],
    fn_infos: []const FnBindInfo = [], fn_returns_pool: []const StmtId = [],
    import_meta_modified: bool = false,

    fn binding(e: ExprId): Binding {
        const idx = @as(usize, e); return if (idx >= _.expr_bindings.len) .Other else _.expr_bindings[idx];
    }
    fn parentOfExpr(e: ExprId): Parent {
        const idx = @as(usize, e); return if (idx >= _.expr_parents.len) .None else _.expr_parents[idx];
    }
    fn hasDynamicLookup(e: ExprId): bool {
        const idx = @as(usize, e); return if (idx >= _.expr_dynamic_scope.len) false else _.expr_dynamic_scope[idx];
    }
    fn callSiteKind(e: ExprId): ImportSiteKind? {
        const idx = @as(usize, e); return if (idx >= _.expr_import_site.len) null else _.expr_import_site[idx];
    }
    fn symbol(sym: SymbolId): SymbolInfo {
        const idx = @as(usize, sym); return if (idx >= _.symbols.len) SymbolInfo{} else _.symbols[idx];
    }
    fn declsOf(sym: SymbolId): []const Decl {
        const info = _.symbol(sym); const s = @as(usize, info.decls_start); const l = @as(usize, info.decls_len);
        if (s + l > _.decls_pool.len) { let empty: [0]Decl = undefined; return empty[0..0]; }
        return _.decls_pool[s..s + l];
    }
    fn storesTo(sym: SymbolId): []const StoreInfo {
        const info = _.symbol(sym); const s = @as(usize, info.stores_start); const l = @as(usize, info.stores_len);
        if (s + l > _.stores_pool.len) { let empty: [0]StoreInfo = undefined; return empty[0..0]; }
        return _.stores_pool[s..s + l];
    }
    fn patternPath(p: PatternPropInit): []const Atom {
        const s = @as(usize, p.path_start); const l = @as(usize, p.path_len);
        if (s + l > _.path_atoms_pool.len) { let empty: [0]Atom = undefined; return empty[0..0]; }
        return _.path_atoms_pool[s..s + l];
    }
    fn isStableBinding(sym: SymbolId): bool { return _.symbol(sym).stability == .Stable; }
    fn isStableBesideEvals(sym: SymbolId): bool {
        const st = _.symbol(sym).stability; return st == .Stable || st == .VisibleToEval;
    }
    fn isVisibleToEval(sym: SymbolId): bool { return _.symbol(sym).visible_to_eval; }
    fn declaredSymbol(pat: PatId): SymbolId {
        const idx = @as(usize, pat); return if (idx >= _.pat_declared_symbol.len) ID_NONE else _.pat_declared_symbol[idx];
    }
    fn patHasInitializer(pat: PatId): bool {
        const idx = @as(usize, pat); return if (idx >= _.pat_has_initializer.len) false else _.pat_has_initializer[idx];
    }
    fn fnReturns(fn_id: FnId): []const StmtId {
        const idx = @as(usize, fn_id);
        if (idx >= _.fn_infos.len) { let empty: [0]StmtId = undefined; return empty[0..0]; }
        const r = _.fn_infos[idx].returns; const s = @as(usize, r.start); const l = @as(usize, r.len_val);
        if (s + l > _.fn_returns_pool.len) { let empty: [0]StmtId = undefined; return empty[0..0]; }
        return _.fn_returns_pool[s..s + l];
    }
}

pub struct EvaluatorView {
    max_string_bytes: usize = 1 << 16, over_limit: bool = false,
    fn toConstant(val: Primitive): Constant { return switch (val) { .ConstantVal c => c, .Other => .Undefined }; }
    fn isString(val: Primitive): bool {
        return switch (val) { .ConstantVal c => switch (c) { .String => true, else => false }, .Other => false };
    }
    fn pushText(atoms: AtomInterner, out: *ByteBuf, val: Primitive) {
        switch (val) {
            .ConstantVal c => switch (c) {
                .String a => out.appendSlice(atoms.bytes(a)),
                .Boolean b => out.appendSlice(if (b) "true" else "false"),
                .Null => out.appendSlice("null"),
                .Undefined => out.appendSlice("undefined"),
                .Number n => { let tmp: [64]u8 = undefined; out.appendSlice(std.fmt.bufPrint(&tmp, "{d}", .{n}) catch ""); },
                .BigInt bi => { let tmp: [32]u8 = undefined; out.appendSlice(std.fmt.bufPrint(&tmp, "{d}", .{bi}) catch ""); },
            },
            .Other => {},
        }
    }
    fn addAll(values: []const EvalValue): EvalValue {
        if (values.len == 0) return .Unknown;
        let acc: f64 = 0.0;
        for (v of values) {
            switch (v) {
                .Known p => switch (p) {
                    .ConstantVal c => switch (c) {
                        .Number n => { acc += n; },
                        .Boolean b => { acc += if (b) 1.0 else 0.0; },
                        else => return .Unknown,
                    },
                    .Other => return .Unknown,
                },
                .Unknown => return .Unknown,
            }
        }
        return .Known(.ConstantVal(.Number(acc)));
    }
    fn noteOverLimit(*_) { _.over_limit = true; }
}

pub union(enum) Part { Known: Primitive, Expr: ExprId, LastPathSegment: ExprId, Unknown }
pub enum ExpansionTag: u8 { Known, Parts, Alternatives, OwnDirectory, Unknown }
pub struct Expansion {
    tag: ExpansionTag = .Unknown, known_val: Primitive = .Other,
    parts: List<Part> = List<Part>{}, alternatives: List<ExprId> = List<ExprId>{},
    static fn fromKnown(val: Primitive): Expansion { return Expansion{ tag: .Known, known_val: val }; }
    static fn fromParts(move p: List<Part>): Expansion { return Expansion{ tag: .Parts, parts: move p }; }
    static fn fromAlternatives(move a: List<ExprId>): Expansion { return Expansion{ tag: .Alternatives, alternatives: move a }; }
    static fn ownDirectory(): Expansion { return Expansion{ tag: .OwnDirectory }; }
    static fn unknown(): Expansion { return Expansion{ tag: .Unknown }; }
    ~init() {}
}

pub enum Nesting: u8 { Outermost, InAlternative }
pub struct Affix { text: ByteBuf = ByteBuf{}, is_whole_value: bool = false, starts_at_own_directory: bool = false, ~init() {} }
pub struct SharedPrefix { text: ByteBuf = ByteBuf{}, shortest_whole_value: usize? = null, ~init() {} }
pub struct PathWriteEntry { expr: ExprId = ID_NONE, path: Atom = ATOM_NONE }

pub enum PathFunction: u8 {
    Join, Resolve,
    /// Every export of `path` but `resolve` is followed like `join`.
    static fn of(export_atom: Atom): PathFunction { return if (export_atom == ATOM_RESOLVE) .Resolve else .Join; }
}
pub struct PathEnd { function: PathFunction = .Join, is_followed: bool = false }

pub struct PathBelowFolder {
    segments: FlatBytesList = FlatBytesList{}, ends_with_slash: bool = false,
    fn push(*_, text: []const u8, function: PathFunction): bool {
        if ((function == .Resolve && text.len > 0 && text[0] == '/') || bytesContainChar(text, '\\')) return false;
        if (text.len > 0) _.ends_with_slash = text[text.len - 1] == '/';
        let start: usize = 0; let i: usize = 0;
        while (i <= text.len) : (i += 1) {
            if (i == text.len || text[i] == '/') {
                const seg = text[start..i];
                if (seg.len == 0 || std.mem.eql(u8, seg, ".")) {
                } else if (std.mem.eql(u8, seg, "..")) {
                    let pop_prev = false;
                    if (last_seg := _.segments.last()) { if (!std.mem.eql(u8, last_seg, "..")) pop_prev = true; }
                    if (pop_prev) _.segments.pop() else _.segments.pushBytes(seg);
                } else {
                    _.segments.pushBytes(seg);
                }
                start = i + 1;
            }
        }
        return true;
    }
    fn leavesFolder(): bool {
        if (first_seg := _.segments.first()) return std.mem.eql(u8, first_seg, "..");
        return false;
    }
    fn write(end: PathEnd): ByteBuf {
        let written = ByteBuf{}; let i: usize = 0;
        while (i < _.segments.len()) : (i += 1) { written.push('/'); written.appendSlice(_.segments.at(i)); }
        if (end.is_followed || (end.function == .Join && _.ends_with_slash)) written.push('/');
        return written;
    }
    ~init() {}
}

pub struct SmallAtomVec {
    items: [16]Atom = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], len_val: usize = 0,
    fn push(*_, atom: Atom) { if (_.len_val < 16) { _.items[_.len_val] = atom; _.len_val += 1; } }
    fn pop(*_): Atom? { if (_.len_val == 0) return null; _.len_val -= 1; return _.items[_.len_val]; }
    fn last(): Atom? { return if (_.len_val == 0) null else _.items[_.len_val - 1]; }
    fn slice(): []const Atom { return _.items[0.._.len_val]; }
}

pub struct MembersMemoEntry { symbol: SymbolId = ID_NONE, is_some: bool = false, members: SmallAtomVec = SmallAtomVec{} }
pub struct MembersBehindNames {
    entries: List<MembersMemoEntry> = List<MembersMemoEntry>{},
    fn find(symbol: SymbolId): MembersMemoEntry? {
        for (entry of _.entries.slice()) { if (entry.symbol == symbol) return entry; }
        return null;
    }
    fn insert(*_, symbol: SymbolId, is_some: bool, members: SmallAtomVec) {
        for (*entry of _.entries.sliceMut()) {
            if (entry.symbol == symbol) { entry.is_some = is_some; entry.members = members; return; }
        }
        _.entries.push(MembersMemoEntry{ symbol: symbol, is_some: is_some, members: members });
    }
    ~init() {}
}

/// What may stand between a name and the module that it comes from.
pub struct Passes { awaited_imports: bool = false, wrappers: bool = false, variables_assigned_once: bool = false }

pub struct FolderState {
    hir: HirFile = HirFile{}, bound: BoundView = BoundView{}, atoms: AtomInterner = AtomInterner{},
    evaluator: EvaluatorView = EvaluatorView{}, folded_exprs: []const Folded = [],
    replaced_by_define: []const bool = [], loader_names: []const CommonJsVariable? = [],
    paths_written_from_own_directory: List<PathWriteEntry> = List<PathWriteEntry>{},
    has_followed_path_call: bool = false,

    fn folded(e: ExprId): Folded { const i = @as(usize, e); return if (i >= _.folded_exprs.len) Folded{} else _.folded_exprs[i]; }
    fn isReplacedByDefine(e: ExprId): bool { const i = @as(usize, e); return if (i >= _.replaced_by_define.len) false else _.replaced_by_define[i]; }
    fn findLoaderName(e: ExprId): CommonJsVariable? { const i = @as(usize, e); return if (i >= _.loader_names.len) null else _.loader_names[i]; }
    fn hasStaticLookup(e: ExprId): bool { return !_.bound.hasDynamicLookup(e); }

    fn findConstInitializer(e: ExprId): ExprId? {
        if (s := settledSymbol(_.hir, _.bound, e)) {
            switch (_.bound.symbol(s).initializer) {
                .Expression init_expr => { if (_.hir.endsBefore(init_expr, e)) return init_expr; },
                else => {},
            }
        }
        return null;
    }

    fn collectAddends(outermost: ExprId): List<ExprId> {
        let out = List<ExprId>{}; let stack = List<ExprId>{};
        stack.push(outermost);
        while (cur := stack.pop()) {
            const e = _.hir.skipTypeAssertions(cur);
            if (@as(usize, e) < _.hir.exprs.len) {
                switch (_.hir.exprs[@as(usize, e)].kind) {
                    .Binary bin => { if (bin.op == .Add) { stack.push(bin.right); stack.push(bin.left); continue; } },
                    else => {},
                }
            }
            out.push(e);
        }
        return out;
    }

    fn findSpecifier(*_, argument: ExprId): ImportSpecifier {
        switch (_.folded(argument).value) {
            .Known value => return switch (_.evaluator.toConstant(value)) { .String text => .ConstantVal(text), else => .Unknown },
            .Unknown => {},
        }
        let prefix = _.collectPrefix(argument, .Outermost);
        if (prefix.is_whole_value) return .ConstantVal(_.atoms.intern(prefix.text.slice()));
        const remaining_bytes = if (_.evaluator.max_string_bytes > prefix.text.len_val) _.evaluator.max_string_bytes - prefix.text.len_val else 0;
        let suffix = _.collectSuffix(argument, remaining_bytes, .Outermost);
        trimLeadSurrogateAtEnd(*prefix.text);
        trimTrailSurrogateAtStart(*suffix.text);
        if (prefix.text.isEmpty() && suffix.text.isEmpty()) return .Unknown;
        return .Pattern(PatternPair{ prefix: _.atoms.intern(prefix.text.slice()), suffix: _.atoms.intern(suffix.text.slice()) });
    }

    fn startsAtOwnDirectory(*_, argument: ExprId): bool {
        const prefix = _.collectPrefix(argument, .Outermost);
        return prefix.starts_at_own_directory;
    }

    fn notePathWrittenFromOwnDirectory(*_, e: ExprId, end_atom: Atom) {
        if (!endsInNameWithExtension(_.atoms.bytes(end_atom))) return;
        const path = _.collectPrefix(e, .Outermost);
        if (path.is_whole_value && path.starts_at_own_directory) {
            _.paths_written_from_own_directory.push(PathWriteEntry{ expr: e, path: _.atoms.intern(path.text.slice()) });
        }
    }

    fn startsWithWholePathMadeByCall(argument: ExprId): bool {
        let start = argument; let is_joined = false;
        while (true) {
            start = _.hir.skipTypeAssertions(start);
            if (@as(usize, start) >= _.hir.exprs.len) return false;
            let first_part: ExprId? = null;
            switch (_.hir.exprs[@as(usize, start)].kind) {
                .Ident => { if (_.namesOwnDirectory(start)) return is_joined; first_part = _.findConstInitializer(start); },
                .Dot => { if (_.namesOwnDirectory(start)) return is_joined; },
                .Template exprs => {
                    const texts = _.hir.ids(_.hir.templateTexts(exprs));
                    const is_first = if (texts.len == 0) true else _.atoms.bytes(texts[0]).len == 0;
                    const ids = _.hir.ids(exprs);
                    if (is_first && ids.len > 0) first_part = ids[0];
                },
                .Binary bin => {
                    if (bin.op == .Add) {
                        const addends = _.collectAddends(start);
                        if (!addends.isEmpty()) first_part = addends.slice()[0];
                    }
                },
                .Call call_id => {
                    if (@as(usize, call_id) < _.hir.calls.len) {
                        const call = _.hir.calls[@as(usize, call_id)];
                        if (_.isDirnameOfOwnFile(call) || _.asksForWorkingDirectory(call)) return true;
                        if (func := _.findPathJoiningCall(call)) {
                            if (func == ATOM_RESOLVE) return true;
                            is_joined = true;
                            const args = _.hir.ids(call.args);
                            if (args.len > 0) first_part = args[0];
                        }
                    }
                },
                else => {},
            }
            if (fp := first_part) { start = fp; } else return false;
        }
    }

    fn asksForWorkingDirectory(call: HirCall): bool {
        if (call.chain != .No || !call.args.isEmpty()) return false;
        if (mk := _.hir.memberKey(_.hir.skipTypeAssertions(call.callee))) {
            return mk.key_kind == 0 && std.mem.eql(u8, _.atoms.bytes(mk.name), "cwd") && isProcess(_.hir, _.bound, mk.object);
        }
        return false;
    }

    fn expand(*_, e_in: ExprId): Expansion {
        const e = _.hir.skipTypeAssertions(e_in);
        switch (_.folded(e).value) { .Known value => return Expansion.fromKnown(value), .Unknown => {} }
        if (@as(usize, e) >= _.hir.exprs.len) return Expansion.unknown();
        switch (_.hir.exprs[@as(usize, e)].kind) {
            .Template exprs => return _.expandTemplate(exprs),
            .Binary bin => return if (bin.op == .Add) _.expandAddition(e) else Expansion.unknown(),
            .Ident => {
                if (_.namesOwnDirectory(e)) return Expansion.ownDirectory();
                if (initializer := _.findConstInitializer(e)) {
                    const init_skip = _.hir.skipTypeAssertions(initializer);
                    if (@as(usize, init_skip) < _.hir.exprs.len) {
                        switch (_.hir.exprs[@as(usize, init_skip)].kind) {
                            .Call call_id => {
                                if (@as(usize, call_id) < _.hir.calls.len && _.isDirnameOfOwnFile(_.hir.calls[@as(usize, call_id)])) {
                                    return Expansion.ownDirectory();
                                }
                            },
                            else => {},
                        }
                    }
                    let parts = List<Part>{}; parts.push(.Expr(initializer));
                    return Expansion.fromParts(move parts);
                }
                return Expansion.unknown();
            },
            .Dot => return if (_.namesOwnDirectory(e)) Expansion.ownDirectory() else Expansion.unknown(),
            .Call call_id => {
                if (@as(usize, call_id) >= _.hir.calls.len) return Expansion.unknown();
                const call = _.hir.calls[@as(usize, call_id)];
                return if (_.isDirnameOfOwnFile(call)) Expansion.ownDirectory() else _.expandCall(call);
            },
            .Cond => return Expansion.fromAlternatives(_.collectAlternatives(e)),
            else => return Expansion.unknown(),
        }
    }

    fn namesOwnDirectory(e: ExprId): bool {
        if (mk := _.hir.memberKey(e)) {
            if (mk.key_kind != 0) return false;
            const obj = _.hir.skipTypeAssertions(mk.object);
            if (@as(usize, obj) >= _.hir.exprs.len) return false;
            const is_meta = switch (_.hir.exprs[@as(usize, obj)].kind) { .ImportMeta => true, else => false };
            const is_dot = switch (_.hir.exprs[@as(usize, e)].kind) { .Dot d => d.chain == .No, else => false };
            return is_meta && (mk.name == ATOM_META_DIR || mk.name == ATOM_META_DIRNAME)
                && is_dot && !_.isReplacedByDefine(e) && !_.bound.import_meta_modified;
        }
        if (ln := _.findLoaderName(e)) return ln == .Dirname;
        return false;
    }

    fn isDirnameOfOwnFile(call: HirCall): bool {
        if (call.chain != .No || call.args.len() != 1) return false;
        if (f := findExportOfPathModuleNoFold(_.hir, _.bound, call.callee)) {
            return f == ATOM_META_DIRNAME && namesOwnFile(_.hir, _.bound, _.hir.idAt(call.args, 0));
        }
        return false;
    }

    fn collectAlternatives(conditional: ExprId): List<ExprId> {
        let alternatives = List<ExprId>{}; let stack = List<ExprId>{};
        stack.push(conditional);
        while (cur := stack.pop()) {
            const e = _.hir.skipTypeAssertions(cur);
            if (@as(usize, e) < _.hir.exprs.len) {
                switch (_.hir.exprs[@as(usize, e)].kind) {
                    .Cond branches_id => {
                        const br = _.hir.getBranches(branches_id);
                        stack.push(br.no); stack.push(br.yes); continue;
                    },
                    else => {},
                }
            }
            alternatives.push(e);
        }
        return alternatives;
    }

    fn expandTemplate(exprs: IdRange): Expansion {
        const texts = _.hir.ids(_.hir.templateTexts(exprs));
        const subs = _.hir.ids(exprs);
        let parts = List<Part>{}; parts.ensureCap(2 * subs.len + 1);
        if (texts.len > 0) parts.push(.Known(.ConstantVal(.String(texts[0]))));
        let i: usize = 0;
        while (i < subs.len) : (i += 1) {
            parts.push(.Expr(subs[i]));
            if (i + 1 < texts.len) parts.push(.Known(.ConstantVal(.String(texts[i + 1]))));
        }
        return Expansion.fromParts(move parts);
    }

    fn expandAddition(outermost: ExprId): Expansion {
        const addends = _.collectAddends(outermost); const sl = addends.slice();
        let first_string: usize? = null; let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (_.isSurelyString(sl[i])) { first_string = i; break; } }
        let fs_idx: usize = 0;
        if (idx := first_string) { fs_idx = idx; } else return Expansion.unknown();
        const leading = sl[0..fs_idx]; const concatenated = sl[fs_idx..];
        let parts = List<Part>{}; parts.ensureCap(concatenated.len + 1);
        if (leading.len > 0) {
            let vals = List<EvalValue>{};
            for (addend of leading) vals.push(_.folded(addend).value);
            switch (_.evaluator.addAll(vals.slice())) {
                .Known sum => parts.push(.Known(sum)),
                .Unknown => parts.push(.Unknown),
            }
        }
        for (addend of concatenated) parts.push(.Expr(addend));
        return Expansion.fromParts(move parts);
    }

    fn expandEncodedText(*_, call: HirCall): Expansion? {
        const callee = _.hir.skipTypeAssertions(call.callee);
        if (@as(usize, callee) >= _.hir.exprs.len) return null;
        let name_atom: Atom = ATOM_NONE;
        switch (_.hir.exprs[@as(usize, callee)].kind) { .Ident n => { name_atom = n; }, else => return null }
        let kind: u8 = 0;
        if (k := findEncoder(_.atoms.bytes(name_atom))) { kind = k; } else return null;
        const is_global = switch (_.bound.binding(callee)) { .Free => _.hasStaticLookup(callee), else => false };
        if (!is_global || call.chain != .No) return null;
        const args = _.hir.ids(call.args);
        if (args.len == 0) return null;
        const text = _.collectPrefix(args[0], .InAlternative);
        if (!text.is_whole_value) return null;
        if (encoded := applyEncoder(kind, text.text.slice())) {
            const atom = _.atoms.intern(encoded.slice());
            _.has_followed_path_call = true;
            return Expansion.fromKnown(.ConstantVal(.String(atom)));
        }
        return null;
    }

    fn expandCall(*_, call: HirCall): Expansion {
        if (encoded := _.expandEncodedText(call)) return encoded;
        const args = _.hir.ids(call.args);
        if (args.len > 0) {
            if (func := _.findPathJoiningCall(call)) {
                if (from_own := _.expandPathFromOwnDirectory(call, func)) {
                    _.has_followed_path_call = true;
                    return from_own;
                }
                let parts = List<Part>{}; parts.push(.Unknown); parts.push(.LastPathSegment(args[args.len - 1]));
                return Expansion.fromParts(move parts);
            }
        }
        return Expansion.unknown();
    }

    fn expandPathFromOwnDirectory(*_, call: HirCall, func_atom: Atom): Expansion? {
        const function = PathFunction.of(func_atom);
        const args = _.hir.ids(call.args);
        if (args.len == 0) return null;
        const first = args[0];
        if (_.expand(first).tag != .OwnDirectory) return null;
        let path = PathBelowFolder{}; let computed: ExprId? = null; let idx: usize = 1;
        while (idx < args.len) : (idx += 1) {
            const arg = args[idx];
            switch (_.folded(arg).value) {
                .Known value => {
                    if (!_.evaluator.isString(value)) return null;
                    let text = ByteBuf{}; _.evaluator.pushText(_.atoms, *text, value);
                    if (!path.push(text.slice(), function)) return null;
                },
                .Unknown => { computed = arg; idx += 1; break; },
            }
        }
        if (computed != null && (path.leavesFolder() || idx < args.len)) return null;
        const written_buf = path.write(PathEnd{ function: function, is_followed: computed != null });
        const written_atom = _.atoms.intern(written_buf.slice());
        let parts = List<Part>{}; parts.push(.Expr(first)); parts.push(.Known(.ConstantVal(.String(written_atom))));
        if (c := computed) parts.push(.Expr(c));
        return Expansion.fromParts(move parts);
    }

    fn isSurelyString(e: ExprId): bool {
        let visited = List<ExprId>{}; let stack = List<ExprId>{}; stack.push(e);
        while (cur := stack.pop()) {
            const candidate = _.hir.skipTypeAssertions(cur);
            switch (_.folded(candidate).value) {
                .Known value => { if (_.evaluator.isString(value)) return true; continue; },
                .Unknown => {},
            }
            if (@as(usize, candidate) >= _.hir.exprs.len) continue;
            switch (_.hir.exprs[@as(usize, candidate)].kind) {
                .Template => return true,
                .Binary bin => { if (bin.op == .Add) { stack.push(bin.left); stack.push(bin.right); } },
                .Ident => {
                    if (_.namesOwnDirectory(candidate)) return true;
                    if (init_expr := _.findConstInitializer(candidate)) {
                        if (!listContainsU32(visited.slice(), init_expr)) { visited.push(init_expr); stack.push(init_expr); }
                    }
                },
                .Dot => { if (_.namesOwnDirectory(candidate)) return true; },
                .Call call_id => {
                    if (@as(usize, call_id) < _.hir.calls.len && _.findPathJoiningCall(_.hir.calls[@as(usize, call_id)]) != null) return true;
                },
                else => {},
            }
        }
        return false;
    }

    fn collectPrefix(*_, root: ExprId, nesting: Nesting): Affix {
        const max_bytes = _.evaluator.max_string_bytes;
        let text = ByteBuf{}; let piece = ByteBuf{}; let stack = List<Part>{}; stack.push(.Expr(root));
        let starts_at_own_dir = false; let is_whole_value = true;
        while (part := stack.pop()) {
            let value: Primitive = .Other; let have_value = false;
            switch (part) {
                .Known v => { value = v; have_value = true; },
                .Expr e => {
                    const exp = _.expand(e);
                    if (exp.tag == .Known) { value = exp.known_val; have_value = true; }
                    else if (exp.tag == .Parts) {
                        const ps = exp.parts.slice(); let i = ps.len;
                        while (i > 0) { i -= 1; stack.push(ps[i]); }
                        continue;
                    } else if (exp.tag == .OwnDirectory && text.isEmpty() && nesting == .Outermost) {
                        text.push('.'); starts_at_own_dir = true; continue;
                    } else if (exp.tag == .Alternatives) {
                        const shared = _.collectSharedPrefix(exp.alternatives.slice(), nesting);
                        if (text.len_val + shared.text.len_val > max_bytes) _.evaluator.noteOverLimit()
                        else pushWtf8(*text, shared.text.slice());
                        is_whole_value = false; break;
                    } else { is_whole_value = false; break; }
                },
                .LastPathSegment => { is_whole_value = false; break; },
                .Unknown => { is_whole_value = false; break; },
            }
            if (!have_value) { is_whole_value = false; break; }
            piece.clear(); _.evaluator.pushText(_.atoms, *piece, value);
            if (text.len_val + piece.len_val > max_bytes) { _.evaluator.noteOverLimit(); is_whole_value = false; break; }
            pushWtf8(*text, piece.slice());
        }
        const sl = text.slice();
        const is_path_from_folder = hasPrefixBytes(sl, "./") || (is_whole_value && std.mem.eql(u8, sl, "."));
        if (starts_at_own_dir && !is_path_from_folder) return Affix{};
        return Affix{ text: move text, is_whole_value: is_whole_value, starts_at_own_directory: starts_at_own_dir };
    }

    fn collectSharedPrefix(*_, alternatives: []const ExprId, nesting: Nesting): SharedPrefix {
        let shared = SharedPrefix{};
        if (nesting != .Outermost) return shared;
        let idx: usize = 0;
        while (idx < alternatives.len) : (idx += 1) {
            let prefix = _.collectPrefix(alternatives[idx], .InAlternative);
            if (prefix.is_whole_value) {
                const shortest = shared.shortest_whole_value ?? std.math.maxInt(usize);
                shared.shortest_whole_value = if (prefix.text.len_val < shortest) prefix.text.len_val else shortest;
            }
            if (idx == 0) { shared.text = move prefix.text; }
            else { shared.text.truncate(sharedPrefixLength(shared.text.slice(), prefix.text.slice())); }
        }
        return shared;
    }

    fn collectSharedSuffix(*_, alternatives: []const ExprId, max_bytes: usize, nesting: Nesting): ByteBuf {
        if (nesting != .Outermost) return ByteBuf{};
        const prefix = _.collectSharedPrefix(alternatives, nesting);
        let max_length: usize = std.math.maxInt(usize);
        if (shortest := prefix.shortest_whole_value) {
            max_length = if (shortest > prefix.text.len_val) shortest - prefix.text.len_val else 0;
        }
        let shared = ByteBuf{}; let idx: usize = 0;
        while (idx < alternatives.len) : (idx += 1) {
            let suffix = _.collectSuffix(alternatives[idx], max_bytes, .InAlternative);
            const compared = if (idx == 0) suffix.text.slice() else shared.slice();
            max_length = sharedSuffixLength(compared, suffix.text.slice(), max_length);
            if (idx == 0) shared = move suffix.text;
        }
        if (shared.len_val > max_length) shared.drainFront(shared.len_val - max_length);
        return shared;
    }

    fn collectSuffix(*_, root: ExprId, max_bytes: usize, nesting: Nesting): Affix {
        let pieces = FlatBytesList{}; let length: usize = 0;
        let segment_starts = List<usize>{}; let stack = List<Part>{}; stack.push(.Expr(root));
        let is_whole_value = true;
        while (part := stack.pop()) {
            let value: Primitive = .Other; let have_value = false;
            switch (part) {
                .Known v => { value = v; have_value = true; },
                .Expr e => {
                    const exp = _.expand(e);
                    if (exp.tag == .Known) { value = exp.known_val; have_value = true; }
                    else if (exp.tag == .Parts) { stack.appendSlice(exp.parts.slice()); continue; }
                    else if (exp.tag == .Alternatives) {
                        const rem = if (max_bytes > length) max_bytes - length else 0;
                        let piece = _.collectSharedSuffix(exp.alternatives.slice(), rem, nesting);
                        if (!segment_starts.isEmpty()) * = trimToLastSegment(*piece);
                        length += piece.len_val; pieces.pushBytes(piece.slice());
                        is_whole_value = false; break;
                    } else { is_whole_value = false; break; }
                },
                .LastPathSegment argument => { segment_starts.push(pieces.len()); stack.push(.Expr(argument)); continue; },
                .Unknown => { is_whole_value = false; break; },
            }
            if (!have_value) { is_whole_value = false; break; }
            let piece = ByteBuf{}; _.evaluator.pushText(_.atoms, *piece, value);
            const starts_segment = !segment_starts.isEmpty() && trimToLastSegment(*piece);
            if (length + piece.len_val > max_bytes) { _.evaluator.noteOverLimit(); is_whole_value = false; break; }
            length += piece.len_val; pieces.pushBytes(piece.slice());
            if (starts_segment) { is_whole_value = false; break; }
        }
        discardDotSegments(*pieces, *segment_starts);
        let text = ByteBuf{}; text.ensureCap(length);
        let i = pieces.len();
        while (i > 0) { i -= 1; pushWtf8(*text, pieces.at(i)); }
        return Affix{ text: move text, is_whole_value: is_whole_value, starts_at_own_directory: false };
    }

    fn findPathJoiningCall(call: HirCall): Atom? {
        return if (call.chain == .No) _.findPathJoiningFunction(call.callee) else null;
    }

    fn findPathJoiningFunction(callee: ExprId): Atom? {
        if (members := walkToModule(_.hir, _.bound, callee, _.folded_exprs, true, Passes{}, null)) {
            if (members.len_val == 1 && (members.items[0] == ATOM_JOIN || members.items[0] == ATOM_RESOLVE)) {
                return members.items[0];
            }
        }
        return null;
    }

    ~init() {}
}

pub fn endsInNameWithExtension(text: []const u8): bool {
    const name = afterLastChar(text, '/');
    if (dot := lastIndexOfChar(name, '.')) return dot != 0 && dot + 1 != name.len;
    return false;
}

pub fn findExportOfPathModuleNoFold(hir: HirFile, bound: BoundView, named: ExprId): Atom? {
    let empty_folded: [0]Folded = undefined;
    if (members := walkToModule(hir, bound, named, empty_folded[0..0], false, Passes{}, null)) {
        if (members.len_val == 1) return members.items[0];
    }
    return null;
}

pub fn findExportOfModuleWith(
    hir: HirFile, bound: BoundView, callee: ExprId, folded_exprs: []const Folded,
    use_folded: bool, passes: Passes, known_memo: *MembersBehindNames?,
): Atom? {
    if (members := walkToModule(hir, bound, callee, folded_exprs, use_folded, passes, known_memo)) {
        if (members.len_val == 1) return members.items[0];
    }
    return null;
}

pub fn findMembersBelowModule(
    hir: HirFile, bound: BoundView, callee: ExprId, folded_exprs: []const Folded,
    use_folded: bool, passes: Passes,
): SmallAtomVec? {
    return walkToModule(hir, bound, callee, folded_exprs, use_folded, passes, null);
}

/// Whether `callee` is `function (mod) { return mod && mod.__esModule ? mod : { default: mod }; }`.
fn wrapsAsDefault(hir: HirFile, bound: BoundView, callee_in: ExprId): bool {
    const callee = hir.skipTypeAssertions(callee_in);
    let sym_id: SymbolId = ID_NONE;
    if (s := settledSymbol(hir, bound, callee)) { sym_id = s; } else return false;
    let fn_opt: FnId? = null;
    switch (bound.symbol(sym_id).initializer) {
        .Function f => { fn_opt = f; },
        .Expression written_in => {
            const written = hir.skipTypeAssertions(written_in);
            if (@as(usize, written) < hir.exprs.len) {
                switch (hir.exprs[@as(usize, written)].kind) {
                    .Binary bin => { fn_opt = findFunctionExpr(hir, if (bin.op == .Or) bin.right else written); },
                    else => { fn_opt = findFunctionExpr(hir, written); },
                }
            }
        },
        else => {},
    }
    if (f := fn_opt) return returnsParameterAsDefault(hir, bound, f);
    return false;
}

fn findFunctionExpr(hir: HirFile, e_in: ExprId): FnId? {
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return null;
    return switch (hir.exprs[@as(usize, e)].kind) { .Fn f => f, else => null };
}

fn returnsParameterAsDefault(hir: HirFile, bound: BoundView, fn_id: FnId): bool {
    if (@as(usize, fn_id) >= hir.fns.len) return false;
    const func = hir.fns[@as(usize, fn_id)];
    const param_ids = hir.ids(func.params);
    if (param_ids.len == 0 || @as(usize, param_ids[0]) >= hir.params.len) return false;
    const parameter = bound.declaredSymbol(hir.params[@as(usize, param_ids[0])].pat);
    if (parameter == ID_NONE || !bound.isStableBinding(parameter)) return false;
    let returned: ExprId = ID_NONE;
    switch (func.body) {
        .Expr r => { returned = r; },
        .Block stmts_range => {
            const stmts = hir.ids(stmts_range);
            if (stmts.len != 1 || @as(usize, stmts[0]) >= hir.stmts.len) return false;
            switch (hir.stmts[@as(usize, stmts[0])].kind) {
                .Return r => { if (r == ID_NONE) return false; returned = r; },
                else => return false,
            }
        },
        .None => return false,
    }
    const ret_expr = hir.skipTypeAssertions(returned);
    if (@as(usize, ret_expr) >= hir.exprs.len) return false;
    return switch (hir.exprs[@as(usize, ret_expr)].kind) {
        .Cond branches_id => {
            const br = hir.getBranches(branches_id);
            return namesParameter(hir, bound, br.yes, parameter)
                && holdsParameterAsDefault(hir, bound, br.no, parameter);
        },
        else => false,
    };
}

fn namesParameter(hir: HirFile, bound: BoundView, e_in: ExprId, parameter: SymbolId): bool {
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return false;
    const is_ident = switch (hir.exprs[@as(usize, e)].kind) { .Ident => true, else => false };
    if (!is_ident) return false;
    return switch (bound.binding(e)) { .Symbol s => s == parameter, else => false };
}

fn holdsParameterAsDefault(hir: HirFile, bound: BoundView, e_in: ExprId, parameter: SymbolId): bool {
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return false;
    switch (hir.exprs[@as(usize, e)].kind) {
        .Object props_range => {
            const props = hir.ids(props_range);
            if (props.len != 1 || @as(usize, props[0]) >= hir.props.len) return false;
            const only = props[0]; const prop = hir.props[@as(usize, only)];
            const is_default_key = switch (hir.runtimePropertyKey(only)) { .Name n => n == ATOM_DEFAULT, .Computed => false };
            return prop.kind == .Init && is_default_key && namesParameter(hir, bound, prop.value, parameter);
        },
        else => return false,
    }
}

pub struct CameByEntry { symbol: SymbolId = ID_NONE, pending_len: usize = 0 }

fn walkToModule(
    hir: HirFile, bound: BoundView, callee: ExprId, folded_exprs: []const Folded,
    use_folded: bool, passes: Passes, known_memo: *MembersBehindNames?,
): SmallAtomVec? {
    let pending_members = SmallAtomVec{}; let came_by = List<CameByEntry>{};
    let came_through_function = false; let e = callee; let is_export = false;
    while (true) {
        e = hir.skipTypeAssertions(e);
        if (@as(usize, e) >= hir.exprs.len) break;
        switch (hir.exprs[@as(usize, e)].kind) {
            .Dot d => {
                if (d.chain != .No) break;
                if (mk := hir.memberKey(e)) { if (mk.key_kind == 0) { pending_members.push(mk.name); e = mk.object; continue; } }
                break;
            },
            .Index idx => {
                if (idx.chain != .No) break;
                if (mk := hir.memberKey(e)) { if (mk.key_kind == 0) { pending_members.push(mk.name); e = mk.object; continue; } }
                break;
            },
            .Ident => {
                if (passes.variables_assigned_once) {
                    if (val := findOnlyAssignedValue(hir, bound, e)) { if (hir.endsBefore(val, e)) { e = val; continue; } }
                }
                let sym_opt = settledSymbol(hir, bound, e);
                if (sym_opt == null) sym_opt = findSymbolBesideEvals(passes, bound, e);
                let symbol: SymbolId = ID_NONE;
                if (s := sym_opt) { symbol = s; } else break;
                const info = bound.symbol(symbol);
                const goes_on = switch (info.initializer) {
                    .Expression source => hir.endsBefore(source, e),
                    .PatternProperty pp => hir.endsBefore(pp.source, e),
                    else => false,
                };
                if (goes_on) {
                    if (memo := known_memo.*) {
                        if (cached := memo.find(symbol)) {
                            if (cached.is_some) {
                                for (a of cached.members.slice()) pending_members.push(a);
                                is_export = true;
                            }
                            break;
                        }
                        came_by.push(CameByEntry{ symbol: symbol, pending_len: pending_members.len_val });
                    }
                }
                switch (info.initializer) {
                    .Expression source => { if (hir.endsBefore(source, e)) { e = source; continue; } break; },
                    .PatternProperty pp => {
                        if (hir.endsBefore(pp.source, e)) {
                            const path = bound.patternPath(pp); let pi = path.len;
                            while (pi > 0) { pi -= 1; pending_members.push(path[pi]); }
                            e = pp.source; continue;
                        }
                        break;
                    },
                    .Import => {
                        if (info.imported_specifier == ATOM_NONE) break;
                        if (info.has_imported_export) pending_members.push(info.imported_export);
                        is_export = isPathSpecifier(info.imported_specifier);
                        break;
                    },
                    else => break,
                }
            },
            .Binary bin => { if (bin.op == .Comma) { e = bin.right; continue; } break; },
            .Call call_id => {
                if (@as(usize, call_id) >= hir.calls.len) break;
                const call = hir.calls[@as(usize, call_id)];
                if (isModuleRequest(hir, bound, e, call, folded_exprs, use_folded)) { is_export = true; break; }
                if (!came_through_function && call.args.isEmpty()) {
                    if (returned := findNameReturned(hir, bound, call.callee)) {
                        came_through_function = true; e = returned; continue;
                    }
                }
                let reads_default = false;
                if (last_atom := pending_members.last()) reads_default = (last_atom == ATOM_DEFAULT);
                const is_wrapper = passes.wrappers || (reads_default && wrapsAsDefault(hir, bound, call.callee));
                const args = hir.ids(call.args);
                if (args.len > 0 && is_wrapper) { e = args[0]; }
                else if (args.len == 0 && passes.wrappers) { e = call.callee; }
                else break;
                if (reads_default) {
                    * = pending_members.pop();
                    let w: usize = 0; let cb = came_by.sliceMut(); let r: usize = 0;
                    while (r < cb.len) : (r += 1) {
                        if (cb[r].pending_len <= pending_members.len_val) { cb[w] = cb[r]; w += 1; }
                    }
                    came_by.len_val = w;
                }
            },
            .Await awaited_in => {
                if (!passes.awaited_imports) break;
                const awaited = hir.skipTypeAssertions(awaited_in);
                if (sk := bound.callSiteKind(awaited)) {
                    if (sk == .ImportCall && @as(usize, awaited) < hir.exprs.len) {
                        switch (hir.exprs[@as(usize, awaited)].kind) {
                            .Call cid => {
                                if (@as(usize, cid) < hir.calls.len) {
                                    const args = hir.ids(hir.calls[@as(usize, cid)].args);
                                    if (args.len > 0) {
                                        if (spec := findStringConstant(hir, folded_exprs, use_folded, args[0])) {
                                            is_export = isPathSpecifier(spec);
                                        }
                                    }
                                }
                            },
                            else => {},
                        }
                    }
                }
                break;
            },
            else => break,
        }
    }
    if (known_memo.* != null) {
        for (cb of came_by.slice()) {
            let rest = SmallAtomVec{};
            if (is_export) {
                let i = cb.pending_len;
                while (i < pending_members.len_val) : (i += 1) rest.push(pending_members.items[i]);
            }
            known_memo.*.?.insert(cb.symbol, is_export, rest);
        }
    }
    return if (is_export) pending_members else null;
}

/// The variable that every function under the name `callee` returns.
fn findNameReturned(hir: HirFile, bound: BoundView, callee_in: ExprId): ExprId? {
    const callee = hir.skipTypeAssertions(callee_in);
    let symbol: SymbolId = ID_NONE;
    switch (bound.binding(callee)) { .Symbol s => { symbol = s; }, else => return null }
    const decls = bound.declsOf(symbol);
    if (decls.len != 1) return null;
    let declared: FnId = ID_NONE;
    switch (decls[0]) { .Fn f => { declared = f; }, else => return null }
    if (bound.isVisibleToEval(symbol) || bound.hasDynamicLookup(callee)) return null;
    let returned: ExprId = ID_NONE; let variable: SymbolId = ID_NONE;
    if (only := findOnlyNameReturned(hir, bound, declared)) { returned = only.expr; variable = only.symbol; }
    else return null;
    for (store of bound.storesTo(symbol)) {
        let assignment: ExprId = ID_NONE;
        switch (bound.parentOfExpr(store.target)) { .Expr a => { assignment = a; }, else => return null }
        if (@as(usize, assignment) >= hir.exprs.len) return null;
        switch (hir.exprs[@as(usize, assignment)].kind) {
            .Assign asgn => {
                if (asgn.has_op || asgn.target != store.target) return null;
                const val = hir.skipTypeAssertions(asgn.value);
                if (@as(usize, val) >= hir.exprs.len) return null;
                switch (hir.exprs[@as(usize, val)].kind) {
                    .Fn f => {
                        if (other := findOnlyNameReturned(hir, bound, f)) { if (other.symbol != variable) return null; }
                        else return null;
                    },
                    else => return null,
                }
            },
            else => return null,
        }
    }
    return returned;
}

pub struct ReturnedName { expr: ExprId = ID_NONE, symbol: SymbolId = ID_NONE }

fn findOnlyNameReturned(hir: HirFile, bound: BoundView, fn_id: FnId): ReturnedName? {
    if (@as(usize, fn_id) >= hir.fns.len) return null;
    const func = hir.fns[@as(usize, fn_id)];
    if ((func.flags & (FLAG_ASYNC | FLAG_GENERATOR)) != 0) return null;
    let returned: ExprId = ID_NONE;
    switch (func.body) {
        .Expr r => { returned = r; },
        .Block => {
            if (@as(usize, fn_id) >= bound.fn_infos.len) return null;
            const info = bound.fn_infos[@as(usize, fn_id)];
            const rets = bound.fnReturns(fn_id);
            if (rets.len != 1 || info.end != UNREACHABLE || @as(usize, rets[0]) >= hir.stmts.len) return null;
            switch (hir.stmts[@as(usize, rets[0])].kind) {
                .Return r => { if (r == ID_NONE) return null; returned = r; },
                else => return null,
            }
        },
        .None => return null,
    }
    const ret_expr = hir.skipTypeAssertions(returned);
    if (@as(usize, ret_expr) >= hir.exprs.len) return null;
    const is_ident = switch (hir.exprs[@as(usize, ret_expr)].kind) { .Ident => true, else => false };
    if (!is_ident) return null;
    return switch (bound.binding(ret_expr)) {
        .Symbol variable => ReturnedName{ expr: ret_expr, symbol: variable },
        else => null,
    };
}

/// A load that a direct eval changes fails as it does without the file.
fn findSymbolBesideEvals(passes: Passes, bound: BoundView, e: ExprId): SymbolId? {
    if (!passes.variables_assigned_once) return null;
    return switch (bound.binding(e)) {
        .Symbol sym => if (bound.isStableBesideEvals(sym) && !bound.hasDynamicLookup(e)) sym else null,
        else => null,
    };
}

/// The value of a variable that is declared without one and assigned once.
fn findOnlyAssignedValue(hir: HirFile, bound: BoundView, e: ExprId): ExprId? {
    let sym: SymbolId = ID_NONE;
    switch (bound.binding(e)) { .Symbol s => { sym = s; }, else => return null }
    const decls = bound.declsOf(sym); const stores = bound.storesTo(sym);
    if (decls.len != 1 || stores.len != 1) return null;
    let pattern: PatId = ID_NONE;
    switch (decls[0]) { .Var p => { pattern = p; }, else => return null }
    const is_declared_alone = !bound.patHasInitializer(pattern);
    const st = bound.symbol(sym).stability;
    const is_in_sight = (st == .Stored || st == .VisibleToEval) && !bound.hasDynamicLookup(e);
    let assignment: ExprId = ID_NONE;
    switch (bound.parentOfExpr(stores[0].target)) { .Expr a => { assignment = a; }, else => return null }
    if (@as(usize, assignment) >= hir.exprs.len) return null;
    return switch (hir.exprs[@as(usize, assignment)].kind) {
        .Assign asgn => if (!asgn.has_op && asgn.target == stores[0].target && is_declared_alone && is_in_sight) asgn.value else null,
        else => null,
    };
}

fn isModuleRequest(
    hir: HirFile, bound: BoundView, request: ExprId, call: HirCall,
    folded_exprs: []const Folded, use_folded: bool,
): bool {
    let returns_exports = false;
    if (sk := bound.callSiteKind(request)) {
        returns_exports = sk == .Require || sk == .ImportMetaRequire || sk == .GetBuiltinModule;
    }
    if (!returns_exports) return false;
    const args = hir.ids(call.args);
    if (args.len == 0) return false;
    if (spec := findStringConstant(hir, folded_exprs, use_folded, args[0])) return isPathSpecifier(spec);
    return false;
}

fn findStringConstant(hir: HirFile, folded_exprs: []const Folded, use_folded: bool, e_in: ExprId): Atom? {
    if (use_folded) {
        const idx = @as(usize, e_in);
        if (idx < folded_exprs.len) {
            switch (folded_exprs[idx].value) {
                .Known p => switch (p) {
                    .ConstantVal c => switch (c) { .String a => return a, else => return null },
                    .Other => return null,
                },
                .Unknown => return null,
            }
        }
        return null;
    }
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return null;
    return switch (hir.exprs[@as(usize, e)].kind) { .String a => a, else => null };
}

fn settledSymbol(hir: HirFile, bound: BoundView, e_in: ExprId): SymbolId? {
    const e = hir.skipTypeAssertions(e_in);
    if (bound.hasDynamicLookup(e)) return null;
    return switch (bound.binding(e)) { .Symbol sym => if (bound.isStableBinding(sym)) sym else null, else => null };
}

fn isProcess(hir: HirFile, bound: BoundView, e_in: ExprId): bool {
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return false;
    switch (hir.exprs[@as(usize, e)].kind) {
        .Ident => return switch (bound.binding(e)) { .Free => !bound.hasDynamicLookup(e), else => false },
        .Dot => {
            if (mk := hir.memberKey(e)) {
                const obj = hir.skipTypeAssertions(mk.object);
                if (@as(usize, obj) < hir.exprs.len) {
                    switch (hir.exprs[@as(usize, obj)].kind) {
                        .Ident n => return (n == ATOM_GLOBAL_THIS || n == ATOM_GLOBAL) && !bound.hasDynamicLookup(obj),
                        else => {},
                    }
                }
            }
            return false;
        },
        else => return false,
    }
}

fn namesOwnFile(hir: HirFile, bound: BoundView, e_in: ExprId): bool {
    const e = hir.skipTypeAssertions(e_in);
    if (@as(usize, e) >= hir.exprs.len) return false;
    if (mk := hir.memberKey(e)) {
        const obj = hir.skipTypeAssertions(mk.object);
        if (@as(usize, obj) < hir.exprs.len) {
            return switch (hir.exprs[@as(usize, obj)].kind) { .ImportMeta => !bound.import_meta_modified, else => false };
        }
    }
    return false;
}

pub fn isPathSpecifier(specifier: Atom): bool { return specifier == ATOM_PATH || specifier == ATOM_NODE_PATH; }
fn isSegmentBoundary(byte: u8): bool { return byte == '/' || byte == '\\' || byte == ':'; }

pub fn trimToLastSegment(text: *ByteBuf): bool {
    const sl = text.slice(); let i = sl.len;
    while (i > 0) {
        i -= 1;
        if (isSegmentBoundary(sl[i])) { text.drainFront(i + 1); return true; }
    }
    return false;
}

fn discardDotSegments(pieces: *FlatBytesList, segment_starts: *List<usize>) {
    while (start := segment_starts.pop()) {
        let has_non_dot = false; let i = start;
        while (i < pieces.len()) : (i += 1) {
            for (b of pieces.at(i)) { if (b != '.') { has_non_dot = true; break; } }
            if (has_non_dot) break;
        }
        if (has_non_dot) return;
        pieces.truncate(start);
    }
}

fn isContinuationByte(byte: u8): bool { return (byte & 0xC0) == 0x80; }

fn sharedPrefixLength(first: []const u8, second: []const u8): usize {
    const min_len = if (first.len < second.len) first.len else second.len;
    let length: usize = 0;
    while (length < min_len && first[length] == second[length]) : (length += 1) {}
    while (length > 0 && ((length < first.len && isContinuationByte(first[length]))
        || (length < second.len && isContinuationByte(second[length])))) length -= 1;
    return length;
}

fn sharedSuffixLength(first: []const u8, second: []const u8, max_length: usize): usize {
    let limit = if (first.len < second.len) first.len else second.len;
    if (max_length < limit) limit = max_length;
    let length: usize = 0;
    while (length < limit && first[first.len - 1 - length] == second[second.len - 1 - length]) : (length += 1) {}
    while (length > 0 && isContinuationByte(first[first.len - length])) length -= 1;
    return length;
}

pub fn trimLeadSurrogateAtEnd(text: *ByteBuf) {
    const sl = text.slice();
    if (sl.len >= 3 && sl[sl.len - 3] == 0xED && sl[sl.len - 2] >= 0xA0 && sl[sl.len - 2] <= 0xAF) text.truncate(sl.len - 3);
}

pub fn trimTrailSurrogateAtStart(text: *ByteBuf) {
    const sl = text.slice();
    if (sl.len >= 3 && sl[0] == 0xED && sl[1] >= 0xB0 && sl[1] <= 0xBF) text.drainFront(3);
}

fn pushWtf8(out: *ByteBuf, piece: []const u8) {
    const cur = out.slice();
    if (cur.len >= 3 && piece.len >= 3
        && cur[cur.len - 3] == 0xED && cur[cur.len - 2] >= 0xA0 && cur[cur.len - 2] <= 0xAF
        && piece[0] == 0xED && piece[1] >= 0xB0 && piece[1] <= 0xBF)
    {
        const hi: u32 = (@as(u32, cur[cur.len - 3] & 0x0F) << 12) | (@as(u32, cur[cur.len - 2] & 0x3F) << 6) | @as(u32, cur[cur.len - 1] & 0x3F);
        const lo: u32 = (@as(u32, piece[0] & 0x0F) << 12) | (@as(u32, piece[1] & 0x3F) << 6) | @as(u32, piece[2] & 0x3F);
        const cp: u32 = 0x10000 + ((hi - 0xD800) << 10) + (lo - 0xDC00);
        out.truncate(cur.len - 3);
        out.push(@as(u8, @intCast(0xF0 | ((cp >> 18) & 0x07))));
        out.push(@as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))));
        out.push(@as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
        out.push(@as(u8, @intCast(0x80 | (cp & 0x3F))));
        out.appendSlice(piece[3..]);
        return;
    }
    out.appendSlice(piece);
}

fn findEncoder(name: []const u8): u8? {
    if (std.mem.eql(u8, name, "encodeURI")) return 1;
    if (std.mem.eql(u8, name, "encodeURIComponent")) return 2;
    if (std.mem.eql(u8, name, "escape")) return 3;
    return null;
}

fn applyEncoder(kind: u8, input: []const u8): ByteBuf? {
    let out = ByteBuf{}; const hex = "0123456789ABCDEF";
    for (b of input) {
        const ok = if (kind == 1) isAsciiAlnum(b) || bytesContainChar(";/?:@&=+$,#-_.!~*'()", b)
            else if (kind == 2) isAsciiAlnum(b) || bytesContainChar("-_.!~*'()", b)
            else isAsciiAlnum(b) || bytesContainChar("@*_+-./", b);
        if (ok) out.push(b) else { out.push('%'); out.push(hex[@as(usize, b >> 4)]); out.push(hex[@as(usize, b & 0x0F)]); }
    }
    return out;
}

fn isAsciiAlnum(b: u8): bool { return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z'); }
fn bytesContainChar(s: []const u8, ch: u8): bool { for (b of s) { if (b == ch) return true; } return false; }
fn hasPrefixBytes(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }
fn afterLastChar(s: []const u8, ch: u8): []const u8 {
    let i = s.len; while (i > 0) { i -= 1; if (s[i] == ch) return s[i + 1..]; } return s;
}
fn lastIndexOfChar(s: []const u8, ch: u8): usize? {
    let i = s.len; while (i > 0) { i -= 1; if (s[i] == ch) return i; } return null;
}
fn listContainsU32(s: []const u32, v: u32): bool { for (x of s) { if (x == v) return true; } return false; }
