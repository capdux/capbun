// Source: bun-v1.5.0 src/jsc/webcore/DomContext.rs | Eco: bun-only

//! What script runs in: a realm, or a `Bun.ModuleGraph` in one.
//! Preserves ref-counted `DomContext` / `WeakDomContext` ownership, C++ task scheduling,
//! realm registration, and iterative module-graph teardown with deterministic `~init()` RAII.

pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JsGlobalObject = *!?;
pub type JsLocal = i64;
pub type WeakRealmHandle = *!?;
pub type WeakValueHandle = *!?;
pub type GraphContextHandle = *!?;
pub type VirtualMachineHandle = *!?;
pub type VmHandleRaw = *!?;
pub type CppTaskHandle = *!?;
pub type ActiveObjectsHandle = *!?;
pub type EventLoopKeepAliveHandle = *!?;
pub type DomContextHandle = *!?;
pub type WeakDomContextHandle = *!?;
pub type OpaquePtr = *!?;

const NULL_PTR: *!? = null;

pub const MAIN_THREAD: u32 = 1;
/// In place of an identifier: it gets a new one.
pub const OF_MACROS: u32 = 0x7FFF_FFFF;
pub const TASK_TAG_DOM_CONTEXT: u32 = 1;

pub type ActiveObjectsCallback = *const fn (OpaquePtr, ActiveObjectsHandle);
pub type ScopeCallback = *const fn (OpaquePtr, JsScope);
pub type SlowCheckCallback = *const fn (OpaquePtr, JsGlobalObject): bool;

