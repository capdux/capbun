// Source: bun-v1.5.0 src/runtime/api/trim_testing.rs | Eco: bun-only

//! Internal testing hooks for executable trimming (`trimExecutable` / `readTrimTable`).

import std from "std";
import bun from "bun";
import table_mod from "../../trim/table.cp";
import apply_mod from "../../trim/apply.cp";
import model_mod from "../../trim/model.cp";
import error_mod from "../../trim/error.cp";
import edges_mod from "../../trim/edges.cp";
import removable from "../../trim/removable_features/mod.cp";
import section_mod from "../../exe_format/section.cp";
import image_mod from "../../exe_format/image.cp";
import cut_model from "../../exe_format/cut_model.cp";
import macho_mod from "../../exe_format/macho.cp";

const jsc = bun.jsc;
const Allocator = std.mem.Allocator;

const Feature = removable.Feature;
const FeatureSet = removable.FeatureSet;
const Removal = removable.Removal;
const ALL_FEATURES = removable.ALL_FEATURES;

const TrimTable = table_mod.TrimTable;
const EdgeStrength = edges_mod.EdgeStrength;
const FeatureEdge = edges_mod.FeatureEdge;
const RemovableRange = table_mod.RemovableRange;
const IcuItemRun = table_mod.IcuItemRun;
const IcuPackage = table_mod.IcuPackage;
const IcuLanguage = table_mod.IcuLanguage;
const ModuleText = table_mod.ModuleText;
const EntryPointNeeds = table_mod.EntryPointNeeds;
const SetIndex = table_mod.SetIndex;

const ApplyPlan = apply_mod.ApplyPlan;
const ApplySummary = apply_mod.ApplySummary;
const ApplyErr = apply_mod.ApplyErr;
const PlannedRange = apply_mod.PlannedRange;
const PlannedIcuPackage = apply_mod.PlannedIcuPackage;
const RefusedEntryPoint = apply_mod.RefusedEntryPoint;
const RemovedIcuItems = model_mod.RemovedIcuItems;
const IcuRemovalReason = model_mod.IcuRemovalReason;
const U32Range = model_mod.U32Range;

const TrimError = error_mod.TrimError;
const ByteBuf = error_mod.ByteBuf;

const SectionImage = section_mod.SectionImage;
const ImageBytesBuf = image_mod.ImageBytesBuf;
const Contents = cut_model.Contents;
const ExecutableFormat = cut_model.ExecutableFormat;
const MachoFile = macho_mod.MachoFile;

struct SliceReaderCtx {
    bytes: []const u8,
}

fn readSliceBytes(ctx: *!?, offset: usize, out: []u8): bool {
    const raw = ctx ?? return false;
    const reader: *const SliceReaderCtx! = unsafe { @ptrCast(@alignCast(raw)) };
    return section_mod.readBytesAt(reader.bytes, offset, out);
}

fn argToUtf8(global: *jsc.JSGlobalObject, args: []const jsc.JSValue, idx: usize, allocator: Allocator): bun.JSError![]const u8 {
    if (idx >= args.len) return "";
    const val = args[idx];
    if (val.isUndefinedOrNull()) return "";
    const bstr = val.toBunString(global)?;
    defer bstr.deref();
    const slice = bstr.toUTF8(bun.default_allocator);
    defer slice.deinit();
    return allocator.dupe(u8, slice.slice()) catch return global.throwOutOfMemory();
}

fn readExecutable(global: *jsc.JSGlobalObject, allocator: Allocator, path: []const u8): bun.JSError![]u8 {
    return std.fs.cwd().readFileAlloc(allocator, path, 512 * 1024 * 1024) catch e => {
        return global.throw("{s}", .{ @errorName(e) });
    };
}

fn writeExecutable(global: *jsc.JSGlobalObject, path: []const u8, bytes: []const u8): bun.JSError!void {
    const file = std.fs.cwd().createFile(path, .{ .mode = 0o755 }) catch e => {
        return global.throw("{s}", .{ @errorName(e) });
    };
    defer file.close();
    file.writeAll(bytes) catch e => {
        return global.throw("{s}", .{ @errorName(e) });
    };
}

fn throwTrimError(global: *jsc.JSGlobalObject, trim_err: TrimError): bun.JSError {
    let msg = ByteBuf.init();
    trim_err.writeMessage(*msg);
    return global.throw("{s}", .{ msg.slice() });
}

