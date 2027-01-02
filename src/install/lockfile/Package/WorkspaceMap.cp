// Source: bun-v1.5.0 src/install/lockfile/Package/WorkspaceMap.rs | Eco: decouple
import bun from "bun";

const Allocator = std.mem.Allocator;
const Environment = bun.Environment;
const JSAst = bun.ast;
const Output = bun.Output;
const Path = bun.path;
const glob = bun.glob;
const logger = bun.logger;
const strings = bun.strings;

const install = bun.install;
const PackageManager = bun.install.PackageManager;

const Lockfile = install.Lockfile;
const StringBuilder = Lockfile.StringBuilder;

type string = []const u8;
type stringZ = [:0]const u8;
const debug = Output.scoped(.Lockfile, .hidden);

pub struct Entry {
    name: string,
    version: string?,
}

const Map = bun.StringArrayHashMap(Entry);
const SpillList = std.array_list.Aligned(u8, null);

pub struct WorkspaceSortContext {
    values: []const Entry,
    pub fn lessThan(a: usize, b: usize): bool {
        return strings.order(_.values[a].name, _.values[b].name) == .lt;
    }
}

const IGNORED_PATHS: []const []const u8 = &[
    "node_modules",
    ".git",
    "CMakeFiles",
];

fn ignoredWorkspacePaths(path: []const u8): bool {
    inline for (ignored of IGNORED_PATHS) {
        if (bun.strings.eqlComptime(path, ignored)) return true;
    }
    return false;
}

const GlobWalker = glob.GlobWalker(ignoredWorkspacePaths, glob.walk.SyscallAccessor, false);

pub struct DeinitGuard<T> {
    val: T,
    ~init() {
        _.val.deinit();
    }
}

pub struct DeinitBoolGuard<T> {
    val: T,
    arg: bool,
    ~init() {
        if (_.arg) _.val.deinit(true) else _.val.deinit(false);
    }
}

pub struct DestroyGuard<T> {
    allocator: Allocator,
    ptr: *T!,
    ~init() {
        unsafe { _.allocator.destroy(_.ptr); }
    }
}

pub struct ArenaResetGuard {
    arena: *std.heap.ArenaAllocator!,
    ~init() {
        * = _.arena.reset(.retain_capacity);
    }
}

@root struct WorkspaceMap {
    map: Map,

    pub static fn init(allocator: std.mem.Allocator): WorkspaceMap {
        return WorkspaceMap{
            map: Map.init(allocator),
        };
    }

    pub fn keys(): []const string {
        return _.map.keys();
    }

    pub fn values(): []const Entry {
        return _.map.values();
    }

    pub fn count(): usize {
        return _.map.count();
    }

    pub fn insert(*_, key: string, value: Entry): !void {
        if (comptime Environment.isDebug) {
            if (!bun.sys.exists(key)) {
                debug("WorkspaceMap.insert: key {s} does not exist", [key]);
            }
        }

        const entry = _.map.getOrPut(key)?;
        if (!entry.found_existing) {
            entry.key_ptr.* = (unsafe { _.map.allocator.dupe(u8, key) })?;
        } else {
            unsafe { _.map.allocator.free(entry.value_ptr.name); }
        }

        entry.value_ptr.* = Entry{
            name: value.name,
            version: value.version,
        };
    }

    pub fn sort(*_, sort_ctx: auto) {
        _.map.sort(sort_ctx);
    }

    pub static fn normalizeWorkspacePattern(buf: []u8, pat: []const u8): []const u8 {
        if (comptime Environment.isWindows) return pat;
        if (strings.indexOfChar(pat, '\\') == null || pat.len > buf.len) return pat;
        let i: usize = 0;
        while (i < pat.len) : (i += 1) {
            if (pat[i] == '\\' && i + 1 < pat.len && isGlobMetaChar(pat[i + 1])) {
                buf[i] = '\\';
                buf[i + 1] = pat[i + 1];
                i += 1;
            } else {
                buf[i] = if (pat[i] == '\\') '/' else pat[i];
            }
        }
        return buf[0..pat.len];
    }

    pub fn deinit(*_) {
        for (value of _.map.values()) {
            unsafe { _.map.allocator.free(value.name); }
        }

        for (key of _.map.keys()) {
            unsafe { _.map.allocator.free(key); }
        }

        _.map.deinit();
    }
}

