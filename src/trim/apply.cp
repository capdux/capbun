// Source: bun-v1.5.0 src/trim/apply.rs | Eco: decouple

import builtins_mod from "../exe_format/builtins.cp";
import cut_model from "../exe_format/cut_model.cp";
import image_mod from "../exe_format/image.cp";
import icu_data from "./icu_data.cp";
import model from "./model.cp";
import trap_mod from "./removable_features/trap.cp";
import state_mod from "./removable_features/state.cp";
import rf_mod from "./removable_features/mod.cp";

const AddressRange = cut_model.AddressRange;
const Contents = cut_model.Contents;
const ExecutableFormat = cut_model.ExecutableFormat;
const Fill = cut_model.Fill;
const OwnedList = cut_model.OwnedList;
const RemovableBytes = cut_model.RemovableBytes;
const Uncut = cut_model.Uncut;
const Architecture = image_mod.Architecture;
const ImageBytesHandle = image_mod.ImageBytesHandle;
const ImageEditor = image_mod.ImageEditor;
const KnownSection = image_mod.KnownSection;
const SectionLocation = image_mod.SectionLocation;

const RemovableFeatureState = state_mod.RemovableFeatureState;
const RemovedRange = state_mod.RemovedRange;
const Feature = rf_mod.Feature;
const FeatureSet = rf_mod.FeatureSet;

const STATE_BYTES: u64 = @sizeOf(RemovableFeatureState);
const BUILTIN_MODULES_HEADER_SIZE: usize = 36;
const REMOVED_RANGES_HEADER_BYTES: usize = 16;
const REMOVED_RANGES_VERSION: u32 = 6;

// The index that `exe_format/builtins` reads.
const MODULE_COUNT_OFFSET: usize = 16;
const MODULE_RECORDS_OFFSET: usize = 20;
const MODULE_DATA_OFFSET: usize = 32;
const MODULE_RECORD_BYTES: usize = 24;
const TEXT_OFFSET_IN_RECORD: usize = 16;
const TEXT_LENGTH_IN_RECORD: usize = 20;

pub err ApplyErr {
    MalformedTable,
    RangeOutsideImage,
    AlreadyTrimmed,
    ImageError,
}

pub struct PlannedRange {
    range: AddressRange,
    contents: Contents,
    can_be_cut: bool,
    can_be_filled: bool,
    named_feature: u16,
}

pub struct RefusedEntryPoint {
    range: AddressRange,
    named_feature: u16,
}

pub struct PlannedIcuPackage {
    range: AddressRange,
    removed_items: []const model.RemovedIcuItems,
}

pub struct ApplyPlan {
    removed: FeatureSet,
    unretained: FeatureSet,
    removals: [512]u8,
    ranges: []const PlannedRange,
    refused_entry_points: []const RefusedEntryPoint,
    icu_packages: []const PlannedIcuPackage = [],
    keeps_table: bool,

    fn isEmpty(): bool {
        return _.removed.isEmpty() && _.ranges.len == 0 && _.icu_packages.len == 0;
    }

    fn removalOf(feature_index: u16): u8 {
        if (@as(usize, feature_index) < _.removals.len) return _.removals[@as(usize, feature_index)];
        return 0;
    }
}

pub struct ApplySummary {
    removed: FeatureSet,
    cut_bytes: u64,
    filled_bytes: u64,
    file_bytes_saved: u64,
    requested_cut_bytes: u64?,
    uncut: Uncut?,
    format: ExecutableFormat?,
}

struct TrimSections {
    state: AddressRange,
    table: AddressRange,
}

struct RangeFeaturePair {
    range: AddressRange,
    feature_index: u16,
}

struct EncodedRemovedRanges {
    bytes: OwnedList<u8>,
    count: u32,
    dropped: usize,
}

fn readU32Le(bytes: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little);
}

fn checkedAddU64(a: u64, b: u64): u64? {
    const r = @addWithOverflow(a, b);
    if (r[1] != 0) return null;
    return r[0];
}

