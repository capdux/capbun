// Source: bun-v1.5.0 src/runtime/cli/startup_options.rs | Eco: decouple

//! Startup option validation for trimmed executables and AOT-compiled standalone programs.

pub type ContextDataHandle = *!?;
pub type CompiledProgramHandle = *!?;
pub type StandaloneGraphHandle = *!?;

pub const FEATURE_INSPECTOR: u16 = 1;
pub const FEATURE_HOT_RELOAD: u16 = 2;
pub const FEATURE_INSTALL: u16 = 3;
pub const FEATURE_INTERPRETER: u16 = 4;
pub const FEATURE_BUNDLED_ROOT_CERTS: u16 = 5;
pub const ADMITTED_CODE_INSPECTOR: u32 = 1 << 0;

pub enum RowNameKind: u8 {
    Long = 0,
    Short = 1,
    Positional = 2,
}

pub struct RowName {
    kind: RowNameKind = RowNameKind.Positional,
    long_name: string = "",
    short_byte: u8 = 0,

    static fn long(name: string): RowName {
        return RowName{ kind: RowNameKind.Long, long_name: name, short_byte: 0 };
    }

    static fn short(b: u8): RowName {
        return RowName{ kind: RowNameKind.Short, long_name: "", short_byte: b };
    }

    static fn positional(): RowName {
        return RowName{ kind: RowNameKind.Positional, long_name: "", short_byte: 0 };
    }
}

pub enum RuntimeRequirementKind: u8 {
    Nothing = 0,
    Feature = 1,
    RuntimeCode = 2,
    WholeRuntime = 3,
}

pub struct RuntimeRequirement {
    kind: RuntimeRequirementKind = RuntimeRequirementKind.Nothing,
    feature: u16 = 0,

    static fn nothing(): RuntimeRequirement {
        return RuntimeRequirement{ kind: RuntimeRequirementKind.Nothing, feature: 0 };
    }

    static fn ofFeature(feat: u16): RuntimeRequirement {
        return RuntimeRequirement{ kind: RuntimeRequirementKind.Feature, feature: feat };
    }

    static fn runtimeCode(): RuntimeRequirement {
        return RuntimeRequirement{ kind: RuntimeRequirementKind.RuntimeCode, feature: 0 };
    }

    static fn wholeRuntime(): RuntimeRequirement {
        return RuntimeRequirement{ kind: RuntimeRequirementKind.WholeRuntime, feature: 0 };
    }

    fn eq(other: RuntimeRequirement): bool {
        return _.kind == other.kind && _.feature == other.feature;
    }
}

pub const INSPECTOR_REQUIREMENT: RuntimeRequirement = RuntimeRequirement{
    kind: RuntimeRequirementKind.Feature,
    feature: FEATURE_INSPECTOR,
};

pub struct RequirementRow {
    name: RowName = RowName{},
    requirement: RuntimeRequirement = RuntimeRequirement{},
}

@c pub struct ParamNames {
    has_long: bool = false,
    long_ptr: ([*]const u8!)? = null,
    long_len: usize = 0,
    has_short: bool = false,
    short_byte: u8 = 0,
}

pub enum Removal: u8 {
    Kept = 0,
    Requested = 1,
    Implied = 2,
}

pub enum CodeGenerationFromStrings: u8 {
    Allowed = 0,
    Warn = 1,
    Strict = 2,
}

pub enum GlobalCache: u8 {
    Auto = 0,
    Force = 1,
    Disable = 2,
    Fallback = 3,
    Offline = 4,
}

pub enum OptionOriginKind: u8 {
    Flag = 0,
    EnvironmentVariable = 1,
    BunfigKey = 2,
    KeyOfNamedFile = 3,
}

pub enum Obstacle: u8 {
    FeatureRemoved = 0,
    NoCommandLine = 1,
    BuiltWithoutFunctionSource = 2,
    RunsOnlyCompiledCode = 3,
    BuiltWithoutInspector = 4,
    BuiltWithoutSql = 5,
    BuiltWithoutWarningsOfRejections = 6,
}

@c pub struct RawBytes {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
}

@c pub struct WrittenOption {
    index: usize = 0,
    has_value: bool = false,
    value: RawSlice = RawSlice{},
}

@c pub struct BuildRecordRaw {
    present: bool = false,
    omits_function_source: bool = false,
    admits_inspector: bool = false,
    loads_code_from_disk: bool = false,
}

