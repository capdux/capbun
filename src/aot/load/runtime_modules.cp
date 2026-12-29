// Source: bun-v1.5.0 src/aot/load/runtime_modules.rs | Eco: decouple

import builtin from "builtin";

pub type HostModuleId = u32; pub type RuntimeModule = u16; pub type RuntimeFunction = u32;

pub const VIRTUAL_ROOT: []const u8 = "/$bun/js/";
pub const HOST_ROOT: []const u8 = "/$bun/";
pub const HOST_VALUE_MODULE: []const u8 = "bun:only-the-host-has-it";
const PACKAGE_JSON: []const u8 = "{\"name\":\"bun-runtime-modules\"}";
const MODULE_FLAG_IS_PUBLIC: u32 = 1 << 0;

pub union(enum) RuntimeFileKind {
    Module: RuntimeModule,
    Functions: void,
    Declarations: void,
    Configuration: void,

    fn eql(other: RuntimeFileKind): bool {
        switch (_) {
            .Module a => {
                switch (other) {
                    .Module b => return a == b,
                    else => return false,
                }
            },
            .Functions => return other == .Functions,
            .Declarations => return other == .Declarations,
            .Configuration => return other == .Configuration,
        }
    }
}

pub union(enum) RuntimeResolution {
    Module: HostModuleId,
    HostValue: void,
}

pub struct OwnedBytes {
    buf: std.array_list.Managed(u8),

    static fn copy_from(allocator: std.mem.Allocator, src: []const u8): OwnedBytes! {
        let b = std.array_list.Managed(u8).init(allocator);
        errdefer b.deinit();
        b.appendSlice(src)?;
        return OwnedBytes{ buf: b };
    }

    fn slice(): []const u8 { return _.buf.items; }
    ~init() { _.buf.deinit(); }
}

pub struct ModuleSourceRes {
    module: HostModuleId,
    path: OwnedBytes,
    ~init() { _.path.~init(); }
}

pub union(enum) HostResolution {
    Module: HostModuleId,
    ModuleSource: ModuleSourceRes,

    ~init() {
        switch (_) {
            .ModuleSource *ms => { ms.~init(); },
            .Module => {},
        }
    }
}

enum Sight: u8 { EveryFile, ByName, WithModule }

pub struct RangeU32 { start: u32, end: u32 }

pub struct PartSeenByEveryFile {
    archive_name: []const u8,
    seen: []const RangeU32,
    asked: []const RangeU32,
}

pub struct ManifestModuleEntry {
    id: u32,
    path: ([]const u8)? = null,
    specifier: ([]const u8)? = null,
    flags: u32 = MODULE_FLAG_IS_PUBLIC,
}

pub struct InternalResolveEntry {
    importer: []const u8,
    specifier: []const u8,
    target_id: u32,
}

pub struct FunctionFileEntry {
    function: RuntimeFunction,
    archive_name: []const u8,
}

pub struct PreludeFileEntry {
    name: []const u8,
    text: []const u8,
}

pub struct ArchiveBlob {
    name: []const u8,
    text: []const u8,
}

pub struct AliasEntry {
    specifier: []const u8,
    target_path: []const u8,
}

pub struct AliasCfg {
    rewrite_jest_for_tests: bool = false,
}

pub struct ArchiveManifest {
    modules: []const ManifestModuleEntry = "",
    function_files: []const []const u8 = "",
    function_file_entries: []const FunctionFileEntry = "",
    function_files_without_ids: []const []const u8 = "",
    module_declarations: []const []const u8 = "",
    declares_for_every_file_names: []const []const u8 = "",
    parts_seen_by_every_file: []const PartSeenByEveryFile = "",
    internal_resolutions: []const InternalResolveEntry = "",
    aliases: []const AliasEntry = "",

    fn declares_for_every_file(archive_name: []const u8): bool {
        for (n of _.declares_for_every_file_names) {
            if (std.mem.eql(u8, n, archive_name)) return true;
        }
        return false;
    }

    fn part_seen_by_every_file(archive_name: []const u8): PartSeenByEveryFile? {
        for (p of _.parts_seen_by_every_file) {
            if (std.mem.eql(u8, p.archive_name, archive_name)) return p;
        }
        return null;
    }

