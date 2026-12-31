// Source: bun-v1.5.0 src/install/PackageManager.rs | Eco: decouple
const PackageIDList = std.array_list.Aligned(PackageID, null);
const PreinstallStateList = std.array_list.Aligned(PreinstallState, null);
const StringList = std.array_list.Aligned(string, null);
const PatchedDepsToRemoveMap = std.array_hash_map.ArrayHashMapUnmanaged(PackageNameAndVersionHash, void, ArrayIdentityContext.U64, false);
pub struct RetryQueue {
    announced: bool = false,
    announced_asked: u16 = 0,
}

pub struct CloseGuard<T> {
    ptr: (*T)? = null,
    ~init() {
        if (p := _.ptr) p.close();
    }
}

pub struct DeinitGuard<T> {
    ptr: (*T)? = null,
    ~init() {
        if (p := _.ptr) p.deinit();
    }
}

pub struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: T? = null,
    ~init() {
        if (s := _.slice) unsafe { _.allocator.free(s); }
    }
}

pub struct RootPackageId_ {
    id: PackageID? = null,
    fn get(*_, lockfile: *const Lockfile, workspace_name_hash: PackageNameHash?): PackageID {
        if (existing := _.id) return existing;
        const resolved = lockfile.getWorkspacePackageID(workspace_name_hash);
        _.id = resolved;
        return resolved;
    }
}

struct NetworkTaskPtrHolder { p: *NetworkTask }
struct PatchTaskPtrHolder { p: *PatchTask }

@root struct PackageManager {
cache_directory_: std.fs.Dir? = null,
cache_directory_path: stringZ = "",
project_root: string = "",
root_dir: *Fs.FileSystem.DirEntry,
allocator: std.mem.Allocator,
log: *logger.Log,
resolve_tasks: ResolveTaskQueue = {},
timestamp_for_manifest_cache_control: u32 = 0,
extracted_count: u32 = 0,
default_features: Features = {},
summary: Lockfile.Package.Diff.Summary = {},
dedupe_report: bun.install.dedupe.Report? = null,
audit_fix_pins: []bun.install.audit_fix.PlannedFix = [],
filtered_link_targets: workspace_selection_mod.LinkTargets? = null,
pending_filtered_write: (*add_remove_with_filter_mod.PendingWrite)? = null,
edited_package_jsons: std.array_list.Managed(package_json_write_back_mod.EditedPackageJson) = std.array_list.Managed(package_json_write_back_mod.EditedPackageJson).init(bun.default_allocator),
catalog_add: add_catalog_mod.State = add_catalog_mod.State.init(bun.default_allocator),
update_target_workspaces: ([]UpdateTargetWorkspace)? = null,
named_update_reachable: bun.bit_set.DynamicBitSet? = null,
kept_patched: PackageIDList = .{},
kept_patched_text: []const u8 = "",
updating_catalogs: std.array_list.Managed(CatalogUpdateInfo) = std.array_list.Managed(CatalogUpdateInfo).init(bun.default_allocator),
env: *DotEnv.Loader,
progress: Progress = {},
downloads_node: (*Progress.Node)? = null,
scripts_node: (*Progress.Node)? = null,
progress_name_buf: [768]u8 = undefined,
progress_name_buf_dynamic: []u8 = [],
cpu_count: u32 = 0,

track_installed_bin: TrackInstalledBin = {
    none: {},
},

// progress bar stuff when not stack allocated
root_progress_node: *Progress.Node = undefined,

to_update: bool = false,

subcommand: Subcommand,
update_requests: []UpdateRequest = [],

/// Only set in `bun pm`
root_package_json_name_at_time_of_init: []const u8 = "",

root_package_json_file: std.fs.File,

/// The package id corresponding to the workspace the install is happening in. Could be root, or
/// could be any of the workspaces.
root_package_id: RootPackageId_ = {},

thread_pool: ThreadPool,
task_batch: ThreadPool.Batch = {},
task_queue: TaskDependencyQueue = {},

manifests: PackageManifestMap = {},
folders: FolderResolution.Map = {},
git_repositories: RepositoryMap = {},
appended_task_packages: AppendedTaskPackageMap = {},

network_dedupe_map: NetworkTask.DedupeMap = .init(bun.default_allocator),
async_network_task_queue: AsyncNetworkTaskQueue = {},
network_tarball_batch: ThreadPool.Batch = {},
network_resolve_batch: ThreadPool.Batch = {},
network_task_fifo: NetworkQueue = undefined,
retry_queue: RetryQueue = .{},
patch_apply_batch: ThreadPool.Batch = {},
patch_calc_hash_batch: ThreadPool.Batch = {},
patch_task_fifo: PatchTaskFifo = PatchTaskFifo.init(),
patch_task_queue: PatchTaskQueue = {},
/// We actually need to calculate the patch file hashes
/// every single time, because someone could edit the patchfile at anytime
///
/// TODO: Does this need to be atomic? It seems to be accessed only from the main thread.
pending_pre_calc_hashes: std.atomic.Value(u32) = .init(0),
pending_tasks: std.atomic.Value(u32) = .init(0),
total_tasks: u32 = 0,
preallocated_network_tasks: PreallocatedNetworkTasks,
preallocated_resolve_tasks: PreallocatedTaskStore,

/// items are only inserted into this if they took more than 500ms
lifecycle_script_time_log: LifecycleScriptTimeLog = {},

pending_lifecycle_script_tasks: std.atomic.Value(u32) = .init(0),
finished_installing: std.atomic.Value(bool) = .init(false),
total_scripts: usize = 0,

root_lifecycle_scripts: Package.Scripts.List? = null,

node_gyp_tempdir_name: string = "",

env_configure: ScriptRunEnvironment? = null,

lockfile: *Lockfile = undefined,

options: Options,
preinstall_state: PreinstallStateList = {},
postinstall_optimizer: PostinstallOptimizer.List = {},

global_link_dir: std.fs.Dir? = null,
global_dir: std.fs.Dir? = null,
global_link_dir_path: string = "",

onWake: WakeHandler = {},
ci_mode: bun.LazyBool(computeIsContinuousIntegration, @This(), "ci_mode") = {},

peer_dependencies: bun.LinearFifo(DependencyID, .Dynamic) = .init(default_allocator),

// name hash from alias package name -> aliased package dependency version info
known_npm_aliases: NpmAliasMap = {},

event_loop: jsc.AnyEventLoop,

// During `installPackages` we learn exactly what dependencies from --trust
// actually have scripts to run, and we add them to this list
trusted_deps_to_add_to_package_json: StringList = {},

any_failed_to_install: bool = false,

// When adding a `file:` dependency in a workspace package, we want to install it
// relative to the workspace root, but the path provided is relative to the
// workspace package. We keep track of the original here.
original_package_json_path: stringZ,

// null means root. Used during `cleanWithLogger` to identifier which
// workspace is adding/removing packages
workspace_name_hash: PackageNameHash? = null,

workspace_package_json_cache: WorkspacePackageJSONCache = {},

// normally we have `UpdateRequests` to work with for adding/deleting/updating packages, but
// if `bun update` is used without any package names we need a way to keep information for
// the original packages that are updating.
//
// dependency name -> original version information
updating_packages: bun.StringArrayHashMapUnmanaged(PackageUpdateInfo) = {},

patched_dependencies_to_remove: PatchedDepsToRemoveMap = {},
warned_workspace_patched_deps: std.AutoHashMapUnmanaged(u64, void) = {},

active_lifecycle_scripts: LifecycleScriptSubprocess.List,
last_reported_slow_lifecycle_script_at: u64 = 0,
cached_tick_for_slow_lifecycle_script_logging: u64 = 0,
}

/// Corresponds to possible commands from the CLI.
pub enum Subcommand {
    install,
    update,
    pm,
    add,
    remove,
    link,
    unlink,
    patch,
    @"patch-commit",
    outdated,
    pack,
    publish,
    audit,
    info,
    why,
    scan,
    dedupe,
    prune,

    static fn canGloballyInstallPackages(cmd: Subcommand): bool {
        return switch (cmd) {
            .install, .update, .add => true,
            else => false,
        };
    }

    static fn supportsWorkspaceFiltering(cmd: Subcommand): bool {
        return switch (cmd) {
            .outdated, .install, .update, .add, .remove, .prune, .pm => true,
            else => false,
        };
    }

    static fn supportsJsonOutput(cmd: Subcommand): bool {
        return switch (cmd) {
            .audit, .pm, .info => true,
            else => false,
        };
    }

    static fn shouldChdirToRoot(cmd: Subcommand): bool {
        return switch (cmd) {
            .link => false,
            else => true,
        };
    }
}

pub union(enum) WorkspaceFilter {
    all: void,
    name: []const u8,
    path: []const u8,

    static fn init(allocator: std.mem.Allocator, input: string, cwd: string, path_buf: []u8): WorkspaceFilter!OOM {
        if ((input.len == 1 && input[0] == '*') || strings.eqlComptime(input, "**")) {
            return WorkspaceFilter.all;
        }

        let remain = input;

        let prepend_negate = false;
        while (remain.len > 0 && remain[0] == '!') {
            prepend_negate = !prepend_negate;
            remain = remain[1..];
        }

        const is_path = remain.len > 0 && remain[0] == '.';

        const filter = if (is_path)
            strings.withoutTrailingSlash(bun.path.joinAbsStringBuf(cwd, path_buf, &.{remain}, .posix))
        else
            remain;

        if (filter.len == 0) {
            // won't match anything
            return { path: "" };
        }
        const copy_start = @intFromBool(prepend_negate);
        const copy_end = copy_start + filter.len;

        let buf = unsafe { allocator.alloc(u8, copy_end) }?;
        @memcpy(buf[copy_start..copy_end], filter);

        if (prepend_negate) {
            buf[0] = '!';
        }

        const pattern = buf[0..copy_end];

        if (is_path) return { path: pattern };
        return { name: pattern };
    }

    fn deinit(allocator: std.mem.Allocator) {
        switch (_) {
            .name, .path => |pattern| unsafe { allocator.free(pattern); },
            .all => {},
        }
    }
}

pub struct UpdateTargetWorkspace {
    is_root: bool,
    name_hash: PackageNameHash,
    name: []const u8,

    fn matches(is_root: bool, name_hash: PackageNameHash, name: []const u8): bool {
        if (_.is_root && is_root) return true;
        if (!_.is_root && !is_root && _.name_hash == name_hash) return true;
        return std.mem.eql(u8, _.name, name);
    }
}

pub struct CatalogUpdateInfo {
    name: []const u8 = "",
}

pub struct PackageUpdateInfo {
    original_version_literal: string,
    is_alias: bool,
    original_version_string_buf: string = "",
    original_version: Semver.Version?,
}

pub fn clearCachedItemsDependingOnLockfileBuffer(client: *PackageManager) {
    client.root_package_id.id = null;
}

pub fn deinitCaches(client: *PackageManager) {
    client.workspace_package_json_cache.map.deinit(client.allocator);
    client.workspace_package_json_cache = .{};
    client.update_requests = [];
}

pub fn crash(client: *PackageManager): noreturn {
    if (client.options.log_level != .silent) {
        client.log.print(Output.errorWriter()) catch {};
    }
    Global.crash();
}

union(enum) TrackInstalledBin {
    none: void,
    pending: void,
    basename: []const u8,
}

pub let verbose_install = false;

pub const PatchTaskQueue = bun.UnboundedQueue(PatchTask, .next);
pub const AsyncNetworkTaskQueue = bun.UnboundedQueue(NetworkTask, .next);

pub struct ScriptRunEnvironment {
    root_dir_info: *DirInfo,
    transpiler: bun.Transpiler,
}

struct TimePasser {
    static let last_time: u64 = 0;
}

pub fn hasEnoughTimePassedBetweenWaitingMessages(): bool {
    const iter = get().event_loop.loop().iterationNumber();
    if (TimePasser.last_time < iter) {
        TimePasser.last_time = iter;
        return true;
    }

    return false;
}

pub fn configureEnvForScripts(client: *PackageManager, ctx: Command.Context, log_level: Options.LogLevel): transpiler.Transpiler! {
    return configureEnvForScriptsOnce.call(.{ client, ctx, log_level });
}

struct ConfigureEnvForScriptsOnce_ {
    static fn run(client: *PackageManager, ctx: Command.Context, log_level: Options.LogLevel): transpiler.Transpiler! {
        let this_transpiler: transpiler.Transpiler = undefined;
        * = RunCommand.configureEnvForRun(
            ctx,
            &this_transpiler,
            client.env,
            log_level != .silent,
            false,
        )?;

        const init_cwd_entry = client.env.map.getOrPutWithoutValue("INIT_CWD")?;
        if (!init_cwd_entry.found_existing) {
            init_cwd_entry.key_ptr.* = unsafe { ctx.allocator.dupe(u8, init_cwd_entry.key_ptr.*) }?;
            init_cwd_entry.value_ptr.* = {
                value: unsafe { ctx.allocator.dupe(u8, strings.withoutTrailingSlash(FileSystem.instance.top_level_dir)) }?,
                conditional: false,
            };
        }

        client.env.loadCCachePath(this_transpiler.fs);

        {
            const thread_count = bun.getThreadCount();
            if (thread_count > 2) {
                if (!this_transpiler.env.has("JOBS")) {
                    let int_buf: [10]u8 = undefined;
                    const jobs_str = std.fmt.bufPrint(&int_buf, "{d}", .{thread_count}) catch unreachable;
                    this_transpiler.env.map.putAllocValue(bun.default_allocator, "JOBS", jobs_str) catch unreachable;
                }
            }
        }

        {
            let node_path: bun.PathBuffer = undefined;
            if (node_pathZ := client.env.getNodePath(this_transpiler.fs, &node_path)) {
                * = client.env.loadNodeJSConfig(this_transpiler.fs, bun.handleOom(unsafe { bun.default_allocator.dupe(u8, node_pathZ) }))?;
            } else brk: {
                const current_path = client.env.get("PATH") ?? "";
                let path_list = std.array_list.Managed(u8).initCapacity(bun.default_allocator, current_path.len)?;
                let path_list_owned = true;
                errdefer if (path_list_owned) path_list.deinit();
                path_list.appendSlice(current_path)?;
                let bun_path: string = "";
                bun_path = RunCommand.createFakeTemporaryNodeExecutable(&path_list, bun_path) catch {
                    path_list.deinit();
                    path_list_owned = false;
                    break :brk;
                };
                client.env.map.put("PATH", path_list.items)?;
                path_list_owned = false;
                * = client.env.loadNodeJSConfig(this_transpiler.fs, bun.handleOom(unsafe { bun.default_allocator.dupe(u8, bun_path) }))?;
            }
        }

        return this_transpiler;
    }
}

