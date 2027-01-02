// Source: bun-v1.5.0 src/install/extract_tarball.rs | Eco: bun-only
import bun from "bun";
const Environment = bun.Environment;
const OOM = bun.OOM;
const Output = bun.Output;
const Semver = bun.Semver;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const strings = bun.strings;

import fs from "../resolver/fs.zig";
const FileSystem = fs.FileSystem;
import { Integrity } from "./integrity.zig";
import { Resolution } from "./resolution.zig";
import Repository from "./repository.zig";
import Install from "./install.zig";
const DependencyID = Install.DependencyID;
const PackageManager = Install.PackageManager;
import Npm from "./npm.zig";
import Zlib from "../zlib/zlib.zig";

type string = []const u8;

pub struct CloseGuard<T> {
    ptr: (*T!)?,
    ~init() {
        if (p := _.ptr) {
            unsafe { p.close(); }
        }
    }
}

pub struct EndGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.end(); }
    }
}

pub struct DeinitPtrGuard<T> {
    ptr: T?,
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

pub struct BodyPoolReleaseGuard<T> {
    ptr: T?,
    ~init() {
        if (p := _.ptr) {
            Npm.Registry.BodyPool.release(p);
        }
    }
}

const tl_bufs = bun.ThreadlocalBuffers(struct {
    final_path_buf: bun.PathBuffer = undefined,
    folder_name_buf: bun.PathBuffer = undefined,
    json_path_buf: bun.PathBuffer = undefined,
});

struct DirnameReader {
    needs_first_dirname: bool = true,
    outdirname: *[]const u8,
    fn onFirstDirectoryName(*_, first_dirname: []const u8) {
        bun.assert(_.needs_first_dirname);
        _.needs_first_dirname = false;
        _.outdirname.* = FileSystem.DirnameStore.instance.append(@TypeOf(first_dirname), first_dirname) catch unreachable;
    }
}

@root struct ExtractTarball {
    name: strings.StringOrTinyString,
    resolution: Resolution,
    cache_dir: std.fs.Dir,
    temp_dir: std.fs.Dir,
    dependency_id: DependencyID,
    skip_verify: bool = false,
    integrity: Integrity = .{},
    url: strings.StringOrTinyString,
    package_manager: *PackageManager,

    pub static fn run(this_ptr: *const ExtractTarball, log: *logger.Log, bytes: []const u8): !Install.ExtractData {
        if (!this_ptr.skip_verify && this_ptr.integrity.tag.isSupported()) {
            if (!this_ptr.integrity.verify(bytes)) {
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "Integrity check failed<r> for tarball: {s}",
                    .{this_ptr.name.slice()},
                ) catch unreachable;
                return error.IntegrityCheckFailed;
            }
        }
        let result = extract(this_ptr, log, bytes)?;

        // Compute and store SHA-512 integrity hash for GitHub / URL / local tarballs
        // so the lockfile can pin the exact tarball content. On subsequent installs
        // the hash stored in the lockfile is forwarded via this.integrity and verified
        // above, preventing a compromised server from silently swapping the tarball.
        switch (this_ptr.resolution.tag) {
            .github, .remote_tarball, .local_tarball => {
                if (this_ptr.integrity.tag.isSupported()) {
                    // Re-installing with an existing lockfile: integrity was already
                    // verified above, propagate the known value to ExtractData so that
                    // the lockfile keeps it on re-serialisation.
                    result.integrity = this_ptr.integrity;
                } else {
                    // First install (no integrity in the lockfile yet): compute it.
                    result.integrity = Integrity.forBytes(bytes);
                }
            },
            else => {},
        }

        return result;
    }

    static fn buildURL(
        registry_: string,
        full_name_: strings.StringOrTinyString,
        version: Semver.Version,
        string_buf: []const u8,
    ): !string {
        return buildURLWithPrinter(
            registry_,
            full_name_,
            version,
            string_buf,
            @TypeOf(FileSystem.instance.dirname_store),
            string,
            OOM,
            FileSystem.instance.dirname_store,
            FileSystem.DirnameStore.print,
        );
    }

