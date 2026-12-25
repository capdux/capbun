// Source: bun-v1.5.0 src/trim/model.rs | Eco: decouple
//! Core domain model for executable trimming: feature usage reports, trim table records,
//! retention decisions, planned ranges, ICU removal runs, and trim summaries.

import cut_model from "../exe_format/cut_model.cp";
import removable from "./removable_features/mod.cp";
import req_mod from "./removable_features/requirement.cp";
import edges_mod from "./edges.cp";
import trim_error from "./error.cp";

pub const AddressRange = cut_model.AddressRange;
pub const Contents = cut_model.Contents;
pub const ExecutableFormat = cut_model.ExecutableFormat;
pub const Uncut = cut_model.Uncut;
pub const Feature = removable.Feature;
pub const FeatureSet = removable.FeatureSet;
pub const Removal = removable.Removal;
pub const TrimFeature = removable.TrimFeature;
pub const RuntimeRequirement = req_mod.RuntimeRequirement;
pub const EdgeStrength = edges_mod.EdgeStrength;
pub const FeatureEdge = edges_mod.FeatureEdge;
pub const FeatureEdges = edges_mod.FeatureEdges;
pub const OwnedVec = edges_mod.OwnedVec;
pub const OwnedBytes = trim_error.OwnedBytes;

/// Half-open u32 index range `[start, end)` (replaces `core::ops::Range<u32>`).
pub struct U32Range {
    start: u32 = 0,
    end: u32 = 0,
    fn isEmpty(): bool { return _.start >= _.end; }
    fn len(): u32 { return if (_.end > _.start) _.end - _.start else 0; }
    fn eql(other: U32Range): bool { return _.start == other.start && _.end == other.end; }
}

/// Generic RAII growable list for owned (non-POD) elements requiring cascading `~init()`.
pub struct OwnedRaiiVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn init(): OwnedRaiiVec<T> { return OwnedRaiiVec<T>{ ptr: null, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (_.len_val == 0) { const z: [0]T = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        const z: [0]T = undefined; return z[0..0];
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let z: [0]T = undefined; return z[0..0]; }
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let z: [0]T = undefined; return z[0..0];
    }
    fn push(*_, move item: T) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap_val]);
                    }
                }
                _.ptr = new_mem.ptr; _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = move item; } _.len_val += 1; }
    }
    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null; _.len_val = 0; _.cap_val = 0;
        }
    }
}

pub struct WitnessIndex { value: u32 }
pub struct UsedFeature { feature: Feature, witness: WitnessIndex? = null, is_named: bool = true }

pub enum UnseenCodeCause: u8 {
    ProgramNotCompiled = 0, ReportMissing = 1, FlowResultDisabled = 2, EvaluatesText = 3,
    ImportsUncompiledCode = 4, LoadsModuleByName = 5, LoadsCodeByName = 6,
    RunsUnseenCode = 7, RunsMachineCode = 8, OptionAdmitsCode = 9,
    fn letsUnseenCodeRun(): bool { return _ != .LoadsModuleByName; }
    fn admitsLibraryText(): bool {
        return switch (_) {
            .EvaluatesText, .LoadsModuleByName, .RunsUnseenCode, .RunsMachineCode => false,
            else => true,
        };
    }
}

pub const ALL_UNSEEN_CODE_CAUSES: [10]UnseenCodeCause = [
    UnseenCodeCause.ProgramNotCompiled, UnseenCodeCause.ReportMissing,
    UnseenCodeCause.FlowResultDisabled, UnseenCodeCause.EvaluatesText,
    UnseenCodeCause.ImportsUncompiledCode, UnseenCodeCause.LoadsModuleByName,
    UnseenCodeCause.LoadsCodeByName, UnseenCodeCause.RunsUnseenCode,
    UnseenCodeCause.RunsMachineCode, UnseenCodeCause.OptionAdmitsCode,
];

pub struct UnseenCode { cause: UnseenCodeCause, witness: WitnessIndex? = null }

pub struct LocaleTag {
    bytes: OwnedBytes,
    static fn fromSlice(raw: []const u8): LocaleTag { return LocaleTag{ bytes: OwnedBytes.fromSlice(raw) }; }
    fn slice(): []const u8 { return _.bytes.slice(); }
    ~init() { _.bytes.~init(); }
}

pub union(enum) UsedLocales {
    Unknown: WitnessIndex?,
    Listed: OwnedRaiiVec<LocaleTag>,

    static fn unknown(witness: WitnessIndex?): UsedLocales { return UsedLocales{ Unknown: witness }; }
    static fn listed(move tags: OwnedRaiiVec<LocaleTag>): UsedLocales { return UsedLocales{ Listed: move tags }; }
    ~init() { switch (_) { .Listed => |*tags| { tags.~init(); }, else => {}, } }
}

