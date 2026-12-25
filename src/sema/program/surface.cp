// Source: bun-v1.5.0 src/sema/program/surface.rs | Eco: standalone
//! Incremental-check file surface extraction, part dependency graph, and resolution hashing.

pub type FileId = u32; pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32;
pub type FnId = u32; pub type ClassId = u32; pub type MemberId = u32; pub type ModuleId = u32;
pub type ImportId = u32; pub type ExportNamedId = u32; pub type SymbolId = u32;
pub type ScopeId = u32; pub type FlowId = u32; pub type Sym = u64;

/// The hash of an exported name or of a module specifier, which is odd, or one of the constants below.
pub type Name = u32;
pub const EVERYTHING: Name = 0; pub const STAR: Name = 2; pub const GLOBAL: Name = 4; pub const MEMBERS: Name = 6;
pub const NO_PART: u32 = 0xFFFF_FFFF; pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const UNREACHABLE: u32 = 0xFFFF_FFFE; pub const ATOM_NONE: Atom = 0;
pub const FLAG_DEFAULT: u32 = 1 << 0; pub const FLAG_GENERATOR: u32 = 1 << 1;
pub const SYM_CLASS: u64 = 1 << 0; pub const SYM_ENUM: u64 = 1 << 1; pub const SYM_ALIAS: u64 = 1 << 2;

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
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    fn fill(*_, count: usize, val: T) {
        _.ensureCap(count); let i: usize = 0;
        while (i < count) : (i += 1) unsafe { _.ptr.?[i] = val; }
        _.len_val = count;
    }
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

pub struct Wyhash {
    state: u64 = 0,
    static fn init(seed: u64): Wyhash {
        const k0 = ((0xA076_1D64 as u64) << 32) | (0x78BD_642F as u64);
        return Wyhash{ state: seed ^ k0 };
    }
    fn writeU64(*_, v: u64) {
        const mul = ((0xE703_7ED1 as u64) << 32) | (0xA0B4_28DB as u64);
        let x = _.state ^ v; x *%= mul; _.state = x ^ (x >> 32);
    }
    fn writeU32(*_, v: u32) { _.writeU64(@as(u64, v)); }
    fn writeU8(*_, v: u8) { _.writeU64(@as(u64, v)); }
    fn writeBool(*_, v: bool) { _.writeU8(if (v) 1 else 0); }
    fn writeBytes(*_, bytes: []const u8) {
        _.writeU64(@as(u64, bytes.len)); let i: usize = 0;
        while (i + 8 <= bytes.len) : (i += 8) {
            const word = (@as(u64, bytes[i])) | (@as(u64, bytes[i + 1]) << 8)
                | (@as(u64, bytes[i + 2]) << 16) | (@as(u64, bytes[i + 3]) << 24)
                | (@as(u64, bytes[i + 4]) << 32) | (@as(u64, bytes[i + 5]) << 40)
                | (@as(u64, bytes[i + 6]) << 48) | (@as(u64, bytes[i + 7]) << 56);
            _.writeU64(word);
        }
        while (i < bytes.len) : (i += 1) _.writeU8(bytes[i]);
    }
    fn finish(): u64 {
        const k1 = ((0x8EBC_6AF0 as u64) << 32) | (0x9C88_C6E3 as u64);
        let x = _.state ^ k1; x *%= k1; return x ^ (x >> 32);
    }
}

pub fn hashOfBytes(bytes: []const u8): u64 { let h = Wyhash.init(0); h.writeBytes(bytes); return h.finish(); }
pub fn nameOf(text: []const u8): Name { return @as(Name, @truncate(hashOfBytes(text))) | 1; }
pub fn importedName(text: []const u8): Name { return if (std.mem.eql(u8, text, "default")) EVERYTHING else nameOf(text); }

pub enum Detail: u8 { Opaque, Imports, Parts }

pub struct Import {
    specifier: Name = 0, name: Name = 0, part: u32 = NO_PART,
    fn lessThan(o: Import): bool {
        if (_.specifier != o.specifier) return _.specifier < o.specifier;
        if (_.name != o.name) return _.name < o.name;
        return _.part < o.part;
    }
    fn eql(o: Import): bool { return _.specifier == o.specifier && _.name == o.name && _.part == o.part; }
}

pub struct Export {
    name: Name = 0, part: u32 = 0,
    fn lessThan(o: Export): bool { return if (_.name != o.name) _.name < o.name else _.part < o.part; }
    fn lessByPart(o: Export): bool { return if (_.part != o.part) _.part < o.part else _.name < o.name; }
    fn eql(o: Export): bool { return _.name == o.name && _.part == o.part; }
}

pub struct UseEdge {
    src: u32 = 0, dst: u32 = 0,
    fn lessThan(o: UseEdge): bool { return if (_.src != o.src) _.src < o.src else _.dst < o.dst; }
    fn eql(o: UseEdge): bool { return _.src == o.src && _.dst == o.dst; }
}

/// Marks all that the marked parts lead to. `uses` is sorted.
pub fn markReachable(uses: []const UseEdge, is_marked: []bool) {
    let pending = List<u32>{}; let i: usize = 0;
    while (i < is_marked.len) : (i += 1) { if (is_marked[i]) pending.push(@as(u32, @intCast(i))); }
    while (part := pending.pop()) {
        let lo: usize = 0; let hi = uses.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (uses[mid].src < part) lo = mid + 1 else hi = mid; }
        let k = lo;
        while (k < uses.len && uses[k].src == part) : (k += 1) {
            const dst = @as(usize, uses[k].dst);
            if (dst < is_marked.len && !is_marked[dst]) { is_marked[dst] = true; pending.push(uses[k].dst); }
        }
    }
}

pub struct Surface {
    detail: Detail = .Opaque, declares_globals: bool = false,
    frame: u64 = 0, specifiers: u64 = 0, names: u64 = 0, aliases: u64 = 0,
    parts: List<u64> = List<u64>{}, uses: List<UseEdge> = List<UseEdge>{},
    imports: List<Import> = List<Import>{}, exports: List<Export> = List<Export>{},
    calls: List<Import> = List<Import>{}, ignoring_this: List<Name> = List<Name>{},
    inferred: List<Export> = List<Export>{}, exported_aliases: List<u32> = List<u32>{},

    static fn of(hir: HirFile, bound: BoundView, atoms: AtomView, options: SurfaceOptions, path: []const u8): Surface {
        const is_json = hir.kind == .Json;
        const is_module = hir.has_module_syntax || bound.has_commonjs_indicator || is_json;
        let fh = Wyhash.init(0);
        fh.writeBool(is_module); fh.writeU8(hir.check_directive);
        fh.writeU8(hir.jsx_pragmas.runtime_kind); fh.writeBool(hir.jsx_pragmas.is_development);
        fh.writeBytes(atoms.bytes(hir.jsx_pragmas.factory));
        fh.writeBytes(atoms.bytes(hir.jsx_pragmas.fragment_factory));
        fh.writeBytes(atoms.bytes(hir.jsx_pragmas.import_source));
        const frame = fh.finish();

        let spec_hashes = List<u64>{};
        for (it of hir.specifier_uses) spec_hashes.push(hashSpecTriple(atoms.bytes(it.spec), it.kind, it.mode));
        for (it of hir.imports) { if (it.namespace != ATOM_NONE) spec_hashes.push(hashSpecTriple(atoms.bytes(it.spec), 0x80, it.mode)); }
        for (stmt_id of hir.ids(hir.body)) {
            if (@as(usize, stmt_id) >= hir.stmts.len) continue;
            switch (hir.stmts[@as(usize, stmt_id)].kind) {
                .ExportAssign value => {
                    let name_atom: Atom = ATOM_NONE;
                    if (@as(usize, value) < hir.exprs.len) {
                        switch (hir.exprs[@as(usize, value)].kind) { .Ident n => { name_atom = n; }, else => {} }
                    }
                    spec_hashes.push(hashSpecTriple(atoms.bytes(name_atom), 0x81, 0));
                },
                else => {},
            }
        }
        for (r of hir.references) spec_hashes.push(hashSpecTriple(atoms.bytes(r.spec), ~r.kind, r.mode));
        for (s of bound.specifiers) spec_hashes.push(hashSpecTriple(atoms.bytes(s), 0, 0xFF));
        for (s of bound.module_augmentations) spec_hashes.push(hashSpecTriple(atoms.bytes(s), 0, 0xFF));
        sortDedupU64(*spec_hashes);

        const has_parts = (hir.has_module_syntax || hir.kind != .Declaration)
            && !(hir.is_js || is_json || hir.text.len == 0)
            && !(hir.has_errors || hir.has_parse_diagnostics || bound.ran_out_of_stack)
            && !bound.has_signature_that_names_a_local && bound.umd_globals_len == 0
            && !bytesContains(path, "/node_modules/");

        let surface = Surface{};
        if (has_parts) {
            let builder = Builder.create(hir, bound, atoms);
            if (built := builder.build(options)) surface = move built;
        }
        surface.frame = if (surface.detail == .Parts) frame else frame ^ hashOfBytes(hir.text);
        if (surface.detail == .Opaque) surface.aliases = surface.frame;
        let sh = Wyhash.init(frame);
        for (h of spec_hashes.slice()) sh.writeU64(h);
        surface.specifiers = sh.finish();
        surface.declares_globals = !is_module || bound.global_augmentations_len > 0
            || bound.umd_globals_len > 0 || bound.pattern_ambient_modules_len > 0 || bound.ambient_modules_len > 0;
        return surface;
    }
    ~init() {}
}

