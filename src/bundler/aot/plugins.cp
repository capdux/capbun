// Source: bun-v1.5.0 src/bundler/aot/plugins.rs | Eco: decouple
//! Bridges JS bundler plugins (onResolve / onLoad / defer) to AOT compilation worker threads.

import ism from "../input_source_map.cp";
import aot_options from "./options.cp";
import native_plugins from "./native_plugins.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type Loader = native_plugins.Loader;
pub type SourceOrigin = native_plugins.SourceOrigin;
pub type Loaded = native_plugins.Loaded;
pub type ModuleName = native_plugins.ModuleName;

pub const FILE_NAMESPACE: []const u8 = "file";

pub err PluginError { Failed }

pub enum MsgKind: u8 { Err = 0, Warn = 1, Note = 2 }
pub enum ImportKind: u8 { EntryPoint = 0, Stmt = 1, Require = 2, Dynamic = 3, Url = 4 }
pub enum ResolutionKind: u8 { NotHandled = 0, External = 1, Module = 2 }
pub enum ResolveValueKind: u8 { Pending = 0, NoMatch = 1, Success = 2, Err = 3 }
pub enum LoadValueKind: u8 { Pending = 0, NoMatch = 1, Success = 2, Err = 3 }
pub enum PendingKind: u8 { Nothing = 0, Sleeper = 1, DeferNotice = 2 }
pub enum AnswerKind: u8 { Empty = 0, Load = 1, Resolve = 2, ResolveBatch = 3, Drained = 4 }
pub enum WakeReasonKind: u8 { Answered = 0, Deferred = 1 }

pub struct Msg {
    kind: MsgKind = .Note, text: OwnedBytes = OwnedBytes.init(),
    file: OwnedBytes = OwnedBytes.init(), line: u32 = 0, column: u32 = 0,
    static fn init(kind: MsgKind, text: []const u8): Msg {
        return Msg{ kind: kind, text: OwnedBytes.fromSlice(text), file: OwnedBytes.init(), line: 0, column: 0 };
    }
    fn cloneMsg(): Msg {
        return Msg{
            kind: _.kind, text: OwnedBytes.fromSlice(_.text.slice()),
            file: OwnedBytes.fromSlice(_.file.slice()), line: _.line, column: _.column,
        };
    }
    ~init() { _.text.~init(); _.file.~init(); }
}

pub struct PluginLog {
    errors: u32 = 0, warnings: u32 = 0, msgs: OwnedList<Msg> = OwnedList<Msg>.init(),
    static fn init(): PluginLog { return PluginLog{ errors: 0, warnings: 0, msgs: OwnedList<Msg>.init() }; }
    fn addAndCount(*_, move message: Msg) {
        if (message.kind == .Err) _.errors += 1;
        if (message.kind == .Warn) _.warnings += 1;
        _.msgs.append(move message);
    }
    fn len(): usize { return _.msgs.len(); }
    ~init() { for (*m of _.msgs.sliceMut()) { m.~init(); } _.msgs.~init(); }
}

pub struct Resolution {
    kind: ResolutionKind = .NotHandled,
    namespace: OwnedBytes = OwnedBytes.init(), path: OwnedBytes = OwnedBytes.init(), specifier: OwnedBytes = OwnedBytes.init(),
    static fn notHandled(): Resolution { return Resolution{ kind: .NotHandled }; }
    static fn external(specifier: []const u8): Resolution {
        return Resolution{ kind: .External, specifier: OwnedBytes.fromSlice(specifier) };
    }
    static fn module(namespace: []const u8, path: []const u8): Resolution {
        return Resolution{ kind: .Module, namespace: OwnedBytes.fromSlice(namespace), path: OwnedBytes.fromSlice(path) };
    }
    ~init() { _.namespace.~init(); _.path.~init(); _.specifier.~init(); }
}

pub struct ResolveRequest {
    kind: ImportKind = .Stmt, importer: ModuleName = ModuleName{}, is_importer_from_plugin: bool = false,
    resolve_dir: ([]const u8)? = null, specifier: []const u8 = "", attributes: []const []const u8 = [],
}

pub type ReadFileFn = *const fn (*!?) OwnedBytes?;

pub struct LoadRequest {
    module: ModuleName = ModuleName{}, default_loader: Loader = .Js,
    attributes: []const []const u8 = [], read_ctx: *!? = null, read_file: ReadFileFn? = null,
    fn readSource(): OwnedBytes? { if (cb := _.read_file) return cb(_.read_ctx); return null; }
}

