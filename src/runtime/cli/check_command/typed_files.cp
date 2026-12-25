// Source: bun-v1.5.0 src/runtime/cli/check_command/typed_files.rs | Eco: decouple

//! `.aot.ts` typed file emission, compiler option extraction, and package-level type verification.

pub type LogHandle = *!?;
pub type LoaderHashTableHandle = *!?;
pub type ModuleTypesHandle = *!?;
pub type ModuleTypesVecHandle = *!?;
pub type CheckerHandle = *!?;
pub type ReportHandle = *!?;
pub type ProjectHandle = *!?;
pub type CompilerOptionsHandle = *!?;
pub type JsonHandle = *!?;
pub type TextsHandle = *!?;
pub type BuiltTypedFilesHandle = *!?;
pub type NotedMapHandle = *!?;
pub type TypedFilesVecHandle = *!?;

pub const SKIPPED_TYPED_FILES: []const u8 =
    "the .aot.ts files that --aot compiles a package from are left out";

pub const NEWEST_LIB_CONTENT: []const u8 = "/// <reference lib=\"esnext\" />\n";

pub const STATED_AS_THE_SOURCES_STATE_THEM: [7][]const u8 = [
    "jsx",
    "jsxFactory",
    "jsxFragmentFactory",
    "jsxImportSource",
    "experimentalDecorators",
    "emitDecoratorMetadata",
    "useDefineForClassFields",
];

pub enum DiagnosticEffect: u8 {
    Dropped = 0,
    Kept = 1,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct RawOwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,
}

@c pub struct WrittenJavaScript {
    path: RawSlice,
    text: RawSlice,
    source_map: RawSlice,
    has_entry_point: bool,
    entry_point: RawSlice,
}

@c pub struct TypedFilesRequest {
    cwd: RawSlice,
    has_tsconfig: bool,
    tsconfig: RawSlice,
    conditions_ptr: ([*]const RawSlice!)?,
    conditions_len: usize,
    loaders: LoaderHashTableHandle,
    outdir: RawSlice,
    written_ptr: ([*]const WrittenJavaScript!)?,
    written_len: usize,
    modules: ModuleTypesVecHandle,
}

@c pub struct ProjectOptionsView {
    strict_null_checks: bool,
    no_implicit_any: bool,
    no_implicit_this: bool,
    strict_function_types: bool,
    strict_bind_call_apply: bool,
    strict_builtin_iterator_return: bool,
    strict_property_initialization: bool,
    use_unknown_in_catch_variables: bool,
    exact_optional_property_types: bool,
    no_unchecked_indexed_access: bool,
    libs_len: usize,
    raw_options_len: usize,
}

@c pub struct DiagnosticView {
    found: bool,
    class_id: u32,
    category: u8,
    path: RawSlice,
    line: u32,
    column: u32,
    code: u32,
    text: RawSlice,
}

@c pub struct BuildTypedFilesResult {
    ok: bool,
    handle: BuiltTypedFilesHandle,
    err_msg: RawOwnedBytes,
}

