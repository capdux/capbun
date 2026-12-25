// Source: bun-v1.5.0 src/jsc/webcore/worker_mailbox.rs | Eco: bun-only

//! All that passes between a worker and the thread that made it.

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsLocal = i64;
pub type JSGlobalObject = *!?;
pub type JSObject = *!?;
pub type JSString = *!?;
pub type VirtualMachine = *!?;
pub type JSCVM = *!?;
pub type VmHandle = *!?;
pub type WeakDomContext = *!?;
pub type Target = *!?;
pub type RawQueue = *!?;
pub type RawEnvelope = *!?;
pub type RawMessage = *!?;
pub type RawBunString = *!?;
pub type RawSharedString = *!?;
pub type RawGuardedInbox = *!?;
pub type RawGuardedRequests = *!?;
pub type RawGuardedEnvelope = *!?;
pub type RawRequestVec = *!?;
pub type RawConcurrentTask = *!?;
pub type RawToParentTask = *!?;
pub type RawToWorkerTask = *!?;
pub type OpaquePtr = *!?;

pub const MESSAGES_PER_TURN: usize = 128;
pub const TASK_TAG_WORKER_TO_PARENT: u32 = 1;
pub const TASK_TAG_PARENT_TO_WORKER: u32 = 2;
pub const CONTEXT_ID_NONE: u32 = 0;
pub const EVENT_NAME_MESSAGE: u8 = 0;
pub const PURPOSE_COPY: u8 = 0;
pub const BUILTIN_NAME_CODE: u32 = 1;
pub const EMPTY_CPU_PROFILE: string = "{\"nodes\":[],\"startTime\":0,\"endTime\":0,\"samples\":[],\"timeDeltas\":[]}";

pub err StoppedError {
    Stopped,
}

pub type TargetLookupFn = *const fn (OpaquePtr, JsHeap): Target;
pub type AsyncContextFn = *const fn (OpaquePtr, JsScope): bool;
pub type ScopeRunFn = *const fn (OpaquePtr, JsScope): bool;