fn hashSpecTriple(spec: []const u8, kind: u8, mode: u8): u64 {
    let h = Wyhash.init(0); h.writeBytes(spec); h.writeU8(kind); h.writeU8(mode); return h.finish();
}

pub struct ResolutionImport { specifier: Name = 0, file: FileId = 0, is_redirected: bool = false, mode: u8 = 0 }
pub struct Resolution { format: u64 = 0, links: u64 = 0, imports: List<ResolutionImport> = List<ResolutionImport>{}, ~init() {} }

pub enum FileKind: u8 { Ts, Declaration, Json, Js }
pub enum BindExtent: u8 { Full, Unbound }
pub enum FnKind: u8 { Decl, Expr, Constructor, Setter, Method }
pub enum MemberKind: u8 { Property, Method, Other }
pub enum ModuleNameKind: u8 { Ident, String, Global }

pub struct JsxPragmas {
    runtime_kind: u8 = 0, is_development: bool = false,
    factory: Atom = ATOM_NONE, fragment_factory: Atom = ATOM_NONE, import_source: Atom = ATOM_NONE,
}
pub struct SpecifierUse { spec: Atom = ATOM_NONE, kind: u8 = 0, mode: u8 = 0, pos: u32 = 0 }
pub struct RefDirective { kind: u8 = 0, spec: Atom = ATOM_NONE, mode: u8 = 0 }
pub struct NamedImportItem { imported: Atom = ATOM_NONE, start: u32 = 0, end: u32 = 0 }
pub struct HirImport {
    spec: Atom = ATOM_NONE, type_only: bool = false, phase: u8 = 0, mode: u8 = 0,
    attributes: ExprId = ID_NONE, default_atom: Atom = ATOM_NONE, default_pos: u32 = 0,
    namespace: Atom = ATOM_NONE, namespace_pos: u32 = 0, named_start: u32 = 0, named_len: u32 = 0,
}
pub struct ExportNamedItem { local: Atom = ATOM_NONE, start: u32 = 0, end: u32 = 0 }
pub struct HirExportNamed {
    spec: Atom = ATOM_NONE, type_only: bool = false, has_module_specifier: bool = false,
    attributes: ExprId = ID_NONE, items_start: u32 = 0, items_len: u32 = 0,
}
pub struct ExportStarData { spec: Atom = ATOM_NONE, alias: Atom = ATOM_NONE }
pub struct HirModule { name_kind: ModuleNameKind = .Ident, name_atom: Atom = ATOM_NONE, name_pos: u32 = 0 }
pub struct IdRange { start: u32 = 0, len_val: u32 = 0 }

pub union(enum) StmtKind {
    Import: ImportId, ImportEquals: u32, ExportNamed: ExportNamedId, ExportStar: ExportStarData,
    ExportDefault: ExprId, ExportAssign: ExprId, Fn: FnId, Return: ExprId, Other,
}
pub struct HirStmt { kind: StmtKind = .Other, start: u32 = 0, end: u32 = 0 }
pub struct DotData { obj: ExprId = ID_NONE, name: Atom = ATOM_NONE }
pub union(enum) ExprKind {
    Ident: Atom, Null, Dot: DotData, Index: ExprId, Assign: ExprId, As: ExprId,
    Satisfies: ExprId, Instantiation: ExprId, NonNull: ExprId, Call: u32, Jsx: u32, JsxText, Other,
}
pub struct HirExpr { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub struct HirJsx { has_tag: bool = false, children: IdRange = IdRange{}, end: u32 = 0 }
pub struct HirCall { callee: ExprId = ID_NONE }
pub struct HirEnum { name: Atom = ATOM_NONE }
pub struct HirImportEquals { name_pos: u32 = 0 }
pub union(enum) FnBody { None, Expr: ExprId, Block: IdRange }
pub struct HirFn {
    name: Atom = ATOM_NONE, flags: u32 = 0, kind: FnKind = .Decl,
    has_ret: bool = false, has_this_param: bool = false, anchor: u32 = 0, body: FnBody = .None,
}
pub struct HirMember { kind: MemberKind = .Other, has_ty: bool = false, has_init: bool = false, end: u32 = 0 }
pub struct HirClass { members: IdRange = IdRange{}, extends_expr: ExprId = ID_NONE }
pub struct BodyStartEntry { fn_id: FnId = 0, start: u32 = 0 }

pub struct AtomView {
    buf: []const u8 = "", starts: []const u32 = [], ends: []const u32 = [],
    fn bytes(atom: Atom): []const u8 {
        if (atom == ATOM_NONE) return "";
        const idx = @as(usize, atom);
        if (idx >= _.starts.len || idx >= _.ends.len) return "";
        const s = @as(usize, _.starts[idx]); const e = @as(usize, _.ends[idx]);
        return if (s > e || e > _.buf.len) "" else _.buf[s..e];
    }
}

pub struct HirFile {
    kind: FileKind = .Ts, is_js: bool = false, has_module_syntax: bool = true,
    has_errors: bool = false, has_parse_diagnostics: bool = false, check_directive: u8 = 0,
    text: []const u8 = "", jsx_pragmas: JsxPragmas = JsxPragmas{}, body: IdRange = IdRange{},
    stmts: []const HirStmt = [], exprs: []const HirExpr = [], imports: []const HirImport = [],
    named_imports: []const NamedImportItem = [], export_named: []const HirExportNamed = [],
    export_specs: []const ExportNamedItem = [], import_equals: []const HirImportEquals = [],
    modules: []const HirModule = [], fns: []const HirFn = [], members: []const HirMember = [],
    classes: []const HirClass = [], calls: []const HirCall = [], jsx: []const HirJsx = [],
    enums: []const HirEnum = [], specifier_uses: []const SpecifierUse = [],
    references: []const RefDirective = [], body_starts: []const BodyStartEntry = [], id_pool: []const u32 = [],

