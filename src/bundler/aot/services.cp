// Source: bun-v1.5.0 src/bundler/aot/services.rs | Eco: decouple
//! Host services for AOT compilation: resolver pool, implicit asset embedding, filesystem checks, and plugin bridge.

import builtin from "builtin";
import ism from "../input_source_map.cp";
import aot_paths from "./paths.cp";
import aot_options from "./options.cp";
import aot_assets from "./assets.cp";
import aot_plugins from "./plugins.cp";
import native_plugins from "./native_plugins.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type BuildContext = aot_assets.BuildContext;
pub type EmbeddedFiles = aot_assets.EmbeddedFiles;
pub type AssetLog = aot_assets.AssetLog;
pub type OutputFile = aot_assets.OutputFile;
pub type SourceFile = aot_assets.SourceFile;
pub type ModuleInput = aot_assets.ModuleInput;
pub type PluginRequests = aot_plugins.PluginRequests;
pub type PluginLog = aot_plugins.PluginLog;
pub type Msg = aot_plugins.Msg;
pub type Resolution = aot_plugins.Resolution;
pub type ResolveRequest = aot_plugins.ResolveRequest;
pub type LoadRequest = aot_plugins.LoadRequest;
pub type ResolveBatchResult = aot_plugins.ResolveBatchResult;
pub type Loaded = native_plugins.Loaded;
pub type ModuleName = native_plugins.ModuleName;
pub type Loader = native_plugins.Loader;

pub const isAtOrBelow = aot_options.isAtOrBelow;
pub const MAX_PATH_BYTES = aot_paths.MAX_PATH_BYTES;
pub const AOT_CONDITION: []const u8 = "bun-aot";

pub const LOCK_FILES: [6][]const u8 = [
    "bun.lock",
    "bun.lockb",
    "npm-shrinkwrap.json",
    "package-lock.json",
    "pnpm-lock.yaml",
    "yarn.lock",
];

pub err ServiceError { Failed, IoError }

pub enum CodeImportKind: u8 { EntryPoint = 0, Import = 1, Require = 2 }
pub enum AstImportKind: u8 { EntryPointBuild = 0, Stmt = 1, Require = 2 }
pub enum LoadKind: u8 { Import = 0, Require = 1 }

pub enum ResolverStatus: u8 {
    Exact = 0,
    ExactEndsWithStar = 1,
    Inexact = 2,
    PackageResolve = 3,
    ModuleNotFound = 4,
    InvalidModuleSpecifier = 5,
    InvalidPackageConfiguration = 6,
    InvalidPackageTarget = 7,
    UnsupportedDirectoryImport = 8,
    PackageImportNotDefined = 9,
    Undefined = 10,
    UndefinedNoConditionsMatch = 11,
    Null = 12,
    PackagePathNotExported = 13,
    PackagePathDisabled = 14,
}

pub enum CodeFailure: u8 {
    ModuleNotFound = 0,
    InvalidModuleSpecifier = 1,
    InvalidPackageConfiguration = 2,
    InvalidPackageTarget = 3,
    UnsupportedDirectoryImport = 4,
    PackageImportNotDefined = 5,
    PackagePathNotExported = 6,

    fn isRefusalOfPackageJson(): bool {
        return _ == .PackagePathNotExported || _ == .PackageImportNotDefined;
    }
}

pub enum FoundCodeKind: u8 { NotFound = 0, External = 1, File = 2 }

pub struct FoundCode {
    kind: FoundCodeKind = .NotFound,
    failure: CodeFailure = .ModuleNotFound,
    path: OwnedBytes = OwnedBytes.init(),
    required: OwnedBytes? = null,
    links_followed: bool = false,
    has_side_effects: bool = true,

    static fn notFound(failure: CodeFailure): FoundCode {
        return FoundCode{ kind: .NotFound, failure: failure };
    }

    static fn external(specifier: []const u8): FoundCode {
        return FoundCode{ kind: .External, path: OwnedBytes.fromSlice(specifier) };
    }

    static fn file(path: []const u8, required: ([]const u8)?, has_side_effects: bool): FoundCode {
        let req: OwnedBytes? = null;
        if (r := required) req = OwnedBytes.fromSlice(r);
        return FoundCode{
            kind: .File,
            path: OwnedBytes.fromSlice(path),
            required: move req,
            links_followed: true,
            has_side_effects: has_side_effects,
        };
    }

    ~init() {
        _.path.~init();
        if (_.required != null) {
            let r = _.required.?;
            r.~init();
            _.required = null;
        }
    }
}

pub struct FileSearch {
    directory: []const u8 = "",
    specifier: []const u8 = "",
    kind: CodeImportKind = .Import,
    prefers_module_field: bool = false,
}

pub type ResolveHookFn = *const fn (*!?, FileSearch) FoundCode;
pub type TsconfigCheckFn = *const fn (*!?, FileSearch) bool;

pub struct FileFinder {
    resolver_ptr: *!? = null,
    preserve_symlinks: bool = false,
    conditions: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    resolve_hook: ResolveHookFn? = null,
    tsconfig_hook: TsconfigCheckFn? = null,

    static fn init(
        resolver_ptr: *!?,
        preserve_symlinks: bool,
        base_conditions: []const []const u8,
        extra_conditions: []const []const u8,
        asked_for_dev: bool,
        resolve_hook: ResolveHookFn?,
        tsconfig_hook: TsconfigCheckFn?,
    ): FileFinder {
        let conds = OwnedList<OwnedBytes>.init();
        for (c of base_conditions) {
            if (!asked_for_dev && std.mem.eql(u8, c, "development")) continue;
            conds.append(OwnedBytes.fromSlice(c));
        }
        for (c of extra_conditions) {
            let dup = false;
            for (prev of conds.slice()) {
                if (std.mem.eql(u8, prev.slice(), c)) { dup = true; break; }
            }
            if (!dup) conds.append(OwnedBytes.fromSlice(c));
        }
        return FileFinder{
            resolver_ptr: resolver_ptr,
            preserve_symlinks: preserve_symlinks,
            conditions: move conds,
            resolve_hook: resolve_hook,
            tsconfig_hook: tsconfig_hook,
        };
    }

    fn find(*_, search: FileSearch): FoundCode {
        if (cb := _.resolve_hook) {
            return cb(_.resolver_ptr, search);
        }
        return FoundCode.notFound(.ModuleNotFound);
    }

    fn isNamedByTsconfig(*_, search: FileSearch): bool {
        if (cb := _.tsconfig_hook) {
            return cb(_.resolver_ptr, search);
        }
        return false;
    }

    ~init() {
        for (*c of _.conditions.sliceMut()) { c.~init(); }
        _.conditions.~init();
    }
}

pub fn importKind(kind: CodeImportKind): AstImportKind {
    return switch (kind) {
        .EntryPoint => .EntryPointBuild,
        .Import => .Stmt,
        .Require => .Require,
    };
}

