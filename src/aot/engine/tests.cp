// Source: bun-v1.5.0 src/aot/engine/tests.rs | Eco: decouple

const IDENTITY: [16]u8 = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'];
const THREAD_COUNT: usize = 7;
const TEXT: []const u8 = "text";
const REFUSAL: []const u8 = "the engine knows no such word";

pub const HeapSize = enum(u8) {
    normal,
    huge,
};

pub const ReferenceWidth = enum(u8) {
    narrow,
    wide,
};

pub const ImageForm = enum(u8) {
    default_form,
    absolute,
    position_independent,
};

pub const CodeGenerationFromStrings = enum(u8) {
    allowed,
    disallowed_like_node,
    strict,
};

pub const Architecture = enum(u8) {
    x86_64,
    aarch64,
};

pub const CheckSet = struct {
    static const VALIDATE: u32 = 1 << 0;
};

pub const ReportSet = struct {
    static const NONE: u32 = 0;
    static const SYMBOLS: u32 = 1 << 0;
    static const FLOW: u32 = 1 << 1;
    static const ACCESS_COUNTS: u32 = 1 << 2;
    static const ALLOCATIONS: u32 = 1 << 3;
    static const USES: u32 = 1 << 4;
    static const INLINED_STRINGS: u32 = 1 << 5;
};

pub const ExplainSet = struct {
    static const NONE: u32 = 0;
    static const TEXT_FLAG: u32 = 1 << 0;
    static const JSON_FLAG: u32 = 1 << 1;
    static const CHECKS: u32 = 1 << 2;
    static const CHECKS_JSON: u32 = 1 << 3;
    static const FORMS: u32 = 1 << 4;
    static const ALLOCATIONS: u32 = 1 << 5;
    static const RUNTIME_USE: u32 = 1 << 6;
    static const STATISTICS: u32 = 1 << 7;
};

pub const AdmittedCode = struct {
    static const NONE: u32 = 0;
    static const INSPECTOR: u32 = 1 << 0;
    static const REPLACED_BUILTINS: u32 = 1 << 1;
};

pub const ExcludedCode = struct {
    static const CODE_OUTSIDE_IMAGE: u32 = 1 << 0;
    static const LIBRARY_TEXT: u32 = 1 << 1;
    static const UNLISTED_GLOBALS: u32 = 1 << 2;
    static const EVALUATED_TEXT: u32 = 1 << 3;
    static const HOST_EVALUATED_TEXT: u32 = 1 << 4;
    static const FOREIGN_CALLS: u32 = 1 << 5;
    static const FUNCTION_SOURCE: u32 = 1 << 6;
    static const FOREIGN_CALLS_OF_UNSEEN_CODE: u32 = 1 << 7;
    static const FEATURES_NAMED_AT_RUN_TIME: u32 = 1 << 8;
};

pub const OutputOptions = struct {
    static const NONE: u32 = 0;
    static const OBFUSCATE: u32 = 1 << 0;
    static const KEEPS_FUNCTION_NAMES: u32 = 1 << 1;
    static const RUNS_IN_SEVERAL_REALMS: u32 = 1 << 2;
    static const RECORDS_ORDER: u32 = 1 << 3;
};

pub const FeatureId = enum(u16) {
    sqlite = 1,
    sqlite_extensions = 2,
    dns = 3,
    ffi = 4,
    native_code = 5,
};

pub struct TargetOptions {
    architecture: Architecture,
    reference_width: ReferenceWidth,
    image_form: ImageForm,
    features_retained_by_name: [8]u64,

    fn eql(other: TargetOptions): bool {
        if (_.architecture != other.architecture) return false;
        if (_.reference_width != other.reference_width) return false;
        if (_.image_form != other.image_form) return false;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.features_retained_by_name[i] != other.features_retained_by_name[i]) return false;
        }
        return true;
    }
}

pub struct CompileOptions {
    size: u32,
    executable_identity: [16]u8,
    thread_count: u32,
    size_class_progression: f64,
    checks: u32,
    reports: u32,
    admitted_code: u32,
    excluded_code: u32,
    output: u32,
    target: TargetOptions,
    removed_features: [8]u64,