pub @c {
    fn Bun__StartupOpts__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__StartupOpts__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__StartupOpts__freeBytes(ptr: ([*]u8!)?, cap: usize);

    fn Bun__StartupOpts__allocReqs(cap: usize): ([*]OptionRequirement!)?;
    fn Bun__StartupOpts__reallocReqs(ptr: ([*]OptionRequirement!)?, old_cap: usize, new_cap: usize): ([*]OptionRequirement!)?;
    fn Bun__StartupOpts__freeReqs(ptr: ([*]OptionRequirement!)?, cap: usize);

    fn Bun__StartupOpts__allocUnusable(cap: usize): ([*]UnusableOption!)?;
    fn Bun__StartupOpts__reallocUnusable(ptr: ([*]UnusableOption!)?, old_cap: usize, new_cap: usize): ([*]UnusableOption!)?;
    fn Bun__StartupOpts__freeUnusable(ptr: ([*]UnusableOption!)?, cap: usize);

    fn Bun__StartupOpts__walkOptionWords(
        words_ptr: ([*]const RawSlice!)?,
        words_len: usize,
        out_ptr: *([*]WrittenOption!)?!,
        out_len: *usize!,
    );
    fn Bun__StartupOpts__freeWrittenOptions(ptr: ([*]WrittenOption!)?, len: usize);
    fn Bun__StartupOpts__paramNames(index: usize): ParamNames;
    fn Bun__StartupOpts__autoRequirementKind(index: usize): u8;
    fn Bun__StartupOpts__autoRequirementFeature(index: usize): u16;
    fn Bun__StartupOpts__isCodeGenerationParam(index: usize): bool;
    fn Bun__StartupOpts__isInstallParam(index: usize): bool;
    fn Bun__StartupOpts__isHotReloadParam(index: usize): bool;
    fn Bun__StartupOpts__isUnhandledRejectionsParam(index: usize): bool;
    fn Bun__StartupOpts__bundledCaParamIndex(): usize;

    fn Bun__StartupOpts__codeGenFromFlagValue(ptr: ([*]const u8!)?, len: usize, out_valid: *bool!): u8;
    fn Bun__StartupOpts__globalCacheFromName(ptr: ([*]const u8!)?, len: usize, out_valid: *bool!): u8;
    fn Bun__StartupOpts__isBootstrapFlag(ptr: ([*]const u8!)?, len: usize): bool;
    fn Bun__StartupOpts__isStackTraceLimitFlag(ptr: ([*]const u8!)?, len: usize): bool;

    fn Bun__StartupOpts__splitOptionWords(
        opts_ptr: ([*]const u8!)?,
        opts_len: usize,
        out_words: *([*]RawBytes!)?!,
        out_len: *usize!,
    );
    fn Bun__StartupOpts__freeWordList(words: ([*]RawBytes!)?, len: usize);

    fn Bun__StartupOpts__featureOutsideCompiled(feature: u16): bool;
    fn Bun__StartupOpts__requirementIsAvailable(kind: u8, feature: u16): bool;
    fn Bun__StartupOpts__isRemoved(feature: u16): bool;
    fn Bun__StartupOpts__isTrimmed(): bool;
    fn Bun__StartupOpts__removalOf(feature: u16): u8;

    fn Bun__StartupOpts__compiledProgram(): CompiledProgramHandle;
    fn Bun__StartupOpts__buildRecordOfThisExecutable(): BuildRecordRaw;
    fn Bun__StartupOpts__compileExecArgv(): RawSlice;
    fn Bun__StartupOpts__admitsUnknownJs(program: CompiledProgramHandle): bool;

    fn Bun__StartupOpts__codeGenByFlags(): u8;
    fn Bun__StartupOpts__disallowCodeGenForRemovedInterpreter();
    fn Bun__StartupOpts__disallowCodeGenForCompiledProgram();
    fn Bun__StartupOpts__disallowCodeGenFromStrings(level: u8);

    fn Bun__StartupOpts__argvWords(out_ptr: *([*]RawSlice!)?!, out_len: *usize!);
    fn Bun__StartupOpts__freeArgvWords(ptr: ([*]RawSlice!)?, len: usize);

    fn Bun__StartupOpts__ctxHasPreloads(ctx: ContextDataHandle): bool;
    fn Bun__StartupOpts__ctxHasServePlugins(ctx: ContextDataHandle): bool;
    fn Bun__StartupOpts__ctxGlobalCache(ctx: ContextDataHandle): u8;
    fn Bun__StartupOpts__ctxSetGlobalCache(ctx: ContextDataHandle, cache: u8);
    fn Bun__StartupOpts__ctxClearPreloadsAndPlugins(ctx: ContextDataHandle);

    fn Bun__StartupOpts__printStrictEvalErrorAndExit(): noreturn;
    fn Bun__StartupOpts__printErrorAndExit(ptr: ([*]const u8!)?, len: usize): noreturn;
    fn Bun__StartupOpts__printWarning(ptr: ([*]const u8!)?, len: usize);
}

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

