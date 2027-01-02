// Source: bun-v1.5.0 src/install/PackageManager/install_with_manager.rs | Eco: decouple
const WorkspaceFilterList = std.array_list.Aligned(WorkspaceFilter, null);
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

pub struct PoolPutGuard<T> {
    buf: T? = null,
    ~init() {
        if (b := _.buf) bun.path_buffer_pool.put(b);
    }
}

pub struct RootScriptsNameGuard {
    manager: *PackageManager,
    ~init() {
        if (root_scripts := _.manager.root_lifecycle_scripts) {
            unsafe { _.manager.allocator.free(root_scripts.package_name); }
        }
    }
}

pub fn getWorkspaceFilters(manager: *PackageManager, original_cwd: []const u8): !WorkspaceFilterResult {
    let workspace_filters: WorkspaceFilterList = {};
    // only populated when subcommand is `.install`
    if (manager.subcommand != .install || manager.options.filter_patterns.len == 0) {
        return .{ workspace_filters.items, true };
    }

    let selection = workspace_selection.selectLockfileWorkspaces(
        manager.allocator,
        manager.lockfile,
        manager.options.filter_patterns,
        original_cwd,
        .implicit,
    )?;
    const _selection_guard = DeinitGuard<@TypeOf(selection)>{ ptr: &selection };

    workspace_selection.warnUnmatched(
        manager.allocator,
        manager.options.filter_patterns,
        selection.unmatched_patterns.items,
    );

    const path_buf = bun.path_buffer_pool.get();
    const _path_buf_guard = PoolPutGuard<@TypeOf(path_buf)>{ buf: path_buf };

    const pkg_resolutions = manager.lockfile.packages.items(.resolution);
    const string_buf = manager.lockfile.buffers.string_bytes.items;
    const top_level_dir = FileSystem.instance.top_level_dir;

    let install_root_dependencies = false;
    workspace_filters.ensureUnusedCapacity(manager.allocator, selection.ids.items.len)?;
    for (pkg_id of selection.ids.items) {
        const res = pkg_resolutions[pkg_id];
        if (res.tag == .root) {
            install_root_dependencies = true;
            continue;
        }
        if (res.tag != .workspace) continue;

        const parts: [1][]const u8 = [res.value.workspace.slice(string_buf)];
        const abs_ws_path = strings.withoutTrailingSlash(
            Path.joinAbsStringBuf(top_level_dir, path_buf[0..], &parts, .posix),
        );
        const duped = unsafe { manager.allocator.dupe(u8, abs_ws_path) }?;
        workspace_filters.append(manager.allocator, WorkspaceFilter{ path: duped })?;
    }

    if (workspace_filters.items.len == 0) {
        workspace_filters.append(manager.allocator, WorkspaceFilter{ path: "" })?;
    }

    return .{ workspace_filters.items, install_root_dependencies };
}



