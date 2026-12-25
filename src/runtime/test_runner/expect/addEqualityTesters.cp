// Source: bun-v1.5.0 src/runtime/test_runner/expect/addEqualityTesters.rs | Eco: bun-only

//! Custom equality testers registration, per-file scoping, and C++ deep-equality bridge.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type UtilsHandle = *!?;
pub type BoolVecCellHandle = *!?;
pub type ArrayIterHandle = *!?;
pub type BunTestHandle = *!?;
pub type JSValue = i64;
pub type SetCachedFn = *const fn (JSValue, JSGlobalObjectPtr, JSValue) callconv(.c) void;

pub const JSVALUE_ZERO: JSValue = 0;

pub err JsError {
    JSError,
}

@c pub struct BoolSliceRaw {
    ptr: ([*]const bool!)?,
    len: usize,
}

@c pub struct StrSliceRaw {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct OptValueOut {
    has_value: bool,
    value: JSValue,
}

pub @c {
    fn Bun__JsScope__global(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__ExpectMatcherUtils__singleton(global: JSGlobalObjectPtr): JSValue;
    fn Bun__ExpectMatcherUtils__fromJs(utils_val: JSValue): UtilsHandle;
    fn Bun__ExpectMatcherUtils__asClassRef(utils_val: JSValue): UtilsHandle;
    fn Bun__ExpectMatcherUtils__testersFileReplace(utils: UtilsHandle, file_gen: u64): u64;
    fn Bun__ExpectMatcherUtils__testersOfFileCell(utils: UtilsHandle): BoolVecCellHandle;
    fn Bun__ExpectMatcherUtils__serializersOfFileCell(utils: UtilsHandle): BoolVecCellHandle;
    fn Bun__ExpectMatcherUtils__equalityTestersGetCached(utils_val: JSValue, out: *OptValueOut!);
    fn Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_val: JSValue, global: JSGlobalObjectPtr, val: JSValue);
    fn Bun__ExpectMatcherUtils__snapshotSerializersSetCached(utils_val: JSValue, global: JSGlobalObjectPtr, val: JSValue);

    fn Bun__BoolVecCell__containsTrue(cell: BoolVecCellHandle): bool;
    fn Bun__BoolVecCell__takeOwned(cell: BoolVecCellHandle, out: *BoolSliceRaw!);
    fn Bun__BoolVecCell__freeOwned(ptr: ([*]const bool!)?, len: usize);
    fn Bun__BoolVecCell__setAllFalse(cell: BoolVecCellHandle, count: usize);
    fn Bun__BoolVecCell__clear(cell: BoolVecCellHandle);
    fn Bun__BoolVecCell__getAt(cell: BoolVecCellHandle, idx: usize, out_val: *bool!): bool;
    fn Bun__BoolVecCell__resize(cell: BoolVecCellHandle, count: usize, fill: bool);

    fn Bun__Jest__fileGeneration(): u64;
    fn Bun__VM__sharesGlobalForTestIsolation(global: JSGlobalObjectPtr): bool;
    fn Bun__BunTest__cloneActiveStrong(): BunTestHandle;
    fn Bun__BunTest__dropStrong(handle: BunTestHandle);
    fn Bun__BunTest__filePath(handle: BunTestHandle, out: *StrSliceRaw!);
    fn Bun__JSGlobalObject__callerSrcLocEqlUtf8(global: JSGlobalObjectPtr, ptr: ([*]const u8!)?, len: usize): bool;

    fn Bun__JSValue__createEmptyArray(global: JSGlobalObjectPtr, len: usize, out: *JSValue!): bool;
    fn Bun__JSValue__isArray(value: JSValue): bool;
    fn Bun__JSValue__isCallable(value: JSValue): bool;
    fn Bun__JSValue__isUndefined(value: JSValue): bool;
    fn Bun__JSValue__toBoolean(value: JSValue): bool;
    fn Bun__JSValue__putIndex(arr: JSValue, global: JSGlobalObjectPtr, idx: u32, item: JSValue): bool;
    fn Bun__JSValue__getDirectIndex(arr: JSValue, global: JSGlobalObjectPtr, idx: u32, out: *JSValue!): bool;
    fn Bun__JSValue__call3(
        callee: JSValue,
        global: JSGlobalObjectPtr,
        this_val: JSValue,
        arg0: JSValue,
        arg1: JSValue,
        arg2: JSValue,
        out: *JSValue!,
    ): bool;

    fn Bun__JSArrayIterator__init(arr: JSValue, global: JSGlobalObjectPtr, out: *ArrayIterHandle!): bool;
    fn Bun__JSArrayIterator__next(iter: ArrayIterHandle, out: *OptValueOut!): bool;
    fn Bun__JSArrayIterator__index(iter: ArrayIterHandle): u32;
    fn Bun__JSArrayIterator__deinit(iter: ArrayIterHandle);

    fn Bun__ExpectMatcherContext__createDefaultToJs(global: JSGlobalObjectPtr): JSValue;
    fn Bun__Expect__throwInvalidArgumentTypeValue(
        global: JSGlobalObjectPtr,
        arg_ptr: ([*]const u8!)?,
        arg_len: usize,
        ty_ptr: ([*]const u8!)?,
        ty_len: usize,
        val: JSValue,
    );
}

/// RAII guard for an owned `Vec<bool>` snapshot taken from `JsCell<Vec<bool>>`.
struct BoolSliceGuard {
    raw: BoolSliceRaw = BoolSliceRaw{ ptr: null, len: 0 },

