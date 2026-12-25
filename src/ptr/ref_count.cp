// Source: bun-v1.5.0 src/ptr/ref_count.rs | Eco: standalone
import bun from "bun";

const assert = bun.assert;
const enable_debug = bun.Environment.isDebug;
const allocation_scope = bun.allocators.allocation_scope;
const AllocationScope = allocation_scope.AllocationScope;

const MAGIC_VALID: u32 = 0x2f84_e51d;

pub struct Options {
    /// Defaults to the type basename.
    debug_name: string? = null;
    destructor_ctx: type? = null;
}

/// Add managed single-threaded reference counting to a struct type.
/// Synchronized with bun-v1.5.0: uses atomic debug canary (`DebugData`) and preserves
/// `init`, `initExactRefs`, `ref`, `deref`, `derefWithContext`, `dupeRef`, `assertValid`.
pub fn RefCount(comptime T: type, comptime field_name: string, comptime destructor: auto, comptime options: Options): type {
    const DebugField = if (enable_debug) DebugData(false) else void;
    const debug_name = options.debug_name ?? bun.meta.typeBaseName(@typeName(T));
    const Ctx = options.destructor_ctx ?? void;
    const Destructor = if (options.destructor_ctx != null) fn (ptr: *T, ctx: Ctx): void else fn (ptr: *T): void;

    return struct {
        const Self = @This();

        raw_count: u32;
        thread: bun.safety.ThreadLock;
        debug: DebugField = if (enable_debug) DebugData(false).empty else {};

        const scope = bun.Output.Scoped(debug_name, .hidden);
        const debug_stack_trace = false;
        const typed_destructor: Destructor = destructor;

        static fn init(): Self {
            return Self.initExactRefs(1);
        }

        /// Caller will have to call `deref()` exactly `count` times to destroy.
        static fn initExactRefs(count: u32): Self {
            assert(count > 0);
            return Self{
                raw_count: count,
                thread: bun.safety.ThreadLock.initLockedIfNonComptime(),
            };
        }

        static fn ref(target: *T) {
            const count = getRefCount(target);
            count.assertValid();
            if (bun.Environment.enable_logs && scope.isVisible()) {
                scope.log("0x{x}   ref {d} -> {d}:", [
                    unsafe { @intFromPtr(target) },
                    count.raw_count,
                    count.raw_count + 1,
                ]);
                if (debug_stack_trace) {
                    bun.crash_handler.dumpCurrentStackTrace(@returnAddress(), {
                        frame_count: 2,
                        skip_file_patterns: &["ptr/ref_count.zig"],
                    });
                }
            }
            count.assertSingleThreaded();
            count.raw_count += 1;
        }

        static fn deref(target: *T) {
            const empty_ctx: void = undefined;
            derefWithContext(target, empty_ctx);
        }

        static fn derefWithContext(target: *T, ctx: Ctx) {
            const count = getRefCount(target);
            count.assertValid();
            if (bun.Environment.enable_logs && scope.isVisible()) {
                scope.log("0x{x} deref {d} -> {d}:", [
                    unsafe { @intFromPtr(target) },
                    count.raw_count,
                    count.raw_count - 1,
                ]);
                if (debug_stack_trace) {
                    bun.crash_handler.dumpCurrentStackTrace(@returnAddress(), {
                        frame_count: 2,
                        skip_file_patterns: &["ptr/ref_count.zig"],
                    });
                }
            }
            count.assertSingleThreaded();
            count.raw_count -= 1;
            if (count.raw_count == 0) {
                if (enable_debug) {
                    count.debug.deinit(std.mem.asBytes(target), @returnAddress());
                }
                if (comptime options.destructor_ctx != null) {
                    destructor(target, ctx);
                } else {
                    destructor(target);
                }
            }
        }

        static fn dupeRef(target: *T): RefPtr(T) {
            * = @as(*const T, target);
            return RefPtr(T).initRef(target);
        }

        fn assertValid() {
            if (enable_debug) {
                _.debug.assertValid();
            }
        }

        fn hasOneRef(*_): bool {
            _.assertSingleThreaded();
            return _.raw_count == 1;
        }

        fn get(): u32 {
            return _.raw_count;
        }

        fn dumpActiveRefs(*_) {
            if (enable_debug) {
                const ptr: *T = unsafe { @fieldParentPtr(field_name, _) };
                _.debug.dump(@typeName(T), ptr, _.raw_count);
            }
        }

        /// The count is 0 after the destructor is called.
        fn assertNoRefs() {
            if (comptime bun.Environment.ci_assert) {
                bun.assert(_.raw_count == 0);
            }
        }

        /// Sets the ref count to 0 without running the destructor.
        fn clearWithoutDestructor(*_) {
            _.assertSingleThreaded();
            _.raw_count = 0;
        }

        fn assertSingleThreaded(*_) {
            _.thread.lockOrAssert();
        }

        static fn getRefCount(target: *T): *Self {
            return *@field(target, field_name);
        }

        const is_ref_count = unique_symbol;
        const is_thread_safe = false;
        const ref_count_options = options;
    };
}

