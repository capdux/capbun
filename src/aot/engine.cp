// Source: bun-v1.5.0 src/aot/engine.rs | Eco: decouple

import shared from "./engine/shared.cp";
import records_mod from "./engine/records.cp";
import used_features_mod from "./engine/used_features.cp";
import gen from "./interface/generated.cp";
import limit_values_mod from "./statistics/limit_values.cp";
import aot_opts from "../options_types/aot_options.cp";

pub const Position = records_mod.Position;
pub const positionOf = records_mod.positionOf;
pub const builtinOf = records_mod.builtinOf;
pub const featureOf = records_mod.featureOf;
pub const usedFeatures = used_features_mod.usedFeatures;
pub const EngineModuleId = shared.EngineModuleId;
pub const ExecutableIdentity = shared.ExecutableIdentity;
pub const RegExpLiteralCreation = shared.RegExpLiteralCreation;
pub const RejectedOptionWord = shared.RejectedOptionWord;
pub const StoredStrings = shared.StoredStrings;
pub const StoredStringsForm = shared.StoredStringsForm;
pub const TargetImageForm = shared.TargetImageForm;
pub const classifyRegExpLiteral = shared.classifyRegExpLiteral;
pub const describeDifferenceOfRuntime = shared.describeDifferenceOfRuntime;
pub const describeRegExpConstructionError = shared.describeRegExpConstructionError;
pub const describeRegExpSyntaxError = shared.describeRegExpSyntaxError;
pub const hasCompiler = shared.hasCompiler;
pub const imageAlignment = shared.imageAlignment;
pub const readStoredStrings = shared.readStoredStrings;
pub const relocateImage = shared.relocateImage;
pub const LimitValues = limit_values_mod.LimitValues;
pub const Architecture = limit_values_mod.Architecture;
pub const AotOptions = aot_opts.AotOptions;
pub const ExplainSet = aot_opts.ExplainSet;
pub const TextRange = gen.TextRange;

pub const RESULT_SECTION_COUNT: usize = 27;

pub enum ResultSection: u32 {
    Image = 0,
    Text = 1,
    UserDiagnostics = 2,
    InternalErrors = 3,
    EntryModuleIds = 4,
    UnseenCode = 5,
    BuiltinsUsed = 6,
    FeaturesUsed = 7,
    LocalesUsed = 8,
    WorkerEntries = 9,
    Accesses = 10,
    AccessCounts = 11,
    TypeTests = 12,
    AllocationRemarks = 13,
    Statistics = 14,
    Symbols = 15,
    ObfuscatedSites = 16,
    MissingLibraryFunctions = 17,
    WorkerStartsWithoutName = 18,
    BytesByForm = 19,
    BytesByModule = 20,
    FunctionNames = 21,
    LayoutNames = 22,
    WorkerStartsFromURLs = 23,
    MissingLibraryModules = 24,
    InlinedStrings = 25,
    TypeOrigins = 26,
}

pub enum CompileAction: u32 {
    Compile = 0,
    VerifyOnly = 1,
    CheckOnly = 2,
}

pub enum WireArchitecture: u32 {
    ARM64 = 0,
    X86_64 = 1,

    fn toLimitArchitecture(): Architecture {
        return switch (_) {
            .ARM64 => .ARM64,
            .X86_64 => .X86_64,
        };
    }
}

pub enum ReferenceWidth: u32 {
    Wide = 0,
    Narrow = 1,
}

pub enum ImageForm: u32 {
    Absolute = 0,
    PositionIndependent = 1,
}

pub const REPORT_FLOW: u32 = 1 << 0;
pub const REPORT_SYMBOLS: u32 = 1 << 1;
pub const REPORT_ALLOCATIONS: u32 = 1 << 2;
pub const REPORT_ACCESS_COUNTS: u32 = 1 << 3;
pub const REPORT_USES: u32 = 1 << 4;
pub const REPORT_INLINED_STRINGS: u32 = 1 << 5;