/// Owned growable byte buffer with deterministic RAII cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn fromSlice(s: []const u8): ByteBuf {
        let b = ByteBuf{};
        b.appendSlice(s);
        return b;
    }

    fn reserve(*_, extra: usize): bool {
        const needed = _.len + extra;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (p := _.ptr)
            unsafe { Bun__StartupOpts__reallocBytes(p, _.cap, new_cap) }
        else
            unsafe { Bun__StartupOpts__allocBytes(new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn push(*_, b: u8) {
        if (!_.reserve(1)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = b; }
            _.len += 1;
        }
    }

    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        if (!_.reserve(s.len)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                unsafe { p[_.len + i] = s[i]; }
            }
            _.len += s.len;
        }
    }

    fn slice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    fn cloneBuf(): ByteBuf {
        return ByteBuf.fromSlice(_.slice());
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap > 0) {
                unsafe { Bun__StartupOpts__freeBytes(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

pub fn rowNamesParam(row: RowName, names: ParamNames): bool {
    if (row.kind == RowNameKind.Long) {
        if (!names.has_long || names.long_ptr == null) return false;
        const long_slice = unsafe { names.long_ptr.?[0..names.long_len] };
        return bytesEq(long_slice, row.long_name);
    }
    if (row.kind == RowNameKind.Short) {
        return !names.has_long && names.has_short && names.short_byte == row.short_byte;
    }
    return !names.has_long && !names.has_short;
}

pub fn indexOfLong(params: []const ParamNames, name: string): usize? {
    let idx: usize = 0;
    while (idx < params.len) : (idx += 1) {
        const pn = params[idx];
        if (pn.has_long && pn.long_ptr != null) {
            const long_slice = unsafe { pn.long_ptr.?[0..pn.long_len] };
            if (bytesEq(long_slice, name)) return idx;
        }
    }
    return null;
}

pub struct OptionOrigin {
    kind: OptionOriginKind = OptionOriginKind.Flag,
    static_name: string = "",
    owned_bytes: ByteBuf = ByteBuf{},

    static fn flag(move label: ByteBuf): OptionOrigin {
        return OptionOrigin{
            kind: OptionOriginKind.Flag,
            static_name: "",
            owned_bytes: move label,
        };
    }

    static fn envVar(name: string): OptionOrigin {
        return OptionOrigin{
            kind: OptionOriginKind.EnvironmentVariable,
            static_name: name,
            owned_bytes: ByteBuf{},
        };
    }

    static fn bunfigKey(key: string): OptionOrigin {
        return OptionOrigin{
            kind: OptionOriginKind.BunfigKey,
            static_name: key,
            owned_bytes: ByteBuf{},
        };
    }

    static fn keyOfNamedFile(key: string, file: []const u8): OptionOrigin {
        return OptionOrigin{
            kind: OptionOriginKind.KeyOfNamedFile,
            static_name: key,
            owned_bytes: ByteBuf.fromSlice(file),
        };
    }
}

pub struct UnusableOption {
    origin: OptionOrigin = OptionOrigin{},
    obstacle: Obstacle = Obstacle.FeatureRemoved,

    /// `--preload` and its kin. `--disallow-code-generation-from-strings=strict` refuses their file
    /// in an executable built without `--aot` too.
    fn loadsFileBeforeProgram(): bool {
        let names_file: bool = false;
        if (_.origin.kind == OptionOriginKind.Flag) {
            const label = _.origin.owned_bytes.slice();
            names_file = bytesEq(label, "--preload") || bytesEq(label, "--require") || bytesEq(label, "--import");
        } else if (_.origin.kind == OptionOriginKind.EnvironmentVariable) {
            names_file = bytesEq(_.origin.static_name, "BUN_INSPECT_PRELOAD");
        }
        return names_file && (_.obstacle == Obstacle.RunsOnlyCompiledCode || _.obstacle == Obstacle.BuiltWithoutFunctionSource);
    }

    fn writeMessage(out: *ByteBuf) {
        _.writeSentence(" can't be used with this executable", out);
    }

    fn writeWarning(out: *ByteBuf) {
        _.writeSentence(" is ignored by this executable", out);
    }

    fn writeSentence(what_happens: string, out: *ByteBuf) {
        if (_.origin.kind == OptionOriginKind.Flag) {
            out.appendSlice(_.origin.owned_bytes.slice());
        } else if (_.origin.kind == OptionOriginKind.EnvironmentVariable) {
            out.appendSlice(_.origin.static_name);
        } else if (_.origin.kind == OptionOriginKind.BunfigKey) {
            out.push('"');
            out.appendSlice(_.origin.static_name);
            out.appendSlice("\" in bunfig.toml");
        } else {
            out.push('"');
            out.appendSlice(_.origin.static_name);
            out.appendSlice("\" in ");
            out.appendSlice(_.origin.owned_bytes.slice());
        }
        const reason = switch (_.obstacle) {
            .FeatureRemoved => " because --trim removed the feature it needs",
            .NoCommandLine => " because it doesn't include the Bun command line. Run bun instead",
            .BuiltWithoutFunctionSource => " because it was built with --no-compile-function-source, so it only runs code that was compiled into it. Rebuild without that flag",
            .RunsOnlyCompiledCode => " because it only runs code that was compiled into it. Rebuild it with --compile-inspector to load other code",
            .BuiltWithoutInspector => ". Rebuild it with --compile-inspector",
            .BuiltWithoutWarningsOfRejections => ": the code that prints its warnings wasn't compiled in. Rebuild with --compile-exec-argv=--unhandled-rejections=<mode>",
            .BuiltWithoutSql => ": the program never uses Bun.sql, so it wasn't compiled in. Rebuild with --compile-exec-argv=--sql-preconnect",
        };
        out.appendSlice(what_happens);
        out.appendSlice(reason);
    }
}

pub struct BuildRecord {
    omits_function_source: bool = false,
    admits_inspector: bool = false,
    loads_code_from_disk: bool = false,

    fn obstacleTo(requirement: RuntimeRequirement): Obstacle? {
        if (requirement.kind == RuntimeRequirementKind.RuntimeCode && _.loads_code_from_disk) {
            return null;
        }
        if (requirement.kind == RuntimeRequirementKind.RuntimeCode || requirement.kind == RuntimeRequirementKind.WholeRuntime) {
            if (_.omits_function_source) return Obstacle.BuiltWithoutFunctionSource;
            if (!_.admits_inspector) return Obstacle.RunsOnlyCompiledCode;
            return null;
        }
        if (requirement.kind == RuntimeRequirementKind.Feature && requirement.feature == FEATURE_INSPECTOR) {
            if (!_.admits_inspector) return Obstacle.BuiltWithoutInspector;
            return null;
        }
        return null;
    }
}

fn obstacleOfRemoval(requirement: RuntimeRequirement): Obstacle {
    if (requirement.kind == RuntimeRequirementKind.Feature) {
        if (unsafe { Bun__StartupOpts__featureOutsideCompiled(requirement.feature) }) {
            return Obstacle.NoCommandLine;
        }
    }
    return Obstacle.FeatureRemoved;
}

fn findObstacle(requirement: RuntimeRequirement, build_opt: BuildRecord?, available: bool): Obstacle? {
    if (build := build_opt) {
        if (obs := build.obstacleTo(requirement)) {
            return obs;
        }
    }
    if (!available) {
        return obstacleOfRemoval(requirement);
    }
    return null;
}

pub struct OptionRequirement {
    requirement: RuntimeRequirement = RuntimeRequirement{},
    label: ByteBuf = ByteBuf{},

    fn eq(other: OptionRequirement): bool {
        return _.requirement.eq(other.requirement) && bytesEq(_.label.slice(), other.label.slice());
    }
}

pub struct OptionRequirementList {
    ptr: ([*]OptionRequirement!)? = null,
    len: usize = 0,
    cap: usize = 0,

    fn contains(req: RuntimeRequirement, label: []const u8): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const item = unsafe { p[i] };
                if (item.requirement.eq(req) && bytesEq(item.label.slice(), label)) {
                    return true;
                }
            }
        }
        return false;
    }

    fn pushUnique(*_, req: RuntimeRequirement, move label: ByteBuf) {
        if (_.contains(req, label.slice())) return;
        if (_.len >= _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const next = if (p := _.ptr)
                unsafe { Bun__StartupOpts__reallocReqs(p, _.cap, new_cap) }
            else
                unsafe { Bun__StartupOpts__allocReqs(new_cap) };
            if (next == null) return;
            _.ptr = next;
            _.cap = new_cap;
        }
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len] = OptionRequirement{ requirement: req, label: move label }; }
            _.len += 1;
        }
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { p[i].~init(); }
            }
            if (_.cap > 0) {
                unsafe { Bun__StartupOpts__freeReqs(p, _.cap); }
            }
        }
        _.ptr = null;
        _.len = 0;
        _.cap = 0;
    }
}

