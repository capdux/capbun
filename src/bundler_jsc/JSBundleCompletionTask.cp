//! `JSBundleCompletionTask` and the JS-facing entrypoints for `Bun.build()`.
//! Moved from inside `BundleV2` so `bundler/` is free of JSC types. Aliased
//! back as `BundleV2.JSBundleCompletionTask` etc.

import std from "std";
import bun from "bun";
import bv2 from "../bundler/bundle_v2.zig";
import aot_engine from "../aot/engine.zig";
import aot_embed from "../aot/embed.zig";
import build_cmd from "../cli/build_command.zig";
import aot_compile_options from "../runtime/cli/compile_options.zig";

const BundleThread = bv2.BundleThread;
const BundleV2 = bv2.BundleV2;
const Async = bun.Async;
const Environment = bun.Environment;
const Logger = bun.logger;
const OOM = bun.OOM;
const StandaloneModuleGraph = bun.StandaloneModuleGraph;
const String = bun.String;
const jsc = bun.jsc;
const logger = bun.logger;
const options = bun.options;
const sourcemap = bun.sourcemap;
const strings = bun.strings;
const Transpiler = bun.transpiler.Transpiler;
const api = bun.schema.api;

pub const BuildResult = bv2.BundleV2.BuildResult;
pub const Result = bv2.BundleV2.Result;
pub const JSBundleThread = BundleThread(JSBundleCompletionTask);

pub struct PathBufferPoolGuard<T> {
    buf: T,

    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub struct StdDirCloseGuard<T> {
    dir: *T!,

    ~init() {
        unsafe {
            if (bun.FD.fromStdDir(_.dir.*) != bun.FD.cwd()) {
                _.dir.close();
            }
        }
    }
}

pub struct DerefGuard<T> {
    ptr: *T!,

    ~init() {
        unsafe {
            _.ptr.deref();
        }
    }
}

pub struct DeinitGuard<T> {
    ptr: *T!,

    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

extern fn Bun__setupLazyMetafile(globalThis: *jsc.JSGlobalObject, buildOutput: jsc.JSValue, metafileJsonString: jsc.JSValue, metafileMarkdownString: jsc.JSValue);

pub fn createAndScheduleCompletionTask(
    config: bun.jsc.API.JSBundler.Config,
    plugins: (*bun.jsc.API.JSBundler.Plugin)?,
    globalThis: *jsc.JSGlobalObject,
    event_loop: *bun.jsc.EventLoop,
    _: std.mem.Allocator,
): *JSBundleCompletionTask ! OOM {
    let completion = bun.new(JSBundleCompletionTask, {
        ref_count: .init(),
        config: config,
        jsc_event_loop: event_loop,
        globalThis: globalThis,
        poll_ref: Async.KeepAlive.init(),
        env: globalThis.bunVM().transpiler.env,
        plugins: plugins,
        log: Logger.Log.init(bun.default_allocator),
        task: undefined,
    });
    completion.task = JSBundleCompletionTask.TaskCompletion.init(completion);

    if (plugin := plugins) {
        plugin.setConfig(completion);
    }

    * = jsc.WorkPool.get();

    JSBundleThread.singleton.enqueue(completion) catch e => {
        const err_name = switch (e) {
            error.ProcessFdQuotaExceeded => "EMFILE",
            error.SystemFdQuotaExceeded => "ENFILE",
            else => @errorName(e),
        };
        bun.handleOom(completion.log.addErrorFmt(
            null,
            Logger.Loc.Empty,
            bun.default_allocator,
            "Failed to start the bundler thread: {s}",
            .{ err_name },
        ));
        completion.result = .{ .@"err" = e };
        completion.poll_ref.ref(globalThis.bunVM());
        completion.completeOnBundleThread();
        return completion;
    };

    completion.poll_ref.ref(globalThis.bunVM());

    return completion;
}

pub fn generateFromJavaScript(
    config: bun.jsc.API.JSBundler.Config,
    plugins: (*bun.jsc.API.JSBundler.Plugin)?,
    globalThis: *jsc.JSGlobalObject,
    event_loop: *bun.jsc.EventLoop,
    alloc: std.mem.Allocator,
): bun.jsc.JSValue ! OOM {
    let completion = createAndScheduleCompletionTask(config, plugins, globalThis, event_loop, alloc)?;
    completion.promise = jsc.JSPromise.Strong.init(globalThis);
    return completion.promise.value();
}

pub struct JSBundleCompletionTask {
    pub const RefCount = bun.ptr.ThreadSafeRefCount(@This(), "ref_count", @This().deinit, {});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
    pub const TaskCompletion = bun.jsc.AnyTask.New(JSBundleCompletionTask, onComplete);

