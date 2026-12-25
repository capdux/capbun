// Source: bun-v1.5.0 src/trim/table.rs | Eco: decouple
//! Binary parser and validator for the `.bun_trim` / `__bun_trim` trim table section,
//! plus encoder for the post-trim removed-ranges summary table.

import cut_model from "../exe_format/cut_model.cp";
import section_mod from "../exe_format/section.cp";
import removable from "./removable_features/mod.cp";
import state_mod from "./removable_features/state.cp";
import edges_mod from "./edges.cp";
import trim_error from "./error.cp";
import model from "./model.cp";

const AddressRange = cut_model.AddressRange; const KnownSection = section_mod.KnownSection;
const SectionErr = section_mod.SectionErr; const SectionImage = section_mod.SectionImage;
const FEATURES_HASH = removable.FEATURES_HASH; const FEATURE_INDEX_LIMIT = removable.FEATURE_INDEX_LIMIT;
const Feature = removable.Feature; const FeatureSet = removable.FeatureSet;
const MAX_REMOVED_RANGES = state_mod.MAX_REMOVED_RANGES; const RemovedRange = state_mod.RemovedRange;
const EdgeStrength = edges_mod.EdgeStrength; const FeatureEdge = edges_mod.FeatureEdge;
const FeatureEdges = edges_mod.FeatureEdges; const OwnedVec = edges_mod.OwnedVec;
const OwnedRaiiVec = model.OwnedRaiiVec; const U32Vec = model.U32Vec; const U16Vec = model.U16Vec;
const TrimError = trim_error.TrimError; const TrimInternalError = trim_error.TrimInternalError;
const UnsupportedReason = trim_error.UnsupportedReason;

pub const EntryPointNeeds = model.EntryPointNeeds; pub const FunctionGroups = model.FunctionGroups;
pub const IcuItemRun = model.IcuItemRun; pub const IcuLanguage = model.IcuLanguage;
pub const IcuPackage = model.IcuPackage; pub const LocaleGroup = model.LocaleGroup;
pub const ModuleText = model.ModuleText; pub const RemovableRange = model.RemovableRange;
pub const SetIndex = model.SetIndex; pub const TrimTable = model.TrimTable;

pub const TABLE_MAGIC: [8]u8 = [ 'B', 'U', 'N', 'T', 'R', 'I', 'M', 0 ];
pub const TABLE_VERSION: u32 = 6;
pub const TRIMMED_MAGIC: [8]u8 = [ 'B', 'U', 'N', 'T', 'R', 'M', 'D', 0 ];
pub const REMOVED_RANGES_HEADER_BYTES: usize = 16;
pub const MAX_TABLE_BYTES: u64 = 16 << 20;

const MAX_FEATURE_SETS: usize = 1 << 16; const LOCALE_GROUP_LIMIT: u32 = 65535;
const MAGIC_BYTES: usize = 8; const MINIMUM_SECTION_BYTES: usize = 16;
const VERSION_OFFSET: usize = 8; const BYTE_LENGTH_OFFSET: usize = 12;
const FEATURES_HASH_OFFSET: usize = 16; const BASE_ADDRESS_OFFSET: usize = 24;
const DIRECTORY_OFFSET: usize = 32; const DIRECTORY_ENTRY_BYTES: usize = 8;
const SECTION_COUNT: usize = 11; const SECTION_ALIGNMENT: u64 = 4;

pub const TABLE_HEADER_BYTES: usize = DIRECTORY_OFFSET + DIRECTORY_ENTRY_BYTES * SECTION_COUNT;
const EDGE_RECORD_BYTES: usize = 6; const FEATURE_SET_RECORD_BYTES: usize = 8;
const SET_MEMBER_RECORD_BYTES: usize = 2; const RANGE_RECORD_BYTES: usize = 12;
const ICU_PACKAGE_RECORD_BYTES: usize = 16; const ICU_RUN_RECORD_BYTES: usize = 12;
const ICU_LANGUAGE_RECORD_BYTES: usize = 8; const MODULE_TEXT_RECORD_BYTES: usize = 16;
const ENTRY_POINT_NEEDS_RECORD_BYTES: usize = 16; const FUNCTION_GROUP_RECORD_BYTES: usize = 8;
const GROUP_FUNCTION_RECORD_BYTES: usize = 4;
const FILL_ONLY: u8 = 0; const CUT_OR_FILL: u8 = 1; const CUT_ONLY: u8 = 2;

