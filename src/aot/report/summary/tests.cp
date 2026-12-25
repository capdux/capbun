// Source: bun-v1.5.0 src/aot/report/summary/tests.rs | Eco: decouple

pub const MAIN_PATH: []const u8 = "/p/main.ts";
pub const DEPENDENCY_PATH: []const u8 = "/p/node_modules/x/index.js";
pub const RUNTIME_PATH: []const u8 = "node:fs";
pub const ABSENT_WORD: u32 = 0xFFFF_FFFF;
pub const LINE_2_COLUMN_14: u32 = 27;
pub const TRIM_HEADING: []const u8 = "             trim  kept APIs your code doesn't call:\n";

pub enum ModuleOrigin: u8 {
    Program,
    Dependency,
    Runtime,
}

pub enum UnseenCodeCause: u8 {
    EvaluatesText,
    RunsUnseenCode,
    ImportsUncompiledCode,
    LoadsModuleByName,
    LoadsCodeByName,
    RunsMachineCode,
    FlowResultDisabled,
}

pub struct CostCounts {
    by_name: u32,
    tested_generic: u32,
    tested_slot_only: u32,
    free: u32,

    static fn fromWords(w: [4]u32): CostCounts {
        return CostCounts{
            by_name: w[0],
            tested_generic: w[1],
            tested_slot_only: w[2],
            free: w[3],
        };
    }

    fn total(): u32 {
        return _.by_name + _.tested_generic + _.tested_slot_only + _.free;
    }

    fn tested(): u32 {
        return _.tested_generic + _.tested_slot_only;
    }
}

pub struct LevelCounts {
    unknown: u32,
    guarded: u32,
    proven: u32,

    static fn fromWords(w: [3]u32): LevelCounts {
        return LevelCounts{
            unknown: w[0],
            guarded: w[1],
            proven: w[2],
        };
    }

    fn total(): u32 {
        return _.unknown + _.guarded + _.proven;
    }
}

pub struct AccessCountRecord {
    origin: ModuleOrigin,
    accesses: [3]u32,
    calls: [3]u32,
    access_costs: [4]u32,
}

pub struct OriginCounts {
    program: u32,
    dependencies: u32,
}

pub fn originOfFile(path: []const u8): ModuleOrigin {
    if (std.mem.eql(u8, path, DEPENDENCY_PATH)) return .Dependency;
    if (std.mem.eql(u8, path, RUNTIME_PATH)) return .Runtime;
    return .Program;
}

pub fn costsOf(accesses: [3]u32): [4]u32 {
    const res: [4]u32 = [ accesses[0], accesses[1], 0, accesses[2] ];
    return res;
}

fn writeCommaNumber(out: *std.array_list.Managed(u8), val: u32)! {
    let buf: [32]u8 = undefined;
    const digits = std.fmt.bufPrint(buf[0..], "{d}", .{ val })?;
    let i: usize = 0;
    while (i < digits.len) : (i += 1) {
        if (i > 0 && (digits.len - i) % 3 == 0) {
            out.append(',')?;
        }
        out.append(digits[i])?;
    }
}

pub fn writeSpeedLine(
    out: *std.array_list.Managed(u8),
    label: []const u8,
    costs: CostCounts,
    without_fix: u32,
)! {
    const raw_total = costs.total();
    if (raw_total <= without_fix) return;
    const total = raw_total - without_fix;
    const free = costs.free;
    const tenths: u64 = (@as(u64, free) * 1000 + @as(u64, total) / 2) / @as(u64, total);
    const whole: u64 = tenths / 10;
    const frac: u64 = tenths % 10;
    const w = out.writer();
    if (frac == 0) {
        w.print("{d}% of property accesses in {s} run at full speed (", .{ whole, label })?;
    } else {
        w.print("{d}.{d}% of property accesses in {s} run at full speed (", .{ whole, frac, label })?;
    }
    writeCommaNumber(out, free)?;
    out.appendSlice(" of ")?;
    writeCommaNumber(out, total)?;
    out.appendSlice("), not counting those that need no fix.\n")?;
}

