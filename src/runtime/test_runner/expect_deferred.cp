// Source: bun-v1.5.0 src/runtime/test_runner/expect_deferred.rs | Eco: bun-only

//! A matcher that hits a pending promise returns its own promise and re-runs from the top once
//! the pending one settles. The re-run replays the recorded results of earlier user-code calls
//! (`Pass.once`) instead of calling user code again.

import std from "std";
import bun from "bun";

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
const JSPromise = jsc.JSPromise;
const CallFrame = jsc.CallFrame;

pub const PASS_RECENT: usize = 4;
pub const PASS_STRIDE: u32 = 4;
pub const MAX_REPLAYS: u32 = 2000;

/// Vitest rejects these too. A throw from the polled function is just retried,
/// and a new snapshot passes on the first try.
pub const NOT_POLLED: [6]string = [
    "toThrow",
    "toThrowError",
    "toMatchSnapshot",
    "toMatchInlineSnapshot",
    "toThrowErrorMatchingSnapshot",
    "toThrowErrorMatchingInlineSnapshot",
];

pub const MatcherCallbackFn = *const fn (ctx: *!?, globalThis: *JSGlobalObject, call: *const MatcherCall!) bun.JSError!JSValue;
pub const AskCallbackFn = *const fn (ctx: *!?) bun.JSError!JSValue;

pub enum PromiseModifier: u8 {
    none = 0,
    resolves = 1,
    rejects = 2,
}

pub struct Flags {
    bits: u8 = 0,
    static fn notMask(): u8 { return 1; }
    fn isNot(): bool { return (_.bits & 0x01) != 0; }
    fn isPlain(): bool { return (_.bits & 0xFE) == 0; }
    fn promise(): PromiseModifier {
        const p = (_.bits >> 1) & 0x03;
        if (p == 1) return PromiseModifier.resolves;
        if (p == 2) return PromiseModifier.rejects;
        return PromiseModifier.none;
    }
    fn poll(): bool { return (_.bits & 0x08) != 0; }
    fn soft(): bool { return (_.bits & 0x10) != 0; }
    fn maskedNot(): Flags { return Flags{ bits: _.bits & Flags.notMask() }; }
}

pub struct CallerSrcLoc {
    source_url: bun.String = bun.String.empty,
    line: u32 = 0,
    column: u32 = 0,
    ~init() {
        _.source_url.deref();
        _.source_url = bun.String.empty;
    }
}

pub struct ExpectHooks {
    capturedValueGet: (*const fn (this_val: JSValue) JSValue?)? = null,
    capturedValueSet: (*const fn (this_val: JSValue, global: *JSGlobalObject, val: JSValue) void)? = null,
    resultValueGet: (*const fn (this_val: JSValue) JSValue?)? = null,
    resultValueSet: (*const fn (this_val: JSValue, global: *JSGlobalObject, val: JSValue) void)? = null,
    createPrivateCopy: (*const fn (expect: *!?, global: *JSGlobalObject, flags_bits: u8, with_parent: bool) bun.JSError!JSValue)? = null,
    addCallCounter: (*const fn (expect: *!?, delta: i32) void)? = null,
    isVitest: (*const fn (expect: *!?) bool)? = null,
    reportSoftFailure: (*const fn (expect: *!?, global: *JSGlobalObject, err_val: JSValue) bool)? = null,
}

let registered_hooks: ExpectHooks = ExpectHooks{};

pub fn registerExpectHooks(hooks: ExpectHooks) {
    registered_hooks = hooks;
}

extern fn JSC__JSPromise__adoptThenable(globalThis: *JSGlobalObject, val: JSValue): (*JSPromise)?;

pub @c {
    fn ExpectDeferred__callWhenSettled(global: *JSGlobalObject!, promise: JSValue, function: JSValue, deferred: JSValue);
    fn ExpectDeferred__then(global: *JSGlobalObject!, promise: JSValue, on_fulfilled: JSValue): JSValue;
    fn ExpectDeferred__takeThrown(global: *JSGlobalObject!): JSValue;
    fn ExpectDeferred__setCauseIfNone(global: *JSGlobalObject!, err_val: JSValue, cause: JSValue);
    fn ExpectDeferred__isHandled(promise: JSValue): bool;
    fn ExpectDeferred__captureCallSite(global: *JSGlobalObject!): JSValue;
    fn ExpectDeferred__continueStackAt(global: *JSGlobalObject!, err_val: JSValue, call_site: JSValue);
    fn ExpectDeferred__location(global: *JSGlobalObject!, call_site: JSValue, source_url_out: *bun.String!, line_out: *u32!, column_out: *u32!);

    fn Bun__ExpectDeferred__onSettled(global: *JSGlobalObject!, call_frame: *CallFrame!): JSValue;
    fn Bun__ExpectDeferred__pollOnce(global: *JSGlobalObject!, call_frame: *CallFrame!): JSValue;
    fn Bun__ExpectDeferred__checkPolled(global: *JSGlobalObject!, call_frame: *CallFrame!): JSValue;

    fn Bun__ExpectDeferred__toJs(native_ptr: *!?, global: *JSGlobalObject!, finalizer: *const fn (*!?) callconv(.c) void): JSValue;
    fn Bun__ExpectDeferred__fromJs(val: JSValue): *!?;

    fn Bun__ExpectDeferred__awaitedGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__awaitedSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);
    fn Bun__ExpectDeferred__journalGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__journalSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);
    fn Bun__ExpectDeferred__expectGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__expectSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);
    fn Bun__ExpectDeferred__callGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__callSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);
    fn Bun__ExpectDeferred__promiseGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__promiseSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);
    fn Bun__ExpectDeferred__callSiteGetCached(deferred: JSValue, out_val: *JSValue!): bool;
    fn Bun__ExpectDeferred__callSiteSetCached(deferred: JSValue, global: *JSGlobalObject!, val: JSValue);

    fn Bun__ExpectDeferred__createPrivateFunction(global: *JSGlobalObject!, func: *const fn (*JSGlobalObject!, *CallFrame!) callconv(.c) JSValue): JSValue;
    fn Bun__ExpectDeferred__bindFunction(global: *JSGlobalObject!, callee: JSValue, this_val: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, keep_name: bool): JSValue;
    fn Bun__ExpectDeferred__calleeNameEquals(global: *JSGlobalObject!, callee: JSValue, name_ptr: ([*]const u8!)?, name_len: usize): bool;
}