pub @c {
    // ── C++ DomContext bridge (`generated_bindgen::dom_context::cpp_DomContext`) ──
    fn Bun__DomContext__current(heap: JsHeap): DomContextHandle;
    fn Bun__DomContext__ofRealm(heap: JsHeap): DomContextHandle;
    fn Bun__DomContext__isRealmRetired(heap: JsHeap): bool;
    fn Bun__DomContext__clearRegistryOfModuleGraph(heap: JsHeap, obj: JsLocal);
    fn Bun__DomContext__clearRequireCacheOfModuleGraph(cx: JsScope, obj: JsLocal);
    fn Bun__DomContext__closeDatabasesOfModuleGraph(identifier: u32);
    fn Bun__DomContext__enterModuleGraph(
        realm: JsHeap,
        has_graph: bool,
        graph: JsLocal,
        out_has_previous: *bool!,
    ): JsLocal;
    fn Bun__DomContext__leaveModuleGraph(heap: JsHeap, previous: JsLocal);

    // ── Ref-counted DomContext / WeakDomContext storage ──
    fn Bun__DomContext__allocRealm(
        identifier: u32,
        weak_realm: WeakRealmHandle,
        active_objects: ActiveObjectsHandle,
        keep_alive_until_stopped: EventLoopKeepAliveHandle,
        keep_alive_of_global_scope: EventLoopKeepAliveHandle,
    ): DomContextHandle;
    fn Bun__DomContext__allocGraphCyclic(
        identifier: u32,
        realm_ctx: DomContextHandle,
        active_objects: ActiveObjectsHandle,
        keep_alive_until_stopped: EventLoopKeepAliveHandle,
        keep_alive_of_global_scope: EventLoopKeepAliveHandle,
    ): DomContextHandle;
    fn Bun__DomContext__retain(ctx: DomContextHandle): DomContextHandle;
    fn Bun__DomContext__release(ctx: DomContextHandle);
    fn Bun__DomContext__downgrade(ctx: DomContextHandle): WeakDomContextHandle;
    fn Bun__DomContext__weakClone(weak: WeakDomContextHandle): WeakDomContextHandle;
    fn Bun__DomContext__weakRelease(weak: WeakDomContextHandle);
    fn Bun__DomContext__weakUpgrade(weak: WeakDomContextHandle): DomContextHandle;
    fn Bun__DomContext__weakStrongCount(weak: WeakDomContextHandle): usize;
    fn Bun__DomContext__ptrEq(a: DomContextHandle, b: DomContextHandle): bool;

    // ── DomContext field accessors on ref-counted storage ──
    fn Bun__DomContext__getIdentifier(ctx: DomContextHandle): u32;
    fn Bun__DomContext__replaceIdentifier(ctx: DomContextHandle, new_id: u32): u32;
    fn Bun__DomContext__isGraph(ctx: DomContextHandle): bool;
    fn Bun__DomContext__graphRealm(ctx: DomContextHandle): DomContextHandle;
    fn Bun__DomContext__realmGlobal(ctx: DomContextHandle): WeakRealmHandle;
    fn Bun__DomContext__realmIsDestroyed(ctx: DomContextHandle): bool;
    fn Bun__DomContext__realmSetDestroyed(ctx: DomContextHandle, destroyed: bool);
    fn Bun__DomContext__graphObject(ctx: DomContextHandle): WeakValueHandle;
    fn Bun__DomContext__graphSetObject(ctx: DomContextHandle, weak_val: WeakValueHandle);
    fn Bun__DomContext__graphTakeObject(ctx: DomContextHandle);
    fn Bun__DomContext__graphNativeWork(ctx: DomContextHandle): GraphContextHandle;
    fn Bun__DomContext__graphDidStop(ctx: DomContextHandle): bool;
    fn Bun__DomContext__graphReplaceDidStop(ctx: DomContextHandle, value: bool): bool;
    fn Bun__DomContext__graphOwnedLen(ctx: DomContextHandle): usize;
    fn Bun__DomContext__graphOwnedCap(ctx: DomContextHandle): usize;
    fn Bun__DomContext__graphOwnedRetainLive(ctx: DomContextHandle);
    fn Bun__DomContext__graphOwnedPush(ctx: DomContextHandle, weak: WeakDomContextHandle);
    fn Bun__DomContext__graphOwnedAt(ctx: DomContextHandle, index: usize): WeakDomContextHandle;
    fn Bun__DomContext__activeObjects(ctx: DomContextHandle): ActiveObjectsHandle;
    fn Bun__DomContext__keepAliveUntilStopped(ctx: DomContextHandle): EventLoopKeepAliveHandle;
    fn Bun__DomContext__keepAliveOfGlobalScope(ctx: DomContextHandle): EventLoopKeepAliveHandle;

    // ── Global REALMS registry (thread-safe Guarded<ArrayHashMap<u32, Registered>>) ──
    fn Bun__DomContext__realmsContains(identifier: u32): bool;
    fn Bun__DomContext__realmsInsert(identifier: u32, vm: VmHandleRaw, is_terminating: bool): bool;
    fn Bun__DomContext__realmsSwapRemove(identifier: u32): bool;
    fn Bun__DomContext__realmsSwapMove(old_id: u32, new_id: u32): bool;
    fn Bun__DomContext__realmsMarkTerminating(identifier: u32);
    fn Bun__DomContext__realmsCloneVm(identifier: u32, skip_terminating: bool): VmHandleRaw;

    // ── VirtualMachine / EventLoop / JsHeap / JsScope / GlobalScope ──
    fn Bun__VM__get(): VirtualMachineHandle;
    fn Bun__VM__getOrNull(): VirtualMachineHandle;
    fn Bun__VM__global(vm: VirtualMachineHandle): JsGlobalObject;
    fn Bun__VM__handleClone(vm: VirtualMachineHandle): VmHandleRaw;
    fn Bun__VM__handleEquals(vm: VirtualMachineHandle, target: VmHandleRaw): bool;
    fn Bun__VM__handleRelease(handle: VmHandleRaw);
    fn Bun__VM__handlePostCppTask(handle: VmHandleRaw, task: CppTaskHandle);
    fn Bun__VM__scriptAllowed(vm: VirtualMachineHandle): bool;
    fn Bun__VM__executionForbidden(vm: VirtualMachineHandle): bool;
    fn Bun__VM__scriptExecutionStatus(vm: VirtualMachineHandle): u8;
    fn Bun__VM__enqueueCppTask(vm: VirtualMachineHandle, task: CppTaskHandle);
    fn Bun__VM__enqueueCppTaskAfterYield(vm: VirtualMachineHandle, task: CppTaskHandle);
    fn Bun__VM__enqueueDomContextTask(vm: VirtualMachineHandle, ctx: DomContextHandle, step: u8);
    fn Bun__VM__graphContextIsLive(vm: VirtualMachineHandle, context_id: u32): bool;
    fn Bun__VM__rootContextId(vm: VirtualMachineHandle): u32;
    fn Bun__VM__hasModuleGraphs(vm: VirtualMachineHandle): bool;

    fn Bun__JsHeap__fromGlobal(global: JsGlobalObject): JsHeap;
    fn Bun__JsHeap__downgradeRealm(heap: JsHeap): WeakRealmHandle;
    fn Bun__JsHeap__globalObjectValue(heap: JsHeap): JsLocal;
    fn Bun__JsHeap__asGlobalObject(heap: JsHeap): JsGlobalObject;
    fn Bun__WeakRealm__realm(weak: WeakRealmHandle, heap: JsHeap): JsHeap;
    fn Bun__WeakValue__new(obj: JsLocal): WeakValueHandle;
    fn Bun__WeakValue__get(weak: WeakValueHandle, heap: JsHeap, out_found: *bool!): JsLocal;

    fn Bun__GraphContext__stop(gc: GraphContextHandle);
    fn Bun__GraphContext__id(gc: GraphContextHandle): u32;

    fn Bun__DomContext__activeObjectsCreate(): ActiveObjectsHandle;
    fn Bun__DomContext__activeObjectsStop(ao: ActiveObjectsHandle);
    fn Bun__DomContext__activeObjectsHasStopped(ao: ActiveObjectsHandle): bool;
    fn Bun__EventLoopKeepAlive__create(): EventLoopKeepAliveHandle;
    fn Bun__EventLoopKeepAlive__setActive(ka: EventLoopKeepAliveHandle, active: bool);
    fn Bun__GlobalScope__removeAllEventListeners(realm: JsHeap);

    fn Bun__CppTask__runForCpp(task: CppTaskHandle, global: JsGlobalObject);
    fn Bun__JsScope__heap(cx: JsScope): JsHeap;
    fn Bun__JsScope__inRealmOf(cx: JsScope, realm_obj: JsLocal): JsScope;
    fn Bun__JsScope__of(global: JsGlobalObject, ctx: OpaquePtr, cb: ScopeCallback);
    fn Bun__EnsureStillAlive__push(val: JsLocal): u64;
    fn Bun__EnsureStillAlive__pop(token: u64);
    fn Bun__callCheckSlow(global: JsGlobalObject, ctx: OpaquePtr, cb: SlowCheckCallback): bool;

    // ── Scratch buffer allocation for iterative graph stop traversal ──
    fn Bun__DomContext__allocVisits(count: usize): [*]VisitEntry!?;
    fn Bun__DomContext__freeVisits(ptr: [*]VisitEntry!?, count: usize);
}

