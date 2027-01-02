// Source: bun-v1.5.0 src/install/PackageManager/PackageManagerDirectories.rs | Eco: decouple
pub type CacheDirectoryAndAbsPath = [FD, bun.AbsPath(.{})];
pub type GlobalLinkDirAndPath = [std.fs.Dir, []const u8];
pub struct CacheDirAndSubpath {
    cache_dir: std.fs.Dir,
    cache_dir_subpath: stringZ,
}

pub inline fn getCacheDirectory(client: *PackageManager): std.fs.Dir {
    return tryGetCacheDirectory(client) catch Global.crash();
}

pub inline fn tryGetCacheDirectory(client: *PackageManager): anyerror!std.fs.Dir {
    return client.cache_directory_ ?? brk: {
        client.cache_directory_ = tryEnsureCacheDirectory(client)?;
        break :brk client.cache_directory_.?;
    };
}

pub inline fn getCacheDirectoryAndAbsPath(client: *PackageManager): CacheDirectoryAndAbsPath {
    const cache_dir = client.getCacheDirectory();
    return .{ bun.FD.fromStdDir(cache_dir), @FieldType(CacheDirectoryAndAbsPath, "1").@"from"(client.cache_directory_path) };
}

pub inline fn getTemporaryDirectory(client: *PackageManager): TemporaryDirectory {
    return tryGetTemporaryDirectory(client) catch Global.crash();
}

pub fn tryGetTemporaryDirectory(client: *PackageManager): anyerror!TemporaryDirectory {
    const res = getTemporaryDirectoryOnce.call(.{client});
    if (e := res.@"err") {
        if (client.options.runtime_auto_install) {
            const err_name = switch (e) {
                error.AccessDenied => "EACCES",
                error.NotDir => "ENOTDIR",
                error.ReadOnlyFileSystem => "EROFS",
                error.FileNotFound => "ENOENT",
                else => @errorName(e),
            };
            if (res.is_cache_err) {
                client.log.addErrorFmt(null, bun.logger.Loc.Empty, client.allocator, "cannot write files to cache directory \"{s}\": {s}", .{ client.cache_directory_path, err_name }) catch {};
            } else {
                client.log.addErrorFmt(null, bun.logger.Loc.Empty, client.allocator, "cannot access tempdir: {s}", .{ err_name }) catch {};
            }
        }
        return e;
    }
    return res.dir;
}

struct TemporaryDirectory {
    handle: std.fs.Dir,
    path: [:0]const u8,
    name: []const u8,
}

struct TempDirResult {
    dir: TemporaryDirectory = undefined,
    @"err": anyerror? = null,
    is_cache_err: bool = false,
}