pub struct ResolveSuccess {
    path: OwnedBytes = OwnedBytes.init(), namespace: OwnedBytes = OwnedBytes.init(), external: bool = false,
    static fn init(path: []const u8, namespace: []const u8, external: bool): ResolveSuccess {
        return ResolveSuccess{ path: OwnedBytes.fromSlice(path), namespace: OwnedBytes.fromSlice(namespace), external: external };
    }
    fn cloneSuccess(): ResolveSuccess {
        return ResolveSuccess{ path: OwnedBytes.fromSlice(_.path.slice()), namespace: OwnedBytes.fromSlice(_.namespace.slice()), external: _.external };
    }
    ~init() { _.path.~init(); _.namespace.~init(); }
}

pub struct ResolveValue {
    kind: ResolveValueKind = .Pending, success: ResolveSuccess = ResolveSuccess{}, message: Msg = Msg{},
    static fn pending(): ResolveValue { return ResolveValue{ kind: .Pending }; }
    static fn noMatch(): ResolveValue { return ResolveValue{ kind: .NoMatch }; }
    static fn fromSuccess(move s: ResolveSuccess): ResolveValue { return ResolveValue{ kind: .Success, success: move s }; }
    static fn fromErr(move m: Msg): ResolveValue { return ResolveValue{ kind: .Err, message: move m }; }
    fn cloneValue(): ResolveValue { return ResolveValue{ kind: _.kind, success: _.success.cloneSuccess(), message: _.message.cloneMsg() }; }
    ~init() { _.success.~init(); _.message.~init(); }
}

pub struct LoadSuccess {
    source_code: OwnedBytes = OwnedBytes.init(), loader: Loader = .Js, resolve_dir: OwnedBytes = OwnedBytes.init(),
    static fn init(source_code: []const u8, loader: Loader, resolve_dir: []const u8): LoadSuccess {
        return LoadSuccess{ source_code: OwnedBytes.fromSlice(source_code), loader: loader, resolve_dir: OwnedBytes.fromSlice(resolve_dir) };
    }
    fn cloneSuccess(): LoadSuccess {
        return LoadSuccess{ source_code: OwnedBytes.fromSlice(_.source_code.slice()), loader: _.loader, resolve_dir: OwnedBytes.fromSlice(_.resolve_dir.slice()) };
    }
    ~init() { _.source_code.~init(); _.resolve_dir.~init(); }
}

pub struct LoadValue {
    kind: LoadValueKind = .Pending, success: LoadSuccess = LoadSuccess{}, message: Msg = Msg{},
    static fn pending(): LoadValue { return LoadValue{ kind: .Pending }; }
    static fn noMatch(): LoadValue { return LoadValue{ kind: .NoMatch }; }
    static fn fromSuccess(move s: LoadSuccess): LoadValue { return LoadValue{ kind: .Success, success: move s }; }
    static fn fromErr(move m: Msg): LoadValue { return LoadValue{ kind: .Err, message: move m }; }
    fn cloneValue(): LoadValue { return LoadValue{ kind: _.kind, success: _.success.cloneSuccess(), message: _.message.cloneMsg() }; }
    ~init() { _.success.~init(); _.message.~init(); }
}

pub type TurnNotifyFn = *const fn (*!?) void;

pub struct CompletionHandle {
    ctx: *!? = null, on_answer_sent: TurnNotifyFn? = null, on_answer_taken: TurnNotifyFn? = null,
    fn answerSent() { if (cb := _.on_answer_sent) cb(_.ctx); }
    fn answerTaken() { if (cb := _.on_answer_taken) cb(_.ctx); }
}

pub struct BatchAnswerItem {
    value: ResolveValue = ResolveValue.pending(), messages: OwnedList<Msg> = OwnedList<Msg>.init(),
    ~init() { _.value.~init(); for (*m of _.messages.sliceMut()) { m.~init(); } _.messages.~init(); }
}

pub struct Answer {
    kind: AnswerKind = .Empty,
    load_val: LoadValue = LoadValue.pending(), resolve_val: ResolveValue = ResolveValue.pending(),
    batch_vals: OwnedList<BatchAnswerItem> = OwnedList<BatchAnswerItem>.init(),
    static fn empty(): Answer { return Answer{ kind: .Empty }; }
    static fn fromLoad(move v: LoadValue): Answer { return Answer{ kind: .Load, load_val: move v }; }
    static fn fromResolve(move v: ResolveValue): Answer { return Answer{ kind: .Resolve, resolve_val: move v }; }
    static fn fromBatch(move items: OwnedList<BatchAnswerItem>): Answer { return Answer{ kind: .ResolveBatch, batch_vals: move items }; }
    static fn drained(): Answer { return Answer{ kind: .Drained }; }
    ~init() {
        _.load_val.~init(); _.resolve_val.~init();
        for (*b of _.batch_vals.sliceMut()) { b.~init(); } _.batch_vals.~init();
    }
}

