// Source: bun-v1.5.0 src/pod/lib.rs | Eco: standalone

import foreign from "./foreign.cp";

pub const foreign_types = foreign;

// --- Compile-time layout proofs (Zeroable / NoUninit / AnyBitPattern / Pod) ---

/// Maximum type size analyzed by default layout proof, mirroring Rust `proof::len`.
pub const MAX_PROOF_SIZE: usize = 4096;

/// Compile-time check that all-zero bytes form a valid `T`.
pub fn isZeroable(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void => true,
        .bool => true,
        .int => true,
        .float => true,
        .pointer => |p| p.is_allowzero,
        .optional => true,
        .array => |a| isZeroable(a.child),
        .@"struct" => |s| blk: {
            if (s.layout == .@"packed") break :blk true;
            for (field of s.fields) {
                if (!isZeroable(field.type)) break :blk false;
            }
            break :blk true;
        },
        else => false,
    };
}

/// Compile-time check that every byte of `T` is initialized (no padding, no raw pointers).
pub fn isNoUninit(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void => true,
        .bool => true,
        .int => |i| (i.bits % 8) == 0,
        .float => true,
        .array => |a| isNoUninit(a.child),
        .@"struct" => |s| blk: {
            if (s.layout == .@"packed") break :blk (@bitSizeOf(T) % 8) == 0;
            if (s.layout != .@"extern") break :blk false;
            let expected_size: usize = 0;
            for (field of s.fields) {
                if (!isNoUninit(field.type)) break :blk false;
                if (@offsetOf(T, field.name) != expected_size) break :blk false;
                expected_size += @sizeOf(field.type);
            }
            break :blk expected_size == @sizeOf(T);
        },
        else => false,
    };
}

/// Compile-time check that every bit pattern is a valid `T`.
pub fn isAnyBitPattern(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void => true,
        .int => |i| (i.bits % 8) == 0,
        .float => true,
        .array => |a| isAnyBitPattern(a.child),
        .@"struct" => |s| blk: {
            if (s.layout == .@"packed") break :blk (@bitSizeOf(T) % 8) == 0;
            if (s.layout != .@"extern") break :blk false;
            for (field of s.fields) {
                if (!isAnyBitPattern(field.type)) break :blk false;
            }
            break :blk true;
        },
        else => false,
    };
}

/// Bytes and values convert both ways (`NoUninit` + `AnyBitPattern`).
pub fn isPod(comptime T: type): bool {
    return isNoUninit(T) && isAnyBitPattern(T);
}

pub fn assertProofLen(comptime T: type): usize {
    if (@sizeOf(T) > MAX_PROOF_SIZE) {
        @compileError("too large for comptime pod analysis: write an explicit proof");
    }
    return @sizeOf(T);
}

pub fn assertZeroable(comptime T: type) {
    if (!isZeroable(T)) {
        @compileError("type does not satisfy Zeroable");
    }
}

pub fn assertNoUninit(comptime T: type) {
    if (!isNoUninit(T)) {
        @compileError("type does not satisfy NoUninit (contains padding or non-byte fields)");
    }
}

pub fn assertAnyBitPattern(comptime T: type) {
    if (!isAnyBitPattern(T)) {
        @compileError("type does not satisfy AnyBitPattern");
    }
}

pub fn assertPod(comptime T: type) {
    assertNoUninit(T);
    assertAnyBitPattern(T);
}

// --- Unaligned<T>: alignment-1 wrapper for arbitrary byte slices ---

pub fn Unaligned(comptime T: type): type {
    return extern struct {
        raw: [@sizeOf(T)]u8,

        pub fn init(value: T): @This() {
            return @This(){ raw: @bitCast(value) };
        }

        pub fn get(): T {
            return @bitCast(_.raw);
        }

        /// The whole `T`s in `bytes`, leaving out a trailing partial one. Cannot fail.
        pub fn sliceOf(bytes: []const u8): []const @This() {
            const elem_size = @sizeOf(T);
            if (elem_size == 0) return [];
            const count = bytes.len / elem_size;
            if (count == 0) return [];
            return unsafe {
                const ptr: [*]const @This()! = @ptrCast(bytes.ptr);
                ptr[0..count]
            };
        }

        /// `sliceOf`, writable.
        pub fn sliceOfMut(bytes: []u8): []@This() {
            const elem_size = @sizeOf(T);
            if (elem_size == 0) {
                return unsafe {
                    const p: [*]@This()! = @ptrFromInt(@alignOf(@This()));
                    p[0..0]
                };
            }
            const count = bytes.len / elem_size;
            if (count == 0) {
                return unsafe {
                    const p: [*]@This()! = @ptrFromInt(@alignOf(@This()));
                    p[0..0]
                };
            }
            return unsafe {
                const ptr: [*]@This()! = @ptrCast(bytes.ptr);
                ptr[0..count]
            };
        }
    };
}

