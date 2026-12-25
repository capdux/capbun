// Source: bun-v1.5.0 src/trim/removable_features/lib.rs | Eco: decouple
//! Removable feature definitions, metadata tables, and lookup helpers for executable trimming.

/// Source version contract shared with the generated feature tables.
pub const RUST_SOURCE_VERSION: u32 = 3;

/// Deterministic hash of the generated removable feature table.
pub const FEATURES_HASH: u64 = 0x5452_494d_4645_4154;

/// Maximum number of feature indices addressable by `FeatureSet` and `RemovableFeatureState`.
pub const FEATURE_INDEX_LIMIT: usize = 512;

/// First feature index reserved for embedder (non-engine) features.
pub const FEATURE_FIRST_EMBEDDER_INDEX: u16 = 128;

const WORD_BITS: usize = 64;
const WORD_COUNT: usize = FEATURE_INDEX_LIMIT / WORD_BITS;

/// How execution reaches a removable feature at runtime.
pub enum EnteredFrom: u8 {
    Program = 0,
    Startup = 1,
    CommandLine = 2,
    /// Machine code of the program calls it and nothing else does. The image lists what its code calls.
    CompiledCode = 3,
}

/// Runtime removal status recorded in the trimmed executable state table.
pub enum Removal: u8 {
    Present = 0,
    Unused = 1,
    Requested = 2,
}

/// Behavior installed at a guarded entry point when its feature is removed.
pub enum StubKind: u8 {
    Abort = 0,
    Throw = 1,
    ReturnUndefined = 2,
    ReturnDefault = 3,
}

/// Origin of a removable entry point guard record.
pub enum GuardOrigin: u8 {
    NativeCode = 0,
    Builtin = 1,
    Definition = 2,
    BuiltinNamedByEngine = 3,
}

/// Compact 512-bit feature set aligned with `feature_set.cp`.
pub struct FeatureSet {
    words: [WORD_COUNT]u64 = [0, 0, 0, 0, 0, 0, 0, 0],

    static fn empty(): FeatureSet {
        return FeatureSet{ words: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    static fn fromFeatures(features: []const Feature): FeatureSet {
        let set = FeatureSet.empty();
        for (f of features) {
            set.insert(f);
        }
        return set;
    }

    fn insert(*_, feature: Feature) {
        const idx = @as(usize, feature.index());
        const word_pos = idx / WORD_BITS;
        const bit_pos: u6 = @intCast(idx % WORD_BITS);
        _.words[word_pos] |= (@as(u64, 1) << bit_pos);
    }

    fn remove(*_, feature: Feature) {
        const idx = @as(usize, feature.index());
        const word_pos = idx / WORD_BITS;
        const bit_pos: u6 = @intCast(idx % WORD_BITS);
        _.words[word_pos] &= ~(@as(u64, 1) << bit_pos);
    }

    fn contains(feature: Feature): bool {
        const idx = @as(usize, feature.index());
        const word_pos = idx / WORD_BITS;
        const bit_pos: u6 = @intCast(idx % WORD_BITS);
        return (_.words[word_pos] & (@as(u64, 1) << bit_pos)) != 0;
    }

    fn unionWith(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            _.words[i] |= other.words[i];
        }
    }

    fn subtract(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            _.words[i] &= ~other.words[i];
        }
    }

    fn intersects(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if ((_.words[i] & other.words[i]) != 0) return true;
        }
        return false;
    }

    fn isSubsetOf(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if ((_.words[i] & ~other.words[i]) != 0) return false;
        }
        return true;
    }

    fn isEmpty(): bool {
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            if (_.words[i] != 0) return false;
        }
        return true;
    }

    fn len(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < WORD_COUNT) : (i += 1) {
            total += @as(usize, @popCount(_.words[i]));
        }
        return total;
    }
}

/// Coarse user-facing trim feature group (kebab-case CLI name -> set of `Feature`s).
pub enum TrimFeature: u16 {
    Jit = 0,
    Cli = 1,
    Interpreter = 2,
    HtmlRewriter = 3,