fn applyErrToTrimError(e: ApplyErr): TrimError {
    if (e == error.AlreadyTrimmed) return TrimError.fromUnsupported(.AlreadyTrimmed);
    if (e == error.RangeOutsideImage) return TrimError.fromInternal(.RangeOutsideImage);
    return TrimError.fromInternal(.MalformedTable);
}

fn parseFeatureNames(
    global: *jsc.JSGlobalObject,
    names: []const u8,
    out_set: *FeatureSet,
    out_count: *usize,
): bun.JSError!void {
    out_count.* = 0;
    let start: usize = 0;
    const total = names.len;
    while (start <= total) {
        let end = start;
        while (end < total && names[end] != '\n') : (end += 1) {}
        if (end > start) {
            const seg = names[start..end];
            const feat = Feature.fromName(seg) ?? {
                return global.throw("unknown feature \"{s}\"", .{ seg });
            };
            out_set.insert(feat);
            out_count.* += 1;
        }
        if (end >= total) break;
        start = end + 1;
    }
}

fn sliceToNul(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] == 0) return bytes[0..i];
    }
    return bytes;
}

fn appendJsonString(out: *std.array_list.Managed(u8), text: []const u8)! {
    out.append('"')?;
    for (ch of text) {
        switch (ch) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => {
                if (ch < 0x20) {
                    const hex = "0123456789abcdef";
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(ch >> 4) & 0xF], hex[ch & 0xF] ];
                    out.appendSlice(esc[0..6])?;
                } else {
                    out.append(ch)?;
                }
            },
        }
    }
    out.append('"')?;
}

fn appendU64(out: *std.array_list.Managed(u8), n: u64)! {
    let buf: [32]u8 = undefined;
    const formatted = std.fmt.bufPrint(buf[0..32], "{d}", .{ n }) catch unreachable;
    out.appendSlice(formatted)?;
}

fn appendBool(out: *std.array_list.Managed(u8), v: bool)! {
    out.appendSlice(if (v) "true" else "false")?;
}

fn edgeStrengthName(s: EdgeStrength): []const u8 {
    return switch (s) {
        .Reference => "Reference",
        .AbortingGuard => "AbortingGuard",
        .RecoverableGuard => "RecoverableGuard",
    };
}

fn writeEdge(out: *std.array_list.Managed(u8), edge: FeatureEdge)! {
    out.appendSlice("{\"from\":")?;
    appendU64(out, @as(u64, edge.source))?;
    out.appendSlice(",\"to\":")?;
    appendU64(out, @as(u64, edge.target))?;
    out.appendSlice(",\"strength\":")?;
    appendJsonString(out, edgeStrengthName(edge.strength))?;
    out.appendSlice(",\"isFollowed\":")?;
    appendBool(out, edge.is_followed)?;
    out.append('}')?;
}

fn writeRange(out: *std.array_list.Managed(u8), range: RemovableRange)! {
    out.appendSlice("{\"start\":")?;
    appendU64(out, range.range.start)?;
    out.appendSlice(",\"end\":")?;
    appendU64(out, range.range.end)?;
    out.appendSlice(",\"set\":")?;
    appendU64(out, @as(u64, range.set.value))?;
    out.appendSlice(",\"isCode\":")?;
    appendBool(out, range.is_code)?;
    out.appendSlice(",\"canBeCut\":")?;
    appendBool(out, range.can_be_cut)?;
    out.appendSlice(",\"canBeFilled\":")?;
    appendBool(out, range.can_be_filled)?;
    out.append('}')?;
}

fn writeIcuRun(out: *std.array_list.Managed(u8), run: IcuItemRun)! {
    out.appendSlice("{\"firstItem\":")?;
    appendU64(out, @as(u64, run.first_item))?;
    out.appendSlice(",\"itemCount\":")?;
    appendU64(out, @as(u64, run.item_count))?;
    out.appendSlice(",\"set\":")?;
    appendU64(out, @as(u64, run.set.value))?;
    if (group := run.locale_group) {
        out.appendSlice(",\"localeGroup\":")?;
        appendU64(out, @as(u64, group.value))?;
    }
    out.append('}')?;
}