fn sectionRange(location: SectionLocation, size: u64): AddressRange!ApplyErr {
    const end = checkedAddU64(location.address, size) ?? return error.MalformedTable;
    return AddressRange{ start: location.address, end: end };
}

fn findTrimSections(editor: *ImageEditor): TrimSections!ApplyErr {
    const state = editor.findSection(KnownSection.RemovableFeatureState) ?? return error.MalformedTable;
    const table = editor.findSection(KnownSection.TrimTable) ?? return error.MalformedTable;
    if (state.size < STATE_BYTES || (state.address % 8) != 0 || (table.address % 8) != 0) {
        return error.MalformedTable;
    }
    return TrimSections{
        state: sectionRange(state, state.size)?,
        table: sectionRange(table, table.size)?,
    };
}

fn stateBytesMut(editor: *ImageEditor, state_section: AddressRange): ([]u8)!ApplyErr {
    const state = AddressRange{
        start: state_section.start,
        end: state_section.start + STATE_BYTES,
    };
    return editor.bytesAtMut(state) ?? return error.RangeOutsideImage;
}

/// True for a template: a cut that kept the table has taken features out.
fn checkStateUntrimmed(editor: *ImageEditor, state_section: AddressRange): bool!ApplyErr {
    const state = stateBytesMut(editor, state_section)?;
    const magic = state_mod.MAGIC;
    if (state.len < magic.len || !std.mem.eql(u8, state[0..magic.len], &magic)) {
        return error.MalformedTable;
    }
    const flags_start = @offsetOf(RemovableFeatureState, "is_trimmed");
    const flags_end = @offsetOf(RemovableFeatureState, "removed_ranges_offset");
    for (b of state[flags_start..flags_end]) {
        if (b != 0) return error.AlreadyTrimmed;
    }
    const rem_start = @offsetOf(RemovableFeatureState, "removal");
    for (b of state[rem_start..]) {
        if (b != 0) return true;
    }
    return false;
}

fn findRangesWithoutFill(plan: ApplyPlan): OwnedList<AddressRange> {
    let out = OwnedList<AddressRange>.init();
    for (r of plan.ranges) {
        if (!r.can_be_filled) out.push(r.range);
    }
    return move out;
}

fn keepFileBackedParts(editor: *ImageEditor, removable: []const RemovableBytes): OwnedList<RemovableBytes> {
    let out = OwnedList<RemovableBytes>.init();
    for (item of removable) {
        const parts = editor.fileBackedParts(item.range);
        for (part of parts.slice()) {
            out.push(RemovableBytes{
                range: part,
                contents: item.contents,
                can_be_cut: item.can_be_cut,
                can_be_filled: item.can_be_filled,
            });
        }
    }
    return move out;
}

fn sortRemovableByStart(items: []RemovableBytes) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].range.start > key.range.start) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn sortPairsByStart(items: []RangeFeaturePair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].range.start > key.range.start) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}

fn mergeRemovableBytes(
    planned_ranges: []const PlannedRange,
    move icu_ranges: OwnedList<RemovableBytes>,
): OwnedList<RemovableBytes> {
    let removable = move icu_ranges;
    for (planned of planned_ranges) {
        removable.push(RemovableBytes{
            range: planned.range,
            contents: planned.contents,
            can_be_cut: planned.can_be_cut,
            can_be_filled: planned.can_be_filled,
        });
    }
    sortRemovableByStart(removable.sliceMut());
    return move removable;
}

fn findProtectedRanges(editor: *ImageEditor, sections: TrimSections): OwnedList<AddressRange>!ApplyErr {
    let protected = OwnedList<AddressRange>.init();
    protected.push(sections.state);
    protected.push(sections.table);
    if (payload := editor.findSection(KnownSection.Payload)) {
        protected.push(sectionRange(payload, payload.size)?);
    }
    if (builtins := editor.findSection(KnownSection.BuiltinModules)) {
        const header_bytes = @min(builtins.size, @as(u64, BUILTIN_MODULES_HEADER_SIZE));
        protected.push(sectionRange(builtins, header_bytes)?);
    }
    return move protected;
}

