// Source: bun-v1.5.0 src/runtime/test_runner/test_context_fixtures.rs | Eco: bun-only

//! Vitest's `test.extend()` fixtures. Each is set up by its own entry, before the first callback that destructures it.

pub type JSGlobalObjectHandle = *!?;
pub type JSValueHandle = u64;
pub type JsScopeHandle = *!?;
pub type BunTestHandle = *!?;
pub type ScopeChainHandle = *!?;
pub type TestContextHandle = *!?;
pub type TestFixturesHandle = *!?;
pub type ActiveFixtureHandle = *!?;
pub type ContextParamHandle = *!?;
pub type PropertyIterHandle = *!?;
pub type HostFnHandle = *!?;
pub type IndexVecHandle = *!?;
pub type ErrorListHandle = *!?;

pub const JS_UNDEFINED: JSValueHandle = 0;
pub const SCOPE_ID_ROOT: u32 = 0;

pub const BUILTIN_FIXTURES: [8][]const u8 = [
    "task",
    "expect",
    "signal",
    "skip",
    "annotate",
    "onTestFinished",
    "onTestFailed",
    "bench",
];

pub const OPTION_KEYS: [3][]const u8 = [
    "auto",
    "scope",
    "injected",
];

pub const TEXT_LEFT_OUT: []const u8 = "the function source is not available";

pub err FixtureError {
    JsException,
}

pub enum FixtureMethod: u8 {
    Extend = 0,
    Override = 1,

    fn signature(): []const u8 {
        return switch (_) {
            .Extend => "test.extend()",
            .Override => "test.override()",
        };
    }
}

/// Ordered by lifetime, so `rank() >` catches a fixture that depends on a shorter-lived one.
pub enum FixtureScope: u8 {
    Test = 0,
    File = 1,
    /// Torn down at the end of the file, same as `File`.
    Worker = 2,

    fn scopeName(): []const u8 {
        return switch (_) {
            .Test => "test",
            .File => "file",
            .Worker => "worker",
        };
    }

    fn rank(): u8 {
        return @intFromEnum(_);
    }
}

pub enum FixtureKind: u8 {
    Value = 0,
    /// `async (context, use) => { await use(value) }`
    Use = 1,
    /// `test.extend(name, async (context, { onCleanup }) => value)`
    Builder = 2,
}

pub enum FixtureState: u8 {
    NotStarted = 0,
    SettingUp = 1,
    Ready = 2,
    Failed = 3,
    TornDown = 4,
}

pub enum NextKind: u8 {
    Ready = 0,
    /// Run this function in its own entry, then call `next` again.
    SetUp = 1,
}

