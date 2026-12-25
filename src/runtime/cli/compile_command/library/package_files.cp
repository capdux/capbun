// Source: bun-v1.5.0 src/runtime/cli/compile_command/library/package_files.rs | Eco: standalone

//! Library build `package.json`, README/LICENSE documents, `exports`, `typesVersions`, and `bin` emitter.

pub type ContextHandle = *!?;
pub type ProjectHandle = *!?;
pub type CompilerOptionsHandle = *!?;
pub type LogHandle = *!?;
pub type OutputFileListHandle = *!?;
pub type OutputFileHandle = *!?;
pub type ArenaHandle = *!?;
pub type ExprHandle = *!?;
pub type ObjectHandle = *!?;
pub type ArrayHandle = *!?;
pub type KeptExportHandle = *!?;
pub type DirHandle = *!?;

pub const FIELDS_COPIED_FIRST: [11]string = [
    "name",
    "version",
    "description",
    "keywords",
    "homepage",
    "bugs",
    "license",
    "author",
    "contributors",
    "funding",
    "repository",
];
pub const FIELDS_COPIED_LAST: [8]string = [
    "engines",
    "os",
    "cpu",
    "dependencies",
    "peerDependencies",
    "peerDependenciesMeta",
    "optionalDependencies",
    "publishConfig",
];
pub const NODE_IMPORT: [3]string = [ "node", "import", "default" ];
pub const NODE_REQUIRE: [3]string = [ "node", "require", "default" ];
pub const BUNDLER_CONDITIONS: [2]string = [ "import", "default" ];
pub const BROWSER_CONDITIONS: [3]string = [ "browser", "import", "default" ];
pub const DOCUMENT_NAMES: [3]string = [ "README", "LICENSE", "LICENCE" ];
pub const MAX_PACKAGE_NAME_LENGTH: usize = 214;
pub const AOT_CONDITION: string = "bun";
pub const URL_SYNTAX: string = "?#";

pub enum ModuleFormat: u8 {
    Esm = 0,
    CommonJs = 1,
}

pub enum OutputKind: u8 {
    EntryPoint = 0,
    Chunk = 1,
    Asset = 2,
    SourceMap = 3,
    Declaration = 4,
    AotSource = 5,
}