pub enum MalformedTable: u8 {
    Magic = 0, Length = 1, Directory = 2, Edges = 3, FeatureSets = 4, Ranges = 5,
    IcuPackages = 6, IcuRuns = 7, IcuLanguages = 8, ModuleTexts = 9,
    EntryPointNeeds = 10, FunctionGroups = 11, TrailingBytes = 12,
}

pub union(enum) TableError {
    Empty, AlreadyTrimmed, UnsupportedVersion, FeatureListMismatch, Malformed: MalformedTable,
}

pub struct EncodedRemovedRanges { bytes: OwnedVec<u8>, count: u32, dropped: u32, ~init() { _.bytes.~init(); } }

pub union(enum) ParseTableResult {
    Ok: TrimTable, Err: TableError,
    ~init() { switch (_) { .Ok => |*tbl| { tbl.~init(); }, .Err => {}, } }
}

pub union(enum) ReadTableResult {
    Ok: TrimTable, Err: TrimError,
    ~init() { switch (_) { .Ok => |*tbl| { tbl.~init(); }, .Err => |*e| { e.~init(); }, } }
}

struct Sections {
    edges: []const u8, feature_sets: []const u8, set_members: []const u8, ranges: []const u8,
    icu_packages: []const u8, icu_runs: []const u8, icu_languages: []const u8, module_texts: []const u8,
    entry_point_needs: []const u8, function_groups: []const u8, group_functions: []const u8,
}

struct Context { sections: Sections, base_address: u64, sets: []const FeatureSet, languages: []const IcuLanguage }

struct Tiling {
    remaining: []const u8, record_bytes: usize, next_record: u64,
    static fn init(records: []const u8, record_bytes: usize): Tiling {
        return Tiling{ remaining: records, record_bytes: record_bytes, next_record: 0 };
    }
    fn take(*_, first_record: u32, record_count: u32): ([]const u8)? {
        if (@as(u64, first_record) != _.next_record) return null;
        const mul = @mulWithOverflow(@as(u64, record_count), @as(u64, _.record_bytes));
        if (mul[1] != 0 || mul[0] > @as(u64, std.math.maxInt(usize))) return null;
        const tile_bytes: usize = @intCast(mul[0]);
        if (tile_bytes > _.remaining.len) return null;
        const tile = _.remaining[0..tile_bytes];
        _.remaining = _.remaining[tile_bytes..];
        _.next_record += @as(u64, record_count);
        return tile;
    }
    fn isComplete(): bool { return _.remaining.len == 0; }
}

fn readU16(bytes: []const u8, offset: usize): u16 { return std.mem.readInt(u16, bytes[offset..offset + 2][0..2], .little); }
pub fn readU32(bytes: []const u8, offset: usize): u32 { return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little); }
fn readU64(bytes: []const u8, offset: usize): u64 { return std.mem.readInt(u64, bytes[offset..offset + 8][0..8], .little); }

fn readFlag(value: u32): bool? {
    if (value == 0) return false;
    if (value == 1) return true;
    return null;
}

struct RemovalMethods { can_be_cut: bool, can_be_filled: bool }

fn readRemovalMethods(value: u8): RemovalMethods? {
    if (value == FILL_ONLY) return RemovalMethods{ can_be_cut: false, can_be_filled: true };
    if (value == CUT_OR_FILL) return RemovalMethods{ can_be_cut: true, can_be_filled: true };
    if (value == CUT_ONLY) return RemovalMethods{ can_be_cut: true, can_be_filled: false };
    return null;
}

fn readSetIndex(index: u16, set_count: usize): SetIndex? {
    if (@as(usize, index) < set_count) return SetIndex{ value: index };
    return null;
}

fn isAsciiLower(b: u8): bool { return b >= 'a' && b <= 'z'; }

fn readLanguageName(record: []const u8): ([4]u8)? {
    const b0 = record[0]; const b1 = record[1]; const b2 = record[2]; const b3 = record[3];
    if (isAsciiLower(b0) && isAsciiLower(b1) && (isAsciiLower(b2) || b2 == 0) && b3 == 0) {
        return [ b0, b1, b2, b3 ];
    }
    return null;
}

