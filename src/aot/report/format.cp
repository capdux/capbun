// Source: bun-v1.5.0 src/aot/report/format.rs | Eco: standalone

fn isPathSep(b: u8): bool {
    return b == '/' || b == '\\';
}

fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (isPathSep(path[0])) return true;
    if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && isPathSep(path[2])) {
        return true;
    }
    return false;
}

fn toPortableInPlace(path: []u8) {
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        if (path[i] == '\\') path[i] = '/';
    }
}

fn writeRelativePath(out: *std.array_list.Managed(u8), base: []const u8, target: []const u8)! {
    if (std.mem.eql(u8, base, target)) return;
    let b_pos: usize = 0;
    let t_pos: usize = 0;
    while (b_pos < base.len && isPathSep(base[b_pos])) : (b_pos += 1) {}
    while (t_pos < target.len && isPathSep(target[t_pos])) : (t_pos += 1) {}

    // Advance past common path segments
    while (b_pos < base.len && t_pos < target.len) {
        let b_end = b_pos;
        while (b_end < base.len && !isPathSep(base[b_end])) : (b_end += 1) {}
        let t_end = t_pos;
        while (t_end < target.len && !isPathSep(target[t_end])) : (t_end += 1) {}
        if (!std.mem.eql(u8, base[b_pos..b_end], target[t_pos..t_end])) break;
        b_pos = b_end;
        while (b_pos < base.len && isPathSep(base[b_pos])) : (b_pos += 1) {}
        t_pos = t_end;
        while (t_pos < target.len && isPathSep(target[t_pos])) : (t_pos += 1) {}
    }

    let up_count: usize = 0;
    let scan = b_pos;
    while (scan < base.len) {
        while (scan < base.len && isPathSep(base[scan])) : (scan += 1) {}
        if (scan >= base.len) break;
        up_count += 1;
        while (scan < base.len && !isPathSep(base[scan])) : (scan += 1) {}
    }

    let wrote_any = false;
    let u: usize = 0;
    while (u < up_count) : (u += 1) {
        if (wrote_any) out.append('/')?;
        out.appendSlice("..")?;
        wrote_any = true;
    }
    if (t_pos < target.len) {
        if (wrote_any) out.append('/')?;
        out.appendSlice(target[t_pos..target.len])?;
    }
}

pub struct PathPrinter {
    working_directory: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): PathPrinter! {
        let dir = std.array_list.Managed(u8).init(allocator);
        errdefer dir.deinit();
        let buf: [4096]u8 = undefined;
        const cwd_opt: ([]u8)? = std.posix.getcwd(&buf) catch null;
        if (cwd := cwd_opt) {
            dir.appendSlice(cwd)?;
        }
        return PathPrinter{ working_directory: move dir };
    }

    static fn inDirectory(allocator: std.mem.Allocator, working_directory: []const u8): PathPrinter! {
        let dir = std.array_list.Managed(u8).init(allocator);
        errdefer dir.deinit();
        dir.appendSlice(working_directory)?;
        return PathPrinter{ working_directory: move dir };
    }

    fn writePath(out: *std.array_list.Managed(u8), path: []const u8)! {
        const start = out.items.len;
        if (isAbsolutePath(_.working_directory.items) && isAbsolutePath(path)) {
            writeRelativePath(out, _.working_directory.items, path)?;
        }
        if (out.items.len == start) {
            out.appendSlice(path)?;
        }
    }

    fn posixPath(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)! {
        let shown = std.array_list.Managed(u8).init(allocator);
        errdefer shown.deinit();
        _.writePath(*shown, path)?;
        toPortableInPlace(shown.items);
        return move shown;
    }

    ~init() {
        _.working_directory.deinit();
    }
}

pub fn writeParts(out: *std.array_list.Managed(u8), parts: []const []const u8)! {
    for (part of parts) {
        out.appendSlice(part)?;
    }
}