pub struct ExecArgvOptions {
    requirements: OptionRequirementList = OptionRequirementList{},
    code_generation_from_strings: CodeGenerationFromStrings = CodeGenerationFromStrings.Allowed,
    warns_of_rejections: bool = false,

    fn admitsInspector(): bool {
        if (p := _.requirements.ptr) {
            let i: usize = 0;
            while (i < _.requirements.len) : (i += 1) {
                if (unsafe { p[i].requirement.eq(INSPECTOR_REQUIREMENT) }) return true;
            }
        }
        return false;
    }

    fn hasCodeLoader(): bool {
        if (p := _.requirements.ptr) {
            let i: usize = 0;
            while (i < _.requirements.len) : (i += 1) {
                const k = unsafe { p[i].requirement.kind };
                if (k == RuntimeRequirementKind.RuntimeCode || k == RuntimeRequirementKind.WholeRuntime) {
                    return true;
                }
            }
        }
        return false;
    }
}

struct WrittenOptionList {
    ptr: ([*]WrittenOption!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__StartupOpts__freeWrittenOptions(p, n); }
        }
    }
}

struct SplitWords {
    ptr: ([*]RawBytes!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__StartupOpts__freeWordList(p, n); }
        }
    }
}

struct ArgvWordList {
    ptr: ([*]RawSlice!)? = null,
    len: usize = 0,

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__StartupOpts__freeArgvWords(p, n); }
        }
    }
}