    fn slice(): []const bool {
        if (_.raw.len == 0) {
            let empty: [0]bool = undefined;
            return empty[0..0];
        }
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        let empty: [0]bool = undefined;
        return empty[0..0];
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__BoolVecCell__freeOwned(p, n); }
        }
    }
}

/// RAII guard for a JS array iterator.
struct ArrayIterGuard {
    handle: ArrayIterHandle = null,

    static fn init(arr: JSValue, global: JSGlobalObjectPtr): ArrayIterGuard!JsError {
        let h: ArrayIterHandle = null;
        if (!unsafe { Bun__JSArrayIterator__init(arr, global, &h) }) {
            return error.JSError;
        }
        return ArrayIterGuard{ handle: h };
    }

    fn next(*_): (JSValue?)!JsError {
        let out = OptValueOut{ has_value: false, value: 0 };
        if (!unsafe { Bun__JSArrayIterator__next(_.handle, &out) }) {
            return error.JSError;
        }
        if (!out.has_value) return null;
        return out.value;
    }

    fn index(): u32 {
        return unsafe { Bun__JSArrayIterator__index(_.handle) };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__JSArrayIterator__deinit(h); }
        }
    }
}

/// RAII guard for a strong `BunTest` reference.
struct BunTestGuard {
    handle: BunTestHandle = null,

    static fn cloneActive(): BunTestGuard? {
        const h = unsafe { Bun__BunTest__cloneActiveStrong() };
        if (h == null) return null;
        return BunTestGuard{ handle: h };
    }

    fn filePath(): StrSliceRaw {
        let raw = StrSliceRaw{ ptr: null, len: 0 };
        unsafe { Bun__BunTest__filePath(_.handle, &raw); }
        return raw;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__BunTest__dropStrong(h); }
        }
    }
}

fn createEmptyArray(global: JSGlobalObjectPtr, len: usize): JSValue!JsError {
    let arr: JSValue = 0;
    if (!unsafe { Bun__JSValue__createEmptyArray(global, len, &arr) }) {
        return error.JSError;
    }
    return arr;
}

fn throwInvalidArgTypeValue(global: JSGlobalObjectPtr, arg_name: string, expected_ty: string, val: JSValue): JsError {
    unsafe {
        Bun__Expect__throwInvalidArgumentTypeValue(
            global,
            if (arg_name.len == 0) null else arg_name.ptr,
            arg_name.len,
            if (expected_ty.len == 0) null else expected_ty.ptr,
            expected_ty.len,
            val,
        );
    }
    return error.JSError;
}

fn getCachedEqualityTesters(utils_val: JSValue): JSValue? {
    let out = OptValueOut{ has_value: false, value: 0 };
    unsafe { Bun__ExpectMatcherUtils__equalityTestersGetCached(utils_val, &out); }
    if (!out.has_value) return null;
    return out.value;
}

export fn equalityTestersSetCachedBridge(utils_val: JSValue, global: JSGlobalObjectPtr, val: JSValue) callconv(.c) {
    unsafe { Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_val, global, val); }
}