    pub static fn buildURLWithPrinter(
        registry_: string,
        full_name_: strings.StringOrTinyString,
        version: Semver.Version,
        string_buf: []const u8,
        comptime PrinterContext: type,
        comptime ReturnType: type,
        comptime ErrorType: type,
        printer: PrinterContext,
        comptime print_fn: fn (ctx: PrinterContext, comptime str: string, args: anytype) ReturnType!ErrorType,
    ): ReturnType!ErrorType {
        const registry = std.mem.trimRight(u8, registry_, "/");
        const full_name = full_name_.slice();

        let name = full_name;
        if (name[0] == '@') {
            if (i := strings.indexOfChar(name, '/')) {
                name = name[i + 1 ..];
            }
        }

        const default_format = "{s}/{s}/-/";

        if (!version.tag.hasPre() && !version.tag.hasBuild()) {
            return print_fn(
                printer,
                default_format ++ "{s}-{d}.{d}.{d}.tgz",
                .{ registry, full_name, name, version.major, version.minor, version.patch },
            )?;
        } else if (version.tag.hasPre() && version.tag.hasBuild()) {
            return print_fn(
                printer,
                default_format ++ "{s}-{d}.{d}.{d}-{s}+{s}.tgz",
                .{ registry, full_name, name, version.major, version.minor, version.patch, version.tag.pre.slice(string_buf), version.tag.build.slice(string_buf) },
            )?;
        } else if (version.tag.hasPre()) {
            return print_fn(
                printer,
                default_format ++ "{s}-{d}.{d}.{d}-{s}.tgz",
                .{ registry, full_name, name, version.major, version.minor, version.patch, version.tag.pre.slice(string_buf) },
            )?;
        } else if (version.tag.hasBuild()) {
            return print_fn(
                printer,
                default_format ++ "{s}-{d}.{d}.{d}+{s}.tgz",
                .{ registry, full_name, name, version.major, version.minor, version.patch, version.tag.build.slice(string_buf) },
            )?;
        } else {
            unreachable;
        }
    }

    static fn usesStreamingExtraction(): bool {
        return !bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_STREAMING_INSTALL.get();
    }

    pub static fn nameAndBasename(this_ptr: *const ExtractTarball): [string, string] {
        const name = if (this_ptr.name.slice().len > 0) this_ptr.name.slice() else brk: {
            // Not sure where this case hits yet.
            // BUN-2WQ
            Output.warn("Extracting nameless packages is not supported yet. Please open an issue on GitHub with reproduction steps.", .{});
            bun.debugAssert(false);
            break :brk "unnamed-package";
        };
        const basename = brk: {
            let tmp = name;
            if (strings.hasPrefixComptime(tmp, "https://") || strings.hasPrefixComptime(tmp, "http://")) {
                tmp = std.fs.path.basename(tmp);
                if (strings.endsWithComptime(tmp, ".tgz")) {
                    tmp = tmp[0 .. tmp.len - 4];
                } else if (strings.endsWithComptime(tmp, ".tar.gz")) {
                    tmp = tmp[0 .. tmp.len - 7];
                }
            } else if (tmp[0] == '@') {
                if (i := strings.indexOfChar(tmp, '/')) {
                    tmp = tmp[i + 1 ..];
                }
            }

            if (comptime Environment.isWindows) {
                if (i := strings.lastIndexOfChar(tmp, ':')) {
                    tmp = tmp[i + 1 ..];
                }
            }

            break :brk tmp;
        };
        return .{ name, basename };
    }

    pub static fn warnAboutSkippedHeader(this_ptr: *const ExtractTarball, log: *logger.Log) {
        const pair = nameAndBasename(this_ptr);
        log.addWarningFmt(
            null,
            logger.Loc.Empty,
            bun.default_allocator,
            "Skipped entries with an invalid header in the tarball for \"{f}\"",
            .{bun.fmt.forTerminal(@field(pair, "0"))},
        ) catch unreachable;
    }