pub fn installWithManager(
    manager: *PackageManager,
    ctx: Command.Context,
    root_package_json_path: [:0]const u8,
    original_cwd: []const u8,
)! {
    const log_level = manager.options.log_level;
    const had_node_modules = bun.sys.exists("node_modules");

    if (manager.log.hasErrors()) {
        manager.log.print(Output.errorWriter())?;
        Output.flush();
        Global.crash();
    }

    // Start resolving DNS for the default registry immediately.
    // Unless you're behind a proxy.
    if (!manager.env.hasHTTPProxy()) {
        // And don't try to resolve DNS if it's an IP address.
        if (manager.options.scope.url.hostname.len > 0 && !manager.options.scope.url.isIPAddress()) {
            let hostname_stack = std.heap.stackFallback(512, ctx.allocator);
            const allocator = hostname_stack.get();
            const hostname = unsafe { allocator.dupeZ(u8, manager.options.scope.url.hostname) }?;
            const _hostname_guard = FreeGuard<[:0]u8>{ allocator: allocator, slice: hostname };
            bun.dns.internal.prefetch(manager.event_loop.loop(), hostname, manager.options.scope.url.getPortAuto());
        }
    }

    let load_result: Lockfile.LoadResult = if (manager.options.do.load_lockfile)
        manager.lockfile.loadFromCwd(
            manager,
            manager.allocator,
            manager.log,
            true,
        )
    else
        .not_found;

    if (manager.subcommand == .dedupe) {
        bun.install.dedupe.dedupeBeforeInstall(manager, *load_result)?;
    }

    manager.updateLockfileIfNeeded(load_result)?;

    const config_version_result = load_result.chooseConfigVersion();
    const config_version = config_version_result[0];
    const changed_config_version = config_version_result[1];
    manager.options.config_version = config_version;

    let root: Lockfile.Package = {};
    let needs_new_lockfile = load_result != .ok ||
        (load_result.ok.lockfile.buffers.dependencies.items.len == 0 && manager.update_requests.len > 0);

    manager.options.enable.force_save_lockfile = manager.options.enable.force_save_lockfile ||
        changed_config_version ||
        (load_result == .ok &&
            // if migrated always save a new lockfile
            (load_result.ok.migrated != .none ||

                // if loaded from binary and save-text-lockfile is passed
                (load_result.ok.format == .binary &&
                    manager.options.save_text_lockfile ?? false)));

    const bare_update = manager.subcommand == .update && manager.update_requests.len == 0;
    const named_update = manager.to_update && manager.update_requests.len > 0;
    let transitive = bun.install.update_transitive.TransitiveUpdate.initEmpty(manager.allocator);
    defer transitive.deinit();
    let named_moved = std.array_list.Managed(bun.install.update_transitive.DepMove).init(manager.allocator);
    defer named_moved.deinit();
    if (manager.to_update && load_result == .ok) {
        let scope = bun.install.update_scope.UpdateScope.of(manager);
        defer scope.deinit();
        if (!scope.isWholeWorkspace()) {
            bun.install.update_scope.planNamed(manager);
        }
    }

    // this defaults to false
    // but we force allowing updates to the lockfile when you do bun add
    let had_any_diffs = false;
    let ext_removed_pkg_keys = std.ArrayListUnmanaged([]const u8){};
    defer {
        for (s of ext_removed_pkg_keys.items) unsafe { manager.allocator.free(s); }
        ext_removed_pkg_keys.deinit(manager.allocator);
    }
    let ext_removed_dep_names = std.ArrayListUnmanaged([]const u8){};
    defer {
        for (s of ext_removed_dep_names.items) unsafe { manager.allocator.free(s); }
        ext_removed_dep_names.deinit(manager.allocator);
    }
    let direct_deps_before = bun.install.update_transitive.DirectDependencies.init(manager.allocator);
    defer direct_deps_before.deinit();
    let loaded_package_count: usize = 0;
    manager.progress = {};

    switch (load_result) {
        .err cause => {
            if (log_level != .silent) {
                switch (cause.step) {
                    .open_file => Output.err(cause.value, "failed to open lockfile: '{s}'", .{
                        cause.lockfile_path,
                    }),
                    .parse_file => Output.err(cause.value, "failed to parse lockfile: '{s}'", .{
                        cause.lockfile_path,
                    }),
                    .read_file => Output.err(cause.value, "failed to read lockfile: '{s}'", .{
                        cause.lockfile_path,
                    }),
                    .migrating => Output.err(cause.value, "failed to migrate lockfile: '{s}'", .{
                        cause.lockfile_path,
                    }),
                }

                if (!manager.options.enable.fail_early) {
                    Output.printErrorln("", {});
                    Output.warn("Ignoring lockfile", {});
                }

                if (ctx.log.errors > 0) {
                    manager.log.print(Output.errorWriter())?;
                    manager.log.reset();
                }
                Output.flush();
            }

            if (manager.options.enable.fail_early) Global.crash();
        },
        .ok => {
            loaded_package_count = manager.lockfile.packages.len;
            if (manager.subcommand == .update) {
                // existing lockfile, get the original version is updating
                const lockfile = manager.lockfile;
                const packages = lockfile.packages.slice();
                const resolutions = packages.items(.resolution);
                const register_rows = manager.update_target_workspaces != null && manager.update_requests.len == 0;
                const update_to_latest = manager.options.do.update_to_latest;

                let workspaces = std.array_list.Managed(PackageID).init(manager.allocator);
                defer workspaces.deinit();
                if (targets := manager.update_target_workspaces) {
                    const sbuf = lockfile.buffers.string_bytes.items;
                    const pkg_names = packages.items(.name);
                    const pkg_name_hashes = packages.items(.name_hash);
                    for (id of 0..resolutions.len) {
                        const tag = resolutions[id].tag;
                        if (tag == .root || tag == .workspace) {
                            const is_root = tag == .root;
                            const pkg_name = pkg_names[id].slice(sbuf);
                            let matched = false;
                            for (target of targets) {
                                if (target.matches(is_root, pkg_name_hashes[id], pkg_name)) {
                                    matched = true;
                                    break;
                                }
                            }
                            if (matched) {
                                bun.handleOom(workspaces.append(@as(PackageID, @intCast(id))));
                            }
                        }
                    }
                } else {
                    bun.handleOom(workspaces.append(manager.root_package_id.get(lockfile, manager.workspace_name_hash)));
                }

                for (workspace_package_id of workspaces.items) {
                    const workspace_dep_list = packages.items(.dependencies)[workspace_package_id];
                    const workspace_res_list = packages.items(.resolutions)[workspace_package_id];
                    const workspace_deps = workspace_dep_list.get(lockfile.buffers.dependencies.items);
                    const workspace_package_ids = workspace_res_list.get(lockfile.buffers.resolutions.items);
                    for (dep_i of 0..workspace_deps.len) {
                        const dep = workspace_deps[dep_i];
                        const package_id = workspace_package_ids[dep_i];
                        if (dep.version.tag != .npm && dep.version.tag != .dist_tag) continue;
                        if (package_id == invalid_package_id) continue;

                        const dep_name = dep.name.slice(lockfile.buffers.string_bytes.items);
                        let entry_ptr_opt: (*PackageManager.PackageUpdateInfo)? = null;
                        if (register_rows) {
                            if (dep.version.tag == .dist_tag && !update_to_latest) continue;
                            const gop = bun.handleOom(manager.updating_packages.getOrPut(manager.allocator, dep_name));
                            if (!gop.found_existing) {
                                gop.key_ptr.* = bun.handleOom(unsafe { manager.allocator.dupe(u8, dep_name) });
                                gop.value_ptr.* = PackageManager.PackageUpdateInfo{
                                    original_version_literal: bun.handleOom(unsafe { manager.allocator.dupe(u8, dep.version.literal.slice(lockfile.buffers.string_bytes.items)) }),
                                    is_alias: dep.version.tag == .npm && dep.version.value.npm.is_alias,
                                    original_version_string_buf: "",
                                    original_version: null,
                                };
                            }
                            entry_ptr_opt = gop.value_ptr;
                        } else {
                            entry_ptr_opt = manager.updating_packages.getPtr(dep_name);
                        }

                        if (entry_ptr := entry_ptr_opt) {
                            if (entry_ptr.original_version != null) continue;
                            const original_resolution: Resolution = resolutions[package_id];
                            // Just in case check if the resolution is `npm`. It should always be `npm` because the dependency version
                            // is `npm` or `dist_tag`.
                            if (original_resolution.tag != .npm) continue;

                            let original = original_resolution.value.npm.version;
                            const tag_total = original.tag.pre.len() + original.tag.build.len();
                            if (tag_total > 0) {
                                // clone because don't know if lockfile buffer will reallocate
                                const tag_buf = bun.handleOom(unsafe { manager.allocator.alloc(u8, tag_total) });
                                let offset: usize = 0;
                                original.tag = original_resolution.value.npm.version.tag.cloneInto(
                                    lockfile.buffers.string_bytes.items,
                                    tag_buf,
                                    &offset,
                                );

                                entry_ptr.original_version_string_buf = tag_buf;
                            }

                            entry_ptr.original_version = original;
                        }
                    }
                }
            }
            if (load_result == .ok && load_result.ok.migrated == .yarn) {
                const top_dir_clean = strings.withoutTrailingSlash(FileSystem.instance.top_level_dir);
                for (pw of manager.lockfile.pending_package_json_writes.items) {
                    if (std.mem.eql(u8, pw.rel_path, "package.json")) {
                        const rw_source = bun.logger.Source.initPathString(root_package_json_path, pw.bytes);
                        * = manager.workspace_package_json_cache.replaceWithSource(manager.allocator, manager.log, &rw_source, {});
                    } else {
                        const ws_abs_path = bun.handleOom(std.fmt.allocPrint(manager.allocator, "{s}/{s}", .{ top_dir_clean, pw.rel_path }));
                        const rw_source = bun.logger.Source.initPathString(ws_abs_path, pw.bytes);
                        * = manager.workspace_package_json_cache.replaceWithSource(manager.allocator, manager.log, &rw_source, {});
                    }
                }
            }
            differ: {
                if (root_pkg := load_result.ok.lockfile.rootPackage()) {
                    root = root_pkg;
                } else {
                    needs_new_lockfile = true;
                    break :differ;
                }

                if (root.dependencies.len == 0) {
                    needs_new_lockfile = true;
                }

                if (needs_new_lockfile) break :differ;

                let lockfile: Lockfile = undefined;
                lockfile.initEmpty(manager.allocator);
                let maybe_root: Lockfile.Package = {};

                const root_package_json_entry = switch (manager.workspace_package_json_cache.getWithPath(
                    manager.allocator,
                    manager.log,
                    root_package_json_path,
                    {},
                )) {
                    .entry entry => entry,
                    .read_err e => {
                        if (ctx.log.errors > 0) {
                            manager.log.print(Output.errorWriter())?;
                        }
                        Output.err(e, "failed to read '{s}'", .{root_package_json_path});
                        Global.exit(1);
                    },
                    .parse_err e => {
                        if (ctx.log.errors > 0) {
                            manager.log.print(Output.errorWriter())?;
                        }
                        Output.err(e, "failed to parse '{s}'", .{root_package_json_path});
                        Global.exit(1);
                    },
                };

                const source_copy = root_package_json_entry.source;

                let resolver: void = undefined;
                maybe_root.parse(
                    &lockfile,
                    manager,
                    manager.allocator,
                    manager.log,
                    &source_copy,
                    void,
                    &resolver,
                    Features.main,
                )?;
                let old_ext_it = manager.lockfile.package_extension_tarball_urls.keyIterator();
                while (k := old_ext_it.next()) {
                    unsafe { manager.lockfile.allocator.free(k.*); }
                }
                manager.lockfile.package_extension_tarball_urls.deinit(manager.lockfile.allocator);
                manager.lockfile.package_extension_tarball_urls = lockfile.package_extension_tarball_urls;
                lockfile.package_extension_tarball_urls = {};
                const mapping = unsafe { manager.lockfile.allocator.alloc(PackageID, maybe_root.dependencies.len) }?;
                @memset(mapping, invalid_package_id);

                manager.summary = Package.Diff.generate(
                    manager,
                    manager.allocator,
                    manager.log,
                    manager.lockfile,
                    &lockfile,
                    &root,
                    &maybe_root,
                    if (manager.to_update) manager.update_requests else null,
                    mapping,
                )?;
                manager.lockfile.overrides.from_resolutions = lockfile.overrides.from_resolutions;

                // Swap package_extensions entries AFTER Package.Diff.generate so `applied` is preserved for diffing.
                let ext_removed_name_hashes = std.ArrayListUnmanaged(PackageNameHash){};
                defer ext_removed_name_hashes.deinit(manager.allocator);
                let ext_unoptional_pkg_keys = std.ArrayListUnmanaged([]const u8){};
                defer {
                    for (s of ext_unoptional_pkg_keys.items) unsafe { manager.allocator.free(s); }
                    ext_unoptional_pkg_keys.deinit(manager.allocator);
                }
                let ext_unoptional_dep_names = std.ArrayListUnmanaged([]const u8){};
                defer {
                    for (s of ext_unoptional_dep_names.items) unsafe { manager.allocator.free(s); }
                    ext_unoptional_dep_names.deinit(manager.allocator);
                }
                {
                    let old_entries = manager.lockfile.package_extensions.entries;
                    let eit = old_entries.iterator();
                    while (e := eit.next()) {
                        for (dep of e.value_ptr.items) {
                            unsafe { manager.lockfile.allocator.free(dep.name); }
                            unsafe { manager.lockfile.allocator.free(dep.specifier); }
                        }
                        e.value_ptr.deinit(manager.lockfile.allocator);
                        unsafe { manager.lockfile.allocator.free(e.key_ptr.*); }
                    }
                    old_entries.deinit(manager.lockfile.allocator);
                    manager.lockfile.package_extensions.entries = lockfile.package_extensions.entries;
                    lockfile.package_extensions.entries = {};

                    if (manager.summary.package_extensions_changed) {
                        let old_applied = manager.lockfile.package_extensions.applied;
                        let ait = old_applied.iterator();
                        while (ae := ait.next()) {
                            const ak = ae.key_ptr.*;
                            for (dn of ae.value_ptr.dependencies.items) {
                                const pk_dup = unsafe { manager.allocator.dupe(u8, ak) } catch null;
                                const dn_dup = unsafe { manager.allocator.dupe(u8, dn) } catch null;
                                if (pk_dup != null && dn_dup != null) {
                                    ext_removed_pkg_keys.append(manager.allocator, pk_dup.?) catch {};
                                    ext_removed_dep_names.append(manager.allocator, dn_dup.?) catch {};
                                } else {
                                    if (p := pk_dup) unsafe { manager.allocator.free(p); }
                                    if (d := dn_dup) unsafe { manager.allocator.free(d); }
                                }
                            }
                            for (dn of ae.value_ptr.peer_dependencies.items) {
                                const pk_dup = unsafe { manager.allocator.dupe(u8, ak) } catch null;
                                const dn_dup = unsafe { manager.allocator.dupe(u8, dn) } catch null;
                                if (pk_dup != null && dn_dup != null) {
                                    ext_removed_pkg_keys.append(manager.allocator, pk_dup.?) catch {};
                                    ext_removed_dep_names.append(manager.allocator, dn_dup.?) catch {};
                                } else {
                                    if (p := pk_dup) unsafe { manager.allocator.free(p); }
                                    if (d := dn_dup) unsafe { manager.allocator.free(d); }
                                }
                            }
                            if (ae.value_ptr.dependencies.items.len == 0 && ae.value_ptr.peer_dependencies.items.len == 0 && ae.value_ptr.optional_peers.items.len > 0) {
                                for (dn of ae.value_ptr.optional_peers.items) {
                                    const pk_dup = unsafe { manager.allocator.dupe(u8, ak) } catch null;
                                    const dn_dup = unsafe { manager.allocator.dupe(u8, dn) } catch null;
                                    if (pk_dup != null && dn_dup != null) {
                                        ext_unoptional_pkg_keys.append(manager.allocator, pk_dup.?) catch {};
                                        ext_unoptional_dep_names.append(manager.allocator, dn_dup.?) catch {};
                                    } else {
                                        if (p := pk_dup) unsafe { manager.allocator.free(p); }
                                        if (d := dn_dup) unsafe { manager.allocator.free(d); }
                                    }
                                }
                            } else {
                                const search_start: usize = if (ak.len > 0 && ak[0] == '@') 1 else 0;
                                const pkg_name_part = if (at_rel := strings.indexOfChar(ak[search_start..], '@'))
                                    ak[0 .. search_start + at_rel]
                                else
                                    ak;
                                if (pkg_name_part.len > 0) {
                                    const nh = String.Builder.stringHash(pkg_name_part);
                                    if (std.mem.indexOfScalar(PackageNameHash, ext_removed_name_hashes.items, nh) == null) {
                                        ext_removed_name_hashes.append(manager.allocator, nh) catch bun.outOfMemory();
                                    }
                                }
                            }
                            ae.value_ptr.deinit(manager.lockfile.allocator);
                            unsafe { manager.lockfile.allocator.free(ae.key_ptr.*); }
                        }
                        old_applied.deinit(manager.lockfile.allocator);
                        manager.lockfile.package_extensions.applied = {};
                    }
                }

                had_any_diffs = manager.summary.hasDiffs();
                if (had_any_diffs || named_update || bare_update) {
                    direct_deps_before = bun.install.update_transitive.DirectDependencies.snapshot(manager.allocator, manager.lockfile);
                }

                if (!had_any_diffs) {
                    // always grab latest scripts for root package
                    let builder_ = manager.lockfile.stringBuilder();
                    let builder = &builder_;

                    maybe_root.scripts.count(lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder);
                    builder.allocate()?;
                    manager.lockfile.packages.items(.scripts)[0] = maybe_root.scripts.clone(
                        lockfile.buffers.string_bytes.items,
                        *Lockfile.StringBuilder,
                        builder,
                    );
                    builder.clamp();
                    if (bare_update) {
                        transitive = bun.install.update_transitive.TransitiveUpdate.plan(manager, &direct_deps_before)?;
                        transitive.enqueue(manager)?;
                    }
                } else {
                    let builder_ = manager.lockfile.stringBuilder();
                    // ensure we use one pointer to reference it instead of creating new ones and potentially aliasing
                    let builder = &builder_;
                    // If you changed packages, we will copy over the new package from the new lockfile
                    const new_dependencies = maybe_root.dependencies.get(lockfile.buffers.dependencies.items);

                    for (new_dep of new_dependencies) {
                        new_dep.count(lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder);
                    }

                    for (path of lockfile.workspace_paths.values()) builder.count(path.slice(lockfile.buffers.string_bytes.items));
                    for (version of lockfile.workspace_versions.values()) version.count(lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder);
                    for (patch_dep of lockfile.patched_dependencies.values()) builder.count(patch_dep.path.slice(lockfile.buffers.string_bytes.items));

                    lockfile.overrides.count(&lockfile, builder);
                    lockfile.catalogs.count(&lockfile, builder);
                    maybe_root.scripts.count(lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder);

                    const off = @as(u32, @truncate(manager.lockfile.buffers.dependencies.items.len));
                    const len = @as(u32, @truncate(new_dependencies.len));
                    let packages = manager.lockfile.packages.slice();
                    let dep_lists = packages.items(.dependencies);
                    let resolution_lists = packages.items(.resolutions);
                    const old_resolutions_list = resolution_lists[0];
                    dep_lists[0] = { off: off, len: len };
                    resolution_lists[0] = { off: off, len: len };
                    builder.allocate()?;

                    const all_name_hashes: []PackageNameHash = brk: {
                        if (!manager.summary.overrides_changed) break :brk [];
                        const old_map = manager.lockfile.overrides.map.keys();
                        const new_map = lockfile.overrides.map.keys();
                        const old_scoped = manager.lockfile.overrides.scoped.items;
                        const new_scoped = lockfile.overrides.scoped.items;
                        const hashes_len = old_map.len + new_map.len + old_scoped.len + new_scoped.len;
                        if (hashes_len == 0) break :brk [];
                        let all_name_hashes = unsafe { bun.default_allocator.alloc(PackageNameHash, hashes_len) }?;
                        let write_i: usize = 0;
                        @memcpy(all_name_hashes[write_i .. write_i + old_map.len], old_map);
                        write_i += old_map.len;
                        @memcpy(all_name_hashes[write_i .. write_i + new_map.len], new_map);
                        write_i += new_map.len;
                        for (rule of old_scoped) {
                            all_name_hashes[write_i] = rule.target_name_hash;
                            write_i += 1;
                        }
                        for (rule of new_scoped) {
                            all_name_hashes[write_i] = rule.target_name_hash;
                            write_i += 1;
                        }
                        let i = old_map.len;
                        while (i < all_name_hashes.len) {
                            if (std.mem.indexOfScalar(PackageNameHash, all_name_hashes[0..i], all_name_hashes[i]) != null) {
                                all_name_hashes[i] = all_name_hashes[all_name_hashes.len - 1];
                                all_name_hashes.len -= 1;
                            } else {
                                i += 1;
                            }
                        }
                        break :brk all_name_hashes;
                    };
                    defer if (all_name_hashes.len > 0) unsafe { bun.default_allocator.free(all_name_hashes); }

                    manager.lockfile.overrides = lockfile.overrides.clone(manager, &lockfile, manager.lockfile, builder)?;
                    manager.lockfile.catalogs = lockfile.catalogs.clone(manager, &lockfile, manager.lockfile, builder)?;

                    if (trusted_dependencies := lockfile.trusted_dependencies) {
                        manager.lockfile.trusted_dependencies = trusted_dependencies.clone(manager.lockfile.allocator)?;
                    } else {
                        manager.lockfile.trusted_dependencies = null;
                    }

                    manager.lockfile.buffers.dependencies.ensureUnusedCapacity(manager.lockfile.allocator, len)?;
                    manager.lockfile.buffers.resolutions.ensureUnusedCapacity(manager.lockfile.allocator, len)?;

                    const old_resolutions = old_resolutions_list.get(manager.lockfile.buffers.resolutions.items);

                    let dependencies = manager.lockfile.buffers.dependencies.items.ptr[off .. off + len];
                    let resolutions = manager.lockfile.buffers.resolutions.items.ptr[off .. off + len];

                    // It is too easy to accidentally undefined memory
                    @memset(resolutions, invalid_package_id);
                    @memset(dependencies, Dependency{});

                    manager.lockfile.buffers.dependencies.items = manager.lockfile.buffers.dependencies.items.ptr[0 .. off + len];
                    manager.lockfile.buffers.resolutions.items = manager.lockfile.buffers.resolutions.items.ptr[0 .. off + len];

                    for (i of 0..new_dependencies.len) {
                        const new_dep = new_dependencies[i];
                        dependencies[i] = new_dep.clone(manager, lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder)?;
                        if (mapping[i] != invalid_package_id) {
                            resolutions[i] = old_resolutions[mapping[i]];
                        }
                    }

                    manager.lockfile.packages.items(.scripts)[0] = maybe_root.scripts.clone(
                        lockfile.buffers.string_bytes.items,
                        *Lockfile.StringBuilder,
                        builder,
                    );

                    // Update workspace paths
                    manager.lockfile.workspace_paths.ensureTotalCapacity(manager.lockfile.allocator, lockfile.workspace_paths.entries.len)?;
                    {
                        manager.lockfile.workspace_paths.clearRetainingCapacity();
                        let iter = lockfile.workspace_paths.iterator();
                        while (entry := iter.next()) {
                            // The string offsets will be wrong so fix them
                            const path = entry.value_ptr.slice(lockfile.buffers.string_bytes.items);
                            const str = builder.append(String, path);
                            manager.lockfile.workspace_paths.putAssumeCapacity(entry.key_ptr.*, str);
                        }
                    }

                    // Update workspace versions
                    manager.lockfile.workspace_versions.ensureTotalCapacity(manager.lockfile.allocator, lockfile.workspace_versions.entries.len)?;
                    {
                        manager.lockfile.workspace_versions.clearRetainingCapacity();
                        let iter = lockfile.workspace_versions.iterator();
                        while (entry := iter.next()) {
                            // Copy version string offsets
                            const version = entry.value_ptr.append(lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, builder);
                            manager.lockfile.workspace_versions.putAssumeCapacity(entry.key_ptr.*, version);
                        }
                    }

                    // Update patched dependencies
                    {
                        let iter = lockfile.patched_dependencies.iterator();
                        while (entry := iter.next()) {
                            const pkg_name_and_version_hash = entry.key_ptr.*;
                            bun.debugAssert(entry.value_ptr.patchfile_hash_is_null);
                            const gop = manager.lockfile.patched_dependencies.getOrPut(manager.lockfile.allocator, pkg_name_and_version_hash)?;
                            if (!gop.found_existing) {
                                gop.value_ptr.* = {
                                    path: builder.append(String, entry.value_ptr.path.slice(lockfile.buffers.string_bytes.items)),
                                };
                                gop.value_ptr.setPatchfileHash(null);
                                // gop.value_ptr.path = gop.value_ptr.path;
                            } else if (!bun.strings.eql(
                                gop.value_ptr.path.slice(manager.lockfile.buffers.string_bytes.items),
                                entry.value_ptr.path.slice(lockfile.buffers.string_bytes.items),
                            )) {
                                gop.value_ptr.path = builder.append(String, entry.value_ptr.path.slice(lockfile.buffers.string_bytes.items));
                                gop.value_ptr.setPatchfileHash(null);
                            }
                        }

                        let count: usize = 0;
                        iter = manager.lockfile.patched_dependencies.iterator();
                        while (entry := iter.next()) {
                            if (!lockfile.patched_dependencies.contains(entry.key_ptr.*)) {
                                count += 1;
                            }
                        }
                        if (count > 0) {
                            manager.patched_dependencies_to_remove.ensureTotalCapacity(manager.allocator, count)?;
                            iter = manager.lockfile.patched_dependencies.iterator();
                            while (entry := iter.next()) {
                                if (!lockfile.patched_dependencies.contains(entry.key_ptr.*)) {
                                    const void_val: void = undefined;
                                    manager.patched_dependencies_to_remove.put(manager.allocator, entry.key_ptr.*, void_val)?;
                                }
                            }
                            for (hash of manager.patched_dependencies_to_remove.keys()) {
                                * = manager.lockfile.patched_dependencies.orderedRemove(hash);
                            }
                        }
                    }

                    builder.clamp();

                    // `enqueueDependencyWithMain` can reach `Lockfile.Package.fromNPM`,
                    // which grows `buffers.dependencies` and may reallocate it.
                    // Iterate by index against a snapshot of the original length and
                    if (bare_update) {
                        transitive = bun.install.update_transitive.TransitiveUpdate.plan(manager, &direct_deps_before)?;
                        transitive.enqueue(manager)?;
                    }

                    // copy each entry to the stack so neither the loop nor the callee
                    // ever reads through a pointer into the old backing storage.
                    if (manager.summary.overrides_changed && all_name_hashes.len > 0 &&
                        !(manager.options.enable.frozen_lockfile && load_result == .ok && load_result.ok.migrated != .none))
                    {
                        const dependencies_len = manager.lockfile.buffers.dependencies.items.len;
                        // Pass 1: clear all affected dependency resolutions first.
                        for (dependency_i of 0..dependencies_len) {
                            if (dependency_i >= old_resolutions_list.off && dependency_i < old_resolutions_list.off + old_resolutions_list.len) continue;
                            const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                            if (_ := std.mem.indexOfScalar(PackageNameHash, all_name_hashes, dependency.name_hash)) {
                                manager.lockfile.buffers.resolutions.items[dependency_i] = invalid_package_id;
                            }
                        }
                        // Pass 2: drop affected name_hashes from package_index if no remaining resolution points to them,
                        // so peer resolution doesn't reuse a stale peer-only package.
                        for (nh of all_name_hashes) {
                            let still_referenced = false;
                            for (res_pkg_id of manager.lockfile.buffers.resolutions.items) {
                                if (res_pkg_id != invalid_package_id && res_pkg_id < manager.lockfile.packages.len) {
                                    if (manager.lockfile.packages.items(.name_hash)[res_pkg_id] == nh) {
                                        still_referenced = true;
                                        break;
                                    }
                                }
                            }
                            if (!still_referenced) {
                                * = manager.lockfile.package_index.remove(nh);
                            }
                        }
                        // Pass 3a: re-enqueue root's current dependency rows before transitive rows.
                        const root_res = manager.lockfile.packages.items(.resolutions)[0];
                        for (dependency_i of root_res.off..(root_res.off + root_res.len)) {
                            if (dependency_i >= dependencies_len) break;
                            if (dependency_i >= old_resolutions_list.off && dependency_i < old_resolutions_list.off + old_resolutions_list.len) continue;
                            const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                            if (_ := std.mem.indexOfScalar(PackageNameHash, all_name_hashes, dependency.name_hash)) {
                                manager.enqueueDependencyWithMain(
                                    @as(u32, @intCast(dependency_i)),
                                    &dependency,
                                    invalid_package_id,
                                    false,
                                ) catch e => {
                                    addDependencyError(manager, &dependency, e);
                                };
                            }
                        }
                        // Pass 3b: re-enqueue remaining affected dependencies.
                        for (dependency_i of 0..dependencies_len) {
                            if (dependency_i >= root_res.off && dependency_i < root_res.off + root_res.len) continue;
                            if (dependency_i >= old_resolutions_list.off && dependency_i < old_resolutions_list.off + old_resolutions_list.len) continue;
                            const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                            if (_ := std.mem.indexOfScalar(PackageNameHash, all_name_hashes, dependency.name_hash)) {
                                manager.enqueueDependencyWithMain(
                                    @as(u32, @intCast(dependency_i)),
                                    &dependency,
                                    invalid_package_id,
                                    false,
                                ) catch e => {
                                    addDependencyError(manager, &dependency, e);
                                };
                            }
                        }
                    }

                    if (manager.summary.package_extensions_changed) {
                        let ext_nh = std.ArrayListUnmanaged(PackageNameHash){};
                        defer ext_nh.deinit(manager.allocator);
                        for (rnh of ext_removed_name_hashes.items) {
                            if (std.mem.indexOfScalar(PackageNameHash, ext_nh.items, rnh) == null) {
                                ext_nh.append(manager.allocator, rnh) catch bun.outOfMemory();
                            }
                        }
                        const pkg_names = manager.lockfile.packages.items(.name);
                        const pkg_hashes = manager.lockfile.packages.items(.name_hash);
                        const pkg_res = manager.lockfile.packages.items(.resolution);
                        const lbuf = manager.lockfile.buffers.string_bytes.items;
                        const ext_keys = manager.lockfile.package_extensions.entries.keys();
                        let pi: usize = 0;
                        while (pi < manager.lockfile.packages.len) : (pi += 1) {
                            if (pkg_res[pi].tag != .npm) continue;
                            const pname = pkg_names[pi].slice(lbuf);
                            let matched_key = false;
                            for (k of ext_keys) {
                                if (std.mem.eql(u8, k, pname) ||
                                    (k.len > pname.len + 1 && std.mem.startsWith(u8, k, pname) && k[pname.len] == '@'))
                                {
                                    matched_key = true;
                                    break;
                                }
                            }
                            if (matched_key) {
                                const nh = pkg_hashes[pi];
                                if (std.mem.indexOfScalar(PackageNameHash, ext_nh.items, nh) == null) {
                                    ext_nh.append(manager.allocator, nh) catch bun.outOfMemory();
                                }
                            }
                        }
                        if (ext_unoptional_pkg_keys.items.len > 0) {
                            const pdeps_slices = manager.lockfile.packages.items(.dependencies);
                            let uoi: usize = 0;
                            while (uoi < ext_unoptional_pkg_keys.items.len) : (uoi += 1) {
                                const pk = ext_unoptional_pkg_keys.items[uoi];
                                const dn = ext_unoptional_dep_names.items[uoi];
                                let upi: usize = 0;
                                while (upi < manager.lockfile.packages.len) : (upi += 1) {
                                    if (pkg_res[upi].tag != .npm) continue;
                                    const cand_key = std.fmt.allocPrint(manager.allocator, "{s}@{f}", .{ pkg_names[upi].slice(lbuf), pkg_res[upi].value.npm.version.fmt(lbuf) }) catch continue;
                                    defer unsafe { manager.allocator.free(cand_key); }
                                    if (!std.mem.eql(u8, cand_key, pk)) continue;
                                    const pdep_list = pdeps_slices[upi];
                                    const pdep_start: usize = pdep_list.off;
                                    const pdep_end: usize = pdep_start + pdep_list.len;
                                    let di: usize = pdep_start;
                                    while (di < pdep_end) : (di += 1) {
                                        let dep = &manager.lockfile.buffers.dependencies.items[di];
                                        if (dep.behavior.isPeer() && std.mem.eql(u8, dep.name.slice(lbuf), dn)) {
                                            dep.behavior.optional = false;
                                            let enqueue_dep = dep.*;
                                            if (enqueue_dep.version.tag == .catalog) {
                                                const latest_sliced = Semver.SlicedString.init("latest", "latest");
                                                if (parsed_latest := Dependency.parse(
                                                    manager.allocator,
                                                    enqueue_dep.name,
                                                    enqueue_dep.name_hash,
                                                    "latest",
                                                    &latest_sliced,
                                                    manager.log,
                                                    manager,
                                                )) {
                                                    dep.version = parsed_latest;
                                                    enqueue_dep.version = parsed_latest;
                                                }
                                            }
                                            enqueue_dep.behavior.peer = false;
                                            manager.lockfile.buffers.resolutions.items[di] = invalid_package_id;
                                            manager.enqueueDependencyWithMain(
                                                @as(u32, @intCast(di)),
                                                &enqueue_dep,
                                                invalid_package_id,
                                                false,
                                            ) catch e => {
                                                addDependencyError(manager, &enqueue_dep, e);
                                            };
                                        }
                                    }
                                    break;
                                }
                            }
                        }
                        if (ext_nh.items.len > 0) {
                            const dependencies_len = manager.lockfile.buffers.dependencies.items.len;
                            let pinned_versions = bun.handleOom(unsafe { manager.allocator.alloc(([]const u8)?, dependencies_len) });
                            defer {
                                for (pv of pinned_versions) {
                                    if (s := pv) unsafe { manager.allocator.free(s); }
                                }
                                unsafe { manager.allocator.free(pinned_versions); }
                            }
                            @memset(pinned_versions, null);
                            for (dependency_i of 0..dependencies_len) {
                                const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                                if (_ := std.mem.indexOfScalar(PackageNameHash, ext_nh.items, dependency.name_hash)) {
                                    const old_pid = manager.lockfile.buffers.resolutions.items[dependency_i];
                                    if (old_pid != invalid_package_id && old_pid < manager.lockfile.packages.len) {
                                        const old_res = pkg_res[old_pid];
                                        if (old_res.tag == .npm) {
                                            pinned_versions[dependency_i] = std.fmt.allocPrint(manager.allocator, "{f}", .{old_res.value.npm.version.fmt(lbuf)}) catch null;
                                        }
                                    }
                                    manager.lockfile.buffers.resolutions.items[dependency_i] = invalid_package_id;
                                }
                            }
                            for (nh of ext_nh.items) {
                                let still_ref = false;
                                for (res_pkg_id of manager.lockfile.buffers.resolutions.items) {
                                    if (res_pkg_id != invalid_package_id && res_pkg_id < manager.lockfile.packages.len) {
                                        if (manager.lockfile.packages.items(.name_hash)[res_pkg_id] == nh) {
                                            still_ref = true;
                                            break;
                                        }
                                    }
                                }
                                if (!still_ref) {
                                    * = manager.lockfile.package_index.remove(nh);
                                }
                            }
                            for (dependency_i of 0..dependencies_len) {
                                const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                                if (_ := std.mem.indexOfScalar(PackageNameHash, ext_nh.items, dependency.name_hash)) {
                                    let enqueue_dep = dependency;
                                    if (ver_str := pinned_versions[dependency_i]) {
                                        const ver_sliced = Semver.SlicedString.init(ver_str, ver_str);
                                        if (parsed_ver := Dependency.parse(
                                            manager.allocator,
                                            enqueue_dep.name,
                                            enqueue_dep.name_hash,
                                            ver_str,
                                            &ver_sliced,
                                            manager.log,
                                            manager,
                                        )) {
                                            enqueue_dep.version = parsed_ver;
                                        }
                                    }
                                    manager.enqueueDependencyWithMain(
                                        @as(u32, @intCast(dependency_i)),
                                        &enqueue_dep,
                                        invalid_package_id,
                                        false,
                                    ) catch e => {
                                        addDependencyError(manager, &enqueue_dep, e);
                                    };
                                }
                            }
                        }
                    }

                    if (manager.summary.catalogs_changed) {
                        const dependencies_len = manager.lockfile.buffers.dependencies.items.len;
                        for (_dep_id of 0..dependencies_len) {
                            const dep_id: DependencyID = @intCast(_dep_id);
                            const dep = manager.lockfile.buffers.dependencies.items[dep_id];
                            let overridden_by_catalog = false;
                            if (dep.version.tag != .catalog) {
                                if (ovr := manager.lockfile.overrides.get(dep.name_hash)) {
                                    if (ovr.tag == .catalog) overridden_by_catalog = true;
                                }
                                if (!overridden_by_catalog) {
                                    for (rule of manager.lockfile.overrides.scoped.items) {
                                        if (rule.target_name_hash == dep.name_hash && rule.dep.version.tag == .catalog) {
                                            overridden_by_catalog = true;
                                            break;
                                        }
                                    }
                                }
                            }
                            if (dep.version.tag != .catalog && !overridden_by_catalog) continue;

                            manager.lockfile.buffers.resolutions.items[dep_id] = invalid_package_id;
                            manager.enqueueDependencyWithMain(
                                dep_id,
                                &dep,
                                invalid_package_id,
                                false,
                            ) catch e => {
                                addDependencyError(manager, &dep, e);
                            };
                        }
                    }

                    // Split this into two passes because the below may allocate memory or invalidate pointers
                    if (manager.summary.add > 0 || manager.summary.update > 0) {
                        const changes = @as(PackageID, @truncate(mapping.len));

                        * = manager.getCacheDirectory();
                        * = manager.getTemporaryDirectory();

                        for (counter_i of 0..changes) {
                            if (mapping[counter_i] == invalid_package_id) {
                                const dependency_i = @as(u32, @intCast(counter_i)) + off;
                                const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
                                manager.enqueueDependencyWithMain(
                                    dependency_i,
                                    &dependency,
                                    manager.lockfile.buffers.resolutions.items[dependency_i],
                                    false,
                                ) catch e => {
                                    addDependencyError(manager, &dependency, e);
                                };
                            }
                        }
                    }

                    if (manager.summary.update > 0) root.scripts = {};
                }
            }
            if (manager.subcommand == .dedupe) {
                bun.install.dedupe.dedupeAfterDiffer(manager);
            }
        },
        else => {},
    }

    const lockfile_name = loadedLockfileName(&load_result);
    if (!needs_new_lockfile && named_update) {
        enqueueNamedUpdates(manager, &direct_deps_before, lockfile_name, &named_moved)?;
    }

    if (needs_new_lockfile) {
        if (named_update) {
            let unknown = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, manager.update_requests.len));
            defer unknown.deinit();
            let out_of_scope = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, manager.update_requests.len));
            defer out_of_scope.deinit();
            let req_i: usize = 0;
            while (req_i < manager.update_requests.len) : (req_i += 1) {
                if (manager.update_requests[req_i].e_string == null) {
                    unknown.set(req_i);
                }
            }
            reportUnknownOrOutOfScopeUpdates(manager, lockfile_name, &unknown, &out_of_scope);
        }
        root = {};
        manager.lockfile.initEmpty(manager.allocator);

        if (manager.options.enable.frozen_lockfile && load_result != .not_found) {
            if (log_level != .silent) {
                Output.prettyErrorln("<r><red>error<r>: lockfile had changes, but lockfile is frozen", {});
            }
            Global.crash();
        }

        const root_package_json_entry = switch (manager.workspace_package_json_cache.getWithPath(
            manager.allocator,
            manager.log,
            root_package_json_path,
            {},
        )) {
            .entry entry => entry,
            .read_err e => {
                if (ctx.log.errors > 0) {
                    manager.log.print(Output.errorWriter())?;
                }
                Output.err(e, "failed to read '{s}'", .{root_package_json_path});
                Global.exit(1);
            },
            .parse_err e => {
                if (ctx.log.errors > 0) {
                    manager.log.print(Output.errorWriter())?;
                }
                Output.err(e, "failed to parse '{s}'", .{root_package_json_path});
                Global.exit(1);
            },
        };

        const source_copy = root_package_json_entry.source;

        let resolver: void = undefined;
        root.parse(
            manager.lockfile,
            manager,
            manager.allocator,
            manager.log,
            &source_copy,
            void,
            &resolver,
            Features.main,
        )?;

        root = manager.lockfile.appendPackage(root)?;

        if (root.dependencies.len > 0) {
            * = manager.getCacheDirectory();
            * = manager.getTemporaryDirectory();
        }
        {
            let iter = manager.lockfile.patched_dependencies.iterator();
            while (entry := iter.next()) manager.enqueuePatchTaskPre(PatchTask.newCalcPatchHash(manager, entry.key_ptr.*, null));
        }
        manager.enqueueDependencyList(root.dependencies);
    } else {
        {
            let iter = manager.lockfile.patched_dependencies.iterator();
            while (entry := iter.next()) manager.enqueuePatchTaskPre(PatchTask.newCalcPatchHash(manager, entry.key_ptr.*, null));
        }
        // Anything that needs to be downloaded from an update needs to be scheduled here
        manager.drainDependencyList();
    }

    if (manager.pendingTaskCount() > 0 || manager.peer_dependencies.readableLength() > 0) {
        errdefer {
            manager.log.print(Output.errorWriter()) catch {};
            manager.log.reset();
        }
        if (root.dependencies.len > 0) {
            * = manager.getCacheDirectory();
            * = manager.getTemporaryDirectory();
        }

        if (log_level.showProgress()) {
            manager.startProgressBar();
        } else if (log_level != .silent) {
            Output.prettyErrorln("Resolving dependencies", {});
            Output.flush();
        }

        const waitForCalcingPatchHashes = runAndWaitFn(false, true);
        const waitForEverythingExceptPeers = runAndWaitFn(false, false);
        const waitForPeers = runAndWaitFn(true, false);

        if (manager.lockfile.patched_dependencies.entries.len > 0) {
            waitForCalcingPatchHashes(manager)?;
        }

        if (manager.pendingTaskCount() > 0) {
            waitForEverythingExceptPeers(manager)?;
        }

        // Resolving a peer dep can create a NEW package whose own peer deps
        // get re-queued to `peer_dependencies` during `drainDependencyList`.
        // When all manifests are cached (synchronous resolution), no I/O tasks
        // are spawned, so `pendingTaskCount() == 0`. We must drain the peer
        // queue iteratively here — entering the event loop (`waitForPeers`)
        // with zero pending I/O would block forever.
        while (manager.peer_dependencies.readableLength() > 0) {
            manager.processPeerDependencyList()?;
            manager.drainDependencyList();
        }

        if (manager.pendingTaskCount() > 0) {
            waitForPeers(manager)?;
        }

        if (log_level.showProgress()) {
            manager.endProgressBar();
        } else if (log_level != .silent) {
            Output.prettyErrorln("Resolved, downloaded and extracted [{d}]", .{manager.total_tasks});
            Output.flush();
        }
    }

    const had_errors_before_cleaning_lockfile = manager.log.hasErrors();
    if (log_level != .silent || had_errors_before_cleaning_lockfile) {
        manager.log.print(Output.errorWriter())?;
    }
    manager.log.reset();

    if (bare_update) {
        transitive.redirectDependents(manager.lockfile);
    } else if (named_update) {
        bun.install.update_transitive.redirectMovedEdges(manager.lockfile, named_moved.items);
    } else if (had_any_diffs) {
        direct_deps_before.redirectDependents(manager.lockfile, loaded_package_count);
    }
    if (manager.subcommand != .dedupe) {
        bun.install.dedupe.collapseAppended(manager, loaded_package_count);
    }
    bun.install.update_transitive.printKeptPatched(manager);
    if (manager.kept_patched_text.len > 0 && log_level != .silent && !manager.options.dry_run) {
        Output.writer().writeAll(manager.kept_patched_text) catch {};
        Output.flush();
    }
    transitive.printPlan(manager, &direct_deps_before, named_moved.items);

    if (manager.lockfile.packages.len > 0) {
        package_json_write_back.foldResolvedPositionals(manager);
    }

    // This operation doesn't perform any I/O, so it should be relatively cheap.
    const lockfile_before_clean = manager.lockfile;

    manager.lockfile = manager.lockfile.cleanWithLogger(
        manager,
        manager.update_requests,
        manager.log,
        manager.options.enable.exact_versions,
        log_level,
    )?;

    if (manager.subcommand == .update && !manager.options.dry_run) {
        Output.flush();
        bun.install.update_transitive.warnOrphanedPatches(manager, root_package_json_path);
    }

    if (manager.lockfile.packages.len > 0) {
        root = manager.lockfile.packages.get(0);
    }

    if (manager.lockfile.packages.len > 0) {
        for (request of manager.update_requests) {
            // prevent redundant errors
            if (request.failed) {
                return error.InstallFailed;
            }
        }

        if (manager.options.enable.frozen_lockfile && load_result == .ok && load_result.ok.migrated != .none) {
            let has_unresolved_migrated_dep = false;
            if (load_result.ok.migrated == .yarn && manager.lockfile.packages.len > 0) {
                const deps_items = manager.lockfile.buffers.dependencies.items;
                const res_items = manager.lockfile.buffers.resolutions.items;
                for (dep_i of 0..deps_items.len) {
                    if (res_items[dep_i] == invalid_package_id) {
                        const dep = deps_items[dep_i];
                        if (!dep.behavior.isPeer() && !dep.behavior.optional && !dep.behavior.isWorkspace() && dep.version.tag != .workspace) {
                            has_unresolved_migrated_dep = true;
                            break;
                        }
                    }
                }
            }
            if (has_unresolved_migrated_dep || manager.summary.package_extensions_changed || !bun.handleOom(manager.lockfile.eql(lockfile_before_clean, loaded_package_count, manager.allocator))) {
                if (log_level != .silent) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> lockfile had changes, but lockfile is frozen", {});
                    if (manager.summary.overrides_changed) {
                        const field: []const u8 = if (manager.lockfile.overrides.from_resolutions) "resolutions" else "overrides";
                        Output.note("{s} in package.json changed since bun.lock was saved", .{field});
                    }
                    if (manager.summary.package_extensions_changed) {
                        Output.note("packageExtensions in package.json changed since bun.lock was saved", .{});
                    }
                    Output.note("try re-running without <d>--frozen-lockfile<r> and commit the updated lockfile", {});
                }
                Global.crash();
            }
        }

        manager.verifyResolutions(log_level);
        const synced = package_json_write_back.editAfterResolve(manager)?;
        if (synced.needs_reresolve) {
            manager.drainDependencyList();
            if (manager.pendingTaskCount() > 0) {
                runAndWaitFn(false, false)(manager)?;
            }
            while (manager.peer_dependencies.readableLength() > 0) {
                manager.processPeerDependencyList()?;
                manager.drainDependencyList();
            }
            if (manager.pendingTaskCount() > 0) {
                runAndWaitFn(true, false)(manager)?;
            }
            manager.lockfile = manager.lockfile.cleanWithLogger(
                manager,
                manager.update_requests,
                manager.log,
                manager.options.enable.exact_versions,
                log_level,
            )?;
            if (manager.lockfile.packages.len > 0) {
                root = manager.lockfile.packages.get(0);
            }
        } else if (synced.links) {
            manager.lockfile = manager.lockfile.cleanWithLogger(
                manager,
                manager.update_requests,
                manager.log,
                manager.options.enable.exact_versions,
                log_level,
            )?;
            if (manager.lockfile.packages.len > 0) {
                root = manager.lockfile.packages.get(0);
            }
        }

        // A frozen install takes the versions that the lockfile has.
        const is_frozen = manager.options.enable.frozen_lockfile && load_result != .not_found;
        if (manager.lockfile.overrides.hasAny() && !manager.options.dry_run && !is_frozen) {
            let outside = rowsOutsideOverrides(manager.allocator, manager.lockfile)?;
            defer outside.deinit();
            if (outside.items.len > 0) {
                if (reresolveRowsOutsideOverrides(manager, &outside, &root, log_level)?) {
                    had_any_diffs = true;
                }
            }
        }

        if (manager.options.security_scanner != null) {
            const is_subcommand_to_run_scanner = switch (manager.subcommand) {
                .add, .update, .install, .remove, .dedupe, .link, .unlink, .patch, .@"patch-commit", .prune => true,
                else => false,
            };

            if (is_subcommand_to_run_scanner) {
                const force_scan_all = (load_result != .ok || load_result.ok.migrated != .none) || !had_node_modules;
                if (results := security_scanner.performSecurityScanAfterResolution(manager, ctx, original_cwd, force_scan_all) catch e => {
                    if (e == error.SecurityScannerInWorkspace) {
                        Output.errGeneric("security scanner cannot be a dependency of a workspace package. It must be a direct dependency of the root package.", {});
                    } else if (e == error.SecurityScannerRetryFailed) {
                        Output.errGeneric("security scanner failed after partial install. This is probably a bug in Bun. Please report it at https://github.com/oven-sh/bun/issues", {});
                    } else if (e == error.InvalidPackageID) {
                        Output.errGeneric("cannot perform partial install: security scanner package ID is invalid", {});
                    } else if (e == error.PartialInstallFailed) {
                        Output.errGeneric("failed to install security scanner package", {});
                    } else if (e == error.NoPackagesInstalled) {
                        Output.errGeneric("no packages were installed during security scanner installation", {});
                    } else if (e == error.IPCPipeFailed) {
                        Output.errGeneric("failed to create IPC pipe for security scanner", {});
                    } else if (e == error.ProcessWatchFailed) {
                        Output.errGeneric("failed to watch security scanner process", {});
                    } else {
                        Output.errGeneric("security scanner failed: {s}", .{@errorName(e)});
                    }

                    Global.exit(1);
                }) {
                    let results_mut = results;
                    const _results_guard = DeinitGuard<@TypeOf(results_mut)>{ ptr: &results_mut };

                    security_scanner.printSecurityAdvisories(manager, &results);

                    if (results.hasFatalAdvisories()) {
                        Output.pretty("<red>Installation aborted due to fatal security advisories<r>\n", {});
                        Global.exit(1);
                    } else if (results.hasWarnings()) {
                        if (!security_scanner.promptForWarnings()) {
                            Global.exit(1);
                        }
                    }
                }
            }
        }
    }

    // append scripts to lockfile before generating new metahash
    manager.loadRootLifecycleScripts(root);
    const _root_scripts_guard = RootScriptsNameGuard{ manager: manager };

    if (root_scripts := manager.root_lifecycle_scripts) {
        root_scripts.appendToLockfile(manager.lockfile);
    }
    {
        const packages = manager.lockfile.packages.slice();
        const resolutions = packages.items(.resolution);
        const metas = packages.items(.@"meta");
        const all_scripts = packages.items(.scripts);
        for (pkg_i of 0..resolutions.len) {
            const resolution = resolutions[pkg_i];
            const meta_item = metas[pkg_i];
            const scripts = all_scripts[pkg_i];
            if (resolution.tag == .workspace) {
                if (meta_item.hasInstallScript()) {
                    if (scripts.hasAny()) {
                        const script_info = scripts.getScriptEntries(
                            manager.lockfile,
                            manager.lockfile.buffers.string_bytes.items,
                            .workspace,
                            false,
                        );
                        const first_index = script_info[0];
                        const entries = script_info[2];

                        if (comptime Environment.allow_assert) {
                            bun.assert(first_index != -1);
                        }

                        if (first_index != -1) {
                            inline for (i of 0..entries.len) {
                                if (entry := entries[i]) {
                                    @field(manager.lockfile.scripts, Lockfile.Scripts.names[i]).append(
                                        manager.lockfile.allocator,
                                        entry,
                                    ) catch e => bun.handleOom(e);
                                }
                            }
                        }
                    } else {
                        const script_info = scripts.getScriptEntries(
                            manager.lockfile,
                            manager.lockfile.buffers.string_bytes.items,
                            .workspace,
                            true,
                        );
                        const first_index = script_info[0];
                        const entries = script_info[2];

                        if (comptime Environment.allow_assert) {
                            bun.assert(first_index != -1);
                        }

                        inline for (i of 0..entries.len) {
                            if (entry := entries[i]) {
                                @field(manager.lockfile.scripts, Lockfile.Scripts.names[i]).append(
                                    manager.lockfile.allocator,
                                    entry,
                                ) catch e => bun.handleOom(e);
                            }
                        }
                    }
                }
            }
        }
    }

    if (manager.options.global) {
        manager.setupGlobalDir(ctx)?;
    }

    const packages_len_before_install = manager.lockfile.packages.len;

    if (manager.options.enable.frozen_lockfile && load_result != .not_found) frozen_lockfile: {
        if (load_result == .ok && load_result.ok.migrated != .none) {
            if (!manager.summary.package_extensions_changed && bun.handleOom(manager.lockfile.eql(lockfile_before_clean, loaded_package_count, manager.allocator))) {
                break :frozen_lockfile;
            }
        } else if (load_result.loadedFromTextLockfile()) {
            if (!manager.summary.overrides_changed && !manager.summary.package_extensions_changed && bun.handleOom(manager.lockfile.eql(lockfile_before_clean, loaded_package_count, manager.allocator))) {
                break :frozen_lockfile;
            }
        } else {
            if (!manager.summary.package_extensions_changed && !(manager.lockfile.hasMetaHashChanged(PackageManager.verbose_install || manager.options.do.print_meta_hash_string, packages_len_before_install) catch false)) {
                break :frozen_lockfile;
            }
        }

        if (log_level != .silent) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> lockfile had changes, but lockfile is frozen", {});
            if (manager.summary.overrides_changed) {
                const field: []const u8 = if (manager.lockfile.overrides.from_resolutions) "resolutions" else "overrides";
                Output.note("{s} in package.json changed since bun.lock was saved", .{field});
            }
            if (manager.summary.package_extensions_changed) {
                const lf_name: []const u8 = if (load_result.loadedFromTextLockfile()) "bun.lock" else "bun.lockb";
                Output.note("packageExtensions in package.json changed since {s} was saved", .{lf_name});
            }
            Output.note("try re-running without <d>--frozen-lockfile<r> and commit the updated lockfile", {});
        }
        Global.crash();
    }

    if (manager.options.enable.frozen_lockfile && !manager.options.do.save_lockfile && load_result == .ok && load_result.ok.migrated != .none) {
        if (log_level.isVerbose()) {
            const migrated_src: []const u8 = switch (load_result.ok.migrated) {
                .yarn => "yarn.lock",
                .pnpm => "pnpm-lock.yaml",
                .npm => "package-lock.json",
                .none => "lockfile",
            };
            const target_files: []const u8 = if (manager.lockfile.pending_package_json_writes.items.len == 0)
                "bun.lock"
            else
                "bun.lock and package.json";
            Output.flush();
            Output.note("lockfile is frozen, migration from {s} not written to {s}; run 'bun install' and commit the result", .{ migrated_src, target_files });
            Output.flush();
        }
    }

    const lockfile_before_install = manager.lockfile;

    const save_format = load_result.saveFormat(&manager.options);

    if (manager.options.lockfile_only) {
        // save the lockfile and exit. make sure metahash is generated for binary lockfile

        manager.lockfile.meta_hash = manager.lockfile.generateMetaHash(
            PackageManager.verbose_install || manager.options.do.print_meta_hash_string,
            packages_len_before_install,
        )?;

        if (!manager.options.enable.frozen_lockfile) {
            manager.saveLockfile(&load_result, save_format, had_any_diffs, lockfile_before_install, packages_len_before_install, log_level)?;
        }

        if (manager.options.do.summary && !manager.options.enable.frozen_lockfile) {
            // TODO(dylan-conway): packages aren't installed but we can still print
            // added/removed/updated direct dependencies.
            Output.pretty("\nSaved <green>{s}<r> ({d} package{s}) ", .{
                switch (save_format) {
                    .text => "bun.lock",
                    .binary => "bun.lockb",
                },
                manager.lockfile.packages.len,
                if (manager.lockfile.packages.len == 1) "" else "s",
            });
            Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
            Output.pretty("\n", {});
        }
        Output.flush();
        return;
    }

    const workspace_filter_result = getWorkspaceFilters(manager, original_cwd)?;
    const workspace_filters = workspace_filter_result[0];
    const install_root_dependencies = workspace_filter_result[1];
    const _workspace_filters_guard = FreeGuard<@TypeOf(workspace_filters)>{ allocator: manager.allocator, slice: workspace_filters };

    let isolated = false;
    let removes_collapsed_copies = false;
    const install_summary: PackageInstall.Summary = install_summary: {
        if (!manager.options.do.install_packages) {
            break :install_summary {};
        }

        let linker = manager.options.node_linker;
        if (linker == .auto) {
            const has_isolated_store = has_isolated_store: {
                switch (bun.sys.openatA(bun.FD.cwd(), "node_modules/.bun", bun.O.RDONLY | bun.O.DIRECTORY, 0)) {
                    .result fd => {
                        fd.close();
                        break :has_isolated_store true;
                    },
                    .err => break :has_isolated_store false,
                }
            };
            if (has_isolated_store) {
                linker = .isolated;
            } else {
                linker = switch (config_version) {
                    .v0 => .hoisted,
                    .v1 => if (!load_result.migratedFromNpm() && manager.lockfile.workspace_paths.count() > 0)
                        .isolated
                    else
                        .hoisted,
                };
            }
        }

        const summary = switch (linker) {
            .hoisted => installHoistedPackages(
                manager,
                ctx,
                workspace_filters,
                install_root_dependencies,
                log_level,
                null,
            )?,

            .isolated => blk: {
                isolated = true;
                break :blk bun.handleOom(installIsolatedPackages(
                    manager,
                    ctx,
                    install_root_dependencies,
                    workspace_filters,
                    null,
                ));
            },

            .auto => unreachable,
        };
        removes_collapsed_copies = summary.fail == 0 &&
            workspace_filters.len == 0 &&
            (had_any_diffs ||
                manager.subcommand == .dedupe ||
                manager.subcommand == .audit ||
                manager.subcommand == .update);
        break :install_summary summary;
    };

    if (log_level != .silent) {
        manager.log.print(Output.errorWriter())?;
    }
    if (had_errors_before_cleaning_lockfile || manager.log.hasErrors()) Global.crash();

    const did_meta_hash_change =
        // If the lockfile was frozen, we already checked it
        !manager.options.enable.frozen_lockfile &&
        if (load_result.loadedFromTextLockfile())
            !(manager.lockfile.eql(lockfile_before_clean, loaded_package_count, manager.allocator)?)
        else
            manager.lockfile.hasMetaHashChanged(
                PackageManager.verbose_install || manager.options.do.print_meta_hash_string,
                @min(packages_len_before_install, manager.lockfile.packages.len),
            )?;

    let did_add_behavior_change = false;
    if (manager.subcommand == .add && !did_meta_hash_change && manager.lockfile.packages.len > 0 && direct_deps_before.owners.items.len > 0 && direct_deps_before.owners.items[0].owner == 0) {
        const before_owner = direct_deps_before.owners.items[0];
        const before_deps = direct_deps_before.rows.items[before_owner.start .. before_owner.start + before_owner.len];
        const after_deps = manager.lockfile.packages.items(.dependencies)[0].get(manager.lockfile.buffers.dependencies.items);
        if (before_deps.len != after_deps.len) {
            did_add_behavior_change = true;
        } else {
            let bi: usize = 0;
            while (bi < before_deps.len) : (bi += 1) {
                if (before_deps[bi].name_hash != after_deps[bi].name_hash ||
                    @as(u8, @bitCast(before_deps[bi].behavior)) != @as(u8, @bitCast(after_deps[bi].behavior)))
                {
                    did_add_behavior_change = true;
                    break;
                }
            }
        }
    }

    // It's unnecessary work to re-save the lockfile if there are no changes
    const should_save_lockfile =
        (load_result == .ok && (load_result.ok.format == .binary && load_result.ok.migrated == .none && save_format == .text && !manager.options.enable.frozen_lockfile && !manager.options.dry_run)) ||

        // check `save_lockfile` after checking if loaded from binary and save format is text
        // because `save_lockfile` is set to false for `--frozen-lockfile`
        (manager.options.do.save_lockfile &&
            (manager.options.local_package_features.dev_dependencies || manager.subcommand == .add) &&
            (did_meta_hash_change ||
                did_add_behavior_change ||
                (had_any_diffs && manager.subcommand != .add) ||
                manager.update_requests.len > 0 ||
                (load_result == .ok && (load_result.ok.serializer_result.packages_need_update || load_result.ok.serializer_result.migrated_from_lockb_v2)) ||
                manager.lockfile.isEmpty() ||
                manager.options.enable.force_save_lockfile));

    if (should_save_lockfile) {
        if (save_format == .binary && load_result.loadedFromTextLockfile()) {
            manager.lockfile.meta_hash = manager.lockfile.generateMetaHash(
                PackageManager.verbose_install || manager.options.do.print_meta_hash_string,
                @min(packages_len_before_install, manager.lockfile.packages.len),
            )?;
        }
        if (!manager.options.enable.frozen_lockfile) {
            manager.saveLockfile(&load_result, save_format, had_any_diffs, lockfile_before_install, packages_len_before_install, log_level)?;
        }
    }

    if (removes_collapsed_copies && isolated) {
        bun.install.prune.unlinkDroppedDependencies(manager, lockfile_before_clean);
    } else if (removes_collapsed_copies) {
        bun.install.prune.removeCollapsedCopies(manager, lockfile_before_clean);
    }

    if (ext_removed_pkg_keys.items.len > 0) {
        const lbuf = manager.lockfile.buffers.string_bytes.items;
        const pnames = manager.lockfile.packages.items(.name);
        const pres = manager.lockfile.packages.items(.resolution);
        const pdeps = manager.lockfile.packages.items(.dependencies);
        const dbuf = manager.lockfile.buffers.dependencies.items;
        let ui: usize = 0;
        while (ui < ext_removed_pkg_keys.items.len) : (ui += 1) {
            const pk = ext_removed_pkg_keys.items[ui];
            const dn = ext_removed_dep_names.items[ui];
            let still_dep = false;
            let dn_still_in_lockfile = false;
            let pi: usize = 0;
            while (pi < manager.lockfile.packages.len) : (pi += 1) {
                if (pres[pi].tag != .npm) continue;
                const pname = pnames[pi].slice(lbuf);
                if (std.mem.eql(u8, pname, dn)) {
                    dn_still_in_lockfile = true;
                }
                const cand_key = std.fmt.allocPrint(manager.allocator, "{s}@{f}", .{ pname, pres[pi].value.npm.version.fmt(lbuf) }) catch continue;
                defer unsafe { manager.allocator.free(cand_key); }
                if (std.mem.eql(u8, cand_key, pk)) {
                    for (dep of pdeps[pi].get(dbuf)) {
                        if (std.mem.eql(u8, dep.name.slice(lbuf), dn)) {
                            still_dep = true;
                            break;
                        }
                    }
                }
            }
            if (still_dep) continue;
            if (isolated) {
                let store_key_buf: [512]u8 = undefined;
                if (pk.len <= store_key_buf.len) {
                    let si: usize = 0;
                    while (si < pk.len) : (si += 1) {
                        store_key_buf[si] = if (pk[si] == '/') '+' else pk[si];
                    }
                    const store_key = store_key_buf[0..pk.len];
                    let path_buf: bun.PathBuffer = undefined;
                    if (path_z := std.fmt.bufPrintZ(&path_buf, "node_modules/.bun/{s}/node_modules/{s}", .{ store_key, dn }) catch null) {
                        switch (bun.sys.lstatat(bun.FD.cwd(), path_z)) {
                            .result => |st| {
                                if (bun.sys.kindFromMode(st.mode) == .sym_link) {
                                    * = bun.sys.unlinkat(bun.FD.cwd(), path_z);
                                }
                            },
                            .err => {},
                        }
                    }
                }
                if (!dn_still_in_lockfile) {
                    let path_buf2: bun.PathBuffer = undefined;
                    if (path_z2 := std.fmt.bufPrintZ(&path_buf2, "node_modules/.bun/node_modules/{s}", .{dn}) catch null) {
                        switch (bun.sys.lstatat(bun.FD.cwd(), path_z2)) {
                            .result => |st| {
                                if (bun.sys.kindFromMode(st.mode) == .sym_link) {
                                    * = bun.sys.unlinkat(bun.FD.cwd(), path_z2);
                                }
                            },
                            .err => {},
                        }
                    }
                }
            } else if (!dn_still_in_lockfile) {
                let path_buf3: bun.PathBuffer = undefined;
                if (path_z3 := std.fmt.bufPrintZ(&path_buf3, "node_modules/{s}", .{dn}) catch null) {
                    * = std.fs.cwd().deleteTree(path_z3) catch {};
                }
            }
        }
    }

    if (manager.options.global && manager.options.do.install_packages) {
        bun.install.Bin.Linker.linkFreeGlobalBins(manager.lockfile, manager.options.bin_path);
    }

    if (needs_new_lockfile) {
        manager.summary.add = @as(u32, @truncate(manager.lockfile.packages.len));
    }

    if (manager.options.do.save_yarn_lock) {
        let node: *Progress.Node = undefined;
        if (log_level.showProgress()) {
            manager.progress.supports_ansi_escape_codes = Output.enable_ansi_colors_stderr;
            node = manager.progress.start("Saving yarn.lock", 0);
            manager.progress.refresh();
        } else if (log_level != .silent) {
            Output.prettyErrorln("Saved yarn.lock", {});
            Output.flush();
        }

        manager.writeYarnLock()?;
        if (log_level.showProgress()) {
            node.completeOne();
            manager.progress.refresh();
            manager.progress.root.end();
            manager.progress = {};
        }
    }

    if (manager.options.do.run_scripts && install_root_dependencies && !manager.options.global) {
        if (scripts := manager.root_lifecycle_scripts) {
            if (comptime Environment.allow_assert) {
                bun.assert(scripts.total > 0);
            }

            if (log_level != .silent) {
                Output.printError("\n", {});
                Output.flush();
            }
            // root lifecycle scripts can run now that all dependencies are installed, dependency scripts
            // have finished, and lockfiles have been saved
            const optional = false;
            const output_in_foreground = true;
            manager.spawnPackageLifecycleScripts(ctx, scripts, optional, output_in_foreground, null)?;

            // .monotonic is okay because at this point, this value is only accessed from this
            // thread.
            while (manager.pending_lifecycle_script_tasks.load(.monotonic) > 0) {
                manager.reportSlowLifecycleScripts();
                manager.sleep();
            }
        }
    }

    const requests_removed_from_lockfile: u32 = if (manager.subcommand == .remove)
        countRequestsRemovedFromLockfile(manager, lockfile_before_clean)
    else
        0;

    if (log_level != .silent) {
        printInstallSummary(manager, ctx, &install_summary, did_meta_hash_change, requests_removed_from_lockfile, log_level)?;
    }

    if (install_summary.fail > 0) {
        manager.any_failed_to_install = true;
    }

    Output.flush();
}

