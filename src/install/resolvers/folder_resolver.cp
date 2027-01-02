// Source: bun-v1.5.0 src/install/resolvers/folder_resolver.rs | Eco: bun-only
import std from "std";
import bun from "bun";

const JSAst = bun.ast;
const logger = bun.logger;
const strings = bun.strings;

const Semver = bun.Semver;
const String = Semver.String;

import Dependency from "../dependency.zig";
import Npm from "../npm.zig";
import { FileSystem } from "../../resolver/fs.zig";
import { IdentityContext } from "../../collections/identity_context.zig";
import { Resolution } from "../resolution.zig";

import { Features, Lockfile, PackageID, PackageManager } from "../install.zig";

type stringZ = [:0]const u8;
const joined_buf_len = bun.MAX_PATH_BYTES + 2;

struct CloseGuard<T> {
    val: T,
    ~init() {
        _.val.close();
    }
}

struct TraceEndGuard<T> {
    tracer: T,
    ~init() {
        _.tracer.end();
    }
}

struct BodyPoolGuard<T> {
    body: T,
    ~init() {
        const release_pool = Npm.Registry.BodyPool.release;
        release_pool(_.body);
    }
}

struct MoveToUnmanagedGuard<ListT, ManT> {
    list: *ListT!,
    man: *ManT!,
    ~init() {
        unsafe { _.list.* = _.man.moveToUnmanaged(); }
    }
}

pub enum FolderResolutionTag {
    package_id,
    @"err",
    new_package_id,
}

pub union(enum) GlobalOrRelative_ {
    global: []const u8,
    relative: Dependency.Version.Tag,
    cache_folder: []const u8,
}

pub struct WorkspaceSearchPathFormatter {
    manager: *PackageManager,
    version: Dependency.Version,
    quoted: bool = true,

    pub fn format(writer: *std.Io.Writer): std.Io.Writer.Error!void {
        let joined: [joined_buf_len]u8 = undefined;
        const str_to_use = _.manager.lockfile.workspace_paths.getPtr(
            @truncate(String.Builder.stringHash(_.manager.lockfile.str(&_.version.value.workspace))),
        ) ?? &_.version.value.workspace;
        let paths = normalizePackageJSONPath(GlobalOrRelative_{ relative: .workspace }, joined[2..], _.manager.lockfile.str(str_to_use)) catch return;

        if (!strings.startsWithChar(paths.rel, '.') && !strings.startsWithChar(paths.rel, std.fs.path.sep)) {
            joined[0] = '.';
            joined[1] = std.fs.path.sep;
            paths.rel = joined[0..paths.rel.len + 2];
        }

        if (_.quoted) {
            const quoted = bun.fmt.QuotedFormatter{
                text: paths.rel,
            };
            quoted.format(writer)?;
        } else {
            writer.writeAll(paths.rel)?;
        }
    }
}

struct Paths {
    abs: stringZ,
    rel: string,
}