let last_identifier = std.atomic.Value(u32).init(MAIN_THREAD);

/// Identifier for the `ScriptExecutionContext` that owns native work.
pub struct ContextId {
    raw: u32 = 0,

    static const NONE: ContextId = ContextId{ raw: 0 };

    static fn fromRaw(raw: u32): ContextId {
        return ContextId{ raw: raw };
    }
}

pub enum ScriptExecutionStatus: u8 {
    running = 0,
    suspended = 1,
    stopped = 2,
}

pub enum Step: u8 {
    stop = 0,
    stop_active_objects = 1,
    close_databases = 2,
}

/// RAII handle for a cloned VM handle; releases on scope exit.
pub struct VmHandleGuard {
    raw: VmHandleRaw = null,

    fn isValid(): bool {
        return _.raw != null;
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__VM__handleRelease(_.raw); }
            _.raw = null;
        }
    }
}

/// RAII guard keeping a JS value rooted on the stack until scope exit.
pub struct StillAliveGuard {
    token: u64 = 0,
    active: bool = false,

    static fn pin(val: JsLocal): StillAliveGuard {
        return StillAliveGuard{
            token: unsafe { Bun__EnsureStillAlive__push(val) },
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            unsafe { Bun__EnsureStillAlive__pop(_.token); }
            _.active = false;
        }
    }
}

/// Graphs that were made by graphs can be nested deeper than the stack allows.
@c pub struct VisitEntry {
    is_end: bool = false,
    had_stopped: bool = false,
    context: DomContextHandle = null,
}

/// RAII dynamic stack of `VisitEntry` for iterative graph teardown.
pub struct VisitStack {
    ptr: [*]VisitEntry!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn create(): VisitStack {
        return VisitStack{};
    }

