// Source: bun-v1.5.0 src/sema/driver/incremental.rs | Eco: standalone
//! Incremental type-checking driver: reuses prior check results for unaffected files.

pub type FileId = u32;
pub type Sym = u64;

pub const EXTENSION: []const u8 = ".bun-check.tsbuildinfo";
pub const MIN_STAMPS_TO_SAVE: usize = 32;
pub const LISTING_OPTIONS: [3][]const u8 = [ "listFiles", "explainFiles", "traceResolution" ];
pub const COULD_NOT_WRITE_FILE: u32 = 5033;
pub const REPORTS_ONCE: []const u8 = "reports once";
pub const NO_FILE: u32 = 0xFFFF_FFFF;
pub const NO_STAMP: u64 = 0;

pub const HAS_INCLUDE_PROBLEMS: u32 = 1 << 0;
pub const IS_CHECKED: u32 = 1 << 1;
pub const IS_PENDING: u32 = 1 << 2;
pub const IS_UNPARSED: u32 = 1 << 3;
pub const SEARCHES_PROGRAM: u32 = 1 << 4;
pub const SHARES_ERRORS: u32 = 1 << 5;
pub const SPECIFIES_ESM: u32 = 1 << 6;

pub enum Incremental: u8 {
    Never,
    AsConfigured,
    Afresh,
}

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }

pub enum Need: u8 {
    None,
    Place,
    Name,
    Imports,
    All,

    fn rank(): u8 { return @intFromEnum(_); }
}

pub enum QueryKind: u8 {
    Read,
    IsFile,
    IsDir,
    ListDir,
}

pub struct Buf<T> {
    ptr: ([*]T)? = null,
    len: usize = 0,
    cap: usize = 0,

    ~init() {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn mutSlice(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    fn push(*_, val: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.ptr != null)
                    std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = val; }
            _.len += 1;
        }
    }

    fn clear(*_) { _.len = 0; }
    fn extendSlice(*_, items: []const T) { for (it of items) _.push(it); }
    fn fill(*_, count: usize, val: T) { let i: usize = 0; while (i < count) : (i += 1) _.push(val); }
}

pub struct Encounter {
    visited: FileId = 0,
    file: FileId = 0,
    hash: u64 = 0,
}

pub struct VarianceEntry {
    file: FileId = 0,
    measured: [2]u64 = [ 0, 0 ],
}

pub struct Diagnostic {
    file: FileId? = null,
    code: u32 = 0,
    path: []const u8 = "",
    text: []const u8 = "",
    related_paths: []const []const u8 = [],
}

pub struct DeclarationOutput {
    path: []const u8 = "",
    content: []const u8 = "",
}

pub struct Report {
    diagnostics: Buf<Diagnostic> = Buf<Diagnostic>{},
    declaration_files: Buf<DeclarationOutput> = Buf<DeclarationOutput>{},
    incomplete_count: usize = 0,
    has_bun_types_installed: bool = false,
    files_checked: usize = 0,
    files_reused: usize = 0,
    files_not_checked: usize = 0,
    load_time_ns: u64 = 0,
    check_time_ns: u64 = 0,

    ~init() {}
}

pub struct Found {
    semantic: Buf<Diagnostic> = Buf<Diagnostic>{},
    declaration: Buf<Diagnostic> = Buf<Diagnostic>{},
    searching: Buf<FileId> = Buf<FileId>{},
    variances: Buf<VarianceEntry> = Buf<VarianceEntry>{},
    sharing: Buf<FileId> = Buf<FileId>{},
    reporting_once: Buf<FileId> = Buf<FileId>{},
    encounters: Buf<Encounter> = Buf<Encounter>{},

    ~init() {}
}

pub struct Edge {
    specifier: u64 = 0,
    target: u32 = NO_FILE,
    mode: u8 = 0,
}

