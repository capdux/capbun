// Source: bun-v1.5.0 src/runtime/cli/compile_command/build.rs | Eco: decouple

//! AOT executable compilation driver, template verification, asset embedding,
//! filesystem-only data file collection, and standalone graph assembly.

pub type OpaqueHandle = *!?;
pub type RawFd = i32;
pub const FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON: u32 = 1 << 1;
pub const FLAG_DISABLE_AUTOLOAD_TSCONFIG: u32 = 1 << 2;
pub const OFFSET_OF_IMAGE_FORM_IN_DESCRIPTION: usize = 26;
pub const LARGE_FILE_SIZE: usize = 10 * 1024 * 1024;
pub const RUNTIME_DESC_HOST: u32 = 0;
pub const RUNTIME_DESC_ENGINE: u32 = 1;
pub const RUNTIME_DESC_BUILTIN_TABLE: u32 = 2;
pub const RUNTIME_DESC_LEFT_OUT: u32 = 3;
pub const LEFT_OUT_FOREIGN_CALLS: u32 = 1 << 0;
pub const LEFT_OUT_CODE_FROM_STRINGS: u32 = 1 << 1;
pub const S_IFMT: u32 = 0o170000;
pub const S_IFREG: u32 = 0o100000;
pub const S_IFLNK: u32 = 0o120000;
pub enum CompiledOutput: u8 { WithRuntime = 0, ProgramFile = 1 }
pub enum CompileProductKind: u8 { ReportsOnly = 0, GraphBytes = 1, UnnamedFile = 2, Executable = 3 }
pub enum TargetImageForm: u8 { Absolute = 0, PositionIndependent = 1 }
pub enum OutputKind: u8 { EntryPoint = 0, Chunk = 1, Asset = 2, Sourcemap = 3, Bytecode = 4, ModuleInfo = 5 }
pub enum PathKind: u8 { File = 0, Folder = 1 }
pub enum AssetOrigin: u8 { Explicit = 0, Implicit = 1 }
pub enum EntryKind: u8 { File = 0, Directory = 1, Other = 2 }
pub enum CompileFailureKind: u8 {
    None = 0, NoCompiler = 1, NoIdentity = 2, CrossCompilation = 3,
    TemplateUnreadable = 4, TemplateIsNotBun = 5, TemplateDiffers = 6, Build = 7,
    AssetsWorkingDirUnreadable = 8, AssetsUnreadable = 9, AssetsEmbedsAtEntryPoint = 10,
    AssetsCollides = 11, AssetsNotCollected = 12, Trim = 13, Executable = 14,
    Graph = 15, OverwritesEntryPoint = 16, OverwritesSource = 17,
}

@c pub struct RawSlice { ptr: ([*]const u8!)? = null, len: usize = 0 }
@c pub struct RawBuf { ptr: ([*]u8!)? = null, len: usize = 0, cap: usize = 0 }
@c pub struct ExecutableIdentity { bytes: [16]u8 = [0; 16] }
@c pub struct LeftOutOfBuild {
    bits: u32 = 0,
    fn hasForeignCalls(): bool { return (_.bits & LEFT_OUT_FOREIGN_CALLS) == 0; }
    fn hasCodeFromStrings(): bool { return (_.bits & LEFT_OUT_CODE_FROM_STRINGS) == 0; }
}
@c pub struct BuiltinModulesHeader { magic: [8]u8 = [0; 8], version: u32 = 0, source_stamp: u32 = 0 }
@c pub struct CompileTarget { identity: ExecutableIdentity = ExecutableIdentity{}, has_image_form: bool = false, image_form: u8 = 0, left_out: LeftOutOfBuild = LeftOutOfBuild{} }
@c pub struct StatInfo { st_dev: u64 = 0, st_ino: u64 = 0, st_mode: u32 = 0, st_nlink: u64 = 0, st_size: i64 = 0, st_mtime: i64 = 0, st_mtime_nsec: i64 = 0 }
@c pub struct UnnamedFileInfo { fd: RawFd = -1, length: usize = 0 }
@c pub struct CompiledEntryPointInput { module_id: u32 = 0, source_path: RawSlice = RawSlice{}, module_path: RawSlice = RawSlice{} }
@c pub struct CompiledPackageNameInput { path: RawSlice = RawSlice{}, required: bool = false, imported: bool = false, hides_other_paths: bool = false, is_hidden_from_require: bool = false, is_hidden_from_import: bool = false }
@c pub struct CompiledPathAliasInput { folder: RawSlice = RawSlice{}, key: RawSlice = RawSlice{}, target: RawSlice = RawSlice{}, kind: u8 = 0 }
@c pub struct PathForFileSystemAloneRaw { path_below_root: RawSlice = RawSlice{}, modified_at: i64 = 0, kind: u8 = 0, is_asset: bool = false }
@c pub struct ProgramFileRequestRaw { root_dir: RawFd = -1, outfile: RawSlice = RawSlice{}, identity_of_bun: [16]u8 = [0; 16], has_launcher: bool = false }
@c pub struct ExecutableWriteResult { ok: bool = false, graph_err: OpaqueHandle = null, exe_err: RawSlice = RawSlice{}, details: OpaqueHandle = null }
@c pub struct SourceEntryRaw { name: RawSlice = RawSlice{}, size: u64 = 0 }

@c pub struct GraphRequestRaw {
    request: OpaqueHandle = null, output_files: OpaqueHandle = null, module_prefix: RawSlice = RawSlice{},
    image_ptr: ([*]u8!)? = null, image_len: usize = 0, image_alignment: usize = 0,
    symbols_ptr: ([*]const u8!)? = null, symbols_len: usize = 0,
    entry_points_ptr: ([*]const CompiledEntryPointInput!)? = null, entry_points_len: usize = 0,
    package_names_ptr: ([*]const CompiledPackageNameInput!)? = null, package_names_len: usize = 0,
    path_aliases_ptr: ([*]const CompiledPathAliasInput!)? = null, path_aliases_len: usize = 0,
    root_below_working_dir: RawSlice = RawSlice{}, has_root_below_working_dir: bool = false,
    root_from_executable: RawSlice = RawSlice{}, has_root_from_executable: bool = false,
    root_on_build_machine: RawSlice = RawSlice{}, has_root_on_build_machine: bool = false,
    assets_named_at_root: RawSlice = RawSlice{}, refused_data: RawSlice = RawSlice{},
    files_for_fs_alone: RawSlice = RawSlice{}, loaders_given_to_build: RawSlice = RawSlice{},
    levels_above_root: u32 = 0, further_package_names: RawSlice = RawSlice{}, root_folders_spelled: RawSlice = RawSlice{},
    allows_code_from_disk: bool = false, names_plugin: bool = false, preserves_source_paths: bool = false,
}

pub const DescribeThreadFn = *const fn ([*]u8!, usize) callconv(.c) usize;
pub const DropHandleFn = *const fn (OpaqueHandle) callconv(.c) void;