pub struct Expect {
    /// The first call in a new test file drops the testers that the previous file registered itself.
    static fn equalityTesters(global: JSGlobalObjectPtr): (JSValue?)!JsError {
        const utils_value = unsafe { Bun__ExpectMatcherUtils__singleton(global) };
        const utils = unsafe { Bun__ExpectMatcherUtils__fromJs(utils_value) };
        if (utils == null) return null;

        const file = unsafe { Bun__Jest__fileGeneration() };
        const prev_file = unsafe { Bun__ExpectMatcherUtils__testersFileReplace(utils, file) };
        const same_file = prev_file == file;
        const testers = getCachedEqualityTesters(utils_value) ?? return null;
        const of_file_cell = unsafe { Bun__ExpectMatcherUtils__testersOfFileCell(utils) };
        if (same_file || !unsafe { Bun__BoolVecCell__containsTrue(of_file_cell) }) {
            return testers;
        }
        return Expect.dropRegisteredByFile(
            global,
            utils_value,
            testers,
            of_file_cell,
            &equalityTestersSetCachedBridge,
        );
    }

    /// Stores and returns what is left of `registered` without the items that `of_file` marks.
    static fn dropRegisteredByFile(
        global: JSGlobalObjectPtr,
        utils_value: JSValue,
        registered: JSValue,
        of_file: BoolVecCellHandle,
        set_cached: SetCachedFn,
    ): (JSValue?)!JsError {
        let were_of_file = BoolSliceGuard{};
        unsafe { Bun__BoolVecCell__takeOwned(of_file, &were_of_file.raw); }

        const kept = createEmptyArray(global, 0)?;
        let count: u32 = 0;
        let iter = ArrayIterGuard.init(registered, global)?;
        for (is_of_file of were_of_file.slice()) {
            const opt_item = iter.next()?;
            const item = opt_item ?? break;
            if (!is_of_file) {
                if (!unsafe { Bun__JSValue__putIndex(kept, global, count, item) }) {
                    return error.JSError;
                }
                count += 1;
            }
        }
        unsafe { Bun__BoolVecCell__setAllFalse(of_file, count as usize); }
        if (count == 0) {
            unsafe { set_cached(utils_value, global, JSVALUE_ZERO); }
            return null;
        }
        unsafe { set_cached(utils_value, global, kept); }
        return kept;
    }

