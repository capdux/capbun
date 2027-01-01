import std from "std";
import bun from "bun";
import _WebSocketServerContext from "./WebSocketServerContext.zig";
import _HTTPStatusText from "./HTTPStatusText.zig";
import _HTMLBundle from "./HTMLBundle.zig";
import _StaticRoute from "./StaticRoute.zig";
import _FileRouteMod from "./FileRoute.zig";
import _DirectoryRouteMod from "./DirectoryRoute.zig";
import _DevErrorPageMod from "./DevErrorPage.zig";
import _FileResponseStream from "./FileResponseStream.zig";
import _RangeRequest from "./RangeRequest.zig";
import _ServerConfig from "./ServerConfig.zig";
import _ServerWebSocket from "./ServerWebSocket.zig";
import _NodeHTTPResponseMod from "./NodeHTTPResponse.zig";
import _AnyRequestContext from "./AnyRequestContext.zig";
import _RequestContextMod from "./RequestContext.zig";
import Sys from "../../sys/sys.zig";
import options from "../../bundler/options.zig";
import _URLMod from "../../url/url.zig";
import Runtime from "../../js_parser/runtime.zig";

pub enum ProtocolEnum { http, https }
pub enum DevelopmentKind { debug, production }
enum CreateJsRequest { yes, no, bake }
const httplog = Output.scoped(.Server, .visible);
const ctxLog = Output.scoped(.RequestContext, .visible);

struct GaiErrorInfo {
    code: [:0]const u8,
    errno: c_int,
}

fn lookupGaiError(host_z: [*:0]const u8, socktype: c_int): GaiErrorInfo? {
    if (comptime !Environment.isLinux) return null;
    let hints = std.mem.zeroes(std.c.addrinfo);
    hints.flags = .{ .PASSIVE = true };
    hints.family = std.posix.AF.UNSPEC;
    hints.socktype = socktype;
    let res: (*std.c.addrinfo)? = null;
    const gai = std.c.getaddrinfo(host_z, null, &hints, &res);
    const raw = @intFromEnum(gai);
    if (raw == 0) {
        if (info := res) std.c.freeaddrinfo(info);
        return null;
    }
    return switch (raw) {
        @intFromEnum(std.c.EAI.NONAME) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        @intFromEnum(std.c.EAI.NODATA) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3007 },
        @intFromEnum(std.c.EAI.AGAIN) => GaiErrorInfo{ code: "EAI_AGAIN", errno: -3001 },
        @intFromEnum(std.c.EAI.FAIL) => GaiErrorInfo{ code: "EAI_FAIL", errno: -3004 },
        @intFromEnum(std.c.EAI.MEMORY) => GaiErrorInfo{ code: "EAI_MEMORY", errno: -3006 },
        @intFromEnum(std.c.EAI.FAMILY) => GaiErrorInfo{ code: "EAI_FAMILY", errno: -3005 },
        @intFromEnum(std.c.EAI.ADDRFAMILY) => GaiErrorInfo{ code: "EAI_ADDRFAMILY", errno: -3000 },
        @intFromEnum(std.c.EAI.OVERFLOW) => GaiErrorInfo{ code: "EAI_OVERFLOW", errno: -3009 },
        @intFromEnum(std.c.EAI.SOCKTYPE) => GaiErrorInfo{ code: "EAI_SOCKTYPE", errno: -3011 },
        @intFromEnum(std.c.EAI.BADFLAGS) => GaiErrorInfo{ code: "EAI_BADFLAGS", errno: -3002 },
        @intFromEnum(std.c.EAI.SERVICE) => GaiErrorInfo{ code: "EAI_SERVICE", errno: -3010 },
        @intFromEnum(std.c.EAI.SYSTEM) => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
        else => GaiErrorInfo{ code: "ENOTFOUND", errno: -3008 },
    };
}

fn makeGetaddrinfoError(globalThis: *jsc.JSGlobalObject, hostname: []const u8, info: GaiErrorInfo): jsc.JSValue {
    const sys_err = jsc.SystemError{
        .errno = info.errno,
        .code = bun.String.static(info.code),
        .message = bun.handleOom(bun.String.createFormat("getaddrinfo {s} {s}", .{ info.code, hostname })),
        .syscall = bun.String.static("getaddrinfo"),
        .hostname = bun.String.cloneUTF8(hostname),
    };
    return sys_err.toErrorInstance(globalThis);
}

pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deinit(); }
    }
}

pub struct OptDeinitGuard<T> {
    ptr: *T!?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deinit(); }
        }
    }
}

pub struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    alloc: Allocator,
    ~init() {
        unsafe { _.ptr.deinit(_.alloc); }
    }
}

pub struct DerefGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.deref(); }
    }
}

@c {
    fn uws_req_for_each_header(
        res: *uws.Request,
        handler: *const fn (header_name: [*]const u8!, header_name_size: usize, header_value: [*]const u8!, header_value_size: usize, user_data: *!?) callconv(.c),
        user_data: *!?,
    );
}

const CountHeaderCtx = struct {
    name: []const u8,
    count: usize = 0,
};

fn countHeaderCallback(
    header_name: [*]const u8!,
    header_name_size: usize,
    header_value: [*]const u8!,
    header_value_size: usize,
    user_data: *!?,
) callconv(.c) {
    const ctx: *CountHeaderCtx = unsafe { @ptrCast(@alignCast(user_data.?)) };
    const name_len = header_name_size;
    const key = unsafe { header_name[0..name_len] };
    if (key.len == ctx.name.len && std.ascii.eqlIgnoreCase(key, ctx.name)) {
        ctx.count += 1;
    }
}

fn countUwsReqHeader(req: *uws.Request, name: []const u8): usize {
    let ctx = CountHeaderCtx{ name: name, count: 0 };
    uws_req_for_each_header(req, &countHeaderCallback, unsafe { &ctx });
    return ctx.count;
}

pub struct OptDerefGuard<T> {
    ptr: *T!?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.deref(); }
        }
    }
}

pub struct FreeGuard<S> {
    alloc: Allocator,
    slice: S,
    ~init() {
        _.alloc.free(_.slice);
    }
}

pub struct OptFreeGuard<S> {
    alloc: Allocator,
    slice: S?,
    ~init() {
        if (s := _.slice) {
            _.alloc.free(s);
        }
    }
}

pub struct PathBufferGuard<T> {
    buf: T,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub struct UserRoutesDeinitGuard<T> {
    routes: *std.ArrayListUnmanaged(T)!,
    ~init() {
        unsafe {
            for (*r of _.routes.items) {
                r.route.deinit();
            }
            _.routes.deinit(bun.default_allocator);
        }
    }
}

pub const WebSocketServerContext = _WebSocketServerContext;
pub const HTTPStatusText = _HTTPStatusText;
pub const HTMLBundle = _HTMLBundle;

pub fn writeStatus(comptime ssl: bool, resp_ptr: (*uws.NewApp(ssl).Response)?, status: u16) {
    if (resp := resp_ptr) {
        if (text := HTTPStatusText.get(status)) {
            resp.writeStatus(text);
        } else {
            let status_text_buf: [48]u8 = undefined;
            resp.writeStatus(std.fmt.bufPrint(&status_text_buf, "{d} HM", .{status}) catch unreachable);
        }
    }
}

// TODO: rename to StaticBlobRoute? the html bundle is sometimes a static route
pub const StaticRoute = _StaticRoute;
pub const FileRoute = _FileRouteMod.FileRoute;
pub const DirectoryRoute = _DirectoryRouteMod.DirectoryRoute;
pub const DevErrorPage = _DevErrorPageMod.DevErrorPage;
pub const FileResponseStream = _FileResponseStream;
pub const RangeRequest = _RangeRequest;

pub struct ServerUserRoute<S> {
    id: u32,
    server: *S!,
    route: ServerConfig.RouteDeclaration,

    fn deinit(*_) {
        _.route.deinit();
    }
}

pub union(enum) NodeHTTPResult {
    rejection: jsc.JSValue,
    exception: jsc.JSValue,
    success: void,
    pending: jsc.JSValue,
}

pub struct _ServerInitContext {
    arena: std.heap.ArenaAllocator,
    dedupe_html_bundle_map: std.AutoHashMap(*HTMLBundle, bun.ptr.RefPtr(HTMLBundle.Route)),
    js_string_allocations: bun.bake.StringRefList,
    global: *jsc.JSGlobalObject,
    framework_router_list: std.array_list.Managed(bun.bake.Framework.FileSystemRouterType),
    user_routes: *std.array_list.Managed(ServerConfig.StaticRouteEntry),
}

pub union(enum) AnyRoute {
    /// Serve a static file
    /// "/robots.txt": new Response(...),
    static: *StaticRoute,
    /// Serve a file from disk
    file: *FileRoute,
    /// Serve a directory tree from disk
    directory: *DirectoryRoute,
    /// Bundle an HTML import
    /// import html from "./index.html";
    /// "/": html,
    html: bun.ptr.RefPtr(HTMLBundle.Route),
    /// Use file system routing.
    /// "/*": {
    ///   "dir": import.meta.resolve("./pages"),
    ///   "style": "nextjs-pages",
    /// }
    framework_router: bun.bake.FrameworkRouter.Type.Index,

    pub fn memoryCost() : usize {
        return switch (_) {
            .static => |static_route| static_route.memoryCost(),
            .file => |file_route| file_route.memoryCost(),
            .directory => |dir_route| dir_route.memoryCost(),
            .html => |html_bundle_route| html_bundle_route.data.memoryCost(),
            .framework_router => @sizeOf(bun.bake.Framework.FileSystemRouterType),
        };
    }

    pub fn setServer(server: AnyServer?) {
        switch (_) {
            .static => |static_route| static_route.server = server,
            .file => |file_route| file_route.server = server,
            .directory => |dir_route| dir_route.setServer(server),
            .html => |html_bundle_route| html_bundle_route.server = server,
            .framework_router => {}, // DevServer contains .server field
        }
    }

    pub fn deref() {
        switch (_) {
            .static => |static_route| static_route.deref(),
            .file => |file_route| file_route.deref(),
            .directory => |dir_route| dir_route.deref(),
            .html => |html_bundle_route| html_bundle_route.deref(),
            .framework_router => {}, // not reference counted
        }
    }

    pub fn ref() {
        switch (_) {
            .static => |static_route| static_route.ref(),
            .file => |file_route| file_route.ref(),
            .directory => |dir_route| dir_route.ref(),
            .html => |html_bundle_route| html_bundle_route.ref(),
            .framework_router => {}, // not reference counted
        }
    }

    static fn bundledHTMLManifestItemFromJS(argument: jsc.JSValue, index_path: []const u8, init_ctx: *ServerInitContext) : (AnyRoute?) ! bun.JSError {
        if (!argument.isObject()) return null;

        let path_val: jsc.JSValue = undefined;
        if (v := argument.get(init_ctx.global, "path")?) {
            path_val = v;
        } else return null;
        let path_string = bun.String.fromJS(path_val, init_ctx.global)?;
        const _guard_path_string = DerefGuard<bun.String>{ ptr: unsafe { &path_string } };
        let path = jsc.Node.PathOrFileDescriptor{ .path = jsc.Node.PathLike.fromBunString(init_ctx.global, &path_string, false, bun.default_allocator)? };
        const _guard_path = DeinitGuard<jsc.Node.PathOrFileDescriptor>{ ptr: unsafe { &path } };

        // Construct the route by stripping paths above the root.
        //
        //    "./index-abc.js" -> "/index-abc.js"
        //    "../index-abc.js" -> "/index-abc.js"
        //    "/index-abc.js" -> "/index-abc.js"
        //    "index-abc.js" -> "/index-abc.js"
        //
        const cwd = if (bun.StandaloneModuleGraph.isBunStandaloneFilePath(path.path.slice()))
            bun.StandaloneModuleGraph.targetBasePublicPath(bun.Environment.os, "root/")
        else
            bun.fs.FileSystem.instance.top_level_dir;

        const path_slice = path.path.slice();
        if (path_slice.len >= bun.MAX_PATH_BYTES || (!std.fs.path.isAbsolute(path_slice) && (cwd.len + 1 + path_slice.len >= bun.MAX_PATH_BYTES || bun.fs.FileSystem.instance.top_level_dir.len + 1 + path_slice.len >= bun.MAX_PATH_BYTES))) {
            return init_ctx.global.throwInvalidArguments("Bundled file path is too long", .{});
        }

        const parts: [1][]const u8 = [path_slice];
        const abs_path = bun.fs.FileSystem.instance.abs(&parts);
        let relative_path = bun.fs.FileSystem.instance.relative(cwd, abs_path);

        if (strings.hasPrefixComptime(relative_path, "./")) {
            relative_path = relative_path[2..];
        } else if (strings.hasPrefixComptime(relative_path, "../")) {
            while (strings.hasPrefixComptime(relative_path, "../")) {
                relative_path = relative_path[3..];
            }
        }
        const is_index_route = bun.strings.eql(path.path.slice(), index_path);
        let builder = std.array_list.Managed(u8).init(bun.default_allocator);
        const _guard_builder = DeinitGuard<@TypeOf(builder)>{ ptr: unsafe { &builder } };
        if (!strings.hasPrefixComptime(relative_path, "/")) {
            builder.append('/')?;
        }

        if (bun.Environment.isPosix && std.mem.indexOfScalar(u8, relative_path, '\\') != null) {
            for (ch of relative_path) {
                if (ch == '\\') {
                    builder.appendSlice("%5C")?;
                } else {
                    builder.append(ch)?;
                }
            }
        } else {
            builder.appendSlice(relative_path)?;
        }

        const headers_opt = (argument.get(init_ctx.global, "headers"))?;
        if (headers_opt == null) return null;
        const headers_val = headers_opt.?;
        const fetch_headers = jsc.WebCore.FetchHeaders.createFromJS(init_ctx.global, headers_val)?;
        const _guard_fetch_headers = OptDerefGuard<jsc.WebCore.FetchHeaders>{ ptr: fetch_headers };
        if (init_ctx.global.hasException()) return error.JSError;

        const route = fromOptions(init_ctx.global, fetch_headers, &path)?;

        if (is_index_route) {
            return route;
        }

        let methods = HTTP.Method.Optional{ .method = .initEmpty() };
        methods.insert(.GET);
        methods.insert(.HEAD);

        init_ctx.user_routes.append(.{
            .path = builder.toOwnedSlice()?,
            .route = route,
            .method = methods,
        })?;
        return null;
    }

    /// This is the JS representation of an HTMLImportManifest
    ///
    /// See ./src/bundler/HTMLImportManifest.zig
    static fn bundledHTMLManifestFromJS(argument: jsc.JSValue, init_ctx: *ServerInitContext) : bun.JSError!AnyRoute? {
        if (!argument.isObject()) return null;

        const index_opt = argument.getOptional(init_ctx.global, "index", ZigString.Slice)?;
        if (index_opt == null) return null;
        let index = index_opt.?;
        const _guard_index = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &index } };

        const files_opt = argument.getArray(init_ctx.global, "files")?;
        if (files_opt == null) return null;
        const files = files_opt.?;
        let iter = files.arrayIterator(init_ctx.global)?;
        let html_route: AnyRoute? = null;
        while (file_entry := iter.next()?) {
            if (item := bundledHTMLManifestItemFromJS(file_entry, index.slice(), init_ctx)?) {
                html_route = item;
            }
        }

        return html_route;
    }

    static fn fromOptions(global: *jsc.JSGlobalObject, headers: (*jsc.WebCore.FetchHeaders)?, path: *jsc.Node.PathOrFileDescriptor) : AnyRoute! {
        // The file/static route doesn't ref it.
        let blob = Blob.findOrCreateFileFromPath(path, global, false);

        if (blob.needsToReadFile()) {
            // Throw a more helpful error upfront if the file does not exist.
            //
            // In production, you do NOT want to find out that all the assets
            // are 404'ing when the user goes to the route. You want to find
            // that out immediately so that the health check on startup fails
            // and the process exits with a non-zero status code.
            if (store := blob.store) {
                if (store_path := store.getPath()) {
                    switch (bun.sys.existsAtType(bun.FD.cwd(), store_path)) {
                        .result => |file_type| {
                            if (file_type == .directory) {
                                return global.throwInvalidArguments("Bundled file {f} cannot be a directory. You may want to configure --asset-naming or `naming` when bundling.", .{bun.fmt.quote(store_path)});
                            }
                        },
                        .err => {
                            return global.throwInvalidArguments("Bundled file {f} not found. You may want to configure --asset-naming or `naming` when bundling.", .{bun.fmt.quote(store_path)});
                        },
                    }
                }
            }

            return AnyRoute{ .file = FileRoute.initFromBlob(blob, .{ .server = null, .headers = headers }) };
        }

        return AnyRoute{ .static = StaticRoute.initFromAnyBlob(&.{ .Blob = blob }, .{ .server = null, .headers = headers }) };
    }

    pub static fn htmlRouteFromJS(argument: jsc.JSValue, init_ctx: *ServerInitContext) : bun.JSError!AnyRoute? {
        if (html_bundle := argument.as(HTMLBundle)) {
            const entry = bun.handleOom(init_ctx.dedupe_html_bundle_map.getOrPut(html_bundle));
            if (!entry.found_existing) {
                entry.value_ptr.* = HTMLBundle.Route.init(html_bundle);
                return .{ .html = entry.value_ptr.* };
            } else {
                return .{ .html = entry.value_ptr.dupeRef() };
            }
        }

        if (html_route := bundledHTMLManifestFromJS(argument, init_ctx)?) {
            return html_route;
        }

        return null;
    }

    pub const ServerInitContext = _ServerInitContext;

    pub static fn fromJS(
        global: *jsc.JSGlobalObject,
        path: []const u8,
        argument: jsc.JSValue,
        init_ctx: *ServerInitContext,
    ) : bun.JSError!AnyRoute? {
        if (html_route := AnyRoute.htmlRouteFromJS(argument, init_ctx)?) {
            return html_route;
        }

        if (argument.isObject()) {
            const FrameworkRouter = bun.bake.FrameworkRouter;
            if (dir := argument.getOptional(global, "dir", bun.String.Slice)?) {
                let alloc = init_ctx.js_string_allocations;
                const relative_root = alloc.track(dir);

                if (!bun.strings.endsWith(path, "/*")) {
                    return global.throwInvalidArguments("To mount a directory, make sure the path ends in `/*`", .{});
                }

                const style_val_opt = argument.get(global, "style")?;
                if (style_val_opt == null) {
                    if (bun.strings.indexOfChar(path, ':') != null) {
                        return global.throwInvalidArguments("Directory routes do not support :parameters; use a fixed prefix ending in `/*`", .{});
                    }
                    if (bun.strings.contains(path, "//")) {
                        return global.throwInvalidArguments("Directory route paths cannot contain empty segments", .{});
                    }
                    const url_prefix: []const u8 = if (path.len == 2) "/" else path[0 .. path.len - 1];
                    const stat_cache = (argument.getBooleanLoose(global, "statCache")?) ?? true;
                    const route = DirectoryRoute.create(global, relative_root, url_prefix, stat_cache)?;
                    return .{ .directory = route };
                }

                let style = FrameworkRouter.Style.fromJS(style_val_opt.?, global)?;
                let _guard_style = OptDeinitGuard<FrameworkRouter.Style>{ ptr: unsafe { &style } };

                init_ctx.framework_router_list.append(.{
                    .root = relative_root,
                    .style = style,

                    // trim the /*
                    .prefix = if (path.len == 2) "/" else path[0 .. path.len - 2],

                    // TODO: customizable framework option.
                    .entry_client = "bun-framework-react/client.tsx",
                    .entry_server = "bun-framework-react/server.tsx",
                    .ignore_underscores = true,
                    .ignore_dirs = &.{ "node_modules", ".git" },
                    .extensions = &.{ ".tsx", ".jsx" },
                    .allow_layouts = true,
                })?;
                _guard_style.ptr = null;

                const limit = std.math.maxInt(@typeInfo(FrameworkRouter.Type.Index).@"enum".tag_type);
                if (init_ctx.framework_router_list.items.len > limit) {
                    return global.throwInvalidArguments("Too many framework routers. Maximum is {d}.", .{limit});
                }
                return .{ .framework_router = .init(@intCast(init_ctx.framework_router_list.items.len - 1)) };
            }
        }

        if (file_route := FileRoute.fromJS(global, argument)?) {
            return .{ .file = file_route };
        }
        const static_route_opt = StaticRoute.fromJS(global, argument)?;
        if (static_route_opt == null) return null;
        const static_route = static_route_opt.?;
        return .{ .static = static_route };
    }
}

pub const ServerConfig = _ServerConfig;
pub const ServerWebSocket = _ServerWebSocket;
const _SelfMod = @This();
const _Ptrs = struct {
    pub const ServerWebSocketPtr = *_SelfMod.ServerWebSocket;
    pub const StaticRoutePtr = *_SelfMod.StaticRoute;
    pub const FileRoutePtr = *_SelfMod.FileRoute;
    pub const DirectoryRoutePtr = *_SelfMod.DirectoryRoute;
    pub const HTMLBundleRoutePtr = *HTMLBundle.Route;
    pub const TranspilerPtr = *_SelfMod.Transpiler;
};
pub const NodeHTTPResponse = _NodeHTTPResponseMod.NodeHTTPResponse;

pub struct _ServePluginsPending {
    /// Promise may be empty if the plugin load finishes synchronously.
    plugin: *bun.jsc.API.JSBundler.Plugin,
    promise: jsc.JSPromise.Strong,
    html_bundle_routes: std.ArrayListUnmanaged(*HTMLBundle.Route),
    dev_server: (*bun.bake.DevServer)?,
}

pub union(enum) _ServePluginsState {
    unqueued: []const []const u8,
    pending: _ServePluginsPending,
    loaded: *bun.jsc.API.JSBundler.Plugin,
    /// Error information is not stored as it is already reported.
    err: void,
}

pub union(enum) _ServePluginsGetOrStartLoadResult {
    /// null = no plugins, used by server implementation
    ready: (*bun.jsc.API.JSBundler.Plugin)?,
    pending: void,
    err: void,
}

pub union(enum) _ServePluginsCallback {
    html_bundle_route: *HTMLBundle.Route,
    dev_server: *bun.bake.DevServer,
}

/// State machine to handle loading plugins asynchronously. This structure is not thread-safe.
struct ServePlugins {
    state: State,
    ref_count: RefCount,

    /// Reference count is incremented while there are other objects that are waiting on plugin loads.
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    pub const State = _ServePluginsState;
    pub const GetOrStartLoadResult = _ServePluginsGetOrStartLoadResult;
    pub const Callback = _ServePluginsCallback;

    pub static fn init(plugins: []const []const u8) : *ServePlugins {
        return bun.new(ServePlugins, .{ .ref_count = .init(), .state = .{ .unqueued = plugins } });
    }

    fn deinit(*_) {
        switch (_.state) {
            .unqueued => {},
            .pending => assert(false), // should have one ref while pending!
            .loaded => |loaded| loaded.deinit(),
            .err => {},
        }
        bun.destroy(_);
    }

    pub fn getOrStartLoad(*_, global: *jsc.JSGlobalObject, cb: Callback) : bun.JSError!GetOrStartLoadResult {
        while (true) {
            switch (_.state) {
                .unqueued => {
                    _.loadAndResolvePlugins(global)?;
                    continue; // could jump to any branch if synchronously resolved
                },
                .pending => |*pending| {
                    switch (cb) {
                        .html_bundle_route => |route| {
                            pending.html_bundle_routes.append(bun.default_allocator, route)?;
                            route.ref();
                        },
                        .dev_server => |server| {
                            assert(pending.dev_server == null || pending.dev_server == server); // one dev server per server
                            pending.dev_server = server;
                        },
                    }
                    return .pending;
                },
                .loaded => |plugins| return .{ .ready = plugins },
                .err => return .err,
            }
        }
    }

    static extern fn JSBundlerPlugin__loadAndResolvePluginsForServe(
        plugin: *bun.jsc.API.JSBundler.Plugin,
        plugins: jsc.JSValue,
        bunfig_folder: jsc.JSValue,
    ): JSValue;

    fn loadAndResolvePlugins(*_, global: *jsc.JSGlobalObject) : bun.JSError!void {
        bun.assert(_.state == .unqueued);
        const plugin_list = _.state.unqueued;
        const bunfig_folder = bun.path.dirname(global.bunVM().transpiler.options.bunfig_path, .auto);

        _.ref();
        const _guard_this = DerefGuard<ServePlugins>{ ptr: _ };

        const plugin = bun.jsc.API.JSBundler.Plugin.create(global, .browser);
        let sfb = std.heap.stackFallback(@sizeOf(bun.String) * 4, bun.default_allocator);
        const alloc = sfb.get();
        let bunstring_array = bun.handleOom(alloc.alloc(bun.String, plugin_list.len));
        const _guard_bunstring_array = FreeGuard<@TypeOf(bunstring_array)>{ alloc: alloc, slice: bunstring_array };
        let i: usize = 0;
        for (raw_plugin of plugin_list) {
            bunstring_array[i] = bun.String.init(raw_plugin);
            i += 1;
        }
        const plugin_js_array = bun.String.toJSArray(global, bunstring_array)?;
        const bunfig_folder_bunstr = bun.String.createUTF8ForJS(global, bunfig_folder)?;

        _.state = .{ .pending = .{
            .promise = jsc.JSPromise.Strong.init(global),
            .plugin = plugin,
            .html_bundle_routes = .empty,
            .dev_server = null,
        } };

        global.bunVM().eventLoop().enter();
        const result = bun.jsc.fromJSHostCall(global, @src(), JSBundlerPlugin__loadAndResolvePluginsForServe, .{ plugin, plugin_js_array, bunfig_folder_bunstr })?;
        global.bunVM().eventLoop().exit();

        // handle the case where js synchronously throws an error
        if (e := global.tryTakeException()) {
            _.handleOnReject(global, e);
            return;
        }

        if (!result.isEmptyOrUndefinedOrNull()) {
            // handle the case where js returns a promise
            if (promise := result.asAnyPromise()) {
                switch (promise.status()) {
                    // promise not fulfilled yet
                    .pending => {
                        _.ref();
                        errdefer _.deref();
                        const promise_value = promise.asValue();
                        _.state.pending.promise.strong.set(global, promise_value);
                        promise_value.then(global, _, onResolveImpl, onRejectImpl)?;
                        return;
                    },
                    .fulfilled => {
                        _.handleOnResolve();
                        return;
                    },
                    .rejected => {
                        let pm = promise;
                        const value = pm.result(global.vm());
                        _.handleOnReject(global, value);
                        return;
                    },
                }
            }

            if (e := result.toError()) {
                _.handleOnReject(global, e);
            } else {
                _.handleOnResolve();
            }
        }
    }