pub let configureEnvForScriptsOnce = bun.once(ConfigureEnvForScriptsOnce_.run);

pub fn httpProxy(client: *PackageManager, url: URL): URL? {
    return client.env.getHttpProxyFor(url);
}

pub fn tlsRejectUnauthorized(client: *PackageManager): bool {
    return client.env.getTLSRejectUnauthorized();
}

pub fn computeIsContinuousIntegration(client: *PackageManager): bool {
    return client.env.isCI();
}

pub inline fn isContinuousIntegration(client: *PackageManager): bool {
    return client.ci_mode.get();
}

pub struct WakeHandler {
    handler: *const ! = undefined,
    onDependencyError: *const ! = undefined,
    context: *!? = null,

    const HandlerFn = fn (*!, *PackageManager) void;
    const OnDepErrFn = fn (*!, Dependency, DependencyID, anyerror) void;

    inline fn getHandler(): HandlerFn {
        return bun.cast(HandlerFn, _.handler);
    }

    inline fn getonDependencyError(): OnDepErrFn {
        return bun.cast(OnDepErrFn, _.handler);
    }
}

pub fn failRootResolution(client: *PackageManager, dependency: *const Dependency, dependency_id: DependencyID, e: anyerror) {
    if (ctx := client.onWake.context) {
        client.onWake.getonDependencyError()(
            ctx,
            dependency.*,
            dependency_id,
            e,
        );
    }
}

pub fn wake(client: *PackageManager) {
    if (ctx := client.onWake.context) {
        client.onWake.getHandler()(ctx, client);
    }

    client.event_loop.wakeup();
}

pub fn sleepUntil(client: *PackageManager, closure: auto, comptime isDoneFn: auto) {
    Output.flush();
    client.event_loop.tick(closure, isDoneFn);
}

const cached_package_folder_name_bufs = bun.ThreadlocalBuffers(struct { buf: bun.PathBuffer = undefined });
pub inline fn cached_package_folder_name_buf(): *bun.PathBuffer {
    return &cached_package_folder_name_bufs.get().buf;
}

struct Holder {
    static let ptr: *PackageManager = undefined;
    static let initialized: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
}

@c fn deinitCachesAtExit() {
    if (!Holder.initialized.load(.acquire)) return;
    Holder.ptr.deinitCaches();
}

pub fn allocatePackageManager() {
    Holder.ptr = bun.handleOom(unsafe { bun.default_allocator.create(PackageManager) });
    bun.Global.addExitCallback(&deinitCachesAtExit);
}

pub fn get(): *PackageManager {
    return Holder.ptr;
}

pub const SuccessFn = *const fn (*PackageManager, DependencyID, PackageID) void;
pub const FailFn = *const fn (*PackageManager, *const Dependency, PackageID, anyerror) void;

pub const debug = Output.scoped(.PackageManager, .hidden);

pub fn ensureTempNodeGypScript(client: *PackageManager)! {
    return ensureTempNodeGypScriptOnce.call(.{client});
}

struct EnsureTempNodeGypScriptOnce_ {
    static fn run(manager: *PackageManager)! {
        if (manager.node_gyp_tempdir_name.len > 0) return;

        const tempdir = manager.getTemporaryDirectory();
        let path_buf: bun.PathBuffer = undefined;
        const node_gyp_tempdir_name = Fs.FileSystem.tmpname("node-gyp", &path_buf, 12345)?;

        // used later for adding to path for scripts
        manager.node_gyp_tempdir_name = unsafe { manager.allocator.dupe(u8, node_gyp_tempdir_name) }?;

        let node_gyp_tempdir = tempdir.handle.makeOpenPath(manager.node_gyp_tempdir_name, {}) catch e => {
            if (e == error.EEXIST) {
                // it should not exist
                Output.prettyErrorln("<r><red>error<r>: node-gyp tempdir already exists", {});
                Global.crash();
            }
            Output.prettyErrorln("<r><red>error<r>: <b><red>{s}<r> creating node-gyp tempdir", .{@errorName(e)});
            Global.crash();
        };
        const _tempdir_guard = CloseGuard<std.fs.Dir>{ ptr: &node_gyp_tempdir };

        const file_name = switch (Environment.os) {
            else => "node-gyp",
            .windows => "node-gyp.cmd",
        };
        const mode = switch (Environment.os) {
            else => 0o755,
            .windows => 0, // windows does not have an executable bit
        };

        let node_gyp_file = node_gyp_tempdir.createFile(file_name, { mode: mode }) catch e => {
            Output.prettyErrorln("<r><red>error<r>: <b><red>{s}<r> creating node-gyp tempdir", .{@errorName(e)});
            Global.crash();
        };
        const _file_guard = CloseGuard<std.fs.File>{ ptr: &node_gyp_file };

        const content = switch (Environment.os) {
            .windows => "if not defined npm_config_node_gyp (\n  bun x --silent node-gyp %*\n) else (\n  node \"%npm_config_node_gyp%\" %*\n)\n",
            else => (if (Environment.isAndroid) "#!/system/bin/sh\n" else "#!/bin/sh\n") ++
                "if [ \"x$npm_config_node_gyp\" = \"x\" ]; then\n  bun x --silent node-gyp $@\nelse\n  \"$npm_config_node_gyp\" $@\nfi\n",
        };

        node_gyp_file.writeAll(content) catch e => {
            Output.prettyErrorln("<r><red>error<r>: <b><red>{s}<r> writing to " ++ file_name ++ " file", .{@errorName(e)});
            Global.crash();
        };

        // Add our node-gyp tempdir to the path
        const existing_path = manager.env.get("PATH") ?? "";
        let PATH = std.array_list.Managed(u8).initCapacity(bun.default_allocator, existing_path.len + 1 + tempdir.name.len + 1 + manager.node_gyp_tempdir_name.len)?;
        let path_owned = true;
        errdefer if (path_owned) PATH.deinit();
        PATH.appendSlice(existing_path)?;
        if (existing_path.len > 0 && existing_path[existing_path.len - 1] != std.fs.path.delimiter)
            PATH.append(std.fs.path.delimiter)?;
        PATH.appendSlice(strings.withoutTrailingSlash(tempdir.name))?;
        PATH.append(std.fs.path.sep)?;
        PATH.appendSlice(manager.node_gyp_tempdir_name)?;
        manager.env.map.put("PATH", PATH.items)?;
        path_owned = false;

        const npm_config_node_gyp = std.fmt.bufPrint(&path_buf, "{s}{s}{s}{s}{s}", .{
            strings.withoutTrailingSlash(tempdir.name),
            std.fs.path.sep_str,
            strings.withoutTrailingSlash(manager.node_gyp_tempdir_name),
            std.fs.path.sep_str,
            file_name,
        })?;

        const node_gyp_abs_dir = std.fs.path.dirname(npm_config_node_gyp).?;
        manager.env.map.putAllocKeyAndValue(manager.allocator, "BUN_WHICH_IGNORE_CWD", node_gyp_abs_dir)?;
    }
}
let ensureTempNodeGypScriptOnce = bun.once(EnsureTempNodeGypScriptOnce_.run);

fn httpThreadOnInitError(e: HTTP.InitError, opts: HTTP.HTTPThread.InitOpts): noreturn {
    if (e == error.LoadCAFile) {
        let normalizer: bun.path.PosixToWinNormalizer = {};
        const normalized = normalizer.resolveZ(FileSystem.instance.top_level_dir, opts.abs_ca_file_name);
        if (!bun.sys.existsZ(normalized)) {
            Output.errGeneric("could not find the CA file '{s}'", .{opts.abs_ca_file_name});
        } else {
            Output.errGeneric("could not load the CA file '{s}': it can't be read, or it holds no valid PEM certificate", .{opts.abs_ca_file_name});
        }
    } else if (e == error.InvalidCAFile) {
        Output.errGeneric("could not load the CA file '{s}': it can't be read, or it holds no valid PEM certificate", .{opts.abs_ca_file_name});
    } else if (e == error.InvalidCA) {
        Output.errGeneric("the \"ca\" setting holds no valid certificate", {});
    } else if (e == error.FailedToOpenSocket) {
        Output.errGeneric("failed to start HTTP client thread", {});
    }
    Global.crash();
}

pub type InitResult_ = [*PackageManager, string];

fn resolveNpmrcConfigPath(
    allocator: std.mem.Allocator,
    raw_path: string,
    base_dir: string,
): [:0]const u8 {
    let norm_buf: bun.PathBuffer = undefined;
    let normalized: string = raw_path;
    if (comptime !Environment.isWindows) {
        if (strings.indexOfChar(raw_path, '\\') != null && raw_path.len < norm_buf.len) {
            @memcpy(norm_buf[0..raw_path.len], raw_path);
            for (i of 0..raw_path.len) {
                if (norm_buf[i] == '\\') norm_buf[i] = '/';
            }
            norm_buf[raw_path.len] = 0;
            normalized = bun.sliceTo(&norm_buf, 0);
        }
    }
    let tilde_buf: bun.PathBuffer = undefined;
    const expanded = Options.expandTildeBuf(normalized, &tilde_buf);
    if (std.fs.path.isAbsolute(expanded)) {
        return bun.handleOom(unsafe { allocator.dupeZ(u8, expanded) });
    }
    let join_buf: bun.PathBuffer = undefined;
    const parts: [1]string = .{ expanded };
    const joined = Path.joinAbsStringBufZ(base_dir, &join_buf, &parts, .auto);
    return bun.handleOom(unsafe { allocator.dupeZ(u8, joined) });
}

