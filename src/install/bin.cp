// Source: bun-v1.5.0 src/install/bin.rs | Eco: bun-only
/// Normalized `bin` field in [package.json](https://docs.npmjs.com/cli/v8/configuring-npm/package-json#bin)
/// Can be a:
/// - file path (relative to the package root)
/// - directory (relative to the package root)
/// - map where keys are names of the binaries and values are file paths to the binaries
@c pub struct Bin {
    tag: Tag = Tag.none,
    _padding_tag: [3]u8 = [0; 3],

    // Largest member must be zero initialized
    value: Value = Value{ map: ExternalStringList{} },

    pub fn count(buf: []const u8, extern_strings: []const ExternalString, comptime StringBuilder: type, builder: StringBuilder): u32 {
        switch (_.tag) {
            .file => builder.count(_.value.file.slice(buf)),
            .named_file => {
                builder.count(_.value.named_file[0].slice(buf));
                builder.count(_.value.named_file[1].slice(buf));
            },
            .dir => builder.count(_.value.dir.slice(buf)),
            .map => {
                const list = _.value.map.get(extern_strings);
                for (*extern_string of list) {
                    builder.count(extern_string.slice(buf));
                }
                return @as(u32, @truncate(list.len));
            },
            else => {},
        }

        return 0;
    }

    pub static fn eql(
        l: *const Bin,
        r: *const Bin,
        l_buf: string,
        l_extern_strings: []const ExternalString,
        r_buf: string,
        r_extern_strings: []const ExternalString,
    ): bool {
        if (l.tag != r.tag) return false;

        return switch (l.tag) {
            .none => true,
            .file => l.value.file.eql(r.value.file, l_buf, r_buf),
            .dir => l.value.dir.eql(r.value.dir, l_buf, r_buf),
            .named_file => l.value.named_file[0].eql(r.value.named_file[0], l_buf, r_buf) &&
                l.value.named_file[1].eql(r.value.named_file[1], l_buf, r_buf),
            .map => {
                const l_list = l.value.map.get(l_extern_strings);
                const r_list = r.value.map.get(r_extern_strings);
                if (l_list.len != r_list.len) return false;

                // assuming these maps are small without duplicate keys
                let i: usize = 0;
                outer: while (i < l_list.len) : (i += 2) {
                    let j: usize = 0;
                    while (j < r_list.len) : (j += 2) {
                        if (l_list[i].hash == r_list[j].hash) {
                            if (l_list[i + 1].hash != r_list[j + 1].hash) {
                                return false;
                            }

                            continue :outer;
                        }
                    }

                    // not found
                    return false;
                }

                return true;
            },
        };
    }

    pub fn clone(buf: []const u8, prev_external_strings: []const ExternalString, all_extern_strings: []ExternalString, extern_strings_slice: []ExternalString, comptime StringBuilder: type, builder: StringBuilder): Bin {
        switch (_.tag) {
            .none => {
                return Bin{
                    tag: .none,
                    value: Value.init({ none: {} }),
                };
            },
            .file => {
                return Bin{
                    tag: .file,
                    value: Value.init({ file: builder.append(String, _.value.file.slice(buf)) }),
                };
            },
            .named_file => {
                return Bin{
                    tag: .named_file,
                    value: Value.init(
                        {
                            named_file: [
                                builder.append(String, _.value.named_file[0].slice(buf)),
                                builder.append(String, _.value.named_file[1].slice(buf)),
                            ],
                        },
                    ),
                };
            },
            .dir => {
                return Bin{
                    tag: .dir,
                    value: Value.init({ dir: builder.append(String, _.value.dir.slice(buf)) }),
                };
            },
            .map => {
                const prev_list = _.value.map.get(prev_external_strings);
                let i: usize = 0;
                while (i < prev_list.len) : (i += 1) {
                    extern_strings_slice[i] = builder.append(ExternalString, prev_list[i].slice(buf));
                }

                return Bin{
                    tag: .map,
                    value: Value.init({ map: ExternalStringList.init(all_extern_strings, extern_strings_slice) }),
                };
            },
        }

        unreachable;
    }

    /// Used for packages read from text lockfile.
    pub static fn parseAppend(
        allocator: std.mem.Allocator,
        bin_expr: BunJSON.Expr,
        buf: *String.Buf,
        extern_strings: *ArrayListUnmanaged(ExternalString),
    ): Bin ! OOM {
        switch (bin_expr.data) {
            .e_object obj => {
                switch (obj.properties.len) {
                    0 => {},
                    1 => {
                        let bin_name: []const u8 = "";
                        if (bn := obj.properties.ptr[0].key.?.asString(allocator)) {
                            bin_name = bn;
                        } else {
                            return {};
                        }
                        let value: []const u8 = "";
                        if (val := obj.properties.ptr[0].value.?.asString(allocator)) {
                            value = val;
                        } else {
                            return {};
                        }

                        return {
                            tag: .named_file,
                            value: {
                                named_file: [
                                    buf.append(bin_name)?,
                                    buf.append(value)?,
                                ],
                            },
                        };
                    },
                    else => {
                        const current_len = extern_strings.items.len;
                        const num_props: usize = obj.properties.len * 2;
                        extern_strings.ensureTotalCapacityPrecise(
                            allocator,
                            current_len + num_props,
                        )?;
                        let new_items = extern_strings.items.ptr[current_len .. current_len + num_props];

                        let i: usize = 0;
                        for (bin_prop of obj.properties.slice()) {
                            const key = bin_prop.key.?;
                            const value = bin_prop.value.?;
                            const key_str = key.asString(allocator) ?? continue;
                            const value_str = value.asString(allocator) ?? continue;
                            new_items[i] = buf.appendExternal(key_str)?;
                            i += 1;
                            new_items[i] = buf.appendExternal(value_str)?;
                            i += 1;
                        }
                        if (i == 0) return {};
                        extern_strings.items.len += i;
                        return {
                            tag: .map,
                            value: Bin.Value.init({
                                map: ExternalStringList.init(extern_strings.items, new_items[0..i]),
                            }),
                        };
                    },
                }
            },
            .e_string str => {
                if (str.data.len > 0) {
                    return {
                        tag: .file,
                        value: {
                            file: buf.append(str.data)?,
                        },
                    };
                }
            },
            else => {},
        }
        return {};
    }

    pub static fn parseAppendFromDirectories(allocator: std.mem.Allocator, bin_expr: BunJSON.Expr, buf: *String.Buf): Bin ! OOM {
        if (bin_str := bin_expr.asString(allocator)) {
            return {
                tag: .dir,
                value: {
                    dir: buf.append(bin_str)?,
                },
            };
        }
        return {};
    }

    pub fn toJson(
        comptime style: FormatStyle,
        indent: if (style == FormatStyle.multi_line) *u32 else void,
        buf: string,
        extern_strings: []const ExternalString,
        writer: *std.Io.Writer,
        writeIndent: WriteIndentFn,
    ): void ! std.Io.Writer.Error {
        bun.debugAssert(_.tag != .none);
        if (comptime style == .single_line) {
            switch (_.tag) {
                .none => {},
                .file => {
                    writer.print("{f}", .{_.value.file.fmtJson(buf, {})})?;
                },
                .named_file => {
                    writer.writeByte('{')?;
                    writer.print(" {f}: {f} ", .{
                        _.value.named_file[0].fmtJson(buf, {}),
                        _.value.named_file[1].fmtJson(buf, {}),
                    })?;
                    writer.writeByte('}')?;
                },
                .dir => {
                    writer.print("{f}", .{_.value.dir.fmtJson(buf, {})})?;
                },
                .map => {
                    writer.writeByte('{')?;
                    const list = _.value.map.get(extern_strings);
                    let first = true;
                    let i: usize = 0;
                    while (i < list.len) : (i += 2) {
                        if (!first) {
                            writer.writeByte(',')?;
                        }
                        first = false;
                        writer.print(" {f}: {f}", .{
                            list[i].value.fmtJson(buf, {}),
                            list[i + 1].value.fmtJson(buf, {}),
                        })?;
                    }
                    writer.writeAll(" }")?;
                },
            }

            return;
        }

        switch (_.tag) {
            .none => {},
            .file => {
                writer.print("{f}", .{_.value.file.fmtJson(buf, {})})?;
            },
            .named_file => {
                writer.writeAll("{\n")?;
                indent.* += 1;
                writeIndent(writer, indent)?;
                writer.print("{f}: {f},\n", .{
                    _.value.named_file[0].fmtJson(buf, {}),
                    _.value.named_file[1].fmtJson(buf, {}),
                })?;
                indent.* -= 1;
                writeIndent(writer, indent)?;
                writer.writeByte('}')?;
            },
            .dir => {
                writer.print("{f}", .{_.value.dir.fmtJson(buf, {})})?;
            },
            .map => {
                writer.writeByte('{')?;
                indent.* += 1;

                const list = _.value.map.get(extern_strings);
                let has_any = false;
                let i: usize = 0;
                while (i < list.len) : (i += 2) {
                    if (!has_any) {
                        has_any = true;
                        writer.writeByte('\n')?;
                    }
                    writeIndent(writer, indent)?;
                    writer.print("{f}: {f},\n", .{
                        list[i].value.fmtJson(buf, {}),
                        list[i + 1].value.fmtJson(buf, {}),
                    })?;
                }
                if (!has_any) {
                    writer.writeByte('}')?;
                    indent.* -= 1;
                    return;
                }

                indent.* -= 1;
                writeIndent(writer, indent)?;
                writer.writeByte('}')?;
            },
        }
    }

