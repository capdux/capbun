// Source: bun-v1.5.0 src/jsc/lazy_transpiler.rs | Eco: bun-only

//! The `Transpiler` of a `VirtualMachine`, lazily initialized for standalone executables.

pub type ArenaPtr = *!?;
pub type LogPtr = *!?;
pub type TransformOptionsPtr = *!?;
pub type EnvLoaderPtr = *!?;
pub type TranspilerPtr = *!?;
pub type LoaderHashTablePtr = *!?;

pub const ConfigureCallback = *const fn (TranspilerPtr, *!?);
pub const DropCtxFn = *const fn (*!?);
pub type OptDropCtxFn = DropCtxFn?;
pub const LoaderLookFn = *const fn (LoaderHashTablePtr, *!?);

pub err LazyTranspilerError {
    InitFailed,
    PrepareFailed,
}

pub @c {
    fn Bun__Transpiler__init(
        arena: ArenaPtr,
        log: LogPtr,
        options: TransformOptionsPtr,
        env: EnvLoaderPtr,
    ): TranspilerPtr;
    fn Bun__Transpiler__deinit(transpiler: TranspilerPtr);
    fn Bun__Transpiler__env(transpiler: TranspilerPtr): EnvLoaderPtr;
    fn Bun__Transpiler__prepare(
        log: LogPtr,
        options: TransformOptionsPtr,
        env: EnvLoaderPtr,
    ): EnvLoaderPtr;
    fn Bun__Transpiler__configure_defines(transpiler: TranspilerPtr): bool;
    fn Bun__Transpiler__disable_default_env_files(transpiler: TranspilerPtr): bool;
    fn Bun__Transpiler__set_disable_default_env_files(transpiler: TranspilerPtr, val: bool);
    fn Bun__Transpiler__is_production(transpiler: TranspilerPtr): bool;
    fn Bun__Transpiler__cli_args(transpiler: TranspilerPtr): TransformOptionsPtr;
    fn Bun__Transpiler__transform_options(transpiler: TranspilerPtr): TransformOptionsPtr;
    fn Bun__Transpiler__loaders(transpiler: TranspilerPtr): LoaderHashTablePtr;
    fn Bun__Transpiler__loaders_from_options(options: TransformOptionsPtr): LoaderHashTablePtr;
    fn Bun__Transpiler__free_loaders(loaders: LoaderHashTablePtr);

    fn Bun__DotenvLoader__load_process(env: EnvLoaderPtr);
    fn Bun__DotenvLoader__is_transpiler_disabled(env: EnvLoaderPtr): bool;
    fn Bun__DotenvLoader__load_from_cwd(
        env: EnvLoaderPtr,
        options: TransformOptionsPtr,
        skips_files: bool,
        out_loaded: *bool!,
    ): bool;
    fn Bun__DotenvLoader__is_production(env: EnvLoaderPtr): bool;

    fn Bun__RemovableFeatures__is_file_resolution_removed(): bool;
    fn Bun__Log__print_and_exit(log: LogPtr);

    fn Bun__ConfigureQueue__create(): *!?;
    fn Bun__ConfigureQueue__push(
        queue: *!?,
        func: ConfigureCallback,
        ctx: *!?,
        drop_ctx: OptDropCtxFn,
    );
    fn Bun__ConfigureQueue__drain_and_run(queue: *!?, transpiler: TranspilerPtr);
    fn Bun__ConfigureQueue__destroy(queue: *!?);

    fn Bun__TransformOptions__retain(options: TransformOptionsPtr): TransformOptionsPtr;
    fn Bun__TransformOptions__release(options: TransformOptionsPtr);
}

/// RAII handle for a temporary `LoaderHashTable` synthesized when the transpiler is not yet made.
pub struct OwnedLoaders {
    ptr: LoaderHashTablePtr = null,

    static fn fromOptions(options: TransformOptionsPtr): OwnedLoaders {
        const ptr = unsafe { Bun__Transpiler__loaders_from_options(options) };
        return OwnedLoaders{ ptr: ptr };
    }

    ~init() {
        if (_.ptr != null) {
            unsafe { Bun__Transpiler__free_loaders(_.ptr); }
            _.ptr = null;
        }
    }
}

/// State held until a deferred `Transpiler` is materialized on first dereference.
pub struct DeferredConfig {
    arena: ArenaPtr = null,
    log: LogPtr = null,
    options: TransformOptionsPtr = null,
    cli_args: TransformOptionsPtr = null,
    configure_queue: *!? = null,
    /// Whether `configureWithDefines` has loaded `.env` files.
    loaded_env_files: bool = false,