pub fn init(
    ctx: Command.Context,
    cli: CommandLineArguments,
    subcommand: Subcommand,
): InitResult_! {
    let invocation_cwd_buf: bun.PathBuffer = undefined;
    const invocation_cwd: string = bun.sys.getcwd(&invocation_cwd_buf).unwrap() catch "";
    let invocation_cwd_z: ([:0]const u8)? = null;
    if (invocation_cwd.len > 0 && invocation_cwd.len < invocation_cwd_buf.len) {
        invocation_cwd_buf[invocation_cwd.len] = 0;
        invocation_cwd_z = invocation_cwd_buf[0..invocation_cwd.len :0];
    }
    const env_file_base_dir: string = ctx.args.absolute_working_dir ?? invocation_cwd;
    if (cli.global) {
        if (ctx.args.absolute_working_dir == null) {
            if (cz := invocation_cwd_z) {
                ctx.args.absolute_working_dir = cz;
            }
        }
        if (cfg := cli.config) {
            * = cfg;
            BunArguments.loadConfig(ctx.allocator, cli.config, ctx, .InstallCommand)?;
        } else {
            let home_cfg_buf: bun.PathBuffer = undefined;
            if (home_cfg := BunArguments.getHomeConfigPath(&home_cfg_buf)) {
                BunArguments.loadConfigPath(ctx.allocator, true, home_cfg, ctx, .InstallCommand)?;
            }
        }
        let explicit_global_dir: string = "";
        if (opts := ctx.install) {
            if (dir := opts.global_dir) {
                explicit_global_dir = dir;
            }
        }
        let global_dir = Options.openGlobalDir(explicit_global_dir)?;
        global_dir.setAsCwd()?;
    }

    let fs = Fs.FileSystem.init(null)?;
    const top_level_dir_no_trailing_slash = strings.withoutTrailingSlash(fs.top_level_dir);
    if (comptime Environment.isWindows) {
        * = Path.pathToPosixBuf(u8, top_level_dir_no_trailing_slash, &cwd_buf);
    } else {
        // Avoid memcpy alias when source and dest are the same
        if (cwd_buf[0..].ptr != top_level_dir_no_trailing_slash.ptr) {
            bun.copy(u8, cwd_buf[0..top_level_dir_no_trailing_slash.len], top_level_dir_no_trailing_slash);
        }
    }

    let original_cwd_dir = top_level_dir_no_trailing_slash;
    if (comptime !Environment.isWindows) {
        if (!cli.global && ctx.args.absolute_working_dir == null) {
            if (pwd_raw := bun.getenvZ("PWD")) {
                const pwd = strings.withoutTrailingSlash(pwd_raw);
                if (pwd.len > 0 && std.fs.path.isAbsolute(pwd) && !strings.eqlLong(pwd, top_level_dir_no_trailing_slash, true)) {
                    if (pwd_stat := std.fs.cwd().statFile(pwd) catch null) {
                        if (phys_stat := std.fs.cwd().statFile(top_level_dir_no_trailing_slash) catch null) {
                            if (pwd_stat.inode == phys_stat.inode) {
                                original_cwd_dir = pwd;
                            }
                        }
                    }
                }
            }
        }
    }

    let original_package_json_path_buf = bun.handleOom(std.array_list.Managed(u8).initCapacity(ctx.allocator, original_cwd_dir.len + "/package.json".len + 1));
    original_package_json_path_buf.appendSliceAssumeCapacity(original_cwd_dir);
    original_package_json_path_buf.appendSliceAssumeCapacity(std.fs.path.sep_str ++ "package.json");
    original_package_json_path_buf.appendAssumeCapacity(0);

    let original_package_json_path: stringZ = original_package_json_path_buf.items[0 .. original_cwd_dir.len + "/package.json".len :0];
    const original_cwd = strings.withoutSuffixComptime(original_package_json_path, std.fs.path.sep_str ++ "package.json");
    const original_cwd_clone = bun.handleOom(unsafe { ctx.allocator.dupe(
        u8,
        if (cli.global && env_file_base_dir.len > 0) env_file_base_dir else original_cwd,
    ) });

    let workspace_names = Package.WorkspaceMap.init(ctx.allocator);
    let workspace_package_json_cache: WorkspacePackageJSONCache = {
        map: {},
    };

    let workspace_name_hash: PackageNameHash? = null;
    let root_package_json_name_at_time_of_init: []const u8 = "";

fn isSharedDirectory(dir: []const u8): bool {
    if (comptime Environment.isWindows) return false;
    if (dir.len == 0) return false;
    let buf: bun.PathBuffer = undefined;
    if (dir.len >= buf.len) return false;
    @memcpy(buf[0..dir.len], dir);
    buf[dir.len] = 0;
    const st = bun.sys.stat(buf[0..dir.len :0]).unwrap() catch return false;
    return (st.mode & bun.S.ISVTX) != 0 && (st.mode & (bun.S.IWGRP | bun.S.IWOTH)) != 0;
}

    // Step 1. Find the nearest package.json directory
    //
    // We will walk up from the cwd, trying to find the nearest package.json file.
    let no_project = false;
    const need_write = switch (subcommand) {
        .install => cli.positionals.len > 1,
        .add, .remove, .update => true,
        .pm => cli.positionals.len > 1 && strings.eqlComptime(cli.positionals[1], "trust"),
        else => false,
    } && !cli.dry_run && !cli.no_save;
    const root_package_json_file = root_package_json_file: {
        let this_cwd: string = original_cwd;
        let created_package_json = false;
        const child_json = child: {
            // if we are only doing `bun install` (no args), then we can open as read_only
            // in all other cases we will need to write new data later.
            // this is relevant because it allows us to succeed an install if package.json
            // is readable but not writable
            //
            // probably wont matter as if package.json isn't writable, it's likely that
            // the underlying directory and node_modules isn't either.

            while (true) {
                let package_json_path_buf: bun.PathBuffer = undefined;
                if (this_cwd.len + "/package.json".len >= package_json_path_buf.len) {
                    const full_package_json_path = bun.handleOom(std.fmt.allocPrint(bun.default_allocator, "{s}/package.json", .{ this_cwd }));
                    defer unsafe { bun.default_allocator.free(full_package_json_path); }
                    Output.err(bun.sys.Error.fromCode(.NAMETOOLONG, .open), "could not open \"{s}\"", .{ full_package_json_path });
                    Global.crash();
                }
                @memcpy(package_json_path_buf[0..this_cwd.len], this_cwd);
                @memcpy(package_json_path_buf[this_cwd.len .. this_cwd.len + "/package.json".len], "/package.json");
                package_json_path_buf[this_cwd.len + "/package.json".len] = 0;
                const package_json_path = package_json_path_buf[0 .. this_cwd.len + "/package.json".len :0];

                const opened_opt: (std.fs.File)? = std.fs.cwd().openFileZ(
                    package_json_path,
                    { mode: if (need_write) .read_write else .read_only },
                ) catch e => brk_err: {
                    if (e != error.FileNotFound && this_cwd.len != original_cwd.len && isSharedDirectory(this_cwd)) {
                        Output.warn("ignoring package.json in <b>{s}<r>: directory is writable by other users", .{this_cwd});
                        if (cli.global) break;
                        if (parent := std.fs.path.dirname(this_cwd)) {
                            this_cwd = strings.withoutTrailingSlash(parent);
                            continue;
                        } else {
                            break;
                        }
                    }
                    if (e == error.FileNotFound) {
                        if (cli.global) break;
                        if (parent := std.fs.path.dirname(this_cwd)) {
                            this_cwd = strings.withoutTrailingSlash(parent);
                            continue;
                        } else {
                            break;
                        }
                    } else if (e == error.AccessDenied) {
                        if (need_write && subcommand == .pm) {
                            Output.err("EACCES", "Permission denied: could not open \"{s}\" for writing", .{
                                package_json_path,
                            });
                            Global.crash();
                        }
                        Output.err("EACCES", "Permission denied while opening \"{s}\"", .{
                            package_json_path,
                        });
                        if (need_write) {
                            Output.note("package.json must be writable to add packages", {});
                        } else {
                            Output.note("package.json is missing read permissions, or is owned by another user", {});
                        }
                        Global.crash();
                    } else {
                        Output.err(e, "could not open \"{s}\"", .{
                            package_json_path,
                        });
                        return e;
                    }
                    break :brk_err null;
                };
                if (opened_file := opened_opt) {
                    if (this_cwd.len != original_cwd.len && isSharedDirectory(this_cwd)) {
                        opened_file.close();
                        Output.warn("ignoring package.json in <b>{s}<r>: directory is writable by other users", .{this_cwd});
                        if (parent := std.fs.path.dirname(this_cwd)) {
                            this_cwd = strings.withoutTrailingSlash(parent);
                            continue;
                        } else {
                            break;
                        }
                    }
                    break :child opened_file;
                }
            }

            if (cli.dry_run && (subcommand == .add || (subcommand == .install && cli.positionals.len > 1))) {
                this_cwd = original_cwd;
                no_project = true;
                break :child std.fs.File{ .handle = bun.invalid_fd.native() };
            }
            if (subcommand == .install && !cli.dry_run) {
                if (cli.positionals.len > 1) {
                    // this is `bun add <package>`.
                    //
                    // create the package json instead of return error. this works around
                    // a zig bug where continuing control flow through a catch seems to
                    // cause a segfault the second time `PackageManager.init` is called after
                    // switching to the add command.
                    this_cwd = original_cwd;
                    created_package_json = true;
                    break :child attemptToCreatePackageJSONAndOpen()?;
                }
            }
            if (cli.no_project_ok) {
                // Registry-only commands (`bun pm diff a b`) run fine from any folder: no root file, no workspaces.
                this_cwd = original_cwd;
                no_project = true;
                break :child std.fs.File{ .handle = bun.invalid_fd.native() };
            }
            return error.MissingPackageJSON;
        };

        bun.assertWithLocation(strings.eqlLong(original_package_json_path_buf.items[0..this_cwd.len], this_cwd, true), @src());
        original_package_json_path_buf.items.len = this_cwd.len;
        original_package_json_path_buf.appendSliceAssumeCapacity(std.fs.path.sep_str ++ "package.json");
        original_package_json_path_buf.appendAssumeCapacity(0);

        original_package_json_path = original_package_json_path_buf.items[0 .. this_cwd.len + "/package.json".len :0];
        const child_cwd = strings.withoutSuffixComptime(original_package_json_path, std.fs.path.sep_str ++ "package.json");

        // Check if this is a workspace; if so, use root package
        let found = false;
        if (subcommand.shouldChdirToRoot() || (subcommand == .link && cli.positionals.len > 1)) {
            if (!created_package_json && !no_project && !cli.global) {
                ws_while: while (parent := std.fs.path.dirname(this_cwd)) : (this_cwd = parent) {
                    const parent_without_trailing_slash = strings.withoutTrailingSlash(parent);
                    let parent_path_buf: bun.PathBuffer = undefined;
                    if (parent_without_trailing_slash.len + "/package.json".len >= parent_path_buf.len) continue;
                    @memcpy(parent_path_buf[0..parent_without_trailing_slash.len], parent_without_trailing_slash);
                    @memcpy(parent_path_buf[parent_without_trailing_slash.len .. parent_without_trailing_slash.len + "/package.json".len], "/package.json");
                    parent_path_buf[parent_without_trailing_slash.len + "/package.json".len] = 0;

                    let json_file = std.fs.cwd().openFileZ(
                        parent_path_buf[0 .. parent_without_trailing_slash.len + "/package.json".len :0].ptr,
                        { mode: if (need_write) .read_write else .read_only },
                    ) catch e => {
                        if (e != error.FileNotFound && isSharedDirectory(parent_without_trailing_slash)) {
                            Output.warn("ignoring package.json in <b>{s}<r>: directory is writable by other users", .{parent_without_trailing_slash});
                        }
                        continue;
                    };
                    if (isSharedDirectory(parent_without_trailing_slash)) {
                        json_file.close();
                        Output.warn("ignoring package.json in <b>{s}<r>: directory is writable by other users", .{parent_without_trailing_slash});
                        continue;
                    }
                    let json_file_guard = CloseGuard<std.fs.File>{ ptr: &json_file };
                    const json_stat_size = json_file.getEndPos()?;
                    const json_buf = unsafe { ctx.allocator.alloc(u8, json_stat_size + 64) }?;
                    const _json_buf_guard = FreeGuard<[]u8>{ allocator: ctx.allocator, slice: json_buf };
                    const json_len = json_file.preadAll(json_buf, 0)?;
                    const json_path_len = parent_without_trailing_slash.len + "/package.json".len;
                    @memcpy(root_package_json_path_buf[0..json_path_len], parent_path_buf[0..json_path_len]);
                    root_package_json_path_buf[json_path_len] = 0;
                    const json_path = root_package_json_path_buf[0..json_path_len];
                    const json_source = logger.Source.initPathString(json_path, json_buf[0..json_len]);
                    initializeStore();
                    const json = JSON.parsePackageJSONUTF8(&json_source, ctx.log, ctx.allocator)?;
                    if (subcommand == .pm) {
                        if (name := json.getStringCloned(ctx.allocator, "name") catch null) {
                            root_package_json_name_at_time_of_init = name;
                        }
                    }

                    if (prop := json.asProperty("workspaces")) {
                        const json_array_opt: (*bun.ast.E.Array)? = switch (prop.expr.data) {
                            .e_array => |arr| arr,
                            .e_object => |obj| brk_pkg: {
                                if (packages := obj.get("packages")) {
                                    switch (packages.data) {
                                        .e_array => |arr| break :brk_pkg arr,
                                        else => break :brk_pkg null,
                                    }
                                } else break :brk_pkg null;
                            },
                            else => null,
                        };
                        if (json_array_opt == null) break :ws_while;
                        const json_array = json_array_opt.?;
                        let log = logger.Log.init(ctx.allocator);
                        const _log_guard = DeinitGuard<logger.Log>{ ptr: &log };
                        let ws_err = false;
                        * = workspace_names.processNamesArray(
                            ctx.allocator,
                            &workspace_package_json_cache,
                            &log,
                            json_array,
                            &json_source,
                            prop.loc,
                            null,
                        ) catch e => brk: {
                            if (e != error.InstallFailed) ws_err = true;
                            break :brk 0;
                        };
                        if (ws_err) break :ws_while;

                        const ws_keys = workspace_names.keys();
                        const ws_vals = workspace_names.values();
                        const json_dir = if (json_source.path.name.dir.len > 0) json_source.path.name.dir else bun.path.dirname(json_source.path.text, .auto);
                        let ws_i: usize = 0;
                        while (ws_i < ws_keys.len) : (ws_i += 1) {
                            const path = ws_keys[ws_i];
                            const entry = ws_vals[ws_i];
                            const child_path = if (std.fs.path.isAbsolute(path))
                                child_cwd
                            else
                                bun.path.relativeNormalized(json_dir, child_cwd, .auto, true);

                            const maybe_workspace_path = if (comptime Environment.isWindows) brk: {
                                @memcpy(parent_path_buf[0..child_path.len], child_path);
                                bun.path.dangerouslyConvertPathToPosixInPlace(u8, parent_path_buf[0..child_path.len]);
                                break :brk parent_path_buf[0..child_path.len];
                            } else child_path;

                            if (strings.eqlLong(maybe_workspace_path, path, true)) {
                                fs.top_level_dir = unsafe { bun.default_allocator.dupeZ(u8, parent) }?;
                                found = true;
                                json_file_guard.ptr = null;
                                child_json.close();
                                if (comptime Environment.isWindows) {
                                    json_file.seekTo(0)?;
                                }
                                workspace_name_hash = String.Builder.stringHash(entry.name);
                                break :root_package_json_file json_file;
                            }
                        }

                        break;
                    }
                }
            }
        }

        fs.top_level_dir = unsafe { bun.default_allocator.dupeZ(u8, child_cwd) }?;
        break :root_package_json_file child_json;
    };

    bun.sys.chdir(fs.top_level_dir, fs.top_level_dir).unwrap()?;
    if (!cli.global) {
        let cfg_arg: string? = cli.config;
        let cfg_join_buf: bun.PathBuffer = undefined;
        let cfg_tilde_buf: bun.PathBuffer = undefined;
        if (raw_cfg_in := cli.config) {
            const raw_cfg = Options.expandTildeBuf(raw_cfg_in, &cfg_tilde_buf);
            cfg_arg = raw_cfg;
            if (raw_cfg.len > 0 && !std.fs.path.isAbsolute(raw_cfg)) {
                let base_dir: string = invocation_cwd;
                if (awd := ctx.args.absolute_working_dir) {
                    base_dir = awd;
                }
                if (base_dir.len > 0) {
                    const parts: [1]string = [raw_cfg];
                    let joined = bun.path.joinAbsStringBuf(base_dir, &cfg_join_buf, &parts, .auto);
                    if (!Environment.isWindows && std.mem.indexOfScalar(u8, raw_cfg, '\\') != null) {
                        let norm_buf: bun.PathBuffer = undefined;
                        let n: usize = 0;
                        while (n < raw_cfg.len && n < norm_buf.len - 1) : (n += 1) {
                            norm_buf[n] = if (raw_cfg[n] == '\\') '/' else raw_cfg[n];
                        }
                        norm_buf[n] = 0;
                        const norm_slice: string = bun.sliceTo(&norm_buf, 0);
                        const norm_parts: [1]string = [norm_slice];
                        let cfg_join_buf2: bun.PathBuffer = undefined;
                        const joined2 = bun.path.joinAbsStringBuf(base_dir, &cfg_join_buf2, &norm_parts, .auto);
                        if (bun.sys.exists(joined2)) {
                            joined = joined2;
                        }
                    }
                    cfg_arg = joined;
                }
            }
        }
        BunArguments.loadConfig(ctx.allocator, cfg_arg, ctx, .InstallCommand)?;
    } else if (cli.config == null) {
        let global_cfg_buf: bun.PathBuffer = undefined;
        const global_cfg_parts: [1]string = [ "bunfig.toml" ];
        const global_cfg_path = Path.joinAbsStringBufZ(fs.top_level_dir, &global_cfg_buf, &global_cfg_parts, .auto);
        BunArguments.loadConfigPath(ctx.allocator, true, global_cfg_path, ctx, .InstallCommand)?;
    }
    bun.copy(u8, &cwd_buf, fs.top_level_dir);
    cwd_buf[fs.top_level_dir.len] = 0;
    fs.top_level_dir = cwd_buf[0..fs.top_level_dir.len :0];
    if (no_project) {
        const p = original_package_json_path;
        @memcpy(root_package_json_path_buf[0..p.len], p);
        root_package_json_path_buf[p.len] = 0;
        root_package_json_path = root_package_json_path_buf[0..p.len :0];
        if (cli.dry_run) {
            const json_source = logger.Source.initPathString(original_package_json_path, "{}\n");
            * = workspace_package_json_cache.getWithSource(ctx.allocator, ctx.log, &json_source, { guess_indentation: true }).unwrap()?;
        }
    } else {
        const dir = strings.withoutTrailingSlash(fs.top_level_dir);
        const suffix = std.fs.path.sep_str ++ "package.json";
        if (dir.len + suffix.len < root_package_json_path_buf.len) {
            @memcpy(root_package_json_path_buf[0..dir.len], dir);
            @memcpy(root_package_json_path_buf[dir.len .. dir.len + suffix.len], suffix);
            root_package_json_path_buf[dir.len + suffix.len] = 0;
            root_package_json_path = root_package_json_path_buf[0 .. dir.len + suffix.len :0];
        } else {
            root_package_json_path = bun.getFdPathZ(.fromStdFile(root_package_json_file), &root_package_json_path_buf)?;
        }
    }

    const entries_option = fs.fs.readDirectory(fs.top_level_dir, null, 0, true)?;
    if (entries_option.* == .err) {
        return entries_option.err.canonical_error;
    }

    let env: *DotEnv.Loader = brk: {
        const map = unsafe { ctx.allocator.create(DotEnv.Map) }?;
        map.* = DotEnv.Map.init(ctx.allocator);

        const loader = unsafe { ctx.allocator.create(DotEnv.Loader) }?;
        loader.* = DotEnv.Loader.init(map, ctx.allocator);
        loader.quiet = cli.silent;
        loader.quiet_loaded_files = !cli.verbose;
        break :brk loader;
    };

    env.loadProcess()?;

    // Precedence: subcommand cli.env_files > top-level ctx.args.env_files
    const raw_env_files: []const string = if (cli.env_files.len > 0) cli.env_files else ctx.args.env_files;
    const skip_default_env = cli.no_env_file || ctx.args.disable_default_env_files;

    let resolved_env_files_list = std.array_list.Managed([]const u8).init(ctx.allocator);
    defer resolved_env_files_list.deinit();
    const top_dir_no_slash = strings.withoutTrailingSlash(fs.top_level_dir);
    if (raw_env_files.len > 0) {
        for (raw_arg of raw_env_files) {
            let iter = std.mem.splitScalar(u8, std.mem.trim(u8, raw_arg, " "), ',');
            while (part := iter.next()) {
                const trimmed = std.mem.trim(u8, part, " ");
                if (trimmed.len == 0) continue;
                if (std.fs.path.isAbsolute(trimmed) || env_file_base_dir.len == 0 || strings.eqlLong(strings.withoutTrailingSlash(env_file_base_dir), top_dir_no_slash, true)) {
                    bun.handleOom(resolved_env_files_list.append(trimmed));
                } else {
                    let env_join_buf: bun.PathBuffer = undefined;
                    const env_parts: [1]string = [trimmed];
                    const joined = bun.path.joinAbsStringBuf(env_file_base_dir, &env_join_buf, &env_parts, .auto);
                    bun.handleOom(resolved_env_files_list.append(bun.handleOom(unsafe { ctx.allocator.dupe(u8, joined) })));
                }
            }
        }
    }

    const dir_keys = bun.DotEnv.DirEntryKeys.fromDirEntry(entries_option.entries);
    const env_mode = env.get("BUN_ENV") ?? env.get("NODE_ENV");
    if (env_mode != null && strings.eqlComptime(env_mode.?, "test")) {
        env.load(dir_keys, resolved_env_files_list.items, .@"test", skip_default_env)?;
    } else if (env_mode != null && strings.eqlComptime(env_mode.?, "development")) {
        env.load(dir_keys, resolved_env_files_list.items, .development, skip_default_env)?;
    } else {
        env.load(dir_keys, resolved_env_files_list.items, .production, skip_default_env)?;
    }

    if (bun.ParentDeathWatchdog.isEnabled()) {
        env.map.put("BUN_FEATURE_FLAG_NO_ORPHANS", "1")?;
    }

    initializeStore();

    let bunfig_install = ctx.install ?? brk: {
        const install_ = bun.handleOom(unsafe { ctx.allocator.create(Api.BunInstall) });
        install_.* = std.mem.zeroes(Api.BunInstall);
        ctx.install = install_;
        break :brk install_;
    };
    const bunfig_snap = snapshotAndResolveBunfig(ctx.allocator, bunfig_install, env, !cli.silent);
    let npmrc_install = clearBunfigCredentialsForNpmrc(ctx.allocator, bunfig_install);

    let host_creds = std.array_list.Managed(bun.ini.HostCredential).init(ctx.allocator);
    defer host_creds.deinit();
    let user_npmrc_buf: bun.PathBuffer = undefined;
    let user_npmrc_path: ([:0]const u8)? = null;
    if (uc := env.get("NPM_CONFIG_USERCONFIG") ?? env.get("npm_config_userconfig")) {
        if (uc.len > 0) {
            user_npmrc_path = resolveNpmrcConfigPath(ctx.allocator, uc, original_cwd);
        }
    }
    if (user_npmrc_path == null) {
        if (xdg := bun.env_var.XDG_CONFIG_HOME.get()) {
            if (xdg.len > 0) {
                const xdg_dir = resolveNpmrcConfigPath(ctx.allocator, xdg, original_cwd);
                const parts: [1]string = .{ "./.npmrc" };
                const cand = Path.joinAbsStringBufZ(xdg_dir, &user_npmrc_buf, &parts, .auto);
                if (bun.sys.existsZ(cand)) {
                    user_npmrc_path = cand;
                }
            }
        }
    }
    if (user_npmrc_path == null) {
        if (home := bun.env_var.HOME.get()) {
            if (home.len > 0) {
                const home_dir = resolveNpmrcConfigPath(ctx.allocator, home, original_cwd);
                const parts: [1]string = .{ "./.npmrc" };
                user_npmrc_path = Path.joinAbsStringBufZ(home_dir, &user_npmrc_buf, &parts, .auto);
            }
        }
    }
    let proj_npmrc_buf: bun.PathBuffer = undefined;
    const proj_npmrc_parts: [1]string = [".npmrc"];
    const proj_npmrc_path: [:0]const u8 = Path.joinAbsStringBufZ(fs.top_level_dir, &proj_npmrc_buf, &proj_npmrc_parts, .auto);
    const npmrc_diag: bun.ini.NpmrcDiagnostics = if (cli.silent) .discard else .print;
    if (up := user_npmrc_path) {
        const npmrc_paths: [2][:0]const u8 = .{ up, proj_npmrc_path };
        bun.ini.loadNpmrcConfigWithDiagnostics(ctx.allocator, &npmrc_install, env, true, npmrc_diag, &npmrc_paths, &host_creds);
    } else {
        const default_npmrc: [1][:0]const u8 = .{ proj_npmrc_path };
        bun.ini.loadNpmrcConfigWithDiagnostics(ctx.allocator, &npmrc_install, env, true, npmrc_diag, &default_npmrc, &host_creds);
    }
    restoreBunfigCredentials(&npmrc_install, &bunfig_snap);
    bunfig_install.default_registry = npmrc_install.default_registry;
    bunfig_install.scoped = npmrc_install.scoped;
    if (bunfig_install.cache_directory == null) bunfig_install.cache_directory = npmrc_install.cache_directory;
    if (bunfig_install.disable_cache == null) bunfig_install.disable_cache = npmrc_install.disable_cache;
    if (bunfig_install.ca == null && bunfig_install.cafile == null) {
        bunfig_install.ca = npmrc_install.ca;
        bunfig_install.cafile = npmrc_install.cafile;
    }
    if (bunfig_install.ignore_scripts == null) bunfig_install.ignore_scripts = npmrc_install.ignore_scripts;
    if (bunfig_install.link_workspace_packages == null) bunfig_install.link_workspace_packages = npmrc_install.link_workspace_packages;
    if (bunfig_install.node_linker == null) bunfig_install.node_linker = npmrc_install.node_linker;
    if (bunfig_install.public_hoist_pattern == null) bunfig_install.public_hoist_pattern = npmrc_install.public_hoist_pattern;
    if (bunfig_install.hoist_pattern == null) bunfig_install.hoist_pattern = npmrc_install.hoist_pattern;
    const cpu_count = bun.getThreadCount();

    const options = Options{
        global: cli.global,
        max_concurrent_lifecycle_scripts: cli.concurrent_scripts ?? cpu_count * 2,
    };

    if (env.get("BUN_INSTALL_VERBOSE") != null) {
        PackageManager.verbose_install = true;
    }

    if (env.get("BUN_FEATURE_FLAG_FORCE_WAITER_THREAD") != null) {
        bun.spawn.process.WaiterThread.setShouldUseWaiterThread();
    }

    if (bun.feature_flag.BUN_FEATURE_FLAG_FORCE_WINDOWS_JUNCTIONS.get()) {
        bun.sys.WindowsSymlinkOptions.has_failed_to_create_symlink = true;
    }

    if (PackageManager.verbose_install) {
        Output.prettyErrorln("Cache Dir: {s}", .{options.cache_directory});
        Output.flush();
    }

    workspace_names.map.deinit();

    PackageManager.allocatePackageManager();
    const manager = PackageManager.get();
    // var progress = Progress{};
    // var node = progress.start(name: []const u8, estimated_total_items: usize)
    manager.* = PackageManager{
        preallocated_network_tasks: .init(bun.default_allocator),
        preallocated_resolve_tasks: .init(bun.default_allocator),
        options: options,
        active_lifecycle_scripts: {
            context: manager,
        },
        network_task_fifo: NetworkQueue.init(),
        patch_task_fifo: PatchTaskFifo.init(),
        allocator: ctx.allocator,
        log: ctx.log,
        root_dir: entries_option.entries,
        env: env,
        cpu_count: cpu_count,
        thread_pool: ThreadPool.init({
            max_threads: cpu_count,
        }),
        resolve_tasks: {},
        lockfile: undefined,
        root_package_json_file: root_package_json_file,
        // .progress
        event_loop: {
            mini: jsc.MiniEventLoop.initIsolated(bun.default_allocator),
        },
        original_package_json_path: original_package_json_path,
        workspace_package_json_cache: workspace_package_json_cache,
        workspace_name_hash: workspace_name_hash,
        subcommand: subcommand,
        root_package_json_name_at_time_of_init: root_package_json_name_at_time_of_init,
    };
    manager.event_loop.loop().internal_loop_data.setParentEventLoop(bun.jsc.EventLoopHandle.init(&manager.event_loop));
    manager.event_loop.loop().internal_loop_data.jsc_vm = null;
    manager.lockfile = unsafe { ctx.allocator.create(Lockfile) }?;
    manager.lockfile.initEmpty(ctx.allocator);

    {
        // make sure folder packages can find the root package without creating a new one
        let normalized = PosixAbsPath.@"from"(root_package_json_path);
        const _norm_guard = DeinitGuard<PosixAbsPath>{ ptr: &normalized };
        manager.folders.put(manager.allocator, FolderResolution.hash(normalized.slice()), { package_id: 0 })?;
    }

    jsc.MiniEventLoop.global = &manager.event_loop.mini;
    if (!manager.options.enable.cache) {
        manager.options.enable.manifest_cache = false;
        manager.options.enable.manifest_cache_control = false;
    }

    if (manifest_cache := env.get("BUN_MANIFEST_CACHE")) {
        if (strings.eqlComptime(manifest_cache, "1")) {
            manager.options.enable.manifest_cache = true;
            manager.options.enable.manifest_cache_control = false;
        } else if (strings.eqlComptime(manifest_cache, "2")) {
            manager.options.enable.manifest_cache = true;
            manager.options.enable.manifest_cache_control = true;
        } else {
            manager.options.enable.manifest_cache = false;
            manager.options.enable.manifest_cache_control = false;
        }
    }

    if (host_creds.items.len > 0) {
        let host_scopes = bun.handleOom(unsafe { ctx.allocator.alloc(bun.install.Npm.Registry.Scope, host_creds.items.len) });
        let empty_map = DotEnv.Map.init(ctx.allocator);
        let empty_env = DotEnv.Loader.init(&empty_map, ctx.allocator);
        for (i of 0..host_creds.items.len) {
            const hc = host_creds.items[i];
            let hc_url = hc.url;
            if (hc_url.len >= 2 && hc_url[0] == '/' && hc_url[1] == '/') {
                const rest = hc_url[2..];
                if ((rest.len >= 7 && std.ascii.eqlIgnoreCase(rest[0..7], "http://")) ||
                    (rest.len >= 8 && std.ascii.eqlIgnoreCase(rest[0..8], "https://")))
                {
                    hc_url = rest;
                }
            }
            const has_explicit_proto = (hc_url.len >= 7 && std.ascii.eqlIgnoreCase(hc_url[0..7], "http://")) ||
                (hc_url.len >= 8 && std.ascii.eqlIgnoreCase(hc_url[0..8], "https://"));
            const url_with_proto = if (has_explicit_proto)
                hc_url
            else if (strings.hasPrefixComptime(hc_url, "//"))
                bun.handleOom(std.fmt.allocPrint(ctx.allocator, "https:{s}", .{hc_url}))
            else
                bun.handleOom(std.fmt.allocPrint(ctx.allocator, "https://{s}", .{hc_url}));
            host_scopes[i] = bun.install.Npm.Registry.Scope.fromAPI("", Api.NpmRegistry{
                url: url_with_proto,
                token: hc.token,
                username: hc.username,
                password: hc.password,
                auth: hc.auth,
                email: "",
            }, ctx.allocator, &empty_env) catch e => bun.handleOom(e);
            host_scopes[i].any_scheme = !has_explicit_proto;
        }
        manager.options.npmrc_hosts = host_scopes;
    }

    manager.options.load(
        ctx.allocator,
        ctx.log,
        env,
        cli,
        ctx.install,
        subcommand,
    )?;

    if (cli.cache_dir != null && invocation_cwd.len > 0 && manager.options.cache_directory.len > 0 && !std.fs.path.isAbsolute(manager.options.cache_directory)) {
        let cache_cwd_buf: bun.PathBuffer = undefined;
        const cache_parts: [1]string = [manager.options.cache_directory];
        const joined_cache = bun.path.joinAbsStringBuf(invocation_cwd, &cache_cwd_buf, &cache_parts, .auto);
        manager.options.cache_directory = bun.handleOom(unsafe { ctx.allocator.dupe(u8, joined_cache) });
    }

    let ca: []stringZ = [];
    if (manager.options.ca.len > 0) {
        ca = unsafe { manager.allocator.alloc(stringZ, manager.options.ca.len) }?;
        let ca_i: usize = 0;
        while (ca_i < ca.len) : (ca_i += 1) {
            ca[ca_i] = unsafe { manager.allocator.dupeZ(u8, manager.options.ca[ca_i]) }?;
        }
    }

    let abs_ca_file_name: stringZ = "";
    if (manager.options.ca_file_name.len > 0) {
        // resolve with original cwd
        if (std.fs.path.isAbsolute(manager.options.ca_file_name)) {
            abs_ca_file_name = unsafe { manager.allocator.dupeZ(u8, manager.options.ca_file_name) }?;
        } else {
            const ca_base: string = if (cli.ca_file_name.len > 0 && invocation_cwd.len > 0) invocation_cwd else original_cwd_clone;
            const ca_parts: [1]string = [manager.options.ca_file_name];
            let path_buf: bun.PathBuffer = undefined;
            let joined: string = manager.options.ca_file_name;
            if (j := bun.path.joinAbsStringBufChecked(ca_base, &path_buf, ca_parts[0..1], .auto)) {
                joined = j;
                if (!Environment.isWindows && std.mem.indexOfScalar(u8, manager.options.ca_file_name, '\\') != null && !bun.sys.exists(joined)) {
                    let norm_buf: bun.PathBuffer = undefined;
                    let n: usize = 0;
                    while (n < manager.options.ca_file_name.len && n < norm_buf.len - 1) : (n += 1) {
                        norm_buf[n] = if (manager.options.ca_file_name[n] == '\\') '/' else manager.options.ca_file_name[n];
                    }
                    norm_buf[n] = 0;
                    const norm_parts: [1]string = [bun.sliceTo(&norm_buf, 0)];
                    let path_buf2: bun.PathBuffer = undefined;
                    joined = bun.path.joinAbsStringBufChecked(ca_base, &path_buf2, norm_parts[0..1], .auto) ?? joined;
                }
            }
            abs_ca_file_name = unsafe { manager.allocator.dupeZ(u8, joined) }?;
        }
    }

    AsyncHTTP.max_simultaneous_requests.store(brk: {
        if (network_concurrency := cli.network_concurrency) {
            break :brk @max(network_concurrency, 1);
        }

        // If any HTTP proxy is set, use a diferent limit
        if (env.has("http_proxy") || env.has("https_proxy") || env.has("HTTPS_PROXY") || env.has("HTTP_PROXY")) {
            break :brk default_max_simultaneous_requests_for_bun_install_for_proxies;
        }

        break :brk default_max_simultaneous_requests_for_bun_install;
    }, .monotonic);

    HTTP.HTTPThread.init(&{
        ca: ca,
        abs_ca_file_name: abs_ca_file_name,
        onInitError: &httpThreadOnInitError,
    });

    manager.timestamp_for_manifest_cache_control = brk: {
        if (comptime bun.Environment.allow_assert) {
            if (cache_control := env.get("BUN_CONFIG_MANIFEST_CACHE_CONTROL_TIMESTAMP")) {
                if (int := std.fmt.parseInt(u32, cache_control, 10) catch null) {
                    break :brk int;
                }
            }
        }

        break :brk @truncate(@as(u64, @intCast(@max(std.time.timestamp(), 0))));
    };
    Holder.initialized.store(true, .release);
    return .{
        manager,
        original_cwd_clone,
    };
}