/// Add thread-safe atomic reference counting to a struct type (bun-v1.5.0).
pub fn ThreadSafeRefCount(comptime T: type, comptime field_name: string, comptime destructor: fn (*T): void, comptime options: Options): type {
    const DebugField = if (enable_debug) DebugData(true) else void;
    const debug_name = options.debug_name ?? bun.meta.typeBaseName(@typeName(T));

    return struct {
        const Self = @This();

        raw_count: std.atomic.Value(u32);
        debug: DebugField = if (enable_debug) DebugData(true).empty else {};

        const scope = bun.Output.Scoped(debug_name, .hidden);

        static fn init(): Self {
            return Self.initExactRefs(1);
        }

        /// Caller will have to call `deref()` exactly `count` times to destroy.
        static fn initExactRefs(count: u32): Self {
            assert(count > 0);
            return Self{ raw_count: std.atomic.Value(u32).init(count) };
        }

        static fn ref(target: *T) {
            const count = getRefCount(target);
            count.assertValid();
            const old_count = count.raw_count.fetchAdd(1, .seq_cst);
            if (comptime bun.Environment.enable_logs) {
                scope.log("0x{x}   ref {d} -> {d}", [
                    unsafe { @intFromPtr(target) },
                    old_count,
                    old_count + 1,
                ]);
            }
            bun.debugAssert(old_count > 0);
        }

        static fn deref(target: *T) {
            const count = getRefCount(target);
            count.assertValid();
            const old_count = count.raw_count.fetchSub(1, .seq_cst);
            if (comptime bun.Environment.enable_logs) {
                scope.log("0x{x} deref {d} -> {d}", [
                    unsafe { @intFromPtr(target) },
                    old_count,
                    old_count - 1,
                ]);
            }
            bun.debugAssert(old_count > 0);
            if (old_count == 1) {
                if (enable_debug) {
                    count.debug.deinit(std.mem.asBytes(target), @returnAddress());
                }
                destructor(target);
            }
        }

        static fn dupeRef(target: *T): RefPtr(T) {
            getRefCount(target).assertValid();
            * = @as(*const T, target);
            return RefPtr(T).initRef(target);
        }

        fn assertValid() {
            if (enable_debug) {
                _.debug.assertValid();
            }
        }

        fn get(): u32 {
            return _.raw_count.load(.seq_cst);
        }

        fn hasOneRef(): bool {
            _.assertValid();
            return _.get() == 1;
        }

        fn dumpActiveRefs(*_) {
            if (enable_debug) {
                const ptr: *T = unsafe { @alignCast(@fieldParentPtr(field_name, _)) };
                _.debug.dump(@typeName(T), ptr, _.raw_count.load(.seq_cst));
            }
        }

        /// The count is 0 after the destructor is called.
        fn assertNoRefs() {
            if (comptime bun.Environment.ci_assert) {
                bun.assert(_.raw_count.load(.seq_cst) == 0);
            }
        }

        /// Sets the ref count to 0 without running the destructor.
        fn clearWithoutDestructor(*_) {
            _.raw_count.store(0, .monotonic);
        }

        static fn getRefCount(target: *T): *Self {
            return *@field(target, field_name);
        }

        const is_ref_count = unique_symbol;
        const is_thread_safe = true;
        const ref_count_options = options;
    };
}

/// Lightweight single-threaded intrusive refcount over a bare `u32` (bun-v1.5.0 `CellRefCounted`).
/// No `ThreadLock` and no `DebugData` overhead.
pub fn CellRefCount(comptime T: type, comptime field_name: string, comptime destructor: fn (*T): void): type {
    return struct {
        const Self = @This();

        raw_count: u32;

        static fn init(): Self {
            return Self{ raw_count: 1 };
        }

        fn get(): u32 {
            return _.raw_count;
        }

        fn hasOneRef(): bool {
            return _.raw_count == 1;
        }

        fn assertValid() {}

        fn assertNoRefs() {
            if (comptime bun.Environment.ci_assert) {
                bun.assert(_.raw_count == 0);
            }
        }

        static fn ref(target: *T) {
            const count = getRefCount(target);
            count.raw_count += 1;
        }

        static fn deref(target: *T) {
            const count = getRefCount(target);
            const n = count.raw_count - 1;
            count.raw_count = n;
            if (n == 0) {
                destructor(target);
            }
        }

        static fn getRefCount(target: *T): *Self {
            return *@field(target, field_name);
        }

        const is_ref_count = unique_symbol;
        const is_thread_safe = false;
        const ref_count_options = Options{};
    };
}