pub enum ContextParamKind: u8 {
    Absent = 0,
    Properties = 1,
    RestProperty = 2,
    OtherNamed = 3,
    OtherUnnamed = 4,
    TextLeftOut = 5,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct JsCallResult {
    ok: bool,
    value: JSValueHandle,
}

@c pub struct PropEntry {
    has_more: bool,
    ok: bool,
    name: RawOwnedBytes,
    value: JSValueHandle,
}

@c pub struct DefinitionMeta {
    found: bool,
    name: RawSlice,
    kind: u8,
    auto: bool,
    scope: u8,
    has_parent: bool,
    parent: usize,
    deps_len: usize,
}

pub struct NextStep {
    kind: NextKind,
    setup_fn: JSValueHandle,
}

pub @c {
    fn Bun__Fix__freeOwnedBytes(ptr: ([*]u8!)?, cap: usize);

    // JS value & global helpers
    fn Bun__Fix__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectHandle;
    fn Bun__Fix__jestFileGeneration(): u32;
    fn Bun__Fix__isInPreload(global: JSGlobalObjectHandle): bool;
    fn Bun__Fix__jsIsUndefined(val: JSValueHandle): bool;
    fn Bun__Fix__jsIsString(val: JSValueHandle): bool;
    fn Bun__Fix__jsIsObject(val: JSValueHandle): bool;
    fn Bun__Fix__jsIsArray(val: JSValueHandle): bool;
    fn Bun__Fix__jsIsCallable(val: JSValueHandle): bool;
    fn Bun__Fix__jsToBoolean(val: JSValueHandle): bool;
    fn Bun__Fix__jsToUtf8(global: JSGlobalObjectHandle, val: JSValueHandle, out: *RawOwnedBytes!): bool;
    fn Bun__Fix__jsCreateEmptyArray(global: JSGlobalObjectHandle, len: usize): JsCallResult;
    fn Bun__Fix__jsCreateEmptyObject(global: JSGlobalObjectHandle, cap: usize): JSValueHandle;
    fn Bun__Fix__jsArrayPush(global: JSGlobalObjectHandle, arr: JSValueHandle, item: JSValueHandle): bool;
    fn Bun__Fix__jsArrayGetLength(global: JSGlobalObjectHandle, arr: JSValueHandle, out_len: *u32!): bool;
    fn Bun__Fix__jsGetIndex(global: JSGlobalObjectHandle, obj: JSValueHandle, idx: u32): JsCallResult;
    fn Bun__Fix__jsPutIndex(global: JSGlobalObjectHandle, obj: JSValueHandle, idx: u32, val: JSValueHandle): bool;
    fn Bun__Fix__jsGetProp(global: JSGlobalObjectHandle, obj: JSValueHandle, key: RawSlice, out_found: *bool!): JsCallResult;
    fn Bun__Fix__jsPutProp(global: JSGlobalObjectHandle, obj: JSValueHandle, key: RawSlice, val: JSValueHandle);
    fn Bun__Fix__jsPutMayBeIndex(global: JSGlobalObjectHandle, obj: JSValueHandle, key: RawSlice, val: JSValueHandle): bool;
    fn Bun__Fix__jsCall(global: JSGlobalObjectHandle, callee: JSValueHandle, this_val: JSValueHandle, args_ptr: ([*]const JSValueHandle!)?, args_len: usize): JsCallResult;
    fn Bun__Fix__jsBoundHostFn(global: JSGlobalObjectHandle, this_val: JSValueHandle, name: RawSlice, fn_id: u8): JsCallResult;
    fn Bun__Fix__jsPromiseCreate(global: JSGlobalObjectHandle): JSValueHandle;
    fn Bun__Fix__jsPromiseSettle(global: JSGlobalObjectHandle, promise: JSValueHandle, is_ok: bool, val: JSValueHandle): bool;
    fn Bun__Fix__jsTakeException(global: JSGlobalObjectHandle): JSValueHandle;

    // Error throwing
    fn Bun__Fix__throwMessage(global: JSGlobalObjectHandle, msg: RawSlice);
    fn Bun__Fix__throwTypeError(global: JSGlobalObjectHandle, msg: RawSlice);
    fn Bun__Fix__throwValue(global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__throwInvalidArgTypeOneOf(global: JSGlobalObjectHandle, arg: RawSlice, expected: RawSlice, actual: JSValueHandle);
    fn Bun__Fix__throwInvalidArgType(global: JSGlobalObjectHandle, arg: RawSlice, expected: RawSlice, actual: JSValueHandle);
    fn Bun__Fix__createErrorInstance(global: JSGlobalObjectHandle, msg: RawSlice): JSValueHandle;
    fn Bun__Fix__createAggregateError(global: JSGlobalObjectHandle, arr: JSValueHandle, msg: RawSlice): JsCallResult;

    // Property iterator
    fn Bun__Fix__propIterInit(global: JSGlobalObjectHandle, obj: JSValueHandle): PropertyIterHandle;
    fn Bun__Fix__propIterNext(it: PropertyIterHandle): PropEntry;
    fn Bun__Fix__propIterDestroy(it: PropertyIterHandle);

    // ContextParameter
    fn Bun__Fix__contextParamOf(fn_val: JSValueHandle, param_idx: u32): ContextParamHandle;
    fn Bun__Fix__contextParamKind(p: ContextParamHandle): u8;
    fn Bun__Fix__contextParamOtherText(p: ContextParamHandle): RawSlice;
    fn Bun__Fix__contextParamPropLen(p: ContextParamHandle): usize;
    fn Bun__Fix__contextParamPropAt(p: ContextParamHandle, idx: usize): RawSlice;
    fn Bun__Fix__contextParamDestroy(p: ContextParamHandle);

    // TestFixtures native storage & cached JS slots
    fn Bun__Fix__fromJs(val: JSValueHandle): TestFixturesHandle;
    fn Bun__Fix__generation(h: TestFixturesHandle): u32;
    fn Bun__Fix__setGeneration(h: TestFixturesHandle, gen: u32): u32;
    fn Bun__Fix__lasting(h: TestFixturesHandle): usize;
    fn Bun__Fix__setLasting(h: TestFixturesHandle, n: usize);
    fn Bun__Fix__defLen(h: TestFixturesHandle): usize;
    fn Bun__Fix__defMeta(h: TestFixturesHandle, idx: usize): DefinitionMeta;
    fn Bun__Fix__defDepAt(h: TestFixturesHandle, def_idx: usize, dep_idx: usize): RawSlice;
    fn Bun__Fix__defTruncate(h: TestFixturesHandle, n: usize);
    fn Bun__Fix__clearOverridesAndScoped(h: TestFixturesHandle);
    fn Bun__Fix__valuesGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__valuesSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__scopedGetCached(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__scopedSetCached(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__scopedLen(h: TestFixturesHandle): usize;
    fn Bun__Fix__scopedAt(h: TestFixturesHandle, pos: usize): usize;
    fn Bun__Fix__scopedPush(h: TestFixturesHandle, def_idx: usize);

    // Builder / Working copy for define()
    fn Bun__Fix__cloneForDefine(
        parent: TestFixturesHandle,
        collecting: BunTestHandle,
        is_override: bool,
        active_scope: u32,
        has_active_scope: bool,
    ): TestFixturesHandle;
    fn Bun__Fix__builderAddDef(
        builder: TestFixturesHandle,
        name: RawSlice,
        kind: u8,
        auto: bool,
        scope: u8,
        has_parent: bool,
        parent_idx: usize,
        param: ContextParamHandle,
    ): usize;
    fn Bun__Fix__builderRegLen(builder: TestFixturesHandle): usize;
    fn Bun__Fix__builderRegAt(builder: TestFixturesHandle, pos: usize): usize;
    fn Bun__Fix__builderFindReg(builder: TestFixturesHandle, name: RawSlice, out_idx: *usize!): bool;
    fn Bun__Fix__builderCommitOverride(
        parent: TestFixturesHandle,
        builder: TestFixturesHandle,
        global: JSGlobalObjectHandle,
        parent_val: JSValueHandle,
        values: JSValueHandle,
        has_scope: bool,
        scope_id: u32,
    );
    fn Bun__Fix__builderIntoJs(
        builder: TestFixturesHandle,
        global: JSGlobalObjectHandle,
        values: JSValueHandle,
        generation: u32,
    ): JSValueHandle;
    fn Bun__Fix__builderDestroy(builder: TestFixturesHandle);

    // Registrations & ordering
    fn Bun__Fix__regsInScope(h: TestFixturesHandle, scopes: ScopeChainHandle): IndexVecHandle;
    fn Bun__Fix__indexVecLen(v: IndexVecHandle): usize;
    fn Bun__Fix__indexVecAt(v: IndexVecHandle, idx: usize): usize;
    fn Bun__Fix__indexVecPush(v: IndexVecHandle, val: usize);
    fn Bun__Fix__indexVecContains(v: IndexVecHandle, val: usize): bool;
    fn Bun__Fix__indexVecCreate(): IndexVecHandle;
    fn Bun__Fix__indexVecDestroy(v: IndexVecHandle);

    // ErrorList helper
    fn Bun__Fix__errListCreate(): ErrorListHandle;
    fn Bun__Fix__errListPush(list: ErrorListHandle, msg: RawSlice);
    fn Bun__Fix__errListLen(list: ErrorListHandle): usize;
    fn Bun__Fix__errListAt(list: ErrorListHandle, idx: usize): RawSlice;
    fn Bun__Fix__errListDestroy(list: ErrorListHandle);

    // TestContext & BunTest
    fn Bun__Fix__bunTestActiveScope(bt: BunTestHandle): u32;
    fn Bun__Fix__testContextFromJs(val: JSValueHandle): TestContextHandle;
    fn Bun__Fix__testContextHasFixture(tc: TestContextHandle, def_idx: usize): bool;
    fn Bun__Fix__testContextAddFixture(tc: TestContextHandle, def_idx: usize);
    fn Bun__Fix__testContextRemoveFixture(tc: TestContextHandle, def_idx: usize);
    fn Bun__Fix__testContextDeferFixture(tc: TestContextHandle, ctx_val: JSValueHandle, tear_down: JSValueHandle, timeout: u32): bool;
    fn Bun__Fix__deferToActiveFileEnd(tear_down: JSValueHandle, timeout: u32): bool;

    // ActiveFixture native & cached JS slots
    fn Bun__Fix__activeCreate(
        global: JSGlobalObjectHandle,
        fixtures: JSValueHandle,
        context: JSValueHandle,
        definition: usize,
        timeout: u32,
        generation: u32,
    ): JSValueHandle;
    fn Bun__Fix__activeFromJs(val: JSValueHandle): ActiveFixtureHandle;
    fn Bun__Fix__activeDefinition(af: ActiveFixtureHandle): usize;
    fn Bun__Fix__activeTimeout(af: ActiveFixtureHandle): u32;
    fn Bun__Fix__activeGeneration(af: ActiveFixtureHandle): u32;
    fn Bun__Fix__activeState(af: ActiveFixtureHandle): u8;
    fn Bun__Fix__activeSetState(af: ActiveFixtureHandle, state: u8): u8;
    fn Bun__Fix__activeFixturesGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeContextGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeValueGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeValueSet(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__activeReadyGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeReadySet(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__activeReleaseGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeReleaseSet(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__activeReturnedGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeReturnedSet(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
    fn Bun__Fix__activeCleanupGet(this_val: JSValueHandle): JSValueHandle;
    fn Bun__Fix__activeCleanupSet(this_val: JSValueHandle, global: JSGlobalObjectHandle, val: JSValueHandle);
}

// Host function IDs for Bun__Fix__jsBoundHostFn
const HOST_FN_SET_UP: u8 = 0;
const HOST_FN_TEAR_DOWN: u8 = 1;
const HOST_FN_ON_CLEANUP: u8 = 2;
const HOST_FN_USE_FIXTURE: u8 = 3;
const HOST_FN_ON_FULFILLED: u8 = 4;
const HOST_FN_ON_REJECTED: u8 = 5;

fn toRawSlice(s: []const u8): RawSlice {
    if (s.len == 0) {
        return RawSlice{ ptr: null, len: 0 };
    }
    return RawSlice{ ptr: s.ptr, len: s.len };
}

fn fromRawSlice(r: RawSlice): []const u8 {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] };
    }
    return "";
}

fn isBuiltinFixture(name: []const u8): bool {
    for (b of BUILTIN_FIXTURES) {
        if (std.mem.eql(u8, b, name)) return true;
    }
    return false;
}

fn scopeFromU8(v: u8): FixtureScope {
    return switch (v) {
        1 => .File,
        2 => .Worker,
        else => .Test,
    };
}

fn kindFromU8(v: u8): FixtureKind {
    return switch (v) {
        1 => .Use,
        2 => .Builder,
        else => .Value,
    };
}

fn stateFromU8(v: u8): FixtureState {
    return switch (v) {
        1 => .SettingUp,
        2 => .Ready,
        3 => .Failed,
        4 => .TornDown,
        else => .NotStarted,
    };
}

struct OwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,

    static fn fromRaw(raw: RawOwnedBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.cap };
    }

    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__Fix__freeOwnedBytes(_.ptr, _.cap);
            }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

struct IndexVecGuard {
    handle: IndexVecHandle,

    static fn create(): IndexVecGuard {
        return IndexVecGuard{ handle: unsafe { Bun__Fix__indexVecCreate() } };
    }

    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Fix__indexVecLen(_.handle) };
    }

    fn at(idx: usize): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Fix__indexVecAt(_.handle, idx) };
    }

    fn push(*_, val: usize) {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__indexVecPush(_.handle, val);
            }
        }
    }

    fn contains(val: usize): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__Fix__indexVecContains(_.handle, val) };
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__indexVecDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct ErrorListGuard {
    handle: ErrorListHandle,

    static fn create(): ErrorListGuard {
        return ErrorListGuard{ handle: unsafe { Bun__Fix__errListCreate() } };
    }

    fn push(*_, msg: []const u8) {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__errListPush(_.handle, toRawSlice(msg));
            }
        }
    }

    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Fix__errListLen(_.handle) };
    }

    fn at(idx: usize): []const u8 {
        if (_.handle == null) return "";
        return fromRawSlice(unsafe { Bun__Fix__errListAt(_.handle, idx) });
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__errListDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct PropIterGuard {
    handle: PropertyIterHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__propIterDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct ContextParamGuard {
    handle: ContextParamHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__contextParamDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct BuilderGuard {
    handle: TestFixturesHandle,

    fn release(*_): TestFixturesHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Fix__builderDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

fn boundHost(global: JSGlobalObjectHandle, this_val: JSValueHandle, name: []const u8, fn_id: u8): JSValueHandle! {
    const res = unsafe { Bun__Fix__jsBoundHostFn(global, this_val, toRawSlice(name), fn_id) };
    if (!res.ok) return error.JsException;
    return res.value;
}

fn settlePromise(global: JSGlobalObjectHandle, promise: JSValueHandle, is_ok: bool, val: JSValueHandle)! {
    if (promise == JS_UNDEFINED) return;
    if (!unsafe { Bun__Fix__jsPromiseSettle(global, promise, is_ok, val) }) {
        return error.JsException;
    }
}

fn throwFmtError(global: JSGlobalObjectHandle, msg: []const u8)! {
    unsafe {
        Bun__Fix__throwMessage(global, toRawSlice(msg));
    }
    return error.JsException;
}

fn valueOf(this_val: JSValueHandle, global: JSGlobalObjectHandle, definition: usize): JSValueHandle! {
    const values = unsafe { Bun__Fix__valuesGetCached(this_val) };
    if (values == JS_UNDEFINED) return JS_UNDEFINED;
    const res = unsafe { Bun__Fix__jsGetIndex(global, values, u32(definition)) };
    if (!res.ok) return error.JsException;
    return res.value;
}

fn enterFile(handle: TestFixturesHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle)! {
    const gen = unsafe { Bun__Fix__jestFileGeneration() };
    const prev = unsafe { Bun__Fix__setGeneration(handle, gen) };
    if (prev == gen) return;

    unsafe {
        Bun__Fix__clearOverridesAndScoped(handle);
        Bun__Fix__scopedSetCached(this_val, global, JS_UNDEFINED);
    }
    const lasting = unsafe { Bun__Fix__lasting(handle) };
    const cur_len = unsafe { Bun__Fix__defLen(handle) };
    if (cur_len > lasting) {
        unsafe {
            Bun__Fix__defTruncate(handle, lasting);
        }
        const arr_res = unsafe { Bun__Fix__jsCreateEmptyArray(global, lasting) };
        if (!arr_res.ok) return error.JsException;
        let idx: usize = 0;
        while (idx < lasting) : (idx += 1) {
            const v = valueOf(this_val, global, idx)?;
            if (!unsafe { Bun__Fix__jsPutIndex(global, arr_res.value, u32(idx), v) }) {
                return error.JsException;
            }
        }
        unsafe {
            Bun__Fix__valuesSetCached(this_val, global, arr_res.value);
        }
    }
}

pub fn hasScopeBeyondTest(value: JSValueHandle): bool {
    const h = unsafe { Bun__Fix__fromJs(value) };
    if (h == null) return false;
    const n = unsafe { Bun__Fix__defLen(h) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const meta = unsafe { Bun__Fix__defMeta(h, i) };
        if (meta.found && scopeFromU8(meta.scope) != .Test) {
            return true;
        }
    }
    return false;
}

fn isOptions(global: JSGlobalObjectHandle, value: JSValueHandle): bool! {
    if (!unsafe { Bun__Fix__jsIsObject(value) } || unsafe { Bun__Fix__jsIsArray(value) } || unsafe { Bun__Fix__jsIsCallable(value) }) {
        return false;
    }
    for (opt of OPTION_KEYS) {
        let found = false;
        const res = unsafe { Bun__Fix__jsGetProp(global, value, toRawSlice(opt), &found) };
        if (!res.ok) return error.JsException;
        if (found) return true;
    }
    return false;
}

fn addFixtureEntry(
    global: JSGlobalObjectHandle,
    builder: TestFixturesHandle,
    values: JSValueHandle,
    errors: *ErrorListGuard,
    signature: []const u8,
    is_top_level: bool,
    name: []const u8,
    val: JSValueHandle,
    options: JSValueHandle,
    function_kind: FixtureKind,
)! {
    let replaced_idx: usize = 0;
    const has_replaced = unsafe { Bun__Fix__builderFindReg(builder, toRawSlice(name), &replaced_idx) };

    let auto_flag = false;
    let scope: FixtureScope = .Test;
    if (has_replaced) {
        const old_meta = unsafe { Bun__Fix__defMeta(builder, replaced_idx) };
        auto_flag = old_meta.auto;
        scope = scopeFromU8(old_meta.scope);
    }

    let msg_buf: [512]u8 = undefined;
    if (unsafe { Bun__Fix__jsIsObject(options) }) {
        let has_auto = false;
        const auto_res = unsafe { Bun__Fix__jsGetProp(global, options, toRawSlice("auto"), &has_auto) };
        if (!auto_res.ok) return error.JsException;
        const given_auto = has_auto && unsafe { Bun__Fix__jsToBoolean(auto_res.value) };

        let has_scope = false;
        const scope_res = unsafe { Bun__Fix__jsGetProp(global, options, toRawSlice("scope"), &has_scope) };
        if (!scope_res.ok) return error.JsException;

        let given_scope: FixtureScope = .Test;
        if (has_scope) {
            let raw_scope = RawOwnedBytes{ ptr: null, len: 0, cap: 0 };
            if (!unsafe { Bun__Fix__jsToUtf8(global, scope_res.value, &raw_scope) }) {
                return error.JsException;
            }
            const scope_owned = OwnedBytes.fromRaw(raw_scope);
            const scope_str = scope_owned.asSlice();
            if (std.mem.eql(u8, scope_str, "test")) {
                given_scope = .Test;
            } else if (std.mem.eql(u8, scope_str, "file")) {
                given_scope = .File;
            } else if (std.mem.eql(u8, scope_str, "worker")) {
                given_scope = .Worker;
            } else {
                const msg = std.fmt.bufPrint(
                    msg_buf[0..],
                    "{s}: fixture \"{s}\" has the unknown scope \"{s}\". Expected \"test\", \"file\" or \"worker\"",
                    .{ signature, name, scope_str },
                ) catch "unknown fixture scope";
                errors.push(msg);
                given_scope = .Test;
            }
        }
        if (has_replaced && given_scope != scope) {
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: fixture \"{s}\" is already defined with the scope \"{s}\"",
                .{ signature, name, scope.scopeName() },
            ) catch "fixture scope mismatch";
            errors.push(msg);
        }
        if (has_replaced && given_auto != auto_flag) {
            const auto_str: []const u8 = if (auto_flag) "true" else "false";
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: fixture \"{s}\" is already defined with {{ auto: {s} }}",
                .{ signature, name, auto_str },
            ) catch "fixture auto mismatch";
            errors.push(msg);
        }
        auto_flag = given_auto;
        scope = given_scope;
    }

    if (!is_top_level && scope != .Test) {
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}: the {s}-scoped fixture \"{s}\" cannot be defined inside describe(). Define it at the top level of the file",
            .{ signature, scope.scopeName(), name },
        ) catch "scoped fixture inside describe()";
        errors.push(msg);
    }

    const is_callable = unsafe { Bun__Fix__jsIsCallable(val) };
    let param = ContextParamGuard{ handle: null };
    if (is_callable) {
        param.handle = unsafe { Bun__Fix__contextParamOf(val, 0) };
        const pkind = unsafe { Bun__Fix__contextParamKind(param.handle) };
        if (pkind == @intFromEnum(ContextParamKind.RestProperty)) {
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: the first parameter of fixture \"{s}\" cannot have a rest property",
                .{ signature, name },
            ) catch "fixture rest property";
            errors.push(msg);
        } else if (pkind == @intFromEnum(ContextParamKind.OtherNamed)) {
            const other_txt = fromRawSlice(unsafe { Bun__Fix__contextParamOtherText(param.handle) });
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: the first parameter of fixture \"{s}\" must be an object destructuring pattern, received \"{s}\"",
                .{ signature, name, other_txt },
            ) catch "fixture parameter error";
            errors.push(msg);
        } else if (pkind == @intFromEnum(ContextParamKind.OtherUnnamed)) {
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: the first parameter of fixture \"{s}\" must be an object destructuring pattern",
                .{ signature, name },
            ) catch "fixture parameter error";
            errors.push(msg);
        } else if (pkind == @intFromEnum(ContextParamKind.TextLeftOut)) {
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "{s}: fixture \"{s}\": {s}",
                .{ signature, name, TEXT_LEFT_OUT },
            ) catch "fixture source unavailable";
            errors.push(msg);
        }
    }

    const effective_kind: FixtureKind = if (is_callable) function_kind else .Value;
    unsafe {
        * = Bun__Fix__builderAddDef(
            builder,
            toRawSlice(name),
            @intFromEnum(effective_kind),
            auto_flag,
            @intFromEnum(scope),
            has_replaced,
            replaced_idx,
            param.handle,
        );
    }
    if (!unsafe { Bun__Fix__jsArrayPush(global, values, val) }) {
        return error.JsException;
    }
}

