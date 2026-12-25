// Source: bun-v1.5.0 src/sema/driver/declaration_imports.rs | Eco: standalone
//! What the specifiers of an emitted declaration file name, and how a build that writes the file elsewhere spells them.

pub type FileId = u32; pub type Sym = u32; pub type Atom = u32;
pub type StmtId = u32; pub type ExprId = u32; pub type TypeNodeId = u32;
pub type ImportDeclId = u32; pub type ExportDeclId = u32; pub type ModuleDeclId = u32;

pub const ATOM_NONE: Atom = 0; pub const ATOM_DEFAULT: Atom = 1;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF; pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const FLAG_EXPORT: u32 = 1 << 0;

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u8 = undefined; return e[0..0]; }
    fn sliceMut(*_): []u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u8 = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn last(): u8? { if (_.len_val == 0) return null; return unsafe { _.ptr.?[_.len_val - 1] }; }
    fn clear(*_) { _.len_val = 0; }

    fn ensureCap(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = std.heap.page_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (old := _.ptr) {
                if (_.len_val > 0) std.mem.copyForwards(u8, mem[0.._.len_val], old[0.._.len_val]);
                std.heap.page_allocator.free(old[0.._.cap_val]);
            }
            _.ptr = mem.ptr; _.cap_val = new_cap;
        }
    }
    fn push(*_, byte: u8) { _.ensureCap(_.len_val + 1); unsafe { _.ptr.?[_.len_val] = byte; } _.len_val += 1; }
    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.ensureCap(_.len_val + data.len);
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val.._.len_val + data.len], data); }
        _.len_val += data.len;
    }
    fn splice(*_, start: usize, end: usize, replacement: []const u8) {
        const s = if (start > _.len_val) _.len_val else start;
        const e = if (end > _.len_val) _.len_val else if (end < s) s else end;
        let next = ByteBuf{};
        next.ensureCap(s + replacement.len + (_.len_val - e));
        const cur = _.slice();
        next.appendSlice(cur[0..s]); next.appendSlice(replacement); next.appendSlice(cur[e.._.len_val]);
        _.~init();
        _.ptr = next.ptr; _.len_val = next.len_val; _.cap_val = next.cap_val;
        next.ptr = null; next.len_val = 0; next.cap_val = 0;
    }
    static fn fromSlice(data: []const u8): ByteBuf { let out = ByteBuf{}; out.appendSlice(data); return move out; }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
}

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]T = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    fn push(*_, item: T) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.page_allocator.alloc(T, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(T, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr; _.cap_val = new_cap;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr.?[_.len_val] }; }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; } }
}

pub enum Loader: u8 {
    Js, Jsx, Ts, Tsx, Json, Jsonc, Text, File, Binary, Md, Toml, Yaml, Wasm, Css, Html,

    static fn ofSpecifier(spec: []const u8): Loader? {
        if (bytesEndsWith(spec, ".js") || bytesEndsWith(spec, ".mjs") || bytesEndsWith(spec, ".cjs")) return .Js;
        if (bytesEndsWith(spec, ".ts") || bytesEndsWith(spec, ".mts") || bytesEndsWith(spec, ".cts")) return .Ts;
        if (bytesEndsWith(spec, ".jsx")) return .Jsx; if (bytesEndsWith(spec, ".tsx")) return .Tsx;
        if (bytesEndsWith(spec, ".json")) return .Json; if (bytesEndsWith(spec, ".jsonc")) return .Jsonc;
        if (bytesEndsWith(spec, ".txt")) return .Text; if (bytesEndsWith(spec, ".md")) return .Md;
        if (bytesEndsWith(spec, ".toml")) return .Toml; if (bytesEndsWith(spec, ".yaml") || bytesEndsWith(spec, ".yml")) return .Yaml;
        if (bytesEndsWith(spec, ".wasm")) return .Wasm; if (bytesEndsWith(spec, ".css")) return .Css;
        if (bytesEndsWith(spec, ".html")) return .Html;
        return null;
    }

    static fn fromTypeAttribute(attr: []const u8): Loader? {
        if (bytesEql(attr, "json")) return .Json; if (bytesEql(attr, "jsonc")) return .Jsonc;
        if (bytesEql(attr, "text")) return .Text; if (bytesEql(attr, "file")) return .File;
        if (bytesEql(attr, "toml")) return .Toml; if (bytesEql(attr, "yaml")) return .Yaml;
        if (bytesEql(attr, "wasm")) return .Wasm; if (bytesEql(attr, "css")) return .Css;
        if (bytesEql(attr, "html")) return .Html; if (bytesEql(attr, "md")) return .Md;
        if (bytesEql(attr, "js")) return .Js; if (bytesEql(attr, "ts")) return .Ts;
        if (bytesEql(attr, "binary")) return .Binary;
        return null;
    }

    fn isData(): bool { return _ == .Json || _ == .Jsonc || _ == .Toml || _ == .Yaml; }
    fn isJavascriptLike(): bool { return _ == .Js || _ == .Jsx || _ == .Ts || _ == .Tsx; }
    fn isIgnoredByReExportOf(spec: []const u8): bool { return _ == .Json && bytesEndsWith(spec, ".json"); }
}

pub enum ModuleFormat: u8 { Esm, CommonJs, Unknown }
pub enum Linkage: u8 { Bundled, External }
pub enum Untyped: u8 { Missing, Loaded, External, Unresolved }
pub enum ResolutionMode: u8 { None, Import, Require }
pub enum SpecifierKind: u8 {
    Import, SideEffect, ImportType, SourcePhase, Require,
    fn isSourcePhase(): bool { return _ == .SourcePhase; }
}
pub enum ImportKind: u8 { Value, Other, Reference }
enum Replacement: u8 { Nothing, EmptyExport }
pub enum ImportedDefault: u8 { None, Export, WholeModule }

pub struct Loc { start: i32 = -1 }
pub struct SourceRange { loc: Loc = Loc{}, len: i32 = 0 }
pub const RANGE_NONE: SourceRange = SourceRange{ loc: Loc{ start: -1 }, len: 0 };
pub struct Location { file: FileId = 0, start: i32 = -1, len: i32 = 0, line: u32 = 0, column: u32 = 0 }
pub struct AttrPair { key: []const u8 = "", value: []const u8 = "" }
pub struct HolderRange { start: u32 = 0, end: u32 = 0, replacement: Replacement = .Nothing }
pub struct UnresolvedTarget { why: Untyped = .Unresolved, location: Location? = null }

pub union(enum) Described { Json: Sym, Ambient: Sym, Globals: FileId, Copy: FileId }

pub struct DescribedTarget {
    source: ByteBuf = ByteBuf{},
    described: Described = Described{ Globals: 0 },
    ~init() { _.source.~init(); }
}

/// What a module specifier or a `/// <reference path>` of a declaration file names.
pub union(enum) Target {
    Source: ByteBuf, Described: DescribedTarget, Package: ByteBuf?, Unresolved: UnresolvedTarget, Optional: void,
    ~init() {
        switch (*_) {
            .Source *s => s.~init(), .Described *d => d.~init(),
            .Package *p => { if (*buf := p.*) buf.~init(); },
            .Unresolved => {}, .Optional => {},
        }
    }
}

/// What those who install the package lose if an Import leads nowhere.
pub union(enum) Lost {
    Types: void, Inherited: ByteBuf, Exports: void,
    fn tagId(): u8 { return switch (_) { .Types => 0, .Inherited => 1, .Exports => 2 }; }
    ~init() { switch (*_) { .Inherited *b => b.~init(), .Types => {}, .Exports => {} } }
}