pub struct UsedFeatures {
    features: OwnedVec<UsedFeature>,
    causes: OwnedVec<UnseenCode>,
    locales: UsedLocales,
    starts_workers_from_unseen_code: bool,
    names_bun_build: bool,
    can_reach_test_runner: bool,
    builtin_functions: OwnedVec<u32>,

    static fn withCause(cause: UnseenCodeCause): UsedFeatures {
        let causes = OwnedVec<UnseenCode>.init();
        causes.push(UnseenCode{ cause: cause, witness: null });
        return UsedFeatures{
            features: OwnedVec<UsedFeature>.init(), causes: move causes,
            locales: UsedLocales.unknown(null), starts_workers_from_unseen_code: true,
            names_bun_build: false, can_reach_test_runner: true, builtin_functions: OwnedVec<u32>.init(),
        };
    }
    static fn defaultVal(): UsedFeatures { return UsedFeatures.withCause(.ReportMissing); }
    static fn fromFeatures(feats: []const Feature): UsedFeatures {
        let used = OwnedVec<UsedFeature>.init();
        let has_bundler = false; let has_test = false;
        for (f of feats) {
            used.push(UsedFeature{ feature: f, witness: null, is_named: true });
            if (f == .Bundler) has_bundler = true;
            if (f == .Test) has_test = true;
        }
        return UsedFeatures{
            features: move used, causes: OwnedVec<UnseenCode>.init(),
            locales: UsedLocales.unknown(null), starts_workers_from_unseen_code: true,
            names_bun_build: has_bundler, can_reach_test_runner: has_test,
            builtin_functions: OwnedVec<u32>.init(),
        };
    }
    fn hasCause(cause: UnseenCodeCause): bool {
        for (item of _.causes.asSlice()) { if (item.cause == cause) return true; }
        return false;
    }
    fn uses(feature: Feature): bool {
        for (item of _.features.asSlice()) { if (item.feature == feature) return true; }
        return false;
    }
    fn canStartWorkerFromUnseenCode(): bool { return _.starts_workers_from_unseen_code && _.uses(.WorkerConstructor); }
    fn names(feature: Feature): bool {
        for (item of _.features.asSlice()) { if (item.feature == feature && item.is_named) return true; }
        return false;
    }
    ~init() { _.features.~init(); _.causes.~init(); _.locales.~init(); _.builtin_functions.~init(); }
}

pub struct OptionRequirement {
    requirement: RuntimeRequirement,
    label: OwnedBytes,
    static fn init(requirement: RuntimeRequirement, label: []const u8): OptionRequirement {
        return OptionRequirement{ requirement: requirement, label: OwnedBytes.fromSlice(label) };
    }
    ~init() { _.label.~init(); }
}

pub struct ExecutableSettings {
    autoloads_bunfig: bool = false, autoloads_package_json: bool = false,
    autoloads_tsconfig: bool = false, embeds_source_maps: bool = false,
    exec_argv: OwnedRaiiVec<OptionRequirement> = OwnedRaiiVec<OptionRequirement>.init(),
    static fn defaultVal(): ExecutableSettings {
        return ExecutableSettings{ exec_argv: OwnedRaiiVec<OptionRequirement>.init() };
    }
    ~init() { _.exec_argv.~init(); }
}

pub struct TrimRequestFlags { enabled: bool = false, fn isEnabled(): bool { return _.enabled; } }

pub struct TrimInput {
    used: *const UsedFeatures!, settings: *const ExecutableSettings!, request: TrimRequestFlags,
    fn isProgramCompiled(): bool { return unsafe { !_.used.hasCause(.ProgramNotCompiled) }; }
    fn removesAnything(): bool { return _.request.isEnabled() || _.isProgramCompiled(); }
}

// --- Expanded `bun_removable_features::trim_table_records!()` ---
pub struct SetIndex { value: u16, fn eql(other: SetIndex): bool { return _.value == other.value; } }
pub struct LocaleGroup {
    value: u16,
    fn eql(other: LocaleGroup): bool { return _.value == other.value; }
    fn lessThan(other: LocaleGroup): bool { return _.value < other.value; }
}
pub struct RemovableRange { range: AddressRange, set: SetIndex, is_code: bool, can_be_cut: bool, can_be_filled: bool }
pub struct IcuItemRun { first_item: u32, item_count: u32, set: SetIndex, locale_group: LocaleGroup? }
pub struct IcuPackage { range: AddressRange, runs: OwnedVec<IcuItemRun>, ~init() { _.runs.~init(); } }
pub struct IcuLanguage { name: [4]u8, group: LocaleGroup }
pub struct ModuleText { range: AddressRange, module: u16, set: SetIndex, readers: SetIndex?, can_be_cut: bool, can_be_filled: bool }
pub struct EntryPointNeeds { range: AddressRange, @"own": SetIndex, always: SetIndex?, sometimes: SetIndex? }

