// Source: bun-v1.5.0 src/runtime/cli/compile_command/library.rs | Eco: standalone

//! Library mode configuration, entry-point discovery, and export name validation for `bun build --library`.

pub type ContextDataHandle = *!?;
pub type ArenaHandle = *!?;
pub type ExprHandle = *!?;
pub type PathBufferHandle = *!?;

pub const EXTERNAL_PACKAGE_FIELDS: [3]string = [
    "dependencies",
    "peerDependencies",
    "optionalDependencies",
];

pub const URL_SYNTAX: string = "#?%*";

@c pub struct RawBuf {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawBytesList {
    ptr: ([*]RawBytes!)?,
    len: usize,
    cap: usize,
}

@c pub struct NearestPackageJsonResult {
    found: bool,
    directory: RawBytes,
    path: RawBytes,
    contents: RawBytes,
}

pub @c {
    fn Bun__Lib__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__Lib__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Lib__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__Lib__freeRawBytesList(ptr: ([*]RawBytes!)?, len: usize, cap: usize);

    fn Bun__Lib__writeQuoted(ptr: ([*]const u8!)?, len: usize, out: *RawBuf!);
    fn Bun__Lib__exitWithoutEntryPoint(
        cmd_ptr: ([*]const u8!)?,
        cmd_len: usize,
        flag_ptr: ([*]const u8!)?,
        flag_len: usize,
        msg_ptr: ([*]const u8!)?,
        msg_len: usize,
    ): noreturn;
    fn Bun__Lib__errGeneric(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Lib__note(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Lib__exit(code: u32): noreturn;

    fn Bun__Lib__nearestPackageJson(dir_ptr: ([*]const u8!)?, dir_len: usize): NearestPackageJsonResult;
    fn Bun__Lib__withoutTrailingSep(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!);
    fn Bun__Lib__pathResolve2(
        a_ptr: ([*]const u8!)?,
        a_len: usize,
        b_ptr: ([*]const u8!)?,
        b_len: usize,
        out: *RawBytes!,
    );
    fn Bun__Lib__pathRelative(
        base_ptr: ([*]const u8!)?,
        base_len: usize,
        target_ptr: ([*]const u8!)?,
        target_len: usize,
        out: *RawBytes!,
    );
    fn Bun__Lib__pathBufferGet(): PathBufferHandle;
    fn Bun__Lib__pathBufferPut(buf: PathBufferHandle);
    fn Bun__Lib__realpath(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        buf: PathBufferHandle,
        out: *RawSlice!,
    ): bool;
    fn Bun__Lib__parentPath(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawSlice!): bool;
    fn Bun__Lib__stripPrefix(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        prefix_ptr: ([*]const u8!)?,
        prefix_len: usize,
        out: *RawSlice!,
    ): bool;
    fn Bun__Lib__basename(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawSlice!);
    fn Bun__Lib__hasParentComponent(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__Lib__toPortable(path_ptr: ([*]const u8!)?, path_len: usize, out: *RawBytes!);
    fn Bun__Lib__hasDeclarationPath(path_ptr: ([*]const u8!)?, path_len: usize): bool;
    fn Bun__Lib__fileExists(path_ptr: ([*]const u8!)?, path_len: usize): bool;

    fn Bun__Lib__arenaNew(): ArenaHandle;
    fn Bun__Lib__arenaDrop(arena: ArenaHandle);
    fn Bun__Lib__parsePackageJsonUtf8(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        contents_ptr: ([*]const u8!)?,
        contents_len: usize,
        arena: ArenaHandle,
        out_expr: *ExprHandle!,
    ): bool;
    fn Bun__Lib__findEntryPoints(
        dir_ptr: ([*]const u8!)?,
        dir_len: usize,
        package_json: ExprHandle,
        outdir_ptr: ([*]const u8!)?,
        outdir_len: usize,
        out_list: *RawBytesList!,
    );
    fn Bun__Lib__collectPropertyNames(
        package_json: ExprHandle,
        field_ptr: ([*]const u8!)?,
        field_len: usize,
        out_list: *RawBytesList!,
    );

    fn Bun__Lib__ctxWorkingDir(ctx: ContextDataHandle, out: *RawSlice!);
    fn Bun__Lib__ctxOutdir(ctx: ContextDataHandle, out: *RawSlice!);
    fn Bun__Lib__ctxSetOutdir(ctx: ContextDataHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Lib__ctxExpandEntryPointGlobs(ctx: ContextDataHandle);
    fn Bun__Lib__ctxEntryPointCount(ctx: ContextDataHandle): usize;
    fn Bun__Lib__ctxEntryPointAt(ctx: ContextDataHandle, index: usize, out: *RawSlice!);
    fn Bun__Lib__ctxSetEntryPoints(ctx: ContextDataHandle, list: *const RawBytesList!);
    fn Bun__Lib__ctxExtendExternal(ctx: ContextDataHandle, list: *const RawBytesList!);
    fn Bun__Lib__ctxEntryNaming(ctx: ContextDataHandle, out: *RawSlice!);
    fn Bun__Lib__loadScriptAsCode(ctx: ContextDataHandle);
}

fn sliceFromRaw(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

fn containsByte(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return true;
    }
    return false;
}

fn containsSubslice(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let matched = true;
        let j: usize = 0;
        while (j < needle.len) : (j += 1) {
            if (haystack[i + j] != needle[j]) {
                matched = false;
                break;
            }
        }
        if (matched) return true;
    }
    return false;
}

fn containsAnyByte(haystack: []const u8, needles: []const u8): bool {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (containsByte(needles, haystack[i])) return true;
    }
    return false;
}

/// Owned growable byte buffer with RAII release.
pub struct ByteBuffer {
    raw: RawBuf = RawBuf{ ptr: null, len: 0, cap: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        const needed = _.raw.len + bytes.len;
        if (needed > _.raw.cap) {
            let new_cap: usize = if (_.raw.cap == 0) 128 else _.raw.cap * 2;
            while (new_cap < needed) {
                new_cap = new_cap * 2;
            }
            const next_ptr = if (_.raw.ptr == null)
                unsafe { Bun__Lib__allocBytes(new_cap) }
            else
                unsafe { Bun__Lib__reallocBytes(_.raw.ptr, _.raw.cap, new_cap) };
            if (next_ptr == null) return;
            _.raw.ptr = next_ptr;
            _.raw.cap = new_cap;
        }
        if (p := _.raw.ptr) {
            unsafe { @memcpy(p[_.raw.len..needed], bytes); }
            _.raw.len = needed;
        }
    }

    fn appendQuoted(*_, bytes: []const u8) {
        unsafe { Bun__Lib__writeQuoted(ptrOrNull(bytes), bytes.len, &_.raw); }
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__Lib__freeBytes(p, c); }
        }
    }
}

/// Owned byte slice with deterministic RAII release.
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,

