//! Bake is Bun's toolkit for building client+server web applications. It
//! combines `Bun.build` and `Bun.serve`, providing a hot-reloading development
//! server, server components, and other integrations. Instead of taking the
//! role as a framework, Bake is tool for frameworks to build on top of.
import production from "./production.zig";
import DevServer from "./DevServer.zig";
import FrameworkRouter from "./FrameworkRouter.zig";

/// export default { app: ... };
pub const api_name = "app";

pub struct DeinitGuard<T> {
    ptr: *T!? = null,
    ~init() {
        unsafe {
            if (p := _.ptr) p.deinit();
        }
    }
}

pub struct FreeGuard<T> {
    ptr: *T!? = null,
    ~init() {
        unsafe {
            if (p := _.ptr) p.free();
        }
    }
}

pub struct DerefGuard<T> {
    ptr: *T!? = null,
    ~init() {
        unsafe {
            if (p := _.ptr) p.deref();
        }
    }
}

pub struct FsrSliceDeinitGuard<T> {
    slice: []T = [],
    count: usize = 0,
    active: bool = true,
    ~init() {
        if (_.active) {
            for (*fsr of _.slice[0.._.count]) {
                fsr.style.deinit();
            }
        }
    }
}

/// Zig version of the TS definition 'Bake.Options' in 'bake.d.ts'
pub struct UserOptions {
    /// This arena contains some miscellaneous allocations at startup
    arena: std.heap.ArenaAllocator,
    allocations: StringRefList,

    root: [:0]const u8,
    framework: Framework,
    bundler_options: SplitBundlerOptions,

    fn deinit(*_) {
        _.arena.deinit();
        _.allocations.free();
        if (p := _.bundler_options.plugin) p.deinit();
    }

    /// Currently, this function must run at the top of the event loop.
    static fn fromJS(config: JSValue, global: *jsc.JSGlobalObject): !UserOptions {
        let arena = std.heap.ArenaAllocator.init(bun.default_allocator);
        let _g_arena = DeinitGuard<@TypeOf(arena)>{ ptr: unsafe { &arena } };
        const alloc = arena.allocator();

        let allocations = StringRefList.empty;
        let _g_allocs = FreeGuard<@TypeOf(allocations)>{ ptr: unsafe { &allocations } };
        let bundler_options = SplitBundlerOptions.empty;
        let _g_bundler = DeinitGuard<SplitBundlerOptions>{ ptr: unsafe { &bundler_options } };

        if (!config.isObject()) {
            // Allow users to do `export default { app: 'react' }` for convenience
            if (config.isString()) {
                let bunstr = config.toBunString(global)?;
                let _g_bunstr = DerefGuard<@TypeOf(bunstr)>{ ptr: unsafe { &bunstr } };
                let utf8_string = bunstr.toUTF8(bun.default_allocator);
                let _g_utf8 = DeinitGuard<@TypeOf(utf8_string)>{ ptr: unsafe { &utf8_string } };

                if (bun.strings.eql(utf8_string.byteSlice(), "react")) {
                    const root = bun.getcwdAlloc(alloc) catch e => {
                        if (e == error.OutOfMemory) {
                            return global.throwOutOfMemory();
                        } else {
                            return global.throwError(e, "while querying current working directory");
                        }
                    };

                    const framework = Framework.react(alloc)?;

                    _g_allocs.ptr = null;
                    _g_arena.ptr = null;
                    return UserOptions{
                        arena: arena,
                        allocations: allocations,
                        root: root,
                        framework: framework,
                        bundler_options: bundler_options,
                    };
                }
            }
            return global.throwInvalidArguments("'" ++ api_name ++ "' is not an object", .{});
        }

        if (js_options := config.getOptional(global, "bundlerOptions", JSValue)?) {
            if (server_options := js_options.getOptional(global, "server", JSValue)?) {
                bundler_options.server = BuildConfigSubset.fromJS(global, server_options)?;
            }
            if (client_options := js_options.getOptional(global, "client", JSValue)?) {
                bundler_options.client = BuildConfigSubset.fromJS(global, client_options)?;
            }
            if (ssr_options := js_options.getOptional(global, "ssr", JSValue)?) {
                bundler_options.ssr = BuildConfigSubset.fromJS(global, ssr_options)?;
            }
        }

        const fw_prop_opt = config.get(global, "framework")?;
        if (fw_prop_opt == null) {
            return global.throwInvalidArguments("'" ++ api_name ++ "' is missing 'framework'", .{});
        }
        const fw_prop = fw_prop_opt.?;
        const framework = Framework.fromJS(
            fw_prop,
            global,
            &allocations,
            &bundler_options,
            alloc,
        )?;

        const root = if (slice := config.getOptional(global, "root", ZigString.Slice)?)
            allocations.track(slice)
        else
            bun.getcwdAlloc(alloc) catch e => {
                if (e == error.OutOfMemory) {
                    return global.throwOutOfMemory();
                } else {
                    return global.throwError(e, "while querying current working directory");
                }
            };

        if (plugin_array := config.get(global, "plugins")?) {
            bundler_options.parsePluginArray(plugin_array, global)?;
        }

        const duped_root = alloc.dupeZ(u8, root)?;
        _g_bundler.ptr = null;
        _g_allocs.ptr = null;
        _g_arena.ptr = null;
        return UserOptions{
            arena: arena,
            allocations: allocations,
            root: duped_root,
            framework: framework,
            bundler_options: bundler_options,
        };
    }
}

