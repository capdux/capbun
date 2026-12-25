// Source: bun-v1.5.0 src/trim/plan.rs | Eco: decouple
//! Executable trim planning engine: validates template invariants, resolves wanted ICU locales,
//! plans removable code/data/module-text ranges, detects refused entry points, and merges ICU runs.

import decide_mod from "./decide.cp";
import edges_mod from "./edges.cp";
import cut_model from "../exe_format/cut_model.cp";
import section_mod from "../exe_format/section.cp";

pub const Feature = decide_mod.Feature;
pub const TrimFeature = decide_mod.TrimFeature;
pub const FeatureSet = decide_mod.FeatureSet;
pub const Removal = decide_mod.Removal;
pub const RuntimeRequirement = decide_mod.RuntimeRequirement;
pub const OptionRequirement = decide_mod.OptionRequirement;
pub const UsedFeatures = decide_mod.UsedFeatures;
pub const UsedLocales = decide_mod.UsedLocales;
pub const ExecutableSettings = decide_mod.ExecutableSettings;
pub const TrimRequest = decide_mod.TrimRequest;
pub const TrimInput = decide_mod.TrimInput;
pub const RetainReason = decide_mod.RetainReason;
pub const Decision = decide_mod.Decision;
pub const UnseenCodeCause = decide_mod.UnseenCodeCause;
pub const UnseenCode = decide_mod.UnseenCode;
pub const OwnedBytes = decide_mod.OwnedBytes;
pub const OwnedBytesVec = decide_mod.OwnedBytesVec;
pub const ALL_FEATURES = decide_mod.ALL_FEATURES;
pub const ALL_UNSEEN_CODE_CAUSES = decide_mod.ALL_UNSEEN_CODE_CAUSES;
pub const CREATES_REALMS = decide_mod.CREATES_REALMS;
pub const STARTS_WORKERS = decide_mod.STARTS_WORKERS;
pub const decide = decide_mod.decide;
pub const featuresRunningUncompiledCode = decide_mod.featuresRunningUncompiledCode;

pub const EdgeStrength = edges_mod.EdgeStrength;
pub const FeatureEdge = edges_mod.FeatureEdge;
pub const BuiltinNeed = edges_mod.BuiltinNeed;
pub const FeatureEdges = edges_mod.FeatureEdges;
pub const OwnedVec = edges_mod.OwnedVec;
pub const EdgeVec = edges_mod.EdgeVec;
pub const NeedVec = edges_mod.NeedVec;

pub const AddressRange = cut_model.AddressRange;
pub const Contents = cut_model.Contents;
pub const KnownSection = section_mod.KnownSection;
pub const SectionImage = section_mod.SectionImage;
pub const SectionLocation = section_mod.SectionLocation;
pub const findKnownSection = section_mod.findKnownSection;

/// ABI constants aligned with `RemovableFeatureState` in `removable_features/state.cp`.
const REMOVABLE_FEATURE_STATE_SIZE: usize = 536;
const REMOVABLE_FEATURE_STATE_REMOVAL_OFFSET: usize = 24;
const TRIM_TABLE_MAGIC: [8]u8 = ['B', 'U', 'N', 'T', 'R', 'I', 'M', 1];
pub const FEATURES_HASH: u64 = 0x5452_494d_4645_4154;

/// Planning error set returned by `plan`, `readRemovedFeatures`, and `readFeatureEdges`.
pub err PlanErr {
    MissingFromTemplate,
    TemplateWithoutProgramFeature,
    UnknownLocale,
    NoTrimTable,
    MalformedTable,
}

pub struct SetIndex { value: u16, fn eql(other: SetIndex): bool { return _.value == other.value; } }
pub struct LocaleGroup { value: u16, fn eql(other: LocaleGroup): bool { return _.value == other.value; } }
pub struct IcuLanguage { name: [4]u8, group: LocaleGroup }
pub struct IcuItemRun { first_item: u32, item_count: u32, set: SetIndex, locale_group: LocaleGroup? }

pub struct IcuPackage {
    range: AddressRange,
    runs: OwnedVec<IcuItemRun>,
    static fn init(range: AddressRange, move runs: OwnedVec<IcuItemRun>): IcuPackage {
        return IcuPackage{ range: range, runs: move runs };
    }
}

/// RAII growable list of `IcuPackage` with cascading destruction.
pub struct IcuPackageVec {
    ptr: ([*]IcuPackage!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): IcuPackageVec { return IcuPackageVec{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const IcuPackage {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move item: IcuPackage) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(IcuPackage, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old_ptr := _.ptr) { @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]); std.heap.c_allocator.free(old_ptr[0.._.cap_val]); } }
                _.ptr = new_mem.ptr; _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].runs.~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct RemovableRange { range: AddressRange, set: SetIndex, is_code: bool, can_be_cut: bool, can_be_filled: bool }
pub struct ModuleText { range: AddressRange, module: u16, set: SetIndex, readers: SetIndex?, can_be_cut: bool, can_be_filled: bool }
pub struct EntryPointNeeds { range: AddressRange, own: SetIndex, always: SetIndex?, sometimes: SetIndex? }

pub type U32Vec = OwnedVec<u32>;
pub type U16Vec = OwnedVec<u16>;

/// RAII list of `U32Vec` for `FunctionGroups.builtins`.
pub struct U32VecList {
    ptr: ([*]U32Vec!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): U32VecList { return U32VecList{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const U32Vec {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move item: U32Vec) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(U32Vec, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old_ptr := _.ptr) { @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]); std.heap.c_allocator.free(old_ptr[0.._.cap_val]); } }
                _.ptr = new_mem.ptr; _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

/// RAII list of `U16Vec` for `FunctionGroups.in_sets`.
pub struct U16VecList {
    ptr: ([*]U16Vec!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): U16VecList { return U16VecList{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const U16Vec {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move item: U16Vec) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(U16Vec, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old_ptr := _.ptr) { @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]); std.heap.c_allocator.free(old_ptr[0.._.cap_val]); } }
                _.ptr = new_mem.ptr; _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct FunctionGroups {
    builtins: U32VecList = U32VecList.init(),
    in_sets: U16VecList = U16VecList.init(),

    static fn default(): FunctionGroups { return FunctionGroups{}; }
}

