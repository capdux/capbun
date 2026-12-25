// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/format.rs | Eco: bun-only

//! Structured clone wire format (WebKit v14, little-endian) and in-process `Message` tags.

import * as msg from "./message.cp";
import * as sc_val from "./value.cp";

pub type JsLocal = sc_val.JsLocal;
pub type JSValue = i64;
pub type WTFStringImplPtr = *!?;
pub type Failure = msg.Failure;

pub const VERSION: u32 = 14;
pub const FIRST_VERSION_WITH_64BIT_LENGTHS: u32 = 10;
pub const FIRST_VERSION_WITH_ALL_OBJECTS_POOLED: u32 = 14;
pub const MAX_DEPTH: u32 = 40000;
pub const MAX_NAMES_OF_SHAPE: usize = 129;
pub const MAX_LENGTH: usize = 0x7FFF_FFFF;

pub const TERMINATOR: u32 = 0xFFFF_FFFF;
pub const STRING_POOL: u32 = 0xFFFF_FFFE;
pub const NON_INDEX_PROPERTIES: u32 = 0xFFFF_FFFD;
pub const ATTACHED_STRING: u32 = 0xFFFF_FFFC;
pub const IS_8BIT: u32 = 0x8000_0000;
pub const AUTO_LENGTH: u64 = std.math.maxInt(u64);

/// Wire (WebKit v14) and in-process `Message` (100..114) serialization tags.
pub struct Tag {
    static {
        const ARRAY: u8 = 1;
        const OBJECT: u8 = 2;
        const UNDEFINED: u8 = 3;
        const NULL: u8 = 4;
        const INT: u8 = 5;
        const ZERO: u8 = 6;
        const ONE: u8 = 7;
        const FALSE: u8 = 8;
        const TRUE: u8 = 9;
        const DOUBLE: u8 = 10;
        const DATE: u8 = 11;
        const STRING: u8 = 16;
        const EMPTY_STRING: u8 = 17;
        const REG_EXP: u8 = 18;
        const OBJECT_REFERENCE: u8 = 19;
        const PORT: u8 = 20;
        const BUFFER: u8 = 21;
        const VIEW: u8 = 22;
        const TRANSFERRED_BUFFER: u8 = 23;
        const TRUE_OBJECT: u8 = 24;
        const FALSE_OBJECT: u8 = 25;
        const STRING_OBJECT: u8 = 26;
        const EMPTY_STRING_OBJECT: u8 = 27;
        const NUMBER_OBJECT: u8 = 28;
        const SET: u8 = 29;
        const MAP: u8 = 30;
        const NON_MAP_PROPERTIES: u8 = 31;
        const NON_SET_PROPERTIES: u8 = 32;
        const CRYPTO_KEY: u8 = 33;
        const BIG_INT: u8 = 47;
        const BIG_INT_OBJECT: u8 = 48;
        const DOM_EXCEPTION: u8 = 51;
        const RESIZABLE_BUFFER: u8 = 54;
        const ERROR: u8 = 55;
        const KEY_OBJECT: u8 = 252;
        const CERTIFICATE: u8 = 253;
        const BLOB: u8 = 254;
        const ATTACHMENT: u8 = 100;
        const ATTACHED_BUFFER: u8 = 101;
        const INT32_ARRAY: u8 = 102;
        const DOUBLE_ARRAY: u8 = 103;
        const IMMEDIATE_ARRAY: u8 = 104;
        const DENSE_ARRAY: u8 = 105;
        const NEW_SHAPE: u8 = 106;
        const OLD_SHAPE: u8 = 107;
        const ABSENT: u8 = 108;
        const LATIN1: u8 = 109;
        const UTF16: u8 = 110;
        const SAME_TEXT: u8 = 111;
        const FLAT_OBJECT: u8 = 112;
        const ATTACHED_TEXT: u8 = 113;
        const ALLOCATED_ARRAY: u8 = 114;
    }
}

pub enum ViewType: u8 {
    DataView = 0,
    Int8Array = 1,
    Uint8Array = 2,
    Uint8ClampedArray = 3,
    Int16Array = 4,
    Uint16Array = 5,
    Int32Array = 6,
    Uint32Array = 7,
    Float32Array = 8,
    Float64Array = 9,
    BigInt64Array = 10,
    BigUint64Array = 11,
    Float16Array = 12,
}

pub const VIEW_TYPES: [13]ViewType = [
    .DataView, .Int8Array, .Uint8Array, .Uint8ClampedArray,
    .Int16Array, .Uint16Array, .Int32Array, .Uint32Array,
    .Float32Array, .Float64Array, .BigInt64Array, .BigUint64Array,
    .Float16Array,
];