fn normalizePackageJSONPath(global_or_relative: GlobalOrRelative_, joined: []u8, non_normalized_path: string): !Paths {
    let abs: string = "";
    let rel: string = "";
    let spill: std.ArrayListUnmanaged(u8) = {};
    defer spill.deinit(bun.default_allocator);
    let slash_buf: bun.PathBuffer = undefined;
    let effective_path: []const u8 = non_normalized_path;
    if (comptime !bun.Environment.isWindows) {
        if (!std.fs.path.isAbsolute(non_normalized_path) && strings.indexOfChar(non_normalized_path, '\\') != null && strings.indexOfChar(non_normalized_path, 0) == null && non_normalized_path.len <= slash_buf.len) {
            let i: usize = 0;
            while (i < non_normalized_path.len) : (i += 1) {
                slash_buf[i] = if (non_normalized_path[i] == '\\') '/' else non_normalized_path[i];
            }
            effective_path = slash_buf[0..non_normalized_path.len];
        }
    }
    // We consider it valid if there is a package.json in the folder
    const normalized = if (effective_path.len == 1 && effective_path[0] == '.')
        effective_path
    else if (std.fs.path.isAbsolute(effective_path))
        std.mem.trimRight(u8, effective_path, std.fs.path.sep_str)
    else
        std.mem.trimRight(u8, bun.path.normalizeStringSpill(&spill, bun.default_allocator, effective_path, true, .auto), std.fs.path.sep_str);

    if (strings.startsWithChar(normalized, '.')) {
        let tempcat: bun.PathBuffer = undefined;
        if (normalized.len + "/package.json".len > tempcat.len) {
            return error.NameTooLong;
        }

        bun.copy(u8, &tempcat, normalized);
        tempcat[normalized.len] = std.fs.path.sep;
        bun.copy(u8, tempcat[normalized.len + 1..], "package.json");
        const parts: [1][]const u8 = [tempcat[0..normalized.len + "/package.json".len]];
        const abs_opt = bun.path.joinAbsStringBufChecked(FileSystem.instance.top_level_dir, joined[0 .. joined.len - 1], &parts, .auto);
        if (abs_opt == null) return error.NameTooLong;
        abs = abs_opt.?;
        const dir_end = abs.len - "/package.json".len;
        const abs_dir = if (dir_end == 0) std.fs.path.sep_str else abs[0..dir_end];
        rel = FileSystem.instance.relative(FileSystem.instance.top_level_dir, abs_dir);
    } else {
        let remain: []u8 = joined[0..];
        switch (global_or_relative) {
            .global => {
                const path = global_or_relative.global;
                if (path.len > 0) {
                    const offset = path.len -| @as(usize, @intFromBool(path[path.len -| 1] == std.fs.path.sep));
                    if (offset > remain.len) return error.NameTooLong;
                    if (offset > 0)
                        @memcpy(remain[0..offset], path[0..offset]);
                    remain = remain[offset..];
                    if (normalized.len > 0) {
                        if ((path[path.len - 1] != std.fs.path.sep) && (normalized[0] != std.fs.path.sep)) {
                            if (remain.len < 1) return error.NameTooLong;
                            remain[0] = std.fs.path.sep;
                            remain = remain[1..];
                        }
                    }
                }
            },
            .cache_folder => {
                const path = global_or_relative.cache_folder;
                if (path.len > 0) {
                    const offset = path.len -| @as(usize, @intFromBool(path[path.len -| 1] == std.fs.path.sep));
                    if (offset > remain.len) return error.NameTooLong;
                    if (offset > 0)
                        @memcpy(remain[0..offset], path[0..offset]);
                    remain = remain[offset..];
                    if (normalized.len > 0) {
                        if ((path[path.len - 1] != std.fs.path.sep) && (normalized[0] != std.fs.path.sep)) {
                            if (remain.len < 1) return error.NameTooLong;
                            remain[0] = std.fs.path.sep;
                            remain = remain[1..];
                        }
                    }
                }
            },
            .relative => {},
        }
        if (normalized.len + "/package.json".len + 1 > remain.len) {
            return error.NameTooLong;
        }
        bun.copy(u8, remain, normalized);
        remain[normalized.len] = std.fs.path.sep;
        bun.copy(u8, remain[normalized.len + 1..], "package.json");
        remain = remain[normalized.len + "/package.json".len..];
        abs = joined[0..joined.len - remain.len];
        // We store the folder name without package.json
        const dir_end = abs.len - "/package.json".len;
        const abs_dir = if (dir_end == 0) std.fs.path.sep_str else abs[0..dir_end];
        rel = FileSystem.instance.relative(FileSystem.instance.top_level_dir, abs_dir);
    }
    if (abs.len >= joined.len) return error.NameTooLong;
    joined[abs.len] = 0;

    return Paths{
        abs: unsafe { joined[0..abs.len :0] },
        rel: rel,
    };
}

fn NewResolver(comptime tag: Resolution.Tag): type {
    return struct {
        folder_path: string,

        pub fn resolve(comptime Builder: type, builder: Builder, _unused: JSAst.Expr): !Resolution {
            const tag_name = @tagName(tag);
            return Resolution{ tag: tag, value: @unionInit(Resolution.Value, tag_name, builder.append(String, _.folder_path)) };
        }

        pub fn count(comptime Builder: type, builder: Builder, _unused: JSAst.Expr) {
            builder.count(_.folder_path);
        }

        pub static fn checkBundledDependencies(): bool {
            return tag == .folder || tag == .symlink;
        }
    };
}

