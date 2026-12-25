// Source: bun-v1.5.0 src/jsc/ProcessEnv.rs | Eco: bun-only

//! `process.env` sharing across worker threads (`SHARE_ENV`), with RAII `SharedEnvStore`.

pub type JSGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JSObject = *!?;
pub type RawSharedEnvStore = *!?;

@c pub struct SharedString {
    ptr: ([*]const u8)? = null,
    len: usize = 0,
}

@c pub struct EnvPair {
    key: SharedString = SharedString{},
    value: SharedString = SharedString{},
}

@c pub struct FfiEnvSlice {
    ptr: ([*]const EnvPair)? = null,
    len: usize = 0,
}

pub @c {
    fn Bun__SharedEnvStore__ensure(global: JSGlobalObject): RawSharedEnvStore;
    fn Bun__SharedEnvStore__deref(store: RawSharedEnvStore);
    fn Bun__SharedEnvStore__join(store: RawSharedEnvStore, heap: JsHeap);
    fn Bun__ProcessEnv__ifCreated(heap: JsHeap): JSObject;
    fn Bun__ProcessEnv__createFrom(global: JSGlobalObject, variables: FfiEnvSlice);
}

/// Owned handle to `Bun::SharedEnvStore`; deterministically dereferences in `~init()`.
pub struct SharedEnvStore {
    raw: RawSharedEnvStore = null,

    /// Ensures the current thread's `SharedEnvStore` exists; returns `null` if an exception was thrown.
    static fn ensure(global: JSGlobalObject): SharedEnvStore? {
        const ptr = unsafe { Bun__SharedEnvStore__ensure(global) };
        if (ptr == null) return null;
        return SharedEnvStore{ raw: ptr };
    }

    /// Joins `heap` to this shared environment store.
    fn join(heap: JsHeap) {
        if (_.raw != null) {
            unsafe { Bun__SharedEnvStore__join(_.raw, heap); }
        }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__SharedEnvStore__deref(_.raw); }
            _.raw = null;
        }
    }
}

/// Returns the `process.env` object on `heap` if it has already been materialized.
pub fn processEnvIfCreated(heap: JsHeap): JSObject {
    return unsafe { Bun__ProcessEnv__ifCreated(heap) };
}

/// Populates `process.env` on `global` from a slice of `(key, value)` pairs.
pub fn createProcessEnvFrom(global: JSGlobalObject, variables: []const EnvPair) {
    const slice = FfiEnvSlice{
        ptr: if (variables.len == 0) null else variables.ptr,
        len: variables.len,
    };
    unsafe { Bun__ProcessEnv__createFrom(global, slice); }
}