    fn resolve_internal(specifier: []const u8, importer_archive: []const u8): u32? {
        for (e of _.internal_resolutions) {
            if (std.mem.eql(u8, e.importer, importer_archive) && std.mem.eql(u8, e.specifier, specifier)) {
                return e.target_id;
            }
        }
        return null;
    }

    fn module_by_specifier(specifier: []const u8): u32? {
        for (m of _.modules) {
            if (s := m.specifier) {
                if (std.mem.eql(u8, s, specifier)) return m.id;
            }
        }
        return null;
    }

    fn is_public_module(id: u32): bool {
        for (m of _.modules) {
            if (m.id == id) return (m.flags & MODULE_FLAG_IS_PUBLIC) != 0;
        }
        return false;
    }

    fn function_file(func: RuntimeFunction): ([]const u8)? {
        for (e of _.function_file_entries) {
            if (e.function == func) return e.archive_name;
        }
        return null;
    }
}

pub struct ArchiveView {
    manifest: ArchiveManifest = ArchiveManifest{},
    blobs: []const ArchiveBlob = "",
    prelude_files: []const PreludeFileEntry = "",
    runtime_fn_table: []const FunctionFileEntry = "",

    fn read_blob(name: []const u8): ([]const u8)? {
        for (b of _.blobs) {
            if (std.mem.eql(u8, b.name, name)) return b.text;
        }
        return null;
    }

    fn source_path_of(registry_id: u32): ([]const u8)? {
        for (m of _.manifest.modules) {
            if (m.id == registry_id) return m.path;
        }
        return null;
    }

    fn runtime_fn_file(func: RuntimeFunction): ([]const u8)? {
        for (e of _.runtime_fn_table) {
            if (e.function == func) return e.archive_name;
        }
        return null;
    }
}

struct RuntimeFileEntry {
    vpath: OwnedBytes,
    kind: RuntimeFileKind,
    sight: Sight,
    archive_name: OwnedBytes,
    contents: ([]const u8)?,

    ~init() {
        _.vpath.~init();
        _.archive_name.~init();
    }
}

pub struct DirectoryEntries {
    dir_path: OwnedBytes,
    files: std.array_list.Managed(OwnedBytes),
    subdirs: std.array_list.Managed(OwnedBytes),

    static fn init(allocator: std.mem.Allocator, dir_path: []const u8): DirectoryEntries! {
        return DirectoryEntries{
            dir_path: OwnedBytes.copy_from(allocator, dir_path)?,
            files: std.array_list.Managed(OwnedBytes).init(allocator),
            subdirs: std.array_list.Managed(OwnedBytes).init(allocator),
        };
    }

    ~init() {
        _.dir_path.~init();
        for (*f of _.files.items) { f.~init(); }
        _.files.deinit();
        for (*d of _.subdirs.items) { d.~init(); }
        _.subdirs.deinit();
    }
}

pub struct PublicSpecifier {
    module: HostModuleId,
    specifier: []const u8,
}

pub struct SourceReplacement {
    path: []const u8,
    text: []const u8,
}

pub struct RuntimeModules {
    allocator: std.mem.Allocator,
    archive: *const ArchiveView,
    omits_builtin_modules: bool,
    takes_first_texts: bool,
    answers_modules_of_own_tests: bool,
    aliases: AliasCfg,
    files: std.array_list.Managed(RuntimeFileEntry),
    paths: std.array_list.Managed(OwnedBytes),
    directories: std.array_list.Managed(DirectoryEntries),
    public_specifiers: std.array_list.Managed(PublicSpecifier),

