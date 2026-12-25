// Source: bun-v1.5.0 src/runtime/cli/compile_command/configuration.rs | Eco: standalone

//! Configuration of `bun compile` / `bun build --compile` transpiler, entry points, and output locations.

import builtin from "builtin";

pub type ContextHandle = *!?;
pub type TranspilerHandle = *!?;
pub type ArenaHandle = *!?;
pub type EventLoopHandle = *!?;
pub type CompileProductHandle = *!?;
pub type CompileRequestHandle = *!?;
pub type EntryPointErrorHandle = *!?;
pub type LogHandle = *!?;
pub type RawFd = i32;

pub const DEFAULT_LIBRARY_OUTDIR: string = "dist";

pub const FLAG_DISABLE_DEFAULT_ENV_FILES: u32 = 1 << 0;
pub const FLAG_DISABLE_AUTOLOAD_BUNFIG: u32 = 1 << 1;
pub const FLAG_DISABLE_AUTOLOAD_TSCONFIG: u32 = 1 << 2;
pub const FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON: u32 = 1 << 3;

pub err ConfigError {
    TranspilerInitFailed,
    ConfigureDefinesFailed,
    Unknown,
}

/// Who chooses the name of the output file.
pub enum NamedBy: u8 {
    User = 0,
    Build = 1,

    /// `outfile`: `--outfile` as it was written.
    static fn of(outfile: []const u8): NamedBy {
        const compiled = rawToSlice(unsafe { Bun__CompileCfg__compileOutfile(slicePtr(outfile), outfile.len) });
        if (bytesEq(compiled, outfile)) return NamedBy.User;
        return NamedBy.Build;
    }
}

pub enum NamedEntryPointKind: u8 {
    AsWritten = 0,
    Library = 1,
    SourceFile = 2,
    Executable = 3,
    Err = 4,
}

pub enum CompiledOutput: u8 {
    WithRuntime = 0,
    ProgramFile = 1,
}

pub enum SourceMapOption: u8 {
    None = 0,
    Inline = 1,
    Linked = 2,
    External = 3,
}

pub enum ReactCompilerMode: u8 {
    Disabled = 0,
    Client = 1,
    Ssr = 2,
}

pub enum OutputFormat: u8 {
    Esm = 0,
    Cjs = 1,
    Iife = 2,
    InternalBakeDev = 3,
}

pub enum MacroOptionsKind: u8 {
    Unspecified = 0,
    Disable = 1,
    Map = 2,
}

pub enum RequestOrigin: u8 {
    Compile = 0,
    Build = 1,
    Run = 2,
    Test = 3,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
}

@c pub struct FoundEntryPointRaw {
    ok: bool,
    path: RawBytes,
    executable_name: RawBytes,
    err_handle: EntryPointErrorHandle,
}

@c pub struct NamedEntryPointRaw {
    kind: u8,
    path: RawBytes,
    executable_name: RawBytes,
    exec_names_joined: RawBytes,
    err_handle: EntryPointErrorHandle,
}

@c pub struct SysOpenDirResult {
    ok: bool,
    fd: RawFd,
    err_name: RawSlice,
}

@c pub struct ExecutableRequestFlags {
    flags: u32,
    embeds_source_maps: bool,
    root_dir: RawFd,
    origin: u8,
}