/// `test.override()` mutates `parent` for the active scope only, or for every file in a preload or when no file is `collecting`.
pub fn defineFixtures(
    global: JSGlobalObjectHandle,
    first: JSValueHandle,
    second: JSValueHandle,
    third: JSValueHandle,
    method: FixtureMethod,
    parent: JSValueHandle,
    collecting: BunTestHandle,
): JSValueHandle! {
    const signature = method.signature();
    const has_active_scope = collecting != null;
    const active_scope: u32 = if (collecting != null) unsafe { Bun__Fix__bunTestActiveScope(collecting) } else SCOPE_ID_ROOT;
    const is_top_level = !has_active_scope || active_scope == SCOPE_ID_ROOT;

    const parent_fixtures = unsafe { Bun__Fix__fromJs(parent) };
    if (parent_fixtures != null) {
        enterFile(parent_fixtures, parent, global)?;
    }

    let builder = BuilderGuard{
        handle: unsafe {
            Bun__Fix__cloneForDefine(
                parent_fixtures,
                collecting,
                method == .Override,
                active_scope,
                has_active_scope,
            )
        },
    };

    const vals_res = unsafe { Bun__Fix__jsCreateEmptyArray(global, 0) };
    if (!vals_res.ok) return error.JsException;
    const values = vals_res.value;
    const existing_defs = unsafe { Bun__Fix__defLen(builder.handle) };
    let di: usize = 0;
    while (di < existing_defs) : (di += 1) {
        const v = valueOf(parent, global, di)?;
        if (!unsafe { Bun__Fix__jsArrayPush(global, values, v) }) {
            return error.JsException;
        }
    }

    let errors = ErrorListGuard.create();
    if (unsafe { Bun__Fix__jsIsString(first) }) {
        let raw_name = RawOwnedBytes{ ptr: null, len: 0, cap: 0 };
        if (!unsafe { Bun__Fix__jsToUtf8(global, first, &raw_name) }) {
            return error.JsException;
        }
        const name_owned = OwnedBytes.fromRaw(raw_name);
        let options = JS_UNDEFINED;
        let val = second;
        if (!unsafe { Bun__Fix__jsIsUndefined(third) }) {
            options = second;
            val = third;
        } else if (isOptions(global, second)?) {
            options = second;
            val = unsafe { Bun__Fix__jsCreateEmptyObject(global, 0) };
        }
        addFixtureEntry(global, builder.handle, values, *errors, signature, is_top_level, name_owned.asSlice(), val, options, .Builder)?;
    } else if (unsafe { Bun__Fix__jsIsObject(first) } && !unsafe { Bun__Fix__jsIsCallable(first) }) {
        const it = PropIterGuard{
            handle: unsafe { Bun__Fix__propIterInit(global, first) },
        };
        if (it.handle == null) return error.JsException;
        while (true) {
            const entry = unsafe { Bun__Fix__propIterNext(it.handle) };
            if (!entry.ok) return error.JsException;
            if (!entry.has_more) break;
            const entry_name = OwnedBytes.fromRaw(entry.name);
            let options = JS_UNDEFINED;
            let val = entry.value;
            if (unsafe { Bun__Fix__jsIsArray(val) }) {
                let arr_len: u32 = 0;
                if (!unsafe { Bun__Fix__jsArrayGetLength(global, val, &arr_len) }) {
                    return error.JsException;
                }
                if (arr_len >= 2) {
                    const cand_res = unsafe { Bun__Fix__jsGetIndex(global, val, 1) };
                    if (!cand_res.ok) return error.JsException;
                    if (isOptions(global, cand_res.value)?) {
                        options = cand_res.value;
                        const val_res = unsafe { Bun__Fix__jsGetIndex(global, val, 0) };
                        if (!val_res.ok) return error.JsException;
                        val = val_res.value;
                    }
                }
            }
            addFixtureEntry(global, builder.handle, values, *errors, signature, is_top_level, entry_name.asSlice(), val, options, .Use)?;
        }
    } else {
        unsafe {
            Bun__Fix__throwInvalidArgTypeOneOf(global, toRawSlice("fixtures"), toRawSlice("object or string"), first);
        }
        return error.JsException;
    }

    // Validate dependencies across all registered fixtures
    let msg_buf: [512]u8 = undefined;
    const reg_len = unsafe { Bun__Fix__builderRegLen(builder.handle) };
    let ri: usize = 0;
    while (ri < reg_len) : (ri += 1) {
        const def_idx = unsafe { Bun__Fix__builderRegAt(builder.handle, ri) };
        const meta = unsafe { Bun__Fix__defMeta(builder.handle, def_idx) };
        const fix_name = fromRawSlice(meta.name);
        const fix_scope = scopeFromU8(meta.scope);
        let d: usize = 0;
        while (d < meta.deps_len) : (d += 1) {
            const dep_raw = unsafe { Bun__Fix__defDepAt(builder.handle, def_idx, d) };
            const dep_name = fromRawSlice(dep_raw);
            if (isBuiltinFixture(dep_name)) continue;

            let found_idx: usize = 0;
            if (!unsafe { Bun__Fix__builderFindReg(builder.handle, dep_raw, &found_idx) }) {
                const msg = std.fmt.bufPrint(
                    msg_buf[0..],
                    "{s}: fixture \"{s}\" depends on \"{s}\", which is not a fixture",
                    .{ signature, fix_name, dep_name },
                ) catch "unknown fixture dependency";
                errors.push(msg);
                continue;
            }
            if (found_idx == def_idx && !meta.has_parent) {
                const msg = std.fmt.bufPrint(
                    msg_buf[0..],
                    "{s}: fixture \"{s}\" depends on itself, and there is no earlier \"{s}\" for it to extend",
                    .{ signature, fix_name, fix_name },
                ) catch "self-dependent fixture";
                errors.push(msg);
            } else {
                const dep_meta = unsafe { Bun__Fix__defMeta(builder.handle, found_idx) };
                const dep_scope = scopeFromU8(dep_meta.scope);
                if (fix_scope.rank() > dep_scope.rank()) {
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "{s}: the {s}-scoped fixture \"{s}\" cannot depend on the {s}-scoped fixture \"{s}\"",
                        .{ signature, fix_scope.scopeName(), fix_name, dep_scope.scopeName(), dep_name },
                    ) catch "fixture scope dependency error";
                    errors.push(msg);
                }
            }
        }
    }

    const err_count = errors.len();
    if (err_count == 1) {
        unsafe {
            Bun__Fix__throwMessage(global, toRawSlice(errors.at(0)));
        }
        return error.JsException;
    } else if (err_count > 1) {
        const arr_res = unsafe { Bun__Fix__jsCreateEmptyArray(global, 0) };
        if (!arr_res.ok) return error.JsException;
        let ei: usize = 0;
        while (ei < err_count) : (ei += 1) {
            const inst = unsafe { Bun__Fix__createErrorInstance(global, toRawSlice(errors.at(ei))) };
            if (!unsafe { Bun__Fix__jsArrayPush(global, arr_res.value, inst) }) {
                return error.JsException;
            }
        }
        const agg_msg = std.fmt.bufPrint(
            msg_buf[0..],
            "{s}: {d} of the fixtures cannot be used",
            .{ signature, err_count },
        ) catch "fixtures cannot be used";
        const agg_res = unsafe { Bun__Fix__createAggregateError(global, arr_res.value, toRawSlice(agg_msg)) };
        if (!agg_res.ok) return error.JsException;
        unsafe {
            Bun__Fix__throwValue(global, agg_res.value);
        }
        return error.JsException;
    }

    if (method == .Override && parent_fixtures != null) {
        const in_preload = unsafe { Bun__Fix__isInPreload(global) };
        const use_scope = has_active_scope && !in_preload;
        const rel = builder.release();
        unsafe {
            Bun__Fix__builderCommitOverride(parent_fixtures, rel, global, parent, values, use_scope, active_scope);
        }
        return parent;
    }

    const gen = unsafe { Bun__Fix__jestFileGeneration() };
    const rel = builder.release();
    return unsafe { Bun__Fix__builderIntoJs(rel, global, values, gen) };
}