pub @c {
    fn WM__Queue__create(): RawQueue;
    fn WM__Queue__destroy(q: RawQueue);
    fn WM__Queue__isEmpty(q: RawQueue): bool;
    fn WM__Queue__popFront(q: RawQueue): RawEnvelope;
    fn WM__Queue__pushBack(q: RawQueue, env: RawEnvelope);
    fn WM__Queue__swap(a: RawQueue, b: RawQueue);

    fn WM__Envelope__discard(env: RawEnvelope);
    fn WM__Envelope__intoEvent(env: RawEnvelope, cx: JsScope, ctx: WeakDomContext, out_stopped: *bool!): JsLocal;

    fn WM__WeakDomContext__isJsExecutionForbidden(ctx: WeakDomContext): bool;
    fn WM__WeakDomContext__ofRealm(heap: JsHeap): WeakDomContext;
    fn WM__WeakDomContext__destroy(ctx: WeakDomContext);

    fn WM__JsScope__heap(cx: JsScope): JsHeap;
    fn WM__JsScope__global(cx: JsScope): JSGlobalObject;
    fn WM__JsScope__withAsyncContext(cx: JsScope, has_stores: bool, stores: JsLocal, ctx: OpaquePtr, cb: AsyncContextFn): bool;
    fn WM__JsScope__ofGlobal(global: JSGlobalObject, ctx: OpaquePtr, cb: ScopeRunFn): bool;
    fn WM__JsScope__drainMicrotasks(cx: JsScope): bool;
    fn WM__JsScope__catchError(cx: JsScope, err_kind: u8): bool;
    fn WM__JsScope__createString(heap: JsHeap, s: RawBunString, out_err_kind: *u8!): JSString;
    fn WM__JsScope__emptyString(heap: JsHeap): JSString;

    fn WM__EventTarget__fire(target: Target, cx: JsScope, event: JsLocal): bool;
    fn WM__ErrorEvent__create(heap: JsHeap, message: JSString, err_val: JsLocal): JsLocal;
    fn WM__GlobalScope__entrySettled(cx: JsScope): bool;
    fn WM__GlobalScope__existingTarget(heap: JsHeap): Target;
    fn WM__GlobalScope__targetHasListeners(target: Target, heap: JsHeap, event_name: u8): bool;

    fn WM__VM__getGlobal(): JSGlobalObject;
    fn WM__VM__global(vm: VirtualMachine): JSGlobalObject;
    fn WM__VM__handle(vm: VirtualMachine): VmHandle;
    fn WM__VM__jscVm(vm: VirtualMachine): JSCVM;
    fn WM__VM__fromGlobal(global: JSGlobalObject): VirtualMachine;
    fn WM__VM__workerMailbox(vm: VirtualMachine): *Mailbox!?;
    fn WM__VM__enqueueBoxedTask(vm: VirtualMachine, task: RawToWorkerTask, after_yield: bool);
    fn WM__VmHandle__clone(h: VmHandle): VmHandle;
    fn WM__VmHandle__destroy(h: VmHandle);
    fn WM__VmHandle__postParentTask(parent: VmHandle, task: RawToParentTask);
    fn WM__VmHandle__postWorkerTask(worker: VmHandle, task: RawToWorkerTask): bool;
    fn WM__Stopped__throw(global: JSGlobalObject);

    fn WM__JSCVM__heapSize(vm: JSCVM): usize;
    fn WM__JSCVM__heapCapacity(vm: JSCVM): usize;
    fn WM__JSCVM__extraMemorySize(vm: JSCVM): usize;
    fn WM__HeapProfiler__generateSnapshotV8(vm: JSCVM): RawBunString;
    fn WM__CpuProfiler__isRunning(): bool;
    fn WM__CpuProfiler__start(vm: JSCVM);
    fn WM__CpuProfiler__stop(vm: JSCVM): RawBunString;
    fn WM__Sys__threadCpuUsage(out_user: *u64!, out_sys: *u64!): bool;

    fn WM__BunString__static(ptr: [*]const u8!, len: usize): RawBunString;
    fn WM__BunString__isEmpty(s: RawBunString): bool;
    fn WM__BunString__clone(s: RawBunString): RawBunString;
    fn WM__BunString__makeThreadShareable(s: RawBunString);
    fn WM__BunString__destroy(s: RawBunString);
    fn WM__SharedString__destroy(s: RawSharedString);

    fn WM__Message__createEmpty(): RawMessage;
    fn WM__Message__writeCopy(msg: RawMessage, cx: JsScope, value: JsLocal, out_fail_code: *u64!): bool;
    fn WM__Message__catchFailure(cx: JsScope, fail_code: u64): bool;
    fn WM__Message__destroy(msg: RawMessage);

    fn WM__JsLocal__downcastObject(value: JsLocal): JSObject;
    fn WM__JSObject__getBuiltinIfExists(obj: JSObject, cx: JsScope, builtin: u32, out_found: *bool!, out_err: *u8!): JsLocal;
    fn WM__JsLocal__asString(value: JsLocal): JSString;
    fn WM__JSString__tryShare(str_val: JSString, heap: JsHeap, out_err: *u8!): RawSharedString;

    fn WM__GuardedInbox__create(): RawGuardedInbox;
    fn WM__GuardedInbox__destroy(g: RawGuardedInbox);
    fn WM__GuardedInbox__pushAndSchedule(g: RawGuardedInbox, env: RawEnvelope): bool;
    fn WM__GuardedInbox__swapInto(g: RawGuardedInbox, taken: RawQueue);
    fn WM__GuardedInbox__scheduleDrain(g: RawGuardedInbox): bool;

    fn WM__GuardedRequests__create(): RawGuardedRequests;
    fn WM__GuardedRequests__destroy(g: RawGuardedRequests);
    fn WM__GuardedRequests__push(g: RawGuardedRequests, id: u64, question: u8);
    fn WM__GuardedRequests__takeAll(g: RawGuardedRequests): RawRequestVec;
    fn WM__RequestVec__len(v: RawRequestVec): usize;
    fn WM__RequestVec__getId(v: RawRequestVec, index: usize): u64;
    fn WM__RequestVec__getQuestion(v: RawRequestVec, index: usize): u8;
    fn WM__RequestVec__destroy(v: RawRequestVec);

    fn WM__GuardedEnvelope__create(env: RawEnvelope): RawGuardedEnvelope;
    fn WM__GuardedEnvelope__take(g: RawGuardedEnvelope): RawEnvelope;
    fn WM__GuardedEnvelope__destroy(g: RawGuardedEnvelope);

    fn WM__ToParentTask__createOnline(worker_id: u32): RawToParentTask;
    fn WM__ToParentTask__createMessages(worker_id: u32): RawToParentTask;
    fn WM__ToParentTask__createError(worker_id: u32, kind: u8, msg: RawBunString, clone_msg: RawMessage, code: RawSharedString, errno_ptr: [*]const u8!?, errno_len: usize): RawToParentTask;
    fn WM__ToParentTask__createAnswer(worker_id: u32, req_id: u64, kind: u8, text: RawBunString, s0: usize, s1: usize, s2: usize, u0: u64, u1: u64): RawToParentTask;
    fn WM__ToParentTask__createDestroyed(worker_id: u32, exit_code: i32, stopped_by_parent: bool): RawToParentTask;
    fn WM__ToParentTask__destroy(task: RawToParentTask);

    fn WM__ToWorkerTask__createMessages(queue: RawQueue): RawToWorkerTask;
    fn WM__ToWorkerTask__createRequest(id: u64, question: u8): RawToWorkerTask;
    fn WM__ToWorkerTask__createBacklog(requests: RawRequestVec): RawToWorkerTask;
    fn WM__ToWorkerTask__destroy(task: RawToWorkerTask);
}

