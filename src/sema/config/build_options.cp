// Source: bun-v1.5.0 src/sema/config/build_options.rs | Eco: standalone
//! Build/AOT tsconfig loading, compiler option overrides, `baseUrl` path rewriting, and project references.

pub enum RootFiles: u8 { Listed, Unlisted, Skipped }
pub enum ConfigErrorKind: u8 { Standard, Unreadable }
pub enum Written: u8 { None, Array }

pub const UNKNOWN_OPTION_CODE: u32 = 5023;
pub const OUTPUT_OPTIONS: [20]string = [
    "charset", "declarationDir", "declarationMap", "emitDeclarationOnly", "importHelpers",
    "importsNotUsedAsValues", "incremental", "inlineSourceMap", "inlineSources", "mapRoot",
    "noImplicitUseStrict", "out", "outDir", "outFile", "prepend", "preserveValueImports",
    "rootDir", "sourceMap", "sourceRoot", "tsBuildInfoFile",
];

pub struct OwnedStr {
    ptr: ([*]u8)? = null, len: usize = 0,
    static fn from(s: string): OwnedStr {
        if (s.len == 0) return OwnedStr{};
        const buf = (unsafe { std.heap.page_allocator.dupe(u8, s) }) catch return OwnedStr{};
        return OwnedStr{ ptr: buf.ptr, len: buf.len };
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.len]); } _.ptr = null; _.len = 0; } }
    fn bytes(): string { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }
    fn clone(): OwnedStr { return OwnedStr.from(_.bytes()); }
}

pub struct Buf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; return []; }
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

pub struct ConfigError {
    code: u32, kind: ConfigErrorKind = .Standard, first_arg: string = "",
    static fn new(code: u32, first_arg: string): ConfigError { return ConfigError{ code: code, kind: .Standard, first_arg: first_arg }; }
    static fn unreadable(code: u32, first_arg: string): ConfigError { return ConfigError{ code: code, kind: .Unreadable, first_arg: first_arg }; }
}

pub struct PathPattern {
    key: OwnedStr = .{},
    substitutions: Buf<OwnedStr> = .{},
}

pub union(enum) JsonVal {
    Null,
    Bool: bool,
    Str: OwnedStr,
    Paths: Buf<PathPattern>,

    fn asStr(): string? {
        return switch (_) {
            .Str s => s.bytes(),
            else => null,
        };
    }

    fn releaseInner(*_) {
        switch (_.*) {
            .Str s => {
                if (p := s.ptr) unsafe { std.heap.page_allocator.free(p[0..s.len]); }
            },
            .Paths p => {
                let list = p;
                for (*pat of list.sliceMut()) {
                    pat.key.~init();
                    for (*sub of pat.substitutions.sliceMut()) sub.~init();
                    pat.substitutions.~init();
                }
                if (lp := list.ptr) unsafe { std.heap.page_allocator.free(lp[0..list.cap]); }
            },
            else => {},
        }
        _.* = .Null;
    }
}

pub struct OptionEntry {
    key: OwnedStr = .{},
    val: JsonVal = .Null,

    fn releaseInner(*_) {
        _.key.~init();
        _.val.releaseInner();
    }
}

pub struct RawList {
    written: Written = .None,
    has_items: bool = false,
    items: Buf<OwnedStr> = .{},

    fn clearOwned(*_) {
        for (*it of _.items.sliceMut()) it.~init();
        _.items.len = 0;
    }
}

pub struct Raw {
    compiler: Buf<OptionEntry> = .{},
    files: RawList = .{},
    include: RawList = .{},
    exclude: RawList = .{},
    leaves_root_files_unlisted: bool = false,

    ~init() {
        for (*opt of _.compiler.sliceMut()) opt.releaseInner();
        _.files.clearOwned();
        _.include.clearOwned();
        _.exclude.clearOwned();
    }
}

pub struct OutputPair { output_dir: OwnedStr = .{}, root_dir: OwnedStr = .{} }

pub struct Options {
    declaration_dir: OwnedStr = .{},
    out_dir: OwnedStr = .{},
    root_dir: OwnedStr = .{},
    base_url: OwnedStr = .{},
    paths_base_dir: OwnedStr = .{},
    imports_need_no_extension: bool = false,
    use_define_for_class_fields: bool = true,
    emit_standard_class_fields: bool = true,
    keeps_type_errors_to_itself: bool = false,
    has_types: bool = false,
    types: Buf<OwnedStr> = .{},
    files: Buf<OwnedStr> = .{},
    referenced_outputs: Buf<OutputPair> = .{},
    type_roots: Buf<OwnedStr> = .{},
}