    static fn zeroed(): CompileOptions {
        const z: u64 = 0;
        const zb: u8 = 0;
        return CompileOptions{
            size: 0,
            executable_identity: [zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb, zb],
            thread_count: 0,
            size_class_progression: 0.0,
            checks: 0,
            reports: 0,
            admitted_code: 0,
            excluded_code: 0,
            output: 0,
            target: TargetOptions{
                architecture: .x86_64,
                reference_width: .narrow,
                image_form: .default_form,
                features_retained_by_name: [z, z, z, z, z, z, z, z],
            },
            removed_features: [z, z, z, z, z, z, z, z],
        };
    }

    fn eql(other: CompileOptions): bool {
        if (_.size != other.size || _.thread_count != other.thread_count) return false;
        if (_.size_class_progression != other.size_class_progression) return false;
        if (_.checks != other.checks || _.reports != other.reports) return false;
        if (_.admitted_code != other.admitted_code || _.excluded_code != other.excluded_code) return false;
        if (_.output != other.output) return false;
        if (!std.mem.eql(u8, _.executable_identity[0..], other.executable_identity[0..])) return false;
        if (!_.target.eql(other.target)) return false;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.removed_features[i] != other.removed_features[i]) return false;
        }
        return true;
    }
}

pub struct AotOptions {
    heap: HeapSize,
    emits_symbols: bool,
    explain: u32,
    admits_inspector: bool,
    runs_tests: bool,
    omits_builtin_modules: bool,
    code_generation_from_strings: CodeGenerationFromStrings,
    omits_foreign_calls: bool,
    loads_code_from_disk: bool,
    embeds_function_source: bool,
    obfuscates: bool,
    keeps_names: bool,
    runs_in_several_realms: bool,
    records_order: bool,
    removes_unused: bool,
    allow_ffi: bool,
    remove_native_code: bool,
    remove_sqlite: bool,
    remove_dns: bool,
    remove_ffi: bool,
    erases_types: bool,

    static fn defaultOptions(): AotOptions {
        return AotOptions{
            heap: .normal,
            emits_symbols: false,
            explain: ExplainSet.NONE,
            admits_inspector: false,
            runs_tests: false,
            omits_builtin_modules: false,
            code_generation_from_strings: .allowed,
            omits_foreign_calls: false,
            loads_code_from_disk: false,
            embeds_function_source: true,
            obfuscates: false,
            keeps_names: false,
            runs_in_several_realms: false,
            records_order: false,
            removes_unused: false,
            allow_ffi: false,
            remove_native_code: false,
            remove_sqlite: false,
            remove_dns: false,
            remove_ffi: false,
            erases_types: false,
        };
    }
}

pub struct EngineRequest {
    options: AotOptions,
    identity: [16]u8,
    image_form: ImageForm?,
    thread_count: usize,
    lists_inlined_strings: bool,
}

pub struct RejectedOptionWord {
    word: []const u8,
    sentence: []const u8,

    fn eql(other: RejectedOptionWord): bool {
        return std.mem.eql(u8, _.word, other.word) && std.mem.eql(u8, _.sentence, other.sentence);
    }
}

pub struct TextRange {
    offset: u32,
    length: u32,
}

pub struct LimitValues {
    max_heap_bytes: u64,
    pointer_bits: u8,

    static fn forTarget(arch: Architecture): LimitValues {
        return switch (arch) {
            .x86_64 => LimitValues{ max_heap_bytes: 0x1_0000_0000, pointer_bits: 64 },
            .aarch64 => LimitValues{ max_heap_bytes: 0x1_0000_0000, pointer_bits: 64 },
        };
    }

    fn eql(other: LimitValues): bool {
        return _.max_heap_bytes == other.max_heap_bytes && _.pointer_bits == other.pointer_bits;
    }
}

fn defaultFeatureBits(): [8]u64 {
    const z: u64 = 0;
    return [0x00FF, z, z, z, z, z, z, z];
}

fn allFeatureBits(): [8]u64 {
    const ones: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    return [ones, ones, ones, ones, ones, ones, ones, ones];
}