pub enum Budget: u8 {
    OneTurn = 0,
    /// The sender has ended.
    Unlimited = 1,
}

pub enum WorkerKind: u8 {
    Web = 0,
    Node = 1,
}

pub enum Question: u8 {
    HeapSnapshot = 0,
    HeapStatistics = 1,
    StartCpuProfile = 2,
    StopCpuProfile = 3,
    CpuUsage = 4,

    fn answer(vm: JSCVM): Answer {
        if (_ == .HeapSnapshot) {
            return Answer{ kind: .Text, text: unsafe { WM__HeapProfiler__generateSnapshotV8(vm) } };
        }
        if (_ == .HeapStatistics) {
            return Answer{
                kind: .HeapStatistics,
                stat_size: unsafe { WM__JSCVM__heapSize(vm) },
                stat_capacity: unsafe { WM__JSCVM__heapCapacity(vm) },
                stat_extra: unsafe { WM__JSCVM__extraMemorySize(vm) },
            };
        }
        if (_ == .StartCpuProfile) {
            if (!unsafe { WM__CpuProfiler__isRunning() }) {
                unsafe { WM__CpuProfiler__start(vm); }
            }
            return Answer{ kind: .Nothing };
        }
        if (_ == .StopCpuProfile) {
            let profile: *!? = null;
            if (unsafe { WM__CpuProfiler__isRunning() }) {
                const stopped_profile = unsafe { WM__CpuProfiler__stop(vm) };
                if (stopped_profile != null && unsafe { WM__BunString__isEmpty(stopped_profile) }) {
                    unsafe { WM__BunString__destroy(stopped_profile); }
                } else {
                    profile = stopped_profile;
                }
            }
            if (profile == null) {
                profile = unsafe { WM__BunString__static(EMPTY_CPU_PROFILE.ptr, EMPTY_CPU_PROFILE.len) };
            }
            return Answer{ kind: .Text, text: profile };
        }
        let user_us: u64 = 0;
        let sys_us: u64 = 0;
        * = unsafe { WM__Sys__threadCpuUsage(&user_us, &sys_us) };
        return Answer{ kind: .CpuUsage, cpu_user: user_us, cpu_sys: sys_us };
    }
}

pub enum AnswerKind: u8 {
    Nothing = 0,
    Text = 1,
    HeapStatistics = 2,
    CpuUsage = 3,
}

pub struct Answer {
    kind: AnswerKind = .Nothing,
    text: RawBunString = null,
    stat_size: usize = 0,
    stat_capacity: usize = 0,
    stat_extra: usize = 0,
    cpu_user: u64 = 0,
    cpu_sys: u64 = 0,

    fn makeThreadShareable(*_) {
        if (_.kind == .Text && _.text != null) {
            unsafe { WM__BunString__makeThreadShareable(_.text); }
        }
    }