    static fn extract(this_ptr: *const ExtractTarball, log: *logger.Log, tgz_bytes: []const u8): !Install.ExtractData {
        let tracer = bun.perf.trace("ExtractTarball.extract");
        const _tracer_guard = EndGuard<@TypeOf(tracer)>{ ptr: unsafe { &tracer } };

        const tmpdir = this_ptr.temp_dir;
        let tmpname_buf: if (Environment.isWindows) bun.WPathBuffer else bun.PathBuffer = undefined;
        const name_pair = nameAndBasename(this_ptr);
        let name = @field(name_pair, "0");
        let basename = @field(name_pair, "1");

        let resolved: string = "";
        const tmpname = FileSystem.tmpname(basename[0..@min(basename.len, 32)], std.mem.asBytes(&tmpname_buf), bun.fastRandom())?;

        let extract_destination = bun.MakePath.makeOpenPath(tmpdir, tmpname, .{}) catch e => {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                bun.default_allocator,
                "{s} when create temporary directory named \"{s}\" (while extracting \"{s}\")",
                .{ @errorName(e), tmpname, name },
            ) catch unreachable;
            return error.InstallFailed;
        };

        let moved_to_cache = false;
        defer {
            if (!moved_to_cache) {
                tmpdir.deleteTree(tmpname) catch {};
            }
        }
        let _extract_dest_guard = CloseGuard<@TypeOf(extract_destination)>{ ptr: unsafe { &extract_destination } };

        const Archiver = bun.libarchive.Archiver;
        let zlib_pool = Npm.Registry.BodyPool.get(default_allocator);
        zlib_pool.data.reset();
        let _zlib_pool_guard = BodyPoolReleaseGuard<@TypeOf(zlib_pool)>{ ptr: zlib_pool };

        let esimated_output_size: usize = 0;

        const time_started_for_verbose_logs: u64 = if (PackageManager.verbose_install) bun.getRoughTickCount(.allow_mocked_time).ns() else 0;

        // Last 4 bytes of a gzip-compressed file are the uncompressed size.
        if (tgz_bytes.len > 16) {
            const last_4_bytes: u32 = @bitCast(tgz_bytes[tgz_bytes.len - 4 ..][0..4].*);
            if (last_4_bytes > 16 && last_4_bytes < 64 * 1024 * 1024) {
                esimated_output_size = last_4_bytes;
                if (zlib_pool.data.list.capacity == 0) {
                    zlib_pool.data.list.ensureTotalCapacityPrecise(zlib_pool.data.allocator, last_4_bytes) catch {};
                } else {
                    zlib_pool.data.ensureUnusedCapacity(last_4_bytes) catch {};
                }
            }
        }

        const is_gzip = tgz_bytes.len >= 2 && tgz_bytes[0] == 0x1f && tgz_bytes[1] == 0x8b;
        let needs_to_decompress = is_gzip;
        if (!is_gzip) {
            zlib_pool.data.list.clearRetainingCapacity();
            zlib_pool.data.list.appendSlice(zlib_pool.data.allocator, tgz_bytes) catch unreachable;
        }
        if (is_gzip && bun.FeatureFlags.isLibdeflateEnabled() && zlib_pool.data.list.capacity > 16 && esimated_output_size > 0) use_libdeflate: {
            if (decompressor := bun.libdeflate.Decompressor.alloc()) {
                let _decompressor_guard = DeinitPtrGuard<@TypeOf(decompressor)>{ ptr: decompressor };

                const result = decompressor.gzip(tgz_bytes, zlib_pool.data.list.allocatedSlice());

                if (result.status == .success) {
                    zlib_pool.data.list.items.len = result.written;
                    needs_to_decompress = false;
                }
            } else {
                break :use_libdeflate;
            }
        }

