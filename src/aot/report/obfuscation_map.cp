// Source: bun-v1.5.0 src/aot/report/obfuscation_map.rs | Eco: decouple

import engine_records from "../engine/records.cp";
import fmt_mod from "./format.cp";

pub const ModuleId = engine_records.ModuleId;
pub const Position = engine_records.Position;
pub const SourceLocation = engine_records.SourceLocation;
pub const positionOf = engine_records.positionOf;
pub const PathPrinter = fmt_mod.PathPrinter;

pub const UNNAMED_FUNCTION: []const u8 = "?";

const BASE64_CHARS: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

pub struct Located {
    module: ModuleId,
    line: u32,
    column: u32,
}

pub enum SourceKind: u8 {
    Module,
    Native,
}

pub struct SourceRef {
    kind: SourceKind,
    module: ModuleId,

    static fn fromModule(module: ModuleId): SourceRef {
        return SourceRef{ kind: .Module, module: module };
    }

    static fn native(): SourceRef {
        return SourceRef{ kind: .Native, module: ModuleId.new(0) };
    }

    fn eql(other: SourceRef): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Native) return true;
        return _.module.eql(other.module);
    }
}

pub struct Original {
    source: u32,
    line: u32,
    column: u32,
    name: u32?,
}

pub struct Site {
    function: u32,
    site: u32,
    original: Original?,
}

pub struct Executable {
    file_name: []const u8,
    debug_id: ([]const u8)?,
}

pub struct ObfuscatedSiteRecord {
    location: SourceLocation,
    function: u32,
    site: u32,
    name_offset: u32,
    name_length: u32,
}

pub struct FunctionStart {
    line: u32,
    column: u32,
    name: u32?,
}

pub fn sourceWithoutText(record: ObfuscatedSiteRecord): SourceRef {
    if (pos := positionOf(record.location)) {
        return SourceRef.fromModule(pos.module);
    }
    return SourceRef.native();
}

pub fn internSource(list: *std.array_list.Managed(SourceRef), key: SourceRef): u32! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i].eql(key)) return @as(u32, @intCast(i));
    }
    const idx = @as(u32, @intCast(list.items.len));
    list.append(key)?;
    return idx;
}

pub fn internName(list: *std.array_list.Managed([]const u8), key: []const u8): u32! {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (std.mem.eql(u8, list.items[i], key)) return @as(u32, @intCast(i));
    }
    const idx = @as(u32, @intCast(list.items.len));
    list.append(key)?;
    return idx;
}

fn siteRecordLessThan(lhs: ObfuscatedSiteRecord, rhs: ObfuscatedSiteRecord): bool {
    if (lhs.function != rhs.function) return lhs.function < rhs.function;
    return lhs.site < rhs.site;
}

pub fn sortRecords(
    allocator: std.mem.Allocator,
    records: []const ObfuscatedSiteRecord,
): std.array_list.Managed(ObfuscatedSiteRecord)! {
    let sorted = std.array_list.Managed(ObfuscatedSiteRecord).init(allocator);
    errdefer sorted.deinit();
    sorted.appendSlice(records)?;
    let i: usize = 1;
    while (i < sorted.items.len) : (i += 1) {
        const cur = sorted.items[i];
        let j: usize = i;
        while (j > 0 && siteRecordLessThan(cur, sorted.items[j - 1])) : (j -= 1) {
            sorted.items[j] = sorted.items[j - 1];
        }
        sorted.items[j] = cur;
    }
    if (sorted.items.len > 1) {
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < sorted.items.len) : (read_idx += 1) {
            const prev = sorted.items[write_idx - 1];
            const cur = sorted.items[read_idx];
            if (prev.function != cur.function || prev.site != cur.site) {
                sorted.items[write_idx] = cur;
                write_idx += 1;
            }
        }
        sorted.shrinkRetainingCapacity(write_idx);
    }
    return move sorted;
}

pub fn encodeVlq(out: *std.array_list.Managed(u8), delta: i64)! {
    const is_neg = delta < 0;
    const abs_val: u64 = if (is_neg) @as(u64, @intCast(-delta)) else @as(u64, @intCast(delta));
    let vlq: u64 = (abs_val << 1) | @as(u64, if (is_neg) 1 else 0);
    while (true) {
        let digit: usize = @as(usize, @intCast(vlq & 0x1f));
        vlq >>= 5;
        if (vlq > 0) digit |= 0x20;
        out.append(BASE64_CHARS[digit])?;
        if (vlq == 0) break;
    }
}