pub const ADMITTED_INSPECTOR: u32 = 1 << 0;
pub const ADMITTED_REPLACED_BUILTINS: u32 = 1 << 1;

pub const EXCLUDED_EVALUATED_TEXT: u32 = 1 << 0;
pub const EXCLUDED_FUNCTION_SOURCE: u32 = 1 << 1;
pub const EXCLUDED_CODE_OUTSIDE_IMAGE: u32 = 1 << 2;
pub const EXCLUDED_HOST_EVALUATED_TEXT: u32 = 1 << 3;
pub const EXCLUDED_FOREIGN_CALLS: u32 = 1 << 4;
pub const EXCLUDED_FOREIGN_CALLS_OF_UNSEEN_CODE: u32 = 1 << 5;
pub const EXCLUDED_LIBRARY_TEXT: u32 = 1 << 6;
pub const EXCLUDED_FEATURES_NAMED_AT_RUN_TIME: u32 = 1 << 7;
pub const EXCLUDED_UNLISTED_GLOBALS: u32 = 1 << 8;

pub const OUTPUT_OBFUSCATE: u32 = 1 << 0;
pub const OUTPUT_RUNS_IN_SEVERAL_REALMS: u32 = 1 << 1;
pub const OUTPUT_KEEPS_FUNCTION_NAMES: u32 = 1 << 2;
pub const OUTPUT_RECORDS_ORDER: u32 = 1 << 3;

@c
pub struct TargetOptions {
    features: u64 = 0,
    features_retained_by_name: [8]u64 = [0, 0, 0, 0, 0, 0, 0, 0],
    architecture: WireArchitecture = .X86_64,
    reference_width: ReferenceWidth = .Narrow,
    image_form: ImageForm = .PositionIndependent,
    reserved: u32 = 0,
}

@c
pub struct CompileOptions {
    target: TargetOptions = TargetOptions{},
    size_class_progression: f64 = 0,
    removed_features: [8]u64 = [0, 0, 0, 0, 0, 0, 0, 0],
    executable_identity: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    size: u32 = 0,
    action: CompileAction = .Compile,
    checks: u32 = 0,
    reports: u32 = 0,
    testing: u64 = 0,
    injected_faults: u64 = 0,
    thread_count: u32 = 1,
    admitted_code: u32 = 0,
    output: u32 = 0,
    excluded_code: u32 = 0,
    understated_effects: u32 = 0,
    shuffle_seed: u32 = 0,
    speculation_failure_period: u32 = 0,
    forced_walk_mode: u32 = 0,
    forced_walk_mode_period: u32 = 0,
    loop_visit_abort_period: u32 = 0,
    loop_visit_abort_phase: u32 = 0,
    misstated_fact: u32 = 0,
}