    static fn fromRaw(raw: RawBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len };
    }

    static fn cloneSlice(bytes: []const u8): OwnedBytes {
        if (bytes.len == 0) return OwnedBytes{};
        const next_ptr = unsafe { Bun__Lib__allocBytes(bytes.len) };
        if (p := next_ptr) {
            unsafe { @memcpy(p[0..bytes.len], bytes); }
            return OwnedBytes{ ptr: p, len: bytes.len };
        }
        return OwnedBytes{};
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn take(*_): OwnedBytes {
        const res = OwnedBytes{ ptr: _.ptr, len: _.len };
        _.ptr = null;
        _.len = 0;
        return res;
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Lib__freeBytes(p, n); }
        }
    }
}

/// Owned list of owned byte slices with deterministic RAII release.
pub struct OwnedBytesList {
    raw: RawBytesList = RawBytesList{ ptr: null, len: 0, cap: 0 },

    fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__Lib__freeRawBytesList(p, n, c); }
        }
    }
}

struct PathBufferGuard {
    handle: PathBufferHandle = null,

    static fn acquire(): PathBufferGuard {
        return PathBufferGuard{ handle: unsafe { Bun__Lib__pathBufferGet() } };
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__Lib__pathBufferPut(h); }
        }
    }
}

struct ArenaGuard {
    handle: ArenaHandle = null,

    static fn create(): ArenaGuard {
        return ArenaGuard{ handle: unsafe { Bun__Lib__arenaNew() } };
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__Lib__arenaDrop(h); }
        }
    }
}

