// Source: bun-v1.5.0 src/aot/report/allocations.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";
import ir_ids from "../ir/ids.cp";
import used_features from "../engine/used_features.cp";
import entry_mod from "./entry.cp";
import names_mod from "./names.cp";
import wording from "./wording.cp";

pub const ExplainSet = entry_mod.ExplainSet;
pub const ReportEntry = entry_mod.ReportEntry;
pub const Position = engine_records.Position;
pub const SourceLocation = engine_records.SourceLocation;
pub const ModuleOrigin = engine_records.ModuleOrigin;
pub const ABSENT_WORD = ir_ids.ABSENT_WORD;
pub const FunctionId = ir_ids.FunctionId;
pub const TextRange = used_features.TextRange;
pub const NamesView = names_mod.NamesView;
pub const AllocationEscapeReason = wording.AllocationEscapeReason;
pub const AllocationHeapCause = wording.AllocationHeapCause;

pub enum AllocationOutcome: u8 {
    Unknown = 0,
    Removed = 1,
    Heap = 2,
}

pub enum AllocationKind: u8 {
    Object = 0,
    Array = 1,
    Closure = 2,
    RegExp = 3,
    Promise = 4,

    fn label(): []const u8 {
        return switch (_) {
            .Object => "object",
            .Array => "array",
            .Closure => "closure",
            .RegExp => "regExp",
            .Promise => "promise",
        };
    }
}

pub struct SourcePos {
    path: []const u8,
    line: u32,
    column: u32,

    fn eql(other: SourcePos): bool {
        return _.line == other.line && _.column == other.column && std.mem.eql(u8, _.path, other.path);
    }
}

pub struct AllocationRemarkRecord {
    location: SourceLocation,
    forced_by: SourceLocation,
    outcome: AllocationOutcome,
    copies: u32,
    forcing_operation: TextRange,
    reasons: AllocationEscapeReason,
    function: u32,
    kind: AllocationKind,
    cause: AllocationHeapCause,

    fn functionId(): FunctionId? {
        if (_.function == ABSENT_WORD) return null;
        return FunctionId.fromWord(_.function);
    }
}

fn writeCountU64(out: *std.array_list.Managed(u8), value: u64)! {
    let buf: [24]u8 = undefined;
    let v = value;
    let pos: usize = buf.len;
    if (v == 0) {
        out.append('0')?;
        return;
    }
    while (v > 0) {
        pos -= 1;
        buf[pos] = @as(u8, @intCast(v % 10)) + '0';
        v /= 10;
    }
    out.appendSlice(buf[pos..buf.len])?;
}

fn writeShownPosition(out: *std.array_list.Managed(u8), pos: SourcePos?)! {
    if (p := pos) {
        out.appendSlice(p.path)?;
        out.append(':')?;
        writeCountU64(out, @as(u64, p.line))?;
        out.append(':')?;
        writeCountU64(out, @as(u64, p.column))?;
    } else {
        out.appendSlice("(no location)")?;
    }
}

fn writeHeapOutcome(out: *std.array_list.Managed(u8), record: AllocationRemarkRecord, operation: []const u8)! {
    out.appendSlice("heap")?;
    if (record.copies > 1) {
        out.appendSlice(" in ")?;
        writeCountU64(out, @as(u64, record.copies))?;
        out.appendSlice(" copies")?;
    }
    if (operation.len > 0) {
        out.appendSlice(": ")?;
        out.appendSlice(operation)?;
    } else if (record.reasons.contains(AllocationEscapeReason.returned())) {
        out.appendSlice(": Return")?;
    } else if (record.reasons.contains(AllocationEscapeReason.thrown())) {
        out.appendSlice(": Throw")?;
    }
}

pub fn writeOutcome(out: *std.array_list.Managed(u8), record: AllocationRemarkRecord, operation: []const u8)! {
    switch (record.outcome) {
        .Unknown => out.appendSlice("unknown")?,
        .Removed => out.appendSlice("removed")?,
        .Heap => writeHeapOutcome(out, record, operation)?,
    }
}

pub fn writeReasons(out: *std.array_list.Managed(u8), reasons: AllocationEscapeReason)! {
    let sep: []const u8 = "";
    let covered: u32 = 0;
    for (item of wording.ESCAPE_REASONS) {
        covered |= item.reason.bits;
        if (reasons.contains(item.reason)) {
            out.appendSlice(sep)?;
            out.appendSlice(item.sentence)?;
            sep = "; ";
        }
    }
    let bit: u5 = 0;
    let i: u32 = 0;
    while (i < 32) : (i += 1) {
        bit = @as(u5, @intCast(i));
        const mask = @as(u32, 1) << bit;
        if ((reasons.bits & (~covered) & mask) != 0) {
            out.appendSlice(sep)?;
            out.appendSlice("reason bit ")?;
            writeCountU64(out, @as(u64, i))?;
            sep = "; ";
        }
    }
}