comptime {
    std.debug.assert(@sizeOf(TargetOptions) == 88);
    std.debug.assert(@alignOf(TargetOptions) == 8);
    std.debug.assert(@offsetOf(TargetOptions, "features") == 0);
    std.debug.assert(@offsetOf(TargetOptions, "features_retained_by_name") == 8);
    std.debug.assert(@offsetOf(TargetOptions, "architecture") == 72);
    std.debug.assert(@offsetOf(TargetOptions, "reference_width") == 76);
    std.debug.assert(@offsetOf(TargetOptions, "image_form") == 80);
    std.debug.assert(@offsetOf(TargetOptions, "reserved") == 84);

    std.debug.assert(@sizeOf(CompileOptions) == 256);
    std.debug.assert(@alignOf(CompileOptions) == 8);
    std.debug.assert(@offsetOf(CompileOptions, "target") == 0);
    std.debug.assert(@offsetOf(CompileOptions, "size_class_progression") == 88);
    std.debug.assert(@offsetOf(CompileOptions, "removed_features") == 96);
    std.debug.assert(@offsetOf(CompileOptions, "executable_identity") == 160);
    std.debug.assert(@offsetOf(CompileOptions, "size") == 176);
    std.debug.assert(@offsetOf(CompileOptions, "action") == 180);
    std.debug.assert(@offsetOf(CompileOptions, "checks") == 184);
    std.debug.assert(@offsetOf(CompileOptions, "reports") == 188);
    std.debug.assert(@offsetOf(CompileOptions, "testing") == 192);
    std.debug.assert(@offsetOf(CompileOptions, "injected_faults") == 200);
    std.debug.assert(@offsetOf(CompileOptions, "thread_count") == 208);
    std.debug.assert(@offsetOf(CompileOptions, "admitted_code") == 212);
    std.debug.assert(@offsetOf(CompileOptions, "output") == 216);
    std.debug.assert(@offsetOf(CompileOptions, "excluded_code") == 220);
    std.debug.assert(@offsetOf(CompileOptions, "understated_effects") == 224);
    std.debug.assert(@offsetOf(CompileOptions, "shuffle_seed") == 228);
    std.debug.assert(@offsetOf(CompileOptions, "speculation_failure_period") == 232);
    std.debug.assert(@offsetOf(CompileOptions, "forced_walk_mode") == 236);
    std.debug.assert(@offsetOf(CompileOptions, "forced_walk_mode_period") == 240);
    std.debug.assert(@offsetOf(CompileOptions, "loop_visit_abort_period") == 244);
    std.debug.assert(@offsetOf(CompileOptions, "loop_visit_abort_phase") == 248);
    std.debug.assert(@offsetOf(CompileOptions, "misstated_fact") == 252);
}

@c
pub struct BunAOTBytes {
    ptr: ([*]const u8)? = null,
    len: usize = 0,

    static fn fromSlice(bytes: []const u8): BunAOTBytes {
        if (bytes.len == 0) return BunAOTBytes{ ptr: null, len: 0 };
        return BunAOTBytes{ ptr: bytes.ptr, len: bytes.len };
    }

    fn asBytes(): []const u8 {
        if (_.len == 0) return "";
        const p = _.ptr ?? return "";
        return unsafe { p[0.._.len] };
    }
}

@c
pub struct HostThreadPool {
    schedule: *const fn (*const fn (*!) callconv(.c) void, *!) callconv(.c) void,
}

pub @c {
    fn Bun__AOT__initializeOptions(options: *CompileOptions!);
    fn Bun__AOT__applyOptionWord(
        options: *CompileOptions!,
        word: BunAOTBytes,
        message: ([*]u8)?,
        capacity: usize,
    ): usize;
    fn Bun__AOT__compile(
        program: BunAOTBytes,
        external_bodies: *!?,
        release_program: *const fn (*!) callconv(.c) void,
        release_bytes_of_program: *const fn (*!) callconv(.c) void,
        program_owner: *!,
        options: *const CompileOptions!,
        thread_pool: *const HostThreadPool!,
        function_source_size: *const fn (*const void!, u32) callconv(.c) usize,
        copy_function_source: *const fn (*const void!, u32, [*]u8!) callconv(.c) void,
        view_function_source: *const fn (*const void!, u32) callconv(.c) ([*]const u8)?,
        release_function_sources: *const fn (*!) callconv(.c) void,
        function_source_owner: *!,
        order_file: BunAOTBytes,
    ): *!?;
    fn Bun__AOT__resultSection(result: *const void!, section: u32): BunAOTBytes;
    fn Bun__AOT__freeResult(result: *!);
}

pub struct EngineRequest {
    options: *const AotOptions!,
    identity: ExecutableIdentity,
    image_form: TargetImageForm?,
    thread_count: usize,
    lists_inlined_strings: bool,
}

fn defaultRecord(): CompileOptions {
    let record = CompileOptions{};
    unsafe { Bun__AOT__initializeOptions(&record); }
    return record;
}