fn findInRegistrations(fixtures: TestFixturesHandle, regs: IndexVecHandle, name: []const u8): usize? {
    const n = unsafe { Bun__Fix__indexVecLen(regs) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const idx = unsafe { Bun__Fix__indexVecAt(regs, i) };
        const meta = unsafe { Bun__Fix__defMeta(fixtures, idx) };
        if (meta.found && std.mem.eql(u8, fromRawSlice(meta.name), name)) {
            return idx;
        }
    }
    return null;
}

fn paramContainsName(param: ContextParamHandle, name: []const u8): bool {
    if (param == null) return false;
    const pkind = unsafe { Bun__Fix__contextParamKind(param) };
    if (pkind != @intFromEnum(ContextParamKind.Properties)) return false;
    const n = unsafe { Bun__Fix__contextParamPropLen(param) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const prop = fromRawSlice(unsafe { Bun__Fix__contextParamPropAt(param, i) });
        if (std.mem.eql(u8, prop, name)) return true;
    }
    return false;
}

/// Topologically sorts the fixtures that a callback destructuring `param` needs.
fn orderFixtures(
    global: JSGlobalObjectHandle,
    fixtures: TestFixturesHandle,
    regs: IndexVecHandle,
    param: ContextParamHandle,
    in_suite_hook: bool,
): IndexVecGuard! {
    let order = IndexVecGuard.create();
    let stack_idx: [128]usize = undefined;
    let stack_vis: [128]usize = undefined;
    let stack_len: usize = 0;

    const regs_len = unsafe { Bun__Fix__indexVecLen(regs) };
    let ri: usize = 0;
    while (ri < regs_len) : (ri += 1) {
        const wanted = unsafe { Bun__Fix__indexVecAt(regs, ri) };
        const w_meta = unsafe { Bun__Fix__defMeta(fixtures, wanted) };
        const w_scope = scopeFromU8(w_meta.scope);
        const is_auto = w_meta.auto && !(in_suite_hook && w_scope == .Test);
        if (!is_auto && !paramContainsName(param, fromRawSlice(w_meta.name))) {
            continue;
        }
        if (stack_len < 128) {
            stack_idx[stack_len] = wanted;
            stack_vis[stack_len] = 0;
            stack_len += 1;
        }
        while (stack_len > 0) {
            const top = stack_len - 1;
            const idx = stack_idx[top];
            const visited = stack_vis[top];
            stack_vis[top] = visited + 1;

            if (order.contains(idx)) {
                stack_len -= 1;
                continue;
            }
            const meta = unsafe { Bun__Fix__defMeta(fixtures, idx) };
            if (visited >= meta.deps_len) {
                order.push(idx);
                stack_len -= 1;
                continue;
            }
            const dep = fromRawSlice(unsafe { Bun__Fix__defDepAt(fixtures, idx, visited) });
            const fix_name = fromRawSlice(meta.name);
            let next_opt: usize? = null;
            if (std.mem.eql(u8, dep, fix_name)) {
                if (meta.has_parent) {
                    next_opt = meta.parent;
                }
            } else {
                next_opt = findInRegistrations(fixtures, regs, dep);
            }
            if (next_opt == null) continue;
            const next_idx = next_opt.?;

            let cycle_pos: usize? = null;
            let si: usize = 0;
            while (si < stack_len) : (si += 1) {
                if (stack_idx[si] == next_idx) {
                    cycle_pos = si;
                    break;
                }
            }
            if (start := cycle_pos) {
                let buf: [512]u8 = undefined;
                let pos: usize = 0;
                const prefix = "Fixtures depend on each other: ";
                std.mem.copyForwards(u8, buf[0..prefix.len], prefix);
                pos = prefix.len;
                let ci = start;
                while (ci < stack_len) : (ci += 1) {
                    const cm = unsafe { Bun__Fix__defMeta(fixtures, stack_idx[ci]) };
                    const cn = fromRawSlice(cm.name);
                    if (pos + cn.len + 4 < buf.len) {
                        std.mem.copyForwards(u8, buf[pos .. pos + cn.len], cn);
                        pos += cn.len;
                        std.mem.copyForwards(u8, buf[pos .. pos + 4], " <- ");
                        pos += 4;
                    }
                }
                const nm = unsafe { Bun__Fix__defMeta(fixtures, next_idx) };
                const nn = fromRawSlice(nm.name);
                if (pos + nn.len < buf.len) {
                    std.mem.copyForwards(u8, buf[pos .. pos + nn.len], nn);
                    pos += nn.len;
                }
                unsafe {
                    Bun__Fix__throwMessage(global, toRawSlice(buf[0..pos]));
                }
                return error.JsException;
            }
            if (stack_len < 128) {
                stack_idx[stack_len] = next_idx;
                stack_vis[stack_len] = 0;
                stack_len += 1;
            }
        }
    }
    return order;
}

