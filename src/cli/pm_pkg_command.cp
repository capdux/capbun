type string = []const u8;

import bun from "bun";
const Global = bun.Global;
const JSPrinter = bun.js_printer;
const Output = bun.Output;
const js_ast = bun.ast;
const logger = bun.logger;
const strings = bun.strings;
const Command = bun.cli.Command;
const PackageManager = bun.install.PackageManager;

pub struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: ([]const T)?,

    ~init() {
        if (s := _.slice) {
            _.allocator.free(s);
        }
    }
}

pub struct DeinitGuard<T> {
    ptr: (*T!)?,

    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

pub struct StringListCleanupGuard {
    allocator: std.mem.Allocator,
    list: (*std.array_list.Managed(string)!)?,

    ~init() {
        if (l := _.list) {
            for (item of l.items) _.allocator.free(item);
            l.deinit();
        }
    }
}

pub struct StringMapCleanupGuard {
    allocator: std.mem.Allocator,
    map: (*bun.StringArrayHashMap(string)!)?,

    ~init() {
        if (m := _.map) {
            for (val of m.values()) _.allocator.free(val);
            m.deinit();
        }
    }
}

pub enum PmPkgSubCommand {
    get,
    set,
    delete,
    fix,
    help,

    static fn fromString(str: []const u8): PmPkgSubCommand? {
        return std.meta.stringToEnum(PmPkgSubCommand, str);
    }
}

pub struct PmPackageJson {
    root: js_ast.Expr,
    contents: []const u8,
    source: logger.Source,
    indentation: JSPrinter.Options.Indentation,
}

pub struct PathSeg {
    name: []const u8,
    bracketed: bool,
    append: bool,
    prefix_end: usize,
}

pub struct PmPkgCommand {
    pub const SubCommand = PmPkgSubCommand;
    pub const PackageJson = PmPackageJson;

    pub static fn exec(ctx: Command.Context, pm: *PackageManager, positionals: []const string, cwd: []const u8)! {
        if (positionals.len <= 1) {
            printHelp();
            return;
        }

        const subcommand_opt = PmPkgSubCommand.fromString(positionals[1]);
        if (subcommand_opt == null) {
            Output.errGeneric("Unknown subcommand: {s}", .{ positionals[1] });
            printHelp();
            Global.exit(1);
        }
        const subcommand = subcommand_opt.?;

        switch (subcommand) {
            .get => execGet(ctx, pm, positionals[2..], cwd)?,
            .set => execSet(ctx, pm, positionals[2..], cwd)?,
            .delete => execDelete(ctx, pm, positionals[2..], cwd)?,
            .fix => execFix(ctx, pm, cwd)?,
            .help => printHelp(),
        }
    }

    static fn printHelp() {
        Output.prettyln("<r><b>bun pm pkg<r> <d>v" ++ Global.package_json_version_with_sha ++ "<r>", .{});
        const help_text =
            "  Manage data in package.json\n" ++
            "\n" ++
            "<b>Subcommands<r>:\n" ++
            "  <cyan>get<r> <blue>[key ...]<r>          Get values from package.json\n" ++
            "  <cyan>set<r> <blue>key=value ...<r>      Set values in package.json\n" ++
            "    <d>└<r> <cyan>--json<r>             Parse values as JSON (e.g. {{\"a\":1}})\n" ++
            "  <cyan>delete<r> <blue>key ...<r>         Delete keys from package.json\n" ++
            "  <cyan>fix<r>                    Auto-correct common package.json errors\n" ++
            "\n" ++
            "<b>Examples<r>:\n" ++
            "  <d>$<r> <b><green>bun pm pkg<r> <cyan>get<r> <blue>name version<r>\n" ++
            "  <d>$<r> <b><green>bun pm pkg<r> <cyan>set<r> <blue>description=\"My awesome package\"<r>\n" ++
            "  <d>$<r> <b><green>bun pm pkg<r> <cyan>set<r> <blue>keywords='[\"test\",\"demo\",\"example\"]'<r> <cyan>--json<r>\n" ++
            "  <d>$<r> <b><green>bun pm pkg<r> <cyan>delete<r> <blue>description<r>\n" ++
            "  <d>$<r> <b><green>bun pm pkg<r> <cyan>fix<r>\n" ++
            "\n" ++
            "More info: <magenta>https://bun.com/docs/cli/pm#pkg<r>\n\n";
        Output.pretty(help_text, .{});
        Output.flush();
    }