/// A module specifier or a `/// <reference path>` of a declaration file.
pub struct Import {
    start: u32 = 0, end: u32 = 0, end_of_attributes: u32 = 0, kind: ImportKind = .Other,
    holder: HolderRange? = null, invalid_star: u32? = null, default_import: ImportedDefault = .None,
    lost: Lost = Lost{ Types: {} }, target: Target = Target{ Optional: {} },

    static fn added(start: usize, kind: ImportKind, move target: Target): Import {
        const s = @as(u32, @intCast(start));
        return Import{ start: s, end: s + 2, end_of_attributes: s + 2, kind: kind, target: move target };
    }
    fn sourceSlice(): ([]const u8)? {
        return switch (_.target) { .Source s => s.slice(), .Described d => d.source.slice(), else => null };
    }
    fn untyped(): UnresolvedTarget? {
        if (_.holder != null) return null;
        return switch (_.target) { .Unresolved u => u, else => null };
    }
    fn moveBy(*_, offset: u32) {
        _.start += offset; _.end += offset; _.end_of_attributes += offset;
        if (h := _.holder) _.holder = HolderRange{ start: h.start + offset, end: h.end + offset, replacement: h.replacement };
        if (star := _.invalid_star) _.invalid_star = star + offset;
    }
    ~init() { _.lost.~init(); _.target.~init(); }
}

pub struct ImportList {
    ptr: ([*]Import!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const Import { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Import = undefined; return e[0..0]; }
    fn sliceMut(*_): []Import { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]Import = undefined; return e[0..0]; }
    fn len(): usize { return _.len_val; }
    fn push(*_, move item: Import): usize {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = std.heap.page_allocator.alloc(Import, new_cap) catch @panic("OOM");
                if (old := _.ptr) {
                    if (_.len_val > 0) std.mem.copyForwards(Import, mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.page_allocator.free(old[0.._.cap_val]);
                }
                _.ptr = mem.ptr; _.cap_val = new_cap;
            }
        }
        const idx = _.len_val;
        unsafe { _.ptr.?[idx] = move item; }
        _.len_val += 1;
        return idx;
    }
    fn prepend(*_, move item: Import, shift: u32) {
        let next = ImportList{};
        * = next.push(move item);
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) { let cur = unsafe { _.ptr.?[i] }; cur.moveBy(shift); * = next.push(move cur); }
        if (old := _.ptr) unsafe { std.heap.page_allocator.free(old[0.._.cap_val]); }
        _.ptr = next.ptr; _.len_val = next.len_val; _.cap_val = next.cap_val;
        next.ptr = null; next.len_val = 0; next.cap_val = 0;
    }
    fn sortByStart(*_) {
        if (_.len_val <= 1) return;
        let i: usize = 1;
        while (i < _.len_val) : (i += 1) {
            let j = i;
            while (j > 0) : (j -= 1) {
                if (unsafe { _.ptr.?[j - 1].start > _.ptr.?[j].start }) {
                    unsafe { const tmp = _.ptr.?[j - 1]; _.ptr.?[j - 1] = _.ptr.?[j]; _.ptr.?[j] = tmp; }
                } else break;
            }
        }
    }
    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) unsafe { p[i].~init(); }
            unsafe { std.heap.page_allocator.free(p[0.._.cap_val]); }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct Declarations {
    text: ByteBuf = ByteBuf{}, imports: ImportList = ImportList{},
    has_export_assignment: bool = false, is_module: bool = false, declares_globals: bool = false,
    fn add(*_, line: []const u8) { if (last_b := _.text.last()) { if (last_b != '\n') _.text.push('\n'); } _.text.appendSlice(line); }
    fn addImport(*_, before: []const u8, source: []const u8, after: []const u8): usize {
        _.add(before);
        const added = Import.added(_.text.len(), .Other, Target{ Source: ByteBuf.fromSlice(source) });
        _.text.appendSlice("\"\""); _.text.appendSlice(after);
        return _.imports.push(move added);
    }
    fn addReference(*_, move target: Target) {
        const before = "/// <reference path="; const after = "\"\" />\n";
        let at: usize = 0;
        const cur = _.text.slice();
        if (bytesStartsWith(cur, "#!")) { if (nl := indexOfByte(cur, '\n')) at = nl + 1; }
        let inserted = ByteBuf{}; inserted.appendSlice(before); inserted.appendSlice(after);
        _.text.splice(at, at, inserted.slice());
        _.imports.prepend(Import.added(at + before.len, .Reference, move target), @as(u32, @intCast(before.len + after.len)));
    }
    ~init() { _.text.~init(); _.imports.~init(); }
}

pub union(enum) Written {
    Keep: void, Package: ByteBuf, File: ByteBuf, JsonFile: ByteBuf, Drop: void,
    fn keepsAttributes(kind: ImportKind, format: ModuleFormat): bool {
        if (kind == .Value && format == .CommonJs) return false;
        return switch (_) { .Keep => true, .Drop => true, .Package => true, .JsonFile => kind == .Value && format == .Esm, .File => false };
    }
    ~init() { switch (*_) { .Package *b => b.~init(), .File *b => b.~init(), .JsonFile *b => b.~init(), .Keep => {}, .Drop => {} } }
}

// ============================================================================
// Standalone HIR / Parser / Checker Interface
// ============================================================================

pub union(enum) ModuleName { Ident: Atom, String: Atom, Global: void }
pub struct ExportStarInfo { alias: Atom = ATOM_NONE, star_pos: u32 = 0, type_only: bool = false }
pub union(enum) ImportEqualsTarget { Require: Atom, Entity: []const Atom }
pub struct ImportEqualsInfo { target: ImportEqualsTarget = ImportEqualsTarget{ Require: ATOM_NONE } }
pub struct ImportStmtInfo {
    stmt: StmtId = STMT_NONE, type_only: bool = false, has_default: bool = false,
    has_namespace: bool = false, has_named_imports: bool = false, named_imported: []const Atom = [],
}
pub struct ExportNamedInfo { stmt: StmtId = STMT_NONE, type_only: bool = false, items_local: []const Atom = [] }
pub struct ClassStmtInfo { name: Atom = ATOM_NONE, extends_expr: ExprId = EXPR_NONE }
pub struct InterfaceStmtInfo { name: Atom = ATOM_NONE, extends_bases: []const Atom = [] }
pub struct DotExprInfo { obj: ExprId = EXPR_NONE, name: Atom = ATOM_NONE }
pub struct ObjectPropInfo { key: Atom = ATOM_NONE, value: Atom = ATOM_NONE }
pub struct ModuleDecl { stmt: StmtId = STMT_NONE, name: ModuleName = ModuleName{ Global: {} }, name_pos: u32 = 0, body: []const StmtId = [] }
pub struct SpecifierUse { pos: u32 = 0, spec: Atom = ATOM_NONE, kind: SpecifierKind = .Import, mode: ResolutionMode = .None }
pub struct CommentDirective { start: u32 = 0, end: u32 = 0 }
pub struct ReferenceDirective { kind: u8 = 0, value: Atom = ATOM_NONE, pos: u32 = 0 }
pub struct ImportAttrEntry { keyword_pos: u32 = 0, object_expr: ExprId = EXPR_NONE }

pub union(enum) StmtKind {
    Import: u32, ImportEquals: u32, ExportNamed: u32, ExportStar: ExportStarInfo,
    ExportDefault: ExprId, ExportAssign: ExprId, ExportAsNamespace: Atom, Module: ModuleDeclId,
    Var: Atom, Fn: Atom, Class: u32, Interface: u32, TypeAlias: Atom, Enum: Atom, Other: void,
}

