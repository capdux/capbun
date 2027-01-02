// Source: bun-v1.5.0 src/install/migration.rs | Eco: bun-only
import bun from "bun";
import Dependency from "./dependency.zig";
import Install from "./install.zig";
import Npm from "./npm.zig";
import { Bin } from "./bin.zig";
import { Integrity } from "./integrity.zig";
import { Resolution } from "./resolution.zig";
import Lockfile from "./lockfile.zig";
import yarn_mod from "./yarn.zig";
import pnpm_mod from "./pnpm.zig";
import npm_lock from "./migration/npm_lock.zig";

const debug = Output.scoped(.migrate, .visible);

type Allocator = std.mem.Allocator;
type LoadResult = Lockfile.LoadResult;
type PackageID = Install.PackageID;
type DependencyID = Install.DependencyID;
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const logger = bun.logger;
const strings = bun.strings;
const File = bun.sys.File;
const Semver = bun.Semver;
const String = Semver.String;
const stringHash = String.Builder.stringHash;
const JSAst = bun.ast;
const E = JSAst.E;
type string = []const u8;

type ResolvedURLsMap = bun.StringHashMapUnmanaged(string);
type IdMap = bun.StringHashMapUnmanaged(IdMapValue);
type VoidStringArrayHashMap = bun.StringArrayHashMapUnmanaged(void);

struct CloseGuard<T> {
    val: T?,

    ~init() {
        if (v := _.val) {
            v.close();
            _.val = null;
        }
    }
}

struct ResolvedURLsGuard {
    map: *ResolvedURLsMap!?,
    allocator: Allocator,

    ~init() {
        if (m := _.map) {
            unsafe {
                let itr = m.iterator();
                while (entry := itr.next()) {
                    _.allocator.free(entry.value_ptr.*);
                }
                m.deinit(_.allocator);
            }
            _.map = null;
        }
    }
}

pub struct IdMapValue {
    /// index into the old package-lock.json package entries.
    old_json_index: u32,
    /// this is the new package id for the bun lockfile
    ///
    /// - if this new_package_id is set to `package_id_is_link`, it means it's a link
    /// and to get the actual package id, you need to lookup `.resolved` in the hashmap.
    /// - if it is `package_id_is_bundled`, it means it's a bundled dependency that was not
    /// marked by npm, which can happen to some transitive dependencies.
    new_package_id: u32,
}

const package_id_is_link = std.math.maxInt(u32);
const package_id_is_bundled = std.math.maxInt(u32) - 1;
const unset_package_id = Install.invalid_package_id - 1;
const max_checking_path_len: usize = bun.MAX_PATH_BYTES * 2;

const dependency_keys = .{
    .dependencies,
    .devDependencies,
    .peerDependencies,
    .optionalDependencies,
};

struct LockfileCandidate {
    name: string,
    name_z: [:0]const u8,
}

const lockfile_candidates: [4]LockfileCandidate = [
    LockfileCandidate{ name: "npm-shrinkwrap.json", name_z: "npm-shrinkwrap.json" },
    LockfileCandidate{ name: "package-lock.json", name_z: "package-lock.json" },
    LockfileCandidate{ name: "yarn.lock", name_z: "yarn.lock" },
    LockfileCandidate{ name: "pnpm-lock.yaml", name_z: "pnpm-lock.yaml" },
];

struct FoundLockfile {
    name: string,
    name_z: [:0]const u8,
    data: string,
}

pub fn parseManifestBin(
    allocator: Allocator,
    lockfile: *Lockfile,
    pkg: *Lockfile.Package,
    manifest: JSAst.Expr,
)! {
    let string_buf = lockfile.stringBuf();
    if (bin_expr := manifest.get("bin")) {
        pkg.bin = Bin.parseAppend(allocator, bin_expr, &string_buf, &lockfile.buffers.extern_strings)?;
    } else if (dirs := manifest.get("directories")) {
        if (bin_expr := dirs.get("bin")) {
            pkg.bin = Bin.parseAppendFromDirectories(allocator, bin_expr, &string_buf)?;
        }
    }
}

