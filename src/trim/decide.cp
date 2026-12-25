// Source: bun-v1.5.0 src/trim/decide.rs | Eco: decouple
//! Feature retention decision engine for executable trimming.
//! Computes seed features, transitive closure over `FeatureEdges` and `NEEDED_ALONG_WITH`,
//! and deterministic sorted retention reasons with RAII ownership.

import edges_mod from "./edges.cp";
import rf_mod from "./removable_features/mod.cp";

pub const EdgeStrength = edges_mod.EdgeStrength;
pub const FeatureEdge = edges_mod.FeatureEdge;
pub const BuiltinNeed = edges_mod.BuiltinNeed;
pub const FeatureEdges = edges_mod.FeatureEdges;
pub const OwnedVec = edges_mod.OwnedVec;
pub const EdgeVec = edges_mod.EdgeVec;
pub const NeedVec = edges_mod.NeedVec;
pub const EnteredFrom = rf_mod.EnteredFrom;
pub const Removal = rf_mod.Removal;

const WORD_BITS: usize = 64;
const WORD_COUNT: usize = 8;
pub const FEATURE_INDEX_LIMIT: usize = 512;
pub const FEATURE_FIRST_EMBEDDER_INDEX: u16 = 128;

/// Fine-grained removable feature identifier covering engine (< 128) and embedder (>= 128) features.
pub enum Feature: u16 {
    Jit = 0, CliOptions = 1, Interpreter = 2, RuntimeTranspiler = 3,
    MapAndSetOperations = 4, ProxyOperations = 5, RegExp = 6, DataView = 7,
    StringNormalize = 8, Date = 9, JsonParse = 10, BuiltinSourceText = 11,
    BuiltinFunctions = 12, WebAssembly = 13, Inspector = 14, IntlCollation = 15,
    IntlSegmenter = 16, IntlLocale = 17, Temporal = 18, ShadowRealm = 19,
    Profilers = 20,

    Tools = 128, ImageCompiler = 129, Sql = 130, Valkey = 131,
    Test = 132, Bundler = 133, WorkerConstructor = 134, HtmlRewriter = 135,
    BundledRootCerts = 136, Bunfig = 137, CrashReport = 138, HttpClient = 139,
    DataFileLoaders = 140, FileResolution = 141, Plugin = 142, ModuleFailureOperations = 143,
    Cookie = 144, Cron = 145, S3Client = 146, PostMessage = 147,
    MessageChannel = 148, StructuredClone = 149, Check = 150, AotCompiler = 151,
    Tls = 152, HotReload = 153, Glob = 154, NativeAddons = 155,
    BunFile = 156, Sqlite = 157, SqliteExtensions = 158, Ffi = 159,
    Serve = 160, Install = 161, Lint = 162, Hash = 163,
    Color = 164, Toml = 165, Yaml = 166,

    fn index(): u16 { return @intFromEnum(_); }
    fn isEngine(): bool { return _.index() < FEATURE_FIRST_EMBEDDER_INDEX; }
    fn min(other: Feature): Feature { return if (_.index() <= other.index()) _ else other; }

    fn enteredFrom(): EnteredFrom {
        return switch (_) {
            .Jit, .CliOptions, .BundledRootCerts, .Bunfig, .CrashReport, .Profilers => .Startup,
            .Tools, .ImageCompiler, .Check, .AotCompiler, .Install, .Lint => .CommandLine,
            .MapAndSetOperations, .ProxyOperations => .CompiledCode,
            else => .Program,
        };
    }

    static fn fromIndex(idx: u16): Feature? {
        let lo: usize = 0;
        let hi: usize = ALL_FEATURES.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_idx = ALL_FEATURES[mid].index();
            if (mid_idx == idx) return ALL_FEATURES[mid];
            if (mid_idx < idx) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    static fn allEnteredFrom(origin: EnteredFrom): FeatureSet {
        let set = FeatureSet.EMPTY;
        for (f of ALL_FEATURES) { if (f.enteredFrom() == origin) set.insert(f); }
        return set;
    }

    static fn allOutsideCompiledPrograms(): FeatureSet {
        let features = Feature.allEnteredFrom(.CommandLine);
        features.insert(.Jit);
        return features;
    }

    static fn allThatLeaveUnasked(): FeatureSet {
        let features = Feature.allOutsideCompiledPrograms();
        features.unionWith(Feature.allEnteredFrom(.CompiledCode));
        features.insert(.Test);
        return features;
    }
}

pub const ALL_FEATURES = [
    Feature.Jit, Feature.CliOptions, Feature.Interpreter, Feature.RuntimeTranspiler,
    Feature.MapAndSetOperations, Feature.ProxyOperations, Feature.RegExp, Feature.DataView,
    Feature.StringNormalize, Feature.Date, Feature.JsonParse, Feature.BuiltinSourceText,
    Feature.BuiltinFunctions, Feature.WebAssembly, Feature.Inspector, Feature.IntlCollation,
    Feature.IntlSegmenter, Feature.IntlLocale, Feature.Temporal, Feature.ShadowRealm,
    Feature.Profilers, Feature.Tools, Feature.ImageCompiler, Feature.Sql, Feature.Valkey,
    Feature.Test, Feature.Bundler, Feature.WorkerConstructor, Feature.HtmlRewriter,
    Feature.BundledRootCerts, Feature.Bunfig, Feature.CrashReport, Feature.HttpClient,
    Feature.DataFileLoaders, Feature.FileResolution, Feature.Plugin, Feature.ModuleFailureOperations,
    Feature.Cookie, Feature.Cron, Feature.S3Client, Feature.PostMessage, Feature.MessageChannel,
    Feature.StructuredClone, Feature.Check, Feature.AotCompiler, Feature.Tls, Feature.HotReload,
    Feature.Glob, Feature.NativeAddons, Feature.BunFile, Feature.Sqlite, Feature.SqliteExtensions,
    Feature.Ffi, Feature.Serve, Feature.Install, Feature.Lint, Feature.Hash, Feature.Color,
    Feature.Toml, Feature.Yaml,
];

/// Coarse user-facing trim feature groups mapped to `FeatureSet`.
pub enum TrimFeature: u16 {
    Jit = 0,
    Cli = 1,
    Interpreter = 2,
    HtmlRewriter = 3,
    Intl = 4,
    Temporal = 5,
    Webassembly = 6,
    Test = 7,
    Sqlite = 8,
    Bundler = 9,
    Aot = 10,
    Ffi = 11,
    NativeAddons = 12,
    Sql = 13,
    BundledRootCerts = 14,