pub struct Stmt { kind: StmtKind = StmtKind{ Other: {} }, start: u32 = 0, end: u32 = 0, flags: u32 = 0, declared_names: []const Atom = [] }
pub union(enum) ExprKind { Ident: Atom, Dot: DotExprInfo, Object: []const ObjectPropInfo, Other: void }
pub struct Expr { kind: ExprKind = ExprKind{ Other: {} }, start: u32 = 0, end: u32 = 0 }

pub struct Interner {
    entries: []const []const u8 = [],
    fn bytes(atom: Atom): []const u8 {
        if (atom == ATOM_NONE || @as(usize, atom) >= _.entries.len) return "";
        return _.entries[@as(usize, atom)];
    }
}

pub struct SummaryFile {
    body: []const StmtId = [], stmts: []const Stmt = [], exprs: []const Expr = [],
    imports: []const ImportStmtInfo = [], import_equals: []const ImportEqualsInfo = [],
    exports: []const ExportNamedInfo = [], classes: []const ClassStmtInfo = [],
    interfaces: []const InterfaceStmtInfo = [], modules: []const ModuleDecl = [],
    specifier_uses: []const SpecifierUse = [], references: []const ReferenceDirective = [],
    comment_directives: []const CommentDirective = [], import_attributes: []const ImportAttrEntry = [],
    has_module_syntax: bool = false, check_directive: bool? = null,
}

pub struct AmbientMatch { module_sym: Sym = 0, pattern: []const u8 = "" }
pub union(enum) DeclaredImport {
    File: FileId, Json: Sym, Ambient: AmbientMatch, Package: ByteBuf?, Unresolved: void,
    ~init() { switch (*_) { .Package *p => { if (*b := p.*) b.~init(); }, else => {} } }
}

pub struct NamedGlobalImport { file: FileId = 0, name: []const u8 = "" }
pub union(enum) NamedGlobal { Import: NamedGlobalImport, Reference: FileId }
pub struct RewrittenSpecifier { emitted: []const u8 = "", original: []const u8 = "" }
pub struct DescribedPart { file: FileId = 0, text: []const u8 = "" }

pub struct LinkageHook {
    ctx: *!? = null, call_fn: (*const fn(*!?, []const u8) Linkage?)? = null,
    fn query(spec: []const u8): Linkage? { if (f := _.call_fn) return f(_.ctx, spec); return null; }
}

pub struct WriteHook {
    ctx: *!? = null, call_fn: (*const fn(*!?, *const Import) Written)? = null,
    fn invoke(imp: *const Import): Written { if (f := _.call_fn) return f(_.ctx, imp); return Written{ Keep: {} }; }
}

pub struct Checker {
    atoms: Interner = Interner{}, parsed_cache: SummaryFile = SummaryFile{}, source_hir: SummaryFile = SummaryFile{},
    rewritten: []const RewrittenSpecifier = [], globals: []const NamedGlobal = [],
    parts: []const DescribedPart = [], file_texts: []const []const u8 = [], file_paths: []const []const u8 = [],

    fn fileText(file: FileId): ([]const u8)? { return if (@as(usize, file) < _.file_texts.len) _.file_texts[@as(usize, file)] else null; }
    fn filePath(file: FileId): []const u8 { return if (@as(usize, file) < _.file_paths.len) _.file_paths[@as(usize, file)] else ""; }
    fn sourcePath(file: FileId): []const u8 { return _.filePath(file); }
    fn isInstalled(file: FileId): bool { return containsBytes(_.filePath(file), "node_modules"); }
    fn isAugmentedMatch(module_sym: Sym): bool { * = module_sym; return false; }
    fn attributesOfPattern(module_sym: Sym): []const u8 { * = module_sym; return ""; }
    fn describeModule(*_, module_sym: Sym): ([]const DescribedPart)? { * = module_sym; return if (_.parts.len > 0) _.parts else null; }
    fn describeGlobals(*_, file: FileId): []const DescribedPart { * = file; return _.parts; }
    fn globalsNamedBy(parsed: *const SummaryFile, text: []const u8, from_files: []const FileId): []const NamedGlobal { * = parsed; * = text; * = from_files; return _.globals; }
    fn rewrittenSpecifiers(file: FileId): []const RewrittenSpecifier { * = file; return _.rewritten; }
    fn namesADependency(owner: FileId, spec: []const u8): bool { * = owner; return !isRelative(spec) && spec.len > 0; }
    fn resolveDeclaredImport(*_, file: FileId, owner: FileId, spec: []const u8, attrs: []const AttrPair, kind: SpecifierKind, mode: ResolutionMode, linkage: Linkage?): DeclaredImport {
        * = file; * = owner; * = spec; * = attrs; * = kind; * = mode; * = linkage;
        return DeclaredImport{ Unresolved: {} };
    }
    fn resolveDeclaredReference(*_, file: FileId, kind: u8, value: []const u8): FileId? { * = file; * = kind; * = value; return null; }
    fn isItsOwnDefault(file: FileId, declared: *const DeclaredImport): bool { * = file; * = declared; return false; }
    fn hasExportAssignment(declared: *const DeclaredImport): bool { * = declared; return false; }
    fn whyUntyped(file: FileId, spec: []const u8): Untyped { * = file; * = spec; return .Missing; }

    fn findSpecifier(file: FileId, spec: []const u8, out_starts: *VecBuf<u32>): []const u8 {
        const text = _.fileText(file) ?? "";
        let i: usize = 0;
        while (i + spec.len + 2 <= text.len) : (i += 1) {
            const q = text[i];
            if ((q == '"' || q == '\'') && bytesEql(text[i + 1..i + 1 + spec.len], spec) && text[i + 1 + spec.len] == q) {
                out_starts.push(@as(u32, @intCast(i)));
            }
        }
        return text;
    }
}

// ============================================================================
// Core Resolution & Emission Functions
// ============================================================================

pub fn resolveImports(checker: *Checker, file: FileId, text: []const u8, linkage_of: LinkageHook): Declarations {
    let imports = resolveImportsIn(null, checker, file, file, text, linkage_of);
    const from_arr: [1]FileId = [file];
    return withGlobals(checker, from_arr[0..1], text, move imports);
}

pub fn describe(checker: *Checker, owner: FileId, source: []const u8, described: Described, linkage_of: LinkageHook): Declarations? {
    const parts: []const DescribedPart = switch (described) {
        .Json m => checker.describeModule(m) ?? return null,
        .Ambient m => checker.describeModule(m) ?? return null,
        .Globals f => checker.describeGlobals(f),
        .Copy f => {
            const text = checker.fileText(f) ?? return null;
            let imports = resolveImportsIn(null, checker, f, owner, text, linkage_of);
            const from_arr: [1]FileId = [f];
            return withGlobals(checker, from_arr[0..1], text, move imports);
        },
    };
    let from_ids = VecBuf<FileId>{};
    let text = ByteBuf{};
    let imports = ImportList{};
    for (part of parts) {
        from_ids.push(part.file);
        let of_part = resolveImportsIn(source, checker, part.file, owner, part.text, linkage_of);
        const offset = @as(u32, @intCast(text.len()));
        let i: usize = 0;
        while (i < of_part.len()) : (i += 1) {
            let imp = unsafe { of_part.ptr.?[i] };
            imp.moveBy(offset);
            * = imports.push(move imp);
        }
        if (p := of_part.ptr) {
            unsafe { std.heap.page_allocator.free(p[0..of_part.cap_val]); }
            of_part.ptr = null; of_part.len_val = 0; of_part.cap_val = 0;
        }
        text.appendSlice(part.text);
    }
    return withGlobals(checker, from_ids.slice(), text.slice(), move imports);
}