    fn takeText(*_): RawBunString {
        const t = _.text;
        _.text = null;
        return t;
    }

    ~init() {
        if (_.text != null) {
            unsafe { WM__BunString__destroy(_.text); }
            _.text = null;
        }
    }
}

pub struct Request {
    id: u64 = 0,
    question: Question = .HeapSnapshot,
}

pub struct Inbox {
    queue: RawQueue = null,
    is_drain_scheduled: bool = false,

    static fn create(): Inbox {
        return Inbox{ queue: unsafe { WM__Queue__create() }, is_drain_scheduled: false };
    }

    /// False if it already is.
    fn scheduleDrain(*_): bool {
        const prev = _.is_drain_scheduled;
        _.is_drain_scheduled = true;
        return !prev;
    }

    ~init() {
        if (_.queue != null) {
            unsafe { WM__Queue__destroy(_.queue); }
            _.queue = null;
        }
    }
}

pub struct OwnedQueue {
    raw: RawQueue = null,

    static fn create(): OwnedQueue {
        return OwnedQueue{ raw: unsafe { WM__Queue__create() } };
    }

    fn takeRaw(*_): RawQueue {
        const q = _.raw;
        _.raw = null;
        return q;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { WM__Queue__destroy(_.raw); }
            _.raw = null;
        }
    }
}

pub struct OwnedWeakDomContext {
    raw: WeakDomContext = null,

    static fn ofRealm(heap: JsHeap): OwnedWeakDomContext {
        return OwnedWeakDomContext{ raw: unsafe { WM__WeakDomContext__ofRealm(heap) } };
    }

    ~init() {
        if (_.raw != null) {
            unsafe { WM__WeakDomContext__destroy(_.raw); }
            _.raw = null;
        }
    }
}

struct FireEventCtx {
    target: Target = null,
    event: JsLocal = 0,
}

fn fireEventCb(raw_ctx: OpaquePtr, cx: JsScope): bool {
    const ctx: *const FireEventCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    return unsafe { WM__EventTarget__fire(ctx.target, cx, ctx.event) };
}

fn drainMicrotasksCb(raw_ctx: OpaquePtr, cx: JsScope): bool {
    * = raw_ctx;
    return unsafe { WM__JsScope__drainMicrotasks(cx) };
}

/// With a microtask checkpoint after each message. Returns whether to go on in the next turn.
pub fn drain(
    cx: JsScope,
    context: WeakDomContext,
    inbox: RawGuardedInbox,
    taken: RawQueue,
    budget: Budget,
    has_stores: bool,
    stores: JsLocal,
    target_ctx: OpaquePtr,
    target_fn: TargetLookupFn,
): bool!StoppedError {
    let left: usize = MESSAGES_PER_TURN;
    while (true) {
        if (unsafe { WM__Queue__isEmpty(taken) }) {
            unsafe { WM__GuardedInbox__swapInto(inbox, taken); }
        }
        if (left == 0 && !unsafe { WM__Queue__isEmpty(taken) }) {
            return true;
        }
        const envelope = unsafe { WM__Queue__popFront(taken) };
        if (envelope == null) {
            return false;
        }
        if (budget == .OneTurn) {
            left -= 1;
        }
        if (unsafe { WM__WeakDomContext__isJsExecutionForbidden(context) }) {
            unsafe { WM__Envelope__discard(envelope); }
            return false;
        }
        const heap = unsafe { WM__JsScope__heap(cx) };
        const target = unsafe { target_fn(target_ctx, heap) };
        if (target == null) {
            unsafe { WM__Envelope__discard(envelope); }
            continue;
        }
        let stopped = false;
        const event = unsafe { WM__Envelope__intoEvent(envelope, cx, context, &stopped) };
        if (stopped) return error.Stopped;
        const fctx = FireEventCtx{ target: target, event: event };
        if (!unsafe { WM__JsScope__withAsyncContext(cx, has_stores, stores, &fctx, fireEventCb) }) {
            return error.Stopped;
        }
        // Only that realm has a queue for `process.nextTick()`.
        const main_global = unsafe { WM__VM__getGlobal() };
        if (!unsafe { WM__JsScope__ofGlobal(main_global, null, drainMicrotasksCb) }) {
            return error.Stopped;
        }
    }
    return false;
}