pub enum LibraryErrorKind: u8 {
    OutdirHoldsProject = 0,
    EntryPointInsideOutdir = 1,
    BackslashInEntryPoint = 2,
    UrlSyntaxInExport = 3,
    UnparsablePackageJson = 4,
    NoEntryPoint = 5,
}

pub struct LibraryError {
    kind: LibraryErrorKind = .NoEntryPoint,
    detail: OwnedBytes = OwnedBytes{},

    fn writeMessage(out: *ByteBuffer) {
        const val = _.detail.slice();
        switch (_.kind) {
            .OutdirHoldsProject => {
                out.appendSlice("--library writes a package.json into --outdir, so --outdir can't be the project folder (");
                out.appendSlice(val);
                out.appendSlice("). Use a folder inside it, such as --outdir=dist");
            },
            .EntryPointInsideOutdir => {
                out.appendSlice("the entry point ");
                out.appendSlice(val);
                out.appendSlice(" is inside --outdir, where it would be overwritten. Choose another --outdir");
            },
            .BackslashInEntryPoint => {
                out.appendSlice("the entry point ");
                out.appendSlice(val);
                out.appendSlice(" has a backslash in its name, which is a separator in package.json");
            },
            .UrlSyntaxInExport => {
                out.appendSlice("could not add ");
                out.appendQuoted(val);
                out.appendSlice(" to \"exports\" in package.json: #, ?, % and * have a special meaning there");
            },
            .UnparsablePackageJson => {
                out.appendSlice(val);
                out.appendSlice(" could not be parsed");
            },
            .NoEntryPoint => {
                out.appendSlice("No entry point. There is no \"exports\", \"module\" or \"main\" in package.json that is a source file, and no index.ts, index.tsx, index.mts or index.js in ");
                out.appendSlice(val);
                out.appendSlice(" or in its src folder");
            },
        }
    }

    fn exit(): noreturn {
        let message = ByteBuffer{};
        _.writeMessage(&message);
        const msg_slice = message.slice();
        if (_.kind == .NoEntryPoint) {
            const cmd = "bun build";
            const flag = " --library";
            unsafe {
                Bun__Lib__exitWithoutEntryPoint(
                    cmd.ptr,
                    cmd.len,
                    flag.ptr,
                    flag.len,
                    ptrOrNull(msg_slice),
                    msg_slice.len,
                );
            }
        }
        unsafe { Bun__Lib__errGeneric(ptrOrNull(msg_slice), msg_slice.len); }
        if (_.kind == .UrlSyntaxInExport) {
            const note_msg = "Rename the entry point or its folder";
            unsafe { Bun__Lib__note(note_msg.ptr, note_msg.len); }
        }
        unsafe { Bun__Lib__exit(1); }
    }
}

struct PackageJsonFile {
    path: OwnedBytes = OwnedBytes{},
    contents: OwnedBytes = OwnedBytes{},
}

struct ParsePackageJsonOutcome {
    ok: bool = true,
    expr: ExprHandle = null,
    err_val: LibraryError = LibraryError{},
}

struct Project {
    directory: OwnedBytes = OwnedBytes{},
    has_package_json: bool = false,
    package_json: PackageJsonFile = PackageJsonFile{},

    static fn find(working_directory: []const u8): Project {
        const res = unsafe {
            Bun__Lib__nearestPackageJson(ptrOrNull(working_directory), working_directory.len)
        };
        if (res.found) {
            return Project{
                directory: OwnedBytes.fromRaw(res.directory),
                has_package_json: true,
                package_json: PackageJsonFile{
                    path: OwnedBytes.fromRaw(res.path),
                    contents: OwnedBytes.fromRaw(res.contents),
                },
            };
        }
        let dir_raw = RawBytes{ ptr: null, len: 0 };
        unsafe {
            Bun__Lib__withoutTrailingSep(
                ptrOrNull(working_directory),
                working_directory.len,
                &dir_raw,
            );
        }
        return Project{
            directory: OwnedBytes.fromRaw(dir_raw),
            has_package_json: false,
            package_json: PackageJsonFile{},
        };
    }

