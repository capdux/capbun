// Source: bun-v1.5.0 src/install/isolated_install/Installer.rs | Eco: bun-only
import std from "std";
import bun from "bun";
struct IsolatedBinSortCtx {
    entry_node_ids: []const Store.Node.Id,
    node_pkg_ids: []const PackageID,
    node_dep_ids: []const bun.install.DependencyID,
    deps: []const bun.install.Dependency,
    pkg_resolutions: []const bun.install.Resolution,
    string_buf: []const u8,

    fn isLocal(entry_id: Store.Entry.Id): bool {
        const node_id = _.entry_node_ids[entry_id.get()];
        const pkg_id = _.node_pkg_ids[node_id.get()];
        if (pkg_id == bun.install.invalid_package_id || pkg_id >= _.pkg_resolutions.len) return true;
        const tag = _.pkg_resolutions[pkg_id].tag;
        return tag == .workspace || tag == .folder || tag == .symlink || tag == .root;
    }

    static fn lessThan(ctx: IsolatedBinSortCtx, a: Store.Entry.Id, b: Store.Entry.Id): bool {
        const a_local = ctx.isLocal(a);
        const b_local = ctx.isLocal(b);
        if (a_local != b_local) return !a_local;
        const a_dep_id = ctx.node_dep_ids[ctx.entry_node_ids[a.get()].get()];
        const b_dep_id = ctx.node_dep_ids[ctx.entry_node_ids[b.get()].get()];
        const a_name = ctx.deps[a_dep_id].name.slice(ctx.string_buf);
        const b_name = ctx.deps[b_dep_id].name.slice(ctx.string_buf);
        return strings.order(a_name, b_name) == .lt;
    }
}

import FileCloner from "./FileCloner.zig";
import Hardlinker from "./Hardlinker.zig";
import SymlinkerModule from "./Symlinker.zig";
const Symlinker = SymlinkerModule.Symlinker;

const Environment = bun.Environment;
const FD = bun.FD;
const Global = bun.Global;
const OOM = bun.OOM;
const Output = bun.Output;
const Progress = bun.Progress;
const ThreadPool = bun.ThreadPool;
const strings = bun.strings;
const sys = bun.sys;
const Bitset = bun.bit_set.DynamicBitSetUnmanaged;
const Command = bun.cli.Command;
const Mutex = bun.threading.Mutex;
const String = bun.Semver.String;

const install = bun.install;
const Bin = install.Bin;
const DependencyID = install.DependencyID;
const FileCopier = bun.install.FileCopier;
const PackageID = install.PackageID;
const PackageInstall = install.PackageInstall;
const PackageManager = install.PackageManager;
const PackageNameHash = install.PackageNameHash;
const PostinstallOptimizer = install.PostinstallOptimizer;
const Resolution = install.Resolution;
const Store = install.Store;
const TruncatedPackageNameHash = install.TruncatedPackageNameHash;
const invalid_dependency_id = install.invalid_dependency_id;

const Lockfile = install.Lockfile;
const Package = Lockfile.Package;

const debug = Output.scoped(.IsolatedInstaller, .hidden);

const AbsPathAuto = bun.AbsPath(.{ .sep = .auto });
const RelPathAuto = bun.RelPath(.{ .sep = .auto });
const PathAuto = bun.Path(.{ .sep = .auto });
const AbsPathOsAuto = bun.AbsPath(.{ .unit = .os, .sep = .auto });
const PathOsAuto = bun.Path(.{ .unit = .os, .sep = .auto });
const AbsPathEmpty = bun.AbsPath(.{});
const RelPathEmpty = bun.RelPath(.{});
const PathEmpty = bun.Path(.{});
const EntryDedupeMap = std.AutoArrayHashMap(Store.Entry.Id, void);
const SeenMap = bun.StringHashMap(void);

fn doSymlinkGlobalStore(d: [:0]const u8, t: [:0]const u8): sys.Maybe(void) {
    if (comptime Environment.isWindows) {
        return sys.symlinkOrJunction(d, t, t);
    }
    return sys.symlink(t, d);
}

fn isTrustedFolderDependency(lockfile: *const Lockfile, id: DependencyID): bool {
    if (declarer := lockfile.getParentPkgOfDependency(id)) {
        const tag = lockfile.packages.items(.resolution)[declarer].tag;
        if (tag == .root || tag == .workspace || tag == .folder) return true;
    } else {
        return true;
    }
    const dep = &lockfile.buffers.dependencies.items[id];
    let parent_name_hash: PackageNameHash? = null;
    let parent_version: bun.Semver.Version? = null;
    if (declarer := lockfile.getParentPkgOfDependency(id)) {
        parent_name_hash = lockfile.packages.items(.name_hash)[declarer];
        const pres = lockfile.packages.items(.resolution)[declarer];
        if (pres.tag == .npm) {
            parent_version = pres.value.npm.version;
        } else if (pres.tag == .workspace) {
            if (pnh := parent_name_hash) {
                parent_version = lockfile.workspace_versions.get(pnh);
            }
        }
    }
    const target_version: bun.Semver.Version? = if (dep.version.tag == .npm)
        dep.version.value.npm.version.getExactVersion()
    else
        null;
    const target_query: (*const bun.Semver.Query.Group)? = if (dep.version.tag == .npm)
        &dep.version.value.npm.version
    else
        null;
    return lockfile.overrides.getScoped(
        lockfile.allocator,
        lockfile.buffers.string_bytes.items,
        parent_name_hash,
        parent_version,
        dep.name_hash,
        target_version,
        target_query,
        dep.version,
    ) != null;
}

fn isTrustedFolderPackage(lockfile: *const Lockfile, pkg_id: PackageID): bool {
    const res_items = lockfile.buffers.resolutions.items;
    let dep_idx: usize = 0;
    while (dep_idx < res_items.len) : (dep_idx += 1) {
        if (res_items[dep_idx] == pkg_id && isTrustedFolderDependency(lockfile, @as(DependencyID, @intCast(dep_idx)))) {
            return true;
        }
    }
    return false;
}

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DeinitWithAllocGuard<T> {
    val: T,
    alloc: std.mem.Allocator,
    ~init() {
        _.val.deinit(_.alloc);
    }
}

pub struct OptDeinitGuard<T> {
    val: T?,
    ~init() {
        if (*v := _.val) {
            v.deinit();
        }
    }
}

pub struct CloseGuard {
    fd: FD,
    ~init() {
        _.fd.close();
    }
}

pub struct OptCloseGuard {
    fd: FD?,
    ~init() {
        if (d := _.fd) {
            d.close();
        }
    }
}

pub struct RestoreGuard<T> {
    val: T,
    ~init() {
        _.val.restore();
    }
}

pub struct MutexUnlockGuard {
    mutex: *Mutex,
    ~init() {
        _.mutex.unlock();
    }
}

pub struct PathBufPoolGuard {
    buf: *bun.PathBuffer,
    ~init() {
        bun.path_buffer_pool.put(_.buf);
    }
}

pub enum OnTaskCompleteState {
    success,
    skipped,
    fail,
}

pub enum TopWhich {
    /// The published location (`<cache>/links/<entry>`). Use for symlink
    /// *targets* that point at other entries, && for the warm-hit check.
    final,
    /// The per-process temp sibling (`<entry>.tmp-<suffix>`) the build
    /// steps write into. Use for *destinations* of clonefile/hardlink/
    /// dep-symlink/bin-link when building this entry.
    staging,
}

pub struct PatchInfoRemove {
    name_and_version_hash: u64,
}

pub struct PatchInfoPatch {
    name_and_version_hash: u64,
    patch_path: string,
    contents_hash: u64,
}

pub union(enum) TopPatchInfo {
    none: void,
    remove: PatchInfoRemove,
    patch: PatchInfoPatch,

    const Remove = PatchInfoRemove;
    const Patch = PatchInfoPatch;

    fn contentsHash(): u64? {
        return switch (_) {
            .none, .remove => null,
            .patch patch => patch.contents_hash,
        };
    }

    fn nameAndVersionHash(): u64? {
        return switch (_) {
            .none, .remove => null,
            .patch patch => patch.name_and_version_hash,
        };
    }
}


pub struct TaskDownloadError {
    download_err: anyerror,
    url: []const u8,
}

pub union(enum) TaskError {
    link_package: sys.Error,
    symlink_dependencies: sys.Error,
    run_scripts: anyerror,
    binaries: anyerror,
    patching: bun.logger.Log,
    download: TaskDownloadError,

    fn clone(allocator: std.mem.Allocator): TaskError {
        return switch (_) {
            .link_package e => .{ .link_package = e.clone(allocator) },
            .symlink_dependencies e => .{ .symlink_dependencies = e.clone(allocator) },
            .binaries e => .{ .binaries = e },
            .run_scripts e => .{ .run_scripts = e },
            .patching l => .{ .patching = l },
            .download dl => .{ .download = dl },
        };
    }
}

pub union(enum) TaskResult {
    none: void,
    err: TaskError,
    blocked: void,
    run_scripts: *Package.Scripts.List,
    done: void,
}

pub enum TaskStep: u8 {
    link_package,
    symlink_dependencies,
    check_if_blocked,
    symlink_dependency_binaries,
    run_preinstall,
    binaries,
    @"run (post)install && (pre/post)prepare",
    done,
    blocked,
}

pub union(enum) TaskYield {
    yield: void,
    run_scripts: *Package.Scripts.List,
    done: void,
    blocked: void,
    fail: TaskError,

    static fn failure(e: TaskError): TaskYield {
        return .{ .fail = e.clone(bun.default_allocator) };
    }
}

pub enum Relink: u8 {
    off,
    pending,
    unchanged,
    changed_optional,
    changed,
}

pub struct TopTask {
    entry_id: Store.Entry.Id,
    installer: *Installer,

    task: ThreadPool.Task,
    next: (*TopTask)?,

    result: TaskResult,
    relink: Relink = .off,
    newly_trusted: bool = false,
    blocked_scripts: u8 = 0,

    pub const Result = TaskResult;
    pub const Error = TaskError;
    pub const Step = TaskStep;
    pub const Yield = TaskYield;

    fn nextStep(*_, comptime current_step: Step): Step {
        const next_step: Step = switch (comptime current_step) {
            .link_package => .symlink_dependencies,
            .symlink_dependencies => .check_if_blocked,
            .check_if_blocked => .symlink_dependency_binaries,
            .symlink_dependency_binaries => if (_.relink == .off || _.newly_trusted) .run_preinstall else .done,
            .run_preinstall => .binaries,
            .binaries => .@"run (post)install && (pre/post)prepare",
            .@"run (post)install && (pre/post)prepare" => .done,

            .done,
            .blocked => @compileError("unexpected step"),
        };

        _.installer.store.entries.items(.step)[_.entry_id.get()].store(next_step, .release);

        return next_step;
    }


