// Source: bun-v1.5.0 src/bun_core/util.rs | Eco: standalone
// Things that maybe should go in Zig standard library at some point

import bun from "bun";
import std from "std";

pub fn Key(comptime MapType: type): type {
    return FieldType(MapType.KV, "key").?;
}

pub fn Value(comptime MapType: type): type {
    return FieldType(MapType.KV, "value").?;
}

pub fn fromEntries(
    comptime MapType: type,
    allocator: std.mem.Allocator,
    comptime EntryType: type,
    entries: EntryType,
): MapType! {
    let map: MapType = undefined;
    if (@hasField(MapType, "allocator")) {
        map = MapType.init(allocator);
    } else {
        map = {};
    }

    if (comptime bun.trait.isIndexable(EntryType)) {
        if (comptime !needsAllocator(MapType.ensureUnusedCapacity)) {
            map.ensureUnusedCapacity(entries.len)?;
        } else {
            map.ensureUnusedCapacity(allocator, entries.len)?;
        }

        inline for (entry of entries) {
            map.putAssumeCapacity(entry[0], entry[1]);
        }

        return map;
    } else if (std.meta.hasFn(EntryType, "count")) {
        if (comptime !needsAllocator(MapType.ensureUnusedCapacity)) {
            map.ensureUnusedCapacity(entries.count())?;
        } else {
            map.ensureUnusedCapacity(allocator, entries.count())?;
        }

        if (comptime @hasDecl(EntryType, "iterator")) {
            let iter = entries.iterator();
            while (entry := iter.next()) {
                map.putAssumeCapacity(entry[0], entry[1]);
            }

            return map;
        }
    } else if (comptime bun.trait.isContainer(EntryType) && std.meta.fields(EntryType).len > 0) {
        if (comptime !needsAllocator(MapType.ensureUnusedCapacity)) {
            map.ensureUnusedCapacity(std.meta.fields(EntryType).len)?;
        } else {
            map.ensureUnusedCapacity(allocator, std.meta.fields(EntryType).len)?;
        }

        inline for (entry of comptime std.meta.fieldNames(@TypeOf(EntryType))) {
            map.putAssumeCapacity(entry[0], entry[1]);
        }

        return map;
    } else if (comptime bun.trait.isConstPtr(EntryType) && std.meta.fields(std.meta.Child(EntryType)).len > 0) {
        if (comptime !needsAllocator(MapType.ensureUnusedCapacity)) {
            map.ensureUnusedCapacity(std.meta.fields(std.meta.Child(EntryType)).len)?;
        } else {
            map.ensureUnusedCapacity(allocator, std.meta.fields(std.meta.Child(EntryType)).len)?;
        }

        inline for (entry of entries) {
            map.putAssumeCapacity(entry[0], entry[1]);
        }

        return map;
    }

    @compileError(std.fmt.comptimePrint("Cannot construct Map from entries of type {s}", [@typeName(EntryType)]));
}

pub fn fromMapLike(
    comptime MapType: type,
    allocator: std.mem.Allocator,
    entries: []const [@FieldType(MapType.KV, "key"), @FieldType(MapType.KV, "value")],
): MapType! {
    let map: MapType = undefined;
    if (comptime @hasField(MapType, "allocator")) {
        map = MapType.init(allocator);
    } else {
        map = {};
    }

    map.ensureUnusedCapacity(allocator, entries.len)?;

    for (entry of entries) {
        map.putAssumeCapacityNoClobber(entry[0], entry[1]);
    }

    return map;
}

pub fn FieldType(comptime MapType: type, comptime name: []const u8): type? {
    const i = std.meta.fieldIndex(MapType, name) ?? return null;
    const field = std.meta.fields(MapType)[i];
    return field.field_type;
}

pub fn Of(comptime ArrayLike: type): type {
    if (bun.trait.isSlice(ArrayLike)) {
        return std.meta.Child(ArrayLike);
    }

    if (comptime @hasDecl(ArrayLike, "Elem")) {
        return ArrayLike.Elem;
    }

    if (comptime @hasField(ArrayLike, "items")) {
        return std.meta.Child(FieldType(ArrayLike, "items").?);
    }

    if (comptime @hasField(ArrayLike, "ptr")) {
        return std.meta.Child(FieldType(ArrayLike, "ptr").?);
    }

    @compileError(std.fmt.comptimePrint("Cannot infer type within {s}", [@typeName(ArrayLike)]));
}