pub struct FileFacts {
    stamp: u64 = NO_STAMP,
    text: u64 = 0,
    format: u8 = 0,
    links: u64 = 0,
    reported_once: u64 = 0,
    first_importer: u32 = NO_FILE,
}

pub struct FileResults {
    encounters: Buf<u64> = Buf<u64>{},
    related: Buf<u64> = Buf<u64>{},
    semantic_bytes: Buf<u8> = Buf<u8>{},
    declaration_bytes: Buf<u8> = Buf<u8>{},
    declaration_file: ([]const u8)? = null,

    fn reset(*_) {
        _.encounters.clear();
        _.related.clear();
        _.semantic_bytes.clear();
        _.declaration_bytes.clear();
        _.declaration_file = null;
    }

    ~init() {}
}

pub struct FileState {
    path: []const u8 = "",
    flags: u32 = 0,
    facts: FileFacts = FileFacts{},
    results: FileResults = FileResults{},
    edges: Buf<Edge> = Buf<Edge>{},
    redirects: Buf<u32> = Buf<u32>{},
    variances: Buf<[2]u64> = Buf<[2]u64>{},
    surface_specifiers_hash: u64 = 0,

    fn has(flag: u32): bool { return (_.flags & flag) != 0; }
    fn set(*_, flag: u32, on: bool) {
        if (on) _.flags |= flag else _.flags &= ~flag;
    }

    ~init() {}
}

pub struct Query {
    kind: QueryKind = .Read,
    path: []const u8 = "",
    expected_hash: u64 = 0,
}

pub struct State {
    config_path: []const u8 = "",
    roots: u64 = 0,
    disputed: u64 = 0,
    has_bun_types_installed: bool = false,
    has_tail: bool = false,
    queries: Buf<Query> = Buf<Query>{},
    files_len: usize = 0,

    ~init() {}
}

pub struct RawOption {
    name: []const u8 = "",
    str_val: ([]const u8)? = null,
    bool_val: bool? = null,
    serialized: []const u8 = "",
}

pub struct PathMapping {
    pattern: []const u8 = "",
    substitutions: []const []const u8 = [],
}

pub struct ProjectOptions {
    is_incremental: bool = false,
    no_check: bool = false,
    is_build: bool = false,
    is_only_checked: bool = false,
    writes_declaration_files: bool = false,
    emits_despite_errors: bool = false,
    paths_base_dir: []const u8 = "",
    paths: []const PathMapping = [],
    include_specs: []const []const u8 = [],
    file_specs: []const []const u8 = [],
    has_content_mapper_exts: bool = false,
}

pub struct Project {
    config_path: []const u8 = "",
    build_info_name: []const u8 = "",
    options: ProjectOptions = ProjectOptions{},
    raw_compiler_options: []const RawOption = [],
    files: []const []const u8 = [],
    errors_len: usize = 0,
}

pub struct Request {
    incremental: Incremental = .Never,
    build: bool = false,
    cwd: []const u8 = "",
    threads: usize = 1,
    paths_len: usize = 0,
}

pub struct Fingerprint {
    options: u64 = 0,
    roots: u64 = 0,

    static fn of(project: Project): Fingerprint {
        let opts = hashOfBytes(basenameOf(project.config_path));
        for (opt of project.raw_compiler_options) {
            if (isIgnoredOption(opt.name)) continue;
            opts = hashCombine(opts, hashOfBytes(opt.name));
            if (s := opt.str_val) {
                opts = hashCombine(opts, hashInProject(project, s));
            } else {
                opts = hashCombine(opts, hashOfBytes(opt.serialized));
            }
        }
        for (pm of project.options.paths) {
            opts = hashCombine(opts, hashOfBytes(pm.pattern));
            opts = hashCombine(opts, @intCast(pm.substitutions.len));
            for (sub of pm.substitutions) {
                opts = hashCombine(opts, hashInProject(project, sub));
            }
        }
        opts = hashCombine(opts, hashInProject(project, project.options.paths_base_dir));

        let roots = hashOfBytes(project.config_path);
        for (f of project.files) roots = hashCombine(roots, hashOfBytes(f));
        for (inc of project.options.include_specs) roots = hashCombine(roots, hashOfBytes(inc));
        for (fs of project.options.file_specs) roots = hashCombine(roots, hashOfBytes(fs));
        return Fingerprint{ options: opts, roots: roots };
    }
}