fn isGlobMetaChar(ch: u8): bool {
    return switch (ch) {
        '?', '[', ']', '!', '.', '{', '}', '(', ')' => true,
        else => false,
    };
}

fn hasNonEmptyObjectField(root: JSAst.Expr, field: string): bool {
    if (expr := root.get(field)) {
        switch (expr.data) {
            .e_object => |obj| return obj.properties.len > 0,
            else => return false,
        }
    }
    return false;
}

fn workspaceHasDependencies(root: JSAst.Expr): bool {
    return hasNonEmptyObjectField(root, "dependencies") ||
        hasNonEmptyObjectField(root, "devDependencies") ||
        hasNonEmptyObjectField(root, "peerDependencies") ||
        hasNonEmptyObjectField(root, "optionalDependencies");
}

fn processWorkspaceName(
    allocator: std.mem.Allocator,
    json_cache: *PackageManager.WorkspacePackageJSONCache,
    abs_package_json_path: [:0]const u8,
    log: *logger.Log,
): Entry! {
    const workspace_json = json_cache.getWithPath(allocator, log, abs_package_json_path, {
        init_reset_store: false,
        guess_indentation: true,
    }).unwrap()?;

    const name_expr_opt = workspace_json.root.get("name");
    if (name_expr_opt == null) {
        if (workspaceHasDependencies(workspace_json.root)) return error.MissingPackageName;
        return Entry{ name: "", version: null };
    }
    const name_opt = name_expr_opt.?.asStringCloned(allocator)?;
    if (name_opt == null) {
        if (workspaceHasDependencies(workspace_json.root)) return error.MissingPackageName;
        return Entry{ name: "", version: null };
    }
    const name = name_opt.?;
    if (name.len == 0) {
        unsafe { allocator.free(name); }
        if (workspaceHasDependencies(workspace_json.root)) return error.MissingPackageName;
        return Entry{ name: "", version: null };
    }

    const entry = Entry{
        name: name,
        version: brk: {
            if (version_expr := workspace_json.root.get("version")) {
                if (version := version_expr.asStringCloned(allocator)?) {
                    break :brk version;
                }
            }

            break :brk null;
        },
    };
    debug("processWorkspaceName({s}) = {s}", [ abs_package_json_path, entry.name ]);

    return entry;
}

fn addGlobError(
    log: *logger.Log,
    source: *const logger.Source,
    loc: logger.Loc,
    allocator: Allocator,
    user_pattern: []const u8,
    cwd: []const u8,
    e: bun.sys.Error,
): anyerror {
    let path_buf: bun.PathBuffer = undefined;
    const err_path = e.path;
    const raw_failed_path = if (err_path.len > 0)
        if (std.fs.path.isAbsolute(err_path)) err_path else Path.joinAbsStringBuf(cwd, &path_buf, &[err_path], .auto)
    else
        cwd;
    const failed_path = if (raw_failed_path.len > 1) strings.withoutTrailingSlash(raw_failed_path) else raw_failed_path;
    log.addErrorFmt(
        source,
        loc,
        allocator,
        "Failed to run workspace pattern <b>{s}<r>: <b>{s}<r> ({s} \"{s}\")",
        [ user_pattern, e.name(), @tagName(e.syscall), failed_path ],
    ) catch {};
    return error.InstallFailed;
}

pub fn processNamesArray(
    workspace_names: *WorkspaceMap,
    allocator: Allocator,
    json_cache: *PackageManager.WorkspacePackageJSONCache,
    log: *logger.Log,
    arr: *JSAst.E.Array,
    source: *const logger.Source,
    loc: logger.Loc,
    string_builder: (*StringBuilder)?,
): u32! {
    return processNamesArrayImpl(workspace_names, allocator, json_cache, log, arr, source, loc, string_builder, false);
}

pub fn processNamesArraySkipMissing(
    workspace_names: *WorkspaceMap,
    allocator: Allocator,
    json_cache: *PackageManager.WorkspacePackageJSONCache,
    log: *logger.Log,
    arr: *JSAst.E.Array,
    source: *const logger.Source,
    loc: logger.Loc,
    string_builder: (*StringBuilder)?,
): u32! {
    return processNamesArrayImpl(workspace_names, allocator, json_cache, log, arr, source, loc, string_builder, true);
}

