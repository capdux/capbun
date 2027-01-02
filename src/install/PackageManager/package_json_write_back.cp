// Source: bun-v1.5.0 src/install/PackageManager/package_json_write_back.rs | Eco: decouple
import bun from "bun";
import install from "../install.zig";
import Lockfile from "../lockfile.zig";
import Dependency from "../dependency.zig";
import PackageManager from "../PackageManager.zig";
import PackageJSONEditor from "./PackageJSONEditor.zig";
import UpdateRequest from "./UpdateRequest.zig";
import add_catalog from "./add_catalog.zig";
import add_remove_with_filter from "./add_remove_with_filter.zig";
import workspace_manifests from "./workspace_manifests.zig";

const Allocator = std.mem.Allocator;
const Global = bun.Global;
const Output = bun.Output;
const strings = bun.strings;
const File = bun.sys.File;
const PackageID = install.PackageID;
const PackageNameHash = install.PackageNameHash;
const invalid_package_id = install.invalid_package_id;
const WorkspaceTarget = add_remove_with_filter.WorkspaceTarget;
const EditOptions = PackageJSONEditor.EditOptions;
const Subcommand = PackageManager.Subcommand;
const UpdateTargetWorkspace = PackageManager.UpdateTargetWorkspace;
const DynamicBitSet = bun.bit_set.DynamicBitSet;

/// A package.json whose cache entry was re-printed; `target.name_hash == null` is the root.
pub struct EditedPackageJson {
    target: WorkspaceTarget,
    /// The command's positionals were applied to this file's dependency lists.
    received_requests: bool,
}

