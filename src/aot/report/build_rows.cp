// Source: bun-v1.5.0 src/aot/report/build_rows.rs | Eco: decouple

pub const MIN_LINES_FOR_RATE: u64 = 1_000;
pub const MIN_TIME_WIDTH: usize = 8; // "[10.00s]".len
pub const LABEL_WIDTH: usize = 7;    // "compile".len
pub const LABEL_END: usize = 1 + MIN_TIME_WIDTH + 1 + LABEL_WIDTH;

pub struct ExecutableSize { bytes: u64, trimmed_bytes: u64? }

pub struct BuildRows {
    bundle_time_ns: u128,
    check_time_ns: u128,
    compile_time_ns: u128,
    module_count: u64,
    line_count: u64,
    untyped_file_count: u64,
    outfile: []const u8,
    executable: ExecutableSize?,
    build_id: ([]const u8)?,
}

fn formatTime(allocator: std.mem.Allocator, time_ns: u128): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    const ms: u128 = time_ns / 1_000_000;
    let buf: [48]u8 = undefined;
    const s = if (ms < 1_000)
        (std.fmt.bufPrint(&buf, "[{d}ms]", .{ms}) catch unreachable)
    else
        (std.fmt.bufPrint(&buf, "[{d}.{d:0>2}s]", .{ ((ms + 5) / 10) / 100, ((ms + 5) / 10) % 100 }) catch unreachable);
    out.appendSlice(s)?;
    return move out;
}

fn appendTenths(out: *std.array_list.Managed(u8), tenths: u64, unit: []const u8)! {
    let buf: [48]u8 = undefined;
    out.appendSlice(std.fmt.bufPrint(&buf, "{d}.{d}{s}", .{ tenths / 10, tenths % 10, unit }) catch unreachable)?;
}

fn appendMegabytes(out: *std.array_list.Managed(u8), bytes: u64)! {
    appendTenths(out, (bytes +| 50_000) / 100_000, " MB")?;
}

pub fn formatExecutableSize(allocator: std.mem.Allocator, size: ExecutableSize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    appendMegabytes(*out, size.bytes)?;
    if (trimmed := size.trimmed_bytes) {
        out.appendSlice("  (")?;
        appendMegabytes(*out, trimmed)?;
        out.appendSlice(" trimmed)")?;
    }
    return move out;
}

pub fn formatRate(allocator: std.mem.Allocator, line_count: u64, time_ns: u128): (std.array_list.Managed(u8))?! {
    if (line_count < MIN_LINES_FOR_RATE || time_ns == 0) return null;
    const ps128: u128 = @as(u128, line_count) * 1_000_000_000 / time_ns;
    const max_u64: u128 = @as(u128, std.math.maxInt(u64));
    const per_sec: u64 = if (ps128 > max_u64) std.math.maxInt(u64) else @as(u64, @intCast(ps128));
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (per_sec < 1_000) {
        let buf: [32]u8 = undefined;
        out.appendSlice(std.fmt.bufPrint(&buf, "{d}", .{per_sec}) catch unreachable)?;
    } else if (per_sec < 999_950) {
        appendTenths(*out, (per_sec + 50) / 100, "k")?;
    } else {
        appendTenths(*out, (per_sec +| 50_000) / 100_000, "M")?;
    }
    out.appendSlice(" lines/s")?;
    return move out;
}

pub fn appendPlural(out: *std.array_list.Managed(u8), count: u64, one: []const u8, many: []const u8)! {
    let buf: [32]u8 = undefined;
    out.appendSlice(std.fmt.bufPrint(&buf, "{d} {s}", .{ count, if (count == 1) one else many }) catch unreachable)?;
}

pub fn formatLineCount(allocator: std.mem.Allocator, line_count: u64): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    appendPlural(*out, line_count, "line", "lines")?;
    return move out;
}

pub fn formatUntypedFiles(allocator: std.mem.Allocator, untyped_file_count: u64): (std.array_list.Managed(u8))?! {
    if (untyped_file_count == 0) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    appendPlural(*out, untyped_file_count, "file", "files")?;
    out.appendSlice(" compiled without types")?;
    return move out;
}

fn writeStyled(out: *std.array_list.Managed(u8), has_colors: bool, prefix: []const u8, text: []const u8, suffix: []const u8)! {
    if (has_colors) { out.appendSlice(prefix)?; out.appendSlice(text)?; out.appendSlice(suffix)?; } else { out.appendSlice(text)?; }
}

