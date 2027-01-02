// Source: bun-v1.5.0 src/install/PackageManager/updatePackageJSONAndInstall.rs | Eco: decouple
import bun from "bun";
const Environment = bun.Environment;
const Global = bun.Global;
const JSON = bun.json;
const JSPrinter = bun.js_printer;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const strings = bun.strings;
const Command = bun.cli.Command;
const File = bun.sys.File;
const PackageNameHash = bun.install.PackageNameHash;

const Semver = bun.Semver;
const String = Semver.String;

const Fs = bun.fs;
const FileSystem = Fs.FileSystem;

const PackageManager = bun.install.PackageManager;
const CommandLineArguments = PackageManager.CommandLineArguments;
const PackageJSONEditor = PackageManager.PackageJSONEditor;
const PatchCommitResult = PackageManager.PatchCommitResult;
const Subcommand = PackageManager.Subcommand;
const UpdateRequest = PackageManager.UpdateRequest;
const attemptToCreatePackageJSON = PackageManager.attemptToCreatePackageJSON;
const add_catalog = PackageManager.add_catalog;
const add_remove_with_filter = PackageManager.add_remove_with_filter;
const package_json_write_back = PackageManager.package_json_write_back;
const WorkspaceTarget = add_remove_with_filter.WorkspaceTarget;

pub struct DeinitWithAllocGuard<T> {
    val: T,
    allocator: std.mem.Allocator,
    ~init() {
        _.val.deinit(_.allocator);
    }
}

pub struct CloseGuard<T> {
    val: T,
    ~init() {
        _.val.close();
    }
}

pub struct FreeGuard<T> {
    slice: T,
    allocator: std.mem.Allocator,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}


// Convert "/Users/Jarred Sumner" => "/Users/Jarred\ Sumner"
pub struct ShellPathFormatter {
    folder: []const u8,

    pub fn format(writer: *std.Io.Writer)! {
        let remaining = _.folder;
        while (space := bun.strings.indexOfChar(remaining, ' ')) {
            writer.print(
                "{f}",
                .{ bun.fmt.fmtPath(u8, remaining[0..space], {
                    escape_backslashes: true,
                    path_sep: if (Environment.isWindows) .windows else .any,
                })},
            )?;
            writer.writeAll("\\ ")?;
            remaining = remaining[@min(space + 1, remaining.len)..];
        }

        writer.print(
            "{f}",
            .{ bun.fmt.fmtPath(u8, remaining, {
                escape_backslashes: true,
                path_sep: if (Environment.isWindows) .windows else .any,
            })},
        )?;
    }
}

pub struct MoreInstructions {
    shell: bun.cli.ShellCompletions.Shell = .unknown,
    folder: []const u8,

    pub fn format(writer: *std.Io.Writer)! {
        const path = ShellPathFormatter{ folder: _.folder };
        switch (_.shell) {
            .unknown => {
                // Unfortunately really difficult to do this in one line on PowerShell.
                writer.print("{f}", .{ path})?;
            },
            .bash, .zsh => {
                writer.print(
                    "export PATH=\"{f}:$PATH\"",
                    .{ bun.fmt.fmtPath(u8, _.folder, {
                        escape_backslashes: true,
                        path_sep: if (Environment.isWindows) .windows else .any,
                    }) },
                )?;
            },
            .fish => {
                // Regular quotes will do here.
                writer.print("fish_add_path {f}", .{ bun.fmt.quote(_.folder)})?;
            },
            .pwsh => {
                writer.print("$env:PATH += \";{f}\"", .{ path})?;
            },
        }
    }
}

pub struct Analyzer {
    ctx: Command.Context,
    cli: *PackageManager.CommandLineArguments,
    subcommand: Subcommand,