pub @c {
    fn Bun__TypedFiles__freeOwnedBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__TypedFiles__logWarning(log: LogHandle, msg_ptr: ([*]const u8!)?, msg_len: usize);

    fn Bun__TypedFiles__notedCreate(): NotedMapHandle;
    fn Bun__TypedFiles__notedDestroy(handle: NotedMapHandle);
    fn Bun__TypedFiles__notedReplace(handle: NotedMapHandle, file_id: u32, mod_types: ModuleTypesHandle);
    fn Bun__TypedFiles__notedTakeSorted(handle: NotedMapHandle): ModuleTypesVecHandle;
    fn Bun__TypedFiles__moduleTypesOf(checker: CheckerHandle, file_id: u32): ModuleTypesHandle;
    fn Bun__TypedFiles__moduleTypesDestroy(mod_types: ModuleTypesHandle);
    fn Bun__TypedFiles__moduleTypesPath(mod_types: ModuleTypesHandle): RawSlice;
    fn Bun__TypedFiles__moduleTypesVecDestroy(vec: ModuleTypesVecHandle);
    fn Bun__TypedFiles__moduleTypesVecLen(vec: ModuleTypesVecHandle): usize;

    fn Bun__TypedFiles__reportDiagLen(report: ReportHandle): usize;
    fn Bun__TypedFiles__reportDiagAt(report: ReportHandle, index: usize): DiagnosticView;
    fn Bun__TypedFiles__reportIncompleteLen(report: ReportHandle): usize;
    fn Bun__TypedFiles__reportDestroy(report: ReportHandle);
    fn Bun__TypedFiles__effectOfDependencySource(class_id: u32, category: u8): u8;

    fn Bun__TypedFiles__optionsCreate(): CompilerOptionsHandle;
    fn Bun__TypedFiles__optionsDestroy(opts: CompilerOptionsHandle);
    fn Bun__TypedFiles__optionsClone(opts: CompilerOptionsHandle): CompilerOptionsHandle;
    fn Bun__TypedFiles__optionsPushBool(opts: CompilerOptionsHandle, key_ptr: ([*]const u8!)?, key_len: usize, val: bool);
    fn Bun__TypedFiles__optionsSetBoolIfPresent(opts: CompilerOptionsHandle, key_ptr: ([*]const u8!)?, key_len: usize, val: bool);
    fn Bun__TypedFiles__optionsPushLibsFromProject(opts: CompilerOptionsHandle, project: ProjectHandle);
    fn Bun__TypedFiles__optionsPushRawFromProject(opts: CompilerOptionsHandle, project: ProjectHandle, idx: usize);
    fn Bun__TypedFiles__optionsEqual(a: CompilerOptionsHandle, b: CompilerOptionsHandle): bool;
    fn Bun__TypedFiles__optionsStringifyObject(opts: CompilerOptionsHandle): RawOwnedBytes;

    fn Bun__TypedFiles__projectOptionsView(project: ProjectHandle): ProjectOptionsView;
    fn Bun__TypedFiles__projectLibAt(project: ProjectHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__projectRawOptionKeyAt(project: ProjectHandle, idx: usize): RawSlice;
    fn Bun__TypedFiles__projectLoadForBuild(cwd: RawSlice, tsconfig: RawSlice): ProjectHandle;
    fn Bun__TypedFiles__projectLoadForAotPackage(outdir: RawSlice): ProjectHandle;
    fn Bun__TypedFiles__projectDestroy(project: ProjectHandle);

    fn Bun__TypedFiles__fromNative(path: RawSlice): RawOwnedBytes;
    fn Bun__TypedFiles__bundlerPath(path: RawSlice): RawOwnedBytes;
    fn Bun__TypedFiles__tsconfigOfSources(req: *const TypedFilesRequest!): RawOwnedBytes;
    fn Bun__TypedFiles__makeAotTsconfig(req: *const TypedFilesRequest!, outdir: RawSlice, opts: CompilerOptionsHandle): RawOwnedBytes;

    fn Bun__TypedFiles__buildTypedFiles(outdir: RawSlice, req: *const TypedFilesRequest!, emitted: ModuleTypesVecHandle): BuildTypedFilesResult;
    fn Bun__TypedFiles__builtDestroy(built: BuiltTypedFilesHandle);
    fn Bun__TypedFiles__builtTypedTexts(built: BuiltTypedFilesHandle): TextsHandle;
    fn Bun__TypedFiles__builtDeclarations(built: BuiltTypedFilesHandle): TextsHandle;
    fn Bun__TypedFiles__emittedDeclarationsOf(req: *const TypedFilesRequest!, built: BuiltTypedFilesHandle): TextsHandle;
    fn Bun__TypedFiles__textsLen(texts: TextsHandle): usize;
    fn Bun__TypedFiles__textsDestroy(texts: TextsHandle);

    fn Bun__TypedFiles__checkEmittedDeclarations(
        req: *const TypedFilesRequest!,
        has_sources_tsconfig: bool,
        sources_tsconfig: RawSlice,
        emitted: TextsHandle,
        noted: NotedMapHandle,
    );
    fn Bun__TypedFiles__checkTypedRound(
        req: *const TypedFilesRequest!,
        tsconfig_path: RawSlice,
        tsconfig_text: RawSlice,
        typed: TextsHandle,
        declarations: TextsHandle,
        has_newest_lib: bool,
        newest_lib_path: RawSlice,
        newest_lib_text: RawSlice,
    ): ReportHandle;
    fn Bun__TypedFiles__annotateImplicitAny(typed: TextsHandle, report: ReportHandle): bool;

    fn Bun__TypedFiles__collectTypedFiles(built: BuiltTypedFilesHandle, req: *const TypedFilesRequest!): TypedFilesVecHandle;
    fn Bun__TypedFiles__filesVecDestroy(files: TypedFilesVecHandle);
    fn Bun__TypedFiles__pathSeparator(): RawSlice;
}

fn sliceFromRaw(raw: RawSlice): []const u8 {
    if (raw.len == 0) return "";
    if (p := raw.ptr) {
        return unsafe { p[0..raw.len] };
    }
    return "";
}

fn rawFromSlice(s: []const u8): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

fn ptrOrNull(s: []const u8): ([*]const u8!)? {
    return if (s.len == 0) null else s.ptr;
}

fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn hasByteSuffix(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) return false;
    return bytesEqual(s[s.len - suffix.len .. s.len], suffix);
}