    /// The result refers to `_` and to `arena`.
    fn parsePackageJson(arena: ArenaHandle): ParsePackageJsonOutcome {
        if (!_.has_package_json) {
            return ParsePackageJsonOutcome{ ok: true, expr: null };
        }
        const path_s = _.package_json.path.slice();
        const contents_s = _.package_json.contents.slice();
        let root: ExprHandle = null;
        const parsed = unsafe {
            Bun__Lib__parsePackageJsonUtf8(
                ptrOrNull(path_s),
                path_s.len,
                ptrOrNull(contents_s),
                contents_s.len,
                arena,
                &root,
            )
        };
        if (parsed) {
            return ParsePackageJsonOutcome{ ok: true, expr: root };
        }
        return ParsePackageJsonOutcome{
            ok: false,
            expr: null,
            err_val: LibraryError{
                kind: .UnparsablePackageJson,
                detail: OwnedBytes.cloneSlice(path_s),
            },
        };
    }
}

fn absolutePath(working_directory: []const u8, path: []const u8): OwnedBytes {
    let out = RawBytes{ ptr: null, len: 0 };
    unsafe {
        Bun__Lib__pathResolve2(
            ptrOrNull(working_directory),
            working_directory.len,
            ptrOrNull(path),
            path.len,
            &out,
        );
    }
    return OwnedBytes.fromRaw(out);
}

/// `path` with its links followed, as far as it exists.
fn realPath(path: []const u8): OwnedBytes {
    const buf = PathBufferGuard.acquire();
    let existing = path;
    let parent_raw = RawSlice{ ptr: null, len: 0 };
    while (true) {
        let real_raw = RawSlice{ ptr: null, len: 0 };
        const ok = unsafe {
            Bun__Lib__realpath(ptrOrNull(existing), existing.len, buf.handle, &real_raw)
        };
        if (ok) {
            let below_raw = RawSlice{ ptr: null, len: 0 };
            const has_below = unsafe {
                Bun__Lib__stripPrefix(
                    ptrOrNull(path),
                    path.len,
                    ptrOrNull(existing),
                    existing.len,
                    &below_raw,
                )
            };
            const below = if (has_below) sliceFromRaw(below_raw) else "";
            return absolutePath(sliceFromRaw(real_raw), below);
        }
        parent_raw = RawSlice{ ptr: null, len: 0 };
        const has_parent = unsafe {
            Bun__Lib__parentPath(ptrOrNull(existing), existing.len, &parent_raw)
        };
        if (!has_parent) break;
        existing = sliceFromRaw(parent_raw);
    }
    return OwnedBytes.cloneSlice(path);
}

struct OutdirFindOutcome {
    ok: bool = true,
    outdir: Outdir = Outdir{},
    err_val: LibraryError = LibraryError{},
}

struct Outdir {
    real_path: OwnedBytes = OwnedBytes{},

    static fn find(
        working_directory: []const u8,
        written: []const u8,
        project_dir: []const u8,
    ): OutdirFindOutcome {
        let path = absolutePath(working_directory, written);
        const outdir = Outdir{ real_path: realPath(path.slice()) };
        if (outdir.isOnTheWayTo(project_dir)) {
            return OutdirFindOutcome{
                ok: false,
                err_val: LibraryError{
                    kind: .OutdirHoldsProject,
                    detail: path.take(),
                },
            };
        }
        return OutdirFindOutcome{
            ok: true,
            outdir: outdir,
        };
    }

    /// Whether `path` ends in this folder or leaves it again by a link.
    fn isOnTheWayTo(path: []const u8): bool {
        const self_real = _.real_path.slice();
        let current = path;
        let parent_raw = RawSlice{ ptr: null, len: 0 };
        while (true) {
            const cur_real = realPath(current);
            const cur_s = cur_real.slice();
            let stripped = RawSlice{ ptr: null, len: 0 };
            const matched = unsafe {
                Bun__Lib__stripPrefix(
                    ptrOrNull(cur_s),
                    cur_s.len,
                    ptrOrNull(self_real),
                    self_real.len,
                    &stripped,
                )
            };
            if (matched) return true;
            parent_raw = RawSlice{ ptr: null, len: 0 };
            const has_parent = unsafe {
                Bun__Lib__parentPath(ptrOrNull(current), current.len, &parent_raw)
            };
            if (!has_parent) break;
            current = sliceFromRaw(parent_raw);
        }
        return false;
    }
}