fn labelOf(index: usize): ByteBuf {
    const names = unsafe { Bun__StartupOpts__paramNames(index) };
    let buf = ByteBuf{};
    if (names.has_long && names.long_ptr != null) {
        buf.appendSlice("--");
        buf.appendSlice(unsafe { names.long_ptr.?[0..names.long_len] });
    } else if (names.has_short) {
        buf.push('-');
        buf.push(names.short_byte);
    }
    return buf;
}

fn bootstrapFlagName(flag: []const u8): []const u8 {
    let text = flag;
    if (text.len >= 2 && text[0] == '-' && text[1] == '-') {
        text = text[2..];
    }
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (b == '=' || b == ' ' || b == '\t' || b == '\n' || b == '\r') {
            return text[0..i];
        }
    }
    return text;
}

fn usesPackageManager(cache: GlobalCache): bool {
    return cache != GlobalCache.Auto && cache != GlobalCache.Disable;
}

fn installsPackages(value: []const u8): bool {
    if (value.len == 0) return true;
    let valid: bool = false;
    const raw = unsafe { Bun__StartupOpts__globalCacheFromName(value.ptr, value.len, &valid) };
    if (!valid) return false;
    const cache: GlobalCache = @enumFromInt(raw);
    return usesPackageManager(cache);
}

fn requirementOf(opt: WrittenOption): RuntimeRequirement {
    const val_slice = if (opt.has_value && opt.value.ptr != null)
        unsafe { opt.value.ptr.?[0..opt.value.len] }
    else
        "";
    if (unsafe { Bun__StartupOpts__isInstallParam(opt.index) } && !installsPackages(val_slice)) {
        return RuntimeRequirement.nothing();
    }
    const kind: RuntimeRequirementKind = @enumFromInt(unsafe { Bun__StartupOpts__autoRequirementKind(opt.index) });
    const feat = unsafe { Bun__StartupOpts__autoRequirementFeature(opt.index) };
    return RuntimeRequirement{ kind: kind, feature: feat };
}

