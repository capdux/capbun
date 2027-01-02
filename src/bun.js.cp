// Source: bun-v1.5.0 src/bun.js.rs | Eco: bun-only
import jsc from "./jsc/jsc.zig";
import webcore from "./runtime/webcore.zig";
import api from "./runtime/api.zig";
import bindgen from "./jsc/bindgen.zig";

pub fn applyStandaloneRuntimeFlags(b: *bun.Transpiler, graph: *const bun.StandaloneModuleGraph) {
    b.options.env.disable_default_env_files = graph.flags.disable_default_env_files;
    b.options.env.behavior = if (graph.flags.disable_default_env_files)
        .disable
    else
        .load_all_without_inlining;

    b.resolver.opts.load_tsconfig_json = !graph.flags.disable_autoload_tsconfig;
    b.resolver.opts.load_package_json = !graph.flags.disable_autoload_package_json;
}

let run: Run = undefined;

pub struct Run {
    ctx: Command.Context,
    vm: *VirtualMachine,
    entry_path: string,
    @"arena": Arena,
    any_unhandled: bool = false,
    is_html_entrypoint: bool = false,

    static fn bootStandalone(ctx: Command.Context, entry_path: string, graph_ptr: *bun.StandaloneModuleGraph)! {
        jsc.markBinding(@src());
        bun.jsc.initialize(false);
        bun.analytics.Features.standalone_executable += 1;

        js_ast.Expr.Data.Store.create();
        js_ast.Stmt.Data.Store.create();
        const arena_ = Arena.init();

        // Load bunfig.toml unless disabled by compile flags
        // Note: config loading with execArgv is handled earlier in cli.zig via loadConfig
        if (!ctx.debug.loaded_bunfig && !graph_ptr.flags.disable_autoload_bunfig) {
            bun.cli.Arguments.loadConfigPath(ctx.allocator, true, "bunfig.toml", ctx, .RunCommand)?;
        }

        run = {
            vm: VirtualMachine.initWithModuleGraph({
                allocator: arena_.allocator(),
                log: ctx.log,
                args: ctx.args,
                graph: graph_ptr,
                is_main_thread: true,
                smol: ctx.runtime_options.smol,
                debugger: ctx.runtime_options.debugger,
                dns_result_order: DNSResolver.Order.fromStringOrDie(ctx.runtime_options.dns_result_order),
            })?,
            @"arena": arena_,
            ctx: ctx,
            entry_path: entry_path,
        };

        let vm = run.vm;
        if (graph_ptr.runtime_options.jit_policy > 1.0) {
            vm.jsc_vm.setStartupJITDeferralScale(@as(f64, graph_ptr.runtime_options.jit_policy));
        }
        let b = &vm.transpiler;
        vm.preload = ctx.preloads;
        vm.argv = ctx.passthrough;
        vm.@"arena" = &run.@"arena";
        vm.allocator = vm.@"arena".allocator();

        b.options.install = ctx.install;
        b.resolver.opts.install = ctx.install;
        b.resolver.opts.global_cache = ctx.debug.global_cache;
        b.resolver.opts.prefer_offline_install = (ctx.debug.offline_mode_setting ?? .online) == .offline;
        b.resolver.opts.prefer_latest_install = (ctx.debug.offline_mode_setting ?? .online) == .latest;
        b.options.global_cache = b.resolver.opts.global_cache;
        b.options.prefer_offline_install = b.resolver.opts.prefer_offline_install;
        b.options.prefer_latest_install = b.resolver.opts.prefer_latest_install;
        b.resolver.env_loader = b.env;
        if (b.resolver.opts.global_cache.isEnabled()) {
            * = b.resolver.dir_cache.remove(b.fs.top_level_dir);
            let d = strings.withoutTrailingSlashWindowsPath(b.fs.top_level_dir);
            while (d.len > 0) {
                * = b.resolver.dir_cache.remove(d);
                const parent = std.fs.path.dirname(d) ?? break;
                const clean_parent = strings.withoutTrailingSlashWindowsPath(parent);
                if (clean_parent.len == 0 || strings.eqlLong(clean_parent, d, true)) break;
                d = clean_parent;
            }
        }

        b.options.minify_identifiers = ctx.bundler_options.minify_identifiers;
        b.options.minify_whitespace = ctx.bundler_options.minify_whitespace;
        b.options.ignore_dce_annotations = ctx.bundler_options.ignore_dce_annotations;
        b.resolver.opts.minify_identifiers = ctx.bundler_options.minify_identifiers;
        b.resolver.opts.minify_whitespace = ctx.bundler_options.minify_whitespace;

        b.options.serve_plugins = ctx.args.serve_plugins;
        b.options.bunfig_path = ctx.args.bunfig_path;

        // b.options.minify_syntax = ctx.bundler_options.minify_syntax;

        switch (ctx.debug.macros) {
            .disable => {
                b.options.no_macros = true;
            },
            .map => |macros| {
                b.options.macro_remap = macros;
            },
            .unspecified => {},
        }

        applyStandaloneRuntimeFlags(b, graph_ptr);

        b.configureDefines() catch {
            failWithBuildError(vm);
        };

        AsyncHTTP.loadEnv(vm.allocator, vm.log, b.env);

        vm.loadExtraEnvAndSourceCodePrinter();
        vm.is_main_thread = true;
        jsc.VirtualMachine.is_main_thread_vm = true;

        bun.http.experimental_http2_client_from_cli = ctx.runtime_options.experimental_http2_fetch;
        bun.http.experimental_http3_client_from_cli = ctx.runtime_options.experimental_http3_fetch;
        doPreconnect(ctx.runtime_options.preconnect);

        const callback = OpaqueWrap(Run, Run.start);
        vm.global.vm().holdAPILock(&run, callback);
    }