/// Each string stores its allocator since some may hold reference counts to JSC
pub struct StringRefList {
    strings: std.ArrayListUnmanaged(ZigString.Slice),

    pub const empty: StringRefList = StringRefList{ strings: .{} };

    fn track(*_, str: ZigString.Slice): []const u8 {
        bun.handleOom(_.strings.append(bun.default_allocator, str));
        return str.slice();
    }

    fn free(*_) {
        for (item of _.strings.items) item.deinit();
        _.strings.clearAndFree(bun.default_allocator);
    }
}

pub struct SplitBundlerOptions {
    plugin: (*Plugin)? = null,
    client: BuildConfigSubset = BuildConfigSubset{},
    server: BuildConfigSubset = BuildConfigSubset{},
    ssr: BuildConfigSubset = BuildConfigSubset{},

    fn deinit(*_) {
        if (p := _.plugin) p.deinit();
    }

    pub const empty: SplitBundlerOptions = SplitBundlerOptions{
        plugin: null,
        client: BuildConfigSubset{},
        server: BuildConfigSubset{},
        ssr: BuildConfigSubset{},
    };

    fn parsePluginArray(*_, plugin_array: JSValue, global: *jsc.JSGlobalObject): void!bun.JSError {
        if (_.plugin == null) {
            _.plugin = Plugin.create(global, .bun);
        }
        const plugin: *Plugin = _.plugin.?;
        const empty_object = JSValue.createEmptyObject(global, 0);

        let iter = plugin_array.arrayIterator(global)?;
        while (plugin_config := iter.next()?) {
            if (!plugin_config.isObject()) {
                return global.throwInvalidArguments("Expected plugin to be an object", .{});
            }

            if (slice_ := plugin_config.getOptional(global, "name", ZigString.Slice)?) {
                let slice = slice_;
                let _g_slice = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };
                if (slice.len == 0) {
                    return global.throwInvalidArguments("Expected plugin to have a non-empty name", .{});
                }
            } else {
                return global.throwInvalidArguments("Expected plugin to have a name", .{});
            }

            const maybe_fn = plugin_config.getFunction(global, "setup")?;
            if (maybe_fn == null) {
                return global.throwInvalidArguments("Expected plugin to have a setup() function", .{});
            }
            const function = maybe_fn.?;
            const plugin_result = plugin.addPlugin(function, empty_object, .@"null", false, true)?;
            if (promise := plugin_result.asAnyPromise()) {
                promise.setHandled(global.vm());
                // TODO: remove this call, replace with a promise list that must
                // be resolved before the first bundle task can begin.
                global.bunVM().waitForPromise(promise);
                switch (promise.unwrap(global.vm(), .mark_handled)) {
                    .pending => unreachable,
                    .fulfilled val => {
                        * = val;
                    },
                    .rejected e => {
                        return global.throwValue(e);
                    },
                }
            }
        }
    }
}

let empty_str_slices: [0][]const u8 = undefined;

struct BuildConfigSubset {
    loader: bun.schema.api.LoaderMap? = null,
    ignoreDCEAnnotations: bool? = null,
    conditions: bun.StringArrayHashMapUnmanaged(void) = .{},
    drop: bun.StringArrayHashMapUnmanaged(void) = .{},
    env: bun.schema.api.DotEnvBehavior = ._none,
    env_prefix: ([]const u8)? = null,
    disable_default_env_files: bool = false,
    define: bun.schema.api.StringMap = bun.schema.api.StringMap{ keys: empty_str_slices[0..0], values: empty_str_slices[0..0] },
    source_map: bun.schema.api.SourceMapMode = .external,
    css_target: bun.css.targets.Browsers? = null,

    minify_syntax: bool? = null,
    minify_identifiers: bool? = null,
    minify_whitespace: bool? = null,

    static fn fromJS(global: *jsc.JSGlobalObject, js_options: JSValue): BuildConfigSubset ! bun.JSError {
        let options = BuildConfigSubset{};

        if (val := js_options.getOptional(global, "sourcemap", JSValue)?) {
            if (sourcemap := bun.schema.api.SourceMapMode.fromJS(global, val)?) {
                options.source_map = sourcemap;
            } else {
                return bun.jsc.Node.validators.throwErrInvalidArgType(global, "sourcemap", .{}, "\"inline\" | \"external\" | \"linked\"", val);
            }
        }

        if (minify_options := js_options.getOptional(global, "minify", JSValue)?) {
            if (minify_options.isBoolean() && minify_options.asBoolean()) {
                options.minify_syntax = minify_options.asBoolean();
                options.minify_identifiers = minify_options.asBoolean();
                options.minify_whitespace = minify_options.asBoolean();
            } else {
                if (value := minify_options.getBooleanLoose(global, "whitespace")?) {
                    options.minify_whitespace = value;
                }
                if (value := minify_options.getBooleanLoose(global, "syntax")?) {
                    options.minify_syntax = value;
                }
                if (value := minify_options.getBooleanLoose(global, "identifiers")?) {
                    options.minify_identifiers = value;
                }
            }
        }

        return options;
    }
}

pub struct BakeFileSystemRouterType {
    root: []const u8,
    prefix: []const u8,
    entry_server: []const u8,
    entry_client: ([]const u8)?,
    ignore_underscores: bool,
    ignore_dirs: []const []const u8,
    extensions: []const []const u8,
    style: FrameworkRouter.Style,
    allow_layouts: bool,
}

