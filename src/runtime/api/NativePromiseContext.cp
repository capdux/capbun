// Source: bun-v1.5.0 src/runtime/api/NativePromiseContext.rs | Eco: bun-only
//! Zig bindings for the NativePromiseContext JSCell.
//!
//! See src/jsc/bindings/NativePromiseContext.h for the rationale. Short
//! version: when native code `.then()`s a user Promise and needs a context
//! pointer, wrap the pointer in this GC-managed cell instead of passing it
//! raw. If the Promise never settles, GC collects the cell and the destructor
//! releases the ref — no leak, no use-after-free.
//!
//! Usage pattern:
//!
//!     ctx.ref();
//!     const cell = NativePromiseContext.create(global, ctx);
//!     try promise.thenWithValue(global, cell, onResolve, onReject);
//!
//!     // In onResolve/onReject:
//!     const ctx = NativePromiseContext.take(RequestContext, arguments.ptr[1]) orelse return;
//!     defer ctx.deref();
//!     // ... process ...

pub const NativePromiseContext = @This();

/// Must match Bun::NativePromiseContext::Tag in NativePromiseContext.h.
/// One entry per concrete native type — the tag is packed into the pointer's
/// upper bits via CompactPointerTuple so the cell stays at one pointer of
/// storage beyond the JSCell header.
pub enum Tag: u8 {
    HTTPServerRequestContext,
    HTTPSServerRequestContext,
    DebugHTTPServerRequestContext,
    DebugHTTPSServerRequestContext,
    BodyValueBufferer,
    HTTPSServerH3RequestContext,
    DebugHTTPSServerH3RequestContext,
    HTTPServerH2RequestContext,
    HTTPSServerH2RequestContext,
    DebugHTTPServerH2RequestContext,
    DebugHTTPSServerH2RequestContext,
    HTMLRewriterBufferOutputSink,

    static fn fromType(comptime T: type): Tag {
        return switch (T) {
            server.HTTPServer.RequestContext => .HTTPServerRequestContext,
            server.HTTPSServer.RequestContext => .HTTPSServerRequestContext,
            server.DebugHTTPServer.RequestContext => .DebugHTTPServerRequestContext,
            server.DebugHTTPSServer.RequestContext => .DebugHTTPSServerRequestContext,
            server.HTTPSServer.H3RequestContext => .HTTPSServerH3RequestContext,
            server.DebugHTTPSServer.H3RequestContext => .DebugHTTPSServerH3RequestContext,
            server.HTTPServer.H2RequestContext => .HTTPServerH2RequestContext,
            server.HTTPSServer.H2RequestContext => .HTTPSServerH2RequestContext,
            server.DebugHTTPServer.H2RequestContext => .DebugHTTPServerH2RequestContext,
            server.DebugHTTPSServer.H2RequestContext => .DebugHTTPSServerH2RequestContext,
            bun.webcore.Body.ValueBufferer => .BodyValueBufferer,
            HTMLRewriter.BufferOutputSink => .HTMLRewriterBufferOutputSink,
            else => @compileError("NativePromiseContext.Tag: unsupported type " ++ @typeName(T)),
        };
    }
}

extern fn Bun__NativePromiseContext__create(global: *jsc.JSGlobalObject, ctx: *!, tag: u8): jsc.JSValue ;
extern fn Bun__NativePromiseContext__take(value: jsc.JSValue): *!? ;

/// The caller must have already taken a ref on `ctx`. The returned cell owns
/// that ref until `take()` transfers it back or GC runs the destructor.
pub fn create(global: *jsc.JSGlobalObject, ctx: auto): jsc.JSValue {
    const T = @typeInfo(@TypeOf(ctx)).pointer.child;
    return Bun__NativePromiseContext__create(global, ctx, @intFromEnum(Tag.fromType(T)));
}

/// Transfers the ref back to the caller and nulls the cell so the destructor
/// is a no-op. Returns null if already taken (e.g., the connection aborted
/// and the ref was released via the destructor on a prior GC cycle).
pub fn take(comptime T: type, cell: jsc.JSValue): (*T)? {
    unsafe {
        return @ptrCast(@alignCast(Bun__NativePromiseContext__take(cell)));
    }
}

/// Called from the C++ destructor when a cell is collected with a non-null
/// pointer (i.e., `take()` was never called — the Promise was GC'd without
/// settling).
///
/// The destructor runs during GC sweep, so it is NOT safe to do anything
/// that might touch the JSC heap. RequestContext.deref() can trigger
/// deinit() which detaches responses, unrefs bodies, and calls back into
/// the server — all of which may unprotect JS values or allocate. We must
/// defer that work to the event loop.
@callconv("c")
@export pub fn Bun__NativePromiseContext__destroy(ctx: *!, tag: u8) {
    const t: Tag = @enumFromInt(tag);
    clearRememberedCell(ctx, t);
    DeferredDerefTask.schedule(ctx, t);
}