pub @c {
    fn Bun__AOT__describeWhereThisThreadStopped(buffer: [*]u8!, capacity: usize): usize;
    fn Bun__AOT__describeWhatThreadsAreCompiling(buffer: [*]u8!, capacity: usize): usize;
    fn Bun__AOT__whatThisBuildLeavesOut(): u32;
    fn Bun__AOT__builtinModulesSourceStamp(): u32;
    fn Bun__AOT__hasCompiler(): bool;
    fn Bun__AOT__imageAlignment(): usize;
    fn Bun__AOT__logPartOutsideStages(p: [*]const u8!, n: usize);
    fn Bun__AOT__logTimeOutsideStages(p: [*]const u8!, n: usize);
    fn Bun__AOT__describeDifferenceOfRuntime(p: [*]const u8!, n: usize, out_diff: *RawBuf!): bool;
    fn Bun__CrashHandler__reportStoppedBuilds(a: DescribeThreadFn, b: DescribeThreadFn): OpaqueHandle;
    fn Bun__CrashHandler__dropStoppedBuildsGuard(guard: OpaqueHandle);
    fn Bun__Jsc__initializeCompiler();
    fn Bun__Core__time__nanoTimestamp(): i128;
    fn Bun__Core__env__gitSha(): RawSlice;
    fn Bun__Core__env__debugTestUntrimmedOutfile(out: *RawSlice!): bool;
    fn Bun__Core__env__logAotPhaseTimes(): bool;
    fn Bun__Core__printAotTestBuildBytes(length: usize);
    fn Bun__Core__isWindows(): bool;
    fn Bun__Core__isUnix(): bool;
    fn Bun__Build__alloc(cap: usize): ([*]u8!)?;
    fn Bun__Build__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__Build__free(ptr: ([*]u8!)?, cap: usize);
    fn Bun__Sys__Fd__cwd(): RawFd;
    fn Bun__Sys__lstat(p: [*]const u8!, n: usize, out: *StatInfo!): bool;
    fn Bun__Sys__stat(p: [*]const u8!, n: usize, out: *StatInfo!): bool;
    fn Bun__Sys__realpath(p: [*]const u8!, n: usize, out: *RawBuf!): bool;
    fn Bun__Sys__getcwd(out: *RawBuf!, out_err: *RawBuf!): bool;
    fn Bun__Sys__openDirForIteration(dir_fd: RawFd, p: [*]const u8!, n: usize): RawFd;
    fn Bun__Sys__closeFd(fd: RawFd);
    fn Bun__Sys__walkerInit(fd: RawFd): OpaqueHandle;
    fn Bun__Sys__walkerNext(w: OpaqueHandle, out_path: *RawBuf!, out_kind: *u8!, out_err: *bool!): bool;
    fn Bun__Sys__walkerDrop(w: OpaqueHandle);
    fn Bun__Sys__dirIterInit(fd: RawFd): OpaqueHandle;
    fn Bun__Sys__dirIterNext(it: OpaqueHandle, out_name: *RawBuf!, out_kind: *u8!, out_err: *bool!): bool;
    fn Bun__Sys__dirIterDrop(it: OpaqueHandle);
    fn Bun__Paths__dirname(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__Paths__dirnameOrRoot(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__Paths__basename(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__Paths__resolve2(ap: [*]const u8!, an: usize, bp: [*]const u8!, bn: usize, out: *RawBuf!);
    fn Bun__Paths__relative(fp: [*]const u8!, fl: usize, tp: [*]const u8!, tl: usize, out: *RawBuf!);
    fn Bun__Paths__toPortable(p: [*]const u8!, n: usize, out: *RawBuf!);
    fn Bun__Paths__toPortableInPlace(p: [*]u8!, n: usize);
    fn Bun__Paths__stripPrefix(p: [*]const u8!, n: usize, pre: [*]const u8!, pn: usize): RawSlice;
    fn Bun__Paths__withoutTrailingSep(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__Paths__withoutLeadingDotSlash(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__Paths__isAbsolute(p: [*]const u8!, n: usize): bool;
    fn Bun__Paths__isSep(byte: u8): bool;
    fn Bun__Paths__toEmbeddedName(p: [*]const u8!, n: usize, out: *RawBuf!);
    fn Bun__Paths__quote(p: [*]const u8!, n: usize, out: *RawBuf!);
    fn Bun__ExeFormat__findProcessIdentity(out_id: *[16]u8!, out_err_kind: *u8!): bool;
    fn Bun__ExeFormat__readTemplate(p: [*]const u8!, n: usize, id: *[16]u8!, desc: *OpaqueHandle!, stamp: *u32!, err_buf: *RawBuf!): u8;
    fn Bun__ExeFormat__isEarlierOutput(p: [*]const u8!, n: usize): bool;
    fn Bun__ExeFormat__runtimeDescRecord(desc: OpaqueHandle, kind: u32): RawSlice;
    fn Bun__ExeFormat__hostRevisionIn(rec: [*]const u8!, n: usize): RawSlice;
    fn Bun__ExeFormat__leftOutRead(rec: [*]const u8!, n: usize, out_bits: *u32!): bool;
    fn Bun__ExeFormat__dropRuntimeDesc(desc: OpaqueHandle);
    fn Bun__CompileReq__takeBundler(req: OpaqueHandle): OpaqueHandle;
    fn Bun__CompileReq__options(req: OpaqueHandle): OpaqueHandle;
    fn Bun__CompileReq__optionsLoadsCodeFromDisk(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsRunsInPlace(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsTrimRemovesUnused(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsTrimIsEnabled(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsTrimLogs(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsWritesNoExecutable(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsCompiledOutput(opts: OpaqueHandle): u8;
    fn Bun__CompileReq__optionsObfuscates(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__optionsEmitsSymbols(opts: OpaqueHandle): bool;
    fn Bun__CompileReq__removeExecutableFlags(req: OpaqueHandle, mask: u32);
    fn Bun__CompileReq__targetBasePublicPath(req: OpaqueHandle): RawSlice;
    fn Bun__CompileReq__targetIsDefault(req: OpaqueHandle): bool;
    fn Bun__CompileReq__targetIsThisBun(req: OpaqueHandle): bool;
    fn Bun__CompileReq__executablePath(req: OpaqueHandle): RawSlice;
    fn Bun__CompileReq__productKind(req: OpaqueHandle): u8;
    fn Bun__CompileReq__productOutfile(req: OpaqueHandle): RawSlice;
    fn Bun__CompileReq__rootDir(req: OpaqueHandle): RawFd;
    fn Bun__CompileReq__windowsIcon(req: OpaqueHandle): RawSlice;
    fn Bun__CompileReq__log(req: OpaqueHandle): OpaqueHandle;
    fn Bun__CompileReq__entryPointCount(req: OpaqueHandle): usize;
    fn Bun__CompileReq__entryPointAt(req: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__CompileReq__assetCount(req: OpaqueHandle): usize;
    fn Bun__CompileReq__assetAt(req: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__CompileReq__metafileCount(req: OpaqueHandle): usize;
    fn Bun__CompileReq__metafileAt(req: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__AotBuild__run(req: OpaqueHandle, bundler: OpaqueHandle, target: *const CompileTarget!, mp: ([*]const u8!)?, mn: usize, op: ([*]const u8!)?, on: usize, has_out: bool, rp: ([*]const u8!)?, rn: usize, has_rep: bool, others: ([*]const RawSlice!)?, others_len: usize, out_build: *OpaqueHandle!, out_files_checked: *u64!): bool;
    fn Bun__AotBuild__drop(build: OpaqueHandle);
    fn Bun__AotBuild__usedFeatures(build: OpaqueHandle, req: OpaqueHandle): OpaqueHandle;
    fn Bun__AotBuild__dropUsedFeatures(used: OpaqueHandle);
    fn Bun__AotBuild__isSourceReplaced(build: OpaqueHandle): bool;
    fn Bun__AotBuild__rootDirectory(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__workingDirectory(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__preservesSymlinks(build: OpaqueHandle): bool;
    fn Bun__AotBuild__holdsSourcePaths(build: OpaqueHandle): bool;
    fn Bun__AotBuild__namesPlugin(build: OpaqueHandle): bool;
    fn Bun__AotBuild__levelsAboveRoot(build: OpaqueHandle): u32;
    fn Bun__AotBuild__refusedData(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__loadersGivenToBuild(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__furtherPackageNames(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__rootFoldersSpelled(build: OpaqueHandle): RawSlice;
    fn Bun__AotBuild__filesForFileSystem(build: OpaqueHandle): OpaqueHandle;
    fn Bun__AotBuild__outputFiles(build: OpaqueHandle): OpaqueHandle;
    fn Bun__AotBuild__modules(build: OpaqueHandle): OpaqueHandle;
    fn Bun__AotBuild__modulesAddFiles(modules: OpaqueHandle, entries: ([*]const SourceEntryRaw!)?, len: usize);
    fn Bun__AotBuild__entryPointCount(build: OpaqueHandle): usize;
    fn Bun__AotBuild__entryPointSourcePath(build: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__AotBuild__entryPointModulePath(build: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__AotBuild__entryPointIsSourceOf(build: OpaqueHandle, idx: usize, file: OpaqueHandle): bool;
    fn Bun__AotBuild__engineEntryModuleIdCount(build: OpaqueHandle): usize;
    fn Bun__AotBuild__engineEntryModuleIdAt(build: OpaqueHandle, idx: usize): u32;
    fn Bun__AotBuild__engineImageAndSymbols(build: OpaqueHandle, ip: *([*]u8!)?!, il: *usize!, sp: *([*]const u8!)?!, sl: *usize!): bool;
    fn Bun__AotBuild__packageNameCount(build: OpaqueHandle): usize;
    fn Bun__AotBuild__packageNameAt(build: OpaqueHandle, idx: usize, out: *CompiledPackageNameInput!);
    fn Bun__AotBuild__pathAliasCount(build: OpaqueHandle): usize;
    fn Bun__AotBuild__pathAliasAt(build: OpaqueHandle, idx: usize, out: *CompiledPathAliasInput!);
    fn Bun__AotBuild__takeSingleOutputFileToOutcome(build: OpaqueHandle, outcome: OpaqueHandle);
    fn Bun__OutputFiles__len(files: OpaqueHandle): usize;
    fn Bun__OutputFiles__at(files: OpaqueHandle, idx: usize): OpaqueHandle;
    fn Bun__OutputFiles__createTemp(): OpaqueHandle;
    fn Bun__OutputFiles__dropTemp(files: OpaqueHandle);
    fn Bun__OutputFiles__collectAssets(ap: [*]const u8!, an: usize, out_files: OpaqueHandle, out_err: *RawBuf!): bool;
    fn Bun__OutputFiles__pushNewAsset(files: OpaqueHandle, dp: [*]const u8!, dn: usize, bp: ([*]const u8!)?, bn: usize, wal: bool): usize;
    fn Bun__OutputFiles__replaceAtFromTemp(dst: OpaqueHandle, dst_idx: usize, src: OpaqueHandle, src_idx: usize);
    fn Bun__OutputFiles__moveFromTemp(dst: OpaqueHandle, src: OpaqueHandle, src_idx: usize): usize;
    fn Bun__OutputFile__outputKind(file: OpaqueHandle): u8;
    fn Bun__OutputFile__size(file: OpaqueHandle): usize;
    fn Bun__OutputFile__destPath(file: OpaqueHandle): RawSlice;
    fn Bun__OutputFile__setDestPath(file: OpaqueHandle, p: [*]const u8!, n: usize);
    fn Bun__OutputFile__srcPath(file: OpaqueHandle): RawSlice;
    fn Bun__OutputFile__pluginModule(file: OpaqueHandle): RawSlice;
    fn Bun__OutputFile__includesDatabaseLog(file: OpaqueHandle): bool;
    fn Bun__OutputFile__setIncludesDatabaseLog(file: OpaqueHandle, v: bool);
    fn Bun__OutputFile__assetPathCount(file: OpaqueHandle): usize;
    fn Bun__OutputFile__assetPathAt(file: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__OutputFile__pushAssetPath(file: OpaqueHandle, p: [*]const u8!, n: usize);
    fn Bun__OutputFile__copyAssetPathsFrom(dst: OpaqueHandle, src: OpaqueHandle);
    fn Bun__OutputFile__valueBytes(file: OpaqueHandle, out: *RawSlice!): bool;
    fn Bun__OutputFile__replaceWithDatabaseLog(file: OpaqueHandle, dp: [*]const u8!, dn: usize): bool;
    fn Bun__OutputFile__hasEntryPointIndex(file: OpaqueHandle): bool;
    fn Bun__OutputFile__setEntryPointIndex(file: OpaqueHandle, idx: u32);
    fn Bun__FilesForFs__implicitlyEmbeddedCount(fs: OpaqueHandle): usize;
    fn Bun__FilesForFs__implicitlyEmbeddedAt(fs: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__FilesForFs__dataPatternCount(fs: OpaqueHandle): usize;
    fn Bun__FilesForFs__dataPatternAt(fs: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__FilesForFs__codeSeenCount(fs: OpaqueHandle): usize;
    fn Bun__FilesForFs__codeSeenAt(fs: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__FilesForFs__warningCount(fs: OpaqueHandle): usize;
    fn Bun__FilesForFs__warningPathAt(fs: OpaqueHandle, idx: usize): RawSlice;
    fn Bun__FilesForFs__emitWarningAt(fs: OpaqueHandle, idx: usize, log: OpaqueHandle);
    fn Bun__FilesForFs__encode(entries: ([*]const PathForFileSystemAloneRaw!)?, len: usize, out_bytes: *RawBuf!);
    fn Bun__Trimming__decide(req: OpaqueHandle, used: OpaqueHandle, out_t: *OpaqueHandle!, out_err: *OpaqueHandle!): bool;
    fn Bun__Trimming__planWithoutTrimFlag(req: OpaqueHandle, used: OpaqueHandle, out_p: *OpaqueHandle!, out_err: *OpaqueHandle!): bool;
    fn Bun__Trimming__plan(trimming: OpaqueHandle): OpaqueHandle;
    fn Bun__Trimming__drop(trimming: OpaqueHandle);
    fn Bun__Trimming__dropPlan(plan: OpaqueHandle);
    fn Bun__Reports__collectReports(build: OpaqueHandle, opts: OpaqueHandle, used: OpaqueHandle, trim: OpaqueHandle, at: i128): OpaqueHandle;
    fn Bun__Reports__collectMetafile(build: OpaqueHandle, p: [*]const u8!, n: usize, outcome: OpaqueHandle);
    fn Bun__Reports__writeObfuscationMapFromBuild(build: OpaqueHandle, fd: RawFd, p: [*]const u8!, n: usize, det: OpaqueHandle, out_err: *RawBuf!): bool;
    fn Bun__Config__compileOutfile(p: [*]const u8!, n: usize): RawSlice;
    fn Bun__RunCompiled__writesProgramAlone(): bool;
    fn Bun__Graph__writeUnnamedFile(g: *const GraphRequestRaw!, info: *UnnamedFileInfo!, err_out: *OpaqueHandle!): bool;
    fn Bun__Graph__toGraphBytes(g: *const GraphRequestRaw!, outcome: OpaqueHandle, len_out: *usize!, err_out: *OpaqueHandle!): bool;
    fn Bun__Graph__writeProgramFile(g: *const GraphRequestRaw!, req: *const ProgramFileRequestRaw!, res: *ExecutableWriteResult!);
    fn Bun__Graph__writeExecutable(g: *const GraphRequestRaw!, req: OpaqueHandle, op: [*]const u8!, on: usize, plan: OpaqueHandle, res: *ExecutableWriteResult!);
    fn Bun__Outcome__setUnnamedFile(outcome: OpaqueHandle, info: *const UnnamedFileInfo!);
    fn Bun__Outcome__finalizeExecutable(outcome: OpaqueHandle, details: OpaqueHandle, trim_en: bool, trim_logs: bool);
    fn Bun__Outcome__drop(outcome: OpaqueHandle);
    fn Bun__Graph__corruptedCompiledProgramError(): OpaqueHandle;
    fn Bun__Log__addBuildFailedErrorIfEmpty(log: OpaqueHandle);
    fn Bun__Log__addWarning(log: OpaqueHandle, msg_ptr: [*]const u8!, msg_len: usize);
}

// RAII Containers & Handle Guards

fn cloneRawBuf(bytes: []const u8): RawBuf {
    if (bytes.len == 0) return RawBuf{};
    const p = unsafe { Bun__Build__alloc(bytes.len) } ?? return RawBuf{};
    unsafe { @memcpy(p[0..bytes.len], bytes); }
    return RawBuf{ ptr: p, len: bytes.len, cap: bytes.len };
}

fn freeRawBuf(raw: RawBuf) {
    if (raw.ptr != null && raw.cap > 0) unsafe { Bun__Build__free(raw.ptr, raw.cap); }
}

pub struct ByteBuffer {
    raw: RawBuf = RawBuf{},

    fn slice(): []const u8 { return if (_.raw.len == 0 || _.raw.ptr == null) "" else unsafe { _.raw.ptr.?[0.._.raw.len] }; }
    fn clear(*_) { _.raw.len = 0; }
    fn toRawSlice(): RawSlice { return if (_.raw.len == 0 || _.raw.ptr == null) RawSlice{} else RawSlice{ ptr: _.raw.ptr, len: _.raw.len }; }

    fn ensureCap(*_, additional: usize): bool {
        const needed = _.raw.len + additional;
        if (needed <= _.raw.cap) return true;
        let new_cap: usize = if (_.raw.cap == 0) 64 else _.raw.cap * 2;
        while (new_cap < needed) { new_cap = new_cap * 2; }
        const next = if (_.raw.ptr == null) unsafe { Bun__Build__alloc(new_cap) } else unsafe { Bun__Build__realloc(_.raw.ptr, _.raw.cap, new_cap) };
        if (next == null) return false;
        _.raw.ptr = next;
        _.raw.cap = new_cap;
        return true;
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0 || !_.ensureCap(bytes.len)) return;
        if (_.raw.ptr != null) {
            unsafe { @memcpy(_.raw.ptr.?[_.raw.len..(_.raw.len + bytes.len)], bytes); }
            _.raw.len += bytes.len;
        }
    }

    fn appendByte(*_, b: u8) {
        if (!_.ensureCap(1) || _.raw.ptr == null) return;
        let p = _.raw.ptr.?;
        unsafe { p[_.raw.len] = b; }
        _.raw.len += 1;
    }

    fn appendUint(*_, value: usize) {
        if (value == 0) { _.appendByte('0'); return; }
        let tmp: [24]u8 = [0; 24];
        let v = value;
        let n: usize = 0;
        while (v > 0) { tmp[n] = @intCast((v % 10) + '0'); v = v / 10; n += 1; }
        while (n > 0) { n -= 1; _.appendByte(tmp[n]); }
    }

    fn appendQuoted(*_, bytes: []const u8) {
        if (bytes.len == 0) { _.appendSlice("\"\""); return; }
        unsafe { Bun__Paths__quote(bytes.ptr, bytes.len, &_.raw); }
    }
    ~init() { freeRawBuf(_.raw); _.raw = RawBuf{}; }
}
pub struct OwnedVec<T> {
    items: ([*]T!)? = null, len: usize = 0, cap: usize = 0,
    fn push(*_, item: T): bool {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            const es = @sizeOf(T);
            const raw = if (_.items == null) unsafe { Bun__Build__alloc(new_cap * es) } else unsafe { Bun__Build__realloc(@ptrCast(_.items.?), _.cap * es, new_cap * es) };
            if (raw == null) return false;
            _.items = unsafe { @ptrCast(@alignCast(raw.?)) };
            _.cap = new_cap;
        }
        unsafe { _.items.?[_.len] = item; }
        _.len += 1;
        return true;
    }
    ~init() {
        if (items := _.items) {
            if (_.cap > 0) unsafe { Bun__Build__free(@ptrCast(items), _.cap * @sizeOf(T)); }
            _.items = null; _.len = 0; _.cap = 0;
        }
    }
}
pub struct ByteList {
    vec: OwnedVec<RawBuf> = OwnedVec<RawBuf>{},
    fn count(): usize { return _.vec.len; }
    fn at(idx: usize): []const u8 { return if (idx >= _.vec.len || _.vec.items == null) "" else rawBufSlice(unsafe { _.vec.items.?[idx] }); }
    fn pushClone(*_, bytes: []const u8): bool { return _.vec.push(cloneRawBuf(bytes)); }
    fn contains(needle: []const u8): bool {
        let i: usize = 0;
        while (i < _.vec.len) : (i += 1) { if (std.mem.eql(u8, _.at(i), needle)) return true; }
        return false;
    }
    fn insertUnique(*_, bytes: []const u8): bool { return !_.contains(bytes) && _.pushClone(bytes); }
    fn hasPathBelow(folder: []const u8): bool {
        let i: usize = 0;
        while (i < _.vec.len) : (i += 1) {
            const p = _.at(i);
            if (p.len > folder.len && std.mem.startsWith(u8, p, folder) && p[folder.len] == '/') return true;
        }
        return false;
    }
    ~init() { let i: usize = 0; while (i < _.vec.len) : (i += 1) { freeRawBuf(unsafe { _.vec.items.?[i] }); } }
}
pub struct FsPathEntry { path_raw: RawBuf = RawBuf{}, modified_at: i64 = 0, kind: PathKind = PathKind.File, is_asset: bool = false }
pub struct FsPathList {
    vec: OwnedVec<FsPathEntry> = OwnedVec<FsPathEntry>{},
    fn push(*_, path: []const u8, modified_at: i64, kind: PathKind, is_asset: bool) {
        * = _.vec.push(FsPathEntry{ path_raw: cloneRawBuf(path), modified_at: modified_at, kind: kind, is_asset: is_asset });
    }
    fn atPath(idx: usize): []const u8 { return if (idx >= _.vec.len || _.vec.items == null) "" else rawBufSlice(unsafe { _.vec.items.?[idx].path_raw }); }
    fn extendFrom(*_, other: *const FsPathList) {
        let i: usize = 0;
        while (i < other.vec.len) : (i += 1) {
            const e = unsafe { other.vec.items.?[i] };
            _.push(rawBufSlice(e.path_raw), e.modified_at, e.kind, e.is_asset);
        }
    }
    fn encode(out: *ByteBuffer) {
        if (_.vec.len == 0) return;
        let raw_vec = OwnedVec<PathForFileSystemAloneRaw>{};
        let i: usize = 0;
        while (i < _.vec.len) : (i += 1) {
            const e = unsafe { _.vec.items.?[i] };
            * = raw_vec.push(PathForFileSystemAloneRaw{ path_below_root: RawSlice{ ptr: e.path_raw.ptr, len: e.path_raw.len }, modified_at: e.modified_at, kind: @intFromEnum(e.kind), is_asset: e.is_asset });
        }
        unsafe { Bun__FilesForFs__encode(raw_vec.items, raw_vec.len, &out.raw); }
    }
    ~init() { let i: usize = 0; while (i < _.vec.len) : (i += 1) { freeRawBuf(unsafe { _.vec.items.?[i].path_raw }); } }
}

pub struct KeyValueEntry { key: RawBuf = RawBuf{}, val_i64: i64 = 0, val_usize: usize = 0, val_bool: bool = false, has_usize: bool = false }

pub struct BytesMap {
    vec: OwnedVec<KeyValueEntry> = OwnedVec<KeyValueEntry>{},

    fn findIndex(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.vec.len) : (i += 1) { if (std.mem.eql(u8, rawBufSlice(unsafe { _.vec.items.?[i].key }), key)) return i; }
        return null;
    }
    fn containsKey(key: []const u8): bool { return _.findIndex(key) != null; }
    fn getUsize(key: []const u8): usize? {
        if (idx := _.findIndex(key)) { const e = unsafe { _.vec.items.?[idx] }; if (e.has_usize) return e.val_usize; }
        return null;
    }
    fn getI64(key: []const u8): i64? { if (idx := _.findIndex(key)) return unsafe { _.vec.items.?[idx].val_i64 }; return null; }
    fn getBool(key: []const u8): bool? { if (idx := _.findIndex(key)) return unsafe { _.vec.items.?[idx].val_bool }; return null; }
    fn ensureEntry(*_, key: []const u8): usize? {
        if (idx := _.findIndex(key)) return idx;
        const idx = _.vec.len;
        return if (_.vec.push(KeyValueEntry{ key: cloneRawBuf(key) })) idx else null;
    }
    fn putUsize(*_, key: []const u8, val: usize) { if (idx := _.ensureEntry(key)) { unsafe { _.vec.items.?[idx].val_usize = val; _.vec.items.?[idx].has_usize = true; } } }
    fn putOptionalUsize(*_, key: []const u8, has_val: bool, val: usize) { if (idx := _.ensureEntry(key)) { unsafe { _.vec.items.?[idx].val_usize = val; _.vec.items.?[idx].has_usize = has_val; } } }
    fn putI64(*_, key: []const u8, val: i64) { if (idx := _.ensureEntry(key)) { unsafe { _.vec.items.?[idx].val_i64 = val; } } }
    fn putBool(*_, key: []const u8, val: bool) { if (idx := _.ensureEntry(key)) { unsafe { _.vec.items.?[idx].val_bool = val; } } }

    fn removeUsize(*_, key: []const u8): usize? {
        if (idx := _.findIndex(key)) {
            const e = unsafe { _.vec.items.?[idx] };
            const found = if (e.has_usize) e.val_usize else null;
            freeRawBuf(e.key);
            const last = _.vec.len - 1;
            if (idx != last) unsafe { _.vec.items.?[idx] = _.vec.items.?[last]; }
            _.vec.len = last;
            return found;
        }
        return null;
    }

    ~init() { let i: usize = 0; while (i < _.vec.len) : (i += 1) { freeRawBuf(unsafe { _.vec.items.?[i].key }); } }
}

pub struct LayerPathPair { layer: usize = 0, name: RawBuf = RawBuf{}, path: RawSlice = RawSlice{} }
pub struct LayerPathList {
    vec: OwnedVec<LayerPathPair> = OwnedVec<LayerPathPair>{},
    fn push(*_, name: []const u8, layer: usize, path: RawSlice) { * = _.vec.push(LayerPathPair{ layer: layer, name: cloneRawBuf(name), path: path }); }
    ~init() { let i: usize = 0; while (i < _.vec.len) : (i += 1) { freeRawBuf(unsafe { _.vec.items.?[i].name }); } }
}

pub struct SourceRecord { name: RawBuf = RawBuf{}, size: u64 = 0 }
pub struct SourceRecordList {
    vec: OwnedVec<SourceRecord> = OwnedVec<SourceRecord>{},
    fn push(*_, name: []const u8, size: u64) { * = _.vec.push(SourceRecord{ name: cloneRawBuf(name), size: size }); }
    fn flushToModules(modules: OpaqueHandle) {
        if (_.vec.len == 0 || modules == null) return;
        let raw_vec = OwnedVec<SourceEntryRaw>{};
        let i: usize = 0;
        while (i < _.vec.len) : (i += 1) {
            const r = unsafe { _.vec.items.?[i] };
            * = raw_vec.push(SourceEntryRaw{ name: RawSlice{ ptr: r.name.ptr, len: r.name.len }, size: r.size });
        }
        unsafe { Bun__AotBuild__modulesAddFiles(modules, raw_vec.items, raw_vec.len); }
    }
    ~init() { let i: usize = 0; while (i < _.vec.len) : (i += 1) { freeRawBuf(unsafe { _.vec.items.?[i].name }); } }
}

struct ScopedHandle {
    handle: OpaqueHandle = null,
    drop_fn: DropHandleFn? = null,
    ~init() { if (_.handle != null) { if (f := _.drop_fn) unsafe { f(_.handle); } _.handle = null; } }
}

struct DirFdGuard {
    fd: RawFd = -1,
    ~init() { if (_.fd >= 0) { unsafe { Bun__Sys__closeFd(_.fd); } _.fd = -1; } }
}

pub struct CompileFailureOut {
    kind: CompileFailureKind = CompileFailureKind.None, identity_err: u8 = 0, files_checked: u64 = 0,
    trim_err: OpaqueHandle = null, graph_err: OpaqueHandle = null,
    primary_text: ByteBuffer = ByteBuffer{}, secondary_text: ByteBuffer = ByteBuffer{},
    fn setSimple(*_, kind: CompileFailureKind) { _.kind = kind; }
    fn setWithText(*_, kind: CompileFailureKind, text: []const u8) { _.kind = kind; _.primary_text.clear(); _.primary_text.appendSlice(text); }
    fn setWithPair(*_, kind: CompileFailureKind, first: []const u8, second: []const u8) {
        _.kind = kind; _.primary_text.clear(); _.primary_text.appendSlice(first);
        _.secondary_text.clear(); _.secondary_text.appendSlice(second);
    }
    fn setGraphError(*_, err_handle: OpaqueHandle) { _.kind = CompileFailureKind.Graph; _.graph_err = err_handle; }
    fn setCorruptedProgram(*_) { _.kind = CompileFailureKind.Graph; _.graph_err = unsafe { Bun__Graph__corruptedCompiledProgramError() }; }
}

struct ProductInputs {
    module_prefix: []const u8 = "", has_outfile: bool = false, outfile: []const u8 = "",
    identity: ExecutableIdentity = ExecutableIdentity{}, plan: OpaqueHandle = null,
    has_untrimmed: bool = false, untrimmed_outfile: []const u8 = "", untrimmed_plan: OpaqueHandle = null,
}

struct FileIdentityInfo {
    dev: u64 = 0, ino: u64 = 0, has_path: bool = false, path: ByteBuffer = ByteBuffer{},
    fn isSameFile(other: *const FileIdentityInfo): bool {
        if ((_.dev != 0 || _.ino != 0) && _.dev == other.dev && _.ino == other.ino) return true;
        return _.has_path && other.has_path && std.mem.eql(u8, _.path.slice(), other.path.slice());
    }
}

pub struct ExecutableLocation { dir_fd: RawFd = -1, path: []const u8 = "" }

// Path & Slice Helpers

fn rawSliceToBytes(raw: RawSlice): []const u8 { return if (raw.len == 0 || raw.ptr == null) "" else unsafe { raw.ptr.?[0..raw.len] }; }
fn rawBufSlice(raw: RawBuf): []const u8 { return if (raw.len == 0 || raw.ptr == null) "" else unsafe { raw.ptr.?[0..raw.len] }; }
fn logPart(label: string) { unsafe { Bun__AOT__logPartOutsideStages(label.ptr, label.len); } }
fn logTime(label: string) { unsafe { Bun__AOT__logTimeOutsideStages(label.ptr, label.len); } }
fn pathBasename(path: []const u8): []const u8 { return if (path.len == 0) "" else rawSliceToBytes(unsafe { Bun__Paths__basename(path.ptr, path.len) }); }
fn pathWithoutTrailingSep(path: []const u8): []const u8 { return if (path.len == 0) "" else rawSliceToBytes(unsafe { Bun__Paths__withoutTrailingSep(path.ptr, path.len) }); }
fn pathWithoutLeadingDotSlash(path: []const u8): []const u8 { return if (path.len == 0) "" else rawSliceToBytes(unsafe { Bun__Paths__withoutLeadingDotSlash(path.ptr, path.len) }); }
fn pathDirnameOrRoot(path: []const u8): []const u8 { return if (path.len == 0) "" else rawSliceToBytes(unsafe { Bun__Paths__dirnameOrRoot(path.ptr, path.len) }); }
fn pathDirname(path: []const u8): ([]const u8)? {
    if (path.len == 0) return null;
    const raw = unsafe { Bun__Paths__dirname(path.ptr, path.len) };
    return if (raw.ptr == null) null else unsafe { raw.ptr.?[0..raw.len] };
}
fn pathResolve2(a: []const u8, b: []const u8, out: *ByteBuffer) {
    out.clear();
    if (a.len == 0 && b.len == 0) return;
    unsafe { Bun__Paths__resolve2(if (a.len == 0) "".ptr else a.ptr, a.len, if (b.len == 0) "".ptr else b.ptr, b.len, &out.raw); }
}
fn pathRelative(from_dir: []const u8, to_path: []const u8, out: *ByteBuffer) {
    out.clear();
    unsafe { Bun__Paths__relative(if (from_dir.len == 0) "".ptr else from_dir.ptr, from_dir.len, if (to_path.len == 0) "".ptr else to_path.ptr, to_path.len, &out.raw); }
}
fn pathToPortable(path: []const u8, out: *ByteBuffer) {
    out.clear();
    if (path.len > 0) unsafe { Bun__Paths__toPortable(path.ptr, path.len, &out.raw); }
}
fn joinSlash(a: []const u8, b: []const u8, out: *ByteBuffer) {
    out.clear(); out.appendSlice(a); out.appendByte('/'); out.appendSlice(b);
}
pub fn trimTrailingSeparators(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 0 && unsafe { Bun__Paths__isSep(path[end - 1]) }) { end -= 1; }
    return path[0..end];
}
pub fn graphPath(asset_path: []const u8, path_in_asset: []const u8, out: *ByteBuffer) {
    let combined = ByteBuffer{};
    combined.appendSlice(asset_path); combined.appendSlice(path_in_asset);
    out.clear();
    const s = combined.slice();
    if (s.len > 0) unsafe { Bun__Paths__toEmbeddedName(s.ptr, s.len, &out.raw); }
    if (out.raw.ptr != null && out.raw.len > 0) unsafe { Bun__Paths__toPortableInPlace(out.raw.ptr.?, out.raw.len); }
}

// Main Compilation Entry Point

pub fn compileToExecutable(request: OpaqueHandle, failure: *CompileFailureOut): *!? {
    if (!unsafe { Bun__AOT__hasCompiler() }) { failure.setSimple(CompileFailureKind.NoCompiler); return null; }
    logTime("before the build");
    const bundler = unsafe { Bun__CompileReq__takeBundler(request) };
    let target = CompileTarget{};
    if (!checkRequest(request, &target, failure)) return null;

    const options = unsafe { Bun__CompileReq__options(request) };
    if (unsafe { Bun__CompileReq__optionsLoadsCodeFromDisk(options) }) {
        unsafe { Bun__CompileReq__removeExecutableFlags(request, FLAG_DISABLE_AUTOLOAD_PACKAGE_JSON | FLAG_DISABLE_AUTOLOAD_TSCONFIG); }
    }
    const stopped_guard = ScopedHandle{
        handle: unsafe { Bun__CrashHandler__reportStoppedBuilds(@ptrCast(&Bun__AOT__describeWhereThisThreadStopped), @ptrCast(&Bun__AOT__describeWhatThreadsAreCompiling)) },
        drop_fn: unsafe { @ptrCast(&Bun__CrashHandler__dropStoppedBuildsGuard) },
    };
    * = stopped_guard.handle;
    unsafe { Bun__Jsc__initializeCompiler(); }

    const module_prefix = if (unsafe { Bun__CompileReq__optionsRunsInPlace(options) }) "" else rawSliceToBytes(unsafe { Bun__CompileReq__targetBasePublicPath(request) });
    const compiler_called_at = unsafe { Bun__Core__time__nanoTimestamp() };

    let build_guard = ScopedHandle{ drop_fn: unsafe { @ptrCast(&Bun__AotBuild__drop) } };
    let files_checked: u64 = 0;
    if (!buildProgram(request, bundler, &target, module_prefix, &build_guard.handle, &files_checked)) {
        failure.kind = CompileFailureKind.Build; failure.files_checked = files_checked; return null;
    }
    logPart("behind the engine: end of the build");

    const used_guard = ScopedHandle{ handle: unsafe { Bun__AotBuild__usedFeatures(build_guard.handle, request) }, drop_fn: unsafe { @ptrCast(&Bun__AotBuild__dropUsedFeatures) } };
    let trimming_guard = ScopedHandle{ drop_fn: unsafe { @ptrCast(&Bun__Trimming__drop) } };
    let trim_err: OpaqueHandle = null;
    if (!unsafe { Bun__Trimming__decide(request, used_guard.handle, &trimming_guard.handle, &trim_err) }) {
        failure.kind = CompileFailureKind.Trim; failure.trim_err = trim_err; return null;
    }

    let untrimmed_outfile_raw = RawSlice{};
    let has_untrimmed = false;
    let untrimmed_plan_guard = ScopedHandle{ drop_fn: unsafe { @ptrCast(&Bun__Trimming__dropPlan) } };
    if (unsafe { Bun__CompileReq__optionsTrimRemovesUnused(options) } && unsafe { Bun__Core__env__debugTestUntrimmedOutfile(&untrimmed_outfile_raw) }) {
        let plan_err: OpaqueHandle = null;
        if (!unsafe { Bun__Trimming__planWithoutTrimFlag(request, used_guard.handle, &untrimmed_plan_guard.handle, &plan_err) }) {
            failure.kind = CompileFailureKind.Trim; failure.trim_err = plan_err; return null;
        }
        has_untrimmed = true;
    }
    logPart("behind the engine: used features, trimming");

    const outcome = unsafe { Bun__Reports__collectReports(build_guard.handle, options, used_guard.handle, trimming_guard.handle, compiler_called_at) };
    logPart("behind the engine: reports");

    const product_kind = unsafe { Bun__CompileReq__productKind(request) };
    const writes_no_exe = unsafe { Bun__CompileReq__optionsWritesNoExecutable(options) };
    let produces_output = false;
    let has_outfile = false;
    let out_raw = RawSlice{};
    if (product_kind == @intFromEnum(CompileProductKind.GraphBytes) || product_kind == @intFromEnum(CompileProductKind.UnnamedFile)) {
        produces_output = true;
    } else if (product_kind == @intFromEnum(CompileProductKind.Executable) && !writes_no_exe) {
        produces_output = true;
        out_raw = unsafe { Bun__CompileReq__productOutfile(request) };
        has_outfile = out_raw.ptr != null;
    }
    const outfile = rawSliceToBytes(out_raw);

    if (produces_output) {
        if (has_outfile) {
            if (!checkEntryPointsAreKept(outfile, request, build_guard.handle, failure)) { unsafe { Bun__Outcome__drop(outcome); } return null; }
            if (unsafe { Bun__AotBuild__isSourceReplaced(build_guard.handle) }) {
                failure.setWithText(CompileFailureKind.OverwritesSource, outfile);
                unsafe { Bun__Outcome__drop(outcome); }
                return null;
            }
        }
        const product = ProductInputs{
            module_prefix: module_prefix, has_outfile: has_outfile, outfile: outfile, identity: target.identity,
            plan: unsafe { Bun__Trimming__plan(trimming_guard.handle) }, has_untrimmed: has_untrimmed,
            untrimmed_outfile: rawSliceToBytes(untrimmed_outfile_raw), untrimmed_plan: untrimmed_plan_guard.handle,
        };
        if (!writeProduct(request, build_guard.handle, &product, outcome, failure)) { unsafe { Bun__Outcome__drop(outcome); } return null; }
        if (has_outfile) {
            logPart("behind the engine: the file");
            unsafe { Bun__Reports__collectMetafile(build_guard.handle, outfile.ptr, outfile.len, outcome); }
        }
        logPart("behind the engine: metafile");
    }

    drop(build_guard);
    logPart("behind the engine: drop the build");
    logTime("behind the engine");
    return outcome;
}

// Entry Point & Overwrite Protection

pub fn checkEntryPointsAreKept(outfile: []const u8, request: OpaqueHandle, build: OpaqueHandle, failure: *CompileFailureOut): bool {
    if (outfile.len == 0) return true;
    let place = StatInfo{};
    let target = StatInfo{};
    if (!unsafe { Bun__Sys__lstat(outfile.ptr, outfile.len, &place) } || !unsafe { Bun__Sys__stat(outfile.ptr, outfile.len, &target) }) return true;

    let target_id = FileIdentityInfo{ dev: target.st_dev, ino: target.st_ino };
    target_id.has_path = realPath(outfile, &target_id.path);

    let matched_source = ByteBuffer{};
    let found_source = false;
    const source_count = unsafe { Bun__AotBuild__entryPointCount(build) };
    let i: usize = 0;
    while (i < source_count) : (i += 1) {
        const src_path = rawSliceToBytes(unsafe { Bun__AotBuild__entryPointSourcePath(build, i) });
        let st = StatInfo{};
        if (src_path.len == 0 || !unsafe { Bun__Sys__stat(src_path.ptr, src_path.len, &st) }) continue;
        let cand_id = FileIdentityInfo{ dev: st.st_dev, ino: st.st_ino };
        cand_id.has_path = realPath(src_path, &cand_id.path);
        if (cand_id.isSameFile(&target_id)) { matched_source.appendSlice(src_path); found_source = true; break; }
    }
    if (!found_source) return true;

    let is_overwritten = false;
    if ((place.st_mode & S_IFMT) != S_IFLNK) {
        if (target.st_nlink == 1) {
            is_overwritten = true;
        } else {
            let out_rp = ByteBuffer{};
            let src_rp = ByteBuffer{};
            if (realPath(outfile, &out_rp) && realPath(matched_source.slice(), &src_rp) && std.mem.eql(u8, out_rp.slice(), src_rp.slice())) is_overwritten = true;
        }
    } else {
        let link_id = FileIdentityInfo{ dev: place.st_dev, ino: place.st_ino };
        link_id.has_path = realPathOfLink(outfile, &link_id.path);
        const written_count = unsafe { Bun__CompileReq__entryPointCount(request) };
        let j: usize = 0;
        while (j < written_count) : (j += 1) {
            const w_path = rawSliceToBytes(unsafe { Bun__CompileReq__entryPointAt(request, j) });
            let st = StatInfo{};
            if (w_path.len == 0 || !unsafe { Bun__Sys__lstat(w_path.ptr, w_path.len, &st) }) continue;
            let w_id = FileIdentityInfo{ dev: st.st_dev, ino: st.st_ino };
            w_id.has_path = realPathOfLink(w_path, &w_id.path);
            if (w_id.isSameFile(&link_id)) { is_overwritten = true; break; }
        }
    }
    if (is_overwritten) { failure.setWithText(CompileFailureKind.OverwritesEntryPoint, outfile); return false; }
    return true;
}

fn findReplacedFile(path: []const u8, out: *ByteBuffer): bool {
    if (path.len == 0) return false;
    let st = StatInfo{};
    return unsafe { Bun__Sys__lstat(path.ptr, path.len, &st) } && (st.st_mode & S_IFMT) == S_IFREG && realPath(path, out);
}

fn realPathOfLink(path: []const u8, out: *ByteBuffer): bool {
    let folder: []const u8 = ".";
    if (d := pathDirname(path)) { if (d.len > 0) folder = d; }
    let resolved = ByteBuffer{};
    if (!realPath(folder, &resolved)) return false;
    out.clear();
    out.appendSlice(resolved.slice());
    if (resolved.raw.len > 0 && !unsafe { Bun__Paths__isSep(resolved.slice()[resolved.raw.len - 1]) }) out.appendByte('/');
    out.appendSlice(pathBasename(path));
    return true;
}

fn realPath(path: []const u8, out: *ByteBuffer): bool {
    out.clear();
    return path.len > 0 && unsafe { Bun__Sys__realpath(path.ptr, path.len, &out.raw) };
}

// Product Assembly & Executable Writing

fn writeProduct(request: OpaqueHandle, build: OpaqueHandle, product: *const ProductInputs, outcome: OpaqueHandle, failure: *CompileFailureOut): bool {
    const options = unsafe { Bun__CompileReq__options(request) };
    const root_directory = rawSliceToBytes(unsafe { Bun__AotBuild__rootDirectory(build) });
    const files_for_fs = unsafe { Bun__AotBuild__filesForFileSystem(build) };
    const output_files = unsafe { Bun__AotBuild__outputFiles(build) };

    let assets_named_at_root = ByteBuffer{};
    let files_for_fs_alone = ByteBuffer{};
    if (!addAssets(request, product.has_outfile, product.outfile, root_directory, files_for_fs, output_files, &assets_named_at_root, &files_for_fs_alone, failure)) return false;

    const modules = unsafe { Bun__AotBuild__modules(build) };
    if (modules != null) {
        const icon = if (unsafe { Bun__Core__isWindows() }) rawSliceToBytes(unsafe { Bun__CompileReq__windowsIcon(request) }) else "";
        const wd = rawSliceToBytes(unsafe { Bun__AotBuild__workingDirectory(build) });
        let sources = SourceRecordList{};
        listSources(output_files, icon, wd, unsafe { Bun__AotBuild__preservesSymlinks(build) }, &sources);
        sources.flushToModules(modules);
    }

    const runs_in_place = unsafe { Bun__CompileReq__optionsRunsInPlace(options) };
    let entry_points = OwnedVec<CompiledEntryPointInput>{};
    if (!pairEntryPoints(build, runs_in_place, &entry_points, failure)) return false;
    if (!runs_in_place && !pairEmbeddedCopies(&entry_points, build, output_files, failure)) return false;

    let package_names = OwnedVec<CompiledPackageNameInput>{};
    const pkg_count = unsafe { Bun__AotBuild__packageNameCount(build) };
    let pi: usize = 0;
    while (pi < pkg_count) : (pi += 1) {
        let item = CompiledPackageNameInput{};
        unsafe { Bun__AotBuild__packageNameAt(build, pi, &item); }
        * = package_names.push(item);
    }

    let path_aliases = OwnedVec<CompiledPathAliasInput>{};
    const alias_count = unsafe { Bun__AotBuild__pathAliasCount(build) };
    let ai: usize = 0;
    while (ai < alias_count) : (ai += 1) {
        let item = CompiledPathAliasInput{};
        unsafe { Bun__AotBuild__pathAliasAt(build, ai, &item); }
        * = path_aliases.push(item);
    }

    const loads_from_disk = unsafe { Bun__CompileReq__optionsLoadsCodeFromDisk(options) };
    const knows_places = loads_from_disk && !runs_in_place;
    let root_below_wd = ByteBuffer{};
    const has_root_below_wd = knows_places && findRootBelowWorkingDirectory(root_directory, &root_below_wd);
    let root_from_exe = ByteBuffer{};
    const has_root_from_exe = knows_places && product.has_outfile && findRootFromExecutable(root_directory, product.outfile, &root_from_exe);

    let image_ptr: ([*]u8!)? = null;
    let image_len: usize = 0;
    let sym_ptr: ([*]const u8!)? = null;
    let sym_len: usize = 0;
    if (!unsafe { Bun__AotBuild__engineImageAndSymbols(build, &image_ptr, &image_len, &sym_ptr, &sym_len) }) {
        failure.setCorruptedProgram(); return false;
    }

    const has_root_on_build = unsafe { Bun__AotBuild__holdsSourcePaths(build) } && !runs_in_place;
    const root_on_build = if (has_root_on_build) pathWithoutTrailingSep(root_directory) else "";
    const graph = GraphRequestRaw{
        request: request, output_files: output_files,
        module_prefix: RawSlice{ ptr: if (product.module_prefix.len == 0) null else product.module_prefix.ptr, len: product.module_prefix.len },
        image_ptr: image_ptr, image_len: image_len, image_alignment: unsafe { Bun__AOT__imageAlignment() },
        symbols_ptr: sym_ptr, symbols_len: sym_len,
        entry_points_ptr: entry_points.items, entry_points_len: entry_points.len,
        package_names_ptr: package_names.items, package_names_len: package_names.len,
        path_aliases_ptr: path_aliases.items, path_aliases_len: path_aliases.len,
        root_below_working_dir: root_below_wd.toRawSlice(), has_root_below_working_dir: has_root_below_wd,
        root_from_executable: root_from_exe.toRawSlice(), has_root_from_executable: has_root_from_exe,
        root_on_build_machine: RawSlice{ ptr: if (root_on_build.len == 0) null else root_on_build.ptr, len: root_on_build.len },
        has_root_on_build_machine: has_root_on_build,
        assets_named_at_root: assets_named_at_root.toRawSlice(),
        refused_data: unsafe { Bun__AotBuild__refusedData(build) },
        files_for_fs_alone: files_for_fs_alone.toRawSlice(),
        loaders_given_to_build: unsafe { Bun__AotBuild__loadersGivenToBuild(build) },
        levels_above_root: unsafe { Bun__AotBuild__levelsAboveRoot(build) },
        further_package_names: unsafe { Bun__AotBuild__furtherPackageNames(build) },
        root_folders_spelled: if (runs_in_place) RawSlice{} else unsafe { Bun__AotBuild__rootFoldersSpelled(build) },
        allows_code_from_disk: loads_from_disk, names_plugin: unsafe { Bun__AotBuild__namesPlugin(build) }, preserves_source_paths: runs_in_place,
    };

    if (!product.has_outfile) {
        let length: usize = 0;
        let wrote_unnamed = false;
        if (unsafe { Bun__Core__isUnix() } && unsafe { Bun__CompileReq__productKind(request) } == @intFromEnum(CompileProductKind.UnnamedFile)) {
            let info = UnnamedFileInfo{};
            let graph_err: OpaqueHandle = null;
            if (!unsafe { Bun__Graph__writeUnnamedFile(&graph, &info, &graph_err) }) { failure.setGraphError(graph_err); return false; }
            unsafe { Bun__Outcome__setUnnamedFile(outcome, &info); }
            length = info.length; wrote_unnamed = true;
        }
        if (!wrote_unnamed) {
            let graph_err: OpaqueHandle = null;
            if (!unsafe { Bun__Graph__toGraphBytes(&graph, outcome, &length, &graph_err) }) { failure.setGraphError(graph_err); return false; }
        }
        logPart("behind the engine: the payload");
        if (unsafe { Bun__Core__env__logAotPhaseTimes() }) unsafe { Bun__Core__printAotTestBuildBytes(length); }
        return true;
    }

    const has_exe_path = unsafe { Bun__CompileReq__executablePath(request) }.ptr != null;
    const trim_enabled = unsafe { Bun__CompileReq__optionsTrimIsEnabled(options) };
    const obfuscates = unsafe { Bun__CompileReq__optionsObfuscates(options) };
    const emits_symbols = unsafe { Bun__CompileReq__optionsEmitsSymbols(options) };
    const compiled_output = unsafe { Bun__CompileReq__optionsCompiledOutput(options) };
    const asks_for_this_bun = unsafe { Bun__CompileReq__targetIsThisBun(request) }
        && !has_exe_path && !trim_enabled && !product.has_untrimmed && !obfuscates && !emits_symbols;
    const has_launcher = compiled_output == @intFromEnum(CompiledOutput.WithRuntime)
        && asks_for_this_bun && unsafe { Bun__RunCompiled__writesProgramAlone() };

    let details: OpaqueHandle = null;
    if (has_launcher || compiled_output == @intFromEnum(CompiledOutput.ProgramFile)) {
        const file_req = ProgramFileRequestRaw{
            root_dir: unsafe { Bun__CompileReq__rootDir(request) },
            outfile: RawSlice{ ptr: product.outfile.ptr, len: product.outfile.len },
            identity_of_bun: product.identity.bytes, has_launcher: has_launcher,
        };
        let res = ExecutableWriteResult{};
        logPart("behind the engine: the payload");
        unsafe { Bun__Graph__writeProgramFile(&graph, &file_req, &res); }
        if (!applyWriteResult(&res, failure)) return false;
        details = res.details;
    } else {
        let res = ExecutableWriteResult{};
        unsafe { Bun__Graph__writeExecutable(&graph, request, product.outfile.ptr, product.outfile.len, product.plan, &res); }
        if (!applyWriteResult(&res, failure)) return false;
        if (product.has_untrimmed) {
            let untrimmed_res = ExecutableWriteResult{};
            unsafe { Bun__Graph__writeExecutable(&graph, request, product.untrimmed_outfile.ptr, product.untrimmed_outfile.len, product.untrimmed_plan, &untrimmed_res); }
            if (!applyWriteResult(&untrimmed_res, failure)) return false;
        }
        details = res.details;
    }

    if (obfuscates) {
        const loc = executableLocation(unsafe { Bun__CompileReq__rootDir(request) }, product.outfile);
        let map_err = ByteBuffer{};
        if (!unsafe { Bun__Reports__writeObfuscationMapFromBuild(build, loc.dir_fd, loc.path.ptr, loc.path.len, details, &map_err.raw) }) {
            failure.setWithText(CompileFailureKind.Executable, map_err.slice()); return false;
        }
    }
    unsafe {
        Bun__Outcome__finalizeExecutable(outcome, details, trim_enabled, unsafe { Bun__CompileReq__optionsTrimLogs(options) });
        Bun__AotBuild__takeSingleOutputFileToOutcome(build, outcome);
    }
    return true;
}

fn applyWriteResult(res: *const ExecutableWriteResult, failure: *CompileFailureOut): bool {
    if (res.ok) return true;
    if (res.graph_err != null) failure.setGraphError(res.graph_err) else failure.setWithText(CompileFailureKind.Executable, rawSliceToBytes(res.exe_err));
    return false;
}

pub fn executableLocation(root_dir: RawFd, outfile: []const u8): ExecutableLocation {
    if (unsafe { Bun__Core__isWindows() }) return ExecutableLocation{ dir_fd: unsafe { Bun__Sys__Fd__cwd() }, path: outfile };
    return ExecutableLocation{ dir_fd: root_dir, path: pathBasename(outfile) };
}

// Target & Template Verification

fn checkRequest(request: OpaqueHandle, out_target: *CompileTarget, failure: *CompileFailureOut): bool {
    if (!unsafe { Bun__AOT__hasCompiler() }) { failure.setSimple(CompileFailureKind.NoCompiler); return false; }
    if (!unsafe { Bun__CompileReq__targetIsDefault(request) }) { failure.setSimple(CompileFailureKind.CrossCompilation); return false; }
    if (unsafe { Bun__CompileReq__productKind(request) } == @intFromEnum(CompileProductKind.Executable)) {
        const exe_raw = unsafe { Bun__CompileReq__executablePath(request) };
        if (exe_raw.ptr != null) return checkTemplate(rawSliceToBytes(exe_raw), out_target, failure);
    }
    let id_bytes: [16]u8 = [0; 16];
    let err_kind: u8 = 0;
    if (!unsafe { Bun__ExeFormat__findProcessIdentity(&id_bytes, &err_kind) }) {
        failure.kind = CompileFailureKind.NoIdentity; failure.identity_err = err_kind; return false;
    }
    out_target.identity = ExecutableIdentity{ bytes: id_bytes };
    out_target.has_image_form = false; out_target.image_form = 0;
    out_target.left_out = LeftOutOfBuild{ bits: unsafe { Bun__AOT__whatThisBuildLeavesOut() } };
    return true;
}

fn imageFormOf(desc: OpaqueHandle): TargetImageForm? {
    const engine = rawSliceToBytes(unsafe { Bun__ExeFormat__runtimeDescRecord(desc, RUNTIME_DESC_ENGINE) });
    if (engine.len <= OFFSET_OF_IMAGE_FORM_IN_DESCRIPTION) return null;
    const tag = engine[OFFSET_OF_IMAGE_FORM_IN_DESCRIPTION];
    if (tag == 0) return TargetImageForm.Absolute;
    if (tag == 1) return TargetImageForm.PositionIndependent;
    return null;
}

fn leftOutOf(desc: OpaqueHandle): LeftOutOfBuild {
    const rec = rawSliceToBytes(unsafe { Bun__ExeFormat__runtimeDescRecord(desc, RUNTIME_DESC_LEFT_OUT) });
    let bits: u32 = 0;
    if (rec.len > 0 && unsafe { Bun__ExeFormat__leftOutRead(rec.ptr, rec.len, &bits) }) return LeftOutOfBuild{ bits: bits };
    return LeftOutOfBuild{};
}

fn checkTemplate(path: []const u8, out_target: *CompileTarget, failure: *CompileFailureOut): bool {
    let id_bytes: [16]u8 = [0; 16];
    let desc_guard = ScopedHandle{ drop_fn: unsafe { @ptrCast(&Bun__ExeFormat__dropRuntimeDesc) } };
    let stamp: u32 = 0;
    let unreadable_err = ByteBuffer{};
    const status = unsafe { Bun__ExeFormat__readTemplate(path.ptr, path.len, &id_bytes, &desc_guard.handle, &stamp, &unreadable_err.raw) };
    if (status == 2) { failure.setWithText(CompileFailureKind.TemplateUnreadable, unreadable_err.slice()); return false; }
    if (status == 1 || desc_guard.handle == null) { failure.setWithText(CompileFailureKind.TemplateIsNotBun, path); return false; }
    let diff = ByteBuffer{};
    if (findDifference(desc_guard.handle, stamp, &diff)) { failure.setWithPair(CompileFailureKind.TemplateDiffers, path, diff.slice()); return false; }
    out_target.identity = ExecutableIdentity{ bytes: id_bytes };
    if (form := imageFormOf(desc_guard.handle)) { out_target.has_image_form = true; out_target.image_form = @intFromEnum(form); }
    else { out_target.has_image_form = false; out_target.image_form = 0; }
    out_target.left_out = leftOutOf(desc_guard.handle);
    return true;
}

fn findDifference(desc: OpaqueHandle, stamp_of_builtins: u32, out_diff: *ByteBuffer): bool {
    const unreadable_msg: string = "its description of the run time can't be read";
    const host = rawSliceToBytes(unsafe { Bun__ExeFormat__runtimeDescRecord(desc, RUNTIME_DESC_HOST) });
    const rev_raw = if (host.len > 0) unsafe { Bun__ExeFormat__hostRevisionIn(host.ptr, host.len) } else RawSlice{};
    if (rev_raw.ptr == null) { out_diff.appendSlice(unreadable_msg); return true; }
    const revision = rawSliceToBytes(rev_raw);
    const own_revision = rawSliceToBytes(unsafe { Bun__Core__env__gitSha() });
    if (!std.mem.eql(u8, revision, own_revision)) {
        out_diff.appendSlice("it is revision "); out_diff.appendSlice(revision);
        out_diff.appendSlice(" of Bun and this is "); out_diff.appendSlice(own_revision);
        return true;
    }
    if (stamp_of_builtins != unsafe { Bun__AOT__builtinModulesSourceStamp() }) {
        out_diff.appendSlice("its built-in modules have another text"); return true;
    }
    const engine_raw = unsafe { Bun__ExeFormat__runtimeDescRecord(desc, RUNTIME_DESC_ENGINE) };
    const table_raw = unsafe { Bun__ExeFormat__runtimeDescRecord(desc, RUNTIME_DESC_BUILTIN_TABLE) };
    if (engine_raw.ptr == null || table_raw.ptr == null) { out_diff.appendSlice(unreadable_msg); return true; }
    const engine = rawSliceToBytes(engine_raw);
    if (engine.len > 0 && unsafe { Bun__AOT__describeDifferenceOfRuntime(engine.ptr, engine.len, &out_diff.raw) }) return true;
    const table = rawSliceToBytes(table_raw);
    if (table.len > 0 && unsafe { Bun__AOT__describeDifferenceOfRuntime(table.ptr, table.len, &out_diff.raw) }) return true;
    return false;
}

// AOT Build Invocation

fn buildProgram(request: OpaqueHandle, bundler: OpaqueHandle, target: *const CompileTarget, module_prefix: []const u8, out_build: *OpaqueHandle, out_files_checked: *u64): bool {
    let wd = ByteBuffer{};
    let wd_err = ByteBuffer{};
    const has_wd = unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) };

    let abs_outfile = ByteBuffer{};
    let has_abs_outfile = false;
    if (unsafe { Bun__CompileReq__productKind(request) } == @intFromEnum(CompileProductKind.Executable) && has_wd) {
        const out_raw = unsafe { Bun__CompileReq__productOutfile(request) };
        if (out_raw.ptr != null) { pathResolve2(wd.slice(), rawSliceToBytes(out_raw), &abs_outfile); has_abs_outfile = abs_outfile.raw.len > 0; }
    }

    let other_products = ByteList{};
    if (has_abs_outfile) {
        let m1 = ByteBuffer{}; m1.appendSlice(abs_outfile.slice()); m1.appendSlice(".map"); * = other_products.pushClone(m1.slice());
        let m2 = ByteBuffer{}; m2.appendSlice(abs_outfile.slice()); m2.appendSlice(".map.js"); * = other_products.pushClone(m2.slice());
    }
    const meta_count = unsafe { Bun__CompileReq__metafileCount(request) };
    let mi: usize = 0;
    while (mi < meta_count) : (mi += 1) {
        const m_s = rawSliceToBytes(unsafe { Bun__CompileReq__metafileAt(request, mi) });
        if (m_s.len == 0 || !has_wd) continue;
        let abs_meta = ByteBuffer{}; pathResolve2(wd.slice(), m_s, &abs_meta); * = other_products.pushClone(abs_meta.slice());
    }

    let use_outfile = false;
    let replaced_file = ByteBuffer{};
    let has_replaced = false;
    if (has_abs_outfile) {
        const p = abs_outfile.slice();
        if (unsafe { Bun__ExeFormat__isEarlierOutput(p.ptr, p.len) }) { use_outfile = true; } else { has_replaced = findReplacedFile(p, &replaced_file); }
    }

    let raw_others = OwnedVec<RawSlice>{};
    let oi: usize = 0;
    while (oi < other_products.count()) : (oi += 1) {
        const s = other_products.at(oi);
        * = raw_others.push(RawSlice{ ptr: if (s.len == 0) null else s.ptr, len: s.len });
    }

    let build_handle: OpaqueHandle = null;
    let checked: u64 = 0;
    const ok = unsafe {
        Bun__AotBuild__run(
            request, bundler, target,
            if (module_prefix.len == 0) null else module_prefix.ptr, module_prefix.len,
            if (use_outfile) abs_outfile.raw.ptr else null, if (use_outfile) abs_outfile.raw.len else 0, use_outfile,
            if (has_replaced) replaced_file.raw.ptr else null, if (has_replaced) replaced_file.raw.len else 0, has_replaced,
            raw_others.items, raw_others.len, &build_handle, &checked,
        )
    };
    if (!ok) { unsafe { Bun__Log__addBuildFailedErrorIfEmpty(Bun__CompileReq__log(request)); } out_files_checked.* = checked; return false; }
    out_build.* = build_handle;
    return true;
}

// Source Listing & Asset Collection

fn describeSource(path: []const u8, has_fallback: bool, fallback_size: usize, working_dir: []const u8, preserves_symlinks: bool, out: *SourceRecordList) {
    let rp_buf = ByteBuffer{};
    const effective = if (!preserves_symlinks && realPath(path, &rp_buf)) rp_buf.slice() else path;
    let st = StatInfo{};
    let size: u64 = 0;
    if (effective.len > 0 && unsafe { Bun__Sys__stat(effective.ptr, effective.len, &st) }) {
        size = @intCast(if (st.st_size < 0) 0 else st.st_size);
    } else if (has_fallback) { size = @intCast(fallback_size); } else { return; }
    let rel = ByteBuffer{};
    pathRelative(working_dir, effective, &rel);
    if (rel.raw.ptr != null && rel.raw.len > 0) unsafe { Bun__Paths__toPortableInPlace(rel.raw.ptr.?, rel.raw.len); }
    out.push(rel.slice(), size);
}

fn appendSourceWithWal(wd: []const u8, rel_path: []const u8, fsize: usize, has_wal: bool, preserves: bool, out: *SourceRecordList) {
    let abs_path = ByteBuffer{};
    pathResolve2(wd, rel_path, &abs_path);
    describeSource(abs_path.slice(), true, fsize, wd, preserves, out);
    if (has_wal) {
        let wal = ByteBuffer{}; wal.appendSlice(abs_path.slice()); wal.appendSlice("-wal");
        describeSource(wal.slice(), false, 0, wd, preserves, out);
    }
}

fn listSources(output_files: OpaqueHandle, icon: []const u8, working_dir: []const u8, preserves_symlinks: bool, out: *SourceRecordList) {
    if (icon.len > 0) {
        let icon_abs = ByteBuffer{}; pathResolve2(working_dir, icon, &icon_abs);
        describeSource(icon_abs.slice(), false, 0, working_dir, preserves_symlinks, out);
    }
    const count = unsafe { Bun__OutputFiles__len(output_files) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const file = unsafe { Bun__OutputFiles__at(output_files, i) };
        if (unsafe { Bun__OutputFile__outputKind(file) } != @intFromEnum(OutputKind.Asset)) continue;
        const fsize = unsafe { Bun__OutputFile__size(file) };
        const plugin_raw = unsafe { Bun__OutputFile__pluginModule(file) };
        if (plugin_raw.ptr != null) { out.push(rawSliceToBytes(plugin_raw), @intCast(fsize)); continue; }
        const has_wal = unsafe { Bun__OutputFile__includesDatabaseLog(file) };
        const ap_count = unsafe { Bun__OutputFile__assetPathCount(file) };
        let j: usize = 0;
        while (j < ap_count) : (j += 1) {
            appendSourceWithWal(working_dir, rawSliceToBytes(unsafe { Bun__OutputFile__assetPathAt(file, j) }), fsize, has_wal, preserves_symlinks, out);
        }
        const src_s = rawSliceToBytes(unsafe { Bun__OutputFile__srcPath(file) });
        if (src_s.len > 0) appendSourceWithWal(working_dir, src_s, fsize, has_wal, preserves_symlinks, out);
    }
}

fn addAssets(request: OpaqueHandle, has_outfile: bool, outfile: []const u8, root_directory: []const u8, files_for_fs: OpaqueHandle, output_files: OpaqueHandle, out_named_at_root: *ByteBuffer, out_fs_alone_encoded: *ByteBuffer, failure: *CompileFailureOut): bool {
    const options = unsafe { Bun__CompileReq__options(request) };
    const asset_count = unsafe { Bun__CompileReq__assetCount(request) };
    if (unsafe { Bun__CompileReq__optionsRunsInPlace(options) }) {
        return if (asset_count == 0) true else addAssetsInPlace(request, output_files, failure);
    }
    const entry_name = if (has_outfile && outfile.len > 0) rawSliceToBytes(unsafe { Bun__Config__compileOutfile(outfile.ptr, outfile.len) }) else "";
    const log = unsafe { Bun__CompileReq__log(request) };
    const implicit_count = unsafe { Bun__FilesForFs__implicitlyEmbeddedCount(files_for_fs) };

    let asset_paths = FsPathList{};
    if ((asset_count > 0 || implicit_count > 0)
        && !addAssetsUnderRoot(request, files_for_fs, entry_name, root_directory, output_files, log, out_named_at_root, &asset_paths, failure))
    {
        return false;
    }
    let fs_only_paths = FsPathList{};
    addDataFilesUnderRoot(files_for_fs, entry_name, root_directory, output_files, &fs_only_paths);
    warnAboutSharedAssetNames(out_named_at_root.slice(), output_files, log);
    emitNotEmbeddedWarnings(files_for_fs, root_directory, &fs_only_paths, output_files, log);
    fs_only_paths.extendFrom(&asset_paths);
    setTimesOfFolders(&fs_only_paths);
    fs_only_paths.encode(out_fs_alone_encoded);
    return true;
}

fn warnAboutSharedAssetNames(named_at_root: []const u8, output_files: OpaqueHandle, log: OpaqueHandle) {
    let entries = LayerPathList{};
    let shared_names = ByteList{};
    const file_count = unsafe { Bun__OutputFiles__len(output_files) };

    let place: usize = 0;
    let start: usize = 0;
    while (start < named_at_root.len) {
        let end = start;
        while (end < named_at_root.len && named_at_root[end] != 0) : (end += 1) {}
        const folder = named_at_root[start..end];
        start = end + 1;
        if (folder.len == 0) continue;
        const folder_base = pathBasename(folder);
        let fi: usize = 0;
        while (fi < file_count) : (fi += 1) {
            const path = pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(Bun__OutputFiles__at(output_files, fi)) }));
            if (path.len > folder.len && std.mem.startsWith(u8, path, folder) && path[folder.len] == '/') {
                let name = ByteBuffer{}; name.appendSlice(folder_base); name.appendSlice(path[folder.len..path.len]);
                entries.push(name.slice(), place + 1, RawSlice{ ptr: path.ptr, len: path.len });
                * = shared_names.insertUnique(name.slice());
            }
        }
        place += 1;
    }

    let fi: usize = 0;
    while (fi < file_count) : (fi += 1) {
        const path = pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(Bun__OutputFiles__at(output_files, fi)) }));
        if (!std.mem.startsWith(u8, path, "../")) entries.push(path, 0, RawSlice{ ptr: path.ptr, len: path.len });
    }

    let si: usize = 0;
    while (si < shared_names.count()) : (si += 1) {
        const name = shared_names.at(si);
        let match_count: usize = 0;
        let min_layer: usize = 0xFFFFFFFF;
        let first_path: []const u8 = "";
        let ei: usize = 0;
        while (ei < entries.vec.len) : (ei += 1) {
            const pair = unsafe { entries.vec.items.?[ei] };
            if (std.mem.eql(u8, rawBufSlice(pair.name), name)) {
                match_count += 1;
                if (pair.layer < min_layer) { min_layer = pair.layer; first_path = rawSliceToBytes(pair.path); }
            }
        }
        if (match_count <= 1) continue;

        let msg = ByteBuffer{};
        msg.appendSlice("assets ");
        let printed: usize = 0;
        let pass: u8 = 0;
        while (pass < 2) : (pass += 1) {
            let k: usize = 0;
            while (k < entries.vec.len) : (k += 1) {
                const pair = unsafe { entries.vec.items.?[k] };
                if (!std.mem.eql(u8, rawBufSlice(pair.name), name)) continue;
                const is_zero = pair.layer == 0;
                if ((pass == 0 && !is_zero) || (pass == 1 && is_zero)) continue;
                if (printed > 0) msg.appendSlice(" and ");
                msg.appendQuoted(rawSliceToBytes(pair.path));
                printed += 1;
            }
        }
        msg.appendSlice(" share the path "); msg.appendQuoted(name); msg.appendSlice(" in the executable. That path reads ");
        let earlier = ByteBuffer{};
        if (findEarlierEntry(&entries, name, min_layer, &earlier)) {
            msg.appendSlice("none of them: "); msg.appendQuoted(earlier.slice()); msg.appendSlice(" comes first");
        } else { msg.appendQuoted(first_path); }
        msg.appendSlice(". Each asset is also at its own path");
        const s = msg.slice();
        if (s.len > 0) unsafe { Bun__Log__addWarning(log, s.ptr, s.len); }
    }
}

fn findEarlierEntry(entries: *const LayerPathList, name: []const u8, layer: usize, out: *ByteBuffer): bool {
    let pos: usize = 0;
    while (pos < name.len) : (pos += 1) {
        if (name[pos] != '/') continue;
        const ancestor = name[0..pos];
        let i: usize = 0;
        while (i < entries.vec.len) : (i += 1) {
            const pair = unsafe { entries.vec.items.?[i] };
            if (pair.layer < layer && std.mem.eql(u8, rawBufSlice(pair.name), ancestor)) {
                out.clear(); out.appendSlice(rawSliceToBytes(pair.path)); return true;
            }
        }
    }
    let i: usize = 0;
    while (i < entries.vec.len) : (i += 1) {
        const pair = unsafe { entries.vec.items.?[i] };
        if (pair.layer >= layer) continue;
        const held = rawBufSlice(pair.name);
        if (held.len > name.len && std.mem.startsWith(u8, held, name) && held[name.len] == '/') {
            const p = rawSliceToBytes(pair.path);
            const trim = held.len - name.len;
            if (p.len >= trim) { out.clear(); out.appendSlice(p[0..(p.len - trim)]); return true; }
        }
    }
    return false;
}

fn emitNotEmbeddedWarnings(files_for_fs: OpaqueHandle, root_directory: []const u8, fs_only_paths: *const FsPathList, output_files: OpaqueHandle, log: OpaqueHandle) {
    let root = ByteBuffer{};
    pathToPortable(trimTrailingSeparators(root_directory), &root);
    let found = ByteList{};
    let i: usize = 0;
    while (i < fs_only_paths.vec.len) : (i += 1) {
        const e = unsafe { fs_only_paths.vec.items.?[i] };
        if (e.kind == PathKind.File) * = found.insertUnique(rawBufSlice(e.path_raw));
    }
    const out_count = unsafe { Bun__OutputFiles__len(output_files) };
    let oi: usize = 0;
    while (oi < out_count) : (oi += 1) {
        const file = unsafe { Bun__OutputFiles__at(output_files, oi) };
        if (isStandaloneFileKind(unsafe { Bun__OutputFile__outputKind(file) }) && !hasNoText(file)) {
            * = found.insertUnique(pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(file) })));
        }
    }
    const warn_count = unsafe { Bun__FilesForFs__warningCount(files_for_fs) };
    let wi: usize = 0;
    while (wi < warn_count) : (wi += 1) {
        let spelled = ByteBuffer{};
        pathToPortable(rawSliceToBytes(unsafe { Bun__FilesForFs__warningPathAt(files_for_fs, wi) }), &spelled);
        const s = spelled.slice();
        const rel = if (s.len > root.raw.len + 1) s[(root.raw.len + 1)..s.len] else "";
        if (!found.contains(rel)) unsafe { Bun__FilesForFs__emitWarningAt(files_for_fs, wi, log); }
    }
}

// Disk Directory Listing & Data Files Under Root

fn listDirEntries(folder: []const u8, recursive: bool, out_files: *ByteList, out_folders: *ByteList): bool {
    if (folder.len == 0) return false;
    const dir_guard = DirFdGuard{ fd: unsafe { Bun__Sys__openDirForIteration(Bun__Sys__Fd__cwd(), folder.ptr, folder.len) } };
    if (dir_guard.fd < 0) return false;
    const handle_guard = ScopedHandle{
        handle: if (recursive) unsafe { Bun__Sys__walkerInit(dir_guard.fd) } else unsafe { Bun__Sys__dirIterInit(dir_guard.fd) },
        drop_fn: if (recursive) unsafe { @ptrCast(&Bun__Sys__walkerDrop) } else unsafe { @ptrCast(&Bun__Sys__dirIterDrop) },
    };
    if (handle_guard.handle == null) return false;

    let buf = ByteBuffer{};
    let kind: u8 = 0;
    let had_err = false;
    while (if (recursive) unsafe { Bun__Sys__walkerNext(handle_guard.handle, &buf.raw, &kind, &had_err) } else unsafe { Bun__Sys__dirIterNext(handle_guard.handle, &buf.raw, &kind, &had_err) }) {
        if (kind == @intFromEnum(EntryKind.File)) { * = out_files.pushClone(buf.slice()); }
        else if (kind == @intFromEnum(EntryKind.Directory)) { * = out_folders.pushClone(buf.slice()); }
        else { return false; }
        buf.clear();
    }
    return !had_err;
}

fn modifiedAt(path: []const u8): i64? {
    if (path.len == 0) return null;
    let st = StatInfo{};
    return if (unsafe { Bun__Sys__stat(path.ptr, path.len, &st) }) st.st_mtime * 1000 + @divTrunc(st.st_mtime_nsec, 1_000_000) else null;
}

fn folderOfPath(path: []const u8): usize {
    const base_len = pathBasename(path).len;
    return if (path.len <= base_len + 1) 0 else path.len - base_len - 1;
}

fn belowRootSlice(path: []const u8, root_len: usize): []const u8 {
    return if (path.len > root_len + 1) path[(root_len + 1)..path.len] else "";
}

fn isPathInSight(folder: []const u8, root_len: usize, code: *const ByteList, taken: *const ByteList): bool {
    return folder.len == root_len || code.hasPathBelow(folder) || taken.hasPathBelow(belowRootSlice(folder, root_len));
}

fn isOutfilePath(path: []const u8, has_outfile: bool, outfile: []const u8, is_win: bool): bool {
    if (!has_outfile) return false;
    if (std.mem.eql(u8, path, outfile)) return true;
    return is_win && std.mem.endsWith(u8, path, ".exe") && path.len >= 4 && std.mem.eql(u8, path[0..(path.len - 4)], outfile);
}

fn pushFoldersUpTo(path: []const u8, min_len: usize, out: *ByteList) {
    let cur = path;
    while (cur.len > min_len) {
        if (slash := std.mem.lastIndexOfScalar(u8, cur, '/')) {
            if (slash < min_len) break;
            cur = cur[0..slash];
            if (!out.insertUnique(cur)) break;
        } else { break; }
    }
}

fn addDataFilesUnderRoot(files_for_fs: OpaqueHandle, entry_name: []const u8, root_directory: []const u8, output_files: OpaqueHandle, out_fs_paths: *FsPathList) {
    const data_count = unsafe { Bun__FilesForFs__dataPatternCount(files_for_fs) };
    if (data_count == 0) return;

    let root = ByteBuffer{};
    pathToPortable(trimTrailingSeparators(root_directory), &root);
    const root_len = root.raw.len;

    let code = ByteList{};
    const code_count = unsafe { Bun__FilesForFs__codeSeenCount(files_for_fs) };
    let ci: usize = 0;
    while (ci < code_count) : (ci += 1) {
        let p = ByteBuffer{}; pathToPortable(rawSliceToBytes(unsafe { Bun__FilesForFs__codeSeenAt(files_for_fs, ci) }), &p);
        * = code.insertUnique(p.slice());
    }

    let modules_no_text = BytesMap{};
    collectModulesWithoutText(output_files, &modules_no_text);

    let taken = ByteList{};
    const out_count = unsafe { Bun__OutputFiles__len(output_files) };
    let oi: usize = 0;
    while (oi < out_count) : (oi += 1) {
        const f = unsafe { Bun__OutputFiles__at(output_files, oi) };
        if (!hasNoText(f) && isStandaloneFileKind(unsafe { Bun__OutputFile__outputKind(f) })) {
            * = taken.insertUnique(pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) })));
        }
    }

    let wd = ByteBuffer{};
    let wd_err = ByteBuffer{};
    let resolved_outfile = ByteBuffer{};
    const has_outfile = unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) };
    if (has_outfile) {
        pathResolve2(wd.slice(), entry_name, &resolved_outfile);
        if (resolved_outfile.raw.ptr != null && resolved_outfile.raw.len > 0) unsafe { Bun__Paths__toPortableInPlace(resolved_outfile.raw.ptr.?, resolved_outfile.raw.len); }
    }
    const is_win = unsafe { Bun__Core__isWindows() };

    const temp_guard = ScopedHandle{ handle: unsafe { Bun__OutputFiles__createTemp() }, drop_fn: unsafe { @ptrCast(&Bun__OutputFiles__dropTemp) } };
    let data_map = BytesMap{};
    let data_keys = ByteList{};

    let di: usize = 0;
    while (di < data_count) : (di += 1) {
        const df = rawSliceToBytes(unsafe { Bun__FilesForFs__dataPatternAt(files_for_fs, di) });
        let spelled = ByteBuffer{}; pathToPortable(df, &spelled);
        const sp = spelled.slice();
        let under_root = ByteBuffer{};
        if (!(std.mem.startsWith(u8, sp, root.slice()) && sp.len > root_len && sp[root_len] == '/')
            || !pathFromRoot(root_directory, "/", df, &under_root)
            || !std.mem.eql(u8, under_root.slice(), belowRootSlice(sp, root_len))) continue;
        const one_temp = ScopedHandle{ handle: unsafe { Bun__OutputFiles__createTemp() }, drop_fn: unsafe { @ptrCast(&Bun__OutputFiles__dropTemp) } };
        let col_err = ByteBuffer{};
        if (!unsafe { Bun__OutputFiles__collectAssets(df.ptr, df.len, one_temp.handle, &col_err.raw) }) continue;
        const n = unsafe { Bun__OutputFiles__len(one_temp.handle) };
        if (n == 0) continue;
        const f = unsafe { Bun__OutputFiles__at(one_temp.handle, n - 1) };
        if (unsafe { Bun__OutputFile__size(f) } == 0 && std.mem.endsWith(u8, rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) }), ".json")) continue;
        unsafe { Bun__OutputFile__pushAssetPath(f, df.ptr, df.len); }
        const idx = unsafe { Bun__OutputFiles__moveFromTemp(temp_guard.handle, one_temp.handle, n - 1) };
        if (!data_map.containsKey(sp)) * = data_keys.pushClone(sp);
        data_map.putUsize(sp, idx);
    }

    let brought_into_sight = BytesMap{};
    let length_of_top = BytesMap{};
    const dk_count = data_keys.count();
    let ki: usize = 0;
    while (ki < dk_count) : (ki += 1) {
        const sp = data_keys.at(ki);
        let highest: []const u8 = "";
        let has_highest = false;
        let folder = sp[0..folderOfPath(sp)];
        while (!isPathInSight(folder, root_len, &code, &taken)) {
            highest = folder; has_highest = true;
            const next_len = folderOfPath(folder);
            if (next_len == 0 || next_len >= folder.len) break;
            folder = folder[0..next_len];
        }
        if (!has_highest) continue;
        length_of_top.putUsize(sp, highest.len);
        if (brought_into_sight.containsKey(highest)) continue;

        let files = ByteList{};
        let folders = ByteList{};
        let is_whole = false;
        if (listDirEntries(highest, true, &files, &folders)) {
            let with_files = ByteList{};
            let fi: usize = 0;
            while (fi < files.count()) : (fi += 1) {
                let inner = files.at(fi);
                while (end := std.mem.lastIndexOfScalar(u8, inner, '/')) { inner = inner[0..end]; if (!with_files.insertUnique(inner)) break; }
            }
            is_whole = true;
            let fj: usize = 0;
            while (fj < files.count()) : (fj += 1) {
                let full = ByteBuffer{}; joinSlash(highest, files.at(fj), &full);
                if (!data_map.containsKey(full.slice()) && !isOutfilePath(full.slice(), has_outfile, resolved_outfile.slice(), is_win)) { is_whole = false; break; }
            }
            if (is_whole) {
                let dj: usize = 0;
                while (dj < folders.count()) : (dj += 1) { if (!with_files.contains(folders.at(dj))) { is_whole = false; break; } }
            }
        }
        brought_into_sight.putBool(highest, is_whole);
    }

    let is_held_whole = BytesMap{};
    const entry_base = pathBasename(entry_name);
    let si: usize = 0;
    while (si < dk_count) : (si += 1) {
        const sp = data_keys.at(si);
        const under = belowRootSlice(sp, root_len);
        const first_len = std.mem.indexOfScalar(u8, under, '/') ?? under.len;
        if (std.mem.eql(u8, under[0..first_len], entry_base) || taken.contains(under)) continue;
        const folder = sp[0..folderOfPath(sp)];
        let is_whole = false;
        if (isPathInSight(folder, root_len, &code, &taken)) {
            if (cached := is_held_whole.getBool(folder)) { is_whole = cached; }
            else {
                let files = ByteList{};
                let folders = ByteList{};
                if (listDirEntries(folder, false, &files, &folders)) {
                    is_whole = true;
                    let fi: usize = 0;
                    while (fi < files.count()) : (fi += 1) {
                        let full = ByteBuffer{}; joinSlash(folder, files.at(fi), &full);
                        const fp = full.slice();
                        if (!data_map.containsKey(fp) && !isOutfilePath(fp, has_outfile, resolved_outfile.slice(), is_win)
                            && !code.contains(fp) && !taken.contains(belowRootSlice(fp, root_len))) { is_whole = false; break; }
                    }
                    if (is_whole) {
                        let dj: usize = 0;
                        while (dj < folders.count()) : (dj += 1) {
                            let full = ByteBuffer{}; joinSlash(folder, folders.at(dj), &full);
                            const fp = full.slice();
                            if (!isPathInSight(fp, root_len, &code, &taken) && !(brought_into_sight.getBool(fp) ?? false)) { is_whole = false; break; }
                        }
                    }
                }
                is_held_whole.putBool(folder, is_whole);
            }
        } else if (top_len := length_of_top.getUsize(sp)) {
            is_whole = brought_into_sight.getBool(sp[0..top_len]) ?? false;
        }
        if (!is_whole) continue;
        if (temp_idx := data_map.removeUsize(sp)) {
            out_fs_paths.push(under, modifiedAt(sp) ?? 0, PathKind.File, false);
            unsafe { Bun__OutputFile__setDestPath(Bun__OutputFiles__at(temp_guard.handle, temp_idx), under.ptr, under.len); }
            * = addAssetFromTemp(temp_guard.handle, temp_idx, &modules_no_text, output_files);
        }
    }

    let folder_set = ByteList{};
    let pi: usize = 0;
    while (pi < out_fs_paths.vec.len) : (pi += 1) {
        const rel = out_fs_paths.atPath(pi);
        let full = ByteBuffer{}; joinSlash(root.slice(), rel, &full);
        if (top_len := length_of_top.getUsize(full.slice())) {
            pushFoldersUpTo(rel, if (top_len > root_len + 1) top_len - root_len - 1 else 1, &folder_set);
        }
    }
    let fi: usize = 0;
    while (fi < folder_set.count()) : (fi += 1) { out_fs_paths.push(folder_set.at(fi), 0, PathKind.Folder, false); }
}

// Asset Helpers & Root / In-Place Embedding

fn isStandaloneFileKind(kind: u8): bool {
    return kind == @intFromEnum(OutputKind.EntryPoint) || kind == @intFromEnum(OutputKind.Chunk)
        || kind == @intFromEnum(OutputKind.Asset) || kind == @intFromEnum(OutputKind.Bytecode);
}

fn hasNoText(file: OpaqueHandle): bool {
    const kind = unsafe { Bun__OutputFile__outputKind(file) };
    return unsafe { Bun__OutputFile__size(file) } == 0 && kind != @intFromEnum(OutputKind.Asset) && isStandaloneFileKind(kind);
}

fn collectModulesWithoutText(output_files: OpaqueHandle, out: *BytesMap) {
    const count = unsafe { Bun__OutputFiles__len(output_files) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const file = unsafe { Bun__OutputFiles__at(output_files, i) };
        if (hasNoText(file)) out.putUsize(pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(file) })), i);
    }
}