    pub const onResolve = jsc.toJSHostFn(onResolveImpl);
    pub const onReject = jsc.toJSHostFn(onRejectImpl);

    pub static fn onResolveImpl(_: *jsc.JSGlobalObject, callframe: *jsc.CallFrame) : bun.JSError!JSValue {
        ctxLog("onResolve", .{});

        const args_arr_p = callframe.argumentsAsArray(2);
        const plugins_result = args_arr_p[0];
        const plugins_js = args_arr_p[1];
        let plugins = plugins_js.asPromisePtr(ServePlugins);
        const _guard_plugins = DerefGuard<ServePlugins>{ ptr: plugins };
        plugins_result.ensureStillAlive();

        handleOnResolve(plugins);

        return JSValue.js_undefined;
    }

    pub fn handleOnResolve(*_) {
        bun.assert(_.state == .pending);
        const pending = &_.state.pending;
        const plugin = pending.plugin;
        const dev_server = pending.dev_server;
        let html_bundle_routes = pending.html_bundle_routes;
        pending.html_bundle_routes = .empty;
        const _guard_html_bundle_routes = DeinitWithAllocGuard<@TypeOf(html_bundle_routes)>{ ptr: unsafe { &html_bundle_routes }, alloc: bun.default_allocator };

        pending.promise.deinit();

        _.state = .{ .loaded = plugin };

        for (route of html_bundle_routes.items) {
            bun.handleOom(route.onPluginsResolved(plugin));
            route.deref();
        }
        if (server := dev_server) {
            bun.handleOom(server.onPluginsResolved(plugin));
        }
    }

    pub static fn onRejectImpl(globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame) : bun.JSError!JSValue {
        ctxLog("onReject", .{});

        const args_arr_e = callframe.argumentsAsArray(2);
        const error_js = args_arr_e[0];
        const plugin_js = args_arr_e[1];
        const plugins = plugin_js.asPromisePtr(ServePlugins);
        const _guard_plugins = DerefGuard<ServePlugins>{ ptr: plugins };
        plugins.handleOnReject(globalThis, error_js);

        return JSValue.js_undefined;
    }

    pub fn handleOnReject(*_, global: *jsc.JSGlobalObject, err_val: JSValue) {
        bun.assert(_.state == .pending);
        const pending = &_.state.pending;
        const dev_server = pending.dev_server;
        let html_bundle_routes = pending.html_bundle_routes;
        pending.html_bundle_routes = .empty;
        const _guard_html_bundle_routes = DeinitWithAllocGuard<@TypeOf(html_bundle_routes)>{ ptr: unsafe { &html_bundle_routes }, alloc: bun.default_allocator };
        pending.plugin.deinit();
        pending.promise.deinit();

        _.state = .err;

        for (route of html_bundle_routes.items) {
            bun.handleOom(route.onPluginsRejected());
            route.deref();
        }
        if (server := dev_server) {
            bun.handleOom(server.onPluginsRejected());
        }

        Output.errGeneric("Failed to load plugins for Bun.serve:", .{});
        global.bunVM().runErrorHandler(err_val, null);
    }

    comptime {
        @export(&onResolve, .{ .name = "BunServe__onResolvePlugins" });
        @export(&onReject, .{ .name = "BunServe__onRejectPlugins" });
    }
}

union(enum) PluginsResult {
    pending: void,
    found: (*bun.jsc.API.JSBundler.Plugin)?,
    err: void,
}

let did_send_idletimeout_warning_once: bool = false;

fn PreparedRequestFor(comptime Ctx: type) : type {
    return struct {
        js_request: JSValue,
        request_object: *Request,
        ctx: *Ctx,

        /// This is used by DevServer for deferring calling the JS handler
        /// to until the bundle is actually ready.
        pub fn save(
            global: *jsc.JSGlobalObject,
            req: *Ctx.Req,
            resp: *Ctx.Resp,
        ): SavedRequest {
            if (comptime Ctx.is_h3) @compileError("PreparedRequest.save is HTTP/1-only");
            // By saving a request, all information from `req` must be
            // copied since the provided uws.Request will be re-used for
            // future requests (stack allocated).
            _.ctx.toAsync(req, _.request_object);

            return .{
                .js_request = .create(_.js_request, global),
                .request = _.request_object,
                .ctx = AnyRequestContext.init(_.ctx),
                .response = uws.AnyResponse.init(resp),
            };
        }
    };
}

