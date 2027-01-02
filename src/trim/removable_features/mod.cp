// Source: bun-v1.5.0 src/trim/removable_features/lib.rs | Eco: decouple
//! Removable feature definitions, metadata tables, and lookup helpers for executable trimming.
//! Generated from src/trim/features/*.def (282 features, 85 trim features).

/// Source version contract shared with the generated feature tables.
pub const RUST_SOURCE_VERSION: u32 = 3;

/// Deterministic hash of the generated removable feature table (0xa8f3b08ed2d7fa0b).
pub const FEATURES_HASH: u64 = (@as(u64, 0xa8f3b08e) << 32) | @as(u64, 0xd2d7fa0b);

/// Maximum number of feature indices addressable by FeatureSet and RemovableFeatureState.
pub const FEATURE_INDEX_LIMIT: usize = 512;

/// First feature index reserved for embedder (non-engine) features.
pub const FEATURE_FIRST_EMBEDDER_INDEX: u16 = 128;

const WORD_BITS: usize = 64;
const WORD_COUNT: usize = FEATURE_INDEX_LIMIT / WORD_BITS;

pub enum EnteredFrom: u8 {
    Program = 0,
    Startup = 1,
    CommandLine = 2,
    CompiledCode = 3,
}

pub enum Removal: u8 {
    Present = 0,
    Unused = 1,
    Requested = 2,
}

pub enum StubKind: u8 {
    Abort = 0,
    Throw = 1,
    ReturnUndefined = 2,
    ReturnDefault = 3,
}

pub enum GuardOrigin: u8 {
    NativeCode = 0,
    Builtin = 1,
    Definition = 2,
    BuiltinNamedByEngine = 3,
}

pub struct FeatureSetIter {
    set: FeatureSet,
    pos: usize = 0,

    fn next(*_): Feature? {
        while (_.pos < ALL_FEATURES.len) {
            const f = ALL_FEATURES[_.pos];
            _.pos += 1;
            if (_.set.contains(f)) return f;
        }
        return null;
    }
}

/// Compact 512-bit feature set aligned with feature_set.cp.
pub struct FeatureSet {
    words: [WORD_COUNT]u64 = [0, 0, 0, 0, 0, 0, 0, 0],

    pub const EMPTY: FeatureSet = FeatureSet{ words: [0, 0, 0, 0, 0, 0, 0, 0] };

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

    fn iter(): FeatureSetIter {
        return FeatureSetIter{ set: _, pos: 0 };
    }
}

/// Coarse user-facing trim feature group (kebab-case CLI name -> set of Features).
pub enum TrimFeature: u16 {
    Cli = 0,
    Lint = 1,
    Fmt = 2,
    Check = 3,
    Install = 4,
    Aot = 5,
    Repl = 6,
    Create = 7,
    Upgrade = 8,
    Run = 9,
    Spawn = 10,
    Execve = 11,
    Reload = 12,
    OpenInEditor = 13,
    ProcessKill = 14,
    ProcessReport = 15,
    Dialogs = 16,
    Ipc = 17,
    NativeCode = 18,
    Jit = 19,
    Interpreter = 20,
    Bundler = 21,
    Macros = 22,
    Test = 23,
    Inspector = 24,
    Profiler = 25,
    SourceMaps = 26,
    Image = 27,
    Archive = 28,
    Sqlite = 29,
    Sql = 30,
    Redis = 31,
    S3 = 32,
    HtmlRewriter = 33,
    Ffi = 34,
    NativeAddons = 35,
    Webassembly = 36,
    Shell = 37,
    Webview = 38,
    Fetch = 39,
    Serve = 40,
    BunInfo = 41,
    Sockets = 42,
    Dns = 43,
    Http2 = 44,
    Http3 = 45,
    BundledRootCerts = 46,
    Websocket = 47,
    Udp = 48,
    Worker = 49,
    NodeVm = 50,
    NodeCrypto = 51,
    WebCrypto = 52,
    Password = 53,
    Brotli = 54,
    Intl = 55,
    IntlSegmenter = 56,
    Temporal = 57,
    BunJsc = 58,
    Serialize = 59,
    ShadowRealm = 60,
    ModuleGraph = 61,
    Mmap = 62,
    AllocUnsafe = 63,
    Plugin = 64,
    FsRouter = 65,
    Terminal = 66,
    Cron = 67,
    Secrets = 68,
    Markdown = 69,
    Yaml = 70,
    Toml = 71,
    Json5 = 72,
    Jsonc = 73,
    Jsonl = 74,
    Xml = 75,
    Glob = 76,
    Semver = 77,
    Diff = 78,
    Color = 79,
    Cookie = 80,
    Csrf = 81,
    Hash = 82,
    CryptoHasher = 83,
    UrlPattern = 84,

