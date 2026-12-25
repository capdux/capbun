// Source: bun-v1.5.0 src/aot/engine/used_features.rs | Eco: decouple

import trim_decide from "../../trim/decide.cp";
import records from "./records.cp";

pub const Feature = trim_decide.Feature;
pub const FeatureSet = trim_decide.FeatureSet;
pub const BuiltinId = records.BuiltinId;
pub const BUN_BUILD_BUILTIN_WIRE: u32 = 1;

pub enum FeatureUseKind: u8 { Named, FoundByName, NamedAtRunTime, Inferred }
pub enum LocaleUseKind: u8 { Constant, HostDefault, Unknown }
pub enum EngineUnseenCodeCause: u8 {
    Unknown, EvaluatesText, ImportsUncompiledModule, LoadsModuleByName,
    LoadsCodeByName, RunsUnseenCode, RunsMachineCode, OptionAdmitsCode, FlowResultDisabled,
}
pub enum UnseenCodeCause: u8 {
    ReportMissing, EvaluatesText, ImportsUncompiledCode, LoadsModuleByName,
    LoadsCodeByName, RunsUnseenCode, RunsMachineCode, OptionAdmitsCode, FlowResultDisabled,
}

pub struct TextRange { offset: u32, length: u32 }
pub struct FeatureUseRecord { feature: u32, builtin: u32, kind: FeatureUseKind }
pub struct UnseenCodeRecord { cause: EngineUnseenCodeCause }
pub struct LocaleUseRecord { kind: LocaleUseKind, tag: TextRange }
pub struct WitnessIndex { index: u32 }
pub struct UsedFeature { feature: Feature, witness: WitnessIndex?, is_named: bool }
pub struct UnseenCode { cause: UnseenCodeCause, witness: WitnessIndex? }

pub struct LocaleTag {
    bytes: std.array_list.Managed(u8),
    ~init() { _.bytes.deinit(); }
}

pub union(enum) UsedLocales {
    Listed: std.array_list.Managed(LocaleTag),
    Unknown: WitnessIndex?,
}

pub struct UsedFeatures {
    features: std.array_list.Managed(UsedFeature),
    causes: std.array_list.Managed(UnseenCode),
    locales: UsedLocales,
    starts_workers_from_unseen_code: bool,
    names_bun_build: bool,
    can_reach_test_runner: bool,
    builtin_functions: std.array_list.Managed(u32),

