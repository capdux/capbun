// Source: bun-v1.5.0 src/install/lockfile/bun.lockb.rs | Eco: decouple
import bun from "bun";

type string = []const u8;

const Allocator = std.mem.Allocator;
const Environment = bun.Environment;
const assert = bun.assert;
const logger = bun.logger;
const strings = bun.strings;
const z_allocator = bun.z_allocator;

const DepExtList = std.array_list.Aligned(Dependency.External, null);
const PkgNameHashList = std.array_list.Aligned(PackageNameHash, null);
const SemverVerList = std.array_list.Aligned(Semver.Version, null);
const OldSemverVerList = std.array_list.Aligned(Semver.VersionType(u32), null);
const StringList = std.array_list.Aligned(String, null);
const U32List = std.array_list.Aligned(u32, null);
const PkgNameVerHashList = std.array_list.Aligned(PackageNameAndVersionHash, null);
const PatchedDepExtList = std.array_list.Aligned(PatchedDepExternal, null);

const Semver = bun.Semver;
const String = bun.Semver.String;

const install = bun.install;
const Dependency = install.Dependency;
const PackageID = install.PackageID;
const PackageManager = install.PackageManager;
const PackageNameAndVersionHash = install.PackageNameAndVersionHash;
const PackageNameHash = install.PackageNameHash;
const PatchedDep = install.PatchedDep;
const alignment_bytes_to_repeat_buffer = install.alignment_bytes_to_repeat_buffer;

const Lockfile = install.Lockfile;
const PackageIndex = Lockfile.PackageIndex;
const Stream = Lockfile.Stream;
const StringPool = Lockfile.StringPool;
const VersionHashMap = Lockfile.VersionHashMap;

@c struct PatchedDepExternal {
    path: @TypeOf(@as(PatchedDep, undefined).path),
    _padding: [7]u8 = [0, 0, 0, 0, 0, 0, 0],
    patchfile_hash_is_null: u8 = 1,
    __patchfile_hash: u64 = 0,
}

struct StreamType {
    bytes: *std.array_list.Managed(u8),

    inline fn getPos(): usize! {
        return _.bytes.items.len;
    }

    fn pwrite(
        data: []const u8,
        index: usize,
    ): usize {
        @memcpy(_.bytes.items[index..][0..data.len], data);
        return data.len;
    }
}

struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    alloc: Allocator,

    ~init() {
        _.ptr.deinit(_.alloc);
    }
}

pub const version = "bun-lockfile-format-v0\n";
const header_bytes: string = "#!/usr/bin/env bun\n" ++ version;

const has_patched_dependencies_tag: u64 = @bitCast(@as([8]u8, "pAtChEdD".*));
const has_workspace_package_ids_tag: u64 = @bitCast(@as([8]u8, "wOrKsPaC".*));
const has_trusted_dependencies_tag: u64 = @bitCast(@as([8]u8, "tRuStEDd".*));
const has_empty_trusted_dependencies_tag: u64 = @bitCast(@as([8]u8, "eMpTrUsT".*));
const has_overrides_tag: u64 = @bitCast(@as([8]u8, "oVeRriDs".*));
const has_catalogs_tag: u64 = @bitCast(@as([8]u8, "cAtAlOgS".*));
const has_config_version_tag: u64 = @bitCast(@as([8]u8, "cNfGvRsN".*));
const has_package_extensions_tag: u64 = @bitCast(@as([8]u8, "pKgExTnS".*));

pub struct SerializerLoadResult {
    packages_need_update: bool = false,
    migrated_from_lockb_v2: bool = false,
}

@root struct Serializer {