    pub static fn countBlockedScripts(installer: *Installer, entry_id: Store.Entry.Id, which: TopWhich): u8 {
        const lockfile = installer.lockfile;
        const manager = installer.manager;
        const node_id = installer.store.entries.items(.node_id)[entry_id.get()];
        const pkg_id = installer.store.nodes.items(.pkg_id)[node_id.get()];
        const dep_id = installer.store.nodes.items(.dep_id)[node_id.get()];
        const pkgs = lockfile.packages.slice();
        if (!pkgs.items(.@"meta")[pkg_id].hasInstallScript()) return 0;
        let pkg_scripts: Package.Scripts = pkgs.items(.scripts)[pkg_id];
        const string_buf = lockfile.buffers.string_bytes.items;
        const dep_name = lockfile.buffers.dependencies.items[dep_id].name.slice(string_buf);
        const pkg_res = pkgs.items(.resolution)[pkg_id];
        let pkg_cwd = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };
        installer.appendRealStorePath(&pkg_cwd.val, entry_id, which);
        let log = DeinitGuard<bun.logger.Log>{ val: bun.logger.Log.init(bun.default_allocator) };
        let pkg_cwd_auto = DeinitGuard<AbsPathAuto>{ val: AbsPathAuto.from(pkg_cwd.val.slice()) };
        const list = pkg_scripts.getList(&log.val, lockfile, &pkg_cwd_auto.val, dep_name, &pkg_res) catch e => {
            if (manager.options.log_level != .silent) {
                Output.errGeneric("failed to fill lifecycle scripts for <b>{s}<r>: {s}", .{ dep_name, @errorName(e) });
                Output.flush();
            }
            return 0;
        };
        if (l := list) {
            if (manager.options.log_level.isVerbose()) {
                Output.prettyErrorln("Blocked {d} scripts for: {f}@{f}", .{
                    l.total,
                    bun.fmt.forTerminal(dep_name),
                    bun.fmt.forTerminal(pkg_res.fmt(string_buf, .posix)),
                });
                Output.flush();
            }
            return l.total;
        }
        return 0;
    }

    /// Called from task thread
    fn run(*_): OOM!Yield {
        const installer = _.installer;
        const manager = installer.manager;
        const lockfile = installer.lockfile;

        const pkgs = installer.lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_name_hashes = pkgs.items(.name_hash);
        const pkg_resolutions = pkgs.items(.resolution);
        const pkg_resolutions_lists = pkgs.items(.resolutions);
        const pkg_metas: []const Lockfile.Package.Meta = pkgs.items(.@"meta");
        const pkg_bins = pkgs.items(.bin);
        const pkg_script_lists = pkgs.items(.scripts);

        const entries = installer.store.entries.slice();
        const entry_node_ids = entries.items(.node_id);
        const entry_dependencies = entries.items(.dependencies);
        const entry_steps = entries.items(.step);
        let entry_scripts = entries.items(.scripts);
        const entry_hoisted = entries.items(.hoisted);

        const nodes = installer.store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);
        const node_dep_ids = nodes.items(.dep_id);

        const node_id = entry_node_ids[_.entry_id.get()];
        const pkg_id = node_pkg_ids[node_id.get()];
        const dep_id = node_dep_ids[node_id.get()];

        const pkg_name = pkg_names[pkg_id];
        const pkg_name_hash = pkg_name_hashes[pkg_id];
        const pkg_res = pkg_resolutions[pkg_id];

        let current_step_val = entry_steps[_.entry_id.get()].load(.acquire);
        next_step_sw: while (true) {
            switch (current_step_val) {
            .link_package => {
                const string_buf = lockfile.buffers.string_bytes.items;

                let pkg_cache_dir_subpath_guard = DeinitGuard<bun.AutoRelPath>{
                    val: bun.AutoRelPath.from(switch (pkg_res.tag) {
                        else => pkg_cache_dir_subpath: {
                            const patch_info = installer.packagePatchInfo(
                                pkg_name,
                                pkg_name_hash,
                                &pkg_res,
                            )?;

                            break :pkg_cache_dir_subpath switch (pkg_res.tag) {
                                .npm => manager.cachedNPMPackageFolderName(pkg_name.slice(string_buf), pkg_res.value.npm.version, patch_info.contentsHash()),
                                .git => manager.cachedGitFolderName(&pkg_res.value.git, patch_info.contentsHash()),
                                .github => manager.cachedGitHubFolderName(&pkg_res.value.github, patch_info.contentsHash()),
                                .local_tarball => manager.cachedTarballFolderName(pkg_res.value.local_tarball, pkg_metas[pkg_id].integrity, patch_info.contentsHash()),
                                .remote_tarball => manager.cachedTarballFolderName(pkg_res.value.remote_tarball, pkg_metas[pkg_id].integrity, patch_info.contentsHash()),

                                else => {
                                    if (comptime Environment.ci_assert) {
                                        bun.assertWithLocation(false, @src());
                                    }

                                    current_step_val = _.nextStep(.link_package);
                                    continue;
                                },
                            };
                        },

                        .folder, .root => {
                            const path = switch (pkg_res.tag) {
                                .folder => pkg_res.value.folder.slice(string_buf),
                                .root => ".",
                                else => unreachable,
                            };
                            if (pkg_res.tag == .folder) {
                                const is_inside_package = !isTrustedFolderPackage(lockfile, pkg_id);
                                const is_unsafe = if (is_inside_package)
                                    install.bin_mod.binTargetEscapesPackageDir(path)
                                else
                                    install.folder_resolver.isWholeFileSystem(path);
                                if (is_unsafe) {
                                    if (installer.manager.options.log_level != .silent) {
                                        Output.prettyErrorln(
                                            "<r><red>error<r>: refusing to install dependency {s} with unsafe folder path",
                                            .{pkg_name.slice(string_buf)},
                                        );
                                    }
                                    return Yield.failure(.{ .link_package = bun.sys.Error.fromCode(.INVAL, .open) });
                                }
                            }
                        // the folder does not exist in the cache. xdev is per folder dependency
                        const folder_dir = CloseGuard{
                            fd: switch (bun.openDirForIteration(FD.cwd(), path)) {
                                .result => |fd| fd,
                                .err => |err| return Yield.failure(.{ .link_package = err }),
                            },
                        };

                        let folder_backend: PackageInstall.Method = .hardlink;
                        while (true) {
                            switch (folder_backend) {
                                .hardlink => {
                                    let src = DeinitGuard<AbsPathOsAuto>{ val: .initTopLevelDirLongPath() };
                                    src.val.appendJoin(path);

                                    let dest = DeinitGuard<PathOsAuto>{ val: .init() };

                                    installer.appendStorePath(&dest.val, _.entry_id);

                                    let hardlinker = DeinitGuard<Hardlinker>{
                                        val: .init(
                                            folder_dir.fd,
                                            src.val,
                                            dest.val,
                                            &.{comptime bun.OSPathLiteral("node_modules")},
                                        )?,
                                    };

                                    switch (hardlinker.val.link()?) {
                                        .result => {},
                                        .err => |err| {
                                            if (needsCopy(err)) {
                                                // rewind the dir cursor the hardlink walk consumed (Windows restarts the scan itself)
                                                if (comptime !Environment.isWindows) {
                                                    switch (bun.sys.setFileOffset(folder_dir.fd, 0)) {
                                                        .result => {},
                                                        .err => |seek_err| return Yield.failure(.{ .link_package = seek_err }),
                                                    }
                                                }
                                                folder_backend = .copyfile;
                                                continue;
                                            }

                                            if (PackageManager.verbose_install) {
                                                Output.prettyErrorln(
                                                    "<red><b>error<r><d>:<r>Failed to hardlink package folder\n{f}\n<d>From: {f}<r>\n<d>  To: {f}<r>\n<r>",
                                                    .{
                                                        err,
                                                        bun.fmt.fmtOSPath(src.val.slice(), .{ .path_sep = .auto }),
                                                        bun.fmt.fmtOSPath(dest.val.slice(), .{ .path_sep = .auto }),
                                                    },
                                                );
                                                Output.flush();
                                            }
                                            return Yield.failure(.{ .link_package = err });
                                        },
                                    }
                                    break;
                                },

                                .copyfile => {
                                    let src_path = DeinitGuard<AbsPathOsAuto>{ val: .init() };

                                    if (comptime Environment.isWindows) {
                                        const src_path_len = bun.windows.GetFinalPathNameByHandleW(
                                            folder_dir.fd.cast(),
                                            src_path.val.buf().ptr,
                                            @intCast(src_path.val.buf().len),
                                            0,
                                        );

                                        if (src_path_len == 0 || src_path_len >= src_path.val.buf().len) {
                                            const err: bun.sys.SystemErrno = if (src_path_len == 0)
                                                (bun.windows.Win32Error.get().toSystemErrno() ?? .EUNKNOWN)
                                            else
                                                .ENAMETOOLONG;
                                            return Yield.failure(
                                                .{ .link_package = .{ .errno = @intFromEnum(err), .syscall = .copyfile } },
                                            );
                                        }

                                        src_path.val.setLength(src_path_len);
                                    }

                                    let dest = DeinitGuard<PathOsAuto>{ val: .init() };
                                    installer.appendStorePath(&dest.val, _.entry_id);

                                    let file_copier = DeinitGuard<FileCopier>{
                                        val: .init(
                                            folder_dir.fd,
                                            src_path.val,
                                            dest.val,
                                            &.{comptime bun.OSPathLiteral("node_modules")},
                                        )?,
                                    };

                                    switch (file_copier.val.copy()) {
                                        .result => {},
                                        .err => |err| {
                                            if (PackageManager.verbose_install) {
                                                Output.prettyErrorln(
                                                    "<red><b>error<r><d>:<r>Failed to copy package\n{f}\n<d>From: {f}<r>\n<d>  To: {f}<r>\n<r>",
                                                    .{
                                                        err,
                                                        bun.fmt.fmtOSPath(src_path.val.slice(), .{ .path_sep = .auto }),
                                                        bun.fmt.fmtOSPath(dest.val.slice(), .{ .path_sep = .auto }),
                                                    },
                                                );
                                                Output.flush();
                                            }
                                            return Yield.failure(.{ .link_package = err });
                                        },
                                    }
                                    break;
                                },

                                else => unreachable,
                            }
                        }

                        if (pkg_res.tag == .folder && isTrustedFolderPackage(lockfile, pkg_id)) {
                            let dest_links = DeinitGuard<PathAuto>{ val: .init() };
                            installer.appendStorePath(&dest_links.val, _.entry_id);
                            if (dest_dir_raw := std.fs.cwd().openDir(dest_links.val.slice(), std.fs.Dir.OpenOptions{ .iterate = true }) catch null) {
                                let dest_dir = dest_dir_raw;
                                defer dest_dir.close();
                                const warnings = PackageInstall.layFolderLinks(lockfile.allocator, path, dest_dir);
                                defer {
                                    for (w of warnings) unsafe { lockfile.allocator.free(w); }
                                    if (warnings.len > 0) unsafe { lockfile.allocator.free(warnings); }
                                }
                                if (warnings.len > 0) {
                                    installer.trusted_dependencies_mutex.lock();
                                    const _warn_mutex_guard = MutexUnlockGuard{ mutex: &installer.trusted_dependencies_mutex };
                                    for (text of warnings) {
                                        manager.log.addWarningFmt(
                                            null,
                                            bun.logger.Loc.Empty,
                                            lockfile.allocator,
                                            "{f}",
                                            .{bun.fmt.escapeControlChars(text)},
                                        ) catch e => bun.handleOom(e);
                                    }
                                }
                            }
                        }

                        current_step_val = _.nextStep(.link_package);
                        continue;
                    },
                }) };

                const _cache_pair = manager.getCacheDirectoryAndAbsPath();
                const cache_dir = _cache_pair[0];
                const cache_dir_path_raw = _cache_pair[1];
                let cache_dir_path = DeinitGuard<@TypeOf(cache_dir_path_raw)>{ val: cache_dir_path_raw };

                let dest_subpath = DeinitGuard<PathOsAuto>{ val: .init() };
                installer.appendRealStorePath(&dest_subpath.val, _.entry_id, .staging);

                const uses_global_store = installer.entryUsesGlobalStore(_.entry_id);

                if (!uses_global_store) {
                    // An entry can lose global-store eligibility between
                    // installs — newly patched, newly trusted, a dep that
                    // became a workspace package. The previous install
                    // left `node_modules/.bun/<storepath>` as a symlink
                    // (|| junction) into the shared `<cache>/links/`
                    // directory. Writing the new project-local tree
                    // *through* that link would mutate the shared entry
                    // underneath every other consumer; on Windows the
                    // `.expect_missing` dep-symlink rewrite then bakes a
                    // project-absolute junction target into the shared
                    // directory, which dangles after the next
                    // `rm -rf node_modules`. Detach first so the build
                    // lands in a real project-local directory.
                    let local = DeinitGuard<PathEmpty>{ val: .initTopLevelDir() };
                    installer.appendLocalStoreEntryPath(&local.val, _.entry_id);
                    const is_stale_link = if (comptime Environment.isWindows)
                        if (a := sys.getFileAttributes(local.val.sliceZ())) a.is_reparse_point else false
                    else if (st := sys.lstat(local.val.sliceZ()).asValue())
                        std.posix.S.ISLNK(@intCast(st.mode))
                    else
                        false;
                    if (is_stale_link) {
                        const remove_err: sys.Error? = if (comptime Environment.isWindows) win: {
                            if (_ := sys.rmdir(local.val.sliceZ()).asErr()) {
                                if (e := sys.unlink(local.val.sliceZ()).asErr()) break :win e;
                            }
                            break :win null;
                        } else sys.unlink(local.val.sliceZ()).asErr();
                        if (e := remove_err) if (e.getErrno() != .NOENT) {
                            // Do NOT proceed: the backend below would
                            // write *through* the still-live symlink
                            // into the shared `<cache>/links/` entry.
                            return Yield.failure(.{ .link_package = e });
                        }
                    }
                }

                if (uses_global_store) {
                    // Clear any leftover staging directory from a crashed
                    // earlier run with the same suffix (vanishingly
                    // unlikely with a 64-bit random suffix, but cheap).
                    let staging = DeinitGuard<AbsPathEmpty>{ val: .init() };
                    installer.appendGlobalStoreEntryPath(&staging.val, _.entry_id, .staging);
                    FD.cwd().deleteTree(staging.val.slice()) catch {};
                }

                let cached_package_dir = OptCloseGuard{ fd: null };

                // .monotonic access of `supported_backend` is okay because it's an
                // optimization. It's okay if another thread doesn't see an update to this
                // value "in time".
                let backend = installer.supported_backend.load(.monotonic);
                while (true) {
                    switch (backend) {
                        .clonefile => {
                            if (comptime !Environment.isMac) {
                                installer.supported_backend.store(.hardlink, .monotonic);
                                backend = .hardlink;
                                continue;
                            }

                        if (installer.manager.options.log_level.isVerbose()) {
                            bun.Output.prettyErrorln(
                                "Cloning {f} to {f}",
                                .{
                                    bun.fmt.fmtOSPath(pkg_cache_dir_subpath_guard.val.sliceZ(), .{ .path_sep = .auto }),
                                    bun.fmt.fmtOSPath(dest_subpath.val.sliceZ(), .{ .path_sep = .auto }),
                                },
                            );
                            bun.Output.flush();
                        }

                        let cloner: FileCloner = .{
                            .cache_dir = cache_dir,
                            .cache_dir_subpath = pkg_cache_dir_subpath_guard.val,
                            .dest_subpath = dest_subpath.val,
                        };

                        switch (cloner.clone()) {
                            .result => {},
                            .err => |err| {
                                switch (err.getErrno()) {
                                    .XDEV => {
                                        installer.supported_backend.store(.copyfile, .monotonic);
                                        backend = .copyfile;
                                        continue;
                                    },
                                    .OPNOTSUPP => {
                                        installer.supported_backend.store(.hardlink, .monotonic);
                                        backend = .hardlink;
                                        continue;
                                    },
                                    else => {
                                        return Yield.failure(.{ .link_package = err });
                                    },
                                }
                            },
                        }

                        current_step_val = _.nextStep(.link_package);
                        continue :next_step_sw;
                    },

                    .hardlink => {
                        cached_package_dir.fd = switch (bun.openDirForIteration(cache_dir, pkg_cache_dir_subpath_guard.val.slice())) {
                            .result => |fd| fd,
                            .err => |err| {
                                if (PackageManager.verbose_install) {
                                    Output.prettyErrorln(
                                        "Failed to open cache directory for hardlink: {s}",
                                        .{
                                            pkg_cache_dir_subpath_guard.val.slice(),
                                        },
                                    );
                                    Output.flush();
                                }
                                return Yield.failure(.{ .link_package = err });
                            },
                        };

                        let src = DeinitGuard<AbsPathOsAuto>{ val: .fromLongPath(cache_dir_path.val.slice()) };
                        src.val.appendJoin(pkg_cache_dir_subpath_guard.val.slice());

                        const empty_skip: [0]bun.OSPathSlice = undefined;
                        let hardlinker = DeinitGuard<Hardlinker>{
                            val: .init(
                                cached_package_dir.fd.?,
                                src.val,
                                dest_subpath.val,
                                empty_skip[0..0],
                            )?,
                        };

                        switch (hardlinker.val.link()?) {
                            .result => {},
                            .err => |err| {
                                if (needsCopy(err)) {
                                    installer.supported_backend.store(.copyfile, .monotonic);
                                    backend = .copyfile;
                                    continue;
                                }
                                if (PackageManager.verbose_install) {
                                    Output.prettyErrorln(
                                        "<red><b>error<r><d>:<r>Failed to hardlink package\n{f}\n<d>From: {s}<r>\n<d>  To: {f}<r>\n<r>",
                                        .{
                                            err,
                                            pkg_cache_dir_subpath_guard.val.slice(),
                                            bun.fmt.fmtOSPath(dest_subpath.val.slice(), .{ .path_sep = .auto }),
                                        },
                                    );
                                    Output.flush();
                                }
                                return Yield.failure(.{ .link_package = err });
                            },
                        }

                        current_step_val = _.nextStep(.link_package);
                        continue :next_step_sw;
                    },

                    // fallthrough copyfile
                    else => {
                        // close the fd the failed hardlink attempt left behind
                        if (old_fd := cached_package_dir.fd) {
                            old_fd.close();
                            cached_package_dir.fd = null;
                        }
                        cached_package_dir.fd = switch (bun.openDirForIteration(cache_dir, pkg_cache_dir_subpath_guard.val.slice())) {
                            .result => |fd| fd,
                            .err => |err| {
                                if (PackageManager.verbose_install) {
                                    Output.prettyErrorln(
                                        "<red><b>error<r><d>:<r>Failed to open cache directory for copyfile\n{f}\n<d>From: {s}<r>\n<d>  To: {f}<r>\n<r>",
                                        .{
                                            err,
                                            pkg_cache_dir_subpath_guard.val.slice(),
                                            bun.fmt.fmtOSPath(dest_subpath.val.slice(), .{ .path_sep = .auto }),
                                        },
                                    );
                                    Output.flush();
                                }
                                return Yield.failure(.{ .link_package = err });
                            },
                        }

                        let src_path = DeinitGuard<AbsPathOsAuto>{ val: AbsPathOsAuto.from(cache_dir_path.val.slice()) };
                        src_path.val.append(pkg_cache_dir_subpath_guard.val.slice());

                        const empty_skip: [0]bun.OSPathSlice = undefined;
                        let file_copier = DeinitGuard<FileCopier>{
                            val: .init(
                                cached_package_dir.fd.?,
                                src_path.val,
                                dest_subpath.val,
                                empty_skip[0..0],
                            )?,
                        };

                        switch (file_copier.val.copy()) {
                            .result => {},
                            .err => |err| {
                                if (PackageManager.verbose_install) {
                                    Output.prettyErrorln(
                                        "<red><b>error<r><d>:<r>Failed to copy package\n{f}\n<d>From: {s}<r>\n<d>  To: {f}<r>\n<r>",
                                        .{
                                            err,
                                            pkg_cache_dir_subpath_guard.val.slice(),
                                            bun.fmt.fmtOSPath(dest_subpath.val.slice(), .{ .path_sep = .auto }),
                                        },
                                    );
                                    Output.flush();
                                }
                                return Yield.failure(.{ .link_package = err });
                            },
                        }

                        current_step_val = _.nextStep(.link_package);
                        continue :next_step_sw;
                    },
                    }
                }
            },
            .symlink_dependencies => {
                const relinking = _.relink != .off;
                const link_strategy: Symlinker.Strategy = if (relinking || pkg_res.tag == .root || pkg_res.tag == .workspace)
                    // root && workspace packages ensure their dependency symlinks
                    // exist unconditionally. To make sure it's fast, first readlink
                    // then create the symlink if necessary
                    .expect_existing
                else
                    // Global-store entries are built under a private
                    // per-process staging directory, so nothing else
                    // is touching this path.
                    .expect_missing;

                let changed: Relink = .unchanged;
                for (dep of entry_dependencies[_.entry_id.get()].slice()) {
                    const dep_node_id = entry_node_ids[dep.entry_id.get()];
                    const dep_pkg_id = node_pkg_ids[dep_node_id.get()];
                    if (pkg_resolutions[dep_pkg_id].tag == .symlink) {
                        // Defer linking `.symlink` dependencies until after `.check_if_blocked`
                        // so a failing lifecycle script or missing folder does not leave a
                        // symlink behind in `node_modules`.
                        continue;
                    }

                    switch (installer.linkSingleDependency(_.entry_id, pkg_id, dep_id, &pkg_res, dep, link_strategy)) {
                        .result => |written| {
                            if (written) {
                                const behavior = lockfile.buffers.dependencies.items[dep.dep_id].behavior;
                                if (!(behavior.isOptional() || behavior.isOptionalPeer())) {
                                    changed = .changed;
                                } else if (changed == .unchanged) {
                                    changed = .changed_optional;
                                }
                            }
                        },
                        .err => |err| {
                            return Yield.failure(.{ .symlink_dependencies = err });
                        },
                    }
                }

                if (relinking) {
                    _.relink = changed;
                    if (changed == .unchanged && !_.newly_trusted) {
                        entry_steps[_.entry_id.get()].store(.done, .release);
                        return TaskYield.done;
                    }
                } else if (installer.entryUsesGlobalStore(_.entry_id)) {
                    // The entry now exists in the shared global virtual store.
                    // Project-local `node_modules/.bun/<storepath>` becomes a
                    // symlink into it so that the relative `../../<dep>` links
                    // created above (which live inside the global entry) remain
                    // reachable from the project's node_modules.
                    switch (installer.linkProjectToGlobalStore(_.entry_id)) {
                        .result => {},
                        .err => |err| {
                            return Yield.failure(.{ .symlink_dependencies = err });
                        },
                    }
                }

                current_step_val = _.nextStep(.symlink_dependencies);
                    continue;
            },
            .check_if_blocked => {
                // preinstall scripts need to run before binaries can be linked. Block here if any dependencies
                // of this entry are not finished. Do not count cycles towards blocking.

                let parent_dedupe = DeinitGuard<EntryDedupeMap>{ val: .init(bun.default_allocator) };

                if (installer.isTaskBlocked(_.entry_id, &parent_dedupe.val)) {
                    return TaskYield.blocked;
                }

                current_step_val = _.nextStep(.check_if_blocked);
                    continue;
            },
            .symlink_dependency_binaries => {
                if (_.relink != .off) {
                    installer.removePlantedLinksIn(_.entry_id, Installer.storePathLen()) catch e => {
                        return Yield.failure(.{ .binaries = e });
                    };
                }
                switch (installer.linkSymlinkDependencies(_.entry_id, pkg_id, dep_id, &pkg_res)) {
                    .result => {},
                    .err => |err| {
                        return Yield.failure(.{ .symlink_dependencies = err });
                    },
                }

                installer.linkDependencyBins(_.entry_id) catch e => {
                    return Yield.failure(.{ .binaries = e });
                };

                switch (pkg_res.tag) {
                    .uninitialized,
                    .root,
                    .workspace,
                    .folder,
                    .symlink,
                    .single_file_module => {},

                    _ => {},

                    .npm,
                    .git,
                    .github,
                    .local_tarball,
                    .remote_tarball => {
                        if (!entry_hoisted[_.entry_id.get()]) {
                            current_step_val = _.nextStep(.symlink_dependency_binaries);
                    continue;
                        }
                        installer.linkToHiddenNodeModules(_.entry_id);
                    },
                }

                current_step_val = _.nextStep(.symlink_dependency_binaries);
                    continue;
            },
            .run_preinstall => {
                if (_.entry_id == .root) {
                    current_step_val = _.nextStep(.run_preinstall);
                    continue;
                }

                const string_buf = installer.lockfile.buffers.string_bytes.items;
                const dep = installer.lockfile.buffers.dependencies.items[dep_id];
                const truncated_dep_name_hash: TruncatedPackageNameHash = @truncate(dep.name_hash);

                const trusted_pair = brk: {
                    if (installer.trusted_dependencies_from_update_requests.contains(truncated_dep_name_hash)) {
                        break :brk .{ true, true };
                    }
                    if (installer.lockfile.hasTrustedDependency(dep.name.slice(string_buf), &pkg_res)) {
                        break :brk .{ true, false };
                    }
                    break :brk .{ false, false };
                };
                const is_trusted = trusted_pair[0];
                const is_trusted_through_update_request = trusted_pair[1];

                if (pkg_res.tag != .workspace && !is_trusted) {
                    _.blocked_scripts = countBlockedScripts(installer, _.entry_id, .staging);
                    current_step_val = _.nextStep(.run_preinstall);
                    continue;
                }

                if (!installer.manager.options.do.run_scripts || installer.entryUsesGlobalStore(_.entry_id)) {
                    current_step_val = _.nextStep(.run_preinstall);
                    continue;
                }

                let pkg_cwd = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };
                installer.appendStorePath(&pkg_cwd.val, _.entry_id);

                enqueue_lifecycle_scripts: {
                    let pkg_scripts: Package.Scripts = pkg_script_lists[pkg_id];
                    if (is_trusted && manager.postinstall_optimizer.shouldIgnoreLifecycleScripts(
                        .{
                            .name_hash = pkg_name_hash,
                            .version = if (pkg_res.tag == .npm) pkg_res.value.npm.version else null,
                            .version_buf = lockfile.buffers.string_bytes.items,
                        },
                        pkg_resolutions_lists[pkg_id].get(installer.lockfile.buffers.resolutions.items),
                        pkg_metas,
                        manager.options.cpu,
                        manager.options.os,
                        manager.options.libc,
                        null,
                    )) {
                        break :enqueue_lifecycle_scripts;
                    }

                    let log = DeinitGuard<bun.logger.Log>{ val: bun.logger.Log.init(bun.default_allocator) };
                    let pkg_cwd_auto = DeinitGuard<AbsPathAuto>{ val: AbsPathAuto.from(pkg_cwd.val.slice()) };

                    const scripts_list = pkg_scripts.getList(
                        &log.val,
                        installer.lockfile,
                        &pkg_cwd_auto.val,
                        dep.name.slice(string_buf),
                        &pkg_res,
                    ) catch e => {
                        return Yield.failure(.{ .run_scripts = e });
                    };

                    if (list := scripts_list) {
                        const clone = bun.create(bun.default_allocator, Package.Scripts.List, list);
                        entry_scripts[_.entry_id.get()] = clone;

                        if (is_trusted_through_update_request) {
                            const trusted_dep_to_add = unsafe { installer.manager.allocator.dupe(u8, dep.name.slice(string_buf)) }?;

                            installer.trusted_dependencies_mutex.lock();
                            const _mutex_guard = MutexUnlockGuard{ mutex: &installer.trusted_dependencies_mutex };

                            installer.manager.trusted_deps_to_add_to_package_json.append(
                                installer.manager.allocator,
                                trusted_dep_to_add,
                            )?;
                            if (installer.lockfile.trusted_dependencies == null) {
                                installer.lockfile.trusted_dependencies = .{};
                            }
                            const td = &(installer.lockfile.trusted_dependencies.?);
                            td.put(installer.manager.allocator, truncated_dep_name_hash, undefined)?;
                        }

                        if (list.first_index != 0) {
                            // has scripts but not a preinstall
                            current_step_val = _.nextStep(.run_preinstall);
                            continue;
                        }

                        return .{ .run_scripts = clone };
                    }
                }

                current_step_val = _.nextStep(.run_preinstall);
                    continue;
            },
            .binaries => {
                if (_.entry_id == .root || pkg_res.tag == .symlink) {
                    current_step_val = _.nextStep(.binaries);
                    continue;
                }

                const bin = pkg_bins[pkg_id];
                if (bin.tag == .none) {
                    switch (installer.commitGlobalStoreEntry(_.entry_id)) {
                        .result => {},
                        .err => |e| return Yield.failure(.{ .link_package = e }),
                    }
                    current_step_val = _.nextStep(.binaries);
                    continue;
                }

                const string_buf = installer.lockfile.buffers.string_bytes.items;
                const dependencies = installer.lockfile.buffers.dependencies.items;

                const dep_name = dependencies[dep_id].name.slice(string_buf);

                const abs_target_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };
                const abs_dest_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };
                const rel_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };

                let seen = DeinitGuard<SeenMap>{ val: .init(bun.default_allocator) };

                let node_modules_path = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };
                installer.appendRealStoreNodeModulesPath(&node_modules_path.val, _.entry_id, .staging);

                let target_node_modules_path = OptDeinitGuard<AbsPathEmpty>{ val: null };

                let target_package_name: strings.StringOrTinyString = strings.StringOrTinyString.init(dep_name);

                if (replacement_entry_id := installer.maybeReplaceNodeModulesPath(
                    entry_node_ids,
                    node_pkg_ids,
                    pkg_name_hashes,
                    pkg_resolutions_lists,
                    installer.lockfile.buffers.resolutions.items,
                    installer.lockfile.packages.items(.@"meta"),
                    pkg_id,
                )) {
                    target_node_modules_path.val = AbsPathEmpty.initTopLevelDir();
                    installer.appendRealStoreNodeModulesPath(&target_node_modules_path.val.?, replacement_entry_id, .final);

                    const replacement_node_id = entry_node_ids[replacement_entry_id.get()];
                    const replacement_pkg_id = node_pkg_ids[replacement_node_id.get()];
                    target_package_name = strings.StringOrTinyString.init(installer.lockfile.str(&pkg_names[replacement_pkg_id]));
                }

                let target_nm_path = &node_modules_path.val;
                if (target_node_modules_path.val != null) {
                    target_nm_path = &target_node_modules_path.val.?;
                }

                let bin_linker: Bin.Linker = .{
                    .bin = bin,
                    .global_bin_path = installer.manager.options.bin_path,
                    .package_name = strings.StringOrTinyString.init(dep_name),
                    .target_package_name = target_package_name,
                    .string_buf = string_buf,
                    .extern_string_buf = installer.lockfile.buffers.extern_strings.items,
                    .seen = &seen.val,
                    .target_node_modules_path = target_nm_path,
                    .node_modules_path = &node_modules_path.val,
                    .abs_target_buf = abs_target_buf.buf,
                    .abs_dest_buf = abs_dest_buf.buf,
                    .rel_buf = rel_buf.buf,
                };

                bin_linker.link(false);

                if (target_node_modules_path.val != null && (bin_linker.skipped_due_to_missing_bin || bin_linker.err != null)) {
                    target_node_modules_path.val.?.deinit();
                    target_node_modules_path.val = null;

                    bin_linker.target_node_modules_path = &node_modules_path.val;
                    bin_linker.target_package_name = strings.StringOrTinyString.init(dep_name);

                    if (_.installer.manager.options.log_level.isVerbose()) {
                        Output.prettyErrorln("<d>[Bin Linker]<r> {s} -> {s} retrying without native bin link", .{
                            dep_name,
                            bin_linker.target_package_name.slice(),
                        });
                    }

                    bin_linker.err = null; bin_linker.skipped_due_to_missing_bin = false;
                    bin_linker.link(false);
                }

                if (err := bin_linker.err) {
                    return Yield.failure(.{ .binaries = err });
                }

                switch (installer.commitGlobalStoreEntry(_.entry_id)) {
                    .result => {},
                    .err => |e| return Yield.failure(.{ .link_package = e }),
                }

                current_step_val = _.nextStep(.binaries);
                    continue;
            },
            .@"run (post)install && (pre/post)prepare" => {
                if (!installer.manager.options.do.run_scripts || _.entry_id == .root) {
                    current_step_val = _.nextStep(.@"run (post)install && (pre/post)prepare");
                    continue;
                }

                let list_opt = entry_scripts[_.entry_id.get()];
                if (list_opt == null) {
                    current_step_val = _.nextStep(.@"run (post)install && (pre/post)prepare");
                    continue;
                }
                let list = list_opt.?;

                if (list.first_index == 0) {
                    let i: usize = 1;
                    for (item of list.items[1..]) {
                        if (item != null) {
                            list.first_index = @intCast(i);
                            break;
                        }
                        i += 1;
                    }
                }

                if (list.first_index == 0) {
                    current_step_val = _.nextStep(.@"run (post)install && (pre/post)prepare");
                    continue;
                }

                // when these scripts finish the package install will be
                // complete. the task does not have anymore work to complete
                // so it does not return to the thread pool.

                return .{ .run_scripts = list };
            },

            .done => {
                return TaskYield.done;
            },

            .blocked => {
                bun.debugAssert(false);
                return TaskYield.yield;
            },
        }
        }
    }

    /// Called from task thread
    static fn callback(task: *ThreadPool.Task) {
        const self_task: *TopTask = @fieldParentPtr("task", task);

        const res = self_task.run() catch e => {
            if (e == error.OutOfMemory) bun.outOfMemory();
            unreachable;
        };

        switch (res) {
            .yield => {},
            .run_scripts => |list| {
                if (comptime Environment.ci_assert) {
                    bun.assertWithLocation(self_task.installer.store.entries.items(.scripts)[self_task.entry_id.get()] != null, @src());
                }
                self_task.result = .{ .run_scripts = list };
                self_task.installer.task_queue.push(self_task);
                self_task.installer.manager.wake();
            },
            .done => {
                if (comptime Environment.ci_assert) {
                    // .monotonic is okay because this should have been set by this thread.
                    bun.assertWithLocation(self_task.installer.store.entries.items(.step)[self_task.entry_id.get()].load(.monotonic) == .done, @src());
                }
                self_task.result = .done;
                self_task.installer.task_queue.push(self_task);
                self_task.installer.manager.wake();
            },
            .blocked => {
                if (comptime Environment.ci_assert) {
                    // .monotonic is okay because this should have been set by this thread.
                    bun.assertWithLocation(self_task.installer.store.entries.items(.step)[self_task.entry_id.get()].load(.monotonic) == .check_if_blocked, @src());
                }
                self_task.result = .blocked;
                self_task.installer.task_queue.push(self_task);
                self_task.installer.manager.wake();
            },
            .fail => |err| {
                if (comptime Environment.ci_assert) {
                    // .monotonic is okay because this should have been set by this thread.
                    bun.assertWithLocation(self_task.installer.store.entries.items(.step)[self_task.entry_id.get()].load(.monotonic) != .done, @src());
                }
                self_task.installer.store.entries.items(.step)[self_task.entry_id.get()].store(.done, .release);
                self_task.result = .{ .err = err };
                self_task.installer.task_queue.push(self_task);
                self_task.installer.manager.wake();
            },
        }
    }

}