pub err PackageFilesError {
    OutOfMemory,
    PrintFailed,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct SubpathEntry {
    path: RawBytes,
    file_index: usize,
}

pub @c {
    fn Bun__PkgFiles__allocBytes(len: usize): ([*]u8!)?;
    fn Bun__PkgFiles__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__PkgFiles__allocRawList(cap: usize): ([*]RawBytes!)?;
    fn Bun__PkgFiles__reallocRawList(ptr: ([*]RawBytes!)?, old_cap: usize, new_cap: usize): ([*]RawBytes!)?;
    fn Bun__PkgFiles__freeRawList(ptr: ([*]RawBytes!)?, cap: usize);
    fn Bun__PkgFiles__allocSubpathList(cap: usize): ([*]SubpathEntry!)?;
    fn Bun__PkgFiles__reallocSubpathList(ptr: ([*]SubpathEntry!)?, old_cap: usize, new_cap: usize): ([*]SubpathEntry!)?;
    fn Bun__PkgFiles__freeSubpathList(ptr: ([*]SubpathEntry!)?, cap: usize);

    fn Bun__PkgFiles__ctxWorkingDir(ctx: ContextHandle, out: *RawBytes!);
    fn Bun__PkgFiles__ctxOutdir(ctx: ContextHandle, out: *RawBytes!);
    fn Bun__PkgFiles__ctxIsCjs(ctx: ContextHandle): bool;
    fn Bun__PkgFiles__projectFind(dir_ptr: ([*]const u8!)?, dir_len: usize): ProjectHandle;
    fn Bun__PkgFiles__projectDrop(proj: ProjectHandle);
    fn Bun__PkgFiles__projectDir(proj: ProjectHandle, out: *RawBytes!);
    fn Bun__PkgFiles__projectParsePackageJson(proj: ProjectHandle, arena: ArenaHandle): ExprHandle;
    fn Bun__PkgFiles__absolutePath(
        base_ptr: ([*]const u8!)?,
        base_len: usize,
        rel_ptr: ([*]const u8!)?,
        rel_len: usize,
        out: *RawBytes!,
    ): bool;
    fn Bun__PkgFiles__basename(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!);
    fn Bun__PkgFiles__pushAssetOutputFile(
        output_files: OutputFileListHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        data_ptr: ([*]const u8!)?,
        data_len: usize,
    );
    fn Bun__PkgFiles__errAndExit(msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__PkgFiles__urlSyntaxExit(path_ptr: ([*]const u8!)?, path_len: usize);

    fn Bun__PkgFiles__openDir(dir_ptr: ([*]const u8!)?, dir_len: usize): DirHandle;
    fn Bun__PkgFiles__closeDir(dir: DirHandle);
    fn Bun__PkgFiles__dirNextFile(dir: DirHandle, out_name: *RawBytes!): bool;
    fn Bun__PkgFiles__readFileInDir(dir: DirHandle, name_ptr: ([*]const u8!)?, name_len: usize, out_data: *RawBytes!): bool;

    fn Bun__PkgFiles__outputFilesLen(list: OutputFileListHandle): usize;
    fn Bun__PkgFiles__outputFileAt(list: OutputFileListHandle, index: usize): OutputFileHandle;
    fn Bun__PkgFiles__outputFileKind(file: OutputFileHandle): u8;
    fn Bun__PkgFiles__outputFileIsJsLike(file: OutputFileHandle): bool;
    fn Bun__PkgFiles__outputFileEntryPointIndex(file: OutputFileHandle): usize;
    fn Bun__PkgFiles__outputFileSrcPath(file: OutputFileHandle, out: *RawBytes!);
    fn Bun__PkgFiles__outputFilePosixDestPath(file: OutputFileHandle, out: *RawBytes!): bool;
    fn Bun__PkgFiles__outputFileSubpath(
        file: OutputFileHandle,
        root_ptr: ([*]const u8!)?,
        root_len: usize,
        out: *RawBytes!,
    ): bool;
    fn Bun__PkgFiles__declarationPathBeside(js_ptr: ([*]const u8!)?, js_len: usize, out: *RawBytes!): bool;
    fn Bun__PkgFiles__declarationFileBeside(src_ptr: ([*]const u8!)?, src_len: usize, out: *RawBytes!): bool;
    fn Bun__PkgFiles__typedPathBeside(js_ptr: ([*]const u8!)?, js_len: usize, out: *RawBytes!): bool;

    fn Bun__PkgFiles__arenaNew(): ArenaHandle;
    fn Bun__PkgFiles__arenaDrop(arena: ArenaHandle);
    fn Bun__PkgFiles__astInitStore();
    fn Bun__PkgFiles__jsonString(arena: ArenaHandle, ptr: ([*]const u8!)?, len: usize): ExprHandle;
    fn Bun__PkgFiles__jsonObjectNew(): ObjectHandle;
    fn Bun__PkgFiles__jsonObjectToExpr(obj: ObjectHandle): ExprHandle;
    fn Bun__PkgFiles__jsonObjectPut(arena: ArenaHandle, obj: ObjectHandle, k_ptr: ([*]const u8!)?, k_len: usize, val: ExprHandle);
    fn Bun__PkgFiles__jsonObjectHas(obj: ObjectHandle, k_ptr: ([*]const u8!)?, k_len: usize): bool;
    fn Bun__PkgFiles__jsonObjectCount(obj: ObjectHandle): usize;
    fn Bun__PkgFiles__jsonArrayNew(): ArrayHandle;
    fn Bun__PkgFiles__jsonArrayPush(arena: ArenaHandle, arr: ArrayHandle, val: ExprHandle);
    fn Bun__PkgFiles__jsonArrayToExpr(arr: ArrayHandle): ExprHandle;
    fn Bun__PkgFiles__exprGet(expr: ExprHandle, k_ptr: ([*]const u8!)?, k_len: usize): ExprHandle;
    fn Bun__PkgFiles__exprAsUtf8(expr: ExprHandle, out: *RawBytes!): bool;
    fn Bun__PkgFiles__exprAsBool(expr: ExprHandle, out_val: *bool!): bool;
    fn Bun__PkgFiles__exprIsObject(expr: ExprHandle): bool;
    fn Bun__PkgFiles__exprIsNull(expr: ExprHandle): bool;
    fn Bun__PkgFiles__exprArrayLen(expr: ExprHandle): usize;
    fn Bun__PkgFiles__exprArrayAt(expr: ExprHandle, idx: usize): ExprHandle;
    fn Bun__PkgFiles__exprPropCount(expr: ExprHandle): usize;
    fn Bun__PkgFiles__exprPropKeyAt(expr: ExprHandle, idx: usize, out_key: *RawBytes!);
    fn Bun__PkgFiles__exprPropValAt(expr: ExprHandle, idx: usize): ExprHandle;
    fn Bun__PkgFiles__compilerOptionsEmit(arena: ArenaHandle, opts: CompilerOptionsHandle, pkg_obj: ObjectHandle);
    fn Bun__PkgFiles__printJson(expr: ExprHandle, out: *RawBytes!): bool;

    fn Bun__PkgFiles__logWarning(log: LogHandle, pkg_ptr: ([*]const u8!)?, pkg_len: usize, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__PkgFiles__keptExportFile(file_index: usize): KeptExportHandle;
    fn Bun__PkgFiles__keptExportDeclsOf(file_index: usize): KeptExportHandle;
    fn Bun__PkgFiles__keptExportConditionsNew(): KeptExportHandle;
    fn Bun__PkgFiles__keptExportConditionsPush(
        parent: KeptExportHandle,
        cond_ptr: ([*]const u8!)?,
        cond_len: usize,
        child: KeptExportHandle,
    );
    fn Bun__PkgFiles__keptExportDrop(kept: KeptExportHandle);
    fn Bun__PkgFiles__keptExportCollapse(kept: KeptExportHandle): KeptExportHandle;
    fn Bun__PkgFiles__keptExportResolve(
        kept: KeptExportHandle,
        conds_ptr: ([*]const RawBytes!)?,
        conds_len: usize,
        out_index: *usize!,
    ): bool;
    fn Bun__PkgFiles__keptExportApplyFallback(kept: KeptExportHandle): KeptExportHandle;
    fn Bun__PkgFiles__keptExportMarkFiles(kept: KeptExportHandle, flags: [*]bool!, flags_len: usize);
    fn Bun__PkgFiles__keptExportWriteExpr(
        kept: KeptExportHandle,
        arena: ArenaHandle,
        exported_ctx: *!?,
    ): ExprHandle;
}

fn rawSlice(raw: RawBytes): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

/// Owned byte buffer with deterministic RAII deallocation.
pub struct OwnedBytes {
    raw: RawBytes = RawBytes{ ptr: null, len: 0 },

    static fn copyFrom(bytes: []const u8): OwnedBytes? {
        if (bytes.len == 0) {
            return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        }
        const ptr = unsafe { Bun__PkgFiles__allocBytes(bytes.len) };
        if (p := ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: bytes.len } };
        }
        return null;
    }

    static fn concat2(a: []const u8, b: []const u8): OwnedBytes? {
        const total = a.len + b.len;
        if (total == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
        const ptr = unsafe { Bun__PkgFiles__allocBytes(total) };
        if (p := ptr) {
            if (a.len > 0) unsafe { @memcpy(p[0..a.len], a); }
            if (b.len > 0) unsafe { @memcpy(p[a.len..total], b); }
            return OwnedBytes{ raw: RawBytes{ ptr: p, len: total } };
        }
        return null;
    }

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn takeRaw(*_): RawBytes {
        const out = _.raw;
        _.raw = RawBytes{ ptr: null, len: 0 };
        return out;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__PkgFiles__freeBytes(p, n); }
        }
    }
}