struct BytesListOutcome {
    ok: bool = true,
    items: OwnedBytesList = OwnedBytesList{},
    err_val: LibraryError = LibraryError{},
}

fn findDefaultEntryPoints(working_directory: []const u8, outdir_s: []const u8): BytesListOutcome {
    let project = Project.find(working_directory);
    let outdir_res = Outdir.find(working_directory, outdir_s, project.directory.slice());
    if (!outdir_res.ok) {
        return BytesListOutcome{
            ok: false,
            err_val: LibraryError{
                kind: outdir_res.err_val.kind,
                detail: outdir_res.err_val.detail.take(),
            },
        };
    }
    const arena = ArenaGuard.create();
    let pkg_res = project.parsePackageJson(arena.handle);
    if (!pkg_res.ok) {
        return BytesListOutcome{
            ok: false,
            err_val: LibraryError{
                kind: pkg_res.err_val.kind,
                detail: pkg_res.err_val.detail.take(),
            },
        };
    }
    let found = OwnedBytesList{};
    const dir_s = project.directory.slice();
    const out_real = outdir_res.outdir.real_path.slice();
    unsafe {
        Bun__Lib__findEntryPoints(
            ptrOrNull(dir_s),
            dir_s.len,
            pkg_res.expr,
            ptrOrNull(out_real),
            out_real.len,
            &found.raw,
        );
    }
    if (found.isEmpty()) {
        return BytesListOutcome{
            ok: false,
            err_val: LibraryError{
                kind: .NoEntryPoint,
                detail: project.directory.take(),
            },
        };
    }
    return BytesListOutcome{ ok: true, items: move found };
}

fn findExternalPackages(
    working_directory: []const u8,
    outdir_s: []const u8,
    ctx: ContextDataHandle,
): BytesListOutcome {
    let project = Project.find(working_directory);
    let outdir_res = Outdir.find(working_directory, outdir_s, project.directory.slice());
    if (!outdir_res.ok) {
        return BytesListOutcome{
            ok: false,
            err_val: LibraryError{
                kind: outdir_res.err_val.kind,
                detail: outdir_res.err_val.detail.take(),
            },
        };
    }
    const count = unsafe { Bun__Lib__ctxEntryPointCount(ctx) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let ep_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Lib__ctxEntryPointAt(ctx, i, &ep_raw); }
        const ep = sliceFromRaw(ep_raw);
        const abs_ep = absolutePath(working_directory, ep);
        if (outdir_res.outdir.isOnTheWayTo(abs_ep.slice())) {
            return BytesListOutcome{
                ok: false,
                err_val: LibraryError{
                    kind: .EntryPointInsideOutdir,
                    detail: OwnedBytes.cloneSlice(ep),
                },
            };
        }
    }
    i = 0;
    while (i < count) : (i += 1) {
        let ep_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Lib__ctxEntryPointAt(ctx, i, &ep_raw); }
        const ep = sliceFromRaw(ep_raw);
        let base_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Lib__basename(ptrOrNull(ep), ep.len, &base_raw); }
        if (containsByte(sliceFromRaw(base_raw), '\\')) {
            return BytesListOutcome{
                ok: false,
                err_val: LibraryError{
                    kind: .BackslashInEntryPoint,
                    detail: OwnedBytes.cloneSlice(ep),
                },
            };
        }
    }
    const arena = ArenaGuard.create();
    let pkg_res = project.parsePackageJson(arena.handle);
    if (!pkg_res.ok) {
        return BytesListOutcome{
            ok: false,
            err_val: LibraryError{
                kind: pkg_res.err_val.kind,
                detail: pkg_res.err_val.detail.take(),
            },
        };
    }
    let packages = OwnedBytesList{};
    if (pkg_res.expr != null) {
        for (field of EXTERNAL_PACKAGE_FIELDS) {
            unsafe {
                Bun__Lib__collectPropertyNames(
                    pkg_res.expr,
                    ptrOrNull(field),
                    field.len,
                    &packages.raw,
                );
            }
        }
    }
    return BytesListOutcome{ ok: true, items: move packages };
}