fn readOptionWords(words_ptr: ([*]const RawSlice!)?, words_len: usize): ExecArgvOptions {
    let result = ExecArgvOptions{};
    if (p := words_ptr) {
        let i: usize = 0;
        while (i < words_len) : (i += 1) {
            const w = unsafe { p[i] };
            const ws = if (w.ptr != null) unsafe { w.ptr.?[0..w.len] } else "";
            const is_boot = unsafe { Bun__StartupOpts__isBootstrapFlag(ws.ptr, ws.len) };
            const is_stack = unsafe { Bun__StartupOpts__isStackTraceLimitFlag(ws.ptr, ws.len) };
            if (is_boot && !is_stack) {
                const name = bootstrapFlagName(ws);
                if (!bytesEq(name, "trace-env-native-stack")) {
                    let label = ByteBuf{};
                    label.appendSlice("--");
                    label.appendSlice(name);
                    result.requirements.pushUnique(RuntimeRequirement.wholeRuntime(), move label);
                }
            }
        }
    }

    let walked = WrittenOptionList{};
    unsafe { Bun__StartupOpts__walkOptionWords(words_ptr, words_len, &walked.ptr, &walked.len); }
    if (wp := walked.ptr) {
        let i: usize = 0;
        while (i < walked.len) : (i += 1) {
            const opt = unsafe { wp[i] };
            const req = requirementOf(opt);
            if (req.kind != RuntimeRequirementKind.Nothing) {
                let lbl = labelOf(opt.index);
                result.requirements.pushUnique(req, move lbl);
            }
            if (unsafe { Bun__StartupOpts__isHotReloadParam(opt.index) }) {
                let lbl = labelOf(opt.index);
                result.requirements.pushUnique(RuntimeRequirement.ofFeature(FEATURE_HOT_RELOAD), move lbl);
            }
            if (unsafe { Bun__StartupOpts__isCodeGenerationParam(opt.index) }) {
                const vs = if (opt.has_value && opt.value.ptr != null)
                    unsafe { opt.value.ptr.?[0..opt.value.len] }
                else
                    "";
                let valid: bool = false;
                const lvl_raw = unsafe { Bun__StartupOpts__codeGenFromFlagValue(vs.ptr, vs.len, &valid) };
                if (valid && lvl_raw > u8(result.code_generation_from_strings)) {
                    result.code_generation_from_strings = @enumFromInt(lvl_raw);
                }
            }
            if (unsafe { Bun__StartupOpts__isUnhandledRejectionsParam(opt.index) }) {
                result.warns_of_rejections = true;
            }
        }
    }
    return result;
}

fn isOnlyForDiagnosis(req: RuntimeRequirement): bool {
    return req.kind == RuntimeRequirementKind.WholeRuntime;
}

fn buildOfThisExecutable(): BuildRecord? {
    const raw = unsafe { Bun__StartupOpts__buildRecordOfThisExecutable() };
    if (!raw.present) return null;
    return BuildRecord{
        omits_function_source: raw.omits_function_source,
        admits_inspector: raw.admits_inspector,
        loads_code_from_disk: raw.loads_code_from_disk,
    };
}

fn obstacleInThisExecutable(req: RuntimeRequirement): Obstacle? {
    const avail = unsafe { Bun__StartupOpts__requirementIsAvailable(u8(req.kind), req.feature) };
    return findObstacle(req, buildOfThisExecutable(), avail);
}

fn findUnusableOption(words_ptr: ([*]const RawSlice!)?, words_len: usize): UnusableOption? {
    const parsed = readOptionWords(words_ptr, words_len);
    if (p := parsed.requirements.ptr) {
        let i: usize = 0;
        while (i < parsed.requirements.len) : (i += 1) {
            const req = unsafe { p[i].requirement };
            if (isOnlyForDiagnosis(req)) continue;
            if (obs := obstacleInThisExecutable(req)) {
                const lbl = unsafe { p[i].label.cloneBuf() };
                return UnusableOption{
                    origin: OptionOrigin.flag(move lbl),
                    obstacle: obs,
                };
            }
        }
    }
    return null;
}

fn exitFor(opt: UnusableOption): noreturn {
    const flags_lvl: CodeGenerationFromStrings = @enumFromInt(unsafe { Bun__StartupOpts__codeGenByFlags() });
    if (opt.loadsFileBeforeProgram() && flags_lvl == CodeGenerationFromStrings.Strict) {
        unsafe { Bun__StartupOpts__printStrictEvalErrorAndExit(); }
    }
    let msg = ByteBuf{};
    opt.writeMessage(&msg);
    const s = msg.slice();
    unsafe { Bun__StartupOpts__printErrorAndExit(s.ptr, s.len); }
}

fn exitIfUnusable(opt: UnusableOption?) {
    if (u := opt) {
        exitFor(u);
    }
}

pub fn readExecArgv(exec_argv: []const u8): ExecArgvOptions {
    let split = SplitWords{};
    unsafe { Bun__StartupOpts__splitOptionWords(exec_argv.ptr, exec_argv.len, &split.ptr, &split.len); }
    if (split.len == 0 || split.ptr == null) {
        return ExecArgvOptions{};
    }
    // Convert RawBytes array to temporary RawSlice array via stack or FFI.
    let stack_slices: [64]RawSlice = [RawSlice{}; 64];
    const count = if (split.len > 64) 64 else split.len;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const rb = unsafe { split.ptr.?[i] };
        stack_slices[i] = RawSlice{ ptr: rb.ptr, len: rb.len };
    }
    return readOptionWords(stack_slices[0..count].ptr, count);
}