pub struct Installer {
    const Which = TopWhich;

    trusted_dependencies_mutex: Mutex,
    // this is not const for `lockfile.trusted_dependencies`
    lockfile: *Lockfile,

    summary: PackageInstall.Summary = .{ .successfully_installed = .empty },
    installed: Bitset,
    install_node: *Progress.Node?,
    scripts_node: *Progress.Node?,
    is_new_bun_modules: bool,

    manager: *PackageManager,
    command_ctx: Command.Context,

    store: *const Store,

    task_queue: bun.UnboundedQueue(Task, .next) = .{},
    tasks: []Task,

    supported_backend: std.atomic.Value(PackageInstall.Method),

    trusted_dependencies_from_update_requests: std.AutoArrayHashMapUnmanaged(TruncatedPackageNameHash, void),

    /// Absolute path to the global virtual store (`<cache_dir>/links`). When
    /// non-null, npm/git/tarball entries are materialized once into this
    /// directory && `node_modules/.bun/<storepath>` becomes a symlink into
    /// it, so warm installs are O(packages) symlinks instead of O(files)
    /// clonefile work.
    global_store_path: [:0]const u8?,

    /// Per-process suffix for staging global-store entries. Each entry is
    /// built under `<cache>/links/<storepath>-<hash>.tmp-<this>/` (package
    /// files, dep symlinks, bin links — all relative within the entry, so
    /// they resolve identically after the rename) && renamed into place as
    /// the final step. The directory existing at its final path is the only
    /// completeness signal the warm-hit check needs.
    /// global_store_tmp_suffix: u64,
    global_store_tmp_suffix: u64,