pub fn writeSpeedLines(
    out: *std.array_list.Managed(u8),
    records: []const AccessCountRecord,
    without_fix: OriginCounts,
)! {
    let dep = CostCounts{ by_name: 0, tested_generic: 0, tested_slot_only: 0, free: 0 };
    let prog = CostCounts{ by_name: 0, tested_generic: 0, tested_slot_only: 0, free: 0 };
    for (rec of records) {
        if (rec.origin == .Dependency) {
            dep.by_name += rec.access_costs[0];
            dep.tested_generic += rec.access_costs[1];
            dep.tested_slot_only += rec.access_costs[2];
            dep.free += rec.access_costs[3];
        } else if (rec.origin == .Program) {
            prog.by_name += rec.access_costs[0];
            prog.tested_generic += rec.access_costs[1];
            prog.tested_slot_only += rec.access_costs[2];
            prog.free += rec.access_costs[3];
        }
    }
    if (dep.total() > 0) {
        writeSpeedLine(out, "packages", dep, without_fix.dependencies)?;
    }
    if (prog.total() > 0) {
        writeSpeedLine(out, "your code", prog, without_fix.program)?;
    }
}

pub fn writeLevelCountsJson(
    out: *std.array_list.Managed(u8),
    field_name: []const u8,
    counts: LevelCounts,
)! {
    const w = out.writer();
    w.print("{{\"{s}\":{{\"unknown\":{d},\"guarded\":{d},\"proven\":{d}}}}}", .{
        field_name,
        counts.unknown,
        counts.guarded,
        counts.proven,
    })?;
}

pub fn writeAccessCountsJson(
    out: *std.array_list.Managed(u8),
    field_name: []const u8,
    levels: LevelCounts,
    costs: CostCounts,
    need_no_fix: u32,
)! {
    const w = out.writer();
    w.print(
        "{{\"{s}\":{{\"byName\":{d},\"tested\":{d},\"free\":{d},\"testedSlotOnly\":{d},\"provenWithoutAnyTest\":{d},\"needNoFix\":{d}}}}}",
        .{
            field_name,
            costs.by_name,
            costs.tested(),
            costs.free,
            costs.tested_slot_only,
            levels.proven,
            need_no_fix,
        },
    )?;
}

pub fn causeMessage(cause: UnseenCodeCause): []const u8 {
    switch (cause) {
        .EvaluatesText => return "the program calls eval() or new Function()",
        .RunsUnseenCode => return "the program runs unseen code",
        .ImportsUncompiledCode => return "the program imports uncompiled code",
        .LoadsModuleByName, .LoadsCodeByName => return "the program calls import() or require() with a dynamic path",
        .RunsMachineCode => return "the program loads a native addon or a shared library",
        .FlowResultDisabled => return "a developer option turned the analysis off",
    }
}

pub fn formatDeveloperOptions(
    out: *std.array_list.Managed(u8),
    hardening_names: []const []const u8,
    hardening_words: []const []const u8,
    option_words: []const []const u8,
    is_summary: bool,
)! {
    if (hardening_names.len > 0) {
        if (is_summary) {
            out.appendSlice("           harden  ")?;
        } else {
            out.appendSlice("Hardened with ")?;
        }
        let i: usize = 0;
        while (i < hardening_names.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(hardening_names[i])?;
        }
        out.append('\n')?;
    }
    let printed_dev_head = false;
    for (word of option_words) {
        let is_harden = false;
        for (hw of hardening_words) {
            if (std.mem.eql(u8, word, hw)) is_harden = true;
        }
        if (is_harden) continue;
        if (!printed_dev_head) {
            out.appendSlice("Built with developer options:")?;
            printed_dev_head = true;
        }
        out.appendSlice(" --aot-")?;
        out.appendSlice(word)?;
    }
    if (printed_dev_head) {
        out.append('\n')?;
    }
}

pub fn formatSlowRegexNote(out: *std.array_list.Managed(u8), count: usize, explain_text: bool)! {
    if (count == 0 || explain_text) return;
    const w = out.writer();
    if (count == 1) {
        w.print("             note  1 regular expression in b is compiled at run time (--explain lists them)\n", .{})?;
    } else {
        w.print("             note  {d} regular expressions in b are compiled at run time (--explain lists them)\n", .{ count })?;
    }
}