pub struct WakeReason {
    kind: WakeReasonKind = .Deferred, answer: Answer = Answer.empty(),
    static fn deferred(): WakeReason { return WakeReason{ kind: .Deferred }; }
    static fn answered(move a: Answer): WakeReason { return WakeReason{ kind: .Answered, answer: move a }; }
    ~init() { _.answer.~init(); }
}

struct WaiterState {
    pending: PendingKind = .Nothing, sleeper: CompletionHandle? = null,
    has_answer: bool = false, answer: Answer = Answer.empty(),
    messages: OwnedList<Msg> = OwnedList<Msg>.init(),

    fn reset(*_) {
        _.pending = .Nothing; _.sleeper = null; _.has_answer = false;
        _.answer.~init(); _.answer = Answer.empty();
        for (*m of _.messages.sliceMut()) { m.~init(); } _.messages.~init();
        _.messages = OwnedList<Msg>.init();
    }
    ~init() { _.answer.~init(); for (*m of _.messages.sliceMut()) { m.~init(); } _.messages.~init(); }
}

pub struct PluginWaiter {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    changed: std.Thread.Condition = std.Thread.Condition{},
    state: WaiterState = WaiterState{},

    static fn init(): PluginWaiter {
        return PluginWaiter{ mutex: std.Thread.Mutex{}, changed: std.Thread.Condition{}, state: WaiterState{} };
    }

    fn deferNotice(*_) {
        _.mutex.lock(); defer _.mutex.unlock();
        _.wakeLocked();
        _.state.pending = .DeferNotice;
    }

    fn setMessages(*_, move messages: OwnedList<Msg>) {
        _.mutex.lock(); defer _.mutex.unlock();
        for (*old of _.state.messages.sliceMut()) { old.~init(); } _.state.messages.~init();
        _.state.messages = move messages;
    }

    fn logMessages(*_, log: *PluginLog) {
        _.mutex.lock(); defer _.mutex.unlock();
        for (*m of _.state.messages.sliceMut()) { log.addAndCount(m.cloneMsg()); m.~init(); }
        _.state.messages.~init();
        _.state.messages = OwnedList<Msg>.init();
    }

    fn answerLoad(*_, move value: LoadValue) { _.answer(Answer.fromLoad(move value)); }
    fn answerResolve(*_, move value: ResolveValue) { _.answer(Answer.fromResolve(move value)); }
    fn answerDrained(*_) { _.answer(Answer.drained()); }

    fn answer(*_, move ans: Answer) {
        _.mutex.lock(); defer _.mutex.unlock();
        _.state.answer.~init();
        _.state.answer = move ans;
        _.state.has_answer = true;
        _.wakeLocked();
    }

    fn wakeLocked(*_) {
        if (_.state.pending == .Sleeper) {
            _.state.pending = .Nothing;
            if (s := _.state.sleeper) s.answerSent();
            _.state.sleeper = null;
        }
        _.changed.broadcast();
    }

    fn lendTurnWait(*_, completion: CompletionHandle): WakeReason {
        _.mutex.lock();
        if (_.state.has_answer || _.state.pending == .DeferNotice) { _.mutex.unlock(); return _.wait(); }
        _.state.pending = .Sleeper; _.state.sleeper = completion;
        _.mutex.unlock();
        let res = _.wait();
        completion.answerTaken();
        return move res;
    }

    fn lendTurnForAnswer(*_, completion: CompletionHandle): Answer {
        _.mutex.lock();
        if (_.state.has_answer || _.state.pending == .DeferNotice) { _.mutex.unlock(); return _.waitForAnswer(); }
        _.state.pending = .Sleeper; _.state.sleeper = completion;
        _.mutex.unlock();
        let res = _.waitForAnswer();
        completion.answerTaken();
        return move res;
    }

    fn wait(*_): WakeReason {
        _.mutex.lock(); defer _.mutex.unlock();
        while (true) {
            if (_.state.has_answer) {
                _.state.has_answer = false;
                let ans = move _.state.answer;
                _.state.answer = Answer.empty();
                return WakeReason.answered(move ans);
            }
            if (_.state.pending == .DeferNotice) {
                _.state.pending = .Nothing;
                return WakeReason.deferred();
            }
            _.changed.wait(*_.mutex);
        }
    }

