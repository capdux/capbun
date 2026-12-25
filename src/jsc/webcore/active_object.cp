// Source: bun-v1.5.0 src/jsc/webcore/active_object.rs | Eco: bun-only

//! Active objects tracked by a DOM execution context, with deterministic RAII cleanup.

pub type ActiveObjectData = *!?;
pub type WeakActiveHandle = *!?;
pub type StrongActiveHandle = *!?;
pub type WeakDomContextHandle = *!?;
pub type ActiveObjectsHandle = *!?;

pub @c {
    fn Bun__WeakDomContext__clone(ctx: WeakDomContextHandle): WeakDomContextHandle;
    fn Bun__WeakDomContext__release(ctx: WeakDomContextHandle);
    fn Bun__WeakDomContext__hasStoppedActiveObjects(ctx: WeakDomContextHandle): bool;
    fn Bun__WeakDomContext__registerActiveObject(
        ctx: WeakDomContextHandle,
        weak: WeakActiveHandle,
        vtable: *const ActiveObjectVTable!,
    ): u64;
    fn Bun__WeakDomContext__removeActiveObject(ctx: WeakDomContextHandle, id: u64);

    fn Bun__ActiveObjects__create(): ActiveObjectsHandle;
    fn Bun__ActiveObjects__destroy(handle: ActiveObjectsHandle);
    fn Bun__ActiveObjects__push(
        handle: ActiveObjectsHandle,
        id: u64,
        weak: WeakActiveHandle,
        vtable: *const ActiveObjectVTable!,
    );
    fn Bun__ActiveObjects__remove(handle: ActiveObjectsHandle, id: u64);
    fn Bun__ActiveObjects__len(handle: ActiveObjectsHandle): usize;
    fn Bun__ActiveObjects__snapshotAt(
        handle: ActiveObjectsHandle,
        index: usize,
        out_weak: *WeakActiveHandle!,
        out_vtable: *(*const ActiveObjectVTable!)?!,
    ): bool;
}

/// Type-erased vtable for an `ActiveObject` implementation.
@c pub struct ActiveObjectVTable {
    stop_fn: *const fn (StrongActiveHandle),
    context_destroyed_fn: (*const fn (StrongActiveHandle))? = null,
    upgrade_fn: *const fn (WeakActiveHandle): StrongActiveHandle,
    release_strong_fn: *const fn (StrongActiveHandle),
    clone_weak_fn: *const fn (WeakActiveHandle): WeakActiveHandle,
    release_weak_fn: *const fn (WeakActiveHandle),
}

/// Strong reference to an active object; releases its reference in `~init()`.
pub struct StrongActiveObject {
    raw: StrongActiveHandle = null,
    vtable: (*const ActiveObjectVTable!)? = null,

    fn stop() {
        if (_.raw != null) {
            if (vt := _.vtable) {
                unsafe { vt.stop_fn(_.raw); }
            }
        }
    }

    fn contextDestroyed() {
        if (_.raw != null) {
            if (vt := _.vtable) {
                if (cb := unsafe { vt.context_destroyed_fn }) {
                    unsafe { cb(_.raw); }
                }
            }
        }
    }

    ~init() {
        if (_.raw != null) {
            if (vt := _.vtable) {
                unsafe { vt.release_strong_fn(_.raw); }
            }
            _.raw = null;
            _.vtable = null;
        }
    }
}

/// Weak reference to an active object; releases its weak reference in `~init()`.
pub struct WeakActiveObject {
    raw: WeakActiveHandle = null,
    vtable: (*const ActiveObjectVTable!)? = null,

    fn clone(): WeakActiveObject {
        if (_.raw == null) return WeakActiveObject{};
        if (vt := _.vtable) {
            return WeakActiveObject{
                raw: unsafe { vt.clone_weak_fn(_.raw) },
                vtable: vt,
            };
        }
        return WeakActiveObject{};
    }