// --- Decision & Retention ---

pub struct NeededByInfo { feature: Feature, strength: EdgeStrength }

pub union(enum) RetainReason {
    Allowed: TrimFeature,
    Used: WitnessIndex?,
    RequiredByOption: usize,
    AlwaysEntered,
    ReachableByUnseenCode: usize,
    NeededBy: NeededByInfo,
    NotRequested,
}

pub struct Retained { feature: Feature, reason: RetainReason }

pub struct Decision {
    unused: FeatureSet,
    /// Those of `unused` that `compile.trim.remove` names.
    requested: FeatureSet,
    /// Those of `unused` that nothing retains. The rest goes only because the request names it.
    unretained: FeatureSet,
    retained: OwnedVec<Retained>,
    requirements: OwnedRaiiVec<OptionRequirement>,

    static fn empty(): Decision {
        return Decision{
            unused: FeatureSet.empty(),
            requested: FeatureSet.empty(),
            unretained: FeatureSet.empty(),
            retained: OwnedVec<Retained>.init(),
            requirements: OwnedRaiiVec<OptionRequirement>.init(),
        };
    }

    fn removed(): FeatureSet { return _.unused; }

    fn removalOf(feature: Feature): Removal {
        if (_.requested.contains(feature)) return .Requested;
        if (_.unused.contains(feature)) return .Unused;
        return .Present;
    }

    fn reasonOf(feature: Feature): RetainReason? {
        const items = _.retained.asSlice();
        const target = feature.index();
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = items[mid].feature.index();
            if (cur == target) return items[mid].reason;
            if (cur < target) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn chainOf(feature: Feature): OwnedVec<Feature> {
        let chain = OwnedVec<Feature>.init();
        chain.push(feature);
        let current = feature;
        while (reason := _.reasonOf(current)) {
            switch (reason) {
                .NeededBy info => {
                    const dep = info.feature;
                    let seen = false;
                    for (existing of chain.asSlice()) { if (existing == dep) { seen = true; break; } }
                    if (seen) break;
                    chain.push(dep);
                    current = dep;
                },
                else => break,
            }
        }
        return move chain;
    }

    ~init() { _.retained.~init(); _.requirements.~init(); }
}

pub type U32Vec = OwnedVec<u32>;
pub type U16Vec = OwnedVec<u16>;

/// Functions in property tables. A group stays in a program that can come to one of its built-ins.
pub struct FunctionGroups {
    builtins: OwnedRaiiVec<U32Vec>,
    /// The groups in each of `TrimTable.sets`, beside its features.
    in_sets: OwnedRaiiVec<U16Vec>,
    static fn empty(): FunctionGroups {
        return FunctionGroups{ builtins: OwnedRaiiVec<U32Vec>.init(), in_sets: OwnedRaiiVec<U16Vec>.init() };
    }
    ~init() { _.builtins.~init(); _.in_sets.~init(); }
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
    features_hash: u64,
    base_address: u64,
    edges: FeatureEdges,
    sets: OwnedVec<FeatureSet>,
    ranges: OwnedVec<RemovableRange>,
    icu_packages: OwnedRaiiVec<IcuPackage>,
    icu_languages: OwnedVec<IcuLanguage>,
    module_texts: OwnedVec<ModuleText>,
    entry_point_needs: OwnedVec<EntryPointNeeds>,
    functions: FunctionGroups,

    fn removedSets(removed: FeatureSet, used: UsedFeatures): OwnedVec<bool> {
        let are_functions_removed = false;
        if (bf := Feature.fromName("BuiltinFunctions")) { are_functions_removed = removed.contains(bf); }
        const used_builtins = used.builtin_functions.asSlice();
        let removed_groups = OwnedVec<bool>.init();
        for (group_builtins of _.functions.builtins.slice()) {
            let all_unused = are_functions_removed;
            if (all_unused) {
                for (b of group_builtins.asSlice()) {
                    if (containsSortedU32(used_builtins, b)) { all_unused = false; break; }
                }
            }
            removed_groups.push(all_unused);
        }
        const rg_slice = removed_groups.asSlice();
        const in_sets_slice = _.functions.in_sets.slice();
        let out = OwnedVec<bool>.init();
        const sets_slice = _.sets.asSlice();
        let idx: usize = 0;
        while (idx < sets_slice.len) : (idx += 1) {
            let ok = sets_slice[idx].isSubsetOf(removed);
            if (ok && idx < in_sets_slice.len) {
                for (grp of in_sets_slice[idx].asSlice()) {
                    const g_idx: usize = @as(usize, grp);
                    if (g_idx >= rg_slice.len || !rg_slice[g_idx]) { ok = false; break; }
                }
            }
            out.push(ok);
        }
        return move out;
    }