pub fn describeFailure(status: ResolverStatus): FoundCode {
    const failure: CodeFailure = switch (status) {
        .InvalidModuleSpecifier => .InvalidModuleSpecifier,
        .InvalidPackageConfiguration => .InvalidPackageConfiguration,
        .InvalidPackageTarget => .InvalidPackageTarget,
        .UnsupportedDirectoryImport => .UnsupportedDirectoryImport,
        .PackageImportNotDefined => .PackageImportNotDefined,
        .Exact, .ExactEndsWithStar, .Inexact, .PackageResolve, .ModuleNotFound => .ModuleNotFound,
        .Undefined, .UndefinedNoConditionsMatch, .Null, .PackagePathNotExported, .PackagePathDisabled => .PackagePathNotExported,
    };
    return FoundCode.notFound(failure);
}

pub struct RefusedName {
    directory: OwnedBytes = OwnedBytes.init(),
    specifier: OwnedBytes = OwnedBytes.init(),
    load_kind: LoadKind = .Import,

    static fn init(directory: []const u8, specifier: []const u8, load_kind: LoadKind): RefusedName {
        return RefusedName{
            directory: OwnedBytes.fromSlice(directory),
            specifier: OwnedBytes.fromSlice(specifier),
            load_kind: load_kind,
        };
    }

    fn cloneEntry(): RefusedName {
        return RefusedName{
            directory: OwnedBytes.fromSlice(_.directory.slice()),
            specifier: OwnedBytes.fromSlice(_.specifier.slice()),
            load_kind: _.load_kind,
        };
    }

    ~init() {
        _.directory.~init();
        _.specifier.~init();
    }
}

pub struct RefusedText {
    path: []const u8 = "",
    is_syntax_error: bool = false,
    message: []const u8 = "",
    line: u32 = 0,
    column: u32 = 0,
    offset: usize = 0,
    length: usize = 0,
}

fn appendU32LE(buf: *OwnedBytes, v: u32) {
    buf.push(@truncate(v & 0xFF));
    buf.push(@truncate((v >> 8) & 0xFF));
    buf.push(@truncate((v >> 16) & 0xFF));
    buf.push(@truncate((v >> 24) & 0xFF));
}

pub fn encodeRefusedData(refused: RefusedText): OwnedBytes {
    let out = OwnedBytes.init();
    out.push(if (refused.is_syntax_error) 1 else 0);
    appendU32LE(*out, refused.line);
    appendU32LE(*out, refused.column);
    appendU32LE(*out, @intCast(refused.offset));
    appendU32LE(*out, @intCast(refused.length));
    appendU32LE(*out, @intCast(refused.path.len));
    out.appendSlice(refused.path);
    appendU32LE(*out, @intCast(refused.message.len));
    out.appendSlice(refused.message);
    return move out;
}

pub struct BuildPathPair {
    source_path: []const u8 = "",
    public_path: []const u8 = "",
}

pub struct PathsOfProgram {
    entry_points: []const BuildPathPair = [],
    folders: []const BuildPathPair = [],
    program_files: []const BuildPathPair = [],
}

pub struct PackageName {
    name: OwnedBytes = OwnedBytes.init(),
    public_path: OwnedBytes = OwnedBytes.init(),
    ~init() { _.name.~init(); _.public_path.~init(); }
}

pub struct PathAlias {
    alias: OwnedBytes = OwnedBytes.init(),
    target: OwnedBytes = OwnedBytes.init(),
    ~init() { _.alias.~init(); _.target.~init(); }
}

pub struct FurtherPackageName {
    path: OwnedBytes = OwnedBytes.init(),
    required: OwnedBytes = OwnedBytes.init(),
    imported: OwnedBytes = OwnedBytes.init(),
    hides_other_paths: bool = false,
    ~init() { _.path.~init(); _.required.~init(); _.imported.~init(); }
}

pub struct NamesWanted {
    runs_in_place: bool = false,
    loads_code_from_disk: bool = false,
    root_directory: OwnedBytes = OwnedBytes.init(),

    static fn init(runs_in_place: bool, loads_code_from_disk: bool, root_directory: []const u8): NamesWanted {
        return NamesWanted{
            runs_in_place: runs_in_place,
            loads_code_from_disk: loads_code_from_disk,
            root_directory: OwnedBytes.fromSlice(root_directory),
        };
    }

    ~init() { _.root_directory.~init(); }
}

pub struct NamesOfPackages {
    of_entry_points_and_folders: OwnedList<PackageName> = OwnedList<PackageName>.init(),
    path_aliases: OwnedList<PathAlias> = OwnedList<PathAlias>.init(),
    nearer: OwnedList<PackageName> = OwnedList<PackageName>.init(),
    that_lead_outside: OwnedList<PackageName> = OwnedList<PackageName>.init(),
    further: OwnedList<FurtherPackageName> = OwnedList<FurtherPackageName>.init(),

    static fn init(): NamesOfPackages { return NamesOfPackages{}; }

    ~init() {
        for (*a of _.of_entry_points_and_folders.sliceMut()) { a.~init(); }
        _.of_entry_points_and_folders.~init();
        for (*b of _.path_aliases.sliceMut()) { b.~init(); }
        _.path_aliases.~init();
        for (*c of _.nearer.sliceMut()) { c.~init(); }
        _.nearer.~init();
        for (*d of _.that_lead_outside.sliceMut()) { d.~init(); }
        _.that_lead_outside.~init();
        for (*e of _.further.sliceMut()) { e.~init(); }
        _.further.~init();
    }
}

pub struct WarningEntry {
    source_path: OwnedBytes = OwnedBytes.init(),
    warning: Msg = Msg{},

    fn cloneEntry(): WarningEntry {
        return WarningEntry{
            source_path: OwnedBytes.fromSlice(_.source_path.slice()),
            warning: _.warning.cloneMsg(),
        };
    }

    ~init() {
        _.source_path.~init();
        _.warning.~init();
    }
}

/// Files discovered for the embedded virtual filesystem, sorted ascending.
pub struct FilesForFileSystem {
    data_found_by_patterns: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    code_seen: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    implicitly_embedded: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    embedded_manifests: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    warnings_if_not_embedded: OwnedList<WarningEntry> = OwnedList<WarningEntry>.init(),

    static fn init(): FilesForFileSystem { return FilesForFileSystem{}; }

    fn containsEmbedded(path: []const u8): bool {
        for (item of _.implicitly_embedded.slice()) {
            if (std.mem.eql(u8, item.slice(), path)) return true;
        }
        return false;
    }

    fn embed(*_, path: []const u8) {
        if (_.containsEmbedded(path)) return;
        _.implicitly_embedded.append(OwnedBytes.fromSlice(path));
        if (isPackageJson(path)) {
            _.embedded_manifests.append(OwnedBytes.fromSlice(path));
        }
    }