/// Owned list of byte slices with deterministic RAII deallocation.
pub struct BytesList {
    ptr: ([*]RawBytes!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn get(index: usize): []const u8 {
        if (index >= _.len) return "";
        if (p := _.ptr) {
            const entry = unsafe { p[index] };
            if (entry.len == 0) return "";
            if (ep := entry.ptr) {
                return unsafe { ep[0..entry.len] };
            }
        }
        return "";
    }

    fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (std.mem.eql(u8, _.get(i), needle)) return true;
        }
        return false;
    }

    fn pushOwned(*_, move item: OwnedBytes): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next_ptr = if (_.ptr == null)
                unsafe { Bun__PkgFiles__allocRawList(new_cap) }
            else
                unsafe { Bun__PkgFiles__reallocRawList(_.ptr, _.cap, new_cap) };
            if (next_ptr == null) return false;
            _.ptr = next_ptr;
            _.cap = new_cap;
        }
        if (p := _.ptr) {
            let mp = p;
            let mut_item = move item;
            unsafe { mp[_.len] = mut_item.takeRaw(); }
            _.len += 1;
            return true;
        }
        return false;
    }

    fn pushCopy(*_, bytes: []const u8): bool {
        if (owned := OwnedBytes.copyFrom(bytes)) {
            return _.pushOwned(move owned);
        }
        return false;
    }

    fn sortLexicographical(*_) {
        if (_.len < 2) return;
        if (p := _.ptr) {
            let mp = p;
            let i: usize = 1;
            while (i < _.len) : (i += 1) {
                const key = unsafe { mp[i] };
                const key_s = rawSlice(key);
                let j: usize = i;
                while (j > 0) {
                    const prev = unsafe { mp[j - 1] };
                    const prev_s = rawSlice(prev);
                    if (std.mem.order(u8, prev_s, key_s) != .gt) break;
                    unsafe { mp[j] = prev; }
                    j -= 1;
                }
                unsafe { mp[j] = key; }
            }
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (ep := entry.ptr) {
                    unsafe { Bun__PkgFiles__freeBytes(ep, entry.len); }
                }
            }
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__PkgFiles__freeRawList(p, c); }
        }
    }
}

/// Owned list of `(subpath, file_index)` pairs with RAII deallocation.
pub struct SubpathList {
    ptr: ([*]SubpathEntry!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn getPath(index: usize): []const u8 {
        if (index >= _.len) return "";
        if (p := _.ptr) {
            const entry = unsafe { p[index] };
            if (entry.path.len == 0) return "";
            if (ep := entry.path.ptr) {
                return unsafe { ep[0..entry.path.len] };
            }
        }
        return "";
    }

    fn getFileIndex(index: usize): usize {
        if (index >= _.len) return 0;
        if (p := _.ptr) {
            return unsafe { p[index].file_index };
        }
        return 0;
    }

    fn push(*_, path: []const u8, file_index: usize): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next_ptr = if (_.ptr == null)
                unsafe { Bun__PkgFiles__allocSubpathList(new_cap) }
            else
                unsafe { Bun__PkgFiles__reallocSubpathList(_.ptr, _.cap, new_cap) };
            if (next_ptr == null) return false;
            _.ptr = next_ptr;
            _.cap = new_cap;
        }
        if (owned := OwnedBytes.copyFrom(path)) {
            if (p := _.ptr) {
                let mp = p;
                let mut_owned = move owned;
                unsafe {
                    mp[_.len] = SubpathEntry{
                        path: mut_owned.takeRaw(),
                        file_index: file_index,
                    };
                }
                _.len += 1;
                return true;
            }
        }
        return false;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const entry = unsafe { p[i] };
                if (ep := entry.path.ptr) {
                    unsafe { Bun__PkgFiles__freeBytes(ep, entry.path.len); }
                }
            }
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            unsafe { Bun__PkgFiles__freeSubpathList(p, c); }
        }
    }
}

pub struct OwnedArena {
    handle: ArenaHandle = null,

    static fn create(): OwnedArena {
        return OwnedArena{ handle: unsafe { Bun__PkgFiles__arenaNew() } };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__PkgFiles__arenaDrop(h); }
        }
    }
}