pub fn viewSubtag(kind: ViewType): u8 { return @intFromEnum(kind); }
pub fn viewType(subtag: u8): ViewType? {
    const idx: usize = subtag;
    if (idx >= VIEW_TYPES.len) return null;
    return VIEW_TYPES[idx];
}

pub enum ErrorType: u8 {
    Error = 0, EvalError = 1, RangeError = 2, ReferenceError = 3,
    SyntaxError = 4, TypeError = 5, URIError = 6,
}

pub struct ErrorTypeEntry {
    kind: ErrorType,
    name: []const u8,
}

pub const ERROR_TYPES: [7]ErrorTypeEntry = [
    ErrorTypeEntry{ kind: .Error, name: "Error" },
    ErrorTypeEntry{ kind: .EvalError, name: "EvalError" },
    ErrorTypeEntry{ kind: .RangeError, name: "RangeError" },
    ErrorTypeEntry{ kind: .ReferenceError, name: "ReferenceError" },
    ErrorTypeEntry{ kind: .SyntaxError, name: "SyntaxError" },
    ErrorTypeEntry{ kind: .TypeError, name: "TypeError" },
    ErrorTypeEntry{ kind: .URIError, name: "URIError" },
];

pub enum TextEncoding: u8 { Latin1 = 0, Utf16 = 1 }

pub @c {
    fn SCFmt__JSValue__getInt32(value: JSValue, out_int: *i32!): bool;
    fn SCFmt__JSValue__getDouble(value: JSValue, out_double: *f64!): bool;
    fn SCFmt__JSValue__getBoolean(value: JSValue, out_bool: *bool!): bool;
    fn SCFmt__JSValue__isNull(value: JSValue): bool;
    fn SCFmt__JsLocal__int32(val: i32): JsLocal;
    fn SCFmt__JsLocal__number(val: f64): JsLocal;
    fn SCFmt__JsLocal__boolean(val: bool): JsLocal;
    fn SCFmt__JsLocal__undefined(): JsLocal;
    fn SCFmt__JsLocal__nullValue(): JsLocal;
    fn SCFmt__WTFStringImpl__is8Bit(s: WTFStringImplPtr): bool;
    fn SCFmt__WTFStringImpl__bytePtr(s: WTFStringImplPtr): ([*]const u8!)?;
    fn SCFmt__WTFStringImpl__byteLen(s: WTFStringImplPtr): usize;
    fn SCFmt__secureZero(ptr: [*]u8!, len: usize);
}

/// A tag and what follows it.
pub struct Tagged {
    tag: u8,
    payload: u64,
    length: usize,

    static fn init(tag: u8, payload: u64, payload_length: usize): Tagged {
        return Tagged{ tag: tag, payload: payload, length: 1 + payload_length };
    }

    static fn immediate(value: JSValue): Tagged {
        let int_val: i32 = 0;
        if (unsafe { SCFmt__JSValue__getInt32(value, &int_val) }) return Tagged.int32(int_val);
        let dbl_val: f64 = 0.0;
        if (unsafe { SCFmt__JSValue__getDouble(value, &dbl_val) }) {
            return Tagged.init(Tag.DOUBLE, @as(u64, @bitCast(dbl_val)), 8);
        }
        let bool_val: bool = false;
        if (unsafe { SCFmt__JSValue__getBoolean(value, &bool_val) }) {
            return Tagged.init(Tag.FALSE + (if (bool_val) @as(u8, 1) else 0), 0, 0);
        }
        const is_n: u8 = if (unsafe { SCFmt__JSValue__isNull(value) }) 1 else 0;
        return Tagged.init(Tag.UNDEFINED + is_n, 0, 0);
    }

    static fn int32(value: i32): Tagged {
        if (value == 0 || value == 1) return Tagged.init(Tag.ZERO + @as(u8, @intCast(value)), 0, 0);
        const u: u32 = @bitCast(value);
        return Tagged.init(Tag.INT, u, 4);
    }

    fn writeTo(out: *[9]u8) {
        out[0] = _.tag;
        std.mem.writeInt(u64, out[1..9], _.payload, .little);
    }
}

pub struct SplitBytes {
    head: RacyBytes,
    tail: RacyBytes,
}

/// Non-owning slice of bytes that may come from shared/racy memory.
pub struct RacyBytes {
    bytes: []const u8,

    static fn fromSlice(bytes: []const u8): RacyBytes { return RacyBytes{ bytes: bytes }; }
    fn len(): usize { return _.bytes.len; }
    fn isEmpty(): bool { return _.bytes.len == 0; }
    fn slice(): []const u8 { return _.bytes; }