    static fn init(
        allocator: std.mem.Allocator,
        archive: *const ArchiveView,
        omits_builtin_modules: bool,
    ): RuntimeModules! {
        let files = collect_files(allocator, archive)?;
        errdefer {
            for (*f of files.items) { f.~init(); }
            files.deinit();
        }
        let paths = std.array_list.Managed(OwnedBytes).init(allocator);
        errdefer {
            for (*p of paths.items) { p.~init(); }
            paths.deinit();
        }
        for (f of files.items) {
            paths.append(OwnedBytes.copy_from(allocator, f.vpath.slice())?)?;
        }
        sort_owned_bytes(&paths);

        let directories = collect_directories(allocator, files.items)?;
        errdefer {
            for (*d of directories.items) { d.~init(); }
            directories.deinit();
        }

        let pub_specs = if (omits_builtin_modules)
            std.array_list.Managed(PublicSpecifier).init(allocator)
        else
            collect_public_specifiers(allocator, &archive.manifest)?;

        return RuntimeModules{
            allocator: allocator,
            archive: archive,
            omits_builtin_modules: omits_builtin_modules,
            takes_first_texts: false,
            answers_modules_of_own_tests: runs_own_tests(),
            aliases: AliasCfg{},
            files: files,
            paths: paths,
            directories: directories,
            public_specifiers: pub_specs,
        };
    }

    static fn runs_own_tests(): bool {
        if (builtin.mode == .Debug) return true;
        return std.posix.getenv("BUN_GARBAGE_COLLECTOR_LEVEL") != null &&
            std.posix.getenv("BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING") != null;
    }

    ~init() {
        for (*f of _.files.items) { f.~init(); }
        _.files.deinit();
        for (*p of _.paths.items) { p.~init(); }
        _.paths.deinit();
        for (*d of _.directories.items) { d.~init(); }
        _.directories.deinit();
        _.public_specifiers.deinit();
    }

    fn set_test_aliases(*_, runs_tests: bool) {
        _.aliases.rewrite_jest_for_tests = runs_tests;
        let w: usize = 0;
        for (ps of _.public_specifiers.items) {
            if (!(runs_tests && wraps_entry_point(&_.archive.manifest, ps.specifier, _.aliases))) {
                _.public_specifiers.items[w] = ps;
                w += 1;
            }
        }
        _.public_specifiers.shrinkRetainingCapacity(w);
    }

    fn set_first_texts(*_, takes_first_texts: bool) {
        _.takes_first_texts = takes_first_texts;
    }

    fn apply_replaced_sources(*_, replacements: []const SourceReplacement) {
        for (rep of replacements) {
            for (*f of _.files.items) {
                if (std.mem.eql(u8, f.vpath.slice(), rep.path)) {
                    f.contents = rep.text;
                    if (f.sight == .ByName) { f.sight = .EveryFile; }
                    break;
                }
            }
        }
    }