fn stripBytePrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (prefix.len > s.len) return null;
    if (bytesEqual(s[0..prefix.len], prefix)) {
        return s[prefix.len..s.len];
    }
    return null;
}

fn stripByteSuffix(s: []const u8, suffix: []const u8): []const u8 {
    if (hasByteSuffix(s, suffix)) {
        return s[0 .. s.len - suffix.len];
    }
    return s;
}

fn firstLine(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '\n') return s[0..i];
    }
    return s;
}

/// Owned heap bytes with deterministic RAII cleanup.
pub struct OwnedBytes {
    raw: RawOwnedBytes = RawOwnedBytes{ ptr: null, len: 0, cap: 0 },

    fn slice(): []const u8 {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.raw.len == 0;
    }

    ~init() {
        if (p := _.raw.ptr) {
            const c = _.raw.cap;
            _.raw.ptr = null;
            _.raw.len = 0;
            _.raw.cap = 0;
            unsafe { Bun__TypedFiles__freeOwnedBytes(p, c); }
        }
    }
}

/// RAII wrapper for compiler options map.
pub struct CompilerOptions {
    handle: CompilerOptionsHandle = null,

    static fn create(): CompilerOptions {
        return CompilerOptions{ handle: unsafe { Bun__TypedFiles__optionsCreate() } };
    }

    fn pushBool(*_, key: []const u8, val: bool) {
        unsafe { Bun__TypedFiles__optionsPushBool(_.handle, ptrOrNull(key), key.len, val); }
    }

    fn setBoolIfPresent(*_, key: []const u8, val: bool) {
        unsafe { Bun__TypedFiles__optionsSetBoolIfPresent(_.handle, ptrOrNull(key), key.len, val); }
    }

    fn equals(other: CompilerOptionsHandle): bool {
        return unsafe { Bun__TypedFiles__optionsEqual(_.handle, other) };
    }

    fn stringifyObject(): OwnedBytes {
        return OwnedBytes{ raw: unsafe { Bun__TypedFiles__optionsStringifyObject(_.handle) } };
    }

    fn takeHandle(*_): CompilerOptionsHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__optionsDestroy(h); }
        }
    }
}

/// Output of `typedFilesForBuild`, owning both emitted files and extracted compiler options.
pub struct TypedFiles {
    files: TypedFilesVecHandle = null,
    compiler_options: CompilerOptionsHandle = null,