    fn features(): FeatureSet {
        return switch (_) {
            .Jit => FeatureSet.fromSlice(&TRIM_JIT),
            .Cli => FeatureSet.fromSlice(&TRIM_CLI),
            .Interpreter => FeatureSet.fromSlice(&TRIM_INTERPRETER),
            .HtmlRewriter => FeatureSet.fromSlice(&TRIM_HTML_REWRITER),
            .Intl => FeatureSet.fromSlice(&TRIM_INTL),
            .Temporal => FeatureSet.fromSlice(&TRIM_TEMPORAL),
            .Webassembly => FeatureSet.fromSlice(&TRIM_WASM),
            .Test => FeatureSet.fromSlice(&TRIM_TEST),
            .Sqlite => FeatureSet.fromSlice(&TRIM_SQLITE),
            .Bundler => FeatureSet.fromSlice(&TRIM_BUNDLER),
            .Aot => FeatureSet.fromSlice(&TRIM_AOT),
            .Ffi => FeatureSet.fromSlice(&TRIM_FFI),
            .NativeAddons => FeatureSet.fromSlice(&TRIM_NATIVE_ADDONS),
            .Sql => FeatureSet.fromSlice(&TRIM_SQL),
            .BundledRootCerts => FeatureSet.fromSlice(&TRIM_ROOT_CERTS),
        };
    }
}

const TRIM_JIT: [1]Feature = [Feature.Jit];
const TRIM_CLI: [2]Feature = [Feature.Tools, Feature.ImageCompiler];
const TRIM_INTERPRETER: [4]Feature = [
    Feature.Interpreter,
    Feature.RuntimeTranspiler,
    Feature.DataFileLoaders,
    Feature.BuiltinSourceText,
];
const TRIM_HTML_REWRITER: [1]Feature = [Feature.HtmlRewriter];
const TRIM_INTL: [3]Feature = [Feature.IntlCollation, Feature.IntlSegmenter, Feature.IntlLocale];
const TRIM_TEMPORAL: [1]Feature = [Feature.Temporal];
const TRIM_WASM: [1]Feature = [Feature.WebAssembly];
const TRIM_TEST: [1]Feature = [Feature.Test];
const TRIM_SQLITE: [2]Feature = [Feature.Sqlite, Feature.SqliteExtensions];
const TRIM_BUNDLER: [1]Feature = [Feature.Bundler];
const TRIM_AOT: [1]Feature = [Feature.AotCompiler];
const TRIM_FFI: [1]Feature = [Feature.Ffi];
const TRIM_NATIVE_ADDONS: [1]Feature = [Feature.NativeAddons];
const TRIM_SQL: [1]Feature = [Feature.Sql];
const TRIM_ROOT_CERTS: [1]Feature = [Feature.BundledRootCerts];

pub fn featuresRunningUncompiledCode(): FeatureSet {
    return TrimFeature.Interpreter.features();
}

/// Iterator yielding set features in ascending `Feature.index()` order.
pub struct FeatureSetIter {
    set: FeatureSet,
    pos: usize = 0,

    fn next(*_): Feature? {
        while (_.pos < ALL_FEATURES.len) {
            const feature = ALL_FEATURES[_.pos];
            _.pos += 1;
            if (_.set.contains(feature)) return feature;
        }
        return null;
    }
}

/// Compact 512-bit bitset of removable features.
pub struct FeatureSet {
    words: [WORD_COUNT]u64 = [0, 0, 0, 0, 0, 0, 0, 0],

    static const EMPTY: FeatureSet = FeatureSet{ words: [0, 0, 0, 0, 0, 0, 0, 0] };

    static fn fromSlice(features: []const Feature): FeatureSet {
        let set = FeatureSet.EMPTY;
        for (f of features) set.insert(f);
        return set;
    }

    static fn all(): FeatureSet { return FeatureSet.fromSlice(&ALL_FEATURES); }

    fn insert(*_, feature: Feature) {
        const idx = @as(usize, feature.index());
        _.words[idx / WORD_BITS] |= (@as(u64, 1) << @as(u6, @intCast(idx % WORD_BITS)));
    }

    fn remove(*_, feature: Feature) {
        const idx = @as(usize, feature.index());
        _.words[idx / WORD_BITS] &= ~(@as(u64, 1) << @as(u6, @intCast(idx % WORD_BITS)));
    }

    fn contains(feature: Feature): bool {
        const idx = @as(usize, feature.index());
        return (_.words[idx / WORD_BITS] & (@as(u64, 1) << @as(u6, @intCast(idx % WORD_BITS)))) != 0;
    }

    fn unionWith(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) _.words[i] |= other.words[i];
    }

    fn subtract(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) _.words[i] &= ~other.words[i];
    }

    fn intersects(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) { if ((_.words[i] & other.words[i]) != 0) return true; }
        return false;
    }

    fn isSubsetOf(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) { if ((_.words[i] & ~other.words[i]) != 0) return false; }
        return true;
    }

    fn eql(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) { if (_.words[i] != other.words[i]) return false; }
        return true;
    }

    fn isEmpty(): bool { return _.eql(FeatureSet.EMPTY); }

    fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) total += @as(usize, @popCount(_.words[i]));
        return total;
    }

    fn iter(): FeatureSetIter { return FeatureSetIter{ set: _, pos: 0 }; }
}

/// Runtime requirement kind attached to an option or executable setting.
pub union(enum) RuntimeRequirement {
    Nothing,
    Feature: Feature,
    WholeRuntime,
    RuntimeCode,

    fn isNothing(): bool {
        return switch (_) {
            .Nothing => true,
            else => false,
        };
    }

    fn requiredFeatures(): FeatureSet {
        return switch (_) {
            .Nothing => FeatureSet.EMPTY,
            .Feature f => {
                const single: [1]Feature = [f];
                return FeatureSet.fromSlice(&single);
            },
            .WholeRuntime, .RuntimeCode => Feature.allEnteredFrom(.Program),
        };
    }
}

/// RAII owned byte slice (replaces Rust `Box<[u8]>`).
pub struct OwnedBytes {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,

    static fn empty(): OwnedBytes { return OwnedBytes{ ptr: null, len_val: 0 }; }

    static fn fromSlice(bytes: []const u8): OwnedBytes {
        if (bytes.len == 0) return OwnedBytes.empty();
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, bytes.len) catch @panic("OOM");
            @memcpy(mem, bytes);
            return OwnedBytes{ ptr: mem.ptr, len_val: bytes.len };
        }
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn clone(): OwnedBytes { return OwnedBytes.fromSlice(_.slice()); }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.len_val]); } }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

pub struct OptionRequirement {
    requirement: RuntimeRequirement,
    label: OwnedBytes,

    static fn init(requirement: RuntimeRequirement, label: []const u8): OptionRequirement {
        return OptionRequirement{ requirement: requirement, label: OwnedBytes.fromSlice(label) };
    }

    fn clone(): OptionRequirement {
        return OptionRequirement{ requirement: _.requirement, label: _.label.clone() };
    }
}

