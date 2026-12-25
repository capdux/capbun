// Source: bun-v1.5.0 src/aot/engine/used_features/tests.rs | Eco: decouple

pub const ABSENT_WORD: u32 = 0xFFFF_FFFF;
pub const TEXT_POOL: []const u8 = "frdeen-US";

pub struct TextRange {
    offset: u32,
    length: u32,
}

pub const FR: TextRange = TextRange{ offset: 0, length: 2 };
pub const DE: TextRange = TextRange{ offset: 2, length: 2 };
pub const EN_US: TextRange = TextRange{ offset: 4, length: 5 };
pub const NO_TEXT: TextRange = TextRange{ offset: 0, length: 0 };

pub enum Feature: u16 {
    RegExp = 0,
    Fetch = 1,
    IntlCollation = 2,
    Temporal = 3,
    IntlSegmenter = 4,
    WebAssembly = 5,
    ShadowRealm = 6,
    Test = 7,
    Bundler = 8,
    Check = 9,

    fn needsNoName(): bool {
        return _ == .RegExp || _ == .ShadowRealm;
    }

    fn fromWord(word: u32): Feature? {
        if (word == 0) return .RegExp;
        if (word == 1) return .Fetch;
        if (word == 2) return .IntlCollation;
        if (word == 3) return .Temporal;
        if (word == 4) return .IntlSegmenter;
        if (word == 5) return .WebAssembly;
        if (word == 6) return .ShadowRealm;
        if (word == 7) return .Test;
        if (word == 8) return .Bundler;
        if (word == 9) return .Check;
        return null;
    }
}

pub enum FeatureUseKind: u8 {
    Named,
    Unnamed,
    NamedAtRunTime,
    FoundByName,
}

pub enum BuiltinWire: u32 {
    None = 0xFFFF_FFFF,
    BunJest = 1,
    ExpectAddEqualityTesters = 2,
    BunBuild = 3,
    BunServe = 4,
}

pub enum EngineCause: u8 {
    Unknown,
    EvaluatesText,
    ImportsUncompiledModule,
    LoadsModuleByName,
    RunsUnseenCode,
    OptionAdmitsCode,
    FlowResultDisabled,
    RunsMachineCode,
    LoadsCodeByName,
}

pub enum UnseenCodeCause: u8 {
    ReportMissing,
    EvaluatesText,
    ImportsUncompiledCode,
    LoadsModuleByName,
    RunsUnseenCode,
    OptionAdmitsCode,
    FlowResultDisabled,
    RunsMachineCode,
    LoadsCodeByName,
}

pub enum LocaleUseKind: u8 {
    Constant,
    HostDefault,
    Unknown,
}

pub struct FeatureUseRecord {
    feature: u32,
    builtin: u32,
    kind: FeatureUseKind,
}

pub struct UnseenCodeRecord {
    cause: EngineCause,
}

pub struct LocaleUseRecord {
    kind: LocaleUseKind,
    tag: TextRange,
}

pub struct UsedFeature {
    feature: Feature,
    witness: u32?,
    is_named: bool,
}

pub struct UnseenCode {
    cause: UnseenCodeCause,
    witness: u32?,
}

pub struct UsedFeatures {
    allocator: std.mem.Allocator,
    features: std.array_list.Managed(UsedFeature),
    causes: std.array_list.Managed(UnseenCode),
    locales_unknown: bool,
    locales_unknown_witness: u32?,
    locale_tags: std.array_list.Managed([]const u8),
    starts_workers_from_unseen_code: bool,
    names_bun_build: bool,
    can_reach_test_runner: bool,

    static fn initDefault(allocator: std.mem.Allocator): UsedFeatures! {
        let uf = UsedFeatures{
            allocator: allocator,
            features: std.array_list.Managed(UsedFeature).init(allocator),
            causes: std.array_list.Managed(UnseenCode).init(allocator),
            locales_unknown: true,
            locales_unknown_witness: null,
            locale_tags: std.array_list.Managed([]const u8).init(allocator),
            starts_workers_from_unseen_code: true,
            names_bun_build: false,
            can_reach_test_runner: true,
        };
        errdefer uf.~init();
        uf.causes.append(UnseenCode{ cause: .ReportMissing, witness: null })?;
        return uf;
    }

    ~init() {
        _.features.deinit();
        _.causes.deinit();
        _.locale_tags.deinit();
    }

    fn uses(feat: Feature): bool {
        for (item of _.features.items) {
            if (item.feature == feat) return true;
        }
        return false;
    }

    fn names(feat: Feature): bool {
        for (item of _.features.items) {
            if (item.feature == feat && item.is_named) return true;
        }
        return false;
    }
}