    static fn fromName(raw: []const u8): TrimFeature? {
        let i: usize = 0;
        while (i < TRIM_FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, TRIM_FEATURE_RECORDS[i].label, raw)) {
                return ALL_TRIM_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 { return _.record().label; }
    fn features(): FeatureSet { return FeatureSet.fromFeatures(_.record().features); }
    fn record(): TrimFeatureRecord { return TRIM_FEATURE_RECORDS[@intFromEnum(_)]; }
}

/// Fine-grained removable feature identifier partitioned into engine (< 128) and embedder (>= 128).
pub enum Feature: u16 {
    Jit = 0,
    Interpreter = 1,
    BuiltinSourceText = 2,
    ImageCompiler = 3,
    WebAssembly = 4,
    Inspector = 5,
    Profilers = 6,
    RegExp = 7,
    RegExpUnicodeProperties = 8,
    IntlCollation = 9,
    IntlNumberFormat = 10,
    IntlDateTimeFormat = 11,
    IntlUnits = 12,
    IntlSegmenter = 13,
    IntlDisplayNames = 14,
    IntlOther = 15,
    Temporal = 16,
    Atomics = 17,
    WeakReferences = 18,
    DataView = 19,
    Int8Array = 20,
    Uint8ClampedArray = 21,
    Int16Array = 22,
    Uint16Array = 23,
    Int32Array = 24,
    Uint32Array = 25,
    Float16Array = 26,
    Float32Array = 27,
    Float64Array = 28,
    BigInt64Array = 29,
    BigUint64Array = 30,
    TypedArraySort = 31,
    Uint8ArrayBase64 = 32,
    RareArrayMethods = 33,
    SetMethods = 34,
    MapGetOrInsert = 35,
    PromiseAll = 36,
    PromiseAllSettled = 37,
    PromiseAny = 38,
    PromiseRace = 39,
    JsonRawJson = 40,
    MathSumPrecise = 41,
    NumberPrecisionMethods = 42,
    LegacyAccessors = 43,
    EscapeUnescape = 44,
    UriCoding = 45,
    StringLocaleCase = 46,
    StringNormalize = 47,
    StringPadding = 48,
    StringRepeat = 49,
    StringHtml = 50,
    StringWellFormed = 51,
    StringLastIndexOf = 52,
    RegExpFromString = 53,
    ShadowRealm = 54,
    ElementsToLocaleString = 55,
    SelfCheckOperations = 56,
    ProxyOperations = 57,
    JsonParseOperations = 58,
    StringBuilderOperations = 59,
    TypedArrayOperations = 60,
    TextEncodingOperations = 61,
    PrivateNameOperations = 62,
    SuperOperations = 63,
    ClassOperations = 64,
    DynamicImportOperations = 65,
    ReExportOperations = 66,
    ModuleFailureOperations = 67,
    GlobalBindingOperations = 68,
    ArgumentsObjectOperations = 69,
    AsyncIteratorOperations = 70,
    GeneratorOperations = 71,
    AwaitOperations = 72,
    PromiseOperations = 73,
    MapAndSetOperations = 74,
    ObjectCopyOperations = 75,
    PropertyEnumerationOperations = 76,
    PropertyDescriptorOperations = 77,
    PropertyDeletionOperations = 78,
    ArrayMutationOperations = 79,
    ArraySearchOperations = 80,
    ArrayCreationOperations = 81,
    StringSearchOperations = 82,
    StringCreationOperations = 83,
    StringComparisonOperations = 84,
    ArithmeticOperations = 85,
    ComparisonOperations = 86,
    ConversionOperations = 87,
    MembershipTestOperations = 88,
    CallOperations = 89,
    ErrorOperations = 90,
    DateOperations = 91,
    ImageDataOperations = 92,
    DirectEvalOperations = 93,
    OrderRecorder = 94,
    Date = 95,
    JsonParse = 96,
    BuiltinFunctions = 97,
    Tools = 128,
    Lint = 129,
    Install = 130,
    Fmt = 131,
    LintModuleLoading = 132,
    LintJavaScript = 133,
    Check = 134,
    TestCommand = 135,
    BuildCommand = 136,
    AotCompiler = 137,
    Repl = 138,
    Create = 139,
    Upgrade = 140,
    InternalForTesting = 141,
    Test = 142,
    CodeCoverage = 143,
    WebView = 144,
    OpenInEditor = 145,
    Unsafe = 146,
    Ffi = 147,
    Plugin = 148,
    FileSystemRouter = 149,
    Cron = 150,
    Secrets = 151,
    Shell = 152,
    Color = 153,
    Markdown = 154,
    Xml = 155,
    Json5 = 156,
    Jsonc = 157,
    Jsonl = 158,
    Yaml = 159,
    Toml = 160,
    Archive = 161,
    Semver = 162,
    Diff = 163,
    Ansi = 164,
    EscapeHtml = 165,
    Hash = 166,
    Uuid = 167,
    Csrf = 168,
    Password = 169,
    Hashers = 170,
    Sqlite = 171,
    SqliteExtensions = 172,
    Sql = 173,
    CompressionFunctions = 174,
    BunZstdCompress = 175,
    BunDeflate = 176,
    BunJsc = 177,
    ModuleGraph = 178,
    Valkey = 179,
    RuntimeTranspiler = 180,
    Macros = 181,
    FileResolution = 182,
    DataFileLoaders = 183,
    Bundler = 184,
    CssParser = 185,
    ReactCompiler = 186,
    ServeHttp2 = 187,
    LibdeflateCompressor = 188,
    BrotliEncoder = 189,
    ZstdCompressor = 190,
    NativeAddons = 191,
    Terminal = 192,
    CryptoHasher = 193,
    Udp = 194,
    DeepEquals = 195,
    Spawn = 196,
    BunSpawn = 197,
    BunSpawnSync = 198,
    ChildProcess = 199,
    Sockets = 200,
    Dns = 201,
    BunUtilities = 202,
    Mmap = 203,
    AllocUnsafe = 204,
    ExternalSerializedValues = 205,
    Image = 206,
    Cookie = 207,
    Glob = 208,
    StringWidth = 209,
    S3Responses = 210,
    S3Client = 211,
    BrotliDecoder = 212,
    Http3 = 213,
    TlsSockets = 214,
    X509 = 215,
    Tls = 216,
    BundledRootCerts = 217,
    BunInfo = 218,
    Serve = 219,
    BunFile = 220,
    FileSink = 221,
    NodeQuic = 222,
    NodeHttp2 = 223,
    NodeAssert = 224,
    NodeVm = 225,
    NodeZlib = 226,
    NodeZlibBrotli = 227,
    NodeZlibZstd = 228,
    NodeZlibZip = 229,
    Histogram = 230,
    NodeV8 = 231,
    ParseArgs = 232,
    NodeCrypto = 233,
    NodeOs = 234,
    NodeFs = 235,
    HttpParser = 236,
    StringDecoder = 237,
    NodeCluster = 238,
    NodeUrl = 239,
    NodeHttp = 240,
    NetAddresses = 241,
    NodePath = 242,
    NodeValidators = 243,
    NodeUtil = 244,
    NodeSmallModules = 245,
    FsStats = 246,
    Buffer = 247,
    NodeBufferModule = 248,
    NodeFetch = 249,
    Undici = 250,
    NodeEvents = 251,
    NodeRepl = 252,
    HtmlRewriter = 253,
    UrlPattern = 254,
    CompressionStreams = 255,
    CompressionStream = 256,
    DecompressionStream = 257,
    MessageChannel = 258,
    Dialogs = 259,
    PostMessage = 260,
    WorkerConstructor = 261,
    NodeWorker = 262,
    LegacyEncodings = 263,
    WebSocket = 264,
    WebCrypto = 265,
    StructuredClone = 266,
    TextDecoder = 267,
    TextEncoder = 268,
    Base64Globals = 269,
    CryptoObject = 270,
    CryptoGlobal = 271,
    HttpClient = 272,
    Fetch = 273,
    FetchHttp3 = 274,
    Url = 275,
    Events = 276,
    AbortSignal = 277,
    Headers = 278,
    FormData = 279,
    WebStreams = 280,
    TextDecoderStream = 281,
    Bodies = 282,
    Worker = 283,
    IntlLocale = 284,
    IntlPluralRules = 285,
    SourceMaps = 286,
    PackageFiles = 287,
    PerformanceTimeline = 288,
    PerformanceMarks = 289,
    ProcessReport = 290,
    ConsoleTable = 291,
    ProcessBinding = 292,
    ProcessExecArgv = 293,
    ProcessUsage = 294,
    Ipc = 295,
    ProcessIpc = 296,
    ProcessInformation = 297,
    ProcessControl = 298,
    ProcessExecve = 299,
    ProcessKill = 300,
    CliOptions = 301,
    HotReload = 302,
    CrashReport = 303,
    Bunfig = 304,
    ProcessStdout = 305,
    ProcessOutputStreams = 306,
    ProcessStdin = 307,
    ProcessOpenStdin = 308,
    ConsoleConstructor = 309,
    ProcessListeners = 310,
    ProcessListenerRemoval = 311,

    fn index(): u16 { return @intFromEnum(_); }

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

    static fn fromName(raw: []const u8): Feature? {
        let i: usize = 0;
        while (i < FEATURE_RECORDS.len) : (i += 1) {
            if (std.mem.eql(u8, FEATURE_RECORDS[i].label, raw)) {
                return ALL_FEATURES[i];
            }
        }
        return null;
    }

    fn label(): []const u8 { return _.record().label; }
    fn text(): []const u8 { return _.record().text; }
    fn enteredFrom(): EnteredFrom { return _.record().entered_from; }