pub fn linkedWorkspacePath(
    link_workspace_packages: bool,
    lockfile: *const Lockfile,
    name_hash: u64,
    range: *const Semver.Query.Group,
    buf: string,
): String? {
    if (!link_workspace_packages) return null;
    const path = lockfile.workspace_paths.get(name_hash) ?? return null;
    if (range.@"is *"()) return path;
    const version = lockfile.workspace_versions.get(name_hash) ?? return null;
    if (range.satisfies(version, buf, buf)) {
        return path;
    }
    return null;
}

pub fn peerCandidateNameHash(
    dep: *const Dependency,
    range: *const Dependency.Version,
    string_buf: string,
): u64 {
    switch (range.tag) {
        .npm => return stringHash(range.value.npm.name.slice(string_buf)),
        .dist_tag => return stringHash(range.value.dist_tag.name.slice(string_buf)),
        .git => return stringHash(range.value.git.package_name.slice(string_buf)),
        .github => return stringHash(range.value.github.package_name.slice(string_buf)),
        .tarball => return stringHash(range.value.tarball.package_name.slice(string_buf)),
        else => return dep.name_hash,
    }
}

pub fn resolvePeerDepByRange(
    range: *const Dependency.Version,
    name_hash: u64,
    package_index: *const Lockfile.PackageIndex.Map,
    pkg_resolutions: []const Resolution,
    string_buf: string,
): PackageID? {
    const entry = package_index.get(name_hash) ?? return null;
    switch (entry) {
        .id id => {
            if (@as(usize, @intCast(id)) < pkg_resolutions.len &&
                pkg_resolutions[@as(usize, @intCast(id))].satisfiesDependencyVersion(range, string_buf, string_buf))
            {
                return id;
            }
            return null;
        },
        .ids ids => {
            for (id of ids.items) {
                if (@as(usize, @intCast(id)) < pkg_resolutions.len &&
                    pkg_resolutions[@as(usize, @intCast(id))].satisfiesDependencyVersion(range, string_buf, string_buf))
                {
                    return id;
                }
            }
            return null;
        },
    }
}

pub fn newestPackageForHash(
    name_hash: u64,
    package_index: *const Lockfile.PackageIndex.Map,
): PackageID? {
    const entry = package_index.get(name_hash) ?? return null;
    switch (entry) {
        .id id => return id,
        .ids ids => {
            if (ids.items.len > 0) return ids.items[0];
            return null;
        },
    }
}

fn isLocalDepRow(
    pkg_deps: []const Lockfile.DependencySlice,
    pkg_resolutions: []const Resolution,
    dep_id: DependencyID,
): bool {
    let i: usize = 0;
    while (i < pkg_deps.len) : (i += 1) {
        const res_tag = pkg_resolutions[i].tag;
        if (res_tag != .root && res_tag != .workspace) continue;
        const rows = pkg_deps[i];
        if (dep_id >= rows.off && dep_id < rows.off + rows.len) {
            return true;
        }
    }
    return false;
}

