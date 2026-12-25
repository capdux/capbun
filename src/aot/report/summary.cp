// Source: bun-v1.5.0 src/aot/report/summary.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";
import build_rows from "./build_rows.cp";
import fmt_mod from "./format.cp";
import model from "./model.cp";
import positions from "./positions.cp";

pub const ExplainSet = aot_opts.ExplainSet;
pub const OriginCounts = model.OriginCounts;
pub const SourcePosition = positions.SourcePosition;

pub const MAX_LISTED_PLACES: usize = 3;

pub struct CostCounts {
    free_count: u64 = 0,
    not_free_count: u64 = 0,
    tested_slot_only: u64 = 0,

    fn free(): u64 { return _.free_count; }
    fn notFree(): u64 { return _.not_free_count; }
}

pub struct SiteTotalsSummary {
    access_costs: CostCounts,
    typed_accesses: u64,
}

pub struct ProgramTotalsSummary {
    program: SiteTotalsSummary,
    dependencies: SiteTotalsSummary,
}

pub struct SummaryOptions {
    explain: ExplainSet,
    trim_removes_unused: bool,
    hardening_names: []const []const u8,
    hardening_words: []const []const u8,
    option_words: []const []const u8,
}

pub struct TrimCause {
    sentence: []const u8,
    places: std.array_list.Managed(SourcePosition),
    is_about_build: bool,

    ~init() {
        for (*p of _.places.items) p.~init();
        _.places.deinit();
    }
}

pub fn writeSpeedLine(
    out: *std.array_list.Managed(u8),
    whose: []const u8,
    accesses: CostCounts,
    without_fix: u64,
)! {
    const fast = accesses.free();
    const rem = accesses.notFree() -| without_fix;
    const counted = fast + rem;
    if (counted == 0) return;
    fmt_mod.writePercent(out, fmt_mod.percentTenths(fast, counted))?;
    const parts: [2][]const u8 = [" of property accesses in ", whose];
    fmt_mod.writeParts(out, parts[0..2])?;
    out.appendSlice(" run at full speed (")?;
    fmt_mod.writeCount(out, fast)?;
    out.appendSlice(" of ")?;
    fmt_mod.writeCount(out, counted)?;
    out.appendSlice("), not counting those that need no fix.\n")?;
}

fn containsSlice(haystack: []const []const u8, needle: []const u8): bool {
    for (item of haystack) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

/// `--aot-harden` is a public flag, so the words that it stands for are not listed.
pub fn writeDeveloperWords(options: SummaryOptions, out: *std.array_list.Managed(u8))! {
    let any_word = false;
    for (word of options.option_words) {
        if (!containsSlice(options.hardening_words, word)) {
            any_word = true;
            break;
        }
    }
    if (!any_word) return;
    out.appendSlice("Built with developer options:")?;
    for (word of options.option_words) {
        if (!containsSlice(options.hardening_words, word)) {
            const parts: [2][]const u8 = [" --aot-", word];
            fmt_mod.writeParts(out, parts[0..2])?;
        }
    }
    out.append('\n')?;
}

fn joinWithCommaSpace(allocator: std.mem.Allocator, names: []const []const u8): std.array_list.Managed(u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (i > 0) buf.appendSlice(", ")?;
        buf.appendSlice(names[i])?;
    }
    return move buf;
}

/// For the logs of `Bun.build()`.
pub fn writeDeveloperOptions(
    allocator: std.mem.Allocator,
    options: SummaryOptions,
    out: *std.array_list.Managed(u8),
)! {
    if (options.hardening_names.len > 0) {
        let joined = joinWithCommaSpace(allocator, options.hardening_names)?;
        defer joined.deinit();
        const parts: [3][]const u8 = ["Hardened with ", joined.items, "\n"];
        fmt_mod.writeParts(out, parts[0..3])?;
    }
    writeDeveloperWords(options, out)?;
}

pub fn writeSpeedLines(
    totals: ProgramTotalsSummary,
    without_fix: OriginCounts,
    out: *std.array_list.Managed(u8),
)! {
    writeSpeedLine(out, "packages", totals.dependencies.access_costs, without_fix.dependencies)?;
    writeSpeedLine(out, "your code", totals.program.access_costs, without_fix.program)?;
}