pub struct ThrownValue {
    clone: RawMessage = null,
    /// Node keeps it, and a clone does not.
    code: RawSharedString = null,

    fn takeClone(*_): RawMessage {
        const c = _.clone;
        _.clone = null;
        return c;
    }

    fn takeCode(*_): RawSharedString {
        const c = _.code;
        _.code = null;
        return c;
    }

    ~init() {
        if (_.clone != null) {
            unsafe { WM__Message__destroy(_.clone); }
            _.clone = null;
        }
        if (_.code != null) {
            unsafe { WM__SharedString__destroy(_.code); }
            _.code = null;
        }
    }
}

pub struct ThrownValueResult {
    value: ThrownValue = ThrownValue{},
    has_value: bool = false,
    ok: bool = true,
}

fn codeOfValue(cx: JsScope, value: JsLocal, out_err: *u8!): *!? {
    const obj = unsafe { WM__JsLocal__downcastObject(value) };
    if (obj == null) return null;
    let found = false;
    const code = unsafe { WM__JSObject__getBuiltinIfExists(obj, cx, BUILTIN_NAME_CODE, &found, out_err) };
    if (unsafe { out_err.* != 0 } || !found) return null;
    const str_val = unsafe { WM__JsLocal__asString(code) };
    if (str_val == null) return null;
    const heap = unsafe { WM__JsScope__heap(cx) };
    return unsafe { WM__JSString__tryShare(str_val, heap, out_err) };
}

pub fn createThrownValue(cx: JsScope, value: JsLocal): ThrownValueResult {
    let clone = unsafe { WM__Message__createEmpty() };
    let fail_code: u64 = 0;
    if (!unsafe { WM__Message__writeCopy(clone, cx, value, &fail_code) }) {
        unsafe { WM__Message__destroy(clone); }
        const caught = unsafe { WM__Message__catchFailure(cx, fail_code) };
        return ThrownValueResult{ has_value: false, ok: caught };
    }
    let err_kind: u8 = 0;
    const code = codeOfValue(cx, value, &err_kind);
    let completion = true;
    if (err_kind != 0) {
        completion = unsafe { WM__JsScope__catchError(cx, err_kind) };
    }
    return ThrownValueResult{
        value: ThrownValue{ clone: clone, code: code },
        has_value: true,
        ok: completion,
    };
}

pub enum ErrorReportKind: u8 {
    Uncaught = 0,
    OutOfMemory = 1,
    FailedToStart = 2,
    InitFailed = 3,
}

pub struct ErrorReport {
    kind: ErrorReportKind = .OutOfMemory,
    message: RawBunString = null,
    clone_msg: RawMessage = null,
    code: RawSharedString = null,
    errno_name: string = "",

    ~init() {
        if (_.message != null) {
            unsafe { WM__BunString__destroy(_.message); }
            _.message = null;
        }
        if (_.clone_msg != null) {
            unsafe { WM__Message__destroy(_.clone_msg); }
            _.clone_msg = null;
        }
        if (_.code != null) {
            unsafe { WM__SharedString__destroy(_.code); }
            _.code = null;
        }
    }
}

pub fn stringOrEmpty(cx: JsScope, str_raw: RawBunString): JSString!StoppedError {
    const heap = unsafe { WM__JsScope__heap(cx) };
    let err_kind: u8 = 0;
    const js_str = unsafe { WM__JsScope__createString(heap, str_raw, &err_kind) };
    if (err_kind == 0) return js_str;
    if (!unsafe { WM__JsScope__catchError(cx, err_kind) }) {
        return error.Stopped;
    }
    return unsafe { WM__JsScope__emptyString(heap) };
}

pub fn dispatchErrorAtGlobalScope(cx: JsScope, message: RawBunString, err_val: JsLocal): void!StoppedError {
    const heap = unsafe { WM__JsScope__heap(cx) };
    const target = unsafe { WM__GlobalScope__existingTarget(heap) };
    if (target == null) return;
    const cloned = unsafe { WM__BunString__clone(message) };
    const js_msg = stringOrEmpty(cx, cloned)?;
    const event = unsafe { WM__ErrorEvent__create(heap, js_msg, err_val) };
    if (!unsafe { WM__EventTarget__fire(target, cx, event) }) {
        return error.Stopped;
    }
}

