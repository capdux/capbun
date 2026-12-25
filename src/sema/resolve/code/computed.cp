// Source: bun-v1.5.0 src/sema/resolve/code/computed.rs | Eco: standalone
//! Computed specifier resolution: prefix classification, filesystem walks, package exports,
//! configured paths, runtime/host modules, and deterministic candidate/spelling sorting.

pub const URL_PREFIXES: [4][]const u8 = [ "http://", "https://", "//", "data:" ];
pub const HOST_SCHEMES: [2][]const u8 = [ "node:", "bun:" ];
pub const REWRITABLE_EXTENSIONS: [4][]const u8 = [ ".js", ".jsx", ".mjs", ".cjs" ];
pub const PLACEHOLDER_SUBPATH: []const u8 = "_";
pub const INSTALLED_IN: []const u8 = "/node_modules/";

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn fromSlice(src: []const u8): ByteBuf {
        if (src.len == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, src.len) catch @panic("OOM");
            std.mem.copyForwards(u8, mem, src);
            return ByteBuf{ ptr: mem.ptr, len_val: mem.len, cap_val: mem.len };
        }
    }

    static fn concat2(a: []const u8, b: []const u8): ByteBuf {
        const total = a.len + b.len;
        if (total == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..total], b);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    static fn concat3(a: []const u8, b: []const u8, c: []const u8): ByteBuf {
        const total = a.len + b.len + c.len;
        if (total == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, total) catch @panic("OOM");
            if (a.len > 0) std.mem.copyForwards(u8, mem[0..a.len], a);
            if (b.len > 0) std.mem.copyForwards(u8, mem[a.len..a.len + b.len], b);
            if (c.len > 0) std.mem.copyForwards(u8, mem[a.len + b.len..total], c);
            return ByteBuf{ ptr: mem.ptr, len_val: total, cap_val: total };
        }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
    fn clone(): ByteBuf { return ByteBuf.fromSlice(_.slice()); }

    fn pushByte(*_, ch: u8) {
        if (_.len_val >= _.cap_val) _.grow(if (_.cap_val == 0) 32 else _.cap_val * 2);
        unsafe { _.ptr.?[_.len_val] = ch; }
        _.len_val += 1;
    }

    fn extendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let nc: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
            while (nc < needed) nc *= 2;
            _.grow(nc);
        }
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..needed], data); }
        _.len_val = needed;
    }

    fn grow(*_, nc: usize) {
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u8, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }

    fn intoRaw(*_): RawBuf {
        const raw = RawBuf{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
        return raw;
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct RawBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }
}

fn freeRawBuf(b: *RawBuf) {
    if (b.cap_val > 0) { if (p := b.ptr) { unsafe { std.heap.c_allocator.free(p[0..b.cap_val]); } } }
    b.ptr = null; b.len_val = 0; b.cap_val = 0;
}

pub struct VecBuf<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const empty: [0]T = undefined;
        return empty[0..0];
    }
    fn get(index: usize): T { return unsafe { _.ptr.?[index] }; }
    fn set(*_, index: usize, value: T) { unsafe { _.ptr.?[index] = value; } }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr.?[_.len_val] };
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ByteBufVec {
    items: VecBuf<RawBuf> = VecBuf<RawBuf>{},

    fn len(): usize { return _.items.len(); }
    fn isEmpty(): bool { return _.items.isEmpty(); }
    fn get(index: usize): []const u8 { return if (index < _.items.len()) _.items.get(index).slice() else ""; }
    fn pushOwned(*_, move buf: ByteBuf) { let owned = move buf; _.items.push(owned.intoRaw()); }
    fn pushSlice(*_, src: []const u8) { _.pushOwned(ByteBuf.fromSlice(src)); }

    fn pop(*_): bool {
        if (item_val := _.items.pop()) { let item = item_val; freeRawBuf(*item); return true; }
        return false;
    }

    fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.len()) : (i += 1) { if (std.mem.eql(u8, _.get(i), needle)) return true; }
        return false;
    }

    fn insertUnique(*_, needle: []const u8): bool {
        if (_.contains(needle)) return false;
        _.pushSlice(needle);
        return true;
    }

    fn remove(*_, needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.len()) : (i += 1) {
            if (std.mem.eql(u8, _.get(i), needle)) {
                let item = _.items.get(i);
                freeRawBuf(*item);
                const last = _.items.len() - 1;
                if (i != last) _.items.set(i, _.items.get(last));
                * = _.items.pop();
                return true;
            }
        }
        return false;
    }

    ~init() {
        let i: usize = 0;
        while (i < _.items.len()) : (i += 1) { let item = _.items.get(i); freeRawBuf(*item); }
        _.items.~init();
    }
}

pub enum CodeImportKind: u8 { EntryPoint, ImportStatement, RequireCall, DynamicImport, RequireResolve }
pub enum CodeRequestForm: u8 { Default, Import, Require }
pub enum ExternalKind: u8 { UncompiledCode, HostValue }
pub enum ComputedUnknown: u8 { NoConstantPrefix, PackageImports, ExternalCandidate, ConfigPaths }
pub enum PrefixTag: u8 { Empty, Path, HostScheme, Package, IncompletePackageName, PackageImports, Url, NeverResolves, Unclear }
pub struct PrefixKind { tag: PrefixTag = .Empty, name: []const u8 = "" }
pub enum SpecifierForm: u8 { Path, ExportedSubpath }
pub struct CodeFile { path: []const u8 = "", host_module: ([]const u8)? = null, required: bool = false }
pub struct ExternalResolution { specifier: []const u8 = "", kind: ExternalKind = .UncompiledCode }
pub struct ModuleSourceRes { module: []const u8 = "", path: []const u8 = "" }
pub union(enum) CodeResolution { File: CodeFile, HostModule: []const u8, External: ExternalResolution, Erased, NotFound: u32 }
pub union(enum) HostResolution { Module: []const u8, ModuleSource: ModuleSourceRes, External: ExternalResolution, Path: []const u8, Erased, Unclaimed }
pub union(enum) ComputedCandidate { File: CodeFile, HostModule: []const u8 }
pub struct ComputedSpelling { text: RawBuf = RawBuf{}, candidate: u32 = 0 }
pub struct SpellingPair { text: RawBuf = RawBuf{}, candidate: ComputedCandidate = .HostModule("") }
pub struct InstalledExportsResult { has_exports: bool = false, cause: ComputedUnknown? = null }
pub struct SplitSlice { left: []const u8 = "", right: []const u8 = "" }

