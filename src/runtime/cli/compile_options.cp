// Source: bun-v1.5.0 src/runtime/cli/compile_options.rs | Eco: decouple

//! CLI & `Bun.build({ compile })` option resolution, validation, spelling, suggestions,
//! and conflict diagnostics for `bun compile` / `--aot` / `--trim`.

pub type ByteVecHandle = *!?;
pub type SliceListHandle = *!?;
pub type DevWordListHandle = *!?;
pub type AotOptionsHandle = *!?;
pub type TrimRequestHandle = *!?;
pub type TrimErrorHandle = *!?;
pub type ClapArgsHandle = *!?;
pub type ContextHandle = *!?;
pub type UnknownFlagsHandle = *!?;
pub type ExecArgvReportHandle = *!?;
pub const MAX_SUGGESTION_DISTANCE: usize = 3;
pub const U32_MAX: u32 = 4294967295;
pub const CODE_GENERATION_FLAG: string = "--disallow-code-generation-from-strings";
pub const PROGRAM_FILE_FLAG: string = "--aot-program-file";
pub const EARLIER_BOUNDS_CHECKS: string = "ignore-told-ranges";
pub const ORDER_FILE_HEAD: string = "aot-order v1";
pub const EXPLAIN_ALLOWED: string =
    "one of text, json, guards, guards-json, trim, allocations, forms, statistics";
pub const LOCALES_ALLOWED: string = "a list of locale tags, like en,de-AT";
pub const HARDENING_ALLOWED: string = "a list of these names: proof-checks, bounds-checks";

/// ExplainSet bitflags matching `bun_options_types::aot_options::ExplainSet`.
pub const EXPLAIN_TEXT: u32 = 1 << 0;
pub const EXPLAIN_JSON: u32 = 1 << 1;
pub const EXPLAIN_CHECKS: u32 = 1 << 2;
pub const EXPLAIN_CHECKS_JSON: u32 = 1 << 3;
pub const EXPLAIN_RUNTIME_USE: u32 = 1 << 4;
pub const EXPLAIN_ALLOCATIONS: u32 = 1 << 5;
pub const EXPLAIN_FORMS: u32 = 1 << 6;
pub const EXPLAIN_STATISTICS: u32 = 1 << 7;

/// The members of `compile` in `Bun.build` that came with `aot`.
pub const COMPILE_AOT_KEYS: [11]string = ["aot", "aotAllowCodeFromDisk", "aotHarden", "aotOrder", "aotRecordOrder", "explain", "functionSource", "inspector", "obfuscate", "runtime", "trim"];

/// Read, and offered in no message: the names of canary builds, and the options of Bun's own tests.
pub const UNLISTED_AOT_KEYS: [5]string = ["allowCodeFromDisk", "aotCheck", "aotExplain", "aotOut", "aotTesting"];
pub const OTHER_COMPILE_KEYS: [13]string = [
    "assets",
    "autoloadBunfig",
    "autoloadDotenv",
    "autoloadPackageJson",
    "autoloadTsconfig",
    "bytecodeOrder",
    "disallowCodeGenerationFromStrings",
    "execArgv",
    "executablePath",
    "jitPolicy",
    "outfile",
    "target",
    "windows",
];

pub const HARDENING_PROOF_WORDS: [6]string = ["testing=CheckProofsAtRunTime", "testing=DisableFrameCells", "testing=CheckHoistedCallsAtRunTime", "testing=CheckResultFreshnessAtRunTime", "check=ClaimsOfFlow", "check=VerifyEachStage"];
pub const HARDENING_BOUNDS_WORDS: [1]string = ["testing=CheckBoundsAtRunTime"];
pub const TEST_RUN_WORDS: [3]string = ["TestRunSaysItsForm", "TestRunShowsStandIn:1", "TestRunLayers:0"];
pub const RUN_AOT_FLAGS: [2]string = ["--aot", "--aot-allow-code-from-disk"];
pub const AUTO_AOT_FLAGS: [3]string = ["--aot", "--aot-allow-code-from-disk", "--aot-program-file"];
pub const BUILD_AOT_FLAGS: [6]string = ["--aot", "--aot-allow-code-from-disk", "--aot-harden", "--aot-huge-heap", "--aot-order", "--aot-record-order"];

pub enum Form: u8 { Flag = 0, One = 1, Many = 2, Lists = 3, }

pub struct DeveloperFlagSpec {
    key: string = "",
    flag_name: string = "",
    form: Form = Form.Flag,
}

pub const DEVELOPER_FLAGS: [13]DeveloperFlagSpec = [
    DeveloperFlagSpec{ key: "check", flag_name: "--aot-check", form: Form.Many },
    DeveloperFlagSpec{ key: "harden", flag_name: "--aot-harden", form: Form.Many },
    DeveloperFlagSpec{ key: "testing", flag_name: "--aot-testing", form: Form.Many },
    DeveloperFlagSpec{ key: "references", flag_name: "--aot-references", form: Form.One },
    DeveloperFlagSpec{ key: "cpu", flag_name: "--aot-cpu", form: Form.One },
    DeveloperFlagSpec{ key: "threads", flag_name: "--aot-threads", form: Form.One },
    DeveloperFlagSpec{ key: "erase-types", flag_name: "--aot-erase-types", form: Form.Flag },
    DeveloperFlagSpec{ key: "refuse-code-from-disk", flag_name: "--aot-refuse-code-from-disk", form: Form.Flag },
    DeveloperFlagSpec{ key: "out", flag_name: "--aot-out", form: Form.One },
    DeveloperFlagSpec{ key: "order", flag_name: "--aot-order", form: Form.Lists },
    DeveloperFlagSpec{ key: "record-order", flag_name: "--aot-record-order", form: Form.Flag },
    DeveloperFlagSpec{ key: "symbols", flag_name: "--aot-symbols", form: Form.Flag },
    DeveloperFlagSpec{ key: "no-builtin-modules", flag_name: "--no-builtin-modules", form: Form.Flag },
];

pub enum RequestOrigin: u8 {
    CompileCommand = 0,
    BuildFlag = 1,
    BuildApi = 2,
    fn subject(): string {
        if (_ == RequestOrigin.CompileCommand) return "bun compile";
        if (_ == RequestOrigin.BuildFlag) return "--aot";
        return "compile.aot";
    }
}

pub enum CommandTag: u8 {
    AutoCommand = 0,
    RunCommand = 1,
    TestCommand = 2,
    BuildCommand = 3,
    CompileCommand = 4,
    RunAsNodeCommand = 5,
    Other = 6,
}

pub enum CompiledOutput: u8 { WithRuntime = 0, ProgramFile = 1, }

pub enum HeapSize: u8 { Standard = 0, Huge = 1, }

pub enum RequestedNodeEnv: u8 { ProductionByDefault = 0, Development = 1, Production = 2, }

pub enum HotReload: u8 { None = 0, Watch = 1, Hot = 2, }

pub enum StoredStringsForm: u8 { ZeroTerminated = 0, JsonLines = 1, }

pub enum AotRequest: u8 {
    Off = 0,
    On = 1,
    /// Both `--aot` and `--no-aot`.
    Contradicted = 2,
}

pub enum OptionNameKind: u8 {
    Compile = 0,
    Aot = 1,
    Explain = 2,
    HugeHeap = 3,
    InPlace = 4,
    FunctionSource = 5,
    NoRuntime = 6,
    ExecutablePath = 7,
    Windows = 8,
    Obfuscate = 9,
    ExternalSourceMap = 10,
    Inspector = 11,
    CodeFromDisk = 12,
    ExecArgv = 13,
    Trim = 14,
    TrimWithout = 15,
    TrimTemplate = 16,
    TrimLocales = 17,
    CodeGenerationFromStrings = 18,
    Threads = 19,
    References = 20,
    Developer = 21,
}

pub struct OptionName {
    kind: OptionNameKind = OptionNameKind.Compile,
    developer_key: string = "",
    static fn simple(kind: OptionNameKind): OptionName { return OptionName{ kind: kind, developer_key: "" }; }
    static fn developer(key: string): OptionName { return OptionName{ kind: OptionNameKind.Developer, developer_key: key }; }
    fn eq(other: OptionName): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == OptionNameKind.Developer) { return eqlBytes(_.developer_key, other.developer_key); }
        return true;
    }
}

pub enum OptionErrorKind: u8 {
    None = 0,
    Requires = 1,
    NeedsRuntime = 2,
    EmbeddedOptionLoadsCode = 3,
    BothAotAndNoAot = 4,
    Watch = 5,
    Declarations = 6,
    App = 7,
    Bytecode = 8,
    CrossCompile = 9,
    HardenedBunRunsOnlyCompiledCode = 10,
    InvalidValue = 11,
    DeveloperWord = 12,
    Trim = 13,
    UnknownCompileKey = 14,
    KeyBelongsInCompile = 15,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) { return unsafe { p[0.._.len] }; }
        return "";
    }
}

@c pub struct UnknownLongFlag {
    name: RawSlice = RawSlice{},
    is_from_bun_options: bool = false,
}

@c pub struct RejectedOptionWordRaw {
    rejected: bool = false,
    word: ByteVecHandle = null,
    sentence: ByteVecHandle = null,
}

