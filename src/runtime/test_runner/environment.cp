// Source: bun-v1.5.0 src/runtime/test_runner/environment.rs | Eco: bun-only

//! Picks each test file's environment. `src/js/internal/test/environment.ts` creates the window.

pub type VirtualMachineHandle = *!?;
pub type JSGlobalObjectPtr = *!?;
pub type JSInternalPromiseHandle = *!?;
pub type StrongHandle = *!?;
pub type JSValue = i64;

pub const JSVALUE_UNDEFINED: JSValue = 10;
pub const JSVALUE_FALSE: JSValue = 6;
pub const JSVALUE_TRUE: JSValue = 7;

pub const PROMISE_STATUS_PENDING: u8 = 0;
pub const PROMISE_STATUS_FULFILLED: u8 = 1;
pub const PROMISE_STATUS_REJECTED: u8 = 2;

pub err EnvError {
    JsException,
    LoadFailed,
}

pub enum TestEnvironment: u8 {
    Node = 0,
    Jsdom = 1,
    HappyDom = 2,

    static fn fromName(env_name: string): TestEnvironment? {
        if (std.mem.eql(u8, env_name, "node")) return .Node;
        if (std.mem.eql(u8, env_name, "jsdom")) return .Jsdom;
        if (std.mem.eql(u8, env_name, "happy-dom")) return .HappyDom;
        return null;
    }

    fn nameStr(): string {
        switch (_) {
            .Node => return "node",
            .Jsdom => return "jsdom",
            .HappyDom => return "happy-dom",
        }
    }
}

pub enum CommentState: u8 {
    None = 0,
    Supported = 1,
    Unsupported = 2,
}

pub enum StageKind: u8 {
    Fresh = 0,
    Entered = 1,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
}

pub @c {
    fn Bun__TestEnv__freeBytes(ptr: ([*]u8!)?, len: usize);
    fn Bun__TestEnv__copyBytes(src: RawSlice, out: *RawOwnedBytes!);
    fn Bun__TestEnv__readFileBestEffort(path: RawSlice, out: *RawOwnedBytes!);

    fn Bun__TestEnv__vmGlobal(vm: VirtualMachineHandle): JSGlobalObjectPtr;
    fn Bun__TestEnv__vmIsInPreload(): bool;
    fn Bun__TestEnv__vmTestIsolationEnabled(vm: VirtualMachineHandle): bool;
    fn Bun__TestEnv__vmSharesGlobal(vm: VirtualMachineHandle): bool;
    fn Bun__TestEnv__vmHasPreloads(vm: VirtualMachineHandle): bool;
    fn Bun__TestEnv__vmSetMain(vm: VirtualMachineHandle, path: RawSlice);
    fn Bun__TestEnv__vmEnsureDebugger(vm: VirtualMachineHandle, wait_for_connection: bool);
    fn Bun__TestEnv__vmLoadPreloads(vm: VirtualMachineHandle, out_promise: *JSInternalPromiseHandle!): bool;
    fn Bun__TestEnv__vmWaitForTestRunnerLoad(
        vm: VirtualMachineHandle,
        path: RawSlice,
        fallback: JSInternalPromiseHandle,
    ): JSInternalPromiseHandle;
    fn Bun__TestEnv__vmLoadEntryPointForTestRunner(
        vm: VirtualMachineHandle,
        path: RawSlice,
        out_promise: *JSInternalPromiseHandle!,
    ): bool;
    fn Bun__TestEnv__promiseStatus(promise: JSInternalPromiseHandle): u8;
    fn Bun__TestEnv__rejectedPromiseFromCaught(
        vm: VirtualMachineHandle,
        out_promise: *JSInternalPromiseHandle!,
    ): bool;

    fn Bun__TestEnv__printFileName();
    fn Bun__TestEnv__warnUnsupportedEnv(name: RawSlice, path: RawSlice);
    fn Bun__TestEnv__takeEnvironmentIsLeft(): bool;
    fn Bun__TestEnv__setEnvironmentIsLeft(value: bool);
    fn Bun__TestEnv__defaultTimeoutMs(): u32;

    fn Bun__TestEnv__setup(
        vm: VirtualMachineHandle,
        env_name: RawSlice,
        has_options: bool,
        options: RawSlice,
        path: RawSlice,
        no_isolate: bool,
        is_from_comment: bool,
        shares_global: bool,
        out_teardown: *StrongHandle!,
    ): bool;

    fn Bun__TestEnv__strongCallBoolArg(
        strong: StrongHandle,
        global: JSGlobalObjectPtr,
        arg: bool,
        out_result: *JSValue!,
    ): bool;
    fn Bun__TestEnv__valueToBool(val: JSValue): bool;
    fn Bun__TestEnv__strongDrop(strong: StrongHandle);

    fn Bun__TestEnv__teardownAndAwait(
        vm: VirtualMachineHandle,
        strong: StrongHandle,
        timeout_ms: u32,
    );
}