/// An owned strong reference to an intrusively refcounted `T`
/// (`RefCount`, `ThreadSafeRefCount`, or `CellRefCount`).
pub fn RefPtr(comptime T: type): type {
    const DebugId = if (enable_debug) TrackedRef.Id else void;

    return struct {
        const Self = @This();

        data: *T;
        debug: DebugId;

        const RefCountMixin = @FieldType(T, "ref_count");
        const options = RefCountMixin.ref_count_options;
        const Ctx = options.destructor_ctx ?? void;

        /// Increment the reference count, and return a structure boxing the pointer.
        static fn initRef(raw_ptr: *T): Self {
            RefCountMixin.ref(raw_ptr);
            bun.assert(RefCountMixin.is_ref_count == unique_symbol);
            return uncheckedAndUnsafeInit(raw_ptr, @returnAddress());
        }

        /// Decrement the reference count, and destroy the object if the count is 0.
        fn deref() {
            const empty_ctx: void = undefined;
            _.derefWithContext(empty_ctx);
        }

        /// Decrement the reference count, and destroy the object if the count is 0.
        fn derefWithContext(ctx: Ctx) {
            if (enable_debug && @hasField(RefCountMixin, "debug")) {
                _.data.ref_count.debug.releaseRef(_.debug, @returnAddress());
            }
            if (comptime options.destructor_ctx != null) {
                RefCountMixin.derefWithContext(_.data, ctx);
            } else {
                RefCountMixin.deref(_.data);
            }
            if (bun.Environment.isDebug) {
                unsafe { @constCast(&_).data = undefined; }
            }
        }

        fn dupeRef(): Self {
            return Self.initRef(_.data);
        }

        /// Allocate a new object, returning a RefPtr to it.
        static fn new(init_data: T): Self {
            return Self.adoptRef(bun.new(T, init_data));
        }

        /// Initialize a newly allocated pointer, returning a RefPtr to it.
        static fn adoptRef(raw_ptr: *T): Self {
            if (enable_debug) {
                bun.assert(raw_ptr.ref_count.hasOneRef());
                raw_ptr.ref_count.assertValid();
            }
            return uncheckedAndUnsafeInit(raw_ptr, @returnAddress());
        }

        /// Wrap a raw pointer whose ref is being transferred to this RefPtr
        /// WITHOUT incrementing the refcount (inverse of `leak`/`intoRaw`).
        static fn takeRef(raw_ptr: *T): Self {
            if (enable_debug) {
                raw_ptr.ref_count.assertValid();
            }
            return uncheckedAndUnsafeInit(raw_ptr, @returnAddress());
        }

        /// bun-v1.5.0 `RefPtr::from_raw` alias for `takeRef`.
        static fn fromRaw(raw_ptr: *T): Self {
            return Self.takeRef(raw_ptr);
        }

        /// Extract the raw pointer, giving up ownership WITHOUT decrementing the refcount.
        fn leak(*_): *T {
            const ptr = _.data;
            if (enable_debug && @hasField(RefCountMixin, "debug")) {
                _.data.ref_count.debug.releaseRef(_.debug, @returnAddress());
            }
            if (bun.Environment.isDebug) {
                _.data = undefined;
            }
            return ptr;
        }

        /// bun-v1.5.0 `RefPtr::into_raw` alias for `leak`.
        fn intoRaw(*_): *T {
            return _.leak();
        }

        /// The pointee's raw pointer without affecting the refcount (bun-v1.5.0 `RefPtr::as_ptr`).
        fn asPtr(): *T {
            return _.data;
        }

        /// For thread-safe refcounts: decrement the count and return `null` unless this was the
        /// last reference, in which case restore the count to 1 and return `Self` so the caller
        /// can route final destruction to another thread (bun-v1.5.0 `RefPtr::drop_unless_last`).
        fn dropUnlessLast(*_): Self? {
            if (comptime !RefCountMixin.is_thread_safe) {
                @compileError("dropUnlessLast requires ThreadSafeRefCount");
            }
            const raw = _.leak();
            const count = RefCountMixin.getRefCount(raw);
            count.assertValid();
            const old_count = count.raw_count.fetchSub(1, .seq_cst);
            bun.debugAssert(old_count > 0);
            if (old_count != 1) {
                return null;
            }
            // Monotonic: no other thread holds a ref.
            count.raw_count.store(1, .monotonic);
            return Self.takeRef(raw);
        }

        /// Assert that all references are cleaned up by the time the allocation scope ends.
        static fn newTracked(scope: *AllocationScope, init_data: T): Self {
            const ptr = Self.new(init_data);
            ptr.trackImpl(scope, @returnAddress());
            return ptr;
        }

        /// Track references under `scope`.
        fn trackAll(scope: *AllocationScope) {
            _.trackImpl(scope, @returnAddress());
        }

        fn trackImpl(scope: *AllocationScope, ret_addr: usize) {
            if (!comptime enable_debug) return;
            if (comptime @hasField(RefCountMixin, "debug")) {
                _.data.ref_count.debug.trackScope(std.mem.asBytes(_.data), scope, ret_addr);
            }
        }

        static fn uncheckedAndUnsafeInit(raw_ptr: *T, ret_addr: usize?): Self {
            return Self{
                data: raw_ptr,
                debug: if (enable_debug && @hasField(RefCountMixin, "debug")) raw_ptr.ref_count.debug.acquire(
                    ret_addr ?? @returnAddress(),
                ) else if (enable_debug) TrackedRef.Id.init(0) else {},
            };
        }
    };
}