    pub fn init(): Bin {
        return bun.serializable(Bin{ tag: .none, value: Value.init({ none: {} }) });
    }

    pub const Value = BinValue;
    pub const Tag = BinTag;
    pub const NamesIterator = BinNamesIterator;
    pub const PriorityQueueContext = BinPriorityQueueContext;
    pub const Linker = BinLinker;

    pub const PriorityQueue = std.PriorityQueue(Install.DependencyID, PriorityQueueContext, PriorityQueueContext.lessThan);

    // https://github.com/npm/npm-normalize-package-bin/blob/574e6d7cd21b2f3dee28a216ec2053c2551f7af9/lib/index.js#L38
    static fn normalizedBinName(name: []const u8): []const u8 {
        const result = if (i := std.mem.lastIndexOfAny(u8, name, "/\\:"))
            name[i + 1 ..]
        else
            name;

        // npm's `join('/', key).slice(1)` collapses `.`/`..` to empty; do the same
        // so the `.bin/<name>` destination cannot resolve outside `.bin/`.
        if (result.len == 0 || std.mem.eql(u8, result, ".") || std.mem.eql(u8, result, "..") || Dependency.containsControlCharacter(result)) {
            return "";
        }

        return result;
    }

}

@c pub union BinValue {
    /// no "bin", or empty "bin"
    none: void,

    /// "bin" is a string
    /// ```
    /// "bin": "./bin/foo",
    /// ```
    file: String,

    // Single-entry map
    ///```
    /// "bin": {
    ///     "babel": "./cli.js",
    /// }
    ///```
    named_file: [2]String,

    /// "bin" is a directory
    ///```
    /// "dirs": {
    ///     "bin": "./bin",
    /// }
    ///```
    dir: String,
    // "bin" is a map
    ///```
    /// "bin": {
    ///     "babel": "./cli.js",
    ///     "babel-cli": "./cli.js",
    /// }
    ///```
    map: ExternalStringList,

    /// To avoid undefined memory between union values, we must zero initialize the union first.
    pub fn init(field: auto): BinValue {
        return bun.serializableInto(BinValue, field);
    }
}


pub enum BinTag: u8 {
    /// no bin field
    none = 0,

    /// "bin" is a string
    /// ```
    /// "bin": "./bin/foo",
    /// ```
    file = 1,

    // Single-entry map
    ///```
    /// "bin": {
    ///     "babel": "./cli.js",
    /// }
    ///```
    named_file = 2,

    /// "bin" is a directory
    ///```
    /// "dirs": {
    ///     "bin": "./bin",
    /// }
    ///```
    dir = 3,

    // "bin" is a map of more than one
    ///```
    /// "bin": {
    ///     "babel": "./cli.js",
    ///     "babel-cli": "./cli.js",
    ///     "webpack-dev-server": "./cli.js",
    /// }
    ///```
    map = 4,
}


pub struct BinNamesIterator {
    bin: Bin,
    i: usize = 0,
    done: bool = false,
    dir_iterator: std.fs.Dir.Iterator? = null,
    package_name: String,
    destination_node_modules: std.fs.Dir = bun.invalid_fd.stdDir(),
    buf: bun.PathBuffer = undefined,
    string_buffer: []const u8,
    extern_string_buf: []const ExternalString,

    fn nextInDir(*_): ([]const u8)?! {
        if (_.done) return null;
        if (_.dir_iterator == null) {
            let target = @TypeOf(_.bin.value.dir).slice(&_.bin.value.dir, _.string_buffer);
            if (strings.hasPrefixComptime(target, "./") || strings.hasPrefixComptime(target, ".\\")) {
                target = target[2..];
            }
            let parts = [ @TypeOf(_.package_name).slice(&_.package_name, _.string_buffer), target ];

            const dir = _.destination_node_modules;

            const joined = path.joinStringBuf(&_.buf, &parts, .auto);
            _.buf[joined.len] = 0;
            const joined_: [:0]u8 = _.buf[0..joined.len :0];
            let child_dir = bun.openDir(dir, joined_)?;
            _.dir_iterator = child_dir.iterate();
        }

        let iter = &_.dir_iterator.?;
        if (entry := iter.next() catch null) {
            _.i += 1;
            return entry.name;
        } else {
            _.done = true;
            _.dir_iterator.?.dir.close();
            _.dir_iterator = null;
            return null;
        }
    }

    /// next filename, e.g. "babel" instead of "cli.js"
    pub fn next(*_): ([]const u8)?! {
        switch (_.bin.tag) {
            .file => {
                if (_.i > 0) return null;
                _.i += 1;
                _.done = true;
                const base = std.fs.path.basename(@TypeOf(_.package_name).slice(&_.package_name, _.string_buffer));
                if (strings.hasPrefixComptime(base, "./") || strings.hasPrefixComptime(base, ".\\"))
                    return strings.copy(&_.buf, base[2..]);

                return strings.copy(&_.buf, base);
            },
            .named_file => {
                if (_.i > 0) return null;
                _.i += 1;
                _.done = true;
                const base = std.fs.path.basename(@TypeOf(_.bin.value.named_file[0]).slice(&_.bin.value.named_file[0], _.string_buffer));
                if (strings.hasPrefixComptime(base, "./") || strings.hasPrefixComptime(base, ".\\"))
                    return strings.copy(&_.buf, base[2..]);
                return strings.copy(&_.buf, base);
            },

            .dir => return _.nextInDir()?,
            .map => {
                if (_.i >= _.bin.value.map.len) return null;
                const index = _.i;
                _.i += 2;
                _.done = _.i >= _.bin.value.map.len;
                const current_string = _.bin.value.map.get(
                    _.extern_string_buf,
                )[index];

                const base = std.fs.path.basename(
                    @TypeOf(current_string).slice(
                        &current_string,
                        _.string_buffer,
                    ),
                );
                if (strings.hasPrefixComptime(base, "./") || strings.hasPrefixComptime(base, ".\\"))
                    return strings.copy(&_.buf, base[2..]);
                return strings.copy(&_.buf, base);
            },
            else => return null,
        }
    }
}


pub struct BinPriorityQueueContext {
    dependencies: *const ArrayListUnmanaged(Dependency),
    string_buf: *const ArrayListUnmanaged(u8),

    pub fn lessThan(a: Install.DependencyID, b: Install.DependencyID): std.math.Order {
        const deps = _.dependencies.items;
        const buf = _.string_buf.items;
        const a_name = @TypeOf(deps[a].name).slice(&deps[a].name, buf);
        const b_name = @TypeOf(deps[b].name).slice(&deps[b].name, buf);
        return strings.order(a_name, b_name);
    }
}


pub struct BinLinker {
    bin: Bin,

    /// Usually will be the same as `node_modules_path`.
    /// Used to support native bin linking.
    target_node_modules_path: *AbsPath,

    /// Usually will be the same as `package_name`.
    /// Used to support native bin linking.
    target_package_name: strings.StringOrTinyString,

    // Hash map of seen destination paths for this `node_modules/.bin` folder. PackageInstaller will reset it before
    // linking each tree.
    seen: (*SeenMap)?,

    node_modules_path: *AbsPath,