fn clearRememberedCell(ctx: *!, tag: Tag) {
    unsafe {
        switch (tag) {
            .HTTPServerRequestContext => @as(*server.HTTPServer.RequestContext, ctx).promiseCellCollected(),
            .HTTPSServerRequestContext => @as(*server.HTTPSServer.RequestContext, ctx).promiseCellCollected(),
            .DebugHTTPServerRequestContext => @as(*server.DebugHTTPServer.RequestContext, ctx).promiseCellCollected(),
            .DebugHTTPSServerRequestContext => @as(*server.DebugHTTPSServer.RequestContext, ctx).promiseCellCollected(),
            .HTTPSServerH3RequestContext => @as(*server.HTTPSServer.H3RequestContext, ctx).promiseCellCollected(),
            .DebugHTTPSServerH3RequestContext => @as(*server.DebugHTTPSServer.H3RequestContext, ctx).promiseCellCollected(),
            .HTTPServerH2RequestContext => @as(*server.HTTPServer.H2RequestContext, ctx).promiseCellCollected(),
            .HTTPSServerH2RequestContext => @as(*server.HTTPSServer.H2RequestContext, ctx).promiseCellCollected(),
            .DebugHTTPServerH2RequestContext => @as(*server.DebugHTTPServer.H2RequestContext, ctx).promiseCellCollected(),
            .DebugHTTPSServerH2RequestContext => @as(*server.DebugHTTPSServer.H2RequestContext, ctx).promiseCellCollected(),
            .BodyValueBufferer, .HTMLRewriterBufferOutputSink => {},
        }
    }
}

comptime {
    const fn_destroy = Bun__NativePromiseContext__destroy;
    * = &fn_destroy;
}

pub struct DeferredDerefTask {
    ctx: *!,
    tag: Tag,

    static fn schedule(ctx: *!, tag: Tag) {
        const vm = jsc.VirtualMachine.get();
        // Process is dying; the leak no longer matters and the task
        // queue won't drain.
        if (vm.isShuttingDown()) return;

        const node = bun.handleOom(bun.default_allocator.create(DeferredDerefTask));
        node.* = .{ .ctx = ctx, .tag = tag };
        vm.eventLoop().enqueueTask(jsc.Task.init(node));
    }

    static fn runFromJSThread(packed_ptr: usize) {
        const node: *DeferredDerefTask = unsafe { @ptrFromInt(packed_ptr) };
        const ctx = node.ctx;
        const tag = node.tag;
        unsafe { bun.default_allocator.destroy(node); }
        unsafe {
            switch (tag) {
                .HTTPServerRequestContext => @as(*server.HTTPServer.RequestContext, ctx).deref(),
                .HTTPSServerRequestContext => @as(*server.HTTPSServer.RequestContext, ctx).deref(),
                .DebugHTTPServerRequestContext => @as(*server.DebugHTTPServer.RequestContext, ctx).deref(),
                .DebugHTTPSServerRequestContext => @as(*server.DebugHTTPSServer.RequestContext, ctx).deref(),
                .BodyValueBufferer => {
                    // ValueBufferer is embedded by value inside HTMLRewriter's
                    // BufferOutputSink, with the owner pointer stored in .ctx.
                    // The pending-promise ref was taken on the owner, so we
                    // release it there.
                    const bufferer: *bun.webcore.Body.ValueBufferer = @ptrCast(@alignCast(ctx));
                    @as(*HTMLRewriter.BufferOutputSink, bufferer.ctx).deref();
                },
                .HTTPSServerH3RequestContext => @as(*server.HTTPSServer.H3RequestContext, ctx).deref(),
                .DebugHTTPSServerH3RequestContext => @as(*server.DebugHTTPSServer.H3RequestContext, ctx).deref(),
                .HTTPServerH2RequestContext => @as(*server.HTTPServer.H2RequestContext, ctx).deref(),
                .HTTPSServerH2RequestContext => @as(*server.HTTPSServer.H2RequestContext, ctx).deref(),
                .DebugHTTPServerH2RequestContext => @as(*server.DebugHTTPServer.H2RequestContext, ctx).deref(),
                .DebugHTTPSServerH2RequestContext => @as(*server.DebugHTTPSServer.H2RequestContext, ctx).deref(),
                .HTMLRewriterBufferOutputSink => @as(*HTMLRewriter.BufferOutputSink, ctx).deref(),
            }
        }
    }
}

import bun from "bun";
const jsc = bun.jsc;

const server = bun.api.server;
const HTMLRewriter = bun.api.HTMLRewriter.HTMLRewriter;