/// What `.resolves` / `.rejects` look at.
pub enum SettledKind: u8 {
    not_a_promise = 0,
    fulfilled = 1,
    rejected = 2,
}

pub struct Settled {
    kind: SettledKind = SettledKind.not_a_promise,
    value: JSValue = .zero,
    static fn notAPromise(): Settled { return Settled{ kind: SettledKind.not_a_promise, value: .zero }; }
    static fn fulfilled(val: JSValue): Settled { return Settled{ kind: SettledKind.fulfilled, value: val }; }
    static fn rejected(reason: JSValue): Settled { return Settled{ kind: SettledKind.rejected, value: reason }; }
    static fn of(global: *JSGlobalObject, promise_val: JSValue): SettledOrPending {
        if (promise_val == .zero) { return SettledOrPending.settledVal(Settled.notAPromise()); }
        if (any_p := promise_val.asAnyPromise()) {
            const vm = global.vm();
            switch (any_p.status()) {
                .pending => return SettledOrPending.pendingVal(promise_val),
                .fulfilled => return SettledOrPending.settledVal(Settled.fulfilled(any_p.result(vm))),
                .rejected => {
                    any_p.setHandled(vm);
                    return SettledOrPending.settledVal(Settled.rejected(any_p.result(vm)));
                },
            }
        }
        return SettledOrPending.settledVal(Settled.notAPromise());
    }
}

pub struct SettledOrPending {
    is_pending: bool = false,
    settled: Settled = Settled{},
    pending_promise: JSValue = .zero,
    static fn settledVal(s: Settled): SettledOrPending { return SettledOrPending{ is_pending: false, settled: s, pending_promise: .zero }; }
    static fn pendingVal(p: JSValue): SettledOrPending { return SettledOrPending{ is_pending: true, settled: Settled{}, pending_promise: p }; }
}

/// Enough of a matcher call to repeat it.
pub struct MatcherCall {
    expect: *!? = null,
    this_val: JSValue = .zero,
    callee: JSValue = .zero,
    args_ptr: ([*]const JSValue!)? = null,
    args_len: usize = 0,
    flags: Flags = Flags{},
    settled: Settled = Settled{},
    static fn create(expect: *!?, this_val: JSValue, callee: JSValue, args_ptr: ([*]const JSValue!)?, args_len: usize, flags_bits: u8): MatcherCall {
        return MatcherCall{
            expect: expect,
            this_val: this_val,
            callee: callee,
            args_ptr: args_ptr,
            args_len: args_len,
            flags: Flags{ bits: flags_bits },
            settled: Settled.notAPromise(),
        };
    }
    fn withSettled(s: Settled): MatcherCall {
        return MatcherCall{
            expect: _.expect,
            this_val: _.this_val,
            callee: _.callee,
            args_ptr: _.args_ptr,
            args_len: _.args_len,
            flags: _.flags,
            settled: s,
        };
    }
}

/// Identifies one call into user code, so a replay can check that a recorded answer belongs to the same call.
pub enum Asked: u8 {
    matcher = 0,
    promise = 1,
    call = 2,
    items = 3,
    poll = 4,
}

pub struct Question {
    asked: Asked = Asked.matcher,
    who: JSValue = .js_undefined,
    what: JSValue = .js_undefined,
}

pub enum Role: u8 {
    matcher = 0,
    replaying = 1,
    barrier = 2,
}

@tls let current_matcher_pass: (*const Pass!)? = null;
@tls let current_settled: Settled? = null;

/// Returns the settled result for the active `.resolves` / `.rejects` deferred matcher call, if any.
pub fn currentSettled(): Settled? {
    return current_settled;
}

/// RAII guard restoring `current_matcher_pass` when leaving the matcher frame.
pub struct EnteredPass {
    outer: (*const Pass!)? = null,
    active: bool = false,
    ~init() {
        if (_.active) {
            _.active = false;
            current_matcher_pass = _.outer;
        }
    }
}

