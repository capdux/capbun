// Source: bun-v1.5.0 src/http/RequestOwner.rs | Eco: decouple

pub struct RequestOwnerVTable {
    on_progress: *const fn (ctx: *!, result: *const void!) void,
    on_finish: *const fn (ctx: *!, request: *void!, result: *const void!) void,
    on_shutdown: *const fn (ctx: *!) void,
    on_drain: *const fn (ctx: *!) void,
    on_trace: *const fn (ctx: *!) void,
    drop: *const fn (ctx: *!) void,
}

fn noopProgress(_ctx: *!, _result: *const void!) {}
fn noopFinish(_ctx: *!, _request: *void!, _result: *const void!) {}
fn noopVoid(_ctx: *!) {}
pub const NOOP_OWNER_VTABLE = RequestOwnerVTable{
    on_progress: &noopProgress,
    on_finish: &noopFinish,
    on_shutdown: &noopVoid,
    on_drain: &noopVoid,
    on_trace: &noopVoid,
    drop: &noopVoid,
};

/// Exclusive owning handle to a `RequestOwner` (replaces Rust `Unique<dyn RequestOwner>`).
pub struct RequestOwnerHandle {
    ctx: *!? = null,
    vtable: *const RequestOwnerVTable! = &NOOP_OWNER_VTABLE,

    static fn noOwner(): RequestOwnerHandle { return RequestOwnerHandle{}; }
    fn onProgress(*_, result: *const void!) { if (p := _.ctx) { unsafe { _.vtable.on_progress(p, result); } } }
    fn onDrain(*_) { if (p := _.ctx) { unsafe { _.vtable.on_drain(p); } } }
    fn onTrace(*_) { if (p := _.ctx) { unsafe { _.vtable.on_trace(p); } } }

    fn onFinish(move _, request: *void!, result: *const void!) {
        if (ptr := _.ctx) { unsafe { _.vtable.on_finish(ptr, request, result); } }
    }
    fn onShutdown(move _) {
        if (ptr := _.ctx) { unsafe { _.vtable.on_shutdown(ptr); } }
    }
    fn take(*_): RequestOwnerHandle {
        const prev = RequestOwnerHandle{ ctx: _.ctx, vtable: _.vtable };
        _.ctx = null;
        _.vtable = &NOOP_OWNER_VTABLE;
        return move prev;
    }
    ~init() { if (p := _.ctx) { const vt = _.vtable; _.ctx = null; unsafe { vt.drop(p); } } }
}

pub struct ReadyRequest { async_http: *void! }