    fn ids(r: IdRange): []const u32 {
        const s = @as(usize, r.start); const l = @as(usize, r.len_val);
        if (s + l > _.id_pool.len) { let empty: [0]u32 = undefined; return empty[0..0]; }
        return _.id_pool[s..s + l];
    }
}

pub union(enum) FnOwner { None, Expr: ExprId, Stmt: StmtId, Member: MemberId, Type }
pub union(enum) MemberOwner { ClassRef: ClassId, Other }
pub union(enum) Decl {
    Var: u32, Param: u32, Require: u32, ImportDefault: ImportId, ImportNamespace: ImportId,
    Fn: FnId, ClassDecl: ClassId, Interface: u32, Alias: u32, EnumDecl: u32, ModuleDecl: ModuleId, Other: u32,
}
pub struct FnBindInfo {
    owner: FnOwner = .None, scope: ScopeId = 0, returns: IdRange = IdRange{}, end: u32 = 0,
    has_exit: bool = false, is_context_sensitive: bool = false, has_context_sensitive_params: bool = false,
}
pub struct NameSymEntry { name: Atom = ATOM_NONE, sym: SymbolId = ID_NONE }
pub struct AssignmentEntry { sym: SymbolId = ID_NONE, expr: ExprId = ID_NONE, target_kind: u8 = 0 }
pub struct SymbolInfo { flags: u64 = 0, decls_start: u32 = 0, decls_len: u32 = 0, exports_start: u32 = 0, exports_len: u32 = 0 }
pub struct FlowNode { is_assign: bool = false, target_is_expr: bool = false, before: FlowId = 0 }

pub struct BoundView {
    extent: BindExtent = .Full, has_commonjs_indicator: bool = false, ran_out_of_stack: bool = false,
    has_signature_that_names_a_local: bool = false, has_order_dependent_types: bool = false,
    umd_globals_len: usize = 0, global_augmentations_len: usize = 0,
    pattern_ambient_modules_len: usize = 0, ambient_modules_len: usize = 0, export_stars_len: usize = 0,
    file_symbol: SymbolId = 0, specifiers: []const Atom = [], module_augmentations: []const Atom = [],
    fns: []const FnBindInfo = [], member_owner: []const MemberOwner = [],
    scope_locals_start: []const u32 = [], scope_locals_len: []const u32 = [],
    table_pool: []const NameSymEntry = [], symbols: []const SymbolInfo = [],
    decls_pool: []const Decl = [], decl_positions: []const u32 = [],
    assignments: []const AssignmentEntry = [], expando_declarations: []const ExprId = [],
    expr_symbols: []const SymbolId = [], stmt_flows: []const FlowId = [],
    flows: []const FlowNode = [], returns_pool: []const StmtId = [],

    fn scopeLocals(scope: ScopeId): []const NameSymEntry {
        const i = @as(usize, scope);
        if (i >= _.scope_locals_start.len || i >= _.scope_locals_len.len) { let e: [0]NameSymEntry = undefined; return e[0..0]; }
        const s = @as(usize, _.scope_locals_start[i]); const l = @as(usize, _.scope_locals_len[i]);
        if (s + l > _.table_pool.len) { let e: [0]NameSymEntry = undefined; return e[0..0]; }
        return _.table_pool[s..s + l];
    }
    fn symbol(sym: SymbolId): SymbolInfo { const i = @as(usize, sym); return if (i >= _.symbols.len) SymbolInfo{} else _.symbols[i]; }
    fn symbolExports(sym: SymbolId): []const NameSymEntry {
        const info = _.symbol(sym); const s = @as(usize, info.exports_start); const l = @as(usize, info.exports_len);
        if (s + l > _.table_pool.len) { let e: [0]NameSymEntry = undefined; return e[0..0]; }
        return _.table_pool[s..s + l];
    }
    fn declsOf(sym: SymbolId): []const Decl {
        const info = _.symbol(sym); const s = @as(usize, info.decls_start); const l = @as(usize, info.decls_len);
        if (s + l > _.decls_pool.len) { let e: [0]Decl = undefined; return e[0..0]; }
        return _.decls_pool[s..s + l];
    }
    fn symbolOfExpr(e: ExprId): SymbolId { const i = @as(usize, e); return if (i >= _.expr_symbols.len) ID_NONE else _.expr_symbols[i]; }
    fn flowOfStmt(stmt: StmtId): FlowId { const i = @as(usize, stmt); return if (i >= _.stmt_flows.len) 0 else _.stmt_flows[i]; }
    fn fnReturns(r: IdRange): []const StmtId {
        const s = @as(usize, r.start); const l = @as(usize, r.len_val);
        if (s + l > _.returns_pool.len) { let e: [0]StmtId = undefined; return e[0..0]; }
        return _.returns_pool[s..s + l];
    }
}

pub struct SurfaceOptions {
    emits_declarations: bool = false, rewrite_relative_import_extensions: bool = false,
    react_namespace: []const u8 = "", jsx_factory: []const u8 = "", jsx_fragment_factory: []const u8 = "",
}
pub struct ModuleImportEdge { specifier: Atom = ATOM_NONE, mode: u8 = 0, target: FileId = 0, is_redirected: bool = false }
pub struct ModuleMeta {
    file_name: []const u8 = "", is_lib: bool = false, is_esm: bool = false, specifies_esm: bool = false,
    is_from_external_library: bool = false, implied_format: u8 = 0, default_mode: u8 = 0,
    package_json_without_type: Atom = ATOM_NONE, package_json_directory: Atom = ATOM_NONE,
    edges: []const FileId = [], imports: []const ModuleImportEdge = [],
}

pub struct FilesView {
    atoms: AtomView = AtomView{}, options: SurfaceOptions = SurfaceOptions{},
    modules: []const ModuleMeta = [], starts: []const FileId = [],

    fn resolution(file: FileId): Resolution {
        const idx = @as(usize, file);
        if (idx >= _.modules.len) return Resolution{};
        const m = _.modules[idx];
        let fh = Wyhash.init(0);
        fh.writeBool(m.is_lib); fh.writeBool(m.is_esm); fh.writeBool(m.specifies_esm);
        fh.writeU8(m.implied_format); fh.writeU8(m.default_mode);
        let lh = Wyhash.init(if (m.is_from_external_library) 1 else 0);
        lh.writeBytes(_.atoms.bytes(m.package_json_without_type));
        lh.writeBytes(_.atoms.bytes(m.package_json_directory));
        lh.writeU64(@as(u64, m.edges.len));
        for (edge of m.edges) { if (@as(usize, edge) < _.modules.len) lh.writeBytes(_.modules[@as(usize, edge)].file_name); }

        let imports = List<ResolutionImport>{};
        for (imp of m.imports) {
            const written = _.atoms.bytes(imp.specifier);
            const is_implied = std.mem.eql(u8, written, "tslib")
                || hasSuffixBytes(written, "/jsx-runtime") || hasSuffixBytes(written, "/jsx-dev-runtime");
            const name: Name = if (is_implied) EVERYTHING else nameOf(written);
            imports.push(ResolutionImport{ specifier: name, file: imp.target, is_redirected: imp.is_redirected, mode: imp.mode });
        }
        for (edge of m.edges) {
            let has_edge = false;
            for (imp of imports.slice()) { if (imp.file == edge) { has_edge = true; break; } }
            if (!has_edge) imports.push(ResolutionImport{ specifier: EVERYTHING, file: edge, is_redirected: false, mode: 0xFF });
        }
        sortResolutionImports(imports.sliceMut());
        return Resolution{ format: fh.finish(), links: lh.finish(), imports: move imports };
    }

    fn firstImporters(): List<FileId?> {
        let importers = List<FileId?>{}; importers.fill(_.modules.len, null);
        let is_seen = List<bool>{}; is_seen.fill(_.modules.len, false);
        let pending_file = List<FileId>{}; let pending_imp = List<FileId?>{};
        let si = _.starts.len;
        while (si > 0) { si -= 1; pending_file.push(_.starts[si]); pending_imp.push(null); }
        while (file := pending_file.pop()) {
            const importer = pending_imp.pop() ?? null;
            const fi = @as(usize, file);
            if (fi < is_seen.len_val && !is_seen.slice()[fi]) {
                is_seen.sliceMut()[fi] = true; importers.sliceMut()[fi] = importer;
                const edges = _.modules[fi].edges; let ei = edges.len;
                while (ei > 0) { ei -= 1; pending_file.push(edges[ei]); pending_imp.push(file); }
            }
        }
        return importers;
    }
}

pub union(enum) PartKind {
    Code, ImportPart, NamespaceImport: Name,
    fn isCode(): bool { return switch (_) { .Code => true, else => false }; }
}
pub struct SurfacePart {
    start: u32 = 0, end: u32 = 0, hash: u64 = 0, kind: PartKind = .Code,
    fn namespace(): Name? { return switch (_.kind) { .NamespaceImport spec => spec, else => null }; }
}
pub struct HiddenSpan { start: u32 = 0, end: u32 = 0 }
pub struct MarkEntry { pos: u32 = 0, mark: u8 = 0 }
pub struct DeclaredEntry { name: []const u8 = "", part: u32 = 0 }
pub struct MemberCallEntry { name: Name = 0, called: Name? = null }

pub struct Builder {
    hir: HirFile = HirFile{}, bound: BoundView = BoundView{}, atoms: AtomView = AtomView{},
    parts: List<SurfacePart> = List<SurfacePart>{}, hidden: List<HiddenSpan> = List<HiddenSpan>{},
    marks: List<MarkEntry> = List<MarkEntry>{}, declared: List<DeclaredEntry> = List<DeclaredEntry>{},
    surface: Surface = Surface{},