fn toRawSlice(s: string): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

/// RAII wrapper for heap-allocated byte buffers.
pub struct OwnedBytes {
    raw: RawOwnedBytes = RawOwnedBytes{ ptr: null, len: 0 },

    static fn copyFrom(s: string): OwnedBytes {
        if (s.len == 0) return OwnedBytes{};
        let raw = RawOwnedBytes{ ptr: null, len: 0 };
        unsafe { Bun__TestEnv__copyBytes(toRawSlice(s), &raw); }
        return OwnedBytes{ raw: raw };
    }

    fn asSlice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn hasData(): bool {
        return _.raw.len > 0 && _.raw.ptr != null;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const n = _.raw.len;
            _.raw.ptr = null;
            _.raw.len = 0;
            unsafe { Bun__TestEnv__freeBytes(p, n); }
        }
    }
}

struct StrongGuard {
    handle: StrongHandle = null,

    fn take(*_): StrongHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    fn reset(*_, new_handle: StrongHandle) {
        if (_.handle != null) {
            unsafe { Bun__TestEnv__strongDrop(_.handle); }
        }
        _.handle = new_handle;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TestEnv__strongDrop(h); }
        }
    }
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

fn isJsWhitespaceCp(cp: u32): bool {
    if (cp <= 0x7f) {
        return isAsciiWhitespace(@as(u8, @intCast(cp)));
    }
    return cp == 0x00a0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200a) ||
        cp == 0x2028 || cp == 0x2029 || cp == 0x202f || cp == 0x205f ||
        cp == 0x3000 || cp == 0xfeff;
}

fn isJsLineTerminatorCp(cp: u32): bool {
    return cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029;
}

fn isEnvNameByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
        (b >= '0' && b <= '9') || b == '_' || b == '-';
}

fn decodeUtf8At(src: string, idx: usize): [2]u32 {
    const b0 = src[idx];
    if (b0 < 0x80) {
        const res: [2]u32 = [@as(u32, b0), 1];
        return res;
    }
    if ((b0 & 0xe0) == 0xc0 && idx + 1 < src.len) {
        const cp = (@as(u32, b0 & 0x1f) << 6) | @as(u32, src[idx + 1] & 0x3f);
        const res: [2]u32 = [cp, 2];
        return res;
    }
    if ((b0 & 0xf0) == 0xe0 && idx + 2 < src.len) {
        const cp = (@as(u32, b0 & 0x0f) << 12) |
            (@as(u32, src[idx + 1] & 0x3f) << 6) |
            @as(u32, src[idx + 2] & 0x3f);
        const res: [2]u32 = [cp, 3];
        return res;
    }
    if ((b0 & 0xf8) == 0xf0 && idx + 3 < src.len) {
        const cp = (@as(u32, b0 & 0x07) << 18) |
            (@as(u32, src[idx + 1] & 0x3f) << 12) |
            (@as(u32, src[idx + 2] & 0x3f) << 6) |
            @as(u32, src[idx + 3] & 0x3f);
        const res: [2]u32 = [cp, 4];
        return res;
    }
    const res: [2]u32 = [@as(u32, b0), 1];
    return res;
}

