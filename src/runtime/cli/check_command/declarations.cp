// Source: bun-v1.5.0 src/runtime/cli/check_command/declarations.rs | Eco: decouple

//! Declaration file emission (`bun build --dts` / `Bun.build({ dts: true })`) and module type collection.

pub type LogHandle = *!?;
pub type TypeCheckedHandle = *!?;
pub type CheckerHandle = *!?;
pub type ReportHandle = *!?;
pub type DeclarationsHandle = *!?;
pub type DescribedHandle = *!?;
pub type LinkageHandle = *!?;
pub type BuildFilesHandle = *!?;
pub type NotedModuleTypesHandle = *!?;
pub type ModuleTypesVecHandle = *!?;
pub type KillSwitchHandle = *!?;
pub type EmittedMapHandle = *!?;
pub type DescribedMapHandle = *!?;
pub type DeclFileHandle = *!?;
pub type DeclFileVecHandle = *!?;
pub type PathSetHandle = *!?;
pub type PathVecHandle = *!?;
pub type ExportsVecHandle = *!?;
pub type OutdirHandle = *!?;
pub type EntryPointVecHandle = *!?;
pub type CommandLineHandle = *!?;
pub type ScriptKindMapHandle = *!?;

/// A package without a configuration file is written for every runtime: it gets the globals that all of them have.
pub const LIBS_WITHOUT_CONFIGURATION: [2][]const u8 = [
    "--lib",
    "esnext,dom,dom.iterable,dom.asynciterable",
];

/// "'{0}' was also declared here.", "and here."
pub const ALSO_DECLARED: [2]u32 = [ 6203, 6204 ];

/// "Cannot find module", its two forms for a missing extension, and "Could not find a declaration file".
pub const MODULE_HAS_NO_TYPES: [4]u32 = [ 2307, 2834, 2835, 7016 ];

/// TypeScript also says so for `a.#b` in unchecked JavaScript if JSDoc gives `a` another type. The bundler checks it.
pub const PRIVATE_FIELD_IS_NOT_DECLARED: u32 = 1111;

pub const VALUE_TSCONFIG_JSON: []const u8 =
    "{\"compilerOptions\":{\"strict\":true,\"module\":\"preserve\",\"lib\":[\"es5\"],\"types\":[]}}";

pub enum OriginKind: u8 {
    Imported = 0,
    NamedByTypes = 1,
    HandWritten = 2,
    InOutdir = 3,
    Described = 4,
}

pub enum EntryKind: u8 {
    Source = 0,
    /// One of `TypeChecked::values`.
    Value = 1,
}

pub enum ExportKind: u8 {
    OwnValue = 0,
    Type = 1,
    ValueAsType = 2,
    ConstEnum = 3,
    Other = 4,
}

pub enum DiagnosticClass: u8 {
    DeclarationFile = 0,
    Other = 1,
}

