// Source: bun-v1.5.0 src/runtime/test_runner/vi_utils.rs | Eco: bun-only

//! Vitest-compatible `vi` configuration, reset hooks, and preload state management.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopePtr = *!?;
pub type RunnerPtr = *!?;
pub type JSValue = i64;

pub const ResetFn = *const fn (global: JSGlobalObjectPtr) callconv(.c) void;
pub const JSHostFn = *const fn (global: JSGlobalObjectPtr, call_frame: *!?) callconv(.c) JSValue;

pub const RESETS_COUNT: usize = 5;
pub const CLEAR_MOCKS: usize = 2;

pub err JsError {
    PendingException,
}

/// Calling API flavour (Bun test vs Vitest compatibility).
pub enum Calling: u8 {
    Bun = 0,
    Vitest = 1,

    fn isVitest(): bool {
        return _ == Calling.Vitest;
    }
}

pub @c {
    fn ViUtils__putFunctions(global: JSGlobalObjectPtr, vi: JSValue);
    fn ViUtils__unstubAllEnvs(global: JSGlobalObjectPtr);
    fn ViUtils__unstubAllGlobals(global: JSGlobalObjectPtr);
    fn ViUtils__stubWhatPreloadStubbed(global: JSGlobalObjectPtr);
    fn ViUtils__forgetDynamicImports(global: JSGlobalObjectPtr);
    fn JSMock__restoreAllMocks(global: JSGlobalObjectPtr);
    fn JSMock__resetAllMocks(global: JSGlobalObjectPtr);
    fn JSMock__clearAllMocks(global: JSGlobalObjectPtr);
    fn JSMock__didFinishTestFile(global: JSGlobalObjectPtr);
    fn JSMock__willRunTest(global: JSGlobalObjectPtr);

    fn Bun__ViUtils__setConfig(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;
    fn Bun__ViUtils__resetConfig(global: JSGlobalObjectPtr, call_frame: *!?): JSValue;

    fn Bun__ViUtils__runResetWithDispatch(global: JSGlobalObjectPtr, reset: ResetFn);
    fn Bun__Jest__runner(): RunnerPtr;
    fn Bun__JestRunner__getViConfig(runner: RunnerPtr, out: *Config!);
    fn Bun__JestRunner__setViConfig(runner: RunnerPtr, cfg: *const Config!);
    fn Bun__JestRunner__getPreloadViConfig(runner: RunnerPtr, out: *Config!);
    fn Bun__JestRunner__setPreloadViConfig(runner: RunnerPtr, cfg: *const Config!);
    fn Bun__JestRunner__getConfiguredReset(runner: RunnerPtr, index: usize, out_has: *bool!, out_val: *bool!);
    fn Bun__JSGlobalObject__isInPreload(global: JSGlobalObjectPtr): bool;
    fn Bun__JsScope__global(cx: JsScopePtr): JSGlobalObjectPtr;

    fn Bun__JSValue__isObject(val: JSValue): bool;
    fn Bun__JSValue__getProp(
        val: JSValue,
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        out_found: *bool!,
        out_val: *JSValue!,
    ): bool;
    fn Bun__JSValue__getNumber(val: JSValue, out_num: *f64!): bool;
    fn Bun__JSValue__toBoolean(val: JSValue): bool;
    fn Bun__JSValue__putProp(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        val: JSValue,
    );
    fn Bun__JSFunction__create(
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        func: JSHostFn,
        arity: u32,
    ): JSValue;
    fn Bun__JSGlobalObject__throwInvalidArgTypeValue(
        global: JSGlobalObjectPtr,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        expected_ptr: ([*]const u8!)?,
        expected_len: usize,
        val: JSValue,
    );
}

/// Same order as `RESETS_BEFORE_EACH_TEST`.
pub const RESETS_BEFORE_EACH_TEST: [5]string = [
    "restoreMocks",
    "mockReset",
    "clearMocks",
    "unstubEnvs",
    "unstubGlobals",
];

fn resetFnAt(index: usize): ResetFn {
    switch (index) {
        0 => return JSMock__restoreAllMocks,
        1 => return JSMock__resetAllMocks,
        2 => return JSMock__clearAllMocks,
        3 => return ViUtils__unstubAllEnvs,
        else => return ViUtils__unstubAllGlobals,
    }
}

/// Optional tri-state flag (`-1` = None, `0` = false, `1` = true) for C-ABI Config storage.
pub const OPT_NONE: i8 = -1;
pub const OPT_FALSE: i8 = 0;
pub const OPT_TRUE: i8 = 1;

@c pub struct Config {
    /// In ms, 0 for no timeout. Only applies to tests and hooks registered afterwards.
    has_test_timeout: bool = false,
    test_timeout: u32 = 0,
    has_hook_timeout: bool = false,
    hook_timeout: u32 = 0,
    /// 0 for no limit.
    has_max_concurrency: bool = false,
    max_concurrency: u32 = 0,
    resets: [5]i8 = [ OPT_NONE, OPT_NONE, OPT_NONE, OPT_NONE, OPT_NONE ],

    static fn default(): Config {
        return Config{};
    }
}

/// Reports a thrown error as uncaught, so only call this with no JS on the stack.
fn runReset(global: JSGlobalObjectPtr, reset: ResetFn) {
    unsafe { Bun__ViUtils__runResetWithDispatch(global, reset); }
}

pub fn beforeEachAttempt(global: JSGlobalObjectPtr, calling: Calling) {
    unsafe { JSMock__willRunTest(global); }
    const runner = unsafe { Bun__Jest__runner() };
    if (runner == null) {
        return;
    }
    let set_cfg = Config.default();
    unsafe { Bun__JestRunner__getViConfig(runner, &set_cfg); }
    let index: usize = 0;
    while (index < RESETS_COUNT) : (index += 1) {
        let should_run = false;
        const set_val = set_cfg.resets[index];
        if (set_val != OPT_NONE) {
            should_run = set_val == OPT_TRUE;
        } else {
            let has_cfg = false;
            let cfg_val = false;
            unsafe { Bun__JestRunner__getConfiguredReset(runner, index, &has_cfg, &cfg_val); }
            if (has_cfg) {
                should_run = cfg_val;
            } else {
                // Vitest 5 clears mocks by default.
                should_run = calling.isVitest() && index == CLEAR_MOCKS;
            }
        }
        if (should_run) {
            runReset(global, resetFnAt(index));
        }
    }
}

/// False inside a hook that a preload registered, because that hook runs on behalf of a test file.
pub export fn ViUtils__isLoadingPreload(global: JSGlobalObjectPtr): bool {
    return unsafe { Bun__JSGlobalObject__isInPreload(global) };
}

/// If `next_load_shares_global` is false, `global` is thrown away and the preloads run again, so there's nothing to undo.
pub fn onTestFileEnd(global: JSGlobalObjectPtr, next_load_shares_global: bool) {
    const runner = unsafe { Bun__Jest__runner() };
    if (runner != null) {
        if (!next_load_shares_global) {
            const def = Config.default();
            unsafe { Bun__JestRunner__setPreloadViConfig(runner, &def); }
        }
        let preload_cfg = Config.default();
        unsafe { Bun__JestRunner__getPreloadViConfig(runner, &preload_cfg); }
        unsafe { Bun__JestRunner__setViConfig(runner, &preload_cfg); }
    }
    if (!next_load_shares_global) {
        return;
    }
    runReset(global, JSMock__didFinishTestFile);
    runReset(global, ViUtils__unstubAllEnvs);
    runReset(global, ViUtils__unstubAllGlobals);
    runReset(global, ViUtils__stubWhatPreloadStubbed);
    unsafe { ViUtils__forgetDynamicImports(global); }
}

/// Like Vitest's timeouts, anything that isn't a positive finite number becomes 0, which means none.
fn numberOption(
    global: JSGlobalObjectPtr,
    config: JSValue,
    name: string,
    full_name: string,
): (u32?)!JsError {
    let found = false;
    let value: JSValue = 0;
    const ok = unsafe { Bun__JSValue__getProp(config, global, name.ptr, name.len, &found, &value) };
    if (!ok) {
        return error.PendingException;
    }
    if (!found) {
        return null;
    }
    let number: f64 = 0.0;
    if (!unsafe { Bun__JSValue__getNumber(value, &number) }) {
        const expected = "number";
        unsafe {
            Bun__JSGlobalObject__throwInvalidArgTypeValue(
                global,
                full_name.ptr,
                full_name.len,
                expected.ptr,
                expected.len,
                value,
            );
        }
        return error.PendingException;
    }
    const max_u32_f64 = @as(f64, @floatFromInt(std.math.maxInt(u32)));
    if (number > 0.0 && number < max_u32_f64) {
        const clamped = @as(u32, @intFromFloat(number));
        return if (clamped >= 1) clamped else 1;
    }
    return 0;
}

/// Config set by a preload applies to every test file, like config set by a Vitest setup file.
fn commitConfig(global: JSGlobalObjectPtr, config: Config) {
    const runner = unsafe { Bun__Jest__runner() };
    if (runner != null) {
        unsafe { Bun__JestRunner__setViConfig(runner, &config); }
        if (unsafe { Bun__JSGlobalObject__isInPreload(global) }) {
            unsafe { Bun__JestRunner__setPreloadViConfig(runner, &config); }
        }
    }
}

pub fn setConfig(cx: JsScopePtr, config: JSValue)!JsError {
    const global = unsafe { Bun__JsScope__global(cx) };
    if (!unsafe { Bun__JSValue__isObject(config) }) {
        const arg_name = "config";
        const expected = "object";
        unsafe {
            Bun__JSGlobalObject__throwInvalidArgTypeValue(
                global,
                arg_name.ptr,
                arg_name.len,
                expected.ptr,
                expected.len,
                config,
            );
        }
        return error.PendingException;
    }
    const test_timeout = numberOption(global, config, "testTimeout", "config.testTimeout")?;
    const hook_timeout = numberOption(global, config, "hookTimeout", "config.hookTimeout")?;
    const max_concurrency = numberOption(global, config, "maxConcurrency", "config.maxConcurrency")?;

    let resets: [5]i8 = [ OPT_NONE, OPT_NONE, OPT_NONE, OPT_NONE, OPT_NONE ];
    let i: usize = 0;
    while (i < RESETS_COUNT) : (i += 1) {
        const name = RESETS_BEFORE_EACH_TEST[i];
        let found = false;
        let val: JSValue = 0;
        const ok = unsafe { Bun__JSValue__getProp(config, global, name.ptr, name.len, &found, &val) };
        if (!ok) {
            return error.PendingException;
        }
        if (found) {
            resets[i] = if (unsafe { Bun__JSValue__toBoolean(val) }) OPT_TRUE else OPT_FALSE;
        }
    }

    let merged = Config.default();
    const runner = unsafe { Bun__Jest__runner() };
    if (runner != null) {
        unsafe { Bun__JestRunner__getViConfig(runner, &merged); }
    }
    if (v := test_timeout) {
        merged.has_test_timeout = true;
        merged.test_timeout = v;
    }
    if (v := hook_timeout) {
        merged.has_hook_timeout = true;
        merged.hook_timeout = v;
    }
    if (v := max_concurrency) {
        merged.has_max_concurrency = true;
        merged.max_concurrency = v;
    }
    let j: usize = 0;
    while (j < RESETS_COUNT) : (j += 1) {
        if (resets[j] != OPT_NONE) {
            merged.resets[j] = resets[j];
        }
    }
    commitConfig(global, merged);
}

pub fn resetConfig(cx: JsScopePtr) {
    commitConfig(unsafe { Bun__JsScope__global(cx) }, Config.default());
}

fn putHostFn(global: JSGlobalObjectPtr, vi: JSValue, name: string, arity: u32, func: JSHostFn) {
    const js_fn = unsafe { Bun__JSFunction__create(global, name.ptr, name.len, func, arity) };
    unsafe { Bun__JSValue__putProp(vi, global, name.ptr, name.len, js_fn); }
}

pub fn putFns(global: JSGlobalObjectPtr, _jest: JSValue, vi: JSValue) {
    * = _jest;
    unsafe { ViUtils__putFunctions(global, vi); }
    putHostFn(global, vi, "setConfig", 1, Bun__ViUtils__setConfig);
    putHostFn(global, vi, "resetConfig", 0, Bun__ViUtils__resetConfig);
}