    fn sortAndDedup(*_) {
        sortAndDedupBytes(*_.data_found_by_patterns);
        sortAndDedupBytes(*_.code_seen);
        sortAndDedupBytes(*_.implicitly_embedded);
        sortAndDedupWarnings(*_.warnings_if_not_embedded);
    }

    ~init() {
        for (*a of _.data_found_by_patterns.sliceMut()) { a.~init(); }
        _.data_found_by_patterns.~init();
        for (*b of _.code_seen.sliceMut()) { b.~init(); }
        _.code_seen.~init();
        for (*c of _.implicitly_embedded.sliceMut()) { c.~init(); }
        _.implicitly_embedded.~init();
        for (*d of _.embedded_manifests.sliceMut()) { d.~init(); }
        _.embedded_manifests.~init();
        for (*w of _.warnings_if_not_embedded.sliceMut()) { w.~init(); }
        _.warnings_if_not_embedded.~init();
    }
}

pub struct DeferredLoad {
    namespace: OwnedBytes = OwnedBytes.init(),
    path: OwnedBytes = OwnedBytes.init(),
    ok: bool = true,
    loaded: Loaded = Loaded.notFound(),

    ~init() {
        _.namespace.~init();
        _.path.~init();
        _.loaded.~init();
    }
}

pub struct FolderListing {
    files: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    folders: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),

    ~init() {
        for (*f of _.files.sliceMut()) { f.~init(); }
        _.files.~init();
        for (*d of _.folders.sliceMut()) { d.~init(); }
        _.folders.~init();
    }
}

pub fn isPackageJson(path: []const u8): bool {
    return std.mem.eql(u8, aot_options.pathBasename(path), "package.json");
}

pub fn inFolder(folder: []const u8, name: []const u8): OwnedBytes {
    let out = OwnedBytes.fromSlice(folder);
    if (out.len() > 0) {
        const last = out.slice()[out.len() - 1];
        if (last != '/' && last != '\\') out.push('/');
    }
    out.appendSlice(name);
    return move out;
}

pub fn isRegularFile(path: []const u8): bool {
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .file;
}

pub fn isDirectory(path: []const u8): bool {
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .directory;
}

pub fn fileExists(path: []const u8): bool {
    * = std.fs.cwd().statFile(path) catch return false;
    return true;
}

pub fn isReadable(path: []const u8): bool {
    let f = std.fs.cwd().openFile(path, .{}) catch return false;
    f.close();
    return true;
}

pub fn countLexicalLevelsAbove(root: []const u8, written: []const u8): usize {
    const folder = aot_options.pathDirname(written) ?? written;
    if (rel := aot_paths.relativePath(root, root, folder)) {
        const rs = rel.slice();
        let levels: usize = 0;
        let pos: usize = 0;
        while (pos < rs.len) {
            if (std.mem.startsWith(u8, rs[pos..], "../")) {
                levels += 1;
                pos += 3;
            } else if (std.mem.eql(u8, rs[pos..], "..")) {
                levels += 1;
                break;
            } else {
                break;
            }
        }
        return levels;
    }
    return 0;
}

pub fn countLevelsAbove(root: []const u8, asset: []const u8): usize {
    const written_opt = aot_options.pathDirname(asset);
    if (written_opt == null) return 0;
    const written_folder = written_opt.?;
    let real_opt = aot_options.realFilePath(written_folder);
    if (isAtOrBelow(written_folder, root)) {
        if (real_opt != null) { let r = move real_opt.?; r.~init(); }
        return 0;
    }
    if (r := real_opt) {
        if (isAtOrBelow(r.slice(), root)) {
            r.~init();
            return 0;
        }
        const lv = countLexicalLevelsAbove(root, r.slice());
        r.~init();
        return lv;
    }
    return countLexicalLevelsAbove(root, written_folder);
}

fn isLockFile(name: []const u8): bool {
    for (lf of LOCK_FILES) {
        if (std.mem.eql(u8, lf, name)) return true;
    }
    return false;
}

/// Returns true if `path` lies inside an installed package under `node_modules` with a `package.json`.
pub fn isInstalledPackageFile(path: []const u8): bool {
    let segs = OwnedList<[]const u8>.init();
    let ends = OwnedList<usize>.init();
    let i: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i == path.len || path[i] == '/' || path[i] == '\\') {
            let start = if (ends.len() == 0) @as(usize, 0) else ends.slice()[ends.len() - 1] + 1;
            if (start <= i) {
                segs.append(path[start..i]);
                ends.append(i);
            }
        }
    }
    let innermost: usize? = null;
    let idx: usize = 0;
    for (s of segs.slice()) {
        if (std.mem.eql(u8, s, "node_modules")) innermost = idx;
        idx += 1;
    }
    if (innermost == null) return false;
    const store = innermost.?;
    const below_start = store + 1;
    if (below_start >= segs.len()) return false;
    const first_below = segs.slice()[below_start];
    const is_scoped = first_below.len > 0 && first_below[0] == '@';
    const pkg_depth: usize = if (is_scoped) 2 else 1;
    const below_len = segs.len() - below_start;
    if (below_len <= pkg_depth) return false;
    let k = below_start;
    while (k < segs.len()) : (k += 1) {
        const seg = segs.slice()[k];
        if (seg.len > 0 && seg[0] == '.') return false;
    }
    if (isLockFile(segs.slice()[segs.len() - 1])) return false;
    const pkg_end = ends.slice()[store + pkg_depth];
    let manifest = inFolder(path[0..pkg_end], "package.json");
    return isRegularFile(manifest.slice());
}

pub fn listFolder(folder: []const u8): FolderListing? {
    let dir = std.fs.cwd().openDir(folder, .{ .iterate = true }) catch return null;
    defer dir.close();
    let out = FolderListing{};
    let it = dir.iterate();
    while (true) {
        const entry_opt = it.next() catch return null;
        if (entry_opt == null) break;
        const entry = entry_opt.?;
        if (entry.kind == .file) {
            out.files.append(inFolder(folder, entry.name));
        } else if (entry.kind == .directory) {
            out.folders.append(inFolder(folder, entry.name));
        }
    }
    return move out;
}

pub fn listFilesBelow(folder: []const u8): OwnedList<OwnedBytes> {
    let pending = OwnedList<OwnedBytes>.init();
    pending.append(OwnedBytes.fromSlice(folder));
    let below = OwnedList<OwnedBytes>.init();
    while (pending.len() > 0) {
        let cur_opt = pending.pop();
        if (cur_opt == null) break;
        let cur = move cur_opt.?;
        if (listing := listFolder(cur.slice())) {
            for (f of listing.files.slice()) {
                below.append(OwnedBytes.fromSlice(f.slice()));
            }
            for (d of listing.folders.slice()) {
                if (!std.mem.eql(u8, aot_options.pathBasename(d.slice()), "node_modules")) {
                    pending.append(OwnedBytes.fromSlice(d.slice()));
                }
            }
            listing.~init();
        }
        cur.~init();
    }
    sortAndDedupBytes(*below);
    return move below;
}

