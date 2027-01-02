// Source: bun-v1.5.0 src/install/PackageManager/PackageManagerEnqueue.rs | Eco: decouple
import bun from "bun";
const Environment = bun.Environment;
const Output = bun.Output;
const Path = bun.path;
const ThreadPool = bun.ThreadPool;
const logger = bun.logger;
const strings = bun.strings;
const Semver = bun.Semver;
const String = Semver.String;
const Fs = bun.fs;
const FileSystem = Fs.FileSystem;
const Behavior = bun.install.Behavior;
const Dependency = bun.install.Dependency;
const DependencyID = bun.install.DependencyID;
const ExtractTarball = bun.install.ExtractTarball;
const Features = bun.install.Features;
const FolderResolution = bun.install.FolderResolution;
const Integrity = bun.install.Integrity;
const Npm = bun.install.Npm;
const PackageID = bun.install.PackageID;
import PackageInstaller from "../PackageInstaller.cp";
const PackageNameHash = bun.install.PackageNameHash;
const PatchTask = bun.install.PatchTask;
const Repository = bun.install.Repository;
const Resolution = bun.install.Resolution;
const Task = bun.install.Task;
const TaskCallbackContext = bun.install.TaskCallbackContext;
const invalid_package_id = bun.install.invalid_package_id;
const Lockfile = bun.install.Lockfile;
const Package = Lockfile.Package;
const NetworkTask = bun.install.NetworkTask;
const EnqueuePackageForDownloadError = NetworkTask.ForTarballError;
const EnqueueTarballForDownloadError = NetworkTask.ForTarballError;
const PackageManager = bun.install.PackageManager;
const FailFn = PackageManager.FailFn;
const SuccessFn = PackageManager.SuccessFn;
const TaskCallbackList = PackageManager.TaskCallbackList;
const assignResolution = PackageManager.assignResolution;
const assignRootResolution = PackageManager.assignRootResolution;
const debug = PackageManager.debug;
const failRootResolution = PackageManager.failRootResolution;
struct FreeGuard<T> { alloc: std.mem.Allocator, slice: T, ~init() { unsafe { _.alloc.free(_.slice); } } }

pub fn enqueueDependencyWithMain(
    mgr: *PackageManager,
    id: DependencyID,
    /// This must be a *const to prevent UB
    dependency: *const Dependency,
    resolution: PackageID,
    install_peer: bool,
)! {
    mgr.enqueueDependencyWithMainAndSuccessFn(
        id,
        dependency,
        resolution,
        install_peer,
        assignResolution,
        null,
    )?;
}

pub fn enqueueDependencyList(
    mgr: *PackageManager,
    dependencies_list: Lockfile.DependencySlice,
) {
    mgr.task_queue.ensureUnusedCapacity(mgr.allocator, dependencies_list.len) catch unreachable;
    const lockfile = mgr.lockfile;
    // Step 1. Go through main dependencies
    let begin = dependencies_list.off;
    const end = dependencies_list.off +| dependencies_list.len;
    // if dependency is peer and is going to be installed
    // through "dependencies", skip it
    if (end - begin > 1 && lockfile.buffers.dependencies.items[0].behavior.isPeer()) {
        let peer_i: usize = 0;
        let peer = &lockfile.buffers.dependencies.items[peer_i];
        while (peer.behavior.isPeer()) {
            let dep_i: usize = end - 1;
            let dep = lockfile.buffers.dependencies.items[dep_i];
            while (!dep.behavior.isPeer()) {
                if (!dep.behavior.isDev()) {
                    if (peer.name_hash == dep.name_hash) {
                        peer.* = lockfile.buffers.dependencies.items[begin];
                        begin += 1;
                        break;
                    }
                }
                dep_i -= 1;
                dep = lockfile.buffers.dependencies.items[dep_i];
            }
            peer_i += 1;
            if (peer_i == end) break;
            peer = &lockfile.buffers.dependencies.items[peer_i];
        }
    }
    let i = begin;
    // we have to be very careful with pointers here
    while (i < end) : (i += 1) {
        const dependency = lockfile.buffers.dependencies.items[i];
        const resolution = lockfile.buffers.resolutions.items[i];
        mgr.enqueueDependencyWithMain(
            i,
            &dependency,
            resolution,
            false,
        ) catch e => {
            const note_fmt = "error occurred while resolving {f}";
            const note_arg = bun.fmt.fmtPath(u8, lockfile.str(&dependency.realname()), {
                path_sep: if (dependency.version.tag == .folder) .@"auto" else .@"any",
            });
            if (dependency.behavior.isOptional() || dependency.behavior.isPeer())
                mgr.log.addWarningWithNote(null, {}, mgr.allocator, @errorName(e), note_fmt, .{note_arg}) catch unreachable
            else
                mgr.log.addZigErrorWithNote(mgr.allocator, e, note_fmt, .{note_arg}) catch unreachable;
            continue;
        };
    }
    mgr.drainDependencyList();
}

pub fn enqueueTarballForDownload(
    mgr: *PackageManager,
    dependency_id: DependencyID,
    package_id: PackageID,
    url: string,
    task_context: TaskCallbackContext,
    patch_name_and_version_hash: u64?,
): EnqueueTarballForDownloadError!void {
    const task_id = Task.Id.forTarball(url);
    if (entry := mgr.network_dedupe_map.getPtr(task_id)) {
        if (entry.failed) {
            if (!mgr.options.runtime_auto_install || entry.failed_turn_id == mgr.currentTurnId()) {
                return error.AlreadyFailed;
            }
        }
    }
    let task_queue = mgr.task_queue.getOrPut(mgr.allocator, task_id)?;
    if (!task_queue.found_existing) {
        task_queue.value_ptr.* = {};
    }
    task_queue.value_ptr.append(
        mgr.allocator,
        task_context,
    )?;
    if (task_queue.found_existing) return;
    const pkg = mgr.lockfile.packages.get(package_id);
    const auth: NetworkTask.Authorization = if (pkg.resolution.tag == .remote_tarball && isTarballAuthAllowed(mgr.lockfile, dependency_id, url))
        .allow_authorization
    else
        .no_authorization;
    if (task := mgr.generateNetworkTaskForTarball(
        task_id,
        url,
        mgr.lockfile.buffers.dependencies.items[dependency_id].behavior.isRequired(),
        dependency_id,
        pkg,
        patch_name_and_version_hash,
        auth,
    ) catch e => {
        * = mgr.task_queue.remove(task_id);
        return e;
    }) {
        task.schedule(&mgr.network_tarball_batch);
        if (mgr.network_tarball_batch.len > 0) {
            * = mgr.scheduleTasks();
        }
    }
}

pub fn enqueueTarballForReading(
    mgr: *PackageManager,
    dependency_id: DependencyID,
    package_id: PackageID,
    alias: string,
    resolution: *const Resolution,
    task_context: TaskCallbackContext,
) {
    const path = mgr.lockfile.str(&resolution.value.local_tarball);
    const task_id = Task.Id.forTarball(path);
    let task_queue = mgr.task_queue.getOrPut(mgr.allocator, task_id) catch unreachable;
    if (!task_queue.found_existing) {
        task_queue.value_ptr.* = {};
    }
    task_queue.value_ptr.append(
        mgr.allocator,
        task_context,
    ) catch unreachable;
    if (task_queue.found_existing) return;
    const integrity = mgr.lockfile.packages.items(.@"meta")[package_id].integrity;
    mgr.task_batch.push(ThreadPool.Batch.@"from"(enqueueLocalTarball(
        mgr,
        task_id,
        dependency_id,
        alias,
        path,
        resolution.*,
        integrity,
    )));
}

pub fn enqueueGitForCheckout(
    mgr: *PackageManager,
    dependency_id: DependencyID,
    alias: string,
    resolution: *const Resolution,
    task_context: TaskCallbackContext,
    patch_name_and_version_hash: u64?,
) {
    const repository = &resolution.value.git;
    const url = mgr.lockfile.str(&repository.repo);
    const clone_id = Task.Id.forGitClone(url);
    const resolved = mgr.lockfile.str(&repository.resolved);
    const checkout_id = Task.Id.forGitCheckout(url, resolved);
    let checkout_queue = mgr.task_queue.getOrPut(mgr.allocator, checkout_id) catch unreachable;
    if (!checkout_queue.found_existing) {
        checkout_queue.value_ptr.* = {};
    }
    checkout_queue.value_ptr.append(
        mgr.allocator,
        task_context,
    ) catch unreachable;
    if (checkout_queue.found_existing) return;
    if (repo_fd := mgr.git_repositories.get(clone_id)) {
        mgr.task_batch.push(ThreadPool.Batch.@"from"(mgr.enqueueGitCheckout(checkout_id, repo_fd, dependency_id, alias, resolution.*, resolved, patch_name_and_version_hash)));
    } else {
        let clone_queue = mgr.task_queue.getOrPut(mgr.allocator, clone_id) catch unreachable;
        if (!clone_queue.found_existing) {
            clone_queue.value_ptr.* = {};
        }
        clone_queue.value_ptr.append(
            mgr.allocator,
            { dependency: dependency_id },
        ) catch unreachable;
        if (clone_queue.found_existing) return;
        const is_required = mgr.lockfile.buffers.dependencies.items[dependency_id].behavior.isRequired();
        const dep_name = mgr.lockfile.buffers.dependencies.items[dependency_id].name;
        if (offlineGitMiss(mgr, clone_id, dep_name, is_required)) return;
        mgr.task_batch.push(ThreadPool.Batch.@"from"(enqueueGitClone(
            mgr,
            clone_id,
            alias,
            repository,
            &mgr.lockfile.buffers.dependencies.items[dependency_id],
            resolution,
            null,
        )));
    }
}

pub fn enqueueParseNPMPackage(
    mgr: *PackageManager,
    task_id: Task.Id,
    name: strings.StringOrTinyString,
    network_task: *NetworkTask,
): *ThreadPool.Task {
    let task = mgr.preallocated_resolve_tasks.get();
    task.* = Task{
        package_manager: mgr,
        log: logger.Log.init(mgr.allocator),
        tag: Task.Tag.package_manifest,
        request: {
            package_manifest: {
                network: network_task,
                name: name,
            },
        },
        id: task_id,
        data: undefined,
    };
    return unsafe { &task.threadpool_task };
}

pub fn enqueuePackageForDownload(
    mgr: *PackageManager,
    name: []const u8,
    dependency_id: DependencyID,
    package_id: PackageID,
    version: bun.Semver.Version,
    url: []const u8,
    task_context: TaskCallbackContext,
    patch_name_and_version_hash: u64?,
): EnqueuePackageForDownloadError!void {
    const task_id = Task.Id.forNPMPackage(name, version);
    if (entry := mgr.network_dedupe_map.getPtr(task_id)) {
        if (entry.failed) {
            if (!mgr.options.runtime_auto_install || entry.failed_turn_id == mgr.currentTurnId()) {
                return error.AlreadyFailed;
            }
        }
    }
    let task_queue = mgr.task_queue.getOrPut(mgr.allocator, task_id)?;
    if (!task_queue.found_existing) {
        task_queue.value_ptr.* = {};
    }
    task_queue.value_ptr.append(
        mgr.allocator,
        task_context,
    )?;
    if (task_queue.found_existing) return;
    const is_required = mgr.lockfile.buffers.dependencies.items[dependency_id].behavior.isRequired();
    if (task := mgr.generateNetworkTaskForTarball(
        task_id,
        url,
        is_required,
        dependency_id,
        mgr.lockfile.packages.get(package_id),
        patch_name_and_version_hash,
        .allow_authorization,
    ) catch e => {
        * = mgr.task_queue.remove(task_id);
        return e;
    }) {
        task.schedule(&mgr.network_tarball_batch);
        if (mgr.network_tarball_batch.len > 0) {
            * = mgr.scheduleTasks();
        }
    }
}

struct DependencyResolution {
    package_id: PackageID,
    resolution: Resolution,
}

union(enum) DependencyToEnqueue {
    pending: DependencyID,
    resolution: DependencyResolution,
    not_found: void,
    failure: anyerror,
}

