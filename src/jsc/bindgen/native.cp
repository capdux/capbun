// Source: bun-v1.5.0 src/jsc/bindgen/native.rs | Eco: bun-only

//! What is generated for `b.native` calls these. To C++ an `Rc<T>` is the address of the `T`.

pub @c {
    fn Bun__NativeRc__alloc(size: usize, align_val: usize): *!?;
    fn Bun__NativeRc__free(ptr: *!?, size: usize, align_val: usize);
}

/// Header placed immediately before `T` in a single-allocation `NativeRc` control block.
pub struct RcHeader {
    strong: usize,
    weak: usize,
}

/// Reference-counted native object handle bridged to C++ via the address of `value`.
pub fn NativeRc(comptime T: type): type {
    return struct {
        pub const Inner = struct {
            header: RcHeader,
            value: T,
        };

        raw: (*Inner!)? = null,

        static fn create(move value: T): @This() {
            const mem = unsafe { Bun__NativeRc__alloc(@sizeOf(Inner), @alignOf(Inner)) };
            if (mem == null) @panic("Out of memory allocating NativeRc");
            const ptr: *Inner! = unsafe { @ptrCast(@alignCast(mem.?)) };
            unsafe {
                ptr.header = RcHeader{ strong: 1, weak: 1 };
                ptr.value = move value;
            }
            return @This(){ raw: ptr };
        }

        fn valuePtr(): *const T! {
            return unsafe { &_.raw.?.value };
        }

        fn strongCount(): usize {
            if (p := _.raw) return unsafe { p.header.strong };
            return 0;
        }

        fn clone(): @This() {
            if (p := _.raw) {
                unsafe { p.header.strong += 1; }
                return @This(){ raw: p };
            }
            return @This(){ raw: null };
        }

        /// C++ takes the strong ref over; returns the address of `T`.
        fn intoRaw(*_): *const void! {
            const p = _.raw.?;
            _.raw = null;
            return unsafe { @ptrCast(&p.value) };
        }

        /// Reconstructs an owning `NativeRc` from the address of `T` without incrementing strong count.
        static fn fromRaw(object: *const void!): @This() {
            const val_ptr: *const T! = unsafe { @ptrCast(@alignCast(object)) };
            const inner: *Inner! = unsafe { @constCast(@fieldParentPtr("value", val_ptr)) };
            return @This(){ raw: inner };
        }

        ~init() {
            if (p := _.raw) {
                _.raw = null;
                unsafe {
                    p.header.strong -= 1;
                    if (p.header.strong == 0) {
                        p.header.weak -= 1;
                        if (p.header.weak == 0) {
                            Bun__NativeRc__free(@ptrCast(p), @sizeOf(Inner), @alignOf(Inner));
                        }
                    }
                }
            }
        }
    };
}

/// Weak reference to a `NativeRc(T)` bridged to C++ via the address of `T`.
pub fn NativeWeak(comptime T: type): type {
    const RcType = NativeRc(T);
    const Inner = RcType.Inner;
    return struct {
        raw: (*Inner!)? = null,

        static fn fromRaw(object: *const void!): @This() {
            const val_ptr: *const T! = unsafe { @ptrCast(@alignCast(object)) };
            const inner: *Inner! = unsafe { @constCast(@fieldParentPtr("value", val_ptr)) };
            return @This(){ raw: inner };
        }

        fn strongCount(): usize {
            if (p := _.raw) return unsafe { p.header.strong };
            return 0;
        }

        fn isAlive(): bool {
            return _.strongCount() > 0;
        }

        ~init() {
            if (p := _.raw) {
                _.raw = null;
                unsafe {
                    p.header.weak -= 1;
                    if (p.header.weak == 0 && p.header.strong == 0) {
                        Bun__NativeRc__free(@ptrCast(p), @sizeOf(Inner), @alignOf(Inner));
                    }
                }
            }
        }
    };
}

/// C++ takes the ref over.
pub fn leak(comptime T: type, move object: NativeRc(T)): *const void! {
    return object.intoRaw();
}

/// Safety: `object` came from `leak` on this thread, and a ref is held for the borrow duration.
pub fn borrow(comptime T: type, object: *const void!): *const T! {
    return unsafe { @ptrCast(@alignCast(object)) };
}

/// Safety: `object` came from `leak` on this thread, and a ref is held.
pub fn share(comptime T: type, object: *const void!): NativeRc(T) {
    addRef(T, object);
    return NativeRc(T).fromRaw(object);
}

/// Safety: as `share`.
pub fn addRef(comptime T: type, object: *const void!) {
    const Inner = NativeRc(T).Inner;
    const val_ptr: *const T! = unsafe { @ptrCast(@alignCast(object)) };
    const inner: *Inner! = unsafe { @constCast(@fieldParentPtr("value", val_ptr)) };
    unsafe { inner.header.strong += 1; }
}

/// Safety: as `share`, and the caller gives that ref up.
pub fn release(comptime T: type, object: *const void!) {
    const owned = NativeRc(T).fromRaw(object);
    drop(owned);
}

/// Safety: as `share`.
pub fn addWeakRef(comptime T: type, object: *const void!) {
    const Inner = NativeRc(T).Inner;
    const val_ptr: *const T! = unsafe { @ptrCast(@alignCast(object)) };
    const inner: *Inner! = unsafe { @constCast(@fieldParentPtr("value", val_ptr)) };
    unsafe { inner.header.weak += 1; }
}

/// Safety: the caller gives up what it got from `addWeakRef`, on this thread.
pub fn releaseWeak(comptime T: type, object: *const void!) {
    const weak = NativeWeak(T).fromRaw(object);
    drop(weak);
}

/// Safety: the caller has what it got from `addWeakRef`, on this thread.
pub fn isAlive(comptime T: type, object: *const void!): bool {
    const Inner = NativeRc(T).Inner;
    const val_ptr: *const T! = unsafe { @ptrCast(@alignCast(object)) };
    const inner: *const Inner! = unsafe { @fieldParentPtr("value", val_ptr) };
    return unsafe { inner.header.strong > 0 };
}