pub enum DiagnosticCategory: u8 {
    Error = 0,
    Warning = 1,
    Suggestion = 2,
    Message = 3,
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

@c pub struct DiagSummary {
    found: bool,
    category: u8,
    class_id: u8,
    code: u32,
    path: RawSlice,
    related_len: usize,
}

@c pub struct RelatedDiag {
    code: u32,
    path: RawSlice,
}

@c pub struct NextProjectResult {
    found: bool,
    has_project: bool,
    project: RawOwnedBytes,
    roots: PathVecHandle,
}

pub @c {
    fn Bun__Decl__freeOwnedBytes(ptr: ([*]u8!)?, cap: usize);

    // Global stores
    fn Bun__Decl__takeEmittedFiles(): DeclFileVecHandle;
    fn Bun__Decl__setEmittedFiles(files: DeclFileVecHandle);
    fn Bun__Decl__takeModuleTypes(): ModuleTypesVecHandle;
    fn Bun__Decl__setModuleTypes(types: ModuleTypesVecHandle);

    // External code / KillSwitch
    fn Bun__Decl__commandRunsExternalCode(): bool;
    fn Bun__Decl__killSwitchCreateDefault(): KillSwitchHandle;
    fn Bun__Decl__killSwitchFromCompletion(checked: TypeCheckedHandle): KillSwitchHandle;
    fn Bun__Decl__killSwitchDestroy(ks: KillSwitchHandle);

    // TypeChecked accessors
    fn Bun__Decl__checkedCwd(checked: TypeCheckedHandle): RawSlice;
    fn Bun__Decl__checkedHasTsconfig(checked: TypeCheckedHandle): bool;
    fn Bun__Decl__checkedTsconfig(checked: TypeCheckedHandle): RawSlice;
    fn Bun__Decl__checkedOutdir(checked: TypeCheckedHandle): RawSlice;
    fn Bun__Decl__checkedHasRootDir(checked: TypeCheckedHandle): bool;
    fn Bun__Decl__checkedRootDir(checked: TypeCheckedHandle): RawSlice;
    fn Bun__Decl__checkedLinkageOf(checked: TypeCheckedHandle): LinkageHandle;
    fn Bun__Decl__checkedEntryPointsLen(checked: TypeCheckedHandle): usize;
    fn Bun__Decl__checkedEntryPointAt(checked: TypeCheckedHandle, idx: usize): RawSlice;
    fn Bun__Decl__checkedValuesLen(checked: TypeCheckedHandle): usize;
    fn Bun__Decl__checkedValuePathAt(checked: TypeCheckedHandle, idx: usize): RawSlice;
    fn Bun__Decl__checkedValueJsonAt(checked: TypeCheckedHandle, idx: usize): RawSlice;
    fn Bun__Decl__checkedPrepareSources(checked: TypeCheckedHandle, out_script_kinds: *ScriptKindMapHandle!): usize;
    fn Bun__Decl__checkedIsSource(checked: TypeCheckedHandle, script_kinds: ScriptKindMapHandle, path: RawSlice): bool;
    fn Bun__Decl__scriptKindMapDestroy(map: ScriptKindMapHandle);
    fn Bun__Decl__checkedPushDeclaredExport(
        checked: TypeCheckedHandle,
        entry_point: RawSlice,
        decl_file: DeclFileHandle,
    );

    // Entry point / host utilities
    fn Bun__Decl__checkEntryPointDirs(cwd: RawSlice, paths: PathVecHandle, log: LogHandle): bool;
    fn Bun__Decl__pathResolve(cwd: RawSlice, rel: RawSlice): RawOwnedBytes;
    fn Bun__Decl__bundlerPath(path: RawSlice): RawOwnedBytes;
    fn Bun__Decl__isJavascript(path: RawSlice): bool;
    fn Bun__Decl__isDeclarationFileName(path: RawSlice): bool;
    fn Bun__Decl__declarationFileBeside(path: RawSlice): RawOwnedBytes;
    fn Bun__Decl__hasTsconfigOfPackage(path: RawSlice): bool;
    fn Bun__Decl__packageAroundEqual(a: RawSlice, b: RawSlice): bool;
    fn Bun__Decl__fileExists(path: RawSlice): bool;
    fn Bun__Decl__containsPath(dir: RawSlice, path: RawSlice, case_sensitive: bool): bool;

    // Outdir
    fn Bun__Decl__outdirOpen(cwd: RawSlice, outdir: RawSlice): OutdirHandle;
    fn Bun__Decl__outdirDestroy(handle: OutdirHandle);
    fn Bun__Decl__outdirPathOf(handle: OutdirHandle, file: RawSlice): RawOwnedBytes;
    fn Bun__Decl__realDirectory(path: RawSlice): RawOwnedBytes;

    // BuildFiles & CommandLine
    fn Bun__Decl__parseCommandLine(cwd: RawSlice, include_default_libs: bool): CommandLineHandle;
    fn Bun__Decl__commandLineDestroy(handle: CommandLineHandle);
    fn Bun__Decl__buildFilesCreate(
        cwd: RawSlice,
        outdir: RawSlice,
        entries: EntryPointVecHandle,
        checked: TypeCheckedHandle,
    ): BuildFilesHandle;
    fn Bun__Decl__buildFilesDestroy(handle: BuildFilesHandle);
    fn Bun__Decl__buildFilesOutputDirLen(handle: BuildFilesHandle): usize;
    fn Bun__Decl__buildFilesOutputDirAt(handle: BuildFilesHandle, idx: usize): RawSlice;

    // EntryPoints collection
    fn Bun__Decl__entryPointsCreate(): EntryPointVecHandle;
    fn Bun__Decl__entryPointsDestroy(handle: EntryPointVecHandle);
    fn Bun__Decl__entryPointsLen(handle: EntryPointVecHandle): usize;
    fn Bun__Decl__entryPointsPush(
        handle: EntryPointVecHandle,
        as_written: RawSlice,
        source: RawSlice,
        kind: u8,
    );
    fn Bun__Decl__entryPointsPopulateHandWritten(
        handle: EntryPointVecHandle,
        cwd: RawSlice,
        outdir_raw: RawSlice,
        has_root_dir: bool,
        root_dir: RawSlice,
        is_only: bool,
        writes_package_json: bool,
        build_files: BuildFilesHandle,
        outdir: OutdirHandle,
    );
    fn Bun__Decl__entryPointsCollectInitialRoots(handle: EntryPointVecHandle): PathVecHandle;
    fn Bun__Decl__entryPointHasTypesIn(handle: EntryPointVecHandle, idx: usize, path: RawSlice, checker: CheckerHandle): bool;
    fn Bun__Decl__entryPointSourceAt(handle: EntryPointVecHandle, idx: usize): RawSlice;
    fn Bun__Decl__entryPointAsWrittenAt(handle: EntryPointVecHandle, idx: usize): RawSlice;

    // PathVec & PathSet
    fn Bun__Decl__pathVecCreate(): PathVecHandle;
    fn Bun__Decl__pathVecDestroy(handle: PathVecHandle);
    fn Bun__Decl__pathVecLen(handle: PathVecHandle): usize;
    fn Bun__Decl__pathVecAt(handle: PathVecHandle, idx: usize): RawSlice;
    fn Bun__Decl__pathVecPush(handle: PathVecHandle, path: RawSlice);

    fn Bun__Decl__pathSetCreate(): PathSetHandle;
    fn Bun__Decl__pathSetDestroy(handle: PathSetHandle);
    fn Bun__Decl__pathSetInsert(handle: PathSetHandle, path: RawSlice): bool;
    fn Bun__Decl__pathSetContains(handle: PathSetHandle, path: RawSlice): bool;

    // DeclarationFile & maps
    fn Bun__Decl__declFileCreate(
        source: RawSlice,
        declarations: DeclarationsHandle,
        origin_kind: u8,
        origin_data: RawSlice,
        described: DescribedHandle,
    ): DeclFileHandle;
    fn Bun__Decl__declFileDestroy(handle: DeclFileHandle);
    fn Bun__Decl__declFileRewriteImports(handle: DeclFileHandle);
    fn Bun__Decl__declFileHasDefaultExport(handle: DeclFileHandle): bool;
    fn Bun__Decl__declFileHasDefaultForModule(handle: DeclFileHandle): bool;
    fn Bun__Decl__declFileSource(handle: DeclFileHandle): RawSlice;
    fn Bun__Decl__declFileOriginKind(handle: DeclFileHandle): u8;
    fn Bun__Decl__declFileSetOriginKind(handle: DeclFileHandle, kind: u8);
    fn Bun__Decl__declFileSetInBundle(handle: DeclFileHandle, in_bundle: bool);
    fn Bun__Decl__declFileContainsEntryPoint(handle: DeclFileHandle, source: RawSlice): bool;

    fn Bun__Decl__declFileVecCreate(cap: usize): DeclFileVecHandle;
    fn Bun__Decl__declFileVecDestroy(handle: DeclFileVecHandle);
    fn Bun__Decl__declFileVecLen(handle: DeclFileVecHandle): usize;
    fn Bun__Decl__declFileVecAt(handle: DeclFileVecHandle, idx: usize): DeclFileHandle;
    fn Bun__Decl__declFileVecSortFrom(handle: DeclFileVecHandle, first: usize);
    fn Bun__Decl__declFileVecMergeInferred(handle: DeclFileVecHandle, inferred: DeclFileVecHandle);

    fn Bun__Decl__emittedMapCreate(): EmittedMapHandle;
    fn Bun__Decl__emittedMapDestroy(handle: EmittedMapHandle);
    fn Bun__Decl__emittedMapSnapshotKeys(handle: EmittedMapHandle): PathSetHandle;
    fn Bun__Decl__emittedMapTakeInto(
        handle: EmittedMapHandle,
        imported: PathSetHandle,
        checked: TypeCheckedHandle,
        module_types: ModuleTypesVecHandle,
        out_files: DeclFileVecHandle,
    );

    fn Bun__Decl__describedMapCreate(): DescribedMapHandle;
    fn Bun__Decl__describedMapDestroy(handle: DescribedMapHandle);
    fn Bun__Decl__describedMapDrainInto(handle: DescribedMapHandle, out_files: DeclFileVecHandle);

    fn Bun__Decl__findNeeded(emitted: EmittedMapHandle, described: DescribedMapHandle): PathSetHandle;
    fn Bun__Decl__nextProjectToCheck(
        emitted: EmittedMapHandle,
        described: DescribedMapHandle,
        tried: PathSetHandle,
    ): NextProjectResult;

    // NotedModuleTypes
    fn Bun__Decl__notedCreate(): NotedModuleTypesHandle;
    fn Bun__Decl__notedDestroy(handle: NotedModuleTypesHandle);
    fn Bun__Decl__notedTake(handle: NotedModuleTypesHandle): ModuleTypesVecHandle;

    // Checker pass & value description
    fn Bun__Decl__runCheckPass(
        checked: TypeCheckedHandle,
        script_kinds: ScriptKindMapHandle,
        command_line: CommandLineHandle,
        build_files: BuildFilesHandle,
        entries: EntryPointVecHandle,
        outdir: OutdirHandle,
        emitted: EmittedMapHandle,
        described: DescribedMapHandle,
        content_mappers: KillSwitchHandle,
        has_project: bool,
        project: RawSlice,
        roots: PathVecHandle,
        module_types: NotedModuleTypesHandle,
    ): ReportHandle;
    fn Bun__Decl__describeValues(
        cwd: RawSlice,
        checked: TypeCheckedHandle,
        value_indices_ptr: ([*]const usize!)?,
        value_indices_len: usize,
    ): DeclFileVecHandle;

    // Report filtering & logging
    fn Bun__Decl__reportDestroy(report: ReportHandle);
    fn Bun__Decl__reportIsOk(report: ReportHandle): bool;
    fn Bun__Decl__reportCaseSensitive(report: ReportHandle): bool;
    fn Bun__Decl__reportDiagLen(report: ReportHandle): usize;
    fn Bun__Decl__reportDiagAt(report: ReportHandle, idx: usize): DiagSummary;
    fn Bun__Decl__reportDiagRelatedAt(report: ReportHandle, diag_idx: usize, rel_idx: usize): RelatedDiag;
    fn Bun__Decl__reportDropDiagAt(report: ReportHandle, idx: usize);
    fn Bun__Decl__reportRetainIncompleteNotIn(report: ReportHandle, finished: PathSetHandle);
    fn Bun__Decl__reportAddToLog(report: ReportHandle, log: LogHandle);

    // Low-level emission helpers
    fn Bun__Decl__emitFile(
        checker: CheckerHandle,
        file_id: u32,
        entries: EntryPointVecHandle,
        outdir: OutdirHandle,
        described: DescribedMapHandle,
        linkage_of: LinkageHandle,
        emitted: EmittedMapHandle,
    ): bool;
    fn Bun__Decl__describeByName(
        checker: CheckerHandle,
        file_id: u32,
        entry_idx: usize,
        entries: EntryPointVecHandle,
        described: DescribedMapHandle,
        linkage_of: LinkageHandle,
    ): bool;
    fn Bun__Decl__describeImports(
        checker: CheckerHandle,
        owner_file_id: u32,
        importer: DeclFileHandle,
        described: DescribedMapHandle,
        linkage_of: LinkageHandle,
    );
}

fn toRawSlice(s: []const u8): RawSlice {
    if (s.len == 0) {
        return RawSlice{ ptr: null, len: 0 }
    }
    return RawSlice{ ptr: s.ptr, len: s.len }
}

fn fromRawSlice(r: RawSlice): []const u8 {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] }
    }
    return "";
}