    static fn doPreconnect(preconnect: []const string) {
        if (preconnect.len == 0) return;
        bun.HTTPThread.init([]);

        for (url_str of preconnect) {
            const url = bun.URL.parse(url_str);

            if (!url.isHTTP() && !url.isHTTPS()) {
                Output.errGeneric("preconnect URL must be HTTP or HTTPS: {f}", .{bun.fmt.quote(url_str)});
                Global.exit(1);
            }

            if (url.hostname.len == 0) {
                Output.errGeneric("preconnect URL must have a hostname: {f}", .{bun.fmt.quote(url_str)});
                Global.exit(1);
            }

            if (!url.hasValidPort()) {
                Output.errGeneric("preconnect URL must have a valid port: {f}", .{bun.fmt.quote(url_str)});
                Global.exit(1);
            }

            AsyncHTTP.preconnect(url, false);
        }
    }

    static fn bootBunShell(ctx: Command.Context, entry_path: []const u8): bun.shell.ExitCode! {
        @branchHint(.cold);

        // this is a hack: make dummy bundler so we can use its `.runEnvLoader()` function to populate environment variables probably should split out the functionality
        let bundle = bun.Transpiler.init(
            ctx.allocator,
            ctx.log,
            jsc_config.configureTransformOptionsForBunVM(ctx.allocator, ctx.args)?,
            null,
        )?;
        bundle.runEnvLoader(bundle.options.env.disable_default_env_files)?;
        const mini = jsc.MiniEventLoop.initGlobal(bundle.env, null);
        if (dir := ctx.args.absolute_working_dir) {
            mini.top_level_dir = dir;
        } else {
            mini.top_level_dir = "";
        }
        return bun.shell.Interpreter.initAndRunFromFile(ctx, mini, entry_path);
    }

    static fn boot(ctx: Command.Context, entry_path: string, loader: bun.options.Loader?)! {
        jsc.markBinding(@src());

        if (!ctx.debug.loaded_bunfig) {
            bun.cli.Arguments.loadConfigPath(ctx.allocator, true, "bunfig.toml", ctx, .RunCommand)?;
        }

        // The shell does not need to initialize JSC.
        // JSC initialization costs 1-3ms. We skip this if we know it's a shell script.
        if (strings.endsWithComptime(entry_path, ".sh")) {
            const exit_code = bootBunShell(ctx, entry_path)?;
            Global.exit(exit_code);
            return;
        }

        if (ctx.test_options.aot_graph_fd == null && ctx.bundler_options.aot) {
            compileAndExecAotRun(ctx, entry_path);
        }

        const is_aot_second_process = ctx.test_options.aot_graph_fd != null;
        bun.jsc.initializeWithOptions(ctx.runtime_options.eval.eval_and_print || ctx.runtime_options.eval.script.len > 0, false, is_aot_second_process);
        if (aot_fd := ctx.test_options.aot_graph_fd) {
            if (!aot_embed.activateFromFd(@intCast(aot_fd), !ctx.bundler_options.aot_refuse_code_from_disk)) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> failed to activate AOT run image from fd {d}", .{aot_fd});
                Output.flush();
                Global.exit(1);
            }
        }

        js_ast.Expr.Data.Store.create();
        js_ast.Stmt.Data.Store.create();
        const arena_ = Arena.init();

        run = {
            vm: VirtualMachine.init(
                {
                    allocator: arena_.allocator(),
                    log: ctx.log,
                    args: ctx.args,
                    store_fd: false,
                    smol: ctx.runtime_options.smol,
                    eval: ctx.runtime_options.eval.eval_and_print,
                    debugger: ctx.runtime_options.debugger,
                    dns_result_order: DNSResolver.Order.fromStringOrDie(ctx.runtime_options.dns_result_order),
                    is_main_thread: true,
                },
            )?,
            @"arena": arena_,
            ctx: ctx,
            entry_path: entry_path,
        };

        let vm = run.vm;
        let b = &vm.transpiler;
        vm.preload = ctx.preloads;
        vm.argv = ctx.passthrough;
        vm.@"arena" = &run.@"arena";
        vm.allocator = vm.@"arena".allocator();