pub struct OwnedProject {
    handle: ProjectHandle = null,

    static fn find(dir: []const u8): OwnedProject {
        const ptr: ([*]const u8!)? = if (dir.len == 0) null else dir.ptr;
        return OwnedProject{ handle: unsafe { Bun__PkgFiles__projectFind(ptr, dir.len) } };
    }

    fn directory(): []const u8 {
        let raw = RawBytes{ ptr: null, len: 0 };
        unsafe { Bun__PkgFiles__projectDir(_.handle, &raw); }
        if (raw.len == 0) return "";
        if (p := raw.ptr) return unsafe { p[0..raw.len] };
        return "";
    }

    fn parsePackageJson(arena: ArenaHandle): ExprHandle {
        return unsafe { Bun__PkgFiles__projectParsePackageJson(_.handle, arena) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__PkgFiles__projectDrop(h); }
        }
    }
}

pub struct OwnedDir {
    handle: DirHandle = null,

    static fn open(dir: []const u8): OwnedDir {
        const ptr: ([*]const u8!)? = if (dir.len == 0) null else dir.ptr;
        return OwnedDir{ handle: unsafe { Bun__PkgFiles__openDir(ptr, dir.len) } };
    }

    fn isOpen(): bool {
        return _.handle != null;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__PkgFiles__closeDir(h); }
        }
    }
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        const la = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const lb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (la != lb) return false;
    }
    return true;
}

pub fn isDocument(file_name: []const u8): bool {
    for (doc_name of DOCUMENT_NAMES) {
        if (file_name.len < doc_name.len) continue;
        if (!eqIgnoreAsciiCase(file_name[0..doc_name.len], doc_name)) continue;
        if (file_name.len == doc_name.len || file_name[doc_name.len] == '.') {
            return true;
        }
    }
    return false;
}

/// An entry of `files` is a glob. `?` escapes characters that all package managers interpret.
pub fn patternFor(path: []const u8): OwnedBytes? {
    if (path.len == 0) return OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    const ptr = unsafe { Bun__PkgFiles__allocBytes(path.len) };
    if (p := ptr) {
        let mp = p;
        let i: usize = 0;
        while (i < path.len) : (i += 1) {
            const b = path[i];
            const escaped: u8 = if (b == '[' || b == ']' || b == '{' || b == '}' || b == '(' || b == ')' || b == '\\')
                '?'
            else if (i == 0 && (b == '!' || b == '#'))
                '?'
            else
                b;
            unsafe { mp[i] = escaped; }
        }
        return OwnedBytes{ raw: RawBytes{ ptr: p, len: path.len } };
    }
    return null;
}

pub fn withoutScope(package_name: []const u8): []const u8 {
    if (package_name.len == 0 || package_name[0] != '@') return package_name;
    let i: usize = package_name.len;
    while (i > 0) {
        i -= 1;
        if (package_name[i] == '/') {
            return package_name[i + 1..];
        }
    }
    return package_name;
}

pub fn validPackageName(folder: []const u8): OwnedBytes? {
    let buf: [214]u8 = undefined;
    let out_len: usize = 0;
    let skipping_leading = true;
    for (raw_b of folder) {
        const lower = if (raw_b >= 'A' && raw_b <= 'Z') raw_b + 32 else raw_b;
        const mapped: u8 = if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '-' || lower == '_' || lower == '.')
            lower
        else
            '-';
        if (skipping_leading && (mapped == '.' || mapped == '_' || mapped == '-')) {
            continue;
        }
        skipping_leading = false;
        if (out_len < MAX_PACKAGE_NAME_LENGTH) {
            buf[out_len] = mapped;
            out_len += 1;
        }
    }
    if (out_len == 0) {
        return OwnedBytes.copyFrom("package");
    }
    return OwnedBytes.copyFrom(buf[0..out_len]);
}

fn containsAnyByte(haystack: []const u8, needles: []const u8): bool {
    for (b of haystack) {
        for (n of needles) {
            if (b == n) return true;
        }
    }
    return false;
}

pub struct JsonBuilder {
    arena: ArenaHandle,

    fn str(value: []const u8): ExprHandle {
        const ptr: ([*]const u8!)? = if (value.len == 0) null else value.ptr;
        return unsafe { Bun__PkgFiles__jsonString(_.arena, ptr, value.len) };
    }

    fn relativePath(path: []const u8): ExprHandle {
        if (joined := OwnedBytes.concat2("./", path)) {
            return _.str(joined.slice());
        }
        return _.str(path);
    }

    fn put(obj: ObjectHandle, key: []const u8, value: ExprHandle) {
        const ptr: ([*]const u8!)? = if (key.len == 0) null else key.ptr;
        unsafe { Bun__PkgFiles__jsonObjectPut(_.arena, obj, ptr, key.len, value); }
    }

    fn copyFields(src: ExprHandle, fields: []const string, to: ObjectHandle) {
        if (src == null) return;
        for (field of fields) {
            const val = unsafe { Bun__PkgFiles__exprGet(src, field.ptr, field.len) };
            if (val != null) {
                _.put(to, field, val);
            }
        }
    }
}

pub struct Warnings {
    log: LogHandle,
    package_json: OwnedBytes,