fn writeIcuPackage(out: *std.array_list.Managed(u8), pkg: IcuPackage)! {
    out.appendSlice("{\"start\":")?;
    appendU64(out, pkg.range.start)?;
    out.appendSlice(",\"end\":")?;
    appendU64(out, pkg.range.end)?;
    out.appendSlice(",\"runs\":[")?;
    const runs = pkg.runs.asSlice();
    let i: usize = 0;
    while (i < runs.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeIcuRun(out, runs[i])?;
    }
    out.appendSlice("]}")?;
}

fn writeIcuLanguage(out: *std.array_list.Managed(u8), lang: IcuLanguage)! {
    out.appendSlice("{\"name\":")?;
    const local_name: [4]u8 = lang.name;
    appendJsonString(out, sliceToNul(local_name[0..4]))?;
    out.appendSlice(",\"group\":")?;
    appendU64(out, @as(u64, lang.group.value))?;
    out.append('}')?;
}

fn writeModuleText(out: *std.array_list.Managed(u8), text: ModuleText)! {
    out.appendSlice("{\"start\":")?;
    appendU64(out, text.range.start)?;
    out.appendSlice(",\"end\":")?;
    appendU64(out, text.range.end)?;
    out.appendSlice(",\"module\":")?;
    appendU64(out, @as(u64, text.module))?;
    out.appendSlice(",\"set\":")?;
    appendU64(out, @as(u64, text.set.value))?;
    if (readers := text.readers) {
        out.appendSlice(",\"readers\":")?;
        appendU64(out, @as(u64, readers.value))?;
    }
    out.appendSlice(",\"canBeCut\":")?;
    appendBool(out, text.can_be_cut)?;
    out.appendSlice(",\"canBeFilled\":")?;
    appendBool(out, text.can_be_filled)?;
    out.append('}')?;
}

fn writeEntryPointNeeds(out: *std.array_list.Managed(u8), entry: EntryPointNeeds)! {
    out.appendSlice("{\"start\":")?;
    appendU64(out, entry.range.start)?;
    out.appendSlice(",\"end\":")?;
    appendU64(out, entry.range.end)?;
    out.appendSlice(",\"own\":")?;
    appendU64(out, @as(u64, entry.@"own".value))?;
    if (always := entry.always) {
        out.appendSlice(",\"always\":")?;
        appendU64(out, @as(u64, always.value))?;
    }
    if (sometimes := entry.sometimes) {
        out.appendSlice(",\"sometimes\":")?;
        appendU64(out, @as(u64, sometimes.value))?;
    }
    out.append('}')?;
}

fn describeTable(allocator: Allocator, tbl: *const TrimTable): !std.array_list.Managed(u8) {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice("{\"featuresHash\":\"")?;
    appendU64(&out, tbl.features_hash)?;
    out.appendSlice("\",\"baseAddress\":")?;
    appendU64(&out, tbl.base_address)?;

    out.appendSlice(",\"edges\":[")?;
    const edges = tbl.edges.asSlice();
    let i: usize = 0;
    while (i < edges.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeEdge(&out, edges[i])?;
    }

    out.appendSlice("],\"sets\":[")?;
    const sets = tbl.sets.asSlice();
    i = 0;
    while (i < sets.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        out.append('[')?;
        let iter = sets[i].iter();
        let first = true;
        while (feat := iter.next()) {
            if (!first) out.append(',')?;
            first = false;
            appendU64(&out, @as(u64, feat.index()))?;
        }
        out.append(']')?;
    }

    out.appendSlice("],\"ranges\":[")?;
    const ranges = tbl.ranges.asSlice();
    i = 0;
    while (i < ranges.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeRange(&out, ranges[i])?;
    }

    out.appendSlice("],\"icuPackages\":[")?;
    const pkgs = tbl.icu_packages.slice();
    i = 0;
    while (i < pkgs.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeIcuPackage(&out, pkgs[i])?;
    }

    out.appendSlice("],\"icuLanguages\":[")?;
    const langs = tbl.icu_languages.asSlice();
    i = 0;
    while (i < langs.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeIcuLanguage(&out, langs[i])?;
    }

    out.appendSlice("],\"moduleTexts\":[")?;
    const texts = tbl.module_texts.asSlice();
    i = 0;
    while (i < texts.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeModuleText(&out, texts[i])?;
    }

    out.appendSlice("],\"entryPointNeeds\":[")?;
    const needs = tbl.entry_point_needs.asSlice();
    i = 0;
    while (i < needs.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        writeEntryPointNeeds(&out, needs[i])?;
    }

    out.appendSlice("]}")?;
    return out;
}