pub struct Project {
    config_path: OwnedStr = .{},
    files: Buf<OwnedStr> = .{},
    references: Buf<OwnedStr> = .{},
    has_unlisted_files: bool = false,
    options: Options = .{},
    errors: Buf<ConfigError> = .{},

    ~init() {
        for (*f of _.files.sliceMut()) f.~init();
        for (*r of _.references.sliceMut()) r.~init();
        for (*t of _.options.types.sliceMut()) t.~init();
        for (*f of _.options.files.sliceMut()) f.~init();
        for (*p of _.options.referenced_outputs.sliceMut()) { p.output_dir.~init(); p.root_dir.~init(); }
        for (*tr of _.options.type_roots.sliceMut()) tr.~init();
    }

    pub fn onlyHasReferences(): bool { return _.files.len == 0 && _.references.len > 0; }

    pub fn listFiles(*_, host: *const Host) {
        if (!_.has_unlisted_files) return;
        _.has_unlisted_files = false;
        host.list_unlisted_fn(_.config_path.bytes(), &_.files);
        for (*f of _.options.files.sliceMut()) f.~init();
        _.options.files.len = 0;
        for (f of _.files.slice()) _.options.files.push(f.clone());
    }
}

pub struct Host {
    case_sensitive: bool,
    is_file_fn: *const fn (string) bool,
    read_fn: *const fn (string) OwnedStr?,
    has_pkg_compiler_options_fn: *const fn (string) bool,
    parse_config_fn: *const fn (string, *Buf<ConfigError>) Raw?,
    list_unlisted_fn: *const fn (string, *Buf<OwnedStr>),
}

pub fn compileBuildOverrides(): Buf<OptionEntry> {
    let out: Buf<OptionEntry> = .{};
    out.push(OptionEntry{ key: OwnedStr.from("noEmit"), val: JsonVal{ Bool: true } });
    out.push(OptionEntry{ key: OwnedStr.from("allowImportingTsExtensions"), val: JsonVal{ Bool: true } });
    out.push(OptionEntry{ key: OwnedStr.from("noCheck"), val: JsonVal{ Bool: false } });
    out.push(OptionEntry{ key: OwnedStr.from("traceResolution"), val: JsonVal{ Bool: false } });
    return move out;
}

fn isOutputOption(name: string): bool {
    for (opt of OUTPUT_OPTIONS) { if (std.mem.eql(u8, opt, name)) return true; }
    return false;
}

fn eqIgnoreAsciiCaseAny(written: string, values: []const string): bool {
    for (v of values) { if (std.ascii.eqlIgnoreCase(written, v)) return true; }
    return false;
}

fn isRemovedAndMeansNothing(option: *const OptionEntry): bool {
    const key = option.key.bytes();
    if (std.mem.eql(u8, key, "downlevelIteration")) return true;
    if (std.mem.eql(u8, key, "alwaysStrict")
        || std.mem.eql(u8, key, "esModuleInterop")
        || std.mem.eql(u8, key, "allowSyntheticDefaultImports"))
    {
        return switch (option.val) { .Bool b => !b, else => false };
    }
    const written_opt = option.val.asStr();
    if (written_opt == null) return false;
    const written = written_opt.?;
    if (std.mem.eql(u8, key, "target")) {
        const vals: [1]string = ["es5"];
        return eqIgnoreAsciiCaseAny(written, vals[0..]);
    }
    if (std.mem.eql(u8, key, "module")) {
        const vals: [3]string = ["amd", "umd", "system"];
        return eqIgnoreAsciiCaseAny(written, vals[0..]);
    }
    if (std.mem.eql(u8, key, "moduleResolution")) {
        const vals: [3]string = ["node", "node10", "classic"];
        return eqIgnoreAsciiCaseAny(written, vals[0..]);
    }
    return false;
}

pub fn loadForBuild(host: *const Host, path: string): Project? { return load(host, path, .Listed); }
pub fn loadOptionsForBuild(host: *const Host, path: string): Project? { return load(host, path, .Skipped); }

pub fn loadForBuildWithUnlistedFiles(host: *const Host, path: string): Project? {
    let proj_opt = load(host, path, .Unlisted);
    if (proj_opt == null) return null;
    let project = proj_opt.?;
    if (project.references.len > 0) project.listFiles(host);
    return move project;
}

fn isSamePath(a: string, b: string, case_sensitive: bool): bool {
    return if (case_sensitive) std.mem.eql(u8, a, b) else std.ascii.eqlIgnoreCase(a, b);
}