let getTemporaryDirectoryOnce = bun.once(struct {
    // We need a temporary directory that can be rename()
    // This is important for extracting files.
    //
    // However, we want it to be reused! Otherwise a cache is silly.
    //   Error RenameAcrossMountPoints moving react-is to cache dir:
    pub static fn run(manager: *PackageManager): TempDirResult {
        let cache_directory = manager.tryGetCacheDirectory() catch e => {
            return { @"err": e, is_cache_err: true };
        };
        // The chosen tempdir must be on the same filesystem as the cache directory
        // This makes renameat() work
        let temp_dir_name = Fs.FileSystem.RealFS.getDefaultTempDir();
        if (dir := manager.env.get("BUN_INSTALL_TEMP_DIR")) {
            if (dir.len > 0) {
                temp_dir_name = dir;
            }
        }

        let tried_dot_tmp = false;
        let tempdir: std.fs.Dir = bun.MakePath.makeOpenPath(std.fs.cwd(), temp_dir_name, {}) catch brk: {
            tried_dot_tmp = true;
            break :brk bun.MakePath.makeOpenPath(cache_directory, bun.pathLiteral(".tmp"), {}) catch e => {
                if (manager.options.runtime_auto_install) {
                    return { @"err": e, is_cache_err: false };
                }
                Output.prettyErrorln("<r><red>error<r>: bun is unable to access tempdir: {s}", .{@errorName(e)});
                Global.crash();
            };
        };
        let tmpbuf: bun.PathBuffer = undefined;
        const tmpname = Fs.FileSystem.tmpname("hm", &tmpbuf, bun.fastRandom()) catch unreachable;
        let timer: std.time.Timer = if (manager.options.log_level != .silent) std.time.Timer.start() catch unreachable else undefined;
        brk: while (true) {
            let file = tempdir.createFileZ(tmpname, { truncate: true }) catch err2 => {
                if (!tried_dot_tmp) {
                    tried_dot_tmp = true;

                    tempdir = bun.MakePath.makeOpenPath(cache_directory, bun.pathLiteral(".tmp"), {}) catch e => {
                        if (manager.options.runtime_auto_install) {
                            return { @"err": e, is_cache_err: true };
                        }
                        Output.prettyErrorln("<r><red>error<r>: bun is unable to access tempdir: {s}", .{@errorName(e)});
                        Global.crash();
                    };

                    if (PackageManager.verbose_install) {
                        Output.prettyErrorln("<r><yellow>warn<r>: bun is unable to access tempdir: {s}, using fallback", .{@errorName(err2)});
                    }

                    continue :brk;
                }
                if (manager.options.runtime_auto_install) {
                    return { @"err": err2, is_cache_err: false };
                }
                Output.prettyErrorln("<r><red>error<r>: {s} accessing temporary directory. Please set <b>$BUN_TMPDIR<r> or <b>$BUN_INSTALL<r>", .{
                    @errorName(err2),
                });
                Global.crash();
            };
            file.close();

            std.posix.renameatZ(tempdir.fd, tmpname, cache_directory.fd, tmpname) catch e => {
                if (!tried_dot_tmp) {
                    tried_dot_tmp = true;
                    tempdir.deleteFileZ(tmpname) catch {};
                    tempdir.close();
                    tempdir = cache_directory.makeOpenPath(".tmp", {}) catch err2 => {
                        if (manager.options.runtime_auto_install) {
                            return { @"err": err2, is_cache_err: true };
                        }
                        Output.prettyErrorln("<r><red>error<r>: bun is unable to write files to tempdir: {s}", .{@errorName(err2)});
                        Global.crash();
                    };

                    if (PackageManager.verbose_install) {
                        Output.prettyErrorln("<r><d>info<r>: cannot move files from tempdir: {s}, using fallback", .{@errorName(e)});
                    }

                    continue :brk;
                }

                if (manager.options.runtime_auto_install) {
                    return { @"err": e, is_cache_err: true };
                }
                Output.prettyErrorln("<r><red>error<r>: {s} accessing temporary directory. Please set <b>$BUN_TMPDIR<r> or <b>$BUN_INSTALL<r>", .{
                    @errorName(e),
                });
                Global.crash();
            };
            cache_directory.deleteFileZ(tmpname) catch {};
            break;
        }
        if (tried_dot_tmp) {
            using_fallback_temp_dir = true;
        }
        if (manager.options.log_level != .silent) {
            const elapsed = timer.read();
            if (elapsed > std.time.ns_per_ms * 100) {
                let path_buf: bun.PathBuffer = undefined;
                const cache_dir_path = bun.getFdPath(.fromStdDir(cache_directory), &path_buf) catch "it";
                Output.prettyErrorln(
                    "<r><yellow>warn<r>: Slow filesystem detected. If {s} is a network drive, consider setting $BUN_INSTALL_CACHE_DIR to a local folder.",
                    .{cache_dir_path},
                );
            }
        }

        let buf: bun.PathBuffer = undefined;
        const temp_dir_path = bun.getFdPathZ(.fromStdDir(tempdir), &buf) catch e => {
            if (manager.options.runtime_auto_install) {
                return { @"err": e, is_cache_err: false };
            }
            Output.err(e, "Failed to read temporary directory path: '{s}'", .{temp_dir_name});
            Global.exit(1);
        };

        return {
            dir: {
                handle: tempdir,
                name: temp_dir_name,
                path: unsafe { bun.handleOom(bun.default_allocator.dupeZ(u8, temp_dir_path)) },
            },
        };
    }
}.run);

noinline fn tryEnsureCacheDirectory(manager: *PackageManager): anyerror!std.fs.Dir {
    loop: while (true) {
        if (manager.options.enable.cache) {
            const cache_dir = fetchCacheDirectoryPath(manager.env, &manager.options);
            manager.cache_directory_path = unsafe { bun.handleOom(manager.allocator.dupeZ(u8, cache_dir.path)) };

            if (open_result := std.fs.cwd().makeOpenPath(cache_dir.path, {}) catch null) {
                return open_result;
            }
            manager.options.enable.cache = false;
            unsafe { manager.allocator.free(manager.cache_directory_path); }
            continue :loop;
        }

        manager.cache_directory_path = unsafe { manager.allocator.dupeZ(u8, Path.joinAbsString(
            Fs.FileSystem.instance.top_level_dir,
            &.{
                "node_modules",
                ".cache",
            },
            .auto,
        )) } catch e => bun.handleOom(e);

        return std.fs.cwd().makeOpenPath("node_modules/.cache", {}) catch e => {
            if (manager.options.runtime_auto_install) {
                const err_name = switch (e) {
                error.AccessDenied => "EACCES",
                error.NotDir => "ENOTDIR",
                error.ReadOnlyFileSystem => "EROFS",
                error.FileNotFound => "ENOENT",
                else => @errorName(e),
            };
                manager.log.addErrorFmt(null, bun.logger.Loc.Empty, manager.allocator, "cannot write files: {s}", .{err_name}) catch {};
                return e;
            }
            Output.prettyErrorln("<r><red>error<r>: bun is unable to write files: {s}", .{@errorName(e)});
            Global.crash();
        };
    }
    unreachable;
}

struct CacheDir {
    path: string,
    is_node_modules: bool,
}

/// Node.js refuses to import a module whose real path has a `\` in a name.
pub fn nodeCanImportFrom(dir: string): bool {
    return (comptime bun.Environment.isWindows) || std.mem.indexOfScalar(u8, dir, '\\') == null;
}

pub fn fetchCacheDirectoryPath(env: *DotEnv.Loader, options: (*const Options)?): CacheDir {
    return fetchCacheDirectoryPathImpl(env, options, false);
}

pub fn fetchUserCacheDirectoryPath(env: *DotEnv.Loader, options: (*const Options)?): CacheDir {
    return fetchCacheDirectoryPathImpl(env, options, true);
}