pub @c {
    // ByteVec & SliceList & DevWordList
    fn Bun__ByteVec__create(): ByteVecHandle;
    fn Bun__ByteVec__destroy(vec: ByteVecHandle);
    fn Bun__ByteVec__len(vec: ByteVecHandle): usize;
    fn Bun__ByteVec__ptr(vec: ByteVecHandle): ([*]const u8!)?;
    fn Bun__ByteVec__appendSlice(vec: ByteVecHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__ByteVec__appendByte(vec: ByteVecHandle, b: u8);
    fn Bun__SliceList__create(): SliceListHandle;
    fn Bun__SliceList__destroy(list: SliceListHandle);
    fn Bun__SliceList__len(list: SliceListHandle): usize;
    fn Bun__SliceList__get(list: SliceListHandle, idx: usize, out: *RawSlice!);
    fn Bun__SliceList__push(list: SliceListHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__DevWordList__create(): DevWordListHandle;
    fn Bun__DevWordList__destroy(list: DevWordListHandle);
    fn Bun__DevWordList__len(list: DevWordListHandle): usize;
    fn Bun__DevWordList__get(list: DevWordListHandle, idx: usize, out_key: *RawSlice!, out_has_val: *bool!, out_val: *RawSlice!);
    fn Bun__DevWordList__push(list: DevWordListHandle, key_ptr: ([*]const u8!)?, key_len: usize, has_val: bool, val_ptr: ([*]const u8!)?, val_len: usize);
    // Build / Global / Logging
    fn Bun__CompileOpts__isHardenedBuild(): bool;
    fn Bun__CompileOpts__printErrorAndNotes(ptr: ([*]const u8!)?, len: usize);
    fn Bun__CompileOpts__exitProcess(code: i32): noreturn;
    fn Bun__CompileOpts__warnOrderFile(path_ptr: ([*]const u8!)?, path_len: usize);
    fn Bun__CompileOpts__noteMessage(ptr: ([*]const u8!)?, len: usize);
    fn Bun__CompileOpts__noteBytecodeFlag(flag_ptr: ([*]const u8!)?, flag_len: usize);
    fn Bun__CompileOpts__writeCrossCompileMessage(origin: u8, out_vec: ByteVecHandle);
    fn Bun__CompileOpts__printStoredStringsAndExit(flag_ptr: ([*]const u8!)?, flag_len: usize, exe_ptr: ([*]const u8!)?, exe_len: usize, form: u8): noreturn;
    fn Bun__CompileOpts__writesNoAotLoad(): bool;
    fn Bun__CompileOpts__writesNoAotStore(val: bool);
    // CodeGenerationFromStrings & startup_options::read_exec_argv
    fn Bun__CodeGenFromStrings__isValidFlagValue(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__ExecArgv__read(ptr: ([*]const u8!)?, len: usize): ExecArgvReportHandle;
    fn Bun__ExecArgv__destroy(report: ExecArgvReportHandle);
    fn Bun__ExecArgv__admitsInspector(report: ExecArgvReportHandle): bool;
    fn Bun__ExecArgv__firstThatLoadsCode(report: ExecArgvReportHandle, out_label: *RawSlice!): bool;
    fn Bun__ExecArgv__codeGenerationFromStrings(report: ExecArgvReportHandle): u8;
    fn Bun__ExecArgv__features(report: ExecArgvReportHandle): u64;
    fn Bun__ExecArgv__warnsOfRejections(report: ExecArgvReportHandle): bool;
    // File reading for --aot-order
    fn Bun__File__readFromCwd(path_ptr: ([*]const u8!)?, path_len: usize, out_err: ByteVecHandle): ByteVecHandle;
    // Trim resolution & error formatting
    fn Bun__Trim__resolve(removes_unused: bool, allow: SliceListHandle, remove: SliceListHandle, remove_internal: SliceListHandle, has_locales: bool, locales: SliceListHandle, logs: bool, is_template: bool, out_req: *TrimRequestHandle!, out_err: *TrimErrorHandle!): bool;
    fn Bun__TrimRequest__createDefault(): TrimRequestHandle;
    fn Bun__TrimRequest__destroy(req: TrimRequestHandle);
    fn Bun__TrimRequest__removesUnused(req: TrimRequestHandle): bool;
    fn Bun__TrimError__writeMessage(err_h: TrimErrorHandle, out_vec: ByteVecHandle);
    fn Bun__TrimError__destroy(err_h: TrimErrorHandle);
    // AotOptions & Engine option word checking
    fn Bun__AotOptions__createDefault(): AotOptionsHandle;
    fn Bun__AotOptions__destroy(opts: AotOptionsHandle);
    fn Bun__AotOptions__setBaseFields(opts: AotOptionsHandle, output: u8, heap: u8, embeds_function_source: bool, explain: u32, trim_req: TrimRequestHandle, obfuscates: bool, keeps_names: bool, code_gen: u8, admits_inspector: bool, embedded_features: u64, warns_of_rejections: bool, loads_code_from_disk: bool, runs_in_place: bool, looks_for_type_errors: bool);
    fn Bun__AotOptions__runsInPlace(opts: AotOptionsHandle): bool;
    fn Bun__AotOptions__trimRemovesUnused(opts: AotOptionsHandle): bool;
    fn Bun__AotOptions__obfuscates(opts: AotOptionsHandle): bool;
    fn Bun__AotOptions__loadsCodeFromDisk(opts: AotOptionsHandle): bool;
    fn Bun__AotOptions__setHeap(opts: AotOptionsHandle, heap: u8);
    fn Bun__AotOptions__setThreadCount(opts: AotOptionsHandle, count: u32);
    fn Bun__AotOptions__setErasesTypes(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setLoadsCodeFromDisk(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setEmitsSymbols(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setOmitsBuiltinModules(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setIrOutputPath(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__appendOrderBytes(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__setRecordsOrder(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setWritesNoExecutable(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setTakesFirstTexts(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setDiscardsFirstVisits(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setLowersSmallFilesInParts(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setCheckOrder(opts: AotOptionsHandle, val: u32);
    fn Bun__AotOptions__setTypeErrorsWarn(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__setIsolatesCodeFromDisk(opts: AotOptionsHandle, val: bool);
    fn Bun__AotOptions__addHardeningNameIfNew(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__hasOptionWord(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__AotOptions__addOptionWordIfNew(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__addHardeningWord(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__removeHardeningWord(opts: AotOptionsHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__AotOptions__checkEngineWord(opts: AotOptionsHandle, word_ptr: ([*]const u8!)?, word_len: usize, out_rejected: *RejectedOptionWordRaw!);
    fn Bun__AotOptions__setRuntimeFields(opts: AotOptionsHandle, embeds_function_source: bool, erases_types: bool, takes_first_texts: bool, has_ir_out: bool, ir_out_ptr: ([*]const u8!)?, ir_out_len: usize, entry_points_run_again: bool, ts_drops_absent_exports: bool, runs_in_several_realms: bool, heap: u8, warns_of_rejections: bool, checks_only: bool, runs_tests: bool, counts_executions: bool, loads_code_from_disk: bool, only_tests_load_code_from_disk: bool);
    // Clap & Context & run_compiled & Env
    fn Bun__Clap__flag(args: ClapArgsHandle, name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Clap__option(args: ClapArgsHandle, name_ptr: ([*]const u8!)?, name_len: usize, out: *RawSlice!): bool;
    fn Bun__Clap__optionsCount(args: ClapArgsHandle, name_ptr: ([*]const u8!)?, name_len: usize): usize;
    fn Bun__Clap__optionAt(args: ClapArgsHandle, name_ptr: ([*]const u8!)?, name_len: usize, idx: usize, out: *RawSlice!);
    fn Bun__Clap__paramMatchesBuildOnly(name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Clap__paramMatchesAuto(name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Clap__isFlagBeforeCommand(name_ptr: ([*]const u8!)?, name_len: usize): bool;
    fn Bun__Clap__suggestCompileHelpFlag(cmd: u8, name_ptr: ([*]const u8!)?, name_len: usize, out: *RawSlice!): bool;
    fn Bun__Ctx__compileFlag(ctx: ContextHandle): bool;
    fn Bun__Ctx__compileExecArgv(ctx: ContextHandle, out: *RawSlice!);
    fn Bun__Ctx__setCompileExecArgv(ctx: ContextHandle, ptr: ([*]const u8!)?, len: usize);
    fn Bun__Ctx__hasExecutablePath(ctx: ContextHandle): bool;
    fn Bun__Ctx__hasWindowsOptions(ctx: ContextHandle): bool;
    fn Bun__Ctx__isCrossCompile(ctx: ContextHandle): bool;
    fn Bun__Ctx__setAutoloadBunfig(ctx: ContextHandle, val: bool);
    fn Bun__Ctx__setAutoloadDotenv(ctx: ContextHandle, val: bool);
    fn Bun__Ctx__setNodeEnv(ctx: ContextHandle, env: u8);
    fn Bun__Ctx__setAotAndTrim(ctx: ContextHandle, aot: AotOptionsHandle, trim: TrimRequestHandle);
    fn Bun__Ctx__setAotOnly(ctx: ContextHandle, aot: AotOptionsHandle);
    fn Bun__Ctx__hotReload(ctx: ContextHandle): u8;
    fn Bun__Ctx__watchFlag(ctx: ContextHandle): bool;
    fn Bun__Ctx__hasDebugger(ctx: ContextHandle): bool;
    fn Bun__Ctx__hasEvalOrInteractive(ctx: ContextHandle): bool;
    fn Bun__Ctx__dts(ctx: ContextHandle): bool;
    fn Bun__Ctx__bake(ctx: ContextHandle): bool;
    fn Bun__Ctx__bytecode(ctx: ContextHandle): bool;
    fn Bun__Ctx__sourceMapMode(ctx: ContextHandle): u8;
    fn Bun__Ctx__bytecodeDepth(ctx: ContextHandle): u32;
    fn Bun__Ctx__hasBytecodeOrder(ctx: ContextHandle): bool;
    fn Bun__Ctx__optimizeBytecode(ctx: ContextHandle): bool;
    fn Bun__Ctx__outputFormat(ctx: ContextHandle): u8;
    fn Bun__Ctx__testRepeatCount(ctx: ContextHandle): u32;
    fn Bun__Ctx__testIsolate(ctx: ContextHandle): bool;
    fn Bun__Ctx__testCoverageEnabled(ctx: ContextHandle): bool;
    fn Bun__Env__debugTestAotWords(out: *RawSlice!): bool;
    fn Bun__Env__disableIsolationSourceCache(): bool;
    fn Bun__Env__bunInspectNotEmpty(): bool;
    fn Bun__RunCompiled__noteEnvFiles(args: ClapArgsHandle);
    fn Bun__RunCompiled__printBuildIdAndExit(): noreturn;
    fn Bun__RunCompiled__setCrashReport(ptr: ([*]const u8!)?, len: usize);
    fn Bun__RunCompiled__useGraphDescriptor(ptr: ([*]const u8!)?, len: usize);
    fn Bun__RunCompiled__useCheckResult(ptr: ([*]const u8!)?, len: usize);
}

/// RAII wrapper for `ByteVecHandle`.
pub struct OwnedByteVec {
    handle: ByteVecHandle = null,
    static fn empty(): OwnedByteVec { return OwnedByteVec{ handle: null }; }
    static fn create(): OwnedByteVec { return OwnedByteVec{ handle: unsafe { Bun__ByteVec__create() } }; }
    static fn fromRaw(h: ByteVecHandle): OwnedByteVec { return OwnedByteVec{ handle: h }; }
    static fn fromSlice(s: []const u8): OwnedByteVec {
        let v = OwnedByteVec.create();
        v.appendSlice(s);
        return v;
    }
    fn isNull(): bool { return _.handle == null; }
    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__ByteVec__len(_.handle) };
    }
    fn asSlice(): []const u8 {
        if (_.handle == null) return "";
        const n = unsafe { Bun__ByteVec__len(_.handle) };
        if (n == 0) return "";
        const p_opt = unsafe { Bun__ByteVec__ptr(_.handle) };
        if (p := p_opt) { return unsafe { p[0..n] }; }
        return "";
    }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        if (_.handle == null) { _.handle = unsafe { Bun__ByteVec__create() }; }
        unsafe { Bun__ByteVec__appendSlice(_.handle, s.ptr, s.len); }
    }
    fn appendByte(*_, b: u8) {
        if (_.handle == null) { _.handle = unsafe { Bun__ByteVec__create() }; }
        unsafe { Bun__ByteVec__appendByte(_.handle, b); }
    }
    fn clear(*_) {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__ByteVec__destroy(h); }
        }
    }
    ~init() { _.clear(); }
}

/// RAII wrapper for `SliceListHandle`.
pub struct OwnedSliceList {
    handle: SliceListHandle = null,
    static fn empty(): OwnedSliceList { return OwnedSliceList{ handle: null }; }
    static fn create(): OwnedSliceList { return OwnedSliceList{ handle: unsafe { Bun__SliceList__create() } }; }
    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__SliceList__len(_.handle) };
    }
    fn isEmpty(): bool { return _.len() == 0; }
    fn get(idx: usize): []const u8 {
        if (_.handle == null) return "";
        let raw = RawSlice{};
        unsafe { Bun__SliceList__get(_.handle, idx, &raw); }
        return raw.asSlice();
    }
    fn push(*_, s: []const u8) {
        if (_.handle == null) { _.handle = unsafe { Bun__SliceList__create() }; }
        unsafe { Bun__SliceList__push(_.handle, s.ptr, s.len); }
    }
    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__SliceList__destroy(h); }
        }
    }
}

/// RAII wrapper for `DevWordListHandle`.
pub struct OwnedDevWordList {
    handle: DevWordListHandle = null,
    static fn create(): OwnedDevWordList { return OwnedDevWordList{ handle: unsafe { Bun__DevWordList__create() } }; }
    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__DevWordList__len(_.handle) };
    }
    fn isEmpty(): bool { return _.len() == 0; }
    fn push(*_, key: string, has_val: bool, val: []const u8) {
        if (_.handle == null) { _.handle = unsafe { Bun__DevWordList__create() }; }
        unsafe { Bun__DevWordList__push(_.handle, key.ptr, key.len, has_val, val.ptr, val.len); }
    }
    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__DevWordList__destroy(h); }
        }
    }
}

/// RAII wrapper for `ExecArgvReportHandle`.
pub struct ExecArgvGuard {
    handle: ExecArgvReportHandle = null,
    static fn read(exec_argv: []const u8): ExecArgvGuard {
        return ExecArgvGuard{
            handle: unsafe { Bun__ExecArgv__read(exec_argv.ptr, exec_argv.len) },
        };
    }
    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__ExecArgv__destroy(h); }
        }
    }
}

pub struct TrimFlags {
    removes_unused: bool = false,
    allow: OwnedSliceList = OwnedSliceList{},
    remove: OwnedSliceList = OwnedSliceList{},
    remove_internal: OwnedSliceList = OwnedSliceList{},
    has_locales: bool = false,
    locales: OwnedSliceList = OwnedSliceList{},
    logs: bool = false,
    is_template: bool = false,
    fn asksToRemoveUnused(): bool {
        return _.removes_unused
            || !_.allow.isEmpty()
            || !_.remove.isEmpty()
            || _.has_locales
            || _.logs;
    }
}

pub struct CompileFlags {
    is_executable: bool = false,
    aot: AotRequest = AotRequest.Off,
    explain: OwnedSliceList = OwnedSliceList{},
    has_huge_heap: bool = false,
    is_in_place: bool = false,
    omits_function_source: bool = false,
    output: CompiledOutput = CompiledOutput.WithRuntime,
    has_executable_path: bool = false,
    has_windows_options: bool = false,
    obfuscates: bool = false,
    has_external_source_map: bool = false,
    admits_inspector: bool = false,
    allows_code_from_disk: bool = false,
    checks_types: bool = false,
    trim: TrimFlags = TrimFlags{},
    developer_words: OwnedDevWordList = OwnedDevWordList{},
    is_cross_compile: bool = false,
    exec_argv: []const u8 = "",
}

pub struct CompileSettings {
    aot: AotOptionsHandle = null,
    trim: TrimRequestHandle = null,
    /// A program that is compiled in place starts as it does under `bun run`.
    fn readsDotenvByDefault(): bool {
        if (_.aot == null) return true;
        return unsafe { Bun__AotOptions__runsInPlace(_.aot) };
    }
    fn readsBunfigByDefault(): bool {
        if (!_.readsDotenvByDefault()) return false;
        if (_.aot != null) { return !unsafe { Bun__AotOptions__trimRemovesUnused(_.aot) }; }
        if (_.trim != null) { return !unsafe { Bun__TrimRequest__removesUnused(_.trim) }; }
        return true;
    }
    fn releaseAot(*_): AotOptionsHandle {
        const h = _.aot;
        _.aot = null;
        return h;
    }
    fn releaseTrim(*_): TrimRequestHandle {
        const h = _.trim;
        _.trim = null;
        return h;
    }
    ~init() {
        if (a := _.aot) {
            _.aot = null;
            unsafe { Bun__AotOptions__destroy(a); }
        }
        if (t := _.trim) {
            _.trim = null;
            unsafe { Bun__TrimRequest__destroy(t); }
        }
    }
}

pub struct OptionError {
    kind: OptionErrorKind = OptionErrorKind.None,
    option: OptionName = OptionName{},
    needed: OptionName = OptionName{},
    value_slice: []const u8 = "",
    dev_key: string = "",
    owned_option: OwnedByteVec = OwnedByteVec{},
    owned_word: OwnedByteVec = OwnedByteVec{},
    owned_sentence: OwnedByteVec = OwnedByteVec{},
    trim_error: TrimErrorHandle = null,
    has_suggestion: bool = false,
    suggestion: string = "",
    static fn none(): OptionError { return OptionError{ kind: OptionErrorKind.None }; }
    static fn requires(opt: OptionName, needed: OptionName): OptionError { return OptionError{ kind: OptionErrorKind.Requires, option: opt, needed: needed }; }
    static fn needsRuntime(opt: OptionName): OptionError { return OptionError{ kind: OptionErrorKind.NeedsRuntime, option: opt }; }
    static fn embeddedLoadsCode(label: []const u8, excluded_by: OptionName): OptionError {
        return OptionError{ kind: OptionErrorKind.EmbeddedOptionLoadsCode, option: excluded_by, owned_option: OwnedByteVec.fromSlice(label) };
    }
    static fn invalidValue(opt: OptionName, val: []const u8): OptionError { return OptionError{ kind: OptionErrorKind.InvalidValue, option: opt, value_slice: val }; }
    static fn developerWord(key: string, move word: OwnedByteVec, move sentence: OwnedByteVec): OptionError {
        return OptionError{ kind: OptionErrorKind.DeveloperWord, dev_key: key, owned_word: move word, owned_sentence: move sentence };
    }
    fn isErr(): bool { return _.kind != OptionErrorKind.None; }
    fn writeMessage(origin: RequestOrigin, out: *OwnedByteVec) {
        if (_.kind == OptionErrorKind.Requires) {
            writeSpelling(_.option, origin, out);
            out.appendSlice(" requires ");
            writeSpelling(_.needed, origin, out);
            if (origin == RequestOrigin.BuildApi && _.needed.kind == OptionNameKind.Aot) { out.appendSlice(": true"); }
            return;
        }
        if (_.kind == OptionErrorKind.NeedsRuntime) {
            out.appendSlice("Cannot use ");
            writeSpelling(_.option, origin, out);
            out.appendSlice(" with ");
            writeSpelling(OptionName.simple(OptionNameKind.NoRuntime), origin, out);
            out.appendSlice(", which writes no executable");
            return;
        }
        if (_.kind == OptionErrorKind.EmbeddedOptionLoadsCode) {
            writeSpelling(_.option, origin, out);
            out.appendSlice(" does not support ");
            out.appendSlice(_.owned_option.asSlice());
            out.appendSlice(" in ");
            writeSpelling(OptionName.simple(OptionNameKind.ExecArgv), origin, out);
            out.appendSlice(" because the executable only runs code that was compiled into it");
            return;
        }
        if (_.kind == OptionErrorKind.BothAotAndNoAot) { out.appendSlice("Cannot use both --aot and --no-aot"); return; }
        if (_.kind == OptionErrorKind.Watch) {
            const without_compiling = if (origin == RequestOrigin.CompileCommand) "with --no-aot" else "without --aot";
            out.appendSlice(origin.subject());
            out.appendSlice(" does not support --watch: the executable is compiled once. Watch ");
            out.appendSlice(without_compiling);
            out.appendSlice(", or run the command again after a change");
            return;
        }
        if (_.kind == OptionErrorKind.Declarations) { out.appendSlice("--dts requires --outdir, and cannot be used with --compile"); return; }
        if (_.kind == OptionErrorKind.App) {
            out.appendSlice(origin.subject());
            out.appendSlice(" does not support --app");
            return;
        }
        if (_.kind == OptionErrorKind.Bytecode) {
            if (origin == RequestOrigin.CompileCommand) { out.appendSlice("Cannot use --bytecode with bun compile, which compiles to machine code. Remove --bytecode, or add --no-aot");
            } else if (origin == RequestOrigin.BuildFlag) { out.appendSlice("Cannot use both --aot and --bytecode. Choose --aot for machine code or --bytecode for bytecode");
            } else { out.appendSlice("compile.aot cannot be used with bytecode. Choose compile.aot for machine code or bytecode for bytecode"); }
            return;
        }
        if (_.kind == OptionErrorKind.CrossCompile) {
            unsafe { Bun__CompileOpts__writeCrossCompileMessage(origin as u8, out.handle); }
            return;
        }
        if (_.kind == OptionErrorKind.HardenedBunRunsOnlyCompiledCode) {
            writeSpelling(_.option, origin, out);
            out.appendSlice(" is not available in this build of Bun. Its executables only run code that was compiled into them");
            return;
        }
        if (_.kind == OptionErrorKind.InvalidValue) {
            out.appendSlice("Invalid value for ");
            writeSpelling(_.option, origin, out);
            out.appendSlice(": \"");
            out.appendSlice(_.value_slice);
            out.appendSlice("\". Must be ");
            out.appendSlice(allowedValues(_.option));
            return;
        }
        if (_.kind == OptionErrorKind.DeveloperWord) {
            if (origin == RequestOrigin.BuildApi) { writeSpelling(OptionName.developer(_.dev_key), origin, out);
            } else { out.appendSlice("--aot-"); out.appendSlice(_.owned_word.asSlice()); }
            out.appendSlice(": ");
            out.appendSlice(_.owned_sentence.asSlice());
            return;
        }
        if (_.kind == OptionErrorKind.Trim) {
            if (_.trim_error != null) { unsafe { Bun__TrimError__writeMessage(_.trim_error, out.handle); } }
            return;
        }
        if (_.kind == OptionErrorKind.UnknownCompileKey) { writeUnknownCompileKey(_.value_slice, _.has_suggestion, _.suggestion, out); return; }
        if (_.kind == OptionErrorKind.KeyBelongsInCompile) {
            out.appendByte('"');
            out.appendSlice(_.value_slice);
            out.appendSlice("\" goes inside compile. Write compile: { ");
            out.appendSlice(_.value_slice);
            out.appendSlice(": ... }");
        }
    }
    ~init() {
        if (t := _.trim_error) {
            _.trim_error = null;
            unsafe { Bun__TrimError__destroy(t); }
        }
    }
}

pub struct ResolveOutcome {
    settings: CompileSettings = CompileSettings{},
    err_val: OptionError = OptionError{} }

fn eqlBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) { if (a[i] != b[i]) return false; }
    return true;
}

fn hasPrefixBytes(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlBytes(haystack[0..prefix.len], prefix);
}

fn parseU32Decimal(s: []const u8): u32? {
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch < '0' || ch > '9') return null;
        acc = acc * 10 + ((ch - '0') as u64);
        if (acc > (U32_MAX as u64)) return null;
    }
    return acc as u32;
}

fn isAsciiWhitespace(b: u8): bool { return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == 0x0C; }

fn trimAsciiBytes(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiWhitespace(s[start])) : (start += 1) {}
    while (end > start && isAsciiWhitespace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

fn allowedValues(opt: OptionName): string {
    if (opt.kind == OptionNameKind.Explain) return EXPLAIN_ALLOWED;
    if (opt.kind == OptionNameKind.TrimLocales) return LOCALES_ALLOWED;
    if (opt.kind == OptionNameKind.Developer && eqlBytes(opt.developer_key, "harden")) { return HARDENING_ALLOWED; }
    if (opt.kind == OptionNameKind.References) return "one of narrow, wide";
    if (opt.kind == OptionNameKind.Threads) return "a whole number above zero";
    if (opt.kind == OptionNameKind.CodeGenerationFromStrings) return "\"strict\", or no value";
    return "";
}

fn developerFlagName(key: string): string {
    let i: usize = 0;
    while (i < DEVELOPER_FLAGS.len) : (i += 1) { if (eqlBytes(DEVELOPER_FLAGS[i].key, key)) { return DEVELOPER_FLAGS[i].flag_name; } }
    return key;
}

pub fn writeSpelling(opt: OptionName, origin: RequestOrigin, out: *OwnedByteVec) {
    const is_api = origin == RequestOrigin.BuildApi;
    let spelling: string = "";
    if (opt.kind == OptionNameKind.Compile) { spelling = if (is_api) "compile" else "--compile";
    } else if (opt.kind == OptionNameKind.Aot) { spelling = if (is_api) "compile.aot" else "--aot";
    } else if (opt.kind == OptionNameKind.Explain) { spelling = if (is_api) "compile.explain" else "--explain";
    } else if (opt.kind == OptionNameKind.Trim) { spelling = if (is_api) "compile.trim" else "--trim";
    } else if (opt.kind == OptionNameKind.TrimLocales) { spelling = if (is_api) "compile.trim.locales" else "--trim-locales";
    } else if (opt.kind == OptionNameKind.Obfuscate) { spelling = if (is_api) "compile.obfuscate" else "--obfuscate";
    } else if (opt.kind == OptionNameKind.ExternalSourceMap) { spelling = if (is_api) "sourcemap: \"external\"" else "--sourcemap=external";
    } else if (opt.kind == OptionNameKind.FunctionSource) { spelling = if (is_api) "compile.functionSource: false" else "--no-compile-function-source";
    } else if (opt.kind == OptionNameKind.NoRuntime) { spelling = if (is_api) "compile.runtime: false" else "--no-compile-runtime";
    } else if (opt.kind == OptionNameKind.ExecutablePath) { spelling = if (is_api) "compile.executablePath" else "--compile-executable-path";
    } else if (opt.kind == OptionNameKind.Windows) { spelling = if (is_api) "compile.windows" else "--windows-*";
    } else if (opt.kind == OptionNameKind.Inspector) { spelling = if (is_api) "compile.inspector" else "--compile-inspector";
    } else if (opt.kind == OptionNameKind.CodeFromDisk) { spelling = if (is_api) "compile.aotAllowCodeFromDisk" else "--aot-allow-code-from-disk";
    } else if (opt.kind == OptionNameKind.ExecArgv) { spelling = if (is_api) "compile.execArgv" else "--compile-exec-argv";
    } else if (opt.kind == OptionNameKind.CodeGenerationFromStrings) { spelling = if (is_api) "disallowCodeGenerationFromStrings" else "--disallow-code-generation-from-strings";
    } else if (opt.kind == OptionNameKind.HugeHeap) { spelling = "--aot-huge-heap";
    } else if (opt.kind == OptionNameKind.InPlace) { spelling = "--compile-in-place";
    } else if (opt.kind == OptionNameKind.TrimWithout) { spelling = "--trim-without";
    } else if (opt.kind == OptionNameKind.TrimTemplate) { spelling = "--trim-template";
    } else if (opt.kind == OptionNameKind.Threads) { spelling = "--aot-threads";
    } else if (opt.kind == OptionNameKind.References) { spelling = "--aot-references";
    } else if (opt.kind == OptionNameKind.Developer) {
        if (is_api) {
            if (eqlBytes(opt.developer_key, "check")) { spelling = "compile.aotCheck";
            } else if (eqlBytes(opt.developer_key, "harden")) { spelling = "compile.aotHarden";
            } else if (eqlBytes(opt.developer_key, "testing")) { spelling = "compile.aotTesting";
            } else if (eqlBytes(opt.developer_key, "out")) { spelling = "compile.aotOut";
            } else if (eqlBytes(opt.developer_key, "order")) { spelling = "compile.aotOrder";
            } else if (eqlBytes(opt.developer_key, "record-order")) { spelling = "compile.aotRecordOrder";
            } else { spelling = developerFlagName(opt.developer_key); }
        } else { spelling = developerFlagName(opt.developer_key); }
    }
    out.appendSlice(spelling);
}

fn writeUnknownCompileKey(key: []const u8, has_suggestion: bool, suggestion: string, out: *OwnedByteVec) {
    out.appendSlice("compile.");
    out.appendSlice(key);
    out.appendSlice(" is not a valid option.");
    if (has_suggestion) {
        out.appendSlice(" Did you mean compile.");
        out.appendSlice(suggestion);
        out.appendByte('?');
    }
    if (hasPrefixBytes(key, "aot")) {
        out.appendSlice(" Options that start with \"aot\": ");
        let first = true;
        let i: usize = 0;
        while (i < COMPILE_AOT_KEYS.len) : (i += 1) {
            const k = COMPILE_AOT_KEYS[i];
            if (hasPrefixBytes(k, "aot")) {
                if (!first) out.appendSlice(", ");
                first = false;
                out.appendSlice(k);
            }
        }
    }
}

pub fn explainMaskFor(value: []const u8): u32? {
    if (value.len == 0 || eqlBytes(value, "text")) return EXPLAIN_TEXT;
    if (eqlBytes(value, "json")) return EXPLAIN_JSON;
    if (eqlBytes(value, "guards")) return EXPLAIN_CHECKS;
    if (eqlBytes(value, "guards-json")) return EXPLAIN_CHECKS_JSON;
    if (eqlBytes(value, "trim")) return EXPLAIN_RUNTIME_USE;
    if (eqlBytes(value, "allocations")) return EXPLAIN_ALLOCATIONS;
    if (eqlBytes(value, "forms")) return EXPLAIN_FORMS;
    if (eqlBytes(value, "statistics")) return EXPLAIN_STATISTICS;
    return null;
}

pub struct ExplainSetResult {
    bits: u32 = 0,
    err_val: OptionError = OptionError{} }

pub fn computeExplainSet(values: *const OwnedSliceList): ExplainSetResult {
    let bits: u32 = 0;
    const n = values.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const val = values.get(i);
        const mask_opt = explainMaskFor(val);
        if (m := mask_opt) { bits = bits | m;
        } else { return ExplainSetResult{ bits: 0, err_val: OptionError.invalidValue(OptionName.simple(OptionNameKind.Explain), val) }; }
    }
    return ExplainSetResult{ bits: bits, err_val: OptionError.none() };
}

fn checkCombination(flags: *const CompileFlags): OptionError {
    if (flags.aot == AotRequest.Contradicted) { return OptionError{ kind: OptionErrorKind.BothAotAndNoAot }; }
    if (!flags.is_executable) { const e = checkRequiresExecutable(flags); if (e.isErr()) return e; }
    if (flags.aot == AotRequest.On) { return checkAotCombination(flags); }
    return checkRequiresAot(flags);
}

fn checkRequiresExecutable(flags: *const CompileFlags): OptionError {
    if (flags.aot == AotRequest.On) { return OptionError.requires(OptionName.simple(OptionNameKind.Aot), OptionName.simple(OptionNameKind.Compile)); }
    if (flags.trim.asksToRemoveUnused()) { return OptionError.requires(OptionName.simple(OptionNameKind.Trim), OptionName.simple(OptionNameKind.Compile)); }
    if (!flags.trim.remove_internal.isEmpty()) { return OptionError.requires(OptionName.simple(OptionNameKind.TrimWithout), OptionName.simple(OptionNameKind.Compile)); }
    if (flags.trim.is_template) { return OptionError.requires(OptionName.simple(OptionNameKind.TrimTemplate), OptionName.simple(OptionNameKind.Compile)); }
    return OptionError.none();
}

fn checkRequiresAot(flags: *const CompileFlags): OptionError {
    const aot = OptionName.simple(OptionNameKind.Aot);
    if (!flags.explain.isEmpty()) { return OptionError.requires(OptionName.simple(OptionNameKind.Explain), aot); }
    if (flags.has_huge_heap) { return OptionError.requires(OptionName.simple(OptionNameKind.HugeHeap), aot); }
    if (flags.is_in_place) { return OptionError.requires(OptionName.simple(OptionNameKind.InPlace), aot); }
    if (flags.omits_function_source) { return OptionError.requires(OptionName.simple(OptionNameKind.FunctionSource), aot); }
    if (flags.output == CompiledOutput.ProgramFile) { return OptionError.requires(OptionName.simple(OptionNameKind.NoRuntime), aot); }
    if (flags.obfuscates) { return OptionError.requires(OptionName.simple(OptionNameKind.Obfuscate), aot); }
    if (flags.admits_inspector) { return OptionError.requires(OptionName.simple(OptionNameKind.Inspector), aot); }
    if (flags.allows_code_from_disk) { return OptionError.requires(OptionName.simple(OptionNameKind.CodeFromDisk), aot); }
    if (!flags.developer_words.isEmpty()) {
        let key_raw = RawSlice{};
        let has_val = false;
        let val_raw = RawSlice{};
        unsafe { Bun__DevWordList__get(flags.developer_words.handle, 0, &key_raw, &has_val, &val_raw); }
        return OptionError.requires(OptionName.developer(key_raw.asSlice()), aot);
    }
    return OptionError.none();
}

fn checkAotCombination(flags: *const CompileFlags): OptionError {
    if (flags.is_cross_compile) { return OptionError{ kind: OptionErrorKind.CrossCompile }; }
    if (flags.allows_code_from_disk && unsafe { Bun__CompileOpts__isHardenedBuild() }) {
        return OptionError{ kind: OptionErrorKind.HardenedBunRunsOnlyCompiledCode, option: OptionName.simple(OptionNameKind.CodeFromDisk) };
    }
    if (flags.output == CompiledOutput.ProgramFile) { return checkNeedsNoRuntime(flags); }
    return OptionError.none();
}

fn checkNeedsNoRuntime(flags: *const CompileFlags): OptionError {
    if (unsafe { Bun__CompileOpts__isHardenedBuild() }) { return OptionError{ kind: OptionErrorKind.HardenedBunRunsOnlyCompiledCode, option: OptionName.simple(OptionNameKind.NoRuntime) }; }
    if (flags.trim.has_locales && !flags.trim.removes_unused) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.TrimLocales)); }
    if (flags.trim.asksToRemoveUnused()) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.Trim)); }
    if (!flags.trim.remove_internal.isEmpty()) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.TrimWithout)); }
    if (flags.trim.is_template) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.TrimTemplate)); }
    if (flags.has_executable_path) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.ExecutablePath)); }
    if (flags.has_windows_options) { return OptionError.needsRuntime(OptionName.simple(OptionNameKind.Windows)); }
    const dev_len = flags.developer_words.len();
    let i: usize = 0;
    while (i < dev_len) : (i += 1) {
        let key_raw = RawSlice{};
        let has_val = false;
        let val_raw = RawSlice{};
        unsafe { Bun__DevWordList__get(flags.developer_words.handle, i, &key_raw, &has_val, &val_raw); }
        if (eqlBytes(key_raw.asSlice(), "symbols")) { return OptionError.needsRuntime(OptionName.developer("symbols")); }
    }
    return OptionError.none();
}