/// RAII guard restoring `current_settled` when leaving a settled matcher call.
pub struct SettledGuard {
    prev: Settled? = null,
    active: bool = false,
    ~init() {
        if (_.active) {
            _.active = false;
            current_settled = _.prev;
        }
    }
}

pub struct ThrownOrValue {
    threw: bool = false,
    value: JSValue = .zero,
}

/// One run of a matcher body. Must stay on the stack so conservative GC scan keeps its JSValues alive.
pub struct Pass {
    outer: (*const Pass!)? = null,
    role: Role = Role.matcher,
    cursor: u32 = 0,
    recent_kinds: u32 = 0,
    journal: JSValue = .zero,
    recent: [12]JSValue = [.zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero],

    static fn create(role: Role, journal: JSValue): Pass {
        return Pass{
            outer: null,
            role: role,
            cursor: 0,
            recent_kinds: 0,
            journal: journal,
            recent: [.zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero, .zero],
        };
    }
    static fn ofMatcher(): Pass { return Pass.create(Role.matcher, .zero); }
    static fn replaying(deferred: JSValue): Pass { return Pass.create(Role.replaying, deferred); }
    static fn barrier(): Pass { return Pass.create(Role.barrier, .zero); }

    fn enter(*_): EnteredPass {
        const prev = current_matcher_pass;
        _.outer = prev;
        current_matcher_pass = unsafe { _ as *const Pass! };
        return EnteredPass{ outer: prev, active: true };
    }

    static fn current(): (*Pass!)? {
        if (p := current_matcher_pass) {
            const role = unsafe { p.role };
            if (role == Role.matcher) {
                return unsafe { @constCast(p) };
            }
        }
        return null;
    }

    fn replayingFrame(): (*Pass!)? {
        if (outer_p := _.outer) {
            const role = unsafe { outer_p.role };
            if (role == Role.replaying) {
                return unsafe { @constCast(outer_p) };
            }
        }
        return null;
    }

    fn replayed(): JSValue? {
        if (frame := _.replayingFrame()) {
            return unsafe { frame.journal };
        }
        return null;
    }

    static fn once(global: *JSGlobalObject, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): bun.JSError!JSValue {
        return Pass.onceInline(global, question, ask_ctx, ask_fn);
    }

    static fn onceInline(global: *JSGlobalObject, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): bun.JSError!JSValue {
        if (pass_ptr := Pass.current()) {
            const at = unsafe { pass_ptr.cursor };
            unsafe { pass_ptr.cursor = at + 1; }
            if (at == 0) {
                if (deferred := unsafe { pass_ptr.replayed() }) {
                    let cached_journal: JSValue = .zero;
                    if (unsafe { Bun__ExpectDeferred__journalGetCached(deferred, &cached_journal) }) {
                        unsafe { pass_ptr.journal = cached_journal; }
                    }
                }
            }
            const cur_journal = unsafe { pass_ptr.journal };
            if ((at as usize) < PASS_RECENT && cur_journal == .zero) {
                const outcome = Pass.runAsk(global, ask_ctx, ask_fn)?;
                const base = (at as usize) * 3;
                unsafe {
                    pass_ptr.recent[base] = question.who;
                    pass_ptr.recent[base + 1] = question.what;
                    pass_ptr.recent[base + 2] = outcome.value;
                    const threw_bit: u32 = if (outcome.threw) 1 else 0;
                    const kind_nibble: u32 = ((@intFromEnum(question.asked) as u32) << 1) | threw_bit;
                    const shift: u5 = @intCast(at * 4);
                    pass_ptr.recent_kinds = pass_ptr.recent_kinds | (kind_nibble << shift);
                }
                return Pass.returnOrThrow(global, outcome.threw, outcome.value);
            }
            return unsafe { pass_ptr.onceInJournal(global, at, question, ask_ctx, ask_fn) };
        }
        return ask_fn(ask_ctx);
    }

    static fn runAsk(global: *JSGlobalObject, ask_ctx: *!?, ask_fn: AskCallbackFn): bun.JSError!ThrownOrValue {
        const val = ask_fn(ask_ctx) catch |e| {
            if (e == error.JSError) {
                const ex = global.takeException(e);
                return ThrownOrValue{ threw: true, value: ex };
            }
            return e;
        };
        return ThrownOrValue{ threw: false, value: val };
    }

    static fn returnOrThrow(global: *JSGlobalObject, threw: bool, value: JSValue): bun.JSError!JSValue {
        if (threw) {
            return global.throwValue(value);
        }
        return value;
    }

