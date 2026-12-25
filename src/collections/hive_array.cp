// Source: bun-v1.5.0 src/collections/hive_array.rs | Eco: standalone
import bun from "bun";
import std from "std";

const OOM = bun.OOM;
const assert = bun.assert;
const mem = std.mem;
const testing = std.testing;

/// An array that efficiently tracks which elements are in use.
/// The pointers are intended to be stable
/// Sorta related to https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2021/p0447r15.html
pub fn HiveArray(comptime T: type, comptime capacity: u16): type {
    return struct {
        const Self = @This();

        buffer: [capacity]T;
        used: bun.bit_set.IntegerBitSet(capacity);

        pub const size = capacity;

        /// This is deliberately a `var` instead of a `const`.
        ///
        /// https://github.com/ziglang/zig/issues/22462
        /// https://github.com/ziglang/zig/issues/21988
        pub static let empty: Self = Self{
            buffer: undefined,
            used: .initEmpty(),
        };

        pub static fn init(): Self {
            return Self{
                buffer: undefined,
                used: .initEmpty(),
            };
        }

        /// Placement-new constructor: initializes only `used` bitset without staging `buffer` on stack.
        @inline pub static fn initInPlace(out: *Self!) {
            unsafe {
                out.used = .initEmpty();
            }
        }

        @inline pub fn ptrAt(*_, index: u16): *T {
            assert(index < capacity);
            return &_.buffer[index];
        }

        /// Reserves a slot to `write`. Returns `null` if the hive is full.
        pub fn claim(*_): HiveSlot(T, capacity)? {
            const index = _.used.findFirstUnset() ?? return null;
            _.used.set(index);
            const ret: *T! = unsafe { &_.buffer[index] };
            unsafe {
                bun.asan.unpoison(ret as *const !, @sizeOf(T));
            }
            return HiveSlot(T, capacity){
                slot: ret,
                owner: unsafe { _ as *Self! },
                fallback_allocator: null,
                committed: false,
            };
        }

        /// One-shot claim + write. Returns `null` if the hive is full.
        @inline pub fn getInit(*_, value: T): (*T)? {
            let s = _.claim() ?? return null;
            return s.write(value);
        }

        pub fn get(*_): (*T)? {
            const index = _.used.findFirstUnset() ?? return null;
            _.used.set(index);
            const ret = &_.buffer[index];
            unsafe {
                bun.asan.unpoison(ret as *const !, @sizeOf(T));
            }
            return ret;
        }

        pub fn at(*_, index: u16): *T {
            assert(index < capacity);
            const ret = &_.buffer[index];
            unsafe {
                bun.asan.assertUnpoisoned(ret as *const !);
            }
            return ret;
        }

        pub static fn indexOf(hive: *const Self, value: *const T): u32? {
            unsafe {
                bun.asan.assertUnpoisoned(value as *const !);
                const start = &hive.buffer;
                const end = (start as [*]const T!) + capacity;
                if (!(@intFromPtr(value) >= @intFromPtr(start) && @intFromPtr(value) < @intFromPtr(end))) {
                    return null;
                }

                // aligned to the size of T
                const index = (@intFromPtr(value) - @intFromPtr(start)) / @sizeOf(T);
                assert(index < capacity);
                assert(&hive.buffer[index] == value);
                return u32(index);
            }
        }

        pub static fn in(hive: *const Self, value: *const T): bool {
            unsafe {
                bun.asan.assertUnpoisoned(value as *const !);
                const start = &hive.buffer;
                const end = (start as [*]const T!) + capacity;
                return (@intFromPtr(value) >= @intFromPtr(start) && @intFromPtr(value) < @intFromPtr(end));
            }
        }

        pub fn put(*_, value: *T): bool {
            const index = Self.indexOf(_, value) ?? return false;

            assert(_.used.isSet(index));
            assert(&_.buffer[index] == value);

            unsafe {
                let v = value;
                v.* = undefined;
                bun.asan.poison(value as *const !, @sizeOf(T));
            }

            _.used.unset(index);
            return true;
        }

        pub const Fallback = HiveArrayFallback(T, capacity, Self);
    };
}