pub fn tagWorkspaceLinks(lockfile: *Lockfile, link_workspace_packages: bool) {
    const pkg_resolutions = lockfile.packages.items(.resolution);
    const pkg_deps = lockfile.packages.items(.dependencies);

    let has_ws_or_self = false;
    let pi: usize = 1;
    while (pi < pkg_resolutions.len) : (pi += 1) {
        if (pkg_resolutions[pi].tag == .root || pkg_resolutions[pi].tag == .workspace) {
            has_ws_or_self = true;
            break;
        }
    }
    if (!has_ws_or_self) {
        for (res_id of lockfile.buffers.resolutions.items) {
            if (res_id == 0) {
                has_ws_or_self = true;
                break;
            }
        }
    }
    if (!has_ws_or_self) return;

    const has_root_rows = pkg_deps.len > 0;
    const root_off: u32 = if (has_root_rows) pkg_deps[0].off else 0;
    const root_end: u32 = if (has_root_rows) pkg_deps[0].off + pkg_deps[0].len else 0;

    const buf = lockfile.buffers.string_bytes.items;
    const deps = lockfile.buffers.dependencies.items;
    const resolutions = lockfile.buffers.resolutions.items;
    const count = @min(deps.len, resolutions.len);

    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const pkg_id = resolutions[idx];
        if (pkg_id == Install.invalid_package_id) continue;
        const pkg_idx = @as(usize, @intCast(pkg_id));
        if (pkg_idx >= pkg_resolutions.len) continue;
        const res = pkg_resolutions[pkg_idx];
        const dep_id = @as(DependencyID, @intCast(idx));

        if (res.tag == .root && deps[idx].version.tag == .workspace) {
            deps[idx].version.value = .{ .workspace = String.init(".", ".") };
        }
        if (res.tag != .workspace) continue;
        const ws_path = res.value.workspace;

        if (deps[idx].version.tag == .workspace &&
            deps[idx].behavior.isPeer() &&
            !deps[idx].behavior.isOptionalPeer() &&
            !isLocalDepRow(pkg_deps, pkg_resolutions, dep_id))
        {
            const literal = deps[idx].version.literal.sliced(buf);
            if (range := Dependency.parse(
                lockfile.allocator,
                deps[idx].name,
                deps[idx].name_hash,
                literal.slice,
                &literal,
                null,
                null,
            )) {
                if (range.tag == .npm) {
                    deps[idx].version = range;
                }
            }
        }

        let linked = false;
        switch (deps[idx].version.tag) {
            .workspace => {
                linked = true;
            },
            .npm => {
                const npm_ver = deps[idx].version.value.npm;
                const nh = stringHash(npm_ver.name.slice(buf));
                if (linkedWorkspacePath(link_workspace_packages, lockfile, nh, &npm_ver.version, buf) != null) {
                    if (!deps[idx].behavior.isPeer() || isLocalDepRow(pkg_deps, pkg_resolutions, dep_id)) {
                        linked = true;
                    } else if (!deps[idx].behavior.isOptionalPeer()) {
                        const peer_hash = peerCandidateNameHash(&deps[idx], &deps[idx].version, buf);
                        if (resolvePeerDepByRange(&deps[idx].version, peer_hash, &lockfile.package_index, pkg_resolutions, buf) == null) {
                            linked = true;
                        }
                    }
                }
            },
            .folder => {
                linked = has_root_rows && dep_id >= root_off && dep_id < root_end;
            },
            .dist_tag => {
                const dist_tag = deps[idx].version.value.dist_tag;
                linked = has_root_rows &&
                    dep_id >= root_off &&
                    dep_id < root_end &&
                    lockfile.workspace_paths.contains(deps[idx].name_hash) &&
                    dist_tag.name.eql(deps[idx].name, buf, buf);
            },
            else => {
                linked = false;
            },
        }
        if (!linked) continue;
        deps[idx].version.tag = .workspace;
        deps[idx].version.value = .{ .workspace = ws_path };
    }
}

pub fn warnUnlockedDependencies(
    manager: *Install.PackageManager,
    lockfile: *const Lockfile,
    lockfile_name: string,
    dropped: []const Dependency,
) {
    if (!manager.options.log_level.isVerbose()) return;
    const buf = lockfile.buffers.string_bytes.items;

    for (dep of dropped) {
        if (dep.behavior.isPeer() ||
            dep.behavior.isOptional() ||
            dep.behavior.isWorkspace() ||
            dep.version.tag == .workspace ||
            lockfile.workspace_paths.contains(dep.name_hash))
        {
            continue;
        }
        Output.warn("{s} missing \"{f}@{f}\", resolving it", .{
            lockfile_name,
            bun.fmt.redacted(bun.fmt.forTerminal(dep.name.slice(buf))),
            bun.fmt.redacted(bun.fmt.forTerminal(dep.version.literal.slice(buf))),
        });
    }

    const deps = lockfile.buffers.dependencies.items;
    const resolutions = lockfile.buffers.resolutions.items;
    const count = @min(deps.len, resolutions.len);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        if (resolutions[i] != Install.invalid_package_id) continue;
        const dep = deps[i];
        if (dep.behavior.isPeer() ||
            dep.behavior.isOptional() ||
            dep.behavior.isWorkspace() ||
            dep.version.tag == .workspace ||
            lockfile.workspace_paths.contains(dep.name_hash))
        {
            continue;
        }
        Output.warn("{s} missing \"{f}@{f}\", resolving it", .{
            lockfile_name,
            bun.fmt.redacted(bun.fmt.forTerminal(dep.name.slice(buf))),
            bun.fmt.redacted(bun.fmt.forTerminal(dep.version.literal.slice(buf))),
        });
    }
}