    fn splitAt(at: usize): SplitBytes? {
        if (at > _.bytes.len) return null;
        return SplitBytes{
            head: RacyBytes{ bytes: _.bytes[0..at] },
            tail: RacyBytes{ bytes: _.bytes[at.._.bytes.len] },
        };
    }

    fn firstU8(): u8? { return if (_.bytes.len >= 1) _.bytes[0] else null; }
    fn firstU16(): u16? { return if (_.bytes.len >= 2) std.mem.readInt(u16, _.bytes[0..2], .little) else null; }
    fn firstU32(): u32? { return if (_.bytes.len >= 4) std.mem.readInt(u32, _.bytes[0..4], .little) else null; }
    fn firstU64(): u64? { return if (_.bytes.len >= 8) std.mem.readInt(u64, _.bytes[0..8], .little) else null; }
    fn firstU128(): u128? { return if (_.bytes.len >= 16) std.mem.readInt(u128, _.bytes[0..16], .little) else null; }
    fn firstF64(): f64? {
        if (bits := _.firstU64()) return @as(f64, @bitCast(bits));
        return null;
    }
    fn lastU32(): u32? {
        if (_.bytes.len < 4) return null;
        return std.mem.readInt(u32, _.bytes[_.bytes.len - 4 ..][0..4], .little);
    }
    fn lastU64(): u64? {
        if (_.bytes.len < 8) return null;
        return std.mem.readInt(u64, _.bytes[_.bytes.len - 8 ..][0..8], .little);
    }
}

pub struct RacyText {
    bytes: RacyBytes,
    encoding: TextEncoding,
}

/// Latin-1 or unaligned UTF-16 text slice.
pub struct Text {
    bytes: []const u8,
    encoding: TextEncoding,

    static fn init(bytes: []const u8, encoding: TextEncoding): Text {
        return Text{ bytes: bytes, encoding: encoding };
    }

    static fn of(s: WTFStringImplPtr): Text {
        const enc = encodingOf(s);
        const len_val = unsafe { SCFmt__WTFStringImpl__byteLen(s) };
        if (len_val == 0) return Text.init("", enc);
        if (p := unsafe { SCFmt__WTFStringImpl__bytePtr(s) }) {
            return Text.init(unsafe { p[0..len_val] }, enc);
        }
        return Text.init("", enc);
    }

    fn toRacy(): RacyText {
        return RacyText{ bytes: RacyBytes.fromSlice(_.bytes), encoding: _.encoding };
    }

    fn utf16In(room: *AlignedU16): []const u16 {
        const count = _.bytes.len / 2;
        room.clear();
        if (room.reserve(count)) {
            let i: usize = 0;
            while (i < count) : (i += 1) {
                const lo: u16 = _.bytes[i * 2];
                const hi: u16 = _.bytes[i * 2 + 1];
                * = room.push(lo | (hi << 8));
            }
        }
        return room.slice();
    }
}

/// Aligned UTF-16 scratch buffer (64 inline u16s, spilling to heap with `~init()` RAII).
pub struct AlignedU16 {
    inline_buf: [64]u16 = undefined,
    heap_ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 64,

    static fn init(): AlignedU16 { return AlignedU16{}; }
    fn clear(*_) { _.len_val = 0; }
    fn slice(): []const u16 {
        if (p := _.heap_ptr) return unsafe { p[0.._.len_val] };
        return _.inline_buf[0.._.len_val];
    }

    fn reserve(*_, additional: usize): bool {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return true;
        const new_cap = @max(_.cap_val * 2, needed);
        const buf = unsafe { std.heap.c_allocator.alloc(u16, new_cap) catch return false };
        if (_.len_val > 0) {
            if (old := _.heap_ptr) {
                unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            } else {
                unsafe { @memcpy(buf[0.._.len_val], _.inline_buf[0.._.len_val]); }
            }
        }
        if (old := _.heap_ptr) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        _.heap_ptr = buf.ptr;
        _.cap_val = new_cap;
        return true;
    }

    fn push(*_, val: u16): bool {
        if (_.len_val == _.cap_val && !_.reserve(1)) return false;
        if (p := _.heap_ptr) {
            let mp = p;
            unsafe { mp[_.len_val] = val; }
        } else {
            _.inline_buf[_.len_val] = val;
        }
        _.len_val += 1;
        return true;
    }

    fn deinit(*_) {
        if (p := _.heap_ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.heap_ptr = null;
        }
        _.len_val = 0;
        _.cap_val = 64;
    }

    ~init() { _.deinit(); }
}