fn applyOptionWord(
    allocator: std.mem.Allocator,
    record: *CompileOptions,
    word: []const u8,
): RejectedOptionWord? {
    let sentence = std.array_list.Managed(u8).init(allocator);
    while (true) {
        const ptr: ([*]u8)? = if (sentence.items.len > 0) sentence.items.ptr else null;
        const length = unsafe {
            Bun__AOT__applyOptionWord(
                record,
                BunAOTBytes.fromSlice(word),
                ptr,
                sentence.items.len,
            )
        };
        if (length == 0) {
            sentence.deinit();
            return null;
        }
        if (length == sentence.items.len) {
            let word_copy = std.array_list.Managed(u8).init(allocator);
            word_copy.appendSlice(word) catch {};
            return RejectedOptionWord{ word: move word_copy, sentence: move sentence };
        } else {
            sentence.resize(length) catch {
                sentence.deinit();
                return null;
            };
        }
    }
}

fn reportsOf(options: *const AotOptions!): u32 {
    let reports: u32 = 0;
    if (unsafe { options.emits_symbols }) {
        reports |= REPORT_SYMBOLS;
    }
    return reports;
}

fn fillRecord(record: *CompileOptions, request: EngineRequest) {
    const opts = request.options;
    record.executable_identity = request.identity.bytes;
    if (form := request.image_form) {
        switch (form) {
            .Absolute => record.target.image_form = .Absolute,
            .PositionIndependent => record.target.image_form = .PositionIndependent,
        }
    }
    record.target.reference_width = if (unsafe { opts.heap } == .Huge) .Wide else .Narrow;
    record.reports = reportsOf(opts);
    record.excluded_code |= EXCLUDED_UNLISTED_GLOBALS;
    if (request.lists_inlined_strings) {
        record.reports |= REPORT_INLINED_STRINGS;
    }
    record.thread_count = if (request.thread_count > std.math.maxInt(u32))
        std.math.maxInt(u32)
    else
        u32(request.thread_count);
    if (unsafe { opts.admits_inspector }) record.admitted_code |= ADMITTED_INSPECTOR;
    if (unsafe { opts.runs_tests }) record.admitted_code |= ADMITTED_REPLACED_BUILTINS;
    if (!unsafe { opts.omits_builtin_modules }) record.excluded_code |= EXCLUDED_LIBRARY_TEXT;
    if (!unsafe { opts.embeds_function_source }) record.excluded_code |= EXCLUDED_FUNCTION_SOURCE;
    if (!unsafe { opts.loads_code_from_disk }) record.excluded_code |= EXCLUDED_CODE_OUTSIDE_IMAGE;
    if (unsafe { opts.obfuscates }) record.output |= OUTPUT_OBFUSCATE;
    if (unsafe { opts.keeps_names }) record.output |= OUTPUT_KEEPS_FUNCTION_NAMES;
    if (unsafe { opts.records_order }) record.output |= OUTPUT_RECORDS_ORDER;
    if (unsafe { opts.runs_in_several_realms }) record.output |= OUTPUT_RUNS_IN_SEVERAL_REALMS;
    if (unsafe { opts.omits_foreign_calls }) {
        record.excluded_code |= EXCLUDED_FOREIGN_CALLS;
    }
}

pub fn fillFeatureBits(bits: *[8]u64, feature_indices: []const u16) {
    for (idx_val of feature_indices) {
        const index = usize(idx_val);
        if (index < 512) {
            const shift: u6 = @intCast(index % 64);
            bits[index / 64] |= (@as(u64, 1) << shift);
        }
    }
}

pub struct EngineOptions {
    record: CompileOptions,

    static fn create(
        allocator: std.mem.Allocator,
        request: EngineRequest,
    ): EngineOptions! {
        let record = defaultRecord();
        fillRecord(&record, request);
        const words = unsafe { request.options.option_words.items };
        for (word of words) {
            if (rejected := applyOptionWord(allocator, &record, word.items)) {
                let r = rejected;
                r.~init();
                return error.RejectedOptionWord;
            }
        }
        return EngineOptions{ record: record };
    }

    fn limitThreads(*_, count: usize) {
        const capped: u32 = if (count > std.math.maxInt(u32)) std.math.maxInt(u32) else u32(count);
        if (capped < _.record.thread_count) _.record.thread_count = capped;
    }