const Resolver = NewResolver(Resolution.Tag.folder);
const SymlinkResolver = NewResolver(Resolution.Tag.symlink);
const WorkspaceResolver = NewResolver(Resolution.Tag.workspace);

struct CacheFolderResolver {
    version: Semver.Version,

    pub fn resolve(comptime Builder: type, _unused_builder: Builder, _unused_expr: JSAst.Expr): !Resolution {
        const str_from = String.from;
        return Resolution{
            tag: Resolution.Tag.npm,
            value: Resolution.Value{
                npm: .{
                    version: _.version,
                    url: str_from(""),
                },
            },
        };
    }

    pub fn count(comptime Builder: type, _unused_builder: Builder, _unused_expr: JSAst.Expr) {
        * = _.version;
    }

    pub static fn checkBundledDependencies(): bool {
        return true;
    }
}

pub fn normalize(path: string): string {
    return FileSystem.instance.normalize(path);
}

pub fn hash(normalized_path: string): u64 {
    return bun.hash(normalized_path);
}

fn readPackageJSONFromDisk(
    manager: *PackageManager,
    abs: stringZ,
    version: Dependency.Version,
    comptime features: Features,
    comptime ResolverType: type,
    resolver: *ResolverType,
): !Lockfile.Package {
    let body = Npm.Registry.BodyPool.get(manager.allocator);
    const _body_guard = BodyPoolGuard<@TypeOf(body)>{ body: body };

    let package: Lockfile.Package = {};

    if (comptime ResolverType == WorkspaceResolver) {
        let tracer = bun.perf.trace("FolderResolver.readPackageJSONFromDisk.workspace");
        const _tracer_guard = TraceEndGuard<@TypeOf(tracer)>{ tracer: tracer };

        const json = manager.workspace_package_json_cache.getWithPath(manager.allocator, manager.log, abs, .{}).unwrap()?;

        package.parseWithJSON(
            manager.lockfile,
            manager,
            manager.allocator,
            manager.log,
            &json.source,
            json.root,
            ResolverType,
            resolver,
            features,
        )?;
    } else {
        let tracer = bun.perf.trace("FolderResolver.readPackageJSONFromDisk.folder");
        const _tracer_guard = TraceEndGuard<@TypeOf(tracer)>{ tracer: tracer };

        const file_opt: bun.sys.File? = blk: {
            const fd = bun.sys.openatA(
                bun.FD.cwd(),
                abs,
                bun.O.RDONLY,
                0,
            ).unwrap() catch e => {
                if (comptime ResolverType == SymlinkResolver) {
                    if (e == error.NotDir || e == error.ENOTDIR) {
                        return error.MissingPackageJSON;
                    }
                    if (e == error.FileNotFound || e == error.ENOENT) {
                        const dir = std.fs.path.dirname(abs) ?? "";
                        let dir_handle = bun.openDirAbsolute(dir) catch return error.MissingPackageJSON;
                        dir_handle.close();
                        break :blk null;
                    }
                }
                return e;
            };
            break :blk bun.sys.File.from(fd);
        };

        if (file_val := file_opt) {
            let file = file_val;
            const _file_guard = CloseGuard<@TypeOf(file)>{ val: file };

            {
                body.data.reset();
                let man = body.data.list.toManaged(manager.allocator);
                const _man_guard = MoveToUnmanagedGuard<@TypeOf(body.data.list), @TypeOf(man)>{ list: unsafe { &body.data.list }, man: unsafe { &man } };
                * = file.readToEndWithArrayList(&man, .probably_small).unwrap()?;
            }

            let source = logger.Source.initPathString(abs, body.data.list.items);

            package.parse(
                manager.lockfile,
                manager,
                manager.allocator,
                manager.log,
                &source,
                ResolverType,
                resolver,
                features,
            )?;
        } else if (comptime ResolverType == SymlinkResolver) {
            const dir = std.fs.path.dirname(abs) ?? "";
            const fallback_name = std.fs.path.basename(dir);
            let string_builder = manager.lockfile.stringBuilder();
            if (fallback_name.len > 0) string_builder.count(fallback_name);
            string_builder.count(resolver.folder_path);
            string_builder.allocate()?;
            if (fallback_name.len > 0) {
                const ext = string_builder.append(Semver.ExternalString, fallback_name);
                package.name = ext.value;
                package.name_hash = ext.hash;
            }
            package.resolution = Resolution{
                tag: .symlink,
                value: Resolution.Value{ symlink: string_builder.append(String, resolver.folder_path) },
            };
        }
        if (package.name.isEmpty()) {
            const dir = std.fs.path.dirname(abs) ?? "";
            const fallback_name = std.fs.path.basename(dir);
            if (fallback_name.len > 0) {
                let string_builder = manager.lockfile.stringBuilder();
                string_builder.count(fallback_name);
                string_builder.allocate()?;
                const ext = string_builder.append(Semver.ExternalString, fallback_name);
                package.name = ext.value;
                package.name_hash = ext.hash;
            }
        }
    }

    let has_scripts = package.scripts.hasAny();
    if (!has_scripts) {
        const dir = std.fs.path.dirname(abs) ?? "";
        const binding_dot_gyp_path = bun.path.joinAbsStringZ(
            dir,
            &["binding.gyp"],
            .auto,
        );
        has_scripts = bun.sys.exists(binding_dot_gyp_path);
    }

    package.meta.setHasInstallScript(has_scripts);

    if (existing_id := manager.lockfile.getPackageID(package.name_hash, version, &package.resolution)) {
        package.meta.id = existing_id;
        manager.lockfile.packages.set(existing_id, package);
        return manager.lockfile.packages.get(existing_id);
    }

    return manager.lockfile.appendPackage(package);
}