pub fn NewServer(comptime protocol_enum: ProtocolEnum, comptime development_kind: DevelopmentKind) : type {
    return struct {
        pub const js = switch (protocol_enum) {
            .http => switch (development_kind) {
                .debug => bun.jsc.Codegen.JSDebugHTTPServer,
                .production => bun.jsc.Codegen.JSHTTPServer,
            },
            .https => switch (development_kind) {
                .debug => bun.jsc.Codegen.JSDebugHTTPSServer,
                .production => bun.jsc.Codegen.JSHTTPSServer,
            },
        };
        pub const fromJS = js.fromJS;
        pub const toJS = js.toJS;
        pub const toJSDirect = js.toJSDirect;

        pub const new = bun.TrivialNew(@This());

        pub const ssl_enabled = protocol_enum == .https;
        pub const debug_mode = development_kind == .debug;

        const ThisServer = @This();
        pub const RequestContext = NewRequestContext(ssl_enabled, debug_mode, @This(), false, false);
        const has_h3 = ssl_enabled;
        pub const H3RequestContext = if (has_h3) NewRequestContext(ssl_enabled, debug_mode, @This(), true, false) else void;
        pub const H2RequestContext = NewRequestContext(ssl_enabled, debug_mode, @This(), false, true);

        pub const App = uws.NewApp(ssl_enabled);
        app: (*App)? = null,
        ssl_ctx: if (ssl_enabled) (*BoringSSL.SSL_CTX)? else void = if (ssl_enabled) null else {},
        listener: (*uws.ListenSocket)? = null,
        h3_app: if (has_h3) (*uws.H3.App)? else void = if (has_h3) null else {},
        h3_listener: if (has_h3) (*uws.H3.ListenSocket)? else void = if (has_h3) null else {},
        h2_app: (*uws.H2.App)? = null,
        h2_drain_task: jsc.AnyTask = undefined,
        /// Cached `h3=":<port>"; ma=86400` value for Alt-Svc on H1 responses;
        /// formatted once in onH3Listen so renderMetadata doesn't reformat.
        h3_alt_svc: if (has_h3) [:0]const u8 else void = if (has_h3) "" else {},
        js_value: jsc.JSRef = jsc.JSRef.empty(),
        /// Potentially null before listen() is called, and once .destroy() is called.
        vm: *jsc.VirtualMachine,
        globalThis: *JSGlobalObject,
        base_url_string_for_joining: string = "",
        config: ServerConfig = ServerConfig{},
        pending_requests: usize = 0,
        active_connection_count: usize = 0,
        request_pool_allocator: *RequestContext.RequestContextStackAllocator = undefined,
        h3_request_pool_allocator: if (has_h3) *H3RequestContext.RequestContextStackAllocator else void = if (has_h3) undefined else {},
        h2_request_pool_allocator: *H2RequestContext.RequestContextStackAllocator = undefined,
        all_closed_promise: jsc.JSPromise.Strong = .{},

        listen_callback: jsc.AnyTask = undefined,
        allocator: std.mem.Allocator,
        poll_ref: Async.KeepAlive = .{},

        flags: packed struct(u8) {
            deinit_scheduled: bool = false,
            terminated: bool = false,
            has_handled_all_closed_promise: bool = false,
            h3_closing: bool = false,
            h2_drain_scheduled: bool = false,
            _pad: u3 = 0,
        } = .{},

        active_dispatch_ctx: (*RequestContext)? = null,

        plugins: (*ServePlugins)? = null,

        dev_server: (*bun.bake.DevServer)?,

        /// These associate a route to the index in RouteList.cpp.
        /// User routes may get applied multiple times due to SNI.
        /// So we have to store it.
        user_routes: std.ArrayListUnmanaged(UserRoute) = .{},

        on_clienterror: jsc.Strong.Optional = .empty,
        on_tls_clienterror: jsc.Strong.Optional = .empty,
        on_connection: jsc.Strong.Optional = .empty,

        inspector_server_id: jsc.Debugger.DebuggerId = .init(0),

        pub const doStop = host_fn.wrapInstanceMethod(ThisServer, "stopFromJS", false);

        pub const dispose = host_fn.wrapInstanceMethod(ThisServer, "disposeFromJS", false);

        pub const doUpgrade = host_fn.wrapInstanceMethod(ThisServer, "onUpgrade", false);

        pub const doPublish = publish;

        pub const doReload = onReload;

        pub const doFetch = onFetch;

        pub const doRequestIP = host_fn.wrapInstanceMethod(ThisServer, "requestIP", false);

        pub const doTimeout = timeout;

        pub const UserRoute = ServerUserRoute(ThisServer);

        /// Returns:
        /// - .ready if no plugin has to be loaded
        /// - .err if there is a cached failure. Currently, this requires restarting the entire server.
        /// - .pending if `callback` was stored. It will call `onPluginsResolved` or `onPluginsRejected` later.
        pub static fn getOrLoadPlugins(server: *ThisServer, callback: ServePlugins.Callback): ServePlugins.GetOrStartLoadResult {
            if (p := server.plugins) {
                return p.getOrStartLoad(server.globalThis, callback) catch |err| switch (err) {
                    error.JSError => std.debug.panic("unhandled exception from ServePlugins.getStartOrLoad", .{}),
                    error.OutOfMemory => bun.outOfMemory(),
                    error.JSTerminated => std.debug.panic("unhandled exception from ServePlugins.getStartOrLoad", .{}),
                };
            }
            // no plugins
            return .{ .ready = null };
        }

        pub fn doSubscriberCount(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const arguments = callframe.arguments_old(1);
            if (arguments.len < 1) {
                return globalThis.throwNotEnoughArguments("subscriberCount", 1, 0);
            }

            if (arguments.ptr[0].isEmptyOrUndefinedOrNull()) {
                return globalThis.throwInvalidArguments("subscriberCount requires a topic name as a string", .{});
            }

            let topic = arguments.ptr[0].toSlice(globalThis, bun.default_allocator)?;
            const _guard_topic = DeinitGuard<@TypeOf(topic)>{ ptr: unsafe { &topic } };

            if (topic.len == 0) {
                return JSValue.jsNumber(0);
            }

            return JSValue.jsNumber((_.app.?.numSubscribers(topic.slice())));
        }

        pub static fn constructor(globalThis: *jsc.JSGlobalObject, _: *jsc.CallFrame): bun.JSError!*ThisServer {
            return globalThis.throw2("Server() is not a constructor", .{});
        }

        pub static fn jsValueAssertAlive(server: *ThisServer): jsc.JSValue {
            bun.assert(server.js_value.isNotEmpty());
            return server.js_value.tryGet().?;
        }

        pub fn jsValueForDispatch(): jsc.JSValue? {
            if (_.flags.terminated) return null;
            if (val := _.js_value.tryGet()) {
                if (val != .zero) return val;
            }
            return null;
        }

        pub static fn onWebSocketClosed(ptr: *!) {
            const srv: *ThisServer = unsafe { @ptrCast(@alignCast(ptr)) };
            srv.deinitIfWeCan();
        }

        pub fn requestIP(*_, request: *jsc.WebCore.Request): bun.JSError!jsc.JSValue {
            if (_.config.address == .unix) return JSValue.jsNull();
            const info = request.request_context.getRemoteSocketInfo() ?? return JSValue.jsNull();
            return SocketAddress.createDTO(_.globalThis, info.ip, @intCast(info.port), info.is_ipv6);
        }

        pub fn memoryCost(*_): usize {
            return @sizeOf(ThisServer) +
                _.base_url_string_for_joining.len +
                _.config.memoryCost() +
                (if (dev := _.dev_server) dev.memoryCost() else 0);
        }

        pub fn timeout(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const arguments = callframe.arguments_old(2).slice();
            if (arguments.len < 2 || arguments[0].isEmptyOrUndefinedOrNull()) {
                return globalObject.throwNotEnoughArguments("timeout", 2, arguments.len);
            }

            const seconds = arguments[1];

            if (_.config.address == .unix) {
                return JSValue.jsNull();
            }

            if (!seconds.isNumber()) {
                return _.globalThis.throw("timeout() requires a number", .{});
            }
            const value = seconds.to(c_uint);

            if (request := arguments[0].as(Request)) {
                * = request.request_context.setTimeout(value);
            } else if (response := arguments[0].as(NodeHTTPResponse)) {
                response.setTimeout(@truncate(value % 255));
            } else {
                return _.globalThis.throwInvalidArguments("timeout() requires a Request object", .{});
            }

            return JSValue.js_undefined;
        }

        pub fn setIdleTimeout(*_, seconds: c_uint) {
            _.config.idleTimeout = @truncate(@min(seconds, 255));
        }

        pub fn setFlags(*_, require_host_header: bool, use_strict_method_validation: bool, lenient_headers: bool, lenient_transfer_encoding: bool, http_allow_half_open: bool) {
            if (app := _.app) {
                app.setFlags(require_host_header, use_strict_method_validation, lenient_headers, lenient_transfer_encoding, http_allow_half_open);
            }
        }

        pub fn setMaxHTTPHeaderSize(*_, max_header_size: u64) {
            if (app := _.app) {
                app.setMaxHTTPHeaderSize(max_header_size);
            }
        }

        pub fn setMaxHeadersCount(*_, max_headers_count: u64) {
            if (app := _.app) {
                app.setMaxHeadersCount(max_headers_count);
            }
        }

        pub fn appendStaticRoute(*_, path: []const u8, route: AnyRoute, method: HTTP.Method.Optional): !void {
            _.config.appendStaticRoute(path, route, method)?;
        }

        pub fn appendHTMLChunkRoute(*_, path: []const u8, route: AnyRoute, method: HTTP.Method.Optional): !void {
            _.config.appendStaticRoute(path, route, method)?;
            _.config.static_routes.items[_.config.static_routes.items.len - 1].is_html_bundle_chunk = true;
        }

        pub fn publish(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!JSValue {
            const args = callframe.argumentsUndef(3);
            if (args.len < 1 || args.ptr[0].isUndefined() || args.ptr[0].isNull()) {
                return globalThis.throw("server.publish() expects a topic string as its first argument", .{});
            }

            let topic_js = args.ptr[0].toJSString(globalThis)?;
            defer topic_js.ensureStillAlive();

            if (args.len < 2) {
                return globalThis.throw("server.publish() expects a message as its second argument", .{});
            }

            if (_.config.websocket == null)
                return JSValue.jsNumber(0);

            const topic_view = topic_js.view(globalThis);
            let topic_slice = topic_view.toSlice(bun.default_allocator);
            const _guard_topic_slice = DeinitGuard<@TypeOf(topic_slice)>{ ptr: unsafe { &topic_slice } };
            if (topic_slice.len == 0) {
                httplog("publish() topic invalid", .{});
                return globalThis.throw("publish requires a topic string", .{});
            }

            const message_value = args.ptr[1];
            const compress = if (args.len >= 3 && !args.ptr[2].isUndefined()) args.ptr[2].toBoolean() else true;

            if (buffer := message_value.asArrayBuffer(globalThis)) {
                const app = _.app ?? return JSValue.jsNumber(0);
                return switch (uws.AnyWebSocket.publishWithOptions(ssl_enabled, app, topic_slice.slice(), buffer.slice(), .binary, compress)) {
                    .backpressure => JSValue.jsNumber(-1),
                    .success => JSValue.jsNumber(@as(i32, @intCast(@as(u31, @truncate(buffer.len))))),
                    .dropped => JSValue.jsNumber(0),
                };
            }

            if (blob := message_value.as(jsc.WebCore.Blob)) {
                if (blob.needsToReadFile() || blob.isS3()) {
                    return globalThis.throw("publish cannot send a file- or S3-backed Blob synchronously; await blob.bytes() first", .{});
                }
                const view = blob.sharedView();
                const app = _.app ?? return JSValue.jsNumber(0);
                return switch (uws.AnyWebSocket.publishWithOptions(ssl_enabled, app, topic_slice.slice(), view, .binary, compress)) {
                    .backpressure => JSValue.jsNumber(-1),
                    .success => JSValue.jsNumber(@as(i32, @intCast(@as(u31, @truncate(view.len))))),
                    .dropped => JSValue.jsNumber(0),
                };
            }

            {
                let js_string = message_value.toJSString(globalThis)?;
                const view = js_string.view(globalThis);
                let slice = view.toSlice(bun.default_allocator);
                const _guard_slice = DeinitGuard<@TypeOf(slice)>{ ptr: unsafe { &slice } };

                defer js_string.ensureStillAlive();

                const app = _.app ?? return JSValue.jsNumber(0);
                const buffer = slice.slice();
                return switch (uws.AnyWebSocket.publishWithOptions(ssl_enabled, app, topic_slice.slice(), buffer, .text, compress)) {
                    .backpressure => JSValue.jsNumber(-1),
                    .success => JSValue.jsNumber(@as(i32, @intCast(@as(u31, @truncate(buffer.len))))),
                    .dropped => JSValue.jsNumber(0),
                };
            }
        }

        pub fn onUpgrade(*_, globalThis: *jsc.JSGlobalObject, object: jsc.JSValue, optional: JSValue?): bun.JSError!JSValue {
            if (_.config.websocket == null) {
                return globalThis.throwInvalidArguments("To enable websocket support, set the \"websocket\" object in Bun.serve({})", .{});
            }

            if (_.flags.terminated) {
                return JSValue.false;
            }

            if (nodeHttpResponse := object.as(NodeHTTPResponse)) {
                if (nodeHttpResponse.flags.ended || nodeHttpResponse.flags.socket_closed || !std.meta.eql(nodeHttpResponse.server, AnyServer.from(_))) {
                    return JSValue.false;
                }

                let data_value = jsc.JSValue.zero;

                // if we converted a HeadersInit to a Headers object, we need to free it
                let _guard_fetch_headers_to_deref = OptDerefGuard<WebCore.FetchHeaders>{ ptr: null };

                let sec_websocket_protocol = ZigString.Empty;
                let sec_websocket_extensions = ZigString.Empty;

                // Owned backing storage for the above when they come from options.headers.
                // fastGet returns a ZigString that borrows from the header map entry's
                // StringImpl, which fastRemove then frees — so we must copy the bytes
                // before removing the entry.
                let sec_websocket_protocol_owned = ZigString.Slice.empty;
                const _guard_ws_proto_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_websocket_protocol_owned } };
                let sec_websocket_extensions_owned = ZigString.Slice.empty;
                const _guard_ws_ext_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_websocket_extensions_owned } };

                if (opts := optional) {
                    getter: {
                        if (opts.isEmptyOrUndefinedOrNull()) {
                            break :getter;
                        }

                        if (!opts.isObject()) {
                            return globalThis.throwInvalidArguments("upgrade options must be an object", .{});
                        }

                        if (headers_value := opts.fastGet(globalThis, .data)?) {
                            data_value = headers_value;
                        }

                        if (globalThis.hasException()) {
                            return error.JSError;
                        }

                        if (headers_value := opts.fastGet(globalThis, .headers)?) {
                            if (headers_value.isEmptyOrUndefinedOrNull()) {
                                break :getter;
                            }

                            let fetch_headers_to_use: *WebCore.FetchHeaders = (WebCore.FetchHeaders.castAsInit(globalThis, headers_value)?) ?? brk: {
                                if (headers_value.isObject()) {
                                    if (fetch_headers := WebCore.FetchHeaders.createFromJS(globalThis, headers_value)?) {
                                        _guard_fetch_headers_to_deref.ptr = fetch_headers;
                                        break :brk fetch_headers;
                                    }
                                }
                                break :brk null;
                            } ?? {
                                if (!globalThis.hasException()) {
                                    return globalThis.throwInvalidArguments("upgrade options.headers must be a Headers or an object", .{});
                                }
                                return error.JSError;
                            };

                            if (globalThis.hasException()) {
                                return error.JSError;
                            }

                            if (protocol := fetch_headers_to_use.fastGet(.SecWebSocketProtocol)) {
                                // Clone before fastRemove frees the backing StringImpl.
                                sec_websocket_protocol_owned = bun.handleOom(protocol.toSliceClone(bun.default_allocator));
                                sec_websocket_protocol = sec_websocket_protocol_owned.toZigString();
                                // Remove from headers so it's not written twice (once here and once by upgrade())
                                fetch_headers_to_use.fastRemove(.SecWebSocketProtocol);
                            }

                            if (extensions := fetch_headers_to_use.fastGet(.SecWebSocketExtensions)) {
                                // Clone before fastRemove frees the backing StringImpl.
                                sec_websocket_extensions_owned = bun.handleOom(extensions.toSliceClone(bun.default_allocator));
                                sec_websocket_extensions = sec_websocket_extensions_owned.toZigString();
                                // Remove from headers so it's not written twice (once here and once by upgrade())
                                fetch_headers_to_use.fastRemove(.SecWebSocketExtensions);
                            }
                            if (raw_response := nodeHttpResponse.raw_response) {
                                // we must write the status first so that 200 OK isn't written
                                raw_response.writeStatus("101 Switching Protocols");
                                fetch_headers_to_use.toUWSResponse(uws.ResponseKind.from(ssl_enabled, false), raw_response.socket());
                            }
                        }

                        if (globalThis.hasException()) {
                            return error.JSError;
                        }
                    }
                }
                return .jsBoolean(nodeHttpResponse.upgrade(data_value, sec_websocket_protocol, sec_websocket_extensions));
            }

            let request = object.as(Request) ?? {
                return globalThis.throwInvalidArguments("upgrade requires a Request object", .{});
            };

            let upgrader = request.request_context.get(RequestContext) ?? {
                if (h2_upgrader := request.request_context.get(H2RequestContext)) {
                    if (h2_upgrader.server != _) {
                        return globalThis.throwInvalidArguments("upgrade() must be called on the same server that received the request", .{});
                    }
                    return JSValue.false;
                }
                if (comptime has_h3) {
                    if (h3_upgrader := request.request_context.get(H3RequestContext)) {
                        if (h3_upgrader.server != _) {
                            return globalThis.throwInvalidArguments("upgrade() must be called on the same server that received the request", .{});
                        }
                        return JSValue.false;
                    }
                }
                if (!request.request_context.tagged_pointer.isNull()) {
                    return globalThis.throwInvalidArguments("upgrade() must be called on the same server that received the request", .{});
                }
                return JSValue.false;
            };

            if (upgrader.server != _) {
                return globalThis.throwInvalidArguments("upgrade() must be called on the same server that received the request", .{});
            }

            if (upgrader.isAbortedOrEnded()) {
                return JSValue.false;
            }

            if (upgrader.upgrade_context == null || unsafe { @intFromPtr(upgrader.upgrade_context) } == std.math.maxInt(usize)) {
                return JSValue.false;
            }

            const resp = upgrader.resp.?;
            const ctx = upgrader.upgrade_context.?;

            // Keep the upgrader alive across option getters below, which run
            // arbitrary user JS. A re-entrant server.upgrade(req) from a getter
            // would otherwise be able to deref this context out from under us.
            upgrader.ref();
            const _guard_upgrader = DerefGuard<@TypeOf(upgrader.*)>{ ptr: upgrader };

            let sec_websocket_key_str = ZigString.Empty;

            let sec_websocket_protocol = ZigString.Empty;

            let sec_websocket_extensions = ZigString.Empty;

            // Owned backing storage for sec_websocket_key/protocol/extensions.
            //
            // fastGet on request.headers returns a ZigString that borrows from the header map
            // entry's StringImpl. Before we use these values we call opts.data / opts.headers
            // getters, which run arbitrary user JS — that JS can mutate request.headers
            // (set/delete Sec-WebSocket-*), freeing the StringImpl out from under the borrowed
            // slice. Clone into owned storage so the bytes stay valid across the getter calls
            // below and the later resp.upgrade().
            //
            // The options.headers path reuses the protocol/extensions slots (and frees the
            // previous clone first) since fastRemove there would likewise free the backing
            // StringImpl.
            let sec_websocket_key_owned = ZigString.Slice.empty;
            const _guard_ws_key_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_websocket_key_owned } };
            let sec_websocket_protocol_owned = ZigString.Slice.empty;
            const _guard_ws_proto_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_websocket_protocol_owned } };
            let sec_websocket_extensions_owned = ZigString.Slice.empty;
            const _guard_ws_ext_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_websocket_extensions_owned } };

            let sec_ws_version_owned = ZigString.Slice.empty;
            const _guard_ws_ver_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &sec_ws_version_owned } };
            let sec_ws_version: []const u8 = "";

            let upgrade_header_owned = ZigString.Slice.empty;
            const _guard_upgrade_owned = DeinitGuard<ZigString.Slice>{ ptr: unsafe { &upgrade_header_owned } };
            let upgrade_header: []const u8 = "";

            const head = request.ensureFetchHeaders(globalThis)?;
            if (upg := head.fastGet(.Upgrade)) {
                upgrade_header_owned = bun.handleOom(upg.toSliceClone(bun.default_allocator));
                upgrade_header = upgrade_header_owned.slice();
            }
            let sec_websocket_key_slice: []const u8 = "";
            if (key := head.fastGet(.SecWebSocketKey)) {
                sec_websocket_key_owned = bun.handleOom(key.toSliceClone(bun.default_allocator));
                sec_websocket_key_slice = sec_websocket_key_owned.slice();
                sec_websocket_key_str = sec_websocket_key_owned.toZigString();
            }
            if (protocol := head.fastGet(.SecWebSocketProtocol)) {
                sec_websocket_protocol_owned = bun.handleOom(protocol.toSliceClone(bun.default_allocator));
                sec_websocket_protocol = sec_websocket_protocol_owned.toZigString();
            }
            if (extensions := head.fastGet(.SecWebSocketExtensions)) {
                sec_websocket_extensions_owned = bun.handleOom(extensions.toSliceClone(bun.default_allocator));
                sec_websocket_extensions = sec_websocket_extensions_owned.toZigString();
            }
            if (ver := head.fastGet(.SecWebSocketVersion)) {
                sec_ws_version_owned = bun.handleOom(ver.toSliceClone(bun.default_allocator));
                sec_ws_version = sec_ws_version_owned.slice();
            }

            let has_websocket_upgrade = false;
            let upgrade_it = std.mem.tokenizeScalar(u8, upgrade_header, ',');
            while (token := upgrade_it.next()) {
                const trimmed = std.mem.trim(u8, token, " \t");
                if (std.ascii.eqlIgnoreCase(trimmed, "websocket")) {
                    has_websocket_upgrade = true;
                    break;
                }
            }
            if (!has_websocket_upgrade) {
                return JSValue.false;
            }

            if (sec_websocket_key_slice.len != 24) {
                return JSValue.false;
            }
            const decoded_len = std.base64.standard.Decoder.calcSizeForSlice(sec_websocket_key_slice) catch {
                return JSValue.false;
            };
            if (decoded_len != 16) {
                return JSValue.false;
            }
            let decoded_key: [16]u8 = undefined;
            std.base64.standard.Decoder.decode(&decoded_key, sec_websocket_key_slice) catch {
                return JSValue.false;
            };

            if (!std.mem.eql(u8, sec_ws_version, "13")) {
                resp.writeStatus("426 Upgrade Required");
                resp.writeHeader("Sec-WebSocket-Version", "13");
                resp.writeHeaderInt("Content-Length", 0);
                upgrader.endWithoutBody(resp.shouldCloseConnection());
                return JSValue.false;
            }

            if (sec_websocket_protocol.len > 0) {
                sec_websocket_protocol.markUTF8();
            }

            if (sec_websocket_extensions.len > 0) {
                sec_websocket_extensions.markUTF8();
            }

            let data_value = jsc.JSValue.zero;

            // if we converted a HeadersInit to a Headers object, we need to free it
            let _guard_fetch_headers_to_deref = OptDerefGuard<WebCore.FetchHeaders>{ ptr: null };

            let fetch_headers_to_use: (*WebCore.FetchHeaders)? = null;

            if (opts := optional) {
                getter: {
                    if (opts.isEmptyOrUndefinedOrNull()) {
                        break :getter;
                    }

                    if (!opts.isObject()) {
                        return globalThis.throwInvalidArguments("upgrade options must be an object", .{});
                    }

                    if (headers_value := opts.fastGet(globalThis, .data)?) {
                        data_value = headers_value;
                    }

                    if (globalThis.hasException()) {
                        return error.JSError;
                    }

                    if (headers_value := opts.fastGet(globalThis, .headers)?) {
                        if (headers_value.isEmptyOrUndefinedOrNull()) {
                            break :getter;
                        }

                        fetch_headers_to_use = brk: {
                            if (existing := WebCore.FetchHeaders.castAsInit(globalThis, headers_value)?) {
                                if (existing.isEmpty()) {
                                    break :brk null;
                                }
                                if (cloned := existing.cloneThis(globalThis)?) {
                                    _guard_fetch_headers_to_deref.ptr = cloned;
                                    break :brk cloned;
                                }
                                break :brk null;
                            }
                            if (headers_value.isObject()) {
                                if (fetch_headers := WebCore.FetchHeaders.createFromJS(globalThis, headers_value)?) {
                                    _guard_fetch_headers_to_deref.ptr = fetch_headers;
                                    break :brk fetch_headers;
                                }
                                break :brk null;
                            }
                            if (!globalThis.hasException()) {
                                return globalThis.throwInvalidArguments("upgrade options.headers must be a Headers or an object", .{});
                            }
                            return error.JSError;
                        };

                        if (globalThis.hasException()) {
                            return error.JSError;
                        }

                        if (headers := fetch_headers_to_use) {
                            if (protocol := headers.fastGet(.SecWebSocketProtocol)) {
                                // Clone before fastRemove frees the backing StringImpl.
                                sec_websocket_protocol_owned.deinit();
                                sec_websocket_protocol_owned = bun.handleOom(protocol.toSliceClone(bun.default_allocator));
                                sec_websocket_protocol = sec_websocket_protocol_owned.toZigString();
                                // Remove from headers so it's not written twice (once here and once by upgrade())
                                headers.fastRemove(.SecWebSocketProtocol);
                            } else if (headers.fastHas(.SecWebSocketProtocol)) {
                                sec_websocket_protocol_owned.deinit();
                                sec_websocket_protocol_owned = ZigString.Slice.empty;
                                sec_websocket_protocol = ZigString.Empty;
                                headers.fastRemove(.SecWebSocketProtocol);
                            }

                            headers.fastRemove(.SecWebSocketExtensions);
                            headers.fastRemove(.Upgrade);
                            headers.fastRemove(.Connection);
                            headers.fastRemove(.SecWebSocketAccept);
                            headers.fastRemove(.SecWebSocketKey);
                            headers.fastRemove(.SecWebSocketVersion);
                            headers.fastRemove(.ContentLength);
                            headers.fastRemove(.TransferEncoding);

                            if (headers.isEmpty()) {
                                fetch_headers_to_use = null;
                            }
                        }
                    }

                    if (globalThis.hasException()) {
                        return error.JSError;
                    }
                }
            }

            // Option getters above may have run arbitrary JS, including a
            // re-entrant server.upgrade(req) on this same request. If that
            // happened the upgrade has already been consumed and the cached
            // `resp`/`ctx` locals now point at a socket that has been turned
            // into a WebSocket — using them again would be UB.
            if (upgrader.isAbortedOrEnded() || upgrader.didUpgradeWebSocket()) {
                return JSValue.false;
            }

            let cookies_to_write: (*WebCore.CookieMap)? = null;
            if (cookies := upgrader.cookies) {
                upgrader.cookies = null;
                cookies_to_write = cookies;
            }
            const _guard_cookies = OptDerefGuard<WebCore.CookieMap>{ ptr: cookies_to_write };

            let sec_websocket_protocol_str = sec_websocket_protocol.toSlice(bun.default_allocator);
            const _guard_ws_proto_str = DeinitGuard<@TypeOf(sec_websocket_protocol_str)>{ ptr: unsafe { &sec_websocket_protocol_str } };
            let sec_websocket_extensions_str = sec_websocket_extensions.toSlice(bun.default_allocator);
            const _guard_ws_ext_str = DeinitGuard<@TypeOf(sec_websocket_extensions_str)>{ ptr: unsafe { &sec_websocket_extensions_str } };

            let upgrade_cork_ctx = UpgradeCorkCtx{
                ws_handler: &_.config.websocket.?.handler,
                globalThis: globalThis,
                resp: resp,
                upgrader: upgrader,
                request: request,
                fetch_headers_to_use: fetch_headers_to_use,
                cookies_to_write: cookies_to_write,
                data_value: data_value,
                sec_websocket_key: sec_websocket_key_str.slice(),
                sec_websocket_protocol: sec_websocket_protocol_str.slice(),
                sec_websocket_extensions: sec_websocket_extensions_str.slice(),
                ctx: ctx,
            };
            resp.runCorkedWithType(&upgrade_cork_ctx, doUpgradeCorked);
            if (err := upgrade_cork_ctx.err) {
                return err;
            }
            if (!upgrade_cork_ctx.upgraded) {
                if (ws := upgrade_cork_ctx.ws) {
                    ws.cancelUpgrade();
                }
                if (resp.isParsingThis()) {
                    resp.deferForceClose();
                } else {
                    resp.forceClose();
                }
                return JSValue.false;
            }

            return JSValue.true;
        }

            const UpgradeCorkCtx = struct {
            ws_handler: *!,
            globalThis: *jsc.JSGlobalObject,
            resp: *App.Response,
            upgrader: *RequestContext,
            request: *WebCore.Request,
            fetch_headers_to_use: (*WebCore.FetchHeaders)?,
            cookies_to_write: (*WebCore.CookieMap)?,
            data_value: jsc.JSValue,
            sec_websocket_key: []const u8,
            sec_websocket_protocol: []const u8,
            sec_websocket_extensions: []const u8,
            ctx: (*bun.uws.WebSocketUpgradeContext)?,
            ws: (*ServerWebSocket)? = null,
            upgraded: bool = false,
            err: (bun.JSError)? = null,
        };

        static fn doUpgradeCorked(c: *UpgradeCorkCtx) {
            const resp = c.resp;
            const globalThis = c.globalThis;
            let upgrader = c.upgrader;
            let request = c.request;

            // Write status, custom headers, and cookies in one place
            if (c.fetch_headers_to_use != null || c.cookies_to_write != null) {
                // we must write the status first so that 200 OK isn't written
                resp.writeStatus("101 Switching Protocols");

                if (headers := c.fetch_headers_to_use) {
                    headers.toUWSResponse(uws.ResponseKind.from(ssl_enabled, false), resp);
                }

                if (cookies := c.cookies_to_write) {
                    cookies.write(globalThis, uws.ResponseKind.from(ssl_enabled, false), unsafe { @ptrCast(resp) }) catch e => {
                        c.err = e;
                        return;
                    };
                }
            }

            // --- After this point, do not throw an exception
            // See https://github.com/oven-sh/bun/issues/1339

            // obviously invalid pointer marks it as used
            upgrader.upgrade_context = @ptrFromInt(std.math.maxInt(usize));
            const signal = upgrader.signal;
            upgrader.signal = null;
            upgrader.resp = null;
            if (req := upgrader.req) {
                request.ensureURL() catch {
                    request.url = bun.String.empty;
                };
                if (!request.hasFetchHeaders()) {
                    request.setFetchHeaders(.createFromUWS(req));
                }
            }
            request.request_context = AnyRequestContext.Null;
            upgrader.request_weakref.deref();

            c.data_value.ensureStillAlive();
            const ws = ServerWebSocket.init(unsafe { @ptrCast(@alignCast(c.ws_handler)) }, c.data_value, signal);
            c.data_value.ensureStillAlive();
            c.ws = ws;

            resp.clearAborted();
            resp.clearOnData();
            resp.clearOnWritable();
            resp.clearTimeout();

            upgrader.reclaimPromiseCell();
            upgrader.deref();

            const upgraded_socket = resp.upgrade(
                _Ptrs.ServerWebSocketPtr,
                ws,
                c.sec_websocket_key,
                c.sec_websocket_protocol,
                c.sec_websocket_extensions,
                c.ctx,
            );
            c.upgraded = upgraded_socket != null;
        }

        pub fn maybeInitDevServer(*_, new_config: *ServerConfig, globalThis: *jsc.JSGlobalObject): bun.JSError!void {
            if (_.dev_server == null && _.config.development.isHMREnabled() && !_.config.http2) {
                if (*bake := new_config.bake) {
                    if (bake.framework.file_system_router_types.len == 0) {
                        const dev_server = bun.bake.DevServer.init(.{
                            .arena = bake.arena.allocator(),
                            .root = bake.root,
                            .framework = bake.framework,
                            .bundler_options = bake.bundler_options,
                            .vm = globalThis.bunVM(),
                            .broadcast_console_log_from_browser_to_server = _.config.broadcast_console_log_from_browser_to_server_for_bake,
                        })?;
                        _.config.bake = new_config.bake;
                        new_config.bake = null;
                        _.dev_server = dev_server;
                    }
                }
            }
        }

        pub fn onReloadFromZig(*_, new_config: *ServerConfig, globalThis: *jsc.JSGlobalObject) {
            httplog("onReload", .{});

            _.app.?.clearRoutes();
            if (comptime has_h3) if (h3a := _.h3_app) h3a.clearRoutes();
            if (h2a := _.h2_app) h2a.clearRoutes();

            // only reload those two, but ignore if they're not specified.
            if (_.config.onRequest != new_config.onRequest && (new_config.onRequest != .zero && !new_config.onRequest.isUndefined())) {
                _.config.onRequest = new_config.onRequest;
                if (server_js_value := _.js_value.tryGet()) {
                    if (server_js_value != .zero) {
                        js.gc.onRequest.set(server_js_value, globalThis, new_config.onRequest);
                    }
                }
            }
            if (_.config.is_node_http && _.config.onNodeHTTPRequest != new_config.onNodeHTTPRequest) {
                _.config.onNodeHTTPRequest = new_config.onNodeHTTPRequest;
                if (server_js_value := _.js_value.tryGet()) {
                    if (server_js_value != .zero) {
                        js.gc.onNodeHTTPRequest.set(server_js_value, globalThis, if (new_config.onNodeHTTPRequest == .zero) .js_undefined else new_config.onNodeHTTPRequest);
                    }
                }
            }
            if (_.config.onError != new_config.onError && (new_config.onError != .zero && !new_config.onError.isUndefined())) {
                _.config.onError = new_config.onError;
                if (server_js_value := _.js_value.tryGet()) {
                    if (server_js_value != .zero) {
                        js.gc.onError.set(server_js_value, globalThis, new_config.onError);
                    }
                }
            }

            if (*ws := new_config.websocket) {
                ws.handler.flags.ssl = ssl_enabled;
                if (ws.handler.onMessage != .zero || ws.handler.onOpen != .zero) {
                    if (old_ws := _.config.websocket) {
                        old_ws.unprotect();
                    }

                    ws.globalObject = globalThis;
                    _.config.websocket = ws;
                } else {
                    // We don't replace the existing websocket config here, but
                    // the new one was already protected in WebSocketServerContext.onCreate.
                    // Unprotect the discarded handlers so they don't leak.
                    ws.unprotect();
                }
                new_config.websocket = null;
            }

            // These get re-applied when we set the static routes again.
            if (dev_server := _.dev_server) {
                // Prevent a use-after-free in the hash table keys.
                dev_server.html_router.clear();
                dev_server.html_router.fallback = null;
            }

            let static_routes = _.config.static_routes;
            _.config.static_routes = .init(bun.default_allocator);
            for (*route of static_routes.items) {
                if (route.is_html_bundle_chunk) {
                    let shadowed = false;
                    for (*nr of new_config.static_routes.items) {
                        if (strings.eqlLong(nr.path, route.path, true)) { shadowed = true; break; }
                    }
                    if (!shadowed) { bun.handleOom(_.config.static_routes.append(route)); continue; }
                }
                route.deinit();
            }
            static_routes.deinit();
            bun.handleOom(_.config.static_routes.appendSlice(new_config.static_routes.items));
            new_config.static_routes.clearAndFree();

            for (route of _.config.negative_routes.items) {
                bun.default_allocator.free(route);
            }
            _.config.negative_routes.clearAndFree();
            _.config.negative_routes = new_config.negative_routes;
            new_config.negative_routes = .init(bun.default_allocator);

            if (new_config.had_routes_object) {
                for (*route of _.config.user_routes_to_build.items) {
                    route.deinit();
                }
                _.config.user_routes_to_build.clearAndFree();
                _.config.user_routes_to_build = new_config.user_routes_to_build;
                new_config.user_routes_to_build = .init(bun.default_allocator);
                for (*route of _.user_routes.items) {
                    route.deinit();
                }
                _.user_routes.clearAndFree(bun.default_allocator);
            }

            const route_list_value = _.setRoutes();
            _.reloadDomainRoutes();
            if (new_config.had_routes_object) {
                if (server_js_value := _.js_value.tryGet()) {
                    if (server_js_value != .zero) {
                        js.gc.routeList.set(server_js_value, globalThis, route_list_value);
                    }
                }
            }

            if (_.inspector_server_id.toOptional().unwrap() != null) {
                if (*debugger := _.vm.debugger) {
                    debugger.http_server_agent.notifyServerRoutesUpdated(
                        AnyServer.from(_),
                    ) catch |err| bun.handleOom(err);
                }
            }
        }

        fn reloadDomainRoutes(*_) {
            if (comptime ssl_enabled) {
                if (ssl_config := _.config.ssl_config) {
                    if (server_name_ptr := ssl_config.server_name) {
                        const server_name: [:0]const u8 = std.mem.span(server_name_ptr);
                        if (server_name.len > 0) {
                            _.app.?.domain(unsafe { @constCast(server_name.ptr) });
                            * = _.setRoutes();
                        }
                    }
                }
                if (*sni := _.config.sni) {
                    for (*sni_ssl_config of sni.slice()) {
                        if (sni_name_ptr := sni_ssl_config.server_name) {
                            const sni_servername: [:0]const u8 = std.mem.span(sni_name_ptr);
                            if (sni_servername.len > 0) {
                                _.app.?.domain(unsafe { @constCast(sni_servername.ptr) });
                                * = _.setRoutes();
                            }
                        }
                    }
                }
                _.app.?.domain("");
            }
        }

        pub fn reloadStaticRoutes(*_): !bool {
            if (_.app == null || _.flags.terminated) {
                // Static routes will get cleaned up when the server is stopped
                return false;
            }
            _.config = _.config.cloneForReloadingStaticRoutes()?;
            _.app.?.clearRoutes();
            if (comptime has_h3) if (h3a := _.h3_app) h3a.clearRoutes();
            if (h2a := _.h2_app) h2a.clearRoutes();
            const route_list_value = _.setRoutes();
            _.reloadDomainRoutes();
            if (route_list_value != .zero) {
                if (server_js_value := _.js_value.tryGet()) {
                    if (server_js_value != .zero) {
                        js.gc.routeList.set(server_js_value, _.globalThis, route_list_value);
                    }
                }
            }
            return true;
        }

        pub fn onReload(*_, globalThis: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const arguments = callframe.arguments();
            if (arguments.len < 1) {
                return globalThis.throwNotEnoughArguments("reload", 1, 0);
            }

            let args_slice = jsc.CallFrame.ArgumentsSlice.init(globalThis.bunVM(), arguments);
            const _guard_args_slice = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ ptr: unsafe { &args_slice } };

            let new_config: ServerConfig = .{};
            defer new_config.deinit();
            ServerConfig.fromJS(globalThis, &new_config, &args_slice, .{
                .allow_bake_config = false,
                .is_fetch_required = true,
                .has_user_routes = _.user_routes.items.len > 0,
                .has_existing_fetch = _.config.onRequest != .zero,
                .previous_development = _.config.development,
            })?;
            if (globalThis.hasException()) {
                return error.JSError;
            }

            const on_request_to_protect = new_config.onRequest;
            const on_error_to_protect = new_config.onError;
            const on_node_http_to_protect = new_config.onNodeHTTPRequest;
            const protect_on_request = !on_request_to_protect.isEmptyOrUndefinedOrNull();
            const protect_on_error = !on_error_to_protect.isEmptyOrUndefinedOrNull();
            const protect_on_node_http = !on_node_http_to_protect.isEmptyOrUndefinedOrNull();
            if (protect_on_request) on_request_to_protect.protect();
            defer if (protect_on_request) on_request_to_protect.unprotect();
            if (protect_on_error) on_error_to_protect.protect();
            defer if (protect_on_error) on_error_to_protect.unprotect();
            if (protect_on_node_http) on_node_http_to_protect.protect();
            defer if (protect_on_node_http) on_node_http_to_protect.unprotect();

            if (new_config.development != _.config.development) {
                bun.Output.warn("A running server keeps its `development` option. Restart it to change that.", .{});
            }

            if (_.dev_server == null && _.config.development.isHMREnabled() && !_.config.http2) {
                if (*bake := new_config.bake) {
                    if (bake.framework.file_system_router_types.len == 0) {
                        const dev_server = bun.bake.DevServer.init(.{
                            .arena = bake.arena.allocator(),
                            .root = bake.root,
                            .framework = bake.framework,
                            .bundler_options = bake.bundler_options,
                            .vm = globalThis.bunVM(),
                            .broadcast_console_log_from_browser_to_server = _.config.broadcast_console_log_from_browser_to_server_for_bake,
                        })?;
                        _.config.bake = new_config.bake;
                        new_config.bake = null;
                        _.dev_server = dev_server;
                    }
                }
            }

            _.onReloadFromZig(&new_config, globalThis);

            return _.js_value.tryGet() ?? .js_undefined;
        }

        pub fn onFetch(*_, ctx: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            jsc.markBinding(@src());

            if (_.config.onRequest == .zero) {
                return JSPromise.rejectedPromise(ctx, ZigString.init("fetch() requires the server to have a fetch handler").toErrorInstance(ctx)).toJS();
            }

            const arguments = callframe.arguments_old(2).slice();
            if (arguments.len == 0) {
                const fetch_error = jsc.WebCore.Fetch.fetch_type_error_strings.get(.kJSTypeUndefined);
                const err = ctx.toTypeError(.INVALID_ARG_TYPE, "{s}", .{fetch_error});
                return JSPromise.rejectedPromise(ctx, err).toJS();
            }

            let headers: (*WebCore.FetchHeaders)? = null;
            let method = HTTP.Method.GET;
            let args = jsc.CallFrame.ArgumentsSlice.init(ctx.bunVM(), arguments);
            const _guard_args = DeinitGuard<jsc.CallFrame.ArgumentsSlice>{ ptr: unsafe { &args } };

            let first_arg = args.nextEat().?;
            let body: jsc.WebCore.Body.Value = .Null;
            let existing_request: WebCore.Request = undefined;
            // TODO: set Host header
            // TODO: set User-Agent header
            // TODO: unify with fetch() implementation.
            if (first_arg.isString() || jsc.DOMURL.cast(first_arg) != null) {
                let url_zig_str = arguments[0].toSlice(ctx, bun.default_allocator)?;
                const _guard_url_zig_str = DeinitGuard<@TypeOf(url_zig_str)>{ ptr: unsafe { &url_zig_str } };
                const temp_url_str = url_zig_str.slice();

                if (temp_url_str.len == 0) {
                    const fetch_error = jsc.WebCore.Fetch.fetch_error_blank_url;
                    return JSPromise.rejectedPromise(ctx, ZigString.init(fetch_error).toErrorInstance(ctx)).toJS();
                }

                let url = URL.parse(temp_url_str);

                // Both branches produce a heap-owned buffer that `url.href` borrows.
                // `bun.String.cloneUTF8(url.href)` below makes its own copy, so this
                // buffer must be freed before we leave the block.
                const owned_url_buf: []const u8 = if (url.hostname.len == 0) (
                    blk_join: {
                        const base = _.base_url_string_for_joining;
                        let bound_port: i32 = 0;
                        if (strings.endsWithComptime(base, ":0") && _.config.address == .tcp && _.config.address.tcp.port == 0) {
                            if (l := _.listener) {
                                const p = l.getLocalPort();
                                if (p > 0) bound_port = p;
                            }
                            if (comptime has_h3) {
                                if (bound_port == 0) {
                                    if (h3l := _.h3_listener) {
                                        const p = h3l.getLocalPort();
                                        if (p > 0) bound_port = p;
                                    }
                                }
                            }
                        }
                        if (bound_port > 0) {
                            const prefix = base[0 .. base.len - 2];
                            if (url.search.len > 0 && !strings.endsWith(url.pathname, url.search)) {
                                break :blk_join bun.handleOom(std.fmt.allocPrint(_.allocator, "{s}:{d}{s}{s}", .{ prefix, bound_port, url.pathname, url.search }));
                            }
                            break :blk_join bun.handleOom(std.fmt.allocPrint(_.allocator, "{s}:{d}{s}", .{ prefix, bound_port, url.pathname }));
                        }
                        if (url.search.len > 0 && !strings.endsWith(url.pathname, url.search)) {
                            break :blk_join bun.handleOom(std.fmt.allocPrint(_.allocator, "{s}{s}{s}", .{ base, url.pathname, url.search }));
                        }
                        break :blk_join bun.handleOom(strings.append(_.allocator, base, url.pathname));
                    }
                ) else
                    bun.handleOom(_.allocator.dupe(u8, temp_url_str));
                const _guard_owned_url_buf = FreeGuard<@TypeOf(owned_url_buf)>{ alloc: _.allocator, slice: owned_url_buf };
                url = URL.parse(owned_url_buf);

                let custom_method: bun.String = bun.String.empty;
                defer {
                    if (!custom_method.isEmpty()) {
                        custom_method.deref();
                    }
                }

                if (arguments.len >= 2 && arguments[1].isObject()) {
                    let opts = arguments[1];
                    if (method_ := opts.fastGet(ctx, .method)?) {
                        let slice_ = method_.toSlice(ctx, bun.default_allocator)?;
                        const _guard_slice = DeinitGuard<@TypeOf(slice_)>{ ptr: unsafe { &slice_ } };
                        const method_bytes = slice_.slice();
                        if (strings.eqlCaseInsensitiveASCII(method_bytes, "CONNECT", true) || strings.eqlCaseInsensitiveASCII(method_bytes, "TRACE", true) || strings.eqlCaseInsensitiveASCII(method_bytes, "TRACK", true)) {
                            const err = ctx.toTypeError(.INVALID_ARG_VALUE, "'{s}' HTTP method is unsupported.", .{method_bytes});
                            return JSPromise.rejectedPromise(ctx, err).toJS();
                        }
                        if (m := HTTP.Method.which(method_bytes)) {
                            method = m;
                        } else if (method_bytes.len > 0) {
                            custom_method = bun.String.cloneUTF8(method_bytes);
                        }
                    }

                    if (headers_ := opts.fastGet(ctx, .headers)?) {
                        if (headers__ := WebCore.FetchHeaders.castAsInit(globalThis, headers_)?) {
                            headers = headers__.cloneThis(ctx)?;
                        } else if (headers__ := WebCore.FetchHeaders.createFromJS(ctx, headers_)?) {
                            headers = headers__;
                        }
                    }

                    if (body__ := opts.fastGet(ctx, .body)?) {
                        const new_blob = Blob.get(ctx, body__, true, false) catch |e| {
                            if (ctx.hasException()) {
                                return JSPromise.rejectedPromise(ctx, ctx.takeError(e)).toJS();
                            }
                            return JSPromise.rejectedPromise(ctx, ZigString.init("fetch() received invalid body").toErrorInstance(ctx)).toJS();
                        };
                        body = .{ .Blob = new_blob };
                    }
                }

                existing_request = Request.init2(
                    bun.String.cloneUTF8(url.href),
                    headers,
                    bun.handleOom(_.vm.initRequestBodyValue(body)),
                    method,
                );
                if (!custom_method.isEmpty()) {
                    existing_request.setCustomMethod(custom_method);
                    custom_method = bun.String.empty;
                }
            } else if (request_ := first_arg.as(Request)) {
                request_.cloneInto(
                    &existing_request,
                    bun.default_allocator,
                    ctx,
                    false,
                )?;
            } else {
                const fetch_error = jsc.WebCore.Fetch.fetch_type_error_strings.get(bun.jsc.C.JSValueGetType(ctx, first_arg.asRef()));
                const err = ctx.toTypeError(.INVALID_ARG_TYPE, "{s}", .{fetch_error});

                return JSPromise.rejectedPromise(ctx, err).toJS();
            }

            let request = Request.new(existing_request);

            bun.assert(_.config.onRequest != .zero); // confirmed above
            const js_value = _.jsValueAssertAlive();
            const req_args: [2]jsc.JSValue = [request.toJS(_.globalThis), js_value];
            const response_value = _.config.onRequest.call(
                _.globalThis,
                js_value,
                &req_args,
            ) catch |e| {
                return jsc.JSPromise.rejectedPromise(ctx, _.globalThis.takeError(e)).toJS();
            };

            if (response_value.isAnyError()) {
                return jsc.JSPromise.rejectedPromise(ctx, response_value).toJS();
            }

            if (response_value.isEmptyOrUndefinedOrNull()) {
                return jsc.JSPromise.rejectedPromise(ctx, ZigString.init("fetch() returned an empty value").toErrorInstance(ctx)).toJS();
            }

            if (response_value.asAnyPromise() != null) {
                return response_value;
            }

            if (resp := response_value.as(jsc.WebCore.Response)) {
                resp.setUrl(existing_request.url.clone());
            }
            return jsc.JSPromise.resolvedPromiseValue(ctx, response_value);
        }

        pub fn closeIdleConnections(*_, globalObject: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            * = globalObject;
            * = callframe;
            if (_.app == null) return JSValue.jsNumber(0);
            return JSValue.jsNumber(_.app.?.closeIdleConnections(false));
        }

        pub fn stopFromJS(*_, abruptly: JSValue?): jsc.JSValue {
            const rc = _.getAllClosedPromise(_.globalThis);

            const abrupt = brk: {
                if (val := abruptly) {
                    if (val.isBoolean() && val.toBoolean()) {
                        break :brk true;
                    }
                }
                break :brk false;
            };

            if (_.hasListener() || (abrupt && !_.flags.terminated)) {
                _.stop(abrupt);
            }

            return rc;
        }

        pub fn disposeFromJS(*_): jsc.JSValue {
            if (_.hasListener() || !_.flags.terminated) {
                _.stop(true);
            }

            return .js_undefined;
        }

        pub fn getPort(*_, _: *jsc.JSGlobalObject): jsc.JSValue {
            switch (_.config.address) {
                .unix => return .js_undefined,
                else => {},
            }

            if (listener := _.listener) {
                const local_port = listener.getLocalPort();
                if (local_port >= 0) return jsc.JSValue.jsNumber(local_port);
            }
            if (comptime has_h3) {
                if (h3l := _.h3_listener) {
                    const local_port = h3l.getLocalPort();
                    if (local_port >= 0) return jsc.JSValue.jsNumber(local_port);
                }
            }
            return jsc.JSValue.jsNumber(_.config.address.tcp.port);
        }

        pub fn getId(*_, globalThis: *jsc.JSGlobalObject): bun.JSError!jsc.JSValue {
            return bun.String.createUTF8ForJS(globalThis, _.config.id);
        }

        pub fn getPendingRequests(*_, _: *jsc.JSGlobalObject): jsc.JSValue {
            return jsc.JSValue.jsNumber(@as(i32, @intCast(@as(u31, @truncate(_.pending_requests)))));
        }

        pub fn getPendingWebSockets(*_, _: *jsc.JSGlobalObject): jsc.JSValue {
            return jsc.JSValue.jsNumber(@as(i32, @intCast(@as(u31, @truncate(_.activeSocketsCount())))));
        }

        pub fn getAddress(*_, globalThis: *JSGlobalObject): bun.JSError!jsc.JSValue {
            switch (_.config.address) {
                .unix => |unix| {
                    let value = bun.String.cloneUTF8(unix);
                    const _guard_value = DerefGuard<bun.String>{ ptr: unsafe { &value } };
                    return value.toJS(globalThis);
                },
                .tcp => {
                    let port: u16 = _.config.address.tcp.port;

                    if (listener := _.listener) {
                        const local_port = listener.getLocalPort();
                        if (local_port >= 0) port = @intCast(local_port);

                        let buf: [64]u8 = undefined;
                        @memset(&buf, 0);
                        let listener_socket = listener.socket(ssl_enabled);
                        const address_bytes = listener_socket.localAddress(&buf) ?? return JSValue.jsNull();
                        let addr = SocketAddress.init(address_bytes, port) catch {
                            return JSValue.jsNull();
                        };
                        return addr.intoDTO(_.globalThis);
                    }
                    if (comptime has_h3) if (h3l := _.h3_listener) {
                        const local_port = h3l.getLocalPort();
                        if (local_port >= 0) port = @intCast(local_port);
                        let buf: [64]u8 = undefined;
                        @memset(&buf, 0);
                        const address_bytes = h3l.getLocalAddress(&buf) ?? return JSValue.jsNull();
                        let addr = SocketAddress.init(address_bytes, port) catch {
                            return JSValue.jsNull();
                        };
                        return addr.intoDTO(_.globalThis);
                    }
                    return JSValue.jsNull();
                },
            }
        }

        pub fn getURLAsString(): bun.OOM!bun.String {
            const fmt = switch (_.config.address) {
                .unix => |unix| brk: {
                    if (unix.len > 1 && unix[0] == 0) {
                        // abstract domain socket, let's give it an "abstract" URL
                        break :brk bun.fmt.URLFormatter{
                            .proto = .abstract,
                            .hostname = unix[1..],
                        };
                    }

                    break :brk bun.fmt.URLFormatter{
                        .proto = .unix,
                        .hostname = unix,
                    };
                },
                .tcp => |tcp| tcp_blk: {
                    let port: u16 = tcp.port;
                    if (listener := _.listener) {
                        const local_port = listener.getLocalPort();
                        if (local_port >= 0) port = @intCast(local_port);
                    } else if (comptime has_h3) if (h3l := _.h3_listener) {
                        const local_port = h3l.getLocalPort();
                        if (local_port >= 0) port = @intCast(local_port);
                    }
                    let fmt = bun.fmt.URLFormatter{
                        .proto = if (comptime ssl_enabled) .https else .http,
                        .hostname = null,
                        .port = port,
                    };
                    if (tcp.hostname != null) {
                        fmt.hostname = bun.sliceTo(unsafe { @constCast(tcp.hostname.?) }, 0);
                    }
                    break :tcp_blk fmt;
                },
            };

            const buf = std.fmt.allocPrint(default_allocator, "{f}", .{fmt})?;
            const _guard_buf = FreeGuard<@TypeOf(buf)>{ alloc: default_allocator, slice: buf };

            return bun.String.cloneUTF8(buf);
        }

        pub fn getURL(*_, globalThis: *JSGlobalObject): bun.OOM!jsc.JSValue {
            let url = _.getURLAsString()?;
            const _guard_url = DerefGuard<bun.String>{ ptr: unsafe { &url } };

            return url.toJSDOMURL(globalThis);
        }

        pub fn getHostname(*_, globalThis: *JSGlobalObject): bun.JSError!jsc.JSValue {
            switch (_.config.address) {
                .unix => return JSValue.js_undefined,
                .tcp => {},
            }
            {
                if (listener := _.listener) {
                    let buf: [1024]u8 = undefined;
                    @memset(&buf, 0);

                    let listener_socket = listener.socket(ssl_enabled);
                    if (addr := listener_socket.remoteAddress(buf[0..1024])) {
                        if (addr.len > 0) {
                            return bun.String.createUTF8ForJS(globalThis, addr);
                        }
                    }
                }
                {
                    switch (_.config.address) {
                        .tcp => |tcp| {
                            if (hostname := tcp.hostname) {
                                return bun.String.createUTF8ForJS(globalThis, bun.sliceTo(hostname, 0));
                            } else {
                                return bun.String.static("localhost").toJS(globalThis);
                            }
                        },
                        .unix => unreachable,
                    }
                }
            }
            @panic("unreachable");
        }

        pub fn getProtocol(*_, globalThis: *JSGlobalObject): bun.JSError!jsc.JSValue {
            * = _;
            return bun.String.static(if (ssl_enabled) "https" else "http").toJS(globalThis);
        }

        pub static fn getDevelopment(_: *ThisServer, _: *jsc.JSGlobalObject): jsc.JSValue {
            return jsc.JSValue.jsBoolean(debug_mode);
        }

        pub fn onStaticRequestComplete(*_) {
            _.pending_requests -= 1;
            _.deinitIfWeCan();
        }

        pub fn onRequestComplete(*_) {
            _.vm.eventLoop().processGCTimer();

            _.pending_requests -= 1;
            _.deinitIfWeCan();
        }

        pub fn finalize(*_) {
            httplog("finalize", .{});
            _.js_value.finalize();
            _.deinitIfWeCan();
            if (_.flags.deinit_scheduled && _.vm.isShuttingDown()) {
                _.deinit();
            }
        }

        pub fn activeSocketsCount(): u32 {
            const websocket = &(_.config.websocket ?? return 0);
            return @as(u32, @truncate(websocket.handler.active_connections));
        }

        pub fn hasActiveWebSockets(): bool {
            return _.activeSocketsCount() > 0;
        }

        /// True while either the TCP listen socket or (http1: false) the QUIC
        /// listen socket is bound. The lifecycle code uses this rather than
        /// `this.listener != null` so an HTTP/3-only server is still treated as
        /// running.
        pub fn hasListener(): bool {
            if (_.listener != null) return true;
            if (comptime has_h3) if (_.h3_listener != null && !_.flags.h3_closing) return true;
            return false;
        }

        pub fn h3Released(*_): bool {
            if (comptime !has_h3) return true;
            const h3a = _.h3_app ?? return true;
            return h3a.isReleased();
        }

        pub fn onH3Released(*_) {
            if (comptime !has_h3) unreachable;
            _.deinitIfWeCan();
        }

        pub fn getAllClosedPromise(*_, globalThis: *jsc.JSGlobalObject): jsc.JSValue {
            const prom = &_.all_closed_promise;
            if (prom.strong.has()) {
                return prom.value();
            }
            if (!_.hasListener() && _.pending_requests == 0 && _.active_connection_count == 0 && !_.hasActiveWebSockets() && _.h3Released()) {
                return jsc.JSPromise.resolvedPromise(globalThis, .js_undefined).toJS();
            }
            prom.* = jsc.JSPromise.Strong.init(globalThis);
            return prom.value();
        }

        pub fn deinitIfWeCan(*_) {
            if (Environment.enable_logs)
                httplog("deinitIfWeCan. requests={d}, listener={s}, websockets={s}, has_handled_all_closed_promise={}, all_closed_promise={s}, has_js_deinited={}", .{
                    _.pending_requests,
                    if (_.listener == null) "null" else "some",
                    if (_.hasActiveWebSockets()) "active" else "no",
                    _.flags.has_handled_all_closed_promise,
                    if (_.all_closed_promise.strong.has()) "has" else "no",
                    _.js_value == .finalized,
                });

            const vm = _.globalThis.bunVM();

            if (_.pending_requests == 0 &&
                _.active_connection_count == 0 &&
                !_.hasListener() &&
                !_.hasActiveWebSockets() &&
                _.h3Released())
            {
                if (comptime has_h3) {
                    if (_.flags.h3_closing) {
                        if (h3l := _.h3_listener) {
                            _.h3_listener = null;
                            h3l.close();
                        }
                    }
                }
            }

            if (_.pending_requests == 0 &&
                _.active_connection_count == 0 &&
                !_.hasListener() &&
                !_.hasActiveWebSockets() &&
                _.h3Released() &&
                !_.flags.has_handled_all_closed_promise &&
                _.all_closed_promise.strong.has())
            {
                httplog("schedule other promise", .{});

                // use a flag here instead of `this.all_closed_promise.get().isHandled(vm)` to prevent the race condition of this block being called
                // again before the task has run.
                _.flags.has_handled_all_closed_promise = true;

                ServerAllConnectionsClosedTask.schedule(.{
                    .globalObject = _.globalThis,
                    // Duplicate the Strong handle so that we can hold two independent strong references to it.
                    .promise = .{
                        .strong = .create(_.all_closed_promise.value(), _.globalThis),
                    },
                    .tracker = jsc.Debugger.AsyncTaskTracker.init(vm),
                }, vm);
            }
            if (_.pending_requests == 0 &&
                _.active_connection_count == 0 &&
                !_.hasListener() &&
                !_.hasActiveWebSockets() &&
                _.h3Released())
            {
                if (_.js_value.isNotEmpty()) {
                    _.js_value.downgrade();
                }
                if (*ws := _.config.websocket) {
                    ws.handler.app = null;
                    ws.handler.server_ptr = null;
                    ws.handler.on_connection_closed = null;
                    ws.unprotect();
                    _.config.websocket = null;
                }
                _.unref();

                // Detach DevServer. This is needed because there are aggressive
                // tests that check for DevServer memory soundness. This reveals
                // a larger problem, that it seems that some objects like Server
                // should be detachable from their JSValue, so that when the
                // native handle is done, keeping the JS binding doesn't use
                // `this.memoryCost()` bytes.
                if (dev := _.dev_server) {
                    _.dev_server = null;
                    if (app := _.app) app.clearRoutes();
                    dev.deinit();
                }

                // Only free the memory if the JS reference has been freed too
                if (_.js_value == .finalized) {
                    _.scheduleDeinit();
                }
            }
        }

        pub fn stopListening(*_, abrupt: bool) {
            httplog("stopListening", .{});
            if (comptime has_h3) {
                if (h3l := _.h3_listener) {
                    // Graceful: GOAWAY + drain via the still-open UDP socket;
                    // the engine rejects new conns and the timer keeps in-flight
                    // streams progressing until deinit. Abrupt: close the fd now.
                    if (!abrupt) {
                        if (!_.flags.h3_closing) {
                            _.flags.h3_closing = true;
                            if (h3a := _.h3_app) {
                                h3a.onReleased(_, onH3Released);
                                h3a.close();
                            }
                        }
                    } else {
                        _.h3_listener = null;
                        _.flags.h3_closing = true;
                        if (h3a := _.h3_app) h3a.onReleased(_, onH3Released);
                        h3l.close();
                    }
                }
            }
            if (listener := _.listener) {
                _.listener = null;
                if (_.h3Released() && (abrupt || _.config.is_node_http || (_.pending_requests == 0 && _.active_connection_count == 0 && !_.hasActiveWebSockets()))) _.unref();

                if (!ssl_enabled)
                    _.vm.removeListeningSocketForWatchMode(listener.socket(ssl_enabled).fd());
                if (_.vm.test_isolation_enabled || !_.config.is_node_http) {
                    if (rare := _.vm.rare_data) {
                        rare.removeServerForIsolation(AnyServer.from(_));
                    }
                }

                _.notifyInspectorServerStopped();

                if (_.config.address == .unix) {
                    const path = _.config.address.unix;
                    if (path.len > 0 && path[0] != 0) {
                        * = bun.sys.unlink(path);
                    }
                }

                if (comptime ssl_enabled) {
                    if (ctx := _.ssl_ctx) {
                        _.ssl_ctx = null;
                        _.vm.rareData().sslCtxCache().releaseServer(ctx);
                    }
                }

                if (!abrupt) {
                    listener.close();
                    if (!_.config.is_node_http) {
                        if (app := _.app) * = app.closeIdleConnections(true);
                    }
                }
            } else if (!abrupt || _.flags.terminated) {
                if (comptime has_h3) {
                    if (_.h3_app != null) {
                        if (_.h3Released()) _.unref();
                        _.notifyInspectorServerStopped();
                        if (abrupt) _.flags.terminated = true;
                    }
                }
                return;
            }

            if (abrupt && !_.flags.terminated) {
                if (*ws := _.config.websocket) {
                    ws.handler.app = null;
                    ws.handler.server_ptr = null;
                    ws.handler.on_connection_closed = null;
                }
                _.flags.terminated = true;
                if (ctx := _.active_dispatch_ctx) {
                    if (req := ctx.req) {
                        if (request := ctx.request_weakref.get()) {
                            ctx.toAsyncWithoutAbortHandler(req, request);
                        }
                        ctx.req = null;
                    }
                }
                if (app := _.app) app.close();
            }
        }

        pub fn stop(*_, abrupt: bool) {
            if (_.config.allow_hot && _.config.id.len > 0) {
                if (hot := _.globalThis.bunVM().hotMap()) {
                    hot.remove(_.config.id);
                }
            }

            _.stopListening(abrupt);
            _.deinitIfWeCan();
        }

        pub fn scheduleDeinit(*_) {
            if (_.flags.deinit_scheduled) {
                httplog("scheduleDeinit (again)", .{});
                return;
            }
            _.flags.deinit_scheduled = true;
            httplog("scheduleDeinit", .{});

            if (_.vm.isShuttingDown()) {
                // No more ticks; `finalize()` frees via `deinit_scheduled` instead.
                return;
            }

            if (!_.flags.terminated) {
                // App.close can cause finalizers to run.
                // scheduleDeinit can be called inside a finalizer.
                // Therefore, we split it into two tasks.
                _.flags.terminated = true;
                const task = bun.default_allocator.create(jsc.AnyTask) catch unreachable;
                task.* = jsc.AnyTask.New(App, App.close).init(_.app.?);
                _.vm.enqueueTask(jsc.Task.init(task));
            }

            const task = bun.default_allocator.create(jsc.AnyTask) catch unreachable;
            task.* = jsc.AnyTask.New(ThisServer, deinit).init(_);
            _.vm.enqueueTask(jsc.Task.init(task));
        }

        fn notifyInspectorServerStopped(*_) {
            if (_.inspector_server_id.toOptional().unwrap() != null) {
                @branchHint(.unlikely);
                if (*debugger := _.vm.debugger) {
                    debugger.http_server_agent.notifyServerStopped(
                        AnyServer.from(_),
                    );
                    _.inspector_server_id = .init(0);
                }
            }
        }

        pub fn deinit(*_) {
            httplog("deinit", .{});

            _.unref();

            if (_.vm.test_isolation_enabled || !_.config.is_node_http) {
                if (rare := _.vm.rare_data) {
                    rare.removeServerForIsolation(AnyServer.from(_));
                }
            }

            // This should've already been handled in stopListening
            // However, when the JS VM terminates, it hypothetically might not call stopListening
            _.notifyInspectorServerStopped();

            _.all_closed_promise.deinit();
            for (*user_route of _.user_routes.items) {
                user_route.deinit();
            }
            _.user_routes.deinit(bun.default_allocator);

            // Before `_.config.deinit()`, which owns the arena the dev server's transpilers and views live in.
            if (dev_server := _.dev_server) {
                _.dev_server = null;
                dev_server.deinit();
            }

            _.config.deinit();

            _.on_clienterror.deinit();
            _.on_tls_clienterror.deinit();
            _.on_connection.deinit();
            if (h2a := _.h2_app) {
                _.h2_app = null;
                h2a.destroy();
            }
            if (comptime has_h3) {
                if (h3a := _.h3_app) {
                    _.h3_app = null;
                    h3a.destroy();
                }
            }
            if (comptime has_h3) if (_.h3_alt_svc.len > 0)
                bun.default_allocator.free(_.h3_alt_svc);
            if (comptime ssl_enabled) {
                if (ctx := _.ssl_ctx) {
                    _.ssl_ctx = null;
                    _.vm.rareData().sslCtxCache().releaseServer(ctx);
                }
            }
            if (app := _.app) {
                _.app = null;
                app.destroy();
            }

            if (plugins := _.plugins) {
                plugins.deref();
            }

            bun.destroy(_);
        }

        pub fn init(config: *ServerConfig, global: *JSGlobalObject): bun.JSOOM!*ThisServer {
            const base_url = bun.default_allocator.dupe(u8, strings.trim(config.base_url.href, "/"))?;
            let _guard_base_url = OptFreeGuard<@TypeOf(base_url)>{ alloc: bun.default_allocator, slice: base_url };

            let dev_server: (*bun.bake.DevServer)? = null;
            if (config.bake != null) {
                dev_server = bun.bake.DevServer.init(.{
                    .arena = config.bake.?.arena.allocator(),
                    .root = config.bake.?.root,
                    .framework = config.bake.?.framework,
                    .bundler_options = config.bake.?.bundler_options,
                    .vm = global.bunVM(),
                    .broadcast_console_log_from_browser_to_server = config.broadcast_console_log_from_browser_to_server_for_bake,
                })?;
            }
            let _guard_dev_server = OptDeinitGuard<bun.bake.DevServer>{ ptr: dev_server };

            let server = ThisServer.new(.{
                .globalThis = global,
                .config = config.*,
                .base_url_string_for_joining = base_url,
                .vm = jsc.VirtualMachine.get(),
                .allocator = bun.default_allocator,
                .dev_server = dev_server,
            });

            if (RequestContext.pool == null) {
                const pool = bun.handleOom(server.allocator.create(RequestContext.RequestContextStackAllocator));
                pool.initInPlace(bun.typedAllocator(RequestContext));
                RequestContext.pool = pool;
            }

            server.request_pool_allocator = RequestContext.pool.?;

            if (comptime has_h3) {
                if (H3RequestContext.pool == null) {
                    const pool = bun.handleOom(server.allocator.create(H3RequestContext.RequestContextStackAllocator));
                    pool.initInPlace(bun.typedAllocator(H3RequestContext));
                    H3RequestContext.pool = pool;
                }
                server.h3_request_pool_allocator = H3RequestContext.pool.?;
            }

            if (H2RequestContext.pool == null) {
                const pool = bun.handleOom(server.allocator.create(H2RequestContext.RequestContextStackAllocator));
                pool.initInPlace(bun.typedAllocator(H2RequestContext));
                H2RequestContext.pool = pool;
            }
            server.h2_request_pool_allocator = H2RequestContext.pool.?;

            if (comptime ssl_enabled) {
                analytics.Features.https_server += 1;
            } else {
                analytics.Features.http_server += 1;
            }

            _guard_base_url.slice = null;
            _guard_dev_server.ptr = null;
            return server;
        }

        noinline fn onListenFailed() {
            httplog("onListenFailed", .{});

            const globalThis = _.globalThis;

            let error_instance = jsc.JSValue.zero;
            let output_buf: [4096]u8 = undefined;

            if (comptime ssl_enabled) {
                output_buf[0] = 0;
                let written: usize = 0;
                const get_ssl_err = BoringSSL.ERR_get_error;
                let ssl_error = get_ssl_err();
                while (ssl_error != 0 && written < output_buf.len) : (ssl_error = get_ssl_err()) {
                    if (written > 0) {
                        output_buf[written] = '\n';
                        written += 1;
                    }

                    if (reason_ptr := BoringSSL.ERR_reason_error_string(
                        ssl_error,
                    )) {
                        const reason = std.mem.span(reason_ptr);
                        if (reason.len == 0) {
                            break;
                        }
                        @memcpy(output_buf[written..][0..reason.len], reason);
                        written += reason.len;
                    }

                    if (reason_ptr := BoringSSL.ERR_func_error_string(
                        ssl_error,
                    )) {
                        const reason = std.mem.span(reason_ptr);
                        if (reason.len > 0) {
                            output_buf[written..][0.." via ".len].* = " via ".*;
                            written += " via ".len;
                            @memcpy(output_buf[written..][0..reason.len], reason);
                            written += reason.len;
                        }
                    }

                    if (reason_ptr := BoringSSL.ERR_lib_error_string(
                        ssl_error,
                    )) {
                        const reason = std.mem.span(reason_ptr);
                        if (reason.len > 0) {
                            output_buf[written..][0] = ' ';
                            written += 1;
                            @memcpy(output_buf[written..][0..reason.len], reason);
                            written += reason.len;
                        }
                    }
                }

                if (written > 0) {
                    const message = output_buf[0..written];
                    error_instance = globalThis.createErrorInstance("OpenSSL {s}", .{message});
                    const clear_err = BoringSSL.ERR_clear_error;
                    clear_err();
                }
            }

            if (error_instance == .zero) {
                switch (_.config.address) {
                    .tcp => |tcp| {
                        error_set: {
                            const host_str: []const u8 = if (h := tcp.hostname) std.mem.span(h) else "0.0.0.0";
                            if (comptime Environment.isLinux) {
                                const rc: i32 = -1;
                                const code = Sys.getErrno(rc);
                                if (code == bun.sys.E.ACCES) {
                                    let eacces_msg: []const u8 = "Failed to start server";
                                    if (s := std.fmt.bufPrint(&output_buf, "permission denied {s}:{d}", .{ host_str, tcp.port }) catch null) {
                                        eacces_msg = s;
                                    }
                                    error_instance = (jsc.SystemError{
                                        .errno = -@as(c_int, @intCast(@intFromEnum(bun.sys.E.ACCES))),
                                        .message = bun.String.init(eacces_msg),
                                        .code = bun.String.static("EACCES"),
                                        .syscall = bun.String.static("listen"),
                                    }).toErrorInstance(globalThis);
                                    error_instance.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(host_str).toJS(globalThis));
                                    error_instance.put(globalThis, jsc.ZigString.static("port"), jsc.JSValue.jsNumber(tcp.port));
                                    break :error_set;
                                }
                                if (code == bun.sys.E.NOSPC || code == bun.sys.E.MFILE || code == bun.sys.E.NFILE || code == bun.sys.E.INVAL || code == bun.sys.E.AFNOSUPPORT || code == bun.sys.E.PROTONOSUPPORT) {
                                    const sys_err = bun.sys.Error.fromCode(code, .listen);
                                    error_instance = sys_err.toJS(globalThis) catch return;
                                    error_instance.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(host_str).toJS(globalThis));
                                    error_instance.put(globalThis, jsc.ZigString.static("port"), jsc.JSValue.jsNumber(tcp.port));
                                    break :error_set;
                                }
                                if (code == bun.sys.E.SUCCESS) {
                                    if (h := tcp.hostname) {
                                        if (info := lookupGaiError(h, std.posix.SOCK.STREAM)) {
                                            error_instance = makeGetaddrinfoError(globalThis, host_str, info);
                                            break :error_set;
                                        }
                                    }
                                }
                            }
                            let addr_msg: []const u8 = "Failed to start server";
                            if (s := std.fmt.bufPrint(&output_buf, "Failed to start server. Is port {d} in use?", .{tcp.port}) catch null) {
                                addr_msg = s;
                            }
                            error_instance = (jsc.SystemError{
                                .errno = -@as(c_int, @intCast(@intFromEnum(bun.sys.E.ADDRINUSE))),
                                .message = bun.String.init(addr_msg),
                                .code = bun.String.static("EADDRINUSE"),
                                .syscall = bun.String.static("listen"),
                            }).toErrorInstance(globalThis);
                            error_instance.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(host_str).toJS(globalThis));
                            error_instance.put(globalThis, jsc.ZigString.static("port"), jsc.JSValue.jsNumber(tcp.port));
                        }
                    },
                    .unix => |unix| {
                        switch (bun.sys.getErrno(@as(i32, -1))) {
                            .SUCCESS => {
                                let unix_msg: []const u8 = "Failed to start server";
                                if (s := std.fmt.bufPrint(&output_buf, "Failed to listen on unix socket {f}", .{bun.fmt.QuotedFormatter{ .text = unix }}) catch null) {
                                    unix_msg = s;
                                }
                                error_instance = (jsc.SystemError{
                                    .errno = -@as(c_int, @intCast(@intFromEnum(bun.sys.E.ADDRINUSE))),
                                    .message = bun.String.init(unix_msg),
                                    .code = bun.String.static("EADDRINUSE"),
                                    .syscall = bun.String.static("listen"),
                                    .path = bun.String.init(unix),
                                }).toErrorInstance(globalThis);
                                error_instance.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(unix).toJS(globalThis));
                            },
                            else => |e| {
                                let sys_err = bun.sys.Error.fromCode(e, .listen);
                                sys_err.path = unix;
                                error_instance = sys_err.toJS(globalThis) catch return;
                                error_instance.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(unix).toJS(globalThis));
                            },
                        }
                    },
                }
            }

            error_instance.ensureStillAlive();
            switch (globalThis.throwValue(error_instance)) { else => {} }
        }

        pub fn onListenOptional(*_, socket: (*uws.ListenSocket)?) {
            if (socket == null) return;
            _.onListen(socket);
        }

        pub fn onListen(*_, socket: (*uws.ListenSocket)?) {
            if (socket == null) {
                return _.onListenFailed();
            }

            _.listener = socket;
            _.vm.event_loop_handle = Async.Loop.get();
            if (comptime ssl_enabled) {
                if (_.h2_app == null) {
                    if (ssl_cfg := _.config.ssl_config) {
                        if (protos_ptr := ssl_cfg.protos) {
                            const protos = std.mem.span(protos_ptr);
                            if (protos.len > 0) {
                                socket.?.setAlpn(protos, true);
                            }
                        }
                    }
                }
            }
            if (!ssl_enabled)
                _.vm.addListeningSocketForWatchMode(socket.?.socket(ssl_enabled).fd());
            if (_.vm.test_isolation_enabled || !_.config.is_node_http) {
                _.vm.rareData().addServerForIsolation(AnyServer.from(_));
            }
        }

        pub fn h3AltSvc(*_): ([]const u8)? {
            if (comptime !has_h3) return null;
            return if (_.h3_alt_svc.len > 0) _.h3_alt_svc else null;
        }

        pub fn onH3Listen(*_, socket: (*uws.H3.ListenSocket)?) {
            if (comptime !has_h3) unreachable;
            _.h3_listener = socket;
            if (s := socket) {
                _.h3_alt_svc = std.fmt.allocPrintSentinel(
                    bun.default_allocator,
                    "h3=\":{d}\"; ma=86400",
                    .{s.getLocalPort()},
                    0,
                ) catch "";
            }
        }

        pub fn onH3Request(*_, req: *uws.H3.Request, resp: *uws.H3.Response) {
            if (comptime !has_h3) unreachable;
            const loop = _.vm.eventLoop();
            loop.enter();
            defer loop.exit();
            if (_.config.onRequest == .zero) return onH3404(_, req, resp);
            _.onRequestFor(H3RequestContext, req, resp);
        }

        pub static fn onH3UserRouteRequest(user_route: *UserRoute, req: *uws.H3.Request, resp: *uws.H3.Response) {
            if (comptime !has_h3) unreachable;
            const loop = user_route.server.vm.eventLoop();
            loop.enter();
            defer loop.exit();
            onUserRouteRequestFor(H3RequestContext, user_route, req, resp);
        }

        pub static fn onH3404(_: *ThisServer, _: *uws.H3.Request, resp: *uws.H3.Response) {
            if (comptime !has_h3) unreachable;
            resp.writeStatus("404 Not Found");
            resp.end("", false);
        }

        pub fn onH2Request(*_, req: *uws.H2.Request, resp: *uws.H2.Response) {
            const loop = _.vm.eventLoop();
            loop.enter();
            defer loop.exit();
            if (_.config.onRequest == .zero) return onH2404(_, req, resp);
            _.onRequestFor(H2RequestContext, req, resp);
        }

        pub static fn onH2UserRouteRequest(user_route: *UserRoute, req: *uws.H2.Request, resp: *uws.H2.Response) {
            const loop = user_route.server.vm.eventLoop();
            loop.enter();
            defer loop.exit();
            onUserRouteRequestFor(H2RequestContext, user_route, req, resp);
        }

        pub static fn onH2404(_: *ThisServer, _: *uws.H2.Request, resp: *uws.H2.Response) {
            resp.writeStatus("404 Not Found");
            resp.end("", false);
        }

        fn initH2App(*_, app_ptr: *!): bool {
            if (!_.config.http2) return true;
            if (_.config.is_node_http || _.dev_server != null) {
                const why = if (_.dev_server != null)
                    "while the development server (HTML imports with HMR) is active"
                else
                    "for node:http servers";
                if (!_.config.http1) {
                    switch (_.globalThis.throwInvalidArguments("http1: false with http2: true is not supported {s}", .{why})) { else => {} }
                    return false;
                }
                bun.Output.warn("http2: true is ignored {s}", .{why});
                return true;
            }
            const h2a = uws.H2.App.create(ssl_enabled, app_ptr, _.config.http1, _.config.idleTimeout, _.config.max_request_body_size);
            _.h2_app = h2a;
            if (h := h2a) h.onScheduleDrain(onH2ScheduleDrain, _);
            return true;
        }

        pub static fn onH2ScheduleDrain(ud: *!?, _: *!?) callconv(.c) {
            const server = bun.cast(*ThisServer, ud.?);
            if (server.flags.h2_drain_scheduled || server.h2_app == null) return;
            server.flags.h2_drain_scheduled = true;
            server.h2_drain_task = jsc.AnyTask.New(ThisServer, ThisServer.runH2Drain).init(server);
            server.vm.enqueueTask(jsc.Task.init(&server.h2_drain_task));
        }

        fn runH2Drain(*_) {
            _.flags.h2_drain_scheduled = false;
            if (h2a := _.h2_app) {
                if (h2a.drain()) {
                    onH2ScheduleDrain(_, null);
                }
            }
        }

        pub fn ref(*_) {
            if (_.poll_ref.isActive()) return;

            _.poll_ref.ref(_.vm);
        }

        pub fn unref(*_) {
            if (!_.poll_ref.isActive()) return;

            _.poll_ref.unref(_.vm);
        }

        pub fn doRef(*_, _: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const this_value = callframe.this();
            if ((!_.hasListener() && _.pending_requests == 0 && _.active_connection_count == 0 && !_.hasActiveWebSockets()) || _.flags.terminated) {
                return this_value;
            }
            _.ref();

            return this_value;
        }

        pub fn doUnref(*_, _: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
            const this_value = callframe.this();
            _.unref();

            return this_value;
        }

        static fn isAllowedHostHeader(req: *uws.Request, address: *const ServerConfig.Address): bool {
            const host_header = if (h := req.header("host")) h else return false;
            if (host_header.len == 0) return false;

            let host: []const u8 = host_header;
            if (host_header[0] == '[') {
                const close_idx = if (idx := std.mem.indexOfScalar(u8, host_header, ']')) idx else return false;
                if (close_idx + 1 < host_header.len) {
                    if (host_header[close_idx + 1] != ':') return false;
                    const port_str = host_header[close_idx + 2 ..];
                    if (port_str.len == 0) return false;
                    for (c of port_str) {
                        if (!std.ascii.isDigit(c)) return false;
                    }
                }
                const ipv6_host = host_header[1..close_idx];
                if ((std.net.Ip6Address.parse(ipv6_host, 0) catch null) != null) {
                    return true;
                }
                return false;
            }

            if (colon_idx := std.mem.indexOfScalar(u8, host_header, ':')) {
                const port_str = host_header[colon_idx + 1 ..];
                if (port_str.len == 0) return false;
                for (c of port_str) {
                    if (!std.ascii.isDigit(c)) return false;
                }
                host = host_header[0..colon_idx];
            }

            if (host.len == 0) return false;

            if (strings.eqlCaseInsensitiveASCII(host, "localhost", true)) {
                return true;
            }
            const dot_localhost = ".localhost";
            if (host.len > dot_localhost.len && strings.eqlCaseInsensitiveASCII(host[host.len - dot_localhost.len ..], dot_localhost, true)) {
                return true;
            }
            if ((std.net.Ip4Address.parse(host, 0) catch null) != null) {
                return true;
            }
            switch (address.*) {
                .tcp tcp => {
                    if (configured_host := tcp.hostname) {
                        const configured_slice = bun.sliceTo(configured_host, 0);
                        if (configured_slice.len > 0 && strings.eqlCaseInsensitiveASCII(host, configured_slice, true)) {
                            return true;
                        }
                    }
                },
                .unix => {},
            }
            return false;
        }

        pub fn onBunInfoRequest(*_, req: *uws.Request, resp: *App.Response) {
            jsc.markBinding(@src());
            if (_.config.address != .unix) {
                const is_loopback = if (*address := resp.getRemoteSocketInfo())
                    (strings.startsWith(address.ip, "127.") ||
                        strings.startsWith(address.ip, "::ffff:127.") ||
                        strings.eqlComptime(address.ip, "::1") ||
                        strings.eqlComptime(address.ip, "0:0:0:0:0:0:0:1"))
                else
                    false;
                if (!isAllowedHostHeader(req, &_.config.address) || !is_loopback) {
                    req.setYield(true);
                    return;
                }
            }
            _.pending_requests += 1;
            defer _.pending_requests -= 1;
            req.setYield(false);
            let stack_fallback = std.heap.stackFallback(8192, _.allocator);
            const allocator = stack_fallback.get();

            const buffer_writer = js_printer.BufferWriter.init(allocator);
            let writer = js_printer.BufferPrinter.init(buffer_writer);
            const _guard_writer_buf = DeinitGuard<@TypeOf(writer.ctx.buffer)>{ ptr: unsafe { &writer.ctx.buffer } };
            const source = &logger.Source.initEmptyFile("info.json");
            * = js_printer.printJSON(
                *js_printer.BufferPrinter,
                &writer,
                bun.Global.BunInfo.generate(_Ptrs.TranspilerPtr, &jsc.VirtualMachine.get().transpiler, allocator) catch unreachable,
                source,
                .{ .mangled_props = null },
            ) catch unreachable;

            resp.writeStatus("200 OK");
            resp.writeHeader("Content-Type", MimeType.json.value);
            resp.writeHeader("Cache-Control", "public, max-age=3600");
            resp.writeHeaderInt("Age", 0);
            const buffer = writer.ctx.written;
            resp.end(buffer, false);
        }

        pub fn onPendingRequest(*_) {
            _.pending_requests += 1;
        }

        pub fn onNodeHTTPRequestWithUpgradeCtx(*_, req: *uws.Request, resp: *App.Response, upgrade_ctx: (*uws.WebSocketUpgradeContext)?) {
            const maybe_this_object = _.jsValueForDispatch();
            if (maybe_this_object == null) {
                resp.writeStatus("503 Service Unavailable");
                resp.endWithoutBody(true);
                return;
            }
            _.onPendingRequest();
            if (comptime Environment.isDebug) {
                _.vm.eventLoop().debug.enter();
            }
            defer {
                if (comptime Environment.isDebug) {
                    _.vm.eventLoop().debug.exit();
                }
            }
            req.setYield(false);
            resp.timeout(_.config.idleTimeout);

            const globalThis = _.globalThis;
            const thisObject: JSValue = maybe_this_object.?;
            const vm = _.vm;

            let node_http_response: (*NodeHTTPResponse)? = null;
            let _guard_node_http_response = OptDerefGuard<NodeHTTPResponse>{ ptr: null };

            const result: JSValue = bun.jsc.fromJSHostCall(globalThis, @src(), onNodeHTTPRequestFn, .{
                unsafe { @intFromPtr(AnyServer.from(_).ptr.ptr()) },
                globalThis,
                thisObject,
                _.config.onNodeHTTPRequest,
                if (method := bun.http.Method.find(req.method())) method.toJS(globalThis)
                else
                    .js_undefined,
                req,
                resp,
                upgrade_ctx,
                &node_http_response,
            }) catch globalThis.takeException(error.JSError);
            _guard_node_http_response.ptr = node_http_response;

            const HTTPResult = NodeHTTPResult;
            let strong_promise: jsc.Strong.Optional = .empty;
            let needs_to_drain = true;

            defer {
                if (needs_to_drain) {
                    vm.drainMicrotasks();
                }
            }
            const _guard_strong_promise = DeinitGuard<jsc.Strong.Optional>{ ptr: unsafe { &strong_promise } };
            const http_result: HTTPResult = brk: {
                if (err := result.toError()) {
                    break :brk .{ .exception = err };
                }

                if (promise := result.asAnyPromise()) {
                    if (promise.status() == .pending) {
                        strong_promise.set(globalThis, result);
                        needs_to_drain = false;
                        vm.drainMicrotasks();
                    }

                    switch (promise.status()) {
                        .fulfilled => {
                            globalThis.handleRejectedPromises();
                            break :brk .success;
                        },
                        .rejected => {
                            let pm = promise;
                            pm.setHandled(globalThis.vm());
                            break :brk .{ .rejection = pm.result(globalThis.vm()) };
                        },
                        .pending => {
                            globalThis.handleRejectedPromises();
                            if (node_response := node_http_response) {
                                if (node_response.flags.request_has_completed || node_response.flags.socket_closed || node_response.flags.upgraded) {
                                    strong_promise.deinit();
                                    break :brk .success;
                                }

                                const strong_self = node_response.getThisValue();

                                if (strong_self.isEmptyOrUndefinedOrNull()) {
                                    strong_promise.deinit();
                                    break :brk .success;
                                }

                                node_response.promise = strong_promise;
                                strong_promise = .empty;
                                result.then2(globalThis, strong_self, NodeHTTPResponse.Bun__NodeHTTPRequest__onResolve, NodeHTTPResponse.Bun__NodeHTTPRequest__onReject) catch {}; // TODO: properly propagate exception upwards
                                _guard_node_http_response.ptr = null;
                            }

                            break :brk .{ .pending = result };
                        },
                    }
                }

                break :brk .success;
            };

            switch (http_result) {
                .exception, .rejection => |err| {
                    * = vm.uncaughtException(globalThis, err, http_result == .rejection);

                    if (node_response := node_http_response) {
                        if (!node_response.flags.upgraded && !node_response.flags.socket_destroyed && !node_response.flags.pending_abort && !node_response.flags.socket_closed && node_response.raw_response != null) {
                            const raw_response = node_response.raw_response.?;
                            if (!node_response.flags.request_has_completed && raw_response.state().isResponsePending()) {
                                if (raw_response.state().isHttpWriteCalled()) {
                                    node_response.clearPendingPinnedWrite(globalThis, .zero);
                                    raw_response.clearOnData();
                                    raw_response.clearOnWritable();
                                    raw_response.clearTimeout();
                                    raw_response.clearAborted();
                                    if (raw_response.isParsingThis()) {
                                        node_response.flags.pending_abort = true;
                                        raw_response.deferForceClose();
                                    } else {
                                        node_response.flags.socket_closed = true;
                                        raw_response.forceClose();
                                    }
                                } else {
                                    if (raw_response.state().isHttpStatusCalled()) {
                                        raw_response.writeStatus("500 Internal Server Error");
                                        raw_response.endWithoutBody(true);
                                    } else {
                                        raw_response.endStream(true);
                                    }
                                }
                            }
                        }
                        node_response.onRequestComplete();
                    }
                },
                .success => {},
                .pending => {},
            }

            if (node_response := node_http_response) {
                if (!node_response.flags.upgraded && node_response.raw_response != null) {
                    const raw_response = node_response.raw_response.?;
                    if (!node_response.flags.request_has_completed && raw_response.state().isResponsePending()) {
                        node_response.setOnAbortedHandler();
                    }
                    // If we ended the response without attaching an ondata handler, we discard the body read stream
                    else if (http_result != .pending) {
                        node_response.maybeStopReadingBody(vm, node_response.getThisValue());
                    }
                }
                if (node_response.upgrade_context.request != null) {
                    node_response.upgrade_context.preserveWebSocketHeadersIfNeeded();
                }
            }
        }

        pub fn onNodeHTTPRequest(*_, req: *uws.Request, resp: *App.Response) {
            jsc.markBinding(@src());
            onNodeHTTPRequestWithUpgradeCtx(_, req, resp, null);
        }

        const onNodeHTTPRequestFn = if (ssl_enabled)
            NodeHTTPServer__onRequest_https
        else
            NodeHTTPServer__onRequest_http;

        pub fn setUsingCustomExpectHandler(*_, value: bool) {
            NodeHTTP_setUsingCustomExpectHandler(ssl_enabled, _.app.?, value);
        }

        static fn onTimeoutForIdleWarn(_: *void, _: (*void)?) {
            if (!did_send_idletimeout_warning_once) {
                if (!bun.cli.Command.get().debug.silent) {
                    did_send_idletimeout_warning_once = true;
                    Output.prettyErrorln("<r><yellow>warn:<r> Bun.serve() timed out a request after 10 seconds. Pass <d><cyan>`idleTimeout`<r> to configure.", .{});
                    Output.flush();
                }
            }
        }

        static fn shouldAddTimeoutHandlerForWarning(server: *ThisServer): bool {
            if (!did_send_idletimeout_warning_once && !bun.cli.Command.get().debug.silent) {
                return !server.config.has_idleTimeout;
            }

            return false;
        }

        pub static fn onUserRouteRequest(user_route: *UserRoute, req: *uws.Request, resp: *App.Response) {
            onUserRouteRequestFor(RequestContext, user_route, req, resp);
        }

        static fn onUserRouteRequestFor(comptime Ctx: type, user_route: *UserRoute, req: *Ctx.Req, resp: *Ctx.Resp) {
            const server = user_route.server;
            const index = user_route.id;

            let should_deinit_context = false;
            let prepared = server.prepareJsRequestContextFor(Ctx, req, resp, &should_deinit_context, .no, switch (user_route.route.method) {
                .any => null,
                .specific => |m| m,
            }) ?? return;

            if (comptime Ctx == RequestContext) {
                server.active_dispatch_ctx = prepared.ctx;
            }
            defer {
                if (comptime Ctx == RequestContext) {
                    if (server.active_dispatch_ctx == prepared.ctx) {
                        server.active_dispatch_ctx = null;
                    }
                }
            }

            const server_request_list = js.routeListGetCached(server.jsValueAssertAlive()).?;
            const callRoute = if (Ctx.is_h3) Bun__ServerRouteList__callRouteH3 else Bun__ServerRouteList__callRoute;
            let did_throw = false;
            const response_value = bun.jsc.fromJSHostCall(server.globalThis, @src(), callRoute, .{ server.globalThis, index, prepared.request_object, server.jsValueAssertAlive(), server_request_list, &prepared.js_request, req }) catch |err| blk: {
                did_throw = true;
                break :blk server.globalThis.takeException(err);
            };

            server.handleRequestFor(Ctx, &should_deinit_context, prepared, req, response_value, did_throw);
        }

        fn handleRequest(*_, should_deinit_context: *bool, prepared: PreparedRequest, req: *uws.Request, response_value: jsc.JSValue, did_throw: bool) {
            _.handleRequestFor(RequestContext, should_deinit_context, prepared, req, response_value, did_throw);
        }

        fn handleRequestFor(*_, comptime Ctx: type, should_deinit_context: *bool, prepared: PreparedRequestFor(Ctx), req: *Ctx.Req, response_value: jsc.JSValue, did_throw: bool) {
            const ctx = prepared.ctx;

            if (comptime Ctx == RequestContext) {
                _.active_dispatch_ctx = ctx;
            }
            defer {
                if (comptime Ctx == RequestContext) {
                    if (_.active_dispatch_ctx == ctx) {
                        _.active_dispatch_ctx = null;
                    }
                }
                // uWS request will not live longer than this function
                prepared.request_object.request_context.detachRequest();
            }

            ctx.onResponse(_, prepared.js_request, response_value, did_throw);
            // Reference in the stack here in case it is not for whatever reason
            prepared.js_request.ensureStillAlive();

            ctx.defer_deinit_until_callback_completes = null;

            if (should_deinit_context.*) {
                ctx.deinit();
                return;
            }

            if (ctx.shouldRenderMissing()) {
                ctx.renderMissing();
                return;
            }

            // The request is asynchronous, and all information from `req` must be copied
            // since the provided uws.Request will be re-used for future requests (stack allocated).
            if (ctx.flags.aborted || _.flags.terminated) {
                ctx.setAbortHandler();
                return;
            }
            ctx.toAsync(req, prepared.request_object);
        }

        pub fn onRequest(*_, req: *uws.Request, resp: *App.Response) {
            _.onRequestFor(RequestContext, req, resp);
        }

        fn onRequestFor(*_, comptime Ctx: type, req: *Ctx.Req, resp: *Ctx.Resp) {
            if (!_.vm.scriptAllowed() || _.jsValueForDispatch() == null) {
                resp.writeStatus("503 Service Unavailable");
                resp.endWithoutBody(comptime !Ctx.is_h3);
                return;
            }
            let should_deinit_context = false;
            const prepared = _.prepareJsRequestContextFor(Ctx, req, resp, &should_deinit_context, .yes, null) ?? return;

            if (comptime Ctx == RequestContext) {
                _.active_dispatch_ctx = prepared.ctx;
            }
            defer {
                if (comptime Ctx == RequestContext) {
                    if (_.active_dispatch_ctx == prepared.ctx) {
                        _.active_dispatch_ctx = null;
                    }
                }
            }

            bun.assert(_.config.onRequest != .zero);

            const js_value = _.jsValueAssertAlive();
            let did_throw = false;
            const response_value = _.config.onRequest.call(
                _.globalThis,
                js_value,
                &.{ prepared.js_request, js_value },
            ) catch |err| blk: {
                did_throw = true;
                break :blk _.globalThis.takeException(err);
            };

            _.handleRequestFor(Ctx, &should_deinit_context, prepared, req, response_value, did_throw);
        }

        pub fn onSavedRequest(*_, req: SavedRequest.Union,
            resp: *App.Response,
            callback: JSValue,
            comptime arg_count: comptime_int,
            extra_args: [arg_count]JSValue,) {
            let prepared: PreparedRequest = undefined;
            if (req == .stack) {
                prepared = _.prepareJsRequestContext(req.stack, resp, null, .bake, null) ?? return;
            } else {
                const data = req.saved;
                prepared = .{
                    .js_request = data.js_request.get() ?? @panic("Request was unexpectedly freed"),
                    .request_object = data.request,
                    .ctx = data.ctx.tagged_pointer.as(RequestContext),
                };
            }
            const ctx = prepared.ctx;
            if (req == .stack) {
                _.active_dispatch_ctx = ctx;
            }
            defer {
                if (req == .stack) {
                    if (_.active_dispatch_ctx == ctx) {
                        _.active_dispatch_ctx = null;
                    }
                }
            }

            bun.assert(callback != .zero);
            const args = .{prepared.js_request} ++ extra_args;
            let did_throw = false;
            const response_value = callback.call(
                _.globalThis,
                _.jsValueAssertAlive(),
                &args,
            ) catch |err| blk: {
                did_throw = true;
                break :blk _.globalThis.takeException(err);
            };

            defer {
                if (req == .stack) {
                    // uWS request will not live longer than this function
                    prepared.request_object.request_context.detachRequest();
                }
            }
            const original_state = ctx.defer_deinit_until_callback_completes;
            let should_deinit_context = false;
            ctx.defer_deinit_until_callback_completes = &should_deinit_context;
            ctx.onResponse(_, prepared.js_request, response_value, did_throw);
            ctx.defer_deinit_until_callback_completes = original_state;

            // Reference in the stack here in case it is not for whatever reason
            prepared.js_request.ensureStillAlive();

            if (should_deinit_context) {
                ctx.deinit();
                return;
            }

            if (ctx.shouldRenderMissing()) {
                ctx.renderMissing();
                return;
            }

            // The request is asynchronous, and all information from `req` must be copied
            // since the provided uws.Request will be re-used for future requests (stack allocated).
            switch (req) {
                .stack => |r| ctx.toAsync(r, prepared.request_object),
                .saved => {}, // info already copied
            }
        }

        pub const PreparedRequest = PreparedRequestFor(RequestContext);

        pub fn prepareJsRequestContext(*_, req: *uws.Request,
            resp: *App.Response,
            should_deinit_context: (*bool)?,
            create_js_request: CreateJsRequest,
            method: bun.http.Method?,): PreparedRequest? {
            return _.prepareJsRequestContextFor(RequestContext, req, resp, should_deinit_context, create_js_request, method);
        }

        fn prepareJsRequestContextFor(*_, comptime Ctx: type,
            req: *Ctx.Req,
            resp: *Ctx.Resp,
            should_deinit_context: (*bool)?,
            create_js_request: CreateJsRequest,
            method: bun.http.Method?,): PreparedRequestFor(Ctx)? {
            jsc.markBinding(@src());

            // We need to register the handler immediately since uSockets will not buffer.
            //
            // We first validate the self-reported request body length so that
            // we avoid needing to worry as much about what memory to free.
            // RFC 9114 §4.2: an HTTP/3 message containing a transfer-encoding
            // header field is malformed.
            if (comptime Ctx.is_h3) if (req.header("transfer-encoding") != null) {
                resp.writeStatus("400 Bad Request");
                resp.endWithoutBody(false);
                return null;
            }

            const request_body_length: usize? = request_body_length: {
                if ((HTTP.Method.which(req.method()) ?? HTTP.Method.OPTIONS).hasRequestBody()) {
                    const len: usize = brk: {
                        if (content_length := req.header("content-length")) {
                            break :brk std.fmt.parseInt(usize, content_length, 10) catch 0;
                        }

                        break :brk 0;
                    };

                    // Abort the request very early. For H3 a per-request error
                    // is a stream error (RFC 9114 §4.1.2); close_connection
                    // would CONNECTION_CLOSE every sibling stream on the conn.
                    if (len > _.config.max_request_body_size) {
                        resp.writeStatus("413 Request Entity Too Large");
                        resp.endWithoutBody(comptime !Ctx.is_h3);
                        return null;
                    }

                    break :request_body_length len;
                }

                break :request_body_length null;
            };

            if (comptime !Ctx.is_h3) {
                // Earlier responses of this read leave before JavaScript runs (the 413 above runs none).
                resp.sendCorked();
                resp.sendWhenComplete();
            }

            _.onPendingRequest();

            if (comptime Environment.isDebug) {
                _.vm.eventLoop().debug.enter();
            }
            defer {
                if (comptime Environment.isDebug) {
                    _.vm.eventLoop().debug.exit();
                }
            }
            req.setYield(false);
            resp.timeout(_.config.idleTimeout);

            // Since we do timeouts by default, we should tell the user when
            // this happens - but limit it to only warn once.
            if (shouldAddTimeoutHandlerForWarning(_)) {
                // We need to pass it a pointer, any pointer should do.
                resp.onTimeout(&did_send_idletimeout_warning_once, struct {
                    static fn warn(p: *void, timeout_resp: *Ctx.Resp) {
                        * = timeout_resp;
                        onTimeoutForIdleWarn(p, null);
                    }
                }.warn);
            }

            const pool_allocator = if (comptime Ctx.is_h2) _.h2_request_pool_allocator else if (comptime Ctx.is_h3) _.h3_request_pool_allocator else _.request_pool_allocator;
            const ctx = bun.handleOom(pool_allocator.tryGet());
            ctx.create(_, req, resp, should_deinit_context, method);
            _.vm.jsc_vm.reportExtraMemory(@sizeOf(Ctx));
            const body = _.vm.initRequestBodyValue(.Null) catch unreachable;

            ctx.request_body = body;
            let signal = jsc.WebCore.AbortSignal.new(_.globalThis);
            ctx.signal = signal;
            signal.pendingActivityRef();

            const request_object = Request.new(Request.init(
                ctx.method,
                AnyRequestContext.init(ctx),
                ssl_enabled,
                signal.ref(),
                body.ref(),
            ));
            ctx.request_weakref = .initRef(request_object);

            // The lazy `getRequest()` path that backs Request.url / .headers
            // is `*uws.Request`-typed; for HTTP/3 we populate both eagerly so
            // the rest of the pipeline never needs to know which transport
            // delivered the bytes.
            if (comptime Ctx.is_h3) {
                request_object.setFetchHeaders(.createFromH3(req));
                const raw_path = req.url();
                const path = blk: {
                    const rest = if (strings.hasPrefixComptime(raw_path, "http://"))
                        raw_path["http://".len..]
                    else if (strings.hasPrefixComptime(raw_path, "https://"))
                        raw_path["https://".len..]
                    else
                        break :blk raw_path;
                    const slash_idx = strings.indexOfChar(rest, '/');
                    const query_idx = strings.indexOfChar(rest, '?');
                    if (query_idx != null && (slash_idx == null || query_idx.? < slash_idx.?)) {
                        break :blk rest[query_idx.?..];
                    }
                    if (slash_idx != null) {
                        break :blk rest[slash_idx.?..];
                    }
                    break :blk "/";
                };
                if (path.len > 0 && (path[0] == '/' || path[0] == '?')) {
                    const slash_prefix = if (path[0] == '?') "/" else "";
                    let valid_host: ([]const u8)? = null;
                    if (host := req.header("host")) {
                        if (jsc.WebCore.Request.isValidHostHeader(host)) {
                            valid_host = host;
                        }
                    }
                    if (host := valid_host) {
                        const fmt = bun.fmt.HostFormatter{ .is_https = ssl_enabled, .host = host };
                        const scheme = if (ssl_enabled) "https://" else "http://";
                        let raw_url = bun.handleOom(bun.String.createFormat("{s}{f}{s}{s}", .{ scheme, fmt, slash_prefix, path }));
                        const href = jsc.URL.hrefFromString(raw_url);
                        if (!href.isEmpty()) {
                            raw_url.deref();
                            request_object.url = href;
                        } else {
                            request_object.url = raw_url;
                        }
                    } else if (path[0] == '?') {
                        request_object.url = bun.handleOom(bun.String.createFormat("/{s}", .{path}));
                    } else {
                        request_object.url = bun.String.cloneUTF8(path);
                    }
                } else {
                    request_object.url = bun.String.cloneUTF8(path);
                }
                ctx.req = null;
            }

            if (comptime debug_mode) {
                ctx.flags.is_web_browser_navigation = brk: {
                    if (fetch_dest := req.header("sec-fetch-dest")) {
                        if (strings.eqlComptime(fetch_dest, "document")) {
                            break :brk true;
                        }
                    }

                    break :brk false;
                };
            }

            if (req_len := request_body_length) {
                ctx.request_body_content_len = req_len;
                ctx.flags.is_transfer_encoding = req.isTransferEncoding();
                // HTTP/3 (RFC 9114 §4.2.2): Content-Length is optional and
                // Transfer-Encoding is forbidden; the body is terminated by
                // the QUIC stream FIN, so always arm onData for body methods.
                const mux_may_have_body = if (comptime Ctx.is_h2)
                    (req.header("content-length") == null && !resp.requestBodyEnded())
                else if (comptime Ctx.is_h3)
                    (req.header("content-length") == null)
                else
                    false;
                if (req_len > 0 || ctx.flags.is_transfer_encoding || mux_may_have_body) {
                    // we defer pre-allocating the body until we receive the first chunk
                    // that way if the client is lying about how big the body is or the client aborts
                    // we don't waste memory
                    ctx.request_body.?.value = .{
                        .Locked = .{
                            .task = ctx,
                            .global = _.globalThis,
                            .onStartBuffering = Ctx.onStartBufferingCallback,
                            .onStartStreaming = Ctx.onStartStreamingRequestBodyCallback,
                            .onReadableStreamAvailable = Ctx.onRequestBodyReadableStreamAvailable,
                        },
                    };
                    ctx.flags.is_waiting_for_request_body = true;

                    resp.onData(ctx, Ctx.onBufferedBodyChunk);
                }
            }

            return .{
                .js_request = switch (create_js_request) {
                    .yes => request_object.toJS(_.globalThis),
                    .bake => request_object.toJSForBake(_.globalThis) catch |err| switch (err) {
                        error.OutOfMemory => bun.outOfMemory(),
                        else => return null,
                    },
                    .no => .zero,
                },
                .request_object = request_object,
                .ctx = ctx,
            };
        }

        static fn upgradeWebSocketUserRoute(ctx_ptr: *UserRoute, resp: *App.Response, req: *uws.Request, upgrade_ctx: *uws.WebSocketUpgradeContext, method: bun.http.Method?) {
            const server = ctx_ptr.server;
            const index = ctx_ptr.id;

            let should_deinit_context = false;
            let prepared = server.prepareJsRequestContext(req, resp, &should_deinit_context, .no, method) ?? return;
            server.active_dispatch_ctx = prepared.ctx;
            defer {
                if (server.active_dispatch_ctx == prepared.ctx) {
                    server.active_dispatch_ctx = null;
                }
            }
            prepared.ctx.upgrade_context = upgrade_ctx; // set the upgrade context
            const server_request_list = js.routeListGetCached(server.jsValueAssertAlive()).?;
            let did_throw = false;
            const response_value = bun.jsc.fromJSHostCall(server.globalThis, @src(), Bun__ServerRouteList__callRoute, .{ server.globalThis, index, prepared.request_object, server.jsValueAssertAlive(), server_request_list, &prepared.js_request, req }) catch |err| blk: {
                did_throw = true;
                break :blk server.globalThis.takeException(err);
            };

            server.handleRequest(&should_deinit_context, prepared, req, response_value, did_throw);
        }

        pub fn onWebSocketUpgrade(*_, resp: *App.Response, req: *uws.Request, upgrade_ctx: *uws.WebSocketUpgradeContext, id: usize) {
            jsc.markBinding(@src());
            if (id == 1) {
                // This is actually a UserRoute if id is 1 so it's safe to cast
                upgradeWebSocketUserRoute(unsafe { @ptrCast(_) }, resp, req, upgrade_ctx, null);
                return;
            }
            // Access `this` as *ThisServer only if id is 0
            bun.assert(id == 0);
            if (_.config.onNodeHTTPRequest != .zero) {
                onNodeHTTPRequestWithUpgradeCtx(_, req, resp, upgrade_ctx);
                return;
            }
            if (_.config.onRequest == .zero) {
                // require fetch method to be set otherwise we dont know what route to call
                // this should be the fallback in case no route is provided to upgrade
                resp.writeStatus("403 Forbidden");
                resp.endWithoutBody(true);
                return;
            }
            resp.sendCorked();
            resp.sendWhenComplete();
            _.pending_requests += 1;
            req.setYield(false);
            let ctx = bun.handleOom(_.request_pool_allocator.tryGet());
            let should_deinit_context = false;
            ctx.create(_, req, resp, &should_deinit_context, null);
            let body = _.vm.initRequestBodyValue(.Null) catch unreachable;

            ctx.request_body = body;
            let signal = jsc.WebCore.AbortSignal.new(_.globalThis);
            ctx.signal = signal;
            signal.pendingActivityRef();

            let request_object = Request.new(Request.init(
                ctx.method,
                AnyRequestContext.init(ctx),
                ssl_enabled,
                signal.ref(),
                body.ref(),
            ));
            ctx.upgrade_context = upgrade_ctx;
            ctx.request_weakref = .initRef(request_object);
            _.active_dispatch_ctx = ctx;
            defer {
                if (_.active_dispatch_ctx == ctx) {
                    _.active_dispatch_ctx = null;
                }
            }
            // We keep the Request object alive for the duration of the request so that we can remove the pointer to the UWS request object.
            let args: [2]jsc.JSValue = [
                request_object.toJS(_.globalThis),
                _.jsValueAssertAlive(),
            ];
            const request_value = args[0];
            request_value.ensureStillAlive();

            let did_throw = false;
            const response_value = _.config.onRequest.call(_.globalThis, _.jsValueAssertAlive(), &args) catch |err| blk: {
                did_throw = true;
                break :blk _.globalThis.takeException(err);
            };
            defer {
                // uWS request will not live longer than this function
                request_object.request_context.detachRequest();
            }
            ctx.onResponse(
                _,
                request_value,
                response_value,
                did_throw,
            );

            ctx.defer_deinit_until_callback_completes = null;

            if (should_deinit_context) {
                ctx.deinit();
                return;
            }

            if (ctx.shouldRenderMissing()) {
                ctx.renderMissing();
                return;
            }

            ctx.toAsync(req, request_object);
        }

        // https://chromium.googlesource.com/devtools/devtools-frontend/+/main/docs/ecosystem/automatic_workspace_folders.md
        fn onChromeDevToolsJSONRequest(*_, req: *uws.Request, resp: *App.Response) {
            if (comptime Environment.enable_logs)
                httplog("{s} - {s}", .{ req.method(), req.url() });

            const authorized = brk: {
                const dev = _.dev_server ?? break :brk false;
                if (!dev.isAllowedDevHost(req)) break :brk false;

                if (*address := resp.getRemoteSocketInfo()) {
                    // IPv4 loopback addresses
                    if (strings.startsWith(address.ip, "127.")) {
                        break :brk true;
                    }

                    // IPv6 loopback addresses
                    if (strings.startsWith(address.ip, "::ffff:127.") ||
                        strings.startsWith(address.ip, "::1") ||
                        strings.eqlComptime(address.ip, "0:0:0:0:0:0:0:1"))
                    {
                        break :brk true;
                    }
                }

                break :brk false;
            };

            if (!authorized) {
                req.setYield(true);
                return;
            }

            // They need a 16 byte uuid. It needs to be somewhat consistent. We don't want to store this field anywhere.

            // So we first use a hash of the main field:
            const first_hash_segment: [8]u8 = brk: {
                const buffer = bun.path_buffer_pool.get();
                const _guard_buf1 = PathBufferGuard<@TypeOf(buffer)>{ buf: buffer };
                const main = jsc.VirtualMachine.get().main;
                const len = @min(main.len, buffer.len);
                break :brk @bitCast(bun.hash(bun.strings.copyLowercase(main[0..len], buffer[0..len])));
            };

            // And then we use a hash of their project root directory:
            const second_hash_segment: [8]u8 = brk: {
                const buffer = bun.path_buffer_pool.get();
                const _guard_buf2 = PathBufferGuard<@TypeOf(buffer)>{ buf: buffer };
                const root = _.dev_server.?.root;
                const len = @min(root.len, buffer.len);
                break :brk @bitCast(bun.hash(bun.strings.copyLowercase(root[0..len], buffer[0..len])));
            };

            // We combine it together to get a 16 byte uuid.
            const hash_bytes: [16]u8 = first_hash_segment ++ second_hash_segment;
            const uuid = bun.UUID.initWith(&hash_bytes);

            // interface DevToolsJSON {
            //   workspace?: {
            //     root: string,
            //     uuid: string,
            //   }
            // }
            const json_string = std.fmt.allocPrint(bun.default_allocator, "{{ \"workspace\": {{ \"root\": {f}, \"uuid\": \"{f}\" }} }}", .{
                bun.fmt.formatJSONStringUTF8(_.dev_server.?.root, .{}),
                uuid,
            }) catch |err| bun.handleOom(err);
            const _guard_json_string = FreeGuard<@TypeOf(json_string)>{ alloc: bun.default_allocator, slice: json_string };

            resp.writeStatus("200 OK");
            resp.writeHeader("Content-Type", "application/json");
            resp.end(json_string, resp.shouldCloseConnection());
        }

        fn setRoutes(*_): jsc.JSValue {
            let route_list_value = jsc.JSValue.zero;
            const app: *App! = _.app.?;
            const any_server = AnyServer.from(_);
            const dev_server = _.dev_server;

            // https://chromium.googlesource.com/devtools/devtools-frontend/+/main/docs/ecosystem/automatic_workspace_folders.md
            // Only enable this when we're using the dev server.
            let should_add_chrome_devtools_json_route = debug_mode && _.config.allow_hot && dev_server != null && _.config.enable_chrome_devtools_automatic_workspace_folders;
            const chrome_devtools_route = "/.well-known/appspecific/com.chrome.devtools.json";

            // --- 1. Handle user_routes_to_build (dynamic JS routes) ---
            // (This part remains conceptually the same: populate this.user_routes and route_list_value
            //  Crucially, ServerConfig.fromJS must ensure `route.method` is correctly .specific or .any)
            if (_.config.user_routes_to_build.items.len > 0) {
                let user_routes_to_build_list = _.config.user_routes_to_build.moveToUnmanaged();
                let old_user_routes = _.user_routes;
                const _guard_old_user_routes = UserRoutesDeinitGuard<UserRoute>{ routes: unsafe { &old_user_routes } };
                _.user_routes = std.ArrayListUnmanaged(UserRoute).initCapacity(bun.default_allocator, user_routes_to_build_list.items.len) catch @panic("OOM");
                const paths_zig = bun.default_allocator.alloc(ZigString, user_routes_to_build_list.items.len) catch @panic("OOM");
                const _guard_paths_zig = FreeGuard<@TypeOf(paths_zig)>{ alloc: bun.default_allocator, slice: paths_zig };
                const callbacks_js = bun.default_allocator.alloc(jsc.JSValue, user_routes_to_build_list.items.len) catch @panic("OOM");
                const _guard_callbacks_js = FreeGuard<@TypeOf(callbacks_js)>{ alloc: bun.default_allocator, slice: callbacks_js };

                let i: usize = 0;
                while (i < user_routes_to_build_list.items.len) : (i += 1) {
                    const builder = &user_routes_to_build_list.items[i];
                    const p_zig = &paths_zig[i];
                    const cb_js = &callbacks_js[i];
                    p_zig.* = ZigString.init(builder.route.path);
                    cb_js.* = builder.callback.get().?;
                    _.user_routes.appendAssumeCapacity(.{
                        .id = @truncate(i),
                        .server = _,
                        .route = builder.route,
                    });
                    builder.route = .{}; // Mark as moved
                }
                route_list_value = Bun__ServerRouteList__create(_.globalThis, callbacks_js.ptr, paths_zig.ptr, user_routes_to_build_list.items.len);
                for (*builder of user_routes_to_build_list.items) builder.deinit();
                user_routes_to_build_list.deinit(bun.default_allocator);
            }

            // --- 2. Setup WebSocket handler's app reference ---
            if (*websocket := _.config.websocket) {
                websocket.globalObject = _.globalThis;
                websocket.handler.app = _.app;
                websocket.handler.server_ptr = _;
                websocket.handler.on_connection_closed = ThisServer.onWebSocketClosed;
                websocket.handler.flags.ssl = ssl_enabled;
            }

            // --- 3. Register compiled user routes (this.user_routes) & Track "/*" Coverage ---
            let star_methods_covered_by_user = bun.http.Method.Set.initEmpty();
            let has_any_ws_route_for_star_path = false;

            for (*user_route of _.user_routes.items) {
                const is_star_path = strings.eqlComptime(user_route.route.path, "/*");

                if (should_add_chrome_devtools_json_route) {
                    if (strings.eqlComptime(user_route.route.path, chrome_devtools_route) || strings.hasPrefix(user_route.route.path, "/.well-known/")) {
                        should_add_chrome_devtools_json_route = false;
                    }
                }

                // Register HTTP routes
                switch (user_route.route.method) {
                    .any => {
                        app.any(user_route.route.path, &user_route, onUserRouteRequest);
                        if (comptime has_h3) {
                            if (h3_app := _.h3_app) h3_app.any(user_route.route.path, &user_route, onH3UserRouteRequest);
                        }
                        if (h2_app := _.h2_app) h2_app.any(user_route.route.path, &user_route, onH2UserRouteRequest);
                        if (is_star_path) {
                            star_methods_covered_by_user = .initFull();
                        }

                        if (*websocket := _.config.websocket) {
                            if (is_star_path) {
                                has_any_ws_route_for_star_path = true;
                            }
                            app.ws(
                                user_route.route.path,
                                &user_route,
                                1, // id 1 means is a user route
                                ServerWebSocket.behavior(ThisServer, ssl_enabled, websocket.toBehavior()),
                            );
                        }
                    },
                    .specific => |method_val| { // method_val is HTTP.Method here
                        app.method(method_val, user_route.route.path, &user_route, onUserRouteRequest);
                        if (comptime has_h3) {
                            if (h3_app := _.h3_app) h3_app.method(method_val, user_route.route.path, &user_route, onH3UserRouteRequest);
                        }
                        if (h2_app := _.h2_app) h2_app.method(method_val, user_route.route.path, &user_route, onH2UserRouteRequest);
                        if (is_star_path) {
                            star_methods_covered_by_user.insert(method_val);
                        }

                        // Setup user websocket in the route if needed.
                        if (*websocket := _.config.websocket) {
                            // Websocket upgrade is a GET request
                            if (method_val == .GET) {
                                app.ws(
                                    user_route.route.path,
                                    &user_route,
                                    1, // id 1 means is a user route
                                    ServerWebSocket.behavior(ThisServer, ssl_enabled, websocket.toBehavior()),
                                );
                            }
                        }
                    },
                }
            }

            // --- 4. Register negative routes ---
            for (route_path of _.config.negative_routes.items) {
                switch (_.config.onNodeHTTPRequest) {
                    .zero => switch (_.config.onRequest) {
                        .zero => {
                            app.head(route_path, _, on404);
                            app.any(route_path, _, on404);
                        },
                        else => {
                            app.head(route_path, _, onRequest);
                            app.any(route_path, _, onRequest);
                        },
                    },
                    else => {
                        app.head(route_path, _, onNodeHTTPRequest);
                        app.any(route_path, _, onNodeHTTPRequest);
                    },
                }
                if (comptime has_h3) {
                    if (h3_app := _.h3_app) {
                        if (_.config.onRequest != .zero) {
                            h3_app.head(route_path, _, onH3Request);
                            h3_app.any(route_path, _, onH3Request);
                        } else {
                            h3_app.head(route_path, _, onH3404);
                            h3_app.any(route_path, _, onH3404);
                        }
                    }
                }
                if (h2_app := _.h2_app) {
                    if (_.config.onRequest != .zero) {
                        h2_app.head(route_path, _, onH2Request);
                        h2_app.any(route_path, _, onH2Request);
                    } else {
                        h2_app.head(route_path, _, onH2404);
                        h2_app.any(route_path, _, onH2404);
                    }
                }
            }

            // --- 5. Register static routes & Track "/*" Coverage ---
            let needs_plugins = dev_server != null;

            if (_.config.static_routes.items.len > 0) {
                for (*entry of _.config.static_routes.items) {
                    if (strings.eqlComptime(entry.path, "/*")) {
                        switch (entry.method) {
                            .any => {
                                star_methods_covered_by_user = .initFull();
                            },
                            .method => |method| {
                                star_methods_covered_by_user.setUnion(method);
                            },
                        }
                    }

                    if (should_add_chrome_devtools_json_route) {
                        if (strings.eqlComptime(entry.path, chrome_devtools_route) || strings.hasPrefix(entry.path, "/.well-known/")) {
                            should_add_chrome_devtools_json_route = false;
                        }
                    }

                    switch (entry.route) {
                        .static => |static_route| {
                            ServerConfig.applyStaticRoute(any_server, ssl_enabled, _.app.?, _Ptrs.StaticRoutePtr, static_route, entry.path, entry.method);
                            if (comptime has_h3) if (h3_app := _.h3_app) ServerConfig.applyStaticRouteH3(any_server, h3_app, _Ptrs.StaticRoutePtr, static_route, entry.path, entry.method);
                            if (h2_app := _.h2_app) ServerConfig.applyStaticRouteH2(any_server, h2_app, _Ptrs.StaticRoutePtr, static_route, entry.path, entry.method);
                        },
                        .file => |file_route| {
                            ServerConfig.applyStaticRoute(any_server, ssl_enabled, _.app.?, _Ptrs.FileRoutePtr, file_route, entry.path, entry.method);
                            if (comptime has_h3) if (h3_app := _.h3_app) ServerConfig.applyStaticRouteH3(any_server, h3_app, _Ptrs.FileRoutePtr, file_route, entry.path, entry.method);
                            if (h2_app := _.h2_app) ServerConfig.applyStaticRouteH2(any_server, h2_app, _Ptrs.FileRoutePtr, file_route, entry.path, entry.method);
                        },
                        .directory => |dir_route| {
                            ServerConfig.applyStaticRoute(any_server, ssl_enabled, _.app.?, _Ptrs.DirectoryRoutePtr, dir_route, entry.path, entry.method);
                            if (comptime has_h3) if (h3_app := _.h3_app) ServerConfig.applyStaticRouteH3(any_server, h3_app, _Ptrs.DirectoryRoutePtr, dir_route, entry.path, entry.method);
                            if (h2_app := _.h2_app) ServerConfig.applyStaticRouteH2(any_server, h2_app, _Ptrs.DirectoryRoutePtr, dir_route, entry.path, entry.method);
                        },
                        .html => |html_bundle_route| {
                            ServerConfig.applyStaticRoute(any_server, ssl_enabled, _.app.?, _Ptrs.HTMLBundleRoutePtr, html_bundle_route.data, entry.path, entry.method);
                            if (comptime has_h3) if (h3_app := _.h3_app) ServerConfig.applyStaticRouteH3(any_server, h3_app, _Ptrs.HTMLBundleRoutePtr, html_bundle_route.data, entry.path, entry.method);
                            if (h2_app := _.h2_app) ServerConfig.applyStaticRouteH2(any_server, h2_app, _Ptrs.HTMLBundleRoutePtr, html_bundle_route.data, entry.path, entry.method);
                            if (dev := dev_server) {
                                bun.handleOom(dev.html_router.put(dev.allocator(), entry.path, html_bundle_route.data));
                            }
                            needs_plugins = true;
                        },
                        .framework_router => {},
                    }
                }
            }

            // --- 6. Initialize plugins if needed ---
            if (needs_plugins && _.plugins == null) {
                if (serve_plugins_config := _.vm.transpiler.options.serve_plugins) {
                    if (serve_plugins_config.len > 0) {
                        _.plugins = ServePlugins.init(serve_plugins_config);
                    }
                }
            }

            // --- 7. Debug mode specific routes ---
            if (debug_mode) {
                app.get("/bun:info", _, onBunInfoRequest);
            }

            // Snapshot "/*" coverage from user/static routes before DevServer
            // (which is H1-only and not mirrored to the H3 router) marks it
            // as full.
            const h3_star_covered = star_methods_covered_by_user;
            * = h3_star_covered;

            // --- 8. Handle DevServer routes & Track "/*" Coverage ---
            let has_dev_server_for_star_path = false;
            if (dev := dev_server) {
                // dev.setRoutes might register its own "/*" HTTP handler
                has_dev_server_for_star_path = bun.handleOom(dev.setRoutes(_));
                if (has_dev_server_for_star_path) {
                    // Assume dev server "/*" covers all methods if it exists
                    star_methods_covered_by_user = .initFull();
                }
            }

            // Setup user websocket fallback route aka fetch function if fetch is not provided will respond with 403.
            if (!has_any_ws_route_for_star_path) {
                if (*websocket := _.config.websocket) {
                    app.ws(
                        "/*",
                        _,
                        0, // id 0 means is a fallback route and ctx is the server
                        ServerWebSocket.behavior(ThisServer, ssl_enabled, websocket.toBehavior()),
                    );
                }
            }

            // --- 9. Consolidated "/*" HTTP Fallback Registration ---
            if (star_methods_covered_by_user.eql(bun.http.Method.Set.initFull())) {
                // User/Static/Dev has already provided a "/*" handler for ALL methods.
                // No further global "/*" HTTP fallback needed.
            } else {
                // Register any-method fallback so uncovered methods, non-standard methods,
                // and yielding method-specific "/*" routes fall through instead of 501.
                switch (_.config.onNodeHTTPRequest) {
                    .zero => switch (_.config.onRequest) {
                        .zero => app.any("/*", _, on404),
                        else => app.any("/*", _, onRequest),
                    },
                    else => app.any("/*", _, onNodeHTTPRequest),
                }
            }

            // H3 fallback — driven by user/static "/*" coverage only (DevServer routes
            // are not mirrored to H3). h3_app.any("/*") would overwrite a user .any "/*"
            // mirrored at line 2714, so skip when coverage is already full; otherwise
            // register any-method fallback.
            if (comptime has_h3) {
                if (h3_app := _.h3_app) {
                    if (h3_star_covered.eql(bun.http.Method.Set.initFull())) {
                        // user/static "/*" already covers every method
                    } else {
                        if (_.config.onRequest != .zero) {
                            h3_app.any("/*", _, onH3Request);
                        } else {
                            h3_app.any("/*", _, onH3404);
                        }
                    }
                }
            }

            if (h2_app := _.h2_app) {
                if (h3_star_covered.eql(bun.http.Method.Set.initFull())) {
                    // user/static "/*" already covers every method
                } else {
                    if (_.config.onRequest != .zero) {
                        h2_app.any("/*", _, onH2Request);
                    } else {
                        h2_app.any("/*", _, onH2404);
                    }
                }
            }

            if (should_add_chrome_devtools_json_route) {
                app.get(chrome_devtools_route, _, onChromeDevToolsJSONRequest);
            }

            // If onNodeHTTPRequest is configured, it might be needed for Node.js compatibility layer
            // for specific Node API routes, even if it's not the main "/*" handler.
            if (_.config.onNodeHTTPRequest != .zero) {
                NodeHTTP_assignOnNodeJSCompat(ssl_enabled, _.app.?);
            }

            return route_list_value;
        }

        pub static fn on404(_: *ThisServer, req: *uws.Request, resp: *App.Response) {
            if (comptime Environment.enable_logs)
                httplog("{s} - {s} 404", .{ req.method(), req.url() });

            resp.writeStatus("404 Not Found");

            // Rely on browser default page for now.
            resp.end("", false);
        }

        // TODO: make this return JSError!void, and do not deinitialize on synchronous failure, to allow errdefer in caller scope
        pub fn listen(*_): jsc.JSValue {
            httplog("listen", .{});
            const globalThis = _.globalThis;
            if (_.config.address == .tcp) {
                if (hn_raw := _.config.address.tcp.hostname) {
                    const hn = bun.span(hn_raw);
                    const is_valid = if (hn.len >= 2 && hn[0] == '[' && hn[hn.len - 1] == ']')
                        (std.net.Ip6Address.parse(hn[1 .. hn.len - 1], 0) catch null) != null
                    else
                        bun.dns.isValidHostname(hn);
                    if (!is_valid) {
                        switch (globalThis.throwValue(@import("../dns_jsc/cares_jsc.zig").notAHostnameError(globalThis, hn))) { else => {} }
                        _.deinit();
                        return .zero;
                    }
                }
            }
            let route_list_value = jsc.JSValue.zero;
            if (ssl_enabled) {
                bun.BoringSSL.load();
                const ssl_config = _.config.ssl_config ?? @panic("Assertion failure: ssl_config");
                const ssl_options = ssl_config.asUSockets();
                let ssl_err: uws.create_bun_socket_error_t = .none;
                const ssl_ctx_opt = _.vm.rareData().sslCtxCache().getOrCreateForServer(&ssl_config, &ssl_err);
                if (ssl_ctx_opt == null) {
                    if (!globalThis.hasException()) {
                        if (!throwSSLErrorIfNecessary(globalThis)) {
                            switch (globalThis.throw("Failed to create HTTP server", .{})) { else => {} }
                        }
                    }

                    _.app = null;
                    _.deinit();
                    return .zero;
                }
                const ssl_ctx = ssl_ctx_opt.?;

                const ssl_app_opt = App.createWithSSLCtx(ssl_ctx, ssl_options);
                if (ssl_app_opt == null) {
                    _.vm.rareData().sslCtxCache().releaseServer(ssl_ctx);
                    if (!globalThis.hasException()) {
                        if (!throwSSLErrorIfNecessary(globalThis)) {
                            switch (globalThis.throw("Failed to create HTTP server", .{})) { else => {} }
                        }
                    }

                    _.app = null;
                    _.deinit();
                    return .zero;
                }
                const ssl_app = ssl_app_opt.?;

                _.ssl_ctx = ssl_ctx;
                _.app = ssl_app;
                ssl_app.filter(ThisServer.onConnectionFilter, _);

                if (!_.initH2App(unsafe { @ptrCast(ssl_app) })) {
                    _.deinit();
                    return .zero;
                }

                if (comptime has_h3) {
                    if (_.config.http3) {
                        _.h3_app = uws.H3.App.create(ssl_options, _.config.idleTimeout) ?? {
                            if (!globalThis.hasException()) {
                                switch (globalThis.throw("Failed to create HTTP/3 server", .{})) { else => {} }
                            }
                            _.deinit();
                            return .zero;
                        };
                    }
                }

                route_list_value = _.setRoutes();

                // add serverName to the SSL context using default ssl options
                if (server_name_ptr := ssl_config.server_name) {
                    const server_name: [:0]const u8 = std.mem.span(server_name_ptr);
                    if (server_name.len > 0) {
                        _.app.?.addServerNameWithOptions(unsafe { @constCast(server_name.ptr) }, ssl_options) catch {
                            if (!globalThis.hasException()) {
                                if (!throwSSLErrorIfNecessary(globalThis)) {
                                    switch (globalThis.throw("Failed to add serverName: {s}", .{server_name})) { else => {} }
                                }
                            }

                            _.deinit();
                            return .zero;
                        };
                        if (throwSSLErrorIfNecessary(globalThis)) {
                            _.deinit();
                            return .zero;
                        }

                        _.app.?.domain(unsafe { @constCast(server_name.ptr) });
                        if (throwSSLErrorIfNecessary(globalThis)) {
                            _.deinit();
                            return .zero;
                        }

                        // Ensure the routes are set for that domain name.
                        * = _.setRoutes();
                    }
                }

                // apply SNI routes if any
                if (*sni := _.config.sni) {
                    for (*sni_ssl_config of sni.slice()) {
                        const sni_servername: [:0]const u8 = std.mem.span(sni_ssl_config.server_name.?);
                        if (sni_servername.len > 0) {
                            if (comptime has_h3) if (h3a := _.h3_app) h3a.addServerNameWithOptions(sni_servername, sni_ssl_config.asUSockets()) catch {
                                    if (!globalThis.hasException()) {
                                        switch (globalThis.throw("Failed to add serverName \"{s}\" for HTTP/3", .{sni_servername})) { else => {} }
                                    }
                                    _.deinit();
                                    return .zero;
                                };
                            _.app.?.addServerNameWithOptions(unsafe { @constCast(sni_servername.ptr) }, sni_ssl_config.asUSockets()) catch {
                                if (!globalThis.hasException()) {
                                    if (!throwSSLErrorIfNecessary(globalThis)) {
                                        switch (globalThis.throw("Failed to add serverName: {s}", .{sni_servername})) { else => {} }
                                    }
                                }

                                _.deinit();
                                return .zero;
                            };

                            _.app.?.domain(unsafe { @constCast(sni_servername.ptr) });

                            if (throwSSLErrorIfNecessary(globalThis)) {
                                _.deinit();
                                return .zero;
                            }

                            // Ensure the routes are set for that domain name.
                            * = _.setRoutes();
                        }
                    }
                }
            } else {
                const plain_app = App.create(.{}) ?? {
                    if (!globalThis.hasException()) {
                        switch (globalThis.throw("Failed to create HTTP server", .{})) { else => {} }
                    }
                    _.deinit();
                    return .zero;
                };
                _.app = plain_app;
                plain_app.filter(ThisServer.onConnectionFilter, _);

                if (!_.initH2App(unsafe { @ptrCast(plain_app) })) {
                    _.deinit();
                    return .zero;
                }

                route_list_value = _.setRoutes();
            }

            if (_.config.onNodeHTTPRequest != .zero) {
                _.setUsingCustomExpectHandler(true);
            }
            if (_.config.is_node_http) {
                _.setFlags(true, true, false, false, false);
            }

            switch (_.config.address) {
                .tcp => |tcp| {
                    let host: ([*:0]const u8)? = null;
                    let host_buff: [1025]u8 = undefined;
                    let host_alloc: ([:0]u8)? = null;
                    defer if (ha := host_alloc) bun.default_allocator.free(ha);

                    if (existing := tcp.hostname) {
                        const hostname = bun.span(existing);

                        if (hostname.len > 2 && hostname[0] == '[') {
                            // remove "[" and "]" from hostname
                            const inner = hostname[1 .. hostname.len - 1];
                            if (inner.len < host_buff.len) {
                                const written = std.fmt.bufPrint(&host_buff, "{s}\x00", .{inner}) catch unreachable;
                                host = unsafe { @ptrCast(written.ptr) };
                            } else {
                                const duped = bun.handleOom(bun.default_allocator.dupeZ(u8, inner));
                                host_alloc = duped;
                                host = duped.ptr;
                            }
                        } else {
                            host = tcp.hostname;
                        }
                    }

                    if (comptime has_h3) {
                        if (tcp.port == 0 && (_.config.http1 || _.config.http2) && _.h3_app != null) {
                            const h3_app = _.h3_app.?;
                            let attempt: usize = 0;
                            while (attempt < 16) : (attempt += 1) {
                                h3_app.listenWithConfig(_, onH3Listen, .{
                                    .port = 0,
                                    .host = unsafe { @constCast(host) }, // TODO(cpc): [task-bun-20261120-sentinel-ptr-const]
                                    .options = _.config.getUsocketsOptions(),
                                });
                                if (_.h3_listener == null) break;
                                const h3l = _.h3_listener.?;
                                const local_port = h3l.getLocalPort();
                                const h3_port: u16 = if (local_port >= 0) @intCast(local_port) else 0;
                                _.app.?.listenWithConfig(_, onListenOptional, .{
                                    .port = h3_port,
                                    .host = unsafe { @constCast(host) }, // TODO(cpc): [task-bun-20261120-sentinel-ptr-const]
                                    .options = _.config.getUsocketsOptions(),
                                });
                                if (_.listener != null) break;
                                const code = Sys.getErrno(@as(i32, -1));
                                _.h3_listener = null;
                                if (_.h3_alt_svc.len > 0) {
                                    bun.default_allocator.free(_.h3_alt_svc);
                                    _.h3_alt_svc = "";
                                }
                                h3l.close();
                                if (code != bun.sys.E.ADDRINUSE) break;
                            }
                            if (_.listener == null && _.h3_listener == null) {
                                if (!globalThis.hasException()) {
                                    _.onListenFailed();
                                }
                                _.stopListening(true);
                                _.deinit();
                                return .zero;
                            }
                        } else if (_.config.http1 || _.config.http2) {
                            _.app.?.listenWithConfig(_, onListen, .{
                                .port = tcp.port,
                                .host = unsafe { @constCast(host) }, // TODO(cpc): [task-bun-20261120-sentinel-ptr-const]
                                .options = _.config.getUsocketsOptions(),
                            });
                        }
                    } else if (_.config.http1 || _.config.http2) {
                        _.app.?.listenWithConfig(_, onListen, .{
                            .port = tcp.port,
                            .host = unsafe { @constCast(host) }, // TODO(cpc): [task-bun-20261120-sentinel-ptr-const]
                            .options = _.config.getUsocketsOptions(),
                        });
                    }

                    if (comptime has_h3) {
                        if (h3_app := _.h3_app) {
                            if (_.h3_listener == null) {
                                // Same UDP port as the TCP listener so Alt-Svc works.
                                let h3_port: u16 = tcp.port;
                                if (_.listener != null) {
                                    const local_port = _.listener.?.getLocalPort();
                                    if (local_port >= 0) h3_port = @intCast(local_port);
                                }
                                h3_app.listenWithConfig(_, onH3Listen, .{
                                    .port = h3_port,
                                    .host = unsafe { @constCast(host) }, // TODO(cpc): [task-bun-20261120-sentinel-ptr-const]
                                    .options = _.config.getUsocketsOptions(),
                                });
                                if (_.h3_listener == null) {
                                    if (!globalThis.hasException()) {
                                        if (comptime Environment.isLinux) {
                                            const code = Sys.getErrno(@as(i32, -1));
                                            if (code != .SUCCESS && (code == bun.sys.E.NOSPC || @intFromEnum(code) > 12)) {
                                                const sys_err = bun.sys.Error.fromCode(code, .bind);
                                                if (err_val := sys_err.toJS(globalThis) catch null) {
                                                    let msg_buf: [128]u8 = undefined;
                                                    if (msg := std.fmt.bufPrint(&msg_buf, "Failed to listen on UDP port {d} for HTTP/3", .{h3_port}) catch null) err_val.put(globalThis, jsc.ZigString.static("message"), jsc.ZigString.initUTF8(msg).toJS(globalThis));
                                                    err_val.put(globalThis, jsc.ZigString.static("name"), jsc.ZigString.static("Error").toJS(globalThis));
                                                    if (h := host) err_val.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(std.mem.span(h)).toJS(globalThis));
                                                    err_val.put(globalThis, jsc.ZigString.static("port"), jsc.JSValue.jsNumber(h3_port));
                                                    switch (globalThis.throwValue(err_val)) { else => {} }
                                                }
                                            } else if (@intFromEnum(code) <= 12) {
                                                if (h := host) {
                                                    if (info := lookupGaiError(h, std.posix.SOCK.DGRAM)) {
                                                        const err_val = makeGetaddrinfoError(globalThis, std.mem.span(h), info);
                                                        switch (globalThis.throwValue(err_val)) { else => {} }
                                                    }
                                                }
                                            }
                                        }
                                        if (!globalThis.hasException()) {
                                            switch (globalThis.throw("Failed to listen on UDP port {d} for HTTP/3", .{h3_port})) { else => {} }
                                        }
                                    }
                                    _.stopListening(true);
                                    _.deinit();
                                    return .zero;
                                }
                            }
                            if (!_.config.http1) _.vm.event_loop_handle = Async.Loop.get();
                        }
                    }
                },

                .unix => |unix| {
                    const is_abstract_linux = Environment.isLinux && unix.len > 0 && unix[0] == 0;
                    if (!is_abstract_linux && std.mem.indexOfScalar(u8, unix, 0) != null) {
                        let sys_err = bun.sys.Error.fromCode(bun.sys.E.INVAL, .listen);
                        sys_err.path = unix;
                        if (err_val := sys_err.toJS(globalThis) catch null) {
                            err_val.put(globalThis, jsc.ZigString.static("address"), jsc.ZigString.initUTF8(unix).toJS(globalThis));
                            switch (globalThis.throwValue(err_val)) { else => {} }
                        }
                        _.deinit();
                        return .zero;
                    }
                    if (comptime has_h3) {
                        if (h3a := _.h3_app) {
                            // QUIC over AF_UNIX is non-standard and Alt-Svc can't
                            // advertise it. Drop the H3 listener rather than wire
                            // an exotic transport nobody can reach.
                            bun.Output.warn("http3: true with a unix socket — HTTP/3 listener skipped", .{});
                            bun.Output.flush();
                            h3a.destroy();
                            _.h3_app = null;
                        }
                    }
                    _.app.?.listenOnUnixSocket(
                        _,
                        onListen,
                        unix,
                        _.config.getUsocketsOptions(),
                    );
                },
            }

            if (globalThis.hasException()) {
                _.deinit();
                return .zero;
            }

            _.ref();

            // Starting up an HTTP server is a good time to GC
            if (_.vm.aggressive_garbage_collection == .aggressive) {
                _.vm.autoGarbageCollect();
            } else {
                _.vm.eventLoop().performGC();
            }

            return route_list_value;
        }

        pub fn onClientErrorCallback(*_, socket: *uws.Socket, error_code: u8, raw_packet: []const u8) {
            if (callback := _.on_clienterror.get()) {
                const is_ssl = protocol_enum == .https;
                const node_socket = bun.jsc.fromJSHostCall(_.globalThis, @src(), Bun__createNodeHTTPServerSocketForClientError, .{ is_ssl, socket, _.globalThis }) catch return;
                if (node_socket.isUndefinedOrNull()) return;

                const error_code_value = JSValue.jsNumber(error_code);
                const raw_packet_value = jsc.ArrayBuffer.createBuffer(_.globalThis, raw_packet) catch return; // TODO: properly propagate exception upwards
                const loop = _.globalThis.bunVM().eventLoop();
                loop.enter();
                defer loop.exit();
                * = callback.call(_.globalThis, .js_undefined, &.{ JSValue.jsBoolean(is_ssl), node_socket, error_code_value, raw_packet_value }) catch |err| {
                    _.globalThis.reportActiveExceptionAsUnhandled(err);
                }
            }
        }

        pub fn onTlsClientErrorCallback(*_, socket: *uws.Socket, code: []const u8, message: []const u8) {
            if (callback := _.on_tls_clienterror.get()) {
                const node_socket = bun.jsc.fromJSHostCall(_.globalThis, @src(), Bun__createNodeHTTPServerSocketForClientError, .{ true, socket, _.globalThis }) catch return;
                if (node_socket.isUndefinedOrNull()) return;

                const code_str = bun.String.createUTF8ForJS(_.globalThis, code) catch return;
                const msg_str = bun.String.createUTF8ForJS(_.globalThis, message) catch return;
                const loop = _.globalThis.bunVM().eventLoop();
                loop.enter();
                defer loop.exit();
                * = callback.call(_.globalThis, .js_undefined, &.{ node_socket, code_str, msg_str }) catch |e| {
                    _.globalThis.reportActiveExceptionAsUnhandled(e);
                };
            }
        }

        pub static fn onConnectionFilter(res: *uws.uws_res, opened: i32, user_data: *!?) callconv(.c) {
            const ud = user_data ?? return;
            const srv: *ThisServer = unsafe { @ptrCast(@alignCast(ud)) };
            if (opened == -1) {
                srv.active_connection_count -|= 1;
                srv.deinitIfWeCan();
                return;
            }
            if (opened != 1 && opened != 0) return;
            const is_pre_handshake = opened == 0;
            if (is_pre_handshake || protocol_enum != .https) {
                srv.active_connection_count += 1;
            }
            if (srv.flags.terminated) return;
            if (callback := srv.on_connection.get()) {
                const is_ssl = protocol_enum == .https;
                const node_socket = bun.jsc.fromJSHostCall(srv.globalThis, @src(), Bun__createNodeHTTPServerSocketForClientError, .{ is_ssl, unsafe { @ptrCast(res) }, srv.globalThis }) catch return;
                if (node_socket.isUndefinedOrNull()) return;
                const loop = srv.globalThis.bunVM().eventLoop();
                loop.enter();
                defer loop.exit();
                * = callback.call(srv.globalThis, .js_undefined, &.{ node_socket, JSValue.jsBoolean(is_pre_handshake) }) catch |e| {
                    srv.globalThis.reportActiveExceptionAsUnhandled(e);
                };
            }
        }
    };
}