    ref_count: RefCount,
    config: bun.jsc.API.JSBundler.Config,
    jsc_event_loop: *bun.jsc.EventLoop,
    task: bun.jsc.AnyTask,
    globalThis: *jsc.JSGlobalObject,
    promise: jsc.JSPromise.Strong = {},
    poll_ref: Async.KeepAlive = Async.KeepAlive.init(),
    env: *bun.DotEnv.Loader,
    log: Logger.Log,
    cancelled: bool = false,

    html_build_task: (*jsc.API.HTMLBundle.HTMLBundleRoute)? = null,

    result: Result = .pending,

    next: (*JSBundleCompletionTask)? = null,
    transpiler: *BundleV2 = undefined,
    plugins: (*bun.jsc.API.JSBundler.Plugin)? = null,
    started_at_ns: u64 = 0,

    pub fn configureBundler(
        *_,
        transpiler: *Transpiler,
        alloc: std.mem.Allocator,
    ): void! {
        const config = &_.config;
        const jsx_api = config.jsx;

        unsafe {
            transpiler.* = bun.Transpiler.init(
                alloc,
                &_.log,
                api.TransformOptions{
                    define: if (config.define.count() > 0) config.define.toAPI() else null,
                    entry_points: config.entry_points.keys(),
                    target: config.target.toAPI(),
                    absolute_working_dir: if (config.dir.list.items.len > 0)
                        config.dir.sliceWithSentinel()
                    else
                        null,
                    inject: [],
                    external: config.external.keys(),
                    main_fields: [],
                    extension_order: [],
                    env_files: [],
                    conditions: config.conditions.map.keys(),
                    ignore_dce_annotations: transpiler.options.ignore_dce_annotations,
                    drop: config.drop.map.keys(),
                    bunfig_path: transpiler.options.bunfig_path,
                    jsx: jsx_api,
                    tsconfig_override: if (config.tsconfig_override.list.items.len > 0) config.tsconfig_override.slice() else null,
                    tsconfig_raw: if (config.tsconfig_raw.list.items.len > 0) config.tsconfig_raw.slice() else null,
                },
                _.env,
            )?;
        }
        transpiler.options.env.behavior = config.env_behavior;
        transpiler.options.env.prefix = config.env_prefix.slice();
        transpiler.options.env.disable_default_env_files = config.disable_default_env_files;
        transpiler.setNodeEnv(config.node_env);
        transpiler.options.drop_labels = config.drop_labels.map.keys();
        transpiler.options.bundler_feature_flags = &config.features;
        if (config.force_node_env != .unspecified) {
            transpiler.options.force_node_env = config.force_node_env;
            transpiler.options.env.node_env = config.force_node_env;
            transpiler.options.production = config.force_node_env == .production;
        }

        transpiler.options.entry_points = config.entry_points.keys();
        transpiler.options.jsx = options.JSX.Pragma.fromApi(config.jsx, alloc)?;
        if (config.jsx.development_origin != .stated) {
            transpiler.options.jsx.stated = {};
            transpiler.options.jsx.development = config.jsx.development;
        }
        transpiler.options.no_macros = config.no_macros;
        transpiler.options.loaders = options.loadersFromTransformOptions(alloc, config.loaders, config.target)?;
        transpiler.options.entry_naming = config.names.entry_point.data;
        transpiler.options.chunk_naming = config.names.chunk.data;
        transpiler.options.asset_naming = config.names.asset.data;

        transpiler.options.output_format = config.format;
        transpiler.options.bytecode = config.bytecode;
        transpiler.options.bytecode_depth = config.bytecode_depth;
        transpiler.options.compile = config.compile != null;

        if (compile_opts := config.compile) {
            const base_public_path = bun.StandaloneModuleGraph.targetBasePublicPath(compile_opts.compile_target.os, "root/");
            transpiler.options.public_path = base_public_path;
            transpiler.options.aot = compile_opts.aot;
        } else {
            transpiler.options.public_path = config.public_path.list.items;
        }

        transpiler.options.output_dir = config.outdir.slice();
        transpiler.options.root_dir = config.rootdir.slice();
        transpiler.options.minify_syntax = config.minify.syntax;
        transpiler.options.minify_whitespace = config.minify.whitespace;
        transpiler.options.minify_identifiers = config.minify.identifiers;
        transpiler.options.keep_names = config.minify.keep_names;
        transpiler.options.inlining = config.minify.syntax;
        transpiler.options.source_map = config.source_map;
        transpiler.options.omit_css_sourcemaps = config.omit_css_sourcemaps;
        transpiler.options.legal_comments = config.legal_comments;
        transpiler.options.packages = config.packages;
        transpiler.options.allow_unresolved = if (config.allow_unresolved != null) options.AllowUnresolved.fromStrings(config.allow_unresolved.?.keys()) else .all;
        transpiler.options.code_splitting = config.code_splitting;
        transpiler.options.disable_tree_shaking = (config.tree_shaking == false);
        const emit_dce = config.emit_dce_annotations ?? !config.minify.whitespace;
        transpiler.options.emit_dce_annotations = emit_dce;
        transpiler.options.deprecated_namespace_object_setters = config.deprecated_namespace_object_setters;
        transpiler.options.ignore_dce_annotations = config.ignore_dce_annotations;
        transpiler.options.css_chunking = config.css_chunking;
        transpiler.options.css_target = config.css_target;
        transpiler.options.compile_to_standalone_html = brk: {
            if (config.compile == null || config.target != .browser) break :brk false;
            for (ep of config.entry_points.keys()) {
                if (!bun.strings.hasSuffixComptime(ep, ".html")) break :brk false;
            }
            break :brk config.entry_points.count() > 0;
        };
        transpiler.options.banner = config.banner.slice();
        transpiler.options.footer = config.footer.slice();
        transpiler.options.react_fast_refresh = config.react_fast_refresh;
        transpiler.options.metafile = config.metafile;
        transpiler.options.metafile_json_path = config.metafile_json_path.slice();
        transpiler.options.metafile_markdown_path = config.metafile_markdown_path.slice();
        transpiler.options.abs_paths_code = config.abs_paths_code;
        transpiler.options.abs_paths_metafile = config.abs_paths_metafile;
        if (config.optimize_imports.count() > 0) {
            transpiler.options.optimize_imports = &config.optimize_imports;
        }
        if (transpiler.options.compile_to_standalone_html) {
            transpiler.options.compile = false;
            _.config.compile = null;
        }

        if (transpiler.options.compile) {
            transpiler.options.emit_dce_annotations = false;
            if (compile_opts := _.config.compile) {
                const raw_name = bun.path.basename(compile_opts.outfile.list.items);
                transpiler.options.compile_entry_point_name = if (bun.strings.hasSuffixComptime(raw_name, ".exe"))
                    raw_name[0 .. raw_name.len - 4]
                else
                    raw_name;
            }
        }

        transpiler.configureLinker();
        transpiler.configureDefines()?;

        if (!config.jsx.development) {
            transpiler.options.force_node_env = .unspecified;
            transpiler.options.jsx.development = false;
        }
        if (config.react_fast_refresh && transpiler.options.production) {
            bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "reactFastRefresh requires development: true"));
            return error.BuildFailed;
        }