fn scopedContext(fixtures: TestFixturesHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, scope: FixtureScope): JSValueHandle! {
    const context = unsafe { Bun__Fix__jsCreateEmptyObject(global, 0) };
    const cells = unsafe { Bun__Fix__scopedGetCached(this_val) };
    if (cells == JS_UNDEFINED || !unsafe { Bun__Fix__jsIsArray(cells) }) {
        return context;
    }
    const scoped_len = unsafe { Bun__Fix__scopedLen(fixtures) };
    let pos: usize = 0;
    while (pos < scoped_len) : (pos += 1) {
        const def_idx = unsafe { Bun__Fix__scopedAt(fixtures, pos) };
        const meta = unsafe { Bun__Fix__defMeta(fixtures, def_idx) };
        const af_res = unsafe { Bun__Fix__jsGetIndex(global, cells, u32(pos)) };
        if (!af_res.ok) return error.JsException;
        const af = unsafe { Bun__Fix__activeFromJs(af_res.value) };
        if (scopeFromU8(meta.scope).rank() >= scope.rank() && af != null && stateFromU8(unsafe { Bun__Fix__activeState(af) }) == .Ready) {
            const val = unsafe { Bun__Fix__activeValueGet(af_res.value) };
            if (!unsafe { Bun__Fix__jsPutMayBeIndex(global, context, meta.name, val) }) {
                return error.JsException;
            }
        }
    }
    return context;
}

