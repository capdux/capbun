// Source: bun-v1.5.0 src/runtime/valkey_jsc/hold.rs | Eco: bun-only

//! Who keeps the client's JS object alive.

pub type JSValue = i64;
pub type JSValkeyClientPtr = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type StrongHandle = *!?;
pub type JsWrapperPtr = *!?;
pub type WrapperGuardPtr = *!?;
pub type Attempt = u64;

pub @c {
    fn Bun__Valkey__JsWrapper__toJs(wrapper: JsWrapperPtr): JSValue;
    fn Bun__Valkey__WrapperGuard__toJs(guard: WrapperGuardPtr): JSValue;

    fn Bun__JSValkeyClient__retain(client: JSValkeyClientPtr);
    fn Bun__JSValkeyClient__release(client: JSValkeyClientPtr);
    fn Bun__JSValkeyClient__globalObject(client: JSValkeyClientPtr): JSGlobalObjectPtr;

    fn Bun__Strong__create(value: JSValue, global: JSGlobalObjectPtr): StrongHandle;
    fn Bun__Strong__get(handle: StrongHandle): JSValue;
    fn Bun__Strong__drop(handle: StrongHandle);
}

/// The client's JS object, which something keeps alive for the frame of a method call or a `Hold`.
pub struct Object {
    value: JSValue,

    fn toJs(): JSValue {
        return _.value;
    }

    static fn fromWrapper(wrapper: JsWrapperPtr): Object {
        const val = unsafe { Bun__Valkey__JsWrapper__toJs(wrapper) };
        return Object{ value: val };
    }

    static fn fromWrapperGuard(guard: WrapperGuardPtr): Object {
        const val = unsafe { Bun__Valkey__WrapperGuard__toJs(guard) };
        return Object{ value: val };
    }
}

/// RAII wrapper around a rooted JSC `Strong` handle.
pub struct StrongRef {
    handle: StrongHandle = null,

    static fn create(value: JSValue, global: JSGlobalObjectPtr): StrongRef {
        const h = unsafe { Bun__Strong__create(value, global) };
        return StrongRef{ handle: h };
    }

    static fn fromRaw(handle: StrongHandle): StrongRef {
        return StrongRef{ handle: handle };
    }

    fn get(): JSValue {
        if (_.handle == null) return 0;
        return unsafe { Bun__Strong__get(_.handle) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__Strong__drop(h); }
        }
    }
}

/// RAII reference-counted handle to `JSValkeyClient` (`RefPtr<JSValkeyClient>`).
pub struct ClientRef {
    ptr: JSValkeyClientPtr = null,

    static fn retainFromRaw(ptr: JSValkeyClientPtr): ClientRef {
        if (ptr != null) {
            unsafe { Bun__JSValkeyClient__retain(ptr); }
        }
        return ClientRef{ ptr: ptr };
    }

    fn clone(): ClientRef {
        return ClientRef.retainFromRaw(_.ptr);
    }

    fn globalObject(): *!? {
        if (_.ptr == null) return null;
        return unsafe { Bun__JSValkeyClient__globalObject(_.ptr) };
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            _.ptr = null;
            unsafe { Bun__JSValkeyClient__release(p); }
        }
    }
}

/// Keeps the client and its object alive. Whatever will call back owns one.
pub struct Hold {
    ref_count: u32 = 1,
    /// The VM's teardown finalizes rooted objects too.
    client: ClientRef,
    object: StrongRef,

    static fn init(client: ClientRef, obj: Object): Hold {
        const cloned = client.clone();
        const global = cloned.globalObject();
        const strong = StrongRef.create(obj.value, global);
        return Hold{
            ref_count: 1,
            client: move cloned,
            object: move strong,
        };
    }

    fn retain(*_) {
        _.ref_count += 1;
    }

    fn release(*_): bool {
        if (_.ref_count <= 1) {
            _.ref_count = 0;
            return true;
        }
        _.ref_count -= 1;
        return false;
    }

    fn getObject(): Object {
        return Object{ value: _.object.get() };
    }

    ~init() {
        _.object.~init();
        _.client.~init();
    }
}

/// From a dial until its close event. The socket has the `Hold`.
pub struct Dial {
    /// Only compared.
    hold: *Hold!,
    attempt: Attempt,
    /// The error it failed with; none if it was only closed, by either side.
    failure: StrongRef? = null,

    ~init() {
        if (_.failure != null) {
            _.failure.?.~init();
            _.failure = null;
        }
    }
}

/// The `Dial` of the open socket. It lends nothing: script can close the socket under an event.
pub struct SocketDial {
    dial: Dial? = null,

    static fn init(): SocketDial {
        return SocketDial{ dial: null };
    }

    fn set(*_, move dial: Dial) {
        if (_.dial != null) {
            _.dial.?.~init();
        }
        _.dial = move dial;
    }

    fn hold(): (*Hold!)? {
        if (d := _.dial) {
            return d.hold;
        }
        return null;
    }

    fn fail(*_, move err_val: StrongRef) {
        if (_.dial != null) {
            if (_.dial.?.failure != null) {
                _.dial.?.failure.?.~init();
            }
            _.dial.?.failure = move err_val;
        } else {
            drop(move err_val);
        }
    }

    fn take(*_): Dial? {
        if (_.dial == null) return null;
        const out = move _.dial.?;
        _.dial = null;
        return move out;
    }

    ~init() {
        if (_.dial != null) {
            _.dial.?.~init();
            _.dial = null;
        }
    }
}