pub struct VersionPair {
    stamp: u64 = NO_STAMP,
    text: u64 = 0,
}

pub type OptVersion = VersionPair?;
pub type OptBytes = ([]const u8)?;

pub struct HostView {
    ctx: *!? = null,
    case_sensitivity: CaseSensitivity = .Sensitive,
    has_content_mappers: bool = false,
    version_tag: []const u8 = "1.5.0",
    read_fn: (*const fn (*!?, []const u8) OptBytes)? = null,
    is_regular_file_fn: (*const fn (*!?, []const u8) bool)? = null,
    stamp_version_fn: (*const fn (*!?, []const u8, u64, u64) OptVersion)? = null,
    query_holds_fn: (*const fn (*!?, Query) bool)? = null,
    is_outdated_fn: (*const fn (*!?) bool)? = null,
    surface_specifiers_fn: (*const fn (*!?, []const u8, bool, []const u8) u64)? = null,

    fn read(path: []const u8): ([]const u8)? {
        if (f := _.read_fn) return f(_.ctx, path);
        return null;
    }
    fn isRegularFile(path: []const u8): bool {
        if (f := _.is_regular_file_fn) return f(_.ctx, path);
        return false;
    }
    fn stampVersion(path: []const u8, prev_stamp: u64, prev_text: u64): VersionPair? {
        if (f := _.stamp_version_fn) return f(_.ctx, path, prev_stamp, prev_text);
        return null;
    }
    fn queryHolds(q: Query): bool {
        if (f := _.query_holds_fn) return f(_.ctx, q);
        return true;
    }
    fn isOutdated(): bool {
        if (f := _.is_outdated_fn) return f(_.ctx);
        return false;
    }
    fn surfaceSpecifiersHash(path: []const u8, is_esm: bool, text: []const u8): u64 {
        if (f := _.surface_specifiers_fn) return f(_.ctx, path, is_esm, text);
        return hashOfBytes(text);
    }
}

pub struct Context {
    host: HostView = HostView{},
    request: Request = Request{},
    references: []const Fingerprint = [],
    is_reported: bool = false,
}

pub fn hashOfBytes(bytes: []const u8): u64 {
    let h: u64 = 0xcbf2_9ce4_8422_2325;
    for (b of bytes) {
        h ^= b;
        h *%= 0x0100_0000_01b3;
    }
    return h;
}

pub fn hashCombine(a: u64, b: u64): u64 {
    let x = a ^ (b +% 0x9e37_79b9_7f4a_7c15 +% (a << 6) +% (a >> 2));
    x ^= x >> 30;
    x *%= 0xbf58_476d_1ce4_e5b9;
    return x ^ (x >> 27);
}

pub fn basenameOf(path: []const u8): []const u8 {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[slash + 1 ..];
    }
    return path;
}

pub fn parentDirectory(path: []const u8): []const u8 {
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return path[0..slash];
    }
    return "";
}

fn isIgnoredOption(name: []const u8): bool {
    if (std.mem.eql(u8, name, "pretty") || std.mem.eql(u8, name, "quiet") || std.mem.eql(u8, name, "tsBuildInfoFile")) {
        return true;
    }
    for (lo of LISTING_OPTIONS) {
        if (std.mem.eql(u8, name, lo)) return true;
    }
    return false;
}