fn startScoped(fixtures: TestFixturesHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, def_idx: usize, timeout: u32): JSValueHandle! {
    const meta = unsafe { Bun__Fix__defMeta(fixtures, def_idx) };
    const scope = scopeFromU8(meta.scope);
    const context = scopedContext(fixtures, this_val, global, scope)?;
    const gen = unsafe { Bun__Fix__jestFileGeneration() };
    const active_val = unsafe { Bun__Fix__activeCreate(global, this_val, context, def_idx, timeout, gen) };

    let cells = unsafe { Bun__Fix__scopedGetCached(this_val) };
    if (cells == JS_UNDEFINED || !unsafe { Bun__Fix__jsIsArray(cells) }) {
        const arr_res = unsafe { Bun__Fix__jsCreateEmptyArray(global, 0) };
        if (!arr_res.ok) return error.JsException;
        cells = arr_res.value;
        unsafe {
            Bun__Fix__scopedSetCached(this_val, global, cells);
        }
    }
    if (!unsafe { Bun__Fix__jsArrayPush(global, cells, active_val) }) {
        return error.JsException;
    }
    unsafe {
        Bun__Fix__scopedPush(fixtures, def_idx);
    }
    if (kindFromU8(meta.kind) == .Value) {
        const af = unsafe { Bun__Fix__activeFromJs(active_val) };
        if (af != null) {
            const v = valueOf(this_val, global, def_idx)?;
            unsafe {
                Bun__Fix__activeValueSet(active_val, global, v);
                * = Bun__Fix__activeSetState(af, @intFromEnum(FixtureState.Ready));
            }
        }
    }
    return active_val;
}

pub fn nextFixture(
    this_val: JSValueHandle,
    global: JSGlobalObjectHandle,
    context: JSValueHandle,
    scopes: ScopeChainHandle,
    param: ContextParamHandle,
    timeout: u32,
): NextStep! {
    const fixtures = unsafe { Bun__Fix__fromJs(this_val) };
    if (fixtures == null) {
        return NextStep{ kind: .Ready, setup_fn: JS_UNDEFINED };
    }
    enterFile(fixtures, this_val, global)?;

    let msg_buf: [512]u8 = undefined;
    const pkind = unsafe { Bun__Fix__contextParamKind(param) };
    if (pkind == @intFromEnum(ContextParamKind.RestProperty)) {
        throwFmtError(global, "The parameter that fixtures are destructured from cannot have a rest property")?;
    } else if (pkind == @intFromEnum(ContextParamKind.OtherNamed)) {
        const other = fromRawSlice(unsafe { Bun__Fix__contextParamOtherText(param) });
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "The parameter that fixtures are destructured from must be an object destructuring pattern, received \"{s}\"",
            .{other},
        ) catch "fixture destructuring error";
        throwFmtError(global, msg)?;
    } else if (pkind == @intFromEnum(ContextParamKind.OtherUnnamed)) {
        throwFmtError(global, "The parameter that fixtures are destructured from must be an object destructuring pattern")?;
    } else if (pkind == @intFromEnum(ContextParamKind.TextLeftOut)) {
        throwFmtError(global, TEXT_LEFT_OUT)?;
    }

    const test_context = unsafe { Bun__Fix__testContextFromJs(context) };
    const regs = IndexVecGuard{
        handle: unsafe { Bun__Fix__regsInScope(fixtures, scopes) },
    };
    const order = orderFixtures(global, fixtures, regs.handle, param, test_context == null)?;
    const order_len = order.len();

    let oi: usize = 0;
    while (oi < order_len) : (oi += 1) {
        const def_idx = order.at(oi);
        const meta = unsafe { Bun__Fix__defMeta(fixtures, def_idx) };
        const fix_name = fromRawSlice(meta.name);
        const fix_scope = scopeFromU8(meta.scope);

        if (fix_scope != .Test) {
            let started_pos: usize? = null;
            const scoped_len = unsafe { Bun__Fix__scopedLen(fixtures) };
            let sp: usize = 0;
            while (sp < scoped_len) : (sp += 1) {
                if (unsafe { Bun__Fix__scopedAt(fixtures, sp) } == def_idx) {
                    started_pos = sp;
                    break;
                }
            }
            const cells = unsafe { Bun__Fix__scopedGetCached(this_val) };
            let active_val = JS_UNDEFINED;
            if (pos := started_pos) {
                if (cells != JS_UNDEFINED) {
                    const res = unsafe { Bun__Fix__jsGetIndex(global, cells, u32(pos)) };
                    if (!res.ok) return error.JsException;
                    active_val = res.value;
                } else {
                    active_val = startScoped(fixtures, this_val, global, def_idx, timeout)?;
                }
            } else {
                active_val = startScoped(fixtures, this_val, global, def_idx, timeout)?;
            }

            const af = unsafe { Bun__Fix__activeFromJs(active_val) };
            if (af == null) {
                const msg = std.fmt.bufPrint(
                    msg_buf[0..],
                    "The {s}-scoped fixture \"{s}\" has been torn down",
                    .{ fix_scope.scopeName(), fix_name },
                ) catch "fixture torn down";
                throwFmtError(global, msg)?;
            }
            const st = stateFromU8(unsafe { Bun__Fix__activeState(af) });
            switch (st) {
                .Ready => {
                    const v = unsafe { Bun__Fix__activeValueGet(active_val) };
                    if (!unsafe { Bun__Fix__jsPutMayBeIndex(global, context, meta.name, v) }) {
                        return error.JsException;
                    }
                    continue;
                },
                .NotStarted, .SettingUp => {
                    const setup = boundHost(global, active_val, "setUp", HOST_FN_SET_UP)?;
                    return NextStep{ kind: .SetUp, setup_fn: setup };
                },
                .Failed => {
                    const err_val = unsafe { Bun__Fix__activeValueGet(active_val) };
                    unsafe {
                        Bun__Fix__throwValue(global, err_val);
                    }
                    return error.JsException;
                },
                .TornDown => {
                    const msg = std.fmt.bufPrint(
                        msg_buf[0..],
                        "The {s}-scoped fixture \"{s}\" has been torn down",
                        .{ fix_scope.scopeName(), fix_name },
                    ) catch "fixture torn down";
                    throwFmtError(global, msg)?;
                },
            }
        }

        if (test_context == null) {
            const msg = std.fmt.bufPrint(
                msg_buf[0..],
                "The test-scoped fixture \"{s}\" cannot be used in beforeAll(), afterAll() or aroundAll(). Give it {{ scope: \"file\" }}, or use beforeEach(), afterEach() or aroundEach()",
                .{fix_name},
            ) catch "test-scoped fixture in suite hook";
            throwFmtError(global, msg)?;
        }
        if (unsafe { Bun__Fix__testContextHasFixture(test_context, def_idx) }) {
            continue;
        }
        if (kindFromU8(meta.kind) == .Value) {
            unsafe {
                Bun__Fix__testContextAddFixture(test_context, def_idx);
            }
            const v = valueOf(this_val, global, def_idx)?;
            if (!unsafe { Bun__Fix__jsPutMayBeIndex(global, context, meta.name, v) }) {
                return error.JsException;
            }
            continue;
        }
        const gen = unsafe { Bun__Fix__jestFileGeneration() };
        const active_val = unsafe { Bun__Fix__activeCreate(global, this_val, context, def_idx, timeout, gen) };
        const setup = boundHost(global, active_val, "setUp", HOST_FN_SET_UP)?;
        return NextStep{ kind: .SetUp, setup_fn: setup };
    }
    return NextStep{ kind: .Ready, setup_fn: JS_UNDEFINED };
}