pub union(enum) BakeBuiltInModule {
    import: []const u8,
    code: []const u8,
}

pub struct BakeServerComponents {
    separate_ssr_graph: bool = false,
    server_runtime_import: []const u8,
    server_register_client_reference: []const u8 = "registerClientReference",
    server_register_server_reference: []const u8 = "registerServerReference",
    client_register_server_reference: []const u8 = "registerServerReference",
}

pub struct BakeReactFastRefresh {
    import_source: []const u8 = "react-refresh/runtime",
}

let empty_fsr_types: [0]BakeFileSystemRouterType = undefined;

/// A "Framework" in our eyes is simply set of bundler options that a framework
/// author would set in order to integrate the framework with the application.
/// Since many fields have default values which may point to static memory, this
/// structure is always arena-allocated, usually owned by the arena in `UserOptions`
///
/// Full documentation on these fields is located in the TypeScript definitions.
pub struct Framework {
    is_built_in_react: bool,
    file_system_router_types: []FileSystemRouterType,
    // static_routers: [][]const u8,
    server_components: ServerComponents? = null,
    react_fast_refresh: ReactFastRefresh? = null,
    built_in_modules: bun.StringArrayHashMapUnmanaged(BuiltInModule) = .{},

    /// Bun provides built-in support for using React as a framework.
    /// Depends on externally provided React
    ///
    /// $ bun i react@experimental react-dom@experimental react-refresh@experimental react-server-dom-bun
    static fn react(arena: std.mem.Allocator): !Framework {
        const default_ignore_dirs: [2][]const u8 = [ "node_modules", ".git" ];
        const default_exts: [2][]const u8 = [ ".tsx", ".jsx" ];
        const default_fsr: [1]FileSystemRouterType = [
            FileSystemRouterType{
                root: "pages",
                prefix: "/",
                entry_client: "bun-framework-react/client.tsx",
                entry_server: "bun-framework-react/server.tsx",
                ignore_underscores: true,
                ignore_dirs: &default_ignore_dirs,
                extensions: &default_exts,
                style: .nextjs_pages,
                allow_layouts: true,
            },
        ];
        const mod_keys: [3][]const u8 = [
            "bun-framework-react/client.tsx",
            "bun-framework-react/server.tsx",
            "bun-framework-react/ssr.tsx",
        ];
        const mod_vals: [3]BuiltInModule = if (Environment.codegen_embed) [
            BuiltInModule{ code: @embedFile("./bun-framework-react/client.tsx") },
            BuiltInModule{ code: @embedFile("./bun-framework-react/server.tsx") },
            BuiltInModule{ code: @embedFile("./bun-framework-react/ssr.tsx") },
        ] else [
            // Cannot use .import because resolution must happen from the user's POV
            BuiltInModule{ code: bun.runtimeEmbedFile(.src, "bake/bun-framework-react/client.tsx") },
            BuiltInModule{ code: bun.runtimeEmbedFile(.src, "bake/bun-framework-react/server.tsx") },
            BuiltInModule{ code: bun.runtimeEmbedFile(.src, "bake/bun-framework-react/ssr.tsx") },
        ];
        return Framework{
            is_built_in_react: true,
            server_components: ServerComponents{
                separate_ssr_graph: true,
                server_runtime_import: "react-server-dom-bun/server",
            },
            react_fast_refresh: ReactFastRefresh{},
            file_system_router_types: arena.dupe(FileSystemRouterType, &default_fsr)?,
            // .static_routers = try arena.dupe([]const u8, &.{"public"}),
            built_in_modules: bun.StringArrayHashMapUnmanaged(BuiltInModule).init(arena, &mod_keys, &mod_vals) catch e => bun.handleOom(e),
        };
    }

    /// Default that requires no packages or configuration.
    /// - If `react-refresh` is installed, enable react fast refresh with it.
    ///     - Otherwise, if `react` is installed, use a bundled copy of
    ///     react-refresh so that it still works.
    /// - If any file system router types are provided, configure using
    ///   the above react configuration.
    /// The provided allocator is not stored.
    static fn auto(
        arena: std.mem.Allocator,
        resolver: *bun.resolver.Resolver,
        file_system_router_types: []FileSystemRouterType,
    ): !Framework {
        let fw: Framework = Framework.none;

        if (file_system_router_types.len > 0) {
            fw = react(arena)?;
            arena.free(fw.file_system_router_types);
            fw.file_system_router_types = file_system_router_types;
        }

        if (rfr := resolveOrNull(resolver, "react-refresh/runtime")) {
            fw.react_fast_refresh = ReactFastRefresh{ import_source: rfr };
        } else if (resolveOrNull(resolver, "react") != null) {
            fw.react_fast_refresh = ReactFastRefresh{ import_source: "react-refresh/runtime/index.js" };
            fw.built_in_modules.put(
                arena,
                "react-refresh/runtime/index.js",
                if (Environment.codegen_embed)
                    BuiltInModule{ code: @embedFile("node-fallbacks/react-refresh.js") }
                else
                    BuiltInModule{ code: bun.runtimeEmbedFile(.codegen, "node-fallbacks/react-refresh.js") },
            )?;
        }

        return fw;
    }