    fn checkOnly(*_) {
        _.record.action = .CheckOnly;
    }

    fn refuseCodeOutsideImage(*_) {
        _.record.excluded_code |= EXCLUDED_CODE_OUTSIDE_IMAGE;
    }

    /// The record as the engine gets it, with thread_count zeroed for deterministic output.
    fn recordBytes(allocator: std.mem.Allocator): std.array_list.Managed(u8)! {
        let copy = _.record;
        copy.thread_count = 0;
        let out = std.array_list.Managed(u8).init(allocator);
        const raw = std.mem.asBytes(&copy);
        out.appendSlice(raw)?;
        return move out;
    }

    fn makesImage(): bool {
        return _.record.action == .Compile;
    }

    fn limitValues(): LimitValues {
        return LimitValues.forTarget(_.record.target.architecture.toLimitArchitecture());
    }
}

pub fn checkOptionWord(
    allocator: std.mem.Allocator,
    earlier_words: []const []const u8,
    word: []const u8,
): RejectedOptionWord? {
    let record = defaultRecord();
    for (earlier of earlier_words) {
        if (rejected := applyOptionWord(allocator, &record, earlier)) return rejected;
    }
    return applyOptionWord(allocator, &record, word);
}

pub struct ImageMutPair {
    image: ([]u8)?,
    symbols: []const u8,
}

pub struct EngineResult {
    raw_handle: *!?,
    sections: [27]BunAOTBytes,

    static fn fromHandle(handle: *!): EngineResult {
        let secs: [27]BunAOTBytes = undefined;
        let i: u32 = 0;
        while (i < 27) : (i += 1) {
            secs[usize(i)] = unsafe { Bun__AOT__resultSection(handle, i) };
        }
        return EngineResult{ raw_handle: handle, sections: secs };
    }

    static fn empty(): EngineResult {
        let secs: [27]BunAOTBytes = undefined;
        let i: usize = 0;
        while (i < 27) : (i += 1) {
            secs[i] = BunAOTBytes{};
        }
        return EngineResult{ raw_handle: null, sections: secs };
    }

    ~init() {
        if (h := _.raw_handle) {
            unsafe { Bun__AOT__freeResult(h); }
            _.raw_handle = null;
        }
    }

    fn sectionBytes(section: ResultSection): []const u8 {
        return _.sections[@intFromEnum(section)].asBytes();
    }

    fn image(): ([]const u8)? {
        const img = _.sectionBytes(.Image);
        return if (img.len > 0) img else null;
    }

    fn imageMutAndSymbols(*_): ImageMutPair {
        const sec = _.sections[@intFromEnum(ResultSection.Image)];
        let img: ([]u8)? = null;
        if (sec.len > 0) {
            if (p := sec.ptr) {
                const mut_ptr: [*]u8! = unsafe { @constCast(p) };
                img = unsafe { mut_ptr[0..sec.len] };
            }
        }
        return ImageMutPair{ image: img, symbols: _.symbols() };
    }

    fn text(range: TextRange): []const u8 {
        const all = _.sectionBytes(.Text);
        const start = usize(range.offset);
        const end = start + usize(range.length);
        if (end > all.len) return "";
        return all[start..end];
    }

    fn symbols(): []const u8 {
        return _.sectionBytes(.Symbols);
    }

    fn entryModuleIdsRaw(): []const u32 {
        const raw = _.sectionBytes(.EntryModuleIds);
        if (raw.len < @sizeOf(u32)) return [];
        const ptr: [*]const u32! = unsafe { @ptrCast(@alignCast(raw.ptr)) };
        return unsafe { ptr[0..(raw.len / @sizeOf(u32))] };
    }

    fn statistics(): []const u64 {
        const raw = _.sectionBytes(.Statistics);
        if (raw.len < @sizeOf(u64)) return [];
        const ptr: [*]const u64! = unsafe { @ptrCast(@alignCast(raw.ptr)) };
        return unsafe { ptr[0..(raw.len / @sizeOf(u64))] };
    }