    fn getJournal(*_, global: *JSGlobalObject, recorded: u32): bun.JSError!JSValue {
        if (_.journal == .zero) {
            let count: usize = recorded as usize;
            if (count > PASS_RECENT) count = PASS_RECENT;
            const elem_len = count * (PASS_STRIDE as usize);
            const arr = JSValue.createEmptyArray(global, elem_len)?;
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const shift: u5 = @intCast(i * 4);
                const kind: i32 = ((_.recent_kinds >> shift) & 0xF) as i32;
                const dst: u32 = @intCast(i * (PASS_STRIDE as usize));
                const src = i * 3;
                arr.putIndex(global, dst, JSValue.jsNumberFromInt32(kind))?;
                arr.putIndex(global, dst + 1, _.recent[src])?;
                arr.putIndex(global, dst + 2, _.recent[src + 1])?;
                arr.putIndex(global, dst + 3, _.recent[src + 2])?;
            }
            _.journal = arr;
        }
        return _.journal;
    }

    static fn tookAnotherPath(global: *JSGlobalObject): bun.JSError {
        return global.throw(
            "The values being compared changed while the matcher waited for a promise, or a getter returns a different value on each read. `await` the matcher before changing them, and compare values that stay the same",
            .{},
        );
    }

    fn onceInJournal(*_, global: *JSGlobalObject, at: u32, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): bun.JSError!JSValue {
        const journal = _.getJournal(global, at)?;
        const index = at * PASS_STRIDE;
        const journal_len = journal.getLength(global)?;
        if ((index as u64) < journal_len) {
            const kind_val = journal.getDirectIndex(global, index);
            const who_val = journal.getDirectIndex(global, index + 1);
            const what_val = journal.getDirectIndex(global, index + 2);
            const same_what = what_val.isSameValue(question.what, global)?;
            const is_i32 = kind_val.isInt32();
            const kind_i32 = if (is_i32) kind_val.toInt32() else -1;
            if (!is_i32 || (kind_i32 >> 1) != (@intFromEnum(question.asked) as i32) || who_val != question.who || !same_what) {
                return Pass.tookAnotherPath(global);
            }
            const threw = (kind_i32 & 1) != 0;
            if (frame := _.replayingFrame()) {
                unsafe { frame.cursor = at + 1; }
            }
            const answered = journal.getDirectIndex(global, index + 3);
            return Pass.returnOrThrow(global, threw, answered);
        }
        const outcome = Pass.runAsk(global, ask_ctx, ask_fn)?;
        const threw_i32: i32 = if (outcome.threw) 1 else 0;
        const kind_num: i32 = ((@intFromEnum(question.asked) as i32) << 1) | threw_i32;
        journal.putIndex(global, index, JSValue.jsNumberFromInt32(kind_num))?;
        journal.putIndex(global, index + 1, question.who)?;
        journal.putIndex(global, index + 2, question.what)?;
        journal.putIndex(global, index + 3, outcome.value)?;
        return Pass.returnOrThrow(global, outcome.threw, outcome.value);
    }

    static fn settled(global: *JSGlobalObject, question: Question, ask_ctx: *!?, ask_fn: AskCallbackFn): bun.JSError!Settled {
        const val = Pass.once(global, question, ask_ctx, ask_fn)?;
        const promise_val = promiseToAwait(global, val)?;
        const res = Settled.of(global, promise_val);
        if (res.is_pending) {
            return Pass.waitFor(global, res.pending_promise);
        }
        return res.settled;
    }

    /// Throws an `ExpectDeferred`, which makes the running matcher return a promise and re-run once `promise` settles.
    static fn waitFor(global: *JSGlobalObject, promise: JSValue): bun.JSError {
        if (pass_ptr := Pass.current()) {
            const cur_cursor = unsafe { pass_ptr.cursor };
            const journal = unsafe { pass_ptr.getJournal(global, cur_cursor) }?;
            let deferred: JSValue = .zero;
            if (d := unsafe { pass_ptr.replayed() }) {
                deferred = d;
            } else {
                deferred = ExpectDeferred.waiting(global)?;
            }
            unsafe {
                Bun__ExpectDeferred__awaitedSetCached(deferred, global, promise);
                Bun__ExpectDeferred__journalSetCached(deferred, global, journal);
            }
            return global.throwValue(deferred);
        }
        return global.throw(
            "An async matcher only works inside an expect() matcher, which then returns a promise: await expect(received).toEqual(expected)",
            .{},
        );
    }
}

pub fn promiseToAwait(global: *JSGlobalObject, val: JSValue): bun.JSError!JSValue {
    if (val.asAnyPromise() != null) {
        return val;
    }
    if (adopted := JSC__JSPromise__adoptThenable(global, val)) {
        return adopted.toJS();
    }
    return .zero;
}

/// A matcher call waiting on a promise. `Pass.waitFor` throws it and `expectMatcherThrew` catches it.
pub struct ExpectDeferred {
    replays: u32 = 0,
    is_abandoned: bool = false,

    static fn waiting(global: *JSGlobalObject): bun.JSError!JSValue {
        const cell = bun.default_allocator.create(ExpectDeferred) catch return error.OutOfMemory;
        cell.* = ExpectDeferred{
            replays: 0,
            is_abandoned: false,
        };
        return unsafe { Bun__ExpectDeferred__toJs(cell as *!?, global, ExpectDeferred__finalize) };
    }

    static fn captureCallSite(global: *JSGlobalObject): JSValue {
        return unsafe { ExpectDeferred__captureCallSite(global) };
    }