fn withGlobals(checker: *const Checker, from_files: []const FileId, text: []const u8, move imports: ImportList): Declarations {
    const parsed = &checker.parsed_cache;
    let has_export_assign = false;
    for (sid of parsed.body) {
        if (isExportAssign(parsed.stmts[sid].kind)) { has_export_assign = true; break; }
    }
    if (!has_export_assign && !parsed.has_module_syntax) {
        for (m of parsed.modules) {
            for (sid of m.body) { if (isExportAssign(parsed.stmts[sid].kind)) { has_export_assign = true; break; } }
            if (has_export_assign) break;
        }
    }
    let declarations = Declarations{
        text: ByteBuf.fromSlice(text),
        imports: move imports,
        has_export_assignment: has_export_assign,
        is_module: parsed.has_module_syntax,
        declares_globals: hasGlobals(parsed, &checker.atoms),
    };
    for (g of checker.globalsNamedBy(parsed, text, from_files)) {
        const gfile: FileId = switch (g) { .Import imp => imp.file, .Reference f => f };
        const path = checker.sourcePath(gfile);
        let already = false;
        for (existing of declarations.imports.slice()) {
            if (src := existing.sourceSlice()) { if (bytesEql(src, path)) { already = true; break; } }
        }
        if (already) continue;
        switch (g) {
            .Reference => declarations.addReference(Target{ Source: ByteBuf.fromSlice(path) }),
            .Import imp => {
                const stem_len = removeFileExtension(path).len;
                let source = ByteBuf{};
                source.appendSlice(path[0..stem_len]);
                source.appendSlice(".globals*");
                source.appendSlice(path[stem_len..]);
                let before = ByteBuf{};
                before.appendSlice("import { ");
                before.appendSlice(imp.name);
                before.appendSlice(" } from ");
                const idx = declarations.addImport(before.slice(), "", ";\n");
                let sl = declarations.imports.sliceMut();
                sl[idx].target.~init();
                sl[idx].target = Target{ Described: DescribedTarget{ source: move source, described: Described{ Globals: imp.file } } };
            },
        }
    }
    return move declarations;
}

struct HeirEntry { stmt: StmtId = STMT_NONE, heir: Atom = ATOM_NONE }
struct ImportedNameEntry { name: Atom = ATOM_NONE, stmt: StmtId = STMT_NONE }
struct CachedLocation { spec: []const u8 = "", lost_tag: u8 = 0, loc: Location? = null }

fn resolveImportsIn(described: ([]const u8)?, checker: *Checker, file: FileId, owner: FileId, text: []const u8, linkage_of: LinkageHook): ImportList {
    const parsed = checker.parsed_cache;
    const atoms = checker.atoms;
    const src_hir = checker.source_hir;
    let has_other_module_syntax = described != null;
    if (!has_other_module_syntax) {
        for (sid of parsed.body) { if (bindsOrExports(&parsed, sid)) { has_other_module_syntax = true; break; } }
    }
    let exports_implicitly = false;
    if (!has_other_module_syntax) {
        for (sid of parsed.body) { if (declaresAName(&parsed, sid)) { exports_implicitly = true; break; } }
    }
    const is_unchecked = described == null && parsed.check_directive == false;
    let list = ImportList{};
    let locations = VecBuf<CachedLocation>{};
    let heirs = findHeirs(&parsed);
    let of_source = VecBuf<StmtId>{};
    for (sid of src_hir.body) of_source.push(sid);
    for (m of src_hir.modules) { for (sid of m.body) of_source.push(sid); }
    sortStmtsByStart(&src_hir, of_source.sliceMut());

    for (use_of of parsed.specifier_uses) {
        addResolvedImport(
            checker, &parsed, &atoms, described, file, owner, text, linkage_of,
            has_other_module_syntax, exports_implicitly, is_unchecked, heirs.slice(), of_source.slice(),
            *locations, *list, use_of.pos, atoms.bytes(use_of.spec), use_of.kind, use_of.mode,
        );
    }
    if (parsed.has_module_syntax) {
        for (m of parsed.modules) {
            switch (m.name) {
                .String name_atom => addResolvedImport(
                    checker, &parsed, &atoms, described, file, owner, text, linkage_of,
                    has_other_module_syntax, exports_implicitly, is_unchecked, heirs.slice(), of_source.slice(),
                    *locations, *list, m.name_pos, atoms.bytes(name_atom), .Import, .None,
                ),
                else => {},
            }
        }
    }
    for (ref_dir of parsed.references) {
        const val = atoms.bytes(ref_dir.value);
        if (target_file := checker.resolveDeclaredReference(file, ref_dir.kind, val)) {
            let empty_attrs: [0]AttrPair = undefined;
            let declared = DeclaredImport{ File: target_file };
            let target = targetOf(checker, file, val, empty_attrs[0..0], move declared);
            const start_pos: usize = if (ref_dir.pos > 0) @as(usize, ref_dir.pos - 1) else 0;
            let imp = Import.added(start_pos, .Reference, move target);
            imp.end = ref_dir.pos + @as(u32, @intCast(val.len)) + 1;
            * = list.push(move imp);
        }
    }
    list.sortByStart();
    return move list;
}

