// Source: bun-v1.5.0 src/options_types/aot_options.rs | Eco: standalone
//! Options for ahead-of-time compilation (`bun build --compile`, `bun test --aot`, `bun check --aot`).

import * as trim_mod from "./trim.cp";

pub type Feature = trim_mod.Feature;
pub type TrimRequest = trim_mod.TrimRequest;
pub type OwnedBytes = trim_mod.OwnedBytes;

pub enum OperatingSystem: u8 {
    Linux,
    Macos,
    Windows,
    Wasm,
}

pub enum CodeGenerationFromStrings: u8 {
    Allowed,
    Disallowed,
}

pub enum HeapSize: u8 {
    Standard,
    Huge,
}

/// What the build writes to its output file.
pub enum CompiledOutput: u8 {
    /// The program and Bun, in one executable.
    WithRuntime,
    /// `--no-compile-runtime`: the program without Bun. `bun --aot-program-file` runs it.
    ProgramFile,

    /// What the build adds to any name that doesn't end with it.
    fn requiredExtension(os: OperatingSystem): []const u8 {
        if (_ == .WithRuntime && os == .Windows) return ".exe";
        return "";
    }
}

pub struct ExplainSet {
    bits_val: u16 = 0,

    static const TEXT: u16 = 1 << 0;
    static const JSON: u16 = 1 << 1;
    static const CHECKS: u16 = 1 << 2;
    static const CHECKS_JSON: u16 = 1 << 3;
    static const RUNTIME_USE: u16 = 1 << 4;
    static const ALLOCATIONS: u16 = 1 << 5;
    static const FORMS: u16 = 1 << 6;
    static const STATISTICS: u16 = 1 << 7;
    static const ALL_BITS: u16 = 0b1111_1111;

    static fn empty(): ExplainSet { return ExplainSet{ bits_val: 0 } }
    static fn all(): ExplainSet { return ExplainSet{ bits_val: ExplainSet.ALL_BITS } }
    static fn fromBits(b: u16): ExplainSet { return ExplainSet{ bits_val: b & ExplainSet.ALL_BITS } }

    fn bits(): u16 { return _.bits_val; }
    fn isEmpty(): bool { return _.bits_val == 0; }
    fn contains(other: ExplainSet): bool { return (_.bits_val & other.bits_val) == other.bits_val; }
    fn intersects(other: ExplainSet): bool { return (_.bits_val & other.bits_val) != 0; }
    fn insert(*_, other: ExplainSet) { _.bits_val |= other.bits_val; }
    fn remove(*_, other: ExplainSet) { _.bits_val &= ~other.bits_val; }
}

/// Callback invoked right before the build reads a file, on the thread that reads it.
pub const ReadCallbackFn = *const fn (*!?, []const u8);

pub struct ReadListener {
    ctx: *!? = null,
    callback: ReadCallbackFn,

    fn invoke(path: []const u8) {
        _.callback(_.ctx, path);
    }
}

/// Callback invoked right before a build inspects its entry points.
pub const PreloadCallbackFn = *const fn (*!?);

pub struct Preload {
    /// An empty file beside the entry point.
    placeholder_entry_point: OwnedBytes,
    ctx: *!? = null,
    on_loaded: PreloadCallbackFn,
    /// Set before `on_loaded` is called, so only the first build calls it.
    is_loaded: std.atomic.Value(bool),

    static fn init(placeholder: []const u8, ctx: *!?, on_loaded: PreloadCallbackFn): Preload {
        return Preload{
            placeholder_entry_point: OwnedBytes.fromSlice(placeholder),
            ctx: ctx,
            on_loaded: on_loaded,
            is_loaded: std.atomic.Value(bool).init(false),
        }
    }

    fn triggerOnce(*_) {
        if (!_.is_loaded.swap(true, .acq_rel)) {
            _.on_loaded(_.ctx);
        }
    }

    ~init() {
        _.placeholder_entry_point.~init();
    }
}