fn addAssetFromTemp(temp_files: OpaqueHandle, temp_idx: usize, modules_no_text: *BytesMap, output_files: OpaqueHandle): usize {
    const dest = rawSliceToBytes(unsafe { Bun__OutputFile__destPath(Bun__OutputFiles__at(temp_files, temp_idx)) });
    if (existing_idx := modules_no_text.removeUsize(dest)) {
        unsafe { Bun__OutputFiles__replaceAtFromTemp(output_files, existing_idx, temp_files, temp_idx); }
        return existing_idx;
    }
    return unsafe { Bun__OutputFiles__moveFromTemp(output_files, temp_files, temp_idx) };
}

fn addAssetsUnderRoot(request: OpaqueHandle, files_for_fs: OpaqueHandle, entry_name: []const u8, root_directory: []const u8, output_files: OpaqueHandle, log: OpaqueHandle, out_named_at_root: *ByteBuffer, out_paths: *FsPathList, failure: *CompileFailureOut): bool {
    let wd = ByteBuffer{};
    let wd_err = ByteBuffer{};
    if (!unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) }) { failure.setWithText(CompileFailureKind.AssetsWorkingDirUnreadable, wd_err.slice()); return false; }

    let modules_no_text = BytesMap{};
    collectModulesWithoutText(output_files, &modules_no_text);
    let paths_of_files_given = ByteList{};
    let outside_folders = ByteList{};
    let taken = BytesMap{};

    const existing_count = unsafe { Bun__OutputFiles__len(output_files) };
    let ei: usize = 0;
    while (ei < existing_count) : (ei += 1) {
        const f = unsafe { Bun__OutputFiles__at(output_files, ei) };
        if (!hasNoText(f) && isStandaloneFileKind(unsafe { Bun__OutputFile__outputKind(f) })) {
            taken.putOptionalUsize(pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) })), true, ei);
        }
    }

    const explicit_count = unsafe { Bun__CompileReq__assetCount(request) };
    const total = explicit_count + unsafe { Bun__FilesForFs__implicitlyEmbeddedCount(files_for_fs) };
    const entry_base = pathBasename(entry_name);

    let ai: usize = 0;
    while (ai < total) : (ai += 1) {
        const origin = if (ai < explicit_count) AssetOrigin.Explicit else AssetOrigin.Implicit;
        const asset = rawSliceToBytes(if (origin == AssetOrigin.Explicit) unsafe { Bun__CompileReq__assetAt(request, ai) } else unsafe { Bun__FilesForFs__implicitlyEmbeddedAt(files_for_fs, ai - explicit_count) });
        const temp_files = ScopedHandle{ handle: unsafe { Bun__OutputFiles__createTemp() }, drop_fn: unsafe { @ptrCast(&Bun__OutputFiles__dropTemp) } };
        let col_err = ByteBuffer{};
        if (!unsafe { Bun__OutputFiles__collectAssets(asset.ptr, asset.len, temp_files.handle, &col_err.raw) }) {
            if (origin == AssetOrigin.Implicit) continue;
            failure.setWithText(CompileFailureKind.AssetsNotCollected, col_err.slice()); return false;
        }

        const asset_path = pathWithoutTrailingSep(asset);
        const asset_base = pathBasename(asset_path);
        let asset_name = ByteBuffer{};
        if (asset_base.len > 0) unsafe { Bun__Paths__toEmbeddedName(asset_base.ptr, asset_base.len, &asset_name.raw); }
        let from_root = ByteBuffer{};
        const has_from_root = pathFromRoot(root_directory, wd.slice(), asset_path, &from_root);
        const embedded_path = if (has_from_root) from_root.slice() else asset_name.slice();
        const first_len = std.mem.indexOfScalar(u8, embedded_path, '/') ?? embedded_path.len;
        const is_at_entry = std.mem.eql(u8, embedded_path[0..first_len], entry_base);
        if (is_at_entry && origin == AssetOrigin.Implicit) continue;
        if (is_at_entry) { failure.setWithText(CompileFailureKind.AssetsEmbedsAtEntryPoint, asset); return false; }

        const collected_count = unsafe { Bun__OutputFiles__len(temp_files.handle) };
        let is_folder = collected_count > 0;
        let ci: usize = 0;
        while (ci < collected_count) : (ci += 1) {
            if (std.mem.eql(u8, rawSliceToBytes(unsafe { Bun__OutputFile__destPath(Bun__OutputFiles__at(temp_files.handle, ci)) }), asset_name.slice())) { is_folder = false; break; }
        }
        if (has_from_root && is_folder) {
            let folder_given = ByteBuffer{}; graphPath(from_root.slice(), "", &folder_given);
            if (std.mem.startsWith(u8, folder_given.slice(), "../")) * = outside_folders.pushClone(folder_given.slice());
        }

        let fi: usize = 0;
        while (fi < collected_count) : (fi += 1) {
            const f = unsafe { Bun__OutputFiles__at(temp_files.handle, fi) };
            let cur_dest = ByteBuffer{}; cur_dest.appendSlice(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) }));
            const is_file_given = std.mem.eql(u8, cur_dest.slice(), asset_name.slice());
            const skip = if (asset_name.raw.len < cur_dest.raw.len) asset_name.raw.len else cur_dest.raw.len;
            let path_on_disk = ByteBuffer{}; path_on_disk.appendSlice(asset_path); path_on_disk.appendSlice(cur_dest.slice()[skip..cur_dest.raw.len]);

            if (path_on_disk.raw.len > 0 && unsafe { Bun__OutputFile__replaceWithDatabaseLog(f, path_on_disk.raw.ptr.?, path_on_disk.raw.len) }) {
                unsafe { Bun__OutputFile__setIncludesDatabaseLog(f, true); }
            }
            let source = ByteBuffer{}; pathResolve2(wd.slice(), path_on_disk.slice(), &source);
            if (source.raw.len > 0) unsafe { Bun__OutputFile__pushAssetPath(f, source.raw.ptr.?, source.raw.len); }

            if (has_from_root) {
                const path_in_asset = if (std.mem.startsWith(u8, cur_dest.slice(), asset_name.slice())) cur_dest.slice()[asset_name.raw.len..cur_dest.raw.len] else "";
                let new_dest = ByteBuffer{}; graphPath(from_root.slice(), path_in_asset, &new_dest);
                cur_dest.clear(); cur_dest.appendSlice(new_dest.slice());
                if (cur_dest.raw.len > 0) unsafe { Bun__OutputFile__setDestPath(f, cur_dest.raw.ptr.?, cur_dest.raw.len); }
            }

            const dest_s = cur_dest.slice();
            if (origin == AssetOrigin.Implicit && taken.containsKey(dest_s)) continue;
            const f_size = unsafe { Bun__OutputFile__size(f) };
            if (origin == AssetOrigin.Implicit && f_size > LARGE_FILE_SIZE) {
                let warn = ByteBuffer{};
                warn.appendSlice("the executable embeds "); warn.appendQuoted(dest_s);
                warn.appendSlice(", which a package reads: "); warn.appendUint(f_size / (1024 * 1024)); warn.appendSlice(" MB");
                const ws = warn.slice(); unsafe { Bun__Log__addWarning(log, ws.ptr, ws.len); }
            }
            if (is_file_given && origin == AssetOrigin.Explicit) * = paths_of_files_given.pushClone(dest_s);
            pushAssetPaths(dest_s, path_on_disk.slice(), origin, out_paths);

            if (!taken.containsKey(dest_s)) {
                taken.putOptionalUsize(dest_s, false, 0);
                * = addAssetFromTemp(temp_files.handle, fi, &modules_no_text, output_files);
                continue;
            }
            if (earlier_idx := taken.getUsize(dest_s)) {
                const earlier_f = unsafe { Bun__OutputFiles__at(output_files, earlier_idx) };
                let ev = RawSlice{}; let fv = RawSlice{};
                if (unsafe { Bun__OutputFile__valueBytes(earlier_f, &ev) } && unsafe { Bun__OutputFile__valueBytes(f, &fv) }
                    && std.mem.eql(u8, rawSliceToBytes(ev), rawSliceToBytes(fv)))
                {
                    unsafe { Bun__OutputFile__copyAssetPathsFrom(earlier_f, f); }
                    taken.putOptionalUsize(dest_s, false, 0);
                    continue;
                }
            }
            failure.setWithPair(CompileFailureKind.AssetsCollides, asset, dest_s); return false;
        }
    }
    findAssetsNamedAtRoot(&paths_of_files_given, &outside_folders, output_files, out_named_at_root);
    return true;
}