    static fn create(
        arena: ArenaPtr,
        log: LogPtr,
        options: TransformOptionsPtr,
        cli_args: TransformOptionsPtr,
    ): DeferredConfig {
        const retained_opts = if (options != null) unsafe { Bun__TransformOptions__retain(options) } else null;
        const retained_cli = if (cli_args != null) unsafe { Bun__TransformOptions__retain(cli_args) } else null;
        const queue = unsafe { Bun__ConfigureQueue__create() };
        return DeferredConfig{
            arena: arena,
            log: log,
            options: retained_opts,
            cli_args: retained_cli,
            configure_queue: queue,
            loaded_env_files: false,
        };
    }

    ~init() {
        if (_.configure_queue != null) {
            unsafe { Bun__ConfigureQueue__destroy(_.configure_queue); }
            _.configure_queue = null;
        }
        if (_.cli_args != null) {
            unsafe { Bun__TransformOptions__release(_.cli_args); }
            _.cli_args = null;
        }
        if (_.options != null) {
            unsafe { Bun__TransformOptions__release(_.options); }
            _.options = null;
        }
    }
}

/// Context for deferred `configureWithDefines` execution.
pub struct DeferredDefinesCtx {
    log: LogPtr = null,
    inner_func: ConfigureCallback,
    inner_ctx: *!? = null,
    inner_drop: OptDropCtxFn = null,

    static fn run(transpiler: TranspilerPtr, raw_ctx: *!?) {
        if (raw_ctx == null) return;
        const ctx_ptr: *DeferredDefinesCtx! = unsafe { raw_ctx as *DeferredDefinesCtx! };
        unsafe {
            ctx_ptr.inner_func(transpiler, ctx_ptr.inner_ctx);
            // `loadEnv` has loaded the files, and it is too late to load one that the program wrote.
            Bun__Transpiler__set_disable_default_env_files(transpiler, true);
            if (!Bun__Transpiler__configure_defines(transpiler)) {
                Bun__Log__print_and_exit(ctx_ptr.log);
            }
        }
    }
}

/// Dereferences to the transpiler. An executable compiled ahead of time rarely needs one,
/// so the first dereference materializes it.
pub struct LazyTranspiler {
    made: TranspilerPtr = null,
    /// `null` when the transpiler was made eagerly with the VM.
    deferred: DeferredConfig? = null,
    /// `Transpiler::env`
    env_loader: EnvLoaderPtr = null,

    static fn init(
        arena: ArenaPtr,
        log: LogPtr,
        options: TransformOptionsPtr,
        env_in: EnvLoaderPtr,
    ): LazyTranspiler!LazyTranspilerError {
        const transpiler = unsafe { Bun__Transpiler__init(arena, log, options, env_in) };
        if (transpiler == null) return error.InitFailed;
        const resolved_env = unsafe { Bun__Transpiler__env(transpiler) };
        std.debug.assert(resolved_env != null);
        return LazyTranspiler{
            made: transpiler,
            deferred: null,
            env_loader: resolved_env,
        };
    }

    static fn initDeferred(
        arena: ArenaPtr,
        log: LogPtr,
        options: TransformOptionsPtr,
        cli_args: TransformOptionsPtr,
        env_in: EnvLoaderPtr,
    ): LazyTranspiler!LazyTranspilerError {
        const prepared_env = unsafe { Bun__Transpiler__prepare(log, options, env_in) };
        if (prepared_env == null) return error.PrepareFailed;
        return LazyTranspiler{
            made: null,
            deferred: DeferredConfig.create(arena, log, options, cli_args),
            env_loader: prepared_env,
        };
    }

    /// The transpiler, unless nothing has needed it yet.
    fn getIfMade(): TranspilerPtr {
        return _.made;
    }

    /// Runs `func` now if the transpiler is made, or queues it until materialized.
    fn configure(*_, func: ConfigureCallback, ctx: *!?, drop_ctx: OptDropCtxFn) {
        if (_.made != null) {
            if (!unsafe { Bun__RemovableFeatures__is_file_resolution_removed() }) {
                unsafe { func(_.made, ctx); }
            }
            if (d := drop_ctx) {
                unsafe { d(ctx); }
            }
            return;
        }
        if (_.deferred != null) {
            const def = &_.deferred.?;
            unsafe { Bun__ConfigureQueue__push(def.configure_queue, func, ctx, drop_ctx); }
            return;
        }
        unreachable;
    }