pub fn testSpeedLinesFormatting(allocator: std.mem.Allocator)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();

    const r1: [1]AccessCountRecord = [
        AccessCountRecord{ origin: .Program, accesses: [ 2, 0, 6 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 2, 0, 6 ]) },
    ];
    writeSpeedLines(&out, r1[0..], OriginCounts{ program: 0, dependencies: 0 })?;
    std.testing.expectEqualStrings(
        "75% of property accesses in your code run at full speed (6 of 8), not counting those that need no fix.\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const r2: [2]AccessCountRecord = [
        AccessCountRecord{ origin: .Program, accesses: [ 99, 0, 1204 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 99, 0, 1204 ]) },
        AccessCountRecord{ origin: .Dependency, accesses: [ 6564, 0, 210 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 6564, 0, 210 ]) },
    ];
    writeSpeedLines(&out, r2[0..], OriginCounts{ program: 0, dependencies: 0 })?;
    std.testing.expectEqualStrings(
        "3.1% of property accesses in packages run at full speed (210 of 6,774), not counting those that need no fix.\n" ++
        "92.4% of property accesses in your code run at full speed (1,204 of 1,303), not counting those that need no fix.\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const rt: [1]AccessCountRecord = [
        AccessCountRecord{ origin: .Runtime, accesses: [ 1, 2, 3 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 1, 2, 3 ]) },
    ];
    writeSpeedLines(&out, rt[0..], OriginCounts{ program: 0, dependencies: 0 })?;
    std.testing.expectEqualStrings("", out.items)?;

    out.clearRetainingCapacity();
    const r_free: [1]AccessCountRecord = [
        AccessCountRecord{ origin: .Program, accesses: [ 1, 6, 1 ], calls: [ 7, 9, 0 ], access_costs: [ 1, 1, 2, 4 ] },
    ];
    writeSpeedLines(&out, r_free[0..], OriginCounts{ program: 0, dependencies: 0 })?;
    std.testing.expectEqualStrings(
        "50% of property accesses in your code run at full speed (4 of 8), not counting those that need no fix.\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const r_nofix: [2]AccessCountRecord = [
        AccessCountRecord{ origin: .Program, accesses: [ 3, 0, 1 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 3, 0, 1 ]) },
        AccessCountRecord{ origin: .Dependency, accesses: [ 2, 0, 0 ], calls: [ 0, 0, 0 ], access_costs: costsOf([ 2, 0, 0 ]) },
    ];
    writeSpeedLines(&out, r_nofix[0..], OriginCounts{ program: 2, dependencies: 2 })?;
    std.testing.expectEqualStrings(
        "50% of property accesses in your code run at full speed (1 of 2), not counting those that need no fix.\n",
        out.items,
    )?;
}