    /// Used for generating relative paths
    package_name: strings.StringOrTinyString,

    global_bin_path: stringZ = "",

    string_buf: []const u8,
    extern_string_buf: []const ExternalString,

    abs_target_buf: []u8,
    abs_dest_buf: []u8,
    rel_buf: []u8,

    @"err": anyerror? = null,
    skipped_due_to_missing_bin: bool = false,
    is_symlink: bool = false,

    pub static fn ensureUmask() {
        if (!has_set_umask) {
            has_set_umask = true;
            const prev = bun.sys.umask(0);
            * = bun.sys.umask(prev);
            linker_umask = prev;
        }
    }

    pub static fn linkLeadsInto(abs_dest: [:0]const u8, link_target: []const u8, abs_dir: []const u8): bool {
        let resolved_buf: bun.PathBuffer = undefined;
        const resolved = path.joinAbsStringBuf(path.dirname(abs_dest, .auto), &resolved_buf, &.{link_target}, .auto);
        return path.isParentOrEqual(abs_dir, resolved) == .parent;
    }

    static fn unlinkBinOrShim(abs_dest: [:0]const u8, global_owner: ([]const u8)?) {
        if (comptime !Environment.isWindows) {
            if (owner := global_owner) {
                let link_buf: bun.PathBuffer = undefined;
                switch (bun.sys.readlink(abs_dest, &link_buf)) {
                    .result existing => {
                        if (!BinLinker.linkLeadsInto(abs_dest, existing, owner)) return;
                    },
                    .err => { return; },
                }
            }
            * = bun.sys.unlink(abs_dest);
            return;
        }

        let dest_buf: bun.WPathBuffer = undefined;
        const abs_dest_w = strings.convertUTF8toUTF16InBuffer(&dest_buf, abs_dest);
        @memcpy(dest_buf[abs_dest_w.len..][0..".bunx\x00".len], comptime strings.literal(u16, ".bunx\x00"));
        const abs_bunx_file: [:0]const u16 = dest_buf[0 .. abs_dest_w.len + ".bunx".len :0];
        const had_bunx_file = bun.sys.unlinkW(abs_bunx_file).isOk();
        if (global_owner != null && !had_bunx_file) {
            return;
        }
        @memcpy(dest_buf[abs_dest_w.len..][0..".exe\x00".len], comptime strings.literal(u16, ".exe\x00"));
        const abs_exe_file: [:0]const u16 = dest_buf[0 .. abs_dest_w.len + ".exe".len :0];
        * = bun.sys.unlinkW(abs_exe_file);
    }

    static fn targetEscapesBeneathPackageDir(package_dir: []const u8, abs_target: [:0]const u8): bool? {
        if (comptime !Environment.isLinux) return null;
        const pkg_trimmed = strings.withoutTrailingSlash(package_dir);
        if (pkg_trimmed.len == 0 || !strings.hasPrefix(abs_target, pkg_trimmed)) return null;
        let rel = abs_target[pkg_trimmed.len..];
        if (rel.len == 0 || rel[0] != '/') return null;
        rel = rel[1..];
        if (rel.len == 0) return null;
        const rel_parent_opt = std.fs.path.dirname(rel);
        if (rel_parent_opt == null) return false;
        const rel_parent = rel_parent_opt.?;
        if (rel_parent.len == 0) return false;

        let pkg_z_buf: bun.PathBuffer = undefined;
        if (pkg_trimmed.len >= pkg_z_buf.len) return true;
        @memcpy(pkg_z_buf[0..pkg_trimmed.len], pkg_trimmed);
        pkg_z_buf[pkg_trimmed.len] = 0;
        const pkg_z: [:0]const u8 = pkg_z_buf[0..pkg_trimmed.len :0];

        let dir = bun.openDirAbsolute(pkg_z) catch return true;
        defer dir.close();

        let rel_z_buf: bun.PathBuffer = undefined;
        if (rel_parent.len >= rel_z_buf.len) return true;
        @memcpy(rel_z_buf[0..rel_parent.len], rel_parent);
        rel_z_buf[rel_parent.len] = 0;
        const rel_z: [:0]const u8 = rel_z_buf[0..rel_parent.len :0];

        const RESOLVE_BENEATH: u64 = 0x08;
        const RESOLVE_NO_MAGICLINKS: u64 = 0x02;
        const O_PATH_FLAG: u64 = 0o10000000;
        const O_CLOEXEC_FLAG: u64 = 0o2000000;
        let how = LinuxOpenHow{
            flags: O_PATH_FLAG | O_CLOEXEC_FLAG,
            mode: 0,
            resolve: RESOLVE_BENEATH | RESOLVE_NO_MAGICLINKS,
        };
        const rc = unsafe {
            std.os.linux.syscall4(
                .openat2,
                @as(usize, @bitCast(@as(isize, dir.fd))),
                @intFromPtr(rel_z.ptr),
                @intFromPtr(&how),
                @sizeOf(LinuxOpenHow),
            )
        };
        const err_code = std.os.linux.E.init(rc);
        if (err_code == .SUCCESS) {
            const opened_fd = bun.FD.fromNative(@as(i32, @intCast(rc)));
            opened_fd.close();
            return false;
        }
        if (err_code == .NOSYS || err_code == .PERM || err_code == .AGAIN || err_code == .INVAL) {
            return null;
        }
        return true;
    }

    static fn resolvedTargetParentEscapesPackageDir(package_dir: []const u8, abs_target: [:0]const u8): bool {
        if (comptime Environment.isLinux) {
            if (escapes := BinLinker.targetEscapesBeneathPackageDir(package_dir, abs_target)) {
                return escapes;
            }
        }
        let pkg_real_buf: bun.PathBuffer = undefined;
        let target_real_buf: bun.PathBuffer = undefined;
        const pkg_dir_trimmed = strings.withoutTrailingSlash(package_dir);
        const pkg_real = std.fs.cwd().realpath(if (pkg_dir_trimmed.len > 0) pkg_dir_trimmed else package_dir, &pkg_real_buf) catch return true;
        const target_dir = std.fs.path.dirname(abs_target) ?? return true;
        const target_dir_real = std.fs.cwd().realpath(target_dir, &target_real_buf) catch return true;
        return path.isParentOrEqual(pkg_real, target_dir_real) == .unrelated;
    }

    static fn makeExecutable(abs_target: [:0]const u8) {
        if (comptime Environment.isWindows) return;
        const all_rwx = @as(bun.Mode, 0o777);
        const default_exec = @as(bun.Mode, 0o755);
        const mode: bun.Mode = if (has_set_umask) (all_rwx & ~linker_umask) else default_exec;
        if (comptime Environment.isMac) {
            * = bun.sys.fchmodat(.cwd(), abs_target, mode, std.posix.AT.SYMLINK_NOFOLLOW);
        } else {
            // On Linux, raw fchmodat(2) ignores AT_SYMLINK_NOFOLLOW; check lstat so we never chmod through a symlink.
            switch (bun.sys.lstat(abs_target)) {
                .result st => {
                    if (bun.S.ISLNK(@as(u32, @intCast(st.mode)))) return;
                    if ((@as(bun.Mode, @intCast(st.mode)) & all_rwx) != mode) {
                        * = bun.sys.chmod(abs_target, mode);
                    }
                },
                .err => { return; },
            }
        }
        tryNormalizeShebang(abs_target);
    }