fn containsU32(list: []const u32, target: u32): bool {
    for (item of list) {
        if (item == target) return true;
    }
    return false;
}

pub struct OwnedBytes {
    ptr: ([*]u8!)?,
    len: usize,
    cap: usize,

    static fn fromRaw(raw: RawOwnedBytes): OwnedBytes {
        return OwnedBytes{ ptr: raw.ptr, len: raw.len, cap: raw.cap }
    }

    fn asSlice(): []const u8 {
        if (_.len == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len] }
        }
        return "";
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    ~init() {
        if (_.ptr != null && _.cap > 0) {
            unsafe {
                Bun__Decl__freeOwnedBytes(_.ptr, _.cap);
            }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub struct DeclarationFile {
    handle: DeclFileHandle,

    static fn create(
        source_path: []const u8,
        declarations: DeclarationsHandle,
        origin_kind: OriginKind,
        origin_data: []const u8,
        described: DescribedHandle,
    ): DeclarationFile {
        const h = unsafe {
            Bun__Decl__declFileCreate(
                toRawSlice(source_path),
                declarations,
                @intFromEnum(origin_kind),
                toRawSlice(origin_data),
                described,
            )
        }
        let file = DeclarationFile{ handle: h }
        file.rewriteImports();
        return file;
    }

    fn rewriteImports(*_) {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__declFileRewriteImports(_.handle);
            }
        }
    }

    fn hasDefaultExport(): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__Decl__declFileHasDefaultExport(_.handle) }
    }

    fn hasDefaultForModule(): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__Decl__declFileHasDefaultForModule(_.handle) }
    }

    fn source(): []const u8 {
        if (_.handle == null) return "";
        return fromRawSlice(unsafe { Bun__Decl__declFileSource(_.handle) });
    }

    fn releaseHandle(*_): DeclFileHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__declFileDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

