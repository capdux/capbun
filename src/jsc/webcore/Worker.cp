// Source: bun-v1.5.0 src/jsc/webcore/Worker.rs | Eco: bun-only

//! https://html.spec.whatwg.org/multipage/workers.html#dedicated-workers-and-the-worker-interface

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = i64;
pub type JsValue = i64;
pub type JsEvent = *!?;
pub type JsObject = *!?;
pub type JsString = *!?;
pub type JsStructure = *!?;
pub type JsNewTarget = *!?;
pub type EventTargetHandle = *!?;
pub type OwnerContextHandle = *!?;
pub type WeakDomContextHandle = *!?;
pub type JsRefHandle = *!?;
pub type SharedStringHandle = *!?;
pub type BunStringHandle = *!?;
pub type WorkerThreadHandle = *!?;
pub type QueueHandle = *!?;
pub type OrderedPromisesHandle = *!?;
pub type EnvelopeHandle = *!?;
pub type MarkedListHandle = *!?;
pub type TransferListHandle = *!?;
pub type RequestedOptionsHandle = *!?;
pub type ProcessEnvHandle = *!?;
pub type MailboxHandle = *!?;
pub type StrongWorkerHandle = *!?;
pub type WorkerObject = *!?;
pub type VmHandle = *!?;
pub type CloneHandle = *!?;
pub type PromiseStrongHandle = *!?;
pub type ToParentTaskHandle = *!?;

pub const JS_UNDEFINED: JsLocal = 0;
pub const JS_NULL: JsLocal = 1;

pub const EVENT_NAME_OPEN: u8 = 0;
pub const EVENT_NAME_MESSAGE: u8 = 1;
pub const EVENT_NAME_MESSAGE_ERROR: u8 = 2;
pub const EVENT_NAME_ERROR: u8 = 3;
pub const EVENT_NAME_CLOSE: u8 = 4;

pub const ERR_WORKER_INVALID_EXEC_ARGV: u16 = 1;
pub const ERR_WORKER_NOT_RUNNING: u16 = 2;
pub const ERR_WORKER_INIT_FAILED: u16 = 3;

pub const CODE_GEN_STRICT: u8 = 2;
pub const DISALLOW_CODEGEN_FLAG: []const u8 = "--disallow-code-generation-from-strings";

/// Rejects process-wide `--disallow-code-generation-from-strings[=...]` in Worker `execArgv`
/// (which must throw `ERR_WORKER_INVALID_EXEC_ARGV`).
pub fn isDisallowedWorkerExecArgv(arg: []const u8): bool {
    if (arg.len < DISALLOW_CODEGEN_FLAG.len) return false;
    let i: usize = 0;
    while (i < DISALLOW_CODEGEN_FLAG.len) : (i += 1) {
        if (arg[i] != DISALLOW_CODEGEN_FLAG[i]) return false;
    }
    return arg.len == DISALLOW_CODEGEN_FLAG.len || arg[DISALLOW_CODEGEN_FLAG.len] == '=';
}

pub const EMPTY_CPU_PROFILE: []const u8 = "{\"nodes\":[],\"startTime\":0,\"endTime\":0}";
pub const FAILED_TO_START_MSG: []const u8 = "Failed to spawn worker thread";

pub enum WorkerKind: u8 {
    Web = 0,
    Node = 1,
}

pub enum ThreadStateKind: u8 {
    Released = 0,
    Running = 1,
    Closing = 2,
}

pub enum QuestionKind: u8 {
    HeapSnapshot = 0,
    HeapStatistics = 1,
    StartCpuProfile = 2,
    StopCpuProfile = 3,
    CpuUsage = 4,
}

pub enum AnswerKind: u8 {
    Nothing = 0,
    Text = 1,
    HeapStatistics = 2,
    CpuUsage = 3,
}

pub enum ErrorReportKind: u8 {
    Uncaught = 0,
    OutOfMemory = 1,
    FailedToStart = 2,
    InitFailed = 3,
}

pub enum Budget: u8 {
    OneTurn = 0,
    Unlimited = 1,
}

pub enum ToParentKind: u8 {
    Messages = 0,
    Online = 1,
    Error = 2,
    Answer = 3,
    Destroyed = 4,
}

pub enum StartErrorKind: u8 {
    None = 0,
    InvalidExecArgv = 1,
    Other = 2,
}

pub err WorkerError {
    Thrown,
    Stopped,
    AllocError,
    InvalidArgType,
    CodeGenFromStrings,
    InvalidFileUrl,
    StartFailed,
}

@c pub struct WorkerHeapStatistics {
    total_heap_size: f64 = 0.0,
    total_heap_size_executable: f64 = 0.0,
    total_physical_size: f64 = 0.0,
    total_available_size: f64 = 0.0,
    used_heap_size: f64 = 0.0,
    heap_size_limit: f64 = 0.0,
    malloced_memory: f64 = 0.0,
    peak_malloced_memory: f64 = 0.0,
    does_zap_garbage: bool = false,
    number_of_native_contexts: f64 = 1.0,
    number_of_detached_contexts: f64 = 0.0,
    total_global_handles_size: f64 = 8192.0,
    used_global_handles_size: f64 = 2208.0,
    external_memory: f64 = 0.0,
    total_allocated_bytes: f64 = 0.0,
}

@c pub struct ThreadCpuUsage {
    user: f64 = 0.0,
    system: f64 = 0.0,
}