    fn find_file_index(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.files.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.files.items[i].vpath.slice(), path)) return i;
        }
        return null;
    }

    fn file_kind(path: []const u8): RuntimeFileKind? {
        if (idx := _.find_file_index(path)) return _.files.items[idx].kind;
        return null;
    }

    fn file_count(): usize {
        return _.paths.items.len;
    }

    fn number_of(path: []const u8): u32? {
        let lo: usize = 0;
        let hi: usize = _.paths.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = std.mem.order(u8, _.paths.items[mid].slice(), path);
            if (ord == .eq) return @intCast(mid);
            if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn path_of(number: u32): []const u8 {
        const idx: usize = number;
        return _.paths.items[idx].slice();
    }

    fn is_seen_only_by_name(path: []const u8): bool {
        if (idx := _.find_file_index(path)) return _.files.items[idx].sight == .ByName;
        return false;
    }

    fn find_directory_index(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.directories.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.directories.items[i].dir_path.slice(), path)) return i;
        }
        return null;
    }

    fn is_directory(path: []const u8): bool {
        return _.find_directory_index(path) != null;
    }

    fn read(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
        const idx_opt = _.find_file_index(path);
        if (idx_opt == null) return null;
        const idx = idx_opt.?;
        if (_.takes_first_texts && _.files.items[idx].contents == null) {
            let first = std.array_list.Managed(u8).init(allocator);
            defer first.deinit();
            first.appendSlice("first-texts/")?;
            first.appendSlice(_.files.items[idx].archive_name.slice())?;
            if (blob := _.archive.read_blob(first.items)) {
                let out = std.array_list.Managed(u8).init(allocator);
                errdefer out.deinit();
                out.appendSlice(blob)?;
                return out;
            }
        }
        return _.read_text_for_compiler(allocator, path);
    }

    fn read_text_for_compiler(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
        const idx_opt = _.find_file_index(path);
        if (idx_opt == null) return null;
        const idx = idx_opt.?;
        if (c := _.files.items[idx].contents) {
            let out = std.array_list.Managed(u8).init(allocator);
            errdefer out.deinit();
            out.appendSlice(c)?;
            return out;
        }
        if (blob := _.archive.read_blob(_.files.items[idx].archive_name.slice())) {
            let out = std.array_list.Managed(u8).init(allocator);
            errdefer out.deinit();
            out.appendSlice(blob)?;
            return out;
        }
        return null;
    }

    fn part_seen_by_every_file(path: []const u8): PartSeenByEveryFile? {
        const idx_opt = _.find_file_index(path);
        if (idx_opt == null) return null;
        const idx = idx_opt.?;
        if (_.files.items[idx].contents != null) return null;
        return _.archive.manifest.part_seen_by_every_file(_.files.items[idx].archive_name.slice());
    }

    fn is_seen_in_part(path: []const u8): bool {
        return _.part_seen_by_every_file(path) != null;
    }

    fn read_part_seen_by_every_file(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
        const part_opt = _.part_seen_by_every_file(path);
        if (part_opt == null) return null;
        const part = part_opt.?;
        const text_opt = _.read_text_for_compiler(allocator, path)?;
        if (text_opt == null) return null;
        let text = text_opt.?;
        errdefer text.deinit();

        let kept = std.array_list.Managed(RangeU32).init(allocator);
        defer kept.deinit();
        kept.appendSlice(part.seen)?;
        kept.appendSlice(part.asked)?;
        kept.append(RangeU32{ start: @intCast(text.items.len), end: 0 })?;

        let items = kept.items;
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j: usize = i;
            while (j > 0 && (items[j - 1].start > key.start || (items[j - 1].start == key.start && items[j - 1].end > key.end))) : (j -= 1) {
                items[j] = items[j - 1];
            }
            items[j] = key;
        }

        let blank_from: usize = 0;
        for (r of items) {
            const start: usize = @min(r.start, text.items.len);
            if (start > blank_from) {
                leave_blank(text.items[blank_from..start]);
            }
            blank_from = @min(r.end, text.items.len);
        }
        return text;
    }

    fn is_seen_by_every_file(path: []const u8, position: u32): bool {
        const part_opt = _.part_seen_by_every_file(path);
        if (part_opt == null) return true;
        const part = part_opt.?;
        let after: usize = 0;
        while (after < part.seen.len && part.seen[after].start <= position) : (after += 1) {}
        return after > 0 && position < part.seen[after - 1].end;
    }

    fn refuses(specifier: []const u8, importer: []const u8): bool {
        return !_.answers_modules_of_own_tests
            && _.find_file_index(importer) == null
            && is_module_of_own_tests(&_.archive.manifest, specifier, _.aliases);
    }

    fn resolve_module(specifier: []const u8, importer: []const u8): RuntimeResolution? {
        if (std.mem.eql(u8, specifier, HOST_VALUE_MODULE)) {
            return .HostValue;
        }
        const manifest = &_.archive.manifest;
        let internal_id: u32? = null;
        if (idx := _.find_file_index(importer)) {
            internal_id = manifest.resolve_internal(specifier, _.files.items[idx].archive_name.slice());
        }
        let resolution: RuntimeResolution = .HostValue;
        if (id := internal_id) {
            resolution = RuntimeResolution{ Module: id };
        } else {
            const res_opt = resolve_alias(manifest, specifier, _.aliases);
            if (res_opt == null) return null;
            if (_.refuses(specifier, importer)) return null;
            resolution = res_opt.?;
        }
        switch (resolution) {
            .Module => {
                if (_.omits_builtin_modules) return .HostValue;
                if (_.aliases.rewrite_jest_for_tests && wraps_entry_point(manifest, specifier, _.aliases)) {
                    return .HostValue;
                }
                return resolution;
            },
            .HostValue => return .HostValue,
        }
    }

    fn find_modules(allocator: std.mem.Allocator, prefix: []const u8, suffix: []const u8): std.array_list.Managed(HostModuleId)! {
        let out = std.array_list.Managed(HostModuleId).init(allocator);
        errdefer out.deinit();
        for (ps of _.public_specifiers.items) {
            if (ps.specifier.len >= prefix.len + suffix.len
                && std.mem.startsWith(u8, ps.specifier, prefix)
                && std.mem.endsWith(u8, ps.specifier, suffix))
            {
                if (out.items.len == 0 || out.items[out.items.len - 1] != ps.module) {
                    out.append(ps.module)?;
                }
            }
        }
        return out;
    }

    fn source_path(registry_id: u32): ([]const u8)? {
        if (_.omits_builtin_modules) return null;
        return _.archive.source_path_of(registry_id);
    }

    fn module_resolution(allocator: std.mem.Allocator, id: HostModuleId): HostResolution! {
        if (path := _.source_path(id)) {
            let vpath = virtual_path(allocator, path)?;
            return HostResolution{ ModuleSource: ModuleSourceRes{ module: id, path: OwnedBytes{ buf: vpath } } };
        }
        return HostResolution{ Module: id };
    }

    fn module_path(module: RuntimeModule): ([]const u8)? {
        return _.source_path(module);
    }

    fn function_file_path(allocator: std.mem.Allocator, function: RuntimeFunction): (std.array_list.Managed(u8)?)! {
        if (archive_name := _.archive.manifest.function_file(function)) {
            if (_.omits_builtin_modules) return null;
            return virtual_path(allocator, archive_name);
        }
        if (file := _.archive.runtime_fn_file(function)) {
            let name_ts = std.array_list.Managed(u8).init(allocator);
            defer name_ts.deinit();
            name_ts.appendSlice(file)?;
            name_ts.appendSlice(".ts")?;
            let path = virtual_path(allocator, name_ts.items)?;
            if (_.find_file_index(path.items) != null) return path;
            path.deinit();
            return null;
        }
        return null;
    }

    fn declaration_paths(allocator: std.mem.Allocator): std.array_list.Managed(OwnedBytes)! {
        * = _.omits_builtin_modules;
        let out = std.array_list.Managed(OwnedBytes).init(allocator);
        errdefer {
            for (*p of out.items) { p.~init(); }
            out.deinit();
        }
        let d0 = virtual_path(allocator, "builtins.d.ts")?;
        out.append(OwnedBytes{ buf: d0 })?;
        let d1 = virtual_path(allocator, "private.d.ts")?;
        out.append(OwnedBytes{ buf: d1 })?;
        return out;
    }

    fn declarations_of_module(allocator: std.mem.Allocator, path: []const u8): (std.array_list.Managed(u8)?)! {
        const dot_opt = std.mem.lastIndexOfScalar(u8, path, '.');
        if (dot_opt == null) return null;
        const dot = dot_opt.?;
        let decl = std.array_list.Managed(u8).init(allocator);
        errdefer decl.deinit();
        decl.appendSlice(path[0..dot])?;
        decl.appendSlice(".listed.d.ts")?;
        if (kind := _.file_kind(decl.items)) {
            if (kind == .Declarations) return decl;
        }
        decl.deinit();
        return null;
    }

    fn function_files_without_ids(allocator: std.mem.Allocator): std.array_list.Managed(OwnedBytes)! {
        let out = std.array_list.Managed(OwnedBytes).init(allocator);
        errdefer {
            for (*p of out.items) { p.~init(); }
            out.deinit();
        }
        if (_.omits_builtin_modules) return out;
        for (name of _.archive.manifest.function_files_without_ids) {
            let vp = virtual_path(allocator, name)?;
            out.append(OwnedBytes{ buf: vp })?;
        }
        return out;
    }
}