fn pushAssetPaths(path_below_root_in: []const u8, path_on_disk: []const u8, origin: AssetOrigin, paths: *FsPathList) {
    const p = pathWithoutLeadingDotSlash(path_below_root_in);
    const above = std.mem.startsWith(u8, p, "../");
    paths.push(p, if (!above) (modifiedAt(path_on_disk) ?? 0) else 0, PathKind.File, origin == AssetOrigin.Explicit);
    if (above) return;
    let folders = ByteList{}; pushFoldersUpTo(p, 1, &folders);
    let i: usize = 0; while (i < folders.count()) : (i += 1) { paths.push(folders.at(i), 0, PathKind.Folder, true); }
}

fn setTimesOfFolders(paths: *FsPathList) {
    let newest = BytesMap{};
    let i: usize = 0;
    while (i < paths.vec.len) : (i += 1) {
        const e = unsafe { paths.vec.items.?[i] };
        if (e.kind != PathKind.File) continue;
        let folders = ByteList{}; pushFoldersUpTo(rawBufSlice(e.path_raw), 1, &folders);
        let j: usize = 0;
        while (j < folders.count()) : (j += 1) {
            const folder = folders.at(j);
            if (cur := newest.getI64(folder)) { if (e.modified_at > cur) newest.putI64(folder, e.modified_at); }
            else { newest.putI64(folder, e.modified_at); }
        }
    }
    let k: usize = 0;
    while (k < paths.vec.len) : (k += 1) {
        const e = unsafe { paths.vec.items.?[k] };
        if (e.kind == PathKind.Folder) unsafe { paths.vec.items.?[k].modified_at = newest.getI64(rawBufSlice(e.path_raw)) ?? 0; }
    }
}

