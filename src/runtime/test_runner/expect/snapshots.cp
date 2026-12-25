// Source: bun-v1.5.0 src/runtime/test_runner/expect/snapshots.rs | Eco: bun-only

//! Snapshot matchers: `toMatchSnapshot`, `toMatchInlineSnapshot`,
//! `toThrowErrorMatchingSnapshot`, `toThrowErrorMatchingInlineSnapshot`, `toMatchFileSnapshot`.

pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type ExpectHandle = *!?;
pub type ExpectThisHandle = *!?;
pub type MatcherHandle = *!?;
pub type BunTestHandle = *!?;
pub type RunnerHandle = *!?;
pub type SnapshotErrHandle = *!?;
pub type SysErrHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 0x0a;
pub const NO_PARAMS: string = "";
pub const PROPERTIES_HINT: string = "<green>properties<r><d>, <r>hint";
pub const PATH_HINT_PARAMS: string = "<green>path<r><d>, <r>hint";
pub const PATH_ONLY_PARAMS: string = "<green>path<r>";

pub err JsError {
    JSError,
}

pub enum ReceivedKind: u8 {
    Value = 0,
    Thrown = 1,
}

@c pub struct Received {
    kind: u8,
    value: JSValue,
}

pub enum FileOutcomeKind: u8 {
    Passed = 0,
    Written = 1,
    Mismatch = 2,
    IsSnapshotFile = 3,
    NotAllowedInCI = 4,
    NoTest = 5,
    Failed = 6,
}

@c pub struct MatcherInit {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,
}

@c pub struct OwnedBytes {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct FileOutcomeRaw {
    kind: u8,
    saved: OwnedBytes,
    no_test_err: SnapshotErrHandle,
    sys_err: SysErrHandle,
}

pub @c {
    fn Bun__Expect__beginCounted(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        name_ptr: ([*]const u8!)?,
        name_len: usize,
        params_ptr: ([*]const u8!)?,
        params_len: usize,
        out: *MatcherInit!,
    );
    fn Bun__Expect__matcherSetParams(matcher: MatcherHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Expect__matcherSetSignedNot(matcher: MatcherHandle, signed_not: bool);
    fn Bun__Expect__matcherReceived(matcher: MatcherHandle, out_val: *JSValue!): bool;
    fn Bun__Expect__matcherPassWith(matcher: MatcherHandle, val: JSValue): JSValue;
    fn Bun__Expect__matcherFail(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);
    fn Bun__Expect__matcherFailUnsigned(matcher: MatcherHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__Expect__bunTest(expect_obj: ExpectHandle): BunTestHandle;
    fn Bun__BunTest__dropStrong(handle: BunTestHandle);
    fn Bun__Jest__runner(): RunnerHandle;

    fn Bun__Expect__callToThrow(matcher: MatcherHandle, received: JSValue, out: *Received!): bool;
    fn Bun__Expect__snapshot(
        matcher: MatcherHandle,
        received: Received,
        has_props: bool,
        props: JSValue,
        hint_ptr: ([*]const u8!)?,
        hint_len: usize,
        out: *JSValue!,
    ): bool;
    fn Bun__Expect__inlineSnapshot(
        matcher: MatcherHandle,
        received: Received,
        has_props: bool,
        props: JSValue,
        has_saved: bool,
        saved_ptr: ([*]const u8!)?,
        saved_len: usize,
        out: *JSValue!,
    ): bool;

    fn Bun__JSValue__isObject(val: JSValue): bool;
    fn Bun__JSValue__isString(val: JSValue): bool;
    fn Bun__JSValue__isStringLiteral(val: JSValue): bool;
    fn Bun__JSValue__isUndefined(val: JSValue): bool;
    fn Bun__JSValue__toUtf8Owned(global: JSGlobalObjectPtr, val: JSValue, out: *OwnedBytes!): bool;
    fn Bun__JSPromise__resolvedValue(global: JSGlobalObjectPtr, val: JSValue): JSValue;

    fn Bun__JestPrettyFormat__printSnapshotVitest(
        global: JSGlobalObjectPtr,
        val: JSValue,
        out: *OwnedBytes!,
    ): bool;
    fn Bun__Snapshots__matchOrWriteFile(
        runner: RunnerHandle,
        expect_obj: ExpectHandle,
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        received_ptr: ([*]const u8!)?,
        received_len: usize,
        hint_ptr: ([*]const u8!)?,
        hint_len: usize,
        out: *FileOutcomeRaw!,
    );
    fn Bun__Snapshots__freeBytes(ptr: ([*]const u8!)?, len: usize);
    fn Bun__Snapshots__dropNoTestErr(err_handle: SnapshotErrHandle);
    fn Bun__Snapshots__dropSysErr(err_handle: SysErrHandle);
    fn Bun__DiffFormatter__fromStrings(
        a_ptr: ([*]const u8!)?,
        a_len: usize,
        b_ptr: ([*]const u8!)?,
        b_len: usize,
        invert: bool,
        out: *OwnedBytes!,
    );
    fn Bun__Expect__throwSnapshotError(
        expect_obj: ExpectHandle,
        global: JSGlobalObjectPtr,
        err_handle: SnapshotErrHandle,
        received_ptr: ([*]const u8!)?,
        received_len: usize,
    );
    fn Bun__SysError__throwToJs(global: JSGlobalObjectPtr, err_handle: SysErrHandle);
    fn Bun__Expect__throwMessage(global: JSGlobalObjectPtr, msg_ptr: ([*]const u8!)?, msg_len: usize);
}

/// RAII guard for UTF-8 / snapshot byte buffers allocated across FFI.
struct OwnedBytesGuard {
    raw: OwnedBytes = OwnedBytes{ ptr: null, len: 0 },

    fn slice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__Snapshots__freeBytes(p, n); }
        }
    }
}