pub fn virtual_path(allocator: std.mem.Allocator, archive_name: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(VIRTUAL_ROOT)?;
    out.appendSlice(archive_name)?;
    return out;
}

fn prelude_archive_name(allocator: std.mem.Allocator, name: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("prelude/")?;
    out.appendSlice(name)?;
    return out;
}

fn strip_bun_prefix(specifier: []const u8): []const u8 {
    if (std.mem.startsWith(u8, specifier, "bun:")) return specifier;
    return specifier;
}

fn lookup_alias(manifest: *const ArchiveManifest, specifier: []const u8, aliases: AliasCfg): ([]const u8)? {
    * = aliases;
    const spec = strip_bun_prefix(specifier);
    for (entry of manifest.aliases) {
        if (std.mem.eql(u8, entry.specifier, spec)) return entry.target_path;
    }
    if (manifest.module_by_specifier(spec) != null) return spec;
    return null;
}

fn wraps_entry_point(manifest: *const ArchiveManifest, specifier: []const u8, aliases: AliasCfg): bool {
    if (target := lookup_alias(manifest, specifier, aliases)) {
        return std.mem.eql(u8, target, "bun:main");
    }
    return false;
}

fn is_module_of_own_tests(manifest: *const ArchiveManifest, specifier: []const u8, aliases: AliasCfg): bool {
    const target_opt = lookup_alias(manifest, specifier, aliases);
    if (target_opt == null) return false;
    const t = target_opt.?;
    return std.mem.eql(u8, t, "bun:internal-for-testing")
        || std.mem.eql(u8, t, "internal/cluster/round_robin_handle")
        || std.mem.eql(u8, t, "node:internal/repl")
        || std.mem.eql(u8, t, "node:internal/repl/await")
        || std.mem.eql(u8, t, "node:internal/repl/history")
        || std.mem.eql(u8, t, "node:internal/util/inspect")
        || std.mem.eql(u8, t, "internal/test/binding");
}