fn findAssetsNamedAtRoot(paths_of_files_given: *const ByteList, outside_folders: *const ByteList, output_files: OpaqueHandle, out: *ByteBuffer) {
    const file_count = unsafe { Bun__OutputFiles__len(output_files) };
    const given_count = paths_of_files_given.count();
    let i: usize = 0;
    while (i < given_count) : (i += 1) {
        const path = paths_of_files_given.at(i);
        const base = pathBasename(path);
        let share_count: usize = 0;
        let j: usize = 0;
        while (j < given_count) : (j += 1) { if (std.mem.eql(u8, pathBasename(paths_of_files_given.at(j)), base)) share_count += 1; }
        if (share_count > 1) continue;
        let is_taken = false;
        let fi: usize = 0;
        while (fi < file_count) : (fi += 1) {
            const f = unsafe { Bun__OutputFiles__at(output_files, fi) };
            if (!isStandaloneFileKind(unsafe { Bun__OutputFile__outputKind(f) })) continue;
            const dest = pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) }));
            if (std.mem.startsWith(u8, dest, base) && (dest.len == base.len || dest[base.len] == '/')) { is_taken = true; break; }
        }
        if (!is_taken) { out.appendSlice(path); out.appendByte(0); }
    }
    let oi: usize = 0;
    while (oi < outside_folders.count()) : (oi += 1) {
        const folder = outside_folders.at(oi);
        const base = pathBasename(folder);
        let is_root_file = false;
        let fi: usize = 0;
        while (fi < file_count) : (fi += 1) {
            const f = unsafe { Bun__OutputFiles__at(output_files, fi) };
            if (!isStandaloneFileKind(unsafe { Bun__OutputFile__outputKind(f) })) continue;
            if (std.mem.eql(u8, pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) })), base)) { is_root_file = true; break; }
        }
        if (!is_root_file) { out.appendSlice(folder); out.appendByte(0); }
    }
}