pub fn rangesIntersect(first: AddressRange, second: AddressRange): bool {
    return first.start < second.end && second.start < first.end;
}

fn rangeContains(outer: AddressRange, inner: AddressRange): bool {
    return outer.start <= inner.start && inner.end <= outer.end;
}

fn checkRemovableBytes(
    editor: *ImageEditor,
    removable: []const RemovableBytes,
    sections: TrimSections,
): void!ApplyErr {
    const protected = findProtectedRanges(editor, sections)?;
    let prev_end_opt: u64? = null;
    for (item of removable) {
        const range = item.range;
        if (range.start >= range.end) return error.MalformedTable;
        if (prev := prev_end_opt) {
            if (range.start < prev) return error.MalformedTable;
        }
        prev_end_opt = range.end;
        if (editor.bytesAtMut(range) == null) return error.RangeOutsideImage;
        for (sec of protected.slice()) {
            if (rangesIntersect(sec, range)) return error.MalformedTable;
        }
    }
}

fn findRemovedRuns(removable: []const RemovableBytes, section: AddressRange): OwnedList<AddressRange> {
    let runs = OwnedList<AddressRange>.init();
    for (item of removable) {
        if (!rangesIntersect(item.range, section)) continue;
        if (runs.len() > 0) {
            let s = runs.sliceMut();
            if (s[s.len - 1].end == item.range.start) {
                s[s.len - 1].end = item.range.end;
                continue;
            }
        }
        runs.push(item.range);
    }
    return move runs;
}

/// Clears module text offsets/lengths in `BuiltinModules` when their text was removed.
fn clearRemovedModuleTexts(
    editor: *ImageEditor,
    removable: []const RemovableBytes,
): void!ApplyErr {
    const location = editor.findSection(KnownSection.BuiltinModules) ?? return;
    const section = sectionRange(location, location.size)?;
    const removed = findRemovedRuns(removable, section);
    if (removed.len() == 0) return;

    const parts = editor.fileBackedParts(section);
    if (parts.len() == 0) return error.RangeOutsideImage;
    const index = parts.slice()[0];
    if (index.start != section.start) return error.RangeOutsideImage;

    let bytes = editor.bytesAtMut(index) ?? return error.RangeOutsideImage;
    if (index.start == section.start && index.end == section.end) {
        * = builtins_mod.Builtins.parse(bytes) catch return;
    }

    const module_count: usize = @as(usize, readU32Le(bytes, MODULE_COUNT_OFFSET));
    const records_offset: usize = @as(usize, readU32Le(bytes, MODULE_RECORDS_OFFSET));
    const data_address: u64 = section.start + @as(u64, readU32Le(bytes, MODULE_DATA_OFFSET));
    const records_len = module_count * MODULE_RECORD_BYTES;
    if (records_offset > bytes.len || records_len > bytes.len - records_offset) {
        return error.RangeOutsideImage;
    }

    let i: usize = 0;
    while (i < module_count) : (i += 1) {
        const rec_off = records_offset + i * MODULE_RECORD_BYTES;
        let rec = bytes[rec_off..rec_off + MODULE_RECORD_BYTES];
        const address = section.start + @as(u64, rec_off);
        const text_start = data_address + @as(u64, readU32Le(rec, TEXT_OFFSET_IN_RECORD));
        const text_len = @as(u64, readU32Le(rec, TEXT_LENGTH_IN_RECORD));
        const text = AddressRange{ start: text_start, end: text_start + text_len };
        const rec_range = AddressRange{ start: address, end: address + @as(u64, MODULE_RECORD_BYTES) };

        let is_text_removed = false;
        let is_rec_removed = false;
        if (text.start < text.end) {
            for (run of removed.slice()) {
                if (rangeContains(run, text)) { is_text_removed = true; break; }
            }
        }
        for (run of removed.slice()) {
            if (rangesIntersect(run, rec_range)) { is_rec_removed = true; break; }
        }
        if (is_text_removed && !is_rec_removed) {
            @memset(rec[TEXT_OFFSET_IN_RECORD..MODULE_RECORD_BYTES], 0);
        }
    }
}