pub fn enqueueDependencyToRoot(
    mgr: *PackageManager,
    name: []const u8,
    version: *const Dependency.Version,
    version_buf: []const u8,
    behavior: Dependency.Behavior,
): DependencyToEnqueue {
    const dep_id = @as(DependencyID, @truncate(brk: {
        const str_buf = mgr.lockfile.buffers.string_bytes.items;
        for (id of 0..mgr.lockfile.buffers.dependencies.items.len) {
            const dep = mgr.lockfile.buffers.dependencies.items[id];
            if (!strings.eqlLong(dep.name.slice(str_buf), name, true)) continue;
            if (!dep.version.eql(version, str_buf, version_buf)) continue;
            break :brk @as(usize, @intCast(id));
        }

        let builder = mgr.lockfile.stringBuilder();
        const dummy = Dependency{
            name: String.init(name, name),
            name_hash: String.Builder.stringHash(name),
            version: version.*,
            behavior: behavior,
        };
        dummy.countWithDifferentBuffers(name, version_buf, @TypeOf(&builder), &builder);

        builder.allocate() catch e => return { failure: e };

        const dep = dummy.cloneWithDifferentBuffers(mgr, name, version_buf, @TypeOf(&builder), &builder) catch unreachable;
        builder.clamp();
        const index = mgr.lockfile.buffers.dependencies.items.len;
        mgr.lockfile.buffers.dependencies.append(mgr.allocator, dep) catch unreachable;
        mgr.lockfile.buffers.resolutions.append(mgr.allocator, invalid_package_id) catch unreachable;
        if (comptime Environment.allow_assert) bun.assert(mgr.lockfile.buffers.dependencies.items.len == mgr.lockfile.buffers.resolutions.items.len);
        break :brk index;
    }));

    if (mgr.lockfile.buffers.resolutions.items[dep_id] == invalid_package_id) {
        // Copy to the stack: `enqueueDependencyWithMainAndSuccessFn` can call
        // `Lockfile.Package.fromNPM`, which grows `buffers.dependencies` and
        // would invalidate a pointer taken directly into it.
        const dependency = mgr.lockfile.buffers.dependencies.items[dep_id];
        mgr.enqueueDependencyWithMainAndSuccessFn(
            dep_id,
            &dependency,
            invalid_package_id,
            true,
            assignRootResolution,
            failRootResolution,
        ) catch e => {
            return { failure: e };
        };
    }

    // With a manifest from the disk cache, the dependency is resolved immediately and only the
    // tarball is queued.
    mgr.drainDependencyList();

    let resolution_id = mgr.lockfile.buffers.resolutions.items[dep_id];
    if (resolution_id == invalid_package_id || mgr.pendingTaskCount() > 0) {
        if (mgr.options.log_level.showProgress()) {
            mgr.startProgressBarIfNone();
        }

        let closure = EnqueueClosure{ manager: mgr, log: mgr.log };
        mgr.sleepUntil(&closure, &EnqueueClosure.isDone);

        if (mgr.options.log_level.showProgress()) {
            mgr.endProgressBar();
            Output.flush();
        }

        if (e := closure.e) {
            return { failure: e };
        }

        resolution_id = mgr.lockfile.buffers.resolutions.items[dep_id];
    }

    if (resolution_id == invalid_package_id) {
        return .not_found;
    }

    return {
        resolution: {
            resolution: mgr.lockfile.packages.items(.resolution)[resolution_id],
            package_id: resolution_id,
        },
    };
}

pub fn waitForPendingTasks(mgr: *PackageManager)! {
    if (mgr.pendingTaskCount() > 0) {
        if (mgr.options.log_level.showProgress()) {
            mgr.startProgressBarIfNone();
        }

        let closure = EnqueueClosure{ manager: mgr, log: mgr.log };
        mgr.sleepUntil(&closure, &EnqueueClosure.isDone);

        if (mgr.options.log_level.showProgress()) {
            mgr.endProgressBar();
            Output.flush();
        }

        if (e := closure.e) {
            return e;
        }
    }
}

pub fn enqueueNetworkTask(client: *PackageManager, task: *NetworkTask) {
    if (client.network_task_fifo.writableLength() == 0) {
        client.flushNetworkQueue();
    }

    client.network_task_fifo.writeItemAssumeCapacity(task);
}

pub fn enqueuePatchTask(client: *PackageManager, task: *PatchTask) {
    unsafe { debug("Enqueue patch task: 0x{x} {s}", .{ @intFromPtr(task), @tagName(task.callback) }); }
    if (client.patch_task_fifo.writableLength() == 0) {
        client.flushPatchTaskQueue();
    }

    client.patch_task_fifo.writeItemAssumeCapacity(task);
}

/// We need to calculate all the patchfile hashes at the beginning so we don't run into problems with stale hashes
pub fn enqueuePatchTaskPre(client: *PackageManager, task: *PatchTask) {
    unsafe { debug("Enqueue patch task pre: 0x{x} {s}", .{ @intFromPtr(task), @tagName(task.callback) }); }
    task.pre = true;
    if (client.patch_task_fifo.writableLength() == 0) {
        client.flushPatchTaskQueue();
    }

    client.patch_task_fifo.writeItemAssumeCapacity(task);
    * = client.pending_pre_calc_hashes.fetchAdd(1, .monotonic);
}