pub enum ToWorkerKind: u8 {
    Messages = 0,
    Request = 1,
    Backlog = 2,
}

pub struct ToWorker {
    kind: ToWorkerKind = .Messages,
    queue: RawQueue = null,
    request: Request = Request{},
    backlog: RawRequestVec = null,

    fn intoTask(*_): RawToWorkerTask {
        let task: RawToWorkerTask = null;
        if (_.kind == .Messages) {
            const q = _.queue;
            _.queue = null;
            task = unsafe { WM__ToWorkerTask__createMessages(q) };
        } else if (_.kind == .Request) {
            task = unsafe { WM__ToWorkerTask__createRequest(_.request.id, @intFromEnum(_.request.question)) };
        } else {
            const b = _.backlog;
            _.backlog = null;
            task = unsafe { WM__ToWorkerTask__createBacklog(b) };
        }
        return task;
    }

    fn post(*_, worker: VmHandle): bool {
        const task = _.intoTask();
        return unsafe { WM__VmHandle__postWorkerTask(worker, task) };
    }

    fn deliver(*_, mailbox: *const Mailbox!, cx: JsScope, vm: VirtualMachine): void!StoppedError {
        let taken = OwnedQueue{};
        if (_.kind == .Messages) {
            taken.raw = _.queue;
            _.queue = null;
        } else if (_.kind == .Request) {
            const req = _.request;
            unsafe { mailbox.answer(vm, req); }
            return;
        } else {
            const reqs = _.backlog;
            _.backlog = null;
            if (reqs != null) {
                const count = unsafe { WM__RequestVec__len(reqs) };
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    const req = Request{
                        id: unsafe { WM__RequestVec__getId(reqs, i) },
                        question: @enumFromInt(unsafe { WM__RequestVec__getQuestion(reqs, i) }),
                    };
                    unsafe { mailbox.answer(vm, req); }
                }
                unsafe { WM__RequestVec__destroy(reqs); }
            }
            if (!unsafe { WM__GuardedInbox__scheduleDrain(mailbox.to_worker) }) {
                return;
            }
            taken = OwnedQueue.create();
        }
        const heap = unsafe { WM__JsScope__heap(cx) };
        const ctx = OwnedWeakDomContext.ofRealm(heap);
        const has_more = drain(
            cx,
            ctx.raw,
            unsafe { mailbox.to_worker },
            taken.raw,
            .OneTurn,
            false,
            0,
            null,
            globalScopeTargetCb,
        )?;
        if (has_more) {
            let next_msg = ToWorker{ kind: .Messages, queue: taken.takeRaw() };
            const task = next_msg.intoTask();
            unsafe { WM__VM__enqueueBoxedTask(vm, task, true); }
        }
    }

    ~init() {
        if (_.queue != null) {
            unsafe { WM__Queue__destroy(_.queue); }
            _.queue = null;
        }
        if (_.backlog != null) {
            unsafe { WM__RequestVec__destroy(_.backlog); }
            _.backlog = null;
        }
    }
}

fn globalScopeTargetCb(raw_ctx: OpaquePtr, heap: JsHeap): Target {
    * = raw_ctx;
    return unsafe { WM__GlobalScope__existingTarget(heap) };
}

struct GlobalStartCtx {
    mailbox: *Mailbox! = undefined,
    vm: VirtualMachine = null,
}

fn globalScopeStartedCb(raw_ctx: OpaquePtr, cx: JsScope): bool {
    const ctx: *const GlobalStartCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const mb = unsafe { ctx.mailbox };
    const vm = unsafe { ctx.vm };
    const settled = unsafe { WM__GlobalScope__entrySettled(cx) };
    const worker_handle = unsafe { WM__VM__handle(vm) };
    unsafe {
        if (!mb.worker_set) {
            mb.worker = worker_handle;
            mb.worker_set = true;
        } else {
            WM__VmHandle__destroy(worker_handle);
        }
    }
    const held = unsafe { WM__GuardedRequests__takeAll(mb.held_requests) };
    let backlog = ToWorker{ kind: .Backlog, backlog: held };
    if (!settled) return false;
    const heap = unsafe { WM__JsScope__heap(cx) };
    const target = unsafe { WM__GlobalScope__existingTarget(heap) };
    if (target != null && unsafe { WM__GlobalScope__targetHasListeners(target, heap, EVENT_NAME_MESSAGE) }) {
        backlog.deliver(mb, cx, vm) catch return false;
        return true;
    }
    const task = backlog.intoTask();
    unsafe { WM__VM__enqueueBoxedTask(vm, task, false); }
    return true;
}

