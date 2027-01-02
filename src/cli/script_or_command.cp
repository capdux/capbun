//! Disambiguates whether an argument after leading flags is a subcommand or a flag value.
//! Ported from `bun-ref/src/cli/script_or_command.rs`.

import std from "std";
import bun from "bun";
import Arguments from "./Arguments.zig";
import CommandTagMod from "../options_types/CommandTag.zig";
import resolve_path from "../paths/resolve_path.zig";
import Install from "../install/install.zig";

const Tag = CommandTagMod.Tag;
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const clap = bun.clap;
const logger = bun.logger;
const strings = bun.strings;
const PackageManager = Install.PackageManager;

/// What `commandAfterFlags` has found.
pub let name_after_flags: ([]const u8)? = null;

/// How many of `positionals`, which are arguments of this process, stand before the command.
/// In `bun --preload a.ts compile`, the parser of `compile` doesn't know that `a.ts` is the value of a flag.
pub fn countBeforeCommand(positionals: []const []const u8): usize {
    if (cmd := name_after_flags) {
        let i: usize = 0;
        while (i < positionals.len) : (i += 1) {
            if (slicePtrEql(cmd, positionals[i])) return i;
        }
    }
    return 0;
}

/// Whether `long`, a part of an argument of this process, is a flag of `bun` before the command, as in `bun --smol compile`.
pub fn isFlagOfBunBeforeCommand(long: []const u8): bool {
    if (valuesOfLong(long) == null) return false;
    const args = bun.argv;
    const split_at = placeOfFirstWord(args) ?? 0;
    const long_addr = unsafe { @intFromPtr(long.ptr) };
    let i: usize = 0;
    while (i < split_at) : (i += 1) {
        const arg: []const u8 = args[i];
        const start = unsafe { @intFromPtr(arg.ptr) };
        const end = start + arg.len;
        if (long_addr >= start && long_addr <= end) return true;
    }
    return false;
}

const ShortAlias = struct {
    from: []const u8,
    to: []const u8,
};

const node_short_aliases: [1]ShortAlias = [
    ShortAlias{ from: "-pe", to: "-p" },
];

const runnable_extensions: [8][]const u8 = [
    ".tsx",
    ".ts",
    ".jsx",
    ".cts",
    ".cjs",
    ".js",
    ".mjs",
    ".mts",
];

fn slicePtrEql(a: []const u8, b: []const u8): bool {
    return a.len == b.len && unsafe { @intFromPtr(a.ptr) == @intFromPtr(b.ptr) };
}

fn isPackagePath(path: []const u8): bool {
    if (std.fs.path.isAbsolute(path)) return false;
    if (strings.hasPrefixComptime(path, "./") || strings.hasPrefixComptime(path, "../")) return false;
    if (strings.eqlComptime(path, ".") || strings.eqlComptime(path, "..")) return false;
    if (comptime Environment.isWindows) {
        if (strings.hasPrefixComptime(path, ".\\") || strings.hasPrefixComptime(path, "..\\")) return false;
    }
    return true;
}

pub fn looksLikeRunEntrypoint(arg: []const u8): bool {
    if (arg.len == 0 || arg[0] == '-') return false;
    if (!isPackagePath(arg)) return true;
    const base = std.fs.path.basename(arg);
    return std.mem.indexOfScalar(u8, base, '.') != null;
}