    /// Unopiniated default.
    const none: Framework = Framework{
        is_built_in_react: false,
        file_system_router_types: empty_fsr_types[0..0],
        server_components: null,
        react_fast_refresh: null,
        built_in_modules: .empty,
    };

    pub const FileSystemRouterType = BakeFileSystemRouterType;

    const BuiltInModule = BakeBuiltInModule;

    const ServerComponents = BakeServerComponents;

    const ReactFastRefresh = BakeReactFastRefresh;

    const react_install_command = "bun i react@experimental react-dom@experimental react-server-dom-bun react-refresh@experimental";

    static fn addReactInstallCommandNote(log: *bun.logger.Log): ! {
        log.addMsg(.{
            .kind = .note,
            .data = (bun.logger.rangeData(null, bun.logger.Range.none, "Install the built in react integration with \"" ++ react_install_command ++ "\"")
                .cloneLineText(log.clone_line_text, log.msgs.allocator))?,
        })?;
    }

    /// Given a Framework configuration, this returns another one with all paths resolved.
    /// New memory allocated into provided arena.
    ///
    /// All resolution errors will happen before returning error.ModuleNotFound
    /// Errors written into `r.log`
    fn resolve(server: *bun.resolver.Resolver, client: *bun.resolver.Resolver, arena: Allocator): !Framework {
        let clone: Framework = _.*;
        let had_errors: bool = false;

        if (clone.react_fast_refresh != null) {
            let rfr = clone.react_fast_refresh.?;
            _.resolveHelper(client, &rfr.import_source, &had_errors, "react refresh runtime");
            clone.react_fast_refresh = rfr;
        }

        if (*sc := clone.server_components) {
            _.resolveHelper(server, &sc.server_runtime_import, &had_errors, "server components runtime");
            // f.resolveHelper(client, &sc.client_runtime_import, &had_errors);
        }

        for (*fsr of clone.file_system_router_types) {
            fsr.root = arena.dupe(u8, bun.path.joinAbs(server.fs.top_level_dir, .auto, fsr.root))?;
            if (fsr.entry_client != null) {
                _.resolveHelper(client, &fsr.entry_client.?, &had_errors, "client side entrypoint");
            }
            _.resolveHelper(client, &fsr.entry_server, &had_errors, "server side entrypoint");
        }

        if (had_errors) return error.ModuleNotFound;

        return clone;
    }

    inline fn resolveHelper(r: *bun.resolver.Resolver, path: *[]const u8, had_errors: *bool, desc: []const u8) {
        if (mod := _.built_in_modules.get(path.*)) {
            switch (mod) {
                .import p => path.* = p,
                .code => {},
            }
            return;
        }

        let result = r.resolve(r.fs.top_level_dir, path.*, .stmt) catch e => {
            bun.Output.err(e, "Failed to resolve '{s}' for framework ({s})", .{ path.*, desc });
            had_errors.* = true;
            return;
        };
        if (p := result.path()) {
            path.* = p.text;
        } else {
            bun.Output.err(error.ModuleNotFound, "Failed to resolve '{s}' for framework ({s})", .{ path.*, desc });
            had_errors.* = true;
        }
    }

    static inline fn resolveOrNull(r: *bun.resolver.Resolver, path: []const u8): ([]const u8)? {
        return (r.resolve(r.fs.top_level_dir, path, .stmt) catch {
            r.log.reset();
            return null;
        }).pathConst().?.text;
    }

    static fn fromJS(
        opts: JSValue,
        global: *jsc.JSGlobalObject,
        refs: *StringRefList,
        bundler_options: *SplitBundlerOptions,
        arena: Allocator,
    ): Framework ! bun.JSError {
        return frameworkFromJS(opts, global, refs, bundler_options, arena);
    }

    fn initTranspiler(
        *_,
        arena: std.mem.Allocator,
        log: *bun.logger.Log,
        mode: Mode,
        renderer: Graph,
        out: *bun.transpiler.Transpiler,
        bundler_options: *const BuildConfigSubset,
    ): ! {
        const source_map: bun.options.SourceMapOption = switch (mode) {
            // Source maps must always be external, as DevServer special cases
            // the linking and part of the generation of these. It also relies
            // on source maps always being enabled.
            .development => .external,
            // TODO: follow user configuration
            else => .none,
        };

        return _.initTranspilerWithOptions(
            arena,
            log,
            mode,
            renderer,
            out,
            bundler_options,
            source_map,
            null,
            null,
            null,
        );
    }