fn reportsOf(opt: AotOptions): u32 {
    let r: u32 = ReportSet.NONE;
    if (opt.emits_symbols) r |= ReportSet.SYMBOLS;
    if ((opt.explain & (ExplainSet.TEXT_FLAG | ExplainSet.JSON_FLAG)) != 0) {
        r |= ReportSet.FLOW | ReportSet.ACCESS_COUNTS;
    }
    if ((opt.explain & (ExplainSet.CHECKS | ExplainSet.CHECKS_JSON | ExplainSet.FORMS)) != 0) {
        r |= ReportSet.FLOW;
    }
    if ((opt.explain & ExplainSet.ALLOCATIONS) != 0) r |= ReportSet.ALLOCATIONS;
    if ((opt.explain & ExplainSet.RUNTIME_USE) != 0) r |= ReportSet.USES;
    if ((opt.explain & ExplainSet.STATISTICS) != 0) r |= ReportSet.ACCESS_COUNTS;
    return r;
}

fn fillRecord(record: *CompileOptions, req: EngineRequest) {
    const opt = req.options;
    record.executable_identity = req.identity;
    record.thread_count = if (req.thread_count > 0xFFFF_FFFF) 0xFFFF_FFFF else @intCast(req.thread_count);
    record.target.reference_width = if (opt.heap == .huge) .wide else .narrow;
    if (form := req.image_form) {
        record.target.image_form = form;
    }
    record.target.features_retained_by_name = if (opt.removes_unused) allFeatureBits() else defaultFeatureBits();
    record.reports = reportsOf(opt);
    if (req.lists_inlined_strings) record.reports |= ReportSet.INLINED_STRINGS;
    record.admitted_code = AdmittedCode.NONE;
    if (opt.admits_inspector) record.admitted_code |= AdmittedCode.INSPECTOR;
    if (opt.runs_tests) record.admitted_code |= AdmittedCode.REPLACED_BUILTINS;
    let excl: u32 = ExcludedCode.UNLISTED_GLOBALS;
    if (!opt.loads_code_from_disk) excl |= ExcludedCode.CODE_OUTSIDE_IMAGE;
    if (!opt.omits_builtin_modules) excl |= ExcludedCode.LIBRARY_TEXT;
    if (opt.code_generation_from_strings == .disallowed_like_node) excl |= ExcludedCode.EVALUATED_TEXT;
    if (opt.code_generation_from_strings == .strict) {
        excl |= ExcludedCode.EVALUATED_TEXT | ExcludedCode.HOST_EVALUATED_TEXT;
    }
    if (opt.omits_foreign_calls || opt.remove_native_code || opt.remove_ffi) {
        excl |= ExcludedCode.FOREIGN_CALLS;
    }
    if (!opt.embeds_function_source) excl |= ExcludedCode.FUNCTION_SOURCE;
    if (opt.removes_unused) {
        excl |= ExcludedCode.FEATURES_NAMED_AT_RUN_TIME;
        if (!opt.allow_ffi && !opt.remove_native_code) {
            excl |= ExcludedCode.FOREIGN_CALLS_OF_UNSEEN_CODE;
        }
    }
    record.excluded_code = excl;
    record.output = OutputOptions.NONE;
    if (opt.obfuscates) record.output |= OutputOptions.OBFUSCATE;
    if (opt.keeps_names) record.output |= OutputOptions.KEEPS_FUNCTION_NAMES;
    if (opt.runs_in_several_realms) record.output |= OutputOptions.RUNS_IN_SEVERAL_REALMS;
    if (opt.records_order) record.output |= OutputOptions.RECORDS_ORDER;
    if (opt.remove_sqlite) {
        record.removed_features[0] |= (@as(u64, 1) << @intFromEnum(FeatureId.sqlite));
        record.removed_features[0] |= (@as(u64, 1) << @intFromEnum(FeatureId.sqlite_extensions));
    }
    if (opt.remove_dns) {
        record.removed_features[0] |= (@as(u64, 1) << @intFromEnum(FeatureId.dns));
    }
}