/// The command that `name` spells, or `.AutoCommand`.
pub fn commandNamed(name: []const u8): Tag {
    const RootCommandMatcher = strings.ExactSizeMatcher(12);
    const cmd_m = RootCommandMatcher.match(name);
    if (cmd_m == RootCommandMatcher.case("init")) return .InitCommand;
    if (cmd_m == RootCommandMatcher.case("build") || cmd_m == RootCommandMatcher.case("bun") || cmd_m == RootCommandMatcher.case("compile")) return .BuildCommand;
    if (cmd_m == RootCommandMatcher.case("check")) return .CheckCommand;
    if (cmd_m == RootCommandMatcher.case("discord")) return .DiscordCommand;
    if (cmd_m == RootCommandMatcher.case("upgrade")) return .UpgradeCommand;
    if (cmd_m == RootCommandMatcher.case("completions")) return .InstallCompletionsCommand;
    if (cmd_m == RootCommandMatcher.case("getcompletes")) return .GetCompletionsCommand;
    if (cmd_m == RootCommandMatcher.case("link")) return .LinkCommand;
    if (cmd_m == RootCommandMatcher.case("unlink")) return .UnlinkCommand;
    if (cmd_m == RootCommandMatcher.case("x")) return .BunxCommand;
    if (cmd_m == RootCommandMatcher.case("repl")) return .ReplCommand;
    if (cmd_m == RootCommandMatcher.case("i") || cmd_m == RootCommandMatcher.case("install")) {
        for (arg of bun.argv) {
            if (arg.len > 0 && (strings.eqlComptime(arg, "-g") || strings.eqlComptime(arg, "--global"))) {
                return .AddCommand;
            }
        }
        return .InstallCommand;
    }
    if (cmd_m == RootCommandMatcher.case("ci")) return .InstallCommand;
    if (cmd_m == RootCommandMatcher.case("c") || cmd_m == RootCommandMatcher.case("create")) return .CreateCommand;
    if (cmd_m == RootCommandMatcher.case("test")) return .TestCommand;
    if (cmd_m == RootCommandMatcher.case("pm")) return .PackageManagerCommand;
    if (cmd_m == RootCommandMatcher.case("add") || cmd_m == RootCommandMatcher.case("a")) return .AddCommand;
    if (cmd_m == RootCommandMatcher.case("update") || cmd_m == RootCommandMatcher.case("up")) return .UpdateCommand;
    if (cmd_m == RootCommandMatcher.case("patch")) return .PatchCommand;
    if (cmd_m == RootCommandMatcher.case("patch-commit")) return .PatchCommitCommand;
    if (cmd_m == RootCommandMatcher.case("r") || cmd_m == RootCommandMatcher.case("remove") || cmd_m == RootCommandMatcher.case("rm") || cmd_m == RootCommandMatcher.case("uninstall")) return .RemoveCommand;
    if (cmd_m == RootCommandMatcher.case("run")) return .RunCommand;
    if (cmd_m == RootCommandMatcher.case("help")) return .HelpCommand;
    if (cmd_m == RootCommandMatcher.case("exec")) return .ExecCommand;
    if (cmd_m == RootCommandMatcher.case("outdated")) return .OutdatedCommand;
    if (cmd_m == RootCommandMatcher.case("publish")) return .PublishCommand;
    if (cmd_m == RootCommandMatcher.case("audit")) return .AuditCommand;
    if (cmd_m == RootCommandMatcher.case("info")) return .InfoCommand;
    if (cmd_m == RootCommandMatcher.case("deploy") || cmd_m == RootCommandMatcher.case("cloud") || cmd_m == RootCommandMatcher.case("config") || cmd_m == RootCommandMatcher.case("use") || cmd_m == RootCommandMatcher.case("auth") || cmd_m == RootCommandMatcher.case("login") || cmd_m == RootCommandMatcher.case("logout")) return .ReservedCommand;
    if (cmd_m == RootCommandMatcher.case("whoami") || cmd_m == RootCommandMatcher.case("list")) return .PackageManagerCommand;
    if (cmd_m == RootCommandMatcher.case("why")) return .WhyCommand;
    if (cmd_m == RootCommandMatcher.case("dedupe")) return .DedupeCommand;
    if (cmd_m == RootCommandMatcher.case("prune")) return .PruneCommand;
    if (cmd_m == RootCommandMatcher.case("fuzzilli")) return if (Environment.enable_fuzzilli) .FuzzilliCommand else .AutoCommand;
    return .AutoCommand;
}

/// What the flag of `bun` takes for a short option letter.
pub fn valuesOfShort(short: u8): clap.Values? {
    for (param of Arguments.auto_params) {
        if (s := param.names.short) {
            if (s == short) return param.takes_value;
        }
    }
    return null;
}

/// What the flag of `bun` takes for a long option name (without leading `--`).
pub fn valuesOfLong(long: []const u8): clap.Values? {
    for (param of Arguments.auto_params) {
        if (param.names.matchesLong(long)) return param.takes_value;
    }
    return null;
}

fn placeOfShortWithValue(shorts: []const u8): usize? {
    let at: usize = 0;
    while (at < shorts.len) : (at += 1) {
        if (v := valuesOfShort(shorts[at])) {
            if (v == .one || v == .many) return at;
            if (v == .one_optional) return null;
        } else {
            return null;
        }
    }
    return null;
}

/// Whether `flag` is one of `bun`'s that has its value in the argument after it.
pub fn hasValueInNextArgument(flag: []const u8): bool {
    let resolved = flag;
    for (alias of node_short_aliases) {
        if (strings.eql(flag, alias.from)) {
            resolved = alias.to;
            break;
        }
    }
    if (strings.hasPrefixComptime(resolved, "--")) {
        if (v := valuesOfLong(resolved[2..])) {
            return v == .one || v == .many;
        }
        return false;
    }
    if (resolved.len > 1 && resolved[0] == '-') {
        const shorts = resolved[1..];
        if (at := placeOfShortWithValue(shorts)) {
            return at + 1 == shorts.len;
        }
    }
    return false;
}

fn shortWithValue(flag: []const u8): u8? {
    if (strings.hasPrefixComptime(flag, "--")) return null;
    if (flag.len > 1 && flag[0] == '-') {
        const shorts = flag[1..];
        if (at := placeOfShortWithValue(shorts)) {
            return shorts[at];
        }
    }
    return null;
}

fn nameOf(flag: []const u8): []const u8 {
    if (eq := std.mem.indexOfScalar(u8, flag, '=')) {
        return flag[0..eq];
    }
    return flag;
}

fn evaluates(flag: []const u8): bool {
    const n = nameOf(flag);
    if (strings.eqlComptime(n, "--eval") || strings.eqlComptime(n, "--print")) return true;
    if (s := shortWithValue(flag)) {
        return s == 'e' || s == 'p';
    }
    return false;
}