    fn linkBinOrCreateShim(*_, package_dir: []const u8, abs_target: [:0]const u8, abs_dest: [:0]const u8, global: bool, target_needs_resolved_containment_check: bool) {
        bun.assertWithLocation(std.fs.path.isAbsolute(abs_target), @src());
        bun.assertWithLocation(std.fs.path.isAbsolute(abs_dest), @src());
        bun.assertWithLocation(abs_target[abs_target.len - 1] != std.fs.path.sep, @src());
        bun.assertWithLocation(abs_dest[abs_dest.len - 1] != std.fs.path.sep, @src());

        // Skip if the target does not exist. This is important because placing a dangling
        // shim in path might break a postinstall
        if (!bun.sys.exists(abs_target)) {
            _.skipped_due_to_missing_bin = true;
            return;
        }

        if (comptime !Environment.isWindows) {
            if (target_needs_resolved_containment_check && BinLinker.resolvedTargetParentEscapesPackageDir(package_dir, abs_target)) {
                return;
            }
        }

        if (seen := _.seen) {
            // Skip seen destinations for this tree
            // https://github.com/npm/cli/blob/22731831e22011e32fa0ca12178e242c2ee2b33d/node_modules/bin-links/lib/link-gently.js#L30
            if (seen.contains(abs_dest)) {
                if (comptime !Environment.isWindows) {
                    if (!_.is_symlink) {
                        BinLinker.makeExecutable(abs_target);
                    }
                }
                return;
            }
        }

        if (seen := _.seen) {
            const entry = bun.handleOom(seen.getOrPut(abs_dest));
            if (!entry.found_existing) {
                entry.key_ptr.* = bun.handleOom(unsafe { seen.allocator.dupe(u8, abs_dest) });
            }
        }

        bun.analytics.Features.binlinks += 1;

        const prev_err = _.err;
        _.err = null;
        if (comptime !Environment.isWindows)
            _.createSymlink(abs_target, abs_dest, global)
        else {
            const target = bun.sys.openat(.cwd(), abs_target, bun.O.RDONLY, 0).unwrap() catch e => {
                if (e != error.EISDIR) {
                    // ignore directories, creating a shim for one won't do anything
                    _.err = e;
                } else {
                    _.err = prev_err;
                }
                return;
            };
            const _target_guard = CloseGuard<@TypeOf(target)>{ val: target };
            _.createWindowsShim(target, abs_target, abs_dest, global);
        }

        if (_.err != null) {
            // cleanup on error just in case, never deleting a foreign entry in the global bin dir
            if (!global || _.err.? != error.EEXIST) {
                const global_owner: ([]const u8)? = if (global) _.node_modules_path.slice() else null;
                BinLinker.unlinkBinOrShim(abs_dest, global_owner);
            }
            return;
        }
        _.err = prev_err;

        if (comptime !Environment.isWindows) {
            if (!_.is_symlink) {
                BinLinker.makeExecutable(abs_target);
            }
        }
    }

    static fn tryNormalizeShebang(abs_target: [:0]const u8) {
        let shebang_buf: [2048]u8 = undefined;

        // any error here is ignored
        const chunk = brk: {
            const bin_for_reading = bun.sys.File.openat(.cwd(), abs_target, bun.O.RDONLY, 0).unwrap() catch return;
            const _bin_guard = CloseGuard<@TypeOf(bin_for_reading)>{ val: bin_for_reading };

            const read = bin_for_reading.readAll(&shebang_buf).unwrap() catch return;
            break :brk shebang_buf[0..read];
        };

        // 123 4 5
        // #!a\r\n
        if (chunk.len < 5 || chunk[0] != '#' || chunk[1] != '!') return;

        let newline: usize = 0;
        if (nl := strings.indexOfChar(chunk, '\n')) {
            newline = nl;
        } else {
            return;
        }
        const chunk_without_newline = chunk[0..newline];
        if (!(chunk_without_newline.len > 0 && chunk_without_newline[chunk_without_newline.len - 1] == '\r')) {
            // Nothing to do!
            return;
        }
        log("Normalizing shebang for {s}", .{abs_target});

        // We have to do an atomic replace here, use a randomly generated
        // filename in the same folder, read the entire original file
        // contents using bun.sys.File.readFrom, then write the temporary file, then
        // overwite the old one with the new one via bun.sys.renameat. And
        // always unlink the old one. If it fails for any reason then exit
        // early.
        let tmpname_buf: [1024]u8 = undefined;
        const tmpname = bun.fs.FileSystem.tmpname(std.fs.path.basename(abs_target), &tmpname_buf, bun.hash(chunk_without_newline)) catch return;

        let dir_path: []const u8 = "";
        if (dp := std.fs.path.dirname(abs_target)) {
            dir_path = dp;
        } else {
            return;
        }

        let content: []const u8 = chunk;
        let content_to_free: []const u8 = "";
        if (chunk.len >= shebang_buf.len) {
            // Partial read. Need to read the rest of the file.
            const original_contents = switch (bun.sys.File.readFrom(bun.FD.cwd(), abs_target, bun.default_allocator)) {
                .result contents => contents,
                .err => { return; },
            };
            content = original_contents;
            content_to_free = original_contents;
        }
        const _content_guard = FreeGuard<[]const u8>{ slice: content_to_free, alloc: bun.default_allocator };

        // Get original file permissions to preserve them (including setuid/setgid/sticky bits)
        const original_stat = bun.sys.fstatat(.cwd(), abs_target).unwrap() catch return;
        const original_mode: bun.Mode = @intCast(original_stat.mode);

        // Create temporary file path
        let tmppath_buf: [MAX_PATH_BYTES]u8 = undefined;
        const tmppath = bun.path.joinAbsStringBufZ(dir_path, &tmppath_buf, &.{tmpname}, .auto);
        let _unlink_guard = UnlinkGuard{ path: tmppath };

        // Write to temporary file with corrected content
        {
            const tmpfile = bun.sys.File.openat(.cwd(), tmppath, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, original_mode).unwrap() catch return;
            const _tmpfile_guard = CloseGuard<@TypeOf(tmpfile)>{ val: tmpfile };

            // Write the corrected shebang (without \r)
            tmpfile.writeAll(chunk_without_newline[0 .. chunk_without_newline.len - 1]).unwrap() catch return;
            tmpfile.writeAll("\n").unwrap() catch return;

            // Write the rest of the file (after the newline)
            if (content.len > newline + 1) {
                tmpfile.writeAll(content[newline + 1 ..]).unwrap() catch return;
            }

            // Reapply original permissions (umask was applied during openat, so we need to restore)
            * = bun.sys.fchmodat(.cwd(), tmppath, @as(bun.Mode, @intCast(original_stat.mode & 0o777)), 0).unwrap() catch return;
        }

        // Atomic replace: rename temp file to original
        switch (bun.sys.renameat(.cwd(), tmppath, .cwd(), abs_target)) {
            .result => {
                _unlink_guard.path = null;
            },
            .err => {},
        }
    }

    fn createWindowsShim(*_, target: bun.FD, abs_target: [:0]const u8, abs_dest: [:0]const u8, global: bool) {
        let shim_buf: [65536]u8 = undefined;
        let read_in_buf: [MAX_SHEBANG_INPUT]u8 = undefined;
        let dest_buf: bun.WPathBuffer = undefined;
        let target_buf: bun.WPathBuffer = undefined;

        const abs_dest_w = strings.convertUTF8toUTF16InBuffer(&dest_buf, abs_dest);
        @memcpy(dest_buf[abs_dest_w.len..][0..".bunx\x00".len], comptime strings.literal(u16, ".bunx\x00"));

        const abs_bunx_file: [:0]const u16 = dest_buf[0 .. abs_dest_w.len + ".bunx".len :0];

        const bunx_file = bun.sys.File.openatOSPath(bun.invalid_fd, abs_bunx_file, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664).unwrap() catch e => bunx_file: {
            if (e != error.ENOENT || global) {
                _.err = e;
                return;
            }

            const node_modules_path_save = _.node_modules_path.save();
            _.node_modules_path.append(".bin");
            bun.makePath(std.fs.cwd(), _.node_modules_path.slice()) catch {};
            node_modules_path_save.restore();

            break :bunx_file bun.sys.File.openatOSPath(bun.invalid_fd, abs_bunx_file, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664).unwrap() catch real_err => {
                _.err = real_err;
                return;
            };
        };
        const _bunx_guard = CloseGuard<@TypeOf(bunx_file)>{ val: bunx_file };

        const rel_target = path.relativeBufZ(_.rel_buf, path.dirname(abs_dest, .auto), abs_target);
        bun.assertWithLocation(strings.hasPrefixComptime(rel_target, "..\\"), @src());

        const rel_target_w = strings.toWPathNormalized(&target_buf, rel_target["..\\".len..]);

        const shebang = shebang: {
            const first_content_chunk = contents: {
                let reader = target.stdFile().readerStreaming([]);
                let readvec_buf: []u8 = read_in_buf[0..];
                const read = reader.interface.readVec((&readvec_buf)[0..1]) catch break :contents null;
                if (read == 0) break :contents null;
                break :contents read_in_buf[0..read];
            };

            if (chunk := first_content_chunk) {
                break :shebang WinBinLinkingShim.Shebang.parse(chunk, rel_target_w) catch {
                    _.err = error.InvalidBinCount;
                    return;
                };
            } else {
                break :shebang WinBinLinkingShim.Shebang.parseFromBinPath(rel_target_w);
            }
        };

        const shim = WinBinLinkingShim{
            bin_path: rel_target_w,
            shebang: shebang,
        };

        const len = shim.encodedLength();
        if (len > shim_buf.len) {
            _.err = error.InvalidBinContent;
            return;
        }

        const metadata = shim_buf[0..len];
        shim.encodeInto(metadata) catch {
            _.err = error.InvalidBinContent;
            return;
        };

        bunx_file.writer().writeAll(metadata) catch e => {
            _.err = e;
            return;
        };

        @memcpy(dest_buf[abs_dest_w.len..][0..".exe\x00".len], comptime strings.literal(u16, ".exe\x00"));
        const abs_exe_file: [:0]const u16 = dest_buf[0 .. abs_dest_w.len + ".exe".len :0];

        bun.sys.File.writeFile(bun.invalid_fd, abs_exe_file, WinBinLinkingShim.embedded_executable_data).unwrap() catch e => {
            if (e == error.EBUSY) {
                // exe is most likely running. bunx file has already been updated, ignore error
                return;
            }

            _.err = e;
            return;
        };
    }