pub fn isNativeProgram(path: []const u8): bool {
    if (!isRegularFile(path)) return false;
    let file = std.fs.cwd().openFile(path, .{}) catch return false;
    defer file.close();
    let head: [4]u8 = [ 0, 0, 0, 0 ];
    const n = file.readAll(head[0..]) catch return false;
    const s = head[0..n];
    if (std.mem.eql(u8, s, "\x7fELF")) return true;
    if (std.mem.startsWith(u8, s, "MZ")) return true;
    if (std.mem.eql(u8, s, "\xfe\xed\xfa\xce") || std.mem.eql(u8, s, "\xfe\xed\xfa\xcf")) return true;
    if (std.mem.eql(u8, s, "\xce\xfa\xed\xfe") || std.mem.eql(u8, s, "\xcf\xfa\xed\xfe")) return true;
    return std.mem.eql(u8, s, "\xca\xfe\xba\xbe");
}

pub fn isMachineCodeOfHost(path: []const u8): bool {
    if (!isRegularFile(path)) return false;
    let file = std.fs.cwd().openFile(path, .{}) catch return false;
    defer file.close();
    let head: [20]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ];
    const n = file.readAll(head[0..]) catch return false;
    if (n < 20) return false;
    if (builtin.os.tag == .macos) {
        if (std.mem.startsWith(u8, head[0..], "\xca\xfe\xba\xbe")) return true;
        if (!std.mem.startsWith(u8, head[0..], "\xcf\xfa\xed\xfe")) return false;
        const cpu_b0: u8 = if (builtin.cpu.arch == .aarch64) 0x0c else 0x07;
        return head[4] == cpu_b0 && head[5] == 0 && head[6] == 0 && head[7] == 1;
    } else if (builtin.os.tag == .windows) {
        return std.mem.startsWith(u8, head[0..], "MZ");
    } else {
        if (!std.mem.startsWith(u8, head[0..], "\x7fELF")) return false;
        const machine_lo: u8 = if (builtin.cpu.arch == .aarch64) 0xb7 else 0x3e;
        return head[18] == machine_lo && head[19] == 0;
    }
}

pub fn findNodeModulesParent(path: []const u8): ([]const u8)? {
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i == path.len || path[i] == '/' || path[i] == '\\') {
            const seg = path[start..i];
            if (std.mem.eql(u8, seg, "node_modules")) {
                const cut = if (start > 1) start - 1 else 0;
                return path[0..cut];
            }
            start = i + 1;
        }
    }
    return null;
}

pub fn findPackageRoot(path: []const u8): ([]const u8)? {
    let segs = OwnedList<[]const u8>.init();
    let ends = OwnedList<usize>.init();
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i == path.len || path[i] == '/' || path[i] == '\\') {
            segs.append(path[start..i]);
            ends.append(i);
            start = i + 1;
        }
    }
    let store_opt: usize? = null;
    let idx: usize = 0;
    for (s of segs.slice()) {
        if (std.mem.eql(u8, s, "node_modules")) store_opt = idx;
        idx += 1;
    }
    if (store_opt == null) return null;
    const store = store_opt.?;
    if (store + 1 >= segs.len()) return null;
    const next_seg = segs.slice()[store + 1];
    const is_scoped = next_seg.len > 0 && next_seg[0] == '@';
    const target_idx = store + (if (is_scoped) @as(usize, 2) else @as(usize, 1));
    if (target_idx >= ends.len()) return null;
    return path[0..ends.slice()[target_idx]];
}

pub fn isNearestPackageJson(entry_path: []const u8, path: []const u8): bool {
    if (!isPackageJson(path)) return false;
    const holder_opt = aot_options.pathDirname(path);
    if (holder_opt == null) return false;
    const holder = holder_opt.?;
    let current = aot_options.pathDirname(entry_path);
    while (cur := current) {
        let nearer = inFolder(cur, "package.json");
        if (std.mem.eql(u8, cur, holder) || fileExists(nearer.slice())) {
            return std.mem.eql(u8, cur, holder);
        }
        if (above := aot_options.pathDirname(cur)) {
            if (above.len < cur.len) {
                current = above;
            } else {
                break;
            }
        } else {
            break;
        }
    }
    return false;
}

pub fn isReachedThroughSymlink(asset: []const u8, path: []const u8): bool {
    let real_asset_opt = aot_options.realFilePath(asset);
    let real_path_opt = aot_options.realFilePath(path);
    if (real_asset_opt == null || real_path_opt == null) {
        if (real_asset_opt != null) { let a = move real_asset_opt.?; a.~init(); }
        if (real_path_opt != null) { let b = move real_path_opt.?; b.~init(); }
        return true;
    }
    let ra = move real_asset_opt.?;
    let rp = move real_path_opt.?;
    const r_ok = std.mem.startsWith(u8, rp.slice(), ra.slice());
    const p_ok = std.mem.startsWith(u8, path, asset);
    if (!r_ok || !p_ok) return true;
    return !std.mem.eql(u8, rp.slice()[ra.len()..], path[asset.len..]);
}

pub struct BundlerServices {
    context: BuildContext,
    user_defined_names: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    plugins: PluginRequests? = null,
    native_plugin_ctx: native_plugins.NativePluginContext = native_plugins.NativePluginContext{},
    native_hook: native_plugins.GetCodeForParseTaskFn? = null,
    embedded: EmbeddedFiles = EmbeddedFiles.init(),
    finders_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    file_finders: OwnedList<FileFinder> = OwnedList<FileFinder>.init(),
    refused_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    refused_names: OwnedList<RefusedName> = OwnedList<RefusedName>.init(),
    refused_data: OwnedBytes = OwnedBytes.init(),
    fs_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    files_for_file_system: FilesForFileSystem = FilesForFileSystem.init(),
    assets: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    assets_root: OwnedBytes = OwnedBytes.init(),
    names_wanted: NamesWanted,
    pkg_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    names_of_packages: NamesOfPackages = NamesOfPackages.init(),
    outfile_path: OwnedBytes? = null,
    resolve_hook: ResolveHookFn? = null,
    tsconfig_hook: TsconfigCheckFn? = null,

    static fn init(
        move context: BuildContext,
        user_defined_names: []const []const u8,
        move names_wanted: NamesWanted,
        move plugins: PluginRequests?,
    ): BundlerServices {
        let defs = OwnedList<OwnedBytes>.init();
        for (n of user_defined_names) { defs.append(OwnedBytes.fromSlice(n)); }
        return BundlerServices{
            context: move context,
            user_defined_names: move defs,
            plugins: move plugins,
            names_wanted: move names_wanted,
        };
    }