pub fn encodingOf(s: WTFStringImplPtr): TextEncoding {
    return if (unsafe { SCFmt__WTFStringImpl__is8Bit(s) }) .Latin1 else .Utf16;
}
pub fn encodingInHeader(header: u32): TextEncoding {
    return if ((header & IS_8BIT) == 0) .Utf16 else .Latin1;
}
pub fn encodingOfTag(tag: u8): TextEncoding {
    return if (tag == Tag.LATIN1) .Latin1 else .Utf16;
}

/// Up to 16 bytes packed into a little-endian `u128` with trailing zero bytes.
pub fn pack(bytes: RacyBytes): u128 {
    const length: u32 = @intCast(bytes.len());
    if (first := bytes.firstU64()) {
        if (last := bytes.lastU64()) {
            const shift_amt: u32 = 128 - 8 * length;
            const rest: u64 = if (shift_amt >= 64) 0 else last >> @as(u6, @intCast(shift_amt));
            return (@as(u128, rest) << 64) | @as(u128, first);
        }
    }
    if (first := bytes.firstU32()) {
        if (last := bytes.lastU32()) {
            const shift_amt: u6 = @intCast(8 * length - 32);
            return (@as(u64, last) << shift_amt) | @as(u64, first);
        }
    }
    let acc: u32 = 0;
    let at: usize = 0;
    while (at < 3 && at < bytes.len()) : (at += 1) {
        const b: u32 = bytes.bytes[at];
        acc |= b << @as(u5, @intCast(8 * at));
    }
    return acc;
}

fn buildMasks(): [17]u128 {
    let masks: [17]u128 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let length: usize = 1;
    while (length <= 16) : (length += 1) {
        masks[length] = std.math.maxInt(u128) >> @as(u7, @intCast(128 - 8 * length));
    }
    return masks;
}

const MASKS: [17]u128 = comptime buildMasks();

fn packPrefix(bytes: RacyBytes, length: usize): u128 {
    if (first := bytes.firstU128()) return first & MASKS[length];
    if (sp := bytes.splitAt(length)) return pack(sp.head);
    return 0;
}

pub fn fold(packed_val: u128, seeds: [2]u64): u64 {
    const first: u64 = @as(u64, @truncate(packed_val)) ^ seeds[0];
    const second: u64 = @as(u64, @truncate(packed_val >> 64)) ^ seeds[1];
    const product: u128 = @as(u128, first) * @as(u128, second);
    return @as(u64, @truncate(product)) ^ @as(u64, @truncate(product >> 64));
}

pub fn indexWidth(pool_size: usize): usize {
    const gt_u8: usize = if (pool_size > 0xFF) 1 else 0;
    const gt_u16: usize = if (pool_size > 0xFFFF) 2 else 0;
    return 1 + gt_u8 + gt_u16;
}

pub fn indexMask(width: usize): u32 {
    return std.math.maxInt(u32) >> @as(u5, @intCast(32 - 8 * width));
}