fn pathFromRoot(root_directory: []const u8, working_directory: []const u8, asset_path: []const u8, out: *ByteBuffer): bool {
    let written_path = ByteBuffer{}; pathResolve2(working_directory, asset_path, &written_path);
    const wp = written_path.slice();
    const written_folder = pathDirname(wp) ?? return false;
    let real_folder_buf = ByteBuffer{};
    const has_real = realPath(written_folder, &real_folder_buf);
    let folders = ByteBuffer{};
    let found = has_real && tryStripRootPrefix(real_folder_buf.slice(), root_directory, &folders);
    if (!found) found = tryStripRootPrefix(written_folder, root_directory, &folders);
    if (!found) {
        let rel = ByteBuffer{}; pathRelative(root_directory, if (has_real) real_folder_buf.slice() else written_folder, &rel);
        if (std.mem.startsWith(u8, rel.slice(), "..")) { folders.appendSlice(rel.slice()); folders.appendByte('/'); found = true; }
    }
    if (!found) return false;
    out.clear(); out.appendSlice(folders.slice()); out.appendSlice(pathBasename(wp));
    return true;
}

fn tryStripRootPrefix(folder: []const u8, root_dir: []const u8, out_folders: *ByteBuffer): bool {
    if (folder.len == 0 || root_dir.len == 0) return false;
    const raw = unsafe { Bun__Paths__stripPrefix(folder.ptr, folder.len, root_dir.ptr, root_dir.len) };
    if (raw.ptr == null) return false;
    if (raw.len > 0) { out_folders.appendSlice(rawSliceToBytes(raw)); out_folders.appendByte('/'); }
    return true;
}