    static fn callSite(global: *JSGlobalObject, expect_val: JSValue): CallerSrcLoc? {
        if (pass_ptr := Pass.current()) {
            if (deferred := unsafe { pass_ptr.replayed() }) {
                let cached_expect: JSValue = .zero;
                if (!unsafe { Bun__ExpectDeferred__expectGetCached(deferred, &cached_expect) }) { return null; }
                if (cached_expect != expect_val) { return null; }
                let cached_site: JSValue = .zero;
                if (!unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) { return null; }
                let loc = CallerSrcLoc{};
                unsafe { ExpectDeferred__location(global, cached_site, &loc.source_url, &loc.line, &loc.column); }
                if (loc.source_url.isEmpty() && loc.line == 0) return null;
                return loc;
            }
        }
        return null;
    }

    /// Schedules `call` to re-run once `thrown`'s awaited promise settles. Returns the call's promise.
    static fn deferCall(thrown: JSValue, global: *JSGlobalObject, call: *const MatcherCall!): bun.JSError!JSValue {
        let awaited: JSValue = .zero;
        if (!unsafe { Bun__ExpectDeferred__awaitedGetCached(thrown, &awaited) }) { return .js_undefined; }
        const when_settled = privateFunction(global, Bun__ExpectDeferred__onSettled);
        let existing_promise: JSValue = .zero;
        if (unsafe { Bun__ExpectDeferred__promiseGetCached(thrown, &existing_promise) }) {
            unsafe { ExpectDeferred__callWhenSettled(global, awaited, when_settled, thrown); }
            return existing_promise;
        }
        const promise = JSPromise.create(global).toJS();
        const copy = expectPrivateCopy(global, call)?;
        unsafe { Bun__ExpectDeferred__expectSetCached(thrown, global, copy); }
        const bound_call = unsafe {
            Bun__ExpectDeferred__bindFunction(global, call.callee, copy, call.args_ptr, call.args_len, true)
        };
        if (bound_call == .zero) return error.JSError;
        unsafe {
            Bun__ExpectDeferred__callSetCached(thrown, global, bound_call);
            Bun__ExpectDeferred__promiseSetCached(thrown, global, promise);
            const site = ExpectDeferred__captureCallSite(global);
            Bun__ExpectDeferred__callSiteSetCached(thrown, global, site);
            ExpectDeferred__callWhenSettled(global, awaited, when_settled, thrown);
        }
        return promise;
    }

    static fn runAgain(global: *JSGlobalObject, deferred: JSValue): bun.JSError!void {
        const inst_ptr = unsafe { Bun__ExpectDeferred__fromJs(deferred) };
        if (inst_ptr == null) return;
        let call_val: JSValue = .zero;
        if (!unsafe { Bun__ExpectDeferred__callGetCached(deferred, &call_val) }) return;
        let promise_val: JSValue = .zero;
        if (!unsafe { Bun__ExpectDeferred__promiseGetCached(deferred, &promise_val) }) return;
        const inst = unsafe { inst_ptr as *ExpectDeferred! };
        if (unsafe { inst.is_abandoned }) return;

        const next_replays = unsafe { inst.replays } + 1;
        unsafe { inst.replays = next_replays; }

        let call_ok = false;
        let call_out: JSValue = .zero;
        let call_err: bun.JSError = error.JSError;

        if (next_replays > MAX_REPLAYS) {
            call_err = global.throw("Matcher replayed more than {d} times", .{ MAX_REPLAYS });
            call_ok = false;
        } else {
            let recorded: u64 = 0;
            let cached_journal: JSValue = .zero;
            if (unsafe { Bun__ExpectDeferred__journalGetCached(deferred, &cached_journal) }) {
                const jlen = cached_journal.getLength(global)?;
                recorded = jlen / (PASS_STRIDE as u64);
            }
            let pass = Pass.replaying(deferred);
            const entered = pass.enter();
            * = entered;
            let did_fail = false;
            const out_val = call_val.call(global, .js_undefined, []) catch |e| brk: {
                did_fail = true;
                call_err = e;
                break :brk JSValue.zero;
            };
            const returned_same = !did_fail && out_val == promise_val;
            const is_term = did_fail && call_err == error.JSTerminated;
            if ((pass.cursor as u64) >= recorded || returned_same || is_term) {
                call_ok = !did_fail;
                call_out = out_val;
            } else {
                global.clearException();
                call_err = Pass.tookAnotherPath(global);
                call_ok = false;
            }
        }

        const settle_promise = promise_val.asPromise() ?? return;
        if (call_ok && call_out == promise_val) { return; }

        if (call_ok) {
            settle_promise.resolve(global, .js_undefined) catch return error.JSTerminated;
            return;
        }
        if (call_err == error.JSTerminated) return error.JSTerminated;

        const exception = global.takeException(call_err);
        const err_val = exception.toError() ?? exception;
        let cached_site: JSValue = .zero;
        if (unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) {
            unsafe { ExpectDeferred__continueStackAt(global, err_val, cached_site); }
        }
        settle_promise.reject(global, err_val) catch return error.JSTerminated;
    }
}

@callconv("c")
pub fn ExpectDeferred__finalize(raw_ptr: *!?) {
    if (raw_ptr == null) return;
    const inst = unsafe { raw_ptr as *ExpectDeferred! };
    bun.default_allocator.destroy(inst);
}

@callconv("c")
pub fn ExpectDeferred__onSettledImpl(global: *JSGlobalObject, deferred: JSValue) {
    ExpectDeferred.runAgain(global, deferred) catch {};
}

