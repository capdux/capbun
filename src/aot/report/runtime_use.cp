// Source: bun-v1.5.0 src/aot/report/runtime_use.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";
import used_features from "../engine/used_features.cp";
import entry_mod from "./entry.cp";
import wording from "./wording.cp";

pub const ExplainSet = entry_mod.ExplainSet;
pub const ReportEntry = entry_mod.ReportEntry;
pub const Position = engine_records.Position;
pub const SourceLocation = engine_records.SourceLocation;
pub const Feature = used_features.Feature;
pub const FeatureSet = used_features.FeatureSet;
pub const FeatureUseKind = used_features.FeatureUseKind;
pub const LocaleUseKind = used_features.LocaleUseKind;
pub const EngineCause = used_features.EngineUnseenCodeCause;
pub const UnseenCodeCause = used_features.UnseenCodeCause;
pub const WitnessIndex = used_features.WitnessIndex;
pub const UsedFeature = used_features.UsedFeature;
pub const UnseenCode = used_features.UnseenCode;

pub const PREFIX: []const u8 = "trim: ";

pub const BUILTIN_USE_TESTED: u32 = 1 << 0;
pub const BUILTIN_USE_NAMED_AT_RUN_TIME: u32 = 1 << 1;
pub const BUILTIN_USE_ESCAPED: u32 = 1 << 2;

pub struct BuiltinUseFlags {
    bits: u32,

    fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    fn without(mask: u32): BuiltinUseFlags {
        return BuiltinUseFlags{ bits: _.bits & (~mask) };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }
}

pub struct WitnessRef {
    location: SourceLocation,
}

pub struct BuiltinUseRecord {
    builtin: u32,
    uses: BuiltinUseFlags,
}

pub struct FeatureUseReportRecord {
    feature: u32,
    builtin: u32,
    kind: FeatureUseKind,
    witness: WitnessRef,
}

pub struct UnseenCodeReportRecord {
    cause: EngineCause,
    builtin: u32,
    witness: WitnessRef,
}

pub struct LocaleUseReportRecord {
    kind: LocaleUseKind,
    builtin: u32,
    witness: WitnessRef,
}

pub enum BuiltinKind: u8 {
    Global,
    Namespace,
    NativeBinding,
    Prototype,
    Other,
}

pub struct BuiltinInfo {
    id: u32,
    name: []const u8,
    full_text: []const u8,
    root_id: u32,
    holder_id: u32?,
    holder_kind: BuiltinKind,
    holder_text: []const u8,
    kind: BuiltinKind,
    is_global_this: bool,
    holder_is_global_this: bool,
}

pub union(enum) RetainReason {
    Allowed: []const u8,
    Used: WitnessIndex?,
    RequiredByOption: usize,
    AlwaysEntered: void,
    ReachableByUnseenCode: usize,
    NeededBy: []const []const u8,
    NotRequested: void,
}

pub struct RetainedFeature {
    feature_text: []const u8,
    narrowest_trim_name: ([]const u8)?,
    reason: RetainReason,
}

pub struct UnusedFeature {
    feature: u32,
    feature_text: []const u8,
    narrowest_trim_name: ([]const u8)?,
    requested: bool,
}

pub struct RequirementLabel {
    label: []const u8,
}

pub struct ReachableFeature {
    feature: u32,
    record: FeatureUseReportRecord,
}

fn lineFrom(allocator: std.mem.Allocator, parts: []const []const u8): std.array_list.Managed(u8)! {
    let line = std.array_list.Managed(u8).init(allocator);
    errdefer line.deinit();
    line.appendSlice(PREFIX)?;
    for (p of parts) {
        line.appendSlice(p)?;
    }
    return move line;
}

fn entryAt(allocator: std.mem.Allocator, move text: std.array_list.Managed(u8), position: Position?): ReportEntry {
    return ReportEntry.fromOwned(allocator, ExplainSet.RUNTIME_USE, .Note, move text, position);
}

pub fn recordAt(comptime T: type, records: []const T, witness: WitnessIndex?): T? {
    if (w := witness) {
        const idx = @as(usize, w.index);
        if (idx < records.len) return records[idx];
    }
    return null;
}

pub fn writeWitness(
    line: *std.array_list.Managed(u8),
    builtin_text: ([]const u8)?,
    location: SourceLocation,
    shown_pos: ([]const u8)?,
): Position?! {
    if (bt := builtin_text) {
        line.appendSlice(" (")?;
        line.appendSlice(bt)?;
        line.append(')')?;
    }
    const pos = engine_records.positionOf(location);
    if (pos == null) return null;
    if (shown := shown_pos) {
        line.appendSlice(" at ")?;
        line.appendSlice(shown)?;
    }
    return pos;
}