fn parentDirectory(path: string): string {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) {
        return if (idx == 0) "/" else path[0..idx];
    }
    return "";
}

fn pathIsRelative(path: string): bool {
    return std.mem.eql(u8, path, ".") || std.mem.eql(u8, path, "..")
        || std.mem.startsWith(u8, path, "./") || std.mem.startsWith(u8, path, "../");
}

fn getRootLength(path: string): usize {
    if (path.len > 0 && path[0] == '/') return 1;
    if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) return 3;
    return 0;
}

fn startsWithConfigDirTemplate(path: string): bool { return std.mem.startsWith(u8, path, "${configDir}"); }

fn joinPath(base: string, rel: string): OwnedStr {
    let clean = rel;
    if (std.mem.startsWith(u8, clean, "./")) clean = clean[2..];
    if (base.len == 0) return OwnedStr.from(clean);
    const has_slash = std.mem.endsWith(u8, base, "/");
    const total = base.len + clean.len + (if (has_slash) @as(usize, 0) else @as(usize, 1));
    let buf = (unsafe { std.heap.page_allocator.alloc(u8, total) }) catch return OwnedStr{};
    @memcpy(buf[0..base.len], base);
    let pos = base.len;
    if (!has_slash) { buf[pos] = '/'; pos += 1; }
    @memcpy(buf[pos..pos + clean.len], clean);
    return OwnedStr{ ptr: buf.ptr, len: total };
}

fn substituteIfTemplate(written: string, base: string): OwnedStr? {
    const prefix = "${configDir}";
    if (!std.mem.startsWith(u8, written, prefix)) return null;
    const tail = written[prefix.len..];
    if (tail.len == 0) return OwnedStr.from(base);
    if (tail[0] == '/') return joinPath(base, tail[1..]);
    return joinPath(base, tail);
}

fn resolveConfigFileNameOfProjectReference(ref_path: string): OwnedStr {
    if (std.mem.endsWith(u8, ref_path, ".json")) return OwnedStr.from(ref_path);
    return joinPath(ref_path, "tsconfig.json");
}

fn mergeCompilerOptions(target: *Buf<OptionEntry>, overrides: *Buf<OptionEntry>) {
    for (*ov of overrides.sliceMut()) {
        let found = false;
        for (*cur of target.sliceMut()) {
            if (std.mem.eql(u8, cur.key.bytes(), ov.key.bytes())) {
                cur.val.releaseInner();
                cur.val = ov.val;
                ov.val = .Null;
                found = true;
                break;
            }
        }
        if (!found) {
            target.push(OptionEntry{ key: ov.key.clone(), val: ov.val });
            ov.val = .Null;
        }
    }
}

fn skipRootFiles(raw: *Raw) {
    raw.files.clearOwned();
    raw.files.written = .Array;
    raw.files.has_items = false;
    raw.include.clearOwned();
    raw.include.written = .Array;
    raw.include.has_items = true;
}

fn load(host: *const Host, path: string, root_files: RootFiles): Project? {
    let errors: Buf<ConfigError> = .{};
    let raw_opt = host.parse_config_fn(path, &errors);
    if (raw_opt == null) {
        if (bytes := host.read_fn(path)) {
            if (p := bytes.ptr) unsafe { std.heap.page_allocator.free(p[0..bytes.len]); }
            raw_opt = Raw{};
        } else {
            return null;
        }
    }
    let raw = raw_opt.?;
    return projectForBuild(host, path, move raw, move errors, root_files);
}