@callconv("c")
pub fn ExpectDeferred__pollOnceImpl(global: *JSGlobalObject, callback: JSValue, check: JSValue): JSValue {
    const val = callback.call(global, .js_undefined, []) catch return .zero;
    const promise = promiseToAwait(global, val) catch return .zero;
    if (promise != .zero) {
        return unsafe { ExpectDeferred__then(global, promise, check) };
    }
    const args: [1]JSValue = [val];
    return check.call(global, .js_undefined, args[0..1]) catch return .zero;
}

@callconv("c")
pub fn ExpectDeferred__checkPolledImpl(global: *JSGlobalObject, expect_val: JSValue, call_val: JSValue, value: JSValue): JSValue {
    if (setter := registered_hooks.capturedValueSet) {
        setter(expect_val, global, value);
    }
    return call_val.call(global, .js_undefined, []) catch return .zero;
}

comptime {
    @export(&ExpectDeferred__finalize, { name: "ExpectDeferred__finalize" });
    @export(&ExpectDeferred__onSettledImpl, { name: "ExpectDeferred__onSettledImpl" });
    @export(&ExpectDeferred__pollOnceImpl, { name: "ExpectDeferred__pollOnceImpl" });
    @export(&ExpectDeferred__checkPolledImpl, { name: "ExpectDeferred__checkPolledImpl" });
}

/// Hidden from stack traces.
pub fn privateFunction(global: *JSGlobalObject, func: *const fn (*JSGlobalObject!, *CallFrame!) callconv(.c) JSValue): JSValue {
    return unsafe { Bun__ExpectDeferred__createPrivateFunction(global, func) };
}

/// Helper context for `Pass.once` inside `expectPollMatcher`.
pub struct StartPollingCtx {
    expect: *!? = null,
    global: (*JSGlobalObject!)? = null,
    call: (*const MatcherCall!)? = null,
}

fn startPollingTrampoline(raw_ctx: *!?): bun.JSError!JSValue {
    if (raw_ctx == null) return .js_undefined;
    const ctx = unsafe { raw_ctx as *const StartPollingCtx! };
    const global_opt = unsafe { ctx.global };
    const call_opt = unsafe { ctx.call };
    if (global := global_opt) {
        if (call := call_opt) {
            return expectStartPolling(unsafe { ctx.expect }, global, call);
        }
    }
    return .js_undefined;
}

/// Every matcher runs through here (`Expect::run_matcher`).
pub fn expectRunMatcher(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): bun.JSError!JSValue {
    const flags = unsafe { call.flags };
    if (!flags.isPlain()) {
        return expectCallModifiedMatcher(expect, global, call, matcher_ctx, matcher_fn);
    }
    let pass = Pass.ofMatcher();
    const entered = pass.enter();
    * = entered;
    const res = matcher_fn(matcher_ctx, global, call) catch |e| {
        return expectMatcherFailed(expect, global, call, e);
    };
    return res;
}

/// Wrapper for `Expect::call_matcher` (runs matcher + triggers `autoGarbageCollect`).
pub fn expectCallMatcher(
    expect: *!?,
    this_val: JSValue,
    global: *JSGlobalObject,
    callee: JSValue,
    args_ptr: ([*]const JSValue!)?,
    args_len: usize,
    flags_bits: u8,
    matcher_ctx: *!?,
    matcher_fn: MatcherCallbackFn,
): bun.JSError!JSValue {
    const call = MatcherCall.create(expect, this_val, callee, args_ptr, args_len, flags_bits);
    const res = expectRunMatcher(expect, global, &call, matcher_ctx, matcher_fn);
    global.bunVM().autoGarbageCollect();
    return res;
}

fn expectMatcherFailed(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!, err_val: bun.JSError): bun.JSError!JSValue {
    if (err_val == error.JSError) {
        return expectMatcherThrew(expect, global, call);
    }
    return err_val;
}

fn expectCallModifiedMatcher(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): bun.JSError!JSValue {
    let pass = Pass.ofMatcher();
    const entered = pass.enter();
    * = entered;
    const flags = unsafe { call.flags };
    let res_val: JSValue = .zero;
    let failed = false;
    let fail_err: bun.JSError = error.JSError;

    if (flags.promise() != PromiseModifier.none) {
        res_val = expectCallMatcherOnPromise(expect, global, call, matcher_ctx, matcher_fn) catch |e| brk: {
            failed = true;
            fail_err = e;
            break :brk JSValue.zero;
        };
    } else {
        if (flags.poll()) {
            res_val = expectPollMatcher(expect, global, call) catch |e| brk: {
                failed = true;
                fail_err = e;
                break :brk JSValue.zero;
            };
        } else {
            res_val = matcher_fn(matcher_ctx, global, call) catch |e| brk: {
                failed = true;
                fail_err = e;
                break :brk JSValue.zero;
            };
        }
        if (failed && fail_err == error.JSError) {
            failed = false;
            res_val = expectMatcherThrew(expect, global, call) catch |e| brk: {
                failed = true;
                fail_err = e;
                break :brk JSValue.zero;
            };
        }
    }

    if (failed) {
        if (fail_err == error.JSError && flags.soft()) {
            return expectFailSoftly(expect, global, &pass, flags);
        }
        return fail_err;
    }
    return res_val;
}