pub fn builtinShownFor(records: []const UnseenCodeReportRecord, record: UnseenCodeReportRecord): u32 {
    const loads_by_name = record.cause == .LoadsModuleByName || record.cause == .LoadsCodeByName;
    const place = engine_records.positionOf(record.witness.location);
    if (!loads_by_name || engine_records.builtinOf(record.builtin) != null || place == null) {
        return record.builtin;
    }
    const target = place.?;
    for (other of records) {
        if (other.cause == .EvaluatesText) {
            if (op := engine_records.positionOf(other.witness.location)) {
                if (op.eql(target)) return other.builtin;
            }
        }
    }
    return record.builtin;
}

fn causesBringNames(cause: UnseenCodeCause): bool {
    return switch (cause) {
        .EvaluatesText, .LoadsModuleByName, .LoadsCodeByName => true,
        else => false,
    };
}

pub fn writeItem(line: *std.array_list.Managed(u8), info: BuiltinInfo): bool! {
    if (info.is_global_this) return false;
    line.appendSlice("uses ")?;
    if (info.holder_is_global_this) {
        line.appendSlice("global ")?;
        line.appendSlice(info.name)?;
    } else if (info.holder_id == null) {
        const word: []const u8 = switch (info.kind) {
            .Namespace => "module ",
            .NativeBinding => "native ",
            else => "builtin ",
        };
        line.appendSlice(word)?;
        line.appendSlice(info.full_text)?;
    } else if (info.holder_kind == .Prototype) {
        line.appendSlice("property ")?;
        line.appendSlice(info.name)?;
    } else {
        line.appendSlice(info.holder_text)?;
        line.append(' ')?;
        line.appendSlice(info.name)?;
    }
    return true;
}

struct BytesSortCtx {}

fn bytesLess(_ctx: BytesSortCtx, a: std.array_list.Managed(u8), b: std.array_list.Managed(u8)): bool {
    return std.mem.order(u8, a.items, b.items) == .lt;
}

pub fn sortAndDedupLines(items: *std.array_list.Managed(std.array_list.Managed(u8))) {
    std.sort.pdq(std.array_list.Managed(u8), items.items, BytesSortCtx{}, bytesLess);
    if (items.items.len <= 1) return;
    let w: usize = 0;
    let r: usize = 1;
    while (r < items.items.len) : (r += 1) {
        if (std.mem.eql(u8, items.items[w].items, items.items[r].items)) {
            items.items[r].deinit();
        } else {
            w += 1;
            if (w != r) {
                items.items[w] = items.items[r];
            }
        }
    }
    items.shrinkRetainingCapacity(w + 1);
}

pub fn writeFeatureName(line: *std.array_list.Managed(u8), feature_text: []const u8, narrowest_trim_name: ([]const u8)?)! {
    line.appendSlice(feature_text)?;
    if (trim_name := narrowest_trim_name) {
        line.appendSlice(" (")?;
        line.appendSlice(trim_name)?;
        line.append(')')?;
    }
}

pub fn writeReachable(
    line: *std.array_list.Managed(u8),
    narrowest_trim_name: ([]const u8)?,
    builtin_text: ([]const u8)?,
    record: FeatureUseReportRecord,
    shown_pos: ([]const u8)?,
): Position?! {
    line.appendSlice(": no code names it, but a name from run time could reach it")?;
    const pos = writeWitness(line, builtin_text, record.witness.location, shown_pos)?;
    if (name := narrowest_trim_name) {
        line.appendSlice(". To keep it, add \"")?;
        line.appendSlice(name)?;
        line.appendSlice("\" to compile.trim.allow")?;
    } else {
        line.appendSlice(". To keep it, use it by name somewhere in your code")?;
    }
    return pos;
}