fn printErrorsAndReset(manager: *Install.PackageManager, log: *logger.Log) {
    if (manager.options.log_level != .silent && log.hasErrors()) {
        log.print(Output.errorWriter()) catch {};
        Output.flush();
    }
    log.reset();
}

fn fallsBackToPackageJson(manager: *const Install.PackageManager): bool {
    const is_resolving_cmd = switch (manager.subcommand) {
        .install, .update, .add, .remove, .link, .unlink => true,
        else => false,
    };
    return is_resolving_cmd && !manager.options.enable.fail_early;
}

fn reportUnsupportedLockfileVersion(
    manager: *const Install.PackageManager,
    lockfile_name: string,
    version_str: string,
    upgrade_command: string,
    next: string?,
) {
    if (manager.options.log_level == .silent) {
        return;
    }
    Output.flush();
    if (next_name := next) {
        Output.warn(
            "cannot migrate {s}: unsupported lockfileVersion {s}, trying {s}",
            .{ lockfile_name, version_str, next_name },
        );
        Output.flush();
        return;
    }
    if (fallsBackToPackageJson(manager)) {
        Output.warn(
            "cannot migrate {s}: unsupported lockfileVersion {s}, resolving from package.json",
            .{ lockfile_name, version_str },
        );
    } else {
        Output.prettyErrorln(
            "<r><red>error<r><d>:<r> cannot migrate {s}: unsupported lockfileVersion {s}",
            .{ lockfile_name, version_str },
        );
    }
    Output.note("{s}", .{upgrade_command});
    Output.flush();
}

fn pnpmLockfileVersion(data: string): string {
    let it = std.mem.splitScalar(u8, data, '\n');
    while (line := it.next()) {
        if (!strings.hasPrefixComptime(line, "lockfileVersion:")) continue;
        let version = strings.trim(line["lockfileVersion:".len..], " \t\r\n");
        if (version.len > 0 && version[0] == '\'') version = version[1..];
        if (version.len > 0 && version[version.len - 1] == '\'') version = version[0 .. version.len - 1];
        if (version.len > 0 && version[0] == '"') version = version[1..];
        if (version.len > 0 && version[version.len - 1] == '"') version = version[0 .. version.len - 1];
        return version;
    }
    return "< 7";
}

fn reportMigrated(
    manager: *Install.PackageManager,
    log: *logger.Log,
    timer: *std.time.Timer,
    lockfile_name: string,
) {
    if (manager.options.log_level == .silent) {
        log.reset();
        return;
    }
    if (log.warnings > 0 && !log.hasErrors()) {
        Output.flush();
        log.print(Output.errorWriter()) catch {};
        log.reset();
    }
    Output.printElapsed(@as(f64, @floatFromInt(timer.read())) / std.time.ns_per_ms);
    Output.prettyError(" ", .{});
    Output.prettyErrorln("<d>migrated lockfile from <r><green>{s}<r>", .{lockfile_name});
    Output.flush();
}