    fn setAssets(*_, asset_paths: []const []const u8, assets_root: []const u8) {
        for (*a of _.assets.sliceMut()) { a.~init(); }
        _.assets.~init();
        _.assets = OwnedList<OwnedBytes>.init();
        for (p of asset_paths) { _.assets.append(OwnedBytes.fromSlice(p)); }
        _.assets_root.~init();
        _.assets_root = OwnedBytes.fromSlice(assets_root);
    }

    fn takeNamesOfPackages(*_): NamesOfPackages {
        _.pkg_mutex.lock();
        defer _.pkg_mutex.unlock();
        let out = move _.names_of_packages;
        _.names_of_packages = NamesOfPackages.init();
        return move out;
    }

    fn takeRefusedNames(*_): OwnedList<RefusedName> {
        _.refused_mutex.lock();
        defer _.refused_mutex.unlock();
        let out = move _.refused_names;
        _.refused_names = OwnedList<RefusedName>.init();
        return move out;
    }

    fn takeRefusedData(*_): OwnedBytes {
        _.refused_mutex.lock();
        defer _.refused_mutex.unlock();
        let out = move _.refused_data;
        _.refused_data = OwnedBytes.init();
        return move out;
    }

    fn takeFilesForFileSystem(*_): FilesForFileSystem {
        _.fs_mutex.lock();
        let out = move _.files_for_file_system;
        _.files_for_file_system = FilesForFileSystem.init();
        _.fs_mutex.unlock();
        out.sortAndDedup();
        return move out;
    }

    fn takeInputsOfPages(*_): OwnedList<ModuleInput> {
        return _.embedded.takeInputsOfPages();
    }

    fn shutDown(*_): OwnedList<OutputFile> {
        if (_.plugins != null) {
            let p = move _.plugins.?;
            p.shutDown();
            p.~init();
            _.plugins = null;
        }
        return _.embedded.intoOutputFiles();
    }

    fn isFoundByPattern(*_, source_path: []const u8): bool {
        _.fs_mutex.lock();
        defer _.fs_mutex.unlock();
        for (f of _.files_for_file_system.data_found_by_patterns.slice()) {
            if (std.mem.eql(u8, f.slice(), source_path)) return true;
        }
        return false;
    }

    fn isNearCode(module_path: []const u8, source_path: []const u8): bool {
        if (isAtOrBelow(source_path, _.assets_root.slice())) return true;
        const root = aot_options.withoutTrailingSep(_.names_wanted.root_directory.slice());
        const levels = countLexicalLevelsAbove(root, source_path);
        return levels > 0 && levels <= countLexicalLevelsAbove(root, module_path);
    }

    fn readWebAssembly(source_path: []const u8): OwnedBytes? {
        if (!isRegularFile(source_path)) return null;
        const bytes = std.fs.cwd().readFileAlloc(std.heap.c_allocator, source_path, 256 * 1024 * 1024) catch return null;
        defer unsafe { std.heap.c_allocator.free(bytes); }
        if (!std.mem.startsWith(u8, bytes, "\x00asm\x01\x00\x00\x00")) return null;
        return OwnedBytes.fromSlice(bytes);
    }

    fn isWebAssemblyOfProject(module_path: []const u8, source_path: []const u8): bool {
        if (!std.mem.endsWith(u8, source_path, ".wasm")) return false;
        const base = aot_options.pathBasename(source_path);
        if (base.len > 0 && base[0] == '.') return false;
        if (findNodeModulesParent(source_path) != null) return false;
        if (!_.isNearCode(module_path, source_path)) return false;
        if (wasm := _.readWebAssembly(source_path)) {
            wasm.~init();
            return true;
        }
        return false;
    }

    fn isEmbeddableAsAsset(module_path: []const u8, source_path: []const u8): bool {
        let any_around = false;
        let all_symlinked = true;
        for (asset of _.assets.slice()) {
            if (isAtOrBelow(source_path, asset.slice())) {
                any_around = true;
                if (!isReachedThroughSymlink(asset.slice(), source_path)) {
                    all_symlinked = false;
                }
            }
        }
        const left_out = if (!any_around) _.isNearCode(module_path, source_path) else all_symlinked;
        return left_out && isRegularFile(source_path);
    }

    fn embedEligibleFile(*_, module_path: []const u8, source_path: []const u8): bool {
        if (_.names_wanted.runs_in_place) return false;
        for (asset of _.assets.slice()) {
            if (isAtOrBelow(source_path, asset.slice())) return false;
        }
        if (_.isFoundByPattern(source_path)) return false;
        const unlinked = findNodeModulesParent(source_path) ?? aot_options.pathDirname(source_path);
        if (folder := unlinked) {
            if (isReachedThroughSymlink(folder, source_path)) return false;
        } else {
            return false;
        }
        const root = aot_options.withoutTrailingSep(_.names_wanted.root_directory.slice());
        const mod_levels = countLexicalLevelsAbove(root, module_path);
        const highest: usize = if (mod_levels > 1) mod_levels else 1;
        const ok = countLexicalLevelsAbove(root, source_path) <= highest
            && isRegularFile(source_path)
            && isReadable(source_path);
        if (ok) {
            _.fs_mutex.lock();
            _.files_for_file_system.embed(source_path);
            _.fs_mutex.unlock();
        }
        return ok;
    }

    fn outfile(): ([]const u8)? {
        if (p := _.outfile_path) return p.slice();
        return null;
    }

    fn hasResolvePlugins(): bool { return _.plugins != null; }

    fn resolve(*_, request: ResolveRequest, log: *PluginLog): Resolution!aot_plugins.PluginError {
        if (_.plugins != null) {
            let p = *_.plugins.?;
            return p.resolve(request, log);
        }
        return Resolution.notHandled();
    }

    fn resolveAll(*_, requests: []const ResolveRequest): OwnedList<ResolveBatchResult> {
        if (_.plugins != null) {
            let p = *_.plugins.?;
            return p.resolveAll(requests);
        }
        let out = OwnedList<ResolveBatchResult>.init();
        let i: usize = 0;
        while (i < requests.len) : (i += 1) {
            out.append(ResolveBatchResult{});
        }
        return move out;
    }

    fn acquireFinder(*_): FileFinder {
        _.finders_mutex.lock();
        if (f := _.file_finders.pop()) {
            _.finders_mutex.unlock();
            return move f;
        }
        _.finders_mutex.unlock();
        const extra: [1][]const u8 = [ AOT_CONDITION ];
        const empty: [0][]const u8 = undefined;
        return FileFinder.init(
            _.context.bundle_ptr,
            false,
            empty[0..0],
            extra[0..1],
            false,
            _.resolve_hook,
            _.tsconfig_hook,
        );
    }