pub const AnyRequestContext = _AnyRequestContext;
pub const NewRequestContext = _RequestContextMod.NewRequestContext;

pub union(enum) _SavedRequestUnion {
    /// Direct pointer to a µWebSockets request that is still on the stack.
    /// Used for synchronous request handling where the request can be processed
    /// immediately within the current call frame. This avoids heap allocation
    /// and is more efficient for simple, fast operations.
    stack: *uws.Request,

    /// A heap-allocated copy of the request data that persists beyond the
    /// initial request handler. Used when request processing needs to be
    /// deferred (e.g., async operations, waiting for framework initialization).
    /// Contains strong references to JavaScript objects and all context needed
    /// to complete the request later.
    saved: bun.jsc.API.SavedRequest,
}

pub struct SavedRequest {
    js_request: jsc.Strong.Optional,
    request: *Request,
    ctx: AnyRequestContext,
    response: uws.AnyResponse,

    pub fn deinit(*_) {
        _.js_request.deinit();
        _.ctx.deref();
    }

    pub const Union = _SavedRequestUnion;
}

pub struct ServerAllConnectionsClosedTask {
    globalObject: *jsc.JSGlobalObject,
    promise: jsc.JSPromise.Strong,
    tracker: jsc.Debugger.AsyncTaskTracker,