fn isWindowsDrivePath(text: []const u8): bool {
    if (text.len < 3) return false;
    const c0 = text[0];
    const is_alpha = (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z');
    return is_alpha && text[1] == ':' && (text[2] == '/' || text[2] == '\\');
}

pub fn hashInProject(project: Project, text: []const u8): u64 {
    const dir = parentDirectory(project.config_path);
    if (dir.len == 0) return hashCombine(0, hashOfBytes(text));
    if (text.len > 0 && text[0] == '/') {
        if (std.mem.startsWith(u8, text, dir)) {
            return hashCombine(1, hashOfBytes(text[dir.len..]));
        }
        return hashCombine(1, hashOfBytes(text));
    }
    if (isWindowsDrivePath(text)) {
        return hashCombine(1, hashCombine(hashOfBytes(dir), hashOfBytes(text)));
    }
    return hashCombine(0, hashOfBytes(text));
}

pub fn isSetTo(project: Project, option: []const u8, val: bool): bool {
    for (opt of project.raw_compiler_options) {
        if (std.mem.eql(u8, opt.name, option)) {
            if (b := opt.bool_val) return b == val;
        }
    }
    return false;
}

pub fn isOn(project: Project, option: []const u8): bool {
    return isSetTo(project, option, true);
}

pub fn hasListingOption(project: Project): bool {
    for (opt of LISTING_OPTIONS) {
        if (isOn(project, opt)) return true;
    }
    return false;
}

pub fn pathOfState(project: Project, context: Context, out: *Buf<u8>): bool {
    out.clear();
    const opts = project.options;
    const req = context.request;
    const is_inc = req.incremental != .Never
        && context.is_reported
        && (opts.is_incremental || (req.build && !isSetTo(project, "incremental", false)))
        && req.paths_len == 0
        && project.errors_len == 0
        && !(opts.no_check || isOn(project, "listFilesOnly"));
    if (!is_inc || project.config_path.len == 0 || project.build_info_name.len == 0) {
        return false;
    }
    const name = project.build_info_name;
    const stem = if (std.mem.endsWith(u8, name, ".tsbuildinfo"))
        name[0 .. name.len - ".tsbuildinfo".len]
    else
        name;
    out.extendSlice(stem);
    out.extendSlice(EXTENSION);
    return true;
}

pub fn computeStateKey(context: Context, project: Project, own_fp: Fingerprint): u64 {
    let key = hashOfBytes(context.host.version_tag);
    key = hashCombine(key, hashInProject(project, context.request.cwd));
    key = hashCombine(key, @intCast(context.request.threads));
    key = hashCombine(key, if (context.host.case_sensitivity == .Sensitive) 1 else 0);
    key = hashCombine(key, if (project.options.is_build) 1 else 0);
    key = hashCombine(key, if (project.options.is_only_checked) 1 else 0);
    key = hashCombine(key, if (project.options.writes_declaration_files) 1 else 0);
    key = hashCombine(key, own_fp.options);
    for (ref_fp of context.references) {
        key = hashCombine(key, ref_fp.options);
    }
    return key;
}

pub fn computeRootsHash(context: Context, project: Project, own_fp: Fingerprint): u64 {
    let h = own_fp.roots;
    for (ref_fp of context.references) {
        h = hashCombine(h, ref_fp.roots);
    }
    if (cfg_bytes := context.host.read(project.config_path)) {
        h = hashCombine(h, hashOfBytes(cfg_bytes));
    }
    return h;
}

pub struct PathIndexEntry {
    path: []const u8 = "",
    index: u32 = NO_FILE,
}

pub struct PathIndex {
    entries: Buf<PathIndexEntry> = Buf<PathIndexEntry>{},

    static fn build(paths: []const []const u8): PathIndex {
        let idx = PathIndex{};
        let i: usize = 0;
        while (i < paths.len) : (i += 1) {
            idx.entries.push(PathIndexEntry{ path: paths[i], index: @intCast(i) });
        }
        return idx;
    }

    fn lookup(path: []const u8): u32 {
        for (e of _.entries.slice()) {
            if (std.mem.eql(u8, e.path, path)) return e.index;
        }
        return NO_FILE;
    }

    ~init() {}
}

pub struct EncounterFirstEntry {
    hash: u64 = 0,
    file_index: usize = 0,
}

pub struct FirstEncounters {
    entries: Buf<EncounterFirstEntry> = Buf<EncounterFirstEntry>{},

    fn setOrUpdate(*_, h: u64, file_idx: usize) {
        let sl = _.entries.mutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].hash == h) {
                sl[i].file_index = file_idx;
                return;
            }
        }
        _.entries.push(EncounterFirstEntry{ hash: h, file_index: file_idx });
    }

    fn equals(other: FirstEncounters): bool {
        const a = _.entries.slice();
        const b = other.entries.slice();
        if (a.len != b.len) return false;
        for (ea of a) {
            let found = false;
            for (eb of b) {
                if (ea.hash == eb.hash && ea.file_index == eb.file_index) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        }
        return true;
    }

    ~init() {}
}