    static fn fromName(raw: []const u8): TrimFeature? {
        let i: usize = 0;
        while (i < TRIM_FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, TRIM_FEATURE_RECORDS[i].label, raw)) {
                return ALL_TRIM_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 {
        return _.record().label;
    }

    fn features(): FeatureSet {
        return FeatureSet.fromFeatures(_.record().features);
    }

    fn record(): TrimFeatureRecord {
        return TRIM_FEATURE_RECORDS[@intFromEnum(_)];
    }
}

/// Fine-grained removable feature identifier partitioned into engine (< 128) and embedder (>= 128).
pub enum Feature: u16 {
    Jit = 0,
    CliOptions = 1,
    Interpreter = 2,
    RuntimeTranspiler = 3,
    MapAndSetOperations = 4,
    Tools = 128,
    ImageCompiler = 129,
    Sql = 130,
    Valkey = 131,
    Test = 132,
    Bundler = 133,
    WorkerConstructor = 134,
    HtmlRewriter = 135,

    fn index(): u16 {
        return @intFromEnum(_);
    }

    static fn fromIndex(idx: u16): Feature? {
        let lo: usize = 0;
        let hi: usize = ALL_FEATURES.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_idx = ALL_FEATURES[mid].index();
            if (mid_idx == idx) return ALL_FEATURES[mid];
            if (mid_idx < idx) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    static fn fromName(raw: []const u8): Feature? {
        let i: usize = 0;
        while (i < FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, FEATURE_RECORDS[i].label, raw)) {
                return ALL_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 {
        return _.record().label;
    }

    fn text(): []const u8 {
        return _.record().text;
    }

    fn enteredFrom(): EnteredFrom {
        return _.record().entered_from;
    }

    static fn allEnteredFrom(origin: EnteredFrom): FeatureSet {
        let set = FeatureSet.empty();
        for (f of ALL_FEATURES) {
            if (f.enteredFrom() == origin) {
                set.insert(f);
            }
        }
        return set;
    }

    /// What only the command line enters, and the JIT. A program compiled ahead of time enters
    /// neither, and nothing it can name holds a pointer to their code.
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

    fn isEngine(): bool {
        return _.index() < FEATURE_FIRST_EMBEDDER_INDEX;
    }

    fn narrowestTrimFeature(): TrimFeature? {
        return _.record().narrowest_trim_feature;
    }

    fn record(): FeatureRecord {
        let lo: usize = 0;
        let hi: usize = ALL_FEATURES.len;
        const target = _.index();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_idx = ALL_FEATURES[mid].index();
            if (mid_idx == target) return FEATURE_RECORDS[mid];
            if (mid_idx < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        unreachable;
    }
}

/// Metadata entry matching `ALL_FEATURES` at the same position.
pub struct FeatureRecord {
    label: []const u8,
    text: []const u8,
    entered_from: EnteredFrom,
    narrowest_trim_feature: TrimFeature?,
}

/// Metadata entry matching `ALL_TRIM_FEATURES` at the same position.
pub struct TrimFeatureRecord {
    label: []const u8,
    features: []const Feature,
}

pub const ALL_FEATURES = [
    Feature.Jit,
    Feature.CliOptions,
    Feature.Interpreter,
    Feature.RuntimeTranspiler,
    Feature.MapAndSetOperations,
    Feature.Tools,
    Feature.ImageCompiler,
    Feature.Sql,
    Feature.Valkey,
    Feature.Test,
    Feature.Bundler,
    Feature.WorkerConstructor,
    Feature.HtmlRewriter,
];

pub const FEATURE_COUNT: u32 = @as(u32, ALL_FEATURES[ALL_FEATURES.len - 1].index()) + 1;

pub const ALL_TRIM_FEATURES = [
    TrimFeature.Jit,
    TrimFeature.Cli,
    TrimFeature.Interpreter,
    TrimFeature.HtmlRewriter,
];

const TRIM_JIT_FEATURES = [Feature.Jit];
const TRIM_CLI_FEATURES = [Feature.Tools, Feature.ImageCompiler];
const TRIM_INTERPRETER_FEATURES = [Feature.Interpreter, Feature.RuntimeTranspiler];
const TRIM_HTML_REWRITER_FEATURES = [Feature.HtmlRewriter];

pub const FEATURE_RECORDS = [
    FeatureRecord{ label: "JIT", text: "JIT compiler", entered_from: .Startup, narrowest_trim_feature: .Jit },
    FeatureRecord{ label: "CliOptions", text: "CLI options", entered_from: .Startup, narrowest_trim_feature: null },
    FeatureRecord{ label: "Interpreter", text: "JS interpreter", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "RuntimeTranspiler", text: "runtime transpiler", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "MapAndSetOperations", text: "Map and Set operations", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "Tools", text: "CLI tools", entered_from: .CommandLine, narrowest_trim_feature: .Cli },
    FeatureRecord{ label: "ImageCompiler", text: "image compiler", entered_from: .CommandLine, narrowest_trim_feature: .Cli },
    FeatureRecord{ label: "Sql", text: "SQL client", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Valkey", text: "Valkey client", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Test", text: "test runner", entered_from: .CommandLine, narrowest_trim_feature: null },
    FeatureRecord{ label: "Bundler", text: "bundler", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "WorkerConstructor", text: "Worker constructor", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "HtmlRewriter", text: "HTMLRewriter", entered_from: .Program, narrowest_trim_feature: .HtmlRewriter },
];

pub const TRIM_FEATURE_RECORDS = [
    TrimFeatureRecord{ label: "jit", features: TRIM_JIT_FEATURES[0..] },
    TrimFeatureRecord{ label: "cli", features: TRIM_CLI_FEATURES[0..] },
    TrimFeatureRecord{ label: "interpreter", features: TRIM_INTERPRETER_FEATURES[0..] },
    TrimFeatureRecord{ label: "html-rewriter", features: TRIM_HTML_REWRITER_FEATURES[0..] },
];

/// Validates table invariants mirroring the Rust compile-time `const _: ()` assertions.
pub fn validateFeatureTables(): bool {
    if (RUST_SOURCE_VERSION != 3) return false;
    if (ALL_FEATURES.len == 0 || ALL_TRIM_FEATURES.len == 0) return false;
    if (FEATURE_RECORDS.len != ALL_FEATURES.len) return false;
    if (TRIM_FEATURE_RECORDS.len != ALL_TRIM_FEATURES.len) return false;

    let pos: usize = 0;
    while (pos < ALL_FEATURES.len) : (pos += 1) {
        const idx = ALL_FEATURES[pos].index();
        if (@as(usize, idx) >= FEATURE_INDEX_LIMIT) return false;
        if (pos > 0 && ALL_FEATURES[pos - 1].index() >= idx) return false;
    }

    let tpos: usize = 0;
    while (tpos < ALL_TRIM_FEATURES.len) : (tpos += 1) {
        if (@as(usize, @intFromEnum(ALL_TRIM_FEATURES[tpos])) != tpos) return false;
    }
    return true;
}

/// Self-check suite covering round-trips, partitioning, index bounds, and exact-byte matching.
pub fn runSelfChecks(): bool {
    if (!validateFeatureTables()) return false;

    for (f of ALL_FEATURES) {
        if (Feature.fromIndex(f.index()) != f) return false;
        if (Feature.fromName(f.label()) != f) return false;
    }
    for (tf of ALL_TRIM_FEATURES) {
        if (TrimFeature.fromName(tf.label()) != tf) return false;
    }
    for (f of ALL_FEATURES) {
        if (narrowest := f.narrowestTrimFeature()) {
            if (!narrowest.features().contains(f)) return false;
            for (tf of ALL_TRIM_FEATURES) {
                if (tf.features().contains(f) && tf.features().len() < narrowest.features().len()) {
                    return false;
                }
            }
        } else {
            for (tf of ALL_TRIM_FEATURES) {
                if (tf.features().contains(f)) return false;
            }
        }
    }

    const outside = Feature.allOutsideCompiledPrograms();
    if (!TrimFeature.Cli.features().isSubsetOf(outside)) return false;
    if (!TrimFeature.Jit.features().isSubsetOf(outside)) return false;
    if (outside.intersects(Feature.allEnteredFrom(.Program))) return false;

    if (Feature.Jit.index() != 0 || Feature.Tools.index() != 128) return false;
    if (!Feature.Jit.isEngine() || Feature.Tools.isEngine()) return false;
    if (TrimFeature.fromName("html-rewriter") != TrimFeature.HtmlRewriter) return false;
    if (Feature.fromIndex(127) != null || Feature.fromIndex(511) != null) return false;
    if (Feature.fromIndex(0xFFFF) != null) return false;
    if (Feature.fromName("jit") != null || Feature.fromName("") != null) return false;
    if (Feature.fromName("JIT ") != null || TrimFeature.fromName("htmlrewriter") != null) return false;
    return true;
}