    /// Loads the environment, and runs `func` + `configure_defines`, deferred if possible.
    /// Returns false if the defines have errors.
    fn configureWithDefines(
        *_,
        skips_env_files: bool,
        func: ConfigureCallback,
        ctx: *!?,
        drop_ctx: OptDropCtxFn,
    ): bool {
        let can_defer = false;
        if (_.made == null && _.deferred != null) {
            can_defer = _.loadEnv(skips_env_files);
        }

        if (!can_defer) {
            if (_.made == null) {
                if (unsafe { Bun__RemovableFeatures__is_file_resolution_removed() }) {
                    if (d := drop_ctx) {
                        unsafe { d(ctx); }
                    }
                    return false;
                }
                _.make();
            }
            if (unsafe { Bun__RemovableFeatures__is_file_resolution_removed() }) {
                if (d := drop_ctx) {
                    unsafe { d(ctx); }
                }
                return false;
            }
            unsafe { func(_.made, ctx); }
            const ok = unsafe { Bun__Transpiler__configure_defines(_.made) };
            if (d := drop_ctx) {
                unsafe { d(ctx); }
            }
            return ok;
        }

        _.configure(func, ctx, drop_ctx);
        return true;
    }

    /// Returns false if only the transpiler can load the environment.
    fn loadEnv(*_, skips_files: bool): bool {
        unsafe { Bun__DotenvLoader__load_process(_.env_loader); }
        const disabled = unsafe { Bun__DotenvLoader__is_transpiler_disabled(_.env_loader) };
        if (disabled && !unsafe { Bun__RemovableFeatures__is_file_resolution_removed() }) {
            return false;
        }
        if (_.deferred != null) {
            let loaded_files = false;
            const ok = unsafe {
                Bun__DotenvLoader__load_from_cwd(_.env_loader, _.deferred.?.options, skips_files, &loaded_files)
            };
            if (!ok) return false;
            _.deferred.?.loaded_env_files = loaded_files;
            return true;
        }
        return false;
    }

    /// `BundleOptions::cli_args`
    fn cliArgs(): TransformOptionsPtr {
        if (_.made != null) {
            return unsafe { Bun__Transpiler__cli_args(_.made) };
        }
        if (def := _.deferred) {
            if (def.cli_args != null) return def.cli_args;
            return def.options;
        }
        unreachable;
    }

    /// `BundleOptions::production`
    fn isProduction(): bool {
        if (_.made != null) {
            return unsafe { Bun__Transpiler__is_production(_.made) };
        }
        return unsafe { Bun__DotenvLoader__is_production(_.env_loader) };
    }

    /// Whether a worker of this VM loads no `.env` files.
    fn skipsEnvFiles(): bool {
        if (def := _.deferred) {
            if (def.loaded_env_files) return false;
        }
        if (_.made != null) {
            return unsafe { Bun__Transpiler__disable_default_env_files(_.made) };
        }
        return true;
    }

    fn transformOptions(): TransformOptionsPtr {
        if (_.made != null) {
            return unsafe { Bun__Transpiler__transform_options(_.made) };
        }
        if (def := _.deferred) {
            return def.options;
        }
        unreachable;
    }

    /// Calls `look` with `BundleOptions::loaders`.
    fn withLoaders(look: LoaderLookFn, ctx: *!?) {
        if (_.made != null) {
            const loaders = unsafe { Bun__Transpiler__loaders(_.made) };
            unsafe { look(loaders, ctx); }
            return;
        }
        const owned = OwnedLoaders.fromOptions(_.transformOptions());
        unsafe { look(owned.ptr, ctx); }
    }

    fn env(): EnvLoaderPtr {
        return _.env_loader;
    }

    /// Safety: no other reference to the loader may be in use while the result is.
    fn envMut(*_): EnvLoaderPtr {
        return _.env_loader;
    }

    /// Materializes the deferred transpiler on first use.
    fn make(*_) {
        if (_.made != null) return;
        _.made = _.materializeDeferred();
    }

    fn materializeDeferred(*_): TranspilerPtr {
        if (_.deferred == null) unreachable;
        const transpiler = unsafe {
            Bun__Transpiler__init(_.deferred.?.arena, _.deferred.?.log, _.deferred.?.options, _.env_loader)
        };
        if (transpiler == null) {
            unsafe { Bun__Log__print_and_exit(_.deferred.?.log); }
            unreachable;
        }
        unsafe { Bun__ConfigureQueue__drain_and_run(_.deferred.?.configure_queue, transpiler); }
        return transpiler;
    }

    /// Dereferences to the transpiler, materializing it on first call.
    fn deref(*_): TranspilerPtr {
        if (_.made == null) {
            _.make();
        }
        std.debug.assert(_.made != null);
        return _.made;
    }

    ~init() {
        if (_.made != null) {
            unsafe { Bun__Transpiler__deinit(_.made); }
            _.made = null;
        }
        if (_.deferred != null) {
            _.deferred.?.~init();
            _.deferred = null;
        }
        _.env_loader = null;
    }
}