    fn waitForAnswer(*_): Answer {
        _.mutex.lock(); defer _.mutex.unlock();
        while (true) {
            if (_.state.has_answer) {
                _.state.has_answer = false;
                let ans = move _.state.answer;
                _.state.answer = Answer.empty();
                return move ans;
            }
            _.changed.wait(*_.mutex);
        }
    }

    ~init() { _.state.~init(); }
}

/// Requests whose thread is woken once, by the last answer.
pub struct ResolveBatch {
    mutex: std.Thread.Mutex = std.Thread.Mutex{},
    values: OwnedList<BatchAnswerItem> = OwnedList<BatchAnswerItem>.init(),
    unanswered: usize = 0,
    waiter: *PluginWaiter!,

    static fn init(count: usize, waiter: *PluginWaiter!): ResolveBatch {
        let vals = OwnedList<BatchAnswerItem>.init();
        let i: usize = 0;
        while (i < count) : (i += 1) { vals.append(BatchAnswerItem{}); }
        return ResolveBatch{ mutex: std.Thread.Mutex{}, values: move vals, unanswered: count, waiter: waiter };
    }

    fn answer(*_, place: usize, move value: ResolveValue, move messages: OwnedList<Msg>) {
        _.mutex.lock();
        let slot = *_.values.sliceMut()[place];
        slot.value.~init(); slot.value = move value;
        for (*m of slot.messages.sliceMut()) { m.~init(); } slot.messages.~init();
        slot.messages = move messages;
        _.unanswered -= 1;
        if (_.unanswered > 0) { _.mutex.unlock(); return; }
        let finished = move _.values;
        _.values = OwnedList<BatchAnswerItem>.init();
        const waiter_ptr = _.waiter;
        _.mutex.unlock();
        unsafe { waiter_ptr.answer(Answer.fromBatch(move finished)); }
    }

    ~init() { for (*b of _.values.sliceMut()) { b.~init(); } _.values.~init(); }
}

struct WaiterPool {
    all: OwnedList<*PluginWaiter!> = OwnedList<*PluginWaiter!>.init(),
    idle: OwnedList<*PluginWaiter!> = OwnedList<*PluginWaiter!>.init(),
    static fn init(): WaiterPool { return WaiterPool{ all: OwnedList<*PluginWaiter!>.init(), idle: OwnedList<*PluginWaiter!>.init() }; }

    fn acquire(*_): *PluginWaiter! {
        if (w := _.idle.pop()) {
            unsafe { w.mutex.lock(); w.state.reset(); w.mutex.unlock(); }
            return w;
        }
        const ptr: *PluginWaiter! = unsafe {
            const p = std.heap.c_allocator.create(PluginWaiter) catch @panic("OOM");
            p.* = PluginWaiter.init();
            p
        };
        _.all.append(ptr);
        return ptr;
    }

    fn release(*_, waiter: *PluginWaiter!) { _.idle.append(waiter); }

    ~init() {
        for (ptr of _.all.slice()) { unsafe { ptr.~init(); std.heap.c_allocator.destroy(ptr); } }
        _.all.~init(); _.idle.~init();
    }
}

struct PendingLoad {
    path: OwnedBytes = OwnedBytes.init(), namespace: OwnedBytes = OwnedBytes.init(), waiter: *PluginWaiter!,
    ~init() { _.path.~init(); _.namespace.~init(); }
}

struct PendingDeferredLoad {
    pending: PendingLoad, default_loader: Loader = .Js, file: OwnedBytes? = null,
    ~init() {
        _.pending.~init();
        if (_.file != null) { let f = _.file.?; f.~init(); _.file = null; }
    }
}

pub struct DeferredLoadOutcome {
    namespace: OwnedBytes = OwnedBytes.init(), path: OwnedBytes = OwnedBytes.init(),
    ok: bool = true, loaded: Loaded = Loaded.notFound(),
    ~init() { _.namespace.~init(); _.path.~init(); _.loaded.~init(); }
}

pub struct MiniImportRecord {
    kind: ImportKind = .Stmt, source_file: []const u8 = "", resolve_dir: []const u8 = "",
    importer_namespace: []const u8 = FILE_NAMESPACE, specifier: []const u8 = "", attributes: []const []const u8 = [],
}