fn addAssetsInPlace(request: OpaqueHandle, output_files: OpaqueHandle, failure: *CompileFailureOut): bool {
    let wd = ByteBuffer{}; let wd_err = ByteBuffer{};
    if (!unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) }) { failure.setWithText(CompileFailureKind.AssetsWorkingDirUnreadable, wd_err.slice()); return false; }

    let embedded = ByteList{};
    const out_count = unsafe { Bun__OutputFiles__len(output_files) };
    let oi: usize = 0;
    while (oi < out_count) : (oi += 1) {
        const f = unsafe { Bun__OutputFiles__at(output_files, oi) };
        if (unsafe { Bun__OutputFile__size(f) } > 0 || unsafe { Bun__OutputFile__outputKind(f) } == @intFromEnum(OutputKind.Asset)) {
            * = embedded.insertUnique(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) }));
        }
    }
    let modules_no_text = BytesMap{}; collectModulesWithoutText(output_files, &modules_no_text);
    let added = BytesMap{};

    const asset_count = unsafe { Bun__CompileReq__assetCount(request) };
    let ai: usize = 0;
    while (ai < asset_count) : (ai += 1) {
        const asset = rawSliceToBytes(unsafe { Bun__CompileReq__assetAt(request, ai) });
        const temp_files = ScopedHandle{ handle: unsafe { Bun__OutputFiles__createTemp() }, drop_fn: unsafe { @ptrCast(&Bun__OutputFiles__dropTemp) } };
        let col_err = ByteBuffer{};
        if (!unsafe { Bun__OutputFiles__collectAssets(asset.ptr, asset.len, temp_files.handle, &col_err.raw) }) {
            failure.setWithText(CompileFailureKind.AssetsNotCollected, col_err.slice()); return false;
        }
        const asset_path = pathWithoutTrailingSep(asset);
        const asset_base = pathBasename(asset_path);
        let asset_name = ByteBuffer{};
        if (asset_base.len > 0) unsafe { Bun__Paths__toEmbeddedName(asset_base.ptr, asset_base.len, &asset_name.raw); }
        let written_path = ByteBuffer{}; pathResolve2(wd.slice(), asset_path, &written_path);
        let rp = ByteBuffer{};
        if (!realPath(written_path.slice(), &rp)) { failure.setWithPair(CompileFailureKind.AssetsUnreadable, asset, "realpath failed"); return false; }

        const collected = unsafe { Bun__OutputFiles__len(temp_files.handle) };
        let fi: usize = 0;
        while (fi < collected) : (fi += 1) {
            const f = unsafe { Bun__OutputFiles__at(temp_files.handle, fi) };
            const dest_orig = rawSliceToBytes(unsafe { Bun__OutputFile__destPath(f) });
            const path_in_asset = if (std.mem.startsWith(u8, dest_orig, asset_name.slice())) dest_orig[asset_name.raw.len..dest_orig.len] else "";
            let written_dest = ByteBuffer{}; graphPath(written_path.slice(), path_in_asset, &written_dest);
            if (embedded.contains(written_dest.slice())) continue;

            let source = ByteBuffer{}; source.appendSlice(written_path.slice()); source.appendSlice(path_in_asset);
            if (source.raw.len > 0) unsafe { Bun__OutputFile__pushAssetPath(f, source.raw.ptr.?, source.raw.len); }

            if (!std.mem.eql(u8, rp.slice(), written_path.slice())) {
                let real_dest = ByteBuffer{}; graphPath(rp.slice(), path_in_asset, &real_dest);
                let val_raw = RawSlice{}; * = unsafe { Bun__OutputFile__valueBytes(f, &val_raw) };
                if (earlier_idx := added.getUsize(real_dest.slice())) {
                    let ev_raw = RawSlice{}; * = unsafe { Bun__OutputFile__valueBytes(Bun__OutputFiles__at(output_files, earlier_idx), &ev_raw) };
                    if (!std.mem.eql(u8, rawSliceToBytes(ev_raw), rawSliceToBytes(val_raw))) { failure.setWithPair(CompileFailureKind.AssetsCollides, asset, real_dest.slice()); return false; }
                } else {
                    const new_idx = unsafe { Bun__OutputFiles__pushNewAsset(output_files, real_dest.raw.ptr.?, real_dest.raw.len, val_raw.ptr, val_raw.len, false) };
                    unsafe { Bun__OutputFile__copyAssetPathsFrom(Bun__OutputFiles__at(output_files, new_idx), f); }
                    added.putUsize(real_dest.slice(), new_idx);
                }
            }
            if (written_dest.raw.len > 0) unsafe { Bun__OutputFile__setDestPath(f, written_dest.raw.ptr.?, written_dest.raw.len); }
            if (earlier_idx := added.getUsize(written_dest.slice())) {
                let ev_raw = RawSlice{}; let fv_raw = RawSlice{};
                * = unsafe { Bun__OutputFile__valueBytes(Bun__OutputFiles__at(output_files, earlier_idx), &ev_raw) };
                * = unsafe { Bun__OutputFile__valueBytes(f, &fv_raw) };
                if (!std.mem.eql(u8, rawSliceToBytes(ev_raw), rawSliceToBytes(fv_raw))) { failure.setWithPair(CompileFailureKind.AssetsCollides, asset, written_dest.slice()); return false; }
            } else { added.putUsize(written_dest.slice(), addAssetFromTemp(temp_files.handle, fi, &modules_no_text, output_files)); }
        }
    }
    return true;
}