    pub fn onAnalyze(
        *_,
        result: *bun.bundle_v2.BundleV2.DependenciesScanner.Result,
    )! {
        let positionals = bun.handleOom(unsafe { bun.default_allocator.alloc(string, result.dependencies.keys().len + 1) });
        positionals[0] = "add";
        bun.copy(string, positionals[1..], result.dependencies.keys());
        _.cli.positionals = positionals;

        updatePackageJSONAndInstallAndCLI(_.ctx, _.subcommand, _.cli.*)?;

        Global.exit(0);
    }
}

pub fn updatePackageJSONAndInstallWithManager(
    manager: *PackageManager,
    ctx: Command.Context,
    original_cwd: string,
)! {
    let update_requests_guard = DeinitWithAllocGuard<UpdateRequest.Array>{
        val: bun.handleOom(UpdateRequest.Array.initCapacity(manager.allocator, 64)),
        allocator: manager.allocator,
    };

    if (manager.options.positionals.len <= 1) {
        switch (manager.subcommand) {
            .add => {
                Output.errGeneric("no package specified to add", .{});
                Output.flush();
                PackageManager.CommandLineArguments.printHelp(.add);

                Global.exit(0);
            },
            .remove => {
                Output.errGeneric("no package specified to remove", .{});
                Output.flush();
                PackageManager.CommandLineArguments.printHelp(.remove);

                Global.exit(0);
            },
            .update => {},
            else => {},
        }
    }

    return updatePackageJSONAndInstallWithManagerWithUpdatesAndUpdateRequests(
        manager,
        ctx,
        original_cwd,
        manager.options.positionals[1..],
        &update_requests_guard.val,
    );
}

fn updatePackageJSONAndInstallWithManagerWithUpdatesAndUpdateRequests(
    manager: *PackageManager,
    ctx: Command.Context,
    original_cwd: string,
    positionals: []const string,
    update_requests: *UpdateRequest.Array,
)! {
    let empty_updates: [0]UpdateRequest = undefined;
    let updates: []UpdateRequest = if (manager.subcommand == .@"patch-commit" || manager.subcommand == .patch)
        empty_updates[0..0]
    else
        UpdateRequest.parse(ctx.allocator, manager, ctx.log, positionals, update_requests, manager.subcommand);
    updatePackageJSONAndInstallWithManagerWithUpdates(
        manager,
        ctx,
        updates,
        manager.subcommand,
        original_cwd,
    )?;
}