pub @c {
    fn Bun__CompileCfg__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__CompileCfg__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__CompileCfg__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__CompileCfg__compileOutfile(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__CompileCfg__nameOfProgramFile(p_ptr: ([*]const u8!)?, p_len: usize, out: *RawBytes!): bool;
    fn Bun__CompileCfg__topLevelDir(): RawSlice;
    fn Bun__CompileCfg__cliArena(): ArenaHandle;

    fn Bun__CompileCfg__ctxWorkingDir(ctx: ContextHandle): RawSlice;
    fn Bun__CompileCfg__ctxEntryPointCount(ctx: ContextHandle): usize;
    fn Bun__CompileCfg__ctxEntryPointAt(ctx: ContextHandle, idx: usize): RawSlice;
    fn Bun__CompileCfg__ctxSetSingleEntryPoint(ctx: ContextHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__ctxSetFirstEntryPoint(ctx: ContextHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__ctxOutfile(ctx: ContextHandle): RawSlice;
    fn Bun__CompileCfg__ctxSetOutfile(ctx: ContextHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__ctxEnsureEmptyTsxLoader(ctx: ContextHandle);
    fn Bun__CompileCfg__ctxAddTargetDefines(ctx: ContextHandle);
    fn Bun__CompileCfg__ctxSyncAotDefines(ctx: ContextHandle);
    fn Bun__CompileCfg__ctxAotRunsTests(ctx: ContextHandle): bool;
    fn Bun__CompileCfg__ctxAotRunsInPlace(ctx: ContextHandle): bool;
    fn Bun__CompileCfg__ctxAotOutput(ctx: ContextHandle): u8;
    fn Bun__CompileCfg__ctxCheckMissingTsconfigOverride(ctx: ContextHandle): bool;
    fn Bun__CompileCfg__ctxHasPreload(ctx: ContextHandle, p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__CompileCfg__ctxTransformOnly(ctx: ContextHandle): bool;
    fn Bun__CompileCfg__ctxOutdir(ctx: ContextHandle): RawSlice;
    fn Bun__CompileCfg__ctxRootDir(ctx: ContextHandle): RawSlice;
    fn Bun__CompileCfg__ctxCompileTargetBasePublicPath(ctx: ContextHandle): RawSlice;
    fn Bun__CompileCfg__ctxBuildPreservesSymlinks(ctx: ContextHandle): bool;
    fn Bun__CompileCfg__ctxPreserveSymlinksFlag(ctx: ContextHandle): i8; // -1 none, 0 false, 1 true
    fn Bun__CompileCfg__ctxMacroOptionsKind(ctx: ContextHandle): u8;
    fn Bun__CompileCfg__ctxApplyMacroMap(ctx: ContextHandle, transpiler: TranspilerHandle);
    fn Bun__CompileCfg__ctxAutoloadFlags(ctx: ContextHandle): u32;
    fn Bun__CompileCfg__ctxLog(ctx: ContextHandle): LogHandle;

    fn Bun__CompileCfg__findDefaultEntryPoint(wd_ptr: ([*]const u8!)?, wd_len: usize, out: *FoundEntryPointRaw!);
    fn Bun__CompileCfg__findNamedEntryPoint(wd_ptr: ([*]const u8!)?, wd_len: usize, name_ptr: ([*]const u8!)?, name_len: usize, out: *NamedEntryPointRaw!);
    fn Bun__CompileCfg__isScriptWithoutExtension(wd_ptr: ([*]const u8!)?, wd_len: usize, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__CompileCfg__findPackageName(p_ptr: ([*]const u8!)?, p_len: usize, out: *RawBytes!): bool;
    fn Bun__CompileCfg__entryPointErrorMessage(err_h: EntryPointErrorHandle, out: *RawBytes!);
    fn Bun__CompileCfg__entryPointErrorDrop(err_h: EntryPointErrorHandle);

    fn Bun__CompileCfg__noteLibraryNoBin(pkg_ptr: ([*]const u8!)?, pkg_len: usize);
    fn Bun__CompileCfg__noteLibraryWithBins(pkg_ptr: ([*]const u8!)?, pkg_len: usize, bins_ptr: ([*]const u8!)?, bins_len: usize);
    fn Bun__CompileCfg__writeNoteRowAndFlush(line_ptr: ([*]const u8!)?, line_len: usize);
    fn Bun__CompileCfg__exitWithoutEntryPoint(cmd_ptr: ([*]const u8!)?, cmd_len: usize, flags_ptr: ([*]const u8!)?, flags_len: usize, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__CompileCfg__prettyErrorAndExit(msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__CompileCfg__outputDirErrorAndExit(path_ptr: ([*]const u8!)?, path_len: usize, err_ptr: ([*]const u8!)?, err_len: usize);

    fn Bun__CompileCfg__pathRelative(from_ptr: ([*]const u8!)?, from_len: usize, to_ptr: ([*]const u8!)?, to_len: usize, out: *RawBytes!): bool;
    fn Bun__CompileCfg__pathBasename(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__CompileCfg__pathDirname(p_ptr: ([*]const u8!)?, p_len: usize, out: *RawSlice!): bool;
    fn Bun__CompileCfg__pathExtension(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__CompileCfg__pathWithoutTrailingSep(p_ptr: ([*]const u8!)?, p_len: usize): RawSlice;
    fn Bun__CompileCfg__pathIsAbsolute(p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__CompileCfg__quoteString(p_ptr: ([*]const u8!)?, p_len: usize, out: *RawBytes!): bool;

    fn Bun__CompileCfg__transpilerInitInArena(arena: ArenaHandle, ctx: ContextHandle, out: *TranspilerHandle!): bool;
    fn Bun__CompileCfg__transpilerDisableTsconfig(t: TranspilerHandle);
    fn Bun__CompileCfg__asanRegisterTranspiler(t: TranspilerHandle);
    fn Bun__CompileCfg__transpilerEntryPointCount(t: TranspilerHandle): usize;
    fn Bun__CompileCfg__transpilerEntryPointAt(t: TranspilerHandle, idx: usize): RawSlice;
    fn Bun__CompileCfg__transpilerResolveAndSetEntry(t: TranspilerHandle, idx: usize, dir_ptr: ([*]const u8!)?, dir_len: usize, entry_ptr: ([*]const u8!)?, entry_len: usize);
    fn Bun__CompileCfg__transpilerExpandEntryPatterns(t: TranspilerHandle, dir_ptr: ([*]const u8!)?, dir_len: usize);
    fn Bun__CompileCfg__transpilerAddAddonsAmongAssets(t: TranspilerHandle, ctx: ContextHandle, dir_ptr: ([*]const u8!)?, dir_len: usize);
    fn Bun__CompileCfg__transpilerApplyBundlerOptions(t: TranspilerHandle, ctx: ContextHandle);
    fn Bun__CompileCfg__transpilerSourceMap(t: TranspilerHandle): u8;
    fn Bun__CompileCfg__transpilerSetSourceMap(t: TranspilerHandle, opt: u8);
    fn Bun__CompileCfg__transpilerSetPublicPath(t: TranspilerHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__transpilerSetCompileEntryPointName(t: TranspilerHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__transpilerSetRootDir(t: TranspilerHandle, p_ptr: ([*]const u8!)?, p_len: usize);
    fn Bun__CompileCfg__transpilerFinishBase(t: TranspilerHandle, ctx: ContextHandle): bool;
    fn Bun__CompileCfg__transpilerSetPreserveSymlinks(t: TranspilerHandle, preserve: bool);
    fn Bun__CompileCfg__transpilerSyncResolverAndEnv(t: TranspilerHandle);
    fn Bun__CompileCfg__transpilerEnvPreserveSymlinks(t: TranspilerHandle): i8; // -1 unset, 0 false, 1 true
    fn Bun__CompileCfg__transpilerSetResolverPreserveSymlinks(t: TranspilerHandle, preserve: bool);
    fn Bun__CompileCfg__transpilerBuildsForProduction(t: TranspilerHandle): bool;
    fn Bun__CompileCfg__transpilerDisableJsxDev(t: TranspilerHandle);
    fn Bun__CompileCfg__transpilerSetNoMacros(t: TranspilerHandle, no_macros: bool);

    fn Bun__CompileCfg__sysCwdFd(): RawFd;
    fn Bun__CompileCfg__sysOpenDirAt(base_fd: RawFd, p_ptr: ([*]const u8!)?, p_len: usize, out: *SysOpenDirResult!);
    fn Bun__CompileCfg__sysMakeOpenPath(base_fd: RawFd, p_ptr: ([*]const u8!)?, p_len: usize, out: *SysOpenDirResult!);
    fn Bun__CompileCfg__sysGetFdPath(fd: RawFd, out: *RawBytes!, out_err: *RawSlice!): bool;
    fn Bun__CompileCfg__sysDirectoryExistsAt(fd: RawFd, p_ptr: ([*]const u8!)?, p_len: usize): bool;
    fn Bun__CompileCfg__sysCloseFd(fd: RawFd);

    fn Bun__CompileCfg__buildCompileRequest(
        ctx: ContextHandle,
        transpiler: TranspilerHandle,
        arena: ArenaHandle,
        event_loop: EventLoopHandle,
        product: CompileProductHandle,
        params: ExecutableRequestFlags,
    ): CompileRequestHandle;
}

fn rawToSlice(s: RawSlice): []const u8 {
    if (s.len == 0) return "";
    if (p := s.ptr) return unsafe { p[0..s.len] };
    return "";
}

fn slicePtr(s: []const u8): ([*]const u8!)? {
    if (s.len == 0) return null;
    return s.ptr;
}

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn endsWithBytes(hay: []const u8, suffix: []const u8): bool {
    if (suffix.len > hay.len) return false;
    return bytesEq(hay[hay.len - suffix.len..], suffix);
}

fn containsByte(hay: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < hay.len) : (i += 1) {
        if (hay[i] == needle) return true;
    }
    return false;
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn fromRaw(raw: RawBytes): ByteBuf {
        return ByteBuf{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    static fn copyFrom(bytes: []const u8): ByteBuf {
        let buf = ByteBuf{};
        buf.append(bytes);
        return buf;
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn reserve(*_, additional: usize): bool {
        const needed = _.len + additional;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 32 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (_.ptr == null)
            unsafe { Bun__CompileCfg__allocBytes(new_cap) }
        else
            unsafe { Bun__CompileCfg__reallocBytes(_.ptr, _.cap, new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn append(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.reserve(bytes.len)) return;
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len.._.len + bytes.len], bytes); }
            _.len += bytes.len;
        }
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe { Bun__CompileCfg__freeBytes(_.ptr, _.cap); }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

/// RAII guard for an owned `EntryPointErrorHandle`.
pub struct EntryPointErrorGuard {
    handle: EntryPointErrorHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__CompileCfg__entryPointErrorDrop(_.handle); }
        }
        _.handle = null;
    }
}

/// RAII guard for an opened directory descriptor.
pub struct DirGuard {
    fd: RawFd = -1,
    owns_fd: bool = false,

    ~init() {
        if (_.owns_fd && _.fd >= 0) {
            unsafe { Bun__CompileCfg__sysCloseFd(_.fd); }
        }
        _.fd = -1;
        _.owns_fd = false;
    }
}

pub struct Configuration {
    transpiler: TranspilerHandle = null,
    arena: ArenaHandle = null,
    outfile: ByteBuf = ByteBuf{},
    was_renamed_from_index: bool = false,
}

pub struct OutputLocation {
    root_dir: DirGuard = DirGuard{},
    outfile: ByteBuf = ByteBuf{},
}

struct ExecutableName {
    outfile: ByteBuf = ByteBuf{},
    was_renamed_from_index: bool = false,
}

fn exitWithEntryPointError(err_handle: EntryPointErrorHandle) {
    const guard = EntryPointErrorGuard{ handle: err_handle };
    let msg_raw = RawBytes{};
    unsafe { Bun__CompileCfg__entryPointErrorMessage(guard.handle, &msg_raw); }
    const msg = ByteBuf.fromRaw(msg_raw);
    exitWithoutEntryPoint("bun compile", "", msg.slice());
}

pub fn exitWithoutEntryPoint(command: []const u8, flags: []const u8, message: []const u8) {
    unsafe {
        Bun__CompileCfg__exitWithoutEntryPoint(
            slicePtr(command), command.len,
            slicePtr(flags), flags.len,
            slicePtr(message), message.len,
        );
    }
}

pub fn useDefaultEntryPoint(ctx: ContextHandle) {
    if (unsafe { Bun__CompileCfg__ctxEntryPointCount(ctx) } > 0) return;
    const wd = rawToSlice(unsafe { Bun__CompileCfg__ctxWorkingDir(ctx) });
    let found = FoundEntryPointRaw{
        ok: false,
        path: RawBytes{},
        executable_name: RawBytes{},
        err_handle: null,
    };
    unsafe { Bun__CompileCfg__findDefaultEntryPoint(slicePtr(wd), wd.len, &found); }
    const found_path = ByteBuf.fromRaw(found.path);
    const found_exec = ByteBuf.fromRaw(found.executable_name);
    if (found.ok) {
        unsafe { Bun__CompileCfg__ctxSetSingleEntryPoint(ctx, slicePtr(found_path.slice()), found_path.len); }
        const cur_out = rawToSlice(unsafe { Bun__CompileCfg__ctxOutfile(ctx) });
        if (cur_out.len == 0) {
            unsafe { Bun__CompileCfg__ctxSetOutfile(ctx, slicePtr(found_exec.slice()), found_exec.len); }
        }
    } else {
        exitWithEntryPointError(found.err_handle);
    }
}

/// `bun compile rollup` compiles the file that `bun run rollup` runs.
pub fn useInstalledExecutable(ctx: ContextHandle) {
    if (unsafe { Bun__CompileCfg__ctxEntryPointCount(ctx) } == 0) return;
    const written = rawToSlice(unsafe { Bun__CompileCfg__ctxEntryPointAt(ctx, 0) });
    const wd = rawToSlice(unsafe { Bun__CompileCfg__ctxWorkingDir(ctx) });

    let found = NamedEntryPointRaw{
        kind: 0,
        path: RawBytes{},
        executable_name: RawBytes{},
        exec_names_joined: RawBytes{},
        err_handle: null,
    };
    unsafe { Bun__CompileCfg__findNamedEntryPoint(slicePtr(wd), wd.len, slicePtr(written), written.len, &found); }
    const found_path = ByteBuf.fromRaw(found.path);
    const found_exec = ByteBuf.fromRaw(found.executable_name);
    const exec_names = ByteBuf.fromRaw(found.exec_names_joined);

    const kind: NamedEntryPointKind = @enumFromInt(found.kind);
    if (kind == NamedEntryPointKind.AsWritten) {
        return;
    }
    if (kind == NamedEntryPointKind.Library) {
        noteLibraryEntryPoint(written, exec_names.slice());
        return;
    }
    if (kind == NamedEntryPointKind.SourceFile) {
        unsafe { Bun__CompileCfg__ctxSetFirstEntryPoint(ctx, slicePtr(found_path.slice()), found_path.len); }
        return;
    }
    if (kind == NamedEntryPointKind.Executable) {
        noteInstalledExecutable(wd, written, found_path.slice());
        unsafe { Bun__CompileCfg__ctxSetFirstEntryPoint(ctx, slicePtr(found_path.slice()), found_path.len); }
        const cur_out = rawToSlice(unsafe { Bun__CompileCfg__ctxOutfile(ctx) });
        if (cur_out.len == 0) {
            unsafe { Bun__CompileCfg__ctxSetOutfile(ctx, slicePtr(found_exec.slice()), found_exec.len); }
        }
        return;
    }
    exitWithEntryPointError(found.err_handle);
}

pub fn loadScriptAsCode(ctx: ContextHandle) {
    if (unsafe { Bun__CompileCfg__ctxEntryPointCount(ctx) } == 0) return;
    const written = rawToSlice(unsafe { Bun__CompileCfg__ctxEntryPointAt(ctx, 0) });
    const wd = rawToSlice(unsafe { Bun__CompileCfg__ctxWorkingDir(ctx) });
    if (!unsafe { Bun__CompileCfg__isScriptWithoutExtension(slicePtr(wd), wd.len, slicePtr(written), written.len) }) {
        return;
    }
    // What `--loader=:tsx` does. `bun run` and `--aot` read such an entry point as TSX too.
    unsafe { Bun__CompileCfg__ctxEnsureEmptyTsxLoader(ctx); }
}

fn noteLibraryEntryPoint(package_name: []const u8, executable_names_joined: []const u8) {
    if (executable_names_joined.len == 0) {
        unsafe { Bun__CompileCfg__noteLibraryNoBin(slicePtr(package_name), package_name.len); }
        return;
    }
    unsafe {
        Bun__CompileCfg__noteLibraryWithBins(
            slicePtr(package_name), package_name.len,
            slicePtr(executable_names_joined), executable_names_joined.len,
        );
    }
}

fn noteInstalledExecutable(working_directory: []const u8, name: []const u8, path: []const u8) {
    let shown_raw = RawBytes{};
    * = unsafe { Bun__CompileCfg__pathRelative(slicePtr(working_directory), working_directory.len, slicePtr(path), path.len, &shown_raw) };
    const shown = ByteBuf.fromRaw(shown_raw);

    let line = ByteBuf.copyFrom(name);
    line.append(" is ");
    line.append(shown.slice());

    let pkg_raw = RawBytes{};
    if (unsafe { Bun__CompileCfg__findPackageName(slicePtr(path), path.len, &pkg_raw) }) {
        const pkg = ByteBuf.fromRaw(pkg_raw);
        if (!pkg.isEmpty()) {
            line.append(", from the package ");
            line.append(pkg.slice());
        }
    }
    unsafe { Bun__CompileCfg__writeNoteRowAndFlush(slicePtr(line.slice()), line.len); }
}

/// A preload is named like an import, where `\` is `/`. In an entry point it is not.
fn findPreloadsWithBackslash(ctx: ContextHandle, transpiler: TranspilerHandle) {
    if (builtin.os.tag == .windows) return;
    const count = unsafe { Bun__CompileCfg__transpilerEntryPointCount(transpiler) };
    const dir = rawToSlice(unsafe { Bun__CompileCfg__topLevelDir() });
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const entry = rawToSlice(unsafe { Bun__CompileCfg__transpilerEntryPointAt(transpiler, i) });
        if (!containsByte(entry, '\\') || !unsafe { Bun__CompileCfg__ctxHasPreload(ctx, slicePtr(entry), entry.len) }) {
            continue;
        }
        unsafe {
            Bun__CompileCfg__transpilerResolveAndSetEntry(
                transpiler, i,
                slicePtr(dir), dir.len,
                slicePtr(entry), entry.len,
            );
        }
    }
}

fn nameExecutable(
    ctx: ContextHandle,
    transpiler: TranspilerHandle,
    first_entry_point: []const u8,
    named_by: NamedBy,
): ExecutableName {
    if (unsafe { Bun__CompileCfg__ctxTransformOnly(ctx) }) {
        const msg = "<r><red>error<r><d>:<r> --compile does not support --no-bundle";
        unsafe { Bun__CompileCfg__prettyErrorAndExit(msg.ptr, msg.len); }
    }
    if (rawToSlice(unsafe { Bun__CompileCfg__ctxOutdir(ctx) }).len > 0) {
        const msg = "<r><red>error<r><d>:<r> cannot use --compile with --outdir";
        unsafe { Bun__CompileCfg__prettyErrorAndExit(msg.ptr, msg.len); }
    }

    // The runtime does not read the source map comment, so every kind of map becomes `external`.
    const cur_sm: SourceMapOption = @enumFromInt(unsafe { Bun__CompileCfg__transpilerSourceMap(transpiler) });
    if (cur_sm != SourceMapOption.None) {
        unsafe { Bun__CompileCfg__transpilerSetSourceMap(transpiler, @intFromEnum(SourceMapOption.External)); }
    }

    const base_pub = rawToSlice(unsafe { Bun__CompileCfg__ctxCompileTargetBasePublicPath(ctx) });
    unsafe { Bun__CompileCfg__transpilerSetPublicPath(transpiler, slicePtr(base_pub), base_pub.len); }

    let outfile_buf = ByteBuf.copyFrom(rawToSlice(unsafe { Bun__CompileCfg__ctxOutfile(ctx) }));
    let was_renamed_from_index = false;

    if (outfile_buf.isEmpty()) {
        let out_slice = rawToSlice(unsafe { Bun__CompileCfg__pathBasename(slicePtr(first_entry_point), first_entry_point.len) });
        const ext = rawToSlice(unsafe { Bun__CompileCfg__pathExtension(slicePtr(out_slice), out_slice.len) });
        if (ext.len > 0 && ext.len <= out_slice.len) {
            out_slice = out_slice[0..out_slice.len - ext.len];
        }
        if (bytesEq(out_slice, "index")) {
            let dir_raw = RawSlice{};
            const parent = if (unsafe { Bun__CompileCfg__pathDirname(slicePtr(first_entry_point), first_entry_point.len, &dir_raw) })
                rawToSlice(dir_raw)
            else
                "index";
            out_slice = rawToSlice(unsafe { Bun__CompileCfg__pathBasename(slicePtr(parent), parent.len) });
            was_renamed_from_index = !bytesEq(out_slice, "index");
        }
        if (bytesEq(out_slice, "bun")) {
            let dir_raw = RawSlice{};
            const parent = if (unsafe { Bun__CompileCfg__pathDirname(slicePtr(first_entry_point), first_entry_point.len, &dir_raw) })
                rawToSlice(dir_raw)
            else
                "bun";
            out_slice = rawToSlice(unsafe { Bun__CompileCfg__pathBasename(slicePtr(parent), parent.len) });
        }
        outfile_buf = ByteBuf.copyFrom(out_slice);
    }

    const output_mode: CompiledOutput = @enumFromInt(unsafe { Bun__CompileCfg__ctxAotOutput(ctx) });
    if (output_mode == CompiledOutput.ProgramFile && named_by == NamedBy.Build) {
        let prog_raw = RawBytes{};
        if (unsafe { Bun__CompileCfg__nameOfProgramFile(slicePtr(outfile_buf.slice()), outfile_buf.len, &prog_raw) }) {
            outfile_buf = ByteBuf.fromRaw(prog_raw);
            was_renamed_from_index = false;
        }
    }

    if (output_mode == CompiledOutput.WithRuntime && (bytesEq(outfile_buf.slice(), "bun") || bytesEq(outfile_buf.slice(), "bunx"))) {
        const msg = "<r><red>error<r><d>:<r> cannot use --compile with an output file named 'bun' because bun won't realize it's a standalone executable. Please choose a different name for --outfile";
        unsafe { Bun__CompileCfg__prettyErrorAndExit(msg.ptr, msg.len); }
    }

    const compiled_name = rawToSlice(unsafe { Bun__CompileCfg__compileOutfile(slicePtr(outfile_buf.slice()), outfile_buf.len) });
    const ep_base = rawToSlice(unsafe { Bun__CompileCfg__pathBasename(slicePtr(compiled_name), compiled_name.len) });
    unsafe { Bun__CompileCfg__transpilerSetCompileEntryPointName(transpiler, slicePtr(ep_base), ep_base.len); }

    return ExecutableName{
        outfile: move outfile_buf,
        was_renamed_from_index: was_renamed_from_index,
    };
}

fn resolveRootDirectory(ctx: ContextHandle, transpiler: TranspilerHandle) {
    const path = rawToSlice(unsafe { Bun__CompileCfg__ctxRootDir(ctx) });
    if (path.len == 0) {
        unsafe { Bun__CompileCfg__transpilerSetRootDir(transpiler, null, 0); }
        return;
    }

    let open_res = SysOpenDirResult{ ok: false, fd: -1, err_name: RawSlice{} };
    const cwd_fd = unsafe { Bun__CompileCfg__sysCwdFd() };
    unsafe { Bun__CompileCfg__sysOpenDirAt(cwd_fd, slicePtr(path), path.len, &open_res); }
    if (!open_res.ok) {
        let q_raw = RawBytes{};
        * = unsafe { Bun__CompileCfg__quoteString(slicePtr(path), path.len, &q_raw) };
        const q = ByteBuf.fromRaw(q_raw);
        let msg = ByteBuf.copyFrom("<r><red>error<r><d>:<r> could not open the root directory ");
        msg.append(q.slice());
        msg.append(": ");
        msg.append(rawToSlice(open_res.err_name));
        unsafe { Bun__CompileCfg__prettyErrorAndExit(slicePtr(msg.slice()), msg.len); }
    }
    const dir = DirGuard{ fd: open_res.fd, owns_fd: true };

    let resolved_raw = RawBytes{};
    let err_name = RawSlice{};
    if (!unsafe { Bun__CompileCfg__sysGetFdPath(dir.fd, &resolved_raw, &err_name) }) {
        let q_raw = RawBytes{};
        * = unsafe { Bun__CompileCfg__quoteString(slicePtr(path), path.len, &q_raw) };
        const q = ByteBuf.fromRaw(q_raw);
        let msg = ByteBuf.copyFrom("<r><red>error<r><d>:<r> could not resolve the root directory ");
        msg.append(q.slice());
        msg.append(": ");
        msg.append(rawToSlice(err_name));
        unsafe { Bun__CompileCfg__prettyErrorAndExit(slicePtr(msg.slice()), msg.len); }
    }
    const resolved = ByteBuf.fromRaw(resolved_raw);
    unsafe { Bun__CompileCfg__transpilerSetRootDir(transpiler, slicePtr(resolved.slice()), resolved.len); }
}

fn finish(ctx: ContextHandle, transpiler: TranspilerHandle) ! ConfigError {
    if (!unsafe { Bun__CompileCfg__transpilerFinishBase(transpiler, ctx) }) {
        return error.ConfigureDefinesFailed;
    }

    const runs_in_place = unsafe { Bun__CompileCfg__ctxAotRunsInPlace(ctx) };
    const preserve = !runs_in_place && unsafe { Bun__CompileCfg__ctxBuildPreservesSymlinks(ctx) };
    unsafe {
        Bun__CompileCfg__transpilerSetPreserveSymlinks(transpiler, preserve);
        Bun__CompileCfg__transpilerSyncResolverAndEnv(transpiler);
    }

    if (runs_in_place) {
        const env_val = unsafe { Bun__CompileCfg__transpilerEnvPreserveSymlinks(transpiler) };
        let res_preserve = false;
        if (env_val >= 0) {
            res_preserve = env_val == 1;
        } else {
            res_preserve = unsafe { Bun__CompileCfg__ctxPreserveSymlinksFlag(ctx) } == 1;
        }
        unsafe { Bun__CompileCfg__transpilerSetResolverPreserveSymlinks(transpiler, res_preserve); }
    }

    if (unsafe { Bun__CompileCfg__transpilerBuildsForProduction(transpiler) }) {
        unsafe { Bun__CompileCfg__transpilerDisableJsxDev(transpiler); }
    }

    const macro_kind: MacroOptionsKind = @enumFromInt(unsafe { Bun__CompileCfg__ctxMacroOptionsKind(ctx) });
    if (macro_kind == MacroOptionsKind.Disable) {
        unsafe { Bun__CompileCfg__transpilerSetNoMacros(transpiler, true); }
    } else if (macro_kind == MacroOptionsKind.Map) {
        unsafe { Bun__CompileCfg__ctxApplyMacroMap(ctx, transpiler); }
    }
}

pub fn configure(ctx: ContextHandle, named_by: NamedBy): Configuration ! ConfigError {
    unsafe { Bun__CompileCfg__ctxSyncAotDefines(ctx); }
    // A test may redefine `process.platform` to take the path of another platform.
    if (!unsafe { Bun__CompileCfg__ctxAotRunsTests(ctx) }) {
        unsafe { Bun__CompileCfg__ctxAddTargetDefines(ctx); }
    }

    const reads_no_config = unsafe { Bun__CompileCfg__ctxCheckMissingTsconfigOverride(ctx) };
    const arena = unsafe { Bun__CompileCfg__cliArena() };
    let transpiler: TranspilerHandle = null;
    if (!unsafe { Bun__CompileCfg__transpilerInitInArena(arena, ctx, &transpiler) }) {
        return error.TranspilerInitFailed;
    }
    if (reads_no_config) {
        unsafe { Bun__CompileCfg__transpilerDisableTsconfig(transpiler); }
    }
    unsafe { Bun__CompileCfg__asanRegisterTranspiler(transpiler); }

    findPreloadsWithBackslash(ctx, transpiler);
    const top_dir = rawToSlice(unsafe { Bun__CompileCfg__topLevelDir() });
    unsafe {
        Bun__CompileCfg__transpilerExpandEntryPatterns(transpiler, slicePtr(top_dir), top_dir.len);
        Bun__CompileCfg__transpilerAddAddonsAmongAssets(transpiler, ctx, slicePtr(top_dir), top_dir.len);
    }

    let first_ep = ByteBuf{};
    if (unsafe { Bun__CompileCfg__transpilerEntryPointCount(transpiler) } > 0) {
        first_ep = ByteBuf.copyFrom(rawToSlice(unsafe { Bun__CompileCfg__transpilerEntryPointAt(transpiler, 0) }));
    }

    unsafe { Bun__CompileCfg__transpilerApplyBundlerOptions(transpiler, ctx); }
    let exe_name = nameExecutable(ctx, transpiler, first_ep.slice(), named_by);
    resolveRootDirectory(ctx, transpiler);
    finish(ctx, transpiler)?;

    return Configuration{
        transpiler: transpiler,
        arena: arena,
        outfile: move exe_name.outfile,
        was_renamed_from_index: exe_name.was_renamed_from_index,
    };
}

pub fn requestFromContext(
    ctx: ContextHandle,
    move configuration: Configuration,
    event_loop: EventLoopHandle,
    product: CompileProductHandle,
    root_dir: RawFd,
    origin: RequestOrigin,
): CompileRequestHandle {
    const sm: SourceMapOption = @enumFromInt(unsafe { Bun__CompileCfg__transpilerSourceMap(configuration.transpiler) });
    const embeds_source_maps = sm != SourceMapOption.None;
    let flags = unsafe { Bun__CompileCfg__ctxAutoloadFlags(ctx) };
    // An executable compiled in place looks on disk for package.json at runtime.
    if (unsafe { Bun__CompileCfg__ctxAotRunsInPlace(ctx) }) {
        flags &= ~FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON;
    }
    const params = ExecutableRequestFlags{
        flags: flags,
        embeds_source_maps: embeds_source_maps,
        root_dir: root_dir,
        origin: @intFromEnum(origin),
    };
    return unsafe {
        Bun__CompileCfg__buildCompileRequest(
            ctx,
            configuration.transpiler,
            configuration.arena,
            event_loop,
            product,
            params,
        )
    };
}

pub fn outputLocation(
    outfile: []const u8,
    was_renamed_from_index: bool,
    extension: []const u8,
): OutputLocation {
    let dir_raw = RawSlice{};
    let output_dir: []const u8 = "";
    if (outfile.len > 0) {
        if (unsafe { Bun__CompileCfg__pathDirname(slicePtr(outfile), outfile.len, &dir_raw) }) {
            output_dir = rawToSlice(dir_raw);
        } else {
            output_dir = ".";
        }
    }

    const cwd_fd = unsafe { Bun__CompileCfg__sysCwdFd() };
    let root_dir = DirGuard{ fd: cwd_fd, owns_fd: false };
    if (output_dir.len > 0 && !bytesEq(output_dir, ".")) {
        let open_res = SysOpenDirResult{ ok: false, fd: -1, err_name: RawSlice{} };
        unsafe { Bun__CompileCfg__sysMakeOpenPath(cwd_fd, slicePtr(output_dir), output_dir.len, &open_res); }
        if (!open_res.ok) {
            const en = rawToSlice(open_res.err_name);
            unsafe { Bun__CompileCfg__outputDirErrorAndExit(slicePtr(output_dir), output_dir.len, slicePtr(en), en.len); }
        }
        root_dir = DirGuard{ fd: open_res.fd, owns_fd: true };
    }

    const compiled = rawToSlice(unsafe { Bun__CompileCfg__compileOutfile(slicePtr(outfile), outfile.len) });
    let out_buf = ByteBuf{};
    if (!endsWithBytes(compiled, extension)) {
        out_buf = ByteBuf.copyFrom(compiled);
        out_buf.append(extension);
    } else if (was_renamed_from_index && !bytesEq(compiled, "index")) {
        // A directory of that name would fail the write with EISDIR.
        if (unsafe { Bun__CompileCfg__sysDirectoryExistsAt(root_dir.fd, slicePtr(compiled), compiled.len) }) {
            out_buf = ByteBuf.copyFrom("index");
        } else {
            out_buf = ByteBuf.copyFrom(compiled);
        }
    } else {
        out_buf = ByteBuf.copyFrom(compiled);
    }

    return OutputLocation{
        root_dir: move root_dir,
        outfile: move out_buf,
    };
}
