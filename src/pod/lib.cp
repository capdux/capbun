// Source: bun-v1.5.0 src/pod/lib.rs | Eco: standalone
//! Safe plain-old-data (POD) byte reinterpretation and alignment-checked slice casts.

/// A byte that can only be zero, mirroring `proof::Zero`.
pub enum ZeroByte: u8 {
    zero = 0,
}

/// Compile-time layout proofs for `Zeroable`, `NoUninit`, `AnyBitPattern`, and `Pod`.
pub fn proofLen(comptime T: type): usize {
    if (@sizeOf(T) > 4096) {
        @compileError("too large for comptime pod proof: verify manually");
    }
    return @sizeOf(T);
}

pub fn isZeroable(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void, .bool, .int, .float, .pointer => true,
        .array => |arr| isZeroable(arr.child),
        .@"struct" => |st| blk: {
            for (field of st.fields) {
                if (!isZeroable(field.type)) break :blk false;
            }
            break :blk true;
        },
        else => false,
    };
}

pub fn isNoUninit(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void, .bool, .int, .float => true,
        .array => |arr| isNoUninit(arr.child),
        .@"struct" => |st| blk: {
            if (st.layout == .auto) break :blk false;
            let sum: usize = 0;
            for (field of st.fields) {
                if (!isNoUninit(field.type)) break :blk false;
                sum += @sizeOf(field.type);
            }
            break :blk sum == @sizeOf(T);
        },
        else => false,
    };
}

pub fn isAnyBitPattern(comptime T: type): bool {
    return switch (@typeInfo(T)) {
        .void, .int, .float => true,
        .array => |arr| isAnyBitPattern(arr.child),
        .@"struct" => |st| blk: {
            if (st.layout == .auto) break :blk false;
            for (field of st.fields) {
                if (!isAnyBitPattern(field.type)) break :blk false;
            }
            break :blk true;
        },
        else => false,
    };
}

pub fn isPod(comptime T: type): bool {
    return isNoUninit(T) && isAnyBitPattern(T);
}

pub fn assertZeroable(comptime T: type) {
    comptime {
        * = proofLen(T);
        if (!isZeroable(T)) @compileError("type is not Zeroable");
    }
}

pub fn assertNoUninit(comptime T: type) {
    comptime {
        * = proofLen(T);
        if (!isNoUninit(T)) @compileError("type is not NoUninit");
    }
}

pub fn assertAnyBitPattern(comptime T: type) {
    comptime {
        * = proofLen(T);
        if (!isAnyBitPattern(T)) @compileError("type is not AnyBitPattern");
    }
}

pub fn assertPod(comptime T: type) {
    comptime {
        assertNoUninit(T);
        assertAnyBitPattern(T);
    }
}

/// A `T` with alignment 1, for bytes whose address Bun does not control.
pub @packed struct Unaligned<T> {
    value: T,

    static fn init(value: T): Unaligned<T> {
        return Unaligned<T>{ value: value };
    }

    fn get(): T {
        return _.value;
    }

    /// The whole `T`s in `bytes`, leaving out a trailing partial one. Cannot fail.
    static fn sliceOf(bytes: []const u8): []const Unaligned<T> {
        comptime assertAnyBitPattern(T);
        const whole = bytes.len - (bytes.len % @sizeOf(T));
        return castSlice(u8, @This(), bytes[0..whole]);
    }

    /// `sliceOf`, writable.
    static fn sliceOfMut(bytes: []u8): []Unaligned<T> {
        comptime assertPod(T);
        const whole = bytes.len - (bytes.len % @sizeOf(T));
        return castSliceMut(u8, @This(), bytes[0..whole]);
    }
}

/// The all-zero `T`.
pub fn zeroed(comptime T: type): T {
    comptime assertZeroable(T);
    return std.mem.zeroes(T);
}

/// The bytes of `value`.
pub fn bytesOf(comptime T: type, value: *const T!): []const u8 {
    comptime assertNoUninit(T);
    if (@sizeOf(T) == 0) return "";
    return unsafe { @as([*]const u8!, @ptrCast(value))[0..@sizeOf(T)] };
}

/// The bytes of `value`, writable.
pub fn bytesOfMut(comptime T: type, value: *T!): []u8 {
    comptime assertPod(T);
    if (@sizeOf(T) == 0) {
        return unsafe { const p: [*]u8! = @ptrFromInt(1); p[0..0] };
    }
    return unsafe { @as([*]u8!, @ptrCast(value))[0..@sizeOf(T)] };
}

/// Copies a `T` out of the front of `bytes`, whatever their alignment. `null` if there are too few.
pub fn readPrefix(comptime T: type, bytes: []const u8): T? {
    comptime assertAnyBitPattern(T);
    if (bytes.len < @sizeOf(T)) return null;
    let raw: [@sizeOf(T)]u8 = undefined;
    @memcpy(raw[0..@sizeOf(T)], bytes[0..@sizeOf(T)]);
    return @bitCast(raw);
}

/// Copies `bytes[at..at + N]`. Panics if that is out of bounds.
pub fn bytesAt(comptime N: usize, bytes: []const u8, at: usize): [N]u8 {
    std.debug.assert(at + N <= bytes.len);
    let out: [N]u8 = undefined;
    @memcpy(out[0..N], bytes[at..at + N]);
    return out;
}

/// The bytes of `slice`. Cannot fail: `u8` has alignment 1 and size 1.
pub fn sliceAsBytes(comptime T: type, slice: []const T): []const u8 {
    comptime assertNoUninit(T);
    const byte_len = slice.len * @sizeOf(T);
    if (byte_len == 0) return "";
    return unsafe { @as([*]const u8!, @ptrCast(slice.ptr))[0..byte_len] };
}