fn writeFills(editor: *ImageEditor, fills: []const Fill): void!ApplyErr {
    const architecture = editor.architecture();
    const format = editor.format();
    for (fill of fills) {
        let bytes = editor.bytesAtMut(fill.range) ?? return error.RangeOutsideImage;
        switch (fill.contents) {
            .Code => writeTraps(bytes, fill.range.start, architecture, format),
            .Data => @memset(bytes, 0),
        }
    }
}

pub fn writeTraps(
    bytes: []u8,
    address: u64,
    architecture: Architecture,
    format: ExecutableFormat,
) {
    switch (architecture) {
        .X86_64 => {
            const fill_byte = if (format == ExecutableFormat.MachO)
                trap_mod.X86_64_BREAKPOINT
            else
                trap_mod.X86_64_TRAP;
            @memset(bytes, fill_byte);
        },
        .Aarch64 => {
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                const byte_addr = address + @as(u64, i);
                bytes[i] = trap_mod.AARCH64_TRAP[@as(usize, @intCast(byte_addr & 3))];
            }
        },
    }
}

fn writeStateField(state: []u8, offset: usize, value: []const u8) {
    @memcpy(state[offset..offset + value.len], value);
}

fn writeRemovalState(
    editor: *ImageEditor,
    state_section: AddressRange,
    plan: ApplyPlan,
): void!ApplyErr {
    let state = stateBytesMut(editor, state_section)?;
    const rem_off = @offsetOf(RemovableFeatureState, "removal");
    let removal = state[rem_off..];
    let idx: u16 = 0;
    while (idx < 512) : (idx += 1) {
        if (f := Feature.fromIndex(idx)) {
            if (plan.removed.contains(f)) {
                removal[@as(usize, idx)] = plan.removalOf(idx);
            }
        }
    }
    const is_test_taken = plan.removed.contains(Feature.Test) && !plan.unretained.contains(Feature.Test);
    const unasked = Feature.allThatLeaveUnasked();
    const is_trimmed_val: u32 = if (is_test_taken || !plan.removed.isSubsetOf(unasked)) 1 else 0;
    let le_buf: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &le_buf, is_trimmed_val, .little);
    writeStateField(state, @offsetOf(RemovableFeatureState, "is_trimmed"), &le_buf);
}

fn pushRemovedRange(
    records: *OwnedList<RemovedRange>,
    range: AddressRange,
    feature_index: u16,
    state_address: u64,
) {
    let start = range.start;
    while (start < range.end) {
        const offset: i64 = @bitCast(start -% state_address);
        const diff = range.end - start;
        const max_u32: u64 = std.math.maxInt(u32);
        const remaining: u32 = if (diff > max_u32) std.math.maxInt(u32) else @intCast(diff);

        let merged = false;
        if (records.len() > 0) {
            let s = records.sliceMut();
            let last = &s[s.len - 1];
            const last_end: i64 = last.start +% @as(i64, last.size);
            if (last.feature == feature_index && last.size < std.math.maxInt(u32) && last_end == offset) {
                const room = std.math.maxInt(u32) - last.size;
                const added = @min(remaining, room);
                last.size += added;
                start += @as(u64, added);
                merged = true;
            }
        }
        if (!merged) {
            records.push(RemovedRange{
                start: offset,
                size: remaining,
                feature: feature_index,
                reserved: 0,
            });
            start += @as(u64, remaining);
        }
    }
}