pub struct ResolveBatchResult {
    ok: bool = true, resolution: Resolution = Resolution.notHandled(), log: PluginLog = PluginLog.init(),
    ~init() { _.resolution.~init(); _.log.~init(); }
}

struct KeyCacheEntry {
    key: OwnedBytes = OwnedBytes.init(), val: OwnedBytes = OwnedBytes.init(),
    ~init() { _.key.~init(); _.val.~init(); }
}

struct BoolCacheEntry {
    key: OwnedBytes = OwnedBytes.init(), matched: bool = false,
    ~init() { _.key.~init(); }
}

pub type HasResolveMatchesFn = *const fn (*!?, []const u8, []const u8) bool;
pub type HasLoadMatchesFn = *const fn (*!?, []const u8, []const u8) bool;
pub type DispatchResolveFn = *const fn (*!?, MiniImportRecord, *PluginWaiter!) void;
pub type DispatchBatchResolveFn = *const fn (*!?, MiniImportRecord, *ResolveBatch!, usize) void;
pub type DispatchLoadFn = *const fn (*!?, []const u8, []const u8, []const []const u8, *PluginWaiter!) void;
pub type ScheduleDrainFn = *const fn (*!?, *PluginWaiter!) void;

pub struct PluginDispatchHooks {
    bundle_ptr: *!? = null, plugins_ptr: *!? = null,
    has_resolve_matches: HasResolveMatchesFn? = null, has_load_matches: HasLoadMatchesFn? = null,
    dispatch_resolve: DispatchResolveFn? = null, dispatch_batch_resolve: DispatchBatchResolveFn? = null,
    dispatch_load: DispatchLoadFn? = null, schedule_drain: ScheduleDrainFn? = null,
}

pub struct PluginRequests {
    hooks: PluginDispatchHooks = PluginDispatchHooks{},
    completion: CompletionHandle = CompletionHandle{},
    post_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    waiters_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    waiters: WaiterPool = WaiterPool.init(),
    deferred_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    deferred: OwnedList<PendingDeferredLoad> = OwnedList<PendingDeferredLoad>.init(),
    drain_waiter: PluginWaiter = PluginWaiter.init(),
    written_keys: OwnedList<KeyCacheEntry> = OwnedList<KeyCacheEntry>.init(),
    cache_mutex: std.Thread.Mutex = std.Thread.Mutex{},
    specifiers_matched: OwnedList<BoolCacheEntry> = OwnedList<BoolCacheEntry>.init(),
    files_matched: OwnedList<BoolCacheEntry> = OwnedList<BoolCacheEntry>.init(),

    static fn init(
        hooks: PluginDispatchHooks, completion: CompletionHandle,
        file_map: aot_options.FileMap?, working_directory: []const u8,
    ): PluginRequests {
        let written = OwnedList<KeyCacheEntry>.init();
        if (fm := file_map) {
            let entries = aot_options.inMemoryFilesByPath(fm, working_directory);
            for (e of entries.slice()) {
                written.append(KeyCacheEntry{ key: OwnedBytes.fromSlice(e.path.slice()), val: OwnedBytes.fromSlice(e.key) });
            }
            for (*e of entries.sliceMut()) { e.~init(); }
        }
        return PluginRequests{ hooks: hooks, completion: completion, written_keys: move written };
    }

    fn hasResolvePlugin(*_, request: ResolveRequest): bool {
        const ns = importerNamespace(request);
        const cb_opt = _.hooks.has_resolve_matches;
        if (cb_opt == null) return false;
        const cb = cb_opt.?;
        if (!std.mem.eql(u8, ns, FILE_NAMESPACE)) return cb(_.hooks.plugins_ptr, ns, request.specifier);
        _.cache_mutex.lock();
        for (entry of _.specifiers_matched.slice()) {
            if (std.mem.eql(u8, entry.key.slice(), request.specifier)) {
                const matched = entry.matched; _.cache_mutex.unlock(); return matched;
            }
        }
        _.cache_mutex.unlock();
        const is_matched = cb(_.hooks.plugins_ptr, FILE_NAMESPACE, request.specifier);
        _.cache_mutex.lock();
        _.specifiers_matched.append(BoolCacheEntry{ key: OwnedBytes.fromSlice(request.specifier), matched: is_matched });
        _.cache_mutex.unlock();
        return is_matched;
    }

