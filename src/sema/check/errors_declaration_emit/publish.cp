// Source: bun-v1.5.0 src/sema/check/errors_declaration_emit/publish.rs | Eco: standalone
//! What `--dts` asks about a declaration file to write it to another place than `tsc` would, next to a bundle.
pub type FileId = u32;
pub type Atom = u32;
pub type StmtId = u32;
pub type ExprId = u32;
pub type ModuleId = u32;
pub type ScopeId = u32;
pub type TypeId = u32;
pub type NodeId = u32;
pub const ATOM_NONE: Atom = 0;
pub const ID_NONE: u32 = 0xFFFF_FFFF;
pub const ATOM_DEFAULT: Atom = 1;
pub const ATOM_EXPORT_EQUALS: Atom = 2;
pub const ATOM_PROTOTYPE: Atom = 3;
pub const SYM_NONE: u64 = 0;
pub const SYM_VALUE: u64 = 1 << 0;
pub const SYM_TYPE: u64 = 1 << 1;
pub const SYM_NAMESPACE: u64 = 1 << 2;
pub const SYM_VARIABLE: u64 = 1 << 3;
pub const SYM_FUNCTION: u64 = 1 << 4;
pub const SYM_CLASS: u64 = 1 << 5;
pub const SYM_INTERFACE: u64 = 1 << 6;
pub const SYM_TYPE_ALIAS: u64 = 1 << 7;
pub const SYM_REGULAR_ENUM: u64 = 1 << 8;
pub const SYM_CONST_ENUM: u64 = 1 << 9;
pub const SYM_NAMESPACE_MODULE: u64 = 1 << 10;
pub const SYM_MODULE: u64 = 1 << 11;
pub const SYM_CLASS_MEMBER: u64 = 1 << 12;
pub const SYM_FUNCTION_EXCLUDES: u64 = SYM_VALUE & ~SYM_FUNCTION;
pub const SYM_CLASS_EXCLUDES: u64 = SYM_VALUE | SYM_TYPE;
pub const SYM_INTERFACE_EXCLUDES: u64 = SYM_TYPE & ~SYM_INTERFACE;
pub const SYM_TYPE_ALIAS_EXCLUDES: u64 = SYM_TYPE;
pub const SYM_REGULAR_ENUM_EXCLUDES: u64 = SYM_VALUE | SYM_TYPE;
pub const SYM_ALL: u64 = 0xFFFF_FFFF_FFFF_FFFF;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_DEFAULT: u32 = 1 << 1;
pub const FLAG_AMBIENT: u32 = 1 << 2;
pub const TF_ANY: u32 = 1 << 0;
pub const TF_PRIMITIVE: u32 = 1 << 1;
pub const DECLARATION_EMIT_NODE_BUILDER_FLAGS: u32 = 1 << 0;
pub const IGNORE_ERRORS: u32 = 1 << 1;
pub const ANY_LENGTH: u32 = 1 << 2;
pub struct Sym {
    file: FileId = 0, index: u32 = 0,
    fn eql(other: Sym): bool { return _.file == other.file && _.index == other.index; }
}
pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,
    static fn fromSlice(s: []const T): List<T> { let b = List<T>{}; b.appendSlice(s); return b; }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = val; } _.len_val += 1; }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn clear(*_) { _.len_val = 0; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}