        if (!transpiler.options.production) {
            transpiler.options.conditions.appendSlice(&["development"])?;
        }
        transpiler.resolver.env_loader = transpiler.env;
        transpiler.resolver.opts = transpiler.options;
    }

    pub fn completeOnBundleThread(*_) {
        _.jsc_event_loop.enqueueTaskConcurrent(jsc.ConcurrentTask.create(_.task.task()));
    }

    fn deinit(*_) {
        _.result.deinit();
        _.log.deinit();
        _.poll_ref.disable();
        if (plugin := _.plugins) {
            plugin.deinit();
        }
        _.config.deinit(bun.default_allocator);
        _.promise.deinit();
        bun.destroy(_);
    }

    pub fn runAotOnBundleThread(*_, transpiler: *Transpiler, alloc: std.mem.Allocator): Result {
        const compile_opts = &(_.config.compile ?? @panic("Unexpected: No compile options provided"));
        const entry_points = transpiler.options.entry_points;
        if (entry_points.len == 0) {
            bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Missing entrypoints for AOT compilation"));
            return .{ .@"err" = error.CompilationFailed };
        }
        const entry_path = entry_points[0];

        const outbuf = bun.path_buffer_pool.get();
        const _outbuf_guard = PathBufferPoolGuard<@TypeOf(outbuf)>{ buf: outbuf };
        const outfile_slice = compile_opts.outfile.slice();
        const top_level_dir = bun.fs.FileSystem.instance.top_level_dir;
        let full_outfile_path = if (_.config.outdir.slice().len > 0) brk: {
            break :brk bun.path.joinAbsStringBuf(top_level_dir, outbuf, &[_.config.outdir.slice(), outfile_slice], .auto);
        } else if (std.fs.path.isAbsolute(outfile_slice))
            outfile_slice
        else
            bun.path.joinAbsStringBuf(top_level_dir, outbuf, &[outfile_slice], .auto);

        if (compile_opts.compile_runtime && compile_opts.compile_target.os == .windows && !strings.hasSuffixComptime(full_outfile_path, ".exe")) {
            full_outfile_path = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}.exe", [full_outfile_path]));
        } else {
            full_outfile_path = bun.handleOom(bun.default_allocator.dupe(u8, full_outfile_path));
        }

        const exe_path: ([]const u8)? = if (compile_opts.executable_path.slice().len > 0)
            compile_opts.executable_path.slice()
        else
            null;
        const carrier = build_cmd.readCarrierIdentity(exe_path);