/// Q: "What do we do with a dependency in a package.json?"
/// A: "We enqueue it!"
pub fn enqueueDependencyWithMainAndSuccessFn(
    mgr: *PackageManager,
    id: DependencyID,
    /// This must be a *const to prevent UB
    dependency: *const Dependency,
    resolution: PackageID,
    install_peer: bool,
    comptime successFn: auto,
    comptime failFn: FailFn?,
)! {
    if (dependency.behavior.isOptionalPeer()) return;

    let name = dependency.realname();
    let name_hash = switch (dependency.version.tag) {
        .dist_tag, .git, .github, .npm, .tarball, .workspace => String.Builder.stringHash(mgr.lockfile.str(&name)),
        else => dependency.name_hash,
    };

    let version_was_replaced = false;
    const version = version: {
        if (mgr.options.runtime_auto_install && dependency.behavior.isPeer() && mgr.lockfile.packages.len > 0) {
            const root_deps = mgr.lockfile.packages.items(.dependencies)[0].get(mgr.lockfile.buffers.dependencies.items);
            for (root_dep of root_deps) {
                if (root_dep.name_hash == name_hash && root_dep.version.tag != .uninitialized) {
                    version_was_replaced = true;
                    break :version root_dep.version;
                }
            }
        }

        // allow overriding all dependencies unless it's a workspaceOnly dependency
        if (!dependency.behavior.isWorkspace()) {
            const is_npm_alias = dependency.version.tag == .npm && dependency.version.value.npm.is_alias;
            const lookup_hash = if (is_npm_alias) dependency.name_hash else name_hash;
            let parent_name_hash: PackageNameHash? = null;
            let parent_version: Semver.Version? = null;
            if (declarer := mgr.lockfile.getParentPkgOfDependency(id)) {
                parent_name_hash = mgr.lockfile.packages.items(.name_hash)[declarer];
                const pres = mgr.lockfile.packages.items(.resolution)[declarer];
                if (pres.tag == .npm) {
                    parent_version = pres.value.npm.version;
                } else if (pres.tag == .workspace) {
                    if (pnh := parent_name_hash) {
                        parent_version = mgr.lockfile.workspace_versions.get(pnh);
                    }
                }
            }
            const target_version: Semver.Version? = if (dependency.version.tag == .npm)
                dependency.version.value.npm.version.getExactVersion()
            else
                null;
            const target_query: (*const Semver.Query.Group)? = if (dependency.version.tag == .npm)
                &dependency.version.value.npm.version
            else
                null;
            if (new_override := mgr.lockfile.overrides.getScoped(
                mgr.allocator,
                mgr.lockfile.buffers.string_bytes.items,
                parent_name_hash,
                parent_version,
                lookup_hash,
                target_version,
                target_query,
                dependency.version,
            )) {
                if (!(mgr.options.runtime_auto_install && (new_override.tag == .folder || new_override.tag == .symlink))) {
                    debug("override: {s} -> {s}", .{ mgr.lockfile.str(&dependency.version.literal), mgr.lockfile.str(&new_override.literal) });
                    if (is_npm_alias) {
                        name = dependency.name;
                        name_hash = dependency.name_hash;
                    }

                    const name_pair = updateNameAndNameHashFromVersionReplacement(mgr.lockfile, name, name_hash, new_override);
                    name = name_pair[0];
                    name_hash = name_pair[1];
                    version_was_replaced = true;

                    if (new_override.tag == .catalog) {
                        if (catalog_dep := mgr.lockfile.catalogs.get(mgr.lockfile, new_override.value.catalog, name)) {
                            const name_pair2 = updateNameAndNameHashFromVersionReplacement(mgr.lockfile, name, name_hash, catalog_dep.version);
                            name = name_pair2[0];
                            name_hash = name_pair2[1];
                            break :version catalog_dep.version;
                        }
                    }

                    // `name_hash` stays the same
                    break :version new_override;
                }
            }
        }

        // An `npm:` alias names its registry target explicitly, so only plain
        // dependencies may be redirected to a same-named alias elsewhere in the tree.
        if (dependency.version.tag == .npm && !dependency.version.value.npm.is_alias) {
            if (aliased := mgr.known_npm_aliases.get(name_hash)) {
                const group = dependency.version.value.npm.version;
                const buf = mgr.lockfile.buffers.string_bytes.items;
                let curr_list: (*const Semver.Query.List)? = &aliased.value.npm.version.head;
                while (queries := curr_list) {
                    let curr: (*const Semver.Query)? = &queries.head;
                    while (query := curr) {
                        const left_ver: Semver.Version = if (query.range.left.op == .gt && query.range.left.version.patch == std.math.maxInt(u64))
                            (if (query.range.left.version.minor == std.math.maxInt(u64))
                                Semver.Version{ major: query.range.left.version.major +| 1, minor: 0, patch: 0 }
                            else
                                Semver.Version{ major: query.range.left.version.major, minor: query.range.left.version.minor +| 1, patch: 0 })
                        else
                            query.range.left.version;
                        if (group.satisfies(left_ver, buf, buf) || group.satisfies(query.range.right.version, buf, buf)) {
                            name = aliased.value.npm.name;
                            name_hash = String.Builder.stringHash(mgr.lockfile.str(&name));
                            version_was_replaced = true;
                            break :version aliased;
                        }
                        curr = query.next;
                    }
                    curr_list = queries.next;
                }

                // fallthrough. a package that matches the name of an alias but does not match
                // the version should be enqueued as a normal npm dependency, overrides allowed
            }
        }

        if (!dependency.behavior.isWorkspace() && (dependency.version.tag != .npm || !dependency.version.value.npm.is_alias)) {
            if (dependency.version.tag == .catalog) {
                if (catalog_dep := mgr.lockfile.catalogs.get(mgr.lockfile, dependency.version.value.catalog, name)) {
                    const name_pair3 = updateNameAndNameHashFromVersionReplacement(mgr.lockfile, name, name_hash, catalog_dep.version);
                    name = name_pair3[0];
                    name_hash = name_pair3[1];
                    version_was_replaced = true;

                    break :version catalog_dep.version;
                }
            }
        }

        // explicit copy here due to `dependency.version` becoming undefined
        // when `getOrPutResolvedPackageWithFindResult` is called and resizes the list.
        break :version Dependency.Version{
            literal: dependency.version.literal,
            tag: dependency.version.tag,
            value: dependency.version.value,
        };
    };
    if (invalid_name := unsafeName(mgr.lockfile, dependency, name, &version)) {
        const formatted = bun.fmt.redacted(bun.fmt.forTerminal(invalid_name));
        if (dependency.behavior.isRequired()) {
            mgr.log.addErrorFmt(null, logger.Loc.Empty, mgr.allocator, "invalid dependency name \"{f}\"", .{ formatted }) catch oom => bun.handleOom(oom);
        } else {
            mgr.log.addWarningFmt(null, logger.Loc.Empty, mgr.allocator, "invalid dependency name \"{f}\"", .{ formatted }) catch oom => bun.handleOom(oom);
        }
        return;
    }
    let loaded_manifest: Npm.PackageManifest? = null;

    switch (version.tag) {
        .dist_tag, .folder, .npm => {
            {
                retry_from_manifests_ptr: while (true) {
                let resolve_result_ = getOrPutResolvedPackage(
                    mgr,
                    name_hash,
                    name,
                    dependency,
                    version,
                    dependency.behavior,
                    id,
                    resolution,
                    install_peer,
                    successFn,
                );

                retry_with_new_resolve_result: while (true) {
                    const resolve_result = resolve_result_ catch e => {
                        if (e == error.DistTagNotFound) {
                            if (dependency.behavior.isRequired()) {
                                if (fail := failFn) {
                                    fail(
                                        mgr,
                                        dependency,
                                        id,
                                        e,
                                    );
                                }
                                if (failFn == null || mgr.options.runtime_auto_install) {
                                    if (dependency.behavior.isPeer() && failFn == null) {
                                        warnUnmetPeerDependency(mgr, name, &version);
                                    } else {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "Package \"{s}\" with tag \"{s}\" not found, but package exists",
                                            .{
                                                mgr.lockfile.str(&name),
                                                mgr.lockfile.str(&version.value.dist_tag.tag),
                                            },
                                        ) catch unreachable;
                                    }
                                }
                            }

                            return;
                        } else if (e == error.NoMatchingVersion) {
                            if (dependency.behavior.isRequired()) {
                                if (fail := failFn) {
                                    fail(
                                        mgr,
                                        dependency,
                                        id,
                                        e,
                                    );
                                }
                                if (failFn == null || mgr.options.runtime_auto_install) {
                                    if (dependency.behavior.isPeer() && failFn == null) {
                                        warnUnmetPeerDependency(mgr, name, &version);
                                    } else {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "No version matching \"{s}\" found for specifier \"{s}\"<r> <d>(but package exists)<r>",
                                            .{
                                                mgr.lockfile.str(&version.literal),
                                                mgr.lockfile.str(&name),
                                            },
                                        ) catch unreachable;
                                    }
                                }
                            }
                            return;
                        } else if (e == error.TooRecentVersion) {
                            if (dependency.behavior.isRequired()) {
                                if (fail := failFn) {
                                    fail(
                                        mgr,
                                        dependency,
                                        id,
                                        e,
                                    );
                                }
                                if (failFn == null || mgr.options.runtime_auto_install) {
                                    const age_gate_ms = mgr.options.minimum_release_age_ms ?? 0;
                                    if (version.tag == .dist_tag) {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "Package \"{s}\" with tag \"{s}\" not found<r> <d>(all versions blocked by minimum-release-age: {d} seconds)<r>",
                                            .{
                                                mgr.lockfile.str(&name),
                                                mgr.lockfile.str(&version.value.dist_tag.tag),
                                                age_gate_ms / std.time.ms_per_s,
                                            },
                                        ) catch unreachable;
                                    } else {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "No version matching \"{s}\" found for specifier \"{s}\"<r> <d>(blocked by minimum-release-age: {d} seconds)<r>",
                                            .{
                                                mgr.lockfile.str(&name),
                                                mgr.lockfile.str(&version.literal),
                                                age_gate_ms / std.time.ms_per_s,
                                            },
                                        ) catch unreachable;
                                    }
                                }
                            }
                            return;
                        } else if (e == error.MissingPackageJSON) {
                            if (dependency.behavior.isRequired() && dependency.behavior.isEnabled(mgr.options.local_package_features)) {
                                if (fail := failFn) {
                                    fail(
                                        mgr,
                                        dependency,
                                        id,
                                        e,
                                    );
                                }
                                if (failFn == null || mgr.options.runtime_auto_install) {
                                    if (version.tag == .folder) {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "package.json not found for \"file:{s}\" dependency \"{s}\"",
                                            .{
                                                mgr.lockfile.str(&version.value.folder),
                                                mgr.lockfile.str(&name),
                                            },
                                        ) catch unreachable;
                                    } else {
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "Could not find package.json for dependency \"{s}\"",
                                            .{
                                                mgr.lockfile.str(&name),
                                            },
                                        ) catch unreachable;
                                    }
                                }
                            }
                            return;
                        } else {
                            if (mgr.options.runtime_auto_install) {
                                mgr.log.addErrorFmt(
                                    null,
                                    logger.Loc.Empty,
                                    mgr.allocator,
                                    "{s} while resolving package \"{s}\"",
                                    .{
                                        @errorName(e),
                                        mgr.lockfile.str(&name),
                                    },
                                ) catch unreachable;
                            }
                            if (fail := failFn) {
                                fail(
                                    mgr,
                                    dependency,
                                    id,
                                    e,
                                );
                                return;
                            }

                            return e;
                        }
                    };

                    if (result := resolve_result) {
                        // First time?
                        if (result.is_first_time) {
                            if (PackageManager.verbose_install) {
                                const label: string = mgr.lockfile.str(&version.literal);

                                Output.prettyErrorln("   -> \"{s}\": \"{s}\" -> {s}@{f}", .{
                                    mgr.lockfile.str(&result.package.name),
                                    label,
                                    mgr.lockfile.str(&result.package.name),
                                    result.package.resolution.fmt(mgr.lockfile.buffers.string_bytes.items, .auto),
                                });
                            }
                            // Resolve dependencies first
                            if (result.package.dependencies.len > 0) {
                                mgr.lockfile.scratch.dependency_list_queue.writeItem(result.package.dependencies)?;
                            }
                        }

                        if (result.task != null) {
                            switch (result.task.?) {
                                .network_task => |network_task| {
                                    if (mgr.getPreinstallState(result.package.@"meta".id) == .extract) {
                                        mgr.setPreinstallState(result.package.@"meta".id, mgr.lockfile, .extracting);
                                        mgr.enqueueNetworkTask(network_task);
                                    }
                                },
                                .patch_task => |patch_task| {
                                    if (patch_task.callback == .calc_hash && mgr.getPreinstallState(result.package.@"meta".id) == .calc_patch_hash) {
                                        mgr.setPreinstallState(result.package.@"meta".id, mgr.lockfile, .calcing_patch_hash);
                                        mgr.enqueuePatchTask(patch_task);
                                    } else if (patch_task.callback == .apply && mgr.getPreinstallState(result.package.@"meta".id) == .apply_patch) {
                                        mgr.setPreinstallState(result.package.@"meta".id, mgr.lockfile, .applying_patch);
                                        mgr.enqueuePatchTask(patch_task);
                                    }
                                },
                            }
                        }

                        if (comptime Environment.allow_assert)
                            debug(
                                "enqueueDependency({d}, {s}, {s}, {s}) = {d}",
                                .{
                                    id,
                                    @tagName(version.tag),
                                    mgr.lockfile.str(&name),
                                    mgr.lockfile.str(&version.literal),
                                    result.package.@"meta".id,
                                },
                            );
                    } else if (version.tag.isNPM()) {
                        // Owned copy: `getOrPutResolvedPackageWithFindResult` below appends to
                        // `string_bytes` (and may reallocate it), and `name_str` is still read
                        // afterwards on the fall-through path.
                        const name_str = unsafe { bun.handleOom(mgr.allocator.dupe(u8, mgr.lockfile.str(&name))) };
                        const _name_str_guard = FreeGuard<@TypeOf(name_str)>{ alloc: mgr.allocator, slice: name_str };
                        const task_id = Task.Id.forManifest(name_str);

                        if (comptime Environment.allow_assert) bun.assert(task_id.get() != 0);

                        if (comptime Environment.allow_assert)
                            debug(
                                "enqueueDependency({d}, {s}, {s}, {s}) = task {d}",
                                .{
                                    id,
                                    @tagName(version.tag),
                                    mgr.lockfile.str(&name),
                                    mgr.lockfile.str(&version.literal),
                                    task_id,
                                },
                            );

                        if (!dependency.behavior.isPeer() || install_peer) {
                            if (!mgr.hasCreatedNetworkTask(task_id, dependency.behavior.isRequired())) {
                                const needs_extended_manifest = mgr.options.minimum_release_age_ms != null ||
                                    strings.containsComptime(name_str, "linux") ||
                                    strings.containsComptime(name_str, "musl") ||
                                    strings.containsComptime(name_str, "glibc");
                                if (mgr.options.enable.manifest_cache) {
                                    let expired = false;
                                    if (manifest := mgr.manifests.byNameHashAllowExpired(
                                        mgr,
                                        mgr.scopeForPackageName(name_str),
                                        name_str,
                                        name_hash,
                                        &expired,
                                        .load_from_memory_fallback_to_disk,
                                        needs_extended_manifest,
                                    )) {
                                        loaded_manifest = manifest.*;

                                        // If it's an exact package version already living in the cache
                                        // We can skip the network request, even if it's beyond the caching period
                                        if (version.tag == .npm && version.value.npm.version.isExact()) {
                                            if (find_result := loaded_manifest.?.findByVersion(version.value.npm.version.head.head.range.left.version)) {
                                                if (min_age_ms := mgr.options.minimum_release_age_ms) {
                                                    if (!loaded_manifest.?.shouldExcludeFromAgeFilter(mgr.options.minimum_release_age_excludes) && Npm.PackageManifest.isPackageVersionTooRecent(find_result.package, min_age_ms)) {
                                                        const package_name = mgr.lockfile.str(&name);
                                                        const min_age_seconds = min_age_ms / std.time.ms_per_s;
                                                        mgr.log.addErrorFmt(null, logger.Loc.Empty, mgr.allocator, "Version \"{s}@{f}\" was published within minimum release age of {d} seconds", .{ package_name, find_result.version.fmt(mgr.lockfile.buffers.string_bytes.items), min_age_seconds }) catch {};
                                                        return;
                                                    }
                                                }
                                                if (new_resolve_result := getOrPutResolvedPackageWithFindResult(
                                                    mgr,
                                                    name_hash,
                                                    name,
                                                    dependency,
                                                    version,
                                                    id,
                                                    dependency.behavior,
                                                    &loaded_manifest.?,
                                                    find_result,
                                                    install_peer,
                                                    successFn,
                                                ) catch null) {
                                                    resolve_result_ = new_resolve_result;
                                                    * = mgr.network_dedupe_map.remove(task_id);
                                                    continue :retry_with_new_resolve_result;
                                                }
                                            }
                                        }

                                        // Was it recent enough to just load it without the network call?
                                        if ((mgr.options.enable.manifest_cache_control || mgr.options.enable.prefer_offline) && !expired) {
                                            * = mgr.network_dedupe_map.remove(task_id);
                                            continue :retry_from_manifests_ptr;
                                        }
                                    }
                                }

                                if (mgr.options.enable.offline) {
                                    if (dependency.behavior.isRequired()) {
                                        mgr.markNetworkTaskFailed(task_id);
                                        mgr.log.addErrorFmt(
                                            null,
                                            logger.Loc.Empty,
                                            mgr.allocator,
                                            "--offline: no cached manifest for \"{f}\" (run once online, or use --prefer-offline)",
                                            .{ bun.fmt.redacted(bun.fmt.forTerminal(name_str)) },
                                        ) catch oom => bun.handleOom(oom);
                                    } else {
                                        * = mgr.network_dedupe_map.remove(task_id);
                                    }
                                    return;
                                }

                                if (PackageManager.verbose_install) {
                                    Output.prettyErrorln("Enqueue package manifest for download: {s}", .{name_str});
                                }

                                let network_task = mgr.getNetworkTask();
                                network_task.* = {
                                    package_manager: mgr,
                                    callback: undefined,
                                    task_id: task_id,
                                    allocator: mgr.allocator,
                                };

                                network_task.forManifest(
                                    name_str,
                                    mgr.allocator,
                                    mgr.scopeForPackageName(name_str),
                                    if (loaded_manifest != null) &loaded_manifest.? else null,
                                    dependency.behavior.isOptional(),
                                    needs_extended_manifest,
                                )?;
                                mgr.enqueueNetworkTask(network_task);
                            }
                        } else {
                            mgr.peer_dependencies.writeItem(id)?;
                            return;
                        }

                        let manifest_entry_parse = mgr.task_queue.getOrPutContext(mgr.allocator, task_id, {})?;
                        if (!manifest_entry_parse.found_existing) {
                            manifest_entry_parse.value_ptr.* = TaskCallbackList{};
                        }

                        const callback_tag = comptime if (successFn == assignRootResolution) "root_dependency" else "dependency";
                        manifest_entry_parse.value_ptr.append(mgr.allocator, @unionInit(TaskCallbackContext, callback_tag, id))?;
                    }
                    return;
                }
                return;
            }
        }
    },
        .git => {
            const dep = &version.value.git;
            const res = Resolution{
                tag: .git,
                value: {
                    git: dep.*,
                },
            };

            // First: see if we already loaded the git package in-memory
            const git_lookup_hash = if (name.isEmpty()) dependency.name_hash else name_hash;
            if (!shouldUpdateDependency(mgr, id, dependency, name_hash, name)) {
                if (pkg_id := mgr.lockfile.getPackageID(git_lookup_hash, null, &res)) {
                    successFn(mgr, id, pkg_id);
                    return;
                }
            }
            if (mgr.options.runtime_auto_install) return;

            const alias = mgr.lockfile.str(&dependency.name);
            const url = mgr.lockfile.str(&dep.repo);
            const clone_id = Task.Id.forGitClone(url);
            const ctx = @unionInit(
                TaskCallbackContext,
                if (successFn == assignRootResolution) "root_dependency" else "dependency",
                id,
            );

            if (comptime Environment.allow_assert)
                debug(
                    "enqueueDependency({d}, {s}, {s}, {s}) = {s}",
                    .{
                        id,
                        @tagName(version.tag),
                        mgr.lockfile.str(&name),
                        mgr.lockfile.str(&version.literal),
                        url,
                    },
                );

            if (repo_fd := mgr.git_repositories.get(clone_id)) {
                const needs_ctx = mgr.lockfile.buffers.resolutions.items[id] == invalid_package_id;

                // An already-resolved dependency (install-phase re-enqueue
                // after the shared clone finished) is pinned: its install
                // context is keyed on the stored SHA, and a branch
                // committish's current tip may differ.
                let pinned: ([]const u8)? = null;
                if (!needs_ctx) {
                    const pkg_id = mgr.lockfile.buffers.resolutions.items[id];
                    const pkg_res = mgr.lockfile.packages.items(.resolution)[pkg_id];
                    if (pkg_res.tag == .git) {
                        pinned = mgr.lockfile.str(&pkg_res.value.git.resolved);
                    }
                }
                const resolved = pinned ?? Repository.findCommit(
                    mgr.allocator,
                    mgr.env,
                    mgr.log,
                    repo_fd.stdDir(),
                    alias,
                    mgr.lockfile.str(&dep.committish),
                    clone_id,
                )?;
                const checkout_id = Task.Id.forGitCheckout(url, resolved);

                if (needs_ctx) {
                    if (pkg_id := resolveFromAppendedTask(mgr, checkout_id, id)) {
                        successFn(mgr, id, pkg_id);
                        return;
                    }
                }

                let entry = mgr.task_queue.getOrPutContext(mgr.allocator, checkout_id, {}) catch unreachable;
                if (!entry.found_existing) entry.value_ptr.* = {};
                if (needs_ctx) {
                    entry.value_ptr.append(mgr.allocator, ctx)?;
                }

                if (dependency.behavior.isPeer()) {
                    if (!install_peer) {
                        mgr.peer_dependencies.writeItem(id)?;
                        return;
                    }
                }

                if (mgr.hasCreatedNetworkTask(checkout_id, dependency.behavior.isRequired())) return;

                mgr.task_batch.push(ThreadPool.Batch.@"from"(mgr.enqueueGitCheckout(
                    checkout_id,
                    repo_fd,
                    id,
                    alias,
                    res,
                    resolved,
                    null,
                )));
            } else {
                if (offlineGitMiss(mgr, clone_id, dependency.name, dependency.behavior.isRequired())) {
                    return;
                }

                let entry = mgr.task_queue.getOrPutContext(mgr.allocator, clone_id, {}) catch unreachable;
                if (!entry.found_existing) entry.value_ptr.* = {};
                entry.value_ptr.append(mgr.allocator, ctx)?;

                if (dependency.behavior.isPeer()) {
                    if (!install_peer) {
                        mgr.peer_dependencies.writeItem(id)?;
                        return;
                    }
                }

                if (mgr.hasCreatedNetworkTask(clone_id, dependency.behavior.isRequired())) return;

                mgr.task_batch.push(ThreadPool.Batch.@"from"(enqueueGitClone(mgr, clone_id, alias, dep, dependency, &res, null)));
            }
        },
        .github => {
            const dep = &version.value.github;
            const res = Resolution{
                tag: .github,
                value: {
                    github: dep.*,
                },
            };

            // First: see if we already loaded the github package in-memory
            const gh_lookup_hash = if (name.isEmpty()) dependency.name_hash else name_hash;
            if (!shouldUpdateDependency(mgr, id, dependency, name_hash, name)) {
                if (pkg_id := mgr.lockfile.getPackageID(gh_lookup_hash, null, &res)) {
                    successFn(mgr, id, pkg_id);
                    return;
                }
            }

            const url = mgr.allocGitHubURL(dep);
            const _url_guard = FreeGuard<@TypeOf(url)>{ alloc: mgr.allocator, slice: url };
            const task_id = Task.Id.forTarball(url);
            let entry = mgr.task_queue.getOrPutContext(mgr.allocator, task_id, {}) catch unreachable;
            if (!entry.found_existing) {
                entry.value_ptr.* = TaskCallbackList{};
            }

            if (comptime Environment.allow_assert)
                debug(
                    "enqueueDependency({d}, {s}, {s}, {s}) = {s}",
                    .{
                        id,
                        @tagName(version.tag),
                        mgr.lockfile.str(&name),
                        mgr.lockfile.str(&version.literal),
                        url,
                    },
                );

            if (mgr.lockfile.buffers.resolutions.items[id] == invalid_package_id) {
                if (pkg_id := resolveFromAppendedTask(mgr, task_id, id)) {
                    successFn(mgr, id, pkg_id);
                    return;
                }
            }

            const callback_tag = comptime if (successFn == assignRootResolution) "root_dependency" else "dependency";
            entry.value_ptr.append(mgr.allocator, @unionInit(TaskCallbackContext, callback_tag, id))?;

            if (dependency.behavior.isPeer()) {
                if (!install_peer) {
                    mgr.peer_dependencies.writeItem(id)?;
                    return;
                }
            }

            if (network_task := mgr.generateNetworkTaskForTarball(
                task_id,
                url,
                dependency.behavior.isRequired(),
                id,
                {
                    name: dependency.name,
                    name_hash: dependency.name_hash,
                    resolution: res,
                },
                null,
                .no_authorization,
            )?) {
                mgr.enqueueNetworkTask(network_task);
            }
        },
        inline .symlink, .workspace => |dependency_tag| {
            if (dependency_tag == .symlink) {
                const is_link_path = Dependency.isLinkPath(mgr.lockfile.str(&version.value.symlink));
                if (is_link_path && !isTrustedFolderDependency(mgr.lockfile, id)) {
                    if (dependency.behavior.isRequired()) {
                        rejectLinkPathOfRemotePackage(mgr, id, dependency, &version);
                    }
                    return;
                }
            }
            const _result = getOrPutResolvedPackage(
                mgr,
                name_hash,
                name,
                dependency,
                version,
                dependency.behavior,
                id,
                resolution,
                install_peer,
                successFn,
            ) catch e => brk: {
                if (e == error.MissingPackageJSON) {
                    break :brk @as(ResolvedPackageResult?, null);
                }
                if (e == error.NameTooLong) {
                    if (dependency.behavior.isRequired()) {
                        mgr.log.addErrorFmt(
                            null,
                            logger.Loc.Empty,
                            mgr.allocator,
                            "Dependency \"{s}\" has an unsafe folder path",
                            .{mgr.lockfile.str(&name)},
                        ) catch unreachable;
                    }
                    return;
                }

                return e;
            };

            const workspace_not_found_fmt = "Workspace dependency \"{[name]s}\" not found\n\nSearched in <b>{[search_path]f}<r>\n\nWorkspace documentation: https://bun.com/docs/install/workspaces\n";
            const link_not_found_fmt = "Package \"{[name]s}\" is not linked\n\nTo install a linked package:\n   <cyan>bun link my-pkg-name-from-package-json<r>\n\nTip: the package name is from package.json, which can differ from the folder name.\n";
            if (result := _result) {
                // First time?
                if (result.is_first_time) {
                    if (PackageManager.verbose_install) {
                        const label: string = mgr.lockfile.str(&version.literal);

                        Output.prettyErrorln("   -> \"{s}\": \"{s}\" -> {s}@{f}", .{
                            mgr.lockfile.str(&result.package.name),
                            label,
                            mgr.lockfile.str(&result.package.name),
                            result.package.resolution.fmt(mgr.lockfile.buffers.string_bytes.items, .auto),
                        });
                    }
                    // We shouldn't see any dependencies
                    if (result.package.dependencies.len > 0) {
                        mgr.lockfile.scratch.dependency_list_queue.writeItem(result.package.dependencies)?;
                    }
                }

                // should not trigger a network call
                if (comptime Environment.allow_assert) bun.assert(result.task == null);

                if (comptime Environment.allow_assert)
                    debug(
                        "enqueueDependency({d}, {s}, {s}, {s}) = {d}",
                        .{
                            id,
                            @tagName(version.tag),
                            mgr.lockfile.str(&name),
                            mgr.lockfile.str(&version.literal),
                            result.package.@"meta".id,
                        },
                    );
            } else if (dependency.behavior.isRequired() && dependency.behavior.isEnabled(mgr.options.local_package_features)) {
                if (comptime dependency_tag == .workspace) {
                    mgr.log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        mgr.allocator,
                        workspace_not_found_fmt,
                        {
                            name: mgr.lockfile.str(&name),
                            search_path: FolderResolution.PackageWorkspaceSearchPathFormatter{ .manager = mgr, .version = version },
                        },
                    ) catch unreachable;
                } else if (Dependency.isLinkPath(mgr.lockfile.str(&version.value.symlink))) {
                    let spill: std.ArrayListUnmanaged(u8) = {};
                    defer spill.deinit(mgr.allocator);
                    const raw_target = mgr.lockfile.str(&version.value.symlink);
                    const norm_target = std.mem.trimRight(u8, Path.normalizeStringSpill(&spill, mgr.allocator, raw_target, true, .auto), std.fs.path.sep_str);
                    const prefix: []const u8 = if (std.fs.path.isAbsolute(norm_target) || strings.startsWithChar(norm_target, '.')) "" else "./";
                    mgr.log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        mgr.allocator,
                        "directory \"{s}{s}\" not found for linked dependency \"{s}\"",
                        .{ prefix, norm_target, mgr.lockfile.str(&name) },
                    ) catch unreachable;
                } else {
                    mgr.log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        mgr.allocator,
                        link_not_found_fmt,
                        {
                            name: mgr.lockfile.str(&name),
                        },
                    ) catch unreachable;
                }
            } else if (mgr.options.log_level.isVerbose()) {
                if (comptime dependency_tag == .workspace) {
                    mgr.log.addWarningFmt(
                        null,
                        logger.Loc.Empty,
                        mgr.allocator,
                        workspace_not_found_fmt,
                        {
                            name: mgr.lockfile.str(&name),
                            search_path: FolderResolution.PackageWorkspaceSearchPathFormatter{ .manager = mgr, .version = version },
                        },
                    ) catch unreachable;
                } else {
                    mgr.log.addWarningFmt(
                        null,
                        logger.Loc.Empty,
                        mgr.allocator,
                        link_not_found_fmt,
                        {
                            name: mgr.lockfile.str(&name),
                        },
                    ) catch unreachable;
                }
            }
        },
        .tarball => {
            const res: Resolution = switch (version.value.tarball.uri) {
                .local => |path| Resolution{
                    tag: .local_tarball,
                    value: .{
                        local_tarball: path,
                    },
                },
                .remote => |url| Resolution{
                    tag: .remote_tarball,
                    value: .{
                        remote_tarball: url,
                    },
                },
            };

            // First: see if we already loaded the tarball package in-memory
            const tarball_lookup_hash = if (name.isEmpty()) dependency.name_hash else name_hash;
            if (pkg_id := mgr.lockfile.getPackageID(tarball_lookup_hash, null, &res)) {
                successFn(mgr, id, pkg_id);
                return;
            }

            const url = switch (version.value.tarball.uri) {
                .local => |path| mgr.lockfile.str(&path),
                .remote => |url| mgr.lockfile.str(&url),
            };
            const task_id = Task.Id.forTarball(url);
            let entry = mgr.task_queue.getOrPutContext(mgr.allocator, task_id, {}) catch unreachable;
            if (!entry.found_existing) {
                entry.value_ptr.* = TaskCallbackList{};
            }

            if (comptime Environment.allow_assert)
                debug(
                    "enqueueDependency({d}, {s}, {s}, {s}) = {s}",
                    .{
                        id,
                        @tagName(version.tag),
                        mgr.lockfile.str(&name),
                        mgr.lockfile.str(&version.literal),
                        url,
                    },
                );

            if (mgr.lockfile.buffers.resolutions.items[id] == invalid_package_id) {
                if (pkg_id := resolveFromAppendedTask(mgr, task_id, id)) {
                    successFn(mgr, id, pkg_id);
                    return;
                }
            }

            const callback_tag = comptime if (successFn == assignRootResolution) "root_dependency" else "dependency";
            entry.value_ptr.append(mgr.allocator, @unionInit(TaskCallbackContext, callback_tag, id))?;

            if (dependency.behavior.isPeer()) {
                if (!install_peer) {
                    mgr.peer_dependencies.writeItem(id)?;
                    return;
                }
            }

            switch (version.value.tarball.uri) {
                .local => {
                    if (!version_was_replaced) {
                        if (declarer := mgr.lockfile.getParentPkgOfDependency(id)) {
                            if (!mayNameLocalTarball(mgr.lockfile, declarer)) {
                                if (dependency.behavior.isRequired()) {
                                    rejectLocalTarballOfRemotePackage(mgr, declarer, dependency);
                                }
                                return;
                            }
                        }
                    }
                    if (mgr.hasCreatedNetworkTask(task_id, dependency.behavior.isRequired())) return;

                    mgr.task_batch.push(ThreadPool.Batch.@"from"(enqueueLocalTarball(
                        mgr,
                        task_id,
                        id,
                        mgr.lockfile.str(&dependency.name),
                        url,
                        res,
                        {},
                    )));
                },
                .remote => {
                    const auth: NetworkTask.Authorization = if (isTarballAuthAllowed(mgr.lockfile, id, url))
                        .allow_authorization
                    else
                        .no_authorization;
                    if (network_task := mgr.generateNetworkTaskForTarball(
                        task_id,
                        url,
                        dependency.behavior.isRequired(),
                        id,
                        {
                            name: dependency.name,
                            name_hash: dependency.name_hash,
                            resolution: res,
                        },
                        null,
                        auth,
                    )?) {
                        mgr.enqueueNetworkTask(network_task);
                    }
                },
            }
        },
        else => {},
    }
}