    fn toldPath(module: ModuleName): OwnedBytes {
        if (!std.mem.eql(u8, module.namespace, FILE_NAMESPACE)) return OwnedBytes.fromSlice(module.path);
        for (entry of _.written_keys.slice()) {
            if (std.mem.eql(u8, entry.key.slice(), module.path)) return OwnedBytes.fromSlice(entry.val.slice());
        }
        return OwnedBytes.fromSlice(module.path);
    }

    fn hasLoadPlugin(*_, module: ModuleName): bool {
        const cb_opt = _.hooks.has_load_matches;
        if (cb_opt == null) return false;
        const cb = cb_opt.?;
        let told = _.toldPath(module);
        if (!std.mem.eql(u8, module.namespace, FILE_NAMESPACE)) return cb(_.hooks.plugins_ptr, module.namespace, told.slice());
        _.cache_mutex.lock();
        for (entry of _.files_matched.slice()) {
            if (std.mem.eql(u8, entry.key.slice(), module.path)) {
                const matched = entry.matched; _.cache_mutex.unlock(); return matched;
            }
        }
        _.cache_mutex.unlock();
        const is_matched = cb(_.hooks.plugins_ptr, module.namespace, told.slice());
        _.cache_mutex.lock();
        _.files_matched.append(BoolCacheEntry{ key: OwnedBytes.fromSlice(module.path), matched: is_matched });
        _.cache_mutex.unlock();
        return is_matched;
    }

    fn resolve(*_, request: ResolveRequest, log: *PluginLog): Resolution!PluginError {
        if (!_.hasResolvePlugin(request)) return Resolution.notHandled();
        let told = _.toldPath(request.importer);
        const rec = createRecord(request, told.slice());
        _.waiters_mutex.lock(); const waiter = _.waiters.acquire(); _.waiters_mutex.unlock();
        if (dispatch := _.hooks.dispatch_resolve) {
            _.post_mutex.lock(); dispatch(_.hooks.bundle_ptr, rec, waiter); _.post_mutex.unlock();
        } else {
            unsafe { waiter.answerResolve(ResolveValue.noMatch()); }
        }
        let ans = _.waitForAnswer(waiter, log);
        _.releaseWaiter(waiter);
        return resolutionFromValue(ans.resolve_val.cloneValue(), log);
    }

    fn resolveAll(*_, requests: []const ResolveRequest): OwnedList<ResolveBatchResult> {
        let asked = OwnedList<usize>.init();
        let results = OwnedList<ResolveBatchResult>.init();
        let idx: usize = 0;
        for (req of requests) {
            if (_.hasResolvePlugin(req)) asked.append(idx);
            results.append(ResolveBatchResult{});
            idx += 1;
        }
        if (asked.len() > 0) {
            _.waiters_mutex.lock(); const waiter = _.waiters.acquire(); _.waiters_mutex.unlock();
            let batch = ResolveBatch.init(asked.len(), waiter);
            let place: usize = 0;
            for (it of asked.slice()) {
                const req = requests[it];
                let told = _.toldPath(req.importer);
                const rec = createRecord(req, told.slice());
                if (dispatch := _.hooks.dispatch_batch_resolve) {
                    _.post_mutex.lock(); dispatch(_.hooks.bundle_ptr, rec, unsafe { &batch }, place); _.post_mutex.unlock();
                } else {
                    batch.answer(place, ResolveValue.noMatch(), OwnedList<Msg>.init());
                }
                place += 1;
            }
            let ans = unsafe { waiter.lendTurnForAnswer(_.completion) };
            _.releaseWaiter(waiter);
            let k: usize = 0;
            for (it of asked.slice()) {
                if (k < ans.batch_vals.len()) {
                    let item = *ans.batch_vals.sliceMut()[k];
                    let slot = *results.sliceMut()[it];
                    for (m of item.messages.slice()) { slot.log.addAndCount(m.cloneMsg()); }
                    if (res := resolutionFromValue(item.value.cloneValue(), *slot.log) catch null) {
                        slot.resolution.~init(); slot.resolution = move res; slot.ok = true;
                    } else {
                        slot.ok = false;
                    }
                }
                k += 1;
            }
        }
        return move results;
    }

    fn load(*_, request: LoadRequest, log: *PluginLog): Loaded!PluginError {
        if (!_.hasLoadPlugin(request.module)) return loadedFromFile(request.readSource(), request.default_loader);
        let pending = _.postLoad(request);
        const waiter = pending.waiter;
        let reason = unsafe { waiter.lendTurnWait(_.completion) };
        if (reason.kind == .Answered) {
            unsafe { waiter.logMessages(log); }
            _.releaseWaiter(waiter);
            return loadedFromValue(reason.answer.load_val.cloneValue(), request.readSource(), request.default_loader, log);
        }
        let file = request.readSource();
        _.deferred_mutex.lock();
        _.deferred.append(PendingDeferredLoad{ pending: move pending, default_loader: request.default_loader, file: move file });
        _.deferred_mutex.unlock();
        return Loaded.deferred();
    }