pub type ByteBuf = List<u8>;
pub struct ByteSpan { start: usize = 0, end: usize = 0, }
pub struct BytePool {
    data: ByteBuf = ByteBuf{},
    fn intern(*_, s: []const u8): ByteSpan {
        const start = _.data.len_val;
        _.data.appendSlice(s);
        return ByteSpan{ start: start, end: _.data.len_val };
    }
    fn get(span: ByteSpan): []const u8 { return _.data.slice()[span.start..span.end]; }
    ~init() {}
}
pub enum FileKind: u8 {
    Declaration,
    Json,
    Js,
    Ts,
    Jsx,
    Tsx,
    fn isJs(): bool { return _ == .Js || _ == .Jsx; }
}
pub enum SpecifierKind: u8 { Import, Require, SideEffect, ImportCall, RequireCall, }
pub enum ResolutionMode: u8 { None, Import, Require, }
pub enum ReferenceKind: u8 { Path, Types, Lib, }
pub enum Linkage: u8 { Bundled, External, }
pub enum ExportKind: u8 { Type, ValueAsType, ConstEnum, OwnValue, ValueOfProject, ValueOfPackage, Property, }
pub struct AmbientInfo {
    module: Sym = Sym{},
    name: []const u8 = "",
}
pub union(enum) DeclaredImport { File: FileId, Json: Sym, Ambient: AmbientInfo, Package: ByteBuf?, Unresolved: void, }
pub struct ShorthandInfo {
    path: ByteBuf = ByteBuf{},
    name: ByteBuf = ByteBuf{},
    ~init() {}
}
pub union(enum) Untyped { Source: ByteBuf, Package: void, Shorthand: ShorthandInfo, InstalledShorthand: void, Loaded: void, Unknown: void, }
pub struct NamedGlobalImport { file: FileId = 0, name: []const u8 = "", }
pub union(enum) NamedGlobal { Import: NamedGlobalImport, Reference: FileId, }
pub struct ImportAttribute { name: Atom = ATOM_NONE, value: Atom? = null, }
pub struct AttrPair { name: []const u8 = "", value: []const u8 = "", }
pub struct TextRange { pos: u32 = 0, end: u32 = 0, }
pub enum StmtKindTag: u8 {
    Var,
    Fn,
    Class,
    Interface,
    TypeAlias,
    Enum,
    Module,
    Import,
    ImportEquals,
    ExportNamed,
    ExportStar,
    ExportDefault,
    ExportAssign,
    Other,
}
pub struct HirStmt {
    kind: StmtKindTag = .Other, start: u32 = 0,
    loc: TextRange = TextRange{},
    modifiers: u32 = 0, decl_name: Atom = ATOM_NONE, module_is_ident: bool = false, module_id: ModuleId = ID_NONE,
    import_index: u32 = ID_NONE, export_index: u32 = ID_NONE, var_names_start: u32 = 0, var_names_len: u32 = 0,
}
pub struct HirImportNamed { local: Atom = ATOM_NONE, imported: Atom = ATOM_NONE, start: u32 = 0, end: u32 = 0, }
pub struct HirImport {
    spec: Atom = ATOM_NONE, default_name: Atom = ATOM_NONE, namespace: Atom = ATOM_NONE, clause_end: u32 = 0, type_only: bool = false,
    named: []const HirImportNamed = [],
}
pub struct HirExportItem { local: Atom = ATOM_NONE, local_pos: u32 = 0, exported: Atom = ATOM_NONE, }
pub struct HirExport { has_module_specifier: bool = false, items: []const HirExportItem = [], }
pub struct HirTypeName { text: Atom = ATOM_NONE, pos: u32 = 0, qualified: bool = false, }
pub struct HirIdentExpr { name: Atom = ATOM_NONE, pos: u32 = 0, }
pub struct SpecifierUse { spec: Atom = ATOM_NONE, pos: u32 = 0, }
pub struct ReferenceEntry { kind: ReferenceKind = .Path, target: Atom = ATOM_NONE, }
pub struct HirFileView {
    text: []const u8 = "", is_js: bool = false, has_module_syntax: bool = false, stmts: []const HirStmt = [],
    top_level_stmts: []const StmtId = [], imports: []const HirImport = [], exports: []const HirExport = [], names: []const HirTypeName = [],
    ident_exprs: []const HirIdentExpr = [], var_bound_names: []const Atom = [], specifier_uses: []const SpecifierUse = [],
    references: []const ReferenceEntry = [],
}
pub struct AmbientBlock { file: FileId = 0, block: ModuleId = 0, name: []const u8 = "", }
pub struct DeclEntry { file: FileId = 0, is_module_decl: bool = false, module_id: ModuleId = ID_NONE, start_pos: u32 = 0, }
pub struct GeneratedSpecifier { file: FileId = 0, mode: ResolutionMode = .None, text: []const u8 = "", target: FileId? = null, }
pub struct UntypedImportInfo { path: Atom = ATOM_NONE, package: Atom? = null, }
pub struct FileSymExport {
    name: Atom = ATOM_NONE,
    sym: Sym = Sym{},
}
pub struct RewrittenPair {
    rewritten: ByteSpan = ByteSpan{},
    original: ByteSpan = ByteSpan{},
}
pub struct FilePart {
    file: FileId = 0,
    text: ByteSpan = ByteSpan{},
}
pub struct NamedExport {
    name: ByteSpan = ByteSpan{},
    kind: ExportKind = .Type,
}
pub struct DeclaredName { name: Atom = ATOM_NONE, includes: u64 = 0, excludes: u64 = 0, }
pub struct Copied {
    file: FileId = 0, statement: StmtId = 0, block: usize = 0, is_exported: bool = false, taken_start: usize = 0, taken_len: usize = 0,
}
pub struct Declared {
    name: Atom = ATOM_NONE, includes: u64 = 0, excludes: u64 = 0, block: usize = 0, is_private: bool = false,
    meaning: ByteSpan = ByteSpan{},
}
pub struct FileDeclPair { file: FileId = 0, statement: StmtId = 0, }
pub struct UsedName { block: usize = 0, name: Atom = ATOM_NONE, }
// Pure byte and path helpers
pub fn bytesEql(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }
pub fn bytesHasPrefix(s: []const u8, prefix: []const u8): bool { return s.len >= prefix.len && std.mem.eql(u8, s[0..prefix.len], prefix); }
pub fn bytesContainsChar(s: []const u8, ch: u8): bool {
    for (c of s) { if (c == ch) return true; }
    return false;
}
pub fn bytesContains(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) { if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return true; }
    return false;
}
pub fn isRelative(spec: []const u8): bool {
    return bytesHasPrefix(spec, "./") || bytesHasPrefix(spec, "../") || bytesEql(spec, ".") || bytesEql(spec, "..");
}
pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}
pub struct SplitPkg { name: []const u8 = "", subpath: []const u8 = "", }
pub fn splitPackageName(specifier: []const u8): SplitPkg {
    if (specifier.len == 0) return SplitPkg{};
    let slash_idx: usize? = null;
    if (specifier[0] == '@') {
        let first: usize? = null;
        let i: usize = 1;
        while (i < specifier.len) : (i += 1) {
            if (specifier[i] == '/') {
                if (first == null) { first = i; } else { slash_idx = i; break; }
            }
        }
    } else {
        let i: usize = 0;
        while (i < specifier.len) : (i += 1) {
            if (specifier[i] == '/') { slash_idx = i; break; }
        }
    }
    if (idx := slash_idx) {
        return SplitPkg{ name: specifier[0..idx], subpath: specifier[idx + 1..] };
    }
    return SplitPkg{ name: specifier, subpath: "" };
}
pub fn mangleScoped(name: []const u8, out: *ByteBuf) {
    if (name.len > 1 && name[0] == '@') {
        let i: usize = 1;
        while (i < name.len) : (i += 1) {
            if (name[i] == '/') { out.appendSlice("__"); } else { out.push(name[i]); }
        }
    } else { out.appendSlice(name); }
}
pub fn joinPath(base: []const u8, rel: []const u8, out: *ByteBuf) {
    out.clear();
    if (rel.len > 0 && rel[0] == '/') { out.appendSlice(rel); return; }
    out.appendSlice(base);
    if (out.len_val > 0 && out.slice()[out.len_val - 1] != '/') out.push('/');
    let rest = rel;
    if (bytesHasPrefix(rest, "./")) rest = rest[2..];
    out.appendSlice(rest);
}
pub fn containsPath(dir: []const u8, path: []const u8, case_sensitive: bool): bool {
    if (dir.len == 0 || path.len < dir.len) return false;
    let i: usize = 0;
    while (i < dir.len) : (i += 1) {
        const a = if (case_sensitive) dir[i] else std.ascii.toLower(dir[i]);
        const b = if (case_sensitive) path[i] else std.ascii.toLower(path[i]);
        if (a != b) return false;
    }
    return path.len == dir.len || dir[dir.len - 1] == '/' || path[dir.len] == '/';
}
pub fn outputDeclarationFileName(file_name: []const u8, out: *ByteBuf): bool {
    const exts: [4][]const u8 = [ ".mjs", ".cjs", ".jsx", ".js" ];
    const dts_exts: [4][]const u8 = [ ".d.mts", ".d.cts", ".d.ts", ".d.ts" ];
    let i: usize = 0;
    while (i < exts.len) : (i += 1) {
        const ext = exts[i];
        if (file_name.len > ext.len && bytesEql(file_name[file_name.len - ext.len..], ext)) {
            out.clear();
            out.appendSlice(file_name[0..file_name.len - ext.len]); out.appendSlice(dts_exts[i]);
            return true;
        }
    }
    return false;
}
pub fn bytesLess(a: []const u8, b: []const u8): bool {
    const n = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < n) : (i += 1) { if (a[i] != b[i]) return a[i] < b[i]; }
    return a.len < b.len;
}
// Host vtable callbacks bridging Checker / Files / Atoms / Hir
pub struct PublishHost {
    ctx: *!? = null, case_sensitive: bool = true, has_paths_option: bool = false, has_extension_rewrites: bool = false,
    strips_internal_declarations: bool = false, config_path: []const u8 = "", build_packages: []const []const u8 = [],
    generated_specifiers: []const GeneratedSpecifier = [], declaration_indent: usize? = null,
    file_name_fn: *const fn (*!?, FileId) []const u8, referenced_source_fn: *const fn (*!?, []const u8) ([]const u8)?,
    file_at_fn: *const fn (*!?, []const u8) FileId?, file_kind_fn: *const fn (*!?, FileId) FileKind,
    is_module_fn: *const fn (*!?, FileId) bool, is_commonjs_fn: *const fn (*!?, FileId) bool,
    is_lib_fn: *const fn (*!?, FileId) bool, is_from_external_lib_fn: *const fn (*!?, FileId) bool,
    is_in_node_modules_fn: *const fn (*!?, []const u8) bool, has_export_stars_fn: *const fn (*!?, FileId) bool,
    file_symbol_fn: *const fn (*!?, FileId) Sym, export_count_fn: *const fn (*!?, Sym) usize,
    export_lookup_fn: *const fn (*!?, Sym, Atom) Sym?, has_syntactic_default_fn: *const fn (*!?, Sym) bool,
    can_have_synthetic_default_fn: *const fn (*!?, FileId, Sym) bool, atom_lookup_fn: *const fn (*!?, []const u8) Atom?,
    atom_bytes_fn: *const fn (*!?, Atom) []const u8, is_symbol_name_fn: *const fn (*!?, Atom) bool,
    is_private_symbol_name_fn: *const fn (*!?, Atom) bool, try_find_ambient_module_fn: *const fn (*!?, Atom) Sym?,
    hir_fn: *const fn (*!?, FileId) HirFileView, package_json_dir_fn: *const fn (*!?, FileId) []const u8,
    package_json_str_fn: *const fn (*!?, FileId, []const u8) ([]const u8)?, package_json_has_dep_fn: *const fn (*!?, FileId, []const u8, []const u8) bool,
    rewrite_specifier_fn: *const fn (*!?, []const u8, []const u8, *ByteBuf) bool, mode_of_require_fn: *const fn (*!?, FileId) ResolutionMode,
    mode_of_import_fn: *const fn (*!?, FileId, ResolutionMode) ResolutionMode, module_of_specifier_with_fn: *const fn (*!?, FileId, Atom, ResolutionMode, []const ImportAttribute) Sym?,
    module_of_specifier_fn: *const fn (*!?, FileId, Atom) Sym?, has_module_attributes_fn: *const fn (*!?, Sym) bool,
    is_shorthand_ambient_fn: *const fn (*!?, Sym) bool, import_target_fn: *const fn (*!?, FileId, Atom, ResolutionMode) FileId?,
    try_node_module_name_fn: *const fn (*!?, []const u8, FileId, ResolutionMode, *ByteBuf) bool, untyped_import_fn: *const fn (*!?, FileId, Atom) UntypedImportInfo?,
    content_mapped_fn: *const fn (*!?, FileId) bool, source_from_reference_fn: *const fn (*!?, FileId, []const u8) FileId?,
    emitted_reference_path_fn: *const fn (*!?, FileId, FileId, *ByteBuf) void, decls_of_fn: *const fn (*!?, Sym) []const DeclEntry,
    module_block_name_fn: *const fn (*!?, FileId, ModuleId) Atom?, module_block_stmts_fn: *const fn (*!?, FileId, ModuleId) []const StmtId,
    attributes_type_literal_fn: *const fn (*!?, Sym) ([]const u8)?, resolve_external_module_sym_fn: *const fn (*!?, Sym) Sym,
    type_of_alias_target_fn: *const fn (*!?, Sym) TypeId, print_type_node_fn: *const fn (*!?, TypeId, FileId, ScopeId, u32, *ByteBuf) void,
    global_lookup_fn: *const fn (*!?, Atom) Sym?, sym_flags_fn: *const fn (*!?, Sym) u64,
    sym_flags_ex_fn: *const fn (*!?, Sym) u64, should_strip_internal_fn: *const fn (*!?, FileId, u32) bool,
    exports_of_module_fn: *const fn (*!?, Sym) []const FileSymExport, each_export_fn: *const fn (*!?, Sym) []const FileSymExport,
    is_type_only_star_export_fn: *const fn (*!?, Sym, Atom) bool, module_value_fn: *const fn (*!?, Sym) Sym,
    type_flags_fn: *const fn (*!?, TypeId) u32, is_class_instance_type_fn: *const fn (*!?, TypeId) bool,
    is_array_or_tuple_fn: *const fn (*!?, TypeId) bool, reduced_object_props_fn: *const fn (*!?, TypeId) []const Atom,
    fn filePath(file: FileId): []const u8 { return _.file_name_fn(_.ctx, file); }
    fn sourcePath(file: FileId): []const u8 {
        const path = _.filePath(file);
        if (src := _.referenced_source_fn(_.ctx, path)) return src;
        return path;
    }
    fn configPath(): []const u8 { return _.config_path; }
    fn fileAt(path: []const u8): FileId? { return _.file_at_fn(_.ctx, path); }
    fn isModuleAt(path: []const u8): bool { if (f := _.fileAt(path)) return _.is_module_fn(_.ctx, f); return false; }
    fn hasExportsAt(path: []const u8): bool {
        if (f := _.fileAt(path)) {
            if (!_.is_module_fn(_.ctx, f)) return false;
            return _.has_export_stars_fn(_.ctx, f) || _.export_count_fn(_.ctx, _.file_symbol_fn(_.ctx, f)) > 0;
        }
        return false;
    }
    fn isAmbientModule(name: []const u8): bool {
        if (atom := _.atom_lookup_fn(_.ctx, name)) { return _.try_find_ambient_module_fn(_.ctx, atom) != null; }
        return false;
    }
    fn fileText(file: FileId): ([]const u8)? {
        const kind = _.file_kind_fn(_.ctx, file);
        const is_own = kind == .Declaration && !_.is_lib_fn(_.ctx, file) && bytesEql(_.sourcePath(file), _.filePath(file));
        if (!is_own) return null;
        return _.hir_fn(_.ctx, file).text;
    }
    fn isInstalled(file: FileId): bool {
        const path = _.filePath(file);
        const kind = _.file_kind_fn(_.ctx, file);
        const ext = _.is_from_external_lib_fn(_.ctx, file);
        if (_.is_in_node_modules_fn(_.ctx, path)) { return ext || kind == .Declaration || kind == .Json; }
        if (!ext) return false;
        if (pkg_name := _.package_json_str_fn(_.ctx, file, "name")) {
            for (bp of _.build_packages) { if (bytesEql(bp, pkg_name)) return false; }
        }
        return true;
    }
    fn isItsOwnDefault(*_, file: FileId, imported: DeclaredImport): bool {
        let mod_sym = Sym{};
        switch (imported) {
            .File => |target| {
                if (!_.is_module_fn(_.ctx, target)) return false;
                mod_sym = _.file_symbol_fn(_.ctx, target);
                if (_.file_kind_fn(_.ctx, target) != .Declaration) {
                    if (def := _.export_lookup_fn(_.ctx, mod_sym, ATOM_DEFAULT)) { if (_.has_syntactic_default_fn(_.ctx, def)) return false; }
                }
            }
            .Ambient => |info| { mod_sym = info.module; }
            .Json => { return true; }
            else => { return false; }
        }
        return _.can_have_synthetic_default_fn(_.ctx, file, mod_sym);
    }
    fn subpathOfOwnPackage(file: FileId, specifier: []const u8): ([]const u8)? {
        const sp = splitPackageName(specifier);
        if (own_name := _.package_json_str_fn(_.ctx, file, "name")) { if (bytesEql(own_name, sp.name)) return sp.subpath; }
        return null;
    }
    fn fileOfOwnPackage(file: FileId, specifier: []const u8): FileId? {
        const opt_sub = _.subpathOfOwnPackage(file, specifier);
        if (opt_sub == null) return null;
        const subpath = opt_sub.?;
        const pkg_dir = _.package_json_dir_fn(_.ctx, file);
        let joined = ByteBuf{};
        if (subpath.len == 0) {
            const type_fields: [2][]const u8 = [ "types", "typings" ];
            for (tf of type_fields) {
                if (val := _.package_json_str_fn(_.ctx, file, tf)) { joinPath(pkg_dir, val, *joined); if (f := _.fileAt(joined.slice())) return f; }
            }
        }
        const endings: [2][]const u8 = [ ".d.ts", "/index.d.ts" ];
        let rel = ByteBuf{};
        for (end_str of endings) {
            rel.clear();
            rel.appendSlice("./"); rel.appendSlice(subpath); rel.appendSlice(end_str);
            joinPath(pkg_dir, rel.slice(), *joined);
            if (f := _.fileAt(joined.slice())) return f;
        }
        return null;
    }
    fn namesADependency(file: FileId, specifier: []const u8): bool {
        const fields: [3][]const u8 = [ "dependencies", "peerDependencies", "optionalDependencies" ];
        const pkg_name = splitPackageName(specifier).name;
        let types_name = ByteBuf.fromSlice("@types/");
        mangleScoped(pkg_name, *types_name);
        for (field of fields) {
            if (_.package_json_has_dep_fn(_.ctx, file, field, pkg_name)) return true;
            if (_.package_json_has_dep_fn(_.ctx, file, field, types_name.slice())) return true;
        }
        return false;
    }
    fn rewrittenSpecifiers(file: FileId, pool: *BytePool): List<RewrittenPair> {
        let out = List<RewrittenPair>{};
        if (!_.has_extension_rewrites) return out;
        const importing_file = _.filePath(file);
        const hir = _.hir_fn(_.ctx, file);
        let tmp = ByteBuf{};
        for (u of hir.specifier_uses) {
            const text = _.atom_bytes_fn(_.ctx, u.spec);
            tmp.clear();
            if (_.rewrite_specifier_fn(_.ctx, importing_file, text, *tmp)) {
                out.push(RewrittenPair{ rewritten: pool.intern(tmp.slice()), original: pool.intern(text), });
            }
        }
        for (gen of _.generated_specifiers) {
            if (gen.file != file) continue;
            tmp.clear();
            if (_.rewrite_specifier_fn(_.ctx, importing_file, gen.text, *tmp)) {
                out.push(RewrittenPair{ rewritten: pool.intern(tmp.slice()), original: pool.intern(gen.text), });
            }
        }
        // Insertion sort & dedup
        let s = out.sliceMut();
        let i: usize = 1;
        while (i < s.len) : (i += 1) {
            const cur = s[i];
            let j: usize = i;
            while (j > 0) : (j -= 1) {
                const pa = pool.get(s[j - 1].rewritten);
                const pb = pool.get(cur.rewritten);
                const less = bytesLess(pb, pa) || (bytesEql(pb, pa) && bytesLess(pool.get(cur.original), pool.get(s[j - 1].original)));
                if (!less) break;
                s[j] = s[j - 1];
            }
            s[j] = cur;
        }
        let write_idx: usize = 0;
        let k: usize = 0;
        while (k < s.len) : (k += 1) {
            if (write_idx == 0 || !bytesEql(pool.get(s[write_idx - 1].rewritten), pool.get(s[k].rewritten)) || !bytesEql(pool.get(s[write_idx - 1].original), pool.get(s[k].original))) {
                s[write_idx] = s[k];
                write_idx += 1;
            }
        }
        out.len_val = write_idx;
        return out;
    }
    fn collectAmbientBlocks(module: Sym): List<AmbientBlock> {
        let blocks = List<AmbientBlock>{};
        const decls = _.decls_of_fn(_.ctx, module);
        for (d of decls) {
            if (!d.is_module_decl) continue;
            if (name_atom := _.module_block_name_fn(_.ctx, d.file, d.module_id)) {
                const name = _.atom_bytes_fn(_.ctx, name_atom);
                if (bytesContainsChar(name, '*') || !_.is_module_fn(_.ctx, d.file)) {
                    blocks.push(AmbientBlock{ file: d.file, block: d.module_id, name: name });
                }
            }
        }
        return blocks;
    }
    fn classifyAmbient(module: Sym, kind: SpecifierKind, is_external: bool, is_bundled: bool): DeclaredImport? {
        let blocks = _.collectAmbientBlocks(module);
        if (blocks.isEmpty()) return null;
        const first_name = blocks.slice()[0].name;
        const has_star = bytesContainsChar(first_name, '*');
        let stays = false;
        if (has_star) {
            let all_installed = true;
            for (b of blocks.slice()) {
                if (!_.isInstalled(b.file)) { all_installed = false; break; }
            }
            stays = is_external || (!is_bundled && all_installed);
        } else {
            for (b of blocks.slice()) {
                if (_.isInstalled(b.file)) { stays = true; break; }
            }
        }
        if (kind == .SideEffect) {
            if (has_star) return DeclaredImport{ .Unresolved = {} };
            return null;
        }
        if (stays) return DeclaredImport{ .Package = null };
        if (_.is_shorthand_ambient_fn(_.ctx, module)) return DeclaredImport{ .Unresolved = {} };
        return DeclaredImport{ .Ambient = AmbientInfo{ module: module, name: first_name } };
    }
    fn resolveDeclaredImport(
        file: FileId, owner: FileId, specifier: []const u8, raw_attrs: []const AttrPair, kind: SpecifierKind,
        specified_mode: ResolutionMode, linkage: Linkage?,
    ): DeclaredImport {
        const mode = if (kind == .Require) _.mode_of_require_fn(_.ctx, file) else _.mode_of_import_fn(_.ctx, file, specified_mode);
        const atom = _.atom_lookup_fn(_.ctx, specifier) ?? ATOM_NONE;
        const is_local = isRelative(specifier) || bytesHasPrefix(specifier, "#");
        const is_bundled = is_local || (linkage != null && linkage.? == .Bundled);
        const is_dependency = !is_local && _.namesADependency(owner, specifier);
        const without_file_unresolved = is_bundled && (!is_dependency || kind == .SideEffect);
        const is_left_out_ext = (linkage != null && linkage.? == .External) && !isRelative(specifier);
        let attrs = List<ImportAttribute>{};
        if (!is_left_out_ext || kind == .SideEffect) {
            for (pair of raw_attrs) {
                if (na := _.atom_lookup_fn(_.ctx, pair.name)) {
                    attrs.push(ImportAttribute{ name: na, value: _.atom_lookup_fn(_.ctx, pair.value) });
                }
            }
        }
        const is_external = !is_local && (linkage != null && linkage.? == .External) && _.subpathOfOwnPackage(owner, specifier) == null;
        // TypeScript prefers `declare module "*" with { type: "text" }` to the file itself.
        if (!attrs.isEmpty() && kind != .SideEffect) {
            if (m := _.module_of_specifier_with_fn(_.ctx, file, atom, mode, attrs.slice())) {
                if (_.has_module_attributes_fn(_.ctx, m)) { if (amb := _.classifyAmbient(m, kind, is_external, is_bundled)) return amb; }
            }
        }
        if (amb_sym := _.try_find_ambient_module_fn(_.ctx, atom)) {
            if (amb := _.classifyAmbient(amb_sym, kind, is_external, is_bundled)) return amb;
            return if (without_file_unresolved) DeclaredImport{ .Unresolved = {} } else DeclaredImport{ .Package = null };
        }
        const modes: [4]ResolutionMode = [ mode, .Import, .Require, .None ];
        let target: FileId? = null;
        for (m of modes) {
            if (f := _.import_target_fn(_.ctx, file, atom, m)) { target = f; break; }
        }
        if (target == null) {
            let best_pref: usize = 99;
            for (gen of _.generated_specifiers) {
                if (gen.file != file || !bytesEql(gen.text, specifier)) continue;
                if (gt := gen.target) {
                    let pref: usize = 99;
                    let mi: usize = 0;
                    while (mi < modes.len) : (mi += 1) {
                        if (modes[mi] == gen.mode) { pref = mi; break; }
                    }
                    if (pref < best_pref) { best_pref = pref; target = gt; }
                }
            }
        }
        if (own_pkg := _.fileOfOwnPackage(file, specifier)) {
            let allow_own = true;
            if (t := target) allow_own = _.fileText(t) != null;
            if (allow_own) target = own_pkg;
        }
        if (target == null) {
            if (m := _.module_of_specifier_with_fn(_.ctx, file, atom, mode, attrs.slice())) {
                if (amb := _.classifyAmbient(m, kind, is_external, is_bundled)) return amb;
            }
            return if (without_file_unresolved) DeclaredImport{ .Unresolved = {} } else DeclaredImport{ .Package = null };
        }
        const resolved_target = target.?;
        if (is_external) return DeclaredImport{ .Package = null };
        const target_kind = _.file_kind_fn(_.ctx, resolved_target);
        let as_file = DeclaredImport{ .Unresolved = {} };
        if (target_kind == .Json) {
            if (kind == .SideEffect) {
                as_file = DeclaredImport{ .Unresolved = {} };
            } else {
                as_file = DeclaredImport{ .Json = _.file_symbol_fn(_.ctx, resolved_target) };
            }
        } else {
            let final_id = resolved_target;
            if (target_kind.isJs()) {
                let beside = ByteBuf{};
                if (outputDeclarationFileName(_.filePath(resolved_target), *beside)) {
                    if (_.isModuleAt(beside.slice())) { if (bf := _.fileAt(beside.slice())) final_id = bf; }
                }
            }
            as_file = DeclaredImport{ .File = final_id };
        }
        if (!_.isInstalled(resolved_target)) return as_file;
        if (is_dependency && !_.has_paths_option) return DeclaredImport{ .Package = null };
        let node_name = ByteBuf{};
        const has_name = _.try_node_module_name_fn(_.ctx, _.filePath(resolved_target), file, mode, *node_name) && !node_name.isEmpty()
            && !bytesContains(node_name.slice(), "/node_modules/");
        const name_is_dep = has_name && _.namesADependency(owner, node_name.slice());
        const is_left_out = !is_dependency && (is_bundled || _.isInstalled(file)) && !name_is_dep;
        if (is_left_out) return as_file;
        if (has_name) {
            if (!bytesEql(splitPackageName(node_name.slice()).name, splitPackageName(specifier).name)) {
                return DeclaredImport{ .Package = move node_name };
            }
        }
        return DeclaredImport{ .Package = null };
    }
    fn whyUntyped(file: FileId, specifier: []const u8): Untyped {
        const atom = _.atom_lookup_fn(_.ctx, specifier) ?? ATOM_NONE;
        if (amb := _.module_of_specifier_fn(_.ctx, file, atom)) {
            if (_.is_shorthand_ambient_fn(_.ctx, amb)) {
                let blocks = _.collectAmbientBlocks(amb);
                if (!blocks.isEmpty()) {
                    const first = blocks.slice()[0];
                    if (_.isInstalled(first.file)) return Untyped{ .InstalledShorthand = {} };
                    return Untyped{ .Shorthand = ShorthandInfo{
                        path: ByteBuf.fromSlice(_.filePath(first.file)), name: ByteBuf.fromSlice(first.name),
                    } };
                }
            }
        }
        const opt_info = _.untyped_import_fn(_.ctx, file, atom);
        if (opt_info == null) return Untyped{ .Unknown = {} };
        const info = opt_info.?;
        const path = _.atom_bytes_fn(_.ctx, info.path);
        const dir = _.package_json_dir_fn(_.ctx, file);
        const own_name = _.package_json_str_fn(_.ctx, file, "name");
        let pkg_matches_own = info.package == null;
        if (pkg_atom := info.package) {
            if (on := own_name) { pkg_matches_own = bytesEql(_.atom_bytes_fn(_.ctx, pkg_atom), on); }
        }
        const is_own = pkg_matches_own && !_.is_in_node_modules_fn(_.ctx, path)
            && (isRelative(specifier) || containsPath(dir, path, _.case_sensitive));
        if (is_own) return Untyped{ .Source = ByteBuf.fromSlice(path) };
        if (pkg_atom := info.package) {
            const pkg_bytes = _.atom_bytes_fn(_.ctx, pkg_atom);
            if (bytesEql(pkg_bytes, splitPackageName(specifier).name)) return Untyped{ .Package = {} };
        }
        return Untyped{ .Unknown = {} };
    }
    fn findSpecifier(file: FileId, specifier: []const u8, positions_out: *List<u32>): []const u8 {
        const hir = _.hir_fn(_.ctx, file);
        const is_written = !_.content_mapped_fn(_.ctx, file);
        if (is_written) {
            for (u of hir.specifier_uses) {
                if (bytesEql(_.atom_bytes_fn(_.ctx, u.spec), specifier)) { positions_out.push(u.pos); }
            }
        }
        return hir.text;
    }
    fn resolveDeclaredReference(file: FileId, kind: ReferenceKind, reference: []const u8): FileId? {
        const is_decl = _.file_kind_fn(_.ctx, file) == .Declaration;
        let target: FileId? = null;
        if (kind == .Path && !is_decl) {
            const hir = _.hir_fn(_.ctx, file);
            let emitted = ByteBuf{};
            for (ref_entry of hir.references) {
                if (ref_entry.kind != .Path) continue;
                const raw = _.atom_bytes_fn(_.ctx, ref_entry.target);
                if (cand := _.source_from_reference_fn(_.ctx, file, raw)) {
                    emitted.clear();
                    _.emitted_reference_path_fn(_.ctx, file, cand, *emitted);
                    if (bytesEql(emitted.slice(), reference)) { target = cand; break; }
                }
            }
        } else if (kind == .Path) { target = _.source_from_reference_fn(_.ctx, file, reference); } else if (kind == .Types && isRelative(reference)) {
            if (cand := _.source_from_reference_fn(_.ctx, file, reference)) { if (_.file_kind_fn(_.ctx, cand) == .Declaration) target = cand; }
        }
        if (t := target) { if (!_.isInstalled(t) || _.isInstalled(file)) return t; }
        return null;
    }
    fn isAugmentedMatch(module: Sym): bool { let blocks = _.collectAmbientBlocks(module); return _.decls_of_fn(_.ctx, module).len > blocks.len_val; }
    fn attributesOfPattern(module: Sym): []const u8 { return _.attributes_type_literal_fn(_.ctx, module) ?? ""; }
    fn hasExportDeclsInBlock(file: FileId, block: ModuleId): bool {
        const hir = _.hir_fn(_.ctx, file);
        const stmts = _.module_block_stmts_fn(_.ctx, file, block);
        return hasExportDeclarations(hir, stmts);
    }
    fn describeModule(*_, module: Sym, pool: *BytePool, parts_out: *List<FilePart>): bool {
        if (_.file_kind_fn(_.ctx, module.file) == .Json) {
            const val_sym = _.resolve_external_module_sym_fn(_.ctx, module);
            const ty = _.type_of_alias_target_fn(_.ctx, val_sym);
            const flags = DECLARATION_EMIT_NODE_BUILDER_FLAGS | IGNORE_ERRORS | ANY_LENGTH;
            _.declaration_indent = 0;
            let ty_buf = ByteBuf{};
            _.print_type_node_fn(_.ctx, ty, module.file, 0, flags, *ty_buf);
            _.declaration_indent = null;
            let text = ByteBuf.fromSlice("declare const value: ");
            text.appendSlice(ty_buf.slice());
            text.appendSlice(";\nexport = value;\n");
            parts_out.push(FilePart{ file: module.file, text: pool.intern(text.slice()) });
            return true;
        }
        let blocks = _.collectAmbientBlocks(module);
        let export_assign_idx: usize? = null;
        let bi: usize = 0;
        while (bi < blocks.len_val) : (bi += 1) {
            const b = blocks.slice()[bi];
            const hir = _.hir_fn(_.ctx, b.file);
            for (sid of _.module_block_stmts_fn(_.ctx, b.file, b.block)) {
                if (hir.stmts[sid].kind == .ExportAssign) { export_assign_idx = bi; break; }
            }
            if (export_assign_idx != null) break;
        }
        if (only_idx := export_assign_idx) {
            const only = blocks.slice()[only_idx];
            let bj: usize = 0;
            while (bj < blocks.len_val) : (bj += 1) {
                const b = blocks.slice()[bj];
                if (b.file == only.file && b.block == only.block) continue;
                const hir = _.hir_fn(_.ctx, b.file);
                for (sid of _.module_block_stmts_fn(_.ctx, b.file, b.block)) {
                    let decls = namesDeclaredBy(hir, sid);
                    for (dn of decls.slice()) {
                        if (dn.name != ATOM_DEFAULT && (dn.includes & (SYM_TYPE | SYM_NAMESPACE)) != 0) { return false; }
                    }
                }
            }
            blocks.sliceMut()[0] = only;
            blocks.len_val = 1;
        }
        let copied = List<Copied>{};
        let taken_atoms = List<Atom>{};
        let declared = List<Declared>{};
        let dropped = List<Declared>{};
        let idx: usize = 0;
        while (idx < blocks.len_val) : (idx += 1) {
            const b = blocks.slice()[idx];
            const hir = _.hir_fn(_.ctx, b.file);
            const stmts = _.module_block_stmts_fn(_.ctx, b.file, b.block);
            const by_earlier = declared.len_val;
            const exports_all = !hasExportDeclarations(hir, stmts);
            for (sid of stmts) {
                let names = _.namesDeclaredByStmt(b.file, sid, idx, exports_all, pool);
                let taken_local = List<Declared>{};
                let new_local = List<Declared>{};
                for (dn of names.slice()) {
                    let is_taken = false;
                    let ei: usize = 0;
                    while (ei < by_earlier) : (ei += 1) {
                        const prev = declared.slice()[ei];
                        if (prev.name == dn.name && (prev.is_private || dn.is_private || (prev.includes & dn.excludes) != 0)) { is_taken = true; break; }
                    }
                    if (is_taken) { taken_local.push(dn); } else { new_local.push(dn); }
                }
                const is_import = hir.stmts[sid].kind == .Import;
                let has_overload = false;
                for (nn of new_local.slice()) {
                    if (nn.includes == SYM_FUNCTION) {
                        let ei: usize = 0;
                        while (ei < by_earlier) : (ei += 1) {
                            const prev = declared.slice()[ei];
                            if (prev.name == nn.name && prev.includes == nn.includes) { has_overload = true; break; }
                        }
                    }
                    if (has_overload) break;
                }
                if ((!taken_local.isEmpty() && !new_local.isEmpty() && !is_import) || has_overload) { return false; }
                if (taken_local.isEmpty() || !new_local.isEmpty()) {
                    declared.appendSlice(new_local.slice());
                    const t_start = taken_atoms.len_val;
                    for (tl of taken_local.slice()) taken_atoms.push(tl.name);
                    copied.push(Copied{
                        file: b.file, statement: sid, block: idx, is_exported: exports_all, taken_start: t_start,
                        taken_len: taken_local.len_val,
                    });
                }
                dropped.appendSlice(taken_local.slice());
            }
        }
        // Verify dropped exports and all used names have consistent meaning across blocks.
        let check_list = List<UsedName>{};
        for (dr of dropped.slice()) {
            if (!dr.is_private) check_list.push(UsedName{ block: dr.block, name: dr.name });
        }
        for (cp_item of copied.slice()) {
            const hir = _.hir_fn(_.ctx, cp_item.file);
            const st = hir.stmts[cp_item.statement];
            let used = namesUsedIn(hir, hir.text, st.start, st.loc.end);
            for (u of used.slice()) check_list.push(UsedName{ block: cp_item.block, name: u });
        }
        for (item of check_list.slice()) {
            let own: Declared? = null;
            for (dr of dropped.slice()) {
                if (dr.block == item.block && dr.name == item.name) { own = dr; break; }
            }
            for (other of declared.slice()) {
                if (other.block == item.block || other.name != item.name) continue;
                let ok = !other.is_private;
                if (o := own) { ok = (!o.is_private && !other.is_private) || bytesEql(pool.get(o.meaning), pool.get(other.meaning)); }
                if (!ok) return false;
            }
        }
        _.writeInParts(copied.slice(), taken_atoms.slice(), pool, parts_out);
        let any_export_decls = false;
        for (b of blocks.slice()) {
            if (_.hasExportDeclsInBlock(b.file, b.block)) { any_export_decls = true; break; }
        }
        if (!any_export_decls) {
            parts_out.push(FilePart{ file: module.file, text: pool.intern("export {};\n") });
        }
        return true;
    }
    fn namesDeclaredByStmt(file: FileId, statement: StmtId, block: usize, exports_all: bool, pool: *BytePool,): List<Declared> {
        const hir = _.hir_fn(_.ctx, file);
        const st = hir.stmts[statement];
        let raw = namesDeclaredBy(hir, statement);
        let out = List<Declared>{};
        let meaning_buf = ByteBuf{};
        for (dn of raw.slice()) {
            let is_priv = false;
            if (dn.name == ATOM_DEFAULT) { is_priv = false; } else if (st.kind == .ExportNamed || st.kind == .ExportStar) { is_priv = false; } else if ((st.modifiers & FLAG_EXPORT) != 0) { is_priv = (st.modifiers & FLAG_DEFAULT) != 0; } else if (st.kind == .Import || st.kind == .ImportEquals) {
                is_priv = true;
            } else { is_priv = !exports_all; }
            meaning_buf.clear();
            if (st.kind == .Import && st.import_index != ID_NONE) {
                const imp = hir.imports[st.import_index];
                let imported_bytes: []const u8 = "default";
                let found_named = false;
                for (nm of imp.named) {
                    if (nm.local == dn.name) {
                        imported_bytes = _.atom_bytes_fn(_.ctx, nm.imported);
                        found_named = true;
                        break;
                    }
                }
                if (!found_named && dn.name == imp.namespace) imported_bytes = "*";
                meaning_buf.appendSlice(imported_bytes);
                meaning_buf.appendSlice(" from ");
                meaning_buf.appendSlice(_.atom_bytes_fn(_.ctx, imp.spec));
            } else if (st.start <= st.loc.end && @as(usize, st.loc.end) <= hir.text.len) {
                meaning_buf.appendSlice(hir.text[@as(usize, st.start)..@as(usize, st.loc.end)]);
            }
            out.push(Declared{
                name: dn.name, includes: dn.includes, excludes: dn.excludes, block: block, is_private: is_priv,
                meaning: pool.intern(meaning_buf.slice()),
            });
        }
        return out;
    }
    fn writeInParts(copied: []const Copied, taken_atoms: []const Atom, pool: *BytePool, parts_out: *List<FilePart>) {
        let i: usize = 0;
        let buf = ByteBuf{};
        while (i < copied.len) {
            const file = copied[i].file;
            buf.clear();
            while (i < copied.len && copied[i].file == file) : (i += 1) {
                const item = copied[i];
                const taken = taken_atoms[item.taken_start..item.taken_start + item.taken_len];
                _.writeAtTopLevel(item, taken, *buf);
            }
            parts_out.push(FilePart{ file: file, text: pool.intern(buf.slice()) });
        }
    }
    fn globalsNamedBy(
        parsed: HirFileView, text: []const u8,
        local_atom_bytes: *const fn (*!?, Atom) []const u8,
        local_ctx: *!?, from_files: []const FileId, own_file: FileId?,
    ): List<NamedGlobal> {
        let declared = List<DeclaredName>{};
        for (sid of parsed.top_level_stmts) { let dn = namesDeclaredBy(parsed, sid); declared.appendSlice(dn.slice()); }
        let used = namesUsedIn(parsed, text, 0, 0xFFFF_FFFF);
        // Sort by atom bytes & dedup
        let us = used.sliceMut();
        let i: usize = 1;
        while (i < us.len) : (i += 1) {
            const cur = us[i];
            const cur_b = local_atom_bytes(local_ctx, cur);
            let j: usize = i;
            while (j > 0 && bytesLess(cur_b, local_atom_bytes(local_ctx, us[j - 1]))) : (j -= 1) { us[j] = us[j - 1]; }
            us[j] = cur;
        }
        let w: usize = 0;
        let k: usize = 0;
        while (k < us.len) : (k += 1) {
            if (w == 0 || us[w - 1] != us[k]) { us[w] = us[k]; w += 1; }
        }
        used.len_val = w;
        let named = List<NamedGlobal>{};
        const meanings: [3]u64 = [ SYM_VALUE, SYM_TYPE, SYM_NAMESPACE ];
        for (u of used.slice()) {
            const name_atom = _.atom_lookup_fn(_.ctx, local_atom_bytes(local_ctx, u)) ?? ATOM_NONE;
            const opt_global = _.global_lookup_fn(_.ctx, name_atom);
            if (opt_global == null) continue;
            const global_sym = opt_global.?;
            const g_flags = _.sym_flags_fn(_.ctx, global_sym);
            let hidden = false;
            for (loc of declared.slice()) {
                if (loc.name != u) continue;
                for (m of meanings) {
                    if ((loc.includes & m) != 0 && (g_flags & m) != 0) { hidden = true; break; }
                }
                if (hidden) break;
            }
            if (hidden) continue;
            const decls = _.decls_of_fn(_.ctx, global_sym);
            let elsewhere = false;
            for (d of decls) {
                if (_.is_lib_fn(_.ctx, d.file)) { elsewhere = true; break; }
                if (_.isInstalled(d.file)) {
                    let in_from = false;
                    for (ff of from_files) {
                        if (ff == d.file) { in_from = true; break; }
                    }
                    if (!in_from) { elsewhere = true; break; }
                }
            }
            if (elsewhere) continue;
            let is_locally_declared = false;
            for (loc of declared.slice()) {
                if (loc.name == u) { is_locally_declared = true; break; }
            }
            let emitted_import = false;
            if (parsed.has_module_syntax && !is_locally_declared) {
                let g_stmts = List<FileDeclPair>{};
                if (_.statementsOfGlobal(global_sym, *g_stmts) && !g_stmts.isEmpty()) {
                    named.push(NamedGlobal{ .Import = NamedGlobalImport{
                        file: g_stmts.slice()[0].file,
                        name: _.atom_bytes_fn(_.ctx, name_atom),
                    } });
                    emitted_import = true;
                }
            }
            if (!emitted_import) {
                for (d of decls) {
                    if (own_file != null && own_file.? == d.file) continue;
                    if (!_.hir_fn(_.ctx, d.file).is_js) {
                        named.push(NamedGlobal{ .Reference = d.file });
                    }
                }
            }
        }
        return named;
    }
    fn describeGlobals(file: FileId, pool: *BytePool, parts_out: *List<FilePart>) {
        const hir = _.hir_fn(_.ctx, file);
        let copied = List<Copied>{};
        let g_stmts = List<FileDeclPair>{};
        for (sid of hir.top_level_stmts) {
            let decls = namesDeclaredBy(hir, sid);
            for (dn of decls.slice()) {
                if (global_sym := _.global_lookup_fn(_.ctx, dn.name)) {
                    g_stmts.clear();
                    if (!_.statementsOfGlobal(global_sym, *g_stmts) || g_stmts.isEmpty()) continue;
                    if (g_stmts.slice()[0].file != file) continue;
                    for (pair of g_stmts.slice()) {
                        let dup = false;
                        for (c of copied.slice()) {
                            if (c.file == pair.file && c.statement == pair.statement) { dup = true; break; }
                        }
                        if (!dup) {
                            copied.push(Copied{
                                file: pair.file, statement: pair.statement, block: 0, is_exported: true, taken_start: 0, taken_len: 0,
                            });
                        }
                    }
                }
            }
        }
        let empty_atoms: [0]Atom = undefined;
        _.writeInParts(copied.slice(), empty_atoms[0..0], pool, parts_out);
    }
    fn statementsOfGlobal(global_sym: Sym, out: *List<FileDeclPair>): bool {
        const decls = _.decls_of_fn(_.ctx, global_sym);
        if (decls.len == 0) return true;
        const first_file = decls[0].file;
        for (d of decls) {
            if (d.file != first_file && _.isInstalled(d.file)) return false;
            const opt_stmt = _.ambientStatementOf(d.file, d);
            if (opt_stmt == null) return false;
            out.push(FileDeclPair{ file: d.file, statement: opt_stmt.? });
        }
        return true;
    }
    fn ambientStatementOf(file: FileId, d: DeclEntry): StmtId? {
        const hir = _.hir_fn(_.ctx, file);
        if (hir.is_js) return null;
        for (sid of hir.top_level_stmts) {
            const st = hir.stmts[sid];
            if (d.start_pos >= st.start && d.start_pos < st.loc.end) {
                let is_ambient = false;
                if (st.kind == .Interface || st.kind == .TypeAlias) { is_ambient = true; } else if (st.kind == .Module && !st.module_is_ident) {
                    is_ambient = false;
                } else { is_ambient = (st.modifiers & FLAG_AMBIENT) != 0; }
                return if (is_ambient) sid else null;
            }
        }
        return null;
    }
    fn writeAtTopLevel(copied: Copied, taken: []const Atom, out: *ByteBuf) {
        const hir = _.hir_fn(_.ctx, copied.file);
        const st = hir.stmts[copied.statement];
        // Emit leading trivia lines excluding triple-slash and shebang.
        if (st.loc.pos < st.start && @as(usize, st.start) <= hir.text.len) {
            const trivia = hir.text[@as(usize, st.loc.pos)..@as(usize, st.start)];
            let pos: usize = 0;
            while (pos <= trivia.len) {
                let nl = pos;
                while (nl < trivia.len && trivia[nl] != '\n') : (nl += 1) {}
                const line = trimAscii(trivia[pos..nl]);
                if (line.len > 0 && !bytesHasPrefix(line, "/// <") && !bytesHasPrefix(line, "#!")) {
                    if (line[0] == '*') out.push(' ');
                    out.appendSlice(line); out.push('\n');
                }
                if (nl == trivia.len) break;
                pos = nl + 1;
            }
        }
        if (st.kind == .Import && taken.len > 0 && st.import_index != ID_NONE) {
            const imp = hir.imports[st.import_index];
            let named_buf = ByteBuf{};
            for (nm of imp.named) {
                if (nm.local == ATOM_NONE || containsAtom(taken, nm.local)) continue;
                if (!named_buf.isEmpty()) named_buf.appendSlice(", ");
                if (nm.start <= nm.end && @as(usize, nm.end) <= hir.text.len) {
                    named_buf.appendSlice(hir.text[@as(usize, nm.start)..@as(usize, nm.end)]);
                }
            }
            out.appendSlice(if (imp.type_only) "import type " else "import ");
            let wrote_any = false;
            if (imp.default_name != ATOM_NONE && !containsAtom(taken, imp.default_name)) {
                out.appendSlice(_.atom_bytes_fn(_.ctx, imp.default_name));
                wrote_any = true;
            }
            if (imp.namespace != ATOM_NONE && !containsAtom(taken, imp.namespace)) {
                if (wrote_any) out.appendSlice(", ");
                out.appendSlice("* as "); out.appendSlice(_.atom_bytes_fn(_.ctx, imp.namespace));
                wrote_any = true;
            }
            if (!named_buf.isEmpty()) {
                if (wrote_any) out.appendSlice(", ");
                out.appendSlice("{ "); out.appendSlice(named_buf.slice()); out.appendSlice(" }");
            }
            if (imp.clause_end <= st.loc.end && @as(usize, st.loc.end) <= hir.text.len) {
                out.appendSlice(hir.text[@as(usize, imp.clause_end)..@as(usize, st.loc.end)]);
            }
            out.push('\n');
            return;
        }
        const is_named = if (st.kind == .Module) st.module_is_ident else true;
        const is_decl_kind = st.kind == .Var || st.kind == .Fn || st.kind == .Class
            || st.kind == .Interface || st.kind == .TypeAlias || st.kind == .Enum || st.kind == .Module;
        if (is_decl_kind && (st.modifiers & FLAG_EXPORT) == 0) {
            if (copied.is_exported && is_named) { out.appendSlice("export "); } else if ((st.modifiers & FLAG_AMBIENT) == 0) { out.appendSlice("declare "); }
        }
        if (st.start <= st.loc.end && @as(usize, st.loc.end) <= hir.text.len) {
            out.appendSlice(hir.text[@as(usize, st.start)..@as(usize, st.loc.end)]);
        }
        out.push('\n');
    }
    fn propertiesAssignedAt(*_, path: []const u8, pool: *BytePool, names_out: *List<ByteSpan>): bool {
        const opt_file = _.fileAt(path);
        if (opt_file == null) return false;
        const file = opt_file.?;
        if (!_.is_commonjs_fn(_.ctx, file)) return false;
        const value = _.resolve_external_module_sym_fn(_.ctx, _.file_symbol_fn(_.ctx, file));
        const ty = _.type_of_alias_target_fn(_.ctx, value);
        if ((_.type_flags_fn(_.ctx, ty) & TF_ANY) != 0) return false;
        let exports = _.declaredExports(file, pool);
        for (ex of exports.slice()) names_out.push(ex.name);
        return true;
    }
    fn hasExportAssignment(imported: DeclaredImport): bool {
        let mod_sym = Sym{};
        switch (imported) {
            .File => |f| { if (!_.is_module_fn(_.ctx, f)) return false; mod_sym = _.file_symbol_fn(_.ctx, f); }
            .Ambient => |info| { mod_sym = info.module; }
            .Json => { return true; }
            else => { return false; }
        }
        return _.export_lookup_fn(_.ctx, mod_sym, ATOM_EXPORT_EQUALS) != null;
    }
    fn isStripped(symbol: Sym): bool {
        if (!_.strips_internal_declarations) return false;
        const decls = _.decls_of_fn(_.ctx, symbol);
        if (decls.len == 0) return false;
        for (d of decls) {
            if (_.fileText(d.file) != null) return false;
            const hir = _.hir_fn(_.ctx, d.file);
            let stripped_here = false;
            for (st of hir.stmts) {
                if (d.start_pos >= st.start && d.start_pos < st.loc.end) {
                    if (_.should_strip_internal_fn(_.ctx, d.file, st.loc.pos)) { stripped_here = true; break; }
                }
            }
            if (!stripped_here) return false;
        }
        return true;
    }
    fn declaredExports(*_, file: FileId, pool: *BytePool): List<NamedExport> {
        if (!_.is_module_fn(_.ctx, file)) return List<NamedExport>{};
        return _.exportsAndProperties(_.file_symbol_fn(_.ctx, file), pool);
    }
    fn isWrittenExportName(name: Atom): bool {
        return name != ATOM_EXPORT_EQUALS && name != ATOM_PROTOTYPE && !_.is_symbol_name_fn(_.ctx, name)
            && !_.is_private_symbol_name_fn(_.ctx, name);
    }
    fn exportsAndProperties(*_, module: Sym, pool: *BytePool): List<NamedExport> {
        let exports = List<NamedExport>{};
        const resolved = _.exports_of_module_fn(_.ctx, module);
        const has_export_equals = _.export_lookup_fn(_.ctx, module, ATOM_EXPORT_EQUALS) != null;
        let combined = List<FileSymExport>{};
        combined.appendSlice(resolved);
        if (has_export_equals) {
            const all_ex = _.each_export_fn(_.ctx, module);
            for (ex of all_ex) {
                let seen = false;
                for (r of resolved) {
                    if (r.name == ex.name) { seen = true; break; }
                }
                if (!seen) combined.push(ex);
            }
        }
        for (entry of combined.slice()) {
            if (!_.isWrittenExportName(entry.name)) continue;
            if (_.isStripped(entry.sym)) continue;
            const flags = _.sym_flags_ex_fn(_.ctx, entry.sym);
            let kind = ExportKind.ValueOfPackage;
            if ((flags & SYM_VALUE) == 0) { kind = .Type; } else if (_.is_type_only_star_export_fn(_.ctx, module, entry.name)) { kind = .ValueAsType; } else if ((flags & SYM_CONST_ENUM) != 0 && flags != SYM_ALL) { kind = .ConstEnum; } else if ((_.sym_flags_fn(_.ctx, entry.sym) & SYM_CLASS_MEMBER) != 0) {
                kind = .Property;
            } else if (entry.sym.file == module.file) { kind = .OwnValue; } else if (_.is_module_fn(_.ctx, entry.sym.file) && !_.isInstalled(entry.sym.file)) { kind = .ValueOfProject; }
            exports.push(NamedExport{ name: pool.intern(_.atom_bytes_fn(_.ctx, entry.name)), kind: kind });
        }
        if (!has_export_equals) return exports;
        const mod_val_flags = _.sym_flags_fn(_.ctx, _.module_value_fn(_.ctx, module));
        if ((mod_val_flags & SYM_CLASS) != 0 && (mod_val_flags & SYM_MODULE) != 0) return exports;
        const val_sym = _.resolve_external_module_sym_fn(_.ctx, module);
        const ty = _.type_of_alias_target_fn(_.ctx, val_sym);
        const is_instance = _.is_class_instance_type_fn(_.ctx, ty);
        if ((_.type_flags_fn(_.ctx, ty) & TF_PRIMITIVE) == 0 && !is_instance && !_.is_array_or_tuple_fn(_.ctx, ty)) {
            const props = _.reduced_object_props_fn(_.ctx, ty);
            let added = List<ByteSpan>{};
            for (prop_atom of props) {
                if (!_.isWrittenExportName(prop_atom)) continue;
                const prop_bytes = _.atom_bytes_fn(_.ctx, prop_atom);
                let has_val = false;
                for (ex of exports.slice()) {
                    if (ex.kind != .Type && bytesEql(pool.get(ex.name), prop_bytes)) { has_val = true; break; }
                }
                if (!has_val) added.push(pool.intern(prop_bytes));
            }
            // Retain exports not replaced by added properties
            let s = exports.sliceMut();
            let w: usize = 0;
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                const ex_bytes = pool.get(s[i].name);
                let is_replaced = false;
                for (a of added.slice()) {
                    if (bytesEql(pool.get(a), ex_bytes)) { is_replaced = true; break; }
                }
                if (!is_replaced) { s[w] = s[i]; w += 1; }
            }
            exports.len_val = w;
            for (a of added.slice()) exports.push(NamedExport{ name: a, kind: .Property });
        }
        return exports;
    }
}
fn containsAtom(haystack: []const Atom, needle: Atom): bool {
    for (a of haystack) { if (a == needle) return true; }
    return false;
}
pub fn hasExportDeclarations(hir: HirFileView, stmts: []const StmtId): bool {
    for (sid of stmts) {
        const st = hir.stmts[sid];
        if ((st.modifiers & FLAG_EXPORT) != 0) return true;
        if (st.kind == .ExportNamed || st.kind == .ExportStar || st.kind == .ExportDefault || st.kind == .ExportAssign) { return true; }
    }
    return false;
}
pub fn namesUsedIn(hir: HirFileView, text: []const u8, range_start: u32, range_end: u32): List<Atom> {
    let out = List<Atom>{};
    for (nm of hir.names) {
        if (nm.qualified) continue;
        if (nm.pos > 0 && @as(usize, nm.pos - 1) < text.len && text[@as(usize, nm.pos - 1)] == '.') continue;
        if (nm.pos >= range_start && nm.pos < range_end) out.push(nm.text);
    }
    for (ex of hir.ident_exprs) { if (ex.pos >= range_start && ex.pos < range_end) out.push(ex.name); }
    for (exp of hir.exports) {
        if (exp.has_module_specifier) continue;
        for (item of exp.items) { if (item.local_pos >= range_start && item.local_pos < range_end) out.push(item.local); }
    }
    return out;
}
pub fn namesDeclaredBy(hir: HirFileView, statement: StmtId): List<DeclaredName> {
    const st = hir.stmts[statement];
    let names = List<Atom>{};
    let inc: u64 = SYM_ALL;
    let exc: u64 = SYM_ALL;
    if (st.kind == .Var) {
        const start = @as(usize, st.var_names_start);
        const end = start + @as(usize, st.var_names_len);
        if (end <= hir.var_bound_names.len) { names.appendSlice(hir.var_bound_names[start..end]); }
        inc = SYM_VARIABLE; exc = SYM_VALUE;
    } else if (st.kind == .Fn) { names.push(st.decl_name); inc = SYM_FUNCTION; exc = SYM_FUNCTION_EXCLUDES; } else if (st.kind == .Class) {
        names.push(st.decl_name); inc = SYM_CLASS; exc = SYM_CLASS_EXCLUDES;
    } else if (st.kind == .Interface) { names.push(st.decl_name); inc = SYM_INTERFACE; exc = SYM_INTERFACE_EXCLUDES; } else if (st.kind == .TypeAlias) {
        names.push(st.decl_name); inc = SYM_TYPE_ALIAS; exc = SYM_TYPE_ALIAS_EXCLUDES;
    } else if (st.kind == .Enum) { names.push(st.decl_name); inc = SYM_REGULAR_ENUM; exc = SYM_REGULAR_ENUM_EXCLUDES; } else if (st.kind == .Module) {
        if (st.module_is_ident) { names.push(st.decl_name); inc = SYM_NAMESPACE_MODULE; exc = 0; }
    } else if (st.kind == .Import && st.import_index != ID_NONE) {
        const imp = hir.imports[st.import_index];
        for (nm of imp.named) names.push(nm.local);
        names.push(imp.default_name); names.push(imp.namespace);
    } else if (st.kind == .ImportEquals) { names.push(st.decl_name); } else if (st.kind == .ExportNamed && st.export_index != ID_NONE) {
        const exp = hir.exports[st.export_index];
        for (item of exp.items) names.push(item.exported);
    } else if (st.kind == .ExportStar) { names.push(st.decl_name); } else if (st.kind == .ExportDefault || st.kind == .ExportAssign) { names.push(ATOM_DEFAULT); }
    let out = List<DeclaredName>{};
    for (nm of names.slice()) {
        if (nm != ATOM_NONE) out.push(DeclaredName{ name: nm, includes: inc, excludes: exc });
    }
    if ((st.modifiers & FLAG_DEFAULT) != 0) {
        out.push(DeclaredName{ name: ATOM_DEFAULT, includes: SYM_ALL, excludes: SYM_ALL });
    }
    return out;
}