pub struct TrimResolveOutcome {
    request: TrimRequestHandle = null,
    err_val: OptionError = OptionError{} }

fn resolveTrim(flags: *const CompileFlags): TrimResolveOutcome {
    if (flags.trim.has_locales) {
        const loc_len = flags.trim.locales.len();
        let i: usize = 0;
        while (i < loc_len) : (i += 1) {
            const tag = flags.trim.locales.get(i);
            if (tag.len == 0) { return TrimResolveOutcome{ request: null, err_val: OptionError.invalidValue(OptionName.simple(OptionNameKind.TrimLocales), tag) }; }
        }
    }
    let req: TrimRequestHandle = null;
    let trim_err: TrimErrorHandle = null;
    const ok = unsafe {
        Bun__Trim__resolve(
            flags.trim.asksToRemoveUnused(),
            flags.trim.allow.handle,
            flags.trim.remove.handle,
            flags.trim.remove_internal.handle,
            flags.trim.has_locales,
            flags.trim.locales.handle,
            flags.trim.logs,
            flags.trim.is_template,
            &req,
            &trim_err,
        )
    };
    if (!ok) {
        return TrimResolveOutcome{
            request: null,
            err_val: OptionError{ kind: OptionErrorKind.Trim, trim_error: trim_err } };
    }
    return TrimResolveOutcome{ request: req, err_val: OptionError.none() };
}