pub fn writeRemarkLine(
    out: *std.array_list.Managed(u8),
    record: AllocationRemarkRecord,
    operation: []const u8,
    location: SourcePos?,
    forced_by: SourcePos?,
)! {
    out.appendSlice("allocation: ")?;
    out.appendSlice(record.kind.label())?;
    out.appendSlice(" at ")?;
    writeShownPosition(out, location)?;
    out.appendSlice(": ")?;
    writeOutcome(out, record, operation)?;
    const cause = wording.heapCauseSentence(record.cause);
    if (cause != null || !record.reasons.isEmpty()) {
        out.appendSlice(" (")?;
        if (c := cause) {
            out.appendSlice(c)?;
            if (!record.reasons.isEmpty()) {
                out.appendSlice(": ")?;
            }
        }
        writeReasons(out, record.reasons)?;
        out.append(')')?;
    }
    if (fb := forced_by) {
        const same = if (loc := location) fb.eql(loc) else false;
        if (!same) {
            out.appendSlice(", escapes at ")?;
            writeShownPosition(out, fb)?;
        }
    }
}

fn isListedSite(names: NamesView, location: SourceLocation, function: FunctionId?): bool {
    if (pos := engine_records.positionOf(location)) {
        return names.moduleOrigin(pos.module) != .Runtime;
    }
    if (fn_id := function) {
        if (mod_id := names.functionModule(fn_id)) {
            return names.moduleOrigin(mod_id) != .Runtime;
        }
    }
    return true;
}

struct RemarkSortCtx {}

fn remarkLess(_ctx: RemarkSortCtx, a: AllocationRemarkRecord, b: AllocationRemarkRecord): bool {
    const pa = engine_records.positionOf(a.location);
    const pb = engine_records.positionOf(b.location);
    if (av := pa) {
        if (bv := pb) {
            if (av.module.raw != bv.module.raw) return av.module.raw < bv.module.raw;
            return av.offset < bv.offset;
        }
        return true;
    }
    return false;
}

pub fn listedRemarks(
    allocator: std.mem.Allocator,
    records: []const AllocationRemarkRecord,
    names: NamesView,
): std.array_list.Managed(AllocationRemarkRecord)! {
    let listed = std.array_list.Managed(AllocationRemarkRecord).init(allocator);
    errdefer listed.deinit();
    for (rec of records) {
        if (isListedSite(names, rec.location, rec.functionId())) {
            listed.append(rec)?;
        }
    }
    std.sort.insertion(AllocationRemarkRecord, listed.items, RemarkSortCtx{}, remarkLess);
    return move listed;
}

pub fn collect(
    allocator: std.mem.Allocator,
    records: []const AllocationRemarkRecord,
    names: NamesView,
    resolved_locations: []const SourcePos?,
    resolved_forced_by: []const SourcePos?,
    out: *std.array_list.Managed(ReportEntry),
)! {
    let listed = listedRemarks(allocator, records, names)?;
    defer listed.deinit();
    if (listed.items.len == 0) {
        let e = ReportEntry.line(allocator, ExplainSet.ALLOCATIONS, "allocations: none")?;
        errdefer e.~init();
        out.append(move e)?;
        return;
    }
    let idx: usize = 0;
    for (rec of listed.items) {
        const loc: SourcePos? = if (idx < resolved_locations.len) resolved_locations[idx] else null;
        const fb: SourcePos? = if (idx < resolved_forced_by.len) resolved_forced_by[idx] else null;
        const op = names.text(rec.forcing_operation);
        let text = std.array_list.Managed(u8).init(allocator);
        errdefer text.deinit();
        writeRemarkLine(*text, rec, op, loc, fb)?;
        const pos = engine_records.positionOf(rec.location);
        let entry = ReportEntry.fromOwned(allocator, ExplainSet.ALLOCATIONS, .Note, move text, pos);
        errdefer entry.~init();
        out.append(move entry)?;
        idx += 1;
    }
}

fn makeTestRemark(outcome: AllocationOutcome, copies: u32, reasons: AllocationEscapeReason): AllocationRemarkRecord {
    return AllocationRemarkRecord{
        location: SourceLocation{ module: ABSENT_WORD, position: 0 },
        forced_by: SourceLocation{ module: ABSENT_WORD, position: 0 },
        outcome: outcome,
        copies: copies,
        forcing_operation: TextRange{ offset: 0, length: 0 },
        reasons: reasons,
        function: ABSENT_WORD,
        kind: .Object,
        cause: .None,
    };
}