pub fn writePrintable(out: *std.array_list.Managed(u8), text: []const u8)! {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == '\n') {
            out.appendSlice("\\n")?;
        } else if (b == '\r') {
            out.appendSlice("\\r")?;
        } else if (b == '\t') {
            out.appendSlice("\\t")?;
        } else if (b < 0x20 || b == 0x7f) {
            let buf: [8]u8 = undefined;
            const esc = std.fmt.bufPrint(&buf, "\\x{x:0>2}", .{b}) catch unreachable;
            out.appendSlice(esc)?;
        } else {
            out.append(b)?;
        }
    }
}

fn writeDecimal(out: *std.array_list.Managed(u8), value: u32)! {
    let buf: [16]u8 = undefined;
    const digits = std.fmt.bufPrint(&buf, "{d}", .{value}) catch unreachable;
    out.appendSlice(digits)?;
}

pub fn writeCount(out: *std.array_list.Managed(u8), count: u64)! {
    let buf: [24]u8 = undefined;
    const digits = std.fmt.bufPrint(&buf, "{d}", .{count}) catch unreachable;
    let index: usize = 0;
    while (index < digits.len) : (index += 1) {
        if (index > 0 && (digits.len - index) % 3 == 0) {
            out.append(',')?;
        }
        out.append(digits[index])?;
    }
}

pub fn writeCounted(out: *std.array_list.Managed(u8), count: u64, one: []const u8, many: []const u8)! {
    writeCount(out, count)?;
    out.append(' ')?;
    out.appendSlice(if (count == 1) one else many)?;
}

pub fn percentTenths(part: u64, whole: u64): u32 {
    if (whole == 0) return 1000;
    const tenths_128: u128 = @as(u128, part) * 1000 / @as(u128, whole);
    const clamped: u32 = if (tenths_128 > 1000) 1000 else @as(u32, @intCast(tenths_128));
    const floor_min: u32 = if (part > 0) 1 else 0;
    return if (clamped < floor_min) floor_min else clamped;
}

pub fn writePercent(out: *std.array_list.Managed(u8), tenths: u32)! {
    writeDecimal(out, tenths / 10)?;
    if (tenths % 10 != 0) {
        out.append('.')?;
        writeDecimal(out, tenths % 10)?;
    }
    out.append('%')?;
}

pub fn lowerCamelCase(allocator: std.mem.Allocator, member_name: []const u8): std.array_list.Managed(u8)! {
    let name = std.array_list.Managed(u8).init(allocator);
    errdefer name.deinit();
    name.appendSlice(member_name)?;
    if (name.items.len > 0) {
        name.items[0] = std.ascii.toLower(name.items[0]);
    }
    return move name;
}

pub fn testFormatHelpers(allocator: std.mem.Allocator)! {
    std.debug.assert(percentTenths(6, 8) == 750);
    std.debug.assert(percentTenths(1204, 1303) == 924);
    std.debug.assert(percentTenths(0, 0) == 1000);
    std.debug.assert(percentTenths(1, std.math.maxInt(u64)) == 1);
    std.debug.assert(percentTenths(9, 8) == 1000);

    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();
    writeCount(*out, 1_234_567)?;
    std.debug.assert(std.mem.eql(u8, out.items, "1,234,567"));

    out.clearRetainingCapacity();
    writePercent(*out, 924)?;
    std.debug.assert(std.mem.eql(u8, out.items, "92.4%"));

    let camel = lowerCamelCase(allocator, "CompileTime")?;
    defer camel.deinit();
    std.debug.assert(std.mem.eql(u8, camel.items, "compileTime"));

    let printer = PathPrinter.inDirectory(allocator, "/p/app")?;
    defer printer.~init();
    let rel = printer.posixPath(allocator, "/p/app/src/a.ts")?;
    defer rel.deinit();
    std.debug.assert(std.mem.eql(u8, rel.items, "src/a.ts"));
}