    static fn create(hir: HirFile, bound: BoundView, atoms: AtomView): Builder {
        return Builder{ hir: hir, bound: bound, atoms: atoms };
    }

    fn build(*_, options: SurfaceOptions): Surface? {
        let prev_fn: FnId? = null;
        for (stmt_id of _.hir.ids(_.hir.body)) {
            if (!_.addStatement(stmt_id, prev_fn)) return null;
            prev_fn = if (@as(usize, stmt_id) < _.hir.stmts.len)
                switch (_.hir.stmts[@as(usize, stmt_id)].kind) { .Fn f => f, else => null } else null;
        }
        if (!options.emits_declarations) _.narrowNamespaceImports(options);
        if (_.bound.extent == .Unbound) {
            if (!_.addOtherSpecifiers()) return null;
            _.surface.exports.clear();
            return _.finish(.Imports);
        }
        for (m of _.hir.modules) {
            if (m.name_kind == .Ident) continue;
            let part: u32 = 0;
            if (p := _.partAt(m.name_pos)) { part = p; } else return null;
            _.surface.exports.push(Export{ name: GLOBAL, part: part });
            if (m.name_kind == .String) _.addImport(m.name_atom, EVERYTHING, part);
        }
        if (!_.hideBodies() || !_.addOtherSpecifiers()) return null;
        let aliases = List<u32>{};
        if (al := _.addNames()) { aliases = move al; } else return null;
        if (!_.addAssignments() || !_.addImpliedMentions(options)) return null;
        sortDedupMarks(*_.marks);

        let part: u32 = 0;
        while (@as(usize, part) < _.parts.len_val) : (part += 1) {
            const first = _.surface.uses.len_val;
            if (!_.readTextOf(part)) return null;
            if (binarySearchU32(aliases.slice(), part)) {
                let at = first; const end_uses = _.surface.uses.len_val;
                while (at < end_uses) : (at += 1) _.addUse(_.surface.uses.slice()[at].dst, part);
                let ah = Wyhash.init(_.surface.aliases);
                ah.writeU64(_.parts.slice()[@as(usize, part)].hash);
                _.surface.aliases = ah.finish();
            }
        }
        for (u of _.surface.uses.slice()) {
            const p_src = _.parts.slice()[@as(usize, u.src)];
            const p_dst = _.parts.slice()[@as(usize, u.dst)];
            if (!p_src.kind.isCode()) {
                let ah = Wyhash.init(_.surface.aliases);
                ah.writeU64(p_src.hash); ah.writeU64(p_dst.hash);
                _.surface.aliases = ah.finish();
            }
        }
        if (!_.addControlFlow()) return null;
        return _.finish(.Parts);
    }

    fn text(start: u32, end: u32): ([]const u8)? {
        const s = @as(usize, start); const e = @as(usize, end);
        return if (s > e || e > _.hir.text.len) null else _.hir.text[s..e];
    }
    fn partAt(position: u32): u32? {
        const ps = _.parts.slice(); let lo: usize = 0; let hi = ps.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (ps[mid].start <= position) lo = mid + 1 else hi = mid; }
        return if (lo == 0) null else @as(u32, @intCast(lo - 1));
    }
    fn isHidden(position: u32): bool {
        const hs = _.hidden.slice(); let lo: usize = 0; let hi = hs.len;
        while (lo < hi) { const mid = lo + (hi - lo) / 2; if (hs[mid].start <= position) lo = mid + 1 else hi = mid; }
        return lo > 0 && position < hs[lo - 1].end;
    }
    fn positionOf(decl: Decl): u32 {
        return switch (decl) {
            .Var pos => pos, .Param pos => pos, .Require pos => pos, .Interface pos => pos,
            .Alias pos => pos, .EnumDecl pos => pos, .Other pos => pos,
            .ImportDefault id => if (@as(usize, id) < _.hir.imports.len) _.hir.imports[@as(usize, id)].default_pos else 0,
            .ImportNamespace id => if (@as(usize, id) < _.hir.imports.len) _.hir.imports[@as(usize, id)].namespace_pos else 0,
            .Fn f => if (@as(usize, f) < _.hir.fns.len) _.hir.fns[@as(usize, f)].anchor else 0,
            .ClassDecl c => if (@as(usize, c) < _.bound.decl_positions.len) _.bound.decl_positions[@as(usize, c)] else 0,
            .ModuleDecl m => if (@as(usize, m) < _.hir.modules.len) _.hir.modules[@as(usize, m)].name_pos else 0,
        };
    }
    fn addUse(*_, src: u32, dst: u32) { if (src != dst) _.surface.uses.push(UseEdge{ src: src, dst: dst }); }
    fn addImport(*_, specifier: Atom, name: Name, part: u32) {
        _.surface.imports.push(Import{ specifier: nameOf(_.atoms.bytes(specifier)), name: name, part: part });
    }
    fn addPart(*_, start: u32, end: u32, hash: u64, has_import: bool, spec: Atom, imp_name: Name): u32 {
        const part = @as(u32, @intCast(_.parts.len_val));
        _.parts.push(SurfacePart{ start: start, end: end, hash: hash, kind: if (has_import) .ImportPart else .Code });
        if (has_import) _.addImport(spec, imp_name, part);
        return part;
    }
    fn attrText(e: ExprId): []const u8 {
        if (e == ID_NONE || @as(usize, e) >= _.hir.exprs.len) return "";
        const ex = _.hir.exprs[@as(usize, e)];
        return _.text(ex.pos, ex.end) ?? "";
    }

    fn addStatement(*_, statement: StmtId, prev_fn: FnId?): bool {
        if (@as(usize, statement) >= _.hir.stmts.len) return false;
        const st = _.hir.stmts[@as(usize, statement)];
        switch (st.kind) {
            .Import imp_id => {
                if (@as(usize, imp_id) >= _.hir.imports.len) return false;
                const it = _.hir.imports[@as(usize, imp_id)];
                let ch = Wyhash.init(0);
                ch.writeBytes(_.atoms.bytes(it.spec)); ch.writeBool(it.type_only); ch.writeU8(it.phase); ch.writeBytes(_.attrText(it.attributes));
                const clause = ch.finish();
                const keyword = _.addPart(st.start, st.start, clause, false, ATOM_NONE, 0);
                _.parts.sliceMut()[@as(usize, keyword)].kind = .ImportPart;
                if (it.default_atom != ATOM_NONE) {
                    let dh = Wyhash.init(clause); dh.writeBytes(_.atoms.bytes(it.default_atom));
                    * = _.addPart(it.default_pos, it.default_pos, dh.finish(), true, it.spec, EVERYTHING);
                }
                if (it.namespace != ATOM_NONE) {
                    let nh = Wyhash.init(clause); nh.writeU32(STAR); nh.writeBytes(_.atoms.bytes(it.namespace));
                    const part = _.addPart(it.namespace_pos, it.namespace_pos, nh.finish(), true, it.spec, EVERYTHING);
                    _.parts.sliceMut()[@as(usize, part)].kind = .NamespaceImport(nameOf(_.atoms.bytes(it.spec)));
                }
                const ns = @as(usize, it.named_start); const nl = @as(usize, it.named_len); let i: usize = 0;
                while (i < nl && ns + i < _.hir.named_imports.len) : (i += 1) {
                    const named = _.hir.named_imports[ns + i];
                    * = _.addPart(named.start, named.end, clause, true, it.spec, importedName(_.atoms.bytes(named.imported)));
                }
            },
            .ExportNamed ex_id => {
                if (@as(usize, ex_id) >= _.hir.export_named.len) return false;
                const it = _.hir.export_named[@as(usize, ex_id)];
                if (it.items_len == 0) {
                    * = _.addPart(st.start, st.end, 0, false, ATOM_NONE, 0);
                } else {
                    let ch = Wyhash.init(0);
                    ch.writeBytes(_.atoms.bytes(it.spec)); ch.writeBool(it.type_only); ch.writeBytes(_.attrText(it.attributes));
                    const clause = ch.finish();
                    * = _.addPart(st.start, st.start, clause, false, ATOM_NONE, 0);
                    const is_s = @as(usize, it.items_start); const is_l = @as(usize, it.items_len); let i: usize = 0;
                    while (i < is_l && is_s + i < _.hir.export_specs.len) : (i += 1) {
                        const named = _.hir.export_specs[is_s + i];
                        * = _.addPart(named.start, named.end, clause, it.has_module_specifier, it.spec, importedName(_.atoms.bytes(named.local)));
                    }
                }
            },
            .ExportStar es => {
                if (es.alias != ATOM_NONE) { * = _.addPart(st.start, st.end, 0, true, es.spec, EVERYTHING); }
                else {
                    const part = _.addPart(st.start, st.end, 0, true, es.spec, STAR);
                    _.surface.exports.push(Export{ name: STAR, part: part });
                }
            },
            .ExportAssign => return false,
            .Fn f => {
                let follows = false;
                if (pf := prev_fn) {
                    if (@as(usize, pf) < _.hir.fns.len && @as(usize, f) < _.hir.fns.len) {
                        const prev = _.hir.fns[@as(usize, pf)]; const cur = _.hir.fns[@as(usize, f)];
                        follows = prev.name == cur.name || ((prev.flags & cur.flags) & FLAG_DEFAULT) != 0;
                    }
                }
                * = _.addPart(st.start, st.end, if (follows) 1 else 0, false, ATOM_NONE, 0);
            },
            else => { * = _.addPart(st.start, st.end, 0, false, ATOM_NONE, 0); },
        }
        return true;
    }