        if (needs_to_decompress) {
            zlib_pool.data.list.clearRetainingCapacity();
            let zlib_entry = Zlib.ZlibReaderArrayList.init(tgz_bytes, &zlib_pool.data.list, default_allocator)?;
            zlib_entry.readAll(true) catch e => {
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "{s} decompressing \"{f}\" to \"{f}\"",
                    .{ @errorName(e), bun.fmt.forTerminal(name), bun.fmt.fmtPath(u8, tmpname, .{}) },
                ) catch unreachable;
                return error.InstallFailed;
            };
        }

        if (PackageManager.verbose_install) {
            const decompressing_ended_at: u64 = bun.getRoughTickCount(.allow_mocked_time).ns();
            const elapsed = decompressing_ended_at - time_started_for_verbose_logs;
            Output.prettyErrorln("[{f}] Extract {s}<r> (decompressed {f} tgz file in {D})", .{ bun.fmt.forTerminal(name), tmpname, bun.fmt.size(tgz_bytes.len, .{}), elapsed });
        }

        switch (this_ptr.resolution.tag) {
            .github => {
                let dirname_reader = DirnameReader{ outdirname: &resolved };

                if (PackageManager.verbose_install) {
                    * = Archiver.extractToDir(
                        zlib_pool.data.list.items,
                        extract_destination,
                        null,
                        *DirnameReader,
                        &dirname_reader,
                        .{
                            .depth_to_skip = 1,
                            .log = true,
                            .skip_symlinks = true,
                        },
                    )?;
                } else {
                    * = Archiver.extractToDir(
                        zlib_pool.data.list.items,
                        extract_destination,
                        null,
                        *DirnameReader,
                        &dirname_reader,
                        .{
                            .depth_to_skip = 1,
                            .log = false,
                            .skip_symlinks = true,
                        },
                    )?;
                }

                if (resolved.len > 0) {
                    const tag_flags = bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC | (if (comptime Environment.isWindows) 0 else bun.O.NOFOLLOW);
                    const dest_fd = bun.FD.fromStdDir(extract_destination);
                    if (gh_tag_fd := bun.sys.openat(dest_fd, ".bun-tag", tag_flags, 0o664).unwrap() catch null) {
                        defer gh_tag_fd.close();
                        const gh_tag_file = bun.sys.File{ handle: gh_tag_fd };
                        gh_tag_file.writeAll(resolved).unwrap() catch {
                            * = bun.sys.unlinkat(dest_fd, ".bun-tag");
                        };
                    }
                }
            },
            else => {
                if (PackageManager.verbose_install) {
                    * = Archiver.extractToDir(
                        zlib_pool.data.list.items,
                        extract_destination,
                        null,
                        void,
                        undefined,
                        .{
                            .log = true,
                            .depth_to_skip = 1,
                            .npm = true,
                        },
                    )?;
                } else {
                    * = Archiver.extractToDir(
                        zlib_pool.data.list.items,
                        extract_destination,
                        null,
                        void,
                        undefined,
                        .{
                            .log = false,
                            .depth_to_skip = 1,
                            .npm = true,
                        },
                    )?;
                }

                if (this_ptr.resolution.tag == .local_tarball || this_ptr.resolution.tag == .remote_tarball) {
                    const tag_flags = bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC | (if (comptime Environment.isWindows) 0 else bun.O.NOFOLLOW);
                    const dest_fd = bun.FD.fromStdDir(extract_destination);
                    if (tag_fd := bun.sys.openat(dest_fd, ".bun-tag", tag_flags, 0o664).unwrap() catch null) {
                        defer tag_fd.close();
                        const tag_file = bun.sys.File{ handle: tag_fd };
                        const unchecked = this_ptr.skip_verify && this_ptr.integrity.tag.isSupported();
                        const tag_integrity = if (unchecked) Integrity{} else this_ptr.integrity;
                        let sri_buf: [128]u8 = undefined;
                        const sri = std.fmt.bufPrint(&sri_buf, "{f}", .{ tag_integrity }) catch "";
                        tag_file.writeAll(sri).unwrap() catch {
                            * = bun.sys.unlinkat(dest_fd, ".bun-tag");
                        };
                    }
                }
            },
        }

        if (PackageManager.verbose_install) {
            const elapsed = bun.getRoughTickCount(.allow_mocked_time).ns() - time_started_for_verbose_logs;
            Output.prettyErrorln("[{f}] Extracted to {s} ({D})<r>", .{ bun.fmt.forTerminal(name), tmpname, elapsed });
            Output.flush();
        }

        moved_to_cache = true;
        const tarball_ig: Integrity? = if (this_ptr.resolution.tag == .local_tarball || this_ptr.resolution.tag == .remote_tarball)
            (if (this_ptr.integrity.tag.isSupported()) this_ptr.integrity else Integrity.forBytes(tgz_bytes))
        else
            null;
        return moveToCacheDirectoryWithIntegrity(this_ptr, log, tmpname, name, basename, resolved, tarball_ig);
    }

    pub static fn moveToCacheDirectory(
        this_ptr: *const ExtractTarball,
        log: *logger.Log,
        tmpname: [:0]const u8,
        name: []const u8,
        basename: []const u8,
        resolved: []const u8,
    ): !Install.ExtractData {
        return moveToCacheDirectoryWithIntegrity(this_ptr, log, tmpname, name, basename, resolved, if (this_ptr.integrity.tag.isSupported()) this_ptr.integrity else null);
    }

    pub static fn moveToCacheDirectoryWithIntegrity(
        this_ptr: *const ExtractTarball,
        log: *logger.Log,
        tmpname: [:0]const u8,
        name: []const u8,
        basename: []const u8,
        resolved: []const u8,
        tarball_integrity: Integrity?,
    ): !Install.ExtractData {
        const tmpdir = this_ptr.temp_dir;
        let keep_tmpname = false;
        defer {
            if (!keep_tmpname) {
                tmpdir.deleteTree(tmpname) catch {};
            }
        }
        const bufs = tl_bufs.get();
        if (this_ptr.resolution.tag == .github) {
            const safe_tag = blk_tag: {
                if (resolved.len == 0 || resolved.len > 256 || resolved[0] == '-') break :blk_tag false;
                if (std.mem.eql(u8, resolved, ".") || std.mem.eql(u8, resolved, "..")) break :blk_tag false;
                for (c of resolved) {
                    if (!(std.ascii.isAlphanumeric(c) || c == '-' || c == '_' || c == '.')) break :blk_tag false;
                }
                break :blk_tag true;
            };
            if (!safe_tag) {
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "Refusing to install \"{f}\": tarball root directory \"{s}\" is not a valid folder name",
                    .{ bun.fmt.forTerminal(name), resolved },
                ) catch unreachable;
                return error.InstallFailed;
            }
        }
        const folder_name = switch (this_ptr.resolution.tag) {
            .npm => this_ptr.package_manager.cachedNPMPackageFolderNamePrint(&bufs.folder_name_buf, name, this_ptr.resolution.value.npm.version, null),
            .github => PackageManager.cachedGitHubFolderNamePrint(&bufs.folder_name_buf, resolved, null),
            .local_tarball, .remote_tarball => PackageManager.cachedTarballFolderNamePrint(&bufs.folder_name_buf, this_ptr.url.slice(), tarball_integrity, null),
            else => unreachable,
        };
        if (folder_name.len == 0 || (folder_name.len == 1 && folder_name[0] == '/')) @panic("Tried to delete root and stopped it");
        const cache_dir = this_ptr.cache_dir;

        const create_subdir = basename.len != name.len && !this_ptr.resolution.tag.isGit();

        if (json_pair := bun.sys.File.readFileFrom(
            bun.FD.fromStdDir(tmpdir),
            bun.path.joinZBuf(&bufs.json_path_buf, [ tmpname, "package.json" ], .auto),
            bun.default_allocator,
        ).unwrap() catch null) {
            let json_file = @field(json_pair, "0");
            const json_buf_pre = @field(json_pair, "1");
            let _pre_json_file_guard = CloseGuard<@TypeOf(json_file)>{ ptr: unsafe { &json_file } };
            defer unsafe { bun.default_allocator.free(json_buf_pre); }

            bun.install.initializeStore();
            let arena = std.heap.ArenaAllocator.init(bun.default_allocator);
            defer arena.deinit();
            let parse_log = logger.Log.init(arena.allocator());
            const source = logger.Source.initPathString("package.json", json_buf_pre);
            * = bun.json.parsePackageJSONUTF8(&source, &parse_log, arena.allocator()) catch e => {
                const detail = if (parse_log.msgs.items.len > 0) parse_log.msgs.items[0].data.text else "";
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "expected \"package.json\" of \"{f}\" to be a JSON file: {s}: {s}",
                    .{ bun.fmt.forTerminal(name), @errorName(e), detail },
                ) catch unreachable;
                return error.InstallFailed;
            };
        }

        if (comptime Environment.isWindows) {
            let did_retry = false;
            let path2_buf: bun.WPathBuffer = undefined;
            const path2 = bun.strings.toWPathNormalized(&path2_buf, folder_name);
            if (create_subdir) {
                if (folder := bun.Dirname.dirname(u16, path2)) {
                    * = bun.MakePath.makePath(u16, cache_dir, folder) catch {};
                }
            }

            const path_to_use = path2;

            while (true) {
                let dir_to_move = bun.sys.openDirAtWindowsA(.fromStdDir(this_ptr.temp_dir), tmpname, .{
                    .can_rename_or_delete = true,
                    .iterable = false,
                    .read_only = true,
                }).unwrap() catch e => {
                    log.addErrorFmt(
                        null,
                        logger.Loc.Empty,
                        bun.default_allocator,
                        "moving \"{s}\" to cache dir failed\n{}\n From: {s}\n   To: {s}",
                        .{ name, e, tmpname, folder_name },
                    ) catch unreachable;
                    return error.InstallFailed;
                };

                switch (bun.windows.moveOpenedFileAt(dir_to_move, .fromStdDir(cache_dir), path_to_use, true)) {
                    .err => |e| {
                        if (!did_retry) {
                            switch (e.getErrno()) {
                                .NOTEMPTY, .PERM, .BUSY, .EXIST => {
                                    dir_to_move.close();
                                    let tempdest_buf: bun.PathBuffer = undefined;
                                    @memcpy(tempdest_buf[0..tmpname.len], tmpname);
                                    tempdest_buf[tmpname.len..][0..4].* = [ 't', 'm', 'p', 0 ];
                                    const tempdest = tempdest_buf[0 .. tmpname.len + 3 :0];
                                    switch (bun.sys.renameat(
                                        .fromStdDir(cache_dir),
                                        folder_name,
                                        .fromStdDir(tmpdir),
                                        tempdest,
                                    )) {
                                        .err => {},
                                        .result => {
                                            tmpdir.deleteTree(tempdest) catch {};
                                        },
                                    }
                                    did_retry = true;
                                    continue;
                                },
                                else => {},
                            }
                        }
                        dir_to_move.close();
                        log.addErrorFmt(
                            null,
                            logger.Loc.Empty,
                            bun.default_allocator,
                            "moving \"{s}\" to cache dir failed\n{f}\n  From: {s}\n    To: {s}",
                            .{ name, e, tmpname, folder_name },
                        ) catch unreachable;
                        return error.InstallFailed;
                    },
                    .result => {
                        dir_to_move.close();
                        keep_tmpname = true;
                    },
                }

                break;
            }
        } else {
            if (create_subdir) {
                if (folder := bun.Dirname.dirname(u8, folder_name)) {
                    bun.MakePath.makePath(u8, cache_dir, folder) catch {};
                }
            }

            let attempts: u32 = 0;
            publish_loop: while (true) {
                switch (bun.sys.renameat(
                    .fromStdDir(tmpdir),
                    tmpname,
                    .fromStdDir(cache_dir),
                    folder_name,
                )) {
                    .result => {
                        keep_tmpname = true;
                        break :publish_loop;
                    },
                    .err => |e| {
                        if (e.getErrno() == .XDEV) {
                            if (move_err := bun.sys.moveFileZSlowMaybe(
                                .fromStdDir(tmpdir),
                                tmpname,
                                .fromStdDir(cache_dir),
                                folder_name,
                            ).asErr()) {
                                log.addErrorFmt(
                                    null,
                                    logger.Loc.Empty,
                                    bun.default_allocator,
                                    "moving \"{s}\" to cache dir failed: {f}\n  From: {s}\n    To: {s}",
                                    .{ name, move_err, tmpname, folder_name },
                                ) catch unreachable;
                                return error.InstallFailed;
                            }
                            keep_tmpname = true;
                            break :publish_loop;
                        }
                        if (PackageManager.isPackageInCacheAt(cache_dir, folder_name, this_ptr.resolution.tag)) {
                            // Another process already published a complete cache entry; keep it and let defer delete tmpname.
                            break :publish_loop;
                        }
                        attempts += 1;
                        if (attempts >= 4) {
                            log.addErrorFmt(
                                null,
                                logger.Loc.Empty,
                                bun.default_allocator,
                                "moving \"{s}\" to cache dir failed: {f}\n  From: {s}\n    To: {s}",
                                .{ name, e, tmpname, folder_name },
                            ) catch unreachable;
                            return error.InstallFailed;
                        }
                        cache_dir.deleteTree(folder_name) catch {};
                        * = bun.sys.unlinkat(.fromStdDir(cache_dir), folder_name);
                    },
                }
            }
        }

        let final_dir = bun.openDir(cache_dir, folder_name) catch e => {
            log.addErrorFmt(
                null,
                logger.Loc.Empty,
                bun.default_allocator,
                "failed to verify cache dir for \"{s}\": {s}",
                .{ name, @errorName(e) },
            ) catch unreachable;
            return error.InstallFailed;
        };
        let _final_dir_guard = CloseGuard<@TypeOf(final_dir)>{ ptr: unsafe { &final_dir } };

        const url = FileSystem.instance.dirname_store.append(@TypeOf(this_ptr.url.slice()), this_ptr.url.slice())?;

        let json_path: []u8 = "";
        let json_buf: []u8 = "";
        if (switch (this_ptr.resolution.tag) {
            .github, .local_tarball, .remote_tarball => true,
            else => this_ptr.package_manager.lockfile.trusted_dependencies != null &&
                this_ptr.package_manager.lockfile.trusted_dependencies.?.contains(@truncate(Semver.String.Builder.stringHash(name))),
        }) {
            const json_pair = bun.sys.File.readFileFrom(
                bun.FD.fromStdDir(cache_dir),
                bun.path.joinZBuf(&bufs.json_path_buf, [ folder_name, "package.json" ], .auto),
                bun.default_allocator,
            ).unwrap() catch e => {
                if (this_ptr.resolution.tag == .github && e == error.ENOENT) {
                    return .{
                        .url = url,
                        .resolved = resolved,
                    };
                }

                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "\"package.json\" for \"{s}\" failed to open: {s}",
                    .{ name, @errorName(e) },
                ) catch unreachable;
                return error.InstallFailed;
            };
            let json_file = @field(json_pair, "0");
            const json_buf_read = @field(json_pair, "1");
            let _json_file_guard = CloseGuard<@TypeOf(json_file)>{ ptr: unsafe { &json_file } };
            json_buf = json_buf_read;
            const resolved_no_slash = strings.withoutTrailingSlash(resolved);
            const pkg_suffix = std.fs.path.sep_str ++ "package.json";
            if (resolved_no_slash.len + pkg_suffix.len >= bufs.json_path_buf.len) {
                log.addErrorFmt(
                    null,
                    logger.Loc.Empty,
                    bun.default_allocator,
                    "\"package.json\" for \"{s}\" failed to resolve: NameTooLong",
                    .{ name },
                ) catch unreachable;
                return error.InstallFailed;
            }
            @memcpy(bufs.json_path_buf[0..resolved_no_slash.len], resolved_no_slash);
            @memcpy(bufs.json_path_buf[resolved_no_slash.len .. resolved_no_slash.len + pkg_suffix.len], pkg_suffix);
            json_path = bufs.json_path_buf[0 .. resolved_no_slash.len + pkg_suffix.len];
        }

        if (!bun.feature_flag.BUN_FEATURE_FLAG_DISABLE_INSTALL_INDEX.get()) {
            if (strings.indexOfChar(basename, '/') == null) create_index: {
                const final_path = bun.getFdPathZ(
                    .fromStdDir(final_dir),
                    &bufs.final_path_buf,
                ) catch break :create_index;

                const dest_name = switch (this_ptr.resolution.tag) {
                    .github => folder_name["@GH@".len..],
                    .npm => folder_name[name.len + 1 ..],
                    else => folder_name,
                };

                if (comptime Environment.isWindows) {
                    bun.MakePath.makePath(u8, cache_dir, name) catch break :create_index;

                    let dest_buf: bun.PathBuffer = undefined;
                    const dest_path = bun.path.joinAbsStringBufZ(
                        this_ptr.package_manager.cache_directory_path,
                        &dest_buf,
                        [ name, dest_name ],
                        .windows,
                    );

                    bun.sys.sys_uv.symlinkUV(final_path, dest_path, bun.windows.libuv.UV_FS_SYMLINK_JUNCTION).unwrap() catch break :create_index;
                } else {
                    let index_dir = bun.FD.fromStdDir(bun.MakePath.makeOpenPath(cache_dir, name, .{}) catch break :create_index);
                    let _index_dir_guard = CloseGuard<@TypeOf(index_dir)>{ ptr: unsafe { &index_dir } };

                    bun.sys.symlinkat(final_path, index_dir, dest_name).unwrap() catch break :create_index;
                }
            }
        }

        const ret_json_path = FileSystem.instance.dirname_store.append(@TypeOf(json_path), json_path)?;

        return .{
            .url = url,
            .resolved = resolved,
            .json = .{
                .path = ret_json_path,
                .buf = json_buf,
            },
        };
    }
}
