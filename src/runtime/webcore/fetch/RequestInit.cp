// Source: bun-v1.5.0 src/runtime/webcore/fetch/RequestInit.rs | Eco: bun-only

//! Where each member of `fetch(input, init)` and `new Request(input, init)` comes from, and how the members they share are read.

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type RequestPtr = *!?;
pub type AbortSignalPtr = *!?;
pub type FetchHeadersPtr = *!?;
pub type BuiltinName = u32;
pub type CommonString = u32;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const BUILTIN_NAME_SIGNAL: BuiltinName = 1;

pub err JsError {
    PendingException,
    TypeError,
    OutOfMemory,
}

pub @c {
    fn Bun__JSValue__getBoolean(value: JSValue, out: *bool!): bool;
    fn Bun__JSValue__isNumber(value: JSValue): bool;
    fn Bun__JSValue__toInt32(value: JSValue): i32;
    fn Bun__JSValue__isNull(value: JSValue): bool;
    fn Bun__JSValue__getCommonString(
        object: JSValue,
        global: JSGlobalObject,
        key: CommonString,
        out: *JSValue!,
    ): u8;
    fn Bun__JSValue__fastGet(
        object: JSValue,
        global: JSGlobalObject,
        name: BuiltinName,
        out: *JSValue!,
    ): u8;
    fn Bun__AbortSignal__refFromJS(value: JSValue): AbortSignalPtr;
    fn Bun__AbortSignal__deref(signal: AbortSignalPtr);
    fn Bun__FetchHeaders__castAsInit(global: JSGlobalObject, value: JSValue): FetchHeadersPtr;
    fn Bun__FetchHeaders__createFromJS(
        global: JSGlobalObject,
        value: JSValue,
        out: *FetchHeadersPtr!,
    ): u8;
    fn Bun__FetchHeaders__isEmpty(headers: FetchHeadersPtr): bool;
    fn Bun__FetchHeaders__cloneThis(headers: FetchHeadersPtr): FetchHeadersPtr;
    fn Bun__FetchHeaders__deref(headers: FetchHeadersPtr);
}

/// Owning reference to a `webcore::AbortSignal` with deterministic RAII release.
pub struct AbortSignalRef {
    ptr: AbortSignalPtr = null,

    static fn fromRaw(ptr: AbortSignalPtr): AbortSignalRef {
        return AbortSignalRef{ ptr: ptr };
    }

    fn raw(): AbortSignalPtr {
        return _.ptr;
    }

    fn take(*_): AbortSignalRef {
        const out = AbortSignalRef{ ptr: _.ptr };
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__AbortSignal__deref(p); }
        }
    }
}

/// Owning reference to a `webcore::FetchHeaders` list with deterministic RAII release.
pub struct HeadersRef {
    ptr: FetchHeadersPtr = null,

    static fn fromRaw(ptr: FetchHeadersPtr): HeadersRef {
        return HeadersRef{ ptr: ptr };
    }

    static fn castAsInit(global: JSGlobalObject, value: JSValue): HeadersRef? {
        const raw_ptr = unsafe { Bun__FetchHeaders__castAsInit(global, value) };
        if (raw_ptr == null) return null;
        return HeadersRef{ ptr: raw_ptr };
    }

    static fn createFromJs(global: JSGlobalObject, value: JSValue): (HeadersRef?)!JsError {
        let out_ptr: FetchHeadersPtr = null;
        const status = unsafe { Bun__FetchHeaders__createFromJS(global, value, &out_ptr) };
        if (status == 2) return error.PendingException;
        if (status == 0 || out_ptr == null) return null;
        return HeadersRef{ ptr: out_ptr };
    }

    fn isEmpty(): bool {
        if (p := _.ptr) {
            return unsafe { Bun__FetchHeaders__isEmpty(p) };
        }
        return true;
    }

    fn cloneThis(): HeadersRef {
        if (p := _.ptr) {
            const cloned = unsafe { Bun__FetchHeaders__cloneThis(p) };
            return HeadersRef{ ptr: cloned };
        }
        return HeadersRef{ ptr: null };
    }

    fn raw(): FetchHeadersPtr {
        return _.ptr;
    }

    fn take(*_): HeadersRef {
        const out = HeadersRef{ ptr: _.ptr };
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__FetchHeaders__deref(p); }
        }
    }
}

/// Input source for `fetch(input, init)` / `new Request(input, init)`.
pub union(enum) Input {
    /// A Request that nothing has tampered with. Its fields are read, not its getters.
    request: RequestPtr,
    /// Any other object. It's read like `init`.
    object: JSValue,
}

/// `init` wins over `input`.
pub struct InitSources {
    /// `init`, if it's an object.
    init_val: JSValue? = null,
    /// `input`, unless it's a URL.
    input: Input? = null,

    /// Reads one member via `ctx.fromJs(object)` / `ctx.fromRequest(request)`.
    fn member(comptime T: type, ctx: auto): (T?)!JsError {
        if (init_obj := _.init_val) {
            const from_init = ctx.fromJs(init_obj)?;
            if (val := from_init) {
                return val;
            }
        }
        if (inp := _.input) {
            switch (inp) {
                .request req => return ctx.fromRequest(req),
                .object obj => return ctx.fromJs(obj),
            }
        }
        return null;
    }