    fn finishDeferredLoads(*_, log: *PluginLog): OwnedList<DeferredLoadOutcome> {
        _.deferred_mutex.lock();
        let deferred = move _.deferred;
        _.deferred = OwnedList<PendingDeferredLoad>.init();
        _.deferred_mutex.unlock();
        if (deferred.len() == 0) return OwnedList<DeferredLoadOutcome>.init();
        let out = OwnedList<DeferredLoadOutcome>.init();
        _.drainDeferPromises();
        sortDeferredLoads(deferred.sliceMut());
        for (*entry of deferred.sliceMut()) {
            let ans = _.waitForAnswer(entry.pending.waiter, log);
            _.releaseWaiter(entry.pending.waiter);
            let file_copy: OwnedBytes? = null;
            if (f := entry.file) file_copy = OwnedBytes.fromSlice(f.slice());
            let outcome = DeferredLoadOutcome{
                namespace: OwnedBytes.fromSlice(entry.pending.namespace.slice()),
                path: OwnedBytes.fromSlice(entry.pending.path.slice()),
            };
            if (loaded := loadedFromValue(ans.load_val.cloneValue(), move file_copy, entry.default_loader, log) catch null) {
                outcome.loaded.~init(); outcome.loaded = move loaded; outcome.ok = true;
            } else {
                outcome.ok = false;
            }
            out.append(move outcome);
            entry.~init();
        }
        return move out;
    }

    fn shutDown(*_) {
        let scratch = PluginLog.init();
        let finished = _.finishDeferredLoads(*scratch);
        for (*o of finished.sliceMut()) { o.~init(); }
    }

    fn waitForAnswer(*_, waiter: *PluginWaiter!, log: *PluginLog): Answer {
        let w = waiter;
        let ans = unsafe { w.lendTurnForAnswer(_.completion) };
        unsafe { w.logMessages(log); }
        return move ans;
    }

    fn postLoad(*_, request: LoadRequest): PendingLoad {
        _.waiters_mutex.lock(); const waiter = _.waiters.acquire(); _.waiters_mutex.unlock();
        let told = _.toldPath(request.module);
        if (dispatch := _.hooks.dispatch_load) {
            _.post_mutex.lock();
            dispatch(_.hooks.bundle_ptr, request.module.namespace, told.slice(), request.attributes, waiter);
            _.post_mutex.unlock();
        } else {
            unsafe { waiter.answerLoad(LoadValue.noMatch()); }
        }
        return PendingLoad{ path: OwnedBytes.fromSlice(request.module.path), namespace: OwnedBytes.fromSlice(request.module.namespace), waiter: waiter };
    }

    fn releaseWaiter(*_, waiter: *PluginWaiter!) {
        _.waiters_mutex.lock(); _.waiters.release(waiter); _.waiters_mutex.unlock();
    }

    fn drainDeferPromises(*_) {
        if (sched := _.hooks.schedule_drain) {
            _.post_mutex.lock(); sched(_.hooks.bundle_ptr, unsafe { &_.drain_waiter }); _.post_mutex.unlock();
        } else {
            _.drain_waiter.answerDrained();
        }
        let ans = _.drain_waiter.waitForAnswer();
        ans.~init();
    }

    ~init() {
        _.waiters.~init();
        for (*d of _.deferred.sliceMut()) { d.~init(); } _.deferred.~init();
        _.drain_waiter.~init();
        for (*w of _.written_keys.sliceMut()) { w.~init(); } _.written_keys.~init();
        for (*s of _.specifiers_matched.sliceMut()) { s.~init(); } _.specifiers_matched.~init();
        for (*f of _.files_matched.sliceMut()) { f.~init(); } _.files_matched.~init();
    }
}

pub fn importerNamespace(request: ResolveRequest): []const u8 {
    if (request.is_importer_from_plugin || !std.mem.eql(u8, request.importer.namespace, FILE_NAMESPACE)) {
        return request.importer.namespace;
    }
    return FILE_NAMESPACE;
}

pub fn createRecord(request: ResolveRequest, told_path: []const u8): MiniImportRecord {
    return MiniImportRecord{
        kind: request.kind, source_file: told_path, resolve_dir: request.resolve_dir ?? "",
        importer_namespace: importerNamespace(request), specifier: request.specifier, attributes: request.attributes,
    };
}