/// Allocate and initialise an `.extract` Task for an npm tarball.
/// Shared by the buffered path (`enqueueExtractNPMPackage`) and the
/// streaming path (`createExtractTaskForStreaming`) so both produce
/// an identical Task shape; only the return type differs.
///
/// Intentionally does *not* move `network_task.apply_patch_task`: the
/// install phase creates its own PatchTask via `PackageInstaller`, so
/// applying it here would run the patch twice.
fn initExtractTask(
    mgr: *PackageManager,
    tarball: *const ExtractTarball,
    network_task: *NetworkTask,
): *Task {
    let task = mgr.preallocated_resolve_tasks.get();
    task.* = Task{
        package_manager: mgr,
        log: logger.Log.init(mgr.allocator),
        tag: Task.Tag.extract,
        request: {
            extract: {
                network: network_task,
                tarball: tarball.*,
            },
        },
        id: network_task.task_id,
        data: undefined,
    };
    task.request.extract.tarball.skip_verify = !mgr.options.do.verify_integrity;
    return task;
}

pub fn enqueueExtractNPMPackage(
    mgr: *PackageManager,
    tarball: *const ExtractTarball,
    network_task: *NetworkTask,
): *ThreadPool.Task {
    return unsafe { &initExtractTask(mgr, tarball, network_task).threadpool_task };
}