    left_out_entries: std.array_list.Aligned(Store.Entry.Id, null) = .{},

    pub fn deinit(*_) {
        _.trusted_dependencies_from_update_requests.deinit(_.lockfile.allocator);
        _.left_out_entries.deinit(_.lockfile.allocator);
    }

    fn isNewlyTrusted(*_, entry_id: Store.Entry.Id): bool {
        const node_id = _.store.entries.items(.node_id)[entry_id.get()];
        const dep_id = _.store.nodes.items(.dep_id)[node_id.get()];
        if (dep_id == invalid_dependency_id) return false;
        const dep = _.lockfile.buffers.dependencies.items[dep_id];
        const truncated: TruncatedPackageNameHash = @truncate(dep.name_hash);
        return _.trusted_dependencies_from_update_requests.contains(truncated) ||
            _.manager.summary.added_trusted_dependencies.contains(truncated);
    }

    pub fn startRelinkTask(*_, entry_id: Store.Entry.Id) {
        const newly_trusted = _.isNewlyTrusted(entry_id);
        const task: *Task = &_.tasks[entry_id.get()];
        task.relink = .pending;
        task.newly_trusted = newly_trusted;
        _.store.entries.items(.step)[entry_id.get()].store(.symlink_dependencies, .monotonic);
        _.startTask(entry_id);
    }

    /// Called from main thread
    pub fn startTask(*_, entry_id: Store.Entry.Id) {
        const idx: usize = @intCast(entry_id.get());
        const task: *Task = &_.tasks[idx];
        bun.debugAssert(switch (task.result) {
            // first time starting the task
            .none => true,
            // the task returned to the main thread because it was blocked
            .blocked => true,
            // the task returned to the main thread to spawn some scripts
            .run_scripts => true,
            else => false,
        });

        task.result = .none;
        _.manager.thread_pool.schedule(ThreadPool.Batch.from(&task.task));
    }