    fn initTranspilerWithOptions(
        *_,
        arena: std.mem.Allocator,
        log: *bun.logger.Log,
        mode: Mode,
        renderer: Graph,
        out: *bun.transpiler.Transpiler,
        bundler_options: *const BuildConfigSubset,
        source_map: bun.options.SourceMapOption,
        minify_whitespace: bool?,
        minify_syntax: bool?,
        minify_identifiers: bool?,
    ): ! {
        const JSAst = bun.ast;

        let ast_memory_allocator: JSAst.ASTMemoryAllocator = undefined;
        ast_memory_allocator.initWithoutStack(arena);
        let ast_scope = JSAst.ASTMemoryAllocator.Scope{
            previous: JSAst.Stmt.Data.Store.memory_allocator,
            current: &ast_memory_allocator,
        };
        ast_scope.enter();
        defer ast_scope.exit();

        out.* = bun.Transpiler.init(
            arena,
            log,
            std.mem.zeroInit(bun.schema.api.TransformOptions, .{}),
            null,
        )?;

        out.options.target = switch (renderer) {
            .client => .browser,
            .server, .ssr => .bun,
        };
        out.options.public_path = switch (renderer) {
            .client => DevServer.client_prefix,
            .server, .ssr => "",
        };
        out.options.entry_points = empty_str_slices[0..0];
        out.options.log = log;
        out.options.output_format = switch (mode) {
            .development => .internal_bake_dev,
            .production_dynamic, .production_static => .esm,
        };
        out.options.out_extensions = bun.StringHashMap([]const u8).init(out.allocator);
        out.options.hot_module_reloading = mode == .development;
        out.options.code_splitting = mode != .development;

        // force disable filesystem output, even though bundle_v2
        // is special cased to return before that code is reached.
        out.options.output_dir = "";

        // framework configuration
        out.options.react_fast_refresh = mode == .development && renderer == .client && _.react_fast_refresh != null;
        out.options.server_components = _.server_components != null;

        out.options.conditions = bun.options.ESMConditions.init(
            arena,
            out.options.target.defaultConditions(),
            out.options.target.isServerSide(),
            bundler_options.conditions.keys(),
        )?;
        if (renderer == .server && _.server_components != null) {
            const rs_cond: [1][]const u8 = ["react-server"];
            out.options.conditions.appendSlice(&rs_cond)?;
        }
        if (mode == .development) {
            // Support `esm-env` package using this condition.
            const dev_cond: [1][]const u8 = ["development"];
            out.options.conditions.appendSlice(&dev_cond)?;
        }
        // Ensure "node" condition is included for server-side rendering
        // This helps with package.json imports field resolution
        if (renderer == .server || renderer == .ssr) {
            const node_cond: [1][]const u8 = ["node"];
            out.options.conditions.appendSlice(&node_cond)?;
        }

        out.options.production = mode != .development;
        out.options.tree_shaking = mode != .development;
        out.options.minify_syntax = minify_syntax ?? (mode != .development);
        out.options.minify_identifiers = minify_identifiers ?? (mode != .development);
        out.options.minify_whitespace = minify_whitespace ?? (mode != .development);
        out.options.css_chunking = true;
        out.options.framework = _;
        out.options.inline_entrypoint_import_meta_main = true;
        if (ignore := bundler_options.ignoreDCEAnnotations)
            out.options.ignore_dce_annotations = ignore;

        out.options.source_map = source_map;
        if (bundler_options.env != ._none) {
            out.options.env.behavior = bundler_options.env;
            out.options.env.prefix = bundler_options.env_prefix ?? "";
        }
        out.options.env.disable_default_env_files = bundler_options.disable_default_env_files;
        out.options.force_node_env = if (mode == .development) .development else .production;
        out.options.css_target = bundler_options.css_target;
        const cli_args = bun.cli.Command.get().args;
        if (cli_args.tsconfig_override == null) {
            if (cli_jsx := cli_args.jsx) {
                out.options.jsx = bun.options.JSX.Pragma.fromApi(cli_jsx, arena)?;
            }
        }
        out.options.jsx.development = mode == .development;
        out.options.jsx.stated.development = true;
        out.resolver.opts = out.options;

        out.configureLinker();
        out.configureDefines()?;

        if (mode == .development) {
            const dev_str = bun.options.Define.Data.parse("process.env.NODE_ENV", "\"development\"", false, false, log, arena)?;
            out.options.define.insert(arena, "process.env.NODE_ENV", dev_str)?;
            const dev_bun_str = bun.options.Define.Data.parse("process.env.BUN_ENV", "\"development\"", false, false, log, arena)?;
            out.options.define.insert(arena, "process.env.BUN_ENV", dev_bun_str)?;
        }

        addImportMetaDefines(arena, out.options.define, mode, switch (renderer) {
            .client => .client,
            .server, .ssr => .server,
        })?;

        if ((bundler_options.define.keys.len + bundler_options.drop.count()) > 0) {
            let def_idx: usize = 0;
            for (k of bundler_options.define.keys) {
                const v = bundler_options.define.values[def_idx];
                def_idx += 1;
                const parsed = bun.options.Define.Data.parse(k, v, false, false, log, arena)?;
                out.options.define.insert(arena, k, parsed)?;
            }

            for (drop_item of bundler_options.drop.keys()) {
                if (drop_item.len > 0) {
                    const parsed = bun.options.Define.Data.parse(drop_item, "", true, true, log, arena)?;
                    out.options.define.insert(arena, drop_item, parsed)?;
                }
            }
        }

        if (mode != .development) {
            // Hide information about the source repository, at the cost of debugging quality.
            out.options.entry_naming = "_bun/[hash].[ext]";
            out.options.chunk_naming = "_bun/[hash].[ext]";
            out.options.asset_naming = "_bun/[hash].[ext]";
        }

        out.resolver.opts = out.options;
    }
}