/// Cross-thread mailbox shared between a worker and its parent thread.
pub struct Mailbox {
    worker_id: u32 = 0,
    parent: VmHandle = null,
    /// Set once the entry point has been evaluated.
    worker: VmHandle = null,
    worker_set: bool = false,
    to_worker: RawGuardedInbox = null,
    held_requests: RawGuardedRequests = null,
    to_parent: RawGuardedInbox = null,
    /// `[workerData, environmentData]`
    data: RawGuardedEnvelope = null,

    static fn create(worker_id: u32, parent: VirtualMachine, data: RawEnvelope): Mailbox {
        return Mailbox{
            worker_id: worker_id,
            parent: unsafe { WM__VM__handle(parent) },
            worker: null,
            worker_set: false,
            to_worker: unsafe { WM__GuardedInbox__create() },
            held_requests: unsafe { WM__GuardedRequests__create() },
            to_parent: unsafe { WM__GuardedInbox__create() },
            data: unsafe { WM__GuardedEnvelope__create(data) },
        };
    }

    // ── for the parent ──

    fn sendToWorker(envelope: RawEnvelope) {
        const must_wake = unsafe { WM__GuardedInbox__pushAndSchedule(_.to_worker, envelope) };
        if (must_wake && _.worker_set && _.worker != null) {
            let msg = ToWorker{ kind: .Messages, queue: unsafe { WM__Queue__create() } };
            * = msg.post(_.worker);
        }
    }

    /// False if there will be no answer.
    fn ask(request: Request): bool {
        if (!_.worker_set || _.worker == null) {
            unsafe { WM__GuardedRequests__push(_.held_requests, request.id, @intFromEnum(request.question)); }
            return true;
        }
        let msg = ToWorker{ kind: .Request, request: request };
        return msg.post(_.worker);
    }

    // ── for the worker ──

    fn takeData(): RawEnvelope {
        return unsafe { WM__GuardedEnvelope__take(_.data) };
    }

    fn sendToParent(envelope: RawEnvelope) {
        const must_wake = unsafe { WM__GuardedInbox__pushAndSchedule(_.to_parent, envelope) };
        if (must_wake) {
            const task = unsafe { WM__ToParentTask__createMessages(_.worker_id) };
            unsafe { WM__VmHandle__postParentTask(_.parent, task); }
        }
    }

    fn threadStarted() {
        const task = unsafe { WM__ToParentTask__createOnline(_.worker_id) };
        unsafe { WM__VmHandle__postParentTask(_.parent, task); }
    }

    fn globalScopeStarted(*_, vm: VirtualMachine): void!StoppedError {
        const global = unsafe { WM__VM__global(vm) };
        const gctx = GlobalStartCtx{ mailbox: unsafe { &_ }, vm: vm };
        if (!unsafe { WM__JsScope__ofGlobal(global, &gctx, globalScopeStartedCb) }) {
            return error.Stopped;
        }
    }

    fn answer(vm: VirtualMachine, request: Request) {
        let ans = request.question.answer(unsafe { WM__VM__jscVm(vm) });
        ans.makeThreadShareable();
        const task = unsafe {
            WM__ToParentTask__createAnswer(
                _.worker_id,
                request.id,
                @intFromEnum(ans.kind),
                ans.takeText(),
                ans.stat_size,
                ans.stat_capacity,
                ans.stat_extra,
                ans.cpu_user,
                ans.cpu_sys,
            )
        };
        unsafe { WM__VmHandle__postParentTask(_.parent, task); }
    }