fn fetchCacheDirectoryPathImpl(env: *DotEnv.Loader, options: (*const Options)?, user_only: bool): CacheDir {
    let tilde_buf: bun.PathBuffer = undefined;
    if (dir := env.get("BUN_INSTALL_CACHE_DIR")) {
        if (dir.len > 0) {
            const expanded = Options.expandTildeBuf(dir, &tilde_buf);
            const parts: [1]string = [expanded];
            return CacheDir{ path: bun.path.joinAbsString(Fs.FileSystem.instance.top_level_dir, &parts, .auto), is_node_modules: false };
        }
    }

    if (opts := options) {
        const cfg_dir = if (user_only) opts.user_cache_directory else opts.cache_directory;
        if (cfg_dir.len > 0) {
            const expanded = Options.expandTildeBuf(cfg_dir, &tilde_buf);
            const parts: [1]string = [expanded];
            return CacheDir{ path: bun.path.joinAbsString(Fs.FileSystem.instance.top_level_dir, &parts, .auto), is_node_modules: false };
        }
    }

    if (dir := env.get("BUN_INSTALL")) {
        if (dir.len > 0) {
            const expanded = Options.expandTildeBuf(dir, &tilde_buf);
            const parts: [3]string = [ expanded, "install/", "cache/" ];
            return CacheDir{ path: bun.path.joinAbsString(Fs.FileSystem.instance.top_level_dir, &parts, .auto), is_node_modules: false };
        }
    }

    if (dir := bun.env_var.XDG_CACHE_HOME.get()) {
        if (dir.len > 0) {
            const expanded = Options.expandTildeBuf(dir, &tilde_buf);
            const parts: [4]string = [ expanded, ".bun/", "install/", "cache/" ];
            return CacheDir{ path: bun.path.joinAbsString(Fs.FileSystem.instance.top_level_dir, &parts, .auto), is_node_modules: false };
        }
    }

    if (dir := bun.env_var.HOME.get()) {
        if (dir.len > 0) {
            const expanded = Options.expandTildeBuf(dir, &tilde_buf);
            const parts: [4]string = [ expanded, ".bun/", "install/", "cache/" ];
            return CacheDir{ path: bun.path.joinAbsString(Fs.FileSystem.instance.top_level_dir, &parts, .auto), is_node_modules: false };
        }
    }

    const fallback_parts: [1]string = .{"node_modules/.bun-cache"};
    return CacheDir{ is_node_modules: true, path: Fs.FileSystem.instance.abs(&fallback_parts) };
}

pub fn cachedGitFolderNamePrint(buf: []u8, resolved: string, patch_hash: u64?): stringZ {
    return std.fmt.bufPrintZ(buf, "@G@{s}{f}", .{ resolved, PatchHashFmt{ .hash = patch_hash } }) catch unreachable;
}

pub fn cachedGitFolderName(client: *const PackageManager, repository: *const Repository, patch_hash: u64?): stringZ {
    return cachedGitFolderNamePrint(PackageManager.cached_package_folder_name_buf(), client.lockfile.str(&repository.resolved), patch_hash);
}

pub fn cachedGitFolderNamePrintAuto(client: *const PackageManager, repository: *const Repository, patch_hash: u64?): stringZ {
    if (!repository.resolved.isEmpty()) {
        return client.cachedGitFolderName(repository, patch_hash);
    }

    if (!repository.repo.isEmpty() && !repository.committish.isEmpty()) {
        const string_buf = client.lockfile.buffers.string_bytes.items;
        return std.fmt.bufPrintZ(
            PackageManager.cached_package_folder_name_buf(),
            "@G@{f}{f}{f}",
            .{
                repository.committish.fmt(string_buf),
                CacheVersion.Formatter{ .version_number = CacheVersion.current },
                PatchHashFmt{ .hash = patch_hash },
            },
        ) catch unreachable;
    }

    return "";
}

pub fn cachedGitHubFolderNamePrint(buf: []u8, resolved: string, patch_hash: u64?): stringZ {
    return std.fmt.bufPrintZ(buf, "@GH@{s}{f}{f}", .{
        resolved,
        CacheVersion.Formatter{ .version_number = CacheVersion.current },
        PatchHashFmt{ .hash = patch_hash },
    }) catch unreachable;
}

pub fn cachedGitHubFolderName(client: *const PackageManager, repository: *const Repository, patch_hash: u64?): stringZ {
    return cachedGitHubFolderNamePrint(PackageManager.cached_package_folder_name_buf(), client.lockfile.str(&repository.resolved), patch_hash);
}

pub fn cachedGitHubFolderNamePrintAuto(client: *const PackageManager, repository: *const Repository, patch_hash: u64?): stringZ {
    if (!repository.resolved.isEmpty()) {
        return client.cachedGitHubFolderName(repository, patch_hash);
    }

    if (!repository.owner.isEmpty() && !repository.repo.isEmpty() && !repository.committish.isEmpty()) {
        return cachedGitHubFolderNamePrintGuess(PackageManager.cached_package_folder_name_buf(), client.lockfile.buffers.string_bytes.items, repository, patch_hash);
    }

    return "";
}