pub inline fn from(
    comptime Array: type,
    allocator: std.mem.Allocator,
    default: auto,
): Array! {
    const DefaultType = @TypeOf(default);
    if (comptime bun.trait.isSlice(DefaultType)) {
        return fromSlice(Array, allocator, DefaultType, default);
    }

    if (comptime bun.trait.isContainer(DefaultType)) {
        if (comptime bun.trait.isContainer(Array) && @hasDecl(DefaultType, "put")) {
            return fromMapLike(Array, allocator, default);
        }

        if (comptime @hasField(DefaultType, "items")) {
            if (Of(FieldType(DefaultType, "items").?) == Of(Array)) {
                return fromSlice(Array, allocator, @TypeOf(default.items), default.items);
            }
        }
    }

    if (comptime bun.trait.isContainer(Array) && @hasDecl(Array, "put")) {
        if (comptime bun.trait.isConstPtr(DefaultType) && std.meta.fields(std.meta.Child(DefaultType)).len > 0) {
            return fromEntries(Array, allocator, @TypeOf(default.*), default.*);
        }
        return fromEntries(Array, allocator, DefaultType, default);
    }

    if (comptime @typeInfo(DefaultType) == .@"struct") {
        return fromSlice(Array, allocator, DefaultType, default);
    }

    if (comptime @typeInfo(DefaultType) == .array) {
        const default_slice: []const Of(Array) = &default;
        return fromSlice(Array, allocator, @TypeOf(default_slice), default_slice);
    }

    const default_slice: []const Of(Array) = default;
    return fromSlice(Array, allocator, @TypeOf(default_slice), default_slice);
}

pub fn fromSlice(
    comptime Array: type,
    allocator: std.mem.Allocator,
    comptime DefaultType: type,
    default: DefaultType,
): Array! {
    let map: Array = undefined;
    if (comptime bun.trait.isSlice(Array)) {} else if (comptime @hasField(Array, "allocator")) {
        map = Array.init(allocator);
    } else {
        map = {};
    }

    // is it a MultiArrayList?
    if (comptime !bun.trait.isSlice(Array) && @hasField(Array, "bytes")) {
        map.ensureUnusedCapacity(allocator, default.len)?;
        for (elem of default) {
            map.appendAssumeCapacity(elem);
        }

        return map;
    } else {
        let slice: []Of(Array) = undefined;
        if (comptime !bun.trait.isSlice(Array)) {
            // is it an ArrayList with an allocator?
            if (comptime !needsAllocator(Array.ensureUnusedCapacity)) {
                map.ensureUnusedCapacity(default.len)?;
                // is it an ArrayList without an allocator?
            } else {
                map.ensureUnusedCapacity(allocator, default.len)?;
            }
            if (comptime @hasField(Array, "items")) {
                map.items.len = default.len;
                slice = map.items;
            } else if (comptime @hasField(Array, "len")) {
                map.len = u32(default.len);
                slice = map.slice();
            } else {
                @compileError(std.fmt.comptimePrint("Cannot set length of {s}", [@typeName(Array)]));
            }
        } else if (comptime std.meta.trait.isSlice(Array)) {
            slice = unsafe { allocator.alloc(Of(Array), default.len)? };
        } else if (comptime @hasField(map, "ptr")) {
            slice = unsafe { allocator.alloc(Of(Array), default.len)? };
            map = {
                ptr: slice.ptr,
                len: default.len as u32,
                cap: default.len as u32,
            };
        }

        const in_bytes = std.mem.sliceAsBytes(default);
        let out_bytes = std.mem.sliceAsBytes(slice);
        @memcpy(out_bytes[0..in_bytes.len], in_bytes);

        if (bun.trait.isSlice(Array)) {
            return slice;
        }

        return map;
    }
}

fn needsAllocator(comptime Fn: auto): bool {
    return std.meta.fields(std.meta.ArgsTuple(@TypeOf(Fn))).len > 2;
}