/// Owned byte buffer with deterministic `~init()` RAII cleanup.
pub struct ByteVec {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteVec { return ByteVec{}; }
    static fn fromSliceCopy(data: []const u8): ByteVec {
        let v = ByteVec.init();
        if (data.len > 0 && v.tryReserveExact(data.len)) v.extendFromSlice(data);
        return move v;
    }

    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }
    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn reallocTo(*_, new_cap: usize): bool {
        const buf = unsafe { std.heap.c_allocator.alloc(u8, new_cap) catch return false };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
        return true;
    }

    fn tryReserveExact(*_, additional: usize): bool {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return true;
        return _.reallocTo(needed);
    }

    fn tryReserve(*_, additional: usize): bool {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return true;
        return _.reallocTo(@max(if (_.cap_val == 0) needed else _.cap_val * 2, needed));
    }

    fn resize(*_, new_len: usize, fill: u8) {
        if (new_len > _.len_val) {
            if (new_len > _.cap_val && !_.tryReserve(new_len - _.len_val)) return;
            if (p := _.ptr) unsafe { @memset(p[_.len_val..new_len], fill); }
        }
        _.len_val = new_len;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
    }

    fn extendFromSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        if (_.len_val + data.len > _.cap_val && !_.tryReserve(data.len)) return;
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val .. _.len_val + data.len], data); }
            _.len_val += data.len;
        }
    }

    fn take(*_): ByteVec {
        const out = ByteVec{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
        return move out;
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
        }
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

/// Reusable buffer left from one `Writer` to the next.
pub struct Allocation {
    bytes: ByteVec = ByteVec.init(),
    expected: usize = 0,

    static fn init(): Allocation { return Allocation{}; }
    fn deinit(*_) {
        _.bytes.deinit();
        _.expected = 0;
    }
    ~init() { _.deinit(); }
}

/// Wire serializer writer. Drops on overflow/OOM and sets `has_failed`.
pub struct Writer {
    static {
        const FIRST_ROOM: usize = 256;
        const CLEARED_ROOM: usize = 96;
        const ROOM_STEP: usize = 4096;
        const SPARE_ROOM: usize = 64;
    }

    bytes: ByteVec = ByteVec.init(),
    position: u32 = 0,
    has_failed: bool = false,
    holds_secret: bool = false,
    attached: usize = 0,
    outgrown: ByteVec = ByteVec.init(),
    needed_at_first: usize = 0,
    expected: usize = 0,

    static fn init(allocation: *Allocation): Writer {
        let bytes = allocation.bytes.take();
        if (bytes.len() >= Writer.CLEARED_ROOM) {
            let s = bytes.sliceMut();
            @memset(s[0..Writer.CLEARED_ROOM], 0);
        }
        return Writer{
            bytes: move bytes,
            position: 0,
            has_failed: false,
            holds_secret: false,
            attached: 0,
            outgrown: ByteVec.init(),
            needed_at_first: 0,
            expected: allocation.expected,
        };
    }

    fn finish(move _, allocation: *Allocation) {
        let kept = ByteVec.init();
        let used: usize = 0;
        if (_.outgrown.len() == 0) {
            kept = _.bytes.take();
            used = _.position;
        } else {
            used = _.outgrown.len();
            kept = _.outgrown.take();
        }
        if (_.holds_secret && used > 0) {
            if (p := kept.ptr) unsafe { SCFmt__secureZero(p, @min(used, kept.len())); }
        }
        allocation.bytes.deinit();
        allocation.bytes = move kept;
        allocation.expected = _.expected;
        _.bytes.deinit();
        _.outgrown.deinit();
    }

    fn len(): usize { return _.position; }
    fn written(): []const u8 {
        const s = _.bytes.slice();
        return s[0..@min(_.len(), s.len)];
    }

    fn packAt(start: usize, length: usize): u128? {
        const s = _.bytes.slice();
        if (start > s.len || s.len - start < length) return null;
        return packPrefix(RacyBytes.fromSlice(s[start..s.len]), length);
    }

    fn paddedBytes(n: usize, padding: usize): ([]const u8)? {
        if (n > Writer.CLEARED_ROOM || _.len() + padding > n) return null;
        const s = _.bytes.slice();
        if (s.len < n) return null;
        return s[0..n];
    }

    fn truncate(*_, length: usize) {
        const clamped: u32 = @intCast(@min(length, MAX_LENGTH));
        if (clamped < _.position) _.position = clamped;
    }

    fn patchU32(*_, at: usize, value: u32) {
        let s = _.bytes.sliceMut();
        if (at + 4 <= s.len) std.mem.writeInt(u32, s[at..][0..4], value, .little);
    }

    fn take(*_): ByteVec {
        const length = _.len();
        if (_.outgrown.isEmpty()) return ByteVec.fromSliceCopy(_.written());
        const has_grown = length > _.needed_at_first + Writer.ROOM_STEP;
        _.expected = if (has_grown) length + length / 16 else 0;
        if (length + length / 2 < _.bytes.capacity()) {
            let copy = ByteVec.init();
            if (copy.tryReserveExact(length)) {
                copy.extendFromSlice(_.written());
                return move copy;
            }
        }
        _.bytes.truncate(length);
        _.position = 0;
        return _.bytes.take();
    }

    fn allocate(*_, additional: usize): bool {
        if (!_.has_failed && !_.tryAllocate(additional)) _.has_failed = true;
        return !_.has_failed;
    }

    static fn tryReserveAny(buf: *ByteVec, totals: [3]usize): bool {
        let i: usize = 0;
        while (i < 3) : (i += 1) {
            const target = @min(totals[i], MAX_LENGTH);
            if (target <= buf.len() || buf.tryReserveExact(target - buf.len())) return true;
        }
        return false;
    }

    fn tryAllocate(*_, additional: usize): bool {
        const length = _.len();
        if (additional > MAX_LENGTH - length) return false;
        const needed = length + additional;
        if (_.bytes.len() < @min(needed, Writer.ROOM_STEP) && _.outgrown.isEmpty()) {
            const room_size = if (needed <= Writer.FIRST_ROOM) Writer.FIRST_ROOM else Writer.ROOM_STEP;
            if (!_.bytes.tryReserve(room_size - _.bytes.len())) return false;
            _.bytes.resize(room_size, 0);
        }
        const cap = _.bytes.capacity();
        if (needed <= cap) return true;

        const base_gen = if (_.outgrown.isEmpty()) needed + Writer.SPARE_ROOM else needed + needed / 4;
        const generous = @max(@max(base_gen, cap * 2), @min(_.expected, needed * 16));
        const totals: [3]usize = [generous, needed + needed / 16, needed];

        if (!_.outgrown.isEmpty()) {
            _.bytes.truncate(length);
            return Writer.tryReserveAny(&_.bytes, totals);
        }
        let larger = ByteVec.init();
        if (!Writer.tryReserveAny(&larger, totals)) return false;
        larger.extendFromSlice(_.written());
        _.bytes.resize(cap, 0);
        _.outgrown.deinit();
        _.outgrown = _.bytes.take();
        _.bytes = move larger;
        _.needed_at_first = needed;
        return true;
    }

    fn expect(*_, additional: usize) {
        if (additional > Writer.ROOM_STEP) * = _.tryAllocate(additional);
    }

    fn room(*_, additional: usize): ([]u8)? {
        if (_.bytes.len() - _.len() < additional && !_.makeRoom(additional)) return null;
        let s = _.bytes.sliceMut();
        return s[_.len()..s.len];
    }

    fn makeRoom(*_, additional: usize): bool {
        if (!_.allocate(additional)) return false;
        _.bytes.resize(@min(_.len() + additional + Writer.ROOM_STEP, _.bytes.capacity()), 0);
        return true;
    }

    fn advance(*_, length: usize) { _.position += @as(u32, @intCast(length)); }

    fn appendWith(*_, length: usize, ctx: *!?, append_fn: *const fn (*!?, *ByteVec)): bool {
        const fits = (_.bytes.capacity() - _.len() >= length) || _.allocate(length);
        if (fits) {
            _.bytes.truncate(_.len());
            unsafe { append_fn(ctx, &_.bytes); }
            _.position = @intCast(_.bytes.len());
        }
        return fits;
    }

    fn canTake(additional: u64): bool {
        const used = _.len() + _.attached;
        return additional <= (if (used >= MAX_LENGTH) @as(usize, 0) else MAX_LENGTH - used);
    }

    fn countAttached(*_, length: usize) { _.attached += length; }

    fn tagged(*_, it: Tagged) {
        const start = _.len();
        if (start + 9 <= _.bytes.len()) {
            let s = _.bytes.sliceMut();
            it.writeTo(s[start..][0..9]);
            _.advance(it.length);
        } else {
            _.taggedWithoutRoom(it.tag, it.payload, it.length);
        }
    }

    fn taggedWithoutRoom(*_, tag: u8, payload: u64, length: usize) {
        let buf: [9]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
        Tagged.init(tag, payload, 8).writeTo(&buf);
        _.sliceWithoutRoom(buf[0..length]);
    }

    fn number(*_, value: u64, length: usize) {
        const start = _.len();
        if (start + 8 <= _.bytes.len()) {
            let s = _.bytes.sliceMut();
            std.mem.writeInt(u64, s[start..][0..8], value, .little);
            _.advance(length);
        } else {
            _.numberWithoutRoom(value, length);
        }
    }

    fn numberWithoutRoom(*_, value: u64, length: usize) {
        let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, buf[0..8], value, .little);
        _.sliceWithoutRoom(buf[0..length]);
    }

    fn writePacked(*_, n: usize, header: u64, packed_val: u128, length: usize) {
        const start = _.len();
        if (start + 24 <= _.bytes.len() && n <= 8) {
            let s = _.bytes.sliceMut();
            std.mem.writeInt(u64, s[start..][0..8], header, .little);
            std.mem.writeInt(u128, s[start + n ..][0..16], packed_val, .little);
            _.advance(n + length);
        } else {
            _.packedWithoutRoom(header, n, packed_val, length);
        }
    }

    fn packedWithoutRoom(*_, header: u64, n: usize, packed_val: u128, length: usize) {
        _.number(header, n);
        let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u128, buf[0..16], packed_val, .little);
        _.writeSlice(buf[0..length]);
    }

    fn withHeader(*_, n: usize, header: u64, data: []const u8) {
        if (data.len <= 16) {
            _.writePacked(n, header, pack(RacyBytes.fromSlice(data)), data.len);
        } else {
            _.number(header, n);
            _.writeSlice(data);
        }
    }

    fn writeSlice(*_, data: []const u8) {
        const start = _.len();
        if (start + data.len <= _.bytes.len()) {
            let s = _.bytes.sliceMut();
            @memcpy(s[start .. start + data.len], data);
            _.advance(data.len);
        } else {
            _.sliceWithoutRoom(data);
        }
    }

    fn sliceWithoutRoom(*_, data: []const u8) {
        if (_.allocate(data.len)) {
            _.bytes.truncate(_.len());
            _.bytes.extendFromSlice(data);
            _.position = @intCast(_.bytes.len());
            const room_size = if (data.len < Writer.ROOM_STEP) Writer.ROOM_STEP else Writer.SPARE_ROOM;
            _.bytes.resize(@min(_.len() + room_size, _.bytes.capacity()), 0);
        }
    }

    fn writeU8(*_, value: u8) { _.number(value, 1); }
    fn writeU32(*_, value: u32) { _.number(value, 4); }
    fn writeU64(*_, value: u64) { _.number(value, 8); }
    fn taggedU8(*_, tag: u8, value: u8) { _.number(@as(u64, tag) | (@as(u64, value) << 8), 2); }
    fn taggedU32(*_, tag: u8, value: u32) { _.number((@as(u64, value) << 8) | @as(u64, tag), 5); }
    fn taggedU64(*_, tag: u8, value: u64) { _.tagged(Tagged.init(tag, value, 8)); }
    fn writeBool(*_, value: bool) { _.writeU32(if (value) 1 else 0); }
    fn counted(*_, data: []const u8) {
        _.writeU32(@intCast(data.len));
        _.writeSlice(data);
    }
    fn objectReference(*_, index: u32, pool_size: usize) {
        _.number((@as(u64, index) << 8) | @as(u64, Tag.OBJECT_REFERENCE), 1 + indexWidth(pool_size));
    }
    fn pooledString(*_, index: u32, width: usize) {
        _.number((@as(u64, index) << 32) | @as(u64, STRING_POOL), 4 + width);
    }
    fn pooledStringValue(*_, index: u32, width: usize) {
        _.tagged(Tagged.init(Tag.STRING, (@as(u64, index) << 32) | @as(u64, STRING_POOL), 4 + width));
    }
    fn writeText(*_, text: Text) { _.withHeader(4, textHeader(text), text.bytes); }
    fn writeAll(*_, data: []const u8) { _.writeSlice(data); }

    fn deinit(*_) {
        _.bytes.deinit();
        _.outgrown.deinit();
    }
    ~init() { _.deinit(); }
}