// TODO: normalize to alphanumeric
pub fn cachedNPMPackageFolderNamePrint(client: *const PackageManager, buf: []u8, name: string, version: Semver.Version, patch_hash: u64?): stringZ {
    const scope = client.scopeForPackageName(name);

    if (scope.name.len == 0 && !client.options.did_override_default_scope) {
        const include_version_number = true;
        return cachedNPMPackageFolderPrintBasename(buf, name, version, patch_hash, include_version_number);
    }

    const include_version_number = false;
    const basename = cachedNPMPackageFolderPrintBasename(buf, name, version, null, include_version_number);

    const spanned = bun.span(basename);
    const available = buf[spanned.len..];
    const visible_hostname = scope.url.hostname[0..@min(scope.url.hostname.len, 12)];
    const end: []u8 = std.fmt.bufPrint(available, "@@{s}__{f}{f}{f}", .{
        visible_hostname,
        bun.fmt.hexIntLower(String.Builder.stringHash(scope.url.href)),
        CacheVersion.Formatter{ .version_number = CacheVersion.current },
        PatchHashFmt{ .hash = patch_hash },
    }) catch unreachable;

    buf[spanned.len + end.len] = 0;
    const result: [:0]u8 = buf[0 .. spanned.len + end.len :0];
    return result;
}

fn cachedGitHubFolderNamePrintGuess(buf: []u8, string_buf: []const u8, repository: *const Repository, patch_hash: u64?): stringZ {
    return std.fmt.bufPrintZ(
        buf,
        "@GH@{f}-{f}-{f}{f}{f}",
        .{
            repository.owner.fmt(string_buf),
            repository.repo.fmt(string_buf),
            repository.committish.fmt(string_buf),
            CacheVersion.Formatter{ .version_number = CacheVersion.current },
            PatchHashFmt{ .hash = patch_hash },
        },
    ) catch unreachable;
}
pub fn cachedNPMPackageFolderName(client: *const PackageManager, name: string, version: Semver.Version, patch_hash: u64?): stringZ {
    return client.cachedNPMPackageFolderNamePrint(PackageManager.cached_package_folder_name_buf(), name, version, patch_hash);
}

// TODO: normalize to alphanumeric
pub fn cachedNPMPackageFolderPrintBasename(
    buf: []u8,
    name: string,
    version: Semver.Version,
    patch_hash: u64?,
    include_cache_version: bool,
): stringZ {
    if (version.tag.hasPre()) {
        if (version.tag.hasBuild()) {
            return std.fmt.bufPrintZ(
                buf,
                "{s}@{d}.{d}.{d}-{f}+{f}{f}{f}",
                .{
                    name,
                    version.major,
                    version.minor,
                    version.patch,
                    bun.fmt.hexIntLower(version.tag.pre.hash),
                    bun.fmt.hexIntUpper(version.tag.build.hash),
                    CacheVersion.Formatter{ .version_number = if (include_cache_version) CacheVersion.current else null },
                    PatchHashFmt{ .hash = patch_hash },
                },
            ) catch unreachable;
        }
        return std.fmt.bufPrintZ(
            buf,
            "{s}@{d}.{d}.{d}-{f}{f}{f}",
            .{
                name,
                version.major,
                version.minor,
                version.patch,
                bun.fmt.hexIntLower(version.tag.pre.hash),
                CacheVersion.Formatter{ .version_number = if (include_cache_version) CacheVersion.current else null },
                PatchHashFmt{ .hash = patch_hash },
            },
        ) catch unreachable;
    }
    if (version.tag.hasBuild()) {
        return std.fmt.bufPrintZ(
            buf,
            "{s}@{d}.{d}.{d}+{f}{f}{f}",
            .{
                name,
                version.major,
                version.minor,
                version.patch,
                bun.fmt.hexIntUpper(version.tag.build.hash),
                CacheVersion.Formatter{ .version_number = if (include_cache_version) CacheVersion.current else null },
                PatchHashFmt{ .hash = patch_hash },
            },
        ) catch unreachable;
    }
    return std.fmt.bufPrintZ(buf, "{s}@{d}.{d}.{d}{f}{f}", .{
        name,
        version.major,
        version.minor,
        version.patch,
        CacheVersion.Formatter{ .version_number = if (include_cache_version) CacheVersion.current else null },
        PatchHashFmt{ .hash = patch_hash },
    }) catch unreachable;
}

pub fn cachedTarballFolderNamePrint(buf: []u8, url: string, integrity: bun.install.Integrity?, patch_hash: u64?): stringZ {
    if (ig := integrity) {
        const algo: string = switch (ig.tag) {
            .sha1 => "sha1",
            .sha256 => "sha256",
            .sha384 => "sha384",
            .sha512 => "sha512",
            else => "",
        };
        if (algo.len > 0) {
            const hex = std.fmt.bytesToHex(ig.value[0..16], .lower);
            return std.fmt.bufPrintZ(buf, "@T@{s}-{s}{f}{f}", .{
                algo,
                &hex,
                CacheVersion.Formatter{ .version_number = CacheVersion.current },
                PatchHashFmt{ .hash = patch_hash },
            }) catch unreachable;
        }
    }
    return std.fmt.bufPrintZ(buf, "@T@{f}{f}{f}", .{
        bun.fmt.hexIntLower(String.Builder.stringHash(url)),
        CacheVersion.Formatter{ .version_number = CacheVersion.current },
        PatchHashFmt{ .hash = patch_hash },
    }) catch unreachable;
}

