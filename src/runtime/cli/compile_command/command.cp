// Source: bun-v1.5.0 src/runtime/cli/compile_command/command.rs | Eco: standalone

//! Entry points for `bun build --compile` and `bun compile` CLI commands.

pub type ContextHandle = *!?;
pub type LogHandle = *!?;
pub type CompileTargetHandle = *!?;
pub type PreloadHandle = *!?;
pub type ConfigurationHandle = *!?;
pub type OutputLocationHandle = *!?;
pub type EventLoopHandle = *!?;
pub type CompileRequestHandle = *!?;
pub type CompileOutcomeHandle = *!?;
pub type CompileFailureHandle = *!?;
pub type RawFd = i32;

pub err CliError {
    ConfigureFailed,
    BuildFailed,
    CompileFailed,
}

pub enum RequestOrigin: u8 {
    CompileCommand = 0,
    BuildFlag = 1,
    BuildApi = 2,
}

pub enum NamedBy: u8 {
    Outfile = 0,
    EntryPoint = 1,
    Build = 2,
}

pub enum Target: u8 {
    Browser = 0,
    Bun = 1,
    Node = 2,
}

pub enum Format: u8 {
    Esm = 0,
    Cjs = 1,
    Iife = 2,
}

pub enum CompiledOutput: u8 {
    Executable = 0,
    ProgramFile = 1,
}