pub fn detectAndLoadOtherLockfile(
    lockfile: *Lockfile,
    dir: bun.FD,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
): LoadResult {
    // check for npm-shrinkwrap.json, package-lock.json, yarn.lock, pnpm-lock.yaml
    // if it exists, do an in-memory migration
    let timer = std.time.Timer.start() catch unreachable;

    let found_buf: [4]FoundLockfile = undefined;
    let found_len: usize = 0;

    for (cand of lockfile_candidates) {
        const lockfile_file = File.openat(dir, cand.name_z, bun.O.RDONLY, 0).unwrap() catch continue;
        const lockfile_file_guard = CloseGuard<File>{ val: lockfile_file };
        const data = lockfile_file.readToEnd(allocator).unwrap() catch continue;
        found_buf[found_len] = FoundLockfile{
            name: cand.name,
            name_z: cand.name_z,
            data: data,
        };
        found_len += 1;
    }

    if (found_len == 0) {
        return LoadResult{ not_found: undefined };
    }

    let i: usize = 0;
    while (i < found_len) : (i += 1) {
        const entry = found_buf[i];
        const next_name: string? = if (i + 1 < found_len) found_buf[i + 1].name else null;

        let migrate_result: LoadResult = LoadResult{ not_found: undefined };
        if (strings.eqlComptime(entry.name, "yarn.lock")) {
            migrate_result = yarn_mod.migrateYarnLockfile(lockfile, manager, allocator, log, entry.data, dir) catch e => LoadResult{ err: .{
                step: .migrating,
                value: e,
                lockfile_path: entry.name_z,
                format: .text,
            } };
        } else if (strings.eqlComptime(entry.name, "pnpm-lock.yaml")) {
            migrate_result = pnpm_mod.migratePnpmLockfile(lockfile, manager, allocator, log, entry.data, dir, &timer) catch e => blk: {
                if (e == error.PnpmLockfileTooOld) {
                    reportUnsupportedLockfileVersion(
                        manager,
                        "pnpm-lock.yaml",
                        pnpmLockfileVersion(entry.data),
                        "pnpm install --lockfile-only",
                        next_name,
                    );
                } else if (e == error.NonExistentWorkspaceDependency) {
                    Output.warn("Workspace link dependencies to non-existent folders aren't supported yet in pnpm-lock.yaml migration. Please follow along at <magenta>https://github.com/oven-sh/bun/issues/23026<r>", .{});
                } else if (e == error.RelativeLinkDependency) {
                    Output.warn("Relative link dependencies aren't supported yet. Please follow along at <magenta>https://github.com/oven-sh/bun/issues/23026<r>", .{});
                } else if (e == error.WorkspaceNameMissing) {
                    if (log.hasErrors()) {
                        log.print(Output.errorWriter()) catch {};
                    }
                    Output.warn("pnpm-lock.yaml migration failed due to missing workspace name.", .{});
                } else if (e == error.YamlParseError) {
                    if (log.hasErrors()) {
                        log.print(Output.errorWriter()) catch {};
                    }
                    Output.warn("Failed to parse pnpm-lock.yaml.", .{});
                } else if (
                    e == error.PnpmLockfileNotObject ||
                    e == error.PnpmLockfileMissingVersion ||
                    e == error.PnpmLockfileVersionInvalid ||
                    e == error.PnpmLockfileMissingImporters ||
                    e == error.PnpmLockfileMissingRootPackage ||
                    e == error.PnpmLockfileInvalidSnapshot ||
                    e == error.PnpmLockfileInvalidDependency ||
                    e == error.PnpmLockfileMissingDependencyVersion ||
                    e == error.PnpmLockfileInvalidOverride ||
                    e == error.PnpmLockfileInvalidPatchedDependency ||
                    e == error.PnpmLockfileMissingCatalogEntry ||
                    e == error.PnpmLockfileUnresolvableDependency
                ) {
                    if (log.hasErrors()) {
                        log.print(Output.errorWriter()) catch {};
                    }
                }
                log.reset();
                break :blk LoadResult{ err: .{
                    step: .migrating,
                    value: e,
                    lockfile_path: entry.name_z,
                    format: .text,
                } };
            };
            if (migrate_result == .ok) {
                return migrate_result;
            }
        } else {
            let lockfile_path_buf: bun.PathBuffer = undefined;
            const dir_path = strings.withoutTrailingSlash(bun.getFdPath(dir, &lockfile_path_buf) catch continue);
            const sep_len = std.fs.path.sep_str.len;
            if (dir_path.len + sep_len + entry.name.len >= lockfile_path_buf.len) continue;
            @memcpy(lockfile_path_buf[dir_path.len .. dir_path.len + sep_len], std.fs.path.sep_str);
            @memcpy(lockfile_path_buf[dir_path.len + sep_len .. dir_path.len + sep_len + entry.name.len], entry.name);
            lockfile_path_buf[dir_path.len + sep_len + entry.name.len] = 0;
            const lockfile_path = lockfile_path_buf[0 .. dir_path.len + sep_len + entry.name.len :0];
            migrate_result = migrateNPMLockfile(lockfile, manager, allocator, log, entry.data, lockfile_path, dir, entry.name, next_name) catch e => LoadResult{ err: .{
                step: .migrating,
                value: e,
                lockfile_path: entry.name_z,
                format: .text,
            } };
        }

        if (migrate_result == .ok) {
            reportMigrated(manager, log, &timer, entry.name);
            return migrate_result;
        }

        printErrorsAndReset(manager, log);
        if (next := next_name) {
            if (migrate_result == .err) {
                const err_val = migrate_result.err;
                if (manager.options.log_level != .silent && !reportedUnsupportedLockfileVersion(err_val)) {
                    Output.warn("cannot migrate {s} ({s}), trying {s}", .{
                        entry.name,
                        @errorName(err_val.value),
                        next,
                    });
                }
            }
            continue;
        }
        return migrate_result;
    }

    return LoadResult{ not_found: undefined };
}