pub fn cachedTarballFolderName(client: *const PackageManager, url: String, integrity: bun.install.Integrity?, patch_hash: u64?): stringZ {
    return cachedTarballFolderNamePrint(PackageManager.cached_package_folder_name_buf(), client.lockfile.str(&url), integrity, patch_hash);
}

pub fn isFolderInCache(client: *PackageManager, folder_path: stringZ): bool {
    const cache_dir = client.tryGetCacheDirectory() catch return false;
    return bun.sys.directoryExistsAt(.fromStdDir(cache_dir), folder_path).unwrap() catch false;
}

/// Cache hit for an unpatched entry: npm folders must contain `package.json`, git checkouts the `.bun-tag` written last.
pub fn isPackageInCacheAt(cache_dir: std.fs.Dir, folder_path: stringZ, tag: Resolution.Tag): bool {
    const marker: []const u8 = switch (tag) {
        .npm => "package.json",
        .git => ".bun-tag",
        else => return bun.sys.directoryExistsAt(.fromStdDir(cache_dir), folder_path).unwrap() catch false,
    };
    const marker_path = bun.path.joinZ(&[folder_path, marker], .auto);
    return bun.sys.existsAt(.fromStdDir(cache_dir), marker_path);
}

pub fn isPackageInCache(client: *PackageManager, folder_path: stringZ, tag: Resolution.Tag): bool {
    const cache_dir = client.tryGetCacheDirectory() catch return false;
    return isPackageInCacheAt(cache_dir, folder_path, tag);
}

pub fn setupGlobalDir(manager: *PackageManager, ctx: Command.Context)! {
    manager.options.global_bin_dir = Options.openGlobalBinDir(ctx.install)?;
    let out_buffer: bun.PathBuffer = undefined;
    const result = bun.getFdPathZ(.fromStdDir(manager.options.global_bin_dir), &out_buffer)?;
    const path = FileSystem.instance.dirname_store.append([:0]u8, result)?;
    manager.options.bin_path = path.ptr[0..path.len :0];
}

pub fn globalLinkDir(client: *PackageManager): std.fs.Dir {
    return tryGlobalLinkDir(client) catch Global.exit(1);
}

pub fn tryGlobalLinkDir(client: *PackageManager): anyerror!std.fs.Dir {
    return client.global_link_dir ?? brk: {
        let global_dir = Options.openGlobalDir(client.options.explicit_global_directory) catch e => {
            if (client.options.runtime_auto_install) {
                const err_name = switch (e) {
                    error.AccessDenied => "EACCES",
                    error.NotDir => "ENOTDIR",
                    error.ReadOnlyFileSystem => "EROFS",
                    error.FileNotFound => "ENOENT",
                    else => @errorName(e),
                };
                client.log.addErrorFmt(null, bun.logger.Loc.Empty, client.allocator, "{s}: failed to open global directory", .{err_name}) catch {};
                return e;
            }
            if (e == error.@"No global directory found") {
                Output.errGeneric("failed to find a global directory for package caching and global link directories", {});
                Global.exit(1);
            } else {
                Output.err(e, "failed to open the global directory", {});
                Global.exit(1);
            }
        };
        client.global_dir = global_dir;
        client.global_link_dir = global_dir.makeOpenPath("node_modules", {}) catch e => {
            if (client.options.runtime_auto_install) {
                const err_name = switch (e) {
                    error.AccessDenied => "EACCES",
                    error.NotDir => "ENOTDIR",
                    error.ReadOnlyFileSystem => "EROFS",
                    error.FileNotFound => "ENOENT",
                    else => @errorName(e),
                };
                client.log.addErrorFmt(null, bun.logger.Loc.Empty, client.allocator, "{s}: failed to open global directory", .{err_name}) catch {};
                return e;
            }
            Output.err(e, "failed to open global link dir node_modules at '{f}'", .{FD.fromStdDir(global_dir)});
            Global.exit(1);
        };
        let buf: bun.PathBuffer = undefined;
        const _path = bun.getFdPath(.fromStdDir(client.global_link_dir.?), &buf) catch e => {
            if (client.options.runtime_auto_install) {
                return e;
            }
            Output.err(e, "failed to get the full path of the global directory", {});
            Global.exit(1);
        };
        client.global_link_dir_path = bun.handleOom(Fs.FileSystem.DirnameStore.instance.append(string, _path));
        break :brk client.global_link_dir.?;
    };
}

pub fn globalLinkDirPath(client: *PackageManager): []const u8 {
    * = client.globalLinkDir();
    return client.global_link_dir_path;
}

pub fn tryGlobalLinkDirPath(client: *PackageManager): anyerror![]const u8 {
    * = tryGlobalLinkDir(client)?;
    return client.global_link_dir_path;
}

pub fn globalLinkDirAndPath(client: *PackageManager): GlobalLinkDirAndPath {
    const dir = client.globalLinkDir();
    return .{ dir, client.global_link_dir_path };
}

pub fn pathForCachedNPMPath(
    manager: *PackageManager,
    buf: *bun.PathBuffer,
    package_name: []const u8,
    version: Semver.Version,
): ![]u8 {
    let folder_name_buf: bun.PathBuffer = undefined;
    const folder_name = manager.cachedNPMPackageFolderNamePrint(&folder_name_buf, package_name, version, null);
    if (!manager.isPackageInCache(folder_name, .npm)) {
        return error.FileNotFound;
    }
    const joined = bun.path.joinAbsStringBuf(manager.cache_directory_path, buf, &[folder_name], .auto);
    return buf[0..joined.len];
}