    fn releaseFinder(*_, move finder: FileFinder) {
        _.finders_mutex.lock();
        _.file_finders.append(move finder);
        _.finders_mutex.unlock();
    }

    fn isNamedByTsconfig(*_, search: FileSearch): bool {
        let finder = _.acquireFinder();
        const ans = finder.isNamedByTsconfig(search);
        _.releaseFinder(move finder);
        return ans;
    }

    fn findFile(*_, search: FileSearch): FoundCode {
        let finder = _.acquireFinder();
        let found = finder.find(search);
        _.releaseFinder(move finder);
        if (found.kind == .NotFound && found.failure.isRefusalOfPackageJson() && search.kind != .EntryPoint) {
            _.refused_mutex.lock();
            _.refused_names.append(RefusedName.init(
                search.directory,
                search.specifier,
                if (search.kind == .Require) .Require else .Import,
            ));
            _.refused_mutex.unlock();
        }
        return move found;
    }

    fn hasLoadPlugin(*_, module: ModuleName): bool {
        if (_.plugins != null) {
            let p = *_.plugins.?;
            if (p.hasLoadPlugin(module)) return true;
        }
        return native_plugins.hasBeforeParsePlugins(_.native_plugin_ctx);
    }

    fn load(*_, request: LoadRequest, log: *PluginLog): Loaded!ServiceError {
        let loaded = Loaded.notFound();
        if (_.plugins != null) {
            let p = *_.plugins.?;
            let res = p.load(request, log) catch return error.Failed;
            loaded.~init();
            loaded = move res;
        } else {
            loaded.~init();
            loaded = aot_plugins.loadedFromFile(request.readSource(), request.default_loader);
        }
        if (native_plugins.hasBeforeParsePlugins(_.native_plugin_ctx) && loaded.kind == .Source) {
            let nlog = native_plugins.PluginLog{};
            let task = native_plugins.createTask(_.native_plugin_ctx, request.module, loaded.contents.slice(), loaded.loader);
            if (cb := _.native_hook) {
                let active_loader = loaded.loader;
                let hook_res = cb(*task, *nlog, *active_loader);
                if (hook_res.status == .OkFromPlugin) {
                    let next = Loaded.source(hook_res.contents.slice(), active_loader, .Plugin);
                    loaded.~init();
                    loaded = move next;
                } else if (hook_res.status == .Error) {
                    log.addAndCount(Msg.init(.Err, hook_res.error_name));
                    return error.Failed;
                }
            }
        }
        return move loaded;
    }

    fn finishDeferredLoads(*_, log: *PluginLog): OwnedList<DeferredLoad> {
        if (_.plugins == null) return OwnedList<DeferredLoad>.init();
        let out = OwnedList<DeferredLoad>.init();
        let p = *_.plugins.?;
        let raw = p.finishDeferredLoads(log);
        for (*item of raw.sliceMut()) {
            let loaded = Loaded.notFound();
            if (item.loaded.kind == .Source) {
                loaded.~init();
                loaded = Loaded.source(item.loaded.contents.slice(), item.loaded.loader, item.loaded.origin);
            } else if (item.loaded.kind == .Deferred) {
                loaded.~init();
                loaded = Loaded.deferred();
            }
            out.append(DeferredLoad{
                namespace: OwnedBytes.fromSlice(item.namespace.slice()),
                path: OwnedBytes.fromSlice(item.path.slice()),
                ok: item.ok,
                loaded: move loaded,
            });
            item.~init();
        }
        return move out;
    }

    fn dataUrlLoader(url: []const u8): Loader? {
        if (!std.mem.startsWith(u8, url, "data:")) return null;
        const comma = std.mem.indexOfScalar(u8, url, ',') ?? return null;
        const meta = url[5..comma];
        if (std.mem.indexOf(u8, meta, "javascript") != null || std.mem.indexOf(u8, meta, "ecmascript") != null) {
            return .Tsx;
        }
        if (std.mem.indexOf(u8, meta, "json") != null) return .Json;
        return null;
    }

    fn decodeDataUrl(url: []const u8): OwnedBytes? {
        if (!std.mem.startsWith(u8, url, "data:")) return null;
        const comma = std.mem.indexOfScalar(u8, url, ',') ?? return null;
        const meta = url[5..comma];
        const body = url[comma + 1..];
        if (std.mem.endsWith(u8, meta, ";base64")) {
            const dec_len = std.base64.standard.Decoder.calcSizeForSlice(body) catch return null;
            let out = OwnedBytes.init();
            out.reserve(dec_len);
            unsafe {
                std.base64.standard.Decoder.decode(out.ptr[0..dec_len], body) catch return null;
            }
            out.len_val = dec_len;
            return move out;
        }
        return OwnedBytes.fromSlice(body);
    }

    fn loaderOfBlob(mime_opt: ([]const u8)?): Loader {
        if (mime_opt == null) return .File;
        const mime = mime_opt.?;
        if (mime.len == 0) return .File;
        for (b of mime) {
            if (b < 0x20 || b > 0x7E) return .File;
        }
        if (std.ascii.indexOfIgnoreCase(mime, "javascript") != null) return .Js;
        if (std.ascii.indexOfIgnoreCase(mime, "json") != null) return .Json;
        if (std.ascii.indexOfIgnoreCase(mime, "css") != null) return .Css;
        return .File;
    }

    fn assetPathsIgnoreContents(): bool {
        return aot_assets.assetPathsIgnoreContents(_.context);
    }

    fn setEmbeddedContents(*_, file: SourceFile, log: *AssetLog)!aot_assets.AssetError {
        return _.embedded.setContents(_.context, file, log);
    }

    fn keepWhereTextIsRefused(*_, refused: RefusedText) {
        let encoded = encodeRefusedData(refused);
        _.refused_mutex.lock();
        _.refused_data.appendSlice(encoded.slice());
        _.refused_mutex.unlock();
    }

    fn keepBytesOfDataFile(*_, source_path: []const u8) {
        _.fs_mutex.lock();
        _.files_for_file_system.data_found_by_patterns.append(OwnedBytes.fromSlice(source_path));
        _.fs_mutex.unlock();
    }

    fn keepPathOfCodeThatFileSystemSees(*_, source_path: []const u8) {
        _.fs_mutex.lock();
        _.files_for_file_system.code_seen.append(OwnedBytes.fromSlice(source_path));
        _.fs_mutex.unlock();
    }

    fn embedsAssets(): bool {
        return _.assets.len() > 0 && !_.names_wanted.runs_in_place;
    }

    fn highestAssetLevel(): usize {
        if (_.names_wanted.runs_in_place) return 0;
        const root = aot_options.withoutTrailingSep(_.names_wanted.root_directory.slice());
        let max_lv: usize = 0;
        for (asset of _.assets.slice()) {
            const lv = countLevelsAbove(root, asset.slice());
            if (lv > max_lv) max_lv = lv;
        }
        return max_lv;
    }