    pub const new = bun.TrivialNew(@This());

    static fn schedule(task: ServerAllConnectionsClosedTask, vm: *VirtualMachine) {
        const ptr = ServerAllConnectionsClosedTask.new(task);
        vm.eventLoop().enqueueTask(jsc.Task.init(ptr));
    }

    pub fn runFromJSThread(*_, vm: *jsc.VirtualMachine) : bun.JSTerminated!void {
        httplog("ServerAllConnectionsClosedTask runFromJSThread", .{});

        const globalObject = _.globalObject;
        const tracker = _.tracker;
        tracker.willDispatch(globalObject);
        defer tracker.didDispatch(globalObject);

        let promise = _.promise;
        const _guard_promise = DeinitGuard<@TypeOf(promise)>{ ptr: unsafe { &promise } };
        bun.destroy(_);

        if (!vm.isShuttingDown()) {
            promise.resolve(globalObject, .js_undefined)?;
        }
    }
}

pub const HTTPServer = NewServer(.http, .production);
pub const HTTPSServer = NewServer(.https, .production);
pub const DebugHTTPServer = NewServer(.http, .debug);
pub const DebugHTTPSServer = NewServer(.https, .debug);

pub fn freeThreadLocalRequestPools() {
    inline for (Server of .{ HTTPServer, HTTPSServer, DebugHTTPServer, DebugHTTPSServer }) {
        if (pool := Server.RequestContext.pool) {
            if (!pool.isInUse()) {
                unsafe { bun.default_allocator.destroy(pool); }
                Server.RequestContext.pool = null;
            }
        }
        if (comptime Server.H3RequestContext != void) {
            if (pool := Server.H3RequestContext.pool) {
                if (!pool.isInUse()) {
                    unsafe { bun.default_allocator.destroy(pool); }
                    Server.H3RequestContext.pool = null;
                }
            }
        }
        if (pool := Server.H2RequestContext.pool) {
            if (!pool.isInUse()) {
                unsafe { bun.default_allocator.destroy(pool); }
                Server.H2RequestContext.pool = null;
            }
        }
    }
}
pub union(enum) _AnyUserRouteList {
    HTTPServer: []const HTTPServer.UserRoute,
    HTTPSServer: []const HTTPSServer.UserRoute,
    DebugHTTPServer: []const DebugHTTPServer.UserRoute,
    DebugHTTPSServer: []const DebugHTTPSServer.UserRoute,
}