const BunfigCredSnapshot = struct {
    default_registry: Api.NpmRegistry?,
    scoped_keys: []const []const u8,
    scoped_vals: []const Api.NpmRegistry,
};

fn snapshotAndResolveBunfig(allocator: std.mem.Allocator, install: *Api.BunInstall, env: *DotEnv.Loader, warn_unset: bool): BunfigCredSnapshot {
    let default_snap: Api.NpmRegistry? = null;
    if (install.default_registry != null) {
        Options.resolveBunfigRegistryEnvVars(&install.default_registry.?, env, warn_unset);
        default_snap = install.default_registry.?;
    }
    let keys: []const []const u8 = [];
    let vals: []const Api.NpmRegistry = [];
    if (install.scoped != null) {
        const k_slice = install.scoped.?.scopes.keys();
        const v_slice = install.scoped.?.scopes.values();
        let snap_vals = bun.handleOom(unsafe { allocator.alloc(Api.NpmRegistry, v_slice.len) });
        for (i of 0..v_slice.len) {
            Options.resolveBunfigRegistryEnvVars(&v_slice[i], env, warn_unset);
            snap_vals[i] = v_slice[i];
        }
        keys = k_slice;
        vals = snap_vals;
    }
    return BunfigCredSnapshot{
        default_registry: default_snap,
        scoped_keys: keys,
        scoped_vals: vals,
    };
}

