// Source: bun-v1.5.0 src/sema/program/code_walk/imported_constants.rs | Eco: standalone
//! Cross-module constant folding propagation: resolves re-exported constants through
//! star exports, tracks mock invalidations, shared module forms, and incremental re-folding.

pub type Atom = u32; pub type SymbolId = u32; pub type StmtId = u32; pub type ExprId = u32;
pub type ImportId = u32; pub type ImportSpecId = u32; pub type ExportSpecId = u32;
pub type ExportId = u32; pub type TableId = u32;

pub const MOST_FOLDINGS_OF_ONE_FILE: u32 = 64; pub const FILES_OF_ONE_SHARE: usize = 128;
pub const NO_HOLDER: u32 = 0xFFFF_FFFF; pub const NOT_LOADED: u32 = 0xFFFF_FFFF;
pub const ATOM_NONE: Atom = 0; pub const ATOM_DEFAULT: Atom = 1;
pub const EXPR_FLAG_RESOLVED_AT_RUNTIME: u32 = 1 << 0;

pub enum ModuleFormat: u8 { Esm, CommonJs, Unknown }
pub enum BindingKind: u8 { NoBinding, Import, Const, Let, Var, Function, Other }
pub enum ImportPhase: u8 { Evaluation, Source, Defer }

pub union(enum) Constant { Number: f64, Bool: bool, String: Atom, Null: void, Undefined: void }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown: void }

pub struct ImportedName {
    import_id: ImportId = 0, export_name: Atom = ATOM_NONE, member: Atom = ATOM_NONE,
    fn eql(other: ImportedName): bool {
        return _.import_id == other.import_id && _.export_name == other.export_name && _.member == other.member;
    }
}

pub struct ImportedConstant { name: ImportedName = ImportedName{}, value: Constant = Constant{ Undefined: {} } }
pub struct ExportVar { file: u32 = 0, symbol: SymbolId = 0, value: Constant? = null }

pub union(enum) Export {
    Unknown: void, NotLoaded: void, Missing: void, Ambiguous: void,
    Variable: ExportVar, Namespace: u32,

    fn isSameBinding(other: Export): bool {
        return switch (_) {
            .Variable a => switch (other) { .Variable b => a.file == b.file && a.symbol == b.symbol, else => false },
            .Namespace a => switch (other) { .Namespace b => a == b, else => false },
            else => false,
        };
    }
}

pub union(enum) TargetResult { Ok: u32, Err: Export }

pub union(enum) ImportSiteKind {
    Import: ImportId, ExportFrom: ExportId, ExportStar: StmtId, MockModule: ExprId, Other: u32,
    fn eql(other: ImportSiteKind): bool {
        return switch (_) {
            .Import a => switch (other) { .Import b => a == b, else => false },
            .ExportFrom a => switch (other) { .ExportFrom b => a == b, else => false },
            .ExportStar a => switch (other) { .ExportStar b => a == b, else => false },
            .MockModule a => switch (other) { .MockModule b => a == b, else => false },
            .Other a => switch (other) { .Other b => a == b, else => false },
        };
    }
}

pub struct ImportSite { kind: ImportSiteKind = ImportSiteKind{ Other: 0 } }
pub enum SiteResolutionKind: u8 { ConstantFile, ConstantOther, Computed, Unresolved }
pub struct SiteResolution { kind: SiteResolutionKind = .Unresolved, file_count: u32 = 0 }

pub union(enum) Decl {
    Var: u32, Fn: u32, Class: u32, Interface: u32, Alias: u32,
    ImportSpec: ImportSpecId, ImportDefault: ImportId, ImportNamespace: ImportId,
    ExportSpec: ExportSpecId, ExportStarAs: StmtId, ExportExpr: StmtId, Other: u32,
}

pub union(enum) Binding { Symbol: SymbolId, Arguments: u32, CommonJs: u8, Free: void }
pub union(enum) BindingInitializer { Expression: ExprId, None: void }
pub struct ExportStarStmt { has_alias: bool = false, type_only: bool = false }
pub union(enum) StmtKind { ExportDefault: ExprId, ExportStar: ExportStarStmt, Other: void }
pub struct ImportSpecInfo { import_id: ImportId = 0, imported: Atom = ATOM_NONE, type_only: bool = false }
pub struct ExportSpecInfo { export_id: ExportId = 0, local: Atom = ATOM_NONE, type_only: bool = false }
pub struct ExportStmtInfo { type_only: bool = false, has_module_specifier: bool = false }
pub struct TargetKey { path: []const u8 = "" }
pub struct CodeTarget { key: TargetKey = TargetKey{}, required: ([]const u8)? = null, shared_type: u32? = null, has_loader_attribute: bool = false }

pub union(enum) StoredByMocks {
    Nothing: void, EveryExport: void, Variables: []const SymbolId,
    fn isEveryExport(): bool { return switch (_) { .EveryExport => true, else => false }; }
}

pub struct U32Vec {
    ptr: ([*]u32!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn push(*_, val: u32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = val; } _.len_val += 1;
    }
    fn clear(*_) { _.len_val = 0; }
    fn contains(val: u32): bool { for (v of _.slice()) { if (v == val) return true; } return false; }
    fn insertUnique(*_, val: u32): bool { if (_.contains(val)) return false; _.push(val); return true; }
    fn clone(): U32Vec { let out = U32Vec{}; for (v of _.slice()) out.push(v); return move out; }
    fn eqlSlice(other: []const u32): bool {
        const s = _.slice();
        if (s.len != other.len) return false;
        let i: usize = 0;
        while (i < s.len) : (i += 1) { if (s[i] != other[i]) return false; }
        return true;
    }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) : (j -= 1) {
                const a = unsafe { _.ptr.?[j - 1] }; const b = unsafe { _.ptr.?[j] };
                if (a > b) { unsafe { _.ptr.?[j - 1] = b; _.ptr.?[j] = a; } } else break;
            }
        }
        let w: usize = 1; let r: usize = 1;
        while (r < _.len_val) : (r += 1) {
            if (unsafe { _.ptr.?[r] != _.ptr.?[w - 1] }) { unsafe { _.ptr.?[w] = _.ptr.?[r]; } w += 1; }
        }
        _.len_val = w;
    }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct PairU32 { first: u32 = 0, second: u32 = 0 }