    static fn empty(): TypedFiles {
        return TypedFiles{ files: null, compiler_options: null };
    }

    ~init() {
        if (_.files != null) {
            const f = _.files;
            _.files = null;
            unsafe { Bun__TypedFiles__filesVecDestroy(f); }
        }
        if (_.compiler_options != null) {
            const o = _.compiler_options;
            _.compiler_options = null;
            unsafe { Bun__TypedFiles__optionsDestroy(o); }
        }
    }
}

/// RAII guard for a `Project` handle.
struct ProjectGuard {
    handle: ProjectHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__projectDestroy(h); }
        }
    }
}

/// RAII guard for a `Report` handle.
struct ReportGuard {
    handle: ReportHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__reportDestroy(h); }
        }
    }
}

/// RAII guard for a `BuiltTypedFiles` handle.
struct BuiltGuard {
    handle: BuiltTypedFilesHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__builtDestroy(h); }
        }
    }
}

/// RAII guard for a `Texts` handle.
struct TextsGuard {
    handle: TextsHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__textsDestroy(h); }
        }
    }
}

/// RAII guard for a `ModuleTypesVec` handle.
struct ModuleTypesVecGuard {
    handle: ModuleTypesVecHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__moduleTypesVecDestroy(h); }
        }
    }
}

/// What the checker knows about each module, by file. A task of the checker can run again: the last time counts.
pub struct NotedModuleTypes {
    handle: NotedMapHandle = null,

    static fn create(): NotedModuleTypes {
        return NotedModuleTypes{ handle: unsafe { Bun__TypedFiles__notedCreate() } };
    }

    fn note(checker: CheckerHandle, file_id: u32) {
        const found = unsafe { Bun__TypedFiles__moduleTypesOf(checker, file_id) };
        if (found != null) {
            _.replace(file_id, found);
        }
    }

    fn replace(file_id: u32, found: ModuleTypesHandle) {
        unsafe { Bun__TypedFiles__notedReplace(_.handle, file_id, found); }
    }

    fn take(): ModuleTypesVecGuard {
        return ModuleTypesVecGuard{
            handle: unsafe { Bun__TypedFiles__notedTakeSorted(_.handle) },
        };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__TypedFiles__notedDestroy(h); }
        }
    }
}

pub fn warnAboutSkippedTypedFiles(option: []const u8, log: LogHandle) {
    let buf: [512]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "{s}: they do not support {s} yet",
        .{ SKIPPED_TYPED_FILES, option },
    ) catch SKIPPED_TYPED_FILES;
    unsafe { Bun__TypedFiles__logWarning(log, ptrOrNull(msg), msg.len); }
}

/// What costs a package its types in the build of a program that installs it.
fn firstError(report: ReportHandle): DiagnosticView {
    const count = unsafe { Bun__TypedFiles__reportDiagLen(report) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const diag = unsafe { Bun__TypedFiles__reportDiagAt(report, i) };
        const effect = unsafe { Bun__TypedFiles__effectOfDependencySource(diag.class_id, diag.category) };
        if (effect != @intFromEnum(DiagnosticEffect.Dropped)) {
            return diag;
        }
    }
    return DiagnosticView{
        found: false,
        class_id: 0,
        category: 0,
        path: RawSlice{ ptr: null, len: 0 },
        line: 0,
        column: 0,
        code: 0,
        text: RawSlice{ ptr: null, len: 0 },
    };
}

fn isStatedAsSourcesStateThem(key: []const u8): bool {
    for (name of STATED_AS_THE_SOURCES_STATE_THEM) {
        if (bytesEqual(key, name)) return true;
    }
    return false;
}