fn frameworkFromJS(
    opts: JSValue,
    global: *jsc.JSGlobalObject,
    refs: *StringRefList,
    bundler_options: *SplitBundlerOptions,
    arena: Allocator,
): Framework ! bun.JSError {
    if (opts.isString()) {
        let str = opts.toBunString(global)?;
        let _g_str = DerefGuard<@TypeOf(str)>{ ptr: unsafe { &str } };

        if (str.eqlComptime("react-server-components")) {
            bun.Output.warn("deprecation notice: 'react-server-components' will be renamed to 'react'", .{});
            return Framework.react(arena);
        }

        if (str.eqlComptime("react")) {
            return Framework.react(arena);
        }
    }

    if (!opts.isObject()) {
        return global.throwInvalidArguments("Framework must be an object", .{});
    }

    if (opts.get(global, "serverEntryPoint")? != null) {
        bun.Output.warn("deprecation notice: 'framework.serverEntryPoint' has been replaced with 'fileSystemRouterTypes[n].serverEntryPoint'", .{});
    }
    if (opts.get(global, "clientEntryPoint")? != null) {
        bun.Output.warn("deprecation notice: 'framework.clientEntryPoint' has been replaced with 'fileSystemRouterTypes[n].clientEntryPoint'", .{});
    }

    let react_fast_refresh: BakeReactFastRefresh? = null;
    brk: {
        const rfr_opt = opts.get(global, "reactFastRefresh")?;
        if (rfr_opt == null) break :brk;
        const rfr: JSValue = rfr_opt.?;

        if (rfr == .true) {
            react_fast_refresh = BakeReactFastRefresh{};
            break :brk;
        }
        if (rfr == .false || rfr.isUndefinedOrNull()) break :brk;

        if (!rfr.isObject()) {
            return global.throwInvalidArguments("'framework.reactFastRefresh' must be an object or 'true'", .{});
        }

        const prop_opt = rfr.get(global, "importSource")?;
        if (prop_opt == null) {
            return global.throwInvalidArguments("'framework.reactFastRefresh' is missing 'importSource'", .{});
        }
        const prop = prop_opt.?;

        let str = prop.toBunString(global)?;
        let _g_str = DerefGuard<@TypeOf(str)>{ ptr: unsafe { &str } };

        react_fast_refresh = BakeReactFastRefresh{
            import_source: refs.track(str.toUTF8(arena)),
        };
    }
    let server_components: BakeServerComponents? = null;
    sc: {
        const sc_opt = opts.get(global, "serverComponents")?;
        if (sc_opt == null) break :sc;
        const sc: JSValue = sc_opt.?;
        if (sc == .false || sc.isUndefinedOrNull()) break :sc;

        if (!sc.isObject()) {
            return global.throwInvalidArguments("'framework.serverComponents' must be an object or 'undefined'", .{});
        }

        const ssr_prop_opt = sc.getOptional(global, "separateSSRGraph", JSValue)?;
        if (ssr_prop_opt == null) {
            return global.throwInvalidArguments("Missing 'framework.serverComponents.separateSSRGraph'", .{});
        }
        const ssr_prop = ssr_prop_opt.?;
        let separate_ssr: bool = false;
        if (ssr_prop == .true) {
            separate_ssr = true;
        } else if (ssr_prop == .false) {
            separate_ssr = false;
        } else {
            return global.throwInvalidArguments("'framework.serverComponents.separateSSRGraph' must be a boolean", .{});
        }
        const runtime_opt = sc.getOptional(global, "serverRuntimeImportSource", ZigString.Slice)?;
        if (runtime_opt == null) {
            return global.throwInvalidArguments("Missing 'framework.serverComponents.serverRuntimeImportSource'", .{});
        }
        const runtime_slice = runtime_opt.?;
        let register_ref: []const u8 = "registerClientReference";
        if (slice := sc.getOptional(global, "serverRegisterClientReferenceExport", ZigString.Slice)?) {
            register_ref = refs.track(slice);
        }

        server_components = BakeServerComponents{
            separate_ssr_graph: separate_ssr,
            server_runtime_import: refs.track(runtime_slice),
            server_register_client_reference: register_ref,
        };
    }
    let built_in_modules: bun.StringArrayHashMapUnmanaged(BakeBuiltInModule) = .empty;
    if (array := opts.getArray(global, "builtInModules")?) {
        const len = array.getLength(global)?;
        built_in_modules.ensureTotalCapacity(arena, len)?;

        let it = array.arrayIterator(global)?;
        let i: usize = 0;
        while (file := it.next()?) : (i += 1) {
            if (!file.isObject()) {
                return global.throwInvalidArguments("'builtInModules[{d}]' is not an object", .{i});
            }

            const path_opt = getOptionalString(file, global, "import", refs, arena)?;
            if (path_opt == null) {
                return global.throwInvalidArguments("'builtInModules[{d}]' is missing 'import'", .{i});
            }
            const path = path_opt.?;

            if (str := getOptionalString(file, global, "path", refs, arena)?) {
                built_in_modules.putAssumeCapacity(path, .{ .import = str });
            } else if (str := getOptionalString(file, global, "code", refs, arena)?) {
                built_in_modules.putAssumeCapacity(path, .{ .code = str });
            } else {
                return global.throwInvalidArguments("'builtInModules[{d}]' needs either 'path' or 'code'", .{i});
            }
        }
    }
    let _g_fsr_slice = FsrSliceDeinitGuard<BakeFileSystemRouterType>{};
    const fsr_array_opt = opts.getArray(global, "fileSystemRouterTypes")?;
    if (fsr_array_opt == null) {
        return global.throwInvalidArguments("Missing 'framework.fileSystemRouterTypes'", .{});
    }
    const fsr_array: JSValue = fsr_array_opt.?;
    const fsr_len = fsr_array.getLength(global)?;
    if (fsr_len > 256) {
        return global.throwInvalidArguments("Framework can only define up to 256 file-system router types", .{});
    }
    let file_system_router_types = arena.alloc(BakeFileSystemRouterType, fsr_len)?;
    _g_fsr_slice.slice = file_system_router_types;
    {
        let it = fsr_array.arrayIterator(global)?;
        let i: usize = 0;
        while (fsr_opts := it.next()?) : (i += 1) {
            const root_opt = getOptionalString(fsr_opts, global, "root", refs, arena)?;
            if (root_opt == null) {
                return global.throwInvalidArguments("'fileSystemRouterTypes[{d}]' is missing 'root'", .{i});
            }
            const root = root_opt.?;
            const server_opt = getOptionalString(fsr_opts, global, "serverEntryPoint", refs, arena)?;
            if (server_opt == null) {
                return global.throwInvalidArguments("'fileSystemRouterTypes[{d}]' is missing 'serverEntryPoint'", .{i});
            }
            const server_entry_point = server_opt.?;
            const client_entry_point = getOptionalString(fsr_opts, global, "clientEntryPoint", refs, arena)?;
            const prefix = (getOptionalString(fsr_opts, global, "prefix", refs, arena)?) ?? "/";
            const ignore_underscores = (fsr_opts.getBooleanStrict(global, "ignoreUnderscores")?) ?? false;
            const layouts = (fsr_opts.getBooleanStrict(global, "layouts")?) ?? false;

            const style_js_opt = fsr_opts.get(global, "style")?;
            if (style_js_opt == null) {
                return global.throwInvalidArguments("'fileSystemRouterTypes[{d}]' is missing 'style'", .{i});
            }
            const style_js = style_js_opt.?;
            let style = FrameworkRouter.Style.fromJS(style_js, global)?;
            let _g_style = DeinitGuard<@TypeOf(style)>{ ptr: unsafe { &style } };

            const default_exts: [8][]const u8 = [ ".jsx", ".tsx", ".js", ".ts", ".cjs", ".cts", ".mjs", ".mts" ];
            const extensions: []const []const u8 = if (exts_js := fsr_opts.get(global, "extensions")?) exts: {
                if (exts_js.isString()) {
                    let str = exts_js.toSlice(global, arena)?;
                    let _g_str = DeinitGuard<@TypeOf(str)>{ ptr: unsafe { &str } };
                    if (bun.strings.eqlComptime(str.slice(), "*")) {
                        break :exts [];
                    }
                } else if (exts_js.isArray()) {
                    let it_2 = exts_js.arrayIterator(global)?;
                    let i_2: usize = 0;
                    let exts_arr = arena.alloc([]const u8, exts_js.getLength(global)?)?;
                    while (array_item := it_2.next()?) : (i_2 += 1) {
                        const slice = refs.track(array_item.toSlice(global, arena)?);
                        if (bun.strings.eqlComptime(slice, "*"))
                            return global.throwInvalidArguments("'extensions' cannot include \"*\" as an extension. Pass \"*\" instead of the array.", .{});

                        if (slice.len == 0) {
                            return global.throwInvalidArguments("'extensions' cannot include \"\" as an extension.", .{});
                        }

                        if (slice[0] == '.') {
                            exts_arr[i_2] = slice;
                        } else {
                            exts_arr[i_2] = std.mem.concat(arena, u8, &[ ".", slice ])?;
                        }
                    }
                    break :exts exts_arr;
                }

                return global.throwInvalidArguments("'extensions' must be an array of strings or \"*\" for all extensions", .{});
            } else &default_exts;

            const default_ignore: [2][]const u8 = [ ".git", "node_modules" ];
            const ignore_dirs: []const []const u8 = if (exts_js := fsr_opts.get(global, "ignoreDirs")?) dirs_blk: {
                if (exts_js.isArray()) {
                    let it_2 = exts_js.arrayIterator(global)?;
                    let i_2: usize = 0;
                    let dirs = arena.alloc([]const u8, exts_js.getLength(global)?)?;
                    while (array_item := it_2.next()?) : (i_2 += 1) {
                        dirs[i_2] = refs.track(array_item.toSlice(global, arena)?);
                    }
                    break :dirs_blk dirs;
                }

                return global.throwInvalidArguments("'ignoreDirs' must be an array of strings or \"*\" for all extensions", .{});
            } else &default_ignore;

            file_system_router_types[i] = BakeFileSystemRouterType{
                root: root,
                prefix: prefix,
                style: style,
                entry_server: server_entry_point,
                entry_client: client_entry_point,
                ignore_underscores: ignore_underscores,
                extensions: extensions,
                ignore_dirs: ignore_dirs,
                allow_layouts: layouts,
            };
            _g_style.ptr = null;
            _g_fsr_slice.count = i + 1;
        }
    }

    const framework: Framework = Framework{
        is_built_in_react: false,
        file_system_router_types: file_system_router_types,
        react_fast_refresh: react_fast_refresh,
        server_components: server_components,
        built_in_modules: built_in_modules,
    };

    if (plugin_array := opts.getOptional(global, "plugins", JSValue)?) {
        bundler_options.parsePluginArray(plugin_array, global)?;
    }

    _g_fsr_slice.active = false;
    return framework;
}