pub enum CompileProductKind: u8 {
    Executable = 0,
    InPlace = 1,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct OwnedSlice {
    ptr: ([*]u8!)?,
    len: usize,
}

@c pub struct CompileProduct {
    kind: u8,
    outfile: RawSlice,
    extra: *!?,
}

@c pub struct CompileResultRaw {
    is_ok: bool,
    outcome: CompileOutcomeHandle,
    failure: CompileFailureHandle,
}

pub @c {
    fn Bun__Core__Global__configureAllocator(long_running: bool);
    fn Bun__Core__env__enableFuzzilli(): bool;
    fn Bun__Core__time__nanoTimestamp(): i128;
    fn Bun__Aot__hasCompiler(): bool;
    fn Bun__Sys__Fd__cwd(): RawFd;
    fn Bun__Sys__freeOwnedSlice(ptr: ([*]u8!)?, len: usize);

    fn Bun__Cli__Context__outfile(ctx: ContextHandle, out: *RawSlice!);
    fn Bun__Cli__Context__hasAot(ctx: ContextHandle): bool;
    fn Bun__Cli__Context__clearAot(ctx: ContextHandle);
    fn Bun__Cli__Context__setKeepsEntryPoints(ctx: ContextHandle, keeps: bool);
    fn Bun__Cli__Context__hasTarget(ctx: ContextHandle, out_target: *u8!): bool;
    fn Bun__Cli__Context__setTarget(ctx: ContextHandle, target: u8);
    fn Bun__Cli__Context__setOutputFormat(ctx: ContextHandle, format: u8);
    fn Bun__Cli__Context__setDefaultCompileTarget(ctx: ContextHandle);
    fn Bun__Cli__Context__compileTarget(ctx: ContextHandle): CompileTargetHandle;
    fn Bun__Cli__Context__compileTargetOs(ctx: ContextHandle): u8;
    fn Bun__Cli__Context__log(ctx: ContextHandle): LogHandle;
    fn Bun__Cli__Context__hasOnlyHtmlEntryPoints(ctx: ContextHandle): bool;
    fn Bun__Cli__Context__aotOutput(ctx: ContextHandle): u8;
    fn Bun__Cli__Context__cloneMetafile(ctx: ContextHandle, out: *OwnedSlice!);
    fn Bun__Cli__Context__cloneMetafileMd(ctx: ContextHandle, out: *OwnedSlice!);
    fn Bun__Cli__Context__aotPreload(ctx: ContextHandle): PreloadHandle;

    fn Bun__Aot__Preload__swapLoaded(preload: PreloadHandle, loaded: bool): bool;
    fn Bun__Aot__Preload__onLoaded(preload: PreloadHandle);

    fn Bun__Cli__BuildCommand__exec(ctx: ContextHandle): bool;
    fn Bun__Cli__CompileOptions__checkBuildConflicts(ctx: ContextHandle, origin: u8);
    fn Bun__Cli__CompileOptions__noteOptionsWithoutEffect(ctx: ContextHandle);
    fn Bun__Cli__Fuzzilli__isStartedByFuzzilli(): bool;
    fn Bun__Cli__Fuzzilli__compilePrograms(ctx: ContextHandle);

    fn Bun__CompileCommand__NamedBy__of(outfile_ptr: ([*]const u8!)?, outfile_len: usize): u8;
    fn Bun__CompileCommand__useInstalledExecutable(ctx: ContextHandle);
    fn Bun__CompileCommand__useDefaultEntryPoint(ctx: ContextHandle);
    fn Bun__CompileCommand__loadScriptAsCode(ctx: ContextHandle);
    fn Bun__CompileCommand__configure(ctx: ContextHandle, named_by: u8, out_cfg: *ConfigurationHandle!): bool;
    fn Bun__CompileCommand__dropConfiguration(cfg: ConfigurationHandle);
    fn Bun__CompileCommand__configurationOutfile(cfg: ConfigurationHandle, out: *RawSlice!);
    fn Bun__CompileCommand__configurationWasRenamedFromIndex(cfg: ConfigurationHandle): bool;
    fn Bun__CompileCommand__requiredExtension(output: u8, target_os: u8, out: *RawSlice!);
    fn Bun__CompileCommand__outputLocation(
        outfile_ptr: ([*]const u8!)?,
        outfile_len: usize,
        was_renamed_from_index: bool,
        ext_ptr: ([*]const u8!)?,
        ext_len: usize,
    ): OutputLocationHandle;
    fn Bun__CompileCommand__dropOutputLocation(loc: OutputLocationHandle);
    fn Bun__CompileCommand__outputLocationOutfile(loc: OutputLocationHandle, out: *RawSlice!);
    fn Bun__CompileCommand__outputLocationRootFd(loc: OutputLocationHandle): RawFd;

    fn Bun__EventLoop__init(): EventLoopHandle;
    fn Bun__EventLoop__deinit(ev: EventLoopHandle);

    fn Bun__CompileCommand__requestFromContext(
        ctx: ContextHandle,
        cfg: ConfigurationHandle,
        ev: EventLoopHandle,
        product: *const CompileProduct!,
        root_fd: RawFd,
        origin: u8,
    ): CompileRequestHandle;
    fn Bun__CompileCommand__dropRequest(req: CompileRequestHandle);
    fn Bun__CompileCommand__requestLog(req: CompileRequestHandle): LogHandle;
    fn Bun__CompileCommand__requestOrigin(req: CompileRequestHandle): u8;
    fn Bun__CompileCommand__requestTarget(req: CompileRequestHandle): CompileTargetHandle;

    fn Bun__CompileCommand__compileToExecutable(req: CompileRequestHandle, out: *CompileResultRaw!);
    fn Bun__CompileCommand__writeMetafiles(
        outcome: CompileOutcomeHandle,
        meta_ptr: ([*]const u8!)?,
        meta_len: usize,
        meta_md_ptr: ([*]const u8!)?,
        meta_md_len: usize,
        out_failure: *CompileFailureHandle!,
    ): bool;
    fn Bun__CompileCommand__dropOutcome(outcome: CompileOutcomeHandle);
    fn Bun__CompileCommand__dropFailure(failure: CompileFailureHandle);

    fn Bun__CompileCommand__printOutcome(
        log: LogHandle,
        outcome: CompileOutcomeHandle,
        outfile_ptr: ([*]const u8!)?,
        outfile_len: usize,
        output: u8,
        finished: i128,
    ): noreturn;
    fn Bun__CompileCommand__exitWithFailure(
        log: LogHandle,
        origin: u8,
        target: CompileTargetHandle,
        failure: CompileFailureHandle,
    ): noreturn;
    fn Bun__CompileCommand__exitWithNoCompiler(
        log: LogHandle,
        origin: u8,
        target: CompileTargetHandle,
    ): noreturn;
}

/// RAII wrapper for an FFI-cloned byte slice.
struct OwnedBytesGuard {
    raw: OwnedSlice = OwnedSlice{ ptr: null, len: 0 },

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__Sys__freeOwnedSlice(p, n); }
        }
    }
}

/// RAII wrapper for compile configuration.
struct ConfigurationGuard {
    handle: ConfigurationHandle = null,

    fn take(*_): ConfigurationHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CompileCommand__dropConfiguration(h); }
        }
    }
}

/// RAII wrapper for output location (root directory fd + resolved outfile).
struct OutputLocationGuard {
    handle: OutputLocationHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CompileCommand__dropOutputLocation(h); }
        }
    }
}

/// RAII wrapper for `AnyEventLoop`.
struct EventLoopGuard {
    handle: EventLoopHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__EventLoop__deinit(h); }
        }
    }
}

/// RAII wrapper for a compile request.
struct CompileRequestGuard {
    handle: CompileRequestHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__CompileCommand__dropRequest(h); }
        }
    }
}

/// Owned compile result holding either an outcome or a failure handle.
pub struct CompileOutcomeResult {
    is_ok: bool = false,
    outcome: CompileOutcomeHandle = null,
    failure: CompileFailureHandle = null,

    fn takeOutcome(*_): CompileOutcomeHandle {
        const h = _.outcome;
        _.outcome = null;
        return h;
    }