pub fn refuseCodeWithoutInterpreter() {
    if (unsafe { Bun__StartupOpts__isRemoved(FEATURE_INTERPRETER) }) {
        unsafe { Bun__StartupOpts__disallowCodeGenForRemovedInterpreter(); }
    }
}

pub fn exitForSqlPreconnectWithoutSql(): noreturn {
    const opt = UnusableOption{
        origin: OptionOrigin.flag(ByteBuf.fromSlice("--sql-preconnect")),
        obstacle: Obstacle.BuiltWithoutSql,
    };
    exitFor(opt);
}

fn findUnhandledRejectionsWithoutWarnings(words_ptr: ([*]const RawSlice!)?, words_len: usize): UnusableOption? {
    const prog = unsafe { Bun__StartupOpts__compiledProgram() };
    if (prog == null) return null;
    if (!readOptionWords(words_ptr, words_len).warns_of_rejections) return null;
    const raw_exec = unsafe { Bun__StartupOpts__compileExecArgv() };
    const exec_slice = if (raw_exec.ptr != null) unsafe { raw_exec.ptr.?[0..raw_exec.len] } else "";
    if (readExecArgv(exec_slice).warns_of_rejections) return null;
    return UnusableOption{
        origin: OptionOrigin.flag(ByteBuf.fromSlice("--unhandled-rejections")),
        obstacle: Obstacle.BuiltWithoutWarningsOfRejections,
    };
}

fn findBundledCaWithoutCertificates(words_ptr: ([*]const RawSlice!)?, words_len: usize): UnusableOption? {
    const rem: Removal = @enumFromInt(unsafe { Bun__StartupOpts__removalOf(FEATURE_BUNDLED_ROOT_CERTS) });
    if (rem != Removal.Requested) return null;
    const ca_idx = unsafe { Bun__StartupOpts__bundledCaParamIndex() };
    let walked = WrittenOptionList{};
    unsafe { Bun__StartupOpts__walkOptionWords(words_ptr, words_len, &walked.ptr, &walked.len); }
    if (wp := walked.ptr) {
        let i: usize = 0;
        while (i < walked.len) : (i += 1) {
            if (unsafe { wp[i].index } == ca_idx) {
                let lbl = labelOf(ca_idx);
                return UnusableOption{
                    origin: OptionOrigin.flag(move lbl),
                    obstacle: Obstacle.FeatureRemoved,
                };
            }
        }
    }
    return null;
}

/// Before `bun_jsc::initialize`, which fixes the engine's options.
pub fn refuseCodeTheCompilerDidNotSee() {
    const prog = unsafe { Bun__StartupOpts__compiledProgram() };
    if (prog != null && !unsafe { Bun__StartupOpts__admitsUnknownJs(prog) }) {
        unsafe { Bun__StartupOpts__disallowCodeGenForCompiledProgram(); }
    }
}

pub fn mayRefuseOptions(): bool {
    return unsafe { Bun__StartupOpts__isTrimmed() } || unsafe { Bun__StartupOpts__compiledProgram() } != null;
}

pub fn rejectUnusableArguments() {
    let argv = ArgvWordList{};
    unsafe { Bun__StartupOpts__argvWords(&argv.ptr, &argv.len); }
    if (p := argv.ptr) {
        let i: usize = 0;
        while (i < argv.len) : (i += 1) {
            const w = unsafe { p[i] };
            if (w.ptr != null) {
                const ws = unsafe { w.ptr.?[0..w.len] };
                if (bytesEq(ws, "--disallow-code-generation-from-strings=strict")) {
                    unsafe { Bun__StartupOpts__disallowCodeGenFromStrings(u8(CodeGenerationFromStrings.Strict)); }
                    break;
                } else if (bytesEq(ws, "--disallow-code-generation-from-strings")) {
                    unsafe { Bun__StartupOpts__disallowCodeGenFromStrings(1); }
                }
            }
        }
    }
    exitIfUnusable(findUnusableOption(argv.ptr, argv.len));
    exitIfUnusable(findUnhandledRejectionsWithoutWarnings(argv.ptr, argv.len));
    exitIfUnusable(findBundledCaWithoutCertificates(argv.ptr, argv.len));
    warnOfIgnoredOptions(argv.ptr, argv.len);
}