fn projectForBuild(
    host: *const Host,
    path: string,
    move raw_in: Raw,
    move errors_in: Buf<ConfigError>,
    root_files: RootFiles,
): Project {
    let raw = move raw_in;
    let errors = move errors_in;
    const base = parentDirectory(path);
    let keeps_type_errors = false;
    for (opt of raw.compiler.slice()) {
        if (std.mem.eql(u8, opt.key.bytes(), "noCheck")) {
            switch (opt.val) { .Bool b => { if (b) keeps_type_errors = true; }, else => {} }
        }
    }
    let overrides = compileBuildOverrides();
    mergeCompilerOptions(&raw.compiler, &overrides);
    for (*ov of overrides.sliceMut()) ov.releaseInner();
    excludeOutputDirectories(&raw, base);

    let w: usize = 0;
    let comp = raw.compiler.sliceMut();
    let ci: usize = 0;
    while (ci < comp.len) : (ci += 1) {
        if (!isOutputOption(comp[ci].key.bytes()) && !isRemovedAndMeansNothing(&comp[ci])) {
            comp[w] = comp[ci];
            w += 1;
        } else {
            comp[ci].releaseInner();
        }
    }
    raw.compiler.len = w;

    let ew: usize = 0;
    let errs = errors.sliceMut();
    let ei: usize = 0;
    while (ei < errs.len) : (ei += 1) {
        if (errs[ei].code != UNKNOWN_OPTION_CODE || !isOutputOption(errs[ei].first_arg)) {
            errs[ew] = errs[ei];
            ew += 1;
        }
    }
    errors.len = ew;

    const base_url = takeBaseUrl(&raw.compiler, base);
    let assigns_class_fields = false;
    for (opt of raw.compiler.slice()) {
        if (std.mem.eql(u8, opt.key.bytes(), "useDefineForClassFields")) {
            switch (opt.val) { .Bool b => { if (!b) assigns_class_fields = true; }, else => {} }
        }
    }
    switch (root_files) {
        .Listed => {},
        .Unlisted => raw.leaves_root_files_unlisted = true,
        .Skipped => skipRootFiles(&raw),
    }
    let project = Project{
        config_path: OwnedStr.from(path),
        has_unlisted_files: raw.leaves_root_files_unlisted,
        errors: move errors,
    };
    project.options.imports_need_no_extension = true;
    project.options.use_define_for_class_fields = !assigns_class_fields;
    project.options.emit_standard_class_fields = !assigns_class_fields;
    project.options.keeps_type_errors_to_itself = keeps_type_errors;
    findOutputsOfReferencedProjects(host, &project, &project.options.referenced_outputs);
    if (bu := base_url) {
        project.options.paths_base_dir = bu.clone();
        project.options.base_url = move bu;
    }
    return move project;
}

pub fn loadReferencedProjectsForBuild(host: *const Host, solution: *const Project): Buf<Project> {
    let seen: Buf<OwnedStr> = .{};
    let pending: Buf<OwnedStr> = .{};
    let projects: Buf<Project> = .{};
    seen.push(solution.config_path.clone());
    let i = solution.references.len;
    while (i > 0) {
        i -= 1;
        pending.push(resolveConfigFileNameOfProjectReference(solution.references.slice()[i].bytes()));
    }
    while (path_owned := pending.pop()) {
        defer { if (ptr := path_owned.ptr) unsafe { std.heap.page_allocator.free(ptr[0..path_owned.len]); } }
        let already = false;
        for (s of seen.slice()) {
            if (isSamePath(s.bytes(), path_owned.bytes(), host.case_sensitive)) { already = true; break; }
        }
        if (already) continue;
        seen.push(path_owned.clone());
        if (ref_proj := loadForBuild(host, path_owned.bytes())) {
            let j = ref_proj.references.len;
            while (j > 0) {
                j -= 1;
                pending.push(resolveConfigFileNameOfProjectReference(ref_proj.references.slice()[j].bytes()));
            }
            projects.push(move ref_proj);
        }
    }
    for (*s of seen.sliceMut()) s.~init();
    for (*p of pending.sliceMut()) p.~init();
    return move projects;
}

fn findOutputsOfReferencedProjects(host: *const Host, project: *const Project, out: *Buf<OutputPair>) {
    let referenced = loadReferencedProjectsForBuild(host, project);
    for (ref_proj of referenced.slice()) {
        const out_dir = if (ref_proj.options.declaration_dir.len > 0)
            ref_proj.options.declaration_dir.bytes()
        else if (ref_proj.options.out_dir.len > 0)
            ref_proj.options.out_dir.bytes()
        else
            continue;
        const root_dir = if (ref_proj.options.root_dir.len == 0)
            parentDirectory(ref_proj.config_path.bytes())
        else
            ref_proj.options.root_dir.bytes();
        out.push(OutputPair{ output_dir: OwnedStr.from(out_dir), root_dir: OwnedStr.from(root_dir) });
    }
    for (*p of referenced.sliceMut()) p.~init();
}