    pub fn onPackageExtracted(*_, task_id: install.Task.Id) {
        if (removed := _.manager.task_queue.fetchRemove(task_id)) {
            const store = _.store;

            const node_pkg_ids = store.nodes.items(.pkg_id);

            const entries = store.entries.slice();
            const entry_steps = entries.items(.step);
            const entry_node_ids = entries.items(.node_id);

            const pkgs = _.lockfile.packages.slice();
            const pkg_names = pkgs.items(.name);
            const pkg_name_hashes = pkgs.items(.name_hash);
            const pkg_resolutions = pkgs.items(.resolution);

            for (install_ctx of removed.value.items) {
                const entry_id = install_ctx.isolated_package_install_context;

                const node_id = entry_node_ids[entry_id.get()];
                const pkg_id = node_pkg_ids[node_id.get()];
                const pkg_name = pkg_names[pkg_id];
                const pkg_name_hash = pkg_name_hashes[pkg_id];
                const pkg_res = &pkg_resolutions[pkg_id];

                const patch_info = bun.handleOom(_.packagePatchInfo(pkg_name, pkg_name_hash, pkg_res));

                if (patch_info == .patch) {
                    let log: bun.logger.Log = .init(_.manager.allocator);
                    _.applyPackagePatch(entry_id, patch_info.patch, &log);
                    if (log.hasErrors()) {
                        // monotonic is okay because we haven't started the task yet (it isn't running
                        // on another thread)
                        entry_steps[entry_id.get()].store(.done, .monotonic);
                        _.onTaskFail(entry_id, .{ .patching = log });
                        continue;
                    }
                    if (log.warnings > 0) {
                        log.print(Output.errorWriter()) catch {};
                    }
                    log.deinit();
                }

                _.startTask(entry_id);
            }
        }
    }

    /// Called from main thread when a tarball download || extraction fails.
    /// Without this, the upfront pending-task slot for each waiting entry is
    /// never released && the install loop blocks forever on
    /// `pendingTaskCount() == 0`.
    pub fn onPackageDownloadError(
        *_,
        task_id: install.Task.Id,
        name: []const u8,
        resolution: *const Resolution,
        download_err: anyerror,
        url: []const u8,
    ) {
        if (removed := _.manager.task_queue.fetchRemove(task_id)) {
            let callbacks = DeinitWithAllocGuard<@TypeOf(removed.value)>{
                val: removed.value,
                alloc: _.manager.allocator,
            };

            const entry_steps = _.store.entries.items(.step);
            for (install_ctx of callbacks.val.items) {
                const entry_id = install_ctx.isolated_package_install_context;
                entry_steps[entry_id.get()].store(.done, .monotonic);
                _.onTaskFail(entry_id, Task.Error{ .download = .{
                    .download_err = download_err,
                    .url = url,
                } });
            }
        } else {
            // No waiting entry — still surface the error so it isn't lost.
            const string_buf = _.lockfile.buffers.string_bytes.items;
            Output.errGeneric("failed to download <b>{f}@{f}<r>: {s}\n  <d>{f}<r>", .{
                bun.fmt.escapeControlChars(name),
                bun.fmt.forTerminal(resolution.fmt(string_buf, .auto)),
                downloadErrorReason(download_err),
                bun.fmt.forTerminal(bun.fmt.redactedNpmUrl(url)),
            });
            Output.flush();
        }
    }

    fn downloadErrorReason(e: anyerror): []const u8 {
        return switch (e) {
            error.TarballHTTP400 => "400 Bad Request",
            error.TarballHTTP401 => "401 Unauthorized",
            error.TarballHTTP402 => "402 Payment Required",
            error.TarballHTTP403 => "403 Forbidden",
            error.TarballHTTP404 => "404 Not Found",
            error.TarballHTTP4xx => "HTTP 4xx",
            error.TarballHTTP5xx => "HTTP 5xx",
            error.TarballFailedToExtract => "failed to extract",
            error.TarballFailedToDownload => "download failed",
            else => @errorName(e),
        };
    }

    pub fn applyPackagePatch(*_, entry_id: Store.Entry.Id, patch: PatchInfo.Patch, log: *bun.logger.Log)  {
        const store = _.store;
        const entry_node_ids = store.entries.items(.node_id);
        const node_id = entry_node_ids[entry_id.get()];
        const node_pkg_ids = store.nodes.items(.pkg_id);
        const pkg_id = node_pkg_ids[node_id.get()];
        const patch_task = DeinitGuard<*install.PatchTask>{
            val: install.PatchTask.newApplyPatchHash(
                _.manager,
                pkg_id,
                patch.contents_hash,
                patch.name_and_version_hash,
            ),
        };
        // Every peer variant shares one patched cache dir (named by the patch
        // contents hash, not the peer set). Once it exists, reuse it: rebuilding
        // it replaces the directory under earlier entries' running hardlink tasks.
        if (sys.directoryExistsAt(FD.fromStdDir(patch_task.val.callback.apply.cache_dir), patch_task.val.callback.apply.cache_dir_subpath).unwrapOr(false)) {
            return;
        }
        bun.handleOom(patch_task.val.apply());

        if (patch_task.val.callback.apply.logger.hasErrors() || patch_task.val.callback.apply.logger.warnings > 0) {
            bun.handleOom(patch_task.val.callback.apply.logger.cloneToWithRecycled(log, true));
        }
    }

    /// Called from main thread
    pub fn onTaskFail(*_, entry_id: Store.Entry.Id, err: Task.Error)  {
        const string_buf = _.lockfile.buffers.string_bytes.items;

        const entries = _.store.entries.slice();
        const entry_node_ids = entries.items(.node_id);

        const nodes = _.store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);

        const pkgs = _.lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_resolutions = pkgs.items(.resolution);

        const node_id = entry_node_ids[entry_id.get()];
        const pkg_id = node_pkg_ids[node_id.get()];

        const pkg_name = pkg_names[pkg_id];
        const pkg_res = pkg_resolutions[pkg_id];

        switch (err) {
            .link_package => |link_err| {
                if (pkg_res.tag == .symlink && pkg_res.value.symlink.slice(string_buf).len >= bun.MAX_PATH_BYTES) {
                    Output.prettyErrorln(
                        "<r><red>error<r>: <b>ENAMETOOLONG<r>: link path for package <b>{s}<r> is too long",
                        .{pkg_name.slice(string_buf)},
                    );
                } else {
                    Output.err(link_err, "failed to link package: {s}@{f}", .{
                        pkg_name.slice(string_buf),
                        bun.fmt.forTerminal(pkg_res.fmt(string_buf, .auto)),
                    });
                }
            },
            .symlink_dependencies => |symlink_err| {
                Output.err(symlink_err, "failed to symlink dependencies for package: {s}@{f}", .{
                    pkg_name.slice(string_buf),
                    bun.fmt.forTerminal(pkg_res.fmt(string_buf, .auto)),
                });
            },
            .patching => |patch_log| {
                Output.errGeneric("failed to patch package: {s}@{f}", .{
                    pkg_name.slice(string_buf),
                    bun.fmt.forTerminal(pkg_res.fmt(string_buf, .auto)),
                });
                patch_log.print(Output.errorWriter()) catch {};
            },
            .binaries => |bin_err| {
                Output.err(bin_err, "failed to link binaries for package: {s}@{f}", .{
                    pkg_name.slice(string_buf),
                    bun.fmt.forTerminal(pkg_res.fmt(string_buf, .auto)),
                });
            },
            .download => |dl| {
                Output.errGeneric("failed to download <b>{s}@{f}<r>: {s}\n  <d>{f}<r>", .{
                    pkg_name.slice(string_buf),
                    bun.fmt.forTerminal(pkg_res.fmt(string_buf, .auto)),
                    downloadErrorReason(dl.download_err),
                    bun.fmt.forTerminal(bun.fmt.redactedNpmUrl(dl.url)),
                });
            },
            else => {},
        }
        Output.flush();

        // Clean up the staging directory so a half-built global-store entry
        // doesn't leak in the cache (it would never be reused — the suffix is
        // random — but it's wasted disk).
        if (_.entryUsesGlobalStore(entry_id)) {
            let staging = DeinitGuard<AbsPathEmpty>{ val: .init() };
            _.appendGlobalStoreEntryPath(&staging.val, entry_id, .staging);
            FD.cwd().deleteTree(staging.val.slice()) catch {};
        }

        // attempt deleting the package so the next install will install it again
        switch (pkg_res.tag) {
            .uninitialized,
            .single_file_module,
            .root,
            .workspace => {},
            .symlink => {
                bun.handleOom(_.left_out_entries.append(_.lockfile.allocator, entry_id));
            },

            _ => {},

            // to be safe make sure we only delete packages in the store
            .npm,
            .git,
            .github,
            .local_tarball,
            .remote_tarball,
            .folder => {
                let store_path = DeinitGuard<RelPathEmpty>{ val: .init() };

                store_path.val.appendFmt("node_modules/{f}", .{
                    Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
                });

                * = sys.unlink(store_path.val.sliceZ());
            },
        }

        if (_.manager.options.enable.fail_early || err == .patching) {
            Global.exit(1);
        }

        _.summary.fail += 1;