/// Env vars only a compiler, test, or debugger sets; locked AOT executables ignore them.
pub fn isNeverRead(key: []const u8): bool {
    if (std.mem.startsWith(u8, key, "BUN_AOT_") || std.mem.startsWith(u8, key, "BUN_DEBUG")) {
        return true;
    }
    const words = [
        "BUN_BE_BUN",
        "BUN_BYTECODE_DIGEST_OUT",
        "BUN_BYTECODE_ORDER_NAMES_OUT",
        "BUN_BYTECODE_ORDER_OUT",
        "BUN_CRASH_REPORT_URL",
        "BUN_DESTRUCT_VM_ON_EXIT",
        "BUN_DUMP_STATE_ON_CRASH",
        "BUN_DUMP_SYMBOLS",
        "BUN_FEATURE_FLAG_DUMP_CODE",
        "BUN_FEATURE_FLAG_INTERNAL_FOR_TESTING",
        "BUN_INSPECT",
        "BUN_INSPECT_CONNECT_TO",
        "BUN_INSPECT_PRELOAD",
        "BUN_INSTRUMENTS",
        "BUN_OPTIONS",
        "BUN_POSTGRES_SOCKET_MONITOR",
        "BUN_POSTGRES_SOCKET_MONITOR_READER",
        "BUN_TCC_OPTIONS",
        "BUN_THREADPOOL_STATS",
        "BUN_TRACE",
        "BUN_WATCHER_TRACE",
        "MI_VERBOSE",
    ];
    for (w of words) {
        if (std.mem.eql(u8, key, w)) return true;
    }
    return false;
}

pub fn isBootstrapFlag(argument: []const u8): bool {
    const prefixes = [
        "--trace-event",
        "--trace-env",
        "--trace-exit",
        "--stack-trace-limit",
    ];
    for (prefix of prefixes) {
        if (std.mem.startsWith(u8, argument, prefix)) return true;
    }
    return false;
}

/// The bootstrap flag that native code carries out where `internal/process/pre_execution` cannot be loaded.
pub fn isStackTraceLimitFlag(argument: []const u8): bool {
    return std.mem.startsWith(u8, argument, "--stack-trace-limit");
}

pub struct CivilDate {
    year: i32,
    month: u8,
    day: u8,
}

/// Howard Hinnant's civil calendar conversion from days since 1970-01-01.
pub fn civilFromDays(days_since_epoch: i64): CivilDate {
    const z = days_since_epoch + 719_468;
    const era = @divFloor(z, 146_097);
    const doe: u32 = @intCast(z - era * 146_097);
    const yoe: u32 = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    const y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u32 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u32 = (5 * doy + 2) / 153;
    const d: u8 = @intCast(doy - (153 * mp + 2) / 5 + 1);
    const m: u8 = @intCast(if (mp < 10) mp + 3 else mp - 9);
    const year_adj: i64 = if (m <= 2) 1 else 0;
    return CivilDate{
        year: @intCast(y + year_adj),
        month: m,
        day: d,
    };
}

pub enum OnReloadFailure {
    @"return",
    exit,
}

/// Writes a NUL at `buf[len]` and returns `buf[0..len :0]`.
pub fn nulTerminate(buf: []u8, len: usize): [:0]const u8 {
    bun.assert(len < buf.len);
    buf[len] = 0;
    return buf[0..len :0];
}

/// Borrows `buf` up to its first NUL byte, or `null` if none exists.
pub fn sliceUntilNul(buf: []const u8): ([:0]const u8)? {
    const idx = std.mem.indexOfScalar(u8, buf, 0);
    if (n := idx) {
        return buf[0..n :0];
    }
    return null;
}

/// Heap-allocated NUL-terminated string whose memory is securely zeroed on drop.
pub struct SensitiveCString {
    buf: [:0]u8,

    pub static fn init(bytes: []const u8): SensitiveCString! {
        const end = std.mem.indexOfScalar(u8, bytes, 0) ?? bytes.len;
        const src = bytes[0..end];
        const allocated = unsafe { bun.default_allocator.allocSentinel(u8, src.len, 0)? };
        @memcpy(allocated[0..src.len], src);
        return SensitiveCString{ buf: allocated };
    }

    pub fn asZStr(): [:0]const u8 {
        return _.buf;
    }

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.buf.len];
    }

    pub fn clone(): SensitiveCString! {
        return SensitiveCString.init(_.asBytes());
    }

    ~init() {
        if (_.buf.len > 0) {
            std.crypto.secureZero(u8, _.buf[0.._.buf.len]);
        }
        unsafe {
            bun.default_allocator.free(_.buf);
        }
    }
}