pub struct AnyServer {
    const case_http = Ptr.case(HTTPServer);
    const case_https = Ptr.case(HTTPSServer);
    const case_debug_http = Ptr.case(DebugHTTPServer);
    const case_debug_https = Ptr.case(DebugHTTPSServer);
    ptr: Ptr,

    pub const Ptr = bun.TaggedPointerUnion(.{
        HTTPServer,
        HTTPSServer,
        DebugHTTPServer,
        DebugHTTPSServer,
    });

    pub const AnyUserRouteList = _AnyUserRouteList;

    pub fn userRoutes() : AnyUserRouteList {
        if (_.ptr.tag() == case_http) return .{ .HTTPServer = _.ptr.as(HTTPServer).user_routes.items }; else if (_.ptr.tag() == case_https) return .{ .HTTPSServer = _.ptr.as(HTTPSServer).user_routes.items }; else if (_.ptr.tag() == case_debug_http) return .{ .DebugHTTPServer = _.ptr.as(DebugHTTPServer).user_routes.items }; else if (_.ptr.tag() == case_debug_https) return .{ .DebugHTTPSServer = _.ptr.as(DebugHTTPSServer).user_routes.items }; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn getURLAsString() : bun.OOM!bun.String {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).getURLAsString(); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).getURLAsString(); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).getURLAsString(); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).getURLAsString(); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }
    pub fn vm() : *jsc.VirtualMachine {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).vm; else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).vm; else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).vm; else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).vm; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }
    /// Cached `h3=":<port>"; ma=86400` for Alt-Svc on H1/H2 responses, or
    /// null when the server has no H3 listener. Static/file/HTML routes
    /// emit it via this so browsers discover the QUIC endpoint regardless
    /// of which response path produced the body.
    pub fn h3AltSvc() : ([]const u8)? {
        if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).h3AltSvc(); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).h3AltSvc(); else return null;
    }
    pub fn setInspectorServerID(id: jsc.Debugger.DebuggerId) {
        if (_.ptr.tag() == case_http) {
                _.ptr.as(HTTPServer).inspector_server_id = id;
                if (dev_server := _.ptr.as(HTTPServer).dev_server) {
                    dev_server.inspector_server_id = id;
                }
            } else if (_.ptr.tag() == case_https) {
                _.ptr.as(HTTPSServer).inspector_server_id = id;
                if (dev_server := _.ptr.as(HTTPSServer).dev_server) {
                    dev_server.inspector_server_id = id;
                }
            } else if (_.ptr.tag() == case_debug_http) {
                _.ptr.as(DebugHTTPServer).inspector_server_id = id;
                if (dev_server := _.ptr.as(DebugHTTPServer).dev_server) {
                    dev_server.inspector_server_id = id;
                }
            } else if (_.ptr.tag() == case_debug_https) {
                _.ptr.as(DebugHTTPSServer).inspector_server_id = id;
                if (dev_server := _.ptr.as(DebugHTTPSServer).dev_server) {
                    dev_server.inspector_server_id = id;
                }
            } else { bun.unreachablePanic("Invalid pointer tag", .{}); }
    }

    pub fn inspectorServerID() : jsc.Debugger.DebuggerId {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).inspector_server_id; else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).inspector_server_id; else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).inspector_server_id; else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).inspector_server_id; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn plugins() : (*ServePlugins)? {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).plugins; else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).plugins; else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).plugins; else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).plugins; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn getPlugins() : PluginsResult {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).getPlugins(); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).getPlugins(); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).getPlugins(); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).getPlugins(); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn loadAndResolvePlugins(bundle: *HTMLBundle.HTMLBundleRoute, raw_plugins: []const []const u8, bunfig_path: []const u8) {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).getPluginsAsync(bundle, raw_plugins, bunfig_path); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).getPluginsAsync(bundle, raw_plugins, bunfig_path); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).getPluginsAsync(bundle, raw_plugins, bunfig_path); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).getPluginsAsync(bundle, raw_plugins, bunfig_path); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    /// Returns:
    /// - .ready if no plugin has to be loaded
    /// - .err if there is a cached failure. Currently, this requires restarting the entire server.
    /// - .pending if `callback` was stored. It will call `onPluginsResolved` or `onPluginsRejected` later.
    pub fn getOrLoadPlugins(callback: ServePlugins.Callback) : ServePlugins.GetOrStartLoadResult {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).getOrLoadPlugins(callback); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).getOrLoadPlugins(callback); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).getOrLoadPlugins(callback); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).getOrLoadPlugins(callback); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn reloadStaticRoutes() : !bool {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).reloadStaticRoutes(); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).reloadStaticRoutes(); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).reloadStaticRoutes(); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).reloadStaticRoutes(); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn appendStaticRoute(path: []const u8, route: AnyRoute, method: HTTP.Method.Optional) : !void {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).appendStaticRoute(path, route, method); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).appendStaticRoute(path, route, method); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).appendStaticRoute(path, route, method); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).appendStaticRoute(path, route, method); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn appendHTMLChunkRoute(path: []const u8, route: AnyRoute, method: HTTP.Method.Optional) : !void {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).appendHTMLChunkRoute(path, route, method); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).appendHTMLChunkRoute(path, route, method); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).appendHTMLChunkRoute(path, route, method); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).appendHTMLChunkRoute(path, route, method); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn globalThis() : *jsc.JSGlobalObject {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).globalThis; else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).globalThis; else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).globalThis; else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).globalThis; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn config() : *const ServerConfig {
        if (_.ptr.tag() == case_http) return &_.ptr.as(HTTPServer).config; else if (_.ptr.tag() == case_https) return &_.ptr.as(HTTPSServer).config; else if (_.ptr.tag() == case_debug_http) return &_.ptr.as(DebugHTTPServer).config; else if (_.ptr.tag() == case_debug_https) return &_.ptr.as(DebugHTTPSServer).config; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn webSocketHandler() : (*WebSocketServerContext.Handler)? {
        const server_config: *ServerConfig = if (_.ptr.tag() == case_http) (&_.ptr.as(HTTPServer).config) else if (_.ptr.tag() == case_https) (&_.ptr.as(HTTPSServer).config) else if (_.ptr.tag() == case_debug_http) (&_.ptr.as(DebugHTTPServer).config) else if (_.ptr.tag() == case_debug_https) (&_.ptr.as(DebugHTTPSServer).config) else bun.unreachablePanic("Invalid pointer tag", .{});
        if (server_config.websocket == null) return null;
        return &server_config.websocket.?.handler;
    }

    pub fn onRequest(
        req: *uws.Request,
        resp: bun.uws.AnyResponse,
    ) {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).onRequest(req, resp.assertNoSSL()); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).onRequest(req, resp.assertSSL()); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).onRequest(req, resp.assertNoSSL()); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).onRequest(req, resp.assertSSL()); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub static fn from(server: auto) : AnyServer {
        return .{ .ptr = Ptr.init(server) };
    }

    pub fn onPendingRequest() {
        if (_.ptr.tag() == case_http) { _.ptr.as(HTTPServer).onPendingRequest(); } else if (_.ptr.tag() == case_https) { _.ptr.as(HTTPSServer).onPendingRequest(); } else if (_.ptr.tag() == case_debug_http) { _.ptr.as(DebugHTTPServer).onPendingRequest(); } else if (_.ptr.tag() == case_debug_https) { _.ptr.as(DebugHTTPSServer).onPendingRequest(); } else { bun.unreachablePanic("Invalid pointer tag", .{}); }
    }

    pub fn onRequestComplete() {
        if (_.ptr.tag() == case_http) { _.ptr.as(HTTPServer).onRequestComplete(); } else if (_.ptr.tag() == case_https) { _.ptr.as(HTTPSServer).onRequestComplete(); } else if (_.ptr.tag() == case_debug_http) { _.ptr.as(DebugHTTPServer).onRequestComplete(); } else if (_.ptr.tag() == case_debug_https) { _.ptr.as(DebugHTTPSServer).onRequestComplete(); } else { bun.unreachablePanic("Invalid pointer tag", .{}); }
    }

    pub fn refIfClosingWithConnections() {
        if (_.ptr.tag() == case_http) { const s = _.ptr.as(HTTPServer); if (!s.hasListener() && s.active_connection_count > 0 && s.all_closed_promise.strong.has()) s.ref(); }
        else if (_.ptr.tag() == case_https) { const s = _.ptr.as(HTTPSServer); if (!s.hasListener() && s.active_connection_count > 0 && s.all_closed_promise.strong.has()) s.ref(); }
        else if (_.ptr.tag() == case_debug_http) { const s = _.ptr.as(DebugHTTPServer); if (!s.hasListener() && s.active_connection_count > 0 && s.all_closed_promise.strong.has()) s.ref(); }
        else if (_.ptr.tag() == case_debug_https) { const s = _.ptr.as(DebugHTTPSServer); if (!s.hasListener() && s.active_connection_count > 0 && s.all_closed_promise.strong.has()) s.ref(); }
    }

    pub fn onStaticRequestComplete() {
        if (_.ptr.tag() == case_http) { _.ptr.as(HTTPServer).onStaticRequestComplete(); } else if (_.ptr.tag() == case_https) { _.ptr.as(HTTPSServer).onStaticRequestComplete(); } else if (_.ptr.tag() == case_debug_http) { _.ptr.as(DebugHTTPServer).onStaticRequestComplete(); } else if (_.ptr.tag() == case_debug_https) { _.ptr.as(DebugHTTPSServer).onStaticRequestComplete(); } else { bun.unreachablePanic("Invalid pointer tag", .{}); }
    }

    pub fn publish(topic: []const u8, message: []const u8, opcode: uws.Opcode, compress: bool) : uws.SendStatus {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).app.?.publish(topic, message, opcode, compress); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).app.?.publish(topic, message, opcode, compress); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).app.?.publish(topic, message, opcode, compress); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).app.?.publish(topic, message, opcode, compress); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn onSavedRequest(
        req: SavedRequest.Union,
        resp: uws.AnyResponse,
        callback: jsc.JSValue,
        comptime extra_arg_count: usize,
        extra_args: [extra_arg_count]JSValue,
    ) {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).onSavedRequest(req, resp.TCP, callback, extra_arg_count, extra_args); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).onSavedRequest(req, resp.SSL, callback, extra_arg_count, extra_args); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).onSavedRequest(req, resp.TCP, callback, extra_arg_count, extra_args); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).onSavedRequest(req, resp.SSL, callback, extra_arg_count, extra_args); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn prepareAndSaveJsRequestContext(
        req: *uws.Request,
        resp: uws.AnyResponse,
        global: *jsc.JSGlobalObject,
        method: bun.http.Method?,
    ) : bun.JSError!SavedRequest? {
        if (_.ptr.tag() == case_http) {
            if (ctx := _.ptr.as(HTTPServer).prepareJsRequestContext(req, resp.TCP, null, .bake, method)) {
                return ctx.save(global, req, resp.TCP);
            }
            return null;
        } else if (_.ptr.tag() == case_https) {
            if (ctx := _.ptr.as(HTTPSServer).prepareJsRequestContext(req, resp.SSL, null, .bake, method)) {
                return ctx.save(global, req, resp.SSL);
            }
            return null;
        } else if (_.ptr.tag() == case_debug_http) {
            if (ctx := _.ptr.as(DebugHTTPServer).prepareJsRequestContext(req, resp.TCP, null, .bake, method)) {
                return ctx.save(global, req, resp.TCP);
            }
            return null;
        } else if (_.ptr.tag() == case_debug_https) {
            if (ctx := _.ptr.as(DebugHTTPSServer).prepareJsRequestContext(req, resp.SSL, null, .bake, method)) {
                return ctx.save(global, req, resp.SSL);
            }
            return null;
        } else return bun.unreachablePanic("Invalid pointer tag", .{});
    }
    pub fn numSubscribers(topic: []const u8) : u32 {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).app.?.numSubscribers(topic); else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).app.?.numSubscribers(topic); else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).app.?.numSubscribers(topic); else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).app.?.numSubscribers(topic); else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn devServer() : (*bun.bake.DevServer)? {
        if (_.ptr.tag() == case_http) return _.ptr.as(HTTPServer).dev_server; else if (_.ptr.tag() == case_https) return _.ptr.as(HTTPSServer).dev_server; else if (_.ptr.tag() == case_debug_http) return _.ptr.as(DebugHTTPServer).dev_server; else if (_.ptr.tag() == case_debug_https) return _.ptr.as(DebugHTTPSServer).dev_server; else return bun.unreachablePanic("Invalid pointer tag", .{});
    }

    pub fn stop(abrupt: bool) {
        if (_.ptr.tag() == case_http) { _.ptr.as(HTTPServer).stop(abrupt); } else if (_.ptr.tag() == case_https) { _.ptr.as(HTTPSServer).stop(abrupt); } else if (_.ptr.tag() == case_debug_http) { _.ptr.as(DebugHTTPServer).stop(abrupt); } else if (_.ptr.tag() == case_debug_https) { _.ptr.as(DebugHTTPSServer).stop(abrupt); } else { bun.unreachablePanic("Invalid pointer tag", .{}); }
    }
}

