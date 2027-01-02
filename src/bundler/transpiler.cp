// Source: bun-v1.5.0 src/bundler/transpiler.rs | Eco: decouple
import options from "./options.zig";
import EntryPoints from "./entry_points.zig";
import PluginRunnerModule from "../bundler_jsc/PluginRunner.zig";
import inline_runtime from "./inline_runtime.zig";

const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };

/// Number of files processed before resetting the `--no-bundle` arena (Bun 1.5.0 #50861).
pub const FILES_PER_ARENA_RESET: usize = 64;

pub struct EntryPointFailure {
    @"err": anyerror,
    entry_point: []const u8,
}

pub enum RequestedNodeEnv {
    unspecified,
    development,
    production,
    production_by_default,
}

/// Opaque carrier for the macro evaluation context. Aliases through
/// `bundler_jsc/` so this file has no direct JSC type reference.
pub const MacroJSCtx = PluginRunnerModule.MacroJSCtx;
pub const PluginRunner = PluginRunnerModule.PluginRunner;

let empty_u8: [0]u8 = undefined;

struct JsAstStoreResetGuard {
    ~init() {
        js_ast.Expr.Data.Store.reset();
        js_ast.Stmt.Data.Store.reset();
    }
}

struct TracerEndGuard<T> {
    val: T,
    ~init() {
        _.val.end();
    }
}

struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

pub union(enum) _AlreadyBundled {
    none: void,
    source_code: void,
    source_code_cjs: void,
    bytecode: []u8,
    bytecode_cjs: []u8,

    fn bytecodeSlice(): []u8 {
        return switch (_) {
            inline .bytecode, .bytecode_cjs => |slice| slice,
            else => empty_u8[0..0],
        };
    }

    fn isBytecode(): bool {
        return _ == .bytecode || _ == .bytecode_cjs;
    }

    fn isCommonJS(): bool {
        return _ == .source_code_cjs || _ == .bytecode_cjs;
    }
}

pub const AlreadyBundled = _AlreadyBundled;
const AlreadyBundledVal = _AlreadyBundled;

pub struct ParseResult {
    pub const AlreadyBundled = _AlreadyBundled;

    source: logger.Source,
    loader: options.Loader,
    ast: js_ast.Ast,
    already_bundled: AlreadyBundledVal = .none,
    input_fd: FD? = null,
    empty: bool = false,
    pending_imports: _resolver.PendingResolution.List = .{},

    runtime_transpiler_cache: (*bun.jsc.RuntimeTranspilerCache)? = null,

    fn isPendingImport(id: u32): bool {
        const import_record_ids = _.pending_imports.items(.import_record_id);

        return std.mem.indexOfScalar(u32, import_record_ids, id) != null;
    }

    /// **DO NOT CALL THIS UNDER NORMAL CIRCUMSTANCES**
    /// Normally, we allocate each AST in an arena and free all at once
    /// So this function only should be used when we globally allocate an AST
    fn deinit(*_) {
        _resolver.PendingResolution.deinitListItems(_.pending_imports, bun.default_allocator);
        _.pending_imports.deinit(bun.default_allocator);
        _.ast.deinit();
        unsafe { bun.default_allocator.free(@constCast(_.source.contents)); }
    }
}

pub struct _BuildResolveResultPair {
    written: usize,
    input_fd: FD?,
    empty: bool = false,
}

pub const BuildResolveResultPair = _BuildResolveResultPair;

pub struct _ParseOptions {
    allocator: std.mem.Allocator,
    dirname_fd: FD,
    file_descriptor: FD? = null,
    file_hash: u32? = null,

    /// On exception, we might still want to watch the file.
    file_fd_ptr: (*FD)? = null,

    path: Fs.Path,
    loader: options.Loader,
    jsx: options.JSX.Pragma,
    macro_remappings: MacroRemap,
    macro_js_ctx: MacroJSCtx = default_macro_js_value,
    virtual_source: (*const logger.Source)? = null,
    replace_exports: runtime.Runtime.Features.ReplaceableExport.Map = .{},
    inject_jest_globals: bool = false,
    vitest_globals: bool = false,
    preload_jest_globals_mask: u32 = 0,
    set_breakpoint_on_first_line: bool = false,
    emit_decorator_metadata: bool = false,
    experimental_decorators: bool = false,
    use_define_for_class_fields: bool = true,
    remove_cjs_module_wrapper: bool = false,

    dont_bundle_twice: bool = false,
    allow_commonjs: bool = false,
    /// `"type"` from `package.json`. Used to make sure the parser defaults
    /// to CommonJS or ESM based on what the package.json says, when it
    /// doesn't otherwise know from reading the source code.
    ///
    /// See: https://nodejs.org/api/packages.html#type
    module_type: options.ModuleType = .unknown,

    runtime_transpiler_cache: (*bun.jsc.RuntimeTranspilerCache)? = null,

    keep_json_and_toml_as_one_statement: bool = false,
    allow_bytecode_cache: bool = false,
}

pub const ParseOptions = _ParseOptions;

/// This structure was the JavaScript transpiler before bundle_v2 was written. It now
/// acts mostly as a configuration object, but it also contains stateful logic around
/// logging errors (.log) and module resolution (.resolve_queue)
///
/// This object is not exclusive to bundle_v2/Bun.build, one of these is stored
/// on every VM so that the options can be used for transpilation.
pub struct Transpiler {
    pub const BuildResolveResultPair = _BuildResolveResultPair;
    pub const ParseOptions = _ParseOptions;

    options: options.BundleOptions,
    log: *logger.Log,
    allocator: std.mem.Allocator,
    result: options.TransformResult,
    resolver: Resolver,
    fs: *Fs.FileSystem,
    output_files: std.array_list.Managed(options.OutputFile),
    resolve_results: *ResolveResults,
    resolve_queue: ResolveQueue,
    elapsed: u64 = 0,
    needs_runtime: bool = false,
    router: Router? = null,
    source_map: options.SourceMapOption = .none,

    linker: Linker,
    timer: SystemTimer,
    env: *DotEnv.Loader,

    macro_context: js_ast.Macro.MacroContext? = null,

    pub const isCacheEnabled = false;

    inline fn getPackageManager(*_): *PackageManager {
        return _.resolver.getPackageManager();
    }

    fn setLog(*_, log: *logger.Log) {
        _.log = log;
        _.linker.log = log;
        _.resolver.log = log;
    }

    // TODO: remove this method. it does not make sense
    fn setAllocator(*_, allocator: std.mem.Allocator) {
        _.allocator = allocator;
        _.linker.allocator = allocator;
        _.resolver.allocator = allocator;
    }

    static fn _resolveEntryPoint(transpiler: *Transpiler, entry_point: string): !_resolver.Result {
        return transpiler.resolver.resolveWithFramework(transpiler.fs.top_level_dir, entry_point, .entry_point_build) catch e => {
            // Relative entry points that were not resolved to a node_modules package are
            // interpreted as relative to the current working directory.
            if (!std.fs.path.isAbsolute(entry_point) &&
                !(strings.hasPrefix(entry_point, "./") || strings.hasPrefix(entry_point, ".\\")))
            {
                if (resolved := transpiler.resolver.resolve(
                    transpiler.fs.top_level_dir,
                    strings.append(transpiler.allocator, "./", entry_point)?,
                    .entry_point_build,
                ) catch null) {
                    return resolved;
                }
            }
            return e;
        };
    }