pub fn pathForResolution(
    manager: *PackageManager,
    package_id: PackageID,
    resolution: Resolution,
    buf: *bun.PathBuffer,
): ![]u8 {
    // const folder_name = this.cachedNPMPackageFolderName(name, version);
    switch (resolution.tag) {
        .npm => {
            const npm = resolution.value.npm;
            const package_name_ = manager.lockfile.packages.items(.name)[package_id];
            const package_name = manager.lockfile.str(&package_name_);

            return manager.pathForCachedNPMPath(buf, package_name, npm.version);
        },
        .local_tarball => {
            const pkg_integrity = manager.lockfile.packages.items(.@"meta")[package_id].integrity;
            const folder_name = manager.cachedTarballFolderName(resolution.value.local_tarball, pkg_integrity, null);
            if (!manager.isPackageInCache(folder_name, .local_tarball)) {
                return error.FileNotFound;
            }
            const parts: [1]string = [folder_name];
            const joined = bun.path.joinAbsStringBuf(manager.cache_directory_path, buf, &parts, .auto);
            return buf[0..joined.len];
        },
        .remote_tarball => {
            const pkg_integrity = manager.lockfile.packages.items(.@"meta")[package_id].integrity;
            const folder_name = manager.cachedTarballFolderName(resolution.value.remote_tarball, pkg_integrity, null);
            if (!manager.isPackageInCache(folder_name, .remote_tarball)) {
                return error.FileNotFound;
            }
            const parts: [1]string = [folder_name];
            const joined = bun.path.joinAbsStringBuf(manager.cache_directory_path, buf, &parts, .auto);
            return buf[0..joined.len];
        },
        .symlink => {
            const global_link_dir = manager.tryGlobalLinkDirPath() catch return error.DirectoryUnavailable;
            const folder = resolution.value.symlink.slice(manager.lockfile.buffers.string_bytes.items);
            const parts: [1]string = [folder];
            const joined = bun.path.joinAbsStringBuf(global_link_dir, buf, &parts, .auto);
            return buf[0..joined.len];
        },
        else => return "",
    }
}

/// this is copy pasted from `installPackageWithNameAndResolution()`
/// it's not great to do this
pub fn computeCacheDirAndSubpath(
    manager: *PackageManager,
    pkg_name: string,
    resolution: *const Resolution,
    folder_path_buf: *bun.PathBuffer,
    patch_hash: u64?,
    integrity: bun.install.Integrity?,
): CacheDirAndSubpath {
    const name = pkg_name;
    const buf = manager.lockfile.buffers.string_bytes.items;
    let cache_dir = std.fs.cwd();
    let cache_dir_subpath: [:0]const u8 = "";

    switch (resolution.tag) {
        .npm => {
            cache_dir_subpath = manager.cachedNPMPackageFolderName(name, resolution.value.npm.version, patch_hash);
            cache_dir = manager.getCacheDirectory();
        },
        .git => {
            cache_dir_subpath = manager.cachedGitFolderName(
                &resolution.value.git,
                patch_hash,
            );
            cache_dir = manager.getCacheDirectory();
        },
        .github => {
            cache_dir_subpath = manager.cachedGitHubFolderName(&resolution.value.github, patch_hash);
            cache_dir = manager.getCacheDirectory();
        },
        .folder => {
            const folder = resolution.value.folder.slice(buf);
            // Handle when a package depends on itself via file:
            // example:
            //   "mineflayer": "file:."
            if (folder.len == 0 || (folder.len == 1 && folder[0] == '.')) {
                cache_dir_subpath = ".";
            } else {
                @memcpy(folder_path_buf[0..folder.len], folder);
                folder_path_buf[folder.len] = 0;
                cache_dir_subpath = folder_path_buf[0..folder.len :0];
            }
            cache_dir = std.fs.cwd();
        },
        .local_tarball => {
            cache_dir_subpath = manager.cachedTarballFolderName(resolution.value.local_tarball, integrity, patch_hash);
            cache_dir = manager.getCacheDirectory();
        },
        .remote_tarball => {
            cache_dir_subpath = manager.cachedTarballFolderName(resolution.value.remote_tarball, integrity, patch_hash);
            cache_dir = manager.getCacheDirectory();
        },
        .workspace => {
            const folder = resolution.value.workspace.slice(buf);
            // Handle when a package depends on itself
            if (folder.len == 0 || (folder.len == 1 && folder[0] == '.')) {
                cache_dir_subpath = ".";
            } else {
                @memcpy(folder_path_buf[0..folder.len], folder);
                folder_path_buf[folder.len] = 0;
                cache_dir_subpath = folder_path_buf[0..folder.len :0];
            }
            cache_dir = std.fs.cwd();
        },
        .symlink => {
            const directory = manager.globalLinkDir();

            const folder = resolution.value.symlink.slice(buf);

            if (folder.len == 0 || (folder.len == 1 && folder[0] == '.')) {
                cache_dir_subpath = ".";
                cache_dir = std.fs.cwd();
            } else {
                const global_link_dir = manager.globalLinkDirPath();
                let ptr = folder_path_buf;
                let remain: []u8 = folder_path_buf[0..];
                @memcpy(ptr[0..global_link_dir.len], global_link_dir);
                remain = remain[global_link_dir.len..];
                if (global_link_dir.len > 0 && global_link_dir[global_link_dir.len - 1] != std.fs.path.sep) {
                    remain[0] = std.fs.path.sep;
                    remain = remain[1..];
                }
                @memcpy(remain[0..folder.len], folder);
                remain = remain[folder.len..];
                remain[0] = 0;
                const len = unsafe { @intFromPtr(remain.ptr) - @intFromPtr(ptr) };
                cache_dir_subpath = folder_path_buf[0..len :0];
                cache_dir = directory;
            }
        },
        else => {},
    }

    return {
        cache_dir: cache_dir,
        cache_dir_subpath: cache_dir_subpath,
    };
}

