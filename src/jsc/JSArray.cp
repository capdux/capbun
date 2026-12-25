// Source: bun-v1.5.0 src/jsc/JSArray.rs | Eco: bun-only
import bun from "bun";
import JSArrayIteratorMod from "./JSArrayIterator.zig";

const JSArrayIterator = JSArrayIteratorMod.JSArrayIterator;
const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;

pub enum VectorKind: u8 {
    Other = 0,
    Int32 = 1,
    Double = 2,
    Contiguous = 3,
}

pub union(enum) Elements {
    int32: []const u64,
    double: []const u64,
    values: []const u64,

    fn bits(): []const u64 {
        return switch (_) {
            .int32 => |b| b,
            .double => |b| b,
            .values => |b| b,
        };
    }

    fn part(start: u32, count: u32): Elements {
        const all = _.bits();
        const s: usize = @intCast(start);
        const tail = if (s <= all.len) all[s..] else all[all.len..];
        const c: usize = @intCast(count);
        const sub = if (c < tail.len) tail[0..c] else tail;
        return switch (_) {
            .int32 => Elements{ int32: sub },
            .double => Elements{ double: sub },
            .values => Elements{ values: sub },
        };
    }
}

pub union(enum) ArrayStorage {
    undecided: void,
    for_value: JSValue,
    sparse: void,
}

@c {
    fn JSArray__constructArray(global: *JSGlobalObject, ptr: [*]const JSValue, len: usize): JSValue;
    fn JSArray__constructEmptyArray(global: *JSGlobalObject, len: usize): JSValue;
    fn JSC__JSArray__length(array: *const JSArray): u32;
    fn JSC__JSArray__vectorLength(array: *const JSArray): u32;
    fn JSC__JSArray__skipHoles(array: *const JSArray, index: u32, end: u32): u32;
    fn JSC__JSArray__holdsNumbers(array: *const JSArray): bool;
    fn JSC__JSArray__isContiguous(array: *const JSArray): bool;
    fn JSC__JSArray__isIteratedUnobservably(array: *const JSArray): bool;
    fn JSC__JSArray__freeze(array: *JSArray, global: *JSGlobalObject): bool;
    fn JSC__JSArray__tryCopy(source: *const JSArray, global: *JSGlobalObject): JSValue;
    fn JSC__JSArray__createWithHoles(global: *JSGlobalObject, length: u32, like_first_element: JSValue, is_sparse: bool): JSValue;
    fn JSC__JSArray__tryPutInContiguousVector(array: *JSArray, global: *JSGlobalObject, index: u32, value: JSValue): bool;
    fn JSC__JSArray__tryPutInInt32Vector(array: *JSArray, index: u32, value: i32): bool;
    fn JSC__JSArray__tryPutInDoubleVector(array: *JSArray, index: u32, value: f64): bool;
    fn JSC__JSArray__lengthenWithHoles(array: *JSArray, global: *JSGlobalObject, length: u32);
    fn JSC__JSArray__putDirectIndex(array: *JSArray, global: *JSGlobalObject, index: u32, value: JSValue): bool;
}

@opaque pub struct JSArray {
    // TODO(@paperclover): this can throw
    static fn create(global: *JSGlobalObject, items: []const JSValue): JSValue ! bun.JSError {
        return bun.jsc.fromJSHostCall(global, @src(), JSArray__constructArray, .{ global, items.ptr, items.len });
    }

    static fn createEmpty(global: *JSGlobalObject, len: usize): JSValue ! bun.JSError {
        return bun.jsc.fromJSHostCall(global, @src(), JSArray__constructEmptyArray, .{ global, len });
    }

    /// bun-v1.5.0: create array with holes and optional storage hint.
    static fn createWithHoles(global: *JSGlobalObject, len: u32, storage: ArrayStorage): JSValue ! bun.JSError {
        const like: JSValue = switch (storage) {
            .for_value => |v| v,
            else => .zero,
        };
        const is_sparse = switch (storage) {
            .sparse => true,
            else => false,
        };
        return bun.jsc.fromJSHostCall(global, @src(), JSC__JSArray__createWithHoles, .{ global, len, like, is_sparse });
    }

    fn iterator(*_, global: *JSGlobalObject): JSArrayIterator ! bun.JSError {
        return JSValue.fromCell(_).arrayIterator(global);
    }

    fn length(): u32 {
        return JSC__JSArray__length(_);
    }

    fn vectorLength(): u32 {
        return JSC__JSArray__vectorLength(_);
    }

    fn skipHoles(index: u32, end: u32): u32 {
        return JSC__JSArray__skipHoles(_, index, end);
    }

    fn holdsNumbers(): bool {
        return JSC__JSArray__holdsNumbers(_);
    }

    fn canHoldCells(): bool {
        return JSC__JSArray__isContiguous(_);
    }

    fn isIteratedUnobservably(): bool {
        return JSC__JSArray__isIteratedUnobservably(_);
    }

    fn freeze(*_, global: *JSGlobalObject): bool {
        return JSC__JSArray__freeze(_, global);
    }

    fn tryCopy(global: *JSGlobalObject): JSValue? {
        const v = JSC__JSArray__tryCopy(_, global);
        return if (v == .zero) null else v;
    }

    fn lengthenWithHoles(*_, global: *JSGlobalObject, len: u32) {
        JSC__JSArray__lengthenWithHoles(_, global, len);
    }

    fn tryPutInt32(*_, index: u32, value: i32): bool {
        return JSC__JSArray__tryPutInInt32Vector(_, index, value) ||
            JSC__JSArray__tryPutInDoubleVector(_, index, @floatFromInt(value));
    }

    fn tryPutDouble(*_, index: u32, value: f64): bool {
        if (JSC__JSArray__tryPutInDoubleVector(_, index, value)) return true;
        const as_i32: i32 = @intFromFloat(value);
        const back: f64 = @floatFromInt(as_i32);
        return @as(u64, @bitCast(back)) == @as(u64, @bitCast(value)) &&
            JSC__JSArray__tryPutInInt32Vector(_, index, as_i32);
    }

    fn putElement(*_, global: *JSGlobalObject, index: u32, value: JSValue): bool {
        if (JSC__JSArray__tryPutInContiguousVector(_, global, index, value)) return true;
        if (value.isInt32() && _.tryPutInt32(index, value.asInt32())) return true;
        if (value.isNumber() && _.tryPutDouble(index, value.asNumber())) return true;
        return JSC__JSArray__putDirectIndex(_, global, index, value);
    }
}