fn fakeApplyOptionWord(record: *CompileOptions, word: []const u8): RejectedOptionWord? {
    if (std.mem.eql(u8, word, "check=Validate")) {
        record.checks |= CheckSet.VALIDATE;
        return null;
    }
    return RejectedOptionWord{ word: word, sentence: REFUSAL };
}

fn sliceTextRange(text: []const u8, r: TextRange): []const u8 {
    const start: usize = r.offset;
    const len: usize = r.length;
    if (start > text.len || len > text.len - start) return "";
    return text[start .. start + len];
}

pub fn testOptionsFillRecord()! {
    let opt = AotOptions.defaultOptions();
    let rec = CompileOptions.zeroed();
    fillRecord(&rec, EngineRequest{ options: opt, identity: IDENTITY, image_form: null, thread_count: THREAD_COUNT, lists_inlined_strings: false });
    std.testing.expectEqual(@as(u32, 7), rec.thread_count)?;
    std.testing.expectEqual(ReferenceWidth.narrow, rec.target.reference_width)?;
    const default_excl = ExcludedCode.CODE_OUTSIDE_IMAGE | ExcludedCode.LIBRARY_TEXT | ExcludedCode.UNLISTED_GLOBALS;
    std.testing.expectEqual(default_excl, rec.excluded_code)?;

    opt.heap = .huge;
    opt.emits_symbols = true;
    opt.admits_inspector = true;
    opt.runs_tests = true;
    opt.omits_builtin_modules = true;
    opt.code_generation_from_strings = .strict;
    opt.omits_foreign_calls = true;
    opt.loads_code_from_disk = true;
    opt.embeds_function_source = false;
    opt.obfuscates = true;
    opt.keeps_names = true;
    opt.runs_in_several_realms = true;
    opt.records_order = true;
    let rec2 = CompileOptions.zeroed();
    fillRecord(&rec2, EngineRequest{ options: opt, identity: IDENTITY, image_form: null, thread_count: THREAD_COUNT, lists_inlined_strings: false });
    std.testing.expectEqual(ReferenceWidth.wide, rec2.target.reference_width)?;
    std.testing.expectEqual(ReportSet.SYMBOLS, rec2.reports)?;
    std.testing.expectEqual(AdmittedCode.INSPECTOR | AdmittedCode.REPLACED_BUILTINS, rec2.admitted_code)?;
    std.testing.expect((rec2.excluded_code & ExcludedCode.HOST_EVALUATED_TEXT) != 0)?;
    std.testing.expect((rec2.excluded_code & ExcludedCode.FUNCTION_SOURCE) != 0)?;
    std.testing.expect((rec2.output & OutputOptions.RECORDS_ORDER) != 0)?;
}

pub fn testFeaturesRemovedAndTrimming()! {
    let opt = AotOptions.defaultOptions();
    opt.remove_sqlite = true;
    opt.remove_dns = true;
    let rec = CompileOptions.zeroed();
    fillRecord(&rec, EngineRequest{ options: opt, identity: IDENTITY, image_form: null, thread_count: THREAD_COUNT, lists_inlined_strings: false });
    const expected_bits = (@as(u64, 1) << 1) | (@as(u64, 1) << 2) | (@as(u64, 1) << 3);
    std.testing.expectEqual(expected_bits, rec.removed_features[0])?;

    let trim_opt = AotOptions.defaultOptions();
    trim_opt.removes_unused = true;
    let rec_trim = CompileOptions.zeroed();
    fillRecord(&rec_trim, EngineRequest{ options: trim_opt, identity: IDENTITY, image_form: null, thread_count: THREAD_COUNT, lists_inlined_strings: false });
    std.testing.expectEqual(allFeatureBits()[0], rec_trim.target.features_retained_by_name[0])?;
    std.testing.expect((rec_trim.excluded_code & ExcludedCode.FOREIGN_CALLS_OF_UNSEEN_CODE) != 0)?;

    trim_opt.allow_ffi = true;
    fillRecord(&rec_trim, EngineRequest{ options: trim_opt, identity: IDENTITY, image_form: null, thread_count: THREAD_COUNT, lists_inlined_strings: false });
    std.testing.expect((rec_trim.excluded_code & ExcludedCode.FOREIGN_CALLS_OF_UNSEEN_CODE) == 0)?;
}

