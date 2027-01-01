// Source: bun-v1.5.0 src/runtime/server/AnyRequestContext.rs | Eco: bun-only
//! A generic wrapper for the HTTP(s) Server `RequestContext`s.
import bun from "bun";
import RequestContextMod from "./RequestContext.zig";

const jsc = bun.jsc;
const uws = bun.uws;
const DebugHTTPSServer = bun.api.DebugHTTPSServer;
const DebugHTTPServer = bun.api.DebugHTTPServer;
const HTTPSServer = bun.api.HTTPSServer;
const HTTPServer = bun.api.HTTPServer;

pub const Pointer = bun.TaggedPointerUnion(.{
    HTTPServer.RequestContext,
    HTTPSServer.RequestContext,
    DebugHTTPServer.RequestContext,
    DebugHTTPSServer.RequestContext,
    HTTPSServer.H3RequestContext,
    DebugHTTPSServer.H3RequestContext,
    HTTPServer.H2RequestContext,
    HTTPSServer.H2RequestContext,
    DebugHTTPServer.H2RequestContext,
    DebugHTTPSServer.H2RequestContext,
});

pub const AdditionalOnAbortCallback = RequestContextMod.AdditionalOnAbortCallback;
type OptSocketAddress = uws.SocketAddress?;
type OptRequestPtr = (*uws.Request)?;
type OptDevServerPtr = (*bun.bake.DevServer)?;

fn cbSetAdditionalOnAbortCallback(comptime _: type, ctx: auto, c: AdditionalOnAbortCallback?) {
    bun.assert(ctx.additional_on_abort == null);
    ctx.additional_on_abort = c;
}
fn cbMemoryCost(comptime _: type, ctx: auto): usize { return ctx.memoryCost(); }
fn cbSetTimeout(comptime _: type, ctx: auto, s: c_uint): bool { return ctx.setTimeout(s); }
fn cbSetCookies(comptime _: type, ctx: auto, c: (*jsc.WebCore.CookieMap)?) { ctx.setCookies(c); }
fn cbEnableTimeoutEvents(comptime _: type, ctx: auto) { ctx.setTimeoutHandler(); }
fn cbGetRemoteSocketInfo(comptime _: type, ctx: auto): uws.SocketAddress? { return ctx.getRemoteSocketInfo(); }
fn cbDetachRequest(comptime _: type, ctx: auto) { ctx.req = null; }
fn cbSetRequest(comptime T: type, ctx: auto, r: *uws.Request) { if (comptime !T.is_h3) ctx.req = r; }
fn cbGetRequest(comptime T: type, ctx: auto): (*uws.Request)? { return if (comptime T.is_h3) null else ctx.req; }
fn cbOnAbort(comptime T: type, ctx: auto, r: uws.AnyResponse) {
    switch (r) {
        .TCP(p) => if (comptime @TypeOf(p) == *T.Resp) ctx.onAbort(p) else unreachable,
        .SSL(p) => if (comptime @TypeOf(p) == *T.Resp) ctx.onAbort(p) else unreachable,
        .H3(p) => if (comptime @TypeOf(p) == *T.Resp) ctx.onAbort(p) else unreachable,
        .H2(p) => if (comptime @TypeOf(p) == *T.Resp) ctx.onAbort(p) else unreachable,
    }
}
fn cbRef(comptime _: type, ctx: auto) { ctx.ref(); }
fn cbSetSignalAborted(comptime _: type, ctx: auto, r: bun.jsc.CommonAbortReason) { ctx.setSignalAborted(r); }
fn cbDevServer(comptime _: type, ctx: auto): (*bun.bake.DevServer)? { return ctx.devServer(); }
fn cbDeref(comptime _: type, ctx: auto) { ctx.deref(); }
fn cbDetachResponse(comptime _: type, ctx: auto) { if (@hasDecl(@TypeOf(ctx.*), "detachResponse")) ctx.detachResponse(); }
fn cbIsAbortedOrEnded(comptime _: type, ctx: auto): bool { return if (@hasDecl(@TypeOf(ctx.*), "isAbortedOrEnded")) ctx.isAbortedOrEnded() else false; }
fn cbEndWithInternalServerError(comptime _: type, ctx: auto) { if (@hasDecl(@TypeOf(ctx.*), "endWithInternalServerError")) ctx.endWithInternalServerError(); }
fn cbOnStartBuffering(comptime _: type, ctx: auto) { if (@hasDecl(@TypeOf(ctx.*), "onStartBuffering")) ctx.onStartBuffering(); }
fn cbOnFileStreamComplete(comptime _: type, ctx: auto) { if (@hasDecl(@TypeOf(ctx.*), "onFileStreamComplete")) ctx.onFileStreamComplete(); }
fn cbOnRequestBodyStreamDrained(comptime _: type, ctx: auto) { if (@hasDecl(@TypeOf(ctx.*), "onRequestBodyStreamDrained")) ctx.onRequestBodyStreamDrained(); }