pub fn defaultOptionsOfAotPackage(): Buf<OptionEntry> {
    let out: Buf<OptionEntry> = .{};
    out.push(OptionEntry{ key: OwnedStr.from("target"), val: JsonVal{ Str: OwnedStr.from("esnext") } });
    out.push(OptionEntry{ key: OwnedStr.from("module"), val: JsonVal{ Str: OwnedStr.from("preserve") } });
    out.push(OptionEntry{ key: OwnedStr.from("moduleResolution"), val: JsonVal{ Str: OwnedStr.from("bundler") } });
    out.push(OptionEntry{ key: OwnedStr.from("noEmit"), val: JsonVal{ Bool: true } });
    out.push(OptionEntry{ key: OwnedStr.from("allowImportingTsExtensions"), val: JsonVal{ Bool: true } });
    out.push(OptionEntry{ key: OwnedStr.from("skipLibCheck"), val: JsonVal{ Bool: true } });
    out.push(OptionEntry{ key: OwnedStr.from("strict"), val: JsonVal{ Bool: true } });
    return move out;
}

pub fn findPackageWithCompilerOptions(host: *const Host, start_dir: string): OwnedStr? {
    let dir = start_dir;
    while (dir.len > 0) {
        let path = joinPath(dir, "package.json");
        if (host.is_file_fn(path.bytes())) {
            if (text := host.read_fn(path.bytes())) {
                let owned_text = text;
                if (host.has_pkg_compiler_options_fn(owned_text.bytes())) return move path;
            }
        }
        if (std.mem.endsWith(u8, dir, "/node_modules")) return null;
        const parent = parentDirectory(dir);
        if (parent.len == dir.len) break;
        dir = parent;
    }
    return null;
}

pub fn loadForAotPackage(host: *const Host, manifest_path: string): Project {
    let errors: Buf<ConfigError> = .{};
    let stated = host.parse_config_fn(manifest_path, &errors) ?? Raw{};
    let compiler = defaultOptionsOfAotPackage();
    mergeCompilerOptions(&compiler, &stated.compiler);
    let raw = Raw{ compiler: move compiler };
    let project = projectForBuild(host, manifest_path, move raw, move errors, .Skipped);
    if (!project.options.has_types) {
        for (root of project.options.type_roots.slice()) {
            let bun_pkg = joinPath(root.bytes(), "bun/package.json");
            defer bun_pkg.~init();
            if (host.is_file_fn(bun_pkg.bytes())) {
                project.options.has_types = true;
                project.options.types.push(OwnedStr.from("bun"));
                break;
            }
        }
    }
    return move project;
}

fn excludeOutputDirectories(raw: *Raw, base: string) {
    if (raw.exclude.written == .Array) return;
    let dirs: Buf<OwnedStr> = .{};
    for (opt of raw.compiler.slice()) {
        const k = opt.key.bytes();
        if (!std.mem.eql(u8, k, "outDir") && !std.mem.eql(u8, k, "declarationDir")) continue;
        const dir_opt = opt.val.asStr();
        if (dir_opt == null) continue;
        const dir = dir_opt.?;
        if (dir.len == 0) continue;
        if (sub := substituteIfTemplate(dir, base)) {
            dirs.push(move sub);
        } else {
            dirs.push(OwnedStr.from(dir));
        }
    }
    if (dirs.len > 0) {
        raw.exclude.clearOwned();
        raw.exclude.items.~init();
        raw.exclude.has_items = true;
        raw.exclude.items = move dirs;
    }
}

pub fn takeBaseUrl(compiler: *Buf<OptionEntry>, base: string): OwnedStr? {
    let found_idx: usize? = null;
    let items = compiler.sliceMut();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (std.mem.eql(u8, items[i].key.bytes(), "baseUrl")) { found_idx = i; break; }
    }
    if (found_idx == null) return null;
    const idx = found_idx.?;
    let removed = items[idx];
    let j = idx;
    while (j + 1 < items.len) : (j += 1) items[j] = items[j + 1];
    compiler.len -= 1;
    defer removed.releaseInner();
    const written_opt = removed.val.asStr();
    if (written_opt == null) return null;
    const written = written_opt.?;
    const sub_opt = substituteIfTemplate(written, base);
    let base_url = if (sub_opt != null) sub_opt.? else joinPath(base, written);
    for (*opt of compiler.sliceMut()) {
        if (!std.mem.eql(u8, opt.key.bytes(), "paths")) continue;
        switch (opt.val) {
            .Paths p => {
                let list = p;
                for (*pat of list.sliceMut()) {
                    for (*sub of pat.substitutions.sliceMut()) {
                        const text = sub.bytes();
                        if (!pathIsRelative(text) && getRootLength(text) == 0 && !startsWithConfigDirTemplate(text)) {
                            const joined = joinPath(base_url.bytes(), text);
                            sub.~init();
                            sub.* = joined;
                        }
                    }
                }
            },
            else => {},
        }
        break;
    }
    return move base_url;
}