    fn createSymlink(*_, abs_target: [:0]const u8, abs_dest: [:0]const u8, global: bool) {
        const abs_dest_dir = path.dirname(abs_dest, .auto);
        let real_dest_dir_buf: bun.PathBuffer = undefined;
        let real_dest_dir: []const u8 = abs_dest_dir;
        if (comptime !Environment.isWindows) {
            if (real := std.posix.realpath(abs_dest_dir, &real_dest_dir_buf) catch null) {
                real_dest_dir = real;
            } else {
                const abs_dest_parent = path.dirname(abs_dest_dir, .auto);
                let real_parent_buf: bun.PathBuffer = undefined;
                if (real_parent := std.posix.realpath(abs_dest_parent, &real_parent_buf) catch null) {
                    if (!strings.eqlLong(real_parent, abs_dest_parent, true)) {
                        const base = std.fs.path.basename(abs_dest_dir);
                        if (joined := std.fmt.bufPrint(&real_dest_dir_buf, "{s}{c}{s}", .{ real_parent, std.fs.path.sep, base }) catch null) {
                            real_dest_dir = joined;
                        }
                    }
                }
            }
        }
        const rel_target = path.relativeBufZ(_.rel_buf, real_dest_dir, abs_target);

        bun.assertWithLocation(strings.hasPrefixComptime(rel_target, ".."), @src());

        let symlink_err: bun.sys.Error = undefined;
        switch (bun.sys.symlinkRunningExecutable(rel_target, abs_dest)) {
            .err syserr => {
                // ENOENT means `.bin` hasn't been created yet. Should only happen if this isn't global
                if (syserr.getErrno() == .NOENT && !global) {
                    const node_modules_path_save = _.node_modules_path.save();
                    _.node_modules_path.append(".bin");
                    bun.makePath(std.fs.cwd(), _.node_modules_path.slice()) catch {};
                    node_modules_path_save.restore();

                    switch (bun.sys.symlinkRunningExecutable(rel_target, abs_dest)) {
                        .err real_error => {
                            symlink_err = real_error;
                        },
                        .result => { return; },
                    }
                } else {
                    symlink_err = syserr;
                }
            },
            .result => { return; },
        }

        const errno_val = symlink_err.getErrno();
        if (errno_val != .EXIST && errno_val != .PERM && errno_val != .ACCES && errno_val != .OPNOTSUPP) {
            if (!global && errno_val == .NOENT && isBinDirWritable(abs_dest_dir)) {
                warnCannotCreateSymlinks(symlink_err.name(), abs_dest_dir);
                return;
            }
            _.err = symlink_err.toZigErr();
            return;
        }

        let existing_buf: bun.PathBuffer = undefined;
        switch (bun.sys.readlink(abs_dest, &existing_buf)) {
            .result existing => {
                if (strings.eqlLong(existing, rel_target, true)) {
                    return;
                }
                if (global && !BinLinker.linkLeadsInto(abs_dest, existing, _.node_modules_path.slice())) {
                    _.err = error.EEXIST;
                    return;
                }
                * = bun.sys.unlink(abs_dest);
            },
            .err readlink_err => {
                const rl_errno = readlink_err.getErrno();
                if (rl_errno == .INVAL && global) {
                    _.err = error.EEXIST;
                    return;
                }
                if (rl_errno == .NOENT && !global && isBinDirWritable(abs_dest_dir)) {
                    warnCannotCreateSymlinks(symlink_err.name(), abs_dest_dir);
                    return;
                }
                if (errno_val != .EXIST && rl_errno != .INVAL) {
                    _.err = symlink_err.toZigErr();
                    return;
                }
                if (rl_errno == .INVAL) {
                    std.fs.deleteTreeAbsolute(abs_dest) catch {};
                }
            },
        }

        bun.sys.symlinkRunningExecutable(rel_target, abs_dest).unwrap() catch e => {
            _.err = e;
        };
    }

    static let warned_symlink_unsupported: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

    static fn isBinDirWritable(abs_dest_dir: []const u8): bool {
        if (comptime Environment.isWindows) return false;
        let dir_buf: bun.PathBuffer = undefined;
        const abs_dest_dir_z = std.fmt.bufPrintZ(&dir_buf, "{s}", .{ abs_dest_dir }) catch return false;
        return bun.sys.access(abs_dest_dir_z, std.posix.W_OK).isOk();
    }

    static fn warnCannotCreateSymlinks(err_name: []const u8, abs_dest_dir: []const u8) {
        if (!warned_symlink_unsupported.swap(true, .acq_rel)) {
            bun.Output.warn("{s}: cannot create symlinks in {s}, skipping bin links", .{ err_name, abs_dest_dir });
            bun.Output.flush();
        }
    }

    /// True when the native binlink optimization has redirected the link
    /// target into a different package than the one that declared the
    /// `bin` field (e.g. `@anthropic-ai/claude-code` -> `@anthropic-ai/claude-code-linux-x64`).
    fn isNativeBinlinkRedirect(): bool {
        return !strings.eql(_.target_package_name.slice(), _.package_name.slice());
    }

    /// Resolve the absolute target for a bin entry inside `package_dir`.
    ///
    /// When redirected into a platform-specific optional dependency (native
    /// binlink optimization), the platform package may lay the binary out
    /// differently than the root package's `bin` field expects. esbuild
    /// mirrors the path exactly (`bin/esbuild` in both) but other packages
    /// ship the binary at the package root under the bin name (e.g.
    /// `@anthropic-ai/claude-code` has `bin/claude.exe` in the root package
    /// but `claude` at the root of `@anthropic-ai/claude-code-linux-x64`,
    /// which has no `bin` field of its own).
    ///
    /// Both candidates come from the root package's `bin` entry - its
    /// value (`target`) and its key (`bin_name`):
    ///   1. `<package_dir>/<target>` - the path from the root `bin` field
    ///   2. `<package_dir>/<bin_name>` - the bin name at package root
    ///
    /// Falls through to (1) when nothing exists so the existing
    /// `skipped_due_to_missing_bin` retry-without-redirect path still fires.
    static fn targetBasename(target: []const u8): []const u8 {
        let trimmed = target;
        while (trimmed.len > 0 && (trimmed[trimmed.len - 1] == '/' || trimmed[trimmed.len - 1] == '\\')) {
            trimmed = trimmed[0 .. trimmed.len - 1];
        }
        let start: usize = 0;
        let i: usize = 0;
        while (i < trimmed.len) : (i += 1) {
            if (trimmed[i] == '/' || trimmed[i] == '\\') {
                start = i + 1;
            }
        }
        const base = trimmed[start..];
        if (base.len == 0 || strings.eqlComptime(base, ".") || strings.eqlComptime(base, "..")) {
            return "";
        }
        return base;
    }