pub fn testEngineDefaultsAndImageFormAndThreadSaturation()! {
    let rec = CompileOptions.zeroed();
    rec.size = @sizeOf(CompileOptions);
    rec.size_class_progression = 1.5;
    rec.checks = CheckSet.VALIDATE;
    rec.target.image_form = .position_independent;
    const req = EngineRequest{ options: AotOptions.defaultOptions(), identity: IDENTITY, image_form: null, thread_count: 1, lists_inlined_strings: true };
    fillRecord(&rec, req);
    std.testing.expectEqual(@as(f64, 1.5), rec.size_class_progression)?;
    std.testing.expectEqual(CheckSet.VALIDATE, rec.checks)?;
    std.testing.expectEqual(ImageForm.position_independent, rec.target.image_form)?;
    std.testing.expectEqual(ReportSet.INLINED_STRINGS, rec.reports)?;
    std.testing.expectEqual(@as(u32, 1), rec.thread_count)?;

    let req2 = req;
    req2.image_form = .absolute;
    req2.thread_count = 0x1_FFFF_FFFF;
    fillRecord(&rec, req2);
    std.testing.expectEqual(ImageForm.absolute, rec.target.image_form)?;
    std.testing.expectEqual(@as(u32, 0xFFFF_FFFF), rec.thread_count)?;
}

pub fn testReportsFollowExplain()! {
    const sites_and_counts = ReportSet.FLOW | ReportSet.ACCESS_COUNTS;
    const explain_cases: [9]u32 = [
        ExplainSet.TEXT_FLAG,
        ExplainSet.JSON_FLAG,
        ExplainSet.CHECKS,
        ExplainSet.CHECKS_JSON,
        ExplainSet.FORMS,
        ExplainSet.ALLOCATIONS,
        ExplainSet.RUNTIME_USE,
        ExplainSet.STATISTICS,
        ExplainSet.TEXT_FLAG | ExplainSet.ALLOCATIONS,
    ];
    const expected_cases: [9]u32 = [
        sites_and_counts,
        sites_and_counts,
        ReportSet.FLOW,
        ReportSet.FLOW,
        ReportSet.FLOW,
        ReportSet.ALLOCATIONS,
        ReportSet.USES,
        ReportSet.ACCESS_COUNTS,
        sites_and_counts | ReportSet.ALLOCATIONS,
    ];
    let i: usize = 0;
    while (i < explain_cases.len) : (i += 1) {
        let opt = AotOptions.defaultOptions();
        opt.explain = explain_cases[i];
        std.testing.expectEqual(expected_cases[i], reportsOf(opt))?;
    }
}

pub fn testOptionWordsAndLimitsAndTextRange()! {
    let rec = CompileOptions.zeroed();
    std.testing.expect(fakeApplyOptionWord(&rec, "check=Validate") == null)?;
    std.testing.expectEqual(CheckSet.VALIDATE, rec.checks)?;
    const rej = fakeApplyOptionWord(&rec, "check=Valid").?;
    std.testing.expect(rej.eql(RejectedOptionWord{ word: "check=Valid", sentence: REFUSAL }))?;

    std.testing.expect(LimitValues.forTarget(.x86_64).eql(LimitValues.forTarget(.aarch64)))?;

    std.testing.expectEqualStrings("text", sliceTextRange(TEXT, TextRange{ offset: 0, length: 4 }))?;
    std.testing.expectEqualStrings("ex", sliceTextRange(TEXT, TextRange{ offset: 1, length: 2 }))?;
    std.testing.expectEqualStrings("", sliceTextRange(TEXT, TextRange{ offset: 4, length: 0 }))?;
    std.testing.expectEqualStrings("", sliceTextRange(TEXT, TextRange{ offset: 0, length: 5 }))?;
    std.testing.expectEqualStrings("", sliceTextRange(TEXT, TextRange{ offset: 5, length: 0 }))?;
    std.testing.expectEqualStrings("", sliceTextRange(TEXT, TextRange{ offset: 0xFFFF_FFFF, length: 0xFFFF_FFFF }))?;
}