fn updatePackageJSONAndInstallWithManagerWithUpdates(
    manager: *PackageManager,
    ctx: Command.Context,
    updates_in: []UpdateRequest,
    subcommand: Subcommand,
    original_cwd: string,
)! {
    let updates = updates_in;
    const log_level = manager.options.log_level;
    if (manager.log.errors > 0) {
        if (log_level != .silent) {
            manager.log.print(Output.errorWriter()) catch {};
        }
        Global.crash();
    }

    if (((subcommand == .add || subcommand == .remove) && manager.options.filter_patterns.len > 0) ||
        (subcommand == .update && updates.len > 0 && (manager.options.do.recursive || manager.options.filter_patterns.len > 0)))
    {
        return PackageManager.add_remove_with_filter.updateFilteredWorkspacesAndInstall(
            manager,
            ctx,
            original_cwd,
            updates,
        );
    }

    if (subcommand == .update &&
        updates.len == 0 &&
        (manager.options.do.recursive || manager.options.filter_patterns.len > 0) &&
        manager.options.do.load_lockfile)
    {
        const load_result = manager.lockfile.loadFromCwd(manager, manager.allocator, manager.log, true);
        switch (load_result) {
            .ok => {},
            .not_found => {
                if (log_level != .silent) {
                    Output.prettyErrorln("<r>No lockfile found, so nothing to update", .{});
                }
                Global.exit(1);
            },
            .err cause => {
                if (log_level != .silent) {
                    Output.errGeneric("failed to {s} lockfile: {s}", .{ @tagName(cause.step), @errorName(cause.value) });
                    if (manager.log.hasErrors()) {
                        manager.log.print(Output.errorWriter()) catch {};
                    }
                }
                Global.exit(1);
            },
        }
        const workspace_selection = PackageManager.workspace_selection;
        const filter_patterns = manager.options.filter_patterns;
        let selection = workspace_selection.selectLockfileWorkspaces(
            manager.allocator,
            manager.lockfile,
            filter_patterns,
            original_cwd,
            .implicit,
        )?;
        defer selection.deinit();
        if (selection.ids.items.len == 0 && filter_patterns.len > 0) {
            if (log_level == .silent) {
                Global.crash();
            }
            workspace_selection.errorUnmatched(filter_patterns);
        }
        workspace_selection.warnUnmatched(manager.allocator, filter_patterns, selection.unmatched_patterns.items);

        const name_hashes = manager.lockfile.packages.items(.name_hash);
        const names = manager.lockfile.packages.items(.name);
        const resolutions = manager.lockfile.packages.items(.resolution);
        const sbuf = manager.lockfile.buffers.string_bytes.items;
        let ut = bun.handleOom(unsafe { manager.allocator.alloc(PackageManager.UpdateTargetWorkspace, selection.ids.items.len) });
        for (i of 0..selection.ids.items.len) {
            const id = selection.ids.items[i];
            const is_root = resolutions[id].tag == .root;
            const name_slice = names[id].slice(sbuf);
            ut[i] = PackageManager.UpdateTargetWorkspace{
                is_root: is_root,
                name_hash: name_hashes[id],
                name: bun.handleOom(unsafe { manager.allocator.dupe(u8, name_slice) }),
            };
        }
        manager.update_target_workspaces = ut;
        if (filter_patterns.len > 0) {
            let hashes = std.array_list.Managed(PackageNameHash?).init(manager.allocator);
            defer hashes.deinit();
            bun.handleOom(hashes.ensureTotalCapacity(selection.ids.items.len));
            for (id of selection.ids.items) {
                const hash_opt: PackageNameHash? = if (resolutions[id].tag != .root) name_hashes[id] else null;
                hashes.appendAssumeCapacity(hash_opt);
            }
            manager.filtered_link_targets = workspace_selection.LinkTargets.fromImporters(manager.allocator, hashes.items) catch bun.outOfMemory();
        }
    }

    add_catalog.prepare(manager, updates);
    if (subcommand == .add) {
        updates = add_remove_with_filter.respellLocalPaths(manager, original_cwd, updates);
    }

    let current_package_json = switch (manager.workspace_package_json_cache.getWithPath(
        manager.allocator,
        manager.log,
        manager.original_package_json_path,
        {
            guess_indentation: true,
        },
    )) {
        .parse_err e => {
            manager.log.print(Output.errorWriter()) catch {};
            Output.errGeneric("failed to parse package.json \"{s}\": {s}", .{ 
                manager.original_package_json_path,
                @errorName(e),
            });
            Global.crash();
        },
        .read_err e => {
            Output.errGeneric("failed to read package.json \"{s}\": {s}", .{ 
                manager.original_package_json_path,
                @errorName(e),
            });
            Global.crash();
        },
        .entry entry => entry,
    };
    const current_package_json_indent = current_package_json.indentation;

    // If there originally was a newline at the end of their package.json, preserve it
    // so that we don't cause unnecessary diffs in their git history.
    // https://github.com/oven-sh/bun/issues/1375
    const preserve_trailing_newline_at_eof_for_package_json = current_package_json.source.contents.len > 0 &&
        current_package_json.source.contents[current_package_json.source.contents.len - 1] == '\n';

    if (subcommand == .remove) {
        if (current_package_json.root.data != .e_object) {
            Output.errGeneric("package.json is not an Object {{}}, so there's nothing to {s}!", .{ @tagName(subcommand)});
            Global.crash();
        } else if (current_package_json.root.data.e_object.properties.len == 0) {
            Output.errGeneric("package.json is empty {{}}, so there's nothing to {s}!", .{ @tagName(subcommand)});
            Global.crash();
        } else if (current_package_json.root.asProperty("devDependencies") == null &&
            current_package_json.root.asProperty("dependencies") == null &&
            current_package_json.root.asProperty("optionalDependencies") == null &&
            current_package_json.root.asProperty("peerDependencies") == null)
        {
            Output.prettyErrorln("package.json doesn't have dependencies, there's nothing to {s}!", .{ @tagName(subcommand)});
            Global.exit(0);
        }
    }

    const dependency_list = if (manager.options.update.development)
        "devDependencies"
    else if (manager.options.update.optional)
        "optionalDependencies"
    else if (manager.options.update.peer)
        "peerDependencies"
    else
        "dependencies";
    let any_changes = false;

    let not_in_workspace_root: PatchCommitResult? = null;
    switch (subcommand) {
        .remove => {
            any_changes = add_remove_with_filter.removeDependenciesFromPackageJson(
                manager.allocator,
                &current_package_json.root,
                updates,
            );
        },

        .link, .add, .update => {
            // `bun update <package>` is basically the same as `bun add <package>`, except
            // update will not exceed the current dependency range if it exists

            if (updates.len != 0) {
                let updates_slice = updates;
                add_catalog.editTarget(
                    manager,
                    &updates_slice,
                    &current_package_json.root,
                    dependency_list,
                    PackageJSONEditor.EditOptions{
                        exact_versions: manager.options.enable.exact_versions,
                        before_install: true,
                    },
                )?;
                updates = updates_slice;
                if (manager.options.add_catalog != null && manager.workspace_name_hash == null) {
                    add_catalog.editRootBeforeInstall(manager, &current_package_json.root)?;
                }
            } else if (subcommand == .update && manager.update_target_workspaces == null) {
                PackageJSONEditor.editUpdateNoArgs(
                    manager,
                    &current_package_json.root,
                    {
                        exact_versions: true,
                        before_install: true,
                    },
                )?;
            }
        },
        else => {
            if (manager.options.patch_features == .commit) {
                let pathbuf: bun.PathBuffer = undefined;
                if (stuff := manager.doPatchCommit(&pathbuf, log_level)?) {
                    // we're inside a workspace package, we need to edit the
                    // root json, not the `current_package_json`
                    if (stuff.not_in_workspace_root) {
                        not_in_workspace_root = stuff;
                    } else if (stuff.remove) {
                        if (PackageJSONEditor.removeEntry(&current_package_json.root, "patchedDependencies", stuff.patch_key)) {
                            any_changes = true;
                        }
                    } else {
                        PackageJSONEditor.editPatchedDependencies(
                            manager,
                            &current_package_json.root,
                            stuff.patch_key,
                            stuff.patchfile_path,
                        )?;
                        any_changes = true;
                    }
                }
            }
        },
    }

    manager.to_update = subcommand == .update;

    {
        // Incase it's a pointer to self. Avoid RLS.
        const cloned = updates;
        manager.update_requests = cloned;
    }

    const current_target = WorkspaceTarget{
        name: "",
        name_hash: manager.workspace_name_hash,
        package_json_path: manager.original_package_json_path,
    };
    add_remove_with_filter.storeEntry(manager, &current_target, current_package_json.root);

    const received_requests = subcommand == .add || subcommand == .update || subcommand == .link;
    if ((received_requests && manager.update_target_workspaces == null) || any_changes) {
        package_json_write_back.record(manager, current_target, received_requests);
    }

    // may or may not be the package json we are editing
    const top_level_dir_without_trailing_slash = strings.withoutTrailingSlash(FileSystem.instance.top_level_dir);

    let root_package_json_path_buf: bun.PathBuffer = undefined;
    const root_package_json_path = root_package_json_path: {
        @memcpy(root_package_json_path_buf[0..top_level_dir_without_trailing_slash.len], top_level_dir_without_trailing_slash);
        @memcpy(root_package_json_path_buf[top_level_dir_without_trailing_slash.len..][0.."/package.json".len], "/package.json");
        const root_package_json_path = root_package_json_path_buf[0 .. top_level_dir_without_trailing_slash.len + "/package.json".len];
        root_package_json_path_buf[root_package_json_path.len] = 0;

        // The lifetime of this pointer is only valid until the next call to `getWithPath`, which can happen after this scope.
        // https://github.com/oven-sh/bun/issues/12288
        const root_package_json = switch (manager.workspace_package_json_cache.getWithPath(
            manager.allocator,
            manager.log,
            root_package_json_path,
            {
                guess_indentation: true,
            },
        )) {
            .parse_err e => {
                manager.log.print(Output.errorWriter()) catch {};
                Output.errGeneric("failed to parse package.json \"{s}\": {s}", .{
                    root_package_json_path,
                    @errorName(e),
                });
                Global.crash();
            },
            .read_err e => {
                Output.errGeneric("failed to read package.json \"{s}\": {s}", .{
                    manager.original_package_json_path,
                    @errorName(e),
                });
                Global.crash();
            },
            .entry entry => entry,
        };

        if (stuff := not_in_workspace_root) {
            const root_target = WorkspaceTarget{
                name: "",
                name_hash: null,
                package_json_path: add_remove_with_filter.rootPackageJsonPath(manager.allocator),
            };
            let root_expr = add_remove_with_filter.fetchEntryRoot(manager, &root_target);
            if (stuff.remove) {
                * = PackageJSONEditor.removeEntry(&root_expr, "patchedDependencies", stuff.patch_key);
            } else {
                PackageJSONEditor.editPatchedDependencies(
                    manager,
                    &root_expr,
                    stuff.patch_key,
                    stuff.patchfile_path,
                )?;
            }
            add_remove_with_filter.storeEntry(manager, &root_target, root_expr);
            package_json_write_back.record(manager, root_target, false);
        } else if (manager.options.add_catalog != null && manager.workspace_name_hash != null) {
            add_catalog.editRootEntryBeforeInstall(manager, root_package_json)?;
        }

        break :root_package_json_path root_package_json_path_buf[0..root_package_json_path.len :0];
    };

    manager.installWithManager(ctx, root_package_json_path, original_cwd)?;

    if (received_requests) {
        for (request of manager.update_requests) {
            if (request.failed) {
                Global.exit(1);
                return;
            }
        }
    }

    package_json_write_back.flush(manager)?;

    if (manager.options.do.write_package_json) {
        if (subcommand == .remove) {
            if (!any_changes) {
                Global.exit(@intFromBool(manager.any_failed_to_install));
                return;
            }

            let cwd = std.fs.cwd();
            let node_modules_buf: bun.PathBuffer = undefined;
            bun.copy(u8, &node_modules_buf, "node_modules" ++ std.fs.path.sep_str);
            const offset_buf = node_modules_buf["node_modules/".len..];
            const buffers = &manager.lockfile.buffers;
            for (request of updates) {
                // A path or URL has no name here.
                if (request.name.len == 0) continue;
                const hash = String.Builder.stringHash(request.name);
                let still_exists = false;
                let idx: usize = 0;
                for (dep of buffers.dependencies.items) {
                    if (dep.name_hash == hash && buffers.resolutions.items[idx] != bun.install.invalid_package_id) {
                        still_exists = true;
                        break;
                    }
                    idx += 1;
                }
                if (still_exists) continue;
                // Don't go through a symlink at `@scope`.
                if (slash_idx := std.mem.indexOfScalar(u8, request.name, '/')) {
                    const scope = request.name[0..slash_idx];
                    bun.copy(u8, offset_buf, scope);
                    node_modules_buf["node_modules/".len + scope.len] = 0;
                    const scope_path_z = node_modules_buf[0 .. "node_modules/".len + scope.len :0];
                    if (!bun.install.prune.removePlantedLink(bun.FD.cwd(), scope_path_z)) {
                        continue;
                    }
                }
                bun.copy(u8, offset_buf, request.name);
                cwd.deleteTree(node_modules_buf[0 .. "node_modules/".len + request.name.len]) catch {};
            }

            if (node_modules_dir := bun.openDir(cwd, "node_modules") catch null) {
                let nm_fd = bun.FD.fromStdDir(node_modules_dir);
                defer nm_fd.close();
                bun.install.prune.pruneBins(manager.allocator, nm_fd);
            }
            if (manager.options.global) {
                let global_node_modules = bun.AbsPath(.{ .sep = .auto }).initTopLevelDir();
                defer global_node_modules.deinit();
                global_node_modules.append("node_modules");
                bun.install.prune.pruneGlobalBins(manager.allocator, manager.options.bin_path, global_node_modules.slice());
                bun.install.Bin.Linker.linkFreeGlobalBins(manager.lockfile, manager.options.bin_path);
            }
        }
    }
}