/// For `expect.soft()`. Fails the test with the thrown error but lets it continue.
fn expectFailSoftly(expect: *!?, global: *JSGlobalObject, pass: *const Pass!, flags: Flags): bun.JSError!JSValue {
    if (reporter := registered_hooks.reportSoftFailure) {
        const exception = global.takeException(error.JSError);
        const err_val = exception.toError() ?? exception;
        if (deferred := unsafe { pass.replayed() }) {
            let cached_site: JSValue = .zero;
            if (unsafe { Bun__ExpectDeferred__callSiteGetCached(deferred, &cached_site) }) {
                unsafe { ExpectDeferred__continueStackAt(global, err_val, cached_site); }
            }
        }
        if (reporter(expect, global, err_val)) {
            if (flags.promise() == PromiseModifier.none) {
                return .js_undefined;
            }
            return JSPromise.resolvedPromiseValue(global, .js_undefined);
        }
        return global.throwValue(exception);
    }
    return error.JSError;
}

fn expectPollMatcher(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!): bun.JSError!JSValue {
    if (add_fn := registered_hooks.addCallCounter) {
        add_fn(expect, 1);
    }
    const question = Question{ asked: Asked.poll, who: .js_undefined, what: .js_undefined };
    let ctx = StartPollingCtx{ expect: expect, global: global, call: call };
    const polling_val = Pass.once(global, question, unsafe { &ctx as *!? }, startPollingTrampoline)?;
    if (any_p := polling_val.asAnyPromise()) {
        let p = any_p;
        const vm = global.vm();
        p.setHandled(vm);
        switch (p.status()) {
            .fulfilled => return JSPromise.resolvedPromiseValue(global, .js_undefined),
            .rejected => return global.throwValue(p.result(vm)),
            .pending => return Pass.waitFor(global, polling_val),
        }
    }
    return .js_undefined;
}

fn expectStartPolling(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!): bun.JSError!JSValue {
    let i: usize = 0;
    while (i < NOT_POLLED.len) : (i += 1) {
        const name = NOT_POLLED[i];
        if (unsafe { Bun__ExpectDeferred__calleeNameEquals(global, call.callee, name.ptr, name.len) }) {
            return global.throw("expect.poll() does not support .{s}()", .{ name });
        }
    }
    const this_val = unsafe { call.this_val };
    let func_val: JSValue = .js_undefined;
    if (getter := registered_hooks.capturedValueGet) {
        if (v := getter(this_val)) func_val = v;
    }
    let times_val: JSValue = .js_undefined;
    if (getter := registered_hooks.resultValueGet) {
        if (v := getter(this_val)) times_val = v;
    }
    const interval_val = times_val.getIndex(global, 0)?;
    const timeout_val = times_val.getIndex(global, 1)?;
    const masked_flags = unsafe { call.flags.maskedNot().bits };

    const copy_fn = registered_hooks.createPrivateCopy ?? return global.throw("Internal error: expect hooks not registered", .{});
    const expect_copy = copy_fn(expect, global, masked_flags, false)?;

    const attempted_call = unsafe {
        Bun__ExpectDeferred__bindFunction(global, call.callee, expect_copy, call.args_ptr, call.args_len, false)
    };
    if (attempted_call == .zero) return error.JSError;

    const check_args: [2]JSValue = [expect_copy, attempted_call];
    const check_fn = privateFunction(global, Bun__ExpectDeferred__checkPolled);
    const check_bound = unsafe {
        Bun__ExpectDeferred__bindFunction(global, check_fn, .js_undefined, check_args[0..].ptr, 2, false)
    };
    if (check_bound == .zero) return error.JSError;

    const attempt_args: [2]JSValue = [func_val, check_bound];
    const poll_fn = privateFunction(global, Bun__ExpectDeferred__pollOnce);
    const attempt_bound = unsafe {
        Bun__ExpectDeferred__bindFunction(global, poll_fn, .js_undefined, attempt_args[0..].ptr, 2, false)
    };
    if (attempt_bound == .zero) return error.JSError;

    const interval_ms: i32 = interval_val.toInt32();
    const timeout_ms: i32 = timeout_val.toInt32();
    return runPollLoopJS(global, attempt_bound, interval_ms, timeout_ms);
}

fn runPollLoopJS(global: *JSGlobalObject, attempt: JSValue, interval_ms: i32, timeout_ms: i32): bun.JSError!JSValue {
    const eval_src =
        "(function(attempt, interval, timeout) {" ++
        "  const deadline = Date.now() + timeout;" ++
        "  return new Promise((resolve, reject) => {" ++
        "    let lastErr;" ++
        "    function step() {" ++
        "      Promise.resolve().then(() => attempt()).then(" ++
        "        () => resolve(undefined)," ++
        "        (err) => {" ++
        "          lastErr = err;" ++
        "          if (Date.now() >= deadline) {" ++
        "            reject(lastErr);" ++
        "            return;" ++
        "          }" ++
        "          setTimeout(step, Math.max(0, Math.min(interval, deadline - Date.now())));" ++
        "        }" ++
        "      );" ++
        "    }" ++
        "    step();" ++
        "  });" ++
        "})";
    const eval_fn = (global.toJSValue().get(global, "eval")?) ?? return error.JSError;
    let src_str = bun.String.static(eval_src);
    const src_val = src_str.toJS(global)?;
    const eval_args: [1]JSValue = [src_val];
    const func_val = eval_fn.call(global, .js_undefined, eval_args[0..1])?;
    const args: [3]JSValue = [attempt, JSValue.jsNumberFromInt32(interval_ms), JSValue.jsNumberFromInt32(timeout_ms)];
    return func_val.call(global, .js_undefined, args[0..3]);
}