pub fn suiteHookContext(this_val: JSValueHandle, global: JSGlobalObjectHandle): JSValueHandle! {
    const fixtures = unsafe { Bun__Fix__fromJs(this_val) };
    if (fixtures == null) {
        return unsafe { Bun__Fix__jsCreateEmptyObject(global, 0) };
    }
    enterFile(fixtures, this_val, global)?;
    return scopedContext(fixtures, this_val, global, .File);
}

fn activeCast(global: JSGlobalObjectHandle, this_val: JSValueHandle): ActiveFixtureHandle! {
    const af = unsafe { Bun__Fix__activeFromJs(this_val) };
    if (af == null) {
        unsafe {
            Bun__Fix__throwTypeError(global, toRawSlice("Expected this to be a fixture"));
        }
        return error.JsException;
    }
    return af;
}

fn activeDefinitionMeta(af: ActiveFixtureHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle): DefinitionMeta! {
    const fixtures_val = unsafe { Bun__Fix__activeFixturesGet(this_val) };
    const fixtures = unsafe { Bun__Fix__fromJs(fixtures_val) };
    if (fixtures == null) {
        unsafe {
            Bun__Fix__throwTypeError(global, toRawSlice("Expected this to be a fixture"));
        }
        return error.JsException;
    }
    const def_idx = unsafe { Bun__Fix__activeDefinition(af) };
    const meta = unsafe { Bun__Fix__defMeta(fixtures, def_idx) };
    if (!meta.found) {
        unsafe {
            Bun__Fix__throwTypeError(global, toRawSlice("Expected this to be a fixture"));
        }
        return error.JsException;
    }
    return meta;
}

fn activeTearDown(af: ActiveFixtureHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, kind: FixtureKind): JSValueHandle! {
    unsafe {
        * = Bun__Fix__activeSetState(af, @intFromEnum(FixtureState.TornDown));
    }
    const context = unsafe { Bun__Fix__activeContextGet(this_val) };
    const tc = unsafe { Bun__Fix__testContextFromJs(context) };
    if (tc != null) {
        const def_idx = unsafe { Bun__Fix__activeDefinition(af) };
        unsafe {
            Bun__Fix__testContextRemoveFixture(tc, def_idx);
        }
    }
    if (kind == .Builder) {
        const cleanup = unsafe { Bun__Fix__activeCleanupGet(this_val) };
        if (cleanup == JS_UNDEFINED) return JS_UNDEFINED;
        const res = unsafe { Bun__Fix__jsCall(global, cleanup, JS_UNDEFINED, null, 0) };
        if (!res.ok) return error.JsException;
        return res.value;
    }
    const release_p = unsafe { Bun__Fix__activeReleaseGet(this_val) };
    settlePromise(global, release_p, true, JS_UNDEFINED)?;
    return unsafe { Bun__Fix__activeReturnedGet(this_val) };
}

fn activeProvide(
    af: ActiveFixtureHandle,
    this_val: JSValueHandle,
    global: JSGlobalObjectHandle,
    meta: DefinitionMeta,
    val: JSValueHandle,
)! {
    const tear_down = boundHost(global, this_val, "tearDown", HOST_FN_TEAR_DOWN)?;
    const context = unsafe { Bun__Fix__activeContextGet(this_val) };
    const tc = unsafe { Bun__Fix__testContextFromJs(context) };
    const timeout = unsafe { Bun__Fix__activeTimeout(af) };
    const scope = scopeFromU8(meta.scope);

    let is_deferred = false;
    if (tc != null && scope == .Test) {
        is_deferred = unsafe { Bun__Fix__testContextDeferFixture(tc, context, tear_down, timeout) };
    } else {
        const af_gen = unsafe { Bun__Fix__activeGeneration(af) };
        if (af_gen == unsafe { Bun__Fix__jestFileGeneration() }) {
            is_deferred = unsafe { Bun__Fix__deferToActiveFileEnd(tear_down, timeout) };
        }
    }

    unsafe {
        * = Bun__Fix__activeSetState(af, @intFromEnum(FixtureState.Ready));
        Bun__Fix__activeValueSet(this_val, global, val);
    }
    const ready_p = unsafe { Bun__Fix__activeReadyGet(this_val) };
    settlePromise(global, ready_p, true, JS_UNDEFINED)?;

    if (!is_deferred) {
        * = activeTearDown(af, this_val, global, kindFromU8(meta.kind))?;
    } else if (scope == .Test && tc != null) {
        const def_idx = unsafe { Bun__Fix__activeDefinition(af) };
        unsafe {
            Bun__Fix__testContextAddFixture(tc, def_idx);
        }
        if (!unsafe { Bun__Fix__jsPutMayBeIndex(global, context, meta.name, val) }) {
            return error.JsException;
        }
    }
}