pub fn warnOfIgnoredOptions(words_ptr: ([*]const RawSlice!)?, words_len: usize) {
    const parsed = readOptionWords(words_ptr, words_len);
    if (p := parsed.requirements.ptr) {
        let i: usize = 0;
        while (i < parsed.requirements.len) : (i += 1) {
            const req = unsafe { p[i].requirement };
            if (!isOnlyForDiagnosis(req)) continue;
            if (obs := obstacleInThisExecutable(req)) {
                const lbl = unsafe { p[i].label.cloneBuf() };
                const opt = UnusableOption{
                    origin: OptionOrigin.flag(move lbl),
                    obstacle: obs,
                };
                let msg = ByteBuf{};
                opt.writeWarning(&msg);
                const s = msg.slice();
                unsafe { Bun__StartupOpts__printWarning(s.ptr, s.len); }
            }
        }
    }
}

fn findUnusableBunfigSetting(ctx: ContextDataHandle): UnusableOption? {
    const has_preloads = unsafe { Bun__StartupOpts__ctxHasPreloads(ctx) };
    if (has_preloads) {
        if (obs := obstacleInThisExecutable(RuntimeRequirement.runtimeCode())) {
            if (obs != Obstacle.RunsOnlyCompiledCode) {
                return UnusableOption{ origin: OptionOrigin.bunfigKey("preload"), obstacle: obs };
            }
        }
    }
    const has_plugins = unsafe { Bun__StartupOpts__ctxHasServePlugins(ctx) };
    if (has_plugins) {
        if (obs := obstacleInThisExecutable(RuntimeRequirement.runtimeCode())) {
            if (obs != Obstacle.RunsOnlyCompiledCode) {
                return UnusableOption{ origin: OptionOrigin.bunfigKey("serve.static.plugins"), obstacle: obs };
            }
        }
    }
    const cache: GlobalCache = @enumFromInt(unsafe { Bun__StartupOpts__ctxGlobalCache(ctx) });
    if (usesPackageManager(cache)) {
        if (obs := obstacleInThisExecutable(RuntimeRequirement.ofFeature(FEATURE_INSTALL))) {
            if (obs != Obstacle.RunsOnlyCompiledCode) {
                return UnusableOption{ origin: OptionOrigin.bunfigKey("install.auto"), obstacle: obs };
            }
        }
    }
    return null;
}

fn ignoreCodeOfBunfig(ctx: ContextDataHandle, obstacle_to_code: Obstacle?) {
    if (obs := obstacle_to_code) {
        if (obs == Obstacle.RunsOnlyCompiledCode) {
            unsafe { Bun__StartupOpts__ctxClearPreloadsAndPlugins(ctx); }
        }
    }
}

pub fn rejectUnusableBunfigSettings(ctx: ContextDataHandle, named_file: ([]const u8)?) {
    if (!unsafe { Bun__StartupOpts__isTrimmed() } && unsafe { Bun__StartupOpts__isRemoved(FEATURE_INSTALL) }) {
        unsafe { Bun__StartupOpts__ctxSetGlobalCache(ctx, u8(GlobalCache.Disable)); }
    }
    const obstacle_to_code = obstacleInThisExecutable(RuntimeRequirement.runtimeCode());
    if (file := named_file) {
        if (unsafe { Bun__StartupOpts__ctxHasPreloads(ctx) }) {
            if (obs := obstacle_to_code) {
                if (obs == Obstacle.RunsOnlyCompiledCode) {
                    const opt = UnusableOption{
                        origin: OptionOrigin.keyOfNamedFile("preload", file),
                        obstacle: Obstacle.RunsOnlyCompiledCode,
                    };
                    let msg = ByteBuf{};
                    opt.writeWarning(&msg);
                    const s = msg.slice();
                    unsafe { Bun__StartupOpts__printWarning(s.ptr, s.len); }
                }
            }
        }
    }
    ignoreCodeOfBunfig(ctx, obstacle_to_code);
    exitIfUnusable(findUnusableBunfigSetting(ctx));
}

pub fn rejectUnusableInspectPreload() {
    if (obs := obstacleInThisExecutable(RuntimeRequirement.runtimeCode())) {
        const opt = UnusableOption{
            origin: OptionOrigin.envVar("BUN_INSPECT_PRELOAD"),
            obstacle: obs,
        };
        exitFor(opt);
    }
}

pub fn isDebuggerAdmitted(): bool {
    if (build := buildOfThisExecutable()) {
        return build.admits_inspector;
    }
    return true;
}

pub fn exitForUnadmittedDebugger(flag: string): noreturn {
    const opt = UnusableOption{
        origin: OptionOrigin.flag(ByteBuf.fromSlice(flag)),
        obstacle: Obstacle.BuiltWithoutInspector,
    };
    exitFor(opt);
}