fn addResolvedImport(
    checker: *Checker, parsed: *const SummaryFile, atoms: *const Interner, described: ([]const u8)?,
    file: FileId, owner: FileId, text: []const u8, linkage_of: LinkageHook,
    has_other_module_syntax: bool, exports_implicitly: bool, is_unchecked: bool,
    heirs: []const HeirEntry, of_source: []const StmtId,
    locations: *VecBuf<CachedLocation>, list: *ImportList,
    start: u32, raw_specifier: []const u8, kind: SpecifierKind, mode: ResolutionMode,
) {
    const end = endOfStringLiteral(text, @as(usize, start)) ?? return;
    let specifier = raw_specifier;
    for (rw of checker.rewrittenSpecifiers(file)) { if (bytesEql(rw.emitted, raw_specifier)) { specifier = rw.original; break; } }
    let at_top: StmtId? = null;
    for (sid of parsed.body) {
        const st = parsed.stmts[sid];
        if (st.start <= start && start < st.end) at_top = sid;
    }
    let statement: StmtId? = null;
    if (kind == .SideEffect) {
        for (imp_info of parsed.imports) {
            const st = parsed.stmts[imp_info.stmt];
            if (st.start <= start && start < st.end) { statement = imp_info.stmt; break; }
        }
    }
    const makes_module = !has_other_module_syntax && statement != null && statement == at_top;
    let linkage = linkage_of.query(specifier);
    if (linkage == null && checker.namesADependency(owner, specifier)) linkage = .External;
    const in_block = kind != .ImportType && isInBlock(parsed, start);
    let attrs = VecBuf<AttrPair>{};
    const end_of_attributes = attributesAfter(end, parsed, text, atoms, *attrs);
    let of_values: StmtId? = null;
    if (top := at_top) { if (importsValues(parsed, top)) of_values = top; }
    const loading: StmtId? = if (end_of_attributes > end) of_values else null;
    if (in_block) attrs.clear();

    let declared = DeclaredImport{ Unresolved: {} };
    if (load_stmt := loading) {
        const sk = parsed.stmts[load_stmt].kind;
        switch (sk) {
            .Import => { declared = resolveWithAttrs(checker, file, owner, specifier, attrs.slice(), kind, mode, linkage); },
            else => {
                const is_export_named = switch (sk) { .ExportNamed => true, else => false };
                declared = resolveReExport(checker, file, owner, specifier, attrs.slice(), kind, mode, linkage, is_export_named && linkage != .External);
            },
        }
    } else {
        declared = resolveWithAttrs(checker, file, owner, specifier, attrs.slice(), kind, mode, linkage);
    }

    const is_unresolved = switch (declared) { .Unresolved => true, else => false };
    const is_optional = is_unresolved && statement == null
        && (kind.isSourcePhase() || mayBeMissing(parsed, start, at_top)
            || (!loadsData(attrs.slice()) && (is_unchecked || isUnderDirective(start, parsed, text))));
    let default_import = ImportedDefault.None;
    if (importsDefaultAt(parsed, start)) {
        default_import = if (checker.isItsOwnDefault(file, &declared)) .WholeModule else .Export;
    }
    const is_pkg = switch (declared) { .Package => true, else => false };
    const keeps_its_name = in_block && !is_unresolved && !is_pkg;

    let invalid_star: u32? = null;
    if (kind == .Import) {
        if (top := at_top) {
            switch (parsed.stmts[top].kind) {
                .ExportStar es => { if (es.alias == ATOM_NONE && checker.hasExportAssignment(&declared)) invalid_star = es.star_pos; },
                else => {},
            }
        }
    }
    const import_kind: ImportKind = if (of_values != null && kind != .ImportType) .Value else .Other;
    const has_to_stay = makes_module && exports_implicitly;
    let holder: HolderRange? = null;
    if (stmt_id := statement) {
        if (!has_to_stay) {
            const st = parsed.stmts[stmt_id];
            holder = HolderRange{ start: st.start, end: st.end, replacement: if (makes_module) .EmptyExport else .Nothing };
        }
    }
    const binding: StmtId? = if (kind != .ImportType) at_top else null;
    let lost = Lost{ Types: {} };
    if (b_stmt := binding) {
        if (heir_atom := lookupHeir(heirs, b_stmt)) {
            lost = Lost{ Inherited: ByteBuf.fromSlice(atoms.bytes(heir_atom)) };
        } else if (exportsAll(parsed.stmts[b_stmt].kind)) {
            lost = Lost{ Exports: {} };
        }
    }

    let raw_target = targetOf(checker, file, specifier, attrs.slice(), move declared);
    let final_target = Target{ Optional: {} };
    if (keeps_its_name) {
        raw_target.~init();
        final_target = Target{ Package: null };
    } else if (is_optional) {
        raw_target.~init();
        final_target = Target{ Optional: {} };
    } else {
        switch (*raw_target) {
            .Unresolved *u => {
                if (has_to_stay) {
                    final_target = Target{ Source: ByteBuf.fromSlice(described ?? checker.filePath(file)) };
                } else if (holder == null) {
                    const lost_tag = lost.tagId();
                    let loc: Location? = null;
                    let found_cache = false;
                    for (entry of locations.slice()) {
                        if (entry.lost_tag == lost_tag && bytesEql(entry.spec, specifier)) { loc = entry.loc; found_cache = true; break; }
                    }
                    if (!found_cache) {
                        let first_name: ([]const u8)? = null;
                        if (b_stmt := binding) {
                            const dnames = parsed.stmts[b_stmt].declared_names;
                            if (dnames.len > 0) first_name = atoms.bytes(dnames[0]);
                        }
                        loc = locate(checker, file, of_source, specifier, &lost, first_name);
                        locations.push(CachedLocation{ spec: specifier, lost_tag: lost_tag, loc: loc });
                    }
                    final_target = Target{ Unresolved: UnresolvedTarget{ why: u.why, location: loc } };
                } else {
                    final_target = Target{ Unresolved: UnresolvedTarget{ why: u.why, location: u.location } };
                }
                raw_target.~init();
            },
            else => { final_target = move raw_target; },
        }
    }

    * = list.push(Import{
        start: start, end: @as(u32, @intCast(end)), end_of_attributes: @as(u32, @intCast(end_of_attributes)),
        kind: import_kind, holder: holder, invalid_star: invalid_star,
        default_import: default_import, lost: move lost, target: move final_target,
    });
}

fn resolveWithAttrs(
    checker: *Checker, file: FileId, owner: FileId, specifier: []const u8,
    attrs: []const AttrPair, kind: SpecifierKind, mode: ResolutionMode, linkage: Linkage?,
): DeclaredImport {
    let decl = checker.resolveDeclaredImport(file, owner, specifier, attrs, kind, mode, linkage);
    switch (decl) {
        .Ambient amb => {
            if (attrs.len > 0 && checker.describeModule(amb.module_sym) == null) {
                decl.~init();
                return DeclaredImport{ Unresolved: {} };
            }
        },
        else => {},
    }
    return move decl;
}

/// The file keeps its types unless a `type` attribute makes another kind of value of it.
fn resolveReExport(
    checker: *Checker, file: FileId, owner: FileId, specifier: []const u8,
    attributes: []const AttrPair, kind: SpecifierKind, mode: ResolutionMode, linkage: Linkage?,
    can_use_pattern: bool,
): DeclaredImport {
    let empty_attrs: [0]AttrPair = undefined;
    let of_file = resolveWithAttrs(checker, file, owner, specifier, empty_attrs[0..0], kind, mode, linkage);
    const spec_loader = Loader.ofSpecifier(specifier);
    const own_loader: Loader = switch (of_file) {
        .Json => .Json,
        .File => spec_loader ?? .Js,
        .Package => spec_loader ?? .Js,
        else => spec_loader ?? .File,
    };
    let chosen_loader = own_loader;
    if (attr_loader := loaderNamedBy(attributes)) {
        if (!attr_loader.isIgnoredByReExportOf(specifier)) chosen_loader = attr_loader;
    }
    const of_file_unresolved = switch (of_file) { .Unresolved => true, else => false };
    const keep_of_file = (chosen_loader == own_loader && !of_file_unresolved)
        || (own_loader.isData() && chosen_loader.isData())
        || (own_loader.isJavascriptLike() && chosen_loader.isJavascriptLike());
    if (keep_of_file) {
        return move of_file;
    } else {
        if (can_use_pattern && !chosen_loader.isData()) {
            let pattern = resolveWithAttrs(checker, file, owner, specifier, attributes, kind, mode, linkage);
            let use_pattern = false;
            switch (pattern) {
                .Ambient amb => {
                    const same = switch (of_file) { .Ambient other => other.module_sym == amb.module_sym, else => false };
                    if (!same) use_pattern = true;
                },
                else => {},
            }
            if (use_pattern) {
                of_file.~init();
                return move pattern;
            } else {
                pattern.~init();
            }
        }
        const is_declared = own_loader == .File && chosen_loader != .Binary;
        const both_text_like = (own_loader == .File || own_loader == .Text || own_loader == .Md)
            && (chosen_loader == .File || chosen_loader == .Text || chosen_loader == .Md);
        if (is_declared || both_text_like) {
            return move of_file;
        } else {
            of_file.~init();
            return DeclaredImport{ Unresolved: {} };
        }
    }
}

fn loaderNamedBy(attributes: []const AttrPair): Loader? {
    for (attr of attributes) { if (bytesEql(attr.key, "type")) return Loader.fromTypeAttribute(attr.value); }
    return null;
}

fn loadsData(attributes: []const AttrPair): bool {
    if (ldr := loaderNamedBy(attributes)) return !ldr.isJavascriptLike();
    return false;
}

fn isUnderDirective(pos: u32, parsed: *const SummaryFile, text: []const u8): bool {
    let last_end: usize? = null;
    for (dir of parsed.comment_directives) { if (dir.end <= pos) last_end = @as(usize, dir.end); }
    const start_idx = last_end ?? return false;
    const end_idx = @as(usize, pos) + 1;
    if (end_idx > text.len || start_idx >= end_idx) return false;
    const between = text[start_idx..end_idx];
    let code_lines: usize = 0; let first_line = true; let line_start: usize = 0; let i: usize = 0;
    while (i <= between.len) : (i += 1) {
        if (i == between.len || between[i] == '\n') {
            if (!first_line) {
                const trimmed = trimAscii(between[line_start..i]);
                if (trimmed.len > 0 && !bytesStartsWith(trimmed, "//")) { code_lines += 1; if (code_lines >= 2) return false; }
            }
            first_line = false; line_start = i + 1;
        }
    }
    return true;
}