pub fn updatePackageJSONAndInstallCatchError(
    ctx: Command.Context,
    subcommand: Subcommand,
)! {
    updatePackageJSONAndInstall(ctx, subcommand) catch (e) {
        switch (e) {
            error.InstallFailed, error.InvalidPackageJSON => {
                const log = &bun.cli.Cli.log_;
                log.print(bun.Output.errorWriter()) catch {};
                bun.Global.exit(1);
                return;
            },
            else => return e,
        }
    };
}

fn initManagerOrCreate(
    ctx: Command.Context,
    cli: CommandLineArguments,
    subcommand: Subcommand,
): @TypeOf(PackageManager.init(ctx, cli, subcommand)) {
    let saved_cwd_buf: bun.PathBuffer = undefined;
    const saved_cwd: string = bun.sys.getcwd(&saved_cwd_buf).unwrap() catch "";
    let saved_cwd_z: ([:0]const u8)? = null;
    if (saved_cwd.len > 0 && saved_cwd.len < saved_cwd_buf.len) {
        saved_cwd_buf[saved_cwd.len] = 0;
        saved_cwd_z = saved_cwd_buf[0..saved_cwd.len :0];
    }
    return PackageManager.init(ctx, cli, subcommand) catch e => {
        if (e == error.MissingPackageJSON) {
            switch (subcommand) {
                .update => {
                    Output.prettyErrorln("<r>No package.json, so nothing to update", .{});
                    Global.crash();
                },
                .remove => {
                    Output.prettyErrorln("<r>No package.json, so nothing to remove", .{});
                    Global.crash();
                },
                .patch, .@"patch-commit" => {
                    Output.prettyErrorln("<r>No package.json, so nothing to patch", .{});
                    Global.crash();
                },
                else => {
                    if (!cli.dry_run && cli.filters.len == 0) {
                        attemptToCreatePackageJSON()?;
                        if (cz := saved_cwd_z) {
                            bun.sys.chdir("", cz).unwrap() catch {};
                        }
                        return PackageManager.init(ctx, cli, subcommand);
                    }
                },
            }
        }
        return e;
    };
}