fn activeFail(af: ActiveFixtureHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, err_val: JSValueHandle)! {
    const prev = stateFromU8(unsafe { Bun__Fix__activeSetState(af, @intFromEnum(FixtureState.Failed)) });
    unsafe {
        Bun__Fix__activeValueSet(this_val, global, err_val);
    }
    if (prev == .SettingUp) {
        const ready_p = unsafe { Bun__Fix__activeReadyGet(this_val) };
        settlePromise(global, ready_p, false, err_val)?;
        return;
    }
    unsafe {
        Bun__Fix__throwValue(global, err_val);
    }
    return error.JsException;
}

fn activeOnReturned(af: ActiveFixtureHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, returned: JSValueHandle)! {
    if (stateFromU8(unsafe { Bun__Fix__activeState(af) }) != .SettingUp) return;
    const meta = activeDefinitionMeta(af, this_val, global)?;
    if (kindFromU8(meta.kind) == .Builder) {
        activeProvide(af, this_val, global, meta, returned)?;
        return;
    }
    let msg_buf: [256]u8 = undefined;
    const msg = std.fmt.bufPrint(
        msg_buf[0..],
        "Fixture \"{s}\" returned without calling use()",
        .{fromRawSlice(meta.name)},
    ) catch "Fixture returned without calling use()";
    const err_inst = unsafe { Bun__Fix__createErrorInstance(global, toRawSlice(msg)) };
    activeFail(af, this_val, global, err_inst)?;
}

fn activeStart(af: ActiveFixtureHandle, this_val: JSValueHandle, global: JSGlobalObjectHandle, kind: FixtureKind)! {
    const fixtures = unsafe { Bun__Fix__activeFixturesGet(this_val) };
    const def_idx = unsafe { Bun__Fix__activeDefinition(af) };
    const func = valueOf(fixtures, global, def_idx)?;
    const context = unsafe { Bun__Fix__activeContextGet(this_val) };

    let second = JS_UNDEFINED;
    if (kind == .Builder) {
        const helpers = unsafe { Bun__Fix__jsCreateEmptyObject(global, 1) };
        const on_cleanup = boundHost(global, this_val, "onCleanup", HOST_FN_ON_CLEANUP)?;
        unsafe {
            Bun__Fix__jsPutProp(global, helpers, toRawSlice("onCleanup"), on_cleanup);
        }
        second = helpers;
    } else {
        second = boundHost(global, this_val, "use", HOST_FN_USE_FIXTURE)?;
    }

    const call_args: [2]JSValueHandle = [ context, second ];
    const ret_res = unsafe { Bun__Fix__jsCall(global, func, JS_UNDEFINED, call_args[0..].ptr, 2) };
    if (!ret_res.ok) return error.JsException;
    const returned = ret_res.value;
    unsafe {
        Bun__Fix__activeReturnedSet(this_val, global, returned);
    }

    let then_fn = JS_UNDEFINED;
    if (unsafe { Bun__Fix__jsIsObject(returned) }) {
        let found = false;
        const then_res = unsafe { Bun__Fix__jsGetProp(global, returned, toRawSlice("then"), &found) };
        if (!then_res.ok) return error.JsException;
        if (found && unsafe { Bun__Fix__jsIsCallable(then_res.value) }) {
            then_fn = then_res.value;
        }
    }
    if (then_fn != JS_UNDEFINED) {
        const reactions: [2]JSValueHandle = [
            boundHost(global, this_val, "", HOST_FN_ON_FULFILLED)?,
            boundHost(global, this_val, "", HOST_FN_ON_REJECTED)?,
        ];
        const react_res = unsafe { Bun__Fix__jsCall(global, then_fn, returned, reactions[0..].ptr, 2) };
        if (!react_res.ok) return error.JsException;
        return;
    }
    activeOnReturned(af, this_val, global, returned)?;
}

pub fn setUp(cx: JsScopeHandle, this_val: JSValueHandle): JSValueHandle! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    const meta = activeDefinitionMeta(af, this_val, global)?;
    const kind = kindFromU8(meta.kind);
    if (stateFromU8(unsafe { Bun__Fix__activeState(af) }) == .NotStarted) {
        unsafe {
            * = Bun__Fix__activeSetState(af, @intFromEnum(FixtureState.SettingUp));
            const ready = Bun__Fix__jsPromiseCreate(global);
            Bun__Fix__activeReadySet(this_val, global, ready);
        }
        activeStart(af, this_val, global, kind) catch {
            const exc = unsafe { Bun__Fix__jsTakeException(global) };
            activeFail(af, this_val, global, exc)?;
        };
    }
    return unsafe { Bun__Fix__activeReadyGet(this_val) };
}

pub fn onFulfilled(cx: JsScopeHandle, this_val: JSValueHandle, returned: JSValueHandle)! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    * = activeDefinitionMeta(af, this_val, global)?;
    activeOnReturned(af, this_val, global, returned)?;
}

/// The teardown entry awaits the same promise, so it reports a rejection that comes after `use()`.
pub fn onRejected(cx: JsScopeHandle, this_val: JSValueHandle, reason: JSValueHandle)! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    * = activeDefinitionMeta(af, this_val, global)?;
    if (stateFromU8(unsafe { Bun__Fix__activeState(af) }) == .SettingUp) {
        activeFail(af, this_val, global, reason)?;
    }
}

pub fn useFixture(cx: JsScopeHandle, this_val: JSValueHandle, val: JSValueHandle): JSValueHandle! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    const meta = activeDefinitionMeta(af, this_val, global)?;
    if (stateFromU8(unsafe { Bun__Fix__activeState(af) }) != .SettingUp) {
        let msg_buf: [256]u8 = undefined;
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "use() of fixture \"{s}\" was called more than once",
            .{fromRawSlice(meta.name)},
        ) catch "use() called more than once";
        throwFmtError(global, msg)?;
    }
    const release_p = unsafe { Bun__Fix__jsPromiseCreate(global) };
    unsafe {
        Bun__Fix__activeReleaseSet(this_val, global, release_p);
    }
    activeProvide(af, this_val, global, meta, val)?;
    return release_p;
}

pub fn onCleanup(cx: JsScopeHandle, this_val: JSValueHandle, cleanup: JSValueHandle)! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    const meta = activeDefinitionMeta(af, this_val, global)?;
    if (!unsafe { Bun__Fix__jsIsCallable(cleanup) }) {
        unsafe {
            Bun__Fix__throwInvalidArgType(global, toRawSlice("cleanup"), toRawSlice("function"), cleanup);
        }
        return error.JsException;
    }
    if (unsafe { Bun__Fix__activeCleanupGet(this_val) } != JS_UNDEFINED) {
        let msg_buf: [256]u8 = undefined;
        const msg = std.fmt.bufPrint(
            msg_buf[0..],
            "onCleanup() of fixture \"{s}\" was called more than once",
            .{fromRawSlice(meta.name)},
        ) catch "onCleanup() called more than once";
        throwFmtError(global, msg)?;
    }
    unsafe {
        Bun__Fix__activeCleanupSet(this_val, global, cleanup);
    }
}

pub fn tearDown(cx: JsScopeHandle, this_val: JSValueHandle): JSValueHandle! {
    const global = unsafe { Bun__Fix__scopeGlobal(cx) };
    const af = activeCast(global, this_val)?;
    const meta = activeDefinitionMeta(af, this_val, global)?;
    return activeTearDown(af, this_val, global, kindFromU8(meta.kind));
}