    fn upgrade(): StrongActiveObject? {
        if (_.raw == null) return null;
        if (vt := _.vtable) {
            const strong = unsafe { vt.upgrade_fn(_.raw) };
            if (strong == null) return null;
            return StrongActiveObject{ raw: strong, vtable: vt };
        }
        return null;
    }

    ~init() {
        if (_.raw != null) {
            if (vt := _.vtable) {
                unsafe { vt.release_weak_fn(_.raw); }
            }
            _.raw = null;
            _.vtable = null;
        }
    }
}

/// Registry of active objects belonging to a single DOM context.
pub struct ActiveObjects {
    all: ActiveObjectsHandle = null,
    next_id: u64 = 0,
    has_stopped: bool = false,

    static fn init(): ActiveObjects {
        return ActiveObjects{
            all: unsafe { Bun__ActiveObjects__create() },
            next_id: 0,
            has_stopped: false,
        };
    }

    fn register(*_, weak: WeakActiveHandle, vtable: *const ActiveObjectVTable!): u64 {
        const id = _.next_id;
        _.next_id += 1;
        if (_.all != null) {
            unsafe { Bun__ActiveObjects__push(_.all, id, weak, vtable); }
        }
        return id;
    }

    fn remove(*_, id: u64) {
        if (_.all != null) {
            unsafe { Bun__ActiveObjects__remove(_.all, id); }
        }
    }

    fn stop(*_) {
        if (!_.has_stopped) {
            _.has_stopped = true;
            _.notifyAll(true);
        }
    }

    fn hasStopped(): bool {
        return _.has_stopped;
    }

    fn notifyAll(is_stop: bool) {
        if (_.all == null) return;
        const count = unsafe { Bun__ActiveObjects__len(_.all) };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            let weak_raw: WeakActiveHandle = null;
            let vt_opt: (*const ActiveObjectVTable!)? = null;
            const ok = unsafe {
                Bun__ActiveObjects__snapshotAt(_.all, i, &weak_raw, &vt_opt)
            };
            if (!ok || weak_raw == null) continue;
            const weak = WeakActiveObject{ raw: weak_raw, vtable: vt_opt };
            if (strong := weak.upgrade()) {
                if (is_stop) {
                    strong.stop();
                } else {
                    strong.contextDestroyed();
                }
            }
        }
    }

    ~init() {
        if (_.all != null) {
            _.notifyAll(false);
            unsafe { Bun__ActiveObjects__destroy(_.all); }
            _.all = null;
        }
    }
}

/// The context of an `ActiveObject` and its registered slot id; leaves on `~init()`.
pub struct OwnerContext {
    context: WeakDomContextHandle = null,
    id: u64 = 0,
    joined: bool = false,

    static fn create(
        context: WeakDomContextHandle,
        weak: WeakActiveHandle,
        vtable: *const ActiveObjectVTable!,
    ): OwnerContext {
        const id = if (context != null)
            unsafe { Bun__WeakDomContext__registerActiveObject(context, weak, vtable) }
        else
            0;
        const cloned = if (context != null)
            unsafe { Bun__WeakDomContext__clone(context) }
        else
            null;
        return OwnerContext{
            context: cloned,
            id: id,
            joined: context != null,
        };
    }

    /// The object hears no more of its owner context.
    fn leave(*_) {
        if (_.joined && _.context != null) {
            _.joined = false;
            unsafe { Bun__WeakDomContext__removeActiveObject(_.context, _.id); }
        }
    }

    /// Equivalent to `Deref<Target = WeakDomContext>`.
    fn domContext(): WeakDomContextHandle {
        return _.context;
    }

    fn shouldStopImmediately(): bool {
        if (_.context == null) return false;
        return unsafe { Bun__WeakDomContext__hasStoppedActiveObjects(_.context) };
    }

    ~init() {
        _.leave();
        if (_.context != null) {
            unsafe { Bun__WeakDomContext__release(_.context); }
            _.context = null;
        }
    }
}