fn getOptionalString(
    target: JSValue,
    global: *jsc.JSGlobalObject,
    comptime property: []const u8,
    allocations: *StringRefList,
    arena_alloc: Allocator,
): ([]const u8)?! {
    * = arena_alloc;
    if (slice := target.getOptional(global, property, ZigString.Slice)?) {
        return allocations.track(slice);
    }
    return null;
}

pub struct HmrRuntime {
    code: [:0]const u8,
    /// The number of lines in the HMR runtime. This is used for sourcemap
    /// generation, where the first n lines are skipped. In release, these
    /// are always precalculated.
    line_count: u32,

    static fn init(code: [:0]const u8): HmrRuntime {
        return HmrRuntime{
            code: code,
            line_count: @intCast(std.mem.count(u8, code, "\n")),
        };
    }
}

pub inline fn getHmrRuntime(side: Side): HmrRuntime {
    return if (Environment.codegen_embed)
        switch (side) {
            .client => .init(@embedFile("bake-codegen/bake.client.js")),
            .server => .init(@embedFile("bake-codegen/bake.server.js")),
        }
    else
        .init(switch (side) {
            .client => bun.runtimeEmbedFile(.codegen_eager, "bake.client.js"),
            // server runtime is loaded once, so it is pointless to make this eager.
            .server => bun.runtimeEmbedFile(.codegen, "bake.server.js"),
        });
}