        if (ctx.runtime_options.eval.script.len > 0) {
            const script_source = bun.new(logger.Source, logger.Source.initPathString(entry_path, ctx.runtime_options.eval.script));
            vm.module_loader.eval_source = script_source;

            if (ctx.runtime_options.eval.eval_and_print) {
                b.options.dead_code_elimination = false;
            }
        } else if (ctx.runtime_options.cron_title.len > 0 && ctx.runtime_options.cron_period.len > 0) {
            // Cron execution mode: wrap the entry point in a script that imports the
            // module and calls default.scheduled(controller)
            // Escape path for embedding in JS string literal (handle backslashes on Windows)
            let escaped_path_list = escapeForJSString(bun.default_allocator, entry_path)?;
            const _escaped_path_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: &escaped_path_list };
            let escaped_period_list = escapeForJSString(bun.default_allocator, ctx.runtime_options.cron_period)?;
            const _escaped_period_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: &escaped_period_list };
            let cron_script_list = std.array_list.Managed(u8).init(bun.default_allocator);
            errdefer cron_script_list.deinit();
            std.fmt.format(cron_script_list.writer(), "const mod = await import(\"{s}\");\nconst handler = mod.default || mod;\nif (typeof handler.scheduled !== \"function\") throw new Error(\"Module does not export default.scheduled()\");\nconst controller = {{ cron: \"{s}\", type: \"scheduled\", scheduledTime: Date.now() }};\nawait handler.scheduled(controller);\n", .{ escaped_path_list.items, escaped_period_list.items })?;
            // entry_path must end with /[eval] for the transpiler to use eval_source
            const trigger = bun.pathLiteral("/[eval]");
            let cwd_buf: bun.PathBuffer = undefined;
            const cwd_slice = switch (bun.sys.getcwd(&cwd_buf)) {
                .result => |cwd| cwd,
                .err => return error.SystemResources,
            };
            let path_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, cwd_slice.len + trigger.len)?;
            errdefer path_list.deinit();
            path_list.appendSliceAssumeCapacity(cwd_slice);
            path_list.appendSliceAssumeCapacity(trigger);
            const cron_script = cron_script_list.toOwnedSlice()?;
            const heap_entry_path = path_list.toOwnedSlice()?;
            const script_source = bun.new(logger.Source, logger.Source.initPathString(heap_entry_path, cron_script));
            vm.module_loader.eval_source = script_source;
            run.entry_path = heap_entry_path;
        }

        b.options.install = ctx.install;
        b.resolver.opts.install = ctx.install;
        b.resolver.opts.global_cache = ctx.debug.global_cache;
        b.resolver.opts.prefer_offline_install = (ctx.debug.offline_mode_setting ?? .online) == .offline;
        b.resolver.opts.prefer_latest_install = (ctx.debug.offline_mode_setting ?? .online) == .latest;
        b.options.global_cache = b.resolver.opts.global_cache;
        b.options.prefer_offline_install = b.resolver.opts.prefer_offline_install;
        b.options.prefer_latest_install = b.resolver.opts.prefer_latest_install;
        b.resolver.env_loader = b.env;
        if (b.resolver.opts.global_cache.isEnabled()) {
            * = b.resolver.dir_cache.remove(b.fs.top_level_dir);
            let d = strings.withoutTrailingSlashWindowsPath(b.fs.top_level_dir);
            while (d.len > 0) {
                * = b.resolver.dir_cache.remove(d);
                const parent = std.fs.path.dirname(d) ?? break;
                const clean_parent = strings.withoutTrailingSlashWindowsPath(parent);
                if (clean_parent.len == 0 || strings.eqlLong(clean_parent, d, true)) break;
                d = clean_parent;
            }
        }

        b.options.minify_identifiers = ctx.bundler_options.minify_identifiers;
        b.options.minify_whitespace = ctx.bundler_options.minify_whitespace;
        b.options.ignore_dce_annotations = ctx.bundler_options.ignore_dce_annotations;
        b.resolver.opts.minify_identifiers = ctx.bundler_options.minify_identifiers;
        b.resolver.opts.minify_whitespace = ctx.bundler_options.minify_whitespace;

        b.options.env.behavior = .load_all_without_inlining;
        // b.options.minify_syntax = ctx.bundler_options.minify_syntax;

        switch (ctx.debug.macros) {
            .disable => {
                b.options.no_macros = true;
            },
            .map => |macros| {
                b.options.macro_remap = macros;
            },
            .unspecified => {},
        }

        b.configureDefines() catch {
            failWithBuildError(vm);
        };

        AsyncHTTP.loadEnv(vm.allocator, vm.log, b.env);

        vm.loadExtraEnvAndSourceCodePrinter();
        vm.is_main_thread = true;
        jsc.VirtualMachine.is_main_thread_vm = true;

        // Allow setting a custom timezone
        if (tz := vm.transpiler.env.get("TZ")) {
            if (tz.len > 0) {
                * = vm.global.setTimeZone(&jsc.ZigString.init(tz));
            }
        }

        vm.transpiler.env.loadTracy();

        bun.http.experimental_http2_client_from_cli = ctx.runtime_options.experimental_http2_fetch;
        bun.http.experimental_http3_client_from_cli = ctx.runtime_options.experimental_http3_fetch;
        doPreconnect(ctx.runtime_options.preconnect);

        vm.main_is_html_entrypoint = (loader ?? vm.transpiler.options.loader(std.fs.path.extension(entry_path))) == .html;

        const callback = OpaqueWrap(Run, Run.start);
        vm.global.vm().holdAPILock(&run, callback);
    }

    static fn onUnhandledRejectionBeforeClose(vm: *jsc.VirtualMachine, _: *jsc.JSGlobalObject, value: jsc.JSValue) {
        // `process.exit()` can come before the run ends by itself.
        vm.exit_handler.exit_code = 1;
        vm.runErrorHandler(value, vm.onUnhandledRejectionExceptionList);
        run.any_unhandled = true;
    }

    fn start(*_) {
        let vm = _.vm;
        vm.hot_reload = _.ctx.debug.hot_reload;
        vm.onUnhandledRejection = &onUnhandledRejectionBeforeClose;

        // Start CPU profiler if enabled
        if (_.ctx.runtime_options.cpu_prof.enabled) {
            const cpu_prof_opts = _.ctx.runtime_options.cpu_prof;

            vm.cpu_profiler_config = CPUProfiler.CPUProfilerConfig{
                name: cpu_prof_opts.name,
                dir: cpu_prof_opts.dir,
                md_format: cpu_prof_opts.md_format,
                json_format: cpu_prof_opts.json_format,
                interval: cpu_prof_opts.interval,
            };
            CPUProfiler.setSamplingInterval(cpu_prof_opts.interval);
            CPUProfiler.startCPUProfiler(vm.jsc_vm);
            bun.analytics.Features.cpu_profile += 1;
        }

        // Set up heap profiler config if enabled (actual profiling happens on exit)
        if (_.ctx.runtime_options.heap_prof.enabled) {
            const heap_prof_opts = _.ctx.runtime_options.heap_prof;

            vm.heap_profiler_config = HeapProfiler.HeapProfilerConfig{
                name: heap_prof_opts.name,
                dir: heap_prof_opts.dir,
                text_format: heap_prof_opts.text_format,
            };
            bun.analytics.Features.heap_snapshot += 1;
            if (comptime bun.Environment.isPosix) {
                HeapProfiler.installSigintHandler();
            }
        }

        _.addConditionalGlobals();
        {
            // This must happen within the API lock, which is why it's not in the "doPreconnect" function
            if (_.ctx.runtime_options.redis_preconnect) {
                // Go through the global object's getter because Bun.redis is a
                // PropertyCallback which means we don't have a WriteBarrier we can access
                const global = vm.global;
                const bun_object_opt = vm.global.toJSValue().get(global, "Bun") catch e => blk: {
                    vm.global.reportActiveExceptionAsUnhandled(e);
                    break :blk null;
                };
                if (bun_object := bun_object_opt) {
                    const redis_opt = bun_object.get(global, "redis") catch e => blk: {
                        vm.global.reportActiveExceptionAsUnhandled(e);
                        break :blk null;
                    };
                    if (redis := redis_opt) {
                        if (client := redis.@"as"(bun.valkey.JSValkeyClient)) {
                            // If connection fails, this will become an unhandled promise rejection, which is fine.
                            * = client.doConnect(vm.global, redis) catch e => blk: {
                                vm.global.reportActiveExceptionAsUnhandled(e);
                                break :blk jsc.JSValue.zero;
                            };
                        }
                    }
                }
            }
        }

        {
            if (_.ctx.runtime_options.sql_preconnect) {
                const global = vm.global;
                const bun_object_opt = vm.global.toJSValue().get(global, "Bun") catch e => blk: {
                    global.reportActiveExceptionAsUnhandled(e);
                    break :blk null;
                };
                if (bun_object := bun_object_opt) {
                    const sql_object_opt = bun_object.get(global, "sql") catch e => blk: {
                        global.reportActiveExceptionAsUnhandled(e);
                        break :blk null;
                    };
                    if (sql_object := sql_object_opt) {
                        const connect_fn_opt = sql_object.get(global, "connect") catch e => blk: {
                            global.reportActiveExceptionAsUnhandled(e);
                            break :blk null;
                        };
                        if (connect_fn := connect_fn_opt) {
                            const connect_result = connect_fn.call(global, sql_object, []) catch e => blk: {
                                global.reportActiveExceptionAsUnhandled(e);
                                break :blk jsc.JSValue.zero;
                            };
                            if (promise := connect_result.asPromise()) {
                                promise.setHandled();
                            }
                        }
                    }
                }
            }
        }

        switch (_.ctx.debug.hot_reload) {
            .hot => jsc.hot_reloader.HotReloader.enableHotModuleReloading(vm, _.entry_path),
            .watch => {
                jsc.hot_reloader.WatchReloader.enableHotModuleReloading(vm, _.entry_path);
                jsc.PosixSignalHandle.enableWatchModeSignals(_.ctx.debug.watch_kill_signal);
            },
            else => {},
        }

        if (strings.eqlComptime(_.entry_path, ".") && vm.transpiler.fs.top_level_dir.len > 0) {
            _.entry_path = vm.transpiler.fs.top_level_dir;
        }

        let printed_sourcemap_warning_and_version = false;

        {
            const promise = vm.loadEntryPoint(_.entry_path) catch e => {
                if (vm.log.msgs.items.len > 0) {
                    dumpBuildError(vm);
                    vm.log.msgs.items.len = 0;
                } else {
                    Output.prettyErrorln("Error occurred loading entry point: {s}", .{@errorName(e)});
                    Output.flush();
                }
                // TODO: Do a event loop tick when we figure out how to watch the file that wasn't found
                //   under hot reload mode
                vm.exit_handler.exit_code = 1;
                vm.onExitWithOptions(false);
                if (run.any_unhandled) {
                    printed_sourcemap_warning_and_version = true;
                    bun.jsc.SavedSourceMap.MissingSourceMapNoteInfo.print();

                    Output.prettyErrorln(
                        "<r>\n<d>{s}<r>",
                        .{Global.unhandled_error_bun_version_string},
                    );
                }
                vm.globalExit();
            };
            if (promise.status() == .rejected) {
                const handled = reportRejectedEntryPoint(vm, promise);
                vm.pending_internal_promise_reported_at = vm.hot_reload_counter;

                if (vm.hot_reload != .none || handled) {
                    vm.addMainToWatcherIfNeeded();
                    vm.eventLoop().tick();
                    vm.eventLoop().tickPossiblyForever();
                } else {
                    exitWithUnhandledNote(vm);
                }
            }

            * = promise.result(vm.global.vm());

            if (vm.log.msgs.items.len > 0) {
                dumpBuildError(vm);
                vm.log.msgs.items.len = 0;
            }
        }

        // don't run the GC if we don't actually need to
        if (vm.isEventLoopAlive() ||
            vm.eventLoop().tickConcurrentWithCount() > 0)
        {
            if (vm.standalone_module_graph == null) {
                vm.global.vm().releaseWeakRefs();
                * = vm.@"arena".gc();
                * = vm.global.vm().runGC(false);
            }
            vm.tick();
        }

        // Initial synchronous evaluation of the entrypoint is done (TLA may
        // still be pending and will resolve in the loop below); the embedded
        // source pages are off the hot path now. No-op unless this is a
        // compiled standalone binary, and skip under --watch/--hot since those
        // re-read source on every reload.
        if (!_.vm.isWatcherEnabled()) {
            bun.StandaloneModuleGraph.hintSourcePagesDontNeed();
        }

        {
            if (_.vm.isWatcherEnabled()) {
                vm.reportExceptionInHotReloadedModuleIfNeeded();

                while (true) {
                    while (vm.isEventLoopAlive()) {
                        vm.tick();

                        // Report exceptions in hot-reloaded modules
                        vm.reportExceptionInHotReloadedModuleIfNeeded();

                        vm.eventLoop().autoTickActive();
                    }

                    vm.onBeforeExit();

                    vm.reportExceptionInHotReloadedModuleIfNeeded();

                    vm.eventLoop().tickPossiblyForever();
                }
            } else {
                while (vm.isEventLoopAlive()) {
                    vm.tick();
                    vm.eventLoop().autoTickActive();
                }

                const prints = _.ctx.runtime_options.eval.eval_and_print;
                let entry_is_pending = false;
                if (p := vm.pendingInternalPromise()) {
                    entry_is_pending = p.status() == .pending;
                }
                if (entry_is_pending) {
                    unsettledEntryPoint(vm, _.ctx, prints);
                } else {
                    if (prints) {
                        printEntryPointResult(vm);
                    }
                    vm.onBeforeExit();
                }
            }

            if (vm.log.msgs.items.len > 0) {
                dumpBuildError(vm);
                Output.flush();
            }
        }

        vm.onUnhandledRejection = &onUnhandledRejectionBeforeClose;
        vm.global.handleRejectedPromises();
        const had_unhandled = run.any_unhandled;
        if (had_unhandled) {
            vm.exit_handler.exit_code = 1;
        }
        vm.onExitWithOptions(!had_unhandled && vm.unhandled_error_counter == 0);

        if (run.any_unhandled && !printed_sourcemap_warning_and_version) {
            if (!had_unhandled) {
                vm.exit_handler.exit_code = 1;
            }
            printUnhandledVersionNote();
        }

        bun.api.napi.fixDeadCodeElimination();
        bun.webcore.BakeResponse.fixDeadCodeElimination();
        bun.crash_handler.fixDeadCodeElimination();
        JSSecrets.fixDeadCodeElimination();
        vm.globalExit();
    }

    fn addConditionalGlobals(*_) {
        const vm = _.vm;
        const runtime_options: *const Command.RuntimeOptions = &_.ctx.runtime_options;

        if (runtime_options.eval.script.len > 0) {
            bun.cpp.Bun__ExposeNodeModuleGlobals(vm.global);
        }
        if (runtime_options.expose_gc) {
            bun.cpp.JSC__JSGlobalObject__addGc(vm.global);
        }
    }
}