fn endOfWhitespaceRun(src: string, start: usize): usize {
    let i = start;
    while (i < src.len) {
        const decoded = decodeUtf8At(src, i);
        if (!isJsWhitespaceCp(decoded[0])) break;
        i += @as(usize, decoded[1]);
    }
    return i;
}

fn endOfNonLineTerminatorRun(src: string, start: usize): usize {
    let i = start;
    while (i < src.len) {
        const decoded = decodeUtf8At(src, i);
        if (isJsLineTerminatorCp(decoded[0])) break;
        i += @as(usize, decoded[1]);
    }
    return i;
}

fn hasPrefix(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn hasSuffix(s: string, suffix: string): bool {
    if (s.len < suffix.len) return false;
    return std.mem.eql(u8, s[s.len - suffix.len..s.len], suffix);
}

fn indexOfStr(haystack: string, needle: string): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

fn trimRightDash(s: string): string {
    let end = s.len;
    while (end > 0 && s[end - 1] == '-') : (end -= 1) {}
    return s[0..end];
}

/// End of the file's leading comment, matched like jest-docblock's `/^\s*(\/\*\*?(.|\r?\n)*?\*\/)/`.
pub fn end_of_leading_docblock(source: string): usize {
    const start = endOfWhitespaceRun(source, 0);
    if (!hasPrefix(source[start..], "/*")) {
        return 0;
    }
    if (offset := indexOfStr(source[start + 2..], "*/")) {
        return start + 2 + offset;
    }
    return 0;
}

pub struct Pragmas {
    has_environment: bool = false,
    environment: string = "",
    has_options: bool = false,
    options: string = "",

    /// Like Vitest, takes the text's first `/@vitest-environment\s+([\w-]+)\b/` and
    /// `/@vitest-environment-options\s+(.+)/`. `@jest-` pragmas match the same way but,
    /// like Jest, only count inside the file's leading comment.
    static fn find(source: string): Pragmas {
        const ENV_TAG: string = "-environment";
        const OPT_TAG: string = "-options";

        const end_of_docblock = end_of_leading_docblock(source);
        let found = Pragmas{};
        let at: usize = 0;

        while (true) {
            let offset: usize = 0;
            if (off := indexOfStr(source[at..], ENV_TAG)) {
                offset = off;
            } else {
                break;
            }

            const prefix = source[0..at + offset];
            at += offset + ENV_TAG.len;

            const is_vitest = hasSuffix(prefix, "@vitest");
            const is_jest = hasSuffix(prefix, "@jest") && at < end_of_docblock;
            if (!is_vitest && !is_jest) {
                continue;
            }

            const is_options = hasPrefix(source[at..], OPT_TAG);
            if (is_options) {
                if (found.has_options) continue;
            } else {
                if (found.has_environment) continue;
            }

            const spaces = if (is_options) at + OPT_TAG.len else at;
            const start = endOfWhitespaceRun(source, spaces);
            if (start == spaces) {
                continue;
            }

            if (is_options) {
                const line_end = endOfNonLineTerminatorRun(source, start);
                const line = source[start..line_end];
                if (line.len > 0) {
                    found.has_options = true;
                    if (hasSuffix(line, "*/")) {
                        found.options = line[0..line.len - 2];
                    } else {
                        found.options = line;
                    }
                }
            } else {
                let end = start;
                while (end < source.len && isEnvNameByte(source[end])) : (end += 1) {}
                const name = trimRightDash(source[start..end]);
                if (name.len > 0) {
                    found.has_environment = true;
                    found.environment = name;
                }
            }

            if (found.has_environment && found.has_options) {
                break;
            }
        }

        return found;
    }
}

pub struct Environment {
    comment_state: CommentState = .None,
    comment_kind: TestEnvironment = .Node,
    comment_err_name: OwnedBytes = OwnedBytes{},
    has_options: bool = false,
    options: OwnedBytes = OwnedBytes{},
    project: TestEnvironment = .Node,
    stage: StageKind = .Fresh,
    teardown_fn: StrongGuard = StrongGuard{},

    static fn of_file(path: string, project_opt: TestEnvironment?): Environment {
        const project = project_opt ?? .Node;
        let source_raw = RawOwnedBytes{ ptr: null, len: 0 };
        unsafe { Bun__TestEnv__readFileBestEffort(toRawSlice(path), &source_raw); }
        const source = OwnedBytes{ raw: source_raw };
        const pragmas = Pragmas.find(source.asSlice());

        let comment_state = CommentState.None;
        let comment_kind = TestEnvironment.Node;
        let comment_err_name = OwnedBytes{};
        if (pragmas.has_environment) {
            if (parsed := TestEnvironment.fromName(pragmas.environment)) {
                comment_state = .Supported;
                comment_kind = parsed;
            } else {
                comment_state = .Unsupported;
                comment_err_name = OwnedBytes.copyFrom(pragmas.environment);
            }
        }

        const has_opts = pragmas.has_options && pragmas.options.len > 0;
        const opts = if (has_opts) OwnedBytes.copyFrom(pragmas.options) else OwnedBytes{};

        return Environment{
            comment_state: comment_state,
            comment_kind: comment_kind,
            comment_err_name: move comment_err_name,
            has_options: has_opts,
            options: move opts,
            project: project,
            stage: .Fresh,
            teardown_fn: StrongGuard{},
        };
    }

    fn has_window(): bool {
        switch (_.comment_state) {
            .None => return _.project != .Node,
            .Supported => return _.comment_kind != .Node,
            .Unsupported => return false,
        }
    }

    fn load_entry_point(*_, vm: VirtualMachineHandle, path: string): JSInternalPromiseHandle!EnvError {
        if (_.stage == .Fresh) {
            _.stage = .Entered;
            _.teardown_fn.reset(null);
            const maybe_rejected = _.enter(vm, path)?;
            if (rej := maybe_rejected) {
                return rej;
            }
        } else if (_.teardown_fn.handle != null) {
            // --rerun-each loads the file again. It only needs a new environment if the window was closed.
            const global = unsafe { Bun__TestEnv__vmGlobal(vm) };
            let call_res: JSValue = JSVALUE_UNDEFINED;
            if (!unsafe { Bun__TestEnv__strongCallBoolArg(_.teardown_fn.handle, global, true, &call_res) }) {
                return rejected(vm);
            }
            if (unsafe { Bun__TestEnv__valueToBool(call_res) }) {
                _.teardown(vm);
                const maybe_rejected = _.enter(vm, path)?;
                if (rej := maybe_rejected) {
                    return rej;
                }
            }
        }

        let promise: JSInternalPromiseHandle = null;
        if (!unsafe { Bun__TestEnv__vmLoadEntryPointForTestRunner(vm, toRawSlice(path), &promise) }) {
            return EnvError.LoadFailed;
        }
        return promise;
    }

    /// An unsupported pragma only warns, so files with pragmas that older `bun test` versions ignored keep running.
    fn enter(*_, vm: VirtualMachineHandle, path: string): (JSInternalPromiseHandle?)!EnvError {
        let kind = _.project;
        switch (_.comment_state) {
            .None => {
                kind = _.project;
            },
            .Supported => {
                kind = _.comment_kind;
            },
            .Unsupported => {
                unsafe {
                    Bun__TestEnv__printFileName();
                    Bun__TestEnv__warnUnsupportedEnv(
                        toRawSlice(_.comment_err_name.asSlice()),
                        toRawSlice(path),
                    );
                }
                kind = .Node;
            },
        }

        // Without --isolate preloads run only once, so run them in the project's environment, not the first file's.
        const isolation = unsafe { Bun__TestEnv__vmTestIsolationEnabled(vm) };
        const has_preloads = unsafe { Bun__TestEnv__vmHasPreloads(vm) };
        if (!isolation && has_preloads && (kind != _.project || _.has_options)) {
            let project_teardown_raw: StrongHandle = null;
            if (!setup_env(vm, _.project, false, "", path, false, &project_teardown_raw)) {
                const rej = rejected(vm)?;
                return rej;
            }
            const project_guard = StrongGuard{ handle: project_teardown_raw };

            unsafe {
                Bun__TestEnv__vmSetMain(vm, toRawSlice(path));
                Bun__TestEnv__vmEnsureDebugger(vm, true);
            }
            let load_promise: JSInternalPromiseHandle = null;
            if (!unsafe { Bun__TestEnv__vmLoadPreloads(vm, &load_promise) }) {
                return EnvError.LoadFailed;
            }
            const waited_load = unsafe {
                Bun__TestEnv__vmWaitForTestRunnerLoad(vm, toRawSlice(path), load_promise)
            };
            if (project_guard.handle != null) {
                teardown_strong(vm, project_guard.handle);
            }
            if (unsafe { Bun__TestEnv__promiseStatus(waited_load) } == PROMISE_STATUS_REJECTED) {
                return waited_load;
            }
        }

        let new_teardown: StrongHandle = null;
        if (!setup_env(
            vm,
            kind,
            _.has_options,
            _.options.asSlice(),
            path,
            _.comment_state != .None,
            &new_teardown,
        )) {
            const rej = rejected(vm)?;
            return rej;
        }
        _.stage = .Entered;
        _.teardown_fn.reset(new_teardown);
        return null;
    }

    fn teardown(*_, vm: VirtualMachineHandle) {
        if (_.stage == .Entered) {
            const func = _.teardown_fn.take();
            if (func != null) {
                const guard = StrongGuard{ handle: func };
                teardown_strong(vm, guard.handle);
            }
        }
    }
}

pub fn is_in_preload(): bool {
    return unsafe { Bun__TestEnv__vmIsInPreload() };
}

fn rejected(vm: VirtualMachineHandle): JSInternalPromiseHandle!EnvError {
    let promise: JSInternalPromiseHandle = null;
    if (!unsafe { Bun__TestEnv__rejectedPromiseFromCaught(vm, &promise) }) {
        return EnvError.JsException;
    }
    return promise;
}

fn setup_env(
    vm: VirtualMachineHandle,
    kind: TestEnvironment,
    has_options: bool,
    options: string,
    path: string,
    is_from_comment: bool,
    out_teardown: *StrongHandle!,
): bool {
    const is_left = unsafe { Bun__TestEnv__takeEnvironmentIsLeft() };
    const shares_global = unsafe { Bun__TestEnv__vmSharesGlobal(vm) };
    if (kind == .Node && !is_left && !shares_global) {
        unsafe { out_teardown.* = null; }
        return true;
    }
    const no_isolate = !unsafe { Bun__TestEnv__vmTestIsolationEnabled(vm) };
    return unsafe {
        Bun__TestEnv__setup(
            vm,
            toRawSlice(kind.nameStr()),
            has_options,
            toRawSlice(options),
            toRawSlice(path),
            no_isolate,
            is_from_comment,
            shares_global,
            out_teardown,
        )
    };
}

fn teardown_strong(vm: VirtualMachineHandle, function: StrongHandle) {
    const timeout_ms = unsafe { Bun__TestEnv__defaultTimeoutMs() };
    unsafe { Bun__TestEnv__teardownAndAwait(vm, function, timeout_ms); }
}