/// RAII guard for a strong `BunTest` reference.
struct BunTestGuard {
    handle: BunTestHandle = null,

    static fn fromExpect(expect_obj: ExpectHandle): BunTestGuard? {
        const h = unsafe { Bun__Expect__bunTest(expect_obj) };
        if (h == null) return null;
        return BunTestGuard{ handle: h };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__BunTest__dropStrong(h); }
        }
    }
}

/// RAII guard for `FileOutcomeRaw` resources (saved bytes / error handles).
struct FileOutcomeGuard {
    raw: FileOutcomeRaw = FileOutcomeRaw{
        kind: 0,
        saved: OwnedBytes{ ptr: null, len: 0 },
        no_test_err: null,
        sys_err: null,
    },

    fn savedSlice(): string {
        if (_.raw.saved.len == 0) return "";
        if (p := _.raw.saved.ptr) {
            return unsafe { p[0.._.raw.saved.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.raw.saved.ptr) {
            const n = _.raw.saved.len;
            _.raw.saved.ptr = null;
            _.raw.saved.len = 0;
            unsafe { Bun__Snapshots__freeBytes(p, n); }
        }
        if (_.raw.no_test_err != null) {
            const h = _.raw.no_test_err;
            _.raw.no_test_err = null;
            unsafe { Bun__Snapshots__dropNoTestErr(h); }
        }
        if (_.raw.sys_err != null) {
            const h = _.raw.sys_err;
            _.raw.sys_err = null;
            unsafe { Bun__Snapshots__dropSysErr(h); }
        }
    }
}

struct Matcher {
    handle: MatcherHandle,
    global: JSGlobalObjectPtr,
    is_not: bool,

    fn setParams(params_str: string) {
        unsafe {
            Bun__Expect__matcherSetParams(
                _.handle,
                if (params_str.len == 0) null else params_str.ptr,
                params_str.len,
            );
        }
    }

    fn setSignedNot(signed_not: bool) {
        unsafe { Bun__Expect__matcherSetSignedNot(_.handle, signed_not); }
    }

    fn received(): JSValue!JsError {
        let val: JSValue = 0;
        if (!unsafe { Bun__Expect__matcherReceived(_.handle, &val) }) {
            return error.JSError;
        }
        return val;
    }

    fn fail(msg: string): JsError {
        unsafe {
            Bun__Expect__matcherFail(_.handle, if (msg.len == 0) null else msg.ptr, msg.len);
        }
        return error.JSError;
    }

    fn failUnsigned(msg: string): JsError {
        unsafe {
            Bun__Expect__matcherFailUnsigned(_.handle, if (msg.len == 0) null else msg.ptr, msg.len);
        }
        return error.JSError;
    }
}

fn toUtf8Owned(global: JSGlobalObjectPtr, val: JSValue): OwnedBytesGuard!JsError {
    let out = OwnedBytesGuard{};
    if (!unsafe { Bun__JSValue__toUtf8Owned(global, val, &out.raw) }) {
        return error.JSError;
    }
    return out;
}

pub fn failOutsideOfATest(m: Matcher, signed_not: bool): JSValue!JsError {
    m.setParams(NO_PARAMS);
    m.setSignedNot(signed_not);
    return m.fail("<b>Matcher error<r>: Snapshot matchers cannot be used outside of a test\n");
}

fn propertiesArgument(m: Matcher, properties: JSValue): JSValue!JsError {
    if (unsafe { Bun__JSValue__isObject(properties) }) {
        return properties;
    }
    return m.fail("Matcher error: Expected <green>properties<r> must be an object\n");
}

fn thrown(m: Matcher): Received!JsError {
    const val = m.received()?;
    let out = Received{ kind: 0, value: 0 };
    if (!unsafe { Bun__Expect__callToThrow(m.handle, val, &out) }) {
        return error.JSError;
    }
    if (out.kind == @intFromEnum(ReceivedKind.Value)) {
        m.setParams(NO_PARAMS);
        return m.fail("<b>Matcher error<r>: Received function did not throw\n");
    }
    return out;
}

fn beginSnapshot(
    expect_this: ExpectThisHandle,
    cx: JsScopeHandle,
    name: string,
    params_str: string,
): Matcher!JsError {
    let init_out = MatcherInit{ handle: null, global: null, is_not: false };
    unsafe {
        Bun__Expect__beginCounted(
            expect_this,
            cx,
            name.ptr,
            name.len,
            if (params_str.len == 0) null else params_str.ptr,
            params_str.len,
            &init_out,
        );
    }
    const m = Matcher{ handle: init_out.handle, global: init_out.global, is_not: init_out.is_not };
    if (m.is_not) {
        m.setParams(NO_PARAMS);
        return m.fail("<b>Matcher error<r>: Snapshot matchers cannot be used with <b>not<r>\n");
    }
    return m;
}

fn runSnapshot(m: Matcher, rec: Received, has_props: bool, props: JSValue, hint: string): JSValue!JsError {
    let out: JSValue = 0;
    if (!unsafe {
        Bun__Expect__snapshot(
            m.handle,
            rec,
            has_props,
            props,
            if (hint.len == 0) null else hint.ptr,
            hint.len,
            &out,
        )
    }) {
        return error.JSError;
    }
    return out;
}

fn runInlineSnapshot(
    m: Matcher,
    rec: Received,
    has_props: bool,
    props: JSValue,
    has_saved: bool,
    saved: string,
): JSValue!JsError {
    let out: JSValue = 0;
    if (!unsafe {
        Bun__Expect__inlineSnapshot(
            m.handle,
            rec,
            has_props,
            props,
            has_saved,
            if (saved.len == 0) null else saved.ptr,
            saved.len,
            &out,
        )
    }) {
        return error.JSError;
    }
    return out;
}

pub struct Expect {
    handle: ExpectHandle,

    fn toMatchSnapshot(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        first: JSValue,
        second: JSValue,
    ): JSValue!JsError {
        const m = beginSnapshot(expect_this, cx, "toMatchSnapshot", PROPERTIES_HINT)?;
        const opt_file = BunTestGuard.fromExpect(_.handle);
        if (opt_file == null) return failOutsideOfATest(m, true);

        let has_props = false;
        let props: JSValue = 0;
        let hint_guard = OwnedBytesGuard{};

        if (!unsafe { Bun__JSValue__isUndefined(second) }) {
            props = propertiesArgument(m, first)?;
            has_props = true;
            if (!unsafe { Bun__JSValue__isString(second) }) {
                return m.failUnsigned("Expected second argument to be a string");
            }
            hint_guard = toUtf8Owned(m.global, second)?;
        } else if (unsafe { Bun__JSValue__isString(first) }) {
            hint_guard = toUtf8Owned(m.global, first)?;
        } else if (unsafe { Bun__JSValue__isObject(first) }) {
            props = first;
            has_props = true;
        } else if (!unsafe { Bun__JSValue__isUndefined(first) }) {
            return m.failUnsigned("Expected first argument to be a string or object");
        }

        const rec = Received{ kind: @intFromEnum(ReceivedKind.Value), value: m.received()? };
        return runSnapshot(m, rec, has_props, props, hint_guard.slice());
    }

    fn toMatchInlineSnapshot(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        args: []const JSValue,
    ): JSValue!JsError {
        const m = beginSnapshot(expect_this, cx, "toMatchInlineSnapshot", PROPERTIES_HINT)?;
        let has_props = false;
        let props: JSValue = 0;
        let has_saved = false;
        let saved_guard = OwnedBytesGuard{};

        if (args.len == 1) {
            const first = args[0];
            if (unsafe { Bun__JSValue__isString(first) }) {
                saved_guard = toUtf8Owned(m.global, first)?;
                has_saved = true;
            } else if (unsafe { Bun__JSValue__isObject(first) }) {
                props = first;
                has_props = true;
            } else {
                return m.failUnsigned("Expected first argument to be a string or object");
            }
        } else if (args.len >= 2) {
            props = propertiesArgument(m, args[0])?;
            has_props = true;
            if (unsafe { Bun__JSValue__isString(args[1]) }) {
                saved_guard = toUtf8Owned(m.global, args[1])?;
                has_saved = true;
            }
        }

        const rec = Received{ kind: @intFromEnum(ReceivedKind.Value), value: m.received()? };
        return runInlineSnapshot(m, rec, has_props, props, has_saved, saved_guard.slice());
    }

    fn toThrowErrorMatchingSnapshot(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        hint: JSValue,
    ): JSValue!JsError {
        const m = beginSnapshot(expect_this, cx, "toThrowErrorMatchingSnapshot", PROPERTIES_HINT)?;
        const opt_file = BunTestGuard.fromExpect(_.handle);
        if (opt_file == null) return failOutsideOfATest(m, true);

        let hint_guard = OwnedBytesGuard{};
        if (unsafe { Bun__JSValue__isString(hint) }) {
            hint_guard = toUtf8Owned(m.global, hint)?;
        } else if (!unsafe { Bun__JSValue__isUndefined(hint) }) {
            return m.failUnsigned("Expected first argument to be a string");
        }
        const rec = thrown(m)?;
        return runSnapshot(m, rec, false, 0, hint_guard.slice());
    }

    fn toThrowErrorMatchingInlineSnapshot(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        args: []const JSValue,
    ): JSValue!JsError {
        const m = beginSnapshot(expect_this, cx, "toThrowErrorMatchingInlineSnapshot", PROPERTIES_HINT)?;
        let has_saved = false;
        let saved_guard = OwnedBytesGuard{};

        if (args.len == 1) {
            if (unsafe { Bun__JSValue__isString(args[0]) }) {
                saved_guard = toUtf8Owned(m.global, args[0])?;
                has_saved = true;
            } else {
                return m.failUnsigned("Expected first argument to be a string");
            }
        } else if (args.len > 1) {
            return m.failUnsigned("Expected zero or one arguments");
        }
        const rec = thrown(m)?;
        return runInlineSnapshot(m, rec, false, 0, has_saved, saved_guard.slice());
    }

    fn toMatchFileSnapshot(
        expect_this: ExpectThisHandle,
        cx: JsScopeHandle,
        path_val: JSValue,
        hint_val: JSValue,
    ): JSValue!JsError {
        const m = beginSnapshot(expect_this, cx, "toMatchFileSnapshot", PATH_HINT_PARAMS)?;
        const global = m.global;
        const opt_bt = BunTestGuard.fromExpect(_.handle);
        const runner = unsafe { Bun__Jest__runner() };
        if (opt_bt == null || runner == null) {
            return failOutsideOfATest(m, true);
        }

        if (!unsafe { Bun__JSValue__isString(path_val) }) {
            return m.failUnsigned("Expected first argument to be a string");
        }
        if (!unsafe { Bun__JSValue__isUndefined(hint_val) } && !unsafe { Bun__JSValue__isString(hint_val) }) {
            return m.failUnsigned("Expected second argument to be a string");
        }
        const path_guard = toUtf8Owned(global, path_val)?;
        const path_slice = path_guard.slice();
        if (std.mem.indexOfScalar(u8, path_slice, 0) != null) {
            return m.failUnsigned("Expected first argument to be a string without null bytes");
        }
        let hint_guard = OwnedBytesGuard{};
        if (unsafe { Bun__JSValue__isString(hint_val) }) {
            hint_guard = toUtf8Owned(global, hint_val)?;
        }

        const value = m.received()?;
        let received_guard = OwnedBytesGuard{};
        let received_slice: string = "";
        if (unsafe { Bun__JSValue__isStringLiteral(value) }) {
            received_guard = toUtf8Owned(global, value)?;
            received_slice = received_guard.slice();
        } else {
            if (!unsafe { Bun__JestPrettyFormat__printSnapshotVitest(global, value, &received_guard.raw) }) {
                return error.JSError;
            }
            const raw_slice = received_guard.slice();
            if (raw_slice.len > 2 && raw_slice[0] == '\n' && raw_slice[raw_slice.len - 1] == '\n') {
                received_slice = raw_slice[1 .. raw_slice.len - 1];
            } else {
                received_slice = raw_slice;
            }
        }

        const hint_slice = hint_guard.slice();
        let outcome = FileOutcomeGuard{};
        unsafe {
            Bun__Snapshots__matchOrWriteFile(
                runner,
                _.handle,
                if (path_slice.len == 0) null else path_slice.ptr,
                path_slice.len,
                if (received_slice.len == 0) null else received_slice.ptr,
                received_slice.len,
                if (hint_slice.len == 0) null else hint_slice.ptr,
                hint_slice.len,
                &outcome.raw,
            );
        }

        const kind = outcome.raw.kind;
        if (kind == @intFromEnum(FileOutcomeKind.Passed) || kind == @intFromEnum(FileOutcomeKind.Written)) {
            const promise = unsafe { Bun__JSPromise__resolvedValue(global, JSVALUE_UNDEFINED) };
            return unsafe { Bun__Expect__matcherPassWith(m.handle, promise) };
        }
        if (kind == @intFromEnum(FileOutcomeKind.Mismatch)) {
            const saved = outcome.savedSlice();
            let diff_guard = OwnedBytesGuard{};
            unsafe {
                Bun__DiffFormatter__fromStrings(
                    if (received_slice.len == 0) null else received_slice.ptr,
                    received_slice.len,
                    if (saved.len == 0) null else saved.ptr,
                    saved.len,
                    false,
                    &diff_guard.raw,
                );
            }
            m.setParams(PATH_ONLY_PARAMS);
            let buf: [4096]u8 = undefined;
            const msg = std.fmt.bufPrint(buf[0..], "{s}\n", .{ diff_guard.slice() }) catch diff_guard.slice();
            return m.fail(msg);
        }
        if (kind == @intFromEnum(FileOutcomeKind.IsSnapshotFile)) {
            let buf: [1024]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "toMatchFileSnapshot() can't write to the test file's own .snap file: {s}",
                .{ path_slice },
            ) catch "toMatchFileSnapshot() can't write to the test file's own .snap file";
            unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
            return error.JSError;
        }
        if (kind == @intFromEnum(FileOutcomeKind.NotAllowedInCI)) {
            let buf: [2048]u8 = undefined;
            const msg = std.fmt.bufPrint(
                buf[0..],
                "Snapshot creation is disabled in CI environments unless --update-snapshots is used\nTo override, set the environment variable CI=false.\n\nSnapshot file: \"{s}\"\nReceived: {s}",
                .{ path_slice, received_slice },
            ) catch "Snapshot creation is disabled in CI environments unless --update-snapshots is used";
            unsafe { Bun__Expect__throwMessage(global, msg.ptr, msg.len); }
            return error.JSError;
        }
        if (kind == @intFromEnum(FileOutcomeKind.NoTest)) {
            unsafe {
                Bun__Expect__throwSnapshotError(
                    _.handle,
                    global,
                    outcome.raw.no_test_err,
                    if (received_slice.len == 0) null else received_slice.ptr,
                    received_slice.len,
                );
            }
            return error.JSError;
        }
        unsafe { Bun__SysError__throwToJs(global, outcome.raw.sys_err); }
        return error.JSError;
    }
}