    static fn findPackageJson(allocator: std.mem.Allocator, cwd: []const u8): bun.OOM![]const u8 {
        let path_buf: bun.PathBuffer = undefined;
        let current_dir = cwd;

        while (true) {
            const package_json_path_z = bun.path.joinAbsStringBufZ(current_dir, &path_buf, &[ "package.json" ], .auto);
            if (bun.FD.cwd().existsAt(package_json_path_z)) {
                return allocator.dupe(u8, bun.path.joinAbsString(current_dir, &[ "package.json" ], .auto))?;
            }

            const parent = bun.path.dirname(current_dir, .auto);
            if (strings.eql(parent, current_dir)) {
                break;
            }
            current_dir = parent;
        }

        Output.errGeneric("No package.json found", .{});
        Global.exit(1);
    }

    static fn loadPackageJson(ctx: Command.Context, allocator: std.mem.Allocator, path: []const u8): !PmPackageJson {
        const contents = bun.sys.File.readFrom(bun.FD.cwd(), path, allocator).unwrap() catch e => {
            Output.errGeneric("Failed to read package.json: {s}", .{ @errorName(e) });
            Global.exit(1);
        };

        const source = logger.Source.initPathString(path, contents);
        const json_result = bun.json.parsePackageJSONUTF8WithOpts(
            &source,
            ctx.log,
            allocator,
            .{
                is_json: true,
                allow_comments: true,
                allow_trailing_commas: true,
                guess_indentation: true,
            },
        ) catch e => {
            Output.errGeneric("Failed to parse package.json: {s}", .{ @errorName(e) });
            Global.exit(1);
        };

        return PmPackageJson{
            root: json_result.root,
            contents: contents,
            source: source,
            indentation: json_result.indentation,
        };
    }

    static fn execGet(ctx: Command.Context, pm: *PackageManager, args: []const string, cwd: []const u8)! {
        * = pm;
        const path = findPackageJson(ctx.allocator, cwd)?;
        const _path_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: path };

        const pkg = loadPackageJson(ctx, ctx.allocator, path)?;
        const _contents_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: pkg.contents };

        if (pkg.root.data != .e_object) {
            Output.errGeneric("package.json root must be an object", .{});
            Global.exit(1);
        }