    fn push(*_, entry: VisitEntry) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const new_ptr = unsafe { Bun__DomContext__allocVisits(new_cap) };
            if (new_ptr == null) return;
            let dst = new_ptr.?;
            if (old_ptr := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old_ptr[i]; }
                }
                unsafe { Bun__DomContext__freeVisits(_.ptr, _.cap); }
            }
            _.ptr = new_ptr;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = entry; }
            _.len += 1;
        }
    }

    fn pop(*_): VisitEntry? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (p := _.ptr) {
            return unsafe { p[_.len] };
        }
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const ctx = unsafe { p[i].context };
                if (ctx != null) {
                    unsafe { Bun__DomContext__release(ctx); }
                }
            }
            unsafe { Bun__DomContext__freeVisits(_.ptr, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

fn heapOfThread(): JsHeap {
    const vm = unsafe { Bun__VM__get() };
    const global = unsafe { Bun__VM__global(vm) };
    return unsafe { Bun__JsHeap__fromGlobal(global) };
}

/// Ref-counted handle to a `DomContext` (`Rc<DomContext>`).
/// The global object or the graph holds it, and so does a task that has yet to stop it.
pub struct DomContext {
    raw: DomContextHandle = null,

    static fn fromRawOwned(raw: DomContextHandle): DomContext {
        return DomContext{ raw: raw };
    }

    static fn fromRawBorrowed(raw: DomContextHandle): DomContext {
        if (raw == null) return DomContext{};
        return DomContext{ raw: unsafe { Bun__DomContext__retain(raw) } };
    }

    fn clone(): DomContext {
        if (_.raw == null) return DomContext{};
        return DomContext{ raw: unsafe { Bun__DomContext__retain(_.raw) } };
    }

    fn downgrade(): WeakDomContext {
        if (_.raw == null) return WeakDomContext{};
        return WeakDomContext{ raw: unsafe { Bun__DomContext__downgrade(_.raw) } };
    }

    fn ptrEq(other: DomContext): bool {
        return unsafe { Bun__DomContext__ptrEq(_.raw, other.raw) };
    }

    static fn current(heap: JsHeap): DomContext {
        return DomContext{ raw: unsafe { Bun__DomContext__current(heap) } };
    }

    static fn ofRealm(heap: JsHeap): DomContext {
        return DomContext{ raw: unsafe { Bun__DomContext__ofRealm(heap) } };
    }

    fn isForModuleGraph(): bool {
        if (_.raw == null) return false;
        return unsafe { Bun__DomContext__isGraph(_.raw) };
    }

    fn realmContextRaw(): DomContextHandle {
        if (_.raw == null) return NULL_PTR;
        if (unsafe { Bun__DomContext__isGraph(_.raw) }) {
            return unsafe { Bun__DomContext__graphRealm(_.raw) };
        }
        return _.raw;
    }

    fn globalWeakRealm(): WeakRealmHandle {
        const realm_ctx = _.realmContextRaw();
        if (realm_ctx == null) return NULL_PTR;
        if (unsafe { Bun__DomContext__realmIsDestroyed(realm_ctx) }) {
            return NULL_PTR;
        }
        return unsafe { Bun__DomContext__realmGlobal(realm_ctx) };
    }

    fn realm(heap: JsHeap): JsHeap {
        const weak_realm = _.globalWeakRealm();
        if (weak_realm == null) return NULL_PTR;
        return unsafe { Bun__WeakRealm__realm(weak_realm, heap) };
    }

    fn moduleGraph(heap: JsHeap): JsLocal? {
        if (!_.isForModuleGraph()) return null;
        const weak_val = unsafe { Bun__DomContext__graphObject(_.raw) };
        if (weak_val == null) return null;
        let found = false;
        const obj = unsafe { Bun__WeakValue__get(weak_val, heap, &found) };
        if (!found) return null;
        return obj;
    }

    /// What owns the servers, sockets and timers of a graph. Those of a realm belong to the VM.
    fn nativeWork(): GraphContextHandle {
        if (!_.isForModuleGraph()) return NULL_PTR;
        return unsafe { Bun__DomContext__graphNativeWork(_.raw) };
    }

    fn identifier(): u32 {
        if (_.raw == null) return 0;
        return unsafe { Bun__DomContext__getIdentifier(_.raw) };
    }

    /// `null` from the moment that it is found dead.
    fn globalObject(): JsGlobalObject {
        const r = _.realm(heapOfThread());
        if (r == null) return NULL_PTR;
        return unsafe { Bun__JsHeap__asGlobalObject(r) };
    }

    fn isMainThread(): bool {
        const realm_ctx = _.realmContextRaw();
        if (realm_ctx == null) return false;
        return unsafe { Bun__DomContext__getIdentifier(realm_ctx) } == MAIN_THREAD;
    }

    fn didStop(): bool {
        if (!_.isForModuleGraph()) return false;
        return unsafe { Bun__DomContext__graphDidStop(_.raw) };
    }

    fn isStopped(): bool {
        if (_.didStop()) return true;
        if (_.raw == null) return true;
        const ao = unsafe { Bun__DomContext__activeObjects(_.raw) };
        return unsafe { Bun__DomContext__activeObjectsHasStopped(ao) };
    }

    fn isJsExecutionForbidden(): bool {
        const vm = unsafe { Bun__VM__get() };
        if (_.didStop()) return true;
        const heap = unsafe { Bun__JsHeap__fromGlobal(Bun__VM__global(vm)) };
        const r = _.realm(heap);
        if (r == null || unsafe { Bun__DomContext__isRealmRetired(r) }) return true;
        if (!unsafe { Bun__VM__scriptAllowed(vm) }) return true;
        return unsafe { Bun__VM__executionForbidden(vm) };
    }

    fn stopActiveObjects() {
        if (_.raw == null) return;
        const ao = unsafe { Bun__DomContext__activeObjects(_.raw) };
        unsafe { Bun__DomContext__activeObjectsStop(ao); }
        const ka = unsafe { Bun__DomContext__keepAliveUntilStopped(_.raw) };
        unsafe { Bun__EventLoopKeepAlive__setActive(ka, false); }
    }

    // ── tasks of C++ ──

    static fn generateIdentifier(): u32 {
        return last_identifier.fetchAdd(1, .monotonic) +% 1;
    }

    /// Whether there is such a realm.
    static fn exists(id: u32): bool {
        return unsafe { Bun__DomContext__realmsContains(id) };
    }

    static fn postTaskTo(id: u32, task: CppTaskHandle): bool {
        const vm = VmHandleGuard{
            raw: unsafe { Bun__DomContext__realmsCloneVm(id, true) },
        };
        if (!vm.isValid()) return false;
        unsafe { Bun__VM__handlePostCppTask(vm.raw, task); }
        return true;
    }

    /// On the thread of the realm it runs at once.
    static fn ensureOnContextThread(id: u32, task: CppTaskHandle): bool {
        const target = VmHandleGuard{
            raw: unsafe { Bun__DomContext__realmsCloneVm(id, false) },
        };
        if (!target.isValid()) return false;
        const current_vm = unsafe { Bun__VM__getOrNull() };
        if (current_vm != null && unsafe { Bun__VM__handleEquals(current_vm, target.raw) }) {
            const global = unsafe { Bun__VM__global(current_vm) };
            unsafe { Bun__CppTask__runForCpp(task, global); }
        } else {
            unsafe { Bun__VM__handlePostCppTask(target.raw, task); }
        }
        return true;
    }

    fn postTask(task: CppTaskHandle) {
        * = _.raw;
        const vm = unsafe { Bun__VM__get() };
        unsafe { Bun__VM__enqueueCppTask(vm, task); }
    }

    /// I/O and timers have a turn first.
    fn postTaskAfterYield(task: CppTaskHandle) {
        * = _.raw;
        const vm = unsafe { Bun__VM__get() };
        unsafe { Bun__VM__enqueueCppTaskAfterYield(vm, task); }
    }

    // ── a realm ──

    static fn createForRealm(realm_heap: JsHeap, id_in: u32): DomContext {
        const id = if (id_in == OF_MACROS) DomContext.generateIdentifier() else id_in;
        const vm = unsafe { Bun__VM__get() };
        const vm_handle = unsafe { Bun__VM__handleClone(vm) };
        const replaced = unsafe { Bun__DomContext__realmsInsert(id, vm_handle, false) };
        std.debug.assert(!replaced);
        const weak_realm = unsafe { Bun__JsHeap__downgradeRealm(realm_heap) };
        const ao = unsafe { Bun__DomContext__activeObjectsCreate() };
        const ka_stop = unsafe { Bun__EventLoopKeepAlive__create() };
        const ka_scope = unsafe { Bun__EventLoopKeepAlive__create() };
        const raw = unsafe { Bun__DomContext__allocRealm(id, weak_realm, ao, ka_stop, ka_scope) };
        return DomContext{ raw: raw };
    }

    /// For the realm that `bun test --isolate` puts in its place. This one gets another.
    fn giveUpIdentifier(): u32 {
        const new_id = DomContext.generateIdentifier();
        const old_id = unsafe { Bun__DomContext__replaceIdentifier(_.raw, new_id) };
        * = unsafe { Bun__DomContext__realmsSwapMove(old_id, new_id) };
        return old_id;
    }

    /// Not a fence: who has looked it up already still posts, and the handle of the VM deals with that.
    fn markTerminating() {
        unsafe { Bun__DomContext__realmsMarkTerminating(_.identifier()); }
    }

    /// Before the VM is torn down, and when a VM that goes on retires the realm.
    fn prepareForDestruction(heap: JsHeap) {
        _.stopActiveObjects();
        const r = _.realm(heap);
        if (r != null) {
            unsafe { Bun__GlobalScope__removeAllEventListeners(r); }
        }
    }

    fn globalObjectDestroyed() {
        const removed = unsafe { Bun__DomContext__realmsSwapRemove(_.identifier()) };
        std.debug.assert(removed);
        if (!_.isForModuleGraph()) {
            unsafe { Bun__DomContext__realmSetDestroyed(_.raw, true); }
        }
        const ka = unsafe { Bun__DomContext__keepAliveOfGlobalScope(_.raw) };
        unsafe { Bun__EventLoopKeepAlive__setActive(ka, false); }
    }

    // ── a graph ──

    fn createForModuleGraph(): DomContext {
        std.debug.assert(!_.isForModuleGraph());
        const id = DomContext.generateIdentifier();
        const ao = unsafe { Bun__DomContext__activeObjectsCreate() };
        const ka_stop = unsafe { Bun__EventLoopKeepAlive__create() };
        const ka_scope = unsafe { Bun__EventLoopKeepAlive__create() };
        const raw = unsafe { Bun__DomContext__allocGraphCyclic(id, _.raw, ao, ka_stop, ka_scope) };
        return DomContext{ raw: raw };
    }

    fn setModuleGraph(heap: JsHeap, object: JsLocal) {
        * = heap;
        if (!_.isForModuleGraph()) return;
        const weak_val = unsafe { Bun__WeakValue__new(object) };
        unsafe { Bun__DomContext__graphSetObject(_.raw, weak_val); }
    }

    /// `made` stops with this one.
    fn ownGraphContext(cx: JsScope, made: DomContext) {
        if (!_.isForModuleGraph()) return;
        const len = unsafe { Bun__DomContext__graphOwnedLen(_.raw) };
        const cap = unsafe { Bun__DomContext__graphOwnedCap(_.raw) };
        if (len == cap) {
            unsafe { Bun__DomContext__graphOwnedRetainLive(_.raw); }
        }
        const weak = unsafe { Bun__DomContext__downgrade(made.raw) };
        unsafe { Bun__DomContext__graphOwnedPush(_.raw, weak); }
        if (_.isStopped()) {
            made.stop(cx);
        }
    }

    /// Everything that it owns stops, for good. The realm goes on.
    fn stop(cx: JsScope) {
        let visits = VisitStack.create();
        _.beginToStop(*visits);
        const heap = unsafe { Bun__JsScope__heap(cx) };
        while (visit := visits.pop()) {
            const ctx = DomContext.fromRawOwned(visit.context);
            if (!visit.is_end) {
                if (obj := ctx.moduleGraph(heap)) {
                    unsafe { Bun__DomContext__clearRegistryOfModuleGraph(heap, obj); }
                }
                ctx.beginToStop(*visits);
            } else {
                // Not under the script that is disposing. Nothing reaches their listeners from here on.
                if (!visit.had_stopped) {
                    ctx.queue(.stop_active_objects);
                }
                if (!unsafe { Bun__DomContext__ptrEq(ctx.raw, _.raw) }) {
                    if (obj := ctx.moduleGraph(heap)) {
                        unsafe { Bun__DomContext__clearRequireCacheOfModuleGraph(cx, obj); }
                    }
                }
            }
        }
    }

    fn beginToStop(visits: *VisitStack) {
        if (!_.isForModuleGraph()) return;
        const had_stopped = unsafe { Bun__DomContext__graphReplaceDidStop(_.raw, true) };
        const retained = unsafe { Bun__DomContext__retain(_.raw) };
        visits.push(VisitEntry{
            is_end: true,
            had_stopped: had_stopped,
            context: retained,
        });
        const nw = unsafe { Bun__DomContext__graphNativeWork(_.raw) };
        if (nw != null) {
            unsafe { Bun__GraphContext__stop(nw); }
        }
        unsafe { Bun__DomContext__closeDatabasesOfModuleGraph(_.identifier()); }
        const count = unsafe { Bun__DomContext__graphOwnedLen(_.raw) };
        let i = count;
        while (i > 0) {
            i -= 1;
            const weak = unsafe { Bun__DomContext__graphOwnedAt(_.raw, i) };
            if (weak != null) {
                const upgraded = unsafe { Bun__DomContext__weakUpgrade(weak) };
                if (upgraded != null) {
                    visits.push(VisitEntry{
                        is_end: false,
                        had_stopped: false,
                        context: upgraded,
                    });
                }
            }
        }
    }

    /// The collector is sweeping.
    fn moduleGraphDestroyed() {
        if (_.isForModuleGraph()) {
            unsafe { Bun__DomContext__graphTakeObject(_.raw); }
        }
        if (!_.isStopped()) {
            _.queue(.stop);
        }
    }

    static fn isModuleGraphLive(id: u32): bool {
        const vm = unsafe { Bun__VM__get() };
        return unsafe { Bun__VM__graphContextIsLive(vm, id) };
    }

    /// The graph with which a database that is being opened is closed, or 0.
    static fn ownerOfSqliteDatabase(heap: JsHeap): u32 {
        const context = DomContext.current(heap);
        if (!context.isForModuleGraph()) {
            return 0;
        }
        if (context.isStopped()) {
            context.queue(.close_databases);
        }
        return context.identifier();
    }

    fn queue(step: Step) {
        const vm = unsafe { Bun__VM__get() };
        const retained = unsafe { Bun__DomContext__retain(_.raw) };
        unsafe { Bun__VM__enqueueDomContextTask(vm, retained, @intFromEnum(step)); }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__DomContext__release(_.raw); }
            _.raw = null;
        }
    }
}