fn hasFlag(command: []const u8, flag: []const u8): bool {
    if (strings.eqlComptime(command, "check")) {
        if (s := shortWithValue(flag)) return s == 'p';
    }
    return false;
}

/// Where the first of `args` is that is neither a flag of `bun` nor the value of one.
pub fn placeOfFirstWord(args: []const [:0]const u8): usize? {
    let at: usize = 1;
    while (at < args.len) {
        const arg: []const u8 = args[at];
        if (arg.len == 0 || arg[0] != '-' || strings.eqlComptime(arg, "-")) {
            return at;
        }
        if (strings.eqlComptime(arg, "--")) {
            return if (at + 1 < args.len) at + 1 else null;
        }
        const is_of_next = at + 1 < args.len && hasFlag(args[at + 1], arg);
        if (evaluates(arg) && !is_of_next) {
            return null;
        }
        if (hasValueInNextArgument(arg) && !is_of_next && at + 1 < args.len) {
            at += 2;
        } else {
            at += 1;
        }
    }
    return null;
}

fn isBuildOnlyWithValue(long: []const u8): bool {
    const build_params: []const Arguments.ParamType = &Arguments.build_only_params;
    for (param of build_params) {
        if (param.names.matchesLong(long)) {
            return param.takes_value == .one || param.takes_value == .many;
        }
    }
    return false;
}

struct WithoutValuesIter {
    args: []const [:0]const u8,
    i: usize = 0,

    fn next(*_): ([]const u8)? {
        if (_.i >= _.args.len) return null;
        const arg: []const u8 = _.args[_.i];
        if (strings.eqlComptime(arg, "--")) return null;
        _.i += 1;
        if (hasValueInNextArgument(arg) || (strings.hasPrefixComptime(arg, "--") && isBuildOnlyWithValue(arg[2..]))) {
            if (_.i < _.args.len) _.i += 1;
        }
        return arg;
    }
}

fn afterOptions(args: []const [:0]const u8): []const [:0]const u8 {
    const start = 1 + bun.bun_options_argc;
    if (start >= args.len) return args[args.len..];
    return args[start..];
}

fn argvSliceEql(a: []const [:0]const u8, b: []const [:0]const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (!strings.eql(a[i], b[i])) return false;
    }
    return true;
}

fn typed(args: []const [:0]const u8): []const [:0]const u8 {
    let t = afterOptions(args);
    const opts_end = args.len - t.len;
    if (opts_end > 1) {
        const options = args[1..opts_end];
        while (t.len >= options.len && argvSliceEql(t[0..options.len], options)) {
            t = t[options.len..];
        }
    }
    return t;
}

fn hasLibrary(args: []const [:0]const u8): bool {
    let it = WithoutValuesIter{ args: args };
    while (arg := it.next()) {
        if (strings.eqlComptime(nameOf(arg), "--library")) return true;
    }
    return false;
}

fn namesPackages(before: []const [:0]const u8): bool {
    let it = WithoutValuesIter{ args: afterOptions(before) };
    while (flag := it.next()) {
        const n = nameOf(flag);
        if (strings.eqlComptime(n, "--filter") || strings.eqlComptime(n, "--workspaces")) return true;
        if (s := shortWithValue(flag)) {
            if (s == 'F') return true;
        }
    }
    return false;
}

fn choosesPackages(before: []const [:0]const u8): bool {
    if (!namesPackages(before)) return false;
    let it = WithoutValuesIter{ args: afterOptions(before) };
    while (flag := it.next()) {
        if (strings.eqlComptime(flag, "--parallel") || strings.eqlComptime(flag, "--sequential")) return false;
    }
    return true;
}

pub fn isLongFlagAboutScripts(name: []const u8): bool {
    return strings.eqlComptime(name, "filter") ||
        strings.eqlComptime(name, "workspaces") ||
        strings.eqlComptime(name, "parallel") ||
        strings.eqlComptime(name, "sequential") ||
        strings.eqlComptime(name, "if-present");
}

fn isAboutScripts(flag: []const u8): bool {
    const n = nameOf(flag);
    if (strings.hasPrefixComptime(n, "--")) {
        return isLongFlagAboutScripts(n[2..]);
    }
    if (s := shortWithValue(flag)) {
        return s == 'F';
    }
    return false;
}

fn asksVersion(flag: []const u8): bool {
    const n = nameOf(flag);
    if (strings.hasPrefixComptime(n, "--")) {
        const long = n[2..];
        return strings.eqlComptime(long, "version") || strings.eqlComptime(long, "revision");
    }
    if (n.len > 1 && n[0] == '-') {
        let i: usize = 1;
        while (i < n.len) : (i += 1) {
            if (v := valuesOfShort(n[i])) {
                if (v != .none) break;
                if (n[i] == 'v') return true;
            } else {
                break;
            }
        }
    }
    return false;
}

