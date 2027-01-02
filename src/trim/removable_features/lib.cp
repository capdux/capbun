// Source: bun-v1.5.0 src/trim/removable_features/lib.rs | Eco: standalone
//! Removable feature definitions, metadata tables, and feature-set queries for Bun trimming.

pub const RUST_SOURCE_VERSION: u32 = 3;
pub const FEATURES_HASH: u64 = 0x5245_4D4F_5641_424C;
pub const FEATURE_INDEX_LIMIT: usize = 512;
pub const FIRST_EMBEDDER_INDEX: u16 = 128;

pub enum EnteredFrom: u8 {
    program = 0,
    startup = 1,
    command_line = 2,
    /// Machine code of the program calls it and nothing else does. The image lists what its code calls.
    compiled_code = 3,
}

pub enum Removal: u8 {
    present = 0,
    unused = 1,
    requested = 2,
}

pub enum StubKind: u8 {
    abort = 0,
    throw = 1,
    return_undefined = 2,
    return_default = 3,
}

pub enum GuardOrigin: u8 {
    native_code = 0,
    builtin = 1,
    definition = 2,
    builtin_named_by_engine = 3,
}

pub enum TrimFeature: u8 {
    cli = 0,
    jit = 1,
    html_rewriter = 2,
    sql = 3,
    test_runner = 4,

    static fn fromName(query: []const u8): TrimFeature? {
        let i: usize = 0;
        while (i < TRIM_FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, TRIM_FEATURE_RECORDS[i].name, query)) {
                return ALL_TRIM_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 {
        return _.record().name;
    }

    fn features(): FeatureSet {
        return FeatureSet.fromFeatures(_.record().features);
    }

    fn record(): *const TrimFeatureRecord! {
        return unsafe { &TRIM_FEATURE_RECORDS[@intFromEnum(_)] };
    }
}

pub const ALL_TRIM_FEATURES: [5]TrimFeature = [
    .cli,
    .jit,
    .html_rewriter,
    .sql,
    .test_runner,
];

pub enum Feature: u16 {
    jit = 0,
    cli_options = 1,
    interpreter = 2,
    map_and_set_operations = 3,
    tools = 128,
    image_compiler = 129,
    sql = 130,
    html_rewriter = 131,
    test_feature = 132,

    const INDEX_LIMIT: usize = FEATURE_INDEX_LIMIT;

    fn index(): u16 {
        return @intFromEnum(_);
    }

    static fn fromIndex(idx: u16): Feature? {
        let low: usize = 0;
        let high: usize = ALL_FEATURES.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const cur = ALL_FEATURES[mid].index();
            if (cur == idx) return ALL_FEATURES[mid];
            if (cur < idx) { low = mid + 1; } else { high = mid; }
        }
        return null;
    }

    static fn fromName(query: []const u8): Feature? {
        let i: usize = 0;
        while (i < FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, FEATURE_RECORDS[i].name, query)) {
                return ALL_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 {
        return _.record().name;
    }

    fn text(): []const u8 {
        return _.record().text;
    }

    fn enteredFrom(): EnteredFrom {
        return _.record().entered_from;
    }

    static fn allEnteredFrom(origin: EnteredFrom): FeatureSet {
        let out = FeatureSet.empty();
        for (f of ALL_FEATURES) {
            if (f.enteredFrom() == origin) out.insert(f);
        }
        return out;
    }

    /// What only the command line enters, and the JIT.
    static fn allOutsideCompiledPrograms(): FeatureSet {
        let out = Feature.allEnteredFrom(.command_line);
        out.insert(.jit);
        return out;
    }

    static fn allThatLeaveUnasked(): FeatureSet {
        let out = Feature.allOutsideCompiledPrograms();
        out.unionWith(Feature.allEnteredFrom(.compiled_code));
        out.insert(.test_feature);
        return out;
    }

    fn isEngine(): bool {
        return _.index() < FIRST_EMBEDDER_INDEX;
    }

    fn narrowestTrimFeature(): TrimFeature? {
        return _.record().narrowest_trim_feature;
    }

    fn record(): *const FeatureRecord! {
        let low: usize = 0;
        let high: usize = ALL_FEATURES.len;
        const target = _.index();
        while (low < high) {
            const mid = low + (high - low) / 2;
            const cur = ALL_FEATURES[mid].index();
            if (cur == target) return unsafe { &FEATURE_RECORDS[mid] };
            if (cur < target) { low = mid + 1; } else { high = mid; }
        }
        unreachable;
    }
}

pub const ALL_FEATURES: [9]Feature = [
    .jit,
    .cli_options,
    .interpreter,
    .map_and_set_operations,
    .tools,
    .image_compiler,
    .sql,
    .html_rewriter,
    .test_feature,
];

pub const FEATURE_COUNT: u32 = @as(u32, @intFromEnum(ALL_FEATURES[ALL_FEATURES.len - 1])) + 1;

/// Fixed 512-bit set of removable features.
pub struct FeatureSet {
    words: [8]u64,

    static fn empty(): FeatureSet {
        return FeatureSet{ words: [0, 0, 0, 0, 0, 0, 0, 0] };
    }