@callconv(jsc.conv)
@export pub fn Bun__onResolveEntryPointResult(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): noreturn {
    const arguments = callframe.arguments_old(1).slice();
    const result = arguments[0];
    result.print(global, .Log, .Log);
    Global.exit(global.bunVM().exit_handler.exit_code);
    return .js_undefined;
}

@callconv(jsc.conv)
@export pub fn Bun__onRejectEntryPointResult(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): noreturn {
    const arguments = callframe.arguments_old(1).slice();
    const result = arguments[0];
    result.print(global, .Log, .Log);
    Global.exit(global.bunVM().exit_handler.exit_code);
    return .js_undefined;
}

struct OutputFlushGuard {
    ~init() {
        Output.flush();
    }
}

noinline fn reportRejectedEntryPoint(vm: *jsc.VirtualMachine, promise: *jsc.JSInternalPromise): bool {
    @branchHint(.cold);
    const result = promise.result(vm.jsc_vm);
    const is_rejection = !vm.entryPointIsCommonjs();
    const handled = vm.uncaughtException(vm.global, result, is_rejection);
    promise.setHandled();
    return handled;
}

noinline fn printUnhandledVersionNote() {
    @branchHint(.cold);
    bun.jsc.SavedSourceMap.MissingSourceMapNoteInfo.print();
    Output.prettyErrorln(
        "<r>\n<d>{s}<r>",
        .{Global.unhandled_error_bun_version_string},
    );
}