fn isForeignFlag(arg: []const u8): bool {
    if (nameOf(arg).len != arg.len) return false;
    if (strings.hasPrefixComptime(arg, "--")) {
        const long = arg[2..];
        return long.len > 0 && valuesOfLong(long) == null;
    }
    if (arg.len > 1 && arg[0] == '-') {
        if (shortWithValue(arg) != null) return false;
        let i: usize = 1;
        while (i < arg.len) : (i += 1) {
            if (valuesOfShort(arg[i]) == null) return true;
        }
    }
    return false;
}

fn ownFlag(command: []const u8, flag: []const u8): Arguments.ParamType? {
    const tag = commandNamed(command);
    const flags: []const Arguments.ParamType = if (tag == .TestCommand)
        &Arguments.test_only_params
    else if (tag == .BuildCommand)
        &Arguments.build_only_params
    else
        return null;

    const n = nameOf(flag);
    if (strings.hasPrefixComptime(n, "--")) {
        const long = n[2..];
        const auto_val = valuesOfLong(long);
        for (param of flags) {
            if (param.names.matchesLong(long)) {
                if (v := auto_val) {
                    if (v != param.takes_value) return param;
                } else {
                    return param;
                }
            }
        }
        return null;
    }
    if (n.len > 1 && n[0] == '-') {
        let target_short: u8? = null;
        let i: usize = 1;
        while (i < n.len) : (i += 1) {
            const v_opt = valuesOfShort(n[i]);
            if (v_opt == null || v_opt.? != .none) {
                target_short = n[i];
                break;
            }
        }
        if (sh := target_short) {
            for (param of flags) {
                if (ps := param.names.short) {
                    if (ps == sh) return param;
                }
            }
        }
    }
    return null;
}

fn isPmSwitch(flag: []const u8): bool {
    if (!strings.hasPrefixComptime(flag, "--")) return false;
    const n = nameOf(flag);
    if (n.len != flag.len) return false;
    const long = n[2..];
    for (param of PackageManager.CommandLineArguments.add_params) {
        if (param.takes_value == .none && param.names.matchesLong(long)) return true;
    }
    return false;
}

fn tagOfForFind(name: []const u8): Tag {
    const t = commandNamed(name);
    if (t == .AddCommand) return .InstallCommand;
    return t;
}

fn findNameOf(first: []const u8, args: []const [:0]const u8, pkgs: bool): ([]const u8)? {
    const command = tagOfForFind(first);
    const manages_packages = command.isNPMRelated() || command == .InfoCommand || command == .WhyCommand;

    let counts_again = if (command == .AutoCommand || command == .ReservedCommand || command == .CreateCommand)
        false
    else
        (!pkgs || manages_packages);

    let before: []const u8 = "";
    let name: ([]const u8)? = null;
    let i: usize = 1;
    while (i < args.len) : (i += 1) {
        const arg: []const u8 = args[i];
        const can_have_val_before = manages_packages && (isForeignFlag(before) || brk: {
            if (s := shortWithValue(before)) {
                break :brk s != 'F';
            }
            break :brk false;
        });

        if (arg.len == 0) {
            // It names nothing.
        } else if ((strings.eqlComptime(before, "-c") || strings.eqlComptime(before, "--config")) && commandNamed(arg) == .AutoCommand) {
            name = first;
        } else if (arg[0] != '-' || strings.eqlComptime(arg, "-")) {
            if (slicePtrEql(arg, first) || (counts_again && tagOfForFind(arg) == command)) {
                return arg;
            }
            if (!can_have_val_before || isPmSwitch(before)) {
                return name;
            }
            if (isForeignFlag(before)) {
                let before_typed = false;
                for (ta of typed(args)) {
                    if (slicePtrEql(ta, before)) {
                        before_typed = true;
                        break;
                    }
                }
                if (before_typed) {
                    name = first;
                }
            }
        } else {
            const can_have_val_arg = manages_packages && (isForeignFlag(arg) || brk: {
                if (s := shortWithValue(arg)) {
                    break :brk s != 'F';
                }
                break :brk false;
            });
            let arg_has_value = false;
            if (own := ownFlag(first, arg)) {
                if ((own.takes_value == .one || own.takes_value == .many) && nameOf(arg).len == arg.len) {
                    if (strings.hasPrefixComptime(arg, "--")) {
                        arg_has_value = true;
                    } else if (os := own.names.short) {
                        if (arg.len > 0 && arg[arg.len - 1] == os) {
                            arg_has_value = true;
                        }
                    }
                }
            } else {
                arg_has_value = hasValueInNextArgument(arg) && !can_have_val_arg;
            }

            if (arg_has_value) {
                if (i + 1 < args.len) i += 1;
            } else if (manages_packages && nameOf(arg).len == arg.len) {
                if (sv := shortWithValue(arg)) {
                    if (sv == 'p') {
                        const has_code = i + 1 < args.len && args[i + 1].len > 0 && args[i + 1][0] != '-';
                        if (!has_code || !hasValueInNextArgument(arg)) {
                            name = first;
                        }
                    }
                }
            }

            if (counts_again) {
                if (evaluates(arg) && !can_have_val_arg && ownFlag(first, arg) == null) {
                    counts_again = false;
                }
            }
        }
        before = arg;
    }
    return name;
}