fn readAddressRange(base_address: u64, record: []const u8, previous: AddressRange?): AddressRange? {
    const size = readU32(record, 4);
    if (size == 0) return null;
    const start_ov = @addWithOverflow(base_address, @as(u64, readU32(record, 0)));
    if (start_ov[1] != 0) return null;
    const end_ov = @addWithOverflow(start_ov[0], @as(u64, size));
    if (end_ov[1] != 0) return null;
    if (prev := previous) { if (start_ov[0] < prev.end) return null; }
    return AddressRange{ start: start_ov[0], end: end_ov[0] };
}

union(enum) HeaderResult { Ok: []const u8, Err: TableError }

fn checkHeader(section: []const u8): HeaderResult {
    const zero_magic: [8]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0 ];
    if (section.len < MINIMUM_SECTION_BYTES || std.mem.eql(u8, section[0..MAGIC_BYTES], &zero_magic)) {
        return HeaderResult{ Err: .Empty };
    }
    if (std.mem.eql(u8, section[0..MAGIC_BYTES], &TRIMMED_MAGIC)) return HeaderResult{ Err: .AlreadyTrimmed };
    if (!std.mem.eql(u8, section[0..MAGIC_BYTES], &TABLE_MAGIC)) return HeaderResult{ Err: TableError{ Malformed: .Magic } };
    if (readU32(section, VERSION_OFFSET) != TABLE_VERSION) return HeaderResult{ Err: .UnsupportedVersion };
    const byte_length: usize = @as(usize, readU32(section, BYTE_LENGTH_OFFSET));
    if (byte_length < TABLE_HEADER_BYTES || byte_length > section.len) return HeaderResult{ Err: TableError{ Malformed: .Length } };
    const table = section[0..byte_length];
    const trailing = section[byte_length..];
    if (readU64(table, FEATURES_HASH_OFFSET) != FEATURES_HASH) return HeaderResult{ Err: .FeatureListMismatch };
    for (b of trailing) { if (b != 0) return HeaderResult{ Err: TableError{ Malformed: .TrailingBytes } }; }
    return HeaderResult{ Ok: table };
}

struct Directory {
    table: []const u8,
    entry_index: usize,
    previous_end: u64,

    static fn init(table: []const u8): Directory {
        return Directory{ table: table, entry_index: 0, previous_end: @as(u64, TABLE_HEADER_BYTES) };
    }

    fn nextSection(*_, record_bytes: usize): ([]const u8)? {
        if (_.entry_index >= SECTION_COUNT) return null;
        const entry_off = DIRECTORY_OFFSET + _.entry_index * DIRECTORY_ENTRY_BYTES;
        _.entry_index += 1;
        const offset = @as(u64, readU32(_.table, entry_off));
        const count = @as(u64, readU32(_.table, entry_off + 4));
        const prod = @mulWithOverflow(count, @as(u64, record_bytes));
        if (prod[1] != 0) return null;
        const end_ov = @addWithOverflow(offset, prod[0]);
        if (end_ov[1] != 0) return null;
        const end = end_ov[0];
        if (offset % SECTION_ALIGNMENT != 0 || offset < _.previous_end || end > @as(u64, _.table.len)) return null;
        _.previous_end = end;
        return _.table[@intCast(offset)..@intCast(end)];
    }
}

fn parseSections(table: []const u8): Sections? {
    let dir = Directory.init(table);
    return Sections{
        edges: dir.nextSection(EDGE_RECORD_BYTES) ?? return null,
        feature_sets: dir.nextSection(FEATURE_SET_RECORD_BYTES) ?? return null,
        set_members: dir.nextSection(SET_MEMBER_RECORD_BYTES) ?? return null,
        ranges: dir.nextSection(RANGE_RECORD_BYTES) ?? return null,
        icu_packages: dir.nextSection(ICU_PACKAGE_RECORD_BYTES) ?? return null,
        icu_runs: dir.nextSection(ICU_RUN_RECORD_BYTES) ?? return null,
        icu_languages: dir.nextSection(ICU_LANGUAGE_RECORD_BYTES) ?? return null,
        module_texts: dir.nextSection(MODULE_TEXT_RECORD_BYTES) ?? return null,
        entry_point_needs: dir.nextSection(ENTRY_POINT_NEEDS_RECORD_BYTES) ?? return null,
        function_groups: dir.nextSection(FUNCTION_GROUP_RECORD_BYTES) ?? return null,
        group_functions: dir.nextSection(GROUP_FUNCTION_RECORD_BYTES) ?? return null,
    };
}