    fn add(msg: []const u8) {
        const pkg = _.package_json.slice();
        const pkg_ptr: ([*]const u8!)? = if (pkg.len == 0) null else pkg.ptr;
        const msg_ptr: ([*]const u8!)? = if (msg.len == 0) null else msg.ptr;
        unsafe { Bun__PkgFiles__logWarning(_.log, pkg_ptr, pkg.len, msg_ptr, msg.len); }
    }

    fn addOmittedExport(subpath: []const u8) {
        if (p1 := OwnedBytes.concat2("has no \"", subpath)) {
            if (p2 := OwnedBytes.concat2(p1.slice(), "\" export, because no entry point builds it")) {
                _.add(p2.slice());
            }
        }
    }

    fn addOmittedExecutable(name: []const u8, written: []const u8) {
        if (p1 := OwnedBytes.concat2("has no \"", name)) {
            if (p2 := OwnedBytes.concat2(p1.slice(), "\" bin, because ")) {
                if (p3 := OwnedBytes.concat2(p2.slice(), written)) {
                    if (p4 := OwnedBytes.concat2(p3.slice(), " is not an entry point")) {
                        _.add(p4.slice());
                    }
                }
            }
        }
    }
}

pub struct PackageRequest {
    project: ProjectHandle,
    project_directory: []const u8,
    outdir: []const u8,
    outdir_as_written: []const u8,
    root_directory: []const u8,
    module_format: ModuleFormat,
    compiler_options: CompilerOptionsHandle,
    already_in_outdir: *const BytesList,
}

pub fn addDocuments(project_directory: []const u8, output_files: OutputFileListHandle) {
    const dir = OwnedDir.open(project_directory);
    if (!dir.isOpen()) return;
    let names = BytesList{};
    let raw_name = RawBytes{ ptr: null, len: 0 };
    while (unsafe { Bun__PkgFiles__dirNextFile(dir.handle, &raw_name) }) {
        const owned = OwnedBytes{ raw: raw_name };
        raw_name = RawBytes{ ptr: null, len: 0 };
        if (isDocument(owned.slice())) {
            * = names.pushOwned(move owned);
        }
    }
    names.sortLexicographical();
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        const name = names.get(i);
        let raw_data = RawBytes{ ptr: null, len: 0 };
        const nptr: ([*]const u8!)? = if (name.len == 0) null else name.ptr;
        if (unsafe { Bun__PkgFiles__readFileInDir(dir.handle, nptr, name.len, &raw_data) }) {
            const data = OwnedBytes{ raw: raw_data };
            const dslice = data.slice();
            const dptr: ([*]const u8!)? = if (dslice.len == 0) null else dslice.ptr;
            unsafe { Bun__PkgFiles__pushAssetOutputFile(output_files, nptr, name.len, dptr, dslice.len); }
        }
    }
}

pub fn addPackageFiles(
    ctx: ContextHandle,
    root_directory: []const u8,
    compiler_options: CompilerOptionsHandle,
    already_in_outdir: *const BytesList,
    log: LogHandle,
    output_files: OutputFileListHandle,
) {
    let wd_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__PkgFiles__ctxWorkingDir(ctx, &wd_raw); }
    const working_directory = rawSlice(wd_raw);

    let outdir_written_raw = RawBytes{ ptr: null, len: 0 };
    unsafe { Bun__PkgFiles__ctxOutdir(ctx, &outdir_written_raw); }
    const outdir_as_written = rawSlice(outdir_written_raw);

    const project = OwnedProject.find(working_directory);
    const project_dir = project.directory();
    addDocuments(project_dir, output_files);

    let abs_outdir_raw = RawBytes{ ptr: null, len: 0 };
    const wd_ptr: ([*]const u8!)? = if (working_directory.len == 0) null else working_directory.ptr;
    const ow_ptr: ([*]const u8!)? = if (outdir_as_written.len == 0) null else outdir_as_written.ptr;
    * = unsafe { Bun__PkgFiles__absolutePath(wd_ptr, working_directory.len, ow_ptr, outdir_as_written.len, &abs_outdir_raw) };
    const abs_outdir = OwnedBytes{ raw: abs_outdir_raw };

    const module_format: ModuleFormat = if (unsafe { Bun__PkgFiles__ctxIsCjs(ctx) }) .CommonJs else .Esm;
    const request = PackageRequest{
        project: project.handle,
        project_directory: project_dir,
        outdir: abs_outdir.slice(),
        outdir_as_written: outdir_as_written,
        root_directory: root_directory,
        module_format: module_format,
        compiler_options: compiler_options,
        already_in_outdir: already_in_outdir,
    };

    const res = writePackageJson(&request, output_files, log) catch |e| {
        const msg = if (e == error.OutOfMemory)
            "failed to write package.json: OutOfMemory"
        else
            "failed to write package.json: PrintFailed";
        unsafe { Bun__PkgFiles__errAndExit(msg.ptr, msg.len); }
        return;
    };
    const data = res.slice();
    const dptr: ([*]const u8!)? = if (data.len == 0) null else data.ptr;
    const pkg_name = "package.json";
    unsafe { Bun__PkgFiles__pushAssetOutputFile(output_files, pkg_name.ptr, pkg_name.len, dptr, data.len); }
}