noinline fn exitWithUnhandledNote(vm: *jsc.VirtualMachine): noreturn {
    @branchHint(.cold);
    vm.exit_handler.exit_code = 1;
    vm.onExitWithOptions(false);
    if (run.any_unhandled) {
        printUnhandledVersionNote();
    }
    vm.globalExit();
}

fn printEntryPointResult(vm: *jsc.VirtualMachine) {
    const to_print = brk: {
        const result: jsc.JSValue = vm.entry_point_result.value.get() ?? .js_undefined;
        if (promise := result.asAnyPromise()) {
            switch (promise.status()) {
                .pending => {
                    result.then2(vm.global, .js_undefined, Bun__onResolveEntryPointResult, Bun__onRejectEntryPointResult) catch {}; // TODO: properly propagate exception upwards

                    vm.tick();
                    vm.eventLoop().wakeup();
                    vm.eventLoop().autoTickActive();

                    while (vm.isEventLoopAlive()) {
                        vm.tick();
                        vm.eventLoop().autoTickActive();
                    }

                    break :brk result;
                },
                else => break :brk promise.result(vm.jsc_vm),
            }
        }

        break :brk result;
    };

    to_print.print(vm.global, .Log, .Log);
}

noinline fn unsettledEntryPoint(vm: *jsc.VirtualMachine, ctx: Command.Context, prints: bool) {
    @branchHint(.cold);
    const promise_opt = vm.pendingInternalPromise();
    if (promise_opt == null) return;
    const promise = promise_opt.?;
    let is_reported = false;
    let loop_was_alive = true;
    while (loop_was_alive && vm.emitBeforeExit()) {
        if (!is_reported && promise.status() == .rejected) {
            is_reported = true;
            if (!reportRejectedEntryPoint(vm, promise)) {
                exitWithUnhandledNote(vm);
            }
            vm.tick();
        }
        loop_was_alive = vm.isEventLoopAlive();
        let checkpoint_ticks: u32 = 0;
        while (vm.isEventLoopAlive() || checkpoint_ticks < 16) {
            if (!vm.isEventLoopAlive()) {
                checkpoint_ticks += 1;
            } else {
                checkpoint_ticks = 0;
            }
            vm.tick();
            if (!is_reported && promise.status() == .rejected) {
                is_reported = true;
                if (!reportRejectedEntryPoint(vm, promise)) {
                    exitWithUnhandledNote(vm);
                }
                vm.tick();
            }
            if (vm.isEventLoopAlive()) {
                vm.eventLoop().autoTick();
                if (!is_reported && promise.status() == .rejected) {
                    is_reported = true;
                    if (!reportRejectedEntryPoint(vm, promise)) {
                        exitWithUnhandledNote(vm);
                    }
                    vm.tick();
                }
                loop_was_alive = true;
                checkpoint_ticks = 0;
            }
        }
    }
    switch (promise.status()) {
        .pending => {
            const main_path_opt: ([]const u8)? = if (vm.main.len > 0) vm.main else null;
            const eval_src_opt: ([]const u8)? = if (ctx.runtime_options.eval.script.len > 0) ctx.runtime_options.eval.script else null;
            unsettled_tla.reportUnsettledEntryPoint(
                unsafe { @ptrCast(vm.global) },
                true,
                &vm.exit_handler.exit_code,
                vm.unhandled_error_counter,
                bun.cli.Arguments.Bun__Node__ProcessNoWarnings,
                main_path_opt,
                eval_src_opt,
                &unsettledTlaCollectCb,
                &unsettledTlaIsCompiled,
                &unsettledTlaReadFile,
                &unsettledTlaWriteError,
            );
        },
        .fulfilled => {
            if (prints) {
                printEntryPointResult(vm);
            }
        },
        .rejected => {},
    }
}