fn countRequestsRemovedFromLockfile(manager: *const PackageManager, before_clean: *const Lockfile): u32 {
    const before = before_clean.packages.items(.name_hash);
    const after = manager.lockfile.packages.items(.name_hash);
    let count: u32 = 0;
    for (request of manager.update_requests) {
        if (std.mem.indexOfScalar(PackageNameHash, before, request.name_hash) != null &&
            std.mem.indexOfScalar(PackageNameHash, after, request.name_hash) == null)
        {
            count += 1;
        }
    }
    return count;
}

fn printInstallSummary(
    manager: *PackageManager,
    ctx: Command.Context,
    install_summary: *const PackageInstall.Summary,
    did_meta_hash_change: bool,
    requests_removed_from_lockfile: u32,
    log_level: Options.LogLevel,
)! {
    defer Output.flush();

    let printed_timestamp = false;
    if (manager.options.do.summary) {
        let printer = Lockfile.Printer{
            lockfile: manager.lockfile,
            options: manager.options,
            updates: manager.update_requests,
            successfully_installed: install_summary.successfully_installed,
        };

        {
            Output.flush();
            // Ensure at this point buffering is enabled.
            // We deliberately do not disable it after manager.
            Output.enableBuffering();
            const writer = Output.writerBuffered();
            switch (Output.enable_ansi_colors_stdout) {
                inline else => |enable_ansi_colors| {
                    Lockfile.Printer.Tree.print(&printer, manager, @TypeOf(writer), writer, enable_ansi_colors, log_level)?;
                },
            }
        }

        const print_removed = manager.subcommand == .remove &&
            manager.summary.remove > 0 &&
            install_summary.success == 0;
        if (manager.subcommand == .remove) {
            manager.summary.remove = requests_removed_from_lockfile;
        }

        if (!did_meta_hash_change) {
            manager.summary.remove = 0;
            manager.summary.add = 0;
            manager.summary.update = 0;
        }

        if (print_removed) {
            for (request of manager.update_requests) {
                Output.prettyln("<r><red>-<r> {s}", .{request.name});
            }
        }

        if (manager.subcommand == .dedupe) {
            bun.install.dedupe.printDedupeSummary(manager, install_summary.success, ctx.start_time);
            return;
        }

        if (install_summary.success > 0) {
            // it's confusing when it shows 3 packages and says it installed 1
            const update_reqs_len: u32 = @truncate(manager.update_requests.len);
            const pkgs_installed = @max(install_summary.success, update_reqs_len);
            Output.pretty("<green>{d}<r> package{s}<r> installed ", .{ pkgs_installed, if (pkgs_installed == 1) "" else "s" });
            Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
            printed_timestamp = true;
            printBlockedPackagesInfo(install_summary, manager.options.global);

            if (manager.summary.remove > 0) {
                Output.pretty("Removed: <cyan>{d}<r>\n", .{manager.summary.remove});
            }
        } else if (manager.summary.remove > 0) {
            Output.pretty("<r><b>{d}<r> package{s} removed ", .{ manager.summary.remove, if (manager.summary.remove == 1) "" else "s" });
            Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
            printed_timestamp = true;
            printBlockedPackagesInfo(install_summary, manager.options.global);
        } else if (install_summary.skipped > 0 && install_summary.fail == 0 && manager.update_requests.len == 0) {
            const count = @as(PackageID, @truncate(manager.lockfile.packages.len));
            if (count != install_summary.skipped) {
                Output.pretty("Checked <green>{d} install{s}<r> across {d} package{s} <d>(no changes)<r> ", .{
                    install_summary.skipped,
                    if (install_summary.skipped == 1) "" else "s",
                    count,
                    if (count == 1) "" else "s",
                });
                Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
                printed_timestamp = true;
                printBlockedPackagesInfo(install_summary, manager.options.global);
            } else {
                Output.pretty("<r><green>Done<r>! Checked {d} package{s}<r> <d>(no changes)<r> ", .{
                    install_summary.skipped,
                    if (install_summary.skipped == 1) "" else "s",
                });
                Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
                printed_timestamp = true;
                printBlockedPackagesInfo(install_summary, manager.options.global);
            }
        }

        if (install_summary.fail > 0) {
            Output.prettyln("<r>Failed to install <red><b>{d}<r> package{s}\n", .{ install_summary.fail, if (install_summary.fail == 1) "" else "s" });
            Output.flush();
        }
    }

    if (manager.options.do.summary) {
        if (!printed_timestamp) {
            Output.printStartEndStdout(ctx.start_time, std.time.nanoTimestamp());
            Output.prettyln("<d> done<r>", {});
            printed_timestamp = true;
        }
    }
}