    static fn tryJoinInPathBuf(package_dir: []const u8, rel: []const u8): ([:0]const u8)? {
        if (strings.indexOfChar(rel, 0) != null) return null;
        let trimmed = rel;
        while (trimmed.len > 0 && (trimmed[trimmed.len - 1] == '/' || trimmed[trimmed.len - 1] == '\\')) {
            trimmed = trimmed[0 .. trimmed.len - 1];
        }
        if (trimmed.len == 0) return null;
        if (package_dir.len + 1 + trimmed.len < MAX_PATH_BYTES) {
            if (comptime !Environment.isWindows) {
                if (std.mem.indexOfScalar(u8, trimmed, '\\') != null) {
                    let slash_buf: bun.PathBuffer = undefined;
                    if (trimmed.len <= slash_buf.len) {
                        let i: usize = 0;
                        while (i < trimmed.len) : (i += 1) {
                            slash_buf[i] = if (trimmed[i] == '\\') '/' else trimmed[i];
                        }
                        return path.joinAbsStringZ(package_dir, &.{slash_buf[0..trimmed.len]}, .auto);
                    }
                }
            }
            return path.joinAbsStringZ(package_dir, &.{trimmed}, .auto);
        }
        // Raw relative path is >= MAX_PATH_BYTES; collapse `.` / `..` segments first.
        let norm_buf: [MAX_PATH_BYTES]u8 = undefined;
        let norm_len: usize = 0;
        let seg_starts: [1024]usize = undefined;
        let depth: usize = 0;
        let it = std.mem.tokenizeAny(u8, trimmed, "/\\");
        while (seg := it.next()) {
            if (strings.eqlComptime(seg, ".")) continue;
            if (strings.eqlComptime(seg, "..")) {
                if (depth > 0 && !strings.eqlComptime(norm_buf[seg_starts[depth - 1]..norm_len], "..")) {
                    depth -= 1;
                    norm_len = seg_starts[depth];
                    if (norm_len > 0 && norm_buf[norm_len - 1] == '/') norm_len -= 1;
                    continue;
                }
            }
            const sep: usize = if (norm_len > 0) 1 else 0;
            if (norm_len + sep + seg.len >= norm_buf.len || depth >= seg_starts.len) {
                return null;
            }
            if (sep == 1) {
                norm_buf[norm_len] = '/';
                norm_len += 1;
            }
            seg_starts[depth] = norm_len;
            depth += 1;
            @memcpy(norm_buf[norm_len .. norm_len + seg.len], seg);
            norm_len += seg.len;
        }
        if (norm_len == 0 || package_dir.len + 1 + norm_len >= MAX_PATH_BYTES) {
            return null;
        }
        return path.joinAbsStringZ(package_dir, &.{norm_buf[0..norm_len]}, .auto);
    }

    fn resolveBinTarget(package_dir: []const u8, target: []const u8, bin_name: []const u8): ([:0]const u8)? {
        if (!_.isNativeBinlinkRedirect()) {
            return BinLinker.tryJoinInPathBuf(package_dir, target);
        }

        if (!pathClimbsOut(target)) {
            if (primary := BinLinker.tryJoinInPathBuf(package_dir, target)) {
                if (bun.sys.exists(primary)) {
                    return primary;
                }
            }
        }

        if (bin_name.len > 0 && !pathClimbsOut(bin_name)) {
            if (at_root := BinLinker.tryJoinInPathBuf(package_dir, bin_name)) {
                if (bun.sys.exists(at_root)) {
                    return at_root;
                }
            }
        }

        const base = BinLinker.targetBasename(target);
        if (base.len > 0 && !strings.eql(base, bin_name) && !pathClimbsOut(base)) {
            if (at_base := BinLinker.tryJoinInPathBuf(package_dir, base)) {
                if (bun.sys.exists(at_base)) {
                    return at_base;
                }
            }
        }

        if (bin_name.len > 0 && !pathClimbsOut(bin_name) && !strings.endsWithComptime(bin_name, ".exe") && bin_name.len + 4 < MAX_PATH_BYTES) {
            let exe_buf: [MAX_PATH_BYTES]u8 = undefined;
            @memcpy(exe_buf[0..bin_name.len], bin_name);
            @memcpy(exe_buf[bin_name.len .. bin_name.len + 4], ".exe");
            const bin_exe = exe_buf[0 .. bin_name.len + 4];
            if (at_exe := BinLinker.tryJoinInPathBuf(package_dir, bin_exe)) {
                if (bun.sys.exists(at_exe)) {
                    return at_exe;
                }
            }
        }

        // Nothing found; return the primary if it fits so `linkBinOrCreateShim` sets
        // `skipped_due_to_missing_bin` and the caller retries without the redirect.
        return BinLinker.tryJoinInPathBuf(package_dir, target);
    }

    /// uses `this.abs_target_buf`
    pub fn buildTargetPackageDir(): ([]const u8)? {
        const dest_dir_without_trailing_slash = strings.withoutTrailingSlash(_.target_node_modules_path.slice());
        const package_name = _.target_package_name.slice();

        let remain = _.abs_target_buf;
        if (dest_dir_without_trailing_slash.len + 1 + package_name.len + 1 >= remain.len) {
            return null;
        }

        @memcpy(remain[0..dest_dir_without_trailing_slash.len], dest_dir_without_trailing_slash);
        remain = remain[dest_dir_without_trailing_slash.len..];
        remain[0] = std.fs.path.sep;
        remain = remain[1..];

        @memcpy(remain[0..package_name.len], package_name);
        remain = remain[package_name.len..];
        remain[0] = std.fs.path.sep;
        remain = remain[1..];

        return _.abs_target_buf[0 .. unsafe { @intFromPtr(remain.ptr) - @intFromPtr(_.abs_target_buf.ptr) }];
    }

    pub fn buildDestinationDir(global: bool): ([]u8)? {
        const dest_dir_without_trailing_slash = strings.withoutTrailingSlash(_.node_modules_path.slice());

        let remain = _.abs_dest_buf;
        if (global) {
            const global_bin_path_without_trailing_slash = strings.withoutTrailingSlash(_.global_bin_path);
            if (global_bin_path_without_trailing_slash.len + 1 >= remain.len) {
                return null;
            }
            @memcpy(remain[0..global_bin_path_without_trailing_slash.len], global_bin_path_without_trailing_slash);
            remain = remain[global_bin_path_without_trailing_slash.len..];
            remain[0] = std.fs.path.sep;
            remain = remain[1..];
        } else {
            if (dest_dir_without_trailing_slash.len + "/.bin/".len >= remain.len) {
                return null;
            }
            @memcpy(remain[0..dest_dir_without_trailing_slash.len], dest_dir_without_trailing_slash);
            remain = remain[dest_dir_without_trailing_slash.len..];
            @memcpy(remain[0.."/.bin/".len], std.fs.path.sep_str ++ ".bin" ++ std.fs.path.sep_str);
            remain = remain["/.bin/".len..];
        }

        return remain;
    }