// --- `may_follow` validation rules ---

fn edgeMayFollow(edge: FeatureEdge, previous: FeatureEdge?): bool {
    if (edge.source == edge.target) return false;
    if (prev := previous) {
        if (prev.source > edge.source) return false;
        if (prev.source == edge.source && prev.target >= edge.target) return false;
    }
    return edge.is_followed || edge.strength != .Reference;
}

fn compareBytes4(a: [4]u8, b: [4]u8): i32 {
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    return 0;
}

fn icuLanguageMayFollow(lang: IcuLanguage, previous: IcuLanguage?): bool {
    if (prev := previous) { if (compareBytes4(prev.name, lang.name) >= 0) return false; }
    return @as(u32, lang.group.value) < LOCALE_GROUP_LIMIT;
}

fn icuItemRunMayFollow(run: IcuItemRun, previous: IcuItemRun?, languages: []const IcuLanguage): bool {
    let prev_end: u64 = 0;
    if (prev := previous) { prev_end = @as(u64, prev.first_item) + @as(u64, prev.item_count); }
    if (@as(u64, run.first_item) < prev_end || run.item_count == 0) return false;
    if (grp := run.locale_group) {
        for (lang of languages) { if (lang.group.value == grp.value) return true; }
        return false;
    }
    return true;
}

fn entryPointNeedsMayFollow(item: EntryPointNeeds): bool { return item.always != null || item.sometimes != null; }

fn areSomeOfSet(readers: SetIndex, set: SetIndex, sets: []const FeatureSet): bool {
    return readers.value != set.value && sets[@as(usize, readers.value)].isSubsetOf(sets[@as(usize, set.value)]);
}

fn moduleTextMayFollow(mt: ModuleText, sets: []const FeatureSet): bool {
    if (readers := mt.readers) return areSomeOfSet(readers, mt.set, sets);
    return true;
}

// --- Section decoders ---

struct SetMembersPair {
    set: FeatureSet,
    groups: OwnedVec<u16>,
    ~init() { _.groups.~init(); }
}

fn parseSetMembers(members: []const u8, group_count: usize): SetMembersPair? {
    let set = FeatureSet.empty();
    let groups = OwnedVec<u16>.init();
    let has_prev = false;
    let prev_idx: u16 = 0;
    let off: usize = 0;
    while (off + SET_MEMBER_RECORD_BYTES <= members.len) : (off += SET_MEMBER_RECORD_BYTES) {
        const index = readU16(members, off);
        if (has_prev && prev_idx >= index) return null;
        const limit: u16 = @intCast(FEATURE_INDEX_LIMIT);
        if (index < limit) {
            const feat = Feature.fromIndex(index) ?? return null;
            set.insert(feat);
        } else {
            const grp = index - limit;
            if (@as(usize, grp) < group_count) { groups.push(grp); } else return null;
        }
        prev_idx = index;
        has_prev = true;
    }
    return SetMembersPair{ set: set, groups: move groups };
}

fn parseFunctionGroups(sections: Sections): OwnedRaiiVec<U32Vec>? {
    let functions = Tiling.init(sections.group_functions, GROUP_FUNCTION_RECORD_BYTES);
    let parsed = OwnedRaiiVec<U32Vec>.init();
    let off: usize = 0;
    while (off + FUNCTION_GROUP_RECORD_BYTES <= sections.function_groups.len) : (off += FUNCTION_GROUP_RECORD_BYTES) {
        const tile = functions.take(readU32(sections.function_groups, off), readU32(sections.function_groups, off + 4)) ?? return null;
        if (tile.len == 0) return null;
        let builtins = U32Vec.init();
        let boff: usize = 0;
        while (boff + GROUP_FUNCTION_RECORD_BYTES <= tile.len) : (boff += GROUP_FUNCTION_RECORD_BYTES) {
            builtins.push(readU32(tile, boff));
        }
        parsed.push(move builtins);
    }
    if (!functions.isComplete()) return null;
    return move parsed;
}

fn sliceLexLessThan(ctx: void, lhs: []const u8, rhs: []const u8): bool { * = ctx; return std.mem.order(u8, lhs, rhs) == .lt; }
struct ParsedFeatureSets { sets: OwnedVec<FeatureSet>, in_sets: OwnedRaiiVec<U16Vec>, ~init() { _.sets.~init(); _.in_sets.~init(); } }