fn printBlockedPackagesInfo(summary: *const PackageInstall.Summary, global: bool) {
    const packages_count = summary.packages_with_blocked_scripts.count();
    let scripts_count: usize = 0;
    for (count of summary.packages_with_blocked_scripts.values()) scripts_count += count;

    if (comptime Environment.allow_assert) {
        // if packages_count is greater than 0, scripts_count must also be greater than 0.
        bun.assert(packages_count == 0 || scripts_count > 0);
        // if scripts_count is 1, it's only possible for packages_count to be 1.
        bun.assert(scripts_count != 1 || packages_count == 1);
    }

    if (packages_count > 0) {
        Output.prettyln("\n\n<d>Blocked {d} postinstall{s}. Run `bun pm {s}untrusted` for details.<r>\n", .{
            scripts_count,
            if (scripts_count > 1) "s" else "",
            if (global) "-g " else "",
        });
    } else {
        Output.pretty("<r>\n", {});
    }
}

/// Adds a contextual error for a dependency resolution failure.
/// This provides better error messages than just propagating the raw error.
/// The error is logged to manager.log, and the install will fail later when
/// manager.log.hasErrors() is checked.
fn addDependencyError(manager: *PackageManager, dependency: *const Dependency, e: anyerror) {
    const lockfile = manager.lockfile;
    const fmt_str = "error occurred while resolving {f}";
    const path_arg = bun.fmt.fmtPath(u8, lockfile.str(&dependency.realname()), .{
        path_sep: if (dependency.version.tag == .folder) .@"auto" else .@"any",
    });

    if (dependency.behavior.isOptional() || dependency.behavior.isPeer())
        manager.log.addWarningWithNote(null, {}, manager.allocator, @errorName(e), fmt_str, .{ path_arg }) catch unreachable
    else
        manager.log.addZigErrorWithNote(manager.allocator, e, fmt_str, .{ path_arg }) catch unreachable;
}