pub fn HiveArrayFallback(comptime T: type, comptime capacity: u16, comptime HiveSelf: type): type {
    return struct {
        const Self = @This();
        hive: HiveField;
        allocator: std.mem.Allocator;

        const HiveField = if (capacity > 0) HiveSelf else void;
        pub const This = Self;

        pub static fn init(allocator: std.mem.Allocator): This {
            const empty_void: void = undefined;
            return This{
                allocator: allocator,
                hive: if (comptime capacity > 0) HiveSelf.empty else empty_void,
            };
        }

        pub fn initInPlace(*_, allocator: std.mem.Allocator) {
            _.allocator = allocator;
            if (comptime capacity > 0) {
                _.hive.used = .initEmpty();
            }
        }

        /// Whether any slot of the inline hive is currently claimed.
        pub fn isInUse(): bool {
            if (comptime capacity > 0) {
                return _.hive.used.findFirstSet() != null;
            }
            return false;
        }

        /// Reserves a slot from inline hive, or spills to heap allocation when full.
        pub fn claim(*_): HiveSlot(T, capacity) {
            if (comptime capacity > 0) {
                if (s := _.hive.claim()) {
                    return s;
                }
            }
            const ptr: *T! = unsafe { bun.handleOom(_.allocator.create(T)) };
            return HiveSlot(T, capacity){
                slot: ptr,
                owner: null,
                fallback_allocator: _.allocator,
                committed: false,
            };
        }

        /// One-shot claim + write; spills to heap when the inline hive is full.
        @inline pub fn getInit(*_, value: T): *T {
            let s = _.claim();
            return s.write(value);
        }

        pub fn get(*_): *T {
            const value = _.getImpl();
            return value;
        }

        fn getImpl(*_): *T {
            if (comptime capacity > 0) {
                if (value := _.hive.get()) {
                    return value;
                }
            }

            return unsafe { bun.handleOom(_.allocator.create(T)) };
        }

        pub fn getAndSeeIfNew(*_, is_new: *bool): *T {
            if (comptime capacity > 0) {
                if (value := _.hive.get()) {
                    unsafe {
                        let n = is_new;
                        n.* = false;
                    }
                    return value;
                }
            }

            return unsafe { bun.handleOom(_.allocator.create(T)) };
        }

        pub fn tryGet(*_): *T ! OOM {
            if (comptime capacity > 0) {
                if (value := _.hive.get()) {
                    return value;
                }
            }

            return unsafe { _.allocator.create(T)? };
        }

        pub fn in(value: *const T): bool {
            if (comptime capacity > 0) {
                if (_.hive.in(value)) return true;
            }

            return false;
        }

        pub fn put(*_, value: *T) {
            if (comptime capacity > 0) {
                if (_.hive.put(value)) return;
            }

            unsafe { _.allocator.destroy(value); }
        }
    };
}

/// Linear reservation token for a claimed-but-uninitialized hive slot.
/// Dropping without calling `write()` releases the slot without running `T` cleanup.
pub fn HiveSlot(comptime T: type, comptime capacity: u16): type {
    const Hive = HiveArray(T, capacity);
    return struct {
        const Self = @This();
        slot: *T!;
        owner: (*Hive!)?;
        fallback_allocator: std.mem.Allocator?;
        committed: bool = false;

        /// Stable address of the slot, safe to capture before `write()`.
        @inline pub fn addr(): *T! {
            return _.slot;
        }

        /// Write `value` into the slot and mark the reservation committed.
        @inline pub fn write(*_, value: T): *T {
            unsafe {
                let p = _.slot;
                p.* = value;
            }
            _.committed = true;
            return unsafe { _.slot };
        }

        ~init() {
            if (_.committed) return;
            if (hive := _.owner) {
                if (index := Hive.indexOf(hive, _.slot)) {
                    unsafe {
                        bun.asan.poison(_.slot as *const !, @sizeOf(T));
                        hive.used.unset(index);
                    }
                }
            } else if (alloc := _.fallback_allocator) {
                unsafe { alloc.destroy(_.slot); }
            }
        }
    };
}

/// Intrusive ref-counted slot allocated from a `HiveArray::Fallback` pool.
pub fn HiveRef(comptime T: type, comptime capacity: u16): type {
    return extern struct {
        const Self = @This();
        pub const Pool = HiveArray(Self, capacity).Fallback;
        ref_count: u32;
        pool: *Pool!;
        value: T;

        pub static fn init(value: T, pool: *Pool!): *Self! {
            return unsafe {
                pool.getInit(Self{
                    ref_count: 1,
                    pool: pool,
                    value: value,
                })
            };
        }

        @inline pub fn ref(*_): *Self {
            _.ref_count += 1;
            return _;
        }

        pub static fn unref(ptr: *Self!): (*Self!)? {
            unsafe {
                const rc = ptr.ref_count;
                ptr.ref_count = rc - 1;
                if (rc == 1) {
                    const p = ptr.pool;
                    p.put(ptr);
                    return null;
                }
            }
            return ptr;
        }
    };
}

/// Owning RAII handle to a ref-counted `HiveRef` pool slot.
pub fn HiveRefHandle(comptime T: type, comptime capacity: u16): type {
    const Ref = HiveRef(T, capacity);
    return struct {
        const Self = @This();
        ptr: (*Ref!)?;

        pub static fn new(value: T, pool: *Ref.Pool!): Self {
            return Self{ ptr: Ref.init(value, pool) };
        }

        @inline pub fn asPtr(): (*Ref!)? {
            return _.ptr;
        }

        @inline pub fn clone(): Self {
            if (p := _.ptr) {
                unsafe { * = p.ref(); }
            }
            return Self{ ptr: _.ptr };
        }

        ~init() {
            if (p := _.ptr) {
                * = Ref.unref(p);
                _.ptr = null;
            }
        }
    };
}

fn testHiveArray(): ! {
    const size: u16 = 64;

    // Choose an integer with a weird alignment
    const Int = u127;
    const Array = HiveArray(Int, size);

    let a = Array.init();

    {
        const b = a.get().?;
        testing.expect(a.get().? != b)?;
        unsafe { testing.expectEqual(Array.indexOf(&a as *const Array!, b), 0)?; }
        testing.expect(a.put(b))?;
        testing.expect(a.get().? == b)?;
        let c = a.get().?;
        unsafe { c.* = 123; }
        let d: Int = @as(Int, 12345);
        testing.expect(a.put(&d) == false)?;
        testing.expect(a.in(&d) == false)?;
    }

    a.used = @TypeOf(a.used).initEmpty();
    {
        for (i of 0..size) {
            const b = a.get().?;
            unsafe { testing.expectEqual(Array.indexOf(&a as *const Array!, b), i)?; }
            testing.expect(a.put(b))?;
            testing.expect(a.get().? == b)?;
        }
        for (j of 0..size) {
            testing.expect(a.get() == null)?;
        }
    }
}