/// The bytes of `slice`, writable. Cannot fail.
pub fn sliceAsBytesMut(comptime T: type, slice: []T): []u8 {
    comptime assertPod(T);
    const byte_len = slice.len * @sizeOf(T);
    if (byte_len == 0) {
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }
    return unsafe { @as([*]u8!, @ptrCast(slice.ptr))[0..byte_len] };
}

pub struct MisalignedInfo {
    address: usize,
    alignment: usize,
}

pub struct PartialInfo {
    bytes: usize,
    elem_size: usize,
}

/// Why `[]const A` cannot be viewed as `[]const B`.
pub enum CastError {
    misaligned: MisalignedInfo,
    partial_element: PartialInfo,
}

pub struct CastPartsResult<B> {
    ptr: ([*]B)?,
    len: usize,
    reason: CastError?,
}

/// The pointer and length of `[]B` over the `len` elements of `A` at `ptr`.
fn castParts(comptime A: type, comptime B: type, ptr: [*]A!, len: usize): CastPartsResult<B> {
    comptime {
        if (@sizeOf(A) == 0 || @sizeOf(B) == 0) {
            @compileError("castSlice: zero-sized element");
        }
    }
    const addr = unsafe { @intFromPtr(ptr) };
    if (@alignOf(B) > @alignOf(A) && (addr % @alignOf(B)) != 0) {
        if (len == 0) {
            const aligned_ptr: [*]B! = unsafe { @ptrFromInt(@alignOf(B)) };
            return CastPartsResult<B>{ ptr: aligned_ptr, len: 0, reason: null };
        }
        return CastPartsResult<B>{ ptr: null, len: 0, reason: CastError{ misaligned: MisalignedInfo{ address: addr, alignment: @alignOf(B) } } };
    }
    const bytes = len * @sizeOf(A);
    if ((@sizeOf(A) % @sizeOf(B)) != 0 && (bytes % @sizeOf(B)) != 0) {
        return CastPartsResult<B>{ ptr: null, len: 0, reason: CastError{ partial_element: PartialInfo{ bytes: bytes, elem_size: @sizeOf(B) } } };
    }
    const out_ptr: [*]B! = unsafe { @ptrCast(@alignCast(ptr)) };
    return CastPartsResult<B>{ ptr: out_ptr, len: bytes / @sizeOf(B), reason: null };
}

/// Cold panic helper shared by all `A` and `B` instantiations.
fn castFailed(reason: CastError): noreturn {
    switch (reason) {
        .misaligned => |info| {
            std.debug.panic("castSlice: 0x{x} is not aligned to {d}", .{ info.address, info.alignment });
        },
        .partial_element => |info| {
            std.debug.panic("castSlice: {d} bytes are not a whole number of {d}-byte elements", .{ info.bytes, info.elem_size });
        },
    }
}

/// `[]const A` as `[]const B`. `null` if misaligned or not a whole multiple of `B`.
pub fn tryCastSlice(comptime A: type, comptime B: type, a: []const A): ([]const B)? {
    comptime {
        assertNoUninit(A);
        assertAnyBitPattern(B);
    }
    const raw: [*]A! = unsafe { @constCast(a.ptr) };
    const res = castParts(A, B, raw, a.len);
    if (res.reason != null) return null;
    if (p := res.ptr) return unsafe { p[0..res.len] };
    return null;
}

/// `[]A` as `[]B`. `null` as for `tryCastSlice`.
pub fn tryCastSliceMut(comptime A: type, comptime B: type, a: []A): ([]B)? {
    comptime {
        assertPod(A);
        assertPod(B);
    }
    const res = castParts(A, B, a.ptr, a.len);
    if (res.reason != null) return null;
    if (p := res.ptr) return unsafe { p[0..res.len] };
    return null;
}

/// `[]const A` as `[]const B`. Panics where `tryCastSlice` returns `null`.
pub fn castSlice(comptime A: type, comptime B: type, a: []const A): []const B {
    comptime {
        assertNoUninit(A);
        assertAnyBitPattern(B);
    }
    const raw: [*]A! = unsafe { @constCast(a.ptr) };
    const res = castParts(A, B, raw, a.len);
    if (reason := res.reason) castFailed(reason);
    const p = res.ptr ?? unreachable;
    return unsafe { p[0..res.len] };
}

/// `[]A` as `[]B`. Panics where `tryCastSliceMut` returns `null`.
pub fn castSliceMut(comptime A: type, comptime B: type, a: []A): []B {
    comptime {
        assertPod(A);
        assertPod(B);
    }
    const res = castParts(A, B, a.ptr, a.len);
    if (reason := res.reason) castFailed(reason);
    const p = res.ptr ?? unreachable;
    return unsafe { p[0..res.len] };
}

/// Copies `bytes` into an owned slice of `T`, whatever their alignment. `null` if not whole `T`s.
pub fn vecFromBytes(comptime T: type, alloc: std.mem.Allocator, bytes: []const u8): (([]T)?)! {
    comptime assertAnyBitPattern(T);
    const elements = Unaligned<T>.sliceOf(bytes);
    if (elements.len * @sizeOf(T) != bytes.len) return null;
    let out = unsafe { alloc.alloc(T, elements.len)? };
    let i: usize = 0;
    while (i < elements.len) : (i += 1) {
        out[i] = elements[i].get();
    }
    return out;
}