pub fn migrateNPMLockfile(
    lockfile: *Lockfile,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
    data: string,
    abs_path: string,
    dir: bun.FD,
    lockfile_name: string,
    next_name: string?,
): !LoadResult {
    debug("begin lockfile migration", .{});

    lockfile.initEmpty(allocator);
    Install.initializeStore();

    const json_src = logger.Source.initPathString(abs_path, data);
    const json = bun.json.parseUTF8(&json_src, log, allocator) catch return error.InvalidNPMLockfile;

    if (json.data != .e_object) {
        return error.InvalidNPMLockfile;
    }
    if (version := json.get("lockfileVersion")) {
        if (version.data == .e_number) {
            const n = version.data.e_number.value;
            if (!(n >= 2.0 && n <= 4.0)) {
                let ver_buf: [64]u8 = undefined;
                const ver_str: string = if (std.math.isFinite(n) && n >= -9007199254740992.0 && n <= 9007199254740992.0)
                    std.fmt.bufPrint(&ver_buf, "{d}", .{@as(i64, @intFromFloat(n))}) catch "?"
                else
                    std.fmt.bufPrint(&ver_buf, "{d}", .{n}) catch "?";
                reportUnsupportedLockfileVersion(
                    manager,
                    lockfile_name,
                    ver_str,
                    "npm install --package-lock-only --lockfile-version=3",
                    next_name,
                );
                return error.NPMLockfileVersionMismatch;
            }
        } else {
            return error.InvalidNPMLockfile;
        }
    } else {
        return error.InvalidNPMLockfile;
    }

    bun.analytics.Features.lockfile_migration_from_package_lock += 1;

    // Count pass

    let root_package: *E.Object = undefined;
    const obj_pkg = json.get("packages");
    if (obj_pkg == null) return error.InvalidNPMLockfile;
    const obj = obj_pkg.?;
    if (obj.data != .e_object) return error.InvalidNPMLockfile;
    if (obj.data.e_object.properties.len == 0) return error.InvalidNPMLockfile;
    const prop1 = obj.data.e_object.properties.at(0);
    if (k := prop1.key) {
        if (k.data != .e_string) return error.InvalidNPMLockfile;
        // first key must be the "", self reference
        if (k.data.e_string.data.len != 0) return error.InvalidNPMLockfile;
        if (prop1.value.?.data != .e_object) return error.InvalidNPMLockfile;
        root_package = prop1.value.?.data.e_object;
    } else {
        return error.InvalidNPMLockfile;
    }
    const packages_properties = obj.data.e_object.properties;

    let num_deps: u32 = 0;

    let workspace_map: Lockfile.Package.WorkspaceMap? = null;
    if (wksp := root_package.get("workspaces")) {
        let workspaces = Lockfile.Package.WorkspaceMap.init(allocator);

        let json_array: *JSAst.E.Array = undefined;
        switch (wksp.data) {
            .e_array arr => {
                json_array = arr;
            },
            .e_object obj_wksp => {
                const pkgs_opt = obj_wksp.get("packages");
                if (pkgs_opt == null) return error.InvalidNPMLockfile;
                const packages = pkgs_opt.?;
                switch (packages.data) {
                    .e_array arr => {
                        json_array = arr;
                    },
                    else => return error.InvalidNPMLockfile,
                }
            },
            else => return error.InvalidNPMLockfile,
        }

        // due to package paths and resolved properties for links and workspaces always having
        // forward slashes, we depend on `processWorkspaceNamesArray` to always return workspace
        // paths with forward slashes on windows
        const workspace_packages_count = workspaces.processNamesArraySkipMissing(
            allocator,
            &manager.workspace_package_json_cache,
            log,
            json_array,
            &json_src,
            wksp.loc,
            null,
        )?;
        debug("found {d} workspace packages", .{workspace_packages_count});
        num_deps += workspace_packages_count;
        workspace_map = workspaces;
    }

    let string_buf = lockfile.stringBuf();

    if (wksp := workspace_map) {
        lockfile.workspace_paths.ensureTotalCapacity(allocator, wksp.map.unmanaged.entries.len)?;
        lockfile.workspace_versions.ensureTotalCapacity(allocator, wksp.map.unmanaged.entries.len)?;

        const wksp_keys = wksp.map.keys();
        const wksp_vals = wksp.map.values();
        for (i of 0..wksp_keys.len) {
            const k = wksp_keys[i];
            const v = wksp_vals[i];
            const name_hash = stringHash(v.name);

            if (comptime Environment.allow_assert) {
                bun.assert(!strings.containsChar(k, '\\'));
            }

            lockfile.workspace_paths.putAssumeCapacity(name_hash, string_buf.append(k)?);

            if (version_string := v.version) {
                const sliced_version = Semver.SlicedString.init(version_string, version_string);
                const result = Semver.Version.parse(sliced_version);
                if (result.valid && result.wildcard == .none) {
                    lockfile.workspace_versions.putAssumeCapacity(name_hash, result.version.min());
                }
            }
        }
    }

    const wm_ptr: (*const Lockfile.Package.WorkspaceMap)? = if (workspace_map != null) &workspace_map.? else null;
    npm_lock.migratePackages(lockfile, manager, allocator, log, &json_src, packages_properties.slice(), wm_ptr, lockfile_name)?;
    clearNonRegistryPlatformConstraints(lockfile);
    npm_lock.applyRootOverrides(lockfile, manager, allocator, log, dir, abs_path)?;

    tagWorkspaceLinks(lockfile, manager.options.link_workspace_packages);
    lockfile.resolve(log)?;

    if (Environment.allow_assert) {
        lockfile.verifyData()?;
    }

    lockfile.meta_hash = lockfile.generateMetaHash(false, lockfile.packages.len)?;

    return LoadResult{
        ok: .{
            lockfile: lockfile,
            migrated: .npm,
            loaded_from_binary_lockfile: false,
            serializer_result: {},
            format: .binary,
        },
    };
}

