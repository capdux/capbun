// Source: bun-v1.5.0 src/aot/report/positions.rs | Eco: decouple

import engine_records from "../engine/records.cp";
import diag_records from "../diagnostics/engine_records.cp";
import fmt_mod from "./format.cp";

pub const ModuleId = engine_records.ModuleId;
pub const Position = engine_records.Position;
pub const SourceLocation = engine_records.SourceLocation;
pub const positionOf = engine_records.positionOf;
pub const ModuleOrigin = diag_records.ModuleOrigin;
pub const PathPrinter = fmt_mod.PathPrinter;

pub enum PathStyle: u8 {
    Native,
    Posix,
}

pub struct SourcePosition {
    path: std.array_list.Managed(u8),
    line: u32,
    column: u32,

    static fn init(allocator: std.mem.Allocator, path_bytes: []const u8, line: u32, column: u32): SourcePosition! {
        let path = std.array_list.Managed(u8).init(allocator);
        errdefer path.deinit();
        path.appendSlice(path_bytes)?;
        return SourcePosition{ path: move path, line: line, column: column };
    }

    fn clone(allocator: std.mem.Allocator): SourcePosition! {
        return SourcePosition.init(allocator, _.path.items, _.line, _.column);
    }

    fn eql(other: SourcePosition): bool {
        return _.line == other.line && _.column == other.column && std.mem.eql(u8, _.path.items, other.path.items);
    }

    ~init() {
        _.path.deinit();
    }
}

pub struct CachedShownPath {
    module: ModuleId,
    path: std.array_list.Managed(u8),

    ~init() {
        _.path.deinit();
    }
}

pub struct Positions {
    printer: PathPrinter,
    style: PathStyle,
    last_shown_path: CachedShownPath?,

    static fn init(allocator: std.mem.Allocator, style: PathStyle): Positions! {
        let printer = PathPrinter.init(allocator)?;
        return Positions{
            printer: move printer,
            style: style,
            last_shown_path: null,
        };
    }

    fn shownModulePath(*_, allocator: std.mem.Allocator, module: ModuleId, raw_path: []const u8): std.array_list.Managed(u8)! {
        if (cached := _.last_shown_path) {
            if (cached.module.eql(module)) {
                let copy = std.array_list.Managed(u8).init(allocator);
                errdefer copy.deinit();
                copy.appendSlice(cached.path.items)?;
                return move copy;
            }
        }
        let shown = std.array_list.Managed(u8).init(allocator);
        errdefer shown.deinit();
        if (_.style == .Posix) {
            let p = _.printer.posixPath(allocator, raw_path)?;
            shown.deinit();
            shown = move p;
        } else {
            _.printer.writePath(*shown, raw_path)?;
        }
        let cached_copy = std.array_list.Managed(u8).init(allocator);
        errdefer cached_copy.deinit();
        cached_copy.appendSlice(shown.items)?;
        if (_.last_shown_path != null) {
            _.last_shown_path.?.~init();
        }
        _.last_shown_path = CachedShownPath{ module: module, path: move cached_copy };
        return move shown;
    }

    ~init() {
        if (_.last_shown_path != null) {
            _.last_shown_path.?.~init();
        }
        _.printer.~init();
    }
}

pub fn isListedSite(
    location: SourceLocation,
    function_module: ModuleId?,
    module_origin_fn: *const fn (ModuleId) ModuleOrigin,
): bool {
    let mod_opt: ModuleId? = null;
    if (pos := positionOf(location)) {
        mod_opt = pos.module;
    } else {
        mod_opt = function_module;
    }
    if (m := mod_opt) {
        return module_origin_fn(m) != .Runtime;
    }
    return true;
}

pub struct OrderEntry {
    key: u128,
    position: Position,
    index: usize,
}

fn packPositionKey(pos: Position, index: u32): u128 {
    return (@as(u128, pos.module.raw) << 64) | (@as(u128, pos.offset) << 32) | @as(u128, index);
}

fn sortOrderEntries(entries: []OrderEntry) {
    let i: usize = 1;
    while (i < entries.len) : (i += 1) {
        const cur = entries[i];
        let j: usize = i;
        while (j > 0 && cur.key < entries[j - 1].key) : (j -= 1) {
            entries[j] = entries[j - 1];
        }
        entries[j] = cur;
    }
}

pub fn resolveAscending(
    comptime T: type,
    allocator: std.mem.Allocator,
    wanted: []const Position?,
    ctx: *!?,
    resolve_fn: *const fn (*!?, Position) T?,
): std.array_list.Managed(T?)! {
    let order = std.array_list.Managed(OrderEntry).init(allocator);
    defer order.deinit();
    let idx: usize = 0;
    while (idx < wanted.len) : (idx += 1) {
        if (pos := wanted[idx]) {
            order.append(OrderEntry{
                key: packPositionKey(pos, @as(u32, @intCast(idx))),
                position: pos,
                index: idx,
            })?;
        }
    }
    sortOrderEntries(order.items);

    let resolved = std.array_list.Managed(T?).init(allocator);
    errdefer resolved.deinit();
    resolved.appendNTimes(null, wanted.len)?;

    let has_prev = false;
    let prev_pos = Position{ module: ModuleId.new(0), offset: 0 };
    let prev_idx: usize = 0;
    for (entry of order.items) {
        if (has_prev && prev_pos.eql(entry.position)) {
            resolved.items[entry.index] = resolved.items[prev_idx];
        } else {
            resolved.items[entry.index] = resolve_fn(ctx, entry.position);
        }
        has_prev = true;
        prev_pos = entry.position;
        prev_idx = entry.index;
    }
    return move resolved;
}

pub fn textOfPosition(allocator: std.mem.Allocator, position: SourcePosition?): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (pos := position) {
        out.appendSlice(pos.path.items)?;
        let buf: [32]u8 = undefined;
        const numbers = std.fmt.bufPrint(&buf, ":{d}:{d}", .{ pos.line, pos.column }) catch unreachable;
        out.appendSlice(numbers)?;
    } else {
        out.appendSlice("(no location)")?;
    }
    return move out;
}

pub fn writeShownPosition(
    allocator: std.mem.Allocator,
    out: *std.array_list.Managed(u8),
    position: SourcePosition?,
)! {
    let text = textOfPosition(allocator, position)?;
    defer text.deinit();
    fmt_mod.writePrintable(out, text.items)?;
}

pub fn testShownPosition(allocator: std.mem.Allocator)! {
    let pos = SourcePosition.init(allocator, "src/a.ts", 1204, 37)?;
    defer pos.~init();
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    writeShownPosition(allocator, *out, pos)?;
    std.debug.assert(std.mem.eql(u8, out.items, "src/a.ts:1204:37"));

    let empty_out = std.array_list.Managed(u8).init(allocator);
    defer empty_out.deinit();
    writeShownPosition(allocator, *empty_out, null)?;
    std.debug.assert(std.mem.eql(u8, empty_out.items, "(no location)"));
}