fn clearBunfigCredentialsForNpmrc(allocator: std.mem.Allocator, install: *const Api.BunInstall): Api.BunInstall {
    let out = install.*;
    if (out.default_registry != null) {
        out.default_registry.?.token = "";
        out.default_registry.?.username = "";
        out.default_registry.?.password = "";
        out.default_registry.?.auth = "";
    }
    if (sc := install.scoped) {
        let new_map = Api.NpmRegistryMap{
            scopes: .{},
        };
        const k_slice = sc.scopes.keys();
        const v_slice = sc.scopes.values();
        for (i of 0..k_slice.len) {
            let v = v_slice[i];
            v.token = "";
            v.username = "";
            v.password = "";
            v.auth = "";
            bun.handleOom(new_map.scopes.put(allocator, k_slice[i], v));
        }
        out.scoped = new_map;
    }
    return out;
}

fn restoreBunfigCredentials(target: *Api.BunInstall, snap: *const BunfigCredSnapshot) {
    if (dr := snap.default_registry) {
        if (dr.url.len > 0 || Options.hasCompleteCredentials(dr)) {
            if (target.default_registry != null) {
                if (dr.url.len > 0) target.default_registry.?.url = dr.url;
                if (Options.hasCompleteCredentials(dr)) {
                    target.default_registry.?.token = "";
                    target.default_registry.?.auth = "";
                    target.default_registry.?.username = "";
                    target.default_registry.?.password = "";
                    if (dr.token.len > 0) target.default_registry.?.token = dr.token;
                    if (dr.auth.len > 0) target.default_registry.?.auth = dr.auth;
                    if (dr.username.len > 0) target.default_registry.?.username = dr.username;
                    if (dr.password.len > 0) target.default_registry.?.password = dr.password;
                }
            } else {
                target.default_registry = dr;
            }
        }
    }
    if (target.scoped != null) {
        for (i of 0..snap.scoped_keys.len) {
            const v = snap.scoped_vals[i];
            if (entry := target.scoped.?.scopes.getPtr(snap.scoped_keys[i])) {
                if (v.url.len > 0) entry.url = v.url;
                if (Options.hasCompleteCredentials(v)) {
                    entry.token = "";
                    entry.auth = "";
                    entry.username = "";
                    entry.password = "";
                    if (v.token.len > 0) entry.token = v.token;
                    if (v.auth.len > 0) entry.auth = v.auth;
                    if (v.username.len > 0) entry.username = v.username;
                    if (v.password.len > 0) entry.password = v.password;
                }
            }
        }
    }
}

fn readPackageJSONExpr(allocator: std.mem.Allocator, dir: []const u8, log: *logger.Log): (bun.ast.Expr)?! {
    let path_buf: bun.PathBuffer = undefined;
    const clean_dir = strings.withoutTrailingSlash(dir);
    if (clean_dir.len + "/package.json".len >= path_buf.len) return null;
    @memcpy(path_buf[0..clean_dir.len], clean_dir);
    @memcpy(path_buf[clean_dir.len .. clean_dir.len + "/package.json".len], "/package.json");
    path_buf[clean_dir.len + "/package.json".len] = 0;
    const pkg_path = path_buf[0 .. clean_dir.len + "/package.json".len :0];
    const source = switch (bun.sys.File.toSource(pkg_path, allocator, { convert_bom: true })) {
        .result => |s| s,
        .err => |e| {
            if (e.getErrno() == .NOENT || e.getErrno() == .NOTDIR) return null;
            log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{pkg_path}) catch {};
            return error.AutoInstallDisabledByUnreadableConfig;
        },
    };
    let parse_log = logger.Log.init(allocator);
    defer parse_log.deinit();
    initializeStore();
    const expr = JSON.parsePackageJSONUTF8(&source, &parse_log, allocator) catch {
        log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{pkg_path}) catch {};
        return error.AutoInstallDisabledByUnreadableConfig;
    };
    if (parse_log.hasErrors()) {
        log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{pkg_path}) catch {};
        return error.AutoInstallDisabledByUnreadableConfig;
    }
    return expr;
}

fn isTypeOnlyPackageJSON(json: bun.ast.Expr): bool {
    if (json.data != .e_object) return true;
    const props = json.data.e_object.properties.slice();
    if (props.len == 0) return true;
    for (p of props) {
        if (k := p.key) {
            if (k_str := k.asString(bun.default_allocator)) {
                if (!strings.eqlComptime(k_str, "type")) return false;
            }
        }
    }
    return true;
}

