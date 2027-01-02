// Source: bun-v1.5.0 src/aot/report/code_forms.rs | Eco: decouple

import aot_opts from "../../options_types/aot_options.cp";
import fmt_mod from "./format.cp";

pub const ExplainSet = aot_opts.ExplainSet;

pub struct TextRange {
    offset: u32,
    length: u32,

    fn slice(text_buf: []const u8): []const u8 {
        const start = @as(usize, _.offset);
        const end = start + @as(usize, _.length);
        if (end > text_buf.len) return "";
        return text_buf[start..end];
    }
}

pub enum CodeForm: u8 {
    Open = 0,
    Closed = 1,
    Generic = 2,

    const COUNT: usize = 3;
    const ALL: [3]CodeForm = [.Open, .Closed, .Generic];

    fn label(): []const u8 {
        return switch (_) {
            .Open => "open",
            .Closed => "closed",
            .Generic => "generic",
        };
    }
}

pub struct FormBytesRecord {
    operation: TextRange,
    form: CodeForm,
    count: u32,
    bytes: u64,
}

pub struct CodeSize {
    sites: u64 = 0,
    bytes: u64 = 0,

    static fn default(): CodeSize {
        return CodeSize{ sites: 0, bytes: 0 };
    }

    static fn of(record: FormBytesRecord): CodeSize {
        return CodeSize{
            sites: @as(u64, record.count),
            bytes: record.bytes,
        };
    }

    fn add(*_, other: CodeSize) {
        _.sites += other.sites;
        _.bytes += other.bytes;
    }
}

pub struct FormEntry {
    kind: ExplainSet,
    text: std.array_list.Managed(u8),

    static fn line(move text: std.array_list.Managed(u8)): FormEntry {
        return FormEntry{
            kind: ExplainSet.fromBits(ExplainSet.FORMS),
            text: move text,
        };
    }

    ~init() {
        _.text.deinit();
    }
}

pub fn formEntry(
    allocator: std.mem.Allocator,
    operation: []const u8,
    form: CodeForm,
    size: CodeSize,
): FormEntry! {
    let line = std.array_list.Managed(u8).init(allocator);
    errdefer line.deinit();
    const label = form.label();
    const parts: [5][]const u8 = ["forms: ", operation, " ", label, ": "];
    fmt_mod.writeParts(*line, parts[0..5])?;
    fmt_mod.writeCounted(*line, size.sites, "site", "sites")?;
    line.appendSlice(", ")?;
    fmt_mod.writeCounted(*line, size.bytes, "byte", "bytes")?;
    if (size.sites > 0) {
        const bytes_a_site = size.bytes / size.sites;
        line.appendSlice(", ")?;
        fmt_mod.writeCount(*line, bytes_a_site)?;
        line.appendSlice(" a site")?;
    }
    return FormEntry.line(move line);
}

pub fn sizesByForm(records: []const FormBytesRecord): [CodeForm.COUNT]CodeSize {
    let sizes: [CodeForm.COUNT]CodeSize = undefined;
    let i: usize = 0;
    while (i < CodeForm.COUNT) : (i += 1) {
        sizes[i] = CodeSize.default();
    }
    for (record of records) {
        sizes[@intFromEnum(record.form)].add(CodeSize.of(record));
    }
    return sizes;
}

fn recordComesBefore(lhs: FormBytesRecord, rhs: FormBytesRecord, text_buf: []const u8): bool {
    if (lhs.bytes != rhs.bytes) return lhs.bytes > rhs.bytes;
    const lop = lhs.operation.slice(text_buf);
    const rop = rhs.operation.slice(text_buf);
    const cmp = std.mem.order(u8, lop, rop);
    if (cmp != .eq) return cmp == .lt;
    return @intFromEnum(lhs.form) < @intFromEnum(rhs.form);
}

fn sortRecordsLargestFirst(records: []FormBytesRecord, text_buf: []const u8) {
    let i: usize = 1;
    while (i < records.len) : (i += 1) {
        const key = records[i];
        let j: usize = i;
        while (j > 0 && recordComesBefore(key, records[j - 1], text_buf)) : (j -= 1) {
            records[j] = records[j - 1];
        }
        records[j] = key;
    }
}

pub fn collect(
    allocator: std.mem.Allocator,
    records: []const FormBytesRecord,
    text_buf: []const u8,
    out: *std.array_list.Managed(FormEntry),
)! {
    if (records.len == 0) {
        let text = std.array_list.Managed(u8).init(allocator);
        errdefer text.deinit();
        text.appendSlice("forms: none")?;
        out.append(FormEntry.line(move text))?;
        return;
    }
    let sorted = std.array_list.Managed(FormBytesRecord).init(allocator);
    defer sorted.deinit();
    sorted.appendSlice(records)?;
    sortRecordsLargestFirst(sorted.items, text_buf);
    for (record of sorted.items) {
        const operation = record.operation.slice(text_buf);
        let entry = formEntry(allocator, operation, record.form, CodeSize.of(record))?;
        out.append(move entry)?;
    }
    const totals = sizesByForm(records);
    const all_forms = CodeForm.ALL;
    let idx: usize = 0;
    while (idx < CodeForm.COUNT) : (idx += 1) {
        let entry = formEntry(allocator, "total", all_forms[idx], totals[idx])?;
        out.append(move entry)?;
    }
}

pub fn testEmptyAndTotals(allocator: std.mem.Allocator)! {
    let entries = std.array_list.Managed(FormEntry).init(allocator);
    defer {
        for (*e of entries.items) e.~init();
        entries.deinit();
    }
    const empty: [0]FormBytesRecord = undefined;
    collect(allocator, empty[0..0], "", *entries)?;
    std.debug.assert(entries.items.len == 1);
    std.debug.assert(std.mem.eql(u8, entries.items[0].text.items, "forms: none"));
}