fn describeSummary(allocator: Allocator, summary: ApplySummary): !std.array_list.Managed(u8) {
    let out = std.array_list.Managed(u8).init(allocator);
    out.appendSlice("{\"removed\":[")?;
    let iter = summary.removed.iter();
    let first = true;
    while (feat := iter.next()) {
        if (!first) out.append(',')?;
        first = false;
        appendJsonString(&out, feat.label())?;
    }
    out.appendSlice("],\"removedBytes\":")?;
    appendU64(&out, summary.cut_bytes + summary.filled_bytes)?;
    out.appendSlice(",\"fileBytesSaved\":")?;
    appendU64(&out, summary.file_bytes_saved)?;
    out.appendSlice(",\"uncutReason\":")?;
    if (uncut := summary.uncut) {
        appendJsonString(&out, uncut.reason.name())?;
    } else {
        out.appendSlice("null")?;
    }
    out.append('}')?;
    return out;
}

fn firstFeature(set: FeatureSet): Feature {
    let iter = set.iter();
    if (feat := iter.next()) {
        return feat;
    }
    return Feature.BuiltinFunctions;
}

fn firstFeatureIndex(set: FeatureSet): u16 {
    return firstFeature(set).index();
}

fn icuReasonEql(a: IcuRemovalReason, b: IcuRemovalReason): bool {
    return switch (a) {
        .UnwantedLanguage => switch (b) {
            .UnwantedLanguage => true,
            .UnusedFeature => false,
        },
        .UnusedFeature af => switch (b) {
            .UnwantedLanguage => false,
            .UnusedFeature bf => af == bf,
        },
    };
}

fn findUnretainedInSet(sets: []const FeatureSet, set_opt: SetIndex?, unretained: FeatureSet): Feature? {
    const idx = set_opt ?? return null;
    if (@as(usize, idx.value) >= sets.len) return null;
    let iter = sets[@as(usize, idx.value)].iter();
    while (feat := iter.next()) {
        if (unretained.contains(feat)) return feat;
    }
    return null;
}

fn rangesOverlapEntry(entry: EntryPointNeeds, ranges: []const RemovableRange, removed_sets: []const bool): bool {
    for (r of ranges) {
        if (r.range.end <= entry.range.start) continue;
        if (r.range.start >= entry.range.end) break;
        const set_idx = @as(usize, r.set.value);
        if (set_idx < removed_sets.len && removed_sets[set_idx]) return true;
    }
    return false;
}

