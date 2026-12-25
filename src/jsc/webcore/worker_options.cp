// Source: bun-v1.5.0 src/jsc/webcore/worker_options.rs | Eco: bun-only

//! The second argument of `new Worker()`.

import * as transfer_list from "./transfer_list.cp";

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JSObject = *!?;
pub type JsError = *!?;
pub const NO_ERROR: JsError = null;
pub type MarkedObjectList = transfer_list.MarkedObjectList;

pub type RawSharedString = *!?;
pub type RawBunString = *!?;
pub type RawWTFStringImpl = *!?;
pub type RawKeysList = *!?;
pub type RawSharedStringVec = *!?;
pub type RawBunStringVec = *!?;
pub type RawEnvPairVec = *!?;

pub @c {
    fn WTF__StringImpl__tryCopyShared(str_impl: RawWTFStringImpl): RawSharedString;
    fn WTF__SharedString__deref(s: RawSharedString);
    fn Bun__String__deref(s: RawBunString);
    fn Bun__String__isEmpty(s: RawBunString): bool;

    fn JSC__JSValue__asString(value: JSValue): *!?;
    fn JSC__JSString__isEmpty(js_str: *!?): bool;
    fn JSC__JSString__resolve(heap: JsHeap, js_str: *!?, out_err: *JsError!): RawWTFStringImpl;
    fn JSC__JSValue__toBoolean(value: JSValue): bool;
    fn JSC__JSValue__isUndefinedOrNull(value: JSValue): bool;
    fn JSC__JSValue__isSymbol(value: JSValue): bool;
    fn JSC__JSValue__toBunString(cx: JsScope, value: JSValue, out_err: *JsError!): RawBunString;
    fn JSC__JSValue__toJSString(cx: JsScope, value: JSValue, out_err: *JsError!): *!?;
    fn JSC__JSValue__callStringConstructor(cx: JsScope, value: JSValue, out_err: *JsError!): *!?;
    fn JSC__JSValue__symbolFor(cx: JsScope, key_ptr: [*]const u8!, key_len: usize): JSValue;

    fn JSC__JsScope__validateArray(cx: JsScope, value: JSValue, name: cstr, out_err: *JsError!): bool;
    fn JSC__JsScope__throwInvalidArgType(cx: JsScope, arg_name: cstr, expected: cstr, value: JSValue): JsError;
    fn JSC__JsHeap__error(heap: JsHeap, msg_ptr: [*]const u8!, msg_len: usize): JsError;
    fn JSC__JsHeap__outOfMemoryError(heap: JsHeap): JsError;
    fn JSC__JsHeap__processEnvIfCreated(heap: JsHeap): JSObject;

    fn JSC__JSObject__keys(cx: JsScope, obj: JSObject, out_err: *JsError!): RawKeysList;
    fn JSC__KeysList__len(keys: RawKeysList): usize;
    fn JSC__KeysList__at(keys: RawKeysList, index: usize): RawWTFStringImpl;
    fn JSC__KeysList__destroy(keys: RawKeysList);
    fn JSC__JSObject__getByImpl(cx: JsScope, obj: JSObject, name: RawWTFStringImpl, out_err: *JsError!): JSValue;

    fn Bun__SharedStringVec__create(): RawSharedStringVec;
    fn Bun__SharedStringVec__push(vec: RawSharedStringVec, item: RawSharedString): bool;
    fn Bun__SharedStringVec__destroy(vec: RawSharedStringVec);

    fn Bun__BunStringVec__create(): RawBunStringVec;
    fn Bun__BunStringVec__push(vec: RawBunStringVec, item: RawBunString): bool;
    fn Bun__BunStringVec__destroy(vec: RawBunStringVec);

    fn Bun__EnvPairVec__create(): RawEnvPairVec;
    fn Bun__EnvPairVec__push(vec: RawEnvPairVec, key: RawSharedString, val: RawSharedString): bool;
    fn Bun__EnvPairVec__destroy(vec: RawEnvPairVec);
}