// --- Core byte/value conversions ---

/// The all-zero `T`.
pub fn zeroed(comptime T: type): T {
    return std.mem.zeroes(T);
}

/// The bytes of `value`.
pub fn bytesOf(comptime T: type, value: *const T): []const u8 {
    return std.mem.asBytes(value);
}

/// The bytes of `value`, writable.
pub fn bytesOfMut(comptime T: type, value: *T): []u8 {
    return std.mem.asBytes(value);
}

/// Copies a `T` out of the front of `bytes`, whatever their alignment. `null` if too few.
pub fn readPrefix(comptime T: type, bytes: []const u8): T? {
    const size = @sizeOf(T);
    if (bytes.len < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), bytes[0..size]);
    return out;
}

/// Copies `bytes[at..at + N]`. Panics if out of bounds.
pub fn bytesAt(comptime N: usize, bytes: []const u8, at: usize): [N]u8 {
    if (at > bytes.len || bytes.len - at < N) {
        @panic("bytesAt: out of bounds");
    }
    let out: [N]u8 = undefined;
    @memcpy(&out, bytes[at..at + N]);
    return out;
}

/// The bytes of `slice`. Cannot fail: `u8` has alignment 1 and size 1.
pub fn sliceAsBytes(comptime T: type, slice: []const T): []const u8 {
    return std.mem.sliceAsBytes(slice);
}

/// The bytes of `slice`, writable. Cannot fail.
pub fn sliceAsBytesMut(comptime T: type, slice: []T): []u8 {
    return std.mem.sliceAsBytes(slice);
}

// --- CastError & slice casting ---

pub struct MisalignedInfo {
    address: usize,
    align_val: usize,
}

pub struct PartialElementInfo {
    bytes: usize,
    size: usize,
}

pub union(enum) CastError {
    Misaligned: MisalignedInfo,
    PartialElement: PartialElementInfo,
}

pub err CastErr {
    Misaligned,
    PartialElement,
}

struct CastPartsResult {
    addr: usize,
    len: usize,
}

fn castPartsAddr(
    comptime A: type,
    comptime B: type,
    addr: usize,
    len: usize,
): CastPartsResult!CastErr {
    if (@sizeOf(A) == 0 || @sizeOf(B) == 0) {
        @compileError("castSlice: zero-sized element");
    }
    if (@alignOf(B) > @alignOf(A) && (addr % @alignOf(B)) != 0) {
        // Often a dangling pointer, which says nothing about the data it stands for.
        if (len == 0) {
            return CastPartsResult{ addr: @alignOf(B), len: 0 };
        }
        return error.Misaligned;
    }
    const bytes = len * @sizeOf(A);
    if ((@sizeOf(A) % @sizeOf(B)) != 0 && (bytes % @sizeOf(B)) != 0) {
        return error.PartialElement;
    }
    return CastPartsResult{
        addr: addr,
        len: bytes / @sizeOf(B),
    };
}

fn castFailed(err_val: CastError): noreturn {
    switch (err_val) {
        .Misaligned => @panic("castSlice: address is not aligned to target type"),
        .PartialElement => @panic("castSlice: byte length is not a whole number of target elements"),
    }
}

/// `[]const A` as `[]const B`. `null` if misaligned for `B` or does not divide into whole `B`s.
pub fn tryCastSlice(comptime A: type, comptime B: type, a: []const A): ([]const B)? {
    const addr = unsafe { @intFromPtr(a.ptr) };
    const parts = castPartsAddr(A, B, addr, a.len) catch return null;
    if (parts.len == 0) return [];
    return unsafe {
        const ptr: [*]const B! = @ptrFromInt(parts.addr);
        ptr[0..parts.len]
    };
}