    /// `--isolate=modules` keeps the global object; clear cached testers and snapshot serializers.
    static fn resetForTestIsolation(global: JSGlobalObjectPtr) {
        if (!unsafe { Bun__VM__sharesGlobalForTestIsolation(global) }) {
            return;
        }
        const utils_value = unsafe { Bun__ExpectMatcherUtils__singleton(global) };
        const utils = unsafe { Bun__ExpectMatcherUtils__asClassRef(utils_value) };
        if (utils == null) return;
        unsafe {
            Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_value, global, JSVALUE_ZERO);
            Bun__ExpectMatcherUtils__snapshotSerializersSetCached(utils_value, global, JSVALUE_ZERO);
            Bun__BoolVecCell__clear(Bun__ExpectMatcherUtils__testersOfFileCell(utils));
            Bun__BoolVecCell__clear(Bun__ExpectMatcherUtils__serializersOfFileCell(utils));
        }
    }

    static fn isCalledByTestFile(global: JSGlobalObjectPtr): bool {
        const opt_buntest = BunTestGuard.cloneActive();
        if (buntest := opt_buntest) {
            const path = buntest.filePath();
            return unsafe { Bun__JSGlobalObject__callerSrcLocEqlUtf8(global, path.ptr, path.len) };
        }
        return false;
    }

    static fn addEqualityTesters(cx: JsScopeHandle, testers: JSValue): void!JsError {
        const global = unsafe { Bun__JsScope__global(cx) };
        if (!unsafe { Bun__JSValue__isArray(testers) }) {
            return throwInvalidArgTypeValue(global, "testers", "array", testers);
        }

        const utils_value = unsafe { Bun__ExpectMatcherUtils__singleton(global) };
        const utils = unsafe { Bun__ExpectMatcherUtils__fromJs(utils_value) };
        if (utils == null) return;

        // Build a new array, because script may still hold the old one through `this.customTesters`.
        const all = createEmptyArray(global, 0)?;
        let count: u32 = 0;
        const opt_reg = Expect.equalityTesters(global)?;
        if (reg := opt_reg) {
            let reg_iter = ArrayIterGuard.init(reg, global)?;
            while (true) {
                const opt_t = reg_iter.next()?;
                const t = opt_t ?? break;
                if (!unsafe { Bun__JSValue__putIndex(all, global, count, t) }) {
                    return error.JSError;
                }
                count += 1;
            }
        }
        const registered = count;

        const is_of_file = Expect.isCalledByTestFile(global);
        const of_file_cell = unsafe { Bun__ExpectMatcherUtils__testersOfFileCell(utils) };
        let iter = ArrayIterGuard.init(testers, global)?;
        testers_loop: while (true) {
            const opt_tester = iter.next()?;
            const tester = opt_tester ?? break;
            if (!unsafe { Bun__JSValue__isCallable(tester) }) {
                const bad_idx = iter.index() - 1;
                let buf: [64]u8 = undefined;
                const label = std.fmt.bufPrint(buf[0..], "testers[{d}]", .{ bad_idx }) catch "testers[?]";
                return throwInvalidArgTypeValue(global, label, "function", tester);
            }
            // A shared helper that every test file calls shouldn't register the same tester again.
            if (!is_of_file) {
                let idx: u32 = 0;
                while (idx < registered) : (idx += 1) {
                    let existing: JSValue = 0;
                    if (!unsafe { Bun__JSValue__getDirectIndex(all, global, idx, &existing) }) {
                        return error.JSError;
                    }
                    let flag = false;
                    const has_flag = unsafe { Bun__BoolVecCell__getAt(of_file_cell, idx as usize, &flag) };
                    if (existing == tester && has_flag && !flag) {
                        continue :testers_loop;
                    }
                }
            }
            if (!unsafe { Bun__JSValue__putIndex(all, global, count, tester) }) {
                return error.JSError;
            }
            count += 1;
        }
        if (count == registered) {
            return;
        }

        unsafe {
            Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_value, global, all);
            Bun__BoolVecCell__resize(of_file_cell, count as usize, is_of_file);
        }
    }

    static fn runEqualityTesters(global: JSGlobalObjectPtr, a: JSValue, b: JSValue): (bool?)!JsError {
        const opt_testers = Expect.equalityTesters(global)?;
        const testers = opt_testers ?? return null;
        const context = unsafe { Bun__ExpectMatcherContext__createDefaultToJs(global) };
        let iter = ArrayIterGuard.init(testers, global)?;
        while (true) {
            const opt_tester = iter.next()?;
            const tester = opt_tester ?? break;
            if (!unsafe { Bun__JSValue__isCallable(tester) }) {
                const bad_idx = iter.index() - 1;
                let buf: [64]u8 = undefined;
                const label = std.fmt.bufPrint(buf[0..], "customTesters[{d}]", .{ bad_idx }) catch "customTesters[?]";
                return throwInvalidArgTypeValue(global, label, "function", tester);
            }
            let verdict: JSValue = 0;
            if (!unsafe { Bun__JSValue__call3(tester, global, context, a, b, testers, &verdict) }) {
                return error.JSError;
            }
            if (!unsafe { Bun__JSValue__isUndefined(verdict) }) {
                return unsafe { Bun__JSValue__toBoolean(verdict) };
            }
        }
        return null;
    }
}

/// Called by C++ deep equality. Returns 1 for equal, 0 for not equal or threw, -1 if no tester decided.
export fn Expect__runEqualityTesters(global: JSGlobalObjectPtr, a: JSValue, b: JSValue): i8 callconv(.c) {
    const res = Expect.runEqualityTesters(global, a, b) catch return 0;
    if (eq := res) {
        return if (eq) 1 else 0;
    }
    return -1;
}

pub struct ExpectMatcherContext {
    static fn getCustomTesters(cx: JsScopeHandle): JSValue!JsError {
        const global = unsafe { Bun__JsScope__global(cx) };
        const opt_testers = Expect.equalityTesters(global)?;
        if (testers := opt_testers) {
            return testers;
        }
        return createEmptyArray(global, 0);
    }
}

/// Until dropped, deep equality uses `testers` (`ZERO` for none) instead of the registered ones.
pub struct EqualityTestersScope {
    global: JSGlobalObjectPtr,
    outer: JSValue,
    active: bool = true,

    static fn enter(global: JSGlobalObjectPtr, testers: JSValue): EqualityTestersScope!JsError {
        const opt_outer = Expect.equalityTesters(global)?;
        const outer = opt_outer ?? JSVALUE_ZERO;
        const utils_val = unsafe { Bun__ExpectMatcherUtils__singleton(global) };
        unsafe { Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_val, global, testers); }
        return EqualityTestersScope{ global: global, outer: outer, active: true };
    }

    ~init() {
        if (_.active) {
            _.active = false;
            const utils_val = unsafe { Bun__ExpectMatcherUtils__singleton(_.global) };
            unsafe { Bun__ExpectMatcherUtils__equalityTestersSetCached(utils_val, _.global, _.outer); }
        }
    }
}