pub fn pushDelta(out: *std.array_list.Managed(u8), previous: *i32, value: u32)! {
    const max_i32: u32 = @as(u32, @intCast(std.math.maxInt(i32)));
    const clamped: i32 = if (value > max_i32) std.math.maxInt(i32) else @as(i32, @intCast(value));
    const delta: i64 = @as(i64, clamped) - @as(i64, previous.*);
    encodeVlq(out, delta)?;
    previous.* = clamped;
}

pub fn writeMappings(sites: []const Site, out: *std.array_list.Managed(u8))! {
    let last_source: i32 = 0;
    let last_name: i32 = 0;
    let last_line: i32 = 0;
    let last_column: i32 = 0;
    let line: u32 = 0;
    let generated_column: i32 = 0;
    let is_line_empty = true;
    for (site of sites) {
        if (site.function > line) {
            const diff = @as(usize, site.function - line);
            out.appendNTimes(';', diff)?;
            line = site.function;
            generated_column = 0;
            is_line_empty = true;
        }
        if (!is_line_empty) {
            out.append(',')?;
        }
        is_line_empty = false;

        pushDelta(out, *generated_column, site.site)?;
        if (orig := site.original) {
            pushDelta(out, *last_source, orig.source)?;
            pushDelta(out, *last_line, orig.line)?;
            pushDelta(out, *last_column, orig.column)?;
            if (name_id := orig.name) {
                pushDelta(out, *last_name, name_id)?;
            }
        }
    }
}

fn functionStartLessThan(lhs: FunctionStart, rhs: FunctionStart): bool {
    if (lhs.line != rhs.line) return lhs.line < rhs.line;
    if (lhs.column != rhs.column) return lhs.column < rhs.column;
    let lname: u32 = 0;
    if (n := lhs.name) { lname = n + 1; }
    let rname: u32 = 0;
    if (n := rhs.name) { rname = n + 1; }
    return lname > rname;
}

fn optU32Eql(lhs: u32?, rhs: u32?): bool {
    if (a := lhs) {
        if (b := rhs) return a == b;
        return false;
    }
    return rhs == null;
}

pub fn keepNameChanges(starts: *std.array_list.Managed(FunctionStart)) {
    let i: usize = 1;
    while (i < starts.items.len) : (i += 1) {
        const cur = starts.items[i];
        let j: usize = i;
        while (j > 0 && functionStartLessThan(cur, starts.items[j - 1])) : (j -= 1) {
            starts.items[j] = starts.items[j - 1];
        }
        starts.items[j] = cur;
    }
    if (starts.items.len > 1) {
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < starts.items.len) : (read_idx += 1) {
            const prev = starts.items[write_idx - 1];
            const cur = starts.items[read_idx];
            if (prev.line != cur.line || prev.column != cur.column) {
                starts.items[write_idx] = cur;
                write_idx += 1;
            }
        }
        starts.shrinkRetainingCapacity(write_idx);
    }
    if (starts.items.len > 1) {
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < starts.items.len) : (read_idx += 1) {
            const prev = starts.items[write_idx - 1];
            const cur = starts.items[read_idx];
            if (!optU32Eql(prev.name, cur.name)) {
                starts.items[write_idx] = cur;
                write_idx += 1;
            }
        }
        starts.shrinkRetainingCapacity(write_idx);
    }
}

pub fn writeFunctionMappings(
    starts: []const FunctionStart,
    frame_names: []const []const u8,
    local_names: *std.array_list.Managed([]const u8),
    out: *std.array_list.Managed(u8),
)! {
    let last_line: i32 = 0;
    let last_column: i32 = 0;
    let last_name: i32 = 0;
    let idx: usize = 0;
    while (idx < starts.len) : (idx += 1) {
        const start = starts[idx];
        if (idx > 0) {
            const max_i32: u32 = @as(u32, @intCast(std.math.maxInt(i32)));
            const is_same_line = start.line <= max_i32 && @as(i32, @intCast(start.line)) == last_line;
            out.append(if (is_same_line) ',' else ';')?;
            if (!is_same_line) last_column = 0;
        }
        let name_slice: []const u8 = UNNAMED_FUNCTION;
        if (nid := start.name) {
            name_slice = frame_names[@as(usize, nid)];
        }
        const name_idx = internName(local_names, name_slice)?;
        pushDelta(out, *last_column, start.column)?;
        pushDelta(out, *last_name, name_idx)?;
        pushDelta(out, *last_line, start.line)?;
    }
}