    /// `member` for a field that `Input.request` doesn't decide.
    fn objectMember(comptime T: type, ctx: auto): (T?)!JsError {
        if (init_obj := _.init_val) {
            const from_init = ctx.fromJs(init_obj)?;
            if (val := from_init) {
                return val;
            }
        }
        if (inp := _.input) {
            switch (inp) {
                .request => return null,
                .object obj => return ctx.fromJs(obj),
            }
        }
        return null;
    }

    /// Reads an option of Bun's, which a Request doesn't carry.
    fn option(comptime T: type, global: JSGlobalObject, key: CommonString, parser: auto): (T?)!JsError {
        if (init_obj := _.init_val) {
            let prop: JSValue = JSVALUE_UNDEFINED;
            const status = unsafe { Bun__JSValue__getCommonString(init_obj, global, key, &prop) };
            if (status == 2) return error.PendingException;
            if (status == 1) {
                const parsed = parser.parse(prop)?;
                if (val := parsed) return val;
            }
        }
        if (inp := _.input) {
            switch (inp) {
                .request => return null,
                .object obj => {
                    let prop: JSValue = JSVALUE_UNDEFINED;
                    const status = unsafe { Bun__JSValue__getCommonString(obj, global, key, &prop) };
                    if (status == 2) return error.PendingException;
                    if (status == 1) {
                        return parser.parse(prop);
                    }
                    return null;
                },
            }
        }
        return null;
    }
}

/// `true`, `false` or a number, which is how Bun's on/off options are written.
pub fn flag(value: JSValue): bool? {
    let boolean: bool = false;
    if (unsafe { Bun__JSValue__getBoolean(value, &boolean) }) {
        return boolean;
    }
    if (unsafe { Bun__JSValue__isNumber(value) }) {
        return unsafe { Bun__JSValue__toInt32(value) } != 0;
    }
    return null;
}

/// Decoded `signal` member: `detached` (`null`) or an owned `AbortSignalRef`.
pub union(enum) SignalMember {
    detached,
    signal: AbortSignalRef,

    ~init() {
        switch (*_) {
            .detached => {},
            .signal *sig => sig.~init(),
        }
    }
}

/// The `signal` member (WebIDL `AbortSignal?`): present unless undefined, and `null` detaches the input's signal.
pub fn signalMember(
    global: JSGlobalObject,
    object: JSValue,
    not_a_signal: JsError,
): (SignalMember?)!JsError {
    let value: JSValue = JSVALUE_UNDEFINED;
    const status = unsafe { Bun__JSValue__fastGet(object, global, BUILTIN_NAME_SIGNAL, &value) };
    if (status == 2) return error.PendingException;
    if (status == 0) return null;
    if (unsafe { Bun__JSValue__isNull(value) }) {
        return SignalMember.detached;
    }
    const sig_ptr = unsafe { Bun__AbortSignal__refFromJS(value) };
    if (sig_ptr == null) return not_a_signal;
    return SignalMember{ signal: AbortSignalRef.fromRaw(sig_ptr) };
}

/// A `headers` member that has fields.
pub union(enum) HeadersInit {
    /// The list of the caller's own `Headers`.
    shared: HeadersRef,
    /// Made from a record or a sequence of pairs.
    created: HeadersRef,

    /// Returns `null` if `value` has no fields.
    static fn fromJs(global: JSGlobalObject, value: JSValue): (HeadersInit?)!JsError {
        const cast_ptr = unsafe { Bun__FetchHeaders__castAsInit(global, value) };
        if (cast_ptr != null) {
            let existing = HeadersRef.fromRaw(cast_ptr);
            if (existing.isEmpty()) {
                return null;
            }
            return HeadersInit{ shared: existing.take() };
        }
        let out_ptr: FetchHeadersPtr = null;
        const status = unsafe { Bun__FetchHeaders__createFromJS(global, value, &out_ptr) };
        if (status == 2) return error.PendingException;
        if (status == 0 || out_ptr == null) return null;
        let created = HeadersRef.fromRaw(out_ptr);
        return HeadersInit{ created: created.take() };
    }

    /// A list of its own for a `RequestInit` or `ResponseInit` `headers` member. Returns `null` if it's empty.
    static fn copyFromJs(global: JSGlobalObject, value: JSValue): (HeadersRef?)!JsError {
        let init_opt = HeadersInit.fromJs(global, value)?;
        if (init_opt != null) {
            switch (init_opt.?) {
                .shared h => return h.cloneThis(),
                .created h => {
                    const raw_ptr = h.raw();
                    switch (*init_opt.?) {
                        .shared => {},
                        .created *mh => {
                            * = mh.take();
                        },
                    }
                    return HeadersRef.fromRaw(raw_ptr);
                },
            }
        }
        return null;
    }

    fn get(): FetchHeadersPtr {
        switch (_) {
            .shared h => return h.raw(),
            .created h => return h.raw(),
        }
    }

    ~init() {
        switch (*_) {
            .shared *h => h.~init(),
            .created *h => h.~init(),
        }
    }
}