fn loadedLockfileName(load_result: *const Lockfile.LoadResult): string {
    if (load_result.* == .ok) {
        if (load_result.ok.format == .binary) {
            return "bun.lockb";
        }
    }
    return "bun.lock";
}

fn indexOfUpdateRequest(manager: *const PackageManager, name_hash: PackageNameHash, name: string): usize? {
    let i: usize = 0;
    while (i < manager.update_requests.len) : (i += 1) {
        const req = manager.update_requests[i];
        if (req.name_hash == name_hash && (req.name.len == 0 || strings.eqlLong(req.name, name, true))) {
            return i;
        }
    }
    return null;
}

fn indexOfNamedUpdate(
    manager: *const PackageManager,
    dependency: *const Dependency,
    package_id: PackageID,
): usize? {
    const buf = manager.lockfile.buffers.string_bytes.items;
    if (i := indexOfUpdateRequest(manager, dependency.name_hash, dependency.name.slice(buf))) {
        return i;
    }
    if (package_id != invalid_package_id) {
        const name_hash = manager.lockfile.packages.items(.name_hash)[package_id];
        if (name_hash == dependency.name_hash) {
            return null;
        }
        const pkg_name = manager.lockfile.packages.items(.name)[package_id].slice(buf);
        return indexOfUpdateRequest(manager, name_hash, pkg_name);
    }
    const realname = Dependency.realname(dependency);
    if (realname.eql(dependency.name, buf, buf)) {
        return null;
    }
    const realname_str = realname.slice(buf);
    return indexOfUpdateRequest(manager, Semver.String.Builder.stringHash(realname_str), realname_str);
}