fn sortAndDedupCandidates(v: *VecBuf<ComputedCandidate>) {
    if (v.len() <= 1 || v.ptr == null) return;
    unsafe {
        let i: usize = 1;
        while (i < v.len_val) : (i += 1) {
            const key = v.ptr.?[i];
            let j = i;
            while (j > 0 && compareCandidates(v.ptr.?[j - 1], key) > 0) : (j -= 1) v.ptr.?[j] = v.ptr.?[j - 1];
            v.ptr.?[j] = key;
        }
        let w: usize = 1; let r: usize = 1;
        while (r < v.len_val) : (r += 1) {
            if (compareCandidates(v.ptr.?[w - 1], v.ptr.?[r]) != 0) { v.ptr.?[w] = v.ptr.?[r]; w += 1; }
        }
        v.len_val = w;
    }
}

fn binarySearchCandidate(v: VecBuf<ComputedCandidate>, target: ComputedCandidate): usize? {
    let lo: usize = 0; let hi: usize = v.len();
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = compareCandidates(v.get(mid), target);
        if (cmp == 0) return mid;
        if (cmp < 0) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn sortSpellingPairs(v: *VecBuf<SpellingPair>) {
    if (v.len() <= 1 || v.ptr == null) return;
    unsafe {
        let i: usize = 1;
        while (i < v.len_val) : (i += 1) {
            const key = v.ptr.?[i];
            let j = i;
            while (j > 0 && compareBytes(v.ptr.?[j - 1].text.slice(), key.text.slice()) > 0) : (j -= 1) v.ptr.?[j] = v.ptr.?[j - 1];
            v.ptr.?[j] = key;
        }
    }
}

pub struct ComputedResolution {
    is_all: bool = false, cause: ComputedUnknown = .NoConstantPrefix,
    candidates: VecBuf<ComputedCandidate> = VecBuf<ComputedCandidate>{},
    spellings: VecBuf<ComputedSpelling> = VecBuf<ComputedSpelling>{},
    host_modules: VecBuf<ComputedCandidate> = VecBuf<ComputedCandidate>{},

    ~init() {
        _.candidates.~init();
        let i: usize = 0;
        while (i < _.spellings.len()) : (i += 1) { let r = _.spellings.get(i).text; freeRawBuf(*r); }
        _.spellings.~init();
        _.host_modules.~init();
    }
}

pub struct ComputedSite {
    folder: []const u8 = "", is_written_in_load: bool = false,
    type_attribute: ([]const u8)? = null, opens_database: bool = false,
}

pub struct ComputedCodeRequest {
    prefix: []const u8 = "", suffix: []const u8 = "", importer: []const u8 = "", directory: []const u8 = "",
    kind: CodeImportKind = .ImportStatement, form: CodeRequestForm = .Default, site: ComputedSite = ComputedSite{},
}

pub struct CodeRequest {
    specifier: []const u8 = "", importer: []const u8 = "", directory: []const u8 = "",
    kind: CodeImportKind = .ImportStatement, form: CodeRequestForm = .Default,
}

pub struct AlternativeSpec { start: []const u8 = "", end: ([]const u8)? = null }
pub struct ExportsSubpathEntry { key: []const u8 = "", targets: []const []const u8 = [] }
pub struct CodeManifest { name: []const u8 = "", directory: []const u8 = "", has_exports: bool = false, exports_entries: []const ExportsSubpathEntry = [] }
pub struct ConfiguredBelow { written: []const u8 = "", directory: []const u8 = "" }
pub union(enum) ConfiguredName { Whole: []const u8, Below: ConfiguredBelow }

pub struct CodeConfig {
    configured_names: []const ConfiguredName = [], has_wildcard_paths: bool = false,

    fn canMatchPrefix(prefix: []const u8): bool {
        if (_.has_wildcard_paths && prefix.len > 0) return true;
        for (item of _.configured_names) {
            switch (item) {
                .Whole w => { if (hasPrefix(w, prefix) || hasPrefix(prefix, w)) return true; },
                .Below b => { if (hasPrefix(b.written, prefix) || hasPrefix(prefix, b.written)) return true; },
            }
        }
        return false;
    }

    fn findNamesBeginningWith(prefix: []const u8): ([]const ConfiguredName)? {
        if (_.has_wildcard_paths && prefix.len == 0) return null;
        return _.configured_names;
    }
}

pub struct CodeOptions {
    working_directory: []const u8 = "/", builds_executable: bool = false,
    node_paths: []const []const u8 = [], import_extensions: []const []const u8 = [], require_extensions: []const []const u8 = [],
}

pub struct DirEntries {
    files: ByteBufVec = ByteBufVec{}, directories: ByteBufVec = ByteBufVec{},
    ~init() { _.files.~init(); _.directories.~init(); }
}

pub struct WalkStep { is_leave: bool = false, directory: RawBuf = RawBuf{}, relative: RawBuf = RawBuf{} }
pub struct WalkedEntry { is_dir: bool = false, relative: RawBuf = RawBuf{} }

pub struct WalkedEntryList {
    items: VecBuf<WalkedEntry> = VecBuf<WalkedEntry>{},
    fn push(*_, is_dir: bool, move rel: ByteBuf) { let r = move rel; _.items.push(WalkedEntry{ is_dir: is_dir, relative: r.intoRaw() }); }
    ~init() {
        let i: usize = 0;
        while (i < _.items.len()) : (i += 1) { let r = _.items.get(i).relative; freeRawBuf(*r); }
        _.items.~init();
    }
}

pub struct Resolver {
    options: CodeOptions = CodeOptions{}, leaves_packages_outside_flag: bool = false,
    manifests: []const CodeManifest = [], config: CodeConfig? = null, runtime_modules: []const HostResolution = [],

    fn resolveComputedCode(request: ComputedCodeRequest): ComputedResolution {
        let search = CandidateSearch.create(_, request);
        const outcome = search.findCandidates();
        return search.finish(outcome);
    }

    fn resolveAlternativeCode(request: ComputedCodeRequest, alternatives: []const AlternativeSpec): ComputedResolution {
        let search = CandidateSearch.create(_, request);
        let outcome: ComputedUnknown? = null;
        for (alt of alternatives) {
            search.request.prefix = alt.start;
            search.request.suffix = alt.end ?? "";
            search.is_whole_alternative = alt.end == null;
            const tried = if (alt.end != null) search.findCandidates() else search.trySpecifier(alt.start);
            if (cause := tried) {
                if (cause == .ExternalCandidate && alt.end == null && !isPath(alt.start)) continue;
                outcome = cause;
                break;
            }
        }
        return search.finish(outcome);
    }

    fn leadsIntoPackageLeftOutside(request: CodeRequest, path: []const u8): bool {
        const own_folder = if (hasPrefix(request.directory, "/")) request.directory else _.options.working_directory;
        if (!isPath(request.specifier)) return false;
        return _.isInPackageLeftOutside(request, own_folder, parentDirectory(path));
    }

    fn isInPackageLeftOutside(request: CodeRequest, own_folder: []const u8, folder: []const u8): bool {
        if (!_.leaves_packages_outside_flag) return false;
        const name_buf = _.findNameOfOtherPackage(own_folder, folder) orelse return false;
        const claim = _.hostResolveCode(CodeRequest{
            specifier: name_buf.slice(), importer: request.importer,
            directory: request.directory, kind: request.kind, form: request.form,
        });
        return switch (claim) { .External ext => ext.kind == .UncompiledCode, else => false };
    }

    fn findNameOfOtherPackage(own_folder: []const u8, folder: []const u8): ByteBuf? {
        const folder_slash = ByteBuf.concat2(withoutTrailingSlash(folder), "/");
        const fslice = folder_slash.slice();
        if (at := lastIndexOf(fslice, INSTALLED_IN)) {
            const start = at + INSTALLED_IN.len;
            const name = writtenPackageName(fslice[start..]) orelse return null;
            if (name.len == 0 || isInside(own_folder, fslice[0..start + name.len])) return null;
            return ByteBuf.fromSlice(name);
        }
        const pkg = _.findNamedManifestAbove(fslice) orelse return null;
        if (own_m := _.findNamedManifestAbove(own_folder)) {
            if (std.mem.eql(u8, own_m.directory, pkg.directory)) return null;
        }
        return ByteBuf.fromSlice(pkg.name);
    }

    fn findNamedManifestAbove(folder: []const u8): CodeManifest? {
        const base = withoutTrailingSlash(folder);
        let cur_len = base.len;
        while (true) {
            const cur = base[0..cur_len];
            if (m := _.codeManifest(cur)) { if (m.name.len > 0) return m; }
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        return null;
    }

    fn codeManifest(dir: []const u8): CodeManifest? {
        const clean = withoutTrailingSlash(dir);
        for (m of _.manifests) { if (std.mem.eql(u8, withoutTrailingSlash(m.directory), clean)) return m; }
        return null;
    }

    fn nearestCodeManifest(start: []const u8): CodeManifest? {
        const base = withoutTrailingSlash(start);
        let cur_len = base.len;
        while (true) {
            const cur = base[0..cur_len];
            if (m := _.codeManifest(cur)) return m;
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        return null;
    }

    fn enclosingCodeConfig(dir: []const u8): CodeConfig? { * = dir; return _.config; }
    fn isDir(path: []const u8): bool { return path.len > 0 && hasPrefix(path, "/"); }
    fn findNodeModules(ancestor: []const u8): ByteBuf? {
        const joined = insidePath(ancestor, "node_modules");
        if (_.isDir(joined.slice())) return move joined;
        return null;
    }
    fn realpath(path: []const u8): ByteBuf { return ByteBuf.fromSlice(path); }
    fn hostEntries(dir: []const u8): DirEntries { * = dir; return DirEntries{}; }
    fn hostResolveCode(request: CodeRequest): HostResolution { * = request; return .Unclaimed; }
    fn resolveCode(request: CodeRequest): CodeResolution { * = request; return .NotFound(0); }
    fn isCodePath(path: []const u8): bool { return hasExtension(splitAfterLastSlash(path).right); }
    fn isDataFile(path: []const u8, kind: CodeImportKind, type_attr: ([]const u8)?): bool { * = path; * = kind; return type_attr != null; }
    fn createModuleFromDataUrl(url: []const u8): ByteBuf? { return if (hasPrefix(url, "data:")) ByteBuf.fromSlice(url) else null; }
    fn createFileOfDatabase(text: []const u8): ByteBuf? { * = text; return null; }
    fn codeFile(path: []const u8, host_module: ([]const u8)?): CodeFile { return CodeFile{ path: path, host_module: host_module, required: false }; }
}

pub struct CandidateSearch {
    resolver: Resolver = Resolver{}, request: ComputedCodeRequest = ComputedCodeRequest{},
    directory: []const u8 = "", extensions: ByteBufVec = ByteBufVec{},
    stays_out_of_other_packages: bool = false, leaves_installed_packages_on_disk: bool = false,
    start_names_nothing: bool = false, is_whole_alternative: bool = false,
    tried: ByteBufVec = ByteBufVec{},
    runtime_modules: VecBuf<ComputedCandidate> = VecBuf<ComputedCandidate>{},
    candidates: VecBuf<ComputedCandidate> = VecBuf<ComputedCandidate>{},
    spellings: VecBuf<SpellingPair> = VecBuf<SpellingPair>{},

    static fn create(resolver: Resolver, request: ComputedCodeRequest): CandidateSearch {
        const dir = if (hasPrefix(request.directory, "/")) request.directory else resolver.options.working_directory;
        let exts = ByteBufVec{};
        for (e of resolver.options.import_extensions) exts.pushSlice(e);
        for (e of resolver.options.require_extensions) exts.pushSlice(e);
        return CandidateSearch{ resolver: resolver, request: request, directory: withoutTrailingSlash(dir), extensions: move exts };
    }

    fn findCandidates(*_): ComputedUnknown? {
        if (cause := _.addRuntimeModules()) return cause;
        const pk = classifyPrefix(_.request.prefix, _.request.suffix);
        return switch (pk.tag) {
            .NeverResolves, .HostScheme => null,
            .Empty, .Unclear => .NoConstantPrefix,
            .IncompletePackageName => _.addCandidatesByStartOfName(),
            .PackageImports => .PackageImports,
            .Url => .ExternalCandidate,
            .Path => _.addPathCandidates(),
            .Package => _.addPackageCandidates(pk.name),
        };
    }

    fn finish(*_, outcome: ComputedUnknown?): ComputedResolution {
        if (cause := outcome) {
            sortAndDedupCandidates(*_.runtime_modules);
            return ComputedResolution{ is_all: true, cause: cause, host_modules: move _.runtime_modules };
        }
        for (rm of _.runtime_modules.slice()) _.candidates.push(rm);
        _.runtime_modules.len_val = 0;
        sortAndDedupCandidates(*_.candidates);
        sortSpellingPairs(*_.spellings);
        let out_spellings = VecBuf<ComputedSpelling>{};
        let i: usize = 0;
        while (i < _.spellings.len()) : (i += 1) {
            const pair = _.spellings.get(i);
            const idx = binarySearchCandidate(_.candidates, pair.candidate) orelse 0;
            let copy_buf = ByteBuf.fromSlice(pair.text.slice());
            out_spellings.push(ComputedSpelling{ text: copy_buf.intoRaw(), candidate: u32(idx) });
        }
        return ComputedResolution{ is_all: false, candidates: move _.candidates, spellings: move out_spellings };
    }

    fn addRuntimeModules(*_): ComputedUnknown? {
        let outcome: ComputedUnknown? = null;
        for (answer of _.resolver.runtime_modules) {
            switch (answer) {
                .Module m => _.runtime_modules.push(.HostModule(m)),
                .ModuleSource ms => _.runtime_modules.push(.File(_.resolver.codeFile(ms.path, ms.module))),
                .External ext => { if (ext.kind == .UncompiledCode) outcome = .ExternalCandidate; },
                .Path, .Erased, .Unclaimed => {},
            }
        }
        return outcome;
    }

    fn addPathCandidates(*_): ComputedUnknown? {
        const prefix = _.request.prefix;
        const parts = splitAfterLastSlash(prefix);
        const root_buf = joinPath(_.directory, parts.left);
        const root = root_buf.slice();
        if (isAbsolutePath(prefix)) {
            if (cfg := _.resolver.enclosingCodeConfig(_.directory)) {
                const full_inside = insidePath(root, parts.right);
                if (cfg.canMatchPrefix(prefix) || cfg.canMatchPrefix(full_inside.slice())) return .ConfigPaths;
            }
        }
        if (withoutTrailingSlash(root).len <= rootLength(root) || (!namesFolder(parts.left) && !_.liesInOwnPackage(root))) return .NoConstantPrefix;
        _.stays_out_of_other_packages = true;
        const nn = _.namesNothing(root, parts.left, parts.right);
        _.start_names_nothing = nn;
        let outcome = _.tryEmptyMiddle();
        _.start_names_nothing = false;
        if (outcome == null) outcome = _.walkDirectory(root, parts.left, parts.right, .Path, nn);
        _.stays_out_of_other_packages = false;
        return outcome;
    }

    fn namesNothing(root: []const u8, written: []const u8, name_prefix: []const u8): bool {
        const folder_of_text = if (_.request.site.folder.len == 0) _.directory else withoutTrailingSlash(_.request.site.folder);
        if (!_.stays_out_of_other_packages || name_prefix.len != 0) return false;
        if (!isAbsolutePath(written) && namesFolder(written)) return false;
        if (!isInside(folder_of_text, withoutTrailingSlash(root))) return false;
        const rp = _.resolver.realpath(folder_of_text);
        return !isInNodeModules(rp.slice());
    }

    fn liesInOwnPackage(root: []const u8): bool {
        const wd = withoutTrailingSlash(_.resolver.options.working_directory);
        let own_dir: []const u8 = if (isInside(_.directory, wd)) wd else _.directory;
        if (p := _.resolver.findNamedManifestAbove(_.directory)) own_dir = withoutTrailingSlash(p.directory);
        return isInside(withoutTrailingSlash(root), own_dir);
    }

    fn addPackageCandidates(*_, name: []const u8): ComputedUnknown? {
        if (cause := _.addConfiguredCandidates()) return cause;
        if (cause := _.tryEmptyMiddle()) return cause;
        const start = _.findFirstDirAncestor(_.directory) orelse return null;
        if (m := _.resolver.nearestCodeManifest(start)) {
            if (m.has_exports && std.mem.eql(u8, m.name, name)) {
                if (cause := _.addExportedCandidates(m, name)) return cause;
            }
        }
        let cur_len = start.len;
        while (true) {
            const cur = start[0..cur_len];
            if (nm := _.resolver.findNodeModules(cur)) {
                const res = _.addInstalledExports(nm.slice(), name);
                if (res.cause != null) return res.cause;
                if (!res.has_exports) { if (cause := _.walkBelow(nm.slice(), "", .Path)) return cause; }
            }
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        for (np of _.resolver.options.node_paths) {
            const res = _.addInstalledExports(np, name);
            if (res.cause != null) return res.cause;
            if (cause := _.walkBelow(np, "", .Path)) return cause;
        }
        return null;
    }

    fn findFirstDirAncestor(dir: []const u8): ([]const u8)? {
        const base = withoutTrailingSlash(dir);
        let cur_len = base.len;
        while (true) {
            const cur = base[0..cur_len];
            if (_.resolver.isDir(cur)) return cur;
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        return null;
    }

    fn addConfiguredCandidates(*_): ComputedUnknown? {
        const cfg = _.resolver.enclosingCodeConfig(_.directory) orelse return null;
        const names = cfg.findNamesBeginningWith(_.request.prefix) orelse return .ConfigPaths;
        _.leaves_installed_packages_on_disk = names.len > 0 && _.resolver.options.builds_executable;
        _.stays_out_of_other_packages = true;
        let outcome: ComputedUnknown? = null;
        for (item of names) {
            outcome = switch (item) { .Whole w => _.trySpecifier(w), .Below b => _.walkBelow(b.directory, b.written, .Path) };
            if (outcome != null) break;
        }
        _.stays_out_of_other_packages = false;
        return outcome;
    }

    fn addCandidatesByStartOfName(*_): ComputedUnknown? {
        if (cause := _.addConfiguredCandidates()) return cause;
        if (cause := _.tryEmptyMiddle()) return cause;
        const start = _.findFirstDirAncestor(_.directory) orelse return null;
        if (m := _.resolver.nearestCodeManifest(start)) {
            if (m.has_exports && hasPrefix(m.name, _.request.prefix)) {
                if (cause := _.trySpecifier(m.name)) return cause;
                if (cause := _.addExportedCandidates(m, m.name)) return cause;
            }
        }
        let cur_len = start.len;
        while (true) {
            const cur = start[0..cur_len];
            if (nm := _.resolver.findNodeModules(cur)) {
                const names = _.listInstalledNames(nm.slice());
                let i: usize = 0;
                while (i < names.len()) : (i += 1) {
                    const pkg_name = names.get(i);
                    const pkg_dir = joinUnrooted(nm.slice(), pkg_name);
                    if (m := _.resolver.codeManifest(pkg_dir.slice())) {
                        if (m.has_exports) {
                            if (cause := _.trySpecifier(pkg_name)) return cause;
                            if (cause := _.addExportedCandidates(m, pkg_name)) return cause;
                        }
                    }
                }
                if (cause := _.walkBelow(nm.slice(), "", .Path)) return cause;
            }
            const next_len = parentDirectoryLen(cur);
            if (next_len == cur_len) break;
            cur_len = next_len;
        }
        for (np of _.resolver.options.node_paths) { if (cause := _.walkBelow(np, "", .Path)) return cause; }
        return null;
    }

    fn listInstalledNames(node_modules: []const u8): ByteBufVec {
        const parts = splitAfterLastSlash(_.request.prefix);
        let names = ByteBufVec{};
        const base = joinUnrooted(node_modules, parts.left);
        const dir_entries = _.resolver.hostEntries(base.slice());
        let i: usize = 0;
        while (i < dir_entries.directories.len()) : (i += 1) {
            const name = dir_entries.directories.get(i);
            if (!hasPrefix(name, parts.right) || hasPrefix(name, ".")) continue;
            if (parts.left.len > 0 || !hasPrefix(name, "@")) { names.pushOwned(ByteBuf.concat2(parts.left, name)); continue; }
            const scoped_dir = insidePath(node_modules, name);
            const inner = _.resolver.hostEntries(scoped_dir.slice());
            let j: usize = 0;
            while (j < inner.directories.len()) : (j += 1) names.pushOwned(ByteBuf.concat3(name, "/", inner.directories.get(j)));
        }
        return move names;
    }

    fn addInstalledExports(*_, node_modules: []const u8, name: []const u8): InstalledExportsResult {
        const inst = installedName(name) orelse return InstalledExportsResult{};
        const pkg_dir = joinUnrooted(node_modules, inst);
        if (!_.resolver.isDir(pkg_dir.slice())) return InstalledExportsResult{};
        const m = _.resolver.codeManifest(pkg_dir.slice()) orelse return InstalledExportsResult{};
        if (!m.has_exports) return InstalledExportsResult{};
        return InstalledExportsResult{ has_exports: true, cause: _.addExportedCandidates(m, name) };
    }

    fn addExportedCandidates(*_, manifest: CodeManifest, name: []const u8): ComputedUnknown? {
        const pkg_json = ByteBuf.concat2(name, "/package.json");
        if (cause := _.trySpecifier(pkg_json.slice())) return cause;
        for (entry of manifest.exports_entries) {
            if (!hasPrefix(entry.key, "./")) continue;
            const written_buf = ByteBuf.concat2(name, entry.key[1..]);
            const written = written_buf.slice();
            if (star := indexOfChar(entry.key[1..], '*')) {
                const split_at = name.len + star;
                for (target of entry.targets) {
                    if (cause := _.addPatternCandidates(manifest.directory, target, written[0..split_at], written[split_at + 1..])) return cause;
                }
            } else if (hasSuffix(entry.key, "/")) {
                if (cause := _.tryExportedSpecifier(written)) return cause;
                for (target of entry.targets) {
                    if (hasPrefix(target, "./") && hasSuffix(target, "/")) {
                        const dir = joinUnrooted(manifest.directory, target);
                        if (cause := _.walkBelow(dir.slice(), written, .ExportedSubpath)) return cause;
                    }
                }
            } else {
                if (cause := _.tryExportedSpecifier(written)) return cause;
            }
        }
        return null;
    }

    fn addPatternCandidates(*_, package_directory: []const u8, target: []const u8, written_base: []const u8, written_trailer: []const u8): ComputedUnknown? {
        const prefix = _.request.prefix;
        const suffix = _.request.suffix;
        if (!(hasPrefix(written_base, prefix) || hasPrefix(prefix, written_base)) || !hasPrefix(target, "./")) return null;
        const star = indexOfChar(target, '*') orelse {
            const start = if (prefix.len >= written_base.len) prefix else written_base;
            const end = if (suffix.len >= written_trailer.len) suffix else written_trailer;
            const joined = ByteBuf.concat3(start, PLACEHOLDER_SUBPATH, end);
            return _.tryExportedSpecifier(joined.slice());
        };
        const parts = splitAfterLastSlash(target[0..star]);
        const root = joinUnrooted(package_directory, parts.left);
        const entries = _.listEntries(root.slice(), parts.right);
        for (entry of entries.items.slice()) {
            if (entry.is_dir) continue;
            const path_buf = ByteBuf.concat2(parts.left, entry.relative.slice());
            const sp = specifierSpellings(path_buf.slice(), _.extensions);
            let j: usize = 0;
            while (j < sp.len()) : (j += 1) {
                if (matched := matchTarget(target, sp.get(j))) {
                    const written = ByteBuf.concat3(written_base, matched, written_trailer);
                    if (cause := _.tryExportedSpecifier(written.slice())) return cause;
                }
            }
        }
        return null;
    }

    fn walkBelow(*_, directory: []const u8, written: []const u8, form: SpecifierForm): ComputedUnknown? {
        const prefix = _.request.prefix;
        let remaining: []const u8 = "";
        if (hasPrefix(prefix, written)) { remaining = prefix[written.len..]; }
        else if (hasPrefix(written, prefix)) { remaining = ""; }
        else return null;
        const parts = splitAfterLastSlash(remaining);
        const root = joinUnrooted(directory, parts.left);
        const written_root = ByteBuf.concat2(written, parts.left);
        const nn = _.namesNothing(root.slice(), parts.left, parts.right);
        return _.walkDirectory(root.slice(), written_root.slice(), parts.right, form, nn);
    }

    fn walkDirectory(*_, root: []const u8, written_root: []const u8, name_prefix: []const u8, form: SpecifierForm, nn: bool): ComputedUnknown? {
        const entries = _.listEntries(root, name_prefix);
        _.start_names_nothing = nn;
        let outcome: ComputedUnknown? = null;
        for (entry of entries.items.slice()) {
            const written = ByteBuf.concat2(written_root, entry.relative.slice());
            if (!entry.is_dir) { outcome = _.tryFile(written.slice(), form); }
            else {
                outcome = _.trySpelling(written.slice(), form);
                if (outcome == null) outcome = _.trySpelling(withoutTrailingSlash(written.slice()), form);
            }
            if (outcome != null) break;
        }
        _.start_names_nothing = false;
        return outcome;
    }

    fn listEntries(*_, root: []const u8, name_prefix: []const u8): WalkedEntryList {
        if (!_.resolver.isDir(root)) return WalkedEntryList{};
        let entries = WalkedEntryList{};
        let open_dirs = ByteBufVec{};
        let steps = VecBuf<WalkStep>{};
        let root_buf = ByteBuf.fromSlice(withoutTrailingSlash(root));
        steps.push(WalkStep{ is_leave: false, directory: root_buf.intoRaw(), relative: RawBuf{} });
        while (step := steps.pop()) {
            if (step.is_leave) { * = open_dirs.pop(); continue; }
            let dir_raw = step.directory;
            let rel_raw = step.relative;
            defer { freeRawBuf(*dir_raw); freeRawBuf(*rel_raw); }
            const dir_slice = dir_raw.slice();
            const rel_slice = rel_raw.slice();
            const real_dir = _.resolver.realpath(dir_slice);
            if (open_dirs.contains(real_dir.slice())) continue;
            const is_root = rel_slice.len == 0;
            if (_.stays_out_of_other_packages && !is_root) {
                if (m := _.resolver.codeManifest(dir_slice)) { if (m.name.len > 0) continue; }
            }
            open_dirs.pushOwned(move real_dir);
            steps.push(WalkStep{ is_leave: true });
            const listed = _.resolver.hostEntries(dir_slice);
            let fi: usize = 0;
            while (fi < listed.files.len()) : (fi += 1) {
                const name = listed.files.get(fi);
                if (is_root && !hasPrefix(name, name_prefix) && !_.hasMatchingSpelling(name, name_prefix)) continue;
                if (!hasExtension(name) || hasPrefix(name, ".")) continue;
                entries.push(false, ByteBuf.concat2(rel_slice, name));
            }
            let di: usize = 0;
            while (di < listed.directories.len()) : (di += 1) {
                const name = listed.directories.get(di);
                if (isLeftOutOfWalks(name) || (is_root && !hasPrefix(name, name_prefix))) continue;
                let sub_dir = insidePath(dir_slice, name);
                let sub_rel = ByteBuf.concat3(rel_slice, name, "/");
                steps.push(WalkStep{ is_leave: false, directory: sub_dir.intoRaw(), relative: sub_rel.intoRaw() });
            }
            entries.push(true, ByteBuf.fromSlice(rel_slice));
        }
        return move entries;
    }

    fn hasMatchingSpelling(name: []const u8, name_prefix: []const u8): bool {
        const sp = specifierSpellings(name, _.extensions);
        let i: usize = 0;
        while (i < sp.len()) : (i += 1) { if (hasPrefix(sp.get(i), name_prefix)) return true; }
        return false;
    }

    fn tryFile(*_, written: []const u8, form: SpecifierForm): ComputedUnknown? {
        const ends_with_sep = hasSuffix(_.request.suffix, "/");
        const sp = specifierSpellings(written, _.extensions);
        let i: usize = 0;
        while (i < sp.len()) : (i += 1) {
            if (ends_with_sep) {
                const with_slash = ByteBuf.concat2(sp.get(i), "/");
                if (cause := _.trySpelling(with_slash.slice(), form)) return cause;
            } else {
                if (cause := _.trySpelling(sp.get(i), form)) return cause;
            }
        }
        return null;
    }

    fn tryEmptyMiddle(*_): ComputedUnknown? {
        const joined = ByteBuf.concat2(_.request.prefix, _.request.suffix);
        return _.trySpecifier(joined.slice());
    }

    fn trySpelling(*_, text: []const u8, form: SpecifierForm): ComputedUnknown? {
        return switch (form) { .Path => _.trySpecifier(text), .ExportedSubpath => _.tryExportedSpecifier(text) };
    }

    fn tryExportedSpecifier(*_, text: []const u8): ComputedUnknown? {
        if (cause := _.trySpecifier(text)) return cause;
        const with_js = ByteBuf.concat2(text, ".js");
        return _.trySpecifier(with_js.slice());
    }

    fn findModuleOfDataUrl(url: []const u8): CodeFile? {
        const site = _.request.site;
        if (!_.is_whole_alternative || !site.is_written_in_load || site.type_attribute != null) return null;
        const path_buf = _.resolver.createModuleFromDataUrl(url) orelse return null;
        return _.resolver.codeFile(path_buf.slice(), null);
    }

    fn trySpecifier(*_, text: []const u8): ComputedUnknown? {
        const req = _.request;
        if (!matchesPattern(text, req.prefix, req.suffix) || !_.tried.insertUnique(text)) return null;
        if (req.site.opens_database && (hasPrefix(text, "./") || hasPrefix(text, "../"))) {
            if (db_path := _.resolver.createFileOfDatabase(text)) {
                const cand = ComputedCandidate.File(_.resolver.codeFile(db_path.slice(), null));
                _.candidates.push(cand);
                let tb = ByteBuf.fromSlice(text);
                _.spellings.push(SpellingPair{ text: tb.intoRaw(), candidate: cand });
                return null;
            }
        }
        const code_req = CodeRequest{ specifier: text, importer: req.importer, directory: req.directory, kind: req.kind, form: req.form };
        const is_written_out = _.request.suffix.len == 0 && std.mem.eql(u8, text, _.request.prefix);
        let cand: ComputedCandidate = .HostModule("");
        switch (_.resolver.resolveCode(code_req)) {
            .File file => {
                const file_name = splitAfterLastSlash(file.path).right;
                if (!hasExtension(file_name) && !(_.is_whole_alternative && _.resolver.isCodePath(file.path)) && !(is_written_out && _.request.site.type_attribute != null)) {
                    * = _.tried.remove(text); return null;
                }
                if (_.resolver.leadsIntoPackageLeftOutside(code_req, file.path)) return null;
                if (_.leaves_installed_packages_on_disk && isInNodeModules(file.path)) return .ConfigPaths;
                if (_.start_names_nothing && !endsInExtension(_.request.suffix) && file.host_module == null && _.resolver.isDataFile(file.path, code_req.kind, _.request.site.type_attribute)) {
                    * = _.tried.remove(text); return null;
                }
                cand = .File(file);
            },
            .HostModule m => { cand = .HostModule(m); },
            .External ext => {
                if (ext.kind == .UncompiledCode) {
                    if (df := _.findModuleOfDataUrl(ext.specifier)) { cand = .File(df); } else return .ExternalCandidate;
                } else return null;
            },
            .Erased, .NotFound => return null,
        }
        _.candidates.push(cand);
        let tb = ByteBuf.fromSlice(text);
        _.spellings.push(SpellingPair{ text: tb.intoRaw(), candidate: cand });
        return null;
    }

    ~init() {
        _.extensions.~init(); _.tried.~init(); _.runtime_modules.~init(); _.candidates.~init();
        let i: usize = 0;
        while (i < _.spellings.len()) : (i += 1) { let r = _.spellings.get(i).text; freeRawBuf(*r); }
        _.spellings.~init();
    }
}

pub fn isInside(path: []const u8, folder: []const u8): bool {
    if (!hasPrefix(path, folder)) return false;
    const rest = path[folder.len..];
    return rest.len == 0 || hasPrefix(rest, "/") || hasSuffix(folder, "/");
}

pub fn isLeftOutOfWalks(folder: []const u8): bool {
    return std.mem.eql(u8, folder, "node_modules") || (hasPrefix(folder, ".") && !isDotSegment(folder));
}

pub fn isPath(specifier: []const u8): bool {
    return isAbsolutePath(specifier) || hasPrefix(specifier, "./") || hasPrefix(specifier, "../");
}

pub fn namesFolder(written: []const u8): bool {
    let start: usize = 0; let i: usize = 0;
    while (i <= written.len) : (i += 1) {
        if (i == written.len || written[i] == '/') {
            const seg = written[start..i];
            if (seg.len > 0 && !isDotSegment(seg)) return true;
            start = i + 1;
        }
    }
    return false;
}

pub fn endsInExtension(written_end: []const u8): bool {
    const name = splitAfterLastSlash(written_end).right;
    if (dot := lastIndexOfChar(name, '.')) return dot + 1 < name.len;
    return false;
}

pub fn hasExtension(name: []const u8): bool {
    let i: usize = 1;
    while (i < name.len) : (i += 1) { if (name[i] == '.') return true; }
    return false;
}

pub fn classifyPrefix(prefix: []const u8, suffix: []const u8): PrefixKind {
    if (prefix.len == 0) return PrefixKind{ tag: .Empty };
    for (url of URL_PREFIXES) { if (hasPrefix(prefix, url)) return PrefixKind{ tag: .Url }; }
    for (url of URL_PREFIXES) { if (hasPrefix(url, prefix)) return PrefixKind{ tag: .Unclear }; }
    if (containsChar(prefix, '?') || containsChar(suffix, '?') || containsChar(prefix, 0) || containsChar(suffix, 0)) return PrefixKind{ tag: .NeverResolves };
    if (containsChar(prefix, '\\') || containsChar(suffix, '\\') || isDotSegment(splitAfterLastSlash(prefix).right) || hasDotSegmentIn(suffix)) return PrefixKind{ tag: .Unclear };
    if (hasPrefix(prefix, "#")) return PrefixKind{ tag: .PackageImports };
    if (isPath(prefix)) return PrefixKind{ tag: .Path };
    if (hasPrefix(prefix, ".")) return PrefixKind{ tag: .Unclear };
    for (scheme of HOST_SCHEMES) { if (hasPrefix(prefix, scheme)) return PrefixKind{ tag: .HostScheme }; }
    if (name := writtenPackageName(prefix)) { if (name.len < prefix.len) return PrefixKind{ tag: .Package, name: name }; }
    return PrefixKind{ tag: .IncompletePackageName };
}

fn hasDotSegmentIn(text: []const u8): bool {
    let start: usize = 0; let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '/') { if (isDotSegment(text[start..i])) return true; start = i + 1; }
    }
    return false;
}

pub fn isDotSegment(segment: []const u8): bool { return std.mem.eql(u8, segment, ".") || std.mem.eql(u8, segment, ".."); }
pub fn matchesPattern(text: []const u8, prefix: []const u8, suffix: []const u8): bool { return text.len >= prefix.len + suffix.len && hasPrefix(text, prefix) && hasSuffix(text, suffix); }

pub fn specifierSpellings(written: []const u8, extensions: ByteBufVec): ByteBufVec {
    let spellings = ByteBufVec{};
    spellings.pushSlice(written);
    const parts = splitAfterLastSlash(written);
    if (dot := lastIndexOfChar(parts.right, '.')) {
        const split_at = parts.left.len + dot;
        const stem = written[0..split_at];
        const ext = written[split_at..];
        if (extensions.contains(ext)) spellings.pushSlice(stem);
        for (we of REWRITABLE_EXTENSIONS) {
            for (rw of rewrittenExtensions(we)) {
                if (std.mem.eql(u8, rw, ext)) { spellings.pushOwned(ByteBuf.concat2(stem, we)); break; }
            }
        }
    }
    return move spellings;
}

pub fn matchTarget(target: []const u8, path: []const u8): ([]const u8)? {
    const first_star = indexOfChar(target, '*') orelse return null;
    const star_count = countChar(target, '*');
    if (star_count == 0 || path.len < target.len - star_count) return null;
    const matched_len = (path.len - (target.len - star_count)) / star_count;
    if (first_star + matched_len > path.len) return null;
    const matched = path[first_star..first_star + matched_len];
    const replaced = replaceStarOwned(target, matched);
    return if (std.mem.eql(u8, replaced.slice(), path)) matched else null;
}

pub fn splitAfterLastSlash(text: []const u8): SplitSlice {
    let pos: usize = 0;
    if (slash := lastIndexOfChar(text, '/')) pos = slash + 1;
    return SplitSlice{ left: text[0..pos], right: text[pos..] };
}

pub fn compareCandidates(a: ComputedCandidate, b: ComputedCandidate): i32 {
    return switch (a) {
        .File fa => switch (b) {
            .File fb => {
                const pc = compareBytes(fa.path, fb.path);
                if (pc != 0) return pc;
                const hc = compareOptBytes(fa.host_module, fb.host_module);
                if (hc != 0) return hc;
                return if (fa.required == fb.required) 0 else if (fa.required) 1 else -1;
            },
            .HostModule => -1,
        },
        .HostModule ha => switch (b) { .File => 1, .HostModule hb => compareBytes(ha, hb) },
    };
}

pub fn writtenPackageName(specifier: []const u8): ([]const u8)? {
    const slash = indexOfChar(specifier, '/');
    if (!hasPrefix(specifier, "@")) return specifier[0..(slash ?? specifier.len)];
    const first = slash orelse return null;
    const scope_len = first + 1;
    let name_len: usize = specifier.len;
    if (second := indexOfChar(specifier[scope_len..], '/')) name_len = scope_len + second;
    return specifier[0..name_len];
}

pub fn installedName(specifier: []const u8): ([]const u8)? {
    if (specifier.len == 0) return null;
    const name = writtenPackageName(specifier) orelse return null;
    if (hasPrefix(name, ".") || containsChar(name, '\\') || containsChar(name, '%')) return null;
    const scope_marker_len: usize = if (hasPrefix(name, "@")) 1 else 0;
    if (at := indexOfChar(name[scope_marker_len..], '@')) return name[0..scope_marker_len + at];
    return name;
}

const TS_REWRITE_JS: [3][]const u8 = [ ".ts", ".tsx", ".mts" ];
const TS_REWRITE_MJS: [1][]const u8 = [ ".mts" ];
const TS_REWRITE_CJS: [1][]const u8 = [ ".cts" ];

pub fn rewrittenExtensions(extension: []const u8): []const []const u8 {
    if (std.mem.eql(u8, extension, ".js") || std.mem.eql(u8, extension, ".jsx")) return TS_REWRITE_JS[0..3];
    if (std.mem.eql(u8, extension, ".mjs")) return TS_REWRITE_MJS[0..1];
    if (std.mem.eql(u8, extension, ".cjs")) return TS_REWRITE_CJS[0..1];
    const empty: [0][]const u8 = undefined;
    return empty[0..0];
}

fn hasPrefix(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }
fn hasSuffix(s: []const u8, suf: []const u8): bool { return s.len >= suf.len && std.mem.eql(u8, s[s.len - suf.len..], suf); }
fn containsChar(s: []const u8, ch: u8): bool { return indexOfChar(s, ch) != null; }
fn indexOfChar(s: []const u8, ch: u8): usize? { let i: usize = 0; while (i < s.len) : (i += 1) { if (s[i] == ch) return i; } return null; }
fn lastIndexOfChar(s: []const u8, ch: u8): usize? { let i: usize = s.len; while (i > 0) { i -= 1; if (s[i] == ch) return i; } return null; }
fn lastIndexOf(s: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || needle.len > s.len) return null;
    let i: usize = s.len - needle.len + 1;
    while (i > 0) { i -= 1; if (std.mem.eql(u8, s[i..i + needle.len], needle)) return i; }
    return null;
}
fn countChar(s: []const u8, ch: u8): usize { let n: usize = 0; for (b of s) { if (b == ch) n += 1; } return n; }
fn replaceStarOwned(target: []const u8, replacement: []const u8): ByteBuf {
    let out = ByteBuf{};
    for (b of target) { if (b == '*') out.extendSlice(replacement); else out.pushByte(b); }
    return move out;
}
fn compareBytes(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) { if (a[i] < b[i]) return -1; if (a[i] > b[i]) return 1; }
    return if (a.len < b.len) -1 else if (a.len > b.len) 1 else 0;
}
fn compareOptBytes(a: ([]const u8)?, b: ([]const u8)?): i32 {
    if (av := a) { if (bv := b) return compareBytes(av, bv); return 1; }
    return if (b != null) -1 else 0;
}
fn withoutTrailingSlash(path: []const u8): []const u8 { return if (path.len > 1 && path[path.len - 1] == '/') path[0..path.len - 1] else path; }
fn isAbsolutePath(path: []const u8): bool { return path.len > 0 && path[0] == '/'; }
fn rootLength(path: []const u8): usize { return if (path.len > 0 && path[0] == '/') 1 else 0; }
fn parentDirectoryLen(path: []const u8): usize {
    const clean = withoutTrailingSlash(path);
    if (slash := lastIndexOfChar(clean, '/')) return if (slash == 0) 1 else slash;
    return clean.len;
}
fn parentDirectory(path: []const u8): []const u8 {
    const clean = withoutTrailingSlash(path);
    if (slash := lastIndexOfChar(clean, '/')) return if (slash == 0) "/" else clean[0..slash];
    return clean;
}
fn isInNodeModules(path: []const u8): bool { return lastIndexOf(path, INSTALLED_IN) != null || hasSuffix(path, "/node_modules"); }
fn insidePath(dir: []const u8, name: []const u8): ByteBuf {
    const clean = withoutTrailingSlash(dir);
    if (clean.len == 0) return ByteBuf.fromSlice(name);
    if (std.mem.eql(u8, clean, "/")) return ByteBuf.concat2("/", name);
    return ByteBuf.concat3(clean, "/", name);
}
fn joinPath(base: []const u8, rel: []const u8): ByteBuf { return if (isAbsolutePath(rel)) ByteBuf.fromSlice(rel) else joinUnrooted(base, rel); }
fn joinUnrooted(base: []const u8, rel: []const u8): ByteBuf {
    if (rel.len == 0) return ByteBuf.fromSlice(base);
    if (hasPrefix(rel, "./")) return insidePath(base, rel[2..]);
    return insidePath(base, rel);
}