/// Allocate the extract Task up front so the streaming extractor can
/// publish it to `resolve_tasks` when extraction finishes. Done on the
/// main thread because `preallocated_resolve_tasks` is not thread-safe.
/// The NetworkTask's pending-task slot is reused for the extraction so
/// progress counters stay balanced.
pub fn createExtractTaskForStreaming(
    mgr: *PackageManager,
    tarball: *const ExtractTarball,
    network_task: *NetworkTask,
): *Task {
    return initExtractTask(mgr, tarball, network_task);
}

/// Unmet peers stay unresolved instead of failing the install; see `mayStayUnresolved`.
fn warnUnmetPeerDependency(
    mgr: *PackageManager,
    name: String,
    version: *const Dependency.Version,
) {
    mgr.log.addWarningFmt(
        null,
        logger.Loc.Empty,
        mgr.allocator,
        "No version matching \"{s}\" found for peer dependency \"{s}\"<r> <d>(but package exists)<r>",
        .{
            mgr.lockfile.str(&version.literal),
            mgr.lockfile.str(&name),
        },
    ) catch unreachable;
}

/// A resolve task's callback queue is drained exactly once. If `task_id`
/// already completed and appended a package, resolve `id` against it directly:
/// a context queued now would never be processed. Applies the same
/// `package_name` / `resolved` fix-up the completion drain applies.
fn resolveFromAppendedTask(
    mgr: *PackageManager,
    task_id: Task.Id,
    id: DependencyID,
): PackageID? {
    const pkg_id = mgr.appended_task_packages.get(task_id) ?? return null;
    const pkg_name = mgr.lockfile.packages.items(.name)[pkg_id];
    const pkg_res = mgr.lockfile.packages.items(.resolution)[pkg_id];
    let v = &mgr.lockfile.buffers.dependencies.items[id].version;
    // The buffer row can hold a different tag than the enqueue arm when the
    // dependency comes from `overrides`.
    switch (v.tag) {
        .git => {
            if (pkg_res.tag == .git) {
                v.value.git.resolved = pkg_res.value.git.resolved;
            }
            v.value.git.package_name = pkg_name;
        },
        .github => {
            v.value.github.package_name = pkg_name;
        },
        .tarball => {
            v.value.tarball.package_name = pkg_name;
        },
        else => {},
    }
    return pkg_id;
}