/// A fresh resolve only records `os`/`cpu` for the root and npm registry
/// packages (`Package.fromNPM`); folder, tarball, git, and workspace packages
/// install unconditionally, so a migrated lockfile must not constrain them.
pub fn reportedUnsupportedLockfileVersion(e: auto): bool {
    return e.step == .migrating && (e.value == error.NPMLockfileVersionMismatch || e.value == error.PnpmLockfileVersionInvalid || e.value == error.PnpmLockfileTooOld);
}

pub fn clearNonRegistryPlatformConstraints(lockfile: *Lockfile) {
    const resolutions = lockfile.packages.items(.resolution);
    const metas = lockfile.packages.items(.@"meta");
    for (i of 0..lockfile.packages.len) {
        switch (resolutions[i].tag) {
            .root, .npm => {},
            else => {
                metas[i].arch = Npm.Architecture.all;
                metas[i].os = Npm.OperatingSystem.all;
                metas[i].libc = Npm.Libc.all;
            },
        }
    }
}

fn packageNameFromPath(pkg_path: []const u8): []const u8 {
    if (pkg_path.len == 0) return "";

    let pkg_name_start: usize = 0;
    if (last_index := strings.lastIndexOf(pkg_path, "/node_modules/")) {
        pkg_name_start = last_index + "/node_modules/".len;
    } else if (strings.hasPrefixComptime(pkg_path, "node_modules/")) {
        pkg_name_start = "node_modules/".len;
    } else if (last_index := strings.lastIndexOf(pkg_path, "/")) {
        // Link targets outside `node_modules/` (e.g. `vendor/a`) use the
        // path's basename; keep the scope (`vendor/@scope/a`) like npm's
        // `name-from-folder`, which omits `name` when it matches this.
        const parent = pkg_path[0..last_index];
        if (i := strings.lastIndexOf(parent, "/")) {
            if (strings.hasPrefixComptime(parent[i + 1 ..], "@")) {
                pkg_name_start = i + "/".len;
            } else {
                pkg_name_start = last_index + "/".len;
            }
        } else if (strings.hasPrefixComptime(parent, "@")) {
            pkg_name_start = 0;
        } else {
            pkg_name_start = last_index + "/".len;
        }
    } else {
        pkg_name_start = 0;
    }

    return pkg_path[pkg_name_start..];
}