pub fn writeReason(
    line: *std.array_list.Managed(u8),
    reason: RetainReason,
    requirements: []const RequirementLabel,
    causes: []const UnseenCode,
    used_builtin_text: ([]const u8)?,
    used_location: SourceLocation?,
    used_shown_pos: ([]const u8)?,
): Position?! {
    switch (reason) {
        .Allowed => |name| {
            line.appendSlice("listed in compile.trim.allow (")?;
            line.appendSlice(name)?;
            line.append(')')?;
        },
        .Used => {
            line.appendSlice("used")?;
            if (loc := used_location) {
                return writeWitness(line, used_builtin_text, loc, used_shown_pos);
            }
        },
        .RequiredByOption => |idx| {
            line.appendSlice("needed by ")?;
            if (idx < requirements.len) {
                line.appendSlice(requirements[idx].label)?;
            } else {
                line.appendSlice("an option")?;
            }
        },
        .AlwaysEntered => line.appendSlice("runs at startup")?,
        .ReachableByUnseenCode => |idx| {
            line.appendSlice("code loaded at run time could use it")?;
            if (idx < causes.len) {
                const code = wording.trimBlockerCode(causes[idx].cause);
                line.appendSlice(" (")?;
                line.appendSlice(code)?;
                line.append(')')?;
            }
        },
        .NeededBy => |dependents| {
            line.appendSlice("needed by ")?;
            let i: usize = 0;
            for (dep of dependents) {
                if (i > 0) line.appendSlice(" <- ")?;
                line.appendSlice(dep)?;
                i += 1;
            }
        },
        .NotRequested => line.appendSlice("not selected for removal")?,
    }
    return null;
}

pub fn formatLocaleOptionLine(allocator: std.mem.Allocator, tags: []const []const u8): ReportEntry! {
    let line = std.array_list.Managed(u8).init(allocator);
    errdefer line.deinit();
    line.appendSlice(PREFIX)?;
    line.appendSlice("locales: ")?;
    if (tags.len == 0) {
        line.appendSlice("none")?;
    } else {
        let i: usize = 0;
        for (t of tags) {
            if (i > 0) line.appendSlice(", ")?;
            line.appendSlice(t)?;
            i += 1;
        }
    }
    line.appendSlice(": listed in compile.trim.locales")?;
    return entryAt(allocator, move line, null);
}

pub fn formatUnknownLocaleLine(
    allocator: std.mem.Allocator,
    record: LocaleUseReportRecord?,
    builtin_text: ([]const u8)?,
    shown_pos: ([]const u8)?,
): ReportEntry! {
    if (rec := record) {
        const why: []const u8 = switch (rec.kind) {
            .HostDefault => "a call passes no locale, so the system's applies",
            .Unknown, .Constant => "the locale isn't a constant",
        };
        const parts: [2][]const u8 = [ "locales: all, because ", why ];
        let line = lineFrom(allocator, parts[0..2])?;
        errdefer line.deinit();
        const pos = writeWitness(*line, builtin_text, rec.witness.location, shown_pos)?;
        return entryAt(allocator, move line, pos);
    }
    const parts: [1][]const u8 = [ "locales: all" ];
    let line = lineFrom(allocator, parts[0..1])?;
    return entryAt(allocator, move line, null);
}

pub fn collectSummaryNotices(
    allocator: std.mem.Allocator,
    removes_unused: bool,
    causes: []const UnseenCode,
    has_decision: bool,
    out: *std.array_list.Managed(ReportEntry),
)! {
    let any_brings_names = false;
    for (c of causes) {
        if (causesBringNames(c.cause)) {
            any_brings_names = true;
            break;
        }
    }
    if (!removes_unused && any_brings_names) {
        const parts: [1][]const u8 = [ "without --trim this report keeps what only a name from run time could reach; --trim removes it" ];
        let line = lineFrom(allocator, parts[0..1])?;
        let e = entryAt(allocator, move line, null);
        errdefer e.~init();
        out.append(move e)?;
    }
    if (!has_decision) {
        const parts: [1][]const u8 = [ "nothing removed: --trim wasn't passed" ];
        let line = lineFrom(allocator, parts[0..1])?;
        let e = entryAt(allocator, move line, null);
        errdefer e.~init();
        out.append(move e)?;
    }
}

pub fn testRuntimeUseFormatting(allocator: std.mem.Allocator)! {
    let line = std.array_list.Managed(u8).init(allocator);
    defer line.deinit();
    const info = BuiltinInfo{
        id: 1,
        name: "fetch",
        full_text: "fetch",
        root_id: 1,
        holder_id: 0,
        holder_kind: .Global,
        holder_text: "globalThis",
        kind: .Global,
        is_global_this: false,
        holder_is_global_this: true,
    };
    const wrote = writeItem(*line, info)?;
    std.debug.assert(wrote);
    std.debug.assert(std.mem.eql(u8, line.items, "uses global fetch"));

    const empty_tags: [0][]const u8 = [];
    let loc_entry = formatLocaleOptionLine(allocator, empty_tags[0..0])?;
    defer loc_entry.~init();
    std.debug.assert(std.mem.eql(u8, loc_entry.text.items, "trim: locales: none: listed in compile.trim.locales"));
}