fn optionsThatTypesDependOn(project: ProjectHandle): CompilerOptions {
    const opts = unsafe { Bun__TypedFiles__projectOptionsView(project) };
    const under_strict_names: [8][]const u8 = [
        "strictNullChecks",
        "noImplicitAny",
        "noImplicitThis",
        "strictFunctionTypes",
        "strictBindCallApply",
        "strictBuiltinIteratorReturn",
        "strictPropertyInitialization",
        "useUnknownInCatchVariables",
    ];
    const under_strict_vals: [8]bool = [
        opts.strict_null_checks,
        opts.no_implicit_any,
        opts.no_implicit_this,
        opts.strict_function_types,
        opts.strict_bind_call_apply,
        opts.strict_builtin_iterator_return,
        opts.strict_property_initialization,
        opts.use_unknown_in_catch_variables,
    ];
    const beyond_strict_names: [2][]const u8 = [
        "exactOptionalPropertyTypes",
        "noUncheckedIndexedAccess",
    ];
    const beyond_strict_vals: [2]bool = [
        opts.exact_optional_property_types,
        opts.no_unchecked_indexed_access,
    ];

    let is_strict = false;
    let idx: usize = 0;
    while (idx < 8) : (idx += 1) {
        if (under_strict_vals[idx]) {
            is_strict = true;
            break;
        }
    }

    let stated = CompilerOptions.create();
    stated.pushBool("strict", is_strict);
    if (is_strict) {
        idx = 0;
        while (idx < 8) : (idx += 1) {
            if (!under_strict_vals[idx]) {
                stated.pushBool(under_strict_names[idx], false);
            }
        }
    }
    idx = 0;
    while (idx < 2) : (idx += 1) {
        if (beyond_strict_vals[idx]) {
            stated.pushBool(beyond_strict_names[idx], true);
        }
    }

    // Without `lib`, a target has a library of its own, which no `lib` can name.
    let is_default_lib = false;
    idx = 0;
    while (idx < opts.libs_len) : (idx += 1) {
        const lib_name = sliceFromRaw(unsafe { Bun__TypedFiles__projectLibAt(project, idx) });
        if (hasByteSuffix(lib_name, ".full")) {
            is_default_lib = true;
            break;
        }
    }
    if (!is_default_lib && opts.libs_len > 0) {
        unsafe { Bun__TypedFiles__optionsPushLibsFromProject(stated.handle, project); }
    }

    idx = 0;
    while (idx < opts.raw_options_len) : (idx += 1) {
        const raw_key = sliceFromRaw(unsafe { Bun__TypedFiles__projectRawOptionKeyAt(project, idx) });
        if (isStatedAsSourcesStateThem(raw_key)) {
            unsafe { Bun__TypedFiles__optionsPushRawFromProject(stated.handle, project, idx); }
        }
    }
    return stated;
}

fn optionsOfSources(cwd: RawSlice, has_tsconfig: bool, tsconfig: RawSlice): CompilerOptions {
    if (has_tsconfig) {
        const proj = ProjectGuard{
            handle: unsafe { Bun__TypedFiles__projectLoadForBuild(cwd, tsconfig) },
        };
        if (proj.handle != null) {
            let options = optionsThatTypesDependOn(proj.handle);
            options.setBoolIfPresent("useDefineForClassFields", true);
            return options;
        }
    }
    let fallback = CompilerOptions.create();
    fallback.pushBool("strict", true);
    fallback.setBoolIfPresent("useDefineForClassFields", true);
    return fallback;
}

pub fn warnUnlessPackageStates(
    outdir: []const u8,
    compiler_options: CompilerOptionsHandle,
    log: LogHandle,
) {
    const native_out = OwnedBytes{ raw: unsafe { Bun__TypedFiles__fromNative(rawFromSlice(outdir)) } };
    const proj = ProjectGuard{
        handle: unsafe { Bun__TypedFiles__projectLoadForAotPackage(rawFromSlice(native_out.slice())) },
    };
    if (proj.handle != null) {
        const stated = optionsThatTypesDependOn(proj.handle);
        if (stated.equals(compiler_options)) return;
    } else {
        let stated = CompilerOptions.create();
        stated.pushBool("strict", true);
        if (stated.equals(compiler_options)) return;
    }
    const wanted = OwnedBytes{ raw: unsafe { Bun__TypedFiles__optionsStringifyObject(compiler_options) } };
    let buf: [2048]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "package.json needs \"compilerOptions\": {s}: --aot type checks a package's .aot.ts files under them, and as strict without them",
        .{ wanted.slice() },
    ) catch "package.json needs matching compilerOptions for --aot";
    unsafe { Bun__TypedFiles__logWarning(log, ptrOrNull(msg), msg.len); }
}