    fn userDiagnosticsBytes(): []const u8 { return _.sectionBytes(.UserDiagnostics); }
    fn internalErrorsBytes(): []const u8 { return _.sectionBytes(.InternalErrors); }
    fn unseenCodeBytes(): []const u8 { return _.sectionBytes(.UnseenCode); }
    fn builtinsUsedBytes(): []const u8 { return _.sectionBytes(.BuiltinsUsed); }
    fn featuresUsedBytes(): []const u8 { return _.sectionBytes(.FeaturesUsed); }
    fn localesUsedBytes(): []const u8 { return _.sectionBytes(.LocalesUsed); }
    fn workerEntriesBytes(): []const u8 { return _.sectionBytes(.WorkerEntries); }
    fn workerStartsWithoutNameBytes(): []const u8 { return _.sectionBytes(.WorkerStartsWithoutName); }
    fn workerStartsFromUrlsBytes(): []const u8 { return _.sectionBytes(.WorkerStartsFromURLs); }
    fn missingLibraryFunctionsBytes(): []const u8 { return _.sectionBytes(.MissingLibraryFunctions); }
    fn missingLibraryModulesBytes(): []const u8 { return _.sectionBytes(.MissingLibraryModules); }
    fn obfuscatedSitesBytes(): []const u8 { return _.sectionBytes(.ObfuscatedSites); }
    fn bytesByModuleBytes(): []const u8 { return _.sectionBytes(.BytesByModule); }
    fn accessesBytes(): []const u8 { return _.sectionBytes(.Accesses); }
    fn typeOriginsBytes(): []const u8 { return _.sectionBytes(.TypeOrigins); }
    fn accessCountsBytes(): []const u8 { return _.sectionBytes(.AccessCounts); }
    fn typeTestsBytes(): []const u8 { return _.sectionBytes(.TypeTests); }
    fn allocationRemarksBytes(): []const u8 { return _.sectionBytes(.AllocationRemarks); }
    fn bytesByFormBytes(): []const u8 { return _.sectionBytes(.BytesByForm); }
    fn functionNamesBytes(): []const u8 { return _.sectionBytes(.FunctionNames); }
    fn layoutNamesBytes(): []const u8 { return _.sectionBytes(.LayoutNames); }
    fn inlinedStringsBytes(): []const u8 { return _.sectionBytes(.InlinedStrings); }
}

fn syncSchedule(run: *const fn (*!) callconv(.c) void, arg: *!) callconv(.c) {
    run(arg);
}

fn noopRelease(owner: *!) callconv(.c) {
    * = owner;
}

fn emptyFunctionSourceSize(owner: *const void!, module_id: u32) callconv(.c): usize {
    * = owner;
    * = module_id;
    return 0;
}

fn emptyCopyFunctionSource(owner: *const void!, module_id: u32, dest: [*]u8!) callconv(.c) {
    * = owner;
    * = module_id;
    * = dest;
}

fn emptyViewFunctionSource(owner: *const void!, module_id: u32) callconv(.c): ([*]const u8)? {
    * = owner;
    * = module_id;
    return null;
}

pub fn compileProgram(
    allocator: std.mem.Allocator,
    program_bytes: []const u8,
    options_ptr: *const CompileOptions!,
    order_file: []const u8,
): EngineResult! {
    * = allocator;
    const pool = HostThreadPool{ schedule: syncSchedule };
    let dummy_owner: u8 = 0;
    const owner_ptr: *! = unsafe { @ptrCast(&dummy_owner) };
    const handle = unsafe {
        Bun__AOT__compile(
            BunAOTBytes.fromSlice(program_bytes),
            null,
            noopRelease,
            noopRelease,
            owner_ptr,
            options_ptr,
            &pool,
            emptyFunctionSourceSize,
            emptyCopyFunctionSource,
            emptyViewFunctionSource,
            noopRelease,
            owner_ptr,
            BunAOTBytes.fromSlice(order_file),
        )
    };
    const h = handle ?? return error.CompileFailed;
    return EngineResult.fromHandle(h);
}