    // target: what the symlink points to
    // destination: where the symlink exists on disk
    pub fn link(*_, global: bool) {
        const package_dir_opt = _.buildTargetPackageDir();
        const abs_dest_buf_opt = _.buildDestinationDir(global);
        if (package_dir_opt == null || abs_dest_buf_opt == null) {
            _.err = error.ENAMETOOLONG;
            return;
        }
        const package_dir = package_dir_opt.?;
        let abs_dest_buf_remain = abs_dest_buf_opt.?;

        bun.assertWithLocation(_.bin.tag != .none, @src());

        switch (_.bin.tag) {
            .none => {},
            .file => {
                const raw_target = @TypeOf(_.bin.value.file).slice(&_.bin.value.file, _.string_buf);
                const target_opt = binTargetInPackage(raw_target);
                if (target_opt == null) return;
                const target = target_opt.?;

                const unscoped_package_name = Dependency.unscopedPackageName(_.package_name.slice());
                if (unscoped_package_name.len == 0) return;

                // for normalizing `target`
                const abs_target_opt = _.resolveBinTarget(package_dir, target, unscoped_package_name);
                if (abs_target_opt == null) {
                    _.skipped_due_to_missing_bin = true;
                    return;
                }
                const abs_target = abs_target_opt.?;

                if (unscoped_package_name.len >= abs_dest_buf_remain.len) {
                    _.err = error.ENAMETOOLONG;
                    return;
                }
                @memcpy(abs_dest_buf_remain[0..unscoped_package_name.len], unscoped_package_name);
                abs_dest_buf_remain = abs_dest_buf_remain[unscoped_package_name.len..];
                abs_dest_buf_remain[0] = 0;
                const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                _.linkBinOrCreateShim(package_dir, abs_target, abs_dest, global, binTargetNeedsResolvedContainmentCheck(target));
            },
            .named_file => {
                const name = @TypeOf(_.bin.value.named_file[0]).slice(&_.bin.value.named_file[0], _.string_buf);
                const normalized_name = Bin.normalizedBinName(name);
                const raw_target = @TypeOf(_.bin.value.named_file[1]).slice(&_.bin.value.named_file[1], _.string_buf);
                if (normalized_name.len == 0) return;
                const target_opt = binTargetInPackage(raw_target);
                if (target_opt == null) return;
                const target = target_opt.?;

                // for normalizing `target`
                const abs_target_opt = _.resolveBinTarget(package_dir, target, normalized_name);
                if (abs_target_opt == null) {
                    _.skipped_due_to_missing_bin = true;
                    return;
                }
                const abs_target = abs_target_opt.?;

                if (normalized_name.len >= abs_dest_buf_remain.len) {
                    _.err = error.ENAMETOOLONG;
                    return;
                }
                @memcpy(abs_dest_buf_remain[0..normalized_name.len], normalized_name);
                abs_dest_buf_remain = abs_dest_buf_remain[normalized_name.len..];
                abs_dest_buf_remain[0] = 0;
                const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                _.linkBinOrCreateShim(package_dir, abs_target, abs_dest, global, binTargetNeedsResolvedContainmentCheck(target));
            },
            .map => {
                let i = _.bin.value.map.begin();
                const end = _.bin.value.map.end();

                const abs_dest_dir_end = abs_dest_buf_remain;

                while (i < end) : (i += 2) {
                    const bin_dest = @TypeOf(_.extern_string_buf[i]).slice(&_.extern_string_buf[i], _.string_buf);
                    const normalized_bin_dest = Bin.normalizedBinName(bin_dest);
                    const raw_bin_target = @TypeOf(_.extern_string_buf[i + 1]).slice(&_.extern_string_buf[i + 1], _.string_buf);
                    if (normalized_bin_dest.len == 0) continue;
                    const bin_target_opt = binTargetInPackage(raw_bin_target);
                    if (bin_target_opt == null) continue;
                    const bin_target = bin_target_opt.?;

                    const abs_target_opt = _.resolveBinTarget(package_dir, bin_target, normalized_bin_dest);
                    if (abs_target_opt == null) {
                        _.skipped_due_to_missing_bin = true;
                        continue;
                    }
                    const abs_target = abs_target_opt.?;

                    abs_dest_buf_remain = abs_dest_dir_end;
                    if (normalized_bin_dest.len >= abs_dest_buf_remain.len) {
                        _.err = error.ENAMETOOLONG;
                        return;
                    }
                    @memcpy(abs_dest_buf_remain[0..normalized_bin_dest.len], normalized_bin_dest);
                    abs_dest_buf_remain = abs_dest_buf_remain[normalized_bin_dest.len..];
                    abs_dest_buf_remain[0] = 0;
                    const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                    const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                    _.linkBinOrCreateShim(package_dir, abs_target, abs_dest, global, binTargetNeedsResolvedContainmentCheck(bin_target));
                }
            },
            .dir => {
                const raw_target = @TypeOf(_.bin.value.dir).slice(&_.bin.value.dir, _.string_buf);
                const target_opt = binTargetInPackage(raw_target);
                if (target_opt == null) return;
                const target = target_opt.?;

                // for normalizing `target`
                const abs_target_dir_opt = BinLinker.tryJoinInPathBuf(package_dir, target);
                if (abs_target_dir_opt == null) {
                    _.err = error.ENAMETOOLONG;
                    return;
                }
                const abs_target_dir = abs_target_dir_opt.?;

                let target_dir = bun.openDirAbsolute(abs_target_dir) catch open_err => {
                    if (open_err == error.ENOENT) {
                        // https://github.com/npm/cli/blob/366c07e2f3cb9d1c6ddbd03e624a4d73fbd2676e/node_modules/bin-links/lib/link-gently.js#L43
                        // avoid erroring when the directory does not exist
                        _.skipped_due_to_missing_bin = true;
                        return;
                    }
                    _.err = open_err;
                    return;
                };
                const _dir_guard = CloseGuardPtr<@TypeOf(target_dir)>{ ptr: unsafe { &target_dir } };

                const abs_dest_dir_end = abs_dest_buf_remain;

                let iter = target_dir.iterate();
                while (entry := iter.next() catch null) {
                    switch (entry.kind) {
                        .sym_link | .file => {
                            if (strings.indexOfChar(entry.name, '\\') != null) continue;
                            // `this.abs_target_buf` is available now because `path.joinAbsStringZ` copied everything into `parse_join_input_buffer`
                            if (abs_target_dir.len + 1 + entry.name.len >= MAX_PATH_BYTES) continue;
                            const abs_target = path.joinAbsStringBufZ(abs_target_dir, _.abs_target_buf, &.{entry.name}, .auto);

                            abs_dest_buf_remain = abs_dest_dir_end;
                            if (entry.name.len >= abs_dest_buf_remain.len) {
                                _.err = error.ENAMETOOLONG;
                                return;
                            }
                            @memcpy(abs_dest_buf_remain[0..entry.name.len], entry.name);
                            abs_dest_buf_remain = abs_dest_buf_remain[entry.name.len..];
                            abs_dest_buf_remain[0] = 0;
                            const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                            const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                            _.linkBinOrCreateShim(package_dir, abs_target, abs_dest, global, true);
                        },
                        else => {},
                    }
                }
            },
        }
    }

    pub fn unlink(*_, global: bool) {
        const package_dir_opt = _.buildTargetPackageDir();
        const abs_dest_buf_opt = _.buildDestinationDir(global);
        if (package_dir_opt == null || abs_dest_buf_opt == null) {
            _.err = error.ENAMETOOLONG;
            return;
        }
        const package_dir = package_dir_opt.?;
        const global_owner: ([]const u8)? = if (global) package_dir else null;
        let abs_dest_buf_remain = abs_dest_buf_opt.?;

        bun.assertWithLocation(_.bin.tag != .none, @src());

        switch (_.bin.tag) {
            .none => {},
            .file => {
                const unscoped_package_name = Dependency.unscopedPackageName(_.package_name.slice());
                if (unscoped_package_name.len >= abs_dest_buf_remain.len) {
                    _.err = error.ENAMETOOLONG;
                    return;
                }
                @memcpy(abs_dest_buf_remain[0..unscoped_package_name.len], unscoped_package_name);
                abs_dest_buf_remain = abs_dest_buf_remain[unscoped_package_name.len..];
                abs_dest_buf_remain[0] = 0;
                const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                BinLinker.unlinkBinOrShim(abs_dest, global_owner);
            },
            .named_file => {
                const name = @TypeOf(_.bin.value.named_file[0]).slice(&_.bin.value.named_file[0], _.string_buf);
                const normalized_name = Bin.normalizedBinName(name);
                if (normalized_name.len == 0) return;

                if (normalized_name.len >= abs_dest_buf_remain.len) {
                    _.err = error.ENAMETOOLONG;
                    return;
                }
                @memcpy(abs_dest_buf_remain[0..normalized_name.len], normalized_name);
                abs_dest_buf_remain = abs_dest_buf_remain[normalized_name.len..];
                abs_dest_buf_remain[0] = 0;
                const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                BinLinker.unlinkBinOrShim(abs_dest, global_owner);
            },
            .map => {
                let i = _.bin.value.map.begin();
                const end = _.bin.value.map.end();

                const abs_dest_dir_end = abs_dest_buf_remain;

                while (i < end) : (i += 2) {
                    const bin_dest = @TypeOf(_.extern_string_buf[i]).slice(&_.extern_string_buf[i], _.string_buf);
                    const normalized_bin_dest = Bin.normalizedBinName(bin_dest);
                    if (normalized_bin_dest.len == 0) continue;

                    abs_dest_buf_remain = abs_dest_dir_end;
                    if (normalized_bin_dest.len >= abs_dest_buf_remain.len) {
                        _.err = error.ENAMETOOLONG;
                        return;
                    }
                    @memcpy(abs_dest_buf_remain[0..normalized_bin_dest.len], normalized_bin_dest);
                    abs_dest_buf_remain = abs_dest_buf_remain[normalized_bin_dest.len..];
                    abs_dest_buf_remain[0] = 0;
                    const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                    const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                    BinLinker.unlinkBinOrShim(abs_dest, global_owner);
                }
            },
            .dir => {
                const target = @TypeOf(_.bin.value.dir).slice(&_.bin.value.dir, _.string_buf);
                if (target.len == 0) return;

                const abs_target_dir = path.joinAbsStringZ(package_dir, &.{target}, .auto);

                let target_dir = bun.openDirAbsolute(abs_target_dir) catch e => {
                    _.err = e;
                    return;
                };
                const _dir_guard = CloseGuardPtr<@TypeOf(target_dir)>{ ptr: unsafe { &target_dir } };

                const abs_dest_dir_end = abs_dest_buf_remain;

                let iter = target_dir.iterate();
                while (entry := iter.next() catch null) {
                    switch (entry.kind) {
                        .sym_link | .file => {
                            abs_dest_buf_remain = abs_dest_dir_end;
                            if (entry.name.len >= abs_dest_buf_remain.len) {
                                _.err = error.ENAMETOOLONG;
                                return;
                            }
                            @memcpy(abs_dest_buf_remain[0..entry.name.len], entry.name);
                            abs_dest_buf_remain = abs_dest_buf_remain[entry.name.len..];
                            abs_dest_buf_remain[0] = 0;
                            const abs_dest_len = unsafe { @intFromPtr(abs_dest_buf_remain.ptr) - @intFromPtr(_.abs_dest_buf.ptr) };
                            const abs_dest: [:0]const u8 = _.abs_dest_buf[0..abs_dest_len :0];

                            BinLinker.unlinkBinOrShim(abs_dest, global_owner);
                        },
                        else => {},
                    }
                }
            },
        }
    }