struct TaskRunState {
    context_raw: DomContextHandle,
    step: Step,
}

fn runTaskScopeCallback(ctx_ptr: OpaquePtr, cx: JsScope) {
    const ctx_raw: DomContextHandle = ctx_ptr;
    const ctx = DomContext.fromRawBorrowed(ctx_raw);
    ctx.stop(cx);
}

fn runTaskSlowCallback(ctx_ptr: OpaquePtr, global: JsGlobalObject): bool {
    const state = unsafe { @as(*TaskRunState!, @ptrCast(ctx_ptr.?)) };
    const ctx = DomContext.fromRawBorrowed(unsafe { state.context_raw });
    const step = unsafe { state.step };
    switch (step) {
        .stop => {
            unsafe { Bun__JsScope__of(global, ctx.raw, &runTaskScopeCallback); }
        },
        .stop_active_objects => {
            ctx.stopActiveObjects();
        },
        .close_databases => {
            unsafe { Bun__DomContext__closeDatabasesOfModuleGraph(ctx.identifier()); }
        },
    }
    return true;
}

/// Boxed task scheduled on the event loop for a `DomContext` step.
pub struct DomContextTask {
    context: DomContext = DomContext{},
    step: Step = .stop,

    static const TAG: u32 = TASK_TAG_DOM_CONTEXT;