pub fn causeOf(c: EngineCause): UnseenCodeCause {
    if (c == .Unknown) return .ReportMissing;
    if (c == .EvaluatesText) return .EvaluatesText;
    if (c == .ImportsUncompiledModule) return .ImportsUncompiledCode;
    if (c == .LoadsModuleByName) return .LoadsModuleByName;
    if (c == .RunsUnseenCode) return .RunsUnseenCode;
    if (c == .OptionAdmitsCode) return .OptionAdmitsCode;
    if (c == .FlowResultDisabled) return .FlowResultDisabled;
    if (c == .RunsMachineCode) return .RunsMachineCode;
    return .LoadsCodeByName;
}

fn slicePool(range: TextRange): []const u8 {
    return TEXT_POOL[range.offset .. range.offset + range.length];
}

pub fn fromRecords(
    allocator: std.mem.Allocator,
    feature_recs: []const FeatureUseRecord,
    unseen_recs: []const UnseenCodeRecord,
    locale_recs: []const LocaleUseRecord,
): UsedFeatures! {
    let out = UsedFeatures{
        allocator: allocator,
        features: std.array_list.Managed(UsedFeature).init(allocator),
        causes: std.array_list.Managed(UnseenCode).init(allocator),
        locales_unknown: false,
        locales_unknown_witness: null,
        locale_tags: std.array_list.Managed([]const u8).init(allocator),
        starts_workers_from_unseen_code: true,
        names_bun_build: false,
        can_reach_test_runner: unseen_recs.len > 0,
    };
    errdefer out.~init();

    let idx: u32 = 0;
    for (rec of feature_recs) {
        const feat_opt = Feature.fromWord(rec.feature);
        if (feat_opt == null) {
            out.~init();
            return UsedFeatures.initDefault(allocator);
        }
        const feat = feat_opt.?;
        if (feat == .Test) {
            if (rec.builtin == @intFromEnum(BuiltinWire.ExpectAddEqualityTesters)) {
                if (rec.kind == .Named || rec.kind == .FoundByName) out.can_reach_test_runner = true;
            } else {
                out.can_reach_test_runner = true;
            }
        }
        if (feat == .Check) {
            if (rec.builtin == @intFromEnum(BuiltinWire.BunBuild) && rec.kind == .Named) {
                out.names_bun_build = true;
            } else {
                idx += 1;
                continue;
            }
        }
        if (rec.kind == .NamedAtRunTime) {
            idx += 1;
            continue;
        }
        if (rec.kind == .Unnamed && !feat.needsNoName()) {
            idx += 1;
            continue;
        }
        const is_named = rec.kind == .Named || rec.kind == .FoundByName;
        let found = false;
        for (*existing of out.features.items) {
            if (existing.feature == feat) {
                if (is_named) existing.is_named = true;
                found = true;
                break;
            }
        }
        if (!found) {
            out.features.append(UsedFeature{ feature: feat, witness: idx, is_named: is_named })?;
        }
        idx += 1;
    }

    let u_idx: u32 = 0;
    for (u of unseen_recs) {
        out.causes.append(UnseenCode{ cause: causeOf(u.cause), witness: u_idx })?;
        u_idx += 1;
    }

    let l_idx: u32 = 0;
    for (loc of locale_recs) {
        if (loc.kind != .Constant) {
            if (!out.locales_unknown) {
                out.locales_unknown = true;
                out.locales_unknown_witness = l_idx;
                out.locale_tags.clearRetainingCapacity();
            }
        } else if (!out.locales_unknown) {
            const tag = slicePool(loc.tag);
            let dup = false;
            for (t of out.locale_tags.items) {
                if (std.mem.eql(u8, t, tag)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) out.locale_tags.append(tag)?;
        }
        l_idx += 1;
    }

    // Insertion sort locale tags lexicographically.
    let a: usize = 1;
    while (a < out.locale_tags.items.len) : (a += 1) {
        const key = out.locale_tags.items[a];
        let b = a;
        while (b > 0 && std.mem.order(u8, key, out.locale_tags.items[b - 1]) == .lt) : (b -= 1) {
            out.locale_tags.items[b] = out.locale_tags.items[b - 1];
        }
        out.locale_tags.items[b] = key;
    }
    return out;
}

fn useOf(feat: Feature): FeatureUseRecord {
    return FeatureUseRecord{ feature: @intFromEnum(feat), builtin: ABSENT_WORD, kind: .Named };
}

fn unnamedUseOf(feat: Feature): FeatureUseRecord {
    return FeatureUseRecord{ feature: @intFromEnum(feat), builtin: ABSENT_WORD, kind: .Unnamed };
}

pub fn testFeaturesFirstWitnessUnnamedAndRuntime()! {
    const allocator = std.testing.allocator;
    const empty_u: [0]UnseenCodeRecord = undefined;
    const empty_l: [0]LocaleUseRecord = undefined;

    const recs: [5]FeatureUseRecord = [useOf(.RegExp), useOf(.RegExp), useOf(.Fetch), useOf(.RegExp), useOf(.Fetch)];
    const found = fromRecords(allocator, recs[0..], empty_u[0..], empty_l[0..])?;
    std.testing.expectEqual(@as(usize, 2), found.features.items.len)?;
    std.testing.expectEqual(@as(u32, 0), found.features.items[0].witness.?)?;
    std.testing.expectEqual(@as(u32, 2), found.features.items[1].witness.?)?;

    const unnamed_recs: [6]FeatureUseRecord = [
        unnamedUseOf(.RegExp),
        unnamedUseOf(.IntlCollation),
        unnamedUseOf(.Temporal),
        unnamedUseOf(.IntlSegmenter),
        useOf(.IntlSegmenter),
        unnamedUseOf(.WebAssembly),
    ];
    const u_found = fromRecords(allocator, unnamed_recs[0..], empty_u[0..], empty_l[0..])?;
    std.testing.expectEqual(@as(usize, 2), u_found.features.items.len)?;
    std.testing.expect(!u_found.features.items[0].is_named)?;
    std.testing.expect(u_found.features.items[1].is_named)?;

    const promoted_recs: [3]FeatureUseRecord = [unnamedUseOf(.ShadowRealm), unnamedUseOf(.RegExp), useOf(.ShadowRealm)];
    const p_found = fromRecords(allocator, promoted_recs[0..], empty_u[0..], empty_l[0..])?;
    std.testing.expect(p_found.names(.ShadowRealm))?;
    std.testing.expect(!p_found.names(.RegExp))?;
    std.testing.expect(!p_found.names(.Fetch))?;
}

pub fn testUndeclaredCausesLocalesAndTestRunner()! {
    const allocator = std.testing.allocator;
    const empty_u: [0]UnseenCodeRecord = undefined;
    const empty_l: [0]LocaleUseRecord = undefined;
    const empty_f: [0]FeatureUseRecord = undefined;

    const bad_rec: [1]FeatureUseRecord = [FeatureUseRecord{ feature: ABSENT_WORD, builtin: ABSENT_WORD, kind: .Named }];
    const def = fromRecords(allocator, bad_rec[0..], empty_u[0..], empty_l[0..])?;
    std.testing.expectEqual(UnseenCodeCause.ReportMissing, def.causes.items[0].cause)?;
    std.testing.expect(def.locales_unknown && def.can_reach_test_runner)?;

    std.testing.expectEqual(UnseenCodeCause.ImportsUncompiledCode, causeOf(.ImportsUncompiledModule))?;
    std.testing.expectEqual(UnseenCodeCause.LoadsCodeByName, causeOf(.LoadsCodeByName))?;

    const loc_recs: [5]LocaleUseRecord = [
        LocaleUseRecord{ kind: .Constant, tag: FR },
        LocaleUseRecord{ kind: .Constant, tag: EN_US },
        LocaleUseRecord{ kind: .Constant, tag: DE },
        LocaleUseRecord{ kind: .Constant, tag: FR },
        LocaleUseRecord{ kind: .Constant, tag: EN_US },
    ];
    const locs = fromRecords(allocator, empty_f[0..], empty_u[0..], loc_recs[0..])?;
    std.testing.expectEqual(@as(usize, 3), locs.locale_tags.items.len)?;
    std.testing.expectEqualStrings("de", locs.locale_tags.items[0])?;
    std.testing.expectEqualStrings("en-US", locs.locale_tags.items[1])?;
    std.testing.expectEqualStrings("fr", locs.locale_tags.items[2])?;

    const host_locs: [2]LocaleUseRecord = [
        LocaleUseRecord{ kind: .Constant, tag: DE },
        LocaleUseRecord{ kind: .HostDefault, tag: NO_TEXT },
    ];
    const h_out = fromRecords(allocator, empty_f[0..], empty_u[0..], host_locs[0..])?;
    std.testing.expect(h_out.locales_unknown && h_out.locales_unknown_witness.? == 1)?;

    const build_recs: [2]FeatureUseRecord = [
        FeatureUseRecord{ feature: @intFromEnum(Feature.Bundler), builtin: @intFromEnum(BuiltinWire.BunBuild), kind: .Named },
        FeatureUseRecord{ feature: @intFromEnum(Feature.Check), builtin: @intFromEnum(BuiltinWire.BunBuild), kind: .Named },
    ];
    const b_out = fromRecords(allocator, build_recs[0..], empty_u[0..], empty_l[0..])?;
    std.testing.expect(b_out.names_bun_build && b_out.uses(.Bundler) && b_out.names(.Check))?;
}