    ~init() {
        if (_.outcome != null) {
            const h = _.outcome;
            _.outcome = null;
            unsafe { Bun__CompileCommand__dropOutcome(h); }
        }
        if (_.failure != null) {
            const f = _.failure;
            _.failure = null;
            unsafe { Bun__CompileCommand__dropFailure(f); }
        }
    }
}

pub struct CompileCommand {
    static fn exec(ctx: ContextHandle): void!CliError {
        let outfile = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Cli__Context__outfile(ctx, &outfile); }
        const named_by_raw = unsafe { Bun__CompileCommand__NamedBy__of(outfile.ptr, outfile.len) };
        const named_by: NamedBy = @enumFromInt(named_by_raw);
        return run(ctx, .BuildFlag, named_by);
    }

    static fn execCommand(ctx: ContextHandle): void!CliError {
        let outfile = RawSlice{ ptr: null, len: 0 };
        unsafe { Bun__Cli__Context__outfile(ctx, &outfile); }
        const named_by_raw = unsafe { Bun__CompileCommand__NamedBy__of(outfile.ptr, outfile.len) };
        const named_by: NamedBy = @enumFromInt(named_by_raw);

        unsafe { Bun__CompileCommand__useInstalledExecutable(ctx); }

        let target_raw: u8 = 0;
        const has_target = unsafe { Bun__Cli__Context__hasTarget(ctx, &target_raw) };
        const is_browser = has_target && target_raw == @intFromEnum(Target.Browser);
        if (!unsafe { Bun__Cli__Context__hasAot(ctx) } || is_browser) {
            unsafe { Bun__CompileCommand__useDefaultEntryPoint(ctx); }
            if (!unsafe { Bun__Cli__Context__hasAot(ctx) }
                || unsafe { Bun__Cli__Context__hasOnlyHtmlEntryPoints(ctx) })
            {
                unsafe {
                    Bun__Cli__Context__clearAot(ctx);
                    Bun__Cli__Context__setKeepsEntryPoints(ctx, true);
                    Bun__CompileCommand__loadScriptAsCode(ctx);
                }
                if (!unsafe { Bun__Cli__BuildCommand__exec(ctx) }) {
                    return error.BuildFailed;
                }
                return;
            }
        }
        return run(ctx, .CompileCommand, named_by);
    }
}