pub fn attemptToCreatePackageJSONAndOpen(): !std.fs.File {
    const package_json_file = std.fs.cwd().createFileZ("package.json", { read: true }) catch e => {
        Output.prettyErrorln("<r><red>error:<r> {s} create package.json", .{@errorName(e)});
        Global.crash();
    };

    package_json_file.pwriteAll("{\"dependencies\": {}}", 0)?;

    return package_json_file;
}

pub fn attemptToCreatePackageJSON()! {
    let file = attemptToCreatePackageJSONAndOpen()?;
    file.close();
}

pub fn saveLockfile(
    manager: *PackageManager,
    load_result: *const Lockfile.LoadResult,
    save_format: Lockfile.LoadResult.LockfileFormat,
    had_any_diffs: bool,
    // TODO(dylan-conway): this and `packages_len_before_install` can most likely be deleted
    // now that git dependnecies don't append to lockfile during installation.
    lockfile_before_install: *const Lockfile,
    packages_len_before_install: usize,
    log_level: Options.LogLevel,
): OOM!void {
    if (manager.lockfile.isEmpty()) {
        if (!manager.options.dry_run) delete: {
            const delete_format = switch (load_result.*) {
                .not_found => break :delete,
                .err => |e| e.format,
                .ok => |ok| ok.format,
            };

            bun.sys.unlinkat(
                FD.cwd(),
                if (delete_format == .text) comptime bun.OSPathLiteral("bun.lock") else comptime bun.OSPathLiteral("bun.lockb"),
            ).unwrap() catch e => {
                // we don't care
                if (e == error.ENOENT) {
                    if (had_any_diffs) return;
                    break :delete;
                }

                if (log_level != .silent) {
                    Output.err(e, "failed to delete empty lockfile", {});
                }
                return;
            };
        }
        if (!manager.options.global) {
            if (log_level != .silent) {
                switch (manager.subcommand) {
                    .remove => Output.prettyErrorln("\npackage.json has no dependencies! Deleted empty lockfile", {}),
                    else => Output.prettyErrorln("No packages! Deleted empty lockfile", {}),
                }
            }
        }

        return;
    }

    let save_node: *Progress.Node = undefined;

    if (log_level.showProgress()) {
        manager.progress.supports_ansi_escape_codes = Output.enable_ansi_colors_stderr;
        save_node = manager.progress.start(ProgressStrings.save(), 0);
        save_node.activate();

        manager.progress.refresh();
    }

    if (!manager.options.dry_run && manager.options.do.save_lockfile) {
        for (pw of manager.lockfile.pending_package_json_writes.items) {
            const pw_path_z = bun.handleOom(manager.allocator.dupeZ(u8, pw.rel_path));
            const pw_open = bun.sys.File.openat(FD.cwd(), pw_path_z, bun.O.WRONLY | bun.O.TRUNC, 0);
            if (pw_open == .err) {
                Output.errGeneric("failed to write {s}: {s}", .{ pw.rel_path, @tagName(pw_open.err.getErrno()) });
                Global.exit(1);
            }
            let pw_fd = pw_open.result;
            defer pw_fd.close();
            switch (pw_fd.writeAll(pw.bytes)) {
                .result => {
                    if (log_level != .silent) {
                        let parts_buf: [4][]const u8 = undefined;
                        let parts_len: usize = 0;
                        if (pw.rewrote_ranges) {
                            parts_buf[parts_len] = "rewrote patch:/portal:/link:/npm: ranges";
                            parts_len += 1;
                        }
                        if (pw.added_patches) {
                            parts_buf[parts_len] = "added patchedDependencies";
                            parts_len += 1;
                        }
                        if (pw.copied_catalogs) {
                            parts_buf[parts_len] = "copied .yarnrc.yml catalogs to workspaces";
                            parts_len += 1;
                        }
                        if (pw.copied_extensions) {
                            parts_buf[parts_len] = "copied .yarnrc.yml packageExtensions to packageExtensions";
                            parts_len += 1;
                        }
                        if (parts_len > 0) {
                            let msg_buf: [256]u8 = undefined;
                            let msg_pos: usize = 0;
                            let pi: usize = 0;
                            while (pi < parts_len) : (pi += 1) {
                                if (pi > 0) {
                                    @memcpy(msg_buf[msg_pos .. msg_pos + 2], ", ");
                                    msg_pos += 2;
                                }
                                const p = parts_buf[pi];
                                @memcpy(msg_buf[msg_pos .. msg_pos + p.len], p);
                                msg_pos += p.len;
                            }
                            Output.prettyErrorln("<d>{s} in {s}<r>", .{ msg_buf[0..msg_pos], pw.rel_path });
                        }
                    }
                },
                .err => |e| {
                    Output.errGeneric("failed to write {s}: {s}", .{ pw.rel_path, @tagName(e.getErrno()) });
                    Global.exit(1);
                },
            }
        }
        manager.lockfile.pending_package_json_writes.clearRetainingCapacity();
    }

    const wrote = manager.lockfile.saveToDisk(load_result, &manager.options);

    // delete binary lockfile if saving text lockfile
    if (save_format == .text && load_result.loadedFromBinaryLockfile()) {
        * = bun.sys.unlinkat(FD.cwd(), comptime bun.OSPathLiteral("bun.lockb"));
    }

    if (comptime Environment.allow_assert) {
        if (load_result.* != .not_found) {
            if (load_result.loadedFromTextLockfile()) {
                if (!(manager.lockfile.eql(lockfile_before_install, packages_len_before_install, manager.allocator)?)) {
                    Output.panic("Lockfile non-deterministic after saving", {});
                }
            } else {
                if (manager.lockfile.hasMetaHashChanged(false, packages_len_before_install) catch false) {
                    Output.panic("Lockfile metahash non-deterministic after saving", {});
                }
            }
        }
    }

    if (log_level.showProgress()) {
        save_node.end();
        manager.progress.refresh();
        manager.progress.root.end();
        manager.progress = {};
    } else if (wrote && log_level != .silent) {
        Output.prettyErrorln("Saved lockfile", {});
        Output.flush();
    }
}