pub fn resolve(flags: *const CompileFlags): ResolveOutcome {
    const combo_err = checkCombination(flags);
    if (combo_err.isErr()) { return ResolveOutcome{ settings: CompileSettings{}, err_val: move combo_err }; }
    const explain_res = computeExplainSet(&flags.explain);
    if (explain_res.err_val.isErr()) { return ResolveOutcome{ settings: CompileSettings{}, err_val: move explain_res.err_val }; }
    const trim_res = resolveTrim(flags);
    if (trim_res.err_val.isErr()) { return ResolveOutcome{ settings: CompileSettings{}, err_val: move trim_res.err_val }; }
    if (flags.aot == AotRequest.Off) {
        return ResolveOutcome{
            settings: CompileSettings{ aot: null, trim: trim_res.request },
            err_val: OptionError.none(),
        };
    }
    const embedded = ExecArgvGuard.read(flags.exec_argv);
    const obfuscates = flags.obfuscates || flags.has_external_source_map;
    const embeds_function_source = !flags.omits_function_source && !obfuscates;
    const admits_inspector = flags.admits_inspector || unsafe { Bun__ExecArgv__admitsInspector(embedded.handle) };
    if (!embeds_function_source || !admits_inspector) {
        let label = RawSlice{};
        if (unsafe { Bun__ExecArgv__firstThatLoadsCode(embedded.handle, &label) }) {
            let excluded_by = OptionName.simple(OptionNameKind.Aot);
            if (flags.omits_function_source) { excluded_by = OptionName.simple(OptionNameKind.FunctionSource);
            } else if (flags.obfuscates) { excluded_by = OptionName.simple(OptionNameKind.Obfuscate);
            } else if (flags.has_external_source_map) { excluded_by = OptionName.simple(OptionNameKind.ExternalSourceMap); }
            if (trim_res.request != null) { unsafe { Bun__TrimRequest__destroy(trim_res.request); } }
            return ResolveOutcome{
                settings: CompileSettings{},
                err_val: OptionError.embeddedLoadsCode(label.asSlice(), excluded_by),
            };
        }
    }
    const opts = unsafe { Bun__AotOptions__createDefault() };
    const heap_val: u8 = if (flags.has_huge_heap) 1 else 0;
    const keeps_names = flags.has_external_source_map && !flags.obfuscates;
    const code_gen = unsafe { Bun__ExecArgv__codeGenerationFromStrings(embedded.handle) };
    const emb_features = unsafe { Bun__ExecArgv__features(embedded.handle) };
    const warns_rej = unsafe { Bun__ExecArgv__warnsOfRejections(embedded.handle) };
    unsafe {
        Bun__AotOptions__setBaseFields(
            opts,
            flags.output as u8,
            heap_val,
            embeds_function_source,
            explain_res.bits,
            trim_res.request,
            obfuscates,
            keeps_names,
            code_gen,
            admits_inspector,
            emb_features,
            warns_rej,
            flags.allows_code_from_disk,
            flags.is_in_place,
            flags.checks_types,
        );
    }
    const dev_len = flags.developer_words.len();
    let i: usize = 0;
    while (i < dev_len) : (i += 1) {
        let key_raw = RawSlice{};
        let has_val = false;
        let val_raw = RawSlice{};
        unsafe { Bun__DevWordList__get(flags.developer_words.handle, i, &key_raw, &has_val, &val_raw); }
        const dev_err = applyDeveloperWord(key_raw.asSlice(), has_val, val_raw.asSlice(), opts);
        if (dev_err.isErr()) {
            unsafe { Bun__AotOptions__destroy(opts); }
            return ResolveOutcome{ settings: CompileSettings{}, err_val: move dev_err };
        }
    }
    const default_trim = unsafe { Bun__TrimRequest__createDefault() };
    return ResolveOutcome{
        settings: CompileSettings{ aot: opts, trim: default_trim },
        err_val: OptionError.none(),
    };
}