noinline fn dumpBuildError(vm: *jsc.VirtualMachine)  {
    @branchHint(.cold);

    Output.flush();

    const writer = Output.errorWriterBuffered();
    const _flush_guard = OutputFlushGuard{};

    vm.log.print(writer) catch {};
}

pub noinline fn failWithBuildError(vm: *jsc.VirtualMachine): noreturn {
    @branchHint(.cold);
    dumpBuildError(vm);
    Global.exit(1);
}

const OpaqueWrap = jsc.OpaqueWrap;
const VirtualMachine = jsc.VirtualMachine;

type string = []const u8;

struct DeinitGuard<T> {
    ptr: (*T!)? = null,

    ~init() {
        if (p := _.ptr) unsafe {
            p.deinit();
        }
    }
}

/// Escape a string for safe embedding in a JS double-quoted string literal.
/// Escapes backslashes, double quotes, newlines, etc.
fn escapeForJSString(allocator: std.mem.Allocator, input: []const u8): std.array_list.Managed(u8)! {
    let result = std.array_list.Managed(u8).initCapacity(allocator, input.len + 16)?;
    errdefer result.deinit();
    for (c of input) {
        switch (c) {
            '\\' => result.appendSlice("\\\\")?,
            '"' => result.appendSlice("\\\"")?,
            '\n' => result.appendSlice("\\n")?,
            '\r' => result.appendSlice("\\r")?,
            '\t' => result.appendSlice("\\t")?,
            else => result.append(c)?,
        }
    }
    return result;
}