pub fn textHeader(text: Text): u32 {
    return switch (text.encoding) {
        .Latin1 => @as(u32, @intCast(text.bytes.len)) | IS_8BIT,
        .Utf16 => @as(u32, @intCast(text.bytes.len / 2)),
    };
}

pub fn isInline(header: u32): bool { return (header & ~IS_8BIT) < (MAX_LENGTH / 2); }
pub fn byteLength(header: u32): usize {
    const count: usize = header & ~IS_8BIT;
    return if ((header & IS_8BIT) == 0) count << 1 else count;
}

pub struct SplitTextResult {
    text: Text,
    rest: []const u8,
}

pub fn splitText(bytes: []const u8): SplitTextResult? {
    if (bytes.len < 4) return null;
    const header = std.mem.readInt(u32, bytes[0..4], .little);
    const after = bytes[4..bytes.len];
    const blen = byteLength(header);
    if (blen > after.len) return null;
    return SplitTextResult{
        text: Text.init(after[0..blen], encodingInHeader(header)),
        rest: after[blen..after.len],
    };
}

pub struct ImmediateResult {
    value: JsLocal,
    length: usize,
}

pub fn decodeImmediate(tag: u8, payload: u64): ImmediateResult? {
    if (tag == Tag.INT) {
        const iv: i32 = @bitCast(@as(u32, @truncate(payload)));
        return ImmediateResult{ value: unsafe { SCFmt__JsLocal__int32(iv) }, length: 5 };
    }
    if (tag == Tag.DOUBLE) {
        return ImmediateResult{ value: unsafe { SCFmt__JsLocal__number(@as(f64, @bitCast(payload))) }, length: 9 };
    }
    if (tag == Tag.UNDEFINED) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__undefined() }, length: 1 };
    if (tag == Tag.NULL) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__nullValue() }, length: 1 };
    if (tag == Tag.ZERO) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__int32(0) }, length: 1 };
    if (tag == Tag.ONE) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__int32(1) }, length: 1 };
    if (tag == Tag.FALSE) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__boolean(false) }, length: 1 };
    if (tag == Tag.TRUE) return ImmediateResult{ value: unsafe { SCFmt__JsLocal__boolean(true) }, length: 1 };
    return null;
}