    static fn fromFeatures(list: []const Feature): FeatureSet {
        let out = FeatureSet.empty();
        for (f of list) out.insert(f);
        return out;
    }

    fn insert(*_, f: Feature) {
        const idx: usize = @as(usize, f.index());
        const word = idx >> 6;
        const bit: u6 = @intCast(idx & 63);
        _.words[word] |= (@as(u64, 1) << bit);
    }

    fn contains(f: Feature): bool {
        const idx: usize = @as(usize, f.index());
        const word = idx >> 6;
        const bit: u6 = @intCast(idx & 63);
        return (_.words[word] & (@as(u64, 1) << bit)) != 0;
    }

    fn len(): usize {
        let total: usize = 0;
        for (w of _.words) {
            total += @as(usize, @popCount(w));
        }
        return total;
    }

    fn unionWith(*_, other: FeatureSet) {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            _.words[i] |= other.words[i];
        }
    }

    fn isSubsetOf(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((_.words[i] & ~other.words[i]) != 0) return false;
        }
        return true;
    }

    fn intersects(other: FeatureSet): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if ((_.words[i] & other.words[i]) != 0) return true;
        }
        return false;
    }
}

/// `FEATURE_RECORDS` has one for each of `ALL_FEATURES`, in the same order.
pub struct FeatureRecord {
    name: []const u8,
    text: []const u8,
    entered_from: EnteredFrom,
    narrowest_trim_feature: TrimFeature?,
}

/// `TRIM_FEATURE_RECORDS` has one for each of `ALL_TRIM_FEATURES`, in the same order.
pub struct TrimFeatureRecord {
    name: []const u8,
    features: []const Feature,
}

const CLI_FEATURES: [2]Feature = [.tools, .image_compiler];
const JIT_FEATURES: [1]Feature = [.jit];
const HTML_REWRITER_FEATURES: [1]Feature = [.html_rewriter];
const SQL_FEATURES: [1]Feature = [.sql];
const TEST_FEATURES: [1]Feature = [.test_feature];

pub const FEATURE_RECORDS: [9]FeatureRecord = [
    FeatureRecord{ name: "JIT", text: "JavaScriptCore JIT", entered_from: .startup, narrowest_trim_feature: .jit },
    FeatureRecord{ name: "CliOptions", text: "CLI options", entered_from: .startup, narrowest_trim_feature: null },
    FeatureRecord{ name: "Interpreter", text: "JavaScriptCore interpreter", entered_from: .program, narrowest_trim_feature: null },
    FeatureRecord{ name: "MapAndSetOperations", text: "Map and Set operations", entered_from: .compiled_code, narrowest_trim_feature: null },
    FeatureRecord{ name: "Tools", text: "CLI subcommands", entered_from: .command_line, narrowest_trim_feature: .cli },
    FeatureRecord{ name: "ImageCompiler", text: "Standalone image compiler", entered_from: .command_line, narrowest_trim_feature: .cli },
    FeatureRecord{ name: "Sql", text: "Bun SQL client", entered_from: .program, narrowest_trim_feature: .sql },
    FeatureRecord{ name: "HtmlRewriter", text: "HTMLRewriter", entered_from: .program, narrowest_trim_feature: .html_rewriter },
    FeatureRecord{ name: "Test", text: "bun test runner", entered_from: .program, narrowest_trim_feature: .test_runner },
];

pub const TRIM_FEATURE_RECORDS: [5]TrimFeatureRecord = [
    TrimFeatureRecord{ name: "cli", features: CLI_FEATURES[0..2] },
    TrimFeatureRecord{ name: "jit", features: JIT_FEATURES[0..1] },
    TrimFeatureRecord{ name: "html-rewriter", features: HTML_REWRITER_FEATURES[0..1] },
    TrimFeatureRecord{ name: "sql", features: SQL_FEATURES[0..1] },
    TrimFeatureRecord{ name: "test", features: TEST_FEATURES[0..1] },
];

/// Validates all table invariants (matching the compile-time assertion block in Rust).
pub fn validateTables(): bool {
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

    pos = 0;
    while (pos < ALL_TRIM_FEATURES.len) : (pos += 1) {
        if (@intFromEnum(ALL_TRIM_FEATURES[pos]) != pos) return false;
    }
    return true;
}

/// Runs the core invariants from the Rust unit tests.
pub fn verifyInvariants(): bool {
    if (!validateTables()) return false;
    for (f of ALL_FEATURES) {
        const by_idx = Feature.fromIndex(f.index()) ?? return false;
        if (by_idx != f) return false;
        const by_name = Feature.fromName(f.label()) ?? return false;
        if (by_name != f) return false;
    }
    for (tf of ALL_TRIM_FEATURES) {
        const by_name = TrimFeature.fromName(tf.label()) ?? return false;
        if (by_name != tf) return false;
    }
    const outside = Feature.allOutsideCompiledPrograms();
    if (!TrimFeature.cli.features().isSubsetOf(outside)) return false;
    if (!TrimFeature.jit.features().isSubsetOf(outside)) return false;
    if (outside.intersects(Feature.allEnteredFrom(.program))) return false;
    return true;
}