pub struct AnyRequestContextRef {
    inner: AnyRequestContext,
    ~init() { _.inner.deref(); }
}

@root struct AnyRequestContext {
    tagged_pointer: Pointer,
    pub const Null: AnyRequestContext = AnyRequestContext{ tagged_pointer: Pointer.Null };

    static fn init(request_ctx: auto): AnyRequestContext {
        return AnyRequestContext{ tagged_pointer: Pointer.init(request_ctx) };
    }

    inline fn dispatch(comptime Ret: type, default: Ret, comptime cb: auto, args: auto): Ret {
        if (_.tagged_pointer.isNull()) return default;
        inline for (entry of Pointer.type_map) {
            if (_.tagged_pointer.repr.data == entry.value) {
                return @call(.auto, cb, .{ entry.ty, _.tagged_pointer.as(entry.ty) } ++ args);
            }
        }
        @panic("Unexpected AnyRequestContext tag");
    }

    fn setAdditionalOnAbortCallback(cb: AdditionalOnAbortCallback?) { _.dispatch(void, undefined, cbSetAdditionalOnAbortCallback, .{cb}); }
    fn memoryCost(): usize { return _.dispatch(usize, 0, cbMemoryCost, .{}); }
    fn get(comptime T: type): (*T)? { return _.tagged_pointer.get(T); }
    fn setTimeout(seconds: c_uint): bool { return _.dispatch(bool, false, cbSetTimeout, .{seconds}); }
    fn setCookies(cookie_map: (*jsc.WebCore.CookieMap)?) { _.dispatch(void, undefined, cbSetCookies, .{cookie_map}); }
    fn enableTimeoutEvents() { _.dispatch(void, undefined, cbEnableTimeoutEvents, .{}); }
    fn getRemoteSocketInfo(): uws.SocketAddress? { return _.dispatch(OptSocketAddress, null, cbGetRemoteSocketInfo, .{}); }
    fn detachRequest() { _.dispatch(void, undefined, cbDetachRequest, .{}); }
    fn setRequest(req: *uws.Request) { _.dispatch(void, undefined, cbSetRequest, .{req}); }
    fn getRequest(): (*uws.Request)? { return _.dispatch(OptRequestPtr, null, cbGetRequest, .{}); }
    fn onAbort(response: uws.AnyResponse) { _.dispatch(void, undefined, cbOnAbort, .{response}); }
    fn ref() { _.dispatch(void, undefined, cbRef, .{}); }
    fn setSignalAborted(reason: bun.jsc.CommonAbortReason) { _.dispatch(void, undefined, cbSetSignalAborted, .{reason}); }
    fn devServer(): (*bun.bake.DevServer)? { return _.dispatch(OptDevServerPtr, null, cbDevServer, .{}); }
    fn deref() { _.dispatch(void, undefined, cbDeref, .{}); }
    fn detachResponse() { _.dispatch(void, undefined, cbDetachResponse, .{}); }
    fn isAbortedOrEnded(): bool { return _.dispatch(bool, false, cbIsAbortedOrEnded, .{}); }
    fn endWithInternalServerError() { _.dispatch(void, undefined, cbEndWithInternalServerError, .{}); }
    fn onStartBuffering() { _.dispatch(void, undefined, cbOnStartBuffering, .{}); }
    fn onFileStreamComplete() { _.dispatch(void, undefined, cbOnFileStreamComplete, .{}); }
    fn onRequestBodyStreamDrained() { _.dispatch(void, undefined, cbOnRequestBodyStreamDrained, .{}); }
}