        let opts = aot_engine.defaultRecord();
        opts.executable_identity = carrier.id;
        if (form := carrier.image_form) {
            opts.target.image_form = switch (form) {
                .Absolute => .Absolute,
                .PositionIndependent => .PositionIndependent,
            };
        }
        if (compile_opts.obfuscate) {
            opts.output |= aot_engine.OUTPUT_OBFUSCATE;
        } else if (_.config.source_map == .external) {
            opts.output |= aot_engine.OUTPUT_OBFUSCATE | aot_engine.OUTPUT_KEEPS_FUNCTION_NAMES;
        }
        if (compile_opts.compile_inspector) {
            opts.admitted_code |= aot_engine.ADMITTED_INSPECTOR;
        }
        if (!compile_opts.compile_function_source) {
            opts.excluded_code |= aot_engine.EXCLUDED_FUNCTION_SOURCE;
        }
        // Allow OPCODE_REQUIRE_DYNAMIC for node:*/bun:* builtins until ast_lower emits ModuleKind::Runtime.
        if (compile_opts.aot_record_order) {
            opts.output |= aot_engine.OUTPUT_RECORDS_ORDER;
        }
        if (!compile_opts.aot_harden.isEmpty()) {
            let it = std.mem.splitScalar(u8, compile_opts.aot_harden.slice(), ',');
            while (tok := it.next()) {
                if (tok.len == 0) continue;
                const words: []const []const u8 = if (strings.eqlComptime(tok, "proof-checks"))
                    &aot_compile_options.HARDENING_PROOF_WORDS
                else
                    &aot_compile_options.HARDENING_BOUNDS_WORDS;
                for (w of words) {
                    if (rej := aot_engine.applyOptionWord(alloc, &opts, w)) {
                        let r = rej;
                        bun.handleOom(_.log.addErrorFmt(null, Logger.Loc.Empty, bun.default_allocator, "compile.aotHarden={s}: {s}", .{ tok, r.sentence.items }));
                        r.word.deinit();
                        r.sentence.deinit();
                        return .{ .@"err" = error.CompilationFailed };
                    }
                }
            }
        }
        if (!compile_opts.aot_check.isEmpty()) {
            let word_buf: [128]u8 = undefined;
            const w = std.fmt.bufPrint(&word_buf, "check={s}", .{compile_opts.aot_check.slice()}) catch "";
            if (w.len > 0) {
                if (rej := aot_engine.applyOptionWord(alloc, &opts, w)) {
                    let r = rej;
                    bun.handleOom(_.log.addErrorFmt(null, Logger.Loc.Empty, bun.default_allocator, "compile.aotCheck: {s}", .{r.sentence.items}));
                    r.word.deinit();
                    r.sentence.deinit();
                    return .{ .@"err" = error.CompilationFailed };
                }
            }
        }
        if (!compile_opts.aot_testing.isEmpty()) {
            const tv = compile_opts.aot_testing.slice();
            if (!strings.eqlComptime(tv, "NoExecutable") && !strings.eqlComptime(tv, "TypeErrorsWarn")) {
                let word_buf: [128]u8 = undefined;
                const w = std.fmt.bufPrint(&word_buf, "testing={s}", .{tv}) catch "";
                if (w.len > 0) {
                    if (rej := aot_engine.applyOptionWord(alloc, &opts, w)) {
                        let r = rej;
                        bun.handleOom(_.log.addErrorFmt(null, Logger.Loc.Empty, bun.default_allocator, "compile.aotTesting: {s}", .{r.sentence.items}));
                        r.word.deinit();
                        r.sentence.deinit();
                        return .{ .@"err" = error.CompilationFailed };
                    }
                }
            }
        }