fn collectRemovedRanges(plan: ApplyPlan, state_address: u64): OwnedList<RemovedRange> {
    let ascending = OwnedList<RangeFeaturePair>.init();
    for (p of plan.ranges) {
        ascending.push(RangeFeaturePair{ range: p.range, feature_index: p.named_feature });
    }
    for (e of plan.refused_entry_points) {
        ascending.push(RangeFeaturePair{ range: e.range, feature_index: e.named_feature });
    }
    sortPairsByStart(ascending.sliceMut());
    let records = OwnedList<RemovedRange>.init();
    for (pair of ascending.slice()) {
        pushRemovedRange(&records, pair.range, pair.feature_index, state_address);
    }
    return move records;
}

fn encodeRemovedRangesLocal(records: []const RemovedRange, max_bytes: usize): EncodedRemovedRanges {
    const rec_size: usize = @sizeOf(RemovedRange);
    if (max_bytes < REMOVED_RANGES_HEADER_BYTES) {
        return EncodedRemovedRanges{ bytes: OwnedList<u8>.init(), count: 0, dropped: records.len };
    }
    let bytes = OwnedList<u8>.init();
    const max_records = (max_bytes - REMOVED_RANGES_HEADER_BYTES) / rec_size;
    const count = @min(records.len, max_records);
    const dropped = records.len - count;

    // 16-byte trimmed header ("BUNTRMD\0" + version u32 LE + count u32 LE)
    const hdr = "BUNTRMD\x00";
    for (b of hdr) { bytes.push(b); }
    const ver_le = std.mem.toBytes(std.mem.nativeToLittle(u32, REMOVED_RANGES_VERSION));
    for (b of ver_le[0..4]) { bytes.push(b); }
    const count_le = std.mem.toBytes(std.mem.nativeToLittle(u32, @as(u32, @intCast(count))));
    for (b of count_le[0..4]) { bytes.push(b); }
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const rec_bytes = std.mem.asBytes(&records[i]);
        for (b of rec_bytes) { bytes.push(b); }
    }
    return EncodedRemovedRanges{ bytes: move bytes, count: @intCast(count), dropped: dropped };
}

fn writeRemovedRanges(
    editor: *ImageEditor,
    plan: ApplyPlan,
    sections: TrimSections,
): AddressRange!ApplyErr {
    const records = collectRemovedRanges(plan, sections.state.start);
    let table = editor.bytesAtMut(sections.table) ?? return error.RangeOutsideImage;
    const encoded = encodeRemovedRangesLocal(records.slice(), table.len);
    if (encoded.dropped > 0) return error.MalformedTable;

    @memset(table, 0);
    const enc_slice = encoded.bytes.slice();
    @memcpy(table[0..enc_slice.len], enc_slice);

    const first_record = sections.table.start + @as(u64, REMOVED_RANGES_HEADER_BYTES);
    const records_offset: i64 = if (encoded.count == 0)
        0
    else
        @bitCast(first_record -% sections.state.start);

    let state = stateBytesMut(editor, sections.state)?;
    let cnt_buf: [4]u8 = std.mem.zeroes([4]u8);
    std.mem.writeInt(u32, &cnt_buf, encoded.count, .little);
    writeStateField(state, @offsetOf(RemovableFeatureState, "removed_range_count"), &cnt_buf);

    let off_buf: [8]u8 = std.mem.zeroes([8]u8);
    std.mem.writeInt(i64, &off_buf, records_offset, .little);
    writeStateField(state, @offsetOf(RemovableFeatureState, "removed_ranges_offset"), &off_buf);

    return AddressRange{
        start: sections.table.start + @as(u64, enc_slice.len),
        end: sections.table.end,
    };
}

pub fn countBytesIn(cuts: []const AddressRange, range: AddressRange): u64 {
    let total: u64 = 0;
    for (cut of cuts) {
        const end = @min(cut.end, range.end);
        const start = @max(cut.start, range.start);
        total += end -| start;
    }
    return total;
}

pub fn insertRestOfTable(removable: *OwnedList<RemovableBytes>, rest_of_table: AddressRange) {
    if (rest_of_table.start >= rest_of_table.end) return;
    removable.push(RemovableBytes{
        range: rest_of_table,
        contents: Contents.Data,
        can_be_cut: true,
        can_be_filled: false,
    });
    sortRemovableByStart(removable.sliceMut());
}