fn workspacesReachingRequest(
    manager: *const PackageManager,
    scope: *const bun.install.update_scope.UpdateScope,
    request_index: usize,
): std.array_list.Managed(string) {
    const lockfile = manager.lockfile;
    const buf = lockfile.buffers.string_bytes.items;
    const packages = lockfile.packages.slice();
    const package_resolutions = packages.items(.resolution);
    const names = packages.items(.name);
    const name_hashes = packages.items(.name_hash);
    const dep_lists = packages.items(.dependencies);
    const res_lists = packages.items(.resolutions);

    let owners = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, packages.len));
    defer owners.deinit();
    const all_deps = lockfile.buffers.dependencies.items;
    const all_resolutions = lockfile.buffers.resolutions.items;
    let pkg_id: usize = 0;
    while (pkg_id < packages.len) : (pkg_id += 1) {
        const deps = dep_lists[pkg_id].get(all_deps);
        const res = res_lists[pkg_id].get(all_resolutions);
        let j: usize = 0;
        while (j < deps.len) : (j += 1) {
            if (idx := indexOfNamedUpdate(manager, &deps[j], res[j])) {
                if (idx == request_index) {
                    owners.set(pkg_id);
                    break;
                }
            }
        }
    }
    let workspaces = std.array_list.Managed(string).init(manager.allocator);
    if (owners.count() == 0) {
        return workspaces;
    }

    let importer: usize = 0;
    while (importer < packages.len) : (importer += 1) {
        const tag = package_resolutions[importer].tag;
        if (tag != .root && tag != .workspace) continue;
        const name = names[importer].slice(buf);
        if (name.len == 0 || scope.containsWorkspace(tag == .root, name_hashes[importer], name)) {
            continue;
        }
        let importer_roots: [1]PackageID = [ @intCast(importer) ];
        let reached = bun.handleOom(Lockfile.reachable.packagesFrom(
            manager.allocator,
            lockfile,
            all_resolutions,
            &importer_roots,
            false,
            Lockfile.reachable.Options.all(0),
        ));
        defer reached.deinit();
        let pid: usize = 0;
        while (pid < packages.len) : (pid += 1) {
            if (owners.isSet(pid) && reached.isSet(pid)) {
                bun.handleOom(workspaces.append(name));
                break;
            }
        }
    }
    return workspaces;
}