pub fn find_module_named(manifest: *const ArchiveManifest, specifier: []const u8): RuntimeModule? {
    if (target := lookup_alias(manifest, specifier, AliasCfg{})) {
        if (id := manifest.module_by_specifier(target)) return @intCast(id);
    }
    return null;
}

fn resolve_alias(manifest: *const ArchiveManifest, specifier: []const u8, aliases: AliasCfg): RuntimeResolution? {
    const target_opt = lookup_alias(manifest, specifier, aliases);
    if (target_opt == null) return null;
    const target = target_opt.?;
    if (id := manifest.module_by_specifier(target)) {
        return RuntimeResolution{ Module: id };
    }
    return .HostValue;
}

fn collect_public_specifiers(
    allocator: std.mem.Allocator,
    manifest: *const ArchiveManifest,
): std.array_list.Managed(PublicSpecifier)! {
    let out = std.array_list.Managed(PublicSpecifier).init(allocator);
    errdefer out.deinit();
    for (entry of manifest.aliases) {
        if (res := resolve_alias(manifest, entry.specifier, AliasCfg{})) {
            switch (res) {
                .Module mod_id => {
                    if (manifest.is_public_module(mod_id)) {
                        out.append(PublicSpecifier{ module: mod_id, specifier: entry.specifier })?;
                    }
                },
                .HostValue => {},
            }
        }
    }
    let items = out.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const gt = if (prev.module != key.module)
                prev.module > key.module
            else
                std.mem.order(u8, prev.specifier, key.specifier) == .gt;
            if (!gt) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
    return out;
}

pub fn leave_blank(text: []u8) {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] != '\n') {
            text[i] = ' ';
        }
    }
    let open: usize? = null;
    let close: usize? = null;
    let k: usize = 0;
    while (k + 1 < text.len) : (k += 1) {
        if (text[k] == ' ' && text[k + 1] == ' ') {
            if (open == null) { open = k; }
            close = k;
        }
    }
    if (o := open) {
        if (c := close) {
            if (o + 2 <= c) {
                text[o] = '/';
                text[o + 1] = '*';
                text[c] = '*';
                text[c + 1] = '/';
            }
        }
    }
}

fn add_runtime_file(
    allocator: std.mem.Allocator,
    files: *std.array_list.Managed(RuntimeFileEntry),
    manifest: *const ArchiveManifest,
    archive_name: []const u8,
    kind: RuntimeFileKind,
    contents: ([]const u8)?,
)! {
    const is_code = kind != .Declarations && kind != .Configuration;
    const waits_for_name = is_code && contents == null && !manifest.declares_for_every_file(archive_name);
    let vp = virtual_path(allocator, archive_name)?;
    errdefer vp.deinit();
    let an = OwnedBytes.copy_from(allocator, archive_name)?;
    files.append(RuntimeFileEntry{
        vpath: OwnedBytes{ buf: vp },
        kind: kind,
        sight: if (waits_for_name) .ByName else .EveryFile,
        archive_name: an,
        contents: contents,
    })?;
}