fn buildApplyPlan(
    allocator: Allocator,
    tbl: *const TrimTable,
    requested: FeatureSet,
    used: FeatureSet,
    removes_unused: bool,
    planned_ranges_out: *std.array_list.Managed(PlannedRange),
    refused_out: *std.array_list.Managed(RefusedEntryPoint),
    icu_packages_out: *std.array_list.Managed(PlannedIcuPackage),
): !ApplyPlan {
    let direct_retained = FeatureSet.empty();
    let retained = FeatureSet.empty();
    let unretained = FeatureSet.empty();
    let unused = FeatureSet.empty();

    if (!removes_unused) {
        for (f of ALL_FEATURES) {
            direct_retained.insert(f);
            retained.insert(f);
        }
        unused = requested;
    } else {
        direct_retained = used;
        direct_retained.insert(.BuiltinFunctions);
        direct_retained.unionWith(Feature.allEnteredFrom(.Startup));

        retained = direct_retained;
        const edges = tbl.edges.asSlice();
        let changed = true;
        while (changed) {
            changed = false;
            for (edge of edges) {
                if (!edge.is_followed) continue;
                const src = Feature.fromIndex(edge.source) ?? continue;
                const dst = Feature.fromIndex(edge.target) ?? continue;
                if (retained.contains(src) && !retained.contains(dst)) {
                    retained.insert(dst);
                    changed = true;
                }
            }
        }

        for (f of ALL_FEATURES) {
            if (!retained.contains(f)) {
                unretained.insert(f);
            }
        }
        unused = unretained;
        unused.unionWith(requested);
    }

    let removals: [512]u8 = std.mem.zeroes([512]u8);
    for (f of ALL_FEATURES) {
        const idx = @as(usize, f.index());
        if (requested.contains(f)) {
            removals[idx] = @intFromEnum(Removal.Requested);
        } else if (unused.contains(f)) {
            removals[idx] = @intFromEnum(Removal.Unused);
        } else {
            removals[idx] = @intFromEnum(Removal.Present);
        }
    }

    const sets = tbl.sets.asSlice();
    let removed_sets = allocator.alloc(bool, sets.len)?;
    const in_sets = tbl.functions.in_sets.slice();
    const are_functions_removed = unused.contains(.BuiltinFunctions);
    let si: usize = 0;
    while (si < sets.len) : (si += 1) {
        let is_rem = sets[si].isSubsetOf(unused);
        if (is_rem && si < in_sets.len && in_sets[si].len() > 0 && !are_functions_removed) {
            is_rem = false;
        }
        removed_sets[si] = is_rem;
    }

    const runs_library_text = !removes_unused || used.contains(.WorkerConstructor);

    for (r of tbl.ranges.asSlice()) {
        const set_idx = @as(usize, r.set.value);
        if (set_idx < removed_sets.len && removed_sets[set_idx]) {
            planned_ranges_out.append(PlannedRange{
                range: r.range,
                contents: if (r.is_code) Contents.Code else Contents.Data,
                can_be_cut: r.can_be_cut,
                can_be_filled: r.can_be_filled,
                named_feature: firstFeatureIndex(sets[set_idx]),
            })?;
        }
    }

    for (mt of tbl.module_texts.asSlice()) {
        const set_idx = @as(usize, mt.set.value);
        let has_reader = runs_library_text;
        if (!has_reader) {
            if (readers := mt.readers) {
                const r_idx = @as(usize, readers.value);
                if (r_idx < removed_sets.len && !removed_sets[r_idx]) {
                    has_reader = true;
                }
            }
        }
        const set_removed = set_idx < removed_sets.len && removed_sets[set_idx];
        if (!has_reader || set_removed) {
            planned_ranges_out.append(PlannedRange{
                range: mt.range,
                contents: Contents.Data,
                can_be_cut: mt.can_be_cut,
                can_be_filled: mt.can_be_filled,
                named_feature: firstFeatureIndex(sets[set_idx]),
            })?;
        }
    }

    const table_ranges = tbl.ranges.asSlice();
    for (entry of tbl.entry_point_needs.asSlice()) {
        if (rangesOverlapEntry(entry, table_ranges, removed_sets)) continue;
        const own_idx = @as(usize, entry.@"own".value);
        if (own_idx >= sets.len) continue;
        const own_set = sets[own_idx];

        let all_stay_for_others = true;
        let own_iter = own_set.iter();
        while (f := own_iter.next()) {
            if (direct_retained.contains(f)) {
                all_stay_for_others = false;
                break;
            }
        }

        if (!all_stay_for_others) {
            if (refusing := findUnretainedInSet(sets, entry.always, unretained)) {
                refused_out.append(RefusedEntryPoint{
                    range: entry.range,
                    named_feature: refusing.index(),
                })?;
            }
        } else {
            const has_refusing = (findUnretainedInSet(sets, entry.always, unretained) != null) ||
                (findUnretainedInSet(sets, entry.sometimes, unretained) != null);
            if (has_refusing) {
                let first_iter = own_set.iter();
                if (own_first := first_iter.next()) {
                    refused_out.append(RefusedEntryPoint{
                        range: entry.range,
                        named_feature: own_first.index(),
                    })?;
                }
            }
        }
    }

    for (pkg of tbl.icu_packages.slice()) {
        let items = std.array_list.Managed(RemovedIcuItems).init(allocator);
        errdefer items.deinit();
        for (run of pkg.runs.asSlice()) {
            const set_idx = @as(usize, run.set.value);
            if (set_idx >= removed_sets.len || !removed_sets[set_idx]) continue;
            const reason = IcuRemovalReason{ UnusedFeature: firstFeature(sets[set_idx]) };
            const end: u32 = run.first_item +| run.item_count;
            let merged = false;
            if (items.items.len > 0) {
                let last = &items.items[items.items.len - 1];
                if (last.items.end == run.first_item && icuReasonEql(last.reason, reason)) {
                    last.items.end = end;
                    merged = true;
                }
            }
            if (!merged) {
                items.append(RemovedIcuItems{
                    items: U32Range{ start: run.first_item, end: end },
                    reason: reason,
                })?;
            }
        }
        if (items.items.len > 0) {
            icu_packages_out.append(PlannedIcuPackage{
                range: pkg.range,
                removed_items: items.items,
            })?;
        } else {
            items.deinit();
        }
    }

    return ApplyPlan{
        removed: unused,
        unretained: unretained,
        removals: removals,
        ranges: planned_ranges_out.items,
        refused_entry_points: refused_out.items,
        icu_packages: icu_packages_out.items,
        keeps_table: false,
    };
}