fn workingDirectory(buf: *bun.PathBuffer): []const u8 {
    const res = bun.sys.getcwd(buf);
    if (res == .result) return res.result;
    return "";
}

fn directoryOfCwd(given: []const u8, out_buf: *bun.PathBuffer): []const u8 {
    let cwd_buf: bun.PathBuffer = undefined;
    const base: []const u8 = if (std.fs.path.isAbsolute(given)) "/" else workingDirectory(&cwd_buf);
    let parts: [1][]const u8 = [given];
    if (joined := resolve_path.joinAbsStringBufChecked(base, out_buf[0 .. out_buf.len - 1], &parts, .auto)) {
        out_buf[joined.len] = 0;
        return out_buf[0..joined.len];
    }
    const copy_len = @min(base.len, out_buf.len - 1);
    @memcpy(out_buf[0..copy_len], base[0..copy_len]);
    out_buf[copy_len] = 0;
    return out_buf[0..copy_len];
}

fn cwdAmong(args: []const [:0]const u8): ([]const u8)? {
    let i: usize = args.len;
    while (i > 0) {
        i -= 1;
        const arg: []const u8 = args[i];
        if (strings.eqlComptime(arg, "--cwd")) {
            if (i + 1 < args.len) return args[i + 1];
        } else if (strings.hasPrefixComptime(arg, "--cwd=")) {
            return arg[6..];
        }
    }
    return null;
}

fn joinBelowZ(dir: []const u8, parts: []const []const u8, out_buf: *bun.PathBuffer): ([:0]const u8)? {
    let rel_buf: bun.PathBuffer = undefined;
    let rel_len: usize = 0;
    for (p of parts) {
        if (rel_len + p.len >= rel_buf.len) return null;
        @memcpy(rel_buf[rel_len .. rel_len + p.len], p);
        rel_len += p.len;
    }
    let rel_parts: [1][]const u8 = [rel_buf[0..rel_len]];
    if (joined := resolve_path.joinAbsStringBufChecked(dir, out_buf[0 .. out_buf.len - 1], &rel_parts, .auto)) {
        out_buf[joined.len] = 0;
        return out_buf[0..joined.len :0];
    }
    return null;
}

fn entryKind(dir: []const u8, parts: []const []const u8): bun.sys.ExistsAtType? {
    let buf: bun.PathBuffer = undefined;
    const path_z = joinBelowZ(dir, parts, &buf);
    if (path_z == null) return null;
    const res = bun.sys.existsAtType(bun.FD.cwd(), path_z.?);
    if (res == .result) return res.result;
    return null;
}

fn isRunnableFile(name: []const u8, cwd: []const u8): bool {
    let p1: [1][]const u8 = [name];
    if (kind := entryKind(cwd, &p1)) {
        if (kind == .file) return true;
        if (kind == .directory) {
            let pkg_p: [2][]const u8 = [ name, "/package.json" ];
            if (pk := entryKind(cwd, &pkg_p)) {
                if (pk == .file) return true;
            }
            for (ext of runnable_extensions) {
                let idx_p: [3][]const u8 = [ name, "/index", ext ];
                if (ik := entryKind(cwd, &idx_p)) {
                    if (ik == .file) return true;
                }
            }
        }
    }
    for (ext of runnable_extensions) {
        let ep: [2][]const u8 = [ name, ext ];
        if (ek := entryKind(cwd, &ep)) {
            if (ek == .file) return true;
        }
    }
    return false;
}

fn parentDir(dir: []const u8): ([]const u8)? {
    if (p := std.fs.path.dirname(dir)) {
        if (p.len < dir.len) return p;
    }
    return null;
}

fn isFileOrExecutable(name: []const u8, cwd: []const u8): bool {
    if (strings.eqlComptime(name, "check")) return false;
    if (isRunnableFile(name, cwd)) return true;
    let dir = cwd;
    while (true) {
        if (comptime Environment.isWindows) {
            const suffixes: [3][]const u8 = [ ".bunx", ".exe", ".cmd" ];
            for (suf of suffixes) {
                let p: [3][]const u8 = [ "node_modules/.bin/", name, suf ];
                if (entryKind(dir, &p) != null) return true;
            }
        } else {
            let p: [2][]const u8 = [ "node_modules/.bin/", name ];
            if (entryKind(dir, &p) != null) return true;
        }
        const parent = parentDir(dir);
        if (parent == null) return false;
        dir = parent.?;
    }
}

fn withoutTrailingSlash(s: []const u8): []const u8 {
    if (s.len > 1 && (s[s.len - 1] == '/' || s[s.len - 1] == '\\')) {
        return s[0 .. s.len - 1];
    }
    return s;
}