// Root Location & Entry Point Pairing

fn findRootBelowWorkingDirectory(root_directory: []const u8, out: *ByteBuffer): bool {
    let wd = ByteBuffer{}; let wd_err = ByteBuffer{};
    if (!unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) }) return false;
    let rel = ByteBuffer{}; pathRelative(wd.slice(), root_directory, &rel);
    const s = rel.slice();
    let idx: usize = 0; let first = true; let goes_up = false;
    while (idx < s.len) {
        let end = idx;
        while (end < s.len && !unsafe { Bun__Paths__isSep(s[end]) }) : (end += 1) {}
        const comp = s[idx..end]; idx = end + 1;
        if (comp.len == 0) continue;
        if (first) { first = false; goes_up = std.mem.eql(u8, comp, ".."); }
        else if (goes_up && !std.mem.eql(u8, comp, "..")) return false;
    }
    out.clear(); out.appendSlice(s);
    return true;
}

fn findRootFromExecutable(root_directory: []const u8, outfile: []const u8, out: *ByteBuffer): bool {
    let wd = ByteBuffer{}; let wd_err = ByteBuffer{};
    if (!unsafe { Bun__Sys__getcwd(&wd.raw, &wd_err.raw) }) return false;
    let abs_out = ByteBuffer{}; pathResolve2(wd.slice(), outfile, &abs_out);
    const folder = pathDirnameOrRoot(abs_out.slice());
    let rel = ByteBuffer{}; pathRelative(folder, root_directory, &rel);
    const root = rel.slice();
    if (root.len > 0 && unsafe { Bun__Paths__isAbsolute(root.ptr, root.len) }) return false;

    let ups: usize = 0; let total_non_empty: usize = 0; let counting_ups = true; let i: usize = 0;
    while (i < root.len) {
        let end = i;
        while (end < root.len && !unsafe { Bun__Paths__isSep(root[end]) }) : (end += 1) {}
        const seg = root[i..end]; i = end + 1;
        if (seg.len > 0) { total_non_empty += 1; if (counting_ups && std.mem.eql(u8, seg, "..")) { ups += 1; } else { counting_ups = false; } }
        else { counting_ups = false; }
    }
    let depth: usize = 0; let j: usize = 0;
    while (j < folder.len) {
        let end = j;
        while (end < folder.len && !unsafe { Bun__Paths__isSep(folder[end]) }) : (end += 1) {}
        if (end > j) depth += 1;
        j = end + 1;
    }
    if (ups < depth && (total_non_empty - ups) <= 2) { out.clear(); out.appendSlice(root); return true; }
    return false;
}

pub fn pairEntryPoints(build: OpaqueHandle, runs_in_place: bool, out_pairs: *OwnedVec<CompiledEntryPointInput>, failure: *CompileFailureOut): bool {
    const ep_count = unsafe { Bun__AotBuild__entryPointCount(build) };
    if (ep_count != unsafe { Bun__AotBuild__engineEntryModuleIdCount(build) }) { failure.setCorruptedProgram(); return false; }
    let i: usize = 0;
    while (i < ep_count) : (i += 1) {
        const mod_id = unsafe { Bun__AotBuild__engineEntryModuleIdAt(build, i) };
        const src_raw = unsafe { Bun__AotBuild__entryPointSourcePath(build, i) };
        const mod_raw = unsafe { Bun__AotBuild__entryPointModulePath(build, i) };
        * = out_pairs.push(CompiledEntryPointInput{ module_id: mod_id, source_path: if (runs_in_place) src_raw else mod_raw, module_path: mod_raw });
    }
    return true;
}

pub fn pairEmbeddedCopies(pairs: *OwnedVec<CompiledEntryPointInput>, build: OpaqueHandle, output_files: OpaqueHandle, failure: *CompileFailureOut): bool {
    let seen_paths = ByteList{};
    const file_count = unsafe { Bun__OutputFiles__len(output_files) };
    const ep_count = unsafe { Bun__AotBuild__entryPointCount(build) };
    let fi: usize = 0;
    while (fi < file_count) : (fi += 1) {
        const copy = unsafe { Bun__OutputFiles__at(output_files, fi) };
        const is_first = seen_paths.insertUnique(pathWithoutLeadingDotSlash(rawSliceToBytes(unsafe { Bun__OutputFile__destPath(copy) })));
        let val_raw = RawSlice{};
        const is_held = unsafe { Bun__OutputFile__valueBytes(copy, &val_raw) };
        const is_copy = !unsafe { Bun__OutputFile__hasEntryPointIndex(copy) } && unsafe { Bun__OutputFile__outputKind(copy) } == @intFromEnum(OutputKind.Asset);
        if (!is_first || !is_held || !is_copy) continue;

        let found_pos: usize? = null;
        let ei: usize = 0;
        while (ei < ep_count) : (ei += 1) { if (unsafe { Bun__AotBuild__entryPointIsSourceOf(build, ei, copy) }) { found_pos = ei; break; } }
        const pos = found_pos ?? continue;
        if (pos >= pairs.len || pairs.len > 0xFFFFFFFF) { failure.setCorruptedProgram(); return false; }
        const compiled = unsafe { pairs.items.?[pos] };
        unsafe { Bun__OutputFile__setEntryPointIndex(copy, @intCast(pairs.len)); }
        * = pairs.push(CompiledEntryPointInput{ module_id: compiled.module_id, source_path: compiled.source_path, module_path: compiled.module_path });
    }
    return true;
}