    static fn allEnteredFrom(origin: EnteredFrom): FeatureSet {
        let set = FeatureSet.empty();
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

    fn isEngine(): bool { return _.index() < FEATURE_FIRST_EMBEDDER_INDEX; }
    fn narrowestTrimFeature(): TrimFeature? { return _.record().narrowest_trim_feature; }

    fn record(): FeatureRecord {
        let lo: usize = 0;
        let hi: usize = ALL_FEATURES.len;
        const target = _.index();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const mid_idx = ALL_FEATURES[mid].index();
            if (mid_idx == target) return FEATURE_RECORDS[mid];
            if (mid_idx < target) { lo = mid + 1; } else { hi = mid; }
        }
        unreachable;
    }
}

pub struct FeatureRecord {
    label: []const u8,
    text: []const u8,
    entered_from: EnteredFrom,
    narrowest_trim_feature: TrimFeature?,
}

pub struct TrimFeatureRecord {
    label: []const u8,
    features: []const Feature,
}

pub const ALL_FEATURES: [282]Feature = [
    Feature.Jit,
    Feature.Interpreter,
    Feature.BuiltinSourceText,
    Feature.ImageCompiler,
    Feature.WebAssembly,
    Feature.Inspector,
    Feature.Profilers,
    Feature.RegExp,
    Feature.RegExpUnicodeProperties,
    Feature.IntlCollation,
    Feature.IntlNumberFormat,
    Feature.IntlDateTimeFormat,
    Feature.IntlUnits,
    Feature.IntlSegmenter,
    Feature.IntlDisplayNames,
    Feature.IntlOther,
    Feature.Temporal,
    Feature.Atomics,
    Feature.WeakReferences,
    Feature.DataView,
    Feature.Int8Array,
    Feature.Uint8ClampedArray,
    Feature.Int16Array,
    Feature.Uint16Array,
    Feature.Int32Array,
    Feature.Uint32Array,
    Feature.Float16Array,
    Feature.Float32Array,
    Feature.Float64Array,
    Feature.BigInt64Array,
    Feature.BigUint64Array,
    Feature.TypedArraySort,
    Feature.Uint8ArrayBase64,
    Feature.RareArrayMethods,
    Feature.SetMethods,
    Feature.MapGetOrInsert,
    Feature.PromiseAll,
    Feature.PromiseAllSettled,
    Feature.PromiseAny,
    Feature.PromiseRace,
    Feature.JsonRawJson,
    Feature.MathSumPrecise,
    Feature.NumberPrecisionMethods,
    Feature.LegacyAccessors,
    Feature.EscapeUnescape,
    Feature.UriCoding,
    Feature.StringLocaleCase,
    Feature.StringNormalize,
    Feature.StringPadding,
    Feature.StringRepeat,
    Feature.StringHtml,
    Feature.StringWellFormed,
    Feature.StringLastIndexOf,
    Feature.RegExpFromString,
    Feature.ShadowRealm,
    Feature.ElementsToLocaleString,
    Feature.SelfCheckOperations,
    Feature.ProxyOperations,
    Feature.JsonParseOperations,
    Feature.StringBuilderOperations,
    Feature.TypedArrayOperations,
    Feature.TextEncodingOperations,
    Feature.PrivateNameOperations,
    Feature.SuperOperations,
    Feature.ClassOperations,
    Feature.DynamicImportOperations,
    Feature.ReExportOperations,
    Feature.ModuleFailureOperations,
    Feature.GlobalBindingOperations,
    Feature.ArgumentsObjectOperations,
    Feature.AsyncIteratorOperations,
    Feature.GeneratorOperations,
    Feature.AwaitOperations,
    Feature.PromiseOperations,
    Feature.MapAndSetOperations,
    Feature.ObjectCopyOperations,
    Feature.PropertyEnumerationOperations,
    Feature.PropertyDescriptorOperations,
    Feature.PropertyDeletionOperations,
    Feature.ArrayMutationOperations,
    Feature.ArraySearchOperations,
    Feature.ArrayCreationOperations,
    Feature.StringSearchOperations,
    Feature.StringCreationOperations,
    Feature.StringComparisonOperations,
    Feature.ArithmeticOperations,
    Feature.ComparisonOperations,
    Feature.ConversionOperations,
    Feature.MembershipTestOperations,
    Feature.CallOperations,
    Feature.ErrorOperations,
    Feature.DateOperations,
    Feature.ImageDataOperations,
    Feature.DirectEvalOperations,
    Feature.OrderRecorder,
    Feature.Date,
    Feature.JsonParse,
    Feature.BuiltinFunctions,
    Feature.Tools,
    Feature.Lint,
    Feature.Install,
    Feature.Fmt,
    Feature.LintModuleLoading,
    Feature.LintJavaScript,
    Feature.Check,
    Feature.TestCommand,
    Feature.BuildCommand,
    Feature.AotCompiler,
    Feature.Repl,
    Feature.Create,
    Feature.Upgrade,
    Feature.InternalForTesting,
    Feature.Test,
    Feature.CodeCoverage,
    Feature.WebView,
    Feature.OpenInEditor,
    Feature.Unsafe,
    Feature.Ffi,
    Feature.Plugin,
    Feature.FileSystemRouter,
    Feature.Cron,
    Feature.Secrets,
    Feature.Shell,
    Feature.Color,
    Feature.Markdown,
    Feature.Xml,
    Feature.Json5,
    Feature.Jsonc,
    Feature.Jsonl,
    Feature.Yaml,
    Feature.Toml,
    Feature.Archive,
    Feature.Semver,
    Feature.Diff,
    Feature.Ansi,
    Feature.EscapeHtml,
    Feature.Hash,
    Feature.Uuid,
    Feature.Csrf,
    Feature.Password,
    Feature.Hashers,
    Feature.Sqlite,
    Feature.SqliteExtensions,
    Feature.Sql,
    Feature.CompressionFunctions,
    Feature.BunZstdCompress,
    Feature.BunDeflate,
    Feature.BunJsc,
    Feature.ModuleGraph,
    Feature.Valkey,
    Feature.RuntimeTranspiler,
    Feature.Macros,
    Feature.FileResolution,
    Feature.DataFileLoaders,
    Feature.Bundler,
    Feature.CssParser,
    Feature.ReactCompiler,
    Feature.ServeHttp2,
    Feature.LibdeflateCompressor,
    Feature.BrotliEncoder,
    Feature.ZstdCompressor,
    Feature.NativeAddons,
    Feature.Terminal,
    Feature.CryptoHasher,
    Feature.Udp,
    Feature.DeepEquals,
    Feature.Spawn,
    Feature.BunSpawn,
    Feature.BunSpawnSync,
    Feature.ChildProcess,
    Feature.Sockets,
    Feature.Dns,
    Feature.BunUtilities,
    Feature.Mmap,
    Feature.AllocUnsafe,
    Feature.ExternalSerializedValues,
    Feature.Image,
    Feature.Cookie,
    Feature.Glob,
    Feature.StringWidth,
    Feature.S3Responses,
    Feature.S3Client,
    Feature.BrotliDecoder,
    Feature.Http3,
    Feature.TlsSockets,
    Feature.X509,
    Feature.Tls,
    Feature.BundledRootCerts,
    Feature.BunInfo,
    Feature.Serve,
    Feature.BunFile,
    Feature.FileSink,
    Feature.NodeQuic,
    Feature.NodeHttp2,
    Feature.NodeAssert,
    Feature.NodeVm,
    Feature.NodeZlib,
    Feature.NodeZlibBrotli,
    Feature.NodeZlibZstd,
    Feature.NodeZlibZip,
    Feature.Histogram,
    Feature.NodeV8,
    Feature.ParseArgs,
    Feature.NodeCrypto,
    Feature.NodeOs,
    Feature.NodeFs,
    Feature.HttpParser,
    Feature.StringDecoder,
    Feature.NodeCluster,
    Feature.NodeUrl,
    Feature.NodeHttp,
    Feature.NetAddresses,
    Feature.NodePath,
    Feature.NodeValidators,
    Feature.NodeUtil,
    Feature.NodeSmallModules,
    Feature.FsStats,
    Feature.Buffer,
    Feature.NodeBufferModule,
    Feature.NodeFetch,
    Feature.Undici,
    Feature.NodeEvents,
    Feature.NodeRepl,
    Feature.HtmlRewriter,
    Feature.UrlPattern,
    Feature.CompressionStreams,
    Feature.CompressionStream,
    Feature.DecompressionStream,
    Feature.MessageChannel,
    Feature.Dialogs,
    Feature.PostMessage,
    Feature.WorkerConstructor,
    Feature.NodeWorker,
    Feature.LegacyEncodings,
    Feature.WebSocket,
    Feature.WebCrypto,
    Feature.StructuredClone,
    Feature.TextDecoder,
    Feature.TextEncoder,
    Feature.Base64Globals,
    Feature.CryptoObject,
    Feature.CryptoGlobal,
    Feature.HttpClient,
    Feature.Fetch,
    Feature.FetchHttp3,
    Feature.Url,
    Feature.Events,
    Feature.AbortSignal,
    Feature.Headers,
    Feature.FormData,
    Feature.WebStreams,
    Feature.TextDecoderStream,
    Feature.Bodies,
    Feature.Worker,
    Feature.IntlLocale,
    Feature.IntlPluralRules,
    Feature.SourceMaps,
    Feature.PackageFiles,
    Feature.PerformanceTimeline,
    Feature.PerformanceMarks,
    Feature.ProcessReport,
    Feature.ConsoleTable,
    Feature.ProcessBinding,
    Feature.ProcessExecArgv,
    Feature.ProcessUsage,
    Feature.Ipc,
    Feature.ProcessIpc,
    Feature.ProcessInformation,
    Feature.ProcessControl,
    Feature.ProcessExecve,
    Feature.ProcessKill,
    Feature.CliOptions,
    Feature.HotReload,
    Feature.CrashReport,
    Feature.Bunfig,
    Feature.ProcessStdout,
    Feature.ProcessOutputStreams,
    Feature.ProcessStdin,
    Feature.ProcessOpenStdin,
    Feature.ConsoleConstructor,
    Feature.ProcessListeners,
    Feature.ProcessListenerRemoval,
];

pub const FEATURE_COUNT: u32 = @as(u32, ALL_FEATURES[ALL_FEATURES.len - 1].index()) + 1;

pub const ALL_TRIM_FEATURES: [85]TrimFeature = [
    TrimFeature.Cli,
    TrimFeature.Lint,
    TrimFeature.Fmt,
    TrimFeature.Check,
    TrimFeature.Install,
    TrimFeature.Aot,
    TrimFeature.Repl,
    TrimFeature.Create,
    TrimFeature.Upgrade,
    TrimFeature.Run,
    TrimFeature.Spawn,
    TrimFeature.Execve,
    TrimFeature.Reload,
    TrimFeature.OpenInEditor,
    TrimFeature.ProcessKill,
    TrimFeature.ProcessReport,
    TrimFeature.Dialogs,
    TrimFeature.Ipc,
    TrimFeature.NativeCode,
    TrimFeature.Jit,
    TrimFeature.Interpreter,
    TrimFeature.Bundler,
    TrimFeature.Macros,
    TrimFeature.Test,
    TrimFeature.Inspector,
    TrimFeature.Profiler,
    TrimFeature.SourceMaps,
    TrimFeature.Image,
    TrimFeature.Archive,
    TrimFeature.Sqlite,
    TrimFeature.Sql,
    TrimFeature.Redis,
    TrimFeature.S3,
    TrimFeature.HtmlRewriter,
    TrimFeature.Ffi,
    TrimFeature.NativeAddons,
    TrimFeature.Webassembly,
    TrimFeature.Shell,
    TrimFeature.Webview,
    TrimFeature.Fetch,
    TrimFeature.Serve,
    TrimFeature.BunInfo,
    TrimFeature.Sockets,
    TrimFeature.Dns,
    TrimFeature.Http2,
    TrimFeature.Http3,
    TrimFeature.BundledRootCerts,
    TrimFeature.Websocket,
    TrimFeature.Udp,
    TrimFeature.Worker,
    TrimFeature.NodeVm,
    TrimFeature.NodeCrypto,
    TrimFeature.WebCrypto,
    TrimFeature.Password,
    TrimFeature.Brotli,
    TrimFeature.Intl,
    TrimFeature.IntlSegmenter,
    TrimFeature.Temporal,
    TrimFeature.BunJsc,
    TrimFeature.Serialize,
    TrimFeature.ShadowRealm,
    TrimFeature.ModuleGraph,
    TrimFeature.Mmap,
    TrimFeature.AllocUnsafe,
    TrimFeature.Plugin,
    TrimFeature.FsRouter,
    TrimFeature.Terminal,
    TrimFeature.Cron,
    TrimFeature.Secrets,
    TrimFeature.Markdown,
    TrimFeature.Yaml,
    TrimFeature.Toml,
    TrimFeature.Json5,
    TrimFeature.Jsonc,
    TrimFeature.Jsonl,
    TrimFeature.Xml,
    TrimFeature.Glob,
    TrimFeature.Semver,
    TrimFeature.Diff,
    TrimFeature.Color,
    TrimFeature.Cookie,
    TrimFeature.Csrf,
    TrimFeature.Hash,
    TrimFeature.CryptoHasher,
    TrimFeature.UrlPattern,
];

const TRIM_F_0: [14]Feature = [ Feature.ImageCompiler, Feature.Tools, Feature.Lint, Feature.Install, Feature.Fmt, Feature.LintModuleLoading, Feature.LintJavaScript, Feature.Check, Feature.TestCommand, Feature.BuildCommand, Feature.AotCompiler, Feature.Repl, Feature.Create, Feature.Upgrade ];
const TRIM_F_1: [2]Feature = [ Feature.Lint, Feature.LintModuleLoading ];
const TRIM_F_2: [2]Feature = [ Feature.Fmt, Feature.LintModuleLoading ];
const TRIM_F_3: [1]Feature = [ Feature.Check ];
const TRIM_F_4: [1]Feature = [ Feature.Install ];
const TRIM_F_5: [2]Feature = [ Feature.ImageCompiler, Feature.AotCompiler ];
const TRIM_F_6: [1]Feature = [ Feature.Repl ];
const TRIM_F_7: [1]Feature = [ Feature.Create ];
const TRIM_F_8: [1]Feature = [ Feature.Upgrade ];
const TRIM_F_9: [1]Feature = [ Feature.Tools ];
const TRIM_F_10: [14]Feature = [ Feature.InternalForTesting, Feature.WebView, Feature.OpenInEditor, Feature.Cron, Feature.Shell, Feature.Terminal, Feature.Spawn, Feature.BunSpawn, Feature.BunSpawnSync, Feature.ChildProcess, Feature.NodeCluster, Feature.ProcessExecve, Feature.HotReload, Feature.CrashReport ];
const TRIM_F_11: [1]Feature = [ Feature.ProcessExecve ];
const TRIM_F_12: [1]Feature = [ Feature.HotReload ];
const TRIM_F_13: [1]Feature = [ Feature.OpenInEditor ];
const TRIM_F_14: [1]Feature = [ Feature.ProcessKill ];
const TRIM_F_15: [1]Feature = [ Feature.ProcessReport ];
const TRIM_F_16: [1]Feature = [ Feature.Dialogs ];
const TRIM_F_17: [2]Feature = [ Feature.Ipc, Feature.ProcessIpc ];
const TRIM_F_18: [3]Feature = [ Feature.Ffi, Feature.SqliteExtensions, Feature.NativeAddons ];
const TRIM_F_19: [1]Feature = [ Feature.Jit ];
const TRIM_F_20: [4]Feature = [ Feature.Interpreter, Feature.BuiltinSourceText, Feature.RuntimeTranspiler, Feature.DataFileLoaders ];
const TRIM_F_21: [5]Feature = [ Feature.BuildCommand, Feature.InternalForTesting, Feature.Bundler, Feature.CssParser, Feature.ReactCompiler ];
const TRIM_F_22: [1]Feature = [ Feature.Macros ];
const TRIM_F_23: [4]Feature = [ Feature.TestCommand, Feature.InternalForTesting, Feature.Test, Feature.CodeCoverage ];
const TRIM_F_24: [1]Feature = [ Feature.Inspector ];
const TRIM_F_25: [2]Feature = [ Feature.Profilers, Feature.CodeCoverage ];
const TRIM_F_26: [1]Feature = [ Feature.SourceMaps ];
const TRIM_F_27: [1]Feature = [ Feature.Image ];
const TRIM_F_28: [1]Feature = [ Feature.Archive ];
const TRIM_F_29: [2]Feature = [ Feature.Sqlite, Feature.SqliteExtensions ];
const TRIM_F_30: [1]Feature = [ Feature.Sql ];
const TRIM_F_31: [1]Feature = [ Feature.Valkey ];
const TRIM_F_32: [2]Feature = [ Feature.S3Responses, Feature.S3Client ];
const TRIM_F_33: [1]Feature = [ Feature.HtmlRewriter ];
const TRIM_F_34: [1]Feature = [ Feature.Ffi ];
const TRIM_F_35: [1]Feature = [ Feature.NativeAddons ];
const TRIM_F_36: [1]Feature = [ Feature.WebAssembly ];
const TRIM_F_37: [1]Feature = [ Feature.Shell ];
const TRIM_F_38: [1]Feature = [ Feature.WebView ];
const TRIM_F_39: [3]Feature = [ Feature.HttpClient, Feature.Fetch, Feature.FetchHttp3 ];
const TRIM_F_40: [2]Feature = [ Feature.BunInfo, Feature.Serve ];
const TRIM_F_41: [1]Feature = [ Feature.BunInfo ];
const TRIM_F_42: [1]Feature = [ Feature.Sockets ];
const TRIM_F_43: [1]Feature = [ Feature.Dns ];
const TRIM_F_44: [2]Feature = [ Feature.ServeHttp2, Feature.NodeHttp2 ];
const TRIM_F_45: [3]Feature = [ Feature.Http3, Feature.NodeQuic, Feature.FetchHttp3 ];
const TRIM_F_46: [1]Feature = [ Feature.BundledRootCerts ];
const TRIM_F_47: [1]Feature = [ Feature.WebSocket ];
const TRIM_F_48: [1]Feature = [ Feature.Udp ];
const TRIM_F_49: [2]Feature = [ Feature.WorkerConstructor, Feature.Worker ];
const TRIM_F_50: [1]Feature = [ Feature.NodeVm ];
const TRIM_F_51: [1]Feature = [ Feature.NodeCrypto ];
const TRIM_F_52: [1]Feature = [ Feature.WebCrypto ];
const TRIM_F_53: [1]Feature = [ Feature.Password ];
const TRIM_F_54: [3]Feature = [ Feature.BrotliEncoder, Feature.BrotliDecoder, Feature.NodeZlibBrotli ];
const TRIM_F_55: [9]Feature = [ Feature.IntlCollation, Feature.IntlNumberFormat, Feature.IntlDateTimeFormat, Feature.IntlUnits, Feature.IntlSegmenter, Feature.IntlDisplayNames, Feature.IntlOther, Feature.IntlLocale, Feature.IntlPluralRules ];
const TRIM_F_56: [1]Feature = [ Feature.IntlSegmenter ];
const TRIM_F_57: [1]Feature = [ Feature.Temporal ];
const TRIM_F_58: [1]Feature = [ Feature.BunJsc ];
const TRIM_F_59: [1]Feature = [ Feature.ExternalSerializedValues ];
const TRIM_F_60: [1]Feature = [ Feature.ShadowRealm ];
const TRIM_F_61: [1]Feature = [ Feature.ModuleGraph ];
const TRIM_F_62: [1]Feature = [ Feature.Mmap ];
const TRIM_F_63: [1]Feature = [ Feature.AllocUnsafe ];
const TRIM_F_64: [1]Feature = [ Feature.Plugin ];
const TRIM_F_65: [1]Feature = [ Feature.FileSystemRouter ];
const TRIM_F_66: [1]Feature = [ Feature.Terminal ];
const TRIM_F_67: [1]Feature = [ Feature.Cron ];
const TRIM_F_68: [1]Feature = [ Feature.Secrets ];
const TRIM_F_69: [1]Feature = [ Feature.Markdown ];
const TRIM_F_70: [1]Feature = [ Feature.Yaml ];
const TRIM_F_71: [1]Feature = [ Feature.Toml ];
const TRIM_F_72: [1]Feature = [ Feature.Json5 ];
const TRIM_F_73: [1]Feature = [ Feature.Jsonc ];
const TRIM_F_74: [1]Feature = [ Feature.Jsonl ];
const TRIM_F_75: [1]Feature = [ Feature.Xml ];
const TRIM_F_76: [1]Feature = [ Feature.Glob ];
const TRIM_F_77: [1]Feature = [ Feature.Semver ];
const TRIM_F_78: [1]Feature = [ Feature.Diff ];
const TRIM_F_79: [1]Feature = [ Feature.Color ];
const TRIM_F_80: [1]Feature = [ Feature.Cookie ];
const TRIM_F_81: [1]Feature = [ Feature.Csrf ];
const TRIM_F_82: [2]Feature = [ Feature.Hash, Feature.Hashers ];
const TRIM_F_83: [1]Feature = [ Feature.CryptoHasher ];
const TRIM_F_84: [1]Feature = [ Feature.UrlPattern ];

pub const FEATURE_RECORDS: [282]FeatureRecord = [
    FeatureRecord{ label: "JIT", text: "the JIT compilers", entered_from: .Startup, narrowest_trim_feature: .Jit },
    FeatureRecord{ label: "Interpreter", text: "eval, new Function and the JavaScript interpreter", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "BuiltinSourceText", text: "the source code of built-in functions", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "ImageCompiler", text: "the ahead-of-time compiler's code generator", entered_from: .CommandLine, narrowest_trim_feature: .Aot },
    FeatureRecord{ label: "WebAssembly", text: "WebAssembly", entered_from: .Program, narrowest_trim_feature: .Webassembly },
    FeatureRecord{ label: "Inspector", text: "the debugger and node:inspector", entered_from: .Program, narrowest_trim_feature: .Inspector },
    FeatureRecord{ label: "Profilers", text: "the CPU and heap profilers, heap snapshots and code coverage", entered_from: .Program, narrowest_trim_feature: .Profiler },
    FeatureRecord{ label: "RegExp", text: "regular expressions", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "RegExpUnicodeProperties", text: "Unicode property escapes in regular expressions", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "IntlCollation", text: "Intl.Collator and localeCompare", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlNumberFormat", text: "Intl.NumberFormat, Intl.DurationFormat and toLocaleString on numbers and BigInts", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlDateTimeFormat", text: "Intl.DateTimeFormat and toLocaleString, toLocaleDateString and toLocaleTimeString on Date and Temporal objects", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlUnits", text: "units in Intl.NumberFormat, Intl.DurationFormat and toLocaleString", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlSegmenter", text: "Intl.Segmenter", entered_from: .Program, narrowest_trim_feature: .IntlSegmenter },
    FeatureRecord{ label: "IntlDisplayNames", text: "Intl.DisplayNames", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlOther", text: "Intl.ListFormat, Intl.Locale, Intl.PluralRules, Intl.RelativeTimeFormat, Intl.getCanonicalLocales and Intl.supportedValuesOf", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "Temporal", text: "Temporal and Date.prototype.toTemporalInstant", entered_from: .Program, narrowest_trim_feature: .Temporal },
    FeatureRecord{ label: "Atomics", text: "Atomics", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "WeakReferences", text: "WeakRef and FinalizationRegistry", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "DataView", text: "DataView", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Int8Array", text: "Int8Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Uint8ClampedArray", text: "Uint8ClampedArray", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Int16Array", text: "Int16Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Uint16Array", text: "Uint16Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Int32Array", text: "Int32Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Uint32Array", text: "Uint32Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Float16Array", text: "Float16Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Float32Array", text: "Float32Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Float64Array", text: "Float64Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BigInt64Array", text: "BigInt64Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BigUint64Array", text: "BigUint64Array", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "TypedArraySort", text: "sort and toSorted on typed arrays", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Uint8ArrayBase64", text: "Uint8Array's toBase64, fromBase64, setFromBase64, toHex, fromHex and setFromHex", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "RareArrayMethods", text: "Array.prototype.copyWithin, toSpliced, toReversed, toSorted, with, lastIndexOf and flat", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "SetMethods", text: "Set.prototype.union, intersection, difference, symmetricDifference, isSubsetOf, isSupersetOf and isDisjointFrom", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "MapGetOrInsert", text: "getOrInsert and getOrInsertComputed on Map and WeakMap", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "PromiseAll", text: "Promise.all", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "PromiseAllSettled", text: "Promise.allSettled", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "PromiseAny", text: "Promise.any", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "PromiseRace", text: "Promise.race", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "JSONRawJSON", text: "JSON.rawJSON", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "MathSumPrecise", text: "Math.sumPrecise", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NumberPrecisionMethods", text: "Number.prototype.toFixed, toExponential and toPrecision", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "LegacyAccessors", text: "__defineGetter__, __defineSetter__, __lookupGetter__ and __lookupSetter__", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "EscapeUnescape", text: "escape and unescape", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "URICoding", text: "encodeURI, encodeURIComponent, decodeURI and decodeURIComponent", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringLocaleCase", text: "String.prototype.toLocaleLowerCase and toLocaleUpperCase", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringNormalize", text: "String.prototype.normalize", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringPadding", text: "String.prototype.padStart and padEnd", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringRepeat", text: "String.prototype.repeat", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringHTML", text: "String.prototype.anchor, big, blink, bold and the other nine HTML methods", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringWellFormed", text: "String.prototype.isWellFormed and toWellFormed", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringLastIndexOf", text: "String.prototype.lastIndexOf", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "RegExpFromString", text: "regular expressions created from strings at run time with RegExp, compile, match, matchAll or search", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ShadowRealm", text: "ShadowRealm", entered_from: .Program, narrowest_trim_feature: .ShadowRealm },
    FeatureRecord{ label: "ElementsToLocaleString", text: "toLocaleString on arrays and typed arrays", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "SelfCheckOperations", text: "what compiled code calls for the checks that compiled code makes of itself under the flags that ask for them", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProxyOperations", text: "what compiled code calls for proxies", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "JSONParseOperations", text: "what compiled code calls for JSON.parse of a text whose shape the compiler knows", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringBuilderOperations", text: "what compiled code calls for strings that are built piece by piece", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "TypedArrayOperations", text: "what compiled code calls for typed arrays", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "TextEncodingOperations", text: "what compiled code calls for TextEncoder and TextDecoder", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "PrivateNameOperations", text: "what compiled code calls for private names of classes", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "SuperOperations", text: "what compiled code calls for super", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ClassOperations", text: "what compiled code calls for classes", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "DynamicImportOperations", text: "what compiled code calls for import() and names of modules that are computed", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ReExportOperations", text: "what compiled code calls for exports that CommonJS files pass on", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ModuleFailureOperations", text: "what compiled code calls for modules that throw, are mocked or are loaded again", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "GlobalBindingOperations", text: "what compiled code calls for global variables that are found by name", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ArgumentsObjectOperations", text: "what compiled code calls for the arguments object", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "AsyncIteratorOperations", text: "what compiled code calls for for await and async generators", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "GeneratorOperations", text: "what compiled code calls for generators", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "AwaitOperations", text: "what compiled code calls for await", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "PromiseOperations", text: "what compiled code calls for promises", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "MapAndSetOperations", text: "what compiled code calls for Map, Set and WeakMap", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ObjectCopyOperations", text: "what compiled code calls for object spread, rest and Object.assign", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "PropertyEnumerationOperations", text: "what compiled code calls for Object.keys, values, entries and for in", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "PropertyDescriptorOperations", text: "what compiled code calls for property descriptors, accessors and prototypes", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "PropertyDeletionOperations", text: "what compiled code calls for delete", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ArrayMutationOperations", text: "what compiled code calls for Array.prototype.splice, unshift, sort and join", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ArraySearchOperations", text: "what compiled code calls for Array.prototype.indexOf and includes", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ArrayCreationOperations", text: "what compiled code calls for array literals, spread and lists", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringSearchOperations", text: "what compiled code calls for searches in strings", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringCreationOperations", text: "what compiled code calls for strings made of strings and numbers", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringComparisonOperations", text: "what compiled code calls for comparisons of strings", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ArithmeticOperations", text: "what compiled code calls for arithmetic on values of any type", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ComparisonOperations", text: "what compiled code calls for comparisons of values of any type", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ConversionOperations", text: "what compiled code calls for conversions of values of any type", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "MembershipTestOperations", text: "what compiled code calls for in, instanceof and hasOwn", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "CallOperations", text: "what compiled code calls for calls with a list, bound functions and constructors", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ErrorOperations", text: "what compiled code calls for errors that compiled code makes and throws", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "DateOperations", text: "what compiled code calls for Date and formats with a pattern", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "ImageDataOperations", text: "what compiled code calls for objects, maps and sets that are made from data of the image", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "DirectEvalOperations", text: "what compiled code calls for a direct eval, which throws where the build forbids code from strings", entered_from: .CompiledCode, narrowest_trim_feature: null },
    FeatureRecord{ label: "OrderRecorder", text: "what --aot-record-order adds: the recorder of an order file", entered_from: .Startup, narrowest_trim_feature: null },
    FeatureRecord{ label: "Date", text: "Date, except Date.now and Date.UTC", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "JSONParse", text: "JSON.parse", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BuiltinFunctions", text: "built-in functions", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Tools", text: "the Bun command line", entered_from: .CommandLine, narrowest_trim_feature: .Run },
    FeatureRecord{ label: "Lint", text: "bun lint", entered_from: .CommandLine, narrowest_trim_feature: .Lint },
    FeatureRecord{ label: "Install", text: "bun install, bunx and the rest of the package manager", entered_from: .CommandLine, narrowest_trim_feature: .Install },
    FeatureRecord{ label: "Fmt", text: "bun fmt", entered_from: .CommandLine, narrowest_trim_feature: .Fmt },
    FeatureRecord{ label: "LintModuleLoading", text: "the module loading of bun lint and bun fmt", entered_from: .CommandLine, narrowest_trim_feature: .Lint },
    FeatureRecord{ label: "LintJavaScript", text: "the JavaScript plugins of bun lint and bun fmt", entered_from: .CommandLine, narrowest_trim_feature: .Cli },
    FeatureRecord{ label: "Check", text: "bun check, and type checking in bun build and Bun.build", entered_from: .CommandLine, narrowest_trim_feature: .Check },
    FeatureRecord{ label: "TestCommand", text: "the bun test command", entered_from: .CommandLine, narrowest_trim_feature: .Test },
    FeatureRecord{ label: "BuildCommand", text: "the bun build command", entered_from: .CommandLine, narrowest_trim_feature: .Bundler },
    FeatureRecord{ label: "AotCompiler", text: "the ahead-of-time compiler", entered_from: .CommandLine, narrowest_trim_feature: .Aot },
    FeatureRecord{ label: "Repl", text: "bun repl", entered_from: .CommandLine, narrowest_trim_feature: .Repl },
    FeatureRecord{ label: "Create", text: "bun create and bun init", entered_from: .CommandLine, narrowest_trim_feature: .Create },
    FeatureRecord{ label: "Upgrade", text: "bun upgrade", entered_from: .CommandLine, narrowest_trim_feature: .Upgrade },
    FeatureRecord{ label: "InternalForTesting", text: "bun:internal-for-testing and internal/test/binding", entered_from: .CommandLine, narrowest_trim_feature: .Test },
    FeatureRecord{ label: "Test", text: "bun:test and node:test", entered_from: .Program, narrowest_trim_feature: .Test },
    FeatureRecord{ label: "CodeCoverage", text: "code coverage in bun test and bun:jsc", entered_from: .Program, narrowest_trim_feature: .Profiler },
    FeatureRecord{ label: "WebView", text: "Bun.WebView", entered_from: .Program, narrowest_trim_feature: .Webview },
    FeatureRecord{ label: "OpenInEditor", text: "Bun.openInEditor", entered_from: .Program, narrowest_trim_feature: .OpenInEditor },
    FeatureRecord{ label: "Unsafe", text: "Bun.unsafe", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Ffi", text: "bun:ffi and its C compiler", entered_from: .Program, narrowest_trim_feature: .Ffi },
    FeatureRecord{ label: "Plugin", text: "Bun.plugin", entered_from: .Program, narrowest_trim_feature: .Plugin },
    FeatureRecord{ label: "FileSystemRouter", text: "Bun.FileSystemRouter", entered_from: .Program, narrowest_trim_feature: .FsRouter },
    FeatureRecord{ label: "Cron", text: "Bun.cron", entered_from: .Program, narrowest_trim_feature: .Cron },
    FeatureRecord{ label: "Secrets", text: "Bun.secrets", entered_from: .Program, narrowest_trim_feature: .Secrets },
    FeatureRecord{ label: "Shell", text: "the Bun.$ shell", entered_from: .Program, narrowest_trim_feature: .Shell },
    FeatureRecord{ label: "Color", text: "Bun.color", entered_from: .Program, narrowest_trim_feature: .Color },
    FeatureRecord{ label: "Markdown", text: "Bun.markdown", entered_from: .Program, narrowest_trim_feature: .Markdown },
    FeatureRecord{ label: "Xml", text: "Bun.XML", entered_from: .Program, narrowest_trim_feature: .Xml },
    FeatureRecord{ label: "Json5", text: "Bun.JSON5", entered_from: .Program, narrowest_trim_feature: .Json5 },
    FeatureRecord{ label: "Jsonc", text: "Bun.JSONC", entered_from: .Program, narrowest_trim_feature: .Jsonc },
    FeatureRecord{ label: "Jsonl", text: "Bun.JSONL", entered_from: .Program, narrowest_trim_feature: .Jsonl },
    FeatureRecord{ label: "Yaml", text: "Bun.YAML", entered_from: .Program, narrowest_trim_feature: .Yaml },
    FeatureRecord{ label: "Toml", text: "Bun.TOML", entered_from: .Program, narrowest_trim_feature: .Toml },
    FeatureRecord{ label: "Archive", text: "Bun.Archive", entered_from: .Program, narrowest_trim_feature: .Archive },
    FeatureRecord{ label: "Semver", text: "Bun.semver", entered_from: .Program, narrowest_trim_feature: .Semver },
    FeatureRecord{ label: "Diff", text: "Bun.diff", entered_from: .Program, narrowest_trim_feature: .Diff },
    FeatureRecord{ label: "Ansi", text: "Bun.sliceAnsi and Bun.wrapAnsi", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "EscapeHtml", text: "Bun.escapeHTML", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Hash", text: "Bun.hash", entered_from: .Program, narrowest_trim_feature: .Hash },
    FeatureRecord{ label: "Uuid", text: "Bun.randomUUIDv5 and Bun.randomUUIDv7", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Csrf", text: "Bun.CSRF", entered_from: .Program, narrowest_trim_feature: .Csrf },
    FeatureRecord{ label: "Password", text: "Bun.password", entered_from: .Program, narrowest_trim_feature: .Password },
    FeatureRecord{ label: "Hashers", text: "Bun.sha and the hash classes from Bun.MD4 to Bun.SHA512_256", entered_from: .Program, narrowest_trim_feature: .Hash },
    FeatureRecord{ label: "Sqlite", text: "bun:sqlite and node:sqlite", entered_from: .Program, narrowest_trim_feature: .Sqlite },
    FeatureRecord{ label: "SqliteExtensions", text: "loadExtension in bun:sqlite and node:sqlite", entered_from: .Program, narrowest_trim_feature: .Sqlite },
    FeatureRecord{ label: "Sql", text: "Bun.sql and Bun.SQL for PostgreSQL and MySQL", entered_from: .Program, narrowest_trim_feature: .Sql },
    FeatureRecord{ label: "CompressionFunctions", text: "Bun.gunzipSync, Bun.inflateSync, Bun.zstdDecompress and Bun.zstdDecompressSync", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BunZstdCompress", text: "Bun.zstdCompress and Bun.zstdCompressSync", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BunDeflate", text: "Bun.gzipSync and Bun.deflateSync", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BunJsc", text: "bun:jsc", entered_from: .Program, narrowest_trim_feature: .BunJsc },
    FeatureRecord{ label: "ModuleGraph", text: "Bun.ModuleGraph", entered_from: .Program, narrowest_trim_feature: .ModuleGraph },
    FeatureRecord{ label: "Valkey", text: "Bun.redis and Bun.RedisClient", entered_from: .Program, narrowest_trim_feature: .Redis },
    FeatureRecord{ label: "RuntimeTranspiler", text: "Bun.Transpiler and the transpiler for code loaded at run time", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "Macros", text: "macros", entered_from: .Program, narrowest_trim_feature: .Macros },
    FeatureRecord{ label: "FileResolution", text: "finding modules that aren't in the executable", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "DataFileLoaders", text: "import() and require() of JSON, TOML, YAML, text and other data files that aren't in the executable", entered_from: .Program, narrowest_trim_feature: .Interpreter },
    FeatureRecord{ label: "Bundler", text: "Bun.build, HTML imports and the development server", entered_from: .Program, narrowest_trim_feature: .Bundler },
    FeatureRecord{ label: "CssParser", text: "the CSS parser", entered_from: .Program, narrowest_trim_feature: .Bundler },
    FeatureRecord{ label: "ReactCompiler", text: "the React Compiler", entered_from: .Program, narrowest_trim_feature: .Bundler },
    FeatureRecord{ label: "ServeHttp2", text: "HTTP/2 and HTTP/3 in Bun.serve", entered_from: .Program, narrowest_trim_feature: .Http2 },
    FeatureRecord{ label: "LibdeflateCompressor", text: "gzip and deflate compression with libdeflate", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BrotliEncoder", text: "Brotli compression", entered_from: .Program, narrowest_trim_feature: .Brotli },
    FeatureRecord{ label: "ZstdCompressor", text: "zstd compression", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NativeAddons", text: "native addons, process.dlopen and N-API", entered_from: .Program, narrowest_trim_feature: .NativeAddons },
    FeatureRecord{ label: "Terminal", text: "Bun.Terminal", entered_from: .Program, narrowest_trim_feature: .Terminal },
    FeatureRecord{ label: "CryptoHasher", text: "Bun.CryptoHasher", entered_from: .Program, narrowest_trim_feature: .CryptoHasher },
    FeatureRecord{ label: "Udp", text: "Bun.udpSocket and node:dgram", entered_from: .Program, narrowest_trim_feature: .Udp },
    FeatureRecord{ label: "DeepEquals", text: "Bun.deepEquals, Bun.deepMatch, util.isDeepStrictEqual and assert.partialDeepStrictEqual", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Spawn", text: "Bun.spawn and Bun.spawnSync", entered_from: .Program, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "BunSpawn", text: "Bun.spawn", entered_from: .Program, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "BunSpawnSync", text: "Bun.spawnSync", entered_from: .Program, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "ChildProcess", text: "child process support", entered_from: .Program, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "Sockets", text: "Bun.listen, Bun.connect and node:net", entered_from: .Program, narrowest_trim_feature: .Sockets },
    FeatureRecord{ label: "Dns", text: "Bun.dns and node:dns", entered_from: .Program, narrowest_trim_feature: .Dns },
    FeatureRecord{ label: "BunUtilities", text: "Bun.stripANSI, Bun.which, Bun.indexOfLine, Bun.sleep, Bun.sleepSync, Bun.gc, Bun.shrink, Bun.nanoseconds, Bun.peek and Bun.concatArrayBuffers", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Mmap", text: "Bun.mmap", entered_from: .Program, narrowest_trim_feature: .Mmap },
    FeatureRecord{ label: "AllocUnsafe", text: "Bun.allocUnsafe", entered_from: .Program, narrowest_trim_feature: .AllocUnsafe },
    FeatureRecord{ label: "ExternalSerializedValues", text: "serialize and deserialize in bun:jsc and node:v8, and IPC with advanced serialization", entered_from: .Program, narrowest_trim_feature: .Serialize },
    FeatureRecord{ label: "Image", text: "Bun.Image", entered_from: .Program, narrowest_trim_feature: .Image },
    FeatureRecord{ label: "Cookie", text: "Bun.Cookie and Bun.CookieMap", entered_from: .Program, narrowest_trim_feature: .Cookie },
    FeatureRecord{ label: "Glob", text: "Bun.Glob", entered_from: .Program, narrowest_trim_feature: .Glob },
    FeatureRecord{ label: "StringWidth", text: "Bun.stringWidth", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "S3Responses", text: "S3 response parsing", entered_from: .Program, narrowest_trim_feature: .S3 },
    FeatureRecord{ label: "S3Client", text: "Bun.s3, Bun.S3Client and s3: URLs", entered_from: .Program, narrowest_trim_feature: .S3 },
    FeatureRecord{ label: "BrotliDecoder", text: "Brotli decompression", entered_from: .Program, narrowest_trim_feature: .Brotli },
    FeatureRecord{ label: "Http3", text: "HTTP/3 in Bun.serve", entered_from: .Program, narrowest_trim_feature: .Http3 },
    FeatureRecord{ label: "TlsSockets", text: "TLS sockets and servers", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "X509", text: "crypto.X509Certificate and crypto.KeyObject", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Tls", text: "TLS", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "BundledRootCerts", text: "the bundled root certificates", entered_from: .Startup, narrowest_trim_feature: .BundledRootCerts },
    FeatureRecord{ label: "BunInfo", text: "the development server's /bun:info route", entered_from: .Program, narrowest_trim_feature: .BunInfo },
    FeatureRecord{ label: "Serve", text: "Bun.serve", entered_from: .Program, narrowest_trim_feature: .Serve },
    FeatureRecord{ label: "BunFile", text: "Bun.file and Bun.write", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "FileSink", text: "FileSink and .writer()", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeQuic", text: "node:quic", entered_from: .Program, narrowest_trim_feature: .Http3 },
    FeatureRecord{ label: "NodeHttp2", text: "node:http2", entered_from: .Program, narrowest_trim_feature: .Http2 },
    FeatureRecord{ label: "NodeAssert", text: "the diffs in node:assert errors", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeVm", text: "node:vm", entered_from: .Program, narrowest_trim_feature: .NodeVm },
    FeatureRecord{ label: "NodeZlib", text: "node:zlib", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeZlibBrotli", text: "Brotli streams in node:zlib", entered_from: .Program, narrowest_trim_feature: .Brotli },
    FeatureRecord{ label: "NodeZlibZstd", text: "zstd streams in node:zlib", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeZlibZip", text: "ZIP archives in node:zlib", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Histogram", text: "perf_hooks.createHistogram and perf_hooks.monitorEventLoopDelay", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeV8", text: "node:v8", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ParseArgs", text: "util.parseArgs", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeCrypto", text: "node:crypto", entered_from: .Program, narrowest_trim_feature: .NodeCrypto },
    FeatureRecord{ label: "NodeOs", text: "node:os", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeFs", text: "node:fs", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "HttpParser", text: "HTTPParser and process.binding('http_parser')", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "StringDecoder", text: "node:string_decoder", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeCluster", text: "node:cluster", entered_from: .Program, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "NodeUrl", text: "url.domainToASCII and url.domainToUnicode", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeHttp", text: "node:http and node:https servers", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NetAddresses", text: "net.BlockList and net.SocketAddress", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodePath", text: "node:path", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeValidators", text: "argument validation in Node.js modules", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeUtil", text: "node:util, util.inspect and events.getEventListeners", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeSmallModules", text: "node:util/types and node:constants", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "FsStats", text: "fs.Stats, BigIntStats, StatFs and Dirent", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Buffer", text: "Buffer", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeBufferModule", text: "node:buffer", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeFetch", text: "node-fetch", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Undici", text: "undici", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeEvents", text: "node:events", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "NodeRepl", text: "node:repl", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "HtmlRewriter", text: "HTMLRewriter", entered_from: .Program, narrowest_trim_feature: .HtmlRewriter },
    FeatureRecord{ label: "UrlPattern", text: "URLPattern", entered_from: .Program, narrowest_trim_feature: .UrlPattern },
    FeatureRecord{ label: "CompressionStreams", text: "CompressionStream and DecompressionStream", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "CompressionStream", text: "CompressionStream", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "DecompressionStream", text: "DecompressionStream", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "MessageChannel", text: "MessageChannel, MessagePort and BroadcastChannel", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Dialogs", text: "alert, confirm and prompt", entered_from: .Program, narrowest_trim_feature: .Dialogs },
    FeatureRecord{ label: "PostMessage", text: "the postMessage global", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "WorkerConstructor", text: "Worker and node:worker_threads", entered_from: .Program, narrowest_trim_feature: .Worker },
    FeatureRecord{ label: "NodeWorker", text: "the Worker of node:worker_threads", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "LegacyEncodings", text: "TextDecoder encodings other than UTF-8, UTF-16 and Latin-1", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "WebSocket", text: "the WebSocket client", entered_from: .Program, narrowest_trim_feature: .Websocket },
    FeatureRecord{ label: "WebCrypto", text: "crypto.subtle, SubtleCrypto and CryptoKey", entered_from: .Program, narrowest_trim_feature: .WebCrypto },
    FeatureRecord{ label: "StructuredClone", text: "structuredClone and the structured clone algorithm", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "TextDecoder", text: "TextDecoder", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "TextEncoder", text: "TextEncoder", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Base64Globals", text: "atob and btoa", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "CryptoObject", text: "crypto.getRandomValues, crypto.randomUUID and crypto.timingSafeEqual", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "CryptoGlobal", text: "the crypto global", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "HttpClient", text: "the HTTP client behind fetch, S3 and WebSocket", entered_from: .Program, narrowest_trim_feature: .Fetch },
    FeatureRecord{ label: "Fetch", text: "fetch and Bun.FetchSession", entered_from: .Program, narrowest_trim_feature: .Fetch },
    FeatureRecord{ label: "FetchHttp3", text: "HTTP/3 in fetch", entered_from: .Program, narrowest_trim_feature: .Fetch },
    FeatureRecord{ label: "Url", text: "URL and URLSearchParams", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Events", text: "Event, CustomEvent, ErrorEvent, MessageEvent and CloseEvent", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "AbortSignal", text: "AbortController and AbortSignal", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Headers", text: "Headers", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "FormData", text: "FormData and .formData()", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "WebStreams", text: "ReadableStream, WritableStream and TransformStream", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "TextDecoderStream", text: "TextDecoderStream", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Bodies", text: "Blob, File, Request, Response, Bun.stdin, Bun.stdout and Bun.stderr", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Worker", text: "worker threads", entered_from: .Program, narrowest_trim_feature: .Worker },
    FeatureRecord{ label: "IntlLocale", text: "Intl.Locale and Intl.supportedValuesOf", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "IntlPluralRules", text: "Intl.PluralRules and Intl.RelativeTimeFormat", entered_from: .Program, narrowest_trim_feature: .Intl },
    FeatureRecord{ label: "SourceMaps", text: "source maps in stack traces, and node:module's SourceMap and findSourceMap", entered_from: .Program, narrowest_trim_feature: .SourceMaps },
    FeatureRecord{ label: "PackageFiles", text: "run-time loading of package.json and tsconfig.json", entered_from: .Startup, narrowest_trim_feature: null },
    FeatureRecord{ label: "PerformanceTimeline", text: "PerformanceObserver, performance.getEntries, node:perf_hooks and the rest of the performance timeline", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "PerformanceMarks", text: "performance.mark and performance.measure", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessReport", text: "process.report", entered_from: .Program, narrowest_trim_feature: .ProcessReport },
    FeatureRecord{ label: "ConsoleTable", text: "console.table and Bun.inspect.table", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessBinding", text: "process.binding", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessExecArgv", text: "process.execArgv", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessUsage", text: "process.memoryUsage, cpuUsage, threadCpuUsage, resourceUsage, uptime, availableMemory and constrainedMemory", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "Ipc", text: "IPC with a parent or child process", entered_from: .Program, narrowest_trim_feature: .Ipc },
    FeatureRecord{ label: "ProcessIpc", text: "process.send, process.disconnect and process.channel", entered_from: .Program, narrowest_trim_feature: .Ipc },
    FeatureRecord{ label: "ProcessInformation", text: "process.versions, release, config, features, allowedNodeEnvironmentFlags, revision, mainModule, finalization, assert, ref, unref, loadEnvFile, setSourceMapsEnabled, setUncaughtExceptionCaptureCallback and hasUncaughtExceptionCaptureCallback", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessControl", text: "process.chdir, umask, title, getuid, setuid and the other user and group ID functions", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessExecve", text: "process.execve", entered_from: .Program, narrowest_trim_feature: .Execve },
    FeatureRecord{ label: "ProcessKill", text: "process.kill", entered_from: .Program, narrowest_trim_feature: .ProcessKill },
    FeatureRecord{ label: "CliOptions", text: "support for --compile-exec-argv and BUN_OPTIONS", entered_from: .Startup, narrowest_trim_feature: null },
    FeatureRecord{ label: "HotReload", text: "--watch and --hot", entered_from: .Startup, narrowest_trim_feature: .Reload },
    FeatureRecord{ label: "CrashReport", text: "automatic crash reporting", entered_from: .Startup, narrowest_trim_feature: .Spawn },
    FeatureRecord{ label: "Bunfig", text: "support for bunfig.toml", entered_from: .Startup, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessStdout", text: "the stream objects behind process.stdout and process.stderr", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessOutputStreams", text: "process.stdout and process.stderr", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessStdin", text: "process.stdin", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessOpenStdin", text: "process.openStdin", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ConsoleConstructor", text: "console.Console", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessListeners", text: "process.on, once, addListener, prependListener and prependOnceListener", entered_from: .Program, narrowest_trim_feature: null },
    FeatureRecord{ label: "ProcessListenerRemoval", text: "process.off, removeListener and removeAllListeners", entered_from: .Program, narrowest_trim_feature: null },
];

pub const TRIM_FEATURE_RECORDS: [85]TrimFeatureRecord = [
    TrimFeatureRecord{ label: "cli", features: TRIM_F_0[0..] },
    TrimFeatureRecord{ label: "lint", features: TRIM_F_1[0..] },
    TrimFeatureRecord{ label: "fmt", features: TRIM_F_2[0..] },
    TrimFeatureRecord{ label: "check", features: TRIM_F_3[0..] },
    TrimFeatureRecord{ label: "install", features: TRIM_F_4[0..] },
    TrimFeatureRecord{ label: "aot", features: TRIM_F_5[0..] },
    TrimFeatureRecord{ label: "repl", features: TRIM_F_6[0..] },
    TrimFeatureRecord{ label: "create", features: TRIM_F_7[0..] },
    TrimFeatureRecord{ label: "upgrade", features: TRIM_F_8[0..] },
    TrimFeatureRecord{ label: "run", features: TRIM_F_9[0..] },
    TrimFeatureRecord{ label: "spawn", features: TRIM_F_10[0..] },
    TrimFeatureRecord{ label: "execve", features: TRIM_F_11[0..] },
    TrimFeatureRecord{ label: "reload", features: TRIM_F_12[0..] },
    TrimFeatureRecord{ label: "open-in-editor", features: TRIM_F_13[0..] },
    TrimFeatureRecord{ label: "process-kill", features: TRIM_F_14[0..] },
    TrimFeatureRecord{ label: "process-report", features: TRIM_F_15[0..] },
    TrimFeatureRecord{ label: "dialogs", features: TRIM_F_16[0..] },
    TrimFeatureRecord{ label: "ipc", features: TRIM_F_17[0..] },
    TrimFeatureRecord{ label: "native-code", features: TRIM_F_18[0..] },
    TrimFeatureRecord{ label: "jit", features: TRIM_F_19[0..] },
    TrimFeatureRecord{ label: "interpreter", features: TRIM_F_20[0..] },
    TrimFeatureRecord{ label: "bundler", features: TRIM_F_21[0..] },
    TrimFeatureRecord{ label: "macros", features: TRIM_F_22[0..] },
    TrimFeatureRecord{ label: "test", features: TRIM_F_23[0..] },
    TrimFeatureRecord{ label: "inspector", features: TRIM_F_24[0..] },
    TrimFeatureRecord{ label: "profiler", features: TRIM_F_25[0..] },
    TrimFeatureRecord{ label: "source-maps", features: TRIM_F_26[0..] },
    TrimFeatureRecord{ label: "image", features: TRIM_F_27[0..] },
    TrimFeatureRecord{ label: "archive", features: TRIM_F_28[0..] },
    TrimFeatureRecord{ label: "sqlite", features: TRIM_F_29[0..] },
    TrimFeatureRecord{ label: "sql", features: TRIM_F_30[0..] },
    TrimFeatureRecord{ label: "redis", features: TRIM_F_31[0..] },
    TrimFeatureRecord{ label: "s3", features: TRIM_F_32[0..] },
    TrimFeatureRecord{ label: "html-rewriter", features: TRIM_F_33[0..] },
    TrimFeatureRecord{ label: "ffi", features: TRIM_F_34[0..] },
    TrimFeatureRecord{ label: "native-addons", features: TRIM_F_35[0..] },
    TrimFeatureRecord{ label: "webassembly", features: TRIM_F_36[0..] },
    TrimFeatureRecord{ label: "shell", features: TRIM_F_37[0..] },
    TrimFeatureRecord{ label: "webview", features: TRIM_F_38[0..] },
    TrimFeatureRecord{ label: "fetch", features: TRIM_F_39[0..] },
    TrimFeatureRecord{ label: "serve", features: TRIM_F_40[0..] },
    TrimFeatureRecord{ label: "bun-info", features: TRIM_F_41[0..] },
    TrimFeatureRecord{ label: "sockets", features: TRIM_F_42[0..] },
    TrimFeatureRecord{ label: "dns", features: TRIM_F_43[0..] },
    TrimFeatureRecord{ label: "http2", features: TRIM_F_44[0..] },
    TrimFeatureRecord{ label: "http3", features: TRIM_F_45[0..] },
    TrimFeatureRecord{ label: "bundled-root-certs", features: TRIM_F_46[0..] },
    TrimFeatureRecord{ label: "websocket", features: TRIM_F_47[0..] },
    TrimFeatureRecord{ label: "udp", features: TRIM_F_48[0..] },
    TrimFeatureRecord{ label: "worker", features: TRIM_F_49[0..] },
    TrimFeatureRecord{ label: "node-vm", features: TRIM_F_50[0..] },
    TrimFeatureRecord{ label: "node-crypto", features: TRIM_F_51[0..] },
    TrimFeatureRecord{ label: "web-crypto", features: TRIM_F_52[0..] },
    TrimFeatureRecord{ label: "password", features: TRIM_F_53[0..] },
    TrimFeatureRecord{ label: "brotli", features: TRIM_F_54[0..] },
    TrimFeatureRecord{ label: "intl", features: TRIM_F_55[0..] },
    TrimFeatureRecord{ label: "intl-segmenter", features: TRIM_F_56[0..] },
    TrimFeatureRecord{ label: "temporal", features: TRIM_F_57[0..] },
    TrimFeatureRecord{ label: "bun-jsc", features: TRIM_F_58[0..] },
    TrimFeatureRecord{ label: "serialize", features: TRIM_F_59[0..] },
    TrimFeatureRecord{ label: "shadow-realm", features: TRIM_F_60[0..] },
    TrimFeatureRecord{ label: "module-graph", features: TRIM_F_61[0..] },
    TrimFeatureRecord{ label: "mmap", features: TRIM_F_62[0..] },
    TrimFeatureRecord{ label: "alloc-unsafe", features: TRIM_F_63[0..] },
    TrimFeatureRecord{ label: "plugin", features: TRIM_F_64[0..] },
    TrimFeatureRecord{ label: "fs-router", features: TRIM_F_65[0..] },
    TrimFeatureRecord{ label: "terminal", features: TRIM_F_66[0..] },
    TrimFeatureRecord{ label: "cron", features: TRIM_F_67[0..] },
    TrimFeatureRecord{ label: "secrets", features: TRIM_F_68[0..] },
    TrimFeatureRecord{ label: "markdown", features: TRIM_F_69[0..] },
    TrimFeatureRecord{ label: "yaml", features: TRIM_F_70[0..] },
    TrimFeatureRecord{ label: "toml", features: TRIM_F_71[0..] },
    TrimFeatureRecord{ label: "json5", features: TRIM_F_72[0..] },
    TrimFeatureRecord{ label: "jsonc", features: TRIM_F_73[0..] },
    TrimFeatureRecord{ label: "jsonl", features: TRIM_F_74[0..] },
    TrimFeatureRecord{ label: "xml", features: TRIM_F_75[0..] },
    TrimFeatureRecord{ label: "glob", features: TRIM_F_76[0..] },
    TrimFeatureRecord{ label: "semver", features: TRIM_F_77[0..] },
    TrimFeatureRecord{ label: "diff", features: TRIM_F_78[0..] },
    TrimFeatureRecord{ label: "color", features: TRIM_F_79[0..] },
    TrimFeatureRecord{ label: "cookie", features: TRIM_F_80[0..] },
    TrimFeatureRecord{ label: "csrf", features: TRIM_F_81[0..] },
    TrimFeatureRecord{ label: "hash", features: TRIM_F_82[0..] },
    TrimFeatureRecord{ label: "crypto-hasher", features: TRIM_F_83[0..] },
    TrimFeatureRecord{ label: "url-pattern", features: TRIM_F_84[0..] },
];

pub fn validateFeatureTables(): bool {
    if (RUST_SOURCE_VERSION != 3) return false;
    if (ALL_FEATURES.len == 0 || ALL_TRIM_FEATURES.len == 0) return false;
    if (FEATURE_RECORDS.len != ALL_FEATURES.len) return false;
    if (TRIM_FEATURE_RECORDS.len != ALL_TRIM_FEATURES.len) return false;
    return true;
}