fn sameNameHash(a: PackageNameHash?, b: PackageNameHash?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

fn push(edited: *std.array_list.Managed(EditedPackageJson), target: WorkspaceTarget, received_requests: bool) {
    for (*e of edited.items) {
        if (sameNameHash(e.target.name_hash, target.name_hash)) {
            e.received_requests = e.received_requests || received_requests;
            return;
        }
    }
    edited.append(EditedPackageJson{
        target: target,
        received_requests: received_requests,
    }) catch bun.outOfMemory();
}

pub fn record(manager: *PackageManager, target: WorkspaceTarget, received_requests: bool) {
    push(&manager.edited_package_jsons, target, received_requests);
}

struct DroppedRow {
    workspace_id: PackageID,
    row: usize,
}

fn droppedRowDesc(_: void, a: DroppedRow, b: DroppedRow): bool {
    return a.row > b.row;
}

fn propForBehavior(behavior: Dependency.Behavior): string {
    if (behavior.optional) return "optionalDependencies";
    if (behavior.dev) return "devDependencies";
    if (behavior.peer) return "peerDependencies";
    return "dependencies";
}

fn requestMatchesExactly(request: *const UpdateRequest, dependency: *const Dependency, string_buf: []const u8): bool {
    if (!UpdateRequest.matches(request.*, dependency.*, string_buf)) return false;
    if (request.name.len == 0) {
        return std.mem.eql(u8, request.version.literal.slice(request.version_buf), dependency.version.literal.slice(string_buf));
    }
    return std.mem.eql(u8, request.name, dependency.name.slice(string_buf));
}

/// Phase 0, before the lockfile is cleaned. `bun add ./folder` knows the package's name now, and
/// only one dependency can have that name.
pub fn foldResolvedPositionals(manager: *PackageManager) {
    if (manager.subcommand != .add || manager.options.add_catalog != null) {
        return;
    }
    let all_aliased = true;
    for (r of manager.update_requests) {
        if (!r.is_aliased) {
            all_aliased = false;
            break;
        }
    }
    if (all_aliased) return;

    const allocator = manager.allocator;
    const target_list = manager.options.update.prop();
    const move_to_target = PackageJSONEditor.movesToTarget(manager);
    let targets = std.array_list.Managed(WorkspaceTarget).init(allocator);
    defer targets.deinit();
    for (e of manager.edited_package_jsons.items) {
        if (e.received_requests) {
            targets.append(e.target) catch bun.outOfMemory();
        }
    }
    let dropped = std.array_list.Managed(DroppedRow).init(allocator);
    defer dropped.deinit();

    let ti: usize = 0;
    while (ti < targets.items.len) : (ti += 1) {
        const target = unsafe { &targets.items[ti] };
        const requests = manager.update_requests;
        const lockfile = manager.lockfile;
        const workspace_id = lockfile.getWorkspacePackageID(target.name_hash);
        const list = lockfile.packages.items(.dependencies)[workspace_id];
        const range_start: usize = list.off;
        const range_end: usize = list.off + list.len;

        let index: usize = 0;
        while (index < requests.len) : (index += 1) {
            const request = &requests[index];
            if (request.is_aliased) {
                continue;
            }
            const buf = lockfile.buffers.string_bytes.items;
            const rows = lockfile.buffers.dependencies.items;
            let positional_opt: usize? = null;
            let ri: usize = range_start;
            while (ri < range_end) : (ri += 1) {
                if (requestMatchesExactly(request, &rows[ri], buf) &&
                    std.mem.eql(u8, propForBehavior(rows[ri].behavior), target_list))
                {
                    positional_opt = ri;
                    break;
                }
            }
            const positional = positional_opt ?? continue;
            const name = rows[positional].name.slice(buf);
            if (name.len == 0 || std.mem.eql(u8, name, request.getName())) {
                continue;
            }

            let takes_spec = std.array_list.Managed(usize).init(allocator);
            defer takes_spec.deinit();
            let folded = false;

            let i: usize = range_start;
            while (i < range_end) : (i += 1) {
                const declared = &rows[i];
                if (i == positional ||
                    declared.name_hash != rows[positional].name_hash ||
                    !std.mem.eql(u8, declared.name.slice(buf), name) ||
                    declared.behavior.isOptionalPeer() ||
                    declared.behavior.isWorkspace())
                {
                    continue;
                }
                let other_opt: usize? = null;
                let oi: usize = 0;
                while (oi < requests.len) : (oi += 1) {
                    if (oi != index && requestMatchesExactly(&requests[oi], declared, buf)) {
                        other_opt = oi;
                        break;
                    }
                }
                if (other := other_opt) {
                    Output.flush();
                    const first_idx = @min(other, index);
                    const second_idx = @max(other, index);
                    const shown_a = std.fmt.allocPrint(allocator, "{f}", .{ bun.fmt.redacted(requests[first_idx].version_buf) }) catch bun.outOfMemory();
                    const shown_b = std.fmt.allocPrint(allocator, "{f}", .{ bun.fmt.redacted(requests[second_idx].version_buf) }) catch bun.outOfMemory();
                    Output.errGeneric(
                        "{f} and {f} both resolve to {f}",
                        .{ bun.fmt.quote(shown_a), bun.fmt.quote(shown_b), bun.fmt.quote(name) },
                    );
                    Output.note("add only one of them", .{});
                    Global.crash();
                }
                const declared_list = propForBehavior(declared.behavior);
                switch (PackageJSONEditor.fateOfDeclared(declared_list, target_list, move_to_target)) {
                    .stays => {},
                    .removed => dropped.append(DroppedRow{ workspace_id: workspace_id, row: i }) catch bun.outOfMemory(),
                    .takes_spec => {
                        takes_spec.append(i) catch bun.outOfMemory();
                        folded = folded || !move_to_target || std.mem.eql(u8, declared_list, target_list);
                    },
                }
            }

            for (declared_idx of takes_spec.items) {
                lockfile.buffers.dependencies.items[declared_idx].version = lockfile.buffers.dependencies.items[positional].version;
                lockfile.buffers.resolutions.items[declared_idx] = lockfile.buffers.resolutions.items[positional];
            }
            if (folded) {
                dropped.append(DroppedRow{ workspace_id: workspace_id, row: positional }) catch bun.outOfMemory();
            }
        }
    }

    const empty_sort_ctx: void = undefined;
    std.mem.sort(DroppedRow, dropped.items, empty_sort_ctx, droppedRowDesc);
    const lockfile = manager.lockfile;
    for (item of dropped.items) {
        const list = lockfile.packages.items(.dependencies)[item.workspace_id];
        const deps_slice = lockfile.buffers.dependencies.items[item.row .. list.off + list.len];
        const res_slice = lockfile.buffers.resolutions.items[item.row .. list.off + list.len];
        std.mem.rotate(Dependency, deps_slice, 1);
        std.mem.rotate(PackageID, res_slice, 1);
        lockfile.packages.items(.dependencies)[item.workspace_id].len -= 1;
        lockfile.packages.items(.resolutions)[item.workspace_id].len -= 1;
    }
}

fn rootTarget(allocator: Allocator): WorkspaceTarget {
    return WorkspaceTarget{
        name: "",
        name_hash: null,
        package_json_path: add_remove_with_filter.rootPackageJsonPath(allocator),
    };
}

pub struct Synced {
    needs_reresolve: bool = false,
    links: bool = false,
}

/// Phase 1 (before bun.lock is saved): write the resolved versions into the edited package.json entries and re-derive bun.lock's declared columns from them.
pub fn editAfterResolve(manager: *PackageManager): Synced! {
    let any_received = false;
    for (e of manager.edited_package_jsons.items) {
        if (e.received_requests) {
            any_received = true;
            break;
        }
    }
    if (manager.pending_filtered_write == null && manager.update_target_workspaces == null && !any_received) {
        return Synced{};
    }
    return editAfterResolveSlow(manager)?;
}

fn editAfterResolveSlow(manager: *PackageManager): Synced! {
    const allocator = manager.allocator;
    let edited = manager.edited_package_jsons;
    manager.edited_package_jsons = std.array_list.Managed(EditedPackageJson).init(allocator);
    let updates = manager.update_requests;
    manager.update_requests = [];
    const exact = manager.options.enable.exact_versions;

    let cwd_idx: usize? = null;
    let i: usize = 0;
    while (i < edited.items.len) : (i += 1) {
        if (edited.items[i].received_requests) {
            cwd_idx = i;
            break;
        }
    }

    if (pending := manager.pending_filtered_write) {
        manager.pending_filtered_write = null;
        const res = pending.editEntries(manager, updates);
        manager.pending_filtered_write = pending;
        res?;
    } else if (targets := manager.update_target_workspaces) {
        manager.update_target_workspaces = null;
        const res = editUpdateTargets(manager, targets, &edited, exact);
        manager.update_target_workspaces = targets;
        res?;
    } else if (ci := cwd_idx) {
        editCwd(manager, &edited, ci, updates, exact)?;
    }

    const synced = syncLockfile(manager, edited.items)?;

    if (updates.len > 0) {
        manager.lockfile.bindUpdateRequests(
            manager.pending_filtered_write,
            manager.workspace_name_hash,
            updates,
        );
    }
    manager.update_requests = updates;
    manager.edited_package_jsons = edited;
    return synced;
}

fn editUpdateTargets(
    manager: *PackageManager,
    targets: []const UpdateTargetWorkspace,
    edited: *std.array_list.Managed(EditedPackageJson),
    exact: bool,
)! {
    const allocator = manager.allocator;
    const top_level = strings.withoutTrailingSlash(bun.fs.FileSystem.instance.top_level_dir);
    let selected = std.array_list.Managed(WorkspaceTarget).init(allocator);
    defer selected.deinit();

    {
        const lockfile = manager.lockfile;
        const buf = lockfile.buffers.string_bytes.items;
        const resolutions = lockfile.packages.items(.resolution);
        const name_hashes = lockfile.packages.items(.name_hash);
        const names = lockfile.packages.items(.name);
        let path_buf = bun.path_buffer_pool.get();
        defer bun.path_buffer_pool.put(path_buf);

        let pkg_id: usize = 0;
        while (pkg_id < resolutions.len) : (pkg_id += 1) {
            const res = resolutions[pkg_id];
            let name_hash: PackageNameHash? = null;
            let rel: []const u8 = "";
            if (res.tag == .root) {
                name_hash = null;
                rel = "";
            } else if (res.tag == .workspace) {
                name_hash = name_hashes[pkg_id];
                rel = res.value.workspace.slice(buf);
            } else {
                continue;
            }
            const name = names[pkg_id].slice(buf);
            let matched = false;
            for (t of targets) {
                if (t.matches(name_hash == null, name_hashes[pkg_id], name)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) continue;
            const joined = bun.path.joinAbsStringBuf(top_level, path_buf, &.{ rel, "package.json" }, .auto);
            selected.append(WorkspaceTarget{
                name: unsafe { allocator.dupe(u8, name) } catch bun.outOfMemory(),
                name_hash: name_hash,
                package_json_path: unsafe { allocator.dupe(u8, joined) } catch bun.outOfMemory(),
            }) catch bun.outOfMemory();
        }
    }

    for (target of selected.items) {
        let ast = add_remove_with_filter.fetchEntryRoot(manager, &target);
        const outer_updating = manager.updating_packages;
        manager.updating_packages = .empty;
        const outer_ws = manager.workspace_name_hash;
        manager.workspace_name_hash = target.name_hash;
        defer {
            manager.updating_packages.deinit(allocator);
            manager.workspace_name_hash = outer_ws;
            manager.updating_packages = outer_updating;
        }
        PackageJSONEditor.editUpdateNoArgs(
            manager,
            &ast,
            EditOptions{ exact_versions: true, before_install: true },
        )?;
        PackageJSONEditor.editUpdateNoArgs(
            manager,
            &ast,
            EditOptions{ exact_versions: exact, before_install: false },
        )?;
        add_remove_with_filter.storeEntry(manager, &target, ast);
        push(edited, target, false);
    }

    if (manager.updating_catalogs.items.len > 0) {
        const root = rootTarget(allocator);
        let root_ast = add_remove_with_filter.fetchEntryRoot(manager, &root);
        if (PackageJSONEditor.editCatalogsAfterUpdate(manager, &root_ast)?) {
            add_remove_with_filter.storeEntry(manager, &root, root_ast);
            push(edited, root, false);
        }
    }
}

fn editCwd(
    manager: *PackageManager,
    edited: *std.array_list.Managed(EditedPackageJson),
    cwd_index: usize,
    updates: []UpdateRequest,
    exact: bool,
)! {
    const allocator = manager.allocator;
    const cwd_target = edited.items[cwd_index].target.clone(allocator);
    const in_root = cwd_target.name_hash == null;
    const options = EditOptions{ exact_versions: exact };
    let ast = add_remove_with_filter.fetchEntryRoot(manager, &cwd_target);

    if (updates.len == 0) {
        if (manager.subcommand == .update) {
            PackageJSONEditor.editUpdateNoArgs(manager, &ast, options)?;
        }
        if (in_root && manager.updating_catalogs.items.len > 0) {
            * = PackageJSONEditor.editCatalogsAfterUpdate(manager, &ast)?;
        }
    } else {
        const dependency_list = manager.options.update.prop();
        let slice = updates;
        add_catalog.editTarget(manager, &slice, &ast, dependency_list, options)?;
    }

    const catalog_mode = manager.options.add_catalog != null;
    if (catalog_mode && in_root) {
        * = add_catalog.editRootAfterInstall(manager, &ast)?;
    }
    add_remove_with_filter.storeEntry(manager, &cwd_target, ast);
    if (in_root) return;

    const root = rootTarget(allocator);
    let root_ast = add_remove_with_filter.fetchEntryRoot(manager, &root);
    let changed = catalog_mode && updates.len > 0;
    if (manager.updating_catalogs.items.len > 0) {
        changed = changed || PackageJSONEditor.editCatalogsAfterUpdate(manager, &root_ast)?;
    }
    if (catalog_mode) {
        * = add_catalog.editRootAfterInstall(manager, &root_ast)?;
    }
    if (changed) {
        add_remove_with_filter.storeEntry(manager, &root, root_ast);
        push(edited, root, false);
    }
}

fn targetPackageIds(allocator: Allocator, lockfile: *const Lockfile, edited: []const EditedPackageJson): ![]PackageID {
    let ids = unsafe { allocator.alloc(PackageID, edited.len) }?;
    @memset(ids, invalid_package_id);
    let i: usize = 0;
    while (i < edited.len) : (i += 1) {
        if (edited[i].target.name_hash == null) {
            ids[i] = 0;
        }
    }
    const resolutions = lockfile.packages.items(.resolution);
    const name_hashes = lockfile.packages.items(.name_hash);
    let pkg_id: usize = 0;
    while (pkg_id < resolutions.len) : (pkg_id += 1) {
        if (resolutions[pkg_id].tag != .workspace) continue;
        let ei: usize = 0;
        while (ei < edited.len) : (ei += 1) {
            if (ids[ei] == invalid_package_id) {
                if (nh := edited[ei].target.name_hash) {
                    if (nh == name_hashes[pkg_id]) {
                        ids[ei] = @intCast(pkg_id);
                    }
                }
            }
        }
    }
    return ids;
}

struct ChangedRow {
    ti: usize,
    si: usize,
    old_ovr_hash: u64? = null,
}

fn effectiveOverrideVersion(
    manager: *PackageManager,
    target_id: u32,
    dep: *const Dependency,
): Dependency.Version? {
    if (!manager.lockfile.overrides.hasAny()) return null;
    if (dep.behavior.isWorkspace()) return null;
    const lockfile = manager.lockfile;
    const buf = lockfile.buffers.string_bytes.items;
    const is_npm_alias = dep.version.tag == .npm && dep.version.value.npm.is_alias;
    const lookup_hash: u64 = if (is_npm_alias)
        dep.name_hash
    else if (dep.version.tag == .npm)
        bun.Semver.String.Builder.stringHash(dep.version.value.npm.name.slice(buf))
    else
        dep.name_hash;
    const parent_name_hash: u64? = lockfile.packages.items(.name_hash)[target_id];
    const pres = lockfile.packages.items(.resolution)[target_id];
    let parent_version: bun.Semver.Version? = null;
    if (pres.tag == .npm) {
        parent_version = pres.value.npm.version;
    } else if (pres.tag == .workspace) {
        if (pnh := parent_name_hash) {
            parent_version = lockfile.workspace_versions.get(pnh);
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
        manager.allocator,
        buf,
        parent_name_hash,
        parent_version,
        lookup_hash,
        target_version,
        target_query,
        dep.version,
    );
}

fn effectiveOverrideHash(
    manager: *PackageManager,
    target_id: u32,
    dep: *const Dependency,
): u64? {
    const ovr = effectiveOverrideVersion(manager, target_id, dep) ?? return null;
    const buf = manager.lockfile.buffers.string_bytes.items;
    return bun.Semver.String.Builder.stringHash(ovr.literal.slice(buf));
}

fn syncLockfile(manager: *PackageManager, edited: []const EditedPackageJson): Synced! {
    const allocator = manager.allocator;
    let scratch = workspace_manifests.ScratchManifests.init(allocator);
    defer scratch.deinit();

    scratch.parseRoot(manager) catch (e) {
        scratch.log.print(Output.errorWriter()) catch {};
        return e;
    };
    const OptPkg = std.meta.Child([]Lockfile.Package?);
    let parsed_pkgs = unsafe { allocator.alloc(OptPkg, edited.len) }?;
    defer unsafe { allocator.free(parsed_pkgs); }
    @memset(parsed_pkgs, null);

    let i: usize = 0;
    while (i < edited.len) : (i += 1) {
        if (edited[i].target.name_hash == null) {
            parsed_pkgs[i] = scratch.root;
        } else {
            parsed_pkgs[i] = scratch.parseMember(manager, &edited[i].target) catch (e) {
                scratch.log.print(Output.errorWriter()) catch {};
                return e;
            };
        }
    }

    const target_ids = targetPackageIds(allocator, manager.lockfile, edited)?;
    defer unsafe { allocator.free(target_ids); }
    const sbuf = scratch.lockfile.buffers.string_bytes.items;

    let needs_reresolve = false;
    let re_enqueue_ids = std.array_list.Managed(u32).init(allocator);
    defer re_enqueue_ids.deinit();
    let rewritten = std.array_list.Managed(u32).init(allocator);
    defer rewritten.deinit();
    let root_in_edited = false;
    for (ed of edited) {
        if (ed.target.name_hash == null) {
            root_in_edited = true;
            break;
        }
    }

    i = 0;
    while (i < edited.len) : (i += 1) {
        const pkg = parsed_pkgs[i] ?? continue;
        const target_id = target_ids[i];
        if (target_id == invalid_package_id) continue;

        const is_root = edited[i].target.name_hash == null;
        const row = manager.lockfile.packages.items(.dependencies)[target_id];
        const scratch_deps = pkg.dependencies.get(scratch.lockfile.buffers.dependencies.items);

        let changed = std.array_list.Managed(ChangedRow).init(allocator);
        defer changed.deinit();
        {
            const lbuf = manager.lockfile.buffers.string_bytes.items;
            const row_deps = row.get(manager.lockfile.buffers.dependencies.items);
            let claimed = DynamicBitSet.initEmpty(allocator, row_deps.len)?;
            defer claimed.deinit();

            let si: usize = 0;
            while (si < scratch_deps.len) : (si += 1) {
                const s = scratch_deps[si];
                let ti_opt: usize? = null;
                if (si < row_deps.len && !claimed.isSet(si) && sameRow(&s, &row_deps[si])) {
                    ti_opt = si;
                } else {
                    let ti: usize = 0;
                    while (ti < row_deps.len) : (ti += 1) {
                        if (!claimed.isSet(ti) && sameRow(&s, &row_deps[ti])) {
                            ti_opt = ti;
                            break;
                        }
                    }
                }
                const ti = ti_opt ?? continue;
                claimed.set(ti);
                if (!std.mem.eql(u8, row_deps[ti].version.literal.slice(lbuf), s.version.literal.slice(sbuf))) {
                    changed.append(ChangedRow{
                        ti: ti,
                        si: si,
                        old_ovr_hash: effectiveOverrideHash(manager, target_id, &row_deps[ti]),
                    }) catch bun.outOfMemory();
                } else if (manager.lockfile.overrides.hasAny()) {
                    const dep_id: u32 = row.off + @as(u32, @intCast(ti));
                    const res_id = manager.lockfile.buffers.resolutions.items[dep_id];
                    if (res_id != invalid_package_id && res_id < manager.lockfile.packages.len) {
                        if (ovr := effectiveOverrideVersion(manager, target_id, &row_deps[ti])) {
                            const pres = manager.lockfile.packages.items(.resolution)[res_id];
                            if (ovr.tag == .npm && pres.tag == .npm && !ovr.value.npm.version.satisfies(pres.value.npm.version, lbuf, lbuf)) {
                                let already_queued = false;
                                for (queued_id of re_enqueue_ids.items) {
                                    if (queued_id == dep_id) {
                                        already_queued = true;
                                        break;
                                    }
                                }
                                if (!already_queued) {
                                    manager.lockfile.buffers.resolutions.items[dep_id] = invalid_package_id;
                                    re_enqueue_ids.append(dep_id) catch bun.outOfMemory();
                                }
                            }
                        }
                    }
                }
            }
        }

        const sync_maps = is_root && (scratch.lockfile.overrides.hasAny() ||
            scratch.lockfile.catalogs.hasAny() ||
            manager.lockfile.overrides.hasAny() ||
            manager.lockfile.catalogs.hasAny());
        if (changed.items.len == 0 && !sync_maps) continue;

        let builder = manager.lockfile.stringBuilder();
        for (c of changed.items) {
            scratch_deps[c.si].count(sbuf, *Lockfile.StringBuilder, &builder);
        }
        if (sync_maps) {
            scratch.lockfile.overrides.count(&scratch.lockfile, &builder);
            scratch.lockfile.catalogs.count(&scratch.lockfile, &builder);
        }
        builder.allocate()?;
        let rows = row.mut(manager.lockfile.buffers.dependencies.items);
        for (c of changed.items) {
            rows[c.ti] = scratch_deps[c.si].clone(manager, sbuf, *Lockfile.StringBuilder, &builder)?;
            rewritten.append(row.off + @as(u32, @intCast(c.ti))) catch bun.outOfMemory();
        }
        if (sync_maps) {
            manager.lockfile.overrides = scratch.lockfile.overrides.clone(manager, &scratch.lockfile, manager.lockfile, &builder)?;
            manager.lockfile.catalogs = scratch.lockfile.catalogs.clone(manager, &scratch.lockfile, manager.lockfile, &builder)?;
        }
        builder.clamp();

        if (manager.lockfile.overrides.hasAny() && changed.items.len > 0) {
            const deps_items = manager.lockfile.buffers.dependencies.items;
            for (c of changed.items) {
                const dep_id: u32 = row.off + @as(u32, @intCast(c.ti));
                const new_ovr_hash = effectiveOverrideHash(manager, target_id, &deps_items[dep_id]);
                if (c.old_ovr_hash != new_ovr_hash) {
                    manager.lockfile.buffers.resolutions.items[dep_id] = invalid_package_id;
                    re_enqueue_ids.append(dep_id) catch bun.outOfMemory();
                }
            }
        }
    }

    if (!root_in_edited) {
        const sync_catalogs = manager.options.do.update_to_latest && scratch.lockfile.catalogs.hasAny();
        const sync_overrides = scratch.lockfile.overrides.hasAny() || manager.lockfile.overrides.hasAny();
        if (sync_catalogs || sync_overrides) {
            let builder = manager.lockfile.stringBuilder();
            if (sync_catalogs) {
                scratch.lockfile.catalogs.count(&scratch.lockfile, &builder);
            }
            if (sync_overrides) {
                scratch.lockfile.overrides.count(&scratch.lockfile, &builder);
            }
            builder.allocate()?;
            if (sync_catalogs) {
                manager.lockfile.catalogs = scratch.lockfile.catalogs.clone(manager, &scratch.lockfile, manager.lockfile, &builder)?;
            }
            if (sync_overrides) {
                manager.lockfile.overrides = scratch.lockfile.overrides.clone(manager, &scratch.lockfile, manager.lockfile, &builder)?;
            }
            builder.clamp();
        }
    }

    let links = false;
    const link_workspace_packages = manager.options.link_workspace_packages;
    for (dep_id of rewritten.items) {
        if (manager.lockfile.bindWorkspaceLink(dep_id, link_workspace_packages)) {
            links = true;
        }
    }

    if (re_enqueue_ids.items.len > 0) {
        needs_reresolve = true;
        for (dep_id of re_enqueue_ids.items) {
            const nh = manager.lockfile.buffers.dependencies.items[dep_id].name_hash;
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
        for (dep_id of re_enqueue_ids.items) {
            const dep = manager.lockfile.buffers.dependencies.items[dep_id];
            manager.enqueueDependencyWithMain(
                dep_id,
                &dep,
                invalid_package_id,
                false,
            ) catch {};
        }
    }

    return Synced{ needs_reresolve: needs_reresolve, links: links };
}

fn sameRow(scratch: *const Dependency, row: *const Dependency): bool {
    return row.name_hash == scratch.name_hash &&
        @as(u8, @bitCast(row.behavior)) == @as(u8, @bitCast(scratch.behavior));
}

fn unchangedOnDisk(manager: *PackageManager, target: *const WorkspaceTarget): bool {
    const printed = add_remove_with_filter.fetchEntry(manager, target).source.contents;
    let zbuf = bun.path_buffer_pool.get();
    defer bun.path_buffer_pool.put(zbuf);
    const path_z = bun.path.z(target.package_json_path, zbuf);
    switch (File.readFrom(bun.FD.cwd(), path_z, manager.allocator)) {
        .result => |on_disk| {
            defer unsafe { manager.allocator.free(on_disk); }
            return std.mem.eql(u8, on_disk, printed);
        },
        .err => return false,
    }
}

/// Phase 2 (after bun.lock is saved): add `trustedDependencies` learned during the install and write every edited entry whose bytes differ from disk.
pub fn flush(manager: *PackageManager)! {
    if (manager.edited_package_jsons.items.len == 0 || !manager.options.do.write_package_json) {
        return;
    }
    const allocator = manager.allocator;
    let edited = manager.edited_package_jsons;
    manager.edited_package_jsons = std.array_list.Managed(EditedPackageJson).init(allocator);
    defer edited.deinit();

    let trusted: [][]const u8 = [];
    if (manager.options.do.trust_dependencies_from_args) {
        trusted = manager.trusted_deps_to_add_to_package_json.items;
    }

    let any_failed = false;
    for (e of edited.items) {
        if (e.received_requests && trusted.len > 0) {
            const entry = add_remove_with_filter.fetchEntry(manager, &e.target);
            let root = entry.root;
            PackageJSONEditor.editTrustedDependencies(allocator, &root, trusted)?;
            add_remove_with_filter.printPackageJsonIntoCacheEntry(allocator, entry, root);
        }
        if (unchangedOnDisk(manager, &e.target)) continue;
        any_failed = any_failed || !add_remove_with_filter.writeTarget(manager, &e.target);
    }
    if (any_failed) {
        Global.exit(1);
    }
}