pub fn writeSlowCodeInPackages(
    allocator: std.mem.Allocator,
    explain: ExplainSet,
    raw_packages: []const []const u8,
    has_colors: bool,
    out: *std.array_list.Managed(u8),
)! {
    if (explain.contains(ExplainSet.fromBits(ExplainSet.TEXT))) return;
    if (raw_packages.len == 0) return;

    let sorted = std.array_list.Managed([]const u8).init(allocator);
    defer sorted.deinit();
    sorted.appendSlice(raw_packages)?;
    let i: usize = 1;
    while (i < sorted.items.len) : (i += 1) {
        const key = sorted.items[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, key, sorted.items[j - 1]) == .lt) : (j -= 1) {
            sorted.items[j] = sorted.items[j - 1];
        }
        sorted.items[j] = key;
    }

    let lines = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*ln of lines.items) ln.deinit();
        lines.deinit();
    }
    let idx: usize = 0;
    while (idx < sorted.items.len) {
        const pkg = sorted.items[idx];
        let count: u64 = 0;
        while (idx < sorted.items.len && std.mem.eql(u8, sorted.items[idx], pkg)) : (idx += 1) {
            count += 1;
        }
        let line = std.array_list.Managed(u8).init(allocator);
        errdefer line.deinit();
        fmt_mod.writeCounted(*line, count, "regular expression", "regular expressions")?;
        const verb: []const u8 = if (count == 1) " is" else " are";
        const parts: [3][]const u8 = [" in ", pkg, verb];
        fmt_mod.writeParts(*line, parts[0..3])?;
        line.appendSlice(" compiled at run time")?;
        lines.append(move line)?;
    }
    if (lines.items.len > 0) {
        lines.items[lines.items.len - 1].appendSlice(" (--explain lists them)")?;
    }
    let slices = std.array_list.Managed([]const u8).init(allocator);
    defer slices.deinit();
    for (ln of lines.items) slices.append(ln.items)?;
    build_rows.writeNoteRow("note", slices.items, has_colors, out)?;
}

pub fn writeTrimCauses(
    allocator: std.mem.Allocator,
    removes_unused: bool,
    causes: []const TrimCause,
    has_colors: bool,
    out: *std.array_list.Managed(u8),
)! {
    if (!removes_unused || causes.len == 0) return;
    let lines = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    defer {
        for (*ln of lines.items) ln.deinit();
        lines.deinit();
    }
    let hdr = std.array_list.Managed(u8).init(allocator);
    errdefer hdr.deinit();
    hdr.appendSlice("kept APIs your code doesn't call:")?;
    lines.append(move hdr)?;
    for (cause of causes) {
        let sline = std.array_list.Managed(u8).init(allocator);
        errdefer sline.deinit();
        sline.appendSlice(cause.sentence)?;
        lines.append(move sline)?;
        const shown_len: usize = if (cause.places.items.len < MAX_LISTED_PLACES) cause.places.items.len else MAX_LISTED_PLACES;
        let k: usize = 0;
        while (k < shown_len) : (k += 1) {
            let pline = std.array_list.Managed(u8).init(allocator);
            errdefer pline.deinit();
            pline.appendSlice("  ")?;
            positions.writeShownPosition(allocator, *pline, cause.places.items[k])?;
            lines.append(move pline)?;
        }
        if (cause.places.items.len > MAX_LISTED_PLACES) {
            let mline = std.array_list.Managed(u8).init(allocator);
            errdefer mline.deinit();
            mline.appendSlice("  and ")?;
            fmt_mod.writeCount(*mline, @as(u64, @intCast(cause.places.items.len - MAX_LISTED_PLACES)))?;
            mline.appendSlice(" more")?;
            lines.append(move mline)?;
        }
    }
    let slices = std.array_list.Managed([]const u8).init(allocator);
    defer slices.deinit();
    for (ln of lines.items) slices.append(ln.items)?;
    build_rows.writeNoteRow("trim", slices.items, has_colors, out)?;
}

pub fn writeSummary(
    allocator: std.mem.Allocator,
    options: SummaryOptions,
    slow_packages: []const []const u8,
    trim_causes: []const TrimCause,
    has_colors: bool,
    out: *std.array_list.Managed(u8),
)! {
    writeSlowCodeInPackages(allocator, options.explain, slow_packages, has_colors, out)?;
    writeTrimCauses(allocator, options.trim_removes_unused, trim_causes, has_colors, out)?;
    if (options.hardening_names.len > 0) {
        let joined = joinWithCommaSpace(allocator, options.hardening_names)?;
        defer joined.deinit();
        const row: [1][]const u8 = [joined.items];
        build_rows.writeNoteRow("harden", row[0..1], has_colors, out)?;
    }
    writeDeveloperWords(options, out)?;
}