pub struct Outdir {
    handle: OutdirHandle,

    static fn open(cwd: []const u8, outdir: []const u8): Outdir {
        const h = unsafe { Bun__Decl__outdirOpen(toRawSlice(cwd), toRawSlice(outdir)) }
        return Outdir{ handle: h }
    }

    fn pathOf(file: []const u8): OwnedBytes {
        if (_.handle == null) {
            return OwnedBytes{ ptr: null, len: 0, cap: 0 }
        }
        return OwnedBytes.fromRaw(unsafe { Bun__Decl__outdirPathOf(_.handle, toRawSlice(file)) });
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__outdirDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct KillSwitchGuard {
    handle: KillSwitchHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__killSwitchDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct ScriptKindMapGuard {
    handle: ScriptKindMapHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__scriptKindMapDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct PathVecGuard {
    handle: PathVecHandle,

    static fn create(): PathVecGuard {
        return PathVecGuard{ handle: unsafe { Bun__Decl__pathVecCreate() } }
    }

    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Decl__pathVecLen(_.handle) }
    }

    fn at(idx: usize): []const u8 {
        if (_.handle == null) return "";
        return fromRawSlice(unsafe { Bun__Decl__pathVecAt(_.handle, idx) });
    }

    fn push(*_, path: []const u8) {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__pathVecPush(_.handle, toRawSlice(path));
            }
        }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__pathVecDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct PathSetGuard {
    handle: PathSetHandle,

    static fn create(): PathSetGuard {
        return PathSetGuard{ handle: unsafe { Bun__Decl__pathSetCreate() } }
    }

    fn contains(path: []const u8): bool {
        if (_.handle == null) return false;
        return unsafe { Bun__Decl__pathSetContains(_.handle, toRawSlice(path)) }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__pathSetDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct EntryPointVecGuard {
    handle: EntryPointVecHandle,

    static fn create(): EntryPointVecGuard {
        return EntryPointVecGuard{ handle: unsafe { Bun__Decl__entryPointsCreate() } }
    }

    fn len(): usize {
        if (_.handle == null) return 0;
        return unsafe { Bun__Decl__entryPointsLen(_.handle) }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__entryPointsDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct CommandLineGuard {
    handle: CommandLineHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__commandLineDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct BuildFilesGuard {
    handle: BuildFilesHandle,

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__buildFilesDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct EmittedMapGuard {
    handle: EmittedMapHandle,

    static fn create(): EmittedMapGuard {
        return EmittedMapGuard{ handle: unsafe { Bun__Decl__emittedMapCreate() } }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__emittedMapDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct DescribedMapGuard {
    handle: DescribedMapHandle,

    static fn create(): DescribedMapGuard {
        return DescribedMapGuard{ handle: unsafe { Bun__Decl__describedMapCreate() } }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__describedMapDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct NotedModuleTypesGuard {
    handle: NotedModuleTypesHandle,

    static fn create(): NotedModuleTypesGuard {
        return NotedModuleTypesGuard{ handle: unsafe { Bun__Decl__notedCreate() } }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__notedDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct DeclFileVecGuard {
    handle: DeclFileVecHandle,

    fn release(*_): DeclFileVecHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__declFileVecDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

struct ReportGuard {
    handle: ReportHandle,

    fn isOk(): bool {
        if (_.handle == null) return true;
        return unsafe { Bun__Decl__reportIsOk(_.handle) }
    }

    ~init() {
        if (_.handle != null) {
            unsafe {
                Bun__Decl__reportDestroy(_.handle);
            }
            _.handle = null;
        }
    }
}

pub fn takeDeclarationFiles(): DeclFileVecHandle {
    return unsafe { Bun__Decl__takeEmittedFiles() }
}

pub fn takeModuleTypes(): ModuleTypesVecHandle {
    return unsafe { Bun__Decl__takeModuleTypes() }
}

/// `BundleOptions::type_check` for `bun build --dts`.
pub fn checkAndEmitDeclarationsForBuildCommand(
    checked: TypeCheckedHandle,
    log: LogHandle,
    writes_package_json: bool,
): bool {
    let ks = KillSwitchGuard{ handle: null }
    if (unsafe { Bun__Decl__commandRunsExternalCode() }) {
        ks.handle = unsafe { Bun__Decl__killSwitchCreateDefault() }
    }
    return emitDeclarations(checked, log, writes_package_json, ks.handle);
}

/// `BundleOptions::type_check` for `Bun.build({ dts: true })`.
pub fn checkAndEmitDeclarations(
    checked: TypeCheckedHandle,
    log: LogHandle,
    writes_package_json: bool,
): bool {
    return emitDeclarations(checked, log, writes_package_json, null);
}

/// `checkAndEmitDeclarations` with `check: { runExternalCode: true }`.
pub fn checkAndEmitDeclarationsWithExternalCode(
    checked: TypeCheckedHandle,
    log: LogHandle,
    writes_package_json: bool,
): bool {
    const ks = KillSwitchGuard{
        handle: unsafe { Bun__Decl__killSwitchFromCompletion(checked) },
    }
    return emitDeclarations(checked, log, writes_package_json, ks.handle);
}

/// TypeScript takes `a.d.ts` for the types of `a.js`.
pub fn declarationFileBeside(path: []const u8): OwnedBytes {
    return OwnedBytes.fromRaw(unsafe { Bun__Decl__declarationFileBeside(toRawSlice(path)) });
}

pub fn bundlerPath(path: []const u8): OwnedBytes {
    return OwnedBytes.fromRaw(unsafe { Bun__Decl__bundlerPath(toRawSlice(path)) });
}

pub fn realDirectory(path: []const u8): OwnedBytes {
    return OwnedBytes.fromRaw(unsafe { Bun__Decl__realDirectory(toRawSlice(path)) });
}

fn areBeside(a: []const u8, b: []const u8): bool {
    const beside = declarationFileBeside(a);
    if (beside.isEmpty()) return false;
    return std.mem.eql(u8, beside.asSlice(), b);
}

fn filterReportDiagnostics(
    report: ReportHandle,
    finished: PathSetHandle,
    build_files: BuildFilesHandle,
    entries: EntryPointVecHandle,
    emitted: EmittedMapHandle,
    described: DescribedMapHandle,
    first_root: []const u8,
    has_module_types: bool,
) {
    const case_sensitive = unsafe { Bun__Decl__reportCaseSensitive(report) }
    const out_dirs_len = unsafe { Bun__Decl__buildFilesOutputDirLen(build_files) }
    const entries_len = unsafe { Bun__Decl__entryPointsLen(entries) }

    const needed = PathSetGuard{
        handle: unsafe { Bun__Decl__findNeeded(emitted, described) },
    }

    const diag_len = unsafe { Bun__Decl__reportDiagLen(report) }
    let idx = diag_len;
    while (idx > 0) {
        idx -= 1;
        const diag = unsafe { Bun__Decl__reportDiagAt(report, idx) }
        if (!diag.found) continue;
        const diag_path = fromRawSlice(diag.path);

        let keep = true;
        if (unsafe { Bun__Decl__pathSetContains(finished, diag.path) }) {
            keep = false;
        }
        if (keep && diag.code == PRIVATE_FIELD_IS_NOT_DECLARED) {
            keep = false;
        }
        if (keep && diag.related_len > 0) {
            let twins: usize = 0;
            let rest: usize = 0;
            let r: usize = 0;
            while (r < diag.related_len) : (r += 1) {
                const rel = unsafe { Bun__Decl__reportDiagRelatedAt(report, idx, r) }
                if (containsU32(ALSO_DECLARED[0..], rel.code)) {
                    const rel_path = fromRawSlice(rel.path);
                    if (areBeside(diag_path, rel_path) || areBeside(rel_path, diag_path)) {
                        twins += 1;
                    } else {
                        rest += 1;
                    }
                }
            }
            if (twins > 0 && rest == 0) {
                keep = false;
            }
        }
        if (keep && containsU32(MODULE_HAS_NO_TYPES[0..], diag.code) && unsafe { Bun__Decl__isDeclarationFileName(diag.path) }) {
            let in_only_outputs = false;
            let od: usize = 0;
            while (od < out_dirs_len) : (od += 1) {
                const dir = unsafe { Bun__Decl__buildFilesOutputDirAt(build_files, od) }
                let has_entry = false;
                let ei: usize = 0;
                while (ei < entries_len) : (ei += 1) {
                    const src = unsafe { Bun__Decl__entryPointSourceAt(entries, ei) }
                    if (unsafe { Bun__Decl__containsPath(dir, src, case_sensitive) }) {
                        has_entry = true;
                        break;
                    }
                }
                if (!has_entry && unsafe { Bun__Decl__containsPath(dir, diag.path, case_sensitive) }) {
                    in_only_outputs = true;
                    break;
                }
            }
            if (in_only_outputs) {
                keep = false;
            }
        }
        if (keep) {
            const bpath = bundlerPath(diag_path);
            const bpath_raw = toRawSlice(bpath.asSlice());
            if (diag.class_id == @intFromEnum(DiagnosticClass.DeclarationFile)) {
                if (unsafe { Bun__Decl__isJavascript(bpath_raw) } && !needed.contains(bpath.asSlice())) {
                    keep = false;
                }
            } else {
                if (!has_module_types && !unsafe { Bun__Decl__packageAroundEqual(bpath_raw, toRawSlice(first_root)) }) {
                    keep = false;
                }
            }
        }
        if (!keep) {
            unsafe {
                Bun__Decl__reportDropDiagAt(report, idx);
            }
        }
    }

    unsafe {
        Bun__Decl__reportRetainIncompleteNotIn(report, finished);
    }
}

fn addToLog(report: ReportHandle, log: LogHandle) {
    if (report == null || log == null) return;
    unsafe {
        Bun__Decl__reportAddToLog(report, log);
    }
}

fn emitDeclarations(
    checked: TypeCheckedHandle,
    log: LogHandle,
    writes_package_json: bool,
    content_mappers: KillSwitchHandle,
): bool {
    const cwd = fromRawSlice(unsafe { Bun__Decl__checkedCwd(checked) });
    const has_tsconfig = unsafe { Bun__Decl__checkedHasTsconfig(checked) }
    const tsconfig = fromRawSlice(unsafe { Bun__Decl__checkedTsconfig(checked) });
    const outdir_slice = fromRawSlice(unsafe { Bun__Decl__checkedOutdir(checked) });
    const has_root_dir = unsafe { Bun__Decl__checkedHasRootDir(checked) }
    const root_dir = fromRawSlice(unsafe { Bun__Decl__checkedRootDir(checked) });

    let sk_handle: ScriptKindMapHandle = null;
    * = unsafe { Bun__Decl__checkedPrepareSources(checked, &sk_handle) }
    const script_kinds = ScriptKindMapGuard{ handle: sk_handle }

    let source_paths = PathVecGuard.create();
    const ep_total = unsafe { Bun__Decl__checkedEntryPointsLen(checked) }
    let i: usize = 0;
    while (i < ep_total) : (i += 1) {
        const ep = unsafe { Bun__Decl__checkedEntryPointAt(checked, i) }
        if (unsafe { Bun__Decl__checkedIsSource(checked, script_kinds.handle, ep) }) {
            source_paths.push(fromRawSlice(ep));
        }
    }

    let value_indices: [256]usize = undefined;
    let value_count: usize = 0;
    const val_total = unsafe { Bun__Decl__checkedValuesLen(checked) }
    let vi: usize = 0;
    while (vi < val_total) : (vi += 1) {
        const vp = unsafe { Bun__Decl__checkedValuePathAt(checked, vi) }
        if (!unsafe { Bun__Decl__checkedIsSource(checked, script_kinds.handle, vp) }) {
            if (value_count < 256) {
                value_indices[value_count] = vi;
                value_count += 1;
            }
        }
    }

    const source_paths_len = source_paths.len();
    if (source_paths_len == 0 && value_count == 0) {
        return true;
    }
    if (source_paths_len > 0 && !unsafe { Bun__Decl__checkEntryPointDirs(toRawSlice(cwd), source_paths.handle, log) }) {
        return false;
    }

    const is_only = source_paths_len == 1;
    const entries = EntryPointVecGuard.create();
    let si: usize = 0;
    while (si < source_paths_len) : (si += 1) {
        const as_written = source_paths.at(si);
        const resolved = OwnedBytes.fromRaw(unsafe { Bun__Decl__pathResolve(toRawSlice(cwd), toRawSlice(as_written)) });
        unsafe {
            Bun__Decl__entryPointsPush(entries.handle, toRawSlice(as_written), toRawSlice(resolved.asSlice()), @intFromEnum(EntryKind.Source));
        }
    }
    let vj: usize = 0;
    while (vj < value_count) : (vj += 1) {
        const vp = unsafe { Bun__Decl__checkedValuePathAt(checked, value_indices[vj]) }
        const resolved = OwnedBytes.fromRaw(unsafe { Bun__Decl__pathResolve(toRawSlice(cwd), vp) });
        unsafe {
            Bun__Decl__entryPointsPush(entries.handle, vp, toRawSlice(resolved.asSlice()), @intFromEnum(EntryKind.Value));
        }
    }

    let has_configuration = has_tsconfig;
    if (!has_configuration) {
        const total_entries = entries.len();
        let ei: usize = 0;
        while (ei < total_entries) : (ei += 1) {
            const src = unsafe { Bun__Decl__entryPointSourceAt(entries.handle, ei) }
            if (unsafe { Bun__Decl__hasTsconfigOfPackage(src) }) {
                has_configuration = true;
                break;
            }
        }
    }

    const command_line = CommandLineGuard{
        handle: unsafe { Bun__Decl__parseCommandLine(toRawSlice(cwd), !has_configuration) },
    }
    const build_files = BuildFilesGuard{
        handle: unsafe { Bun__Decl__buildFilesCreate(toRawSlice(cwd), toRawSlice(outdir_slice), entries.handle, checked) },
    }
    const outdir = Outdir.open(cwd, outdir_slice);
    unsafe {
        Bun__Decl__entryPointsPopulateHandWritten(
            entries.handle,
            toRawSlice(cwd),
            toRawSlice(outdir_slice),
            has_root_dir,
            toRawSlice(root_dir),
            is_only,
            writes_package_json,
            build_files.handle,
            outdir.handle,
        );
    }

    const emitted = EmittedMapGuard.create();
    const described = DescribedMapGuard.create();
    const initial_roots = PathVecGuard{
        handle: unsafe { Bun__Decl__entryPointsCollectInitialRoots(entries.handle) },
    }
    const module_types = NotedModuleTypesGuard.create();

    if (initial_roots.len() > 0) {
        const finished = PathSetGuard{
            handle: unsafe { Bun__Decl__emittedMapSnapshotKeys(emitted.handle) },
        }
        const report = ReportGuard{
            handle: unsafe {
                Bun__Decl__runCheckPass(
                    checked,
                    script_kinds.handle,
                    command_line.handle,
                    build_files.handle,
                    entries.handle,
                    outdir.handle,
                    emitted.handle,
                    described.handle,
                    content_mappers,
                    has_tsconfig,
                    toRawSlice(tsconfig),
                    initial_roots.handle,
                    module_types.handle,
                )
            },
        }
        filterReportDiagnostics(
            report.handle,
            finished.handle,
            build_files.handle,
            entries.handle,
            emitted.handle,
            described.handle,
            initial_roots.at(0),
            true,
        );
        addToLog(report.handle, log);
        if (!report.isOk()) {
            return false;
        }
    }

    const imported = PathSetGuard{
        handle: unsafe { Bun__Decl__emittedMapSnapshotKeys(emitted.handle) },
    }
    const tried = PathSetGuard.create();

    while (true) {
        const next_proj = unsafe { Bun__Decl__nextProjectToCheck(emitted.handle, described.handle, tried.handle) }
        if (!next_proj.found) break;
        const proj_owned = OwnedBytes.fromRaw(next_proj.project);
        const proj_roots = PathVecGuard{ handle: next_proj.roots }
        const finished = PathSetGuard{
            handle: unsafe { Bun__Decl__emittedMapSnapshotKeys(emitted.handle) },
        }
        const report = ReportGuard{
            handle: unsafe {
                Bun__Decl__runCheckPass(
                    checked,
                    script_kinds.handle,
                    command_line.handle,
                    build_files.handle,
                    entries.handle,
                    outdir.handle,
                    emitted.handle,
                    described.handle,
                    content_mappers,
                    next_proj.has_project,
                    toRawSlice(proj_owned.asSlice()),
                    proj_roots.handle,
                    null,
                )
            },
        }
        const first_root = if (proj_roots.len() > 0) proj_roots.at(0) else "";
        filterReportDiagnostics(
            report.handle,
            finished.handle,
            build_files.handle,
            entries.handle,
            emitted.handle,
            described.handle,
            first_root,
            false,
        );
        if (!report.isOk()) {
            addToLog(report.handle, log);
            return false;
        }
    }

    const taken_module_types = unsafe { Bun__Decl__notedTake(module_types.handle) }
    let files = DeclFileVecGuard{
        handle: unsafe { Bun__Decl__declFileVecCreate(0) },
    }
    unsafe {
        Bun__Decl__emittedMapTakeInto(emitted.handle, imported.handle, checked, taken_module_types, files.handle);
        Bun__Decl__setModuleTypes(taken_module_types);
    }

    const first_described = unsafe { Bun__Decl__declFileVecLen(files.handle) }
    unsafe {
        Bun__Decl__describedMapDrainInto(described.handle, files.handle);
        Bun__Decl__declFileVecSortFrom(files.handle, first_described);
    }

    if (value_count > 0) {
        const inferred = DeclFileVecGuard{
            handle: unsafe {
                Bun__Decl__describeValues(
                    toRawSlice(cwd),
                    checked,
                    value_indices[0..].ptr,
                    value_count,
                )
            },
        }
        unsafe {
            Bun__Decl__declFileVecMergeInferred(files.handle, inferred.handle);
        }
    }

    const files_len = unsafe { Bun__Decl__declFileVecLen(files.handle) }
    const entries_len = entries.len();
    let fi: usize = 0;
    while (fi < files_len) : (fi += 1) {
        const df = unsafe { Bun__Decl__declFileVecAt(files.handle, fi) }
        let ei: usize = 0;
        while (ei < entries_len) : (ei += 1) {
            const ep_src = unsafe { Bun__Decl__entryPointSourceAt(entries.handle, ei) }
            if (unsafe { Bun__Decl__declFileContainsEntryPoint(df, ep_src) }) {
                const ep_written = unsafe { Bun__Decl__entryPointAsWrittenAt(entries.handle, ei) }
                unsafe {
                    Bun__Decl__checkedPushDeclaredExport(checked, ep_written, df);
                }
            }
        }
    }

    const final_files = files.release();
    unsafe {
        Bun__Decl__setEmittedFiles(final_files);
    }
    return true;
}

pub fn emitSingleFile(
    checker: CheckerHandle,
    file_id: u32,
    entries: EntryPointVecHandle,
    outdir: OutdirHandle,
    described: DescribedMapHandle,
    linkage_of: LinkageHandle,
    emitted: EmittedMapHandle,
): bool {
    return unsafe {
        Bun__Decl__emitFile(checker, file_id, entries, outdir, described, linkage_of, emitted)
    }
}

pub fn describeEntryByName(
    checker: CheckerHandle,
    file_id: u32,
    entry_idx: usize,
    entries: EntryPointVecHandle,
    described: DescribedMapHandle,
    linkage_of: LinkageHandle,
): bool {
    return unsafe {
        Bun__Decl__describeByName(checker, file_id, entry_idx, entries, described, linkage_of)
    }
}

pub fn describeFileImports(
    checker: CheckerHandle,
    owner_file_id: u32,
    importer: DeclFileHandle,
    described: DescribedMapHandle,
    linkage_of: LinkageHandle,
) {
    unsafe {
        Bun__Decl__describeImports(checker, owner_file_id, importer, described, linkage_of);
    }
}
