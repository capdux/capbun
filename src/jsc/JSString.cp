// Source: bun-v1.5.0 src/jsc/JSString.rs | Eco: bun-only
@c {
    fn JSC__JSString__toObject(str: *JSString, global: *JSGlobalObject): (*JSObject)?;
    fn JSC__JSString__toZigString(str: *JSString, global: *JSGlobalObject, zig_str: *jsc.ZigString);
    fn JSC__JSString__eql(str: *const JSString, global: *JSGlobalObject, other: *JSString): bool;
    fn JSC__JSString__iterator(str: *JSString, globalObject: *JSGlobalObject, iter: *!);
    fn JSC__JSString__length(str: *const JSString): usize;
    fn JSC__JSString__is8Bit(str: *const JSString): bool;
    fn JSC__JSString__leavesOfRope(str: *const JSString, leaves: [*]bun.String!, capacity: u32): u32;
    fn JSC__JSString__firstCharacters(str: *const JSString, characters: [*]u16!, capacity: u32): u32;
    fn JSC__JSString__addressVersion(str: *const JSString): u32;
    fn JSC__JSString__singleLatin1Character(global: *JSGlobalObject, character: u8): JSValue;
}

pub type _JStringIteratorAppend8Callback = @c fn (iter: *_Iterator, ptr: [*]const u8, len: u32) void;
pub type _JStringIteratorAppend16Callback = @c fn (iter: *_Iterator, ptr: [*]const u16, len: u32) void;
pub type _JStringIteratorWrite8Callback = @c fn (iter: *_Iterator, ptr: [*]const u8, a: u32, b: u32) void;
pub type _JStringIteratorWrite16Callback = @c fn (iter: *_Iterator, ptr: [*]const u16, a: u32, b: u32) void;

@c pub struct _Iterator {
    data: *!?,
    stop: u8,
    append8: (_JStringIteratorAppend8Callback)?,
    append16: (_JStringIteratorAppend16Callback)?,
    write8: (_JStringIteratorWrite8Callback)?,
    write16: (_JStringIteratorWrite16Callback)?,
}

@opaque pub struct JSString {
    pub const Iterator = _Iterator;
    pub const JStringIteratorAppend8Callback = _JStringIteratorAppend8Callback;
    pub const JStringIteratorAppend16Callback = _JStringIteratorAppend16Callback;
    pub const JStringIteratorWrite8Callback = _JStringIteratorWrite8Callback;
    pub const JStringIteratorWrite16Callback = _JStringIteratorWrite16Callback;
    pub const MAX_LENGTH: usize = std.math.maxInt(i32);

    static fn toJS(str: *JSString): JSValue {
        return JSValue.fromCell(str);
    }

    fn toObject(*_, global: *JSGlobalObject): (*JSObject)? {
        return JSC__JSString__toObject(_, global);
    }

    fn toZigString(*_, global: *JSGlobalObject, zig_str: *jsc.ZigString) {
        JSC__JSString__toZigString(_, global, zig_str);
    }

    fn ensureStillAlive(*_) {
        std.mem.doNotOptimizeAway(_);
    }

    fn getZigString(*_, global: *JSGlobalObject): jsc.ZigString {
        let out = jsc.ZigString.init("");
        _.toZigString(global, &out);
        return out;
    }

    pub const view = getZigString;

    /// doesn't always allocate
    fn toSlice(*_, global: *JSGlobalObject, allocator: std.mem.Allocator): ZigString.Slice {
        let str = ZigString.init("");
        _.toZigString(global, &str);
        return str.toSlice(allocator);
    }

    fn toSliceClone(*_, global: *JSGlobalObject, allocator: std.mem.Allocator): JSError!ZigString.Slice {
        let str = ZigString.init("");
        _.toZigString(global, &str);
        if (global.hasException()) return error.JSError;
        return str.toSliceClone(allocator);
    }

    fn toSliceZ(*_, global: *JSGlobalObject, allocator: std.mem.Allocator): ZigString.Slice {
        let str = ZigString.init("");
        _.toZigString(global, &str);
        return str.toSliceZ(allocator);
    }

    fn eql(*_, global: *JSGlobalObject, other: *JSString): bool {
        return JSC__JSString__eql(_, global, other);
    }

    fn iterator(*_, globalObject: *JSGlobalObject, iter: *!) {
        JSC__JSString__iterator(_, globalObject, iter);
    }

    fn length(*_): usize {
        return JSC__JSString__length(_);
    }

    fn is8Bit(*_): bool {
        return JSC__JSString__is8Bit(_);
    }

    fn firstCharacters(*_, characters: []u16): usize {
        return @as(usize, JSC__JSString__firstCharacters(_, characters.ptr, @intCast(characters.len)));
    }

    fn addressVersion(*_): u32 {
        return JSC__JSString__addressVersion(_);
    }

    /// The UTF-8 of a long rope of a few pieces, which stays unresolved. `null` for any other string, or without memory for it.
    /// `null` too for an ASCII rope that was asked for not long ago: whoever resolves it can share the string from then on.
    fn ropeToUtf8(*_, global: *JSGlobalObject, allocator: std.mem.Allocator): ([]u8)? {
        // It takes no longer to resolve a shorter one.
        if (_.length() < 16 * 1024) {
            return null;
        }
        let leaves: [8]bun.String = undefined;
        for (*l of leaves) {
            l = bun.String.empty;
        }
        const count = @as(usize, JSC__JSString__leavesOfRope(_, leaves[0..].ptr, @intCast(leaves.len)));
        if (count == 0) {
            return null;
        }
        const used = leaves[0..count];
        let all_ascii = true;
        let utf8_len: usize = 0;
        for (leaf of used) {
            if (leaf.isUTF16()) {
                all_ascii = false;
            } else if (all_ascii && !bun.strings.isAllASCII(leaf.latin1())) {
                all_ascii = false;
            }
            utf8_len += leaf.utf8ByteLength();
        }
        const addr = unsafe { @intFromPtr(_) };
        const version = _.addressVersion();
        if (global.bunVM().rareData().last_ropes.remember(addr, version) && all_ascii) {
            return null;
        }
        const buf = allocator.alloc(u8, utf8_len) catch return null;
        let offset: usize = 0;
        for (leaf of used) {
            if (leaf.isUTF16()) {
                const res = bun.strings.copyUTF16IntoUTF8(buf[offset..], leaf.utf16());
                offset += res.written;
            } else {
                const res = bun.strings.copyLatin1IntoUTF8(buf[offset..], leaf.latin1());
                offset += res.written;
            }
        }
        if (offset != buf.len) {
            return allocator.realloc(buf, offset) catch buf[0..offset];
        }
        return buf;
    }

    static fn singleLatin1Character(global: *JSGlobalObject, character: u8): JSValue {
        return JSC__JSString__singleLatin1Character(global, character);
    }
}

const JSObject = bun.jsc.JSObject;
const ZigString = bun.jsc.ZigString;

import bun from "bun";
const JSError = bun.JSError;

const jsc = bun.jsc;
const JSGlobalObject = jsc.JSGlobalObject;
const JSValue = jsc.JSValue;