fn readPackageJson(path_z: [:0]const u8, allocator: std.mem.Allocator): ([]u8)? {
    const flags: i32 = bun.O.RDONLY | (if (comptime Environment.isPosix) bun.O.NONBLOCK else 0);
    const open_res = bun.sys.openat(bun.FD.cwd(), path_z, flags, 0);
    if (open_res != .result) return null;
    const fd = open_res.result;
    defer fd.close();

    const stat_res = bun.sys.fstat(fd);
    if (stat_res != .result) return null;
    const st = stat_res.result;
    if (bun.S.ISDIR(st.mode)) return null;
    const max_pkg_size: u64 = 536870912;
    if (!bun.S.ISREG(st.mode) || st.size < 0 || @as(u64, @intCast(st.size)) >= max_pkg_size) {
        return allocator.alloc(u8, 0) catch null;
    }
    const f = std.fs.File{ handle: fd.cast() };
    return f.readToEndAlloc(allocator, max_pkg_size) catch null;
}

struct NearestPkg {
    dir: []const u8,
    path: []const u8,
    contents: []u8,
}

fn nearestPackageJson(start_dir: []const u8, path_buf: *bun.PathBuffer, allocator: std.mem.Allocator): NearestPkg? {
    let dir = start_dir;
    let p_parts: [1][]const u8 = ["package.json"];
    while (true) {
        if (path_z := joinBelowZ(dir, &p_parts, path_buf)) {
            if (contents := readPackageJson(path_z, allocator)) {
                return NearestPkg{
                    dir: withoutTrailingSlash(dir),
                    path: path_z,
                    contents: contents,
                };
            }
        }
        const parent = parentDir(dir);
        if (parent == null) return null;
        dir = parent.?;
    }
}

fn containsQuoted(haystack: []const u8, quote: u8, name: []const u8): bool {
    if (haystack.len < name.len + 2) return false;
    let i: usize = 0;
    while (i + name.len + 2 <= haystack.len) : (i += 1) {
        if (haystack[i] == quote && haystack[i + 1 + name.len] == quote) {
            if (strings.eql(haystack[i + 1 .. i + 1 + name.len], name)) return true;
        }
    }
    return false;
}

fn hasScript(name: []const u8, path: []const u8, contents: []const u8, allocator: std.mem.Allocator): bool {
    if (!containsQuoted(contents, '"', name) &&
        !containsQuoted(contents, '\'', name) &&
        !strings.containsComptime(contents, "\\u") &&
        !strings.containsComptime(contents, "\\x"))
    {
        return false;
    }
    bun.ast.Expr.Data.Store.create();
    bun.ast.Stmt.Data.Store.create();
    defer {
        bun.ast.Stmt.Data.Store.reset();
        bun.ast.Expr.Data.Store.reset();
    }
    let log = logger.Log.init(allocator);
    defer log.deinit();
    const source = logger.Source.initPathString(path, contents);
    const expr = bun.json.parsePackageJSONUTF8(&source, &log, allocator) catch return false;
    if (scripts_prop := expr.asProperty("scripts")) {
        if (script_prop := scripts_prop.expr.asProperty(name)) {
            return script_prop.expr.data == .e_string;
        }
    }
    return false;
}

fn matchesScriptIn(candidate: []const u8, dir: []const u8, prefix: []const u8, name: []const u8): bool {
    const clean_dir = withoutTrailingSlash(dir);
    if (candidate.len != clean_dir.len + 1 + prefix.len + name.len) return false;
    if (!strings.eql(candidate[0..clean_dir.len], clean_dir)) return false;
    if (candidate[clean_dir.len] != '/') return false;
    const rest = candidate[clean_dir.len + 1 ..];
    if (!strings.eql(rest[0..prefix.len], prefix)) return false;
    return strings.eql(rest[prefix.len..], name);
}

fn matchesRunningScripts(running: []const u8, dir: []const u8, prefix: []const u8, name: []const u8): bool {
    let rest = running;
    while (rest.len > 0) {
        const c1 = std.mem.indexOfScalar(u8, rest, ':');
        if (c1 == null) break;
        const cmd = rest[0..c1.?];
        const after1 = rest[c1.? + 1 ..];
        const c2 = std.mem.indexOfScalar(u8, after1, ':');
        if (c2 == null) break;
        const len_opt: usize? = std.fmt.parseInt(usize, after1[0..c2.?], 10) catch null;
        if (len_opt == null) break;
        const len = len_opt.?;
        const payload = after1[c2.? + 1 ..];
        if (len > payload.len) break;
        const entry = payload[0..len];
        rest = payload[len..];
        if (strings.eqlComptime(cmd, "run") && matchesScriptIn(entry, dir, prefix, name)) {
            return true;
        }
    }
    return false;
}