fn parseFeatureSets(sections: Sections, group_count: usize): ParsedFeatureSets? {
    const set_count = sections.feature_sets.len / FEATURE_SET_RECORD_BYTES;
    if (set_count > MAX_FEATURE_SETS) return null;
    let members = Tiling.init(sections.set_members, SET_MEMBER_RECORD_BYTES);
    let member_lists = OwnedVec<[]const u8>.init();
    let sets = OwnedVec<FeatureSet>.init();
    let groups_in_sets = OwnedRaiiVec<U16Vec>.init();
    let off: usize = 0;
    while (off + FEATURE_SET_RECORD_BYTES <= sections.feature_sets.len) : (off += FEATURE_SET_RECORD_BYTES) {
        const mlist = members.take(readU32(sections.feature_sets, off), readU32(sections.feature_sets, off + 4)) ?? return null;
        if (mlist.len == 0) return null;
        let pair = parseSetMembers(mlist, group_count) ?? return null;
        const { set, move groups } = move pair;
        sets.push(set);
        groups_in_sets.push(move groups);
        member_lists.push(mlist);
    }
    let ml_slice = member_lists.asMutSlice();
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, ml_slice, empty_ctx, sliceLexLessThan);
    let i: usize = 1;
    while (i < ml_slice.len) : (i += 1) {
        if (std.mem.order(u8, ml_slice[i - 1], ml_slice[i]) != .lt) return null;
    }
    if (!members.isComplete()) return null;
    return ParsedFeatureSets{ sets: move sets, in_sets: move groups_in_sets };
}

fn parseIcuLanguages(records: []const u8): OwnedVec<IcuLanguage>? {
    let parsed = OwnedVec<IcuLanguage>.init();
    let off: usize = 0;
    while (off + ICU_LANGUAGE_RECORD_BYTES <= records.len) : (off += ICU_LANGUAGE_RECORD_BYTES) {
        const rec = records[off..off + ICU_LANGUAGE_RECORD_BYTES];
        if (rec[6] != 0 || rec[7] != 0) return null;
        const lang_name = readLanguageName(rec[0..4]) ?? return null;
        const val = IcuLanguage{ name: lang_name, group: LocaleGroup{ value: readU16(rec, 4) } };
        const prev: IcuLanguage? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1] else null;
        if (!icuLanguageMayFollow(val, prev)) return null;
        parsed.push(val);
    }
    return move parsed;
}

fn parseEdges(records: []const u8): OwnedVec<FeatureEdge>? {
    let parsed = OwnedVec<FeatureEdge>.init();
    let off: usize = 0;
    while (off + EDGE_RECORD_BYTES <= records.len) : (off += EDGE_RECORD_BYTES) {
        const rec = records[off..off + EDGE_RECORD_BYTES];
        const src = Feature.fromIndex(readU16(rec, 0)) ?? return null;
        const dst = Feature.fromIndex(readU16(rec, 2)) ?? return null;
        const strength = EdgeStrength.fromByte(rec[4]) ?? return null;
        const followed = readFlag(@as(u32, rec[5])) ?? return null;
        const val = FeatureEdge{ source: src.index(), target: dst.index(), strength: strength, is_followed: followed };
        const prev: FeatureEdge? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1] else null;
        if (!edgeMayFollow(val, prev)) return null;
        parsed.push(val);
    }
    return move parsed;
}

fn parseRanges(records: []const u8, ctx: Context): OwnedVec<RemovableRange>? {
    let parsed = OwnedVec<RemovableRange>.init();
    let off: usize = 0;
    while (off + RANGE_RECORD_BYTES <= records.len) : (off += RANGE_RECORD_BYTES) {
        const rec = records[off..off + RANGE_RECORD_BYTES];
        const prev: AddressRange? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1].range else null;
        const range = readAddressRange(ctx.base_address, rec[0..8], prev) ?? return null;
        const set = readSetIndex(readU16(rec, 8), ctx.sets.len) ?? return null;
        const is_code = readFlag(@as(u32, rec[10])) ?? return null;
        const methods = readRemovalMethods(rec[11]) ?? return null;
        parsed.push(RemovableRange{
            range: range, set: set, is_code: is_code,
            can_be_cut: methods.can_be_cut, can_be_filled: methods.can_be_filled,
        });
    }
    return move parsed;
}