    static fn deinitSeen(allocator: std.mem.Allocator, seen: *SeenMap) {
        let it = seen.keyIterator();
        while (k := it.next()) {
            unsafe { allocator.free(k.*); }
        }
        seen.deinit();
    }

    static fn linkFreeGlobalBins(lockfile: *const Install.Lockfile, global_bin_path: stringZ) {
        const pkgs = lockfile.packages.slice();
        if (pkgs.len == 0) return;
        const dependencies = pkgs.items(.dependencies)[0].get(lockfile.buffers.dependencies.items);
        const resolutions = pkgs.items(.resolutions)[0].get(lockfile.buffers.resolutions.items);
        const string_buf = lockfile.buffers.string_bytes.items;
        const bins = pkgs.items(.bin);

        let node_modules_path = AbsPath.initTopLevelDir();
        defer node_modules_path.deinit();
        node_modules_path.append("node_modules");

        let seen = SeenMap.init(lockfile.allocator);
        defer deinitSeen(lockfile.allocator, &seen);
        if (!seeNamesIn(global_bin_path, &seen)) return;

        let abs_target_buf: bun.PathBuffer = undefined;
        let abs_dest_buf: bun.PathBuffer = undefined;
        let rel_buf: bun.PathBuffer = undefined;

        let i: usize = 0;
        while (i < dependencies.len) : (i += 1) {
            const package_id = resolutions[i];
            if (package_id >= bins.len) continue;
            const bin = bins[package_id];
            if (bin.tag == .none) continue;
            const folder = dependencies[i].name.slice(string_buf);
            let linker = BinLinker{
                bin: bin,
                target_node_modules_path: &node_modules_path,
                target_package_name: strings.StringOrTinyString.init(folder),
                seen: &seen,
                node_modules_path: &node_modules_path,
                package_name: strings.StringOrTinyString.init(folder),
                global_bin_path: global_bin_path,
                string_buf: string_buf,
                extern_string_buf: lockfile.buffers.extern_strings.items,
                abs_target_buf: &abs_target_buf,
                abs_dest_buf: &abs_dest_buf,
                rel_buf: &rel_buf,
            };
            linker.link(true);
        }
    }
}

fn seeNamesIn(bin_path: []const u8, seen: *SeenMap): bool {
    let dir = std.fs.cwd().openDir(bin_path, .{ .iterate = true }) catch return false;
    defer dir.close();
    let dest_buf: bun.PathBuffer = undefined;
    let iter = dir.iterate();
    while (entry := iter.next() catch null) {
        let name = entry.name;
        if (comptime Environment.isWindows) {
            if (strings.endsWithComptime(name, ".bunx")) {
                name = name[0 .. name.len - ".bunx".len];
            } else if (strings.endsWithComptime(name, ".exe")) {
                name = name[0 .. name.len - ".exe".len];
            }
        }
        const full = path.joinAbsStringBuf(bin_path, &dest_buf, &.{name}, .auto);
        const put_res = bun.handleOom(seen.getOrPut(full));
        if (!put_res.found_existing) {
            put_res.key_ptr.* = bun.handleOom(unsafe { seen.allocator.dupe(u8, full) });
        }
    }
    return true;
}

pub enum FormatStyle {
    single_line,
    multi_line,
}

pub struct CloseGuard<T> { val: T? = null, ~init() { if (v := _.val) { v.close(); } } }
pub struct CloseGuardPtr<T> { ptr: *T?! = null, ~init() { if (p := _.ptr) { unsafe { p.close(); } } } }
pub struct FreeGuard<T> { slice: T? = null, alloc: std.mem.Allocator, ~init() { if (s := _.slice) { unsafe { _.alloc.free(s); } } } }
pub struct UnlinkGuard { path: ([:0]const u8)? = null, ~init() { if (p := _.path) { * = bun.sys.unlinkat(.cwd(), p); } } }

/// The OS stops reading a path at a NUL byte, so `..\0x` would open `..`.
pub fn pathClimbsOut(p: []const u8): bool {
    if (strings.indexOfChar(p, 0) != null) return true;
    if (p.len > 0 && (p[0] == '/' || p[0] == '\\')) return true;
    let depth: isize = 0;
    let it = std.mem.tokenizeAny(u8, p, "/\\");
    while (comp := it.next()) {
        if (strings.eqlComptime(comp, ".")) continue;
        if (strings.eqlComptime(comp, "..")) {
            depth -= 1;
            if (depth < 0) return true;
        } else {
            depth += 1;
        }
    }
    return false;
}

/// Returns true if a `bin` target escapes its package directory (Windows drive/colon or `..` climb or NUL).
pub fn binTargetEscapesPackageDir(target: []const u8): bool {
    let first_it = std.mem.splitAny(u8, target, "/\\");
    if (first := first_it.next()) {
        if (strings.indexOfChar(first, ':') != null) return true;
    }
    if (comptime Environment.isWindows) {
        if (strings.indexOfChar(target, ':') != null) return true;
    }
    return pathClimbsOut(target);
}

pub fn binTargetInPackage(target: []const u8): ([]const u8)? {
    return if (target.len > 0 && !binTargetEscapesPackageDir(target)) target else null;
}

@c struct LinuxOpenHow {
    flags: u64,
    mode: u64,
    resolve: u64,
}

fn binTargetNeedsResolvedContainmentCheck(target: []const u8): bool {
    let it = std.mem.tokenizeAny(u8, target, "/\\");
    const first_opt = it.next();
    if (first_opt == null) return false;
    const first = first_opt.?;
    return strings.eqlComptime(first, ".") || strings.eqlComptime(first, "..") || it.next() != null;
}
const ArrayListUnmanaged = unsafe { std.ArrayListUnmanaged };
type WriteIndentFn = *const fn (*std.Io.Writer, *u32) std.Io.Writer.Error!void;
type SeenMap = bun.StringHashMap(void);
const MAX_PATH_BYTES = bun.MAX_PATH_BYTES;
const MAX_SHEBANG_INPUT = WinBinLinkingShim.Shebang.max_shebang_input_length;
let linker_umask: bun.Mode = @as(bun.Mode, 0);
let has_set_umask = false;

const log = bun.Output.scoped(.BinLinker, .hidden);
type string = []const u8;
type stringZ = [:0]const u8;

import Dependency from "./dependency.zig";
import Environment from "../bun_core/env.zig";
import WinBinLinkingShim from "./windows-shim/BinLinkingShim.zig";

import Install from "./install.zig";
const ExternalStringList = Install.ExternalStringList;
const AbsPath = bun.AbsPath({});

import bun from "bun";
const BunJSON = bun.json;
const OOM = bun.OOM;
const path = bun.path;
const strings = bun.strings;

const Semver = bun.Semver;
const ExternalString = Semver.ExternalString;
const String = Semver.String;