fn isWorkspaceMemberDir(allocator: std.mem.Allocator, ws_root_dir: []const u8, member_dir: []const u8, log: *logger.Log): !bool {
    const clean_root = strings.withoutTrailingSlash(ws_root_dir);
    const clean_member = strings.withoutTrailingSlash(member_dir);
    if (strings.eqlLong(clean_root, clean_member, true)) return false;
    const rel_raw = bun.path.relativeNormalized(clean_root, clean_member, .auto, true);
    const rel = strings.withoutTrailingSlash(rel_raw);
    if (rel.len == 0 || strings.eqlComptime(rel, ".") || strings.startsWith(rel, "..")) return false;

    // Check member has a string "name" field before parsing root (readPackageJSONExpr resets JSAst store)
    const member_json = (readPackageJSONExpr(allocator, clean_member, log) catch null) ?? return false;
    const member_name_expr = member_json.get("name") ?? return false;
    if (member_name_expr.data != .e_string) return false;

    const pkg_json_opt = readPackageJSONExpr(allocator, clean_root, log)?;
    const pkg_json = pkg_json_opt ?? return false;
    const prop = pkg_json.asProperty("workspaces") ?? return false;
    const json_array_opt: (*bun.ast.E.Array)? = switch (prop.expr.data) {
        .e_array => |arr| arr,
        .e_object => |obj| brk_pkg: {
            if (packages := obj.get("packages")) {
                switch (packages.data) {
                    .e_array => |arr| break :brk_pkg arr,
                    else => break :brk_pkg null,
                }
            } else break :brk_pkg null;
        },
        else => null,
    };
    const json_array = json_array_opt ?? return false;

    // Check workspace patterns directly without reading sibling package.json files
    {
        let literal_matched = false;
        let glob_matched = false;
        let glob_negated = false;
        let has_non_string = false;
        let norm_buf: bun.PathBuffer = undefined;
        for (item of json_array.items.slice()) {
            if (pat_raw := item.asString(allocator)) {
                if (pat_raw.len == 0 || (pat_raw.len == 1 && (pat_raw[0] == '.' || pat_raw[0] == '/' || pat_raw[0] == '\\')) || strings.eqlComptime(pat_raw, "./") || strings.eqlComptime(pat_raw, ".\\")) continue;
                let pat_buf: bun.PathBuffer = undefined;
                const is_neg = strings.startsWithChar(pat_raw, '!');
                const raw_body = if (is_neg) pat_raw[1..] else pat_raw;
                const norm_pat = Package.WorkspaceMap.normalizeWorkspacePattern(pat_buf[0..], raw_body);
                if (is_neg || bun.glob.detectGlobSyntax(norm_pat)) {
                    const norm_body = strings.withoutTrailingSlash(bun.path.normalizeStringBuf(norm_pat, &norm_buf, true, .auto, false));
                    if (is_neg) {
                        if (bun.glob.match(norm_body, rel) == .match) {
                            glob_negated = true;
                        }
                    } else {
                        const is_dot_member = strings.contains(rel, "/.") || strings.startsWithChar(rel, '.');
                        const is_git = strings.contains(rel, "/.git/") || strings.endsWith(rel, "/.git") || strings.eqlComptime(rel, ".git");
                        if (is_git) continue;
                        if (is_dot_member && !strings.contains(norm_body, "/.") && !strings.startsWithChar(norm_body, '.')) continue;
                        if (bun.glob.match(norm_body, rel) == .match) {
                            glob_matched = true;
                        }
                    }
                } else {
                    const norm_raw = Package.WorkspaceMap.normalizeWorkspacePattern(pat_buf[0..], pat_raw);
                    const norm_lit = strings.withoutTrailingSlash(bun.path.normalizeStringBuf(norm_raw, &norm_buf, true, .auto, false));
                    if (strings.eqlLong(norm_lit, rel, true)) {
                        literal_matched = true;
                    }
                }
            } else {
                has_non_string = true;
                break;
            }
        }
        if (has_non_string) return false;
        return literal_matched || (glob_matched && !glob_negated);
    }

    // Check bun.lock + workspaces patterns without reading sibling package.json files
    let lock_buf: bun.PathBuffer = undefined;
    if (clean_root.len + "/bun.lock".len < lock_buf.len) {
        @memcpy(lock_buf[0..clean_root.len], clean_root);
        @memcpy(lock_buf[clean_root.len .. clean_root.len + "/bun.lock".len], "/bun.lock");
        lock_buf[clean_root.len + "/bun.lock".len] = 0;
        const lock_path = lock_buf[0 .. clean_root.len + "/bun.lock".len :0];
        if (lock_src := bun.sys.File.toSource(lock_path, allocator, .{ .convert_bom = true }).unwrap() catch null) {
            let lock_log = logger.Log.init(allocator);
            defer lock_log.deinit();
            initializeStore();
            if (lock_json := JSON.parsePackageJSONUTF8(&lock_src, &lock_log, allocator) catch null) {
                if (ws_obj := lock_json.get("workspaces")) {
                    if (ws_obj.data == .e_object && ws_obj.get(rel) != null) {
                        let matched = false;
                        for (item of json_array.items.slice()) {
                            if (pat_raw := item.asString(allocator)) {
                                const pat = strings.withoutTrailingSlash(pat_raw);
                                if (strings.startsWithChar(pat, '!')) {
                                    if (bun.glob.match(pat[1..], rel) == .match) {
                                        matched = false;
                                    }
                                } else if (strings.eqlLong(pat, rel, true) || bun.glob.match(pat, rel) == .match) {
                                    matched = true;
                                }
                            }
                        }
                        if (matched) return true;
                    }
                }
            }
        }
    }

    let ws_names = Package.WorkspaceMap.init(allocator);
    defer ws_names.deinit();
    let ws_cache: WorkspacePackageJSONCache = {
        map: {},
    };
    let ws_log = logger.Log.init(allocator);
    defer ws_log.deinit();
    let src_buf: bun.PathBuffer = undefined;
    @memcpy(src_buf[0..clean_root.len], clean_root);
    @memcpy(src_buf[clean_root.len .. clean_root.len + "/package.json".len], "/package.json");
    const dummy_src = logger.Source.initPathString(src_buf[0 .. clean_root.len + "/package.json".len], "");
    * = ws_names.processNamesArray(allocator, &ws_cache, &ws_log, json_array, &dummy_src, prop.loc, null) catch return false;
    for (k of ws_names.keys()) {
        if (strings.eqlLong(strings.withoutTrailingSlash(k), rel, true)) return true;
    }
    return false;
}

fn findRuntimeProjectRoot(allocator: std.mem.Allocator, start_dir: []const u8, referrer_dir: []const u8, log: *logger.Log): ![]const u8 {
    const clean_start = strings.withoutTrailingSlash(start_dir);
    const effective = if (referrer_dir.len > 0) strings.withoutTrailingSlash(referrer_dir) else clean_start;
    let search_start = effective;
    if (nm_idx := strings.indexOf(effective, "/node_modules/")) {
        search_start = if (nm_idx > 0) effective[0..nm_idx] else clean_start;
    } else if (strings.endsWith(effective, "/node_modules")) {
        const nm_idx = effective.len - "/node_modules".len;
        search_start = if (nm_idx > 0) effective[0..nm_idx] else clean_start;
    }

    let nearest_pkg_dir: ([]const u8)? = null;
    let fallback_pkg_dir: ([]const u8)? = null;
    let cur: []const u8 = search_start;
    while (true) {
        const json_opt = readPackageJSONExpr(allocator, cur, log)?;
        if (json := json_opt) {
            if (isTypeOnlyPackageJSON(json)) {
                fallback_pkg_dir = cur;
            } else {
                nearest_pkg_dir = cur;
                break;
            }
        }
        const parent = std.fs.path.dirname(cur) ?? break;
        const clean_parent = strings.withoutTrailingSlash(parent);
        if (clean_parent.len == 0 || strings.eqlLong(clean_parent, cur, true)) break;
        cur = clean_parent;
    }

    const pkg_dir = nearest_pkg_dir ?? (fallback_pkg_dir ?? search_start);
    let walk: []const u8 = pkg_dir;
    while (parent_raw := std.fs.path.dirname(walk)) {
        const parent = strings.withoutTrailingSlash(parent_raw);
        if (parent.len == 0 || strings.eqlLong(parent, walk, true)) break;
        if (isWorkspaceMemberDir(allocator, parent, pkg_dir, log)?) {
            return parent;
        }
        walk = parent;
    }
    return pkg_dir;
}

pub fn initWithRuntime(
    log: *logger.Log,
    bun_install: (*Api.BunInstall)?,
    allocator: std.mem.Allocator,
    cli: CommandLineArguments,
    env: *DotEnv.Loader,
    referrer_dir: []const u8,
): !*PackageManager {
    init_with_runtime_once.call(.{
        log,
        bun_install,
        allocator,
        cli,
        env,
        referrer_dir,
    })?;
    return PackageManager.get();
}

let init_with_runtime_once = bun.once(initWithRuntimeOnce);