    fn isEmbeddableOnlyByAsset(*_, module_path: []const u8, source_path: []const u8): bool {
        return !_.isFoundByPattern(source_path) && _.isEmbeddableAsAsset(module_path, source_path);
    }

    fn isInAsset(source_path: []const u8): bool {
        for (asset of _.assets.slice()) {
            if (isAtOrBelow(source_path, asset.slice())) return true;
        }
        return false;
    }

    fn findPackageFolder(module_path: []const u8): OwnedBytes? {
        if (root := findPackageRoot(module_path)) return OwnedBytes.fromSlice(root);
        return null;
    }

    fn searchMissesManifest(*_, module_path: []const u8, folder: []const u8): bool {
        const root_opt = findPackageRoot(module_path);
        if (root_opt == null) return false;
        const root = root_opt.?;
        if (_.names_wanted.runs_in_place || !isDirectory(folder)) return false;

        _.fs_mutex.lock();
        let nearest: ([]const u8)? = null;
        let nearest_len: usize = 0;
        for (m of _.files_for_file_system.embedded_manifests.slice()) {
            if (above := aot_options.pathDirname(m.slice())) {
                if (isAtOrBelow(folder, above) && m.len() >= nearest_len) {
                    nearest = above;
                    nearest_len = m.len();
                }
            }
        }
        let nearest_copy: OwnedBytes? = null;
        if (n := nearest) nearest_copy = OwnedBytes.fromSlice(n);
        _.fs_mutex.unlock();

        if (nearest_copy == null && isAtOrBelow(folder, root)) return false;
        let cur: ([]const u8)? = folder;
        while (above := cur) {
            if (nc := nearest_copy) {
                if (std.mem.eql(u8, nc.slice(), above)) {
                    nc.~init();
                    return false;
                }
            }
            let manifest = inFolder(above, "package.json");
            if (fileExists(manifest.slice())) {
                if (nearest_copy != null) { let nc = move nearest_copy.?; nc.~init(); }
                return true;
            }
            cur = aot_options.pathDirname(above);
            if (next := cur) {
                if (next.len >= above.len) break;
            }
        }
        if (nearest_copy != null) { let nc = move nearest_copy.?; nc.~init(); }
        return false;
    }

    fn isOwnModuleOfProject(module_path: []const u8): bool {
        return !_.names_wanted.runs_in_place && findNodeModulesParent(module_path) == null;
    }

    fn isOnDisk(module_path: []const u8, source_path: []const u8): bool {
        return !_.names_wanted.runs_in_place && _.isNearCode(module_path, source_path) && fileExists(source_path);
    }

    fn isEmbeddingUndecided(*_, module_path: []const u8, source_path: []const u8): bool {
        return _.isFoundByPattern(source_path) && _.isEmbeddableAsAsset(module_path, source_path);
    }

    fn isAssetUnreachable(module_path: []const u8, source_path: []const u8): bool {
        const root = aot_options.withoutTrailingSep(_.names_wanted.root_directory.slice());
        if (_.names_wanted.runs_in_place || isAtOrBelow(source_path, root)) return false;
        return _.isInAsset(source_path)
            && countLexicalLevelsAbove(root, source_path) >= 2
            && countLevelsAbove(root, module_path) == 0
            && fileExists(source_path);
    }

    fn isEmbeddedImplicitly(*_, source_path: []const u8): bool {
        _.fs_mutex.lock();
        defer _.fs_mutex.unlock();
        return _.files_for_file_system.containsEmbedded(source_path);
    }

    fn embedFileImplicitly(*_, entry_path: []const u8, module_path: []const u8, source_path: []const u8): bool {
        const eligible = isInstalledPackageFile(source_path)
            || isNearestPackageJson(entry_path, source_path)
            || _.isWebAssemblyOfProject(module_path, source_path);
        return eligible && _.embedEligibleFile(module_path, source_path);
    }

    fn embedNamedFile(*_, module_path: []const u8, source_path: []const u8): bool {
        const of_pkg = isInstalledPackageFile(source_path)
            && !isPackageJson(source_path)
            && !isNativeProgram(source_path);
        return (of_pkg || _.isWebAssemblyOfProject(module_path, source_path))
            && _.embedEligibleFile(module_path, source_path);
    }

    fn listFilesToEmbed(folder: []const u8, reaches_below: bool): OwnedList<OwnedBytes> {
        const clean = aot_options.withoutTrailingSep(folder);
        if (reaches_below && isInstalledPackageFile(clean)) {
            return listFilesBelow(clean);
        }
        if (!reaches_below && findNodeModulesParent(clean) != null) {
            if (listing := listFolder(clean)) {
                let out = OwnedList<OwnedBytes>.init();
                for (f of listing.files.slice()) { out.append(OwnedBytes.fromSlice(f.slice())); }
                listing.~init();
                return move out;
            }
        }
        return OwnedList<OwnedBytes>.init();
    }

    fn listAddonsOfPackage(folder: []const u8): OwnedList<OwnedBytes> {
        if (_.names_wanted.runs_in_place) return OwnedList<OwnedBytes>.init();
        let out = OwnedList<OwnedBytes>.init();
        let all = listFilesBelow(folder);
        let candidates = OwnedList<OwnedBytes>.init();
        for (p of all.slice()) {
            const ps = p.slice();
            if (std.mem.endsWith(u8, ps, ".node") && isInstalledPackageFile(ps) && isMachineCodeOfHost(ps)) {
                candidates.append(OwnedBytes.fromSlice(ps));
            }
        }
        for (*a of all.sliceMut()) { a.~init(); }
        sortByLength(candidates.sliceMut());
        let seen_contents = OwnedList<OwnedBytes>.init();
        for (p of candidates.slice()) {
            const bytes = std.fs.cwd().readFileAlloc(std.heap.c_allocator, p.slice(), 128 * 1024 * 1024) catch continue;
            let dup_content = false;
            for (prev of seen_contents.slice()) {
                if (std.mem.eql(u8, prev.slice(), bytes)) { dup_content = true; break; }
            }
            const is_copy = dup_content && std.mem.indexOf(u8, p.slice(), "obj.target") != null;
            seen_contents.append(OwnedBytes.fromSlice(bytes));
            unsafe { std.heap.c_allocator.free(bytes); }
            if (!is_copy) out.append(OwnedBytes.fromSlice(p.slice()));
        }
        for (*c of candidates.sliceMut()) { c.~init(); }
        for (*s of seen_contents.sliceMut()) { s.~init(); }
        return move out;
    }