pub fn resolutionFromValue(move value: ResolveValue, log: *PluginLog): Resolution!PluginError {
    if (value.kind == .NoMatch) return Resolution.notHandled();
    if (value.kind == .Success) {
        if (value.success.external) return Resolution.external(value.success.path.slice());
        const ns = if (value.success.namespace.isEmpty()) FILE_NAMESPACE else value.success.namespace.slice();
        return Resolution.module(ns, value.success.path.slice());
    }
    if (value.kind == .Err) { recordMessage(value.message.cloneMsg(), log)?; return Resolution.notHandled(); }
    return Resolution.notHandled();
}

pub fn loadedFromFile(move file: OwnedBytes?, default_loader: Loader): Loaded {
    if (bytes := file) {
        let out = Loaded.source(bytes.slice(), default_loader, .File);
        bytes.~init();
        return move out;
    }
    return Loaded.notFound();
}

pub fn loadedFromValue(move value: LoadValue, move file: OwnedBytes?, default_loader: Loader, log: *PluginLog): Loaded!PluginError {
    if (value.kind == .Success) {
        if (file != null) { let f_drop = move file.?; f_drop.~init(); }
        let out = Loaded.source(value.success.source_code.slice(), value.success.loader, .Plugin);
        if (!value.success.resolve_dir.isEmpty()) {
            out.resolve_dir.~init();
            out.resolve_dir = OwnedBytes.fromSlice(value.success.resolve_dir.slice());
        }
        return move out;
    }
    if (value.kind == .Err) {
        recordMessage(value.message.cloneMsg(), log)?;
    }
    return loadedFromFile(move file, default_loader);
}

pub fn recordMessage(move message: Msg, log: *PluginLog)!PluginError {
    const is_err = message.kind == .Err;
    log.addAndCount(move message);
    if (is_err) return error.Failed;
}

fn sortDeferredLoads(items: []PendingDeferredLoad) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j = i;
        while (j > 0) : (j -= 1) {
            const ns_ord = std.mem.order(u8, items[j].pending.namespace.slice(), items[j - 1].pending.namespace.slice());
            const less = ns_ord == .lt || (ns_ord == .eq && std.mem.order(u8, items[j].pending.path.slice(), items[j - 1].pending.path.slice()) == .lt);
            if (!less) break;
            const tmp = items[j - 1]; items[j - 1] = items[j]; items[j] = tmp;
        }
    }
}

/// Self-check covering waiter state transitions, pool reuse, and resolve/load value conversions.
pub fn runSelfCheck(): bool {
    let waiter = PluginWaiter.init();
    waiter.answerLoad(LoadValue.noMatch());
    let r1 = waiter.wait();
    if (r1.kind != .Answered || r1.answer.kind != .Load) return false;
    waiter.deferNotice();
    let r2 = waiter.wait();
    if (r2.kind != .Deferred) return false;
    waiter.deferNotice();
    waiter.answerLoad(LoadValue.noMatch());
    let r3 = waiter.wait();
    if (r3.kind != .Answered) return false;

    let pool = WaiterPool.init();
    const first = pool.acquire();
    unsafe { first.deferNotice(); first.answerDrained(); }
    pool.release(first);
    const second = pool.acquire();
    if (first != second || pool.all.len() != 1) return false;

    let log = PluginLog.init();
    let res1 = resolutionFromValue(ResolveValue.fromSuccess(ResolveSuccess.init("/p/a.ts", "", false)), *log) catch return false;
    if (res1.kind != .Module || !std.mem.eql(u8, res1.namespace.slice(), FILE_NAMESPACE)) return false;
    let res2 = resolutionFromValue(ResolveValue.fromSuccess(ResolveSuccess.init("/p/a.ts", "virtual", true)), *log) catch return false;
    if (res2.kind != .External || !std.mem.eql(u8, res2.specifier.slice(), "/p/a.ts")) return false;
    let warn_res = resolutionFromValue(ResolveValue.fromErr(Msg.init(.Warn, "warn")), *log) catch return false;
    if (warn_res.kind != .NotHandled || log.warnings != 1) return false;
    let loaded = loadedFromValue(LoadValue.fromSuccess(LoadSuccess.init("from plugin", .Json, "")), null, .Ts, *log) catch return false;
    return loaded.kind == .Source && loaded.origin == .Plugin && loaded.loader == .Json;
}