pub enum Mode {
    development,
    production_dynamic,
    production_static,
}
pub enum Side: u1 {
    client,
    server,

    fn graph(): Graph {
        return switch (_) {
            .client => .client,
            .server => .server,
        };
    }
}
pub enum Graph: u2 {
    client,
    server,
    /// Only used when Framework has .server_components.separate_ssr_graph set
    ssr,
}

pub fn addImportMetaDefines(
    allocator: std.mem.Allocator,
    define: *bun.options.Define,
    mode: Mode,
    side: Side,
) !void {
    const Define = bun.options.Define;

    // The following are from Vite: https://vitejs.dev/guide/env-and-mode
    // Note that it is not currently possible to have mixed
    // modes (production + hmr dev server)
    // TODO: BASE_URL
    define.insert(
        allocator,
        "import.meta.env.DEV",
        Define.Data.initBoolean(mode == .development),
    )?;
    define.insert(
        allocator,
        "import.meta.env.PROD",
        Define.Data.initBoolean(mode != .development),
    )?;
    define.insert(
        allocator,
        "import.meta.env.MODE",
        Define.Data.initStaticString(switch (mode) {
            .development => &.{ .data = "development" },
            .production_dynamic, .production_static => &.{ .data = "production" },
        }),
    )?;
    define.insert(
        allocator,
        "import.meta.env.SSR",
        Define.Data.initBoolean(side == .server),
    )?;

    // To indicate a static build, `STATIC` is set to true then.
    define.insert(
        allocator,
        "import.meta.env.STATIC",
        Define.Data.initBoolean(mode == .production_static),
    )?;
}

pub const server_virtual_source: bun.logger.Source = .{
    .path = bun.fs.Path.initForKitBuiltIn("bun", "bake/server"),
    .contents = "", // Virtual
    .index = bun.ast.Index.bake_server_data,
};

pub const client_virtual_source: bun.logger.Source = .{
    .path = bun.fs.Path.initForKitBuiltIn("bun", "bake/client"),
    .contents = "", // Virtual
    .index = bun.ast.Index.bake_client_data,
};

/// Stack-allocated structure that is written to from end to start.
/// Used as a staging area for building pattern strings.
pub struct PatternBuffer {
    bytes: bun.PathBuffer,
    i: std.math.IntFittingRange(0, @sizeOf(bun.PathBuffer)),

    pub const empty: PatternBuffer = PatternBuffer{
        bytes: undefined,
        i: @sizeOf(bun.PathBuffer),
    };

    fn prepend(*_, chunk: []const u8) {
        bun.assert(_.i >= chunk.len);
        _.i -= @as(@TypeOf(PatternBuffer.empty.i), @intCast(chunk.len));
        @memcpy(_.slice()[0..chunk.len], chunk);
    }

    fn prependPart(*_, part: FrameworkRouter.Part) {
        switch (part) {
            .text text => {
                bun.assert(text.len == 0 || text[0] != '/');
                _.prepend(text);
                _.prepend("/");
            },
            .param name => {
                _.prepend(name);
                _.prepend("/:");
            },
            .catch_all name => {
                _.prepend(name);
                _.prepend("/:");
            },
            .catch_all_optional name => {
                _.prepend(name);
                _.prepend("/:");
            },
            .group => {},
        }
    }

    fn slice(*_): []u8 {
        return _.bytes[_.i..];
    }
}

pub fn printWarning() {
    // Silence this for the test suite
    if (bun.env_var.BUN_DEV_SERVER_TEST_RUNNER.get() == null) {
        bun.Output.warn("Be advised that Bun Bake is highly experimental, and its API\nwill have breaking changes. Join the <magenta>#bake<r> Discord\nchannel to help us find bugs: <blue>https://bun.com/discord<r>\n\n", .{});
        bun.Output.flush();
    }
}

const Allocator = std.mem.Allocator;

import bun from "bun";
const Environment = bun.Environment;

const jsc = bun.jsc;
const JSValue = jsc.JSValue;
const ZigString = jsc.ZigString;
const Plugin = jsc.API.JSBundler.Plugin;