pub fn apply(executable: ImageBytesHandle, plan: ApplyPlan): ApplySummary!ApplyErr {
    return applyToTemplate(executable, plan, false);
}

/// Applies `plan` to `executable`. `has_code`: the appended payload contains compiled code.
pub fn applyToTemplate(
    executable: ImageBytesHandle,
    plan: ApplyPlan,
    has_code: bool,
): ApplySummary!ApplyErr {
    if (plan.isEmpty()) {
        return ApplySummary{
            removed: FeatureSet.EMPTY,
            cut_bytes: 0,
            filled_bytes: 0,
            file_bytes_saved: 0,
            requested_cut_bytes: 0,
            uncut: null,
            format: null,
        };
    }
    let editor = ImageEditor.open(executable) catch return error.ImageError;
    if (has_code || !plan.removed.contains(Feature.AotCompiler)) {
        editor.keepRoomForCode();
    }
    const format = editor.format();
    const sections = findTrimSections(&editor)?;
    const is_cut_template = checkStateUntrimmed(&editor, sections.state)?;
    let given_back: u64 = 0;
    if (is_cut_template) {
        const no_fill = findRangesWithoutFill(plan);
        given_back = editor.giveBackCuts(no_fill.slice()) catch return error.ImageError;
    }

    let icu_ranges = OwnedList<RemovableBytes>.init();
    for (pkg of plan.icu_packages) {
        const pkg_bytes = editor.bytesAtMut(pkg.range) ?? return error.RangeOutsideImage;
        let dead_res = icu_data.removeItems(pkg_bytes, pkg.removed_items);
        switch (dead_res) {
            .Ok => {
                for (d of dead_res.Ok.asSlice()) {
                    icu_ranges.push(RemovableBytes{
                        range: AddressRange{
                            start: pkg.range.start + @as(u64, d.start),
                            end: pkg.range.start + @as(u64, d.end),
                        },
                        contents: Contents.Data,
                        can_be_cut: true,
                        can_be_filled: true,
                    });
                }
            },
            .Err => {
                return error.MalformedTable;
            },
        }
    }

    let removable = mergeRemovableBytes(plan.ranges, move icu_ranges);
    if (is_cut_template) {
        removable = keepFileBackedParts(&editor, removable.slice());
    }
    checkRemovableBytes(&editor, removable.slice(), sections)?;
    clearRemovedModuleTexts(&editor, removable.slice())?;

    let rest_of_table: AddressRange? = null;
    if (!plan.keeps_table) {
        const rest = writeRemovedRanges(&editor, plan, sections)?;
        rest_of_table = rest;
        insertRestOfTable(&removable, rest);
    }

    const cut_plan = editor.cutModel().choose(removable.slice());
    let cut_bytes_of_table: u64 = 0;
    if (rest := rest_of_table) {
        cut_bytes_of_table = countBytesIn(cut_plan.cuts.slice(), rest);
    }
    writeFills(&editor, cut_plan.fills.slice())?;

    let removed_ranges = OwnedList<AddressRange>.init();
    for (item of removable.slice()) { removed_ranges.push(item.range); }
    editor.removeRelocationsIn(removed_ranges.slice()) catch return error.ImageError;
    writeRemovalState(&editor, sections.state, plan)?;
    const saved_raw = editor.removeRanges(cut_plan.cuts.slice(), cut_plan.fills.slice()) catch return error.ImageError;

    return ApplySummary{
        removed: plan.removed,
        cut_bytes: cut_plan.cutBytes() -| cut_bytes_of_table,
        filled_bytes: cut_plan.filledBytes(),
        file_bytes_saved: saved_raw -| given_back,
        requested_cut_bytes: cut_plan.cutBytes(),
        uncut: cut_plan.uncut,
        format: format,
    };
}