/// Owned growable list of POD items with deterministic RAII cleanup.
pub struct OwnedVec<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedVec<T> {
        return OwnedVec<T>{ ptr: null, len_val: 0, cap_val: 0 }
    }

    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return _.len_val; }

    fn asSlice(): []const T {
        if (_.len_val == 0) {
            let empty_arr: [0]T = undefined;
            return empty_arr[0..0];
        }
        return unsafe { _.ptr.?[0.._.len_val] }
    }

    fn push(*_, item: T) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0)
                    alloc.alloc(T, new_cap) catch @panic("OOM")
                else
                    alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Owned growable list of heap byte slices (`Vec<Box<[u8]>>` / `Vec<Vec<u8>>`).
pub struct BytesList {
    ptr: ([*]OwnedBytes!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): BytesList {
        return BytesList{ ptr: null, len_val: 0, cap_val: 0 }
    }

    fn isEmpty(): bool { return _.len_val == 0; }
    fn len(): usize { return _.len_val; }

    fn pushSlice(*_, bytes: []const u8) {
        _.push(OwnedBytes.fromSlice(bytes));
    }

    fn push(*_, move item: OwnedBytes) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const alloc = std.heap.c_allocator;
                const buf = if (_.cap_val == 0)
                    alloc.alloc(OwnedBytes, new_cap) catch @panic("OOM")
                else
                    alloc.realloc(_.ptr.?[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            }
        }
        unsafe { _.ptr.?[_.len_val] = move item; }
        _.len_val += 1;
    }

    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { _.ptr.?[i].~init(); }
            }
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// `bun test --aot`: what the runner tells the build, because no file of the run spells it.
pub struct ReplacedByTests {
    builtins: OwnedVec<u32>,
    test_files: BytesList,
    preloads: BytesList,

    static fn init(): ReplacedByTests {
        return ReplacedByTests{
            builtins: OwnedVec<u32>.init(),
            test_files: BytesList.init(),
            preloads: BytesList.init(),
        }
    }

    ~init() {
        _.builtins.~init();
        _.test_files.~init();
        _.preloads.~init();
    }
}

/// `bun check --aot`: type errors in the TypeScript sources of dependencies.
pub enum DependencyTypeErrors: u8 {
    NotChecked,
    /// One warning for each package.
    Counted,
    /// `--all`: each is an error, like one in the program's own files.
    Listed,
}

pub enum TargetPlatform: u8 {
    Darwin,
    Linux,
    Windows,
}

pub struct AotOptions {
    output: CompiledOutput,
    heap: HeapSize,
    embeds_function_source: bool,
    explain: ExplainSet,
    trim: TrimRequest,
    erases_types: bool,
    /// For a test: the library is compiled from the texts that `bun run` evaluates.
    takes_first_texts: bool,
    emits_symbols: bool,
    omits_builtin_modules: bool,
    obfuscates: bool,
    /// With `obfuscates`: `--sourcemap=external` without `--obfuscate`.
    keeps_names: bool,
    code_generation_from_strings: CodeGenerationFromStrings,
    omits_foreign_calls: bool,
    admits_inspector: bool,
    features_of_embedded_options: OwnedVec<Feature>,
    warns_of_rejections: bool,
    loads_code_from_disk: bool,
    isolates_code_from_disk: bool,
    only_tests_load_code_from_disk: bool,
    ir_output_path: OwnedBytes?,
    order_files: OwnedVec<u8>,
    records_order: bool,
    other_products: BytesList,
    writes_no_executable: bool,
    discards_first_visits: bool,
    lowers_small_files_in_parts: bool,
    check_order: u32,
    type_errors_warn: bool,
    runs_in_place: bool,
    missing_tsconfig_override: OwnedBytes?,
    checks_only: bool,
    looks_for_type_errors: bool,
    dependency_type_errors: DependencyTypeErrors,
    runs_tests: bool,
    has_globals_of_vitest: bool,
    counts_executions: bool,
    before_read: ReadListener?,
    entry_points_run_again: bool,
    typescript_drops_absent_exports: bool,
    runs_in_several_realms: bool,
    replaced_by_tests: ReplacedByTests,
    preload: Preload?,
    thread_count: u32?,
    platform: TargetPlatform?,
    user_defined_names: BytesList,
    file_with_defines: OwnedBytes?,
    option_words: BytesList,
    hardening_names: BytesList,
    hardening_words: BytesList,