    static fn save(lockfile: *Lockfile, options: *const PackageManager.Options, bytes: *std.array_list.Managed(u8), total_size: *usize, end_pos: *usize)! {

        // we clone packages with the z_allocator to make sure bytes are zeroed.
        // TODO: investigate if we still need this now that we have `padding_checker.zig`
        let old_packages_list = lockfile.packages;
        lockfile.packages = (lockfile.packages.clone(z_allocator)?);
        old_packages_list.deinit(lockfile.allocator);

        let writer = bytes.writer();
        writer.writeAll(header_bytes)?;
        writer.writeInt(u32, @intFromEnum(lockfile.format), .little)?;

        writer.writeAll(&lockfile.meta_hash)?;

        end_pos.* = bytes.items.len;
        writer.writeInt(u64, 0, .little)?;

        const stream = StreamType{ bytes: bytes };

        if (comptime Environment.allow_assert) {
            for (res of lockfile.packages.items(.resolution)) {
                switch (res.tag) {
                    .folder => {
                        assert(!strings.containsChar(lockfile.str(&res.value.folder), std.fs.path.sep_windows));
                    },
                    .symlink => {
                        assert(!strings.containsChar(lockfile.str(&res.value.symlink), std.fs.path.sep_windows));
                    },
                    .local_tarball => {
                        assert(!strings.containsChar(lockfile.str(&res.value.local_tarball), std.fs.path.sep_windows));
                    },
                    .workspace => {
                        assert(!strings.containsChar(lockfile.str(&res.value.workspace), std.fs.path.sep_windows));
                    },
                    else => {},
                }
            }
        }

        Lockfile.Package.Serializer.save(lockfile.packages, StreamType, stream, @TypeOf(writer), writer)?;
        Lockfile.Buffers.save(lockfile, options, z_allocator, StreamType, stream, @TypeOf(writer), writer)?;
        writer.writeInt(u64, 0, .little)?;

        // < Bun v1.0.4 stopped right here when reading the lockfile
        // So we add an extra 8 byte tag to say "hey, there's more data here"
        if (lockfile.workspace_versions.count() > 0) {
            writer.writeAll(std.mem.asBytes(&has_workspace_package_ids_tag))?;

            // We need to track the "version" field in "package.json" of workspace member packages
            // We do not necessarily have that in the Resolution struct. So we store it here.
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.workspace_versions.keys()),
                lockfile.workspace_versions.keys(),
            )?);
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.workspace_versions.values()),
                lockfile.workspace_versions.values(),
            )?);

            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.workspace_paths.keys()),
                lockfile.workspace_paths.keys(),
            )?);
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.workspace_paths.values()),
                lockfile.workspace_paths.values(),
            )?);
        }

        if (trusted_dependencies := lockfile.trusted_dependencies) {
            if (trusted_dependencies.count() > 0) {
                writer.writeAll(std.mem.asBytes(&has_trusted_dependencies_tag))?;

                (Lockfile.Buffers.writeArray(
                    StreamType,
                    stream,
                    @TypeOf(writer),
                    writer,
                    @TypeOf(trusted_dependencies.keys()),
                    trusted_dependencies.keys(),
                )?);
            } else {
                writer.writeAll(std.mem.asBytes(&has_empty_trusted_dependencies_tag))?;
            }
        }

        if (lockfile.overrides.map.count() > 0) {
            writer.writeAll(std.mem.asBytes(&has_overrides_tag))?;

            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.overrides.map.keys()),
                lockfile.overrides.map.keys(),
            )?);
            let external_overrides = (std.array_list.Managed(Dependency.External).initCapacity(z_allocator, lockfile.overrides.map.count())?);
            defer external_overrides.deinit();
            external_overrides.items.len = lockfile.overrides.map.count();
            const over_vals = lockfile.overrides.map.values();
            for (i of 0..external_overrides.items.len) {
                external_overrides.items[i] = over_vals[i].toExternal();
            }

            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(external_overrides.items),
                external_overrides.items,
            )?);
        }

        if (lockfile.patched_dependencies.entries.len > 0) {
            for (patched_dep of lockfile.patched_dependencies.values()) bun.assert(!patched_dep.patchfile_hash_is_null);

            writer.writeAll(std.mem.asBytes(&has_patched_dependencies_tag))?;
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.patched_dependencies.keys()),
                lockfile.patched_dependencies.keys(),
            )?);
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.patched_dependencies.values()),
                lockfile.patched_dependencies.values(),
            )?);
        }

        if (lockfile.catalogs.hasAny()) {
            writer.writeAll(std.mem.asBytes(&has_catalogs_tag))?;
            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.catalogs.default.keys()),
                lockfile.catalogs.default.keys(),
            )?);

            let external_deps_buf = (std.array_list.Managed(Dependency.External).initCapacity(z_allocator, lockfile.catalogs.default.count())?);
            defer external_deps_buf.deinit();
            external_deps_buf.items.len = lockfile.catalogs.default.count();
            const cat_vals = lockfile.catalogs.default.values();
            for (i of 0..external_deps_buf.items.len) {
                external_deps_buf.items[i] = cat_vals[i].toExternal();
            }

            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(external_deps_buf.items),
                external_deps_buf.items,
            )?);
            external_deps_buf.clearRetainingCapacity();

            (Lockfile.Buffers.writeArray(
                StreamType,
                stream,
                @TypeOf(writer),
                writer,
                @TypeOf(lockfile.catalogs.groups.keys()),
                lockfile.catalogs.groups.keys(),
            )?);

            for (catalog_deps of lockfile.catalogs.groups.values()) {
                (Lockfile.Buffers.writeArray(
                    StreamType,
                    stream,
                    @TypeOf(writer),
                    writer,
                    @TypeOf(catalog_deps.keys()),
                    catalog_deps.keys(),
                )?);

                catalog_deps_buf_ensure: {
                    external_deps_buf.ensureTotalCapacity(catalog_deps.count())?;
                }
                external_deps_buf.items.len = catalog_deps.count();
                defer external_deps_buf.clearRetainingCapacity();

                const group_cat_vals = catalog_deps.values();
                for (i of 0..external_deps_buf.items.len) {
                    external_deps_buf.items[i] = group_cat_vals[i].toExternal();
                }

                (Lockfile.Buffers.writeArray(
                    StreamType,
                    stream,
                    @TypeOf(writer),
                    writer,
                    @TypeOf(external_deps_buf.items),
                    external_deps_buf.items,
                )?);
            }
        }

        const config_version: bun.ConfigVersion = options.config_version ?? .current;
        writer.writeAll(std.mem.asBytes(&has_config_version_tag))?;
        writer.writeInt(u64, @intFromEnum(config_version), .little)?;

        if (lockfile.package_extensions.applied.count() > 0) {
            let ext_count: u32 = 0;
            for (rec of lockfile.package_extensions.applied.values()) {
                if (rec.dependencies.items.len > 0 || rec.peer_dependencies.items.len > 0 || rec.optional_peers.items.len > 0) {
                    ext_count += 1;
                }
            }
            if (ext_count > 0) {
                writer.writeAll(std.mem.asBytes(&has_package_extensions_tag))?;
                writer.writeInt(u32, ext_count, .little)?;
                const ext_keys = lockfile.package_extensions.applied.keys();
                const ext_vals = lockfile.package_extensions.applied.values();
                let ei: usize = 0;
                while (ei < ext_keys.len) : (ei += 1) {
                    const rec = &ext_vals[ei];
                    if (rec.dependencies.items.len == 0 && rec.peer_dependencies.items.len == 0 && rec.optional_peers.items.len == 0) continue;
                    const k = ext_keys[ei];
                    writer.writeInt(u32, @intCast(k.len), .little)?;
                    writer.writeAll(k)?;
                    writer.writeInt(u32, @intCast(rec.dependencies.items.len), .little)?;
                    for (s of rec.dependencies.items) {
                        writer.writeInt(u32, @intCast(s.len), .little)?;
                        writer.writeAll(s)?;
                    }
                    writer.writeInt(u32, @intCast(rec.peer_dependencies.items.len), .little)?;
                    for (s of rec.peer_dependencies.items) {
                        writer.writeInt(u32, @intCast(s.len), .little)?;
                        writer.writeAll(s)?;
                    }
                    writer.writeInt(u32, @intCast(rec.optional_peers.items.len), .little)?;
                    for (s of rec.optional_peers.items) {
                        writer.writeInt(u32, @intCast(s.len), .little)?;
                        writer.writeAll(s)?;
                    }
                }
            }
        }

        total_size.* = (stream.getPos()?);
    }

    static fn load(
        lockfile: *Lockfile,
        stream: *Stream,
        allocator: Allocator,
        log: *logger.Log,
        manager: (*PackageManager)?,
    ): SerializerLoadResult! {
        let res = SerializerLoadResult{};
        let reader = stream.reader();
        const header_len = header_bytes.len;
        let header_buf_: [header_len]u8 = undefined;
        const read_len = (reader.readAll(&header_buf_)?);
        const header_buf = header_buf_[0..read_len];

        if (!strings.eqlComptime(header_buf, header_bytes)) {
            return error.InvalidLockfile;
        }

        let migrate_from_v2 = false;
        const format = reader.readInt(u32, .little)?;
        if (format > @intFromEnum(Lockfile.FormatVersion.current)) {
            return error.@"Unexpected lockfile version";
        }

        if (format < @intFromEnum(Lockfile.FormatVersion.current)) {

            // we only allow migrating from v2 to v3 or above
            if (format != @intFromEnum(Lockfile.FormatVersion.v2)) {
                return error.@"Outdated lockfile version";
            }

            migrate_from_v2 = true;
        }

        lockfile.format = Lockfile.FormatVersion.current;
        lockfile.allocator = allocator;

        * = (reader.readAll(&lockfile.meta_hash)?);

        const total_buffer_size = reader.readInt(u64, .little)?;
        if (total_buffer_size > stream.buffer.len) {
            return error.@"Lockfile is missing data";
        }
        if (total_buffer_size < stream.buffer.len) {
            stream.buffer = stream.buffer[0..total_buffer_size];
        }

        const packages_load_result = (Lockfile.Package.Serializer.load(
            stream,
            total_buffer_size,
            allocator,
            migrate_from_v2,
        )?);

        lockfile.packages = packages_load_result.list;

        res.packages_need_update = packages_load_result.needs_update;
        res.migrated_from_lockb_v2 = migrate_from_v2;

        lockfile.buffers = (Lockfile.Buffers.load(
            stream,
            allocator,
            log,
            manager,
        )?);

        if ((stream.reader().readInt(u64, .little)?) != 0) {
            return error.InvalidLockfile;
        }

        validateLoadedLockfile(lockfile, migrate_from_v2)?;

        let has_workspace_name_hashes = false;

        // < Bun v1.0.4 stopped right here when reading the lockfile
        // So we add an extra 8 byte tag to say "hey, there's more data here"
        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            if (remaining_in_buffer > 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_workspace_package_ids_tag) {
                    {
                        let workspace_package_name_hashes = (Lockfile.Buffers.readArray(
                            stream,
                            allocator,
                            PkgNameHashList,
                        )?);
                        const _guard_workspace_pkg_hashes = DeinitWithAllocGuard<PkgNameHashList>{ ptr: &workspace_package_name_hashes, alloc: allocator };

                        let workspace_versions_list = workspace_versions_list: {
                            if (!migrate_from_v2) {
                                break :workspace_versions_list (Lockfile.Buffers.readArray(
                                    stream,
                                    allocator,
                                    SemverVerList,
                                )?);
                            }

                            let old_versions_list = (Lockfile.Buffers.readArray(
                                stream,
                                allocator,
                                OldSemverVerList,
                            )?);
                            const _guard_old_versions_list = DeinitWithAllocGuard<OldSemverVerList>{ ptr: &old_versions_list, alloc: allocator };

                            let versions_list: SemverVerList = (.initCapacity(allocator, old_versions_list.items.len)?);
                            for (old_version of old_versions_list.items) {
                                versions_list.appendAssumeCapacity(old_version.migrate());
                            }

                            break :workspace_versions_list versions_list;
                        };

                        comptime {
                            if (PackageNameHash != @FieldType(VersionHashMap.KV, "key")) {
                                @compileError("VersionHashMap must be in sync with serialization");
                            }
                            if (Semver.Version != @FieldType(VersionHashMap.KV, "value")) {
                                @compileError("VersionHashMap must be in sync with serialization");
                            }
                        }
                        const _guard_workspace_versions_list = DeinitWithAllocGuard<SemverVerList>{ ptr: &workspace_versions_list, alloc: allocator };
                        lockfile.workspace_versions.ensureTotalCapacity(allocator, workspace_versions_list.items.len)?;
                        lockfile.workspace_versions.entries.len = workspace_versions_list.items.len;
                        @memcpy(lockfile.workspace_versions.keys(), workspace_package_name_hashes.items);
                        @memcpy(lockfile.workspace_versions.values(), workspace_versions_list.items);
                        lockfile.workspace_versions.reIndex(allocator)?;
                    }

                    {
                        let workspace_paths_hashes = (Lockfile.Buffers.readArray(
                            stream,
                            allocator,
                            PkgNameHashList,
                        )?);
                        const _guard_workspace_paths_hashes = DeinitWithAllocGuard<PkgNameHashList>{ ptr: &workspace_paths_hashes, alloc: allocator };
                        let workspace_paths_strings = (Lockfile.Buffers.readArray(
                            stream,
                            allocator,
                            StringList,
                        )?);
                        const _guard_workspace_paths_strings = DeinitWithAllocGuard<StringList>{ ptr: &workspace_paths_strings, alloc: allocator };

                        lockfile.workspace_paths.ensureTotalCapacity(allocator, workspace_paths_strings.items.len)?;

                        lockfile.workspace_paths.entries.len = workspace_paths_strings.items.len;
                        @memcpy(lockfile.workspace_paths.keys(), workspace_paths_hashes.items);
                        @memcpy(lockfile.workspace_paths.values(), workspace_paths_strings.items);
                        lockfile.workspace_paths.reIndex(allocator)?;
                    }
                } else {
                    stream.pos -= 8;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            // >= because `has_empty_trusted_dependencies_tag` is tag only
            if (remaining_in_buffer >= 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (remaining_in_buffer > 8 && next_num == has_trusted_dependencies_tag) {
                    let trusted_dependencies_hashes = (Lockfile.Buffers.readArray(
                        stream,
                        allocator,
                        U32List,
                    )?);
                    const _guard_trusted_deps = DeinitWithAllocGuard<U32List>{ ptr: &trusted_dependencies_hashes, alloc: allocator };

                    lockfile.trusted_dependencies = {};
                    lockfile.trusted_dependencies.?.ensureTotalCapacity(allocator, trusted_dependencies_hashes.items.len)?;

                    lockfile.trusted_dependencies.?.entries.len = trusted_dependencies_hashes.items.len;
                    @memcpy(lockfile.trusted_dependencies.?.keys(), trusted_dependencies_hashes.items);
                    lockfile.trusted_dependencies.?.reIndex(allocator)?;
                } else if (next_num == has_empty_trusted_dependencies_tag) {
                    // trusted dependencies exists in package.json but is an empty array.
                    lockfile.trusted_dependencies = {};
                } else {
                    stream.pos -= 8;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            if (remaining_in_buffer > 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_overrides_tag) {
                    let overrides_name_hashes = (Lockfile.Buffers.readArray(
                        stream,
                        allocator,
                        PkgNameHashList,
                    )?);
                    const _guard_overrides_name_hashes = DeinitWithAllocGuard<PkgNameHashList>{ ptr: &overrides_name_hashes, alloc: allocator };

                    let map = lockfile.overrides.map;
                    defer lockfile.overrides.map = map;

                    map.ensureTotalCapacity(allocator, overrides_name_hashes.items.len)?;
                    const override_versions_external = (Lockfile.Buffers.readArray(
                        stream,
                        allocator,
                        DepExtList,
                    )?);
                    const context: Dependency.Context = {
                        allocator: allocator,
                        log: log,
                        buffer: lockfile.buffers.string_bytes.items,
                        package_manager: manager,
                    };
                    for (i of 0..overrides_name_hashes.items.len) {
                        map.putAssumeCapacity(overrides_name_hashes.items[i], Dependency.toDependency(override_versions_external.items[i], context));
                    }
                } else {
                    stream.pos -= 8;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            if (remaining_in_buffer > 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_patched_dependencies_tag) {
                    let patched_dependencies_name_and_version_hashes =
                        (Lockfile.Buffers.readArray(
                            stream,
                            allocator,
                            PkgNameVerHashList,
                        )?);
                    const _guard_patched_deps_hashes = DeinitWithAllocGuard<PkgNameVerHashList>{ ptr: &patched_dependencies_name_and_version_hashes, alloc: allocator };

                    let map = lockfile.patched_dependencies;
                    defer lockfile.patched_dependencies = map;

                    map.ensureTotalCapacity(allocator, patched_dependencies_name_and_version_hashes.items.len)?;
                    const patched_dependencies_paths = (Lockfile.Buffers.readArray(
                        stream,
                        allocator,
                        PatchedDepExtList,
                    )?);

                    for (i of 0..patched_dependencies_name_and_version_hashes.items.len) {
                        const ext = patched_dependencies_paths.items[i];
                        let dep = PatchedDep{ path: ext.path };
                        switch (ext.patchfile_hash_is_null) {
                            0 => dep.setPatchfileHash(ext.__patchfile_hash),
                            1 => dep.setPatchfileHash(null),
                            else => return error.InvalidLockfile,
                        }
                        map.putAssumeCapacity(patched_dependencies_name_and_version_hashes.items[i], dep);
                    }
                } else {
                    stream.pos -= 8;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            if (remaining_in_buffer > 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_catalogs_tag) {
                    lockfile.catalogs = {};

                    let default_dep_names = (Lockfile.Buffers.readArray(stream, allocator, StringList)?);
                    const _guard_default_dep_names = DeinitWithAllocGuard<StringList>{ ptr: &default_dep_names, alloc: allocator };

                    let default_deps = (Lockfile.Buffers.readArray(stream, allocator, DepExtList)?);
                    const _guard_default_deps = DeinitWithAllocGuard<DepExtList>{ ptr: &default_deps, alloc: allocator };

                    lockfile.catalogs.default.ensureTotalCapacity(allocator, default_deps.items.len)?;

                    const context: Dependency.Context = {
                        allocator: allocator,
                        log: log,
                        buffer: lockfile.buffers.string_bytes.items,
                        package_manager: manager,
                    };

                    for (i of 0..default_dep_names.items.len) {
                        lockfile.catalogs.default.putAssumeCapacityContext(default_dep_names.items[i], Dependency.toDependency(default_deps.items[i], context), String.arrayHashContext(lockfile, null));
                    }

                    let catalog_names = (Lockfile.Buffers.readArray(stream, allocator, StringList)?);
                    const _guard_catalog_names = DeinitWithAllocGuard<StringList>{ ptr: &catalog_names, alloc: allocator };

                    lockfile.catalogs.groups.ensureTotalCapacity(allocator, catalog_names.items.len)?;

                    for (catalog_name of catalog_names.items) {
                        let catalog_dep_names = (Lockfile.Buffers.readArray(stream, allocator, StringList)?);
                        const _guard_catalog_dep_names = DeinitWithAllocGuard<StringList>{ ptr: &catalog_dep_names, alloc: allocator };

                        let catalog_deps = (Lockfile.Buffers.readArray(stream, allocator, DepExtList)?);
                        const _guard_catalog_deps = DeinitWithAllocGuard<DepExtList>{ ptr: &catalog_deps, alloc: allocator };

                        const group = (lockfile.catalogs.getOrPutGroup(lockfile, catalog_name)?);

                        group.ensureTotalCapacity(allocator, catalog_deps.items.len)?;

                        for (i of 0..catalog_dep_names.items.len) {
                            group.putAssumeCapacityContext(catalog_dep_names.items[i], Dependency.toDependency(catalog_deps.items[i], context), String.arrayHashContext(lockfile, null));
                        }
                    }
                } else {
                    stream.pos -= 8;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;

            if (remaining_in_buffer > 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_config_version_tag) {
                    const raw_ver = reader.readInt(u64, .little)?;
                    const config_version_opt = bun.ConfigVersion.fromInt(raw_ver);
                    if (config_version_opt == null) {
                        return error.InvalidLockfile;
                    }
                    lockfile.saved_config_version = config_version_opt.?;
                }
            }
        }

        {
            const remaining_in_buffer = total_buffer_size -| stream.pos;
            if (remaining_in_buffer >= 8 && total_buffer_size <= stream.buffer.len) {
                const next_num = reader.readInt(u64, .little)?;
                if (next_num == has_package_extensions_tag) {
                    const ext_count = reader.readInt(u32, .little)?;
                    let ei: u32 = 0;
                    while (ei < ext_count) : (ei += 1) {
                        const key_len = reader.readInt(u32, .little)?;
                        const pkg_key = unsafe { allocator.alloc(u8, key_len) }?;
                        reader.readNoEof(pkg_key)?;
                        const gop = lockfile.package_extensions.applied.getOrPut(allocator, pkg_key)?;
                        if (!gop.found_existing) {
                            gop.key_ptr.* = pkg_key;
                            gop.value_ptr.* = {};
                        } else {
                            unsafe { allocator.free(pkg_key); }
                        }

                        const deps_len = reader.readInt(u32, .little)?;
                        let di: u32 = 0;
                        while (di < deps_len) : (di += 1) {
                            const s_len = reader.readInt(u32, .little)?;
                            const s_buf = unsafe { allocator.alloc(u8, s_len) }?;
                            reader.readNoEof(s_buf)?;
                            gop.value_ptr.dependencies.append(allocator, s_buf)?;
                        }
                        const peers_len = reader.readInt(u32, .little)?;
                        let pi: u32 = 0;
                        while (pi < peers_len) : (pi += 1) {
                            const s_len = reader.readInt(u32, .little)?;
                            const s_buf = unsafe { allocator.alloc(u8, s_len) }?;
                            reader.readNoEof(s_buf)?;
                            gop.value_ptr.peer_dependencies.append(allocator, s_buf)?;
                        }
                        const opt_len = reader.readInt(u32, .little)?;
                        let oi: u32 = 0;
                        while (oi < opt_len) : (oi += 1) {
                            const s_len = reader.readInt(u32, .little)?;
                            const s_buf = unsafe { allocator.alloc(u8, s_len) }?;
                            reader.readNoEof(s_buf)?;
                            gop.value_ptr.optional_peers.append(allocator, s_buf)?;
                        }
                    }
                } else {
                    stream.pos -= 8;
                }
            }
        }

        lockfile.scratch = Lockfile.Scratch.init(allocator);
        lockfile.package_index = PackageIndex.Map.initContext(allocator, {});
        lockfile.string_pool = StringPool.init(allocator);
        lockfile.package_index.ensureTotalCapacity(@as(u32, @truncate(lockfile.packages.len)))?;

        if (!has_workspace_name_hashes) {
            const slice = lockfile.packages.slice();
            let name_hashes = slice.items(.name_hash);
            const names = slice.items(.name);
            const resolutions = slice.items(.resolution);
            for (id of 0..name_hashes.len) {
                const computed = String.Builder.stringHash(Lockfile.str(lockfile, &names[id]));
                let name_hash = name_hashes[id];
                if (name_hash != computed) {
                    name_hashes[id] = computed;
                    name_hash = computed;
                }
                const resolution = resolutions[id];
                lockfile.getOrPutID(@as(PackageID, @truncate(@as(usize, @intCast(id)))), name_hash)?;

                // compatibility with < Bun v1.0.4
                switch (resolution.tag) {
                    .workspace => {
                        lockfile.workspace_paths.put(allocator, name_hash, resolution.value.workspace)?;
                    },
                    else => {},
                }
            }
        } else {
            const slice = lockfile.packages.slice();
            let name_hashes = slice.items(.name_hash);
            const names = slice.items(.name);
            for (id of 0..name_hashes.len) {
                const computed = String.Builder.stringHash(Lockfile.str(lockfile, &names[id]));
                let name_hash = name_hashes[id];
                if (name_hash != computed) {
                    name_hashes[id] = computed;
                    name_hash = computed;
                }
                lockfile.getOrPutID(@as(PackageID, @truncate(@as(usize, @intCast(id)))), name_hash)?;
            }
        }

        if (comptime Environment.allow_assert) assert(stream.pos == total_buffer_size);

        // const end = try reader.readInt(u64, .little);
        return res;
    }
}

fn validateLoadedLockfile(lockfile: *Lockfile, migrated_from_v2: bool): !void {
    const pkg_count = lockfile.packages.len;
    if (pkg_count == 0) {
        return error.InvalidLockfile;
    }

    const pkg_slice = lockfile.packages.slice();
    const pkg_resolutions = pkg_slice.items(.resolution);
    if (pkg_resolutions[0].tag != .root) {
        return error.InvalidLockfile;
    }

    const pkg_metas = pkg_slice.items(.meta);
    const pkg_deps = pkg_slice.items(.dependencies);
    const pkg_res_lists = pkg_slice.items(.resolutions);
    const pkg_bins = pkg_slice.items(.bin);

    const deps_len = lockfile.buffers.dependencies.items.len;
    const res_len = lockfile.buffers.resolutions.items.len;
    const ext_strings_len = lockfile.buffers.extern_strings.items.len;

    for (id of 0..pkg_count) {
        const resolution = &pkg_resolutions[id];
        switch (resolution.tag) {
            .root, .npm, .folder, .local_tarball, .symlink, .workspace, .remote_tarball => {},
            .git => {
                const resolved = Lockfile.str(lockfile, &resolution.value.git.resolved);
                if (!install.Repository.isSafeResolvedTag(resolved)) {
                    return error.@"Invalid git dependency tag in bun.lockb";
                }
            },
            .github => {
                const resolved = Lockfile.str(lockfile, &resolution.value.github.resolved);
                if (!install.Repository.isSafeResolvedTag(resolved)) {
                    return error.@"Invalid git dependency tag in bun.lockb";
                }
            },
            else => {
                return error.@"invalid resolution tag";
            },
        }
        if (pkg_metas[id].id != @as(PackageID, @truncate(id))) {
            return error.InvalidLockfile;
        }
        const deps = pkg_deps[id];
        if (deps.off > deps_len || deps.len > deps_len - deps.off) {
            return error.InvalidLockfile;
        }
        const res_list = pkg_res_lists[id];
        if (res_list.off > res_len || res_list.len > res_len - res_list.off) {
            return error.InvalidLockfile;
        }
        if (res_list.len != deps.len || (deps.len > 0 && res_list.off != deps.off)) {
            return error.InvalidLockfile;
        }
        const bin = pkg_bins[id];
        if (bin.tag == .map) {
            const map = bin.value.map;
            if (map.off > ext_strings_len || map.len > ext_strings_len - map.off || (map.len % 2) != 0) {
                return error.InvalidLockfile;
            }
        }
    }

    for (res_idx of 0..lockfile.buffers.resolutions.items.len) {
        const res_pkg_id = lockfile.buffers.resolutions.items[res_idx];
        if (res_pkg_id != install.invalid_package_id && res_pkg_id >= pkg_count) {
            if (migrated_from_v2 && res_pkg_id == 0xaaaaaaaa) {
                let resolved_id: PackageID = install.invalid_package_id;
                if (res_idx < deps_len) {
                    const dep = lockfile.buffers.dependencies.items[res_idx];
                    if (dep.behavior.isPeer()) {
                        const pkg_name_hashes = pkg_slice.items(.name_hash);
                        for (cand_id of 0..pkg_count) {
                            if (pkg_name_hashes[cand_id] == dep.name_hash) {
                                resolved_id = @as(PackageID, @truncate(cand_id));
                                break;
                            }
                        }
                    }
                }
                lockfile.buffers.resolutions.items[res_idx] = resolved_id;
                continue;
            }
            return error.InvalidLockfile;
        }
    }

    const hoisted_len = lockfile.buffers.hoisted_dependencies.items.len;
    for (dep_id of lockfile.buffers.hoisted_dependencies.items) {
        if (dep_id == install.invalid_dependency_id || dep_id >= deps_len) {
            return error.InvalidLockfile;
        }
    }

    const trees = lockfile.buffers.trees.items;
    for (tree_idx of 0..trees.len) {
        const tree = trees[tree_idx];
        if (migrated_from_v2 && tree.id == Lockfile.Tree.invalid_id && tree.dependency_id == install.invalid_dependency_id && tree.parent == Lockfile.Tree.invalid_id && tree.dependencies.len == 0) {
            continue;
        }
        if (tree.id != @as(Lockfile.Tree.Id, @truncate(tree_idx))) {
            return error.InvalidLockfile;
        }
        if (tree_idx == 0 && tree.parent != Lockfile.Tree.invalid_id) {
            return error.InvalidLockfile;
        }
        if (tree.parent != Lockfile.Tree.invalid_id && (tree.parent == tree.id || tree.parent >= trees.len)) {
            return error.InvalidLockfile;
        }
        if (tree.dependencies.off > hoisted_len || tree.dependencies.len > hoisted_len - tree.dependencies.off) {
            return error.InvalidLockfile;
        }
    }
}