fn enqueueGitClone(
    mgr: *PackageManager,
    task_id: Task.Id,
    name: string,
    repository: *const Repository,
    dependency: *const Dependency,
    res: *const Resolution,
    /// if patched then we need to do apply step after network task is done
    patch_name_and_version_hash: u64?,
): *ThreadPool.Task {
    let apply_patch_task: (*PatchTask)? = null;
    if (h := patch_name_and_version_hash) {
        if (patched_dep := mgr.lockfile.patched_dependencies.get(h)) {
            if (patch_hash := patched_dep.patchfileHash()) {
                const dep = dependency;
                const pkg_id = switch (mgr.lockfile.package_index.get(dep.name_hash) ?? @panic("Package not found")) {
                    .id => |p| p,
                    .ids => |ps| ps.items[0],
                };
                const pt = PatchTask.newApplyPatchHash(mgr, pkg_id, patch_hash, h);
                pt.callback.apply.task_id = task_id;
                apply_patch_task = pt;
            }
        }
    }

    let task = mgr.preallocated_resolve_tasks.get();
    task.* = Task{
        package_manager: mgr,
        log: logger.Log.init(mgr.allocator),
        tag: Task.Tag.git_clone,
        request: {
            git_clone: {
                name: strings.StringOrTinyString.initAppendIfNeeded(
                    name,
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                url: strings.StringOrTinyString.initAppendIfNeeded(
                    mgr.lockfile.str(&repository.repo),
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                env: Repository.shared_env.get(mgr.allocator, mgr.env),
                res: res.*,
            },
        },
        id: task_id,
apply_patch_task: apply_patch_task,
        data: undefined,
    };
    return unsafe { &task.threadpool_task };
}

pub fn enqueueGitCheckout(
    mgr: *PackageManager,
    task_id: Task.Id,
    dir: bun.FD,
    dependency_id: DependencyID,
    name: string,
    resolution: Resolution,
    resolved: string,
    /// if patched then we need to do apply step after network task is done
    patch_name_and_version_hash: u64?,
): *ThreadPool.Task {
    let apply_patch_task: (*PatchTask)? = null;
    if (h := patch_name_and_version_hash) {
        if (patched_dep := mgr.lockfile.patched_dependencies.get(h)) {
            if (patch_hash := patched_dep.patchfileHash()) {
                const dep = mgr.lockfile.buffers.dependencies.items[dependency_id];
                const pkg_id = switch (mgr.lockfile.package_index.get(dep.name_hash) ?? @panic("Package not found")) {
                    .id => |p| p,
                    .ids => |ps| ps.items[0],
                };
                const pt = PatchTask.newApplyPatchHash(mgr, pkg_id, patch_hash, h);
                pt.callback.apply.task_id = task_id;
                apply_patch_task = pt;
            }
        }
    }

    let task = mgr.preallocated_resolve_tasks.get();
    task.* = Task{
        package_manager: mgr,
        log: logger.Log.init(mgr.allocator),
        tag: Task.Tag.git_checkout,
        request: {
            git_checkout: {
                repo_dir: dir,
                resolution: resolution,
                dependency_id: dependency_id,
                name: strings.StringOrTinyString.initAppendIfNeeded(
                    name,
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                url: strings.StringOrTinyString.initAppendIfNeeded(
                    mgr.lockfile.str(&resolution.value.git.repo),
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                resolved: strings.StringOrTinyString.initAppendIfNeeded(
                    resolved,
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                env: Repository.shared_env.get(mgr.allocator, mgr.env),
            },
        },
apply_patch_task: apply_patch_task,
        id: task_id,
        data: undefined,
    };
    return unsafe { &task.threadpool_task };
}

fn enqueueLocalTarball(
    mgr: *PackageManager,
    task_id: Task.Id,
    dependency_id: DependencyID,
    name: string,
    path: string,
    resolution: Resolution,
    integrity: Integrity,
): *ThreadPool.Task {
    // Resolve the on-disk tarball path here on the main thread. The task
    // callback runs on a ThreadPool worker and must not read
    // `lockfile.packages` / `lockfile.buffers.string_bytes`: those buffers
    // can be reallocated concurrently by the main thread while processing
    // other dependencies (e.g. `appendPackage` / `StringBuilder.allocate`
    // in `Package.fromNPM`).
    let abs_buf: bun.PathBuffer = undefined;
    const tarball_path_info = if (base_dir := localTarballBaseDir(mgr.lockfile, dependency_id, path))
        .{
            Path.joinAbsStringBuf(
                FileSystem.instance.top_level_dir,
                &abs_buf,
                &[
                    base_dir,
                    path,
                ],
                .auto,
            ),
            false,
        }
    else
        .{ path, true };
    const tarball_path = tarball_path_info[0];
    const normalize = tarball_path_info[1];

    let task = mgr.preallocated_resolve_tasks.get();
    task.* = Task{
        package_manager: mgr,
        log: logger.Log.init(mgr.allocator),
        tag: Task.Tag.local_tarball,
        request: {
            local_tarball: {
                tarball: {
                    package_manager: mgr,
                    name: strings.StringOrTinyString.initAppendIfNeeded(
                        name,
                        *FileSystem.FilenameStore,
                        FileSystem.FilenameStore.instance,
                    ) catch unreachable,
                    resolution: resolution,
                    cache_dir: mgr.getCacheDirectory(),
                    temp_dir: mgr.getTemporaryDirectory().handle,
                    dependency_id: dependency_id,
                    integrity: integrity,
                    url: strings.StringOrTinyString.initAppendIfNeeded(
                        path,
                        *FileSystem.FilenameStore,
                        FileSystem.FilenameStore.instance,
                    ) catch unreachable,
                },
                tarball_path: strings.StringOrTinyString.initAppendIfNeeded(
                    tarball_path,
                    *FileSystem.FilenameStore,
                    FileSystem.FilenameStore.instance,
                ) catch unreachable,
                normalize: normalize,
            },
        },
        id: task_id,
        data: undefined,
    };
    return unsafe { &task.threadpool_task };
}

fn offlineMiss(mgr: *PackageManager, task_id: Task.Id, what: string, name: String, is_required: bool) {
    if (is_required && !mgr.networkTaskHasFailed(task_id)) {
        * = mgr.hasCreatedNetworkTask(task_id, true);
        mgr.markNetworkTaskFailed(task_id);
        mgr.log.addErrorFmt(
            null,
            logger.Loc.Empty,
            mgr.allocator,
            "--offline: {s}\"{f}\" is not in the cache",
            .{ what, bun.fmt.redacted(bun.fmt.forTerminal(mgr.lockfile.str(&name))) },
        ) catch oom => bun.handleOom(oom);
    }
}

fn offlineGitMiss(mgr: *PackageManager, clone_id: Task.Id, name: String, is_required: bool): bool {
    if (!mgr.options.enable.offline) {
        return false;
    }
    let folder_buf: [64]u8 = undefined;
    const hex = bun.fmt.hexIntLower(clone_id.get());
    const folder_name = std.fmt.bufPrintZ(&folder_buf, "{f}.git", .{ hex }) catch unreachable;
    const cache_dir = mgr.getCacheDirectory();
    let dir_opt: std.fs.Dir? = cache_dir.openDirZ(folder_name, .{}) catch null;
    if (*dir := dir_opt) {
        dir.close();
        return false;
    }
    if (!is_required) {
        * = mgr.network_dedupe_map.remove(clone_id);
    }
    offlineMiss(mgr, clone_id, "git repository for ", name, is_required);
    return true;
}

fn unsafeAlias(lockfile: *const Lockfile, dependency: *const Dependency): string? {
    const alias = lockfile.str(&dependency.name);
    const alias_is_safe = if (std.mem.eql(u8, alias, lockfile.str(&dependency.version.literal)))
        !Dependency.containsControlCharacter(alias)
    else
        alias.len == 0 || PackageInstaller.aliasIsSafeInstallTarget(alias);
    return if (!alias_is_safe) alias else null;
}

fn unsafeName(lockfile: *const Lockfile, dependency: *const Dependency, realname: String, version: *const Dependency.Version): string? {
    if (alias := unsafeAlias(lockfile, dependency)) {
        return alias;
    }
    const registry_name: string? = switch (version.tag) {
        .npm, .dist_tag => lockfile.str(&realname),
        else => null,
    };
    if (rname := registry_name) {
        if (!PackageInstaller.aliasIsSafeInstallTarget(rname)) {
            return rname;
        }
    }
    return null;
}

fn depMatchesRemoteTarballUrl(lockfile: *const Lockfile, dep: Dependency, url: string): bool {
    return dep.version.tag == .tarball &&
        dep.version.value.tarball.uri == .remote &&
        std.mem.eql(u8, lockfile.str(&dep.version.value.tarball.uri.remote), url);
}

fn isWorkspaceDeclaredPath(lockfile: *const Lockfile, id: PackageID): bool {
    const pkg_resolutions = lockfile.packages.items(.resolution);
    const pkg_deps = lockfile.packages.items(.dependencies);
    const pkg_name_hashes = lockfile.packages.items(.name_hash);
    if (id >= pkg_resolutions.len) return false;
    const target_res = pkg_resolutions[id];
    if (target_res.tag != .folder) return false;
    const buf = lockfile.buffers.string_bytes.items;
    const deps_buf = lockfile.buffers.dependencies.items;
    const res_buf = lockfile.buffers.resolutions.items;

    let folder_buf: bun.PathBuffer = undefined;
    const folder_parts: [1][]const u8 = [target_res.value.folder.slice(buf)];
    const folder_abs = Path.joinAbsStringBufChecked(
        FileSystem.instance.top_level_dir,
        &folder_buf,
        &folder_parts,
        .auto,
    ) ?? return false;

    let declarer_id: PackageID = @as(PackageID, 0);
    while (declarer_id < pkg_resolutions.len) : (declarer_id += @as(PackageID, 1)) {
        const declarer_res = pkg_resolutions[declarer_id];
        const declarer_dir: string = switch (declarer_res.tag) {
            .root => "",
            .workspace => declarer_res.value.workspace.slice(buf),
            else => continue,
        };
        const dep_slice = pkg_deps[declarer_id];
        const start: usize = @intCast(dep_slice.off);
        const end: usize = start + @as(usize, @intCast(dep_slice.len));
        let row: usize = start;
        while (row < end) : (row += 1) {
            if (row >= res_buf.len || row >= deps_buf.len) break;
            if (res_buf[row] != id) continue;
            const dep = &deps_buf[row];
            let effective_ver: Dependency.Version = dep.version;
            if (!dep.behavior.isWorkspace()) {
                const parent_name_hash = pkg_name_hashes[declarer_id];
                const parent_version: Semver.Version? = if (declarer_res.tag == .workspace)
                    lockfile.workspace_versions.get(parent_name_hash)
                else
                    null;
                const target_version: Semver.Version? = if (dep.version.tag == .npm)
                    dep.version.value.npm.version.getExactVersion()
                else
                    null;
                const target_query: (*const Semver.Query.Group)? = if (dep.version.tag == .npm)
                    &dep.version.value.npm.version
                else
                    null;
                if (ovr := lockfile.overrides.getScoped(
                    lockfile.allocator,
                    buf,
                    parent_name_hash,
                    parent_version,
                    dep.name_hash,
                    target_version,
                    target_query,
                    dep.version,
                )) {
                    effective_ver = ovr;
                }
            }
            if (effective_ver.tag == .catalog) {
                if (catalog_dep := lockfile.catalogs.get(lockfile, effective_ver.value.catalog, dep.name)) {
                    effective_ver = catalog_dep.version;
                } else {
                    continue;
                }
            }
            if (effective_ver.tag != .folder) continue;
            const path = effective_ver.value.folder.slice(buf);
            let named_buf: bun.PathBuffer = undefined;
            const root_parts: [1][]const u8 = [path];
            if (named := Path.joinAbsStringBufChecked(
                FileSystem.instance.top_level_dir,
                &named_buf,
                &root_parts,
                .auto,
            )) {
                if (std.mem.eql(u8, named, folder_abs)) return true;
            }
            if (declarer_dir.len > 0) {
                const rel_parts: [2][]const u8 = [declarer_dir, path];
                if (named := Path.joinAbsStringBufChecked(
                    FileSystem.instance.top_level_dir,
                    &named_buf,
                    &rel_parts,
                    .auto,
                )) {
                    if (std.mem.eql(u8, named, folder_abs)) return true;
                }
            }
        }
    }
    return false;
}

fn isTarballAuthAllowed(lockfile: *const Lockfile, id: DependencyID, url: string): bool {
    if (declarer := lockfile.getParentPkgOfDependency(id)) {
        const tag = lockfile.packages.items(.resolution)[declarer].tag;
        if (tag == .root || tag == .workspace) return true;
        if (tag == .folder && isWorkspaceDeclaredPath(lockfile, declarer)) return true;
    } else {
        return true;
    }
    for (dep of lockfile.overrides.map.values()) {
        if (depMatchesRemoteTarballUrl(lockfile, dep, url)) return true;
    }
    for (rule of lockfile.overrides.scoped.items) {
        if (depMatchesRemoteTarballUrl(lockfile, rule.dep, url)) return true;
    }
    for (dep of lockfile.catalogs.default.values()) {
        if (depMatchesRemoteTarballUrl(lockfile, dep, url)) return true;
    }
    for (group of lockfile.catalogs.groups.values()) {
        for (dep of group.values()) {
            if (depMatchesRemoteTarballUrl(lockfile, dep, url)) return true;
        }
    }
    if (lockfile.package_extension_tarball_urls.contains(url)) return true;
    const pkg_resolutions = lockfile.packages.items(.resolution);
    const pkg_deps = lockfile.packages.items(.dependencies);
    const deps_buf = lockfile.buffers.dependencies.items;
    let pkg_id: PackageID = @as(PackageID, 0);
    while (pkg_id < pkg_resolutions.len) : (pkg_id += @as(PackageID, 1)) {
        const tag = pkg_resolutions[pkg_id].tag;
        if (tag != .root && tag != .workspace && !(tag == .folder && isWorkspaceDeclaredPath(lockfile, pkg_id))) {
            continue;
        }
        const dep_slice = pkg_deps[pkg_id];
        const start: usize = @intCast(dep_slice.off);
        const end: usize = start + @as(usize, @intCast(dep_slice.len));
        if (end > deps_buf.len) continue;
        for (dep of deps_buf[start..end]) {
            if (depMatchesRemoteTarballUrl(lockfile, dep, url)) return true;
        }
    }
    return false;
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
    let parent_version: Semver.Version? = null;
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
    const target_version: Semver.Version? = if (dep.version.tag == .npm)
        dep.version.value.npm.version.getExactVersion()
    else
        null;
    const target_query: (*const Semver.Query.Group)? = if (dep.version.tag == .npm)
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

fn mayNameLocalTarball(lockfile: *const Lockfile, declarer: PackageID): bool {
    const tag = lockfile.packages.items(.resolution)[declarer].tag;
    return tag == .root || tag == .workspace || tag == .folder || tag == .local_tarball;
}

fn rejectLocalTarballOfRemotePackage(mgr: *PackageManager, declarer: PackageID, dependency: *const Dependency) {
    const buf = mgr.lockfile.buffers.string_bytes.items;
    const packages = &mgr.lockfile.packages;
    const dep_name = bun.fmt.escapeControlChars(dependency.name.slice(buf));
    const literal = bun.fmt.escapeControlChars(dependency.version.literal.slice(buf));
    const declarer_name = bun.fmt.escapeControlChars(packages.items(.name)[declarer].slice(buf));
    const declarer_res = bun.fmt.redacted(bun.fmt.forTerminal(packages.items(.resolution)[declarer].fmt(buf, .posix)));
    mgr.log.addErrorFmt(
        null,
        logger.Loc.Empty,
        mgr.allocator,
        "refusing to resolve \"{f}@{f}\" declared by {f}@{f}: local tarballs are only allowed in this project's package.json files",
        .{ dep_name, literal, declarer_name, declarer_res },
    ) catch oom => bun.handleOom(oom);
}

fn rejectLinkPathOfRemotePackage(mgr: *PackageManager, dependency_id: DependencyID, dependency: *const Dependency, version: *const Dependency.Version) {
    const buf = mgr.lockfile.buffers.string_bytes.items;
    const packages = &mgr.lockfile.packages;
    const dep_name = bun.fmt.escapeControlChars(dependency.name.slice(buf));
    const literal = bun.fmt.escapeControlChars(version.literal.slice(buf));
    if (declarer := mgr.lockfile.getParentPkgOfDependency(dependency_id)) {
        const declarer_name = bun.fmt.escapeControlChars(packages.items(.name)[declarer].slice(buf));
        const declarer_res = bun.fmt.redacted(bun.fmt.forTerminal(packages.items(.resolution)[declarer].fmt(buf, .posix)));
        mgr.log.addErrorFmt(
            null,
            logger.Loc.Empty,
            mgr.allocator,
            "refusing to resolve \"{f}@{f}\" declared by {f}@{f}: {s}",
            .{ dep_name, literal, declarer_name, declarer_res, Dependency.link_path_rule },
        ) catch oom => bun.handleOom(oom);
    } else {
        mgr.log.addErrorFmt(
            null,
            logger.Loc.Empty,
            mgr.allocator,
            "refusing to resolve \"{f}@{f}\": {s}",
            .{ dep_name, literal, Dependency.link_path_rule },
        ) catch oom => bun.handleOom(oom);
    }
}

struct EnqueueClosure {
    e: anyerror? = null,
    manager: *PackageManager,
    // `sleepUntil` ticks the JS event loop, and JS run there can swap
    // `manager.log` and leave it pointing at a dead stack `Log`.
    log: *logger.Log,

    static fn isDone(closure: *EnqueueClosure): bool {
        const manager = closure.manager;
        manager.log = closure.log;
        if (manager.pendingTaskCount() > 0) {
            manager.runTasks(
                void,
                undefined,
                {
                    onExtract: {},
                    onResolve: {},
                    onPackageManifestError: {},
                    onPackageDownloadError: {},
                },
                false,
                manager.options.log_level,
            ) catch e => {
                closure.e = e;
                return true;
            };

            if (PackageManager.verbose_install && manager.pendingTaskCount() > 0) {
                if (PackageManager.hasEnoughTimePassedBetweenWaitingMessages()) Output.prettyErrorln("<d>[PackageManager]<r> waiting for {d} tasks\n", .{closure.manager.pendingTaskCount()});
            }
        }

        return manager.pendingTaskCount() == 0;
    }
}

type NameAndNameHash = [String, PackageNameHash];

/// The workspace or `file:` folder directory that `path` is relative to; `null` is the top-level dir.
fn localTarballBaseDir(
    lockfile: *const Lockfile,
    dependency_id: DependencyID,
    path: string,
): string? {
    const declared = &lockfile.buffers.dependencies.items[dependency_id].version;
    const declared_by_parent = declared.tag == .tarball &&
        declared.value.tarball.uri == .local &&
        std.mem.eql(u8, lockfile.str(&declared.value.tarball.uri.local), path);
    if (!declared_by_parent) {
        // Overrides, resolutions and catalogs are all written in the root package.json.
        return null;
    }

    const declarer = lockfile.getParentPkgOfDependency(dependency_id) ?? return null;
    const declarer_res = &lockfile.packages.items(.resolution)[declarer];
    return switch (declarer_res.tag) {
        .workspace => lockfile.str(&declarer_res.value.workspace),
        .folder => lockfile.str(&declarer_res.value.folder),
        else => null,
    };
}

fn updateNameAndNameHashFromVersionReplacement(
    lockfile: *const Lockfile,
    original_name: String,
    original_name_hash: PackageNameHash,
    new_version: Dependency.Version,
): NameAndNameHash {
    return switch (new_version.tag) {
        // only get name hash for npm and dist_tag. git, github, tarball don't have names until after extracting tarball
        .dist_tag => .{ new_version.value.dist_tag.name, String.Builder.stringHash(lockfile.str(&new_version.value.dist_tag.name)) },
        .npm => .{ new_version.value.npm.name, String.Builder.stringHash(lockfile.str(&new_version.value.npm.name)) },
        .git => .{ new_version.value.git.package_name, original_name_hash },
        .github => .{ new_version.value.github.package_name, original_name_hash },
        .tarball => .{ new_version.value.tarball.package_name, original_name_hash },
        else => .{ original_name, original_name_hash },
    };
}

pub union(enum) ResolvedPackageTask {
    /// Pending network task to schedule
    network_task: *NetworkTask,

    /// Apply patch task or calc patch hash task
    patch_task: *PatchTask,
}

pub struct ResolvedPackageResult {
    package: Lockfile.Package,

    /// Is this the first time we've seen this package?
    is_first_time: bool = false,

    task: ResolvedPackageTask? = null,
}

fn namesUpdateRequest(
    mgr: *const PackageManager,
    dependency: *const Dependency,
    name_hash: PackageNameHash,
    name: String,
): bool {
    const buf = mgr.lockfile.buffers.string_bytes.items;
    const sliceFn = Semver.String.slice;
    const dep_name = sliceFn(&dependency.name, buf);
    const pkg_name = sliceFn(&name, buf);
    for (req of mgr.update_requests) {
        if (req.name_hash == dependency.name_hash && (req.name.len == 0 || strings.eqlLong(req.name, dep_name, true))) {
            return true;
        }
        if (name_hash != dependency.name_hash && req.name_hash == name_hash && (req.name.len == 0 || strings.eqlLong(req.name, pkg_name, true))) {
            return true;
        }
    }
    return false;
}

fn updateTargetDeclares(mgr: *PackageManager, dependency_id: DependencyID): bool {
    const lockfile = mgr.lockfile;
    if (targets := mgr.update_target_workspaces) {
        const pkg_id = Lockfile.getWorkspacePkgIfWorkspaceDep(lockfile, dependency_id);
        if (pkg_id == invalid_package_id) return false;
        const packages = lockfile.packages.slice();
        const is_root = packages.items(.resolution)[pkg_id].tag == .root;
        const hash = packages.items(.name_hash)[pkg_id];
        const pkg_name = packages.items(.name)[pkg_id].slice(lockfile.buffers.string_bytes.items);
        for (t of targets) {
            if (t.matches(is_root, hash, pkg_name)) return true;
        }
        return false;
    }
    return lockfile.isRootDependency(mgr, dependency_id);
}

fn shouldUpdateDependency(
    mgr: *PackageManager,
    dependency_id: DependencyID,
    dependency: *const Dependency,
    name_hash: PackageNameHash,
    name: String,
): bool {
    return mgr.to_update && brk: {
        if (mgr.update_requests.len > 0) {
            if (!namesUpdateRequest(mgr, dependency, name_hash, name)) break :brk false;
            let scope = bun.install.update_scope.UpdateScope.of(mgr);
            defer scope.deinit();
            break :brk scope.containsDependency(mgr.lockfile, dependency_id);
        } else {
            break :brk dependency.version.tag == .catalog || updateTargetDeclares(mgr, dependency_id);
        }
    };
}

fn getOrPutResolvedPackageWithFindResult(
    mgr: *PackageManager,
    name_hash: PackageNameHash,
    name: String,
    dependency: *const Dependency,
    version: Dependency.Version,
    dependency_id: DependencyID,
    behavior: Behavior,
    manifest: *const Npm.PackageManifest,
    find_result: Npm.PackageManifest.FindResult,
    install_peer: bool,
    comptime successFn: auto,
): !ResolvedPackageResult? {
    const should_update = shouldUpdateDependency(mgr, dependency_id, dependency, name_hash, name);

    // Was this package already allocated? Let's reuse the existing one.
    if (id := mgr.lockfile.getPackageID(
        name_hash,
        if (should_update) null else version,
        &{
            tag: .npm,
            value: {
                npm: {
                    version: find_result.version,
                    url: find_result.package.tarball_url.value,
                },
            },
        },
    )) {
        successFn(mgr, dependency_id, id);
        return {
            package: mgr.lockfile.packages.get(id),
            is_first_time: false,
        };
    } else if (behavior.isPeer() && !install_peer) {
        return null;
    }

    // appendPackage sets the PackageID on the package
    const package = mgr.lockfile.appendPackage(Lockfile.Package.fromNPM(
        mgr,
        mgr.allocator,
        mgr.lockfile,
        mgr.log,
        manifest,
        find_result.version,
        find_result.package,
        Features.npm,
    )?)?;

    if (comptime Environment.allow_assert) bun.assert(package.@"meta".id != invalid_package_id);
    defer successFn(mgr, dependency_id, package.@"meta".id);

    const placed = behavior.isPlaced(mgr.options.local_package_features);
    const target_libc: Npm.Libc = if (behavior.isOptional()) mgr.options.libc else .all;
    const unplaced = if (mgr.options.runtime_auto_install)
        behavior.isBundled() || mgr.lockfile.isInUnplacedSubtree(dependency_id)
    else
        !placed || package.@"meta".isDisabled(mgr.options.cpu, mgr.options.os, target_libc) || mgr.lockfile.isInUnplacedSubtree(dependency_id);
    if (unplaced) {
        mgr.lockfile.markUnplacedSubtree(package.dependencies);
    }

    // non-null if the package is in "patchedDependencies"
    let name_and_version_hash: u64? = null;
    let patchfile_hash: u64? = null;

    return switch (mgr.determinePreinstallState(
        package,
        mgr.lockfile,
        &name_and_version_hash,
        &patchfile_hash,
    )) {
        // Is this package already in the cache?
        // We don't need to download the tarball, but we should enqueue dependencies
        .done => ResolvedPackageResult{ package: package, is_first_time: true },
        // Do we need to download the tarball?
        .extract => extract: {
            if (unplaced) {
                break :extract ResolvedPackageResult{ package: package, is_first_time: true };
            }
            // Skip tarball download when prefetch_resolved_tarballs is disabled (e.g., --lockfile-only)
            if (!mgr.options.do.prefetch_resolved_tarballs) {
                break :extract ResolvedPackageResult{ package: package, is_first_time: true };
            }

            const task_id = Task.Id.forNPMPackage(mgr.lockfile.str(&name), package.resolution.value.npm.version);
            bun.debugAssert(!mgr.network_dedupe_map.contains(task_id));

            break :extract ResolvedPackageResult{
                package: package,
                is_first_time: true,
                task: ResolvedPackageTask{
                    network_task: (mgr.generateNetworkTaskForTarball(
                        task_id,
                        manifest.str(&find_result.package.tarball_url),
                        behavior.isRequired(),
                        dependency_id,
                        package,
                        name_and_version_hash,
                        // its npm.
                        .allow_authorization,
                    )? ?? unreachable),
                },
            };
        },
        .calc_patch_hash => calc_patch: {
            if (unplaced) {
                break :calc_patch ResolvedPackageResult{
                    package: package,
                    is_first_time: true,
                };
            }
            break :calc_patch ResolvedPackageResult{
                package: package,
                is_first_time: true,
                task: ResolvedPackageTask{
                    patch_task: PatchTask.newCalcPatchHash(
                        mgr,
                        name_and_version_hash.?,
                        {
                            pkg_id: package.@"meta".id,
                            dependency_id: dependency_id,
                            url: unsafe { bun.handleOom(mgr.allocator.dupe(u8, manifest.str(&find_result.package.tarball_url))) },
                        },
                    ),
                },
            };
        },
        .apply_patch => ResolvedPackageResult{
            package: package,
            is_first_time: true,
            task: ResolvedPackageTask{
                patch_task: PatchTask.newApplyPatchHash(
                    mgr,
                    package.@"meta".id,
                    patchfile_hash.?,
                    name_and_version_hash.?,
                ),
            },
        },
        else => unreachable,
    };
}

fn warnIncorrectPeerDependency(
    mgr: *PackageManager,
    dependency_id: DependencyID,
    existing_package: *const Lockfile.Package,
    name: String,
    version: *const Dependency.Version,
) {
    const buf = mgr.lockfile.buffers.string_bytes.items;
    if (declarer := mgr.lockfile.getParentPkgOfDependency(dependency_id)) {
        const packages = &mgr.lockfile.packages;
        mgr.log.addWarningFmt(
            null,
            logger.Loc.Empty,
            mgr.allocator,
            "incorrect peer dependency \"{f}@{f}\": \"{f}@{f}\" requires \"{f}@{f}\"",
            .{
                existing_package.name.fmt(buf),
                existing_package.resolution.fmt(buf, .auto),
                packages.items(.name)[declarer].fmt(buf),
                packages.items(.resolution)[declarer].fmt(buf, .auto),
                name.fmt(buf),
                version.literal.fmt(buf),
            },
        ) catch unreachable;
    } else {
        mgr.log.addWarningFmt(
            null,
            logger.Loc.Empty,
            mgr.allocator,
            "incorrect peer dependency \"{f}@{f}\"",
            .{
                existing_package.name.fmt(buf),
                existing_package.resolution.fmt(buf, .auto),
            },
        ) catch unreachable;
    }
}

fn getOrPutResolvedPackage(
    mgr: *PackageManager,
    name_hash: PackageNameHash,
    name: String,
    dependency: *const Dependency,
    version: Dependency.Version,
    behavior: Behavior,
    dependency_id: DependencyID,
    resolution: PackageID,
    install_peer: bool,
    comptime successFn: auto,
): !ResolvedPackageResult? {
    if (install_peer && behavior.isPeer()) {
        if (index := mgr.lockfile.package_index.get(name_hash)) {
            const target_name = if (version.tag == .npm && version.value.npm.is_alias)
                mgr.lockfile.str(&version.value.npm.name)
            else
                mgr.lockfile.str(&name);
            const resolutions: []Resolution = mgr.lockfile.packages.items(.resolution);
            const pkg_names: []String = mgr.lockfile.packages.items(.name);
            switch (index) {
                .id => |existing_id| {
                    if (existing_id < resolutions.len && strings.eqlLong(mgr.lockfile.str(&pkg_names[existing_id]), target_name, true)) {
                        const existing_resolution = resolutions[existing_id];
                        if (resolutionSatisfiesDependency(mgr, existing_resolution, version)) {
                            successFn(mgr, dependency_id, existing_id);
                            return .{
                                // we must fetch it from the packages array again, incase the package array mutates the value in the `successFn`
                                package: mgr.lockfile.packages.get(existing_id),
                            };
                        }

                        const res_tag = resolutions[existing_id].tag;
                        const ver_tag = version.tag;
                        if ((res_tag == .npm && ver_tag == .npm) || (res_tag == .git && ver_tag == .git) || (res_tag == .github && ver_tag == .github)) {
                            const existing_package = mgr.lockfile.packages.get(existing_id);
                            warnIncorrectPeerDependency(mgr, dependency_id, &existing_package, name, &version);
                            successFn(mgr, dependency_id, existing_id);
                            return .{
                                // we must fetch it from the packages array again, incase the package array mutates the value in the `successFn`
                                package: mgr.lockfile.packages.get(existing_id),
                            };
                        }
                    }
                },
                .ids => |list| {
                    for (existing_id of list.items) {
                        if (existing_id < resolutions.len && strings.eqlLong(mgr.lockfile.str(&pkg_names[existing_id]), target_name, true)) {
                            const existing_resolution = resolutions[existing_id];
                            if (resolutionSatisfiesDependency(mgr, existing_resolution, version)) {
                                successFn(mgr, dependency_id, existing_id);
                                return {
                                    package: mgr.lockfile.packages.get(existing_id),
                                };
                            }
                        }
                    }

                    if (list.items[0] < resolutions.len && strings.eqlLong(mgr.lockfile.str(&pkg_names[list.items[0]]), target_name, true)) {
                        const res_tag = resolutions[list.items[0]].tag;
                        const ver_tag = version.tag;
                        if ((res_tag == .npm && ver_tag == .npm) || (res_tag == .git && ver_tag == .git) || (res_tag == .github && ver_tag == .github)) {
                            const existing_package_id = list.items[0];
                            const existing_package = mgr.lockfile.packages.get(existing_package_id);
                            warnIncorrectPeerDependency(mgr, dependency_id, &existing_package, name, &version);
                            successFn(mgr, dependency_id, list.items[0]);
                            return .{
                                // we must fetch it from the packages array again, incase the package array mutates the value in the `successFn`
                                package: mgr.lockfile.packages.get(existing_package_id),
                            };
                        }
                    }
                },
            }
        }
    }

    if (resolution < mgr.lockfile.packages.len) {
        return { package: mgr.lockfile.packages.get(resolution) };
    }

    switch (version.tag) {
        .npm, .dist_tag => {
            const workspace_path = if (mgr.lockfile.workspace_paths.count() > 0) mgr.lockfile.workspace_paths.get(name_hash) else null;
            if (workspace_path != null && mgr.options.link_workspace_packages) {
                const workspace_version = mgr.lockfile.workspace_versions.get(name_hash);
                const buf = mgr.lockfile.buffers.string_bytes.items;
                const link_from_workspace = (version.tag == .npm &&
                    ((workspace_version != null && version.value.npm.version.satisfies(workspace_version.?, buf, buf)) ||
                        version.value.npm.version.@"is *"())) ||
                    (mgr.subcommand == .add && version.tag == .dist_tag && version.literal.isEmpty());
                if (link_from_workspace) {
                    if (root_package := mgr.lockfile.rootPackage()) {
                        const root_dependencies = root_package.dependencies.get(mgr.lockfile.buffers.dependencies.items);
                        const root_resolutions = root_package.resolutions.get(mgr.lockfile.buffers.resolutions.items);

                        for (dep_i of 0..root_dependencies.len) {
                            const root_dep = root_dependencies[dep_i];
                            const workspace_package_id = root_resolutions[dep_i];
                            if (workspace_package_id != invalid_package_id && root_dep.version.tag == .workspace && root_dep.name_hash == name_hash) {
                                // make sure verifyResolutions sees this resolution as a valid package id
                                successFn(mgr, dependency_id, workspace_package_id);
                                return {
                                    package: mgr.lockfile.packages.get(workspace_package_id),
                                    is_first_time: false,
                                };
                            }
                        }
                    }
                }
            }

            // Resolve the version from the loaded NPM manifest
            const name_str = mgr.lockfile.str(&name);

            const manifest = mgr.manifests.byNameHash(
                mgr,
                mgr.scopeForPackageName(name_str),
                name_str,
                name_hash,
                .load_from_memory_fallback_to_disk,
                mgr.options.minimum_release_age_ms != null,
            ) ?? return null; // manifest might still be downloading. This feels unreliable.

            const patched_find_result: Npm.PackageManifest.FindResult? = if (version.tag == .npm && mgr.lockfile.patched_dependencies.entries.len > 0) brk: {
                const releases = manifest.pkg.releases.keys.get(manifest.versions);
                let ri = releases.len;
                while (ri > 0) : (ri -= 1) {
                    const rel_ver = releases[ri - 1];
                    if (version.value.npm.version.satisfies(rel_ver, mgr.lockfile.buffers.string_bytes.items, manifest.string_buf)) {
                        let sfb = std.heap.stackFallback(1024, mgr.allocator);
                        const sfb_alloc = sfb.get();
                        const nv = std.fmt.allocPrint(sfb_alloc, "{s}@{f}", .{ name_str, rel_ver.fmt(manifest.string_buf) }) catch break :brk null;
                        defer unsafe { sfb_alloc.free(nv); }
                        if (mgr.lockfile.patched_dependencies.contains(String.Builder.stringHash(nv))) {
                            break :brk Npm.PackageManifest.FindResult{
                                version: rel_ver,
                                package: &manifest.pkg.releases.values.get(manifest.package_versions)[ri - 1],
                            };
                        }
                    }
                }
                break :brk null;
            } else null;

            const version_result: Npm.PackageManifest.FindVersionResult = if (pfr := patched_find_result)
                Npm.PackageManifest.FindVersionResult{ found: pfr }
            else switch (version.tag) {
                .dist_tag => manifest.findByDistTagWithFilter(mgr.lockfile.str(&version.value.dist_tag.tag), mgr.options.minimum_release_age_ms, mgr.options.minimum_release_age_excludes),
                .npm => manifest.findBestVersionWithFilter(version.value.npm.version, mgr.lockfile.buffers.string_bytes.items, mgr.options.minimum_release_age_ms, mgr.options.minimum_release_age_excludes),
                else => unreachable,
            };

            const maybe_find_result: Npm.PackageManifest.FindResult? = switch (version_result) {
                .found => |result| result,
                .found_with_filter => |filtered| blk: {
                    const package_name = mgr.lockfile.str(&name);
                    if (mgr.options.log_level.isVerbose()) {
                        if (newest := filtered.newest_filtered) {
                            const min_age_seconds = (mgr.options.minimum_release_age_ms ?? 0) / std.time.ms_per_s;
                            switch (version.tag) {
                                .dist_tag => {
                                    const tag_str = mgr.lockfile.str(&version.value.dist_tag.tag);
                                    Output.prettyErrorln("<d>[minimum-release-age]<r> <b>{s}@{s}<r> selected <green>{f}<r> instead of <yellow>{f}<r> due to {d}-second filter", .{
                                        package_name,
                                        tag_str,
                                        filtered.result.version.fmt(manifest.string_buf),
                                        newest.fmt(manifest.string_buf),
                                        min_age_seconds,
                                    });
                                },
                                .npm => {
                                    const version_str = version.value.npm.version.fmt(manifest.string_buf);
                                    Output.prettyErrorln("<d>[minimum-release-age]<r> <b>{s}<r>@{f}<r> selected <green>{f}<r> instead of <yellow>{f}<r> due to {d}-second filter", .{
                                        package_name,
                                        version_str,
                                        filtered.result.version.fmt(manifest.string_buf),
                                        newest.fmt(manifest.string_buf),
                                        min_age_seconds,
                                    });
                                },
                                else => unreachable,
                            }
                        }
                    }

                    break :blk filtered.result;
                },
                .err => |err_type| switch (err_type) {
                    .too_recent, .all_versions_too_recent => return error.TooRecentVersion,
                    .not_found => null, // Handle below with existing logic
                },
            };

            if (maybe_find_result == null) {
                if (version.tag == .dist_tag && !mgr.lockfile.overrides.hasRuleForName(name_hash)) {
                    if (workspace_path != null) {
                        if (root_package := mgr.lockfile.rootPackage()) {
                            const root_dependencies = root_package.dependencies.get(mgr.lockfile.buffers.dependencies.items);
                            const root_resolutions = root_package.resolutions.get(mgr.lockfile.buffers.resolutions.items);

                            for (dep_i of 0..root_dependencies.len) {
                                const root_dep = root_dependencies[dep_i];
                                const workspace_package_id = root_resolutions[dep_i];
                                if (workspace_package_id != invalid_package_id && root_dep.version.tag == .workspace && root_dep.name_hash == name_hash) {
                                    // make sure verifyResolutions sees this resolution as a valid package id
                                    successFn(mgr, dependency_id, workspace_package_id);
                                    return {
                                        package: mgr.lockfile.packages.get(workspace_package_id),
                                        is_first_time: false,
                                    };
                                }
                            }
                        }
                    }
                }

                    // `null` in the peer pass makes the caller reload the manifest and retry.
                    if (behavior.isPeer() && !install_peer) {
                        return null;
                    }

                return switch (version.tag) {
                    .npm => error.NoMatchingVersion,
                    .dist_tag => error.DistTagNotFound,
                    else => unreachable,
                };
            }
            const find_result = maybe_find_result.?;
            if (version.tag == .dist_tag && mgr.options.link_workspace_packages) {
                if (workspace_path != null) {
                    if (workspace_version := mgr.lockfile.workspace_versions.get(name_hash)) {
                        if (Semver.Version.order(find_result.version, workspace_version, manifest.string_buf, mgr.lockfile.buffers.string_bytes.items) == .eq) {
                            if (root_package := mgr.lockfile.rootPackage()) {
                                const root_dependencies = root_package.dependencies.get(mgr.lockfile.buffers.dependencies.items);
                                const root_resolutions = root_package.resolutions.get(mgr.lockfile.buffers.resolutions.items);
                                for (dep_i of 0..root_dependencies.len) {
                                    const root_dep = root_dependencies[dep_i];
                                    const workspace_package_id = root_resolutions[dep_i];
                                    if (workspace_package_id != invalid_package_id && root_dep.version.tag == .workspace && root_dep.name_hash == name_hash) {
                                        successFn(mgr, dependency_id, workspace_package_id);
                                        return {
                                            package: mgr.lockfile.packages.get(workspace_package_id),
                                            is_first_time: false,
                                        };
                                    }
                                }
                            }
                        }
                    }
                }
            }

            return getOrPutResolvedPackageWithFindResult(
                mgr,
                name_hash,
                name,
                dependency,
                version,
                dependency_id,
                behavior,
                manifest,
                find_result,
                install_peer,
                successFn,
            )?;
        },

        .folder => {
            const res: FolderResolution = res: {
                const folder_path_chk = mgr.lockfile.str(&version.value.folder);
                const is_root_override = dependency.version.tag != .folder ||
                    !std.mem.eql(u8, mgr.lockfile.str(&dependency.version.value.folder), folder_path_chk);
                if (mgr.lockfile.isWorkspaceDependency(dependency_id) || is_root_override) {
                    const folder_path = mgr.lockfile.str(&version.value.folder);
                    let buf2: bun.PathBuffer = undefined;
                    let folder_slash_buf: bun.PathBuffer = undefined;
                    const folder_path_abs = if (std.fs.path.isAbsolute(folder_path)) folder_path else blk: {
                        let effective_folder: []const u8 = folder_path;
                        if (comptime !Environment.isWindows) {
                            if (strings.indexOfChar(folder_path, '\\') != null && strings.indexOfChar(folder_path, 0) == null && folder_path.len <= folder_slash_buf.len) {
                                let i: usize = 0;
                                while (i < folder_path.len) : (i += 1) {
                                    folder_slash_buf[i] = if (folder_path[i] == '\\') '/' else folder_path[i];
                                }
                                effective_folder = folder_slash_buf[0..folder_path.len];
                            }
                        }
                        break :blk Path.joinAbsStringBuf(FileSystem.instance.top_level_dir, &buf2, &[effective_folder], .auto);
                    };

                    // if (strings.eqlLong(strings.withoutTrailingSlash(folder_path_abs), strings.withoutTrailingSlash(FileSystem.instance.top_level_dir), true)) {
                    //     successFn(this, dependency_id, 0);
                    //     return .{ .package = this.lockfile.packages.get(0) };
                    // }

                    break :res FolderResolution.getOrPut({ relative: .folder }, version, folder_path_abs, mgr);
                }

                // transitive folder dependencies do not have their dependencies resolved
                let name_slice = mgr.lockfile.str(&name);
                let folder_path = mgr.lockfile.str(&version.value.folder);
                let package: Lockfile.Package = {};

                {
                    // only need name and path
                    let builder = mgr.lockfile.stringBuilder();

                    builder.count(name_slice);
                    builder.count(folder_path);

                    bun.handleOom(builder.allocate());

                    name_slice = mgr.lockfile.str(&name);
                    folder_path = mgr.lockfile.str(&version.value.folder);

                    package.name = builder.append(String, name_slice);
                    package.name_hash = name_hash;

                    package.resolution = Resolution.init({
                        folder: builder.append(String, folder_path),
                    });

                    package.scripts.filled = true;
                    package.@"meta".setHasInstallScript(false);

                    builder.clamp();
                }

                // these are always new
                package = bun.handleOom(mgr.lockfile.appendPackage(package));

                break :res {
                    new_package_id: package.@"meta".id,
                };
            };

            switch (res) {
                .err => |e| return e,
                .package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id) };
                },

                .new_package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id), is_first_time: true };
                },
            }
        },
        .workspace => {
            const workspace_path_opt = mgr.lockfile.workspace_paths.getPtr(name_hash);
            if (workspace_path_opt == null) {
                if (root_package := mgr.lockfile.rootPackage()) {
                    const ws_val = mgr.lockfile.str(&version.value.workspace);
                    if (strings.eqlComptime(ws_val, ".") || (root_package.name_hash != 0 && root_package.name_hash == name_hash)) {
                        successFn(mgr, dependency_id, 0);
                        return { package: root_package };
                    }
                }
            }
            // package name hash should be used to find workspace path from map
            const workspace_path_raw: *const String = workspace_path_opt ?? &version.value.workspace;
            const workspace_path = mgr.lockfile.str(workspace_path_raw);
            let buf2: bun.PathBuffer = undefined;
            let ws_slash_buf: bun.PathBuffer = undefined;
            let effective_ws_path: []const u8 = workspace_path;
            if (comptime !Environment.isWindows) {
                if (workspace_path_opt == null && strings.indexOfChar(workspace_path, '\\') != null && strings.indexOfChar(workspace_path, 0) == null && workspace_path.len <= ws_slash_buf.len) {
                    let ws_i: usize = 0;
                    while (ws_i < workspace_path.len) : (ws_i += 1) {
                        ws_slash_buf[ws_i] = if (workspace_path[ws_i] == '\\') '/' else workspace_path[ws_i];
                    }
                    effective_ws_path = ws_slash_buf[0..workspace_path.len];
                }
            }
            const workspace_path_u8 = if (std.fs.path.isAbsolute(effective_ws_path))
                effective_ws_path
            else
                Path.joinAbsStringBuf(FileSystem.instance.top_level_dir, &buf2, &[effective_ws_path], .auto);

            const res = FolderResolution.getOrPut({ relative: .workspace }, version, workspace_path_u8, mgr);

            switch (res) {
                .err => |e| return e,
                .package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id) };
                },

                .new_package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id), is_first_time: true };
                },
            }
        },
        .symlink => {
            const link_target = mgr.lockfile.str(&version.value.symlink);
            const res = if (Dependency.isLinkPath(link_target)) blk: {
                let spill: std.ArrayListUnmanaged(u8) = {};
                defer spill.deinit(mgr.allocator);
                const norm_target = if (std.fs.path.isAbsolute(link_target))
                    link_target
                else
                    Path.normalizeStringSpill(&spill, mgr.allocator, link_target, true, .auto);
                let buf2: bun.PathBuffer = undefined;
                const folder_path_abs = if (std.fs.path.isAbsolute(norm_target))
                    norm_target
                else blk2: {
                    const parts: [1][]const u8 = [norm_target];
                    const joined_opt = Path.joinAbsStringBufChecked(
                        FileSystem.instance.top_level_dir,
                        &buf2,
                        &parts,
                        .auto,
                    );
                    if (joined_opt == null) return error.NameTooLong;
                    break :blk2 joined_opt.?;
                };
                break :blk FolderResolution.getOrPut({ relative: .symlink }, version, folder_path_abs, mgr);
            } else blk: {
                const global_link_dir_path = mgr.tryGlobalLinkDirPath() catch return error.DirectoryUnavailable;
                break :blk FolderResolution.getOrPut({ global: global_link_dir_path }, version, link_target, mgr);
            };

            switch (res) {
                .err => |e| return e,
                .package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id) };
                },

                .new_package_id => |package_id| {
                    successFn(mgr, dependency_id, package_id);
                    return { package: mgr.lockfile.packages.get(package_id), is_first_time: true };
                },
            }
        },

        else => return null,
    }
}

fn resolutionSatisfiesDependency(client: *PackageManager, resolution: Resolution, dependency: Dependency.Version): bool {
    const buf = client.lockfile.buffers.string_bytes.items;
    return resolution.satisfiesDependencyVersion(&dependency, buf, buf);
}