pub fn validateNativePath(path: []const u8): bool {
    for (b of path) {
        if (b == 0) return false;
    }
    return true;
}

pub fn isReportedOnceCode(code: u32): bool {
    return code == 2318 || code == 2583 || code == 2584;
}

fn containsU64(arr: []const u64, target: u64): bool {
    for (v of arr) {
        if (v == target) return true;
    }
    return false;
}

fn containsVariance(arr: []const [2]u64, target: [2]u64): bool {
    for (v of arr) {
        if (v[0] == target[0] && v[1] == target[1]) return true;
    }
    return false;
}

fn sortAndDedupU64(buf: *Buf<u64>) {
    let sl = buf.mutSlice();
    let i: usize = 1;
    while (i < sl.len) : (i += 1) {
        const key = sl[i];
        let j = i;
        while (j > 0 && sl[j - 1] > key) {
            sl[j] = sl[j - 1];
            j -= 1;
        }
        sl[j] = key;
    }
    if (sl.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < sl.len) : (r += 1) {
        if (sl[r] != sl[w - 1]) {
            sl[w] = sl[r];
            w += 1;
        }
    }
    buf.len = w;
}

pub struct CheckDecision {
    reuse_all: bool = false,
    needs_full_program: bool = false,
    has_other_inputs: bool = false,
    should_save_stamps: bool = false,
    edited_indices: Buf<usize> = Buf<usize>{},

    ~init() {}
}

pub struct Check {
    context: Context = Context{},
    project: Project = Project{},
    state_path: Buf<u8> = Buf<u8>{},
    key: u64 = 0,
    roots: u64 = 0,

    static fn create(context: Context, project: Project, path_bytes: []const u8): Check {
        const own_fp = Fingerprint.of(project);
        let p = Buf<u8>{};
        p.extendSlice(path_bytes);
        return Check{
            context: context,
            project: project,
            state_path: move p,
            key: computeStateKey(context, project, own_fp),
            roots: computeRootsHash(context, project, own_fp),
        };
    }