fn readOrderFile(path: []const u8, opts: AotOptionsHandle, err_out: *OwnedByteVec): bool {
    const file_raw = unsafe { Bun__File__readFromCwd(path.ptr, path.len, err_out.handle) };
    if (file_raw == null) return false;
    const bytes_vec = OwnedByteVec.fromRaw(file_raw);
    let text = bytes_vec.asSlice();
    if (text.len >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF) { text = text[3..text.len]; }
    let end: usize = 0;
    let idx: usize = text.len;
    while (idx > 0) {
        idx -= 1;
        if (text[idx] == '\n') { end = idx + 1; break; }
    }
    const content = text[0..end];
    let pos: usize = 0;
    let found_first = false;
    let first_start: usize = 0;
    while (pos < content.len) {
        const line_start = pos;
        while (pos < content.len && content[pos] != '\n') : (pos += 1) {}
        let line_end = pos;
        if (pos < content.len && content[pos] == '\n') pos += 1;
        if (line_end > line_start && content[line_end - 1] == '\r') line_end -= 1;
        const line = content[line_start..line_end];
        const trimmed = trimAsciiBytes(line);
        if (trimmed.len == 0 || hasPrefixBytes(line, "#")) { continue; }
        if (!eqlBytes(line, ORDER_FILE_HEAD)) {
            unsafe { Bun__CompileOpts__warnOrderFile(path.ptr, path.len); }
            return true;
        }
        found_first = true;
        first_start = line_start;
        break;
    }
    if (!found_first) {
        unsafe { Bun__CompileOpts__warnOrderFile(path.ptr, path.len); }
        return true;
    }
    let out_buf = OwnedByteVec.create();
    let cur = first_start;
    while (cur < content.len) {
        const ls = cur;
        while (cur < content.len && content[cur] != '\n') : (cur += 1) {}
        let le = cur;
        if (cur < content.len && content[cur] == '\n') cur += 1;
        if (le > ls && content[le - 1] == '\r') le -= 1;
        out_buf.appendSlice(content[ls..le]);
        out_buf.appendByte('\n');
    }
    const out_s = out_buf.asSlice();
    unsafe { Bun__AotOptions__appendOrderBytes(opts, out_s.ptr, out_s.len); }
    return true;
}

fn buildOptionWord(key: string, has_val: bool, val: []const u8): OwnedByteVec {
    let w = OwnedByteVec.fromSlice(key);
    if (has_val) { w.appendByte('='); w.appendSlice(val); }
    return w;
}

fn addEngineWord(key: string, move word: OwnedByteVec, opts: AotOptionsHandle): OptionError {
    const ws = word.asSlice();
    let rejected = RejectedOptionWordRaw{};
    unsafe { Bun__AotOptions__checkEngineWord(opts, ws.ptr, ws.len, &rejected); }
    if (rejected.rejected) { return OptionError.developerWord(key, OwnedByteVec.fromRaw(rejected.word), OwnedByteVec.fromRaw(rejected.sentence)); }
    unsafe { Bun__AotOptions__addOptionWordIfNew(opts, ws.ptr, ws.len); }
    return OptionError.none();
}

pub fn applyDeveloperWord(key: string, has_val: bool, val: []const u8, opts: AotOptionsHandle): OptionError {
    const text = if (has_val) val else "";
    if (eqlBytes(key, "references")) {
        if (eqlBytes(text, "narrow")) return OptionError.none();
        if (eqlBytes(text, "wide")) {
            unsafe { Bun__AotOptions__setHeap(opts, 1); }
            return OptionError.none();
        }
        return OptionError.invalidValue(OptionName.simple(OptionNameKind.References), text);
    }
    if (eqlBytes(key, "threads")) {
        const parsed = parseU32Decimal(text);
        if (n := parsed) {
            if (n > 0) {
                unsafe { Bun__AotOptions__setThreadCount(opts, n); }
                return OptionError.none();
            }
        }
        return OptionError.invalidValue(OptionName.simple(OptionNameKind.Threads), text);
    }
    if (eqlBytes(key, "erase-types")) {
        unsafe { Bun__AotOptions__setErasesTypes(opts, true); }
        return OptionError.none();
    }
    if (eqlBytes(key, "refuse-code-from-disk")) {
        unsafe { Bun__AotOptions__setLoadsCodeFromDisk(opts, false); }
        return OptionError.none();
    }
    if (eqlBytes(key, "symbols")) {
        if (unsafe { Bun__AotOptions__obfuscates(opts) }) {
            return OptionError.developerWord(
                key,
                OwnedByteVec.fromSlice(key),
                OwnedByteVec.fromSlice("cannot be used with --obfuscate or --sourcemap=external, which keep the names of stack frames out of the executable"),
            );
        }
        unsafe { Bun__AotOptions__setEmitsSymbols(opts, true); }
        return OptionError.none();
    }
    if (eqlBytes(key, "no-builtin-modules")) {
        unsafe { Bun__AotOptions__setOmitsBuiltinModules(opts, true); }
        return OptionError.none();
    }
    if (eqlBytes(key, "out")) {
        unsafe { Bun__AotOptions__setIrOutputPath(opts, text.ptr, text.len); }
        return OptionError.none();
    }
    if (eqlBytes(key, "order")) {
        if (text.len == 0) return OptionError.none();
        let err_detail = OwnedByteVec.create();
        if (!readOrderFile(text, opts, *err_detail)) {
            let sentence = OwnedByteVec.fromSlice(text);
            sentence.appendSlice(" cannot be read: ");
            sentence.appendSlice(err_detail.asSlice());
            return OptionError.developerWord(key, OwnedByteVec.fromSlice(key), move sentence);
        }
        return OptionError.none();
    }
    if (eqlBytes(key, "record-order")) {
        unsafe { Bun__AotOptions__setRecordsOrder(opts, true); }
        return OptionError.none();
    }
    if (eqlBytes(key, "testing")) {
        if (eqlBytes(text, "NoExecutable")) {
            unsafe { Bun__AotOptions__setWritesNoExecutable(opts, true); }
            return OptionError.none();
        }
        if (eqlBytes(text, "FirstTexts")) {
            unsafe { Bun__AotOptions__setTakesFirstTexts(opts, true); }
            return OptionError.none();
        }
        if (eqlBytes(text, "DiscardsFirstVisits")) {
            unsafe { Bun__AotOptions__setDiscardsFirstVisits(opts, true); }
            return OptionError.none();
        }
        if (eqlBytes(text, "LowersInParts")) {
            unsafe { Bun__AotOptions__setLowersSmallFilesInParts(opts, true); }
            return OptionError.none();
        }
        if (hasPrefixBytes(text, "CheckOrder=")) {
            const digits = text[11..text.len];
            const parsed = parseU32Decimal(digits);
            if (order := parsed) {
                if ((order % 2) == 1) {
                    unsafe { Bun__AotOptions__setCheckOrder(opts, order); }
                    return OptionError.none();
                }
            }
            return OptionError.developerWord(key, buildOptionWord(key, has_val, val), OwnedByteVec.fromSlice("takes an odd number"));
        }
        if (eqlBytes(text, "TypeErrorsWarn")) {
            unsafe { Bun__AotOptions__setTypeErrorsWarn(opts, true); }
            return OptionError.none();
        }
        if (eqlBytes(text, "IsolatedCodeFromDisk")) {
            if (!unsafe { Bun__AotOptions__loadsCodeFromDisk(opts) } || unsafe { Bun__AotOptions__runsInPlace(opts) }) {
                return OptionError.developerWord(key, buildOptionWord(key, has_val, val), OwnedByteVec.fromSlice("is for an executable that is built with --aot-allow-code-from-disk"));
            }
            unsafe { Bun__AotOptions__setIsolatesCodeFromDisk(opts, true); }
            return OptionError.none();
        }
    }
    if (eqlBytes(key, "harden")) {
        let pos: usize = 0;
        while (pos <= text.len) {
            let end = pos;
            while (end < text.len && text[end] != ',') : (end += 1) {}
            const raw_name = text[pos..end];
            const name = if (eqlBytes(raw_name, EARLIER_BOUNDS_CHECKS)) "bounds-checks" else raw_name;
            if (eqlBytes(name, "proof-checks")) {
                unsafe { Bun__AotOptions__addHardeningNameIfNew(opts, name.ptr, name.len); }
                let j: usize = 0;
                while (j < HARDENING_PROOF_WORDS.len) : (j += 1) {
                    const w = HARDENING_PROOF_WORDS[j];
                    const is_new = !unsafe { Bun__AotOptions__hasOptionWord(opts, w.ptr, w.len) };
                    const e = addEngineWord(key, OwnedByteVec.fromSlice(w), opts);
                    if (e.isErr()) return e;
                    if (is_new) { unsafe { Bun__AotOptions__addHardeningWord(opts, w.ptr, w.len); } }
                }
            } else if (eqlBytes(name, "bounds-checks")) {
                unsafe { Bun__AotOptions__addHardeningNameIfNew(opts, name.ptr, name.len); }
                const w = HARDENING_BOUNDS_WORDS[0];
                const is_new = !unsafe { Bun__AotOptions__hasOptionWord(opts, w.ptr, w.len) };
                const e = addEngineWord(key, OwnedByteVec.fromSlice(w), opts);
                if (e.isErr()) return e;
                if (is_new) { unsafe { Bun__AotOptions__addHardeningWord(opts, w.ptr, w.len); } }
            } else { return OptionError.invalidValue(OptionName.developer(key), name); }
            if (end >= text.len) break;
            pos = end + 1;
        }
        return OptionError.none();
    }
    const word = buildOptionWord(key, has_val, val);
    const ws = word.asSlice();
    unsafe { Bun__AotOptions__removeHardeningWord(opts, ws.ptr, ws.len); }
    return addEngineWord(key, move word, opts);
}