pub fn testDeveloperOptionsHardeningAndNotes(allocator: std.mem.Allocator)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();

    const empty_s: [0][]const u8 = undefined;
    const dev_words: [2][]const u8 = [ "check=Validate", "cpu=apple-m1" ];
    formatDeveloperOptions(&out, empty_s[0..0], empty_s[0..0], dev_words[0..], true)?;
    std.testing.expectEqualStrings(
        "Built with developer options: --aot-check=Validate --aot-cpu=apple-m1\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const h_names: [2][]const u8 = [ "proof-checks", "bounds-checks" ];
    const h_words: [2][]const u8 = [ "testing=A", "testing=B" ];
    const mixed_words: [3][]const u8 = [ "testing=A", "check=Validate", "testing=B" ];
    formatDeveloperOptions(&out, h_names[0..], h_words[0..], mixed_words[0..], true)?;
    std.testing.expectEqualStrings(
        "           harden  proof-checks, bounds-checks\nBuilt with developer options: --aot-check=Validate\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    formatSlowRegexNote(&out, 2, false)?;
    std.testing.expectEqualStrings(
        "             note  2 regular expressions in b are compiled at run time (--explain lists them)\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    formatSlowRegexNote(&out, 2, true)?;
    std.testing.expectEqualStrings("", out.items)?;

    out.clearRetainingCapacity();
    formatSlowRegexNote(&out, 1, false)?;
    std.testing.expectEqualStrings(
        "             note  1 regular expression in b is compiled at run time (--explain lists them)\n",
        out.items,
    )?;
}

pub fn testJsonCountsAndTrimCauses(allocator: std.mem.Allocator)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();

    writeLevelCountsJson(&out, "accesses", LevelCounts.fromWords([ 1, 2, 3 ]))?;
    std.testing.expectEqualStrings(
        "{\"accesses\":{\"unknown\":1,\"guarded\":2,\"proven\":3}}",
        out.items,
    )?;

    out.clearRetainingCapacity();
    writeAccessCountsJson(
        &out,
        "accesses",
        LevelCounts.fromWords([ 1, 9, 5 ]),
        CostCounts.fromWords([ 1, 2, 4, 8 ]),
        3,
    )?;
    std.testing.expectEqualStrings(
        "{\"accesses\":{\"byName\":1,\"tested\":6,\"free\":8,\"testedSlotOnly\":4,\"provenWithoutAnyTest\":5,\"needNoFix\":3}}",
        out.items,
    )?;

    std.testing.expectEqualStrings("the program calls eval() or new Function()", causeMessage(.EvaluatesText))?;
    std.testing.expectEqualStrings("the program loads a native addon or a shared library", causeMessage(.RunsMachineCode))?;
    std.testing.expectEqualStrings("a developer option turned the analysis off", causeMessage(.FlowResultDisabled))?;
    std.testing.expectEqualStrings(
        "the program calls import() or require() with a dynamic path",
        causeMessage(.LoadsCodeByName),
    )?;
    std.testing.expectEqual(ModuleOrigin.Dependency, originOfFile(DEPENDENCY_PATH))?;
    std.testing.expectEqual(ModuleOrigin.Runtime, originOfFile(RUNTIME_PATH))?;
    std.testing.expectEqual(ModuleOrigin.Program, originOfFile(MAIN_PATH))?;
    std.testing.expect(TRIM_HEADING.len > 0)?;
}

pub struct TrimCauseEntry {
    cause: UnseenCodeCause,
    place: ([]const u8)?,
    is_internal_builtin: bool,
}

pub fn formatTrimCauses(
    out: *std.array_list.Managed(u8),
    removes_unused: bool,
    entries: []const TrimCauseEntry,
)! {
    if (!removes_unused || entries.len == 0) return;
    let has_any_place = false;
    for (entry of entries) {
        if (!entry.is_internal_builtin && entry.place != null) {
            has_any_place = true;
            break;
        }
    }
    out.appendSlice(TRIM_HEADING)?;
    let seen_causes: [7]bool = [ false, false, false, false, false, false, false ];
    for (entry of entries) {
        const msg = causeMessage(entry.cause);
        const tag_idx: usize = @intFromEnum(entry.cause);
        if (entry.is_internal_builtin) continue;
        if (has_any_place && entry.place == null && entry.cause != .FlowResultDisabled) continue;
        if (!seen_causes[tag_idx]) {
            seen_causes[tag_idx] = true;
            out.appendSlice("                   ")?;
            out.appendSlice(msg)?;
            out.append('\n')?;
        }
        if (place := entry.place) {
            out.appendSlice("                     ")?;
            out.appendSlice(place)?;
            out.append('\n')?;
        }
    }
}

pub fn testTrimCausesAndSummaryOrder(allocator: std.mem.Allocator)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();

    const no_place_entries: [3]TrimCauseEntry = [
        TrimCauseEntry{ cause: .EvaluatesText, place: null, is_internal_builtin: false },
        TrimCauseEntry{ cause: .EvaluatesText, place: null, is_internal_builtin: false },
        TrimCauseEntry{ cause: .RunsMachineCode, place: null, is_internal_builtin: false },
    ];
    formatTrimCauses(&out, false, no_place_entries[0..])?;
    std.testing.expectEqualStrings("", out.items)?;

    formatTrimCauses(&out, true, no_place_entries[0..])?;
    std.testing.expectEqualStrings(
        TRIM_HEADING ++
        "                   the program calls eval() or new Function()\n" ++
        "                   the program loads a native addon or a shared library\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const with_internal: [2]TrimCauseEntry = [
        TrimCauseEntry{ cause: .RunsUnseenCode, place: "src/a.ts:2:14", is_internal_builtin: true },
        TrimCauseEntry{ cause: .EvaluatesText, place: "src/a.ts:1:1", is_internal_builtin: false },
    ];
    formatTrimCauses(&out, true, with_internal[0..])?;
    std.testing.expectEqualStrings(
        TRIM_HEADING ++
        "                   the program calls eval() or new Function()\n" ++
        "                     src/a.ts:1:1\n",
        out.items,
    )?;

    out.clearRetainingCapacity();
    const flow_disabled: [1]TrimCauseEntry = [
        TrimCauseEntry{ cause: .FlowResultDisabled, place: null, is_internal_builtin: false },
    ];
    formatTrimCauses(&out, true, flow_disabled[0..])?;
    const empty_s: [0][]const u8 = undefined;
    const opts: [1][]const u8 = [ "check=Validate" ];
    formatDeveloperOptions(&out, empty_s[0..0], empty_s[0..0], opts[0..], true)?;
    std.testing.expectEqualStrings(
        TRIM_HEADING ++
        "                   a developer option turned the analysis off\n" ++
        "Built with developer options: --aot-check=Validate\n",
        out.items,
    )?;
}