    fn classifyRun(
        old_roots: u64,
        old_paths: []const []const u8,
        old_facts: *Buf<FileFacts>,
        old_queries: []const Query,
    ): CheckDecision {
        let dec_out = CheckDecision{};
        if (_.context.request.incremental == .Afresh || !_.context.host.isRegularFile(_.state_path.slice())) {
            dec_out.needs_full_program = true;
            dec_out.has_other_inputs = true;
            return dec_out;
        }
        if (old_roots != _.roots) {
            dec_out.needs_full_program = true;
            dec_out.has_other_inputs = true;
            return dec_out;
        }
        let has_other_inputs = false;
        for (q of old_queries) {
            if (!_.context.host.queryHolds(q)) {
                has_other_inputs = true;
                break;
            }
        }
        if (_.context.host.isOutdated()) {
            dec_out.reuse_all = true;
            return dec_out;
        }
        let facts_sl = old_facts.mutSlice();
        let new_stamps: usize = 0;
        let missing_version = false;
        let i: usize = 0;
        while (i < old_paths.len && i < facts_sl.len) : (i += 1) {
            if (ver := _.context.host.stampVersion(old_paths[i], facts_sl[i].stamp, facts_sl[i].text)) {
                if (facts_sl[i].stamp != ver.stamp) {
                    facts_sl[i].stamp = ver.stamp;
                    new_stamps += 1;
                }
                if (ver.text != facts_sl[i].text) {
                    dec_out.edited_indices.push(i);
                }
            } else {
                missing_version = true;
                break;
            }
        }
        if (has_other_inputs || missing_version) {
            dec_out.needs_full_program = true;
            dec_out.has_other_inputs = true;
            return dec_out;
        }
        if (hasListingOption(_.project)) {
            dec_out.needs_full_program = true;
            dec_out.has_other_inputs = false;
            return dec_out;
        }
        dec_out.should_save_stamps = new_stamps >= MIN_STAMPS_TO_SAVE;
        if (dec_out.edited_indices.len == 0) {
            dec_out.reuse_all = true;
        }
        return dec_out;
    }

    fn canUseEditFastPath(
        old_paths: []const []const u8,
        old_flags: []const u32,
        old_spec_hashes: []const u64,
        edited: []const usize,
    ): bool {
        for (idx of edited) {
            if (idx >= old_paths.len || idx >= old_flags.len || idx >= old_spec_hashes.len) return false;
            if ((old_flags[idx] & (SEARCHES_PROGRAM | HAS_INCLUDE_PROBLEMS)) != 0) return false;
            const text_opt = _.context.host.read(old_paths[idx]);
            if (text_opt == null) return false;
            const is_esm = (old_flags[idx] & SPECIFIES_ESM) != 0;
            const spec_hash = _.context.host.surfaceSpecifiersHash(old_paths[idx], is_esm, text_opt.?);
            if (spec_hash != old_spec_hashes[idx]) return false;
        }
        return true;
    }

    fn buildReferenceLine(path: []const u8, out: *Buf<u8>) {
        out.extendSlice("/// <reference path=\"");
        out.extendSlice(path);
        out.extendSlice("\" />\n");
    }

    fn filterRetainedQueries(queries: []const Query, source_paths: []const []const u8): Buf<Query> {
        let kept = Buf<Query>{};
        for (q of queries) {
            let keep = true;
            if (q.kind == .Read && std.mem.endsWith(u8, q.path, ".json")) {
                keep = true;
            } else if (q.kind == .Read || q.kind == .IsFile) {
                for (sp of source_paths) {
                    if (std.mem.eql(u8, sp, q.path)) {
                        keep = false;
                        break;
                    }
                }
            }
            if (keep) kept.push(q);
        }
        return kept;
    }