fn run(ctx: ContextHandle, origin: RequestOrigin, named_by: NamedBy): void!CliError {
    unsafe {
        Bun__Core__Global__configureAllocator(true);
        Bun__Cli__Context__setTarget(ctx, @intFromEnum(Target.Bun));
        Bun__Cli__CompileOptions__checkBuildConflicts(ctx, @intFromEnum(origin));
        Bun__Cli__CompileOptions__noteOptionsWithoutEffect(ctx);
        Bun__Cli__Context__setOutputFormat(ctx, @intFromEnum(Format.Esm));
        Bun__Cli__Context__setDefaultCompileTarget(ctx);
    }

    if (!unsafe { Bun__Aot__hasCompiler() }) {
        unsafe {
            Bun__CompileCommand__exitWithNoCompiler(
                Bun__Cli__Context__log(ctx),
                @intFromEnum(origin),
                Bun__Cli__Context__compileTarget(ctx),
            );
        }
    }

    unsafe { Bun__CompileCommand__useDefaultEntryPoint(ctx); }

    if (unsafe { Bun__Core__env__enableFuzzilli() }
        && unsafe { Bun__Cli__Fuzzilli__isStartedByFuzzilli() })
    {
        unsafe { Bun__Cli__Fuzzilli__compilePrograms(ctx); }
    }

    let cfg = ConfigurationGuard{};
    if (!unsafe { Bun__CompileCommand__configure(ctx, @intFromEnum(named_by), &cfg.handle) }) {
        return error.ConfigureFailed;
    }

    const output_raw = unsafe { Bun__Cli__Context__aotOutput(ctx) };
    let cfg_outfile = RawSlice{ ptr: null, len: 0 };
    let req_ext = RawSlice{ ptr: null, len: 0 };
    const renamed = unsafe { Bun__CompileCommand__configurationWasRenamedFromIndex(cfg.handle) };
    const target_os = unsafe { Bun__Cli__Context__compileTargetOs(ctx) };
    unsafe {
        Bun__CompileCommand__configurationOutfile(cfg.handle, &cfg_outfile);
        Bun__CompileCommand__requiredExtension(output_raw, target_os, &req_ext);
    }

    let location = OutputLocationGuard{
        handle: unsafe {
            Bun__CompileCommand__outputLocation(
                cfg_outfile.ptr,
                cfg_outfile.len,
                renamed,
                req_ext.ptr,
                req_ext.len,
            )
        },
    };

    let metafile_path = OwnedBytesGuard{};
    let metafile_md_path = OwnedBytesGuard{};
    unsafe {
        Bun__Cli__Context__cloneMetafile(ctx, &metafile_path.raw);
        Bun__Cli__Context__cloneMetafileMd(ctx, &metafile_md_path.raw);
    }

    let event_loop = EventLoopGuard{ handle: unsafe { Bun__EventLoop__init() } };

    let loc_outfile = RawSlice{ ptr: null, len: 0 };
    unsafe { Bun__CompileCommand__outputLocationOutfile(location.handle, &loc_outfile); }
    const root_fd = unsafe { Bun__CompileCommand__outputLocationRootFd(location.handle) };

    const product = CompileProduct{
        kind: @intFromEnum(CompileProductKind.Executable),
        outfile: loc_outfile,
        extra: null,
    };
    let request = CompileRequestGuard{
        handle: unsafe {
            Bun__CompileCommand__requestFromContext(
                ctx,
                cfg.take(),
                event_loop.handle,
                &product,
                root_fd,
                @intFromEnum(origin),
            )
        },
    };

    let raw_res = CompileResultRaw{ is_ok: false, outcome: null, failure: null };
    unsafe { Bun__CompileCommand__compileToExecutable(request.handle, &raw_res); }
    let res = CompileOutcomeResult{
        is_ok: raw_res.is_ok,
        outcome: raw_res.outcome,
        failure: raw_res.failure,
    };

    if (res.is_ok) {
        let meta_failure: CompileFailureHandle = null;
        const ok_meta = unsafe {
            Bun__CompileCommand__writeMetafiles(
                res.outcome,
                if (metafile_path.raw.len == 0) null else @ptrCast(metafile_path.raw.ptr),
                metafile_path.raw.len,
                if (metafile_md_path.raw.len == 0) null else @ptrCast(metafile_md_path.raw.ptr),
                metafile_md_path.raw.len,
                &meta_failure,
            )
        };
        if (!ok_meta) {
            res.is_ok = false;
            res.failure = meta_failure;
        }
    }

    const finished = unsafe { Bun__Core__time__nanoTimestamp() };
    const log = unsafe { Bun__CompileCommand__requestLog(request.handle) };
    if (res.is_ok) {
        unsafe {
            Bun__CompileCommand__printOutcome(
                log,
                res.takeOutcome(),
                loc_outfile.ptr,
                loc_outfile.len,
                output_raw,
                finished,
            );
        }
    } else {
        const req_origin = unsafe { Bun__CompileCommand__requestOrigin(request.handle) };
        const req_target = unsafe { Bun__CompileCommand__requestTarget(request.handle) };
        unsafe {
            Bun__CompileCommand__exitWithFailure(log, req_origin, req_target, res.failure);
        }
    }
}

fn preloadOf(ctx: ContextHandle): *!? {
    if (!unsafe { Bun__Core__env__enableFuzzilli() }) {
        return null;
    }
    return unsafe { Bun__Cli__Context__aotPreload(ctx) };
}

/// For a caller that wants no executable: run in place, `bun check --aot`.
/// The outer error indicates the transpiler could not be set up.
pub fn compileFromContext(
    ctx: ContextHandle,
    product: CompileProduct,
): CompileOutcomeResult!CliError {
    std.debug.assert(product.kind != @intFromEnum(CompileProductKind.Executable));
    unsafe {
        Bun__Core__Global__configureAllocator(true);
        Bun__Cli__Context__setTarget(ctx, @intFromEnum(Target.Bun));
    }

    // `on_loaded` writes the entry point's file, so nothing that reads an entry point may run before it.
    const preload = preloadOf(ctx);
    if (preload != null) {
        if (!unsafe { Bun__Aot__Preload__swapLoaded(preload, true) }) {
            unsafe { Bun__Aot__Preload__onLoaded(preload); }
        }
    }

    let cfg = ConfigurationGuard{};
    if (!unsafe { Bun__CompileCommand__configure(ctx, @intFromEnum(NamedBy.Build), &cfg.handle) }) {
        return error.ConfigureFailed;
    }

    let event_loop = EventLoopGuard{ handle: unsafe { Bun__EventLoop__init() } };
    const cwd_fd = unsafe { Bun__Sys__Fd__cwd() };
    let request = CompileRequestGuard{
        handle: unsafe {
            Bun__CompileCommand__requestFromContext(
                ctx,
                cfg.take(),
                event_loop.handle,
                &product,
                cwd_fd,
                @intFromEnum(RequestOrigin.BuildFlag),
            )
        },
    };

    let raw_res = CompileResultRaw{ is_ok: false, outcome: null, failure: null };
    unsafe { Bun__CompileCommand__compileToExecutable(request.handle, &raw_res); }
    return CompileOutcomeResult{
        is_ok: raw_res.is_ok,
        outcome: raw_res.outcome,
        failure: raw_res.failure,
    };
}