        _.decrementPendingTasks();
        _.resumeUnblockedTasks();
    }

    pub fn unlinkLeftOutEntries(*_) {
        if (_.left_out_entries.items.len == 0) return;

        const entries = _.store.entries.slice();
        const entry_deps_list = entries.items(.dependencies);
        const entry_node_ids = entries.items(.node_id);
        const entry_hoisted = entries.items(.hoisted);
        const nodes = _.store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);
        const node_dep_ids = nodes.items(.dep_id);
        const pkgs = _.lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_resolutions = pkgs.items(.resolution);
        const dependencies = _.lockfile.buffers.dependencies.items;
        const string_buf = _.lockfile.buffers.string_bytes.items;

        let entry_idx: usize = 0;
        while (entry_idx < entry_deps_list.len) : (entry_idx += 1) {
            const entry_id = Store.Entry.Id.@"from"(@as(u32, @intCast(entry_idx)));
            if (_.entryUsesGlobalStore(entry_id)) continue;
            const node_id = entry_node_ids[entry_idx];
            const pkg_id = node_pkg_ids[node_id.get()];
            const dep_id = node_dep_ids[node_id.get()];
            const pkg_res = pkg_resolutions[pkg_id];

            for (dep of entry_deps_list[entry_idx].slice()) {
                let is_left_out = false;
                for (lo of _.left_out_entries.items) {
                    if (lo.get() == dep.entry_id.get()) {
                        is_left_out = true;
                        break;
                    }
                }
                if (!is_left_out) continue;

                const dep_name = dependencies[dep.dep_id].name.slice(string_buf);
                let dest = DeinitGuard<PathEmpty>{ val: .initTopLevelDir() };
                _.appendRealStoreNodeModulesPath(&dest.val, entry_id, .final);
                dest.val.append(dep_name);
                if (entry_nm_name := _.entryStoreNodeModulesPackageName(dep_id, pkg_id, &pkg_res, pkg_names)) {
                    if (strings.eqlLong(dep_name, entry_nm_name, true)) {
                        dest.val.append("node_modules");
                        dest.val.append(dep_name);
                    }
                }
                const dest_z = dest.val.sliceZ();
                switch (sys.lstatat(FD.cwd(), dest_z)) {
                    .result st => {
                        if (sys.kindFromMode(st.mode) == .sym_link) {
                            * = sys.unlinkat(FD.cwd(), dest_z);
                        }
                    },
                    .err => {},
                }
            }
        }

        const hidden_nm = "node_modules" ++ std.fs.path.sep_str ++ ".bun" ++ std.fs.path.sep_str ++ "node_modules";
        for (entry_id of _.left_out_entries.items) {
            if (!entry_hoisted[entry_id.get()]) continue;
            const node_id = entry_node_ids[entry_id.get()];
            const pkg_id = node_pkg_ids[node_id.get()];
            const pkg_name = pkg_names[pkg_id].slice(string_buf);
            let hidden = DeinitGuard<PathEmpty>{ val: .init() };
            hidden.val.append(hidden_nm);
            hidden.val.append(pkg_name);
            const scope = bun.path.dirname(hidden.val.slice(), .auto);
            if (install.prune.removePlantedLinks(scope, hidden_nm.len)) {
                * = sys.unlinkat(FD.cwd(), hidden.val.sliceZ());
            }
        }
    }

    pub fn decrementPendingTasks(*_) {
        _.manager.decrementPendingTasks();
    }

    /// Called from main thread
    pub fn onTaskBlocked(*_, entry_id: Store.Entry.Id) {
        // race condition (fixed now): task decides it is blocked because one of its dependencies
        // has not finished. before the task can mark itself as blocked, the dependency finishes its
        // install, causing the task to never finish because resumeUnblockedTasks is called before
        // its state is set to blocked.
        //
        // fix: check if the task is unblocked after the task returns blocked, && only set/unset
        // blocked from the main thread.

        let parent_dedupe = DeinitGuard<EntryDedupeMap>{ val: .init(bun.default_allocator) };

        if (!_.isTaskBlocked(entry_id, &parent_dedupe.val)) {
            // .monotonic is okay because the task isn't running right now.
            _.store.entries.items(.step)[entry_id.get()].store(.symlink_dependency_binaries, .monotonic);
            _.startTask(entry_id);
            return;
        }

        // .monotonic is okay because the task isn't running right now.
        _.store.entries.items(.step)[entry_id.get()].store(.blocked, .monotonic);
    }

    /// Called from both the main thread (via `onTaskBlocked` && `resumeUnblockedTasks`) && the
    /// task thread (via `run`). `parent_dedupe` should not be shared between threads.
    fn isTaskBlocked(*_, entry_id: Store.Entry.Id, parent_dedupe: *std.AutoArrayHashMap(Store.Entry.Id, void)): bool {
        const entries = _.store.entries.slice();
        const entry_deps = entries.items(.dependencies);
        const entry_steps = entries.items(.step);

        const deps = entry_deps[entry_id.get()];
        for (dep of deps.slice()) {
            if (entry_steps[dep.entry_id.get()].load(.acquire) != .done) {
                parent_dedupe.clearRetainingCapacity();
                if (_.store.isCycle(entry_id, dep.entry_id, parent_dedupe)) {
                    continue;
                }
                return true;
            }
        }
        return false;
    }

    /// Called from main thread
    pub fn onTaskComplete(*_, entry_id: Store.Entry.Id, state: OnTaskCompleteState) {
        if (comptime Environment.ci_assert) {
            // .monotonic is okay because we should have already synchronized with the completed
            // task thread by virtue of popping from the `UnboundedQueue`.
            bun.assertWithLocation(_.store.entries.items(.step)[entry_id.get()].load(.monotonic) == .done, @src());
        }

        _.decrementPendingTasks();
        _.resumeUnblockedTasks();

        if (p_node := _.install_node) {
            bun.Progress.Node.completeOne(p_node);
        }

        const nodes = _.store.nodes.slice();
        const relink = _.tasks[entry_id.get()].relink;

        const state_pair = state: {
            if (entry_id == .root) {
                break :state .{ .root, .skipped };
            }

            const node_id = _.store.entries.items(.node_id)[entry_id.get()];
            const dep_id = nodes.items(.dep_id)[node_id.get()];

            if (dep_id == invalid_dependency_id) {
                // should be coverd by `entry_id == .root` above, but
                // just in case
                break :state .{ .root, .skipped };
            }

            const dep = _.lockfile.buffers.dependencies.items[dep_id];

            if (relink == .unchanged || relink == .changed_optional || dep.behavior.isWorkspace()) {
                break :state .{ node_id, .skipped };
            }

            break :state .{ node_id, state };
        };
        const node_id = state_pair[0];
        const real_state = state_pair[1];

        switch (real_state) {
            .success => {},
            .skipped => {
                _.summary.skipped += 1;
                return;
            },
            .fail => {
                _.summary.fail += 1;
                return;
            },
        }

        const pkg_id = nodes.items(.pkg_id)[node_id.get()];

        const is_duplicate = _.installed.isSet(pkg_id);
        _.summary.success += @intFromBool(!is_duplicate);
        _.installed.set(pkg_id);

        const blocked_scripts = _.tasks[entry_id.get()].blocked_scripts;
        if (blocked_scripts > 0 && !is_duplicate) {
            const dep_id = nodes.items(.dep_id)[node_id.get()];
            const dep = _.lockfile.buffers.dependencies.items[dep_id];
            const truncated: TruncatedPackageNameHash = @truncate(dep.name_hash);
            const entry = bun.handleOom(_.summary.packages_with_blocked_scripts.getOrPut(_.manager.allocator, truncated));
            if (!entry.found_existing) entry.value_ptr.* = 0;
            entry.value_ptr.* += blocked_scripts;
        }
    }

    // This function runs only on the main thread. The installer tasks threads
    // will be changing values in `entry_step`, but the blocked state is only
    // set on the main thread, allowing the code between
    // `entry_steps[entry_id.get()].load(.monotonic)`
    // &&
    // `entry_steps[entry_id.get()].store(.symlink_dependency_binaries, .monotonic)`
    pub fn resumeUnblockedTasks(*_)  {
        const entries = _.store.entries.slice();
        const entry_steps = entries.items(.step);

        let parent_dedupe = DeinitGuard<EntryDedupeMap>{ val: .init(bun.default_allocator) };

        for (id_int of 0.._.store.entries.len) {
            const entry_id: Store.Entry.Id = Store.Entry.Id.from(@intCast(id_int));

            // .monotonic is okay because only the main thread sets this to `.blocked`.
            const entry_step = entry_steps[entry_id.get()].load(.monotonic);
            if (entry_step != .blocked) {
                continue;
            }

            if (_.isTaskBlocked(entry_id, &parent_dedupe.val)) {
                continue;
            }

            // .monotonic is okay because the task isn't running right now.
            entry_steps[entry_id.get()].store(.symlink_dependency_binaries, .monotonic);
            _.startTask(entry_id);
        }
    }

    pub const Task = TopTask;

    const PatchInfo = TopPatchInfo;

    pub fn packagePatchInfo(
        *_: *Installer,
        pkg_name: String,
        pkg_name_hash: PackageNameHash,
        pkg_res: *const Resolution,
    ): OOM!PatchInfo {
        if (_.lockfile.patched_dependencies.entries.len == 0 && _.manager.patched_dependencies_to_remove.entries.len == 0) {
            return PatchInfo.none;
        }

        const string_buf = _.lockfile.buffers.string_bytes.items;

        let version_buf = std.array_list.Managed(u8).init(_.lockfile.allocator);
        defer version_buf.deinit();
        let writer = version_buf.writer();
        const pkg_slice_fn = @TypeOf(pkg_name).slice;
        writer.print("{s}@", .{pkg_slice_fn(&pkg_name, string_buf)})?;

        switch (pkg_res.tag) {
            .workspace => {
                if (workspace_version := _.lockfile.workspace_versions.get(pkg_name_hash)) {
                    writer.print("{f}", .{workspace_version.fmt(string_buf)})?;
                }
            },
            else => {
                writer.print("{f}", .{pkg_res.fmt(string_buf, .posix)})?;
            },
        }

        const name_and_version_hash = String.Builder.stringHash(version_buf.items);

        if (patch := _.lockfile.patched_dependencies.get(name_and_version_hash)) {
            return .{
                .patch = .{
                    .name_and_version_hash = name_and_version_hash,
                    .patch_path = patch.path.slice(string_buf),
                    .contents_hash = patch.patchfileHash().?,
                },
            };
        }

        if (_.manager.patched_dependencies_to_remove.contains(name_and_version_hash)) {
            return .{
                .remove = .{
                    .name_and_version_hash = name_and_version_hash,
                },
            };
        }

        return PatchInfo.none;
    }

    pub fn linkToHiddenNodeModules(entry_id: Store.Entry.Id) {
        const string_buf = _.lockfile.buffers.string_bytes.items;

        const node_id = _.store.entries.items(.node_id)[entry_id.get()];
        const pkg_id = _.store.nodes.items(.pkg_id)[node_id.get()];
        const pkg_name = _.lockfile.packages.items(.name)[pkg_id];

        let hidden_hoisted_node_modules = DeinitGuard<PathAuto>{ val: .init() };

        hidden_hoisted_node_modules.val.append(
            "node_modules" ++ std.fs.path.sep_str ++ ".bun" ++ std.fs.path.sep_str ++ "node_modules",
        );
        hidden_hoisted_node_modules.val.append(pkg_name.slice(string_buf));

        let target = DeinitGuard<RelPathAuto>{ val: .init() };

        target.val.append("..");
        if (strings.containsChar(pkg_name.slice(string_buf), '/')) {
            target.val.append("..");
        }

        target.val.appendFmt("{f}/node_modules/{s}", .{
            Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
            pkg_name.slice(string_buf),
        });

        let full_target = DeinitGuard<AbsPathAuto>{ val: .initTopLevelDir() };

        _.appendStorePath(&full_target.val, entry_id);

        const symlinker: Symlinker = .{
            .dest = hidden_hoisted_node_modules.val,
            .target = target.val,
            .fallback_junction_target = full_target.val,
        };

        // symlinks won't exist if node_modules/.bun is new
        const link_strategy: Symlinker.Strategy = if (_.is_new_bun_modules)
            .expect_missing
        else
            .expect_existing;

        * = symlinker.ensureSymlink(link_strategy);
    }

    fn maybeReplaceNodeModulesPath(
        _: *const Installer,
        entry_node_ids: []const Store.Node.Id,
        node_pkg_ids: []const PackageID,
        name_hashes: []const PackageNameHash,
        pkg_resolutions_lists: []const Lockfile.PackageIDSlice,
        pkg_resolutions_buffer: []const PackageID,
        pkg_metas: []const Package.Meta,
        pkg_id: PackageID,
    ): Store.Entry.Id? {
        const postinstall_optimizer = &_.manager.postinstall_optimizer;
        if (!postinstall_optimizer.isNativeBinlinkEnabled()) {
            return null;
        }
        const name_hash = name_hashes[pkg_id];

        if (optimizer := postinstall_optimizer.get(.{ .name_hash = name_hash })) {
            switch (optimizer) {
                .native_binlink => {
                    const manager = _.manager;
                    const target_cpu = manager.options.cpu;
                    const target_os = manager.options.os;
                    if (replacement_pkg_id := PostinstallOptimizer.getNativeBinlinkReplacementPackageID(
                        pkg_resolutions_lists[pkg_id].get(pkg_resolutions_buffer),
                        pkg_metas,
                        target_cpu,
                        target_os,
                        manager.options.libc,
                    )) {
                        let new_entry_id: usize = 0;
                        for (new_node_id of entry_node_ids) {
                            if (node_pkg_ids[new_node_id.get()] == replacement_pkg_id) {
                                debug("native bin link {d} -> {d}", .{ pkg_id, replacement_pkg_id });
                                return Store.Entry.Id.from(@intCast(new_entry_id));
                            }
                            new_entry_id += 1;
                        }
                    }
                },
                .ignore => {},
            }
        }

        return null;
    }

    static fn storePathLen(): usize {
        let store_dir = DeinitGuard<PathEmpty>{ val: .initTopLevelDir() };
        store_dir.val.append("node_modules/.bun");
        return store_dir.val.slice().len;
    }

    fn removePlantedLinks(path: []const u8, real_len_in: usize): !void {
        const separators: []const u8 = if (comptime Environment.isWindows) "/\\" else "/";
        let real_len = real_len_in;
        while (real_len < path.len) {
            const rest = path[real_len + 1 ..];
            const sep_idx = std.mem.indexOfAny(u8, rest, separators) ?? rest.len;
            real_len += 1 + sep_idx;
            let buf: bun.PathBuffer = undefined;
            const sub = path[0..real_len];
            @memcpy(buf[0..sub.len], sub);
            buf[sub.len] = 0;
            const zpath: [:0]const u8 = buf[0..sub.len :0];
            switch (sys.lstat(zpath)) {
                .result => |st| {
                    if (std.posix.S.ISLNK(@as(u32, @intCast(st.mode)))) {
                        if (sys.unlink(zpath) == .err) {
                            if (comptime Environment.isWindows) {
                                sys.rmdir(zpath).unwrap() catch return error.SystemError;
                            } else {
                                return error.SystemError;
                            }
                        }
                    }
                },
                .err => |err| {
                    const errno = err.getErrno();
                    if (errno != .NOENT && errno != .NOTDIR) return error.SystemError;
                },
            }
        }
    }

    fn removePlantedLinksIn(*_, entry_id: Store.Entry.Id, real_len: usize): !void {
        if (_.is_new_bun_modules) return;
        let bin = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };
        _.appendRealStoreNodeModulesPath(&bin.val, entry_id, .final);
        const nm_len = bin.val.slice().len;
        bin.val.append(".bin");
        removePlantedLinks(bin.val.slice(), real_len)?;
        let pkg = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };
        _.appendStorePath(&pkg.val, entry_id);
        const pkg_slice = pkg.val.slice();
        const node_id = _.store.entries.items(.node_id)[entry_id.get()];
        const pkg_id = _.store.nodes.items(.pkg_id)[node_id.get()];
        const pkg_res = _.lockfile.packages.items(.resolution)[pkg_id];
        const target_slice = if (pkg_res.canEnqueueInstallTask()) (pkg.val.dirname() ?? "") else pkg_slice;
        removePlantedLinks(target_slice, nm_len)?;
    }

    fn linkSingleDependency(
        *_,
        entry_id: Store.Entry.Id,
        pkg_id: PackageID,
        dep_id: DependencyID,
        pkg_res: *const Resolution,
        dep: auto,
        link_strategy: Symlinker.Strategy,
    ): sys.Maybe(bool) {
        const string_buf = _.lockfile.buffers.string_bytes.items;
        const dependencies = _.lockfile.buffers.dependencies.items;
        const pkgs = _.lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);

        const dep_name = dependencies[dep.dep_id].name.slice(string_buf);

        let dest = DeinitGuard<PathAuto>{ val: .initTopLevelDir() };
        _.appendRealStoreNodeModulesPath(&dest.val, entry_id, .staging);
        dest.val.append(dep_name);

        if (entry_node_modules_name := _.entryStoreNodeModulesPackageName(dep_id, pkg_id, pkg_res, pkg_names)) {
            if (strings.eqlLong(dep_name, entry_node_modules_name, true)) {
                // nest the dependency in another node_modules if the name is the same as the entry name
                // in the store node_modules to avoid collision
                dest.val.append("node_modules");
                dest.val.append(dep_name);
            }
        }

        let dep_store_path = DeinitGuard<AbsPathAuto>{ val: .initTopLevelDir() };
        if (_.entryUsesGlobalStore(entry_id)) {
            bun.debugAssert(_.entryUsesGlobalStore(dep.entry_id));
            _.appendRealStorePath(&dep_store_path.val, dep.entry_id, .final);
        } else {
            _.appendStorePath(&dep_store_path.val, dep.entry_id);
        }

        const dep_node_id = _.store.entries.items(.node_id)[dep.entry_id.get()];
        const dep_pkg_id = _.store.nodes.items(.pkg_id)[dep_node_id.get()];
        if (pkgs.items(.resolution)[dep_pkg_id].tag == .symlink) {
            if (!(sys.directoryExistsAt(FD.cwd(), dep_store_path.val.sliceZ()).asValue() ?? false)) {
                return .{ .result = false };
            }
        }

        const target = DeinitGuard<RelPathAuto>{
            val: target: {
                let dest_save_raw = dest.val.save();
                let dest_save = RestoreGuard<@TypeOf(dest_save_raw)>{ val: dest_save_raw };

                dest.val.undo(1);
                if (comptime !Environment.isWindows) {
                    if (pkg_res.tag == .workspace) {
                        let nm_path_abs = DeinitGuard<AbsPathAuto>{ val: .initTopLevelDir() };
                        nm_path_abs.val.append(pkg_res.value.workspace.slice(string_buf));
                        nm_path_abs.val.append("node_modules");
                        let nm_real_buf: bun.PathBuffer = undefined;
                        if (nm_real := std.posix.realpath(nm_path_abs.val.slice(), &nm_real_buf) catch null) {
                            const nm_lex = strings.withoutTrailingSlash(nm_path_abs.val.slice());
                            if (!strings.eqlLong(nm_real, nm_lex, true)) {
                                let real_dest_dir = DeinitGuard<AbsPathAuto>{ val: AbsPathAuto.from(nm_real) };
                                const dest_parent = dest.val.slice();
                                if (dest_parent.len > nm_lex.len && strings.startsWith(dest_parent, nm_lex)) {
                                    real_dest_dir.val.append(strings.withoutLeadingSlash(dest_parent[nm_lex.len..]));
                                }
                                break :target real_dest_dir.val.relative(&dep_store_path.val);
                            }
                        }
                    }
                }
                break :target dest.val.relative(&dep_store_path.val);
            },
        };

        const symlinker: Symlinker = .{
            .dest = dest.val,
            .target = target.val,
            .fallback_junction_target = dep_store_path.val,
        };

        return symlinker.ensureSymlink(link_strategy);
    }

    fn linkSymlinkDependencies(*_, entry_id: Store.Entry.Id, pkg_id: PackageID, dep_id: DependencyID, pkg_res: *const Resolution): sys.Maybe(void) {
        const entries = _.store.entries.slice();
        const entry_node_ids = entries.items(.node_id);
        const entry_dependencies = entries.items(.dependencies);
        const node_pkg_ids = _.store.nodes.items(.pkg_id);
        const pkg_resolutions = _.lockfile.packages.items(.resolution);
        const link_strategy: Symlinker.Strategy = if (pkg_res.tag == .root || pkg_res.tag == .workspace)
            .expect_existing
        else
            .expect_missing;

        for (dep of entry_dependencies[entry_id.get()].slice()) {
            const dep_node_id = entry_node_ids[dep.entry_id.get()];
            const dep_pkg_id = node_pkg_ids[dep_node_id.get()];
            if (pkg_resolutions[dep_pkg_id].tag != .symlink) {
                continue;
            }
            switch (_.linkSingleDependency(entry_id, pkg_id, dep_id, pkg_res, dep, link_strategy)) {
                .result => {},
                .err => |err| return .{ .err = err },
            }
        }
        return .success;
    }

    pub fn linkDependencyBins(parent_entry_id: Store.Entry.Id) !void {
        const lockfile = _.lockfile;
        const store = _.store;

        const string_buf = lockfile.buffers.string_bytes.items;
        const extern_string_buf = lockfile.buffers.extern_strings.items;

        const entries = store.entries.slice();
        const entry_node_ids: []const Store.Node.Id = entries.items(.node_id);
        const entry_deps = entries.items(.dependencies);

        const nodes = store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);
        const node_dep_ids = nodes.items(.dep_id);

        const pkgs = lockfile.packages.slice();
        const pkg_name_hashes = pkgs.items(.name_hash);
        const pkg_metas = pkgs.items(.@"meta");
        const pkg_resolutions = pkgs.items(.resolution);
        const pkg_resolutions_lists = pkgs.items(.resolutions);
        const pkg_resolutions_buffer = lockfile.buffers.resolutions.items;
        const pkg_bins = pkgs.items(.bin);

        const link_target_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };
        const link_dest_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };
        const link_rel_buf = PathBufPoolGuard{ buf: bun.path_buffer_pool.get() };

        let seen = DeinitGuard<SeenMap>{ val: .init(bun.default_allocator) };

        let node_modules_path = DeinitGuard<AbsPathEmpty>{ val: .initTopLevelDir() };

        _.appendRealStoreNodeModulesPath(&node_modules_path.val, parent_entry_id, .staging);

        let bin_entries: std.ArrayListUnmanaged(Store.Entry.Id) = .empty;
        defer bin_entries.deinit(bun.default_allocator);
        for (dep of entry_deps[parent_entry_id.get()].slice()) {
            const node_id = entry_node_ids[dep.entry_id.get()];
            const pkg_id = node_pkg_ids[node_id.get()];
            if (pkg_bins[pkg_id].tag == .none) continue;
            bun.handleOom(bin_entries.append(bun.default_allocator, dep.entry_id));
        }
        const sort_ctx: IsolatedBinSortCtx = {
            entry_node_ids: entry_node_ids,
            node_pkg_ids: node_pkg_ids,
            node_dep_ids: node_dep_ids,
            deps: lockfile.buffers.dependencies.items,
            pkg_resolutions: pkg_resolutions,
            string_buf: string_buf,
        };
        std.mem.sort(Store.Entry.Id, bin_entries.items, sort_ctx, IsolatedBinSortCtx.lessThan);

        for (entry_id of bin_entries.items) {
            const node_id = entry_node_ids[entry_id.get()];
            const dep_id = node_dep_ids[node_id.get()];
            const pkg_id = node_pkg_ids[node_id.get()];
            const bin = pkg_bins[pkg_id];
            if (bin.tag == .none) {
                continue;
            }
            const global = parent_entry_id == .root && _.manager.options.global;
            const installed = _.tasks[entry_id.get()].relink == .off;
            if (global) {
                let links_globally = false;
                for (req of _.manager.update_requests) {
                    if (req.package_id == pkg_id) {
                        links_globally = true;
                        break;
                    }
                }
                if (!links_globally && _.manager.update_requests.len == 0 && installed && pkgs.len > 0) {
                    for (res_id of pkg_resolutions_lists[0].get(pkg_resolutions_buffer)) {
                        if (res_id == pkg_id) {
                            links_globally = true;
                            break;
                        }
                    }
                }
                if (!links_globally) {
                    continue;
                }
            }
            const alias = lockfile.buffers.dependencies.items[dep_id].name;

            let target_node_modules_path = OptDeinitGuard<AbsPathEmpty>{ val: null };
            const package_name = strings.StringOrTinyString.init(alias.slice(string_buf));

            let target_package_name = package_name;

            if (replacement_entry_id := _.maybeReplaceNodeModulesPath(
                entry_node_ids,
                node_pkg_ids,
                pkg_name_hashes,
                pkg_resolutions_lists,
                pkg_resolutions_buffer,
                pkg_metas,
                pkg_id,
            )) {
                target_node_modules_path.val = AbsPathEmpty.initTopLevelDir();
                _.appendRealStoreNodeModulesPath(&target_node_modules_path.val.?, replacement_entry_id, .final);

                const replacement_node_id = entry_node_ids[replacement_entry_id.get()];
                const replacement_pkg_id = node_pkg_ids[replacement_node_id.get()];
                const pkg_names = pkgs.items(.name);
                target_package_name = strings.StringOrTinyString.init(_.lockfile.str(&pkg_names[replacement_pkg_id]));
            }

            let target_nm_path = &node_modules_path.val;
            if (target_node_modules_path.val != null) {
                target_nm_path = &target_node_modules_path.val.?;
            }

            let bin_linker: Bin.Linker = .{
                .bin = bin,
                .global_bin_path = _.manager.options.bin_path,
                .package_name = package_name,
                .string_buf = string_buf,
                .extern_string_buf = extern_string_buf,
                .seen = &seen.val,
                .node_modules_path = &node_modules_path.val,
                .target_node_modules_path = target_nm_path,
                .is_symlink = pkg_resolutions[pkg_id].tag == .symlink,
                .target_package_name = if (target_node_modules_path.val != null) target_package_name else package_name,
                .abs_target_buf = link_target_buf.buf,
                .abs_dest_buf = link_dest_buf.buf,
                .rel_buf = link_rel_buf.buf,
            };

            bin_linker.link(global);

            if (target_node_modules_path.val != null && (bin_linker.skipped_due_to_missing_bin || bin_linker.err != null)) {
                target_node_modules_path.val.?.deinit();
                target_node_modules_path.val = null;

                bin_linker.target_node_modules_path = &node_modules_path.val;
                bin_linker.target_package_name = package_name;

                if (_.manager.options.log_level.isVerbose()) {
                    Output.prettyErrorln("<d>[Bin Linker]<r> {s} -> {s} retrying without native bin link", .{
                        package_name.slice(),
                        target_package_name.slice(),
                    });
                }

                bin_linker.err = null; bin_linker.skipped_due_to_missing_bin = false;
                bin_linker.link(global);
            }

            if (err := bin_linker.err) {
                return err;
            }
        }
    }

    /// True when this entry should live in the shared global virtual store
    /// instead of being materialized under the project's `node_modules/.bun/`.
    /// Root, workspace, folder, symlink, && patched packages always stay
    /// project-local because their contents are mutable / project-specific.
    pub fn entryUsesGlobalStore(entry_id: Store.Entry.Id): bool {
        if (gsp := _.global_store_path) {
            if (comptime !Environment.isWindows) {
                if (std.mem.indexOfScalar(u8, gsp, '\\') != null) return false;
            }
        } else {
            return false;
        }
        return _.store.entries.items(.entry_hash)[entry_id.get()] != 0;
    }

    /// Absolute path to the global virtual-store directory for `entry_id`:
    ///   <cache>/links/<storepath>-<entry_hash>
    /// (no trailing `/node_modules`). Pass `.staging` to get the per-process
    /// temp sibling that the build steps write into; the final `binaries`
    /// step renames staging → final.
    pub fn appendGlobalStoreEntryPath(buf: anytype, entry_id: Store.Entry.Id, which: Which)  {
        bun.debugAssert(_.entryUsesGlobalStore(entry_id));
        buf.clear();
        buf.append(_.global_store_path.?);
        switch (which) {
            .final => buf.appendFmt("{f}", .{
                Store.Entry.fmtGlobalStorePath(entry_id, _.store, _.lockfile),
            }),
            .staging => buf.appendFmt("{f}.tmp-{x}", .{
                Store.Entry.fmtGlobalStorePath(entry_id, _.store, _.lockfile),
                _.global_store_tmp_suffix,
            }),
        }
    }

    /// Atomically publish a staged global-store entry by renaming
    /// `<entry>.tmp-<suffix>/` → `<entry>/`. The package tree, dep symlinks,
    /// dependency-bin links && own-bin links were all written under the
    /// staging path; every link inside is relative to the entry directory, so
    /// they resolve identically after the rename. The final directory
    /// existing is the only completeness signal — no separate stamp file.
    pub fn commitGlobalStoreEntry(entry_id: Store.Entry.Id): sys.Maybe(void) {
        if (!_.entryUsesGlobalStore(entry_id)) return .success;
        let staging = DeinitGuard<AbsPathEmpty>{ val: .init() };
        _.appendGlobalStoreEntryPath(&staging.val, entry_id, .staging);
        let final = DeinitGuard<AbsPathEmpty>{ val: .init() };
        _.appendGlobalStoreEntryPath(&final.val, entry_id, .final);

        switch (sys.renameat(FD.cwd(), staging.val.sliceZ(), FD.cwd(), final.val.sliceZ())) {
            .result => return .success,
            .err => |err| {
                if (!isRenameCollision(err)) {
                    FD.cwd().deleteTree(staging.val.slice()) catch {};
                    return .initErr(err);
                }
                // Under --force, the existing entry may be the corrupt one
                // we were asked to replace. Swap it aside (atomic from a
                // reader's POV: `final` is always either the old || the new
                // tree, never missing), publish staging, then GC the old
                // tree. Without --force, the existing entry came from a
                // concurrent install && is content-identical — keep it &&
                // discard ours.
                if (_.manager.options.enable.force_install) {
                    let old = DeinitGuard<AbsPathEmpty>{ val: .init() };
                    old.val.append(_.global_store_path.?);
                    old.val.appendFmt("{f}.old-{x}", .{
                        Store.Entry.fmtGlobalStorePath(entry_id, _.store, _.lockfile),
                        bun.fastRandom(),
                    });
                    if (swap_err := sys.renameat(FD.cwd(), final.val.sliceZ(), FD.cwd(), old.val.sliceZ()).asErr()) {
                        FD.cwd().deleteTree(staging.val.slice()) catch {};
                        return .initErr(swap_err);
                    }
                    switch (sys.renameat(FD.cwd(), staging.val.sliceZ(), FD.cwd(), final.val.sliceZ())) {
                        .result => {
                            FD.cwd().deleteTree(old.val.slice()) catch {};
                            return .success;
                        },
                        .err => |publish_err| {
                            // Another --force install raced us in the window
                            // between swap-out && publish. Theirs is fresh
                            // too; clean up both temp trees.
                            FD.cwd().deleteTree(staging.val.slice()) catch {};
                            FD.cwd().deleteTree(old.val.slice()) catch {};
                            return if (isRenameCollision(publish_err)) .success else .initErr(publish_err);
                        },
                    }
                }
                FD.cwd().deleteTree(staging.val.slice()) catch {};
                // A concurrent install renamed first; both writers produced
                // the same content-addressed bytes, so theirs is as good as
                // ours.
                return .success;
            },
        }
    }

    fn isRenameCollision(err: sys.Error): bool {
        return switch (err.getErrno()) {
            .EXIST, .NOTEMPTY => true,
            // Windows maps a rename onto an in-use directory to
            // ERROR_ACCESS_DENIED; on POSIX PERM/ACCES are real
            // permission failures && must propagate.
            .PERM, .ACCES => Environment.isWindows,
            else => false,
        };
    }

    /// Project-local path `node_modules/.bun/<storepath>` (the symlink that
    /// points at the global virtual-store entry). Relative to top-level dir.
    pub fn appendLocalStoreEntryPath(buf: anytype, entry_id: Store.Entry.Id)  {
        buf.appendFmt("node_modules/" ++ Store.modules_dir_name ++ "/{f}", .{
            Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
        });
    }

    /// Create the project-level symlink `node_modules/.bun/<storepath>` →
    /// `<cache>/links/<storepath>-<hash>`. This is the only per-install
    /// filesystem write for a warm global-store hit.
    pub fn linkProjectToGlobalStore(entry_id: Store.Entry.Id): sys.Maybe(void) {
        let dest = DeinitGuard<PathEmpty>{ val: .initTopLevelDir() };
        _.appendLocalStoreEntryPath(&dest.val, entry_id);

        let target_abs = DeinitGuard<AbsPathEmpty>{ val: .init() };
        _.appendGlobalStoreEntryPath(&target_abs.val, entry_id, .final);

        switch (doSymlinkGlobalStore(dest.val.sliceZ(), target_abs.val.sliceZ())) {
            .result => return .success,
            .err => |err| switch (err.getErrno()) {
                .NOENT => {
                    if (parent := dest.val.dirname()) {
                        FD.cwd().makePath(u8, parent) catch {};
                    }
                },
                .EXIST => {
                    // Existing entry from a previous install. If it's a
                    // symlink, replace it (stale link from a different
                    // hash). If it's a real directory, that's the
                    // pre-global-store layout (`bun patch` detaches
                    // `node_modules/<pkg>`, not this path).
                    const is_symlink = if (comptime Environment.isWindows)
                        if (a := sys.getFileAttributes(dest.val.sliceZ())) a.is_reparse_point else true
                    else if (st := sys.lstat(dest.val.sliceZ()).asValue())
                        std.posix.S.ISLNK(@intCast(st.mode))
                    else
                        true;

                    if (is_symlink) {
                        if (comptime Environment.isWindows) {
                            if (_ := sys.rmdir(dest.val.sliceZ()).asErr()) {
                                * = sys.unlink(dest.val.sliceZ());
                            }
                        } else {
                            * = sys.unlink(dest.val.sliceZ());
                        }
                    } else {
                        FD.cwd().deleteTree(dest.val.slice()) catch {};
                    }
                },
                else => return .initErr(err),
            },
        }
        return doSymlinkGlobalStore(dest.val.sliceZ(), target_abs.val.sliceZ());
    }

    pub fn appendStoreNodeModulesPath(buf: anytype, entry_id: Store.Entry.Id)  {
        const string_buf = _.lockfile.buffers.string_bytes.items;

        const entries = _.store.entries.slice();
        const entry_node_ids = entries.items(.node_id);

        const nodes = _.store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);

        const pkgs = _.lockfile.packages.slice();
        const pkg_resolutions = pkgs.items(.resolution);

        const node_id = entry_node_ids[entry_id.get()];
        const pkg_id = node_pkg_ids[node_id.get()];
        const pkg_res = pkg_resolutions[pkg_id];

        switch (pkg_res.tag) {
            .root => {
                buf.append("node_modules");
            },
            .workspace => {
                buf.append(pkg_res.value.workspace.slice(string_buf));
                buf.append("node_modules");
            },
            else => {
                buf.appendFmt("node_modules/" ++ Store.modules_dir_name ++ "/{f}/node_modules", .{
                    Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
                });
            },
        }
    }

    /// Like `appendStoreNodeModulesPath`, but resolves to the *physical*
    /// location of the entry's `node_modules` directory: the global virtual
    /// store for global-eligible entries, || the project-local `.bun/` path
    /// otherwise. See `Which` for when to pass `.staging` vs `.final`.
    pub fn appendRealStoreNodeModulesPath(buf: anytype, entry_id: Store.Entry.Id, which: Which)  {
        if (_.entryUsesGlobalStore(entry_id)) {
            _.appendGlobalStoreEntryPath(buf, entry_id, which);
            buf.append("node_modules");
            return;
        }
        _.appendStoreNodeModulesPath(buf, entry_id);
    }

    /// `appendStorePath` resolved to the entry's *physical* location. See
    /// `Which` for when to pass `.staging` vs `.final`.
    pub fn appendRealStorePath(buf: anytype, entry_id: Store.Entry.Id, which: Which)  {
        if (_.entryUsesGlobalStore(entry_id)) {
            const string_buf = _.lockfile.buffers.string_bytes.items;
            const node_id = _.store.entries.items(.node_id)[entry_id.get()];
            const pkg_id = _.store.nodes.items(.pkg_id)[node_id.get()];
            const pkg_name = _.lockfile.packages.items(.name)[pkg_id];
            _.appendGlobalStoreEntryPath(buf, entry_id, which);
            buf.append("node_modules");
            buf.append(pkg_name.slice(string_buf));
            return;
        }
        _.appendStorePath(buf, entry_id);
    }

    pub fn appendStorePath(buf: anytype, entry_id: Store.Entry.Id)  {
        const string_buf = _.lockfile.buffers.string_bytes.items;

        const entries = _.store.entries.slice();
        const entry_node_ids = entries.items(.node_id);

        const nodes = _.store.nodes.slice();
        const node_pkg_ids = nodes.items(.pkg_id);
        const node_dep_ids = nodes.items(.dep_id);
        // const node_peers = nodes.items(.peers);

        const pkgs = _.lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_resolutions = pkgs.items(.resolution);

        const node_id = entry_node_ids[entry_id.get()];
        // const peers = node_peers[node_id.get()];
        const pkg_id = node_pkg_ids[node_id.get()];
        const dep_id = node_dep_ids[node_id.get()];
        const pkg_res = pkg_resolutions[pkg_id];

        switch (pkg_res.tag) {
            .root => {
                if (dep_id != invalid_dependency_id &&
                    _.lockfile.buffers.dependencies.items[dep_id].version.tag != .workspace)
                {
                    const pkg_name = pkg_names[pkg_id];
                    buf.append("node_modules/" ++ Store.modules_dir_name);
                    buf.appendFmt("{f}", .{
                        Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
                    });
                    buf.append("node_modules");
                    if (pkg_name.isEmpty()) {
                        buf.append(std.fs.path.basename(bun.fs.FileSystem.instance.top_level_dir));
                    } else {
                        buf.append(pkg_name.slice(string_buf));
                    }
                } else {
                    // append nothing. buf is already top_level_dir
                }
            },
            .workspace => {
                buf.append(pkg_res.value.workspace.slice(string_buf));
            },
            .symlink => {
                const symlink_path = pkg_res.value.symlink.slice(string_buf);
                if (strings.startsWithChar(symlink_path, '.')) {
                    buf.append(symlink_path);
                } else if (std.fs.path.isAbsolute(symlink_path)) {
                    buf.clear();
                    buf.append(symlink_path);
                } else {
                    const symlink_dir_path = _.manager.globalLinkDirPath();
                    buf.clear();
                    buf.append(symlink_dir_path);
                    buf.append(symlink_path);
                }
            },
            else => {
                const pkg_name = pkg_names[pkg_id];
                buf.append("node_modules/" ++ Store.modules_dir_name);
                buf.appendFmt("{f}", .{
                    Store.Entry.fmtStorePath(entry_id, _.store, _.lockfile),
                });
                buf.append("node_modules");
                buf.append(pkg_name.slice(string_buf));
            },
        }
    }

    /// The directory name for the entry store node_modules install
    /// folder.
    /// ./node_modules/.bun/jquery@3.7.1/node_modules/jquery
    ///                                               ^ this one
    /// Need to know this to avoid collisions with dependencies
    /// with the same name as the package.
    pub fn entryStoreNodeModulesPackageName(
        _: *const Installer,
        dep_id: DependencyID,
        pkg_id: PackageID,
        pkg_res: *const Resolution,
        pkg_names: []const String,
    ): ([]const u8)? {
        const string_buf = _.lockfile.buffers.string_bytes.items;

        return switch (pkg_res.tag) {
            .root => {
                if (dep_id != invalid_dependency_id &&
                    _.lockfile.buffers.dependencies.items[dep_id].version.tag != .workspace)
                {
                    const pkg_name = pkg_names[pkg_id];
                    if (pkg_name.isEmpty()) {
                        return std.fs.path.basename(bun.fs.FileSystem.instance.top_level_dir);
                    }
                    const slice_fn = @TypeOf(pkg_name).slice;
                    return slice_fn(&pkg_name, string_buf);
                }
                return null;
            },
            .workspace => null,
            .symlink => null,
            else => brk: {
                const p_name = &pkg_names[pkg_id];
                const slice_fn = @TypeOf(p_name.*).slice;
                break :brk slice_fn(p_name, string_buf);
            },
        };
    }
}

fn needsCopy(hardlink_err: bun.sys.Error): bool {
    const errno_val = hardlink_err.getErrno();
    // EACCES/EPERM: FUSE (e.g. Android SDCARD) does not support hardlinks. ENOTSUP: nor does exFAT.
    // Only the link itself can say that. A `mkdir` or the walk of the package fails with the same
    // errnos, and a copy does not avoid those.
    return hardlink_err.syscall == .link && (errno_val == .XDEV || errno_val == .ACCES || errno_val == .PERM || errno_val == .OPNOTSUPP);
}