pub @c {
    // ── Worker object & thread FFI ──
    fn WK__Worker__payload(obj: WorkerObject): *Worker!;
    fn WK__Worker__base(obj: WorkerObject): EventTargetHandle;
    fn WK__Worker__asyncContext(obj: WorkerObject, heap: JsHeap, out_has: *bool!): JsLocal;
    fn WK__Worker__setAsyncContext(obj: WorkerObject, heap: JsHeap, stores: JsLocal);
    fn WK__Worker__setJsRefWeak(obj: WorkerObject);
    fn WK__Worker__asValue(obj: WorkerObject): JsLocal;
    fn WK__StrongWorker__payload(strong: StrongWorkerHandle): *Worker!;
    fn WK__StrongWorker__release(strong: StrongWorkerHandle);

    fn WK__Thread__requestTermination(thread: WorkerThreadHandle);
    fn WK__Thread__setRef(thread: WorkerThreadHandle, keeps_alive: bool);
    fn WK__Thread__sendToWorker(thread: WorkerThreadHandle, envelope: EnvelopeHandle);
    fn WK__Thread__ask(thread: WorkerThreadHandle, req_id: u64, question: QuestionKind): bool;
    fn WK__Thread__release(thread: WorkerThreadHandle, vm: VmHandle);
    fn WK__Thread__drainToParent(
        thread: WorkerThreadHandle,
        cx: JsScope,
        ctx: OwnerContextHandle,
        taken: QueueHandle,
        budget: Budget,
        stores: JsLocal,
        has_stores: bool,
        target: EventTargetHandle,
        dispatches_events: bool,
        out_has_more: *bool!,
    ): u8;
    fn WK__WebWorker__threadIdFor(id: u32): f64;
    fn WK__WebWorker__create(
        vm: VmHandle,
        id: u32,
        specifier: BunStringHandle,
        requested: RequestedOptionsHandle,
        env: ProcessEnvHandle,
        mailbox: MailboxHandle,
        kind: WorkerKind,
        out_thread: *WorkerThreadHandle!,
        out_err_kind: *StartErrorKind!,
        out_err_msg: *BunStringHandle!,
    ): bool;

    // ── OwnerContext / JsRef / Queue / OrderedPromises ──
    fn WK__OwnerContext__enterScope(ctx: OwnerContextHandle): JsScope;
    fn WK__OwnerContext__exitScope(ctx: OwnerContextHandle, cx: JsScope);
    fn WK__OwnerContext__isJsExecutionForbidden(ctx: OwnerContextHandle): bool;
    fn WK__OwnerContext__release(ctx: OwnerContextHandle);

    fn WK__WeakDomContext__current(heap: JsHeap): WeakDomContextHandle;
    fn WK__WeakDomContext__isStopped(ctx: WeakDomContextHandle): bool;
    fn WK__WeakDomContext__hasStoppedActiveObjects(ctx: WeakDomContextHandle): bool;
    fn WK__WeakDomContext__generateId(): u32;
    fn WK__WeakDomContext__createWorkerObject(
        heap: JsHeap,
        structure: JsStructure,
        context: WeakDomContextHandle,
        id: u32,
        kind: WorkerKind,
        name: SharedStringHandle,
        thread: WorkerThreadHandle,
        vm: VmHandle,
    ): WorkerObject;

    fn WK__JsRef__tryGetWrapper(ref_handle: JsRefHandle, heap: JsHeap): WorkerObject;
    fn WK__JsRef__keepObjectIf(ref_handle: JsRefHandle, keep: bool);
    fn WK__JsRef__downgrade(ref_handle: JsRefHandle);
    fn WK__JsRef__release(ref_handle: JsRefHandle);

    fn WK__Queue__clear(q: QueueHandle);
    fn WK__Queue__release(q: QueueHandle);

    fn WK__Ordered__push(o: OrderedPromisesHandle, id: u64, promise: PromiseStrongHandle);
    fn WK__Ordered__remove(o: OrderedPromisesHandle, id: u64): PromiseStrongHandle;
    fn WK__Ordered__takeAll(o: OrderedPromisesHandle): OrderedPromisesHandle;
    fn WK__Ordered__isEmpty(o: OrderedPromisesHandle): bool;
    fn WK__Ordered__popNext(o: OrderedPromisesHandle): PromiseStrongHandle;
    fn WK__Ordered__release(o: OrderedPromisesHandle);

    // ── Promises & Values ──
    fn WK__PromiseStrong__init(global: JsGlobalObject, out_val: *JsValue!): PromiseStrongHandle;
    fn WK__PromiseStrong__settle(
        promise: PromiseStrongHandle,
        global: JsGlobalObject,
        is_ok: bool,
        val: JsValue,
    ): u8;
    fn WK__PromiseStrong__reject(
        promise: PromiseStrongHandle,
        global: JsGlobalObject,
        err_val: JsValue,
    ): u8;
    fn WK__PromiseStrong__release(promise: PromiseStrongHandle);
    fn WK__Promise__resolved(global: JsGlobalObject, val: JsLocal): JsValue;
    fn WK__Promise__rejected(global: JsGlobalObject, err_val: JsValue): JsValue;

    // ── EventTarget & Events ──
    fn WK__EventTarget__downcastWorker(target: EventTargetHandle): WorkerObject;
    fn WK__EventTarget__hasListeners(target: EventTargetHandle, heap: JsHeap, event_name: u8): bool;
    fn WK__EventTarget__fire(target: EventTargetHandle, cx: JsScope, event: JsEvent): u8;
    fn WK__EventTarget__dispatch(target: EventTargetHandle, cx: JsScope, event: JsEvent): u8;
    fn WK__EventTarget__eventHandler(target: EventTargetHandle, heap: JsHeap, event_name: u8): JsLocal;
    fn WK__EventTarget__setEventHandler(
        target: EventTargetHandle,
        heap: JsHeap,
        event_name: u8,
        value: JsLocal,
    ): u8;
    fn WK__Event__create(heap: JsHeap, event_name: u8): JsEvent;
    fn WK__ErrorEvent__create(heap: JsHeap, message: JsString, err_val: JsLocal): JsEvent;
    fn WK__CloseEvent__create(
        heap: JsHeap,
        was_clean: bool,
        code: u16,
        reason: JsString,
    ): JsEvent;

    // ── Scope / Heap / Errors / Strings ──
    fn WK__JsScope__heap(cx: JsScope): JsHeap;
    fn WK__JsScope__global(cx: JsScope): JsGlobalObject;
    fn WK__JsScope__defaultRealm(cx: JsScope): JsScope;
    fn WK__JsScope__enterFromGlobal(global: JsGlobalObject): JsScope;
    fn WK__JsScope__exitFromGlobal(cx: JsScope);
    fn WK__JsScope__withAsyncContextDispatch(
        cx: JsScope,
        stores: JsLocal,
        has_stores: bool,
        target: EventTargetHandle,
        event: JsEvent,
    ): u8;
    fn WK__JsScope__withAsyncContextFire(
        cx: JsScope,
        stores: JsLocal,
        has_stores: bool,
        target: EventTargetHandle,
        event: JsEvent,
    ): u8;
    fn WK__JsScope__validateObject(cx: JsScope, val: JsLocal, name: [*:0]const u8!): u8;
    fn WK__JsScope__getNamed(
        cx: JsScope,
        obj: JsLocal,
        key_ptr: [*]const u8!,
        key_len: usize,
        out_val: *JsLocal!,
    ): u8;
    fn WK__JsScope__throwInvalidArgType(
        cx: JsScope,
        arg_name: [*:0]const u8!,
        expected: [*:0]const u8!,
        actual: JsLocal,
    );
    fn WK__JsScope__takeTermination(cx: JsScope): u8;
    fn WK__JsScope__emitWorkerEvent(cx: JsScope, announced: JsLocal): u8;
    fn WK__JsScope__readFilename(cx: JsScope, val: JsLocal, out_str: *BunStringHandle!): u8;
    fn WK__JsHeap__checkTermination(heap: JsHeap): u8;
    fn WK__JsHeap__asyncLocalStores(heap: JsHeap, out_has: *bool!): JsLocal;
    fn WK__JsHeap__createStringFromBun(heap: JsHeap, s: BunStringHandle, out_val: *JsLocal!): u8;
    fn WK__JsHeap__createLatin1String(heap: JsHeap, ptr: [*]const u8!, len: usize): JsString;
    fn WK__JsHeap__emptyString(heap: JsHeap): JsString;
    fn WK__JsHeap__adoptSharedString(heap: JsHeap, s: SharedStringHandle): JsLocal;
    fn WK__JsHeap__createHeapStatsJs(
        heap: JsHeap,
        stats: *const WorkerHeapStatistics!,
        out_val: *JsLocal!,
    ): u8;
    fn WK__JsHeap__createCpuUsageJs(
        heap: JsHeap,
        usage: *const ThreadCpuUsage!,
        out_val: *JsLocal!,
    ): u8;
    fn WK__JsHeap__createErrorForLimit(heap: JsHeap): JsLocal;
    fn WK__JsHeap__createOomMessage(heap: JsHeap): BunStringHandle;
    fn WK__JsHeap__createTypeError(global: JsGlobalObject, ptr: [*]const u8!, len: usize): JsLocal;
    fn WK__JsHeap__createInitFailedError(global: JsGlobalObject, reason: BunStringHandle): JsLocal;
    fn WK__JsHeap__formatInitFailed(reason: BunStringHandle): BunStringHandle;
    fn WK__JsHeap__stringOrEmpty(cx: JsScope, s: BunStringHandle, out_str: *JsString!): u8;
    fn WK__JsHeap__throwCodeGenFromStrings(heap: JsHeap);
    fn WK__JsHeap__throwInvalidFileUrl(heap: JsHeap, specifier: BunStringHandle);
    fn WK__JsHeap__throwStartError(heap: JsHeap, kind: StartErrorKind, msg: BunStringHandle);
    fn WK__JsHeap__throwAllocError(heap: JsHeap);
    fn WK__JsHeap__throwStopped(global: JsGlobalObject);
    fn WK__JsHeap__createNotRunningError(global: JsGlobalObject): JsValue;
    fn WK__JsHeap__newLocal(heap: JsHeap, val: JsValue): JsLocal;
    fn WK__JsHeap__defineErrorCode(heap: JsHeap, obj: JsLocal, code: SharedStringHandle);
    fn WK__JsLocal__isUndefined(val: JsLocal): bool;
    fn WK__JsLocal__isUndefinedOrNull(val: JsLocal): bool;
    fn WK__JsLocal__isBoolean(val: JsLocal): bool;
    fn WK__JsLocal__toJsValue(val: JsLocal): JsValue;

    // ── Clone / Envelope / TransferList / Options / VM ──
    fn WK__Clone__consume(
        clone: CloneHandle,
        cx: JsScope,
        out_val: *JsLocal!,
        out_ok: *bool!,
    ): u8;
    fn WK__Clone__release(clone: CloneHandle);
    fn WK__MarkedList__begin(): MarkedListHandle;
    fn WK__MarkedList__end(list: MarkedListHandle);
    fn WK__TransferList__readForWorker(cx: JsScope, options: JsLocal, list: MarkedListHandle): u8;
    fn WK__TransferList__unlessEmpty(list: MarkedListHandle): TransferListHandle;
    fn WK__Envelope__new(
        cx: JsScope,
        message: JsLocal,
        list: TransferListHandle,
        out_env: *EnvelopeHandle!,
    ): u8;
    fn WK__Envelope__discard(env: EnvelopeHandle);
    fn WK__Requested__readAndPrepare(
        cx: JsScope,
        new_target: JsNewTarget,
        options: JsLocal,
        context: WeakDomContextHandle,
        list: MarkedListHandle,
        out_req: *RequestedOptionsHandle!,
        out_struct: *JsStructure!,
        out_env: *ProcessEnvHandle!,
        out_data: *EnvelopeHandle!,
    ): u8;
    fn WK__Requested__convertPreloads(req: RequestedOptionsHandle, heap: JsHeap): u8;
    fn WK__Requested__cloneName(req: RequestedOptionsHandle): SharedStringHandle;
    fn WK__Requested__release(req: RequestedOptionsHandle);
    fn WK__ProcessEnv__release(env: ProcessEnvHandle);
    fn WK__Mailbox__new(id: u32, vm: VmHandle, data: EnvelopeHandle): MailboxHandle;

    fn WK__BunString__startsWithAscii(s: BunStringHandle, ptr: [*]const u8!, len: usize): bool;
    fn WK__BunString__convertFileUrl(s: *BunStringHandle!): bool;
    fn WK__BunString__release(s: BunStringHandle);
    fn WK__SharedString__clone(s: SharedStringHandle): SharedStringHandle;
    fn WK__SharedString__release(s: SharedStringHandle);
    fn WK__CodeGen__flags(): u8;

    fn WK__VM__get(): VmHandle;
    fn WK__VM__fromGlobal(global: JsGlobalObject): VmHandle;
    fn WK__VM__scriptAllowed(vm: VmHandle): bool;
    fn WK__VM__lookupChildWorker(vm: VmHandle, worker_id: u32): StrongWorkerHandle;
    fn WK__VM__enqueueToParentAfterYield(vm: VmHandle, task: ToParentTaskHandle);
    fn WK__ToParentTask__release(task: ToParentTaskHandle);
}