fn unsettledTlaCollectCb(ctx_ptr: *!?, url_ptr: unsettled_tla.BunStringPtr, line: i32, column: i32) callconv(.c) {
    const list: *unsettled_tla.SuspendedList! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const bstr: *const bun.String! = unsafe { @ptrCast(@alignCast(url_ptr)) };
    let utf8 = bstr.toUTF8(bun.default_allocator);
    defer utf8.deinit();
    unsafe { list.push(utf8.slice(), line, column); }
}

fn unsettledTlaIsCompiled(path: []const u8): bool {
    return bun.strings.hasPrefixComptime(path, "/$bunfs/");
}

fn unsettledTlaReadFile(path: []const u8, out: *unsettled_tla.ByteBuffer): bool {
    const file = std.fs.openFileAbsolute(path, .{}) catch return false;
    defer file.close();
    const bytes = file.readToEndAlloc(bun.default_allocator, 10 * 1024 * 1024) catch return false;
    defer bun.default_allocator.free(bytes);
    out.appendSlice(bytes);
    return true;
}

fn unsettledTlaWriteError(bytes: []const u8) {
    Output.errorWriter().writeAll(bytes) catch {};
    Output.flush();
}

fn compileAndExecAotRun(ctx: Command.Context, entry_path: string): noreturn {
    if (ctx.debug.hot_reload != .none) {
        if (ctx.debug.hot_reload == .watch) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> --aot does not support --watch: the program is compiled once, before it starts. Watch without --aot, or run the command again after a change", {});
        } else {
            Output.prettyErrorln("<r><red>error<r><d>:<r> --aot does not support --hot: the program is compiled once, before it starts. Use --hot without --aot, or run the command again after a change", {});
        }
        Output.flush();
        Global.exit(1);
    }
    if (ctx.runtime_options.debugger != .unspecified || bun.getenvZ("BUN_INSPECT") != null) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> --aot does not support the debugger (--inspect, BUN_INSPECT) for a program that is compiled. Debug it without --aot", {});
        Output.flush();
        Global.exit(1);
    }
    if (ctx.runtime_options.eval.script.len > 0) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> --aot can't compile code passed with -e, -p or --interactive. Pass a file instead", {});
        Output.flush();
        Global.exit(1);
    }

    let ep_slices = std.array_list.Managed([]const u8).init(ctx.allocator);
    defer ep_slices.deinit();
    bun.handleOom(ep_slices.append(entry_path));
    for (pre of ctx.preloads) {
        if (pre.len > 0) {
            bun.handleOom(ep_slices.append(pre));
        }
    }

    const carrier = build_command.readCarrierIdentity(null);
    let cwd_buf: [4096]u8 = undefined;
    let aot_cwd: []const u8 = std.process.getCwd(&cwd_buf) catch ".";
    if (dir := ctx.args.absolute_working_dir) {
        aot_cwd = dir;
    }

    const fwd = build_command.AotForwardOptions{
        compile_function_source: ctx.bundler_options.compile_function_source,
        compile_runtime: false,
        compile_in_place: true,
        aot_allow_code_from_disk: !ctx.bundler_options.aot_refuse_code_from_disk,
        aot_huge_heap: ctx.bundler_options.aot_huge_heap,
        cwd: aot_cwd,
        preloads: ctx.preloads,
        runs_tests: false,
    };

    const debug_aot = bun.getenvZ("BUN_DEBUG_AOT") != null;
    let aot_texts = aot_compile.SourceTexts.init(ctx.allocator);
    defer aot_texts.~init();
    let wire = build_command.emitProgramVia4StageWithTexts(ctx.allocator, ep_slices.items, debug_aot, carrier.id, fwd, &aot_texts) catch {
        Output.prettyErrorln("<r><red>error<r><d>:<r> AOT run wire program build failed", {});
        Output.flush();
        Global.exit(1);
    };
    defer wire.~init();

    let opts = aot_engine.defaultRecord();
    opts.executable_identity = carrier.id;
    if (form := carrier.image_form) {
        opts.target.image_form = switch (form) {
            .Absolute => .Absolute,
            .PositionIndependent => .PositionIndependent,
        };
    }
    opts.target.reference_width = if (ctx.bundler_options.aot_huge_heap) .Wide else .Narrow;
    if (!ctx.bundler_options.compile_function_source) {
        opts.excluded_code |= aot_engine.EXCLUDED_FUNCTION_SOURCE;
    }
    if (ctx.bundler_options.aot_refuse_code_from_disk) {
        opts.excluded_code |= aot_engine.EXCLUDED_CODE_OUTSIDE_IMAGE;
    }

    let res = aot_engine.compileProgram(ctx.allocator, wire.asSlice(), &opts, "") catch {
        Output.prettyErrorln("<r><red>error<r><d>:<r> AOT run engine compilation failed", {});
        Output.flush();
        Global.exit(1);
    };
    defer res.~init();

    build_command.printAotUserDiagnostics(&res, &aot_texts, aot_cwd, false);

    const img_opt = res.image();
    const internal_err = res.internalErrorsBytes();
    if (img_opt == null || img_opt.?.len == 0 || internal_err.len > 0) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> AOT run engine produced an empty or invalid image", {});
        Output.flush();
        Global.exit(1);
    }
    const fd_opt = aot_embed.writeImageToMemfd(img_opt.?);
    if (fd_opt == null) {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to create memfd for AOT run image", {});
        Output.flush();
        Global.exit(1);
    }
    const fd = fd_opt.?;

    const self_exe = bun.selfExePath() catch {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to locate self executable for AOT run", {});
        Output.flush();
        Global.exit(1);
    };
    const fd_arg = bun.handleOom(std.fmt.allocPrintSentinel(ctx.allocator, "--aot-graph-fd={d}", .{fd}, 0));
    let new_argv = std.array_list.Managed(([:0]const u8)?).init(ctx.allocator);
    let replaced = false;
    for (raw_arg of std.os.argv) {
        const arg_slice = std.mem.span(raw_arg);
        if (!replaced && (std.mem.eql(u8, arg_slice, "--aot") || std.mem.eql(u8, arg_slice, "--debug-aot"))) {
            bun.handleOom(new_argv.append(fd_arg));
            replaced = true;
        } else {
            bun.handleOom(new_argv.append(arg_slice));
        }
    }
    if (!replaced) {
        bun.handleOom(new_argv.append(fd_arg));
    }
    bun.handleOom(new_argv.append(null));

    let raw_ptrs = bun.handleOom(ctx.allocator.allocSentinel(([*:0]const u8)?, new_argv.items.len - 1, null));
    let ai: usize = 0;
    while (ai < new_argv.items.len - 1) : (ai += 1) {
        raw_ptrs[ai] = if (s := new_argv.items[ai]) s.ptr else null;
    }

    if (orig := ctx.original_cwd) {
        switch (bun.sys.chdir("", orig)) {
            .result => {},
            .err e => {
                Output.err(e, "Could not restore working directory to \"{s}\"\n", .{orig});
                Output.flush();
                Global.exit(1);
            },
        }
    }

    const exec_err = std.posix.execveZ(self_exe.ptr, raw_ptrs.ptr, std.c.environ);
    Output.prettyErrorln("<r><red>error<r><d>:<r> failed to exec AOT runner: {s}", .{@errorName(exec_err)});
    Output.flush();
    Global.exit(1);
}

import build_command from "./cli/build_command.cp";
import aot_compile from "./aot/compile.cp";
import aot_engine from "./aot/engine.cp";
import aot_embed from "./aot/embed.cp";
import unsettled_tla from "./jsc/unsettled_top_level_await.cp";
import CPUProfiler from "./jsc/BunCPUProfiler.zig";
import HeapProfiler from "./jsc/BunHeapProfiler.zig";
import options from "./bundler/options.zig";
import jsc_config from "./jsc/config.zig";
import JSSecrets from "./jsc/JSSecrets.zig";
import cli from "./cli/cli.zig";
import which_mod from "./which/which.zig";
const Command = cli.Command;
const which = which_mod.which;

import bun from "bun";
const Global = bun.Global;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const js_ast = bun.ast;
const logger = bun.logger;
const strings = bun.strings;
const transpiler = bun.transpiler;
const Arena = bun.allocators.MimallocArena;
const AsyncHTTP = bun.http.AsyncHTTP;
const DNSResolver = bun.api.dns.Resolver;