fn containsSortedU32(sorted: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

pub struct TrimTable {
    features_hash: u64 = FEATURES_HASH,
    base_address: u64 = 0,
    edges: FeatureEdges = FeatureEdges.empty(),
    sets: OwnedVec<FeatureSet> = OwnedVec<FeatureSet>.init(),
    ranges: OwnedVec<RemovableRange> = OwnedVec<RemovableRange>.init(),
    icu_packages: IcuPackageVec = IcuPackageVec.init(),
    icu_languages: OwnedVec<IcuLanguage> = OwnedVec<IcuLanguage>.init(),
    module_texts: OwnedVec<ModuleText> = OwnedVec<ModuleText>.init(),
    entry_point_needs: OwnedVec<EntryPointNeeds> = OwnedVec<EntryPointNeeds>.init(),
    functions: FunctionGroups = FunctionGroups.default(),

    fn removedSets(removed: FeatureSet, used: UsedFeatures): OwnedVec<bool> {
        const are_functions_removed = removed.contains(.BuiltinFunctions);
        const used_builtins = used.builtin_functions.asSlice();
        let removed_groups = OwnedVec<bool>.init();
        const builtin_groups = _.functions.builtins.slice();
        let gi: usize = 0;
        while (gi < builtin_groups.len) : (gi += 1) {
            let group_removed = are_functions_removed;
            if (group_removed) {
                for (b of builtin_groups[gi].asSlice()) {
                    if (containsSortedU32(used_builtins, b)) {
                        group_removed = false;
                        break;
                    }
                }
            }
            removed_groups.push(group_removed);
        }

        let out = OwnedVec<bool>.init();
        const sets_slice = _.sets.asSlice();
        const in_sets_slice = _.functions.in_sets.slice();
        const rg_slice = removed_groups.asSlice();
        let si: usize = 0;
        while (si < sets_slice.len) : (si += 1) {
            let is_rem = sets_slice[si].isSubsetOf(removed);
            if (is_rem && si < in_sets_slice.len) {
                for (grp of in_sets_slice[si].asSlice()) {
                    const g_idx = @as(usize, grp);
                    if (g_idx < rg_slice.len && !rg_slice[g_idx]) {
                        is_rem = false;
                        break;
                    }
                }
            }
            out.push(is_rem);
        }
        return out;
    }
}

pub struct WantedLocaleGroups {
    keep_all: bool = true,
    groups: OwnedVec<LocaleGroup> = OwnedVec<LocaleGroup>.init(),

    static fn all(): WantedLocaleGroups {
        return WantedLocaleGroups{ keep_all: true, groups: OwnedVec<LocaleGroup>.init() };
    }

    static fn listed(move groups: OwnedVec<LocaleGroup>): WantedLocaleGroups {
        return WantedLocaleGroups{ keep_all: false, groups: move groups };
    }

    fn contains(group: LocaleGroup): bool {
        if (_.keep_all) return true;
        for (g of _.groups.asSlice()) {
            if (g.value == group.value) return true;
        }
        return false;
    }
}

fn asciiLower(c: u8): u8 {
    return if (c >= 'A' && c <= 'Z') c + 32 else c;
}

fn languageOf(tag: []const u8): ([4]u8)? {
    let end: usize = 0;
    while (end < tag.len && tag[end] != '-' && tag[end] != '_') : (end += 1) {}
    if (end < 2 || end > 4) return null;
    let out: [4]u8 = [0, 0, 0, 0];
    let i: usize = 0;
    while (i < end) : (i += 1) {
        const c = asciiLower(tag[i]);
        if (c < 'a' || c > 'z') return null;
        out[i] = c;
    }
    return out;
}

fn findGroup(languages: []const IcuLanguage, name: [4]u8): LocaleGroup? {
    for (lang of languages) {
        if (lang.name[0] == name[0] && lang.name[1] == name[1] &&
            lang.name[2] == name[2] && lang.name[3] == name[3])
        {
            return lang.group;
        }
    }
    return null;
}

fn findTagGroup(languages: []const IcuLanguage, tag: []const u8): LocaleGroup? {
    if (name := languageOf(tag)) return findGroup(languages, name);
    return null;
}

/// Resolves wanted ICU locale groups from `used_locales` and optional explicit `requested`.
pub fn resolveWantedGroups(
    used_locales: UsedLocales,
    has_requested: bool,
    requested: []const OwnedBytes,
    languages: []const IcuLanguage,
): WantedLocaleGroups!PlanErr {
    if (has_requested) {
        let groups = OwnedVec<LocaleGroup>.init();
        for (tag of requested) {
            if (grp := findTagGroup(languages, tag.slice())) {
                groups.push(grp);
            } else {
                return error.UnknownLocale;
            }
        }
        return WantedLocaleGroups.listed(move groups);
    }
    if (!used_locales.is_listed) return WantedLocaleGroups.all();
    let groups = OwnedVec<LocaleGroup>.init();
    for (tag of used_locales.listed.slice()) {
        if (grp := findTagGroup(languages, tag.slice())) {
            groups.push(grp);
        }
    }
    return WantedLocaleGroups.listed(move groups);
}

pub struct PlannedRange {
    range: AddressRange,
    contents: Contents,
    can_be_cut: bool,
    can_be_filled: bool,
    named_feature: Feature,

    fn eql(other: PlannedRange): bool {
        return _.range.start == other.range.start && _.range.end == other.range.end &&
            _.contents == other.contents && _.can_be_cut == other.can_be_cut &&
            _.can_be_filled == other.can_be_filled && _.named_feature == other.named_feature;
    }
}

pub struct RefusedEntryPoint {
    range: AddressRange,
    named_feature: Feature,

    fn eql(other: RefusedEntryPoint): bool {
        return _.range.start == other.range.start && _.range.end == other.range.end &&
            _.named_feature == other.named_feature;
    }
}

pub union(enum) IcuRemovalReason {
    UnwantedLanguage,
    UnusedFeature: Feature,

    fn eql(other: IcuRemovalReason): bool {
        return switch (_) {
            .UnwantedLanguage => switch (other) { .UnwantedLanguage => true, else => false },
            .UnusedFeature a => switch (other) { .UnusedFeature b => a == b, else => false },
        };
    }
}

pub struct U32Range {
    start: u32,
    end: u32,

    fn eql(other: U32Range): bool { return _.start == other.start && _.end == other.end; }
}

pub struct RemovedIcuItems {
    items: U32Range,
    reason: IcuRemovalReason,

    fn eql(other: RemovedIcuItems): bool {
        return _.items.eql(other.items) && _.reason.eql(other.reason);
    }
}

pub struct PlannedIcuPackage {
    range: AddressRange,
    removed_items: OwnedVec<RemovedIcuItems>,

    fn eql(other: PlannedIcuPackage): bool {
        if (_.range.start != other.range.start || _.range.end != other.range.end) return false;
        const a = _.removed_items.asSlice();
        const b = other.removed_items.asSlice();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) {
            if (!a[i].eql(b[i])) return false;
        }
        return true;
    }
}