fn findExportedIndex(
    sources: *const BytesList,
    javascripts: *const BytesList,
    project_directory: []const u8,
    outdir: []const u8,
    written: []const u8,
): usize? {
    let target_raw = RawBytes{ ptr: null, len: 0 };
    const pd_ptr: ([*]const u8!)? = if (project_directory.len == 0) null else project_directory.ptr;
    const wr_ptr: ([*]const u8!)? = if (written.len == 0) null else written.ptr;
    if (!unsafe { Bun__PkgFiles__absolutePath(pd_ptr, project_directory.len, wr_ptr, written.len, &target_raw) }) {
        return null;
    }
    const target = OwnedBytes{ raw: target_raw };
    const target_s = target.slice();
    const od_ptr: ([*]const u8!)? = if (outdir.len == 0) null else outdir.ptr;
    let i: usize = 0;
    while (i < sources.len) : (i += 1) {
        if (std.mem.eql(u8, sources.get(i), target_s)) return i;
        const js_s = javascripts.get(i);
        let js_abs_raw = RawBytes{ ptr: null, len: 0 };
        const jp: ([*]const u8!)? = if (js_s.len == 0) null else js_s.ptr;
        if (unsafe { Bun__PkgFiles__absolutePath(od_ptr, outdir.len, jp, js_s.len, &js_abs_raw) }) {
            const js_abs = OwnedBytes{ raw: js_abs_raw };
            if (std.mem.eql(u8, js_abs.slice(), target_s)) return i;
        }
    }
    return null;
}

fn buildConditionsOf(
    json: JsonBuilder,
    js_path: []const u8,
    decl_path: []const u8,
    typed_path: []const u8,
): ExprHandle {
    const conds = unsafe { Bun__PkgFiles__jsonObjectNew() };
    if (typed_path.len > 0) {
        json.put(conds, AOT_CONDITION, json.relativePath(typed_path));
    }
    if (decl_path.len > 0) {
        json.put(conds, "types", json.relativePath(decl_path));
    }
    json.put(conds, "default", json.relativePath(js_path));
    return unsafe { Bun__PkgFiles__jsonObjectToExpr(conds) };
}

fn writeExecutables(
    json: JsonBuilder,
    existing: ExprHandle,
    sources: *const BytesList,
    javascripts: *const BytesList,
    project_directory: []const u8,
    outdir: []const u8,
    package: ObjectHandle,
    warnings: *Warnings,
) {
    const bin_key = "bin";
    const bin = unsafe { Bun__PkgFiles__exprGet(existing, bin_key.ptr, bin_key.len) };
    if (bin == null) return;

    let written_raw = RawBytes{ ptr: null, len: 0 };
    if (unsafe { Bun__PkgFiles__exprAsUtf8(bin, &written_raw) }) {
        const written_s = rawSlice(written_raw);
        if (idx := findExportedIndex(sources, javascripts, project_directory, outdir, written_s)) {
            json.put(package, "bin", json.relativePath(javascripts.get(idx)));
        } else {
            const name_key = "name";
            const name_expr = unsafe { Bun__PkgFiles__exprGet(existing, name_key.ptr, name_key.len) };
            let name_s: []const u8 = "";
            if (name_expr != null) {
                let nr = RawBytes{ ptr: null, len: 0 };
                if (unsafe { Bun__PkgFiles__exprAsUtf8(name_expr, &nr) }) {
                    if (nr.len > 0) {
                        if (np := nr.ptr) name_s = withoutScope(unsafe { np[0..nr.len] });
                    }
                }
            }
            warnings.addOmittedExecutable(name_s, written_s);
        }
        return;
    }

    const executables = unsafe { Bun__PkgFiles__jsonObjectNew() };
    const prop_count = unsafe { Bun__PkgFiles__exprPropCount(bin) };
    let i: usize = 0;
    while (i < prop_count) : (i += 1) {
        let k_raw = RawBytes{ ptr: null, len: 0 };
        unsafe { Bun__PkgFiles__exprPropKeyAt(bin, i, &k_raw); }
        const val_expr = unsafe { Bun__PkgFiles__exprPropValAt(bin, i) };
        let v_raw = RawBytes{ ptr: null, len: 0 };
        if (!unsafe { Bun__PkgFiles__exprAsUtf8(val_expr, &v_raw) }) continue;
        const k_s = rawSlice(k_raw);
        const v_s = rawSlice(v_raw);
        if (idx := findExportedIndex(sources, javascripts, project_directory, outdir, v_s)) {
            json.put(executables, k_s, json.relativePath(javascripts.get(idx)));
        } else {
            warnings.addOmittedExecutable(k_s, v_s);
        }
    }
    if (unsafe { Bun__PkgFiles__jsonObjectCount(executables) } > 0) {
        json.put(package, "bin", unsafe { Bun__PkgFiles__jsonObjectToExpr(executables) });
    }
}