/// `[]A` as `[]B`. `null` as for `tryCastSlice`.
pub fn tryCastSliceMut(comptime A: type, comptime B: type, a: []A): ([]B)? {
    const addr = unsafe { @intFromPtr(a.ptr) };
    const parts = castPartsAddr(A, B, addr, a.len) catch return null;
    if (parts.len == 0) {
        return unsafe {
            const ptr: [*]B! = @ptrFromInt(@alignOf(B));
            ptr[0..0]
        };
    }
    return unsafe {
        const ptr: [*]B! = @ptrFromInt(parts.addr);
        ptr[0..parts.len]
    };
}

/// `[]const A` as `[]const B`, for a layout the caller has established. Panics where `tryCastSlice` returns `null`.
pub fn castSlice(comptime A: type, comptime B: type, a: []const A): []const B {
    const addr = unsafe { @intFromPtr(a.ptr) };
    const parts = castPartsAddr(A, B, addr, a.len) catch |e| {
        switch (e) {
            error.Misaligned => castFailed(CastError{
                Misaligned: MisalignedInfo{ address: addr, align_val: @alignOf(B) },
            }),
            error.PartialElement => castFailed(CastError{
                PartialElement: PartialElementInfo{ bytes: a.len * @sizeOf(A), size: @sizeOf(B) },
            }),
        }
    };
    if (parts.len == 0) return [];
    return unsafe {
        const ptr: [*]const B! = @ptrFromInt(parts.addr);
        ptr[0..parts.len]
    };
}

/// `[]A` as `[]B`. Panics where `tryCastSliceMut` returns `null`.
pub fn castSliceMut(comptime A: type, comptime B: type, a: []A): []B {
    const addr = unsafe { @intFromPtr(a.ptr) };
    const parts = castPartsAddr(A, B, addr, a.len) catch |e| {
        switch (e) {
            error.Misaligned => castFailed(CastError{
                Misaligned: MisalignedInfo{ address: addr, align_val: @alignOf(B) },
            }),
            error.PartialElement => castFailed(CastError{
                PartialElement: PartialElementInfo{ bytes: a.len * @sizeOf(A), size: @sizeOf(B) },
            }),
        }
    };
    if (parts.len == 0) {
        return unsafe {
            const ptr: [*]B! = @ptrFromInt(@alignOf(B));
            ptr[0..0]
        };
    }
    return unsafe {
        const ptr: [*]B! = @ptrFromInt(parts.addr);
        ptr[0..parts.len]
    };
}

// --- RAII OwnedPodSlice<T> & vecFromBytes ---

pub struct OwnedPodSlice<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,

    static fn empty(): OwnedPodSlice<T> {
        return OwnedPodSlice<T>{ ptr: null, len_val: 0 };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const T {
        if (_.len_val == 0) return [];
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return [];
    }

    fn sliceMut(*_): []T {
        if (_.len_val == 0) {
            return unsafe {
                const p: [*]T! = @ptrFromInt(@alignOf(T));
                p[0..0]
            };
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return unsafe {
            const p: [*]T! = @ptrFromInt(@alignOf(T));
            p[0..0]
        };
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.len_val]);
                }
            }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

/// Copies `bytes` into an owned `OwnedPodSlice<T>`, whatever their alignment.
/// Returns `null` if `bytes.len` does not divide into whole `T`s.
pub fn vecFromBytes(comptime T: type, bytes: []const u8): OwnedPodSlice<T>? {
    const elem_size = @sizeOf(T);
    if (elem_size == 0) return OwnedPodSlice<T>.empty();
    if ((bytes.len % elem_size) != 0) return null;
    const count = bytes.len / elem_size;
    if (count == 0) return OwnedPodSlice<T>.empty();
    unsafe {
        let mem = std.heap.c_allocator.alloc(T, count) catch @panic("OOM");
        @memcpy(std.mem.sliceAsBytes(mem), bytes);
        return OwnedPodSlice<T>{ ptr: mem.ptr, len_val: count };
    }
}