    ~init() {
        _.edges.~init(); _.sets.~init(); _.ranges.~init(); _.icu_packages.~init();
        _.icu_languages.~init(); _.module_texts.~init(); _.entry_point_needs.~init(); _.functions.~init();
    }
}

pub union(enum) WantedLocaleGroups {
    All,
    Listed: OwnedVec<LocaleGroup>,

    fn contains(group: LocaleGroup): bool {
        switch (_) {
            .All => return true,
            .Listed groups => {
                const slice = groups.asSlice();
                let lo: usize = 0;
                let hi: usize = slice.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (slice[mid].value == group.value) return true;
                    if (slice[mid].value < group.value) { lo = mid + 1; } else { hi = mid; }
                }
                return false;
            },
        }
    }

    ~init() { switch (_) { .Listed => |*groups| { groups.~init(); }, else => {}, } }
}

pub struct PlannedRange {
    range: AddressRange,
    contents: Contents,
    can_be_cut: bool,
    can_be_filled: bool,
    named_feature: Feature,
}

/// Its bytes stay. Who holds a pointer to it refuses the pointer like one into a removed range.
pub struct RefusedEntryPoint { range: AddressRange, named_feature: Feature }

pub union(enum) IcuRemovalReason { UnwantedLanguage, UnusedFeature: Feature }

pub struct RemovedIcuItems { items: U32Range, reason: IcuRemovalReason }

pub struct PlannedIcuPackage {
    range: AddressRange,
    /// Ascending and disjoint.
    removed_items: OwnedVec<RemovedIcuItems>,
    ~init() { _.removed_items.~init(); }
}

pub struct BoxedTrimPlan {
    ptr: (*TrimPlan!)? = null,
    static fn create(move plan: TrimPlan): BoxedTrimPlan {
        unsafe {
            let slot = std.heap.c_allocator.create(TrimPlan) catch @panic("OOM");
            slot.* = move plan;
            return BoxedTrimPlan{ ptr: slot };
        }
    }
    fn get(): (*const TrimPlan!)? { if (p := _.ptr) return p; return null; }
    ~init() {
        if (p := _.ptr) { unsafe { p.~init(); std.heap.c_allocator.destroy(p); } _.ptr = null; }
    }
}

pub union(enum) UnrequestedCut {
    Nothing, Planned: BoxedTrimPlan, Unknown,
    ~init() { switch (_) { .Planned => |*boxed| { boxed.~init(); }, else => {}, } }
}

pub struct TrimPlan {
    decision_val: Decision, ranges: OwnedVec<PlannedRange>,
    refused_entry_points: OwnedVec<RefusedEntryPoint>,
    icu_packages: OwnedRaiiVec<PlannedIcuPackage>, keeps_table: bool, unrequested: UnrequestedCut,
    static fn empty(): TrimPlan {
        return TrimPlan{
            decision_val: Decision.empty(), ranges: OwnedVec<PlannedRange>.init(),
            refused_entry_points: OwnedVec<RefusedEntryPoint>.init(),
            icu_packages: OwnedRaiiVec<PlannedIcuPackage>.init(),
            keeps_table: false, unrequested: .Nothing,
        };
    }
    fn setUnrequestedCut(*_, move unrequested: UnrequestedCut) { _.unrequested.~init(); _.unrequested = move unrequested; }
    fn decision(): *const Decision! { return unsafe { &_.decision_val }; }
    fn removalOf(feature: Feature): Removal { return _.decision_val.removalOf(feature); }
    fn removed(): FeatureSet { return _.decision_val.removed(); }
    fn isEmpty(): bool { return _.decision_val.unused.isEmpty() && _.icu_packages.isEmpty(); }
    ~init() {
        _.decision_val.~init(); _.ranges.~init(); _.refused_entry_points.~init();
        _.icu_packages.~init(); _.unrequested.~init();
    }
}

pub struct TrimSummary {
    removed: FeatureSet, cut_bytes: u64 = 0, filled_bytes: u64 = 0, file_bytes_saved: u64 = 0,
    requested_cut_bytes: u64? = null, uncut: Uncut? = null, format: ExecutableFormat? = null,
    fn removedBytes(): u64 { return _.cut_bytes + _.filled_bytes; }
}