fn writeTypesVersions(
    json: JsonBuilder,
    subpaths: *const SubpathList,
    decls: *const BytesList,
    all_paths: *const BytesList,
    package: ObjectHandle,
) {
    const paths_obj = unsafe { Bun__PkgFiles__jsonObjectNew() };
    let i: usize = 0;
    while (i < subpaths.len) : (i += 1) {
        const subpath = subpaths.getPath(i);
        const file_idx = subpaths.getFileIndex(i);
        const decl = decls.get(file_idx);
        if (decl.len == 0) continue;
        if (subpath.len < 2 || subpath[0] != '.' || subpath[1] != '/') continue;
        const name = subpath[2..];
        const stem = if (name.len >= 3 && std.mem.eql(u8, name[name.len - 3..], ".js"))
            name[0..name.len - 3]
        else
            name;

        let found_match = false;
        if (c1 := OwnedBytes.concat2(stem, ".d.ts")) {
            if (all_paths.contains(c1.slice())) {
                found_match = std.mem.eql(u8, c1.slice(), decl);
            } else if (c2 := OwnedBytes.concat2(name, "/index.d.ts")) {
                if (all_paths.contains(c2.slice())) {
                    found_match = std.mem.eql(u8, c2.slice(), decl);
                }
            }
        }
        if (!found_match) {
            const targets = unsafe { Bun__PkgFiles__jsonArrayNew() };
            unsafe { Bun__PkgFiles__jsonArrayPush(json.arena, targets, json.relativePath(decl)); }
            json.put(paths_obj, name, unsafe { Bun__PkgFiles__jsonArrayToExpr(targets) });
        }
    }
    if (unsafe { Bun__PkgFiles__jsonObjectCount(paths_obj) } > 0) {
        const versions = unsafe { Bun__PkgFiles__jsonObjectNew() };
        json.put(versions, "*", unsafe { Bun__PkgFiles__jsonObjectToExpr(paths_obj) });
        json.put(package, "typesVersions", unsafe { Bun__PkgFiles__jsonObjectToExpr(versions) });
    }
}