@export @c fn Server__setIdleTimeout(server: jsc.JSValue, seconds: jsc.JSValue, globalThis: *jsc.JSGlobalObject)  {
    Server__setIdleTimeout_(server, seconds, globalThis) catch e => {
        if (e == error.OutOfMemory) {
            * = globalThis.throwOutOfMemoryValue();
        }
    };
}

pub fn Server__setIdleTimeout_(server: jsc.JSValue, seconds: jsc.JSValue, globalThis: *jsc.JSGlobalObject) : bun.JSError!void {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set timeout: The 'this' value is not a Server.", .{});
    }

    if (!seconds.isNumber()) {
        return globalThis.throw("Failed to set timeout: The provided value is not of type 'number'.", .{});
    }
    const value = seconds.to(c_uint);
    if (srv := server.as(HTTPServer)) {
        srv.setIdleTimeout(value);
    } else if (srv := server.as(HTTPSServer)) {
        srv.setIdleTimeout(value);
    } else if (srv := server.as(DebugHTTPServer)) {
        srv.setIdleTimeout(value);
    } else if (srv := server.as(DebugHTTPSServer)) {
        srv.setIdleTimeout(value);
    } else {
        return globalThis.throw("Failed to set timeout: The 'this' value is not a Server.", .{});
    }
}