    fn listLibrariesBesideAddon(addon: []const u8): OwnedList<OwnedBytes> {
        if (!isInstalledPackageFile(addon)) return OwnedList<OwnedBytes>.init();
        let out = OwnedList<OwnedBytes>.init();
        if (folder := aot_options.pathDirname(addon)) {
            if (listing := listFolder(folder)) {
                for (f of listing.files.slice()) {
                    const fs = f.slice();
                    if (aot_assets.isSharedLibraryName(fs) && isMachineCodeOfHost(fs)) {
                        out.append(OwnedBytes.fromSlice(fs));
                    }
                }
                listing.~init();
            }
        }
        return move out;
    }

    fn listExcludedFolder(folder: []const u8): OwnedList<OwnedBytes>? {
        const clean = aot_options.withoutTrailingSep(folder);
        for (asset of _.assets.slice()) {
            if (isAtOrBelow(clean, asset.slice())) return null;
        }
        if (!isAtOrBelow(clean, _.assets_root.slice())) return null;
        if (listing := listFolder(clean)) {
            let out = OwnedList<OwnedBytes>.init();
            for (f of listing.files.slice()) { out.append(OwnedBytes.fromSlice(f.slice())); }
            listing.~init();
            return move out;
        }
        return null;
    }

    fn findSymlinkInAsset(source_path: []const u8): OwnedBytes? {
        let best_asset: ([]const u8)? = null;
        let best_len: usize = 0;
        for (asset of _.assets.slice()) {
            const as_s = asset.slice();
            if (isAtOrBelow(source_path, as_s) && as_s.len >= best_len) {
                best_asset = as_s;
                best_len = as_s.len;
            }
        }
        if (best_asset == null) return null;
        const asset = best_asset.?;
        let pos = asset.len + 1;
        while (pos <= source_path.len) : (pos += 1) {
            if (pos == source_path.len || source_path[pos] == '/' || source_path[pos] == '\\') {
                const prefix = source_path[0..pos];
                if (isReachedThroughSymlink(asset, prefix)) {
                    return OwnedBytes.fromSlice(prefix);
                }
            }
        }
        return null;
    }

    fn warnIfNotEmbedded(*_, source_path: []const u8, move warning: Msg) {
        _.fs_mutex.lock();
        _.files_for_file_system.warnings_if_not_embedded.append(WarningEntry{
            source_path: OwnedBytes.fromSlice(source_path),
            warning: move warning,
        });
        _.fs_mutex.unlock();
    }

    fn checkEmbeddedFiles(*_, log: *AssetLog)!aot_assets.AssetError {
        return _.embedded.checkNames(log);
    }

    ~init() {
        _.context.~init();
        for (*u of _.user_defined_names.sliceMut()) { u.~init(); }
        _.user_defined_names.~init();
        if (_.plugins != null) {
            let p = move _.plugins.?;
            p.~init();
            _.plugins = null;
        }
        _.embedded.~init();
        for (*f of _.file_finders.sliceMut()) { f.~init(); }
        _.file_finders.~init();
        for (*r of _.refused_names.sliceMut()) { r.~init(); }
        _.refused_names.~init();
        _.refused_data.~init();
        _.files_for_file_system.~init();
        for (*a of _.assets.sliceMut()) { a.~init(); }
        _.assets.~init();
        _.assets_root.~init();
        _.names_wanted.~init();
        _.names_of_packages.~init();
        if (_.outfile_path != null) {
            let o = move _.outfile_path.?;
            o.~init();
            _.outfile_path = null;
        }
    }
}

fn sortByLength(items: []OwnedBytes) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0 && items[j].len() < items[j - 1].len()) : (j -= 1) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
        }
    }
}

fn sortAndDedupBytes(list: *OwnedList<OwnedBytes>) {
    let slice = list.sliceMut();
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        let j = i;
        while (j > 0 && std.mem.order(u8, slice[j].slice(), slice[j - 1].slice()) == .lt) : (j -= 1) {
            const tmp = slice[j - 1];
            slice[j - 1] = slice[j];
            slice[j] = tmp;
        }
    }
    let out = OwnedList<OwnedBytes>.init();
    for (item of list.slice()) {
        if (out.len() == 0 || !std.mem.eql(u8, out.slice()[out.len() - 1].slice(), item.slice())) {
            out.append(OwnedBytes.fromSlice(item.slice()));
        }
    }
    for (*old of list.sliceMut()) { old.~init(); }
    list.~init();
    list.* = move out;
}

fn compareWarnings(a: WarningEntry, b: WarningEntry): std.math.Order {
    const f_ord = std.mem.order(u8, a.warning.file.slice(), b.warning.file.slice());
    if (f_ord != .eq) return f_ord;
    if (a.warning.line != b.warning.line) return if (a.warning.line < b.warning.line) .lt else .gt;
    if (a.warning.column != b.warning.column) return if (a.warning.column < b.warning.column) .lt else .gt;
    return std.mem.order(u8, a.warning.text.slice(), b.warning.text.slice());
}

fn sortAndDedupWarnings(list: *OwnedList<WarningEntry>) {
    let slice = list.sliceMut();
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        let j = i;
        while (j > 0 && compareWarnings(slice[j], slice[j - 1]) == .lt) : (j -= 1) {
            const tmp = slice[j - 1];
            slice[j - 1] = slice[j];
            slice[j] = tmp;
        }
    }
    let out = OwnedList<WarningEntry>.init();
    for (item of list.slice()) {
        if (out.len() == 0 || compareWarnings(out.slice()[out.len() - 1], item) != .eq) {
            out.append(item.cloneEntry());
        }
    }
    for (*old of list.sliceMut()) { old.~init(); }
    list.~init();
    list.* = move out;
}

/// Self-check verifying plugin-less service defaults, package path helpers, and data URL parsing.
pub fn runSelfCheck(): bool {
    let ctx = BuildContext.init(null, "/$bunfs/root/", "/project", "/project", "");
    let wanted = NamesWanted.init(true, false, "/project");
    let empty_defs: [0][]const u8 = undefined;
    let svc = BundlerServices.init(move ctx, empty_defs[0..0], move wanted, null);
    if (svc.hasLoadPlugin(ModuleName{ namespace: "file", path: "/project/a.ts" })) return false;
    if (svc.hasLoadPlugin(ModuleName{ namespace: "virtual", path: "/project/a.ts" })) return false;
    if (findNodeModulesParent("/app/node_modules/pkg/index.js") == null) return false;
    if (findPackageRoot("/app/node_modules/@scope/pkg/lib/a.js") == null) return false;
    if (svc.dataUrlLoader("data:application/json;base64,e30=") != .Json) return false;
    if (svc.dataUrlLoader("data:text/javascript,export default 1") != .Tsx) return false;
    let outs = svc.shutDown();
    const ok = outs.len() == 0;
    for (*o of outs.sliceMut()) { o.~init(); }
    return ok;
}