fn isRunning(name: []const u8, dir: []const u8): bool {
    let real_buf: bun.PathBuffer = undefined;
    const real: []const u8 = if (comptime Environment.isPosix)
        (std.posix.realpath(dir, &real_buf) catch dir)
    else
        dir;

    const running = bun.getenvZ("BUN_INTERNAL_SCRIPTS_OF_COMMANDS") ?? "";
    const inh_pkg = bun.getenvZ("npm_package_json");
    const inh_ev = bun.getenvZ("npm_lifecycle_event");

    const prefixes: [3][]const u8 = [ "", "pre", "post" ];
    const dirs: [2][]const u8 = [ dir, real ];

    for (prefix of prefixes) {
        for (d of dirs) {
            if (running.len > 0 && matchesRunningScripts(running, d, prefix, name)) {
                return true;
            }
            if (pkg := inh_pkg) {
                if (ev := inh_ev) {
                    const inh_dir = std.fs.path.dirname(pkg) ?? "/";
                    const clean_inh = withoutTrailingSlash(inh_dir);
                    const clean_d = withoutTrailingSlash(d);
                    if (strings.eql(clean_inh, clean_d) && ev.len == prefix.len + name.len) {
                        if (strings.eql(ev[0..prefix.len], prefix) && strings.eql(ev[prefix.len..], name)) {
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

fn findScript(name: []const u8, before: []const [:0]const u8): bool? {
    const cwd = cwdAmong(before);
    let there_buf: bun.PathBuffer = undefined;
    const there = directoryOfCwd(cwd ?? "", &there_buf);
    let path_buf: bun.PathBuffer = undefined;
    let arena = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    const pkg_opt = nearestPackageJson(there, &path_buf, alloc);
    if (pkg_opt == null) return null;
    const pkg = pkg_opt.?;
    if (!hasScript(name, pkg.path, pkg.contents, alloc)) return null;
    const clean_there = withoutTrailingSlash(there);
    return (cwd == null || strings.eql(pkg.dir, clean_there)) && !isRunning(name, pkg.dir);
}

fn canRun(first: []const u8, args: []const [:0]const u8, start_at: usize): bool {
    let at = start_at;
    const is_run = strings.eqlComptime(args[at], "run");
    if (is_run) {
        if (further := placeOfFirstWord(args[at..])) {
            at += further;
        } else {
            return false;
        }
    }
    const before = args[0..at];
    const name: []const u8 = args[at];
    const after = args[at..];
    if (namesPackages(before) || strings.eqlComptime(name, "-") || name.len == 0) {
        return name.len > 0;
    }
    const tests = strings.eqlComptime(first, "test");
    let there_buf: bun.PathBuffer = undefined;
    const there = directoryOfCwd(cwdAmong(before) ?? "", &there_buf);
    if (tests) {
        let np: [1][]const u8 = [name];
        if (kind := entryKind(there, &np)) {
            if (kind == .directory) {
                if (fs_res := findScript(name, before)) return fs_res;
                return false;
            }
        }
    }
    let is_bundled = false;
    if (commandNamed(first) == .BuildCommand && !is_run) {
        let it = WithoutValuesIter{ args: after };
        while (flag := it.next()) {
            const n = nameOf(flag);
            if (strings.eqlComptime(n, "--outdir") || strings.eqlComptime(n, "--outfile") || strings.eqlComptime(n, "--compile")) {
                is_bundled = true;
                break;
            }
        }
    }
    if (looksLikeRunEntrypoint(name)) {
        return !is_bundled;
    }
    if (fs_res := findScript(name, before)) {
        return fs_res;
    }
    let says_so = is_run;
    if (!says_so) {
        let it = WithoutValuesIter{ args: typed(before) };
        while (flag := it.next()) {
            if (isAboutScripts(flag)) {
                says_so = true;
                break;
            }
        }
    }
    return (says_so && !tests) || (!is_bundled && isFileOrExecutable(name, there));
}

fn canBeScript(arg: []const u8): bool {
    return strings.eqlComptime(arg, "check") ||
        strings.eqlComptime(arg, "lint") ||
        strings.eqlComptime(arg, "fmt") ||
        strings.eqlComptime(arg, "compile");
}

fn stopAmbiguous(flag: []const u8, value: []const u8, is_typed: bool): noreturn {
    const place: []const u8 = if (is_typed) "" else " in BUN_OPTIONS";
    Output.prettyErrorln("<r><red>error<r>: Can't tell what to run: \"{s}\" is both the value of {s} and the name of a command", .{ value, flag });
    Output.note("To use it as the value, write <b>{s}={s}<r>{s}", .{ flag, value, place });
    Output.flush();
    Global.exit(1);
}

/// The name of the command in a line that starts with flags, or `null` if the line names something to run.
pub fn commandAfterFlags(first: []const u8): ([]const u8)? {
    @branchHint(.cold);
    const args = bun.argv;
    let any_command = false;
    for (arg of args[1..]) {
        if (commandNamed(arg) != .AutoCommand) {
            any_command = true;
            break;
        }
    }
    if (!any_command) return null;

    const split_at = placeOfFirstWord(args) ?? args.len;
    const before = args[0..split_at];
    const after = args[split_at..];
    const word: ([]const u8)? = if (after.len > 0) after[0] else null;

    if (w := word) {
        const is_lib = strings.eqlComptime(w, "build") && hasLibrary(args);
        if (slicePtrEql(w, first) || canBeScript(w) || is_lib) {
            return w;
        }
    }

    let is_typed = false;
    for (ta of typed(args)) {
        if (slicePtrEql(ta, first)) {
            is_typed = true;
            break;
        }
    }

    let flag_opt: ([]const u8)? = null;
    let wi: usize = 0;
    while (wi + 1 < args.len) : (wi += 1) {
        if (slicePtrEql(args[wi + 1], first)) {
            flag_opt = args[wi];
            break;
        }
    }
    if (flag_opt == null) return null;
    const flag = flag_opt.?;

    const pkgs = namesPackages(before);
    if (found_name := findNameOf(first, args, pkgs)) {
        const is_skipped = strings.hasPrefixComptime(flag, "--") &&
            !strings.eqlComptime(flag, "--cwd") &&
            !strings.eqlComptime(flag, "--env-file") &&
            !strings.eqlComptime(flag, "--filter") &&
            !strings.eqlComptime(found_name, "x");
        if (is_skipped && !is_typed && !slicePtrEql(found_name, first) && commandNamed(found_name).isNPMRelated()) {
            stopAmbiguous(flag, first, is_typed);
        }
        return found_name;
    }

    let has_word = false;
    {
        let it = WithoutValuesIter{ args: args[1..] };
        while (arg := it.next()) {
            if (arg.len == 0 || arg[0] != '-') {
                has_word = true;
                break;
            }
        }
    }

    {
        let it = WithoutValuesIter{ args: typed(before) };
        while (tf := it.next()) {
            if (ownFlag(first, tf) != null && (!evaluates(tf) || has_word) && !(pkgs && isAboutScripts(tf))) {
                return first;
            }
        }
    }

    {
        let it = WithoutValuesIter{ args: before };
        while (bf := it.next()) {
            if (asksVersion(bf)) return null;
        }
    }

    const reads_like_command = commandNamed(first) != .AutoCommand && !canBeScript(first);

    let name_opt: ([]const u8)? = null;
    if (w := word) {
        if (w.len > 0 && !(w.len >= 2 && w[0] == '-')) {
            name_opt = w;
        }
    }
    if (name_opt == null) {
        let it = WithoutValuesIter{ args: before };
        while (bf := it.next()) {
            if (evaluates(bf)) return null;
        }
        if (is_typed) return first;
        if (reads_like_command) {
            for (ta of typed(args)) {
                if (commandNamed(ta) != .AutoCommand) {
                    stopAmbiguous(flag, first, is_typed);
                }
            }
        }
        return null;
    }
    const name = name_opt.?;

    let moves = false;
    let wants_scripts = false;
    {
        let it = WithoutValuesIter{ args: typed(before) };
        while (tf := it.next()) {
            if (strings.eqlComptime(nameOf(tf), "--cwd") && !slicePtrEql(tf, flag)) {
                moves = true;
            }
            if (isAboutScripts(tf)) {
                wants_scripts = true;
            }
        }
    }

    const name_tag = commandNamed(name);
    if ((name_tag == .AutoCommand || name_tag == .RunCommand) &&
        reads_like_command &&
        is_typed &&
        !strings.eqlComptime(first, "run") &&
        !canRun(first, args, before.len))
    {
        const first_tag = commandNamed(first);
        if (first_tag == .TestCommand || first_tag == .BuildCommand) {
            return first;
        }
        stopAmbiguous(flag, first, is_typed);
    }

    if (name_tag == .AutoCommand) return null;
    if (name_tag == .RunCommand) {
        if (reads_like_command) return word;
        if (pkgs) return null;
        if (is_typed) return word;
    }
    if (!reads_like_command || pkgs || (is_typed && strings.eqlComptime(first, "run"))) {
        return null;
    }
    if (is_typed && strings.eqlComptime(flag, "--cwd") && !moves) {
        if (fs_res := findScript(name, before)) {
            if (fs_res) return null;
        }
    }
    if (moves || (is_typed && wants_scripts)) {
        stopAmbiguous(flag, first, is_typed);
    }
    if (name_tag == .TestCommand) {
        let it = WithoutValuesIter{ args: before };
        while (bf := it.next()) {
            if (sv := shortWithValue(bf)) {
                if (sv == 'u') stopAmbiguous(flag, first, is_typed);
            }
        }
        return word;
    }
    if (name_tag == .BuildCommand) {
        return word;
    }
    stopAmbiguous(flag, first, is_typed);
}

/// What `bun` is asked for by a line that starts with flags and then reads like `bun build`.
pub fn commandThatReadsLikeBuild(): Tag {
    @branchHint(.cold);
    const args = bun.argv;
    if (!hasLibrary(args)) return .BuildCommand;
    const split_at = placeOfFirstWord(args) ?? args.len;
    const before = args[0..split_at];
    const after = args[split_at..];
    const word: []const u8 = if (after.len > 0) after[0] else "";
    if (strings.eqlComptime(word, "build") || strings.eqlComptime(word, "bun")) {
        if (!(hasLibrary(after) && choosesPackages(before))) return .BuildCommand;
        return .AutoCommand;
    }
    if (strings.eqlComptime(word, "run")) return .RunCommand;
    return .AutoCommand;
}