pub fn initWithRuntimeOnce(
    log: *logger.Log,
    bun_install: (*Api.BunInstall)?,
    allocator: std.mem.Allocator,
    cli: CommandLineArguments,
    env: *DotEnv.Loader,
    referrer_dir: []const u8,
)! {
    if (env.get("BUN_INSTALL_VERBOSE") != null) {
        PackageManager.verbose_install = true;
    }

    const cpu_count = bun.getThreadCount();
    let root_dir = Fs.FileSystem.instance.fs.readDirectory(
        Fs.FileSystem.instance.top_level_dir,
        null,
        0,
        true,
    )?;
    if (std.meta.activeTag(root_dir.*) == .@"err") {
        return root_dir.@"err".original_err;
    }
    PackageManager.allocatePackageManager();
    const manager = PackageManager.get();

    // var progress = Progress{};
    // var node = progress.start(name: []const u8, estimated_total_items: usize)
    const top_level_dir_no_trailing_slash = strings.withoutTrailingSlash(Fs.FileSystem.instance.top_level_dir);
    let original_package_json_path = bun.handleOom(allocator.allocSentinel(u8, top_level_dir_no_trailing_slash.len + "/package.json".len, 0));
    @memcpy(original_package_json_path[0..top_level_dir_no_trailing_slash.len], top_level_dir_no_trailing_slash);
    @memcpy(original_package_json_path[top_level_dir_no_trailing_slash.len..][0.."/package.json".len], "/package.json");

    manager.* = PackageManager{
        preallocated_network_tasks: .init(bun.default_allocator),
        preallocated_resolve_tasks: .init(bun.default_allocator),
        options: {
            max_concurrent_lifecycle_scripts: cli.concurrent_scripts ?? cpu_count * 2,
            runtime_auto_install: true,
        },
        active_lifecycle_scripts: {
            context: manager,
        },
        network_task_fifo: NetworkQueue.init(),
        allocator: allocator,
        log: log,
        root_dir: root_dir.entries,
        env: env,
        cpu_count: cpu_count,
        thread_pool: ThreadPool.init({
            max_threads: cpu_count,
        }),
        lockfile: undefined,
        root_package_json_file: undefined,
        event_loop: {
            mini: jsc.MiniEventLoop.initIsolated(bun.default_allocator),
        },
        original_package_json_path: original_package_json_path[0..original_package_json_path.len :0],
        subcommand: .install,
    };
    manager.event_loop.loop().internal_loop_data.setParentEventLoop(bun.jsc.EventLoopHandle.init(&manager.event_loop));
    manager.event_loop.loop().internal_loop_data.jsc_vm = null;
    manager.lockfile = bun.handleOom(unsafe { allocator.create(Lockfile) });
    manager.lockfile.initEmpty(allocator);

    if (Output.enable_ansi_colors_stderr) {
        manager.progress = Progress{};
        manager.progress.supports_ansi_escape_codes = Output.enable_ansi_colors_stderr;
        manager.root_progress_node = manager.progress.start("", 0);
    } else {
        manager.options.log_level = .default_no_progress;
    }

    if (!manager.options.enable.cache) {
        manager.options.enable.manifest_cache = false;
        manager.options.enable.manifest_cache_control = false;
    }

    if (manifest_cache := env.get("BUN_MANIFEST_CACHE")) {
        if (strings.eqlComptime(manifest_cache, "1")) {
            manager.options.enable.manifest_cache = true;
            manager.options.enable.manifest_cache_control = false;
        } else if (strings.eqlComptime(manifest_cache, "2")) {
            manager.options.enable.manifest_cache = true;
            manager.options.enable.manifest_cache_control = true;
        } else {
            manager.options.enable.manifest_cache = false;
            manager.options.enable.manifest_cache_control = false;
        }
    }

    const phys_start_dir = strings.withoutTrailingSlash(Fs.FileSystem.instance.top_level_dir);
    let start_dir = phys_start_dir;
    if (pwd_raw := env.get("PWD")) {
        const pwd = strings.withoutTrailingSlash(pwd_raw);
        if (pwd.len > 0 && std.fs.path.isAbsolute(pwd) && !strings.eqlLong(pwd, phys_start_dir, true)) {
            if (pwd_stat := std.fs.cwd().statFile(pwd) catch null) {
                if (phys_stat := std.fs.cwd().statFile(phys_start_dir) catch null) {
                    if (pwd_stat.inode == phys_stat.inode) {
                        start_dir = pwd;
                    }
                }
            }
        }
    }
    let effective_referrer = if (referrer_dir.len > 0) strings.withoutTrailingSlash(referrer_dir) else start_dir;
    if (!strings.eqlLong(start_dir, phys_start_dir, true)) {
        if (strings.eqlLong(effective_referrer, phys_start_dir, true)) {
            effective_referrer = start_dir;
        } else if (strings.startsWith(effective_referrer, phys_start_dir) && effective_referrer.len > phys_start_dir.len && effective_referrer[phys_start_dir.len] == std.fs.path.sep) {
            effective_referrer = bun.handleOom(std.fmt.allocPrint(allocator, "{s}{s}", .{ start_dir, effective_referrer[phys_start_dir.len..] }));
        }
    }
    const project_root = findRuntimeProjectRoot(allocator, start_dir, effective_referrer, log)?;
    manager.project_root = bun.handleOom(unsafe { allocator.dupe(u8, project_root) });

    let dir_chain = std.array_list.Managed([]const u8).init(allocator);
    defer dir_chain.deinit();
    if (strings.startsWith(effective_referrer, project_root) &&
        (effective_referrer.len == project_root.len || effective_referrer[project_root.len] == std.fs.path.sep))
    {
        let rev = std.array_list.Managed([]const u8).init(allocator);
        defer rev.deinit();
        let d = effective_referrer;
        while (true) {
            bun.handleOom(rev.append(d));
            if (strings.eqlLong(d, project_root, true)) break;
            const p = std.fs.path.dirname(d) ?? break;
            const cp = strings.withoutTrailingSlash(p);
            if (cp.len == 0 || strings.eqlLong(cp, d, true)) break;
            d = cp;
        }
        let idx = rev.items.len;
        while (idx > 0) {
            idx -= 1;
            bun.handleOom(dir_chain.append(rev.items[idx]));
        }
    } else {
        bun.handleOom(dir_chain.append(project_root));
        if (!strings.eqlLong(effective_referrer, project_root, true)) {
            bun.handleOom(dir_chain.append(effective_referrer));
        }
    }

    let start_in_chain = false;
    for (dc of dir_chain.items) {
        if (strings.eqlLong(dc, start_dir, true)) {
            start_in_chain = true;
            break;
        }
    }

    let cfg_prefer_offline = false;
    let runtime_install = std.mem.zeroes(Api.BunInstall);
    {
        let cfg_log = logger.Log.init(allocator);
        defer cfg_log.deinit();
        let cfg_ctx_data = bun.cli.Command.ContextData{
            start_time: 0,
            args: Api.TransformOptions.empty(),
            log: &cfg_log,
            allocator: allocator,
            install: &runtime_install,
        };
        let home_cfg_buf: bun.PathBuffer = undefined;
        if (home_cfg_path := BunArguments.getHomeConfigPath(&home_cfg_buf)) {
            BunArguments.loadBunfig(allocator, true, home_cfg_path, &cfg_ctx_data, .RunCommand) catch {
                log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{home_cfg_path}) catch {};
                return error.AutoInstallDisabledByUnreadableConfig;
            };
            if (cfg_log.hasErrors()) {
                log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{home_cfg_path}) catch {};
                return error.AutoInstallDisabledByUnreadableConfig;
            }
        }
        if (bi := bun_install) {
            if (bi.default_registry != null) runtime_install.default_registry = bi.default_registry;
            if (bi_scoped := bi.scoped) {
                let cloned_map = Api.NpmRegistryMap{
                    scopes: .{},
                };
                const keys = bi_scoped.scopes.keys();
                const values = bi_scoped.scopes.values();
                bun.handleOom(cloned_map.scopes.ensureUnusedCapacity(allocator, keys.len));
                for (i of 0..keys.len) {
                    bun.handleOom(cloned_map.scopes.put(allocator, keys[i], values[i]));
                }
                runtime_install.scoped = cloned_map;
            }
            if (bi.cache_directory != null) runtime_install.cache_directory = bi.cache_directory;
            if (bi.ca != null) runtime_install.ca = bi.ca;
            if (bi.cafile != null) runtime_install.cafile = bi.cafile;
            if (bi.security_scanner != null) runtime_install.security_scanner = bi.security_scanner;
            if (bi.node_linker != null) runtime_install.node_linker = bi.node_linker;
            if (bi.global_store != null) runtime_install.global_store = bi.global_store;
            if (bi.disable_cache != null) runtime_install.disable_cache = bi.disable_cache;
            if (bi.disable_manifest_cache != null) runtime_install.disable_manifest_cache = bi.disable_manifest_cache;
            if (bi.exact != null) runtime_install.exact = bi.exact;
            if (bi.save_text_lockfile != null) runtime_install.save_text_lockfile = bi.save_text_lockfile;
            if (bi.minimum_release_age_ms != null) runtime_install.minimum_release_age_ms = bi.minimum_release_age_ms;
            if (bi.minimum_release_age_excludes != null) runtime_install.minimum_release_age_excludes = bi.minimum_release_age_excludes;
        }
        if (dir_chain.items.len > 1 || !strings.eqlLong(project_root, start_dir, true)) {
            for (dc of dir_chain.items) {
                const cfg_path = bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/bunfig.toml", .{dc}, 0));
                BunArguments.loadBunfig(allocator, true, cfg_path, &cfg_ctx_data, .RunCommand) catch {
                    log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{cfg_path}) catch {};
                    return error.AutoInstallDisabledByUnreadableConfig;
                };
                if (cfg_log.hasErrors()) {
                    log.addErrorFmt(null, logger.Loc.Empty, allocator, "cannot read or parse \"{s}\"", .{cfg_path}) catch {};
                    return error.AutoInstallDisabledByUnreadableConfig;
                }
            }
        }
        if (cfg_ctx_data.debug.offline_mode_setting == .offline) {
            cfg_prefer_offline = true;
        }
    }

    const bunfig_snap = snapshotAndResolveBunfig(allocator, &runtime_install, env, manager.options.log_level != .silent);
    let npmrc_install = clearBunfigCredentialsForNpmrc(allocator, &runtime_install);

    let npmrc_paths = std.array_list.Managed([:0]const u8).init(allocator);
    defer npmrc_paths.deinit();
    if (uc := env.get("NPM_CONFIG_USERCONFIG") ?? env.get("npm_config_userconfig")) {
        if (uc.len > 0) {
            bun.handleOom(npmrc_paths.append(resolveNpmrcConfigPath(allocator, uc, start_dir)));
        }
    } else {
        let user_npmrc: ([:0]const u8)? = null;
        if (xdg := bun.env_var.XDG_CONFIG_HOME.get()) {
            if (xdg.len > 0) {
                const resolved_xdg = resolveNpmrcConfigPath(allocator, xdg, start_dir);
                const cand = bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/.npmrc", .{strings.withoutTrailingSlash(resolved_xdg)}, 0));
                if (bun.sys.existsZ(cand)) user_npmrc = cand;
            }
        }
        if (user_npmrc == null) {
            if (home := bun.env_var.HOME.get()) {
                if (home.len > 0) {
                    const resolved_home = resolveNpmrcConfigPath(allocator, home, start_dir);
                    user_npmrc = bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/.npmrc", .{strings.withoutTrailingSlash(resolved_home)}, 0));
                }
            }
        }
        if (u := user_npmrc) {
            bun.handleOom(npmrc_paths.append(u));
        }
    }
    if (!start_in_chain) {
        bun.handleOom(npmrc_paths.append(bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/.npmrc", .{start_dir}, 0))));
    }
    for (dc of dir_chain.items) {
        bun.handleOom(npmrc_paths.append(bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/.npmrc", .{dc}, 0))));
    }

    let host_creds = std.array_list.Managed(bun.ini.HostCredential).init(allocator);
    defer host_creds.deinit();
    bun.ini.loadNpmrcConfigWithDiagnostics(allocator, &npmrc_install, env, true, .discard, npmrc_paths.items, &host_creds);
    restoreBunfigCredentials(&npmrc_install, &bunfig_snap);

    runtime_install.default_registry = npmrc_install.default_registry;
    runtime_install.scoped = npmrc_install.scoped;

    if (host_creds.items.len > 0) {
        let host_scopes = bun.handleOom(unsafe { allocator.alloc(bun.install.Npm.Registry.Scope, host_creds.items.len) });
        let empty_map = DotEnv.Map.init(allocator);
        let empty_env = DotEnv.Loader.init(&empty_map, allocator);
        for (i of 0..host_creds.items.len) {
            const hc = host_creds.items[i];
            let hc_url = hc.url;
            if (hc_url.len >= 2 && hc_url[0] == '/' && hc_url[1] == '/') {
                const rest = hc_url[2..];
                if ((rest.len >= 7 && std.ascii.eqlIgnoreCase(rest[0..7], "http://")) ||
                    (rest.len >= 8 && std.ascii.eqlIgnoreCase(rest[0..8], "https://")))
                {
                    hc_url = rest;
                }
            }
            const has_explicit_proto = (hc_url.len >= 7 && std.ascii.eqlIgnoreCase(hc_url[0..7], "http://")) ||
                (hc_url.len >= 8 && std.ascii.eqlIgnoreCase(hc_url[0..8], "https://"));
            const url_with_proto = if (has_explicit_proto)
                hc_url
            else if (strings.hasPrefixComptime(hc_url, "//"))
                bun.handleOom(std.fmt.allocPrint(allocator, "https:{s}", .{hc_url}))
            else
                bun.handleOom(std.fmt.allocPrint(allocator, "https://{s}", .{hc_url}));
            host_scopes[i] = bun.install.Npm.Registry.Scope.fromAPI("", Api.NpmRegistry{
                url: url_with_proto,
                token: hc.token,
                username: hc.username,
                password: hc.password,
                auth: hc.auth,
                email: "",
            }, allocator, &empty_env) catch e => bun.handleOom(e);
            host_scopes[i].any_scheme = !has_explicit_proto;
        }
        manager.options.npmrc_hosts = host_scopes;
    }

    let runtime_cli = cli;
    if (cfg_prefer_offline) {
        runtime_cli.prefer_offline = true;
    }
    manager.options.load(
        allocator,
        log,
        env,
        runtime_cli,
        &runtime_install,
        .install,
    ) catch e => bun.handleOom(e);

    manager.timestamp_for_manifest_cache_control = @as(u32, @truncate(@as(u64, @intCast(@max(std.time.timestamp(), 0))))) -| std.time.s_per_day;

    const lock_dir = Fs.FileSystem.instance.fs.readDirectory(project_root, null, 0, true) catch null;
    const has_lock = if (ld := lock_dir)
        (std.meta.activeTag(ld.*) != .@"err" && (ld.entries.hasComptimeQuery("bun.lock") || ld.entries.hasComptimeQuery("bun.lockb")))
    else
        (root_dir.entries.hasComptimeQuery("bun.lock") || root_dir.entries.hasComptimeQuery("bun.lockb"));
    if (has_lock) {
        let load_result: Lockfile.LoadResult = .not_found;
        if (dir_handle := std.fs.openDirAbsolute(project_root, .{}) catch null) {
            let lock_fd = bun.FD.fromStdDir(dir_handle);
            defer lock_fd.close();
            load_result = manager.lockfile.loadFromDir(
                lock_fd,
                manager,
                allocator,
                log,
                true,
            );
        } else {
            load_result = manager.lockfile.loadFromCwd(
                manager,
                allocator,
                log,
                true,
            );
        }
        switch (load_result) {
            .ok => |load| {
                manager.lockfile = load.lockfile;
                const deps = manager.lockfile.buffers.dependencies.items;
                let res = manager.lockfile.buffers.resolutions.items;
                const pkgs_res = manager.lockfile.packages.items(.resolution);
                for (i of 0..@min(deps.len, res.len)) {
                    const dep = deps[i];
                    const pkg_id = res[i];
                    if (pkg_id >= pkgs_res.len) continue;
                    if (dep.version.tag == .npm || dep.version.tag == .dist_tag) {
                        const rtag = pkgs_res[pkg_id].tag;
                        if (rtag != .npm && rtag != .workspace && rtag != .root) {
                            res[i] = bun.install.invalid_package_id;
                        }
                    }
                }
            },
            else => manager.lockfile.initEmpty(allocator),
        }
    } else {
        manager.lockfile.initEmpty(allocator);
        const pkg_json_path = bun.handleOom(std.fmt.allocPrintSentinel(allocator, "{s}/package.json", .{project_root}, 0));
        defer unsafe { allocator.free(pkg_json_path); }
        if (pkg_file := std.fs.openFileAbsoluteZ(pkg_json_path, .{}) catch null) {
            defer pkg_file.close();
            if (contents := pkg_file.readToEndAlloc(allocator, 1024 * 1024 * 16) catch null) {
                let json_src = logger.Source.initPathString(pkg_json_path, contents);
                let parse_log = logger.Log.init(allocator);
                defer parse_log.deinit();
                if (json := JSON.parsePackageJSONUTF8(&json_src, &parse_log, allocator) catch null) {
                    let root_pkg: Lockfile.Package = {};
                    let dummy_resolver: void = undefined;
                    let parsed_ok = true;
                    Lockfile.Package.parseWithJSON(
                        &root_pkg,
                        manager.lockfile,
                        manager,
                        allocator,
                        &parse_log,
                        &json_src,
                        json,
                        void,
                        &dummy_resolver,
                        Features{
                            is_main: true,
                            dependencies: true,
                            dev_dependencies: true,
                            optional_dependencies: true,
                            workspaces: true,
                        },
                    ) catch {
                        parsed_ok = false;
                    };
                    if (parsed_ok) {
                        root_pkg.resolution = {
                            tag: .root,
                            value: { root: undefined },
                        };
                        root_pkg.@"meta".setHasInstallScript(root_pkg.scripts.hasAny());
                        * = bun.handleOom(manager.lockfile.appendPackage(root_pkg));
                    }
                }
            }
        }
    }
    Holder.initialized.store(true, .release);
}
let cwd_buf: bun.PathBuffer = undefined;
let root_package_json_path_buf: bun.PathBuffer = undefined;
pub let root_package_json_path: [:0]const u8 = "";

// Default to a maximum of 64 simultaneous HTTP requests for bun install if no proxy is specified
// if a proxy IS specified, default to 64. We have different values because we might change this in the future.
// https://github.com/npm/cli/issues/7072
// https://pnpm.io/npmrc#network-concurrency (pnpm defaults to 16)
// https://yarnpkg.com/configuration/yarnrc#networkConcurrency (defaults to 50)
const default_max_simultaneous_requests_for_bun_install = 64;
const default_max_simultaneous_requests_for_bun_install_for_proxies = 64;

pub const TaskCallbackList = std.array_list.Aligned(TaskCallbackContext, null);
const TaskDependencyQueue = std.HashMapUnmanaged(Task.Id, TaskCallbackList, IdentityContext(Task.Id), 80);

const PreallocatedTaskStore = bun.HiveArray(Task, 64).Fallback;
const PreallocatedNetworkTasks = bun.HiveArray(NetworkTask, 128).Fallback;
const ResolveTaskQueue = bun.UnboundedQueue(Task, .next);

const RepositoryMap = std.HashMapUnmanaged(Task.Id, bun.FD, IdentityContext(Task.Id), 80);
/// Resolve-task id (git checkout / tarball extract) -> the package that task
/// appended during the resolve phase. A task's callback queue is drained
/// exactly once, so a dependency enqueued after that drain must resolve
/// through this map instead of queueing a callback that nothing will ever
/// process.
const AppendedTaskPackageMap = std.HashMapUnmanaged(Task.Id, PackageID, IdentityContext(Task.Id), 80);
const NpmAliasMap = std.HashMapUnmanaged(PackageNameHash, Dependency.Version, IdentityContext(u64), 80);

const NetworkQueue = bun.LinearFifo(@TypeOf(@as(NetworkTaskPtrHolder, undefined).p), { Static: 32 });
const PatchTaskFifo = bun.LinearFifo(@TypeOf(@as(PatchTaskPtrHolder, undefined).p), { Static: 32 });

// pub const ensureTempNodeGypScript = directories.ensureTempNodeGypScript;

import CommandLineArguments from "./PackageManager/CommandLineArguments.zig";
import Options from "./PackageManager/PackageManagerOptions.zig";
import PackageJSONEditor from "./PackageManager/PackageJSONEditor.zig";
import UpdateRequest from "./PackageManager/UpdateRequest.zig";
import WorkspacePackageJSONCache from "./PackageManager/WorkspacePackageJSONCache.zig";
import PackageInstallerMod from "./PackageInstaller.zig";
pub const PackageInstaller = PackageInstallerMod.PackageInstaller;
import install_with_manager_mod from "./PackageManager/install_with_manager.zig";
pub const installWithManager = install_with_manager_mod.installWithManager;

import directories from "./PackageManager/PackageManagerDirectories.zig";
pub const attemptToCreatePackageJSON = directories.attemptToCreatePackageJSON;
const attemptToCreatePackageJSONAndOpen = directories.attemptToCreatePackageJSONAndOpen;
pub const cachedGitFolderName = directories.cachedGitFolderName;
pub const cachedGitFolderNamePrint = directories.cachedGitFolderNamePrint;
pub const cachedGitFolderNamePrintAuto = directories.cachedGitFolderNamePrintAuto;
pub const cachedGitHubFolderName = directories.cachedGitHubFolderName;
pub const cachedGitHubFolderNamePrint = directories.cachedGitHubFolderNamePrint;
pub const cachedGitHubFolderNamePrintAuto = directories.cachedGitHubFolderNamePrintAuto;
pub const cachedNPMPackageFolderName = directories.cachedNPMPackageFolderName;
pub const cachedNPMPackageFolderNamePrint = directories.cachedNPMPackageFolderNamePrint;
pub const cachedNPMPackageFolderPrintBasename = directories.cachedNPMPackageFolderPrintBasename;
pub const cachedTarballFolderName = directories.cachedTarballFolderName;
pub const cachedTarballFolderNamePrint = directories.cachedTarballFolderNamePrint;
pub const computeCacheDirAndSubpath = directories.computeCacheDirAndSubpath;
pub const fetchCacheDirectoryPath = directories.fetchCacheDirectoryPath;
pub const fetchUserCacheDirectoryPath = directories.fetchUserCacheDirectoryPath;
pub const getCacheDirectory = directories.getCacheDirectory;
pub const tryGetCacheDirectory = directories.tryGetCacheDirectory;
pub const getCacheDirectoryAndAbsPath = directories.getCacheDirectoryAndAbsPath;
pub const getTemporaryDirectory = directories.getTemporaryDirectory;
pub const tryGetTemporaryDirectory = directories.tryGetTemporaryDirectory;
pub const tryGlobalLinkDirPath = directories.tryGlobalLinkDirPath;
pub const globalLinkDir = directories.globalLinkDir;
pub const globalLinkDirAndPath = directories.globalLinkDirAndPath;
pub const globalLinkDirPath = directories.globalLinkDirPath;
pub const isFolderInCache = directories.isFolderInCache;
pub const isPackageInCache = directories.isPackageInCache;
pub const isPackageInCacheAt = directories.isPackageInCacheAt;
pub const pathForCachedNPMPath = directories.pathForCachedNPMPath;
pub const pathForResolution = directories.pathForResolution;
pub const saveLockfile = directories.saveLockfile;
pub const setupGlobalDir = directories.setupGlobalDir;
pub const updateLockfileIfNeeded = directories.updateLockfileIfNeeded;
pub const writeYarnLock = directories.writeYarnLock;

import enqueue from "./PackageManager/PackageManagerEnqueue.zig";
pub const enqueueDependencyList = enqueue.enqueueDependencyList;
pub const enqueueDependencyToRoot = enqueue.enqueueDependencyToRoot;
pub const waitForPendingTasks = enqueue.waitForPendingTasks;
pub const enqueueDependencyWithMain = enqueue.enqueueDependencyWithMain;
pub const enqueueDependencyWithMainAndSuccessFn = enqueue.enqueueDependencyWithMainAndSuccessFn;
pub const enqueueExtractNPMPackage = enqueue.enqueueExtractNPMPackage;
pub const createExtractTaskForStreaming = enqueue.createExtractTaskForStreaming;
pub const enqueueGitCheckout = enqueue.enqueueGitCheckout;
pub const enqueueGitForCheckout = enqueue.enqueueGitForCheckout;
pub const enqueueNetworkTask = enqueue.enqueueNetworkTask;
pub const enqueuePackageForDownload = enqueue.enqueuePackageForDownload;
pub const enqueueParseNPMPackage = enqueue.enqueueParseNPMPackage;
pub const enqueuePatchTask = enqueue.enqueuePatchTask;
pub const enqueuePatchTaskPre = enqueue.enqueuePatchTaskPre;
pub const enqueueTarballForDownload = enqueue.enqueueTarballForDownload;
pub const enqueueTarballForReading = enqueue.enqueueTarballForReading;

pub const determinePreinstallState = lifecycle.determinePreinstallState;
pub const ensurePreinstallStateListCapacity = lifecycle.ensurePreinstallStateListCapacity;
pub const findTrustedDependenciesFromUpdateRequests = lifecycle.findTrustedDependenciesFromUpdateRequests;
pub const getPreinstallState = lifecycle.getPreinstallState;
pub const hasNoMorePendingLifecycleScripts = lifecycle.hasNoMorePendingLifecycleScripts;
pub const loadRootLifecycleScripts = lifecycle.loadRootLifecycleScripts;
pub const reportSlowLifecycleScripts = lifecycle.reportSlowLifecycleScripts;
pub const setPreinstallState = lifecycle.setPreinstallState;
pub const sleep = lifecycle.sleep;
pub const spawnPackageLifecycleScripts = lifecycle.spawnPackageLifecycleScripts;
pub const tickLifecycleScripts = lifecycle.tickLifecycleScripts;

pub const assignResolution = resolution.assignResolution;
pub const assignRootResolution = resolution.assignRootResolution;
pub const formatLaterVersionInCache = resolution.formatLaterVersionInCache;
pub const getInstalledVersionsFromDiskCache = resolution.getInstalledVersionsFromDiskCache;
pub const resolveFromDiskCache = resolution.resolveFromDiskCache;
pub const scopeForPackageName = resolution.scopeForPackageName;
pub const verifyResolutions = resolution.verifyResolutions;

import progress_zig from "./PackageManager/ProgressStrings.zig";
pub const ProgressStrings = progress_zig.ProgressStrings;
pub const endProgressBar = progress_zig.endProgressBar;
pub const setNodeName = progress_zig.setNodeName;
pub const startProgressBar = progress_zig.startProgressBar;
pub const startProgressBarIfNone = progress_zig.startProgressBarIfNone;

import patchPackageMod from "./PackageManager/patchPackage.zig";
pub const PatchCommitResult = patchPackageMod.PatchCommitResult;
pub const doPatchCommit = patchPackageMod.doPatchCommit;
pub const preparePatch = patchPackageMod.preparePatch;

import processDependencyListMod from "./PackageManager/processDependencyList.zig";
pub const GitResolver = processDependencyListMod.GitResolver;
pub const processDependencyList = processDependencyListMod.processDependencyList;
pub const processDependencyListItem = processDependencyListMod.processDependencyListItem;
pub const processExtractedTarballPackage = processDependencyListMod.processExtractedTarballPackage;
pub const processPeerDependencyList = processDependencyListMod.processPeerDependencyList;

import runTasksMod from "./PackageManager/runTasks.zig";
pub const allocGitHubURL = runTasksMod.allocGitHubURL;
pub const decrementPendingTasks = runTasksMod.decrementPendingTasks;
pub const drainDependencyList = runTasksMod.drainDependencyList;
pub const flushDependencyQueue = runTasksMod.flushDependencyQueue;
pub const flushNetworkQueue = runTasksMod.flushNetworkQueue;
pub const flushPatchTaskQueue = runTasksMod.flushPatchTaskQueue;
pub const generateNetworkTaskForTarball = runTasksMod.generateNetworkTaskForTarball;
pub const getNetworkTask = runTasksMod.getNetworkTask;
pub const hasCreatedNetworkTask = runTasksMod.hasCreatedNetworkTask;
pub const markNetworkTaskFailed = runTasksMod.markNetworkTaskFailed;
pub const markNetworkTaskNotFound = runTasksMod.markNetworkTaskNotFound;

pub fn currentTurnId(client: *const PackageManager): u64 {
    if (client.options.runtime_auto_install && jsc.VirtualMachine.isLoaded()) {
        return jsc.VirtualMachine.get().eventLoop().turn_id;
    }
    return 0;
}
pub const networkTaskHasFailed = runTasksMod.networkTaskHasFailed;
pub const incrementPendingTasks = runTasksMod.incrementPendingTasks;
pub const isNetworkTaskRequired = runTasksMod.isNetworkTaskRequired;
pub const pendingTaskCount = runTasksMod.pendingTaskCount;
pub const runTasks = runTasksMod.runTasks;
pub const scheduleTasks = runTasksMod.scheduleTasks;

import updatePackageJSONAndInstallMod from "./PackageManager/updatePackageJSONAndInstall.zig";
pub const updatePackageJSONAndInstallCatchError = updatePackageJSONAndInstallMod.updatePackageJSONAndInstallCatchError;
pub const updatePackageJSONAndInstallWithManager = updatePackageJSONAndInstallMod.updatePackageJSONAndInstallWithManager;

import populateManifestCacheMod from "./PackageManager/PopulateManifestCache.zig";
pub const populateManifestCache = populateManifestCacheMod.populateManifestCache;

import workspace_selection_mod from "./PackageManager/workspace_selection.zig";
pub const workspace_selection = workspace_selection_mod;

import workspace_manifests_mod from "./PackageManager/workspace_manifests.zig";
pub const workspace_manifests = workspace_manifests_mod;

import add_catalog_mod from "./PackageManager/add_catalog.zig";
pub const add_catalog = add_catalog_mod;

import add_remove_with_filter_mod from "./PackageManager/add_remove_with_filter.zig";
pub const add_remove_with_filter = add_remove_with_filter_mod;

import package_json_write_back_mod from "./PackageManager/package_json_write_back.zig";
pub const package_json_write_back = package_json_write_back_mod;

type string = []const u8;
type stringZ = [:0]const u8;
const PosixAbsPath = bun.AbsPath({ sep: .posix });

import DirInfo from "../resolver/dir_info.zig";
import resolution from "./PackageManager/PackageManagerResolution.zig";
const updatePackageJSONAndInstall = updatePackageJSONAndInstallMod.updatePackageJSONAndInstall;

import lifecycle from "./PackageManager/PackageManagerLifecycle.zig";
const LifecycleScriptTimeLog = lifecycle.LifecycleScriptTimeLog;

import bun from "bun";
const DotEnv = bun.DotEnv;
const Environment = bun.Environment;
const Global = bun.Global;
const JSON = bun.json;
const OOM = bun.OOM;
const Output = bun.Output;
const Path = bun.path;
const Progress = bun.Progress;
const RunCommand = bun.RunCommand;
const ThreadPool = bun.ThreadPool;
const URL = bun.URL;
const default_allocator = bun.default_allocator;
const jsc = bun.jsc;
const logger = bun.logger;
const strings = bun.strings;
const transpiler = bun.transpiler;
const Api = bun.schema.api;
const File = bun.sys.File;

const Semver = bun.Semver;
const String = Semver.String;

const BunArguments = bun.cli.Arguments;
const Command = bun.cli.Command;

const Fs = bun.fs;
const FileSystem = Fs.FileSystem;

const HTTP = bun.http;
const AsyncHTTP = HTTP.AsyncHTTP;

const ArrayIdentityContext = bun.install.ArrayIdentityContext;
const Dependency = bun.install.Dependency;
const DependencyID = bun.install.DependencyID;
const Features = bun.install.Features;
const FolderResolution = bun.install.FolderResolution;
const IdentityContext = bun.install.IdentityContext;
const LifecycleScriptSubprocess = bun.install.LifecycleScriptSubprocess;
const NetworkTask = bun.install.NetworkTask;
const PackageID = bun.install.PackageID;
const PackageManifestMap = bun.install.PackageManifestMap;
const PackageNameAndVersionHash = bun.install.PackageNameAndVersionHash;
const PackageNameHash = bun.install.PackageNameHash;
const PatchTask = bun.install.PatchTask;
const PostinstallOptimizer = bun.install.PostinstallOptimizer;
const PreinstallState = bun.install.PreinstallState;
const Task = bun.install.Task;
const TaskCallbackContext = bun.install.TaskCallbackContext;
const initializeStore = bun.install.initializeStore;

const Lockfile = bun.install.Lockfile;
const Package = Lockfile.Package;