/// Owned `SharedString` handle with deterministic `~init()` release.
pub struct SharedString {
    raw: RawSharedString = null,

    static fn tryCopy(str_impl: RawWTFStringImpl): SharedString? {
        const ptr = unsafe { WTF__StringImpl__tryCopyShared(str_impl) };
        if (ptr == null) return null;
        return SharedString{ raw: ptr };
    }

    fn intoRaw(*_): RawSharedString {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { WTF__SharedString__deref(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `Vec<SharedString>` with deterministic `~init()` release.
pub struct SharedStringList {
    raw: RawSharedStringVec = null,

    static fn init(): SharedStringList {
        return SharedStringList{ raw: unsafe { Bun__SharedStringVec__create() } };
    }

    fn tryPush(*_, move item: SharedString): bool {
        let owned = move item;
        const raw_item = owned.intoRaw();
        if (_.raw == null) {
            unsafe { WTF__SharedString__deref(raw_item); }
            return false;
        }
        const ok = unsafe { Bun__SharedStringVec__push(_.raw, raw_item) };
        if (!ok) {
            unsafe { WTF__SharedString__deref(raw_item); }
        }
        return ok;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__SharedStringVec__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `Vec<BunString>` with deterministic `~init()` release.
pub struct BunStringList {
    raw: RawBunStringVec = null,

    static fn init(): BunStringList {
        return BunStringList{ raw: unsafe { Bun__BunStringVec__create() } };
    }

    fn tryPushRaw(*_, item: RawBunString): bool {
        if (_.raw == null) {
            unsafe { Bun__String__deref(item); }
            return false;
        }
        const ok = unsafe { Bun__BunStringVec__push(_.raw, item) };
        if (!ok) {
            unsafe { Bun__String__deref(item); }
        }
        return ok;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__BunStringVec__destroy(_.raw); }
            _.raw = null;
        }
    }
}

/// Owned `Vec<[SharedString; 2]>` with deterministic `~init()` release.
pub struct EnvPairList {
    raw: RawEnvPairVec = null,

    static fn init(): EnvPairList {
        return EnvPairList{ raw: unsafe { Bun__EnvPairVec__create() } };
    }

    fn tryPush(*_, move key: SharedString, move val: SharedString): bool {
        let owned_k = move key;
        let owned_v = move val;
        const rk = owned_k.intoRaw();
        const rv = owned_v.intoRaw();
        if (_.raw == null) {
            unsafe {
                WTF__SharedString__deref(rk);
                WTF__SharedString__deref(rv);
            }
            return false;
        }
        const ok = unsafe { Bun__EnvPairVec__push(_.raw, rk, rv) };
        if (!ok) {
            unsafe {
                WTF__SharedString__deref(rk);
                WTF__SharedString__deref(rv);
            }
        }
        return ok;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__EnvPairVec__destroy(_.raw); }
            _.raw = null;
        }
    }
}

struct KeysGuard {
    raw: RawKeysList = null,

    ~init() {
        if (_.raw != null) {
            unsafe { JSC__KeysList__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub enum RequestedEnvTag: u8 {
    OfParent = 0,
    Given = 1,
    Shared = 2,
}

pub struct RequestedEnv {
    tag: RequestedEnvTag = .OfParent,
    given: EnvPairList = EnvPairList{},

    static fn ofParent(): RequestedEnv {
        return RequestedEnv{ tag: .OfParent, given: EnvPairList{} };
    }

    static fn shared(): RequestedEnv {
        return RequestedEnv{ tag: .Shared, given: EnvPairList{} };
    }

    static fn fromGiven(move list: EnvPairList): RequestedEnv {
        return RequestedEnv{ tag: .Given, given: move list };
    }

    ~init() {
        _.given.~init();
        _.tag = .OfParent;
    }
}

pub struct WorkerOptions {
    name: SharedString = SharedString{},
    has_name: bool = false,
    mini: bool = false,
    eval_mode: bool = false,
    argv: SharedStringList = SharedStringList{},
    exec_argv: SharedStringList = SharedStringList{},
    has_exec_argv: bool = false,

    ~init() {
        _.name.~init();
        _.argv.~init();
        _.exec_argv.~init();
    }
}

pub struct Requested {
    options: WorkerOptions = WorkerOptions{},
    is_unrefed: bool = false,
    preloads: BunStringList = BunStringList{},
    worker_data: JSValue = 0,
    has_worker_data: bool = false,
    env: RequestedEnv = RequestedEnv{},
    err: JsError = null,

    static fn read(
        cx: JsScope,
        heap: JsHeap,
        object: JSObject,
        transfer_list: *MarkedObjectList,
    ): Requested {
        let req = Requested{
            options: WorkerOptions{},
            is_unrefed: false,
            preloads: BunStringList{},
            worker_data: 0,
            has_worker_data: false,
            env: RequestedEnv.ofParent(),
            err: null,
        };

        let out_err: JsError = null;
        let found: bool = false;

        // name
        const name_val = getNamedOpt(cx, object, "name", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (found) {
            const name_str = unsafe { JSC__JSValue__asString(name_val) };
            if (name_str != null && !unsafe { JSC__JSString__isEmpty(name_str) }) {
                const shared = shareValue(heap, name_str, &out_err);
                if (out_err != null) return Requested{ err: out_err };
                req.options.name = move shared;
                req.options.has_name = true;
            }
        }

        // smol -> mini
        const smol_val = getNamedOpt(cx, object, "smol", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        req.options.mini = found && unsafe { JSC__JSValue__toBoolean(smol_val) };

        // ref -> is_unrefed
        const ref_val = getNamedOpt(cx, object, "ref", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        req.is_unrefed = found && !unsafe { JSC__JSValue__toBoolean(ref_val) };

        // eval -> eval_mode
        const eval_val = getNamedOpt(cx, object, "eval", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        req.options.eval_mode = found && unsafe { JSC__JSValue__toBoolean(eval_val) };

        // preload
        const preload_val = getNamedOpt(cx, object, "preload", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (found) {
            let preloads = readPreloads(cx, heap, preload_val, &out_err);
            if (out_err != null) return Requested{ err: out_err };
            req.preloads = move preloads;
        }

        // workerData ?? data
        const wd_val = getNamedOpt(cx, object, "workerData", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (found) {
            req.worker_data = wd_val;
            req.has_worker_data = true;
        } else {
            const data_val = getNamedOpt(cx, object, "data", &found, &out_err);
            if (out_err != null) return Requested{ err: out_err };
            if (found) {
                req.worker_data = data_val;
                req.has_worker_data = true;
            }
        }

        // transferList
        const tl_val = getNamedOpt(cx, object, "transferList", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (found && !unsafe { JSC__JSValue__isUndefinedOrNull(tl_val) }) {
            const tl_err = transfer_list.readSequence(cx, heap, tl_val, transfer_list);
            if (tl_err != null) return Requested{ err: tl_err };
        }

        // shareEnv / env
        const share_env_val = getNamedOpt(cx, object, "shareEnv", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        let shares_env = found && unsafe { JSC__JSValue__toBoolean(share_env_val) };

        const env_val = getNamedOpt(cx, object, "env", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        const has_env = found && !unsafe { JSC__JSValue__isUndefinedOrNull(env_val) };
        if (has_env && unsafe { JSC__JSValue__isSymbol(env_val) }) {
            const sym_key = "nodejs.worker_threads.SHARE_ENV";
            const share_sym = unsafe { JSC__JSValue__symbolFor(cx, sym_key.ptr, sym_key.len) };
            if (env_val == share_sym) {
                shares_env = true;
            }
        }

        if (shares_env) {
            req.env = RequestedEnv.shared();
        } else {
            let env_obj: JSObject = null;
            if (has_env) {
                env_obj = unsafe { transfer_list.JSC__JSValue__downcastObject(env_val) };
                if (env_obj == null) {
                    const inv_err = unsafe {
                        JSC__JsScope__throwInvalidArgType(
                            cx,
                            "options.env",
                            "object or one of undefined, null, or worker_threads.SHARE_ENV",
                            env_val,
                        )
                    };
                    return Requested{ err: inv_err };
                }
            } else {
                env_obj = unsafe { JSC__JsHeap__processEnvIfCreated(heap) };
            }
            if (env_obj != null) {
                let pairs = readEnv(cx, heap, env_obj, &out_err);
                if (out_err != null) return Requested{ err: out_err };
                req.env = RequestedEnv.fromGiven(move pairs);
            }
        }

        // argv
        const argv_val = getNamedOpt(cx, object, "argv", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        let has_argv: bool = false;
        let argv_list = readArguments(cx, heap, found, argv_val, "options.argv", &has_argv, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (has_argv) {
            req.options.argv = move argv_list;
        }

        // execArgv
        const exec_argv_val = getNamedOpt(cx, object, "execArgv", &found, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        let has_exec: bool = false;
        let exec_list = readArguments(cx, heap, found, exec_argv_val, "options.execArgv", &has_exec, &out_err);
        if (out_err != null) return Requested{ err: out_err };
        if (has_exec) {
            req.options.exec_argv = move exec_list;
            req.options.has_exec_argv = true;
        }

        return move req;
    }

    ~init() {
        _.options.~init();
        _.preloads.~init();
        _.env.~init();
    }
}

fn getNamedOpt(cx: JsScope, obj: JSObject, key: string, out_found: *bool!, out_err: *JsError!): JSValue {
    return unsafe { transfer_list.JSC__JSObject__getNamedIfExists(cx, obj, key.ptr, key.len, out_found, out_err) };
}

fn share(heap: JsHeap, str_impl: RawWTFStringImpl, out_err: *JsError!): SharedString {
    if (copied := SharedString.tryCopy(str_impl)) {
        return move copied;
    }
    unsafe { out_err.* = JSC__JsHeap__outOfMemoryError(heap); }
    return SharedString{};
}

fn shareValue(heap: JsHeap, js_str: *!?, out_err: *JsError!): SharedString {
    const resolved = unsafe { JSC__JSString__resolve(heap, js_str, out_err) };
    if (unsafe { out_err.* } != null) return SharedString{};
    return share(heap, resolved, out_err);
}

struct PreloadCtx {
    heap: JsHeap,
    list: *BunStringList!,
}

fn addPreloadItem(cx: JsScope, heap: JsHeap, list: *BunStringList, item: JSValue): JsError {
    let out_err: JsError = null;
    const bun_str = unsafe { JSC__JSValue__toBunString(cx, item, &out_err) };
    if (out_err != null) return out_err;
    if (unsafe { Bun__String__isEmpty(bun_str) }) {
        unsafe { Bun__String__deref(bun_str); }
        return NO_ERROR;
    }
    if (!list.tryPushRaw(bun_str)) {
        return unsafe { JSC__JsHeap__outOfMemoryError(heap) };
    }
    return NO_ERROR;
}

fn preloadForEachTrampoline(raw_ctx: *!?, cx: JsScope, item: JSValue): JsError {
    const ctx: *PreloadCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    return addPreloadItem(cx, unsafe { ctx.heap }, unsafe { ctx.list }, item);
}

fn readPreloads(cx: JsScope, heap: JsHeap, value: JSValue, out_err: *JsError!): BunStringList {
    let preloads = BunStringList.init();
    if (unsafe { JSC__JSValue__asString(value) } != null) {
        const e = addPreloadItem(cx, heap, &preloads, value);
        if (e != null) unsafe { out_err.* = e; }
    } else if (unsafe { transfer_list.JSC__JSValue__downcastArray(value) } != null) {
        let pctx = PreloadCtx{ heap: heap, list: unsafe { &preloads } };
        * = unsafe {
            transfer_list.JSC__JSValue__tryForEach(
                cx,
                value,
                &pctx,
                &preloadForEachTrampoline,
                out_err,
            )
        };
    } else if (!unsafe { JSC__JSValue__isUndefinedOrNull(value) }) {
        const msg = "preload must be an array or string";
        unsafe { out_err.* = JSC__JsHeap__error(heap, msg.ptr, msg.len); }
    }
    return move preloads;
}

fn readEnv(cx: JsScope, heap: JsHeap, env_obj: JSObject, out_err: *JsError!): EnvPairList {
    let variables = EnvPairList.init();
    const raw_keys = unsafe { JSC__JSObject__keys(cx, env_obj, out_err) };
    if (unsafe { out_err.* } != null) return EnvPairList{};
    const keys_guard = KeysGuard{ raw: raw_keys };

    const count = unsafe { JSC__KeysList__len(keys_guard.raw) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const name_impl = unsafe { JSC__KeysList__at(keys_guard.raw, i) };
        const val = unsafe { JSC__JSObject__getByImpl(cx, env_obj, name_impl, out_err) };
        if (unsafe { out_err.* } != null) return EnvPairList{};
        const js_str = unsafe { JSC__JSValue__toJSString(cx, val, out_err) };
        if (unsafe { out_err.* } != null) return EnvPairList{};

        let k = share(heap, name_impl, out_err);
        if (unsafe { out_err.* } != null) return EnvPairList{};
        let v = shareValue(heap, js_str, out_err);
        if (unsafe { out_err.* } != null) return EnvPairList{};

        if (!variables.tryPush(move k, move v)) {
            unsafe { out_err.* = JSC__JsHeap__outOfMemoryError(heap); }
            return EnvPairList{};
        }
    }
    return move variables;
}

struct ArgCtx {
    heap: JsHeap,
    list: *SharedStringList!,
}

fn argForEachTrampoline(raw_ctx: *!?, cx: JsScope, item: JSValue): JsError {
    const ctx: *ArgCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    let out_err: JsError = null;
    const js_str = unsafe { JSC__JSValue__callStringConstructor(cx, item, &out_err) };
    if (out_err != null) return out_err;
    let shared = shareValue(unsafe { ctx.heap }, js_str, &out_err);
    if (out_err != null) return out_err;
    if (!unsafe { ctx.list.tryPush(move shared) }) {
        return unsafe { JSC__JsHeap__outOfMemoryError(ctx.heap) };
    }
    return NO_ERROR;
}

fn readArguments(
    cx: JsScope,
    heap: JsHeap,
    is_present: bool,
    value: JSValue,
    name: cstr,
    out_has_args: *bool!,
    out_err: *JsError!,
): SharedStringList {
    unsafe { out_has_args.* = false; }
    if (!is_present) return SharedStringList{};

    const is_obj = unsafe { transfer_list.JSC__JSValue__downcastObject(value) } != null;
    const is_given = is_obj || unsafe { JSC__JSValue__toBoolean(value) };
    if (!is_given) return SharedStringList{};

    if (!unsafe { JSC__JsScope__validateArray(cx, value, name, out_err) }) {
        return SharedStringList{};
    }

    let arguments = SharedStringList.init();
    let actx = ArgCtx{ heap: heap, list: unsafe { &arguments } };
    * = unsafe {
        transfer_list.JSC__JSValue__tryForEach(
            cx,
            value,
            &actx,
            &argForEachTrampoline,
            out_err,
        )
    };
    if (unsafe { out_err.* } != null) return SharedStringList{};
    unsafe { out_has_args.* = true; }
    return move arguments;
}