pub fn jsReadTrimTable(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    const path = argToUtf8(global, args, 0, arena)?;
    const bytes = readExecutable(global, arena, path)?;

    let reader_ctx = SliceReaderCtx{ bytes: bytes };
    let img = SectionImage{
        len: bytes.len,
        ctx: unsafe { @ptrCast(&reader_ctx) },
        read_fn: &readSliceBytes,
    };

    let res = table_mod.readTrimTable(&img);
    switch (res) {
        .Ok => {
            const json = describeTable(arena, &res.Ok) catch return global.throwOutOfMemory();
            return jsc.ZigString.initUTF8(json.items).toJS(global);
        },
        .Err => {
            return throwTrimError(global, res.Err);
        },
    }
}

pub fn jsTrimExecutable(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    const path = argToUtf8(global, args, 0, arena)?;
    const out_path = argToUtf8(global, args, 1, arena)?;
    const feature_names = argToUtf8(global, args, 2, arena)?;
    const used_feature_names = argToUtf8(global, args, 3, arena)?;

    let requested = FeatureSet.empty();
    let requested_count: usize = 0;
    parseFeatureNames(global, feature_names, &requested, &requested_count)?;

    let used = FeatureSet.empty();
    let used_count: usize = 0;
    parseFeatureNames(global, used_feature_names, &used, &used_count)?;

    const raw_bytes = readExecutable(global, arena, path)?;
    let img_buf = ImageBytesBuf.fromSlice(raw_bytes);
    defer img_buf.data.~init();

    let reader_ctx = SliceReaderCtx{ bytes: img_buf.slice() };
    let sec_img = SectionImage{
        len: img_buf.len(),
        ctx: unsafe { @ptrCast(&reader_ctx) },
        read_fn: &readSliceBytes,
    };

    let table_res = table_mod.readTrimTable(&sec_img);
    switch (table_res) {
        .Err => {
            return throwTrimError(global, table_res.Err);
        },
        .Ok => {},
    }

    let planned_ranges = std.array_list.Managed(PlannedRange).init(arena);
    let refused_entries = std.array_list.Managed(RefusedEntryPoint).init(arena);
    let planned_icu_packages = std.array_list.Managed(PlannedIcuPackage).init(arena);
    const apply_plan = buildApplyPlan(
        arena,
        &table_res.Ok,
        requested,
        used,
        used_count > 0,
        &planned_ranges,
        &refused_entries,
        &planned_icu_packages,
    ) catch return global.throwOutOfMemory();

    const summary = apply_mod.apply(img_buf.asHandle(), apply_plan) catch e => {
        return throwTrimError(global, applyErrToTrimError(e));
    };

    let out_bytes: []const u8 = img_buf.slice();
    let signed_writer = std.Io.Writer.Allocating.init(arena);
    defer signed_writer.deinit();

    if (fmt := summary.format) {
        if (fmt == ExecutableFormat.MachO) {
            const mf = MachoFile.init(arena, out_bytes, 0) catch e => {
                return global.throw("{s}", .{ @errorName(e) });
            };
            defer mf.deinit();
            const written = mf.buildAndSign(&signed_writer.writer) catch e => {
                return global.throw("{s}", .{ @errorName(e) });
            };
            const full_signed = signed_writer.written();
            out_bytes = full_signed[0..@min(written, full_signed.len)];
        }
    }

    writeExecutable(global, out_path, out_bytes)?;

    const json = describeSummary(arena, summary) catch return global.throwOutOfMemory();
    return jsc.ZigString.initUTF8(json.items).toJS(global);
}