fn normalizeName(name: []const u8): OwnedByteVec {
    let out = OwnedByteVec.create();
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const b = name[i];
        if (b == '-' || b == '_') continue;
        if (b >= 'A' && b <= 'Z') { out.appendByte(b + 32);
        } else { out.appendByte(b); }
    }
    return out;
}

/// Damerau-Levenshtein / Levenshtein edit distance for flag suggestions (stack-buffered for short flag names).
fn editDistance(a: []const u8, b: []const u8): usize {
    if (a.len == 0) return b.len;
    if (b.len == 0) return a.len;
    if (b.len >= 128) return MAX_SUGGESTION_DISTANCE + 1;
    let prev: [128]usize = [0; 128];
    let curr: [128]usize = [0; 128];
    let j: usize = 0;
    while (j <= b.len) : (j += 1) { prev[j] = j; }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        curr[0] = i + 1;
        j = 0;
        while (j < b.len) : (j += 1) {
            const cost: usize = if (a[i] == b[j]) 0 else 1;
            const del = prev[j + 1] + 1;
            const ins = curr[j] + 1;
            const sub = prev[j] + cost;
            let best = if (del < ins) del else ins;
            if (sub < best) best = sub;
            curr[j + 1] = best;
        }
        j = 0;
        while (j <= b.len) : (j += 1) { prev[j] = curr[j]; }
    }
    return prev[b.len];
}

fn suggestFromSlice(written: []const u8, candidates: []const string): string? {
    const norm_written = normalizeName(written);
    const nw = norm_written.asSlice();
    let furthest: usize = nw.len / usize(3);
    if (furthest < 1) furthest = 1;
    if (furthest > MAX_SUGGESTION_DISTANCE) furthest = MAX_SUGGESTION_DISTANCE;
    let has_best = false;
    let best_cand: string = "";
    let best_dist: usize = furthest + usize(1);
    let i: usize = 0;
    while (i < candidates.len) : (i += 1) {
        const cand = candidates[i];
        const norm_cand = normalizeName(cand);
        const dist = editDistance(nw, norm_cand.asSlice());
        if (dist <= furthest && (!has_best || dist < best_dist)) {
            has_best = true;
            best_cand = cand;
            best_dist = dist;
        }
    }
    if (has_best) return best_cand;
    return null;
}

/// Without `aot`, a key that Bun doesn't know is ignored as it always was, unless its name starts with `aot`.
pub fn isJudged(key: []const u8, is_aot: bool): bool { return is_aot || hasPrefixBytes(key, "aot"); }

pub fn unknownCompileKey(key: []const u8, is_aot: bool): OptionError? {
    if (!isJudged(key, is_aot)) return null;
    let i: usize = 0;
    while (i < COMPILE_AOT_KEYS.len) : (i += 1) { if (eqlBytes(COMPILE_AOT_KEYS[i], key)) return null; }
    i = 0;
    while (i < OTHER_COMPILE_KEYS.len) : (i += 1) { if (eqlBytes(OTHER_COMPILE_KEYS[i], key)) return null; }
    i = 0;
    while (i < UNLISTED_AOT_KEYS.len) : (i += 1) { if (eqlBytes(UNLISTED_AOT_KEYS[i], key)) return null; }
    const aot_sugg = suggestFromSlice(key, COMPILE_AOT_KEYS[0..COMPILE_AOT_KEYS.len]);
    const other_sugg = suggestFromSlice(key, OTHER_COMPILE_KEYS[0..OTHER_COMPILE_KEYS.len]);
    let has_sugg = false;
    let sugg: string = "";
    if (a := aot_sugg) {
        has_sugg = true;
        sugg = a;
        if (b := other_sugg) {
            const nw = normalizeName(key);
            const na = normalizeName(a);
            const nb = normalizeName(b);
            if (editDistance(nw.asSlice(), nb.asSlice()) < editDistance(nw.asSlice(), na.asSlice())) { sugg = b; }
        }
    } else if (b := other_sugg) { has_sugg = true; sugg = b; }
    return OptionError{ kind: OptionErrorKind.UnknownCompileKey, value_slice: key, has_suggestion: has_sugg, suggestion: sugg };
}

pub fn isKeyRefusedBesideCompile(key: []const u8, is_aot: bool): bool {
    if (eqlBytes(key, "target") || !isJudged(key, is_aot)) return false;
    let i: usize = 0;
    while (i < COMPILE_AOT_KEYS.len) : (i += 1) { if (eqlBytes(COMPILE_AOT_KEYS[i], key)) return true; }
    i = 0;
    while (i < UNLISTED_AOT_KEYS.len) : (i += 1) { if (eqlBytes(UNLISTED_AOT_KEYS[i], key)) return true; }
    i = 0;
    while (i < OTHER_COMPILE_KEYS.len) : (i += 1) { if (eqlBytes(OTHER_COMPILE_KEYS[i], key)) return true; }
    return false;
}

fn clapFlag(args: ClapArgsHandle, name: string): bool { return unsafe { Bun__Clap__flag(args, name.ptr, name.len) }; }

fn clapOption(args: ClapArgsHandle, name: string): ([]const u8)? {
    let raw = RawSlice{};
    if (unsafe { Bun__Clap__option(args, name.ptr, name.len, &raw) }) { return raw.asSlice(); }
    return null;
}

pub fn isAotRequested(cmd: CommandTag, args: ClapArgsHandle): bool {
    if (cmd == CommandTag.CompileCommand) { return !clapFlag(args, "--no-aot"); }
    return clapFlag(args, "--aot");
}

fn exitWithMessage(message: []const u8): noreturn { unsafe { Bun__CompileOpts__printErrorAndNotes(message.ptr, message.len); Bun__CompileOpts__exitProcess(1); } }

fn exitWithError(err_val: *const OptionError, origin: RequestOrigin): noreturn {
    let msg = OwnedByteVec.create();
    err_val.writeMessage(origin, *msg);
    exitWithMessage(msg.asSlice());
}

pub fn codeGenerationFromStrings(exec_argv: []const u8): u8 {
    const report = ExecArgvGuard.read(exec_argv);
    return unsafe { Bun__ExecArgv__codeGenerationFromStrings(report.handle) };
}

pub struct PrependCodeGenOutcome {
    buf: OwnedByteVec = OwnedByteVec{},
    err_val: OptionError = OptionError{} }

pub fn prependCodeGenerationFlag(level: []const u8, exec_argv: []const u8): PrependCodeGenOutcome {
    if (!unsafe { Bun__CodeGenFromStrings__isValidFlagValue(level.ptr, level.len) }) {
        return PrependCodeGenOutcome{
            buf: OwnedByteVec.empty(),
            err_val: OptionError.invalidValue(OptionName.simple(OptionNameKind.CodeGenerationFromStrings), level),
        };
    }
    let out = OwnedByteVec.fromSlice(CODE_GENERATION_FLAG);
    if (level.len > 0) { out.appendByte('='); out.appendSlice(level); }
    if (exec_argv.len > 0) { out.appendByte(' '); out.appendSlice(exec_argv); }
    return PrependCodeGenOutcome{ buf: move out, err_val: OptionError.none() };
}

fn applyCodeGenerationFlag(args: ClapArgsHandle, ctx: ContextHandle, origin: RequestOrigin) {
    const level_opt = clapOption(args, CODE_GENERATION_FLAG);
    if (level := level_opt) {
        if (!unsafe { Bun__Ctx__compileFlag(ctx) }) {
            const err_val = OptionError.requires(OptionName.simple(OptionNameKind.CodeGenerationFromStrings), OptionName.simple(OptionNameKind.Compile));
            exitWithError(&err_val, origin);
        }
        let cur_argv = RawSlice{};
        unsafe { Bun__Ctx__compileExecArgv(ctx, &cur_argv); }
        const res = prependCodeGenerationFlag(level, cur_argv.asSlice());
        if (res.err_val.isErr()) { exitWithError(&res.err_val, origin); }
        const s = res.buf.asSlice();
        unsafe { Bun__Ctx__setCompileExecArgv(ctx, s.ptr, s.len); }
    }
}

fn pushSplitCommas(list: *OwnedSliceList, src: []const u8, skip_empty: bool) {
    let pos: usize = 0;
    while (pos <= src.len) {
        let end = pos;
        while (end < src.len && src[end] != ',') : (end += 1) {}
        const seg = src[pos..end];
        if (!skip_empty || seg.len > 0) { list.push(seg); }
        if (end >= src.len) break;
        pos = end + 1;
    }
}

fn readDeveloperWords(args: ClapArgsHandle): OwnedDevWordList {
    let words = OwnedDevWordList.create();
    let i: usize = 0;
    while (i < DEVELOPER_FLAGS.len) : (i += 1) {
        const spec = DEVELOPER_FLAGS[i];
        if (spec.form == Form.Flag) {
            if (clapFlag(args, spec.flag_name)) { words.push(spec.key, false, ""); }
        } else if (spec.form == Form.One) {
            const val_opt = clapOption(args, spec.flag_name);
            if (v := val_opt) { words.push(spec.key, true, v); }
        } else if (spec.form == Form.Many) {
            const count = unsafe { Bun__Clap__optionsCount(args, spec.flag_name.ptr, spec.flag_name.len) };
            let j: usize = 0;
            while (j < count) : (j += 1) {
                let raw = RawSlice{};
                unsafe { Bun__Clap__optionAt(args, spec.flag_name.ptr, spec.flag_name.len, j, &raw); }
                words.push(spec.key, true, raw.asSlice());
            }
        } else {
            const count = unsafe { Bun__Clap__optionsCount(args, spec.flag_name.ptr, spec.flag_name.len) };
            let j: usize = 0;
            while (j < count) : (j += 1) {
                let raw = RawSlice{};
                unsafe { Bun__Clap__optionAt(args, spec.flag_name.ptr, spec.flag_name.len, j, &raw); }
                const s = raw.asSlice();
                let pos: usize = 0;
                while (pos <= s.len) {
                    let end = pos;
                    while (end < s.len && s[end] != ',') : (end += 1) {}
                    const seg = s[pos..end];
                    if (seg.len > 0) { words.push(spec.key, true, seg); }
                    if (end >= s.len) break;
                    pos = end + 1;
                }
            }
        }
    }
    return words;
}