fn expectCallMatcherOnPromise(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!, matcher_ctx: *!?, matcher_fn: MatcherCallbackFn): bun.JSError!JSValue {
    const this_val = unsafe { call.this_val };
    let kept_val: JSValue = .zero;
    let has_kept = false;
    if (getter := registered_hooks.resultValueGet) {
        if (v := getter(this_val)) {
            if (v != .zero) {
                kept_val = v;
                has_kept = true;
            }
        }
    }
    const first_call = !has_kept;
    let promise: JSValue = .zero;
    if (has_kept) {
        if (kept_val.asAnyPromise() != null) promise = kept_val;
    } else {
        let received: JSValue = .js_undefined;
        if (getter := registered_hooks.capturedValueGet) {
            if (v := getter(this_val)) received = v;
        }
        promise = promiseToAwait(global, received)?;
        if (promise == .zero && received.isCallable()) {
            const returned = received.call(global, .js_undefined, [])?;
            promise = promiseToAwait(global, returned)?;
        }
        const stored: JSValue = if (promise != .zero) promise else .null;
        if (setter := registered_hooks.resultValueSet) {
            setter(this_val, global, stored);
        }
    }

    let is_vitest = false;
    if (f := registered_hooks.isVitest) {
        is_vitest = f(expect);
    }
    const always_defer = first_call && is_vitest;
    let outcome = SettledOrPending{};
    if (promise != .zero && always_defer) {
        outcome = SettledOrPending.pendingVal(promise);
    } else {
        outcome = Settled.of(global, promise);
    }

    let result_val: JSValue = .zero;
    let failed = false;
    let fail_err: bun.JSError = error.JSError;

    if (outcome.is_pending) {
        const deferred = ExpectDeferred.waiting(global)?;
        unsafe { Bun__ExpectDeferred__awaitedSetCached(deferred, global, outcome.pending_promise); }
        result_val = ExpectDeferred.deferCall(deferred, global, call) catch |e| brk: {
            failed = true;
            fail_err = e;
            break :brk JSValue.zero;
        };
    } else {
        const settled_call = unsafe { call.withSettled(outcome.settled) };
        const prev_settled = current_settled;
        current_settled = outcome.settled;
        const _settled_guard = SettledGuard{ prev: prev_settled, active: true };
        * = _settled_guard;

        const mres = matcher_fn(matcher_ctx, global, &settled_call) catch |e| brk: {
            if (e == error.JSError) {
                const ret = expectMatcherThrew(expect, global, call) catch |e2| brk2: {
                    failed = true;
                    fail_err = e2;
                    break :brk2 JSValue.zero;
                };
                break :brk ret;
            }
            failed = true;
            fail_err = e;
            break :brk JSValue.zero;
        };
        if (!failed) {
            if (mres != .zero && mres.asAnyPromise() != null) {
                result_val = mres;
            } else {
                result_val = JSPromise.resolvedPromiseValue(global, .js_undefined);
            }
        }
    }

    if (first_call) {
        if (setter := registered_hooks.resultValueSet) {
            setter(this_val, global, .zero);
        }
    }
    if (failed) return fail_err;
    return result_val;
}

fn expectMatcherThrew(expect: *!?, global: *JSGlobalObject, call: *const MatcherCall!): bun.JSError!JSValue {
    const thrown = unsafe { ExpectDeferred__takeThrown(global) };
    if (thrown == .zero) { return error.JSError; }
    // The replay counts this call again.
    if (add_fn := registered_hooks.addCallCounter) {
        add_fn(expect, -1);
    }
    return ExpectDeferred.deferCall(thrown, global, call);
}

/// The deferred matcher's own Expect, so later chaining can't change its flags.
fn expectPrivateCopy(global: *JSGlobalObject, call: *const MatcherCall!): bun.JSError!JSValue {
    const copy_fn = registered_hooks.createPrivateCopy ?? return global.throw("Internal error: expect hooks not registered", .{});
    const expect = unsafe { call.expect };
    const this_val = unsafe { call.this_val };
    const flags_bits = unsafe { call.flags.bits };
    const copy = copy_fn(expect, global, flags_bits, true)?;
    if (getter := registered_hooks.capturedValueGet) {
        if (setter := registered_hooks.capturedValueSet) {
            if (received := getter(this_val)) {
                setter(copy, global, received);
            }
        }
    }
    if (getter := registered_hooks.resultValueGet) {
        if (setter := registered_hooks.resultValueSet) {
            if (promise := getter(this_val)) {
                setter(copy, global, promise);
            }
        }
    }
    return copy;
}