pub struct PairU32Vec {
    ptr: ([*]PairU32!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const PairU32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]PairU32 = undefined; return e[0..0]; }
    fn push(*_, item: PairU32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(PairU32, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    fn contains(a: u32, b: u32): bool { for (p of _.slice()) { if (p.first == a && p.second == b) return true; } return false; }
    fn insertUnique(*_, a: u32, b: u32): bool { if (_.contains(a, b)) return false; _.push(PairU32{ first: a, second: b }); return true; }
    fn sortAndDedup(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) : (j -= 1) {
                const a = unsafe { _.ptr.?[j - 1] }; const b = unsafe { _.ptr.?[j] };
                const ka = (@as(u64, a.first) << 32) | @as(u64, a.second);
                const kb = (@as(u64, b.first) << 32) | @as(u64, b.second);
                if (ka > kb) { unsafe { _.ptr.?[j - 1] = b; _.ptr.?[j] = a; } } else break;
            }
        }
        let w: usize = 1; let r: usize = 1;
        while (r < _.len_val) : (r += 1) {
            const prev = unsafe { _.ptr.?[w - 1] }; const cur = unsafe { _.ptr.?[r] };
            if (prev.first != cur.first || prev.second != cur.second) { unsafe { _.ptr.?[w] = cur; } w += 1; }
        }
        _.len_val = w;
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct StarStmt { stmt: StmtId = 0, has_any_name: bool = false }
pub struct StarStmtVec {
    ptr: ([*]StarStmt!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const StarStmt { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]StarStmt = undefined; return e[0..0]; }
    fn push(*_, item: StarStmt) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(StarStmt, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct Stars {
    computed: bool = false, statements: StarStmtVec = StarStmtVec{}, first_with_name: PairU32Vec = PairU32Vec{},
    fn seesEveryName(): bool { for (st of _.statements.slice()) { if (st.has_any_name) return false; } return true; }
    fn findFirstWithName(name: Atom): u32? { for (entry of _.first_with_name.slice()) { if (entry.first == name) return entry.second; } return null; }
    fn recordNameIndex(*_, name: Atom, index: u32) {
        let i: usize = 0;
        while (i < _.first_with_name.len_val) : (i += 1) {
            if (unsafe { _.first_with_name.ptr.?[i].first == name }) {
                const cur = unsafe { _.first_with_name.ptr.?[i].second };
                if (cur / 2 != index) unsafe { _.first_with_name.ptr.?[i].second = cur | 1; }
                return;
            }
        }
        _.first_with_name.push(PairU32{ first: name, second: index * 2 });
    }
    ~init() { _.statements.~init(); _.first_with_name.~init(); }
}

pub struct StarsVec {
    ptr: ([*]Stars!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn resetToLen(*_, count: usize) {
        _.~init();
        if (count == 0) return;
        unsafe {
            let m = std.heap.c_allocator.alloc(Stars, count) catch @panic("OOM");
            let i: usize = 0;
            while (i < count) : (i += 1) { m[i] = Stars{}; }
            _.ptr = m.ptr; _.len_val = count; _.cap_val = count;
        }
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ResolvedEntry { file: u32 = 0, name: Atom = 0, has_export: bool = false, export_val: Export = Export{ Unknown: {} } }
pub struct ResolvedMap {
    ptr: ([*]ResolvedEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn findIndex(file: u32, name: Atom): usize? {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].file == file && _.ptr.?[i].name == name }) return i; }
        return null;
    }
    fn insert(*_, file: u32, name: Atom, has_export: bool, val: Export) {
        if (idx := _.findIndex(file, name)) { unsafe { _.ptr.?[idx].has_export = has_export; _.ptr.?[idx].export_val = val; } return; }
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ResolvedEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = ResolvedEntry{ file: file, name: name, has_export: has_export, export_val: val }; } _.len_val += 1;
    }
    fn clear(*_) { _.len_val = 0; }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct FirstTargets {
    start_of_file: PairU32Vec = PairU32Vec{}, of_sites: U32Vec = U32Vec{},
    fn findStart(file: u32): u32? { for (p of _.start_of_file.slice()) { if (p.first == file) return p.second; } return null; }
    fn clear(*_) { _.start_of_file.clear(); _.of_sites.clear(); }
    ~init() { _.start_of_file.~init(); _.of_sites.~init(); }
}

pub struct SpareTables {
    resolved: ResolvedMap = ResolvedMap{}, first_targets_of_sites: FirstTargets = FirstTargets{}, files_read: U32Vec = U32Vec{},
    fn clear(*_) { _.resolved.clear(); _.first_targets_of_sites.clear(); _.files_read.clear(); }
    ~init() { _.resolved.~init(); _.first_targets_of_sites.~init(); _.files_read.~init(); }
}

pub struct ImportedConstVec {
    ptr: ([*]ImportedConstant!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ImportedConstant { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ImportedConstant = undefined; return e[0..0]; }
    fn push(*_, item: ImportedConstant) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ImportedConstant, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct FileHoldersEntry { file: u32 = 0, holders: U32Vec = U32Vec{}, ~init() { _.holders.~init(); } }
pub struct FileHoldersMap {
    ptr: ([*]FileHoldersEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn find(file: u32): ([]const u32)? {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].file == file }) return unsafe { _.ptr.?[i].holders.slice() }; }
        return null;
    }
    fn upsert(*_, file: u32, move holders: U32Vec) {
        let found_idx: usize? = null;
        let i: usize = 0; while (i < _.len_val) : (i += 1) { if (unsafe { _.ptr.?[i].file == file }) { found_idx = i; break; } }
        if (idx := found_idx) {
            unsafe { _.ptr.?[idx].holders.~init(); _.ptr.?[idx].holders = move holders; }
        } else {
            if (_.len_val == _.cap_val) {
                const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
                unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(FileHoldersEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
            }
            unsafe { _.ptr.?[_.len_val] = FileHoldersEntry{ file: file, holders: move holders }; } _.len_val += 1;
        }
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ReplacementEntry { path: []const u8 = "", file: u32 = 0 }
pub struct ReplacementMap {
    ptr: ([*]ReplacementEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const ReplacementEntry { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]ReplacementEntry = undefined; return e[0..0]; }
    fn get(path: []const u8): u32? { for (entry of _.slice()) { if (std.mem.eql(u8, entry.path, path)) return entry.file; } return null; }
    fn eql(other: ReplacementMap): bool {
        const a = _.slice(); const b = other.slice();
        if (a.len != b.len) return false;
        let i: usize = 0; while (i < a.len) : (i += 1) { if (a[i].file != b[i].file || !std.mem.eql(u8, a[i].path, b[i].path)) return false; }
        return true;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct SharedFormsEntry { path: []const u8 = "", forms: U32Vec = U32Vec{}, ~init() { _.forms.~init(); } }
pub struct SharedFormsMap {
    ptr: ([*]SharedFormsEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn addForm(*_, path: []const u8, form: u32, shared_set: *U32Vec, found_out: *U32Vec) {
        let idx_opt: usize? = null;
        let i: usize = 0; while (i < _.len_val) : (i += 1) { if (std.mem.eql(u8, unsafe { _.ptr.?[i].path }, path)) { idx_opt = i; break; } }
        if (idx_opt == null) {
            if (_.len_val == _.cap_val) {
                const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
                unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(SharedFormsEntry, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
            }
            unsafe { _.ptr.?[_.len_val] = SharedFormsEntry{ path: path, forms: U32Vec{} }; }
            idx_opt = _.len_val; _.len_val += 1;
        }
        const idx = idx_opt.?;
        if (unsafe { _.ptr.?[idx].forms.contains(form) }) return;
        unsafe { _.ptr.?[idx].forms.push(form); }
        if (unsafe { _.ptr.?[idx].forms.len_val > 1 }) {
            for (f of unsafe { _.ptr.?[idx].forms.slice() }) { if (shared_set.insertUnique(f)) found_out.push(f); }
        }
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct StoredMockUpdate { file: u32 = 0, stored: StoredByMocks = StoredByMocks{ Nothing: {} } }
pub struct StoredMockUpdateVec {
    ptr: ([*]StoredMockUpdate!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const StoredMockUpdate { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]StoredMockUpdate = undefined; return e[0..0]; }
    fn push(*_, item: StoredMockUpdate) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(StoredMockUpdate, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = item; } _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct ImporterToFold { index: u32 = 0, constants: ImportedConstVec = ImportedConstVec{}, sources: U32Vec = U32Vec{}, ~init() { _.constants.~init(); _.sources.~init(); } }
pub struct ImporterToFoldVec {
    ptr: ([*]ImporterToFold!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn push(*_, move item: ImporterToFold) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe { const m = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM") else std.heap.c_allocator.alloc(ImporterToFold, nc) catch @panic("OOM"); _.ptr = m.ptr; _.cap_val = m.len; }
        }
        unsafe { _.ptr.?[_.len_val] = move item; } _.len_val += 1;
    }
    ~init() {
        let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr.?[i].~init(); } }
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ParsedFileView {
    ctx: *!? = null,
    module_format: ModuleFormat = .Esm,
    has_errors: bool = false,
    import_sites: []const ImportSite = [],
    resolutions: []const SiteResolution = [],
    code_targets: []const CodeTarget = [],
    imported_names: []const ImportedName = [],
    body_stmts: []const StmtId = [],
    own_export_names: []const Atom = [],
    binding_kind_fn: *const fn (*!?, SymbolId) BindingKind,
    is_stable_binding_fn: *const fn (*!?, SymbolId) bool,
    symbol_decls_fn: *const fn (*!?, SymbolId) []const Decl,
    declared_symbol_fn: *const fn (*!?, Decl) SymbolId,
    import_spec_fn: *const fn (*!?, ImportSpecId) ImportSpecInfo,
    import_phase_fn: *const fn (*!?, ImportId) ImportPhase,
    export_spec_fn: *const fn (*!?, ExportSpecId) ExportSpecInfo,
    export_stmt_fn: *const fn (*!?, ExportId) ExportStmtInfo,
    exported_binding_fn: *const fn (*!?, ExportSpecId) Binding,
    exports_value_fn: *const fn (*!?, StmtId) bool,
    stmt_kind_fn: *const fn (*!?, StmtId) StmtKind,
    binding_initializer_fn: *const fn (*!?, SymbolId) BindingInitializer,
    lookup_export_fn: *const fn (*!?, Atom) SymbolId?,
    expr_flags_fn: *const fn (*!?, ExprId) u32,
    folded_constant_fn: *const fn (*!?, ExprId) FoldedValue,

    fn importSiteIndex(site: ImportSiteKind): usize? {
        let i: usize = 0;
        while (i < _.import_sites.len) : (i += 1) { if (_.import_sites[i].kind.eql(site)) return i; }
        return null;
    }
}

pub struct WalkedFile {
    parsed: ParsedFileView? = null,
    target: CodeTarget = CodeTarget{},
    targets: []const u32 = [],
    imported_constants: ImportedConstVec = ImportedConstVec{},
    foldings_with_constants: u32 = 0,
    stored_by_mocks: StoredByMocks = StoredByMocks{ Nothing: {} },
    fn codeTargets(): []const CodeTarget {
        if (p := _.parsed) return p.code_targets;
        let e: [0]CodeTarget = undefined; return e[0..0];
    }
    ~init() { _.imported_constants.~init(); }
}

pub struct NamesLookedUp {
    parsed_since: U32Vec = U32Vec{}, mocking_since: U32Vec = U32Vec{},
    with_shared_types_since: U32Vec = U32Vec{}, readers: PairU32Vec = PairU32Vec{},
    reader_count_without_repeats: usize = 0, holders: FileHoldersMap = FileHoldersMap{},
    stars: StarsVec = StarsVec{}, ever_parsed: U32Vec = U32Vec{},
    has_new_files: bool = false, replacements: ReplacementMap = ReplacementMap{},
    file_count_of_replacements: usize = 0, mocked: U32Vec = U32Vec{},
    mocked_variables: PairU32Vec = PairU32Vec{}, mocks_any_file: bool = false,
    forms_of_shared_types: SharedFormsMap = SharedFormsMap{}, forms_that_share_a_module: U32Vec = U32Vec{},

    fn mocksAnyFile(): bool { return _.mocks_any_file; }
    fn noteParsedFile(*_, file: u32, parsed: ParsedFileView) {
        _.parsed_since.push(file);
        if (_.ever_parsed.insertUnique(file)) _.has_new_files = true;
        for (site of parsed.import_sites) { switch (site.kind) { .MockModule => { _.mocking_since.push(file); break; }, else => {} } }
        for (t of parsed.code_targets) { if (t.shared_type != null) { _.with_shared_types_since.push(file); break; } }
    }
    fn dropRepeatedReaders(*_) {
        if (_.reader_count_without_repeats == 0) { _.reader_count_without_repeats = _.readers.len_val; }
        else if (_.readers.len_val > 2 * _.reader_count_without_repeats) { _.readers.sortAndDedup(); _.reader_count_without_repeats = _.readers.len_val; }
    }
    ~init() {
        _.parsed_since.~init(); _.mocking_since.~init(); _.with_shared_types_since.~init();
        _.readers.~init(); _.holders.~init(); _.stars.~init(); _.ever_parsed.~init();
        _.replacements.~init(); _.mocked.~init(); _.mocked_variables.~init();
        _.forms_of_shared_types.~init(); _.forms_that_share_a_module.~init();
    }
}

pub struct Exports {
    files: []const WalkedFile, replacements: *const ReplacementMap!,
    mocked: *const U32Vec!, mocked_variables: *const PairU32Vec!,
    mocks_any_file: bool = false, forms_that_share_a_module: *const U32Vec!,
    resolved: ResolvedMap = ResolvedMap{}, stars: *StarsVec!,
    files_with_stars_in_progress: U32Vec = U32Vec{}, first_targets_of_sites: FirstTargets = FirstTargets{},
    files_read: U32Vec = U32Vec{},

    static fn create(files: []const WalkedFile, looked_up: *const NamesLookedUp!, stars: *StarsVec!): Exports {
        return Exports{
            files: files, replacements: unsafe { &looked_up.replacements }, mocked: unsafe { &looked_up.mocked },
            mocked_variables: unsafe { &looked_up.mocked_variables }, mocks_any_file: unsafe { looked_up.mocks_any_file },
            forms_that_share_a_module: unsafe { &looked_up.forms_that_share_a_module }, stars: stars,
        };
    }

    fn reuseSpare(*_, move spare: SpareTables) {
        _.resolved.~init(); _.first_targets_of_sites.~init(); _.files_read.~init();
        _.resolved = move spare.resolved;
        _.first_targets_of_sites = move spare.first_targets_of_sites;
        _.files_read = move spare.files_read;
    }

    fn takeSpareTables(*_): SpareTables {
        let spare = SpareTables{
            resolved: move _.resolved, first_targets_of_sites: move _.first_targets_of_sites, files_read: move _.files_read,
        };
        spare.clear();
        _.resolved = ResolvedMap{}; _.first_targets_of_sites = FirstTargets{}; _.files_read = U32Vec{};
        return move spare;
    }

    fn targetOfSite(*_, file: u32, site: ImportSiteKind): TargetResult {
        const walked = _.files[file];
        if (walked.parsed == null) return TargetResult{ Err: Export{ Unknown: {} } };
        const parsed = walked.parsed.?;
        const site_opt = parsed.importSiteIndex(site);
        if (site_opt == null) return TargetResult{ Err: Export{ Unknown: {} } };
        const site_idx = site_opt.?;
        if (parsed.resolutions[site_idx].kind != .ConstantFile) return TargetResult{ Err: Export{ Unknown: {} } };
        let start: u32 = 0;
        if (s := _.first_targets_of_sites.findStart(file)) {
            start = s;
        } else {
            start = @as(u32, @intCast(_.first_targets_of_sites.of_sites.len_val));
            let acc: u32 = 0;
            for (res of parsed.resolutions) {
                _.first_targets_of_sites.of_sites.push(acc);
                acc += res.file_count;
            }
            _.first_targets_of_sites.start_of_file.push(PairU32{ first: file, second: start });
        }
        const place = _.first_targets_of_sites.of_sites.slice()[start + site_idx];
        const target = walked.targets[place];
        if (target == NOT_LOADED) return TargetResult{ Err: Export{ NotLoaded: {} } };
        if (req := parsed.code_targets[place].required) {
            if (rep := unsafe { _.replacements.get(req) }) return TargetResult{ Ok: rep };
        }
        return TargetResult{ Ok: target };
    }

    fn resolveInTarget(*_, file: u32, site: ImportSiteKind, name: Atom): Export {
        return switch (_.targetOfSite(file, site)) { .Ok target => _.resolve(target, name), .Err unresolved => unresolved };
    }
    fn namespaceOfTarget(*_, file: u32, site: ImportSiteKind): Export {
        return switch (_.targetOfSite(file, site)) { .Ok target => Export{ Namespace: target }, .Err unresolved => unresolved };
    }

    fn resolveVariable(*_, file: u32, symbol: SymbolId): Export {
        if (_.files[file].parsed == null) return Export{ Unknown: {} };
        const parsed = _.files[file].parsed.?;
        const bkind = parsed.binding_kind_fn(parsed.ctx, symbol);
        if (bkind == .Import) {
            for (d of parsed.symbol_decls_fn(parsed.ctx, symbol)) {
                if (isTypeDeclaration(d)) continue;
                return switch (d) {
                    .ImportSpec spec => {
                        const info = parsed.import_spec_fn(parsed.ctx, spec);
                        if (info.type_only) return Export{ Unknown: {} };
                        return _.resolveInTarget(file, ImportSiteKind{ Import: info.import_id }, info.imported);
                    },
                    .ImportDefault imp => _.resolveInTarget(file, ImportSiteKind{ Import: imp }, ATOM_DEFAULT),
                    .ImportNamespace imp => if (parsed.import_phase_fn(parsed.ctx, imp) == .Evaluation)
                        _.namespaceOfTarget(file, ImportSiteKind{ Import: imp })
                    else Export{ Unknown: {} },
                    else => Export{ Unknown: {} },
                };
            }
            return Export{ Unknown: {} };
        }
        const is_const = bkind == .Const && parsed.is_stable_binding_fn(parsed.ctx, symbol);
        let val: Constant? = null;
        if (is_const) {
            switch (parsed.binding_initializer_fn(parsed.ctx, symbol)) {
                .Expression expr_id => { val = valueOf(parsed, expr_id); },
                .None => {},
            }
        }
        return Export{ Variable: ExportVar{ file: file, symbol: symbol, value: val } };
    }

    fn resolveOwn(*_, file: u32, export_sym: SymbolId): Export {
        if (_.files[file].parsed == null) return Export{ Unknown: {} };
        const parsed = _.files[file].parsed.?;
        let found_decl: Decl? = null;
        for (d of parsed.symbol_decls_fn(parsed.ctx, export_sym)) {
            if (isTypeDeclaration(d)) continue;
            if (found_decl != null) return Export{ Unknown: {} };
            found_decl = d;
        }
        if (found_decl == null) return Export{ Unknown: {} };
        const decl = found_decl.?;
        return switch (decl) {
            .Var, .Fn, .Class => _.resolveVariable(file, parsed.declared_symbol_fn(parsed.ctx, decl)),
            .ExportSpec spec => {
                const item = parsed.export_spec_fn(parsed.ctx, spec);
                const stmt = parsed.export_stmt_fn(parsed.ctx, item.export_id);
                if (item.type_only || stmt.type_only) return Export{ Unknown: {} };
                if (stmt.has_module_specifier) return _.resolveInTarget(file, ImportSiteKind{ ExportFrom: item.export_id }, item.local);
                return switch (parsed.exported_binding_fn(parsed.ctx, spec)) {
                    .Symbol local => _.resolveVariable(file, local),
                    else => Export{ Unknown: {} },
                };
            },
            .ExportStarAs stmt_id => _.namespaceOfTarget(file, ImportSiteKind{ ExportStar: stmt_id }),
            .ExportExpr stmt_id => switch (parsed.stmt_kind_fn(parsed.ctx, stmt_id)) {
                .ExportDefault expr_id => if (parsed.exports_value_fn(parsed.ctx, stmt_id))
                    Export{ Variable: ExportVar{ file: file, symbol: export_sym, value: valueOf(parsed, expr_id) } }
                else Export{ Unknown: {} },
                else => Export{ Unknown: {} },
            },
            else => Export{ Unknown: {} },
        };
    }

    fn starsOfFileWithKnownNames(*_, file: u32): (*const Stars!)? {
        if (_.files[file].parsed == null) return null;
        const parsed = _.files[file].parsed.?;
        if (parsed.module_format != .Esm || parsed.has_errors) return null;
        if (st := _.starsOf(file)) { if (unsafe { st.seesEveryName() }) return st; }
        return null;
    }

    fn namesFoundIn(*_, start_file: u32): U32Vec? {
        let file = start_file;
        let names = U32Vec{};
        while (true) {
            const st_opt = _.starsOfFileWithKnownNames(file);
            if (st_opt == null || _.files[file].parsed == null) return null;
            const st = st_opt.?;
            const parsed = _.files[file].parsed.?;
            for (nm of parsed.own_export_names) names.push(nm);
            const stmts = unsafe { st.statements.slice() };
            if (stmts.len != 1) {
                for (entry of unsafe { st.first_with_name.slice() }) names.push(entry.first);
                return move names;
            }
            switch (_.targetOfSite(file, ImportSiteKind{ ExportStar: stmts[0].stmt })) {
                .Ok next_file => { file = next_file; },
                .Err => return null,
            }
        }
    }

    fn starsOf(*_, file: u32): (*const Stars!)? {
        if (unsafe { _.stars.ptr.?[file].computed }) return unsafe { &_.stars.ptr.?[file] };
        if (_.files_with_stars_in_progress.contains(file)) return null;
        if (_.files[file].parsed == null) return unsafe { &_.stars.ptr.?[file] };
        const parsed = _.files[file].parsed.?;
        _.files_with_stars_in_progress.push(file);
        let stmts = U32Vec{};
        for (stmt_id of parsed.body_stmts) {
            switch (parsed.stmt_kind_fn(parsed.ctx, stmt_id)) {
                .ExportStar info => { if (!info.has_alias && !info.type_only) stmts.push(stmt_id); },
                else => {},
            }
        }
        let built = Stars{ computed: true };
        const stmt_slice = stmts.slice();
        let idx: u32 = 0;
        for (stmt_id of stmt_slice) {
            const target_res = _.targetOfSite(file, ImportSiteKind{ ExportStar: stmt_id });
            if (stmt_slice.len == 1) {
                let known = false;
                switch (target_res) { .Ok t => { known = _.starsOfFileWithKnownNames(t) != null; }, .Err => {} }
                built.statements.push(StarStmt{ stmt: stmt_id, has_any_name: !known });
                break;
            }
            let names_opt: U32Vec? = null;
            switch (target_res) { .Ok t => { names_opt = _.namesFoundIn(t); }, .Err => {} }
            built.statements.push(StarStmt{ stmt: stmt_id, has_any_name: names_opt == null });
            if (names := names_opt) { for (nm of names.slice()) built.recordNameIndex(nm, idx); }
            idx += 1;
        }
        if (_.files_with_stars_in_progress.len_val > 0) _.files_with_stars_in_progress.len_val -= 1;
        unsafe { _.stars.ptr.?[file].~init(); _.stars.ptr.?[file] = move built; return &_.stars.ptr.?[file]; }
    }

    fn resolveThroughStars(*_, file: u32, name: Atom): Export {
        if (_.files[file].parsed == null) return Export{ Unknown: {} };
        const st_opt = _.starsOf(file);
        if (st_opt == null) return Export{ Unknown: {} };
        const st = st_opt.?;
        const first_opt = unsafe { st.findFirstWithName(name) };
        const stmts = unsafe { st.statements.slice() };
        let found = Export{ Missing: {} };
        let idx: u32 = 0;
        for (item of stmts) {
            let has_name = false;
            if (first := first_opt) { has_name = idx == first / 2 || (first % 2 == 1 && idx > first / 2); }
            if (!item.has_any_name && !has_name && stmts.len != 1) { idx += 1; continue; }
            const passed = _.resolveInTarget(file, ImportSiteKind{ ExportStar: item.stmt }, name);
            switch (passed) {
                .Missing => {},
                .Unknown, .NotLoaded, .Ambiguous => return passed,
                else => {
                    switch (found) {
                        .Missing => { found = passed; },
                        else => { if (!found.isSameBinding(passed)) return Export{ Ambiguous: {} }; },
                    }
                },
            }
            idx += 1;
        }
        return found;
    }

    fn resolve(*_, file: u32, name: Atom): Export {
        if (idx := _.resolved.findIndex(file, name)) {
            if (unsafe { _.resolved.ptr.?[idx].has_export }) return unsafe { _.resolved.ptr.?[idx].export_val };
            return Export{ Unknown: {} };
        }
        _.resolved.insert(file, name, false, Export{ Unknown: {} });
        const exp = _.resolveAnew(file, name);
        _.resolved.insert(file, name, true, exp);
        return exp;
    }

    fn resolveAnew(*_, file: u32, name: Atom): Export {
        if (_.files[file].parsed == null) return Export{ Unknown: {} };
        const parsed = _.files[file].parsed.?;
        if (parsed.module_format != .Esm || parsed.has_errors) return Export{ Unknown: {} };
        if (exp_sym := parsed.lookup_export_fn(parsed.ctx, name)) return _.resolveOwn(file, exp_sym);
        if (name == ATOM_DEFAULT) return Export{ Missing: {} };
        return _.resolveThroughStars(file, name);
    }

    fn isMocked(file: u32, symbol: SymbolId): bool {
        return _.mocks_any_file || unsafe { _.mocked.contains(file) } || unsafe { _.mocked_variables.contains(file, symbol) };
    }

    fn findVariablesExportedAgain(*_, file: u32): PairU32Vec? {
        if (p := _.files[file].parsed) { if (p.module_format != .Esm) return PairU32Vec{}; } else return PairU32Vec{};
        let names_opt = _.namesFoundIn(file);
        if (names_opt == null) return null;
        const names = names_opt.?;
        names_opt = null;
        let out = PairU32Vec{};
        for (nm of names.slice()) {
            switch (_.resolve(file, nm)) {
                .Variable v => { if (v.file != file) out.push(PairU32{ first: v.file, second: v.symbol }); },
                else => {},
            }
        }
        return move out;
    }

    fn findConstant(*_, file: u32, name: ImportedName): ImportedConstant? {
        const site = ImportSiteKind{ Import: name.import_id };
        const holder = if (name.export_name != ATOM_NONE) _.resolveInTarget(file, site, name.export_name) else _.namespaceOfTarget(file, site);
        const read = if (name.member != ATOM_NONE) switch (holder) {
            .Namespace ns => _.resolve(ns, name.member),
            .NotLoaded => Export{ NotLoaded: {} },
            else => return null,
        } else holder;
        switch (read) {
            .Variable v => {
                _.files_read.push(v.file);
                if (_.isMocked(v.file, v.symbol) || unsafe { _.forms_that_share_a_module.contains(v.file) }) return null;
                if (c := v.value) return ImportedConstant{ name: name, value: c };
                return null;
            },
            .NotLoaded => {
                for (known of _.files[file].imported_constants.slice()) { if (known.name.eql(name)) return known; }
                return null;
            },
            else => return null,
        }
    }

    fn findSources(*_, file: u32, constants: []const ImportedConstant): U32Vec {
        for (c of constants) { * = _.findConstant(file, c.name); }
        let sources = U32Vec{};
        let i: usize = 0;
        while (i < _.resolved.len_val) : (i += 1) sources.push(unsafe { _.resolved.ptr.?[i].file });
        sources.sortAndDedup();
        return move sources;
    }

    ~init() { _.resolved.~init(); _.files_with_stars_in_progress.~init(); _.first_targets_of_sites.~init(); _.files_read.~init(); }
}

pub fn isTypeDeclaration(decl: Decl): bool { return switch (decl) { .Interface, .Alias => true, else => false }; }

pub fn valueOf(parsed: ParsedFileView, expr_id: ExprId): Constant? {
    if ((parsed.expr_flags_fn(parsed.ctx, expr_id) & EXPR_FLAG_RESOLVED_AT_RUNTIME) != 0) return null;
    return switch (parsed.folded_constant_fn(parsed.ctx, expr_id)) {
        .Constant c => c, .ConstantOutsideDeadZone c => c, .Unknown => null,
    };
}

pub fn isSameValue(a: Constant, b: Constant): bool {
    return switch (a) {
        .Number x => switch (b) { .Number y => @as(u64, @bitCast(x)) == @as(u64, @bitCast(y)), else => false },
        .Bool x => switch (b) { .Bool y => x == y, else => false },
        .String x => switch (b) { .String y => x == y, else => false },
        .Null => switch (b) { .Null => true, else => false },
        .Undefined => switch (b) { .Undefined => true, else => false },
    };
}

pub fn areSame(a: []const ImportedConstant, b: []const ImportedConstant): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (!a[i].name.eql(b[i].name) || !isSameValue(a[i].value, b[i].value)) return false; }
    return true;
}

pub fn importedNamesOf(file: WalkedFile): []const ImportedName {
    if (p := file.parsed) { if (p.module_format == .Esm) return p.imported_names; }
    let e: [0]ImportedName = undefined; return e[0..0];
}

pub fn mocksUnknownPath(file: WalkedFile): bool {
    if (file.parsed == null) return false;
    const p = file.parsed.?;
    let i: usize = 0;
    while (i < p.import_sites.len && i < p.resolutions.len) : (i += 1) {
        switch (p.import_sites[i].kind) {
            .MockModule => { if (p.resolutions[i].kind == .Computed) return true; },
            else => {},
        }
    }
    return false;
}

pub fn findMockedFiles(exports: *Exports, files: []const u32): U32Vec {
    let mocked = U32Vec{};
    for (file of files) {
        if (p := exports.files[file].parsed) {
            for (site of p.import_sites) {
                switch (site.kind) {
                    .MockModule => {
                        switch (exports.targetOfSite(file, site.kind)) { .Ok target => mocked.push(target), .Err => {} }
                    },
                    else => {},
                }
            }
        }
    }
    return move mocked;
}

pub fn findFormsOfMockedFiles(files: []const WalkedFile, mocked_before: []const u32, mocked: []const u32, parsed: []const u32): U32Vec {
    let forms = U32Vec{};
    if (mocked.len > 0) {
        let i: u32 = 0;
        while (i < files.len) : (i += 1) {
            if (!files[i].target.has_loader_attribute) continue;
            const form_path = files[i].target.key.path;
            for (m of mocked) { if (std.mem.eql(u8, files[m].target.key.path, form_path)) { forms.push(i); break; } }
        }
    }
    if (mocked_before.len > 0) {
        for (form of parsed) {
            if (!files[form].target.has_loader_attribute) continue;
            const form_path = files[form].target.key.path;
            for (m of mocked_before) { if (std.mem.eql(u8, files[m].target.key.path, form_path)) { forms.push(form); break; } }
        }
    }
    return move forms;
}

pub fn findFormsThatShareAModule(files: []const WalkedFile, looked_up: *NamesLookedUp, parsed: []const u32): U32Vec {
    let found = U32Vec{};
    for (importer_idx of parsed) {
        const importer = files[importer_idx];
        const ctargets = importer.codeTargets();
        let i: usize = 0;
        while (i < ctargets.len && i < importer.targets.len) : (i += 1) {
            const form = importer.targets[i];
            if (ctargets[i].shared_type == null || form == NOT_LOADED) continue;
            looked_up.forms_of_shared_types.addForm(ctargets[i].key.path, form, *looked_up.forms_that_share_a_module, *found);
        }
    }
    return move found;
}

pub struct WalkState {
    files: []WalkedFile = [], names_looked_up: NamesLookedUp = NamesLookedUp{},
    track_value_sources: bool = false, value_sources: PairU32Vec = PairU32Vec{},
    ~init() { _.names_looked_up.~init(); _.value_sources.~init(); }
}

pub struct CodeLoadContext {
    ctx: *!? = null, mocks_any_file: bool = false,
    find_replacements_fn: *const fn (*!?, *WalkState) ReplacementMap,
    fold_parsed_file_again_fn: *const fn (*!?, *WalkState, u32),
    alloc_symbols_fn: *const fn (*!?, []const SymbolId) []const SymbolId,
}

pub fn findFilesStoredByMocks(
    context: CodeLoadContext, files: []const WalkedFile, mocks_every_file: bool, mocked: []const u32, vars_in: *PairU32Vec,
): StoredMockUpdateVec {
    let whole = U32Vec{};
    if (mocks_every_file) {
        let i: u32 = 0;
        while (i < files.len) : (i += 1) { if (!files[i].stored_by_mocks.isEveryExport()) whole.push(i); }
    } else {
        for (m of mocked) { if (!files[m].stored_by_mocks.isEveryExport()) whole.push(m); }
    }
    let found = StoredMockUpdateVec{};
    for (f of whole.slice()) found.push(StoredMockUpdate{ file: f, stored: StoredByMocks{ EveryExport: {} } });
    vars_in.sortAndDedup();
    let filtered = PairU32Vec{};
    for (pair of vars_in.slice()) {
        if (!files[pair.first].stored_by_mocks.isEveryExport() && !whole.contains(pair.first)) filtered.push(pair);
    }
    const fslice = filtered.slice();
    let start: usize = 0;
    while (start < fslice.len) {
        const file = fslice[start].first;
        let end = start + 1;
        while (end < fslice.len && fslice[end].first == file) end += 1;
        let all = U32Vec{};
        switch (files[file].stored_by_mocks) { .Variables known => { for (k of known) all.push(k); }, else => {} }
        let k = start;
        while (k < end) : (k += 1) all.push(fslice[k].second);
        all.sortAndDedup();
        found.push(StoredMockUpdate{ file: file, stored: StoredByMocks{ Variables: context.alloc_symbols_fn(context.ctx, all.slice()) } });
        start = end;
    }
    return move found;
}

pub fn foldFilesThatImportConstantsAgain(context: CodeLoadContext, state: *WalkState): bool {
    state.names_looked_up.mocks_any_file = state.names_looked_up.mocks_any_file || context.mocks_any_file;
    let parsed = move state.names_looked_up.parsed_since;
    state.names_looked_up.parsed_since = U32Vec{};
    const mocking = move state.names_looked_up.mocking_since;
    state.names_looked_up.mocking_since = U32Vec{};
    const with_shared = move state.names_looked_up.with_shared_types_since;
    state.names_looked_up.with_shared_types_since = U32Vec{};
    const parsed_count = parsed.len_val;
    const shared_forms = findFormsThatShareAModule(state.files, *state.names_looked_up, with_shared.slice());
    for (f of shared_forms.slice()) parsed.push(f);
    let asks_every_file = false;
    if (state.names_looked_up.file_count_of_replacements != state.files.len) {
        let reps = context.find_replacements_fn(context.ctx, state);
        asks_every_file = !reps.eql(state.names_looked_up.replacements);
        state.names_looked_up.replacements.~init();
        state.names_looked_up.replacements = move reps;
        state.names_looked_up.file_count_of_replacements = state.files.len;
    }
    const had_new_files = state.names_looked_up.has_new_files;
    state.names_looked_up.has_new_files = false;
    if (had_new_files || asks_every_file || state.names_looked_up.stars.len_val != state.files.len) {
        state.names_looked_up.stars.resetToLen(state.files.len);
    }
    let may_mock = U32Vec{};
    for (m of mocking.slice()) may_mock.push(m);
    for (p of parsed.slice()[parsed_count..]) may_mock.push(p);
    let exports_mock = Exports.create(state.files, unsafe { &state.names_looked_up }, unsafe { &state.names_looked_up.stars });
    const mocked_now = findMockedFiles(*exports_mock, may_mock.slice());
    const mocked_forms = findFormsOfMockedFiles(state.files, state.names_looked_up.mocked.slice(), mocked_now.slice(), parsed.slice());
    let newly_mocked = U32Vec{};
    for (m of mocked_now.slice()) { if (state.names_looked_up.mocked.insertUnique(m)) newly_mocked.push(m); }
    for (m of mocked_forms.slice()) { if (state.names_looked_up.mocked.insertUnique(m)) newly_mocked.push(m); }
    for (m of newly_mocked.slice()) parsed.push(m);
    let all_mocked = state.names_looked_up.mocked.clone();
    all_mocked.sortAndDedup();
    let sees_every_name = true;
    let newly_mocked_vars = PairU32Vec{};
    for (mfile of all_mocked.slice()) {
        if (reexported := exports_mock.findVariablesExportedAgain(mfile)) {
            for (pair of reexported.slice()) {
                if (state.names_looked_up.mocked_variables.insertUnique(pair.first, pair.second)) {
                    parsed.push(pair.first);
                    newly_mocked_vars.push(pair);
                }
            }
        } else sees_every_name = false;
    }
    let has_unknown_mock = false;
    for (f of may_mock.slice()) { if (mocksUnknownPath(state.files[f])) { has_unknown_mock = true; break; } }
    let mocks_every_from_now = false;
    if (!state.names_looked_up.mocks_any_file && (!sees_every_name || has_unknown_mock)) {
        state.names_looked_up.mocks_any_file = true; asks_every_file = true; mocks_every_from_now = true;
    }
    const stored_by_mocks = findFilesStoredByMocks(context, state.files, mocks_every_from_now, newly_mocked.slice(), *newly_mocked_vars);
    let is_parsed = U32Vec{};
    let idx: usize = 0;
    while (idx < state.files.len) : (idx += 1) is_parsed.push(if (asks_every_file) 1 else 0);
    for (f of parsed.slice()) unsafe { is_parsed.ptr.?[f] = 1; }
    let asked = U32Vec{};
    if (asks_every_file) {
        let i: u32 = 0;
        while (i < state.files.len) : (i += 1) asked.push(i);
    } else {
        for (pair of state.names_looked_up.readers.slice()) { if (is_parsed.slice()[pair.first] != 0) asked.push(pair.second); }
        for (f of parsed.slice()) asked.push(f);
    }
    asked.sortAndDedup();
    let exports_work = Exports.create(state.files, unsafe { &state.names_looked_up }, unsafe { &state.names_looked_up.stars });
    let importers = ImporterToFoldVec{};
    for (file_idx of asked.slice()) {
        const file = state.files[file_idx];
        const names = if (file.foldings_with_constants < MOST_FOLDINGS_OF_ONE_FILE) importedNamesOf(file) else importedNamesOf(WalkedFile{});
        const known = if (is_parsed.slice()[file_idx] != 0) null else state.names_looked_up.holders.find(file_idx);
        const prev_consts = file.imported_constants.slice();
        let prev_cursor: usize = 0;
        let found = ImportedConstVec{};
        let holders_of_names = U32Vec{};
        let place: usize = 0;
        for (nm of names) {
            let const_before: ImportedConstant? = null;
            if (prev_cursor < prev_consts.len && prev_consts[prev_cursor].name.eql(nm)) {
                const_before = prev_consts[prev_cursor];
                prev_cursor += 1;
            }
            let known_holder: u32? = null;
            if (k := known) { if (place < k.len) known_holder = k[place]; }
            if (h := known_holder) {
                if (h != NO_HOLDER && is_parsed.slice()[h] == 0) {
                    holders_of_names.push(h);
                    if (cb := const_before) found.push(cb);
                    place += 1;
                    continue;
                }
            }
            const read_before = exports_work.files_read.len_val;
            if (fc := exports_work.findConstant(file_idx, nm)) found.push(fc);
            const read_holder = if (read_before < exports_work.files_read.len_val) exports_work.files_read.slice()[read_before] else NO_HOLDER;
            holders_of_names.push(read_holder);
            place += 1;
        }
        exports_work.files_read.sortAndDedup();
        for (r of exports_work.files_read.slice()) state.names_looked_up.readers.push(PairU32{ first: r, second: file_idx });
        exports_work.files_read.clear();
        let holders_changed = true;
        if (k := known) { holders_changed = !holders_of_names.eqlSlice(k); }
        if (holders_changed) state.names_looked_up.holders.upsert(file_idx, move holders_of_names);
        if (!areSame(found.slice(), prev_consts)) {
            let srcs = U32Vec{};
            if (state.track_value_sources) {
                let src_exp = Exports.create(state.files, unsafe { &state.names_looked_up }, unsafe { &state.names_looked_up.stars });
                srcs = src_exp.findSources(file_idx, found.slice());
            }
            importers.push(ImporterToFold{ index: file_idx, constants: move found, sources: move srcs });
        }
    }
    state.names_looked_up.dropRepeatedReaders();
    let folded_again = U32Vec{};
    let ii: usize = 0;
    while (ii < importers.len_val) : (ii += 1) {
        const imp_idx = unsafe { importers.ptr.?[ii].index };
        state.files[imp_idx].imported_constants.~init();
        state.files[imp_idx].imported_constants = unsafe { move importers.ptr.?[ii].constants };
        unsafe { importers.ptr.?[ii].constants = ImportedConstVec{}; }
        state.files[imp_idx].foldings_with_constants += 1;
        folded_again.push(imp_idx);
        if (state.track_value_sources) {
            for (s of unsafe { importers.ptr.?[ii].sources.slice() }) state.value_sources.push(PairU32{ first: imp_idx, second: s });
        }
    }
    for (upd of stored_by_mocks.slice()) {
        state.files[upd.file].stored_by_mocks = upd.stored;
        if (state.files[upd.file].parsed != null) folded_again.push(upd.file);
    }
    folded_again.sortAndDedup();
    for (f of folded_again.slice()) context.fold_parsed_file_again_fn(context.ctx, state, f);
    return folded_again.len_val > 0;
}