fn warnSkipped(log: LogHandle, why: []const u8): TypedFiles {
    let buf: [1024]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..],
        "{s}: {s}",
        .{ SKIPPED_TYPED_FILES, why },
    ) catch SKIPPED_TYPED_FILES;
    unsafe { Bun__TypedFiles__logWarning(log, ptrOrNull(msg), msg.len); }
    return TypedFiles.empty();
}

fn runCheckLoop(
    asked: *const TypedFilesRequest!,
    tsconfig_path: RawSlice,
    tsconfig_text: RawSlice,
    typed: TextsHandle,
    declarations: TextsHandle,
    has_newest_lib: bool,
    newest_lib_path: RawSlice,
): ReportGuard {
    let rounds: u32 = 0;
    while (true) {
        const report = ReportGuard{
            handle: unsafe {
                Bun__TypedFiles__checkTypedRound(
                    asked,
                    tsconfig_path,
                    tsconfig_text,
                    typed,
                    declarations,
                    has_newest_lib,
                    newest_lib_path,
                    rawFromSlice(NEWEST_LIB_CONTENT),
                )
            },
        };
        rounds += 1;
        if (rounds == 3 || !unsafe { Bun__TypedFiles__annotateImplicitAny(typed, report.handle) }) {
            return report;
        }
    }
}