    fn addOtherSpecifiers(*_): bool {
        for (it of _.hir.specifier_uses) {
            let part: u32 = 0;
            if (p := _.partAt(it.pos)) { part = p; } else return false;
            if (_.isHidden(it.pos)) _.addImport(it.spec, EVERYTHING, NO_PART)
            else if (_.parts.slice()[@as(usize, part)].kind.isCode()) _.addImport(it.spec, EVERYTHING, part);
        }
        return true;
    }

    fn constantTypeOf(e: ExprId): u8? {
        if (e == ID_NONE) return 1;
        if (@as(usize, e) >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[@as(usize, e)].kind) {
            .Null => 2,
            .Jsx jid => {
                if (@as(usize, jid) >= _.hir.jsx.len) return null;
                const j = _.hir.jsx[@as(usize, jid)];
                if (j.has_tag) return 4;
                for (cid of _.hir.ids(j.children)) {
                    if (@as(usize, cid) >= _.hir.exprs.len) return null;
                    const deferred = switch (_.hir.exprs[@as(usize, cid)].kind) {
                        .Jsx cj => @as(usize, cj) < _.hir.jsx.len && _.hir.jsx[@as(usize, cj)].has_tag,
                        .JsxText => true, else => false,
                    };
                    if (!deferred) return null;
                }
                return 8;
            },
            else => null,
        };
    }