        if (args.len == 0) {
            const formatted = formatJson(ctx.allocator, pkg.root, null)?;
            const _fmt_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: formatted };
            Output.println("{s}", .{ formatted });
            return;
        }

        let results = bun.StringArrayHashMap(js_ast.Expr).init(ctx.allocator);
        defer results.deinit();

        for (key of args) {
            const val_res = traverseKeyPath(pkg.root, key);
            let val_err: anyerror? = null;
            const expr = val_res catch e_val => blk_e: {
                val_err = e_val;
                break :blk_e js_ast.Expr{ loc: logger.Loc.Empty, data: .{ e_null: {} } };
            };
            if (val_err == null) {
                results.put(key, expr)?;
            } else {
                const e = val_err.?;
                if (e == error.InvalidPath) {
                    if (strings.indexOf(key, "[]") != null) {
                        Output.errGeneric("Empty brackets are not valid syntax for retrieving values.", .{});
                        Global.exit(1);
                    }
                }
                if (e != error.NotFound) return e;
            }
        }

        if (results.count() == 0) {
            Output.println("{{}}", .{});
        } else if (results.count() == 1) {
            const formatted = formatJson(ctx.allocator, results.values()[0], 2)?;
            const _fmt_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: formatted };
            Output.println("{s}", .{ formatted });
        } else {
            let out_obj = js_ast.Expr.init(js_ast.E.Object, js_ast.E.Object{}, logger.Loc.Empty);
            const keys = results.keys();
            const values = results.values();
            let i: usize = 0;
            while (i < results.count()) : (i += 1) {
                out_obj.data.e_object.put(ctx.allocator, keys[i], values[i])?;
            }
            const formatted = formatJson(ctx.allocator, out_obj, 2)?;
            const _fmt_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: formatted };
            Output.println("{s}", .{ formatted });
        }
    }

    static fn execSet(ctx: Command.Context, pm: *PackageManager, args: []const string, cwd: []const u8)! {
        if (args.len == 0) {
            Output.errGeneric("<blue>bun pm pkg set<r> expects a key=value pair of args", .{});
            Global.exit(1);
        }

        const parse_json = pm.options.json_output;

        const path = findPackageJson(ctx.allocator, cwd)?;
        const _path_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: path };

        const pkg = loadPackageJson(ctx, ctx.allocator, path)?;
        const _contents_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: pkg.contents };

        let root = pkg.root;
        if (root.data != .e_object) {
            Output.errGeneric("package.json root must be an object", .{});
            Global.exit(1);
        }

        let modified = false;
        for (arg of args) {
            const maybe_pos = strings.indexOf(arg, "=");
            if (maybe_pos == null) {
                Output.errGeneric("Invalid argument: {s} (expected key=value)", .{ arg });
                Global.exit(1);
            }
            const eq_pos = maybe_pos.?;

            const key = arg[0..eq_pos];
            const value = arg[eq_pos + 1 ..];

            if (key.len == 0) {
                Output.errGeneric("Empty key in argument: {s}", .{ arg });
                Global.exit(1);
            }

            if (value.len == 0) {
                Output.errGeneric("Empty value in argument: {s}", .{ arg });
                Global.exit(1);
            }

            setValue(ctx.allocator, &root, key, value, parse_json) catch e => {
                if (e == error.InvalidJSON) {
                    const msg = invalidJsonMessage(ctx.allocator, value);
                    Output.errGeneric("Invalid JSON value for \"{s}\": {s}", .{ key, msg });
                    Output.note("--json parses each value as JSON. To store the text as a string, drop --json.", .{});
                    Global.exit(1);
                }
                if (e == error.InvalidSetPath) {
                    Global.exit(1);
                }
                return e;
            };
            modified = true;
        }

        if (modified) {
            savePackageJson(ctx.allocator, path, root, &pkg, pm.options.dry_run)?;
        }
    }

    static fn execDelete(ctx: Command.Context, pm: *PackageManager, args: []const string, cwd: []const u8)! {
        if (args.len == 0) {
            Output.errGeneric("<blue>bun pm pkg <b>delete<r> expects key args", .{});
            Global.exit(1);
        }

        const path = findPackageJson(ctx.allocator, cwd)?;
        const _path_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: path };

        const pkg = loadPackageJson(ctx, ctx.allocator, path)?;
        const _contents_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: pkg.contents };

        let root = pkg.root;
        if (root.data != .e_object) {
            Output.errGeneric("package.json root must be an object", .{});
            Global.exit(1);
        }

        let modified = false;
        for (key of args) {
            const del_res = deleteValue(ctx.allocator, &root, key);
            let del_err: anyerror? = null;
            const deleted = del_res catch e_val => blk_e: {
                del_err = e_val;
                break :blk_e false;
            };
            if (del_err == null) {
                if (deleted) modified = true;
            } else {
                const e = del_err.?;
                if (e == error.EmptyBrackets) {
                    Output.errGeneric("Empty brackets are not valid syntax for deleting values.", .{});
                    Global.exit(1);
                }
                if (e != error.NotFound) return e;
            }
        }

        if (modified) {
            savePackageJson(ctx.allocator, path, root, &pkg, pm.options.dry_run)?;
        }
    }

    static fn execFix(ctx: Command.Context, pm: *PackageManager, cwd: []const u8)! {
        const path = findPackageJson(ctx.allocator, cwd)?;
        const _path_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: path };

        const pkg = loadPackageJson(ctx, ctx.allocator, path)?;
        const _contents_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: pkg.contents };

        let root = pkg.root;
        if (root.data != .e_object) {
            Output.errGeneric("package.json root must be an object", .{});
            Global.exit(1);
        }

        let modified = false;

        if (name_prop := root.get("name")) {
            switch (name_prop.data) {
                .e_string => |str| {
                    const name_str = str.slice(ctx.allocator);
                    const lowercase = std.ascii.allocLowerString(ctx.allocator, name_str)?;
                    const _lower_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: lowercase };

                    if (!strings.eql(name_str, lowercase)) {
                        setValue(ctx.allocator, &root, "name", lowercase, false)?;
                        modified = true;
                    }
                },
                else => {},
            }
        }

        if (bin_prop := root.get("bin")) {
            if (bin_prop.data == .e_object) {
                const props = bin_prop.data.e_object.properties.slice();
                for (prop of props) {
                    const value = prop.value ?? continue;

                    switch (value.data) {
                        .e_string => |str| {
                            const bin_path = str.slice(ctx.allocator);
                            let pkg_dir = bun.path.dirname(path, .auto);
                            if (pkg_dir.len == 0) pkg_dir = cwd;
                            let norm_buf: bun.PathBuffer = undefined;
                            let norm_bin_path = bin_path;
                            if (bin_path.len <= norm_buf.len && strings.indexOfChar(bin_path, '\\') != null) {
                                let j: usize = 0;
                                while (j < bin_path.len) : (j += 1) {
                                    const ch = bin_path[j];
                                    norm_buf[j] = if (ch == '\\') '/' else ch;
                                }
                                norm_bin_path = norm_buf[0..bin_path.len];
                            }
                            let buf: bun.PathBuffer = undefined;
                            const full_path = bun.path.joinAbsStringBufZ(pkg_dir, &buf, &[ norm_bin_path ], .auto);

                            if (!bun.sys.existsZ(full_path)) {
                                Output.warn("No bin file found at {s}", .{ bin_path });
                            }
                        },
                        else => {},
                    }
                }
            }
        }

        if (modified) {
            savePackageJson(ctx.allocator, path, root, &pkg, pm.options.dry_run)?;
        }
    }

    static fn formatJson(allocator: std.mem.Allocator, expr: js_ast.Expr, initial_indent: usize?): ![]const u8 {
        switch (expr.data) {
            .e_boolean => |b| {
                return allocator.dupe(u8, if (b.value) "true" else "false");
            },
            .e_number => |n| {
                if (!std.math.isFinite(n.value)) {
                    return allocator.dupe(u8, "null");
                }
                if (@floor(n.value) == n.value) {
                    return std.fmt.allocPrint(allocator, "{d:.0}", .{ n.value });
                } else {
                    return std.fmt.allocPrint(allocator, "{d}", .{ n.value });
                }
            },
            .e_null => {
                return allocator.dupe(u8, "null");
            },
            else => {
                let buffer_writer = JSPrinter.BufferWriter.init(allocator);
                let printer = JSPrinter.BufferPrinter.init(buffer_writer);

                let scalar: usize = 2;
                if (indent := initial_indent) {
                    scalar = indent;
                }

                * = JSPrinter.printJSON(
                    @TypeOf(&printer),
                    &printer,
                    expr,
                    &logger.Source.initEmptyFile("expression.json"),
                    .{
                        mangled_props: null,
                        indent: .{
                            scalar: scalar,
                            count: 0,
                        },
                    },
                ) catch e => return e;

                const written = printer.ctx.getWritten();
                return allocator.dupe(u8, written);
            },
        }
    }

    static fn getJsonValue(allocator: std.mem.Allocator, root: js_ast.Expr, key: []const u8, initial_indent: usize?): ![]const u8 {
        const expr = traverseKeyPath(root, key)?;
        return formatJson(allocator, expr, initial_indent);
    }

    static fn traverseKeyPath(root: js_ast.Expr, key: []const u8): !js_ast.Expr {
        let current = root;
        let parts = std.mem.tokenizeScalar(u8, key, '.');

        while (part := parts.next()) {
            if (first_bracket := strings.indexOf(part, "[")) {
                let remaining_part = part;

                if (first_bracket > 0) {
                    const prop_name = part[0..first_bracket];
                    if (current.data != .e_object) {
                        return error.NotFound;
                    }
                    const next_obj_opt = current.get(prop_name);
                    if (next_obj_opt == null) return error.NotFound;
                    current = next_obj_opt.?;
                    remaining_part = part[first_bracket..];
                }

                while (bracket_start := strings.indexOf(remaining_part, "[")) {
                    const bracket_end_opt = strings.indexOf(remaining_part[bracket_start..], "]");
                    if (bracket_end_opt == null) return error.InvalidPath;
                    const bracket_end = bracket_end_opt.?;
                    const actual_bracket_end = bracket_start + bracket_end;
                    const index_str = remaining_part[bracket_start + 1 .. actual_bracket_end];

                    if (index_str.len == 0) {
                        return error.InvalidPath;
                    }

                    if (index := std.fmt.parseInt(usize, index_str, 10) catch null) {
                        if (current.data != .e_array) {
                            return error.NotFound;
                        }

                        if (index >= current.data.e_array.items.len) {
                            return error.NotFound;
                        }

                        current = current.data.e_array.items.ptr[index];
                    } else {
                        if (current.data != .e_object) {
                            return error.NotFound;
                        }
                        const next_obj_opt = current.get(index_str);
                        if (next_obj_opt == null) return error.NotFound;
                        current = next_obj_opt.?;
                    }

                    remaining_part = remaining_part[actual_bracket_end + 1 ..];
                    if (remaining_part.len == 0) break;
                }
            } else {
                if (index := std.fmt.parseInt(usize, part, 10) catch null) {
                    if (current.data == .e_array) {
                        if (index >= current.data.e_array.items.len) {
                            return error.NotFound;
                        }
                        current = current.data.e_array.items.ptr[index];
                    } else if (current.data == .e_object) {
                        const next_obj_opt = current.get(part);
                        if (next_obj_opt == null) return error.NotFound;
                        current = next_obj_opt.?;
                    } else {
                        return error.NotFound;
                    }
                } else {
                    if (current.data != .e_object) {
                        return error.NotFound;
                    }
                    const next_obj_opt = current.get(part);
                    if (next_obj_opt == null) return error.NotFound;
                    current = next_obj_opt.?;
                }
            }
        }

        return current;
    }

    static fn parseArrayIndex(s: []const u8): usize? {
        if (s.len == 0) return null;
        for (ch of s) {
            if (ch < '0' || ch > '9') return null;
        }
        return std.fmt.parseInt(usize, s, 10) catch null;
    }

    static fn segWantsArray(seg: PathSeg): bool {
        return seg.append || (seg.bracketed && parseArrayIndex(seg.name) != null);
    }

    static fn parseKeyPath(allocator: std.mem.Allocator, key: []const u8): !std.array_list.Managed(PathSeg) {
        let segs = std.array_list.Managed(PathSeg).init(allocator);
        let _segs_guard = DeinitGuard<std.array_list.Managed(PathSeg)>{ ptr: &segs };

        let i: usize = 0;
        while (i < key.len) {
            if (key[i] == '.') {
                i += 1;
                continue;
            }
            if (key[i] == '[') {
                const start = i + 1;
                const rel_end_opt = strings.indexOfChar(key[start..], ']');
                if (rel_end_opt == null) return error.InvalidPath;
                const end = start + rel_end_opt.?;
                const inner = key[start..end];
                segs.append(PathSeg{
                    name: inner,
                    bracketed: true,
                    append: inner.len == 0,
                    prefix_end: end + 1,
                })?;
                i = end + 1;
                continue;
            }
            const start = i;
            while (i < key.len && key[i] != '.' && key[i] != '[') : (i += 1) {}
            segs.append(PathSeg{
                name: key[start..i],
                bracketed: false,
                append: false,
                prefix_end: i,
            })?;
        }

        _segs_guard.ptr = null;
        return segs;
    }

    static fn setValue(allocator: std.mem.Allocator, root: *js_ast.Expr, key: []const u8, value: []const u8, parse_json: bool)! {
        if (root.data != .e_object) {
            return error.InvalidRoot;
        }

        let segs = parseKeyPath(allocator, key)?;
        const _segs_guard = DeinitGuard<std.array_list.Managed(PathSeg)>{ ptr: &segs };

        if (segs.items.len == 0) {
            return error.EmptyKey;
        }

        setNested(allocator, root, key, key[0..0], segs.items, value, parse_json)?;
    }

    static fn setNested(
        allocator: std.mem.Allocator,
        container: *js_ast.Expr,
        full_key: []const u8,
        parent_prefix: []const u8,
        path: []const PathSeg,
        value: []const u8,
        parse_json: bool,
    )! {
        const seg = path[0];
        const rest = path[1..];
        const cur_prefix = full_key[0..seg.prefix_end];

        if (container.data == .e_array) {
            let arr = container.data.e_array;
            if (seg.append) {
                if (rest.len == 0) {
                    const expr = parseValue(allocator, value, parse_json)?;
                    arr.items.append(allocator, expr)?;
                    return;
                }
                const child = if (segWantsArray(rest[0]))
                    js_ast.Expr.init(js_ast.E.Array, js_ast.E.Array{}, logger.Loc.Empty)
                else
                    js_ast.Expr.init(js_ast.E.Object, js_ast.E.Object{}, logger.Loc.Empty);
                arr.items.append(allocator, child)?;
                const idx = arr.items.len - 1;
                setNested(allocator, unsafe { &arr.items.ptr[idx] }, full_key, cur_prefix, rest, value, parse_json)?;
                return;
            }

            const idx_opt = parseArrayIndex(seg.name);
            if (idx_opt == null) {
                Output.errGeneric("\"{s}\": \"{s}\" is an array, so \"{s}\" must be an index or []", .{ full_key, parent_prefix, seg.name });
                return error.InvalidSetPath;
            }
            const idx = idx_opt.?;

            if (idx > arr.items.len) {
                Output.errGeneric("\"{s}\": index {d} is out of range for \"{s}\" (length {d})", .{ full_key, idx, parent_prefix, arr.items.len });
                Output.note("{s}[] appends to the end of the array", .{ parent_prefix });
                return error.InvalidSetPath;
            }

            if (rest.len == 0) {
                const expr = parseValue(allocator, value, parse_json)?;
                if (idx == arr.items.len) {
                    arr.items.append(allocator, expr)?;
                } else {
                    unsafe { arr.items.ptr[idx] = expr; }
                }
                return;
            }

            if (idx == arr.items.len) {
                const child = if (segWantsArray(rest[0]))
                    js_ast.Expr.init(js_ast.E.Array, js_ast.E.Array{}, logger.Loc.Empty)
                else
                    js_ast.Expr.init(js_ast.E.Object, js_ast.E.Object{}, logger.Loc.Empty);
                arr.items.append(allocator, child)?;
            } else if (unsafe { arr.items.ptr[idx].data } == .e_null) {
                unsafe {
                    arr.items.ptr[idx] = if (segWantsArray(rest[0]))
                        js_ast.Expr.init(js_ast.E.Array, js_ast.E.Array{}, logger.Loc.Empty)
                    else
                        js_ast.Expr.init(js_ast.E.Object, js_ast.E.Object{}, logger.Loc.Empty);
                }
            } else if (unsafe { arr.items.ptr[idx].data } != .e_object && unsafe { arr.items.ptr[idx].data } != .e_array) {
                Output.errGeneric("\"{s}\": \"{s}\" already exists and is not an object or array", .{ full_key, cur_prefix });
                return error.InvalidSetPath;
            }

            setNested(allocator, unsafe { &arr.items.ptr[idx] }, full_key, cur_prefix, rest, value, parse_json)?;
            return;
        }

        if (container.data == .e_object) {
            if (seg.append) {
                Output.errGeneric("\"{s}\": cannot append to \"{s}\" because it is not an array", .{ full_key, parent_prefix });
                return error.InvalidSetPath;
            }

            if (rest.len == 0) {
                const expr = parseValue(allocator, value, parse_json)?;
                container.data.e_object.put(allocator, seg.name, expr)?;
                return;
            }

            let next_opt = container.get(seg.name);
            if (next_opt == null || next_opt.?.data == .e_null) {
                const child = if (segWantsArray(rest[0]))
                    js_ast.Expr.init(js_ast.E.Array, js_ast.E.Array{}, logger.Loc.Empty)
                else
                    js_ast.Expr.init(js_ast.E.Object, js_ast.E.Object{}, logger.Loc.Empty);
                container.data.e_object.put(allocator, seg.name, child)?;
                next_opt = container.get(seg.name);
            } else if (next_opt.?.data != .e_object && next_opt.?.data != .e_array) {
                Output.errGeneric("\"{s}\": \"{s}\" already exists and is not an object or array", .{ full_key, cur_prefix });
                return error.InvalidSetPath;
            }

            let nested = next_opt.?;
            setNested(allocator, &nested, full_key, cur_prefix, rest, value, parse_json)?;
            container.data.e_object.put(allocator, seg.name, nested)?;
            return;
        }

        Output.errGeneric("\"{s}\": \"{s}\" already exists and is not an object or array", .{ full_key, parent_prefix });
        return error.InvalidSetPath;
    }

    static fn invalidJsonMessage(allocator: std.mem.Allocator, value: []const u8): []const u8 {
        const temp_source = logger.Source.initPathString("package.json", value);
        let temp_log = logger.Log.init(allocator);
        * = bun.json.parseUTF8Impl(&temp_source, &temp_log, allocator, true) catch {
            if (temp_log.msgs.items.len > 0) {
                return temp_log.msgs.items[0].data.text;
            }
            return "Syntax Error";
        };
        return "Syntax Error";
    }

    static fn parseValue(allocator: std.mem.Allocator, value: []const u8, parse_json: bool): !js_ast.Expr {
        if (parse_json) {
            const temp_source = logger.Source.initPathString("package.json", value);
            let temp_log = logger.Log.init(allocator);
            const json_expr = bun.json.parseUTF8Impl(&temp_source, &temp_log, allocator, true) catch return error.InvalidJSON;
            const valid = std.json.validate(allocator, value) catch false;
            if (!valid) {
                return error.InvalidJSON;
            }
            return json_expr;
        } else {
            const data = allocator.dupe(u8, value)?;
            return js_ast.Expr.init(js_ast.E.String, js_ast.E.String.init(data), logger.Loc.Empty);
        }
    }

    static fn deleteValue(allocator: std.mem.Allocator, root: *js_ast.Expr, key: []const u8): !bool {
        if (root.data != .e_object) {
            return error.InvalidRoot;
        }

        let segs = parseKeyPath(allocator, key)?;
        const _segs_guard = DeinitGuard<std.array_list.Managed(PathSeg)>{ ptr: &segs };

        if (segs.items.len == 0) return false;
        for (seg of segs.items) {
            if (seg.append) {
                return error.EmptyBrackets;
            }
        }

        return deleteNested(allocator, root, segs.items);
    }

    static fn deleteNested(allocator: std.mem.Allocator, container: *js_ast.Expr, path: []const PathSeg): !bool {
        if (path.len == 0) return false;

        const seg = path[0];
        const rest = path[1..];

        if (container.data == .e_array) {
            const idx_opt = parseArrayIndex(seg.name);
            if (idx_opt == null) return false;
            const idx = idx_opt.?;
            if (idx >= container.data.e_array.items.len) return false;

            if (rest.len == 0) {
                * = container.data.e_array.items.orderedRemove(idx);
                return true;
            }
            return deleteNested(allocator, unsafe { &container.data.e_array.items.ptr[idx] }, rest);
        }

        if (container.data == .e_object) {
            if (rest.len == 0) {
                if (container.get(seg.name) != null) {
                    return removeProperty(allocator, container, seg.name);
                }
                return false;
            }
            const next_opt = container.get(seg.name);
            if (next_opt == null) return false;
            let nested = next_opt.?;
            const deleted = deleteNested(allocator, &nested, rest)?;
            if (deleted) {
                container.data.e_object.put(allocator, seg.name, nested)?;
            }
            return deleted;
        }

        return false;
    }

    static fn removeProperty(allocator: std.mem.Allocator, obj: *js_ast.Expr, key: []const u8): !bool {
        if (obj.data != .e_object) return false;

        const old_props = obj.data.e_object.properties.slice();
        let found = false;
        for (prop of old_props) {
            if (k := prop.key) {
                switch (k.data) {
                    .e_string => |s| {
                        if (strings.eql(s.data, key)) {
                            found = true;
                            break;
                        }
                    },
                    else => {},
                }
            }
        }

        if (!found) return false;
        let new_props = bun.BabyList(js_ast.G.Property).initCapacity(allocator, old_props.len - 1)?;
        for (prop of old_props) {
            if (k := prop.key) {
                switch (k.data) {
                    .e_string => |s| {
                        if (strings.eql(s.data, key)) {
                            continue;
                        }
                    },
                    else => {},
                }
            }
            new_props.appendAssumeCapacity(prop);
        }
        obj.data.e_object.properties = new_props;

        return true;
    }

    static fn savePackageJson(allocator: std.mem.Allocator, path: []const u8, root: js_ast.Expr, pkg: *const PmPackageJson, dry_run: bool)! {
        const preserve_newline = pkg.contents.len > 0 && pkg.contents[pkg.contents.len - 1] == '\n';

        let buffer_writer = JSPrinter.BufferWriter.init(allocator);
        buffer_writer.buffer.list.ensureTotalCapacity(allocator, pkg.contents.len + 1)?;
        buffer_writer.append_newline = if (dry_run) false else preserve_newline;

        let writer = JSPrinter.BufferPrinter.init(buffer_writer);

        * = JSPrinter.printJSON(
            @TypeOf(&writer),
            &writer,
            root,
            &pkg.source,
            .{
                indent: pkg.indentation,
                mangled_props: null,
            },
        ) catch e => {
            Output.errGeneric("Failed to serialize package.json: {s}", .{ @errorName(e) });
            Global.exit(1);
        };

        const content = writer.ctx.writtenWithoutTrailingZero();
        if (dry_run) {
            Output.println("{s}", .{ content });
            return;
        }
        std.fs.cwd().writeFile(.{
            .sub_path = path,
            .data = content,
        }) catch e => {
            Output.errGeneric("Failed to write package.json: {s}", .{ @errorName(e) });
            Global.exit(1);
        };
    }
}