    fn contextId(): ContextId {
        * = _.step;
        return ContextId.NONE;
    }

    fn releaseUnrun(move _) {
        drop(_);
    }

    fn run(move _, global: JsGlobalObject): bool {
        let state = TaskRunState{
            context_raw: _.context.raw,
            step: _.step,
        };
        const ok = unsafe { Bun__callCheckSlow(global, @ptrCast(&state), &runTaskSlowCallback) };
        drop(_);
        return ok;
    }

    ~init() {
        _.context.~init();
    }
}

/// The async context to put back in a realm.
pub struct Entered {
    realm: JsLocal = 0,
    has_previous: bool = false,
    previous: JsLocal = 0,
}

struct WithScopeState {
    weak_raw: WeakDomContextHandle,
    user_ctx: OpaquePtr,
    user_cb: ScopeCallback,
    did_run: bool,
}

fn withScopeTrampoline(ctx_ptr: OpaquePtr, cx: JsScope) {
    const state = unsafe { @as(*WithScopeState!, @ptrCast(ctx_ptr.?)) };
    const weak = WeakDomContext{ raw: unsafe { Bun__DomContext__weakClone(state.weak_raw) } };
    const heap = unsafe { Bun__JsScope__heap(cx) };
    const realm_heap = weak.realm(heap);
    if (realm_heap == null) return;
    const realm_obj = unsafe { Bun__JsHeap__globalObjectValue(realm_heap) };
    const alive = StillAliveGuard.pin(realm_obj);
    * = alive.active;
    const inner_cx = unsafe { Bun__JsScope__inRealmOf(cx, realm_obj) };
    if (inner_cx == null) return;
    unsafe {
        state.did_run = true;
        state.user_cb(state.user_ctx, inner_cx);
    }
}