fn readBuildFlags(cmd: CommandTag, args: ClapArgsHandle, ctx: ContextHandle): CompileFlags {
    const writes_no_aot = if (cmd == CommandTag.CompileCommand)
        clapFlag(args, "--no-aot")
    else
        unsafe { Bun__CompileOpts__writesNoAotLoad() };
    let aot = AotRequest.Off;
    if (writes_no_aot && clapFlag(args, "--aot")) { aot = AotRequest.Contradicted;
    } else if (isAotRequested(cmd, args)) { aot = AotRequest.On; }
    let explain = OwnedSliceList.create();
    const explain_flag = "--explain";
    const explain_n = unsafe { Bun__Clap__optionsCount(args, explain_flag.ptr, explain_flag.len) };
    let i: usize = 0;
    while (i < explain_n) : (i += 1) {
        let raw = RawSlice{};
        unsafe { Bun__Clap__optionAt(args, explain_flag.ptr, explain_flag.len, i, &raw); }
        explain.push(raw.asSlice());
    }
    let remove_internal = OwnedSliceList.create();
    const tw_flag = "--trim-without";
    const tw_n = unsafe { Bun__Clap__optionsCount(args, tw_flag.ptr, tw_flag.len) };
    i = 0;
    while (i < tw_n) : (i += 1) {
        let raw = RawSlice{};
        unsafe { Bun__Clap__optionAt(args, tw_flag.ptr, tw_flag.len, i, &raw); }
        pushSplitCommas(*remove_internal, raw.asSlice(), true);
    }
    let locales = OwnedSliceList.create();
    const tl_flag = "--trim-locales";
    const tl_n = unsafe { Bun__Clap__optionsCount(args, tl_flag.ptr, tl_flag.len) };
    i = 0;
    while (i < tl_n) : (i += 1) {
        let raw = RawSlice{};
        unsafe { Bun__Clap__optionAt(args, tl_flag.ptr, tl_flag.len, i, &raw); }
        pushSplitCommas(*locales, raw.asSlice(), false);
    }
    let has_ext_sm = false;
    const sm_opt = clapOption(args, "--sourcemap");
    if (sm := sm_opt) { has_ext_sm = eqlBytes(sm, "external"); }
    let exec_argv_raw = RawSlice{};
    unsafe { Bun__Ctx__compileExecArgv(ctx, &exec_argv_raw); }
    return CompileFlags{
        is_executable: unsafe { Bun__Ctx__compileFlag(ctx) },
        aot: aot,
        explain: move explain,
        has_huge_heap: clapFlag(args, "--aot-huge-heap"),
        is_in_place: clapFlag(args, "--compile-in-place"),
        omits_function_source: clapFlag(args, "--no-compile-function-source"),
        output: if (clapFlag(args, "--no-compile-runtime")) CompiledOutput.ProgramFile else CompiledOutput.WithRuntime,
        has_executable_path: unsafe { Bun__Ctx__hasExecutablePath(ctx) },
        has_windows_options: unsafe { Bun__Ctx__hasWindowsOptions(ctx) },
        obfuscates: clapFlag(args, "--obfuscate"),
        has_external_source_map: has_ext_sm,
        admits_inspector: clapFlag(args, "--compile-inspector"),
        allows_code_from_disk: clapFlag(args, "--aot-allow-code-from-disk"),
        checks_types: clapFlag(args, "--check"),
        trim: TrimFlags{
            removes_unused: clapFlag(args, "--trim"),
            allow: OwnedSliceList.empty(),
            remove: OwnedSliceList.empty(),
            remove_internal: move remove_internal,
            has_locales: tl_n > 0,
            locales: move locales,
            logs: false,
            is_template: clapFlag(args, "--trim-template"),
        },
        developer_words: readDeveloperWords(args),
        is_cross_compile: unsafe { Bun__Ctx__isCrossCompile(ctx) },
        exec_argv: exec_argv_raw.asSlice(),
    };
}

pub fn parseBuildFlags(cmd: CommandTag, args: ClapArgsHandle, ctx: ContextHandle) {
    const ss_opt = clapOption(args, "--aot-stored-strings");
    if (exe := ss_opt) {
        const flag_name = "--aot-stored-strings";
        unsafe { Bun__CompileOpts__printStoredStringsAndExit(flag_name.ptr, flag_name.len, exe.ptr, exe.len, StoredStringsForm.ZeroTerminated as u8); }
    }
    const ssj_opt = clapOption(args, "--aot-stored-strings-json");
    if (exe := ssj_opt) {
        const flag_name = "--aot-stored-strings-json";
        unsafe { Bun__CompileOpts__printStoredStringsAndExit(flag_name.ptr, flag_name.len, exe.ptr, exe.len, StoredStringsForm.JsonLines as u8); }
    }
    const origin = if (cmd == CommandTag.CompileCommand) RequestOrigin.CompileCommand else RequestOrigin.BuildFlag;
    applyCodeGenerationFlag(args, ctx, origin);
    const flags = readBuildFlags(cmd, args, ctx);
    let outcome = resolve(&flags);
    if (outcome.err_val.isErr()) { exitWithError(&outcome.err_val, origin); }
    if (!outcome.settings.readsBunfigByDefault() && !clapFlag(args, "--compile-autoload-bunfig")) { unsafe { Bun__Ctx__setAutoloadBunfig(ctx, false); } }
    if (!outcome.settings.readsDotenvByDefault() && !clapFlag(args, "--compile-autoload-dotenv")) { unsafe { Bun__Ctx__setAutoloadDotenv(ctx, false); } }
    let node_env = RequestedNodeEnv.ProductionByDefault;
    if (clapFlag(args, "--development")) { node_env = RequestedNodeEnv.Development;
    } else if (clapFlag(args, "--production")) { node_env = RequestedNodeEnv.Production; }
    unsafe { Bun__Ctx__setNodeEnv(ctx, node_env as u8); Bun__Ctx__setAotAndTrim(ctx, outcome.settings.releaseAot(), outcome.settings.releaseTrim()); }
}

/// `bun test --aot` runs compiled code. `bun run --aot` checks the program and runs it from its source.
fn compilesBeforeRun(cmd: CommandTag, args: ClapArgsHandle): bool { return clapFlag(args, "--debug-aot") || (cmd == CommandTag.TestCommand && clapFlag(args, "--aot")); }

pub fn checksBeforeEachRun(cmd: CommandTag, args: ClapArgsHandle): bool {
    if (cmd == CommandTag.RunAsNodeCommand) return false;
    return clapOption(args, "--aot-checked") != null
        || (clapFlag(args, "--aot") && !compilesBeforeRun(cmd, args));
}

pub fn parseRuntimeFlags(cmd: CommandTag, args: ClapArgsHandle, ctx: ContextHandle) {
    if (cmd == CommandTag.RunAsNodeCommand) return;
    const has_aot_flag = clapOption(args, "--aot-decode-crash-report") != null
        || clapFlag(args, "--aot-build-id")
        || clapOption(args, "--aot-graph-fd") != null
        || clapOption(args, "--aot-checked") != null
        || (cmd == CommandTag.AutoCommand && clapOption(args, PROGRAM_FILE_FLAG) != null)
        || clapFlag(args, "--aot")
        || clapFlag(args, "--debug-aot")
        || clapFlag(args, "--aot-allow-code-from-disk")
        || clapFlag(args, "--aot-huge-heap");
    if (has_aot_flag) { applyRuntimeFlags(cmd, args, ctx); }
}

fn applyRuntimeFlags(cmd: CommandTag, args: ClapArgsHandle, ctx: ContextHandle) {
    unsafe { Bun__RunCompiled__noteEnvFiles(args); }
    if (clapFlag(args, "--aot-build-id")) { unsafe { Bun__RunCompiled__printBuildIdAndExit(); } }
    const report_opt = clapOption(args, "--aot-decode-crash-report");
    if (report := report_opt) { unsafe { Bun__RunCompiled__setCrashReport(report.ptr, report.len); } }
    if (cmd == CommandTag.AutoCommand && clapOption(args, PROGRAM_FILE_FLAG) != null) { exitForMisplacedProgramFileFlag(); }
    const graph_opt = clapOption(args, "--aot-graph-fd");
    if (desc := graph_opt) {
        unsafe { Bun__RunCompiled__useGraphDescriptor(desc.ptr, desc.len); }
        return;
    }
    const checked_opt = clapOption(args, "--aot-checked");
    if (check_res := checked_opt) {
        unsafe { Bun__RunCompiled__useCheckResult(check_res.ptr, check_res.len); }
        return;
    }
    const has_huge_heap = clapFlag(args, "--aot-huge-heap");
    const compiles = compilesBeforeRun(cmd, args);
    if (has_huge_heap && !compiles) { exitWithMessage("--aot-huge-heap is only valid with bun build --compile --aot and bun compile"); }
    const loads_code_from_disk = clapFlag(args, "--aot-allow-code-from-disk");
    if (!(clapFlag(args, "--aot") || compiles)) {
        if (loads_code_from_disk) { exitWithMessage("--aot-allow-code-from-disk requires --aot"); }
        return;
    }
    if (loads_code_from_disk && unsafe { Bun__CompileOpts__isHardenedBuild() }) {
        const err_val = OptionError{ kind: OptionErrorKind.HardenedBunRunsOnlyCompiledCode, option: OptionName.simple(OptionNameKind.CodeFromDisk) };
        exitWithError(&err_val, RequestOrigin.BuildFlag);
    }
    if (clapFlag(args, "--aot") && unsafe { Bun__CompileOpts__writesNoAotLoad() }) {
        const err_val = OptionError{ kind: OptionErrorKind.BothAotAndNoAot };
        exitWithError(&err_val, RequestOrigin.BuildFlag);
    }
    checkRuntimeConflicts(ctx, compiles);
    let erases_types = false;
    let takes_first_texts = false;
    let has_ir_out = false;
    let ir_out: []const u8 = "";
    const opts = unsafe { Bun__AotOptions__createDefault() };
    if (compiles && cmd == CommandTag.TestCommand) {
        let env_words = RawSlice{};
        if (unsafe { Bun__Env__debugTestAotWords(&env_words) }) {
            const s = env_words.asSlice();
            let pos: usize = 0;
            while (pos <= s.len) {
                let end = pos;
                while (end < s.len && s[end] != ',') : (end += 1) {}
                const w = s[pos..end];
                if (hasPrefixBytes(w, "TestRun")) {
                    if (!isKnownTestRunWord(w)) {
                        unsafe { Bun__AotOptions__destroy(opts); }
                        exitWithUnknownTestRunWord(w);
                    }
                } else if (eqlBytes(w, "erase-types")) { erases_types = true;
                } else if (eqlBytes(w, "FirstTexts")) { takes_first_texts = true;
                } else if (hasPrefixBytes(w, "out=")) {
                    if (!has_ir_out) { has_ir_out = true; ir_out = w[4..w.len]; }
                } else { unsafe { Bun__AotOptions__addOptionWordIfNew(opts, w.ptr, w.len); } }
                if (end >= s.len) break;
                pos = end + 1;
            }
        }
    }
    const is_test = cmd == CommandTag.TestCommand;
    const is_hardened = unsafe { Bun__CompileOpts__isHardenedBuild() };
    const test_isolate = unsafe { Bun__Ctx__testIsolate(ctx) };
    const disable_iso_cache = unsafe { Bun__Env__disableIsolationSourceCache() };
    const heap_val: u8 = if (has_huge_heap) 1 else 0;
    unsafe {
        Bun__AotOptions__setRuntimeFields(
            opts,
            !(is_test && clapFlag(args, "--no-compile-function-source")),
            erases_types,
            takes_first_texts,
            has_ir_out,
            ir_out.ptr,
            ir_out.len,
            is_test && Bun__Ctx__testRepeatCount(ctx) > 1,
            is_test && test_isolate && !disable_iso_cache,
            is_test && test_isolate,
            heap_val,
            clapOption(args, "--unhandled-rejections") != null,
            !compiles,
            is_test,
            is_test && compiles && Bun__Ctx__testCoverageEnabled(ctx),
            loads_code_from_disk || (is_test && compiles && !is_hardened),
            !loads_code_from_disk && is_test && compiles,
        );
        Bun__Ctx__setAotOnly(ctx, opts);
    }
}