pub fn configureLibrary(ctx: ContextDataHandle) {
    let wd_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__Lib__ctxWorkingDir(ctx, &wd_raw); }
    const working_directory = sliceFromRaw(wd_raw);

    let outdir_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__Lib__ctxOutdir(ctx, &outdir_raw); }
    const initial_outdir = sliceFromRaw(outdir_raw);

    // After a link, `..` leads to another folder for the system than for the checks.
    if (unsafe { Bun__Lib__hasParentComponent(ptrOrNull(initial_outdir), initial_outdir.len) }) {
        const abs_out = absolutePath(working_directory, initial_outdir);
        const abs_s = abs_out.slice();
        let rel_raw = RawBytes{ ptr: null, len: 0 };
        unsafe {
            Bun__Lib__pathRelative(
                ptrOrNull(working_directory),
                working_directory.len,
                ptrOrNull(abs_s),
                abs_s.len,
                &rel_raw,
            );
        }
        const rel_out = OwnedBytes.fromRaw(rel_raw);
        const rel_s = rel_out.slice();
        const final_out: []const u8 = if (rel_s.len == 0) "." else rel_s;
        unsafe { Bun__Lib__ctxSetOutdir(ctx, ptrOrNull(final_out), final_out.len); }
    }

    unsafe { Bun__Lib__ctxExpandEntryPointGlobs(ctx); }

    let cur_outdir_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__Lib__ctxOutdir(ctx, &cur_outdir_raw); }
    const cur_outdir = sliceFromRaw(cur_outdir_raw);

    if (unsafe { Bun__Lib__ctxEntryPointCount(ctx) } == 0) {
        const found = findDefaultEntryPoints(working_directory, cur_outdir);
        if (!found.ok) {
            found.err_val.exit();
        }
        unsafe { Bun__Lib__ctxSetEntryPoints(ctx, &found.items.raw); }
    }

    const packages = findExternalPackages(working_directory, cur_outdir, ctx);
    if (!packages.ok) {
        packages.err_val.exit();
    }
    unsafe { Bun__Lib__ctxExtendExternal(ctx, &packages.items.raw); }
    unsafe { Bun__Lib__loadScriptAsCode(ctx); }
}

/// `write_package_json` knows all names, but the JavaScript is in `outdir` by then.
pub fn checkNamesOfEntryPoints(ctx: ContextDataHandle, root_directory: []const u8) {
    let wd_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__Lib__ctxWorkingDir(ctx, &wd_raw); }
    const working_directory = sliceFromRaw(wd_raw);

    let naming_raw = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__Lib__ctxEntryNaming(ctx, &naming_raw); }
    const entry_naming = sliceFromRaw(naming_raw);
    const has_dir_token = containsSubslice(entry_naming, "[dir]");
    const has_name_token = containsSubslice(entry_naming, "[name]");

    const count = unsafe { Bun__Lib__ctxEntryPointCount(ctx) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let ep_raw = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Lib__ctxEntryPointAt(ctx, i, &ep_raw); }
        const abs_ep = absolutePath(working_directory, sliceFromRaw(ep_raw));
        const source = realPath(abs_ep.slice());
        const source_s = source.slice();

        let path_raw = RawSlice{ ptr: null, len: 0 };
        const stripped = unsafe {
            Bun__Lib__stripPrefix(
                ptrOrNull(source_s),
                source_s.len,
                ptrOrNull(root_directory),
                root_directory.len,
                &path_raw,
            )
        };
        const path = if (stripped) sliceFromRaw(path_raw) else "";
        if (containsAnyByte(path, URL_SYNTAX)
            && has_dir_token
            && has_name_token
            && unsafe { Bun__Lib__hasDeclarationPath(ptrOrNull(path), path.len) }
            && unsafe { Bun__Lib__fileExists(ptrOrNull(source_s), source_s.len) })
        {
            let portable_raw = RawBytes{ ptr: null, len: 0 };
            unsafe { Bun__Lib__toPortable(ptrOrNull(path), path.len, &portable_raw); }
            const err_val = LibraryError{
                kind: .UrlSyntaxInExport,
                detail: OwnedBytes.fromRaw(portable_raw),
            };
            err_val.exit();
        }
    }
}