pub fn writePackageJson(
    request: *const PackageRequest,
    output_files: OutputFileListHandle,
    log: LogHandle,
): OwnedBytes!PackageFilesError {
    unsafe { Bun__PkgFiles__astInitStore(); }
    const arena = OwnedArena.create();
    const json = JsonBuilder{ arena: arena.handle };
    const existing = unsafe { Bun__PkgFiles__projectParsePackageJson(request.project, arena.handle) };

    let decl_paths = BytesList{};
    let typed_paths = BytesList{};
    let all_paths = BytesList{};

    const file_count = unsafe { Bun__PkgFiles__outputFilesLen(output_files) };
    let idx: usize = 0;
    while (idx < file_count) : (idx += 1) {
        const f = unsafe { Bun__PkgFiles__outputFileAt(output_files, idx) };
        let dest_raw = RawBytes{ ptr: null, len: 0 };
        if (unsafe { Bun__PkgFiles__outputFilePosixDestPath(f, &dest_raw) }) {
            const dest = OwnedBytes{ raw: dest_raw };
            * = all_paths.pushCopy(dest.slice());
            const kind = unsafe { Bun__PkgFiles__outputFileKind(f) };
            if (kind == @intFromEnum(OutputKind.Declaration)) {
                * = decl_paths.pushCopy(dest.slice());
            } else if (kind == @intFromEnum(OutputKind.AotSource)) {
                * = typed_paths.pushCopy(dest.slice());
            }
        }
    }

    let j: usize = 0;
    while (j < request.already_in_outdir.len) : (j += 1) {
        * = all_paths.pushCopy(request.already_in_outdir.get(j));
    }
    all_paths.sortLexicographical();

    let exp_subpaths = BytesList{};
    let exp_sources = BytesList{};
    let exp_javascripts = BytesList{};
    let exp_decls = BytesList{};
    let exp_typed = BytesList{};

    idx = 0;
    while (idx < file_count) : (idx += 1) {
        const f = unsafe { Bun__PkgFiles__outputFileAt(output_files, idx) };
        if (unsafe { Bun__PkgFiles__outputFileKind(f) } != @intFromEnum(OutputKind.EntryPoint)) continue;
        if (!unsafe { Bun__PkgFiles__outputFileIsJsLike(f) }) continue;

        let js_raw = RawBytes{ ptr: null, len: 0 };
        if (!unsafe { Bun__PkgFiles__outputFilePosixDestPath(f, &js_raw) }) continue;
        const js_owned = OwnedBytes{ raw: js_raw };
        const js_s = js_owned.slice();

        let sub_raw = RawBytes{ ptr: null, len: 0 };
        const root_ptr: ([*]const u8!)? = if (request.root_directory.len == 0) null else request.root_directory.ptr;
        * = unsafe { Bun__PkgFiles__outputFileSubpath(f, root_ptr, request.root_directory.len, &sub_raw) };
        const sub_owned = OwnedBytes{ raw: sub_raw };

        if (containsAnyByte(js_s, URL_SYNTAX)) {
            unsafe { Bun__PkgFiles__urlSyntaxExit(js_s.ptr, js_s.len); }
        }
        const sub_s = sub_owned.slice();
        if (containsAnyByte(sub_s, URL_SYNTAX)) {
            unsafe { Bun__PkgFiles__urlSyntaxExit(sub_s.ptr, sub_s.len); }
        }

        let src_raw = RawBytes{ ptr: null, len: 0 };
        unsafe { Bun__PkgFiles__outputFileSrcPath(f, &src_raw); }
        const src_s = rawSlice(src_raw);

        let decl_s: []const u8 = "";
        let decl_raw = RawBytes{ ptr: null, len: 0 };
        const jp: ([*]const u8!)? = if (js_s.len == 0) null else js_s.ptr;
        if (unsafe { Bun__PkgFiles__declarationPathBeside(jp, js_s.len, &decl_raw) }) {
            const cand = OwnedBytes{ raw: decl_raw };
            if (decl_paths.contains(cand.slice())) {
                decl_s = cand.slice();
                * = exp_decls.pushCopy(decl_s);
            } else {
                * = exp_decls.pushCopy("");
            }
        } else {
            * = exp_decls.pushCopy("");
        }

        let typed_raw = RawBytes{ ptr: null, len: 0 };
        if (unsafe { Bun__PkgFiles__typedPathBeside(jp, js_s.len, &typed_raw) }) {
            const cand = OwnedBytes{ raw: typed_raw };
            if (typed_paths.contains(cand.slice())) {
                * = exp_typed.pushCopy(cand.slice());
            } else {
                * = exp_typed.pushCopy("");
            }
        } else {
            * = exp_typed.pushCopy("");
        }

        * = exp_subpaths.pushCopy(sub_s);
        * = exp_sources.pushCopy(src_s);
        * = exp_javascripts.pushCopy(js_s);
    }

    let pkg_json_path = OwnedBytes{ raw: RawBytes{ ptr: null, len: 0 } };
    if (p := OwnedBytes.concat2(request.outdir_as_written, "/package.json")) {
        pkg_json_path = move p;
    }
    let warnings = Warnings{ log: log, package_json: move pkg_json_path };

    const package = unsafe { Bun__PkgFiles__jsonObjectNew() };
    json.copyFields(existing, FIELDS_COPIED_FIRST[0..], package);

    const name_k = "name";
    if (!unsafe { Bun__PkgFiles__jsonObjectHas(package, name_k.ptr, name_k.len) }) {
        let base_raw = RawBytes{ ptr: null, len: 0 };
        const pd_ptr: ([*]const u8!)? = if (request.project_directory.len == 0) null else request.project_directory.ptr;
        unsafe { Bun__PkgFiles__basename(pd_ptr, request.project_directory.len, &base_raw); }
        const folder = rawSlice(base_raw);
        if (valid_name := validPackageName(folder)) {
            json.put(package, "name", json.str(valid_name.slice()));
        }
    }
    const ver_k = "version";
    if (!unsafe { Bun__PkgFiles__jsonObjectHas(package, ver_k.ptr, ver_k.len) }) {
        json.put(package, "version", json.str("0.0.0"));
    }

    const module_type: string = switch (request.module_format) {
        .CommonJs => "commonjs",
        .Esm => "module",
    };
    json.put(package, "type", json.str(module_type));

    const exports_obj = unsafe { Bun__PkgFiles__jsonObjectNew() };
    let subpaths = SubpathList{};
    let ei: usize = 0;
    while (ei < exp_subpaths.len) : (ei += 1) {
        const sub = if (exp_subpaths.len == 1) "." else exp_subpaths.get(ei);
        const cond_expr = buildConditionsOf(json, exp_javascripts.get(ei), exp_decls.get(ei), exp_typed.get(ei));
        json.put(exports_obj, sub, cond_expr);
        * = subpaths.push(sub, ei);
    }
    json.put(exports_obj, "./package.json", json.str("./package.json"));

    let main_idx: usize? = null;
    let si: usize = 0;
    while (si < subpaths.len) : (si += 1) {
        if (std.mem.eql(u8, subpaths.getPath(si), ".")) {
            main_idx = subpaths.getFileIndex(si);
            break;
        }
    }
    if (main_idx == null && exp_javascripts.len > 0) {
        main_idx = 0;
    }
    if (mi := main_idx) {
        const js_expr = json.relativePath(exp_javascripts.get(mi));
        json.put(package, "main", js_expr);
        if (request.module_format == .Esm) {
            json.put(package, "module", js_expr);
        }
        const decl = exp_decls.get(mi);
        if (decl.len > 0) {
            json.put(package, "types", json.relativePath(decl));
        }
    }

    writeTypesVersions(json, &subpaths, &exp_decls, &all_paths, package);
    json.put(package, "exports", unsafe { Bun__PkgFiles__jsonObjectToExpr(exports_obj) });
    unsafe { Bun__PkgFiles__compilerOptionsEmit(arena.handle, request.compiler_options, package); }
    if (existing != null) {
        writeExecutables(
            json,
            existing,
            &exp_sources,
            &exp_javascripts,
            request.project_directory,
            request.outdir,
            package,
            &warnings,
        );
    }

    const files_arr = unsafe { Bun__PkgFiles__jsonArrayNew() };
    let fi: usize = 0;
    while (fi < all_paths.len) : (fi += 1) {
        if (pat := patternFor(all_paths.get(fi))) {
            unsafe { Bun__PkgFiles__jsonArrayPush(arena.handle, files_arr, json.str(pat.slice())); }
        }
    }
    json.put(package, "files", unsafe { Bun__PkgFiles__jsonArrayToExpr(files_arr) });

    if (existing != null) {
        const se_k = "sideEffects";
        const se = unsafe { Bun__PkgFiles__exprGet(existing, se_k.ptr, se_k.len) };
        if (se != null) {
            let bval = false;
            if (unsafe { Bun__PkgFiles__exprAsBool(se, &bval) }) {
                json.put(package, "sideEffects", se);
            }
        }
    }
    json.copyFields(existing, FIELDS_COPIED_LAST[0..], package);

    let out_raw = RawBytes{ ptr: null, len: 0 };
    const pkg_expr = unsafe { Bun__PkgFiles__jsonObjectToExpr(package) };
    if (!unsafe { Bun__PkgFiles__printJson(pkg_expr, &out_raw) }) {
        return error.PrintFailed;
    }
    return OwnedBytes{ raw: out_raw };
}