pub union(enum) StringHeader { terminator, pooled, attached, inline_header: u32 }

pub struct PeekResult {
    tag: u8,
    payload: u64,
}

/// Wire format reader over `RacyBytes`.
pub struct Reader {
    rest: RacyBytes,

    static fn init(bytes: RacyBytes): Reader { return Reader{ rest: bytes }; }

    fn readU8(*_): u8!Failure {
        if (v := _.rest.firstU8()) { _.skip(1)?; return v; }
        return error.Invalid;
    }
    fn readU16(*_): u16!Failure {
        if (v := _.rest.firstU16()) { _.skip(2)?; return v; }
        return error.Invalid;
    }
    fn readU32(*_): u32!Failure {
        if (v := _.rest.firstU32()) { _.skip(4)?; return v; }
        return error.Invalid;
    }
    fn readU64(*_): u64!Failure {
        if (v := _.rest.firstU64()) { _.skip(8)?; return v; }
        return error.Invalid;
    }
    fn readF64(*_): f64!Failure {
        if (v := _.rest.firstF64()) { _.skip(8)?; return v; }
        return error.Invalid;
    }

    fn take(*_, length: u64): RacyBytes!Failure {
        if (length > MAX_LENGTH) return error.Invalid;
        if (sp := _.rest.splitAt(@intCast(length))) { _.rest = sp.tail; return sp.head; }
        return error.Invalid;
    }