fn attributesAfter(end: usize, parsed: *const SummaryFile, text: []const u8, atoms: *const Interner, out_attrs: *VecBuf<AttrPair>): usize {
    let in_braces: usize? = null;
    if (after_comma := afterByte(text, end, ',')) in_braces = afterByte(text, after_comma, '{');
    const keyword = @as(u32, @intCast(skipTrivia(text, in_braces ?? end)));
    let obj_expr: ExprId? = null;
    for (entry of parsed.import_attributes) { if (entry.keyword_pos == keyword) { obj_expr = entry.object_expr; break; } }
    const obj_id = obj_expr ?? return end;
    if (@as(usize, obj_id) >= parsed.exprs.len) return end;
    const expr = parsed.exprs[obj_id];
    const props: []const ObjectPropInfo = switch (expr.kind) { .Object list => list, else => return end };
    for (prop of props) {
        const k = atoms.bytes(prop.key);
        if (k.len > 0 && !bytesEql(k, "resolution-mode")) out_attrs.push(AttrPair{ key: k, value: atoms.bytes(prop.value) });
    }
    const last_pos = @as(usize, expr.end);
    if (out_attrs.isEmpty() && props.len > 0) return end;
    if (in_braces != null) {
        const after_trailing = afterByte(text, last_pos, ',') ?? last_pos;
        return afterByte(text, after_trailing, '}') ?? end;
    }
    return last_pos;
}

fn findHeirs(parsed: *const SummaryFile): VecBuf<HeirEntry> {
    let imported = findImportedNames(parsed);
    let heirs = VecBuf<HeirEntry>{};
    let i = parsed.body.len;
    while (i > 0) {
        i -= 1;
        const sid = parsed.body[i];
        let bases = VecBuf<Atom>{};
        let decl_name: Atom = ATOM_NONE;
        switch (parsed.stmts[sid].kind) {
            .Class cid => {
                const cls = parsed.classes[cid];
                if (cls.extends_expr == EXPR_NONE) continue;
                decl_name = cls.name;
                let entity = namesOfEntity(parsed, cls.extends_expr);
                if (base := entity.pop()) bases.push(base);
            },
            .Interface iid => {
                const iface = parsed.interfaces[iid];
                decl_name = iface.name;
                for (b of iface.extends_bases) bases.push(b);
            },
            else => continue,
        }
        const resolved_name = if (decl_name != ATOM_NONE) decl_name else ATOM_DEFAULT;
        for (base of bases.slice()) {
            if (imp_stmt := lookupImportedName(imported.slice(), base)) upsertHeir(*heirs, imp_stmt, resolved_name);
        }
    }
    return move heirs;
}

fn importsValues(parsed: *const SummaryFile, sid: StmtId): bool {
    return switch (parsed.stmts[sid].kind) {
        .Import iid => !parsed.imports[iid].type_only,
        .ExportNamed eid => !parsed.exports[eid].type_only,
        .ExportStar es => !es.type_only,
        else => false,
    };
}

fn mayBeMissing(parsed: *const SummaryFile, start: u32, statement: StmtId?): bool {
    for (m of parsed.modules) { if (m.name_pos == start) return true; }
    if (sid := statement) {
        switch (parsed.stmts[sid].kind) {
            .ExportNamed eid => return parsed.exports[eid].items_local.len == 0,
            else => {},
        }
    }
    return false;
}

pub fn declaresGlobals(parsed: *const SummaryFile, atoms: *const Interner): bool { return hasGlobals(parsed, atoms); }

fn hasGlobals(parsed: *const SummaryFile, atoms: *const Interner): bool {
    if (!parsed.has_module_syntax) return true;
    for (m of parsed.modules) {
        switch (m.name) {
            .Ident => {},
            .String s => { if (!isRelative(atoms.bytes(s))) return true; },
            .Global => return true,
        }
    }
    for (sid of parsed.body) {
        switch (parsed.stmts[sid].kind) { .ExportAsNamespace => return true, else => {} }
    }
    return false;
}

fn targetOf(checker: *const Checker, file: FileId, specifier: []const u8, attributes: []const AttrPair, move declared: DeclaredImport): Target {
    switch (*declared) {
        .File target_file => {
            const src_path = checker.sourcePath(target_file);
            if (checker.isInstalled(target_file) && checker.fileText(target_file) != null) {
                return Target{ Described: DescribedTarget{ source: ByteBuf.fromSlice(src_path), described: Described{ Copy: target_file } } };
            }
            return Target{ Source: ByteBuf.fromSlice(src_path) };
        },
        .Json module_sym => {
            let source = ByteBuf.fromSlice(checker.filePath(module_sym));
            source.appendSlice(".ts");
            return Target{ Described: DescribedTarget{ source: move source, described: Described{ Json: module_sym } } };
        },
        .Ambient amb => {
            const unique_base = if (checker.isAugmentedMatch(amb.module_sym)) specifier else amb.pattern;
            let unique = ByteBuf.fromSlice(unique_base);
            unique.appendSlice(checker.attributesOfPattern(amb.module_sym));
            let hex = hexLower(unique.slice());
            let pat_name = fileNameOfPattern(amb.pattern);
            let name = ByteBuf{};
            name.push('*'); name.appendSlice(hex.slice()); name.push('/');
            name.appendSlice(pat_name.slice()); name.appendSlice(".ts");
            let joined = joinPath(parentDirectory(checker.filePath(amb.module_sym)), name.slice());
            return Target{ Described: DescribedTarget{ source: move joined, described: Described{ Ambient: amb.module_sym } } };
        },
        .Package *pkg_opt => {
            let taken: ByteBuf? = null;
            if (*b := pkg_opt.*) { taken = b.clone(); b.~init(); pkg_opt.* = null; }
            return Target{ Package: move taken };
        },
        .Unresolved => {
            const why = if (loadsData(attributes)) Untyped.Loaded else checker.whyUntyped(file, specifier);
            return Target{ Unresolved: UnresolvedTarget{ why: why, location: null } };
        },
    }
}

fn locate(checker: *const Checker, file: FileId, statements: []const StmtId, specifier: []const u8, lost: *const Lost, name: ([]const u8)?): Location? {
    let starts = VecBuf<u32>{};
    const text = checker.findSpecifier(file, specifier, *starts);
    if (starts.isEmpty()) return null;
    const source = &checker.source_hir;
    const atoms = &checker.atoms;
    const lost_exports = switch (lost.*) { .Exports => true, else => false };
    let matched_start: u32? = null;
    for (start of starts.slice()) {
        let holder: StmtId? = null;
        for (sid of statements) {
            const st = source.stmts[sid];
            if (st.start <= start && start < st.end) holder = sid;
        }
        const holder_exports = if (h := holder) exportsAll(source.stmts[h].kind) else false;
        if (holder_exports != lost_exports) continue;
        let name_ok = true;
        if (want_name := name) {
            name_ok = false;
            if (h := holder) {
                for (a of source.stmts[h].declared_names) {
                    if (bytesEql(atoms.bytes(a), want_name)) { name_ok = true; break; }
                }
            }
        }
        if (name_ok) { matched_start = start; break; }
    }
    const chosen = matched_start ?? starts.slice()[0];
    if (end_pos := endOfStringLiteral(text, @as(usize, chosen))) {
        return Location{
            file: file, start: @as(i32, @intCast(chosen)),
            len: @as(i32, @intCast(end_pos)) - @as(i32, @intCast(chosen)),
        };
    }
    return null;
}