/// RAII growable list of `OptionRequirement` with cascading element destruction.
pub struct OptionRequirementVec {
    ptr: ([*]OptionRequirement!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OptionRequirementVec { return OptionRequirementVec{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const OptionRequirement {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn push(*_, move item: OptionRequirement) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(OptionRequirement, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap_val]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].label.~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// RAII growable list of `OwnedBytes` (for locale tags and request locales).
pub struct OwnedBytesVec {
    ptr: ([*]OwnedBytes!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBytesVec { return OwnedBytesVec{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const OwnedBytes {
        if (_.len_val == 0) return [];
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn push(*_, move item: OwnedBytes) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                let new_mem = std.heap.c_allocator.alloc(OwnedBytes, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap_val]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap_val = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe { p[_.len_val] = move item; }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (*p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) { unsafe { p[i].~init(); } }
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct ExecutableSettings {
    autoloads_bunfig: bool = false,
    autoloads_package_json: bool = false,
    autoloads_tsconfig: bool = false,
    embeds_source_maps: bool = false,
    exec_argv: OptionRequirementVec = OptionRequirementVec.init(),

    static fn default(): ExecutableSettings {
        return ExecutableSettings{};
    }
}

pub fn collectRequirements(settings: ExecutableSettings): OptionRequirementVec {
    let out = OptionRequirementVec.init();
    if (settings.autoloads_bunfig) {
        out.push(OptionRequirement.init(RuntimeRequirement{ Feature: .Bunfig }, "autoloadBunfig"));
    }
    if (settings.autoloads_package_json) {
        out.push(OptionRequirement.init(RuntimeRequirement{ Feature: .DataFileLoaders }, "autoloadPackageJson"));
    }
    if (settings.autoloads_tsconfig) {
        out.push(OptionRequirement.init(RuntimeRequirement{ Feature: .DataFileLoaders }, "autoloadTsconfig"));
    }
    if (settings.embeds_source_maps) {
        out.push(OptionRequirement.init(RuntimeRequirement{ Feature: .Profilers }, "sourcemap"));
    }
    for (entry of settings.exec_argv.slice()) {
        if (!entry.requirement.isNothing()) {
            out.push(entry.clone());
        }
    }
    return out;
}

pub struct WitnessIndex {
    value: u32,
    fn eql(other: WitnessIndex): bool { return _.value == other.value; }
}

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
    .ProgramNotCompiled, .ReportMissing, .FlowResultDisabled, .EvaluatesText,
    .ImportsUncompiledCode, .LoadsModuleByName, .LoadsCodeByName,
    .RunsUnseenCode, .RunsMachineCode, .OptionAdmitsCode,
];

pub struct UnseenCode { cause: UnseenCodeCause, witness: WitnessIndex? = null }

pub struct UsedLocales {
    is_listed: bool = false,
    unknown_witness: WitnessIndex? = null,
    listed: OwnedBytesVec = OwnedBytesVec.init(),

    static fn unknown(witness: WitnessIndex?): UsedLocales {
        return UsedLocales{ is_listed: false, unknown_witness: witness, listed: OwnedBytesVec.init() };
    }

    static fn fromTags(tags: []const []const u8): UsedLocales {
        let vec = OwnedBytesVec.init();
        for (tag of tags) vec.push(OwnedBytes.fromSlice(tag));
        return UsedLocales{ is_listed: true, unknown_witness: null, listed: move vec };
    }
}

pub struct UsedFeatures {
    features: OwnedVec<UsedFeature> = OwnedVec<UsedFeature>.init(),
    causes: OwnedVec<UnseenCode> = OwnedVec<UnseenCode>.init(),
    locales: UsedLocales = UsedLocales.unknown(null),
    starts_workers_from_unseen_code: bool = true,
    names_bun_build: bool = false,
    can_reach_test_runner: bool = false,
    builtin_functions: OwnedVec<u32> = OwnedVec<u32>.init(),

    static fn withCause(cause: UnseenCodeCause): UsedFeatures {
        let causes = OwnedVec<UnseenCode>.init();
        causes.push(UnseenCode{ cause: cause, witness: null });
        return UsedFeatures{ causes: move causes, can_reach_test_runner: true };
    }

    static fn default(): UsedFeatures { return UsedFeatures.withCause(.ReportMissing); }

    static fn fromFeatures(list: []const Feature): UsedFeatures {
        let feats = OwnedVec<UsedFeature>.init();
        let has_bundler = false;
        let has_test = false;
        for (f of list) {
            feats.push(UsedFeature{ feature: f, witness: null, is_named: true });
            if (f == .Bundler) has_bundler = true;
            if (f == .Test) has_test = true;
        }
        return UsedFeatures{
            features: move feats,
            names_bun_build: has_bundler,
            can_reach_test_runner: has_test,
        };
    }

    fn hasCause(cause: UnseenCodeCause): bool {
        for (unseen of _.causes.asSlice()) { if (unseen.cause == cause) return true; }
        return false;
    }

    fn uses(feature: Feature): bool {
        for (used of _.features.asSlice()) { if (used.feature == feature) return true; }
        return false;
    }

    fn canStartWorkerFromUnseenCode(): bool {
        return _.starts_workers_from_unseen_code && _.uses(.WorkerConstructor);
    }

    fn names(feature: Feature): bool {
        for (used of _.features.asSlice()) { if (used.feature == feature && used.is_named) return true; }
        return false;
    }
}

pub struct TrimRequest {
    removes_unused: bool = false,
    is_template: bool = false,
    logs: bool = false,
    has_locales: bool = false,
    allow: OwnedVec<TrimFeature> = OwnedVec<TrimFeature>.init(),
    remove: OwnedVec<TrimFeature> = OwnedVec<TrimFeature>.init(),
    remove_internal: OwnedVec<Feature> = OwnedVec<Feature>.init(),
    locales: OwnedBytesVec = OwnedBytesVec.init(),

    static fn default(): TrimRequest {
        return TrimRequest{};
    }

    fn isEnabled(): bool {
        return _.removes_unused ||
            !_.remove.isEmpty() ||
            !_.remove_internal.isEmpty() ||
            _.has_locales ||
            _.is_template;
    }
}

pub struct TrimInput {
    used: *const UsedFeatures!,
    settings: *const ExecutableSettings!,
    request: *const TrimRequest!,

    fn isProgramCompiled(): bool {
        const u = unsafe { _.used };
        return !u.hasCause(.ProgramNotCompiled);
    }

    fn removesAnything(): bool {
        const req = unsafe { _.request };
        return req.isEnabled() || _.isProgramCompiled();
    }
}

pub struct NeededByInfo {
    feature: Feature,
    strength: EdgeStrength,
}

pub union(enum) RetainReason {
    Allowed: TrimFeature,
    Used: WitnessIndex?,
    RequiredByOption: usize,
    AlwaysEntered,
    ReachableByUnseenCode: usize,
    NeededBy: NeededByInfo,
    NotRequested,

    fn eql(other: RetainReason): bool {
        return switch (_) {
            .Allowed a => switch (other) { .Allowed b => a == b, else => false },
            .Used a => switch (other) {
                .Used b => if (av := a) (if (bv := b) av.value == bv.value else false) else b == null,
                else => false,
            },
            .RequiredByOption a => switch (other) { .RequiredByOption b => a == b, else => false },
            .AlwaysEntered => switch (other) { .AlwaysEntered => true, else => false },
            .ReachableByUnseenCode a => switch (other) { .ReachableByUnseenCode b => a == b, else => false },
            .NeededBy a => switch (other) {
                .NeededBy b => a.feature == b.feature && a.strength == b.strength,
                else => false,
            },
            .NotRequested => switch (other) { .NotRequested => true, else => false },
        };
    }
}

pub struct Retained {
    feature: Feature,
    reason: RetainReason,
}

pub struct Decision {
    unused: FeatureSet,
    requested: FeatureSet,
    unretained: FeatureSet,
    retained: OwnedVec<Retained>,
    requirements: OptionRequirementVec,

    static fn empty(): Decision {
        return Decision{
            unused: FeatureSet.EMPTY,
            requested: FeatureSet.EMPTY,
            unretained: FeatureSet.EMPTY,
            retained: OwnedVec<Retained>.init(),
            requirements: OptionRequirementVec.init(),
        };
    }

    fn removed(): FeatureSet {
        return _.unused;
    }

    fn removalOf(feature: Feature): Removal {
        if (_.requested.contains(feature)) return .Requested;
        if (_.unused.contains(feature)) return .Unused;
        return .Present;
    }

    fn reasonOf(feature: Feature): RetainReason? {
        const list = _.retained.asSlice();
        const target = feature.index();
        let lo: usize = 0;
        let hi: usize = list.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_idx = list[mid].feature.index();
            if (mid_idx == target) return list[mid].reason;
            if (mid_idx < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    fn chainOf(feature: Feature): OwnedVec<Feature> {
        let chain = OwnedVec<Feature>.init();
        chain.push(feature);
        let current = feature;
        while (true) {
            const reason_opt = _.reasonOf(current);
            if (reason := reason_opt) {
                switch (reason) {
                    .NeededBy info => {
                        let seen = false;
                        for (existing of chain.asSlice()) {
                            if (existing == info.feature) {
                                seen = true;
                                break;
                            }
                        }
                        if (seen) break;
                        chain.push(info.feature);
                        current = info.feature;
                    },
                    else => break,
                }
            } else {
                break;
            }
        }
        return chain;
    }
}

// ============================================================================
// Core Decision Constants (matching src/trim/decide.rs)
// ============================================================================

const ALWAYS_ENTERED: [5]Feature = [
    Feature.BundledRootCerts,
    Feature.Bunfig,
    Feature.CliOptions,
    Feature.CrashReport,
    Feature.Profilers,
];

// No program names them. Whatever verifies a certificate reads them, so each feature with an edge to them keeps them.
const RETAINED_BY_EVERY_EDGE: Feature = Feature.BundledRootCerts;
// Where it has no such edge, what reads them is in code that every executable keeps, or the edges are not known.
const VERIFIES_CERTIFICATES: Feature = Feature.HttpClient;

const ENGINE_FEATURES_OUTSIDE_LANGUAGE: [3]Feature = [
    Feature.WebAssembly,
    Feature.Inspector,
    Feature.Profilers,
];

// Megabytes of code and data. Evaluated text and computed keys don't keep them: the program has to name them or list them in `allow`.
const RETAINED_BY_NAME: [3]TrimFeature = [
    TrimFeature.Intl,
    TrimFeature.Temporal,
    TrimFeature.Webassembly,
];

const TEST_RUNNER_RETAINED_BY_NAME: Feature = Feature.Test;
const LOADS_FILES_FROM_DISK: Feature = Feature.DataFileLoaders;

pub struct FeaturePair {
    first: Feature,
    needed: Feature,
}

// What is made with the first is guarded by the second as well, where the trim table has no edge that says so.
pub const NEEDED_ALONG_WITH: [13]FeaturePair = [
    FeaturePair{ first: LOADS_FILES_FROM_DISK, needed: Feature.JsonParse },
    FeaturePair{ first: LOADS_FILES_FROM_DISK, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.RuntimeTranspiler, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.Interpreter, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.Plugin, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.Test, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.ModuleFailureOperations, needed: Feature.FileResolution },
    FeaturePair{ first: Feature.Interpreter, needed: Feature.BuiltinFunctions },
    FeaturePair{ first: Feature.BuiltinSourceText, needed: Feature.BuiltinFunctions },
    FeaturePair{ first: Feature.Cookie, needed: Feature.Date },
    FeaturePair{ first: Feature.Cron, needed: Feature.Date },
    FeaturePair{ first: Feature.S3Client, needed: Feature.Date },
    FeaturePair{ first: Feature.Test, needed: Feature.Date },
];

const RUNS_FILES_FROM_DISK: [4]Feature = [
    LOADS_FILES_FROM_DISK,
    Feature.RuntimeTranspiler,
    Feature.Interpreter,
    Feature.BuiltinSourceText,
];

pub const STARTS_WORKERS: Feature = Feature.WorkerConstructor;

const ENTERED_BY_EACH_WORKER: [3]Feature = [
    Feature.PostMessage,
    Feature.MessageChannel,
    Feature.StructuredClone,
];

pub const CREATES_REALMS: Feature = Feature.ShadowRealm;
const RUNS_BUILTIN_MODULES_FROM_TEXT: Feature = Feature.RuntimeTranspiler;

const ENTERED_BY_BUNDLER: [4]Feature = [
    Feature.Check,
    Feature.AotCompiler,
    Feature.ImageCompiler,
    Feature.Jit,
];

struct RetainedFeatures {
    set: FeatureSet,
    reasons: OwnedVec<Retained>,

    static fn empty(): RetainedFeatures {
        return RetainedFeatures{
            set: FeatureSet.EMPTY,
            reasons: OwnedVec<Retained>.init(),
        };
    }

    fn insert(*_, feature: Feature, reason: RetainReason): bool {
        if (_.set.contains(feature)) return false;
        _.set.insert(feature);
        _.reasons.push(Retained{ feature: feature, reason: reason });
        return true;
    }

    fn insertSet(*_, features: FeatureSet, reason: RetainReason) {
        let iter = features.iter();
        while (feature := iter.next()) {
            * = _.insert(feature, reason);
        }
    }
}

/// Core decision entry point: computes unused, requested, unretained, and retained feature sets.
pub fn decide(input: TrimInput, edges: FeatureEdges): Decision {
    const request = unsafe { input.request };
    const settings = unsafe { input.settings };
    let requirements = collectRequirements(unsafe { settings.* });
    const removed = featuresThatRequestRemoves(unsafe { request.* });
    let retained = computeSeed(input, requirements.slice(), edges);
    retainWhatAllowedBuiltinsNeed(*retained, edges);
    if (!request.removes_unused) {
        retainAllAProgramCanEnter(*retained, input);
    }
    close(*retained, edges, removed);
    retainWhatItsExecutablesEnter(*retained, removed);
    close(*retained, edges, removed);

    let unretained = FeatureSet.EMPTY;
    if (request.removes_unused || input.isProgramCompiled()) {
        unretained = FeatureSet.all();
        unretained.subtract(retained.set);
    }
    let unused = unretained;
    for (feature of request.remove_internal.asSlice()) {
        unused.insert(feature);
    }
    // What the request names goes, whoever uses it and whatever needs it.
    let requested = FeatureSet.EMPTY;
    for (name of request.remove.asSlice()) {
        let iter = name.features().iter();
        while (feature := iter.next()) {
            requested.insert(feature);
            unused.insert(feature);
        }
    }

    let present = FeatureSet.all();
    present.subtract(unused);

    const { move reasons } = move retained;
    return Decision{
        unused: unused,
        requested: requested,
        unretained: unretained,
        retained: collectRetained(present, move reasons),
        requirements: move requirements,
    };
}

fn featuresThatRequestRemoves(request: TrimRequest): FeatureSet {
    let removed = FeatureSet.fromSlice(request.remove_internal.asSlice());
    for (name of request.remove.asSlice()) {
        removed.unionWith(name.features());
    }
    return removed;
}

fn computeSeed(
    input: TrimInput,
    requirements: []const OptionRequirement,
    edges: FeatureEdges,
): RetainedFeatures {
    const request = unsafe { input.request };
    const used = unsafe { input.used };
    let seed = RetainedFeatures.empty();
    // The first reason a feature gets stays, so this order is the priority of reasons.
    for (name of request.allow.asSlice()) {
        seed.insertSet(name.features(), RetainReason{ Allowed: name });
    }
    for (u of used.features.asSlice()) {
        * = seed.insert(u.feature, RetainReason{ Used: u.witness });
    }
    if (used.names(CREATES_REALMS)) {
        const reason = RetainReason{
            NeededBy: NeededByInfo{ feature: CREATES_REALMS, strength: .RecoverableGuard },
        };
        * = seed.insert(RUNS_BUILTIN_MODULES_FROM_TEXT, reason);
    }
    // Such a Worker runs its code like a file that is loaded by a computed path.
    if (used.canStartWorkerFromUnseenCode()) {
        const reason = RetainReason{
            NeededBy: NeededByInfo{ feature: STARTS_WORKERS, strength: .RecoverableGuard },
        };
        const features = featuresReachableBy(.LoadsCodeByName);
        seed.insertSet(features, reason);
        seed.insertSet(FeatureSet.fromSlice(&ENTERED_BY_EACH_WORKER), reason);
    }
    let opt_idx: usize = 0;
    while (opt_idx < requirements.len) : (opt_idx += 1) {
        const features = requirements[opt_idx].requirement.requiredFeatures();
        seed.insertSet(features, RetainReason{ RequiredByOption: opt_idx });
    }
    let edges_retain_certificates = false;
    for (edge of edges.leaving(VERIFIES_CERTIFICATES.index())) {
        if (edge.target == RETAINED_BY_EVERY_EDGE.index()) {
            edges_retain_certificates = true;
            break;
        }
    }
    for (feature of ALWAYS_ENTERED) {
        if (feature != RETAINED_BY_EVERY_EDGE || !edges_retain_certificates) {
            * = seed.insert(feature, .AlwaysEntered);
        }
    }
    const causes = used.causes.asSlice();
    let cause_idx: usize = 0;
    while (cause_idx < causes.len) : (cause_idx += 1) {
        const features = featuresReachableBy(causes[cause_idx].cause);
        seed.insertSet(features, RetainReason{ ReachableByUnseenCode: cause_idx });
    }
    return seed;
}

fn retainWhatAllowedBuiltinsNeed(retained: *RetainedFeatures, edges: FeatureEdges) {
    for (pair of edges.needsOfBuiltins()) {
        const feature_opt = Feature.fromIndex(pair.owner);
        const needed_opt = Feature.fromIndex(pair.needed);
        if (feature := feature_opt) {
            if (needed := needed_opt) {
                let is_allowed = false;
                for (kept of retained.reasons.asSlice()) {
                    if (kept.feature == feature) {
                        switch (kept.reason) {
                            .Allowed => {
                                is_allowed = true;
                                break;
                            },
                            else => {},
                        }
                    }
                }
                if (is_allowed) {
                    const reason = RetainReason{
                        NeededBy: NeededByInfo{ feature: feature, strength: .AbortingGuard },
                    };
                    * = retained.insert(needed, reason);
                }
            }
        }
    }
}

fn mayEnterAllOfBundler(input: TrimInput): bool {
    const used = unsafe { input.used };
    const request = unsafe { input.request };
    if (used.names_bun_build ||
        used.hasCause(.ReportMissing) ||
        used.hasCause(.FlowResultDisabled))
    {
        return true;
    }
    for (name of request.allow.asSlice()) {
        if (name.features().contains(.Bundler)) return true;
    }
    return false;
}

fn canEnterTestRunner(used: UsedFeatures): bool {
    return used.can_reach_test_runner ||
        used.uses(CREATES_REALMS) ||
        used.canStartWorkerFromUnseenCode();
}

fn retainWhatItsExecutablesEnter(retained: *RetainedFeatures, removed: FeatureSet) {
    if (retained.set.contains(.AotCompiler) && !removed.contains(.AotCompiler)) {
        const reason = RetainReason{
            NeededBy: NeededByInfo{ feature: .AotCompiler, strength: .RecoverableGuard },
        };
        retained.insertSet(Feature.allEnteredFrom(.CompiledCode), reason);
    }
}

fn retainAllAProgramCanEnter(retained: *RetainedFeatures, input: TrimInput) {
    const request = unsafe { input.request };
    const used = unsafe { input.used };
    const builds_executables = retained.set.contains(.Bundler) && mayEnterAllOfBundler(input);
    if (builds_executables) {
        const reason = RetainReason{
            NeededBy: NeededByInfo{ feature: .Bundler, strength: .RecoverableGuard },
        };
        for (feature of ENTERED_BY_BUNDLER) {
            * = retained.insert(feature, reason);
        }
    }
    let features = FeatureSet.all();
    features.subtract(Feature.allOutsideCompiledPrograms());
    if (!request.is_template) {
        features.subtract(Feature.allEnteredFrom(.CompiledCode));
        if (!builds_executables && !canEnterTestRunner(unsafe { used.* })) {
            const test_arr: [1]Feature = [Feature.Test];
            features.subtract(FeatureSet.fromSlice(&test_arr));
        }
    }
    retained.insertSet(features, .NotRequested);
}

pub fn featuresRetainedByName(): FeatureSet {
    let features = FeatureSet.EMPTY;
    for (name of RETAINED_BY_NAME) {
        features.unionWith(name.features());
    }
    features.insert(TEST_RUNNER_RETAINED_BY_NAME);
    return features;
}

fn featuresReachableBy(cause: UnseenCodeCause): FeatureSet {
    const program_features = Feature.allEnteredFrom(.Program);
    return switch (cause) {
        .ProgramNotCompiled => {
            let features = program_features;
            features.insert(.Jit);
            return features;
        },
        .ReportMissing => {
            let features = program_features;
            features.unionWith(Feature.allEnteredFrom(.CompiledCode));
            return features;
        },
        .FlowResultDisabled, .ImportsUncompiledCode, .OptionAdmitsCode => program_features,
        .EvaluatesText => featuresReachableByText(),
        .LoadsModuleByName => {
            const single: [1]Feature = [LOADS_FILES_FROM_DISK];
            return FeatureSet.fromSlice(&single);
        },
        .LoadsCodeByName => {
            let features = featuresReachableByText();
            features.unionWith(FeatureSet.fromSlice(&RUNS_FILES_FROM_DISK));
            return features;
        },
        .RunsUnseenCode, .RunsMachineCode => {
            let features = featuresReachableByText();
            features.insert(.NativeAddons);
            return features;
        },
    };
}

fn featuresReachableByText(): FeatureSet {
    let features = languageFeatures();
    features.subtract(featuresRetainedByName());
    return features;
}

fn languageFeatures(): FeatureSet {
    let features = FeatureSet.EMPTY;
    let iter = Feature.allEnteredFrom(.Program).iter();
    while (feature := iter.next()) {
        if (feature.isEngine()) features.insert(feature);
    }
    features.subtract(FeatureSet.fromSlice(&ENGINE_FEATURES_OUTSIDE_LANGUAGE));
    return features;
}

/// BFS transitive closure over `edges` and `NEEDED_ALONG_WITH`; skipped for explicitly removed features.
fn close(retained: *RetainedFeatures, edges: FeatureEdges, removed: FeatureSet) {
    let worklist = OwnedVec<Feature>.init();
    let iter = retained.set.iter();
    while (f := iter.next()) {
        worklist.push(f);
    }
    let head: usize = 0;
    while (head < worklist.len()) {
        const feature = worklist.asSlice()[head];
        head += 1;
        if (removed.contains(feature)) continue;
        for (edge of edges.leaving(feature.index())) {
            if (!edge.is_followed && edge.target != RETAINED_BY_EVERY_EDGE.index()) continue;
            if (target_feature := Feature.fromIndex(edge.target)) {
                const reason = RetainReason{
                    NeededBy: NeededByInfo{ feature: feature, strength: edge.strength },
                };
                if (retained.insert(target_feature, reason)) {
                    worklist.push(target_feature);
                }
            }
        }
        for (pair of NEEDED_ALONG_WITH) {
            if (pair.first != feature) continue;
            const reason = RetainReason{
                NeededBy: NeededByInfo{ feature: feature, strength: .AbortingGuard },
            };
            if (retained.insert(pair.needed, reason)) {
                worklist.push(pair.needed);
            }
        }
    }
}

fn retainedLessThan(ctx: void, lhs: Retained, rhs: Retained): bool {
    * = ctx;
    return lhs.feature.index() < rhs.feature.index();
}

fn findReason(sorted: []const Retained, feature: Feature): RetainReason {
    const target = feature.index();
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const mid_idx = sorted[mid].feature.index();
        if (mid_idx == target) return sorted[mid].reason;
        if (mid_idx < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return .NotRequested;
}

fn collectRetained(present: FeatureSet, move raw_reasons: OwnedVec<Retained>): OwnedVec<Retained> {
    let reasons = move raw_reasons;
    const empty_ctx: void = undefined;
    std.mem.sort(Retained, reasons.asMutSlice(), empty_ctx, retainedLessThan);
    const sorted = reasons.asSlice();
    let out = OwnedVec<Retained>.init();
    let iter = present.iter();
    while (feature := iter.next()) {
        out.push(Retained{
            feature: feature,
            reason: findReason(sorted, feature),
        });
    }
    return out;
}

// ============================================================================
// Verification Suite (mirrors `mod tests` in src/trim/decide.rs)
// ============================================================================

const TEST_OPTION_LABEL: []const u8 = "--option";

const CAUSES_OPENING_WHOLE_RUNTIME: [5]UnseenCodeCause = [
    UnseenCodeCause.ProgramNotCompiled,
    UnseenCodeCause.ReportMissing,
    UnseenCodeCause.FlowResultDisabled,
    UnseenCodeCause.ImportsUncompiledCode,
    UnseenCodeCause.OptionAdmitsCode,
];

fn testMakeEdges(list: []const FeatureEdge): FeatureEdges {
    let vec = EdgeVec.init();
    for (item of list) vec.push(item);
    return FeatureEdges.new(move vec);
}

fn testMakeRefs(pairs: []const FeaturePair): FeatureEdges {
    let vec = EdgeVec.init();
    for (p of pairs) {
        vec.push(FeatureEdge{
            source: p.first.index(),
            target: p.needed.index(),
            strength: .Reference,
            is_followed: true,
        });
    }
    return FeatureEdges.new(move vec);
}

fn testRemovingUnused(): TrimRequest {
    let req = TrimRequest.default();
    req.removes_unused = true;
    return req;
}

fn testDecideWithEdges(used: UsedFeatures, request: TrimRequest, edges: FeatureEdges): Decision {
    const settings = ExecutableSettings.default();
    const input = TrimInput{
        used: unsafe { &used },
        settings: unsafe { &settings },
        request: unsafe { &request },
    };
    return decide(input, edges);
}

fn testDecideRequest(used: UsedFeatures, request: TrimRequest): Decision {
    const empty = FeatureEdges.empty();
    return testDecideWithEdges(used, request, empty);
}

fn testDecideWithOption(requirement: RuntimeRequirement, request: TrimRequest): Decision {
    let settings = ExecutableSettings.default();
    settings.exec_argv.push(OptionRequirement.init(requirement, TEST_OPTION_LABEL));
    const empty_feats: [0]Feature = undefined;
    const used = UsedFeatures.fromFeatures(empty_feats[0..0]);
    const input = TrimInput{
        used: unsafe { &used },
        settings: unsafe { &settings },
        request: unsafe { &request },
    };
    const empty = FeatureEdges.empty();
    return decide(input, empty);
}

fn testReasonEq(actual: RetainReason?, expected: RetainReason?): bool {
    if (a := actual) {
        if (b := expected) return a.eql(b);
        return false;
    }
    return expected == null;
}

pub fn testRemovesEverythingWhenNothingIsUsed() {
    const empty_feats: [0]Feature = undefined;
    const decision = testDecideRequest(UsedFeatures.fromFeatures(empty_feats[0..0]), testRemovingUnused());
    const always_entered = FeatureSet.fromSlice(&ALWAYS_ENTERED);
    let expected = FeatureSet.all();
    expected.subtract(always_entered);
    std.debug.assert(decision.unused.eql(expected));

    let retained = FeatureSet.EMPTY;
    for (r of decision.retained.asSlice()) {
        retained.insert(r.feature);
        std.debug.assert(r.reason.eql(.AlwaysEntered));
    }
    std.debug.assert(retained.eql(always_entered));
}

pub fn testUsedFeatureRetainsRequirementsTransitively() {
    const first = ALL_FEATURES[0];
    const second = ALL_FEATURES[1];
    const third = ALL_FEATURES[2];
    const pairs: [2]FeaturePair = [
        FeaturePair{ first: first, needed: second },
        FeaturePair{ first: second, needed: third },
    ];
    const reqs = testMakeRefs(&pairs);
    const used_arr: [1]Feature = [first];
    const decision = testDecideWithEdges(UsedFeatures.fromFeatures(&used_arr), testRemovingUnused(), reqs);
    std.debug.assert(!decision.unused.contains(first));
    std.debug.assert(!decision.unused.contains(second));
    std.debug.assert(!decision.unused.contains(third));
    std.debug.assert(!decision.unused.isEmpty());
    std.debug.assert(testReasonEq(
        decision.reasonOf(third),
        RetainReason{ NeededBy: NeededByInfo{ feature: second, strength: .Reference } },
    ));
}

pub fn testRootCertificatesStayWithEachFeatureHavingEdge() {
    const certs = Feature.BundledRootCerts;
    const raw: [3]FeatureEdge = [
        FeatureEdge{ source: Feature.HttpClient.index(), target: certs.index(), strength: .RecoverableGuard, is_followed: false },
        FeatureEdge{ source: Feature.Tls.index(), target: certs.index(), strength: .RecoverableGuard, is_followed: false },
        FeatureEdge{ source: Feature.Tls.index(), target: Feature.HotReload.index(), strength: .RecoverableGuard, is_followed: false },
    ];
    const readers = testMakeEdges(&raw);
    const checked: [2]Feature = [Feature.HttpClient, Feature.Tls];
    for (f of checked) {
        const single: [1]Feature = [f];
        const decision = testDecideWithEdges(UsedFeatures.fromFeatures(&single), testRemovingUnused(), readers);
        std.debug.assert(testReasonEq(
            decision.reasonOf(certs),
            RetainReason{ NeededBy: NeededByInfo{ feature: f, strength: .RecoverableGuard } },
        ));
        std.debug.assert(decision.unused.contains(.HotReload));
    }
    const glob_arr: [1]Feature = [Feature.Glob];
    const glob_dec = testDecideWithEdges(UsedFeatures.fromFeatures(&glob_arr), testRemovingUnused(), readers);
    std.debug.assert(glob_dec.removalOf(certs) == .Unused);

    let req = testRemovingUnused();
    req.remove.push(.BundledRootCerts);
    const tls_arr: [1]Feature = [Feature.Tls];
    const req_dec = testDecideWithEdges(UsedFeatures.fromFeatures(&tls_arr), req, readers);
    std.debug.assert(req_dec.removalOf(certs) == .Requested);
}

pub fn testRootCertificatesAlwaysStayWithoutHttpClientEdge() {
    const certs = Feature.BundledRootCerts;
    const raw: [1]FeatureEdge = [
        FeatureEdge{ source: Feature.Tls.index(), target: certs.index(), strength: .RecoverableGuard, is_followed: false },
    ];
    const readers = testMakeEdges(&raw);
    const http_arr: [1]Feature = [Feature.HttpClient];
    const decision = testDecideWithEdges(UsedFeatures.fromFeatures(&http_arr), testRemovingUnused(), readers);
    std.debug.assert(testReasonEq(decision.reasonOf(certs), .AlwaysEntered));
}

pub fn testCloseTerminatesOnCycle() {
    const first = Feature.RegExp;
    const second = Feature.DataView;
    let retained = RetainedFeatures.empty();
    * = retained.insert(first, .AlwaysEntered);
    const pairs: [2]FeaturePair = [
        FeaturePair{ first: first, needed: second },
        FeaturePair{ first: second, needed: first },
    ];
    const cycle = testMakeRefs(&pairs);
    close(*retained, cycle, FeatureSet.EMPTY);
    const expected_arr: [2]Feature = [first, second];
    std.debug.assert(retained.set.eql(FeatureSet.fromSlice(&expected_arr)));
    std.debug.assert(retained.reasons.len() == 2);
}

pub fn testCauseOpeningWholeRuntimeRetainsProgramFeatures() {
    for (cause of CAUSES_OPENING_WHOLE_RUNTIME) {
        const decision = testDecideRequest(UsedFeatures.withCause(cause), testRemovingUnused());
        for (feature of ALL_FEATURES) {
            const is_removed = decision.unused.contains(feature);
            switch (feature.enteredFrom()) {
                .Program => std.debug.assert(!is_removed),
                .CommandLine => std.debug.assert(is_removed),
                .CompiledCode => std.debug.assert(is_removed == (cause != .ReportMissing)),
                .Startup => {},
            }
        }
        std.debug.assert(testReasonEq(
            decision.reasonOf(.Sql),
            RetainReason{ ReachableByUnseenCode: 0 },
        ));
    }
}

pub fn testNoCauseRetainsCommandLineFeature() {
    const command_line = Feature.allEnteredFrom(.CommandLine);
    for (cause of ALL_UNSEEN_CODE_CAUSES) {
        const decision = testDecideRequest(UsedFeatures.withCause(cause), testRemovingUnused());
        std.debug.assert(command_line.isSubsetOf(decision.unused));
    }
}

pub fn testNativeCodeRetainsWhatTextDoesAndAddons() {
    let expected = testDecideRequest(UsedFeatures.withCause(.EvaluatesText), testRemovingUnused()).unused;
    std.debug.assert(expected.contains(.NativeAddons));
    expected.remove(.NativeAddons);
    const addon = testDecideRequest(UsedFeatures.withCause(.RunsMachineCode), testRemovingUnused()).unused;
    std.debug.assert(addon.eql(expected));
}

pub fn testAnalysisDisabledRetainsWholeLanguage() {
    const text = testDecideRequest(UsedFeatures.withCause(.EvaluatesText), testRemovingUnused()).unused;
    const gave_up = testDecideRequest(UsedFeatures.withCause(.FlowResultDisabled), testRemovingUnused()).unused;
    std.debug.assert(gave_up.isSubsetOf(text));
    std.debug.assert(text.contains(.IntlCollation) && !gave_up.contains(.IntlCollation));
    std.debug.assert(text.contains(.Temporal) && !gave_up.contains(.Temporal));
}

pub fn testEvaluatedTextRetainsLanguage() {
    const decision = testDecideRequest(UsedFeatures.withCause(.EvaluatesText), testRemovingUnused());
    const lang_feats: [5]Feature = [
        Feature.Interpreter,
        Feature.BuiltinSourceText,
        Feature.RegExp,
        Feature.StringNormalize,
        Feature.DataView,
    ];
    for (f of lang_feats) {
        std.debug.assert(testReasonEq(decision.reasonOf(f), RetainReason{ ReachableByUnseenCode: 0 }));
    }
    std.debug.assert(decision.unused.contains(.WebAssembly));
    std.debug.assert(decision.unused.contains(.Inspector));
    std.debug.assert(decision.unused.contains(.Jit));
}

pub fn testOnlyCauseOpeningWholeRuntimeRetainsNamed() {
    const only_when_named = featuresRetainedByName();
    const must_name: [6]Feature = [
        Feature.IntlCollation,
        Feature.IntlSegmenter,
        Feature.IntlLocale,
        Feature.Temporal,
        Feature.WebAssembly,
        Feature.Test,
    ];
    for (f of must_name) std.debug.assert(only_when_named.contains(f));
    for (cause of ALL_UNSEEN_CODE_CAUSES) {
        const decision = testDecideRequest(UsedFeatures.withCause(cause), testRemovingUnused());
        let opens_whole = false;
        for (c of CAUSES_OPENING_WHOLE_RUNTIME) {
            if (c == cause) { opens_whole = true; break; }
        }
        if (opens_whole) {
            std.debug.assert(!decision.unused.intersects(only_when_named));
        } else {
            std.debug.assert(only_when_named.isSubsetOf(decision.unused));
        }
    }
}

pub fn testEvaluatedTextKeepsAllowedAndUsed() {
    let req = testRemovingUnused();
    req.allow.push(.Temporal);
    const d1 = testDecideRequest(UsedFeatures.withCause(.EvaluatesText), req);
    std.debug.assert(testReasonEq(d1.reasonOf(.Temporal), RetainReason{ Allowed: .Temporal }));
    std.debug.assert(d1.unused.contains(.IntlCollation));

    const used_arr: [2]Feature = [Feature.Sql, Feature.WebAssembly];
    let used = UsedFeatures.fromFeatures(&used_arr);
    used.causes.push(UnseenCode{ cause: .EvaluatesText, witness: null });
    const d2 = testDecideRequest(used, testRemovingUnused());
    std.debug.assert(testReasonEq(d2.reasonOf(.Sql), RetainReason{ Used: null }));
    std.debug.assert(testReasonEq(d2.reasonOf(.WebAssembly), RetainReason{ Used: null }));
    std.debug.assert(d2.unused.contains(.Glob));
}

pub fn testDynamicImportAndWorkerRetention() {
    const sql_arr: [1]Feature = [Feature.Sql];
    let dyn_used = UsedFeatures.fromFeatures(&sql_arr);
    dyn_used.causes.push(UnseenCode{ cause: .LoadsModuleByName, witness: null });
    const by_name = testDecideRequest(dyn_used, testRemovingUnused());
    const expected_arr: [2]Feature = [Feature.Sql, Feature.DataFileLoaders];
    const expected = testDecideRequest(UsedFeatures.fromFeatures(&expected_arr), testRemovingUnused()).unused;
    std.debug.assert(by_name.unused.eql(expected));
    std.debug.assert(!by_name.unused.contains(.DataFileLoaders));
    std.debug.assert(!by_name.unused.contains(.JsonParse));
    std.debug.assert(by_name.unused.contains(.RuntimeTranspiler));

    const worker_arr: [1]Feature = [Feature.WorkerConstructor];
    const worker_dec = testDecideRequest(UsedFeatures.fromFeatures(&worker_arr), testRemovingUnused());
    let iter = featuresRunningUncompiledCode().iter();
    while (f := iter.next()) std.debug.assert(!worker_dec.unused.contains(f));
    for (f of ENTERED_BY_EACH_WORKER) std.debug.assert(!worker_dec.unused.contains(f));
    std.debug.assert(!worker_dec.unused.contains(.RegExp));
    std.debug.assert(worker_dec.unused.contains(.Sql));

    let compiled_worker = UsedFeatures.fromFeatures(&worker_arr);
    compiled_worker.starts_workers_from_unseen_code = false;
    const cw_dec = testDecideRequest(compiled_worker, testRemovingUnused());
    std.debug.assert(cw_dec.unused.contains(.PostMessage));
}

pub fn testGuardsAllowedAndCompiledProgram() {
    const strengths: [2]EdgeStrength = [EdgeStrength.AbortingGuard, EdgeStrength.RecoverableGuard];
    const bun_file_arr: [1]Feature = [Feature.BunFile];
    for (s of strengths) {
        const unfollowed: [1]FeatureEdge = [
            FeatureEdge{ source: Feature.BunFile.index(), target: Feature.S3Client.index(), strength: s, is_followed: false },
        ];
        const d_unf = testDecideWithEdges(UsedFeatures.fromFeatures(&bun_file_arr), testRemovingUnused(), testMakeEdges(&unfollowed));
        std.debug.assert(!d_unf.unused.contains(.BunFile) && d_unf.unused.contains(.S3Client));

        const followed: [1]FeatureEdge = [
            FeatureEdge{ source: Feature.BunFile.index(), target: Feature.S3Client.index(), strength: s, is_followed: true },
        ];
        const d_fol = testDecideWithEdges(UsedFeatures.fromFeatures(&bun_file_arr), testRemovingUnused(), testMakeEdges(&followed));
        std.debug.assert(testReasonEq(
            d_fol.reasonOf(.S3Client),
            RetainReason{ NeededBy: NeededByInfo{ feature: .BunFile, strength: s } },
        ));
    }

    const sql_arr: [1]Feature = [Feature.Sql];
    const d_unasked = testDecideRequest(UsedFeatures.fromFeatures(&sql_arr), TrimRequest.default());
    std.debug.assert(d_unasked.unused.eql(Feature.allThatLeaveUnasked()));
}

pub fn testBundlerTestRunnerAndRemoveByName() {
    const bundler_arr: [1]Feature = [Feature.Bundler];
    const d_bun = testDecideRequest(UsedFeatures.fromFeatures(&bundler_arr), TrimRequest.default());
    for (f of ENTERED_BY_BUNDLER) {
        std.debug.assert(testReasonEq(
            d_bun.reasonOf(f),
            RetainReason{ NeededBy: NeededByInfo{ feature: .Bundler, strength: .RecoverableGuard } },
        ));
    }
    std.debug.assert(d_bun.unused.contains(.Tools) && d_bun.unused.contains(.Lint));

    const d_trim = testDecideRequest(UsedFeatures.fromFeatures(&bundler_arr), testRemovingUnused());
    std.debug.assert(FeatureSet.fromSlice(&ENTERED_BY_BUNDLER).isSubsetOf(d_trim.unused));

    const pairs: [1]FeaturePair = [FeaturePair{ first: .Sql, needed: .Sqlite }];
    let req = testRemovingUnused();
    req.remove.push(.Sqlite);
    const used_arr: [2]Feature = [Feature.Sqlite, Feature.Sql];
    const d_rem = testDecideWithEdges(UsedFeatures.fromFeatures(&used_arr), req, testMakeRefs(&pairs));
    let iter = TrimFeature.Sqlite.features().iter();
    while (f := iter.next()) {
        std.debug.assert(d_rem.unused.contains(f));
        std.debug.assert(d_rem.removalOf(f) == .Requested);
        std.debug.assert(d_rem.reasonOf(f) == null);
    }
    std.debug.assert(!d_rem.unretained.contains(.Sqlite));
    std.debug.assert(d_rem.removalOf(.Sql) == .Present);
    std.debug.assert(d_rem.removalOf(.Ffi) == .Unused);
}

pub fn testOptionsShadowRealmFirstReasonAndChainOf() {
    const d_opt = testDecideWithOption(RuntimeRequirement{ Feature: .Inspector }, testRemovingUnused());
    std.debug.assert(testReasonEq(d_opt.reasonOf(.Inspector), RetainReason{ RequiredByOption: 0 }));
    std.debug.assert(d_opt.requirements.len() == 1);
    std.debug.assert(std.mem.eql(u8, d_opt.requirements.slice()[0].label.slice(), TEST_OPTION_LABEL));

    const d_none = testDecideWithOption(.Nothing, testRemovingUnused());
    std.debug.assert(d_none.unused.contains(.Inspector) && d_none.requirements.isEmpty());

    const sr_arr: [1]Feature = [Feature.ShadowRealm];
    const named = UsedFeatures.fromFeatures(&sr_arr);
    let reached = UsedFeatures.fromFeatures(&sr_arr);
    reached.features.asMutSlice()[0].is_named = false;
    std.debug.assert(testReasonEq(
        testDecideRequest(named, testRemovingUnused()).reasonOf(.RuntimeTranspiler),
        RetainReason{ NeededBy: NeededByInfo{ feature: .ShadowRealm, strength: .RecoverableGuard } },
    ));
    std.debug.assert(testDecideRequest(reached, testRemovingUnused()).reasonOf(.RuntimeTranspiler) == null);

    const chain_pairs: [5]FeaturePair = [
        FeaturePair{ first: .Sql, needed: .Glob },
        FeaturePair{ first: .Glob, needed: .Hash },
        FeaturePair{ first: .Hash, needed: .Ffi },
        FeaturePair{ first: .Sql, needed: .Color },
        FeaturePair{ first: .Color, needed: .Ffi },
    ];
    const sql_arr: [1]Feature = [Feature.Sql];
    const d_chain = testDecideWithEdges(UsedFeatures.fromFeatures(&sql_arr), testRemovingUnused(), testMakeRefs(&chain_pairs));
    const chain_ffi = d_chain.chainOf(.Ffi);
    std.debug.assert(chain_ffi.len() == 3);
    std.debug.assert(chain_ffi.asSlice()[0] == .Ffi);
    std.debug.assert(chain_ffi.asSlice()[1] == .Color);
    std.debug.assert(chain_ffi.asSlice()[2] == .Sql);
    const chain_sql = d_chain.chainOf(.Sql);
    std.debug.assert(chain_sql.len() == 1 && chain_sql.asSlice()[0] == .Sql);
}

pub fn runAllDecideTests() {
    testRemovesEverythingWhenNothingIsUsed();
    testUsedFeatureRetainsRequirementsTransitively();
    testRootCertificatesStayWithEachFeatureHavingEdge();
    testRootCertificatesAlwaysStayWithoutHttpClientEdge();
    testCloseTerminatesOnCycle();
    testCauseOpeningWholeRuntimeRetainsProgramFeatures();
    testNoCauseRetainsCommandLineFeature();
    testNativeCodeRetainsWhatTextDoesAndAddons();
    testAnalysisDisabledRetainsWholeLanguage();
    testEvaluatedTextRetainsLanguage();
    testOnlyCauseOpeningWholeRuntimeRetainsNamed();
    testEvaluatedTextKeepsAllowedAndUsed();
    testDynamicImportAndWorkerRetention();
    testGuardsAllowedAndCompiledProgram();
    testBundlerTestRunnerAndRemoveByName();
    testOptionsShadowRealmFirstReasonAndChainOf();
}