    static fn rejectDisabledEntryPoint(transpiler: *Transpiler, resolved: _resolver.Result, entry_point: string): !_resolver.Result {
        if (resolved.pathConst() != null) {
            return resolved;
        }
        if (strings.eqlComptime(resolved.path_pair.primary.namespace, "node")) {
            bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "Cannot use \"{s}\" as an entry point: it resolves to a builtin module", .{entry_point}));
        } else {
            bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "Cannot use \"{s}\" as an entry point: the \"browser\" field in package.json disables it", .{entry_point}));
        }
        return error.ResolveMessage;
    }

    static fn resolveEntryPoint(transpiler: *Transpiler, entry_point: string): !_resolver.Result {
        const res = _resolveEntryPoint(transpiler, entry_point) catch e => {
            let cache_bust_buf: bun.PathBuffer = undefined;

            // Bust directory cache and try again
            const buster_name = name: {
                if (transpiler.fs.top_level_dir.len + entry_point.len + 4 > bun.MAX_PATH_BYTES) {
                    break :name "";
                }
                if (std.fs.path.isAbsolute(entry_point)) {
                    if (dir := std.fs.path.dirname(entry_point)) {
                        // Normalized with trailing slash
                        break :name bun.strings.normalizeSlashesOnly(&cache_bust_buf, dir, std.fs.path.sep);
                    }
                }

                let parts: [2][]const u8 = [
                    entry_point,
                    bun.pathLiteral(".."),
                ];

                break :name bun.path.joinAbsStringBufZ(
                    transpiler.fs.top_level_dir,
                    &cache_bust_buf,
                    &parts,
                    .auto,
                );
            };

            // Only re-query if we previously had something cached.
            if (buster_name.len > 0 && transpiler.resolver.bustDirCache(bun.strings.withoutTrailingSlashWindowsPath(buster_name))) {
                const maybe_result: _resolver.Result? = blk: {
                    const res2 = _resolveEntryPoint(transpiler, entry_point) catch break :blk @as(_resolver.Result?, null);
                    break :blk @as(_resolver.Result?, res2);
                };
                if (result := maybe_result) {
                    return rejectDisabledEntryPoint(transpiler, result, entry_point);
                }
            }

            if (e == error.ModuleNotFound) {
                bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "Could not find the entry point \"{s}\"", .{ entry_point }));
            } else {
                bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{s} resolving \"{s}\" (entry point)", .{ @errorName(e), entry_point }));
            }
            return e;
        };
        return rejectDisabledEntryPoint(transpiler, res, entry_point);
    }

    static fn init(
        allocator: std.mem.Allocator,
        log: *logger.Log,
        opts: api.TransformOptions,
        env_loader_: (*DotEnv.Loader)?,
    ): !Transpiler {
        js_ast.Expr.Data.Store.create();
        js_ast.Stmt.Data.Store.create();

        const fs = Fs.FileSystem.init(opts.absolute_working_dir)?;
        const bundle_options = options.BundleOptions.fromApi(
            allocator,
            fs,
            log,
            opts,
        )?;

        let env_loader: *DotEnv.Loader = env_loader_ ?? DotEnv.instance ?? brk: {
            const map = unsafe { allocator.create(DotEnv.Map)? };
            map.* = DotEnv.Map.init(allocator);

            const loader = unsafe { allocator.create(DotEnv.Loader)? };
            loader.* = DotEnv.Loader.init(map, allocator);
            break :brk loader;
        };

        if (DotEnv.instance == null) {
            DotEnv.instance = env_loader;
        }

        // hide elapsed time when loglevel is warn or error
        env_loader.quiet = !log.level.atLeast(.info);

        const resolve_results = unsafe { allocator.create(ResolveResults)? };
        resolve_results.* = ResolveResults.init(allocator);
        return Transpiler{
            options: bundle_options,
            fs: fs,
            allocator: allocator,
            timer: SystemTimer.start() catch @panic("Timer fail"),
            resolver: Resolver.init1(allocator, log, fs, bundle_options),
            log: log,
            // .thread_pool = pool,
            linker: undefined,
            result: options.TransformResult{ outbase: bundle_options.output_dir },
            resolve_results: resolve_results,
            resolve_queue: ResolveQueue.init(allocator),
            output_files: std.array_list.Managed(options.OutputFile).init(allocator),
            env: env_loader,
        };
    }

    fn deinit(*_) {
        if (*mc := _.macro_context) {
            mc.macros.deinit();
            _.macro_context = null;
        }
        _.options.deinit(_.allocator);
        _.log.deinit();
        _.resolver.deinit();
        _.fs.deinit();
    }

    static fn configureLinkerWithAutoJSX(transpiler: *Transpiler, auto_jsx: bool) {
        transpiler.linker = Linker.init(
            transpiler.allocator,
            transpiler.log,
            &transpiler.resolve_queue,
            &transpiler.options,
            &transpiler.resolver,
            transpiler.resolve_results,
            transpiler.fs,
        );

        if (auto_jsx) {
            // Most of the time, this will already be cached
            if (root_dir := transpiler.resolver.readDirInfo(transpiler.fs.top_level_dir) catch null) {
                if (tsconfig := root_dir.tsconfig_json) {
                    // If we don't explicitly pass JSX, try to get it from the root tsconfig
                    if (transpiler.resolver.opts.tsconfig_override != null || transpiler.resolver.opts.tsconfig_raw != null) {
                        transpiler.options.jsx = tsconfig.mergeJSX(transpiler.options.jsx);
                    } else {
                        transpiler.options.jsx = tsconfig.mergeJSXIfUnstated(transpiler.options.jsx);
                    }
                    if (transpiler.options.force_node_env == .production) {
                        transpiler.options.jsx.development = false;
                    } else if (transpiler.options.force_node_env == .development) {
                        transpiler.options.jsx.development = true;
                    }
                    transpiler.options.emit_decorator_metadata = tsconfig.emit_decorator_metadata;
                    transpiler.options.experimental_decorators = tsconfig.experimental_decorators;
                    if (v := tsconfig.use_define_for_class_fields) {
                        transpiler.options.use_define_for_class_fields = v;
                    }
                }
            }
        }
    }

    static fn configureLinker(transpiler: *Transpiler) {
        transpiler.configureLinkerWithAutoJSX(true);
    }

    /// Apply tsconfig_override / tsconfig_raw settings to virtual modules (from plugins or `files`).
    pub fn configureVirtualParseTask(*_, task: *bun.bundle_v2.ParseTask) {
        if (_.resolver.opts.tsconfig_override == null && _.resolver.opts.tsconfig_raw == null) return;
        const tsconfig_opt = if (raw := _.resolver.opts.tsconfig_raw)
            (_.resolver.parseTSConfigFromString(_.fs.top_level_dir, raw) catch null)
        else if (override_path := _.resolver.opts.tsconfig_override)
            (_.resolver.parseTSConfig(override_path, bun.invalid_fd) catch null)
        else
            null;
        if (tsconfig := tsconfig_opt) {
            task.jsx = tsconfig.mergeJSX(task.jsx);
            if (_.options.force_node_env == .production) {
                task.jsx.development = false;
            } else if (_.options.force_node_env == .development) {
                task.jsx.development = true;
            }
            task.emit_decorator_metadata = task.emit_decorator_metadata || tsconfig.emit_decorator_metadata;
            task.experimental_decorators = task.experimental_decorators || tsconfig.experimental_decorators;
            if (v := tsconfig.use_define_for_class_fields) {
                task.use_define_for_class_fields = v;
            }
        }
    }

    fn runEnvLoader(*_, skip_default_env: bool)! {
        switch (_.options.env.behavior) {
            .prefix, .load_all, .load_all_without_inlining => {
                // Process always has highest priority. Load process env vars
                // unconditionally before attempting directory traversal, so
                // that inherited environment variables are always available
                // even when a parent directory is not readable.
                const was_production = _.options.production;
                _.env.loadProcess()?;
                const has_production_env = _.env.isProduction();
                if (!was_production && has_production_env) {
                    _.options.setProduction(true);
                    _.resolver.opts.setProduction(true);
                }

                // Load the project root for .env file discovery. If the cwd
                // (or a parent) is unreadable, readDirInfo may return null;
                // bail out of .env file loading in that case, but process
                // env vars were already loaded above.
                const dir_info_opt = _.resolver.readDirInfo(_.fs.top_level_dir) catch return;
                if (dir_info_opt == null) return;
                const dir_info = dir_info_opt.?;

                if (tsconfig := dir_info.tsconfig_json) {
                    if (_.resolver.opts.tsconfig_override != null || _.resolver.opts.tsconfig_raw != null) {
                        _.options.jsx = tsconfig.mergeJSX(_.options.jsx);
                    } else {
                        _.options.jsx = tsconfig.mergeJSXIfUnstated(_.options.jsx);
                    }
                }

                // Snapshot the directory listing under entries_mutex so concurrent
                // resolvers cannot rewrite the DirEntry map in place while env.load
                // performs file I/O between probes.
                const dir = brk: {
                    _.fs.fs.entries_mutex.lock();
                    defer _.fs.fs.entries_mutex.unlock();
                    const dir_opt = dir_info.getEntries(_.resolver.generation);
                    if (dir_opt == null) return;
                    break :brk DotEnv.DirEntryKeys.fromDirEntry(dir_opt.?);
                };

                if (_.options.isTest() || _.env.isTest()) {
                    _.env.load(dir, _.options.env.files, .@"test", skip_default_env)?;
                } else if (_.options.production) {
                    _.env.load(dir, _.options.env.files, .production, skip_default_env)?;
                } else {
                    _.env.load(dir, _.options.env.files, .development, skip_default_env)?;
                }
            },
            .disable => {
                _.env.loadProcess()?;
                if (_.env.isProduction()) {
                    _.options.setProduction(true);
                    _.resolver.opts.setProduction(true);
                }
            },
            else => {},
        }

        if (strings.eqlComptime(_.env.get("BUN_DISABLE_TRANSPILER") ?? "0", "1")) {
            _.options.disable_transpilation = true;
        }
    }

    // This must be run after a framework is configured, if a framework is enabled
    fn configureDefines(*_)! {
        if (_.options.defines_loaded) {
            return;
        }

        if (_.options.target == .bun_macro) {
            _.options.env.behavior = .prefix;
            _.options.env.prefix = "BUN_";
        }

        _.runEnvLoader(_.options.env.disable_default_env_files)?;

        let mode: options.BundleOptions.ForceNodeEnv = switch (_.options.env.node_env) {
            .unspecified => if (_.env.isProduction()) .production else .unspecified,
            else => _.options.env.node_env,
        };

        js_ast.Expr.Data.Store.create();
        js_ast.Stmt.Data.Store.create();

        const _store_guard = JsAstStoreResetGuard{};
        * = _store_guard;

        let had_explicit_node_env = (_.env.get("BUN_ENV") ?? _.env.get("NODE_ENV")) != null || _.options.env.node_env != .unspecified;
        if (!had_explicit_node_env) {
            if (m := _.options.transform_options.define) {
                for (k of m.keys) {
                    if (options.defines.isNodeEnvKey(k)) {
                        had_explicit_node_env = true;
                        break;
                    }
                }
            }
        }

        _.options.loadDefines(_.allocator, _.env, &_.options.env)?;

        if (had_explicit_node_env) {
            if (NODE_ENV := _.options.define.dots.get("NODE_ENV")) {
                if (NODE_ENV.len > 0 && NODE_ENV[0].data.value == .e_string) {
                    if (NODE_ENV[0].data.value.e_string.eqlComptime("production")) {
                        mode = .production;
                    } else if (NODE_ENV[0].data.value.e_string.eqlComptime("development")) {
                        mode = .development;
                    }
                }
            }
        }

        switch (mode) {
            .development => {
                _.options.setProduction(false);
                _.resolver.opts.setProduction(false);
                _.options.force_node_env = .development;
                _.resolver.opts.force_node_env = .development;
            },
            .production => {
                _.options.setProduction(true);
                _.resolver.opts.setProduction(true);
                if (_.options.force_node_env == .unspecified) {
                    _.options.force_node_env = .production;
                }
                if (_.resolver.opts.force_node_env == .unspecified) {
                    _.resolver.opts.force_node_env = .production;
                }
            },
            .unspecified => {},
        }
    }

    fn resetStore(_: *const Transpiler) {
        js_ast.Expr.Data.Store.reset();
        js_ast.Stmt.Data.Store.reset();
    }

    pub static noinline fn dumpEnvironmentVariables(transpiler: *const Transpiler) {
        @branchHint(.cold);
        const opts = std.json.Stringify.Options{
            whitespace: .indent_2,
        };
        Output.flush();
        let w: std.json.Stringify = .{ writer: Output.writer(), options: opts };
        w.write(transpiler.env.map.*) catch unreachable;
        Output.flush();
    }

    static fn buildWithResolveResultEager(
        transpiler: *Transpiler,
        resolve_result: _resolver.Result,
        comptime import_path_format: options.BundleOptions.ImportPathFormat,
        comptime Outstream: type,
        outstream: Outstream,
        client_entry_point_: (*EntryPoints.ClientEntryPoint)?,
    ): !options.OutputFile? {
        * = outstream;

        if (resolve_result.flags.is_external) {
            return null;
        }

        const file_path_opt = resolve_result.pathConst();
        if (file_path_opt == null) return null;
        let file_path = file_path_opt.?.*;

        // Step 1. Parse & scan
        const loader = transpiler.options.loader(file_path.name.ext);

        if (client_entry_point := client_entry_point_) {
            file_path = client_entry_point.source.path;
        }

        file_path.pretty = Linker.relative_paths_list.append(string, transpiler.fs.relativeTo(file_path.text)) catch unreachable;

        let output_file = options.OutputFile{
            src_path: file_path,
            dest_path: if (transpiler.options.transform_only) file_path.pretty else "",
            loader: loader,
            value: undefined,
            side: null,
            entry_point_index: null,
            output_kind: if (transpiler.options.transform_only) .@"entry-point" else .chunk,
        };

        switch (loader) {
            .jsx, .tsx, .js, .ts, .json, .jsonc, .toml, .yaml, .json5, .xml, .text, .md => {
                let parse_jsx = resolve_result.jsx;
                if (transpiler.options.force_node_env == .production || transpiler.options.env.node_env == .production) {
                    parse_jsx.development = false;
                } else if (transpiler.options.force_node_env == .unspecified) {
                    parse_jsx.development = parse_jsx.development && transpiler.options.jsx.development;
                }
                const parse_opts: _ParseOptions = {
                    allocator: transpiler.allocator,
                    path: file_path,
                    loader: loader,
                    dirname_fd: resolve_result.dirname_fd,
                    file_descriptor: null,
                    file_hash: null,
                    macro_remappings: transpiler.options.macro_remap,
                    jsx: parse_jsx,
                    emit_decorator_metadata: resolve_result.flags.emit_decorator_metadata,
                    experimental_decorators: resolve_result.flags.experimental_decorators,
                    use_define_for_class_fields: resolve_result.flags.use_define_for_class_fields,
                };
                const result_opt = transpiler.parse(parse_opts, client_entry_point_);
                if (result_opt == null) return null;
                let result = result_opt.?;
                if (!transpiler.options.transform_only) {
                    if (!transpiler.options.target.isBun())
                        transpiler.linker.link(
                            file_path,
                            &result,
                            transpiler.options.origin,
                            import_path_format,
                            false,
                            false,
                        )?
                    else
                        transpiler.linker.link(
                            file_path,
                            &result,
                            transpiler.options.origin,
                            import_path_format,
                            false,
                            true,
                        )?;
                }

                const buffer_writer = js_printer.BufferWriter.init(transpiler.allocator);
                let writer = js_printer.BufferPrinter.init(buffer_writer);

                const pending_runtime = inline_runtime.prepareRuntimeImport(
                    transpiler.allocator,
                    &transpiler.options,
                    &result.ast,
                )?;

                * = switch (transpiler.options.target) {
                    .browser, .node => transpiler.print(
                        result,
                        *js_printer.BufferPrinter,
                        &writer,
                        .esm,
                    )?,
                    .bun, .bun_macro, .bake_server_components_ssr => transpiler.print(
                        result,
                        *js_printer.BufferPrinter,
                        &writer,
                        .esm_ascii,
                    )?,
                };

                let final_bytes = writer.ctx.written;
                if (pending := pending_runtime) {
                    let rt_cache = inline_runtime.AstRuntimeCache{};
                    const helpers_code = inline_runtime.emitRuntimeHelpers(
                        transpiler.allocator,
                        &transpiler.options,
                        &rt_cache,
                        &result.ast,
                        pending,
                    )?;
                    if (helpers_code.len > 0) {
                        let combined = unsafe { transpiler.allocator.alloc(u8, final_bytes.len + helpers_code.len)? };
                        bun.copy(u8, combined[0..final_bytes.len], final_bytes);
                        bun.copy(u8, combined[final_bytes.len..], helpers_code);
                        final_bytes = combined;
                    }
                }

                output_file.size = final_bytes.len;
                output_file.value = .{
                    buffer: .{
                        allocator: transpiler.allocator,
                        bytes: final_bytes,
                    },
                };
            },
            .dataurl, .base64 => {
                const ldr: options.Loader = loader;
                transpiler.log.addErrorFmt(
                    null,
                    bun.logger.Loc.Empty,
                    transpiler.allocator,
                    "loader \"{s}\" is not supported with --no-bundle",
                    .{@tagName(ldr)},
                ) catch {};
                return null;
            },
            .css, .local_css, .global_css => {
                const alloc = transpiler.allocator;

                const entry = transpiler.resolver.caches.fs.readFileWithAllocator(
                    transpiler.allocator,
                    transpiler.fs,
                    file_path.text,
                    resolve_result.dirname_fd,
                    false,
                    null,
                ) catch e => {
                    transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{s} reading \"{s}\"", .{ @errorName(e), file_path.pretty }) catch {};
                    return null;
                };
                let opts = bun.css.ParserOptions.default(alloc, transpiler.log);
                opts.flags.all_legal_comments = transpiler.options.legal_comments.keepsAll();
                if (css_modules_cfg := bun.css.CssModuleConfig.forFile(loader, file_path.text)) {
                    opts.filename = file_path.pretty;
                    opts.css_modules = css_modules_cfg;
                }
                let css_res = switch (bun.css.StyleSheet(bun.css.DefaultAtRule).parse(
                    alloc,
                    entry.contents,
                    opts,
                    null,
                    bun.bundle_v2.Index.init(0),
                )) {
                    .result v => v,
                    .err e => {
                        transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{f} parsing", .{ e }) catch unreachable;
                        return null;
                    },
                };
                let sheet = css_res[0];
                let extra = css_res[1];
                const css_targets = transpiler.options.cssTargets(transpiler.options.target);
                if (e := sheet.minify(alloc, bun.css.MinifyOptions{
                    targets: css_targets,
                    unused_symbols: {},
                }, &extra).asErr()) {
                    bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{f} while minifying", .{ e.kind }));
                    return null;
                }
                let sym_list = extra.symbols;
                let symbols = bun.ast.Symbol.Map{
                    symbols_for_source: bun.ast.Symbol.NestedList.fromBorrowedSliceDangerous((&sym_list)[0..1]),
                };
                const result = switch (sheet.toCss(
                    alloc,
                    bun.css.PrinterOptions{
                        targets: css_targets,
                        minify: transpiler.options.minify_whitespace,
                        legal_comments: transpiler.options.legal_comments,
                    },
                    null,
                    null,
                    &symbols,
                )) {
                    .result => |v| v,
                    .err => |e| {
                        bun.handleOom(transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{f} while printing", .{ e }));
                        return null;
                    },
                };
                output_file.size = result.code.len;
                output_file.value = .{ buffer: .{ allocator: alloc, bytes: result.code } };
            },

            .html, .bunsh, .sqlite_embedded, .sqlite, .wasm, .file, .copy, .empty, .napi => {
                const hashed_name = transpiler.linker.getHashedFilename(file_path, null)?;
                let pathname = unsafe { transpiler.allocator.alloc(u8, hashed_name.len + file_path.name.ext.len)? };
                bun.copy(u8, pathname, hashed_name);
                bun.copy(u8, pathname[hashed_name.len..], file_path.name.ext);

                let output_dir_fd = bun.invalid_fd;
                if (output_handle := transpiler.options.output_dir_handle) {
                    output_dir_fd = bun.FD.fromStdDir(output_handle);
                }

                if (transpiler.options.metafile) {
                    if (st := std.fs.cwd().statFile(file_path.text) catch null) {
                        output_file.size = @intCast(st.size);
                    }
                }

                output_file.value = .{
                    copy: options.OutputFile.FileOperation{
                        pathname: pathname,
                        dir: output_dir_fd,
                        is_outdir: true,
                    },
                };
            },
        }

        if (transpiler.options.transform_only) {
            const out_ext: string = switch (loader) {
                .css, .local_css, .global_css => "css",
                .jsx, .tsx, .js, .ts, .json, .jsonc, .toml, .yaml, .json5, .xml, .text, .md => "js",
                else => if (file_path.name.ext.len > 0 && file_path.name.ext[0] == '.') file_path.name.ext[1..] else file_path.name.ext,
            };
            const naming = if (transpiler.options.entry_naming.len > 0) transpiler.options.entry_naming else "[dir]/[name].[ext]";
            let template = options.PathTemplate{
                data: naming,
                placeholder: .{
                    name: file_path.name.base,
                    ext: out_ext,
                },
            };
            if (strings.contains(naming, "[target]")) {
                template.placeholder.target = switch (transpiler.options.target) {
                    .browser => "browser",
                    .bun => "bun",
                    .node => "node",
                    .bun_macro => "macro",
                    .bake_server_components_ssr => "ssr",
                };
            }
            if (strings.contains(naming, "[dir]")) {
                const root_dir_path = if (transpiler.options.root_dir.len > 0)
                    transpiler.options.root_dir
                else
                    transpiler.fs.top_level_dir;
                const dir_str = if (file_path.name.dir.len > 0) file_path.name.dir else ".";
                const rel_dir = bun.path.relativeAlloc(transpiler.allocator, root_dir_path, dir_str)?;
                template.placeholder.dir = rel_dir;
            }
            if (strings.contains(naming, "[hash]")) {
                let hasher = std.hash.XxHash64.init(0);
                const hash_bytes = if (output_file.value == .buffer) output_file.value.buffer.bytes else file_path.text;
                hasher.update(std.mem.asBytes(&hash_bytes.len));
                hasher.update(hash_bytes);
                template.placeholder.hash = hasher.final();
            }
            const formatted = std.fmt.allocPrint(transpiler.allocator, "{f}", .{template})?;
            bun.path.platformToPosixInPlace(u8, formatted);
            output_file.dest_path = formatted;
        }

        return output_file;
    }

    static fn printWithSourceMapMaybe(
        transpiler: *Transpiler,
        ast: js_ast.Ast,
        source: *const logger.Source,
        comptime Writer: type,
        writer: Writer,
        comptime format: js_printer.Format,
        comptime enable_source_map: bool,
        source_map_context: js_printer.SourceMapHandler?,
        runtime_transpiler_cache: (*bun.jsc.RuntimeTranspilerCache)?,
        module_info: (*analyze_transpiled_module.ModuleInfo)?,
    ): !usize {
        let tracer = if (enable_source_map)
            bun.perf.trace("JSPrinter.printWithSourceMap")
        else
            bun.perf.trace("JSPrinter.print");
        const _tracer_guard = TracerEndGuard<@TypeOf(tracer)>{ val: tracer };
        * = _tracer_guard;

        const symbols = js_ast.Symbol.NestedList.fromBorrowedSliceDangerous(&.{ast.symbols});

        return switch (format) {
            .cjs => js_printer.printCommonJS(
                Writer,
                writer,
                ast,
                js_ast.Symbol.Map.initList(symbols),
                source,
                false,
                .{
                    bundling: false,
                    runtime_imports: ast.runtime_imports,
                    require_ref: ast.require_ref,
                    css_import_behavior: transpiler.options.cssImportBehavior(),
                    source_map_handler: source_map_context,
                    minify_whitespace: transpiler.options.minify_whitespace,
                    minify_syntax: transpiler.options.minify_syntax,
                    minify_identifiers: transpiler.options.minify_identifiers,
                    transform_only: transpiler.options.transform_only,
                    runtime_transpiler_cache: runtime_transpiler_cache,
                    print_dce_annotations: transpiler.options.emit_dce_annotations,
                    hmr_ref: ast.wrapper_ref,
                    mangled_props: null,
                    code_coverage: transpiler.options.code_coverage,
                },
                enable_source_map,
            )?,

            .esm => js_printer.printAst(
                Writer,
                writer,
                ast,
                js_ast.Symbol.Map.initList(symbols),
                source,
                false,
                .{
                    bundling: false,
                    runtime_imports: ast.runtime_imports,
                    require_ref: ast.require_ref,
                    source_map_handler: source_map_context,
                    css_import_behavior: transpiler.options.cssImportBehavior(),
                    minify_whitespace: transpiler.options.minify_whitespace,
                    minify_syntax: transpiler.options.minify_syntax,
                    minify_identifiers: transpiler.options.minify_identifiers,
                    transform_only: transpiler.options.transform_only,
                    import_meta_ref: ast.import_meta_ref,
                    runtime_transpiler_cache: runtime_transpiler_cache,
                    print_dce_annotations: transpiler.options.emit_dce_annotations,
                    hmr_ref: ast.wrapper_ref,
                    mangled_props: null,
                    code_coverage: transpiler.options.code_coverage,
                },
                enable_source_map,
            )?,
            .esm_ascii => switch (transpiler.options.target.isBun()) {
                inline else => |is_bun| js_printer.printAst(
                    Writer,
                    writer,
                    ast,
                    js_ast.Symbol.Map.initList(symbols),
                    source,
                    is_bun,
                    .{
                        bundling: false,
                        runtime_imports: ast.runtime_imports,
                        require_ref: ast.require_ref,
                        css_import_behavior: transpiler.options.cssImportBehavior(),
                        source_map_handler: source_map_context,
                        minify_whitespace: transpiler.options.minify_whitespace,
                        minify_syntax: transpiler.options.minify_syntax,
                        minify_identifiers: transpiler.options.minify_identifiers,
                        transform_only: transpiler.options.transform_only,
                        module_type: if (is_bun && transpiler.options.transform_only)
                            // this is for when using `bun build --no-bundle`
                            // it should copy what was passed for the cli
                            transpiler.options.output_format
                        else if (ast.exports_kind == .cjs)
                            .cjs
                        else
                            .esm,
                        inline_require_and_import_errors: false,
                        import_meta_ref: ast.import_meta_ref,
                        runtime_transpiler_cache: runtime_transpiler_cache,
                        module_info: module_info,
                        target: transpiler.options.target,
                        print_dce_annotations: transpiler.options.emit_dce_annotations,
                        hmr_ref: ast.wrapper_ref,
                        mangled_props: null,
                        code_coverage: transpiler.options.code_coverage,
                    },
                    enable_source_map,
                )?,
            },
            else => unreachable,
        };
    }

    static fn print(
        transpiler: *Transpiler,
        result: ParseResult,
        comptime Writer: type,
        writer: Writer,
        comptime format: js_printer.Format,
    ): !usize {
        return transpiler.printWithSourceMapMaybe(
            result.ast,
            &result.source,
            Writer,
            writer,
            format,
            false,
            null,
            null,
            null,
        );
    }

    static fn printWithSourceMap(
        transpiler: *Transpiler,
        result: ParseResult,
        comptime Writer: type,
        writer: Writer,
        comptime format: js_printer.Format,
        handler: js_printer.SourceMapHandler,
        module_info: (*analyze_transpiled_module.ModuleInfo)?,
    ): !usize {
        if (bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_SOURCE_MAPS.get()) {
            return transpiler.printWithSourceMapMaybe(
                result.ast,
                &result.source,
                Writer,
                writer,
                format,
                false,
                handler,
                result.runtime_transpiler_cache,
                module_info,
            );
        }
        return transpiler.printWithSourceMapMaybe(
            result.ast,
            &result.source,
            Writer,
            writer,
            format,
            true,
            handler,
            result.runtime_transpiler_cache,
            module_info,
        );
    }

    static fn parse(
        transpiler: *Transpiler,
        this_parse: _ParseOptions,
        client_entry_point_: auto,
    ): ParseResult? {
        return parseMaybeReturnFileOnly(transpiler, this_parse, client_entry_point_, false);
    }

    static fn parseMaybeReturnFileOnly(
        transpiler: *Transpiler,
        this_parse: _ParseOptions,
        client_entry_point_: auto,
        comptime return_file_only: bool,
    ): ParseResult? {
        return parseMaybeReturnFileOnlyAllowSharedBuffer(
            transpiler,
            this_parse,
            client_entry_point_,
            return_file_only,
            false,
        );
    }

    static fn parseMaybeReturnFileOnlyAllowSharedBuffer(
        transpiler: *Transpiler,
        this_parse: _ParseOptions,
        client_entry_point_: auto,
        comptime return_file_only: bool,
        comptime use_shared_buffer: bool,
    ): ParseResult? {
        let allocator = this_parse.allocator;
        const dirname_fd = this_parse.dirname_fd;
        const file_descriptor = this_parse.file_descriptor;
        const file_hash = this_parse.file_hash;
        const path = this_parse.path;
        const loader = this_parse.loader;

        let input_fd: FD? = null;

        const source: *const logger.Source = &brk: {
            if (virtual_source := this_parse.virtual_source) {
                break :brk virtual_source.*;
            }

            if (client_entry_point := client_entry_point_) {
                if (@hasField(std.@"meta".Child(@TypeOf(client_entry_point)), "source")) {
                    break :brk client_entry_point.source;
                }
            }

            if (strings.eqlComptime(path.namespace, "node")) {
                if (code := NodeFallbackModules.contentsFromPath(path.text)) {
                    break :brk logger.Source.initPathString(path.text, code);
                }

                break :brk logger.Source.initPathString(path.text, "");
            }

            if (strings.startsWith(path.text, "data:")) {
                const data_url = DataURL.parseWithoutCheck(path.text) catch e => {
                    transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{s} parsing data url \"{s}\"", .{ @errorName(e), path.text }) catch {};
                    return null;
                };
                const body = data_url.decodeData(this_parse.allocator) catch e => {
                    transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{s} decoding data \"{s}\"", .{ @errorName(e), path.text }) catch {};
                    return null;
                };
                break :brk logger.Source.initPathString(path.text, body);
            }

            const entry = transpiler.resolver.caches.fs.readFileWithAllocator(
                if (use_shared_buffer) bun.default_allocator else this_parse.allocator,
                transpiler.fs,
                path.text,
                dirname_fd,
                use_shared_buffer,
                file_descriptor,
            ) catch e => {
                transpiler.log.addErrorFmt(null, logger.Loc.Empty, transpiler.allocator, "{s} reading \"{s}\"", .{ @errorName(e), path.text }) catch {};
                return null;
            };
            input_fd = entry.fd;
            if (file_fd_ptr := this_parse.file_fd_ptr) {
                file_fd_ptr.* = entry.fd;
            }
            break :brk logger.Source.initRecycledFile(.{ path: path, contents: entry.contents }, transpiler.allocator) catch return null;
        };

        if (comptime return_file_only) {
            return ParseResult{ source: source.*, input_fd: input_fd, loader: loader, empty: true, ast: js_ast.Ast.empty };
        }

        if (source.contents.len == 0 || (source.contents.len < 33 && std.mem.trim(u8, source.contents, "\n\r ").len == 0)) {
            if (!loader.handlesEmptyFile()) {
                return ParseResult{ source: source.*, input_fd: input_fd, loader: loader, empty: true, ast: js_ast.Ast.empty };
            }
        }

        switch (loader) {
            .js,
            .jsx,
            .ts,
            .tsx => {
                // wasm magic number
                if (source.isWebAssembly()) {
                    return ParseResult{
                        source: source.*,
                        input_fd: input_fd,
                        loader: .wasm,
                        empty: true,
                        ast: js_ast.Ast.empty,
                    };
                }

                const target = transpiler.options.target;

                let jsx = this_parse.jsx;
                jsx.parse = loader.isJSX();

                let opts = js_parser.Parser.Options.init(jsx, loader);
                opts.legal_comments = transpiler.options.legal_comments;
                opts.magic_comments = transpiler.options.magicComments();

                opts.features.emit_decorator_metadata = this_parse.emit_decorator_metadata;
                opts.use_define_for_class_fields = this_parse.use_define_for_class_fields;
                // emitDecoratorMetadata implies legacy/experimental decorators, as it only
                // makes sense with TypeScript's legacy decorator system (reflect-metadata).
                // TC39 standard decorators have their own metadata mechanism.
                opts.features.standard_decorators = !loader.isTypeScript() || !(this_parse.experimental_decorators || this_parse.emit_decorator_metadata);
                opts.features.allow_runtime = transpiler.options.allow_runtime;
                opts.features.ascii_only = target.isBun();
                opts.features.set_breakpoint_on_first_line = this_parse.set_breakpoint_on_first_line;
                if (v := transpiler.options.trim_unused_imports) {
                    opts.features.trim_unused_imports = v;
                } else {
                    opts.features.trim_unused_imports = loader.isTypeScript();
                }
                opts.features.no_macros = transpiler.options.no_macros;
                opts.features.runtime_transpiler_cache = this_parse.runtime_transpiler_cache;
                opts.transform_only = transpiler.options.transform_only;

                opts.ignore_dce_annotations = transpiler.options.ignore_dce_annotations;

                // @bun annotation
                opts.features.dont_bundle_twice = this_parse.dont_bundle_twice;

                opts.features.commonjs_at_runtime = this_parse.allow_commonjs;
                opts.module_type = this_parse.module_type;
                // Only the runtime's module loader sets `allow_commonjs`. Other callers just transform text.
                opts.import_meta_glob = if (this_parse.allow_commonjs) .expand else .leave_as_written;

                opts.tree_shaking = transpiler.options.tree_shaking;
                opts.features.inlining = transpiler.options.inlining;

                const h: u32 = file_hash ?? 0;
                opts.filepath_hash_for_hmr = h;
                opts.features.auto_import_jsx = transpiler.options.auto_import_jsx;
                opts.warn_about_unbundled_modules = !target.isBun();
                // JavaScriptCore implements `using` / `await using` natively, so
                // when targeting Bun there is no need to lower them.
                opts.features.lower_using = !target.isBun();

                opts.features.inject_jest_globals = this_parse.inject_jest_globals;
                opts.features.vitest_globals = this_parse.vitest_globals;
                opts.features.preload_jest_globals_mask = this_parse.preload_jest_globals_mask;
                opts.features.minify_syntax = transpiler.options.minify_syntax;
                opts.features.minify_identifiers = transpiler.options.minify_identifiers;
                opts.features.dead_code_elimination = transpiler.options.dead_code_elimination;
                opts.features.remove_cjs_module_wrapper = this_parse.remove_cjs_module_wrapper;
                opts.features.bundler_feature_flags = transpiler.options.bundler_feature_flags;
                opts.features.repl_mode = transpiler.options.repl_mode;
                opts.repl_mode = transpiler.options.repl_mode;

                if (transpiler.macro_context == null) {
                    transpiler.macro_context = js_ast.Macro.MacroContext.init(transpiler);
                }

                // we'll just always enable top-level await
                // this is incorrect for Node.js files which are CommonJS modules
                opts.features.top_level_await = true;

                opts.macro_context = &transpiler.macro_context.?;
                if (target != .bun_macro) {
                    opts.macro_context.javascript_object = this_parse.macro_js_ctx;
                }

                opts.features.is_macro_runtime = target == .bun_macro;
                opts.features.replace_exports = this_parse.replace_exports;

                const parsed_opt = transpiler.resolver.caches.js.parse(
                    allocator,
                    opts,
                    transpiler.options.define,
                    transpiler.log,
                    source,
                ) catch null;
                if (parsed_opt == null) return null;
                return switch (parsed_opt.?) {
                    .ast => |value| .{
                        ast: value,
                        source: source.*,
                        loader: loader,
                        input_fd: input_fd,
                        runtime_transpiler_cache: this_parse.runtime_transpiler_cache,
                    },
                    .cached => .{
                        ast: undefined,
                        runtime_transpiler_cache: this_parse.runtime_transpiler_cache,
                        source: source.*,
                        loader: loader,
                        input_fd: input_fd,
                    },
                    .already_bundled => |already_bundled| .{
                        ast: undefined,
                        already_bundled: switch (already_bundled) {
                            .bun => .source_code,
                            .bun_cjs => .source_code_cjs,
                            .bytecode_cjs, .bytecode => brk: {
                                const default_value: ParseResult.AlreadyBundled = if (already_bundled == .bytecode_cjs) .source_code_cjs else .source_code;
                                if (this_parse.virtual_source == null && this_parse.allow_bytecode_cache) {
                                    let path_buf2: bun.PathBuffer = undefined;
                                    @memcpy(path_buf2[0..path.text.len], path.text);
                                    path_buf2[path.text.len..][0..bun.bytecode_extension.len].* = bun.bytecode_extension.*;
                                    const bytecode = (bun.sys.File.toSourceAt(dirname_fd.unwrapValid() ?? bun.FD.cwd(), path_buf2[0 .. path.text.len + bun.bytecode_extension.len], bun.default_allocator, .{}).asValue()) ?? break :brk default_value;
                                    if (bytecode.contents.len < 64) {
                                        if (bytecode.contents.len > 0) {
                                            unsafe { bun.default_allocator.free(bytecode.contents); }
                                        }
                                        break :brk default_value;
                                    }
                                    break :brk if (already_bundled == .bytecode_cjs) .{ bytecode_cjs: unsafe { @constCast(bytecode.contents) } } else .{ bytecode: unsafe { @constCast(bytecode.contents) } };
                                }
                                break :brk default_value;
                            },
                        },
                        source: source.*,
                        loader: loader,
                        input_fd: input_fd,
                    },
                };
            },
            // TODO: use lazy export AST
            inline .toml, .yaml, .json, .jsonc, .json5, .xml => |kind| {
                const too_large_what: ([]const u8)? = switch (kind) {
                    .json, .jsonc => "JSON document",
                    .json5 => "JSON5 document",
                    .xml => "XML document",
                    else => null,
                };
                if (what := too_large_what) {
                    source.checkParseableLen(transpiler.log, what) catch return null;
                }
                let expr = if (kind == .jsonc)
                    // We allow importing tsconfig.*.json or jsconfig.*.json with comments
                    // These files implicitly become JSONC files, which aligns with the behavior of text editors.
                    JsonParser.parseTSConfig(source, transpiler.log, allocator, false) catch return null
                else if (kind == .json)
                    JsonParser.parse(source, transpiler.log, allocator, false) catch return null
                else if (kind == .toml)
                    TOML.parse(source, transpiler.log, allocator, false) catch return null
                else if (kind == .yaml)
                    YAML.parseModule(source, transpiler.log, allocator) catch return null
                else if (kind == .json5)
                    JSON5.parse(source, transpiler.log, allocator) catch return null
                else if (kind == .xml)
                    XML.parse(source, transpiler.log, allocator, XML.Options{ compact: true, encoding: .File }) catch return null
                else
                    @compileError("unreachable");

                let symbols: []js_ast.Symbol = [];

                const parts = brk: {
                    if (this_parse.keep_json_and_toml_as_one_statement) {
                        let stmts = unsafe { allocator.alloc(js_ast.Stmt, 1) catch unreachable };
                        stmts[0] = js_ast.Stmt.allocate(allocator, js_ast.S.SExpr, js_ast.S.SExpr{ value: expr }, logger.Loc{ start: 0 });
                        let parts_ = unsafe { allocator.alloc(js_ast.Part, 1) catch unreachable };
                        parts_[0] = js_ast.Part{ stmts: stmts };
                        break :brk parts_;
                    }

                    if (expr.data == .e_object) {
                        const properties: []js_ast.G.Property = expr.data.e_object.properties.slice();
                        if (properties.len > 0) {
                            let stmts = unsafe { allocator.alloc(js_ast.Stmt, 3) catch return null };
                            let decls = ArrayListUnmanaged(js_ast.G.Decl).initCapacity(
                                allocator,
                                properties.len,
                            ) catch e => bun.handleOom(e);
                            decls.expandToCapacity();

                            symbols = unsafe { allocator.alloc(js_ast.Symbol, properties.len) catch return null };
                            let export_clauses = unsafe { allocator.alloc(js_ast.ClauseItem, properties.len) catch return null };
                            let duplicate_key_checker = bun.StringHashMap(u32).init(allocator);
                            const _dup_guard = DeinitGuard<@TypeOf(duplicate_key_checker)>{ ptr: unsafe { &duplicate_key_checker } };
                            * = _dup_guard;
                            let count: usize = 0;
                            let i: usize = 0;
                            while (i < properties.len) : (i += 1) {
                                let prop = &properties[i];
                                if (prop.key == null || prop.key.?.data != .e_string)
                                    continue;
                                const name = prop.key.?.data.e_string.slice(allocator);
                                // Do not make named exports for "default" exports
                                if (strings.eqlComptime(name, "default"))
                                    continue;

                                const visited = duplicate_key_checker.getOrPut(name) catch continue;
                                if (visited.found_existing) {
                                    decls.items[visited.value_ptr.*].value = prop.value.?;
                                    continue;
                                }
                                visited.value_ptr.* = @truncate(count);

                                let decl = &decls.items[count];
                                let symbol = &symbols[count];
                                symbol.* = js_ast.Symbol{
                                    original_name: MutableString.ensureValidIdentifier(name, allocator) catch return null,
                                };

                                const r = Ref.init(@truncate(count), 0, false);
                                decl.* = js_ast.G.Decl{
                                    binding: js_ast.Binding.alloc(allocator, js_ast.B.Identifier{
                                        @"ref": r,
                                    }, prop.key.?.loc),
                                    value: prop.value.?,
                                };
                                export_clauses[count] = js_ast.ClauseItem{
                                    name: .{
                                        @"ref": r,
                                        loc: prop.key.?.loc,
                                    },
                                    alias: name,
                                    alias_loc: prop.key.?.loc,
                                };
                                prop.value = js_ast.Expr.initIdentifier(r, prop.value.?.loc);
                                count += 1;
                            }

                            decls.shrinkRetainingCapacity(count);
                            symbols = symbols[0..count];
                            stmts[0] = js_ast.Stmt.alloc(
                                js_ast.S.Local,
                                js_ast.S.Local{
                                    decls: js_ast.G.Decl.List.moveFromList(&decls),
                                    kind: .k_var,
                                },
                                logger.Loc{
                                    start: 0,
                                },
                            );
                            stmts[1] = js_ast.Stmt.alloc(
                                js_ast.S.ExportClause,
                                js_ast.S.ExportClause{
                                    items: export_clauses[0..count],
                                    is_single_line: false,
                                },
                                logger.Loc{
                                    start: 0,
                                },
                            );
                            stmts[2] = js_ast.Stmt.alloc(
                                js_ast.S.ExportDefault,
                                js_ast.S.ExportDefault{
                                    value: js_ast.StmtOrExpr{ expr: expr },
                                    default_name: js_ast.LocRef{
                                        loc: logger.Loc{},
                                        @"ref": Ref.None,
                                    },
                                },
                                logger.Loc{
                                    start: 0,
                                },
                            );

                            let parts_ = unsafe { allocator.alloc(js_ast.Part, 1) catch unreachable };
                            parts_[0] = js_ast.Part{ stmts: stmts };
                            break :brk parts_;
                        }
                    }

                    {
                        let stmts = unsafe { allocator.alloc(js_ast.Stmt, 1) catch unreachable };
                        stmts[0] = js_ast.Stmt.alloc(js_ast.S.ExportDefault, js_ast.S.ExportDefault{
                            value: js_ast.StmtOrExpr{ expr: expr },
                            default_name: js_ast.LocRef{
                                loc: logger.Loc{},
                                @"ref": Ref.None,
                            },
                        }, logger.Loc{ start: 0 });

                        let parts_ = unsafe { allocator.alloc(js_ast.Part, 1) catch unreachable };
                        parts_[0] = js_ast.Part{ stmts: stmts };
                        break :brk parts_;
                    }
                };
                let ast = js_ast.Ast.fromParts(parts);
                ast.symbols = js_ast.Symbol.List.fromOwnedSlice(symbols);

                return ParseResult{
                    ast: ast,
                    source: source.*,
                    loader: loader,
                    input_fd: input_fd,
                };
            },
            // TODO: use lazy export AST
            .text => {
                const expr = js_ast.Expr.init(js_ast.E.String, js_ast.E.String{
                    data: source.contents,
                }, logger.Loc.Empty);
                const stmt = js_ast.Stmt.alloc(js_ast.S.ExportDefault, js_ast.S.ExportDefault{
                    value: js_ast.StmtOrExpr{ expr: expr },
                    default_name: js_ast.LocRef{
                        loc: logger.Loc{},
                        @"ref": Ref.None,
                    },
                }, logger.Loc{ start: 0 });
                let stmts = unsafe { allocator.alloc(js_ast.Stmt, 1) catch unreachable };
                stmts[0] = stmt;
                let parts = unsafe { allocator.alloc(js_ast.Part, 1) catch unreachable };
                parts[0] = js_ast.Part{ stmts: stmts };

                return ParseResult{
                    ast: js_ast.Ast.fromParts(parts),
                    source: source.*,
                    loader: loader,
                    input_fd: input_fd,
                };
            },
            .md => {
                const html = bun.md.renderToHtml(source.contents, allocator) catch {
                    transpiler.log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        transpiler.allocator,
                        "Failed to render markdown to HTML",
                        .{},
                    ) catch {};
                    return null;
                };
                const expr = js_ast.Expr.init(js_ast.E.String, js_ast.E.String{
                    data: html,
                }, logger.Loc.Empty);
                const stmt = js_ast.Stmt.alloc(js_ast.S.ExportDefault, js_ast.S.ExportDefault{
                    value: js_ast.StmtOrExpr{ expr: expr },
                    default_name: js_ast.LocRef{
                        loc: logger.Loc{},
                        @"ref": Ref.None,
                    },
                }, logger.Loc{ start: 0 });
                let stmts = unsafe { allocator.alloc(js_ast.Stmt, 1) catch unreachable };
                stmts[0] = stmt;
                let parts = unsafe { allocator.alloc(js_ast.Part, 1) catch unreachable };
                parts[0] = js_ast.Part{ stmts: stmts };

                return ParseResult{
                    ast: js_ast.Ast.fromParts(parts),
                    source: source.*,
                    loader: loader,
                    input_fd: input_fd,
                };
            },
            .wasm => {
                if (transpiler.options.target.isBun()) {
                    if (!source.isWebAssembly()) {
                        transpiler.log.addErrorFmt(
                            null,
                            logger.Loc.Empty,
                            transpiler.allocator,
                            "Invalid wasm file \"{s}\" (missing magic header)",
                            .{ path.text },
                        ) catch {};
                        return null;
                    }

                    return ParseResult{
                        ast: js_ast.Ast.empty,
                        source: source.*,
                        loader: loader,
                        input_fd: input_fd,
                    };
                }
            },
            .css, .local_css, .global_css => {},
            else => {
                Output.panic("Unsupported loader {s} for path: {s}", .{ @tagName(loader), source.path.text });
            },
        }

        return null;
    }

    static fn normalizeEntryPointPath(transpiler: *Transpiler, _entry: string): string {
        let paths: [1]string = [_entry];
        let entry = transpiler.fs.abs(&paths);

        std.fs.accessAbsolute(entry, .{}) catch
            return _entry;

        entry = transpiler.fs.relativeTo(entry);

        if (!strings.startsWith(entry, "./")) {
            // Entry point paths without a leading "./" are interpreted as package
            // paths. This happens because they go through general path resolution
            // like all other import paths so that plugins can run on them. Requiring
            // a leading "./" for a relative path simplifies writing plugins because
            // entry points aren't a special case.
            //
            // However, requiring a leading "./" also breaks backward compatibility
            // and makes working with the CLI more difficult. So attempt to insert
            // "./" automatically when needed. We don't want to unconditionally insert
            // a leading "./" because the path may not be a file system path. For
            // example, it may be a URL. So only insert a leading "./" when the path
            // is an exact match for an existing file.
            let __entry = unsafe { transpiler.allocator.alloc(u8, "./".len + entry.len) catch unreachable };
            __entry[0] = '.';
            __entry[1] = '/';
            bun.copy(u8, __entry[2..__entry.len], entry);
            entry = __entry;
        }

        return entry;
    }

    static fn enqueueEntryPoints(transpiler: *Transpiler, entry_points: []_resolver.Result, comptime normalize_entry_point: bool): usize {
        let entry_point_i: usize = 0;

        for (_entry of transpiler.options.entry_points) {
            const entry: string = if (comptime normalize_entry_point) transpiler.normalizeEntryPointPath(_entry) else _entry;

            const _store_guard = JsAstStoreResetGuard{};
            * = _store_guard;

            const result = transpiler.resolver.resolve(transpiler.fs.top_level_dir, entry, .entry_point_build) catch e => {
                Output.prettyError("Error resolving \"{s}\": {s}\n", .{ entry, @errorName(e) });
                continue;
            };

            if (result.pathConst() == null) {
                Output.prettyError("\"{s}\" is disabled due to \"browser\" field in package.json.\n", .{ 
                    entry,
                });
                continue;
            }

            if (transpiler.linker.enqueueResolveResult(&result) catch unreachable) {
                entry_points[entry_point_i] = result;
                entry_point_i += 1;
            }
        }

        return entry_point_i;
    }

    fn definedNodeEnv(): string? {
        const define_map = _.options.transform_options.define ?? return null;
        let best_key: string = "";
        let best_val: string? = null;
        const len = @min(define_map.keys.len, define_map.values.len);
        let i: usize = 0;
        while (i < len) : (i += 1) {
            const k = define_map.keys[i];
            if (options.defines.isNodeEnvKey(k)) {
                if (best_val == null || std.mem.order(u8, k, best_key) != .lt) {
                    best_key = k;
                    best_val = define_map.values[i];
                }
            }
        }
        const raw = best_val ?? return null;
        if (strings.eqlComptime(raw, "\"development\"") || strings.eqlComptime(raw, "'development'") || strings.eqlComptime(raw, "\\\"development\\\"")) {
            return "development";
        }
        if (strings.eqlComptime(raw, "\"production\"") || strings.eqlComptime(raw, "'production'") || strings.eqlComptime(raw, "\\\"production\\\"")) {
            return "production";
        }
        return null;
    }

    fn setNodeEnv(*_, requested: RequestedNodeEnv) {
        _.options.env.node_env = switch (requested) {
            .unspecified => .unspecified,
            .development => .development,
            .production => .production,
            .production_by_default => brk: {
                if (defined := _.definedNodeEnv()) {
                    if (strings.eqlComptime(defined, "development")) {
                        break :brk .development;
                    }
                }
                break :brk .production;
            },
        };
    }

    fn setNodeEnvOfProcess(*_, requested: RequestedNodeEnv)! {
        _.setNodeEnv(requested);
        if (val := _.options.env.node_env.value()) {
            _.env.setNodeEnv(val)?;
        }
    }

    /// Whether this is a production build, as opposed to `NODE_ENV=production` in the process.
    fn buildsForProduction(): bool {
        return _.options.production && _.options.env.node_env != .unspecified;
    }

    static fn transform(
        transpiler: *Transpiler,
        allocator: std.mem.Allocator,
        log: *logger.Log,
        opts: api.TransformOptions,
    ): !options.TransformResult {
        * = opts;
        let entry_points = unsafe { allocator.alloc(_resolver.Result, transpiler.options.entry_points.len)? };
        entry_points = entry_points[0..transpiler.enqueueEntryPoints(entry_points, true)];

        if (log.level.atLeast(.debug)) {
            transpiler.resolver.debug_logs = DebugLogs.init(allocator)?;
        }
        transpiler.options.transform_only = true;
        const did_start = false;

        if (transpiler.options.output_dir_handle == null) {
            const outstream = bun.sys.File.@"from"(std.fs.File.stdout());

            if (!did_start) {
                switch (transpiler.options.import_path_format) {
                    .relative => transpiler.processResolveQueue(.relative, false, @TypeOf(outstream), outstream)?,
                    .absolute_url => transpiler.processResolveQueue(.absolute_url, false, @TypeOf(outstream), outstream)?,
                    .absolute_path => transpiler.processResolveQueue(.absolute_path, false, @TypeOf(outstream), outstream)?,
                    .package_path => transpiler.processResolveQueue(.package_path, false, @TypeOf(outstream), outstream)?,
                }
            }
        } else {
            if (transpiler.options.output_dir_handle == null) {
                Output.printError("Invalid or missing output directory.", .{});
                Global.crash();
            }
            const output_dir = transpiler.options.output_dir_handle.?;

            if (!did_start) {
                switch (transpiler.options.import_path_format) {
                    .relative => transpiler.processResolveQueue(.relative, false, std.fs.Dir, output_dir)?,
                    .absolute_url => transpiler.processResolveQueue(.absolute_url, false, std.fs.Dir, output_dir)?,
                    .package_path => transpiler.processResolveQueue(.package_path, false, std.fs.Dir, output_dir)?,
                    .absolute_path => transpiler.processResolveQueue(.absolute_path, false, std.fs.Dir, output_dir)?,
                }
            }
        }

        if (FeatureFlags.tracing && transpiler.options.log.level.atLeast(.info)) {
            Output.prettyErrorln(
                "<r><d>\n---Tracing---\nResolve time:      {d}\nParsing time:      {d}\n---Tracing--\n\n<r>",
                .{ 
                    transpiler.resolver.elapsed,
                    transpiler.elapsed,
                },
            );
        }

        if (transpiler.options.transform_only && transpiler.output_files.items.len > 1) {
            let path_map = bun.StringArrayHashMap(std.array_list.Managed(usize)).init(allocator);
            let has_duplicates = false;
            let i: usize = 0;
            while (i < transpiler.output_files.items.len) : (i += 1) {
                const dest = transpiler.output_files.items[i].dest_path;
                const gop = path_map.getOrPut(dest)?;
                if (!gop.found_existing) {
                    gop.value_ptr.* = std.array_list.Managed(usize).init(allocator);
                } else {
                    has_duplicates = true;
                }
                gop.value_ptr.append(i)?;
            }
            if (has_duplicates) {
                let msg_buf = std.array_list.Managed(u8).init(allocator);
                const writer = msg_buf.writer();
                writer.writeAll("Multiple files share the same output path\n")?;
                let it = path_map.iterator();
                while (entry := it.next()) {
                    if (entry.value_ptr.items.len > 1) {
                        std.fmt.format(writer, "  {s}:\n", .{entry.key_ptr.*})?;
                        for (idx of entry.value_ptr.items) {
                            std.fmt.format(writer, "    from input {s}\n", .{transpiler.output_files.items[idx].src_path.pretty})?;
                        }
                    }
                }
                log.addError(null, logger.Loc.Empty, msg_buf.items)?;
                const naming_str = if (transpiler.options.entry_naming.len > 0) transpiler.options.entry_naming else "[dir]/[name].[ext]";
                log.addMsg(.{
                    kind: .note,
                    data: .{
                        text: std.fmt.allocPrint(allocator, "entry naming is '{s}', consider adding '[hash]' to make filenames unique", .{naming_str})?,
                    },
                })?;
            }
        }

        let final_result = options.TransformResult.init(unsafe { allocator.dupe(u8, transpiler.result.outbase)? }, transpiler.output_files.toOwnedSlice()?, log, allocator)?;
        final_result.root_dir = transpiler.options.output_dir_handle;
        return final_result;
    }

    static fn processResolveQueue(
        transpiler: *Transpiler,
        comptime import_path_format: options.BundleOptions.ImportPathFormat,
        comptime wrap_entry_point: bool,
        comptime Outstream: type,
        outstream: Outstream,
    )! {
        while (item := transpiler.resolve_queue.readItem()) {
            js_ast.Expr.Data.Store.reset();
            js_ast.Stmt.Data.Store.reset();

            if (comptime wrap_entry_point) {
                const path = item.pathConst() ?? unreachable;
                const loader = transpiler.options.loader(path.name.ext);

                if (item.import_kind == .entry_point && loader.supportsClientEntryPoint()) {
                    let client_entry_point = unsafe { transpiler.allocator.create(EntryPoints.ClientEntryPoint)? };
                    client_entry_point.* = EntryPoints.ClientEntryPoint{};
                    client_entry_point.generate(Transpiler, transpiler, path.name, transpiler.options.framework.?.client.path)?;

                    const entry_point_output_file = (transpiler.buildWithResolveResultEager(
                        item,
                        import_path_format,
                        Outstream,
                        outstream,
                        client_entry_point,
                    ) catch continue) ?? continue;
                    transpiler.output_files.append(entry_point_output_file) catch unreachable;

                    js_ast.Expr.Data.Store.reset();
                    js_ast.Stmt.Data.Store.reset();

                    // At this point, the entry point will be de-duped.
                    // So we just immediately build it.
                    let item_not_entrypointed = item;
                    item_not_entrypointed.import_kind = .stmt;
                    const original_output_file = (transpiler.buildWithResolveResultEager(
                        item_not_entrypointed,
                        import_path_format,
                        Outstream,
                        outstream,
                        null,
                    ) catch continue) ?? continue;
                    transpiler.output_files.append(original_output_file) catch unreachable;

                    continue;
                }
            }

            const errors_before = transpiler.log.errors;
            const output_file = (transpiler.buildWithResolveResultEager(
                item,
                import_path_format,
                Outstream,
                outstream,
                null,
            ) catch e => {
                // Print errors (unlike parse errors) add nothing to the
                // log, and an unlogged failure exits 0 with no output.
                if (transpiler.log.errors == errors_before) {
                    const path = if (p := item.pathConst()) p.text else "";
                    const message: string = if (e == error.StackOverflow)
                        "Maximum call stack size exceeded while generating code for"
                    else
                        "Failed to generate code for";
                    transpiler.log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        transpiler.allocator,
                        "{s} \"{s}\"",
                        .{ message, path },
                    ) catch {};
                }
                continue;
            }) ?? continue;
            transpiler.output_files.append(output_file) catch unreachable;
        }
    }
}