    static fn init(): AotOptions {
        return AotOptions{
            output: .WithRuntime,
            heap: .Standard,
            embeds_function_source: true,
            explain: ExplainSet.empty(),
            trim: TrimRequest.init(),
            erases_types: false,
            takes_first_texts: false,
            emits_symbols: false,
            omits_builtin_modules: false,
            obfuscates: false,
            keeps_names: false,
            code_generation_from_strings: .Allowed,
            omits_foreign_calls: false,
            admits_inspector: false,
            features_of_embedded_options: OwnedVec<Feature>.init(),
            warns_of_rejections: false,
            loads_code_from_disk: false,
            isolates_code_from_disk: false,
            only_tests_load_code_from_disk: false,
            ir_output_path: null,
            order_files: OwnedVec<u8>.init(),
            records_order: false,
            other_products: BytesList.init(),
            writes_no_executable: false,
            discards_first_visits: false,
            lowers_small_files_in_parts: false,
            check_order: 1,
            type_errors_warn: false,
            runs_in_place: false,
            missing_tsconfig_override: null,
            checks_only: false,
            looks_for_type_errors: false,
            dependency_type_errors: .NotChecked,
            runs_tests: false,
            has_globals_of_vitest: false,
            counts_executions: false,
            before_read: null,
            entry_points_run_again: false,
            typescript_drops_absent_exports: false,
            runs_in_several_realms: false,
            replaced_by_tests: ReplacedByTests.init(),
            preload: null,
            thread_count: null,
            platform: null,
            user_defined_names: BytesList.init(),
            file_with_defines: null,
            option_words: BytesList.init(),
            hardening_names: BytesList.init(),
            hardening_words: BytesList.init(),
        }
    }

    fn hidesNames(): bool {
        return _.obfuscates && !_.keeps_names;
    }

    ~init() {
        _.trim.~init();
        _.features_of_embedded_options.~init();
        if (_.ir_output_path != null) { _.ir_output_path.?.~init(); }
        _.order_files.~init();
        _.other_products.~init();
        if (_.missing_tsconfig_override != null) { _.missing_tsconfig_override.?.~init(); }
        _.replaced_by_tests.~init();
        if (_.preload != null) { _.preload.?.~init(); }
        _.user_defined_names.~init();
        if (_.file_with_defines != null) { _.file_with_defines.?.~init(); }
        _.option_words.~init();
        _.hardening_names.~init();
        _.hardening_words.~init();
    }
}

fn testDefaultIsPlainCompile(): bool {
    const opts = AotOptions.init();
    if (opts.platform != null) return false;
    if (opts.output != .WithRuntime) return false;
    if (opts.heap != .Standard) return false;
    if (!opts.embeds_function_source) return false;
    if (!opts.explain.isEmpty()) return false;
    if (opts.erases_types || opts.obfuscates || opts.keeps_names) return false;
    if (opts.code_generation_from_strings != .Allowed) return false;
    if (opts.check_order != 1) return false;
    if (opts.dependency_type_errors != .NotChecked) return false;
    if (!opts.replaced_by_tests.builtins.isEmpty()) return false;
    if (!opts.user_defined_names.isEmpty()) return false;
    return true;
}

fn testExplainSetMembers(): bool {
    const members: [8]u16 = [
        ExplainSet.TEXT,
        ExplainSet.JSON,
        ExplainSet.CHECKS,
        ExplainSet.CHECKS_JSON,
        ExplainSet.RUNTIME_USE,
        ExplainSet.ALLOCATIONS,
        ExplainSet.FORMS,
        ExplainSet.STATISTICS,
    ];
    let seen = ExplainSet.empty();
    for (m of members) {
        if (@popCount(m) != 1) return false;
        const flag = ExplainSet.fromBits(m);
        if (seen.intersects(flag)) return false;
        seen.insert(flag);
    }
    return seen.bits() == 0b1111_1111 && seen.bits() == ExplainSet.all().bits();
}
