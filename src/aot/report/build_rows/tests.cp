// Source: bun-v1.5.0 src/aot/report/build_rows/tests.rs | Eco: decouple

const BUILD_ID: []const u8 = "0123456789abcdef0123456789abcdef";

pub struct ExecutableSize {
    bytes: u64,
    trimmed_bytes: u64?,
}

pub struct BuildRows {
    bundle_ms: u64,
    check_ms: u64,
    compile_ms: u64,
    module_count: u64,
    line_count: u64,
    untyped_file_count: u64,
    outfile: []const u8,
    executable: ExecutableSize?,
    build_id: ([]const u8)?,
}

fn helloWorld(): BuildRows {
    return BuildRows{
        bundle_ms: 120,
        check_ms: 522,
        compile_ms: 118,
        module_count: 1,
        line_count: 1,
        untyped_file_count: 0,
        outfile: "a",
        executable: ExecutableSize{ bytes: 126_400_000, trimmed_bytes: null },
        build_id: null,
    };
}

fn largeProgram(): BuildRows {
    let rows = helloWorld();
    rows.bundle_ms = 1_500;
    rows.check_ms = 2_250;
    rows.compile_ms = 12_250;
    rows.module_count = 1_200;
    rows.line_count = 250_000;
    rows.outfile = "app";
    rows.executable = ExecutableSize{ bytes: 200_500_000, trimmed_bytes: null };
    return rows;
}

fn formatTimeBuf(buf: []u8, micros: u64): ([]const u8)! {
    if (micros < 1_000_000) {
        return std.fmt.bufPrint(buf, "[{d}ms]", .{ micros / 1_000 }) catch error.FormatError;
    }
    const centis = (micros + 5_000) / 10_000;
    return std.fmt.bufPrint(buf, "[{d}.{d:0>2}s]", .{ centis / 100, centis % 100 }) catch error.FormatError;
}

fn formatRateBuf(buf: []u8, line_count: u64, ms: u64): (([]const u8)?)! {
    if (line_count < 1_000 || ms == 0) return null;
    const per_sec: f64 = (@as(f64, @floatFromInt(line_count)) * 1000.0) / @as(f64, @floatFromInt(ms));
    if (per_sec < 1_000.0) {
        const rounded = @as(u64, @intFromFloat(@round(per_sec)));
        return std.fmt.bufPrint(buf, "{d} lines/s", .{ rounded }) catch return error.FormatError;
    }
    if (per_sec < 999_950.0) {
        const tenths = @as(u64, @intFromFloat(@round(per_sec / 100.0)));
        return std.fmt.bufPrint(buf, "{d}.{d}k lines/s", .{ tenths / 10, tenths % 10 }) catch return error.FormatError;
    }
    const tenths_m = @as(u64, @intFromFloat(@round(per_sec / 100_000.0)));
    return std.fmt.bufPrint(buf, "{d}.{d}M lines/s", .{ tenths_m / 10, tenths_m % 10 }) catch return error.FormatError;
}

fn appendCommas(out: *std.array_list.Managed(u8), value: u64)! {
    let buf: [32]u8 = undefined;
    const digits = std.fmt.bufPrint(buf[0..], "{d}", .{ value }) catch return error.FormatError;
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (i > 0 && (digits.len - i) % 3 == 0) out.append(',')?;
        out.append(digits[i])?;
    }
}

fn formatMbBuf(buf: []u8, bytes: u64): ([]const u8)! {
    const tenths = (bytes + 50_000) / 100_000;
    return std.fmt.bufPrint(buf, "{d}.{d} MB", .{ tenths / 10, tenths % 10 }) catch error.FormatError;
}

fn writePlainRows(out: *std.array_list.Managed(u8), rows: BuildRows)! {
    let b0: [32]u8 = undefined;
    let b1: [32]u8 = undefined;
    let b2: [32]u8 = undefined;
    const t0 = formatTimeBuf(b0[0..], rows.bundle_ms * 1_000)?;
    const t1 = formatTimeBuf(b1[0..], rows.check_ms * 1_000)?;
    const t2 = formatTimeBuf(b2[0..], rows.compile_ms * 1_000)?;
    let col: usize = 9;
    if (t0.len + 1 > col) col = t0.len + 1;
    if (t1.len + 1 > col) col = t1.len + 1;
    if (t2.len + 1 > col) col = t2.len + 1;

    out.appendNTimes(' ', col - t0.len)?;
    out.appendSlice(t0)?;
    out.appendSlice("  bundle  ")?;
    appendCommas(out, rows.module_count)?;
    out.appendSlice(if (rows.module_count == 1) " module\n" else " modules\n")?;

    out.appendNTimes(' ', col - t1.len)?;
    out.appendSlice(t1)?;
    out.appendSlice("   check  ")?;
    appendCommas(out, rows.line_count)?;
    out.appendSlice(if (rows.line_count == 1) " line" else " lines")?;
    if (rows.untyped_file_count > 0) {
        out.appendSlice("  ")?;
        appendCommas(out, rows.untyped_file_count)?;
        out.appendSlice(if (rows.untyped_file_count == 1) " file compiled without types" else " files compiled without types")?;
    }
    out.append('\n')?;

    out.appendNTimes(' ', col - t2.len)?;
    out.appendSlice(t2)?;
    out.appendSlice(" compile  ")?;
    out.appendSlice(rows.outfile)?;
    if (exe := rows.executable) {
        let mb_buf: [32]u8 = undefined;
        const mb = formatMbBuf(mb_buf[0..], exe.bytes)?;
        out.appendSlice("  ")?;
        out.appendSlice(mb)?;
        if (trimmed := exe.trimmed_bytes) {
            let tmb_buf: [32]u8 = undefined;
            const tmb = formatMbBuf(tmb_buf[0..], trimmed)?;
            out.appendSlice("  (")?;
            out.appendSlice(tmb)?;
            out.appendSlice(" trimmed)")?;
        }
        const total_ms = rows.bundle_ms + rows.check_ms + rows.compile_ms;
        let rate_buf: [48]u8 = undefined;
        const rate_opt = formatRateBuf(rate_buf[0..], rows.line_count, total_ms)?;
        if (r := rate_opt) {
            out.appendSlice("  ")?;
            out.appendSlice(r)?;
        }
    }
    out.append('\n')?;

    if (bid := rows.build_id) {
        out.appendNTimes(' ', col)?;
        out.appendSlice("build id  ")?;
        out.appendSlice(bid)?;
        out.append('\n')?;
    }
}