/// RAII growable list of `PlannedIcuPackage` with cascading destruction.
pub struct PlannedIcuPackageVec {
    ptr: ([*]PlannedIcuPackage!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PlannedIcuPackageVec { return PlannedIcuPackageVec{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const PlannedIcuPackage {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn push(*_, move item: PlannedIcuPackage) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(PlannedIcuPackage, new_cap) catch @panic("OOM");
                if (_.len_val > 0) { if (old_ptr := _.ptr) { @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]); std.heap.c_allocator.free(old_ptr[0.._.cap_val]); } }
                _.ptr = new_mem.ptr; _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].removed_items.~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub enum UnrequestedCutKind: u8 {
    Nothing = 0,
    Planned = 1,
    Unknown = 2,
}

pub struct TrimPlan {
    decision: Decision,
    ranges: OwnedVec<PlannedRange>,
    refused_entry_points: OwnedVec<RefusedEntryPoint>,
    icu_packages: PlannedIcuPackageVec,
    keeps_table: bool = false,
    unrequested: UnrequestedCutKind = .Nothing,

    static fn empty(): TrimPlan {
        return TrimPlan{
            decision: Decision.empty(),
            ranges: OwnedVec<PlannedRange>.init(),
            refused_entry_points: OwnedVec<RefusedEntryPoint>.init(),
            icu_packages: PlannedIcuPackageVec.init(),
            keeps_table: false,
            unrequested: .Nothing,
        };
    }

    fn setUnrequestedCut(*_, kind: UnrequestedCutKind) { _.unrequested = kind; }
    fn removalOf(feature: Feature): Removal { return _.decision.removalOf(feature); }
    fn removed(): FeatureSet { return _.decision.removed(); }
    fn isEmpty(): bool { return _.decision.unused.isEmpty() && _.icu_packages.isEmpty(); }
}

// ============================================================================
// Core Planning Logic (matching src/trim/plan.rs)
// ============================================================================

pub fn plan(input: TrimInput, executable: *SectionImage): TrimPlan!PlanErr {
    if (!input.removesAnything()) return TrimPlan.empty();
    const table = readTrimTable(executable)?;
    return planWithTable(input, executable, table);
}

fn pushU16LE(out: *OwnedVec<u8>, v: u16) { out.push(@truncate(v)); out.push(@truncate(v >> 8)); }
fn pushU32LE(out: *OwnedVec<u8>, v: u32) {
    out.push(@truncate(v)); out.push(@truncate(v >> 8));
    out.push(@truncate(v >> 16)); out.push(@truncate(v >> 24));
}
fn pushU64LE(out: *OwnedVec<u8>, v: u64) { pushU32LE(out, @truncate(v)); pushU32LE(out, @truncate(v >> 32)); }

/// Core planner operating on a decoded `TrimTable` and `executable` state section.
pub fn planWithTable(
    input: TrimInput,
    executable: *SectionImage,
    table: TrimTable,
): TrimPlan!PlanErr {
    const request = unsafe { input.request };
    const used = unsafe { input.used };
    const edges = edgesAndNeedsOfBuiltins(table);
    let decision = decide(input, edges);

    const already_removed = readRemovedFeatures(executable)?;
    let rem_iter = already_removed.iter();
    while (feature := rem_iter.next()) {
        if (!decision.unused.contains(feature)) return error.MissingFromTemplate;
    }

    const is_template = request.is_template;
    const outside_programs = Feature.allOutsideCompiledPrograms();
    if (is_template) {
        let unused_iter = decision.unused.iter();
        while (feature := unused_iter.next()) {
            if (!outside_programs.contains(feature)) return error.TemplateWithoutProgramFeature;
        }
    }

    // Unseen code can ask for any locale, and `--trim-without` alone does not look at the program.
    const follows_used_locales =
        request.removes_unused && !canRunUnseenCode(unsafe { used.* }, decision.requirements.slice());
    const unknown_locales = UsedLocales.unknown(null);
    const wanted = if (follows_used_locales)
        resolveWantedGroups(used.locales, request.has_locales, request.locales.slice(), table.icu_languages.asSlice())?
    else
        resolveWantedGroups(unknown_locales, request.has_locales, request.locales.slice(), table.icu_languages.asSlice())?;

    const runs_library_text = is_template ||
        canRunLibraryText(unsafe { used.* }, decision.requirements.slice()) ||
        canStartWorkerWithoutImage(unsafe { used.* }, decision);
    const removed_sets = table.removedSets(decision.removed(), unsafe { used.* });
    let planned = planTable(table, move decision, removed_sets.asSlice(), wanted, runs_library_text);
    planned.refused_entry_points = findRefusedEntryPoints(table, planned.decision, removed_sets.asSlice());
    if (!is_template) return planned;

    // The cut that follows edits each ICU package as a whole.
    planned.keeps_table = true;
    planned.icu_packages = PlannedIcuPackageVec.init();
    return planned;
}

/// What the cut that made a template took out of it.
fn readRemovedFeatures(executable: *SectionImage): FeatureSet!PlanErr {
    const loc = findKnownSection(executable, .RemovableFeatureState) catch return FeatureSet.EMPTY;
    let state_buf: [REMOVABLE_FEATURE_STATE_SIZE]u8 = std.mem.zeroes([REMOVABLE_FEATURE_STATE_SIZE]u8);
    if (loc.size < @as(u64, REMOVABLE_FEATURE_STATE_SIZE) ||
        !executable.read(@intCast(loc.file_offset), &state_buf))
    {
        return error.MalformedTable;
    }
    let removed = FeatureSet.EMPTY;
    for (feature of ALL_FEATURES) {
        const idx = REMOVABLE_FEATURE_STATE_REMOVAL_OFFSET + @as(usize, feature.index());
        if (idx < state_buf.len && state_buf[idx] != @intFromEnum(Removal.Present)) {
            removed.insert(feature);
        }
    }
    return removed;
}

fn runsUnseenCode(option: OptionRequirement): bool {
    return switch (option.requirement) {
        .WholeRuntime, .RuntimeCode => true,
        .Nothing, .Feature => false,
    };
}

pub fn canRunUnseenCode(used: UsedFeatures, requirements: []const OptionRequirement): bool {
    for (unseen of used.causes.asSlice()) {
        if (unseen.cause.letsUnseenCodeRun()) return true;
    }
    if (used.canStartWorkerFromUnseenCode()) return true;
    for (opt of requirements) {
        if (runsUnseenCode(opt)) return true;
    }
    return false;
}

// A realm that the program creates holds nothing compiled and runs built-in modules from source.
fn canRunLibraryText(used: UsedFeatures, requirements: []const OptionRequirement): bool {
    if (used.names(CREATES_REALMS)) return true;
    for (unseen of used.causes.asSlice()) {
        if (unseen.cause.admitsLibraryText()) return true;
    }
    for (opt of requirements) {
        if (runsUnseenCode(opt)) return true;
    }
    return false;
}

// A Worker that starts from a text that the build has not compiled gets a VM without the image.
fn canStartWorkerWithoutImage(used: UsedFeatures, decision: Decision): bool {
    const has_compiled_code_of_each = !used.starts_workers_from_unseen_code && used.causes.isEmpty();
    if (!used.uses(STARTS_WORKERS) || has_compiled_code_of_each) return false;
    const removed = decision.removed();
    let iter = featuresRunningUncompiledCode().iter();
    while (feature := iter.next()) {
        if (removed.contains(feature)) return false;
    }
    return true;
}

pub fn readFeatureEdges(executable: *SectionImage): FeatureEdges!PlanErr {
    const table = readTrimTable(executable)?;
    return edgesAndNeedsOfBuiltins(table);
}

fn builtinNeedLessThan(ctx: void, lhs: BuiltinNeed, rhs: BuiltinNeed): bool {
    * = ctx;
    if (lhs.owner != rhs.owner) return lhs.owner < rhs.owner;
    return lhs.needed < rhs.needed;
}

fn edgesAndNeedsOfBuiltins(table: TrimTable): FeatureEdges {
    let needs = NeedVec.init();
    const sets_slice = table.sets.asSlice();
    for (entry of table.entry_point_needs.asSlice()) {
        if (always := entry.always) {
            let own_iter = sets_slice[@as(usize, entry.own.value)].iter();
            while (own_feat := own_iter.next()) {
                let needed_iter = sets_slice[@as(usize, always.value)].iter();
                while (needed_feat := needed_iter.next()) {
                    needs.push(BuiltinNeed{ owner: own_feat.index(), needed: needed_feat.index() });
                }
            }
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(BuiltinNeed, needs.asMutSlice(), empty_ctx, builtinNeedLessThan);
    let mut_needs = needs.asMutSlice();
    if (mut_needs.len > 1) {
        let w: usize = 0;
        let r: usize = 1;
        while (r < mut_needs.len) : (r += 1) {
            if (mut_needs[r].owner != mut_needs[w].owner || mut_needs[r].needed != mut_needs[w].needed) {
                w += 1;
                mut_needs[w] = mut_needs[r];
            }
        }
        needs.truncate(w + 1);
    }
    let copied_edges = EdgeVec.init();
    for (edge of table.edges.asSlice()) copied_edges.push(edge);
    let rebuilt = FeatureEdges.new(move copied_edges);
    return rebuilt.withNeedsOfBuiltins(move needs);
}

pub fn planTable(
    table: TrimTable,
    move decision: Decision,
    removed_sets: []const bool,
    wanted: WantedLocaleGroups,
    runs_library_text: bool,
): TrimPlan {
    let ranges = OwnedVec<PlannedRange>.init();
    const sets_slice = table.sets.asSlice();
    for (r of table.ranges.asSlice()) {
        if (!isSetRemoved(removed_sets, r.set)) continue;
        if (named := findNamedFeature(sets_slice[@as(usize, r.set.value)])) {
            ranges.push(PlannedRange{
                range: r.range,
                contents: if (r.is_code) .Code else .Data,
                can_be_cut: r.can_be_cut,
                can_be_filled: r.can_be_filled,
                named_feature: named,
            });
        }
    }
    for (text of table.module_texts.asSlice()) {
        if (!isModuleTextRemoved(text, removed_sets, runs_library_text)) continue;
        if (named := findNamedFeature(sets_slice[@as(usize, text.set.value)])) {
            ranges.push(PlannedRange{
                range: text.range,
                contents: .Data,
                can_be_cut: text.can_be_cut,
                can_be_filled: text.can_be_filled,
                named_feature: named,
            });
        }
    }
    let icu_packages = PlannedIcuPackageVec.init();
    for (pkg of table.icu_packages.slice()) {
        if (planned_pkg := planIcuPackage(pkg, table, removed_sets, wanted)) {
            icu_packages.push(move planned_pkg);
        }
    }
    return TrimPlan{
        decision: move decision,
        ranges: move ranges,
        refused_entry_points: OwnedVec<RefusedEntryPoint>.init(),
        icu_packages: move icu_packages,
        keeps_table: false,
        unrequested: .Nothing,
    };
}

fn findRefusedEntryPoints(
    table: TrimTable,
    decision: Decision,
    removed_sets: []const bool,
): OwnedVec<RefusedEntryPoint> {
    let out = OwnedVec<RefusedEntryPoint>.init();
    const sets_slice = table.sets.asSlice();
    for (entry of table.entry_point_needs.asSlice()) {
        let covered_by_removed = false;
        for (r of rangesOver(entry, table)) {
            if (isSetRemoved(removed_sets, r.set)) {
                covered_by_removed = true;
                break;
            }
        }
        if (covered_by_removed) continue;
        if (named := findFeatureThatRefuses(entry, sets_slice, decision)) {
            out.push(RefusedEntryPoint{ range: entry.range, named_feature: named });
        }
    }
    return out;
}

fn findUnusedInSet(set_opt: SetIndex?, sets: []const FeatureSet, decision: Decision): Feature? {
    if (s := set_opt) {
        let iter = sets[@as(usize, s.value)].iter();
        while (f := iter.next()) {
            if (decision.unretained.contains(f)) return f;
        }
    }
    return null;
}

fn staysForOthers(feature: Feature, decision: Decision): bool {
    const reason_opt = decision.reasonOf(feature);
    if (reason := reason_opt) {
        return switch (reason) {
            .NeededBy => true,
            else => false,
        };
    }
    return true;
}

fn findFeatureThatRefuses(
    entry: EntryPointNeeds,
    sets: []const FeatureSet,
    decision: Decision,
): Feature? {
    const own = sets[@as(usize, entry.own.value)];
    let all_stay_for_others = true;
    let own_iter = own.iter();
    while (f := own_iter.next()) {
        if (!staysForOthers(f, decision)) {
            all_stay_for_others = false;
            break;
        }
    }
    if (!all_stay_for_others) {
        return findUnusedInSet(entry.always, sets, decision);
    }
    const unused_always = findUnusedInSet(entry.always, sets, decision);
    if (unused_always == null && findUnusedInSet(entry.sometimes, sets, decision) == null) {
        return null;
    }
    let first_iter = own.iter();
    return first_iter.next();
}

fn rangesOver(entry: EntryPointNeeds, table: TrimTable): []const RemovableRange {
    const all_ranges = table.ranges.asSlice();
    let lo: usize = 0;
    let hi: usize = all_ranges.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (all_ranges[mid].range.end <= entry.range.start) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    let end = lo;
    while (end < all_ranges.len && all_ranges[end].range.start < entry.range.end) : (end += 1) {}
    return all_ranges[lo..end];
}

fn isSetRemoved(removed_sets: []const bool, set: SetIndex): bool {
    return removed_sets[@as(usize, set.value)];
}

fn isModuleTextRemoved(
    text: ModuleText,
    removed_sets: []const bool,
    runs_library_text: bool,
): bool {
    let has_reader = runs_library_text;
    if (!has_reader) {
        if (readers := text.readers) {
            has_reader = !isSetRemoved(removed_sets, readers);
        }
    }
    return !has_reader || isSetRemoved(removed_sets, text.set);
}

fn findNamedFeature(set: FeatureSet): Feature? {
    let iter = set.iter();
    if (first := iter.next()) return first;
    return .BuiltinFunctions;
}

fn planIcuPackage(
    package: IcuPackage,
    table: TrimTable,
    removed_sets: []const bool,
    wanted: WantedLocaleGroups,
): PlannedIcuPackage? {
    let removed_items = OwnedVec<RemovedIcuItems>.init();
    const sets_slice = table.sets.asSlice();
    for (run of package.runs.asSlice()) {
        let reason: IcuRemovalReason = .UnwantedLanguage;
        if (isSetRemoved(removed_sets, run.set)) {
            if (feature := findNamedFeature(sets_slice[@as(usize, run.set.value)])) {
                reason = IcuRemovalReason{ UnusedFeature: feature };
            } else {
                return null;
            }
        } else if (group := run.locale_group) {
            if (!wanted.contains(group)) {
                reason = .UnwantedLanguage;
            } else {
                continue;
            }
        } else {
            continue;
        }
        const end = run.first_item +| run.item_count;
        const count = removed_items.len();
        if (count > 0) {
            let mut_items = removed_items.asMutSlice();
            if (mut_items[count - 1].items.end == run.first_item &&
                mut_items[count - 1].reason.eql(reason))
            {
                mut_items[count - 1].items.end = end;
                continue;
            }
        }
        removed_items.push(RemovedIcuItems{
            items: U32Range{ start: run.first_item, end: end },
            reason: reason,
        });
    }
    if (removed_items.isEmpty()) return null;
    return PlannedIcuPackage{
        range: package.range,
        removed_items: move removed_items,
    };
}

// ============================================================================
// Compact Trim Table Codec for `.bun_trim` Section Round-Trip
// ============================================================================

struct TableReader {
    bytes: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8!PlanErr {
        if (_.pos + 1 > _.bytes.len) return error.MalformedTable;
        const v = _.bytes[_.pos];
        _.pos += 1;
        return v;
    }
    fn readU16(*_): u16!PlanErr { const b0 = _.readU8()?; const b1 = _.readU8()?; return @as(u16, b0) | (@as(u16, b1) << 8); }
    fn readU32(*_): u32!PlanErr { const lo = _.readU16()?; const hi = _.readU16()?; return @as(u32, lo) | (@as(u32, hi) << 16); }
    fn readU64(*_): u64!PlanErr { const lo = _.readU32()?; const hi = _.readU32()?; return @as(u64, lo) | (@as(u64, hi) << 32); }
}

/// Encodes a `TrimTable` into a compact binary buffer suitable for `.bun_trim`.
pub fn encodeTable(table: TrimTable): OwnedVec<u8> {
    let out = OwnedVec<u8>.init();
    for (b of TRIM_TABLE_MAGIC) out.push(b);
    pushU64LE(*out, table.features_hash);
    pushU64LE(*out, table.base_address);

    const edges_slice = table.edges.asSlice();
    pushU32LE(*out, @intCast(edges_slice.len));
    for (e of edges_slice) {
        pushU16LE(*out, e.source);
        pushU16LE(*out, e.target);
        out.push(@intFromEnum(e.strength));
        out.push(if (e.is_followed) 1 else 0);
    }

    const sets_slice = table.sets.asSlice();
    pushU32LE(*out, @intCast(sets_slice.len));
    for (s of sets_slice) {
        for (w of s.words) pushU64LE(*out, w);
    }

    const ranges_slice = table.ranges.asSlice();
    pushU32LE(*out, @intCast(ranges_slice.len));
    for (r of ranges_slice) {
        pushU64LE(*out, r.range.start);
        pushU64LE(*out, r.range.end);
        pushU16LE(*out, r.set.value);
        out.push(if (r.is_code) 1 else 0);
        out.push(if (r.can_be_cut) 1 else 0);
        out.push(if (r.can_be_filled) 1 else 0);
    }

    const pkgs_slice = table.icu_packages.slice();
    pushU32LE(*out, @intCast(pkgs_slice.len));
    for (pkg of pkgs_slice) {
        pushU64LE(*out, pkg.range.start);
        pushU64LE(*out, pkg.range.end);
        const runs = pkg.runs.asSlice();
        pushU32LE(*out, @intCast(runs.len));
        for (run of runs) {
            pushU32LE(*out, run.first_item);
            pushU32LE(*out, run.item_count);
            pushU16LE(*out, run.set.value);
            if (g := run.locale_group) {
                out.push(1);
                pushU16LE(*out, g.value);
            } else {
                out.push(0);
                pushU16LE(*out, 0);
            }
        }
    }

    const langs_slice = table.icu_languages.asSlice();
    pushU32LE(*out, @intCast(langs_slice.len));
    for (l of langs_slice) {
        for (ch of l.name) out.push(ch);
        pushU16LE(*out, l.group.value);
    }

    const texts_slice = table.module_texts.asSlice();
    pushU32LE(*out, @intCast(texts_slice.len));
    for (t of texts_slice) {
        pushU64LE(*out, t.range.start);
        pushU64LE(*out, t.range.end);
        pushU16LE(*out, t.module);
        pushU16LE(*out, t.set.value);
        if (rd := t.readers) {
            out.push(1);
            pushU16LE(*out, rd.value);
        } else {
            out.push(0);
            pushU16LE(*out, 0);
        }
        out.push(if (t.can_be_cut) 1 else 0);
        out.push(if (t.can_be_filled) 1 else 0);
    }

    const ep_slice = table.entry_point_needs.asSlice();
    pushU32LE(*out, @intCast(ep_slice.len));
    for (ep of ep_slice) {
        pushU64LE(*out, ep.range.start);
        pushU64LE(*out, ep.range.end);
        pushU16LE(*out, ep.own.value);
        if (al := ep.always) { out.push(1); pushU16LE(*out, al.value); } else { out.push(0); pushU16LE(*out, 0); }
        if (sm := ep.sometimes) { out.push(1); pushU16LE(*out, sm.value); } else { out.push(0); pushU16LE(*out, 0); }
    }

    const fn_builtins = table.functions.builtins.slice();
    pushU32LE(*out, @intCast(fn_builtins.len));
    for (grp of fn_builtins) {
        const bs = grp.asSlice();
        pushU32LE(*out, @intCast(bs.len));
        for (b of bs) pushU32LE(*out, b);
    }

    const fn_in_sets = table.functions.in_sets.slice();
    pushU32LE(*out, @intCast(fn_in_sets.len));
    for (grp of fn_in_sets) {
        const gs = grp.asSlice();
        pushU32LE(*out, @intCast(gs.len));
        for (g of gs) pushU16LE(*out, g);
    }

    return out;
}

/// Reads and decodes the `.bun_trim` section from `executable`.
pub fn readTrimTable(executable: *SectionImage): TrimTable!PlanErr {
    const loc = findKnownSection(executable, .TrimTable) catch return error.NoTrimTable;
    const size_usize: usize = @intCast(loc.size);
    let buf = OwnedVec<u8>.init();
    let i: usize = 0;
    while (i < size_usize) : (i += 1) buf.push(0);
    if (!executable.read(@intCast(loc.file_offset), buf.asMutSlice())) {
        return error.MalformedTable;
    }
    return decodeTable(buf.asSlice());
}

fn decodeTable(bytes: []const u8): TrimTable!PlanErr {
    let rd = TableReader{ bytes: bytes, pos: 0 };
    for (expected of TRIM_TABLE_MAGIC) {
        if (rd.readU8()? != expected) return error.MalformedTable;
    }
    const features_hash = rd.readU64()?;
    const base_address = rd.readU64()?;

    let raw_edges = EdgeVec.init();
    const edge_count = rd.readU32()?;
    let ei: u32 = 0;
    while (ei < edge_count) : (ei += 1) {
        const source = rd.readU16()?;
        const target = rd.readU16()?;
        const s_byte = rd.readU8()?;
        const followed = rd.readU8()? != 0;
        if (strength := EdgeStrength.fromByte(s_byte)) {
            raw_edges.push(FeatureEdge{ source: source, target: target, strength: strength, is_followed: followed });
        } else {
            return error.MalformedTable;
        }
    }

    let sets = OwnedVec<FeatureSet>.init();
    const set_count = rd.readU32()?;
    let si: u32 = 0;
    while (si < set_count) : (si += 1) {
        let fs = FeatureSet.EMPTY;
        let wi: usize = 0;
        while (wi < 8) : (wi += 1) fs.words[wi] = rd.readU64()?;
        sets.push(fs);
    }

    let ranges = OwnedVec<RemovableRange>.init();
    const range_count = rd.readU32()?;
    let ri: u32 = 0;
    while (ri < range_count) : (ri += 1) {
        const start = rd.readU64()?;
        const end = rd.readU64()?;
        const set_v = rd.readU16()?;
        const is_code = rd.readU8()? != 0;
        const can_cut = rd.readU8()? != 0;
        const can_fill = rd.readU8()? != 0;
        ranges.push(RemovableRange{
            range: AddressRange{ start: start, end: end },
            set: SetIndex{ value: set_v },
            is_code: is_code,
            can_be_cut: can_cut,
            can_be_filled: can_fill,
        });
    }

    let icu_packages = IcuPackageVec.init();
    const pkg_count = rd.readU32()?;
    let pi: u32 = 0;
    while (pi < pkg_count) : (pi += 1) {
        const start = rd.readU64()?;
        const end = rd.readU64()?;
        const run_count = rd.readU32()?;
        let runs = OwnedVec<IcuItemRun>.init();
        let rui: u32 = 0;
        while (rui < run_count) : (rui += 1) {
            const first_item = rd.readU32()?;
            const item_count = rd.readU32()?;
            const set_v = rd.readU16()?;
            const has_grp = rd.readU8()? != 0;
            const grp_v = rd.readU16()?;
            runs.push(IcuItemRun{
                first_item: first_item,
                item_count: item_count,
                set: SetIndex{ value: set_v },
                locale_group: if (has_grp) LocaleGroup{ value: grp_v } else null,
            });
        }
        icu_packages.push(IcuPackage.init(AddressRange{ start: start, end: end }, move runs));
    }

    let icu_languages = OwnedVec<IcuLanguage>.init();
    const lang_count = rd.readU32()?;
    let li: u32 = 0;
    while (li < lang_count) : (li += 1) {
        const n0 = rd.readU8()?;
        const n1 = rd.readU8()?;
        const n2 = rd.readU8()?;
        const n3 = rd.readU8()?;
        const grp = rd.readU16()?;
        icu_languages.push(IcuLanguage{ name: [n0, n1, n2, n3], group: LocaleGroup{ value: grp } });
    }

    let module_texts = OwnedVec<ModuleText>.init();
    const text_count = rd.readU32()?;
    let ti: u32 = 0;
    while (ti < text_count) : (ti += 1) {
        const start = rd.readU64()?;
        const end = rd.readU64()?;
        const module = rd.readU16()?;
        const set_v = rd.readU16()?;
        const has_rd = rd.readU8()? != 0;
        const rd_v = rd.readU16()?;
        const can_cut = rd.readU8()? != 0;
        const can_fill = rd.readU8()? != 0;
        module_texts.push(ModuleText{
            range: AddressRange{ start: start, end: end },
            module: module,
            set: SetIndex{ value: set_v },
            readers: if (has_rd) SetIndex{ value: rd_v } else null,
            can_be_cut: can_cut,
            can_be_filled: can_fill,
        });
    }

    let entry_point_needs = OwnedVec<EntryPointNeeds>.init();
    const ep_count = rd.readU32()?;
    let epi: u32 = 0;
    while (epi < ep_count) : (epi += 1) {
        const start = rd.readU64()?;
        const end = rd.readU64()?;
        const own_v = rd.readU16()?;
        const has_al = rd.readU8()? != 0;
        const al_v = rd.readU16()?;
        const has_sm = rd.readU8()? != 0;
        const sm_v = rd.readU16()?;
        entry_point_needs.push(EntryPointNeeds{
            range: AddressRange{ start: start, end: end },
            own: SetIndex{ value: own_v },
            always: if (has_al) SetIndex{ value: al_v } else null,
            sometimes: if (has_sm) SetIndex{ value: sm_v } else null,
        });
    }

    let builtins_list = U32VecList.init();
    const b_grp_count = rd.readU32()?;
    let bi: u32 = 0;
    while (bi < b_grp_count) : (bi += 1) {
        const n = rd.readU32()?;
        let v = OwnedVec<u32>.init();
        let j: u32 = 0;
        while (j < n) : (j += 1) v.push(rd.readU32()?);
        builtins_list.push(move v);
    }

    let in_sets_list = U16VecList.init();
    const s_grp_count = rd.readU32()?;
    let sgi: u32 = 0;
    while (sgi < s_grp_count) : (sgi += 1) {
        const n = rd.readU32()?;
        let v = OwnedVec<u16>.init();
        let j: u32 = 0;
        while (j < n) : (j += 1) v.push(rd.readU16()?);
        in_sets_list.push(move v);
    }

    return TrimTable{
        features_hash: features_hash,
        base_address: base_address,
        edges: FeatureEdges.new(move raw_edges),
        sets: move sets,
        ranges: move ranges,
        icu_packages: move icu_packages,
        icu_languages: move icu_languages,
        module_texts: move module_texts,
        entry_point_needs: move entry_point_needs,
        functions: FunctionGroups{ builtins: move builtins_list, in_sets: move in_sets_list },
    };
}

// ============================================================================
// Verification Suite (mirrors `mod tests` in src/trim/plan.rs)
// ============================================================================

const TEST_BASE_ADDRESS: u64 = 0x1000;
const GERMAN: LocaleGroup = LocaleGroup{ value: 0 };
const ENGLISH: LocaleGroup = LocaleGroup{ value: 1 };
const FRENCH: LocaleGroup = LocaleGroup{ value: 2 };
const JIT_SET: SetIndex = SetIndex{ value: 0 };
const FFI_SET: SetIndex = SetIndex{ value: 1 };

fn testAddrRange(offset: u64, size: u64): AddressRange {
    return AddressRange{ start: TEST_BASE_ADDRESS + offset, end: TEST_BASE_ADDRESS + offset + size };
}

fn testCodeRange(offset: u64, size: u64, set: u16): RemovableRange {
    return RemovableRange{
        range: testAddrRange(offset, size),
        set: SetIndex{ value: set },
        is_code: true,
        can_be_cut: true,
        can_be_filled: true,
    };
}

fn testAppendSectionHeader(elf: *OwnedVec<u8>, name: u32, section_type: u32, offset: u64, size: u64) {
    pushU32LE(elf, name);
    pushU32LE(elf, section_type);
    const words: [7]u64 = [0, 0, offset, size, 0, 1, 0];
    for (w of words) pushU64LE(elf, w);
}

fn testCreateElf(table_bytes: []const u8): OwnedVec<u8> {
    const section_names: []const u8 = "\x00.bun_trim\x00.shstrtab\x00";
    const header_bytes: u64 = 64;
    const names_offset = header_bytes + @as(u64, table_bytes.len);
    const headers_offset = (names_offset + @as(u64, section_names.len) + 7) & ~@as(u64, 7);

    let elf = OwnedVec<u8>.init();
    let i: usize = 0;
    while (i < 64) : (i += 1) elf.push(0);
    let hdr = elf.asMutSlice();
    hdr[0] = 0x7f; hdr[1] = 'E'; hdr[2] = 'L'; hdr[3] = 'F';
    hdr[4] = 2; hdr[5] = 1; hdr[6] = 1;
    hdr[16] = 2; hdr[17] = 0;
    hdr[18] = 62; hdr[19] = 0;
    hdr[20] = 1;
    let shoff = headers_offset;
    let k: usize = 0;
    while (k < 8) : (k += 1) {
        hdr[40 + k] = @truncate(shoff);
        shoff >>= 8;
    }
    hdr[52] = 64; hdr[58] = 64; hdr[60] = 3; hdr[62] = 2;

    for (b of table_bytes) elf.push(b);
    for (b of section_names) elf.push(b);
    while (elf.len() < @as(usize, @intCast(headers_offset))) elf.push(0);
    testAppendSectionHeader(*elf, 0, 0, 0, 0);
    testAppendSectionHeader(*elf, 1, 1, header_bytes, @as(u64, table_bytes.len));
    testAppendSectionHeader(*elf, 11, 3, names_offset, @as(u64, section_names.len));
    return elf;
}

struct ElfReadCtx {
    bytes: []const u8,
}

fn elfReadCallback(ctx_ptr: *!?, offset: usize, out: []u8): bool {
    if (p := ctx_ptr) {
        const ctx: *const ElfReadCtx! = unsafe { @ptrCast(@alignCast(p)) };
        const bytes = unsafe { ctx.bytes };
        if (offset > bytes.len || out.len > bytes.len - offset) return false;
        @memcpy(out, bytes[offset..offset + out.len]);
        return true;
    }
    return false;
}

fn testTryPlanEncoded(table: TrimTable, input: TrimInput): TrimPlan!PlanErr {
    const encoded = encodeTable(table);
    const elf = testCreateElf(encoded.asSlice());
    const ctx = ElfReadCtx{ bytes: elf.asSlice() };
    let img = SectionImage{
        len: elf.len(),
        ctx: unsafe { @ptrCast(@constCast(&ctx)) },
        read_fn: elfReadCallback,
    };
    return plan(input, *img);
}

fn testRemovingInternal(features: []const Feature): TrimRequest {
    let req = TrimRequest.default();
    for (f of features) req.remove_internal.push(f);
    return req;
}

fn testRemovingUnused(): TrimRequest {
    let req = TrimRequest.default();
    req.removes_unused = true;
    return req;
}

fn testWanting(tags: []const []const u8, move base: TrimRequest): TrimRequest {
    let req = move base;
    req.has_locales = true;
    for (t of tags) req.locales.push(OwnedBytes.fromSlice(t));
    return req;
}

fn testTableWithThreeLanguages(): TrimTable {
    let sets = OwnedVec<FeatureSet>.init();
    const jit_arr: [1]Feature = [.Jit];
    const ffi_arr: [1]Feature = [.Ffi];
    sets.push(FeatureSet.fromSlice(&jit_arr));
    sets.push(FeatureSet.fromSlice(&ffi_arr));

    let runs = OwnedVec<IcuItemRun>.init();
    runs.push(IcuItemRun{ first_item: 0, item_count: 1, set: FFI_SET, locale_group: GERMAN });
    runs.push(IcuItemRun{ first_item: 1, item_count: 1, set: FFI_SET, locale_group: ENGLISH });
    runs.push(IcuItemRun{ first_item: 2, item_count: 1, set: FFI_SET, locale_group: FRENCH });

    let pkgs = IcuPackageVec.init();
    pkgs.push(IcuPackage.init(testAddrRange(0x8000, 0x100), move runs));

    let langs = OwnedVec<IcuLanguage>.init();
    langs.push(IcuLanguage{ name: ['d', 'e', 0, 0], group: GERMAN });
    langs.push(IcuLanguage{ name: ['e', 'n', 0, 0], group: ENGLISH });
    langs.push(IcuLanguage{ name: ['f', 'r', 0, 0], group: FRENCH });

    return TrimTable{
        base_address: TEST_BASE_ADDRESS,
        sets: move sets,
        icu_packages: move pkgs,
        icu_languages: move langs,
    };
}

pub fn testRangeOfTwoMemberSetNeedsBothRemoved() {
    let sets = OwnedVec<FeatureSet>.init();
    const pair: [2]Feature = [.Jit, .Ffi];
    sets.push(FeatureSet.fromSlice(&pair));
    let ranges = OwnedVec<RemovableRange>.init();
    ranges.push(testCodeRange(0x10, 0x20, 0));
    const table = TrimTable{ base_address: TEST_BASE_ADDRESS, sets: move sets, ranges: move ranges };

    const used = UsedFeatures.default();
    const settings = ExecutableSettings.default();
    const one_arr: [1]Feature = [.Jit];
    const req1 = testRemovingInternal(&one_arr);
    const input1 = TrimInput{ used: unsafe { &used }, settings: unsafe { &settings }, request: unsafe { &req1 } };
    const p1 = testTryPlanEncoded(table, input1) catch unreachable;
    std.debug.assert(p1.ranges.isEmpty());

    const req2 = testRemovingInternal(&pair);
    const input2 = TrimInput{ used: unsafe { &used }, settings: unsafe { &settings }, request: unsafe { &req2 } };
    const p2 = testTryPlanEncoded(table, input2) catch unreachable;
    std.debug.assert(p2.ranges.len() == 1);
    std.debug.assert(p2.ranges.asSlice()[0].named_feature == .Jit);
    std.debug.assert(p2.ranges.asSlice()[0].contents == .Code);
}

pub fn testFunctionGroupStaysForOneOfItsBuiltins() {
    let sets = OwnedVec<FeatureSet>.init();
    sets.push(FeatureSet.EMPTY);
    const ffi_arr: [1]Feature = [.Ffi];
    sets.push(FeatureSet.fromSlice(&ffi_arr));
    let ranges = OwnedVec<RemovableRange>.init();
    ranges.push(testCodeRange(0x10, 0x20, 0));
    ranges.push(testCodeRange(0x30, 0x20, 1));

    let b0 = OwnedVec<u32>.init(); b0.push(7); b0.push(9);
    let b1 = OwnedVec<u32>.init(); b1.push(8);
    let builtins = U32VecList.init(); builtins.push(move b0); builtins.push(move b1);
    let s0 = OwnedVec<u16>.init(); s0.push(0);
    let s1 = OwnedVec<u16>.init(); s1.push(0); s1.push(1);
    let in_sets = U16VecList.init(); in_sets.push(move s0); in_sets.push(move s1);

    const table = TrimTable{
        base_address: TEST_BASE_ADDRESS,
        sets: move sets,
        ranges: move ranges,
        functions: FunctionGroups{ builtins: move builtins, in_sets: move in_sets },
    };
    const settings = ExecutableSettings.default();
    const req = testRemovingUnused();
    const empty_f: [0]Feature = undefined;
    const u0 = UsedFeatures.fromFeatures(empty_f[0..0]);
    const p0 = testTryPlanEncoded(table, TrimInput{ used: unsafe { &u0 }, settings: unsafe { &settings }, request: unsafe { &req } }) catch unreachable;
    std.debug.assert(p0.ranges.len() == 2);
    std.debug.assert(p0.ranges.asSlice()[0].named_feature == .BuiltinFunctions);
    std.debug.assert(p0.ranges.asSlice()[1].named_feature == .Ffi);

    let u9 = UsedFeatures.fromFeatures(empty_f[0..0]);
    u9.builtin_functions.push(9);
    const p9 = testTryPlanEncoded(table, TrimInput{ used: unsafe { &u9 }, settings: unsafe { &settings }, request: unsafe { &req } }) catch unreachable;
    std.debug.assert(p9.ranges.isEmpty());
}

pub fn testEntryPointRefusedAndAllowedKeepsNeeds() {
    let sets = OwnedVec<FeatureSet>.init();
    const s0: [1]Feature = [.Sql];
    const s1: [2]Feature = [.Ffi, .Sqlite];
    const s2: [1]Feature = [.Yaml];
    sets.push(FeatureSet.fromSlice(&s0));
    sets.push(FeatureSet.fromSlice(&s1));
    sets.push(FeatureSet.fromSlice(&s2));

    let ranges = OwnedVec<RemovableRange>.init();
    ranges.push(testCodeRange(0x10, 0x20, 0));
    let eps = OwnedVec<EntryPointNeeds>.init();
    eps.push(EntryPointNeeds{
        range: testAddrRange(0x18, 8),
        own: SetIndex{ value: 0 },
        always: SetIndex{ value: 1 },
        sometimes: SetIndex{ value: 2 },
    });
    const table = TrimTable{
        base_address: TEST_BASE_ADDRESS,
        sets: move sets,
        ranges: move ranges,
        entry_point_needs: move eps,
    };

    const settings = ExecutableSettings.default();
    const req = testRemovingUnused();
    const used_pair: [2]Feature = [.Sql, .Sqlite];
    const used = UsedFeatures.fromFeatures(&used_pair);
    const planned = testTryPlanEncoded(table, TrimInput{ used: unsafe { &used }, settings: unsafe { &settings }, request: unsafe { &req } }) catch unreachable;
    std.debug.assert(planned.refused_entry_points.len() == 1);
    std.debug.assert(planned.refused_entry_points.asSlice()[0].named_feature == .Ffi);

    let allow_req = testRemovingUnused();
    allow_req.allow.push(.Sql);
    const empty_f: [0]Feature = undefined;
    const u_empty = UsedFeatures.fromFeatures(empty_f[0..0]);
    const p_allow = testTryPlanEncoded(table, TrimInput{ used: unsafe { &u_empty }, settings: unsafe { &settings }, request: unsafe { &allow_req } }) catch unreachable;
    std.debug.assert(p_allow.removalOf(.Sql) == .Present);
    std.debug.assert(p_allow.removalOf(.Ffi) == .Present);
    std.debug.assert(p_allow.removalOf(.Sqlite) == .Present);
    std.debug.assert(p_allow.removalOf(.Yaml) == .Unused);
    std.debug.assert(p_allow.refused_entry_points.isEmpty());
}

pub fn testIcuRunsMergeAndLocalesPlan() {
    let sets = OwnedVec<FeatureSet>.init();
    const s0: [1]Feature = [.Jit];
    const s1: [1]Feature = [.Ffi];
    sets.push(FeatureSet.fromSlice(&s0));
    sets.push(FeatureSet.fromSlice(&s1));
    let runs = OwnedVec<IcuItemRun>.init();
    runs.push(IcuItemRun{ first_item: 0, item_count: 2, set: JIT_SET, locale_group: null });
    runs.push(IcuItemRun{ first_item: 2, item_count: 3, set: JIT_SET, locale_group: null });
    runs.push(IcuItemRun{ first_item: 5, item_count: 1, set: FFI_SET, locale_group: null });
    runs.push(IcuItemRun{ first_item: 6, item_count: 1, set: JIT_SET, locale_group: null });
    let pkgs = IcuPackageVec.init();
    pkgs.push(IcuPackage.init(testAddrRange(0x8000, 0x100), move runs));
    const table = TrimTable{ base_address: TEST_BASE_ADDRESS, sets: move sets, icu_packages: move pkgs };

    const used = UsedFeatures.default();
    const settings = ExecutableSettings.default();
    const req = testRemovingInternal(&s0);
    const planned = testTryPlanEncoded(table, TrimInput{ used: unsafe { &used }, settings: unsafe { &settings }, request: unsafe { &req } }) catch unreachable;
    std.debug.assert(planned.icu_packages.len() == 1);
    const items = planned.icu_packages.slice()[0].removed_items.asSlice();
    std.debug.assert(items.len == 2);
    std.debug.assert(items[0].items.start == 0 && items[0].items.end == 5);
    std.debug.assert(items[1].items.start == 6 && items[1].items.end == 7);

    const lang_table = testTableWithThreeLanguages();
    const en_tags: [1][]const u8 = ["en-US"];
    let en_used = UsedFeatures.fromFeatures(&s1);
    en_used.locales = UsedLocales.fromTags(&en_tags);
    const req_unused = testRemovingUnused();
    const p_lang = testTryPlanEncoded(lang_table, TrimInput{ used: unsafe { &en_used }, settings: unsafe { &settings }, request: unsafe { &req_unused } }) catch unreachable;
    std.debug.assert(p_lang.icu_packages.len() == 1);
    std.debug.assert(p_lang.icu_packages.slice()[0].removed_items.len() == 2);

    const bad_tags: [1][]const u8 = ["xx"];
    const bad_req = testWanting(&bad_tags, testRemovingUnused());
    let saw_err = false;
    * = testTryPlanEncoded(lang_table, TrimInput{ used: unsafe { &used }, settings: unsafe { &settings }, request: unsafe { &bad_req } }) catch |e| {
        if (e == error.UnknownLocale) saw_err = true;
        return;
    };
    std.debug.assert(saw_err);
}

fn panicReadCallback(ctx_ptr: *!?, offset: usize, out: []u8): bool {
    * = ctx_ptr;
    * = offset;
    * = out;
    @panic("a disabled request read the executable");
}

pub fn testDisabledRequestReadsNothing() {
    const not_compiled = UsedFeatures.withCause(.ProgramNotCompiled);
    const settings = ExecutableSettings.default();
    const req = TrimRequest.default();
    let img = SectionImage{ len: 0, ctx: null, read_fn: panicReadCallback };
    const input = TrimInput{ used: unsafe { &not_compiled }, settings: unsafe { &settings }, request: unsafe { &req } };
    const planned = plan(input, *img) catch unreachable;
    std.debug.assert(planned.isEmpty() && planned.removed().isEmpty());
}

pub fn runAllPlanTests() {
    testRangeOfTwoMemberSetNeedsBothRemoved();
    testFunctionGroupStaysForOneOfItsBuiltins();
    testEntryPointRefusedAndAllowedKeepsNeeds();
    testIcuRunsMergeAndLocalesPlan();
    testDisabledRequestReadsNothing();
}