fn reportUnknownOrOutOfScopeUpdates(
    manager: *const PackageManager,
    lockfile_name: string,
    unknown: *const bun.bit_set.DynamicBitSet,
    out_of_scope: *const bun.bit_set.DynamicBitSet,
) {
    if (unknown.count() == 0 && out_of_scope.count() == 0) {
        return;
    }
    if (manager.options.log_level == .silent) {
        Global.exit(1);
    }
    Output.flush();
    let scope = bun.install.update_scope.UpdateScope.of(manager);
    defer scope.deinit();
    const of_what = if (scope.targets != null) "the selected workspaces" else "this workspace";
    let i: usize = 0;
    while (i < manager.update_requests.len) : (i += 1) {
        if (!out_of_scope.isSet(i)) continue;
        const name = manager.update_requests[i].getName();
        Output.errGeneric("\"{f}\" is not a dependency of {s}", .{ bun.fmt.forTerminal(name), of_what });
        Output.prettyErrorln("    <cyan>bun update -r {f}<r>", .{bun.fmt.forTerminal(name)});
        let reaching = workspacesReachingRequest(manager, &scope, i);
        defer reaching.deinit();
        for (workspace of reaching.items) {
            Output.prettyErrorln("    <cyan>bun update --filter {s} {f}<r>", .{ workspace, bun.fmt.forTerminal(name) });
        }
    }
    i = 0;
    while (i < manager.update_requests.len) : (i += 1) {
        if (!unknown.isSet(i)) continue;
        const name = manager.update_requests[i].getName();
        Output.errGeneric("\"{f}\" is not in {s}", .{ bun.fmt.forTerminal(name), lockfile_name });
        Output.prettyErrorln("    <cyan>bun add {f}<r>", .{bun.fmt.forTerminal(name)});
    }
    Output.flush();
    Global.exit(1);
}

fn enqueueNamedUpdates(
    manager: *PackageManager,
    direct: *const bun.install.update_transitive.DirectDependencies,
    lockfile_name: string,
    moved: *std.array_list.Managed(bun.install.update_transitive.DepMove),
)! {
    let scope = bun.install.update_scope.UpdateScope.of(manager);
    defer scope.deinit();
    let walkable = scope.walkableRows(manager.lockfile);
    defer walkable.deinit();
    let plannable_peers = bun.install.update_transitive.plannablePeerRows(manager.lockfile, direct);
    defer plannable_peers.deinit();

    const requests = manager.update_requests.len;
    let matched = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, requests));
    defer matched.deinit();
    let matched_elsewhere = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, requests));
    defer matched_elsewhere.deinit();

    let peer_rows = std.array_list.Managed(DependencyID).init(manager.allocator);
    defer peer_rows.deinit();

    const dependencies_len = manager.lockfile.buffers.dependencies.items.len;
    let dependency_i: usize = 0;
    while (dependency_i < dependencies_len) : (dependency_i += 1) {
        const row: DependencyID = @intCast(dependency_i);
        const dependency = manager.lockfile.buffers.dependencies.items[dependency_i];
        const package_id = manager.lockfile.buffers.resolutions.items[dependency_i];
        const req_opt = indexOfNamedUpdate(manager, &dependency, package_id);
        if (req_opt == null) continue;
        const request = req_opt.?;

        if (!walkable.isSet(dependency_i)) {
            matched_elsewhere.set(request);
            continue;
        }
        matched.set(request);

        if (package_id == invalid_package_id ||
            dependency.behavior.isBundled() ||
            dependency.behavior.isWorkspace())
        {
            continue;
        }
        if (dependency.behavior.isPeer()) {
            if (plannable_peers.isSet(dependency_i)) {
                bun.handleOom(peer_rows.append(row));
            }
            continue;
        }
        manager.lockfile.buffers.resolutions.items[dependency_i] = invalid_package_id;
        bun.handleOom(moved.append(bun.install.update_transitive.DepMove{
            dep_id: row,
            from_id: package_id,
        }));
        manager.enqueueDependencyWithMain(
            row,
            &dependency,
            invalid_package_id,
            false,
        ) catch e => {
            addDependencyError(manager, &dependency, e);
        };
    }

    let unknown = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, requests));
    defer unknown.deinit();
    let out_of_scope = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, requests));
    defer out_of_scope.deinit();
    let req_i: usize = 0;
    while (req_i < requests) : (req_i += 1) {
        if (!matched.isSet(req_i)) {
            if (matched_elsewhere.isSet(req_i)) {
                out_of_scope.set(req_i);
            } else {
                unknown.set(req_i);
            }
        }
    }
    reportUnknownOrOutOfScopeUpdates(manager, lockfile_name, &unknown, &out_of_scope);
    bun.install.update_transitive.enqueuePeerRows(manager, peer_rows.items, moved)?;
}

fn isAnyVersionRange(literal: string): bool {
    return strings.eqlComptime(literal, "*") || strings.endsWithComptime(literal, "@*");
}

fn stripNpmRangePrefix(raw: string): string {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (!strings.hasPrefixComptime(trimmed, "npm:")) return trimmed;
    const rest = trimmed[4..];
    const start: usize = if (rest.len > 0 && rest[0] == '@') 1 else 0;
    if (std.mem.indexOfScalar(u8, rest[start..], '@') != null) return trimmed;
    return rest;
}

fn appliedOverrideVersion(
    lockfile: *const Lockfile,
    row: DependencyID,
    dep: Dependency,
): Dependency.Version? {
    if (dep.behavior.isWorkspace()) return null;
    let parent_name_hash: u64? = null;
    let parent_version: Semver.Version? = null;
    if (parent := lockfile.getParentPkgOfDependency(row)) {
        parent_name_hash = lockfile.packages.items(.name_hash)[parent];
        const pres = lockfile.packages.items(.resolution)[parent];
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
    );
}

fn rowsOutsideOverrides(
    allocator: std.mem.Allocator,
    lockfile: *const Lockfile,
): !std.array_list.Managed(bun.install.update_transitive.DepMove) {
    let outside = std.array_list.Managed(bun.install.update_transitive.DepMove).init(allocator);
    const buf = lockfile.buffers.string_bytes.items;
    const pkg_names: []const String = lockfile.packages.items(.name);
    const pkg_res: []const Resolution = lockfile.packages.items(.resolution);
    const deps = lockfile.buffers.dependencies.items;
    const resolutions = lockfile.buffers.resolutions.items;

    let row_i: usize = 0;
    while (row_i < deps.len && row_i < resolutions.len) : (row_i += 1) {
        const dep = deps[row_i];
        const package_id = resolutions[row_i];
        if (!lockfile.overrides.hasRuleForName(dep.name_hash)) continue;
        if (dep.behavior.isBundled() || dep.behavior.isOptionalPeer() || dep.behavior.isWorkspace()) continue;
        if (package_id >= pkg_res.len || pkg_res[package_id].tag != .npm) continue;

        const row: DependencyID = @intCast(row_i);
        let version = appliedOverrideVersion(lockfile, row, dep) ?? continue;
        if (version.tag == .catalog) {
            if (cat := lockfile.catalogs.get(lockfile, version.value.catalog, dep.name)) {
                version = cat.version;
            } else {
                continue;
            }
        }
        if (version.tag != .npm) continue;
        const npm = version.value.npm;
        const target_name = if (npm.name.isEmpty()) dep.name.slice(buf) else npm.name.slice(buf);
        const pkg_name_str = pkg_names[package_id].sliced(buf).slice;
        if (!std.mem.eql(u8, target_name, pkg_name_str)) continue;
        if (version.literal.isEmpty() || isAnyVersionRange(version.literal.slice(buf))) continue;
        if (!npm.version.satisfies(pkg_res[package_id].value.npm.version, buf, buf)) {
            outside.append(bun.install.update_transitive.DepMove{
                dep_id: row,
                from_id: package_id,
            })?;
        }
    }
    return outside;
}