fn collect_files(
    allocator: std.mem.Allocator,
    archive: *const ArchiveView,
): std.array_list.Managed(RuntimeFileEntry)! {
    const manifest = &archive.manifest;
    let files = std.array_list.Managed(RuntimeFileEntry).init(allocator);
    errdefer {
        for (*f of files.items) { f.~init(); }
        files.deinit();
    }
    for (m of manifest.modules) {
        if (archive_name := m.path) {
            add_runtime_file(allocator, &files, manifest, archive_name, RuntimeFileKind{ Module: @intCast(m.id) }, null)?;
        }
    }
    for (file of manifest.function_files) {
        add_runtime_file(allocator, &files, manifest, file, .Functions, null)?;
    }
    add_runtime_file(allocator, &files, manifest, "builtins.d.ts", .Declarations, null)?;
    add_runtime_file(allocator, &files, manifest, "private.d.ts", .Declarations, null)?;
    add_runtime_file(allocator, &files, manifest, "tsconfig.json", .Configuration, null)?;
    add_runtime_file(allocator, &files, manifest, "package.json", .Configuration, PACKAGE_JSON)?;
    for (p of archive.prelude_files) {
        let name = prelude_archive_name(allocator, p.name)?;
        defer name.deinit();
        add_runtime_file(allocator, &files, manifest, name.items, .Functions, p.text)?;
    }
    for (name of manifest.module_declarations) {
        let vp = virtual_path(allocator, name)?;
        errdefer vp.deinit();
        let an = OwnedBytes.copy_from(allocator, name)?;
        files.append(RuntimeFileEntry{
            vpath: OwnedBytes{ buf: vp },
            kind: .Declarations,
            sight: .WithModule,
            archive_name: an,
            contents: null,
        })?;
    }
    return files;
}

fn parent_directory(path: []const u8): ([]const u8)? {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (slash == 0) return null;
        return path[0..slash];
    }
    return null;
}

fn sort_owned_bytes(list: *std.array_list.Managed(OwnedBytes)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, items[j - 1].slice(), items[j].slice()) == .gt) : (j -= 1) {
            const tmp = items[j];
            items[j] = items[j - 1];
            items[j - 1] = tmp;
        }
    }
}

fn collect_directories(
    allocator: std.mem.Allocator,
    files: []const RuntimeFileEntry,
): std.array_list.Managed(DirectoryEntries)! {
    const top_directory = if (std.mem.endsWith(u8, HOST_ROOT, "/")) HOST_ROOT[0..HOST_ROOT.len - 1] else HOST_ROOT;
    let dirs = std.array_list.Managed(DirectoryEntries).init(allocator);
    errdefer {
        for (*d of dirs.items) { d.~init(); }
        dirs.deinit();
    }
    for (f of files) {
        if (f.sight == .WithModule) continue;
        let child = f.vpath.slice();
        let is_child_file = true;
        while (true) {
            const dir_opt = parent_directory(child);
            if (dir_opt == null) break;
            const directory = dir_opt.?;
            let found_idx: usize? = null;
            let di: usize = 0;
            while (di < dirs.items.len) : (di += 1) {
                if (std.mem.eql(u8, dirs.items[di].dir_path.slice(), directory)) {
                    found_idx = di;
                    break;
                }
            }
            const is_listed = found_idx != null;
            let idx: usize = 0;
            if (fi := found_idx) {
                idx = fi;
            } else {
                idx = dirs.items.len;
                dirs.append(DirectoryEntries.init(allocator, directory)?)?;
            }
            const leaf = child[directory.len + 1..];
            if (is_child_file) {
                dirs.items[idx].files.append(OwnedBytes.copy_from(allocator, leaf)?)?;
            } else {
                dirs.items[idx].subdirs.append(OwnedBytes.copy_from(allocator, leaf)?)?;
            }
            if (is_listed || std.mem.eql(u8, directory, top_directory)) break;
            child = directory;
            is_child_file = false;
        }
    }
    for (*d of dirs.items) {
        sort_owned_bytes(&d.files);
        sort_owned_bytes(&d.subdirs);
    }
    return dirs;
}