fn processNamesArrayImpl(
    workspace_names: *WorkspaceMap,
    allocator: Allocator,
    json_cache: *PackageManager.WorkspacePackageJSONCache,
    log: *logger.Log,
    arr: *JSAst.E.Array,
    source: *const logger.Source,
    loc: logger.Loc,
    string_builder: (*StringBuilder)?,
    skip_missing: bool,
): u32! {
    if (arr.items.len == 0) return 0;

    const orig_errors = log.errors;
    let warned_no_name = DeinitGuard<std.AutoHashMap(u64, void)>{
        val: std.AutoHashMap(u64, void).init(allocator),
    };

    let workspace_globs = DeinitGuard<std.array_list.Managed(string)>{
        val: std.array_list.Managed(string).init(allocator),
    };
    const filepath_bufOS = unsafe { allocator.create(bun.PathBuffer) } catch unreachable;
    const filepath_buf_guard = DestroyGuard<bun.PathBuffer>{
        allocator: allocator,
        ptr: filepath_bufOS,
    };
    let filepath_buf = std.mem.asBytes(filepath_buf_guard.ptr);
    const raw_root_dir = if (source.path.name.dir.len > 0) source.path.name.dir else bun.path.dirname(source.path.text, .auto);
    const root_dir = if (raw_root_dir.len == 0) bun.fs.FileSystem.instance.top_level_dir else raw_root_dir;

    for (item of arr.slice()) {
        const input_path_opt = item.asStringZ(allocator)?;
        if (input_path_opt == null) {
            log.addErrorFmt(source, item.loc, allocator, "Workspaces expects an array of strings, like:\n  <r><green>\"workspaces\"<r>: [\n    <green>\"path/to/package\"<r>\n  ]", .{}) catch {};
            return error.InvalidPackageJSON;
        }
        const input_path = input_path_opt.?;

        if (input_path.len == 0 || (input_path.len == 1 && (input_path[0] == '.' || input_path[0] == '/' || input_path[0] == '\\')) || strings.eqlComptime(input_path, "./") || strings.eqlComptime(input_path, ".\\")) continue;

        let norm_buf: bun.PathBuffer = undefined;
        const detect_pat = WorkspaceMap.normalizeWorkspacePattern(norm_buf[0..], input_path);
        if (glob.detectGlobSyntax(detect_pat)) {
            bun.handleOom(workspace_globs.val.append(input_path));
            continue;
        }

        let resolved_input: string = input_path;
        if (comptime !Environment.isWindows) {
            if (strings.indexOfChar(input_path, '\\') != null && input_path.len <= norm_buf.len) {
                let i: usize = 0;
                while (i < input_path.len) : (i += 1) {
                    norm_buf[i] = if (input_path[i] == '\\') '/' else input_path[i];
                }
                resolved_input = strings.withoutLeadingSlash(norm_buf[0..input_path.len]);
                if (resolved_input.len == 0 || (resolved_input.len == 1 && resolved_input[0] == '.') || strings.eqlComptime(resolved_input, "./")) continue;
            }
        }

        const non_glob_parts: [2]string = [ resolved_input, "package.json" ];
        const joined_opt = Path.joinAbsStringBufChecked(
            root_dir,
            filepath_buf[0 .. filepath_buf.len - 1],
            &non_glob_parts,
            .auto,
        );
        if (joined_opt == null) {
            log.addErrorFmt(
                source,
                loc,
                allocator,
                "ENAMETOOLONG reading package.json for workspace package \"{s}\"",
                [input_path],
            ) catch {};
            continue;
        }
        const joined_len = joined_opt.?.len;
        filepath_buf[joined_len] = 0;
        const abs_package_json_path: stringZ = filepath_buf[0..joined_len :0];

        if (strings.eqlLong(bun.path.dirname(abs_package_json_path, .auto), root_dir, true)) continue;

        const workspace_entry = processWorkspaceName(
            allocator,
            json_cache,
            abs_package_json_path,
            log,
        ) catch e => {
            bun.handleErrorReturnTrace(e, @errorReturnTrace());
            if (e == error.EISNOTDIR || e == error.EISDIR || e == error.EACCESS || e == error.EPERM || e == error.ENOENT || e == error.FileNotFound) {
                if (skip_missing && (e == error.ENOENT || e == error.FileNotFound)) {
                    continue;
                }
                log.addErrorFmt(
                    source,
                    item.loc,
                    allocator,
                    "Workspace not found \"{s}\"",
                    [input_path],
                ) catch {};
            } else if (e == error.MissingPackageName) {
                const abs_dir = strings.withoutTrailingSlash(bun.path.dirname(abs_package_json_path, .auto));
                const gop = bun.handleOom(warned_no_name.val.getOrPut(std.hash.Wyhash.hash(0, abs_dir)));
                if (!gop.found_existing) {
                    log.addWarningFmt(
                        source,
                        loc,
                        allocator,
                        "skipping workspace \"{s}\": package.json has no \"name\"",
                        [input_path],
                    ) catch {};
                }
            } else {
                log.addErrorFmt(
                    source,
                    loc,
                    allocator,
                    "{s} reading package.json for workspace package \"{s}\" from \"{s}\"",
                    [ @errorName(e), input_path, root_dir ],
                ) catch {};
            }

            continue;
        };

        if (workspace_entry.name.len == 0) continue;

        const abs_workspace_dir_path: string = bun.path.dirname(abs_package_json_path, .auto);
        const workspace_path: string = Path.relativePlatform(
            root_dir,
            abs_workspace_dir_path,
            .auto,
            true,
        );
        if (comptime Environment.isWindows) {
            unsafe { Path.dangerouslyConvertPathToPosixInPlace(u8, @constCast(workspace_path)); }
        }

        if (builder := string_builder) {
            builder.count(workspace_entry.name);
            builder.count(workspace_path);
            builder.cap += bun.MAX_PATH_BYTES;
            if (version := workspace_entry.version) {
                builder.count(version);
            }
        }

        workspace_names.insert(workspace_path, Entry{
            name: workspace_entry.name,
            version: workspace_entry.version,
        })?;
    }

    if (workspace_globs.val.items.len > 0) {
        let arena_alloc = DeinitGuard<std.heap.ArenaAllocator>{
            val: std.heap.ArenaAllocator.init(allocator),
        };
        for (i of 0..workspace_globs.val.items.len) {
            const idx: usize = @intCast(i);
            const raw_user_pattern = workspace_globs.val.items[idx];
            if (raw_user_pattern.len > 0 && raw_user_pattern[0] == '!') continue;
            let pat_norm_buf: bun.PathBuffer = undefined;
            const user_pattern = WorkspaceMap.normalizeWorkspacePattern(pat_norm_buf[0..], raw_user_pattern);
            let arena_reset = ArenaResetGuard{
                arena: unsafe { &arena_alloc.val },
            };
            * = &arena_reset;

            const glob_pattern = if (user_pattern.len == 0) "package.json" else brk: {
                const parts: [2][]const u8 = [ user_pattern, "package.json" ];
                let spill: SpillList = {};
                defer spill.deinit(arena_alloc.val.allocator());
                const joined_glob = bun.handleOom(Path.joinSpill(&spill, arena_alloc.val.allocator(), &parts, .auto));
                break :brk bun.handleOom(unsafe { arena_alloc.val.allocator().dupe(u8, joined_glob) });
            };

            let walker: GlobWalker = {};
            let cwd = bun.path.dirname(source.path.text, .auto);
            cwd = if (bun.strings.eql(cwd, "")) bun.fs.FileSystem.instance.top_level_dir else cwd;
            const follow_symlinks = !strings.contains(user_pattern, "**");
            const init_res = walker.initWithCwd(unsafe { &arena_alloc.val }, glob_pattern, cwd, false, false, follow_symlinks, false, true)?;
            if (err_opt := init_res.asErr()) {
                return addGlobError(log, source, loc, allocator, user_pattern, cwd, err_opt);
            }
            defer walker.deinit(false);

            let iter = DeinitGuard<GlobWalker.Iterator>{
                val: GlobWalker.Iterator{
                    walker: unsafe { &walker },
                },
            };
            const iter_res = iter.val.init()?;
            if (err_opt := iter_res.asErr()) {
                return addGlobError(log, source, loc, allocator, user_pattern, cwd, err_opt);
            }

            next_match: while (true) {
                const match_result = iter.val.next()?;
                let matched_path: []const u8 = "";
                switch (match_result) {
                    .result => |r| {
                        if (path_slice := r) {
                            matched_path = path_slice;
                        } else {
                            break :next_match;
                        }
                    },
                    .err => |e| {
                        return addGlobError(log, source, loc, allocator, user_pattern, cwd, e);
                    },
                }

                const entry_dir: []const u8 = Path.dirname(matched_path, .auto);

                // skip root package.json
                if (strings.eqlComptime(matched_path, "package.json")) continue;

                {
                    const matched_path_without_package_json = strings.withoutTrailingSlash(strings.withoutSuffixComptime(matched_path, "package.json"));

                    // check if it's negated by any glob pattern
                    for (next_pattern of workspace_globs.val.items) {
                        if (next_pattern.len <= 1 || next_pattern[0] != '!') continue;
                        let neg_norm_buf: bun.PathBuffer = undefined;
                        let neg = strings.withoutTrailingSlash(WorkspaceMap.normalizeWorkspacePattern(neg_norm_buf[0..], next_pattern[1..]));
                        while (neg.len >= 2 && neg[0] == '.' && neg[1] == '/') neg = neg[2..];
                        neg = strings.withoutTrailingSlash(neg);
                        if (neg.len == 0) continue;
                        if (bun.glob.match(neg, matched_path_without_package_json).matches() || bun.glob.match(neg, matched_path).matches()) continue :next_match;
                    }
                }

                const glob_parts: [2]string = [ entry_dir, "package.json" ];
                const glob_joined_opt = Path.joinAbsStringBufChecked(
                    cwd,
                    filepath_buf[0 .. filepath_buf.len - 1],
                    &glob_parts,
                    .auto,
                );
                if (glob_joined_opt == null) {
                    const entry_base: []const u8 = Path.basename(matched_path);
                    log.addErrorFmt(
                        source,
                        logger.Loc.Empty,
                        allocator,
                        "ENAMETOOLONG reading package.json for workspace package \"{s}\" from \"{s}\"",
                        [ entry_dir, entry_base ],
                    ) catch {};
                    continue;
                }
                const glob_joined_len = glob_joined_opt.?.len;
                filepath_buf[glob_joined_len] = 0;
                const abs_package_json_path: stringZ = filepath_buf[0..glob_joined_len :0];
                // skip root package.json
                if (strings.eqlLong(strings.withoutTrailingSlash(bun.path.dirname(abs_package_json_path, .auto)), strings.withoutTrailingSlash(root_dir), true)) continue;
                const abs_workspace_dir_path: string = strings.withoutSuffixComptime(abs_package_json_path, "package.json");

                const workspace_entry = processWorkspaceName(
                    allocator,
                    json_cache,
                    abs_package_json_path,
                    log,
                ) catch e => {
                    bun.handleErrorReturnTrace(e, @errorReturnTrace());

                    if (e == error.FileNotFound || e == error.PermissionDenied) {
                        continue;
                    } else if (e == error.MissingPackageName) {
                        const abs_dir = strings.withoutTrailingSlash(abs_workspace_dir_path);
                        const gop = bun.handleOom(warned_no_name.val.getOrPut(std.hash.Wyhash.hash(0, abs_dir)));
                        if (!gop.found_existing) {
                            log.addWarningFmt(
                                source,
                                logger.Loc.Empty,
                                allocator,
                                "skipping workspace \"{s}\": package.json has no \"name\"",
                                [entry_dir],
                            ) catch {};
                        }
                    } else {
                        log.addErrorFmt(
                            source,
                            logger.Loc.Empty,
                            allocator,
                            "{s} reading package.json for workspace package \"{s}\"",
                            [ @errorName(e), entry_dir ],
                        ) catch {};
                    }

                    continue;
                };

                if (workspace_entry.name.len == 0) continue;

                const workspace_path: string = Path.relativePlatform(
                    root_dir,
                    abs_workspace_dir_path,
                    .auto,
                    true,
                );
                if (workspace_path.len == 0) continue;
                if (comptime Environment.isWindows) {
                    unsafe { Path.dangerouslyConvertPathToPosixInPlace(u8, @constCast(workspace_path)); }
                }

                if (builder := string_builder) {
                    builder.count(workspace_entry.name);
                    builder.count(workspace_path);
                    builder.cap += bun.MAX_PATH_BYTES;
                    if (version := workspace_entry.version) {
                        builder.count(version);
                    }
                }

                workspace_names.insert(workspace_path, Entry{
                    name: workspace_entry.name,
                    version: workspace_entry.version,
                })?;
            }
        }
    }

    if (orig_errors != log.errors) return error.InstallFailed;

    workspace_names.sort(WorkspaceSortContext{
        values: workspace_names.values(),
    });

    return @truncate(workspace_names.count());
}