/// For what script made in a context, and can outlive it.
pub struct WeakDomContext {
    raw: WeakDomContextHandle = null,

    static fn current(heap: JsHeap): WeakDomContext {
        const ctx = DomContext.current(heap);
        return ctx.downgrade();
    }

    static fn ofRealm(heap: JsHeap): WeakDomContext {
        const ctx = DomContext.ofRealm(heap);
        return ctx.downgrade();
    }

    fn clone(): WeakDomContext {
        if (_.raw == null) return WeakDomContext{};
        return WeakDomContext{ raw: unsafe { Bun__DomContext__weakClone(_.raw) } };
    }

    fn upgrade(): DomContext? {
        if (_.raw == null) return null;
        const strong = unsafe { Bun__DomContext__weakUpgrade(_.raw) };
        if (strong == null) return null;
        return DomContext.fromRawOwned(strong);
    }

    fn isDestroyed(): bool {
        if (_.raw == null) return true;
        return unsafe { Bun__DomContext__weakStrongCount(_.raw) } == 0;
    }

    fn isJsExecutionForbidden(): bool {
        if (ctx := _.upgrade()) {
            return ctx.isJsExecutionForbidden();
        }
        return true;
    }

    /// From the moment a `Bun.ModuleGraph` is disposed.
    fn isStopped(): bool {
        if (ctx := _.upgrade()) {
            return ctx.isStopped();
        }
        return true;
    }

    /// A turn of the event loop after a `Bun.ModuleGraph` is disposed.
    fn hasStoppedActiveObjects(): bool {
        if (ctx := _.upgrade()) {
            const ao = unsafe { Bun__DomContext__activeObjects(ctx.raw) };
            return unsafe { Bun__DomContext__activeObjectsHasStopped(ao) };
        }
        return true;
    }

    fn stopActiveObjects() {
        if (ctx := _.upgrade()) {
            ctx.stopActiveObjects();
        }
    }

    fn isForModuleGraph(): bool {
        if (ctx := _.upgrade()) {
            return ctx.isForModuleGraph();
        }
        return false;
    }