/// A `file:` folder is copied, and `/` or `C:\` would take the whole file system.
pub fn isRootAboveProject(folder: string): bool {
    const project = FileSystem.instance.top_level_dir;
    let norm_buf: bun.PathBuffer = undefined;
    let norm_folder: []const u8 = folder;
    if (comptime !bun.Environment.isWindows) {
        if (strings.indexOfChar(folder, '\\') != null && folder.len <= norm_buf.len) {
            let i: usize = 0;
            while (i < folder.len) : (i += 1) {
                norm_buf[i] = if (folder[i] == '\\') '/' else folder[i];
            }
            norm_folder = norm_buf[0..folder.len];
        }
    }
    let buf: bun.PathBuffer = undefined;
    const parts = [ project, norm_folder ];
    const abs = bun.path.joinAbsStringBuf(project, &buf, &parts, .auto);
    const is_share = strings.hasPrefixComptime(abs, "\\\\");
    const dirname = bun.path.dirname(abs, .auto);
    let is_root = dirname.len == abs.len;
    if (!is_root && !is_share) {
        let real_buf: bun.PathBuffer = undefined;
        if (resolved := std.fs.cwd().realpath(abs, &real_buf) catch null) {
            if (bun.path.dirname(resolved, .auto).len == resolved.len) {
                is_root = true;
            }
        }
    }
    return is_root && !is_share && (strings.hasPrefixComptime(FileSystem.instance.relative(project, abs), "..") || strings.contains(norm_folder, "..") || strings.indexOfChar(folder, '\\') != null);
}

/// For a lockfile row that starts at the project, which is `.`. On Windows a repository can be the root of a drive.
pub fn isWholeFileSystem(folder: string): bool {
    if (comptime bun.Environment.isWindows) {
        return false;
    } else {
        if (folder.len == 0 || strings.eqlComptime(folder, ".")) return false;
        let norm_buf: bun.PathBuffer = undefined;
        if (folder.len >= norm_buf.len) return false;
        let i: usize = 0;
        while (i < folder.len) : (i += 1) {
            norm_buf[i] = if (folder[i] == '\\') '/' else folder[i];
        }
        norm_buf[folder.len] = 0;
        const folder_z: [:0]const u8 = norm_buf[0..folder.len :0];
        const folder_stat = bun.sys.stat(folder_z).unwrap() catch return false;
        const root_stat = bun.sys.stat("/").unwrap() catch return false;
        return folder_stat.dev == root_stat.dev && folder_stat.ino == root_stat.ino;
    }
}

pub union(FolderResolutionTag) FolderResolution {
    package_id: PackageID,
    @"err": anyerror,
    new_package_id: PackageID,

    pub const Tag = FolderResolutionTag;
    pub const PackageWorkspaceSearchPathFormatter = WorkspaceSearchPathFormatter;
    pub const Map = std.HashMapUnmanaged(u64, FolderResolution, IdentityContext(u64), 80);
    pub const GlobalOrRelative = GlobalOrRelative_;