fn writeDimmed(out: *std.array_list.Managed(u8), has_colors: bool, text: []const u8)! {
    out.appendSlice("  ")?;
    writeStyled(out, has_colors, "\x1b[2m", text, "\x1b[0m")?;
}

fn writeBeginRow(out: *std.array_list.Managed(u8), has_colors: bool, time_width: usize, time_str: []const u8, label: []const u8)! {
    if (time_width > time_str.len) out.appendNTimes(' ', time_width - time_str.len)?;
    const number = if (time_str.len >= 2) time_str[1..time_str.len - 1] else time_str;
    if (has_colors) {
        out.appendSlice("\x1b[0m\x1b[2m[\x1b[1m")?;
        out.appendSlice(number)?;
        out.appendSlice("\x1b[0m\x1b[2m]\x1b[0m ")?;
    } else {
        out.append('[')?; out.appendSlice(number)?; out.appendSlice("] ")?;
    }
    if (LABEL_WIDTH > label.len) out.appendNTimes(' ', LABEL_WIDTH - label.len)?;
    writeStyled(out, has_colors, "\x1b[32m", label, "\x1b[0m")?;
    out.appendSlice("  ")?;
}

pub fn writeBuildRows(allocator: std.mem.Allocator, rows: BuildRows, has_colors: bool, out: *std.array_list.Managed(u8))! {
    let bundle = formatTime(allocator, rows.bundle_time_ns)?;
    defer bundle.deinit();
    let check = formatTime(allocator, rows.check_time_ns)?;
    defer check.deinit();
    let compile = formatTime(allocator, rows.compile_time_ns)?;
    defer compile.deinit();

    let max_w: usize = MIN_TIME_WIDTH;
    if (bundle.items.len > max_w) max_w = bundle.items.len;
    if (check.items.len > max_w) max_w = check.items.len;
    if (compile.items.len > max_w) max_w = compile.items.len;
    const time_width = max_w + 1;

    writeBeginRow(out, has_colors, time_width, bundle.items, "bundle")?;
    appendPlural(out, rows.module_count, "module", "modules")?;
    out.append('\n')?;

    writeBeginRow(out, has_colors, time_width, check.items, "check")?;
    appendPlural(out, rows.line_count, "line", "lines")?;
    const untyped_opt = formatUntypedFiles(allocator, rows.untyped_file_count)?;
    if (untyped := untyped_opt) { let u = untyped; defer u.deinit(); writeDimmed(out, has_colors, u.items)?; }
    out.append('\n')?;

    writeBeginRow(out, has_colors, time_width, compile.items, "compile")?;
    writeStyled(out, has_colors, "\x1b[1m\x1b[34m", rows.outfile, "\x1b[0m")?;
    let detail_buf = std.array_list.Managed(u8).init(allocator);
    defer detail_buf.deinit();
    if (exe := rows.executable) { let sz = formatExecutableSize(allocator, exe)?; defer sz.deinit(); detail_buf.appendSlice(sz.items)?; }
    const rate_opt = formatRate(allocator, rows.line_count, rows.bundle_time_ns + rows.check_time_ns + rows.compile_time_ns)?;
    if (rate_val := rate_opt) {
        let r = rate_val;
        defer r.deinit();
        if (detail_buf.items.len > 0) detail_buf.appendSlice("  ")?;
        detail_buf.appendSlice(r.items)?;
    }
    if (detail_buf.items.len > 0) writeDimmed(out, has_colors, detail_buf.items)?;
    out.append('\n')?;

    if (build_id := rows.build_id) {
        const label = "build id";
        out.appendNTimes(' ', time_width + 1 + LABEL_WIDTH - label.len)?;
        writeStyled(out, has_colors, "\x1b[32m", label, "\x1b[0m")?;
        writeDimmed(out, has_colors, build_id)?;
        out.append('\n')?;
    }
}

pub fn writeNoteRow(label: []const u8, lines: []const []const u8, has_colors: bool, out: *std.array_list.Managed(u8))! {
    let idx: usize = 0;
    while (idx < lines.len) : (idx += 1) {
        if (idx == 0) {
            if (LABEL_END > label.len) out.appendNTimes(' ', LABEL_END - label.len)?;
            writeStyled(out, has_colors, "\x1b[32m", label, "\x1b[0m")?;
        } else { out.appendNTimes(' ', LABEL_END)?; }
        writeDimmed(out, has_colors, lines[idx])?;
        out.append('\n')?;
    }
}