fn isKnownTestRunWord(word: []const u8): bool {
    let i: usize = 0;
    while (i < TEST_RUN_WORDS.len) : (i += 1) { if (eqlBytes(TEST_RUN_WORDS[i], word)) return true; }
    return false;
}

fn exitWithUnknownTestRunWord(word: []const u8): noreturn {
    let msg = OwnedByteVec.fromSlice("unknown word ");
    msg.appendSlice(word);
    msg.appendSlice(" in BUN_DEBUG_TEST_AOT_WORDS. The words that start with TestRun are ");
    let i: usize = 0;
    while (i < TEST_RUN_WORDS.len) : (i += 1) {
        if (i > 0) msg.appendSlice(", ");
        msg.appendSlice(TEST_RUN_WORDS[i]);
    }
    exitWithMessage(msg.asSlice());
}

fn checkRuntimeConflicts(ctx: ContextHandle, compiles: bool) {
    const hr = unsafe { Bun__Ctx__hotReload(ctx) };
    if (compiles && hr != 0) {
        if (hr == 1 && unsafe { Bun__Ctx__watchFlag(ctx) }) {
            exitWithMessage("--aot does not support --watch: the program is compiled once, before it starts. Watch without --aot, or run the command again after a change");
        }
        exitWithMessage("--aot does not support --hot: the program is compiled once, before it starts. Use --hot without --aot, or run the command again after a change");
    }
    const has_debugger = unsafe { Bun__Ctx__hasDebugger(ctx) } || unsafe { Bun__Env__bunInspectNotEmpty() };
    if (compiles && has_debugger) { exitWithMessage("--aot does not support the debugger (--inspect, BUN_INSPECT) for a program that is compiled. Debug it without --aot"); }
    if (unsafe { Bun__Ctx__hasEvalOrInteractive(ctx) }) { exitWithMessage("--aot can't compile code passed with -e, -p or --interactive. Pass a file instead"); }
}

pub fn checkBuildConflicts(ctx: ContextHandle, origin: RequestOrigin) {
    if (unsafe { Bun__Ctx__hotReload(ctx) } != 0) { const e = OptionError{ kind: OptionErrorKind.Watch }; exitWithError(&e, origin); }
    if (unsafe { Bun__Ctx__dts(ctx) }) { const e = OptionError{ kind: OptionErrorKind.Declarations }; exitWithError(&e, origin); }
    if (unsafe { Bun__Ctx__bake(ctx) }) { const e = OptionError{ kind: OptionErrorKind.App }; exitWithError(&e, origin); }
    if (unsafe { Bun__Ctx__bytecode(ctx) }) { const e = OptionError{ kind: OptionErrorKind.Bytecode }; exitWithError(&e, origin); }
}

pub fn noteOptionsWithoutEffect(ctx: ContextHandle) {
    const sm_mode = unsafe { Bun__Ctx__sourceMapMode(ctx) };
    // 1 = Inline, 2 = Linked
    if (sm_mode == 1 || sm_mode == 2) {
        const msg = "only --sourcemap=external has an effect with --aot: a compiled program already reports source positions";
        unsafe { Bun__CompileOpts__noteMessage(msg.ptr, msg.len); }
    }
    if (unsafe { Bun__Ctx__bytecodeDepth(ctx) } != U32_MAX) {
        const f = "--bytecode-depth";
        unsafe { Bun__CompileOpts__noteBytecodeFlag(f.ptr, f.len); }
    }
    if (unsafe { Bun__Ctx__hasBytecodeOrder(ctx) }) {
        const f = "--bytecode-order";
        unsafe { Bun__CompileOpts__noteBytecodeFlag(f.ptr, f.len); }
    }
    if (!unsafe { Bun__Ctx__optimizeBytecode(ctx) }) {
        const f = "--no-optimize-bytecode";
        unsafe { Bun__CompileOpts__noteBytecodeFlag(f.ptr, f.len); }
    }
    const fmt = unsafe { Bun__Ctx__outputFormat(ctx) };
    // 1 = Cjs, 2 = Iife
    if (fmt == 1 || fmt == 2) {
        const msg = "--format has no effect with --aot: each file keeps the module format it is written in";
        unsafe { Bun__CompileOpts__noteMessage(msg.ptr, msg.len); }
    }
}

fn exitForMisplacedProgramFileFlag(): noreturn {
    exitWithMessage(
        "--aot-program-file has to be the first argument: bun --aot-program-file <path> [arguments of the program]\nnote: other flags of Bun go in BUN_OPTIONS, or in --compile-exec-argv when you compile",
    );
}

fn unknownFlagMessage(cmd: CommandTag, flag: UnknownLongFlag): OwnedByteVec? {
    const name = flag.name.asSlice();
    if (!hasPrefixBytes(name, "aot")) return null;
    const is_build = cmd == CommandTag.BuildCommand || cmd == CommandTag.CompileCommand;
    const other_commands = if (is_build) "bun run and bun test" else "bun build";
    const matches_other = if (is_build)
        unsafe { Bun__Clap__paramMatchesAuto(name.ptr, name.len) }
    else
        unsafe { Bun__Clap__paramMatchesBuildOnly(name.ptr, name.len) };
    let msg = OwnedByteVec.create();
    if (matches_other) {
        if (flag.is_from_bun_options) return null;
        msg.appendSlice("--");
        msg.appendSlice(name);
        msg.appendSlice(" is only valid with ");
        msg.appendSlice(other_commands);
        msg.appendByte('.');
    } else {
        msg.appendSlice("unknown flag --");
        msg.appendSlice(name);
        msg.appendByte('.');
        let sugg: string? = null;
        if (cmd == CommandTag.AutoCommand) { sugg = suggestFromSlice(name, AUTO_AOT_FLAGS[0..AUTO_AOT_FLAGS.len]);
        } else if (is_build) { sugg = suggestFromSlice(name, BUILD_AOT_FLAGS[0..BUILD_AOT_FLAGS.len]);
        } else { sugg = suggestFromSlice(name, RUN_AOT_FLAGS[0..RUN_AOT_FLAGS.len]); }
        if (s := sugg) {
            msg.appendSlice(" Did you mean ");
            msg.appendSlice(s);
            msg.appendByte('?');
        }
    }
    msg.appendSlice(" The --aot flags for this command are ");
    if (cmd == CommandTag.AutoCommand) {
        let i: usize = 0;
        while (i < AUTO_AOT_FLAGS.len) : (i += 1) {
            if (i > 0) msg.appendSlice(", ");
            msg.appendSlice(AUTO_AOT_FLAGS[i]);
        }
    } else if (is_build) {
        let i: usize = 0;
        while (i < BUILD_AOT_FLAGS.len) : (i += 1) {
            if (i > 0) msg.appendSlice(", ");
            msg.appendSlice(BUILD_AOT_FLAGS[i]);
        }
    } else {
        let i: usize = 0;
        while (i < RUN_AOT_FLAGS.len) : (i += 1) {
            if (i > 0) msg.appendSlice(", ");
            msg.appendSlice(RUN_AOT_FLAGS[i]);
        }
    }
    return msg;
}

pub fn rejectUnknownFlags(cmd: CommandTag, unknown: []const UnknownLongFlag) {
    const valid_cmd = cmd == CommandTag.AutoCommand
        || cmd == CommandTag.RunCommand
        || cmd == CommandTag.TestCommand
        || cmd == CommandTag.BuildCommand
        || cmd == CommandTag.CompileCommand;
    if (!valid_cmd) return;
    const pf_stripped = "aot-program-file";
    let i: usize = 0;
    while (i < unknown.len) : (i += 1) { if (eqlBytes(unknown[i].name.asSlice(), pf_stripped)) { exitForMisplacedProgramFileFlag(); } }
    i = 0;
    while (i < unknown.len) : (i += 1) {
        if (eqlBytes(unknown[i].name.asSlice(), "no-aot") && !unknown[i].is_from_bun_options) {
            unsafe { Bun__CompileOpts__writesNoAotStore(true); }
            break;
        }
    }
    i = 0;
    while (i < unknown.len) : (i += 1) {
        const msg_opt = unknownFlagMessage(cmd, unknown[i]);
        if (msg := msg_opt) { exitWithMessage(msg.asSlice()); }
    }
}

/// A flag that `bun compile` skips can leave names or source text in an executable that ships,
/// and its value becomes an entry point.
pub fn rejectUnknownCompileFlags(cmd: CommandTag, unknown: []const UnknownLongFlag) {
    let found = false;
    let target_flag = UnknownLongFlag{};
    let i: usize = 0;
    while (i < unknown.len) : (i += 1) {
        const f = unknown[i];
        const fname = f.name.asSlice();
        if (!f.is_from_bun_options
            && !eqlBytes(fname, "no-aot")
            && !unsafe { Bun__Clap__isFlagBeforeCommand(fname.ptr, fname.len) })
        {
            found = true;
            target_flag = f;
            break;
        }
    }
    if (!found) return;
    const fname = target_flag.name.asSlice();
    const command_name = if (cmd == CommandTag.CompileCommand) "compile" else "build";
    const is_of_bun = unsafe { Bun__Clap__paramMatchesAuto(fname.ptr, fname.len) };
    let probe = OwnedByteVec.fromSlice("--");
    probe.appendSlice(fname);
    probe.appendSlice(" value");
    const embedded = ExecArgvGuard.read(probe.asSlice());
    let dummy_label = RawSlice{};
    const loads_code = unsafe { Bun__ExecArgv__firstThatLoadsCode(embedded.handle, &dummy_label) };
    let msg = OwnedByteVec.fromSlice("unknown flag --");
    msg.appendSlice(fname);
    if (eqlBytes(fname, "preload") || eqlBytes(fname, "require") || eqlBytes(fname, "import")) { msg.appendSlice("\nnote: import that file from the entry point");
    } else if (is_of_bun && !loads_code) { msg.appendSlice("\nnote: flags for the executable go in --compile-exec-argv");
    } else {
        let sugg_raw = RawSlice{};
        if (!is_of_bun && unsafe { Bun__Clap__suggestCompileHelpFlag(cmd as u8, fname.ptr, fname.len, &sugg_raw) }) {
            msg.appendSlice(". Did you mean --");
            msg.appendSlice(sugg_raw.asSlice());
            msg.appendByte('?');
        } else {
            msg.appendSlice("\nnote: run 'bun ");
            msg.appendSlice(command_name);
            msg.appendSlice(" --help' to list the flags");
        }
    }
    exitWithMessage(msg.asSlice());
}