    fn summaryOfBody(f: FnId): u8? {
        if (@as(usize, f) >= _.hir.fns.len || @as(usize, f) >= _.bound.fns.len) return null;
        const func = _.hir.fns[@as(usize, f)]; const info = _.bound.fns[@as(usize, f)];
        if (func.kind == .Constructor) {
            switch (info.owner) {
                .Member mid => {
                    if (@as(usize, mid) < _.bound.member_owner.len) {
                        switch (_.bound.member_owner[@as(usize, mid)]) {
                            .ClassRef cid => {
                                let is_seen = false;
                                if (@as(usize, cid) < _.hir.classes.len) {
                                    for (m_id of _.hir.ids(_.hir.classes[@as(usize, cid)].members)) {
                                        if (@as(usize, m_id) < _.hir.members.len) {
                                            const mem = _.hir.members[@as(usize, m_id)];
                                            if (mem.kind == .Property && !mem.has_ty && !mem.has_init) { is_seen = true; break; }
                                        }
                                    }
                                }
                                if (!is_seen) {
                                    for (loc of _.bound.scopeLocals(info.scope)) {
                                        if ((_.bound.symbol(loc.sym).flags & (SYM_CLASS | SYM_ENUM)) != 0) { is_seen = true; break; }
                                    }
                                }
                                return if (!is_seen) 0 else null;
                            },
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        if (info.has_exit) return null;
        if (func.has_ret || func.kind == .Setter) return 0;
        if ((func.flags & FLAG_GENERATOR) != 0) return null;
        switch (func.body) { .Expr e => return _.constantTypeOf(e), else => {} }
        let types: u8 = 0; let returns_a_value = false;
        for (stmt_id of _.bound.fnReturns(info.returns)) {
            if (@as(usize, stmt_id) >= _.hir.stmts.len) return null;
            switch (_.hir.stmts[@as(usize, stmt_id)].kind) {
                .Return e => {
                    if (ct := _.constantTypeOf(e)) { types |= ct; } else return null;
                    if (e != ID_NONE) returns_a_value = true;
                },
                else => return null,
            }
        }
        if (returns_a_value) return if (info.end == UNREACHABLE) types else null;
        return switch (info.owner) { .Expr => null, else => 0 };
    }

    fn hideBodies(*_): bool {
        let fi: usize = 0;
        while (fi < _.bound.fns.len && fi < _.hir.fns.len) : (fi += 1) {
            const f = @as(FnId, @intCast(fi)); const info = _.bound.fns[fi]; const func = _.hir.fns[fi];
            let end_pos: u32 = 0;
            switch (info.owner) {
                .Expr e => {
                    const m0: u8 = if (info.is_context_sensitive) 1 else 0;
                    const m1: u8 = if (info.has_context_sensitive_params) 2 else 0;
                    _.marks.push(MarkEntry{ pos: func.anchor, mark: m0 | m1 });
                    if (@as(usize, e) >= _.hir.exprs.len) continue;
                    end_pos = _.hir.exprs[@as(usize, e)].end;
                },
                .Stmt s => { if (@as(usize, s) >= _.hir.stmts.len) continue; end_pos = _.hir.stmts[@as(usize, s)].end; },
                .Member m => { if (@as(usize, m) >= _.hir.members.len) continue; end_pos = _.hir.members[@as(usize, m)].end; },
                else => continue,
            }
            let start_pos: u32 = 0;
            switch (func.body) {
                .None => continue,
                .Expr => { start_pos = func.anchor + 1; },
                .Block => { if (bs := findBodyStart(_.hir.body_starts, f)) { start_pos = bs; } else continue; },
            }
            if (summary := _.summaryOfBody(f)) {
                _.marks.push(MarkEntry{ pos: start_pos, mark: summary });
                _.hidden.push(HiddenSpan{ start: start_pos + 1, end: end_pos });
            }
        }
        sortDedupHidden(*_.hidden);
        for (m of _.hir.modules) { if (_.isHidden(m.name_pos)) return false; }
        for (st of _.hir.stmts) {
            const is_mod = switch (st.kind) {
                .Import => true, .ImportEquals => true, .ExportNamed => true,
                .ExportStar => true, .ExportDefault => true, .ExportAssign => true, else => false,
            };
            if (is_mod && _.isHidden(st.start)) return false;
        }
        return true;
    }

    fn insertDeclared(*_, name: []const u8, part: u32): u32? {
        for (*entry of _.declared.sliceMut()) {
            if (std.mem.eql(u8, entry.name, name)) { const prev = entry.part; entry.part = part; return prev; }
        }
        _.declared.push(DeclaredEntry{ name: name, part: part });
        return null;
    }
    fn findDeclared(name: []const u8): u32? {
        for (entry of _.declared.slice()) { if (std.mem.eql(u8, entry.name, name)) return entry.part; }
        return null;
    }
    fn removeDeclared(*_, name: []const u8) {
        let sl = _.declared.sliceMut(); let w: usize = 0; let r: usize = 0;
        while (r < sl.len) : (r += 1) { if (!std.mem.eql(u8, sl[r].name, name)) { sl[w] = sl[r]; w += 1; } }
        _.declared.len_val = w;
    }

    fn addNames(*_): List<u32>? {
        let aliases = List<u32>{};
        for (ex of _.surface.exports.slice()) { if (ex.name == STAR) aliases.push(ex.part); }
        const has_stars = !aliases.isEmpty();
        if (aliases.len_val != _.bound.export_stars_len || _.bound.scope_locals_start.len == 0) return null;

        let pass: u8 = 0;
        while (pass < 2) : (pass += 1) {
            const is_exported = pass == 1;
            if (is_exported && !_.hir.has_module_syntax) break;
            const table = if (is_exported) _.bound.symbolExports(_.bound.file_symbol) else _.bound.scopeLocals(0);
            for (entry of table) {
                const name = _.atoms.bytes(entry.name);
                const sym = _.bound.symbol(entry.sym);
                const decls = _.bound.declsOf(entry.sym);
                if (decls.len > 0) {
                    switch (decls[0]) {
                        .ModuleDecl mid => { if (@as(usize, mid) < _.hir.modules.len && _.hir.modules[@as(usize, mid)].name_kind != .Ident) continue; },
                        else => {},
                    }
                }
                if (!isAllAscii(name) || std.mem.eql(u8, name, "export=")
                    || std.mem.eql(u8, name, "__esModule") || std.mem.eql(u8, name, "module.exports") || decls.len == 0) return null;
                let nh = Wyhash.init(_.surface.names); nh.writeBytes(name); nh.writeBool(is_exported); _.surface.names = nh.finish();
                for (decl of decls) {
                    const pos = _.positionOf(decl);
                    if (_.isHidden(pos)) return null;
                    let part: u32 = 0;
                    if (p := _.partAt(pos)) { part = p; } else return null;
                    if (other := _.insertDeclared(name, part)) {
                        _.addUse(part, other); _.addUse(other, part);
                        const pair: [2]u32 = [part, other];
                        for (pp of pair) {
                            if (spec := _.parts.slice()[@as(usize, pp)].namespace()) {
                                _.parts.sliceMut()[@as(usize, pp)].kind = .ImportPart;
                                _.surface.imports.push(Import{ specifier: spec, name: EVERYTHING, part: pp });
                            }
                        }
                    }
                    const is_inferred = switch (decl) {
                        .Fn f => @as(usize, f) < _.hir.fns.len && !_.hir.fns[@as(usize, f)].has_ret,
                        .ClassDecl c => {
                            let res = false;
                            if (@as(usize, c) < _.hir.classes.len) {
                                const base = _.hir.classes[@as(usize, c)].extends_expr;
                                if (base != ID_NONE && @as(usize, base) < _.hir.exprs.len) {
                                    res = switch (_.hir.exprs[@as(usize, base)].kind) { .Call => true, else => false };
                                }
                            }
                            res;
                        },
                        .Var => true, .Alias => true, else => false,
                    };
                    if (is_inferred) _.surface.inferred.push(Export{ name: nameOf(name), part: part });
                    if (is_exported) {
                        const hashed_name = nameOf(name);
                        _.surface.exports.push(Export{ name: hashed_name, part: part });
                        _.parts.sliceMut()[@as(usize, part)].hash +%= @as(u64, hashed_name);
                        if ((sym.flags & SYM_ALIAS) != 0) { aliases.push(part); _.surface.exported_aliases.push(part); }
                    } else if (!_.hir.has_module_syntax) {
                        _.surface.exports.push(Export{ name: GLOBAL, part: part });
                    }
                }
                if (is_exported) {
                    let all_ignore = true;
                    for (decl of decls) {
                        const ig = switch (decl) {
                            .Fn f => @as(usize, f) < _.hir.fns.len && !_.hir.fns[@as(usize, f)].has_this_param,
                            .ClassDecl => true, .Interface => true, .Alias => true, .EnumDecl => true, .ModuleDecl => true, else => false,
                        };
                        if (!ig) { all_ignore = false; break; }
                    }
                    if (all_ignore) _.surface.ignoring_this.push(nameOf(name));
                }
            }
        }
        _.removeDeclared("default");
        if (has_stars) _.surface.aliases = _.surface.names;
        for (es of _.hir.export_specs) { if (p := _.partAt(es.start)) aliases.push(p) else return null; }
        for (ie of _.hir.import_equals) { if (p := _.partAt(ie.name_pos)) aliases.push(p) else return null; }
        sortU32(aliases.sliceMut());
        return aliases;
    }

    fn addAssignments(*_): bool {
        for (asgn of _.bound.assignments) {
            if (asgn.sym == ID_NONE) continue;
            const decls = _.bound.declsOf(asgn.sym);
            if (decls.len == 0 || @as(usize, asgn.expr) >= _.hir.exprs.len) continue;
            const declared_at = _.positionOf(decls[0]);
            const expr_pos = _.hir.exprs[@as(usize, asgn.expr)].pos;
            if (!_.isHidden(expr_pos)) {
                let p_decl: u32 = 0; let p_expr: u32 = 0;
                if (p := _.partAt(declared_at)) { p_decl = p; } else return false;
                if (p := _.partAt(expr_pos)) { p_expr = p; } else return false;
                _.addUse(p_decl, p_expr);
            } else if (!_.isHidden(declared_at)) {
                _.marks.push(MarkEntry{ pos: declared_at, mark: ~asgn.target_kind });
            }
        }
        for (e of _.bound.expando_declarations) {
            if (@as(usize, e) >= _.hir.exprs.len) return false;
            let object = e;
            while (pa := _.propertyAccess(object)) object = pa.obj;
            const expr_pos = _.hir.exprs[@as(usize, e)].pos;
            if (_.isHidden(expr_pos)) {
                const sym = _.bound.symbolOfExpr(object);
                if (sym == ID_NONE) return false;
                const decls = _.bound.declsOf(sym);
                if (decls.len == 0 || !_.isHidden(_.positionOf(decls[0]))) return false;
            } else if (decl_part := _.declarationOf(object)) {
                if (p := _.partAt(expr_pos)) _.addUse(decl_part, p) else return false;
            }
        }
        return true;
    }

    fn propertyAccess(e_in: ExprId): DotData? {
        if (e_in == ID_NONE) return null;
        let e = e_in;
        while (@as(usize, e) < _.hir.exprs.len) {
            switch (_.hir.exprs[@as(usize, e)].kind) {
                .Dot d => return d,
                .Index obj => return DotData{ obj: obj, name: ATOM_NONE },
                .Assign inner => { e = inner; }, .As inner => { e = inner; }, .Satisfies inner => { e = inner; },
                .Instantiation inner => { e = inner; }, .NonNull inner => { e = inner; },
                else => return null,
            }
        }
        return null;
    }

    fn declarationOf(e: ExprId): u32? {
        if (@as(usize, e) >= _.hir.exprs.len) return null;
        return switch (_.hir.exprs[@as(usize, e)].kind) { .Ident name => _.findDeclared(_.atoms.bytes(name)), else => null };
    }

    fn jsxNamespaceAt(options: SurfaceOptions, idx: usize): []const u8 {
        const raw: []const u8 = if (idx == 0) "React" else if (idx == 1) options.react_namespace
            else if (idx == 2) options.jsx_factory else if (idx == 3) options.jsx_fragment_factory
            else if (idx == 4) _.atoms.bytes(_.hir.jsx_pragmas.factory) else _.atoms.bytes(_.hir.jsx_pragmas.fragment_factory);
        return wordAtStart(trimAsciiStart(raw));
    }

    fn narrowNamespaceImports(*_, options: SurfaceOptions) {
        const src_text = _.hir.text; let ns_count: usize = 0;
        for (p of _.parts.slice()) { if (p.namespace() != null) ns_count += 1; }
        if (ns_count == 0 || ns_count > 256) return;
        let esc_from: usize = 0;
        while (at := findSubstringFrom(src_text, "\\u", esc_from)) {
            if (at + 1 < src_text.len && isEscapedWordByte(src_text[at + 1..])) return;
            esc_from = at + 2;
        }
        let import_starts = List<usize>{}; let import_ends = List<usize>{};
        for (stmt_id of _.hir.ids(_.hir.body)) {
            if (@as(usize, stmt_id) >= _.hir.stmts.len) continue;
            const st = _.hir.stmts[@as(usize, stmt_id)];
            const is_imp = switch (st.kind) { .Import => true, else => false };
            if (is_imp) { import_starts.push(@as(usize, st.start)); import_ends.push(@as(usize, st.end)); }
        }
        const orig_len = _.surface.imports.len_val; let index: usize = 0;
        while (index < orig_len) : (index += 1) {
            const part_idx = @as(usize, _.surface.imports.slice()[index].part);
            if (part_idx >= _.parts.len_val) continue;
            const part = _.parts.slice()[part_idx];
            let specifier: Name = 0;
            if (sp := part.namespace()) { specifier = sp; } else continue;
            const pstart = @as(usize, part.start);
            if (pstart >= src_text.len) continue;
            let name: []const u8 = "";
            if (w := plainWordAtStart(src_text[pstart..])) { name = w; } else continue;
            let is_jsx = false; let ji: usize = 0;
            while (ji < 6) : (ji += 1) { if (std.mem.eql(u8, _.jsxNamespaceAt(options, ji), name)) { is_jsx = true; break; } }
            if (is_jsx) continue;

            let members = List<MemberCallEntry>{}; let ok = true; let pos: usize = 0;
            while (at := findSubstringFrom(src_text, name, pos)) {
                pos = at + name.len;
                const prev_word = at > 0 && isWordByte(src_text[at - 1]);
                if (prev_word || !std.mem.eql(u8, wordAtStart(src_text[at..]), name)
                    || isBeforeProperty(src_text[0..at]) || isInImportRanges(import_starts.slice(), import_ends.slice(), at)) continue;
                const after_name = src_text[at + name.len..];
                if (after_name.len == 0 || after_name[0] != '.') { ok = false; break; }
                const rest = after_name[1..];
                if (member := plainWordAtStart(rest)) {
                    const mn = importedName(member);
                    members.push(MemberCallEntry{ name: mn, called: calledName(src_text[0..at], mn, rest[member.len..]) });
                } else { ok = false; break; }
            }
            if (!ok) continue;
            _.surface.imports.sliceMut()[index].name = MEMBERS;
            for (mc of members.slice()) {
                _.surface.imports.push(Import{ specifier: specifier, name: mc.name, part: NO_PART });
                if (cn := mc.called) _.surface.calls.push(Import{ specifier: specifier, name: cn, part: NO_PART });
            }
        }
    }

    fn addImpliedMentions(*_, options: SurfaceOptions): bool {
        let has_ns = false;
        for (p of _.parts.slice()) { if (p.namespace() != null) { has_ns = true; break; } }
        if (has_ns) {
            for (call of _.hir.calls) {
                if (pa := _.propertyAccess(call.callee)) {
                    const is_plain = @as(usize, call.callee) < _.hir.exprs.len
                        && switch (_.hir.exprs[@as(usize, call.callee)].kind) { .Dot => true, else => false };
                    if (@as(usize, pa.obj) >= _.hir.exprs.len) continue;
                    const obj_pos = _.hir.exprs[@as(usize, pa.obj)].pos;
                    const is_hidden = _.isHidden(obj_pos);
                    if (is_plain && is_hidden) continue;
                    if (decl := _.declarationOf(pa.obj)) {
                        if (spec := _.parts.slice()[@as(usize, decl)].namespace()) {
                            const name: Name = if (is_plain) nameOf(_.atoms.bytes(pa.name)) else EVERYTHING;
                            let part: u32 = NO_PART;
                            if (!is_hidden) { if (p := _.partAt(obj_pos)) { part = p; } else return false; }
                            _.surface.calls.push(Import{ specifier: spec, name: name, part: part });
                        }
                    }
                }
            }
        }
        let ji: usize = 0;
        while (ji < 6) : (ji += 1) {
            const factory = _.jsxNamespaceAt(options, ji);
            for (en of _.hir.enums) { if (std.mem.eql(u8, _.atoms.bytes(en.name), factory)) return false; }
            if (decl := _.findDeclared(factory)) {
                for (elem of _.hir.jsx) {
                    if (elem.end == 0) return false;
                    if (p := _.partAt(elem.end - 1)) _.addUse(p, decl) else return false;
                }
            }
        }
        return true;
    }

    fn readTextOf(*_, part: u32): bool {
        let start = _.parts.slice()[@as(usize, part)].start;
        const end = _.parts.slice()[@as(usize, part)].end;
        let hasher = Wyhash.init(_.parts.slice()[@as(usize, part)].hash);
        const hs = _.hidden.slice(); let next: usize = 0;
        while (next < hs.len && hs[next].start < start) : (next += 1) {}
        while (start < end) {
            let until = end; let resumed = end;
            if (next < hs.len && hs[next].start < end) { until = hs[next].start; resumed = hs[next].end; }
            let chunk: []const u8 = "";
            if (t := _.text(start, until)) { chunk = t; } else return false;
            hasher.writeBytes(chunk);
            const ms = _.marks.slice(); let mi: usize = 0;
            while (mi < ms.len && ms[mi].pos < start) : (mi += 1) {}
            while (mi < ms.len && ms[mi].pos < until) : (mi += 1) {
                hasher.writeU32(ms[mi].pos - start); hasher.writeU8(ms[mi].mark);
            }
            if (_.parts.slice()[@as(usize, part)].kind.isCode()) { if (!_.addMentions(part, chunk, *hasher)) return false; }
            start = resumed; next += 1;
        }
        _.parts.sliceMut()[@as(usize, part)].hash = hasher.finish();
        return true;
    }

    fn addMentions(*_, part: u32, chunk_text: []const u8, hasher: *Wyhash): bool {
        let at: usize = 0;
        while (at < chunk_text.len) {
            const byte = chunk_text[at];
            if (!isWordByte(byte)) {
                at += 1;
                if (byte == '\\' && isEscapedWordByte(chunk_text[at..])) return false;
                continue;
            }
            const word = wordAtStart(chunk_text[at..]);
            const is_property = isBeforeProperty(chunk_text[0..at]);
            at += word.len;
            if (is_property) continue;
            if (decl := _.findDeclared(word)) {
                const imported = _.parts.slice()[@as(usize, decl)];
                if (spec := imported.namespace()) {
                    if (at < chunk_text.len && chunk_text[at] == '.') {
                        if (member := plainWordAtStart(chunk_text[at + 1..])) {
                            hasher.writeU64(imported.hash);
                            _.surface.imports.push(Import{ specifier: spec, name: importedName(member), part: part });
                            continue;
                        }
                    }
                }
                _.addUse(part, decl);
            }
        }
        return true;
    }

    fn addControlFlow(*_): bool {
        let has_prev = false; let prev_part: u32 = 0; let prev_flow: FlowId = 0; let last_effect: u32? = null;
        for (stmt_id of _.hir.ids(_.hir.body)) {
            if (@as(usize, stmt_id) >= _.hir.stmts.len) continue;
            const st = _.hir.stmts[@as(usize, stmt_id)];
            const is_fn = switch (st.kind) { .Fn => true, else => false };
            if (is_fn) continue;
            let part: u32 = 0;
            if (p := _.partAt(st.start)) { part = p; } else return false;
            let flow = _.bound.flowOfStmt(stmt_id);
            if (has_prev) {
                while (flow != prev_flow && @as(usize, flow) < _.bound.flows.len) {
                    const fn_node = _.bound.flows[@as(usize, flow)];
                    if (!fn_node.is_assign || fn_node.target_is_expr) break;
                    flow = fn_node.before;
                }
                if (flow != prev_flow) last_effect = prev_part;
            }
            has_prev = true; prev_part = part; prev_flow = _.bound.flowOfStmt(stmt_id);
            if (effect := last_effect) {
                if (_.parts.slice()[@as(usize, part)].kind.isCode()) _.addUse(part, effect);
            }
        }
        return true;
    }

    fn finish(*_, detail: Detail): Surface {
        let surface = move _.surface;
        surface.detail = detail;
        sortDedupUses(*surface.uses);
        let is_kept = List<bool>{}; is_kept.fill(_.parts.len_val, false);
        for (ex of surface.exports.slice()) {
            const pi = @as(usize, ex.part);
            if (pi < is_kept.len_val) is_kept.sliceMut()[pi] = true;
        }
        markReachable(surface.uses.slice(), is_kept.sliceMut());

        let numbers = List<u32>{}; numbers.fill(_.parts.len_val, NO_PART);
        let repeat_keys = List<u64>{}; let repeat_vals = List<u64>{};
        let at: usize = 0;
        while (at < _.parts.len_val) : (at += 1) {
            if (!is_kept.slice()[at]) continue;
            const ph = _.parts.slice()[at].hash;
            let count: u64 = 1; let found = false; let ri: usize = 0;
            while (ri < repeat_keys.len_val) : (ri += 1) {
                if (repeat_keys.slice()[ri] == ph) {
                    count = repeat_vals.slice()[ri] + 1; repeat_vals.sliceMut()[ri] = count; found = true; break;
                }
            }
            if (!found) { repeat_keys.push(ph); repeat_vals.push(1); }
            numbers.sliceMut()[at] = @as(u32, @intCast(surface.parts.len_val));
            surface.parts.push(ph +% count);
        }

        const nums = numbers.slice(); const kept = is_kept.slice();
        let u_sl = surface.uses.sliceMut(); let uw: usize = 0; let ur: usize = 0;
        while (ur < u_sl.len) : (ur += 1) {
            const s_idx = @as(usize, u_sl[ur].src);
            if (s_idx < kept.len && kept[s_idx]) {
                u_sl[uw] = UseEdge{ src: renumberPart(nums, u_sl[ur].src), dst: renumberPart(nums, u_sl[ur].dst) };
                uw += 1;
            }
        }
        surface.uses.len_val = uw;

        for (*imp of surface.imports.sliceMut()) imp.part = renumberPart(nums, imp.part);
        for (*call of surface.calls.sliceMut()) call.part = renumberPart(nums, call.part);
        for (*ex of surface.exports.sliceMut()) ex.part = renumberPart(nums, ex.part);
        for (*inf of surface.inferred.sliceMut()) inf.part = renumberPart(nums, inf.part);
        for (*ea of surface.exported_aliases.sliceMut()) ea.* = renumberPart(nums, ea.*);

        let inf_sl = surface.inferred.sliceMut(); let iw: usize = 0; let ir: usize = 0;
        while (ir < inf_sl.len) : (ir += 1) { if (inf_sl[ir].part != NO_PART) { inf_sl[iw] = inf_sl[ir]; iw += 1; } }
        surface.inferred.len_val = iw;
        sortDedupExportsByPart(*surface.inferred);
        sortDedupImports(*surface.imports);
        sortDedupImports(*surface.calls);
        sortU32(surface.ignoring_this.sliceMut());
        sortDedupExports(*surface.exports);
        return surface;
    }

    ~init() {}
}

fn renumberPart(nums: []const u32, p: u32): u32 { const i = @as(usize, p); return if (i < nums.len) nums[i] else NO_PART; }

pub fn isWordByte(byte: u8): bool {
    return (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || byte == '_' || byte == '$';
}
pub fn wordAtStart(text: []const u8): []const u8 {
    let n: usize = 0; while (n < text.len && isWordByte(text[n])) : (n += 1) {} return text[0..n];
}
pub fn plainWordAtStart(text: []const u8): ([]const u8)? {
    const word = wordAtStart(text);
    if (word.len == 0) return null;
    if (word.len < text.len && (text[word.len] == '\\' || text[word.len] >= 0x80)) return null;
    return word;
}
pub fn calledName(before_in: []const u8, name: Name, after: []const u8): Name? {
    let ai: usize = 0;
    while (ai < after.len && (after[ai] == ')' || after[ai] == '!' || isAsciiSpace(after[ai]))) : (ai += 1) {}
    const rest = after[ai..];
    let blen = before_in.len;
    while (blen > 0 && (before_in[blen - 1] == '(' || isAsciiSpace(before_in[blen - 1]))) : (blen -= 1) {}
    const before = before_in[0..blen];
    if (rest.len > 0 && (rest[0] == '.' || rest[0] == ',' || rest[0] == ';' || rest[0] == ':' || rest[0] == '}' || rest[0] == ']')) return null;
    if (after.len > 0 && after[0] == '(') return name;
    if (rest.len > 0 && rest[0] == '/') return EVERYTHING;
    const rw = wordAtStart(rest);
    if (std.mem.eql(u8, rw, "as") || std.mem.eql(u8, rw, "satisfies")) return EVERYTHING;
    if (before.len > 0 && before[before.len - 1] == '>' && !(before.len >= 2 && before[before.len - 2] == '=')) return EVERYTHING;
    return name;
}
pub fn isBeforeProperty(text: []const u8): bool { return text.len >= 2 && text[text.len - 1] == '.' && text[text.len - 2] != '.'; }
pub fn findSubstringFrom(text: []const u8, needle: []const u8, start: usize): usize? {
    if (needle.len == 0 || start + needle.len > text.len) return null;
    let i = start; const limit = text.len - needle.len;
    while (i <= limit) : (i += 1) { if (std.mem.eql(u8, text[i..i + needle.len], needle)) return i; }
    return null;
}
pub fn isEscapedWordByte(text: []const u8): bool {
    if (text.len == 0 || text[0] != 'u') return false;
    let digits: []const u8 = if (text.len >= 2 && text[1] == '{') text[2..] else text[1..(if (text.len < 5) text.len else 5)];
    let val: u32 = 0;
    for (b of digits) {
        let d: u32 = 0;
        if (b >= '0' && b <= '9') d = @as(u32, b - '0')
        else if (b >= 'a' && b <= 'f') d = @as(u32, b - 'a' + 10)
        else if (b >= 'A' && b <= 'F') d = @as(u32, b - 'A' + 10)
        else break;
        val = val * 16 + d;
        if (val > 255) return false;
    }
    return isWordByte(@as(u8, @intCast(val)));
}

fn isAsciiSpace(b: u8): bool { return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C; }
fn trimAsciiStart(s: []const u8): []const u8 { let i: usize = 0; while (i < s.len && isAsciiSpace(s[i])) : (i += 1) {} return s[i..]; }
fn isAllAscii(s: []const u8): bool { for (b of s) { if (b >= 0x80) return false; } return true; }
fn bytesContains(hay: []const u8, needle: []const u8): bool { return findSubstringFrom(hay, needle, 0) != null; }
fn hasSuffixBytes(s: []const u8, suf: []const u8): bool { return s.len >= suf.len && std.mem.eql(u8, s[s.len - suf.len..], suf); }

fn isInImportRanges(starts: []const usize, ends: []const usize, at: usize): bool {
    let lo: usize = 0; let hi = ends.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (ends[mid] <= at) lo = mid + 1 else hi = mid; }
    return lo < starts.len && at >= starts[lo] && at < ends[lo];
}
fn findBodyStart(entries: []const BodyStartEntry, f: FnId): u32? {
    let lo: usize = 0; let hi = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].fn_id < f) lo = mid + 1 else if (entries[mid].fn_id > f) hi = mid else return entries[mid].start;
    }
    return null;
}
fn binarySearchU32(s: []const u32, v: u32): bool {
    let lo: usize = 0; let hi = s.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (s[mid] < v) lo = mid + 1 else if (s[mid] > v) hi = mid else return true; }
    return false;
}
fn sortU32(s: []u32) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && s[j - 1] > key) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
}
fn sortDedupU64(list: *List<u64>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && s[j - 1] > key) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (s[r] != s[w - 1]) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupHidden(list: *List<HiddenSpan>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && (s[j - 1].start > key.start || (s[j - 1].start == key.start && s[j - 1].end > key.end))) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (s[r].end > s[w - 1].end) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupMarks(list: *List<MarkEntry>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && (s[j - 1].pos > key.pos || (s[j - 1].pos == key.pos && s[j - 1].mark > key.mark))) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (s[r].pos != s[w - 1].pos || s[r].mark != s[w - 1].mark) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupUses(list: *List<UseEdge>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && key.lessThan(s[j - 1])) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupImports(list: *List<Import>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && key.lessThan(s[j - 1])) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupExports(list: *List<Export>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && key.lessThan(s[j - 1])) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortDedupExportsByPart(list: *List<Export>) {
    let s = list.sliceMut(); let i: usize = 1;
    while (i < s.len) : (i += 1) { const key = s[i]; let j = i; while (j > 0 && key.lessByPart(s[j - 1])) : (j -= 1) s[j] = s[j - 1]; s[j] = key; }
    if (s.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < s.len) : (r += 1) { if (!s[r].eql(s[w - 1])) { s[w] = s[r]; w += 1; } }
    list.len_val = w;
}
fn sortResolutionImports(s: []ResolutionImport) {
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        const key = s[i]; let j = i;
        while (j > 0 && (s[j - 1].specifier > key.specifier || (s[j - 1].specifier == key.specifier && s[j - 1].mode > key.mode))) : (j -= 1) s[j] = s[j - 1];
        s[j] = key;
    }
}