pub fn testSmallBuildAndTrimmedSize(allocator: std.mem.Allocator)! {
    let p1 = std.array_list.Managed(u8).init(allocator);
    defer p1.deinit();
    writePlainRows(*p1, helloWorld())?;
    std.testing.expectEqualStrings(
        "  [120ms]  bundle  1 module\n  [522ms]   check  1 line\n  [118ms] compile  a  126.4 MB\n",
        p1.items,
    )?;

    let trimmed = helloWorld();
    trimmed.bundle_ms = 130;
    trimmed.check_ms = 674;
    trimmed.compile_ms = 166;
    trimmed.executable = ExecutableSize{ bytes: 24_500_000, trimmed_bytes: 101_900_000 };
    let p2 = std.array_list.Managed(u8).init(allocator);
    defer p2.deinit();
    writePlainRows(*p2, trimmed)?;
    std.testing.expectEqualStrings(
        "  [130ms]  bundle  1 module\n  [674ms]   check  1 line\n  [166ms] compile  a  24.5 MB  (101.9 MB trimmed)\n",
        p2.items,
    )?;
}

pub fn testLargeBuildAndAlignment(allocator: std.mem.Allocator)! {
    let p1 = std.array_list.Managed(u8).init(allocator);
    defer p1.deinit();
    writePlainRows(*p1, largeProgram())?;
    std.testing.expectEqualStrings(
        "  [1.50s]  bundle  1,200 modules\n  [2.25s]   check  250,000 lines\n [12.25s] compile  app  200.5 MB  15.6k lines/s\n",
        p1.items,
    )?;

    let aligned = helloWorld();
    aligned.bundle_ms = 5;
    aligned.check_ms = 642;
    aligned.compile_ms = 1_500;
    aligned.build_id = BUILD_ID;
    let p2 = std.array_list.Managed(u8).init(allocator);
    defer p2.deinit();
    writePlainRows(*p2, aligned)?;
    std.testing.expect(std.mem.indexOf(u8, p2.items, "    [5ms]  bundle  1 module\n") != null)?;
    std.testing.expect(std.mem.indexOf(u8, p2.items, "build id  0123456789abcdef0123456789abcdef\n") != null)?;
}

pub fn testTimesSwitchToSeconds()! {
    const cases: [6]u64 = [ 0, 999_999, 1_000_000, 1_004_000, 1_005_000, 59_999_000 ];
    const expected: [6][]const u8 = [ "[0ms]", "[999ms]", "[1.00s]", "[1.00s]", "[1.01s]", "[60.00s]" ];
    let buf: [32]u8 = undefined;
    let i: usize = 0;
    while (i < cases.len) : (i += 1) {
        const s = formatTimeBuf(buf[0..], cases[i])?;
        std.testing.expectEqualStrings(expected[i], s)?;
    }
}

pub fn testUntypedFilesNoExecutableAndRates(allocator: std.mem.Allocator)! {
    let rows = largeProgram();
    rows.untyped_file_count = 1_500;
    let text = std.array_list.Managed(u8).init(allocator);
    defer text.deinit();
    writePlainRows(*text, rows)?;
    std.testing.expect(std.mem.indexOf(u8, text.items, "1,500 files compiled without types") != null)?;

    let no_exe = helloWorld();
    no_exe.executable = null;
    let p = std.array_list.Managed(u8).init(allocator);
    defer p.deinit();
    writePlainRows(*p, no_exe)?;
    std.testing.expect(std.mem.endsWith(u8, p.items, "  [118ms] compile  a\n"))?;

    let rb: [48]u8 = undefined;
    std.testing.expect((formatRateBuf(rb[0..], 999, 1)?) == null)?;
    std.testing.expect((formatRateBuf(rb[0..], 1_000, 0)?) == null)?;
    if (r1 := formatRateBuf(rb[0..], 1_000, 2_000)?) {
        std.testing.expectEqualStrings("500 lines/s", r1)?;
    } else return error.ExpectedRate;
    if (r2 := formatRateBuf(rb[0..], 12_949, 1_000)?) {
        std.testing.expectEqualStrings("12.9k lines/s", r2)?;
    } else return error.ExpectedRate;
    if (r3 := formatRateBuf(rb[0..], 12_950, 1_000)?) {
        std.testing.expectEqualStrings("13.0k lines/s", r3)?;
    } else return error.ExpectedRate;
    if (r4 := formatRateBuf(rb[0..], 999_950, 1_000)?) {
        std.testing.expectEqualStrings("1.0M lines/s", r4)?;
    } else return error.ExpectedRate;
}