/// RAII scope guard for `OwnerContext::with_scope`.
pub struct WorkerScopeGuard {
    context: OwnerContextHandle = null,
    cx: JsScope = null,

    static fn enter(context: OwnerContextHandle): WorkerScopeGuard {
        const cx = unsafe { WK__OwnerContext__enterScope(context) };
        return WorkerScopeGuard{ context: context, cx: cx };
    }

    fn scope(): JsScope {
        return _.cx;
    }

    ~init() {
        if (_.cx != null) {
            unsafe { WK__OwnerContext__exitScope(_.context, _.cx); }
            _.cx = null;
        }
    }
}

/// RAII scope guard for `JsScope::of(global)`.
pub struct GlobalScopeGuard {
    cx: JsScope = null,

    static fn enter(global: JsGlobalObject): GlobalScopeGuard {
        return GlobalScopeGuard{ cx: unsafe { WK__JsScope__enterFromGlobal(global) } };
    }

    fn scope(): JsScope {
        return _.cx;
    }

    ~init() {
        if (_.cx != null) {
            unsafe { WK__JsScope__exitFromGlobal(_.cx); }
            _.cx = null;
        }
    }
}

/// RAII guard for `MarkedList::scope`.
pub struct WorkerMarkedListGuard {
    list: MarkedListHandle = null,

    static fn begin(): WorkerMarkedListGuard {
        return WorkerMarkedListGuard{ list: unsafe { WK__MarkedList__begin() } };
    }

    fn raw(): MarkedListHandle {
        return _.list;
    }

    ~init() {
        if (_.list != null) {
            unsafe { WK__MarkedList__end(_.list); }
            _.list = null;
        }
    }
}

/// RAII guard for `BunStringHandle`.
pub struct BunStringGuard {
    raw: BunStringHandle = null,

    static fn wrap(raw: BunStringHandle): BunStringGuard {
        return BunStringGuard{ raw: raw };
    }

    fn handle(): BunStringHandle {
        return _.raw;
    }