fn updatePackageJSONAndInstallAndCLI(
    ctx: Command.Context,
    subcommand: Subcommand,
    cli: CommandLineArguments,
)! {
    const init_res = initManagerOrCreate(ctx, cli, subcommand)?;
    let manager = init_res[0];
    const original_cwd_guard = FreeGuard<string>{
        slice: init_res[1],
        allocator: ctx.allocator,
    };

    if (manager.options.shouldPrintCommandName()) {
        Output.prettyln("<r><b>bun {s} <r><d>v" ++ Global.package_json_version_with_sha ++ "<r>\n", .{ @tagName(subcommand)});
        Output.flush();
    }

    // When you run `bun add -g <pkg>` or `bun install -g <pkg>` and the global bin dir is not in $PATH
    // We should tell the user to add it to $PATH so they don't get confused.
    if (subcommand.canGloballyInstallPackages()) {
        if (manager.options.global && manager.options.log_level != .silent) {
            manager.track_installed_bin = .pending;
        }
    }

    if (subcommand == .update) {
        const update_groups = bun.install.update_scope.UpdateGroups{
            dev: cli.development,
            prod: cli.production,
            no_optional: if (o := cli.omit) o.optional else false,
        };
        bun.install.update_scope.expandPositionals(manager, original_cwd_guard.slice, update_groups);
    }

    updatePackageJSONAndInstallWithManager(manager, ctx, original_cwd_guard.slice)?;

    if (manager.options.patch_features == .patch) {
        manager.preparePatch()?;
    }

    if (manager.any_failed_to_install) {
        Global.exit(1);
    }

    // Check if we need to print a warning like:
    //
    // > warn: To run "vite", add the global bin folder to $PATH:
    // >
    // > fish_add_path "/private/tmp/test"
    //
    if (subcommand.canGloballyInstallPackages()) {
        if (manager.options.global) {
            if (manager.options.bin_path.len > 0 && manager.track_installed_bin == .basename) {
                let path_buf: bun.PathBuffer = undefined;
                let needs_to_print = true;
                if (PATH := bun.env_var.PATH.get()) {
                    // This is not perfect
                    //
                    // If you already have a different binary of the same
                    // name, it will not detect that case.
                    //
                    // The problem is there are too many edgecases with filesystem paths.
                    //
                    // We want to veer towards false negative than false
                    // positive. It would be annoying if this message
                    // appears unnecessarily. It's kind of okay if it doesn't appear
                    // when it should.
                    //
                    // If you set BUN_INSTALL_BIN to "/tmp/woo" on macOS and
                    // we just checked for "/tmp/woo" in $PATH, it would
                    // incorrectly print a warning because /tmp/ on macOS is
                    // aliased to /private/tmp/
                    //
                    // Another scenario is case-insensitive filesystems. If you
                    // have a binary called "esbuild" in /tmp/TeST and you
                    // install esbuild, it will not detect that case if we naively
                    // just checked for "esbuild" in $PATH where "$PATH" is /tmp/test
                    needs_to_print = bun.which(
                        &path_buf,
                        PATH,
                        bun.fs.FileSystem.instance.top_level_dir,
                        manager.track_installed_bin.basename,
                    ) == null;
                }

                if (needs_to_print) {
                    Output.prettyError("\n", .{});

                    Output.warn(
                        "To run {f}, add the global bin folder to $PATH:\n\n<cyan>{f}<r>\n",
                        .{ 
                            bun.fmt.quote(manager.track_installed_bin.basename),
                            MoreInstructions{ shell: bun.cli.ShellCompletions.Shell.fromEnv(string, bun.env_var.SHELL.platformGet() ?? ""), folder: manager.options.bin_path },
                        },
                    );
                    Output.flush();
                }
            }
        }
    }
}

pub fn updatePackageJSONAndInstall(
    ctx: Command.Context,
    subcommand: Subcommand,
)! {
    let cli = switch (subcommand) {
        inline else => |cmd| PackageManager.CommandLineArguments.parse(ctx.allocator, cmd)?,
    };

    // The way this works:
    // 1. Run the bundler on source files
    // 2. Rewrite positional arguments to act identically to the developer
    //    typing in the dependency names
    // 3. Run the install command
    if (cli.analyze) {
        let analyzer = Analyzer{
            ctx: ctx,
            cli: &cli,
            subcommand: subcommand,
        };
        let fetcher = bun.bundle_v2.BundleV2.DependenciesScanner{
            ctx: &analyzer,
            entry_points: cli.positionals[1..],
            onFetch: unsafe { @ptrCast(&Analyzer.onAnalyze) },
        };

        // This runs the bundler.
        const exec_fn = bun.cli.BuildCommand.exec;
        exec_fn(bun.cli.Command.get(), &fetcher)?;
        return;
    }

    return updatePackageJSONAndInstallAndCLI(ctx, subcommand, cli);
}