fn parseIcuRuns(records: []const u8, ctx: Context): OwnedVec<IcuItemRun>? {
    let parsed = OwnedVec<IcuItemRun>.init();
    let off: usize = 0;
    while (off + ICU_RUN_RECORD_BYTES <= records.len) : (off += ICU_RUN_RECORD_BYTES) {
        const rec = records[off..off + ICU_RUN_RECORD_BYTES];
        const set = readSetIndex(readU16(rec, 8), ctx.sets.len) ?? return null;
        const raw_grp = readU16(rec, 10);
        const opt_grp: LocaleGroup? = if (raw_grp > 0) LocaleGroup{ value: raw_grp - 1 } else null;
        const val = IcuItemRun{ first_item: readU32(rec, 0), item_count: readU32(rec, 4), set: set, locale_group: opt_grp };
        const prev: IcuItemRun? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1] else null;
        if (!icuItemRunMayFollow(val, prev, ctx.languages)) return null;
        parsed.push(val);
    }
    return move parsed;
}

fn parseIcuPackages(records: []const u8, ctx: Context): OwnedRaiiVec<IcuPackage>? {
    let parsed = OwnedRaiiVec<IcuPackage>.init();
    let tiles = Tiling.init(ctx.sections.icu_runs, ICU_RUN_RECORD_BYTES);
    let off: usize = 0;
    while (off + ICU_PACKAGE_RECORD_BYTES <= records.len) : (off += ICU_PACKAGE_RECORD_BYTES) {
        const rec = records[off..off + ICU_PACKAGE_RECORD_BYTES];
        const prev: AddressRange? = if (parsed.len() > 0) parsed.slice()[parsed.len() - 1].range else null;
        const range = readAddressRange(ctx.base_address, rec[0..8], prev) ?? return null;
        const tile = tiles.take(readU32(rec, 8), readU32(rec, 12)) ?? return null;
        let runs = parseIcuRuns(tile, ctx) ?? return null;
        parsed.push(IcuPackage{ range: range, runs: move runs });
    }
    if (!tiles.isComplete()) return null;
    return move parsed;
}

fn readOptionalSet(raw: u16, set_count: usize): (SetIndex?)? {
    if (raw == 0) return @as(SetIndex?, null);
    const idx = readSetIndex(raw - 1, set_count) ?? return null;
    return @as(SetIndex?, idx);
}

fn u16LessThan(ctx: void, lhs: u16, rhs: u16): bool { * = ctx; return lhs < rhs; }

fn haveDistinctModules(texts: []const ModuleText): bool {
    let modules = OwnedVec<u16>.init();
    for (mt of texts) { modules.push(mt.module); }
    let slice = modules.asMutSlice();
    const empty_ctx: void = undefined;
    std.mem.sort(u16, slice, empty_ctx, u16LessThan);
    let i: usize = 1;
    while (i < slice.len) : (i += 1) { if (slice[i - 1] >= slice[i]) return false; }
    return true;
}

fn parseModuleTexts(records: []const u8, ctx: Context): OwnedVec<ModuleText>? {
    let parsed = OwnedVec<ModuleText>.init();
    let off: usize = 0;
    while (off + MODULE_TEXT_RECORD_BYTES <= records.len) : (off += MODULE_TEXT_RECORD_BYTES) {
        const rec = records[off..off + MODULE_TEXT_RECORD_BYTES];
        if (rec[15] != 0) return null;
        const prev: AddressRange? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1].range else null;
        const range = readAddressRange(ctx.base_address, rec[0..8], prev) ?? return null;
        const set = readSetIndex(readU16(rec, 10), ctx.sets.len) ?? return null;
        const readers = readOptionalSet(readU16(rec, 12), ctx.sets.len) ?? return null;
        const methods = readRemovalMethods(rec[14]) ?? return null;
        const val = ModuleText{
            range: range, module: readU16(rec, 8), set: set, readers: readers,
            can_be_cut: methods.can_be_cut, can_be_filled: methods.can_be_filled,
        };
        if (!moduleTextMayFollow(val, ctx.sets)) return null;
        parsed.push(val);
    }
    return move parsed;
}