    fn take(*_): BunStringHandle {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { WK__BunString__release(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII guard for `EnvelopeHandle`.
pub struct WorkerEnvelopeGuard {
    raw: EnvelopeHandle = null,

    static fn wrap(raw: EnvelopeHandle): WorkerEnvelopeGuard {
        return WorkerEnvelopeGuard{ raw: raw };
    }

    fn take(*_): EnvelopeHandle {
        const h = _.raw;
        _.raw = null;
        return h;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { WK__Envelope__discard(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII guard for `RequestedOptionsHandle` and `ProcessEnvHandle`.
pub struct WorkerLaunchGuard {
    requested: RequestedOptionsHandle = null,
    env: ProcessEnvHandle = null,

    fn takeEnv(*_): ProcessEnvHandle {
        const e = _.env;
        _.env = null;
        return e;
    }

    ~init() {
        if (_.env != null) {
            unsafe { WK__ProcessEnv__release(_.env); }
            _.env = null;
        }
        if (_.requested != null) {
            unsafe { WK__Requested__release(_.requested); }
            _.requested = null;
        }
    }
}

/// What the JS object holds (`Rc<Worker>`).
pub struct WorkerRef {
    strong: StrongWorkerHandle = null,

    static fn wrap(strong: StrongWorkerHandle): WorkerRef {
        return WorkerRef{ strong: strong };
    }

    fn payload(): *Worker! {
        return unsafe { WK__StrongWorker__payload(_.strong) };
    }

    ~init() {
        if (_.strong != null) {
            unsafe { WK__StrongWorker__release(_.strong); }
            _.strong = null;
        }
    }
}

/// Response from a worker thread to an inspector/diagnostic `Question`.
pub struct Answer {
    kind: AnswerKind = .Nothing,
    text: BunStringHandle = null,
    heap_size: usize = 0,
    heap_capacity: usize = 0,
    heap_extra: usize = 0,
    cpu_user: u64 = 0,
    cpu_system: u64 = 0,

    fn intoJs(*_, heap: JsHeap): JsLocal!WorkerError {
        if (_.kind == .Nothing) {
            return JS_UNDEFINED;
        }
        if (_.kind == .Text) {
            const s = _.text;
            _.text = null;
            let out_val: JsLocal = JS_UNDEFINED;
            const rc = unsafe { WK__JsHeap__createStringFromBun(heap, s, &out_val) };
            if (rc != 0) return error.Thrown;
            return out_val;
        }
        if (_.kind == .HeapStatistics) {
            const size_f = f64(_.heap_size);
            const cap_f = f64(_.heap_capacity);
            const avail = if (_.heap_capacity > _.heap_size) _.heap_capacity - _.heap_size else 0;
            const stats = WorkerHeapStatistics{
                total_heap_size: size_f,
                total_heap_size_executable: size_f / 2.0,
                total_physical_size: cap_f,
                total_available_size: f64(avail),
                used_heap_size: size_f,
                heap_size_limit: cap_f * 10.0,
                malloced_memory: size_f,
                peak_malloced_memory: cap_f,
                does_zap_garbage: false,
                number_of_native_contexts: 1.0,
                number_of_detached_contexts: 0.0,
                total_global_handles_size: 8192.0,
                used_global_handles_size: 2208.0,
                external_memory: f64(_.heap_extra),
                total_allocated_bytes: size_f,
            };
            let out_val: JsLocal = JS_UNDEFINED;
            const rc = unsafe { WK__JsHeap__createHeapStatsJs(heap, &stats, &out_val) };
            if (rc != 0) return error.Thrown;
            return out_val;
        }
        const usage = ThreadCpuUsage{
            user: f64(_.cpu_user),
            system: f64(_.cpu_system),
        };
        let out_val: JsLocal = JS_UNDEFINED;
        const rc = unsafe { WK__JsHeap__createCpuUsageJs(heap, &usage, &out_val) };
        if (rc != 0) return error.Thrown;
        return out_val;
    }

    ~init() {
        if (_.text != null) {
            unsafe { WK__BunString__release(_.text); }
            _.text = null;
        }
    }
}

/// Structured-cloned thrown value from a worker thread.
pub struct ThrownValue {
    clone: CloneHandle = null,
    code: SharedStringHandle = null,

    fn intoJs(*_, cx: JsScope, out_val: *JsLocal!): bool!WorkerError {
        const c = _.clone;
        _.clone = null;
        let ok = false;
        const rc = unsafe { WK__Clone__consume(c, cx, out_val, &ok) };
        if (rc != 0) return error.Stopped;
        if (!ok) return false;
        if (_.code != null) {
            const heap = unsafe { WK__JsScope__heap(cx) };
            const code_str = _.code;
            _.code = null;
            unsafe { WK__JsHeap__defineErrorCode(heap, out_val.*, code_str); }
        }
        return true;
    }

    ~init() {
        if (_.clone != null) {
            unsafe { WK__Clone__release(_.clone); }
            _.clone = null;
        }
        if (_.code != null) {
            unsafe { WK__SharedString__release(_.code); }
            _.code = null;
        }
    }
}

/// Error reported by a worker thread; Node gets an error object, Web gets a message.
pub struct ErrorReport {
    kind: ErrorReportKind = .FailedToStart,
    message: BunStringHandle = null,
    thrown_clone: CloneHandle = null,
    thrown_code: SharedStringHandle = null,

    fn intoEvent(*_, cx: JsScope, worker_kind: WorkerKind): JsEvent!WorkerError {
        const heap = unsafe { WK__JsScope__heap(cx) };
        const global = unsafe { WK__JsScope__global(cx) };
        const is_node = worker_kind == .Node;

        let has_error_obj = false;
        let err_val: JsLocal = JS_NULL;
        let msg_bun: BunStringHandle = null;

        if (_.kind == .Uncaught) {
            if (_.thrown_clone != null) {
                let tv = ThrownValue{ clone: _.thrown_clone, code: _.thrown_code };
                _.thrown_clone = null;
                _.thrown_code = null;
                let consumed: JsLocal = JS_NULL;
                const ok = tv.intoJs(cx, &consumed)?;
                if (ok) {
                    has_error_obj = true;
                    err_val = consumed;
                }
            }
            if (!has_error_obj) {
                msg_bun = _.message;
                _.message = null;
            }
        } else if (_.kind == .OutOfMemory) {
            if (is_node) {
                has_error_obj = true;
                err_val = unsafe { WK__JsHeap__createErrorForLimit(heap) };
            } else {
                msg_bun = unsafe { WK__JsHeap__createOomMessage(heap) };
            }
        } else if (_.kind == .FailedToStart) {
            if (is_node) {
                has_error_obj = true;
                err_val = unsafe {
                    WK__JsHeap__createTypeError(global, FAILED_TO_START_MSG.ptr, FAILED_TO_START_MSG.len)
                };
            } else {
                const web_msg = "TypeError: Failed to spawn worker thread";
                const js_msg = unsafe { WK__JsHeap__createLatin1String(heap, web_msg.ptr, web_msg.len) };
                return unsafe { WK__ErrorEvent__create(heap, js_msg, JS_NULL) };
            }
        } else {
            const reason = _.message;
            _.message = null;
            let reason_guard = BunStringGuard.wrap(reason);
            if (is_node) {
                err_val = unsafe { WK__JsHeap__createInitFailedError(global, reason_guard.handle()) };
                const term_rc = unsafe { WK__JsScope__takeTermination(cx) };
                if (term_rc != 0) return error.Stopped;
                has_error_obj = true;
            } else {
                msg_bun = unsafe { WK__JsHeap__formatInitFailed(reason_guard.handle()) };
            }
        }

        if (has_error_obj) {
            const empty_str = unsafe { WK__JsHeap__emptyString(heap) };
            return unsafe { WK__ErrorEvent__create(heap, empty_str, err_val) };
        }
        let msg_guard = BunStringGuard.wrap(msg_bun);
        let js_msg: JsString = null;
        const str_rc = unsafe { WK__JsHeap__stringOrEmpty(cx, msg_guard.take(), &js_msg) };
        if (str_rc != 0) return error.Stopped;
        return unsafe { WK__ErrorEvent__create(heap, js_msg, JS_NULL) };
    }

    ~init() {
        if (_.message != null) {
            unsafe { WK__BunString__release(_.message); }
            _.message = null;
        }
        if (_.thrown_clone != null) {
            unsafe { WK__Clone__release(_.thrown_clone); }
            _.thrown_clone = null;
        }
        if (_.thrown_code != null) {
            unsafe { WK__SharedString__release(_.thrown_code); }
            _.thrown_code = null;
        }
    }
}

/// EventTarget dispatch hook that suppresses events once terminated or released.
pub fn dispatchUnlessTerminated(
    target: EventTargetHandle,
    cx: JsScope,
    event: JsEvent,
)!WorkerError {
    const obj = unsafe { WK__EventTarget__downcastWorker(target) };
    if (obj == null) return;
    const worker = unsafe { WK__Worker__payload(obj) };
    if (worker.dispatchesEvents()) {
        const rc = unsafe { WK__EventTarget__fire(target, cx, event) };
        if (rc != 0) return error.Stopped;
    }
}

/// Reads and validates the `filename` argument for `new Worker(filename, options)`.
pub fn readFilename(cx: JsScope, value: JsLocal): BunStringHandle!WorkerError {
    let raw_str: BunStringHandle = null;
    const rc = unsafe { WK__JsScope__readFilename(cx, value, &raw_str) };
    if (rc == 1) return error.Thrown;
    if (rc == 2) {
        unsafe {
            WK__JsScope__throwInvalidArgType(cx, "filename", "string or an instance of URL", value);
        }
        return error.InvalidArgType;
    }
    let guard = BunStringGuard.wrap(raw_str);
    const data_prefix = "data:";
    const blob_prefix = "blob:";
    const is_data = unsafe { WK__BunString__startsWithAscii(guard.handle(), data_prefix.ptr, data_prefix.len) };
    const is_blob = unsafe { WK__BunString__startsWithAscii(guard.handle(), blob_prefix.ptr, blob_prefix.len) };
    if ((is_data || is_blob) && unsafe { WK__CodeGen__flags() } == CODE_GEN_STRICT) {
        const heap = unsafe { WK__JsScope__heap(cx) };
        unsafe { WK__JsHeap__throwCodeGenFromStrings(heap); }
        return error.CodeGenFromStrings;
    }
    return guard.take();
}

/// Converts a `file://` URL specifier to a local filesystem path in place.
pub fn convertFileUrl(heap: JsHeap, specifier: *BunStringHandle)!WorkerError {
    const file_prefix = "file://";
    if (unsafe { WK__BunString__startsWithAscii(specifier.*, file_prefix.ptr, file_prefix.len) }) {
        const ok = unsafe { WK__BunString__convertFileUrl(specifier) };
        if (!ok) {
            unsafe { WK__JsHeap__throwInvalidFileUrl(heap, specifier.*); }
            return error.InvalidFileUrl;
        }
    }
}

/// Dedicated Worker host handle with cross-thread lifecycle and deterministic `~init()` cleanup.
pub struct Worker {
    context: OwnerContextHandle = null,
    /// Strong until the thread is released or the context is stopped.
    this_value: JsRefHandle = null,
    id: u32 = 0,
    kind: WorkerKind = .Web,
    name: SharedStringHandle = null,
    thread_state: ThreadStateKind = .Released,
    thread_handle: WorkerThreadHandle = null,
    was_terminated: bool = false,
    /// What has left the mailbox and has not been dispatched.
    taken: QueueHandle = null,
    unanswered: OrderedPromisesHandle = null,
    next_request_id: u64 = 0,

    fn hasThread(): bool {
        return (_.thread_state == .Running || _.thread_state == .Closing) && _.thread_handle != null;
    }

    fn isRunning(): bool {
        return _.thread_state == .Running && _.thread_handle != null;
    }

    fn object(heap: JsHeap): WorkerObject {
        return unsafe { WK__JsRef__tryGetWrapper(_.this_value, heap) };
    }

    fn dispatchesEvents(): bool {
        return !_.was_terminated && _.thread_state != .Released;
    }

    fn hasExited(): bool {
        return _.thread_state != .Running;
    }

    // ── what script asks for ──

    fn terminate(*_) {
        if (!_.was_terminated) {
            _.was_terminated = true;
            if (_.hasThread()) {
                unsafe { WK__Thread__requestTermination(_.thread_handle); }
            }
        }
    }

    fn setKeepsLoopAlive(keeps_alive: bool) {
        if (!_.was_terminated && _.hasThread()) {
            unsafe { WK__Thread__setRef(_.thread_handle, keeps_alive); }
        }
    }

    fn doRef() {
        _.setKeepsLoopAlive(true);
    }

    fn doUnref() {
        _.setKeepsLoopAlive(false);
    }

    fn getThreadId(): f64 {
        if (_.hasExited()) return -1.0;
        return unsafe { WK__WebWorker__threadIdFor(_.id) };
    }

    /// One that has exited gets nothing, but what is in the transfer list is gone.
    fn postMessage(cx: JsScope, message: JsLocal, options: JsLocal)!WorkerError {
        let env_handle: EnvelopeHandle = null;
        if (unsafe { WK__JsLocal__isUndefinedOrNull(options) }) {
            const rc = unsafe { WK__Envelope__new(cx, message, null, &env_handle) };
            if (rc != 0) return error.Thrown;
        } else {
            const list_guard = WorkerMarkedListGuard.begin();
            const read_rc = unsafe { WK__TransferList__readForWorker(cx, options, list_guard.raw()) };
            if (read_rc != 0) return error.Thrown;
            const list = unsafe { WK__TransferList__unlessEmpty(list_guard.raw()) };
            const env_rc = unsafe { WK__Envelope__new(cx, message, list, &env_handle) };
            if (env_rc != 0) return error.Thrown;
        }
        let env_guard = WorkerEnvelopeGuard.wrap(env_handle);
        if (_.isRunning()) {
            const send_env = env_guard.take();
            unsafe { WK__Thread__sendToWorker(_.thread_handle, send_env); }
        }
    }

    fn ask(*_, cx: JsScope, question: QuestionKind): JsLocal!WorkerError {
        const default_cx = unsafe { WK__JsScope__defaultRealm(cx) };
        const heap = unsafe { WK__JsScope__heap(default_cx) };
        if (unsafe { WK__JsHeap__checkTermination(heap) } != 0) return error.Stopped;

        const req_id = _.next_request_id;
        _.next_request_id += 1;

        const asked = _.isRunning() && unsafe { WK__Thread__ask(_.thread_handle, req_id, question) };
        const global = unsafe { WK__JsScope__global(default_cx) };
        let promise_val: JsValue = 0;

        if (asked) {
            const strong_promise = unsafe { WK__PromiseStrong__init(global, &promise_val) };
            unsafe { WK__Ordered__push(_.unanswered, req_id, strong_promise); }
        } else if (question == .StopCpuProfile) {
            const profile = unsafe {
                WK__JsHeap__createLatin1String(heap, EMPTY_CPU_PROFILE.ptr, EMPTY_CPU_PROFILE.len)
            };
            promise_val = unsafe { WK__Promise__resolved(global, @intFromPtr(profile)) };
        } else {
            const err_val = unsafe { WK__JsHeap__createNotRunningError(global) };
            promise_val = unsafe { WK__Promise__rejected(global, err_val) };
        }
        return unsafe { WK__JsHeap__newLocal(heap, promise_val) };
    }

    fn getHeapSnapshot(*_, cx: JsScope, options: JsLocal): JsLocal!WorkerError {
        const default_cx = unsafe { WK__JsScope__defaultRealm(cx) };
        if (!unsafe { WK__JsLocal__isUndefined(options) }) {
            if (unsafe { WK__JsScope__validateObject(default_cx, options, "options") } != 0) {
                return error.InvalidArgType;
            }
            const k0 = "exposeInternals";
            let v0: JsLocal = JS_UNDEFINED;
            if (unsafe { WK__JsScope__getNamed(default_cx, options, k0.ptr, k0.len, &v0) } != 0) {
                return error.Thrown;
            }
            if (!unsafe { WK__JsLocal__isUndefined(v0) } && !unsafe { WK__JsLocal__isBoolean(v0) }) {
                unsafe { WK__JsScope__throwInvalidArgType(default_cx, "options.exposeInternals", "boolean", v0); }
                return error.InvalidArgType;
            }

            const k1 = "exposeNumericValues";
            let v1: JsLocal = JS_UNDEFINED;
            if (unsafe { WK__JsScope__getNamed(default_cx, options, k1.ptr, k1.len, &v1) } != 0) {
                return error.Thrown;
            }
            if (!unsafe { WK__JsLocal__isUndefined(v1) } && !unsafe { WK__JsLocal__isBoolean(v1) }) {
                unsafe { WK__JsScope__throwInvalidArgType(default_cx, "options.exposeNumericValues", "boolean", v1); }
                return error.InvalidArgType;
            }
        }
        return _.ask(default_cx, .HeapSnapshot);
    }

    fn getHeapStatistics(*_, cx: JsScope): JsLocal!WorkerError {
        return _.ask(cx, .HeapStatistics);
    }

    fn startCpuProfileInternal(*_, cx: JsScope): JsLocal!WorkerError {
        return _.ask(cx, .StartCpuProfile);
    }

    fn stopCpuProfileInternal(*_, cx: JsScope): JsLocal!WorkerError {
        return _.ask(cx, .StopCpuProfile);
    }

    fn cpuUsageInternal(*_, cx: JsScope): JsLocal!WorkerError {
        return _.ask(cx, .CpuUsage);
    }

    // ── for the inspector ──

    fn getName(heap: JsHeap): JsLocal {
        if (_.name == null) return JS_UNDEFINED;
        const cloned = unsafe { WK__SharedString__clone(_.name) };
        return unsafe { WK__JsHeap__adoptSharedString(heap, cloned) };
    }

    fn wasTerminated(): bool {
        return _.was_terminated || _.hasExited();
    }

    // ── what the thread reports ──

    fn dispatchOpenEvent()!WorkerError {
        const guard = WorkerScopeGuard.enter(_.context);
        const cx = guard.scope();
        if (cx == null) return;
        const heap = unsafe { WK__JsScope__heap(cx) };
        const obj = _.object(heap);
        if (obj == null) return;
        const target = unsafe { WK__Worker__base(obj) };
        if (!unsafe { WK__EventTarget__hasListeners(target, heap, EVENT_NAME_OPEN) }) {
            return;
        }
        const event = unsafe { WK__Event__create(heap, EVENT_NAME_OPEN) };
        let has_stores = false;
        const stores = unsafe { WK__Worker__asyncContext(obj, heap, &has_stores) };
        const rc = unsafe { WK__JsScope__withAsyncContextDispatch(cx, stores, has_stores, target, event) };
        if (rc != 0) return error.Stopped;
    }

    fn dispatchErrorEvent(move report: ErrorReport)!WorkerError {
        let rep = move report;
        const guard = WorkerScopeGuard.enter(_.context);
        const cx = guard.scope();
        if (cx == null) return;
        const heap = unsafe { WK__JsScope__heap(cx) };
        const obj = _.object(heap);
        if (obj == null) return;
        const target = unsafe { WK__Worker__base(obj) };
        let has_stores = false;
        const stores = unsafe { WK__Worker__asyncContext(obj, heap, &has_stores) };
        const event = rep.intoEvent(cx, _.kind)?;
        const rc = unsafe { WK__JsScope__withAsyncContextDispatch(cx, stores, has_stores, target, event) };
        if (rc != 0) return error.Stopped;
    }

    /// Returns whether to go on in the next turn.
    fn dispatchMessages(budget: Budget): bool!WorkerError {
        if (!_.hasThread()) return false;
        const guard = WorkerScopeGuard.enter(_.context);
        const cx = guard.scope();
        if (cx == null) return false;
        const heap = unsafe { WK__JsScope__heap(cx) };
        const obj = _.object(heap);
        if (obj == null) return false;
        const target = unsafe { WK__Worker__base(obj) };
        let has_stores = false;
        const stores = unsafe { WK__Worker__asyncContext(obj, heap, &has_stores) };
        let has_more = false;
        const rc = unsafe {
            WK__Thread__drainToParent(
                _.thread_handle,
                cx,
                _.context,
                _.taken,
                budget,
                stores,
                has_stores,
                target,
                _.dispatchesEvents(),
                &has_more,
            )
        };
        if (rc != 0) return error.Stopped;
        return has_more;
    }

    fn dispatchCloseEvent(exit_code: i32)!WorkerError {
        const guard = WorkerScopeGuard.enter(_.context);
        const cx = guard.scope();
        if (cx == null) return;
        const heap = unsafe { WK__JsScope__heap(cx) };
        const obj = _.object(heap);
        if (obj == null) return;
        const target = unsafe { WK__Worker__base(obj) };
        if (!unsafe { WK__EventTarget__hasListeners(target, heap, EVENT_NAME_CLOSE) }) {
            return;
        }
        const reason_str = if (exit_code == 0) "Worker terminated normally" else "Worker exited abnormally";
        const reason = unsafe { WK__JsHeap__createLatin1String(heap, reason_str.ptr, reason_str.len) };
        const event = unsafe { WK__CloseEvent__create(heap, exit_code == 0, u16(exit_code & 0xFFFF), reason) };
        let has_stores = false;
        const stores = unsafe { WK__Worker__asyncContext(obj, heap, &has_stores) };
        const rc = unsafe { WK__JsScope__withAsyncContextFire(cx, stores, has_stores, target, event) };
        if (rc != 0) return error.Stopped;
    }

    fn resolve(global: JsGlobalObject, req_id: u64, move answer: Answer)!WorkerError {
        let ans = move answer;
        const promise = unsafe { WK__Ordered__remove(_.unanswered, req_id) };
        if (promise == null) return;
        const vm = unsafe { WK__VM__fromGlobal(global) };
        if (!unsafe { WK__VM__scriptAllowed(vm) }) {
            unsafe { WK__PromiseStrong__release(promise); }
            return;
        }
        let is_ok = true;
        let js_val: JsValue = 0;
        {
            const scope_guard = GlobalScopeGuard.enter(global);
            const cx = scope_guard.scope();
            const heap = unsafe { WK__JsScope__heap(cx) };
            const local_res = ans.intoJs(heap) catch {
                is_ok = false;
                JS_UNDEFINED
            };
            if (is_ok) {
                js_val = unsafe { WK__JsLocal__toJsValue(local_res) };
            }
        }
        const rc = unsafe { WK__PromiseStrong__settle(promise, global, is_ok, js_val) };
        if (rc != 0) return error.Thrown;
    }

    fn rejectUnanswered()!WorkerError {
        const list = unsafe { WK__Ordered__takeAll(_.unanswered) };
        if (list == null) return;
        if (unsafe { WK__Ordered__isEmpty(list) || WK__OwnerContext__isJsExecutionForbidden(_.context) }) {
            unsafe { WK__Ordered__release(list); }
            return;
        }
        let stopped = false;
        {
            const guard = WorkerScopeGuard.enter(_.context);
            const cx = guard.scope();
            if (cx != null) {
                const global = unsafe { WK__JsScope__global(cx) };
                while (true) {
                    const promise = unsafe { WK__Ordered__popNext(list) };
                    if (promise == null) break;
                    const err_val = unsafe { WK__JsHeap__createNotRunningError(global) };
                    const rc = unsafe { WK__PromiseStrong__reject(promise, global, err_val) };
                    if (rc != 0) {
                        stopped = true;
                        break;
                    }
                }
            }
        }
        unsafe { WK__Ordered__release(list); }
        if (stopped) return error.Stopped;
    }

    fn globalScopeDestroyed(*_, exit_code: i32, stopped_by_parent: bool)!WorkerError {
        const is_failure = _.kind == .Node && stopped_by_parent;
        const final_code = if (is_failure) 1 else exit_code;
        if (_.thread_state == .Running) {
            _.thread_state = .Closing;
        }
        let stopped = false;
        _.rejectUnanswered() catch {
            stopped = true;
        };
        if (!stopped) {
            * = _.dispatchMessages(.Unlimited) catch {
                stopped = true;
                false
            };
        }
        if (!stopped) {
            _.dispatchCloseEvent(final_code) catch {
                stopped = true;
            };
        }
        _.releaseThread();
        if (stopped) return error.Stopped;
    }

    /// The ports that have not arrived are closed.
    fn releaseThread(*_) {
        if (_.thread_handle != null) {
            const vm = unsafe { WK__VM__get() };
            unsafe { WK__Thread__release(_.thread_handle, vm); }
            _.thread_handle = null;
        }
        _.thread_state = .Released;
        if (_.taken != null) {
            unsafe { WK__Queue__clear(_.taken); }
        }
        if (_.unanswered != null) {
            const leftover = unsafe { WK__Ordered__takeAll(_.unanswered) };
            if (leftover != null) {
                unsafe { WK__Ordered__release(leftover); }
            }
        }
        if (_.this_value != null) {
            unsafe { WK__JsRef__downgrade(_.this_value); }
        }
    }

    /// In place of what the last task from the thread would have done.
    fn parentWillBeDestroyed(*_) {
        _.terminate();
        _.releaseThread();
    }

    // ── ActiveObject ──

    fn stop(*_) {
        _.terminate();
        if (_.this_value != null) {
            unsafe { WK__JsRef__downgrade(_.this_value); }
        }
    }

    // ── Constructor ──

    static fn constructor(
        cx: JsScope,
        new_target: JsNewTarget,
        filename: JsLocal,
        options: JsLocal,
        node_worker: JsLocal,
        has_node_worker: bool,
    ): WorkerObject!WorkerError {
        const heap = unsafe { WK__JsScope__heap(cx) };
        const context = unsafe { WK__WeakDomContext__current(heap) };
        const raw_spec = readFilename(cx, filename)?;
        let spec_guard = BunStringGuard.wrap(raw_spec);

        let launch = WorkerLaunchGuard{};
        let structure: JsStructure = null;
        let data_handle: EnvelopeHandle = null;
        {
            const list_guard = WorkerMarkedListGuard.begin();
            const prep_rc = unsafe {
                WK__Requested__readAndPrepare(
                    cx,
                    new_target,
                    options,
                    context,
                    list_guard.raw(),
                    &launch.requested,
                    &structure,
                    &launch.env,
                    &data_handle,
                )
            };
            if (prep_rc != 0) return error.Thrown;
        }
        let data_guard = WorkerEnvelopeGuard.wrap(data_handle);

        let spec_val = spec_guard.take();
        convertFileUrl(heap, *spec_val) catch |e| {
            unsafe { WK__BunString__release(spec_val); }
            return e;
        };
        spec_guard = BunStringGuard.wrap(spec_val);

        const vm = unsafe { WK__VM__get() };
        const worker_id = unsafe { WK__WeakDomContext__generateId() };
        const kind: WorkerKind = if (has_node_worker) .Node else .Web;
        const name = unsafe { WK__Requested__cloneName(launch.requested) };

        let thread: WorkerThreadHandle = null;
        if (!unsafe { WK__WeakDomContext__hasStoppedActiveObjects(context) }) {
            const preload_rc = unsafe { WK__Requested__convertPreloads(launch.requested, heap) };
            if (preload_rc == 1) {
                if (name != null) unsafe { WK__SharedString__release(name); }
                unsafe { WK__JsHeap__throwAllocError(heap); }
                return error.AllocError;
            }
            if (preload_rc != 0) {
                if (name != null) unsafe { WK__SharedString__release(name); }
                return error.InvalidFileUrl;
            }
            if (unsafe { WK__JsHeap__checkTermination(heap) } != 0) {
                if (name != null) unsafe { WK__SharedString__release(name); }
                return error.Stopped;
            }
            const mailbox = unsafe { WK__Mailbox__new(worker_id, vm, data_guard.take()) };
            let err_kind: StartErrorKind = .None;
            let err_msg: BunStringHandle = null;
            const created = unsafe {
                WK__WebWorker__create(
                    vm,
                    worker_id,
                    spec_guard.handle(),
                    launch.requested,
                    launch.takeEnv(),
                    mailbox,
                    kind,
                    &thread,
                    &err_kind,
                    &err_msg,
                )
            };
            if (!created) {
                if (name != null) unsafe { WK__SharedString__release(name); }
                unsafe { WK__JsHeap__throwStartError(heap, err_kind, err_msg); }
                if (err_msg != null) unsafe { WK__BunString__release(err_msg); }
                return error.StartFailed;
            }
        }

        const obj = unsafe {
            WK__WeakDomContext__createWorkerObject(
                heap,
                structure,
                context,
                worker_id,
                kind,
                name,
                thread,
                vm,
            )
        };
        unsafe { WK__Worker__setJsRefWeak(obj); }
        const worker = unsafe { WK__Worker__payload(obj) };
        unsafe { WK__JsRef__keepObjectIf(worker.this_value, thread != null); }

        let has_stores = false;
        const stores = unsafe { WK__JsHeap__asyncLocalStores(heap, &has_stores) };
        if (has_stores) {
            unsafe { WK__Worker__setAsyncContext(obj, heap, stores); }
        }

        const announced = if (has_node_worker) node_worker else unsafe { WK__Worker__asValue(obj) };
        if (unsafe { WK__JsHeap__checkTermination(heap) } != 0) {
            worker.terminate();
            return error.Stopped;
        }
        if (unsafe { WK__JsScope__emitWorkerEvent(cx, announced) } != 0) {
            worker.terminate();
            return error.Thrown;
        }
        return obj;
    }

    // ── Event handler accessors ──

    fn getOnError(this_obj: WorkerObject, heap: JsHeap): JsLocal {
        const base = unsafe { WK__Worker__base(this_obj) };
        return unsafe { WK__EventTarget__eventHandler(base, heap, EVENT_NAME_ERROR) };
    }

    fn setOnError(this_obj: WorkerObject, heap: JsHeap, value: JsLocal)!WorkerError {
        const base = unsafe { WK__Worker__base(this_obj) };
        if (unsafe { WK__EventTarget__setEventHandler(base, heap, EVENT_NAME_ERROR, value) } != 0) {
            return error.Thrown;
        }
    }

    fn getOnMessage(this_obj: WorkerObject, heap: JsHeap): JsLocal {
        const base = unsafe { WK__Worker__base(this_obj) };
        return unsafe { WK__EventTarget__eventHandler(base, heap, EVENT_NAME_MESSAGE) };
    }

    fn setOnMessage(this_obj: WorkerObject, heap: JsHeap, value: JsLocal)!WorkerError {
        const base = unsafe { WK__Worker__base(this_obj) };
        if (unsafe { WK__EventTarget__setEventHandler(base, heap, EVENT_NAME_MESSAGE, value) } != 0) {
            return error.Thrown;
        }
    }

    fn getOnMessageError(this_obj: WorkerObject, heap: JsHeap): JsLocal {
        const base = unsafe { WK__Worker__base(this_obj) };
        return unsafe { WK__EventTarget__eventHandler(base, heap, EVENT_NAME_MESSAGE_ERROR) };
    }

    fn setOnMessageError(this_obj: WorkerObject, heap: JsHeap, value: JsLocal)!WorkerError {
        const base = unsafe { WK__Worker__base(this_obj) };
        if (unsafe { WK__EventTarget__setEventHandler(base, heap, EVENT_NAME_MESSAGE_ERROR, value) } != 0) {
            return error.Thrown;
        }
    }

    ~init() {
        _.releaseThread();
        if (_.name != null) {
            unsafe { WK__SharedString__release(_.name); }
            _.name = null;
        }
        if (_.taken != null) {
            unsafe { WK__Queue__release(_.taken); }
            _.taken = null;
        }
        if (_.unanswered != null) {
            unsafe { WK__Ordered__release(_.unanswered); }
            _.unanswered = null;
        }
        if (_.this_value != null) {
            unsafe { WK__JsRef__release(_.this_value); }
            _.this_value = null;
        }
        if (_.context != null) {
            unsafe { WK__OwnerContext__release(_.context); }
            _.context = null;
        }
    }
}

/// Cross-thread notification task posted from a worker to its parent VM.
pub struct ToParentTask {
    raw_task: ToParentTaskHandle = null,
    worker_id: u32 = 0,
    kind: ToParentKind = .Messages,
    req_id: u64 = 0,
    answer: Answer = Answer{},
    error_report: ErrorReport = ErrorReport{},
    exit_code: i32 = 0,
    stopped_by_parent: bool = false,

    fn run(*_, global: JsGlobalObject)!WorkerError {
        const vm = unsafe { WK__VM__fromGlobal(global) };
        const strong = unsafe { WK__VM__lookupChildWorker(vm, _.worker_id) };
        if (strong == null) return;
        const worker_ref = WorkerRef.wrap(strong);
        const worker = worker_ref.payload();

        if (_.kind == .Messages) {
            const has_more = worker.dispatchMessages(.OneTurn) catch {
                unsafe { WK__JsHeap__throwStopped(global); }
                return error.Stopped;
            };
            if (has_more && _.raw_task != null) {
                const t = _.raw_task;
                _.raw_task = null;
                unsafe { WK__VM__enqueueToParentAfterYield(vm, t); }
            }
            return;
        }
        if (_.kind == .Online) {
            worker.dispatchOpenEvent() catch {
                unsafe { WK__JsHeap__throwStopped(global); }
                return error.Stopped;
            };
            return;
        }
        if (_.kind == .Error) {
            const report = move _.error_report;
            worker.dispatchErrorEvent(move report) catch {
                unsafe { WK__JsHeap__throwStopped(global); }
                return error.Stopped;
            };
            return;
        }
        if (_.kind == .Answer) {
            const ans = move _.answer;
            worker.resolve(global, _.req_id, move ans)?;
            return;
        }
        worker.globalScopeDestroyed(_.exit_code, _.stopped_by_parent) catch {
            unsafe { WK__JsHeap__throwStopped(global); }
            return error.Stopped;
        };
    }

    ~init() {
        if (_.raw_task != null) {
            unsafe { WK__ToParentTask__release(_.raw_task); }
            _.raw_task = null;
        }
    }
}