/// `*.txt` is `_.txt`. The package is installed on Windows too, and `!a` in its `files` leaves `a` out.
pub fn fileNameOfPattern(pattern: []const u8): ByteBuf {
    let out = ByteBuf{};
    out.ensureCap(pattern.len);
    for (byte of pattern) {
        out.push(if (byte > 31 && !containsChar("<>:\"/\\|?*!", byte)) byte else '_');
    }
    return move out;
}

fn isInBlock(parsed: *const SummaryFile, pos: u32): bool {
    for (m of parsed.modules) { if (m.name_pos < pos && pos < parsed.stmts[m.stmt].end) return true; }
    return false;
}

fn bindsOrExports(parsed: *const SummaryFile, sid: StmtId): bool {
    const st = parsed.stmts[sid];
    return switch (st.kind) {
        .Import iid => {
            const imp = parsed.imports[iid];
            return imp.has_default || imp.has_namespace || imp.has_named_imports;
        },
        .ImportEquals ieid => switch (parsed.import_equals[ieid].target) {
            .Require => true,
            .Entity => (st.flags & FLAG_EXPORT) != 0,
        },
        .ExportNamed => true,
        .ExportStar => true,
        .ExportDefault => true,
        .ExportAssign => true,
        else => (st.flags & FLAG_EXPORT) != 0,
    };
}

fn declaresAName(parsed: *const SummaryFile, sid: StmtId): bool {
    return switch (parsed.stmts[sid].kind) {
        .Module mid => switch (parsed.modules[mid].name) { .Ident => true, else => false },
        .Var => true, .Fn => true, .Class => true, .Interface => true, .TypeAlias => true, .Enum => true,
        else => false,
    };
}

fn importsDefaultAt(parsed: *const SummaryFile, start: u32): bool {
    for (imp of parsed.imports) {
        const st = parsed.stmts[imp.stmt];
        if (st.start <= start && start < st.end) {
            if (imp.has_default) return true;
            for (n of imp.named_imported) { if (n == ATOM_DEFAULT) return true; }
        }
    }
    for (exp of parsed.exports) {
        const st = parsed.stmts[exp.stmt];
        if (st.start <= start && start < st.end) {
            for (n of exp.items_local) { if (n == ATOM_DEFAULT) return true; }
        }
    }
    return false;
}

fn writeReplacedSpecifier(text: []const u8, copied: *usize, start: usize, imp: *const Import, replacement: []const u8, out: *ByteBuf) {
    if (star := imp.invalid_star) {
        const s = @as(usize, star);
        out.appendSlice(text[copied.*..s]);
        out.appendSlice("{}");
        copied.* = s + 1;
    }
    out.appendSlice(text[copied.*..start]);
    writeQuoted(replacement, text[start], imp.kind, out);
}

/// `text` with each import spelled as `write` says. The ranges of `imports` don't overlap and go from left to right.
pub fn writeImports(text: []const u8, imports: []const Import, module_format: ModuleFormat, write: WriteHook): ByteBuf {
    let out = ByteBuf{};
    out.ensureCap(text.len);
    let copied: usize = 0;
    let has_empty_export = false;
    let idx: usize = 0;
    while (idx < imports.len) : (idx += 1) {
        const imp = &imports[idx];
        const start = @as(usize, imp.start);
        const end = @as(usize, imp.end);
        if (start < copied || start >= end || end > text.len) continue;
        let written = write.invoke(imp);
        const end_attrs = @as(usize, imp.end_of_attributes);
        const rest: usize = if (written.keepsAttributes(imp.kind, module_format)) end else if (end_attrs > end) end_attrs else end;
        switch (written) {
            .Keep => { out.appendSlice(text[copied..end]); copied = rest; },
            .Package buf => { writeReplacedSpecifier(text, *copied, start, imp, buf.slice(), *out); copied = rest; },
            .File buf => { writeReplacedSpecifier(text, *copied, start, imp, buf.slice(), *out); copied = rest; },
            .JsonFile buf => { writeReplacedSpecifier(text, *copied, start, imp, buf.slice(), *out); copied = rest; },
            .Drop => {
                if (holder := imp.holder) {
                    const hstart = @as(usize, holder.start);
                    const hend = @as(usize, holder.end);
                    if (hstart < copied || hend > text.len) { written.~init(); continue; }
                    out.appendSlice(text[copied..hstart]);
                    copied = hend;
                    if (holder.replacement == .EmptyExport && !has_empty_export) {
                        has_empty_export = true;
                        out.appendSlice("export {};");
                    } else {
                        let at_line_start = true;
                        if (last_b := out.last()) at_line_start = last_b == '\n';
                        if (at_line_start) copied += lineEnding(text[copied..]).len;
                    }
                } else {
                    out.appendSlice(text[copied..end]);
                    copied = rest;
                }
            },
        }
        written.~init();
    }
    const tail = if (copied < text.len) copied else text.len;
    out.appendSlice(text[tail..]);
    return move out;
}

/// True if the `export =` of `file` names an import of its own that has no types.
pub fn assignsUntypedImport(file: *const Declarations, parsed: *const SummaryFile): bool {
    let imported = findImportedNames(parsed);
    let current_name: Atom? = null;
    if (found := findExportAssignment(parsed)) {
        if (found.names.len() > 0) current_name = found.names.slice()[found.names.len() - 1];
    }
    let step: usize = 0;
    while (step < imported.len()) : (step += 1) {
        const name_atom = current_name ?? break;
        const stmt_id = lookupImportedName(imported.slice(), name_atom) ?? break;
        const st = parsed.stmts[stmt_id];
        switch (st.kind) {
            .ImportEquals ieid => {
                switch (parsed.import_equals[ieid].target) {
                    .Entity names => { current_name = if (names.len > 0) names[0] else null; continue; },
                    .Require => {},
                }
            },
            else => {},
        }
        for (imp of file.imports.slice()) {
            if (st.start <= imp.start && imp.start < st.end) {
                return switch (imp.target) { .Unresolved => true, .Optional => true, else => false };
            }
        }
        return false;
    }
    return false;
}

/// `import * as` of such a file is an error (TS2497), and TypeScript 7 hangs.
pub fn exportOnlyTheValue(text: *ByteBuf, parsed: *const SummaryFile, atoms: *const Interner) {
    const found = findExportAssignment(parsed) ?? return;
    let name = ByteBuf.fromSlice("_exports");
    while (containsBytes(text.slice(), name.slice())) name.push('_');
    let replacement = ByteBuf{};
    replacement.appendSlice("declare const "); replacement.appendSlice(name.slice()); replacement.appendSlice(": typeof ");
    let i = found.names.len(); let first = true;
    while (i > 0) {
        i -= 1;
        if (!first) replacement.push('.');
        first = false;
        replacement.appendSlice(atoms.bytes(found.names.slice()[i]));
    }
    replacement.appendSlice(";\nexport = "); replacement.appendSlice(name.slice()); replacement.appendSlice(";");
    const st = parsed.stmts[found.stmt];
    text.splice(@as(usize, st.start), @as(usize, st.end), replacement.slice());
}

struct ExportAssignFound { stmt: StmtId = STMT_NONE, names: VecBuf<Atom> = VecBuf<Atom>{}, ~init() { _.names.~init(); } }

fn findExportAssignment(parsed: *const SummaryFile): ExportAssignFound? {
    for (sid of parsed.body) {
        switch (parsed.stmts[sid].kind) {
            .ExportAssign expr_id => {
                let names = namesOfEntity(parsed, expr_id);
                if (!names.isEmpty()) return ExportAssignFound{ stmt: sid, names: move names };
            },
            else => {},
        }
    }
    return null;
}

