// Source: bun-v1.5.0 src/runtime/server/PendingRequest.rs | Eco: bun-only

//! Counts in the server's `pending_requests`, so the server stays open until this drops.

pub type AnyServerPtr = *!?;
pub type NewServerPtr = *!?;

pub @c {
    fn Bun__AnyServer__onPendingRequest(server: AnyServerPtr);
    fn Bun__AnyServer__onRequestComplete(server: AnyServerPtr);
    fn Bun__NewServer__asAnyServer(server: NewServerPtr, ssl: bool): AnyServerPtr;
    fn Bun__BackRef__retain(ptr: NewServerPtr);
    fn Bun__BackRef__release(ptr: NewServerPtr);
}

/// Non-owning handle to a type-erased HTTP/HTTPS server (`AnyServer`).
pub struct AnyServer {
    ptr: AnyServerPtr = null,

    static fn fromRaw(ptr: AnyServerPtr): AnyServer {
        return AnyServer{ ptr: ptr };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn servedBy(): AnyServer? {
        if (_.ptr == null) return null;
        return AnyServer{ ptr: _.ptr };
    }

    fn onPendingRequest() {
        if (_.ptr != null) {
            unsafe { Bun__AnyServer__onPendingRequest(_.ptr); }
        }
    }

    fn onRequestComplete() {
        if (_.ptr != null) {
            unsafe { Bun__AnyServer__onRequestComplete(_.ptr); }
        }
    }
}

/// Reference-counted `BackRef<NewServer<SSL>>` handle with deterministic RAII release.
pub struct ServerBackRef {
    ptr: NewServerPtr = null,
    ssl: bool = false,

    static fn fromRaw(ptr: NewServerPtr, ssl: bool): ServerBackRef {
        return ServerBackRef{ ptr: ptr, ssl: ssl };
    }

    static fn retainFromRaw(ptr: NewServerPtr, ssl: bool): ServerBackRef {
        if (ptr != null) {
            unsafe { Bun__BackRef__retain(ptr); }
        }
        return ServerBackRef{ ptr: ptr, ssl: ssl };
    }

    fn asAnyServer(): AnyServer {
        if (_.ptr == null) {
            return AnyServer{ ptr: null };
        }
        const any_ptr = unsafe { Bun__NewServer__asAnyServer(_.ptr, _.ssl) };
        return AnyServer{ ptr: any_ptr };
    }

    fn servedBy(): AnyServer? {
        if (_.ptr == null) return null;
        const srv = _.asAnyServer();
        if (!srv.isPresent()) return null;
        return srv;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__BackRef__release(p); }
        }
    }
}

/// A handle that leads to the same server for as long as it lives (mirrors `trait Served`).
pub union(enum) ServedHandle {
    none: void,
    any_server: AnyServer,
    back_ref: ServerBackRef,

    fn servedBy(): AnyServer? {
        return switch (_) {
            .none => null,
            .any_server s => s.servedBy(),
            .back_ref b => b.servedBy(),
        };
    }

    ~init() {
        switch (*_) {
            .back_ref *b => {
                b.~init();
            },
            else => {},
        }
        _.* = ServedHandle{ none: undefined };
    }
}

/// RAII guard that increments `server.pending_requests` on creation
/// and decrements it via `onRequestComplete()` on deterministic destruction.
pub struct PendingRequest {
    served: ServedHandle = ServedHandle{ none: undefined },
    active: bool = false,

    /// Create a `PendingRequest` taking ownership of `served`.
    static fn init(move served: ServedHandle): PendingRequest {
        let active = false;
        if (srv := served.servedBy()) {
            srv.onPendingRequest();
            active = true;
        }
        return PendingRequest{
            served: move served,
            active: active,
        };
    }

    /// Convenience constructor for `PendingRequest<AnyServer>`.
    static fn fromAnyServer(srv: AnyServer): PendingRequest {
        return PendingRequest.init(ServedHandle{ any_server: srv });
    }

    /// Convenience constructor for `PendingRequest<BackRef<NewServer<SSL>>>`.
    static fn fromBackRef(move backref: ServerBackRef): PendingRequest {
        return PendingRequest.init(ServedHandle{ back_ref: move backref });
    }

    /// Access the server serving this request (analogous to `Deref` + `served_by()`).
    fn server(): AnyServer? {
        return _.served.servedBy();
    }

    fn isActive(): bool {
        return _.active;
    }

    ~init() {
        if (_.active) {
            _.active = false;
            if (srv := _.served.servedBy()) {
                srv.onRequestComplete();
            }
        }
        _.served.~init();
    }
}