    fn skip(*_, length: usize)!Failure {
        if (sp := _.rest.splitAt(length)) { _.rest = sp.tail; return; }
        return error.Invalid;
    }

    fn peek(): PeekResult? {
        if (sp := _.rest.splitAt(9)) {
            if (t := sp.head.firstU8()) {
                if (p := sp.head.lastU64()) return PeekResult{ tag: t, payload: p };
            }
        }
        return null;
    }

    fn peekLast(*_): PeekResult!Failure {
        const t = _.readU8()?;
        return PeekResult{ tag: t, payload: @truncate(pack(_.rest)) };
    }

    fn tryImmediate(*_): JsLocal? {
        if (pk := _.peek()) {
            if (imm := decodeImmediate(pk.tag, pk.payload)) {
                _.skip(imm.length) catch return null;
                return imm.value;
            }
        }
        return null;
    }

    fn immediate(*_): JsLocal!Failure {
        let pk = PeekResult{ tag: 0, payload: 0 };
        if (p := _.peek()) {
            pk = p;
        } else {
            let copy = Reader{ rest: _.rest };
            pk = copy.peekLast()?;
        }
        if (imm := decodeImmediate(pk.tag, pk.payload)) {
            * = _.take(imm.length)?;
            return imm.value;
        }
        return error.Invalid;
    }

    fn readBool(*_): bool!Failure {
        const signed: i32 = @bitCast(_.readU32()?);
        if (signed == 0) return false;
        if (signed >= 2) return error.Invalid;
        return true;
    }

    fn counted(*_): RacyBytes!Failure { return _.take(_.readU32()?); }
    fn countedChunks(*_, chunk_size: u64): RacyBytes!Failure {
        return _.take(@as(u64, _.readU32()?) * chunk_size);
    }

    fn skipIf(*_, tag: u8): bool {
        if (b := _.rest.firstU8()) {
            if (b == tag) { _.skip(1) catch return false; return true; }
        }
        return false;
    }

    fn isAtTerminator(): bool {
        if (v := _.rest.firstU32()) return v == TERMINATOR;
        return false;
    }

    fn skipTerminator(*_): bool {
        if (_.isAtTerminator()) { _.skip(4) catch return false; return true; }
        return false;
    }

    fn readIndex(*_, pool_size: usize): usize!Failure {
        let idx: usize = 0;
        if (pool_size <= 0xFF) { idx = _.readU8()?; }
        else if (pool_size <= 0xFFFF) { idx = _.readU16()?; }
        else { idx = _.readU32()?; }
        return if (idx < pool_size) idx else error.Invalid;
    }

    fn stringHeader(*_): StringHeader!Failure {
        const header = _.readU32()?;
        if (isInline(header)) return StringHeader{ inline_header: header };
        if (header == TERMINATOR) return StringHeader.terminator;
        if (header == STRING_POOL) return StringHeader.pooled;
        if (header == ATTACHED_STRING) return StringHeader.attached;
        return error.Invalid;
    }

    fn readText(*_, header: u32): RacyText!Failure {
        return RacyText{ bytes: _.take(byteLength(header))?, encoding: encodingInHeader(header) };
    }

    fn shortText(*_, tag: u8): RacyText!Failure {
        return RacyText{ bytes: _.take(_.readU8()?)?, encoding: encodingOfTag(tag) };
    }

    fn inlineText(*_): RacyText!Failure {
        return switch (_.stringHeader()?) {
            .inline_header h => _.readText(h),
            else => error.Invalid,
        };
    }
}