/// `a.b` is `[b, a]`.
fn namesOfEntity(parsed: *const SummaryFile, value_expr: ExprId): VecBuf<Atom> {
    let names = VecBuf<Atom>{};
    let cur = value_expr;
    let ok = false;
    while (cur != EXPR_NONE && @as(usize, cur) < parsed.exprs.len) {
        switch (parsed.exprs[cur].kind) {
            .Dot d => { names.push(d.name); cur = d.obj; },
            .Ident ident => { names.push(ident); ok = true; break; },
            else => break,
        }
    }
    if (!ok) names.clear();
    return move names;
}

fn findImportedNames(parsed: *const SummaryFile): VecBuf<ImportedNameEntry> {
    let imported = VecBuf<ImportedNameEntry>{};
    for (sid of parsed.body) {
        const is_imp = switch (parsed.stmts[sid].kind) { .Import => true, .ImportEquals => true, else => false };
        if (is_imp) { for (name_atom of parsed.stmts[sid].declared_names) upsertImportedName(*imported, name_atom, sid); }
    }
    for (sid of parsed.body) {
        if (declaresAName(parsed, sid)) { for (name_atom of parsed.stmts[sid].declared_names) removeImportedName(*imported, name_atom); }
    }
    return move imported;
}

fn exportsAll(kind: StmtKind): bool { return switch (kind) { .ExportStar es => es.alias == ATOM_NONE, else => false }; }
fn isExportAssign(kind: StmtKind): bool { return switch (kind) { .ExportAssign => true, else => false }; }

pub fn writeQuoted(specifier: []const u8, raw_quote: u8, kind: ImportKind, out: *ByteBuf) {
    const has_escapes = kind != .Reference;
    let quote = raw_quote;
    if (!has_escapes && containsChar(specifier, quote)) quote = if (quote == '"') '\'' else '"';
    out.push(quote);
    for (byte of specifier) { if (has_escapes && (byte == quote || byte == '\\')) out.push('\\'); out.push(byte); }
    out.push(quote);
}
pub fn lineEnding(text: []const u8): []const u8 {
    if (text.len >= 2 && text[0] == '\r' && text[1] == '\n') return "\r\n";
    return if (text.len >= 1 && text[0] == '\n') "\n" else "";
}
pub fn endOfStringLiteral(text: []const u8, start: usize): usize? {
    if (start >= text.len) return null;
    const quote = text[start];
    if (quote != '"' && quote != '\'') return null;
    let at = start + 1;
    while (at < text.len) {
        const b = text[at];
        if (b == '\\') { at += 2; } else if (b == quote) { return at + 1; } else { at += 1; }
    }
    return null;
}

// ============================================================================
// String / Path / Map Helpers
// ============================================================================

fn lookupHeir(heirs: []const HeirEntry, stmt: StmtId): Atom? { for (e of heirs) { if (e.stmt == stmt) return e.heir; } return null; }
fn upsertHeir(heirs: *VecBuf<HeirEntry>, stmt: StmtId, heir: Atom) {
    for (*e of heirs.sliceMut()) { if (e.stmt == stmt) { e.heir = heir; return; } }
    heirs.push(HeirEntry{ stmt: stmt, heir: heir });
}
fn lookupImportedName(entries: []const ImportedNameEntry, name: Atom): StmtId? { for (e of entries) { if (e.name == name) return e.stmt; } return null; }
fn upsertImportedName(entries: *VecBuf<ImportedNameEntry>, name: Atom, stmt: StmtId) {
    for (*e of entries.sliceMut()) { if (e.name == name) { e.stmt = stmt; return; } }
    entries.push(ImportedNameEntry{ name: name, stmt: stmt });
}
fn removeImportedName(entries: *VecBuf<ImportedNameEntry>, name: Atom) {
    let i: usize = 0;
    while (i < entries.len_val) {
        if (unsafe { entries.ptr.?[i].name } == name) {
            entries.len_val -= 1;
            if (i < entries.len_val) unsafe { entries.ptr.?[i] = entries.ptr.?[entries.len_val]; }
            return;
        }
        i += 1;
    }
}
fn sortStmtsByStart(hir: *const SummaryFile, stmts: []StmtId) {
    if (stmts.len <= 1) return;
    let i: usize = 1;
    while (i < stmts.len) : (i += 1) {
        let j = i;
        while (j > 0) : (j -= 1) {
            if (hir.stmts[stmts[j - 1]].start > hir.stmts[stmts[j]].start) {
                const tmp = stmts[j - 1]; stmts[j - 1] = stmts[j]; stmts[j] = tmp;
            } else break;
        }
    }
}
fn skipTrivia(text: []const u8, start: usize): usize {
    let i = start;
    while (i < text.len) {
        const c = text[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { i += 1; }
        else if (i + 1 < text.len && c == '/' && text[i + 1] == '/') { i += 2; while (i < text.len && text[i] != '\n') i += 1; }
        else if (i + 1 < text.len && c == '/' && text[i + 1] == '*') {
            i += 2;
            while (i + 1 < text.len && !(text[i] == '*' && text[i + 1] == '/')) i += 1;
            if (i + 1 < text.len) i += 2;
        } else break;
    }
    return i;
}
fn afterByte(text: []const u8, at: usize, byte: u8): usize? { const pos = skipTrivia(text, at); return if (pos < text.len && text[pos] == byte) pos + 1 else null; }
fn bytesEql(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }
fn bytesStartsWith(hay: []const u8, prefix: []const u8): bool { return hay.len >= prefix.len && std.mem.eql(u8, hay[0..prefix.len], prefix); }
fn bytesEndsWith(hay: []const u8, suffix: []const u8): bool { return hay.len >= suffix.len && std.mem.eql(u8, hay[hay.len - suffix.len..], suffix); }
fn containsChar(hay: []const u8, byte: u8): bool { for (b of hay) { if (b == byte) return true; } return false; }
fn indexOfByte(hay: []const u8, byte: u8): usize? { let i: usize = 0; while (i < hay.len) : (i += 1) { if (hay[i] == byte) return i; } return null; }
fn containsBytes(hay: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > hay.len) return false;
    let i: usize = 0;
    while (i + needle.len <= hay.len) : (i += 1) { if (std.mem.eql(u8, hay[i..i + needle.len], needle)) return true; }
    return false;
}
fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0; let end = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) start += 1;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) end -= 1;
    return s[start..end];
}
fn isRelative(spec: []const u8): bool { return bytesStartsWith(spec, "./") || bytesStartsWith(spec, "../") || bytesEql(spec, ".") || bytesEql(spec, ".."); }
fn parentDirectory(path: []const u8): []const u8 { let i = path.len; while (i > 0) { i -= 1; if (path[i] == '/' || path[i] == '\\') return path[0..i]; } return ""; }
fn removeFileExtension(path: []const u8): []const u8 { let i = path.len; while (i > 0) { i -= 1; if (path[i] == '/' || path[i] == '\\') return path; if (path[i] == '.') return path[0..i]; } return path; }
fn joinPath(dir: []const u8, name: []const u8): ByteBuf {
    let out = ByteBuf{};
    if (dir.len > 0) { out.appendSlice(dir); if (dir[dir.len - 1] != '/') out.push('/'); }
    out.appendSlice(name);
    return move out;
}
fn hexLower(data: []const u8): ByteBuf {
    const digits = "0123456789abcdef";
    let out = ByteBuf{};
    out.ensureCap(data.len * 2);
    for (b of data) { out.push(digits[@as(usize, b >> 4)]); out.push(digits[@as(usize, b & 0x0F)]); }
    return move out;
}