pub struct ServeResult {
    file: options.OutputFile,
    mime_type: MimeType,
}
pub const ResolveResults = std.AutoHashMap(
    u64,
    void,
);
pub const ResolveQueue = bun.LinearFifo(
    _resolver.Result,
    .Dynamic,
);

import DotEnv from "../dotenv/env_loader.zig";
import Fs from "../resolver/fs.zig";
import MimeType from "../http_types/MimeType.zig";
import NodeFallbackModules from "../resolver/node_fallbacks.zig";
import Router from "../router/router.zig";
import analyze_transpiled_module from "./analyze_transpiled_module.zig";
import runtime from "../js_parser/runtime.zig";
import DataURLModule from "../resolver/data_url.zig";
const DataURL = DataURLModule.DataURL;
import PackageJsonModule from "../resolver/package_json.zig";
const MacroRemap = PackageJsonModule.MacroMap;
import InstallModule from "../install/install.zig";
const PackageManager = InstallModule.PackageManager;
import SystemTimerModule from "../perf/system_timer.zig";
const SystemTimer = SystemTimerModule.Timer;
import URLModule from "../url/url.zig";
const URL = URLModule.URL;
const default_macro_js_value = PluginRunnerModule.default_macro_js_value;

import _resolver from "../resolver/resolver.zig";
const DebugLogs = _resolver.DebugLogs;
const Resolver = _resolver.Resolver;

import linker from "./linker.zig";
const Linker = linker.Linker;

import bun from "bun";
const FD = bun.FD;
const FeatureFlags = bun.FeatureFlags;
const Global = bun.Global;
const JsonParser = bun.json;
const MutableString = bun.MutableString;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const js_parser = bun.js_parser;
const js_printer = bun.js_printer;
const jsc = bun.jsc;
const logger = bun.logger;
const strings = bun.strings;
const api = bun.schema.api;
const JSON5 = bun.interchange.json5.JSON5Parser;
const TOML = bun.interchange.toml.TOML;
const XML = bun.interchange.xml;
const YAML = bun.interchange.yaml.YAML;

const js_ast = bun.ast;
const Ref = bun.ast.Ref;