fn parseEntryPointNeeds(records: []const u8, ctx: Context): OwnedVec<EntryPointNeeds>? {
    let parsed = OwnedVec<EntryPointNeeds>.init();
    let off: usize = 0;
    while (off + ENTRY_POINT_NEEDS_RECORD_BYTES <= records.len) : (off += ENTRY_POINT_NEEDS_RECORD_BYTES) {
        const rec = records[off..off + ENTRY_POINT_NEEDS_RECORD_BYTES];
        if (rec[14] != 0 || rec[15] != 0) return null;
        const prev: AddressRange? = if (parsed.len() > 0) parsed.asSlice()[parsed.len() - 1].range else null;
        const range = readAddressRange(ctx.base_address, rec[0..8], prev) ?? return null;
        const own_set = readSetIndex(readU16(rec, 8), ctx.sets.len) ?? return null;
        const always_set = readOptionalSet(readU16(rec, 10), ctx.sets.len) ?? return null;
        const sometimes_set = readOptionalSet(readU16(rec, 12), ctx.sets.len) ?? return null;
        const val = EntryPointNeeds{ range: range, @"own": own_set, always: always_set, sometimes: sometimes_set };
        if (!entryPointNeedsMayFollow(val)) return null;
        parsed.push(val);
    }
    return move parsed;
}

pub fn parseTrimTable(section: []const u8): ParseTableResult {
    const table: []const u8 = switch (checkHeader(section)) {
        .Ok t => t,
        .Err e => return ParseTableResult{ Err: e },
    };
    const sections = parseSections(table) ?? return ParseTableResult{ Err: TableError{ Malformed: .Directory } };
    let builtins = parseFunctionGroups(sections) ?? return ParseTableResult{ Err: TableError{ Malformed: .FunctionGroups } };
    let parsed_sets = parseFeatureSets(sections, builtins.len()) ?? return ParseTableResult{ Err: TableError{ Malformed: .FeatureSets } };
    const { move sets, move in_sets } = move parsed_sets;

    let icu_languages = parseIcuLanguages(sections.icu_languages) ?? return ParseTableResult{ Err: TableError{ Malformed: .IcuLanguages } };
    const base_address = readU64(table, BASE_ADDRESS_OFFSET);
    const ctx = Context{
        sections: sections, base_address: base_address,
        sets: sets.asSlice(), languages: icu_languages.asSlice(),
    };

    let raw_edges = parseEdges(sections.edges) ?? return ParseTableResult{ Err: TableError{ Malformed: .Edges } };
    let edges = FeatureEdges.new(move raw_edges);
    let ranges = parseRanges(sections.ranges, ctx) ?? return ParseTableResult{ Err: TableError{ Malformed: .Ranges } };
    let icu_packages = parseIcuPackages(sections.icu_packages, ctx) ?? return ParseTableResult{ Err: TableError{ Malformed: .IcuPackages } };
    let module_texts = parseModuleTexts(sections.module_texts, ctx) ?? return ParseTableResult{ Err: TableError{ Malformed: .ModuleTexts } };
    if (!haveDistinctModules(module_texts.asSlice())) {
        return ParseTableResult{ Err: TableError{ Malformed: .ModuleTexts } };
    }
    let entry_point_needs = parseEntryPointNeeds(sections.entry_point_needs, ctx) ?? return ParseTableResult{ Err: TableError{ Malformed: .EntryPointNeeds } };

    return ParseTableResult{
        Ok: TrimTable{
            features_hash: readU64(table, FEATURES_HASH_OFFSET), base_address: base_address,
            edges: move edges, sets: move sets, ranges: move ranges,
            icu_packages: move icu_packages, icu_languages: move icu_languages,
            module_texts: move module_texts, entry_point_needs: move entry_point_needs,
            functions: FunctionGroups{ builtins: move builtins, in_sets: move in_sets },
        },
    };
}

fn convertSectionError(e: SectionErr): TrimError {
    if (e == error.MissingSection) return TrimError.fromUnsupported(.NoTrimTable);
    return TrimError.fromUnsupported(.UnrecognizedExecutable);
}

fn convertTableError(e: TableError): TrimError {
    return switch (e) {
        .Empty => TrimError.fromUnsupported(.NoTrimTable),
        .AlreadyTrimmed => TrimError.fromUnsupported(.AlreadyTrimmed),
        .UnsupportedVersion, .FeatureListMismatch => TrimError.fromUnsupported(.FeatureListMismatch),
        .Malformed => TrimError.fromInternal(.MalformedTable),
    };
}