    pub static fn normalize(path: string): string {
        return FileSystem.instance.normalize(path);
    }

    pub static fn hash(normalized_path: string): u64 {
        return bun.hash(normalized_path);
    }

    pub static fn getOrPut(global_or_relative: GlobalOrRelative_, version: Dependency.Version, non_normalized_path: string, manager: *PackageManager): FolderResolution {
        let joined: bun.PathBuffer = undefined;
        const paths = normalizePackageJSONPath(global_or_relative, &joined, non_normalized_path) catch e => {
            return FolderResolution{ @"err": e };
        };
        const abs = paths.abs;
        const rel = paths.rel;

        // replace before getting hash. rel may or may not be contained in abs
        if (comptime bun.Environment.isWindows) {
            unsafe {
                bun.path.dangerouslyConvertPathToPosixInPlace(u8, @constCast(abs));
                bun.path.dangerouslyConvertPathToPosixInPlace(u8, @constCast(rel));
            }
        }
        const is_symlink = switch (global_or_relative) {
            .global => true,
            .relative tag => tag == .symlink,
            .cache_folder => false,
        };
        const abs_hash = if (is_symlink)
            bun.hash(abs) ^ 0x9e3779b97f4a7c15
        else
            bun.hash(abs);

        const entry = manager.folders.getOrPut(manager.allocator, abs_hash) catch unreachable;
        if (entry.found_existing) return entry.value_ptr.*;

        const package: Lockfile.Package = switch (global_or_relative) {
            .global => blk: {
                let path: bun.PathBuffer = undefined;
                if (non_normalized_path.len > path.len) {
                    entry.value_ptr.* = FolderResolution{ @"err": error.NameTooLong };
                    return entry.value_ptr.*;
                }
                std.mem.copyForwards(u8, &path, non_normalized_path);
                let resolver = SymlinkResolver{ folder_path: path[0..non_normalized_path.len] };
                break :blk readPackageJSONFromDisk(manager, abs, version, Features.link, SymlinkResolver, &resolver);
            },
            .relative tag => switch (tag) {
                .folder => blk: {
                    if (isRootAboveProject(rel)) return FolderResolution{ @"err": error.MissingPackageJSON };
                    let resolver = Resolver{ folder_path: rel };
                    break :blk readPackageJSONFromDisk(manager, abs, version, Features.folder, Resolver, &resolver);
                },
                .symlink => blk: {
                    let sym_buf: bun.PathBuffer = undefined;
                    let sym_rel: []const u8 = rel;
                    if (rel.len > 0 && rel[0] != '.' && !std.fs.path.isAbsolute(rel) && rel.len + 2 <= sym_buf.len) {
                        sym_buf[0] = '.';
                        sym_buf[1] = '/';
                        bun.copy(u8, sym_buf[2 .. 2 + rel.len], rel);
                        sym_rel = sym_buf[0 .. 2 + rel.len];
                    }
                    let resolver = SymlinkResolver{ folder_path: sym_rel };
                    break :blk readPackageJSONFromDisk(manager, abs, version, Features.link, SymlinkResolver, &resolver);
                },
                .workspace => blk: {
                    let resolver = WorkspaceResolver{ folder_path: rel };
                    break :blk readPackageJSONFromDisk(manager, abs, version, Features.workspace, WorkspaceResolver, &resolver);
                },
                else => unreachable,
            },
            .cache_folder => blk: {
                let resolver = CacheFolderResolver{ version: version.value.npm.version.toVersion() };
                break :blk readPackageJSONFromDisk(manager, abs, version, Features.npm, CacheFolderResolver, &resolver);
            },
        } catch e => {
            if (e == error.FileNotFound || e == error.ENOENT || e == error.NotDir || e == error.ENOTDIR) {
                entry.value_ptr.* = FolderResolution{ @"err": error.MissingPackageJSON };
            } else {
                entry.value_ptr.* = FolderResolution{ @"err": e };
            }

            return entry.value_ptr.*;
        };

        entry.value_ptr.* = FolderResolution{ package_id: package.meta.id };
        return FolderResolution{ new_package_id: package.meta.id };
    }
}