    fn applyFoundToFile(
        file_state: *FileState,
        file_index: u32,
        is_affected: bool,
        found: Found,
        index_of: []const u32,
        has_other_variances: *bool,
        is_replaced: *bool,
    ): bool {
        if (is_affected) {
            file_state.results.reset();
            file_state.facts.reported_once = 0;
            file_state.set(SEARCHES_PROGRAM | SHARES_ERRORS | IS_PENDING, false);
        }
        for (sid of found.searching.slice()) {
            const idx: usize = @intCast(sid);
            if (idx < index_of.len && index_of[idx] == file_index) {
                file_state.set(SEARCHES_PROGRAM, true);
            }
        }
        for (shid of found.sharing.slice()) {
            const idx: usize = @intCast(shid);
            if (idx < index_of.len && index_of[idx] == file_index) {
                file_state.set(SHARES_ERRORS, true);
            }
        }
        for (rid of found.reporting_once.slice()) {
            const idx: usize = @intCast(rid);
            if (idx < index_of.len && index_of[idx] == file_index) {
                file_state.facts.reported_once = hashCombine(file_state.facts.reported_once, hashOfBytes(REPORTS_ONCE));
            }
        }
        let repeat: u64 = 0;
        for (enc of found.encounters.slice()) {
            const vidx: usize = @intCast(enc.visited);
            if (vidx < index_of.len && index_of[vidx] == file_index) {
                const h = hashCombine(hashInProject(_.project, file_state.path), hashCombine(enc.hash, repeat));
                if (!containsU64(file_state.results.encounters.slice(), h)) {
                    file_state.results.encounters.push(h);
                }
                repeat += 1;
            }
        }
        for (diag of found.semantic.slice()) {
            if (df := diag.file) {
                const didx: usize = @intCast(df);
                if (didx < index_of.len && index_of[didx] == file_index) {
                    if (isReportedOnceCode(diag.code)) {
                        file_state.facts.reported_once = hashCombine(file_state.facts.reported_once, hashOfBytes(diag.text));
                    }
                    for (rp of diag.related_paths) {
                        file_state.results.related.push(hashOfBytes(rp));
                    }
                }
            }
        }
        sortAndDedupU64(*file_state.results.related);
        for (ve of found.variances.slice()) {
            const fidx: usize = @intCast(ve.file);
            if (fidx < index_of.len && index_of[fidx] == file_index) {
                if (!containsVariance(file_state.variances.slice(), ve.measured)) {
                    for (existing of file_state.variances.slice()) {
                        if (existing[0] == ve.measured[0]) has_other_variances.* = true;
                    }
                    file_state.variances.push(ve.measured);
                    is_replaced.* = true;
                }
            }
        }
        return true;
    }

    fn completeReport(
        report: *Report,
        checked_count: usize,
        has_bun_types: bool,
    ) {
        report.has_bun_types_installed = has_bun_types;
        if (checked_count >= report.files_checked) {
            report.files_reused = checked_count - report.files_checked;
        } else {
            report.files_reused = 0;
        }
        report.files_checked = checked_count;
    }

    fn canCheckIncrementally(): bool {
        if (_.context.host.has_content_mappers || _.project.options.has_content_mapper_exts) {
            return false;
        }
        return _.state_path.len > 0 && validateNativePath(_.state_path.slice());
    }

    ~init() {}
}

pub fn shouldCheckIncrementally(context: Context, project: Project): bool {
    if (context.host.has_content_mappers || project.options.has_content_mapper_exts) return false;
    let path_buf = Buf<u8>{};
    return pathOfState(project, context, *path_buf);
}

pub fn hashOfText(is_lib: bool, is_bundled: bool, text: []const u8): u64? {
    if (is_lib || is_bundled) return null;
    return hashOfBytes(text);
}

pub fn describeFile(
    host: HostView,
    path: []const u8,
    is_lib: bool,
    is_bundled: bool,
    specifies_esm: bool,
    format: u8,
    links: u64,
    text: []const u8,
    first_importer: u32,
    edges: []const Edge,
    redirects: []const u32,
): FileState {
    let fs = FileState{ path: path };
    fs.set(SPECIFIES_ESM, specifies_esm);
    let stamp: u64 = NO_STAMP;
    let text_hash: u64 = 0;
    if (th := hashOfText(is_lib, is_bundled, text)) {
        text_hash = th;
        if (ver := host.stampVersion(path, NO_STAMP, 0)) stamp = ver.stamp;
    } else {
        if (ver := host.stampVersion(path, NO_STAMP, 0)) {
            stamp = ver.stamp;
            text_hash = ver.text;
        }
    }
    fs.facts.stamp = stamp;
    fs.facts.text = text_hash;
    fs.facts.format = format;
    fs.facts.links = links;
    fs.facts.first_importer = first_importer;
    fs.edges.extendSlice(edges);
    fs.redirects.extendSlice(redirects);
    return fs;
}