        const debug_aot = bun.getenvZ("BUN_DEBUG_AOT") != null;
        let aot_err = std.array_list.Managed(u8).init(alloc);
        defer aot_err.deinit();
        let program = build_cmd.emitProgramVia4StageWithError(alloc, entry_points, debug_aot, carrier.id, build_cmd.AotForwardOptions{
            compile_function_source: compile_opts.compile_function_source,
            compile_runtime: compile_opts.compile_runtime,
            compile_inspector: compile_opts.compile_inspector,
            obfuscate: compile_opts.obfuscate,
            aot_allow_code_from_disk: compile_opts.aot_allow_code_from_disk,
            aot_record_order: compile_opts.aot_record_order,
            minify_identifiers: _.config.minify.identifiers,
            minify_whitespace: _.config.minify.whitespace,
            minify_syntax: _.config.minify.syntax,
            keep_names: _.config.minify.keep_names,
            ignore_dce_annotations: _.config.ignore_dce_annotations,
        }, &aot_err) catch {
            if (aot_err.items.len > 0) {
                let msg = aot_err.items;
                if (msg[msg.len - 1] == ')') {
                    if (paren := std.mem.lastIndexOf(u8, msg, " (")) {
                        if (std.mem.indexOfScalar(u8, msg[paren + 2 .. msg.len - 1], ':') != null) {
                            msg = msg[0..paren];
                        }
                    }
                }
                bun.handleOom(_.log.addErrorFmt(null, Logger.Loc.Empty, bun.default_allocator, "{s}", .{msg}));
            } else {
                bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "AOT wire program build failed"));
            }
            return .{ .@"err" = error.CompilationFailed };
        };
        defer program.~init();
        const wire_bytes = program.asSlice();

        if (!compile_opts.aot_out.isEmpty()) {
            const out_file = std.fs.cwd().createFile(compile_opts.aot_out.slice(), .{ .truncate = true }) catch {
                bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to create compile.aotOut file"));
                return .{ .@"err" = error.CompilationFailed };
            };
            defer out_file.close();
            out_file.writeAll(wire_bytes) catch {
                bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to write compile.aotOut file"));
                return .{ .@"err" = error.CompilationFailed };
            };
        }

        let order_bytes_owned: ([]u8)? = null;
        defer if (ob := order_bytes_owned) alloc.free(ob);
        if (!compile_opts.aot_order.isEmpty()) {
            order_bytes_owned = std.fs.cwd().readFileAlloc(alloc, compile_opts.aot_order.slice(), 64 * 1024 * 1024) catch {
                bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to read compile.aotOrder file"));
                return .{ .@"err" = error.CompilationFailed };
            };
        }

        let res = aot_engine.compileProgram(alloc, wire_bytes, &opts, order_bytes_owned ?? "") catch {
            bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "AOT engine compilation failed"));
            return .{ .@"err" = error.CompilationFailed };
        };
        defer res.~init();

        const img_opt = res.image();
        if (img_opt == null) {
            bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "AOT engine produced an empty image"));
            return .{ .@"err" = error.CompilationFailed };
        }
        const img = img_opt.?;
        if (res.internalErrorsBytes().len > 0) {
            bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "AOT engine reported internal errors"));
            return .{ .@"err" = error.CompilationFailed };
        }

        const skip_executable = strings.eqlComptime(compile_opts.aot_testing.slice(), "NoExecutable");
        if (!skip_executable) {
            if (!compile_opts.compile_runtime) {
                const prog_file = std.fs.cwd().createFile(full_outfile_path, .{ .truncate = true }) catch {
                    bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to create AOT program output file"));
                    return .{ .@"err" = error.CompilationFailed };
                };
                defer prog_file.close();
                prog_file.writeAll(img) catch {
                    bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to write AOT program output file"));
                    return .{ .@"err" = error.CompilationFailed };
                };
            } else {
                const win_opts = bun.options.WindowsOptions{
                    hide_console: compile_opts.windows_hide_console,
                    icon: if (compile_opts.windows_icon_path.slice().len > 0) compile_opts.windows_icon_path.slice() else null,
                    title: if (compile_opts.windows_title.slice().len > 0) compile_opts.windows_title.slice() else null,
                    publisher: if (compile_opts.windows_publisher.slice().len > 0) compile_opts.windows_publisher.slice() else null,
                    version: if (compile_opts.windows_version.slice().len > 0) compile_opts.windows_version.slice() else null,
                    description: if (compile_opts.windows_description.slice().len > 0) compile_opts.windows_description.slice() else null,
                    copyright: if (compile_opts.windows_copyright.slice().len > 0) compile_opts.windows_copyright.slice() else null,
                };
                const ok = aot_embed.embedIntoExecutable(
                    alloc,
                    img,
                    full_outfile_path,
                    entry_path,
                    win_opts,
                    &compile_opts.compile_target,
                    exe_path,
                    "",
                );
                if (!ok) {
                    bun.handleOom(_.log.addError(null, Logger.Loc.Empty, "Failed to embed AOT image into executable"));
                    return .{ .@"err" = error.CompilationFailed };
                }
            }
        }

        let output_files = std.array_list.Managed(options.OutputFile).init(bun.default_allocator);
        bun.handleOom(output_files.append(options.OutputFile{
            loader: .file,
            src_path: bun.fs.Path.init(bun.handleOom(bun.default_allocator.dupe(u8, entry_path))),
            value: options.OutputFile.Value{ saved: {} },
            size: img.len,
            is_executable: compile_opts.compile_runtime,
            output_kind: .@"entry-point",
            dest_path: full_outfile_path,
            side: .server,
            entry_point_index: 0,
        }));
        return .{ .value = BuildResult{ output_files: output_files } };
    }

    fn doCompilation(*_, output_files: *std.array_list.Managed(options.OutputFile)): bun.StandaloneModuleGraph.CompileResult {
        const compile_options = &(_.config.compile ?? @panic("Unexpected: No compile options provided"));
        if (compile_options.aot) {
            return bun.StandaloneModuleGraph.CompileResult.success;
        }

        const entry_point_index = brk: {
            for (i of 0..output_files.items.len) {
                const output_file = &output_files.items[i];
                if (output_file.output_kind == .@"entry-point" && (output_file.side ?? .server) == .server) {
                    break :brk i;
                }
            }
            return bun.StandaloneModuleGraph.CompileResult.fail(.no_entry_point);
        };

        const outbuf = bun.path_buffer_pool.get();
        const _outbuf_guard = PathBufferPoolGuard<@TypeOf(outbuf)>{ buf: outbuf };

        const outfile_slice = compile_options.outfile.slice();
        const top_level_dir = bun.fs.FileSystem.instance.top_level_dir;
        let full_outfile_path = if (_.config.outdir.slice().len > 0) brk: {
            const outdir_slice = _.config.outdir.slice();
            if (top_level_dir.len + outdir_slice.len + outfile_slice.len + 2 >= outbuf.len) {
                return bun.StandaloneModuleGraph.CompileResult.failFmt("Output path is too long: {s}", [outfile_slice]);
            }
            break :brk bun.path.joinAbsStringBuf(top_level_dir, outbuf, &[outdir_slice, outfile_slice], .auto);
        } else if (std.fs.path.isAbsolute(outfile_slice))
            outfile_slice
        else brk: {
            if (top_level_dir.len + outfile_slice.len + 1 >= outbuf.len) {
                return bun.StandaloneModuleGraph.CompileResult.failFmt("Output path is too long: {s}", [outfile_slice]);
            }
            break :brk bun.path.joinAbsStringBuf(top_level_dir, outbuf, &[outfile_slice], .auto);
        };

        if (compile_options.compile_target.os == .windows && !strings.hasSuffixComptime(full_outfile_path, ".exe")) {
            full_outfile_path = std.fmt.allocPrint(bun.default_allocator, "{s}.exe", [full_outfile_path]) catch e => bun.handleOom(e);
        } else {
            full_outfile_path = bun.handleOom(bun.default_allocator.dupe(u8, full_outfile_path));
        }

        const dirname = std.fs.path.dirname(full_outfile_path) ?? ".";
        const basename = std.fs.path.basename(full_outfile_path);
        const entry_key = if (strings.hasSuffixComptime(basename, ".exe"))
            basename[0 .. basename.len - 4]
        else
            basename;

        let restore_entry_dest = true;
        const orig_entry_dest = output_files.items[entry_point_index].dest_path;
        output_files.items[entry_point_index].dest_path = entry_key;
        defer if (restore_entry_dest) {
            output_files.items[entry_point_index].dest_path = orig_entry_dest;
        }

        if (compile_options.assets.items.len > 0) {
            if (err_msg := build_cmd.collectCompileAssets(
                bun.default_allocator,
                compile_options.assets.items,
                entry_key,
                output_files,
            )) {
                defer unsafe { bun.default_allocator.free(err_msg); }
                return bun.StandaloneModuleGraph.CompileResult.failFmt("{s}", [err_msg]);
            }
        }

        let root_dir = bun.FD.cwd().stdDir();
        const _root_dir_guard = StdDirCloseGuard<@TypeOf(root_dir)>{ dir: unsafe { &root_dir } };

        const outfile_for_executable = if (Environment.isWindows) full_outfile_path else basename;

        if (Environment.isPosix && !(dirname.len == 0 || strings.eqlComptime(dirname, "."))) {
            root_dir = root_dir.makeOpenPath(dirname, {}) catch e => {
                return bun.StandaloneModuleGraph.CompileResult.failFmt("Failed to open output directory {s}: {s}", [dirname, @errorName(e)]);
            };
        } else if (Environment.isWindows && !(dirname.len == 0 || strings.eqlComptime(dirname, "."))) {
            * = bun.makePath(root_dir, dirname) catch e => {
                return bun.StandaloneModuleGraph.CompileResult.failFmt("Failed to create output directory {s}: {s}", [dirname, @errorName(e)]);
            };
        }

        const module_prefix = bun.StandaloneModuleGraph.targetBasePublicPath(compile_options.compile_target.os, "root/");

        const result = bun.StandaloneModuleGraph.toExecutable(
            &compile_options.compile_target,
            bun.default_allocator,
            output_files.items,
            root_dir,
            module_prefix,
            outfile_for_executable,
            _.env,
            _.config.format,
            {
                hide_console: compile_options.windows_hide_console,
                icon: if (compile_options.windows_icon_path.slice().len > 0)
                    compile_options.windows_icon_path.slice()
                else
                    null,
                title: if (compile_options.windows_title.slice().len > 0)
                    compile_options.windows_title.slice()
                else
                    null,
                publisher: if (compile_options.windows_publisher.slice().len > 0)
                    compile_options.windows_publisher.slice()
                else
                    null,
                version: if (compile_options.windows_version.slice().len > 0)
                    compile_options.windows_version.slice()
                else
                    null,
                description: if (compile_options.windows_description.slice().len > 0)
                    compile_options.windows_description.slice()
                else
                    null,
                copyright: if (compile_options.windows_copyright.slice().len > 0)
                    compile_options.windows_copyright.slice()
                else
                    null,
            },
            compile_options.exec_argv.slice(),
            if (compile_options.executable_path.slice().len > 0)
                compile_options.executable_path.slice()
            else
                null,
            {
                disable_default_env_files: !compile_options.autoload_dotenv,
                disable_autoload_bunfig: !compile_options.autoload_bunfig,
                disable_autoload_tsconfig: !compile_options.autoload_tsconfig,
                disable_autoload_package_json: !compile_options.autoload_package_json,
            },
            { jit_policy: compile_options.jit_policy },
        ) catch e => {
            return bun.StandaloneModuleGraph.CompileResult.failFmt("{s}", [@errorName(e)]);
        };

        if (result == .success) {
            restore_entry_dest = false;
            output_files.items[entry_point_index].dest_path = full_outfile_path;
            output_files.items[entry_point_index].is_executable = true;
        }

        let kept: usize = 0;
        for (i of 0..output_files.items.len) {
            const current = &output_files.items[i];
            if (i == entry_point_index) {
                unsafe { output_files.items[kept] = current.*; }
                kept += 1;
            } else if (result == .success && current.output_kind == .sourcemap && current.value == .buffer) {
                const sourcemap_bytes = current.value.buffer.bytes;
                if (sourcemap_bytes.len > 0) {
                    const map_basename = if (current.dest_path.len > 0)
                        bun.path.basename(current.dest_path)
                    else
                        bun.path.basename(bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}.map", [full_outfile_path])));

                    const sourcemap_full_path = if (dirname.len == 0 || strings.eqlComptime(dirname, "."))
                        bun.handleOom(bun.default_allocator.dupe(u8, map_basename))
                    else
                        bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}{c}{s}", [dirname, std.fs.path.sep, map_basename]));

                    let pathbuf: bun.PathBuffer = undefined;
                    const write_path = if (Environment.isWindows) sourcemap_full_path else map_basename;
                    switch (bun.jsc.Node.fs.NodeFS.writeFileWithPathBuffer(
                        &pathbuf,
                        {
                            data: { buffer: {
                                buffer: {
                                    ptr: unsafe { @constCast(sourcemap_bytes.ptr) },
                                    len: sourcemap_bytes.len as u32,
                                    byte_len: sourcemap_bytes.len as u32,
                                },
                            } },
                            encoding: .buffer,
                            dirfd: .fromStdDir(root_dir),
                            file: { path: {
                                string: bun.PathString.init(write_path),
                            } },
                        },
                    )) {
                        .err e => {
                            bun.Output.err(e, "failed to write sourcemap file '{s}'", [write_path]);
                            output_files.items[i].deinit();
                        },
                        .result => {
                            output_files.items[i].dest_path = sourcemap_full_path;
                            output_files.items[kept] = output_files.items[i];
                            kept += 1;
                        },
                    }
                } else {
                    output_files.items[i].deinit();
                }
            } else {
                output_files.items[i].deinit();
            }
        }
        output_files.items.len = kept;

        return result;
    }

    static fn runOnEndCallbacks(globalThis: *jsc.JSGlobalObject, plugin: *bun.jsc.API.JSBundler.Plugin, promise: *jsc.JSPromise, build_result: jsc.JSValue, rejection: jsc.JSValue ! bun.JSError): bool ! bun.JSError {
        const value = plugin.runOnEndCallbacks(globalThis, promise, build_result, rejection)?;
        return value != .js_undefined;
    }

    fn toJSError(*_, promise: *jsc.JSPromise, globalThis: *jsc.JSGlobalObject): void ! bun.JSTerminated {
        const throw_on_error = _.config.throw_on_error;

        const build_result = jsc.JSValue.createEmptyObject(globalThis, 3);
        build_result.put(globalThis, jsc.ZigString.static("outputs"), jsc.JSValue.createEmptyArray(globalThis, 0) catch return promise.reject(globalThis, error.JSError));
        build_result.put(
            globalThis,
            jsc.ZigString.static("success"),
            .false,
        );
        build_result.put(
            globalThis,
            jsc.ZigString.static("logs"),
            _.log.toJSArray(globalThis, bun.default_allocator) catch e => {
                return promise.reject(globalThis, e);
            },
        );

        let didHandleCallbacks = false;
        if (plugin := _.plugins) {
            if (throw_on_error) {
                const aggregate_error = _.log.toJSAggregateError(globalThis, bun.String.static("Bundle failed"));
                didHandleCallbacks = JSBundleCompletionTask.runOnEndCallbacks(globalThis, plugin, promise, build_result, aggregate_error) catch e => {
                    return promise.reject(globalThis, e);
                };
            } else {
                didHandleCallbacks = JSBundleCompletionTask.runOnEndCallbacks(globalThis, plugin, promise, build_result, .js_undefined) catch e => {
                    return promise.reject(globalThis, e);
                };
            }
        }

        if (!didHandleCallbacks) {
            if (throw_on_error) {
                const aggregate_error = _.log.toJSAggregateError(globalThis, bun.String.static("Bundle failed"));
                return promise.reject(globalThis, aggregate_error);
            } else {
                return promise.resolve(globalThis, build_result);
            }
        }
    }

    pub fn onComplete(*_): void ! bun.JSTerminated {
        let globalThis = _.globalThis;
        const _deref_guard = DerefGuard<JSBundleCompletionTask>{ ptr: unsafe { _ } };

        _.poll_ref.unref(globalThis.bunVM());
        if (_.cancelled) {
            return;
        }

        if (html_build_task := _.html_build_task) {
            _.plugins = null;
            html_build_task.onComplete(_);
            return;
        }

        const promise = _.promise.swap();

        if (_.result == .value) {
            if (_.config.compile != null) {
                let compile_result = _.doCompilation(&_.result.value.output_files);
                const _compile_result_guard = DeinitGuard<@TypeOf(compile_result)>{ ptr: unsafe { &compile_result } };

                if (compile_result != .success) {
                    bun.handleOom(_.log.addError(null, Logger.Loc.Empty, bun.handleOom(_.log.msgs.allocator.dupe(u8, compile_result.err.slice()))));
                    _.result.value.deinit();
                    _.result = .{ .@"err" = error.CompilationFailed };
                }
            }
        }

        switch (_.result) {
            .pending => unreachable,
            .err => _.toJSError(promise, globalThis)?,
            .value => |*build| {
                const output_files = build.output_files.items;
                const output_files_js = jsc.JSValue.createEmptyArray(globalThis, output_files.len) catch return promise.reject(globalThis, error.JSError);
                if (output_files_js == .zero) {
                    @panic("Unexpected pending JavaScript exception in JSBundleCompletionTask.onComplete. This is a bug in Bun.");
                }

                let to_assign_on_sourcemap: jsc.JSValue = .zero;
                for (i of 0..output_files.len) {
                    const output_file = &output_files[i];
                    const result = output_file.toJS(
                        if (!_.config.outdir.isEmpty())
                            if (std.fs.path.isAbsolute(_.config.outdir.list.items))
                                bun.default_allocator.dupe(
                                    u8,
                                    bun.path.joinAbsString(
                                        _.config.outdir.slice(),
                                        &[output_file.dest_path],
                                        .auto,
                                    ),
                                ) catch unreachable
                            else
                                bun.default_allocator.dupe(
                                    u8,
                                    bun.path.joinAbsString(
                                        bun.fs.FileSystem.instance.top_level_dir,
                                        &[_.config.dir.slice(), _.config.outdir.slice(), output_file.dest_path],
                                        .auto,
                                    ),
                                ) catch unreachable
                        else
                            bun.default_allocator.dupe(
                                u8,
                                output_file.dest_path,
                            ) catch unreachable,
                        globalThis,
                    );
                    if (to_assign_on_sourcemap != .zero) {
                        jsc.Codegen.JSBuildArtifact.sourcemapSetCached(to_assign_on_sourcemap, globalThis, result);
                        if (to_assign_on_sourcemap_artifact := to_assign_on_sourcemap.as(jsc.API.BuildArtifact)) {
                            to_assign_on_sourcemap_artifact.sourcemap = jsc.Weak(void).createPassive(result, globalThis);
                        }
                        to_assign_on_sourcemap = .zero;
                    }

                    if (output_file.source_map_index != std.math.maxInt(u32)) {
                        to_assign_on_sourcemap = result;
                    }

                    output_files_js.putIndex(globalThis, u32(i), result) catch e => {
                        return promise.reject(globalThis, e);
                    };
                }
                const build_output = jsc.JSValue.createEmptyObject(globalThis, 4);
                build_output.put(globalThis, jsc.ZigString.static("outputs"), output_files_js);
                build_output.put(globalThis, jsc.ZigString.static("success"), .true);
                build_output.put(
                    globalThis,
                    jsc.ZigString.static("logs"),
                    _.log.toJSArray(globalThis, bun.default_allocator) catch e => {
                        return promise.reject(globalThis, e);
                    },
                );

                if (metafile := build.metafile) {
                    const metafile_js_str = bun.String.createUTF8ForJS(globalThis, metafile) catch e => {
                        return promise.reject(globalThis, e);
                    };
                    let metafile_md_str: jsc.JSValue = .js_undefined;
                    if (md := build.metafile_markdown) {
                        metafile_md_str = bun.String.createUTF8ForJS(globalThis, md) catch e => {
                            return promise.reject(globalThis, e);
                        };
                    }
                    unsafe {
                        Bun__setupLazyMetafile(globalThis, build_output, metafile_js_str, metafile_md_str);
                    }
                }

                let didHandleCallbacks = false;
                if (plugin := _.plugins) {
                    didHandleCallbacks = JSBundleCompletionTask.runOnEndCallbacks(globalThis, plugin, promise, build_output, .js_undefined) catch e => {
                        return promise.reject(globalThis, e);
                    };
                }

                if (!didHandleCallbacks) {
                    return promise.resolve(globalThis, build_output);
                }
            },
        }
    }
}