pub fn readTrimTable(executable: *SectionImage): ReadTableResult {
    const location = section_mod.findKnownSection(executable, KnownSection.TrimTable) catch e => {
        return ReadTableResult{ Err: convertSectionError(e) };
    };
    const end_ov = @addWithOverflow(location.file_offset, location.size);
    if (location.size > MAX_TABLE_BYTES || end_ov[1] != 0 || end_ov[0] > @as(u64, executable.len)) {
        return ReadTableResult{ Err: TrimError.fromInternal(.MalformedTable) };
    }
    const section_buf = executable.readBytes(@intCast(location.file_offset), @intCast(location.size)) catch {
        return ReadTableResult{ Err: TrimError.fromInternal(.MalformedTable) };
    };
    let parsed = parseTrimTable(section_buf.slice());
    switch (parsed) {
        .Ok => {
            const { move Ok } = move parsed;
            return ReadTableResult{ Ok: move Ok };
        },
        .Err te => return ReadTableResult{ Err: convertTableError(te) },
    }
}

fn rangeLargestFirst(ctx: void, lhs: RemovedRange, rhs: RemovedRange): bool {
    * = ctx;
    if (lhs.size != rhs.size) return lhs.size > rhs.size;
    return lhs.start < rhs.start;
}

fn rangeStartAsc(ctx: void, lhs: RemovedRange, rhs: RemovedRange): bool { * = ctx; return lhs.start < rhs.start; }
fn pushSlice(out: *OwnedVec<u8>, bytes: []const u8) { for (b of bytes) { out.push(b); } }

fn encodeHeaderAndRecords(ranges: []const RemovedRange): OwnedVec<u8> {
    let bytes = OwnedVec<u8>.init();
    pushSlice(bytes, &TRIMMED_MAGIC);
    const ver_le = std.mem.toBytes(std.mem.nativeToLittle(u32, TABLE_VERSION));
    pushSlice(bytes, &ver_le);
    const count_le = std.mem.toBytes(std.mem.nativeToLittle(u32, @intCast(ranges.len)));
    pushSlice(bytes, &count_le);
    const zero_u16: [2]u8 = [ 0, 0 ];
    for (r of ranges) {
        const start_le = std.mem.toBytes(std.mem.nativeToLittle(i64, r.start));
        const size_le = std.mem.toBytes(std.mem.nativeToLittle(u32, r.size));
        const feat_le = std.mem.toBytes(std.mem.nativeToLittle(u16, r.feature));
        pushSlice(bytes, &start_le);
        pushSlice(bytes, &size_le);
        pushSlice(bytes, &feat_le);
        pushSlice(bytes, &zero_u16);
    }
    return move bytes;
}

pub fn encodeRemovedRanges(ranges: []const RemovedRange, capacity: usize): EncodedRemovedRanges {
    const avail: usize = if (capacity > REMOVED_RANGES_HEADER_BYTES) capacity - REMOVED_RANGES_HEADER_BYTES else 0;
    const room_cap = avail / @sizeOf(RemovedRange);
    const limit: usize = @min(room_cap, @as(usize, MAX_REMOVED_RANGES));

    let retained_buf = OwnedVec<RemovedRange>.init();
    const retained: []const RemovedRange = if (ranges.len <= limit) ranges else blk: {
        for (r of ranges) { retained_buf.push(r); }
        let slice = retained_buf.asMutSlice();
        const empty_ctx: void = undefined;
        std.mem.sort(RemovedRange, slice, empty_ctx, rangeLargestFirst);
        retained_buf.truncate(limit);
        std.mem.sort(RemovedRange, retained_buf.asMutSlice(), empty_ctx, rangeStartAsc);
        break :blk retained_buf.asSlice();
    };

    let bytes = if (capacity < REMOVED_RANGES_HEADER_BYTES) OwnedVec<u8>.init() else encodeHeaderAndRecords(retained);
    const dropped_usize = ranges.len - retained.len;
    const dropped: u32 = if (dropped_usize > std.math.maxInt(u32)) std.math.maxInt(u32) else @intCast(dropped_usize);
    return EncodedRemovedRanges{ bytes: move bytes, count: @intCast(retained.len), dropped: dropped };
}
