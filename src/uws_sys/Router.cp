// Source: bun-v1.5.0 src/uws_sys/Router.rs | Eco: decouple

/// HTTP method subset mirrored from `bun_http_types::Method`.
pub enum HttpMethod: u8 {
    GET,
    POST,
    PUT,
    DELETE,
    PATCH,
    HEAD,
    OPTIONS,
    CONNECT,
    TRACE,
    Other,
}

/// Mirrors `uws_route_kind_t` in `_libusockets.h`.
pub enum RouteKind: u8 {
    Get = 0,
    Post = 1,
    Put = 2,
    Delete = 3,
    Patch = 4,
    Head = 5,
    Options = 6,
    Connect = 7,
    Trace = 8,
    Any = 9,

    static fn fromMethod(method: HttpMethod?): RouteKind? {
        if (m := method) {
            return switch (m) {
                .GET => .Get,
                .POST => .Post,
                .PUT => .Put,
                .DELETE => .Delete,
                .PATCH => .Patch,
                .OPTIONS => .Options,
                .HEAD => .Head,
                .CONNECT => .Connect,
                .TRACE => .Trace,
                .Other => null,
            };
        }
        return .Any;
    }
}

/// Type-erased route registration callback matching uWS `(user_data, req, res)`.
pub const RawRouteHandler = *const fn (user_data: *!?, req: *const void!, res: *void!) callconv(.c) void;

/// Route registration vtable for an app instance.
pub struct RouterVTable {
    add_route: *const fn (app: *!, kind: RouteKind, pattern: []const u8, user_data: *!?, handler: RawRouteHandler) void,
    clear_routes: *const fn (app: *!) void,
}

/// Scoped router handle bound to an `App` reference.
/// Safety contract (mirroring `Router.rs`):
/// 1. Registered `user_data` remains live for every handler invocation.
/// 2. No app is dropped while any callback (response/WebSocket) is active.
/// 3. No handler on the call stack returns with `set_yield(true)`.
pub struct Router {
    app: *!,
    vtable: *const RouterVTable!,

    static fn init(app: *!, vtable: *const RouterVTable!): Router {
        return Router{ app: app, vtable: vtable };
    }

    static fn forApp(app: *!, vtable: *const RouterVTable!): Router {
        return Router{ app: app, vtable: vtable };
    }

    /// Registers a raw handler for `method` (`null` matches any method) and `pattern`.
    fn routeRaw(
        method: HttpMethod?,
        pattern: []const u8,
        user_data: *!?,
        handler: RawRouteHandler,
    ): bool {
        const kind = RouteKind.fromMethod(method) ?? return false;
        unsafe { _.vtable.add_route(_.app, kind, pattern, user_data, handler); }
        return true;
    }

    /// Registers a borrowed pointer handler whose `data` lives as long as the router scope.
    fn routeBorrowed(
        comptime U: type,
        method: HttpMethod?,
        pattern: []const u8,
        data: *const U!,
        handler: RawRouteHandler,
    ): bool {
        const raw: *!? = unsafe { @ptrCast(@constCast(data)) };
        return _.routeRaw(method, pattern, raw, handler);
    }

    /// Clears all routes registered on this app.
    fn clear() {
        unsafe { _.vtable.clear_routes(_.app); }
    }
}

/// Runs `callback` with a scoped `Router` bound to `owner`.
pub fn withRouter(
    comptime R: type,
    owner: *!,
    vtable: *const RouterVTable!,
    callback: *const fn (*!, Router) R,
): R {
    return callback(owner, Router.init(owner, vtable));
}

/// Clears all routes registered on `app`.
pub fn clearRoutes(app: *!, vtable: *const RouterVTable!) {
    const router = Router.init(app, vtable);
    router.clear();
}