pub fn typedFilesForBuild(asked: *const TypedFilesRequest!, log: LogHandle): TypedFiles {
    const bundler_outdir = sliceFromRaw(unsafe { asked.outdir });
    const native_outdir_owned = OwnedBytes{
        raw: unsafe { Bun__TypedFiles__fromNative(asked.outdir) },
    };
    const outdir = native_outdir_owned.slice();
    const outdir_no_slash = stripByteSuffix(outdir, "/");

    let discovered_tsconfig = OwnedBytes{ raw: RawOwnedBytes{ ptr: null, len: 0, cap: 0 } };
    let has_sources_tsconfig = unsafe { asked.has_tsconfig };
    let sources_tsconfig = unsafe { asked.tsconfig };
    if (!has_sources_tsconfig) {
        discovered_tsconfig = OwnedBytes{
            raw: unsafe { Bun__TypedFiles__tsconfigOfSources(asked) },
        };
        if (!discovered_tsconfig.isEmpty()) {
            has_sources_tsconfig = true;
            sources_tsconfig = rawFromSlice(discovered_tsconfig.slice());
        }
    }

    let compiler_options = optionsOfSources(unsafe { asked.cwd }, has_sources_tsconfig, sources_tsconfig);
    const config_text_owned = OwnedBytes{
        raw: unsafe { Bun__TypedFiles__makeAotTsconfig(asked, rawFromSlice(outdir_no_slash), compiler_options.handle) },
    };

    let config_path_buf: [1024]u8 = undefined;
    const config_path = std.fmt.bufPrint(
        config_path_buf[0..],
        "{s}/tsconfig.aot.json",
        .{ outdir_no_slash },
    ) catch "tsconfig.aot.json";
    const bundler_config_path = OwnedBytes{
        raw: unsafe { Bun__TypedFiles__bundlerPath(rawFromSlice(config_path)) },
    };

    let newest_lib_buf: [1024]u8 = undefined;
    const newest_lib_path = std.fmt.bufPrint(
        newest_lib_buf[0..],
        "{s}/newest-lib.d.ts",
        .{ outdir_no_slash },
    ) catch "newest-lib.d.ts";

    const first_build = unsafe { Bun__TypedFiles__buildTypedFiles(rawFromSlice(outdir), asked, null) };
    let built_guard = BuiltGuard{ handle: first_build.handle };
    const first_err_owned = OwnedBytes{ raw: first_build.err_msg };

    let emitted_modules = ModuleTypesVecGuard{ handle: null };
    if (first_build.ok) {
        const emitted_texts = TextsGuard{
            handle: unsafe { Bun__TypedFiles__emittedDeclarationsOf(asked, built_guard.handle) },
        };
        if (unsafe { Bun__TypedFiles__textsLen(emitted_texts.handle) } > 0) {
            const noted = NotedModuleTypes.create();
            unsafe {
                Bun__TypedFiles__checkEmittedDeclarations(
                    asked,
                    has_sources_tsconfig,
                    sources_tsconfig,
                    emitted_texts.handle,
                    noted.handle,
                );
            }
            emitted_modules = noted.take();
        }
    }

    let second_err_owned = OwnedBytes{ raw: RawOwnedBytes{ ptr: null, len: 0, cap: 0 } };
    let build_ok = first_build.ok;
    if (emitted_modules.handle != null && unsafe { Bun__TypedFiles__moduleTypesVecLen(emitted_modules.handle) } > 0) {
        const second_build = unsafe {
            Bun__TypedFiles__buildTypedFiles(rawFromSlice(outdir), asked, emitted_modules.handle)
        };
        built_guard.~init();
        built_guard.handle = second_build.handle;
        second_err_owned.~init();
        second_err_owned.raw = second_build.err_msg;
        build_ok = second_build.ok;
    }

    if (!build_ok) {
        const why = if (!second_err_owned.isEmpty()) second_err_owned.slice() else first_err_owned.slice();
        return warnSkipped(log, why);
    }

    const typed_texts = unsafe { Bun__TypedFiles__builtTypedTexts(built_guard.handle) };
    const declarations = unsafe { Bun__TypedFiles__builtDeclarations(built_guard.handle) };
    const report = runCheckLoop(
        asked,
        rawFromSlice(bundler_config_path.slice()),
        rawFromSlice(config_text_owned.slice()),
        typed_texts,
        declarations,
        true,
        rawFromSlice(newest_lib_path),
    );

    const first = firstError(report.handle);
    if (first.found) {
        const bpath = OwnedBytes{ raw: unsafe { Bun__TypedFiles__bundlerPath(first.path) } };
        const full_path = bpath.slice();
        const sep = sliceFromRaw(unsafe { Bun__TypedFiles__pathSeparator() });
        let shown = full_path;
        if (inside := stripBytePrefix(full_path, bundler_outdir)) {
            if (trimmed := stripBytePrefix(inside, sep)) {
                shown = trimmed;
            } else {
                shown = inside;
            }
        }
        const err_line = firstLine(sliceFromRaw(first.text));
        const without_newest = runCheckLoop(
            asked,
            rawFromSlice(bundler_config_path.slice()),
            rawFromSlice(config_text_owned.slice()),
            typed_texts,
            declarations,
            false,
            RawSlice{ ptr: null, len: 0 },
        );
        const second_err = firstError(without_newest.handle);
        const under = if (!second_err.found)
            " under \"lib\": [\"esnext\"], which a project that installs the package may have"
        else
            "";
        let detail_buf: [1024]u8 = undefined;
        const detail = std.fmt.bufPrint(
            detail_buf[0..],
            "they have type errors{s}, the first at {s}:{d}:{d}: TS{d}: {s}",
            .{ under, shown, first.line, first.column, first.code, err_line },
        ) catch "they have type errors";
        return warnSkipped(log, detail);
    }

    if (unsafe { Bun__TypedFiles__reportIncompleteLen(report.handle) } > 0) {
        return warnSkipped(log, "they could not be type checked");
    }

    const collected = unsafe { Bun__TypedFiles__collectTypedFiles(built_guard.handle, asked) };
    return TypedFiles{
        files: collected,
        compiler_options: compiler_options.takeHandle(),
    };
}