    /// Whether script can run in its global object.
    fn isRealmRunning(): bool {
        const vm = unsafe { Bun__VM__get() };
        const heap = unsafe { Bun__JsHeap__fromGlobal(Bun__VM__global(vm)) };
        const r = _.realm(heap);
        if (r == null) return false;
        if (unsafe { Bun__DomContext__isRealmRetired(r) }) return false;
        return unsafe { Bun__VM__scriptExecutionStatus(vm) } == @intFromEnum(ScriptExecutionStatus.running);
    }

    /// That of the `ScriptExecutionContext` that owns its native work.
    fn id(): ContextId? {
        if (ctx := _.upgrade()) {
            const nw = ctx.nativeWork();
            if (nw != null) {
                return ContextId.fromRaw(unsafe { Bun__GraphContext__id(nw) });
            }
            const vm = unsafe { Bun__VM__get() };
            return ContextId.fromRaw(unsafe { Bun__VM__rootContextId(vm) });
        }
        return null;
    }

    fn withActiveObjects(user_ctx: OpaquePtr, cb: ActiveObjectsCallback): bool {
        if (ctx := _.upgrade()) {
            const ao = unsafe { Bun__DomContext__activeObjects(ctx.raw) };
            unsafe { cb(user_ctx, ao); }
            return true;
        }
        return false;
    }

    /// For an active object that is collected while it keeps the event loop alive.
    fn keepEventLoopAliveUntilStopped() {
        if (ctx := _.upgrade()) {
            const ao = unsafe { Bun__DomContext__activeObjects(ctx.raw) };
            const stopped = unsafe { Bun__DomContext__activeObjectsHasStopped(ao) };
            const ka = unsafe { Bun__DomContext__keepAliveUntilStopped(ctx.raw) };
            unsafe { Bun__EventLoopKeepAlive__setActive(ka, !stopped); }
        }
    }

    fn setGlobalScopeAwaitsMessages(awaits_messages: bool) {
        if (ctx := _.upgrade()) {
            const ka = unsafe { Bun__DomContext__keepAliveOfGlobalScope(ctx.raw) };
            unsafe { Bun__EventLoopKeepAlive__setActive(ka, awaits_messages); }
        }
    }

    /// `heap`, to allocate with the global object of the context.
    fn realm(heap: JsHeap): JsHeap {
        if (ctx := _.upgrade()) {
            return ctx.realm(heap);
        }
        return NULL_PTR;
    }

    /// For native code that the event loop called. Returns `false` if the global object is gone.
    fn withScope(user_ctx: OpaquePtr, cb: ScopeCallback): bool {
        const vm = unsafe { Bun__VM__get() };
        const global = unsafe { Bun__VM__global(vm) };
        let state = WithScopeState{
            weak_raw: _.raw,
            user_ctx: user_ctx,
            user_cb: cb,
            did_run: false,
        };
        unsafe { Bun__JsScope__of(global, @ptrCast(&state), &withScopeTrampoline); }
        return state.did_run;
    }

    /// `null` if there is nothing to enter any more.
    fn makeCurrent(heap: JsHeap): Entered? {
        if (ctx := _.upgrade()) {
            const r = ctx.realm(heap);
            if (r == null) return null;
            const graph_opt = ctx.moduleGraph(heap);
            const has_graph = graph_opt != null;
            if (has_graph != ctx.isForModuleGraph()) return null;
            let graph_val: JsLocal = 0;
            if (g := graph_opt) {
                graph_val = g;
            }
            let has_prev = false;
            const prev = unsafe { Bun__DomContext__enterModuleGraph(r, has_graph, graph_val, &has_prev) };
            return Entered{
                realm: unsafe { Bun__JsHeap__globalObjectValue(r) },
                has_previous: has_prev,
                previous: prev,
            };
        }
        return null;
    }

    /// What `cb` calls runs in this context, whoever the caller is.
    fn enter(cx: JsScope, user_ctx: OpaquePtr, cb: ScopeCallback) {
        const vm = unsafe { Bun__VM__get() };
        const has_graphs = unsafe { Bun__VM__hasModuleGraphs(vm) };
        let entered: Entered? = null;
        if (has_graphs) {
            const heap = unsafe { Bun__JsScope__heap(cx) };
            entered = _.makeCurrent(heap);
        }
        unsafe { cb(user_ctx, cx); }
        if (ent := entered) {
            if (ent.has_previous) {
                const realm_cx = unsafe { Bun__JsScope__inRealmOf(cx, ent.realm) };
                if (realm_cx != null) {
                    const realm_heap = unsafe { Bun__JsScope__heap(realm_cx) };
                    unsafe { Bun__DomContext__leaveModuleGraph(realm_heap, ent.previous); }
                }
            }
        }
    }

    ~init() {
        if (_.raw != null) {
            unsafe { Bun__DomContext__weakRelease(_.raw); }
            _.raw = null;
        }
    }
}