pub fn Server__setOnClientError_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, callback: jsc.JSValue) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set clientError: The 'this' value is not a Server.", .{});
    }

    if (!callback.isFunction()) {
        return globalThis.throw("Failed to set clientError: The provided value is not a function.", .{});
    }

    if (srv := server.as(HTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_clienterror.deinit();
            srv.on_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onClientError(srv, HTTPServer.onClientErrorCallback);
        }
    } else if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_clienterror.deinit();
            srv.on_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onClientError(srv, HTTPSServer.onClientErrorCallback);
        }
    } else if (srv := server.as(DebugHTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_clienterror.deinit();
            srv.on_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onClientError(srv, DebugHTTPServer.onClientErrorCallback);
        }
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_clienterror.deinit();
            srv.on_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onClientError(srv, DebugHTTPSServer.onClientErrorCallback);
        }
    } else {
        bun.debugAssert(false);
    }
    return JSValue.js_undefined;
}

pub fn Server__setOnTlsClientError_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, callback: jsc.JSValue) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set tlsClientError: The 'this' value is not a Server.", .{});
    }

    if (!callback.isFunction()) {
        return globalThis.throw("Failed to set tlsClientError: The provided value is not a function.", .{});
    }

    if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_tls_clienterror.deinit();
            srv.on_tls_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onTlsClientError(srv, HTTPSServer.onTlsClientErrorCallback);
        }
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (app := srv.app) {
            srv.on_tls_clienterror.deinit();
            srv.on_tls_clienterror = jsc.Strong.Optional.create(callback, globalThis);
            app.onTlsClientError(srv, DebugHTTPSServer.onTlsClientErrorCallback);
        }
    } else if (srv := server.as(HTTPServer)) {
        * = srv;
    } else if (srv := server.as(DebugHTTPServer)) {
        * = srv;
    } else {
        bun.debugAssert(false);
    }
    return JSValue.js_undefined;
}

pub fn Server__setOnConnection_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, callback: jsc.JSValue) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set connection: The 'this' value is not a Server.", .{});
    }

    if (!callback.isFunction()) {
        return globalThis.throw("Failed to set connection: The provided value is not a function.", .{});
    }

    if (srv := server.as(HTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (srv.app != null) {
            srv.on_connection.deinit();
            srv.on_connection = jsc.Strong.Optional.create(callback, globalThis);
        }
    } else if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (srv.app != null) {
            srv.on_connection.deinit();
            srv.on_connection = jsc.Strong.Optional.create(callback, globalThis);
        }
    } else if (srv := server.as(DebugHTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (srv.app != null) {
            srv.on_connection.deinit();
            srv.on_connection = jsc.Strong.Optional.create(callback, globalThis);
        }
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        if (srv.app != null) {
            srv.on_connection.deinit();
            srv.on_connection = jsc.Strong.Optional.create(callback, globalThis);
        }
    } else {
        bun.debugAssert(false);
    }
    return JSValue.js_undefined;
}

pub fn Server__setAppFlags_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, require_host_header: bool, use_strict_method_validation: bool, extra_flags: u32) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set requireHostHeader: The 'this' value is not a Server.", .{});
    }

    const lenient_headers = (extra_flags & 1) != 0;
    const lenient_transfer_encoding = (extra_flags & 2) != 0;
    const http_allow_half_open = (extra_flags & 4) != 0;

    if (srv := server.as(HTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setFlags(require_host_header, use_strict_method_validation, lenient_headers, lenient_transfer_encoding, http_allow_half_open);
    } else if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setFlags(require_host_header, use_strict_method_validation, lenient_headers, lenient_transfer_encoding, http_allow_half_open);
    } else if (srv := server.as(DebugHTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setFlags(require_host_header, use_strict_method_validation, lenient_headers, lenient_transfer_encoding, http_allow_half_open);
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setFlags(require_host_header, use_strict_method_validation, lenient_headers, lenient_transfer_encoding, http_allow_half_open);
    } else {
        return globalThis.throw("Failed to set timeout: The 'this' value is not a Server.", .{});
    }
    return JSValue.js_undefined;
}

pub fn Server__setMaxHTTPHeaderSize_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, max_header_size: u64) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set maxHeaderSize: The 'this' value is not a Server.", .{});
    }

    if (srv := server.as(HTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHTTPHeaderSize(max_header_size);
    } else if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHTTPHeaderSize(max_header_size);
    } else if (srv := server.as(DebugHTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHTTPHeaderSize(max_header_size);
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHTTPHeaderSize(max_header_size);
    } else {
        return globalThis.throw("Failed to set maxHeaderSize: The 'this' value is not a Server.", .{});
    }
    return JSValue.js_undefined;
}

pub fn Server__setMaxHeadersCount_(globalThis: *jsc.JSGlobalObject, server: jsc.JSValue, max_headers_count: u64) : bun.JSError!jsc.JSValue {
    if (!server.isObject()) {
        return globalThis.throw("Failed to set maxHeadersCount: The 'this' value is not a Server.", .{});
    }

    if (srv := server.as(HTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHeadersCount(max_headers_count);
    } else if (srv := server.as(HTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHeadersCount(max_headers_count);
    } else if (srv := server.as(DebugHTTPServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHeadersCount(max_headers_count);
    } else if (srv := server.as(DebugHTTPSServer)) {
        if (!srv.config.is_node_http) return JSValue.js_undefined;
        srv.setMaxHeadersCount(max_headers_count);
    } else {
        return globalThis.throw("Failed to set maxHeadersCount: The 'this' value is not a Server.", .{});
    }
    return JSValue.js_undefined;
}
comptime {
    * = Server__setIdleTimeout;
    * = NodeHTTPResponse.create;
    @export(&jsc.host_fn.wrap5(Server__setAppFlags_), .{ .name = "Server__setAppFlags" });
    @export(&jsc.host_fn.wrap3(Server__setOnClientError_), .{ .name = "Server__setOnClientError" });
    @export(&jsc.host_fn.wrap3(Server__setOnTlsClientError_), .{ .name = "Server__setOnTlsClientError" });
    @export(&jsc.host_fn.wrap3(Server__setOnConnection_), .{ .name = "Server__setOnConnection" });
    @export(&jsc.host_fn.wrap3(Server__setMaxHTTPHeaderSize_), .{ .name = "Server__setMaxHTTPHeaderSize" });
    @export(&jsc.host_fn.wrap3(Server__setMaxHeadersCount_), .{ .name = "Server__setMaxHeadersCount" });
}

extern fn NodeHTTPServer__onRequest_http(
    any_server: usize,
    globalThis: *jsc.JSGlobalObject,
    this: jsc.JSValue,
    callback: jsc.JSValue,
    methodString: jsc.JSValue,
    request: *uws.Request,
    response: *uws.NewApp(false).Response,
    upgrade_ctx: *uws.WebSocketUpgradeContext?,
    node_response_ptr: *((*NodeHTTPResponse)?),
): jsc.JSValue;

extern fn NodeHTTPServer__onRequest_https(
    any_server: usize,
    globalThis: *jsc.JSGlobalObject,
    this: jsc.JSValue,
    callback: jsc.JSValue,
    methodString: jsc.JSValue,
    request: *uws.Request,
    response: *uws.NewApp(true).Response,
    upgrade_ctx: *uws.WebSocketUpgradeContext?,
    node_response_ptr: *((*NodeHTTPResponse)?),
): jsc.JSValue;

extern fn Bun__createNodeHTTPServerSocketForClientError(_: bool, _: *!, _: *jsc.JSGlobalObject): jsc.JSValue;

@c extern fn Bun__ServerRouteList__callRoute(
    globalObject: *jsc.JSGlobalObject,
    index: u32,
    requestPtr: *Request,
    serverObject: jsc.JSValue,
    routeListObject: jsc.JSValue,
    requestObject: *jsc.JSValue,
    req: *uws.Request,
): jsc.JSValue;

@c extern fn Bun__ServerRouteList__callRouteH3(
    globalObject: *jsc.JSGlobalObject,
    index: u32,
    requestPtr: *Request,
    serverObject: jsc.JSValue,
    routeListObject: jsc.JSValue,
    requestObject: *jsc.JSValue,
    req: *!,
): jsc.JSValue;

@c extern fn Bun__ServerRouteList__create(
    globalObject: *jsc.JSGlobalObject,
    callbacks: [*]jsc.JSValue,
    paths: [*]ZigString,
    pathsLength: usize,
): jsc.JSValue;

fn throwSSLErrorIfNecessary(globalThis: *jsc.JSGlobalObject) : bool {
    const getErr = BoringSSL.ERR_get_error;
    const err_code = getErr();
    if (err_code != 0) {
        const clear_err = BoringSSL.ERR_clear_error;
        defer clear_err();
        if (globalThis.throwValue(jsc.API.Bun.Crypto.createCryptoError(globalThis, err_code)) == error.JSError) {}
        return true;
    }

    return false;
}

extern fn NodeHTTP_assignOnNodeJSCompat(_: bool, _: *!);
extern fn NodeHTTP_setUsingCustomExpectHandler(_: bool, _: *!, _: bool);


const URL = _URLMod.URL;
const Allocator = std.mem.Allocator;

const Fallback = Runtime.Fallback;
const Async = bun.Async;
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const Transpiler = bun.Transpiler;
const analytics = bun.analytics;
const assert = bun.assert;
const default_allocator = bun.default_allocator;
const js_printer = bun.js_printer;
const logger = bun.logger;
const strings = bun.strings;
const uws = bun.uws;
const BoringSSL = bun.BoringSSL.c;
const SocketAddress = bun.api.socket.SocketAddress;

const HTTP = bun.http;
const MimeType = HTTP.MimeType;

const jsc = bun.jsc;
const JSGlobalObject = bun.jsc.JSGlobalObject;
const JSPromise = bun.jsc.JSPromise;
const JSValue = bun.jsc.JSValue;
const Node = bun.jsc.Node;
const VM = bun.jsc.VM;
const VirtualMachine = jsc.VirtualMachine;
const ZigString = bun.jsc.ZigString;
const host_fn = jsc.host_fn;

const WebCore = bun.jsc.WebCore;
const Blob = jsc.WebCore.Blob;
const Fetch = WebCore.Fetch;
const Headers = WebCore.Headers;
const Request = WebCore.Request;
const Response = WebCore.Response;