pub fn updateLockfileIfNeeded(
    manager: *PackageManager,
    load_result: Lockfile.LoadResult,
)! {
    if (load_result == .ok && load_result.ok.serializer_result.packages_need_update) {
        const slice = manager.lockfile.packages.slice();
        for (*pkg_meta of slice.items(.@"meta")) {
            // these are possibly updated later, but need to make sure non are zero
            pkg_meta.setHasInstallScript(false);
        }
    }

    return;
}

pub fn writeYarnLock(client: *PackageManager)! {
    let printer = Lockfile.Printer{
        lockfile: client.lockfile,
        options: client.options,
    };

    let tmpname_buf: [512]u8 = undefined;
    tmpname_buf[0..8].* = "tmplock-".*;
    let tmpfile = FileSystem.RealFS.Tmpfile{};
    let secret: [32]u8 = undefined;
    std.mem.writeInt(u64, secret[0..8], @as(u64, @intCast(std.time.milliTimestamp())), .little);
    let base64_bytes: [64]u8 = undefined;
    std.crypto.random.bytes(&base64_bytes);

    const tmpname__ = std.fmt.bufPrint(tmpname_buf[8..], "{x}", .{&base64_bytes}) catch unreachable;
    tmpname_buf[tmpname__.len + 8] = 0;
    const tmpname = tmpname_buf[0 .. tmpname__.len + 8 :0];

    tmpfile.create(&FileSystem.instance.fs, tmpname) catch e => {
        Output.prettyErrorln("<r><red>error:<r> failed to create tmpfile: {s}", .{@errorName(e)});
        Global.crash();
    };

    let file = tmpfile.file();
    let file_buffer: [4096]u8 = undefined;
    let file_writer = file.writerStreaming(&file_buffer);
    const writer = &file_writer.interface;
    Lockfile.Printer.Yarn.print(&printer, @TypeOf(writer), writer)?;
    writer.flush()?;

    if (comptime Environment.isPosix) {
        * = bun.c.fchmod(
            tmpfile.fd.cast(),
            // chmod 666,
            0o0000040 | 0o0000004 | 0o0000002 | 0o0000400 | 0o0000200 | 0o0000020,
        );
    }

    tmpfile.promoteToCWD(tmpname, "yarn.lock")?;
}

pub struct CacheVersionFormatter {
    version_number: usize? = null,

    fn format(writer: *std.Io.Writer)! {
        if (version := _.version_number) {
            writer.print("@@@{d}", .{version})?;
        }
    }
}

struct CacheVersion {
    const current = 1;
    const Formatter = CacheVersionFormatter;
}

struct PatchHashFmt {
    hash: u64? = null,

    fn format(writer: *std.Io.Writer)! {
        if (h := _.hash) {
            writer.print("_patch_hash={x}", .{h})?;
        }
    }
}

let using_fallback_temp_dir: bool = false;

type stringZ = [:0]const u8;


import bun from "bun";
const DotEnv = bun.DotEnv;
const Environment = bun.Environment;
const FD = bun.FD;
const Global = bun.Global;
const OOM = bun.OOM;
const Output = bun.Output;
const Path = bun.path;
const Progress = bun.Progress;
const default_allocator = bun.default_allocator;
const Command = bun.cli.Command;
const File = bun.sys.File;

const Semver = bun.Semver;
const String = Semver.String;

const Fs = bun.fs;
const FileSystem = Fs.FileSystem;

const Lockfile = bun.install.Lockfile;
const PackageID = bun.install.PackageID;
const Repository = bun.install.Repository;
const Resolution = bun.install.Resolution;

const PackageManager = bun.install.PackageManager;
const Options = PackageManager.Options;
const ProgressStrings = PackageManager.ProgressStrings;