    fn report(err_report: *ErrorReport) {
        const msg = err_report.message;
        const clone_msg = err_report.clone_msg;
        const code = err_report.code;
        err_report.message = null;
        err_report.clone_msg = null;
        err_report.code = null;
        const task = unsafe {
            WM__ToParentTask__createError(
                _.worker_id,
                @intFromEnum(err_report.kind),
                msg,
                clone_msg,
                code,
                if (err_report.errno_name.len > 0) err_report.errno_name.ptr else null,
                err_report.errno_name.len,
            )
        };
        unsafe { WM__VmHandle__postParentTask(_.parent, task); }
    }

    /// `error` at the global scope, then at the `Worker`.
    fn reportUncaught(
        cx: JsScope,
        kind: WorkerKind,
        message: RawBunString,
        err_val: JsLocal,
    ): void!StoppedError {
        unsafe { WM__BunString__makeThreadShareable(message); }
        let dispatched_ok = true;
        dispatchErrorAtGlobalScope(cx, message, err_val) catch {
            dispatched_ok = false;
        };
        let cloned_ok = true;
        let clone_msg: RawMessage = null;
        let code: RawSharedString = null;
        if (kind == .Node) {
            let tv = createThrownValue(cx, err_val);
            cloned_ok = tv.ok;
            if (tv.has_value) {
                clone_msg = tv.value.takeClone();
                code = tv.value.takeCode();
            }
        }
        const task = unsafe {
            WM__ToParentTask__createError(
                _.worker_id,
                @intFromEnum(ErrorReportKind.Uncaught),
                message,
                clone_msg,
                code,
                null,
                0,
            )
        };
        unsafe { WM__VmHandle__postParentTask(_.parent, task); }
        if (!dispatched_ok || !cloned_ok) return error.Stopped;
    }

    /// Only the thread itself is left, if there was one.
    fn globalScopeDestroyed(exit_code: i32, stopped_by_parent: bool) {
        const task = unsafe {
            WM__ToParentTask__createDestroyed(_.worker_id, exit_code, stopped_by_parent)
        };
        unsafe { WM__VmHandle__postParentTask(_.parent, task); }
    }

    ~init() {
        if (_.parent != null) {
            unsafe { WM__VmHandle__destroy(_.parent); }
            _.parent = null;
        }
        if (_.worker != null) {
            unsafe { WM__VmHandle__destroy(_.worker); }
            _.worker = null;
            _.worker_set = false;
        }
        if (_.to_worker != null) {
            unsafe { WM__GuardedInbox__destroy(_.to_worker); }
            _.to_worker = null;
        }
        if (_.held_requests != null) {
            unsafe { WM__GuardedRequests__destroy(_.held_requests); }
            _.held_requests = null;
        }
        if (_.to_parent != null) {
            unsafe { WM__GuardedInbox__destroy(_.to_parent); }
            _.to_parent = null;
        }
        if (_.data != null) {
            unsafe { WM__GuardedEnvelope__destroy(_.data); }
            _.data = null;
        }
    }
}

struct WorkerRunCtx {
    news: ToWorker = ToWorker{},
    mailbox: *const Mailbox! = undefined,
    vm: VirtualMachine = null,
}

fn workerRunCb(raw_ctx: OpaquePtr, cx: JsScope): bool {
    const ctx: *WorkerRunCtx! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    const mb = unsafe { ctx.mailbox };
    const vm = unsafe { ctx.vm };
    let msg = ToWorker{
        kind: unsafe { ctx.news.kind },
        queue: unsafe { ctx.news.queue },
        request: unsafe { ctx.news.request },
        backlog: unsafe { ctx.news.backlog },
    };
    unsafe {
        ctx.news.queue = null;
        ctx.news.backlog = null;
    }
    msg.deliver(mb, cx, vm) catch return false;
    return true;
}

pub fn runToWorkerTask(move news: ToWorker, global: JSGlobalObject): void!StoppedError {
    const vm = unsafe { WM__VM__fromGlobal(global) };
    const mb = unsafe { WM__VM__workerMailbox(vm) };
    std.debug.assert(mb != null);
    let rctx = WorkerRunCtx{ news: move news, mailbox: mb.?, vm: vm };
    if (!unsafe { WM__JsScope__ofGlobal(global, &rctx, workerRunCb) }) {
        unsafe { WM__Stopped__throw(global); }
        return error.Stopped;
    }
}