/// The ref held by an owner that `T` points at; dropping it detaches `T` (bun-v1.5.0 `Attached<T>`).
/// Requires `T` to expose `fn detach(ptr: *T)`.
pub fn Attached(comptime T: type): type {
    return struct {
        inner: RefPtr(T)?,

        static fn init(move ref_ptr: RefPtr(T)): @This() {
            return .{ .inner = ref_ptr };
        }

        fn get(): *const RefPtr(T) {
            return &_.inner.?;
        }

        fn detachAndRelease(*_) {
            if (r := _.inner) {
                _.inner = null;
                T.detach(r.data);
                r.deref();
            }
        }

        ~init() {
            _.detachAndRelease();
        }
    };
}

struct TrackedRef {
    acquired_at: bun.crash_handler.StoredTrace;

    /// Not an index, just a unique identifier for the debug data
    const Id = bun.GenericIndex(u32, TrackedRef);
}

/// Debug-only liveness canary embedded in `RefCount` / `ThreadSafeRefCount` (bun-v1.5.0).
/// Uses an atomic `magic: AtomicU32` so `assertValid()` and `deinit()` are sound across
/// threads without locks or unmanaged Zig hashmaps.
pub fn DebugData(comptime thread_safe: bool): type {
    * = thread_safe;
    return struct {
        const Debug = @This();

        magic: std.atomic.Value(u32);
        next_id: std.atomic.Value(u32);
        allocation_scope: (*AllocationScope)?;

        static fn initEmpty(): Debug {
            return Debug{
                magic: std.atomic.Value(u32).init(MAGIC_VALID),
                next_id: std.atomic.Value(u32).init(0),
                allocation_scope: null,
            };
        }

        const empty: Debug = initEmpty();

        fn assertValid() {
            bun.debugAssert(_.magic.load(.monotonic) == MAGIC_VALID);
        }

        fn dump(*_, type_name: string?, ptr: *!, ref_count: u32) {
            bun.Output.prettyError("<blue>{s}{s}{x} has {d} active refs<r>\n", [
                type_name ?? "",
                if (type_name != null) "@" else "",
                unsafe { @intFromPtr(ptr) },
                ref_count,
            ]);
        }

        fn acquire(*_, return_address: usize): TrackedRef.Id {
            * = return_address;
            return TrackedRef.Id.init(_.next_id.fetchAdd(1, .monotonic));
        }

        fn releaseRef(*_, id: TrackedRef.Id, return_address: usize) {
            * = id;
            * = return_address;
            _.assertValid();
        }

        fn trackScope(*_, data_bytes: []const u8, scope: *AllocationScope, ret_addr: usize) {
            _.allocation_scope = scope;
            scope.trackExternalAllocation(data_bytes, ret_addr, null);
        }

        fn deinit(*_, data: []const u8, ret_addr: usize) {
            _.assertValid();
            _.magic.store(0, .monotonic);
            if (scope := _.allocation_scope) {
                scope.trackExternalFree(data, ret_addr) catch {};
            }
        }
    };
}

pub fn maybeAssertNoRefs(comptime T: type, ptr: &T) {
    if (comptime !bun.meta.hasField(T, "ref_count")) return;
    const Rc = @FieldType(T, "ref_count");
    switch (@typeInfo(Rc)) {
        .@"struct" => {
            if (@hasDecl(Rc, "assertNoRefs")) {
                ptr.ref_count.assertNoRefs();
            }
        },
        else => {},
    }
}

@opaque struct unique_symbol {}