fn isAsYarnResolves(lockfile: *const Lockfile, row: DependencyID, package_id: PackageID): bool {
    const buf = lockfile.buffers.string_bytes.items;
    const dep = lockfile.buffers.dependencies.items[row];
    if (dep.behavior.isWorkspace()) return false;

    let parent_name_hash: u64? = null;
    let parent_version: Semver.Version? = null;
    if (parent := lockfile.getParentPkgOfDependency(row)) {
        parent_name_hash = lockfile.packages.items(.name_hash)[parent];
        const pres = lockfile.packages.items(.resolution)[parent];
        if (pres.tag == .npm) {
            parent_version = pres.value.npm.version;
        } else if (pres.tag == .workspace) {
            if (pnh := parent_name_hash) {
                parent_version = lockfile.workspace_versions.get(pnh);
            }
        }
    }

    const is_npm_alias = dep.version.tag == .npm && dep.version.value.npm.is_alias;
    const dep_lit = stripNpmRangePrefix(dep.version.literal.slice(buf));
    let best_ver: Dependency.Version? = null;
    let best_score: u8 = 0;

    for (rule of lockfile.overrides.scoped.items) {
        if (rule.target_name_hash != dep.name_hash) continue;
        if (is_npm_alias) {
            if (rule.target_range.isEmpty()) continue;
            if (!strings.hasPrefixComptime(stripNpmRangePrefix(rule.target_range.slice(buf)), "npm:")) continue;
        }
        if (rule_parent := rule.parent_name_hash) {
            const p_hash = parent_name_hash ?? continue;
            if (rule_parent != p_hash) continue;
            if (!rule.parent_range.isEmpty()) {
                const pv = parent_version ?? continue;
                const pr_str = rule.parent_range.slice(buf);
                const pr_sliced = Semver.SlicedString.init(pr_str, pr_str);
                const parsed = Semver.Query.parse(lockfile.allocator, pr_str, pr_sliced) catch continue;
                if (!parsed.satisfies(pv, pr_str, buf)) continue;
            }
        }
        if (!rule.target_range.isEmpty()) {
            const rule_lit = stripNpmRangePrefix(rule.target_range.slice(buf));
            if (!std.mem.eql(u8, rule_lit, dep_lit)) continue;
        }
        let score: u8 = 0;
        if (rule.parent_name_hash != null) {
            score += 2;
            if (!rule.parent_range.isEmpty()) score += 2;
        }
        if (!rule.target_range.isEmpty()) score += 1;
        if (best_ver == null || score > best_score) {
            best_score = score;
            best_ver = rule.dep.version;
        }
    }

    let version: Dependency.Version = dep.version;
    if (bv := best_ver) {
        version = bv;
    } else if (!is_npm_alias) {
        if (ov := lockfile.overrides.get(dep.name_hash)) {
            version = ov;
        }
    }

    if (version.tag == .catalog) {
        if (cat := lockfile.catalogs.get(lockfile, version.value.catalog, dep.name)) {
            version = cat.version;
        } else {
            return false;
        }
    }
    if (version.tag != .npm) return false;
    const npm = version.value.npm;
    const pkg_names: []const String = lockfile.packages.items(.name);
    const pkg_res: []const Resolution = lockfile.packages.items(.resolution);
    const target_name = if (npm.name.isEmpty()) dep.name.slice(buf) else npm.name.slice(buf);
    const pkg_name_str = pkg_names[package_id].sliced(buf).slice;
    if (!std.mem.eql(u8, target_name, pkg_name_str)) return false;
    return version.literal.isEmpty() ||
        isAnyVersionRange(version.literal.slice(buf)) ||
        npm.version.satisfies(pkg_res[package_id].value.npm.version, buf, buf);
}

fn reresolveRowsOutsideOverrides(
    manager: *PackageManager,
    outside: *std.array_list.Managed(bun.install.update_transitive.DepMove),
    root: *Package,
    log_level: Options.LogLevel,
): !bool {
    // yarn applies `"x@^1.0.0"` in `resolutions` only to dependencies declared as exactly `^1.0.0`.
    if (manager.lockfile.overrides.scoped.items.len > 0 && manager.lockfile.overrides.from_resolutions) {
        let write_i: usize = 0;
        let read_i: usize = 0;
        while (read_i < outside.items.len) : (read_i += 1) {
            const item = outside.items[read_i];
            if (!isAsYarnResolves(manager.lockfile, item.dep_id, item.from_id)) {
                outside.items[write_i] = item;
                write_i += 1;
            }
        }
        outside.items.len = write_i;
    }

    const lockfile = manager.lockfile;
    const dependencies = lockfile.buffers.dependencies.items;
    const resolutions = lockfile.buffers.resolutions.items;
    let is_outside = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, dependencies.len));
    defer is_outside.deinit();
    for (item of outside.items) {
        is_outside.set(item.dep_id);
    }

    let held = bun.handleOom(bun.bit_set.DynamicBitSet.initEmpty(manager.allocator, lockfile.packages.len));
    defer held.deinit();
    let ri: usize = 0;
    while (ri < resolutions.len) : (ri += 1) {
        if (!is_outside.isSet(ri) && resolutions[ri] < lockfile.packages.len) {
            held.set(resolutions[ri]);
        }
    }

    const pkg_deps: []const Lockfile.DependencySlice = lockfile.packages.items(.dependencies);
    let keep_i: usize = 0;
    let scan_i: usize = 0;
    while (scan_i < outside.items.len) : (scan_i += 1) {
        const item = outside.items[scan_i];
        const dep = dependencies[item.dep_id];
        let keep = true;
        if (dep.behavior.isPeer() || dep.behavior.isOptional()) {
            keep = !held.isSet(item.from_id);
        } else if (owner := lockfile.getParentPkgOfDependency(item.dep_id)) {
            const rows = pkg_deps[owner];
            let oi: usize = rows.off;
            const oend: usize = rows.off + rows.len;
            while (oi < oend) : (oi += 1) {
                if (dependencies[oi].name_hash == dep.name_hash &&
                    !dependencies[oi].behavior.isPeer() &&
                    !dependencies[oi].behavior.isWorkspace() &&
                    !is_outside.isSet(oi))
                {
                    keep = false;
                    break;
                }
            }
        }
        if (keep) {
            outside.items[keep_i] = item;
            keep_i += 1;
        }
    }
    outside.items.len = keep_i;
    if (outside.items.len == 0) return false;

    manager.peer_dependencies.discard(manager.peer_dependencies.readableLength());

    let moved = std.array_list.Managed(bun.install.update_transitive.DepMove).init(manager.allocator);
    defer moved.deinit();
    let peer_rows = std.array_list.Managed(DependencyID).init(manager.allocator);
    defer peer_rows.deinit();

    for (item of outside.items) {
        const dep = manager.lockfile.buffers.dependencies.items[item.dep_id];
        if (dep.behavior.isPeer()) {
            peer_rows.append(item.dep_id)?;
            continue;
        }
        manager.lockfile.buffers.resolutions.items[item.dep_id] = invalid_package_id;
        moved.append(item)?;
        manager.enqueueDependencyWithMain(
            item.dep_id,
            &dep,
            invalid_package_id,
            false,
        ) catch e => {
            addDependencyError(manager, &dep, e);
        };
    }

    bun.install.update_transitive.enqueuePeerRows(manager, peer_rows.items, &moved)?;
    manager.drainDependencyList();
    if (manager.pendingTaskCount() > 0) {
        runAndWaitFn(false, false)(manager)?;
    }
    while (manager.peer_dependencies.readableLength() > 0) {
        manager.processPeerDependencyList()?;
        manager.drainDependencyList();
    }
    if (manager.pendingTaskCount() > 0) {
        runAndWaitFn(true, false)(manager)?;
    }
    if (manager.log.hasErrors()) {
        manager.crash();
    }

    bun.install.update_transitive.redirectMovedEdges(manager.lockfile, moved.items);
    const before_clean = manager.lockfile;
    manager.lockfile = manager.lockfile.cleanWithLogger(
        manager,
        manager.update_requests,
        manager.log,
        manager.options.enable.exact_versions,
        log_level,
    )?;
    if (manager.lockfile.packages.len > 0) {
        root.* = manager.lockfile.packages.get(0);
    }
    manager.verifyResolutions(log_level);

    let targets = bun.install.update_transitive.movedTargetsAfterClean(
        manager.allocator,
        before_clean,
        manager.lockfile,
        moved.items,
    );
    defer targets.deinit();
    return targets.items.len > 0;
}

import package_json_write_back from "./package_json_write_back.zig";
import workspace_selection from "./workspace_selection.zig";
import security_scanner from "./security_scanner.zig";
import hoisted_install from "../hoisted_install.zig";
const installHoistedPackages = hoisted_install.installHoistedPackages;
import isolated_install from "../isolated_install.zig";
const installIsolatedPackages = isolated_install.installIsolatedPackages;

import bun from "bun";
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const Path = bun.path;
const Progress = bun.Progress;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
const Command = bun.cli.Command;

const Semver = bun.Semver;
const String = Semver.String;

const Fs = bun.fs;
const FileSystem = Fs.FileSystem;

const Dependency = bun.install.Dependency;
const DependencyID = bun.install.DependencyID;
const Features = bun.install.Features;
const PackageID = bun.install.PackageID;
const PackageInstall = bun.install.PackageInstall;
const PackageNameHash = bun.install.PackageNameHash;
const PatchTask = bun.install.PatchTask;
const Resolution = bun.install.Resolution;
const TextLockfile = bun.install.TextLockfile;
const invalid_package_id = bun.install.invalid_package_id;

const Lockfile = bun.install.Lockfile;
const Package = Lockfile.Package;

const PackageManager = bun.install.PackageManager;
const Options = PackageManager.Options;
const WorkspaceFilter = PackageManager.WorkspaceFilter;
pub type WorkspaceFilterResult = [[]const WorkspaceFilter, bool];

fn runAndWaitFn(comptime check_peers: bool, comptime only_pre_patch: bool): *const fn (*PackageManager) anyerror!void {
    * = check_peers;
    * = only_pre_patch;
    return struct {
        manager: *PackageManager,
        err: anyerror? = null,
        static fn isDone(closure: *@This()): bool {
            let mgr = closure.manager;
            while (true) {
                if (comptime check_peers)
                    mgr.processPeerDependencyList() catch e => {
                        closure.err = e;
                        return true;
                    };

                mgr.drainDependencyList();

                const _pkg_mgr_ptr_sample: *PackageManager = undefined;
                mgr.runTasks(
                    @TypeOf(_pkg_mgr_ptr_sample),
                    mgr,
                    {
                        onExtract: {},
                        onResolve: {},
                        onPackageManifestError: {},
                        onPackageDownloadError: {},
                        progress_bar: true,
                    },
                    check_peers,
                    mgr.options.log_level,
                ) catch e => {
                    closure.err = e;
                    return true;
                };

                // `runTasks` can resolve a package whose deferred peers create no
                // new async task (e.g. its tarball is already extracted). With zero
                // pending tasks nothing wakes this loop again, so drain the peer
                // queue now instead of sleeping on a wakeup that never comes.
                if (comptime check_peers) {
                    if (mgr.peer_dependencies.readableLength() > 0) {
                        continue;
                    }
                }
                break;
            }

            if (comptime only_pre_patch) {
                const pending_patch = mgr.pending_pre_calc_hashes.load(.monotonic);
                return pending_patch == 0;
            }

            const pending_tasks = mgr.pendingTaskCount();

            if (PackageManager.verbose_install && pending_tasks > 0) {
                if (PackageManager.hasEnoughTimePassedBetweenWaitingMessages()) Output.prettyErrorln("<d>[PackageManager]<r> waiting for {d} tasks\n", .{pending_tasks});
            }

            return pending_tasks == 0;
        }

        static fn runAndWait(mgr: *PackageManager)! {
            let closure: @This() = undefined;
            closure.manager = mgr;
            closure.err = null;

            mgr.sleepUntil(&closure, &@This().isDone);

            if (e := closure.err) {
                return e;
            }
        }
    }.runAndWait;
}