pub fn testAllocationsFormatting(allocator: std.mem.Allocator)! {
    let out = std.array_list.Managed(u8).init(allocator);
    defer out.deinit();

    const r_copies = makeTestRemark(.Heap, 2, AllocationEscapeReason.empty());
    writeOutcome(*out, r_copies, "Call")?;
    std.debug.assert(std.mem.eql(u8, out.items, "heap in 2 copies: Call"));
    out.clearRetainingCapacity();

    const r_ret = makeTestRemark(.Heap, 1, AllocationEscapeReason.returned());
    writeOutcome(*out, r_ret, "")?;
    std.debug.assert(std.mem.eql(u8, out.items, "heap: Return"));
    out.clearRetainingCapacity();

    const both = AllocationEscapeReason.thrown().bitor(AllocationEscapeReason.returned());
    writeReasons(*out, both)?;
    std.debug.assert(std.mem.eql(u8, out.items, "it is returned; it is thrown"));
    out.clearRetainingCapacity();

    writeReasons(*out, AllocationEscapeReason{ bits: @as(u32, 1) << 31 })?;
    std.debug.assert(std.mem.eql(u8, out.items, "reason bit 31"));
    out.clearRetainingCapacity();

    let r_full = makeTestRemark(.Heap, 1, AllocationEscapeReason.returned());
    r_full.kind = .Closure;
    const p1 = SourcePos{ path: "a.ts", line: 3, column: 5 };
    const p2 = SourcePos{ path: "a.ts", line: 9, column: 1 };
    writeRemarkLine(*out, r_full, "Call", p1, p2)?;
    std.debug.assert(std.mem.eql(u8, out.items, "allocation: closure at a.ts:3:5: heap: Call (it is returned), escapes at a.ts:9:1"));
    out.clearRetainingCapacity();

    let r_cause = makeTestRemark(.Heap, 1, AllocationEscapeReason.returned());
    r_cause.cause = .Escapes;
    writeRemarkLine(*out, r_cause, "Call", p1, null)?;
    std.debug.assert(std.mem.eql(u8, out.items, "allocation: object at a.ts:3:5: heap: Call (it can outlive the call that creates it: it is returned)"));
    out.clearRetainingCapacity();

    const r_same = makeTestRemark(.Heap, 1, AllocationEscapeReason.empty());
    writeRemarkLine(*out, r_same, "Call", p1, p1)?;
    std.debug.assert(std.mem.eql(u8, out.items, "allocation: object at a.ts:3:5: heap: Call"));
    out.clearRetainingCapacity();

    writeRemarkLine(*out, r_same, "Call", null, p2)?;
    std.debug.assert(std.mem.eql(u8, out.items, "allocation: object at (no location): heap: Call, escapes at a.ts:9:1"));
}

fn makeRemarkAt(module: u32, position: u32): AllocationRemarkRecord {
    let rec = makeTestRemark(.Heap, 1, AllocationEscapeReason.empty());
    rec.location = SourceLocation{ module: module, position: position };
    return rec;
}

pub fn testAllocationsListingAndCollect(allocator: std.mem.Allocator)! {
    const mods: [3]names_mod.ModuleMeta? = [
        names_mod.ModuleMeta{ path: "src/a.ts", text_opt: "a();", origin: .Program, package_name: null },
        names_mod.ModuleMeta{ path: "node_modules/b/b.js", text_opt: "b();", origin: .Dependency, package_name: "b" },
        names_mod.ModuleMeta{ path: "node:fs", text_opt: null, origin: .Runtime, package_name: null },
    ];
    const empty_fn: [0]names_mod.FunctionNameRecord = [];
    const empty_lo: [0]names_mod.LayoutNameRecord = [];
    const empty_u32: [0]u32 = [];
    const empty_mo: [0]ModuleOrigin? = [];
    const empty_co: [0]names_mod.ClassOriginEntry = [];
    const empty_f: [0][]const u8 = [];
    const view = NamesView.init(
        names_mod.EngineNameSlice{ text_buf: "-Call", function_names: empty_fn[0..0], layout_names: empty_lo[0..0] },
        mods[0..3],
        empty_u32[0..0],
        empty_mo[0..0],
        empty_co[0..0],
        empty_f[0..0],
    );

    const recs: [3]AllocationRemarkRecord = [
        makeRemarkAt(2, 4),
        makeRemarkAt(1, 4),
        makeRemarkAt(0, 4),
    ];
    let listed = listedRemarks(allocator, recs[0..3], view)?;
    defer listed.deinit();
    std.debug.assert(listed.items.len == 2);
    std.debug.assert(listed.items[0].location.module == 0);
    std.debug.assert(listed.items[1].location.module == 1);

    const only_rt: [1]AllocationRemarkRecord = [ makeRemarkAt(2, 0) ];
    const empty_pos: [0]SourcePos? = [];
    let entries = std.array_list.Managed(ReportEntry).init(allocator);
    defer {
        for (*e of entries.items) e.~init();
        entries.deinit();
    }
    collect(allocator, only_rt[0..1], view, empty_pos[0..0], empty_pos[0..0], *entries)?;
    std.debug.assert(entries.items.len == 1);
    std.debug.assert(std.mem.eql(u8, entries.items[0].text.items, "allocations: none"));
}