    static fn initDefault(allocator: std.mem.Allocator): UsedFeatures {
        return UsedFeatures{
            features: std.array_list.Managed(UsedFeature).init(allocator),
            causes: std.array_list.Managed(UnseenCode).init(allocator),
            locales: UsedLocales{ Listed: std.array_list.Managed(LocaleTag).init(allocator) },
            starts_workers_from_unseen_code: false,
            names_bun_build: false,
            can_reach_test_runner: false,
            builtin_functions: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.features.deinit();
        _.causes.deinit();
        switch (_.locales) {
            .Listed => |*list| {
                for (*tag of list.items) tag.~init();
                list.deinit();
            },
            .Unknown => {},
        }
        _.builtin_functions.deinit();
    }
}

fn featuresRetainedByName(): FeatureSet {
    let set = FeatureSet.EMPTY;
    set.insert(.Test);
    set.insert(.Bundler);
    return set;
}

pub fn fromRecords(
    allocator: std.mem.Allocator,
    features: []const FeatureUseRecord,
    unseen: []const UnseenCodeRecord,
    locales: []const LocaleUseRecord,
    text_buf: []const u8,
): UsedFeatures! {
    const only_when_named = featuresRetainedByName();
    let seen = FeatureSet.EMPTY;
    let named = FeatureSet.EMPTY;
    let used = std.array_list.Managed(UsedFeature).init(allocator);
    let builtin_functions = std.array_list.Managed(u32).init(allocator);

    let idx: usize = 0;
    for (record of features) {
        const feat_opt = records.featureOf(record.feature);
        if (feat_opt == null) {
            used.deinit();
            builtin_functions.deinit();
            return UsedFeatures.initDefault(allocator);
        }
        const feature = feat_opt.?;
        if (feature == .BuiltinFunctions && records.builtinOf(record.builtin) != null) {
            builtin_functions.append(record.builtin)?;
            idx += 1;
            continue;
        }
        const may_enter = isEnteredByBunBuild(record) && !namesBunBuild(record);
        if (record.kind == .NamedAtRunTime || may_enter) { idx += 1; continue; }
        const is_named = record.kind == .Named || record.kind == .FoundByName;
        if (is_named) named.insert(feature);
        if (seen.contains(feature) || (!is_named && only_when_named.contains(feature))) {
            idx += 1;
            continue;
        }
        seen.insert(feature);
        used.append(UsedFeature{ feature: feature, witness: witnessAt(idx), is_named: is_named })?;
        idx += 1;
    }

    const empty_u32_ctx: void = undefined;
    std.mem.sort(u32, builtin_functions.items, empty_u32_ctx, std.sort.asc(u32));
    for (*entry of used.items) entry.is_named = named.contains(entry.feature);

    let causes = std.array_list.Managed(UnseenCode).init(allocator);
    let uidx: usize = 0;
    for (u_rec of unseen) {
        causes.append(UnseenCode{ cause: causeOf(u_rec.cause), witness: witnessAt(uidx) })?;
        uidx += 1;
    }

    let any_bun_build = false;
    let any_test = unseen.len > 0;
    for (record of features) {
        if (namesBunBuild(record)) any_bun_build = true;
        if (leadsToTestRunner(record)) any_test = true;
    }

    return UsedFeatures{
        features: move used,
        causes: move causes,
        locales: usedLocales(allocator, locales, text_buf)?,
        starts_workers_from_unseen_code: true,
        names_bun_build: any_bun_build,
        can_reach_test_runner: any_test,
        builtin_functions: move builtin_functions,
    };
}

fn isEnteredByBunBuild(record: FeatureUseRecord): bool {
    const builtin_opt = records.builtinOf(record.builtin);
    const builtin_ok = if (b := builtin_opt) b.toWire() == BUN_BUILD_BUILTIN_WIRE else true;
    if (!builtin_ok) return false;
    if (f := records.featureOf(record.feature)) return Feature.allOutsideCompiledPrograms().contains(f);
    return false;
}

fn namesBunBuild(record: FeatureUseRecord): bool {
    return record.kind == .Named && records.builtinOf(record.builtin) != null && isEnteredByBunBuild(record);
}

fn leadsToTestRunner(record: FeatureUseRecord): bool {
    const feat_opt = records.featureOf(record.feature);
    if (feat_opt == null || feat_opt.? != .Test) return false;
    if (record.kind == .Named || record.kind == .FoundByName) return true;
    return records.builtinOf(record.builtin) == null;
}

pub fn causeOf(cause: EngineUnseenCodeCause): UnseenCodeCause {
    return switch (cause) {
        .Unknown => .ReportMissing,
        .EvaluatesText => .EvaluatesText,
        .ImportsUncompiledModule => .ImportsUncompiledCode,
        .LoadsModuleByName => .LoadsModuleByName,
        .LoadsCodeByName => .LoadsCodeByName,
        .RunsUnseenCode => .RunsUnseenCode,
        .RunsMachineCode => .RunsMachineCode,
        .OptionAdmitsCode => .OptionAdmitsCode,
        .FlowResultDisabled => .FlowResultDisabled,
    };
}

fn localeTagLessThan(ctx: void, lhs: LocaleTag, rhs: LocaleTag): bool {
    * = ctx;
    return std.mem.order(u8, lhs.bytes.items, rhs.bytes.items) == .lt;
}

fn usedLocales(allocator: std.mem.Allocator, locales: []const LocaleUseRecord, text_buf: []const u8): UsedLocales! {
    let tags = std.array_list.Managed(LocaleTag).init(allocator);
    let idx: usize = 0;
    for (record of locales) {
        switch (record.kind) {
            .Constant => {
                const start = @as(usize, record.tag.offset);
                const end = @min(start + @as(usize, record.tag.length), text_buf.len);
                let tag_bytes = std.array_list.Managed(u8).init(allocator);
                if (start < end) tag_bytes.appendSlice(text_buf[start..end])?;
                tags.append(LocaleTag{ bytes: move tag_bytes })?;
            },
            .HostDefault, .Unknown => {
                for (*t of tags.items) t.~init();
                tags.deinit();
                return UsedLocales{ Unknown: witnessAt(idx) };
            },
        }
        idx += 1;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(LocaleTag, tags.items, empty_ctx, localeTagLessThan);
    let write_idx: usize = 0;
    for (read_idx of 0..tags.items.len) {
        if (write_idx > 0 && std.mem.eql(u8, tags.items[write_idx - 1].bytes.items, tags.items[read_idx].bytes.items)) {
            tags.items[read_idx].~init();
            continue;
        }
        if (write_idx != read_idx) tags.items[write_idx] = tags.items[read_idx];
        write_idx += 1;
    }
    tags.shrinkRetainingCapacity(write_idx);
    return UsedLocales{ Listed: move tags };
}

pub fn witnessAt(index: usize): WitnessIndex? {
    if (index > std.math.maxInt(u32)) return null;
    return WitnessIndex{ index: @as(u32, @intCast(index)) };
}
