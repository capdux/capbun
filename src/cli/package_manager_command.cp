type string = []const u8;

import Dependency from "../install/dependency.zig";
import Fs from "../resolver/fs.zig";
import Lockfile from "../install/lockfile.zig";
import cache_pack from "../install/cache_pack.zig";
import migration from "../install/migration.zig";
import Path from "../paths/resolve_path.zig";
import PmViewCommand from "./pm_view_command.zig";
import cli from "./cli.zig";
const Command = cli.Command;
import pm_pkg_cmd from "./pm_pkg_command.zig";
const PmPkgCommand = pm_pkg_cmd.PmPkgCommand;
import pm_ver_cmd from "./pm_version_command.zig";
const PmVersionCommand = pm_ver_cmd.PmVersionCommand;
import pm_why_cmd from "./pm_why_command.zig";
const PmWhyCommand = pm_why_cmd.PmWhyCommand;
import pm_licenses_cmd from "./pm_licenses_command.zig";
const PmLicensesCommand = pm_licenses_cmd.PmLicensesCommand;
import PmDiffCommand from "./pm_diff_command.zig";

import pm_trusted_cmd from "./pm_trusted_command.zig";
const DefaultTrustedCommand = pm_trusted_cmd.DefaultTrustedCommand;
const TrustCommand = pm_trusted_cmd.TrustCommand;
const UntrustedCommand = pm_trusted_cmd.UntrustedCommand;

import pack_cmd from "./pack_command.zig";
pub const PackCommand = pack_cmd.PackCommand;
import scan_cmd from "./scan_command.zig";
pub const ScanCommand = scan_cmd.ScanCommand;

import bun from "bun";
const Environment = bun.Environment;
const Global = bun.Global;
const Output = bun.Output;
const log = bun.log;
const strings = bun.strings;
const File = bun.sys.File;
const Semver = bun.Semver;

const install = bun.install;
const DependencyID = install.DependencyID;
const Npm = install.Npm;
const PackageID = install.PackageID;
const Resolution = install.Resolution;
const PackageManager = install.PackageManager;

const NodeModulesFolder = Lockfile.Tree.Iterator(.node_modules).Next;

pub struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: []const T,

    ~init() {
        _.allocator.free(_.slice);
    }
}

pub struct CloseGuard<T> {
    val: T,

    ~init() {
        _.val.close();
    }
}

pub struct DeinitGuard<T> {
    val: T,

    ~init() {
        _.val.deinit();
    }
}

pub struct ByName {
    dependencies: []const Dependency,
    buf: []const u8,

    static fn isLessThan(ctx: ByName, lhs: DependencyID, rhs: DependencyID): bool {
        return strings.cmpStringsAsc(
            undefined,
            ctx.dependencies[lhs].name.slice(ctx.buf),
            ctx.dependencies[rhs].name.slice(ctx.buf),
        );
    }
}

pub struct ByStr {
    static fn isLessThan(ctx: void, lhs: []const u8, rhs: []const u8): bool {
        * = ctx;
        return strings.order(lhs, rhs) == .lt;
    }
}

pub struct PackageManagerCommand {
    pub static fn printHelp() {
        const intro_text = "\n<b>Usage<r>: <b><green>bun pm<r> <cyan>[flags]<r> <blue>[\\<command\\>]<r>\n\n  Run package manager utilities.";
        const outro_text = "\n\n<b>Commands:<r>\n\n  <b><green>bun pm<r> <blue>scan<r>                 scan all packages in lockfile for security vulnerabilities\n  <b><green>bun pm<r> <blue>pack<r>                 create a tarball of the current workspace\n  <d>├<r> <cyan>--dry-run<r>                 do everything except for writing the tarball to disk\n  <d>├<r> <cyan>--destination<r>             the directory the tarball will be saved in\n  <d>├<r> <cyan>--filename<r>                the name of the tarball\n  <d>├<r> <cyan>--ignore-scripts<r>          don't run pre/postpack and prepare scripts\n  <d>├<r> <cyan>--gzip-level<r>              specify a custom compression level for gzip (0-9, default is 9)\n  <d>└<r> <cyan>--quiet<r>                   only output the tarball filename\n  <b><green>bun pm<r> <blue>bin<r>                  print the path to bin folder\n  <d>└<r> <cyan>-g<r>                        print the <b>global<r> path to bin folder\n  <b><green>bun pm<r> <blue>ls<r>                   list the tree of installed dependencies\n  <d>├<r> <cyan>names ...<r>                 list every installed package with one of these names\n  <d>├<r> <cyan>--all<r>                     list the entire tree of installed dependencies\n  <d>├<r> <cyan>--trusted<r>                 list only trusted dependencies\n  <d>├<r> <cyan>--prod<r>                    omit devDependencies\n  <d>└<r> <cyan>-g<r>                        list the tree of globally installed dependencies\n  <b><green>bun pm<r> <blue>why<r> <d>\\<pkg\\><r>            show dependency tree explaining why a package is installed\n  <b><green>bun pm<r> <blue>licenses<r>             list installed packages grouped by license\n  <b><green>bun pm<r> <blue>diff<r> <d>[a] [b]<r>         show what changed between two versions of a package (or vs a folder/tarball)\n  <d>└<r> <cyan>--json<r>                    one JSON document (files, patch text, notes, totals)\n  <b><green>bun pm<r> <blue>whoami<r>               print the current npm username\n  <b><green>bun pm<r> <blue>view<r> <d>name[@version]<r>  view package metadata from the registry <d>(use `bun info` instead)<r>\n  <b><green>bun pm<r> <blue>version<r> <d>[increment]<r>  bump the version in package.json and create a git tag\n  <d>└<r> <cyan>increment<r>                 patch, minor, major, prepatch, preminor, premajor, prerelease, from-git, or a specific version\n  <b><green>bun pm<r> <blue>pkg<r>                  manage data in package.json\n  <d>├<r> <cyan>get<r> <d>[key ...]<r>\n  <d>├<r> <cyan>set<r> <d>key=value ...<r>\n  <d>├<r> <cyan>delete<r> <d>key ...<r>\n  <d>└<r> <cyan>fix<r>                       auto-correct common package.json errors\n  <b><green>bun pm<r> <blue>hash<r>                 generate & print the hash of the current lockfile\n  <b><green>bun pm<r> <blue>hash-string<r>          print the string used to hash the lockfile\n  <b><green>bun pm<r> <blue>hash-print<r>           print the hash stored in the current lockfile\n  <b><green>bun pm<r> <blue>cache<r>                print the path to the cache folder\n  <b><green>bun pm<r> <blue>cache rm<r>             clear the cache\n  <b><green>bun pm<r> <blue>migrate<r>              migrate another package manager's lockfile without installing anything\n  <b><green>bun pm<r> <blue>untrusted<r>            print current untrusted dependencies with scripts\n  <b><green>bun pm<r> <blue>trust<r> <d>names ...<r>      run scripts for untrusted dependencies and add to `trustedDependencies`\n  <d>└<r>  <cyan>--all<r>                    trust all untrusted dependencies\n  <b><green>bun pm<r> <blue>default-trusted<r>      print the default trusted dependencies list\n\nLearn more about these at <magenta>https://bun.com/docs/cli/pm<r>.\n";

        Output.pretty(intro_text, .{});
        Output.pretty(outro_text, .{});
        Output.flush();
    }

    static fn loadStepVerb(step: auto): []const u8 {
        return switch (step) {
            .open_file => "open",
            .read_file => "read",
            .parse_file => "parse",
            .migrating => "migrate",
        };
    }

    pub static fn handleLoadLockfileErrors(load_lockfile: Lockfile.LoadResult, pm: *PackageManager) {
        if (load_lockfile == .not_found) {
            if (pm.options.log_level != .silent) {
                Output.errGeneric("Lockfile not found", .{});
            }
            Global.exit(1);
        }

        if (load_lockfile == .err) {
            const load_err = load_lockfile.err;
            if (pm.options.log_level != .silent && !migration.reportedUnsupportedLockfileVersion(load_err)) {
                Output.errGeneric("failed to {s} lockfile: {s}", .{
                    PackageManagerCommand.loadStepVerb(load_err.step),
                    @errorName(load_err.value),
                });
            }
            Global.exit(1);
        }
    }

    static fn trimTrailingSeparators(path: []const u8): []const u8 {
        let end = path.len;
        while (end > 1) {
            const ch = path[end - 1];
            if (ch == '/' || (Environment.isWindows && ch == '\\')) {
                end -= 1;
            } else {
                break;
            }
        }
        return path[0..end];
    }

    static fn isSameOrParentDir(parent_raw: []const u8, child_raw: []const u8): bool {
        if (parent_raw.len == 0 || child_raw.len == 0) return false;
        let parent_buf: bun.PathBuffer = undefined;
        let child_buf: bun.PathBuffer = undefined;
        const parent = PackageManagerCommand.trimTrailingSeparators(std.posix.realpath(parent_raw, &parent_buf) catch parent_raw);
        const child = PackageManagerCommand.trimTrailingSeparators(std.posix.realpath(child_raw, &child_buf) catch child_raw);

        if (strings.eql(parent, child)) return true;
        if (parent.len == 1 && parent[0] == '/' && child.len > 0 && child[0] == '/') return true;
        if (child.len > parent.len && std.mem.startsWith(u8, child, parent)) {
            const next = child[parent.len];
            if (next == '/' || (Environment.isWindows && next == '\\')) return true;
        }
        return false;
    }

    static fn protectedIn(dir: []const u8, bun_install: ([]const u8)?, cwd: []const u8): ([]const u8)? {
        const home = if (Environment.isWindows)
            bun.env_var.USERPROFILE.get() ?? bun.env_var.HOME.get()
        else
            bun.env_var.HOME.get();
        if (home_dir := home) {
            if (PackageManagerCommand.isSameOrParentDir(dir, home_dir)) return "the home directory";
        }

        if (exe := bun.selfExePath() catch null) {
            if (exe_dir := std.fs.path.dirname(exe)) {
                if (PackageManagerCommand.isSameOrParentDir(dir, exe_dir)) return "the bun executable";
            }
        }

        if (bi_raw := bun_install) {
            if (bi_raw.len > 0) {
                let bi_tilde_buf: bun.PathBuffer = undefined;
                const bi_exp = PackageManager.Options.expandTildeBuf(bi_raw, &bi_tilde_buf);
                let bi_abs = bi_exp;
                let bi_join_buf: bun.PathBuffer = undefined;
                if (!std.fs.path.isAbsolute(bi_exp) && cwd.len > 0) {
                    const bi_parts: [1][]const u8 = [bi_exp];
                    bi_abs = bun.path.joinAbsStringBuf(cwd, &bi_join_buf, &bi_parts, .auto);
                }
                if (PackageManagerCommand.isSameOrParentDir(dir, bi_abs)) return "$BUN_INSTALL";
            }
        }

        const project_dir = Fs.FileSystem.instance.top_level_dir;
        if (project_dir.len > 0 && PackageManagerCommand.isSameOrParentDir(dir, project_dir)) return "the project directory";

        if (cwd.len > 0 && PackageManagerCommand.isSameOrParentDir(dir, cwd)) return "the current directory";

        return null;
    }

    static fn printUnexpectedCacheArg(word: []const u8) {
        Output.errGeneric("unexpected argument \"{s}\"", .{ word });
        Output.flush();
        Output.errorWriter().writeAll("usage: bun pm cache [rm | prune | pack <file> | unpack <file>]\n") catch {};
        Output.flush();
        Global.exit(1);
    }

    static fn parseMaxAgeDays(args: []const string): u32 {
        let i: usize = 0;
        let found: string? = null;
        while (i < args.len) : (i += 1) {
            const arg = args[i];
            if (strings.eql(arg, "--")) break;
            if (strings.eql(arg, "--max-age")) {
                if (i + 1 < args.len) {
                    i += 1;
                    found = args[i];
                } else {
                    Output.errGeneric("invalid --max-age value: , expected a number of days", .{});
                    Global.exit(1);
                }
            } else if (std.mem.startsWith(u8, arg, "--max-age=")) {
                found = arg["--max-age=".len..];
            }
        }
        if (val := found) {
            return std.fmt.parseInt(u32, val, 10) catch {
                Output.errGeneric("invalid --max-age value: {s}, expected a number of days", .{ val });
                Global.exit(1);
            };
        }
        return 30;
    }

    static fn cacheEntryIsPackage(name: []const u8, kind: std.fs.File.Kind, in_scope: bool): u8 {
        // 0 = Other, 1 = Package, 2 = Scope, 3 = Index
        if (kind != .directory || name.len == 0 || name[0] == '.') return 0;
        if (name[0] == '@') {
            if (in_scope || std.mem.startsWith(u8, name, "@t@")) return 0;
            return if (std.mem.indexOfScalar(u8, name[1..], '@') != null) 1 else 2;
        }
        if (std.mem.indexOfScalar(u8, name, '@') != null) return 1;
        if (strings.eqlComptime(name, "links") || std.mem.endsWith(u8, name, ".git")) return 0;
        return 3;
    }

    static fn cacheTreeSize(dir: std.fs.Dir): u64 {
        let total: u64 = 0;
        let iter = dir.iterate();
        while (entry := iter.next() catch null) {
            if (entry.kind == .directory) {
                if (sub := dir.openDir(entry.name, .{ .iterate = true }) catch null) {
                    let sub_guard = CloseGuard<std.fs.Dir>{ val: sub };
                    total +|= PackageManagerCommand.cacheTreeSize(sub_guard.val);
                }
            } else if (entry.kind == .file) {
                if (st := dir.statFile(entry.name) catch null) {
                    total +|= st.size;
                }
            }
        }
        return total;
    }

    static fn cacheRemoveIfEmpty(dir: std.fs.Dir, name: []const u8, display: []const u8, failed: *usize) {
        dir.deleteDir(name) catch e => {
            if (e == error.DirNotEmpty || e == error.FileNotFound || e == error.PathAlreadyExists) return;
            Output.err(e, "Could not delete {s}", .{ display });
            failed.* += 1;
        };
    }

    static fn cacheRemoveDanglingLinks(index: std.fs.Dir, prefix: []const u8, allocator: std.mem.Allocator, failed: *usize) {
        let iter = index.iterate();
        while (entry := iter.next() catch null) {
            if (entry.kind != .sym_link) continue;
            if (st := index.statFile(entry.name) catch null) {
                * = st;
                continue;
            }
            index.deleteFile(entry.name) catch {
                index.deleteDir(entry.name) catch e => {
                    const display = std.fmt.allocPrint(allocator, "{s}/{s}", .{ prefix, entry.name }) catch entry.name;
                    Output.err(e, "Could not delete {s}", .{ display });
                    failed.* += 1;
                };
            };
        }
    }

    static fn cachePruneDir(
        allocator: std.mem.Allocator,
        dir: std.fs.Dir,
        prefix: []const u8,
        in_scope: bool,
        cutoff_sec: i64,
        dry_run: bool,
        checked: *usize,
        removed: *usize,
        failed: *usize,
        bytes: *u64,
    ) {
        let names = std.array_list.Managed([]u8).init(allocator);
        let kinds = std.array_list.Managed(std.fs.File.Kind).init(allocator);
        defer {
            for (n of names.items) allocator.free(n);
            names.deinit();
            kinds.deinit();
        }
        let iter = dir.iterate();
        while (entry := iter.next() catch null) {
            let kind = entry.kind;
            if (kind == .unknown) {
                if (st := std.posix.fstatat(dir.fd, entry.name, std.posix.AT.SYMLINK_NOFOLLOW) catch null) {
                    const mode = st.mode & std.posix.S.IFMT;
                    kind = if (mode == std.posix.S.IFDIR) .directory else if (mode == std.posix.S.IFLNK) .sym_link else if (mode == std.posix.S.IFREG) .file else .unknown;
                }
            }
            const dup = allocator.dupe(u8, entry.name) catch continue;
            names.append(dup) catch { allocator.free(dup); continue; };
            kinds.append(kind) catch { allocator.free(dup); * = names.pop(); continue; };
        }

        let i: usize = 0;
        while (i < names.items.len) : (i += 1) {
            const name = names.items[i];
            const kind = kinds.items[i];
            const entry_kind = PackageManagerCommand.cacheEntryIsPackage(name, kind, in_scope);
            if (entry_kind == 1) {
                const st = std.posix.fstatat(dir.fd, name, std.posix.AT.SYMLINK_NOFOLLOW) catch e => {
                    if (e != error.FileNotFound) {
                        Output.err(e, "Could not stat {s}", .{ name });
                        failed.* += 1;
                    }
                    continue;
                };
                checked.* += 1;
                const mtime = st.mtime();
                const atime = st.atime();
                const last_used: i64 = @max(@as(i64, @intCast(mtime.sec)), @as(i64, @intCast(atime.sec)));
                if (last_used > cutoff_sec) continue;
                const display = std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, name }) catch name;
                if (dry_run) {
                    Output.prettyln("<r><red>-<r> {s}", .{ display });
                } else {
                    let size: u64 = 0;
                    if (sub := dir.openDir(name, .{ .iterate = true }) catch null) {
                        let sub_guard = CloseGuard<std.fs.Dir>{ val: sub };
                        size = PackageManagerCommand.cacheTreeSize(sub_guard.val);
                    }
                    dir.deleteTree(name) catch e => {
                        Output.err(e, "Could not delete {s}", .{ display });
                        failed.* += 1;
                        continue;
                    };
                    bytes.* +|= size;
                }
                removed.* += 1;
            } else if (entry_kind == 2) {
                const sub_prefix = std.fmt.allocPrint(allocator, "{s}{s}/", .{ prefix, name }) catch name;
                let sub = dir.openDir(name, .{ .iterate = true }) catch e => {
                    Output.err(e, "Could not open {s}", .{ sub_prefix });
                    failed.* += 1;
                    continue;
                };
                PackageManagerCommand.cachePruneDir(allocator, sub, sub_prefix, true, cutoff_sec, dry_run, checked, removed, failed, bytes);
                sub.close();
                if (!dry_run) {
                    PackageManagerCommand.cacheRemoveIfEmpty(dir, name, sub_prefix, failed);
                }
            }
        }

        if (dry_run) return;
        let j: usize = 0;
        while (j < names.items.len) : (j += 1) {
            const name = names.items[j];
            const kind = kinds.items[j];
            if (PackageManagerCommand.cacheEntryIsPackage(name, kind, in_scope) != 3) continue;
            const display = std.fmt.allocPrint(allocator, "{s}{s}", .{ prefix, name }) catch name;
            let idx_dir = dir.openDir(name, .{ .iterate = true }) catch e => {
                Output.err(e, "Could not open {s}", .{ display });
                failed.* += 1;
                continue;
            };
            PackageManagerCommand.cacheRemoveDanglingLinks(idx_dir, display, allocator, failed);
            idx_dir.close();
            PackageManagerCommand.cacheRemoveIfEmpty(dir, name, display, failed);
        }
    }

    static fn execCachePrune(allocator: std.mem.Allocator, cache_path: []const u8, max_age_days: u32, dry_run: bool): bool {
        let cache_dir = std.fs.openDirAbsolute(cache_path, .{ .iterate = true }) catch e => {
            if (e == error.FileNotFound) {
                Output.prettyln("<r><green>Done<r>! No cache directory <d>(nothing to prune)<r>", .{});
                return false;
            }
            Output.err(e, "Could not open {s}", .{ cache_path });
            return true;
        };
        let cache_dir_guard = CloseGuard<std.fs.Dir>{ val: cache_dir };
        const now: i64 = std.time.timestamp();
        const max_age_sec: i64 = @as(i64, max_age_days) * 86400;
        const cutoff_sec: i64 = now -| max_age_sec;
        let checked: usize = 0;
        let removed: usize = 0;
        let failed: usize = 0;
        let bytes: u64 = 0;
        PackageManagerCommand.cachePruneDir(allocator, cache_dir_guard.val, "", false, cutoff_sec, dry_run, &checked, &removed, &failed, &bytes);
        Output.flush();

        const p_checked: []const u8 = if (checked == 1) "" else "s";
        const p_removed: []const u8 = if (removed == 1) "" else "s";
        const p_days: []const u8 = if (max_age_days == 1) "" else "s";
        if (removed == 0 && failed == 0) {
            Output.prettyln("<r><green>Done<r>! Checked <green>{d} package{s}<r>, none older than {d} day{s} <d>(nothing to prune)<r>", .{ checked, p_checked, max_age_days, p_days });
        } else if (dry_run) {
            Output.prettyln("<r><b>{d}<r> package{s} older than {d} day{s} can be removed <d>(checked {d})<r>", .{ removed, p_removed, max_age_days, p_days, checked });
            Output.prettyln("<d>Run without --dry-run to remove them.<r>", .{});
        } else {
            Output.pretty("<r>Removed <b>{d}<r> package{s} older than {d} day{s} <d>({f})<r>", .{ removed, p_removed, max_age_days, p_days, bun.fmt.size(bytes, .{}) });
            if (failed > 0) {
                Output.pretty(", <red>{d} failed<r>", .{ failed });
            }
            Output.prettyln("", .{});
        }
        Output.flush();
        return failed > 0;
    }

    static fn rejectUnsupportedFlag(flag: []const u8, commands: []const u8) {
        Output.errGeneric("{s} is only supported by {s}", .{ flag, commands });
        Global.exit(1);
    }

    static fn hasArg(args: []const string, short_flag: []const u8, long_flag: []const u8): bool {
        for (arg of args) {
            if (strings.eql(arg, "--")) break;
            if (short_flag.len > 0 && strings.eql(arg, short_flag)) return true;
            if (strings.eql(arg, long_flag)) return true;
            if (std.mem.startsWith(u8, arg, long_flag) && arg.len > long_flag.len && arg[long_flag.len] == '=') {
                return true;
            }
        }
        return false;
    }

    static fn validateSubcommandFlags(
        subcommand: []const u8,
        args: []const string,
        cli_args: PackageManager.CommandLineArguments,
    ) {
        if (cli_args.json_output &&
            !strings.eqlComptime(subcommand, "diff") &&
            !strings.eqlComptime(subcommand, "licenses") &&
            !strings.eqlComptime(subcommand, "pkg") &&
            !strings.eqlComptime(subcommand, "view"))
        {
            PackageManagerCommand.rejectUnsupportedFlag("--json", "`bun pm diff`, `bun pm licenses`, `bun pm pkg`, `bun pm view`");
        }
        if (hasArg(args, "-a", "--all") &&
            !strings.eqlComptime(subcommand, "ls") &&
            !strings.eqlComptime(subcommand, "trust"))
        {
            PackageManagerCommand.rejectUnsupportedFlag("--all", "`bun pm ls`, `bun pm trust`");
        }
        if (cli_args.depth != null &&
            !strings.eqlComptime(subcommand, "ls") &&
            !strings.eqlComptime(subcommand, "why"))
        {
            PackageManagerCommand.rejectUnsupportedFlag("--depth", "`bun pm ls`, `bun pm why`");
        }
        if (cli_args.top_only && !strings.eqlComptime(subcommand, "why")) {
            PackageManagerCommand.rejectUnsupportedFlag("--top", "`bun pm why`");
        }
        if (cli_args.message != null && !strings.eqlComptime(subcommand, "version")) {
            PackageManagerCommand.rejectUnsupportedFlag("--message", "`bun pm version`");
        }
        if ((cli_args.licenses_dev || hasArg(args, "-D", "--dev")) && !strings.eqlComptime(subcommand, "licenses")) {
            PackageManagerCommand.rejectUnsupportedFlag("--dev", "`bun pm licenses`");
        }
        if (cli_args.diff_stat && !strings.eqlComptime(subcommand, "diff")) {
            PackageManagerCommand.rejectUnsupportedFlag("--stat", "`bun pm diff`");
        }
        if (hasArg(args, "", "--max-age") && !strings.eqlComptime(subcommand, "cache")) {
            PackageManagerCommand.rejectUnsupportedFlag("--max-age", "`bun pm cache`");
        }
        if (cli_args.pack_filename.len > 0 && !strings.eqlComptime(subcommand, "pack")) {
            PackageManagerCommand.rejectUnsupportedFlag("--filename", "`bun pm pack`");
        }
    }

    pub static fn handleLoadLockfileErrorsFor(load_lockfile: Lockfile.LoadResult, pm: *PackageManager, nothing_to: []const u8) {
        const not_silent = pm.options.log_level != .silent;
        if (load_lockfile == .not_found) {
            if (not_silent) {
                if (nothing_to.len == 0) {
                    Output.errGeneric("missing lockfile", .{});
                } else {
                    Output.errGeneric("missing lockfile, nothing to {s}", .{ nothing_to });
                }
                Output.note("run 'bun install' first", .{});
            }
            Global.exit(1);
        }

        if (load_lockfile == .err) {
            const load_err = load_lockfile.err;
            if (not_silent && !migration.reportedUnsupportedLockfileVersion(load_err)) {
                Output.errGeneric("failed to {s} lockfile: {s}", .{
                    PackageManagerCommand.loadStepVerb(load_err.step),
                    @errorName(load_err.value),
                });
            }
            Global.exit(1);
        }
    }

    static fn printHash(ctx: Command.Context, file: File)! {
        @branchHint(.cold);

        const bytes = file.readToEnd(ctx.allocator).unwrap() catch e => {
            Output.err(e, "failed to read lockfile", .{});
            Global.crash();
        };

        * = Fs.FileSystem.init(null)?;
        let lockfile = unsafe { ctx.allocator.create(Lockfile) }?;
        const load_lockfile = Lockfile.loadFromBytes(lockfile, null, bytes, ctx.allocator, ctx.log);

        if (load_lockfile == .err) {
            const load_err = load_lockfile.err;
            if (!migration.reportedUnsupportedLockfileVersion(load_err)) {
                Output.errGeneric("failed to {s} lockfile: {s}", .{
                    PackageManagerCommand.loadStepVerb(load_err.step),
                    @errorName(load_err.value),
                });
            }
            Global.exit(1);
        }

        Output.flush();
        Output.disableBuffering();
        Output.writer().print("{f}", .{ load_lockfile.ok.lockfile.fmtMetaHash() })?;
        Output.enableBuffering();
        Global.exit(0);
    }

    static fn getSubcommand(args_ptr: *[]const string): []const u8 {
        let args = args_ptr.*;
        defer args_ptr.* = args;

        let subcommand: []const u8 = if (args.len > 0)
            args[0]
        else
            "";

        if (strings.eqlComptime(subcommand, "pm")) {
            subcommand = "";
            if (args.len > 1) {
                args = args[1..];
                return args[0];
            }
        }

        return subcommand;
    }

    pub static fn exec(ctx: Command.Context)! {
        const is_direct_whoami = if (bun.argv.len > 1) strings.eqlComptime(bun.argv[1], "whoami") else false;
        let args = std.process.argsAlloc(ctx.allocator)?;
        args = args[1..];

        if (args.len > 0 && strings.eqlComptime(args[0], "hash")) {
            if (args.len > 1) {
                const filepath = args[1];
                let file_guard = CloseGuard<std.fs.File>{
                    val: std.fs.cwd().openFile(filepath, .{}) catch e => {
                        Output.err(e, "failed to open {s}", .{ filepath });
                        Global.crash();
                    },
                };
                printHash(ctx, File.from(file_guard.val))?;
                return;
            }
        }


        let inv_cwd_buf: bun.PathBuffer = undefined;
        const inv_cwd = bun.getcwd(&inv_cwd_buf) catch "";
        const cli_args = PackageManager.CommandLineArguments.parse(ctx.allocator, .pm)?;
        const init_res = PackageManager.init(ctx, cli_args, PackageManager.Subcommand.pm) catch e => {
            if (e == error.MissingPackageJSON) {
                let cwd_buf: bun.PathBuffer = undefined;
                if (curr_dir := bun.getcwd(&cwd_buf) catch null) {
                    Output.errGeneric("No package.json was found for directory \"{s}\"", .{ curr_dir });
                } else {
                    Output.errGeneric("No package.json was found", .{});
                }
                Output.note("Run \"bun init\" to initialize a project", .{});
                Global.exit(1);
            }
            return e;
        };
        let pm = init_res[0];
        const cwd = init_res[1];
        const _cwd_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: cwd };

        let subcommand = if (is_direct_whoami) "whoami" else getSubcommand(&pm.options.positionals);

        // Normalize "list" to "ls" (handles both "bun list" and "bun pm list")
        if (strings.eqlComptime(subcommand, "list")) {
            subcommand = "ls";
        }

        PackageManagerCommand.validateSubcommandFlags(subcommand, args, cli_args);

        if (pm.options.global) {
            pm.setupGlobalDir(ctx)?;
        }

        if (strings.eqlComptime(subcommand, "scan")) {
            ScanCommand.execWithManager(ctx, pm, cwd)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "pack")) {
            PackCommand.setInvocationCwd(inv_cwd);
            PackCommand.execWithManager(ctx, pm)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "whoami")) {
            const username = Npm.whoami(ctx.allocator, pm) catch e => {
                if (e == error.OutOfMemory) {
                    bun.outOfMemory();
                } else if (e == error.NeedAuth) {
                    Output.errGeneric("missing authentication (run <cyan>`bunx npm login`<r>)", .{});
                } else if (e == error.ProbablyInvalidAuth) {
                    Output.errGeneric("failed to authenticate with registry '{f}'", .{
                        bun.fmt.redactedNpmUrl(pm.options.scope.url.href),
                    });
                }
                Global.crash();
            };
            Output.println("{f}", .{ bun.fmt.forTerminal(username) });
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "view")) {
            const property_path = if (pm.options.positionals.len > 2) pm.options.positionals[2] else null;
            PmViewCommand.view(ctx.allocator, pm, if (pm.options.positionals.len > 1) pm.options.positionals[1] else "", property_path, pm.options.json_output)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "bin")) {
            const output_path = Path.joinAbs(Fs.FileSystem.instance.top_level_dir, .auto, bun.asByteSlice(pm.options.bin_path));
            Output.prettyln("{s}", .{ output_path });
            if (Output.stdout_descriptor_type == .terminal) {
                Output.prettyln("\n", .{});
            }

            if (pm.options.global) {
                warner: {
                    if (Output.enable_ansi_colors_stderr) {
                        if (path := bun.env_var.PATH.get()) {
                            let path_iter = std.mem.tokenizeScalar(u8, path, std.fs.path.delimiter);
                            while (entry := path_iter.next()) {
                                if (strings.eql(strings.withoutTrailingSlash(entry), strings.withoutTrailingSlash(output_path))) {
                                    break :warner;
                                }
                            }

                            Output.prettyErrorln("\n<r><yellow>warn<r>: not in $PATH\n", .{});
                        }
                    }
                }
            }

            Output.flush();
            return;
        } else if (strings.eqlComptime(subcommand, "hash")) {
            const load_lockfile = pm.lockfile.loadFromCwd(pm, ctx.allocator, ctx.log, true);
            PackageManagerCommand.handleLoadLockfileErrors(load_lockfile, pm);

            * = pm.lockfile.hasMetaHashChanged(false, pm.lockfile.packages.len)?;

            Output.flush();
            Output.disableBuffering();
            Output.writer().print("{f}", .{ load_lockfile.ok.lockfile.fmtMetaHash() })?;
            Output.enableBuffering();
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "hash-print")) {
            const load_lockfile = pm.lockfile.loadFromCwd(pm, ctx.allocator, ctx.log, true);
            PackageManagerCommand.handleLoadLockfileErrors(load_lockfile, pm);

            Output.flush();
            Output.disableBuffering();
            Output.writer().print("{f}", .{ load_lockfile.ok.lockfile.fmtMetaHash() })?;
            Output.enableBuffering();
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "hash-string")) {
            const load_lockfile = pm.lockfile.loadFromCwd(pm, ctx.allocator, ctx.log, true);
            PackageManagerCommand.handleLoadLockfileErrors(load_lockfile, pm);

            * = pm.lockfile.hasMetaHashChanged(true, pm.lockfile.packages.len)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "cache")) {
            if (pm.options.positionals.len > 1) {
                const cache_sub = pm.options.positionals[1];
                if (strings.eqlComptime(cache_sub, "rm")) {
                    if (pm.options.positionals.len > 2) {
                        PackageManagerCommand.printUnexpectedCacheArg(pm.options.positionals[2]);
                    }

                    const dry_run = pm.options.dry_run;
                    let proc_env_map = bun.DotEnv.Map.init(ctx.allocator);
                    let proc_env = bun.DotEnv.Loader.init(&proc_env_map, ctx.allocator);
                    proc_env.quiet = true;
                    proc_env.loadProcess()?;
                    const cache_info = PackageManager.fetchUserCacheDirectoryPath(&proc_env, &pm.options);
                    let dir_buf: bun.PathBuffer = undefined;
                    let cache_dir_opt: std.fs.Dir? = std.fs.openDirAbsolute(cache_info.path, .{ .iterate = true }) catch e => brk: {
                        if (e == error.FileNotFound) {
                            break :brk null;
                        } else {
                            Output.errGeneric("could not get the cache directory: {s}", .{ if (e == error.NameTooLong) "ENAMETOOLONG" else @errorName(e) });
                            Global.crash();
                        }
                    };

                    const outpath = if (cache_dir := cache_dir_opt)
                        bun.getFdPath(.fromStdDir(cache_dir), &dir_buf) catch PackageManagerCommand.trimTrailingSeparators(cache_info.path)
                    else
                        PackageManagerCommand.trimTrailingSeparators(cache_info.path);

                    let had_err = false;
                    const bun_install = bun.env_var.BUN_INSTALL.get();
                    if (what := PackageManagerCommand.protectedIn(outpath, bun_install, cwd)) {
                        if (cache_dir_opt != null) cache_dir_opt.?.close();
                        Output.errGeneric("refusing to clear \"{s}\": is or contains {s}", .{ outpath, what });
                        Output.note("cache directory comes from $BUN_INSTALL_CACHE_DIR, --cache-dir, ~/.bunfig.toml or $BUN_INSTALL. point it at a directory used only for the bun install cache", .{});
                        had_err = true;
                    } else {
                        let has_links = false;
                        if (cache_dir := cache_dir_opt) {
                            let cache_dir_guard = CloseGuard<std.fs.Dir>{ val: cache_dir };
                            let links_dir = cache_dir_guard.val.openDir("links", .{}) catch null;
                            if (links_dir != null) {
                                has_links = true;
                                links_dir.?.close();
                            }

                            if (dry_run) {
                                Output.prettyln("dry run: would delete 'bun install' cache at {s}", .{ outpath });
                                if (has_links) {
                                    Output.note("global store would be removed too, run 'bun install' in each project that uses it", .{});
                                }
                            } else {
                                let iter = cache_dir_guard.val.iterate();
                                while (entry := iter.next() catch null) {
                                    if (entry.kind == .sym_link) {
                                        cache_dir_guard.val.deleteFile(entry.name) catch e => {
                                            Output.err(e, "Could not delete {s}", .{ entry.name });
                                            had_err = true;
                                        };
                                    } else {
                                        cache_dir_guard.val.deleteTree(entry.name) catch e => {
                                            Output.err(e, "Could not delete {s}", .{ entry.name });
                                            had_err = true;
                                        };
                                    }
                                }
                                Output.prettyln("Cleared 'bun install' cache", .{});
                                if (has_links) {
                                    Output.note("global store was removed too, run 'bun install' in each project that uses it", .{});
                                }
                            }
                        } else {
                            if (dry_run) {
                                Output.prettyln("dry run: would delete 'bun install' cache at {s}", .{ outpath });
                            } else {
                                Output.prettyln("Cleared 'bun install' cache", .{});
                            }
                        }
                    }

                    bunx: {
                        const tmp = bun.fs.FileSystem.RealFS.platformTempDir();
                        let tmp_dir_opt = std.fs.openDirAbsolute(tmp, .{ .iterate = true }) catch e => {
                            Output.err(e, "Could not open {s}", .{ tmp });
                            had_err = true;
                            null
                        };
                        if (tmp_dir_opt == null) break :bunx;
                        let tmp_dir_guard = CloseGuard<std.fs.Dir>{ val: tmp_dir_opt.? };
                        let iter = tmp_dir_guard.val.iterate();

                        // This is to match 'bunx_command.BunxCommand.exec's logic
                        const prefix = std.fmt.allocPrint(ctx.allocator, "bunx-{d}-", .{
                            if (bun.Environment.isPosix) bun.c.getuid() else bun.windows.userUniqueId(),
                        })?;
                        const _prefix_guard = FreeGuard<u8>{ allocator: ctx.allocator, slice: prefix };

                        let deleted: usize = 0;
                        while (entry := iter.next() catch null) {
                            if (std.mem.startsWith(u8, entry.name, prefix)) {
                                if (dry_run) {
                                    Output.prettyln("dry run: would delete {s}/{s}", .{ tmp, entry.name });
                                    deleted += 1;
                                } else {
                                    tmp_dir_guard.val.deleteTree(entry.name) catch e => {
                                        Output.err(e, "Could not delete {s}", .{ entry.name });
                                        had_err = true;
                                        continue;
                                    };
                                    deleted += 1;
                                }
                            }
                        }

                        if (dry_run) {
                            Output.prettyln("Would clear {d} cached 'bunx' packages", .{ deleted });
                        } else {
                            Output.prettyln("Cleared {d} cached 'bunx' packages", .{ deleted });
                        }
                    }

                    Global.exit(if (had_err) 1 else 0);
                } else if (strings.eqlComptime(cache_sub, "prune")) {
                    const max_age_days = PackageManagerCommand.parseMaxAgeDays(args);
                    if (pm.options.positionals.len > 2) {
                        PackageManagerCommand.printUnexpectedCacheArg(pm.options.positionals[2]);
                    }
                    const dry_run = pm.options.dry_run;
                    let proc_env_map = bun.DotEnv.Map.init(ctx.allocator);
                    let proc_env = bun.DotEnv.Loader.init(&proc_env_map, ctx.allocator);
                    proc_env.quiet = true;
                    proc_env.loadProcess()?;
                    const cache_info = PackageManager.fetchUserCacheDirectoryPath(&proc_env, &pm.options);
                    let dir_buf: bun.PathBuffer = undefined;
                    let cache_dir_opt: std.fs.Dir? = std.fs.openDirAbsolute(cache_info.path, .{ .iterate = true }) catch null;
                    const outpath = if (cache_dir := cache_dir_opt)
                        bun.getFdPath(.fromStdDir(cache_dir), &dir_buf) catch PackageManagerCommand.trimTrailingSeparators(cache_info.path)
                    else
                        PackageManagerCommand.trimTrailingSeparators(cache_info.path);
                    if (cache_dir_opt != null) cache_dir_opt.?.close();

                    const bun_install = bun.env_var.BUN_INSTALL.get();
                    if (what := PackageManagerCommand.protectedIn(outpath, bun_install, cwd)) {
                        Output.errGeneric("refusing to prune \"{s}\": is or contains {s}", .{ outpath, what });
                        Output.note("cache directory comes from $BUN_INSTALL_CACHE_DIR, --cache-dir, ~/.bunfig.toml or $BUN_INSTALL. point it at a directory used only for the bun install cache", .{});
                        Global.exit(1);
                    }
                    const failed = PackageManagerCommand.execCachePrune(ctx.allocator, outpath, max_age_days, dry_run);
                    Global.exit(if (failed) 1 else 0);
                } else if (strings.eqlComptime(cache_sub, "pack")) {
                    if (pm.options.positionals.len != 3 || pm.options.positionals[2].len == 0) {
                        Output.errGeneric("expected exactly one {s}", .{ "<file>" });
                        Output.flush();
                        Output.errorWriter().writeAll("usage: bun pm cache pack <file>\n") catch {};
                        Output.flush();
                        Global.exit(1);
                    }
                    const dest_raw = pm.options.positionals[2];
                    const dest_path = if (std.fs.path.isAbsolute(dest_raw))
                        dest_raw
                    else
                        std.fs.path.resolve(ctx.allocator, &[cwd, dest_raw]) catch dest_raw;
                    const load_lockfile = pm.lockfile.loadFromCwd(pm, ctx.allocator, ctx.log, true);
                    PackageManagerCommand.handleLoadLockfileErrorsFor(load_lockfile, pm, "pack");
                    cache_pack.execPack(pm, ctx.allocator, dest_path, dest_raw, pm.options.dry_run);
                    Global.exit(0);
                } else if (strings.eqlComptime(cache_sub, "unpack")) {
                    if (pm.options.positionals.len != 3 || pm.options.positionals[2].len == 0) {
                        Output.errGeneric("expected exactly one {s}", .{ "<file>" });
                        Output.flush();
                        Output.errorWriter().writeAll("usage: bun pm cache unpack <file>\n") catch {};
                        Output.flush();
                        Global.exit(1);
                    }
                    const src_raw = pm.options.positionals[2];
                    const src_path = if (std.fs.path.isAbsolute(src_raw))
                        src_raw
                    else
                        std.fs.path.resolve(ctx.allocator, &[cwd, src_raw]) catch src_raw;
                    cache_pack.execUnpack(pm, ctx.allocator, src_path, pm.options.dry_run);
                    Global.exit(0);
                } else {
                    PackageManagerCommand.printUnexpectedCacheArg(cache_sub);
                }
            }

            let dir: bun.PathBuffer = undefined;
            let fd = pm.getCacheDirectory();
            const outpath = bun.getFdPath(.fromStdDir(fd), &dir) catch e => {
                Output.errGeneric("could not get the cache directory: {s}", .{ if (e == error.NameTooLong) "ENAMETOOLONG" else @errorName(e) });
                Global.crash();
            };
            Output.writer().writeAll(outpath) catch {};
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "default-trusted")) {
            DefaultTrustedCommand.exec()?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "untrusted")) {
            const untrusted_exec = UntrustedCommand.exec;
            untrusted_exec(ctx, pm, args)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "trust")) {
            const trust_exec = TrustCommand.exec;
            trust_exec(ctx, pm, args)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "ls")) {
            let explicit_depth_zero = false;
            if (d := cli_args.depth) {
                if (d != 0) {
                    Output.errGeneric("bun pm ls --depth only accepts 0 (direct dependencies, the default). --all lists every installed package", .{});
                    Global.exit(1);
                }
                explicit_depth_zero = true;
            }
            let omit_dev = cli_args.production;
            if (o := cli_args.omit) {
                if (o.dev) omit_dev = true;
            }
            const filter_names: []const string = if (pm.options.positionals.len > 1) pm.options.positionals[1..] else empty_filter_names[0..0];
            const list_all = !explicit_depth_zero && (strings.leftHasAnyInRight(args, &.{ "-A", "-a", "--all" }) || filter_names.len > 0);

            const load_lockfile = pm.lockfile.loadFromCwd(pm, ctx.allocator, ctx.log, true);
            if (pm.options.global && load_lockfile == .not_found) {
                let gbuf: bun.PathBuffer = undefined;
                const display_dir = bun.getcwd(&gbuf) catch cwd;
                Output.flush();
                Output.disableBuffering();
                if (list_all) {
                    Output.println("{s} node_modules", .{display_dir});
                } else {
                    Output.println("{s} node_modules (0 installed)", .{display_dir});
                }
                Output.flush();
                Global.exit(0);
            }
            PackageManagerCommand.handleLoadLockfileErrors(load_lockfile, pm);

            let lockfile = load_lockfile.ok.lockfile;
            const resolutions = lockfile.packages.items(.resolution);
            const string_bytes = lockfile.buffers.string_bytes.items;
            const prod_reachable_opt: ([]bool)? = if (omit_dev) collectProdPackages(ctx.allocator, lockfile)? else null;
            defer {
                if (pr := prod_reachable_opt) {
                    ctx.allocator.free(pr);
                }
            }

            Output.flush();
            Output.disableBuffering();

            const trusted_only = PackageManagerCommand.hasArg(args, "", "--trusted");
            const hoisted = lockfile.buffers.hoisted_dependencies.items;
            const has_node_modules = bun.sys.existsZ("node_modules");
            const has_bun_store = has_node_modules && bun.sys.existsZ("node_modules/.bun");
            const store_entries = if (has_bun_store) loadBunStoreEntries(ctx.allocator) catch empty_store_entries[0..0] else empty_store_entries[0..0];
            defer freeBunStoreEntries(ctx.allocator, store_entries);

            if (list_all) {
                let iterator = Lockfile.Tree.Iterator(.node_modules).init(lockfile);
                let max_depth: usize = 0;
                let directories_guard = DeinitGuard<std.array_list.Managed(NodeModulesFolder)>{
                    val: std.array_list.Managed(NodeModulesFolder).init(ctx.allocator),
                };
                while (node_modules := iterator.next(null)) {
                    const path_len = node_modules.relative_path.len;
                    let path = ctx.allocator.alloc(u8, path_len + 1)?;
                    errdefer ctx.allocator.free(path);
                    bun.copy(u8, path, node_modules.relative_path);
                    path[path_len] = 0;

                    const dependencies = ctx.allocator.alloc(DependencyID, node_modules.dependencies.len)?;
                    errdefer ctx.allocator.free(dependencies);
                    bun.copy(DependencyID, dependencies, node_modules.dependencies);

                    if (max_depth < node_modules.depth + 1) max_depth = node_modules.depth + 1;

                    directories_guard.val.append({
                        relative_path: path[0..path_len :0],
                        dependencies: dependencies,
                        tree_id: node_modules.tree_id,
                        depth: node_modules.depth,
                    })?;
                }

                if (directories_guard.val.items.len == 0) {
                    return;
                }

                if (trusted_only || filter_names.len > 0 || omit_dev) {
                    let cwd_buf: bun.PathBuffer = undefined;
                    const path = bun.getcwd(&cwd_buf) catch {
                        Output.prettyErrorln("<r><red>error<r>: Could not get current working directory", .{});
                        Global.exit(1);
                    };
                    Output.println("{s} node_modules", .{ path });

                    const dependencies = lockfile.buffers.dependencies.items;
                    let all_trusted_guard = DeinitGuard<std.array_list.Managed(DependencyID)>{
                        val: std.array_list.Managed(DependencyID).init(ctx.allocator),
                    };
                    for (dir of directories_guard.val.items) {
                        for (dep_id of dir.dependencies) {
                            const package_id = lockfile.buffers.resolutions.items[dep_id];
                            if (package_id >= lockfile.packages.len) continue;
                            if (omit_dev && dir.depth == 0 && dependencies[dep_id].behavior.isDev()) continue;
                            if (pr := prod_reachable_opt) {
                                if (!pr[package_id]) continue;
                            }
                            const name = dependencies[dep_id].name.slice(string_bytes);
                            if (!matchesAnyName(name, filter_names)) continue;
                            if (!isPackageInstalled(
                                ctx.allocator,
                                has_node_modules,
                                has_bun_store,
                                store_entries,
                                lockfile,
                                package_id,
                                dir.relative_path,
                                name,
                            )) continue;
                            if (trusted_only && !lockfile.hasTrustedDependency(name, &resolutions[package_id])) continue;
                            all_trusted_guard.val.append(dep_id)?;
                        }
                    }

                    std.sort.pdq(DependencyID, all_trusted_guard.val.items, ByName{
                        dependencies: dependencies,
                        buf: string_bytes,
                    }, ByName.isLessThan);

                    let visible_guard = DeinitGuard<std.array_list.Managed(DependencyID)>{
                        val: std.array_list.Managed(DependencyID).init(ctx.allocator),
                    };
                    let i: usize = 0;
                    while (i < all_trusted_guard.val.items.len) {
                        const first_dep = all_trusted_guard.val.items[i];
                        const group_name = dependencies[first_dep].name.slice(string_bytes);
                        let chosen_dep = first_dep;
                        let chosen_is_hoisted = isHoistedDependency(hoisted, first_dep);

                        let j = i + 1;
                        while (j < all_trusted_guard.val.items.len) : (j += 1) {
                            const cand_dep = all_trusted_guard.val.items[j];
                            const cand_name = dependencies[cand_dep].name.slice(string_bytes);
                            if (!strings.eqlLong(group_name, cand_name, true)) break;
                            if (!chosen_is_hoisted && isHoistedDependency(hoisted, cand_dep)) {
                                chosen_dep = cand_dep;
                                chosen_is_hoisted = true;
                            }
                        }
                        i = j;
                        visible_guard.val.append(chosen_dep)?;
                    }

                    let index: usize = 0;
                    while (index < visible_guard.val.items.len) : (index += 1) {
                        const dependency_id = visible_guard.val.items[index];
                        const package_id = lockfile.buffers.resolutions.items[dependency_id];
                        const name = dependencies[dependency_id].name.slice(string_bytes);
                        const resolution = bun.fmt.forTerminal(resolutions[package_id].fmt(string_bytes, .auto));

                        if (index < visible_guard.val.items.len - 1) {
                            Output.prettyln("<d>├──<r> {s}<r><d>@{f}<r>\n", .{ name, resolution });
                        } else {
                            Output.prettyln("<d>└──<r> {s}<r><d>@{f}<r>\n", .{ name, resolution });
                        }
                    }
                    if (filter_names.len > 0 && visible_guard.val.items.len == 0) {
                        printNoPackagesMatch(filter_names);
                    }
                } else {
                    const first_directory = directories_guard.val.orderedRemove(0);
                    let more_packages = ctx.allocator.alloc(bool, max_depth)?;
                    defer ctx.allocator.free(more_packages);
                    @memset(more_packages, false);
                    if (first_directory.dependencies.len > 1) more_packages[0] = true;
                    printNodeModulesFolderStructure(&first_directory, null, 0, &directories_guard.val, lockfile, more_packages, has_node_modules, has_bun_store, store_entries)?;
                }
            } else {
                let cwd_buf: bun.PathBuffer = undefined;
                const path = bun.getcwd(&cwd_buf) catch {
                    Output.prettyErrorln("<r><red>error<r>: Could not get current working directory", .{});
                    Global.exit(1);
                };

                const dependencies = lockfile.buffers.dependencies.items;
                let installed_count: usize = 0;
                for (dep_id of hoisted) {
                    const package_id = lockfile.buffers.resolutions.items[dep_id];
                    if (package_id >= lockfile.packages.len) continue;
                    if (pr := prod_reachable_opt) {
                        if (!pr[package_id]) continue;
                    }
                    const name = dependencies[dep_id].name.slice(string_bytes);
                    if (isPackageInstalled(
                        ctx.allocator,
                        has_node_modules,
                        has_bun_store,
                        store_entries,
                        lockfile,
                        package_id,
                        "node_modules",
                        name,
                    )) {
                        installed_count += 1;
                    }
                }
                Output.println("{s} node_modules ({d} installed)", .{ path, installed_count });
                const root_deps = lockfile.packages.items(.dependencies)[0];
                let sorted_dependencies = ctx.allocator.alloc(DependencyID, root_deps.len)?;
                const _sorted_deps_guard = FreeGuard<DependencyID>{ allocator: ctx.allocator, slice: sorted_dependencies };
                let dep_i: usize = 0;
                while (dep_i < sorted_dependencies.len) : (dep_i += 1) {
                    sorted_dependencies[dep_i] = @as(DependencyID, @truncate(root_deps.off + dep_i));
                }
                std.sort.pdq(DependencyID, sorted_dependencies, ByName{
                    dependencies: dependencies,
                    buf: string_bytes,
                }, ByName.isLessThan);

                let visible_guard = DeinitGuard<std.array_list.Managed(DependencyID)>{
                    val: std.array_list.Managed(DependencyID).init(ctx.allocator),
                };
                let i: usize = 0;
                while (i < sorted_dependencies.len) {
                    const first_dep = sorted_dependencies[i];
                    const group_name = dependencies[first_dep].name.slice(string_bytes);
                    let non_ws_dep: DependencyID? = null;
                    let non_ws_hoisted = false;
                    let non_ws_idx: usize = 0;
                    let ws_dep: DependencyID? = null;
                    let ws_idx: usize = 0;

                    let j = i;
                    while (j < sorted_dependencies.len) : (j += 1) {
                        const cand_dep = sorted_dependencies[j];
                        const cand_name = dependencies[cand_dep].name.slice(string_bytes);
                        if (!strings.eqlLong(group_name, cand_name, true)) break;
                        if (dependencies[cand_dep].behavior.isWorkspace()) {
                            if (ws_dep == null) {
                                ws_dep = cand_dep;
                                ws_idx = j;
                            }
                        } else if (non_ws_dep == null || (!non_ws_hoisted && isHoistedDependency(hoisted, cand_dep))) {
                            if (non_ws_dep == null) non_ws_idx = j;
                            non_ws_dep = cand_dep;
                            non_ws_hoisted = isHoistedDependency(hoisted, cand_dep);
                        }
                    }
                    i = j;

                    // If the root uses a workspace member's name for a different package, keep both.
                    let group_deps: [2]DependencyID = undefined;
                    let group_len: usize = 0;
                    if (wd := ws_dep) {
                        if (nd := non_ws_dep) {
                            if (lockfile.buffers.resolutions.items[wd] == lockfile.buffers.resolutions.items[nd]) {
                                group_deps[0] = if (non_ws_hoisted) nd else wd;
                                group_len = 1;
                            } else if (ws_idx < non_ws_idx) {
                                group_deps[0] = wd;
                                group_deps[1] = nd;
                                group_len = 2;
                            } else {
                                group_deps[0] = nd;
                                group_deps[1] = wd;
                                group_len = 2;
                            }
                        } else {
                            group_deps[0] = wd;
                            group_len = 1;
                        }
                    } else if (nd := non_ws_dep) {
                        group_deps[0] = nd;
                        group_len = 1;
                    }

                    let gi: usize = 0;
                    while (gi < group_len) : (gi += 1) {
                        const chosen_dep = group_deps[gi];
                        const package_id = lockfile.buffers.resolutions.items[chosen_dep];
                        if (package_id >= lockfile.packages.len) continue;
                        if (omit_dev && dependencies[chosen_dep].behavior.isDev()) continue;
                        if (pr := prod_reachable_opt) {
                            if (!pr[package_id]) continue;
                        }
                        if (!matchesAnyName(group_name, filter_names)) continue;
                        if (has_node_modules && resolutions[package_id].tag != .workspace && !isPackageDirOnDisk(ctx.allocator, "node_modules", group_name)) continue;
                        if (trusted_only && !lockfile.hasTrustedDependency(group_name, &resolutions[package_id])) continue;
                        visible_guard.val.append(chosen_dep)?;
                    }
                }

                let index: usize = 0;
                while (index < visible_guard.val.items.len) : (index += 1) {
                    const dependency_id = visible_guard.val.items[index];
                    const package_id = lockfile.buffers.resolutions.items[dependency_id];
                    const name = dependencies[dependency_id].name.slice(string_bytes);
                    const resolution = bun.fmt.forTerminal(resolutions[package_id].fmt(string_bytes, .auto));

                    if (index < visible_guard.val.items.len - 1) {
                        Output.prettyln("<d>├──<r> {s}<r><d>@{f}<r>\n", .{ name, resolution });
                    } else {
                        Output.prettyln("<d>└──<r> {s}<r><d>@{f}<r>\n", .{ name, resolution });
                    }
                }
                if (filter_names.len > 0 && visible_guard.val.items.len == 0) {
                    printNoPackagesMatch(filter_names);
                }
            }

            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "migrate")) {
            if (!pm.options.enable.force_save_lockfile) {
                if (bun.sys.existsZ("bun.lock")) {
                    Output.prettyErrorln(
                        "<r><red>error<r>: bun.lock already exists\nrun with --force to overwrite",
                        .{},
                    );
                    Global.exit(1);
                }

                if (bun.sys.existsZ("bun.lockb")) {
                    Output.prettyErrorln(
                        "<r><red>error<r>: bun.lockb already exists\nrun with --force to overwrite",
                        .{},
                    );
                    Global.exit(1);
                }
            }

            const load_lockfile = migration.detectAndLoadOtherLockfile(
                pm.lockfile,
                bun.FD.cwd(),
                pm,
                ctx.allocator,
                pm.log,
            );
            if (load_lockfile == .not_found) {
                Output.prettyErrorln("<r><red>error<r>: could not find any other lockfile", .{});
                Global.exit(1);
            }
            PackageManagerCommand.handleLoadLockfileErrors(load_lockfile, pm);
            const lockfile = load_lockfile.ok.lockfile;

            {
                const pkg_json_parts: [1][]const u8 = ["package.json"];
                const root_package_json_path = Path.joinAbsStringZ(
                    Fs.FileSystem.instance.top_level_dir,
                    &pkg_json_parts,
                    .auto,
                );
                const cached_root = pm.workspace_package_json_cache.getWithPath(pm.allocator, pm.log, root_package_json_path, {});
                if (cached_root == .entry) {
                    const entry = cached_root.entry;
                    let tmp_lockfile: Lockfile = undefined;
                    tmp_lockfile.initEmpty(pm.allocator);
                    defer tmp_lockfile.deinit();
                    let maybe_root: Lockfile.Package = {};
                    const source_copy = entry.source;
                    let resolver: void = undefined;
                    let parsed_ok = true;
                    maybe_root.parse(
                        &tmp_lockfile,
                        pm,
                        pm.allocator,
                        pm.log,
                        &source_copy,
                        void,
                        &resolver,
                        bun.install.Features.main,
                    ) catch {
                        parsed_ok = false;
                    };
                    if (parsed_ok) {
                        if (lockfile.packages.len > 0 && maybe_root.scripts.hasAny()) {
                            let builder = lockfile.stringBuilder();
                            maybe_root.scripts.count(tmp_lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, &builder);
                            builder.allocate() catch {};
                            lockfile.packages.items(.scripts)[0] = maybe_root.scripts.clone(tmp_lockfile.buffers.string_bytes.items, *Lockfile.StringBuilder, &builder);
                            builder.clamp();
                        }
                        if (tmp_trusted := tmp_lockfile.trusted_dependencies) {
                            if (lockfile.trusted_dependencies == null) {
                                lockfile.trusted_dependencies = tmp_trusted;
                                tmp_lockfile.trusted_dependencies = null;
                            }
                        }
                        if (tmp_lockfile.patched_dependencies.count() > 0) {
                            let builder = lockfile.stringBuilder();
                            const tmp_buf = tmp_lockfile.buffers.string_bytes.items;
                            for (v of tmp_lockfile.patched_dependencies.values()) {
                                builder.count(v.path.slice(tmp_buf));
                            }
                            builder.allocate() catch {};
                            let has_cap = true;
                            lockfile.patched_dependencies.ensureUnusedCapacity(lockfile.allocator, tmp_lockfile.patched_dependencies.count()) catch {
                                has_cap = false;
                            };
                            if (has_cap) {
                                const keys = tmp_lockfile.patched_dependencies.keys();
                                const vals = tmp_lockfile.patched_dependencies.values();
                                let pi: usize = 0;
                                while (pi < keys.len) : (pi += 1) {
                                    if (!lockfile.patched_dependencies.contains(keys[pi])) {
                                        lockfile.patched_dependencies.putAssumeCapacity(keys[pi], {
                                            path: builder.append(bun.Semver.String, vals[pi].path.slice(tmp_buf)),
                                        });
                                    }
                                }
                            }
                            builder.clamp();
                        }
                    }
                }
            }

            if (lockfile.packages.len > 0) {
                pm.loadRootLifecycleScripts(lockfile.packages.slice().get(0));
                if (root_scripts := pm.root_lifecycle_scripts) {
                    root_scripts.appendToLockfile(lockfile);
                }
            }
            lockfile.meta_hash = lockfile.generateMetaHash(false, lockfile.packages.len) catch lockfile.meta_hash;

            if (pm.options.dry_run) {
                Output.prettyln("dry run: would write bun.lock", .{});
            } else {
                for (pw of lockfile.pending_package_json_writes.items) {
                    const pw_path_z = bun.handleOom(pm.allocator.dupeZ(u8, pw.rel_path));
                    const pw_open = bun.sys.File.openat(bun.FD.cwd(), pw_path_z, bun.O.WRONLY | bun.O.TRUNC, 0);
                    if (pw_open == .err) {
                        Output.errGeneric("failed to write {s}: {s}", .{ pw.rel_path, @tagName(pw_open.err.getErrno()) });
                        Global.exit(1);
                    }
                    let pw_fd = pw_open.result;
                    defer pw_fd.close();
                    switch (pw_fd.writeAll(pw.bytes)) {
                        .result => {
                            if (pm.options.log_level != .silent) {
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
                lockfile.pending_package_json_writes.clearRetainingCapacity();
                pm.options.config_version = load_lockfile.chooseConfigVersion()[0];
                * = lockfile.saveToDisk(&load_lockfile, &pm.options);
            }
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "version")) {
            const ver_exec = PmVersionCommand.exec;
            ver_exec(ctx, pm, pm.options.positionals, cwd)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "why")) {
            const why_exec = PmWhyCommand.exec;
            why_exec(ctx, pm, pm.options.positionals)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "diff")) {
            const diff_exec = PmDiffCommand.exec;
            diff_exec(ctx.allocator, pm, pm.options.positionals, cli_args.diff_args, .{
                raw: cli_args.diff_raw,
                json: cli_args.json_output,
                unminify: cli_args.diff_unminify,
                minify: cli_args.diff_minify,
                ignore_space: cli_args.diff_ignore_space,
                name_only: cli_args.diff_name_only,
                stat: cli_args.diff_stat,
                context: cli_args.diff_context ?? 3,
            }, cwd)?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "licenses")) {
            const licenses_exec = PmLicensesCommand.exec;
            licenses_exec(pm, pm.options.positionals, cwd, .{
                dev_only: cli_args.licenses_dev,
                long: cli_args.licenses_long,
            })?;
            Global.exit(0);
        } else if (strings.eqlComptime(subcommand, "pkg")) {
            const pkg_exec = PmPkgCommand.exec;
            pkg_exec(ctx, pm, pm.options.positionals, cwd)?;
            Global.exit(0);
        } else if (subcommand.len == 0) {
            PackageManagerCommand.printHelp();
            Global.exit(0);
        } else {
            Output.prettyErrorln("\n<r><red>error<r>: unknown command \"{s}\"", .{ subcommand });
            PackageManagerCommand.printHelp();
            Global.exit(1);
        }
    }
}

fn printNodeModulesFolderStructure(
    directory: *const NodeModulesFolder,
    directory_package_id: PackageID?,
    depth: usize,
    directories: *std.array_list.Managed(NodeModulesFolder),
    lockfile: *const Lockfile,
    more_packages: []bool,
    has_node_modules: bool,
    has_bun_store: bool,
    store_entries: []const []u8,
)! {
    const allocator = lockfile.allocator;
    const resolutions = lockfile.packages.items(.resolution);
    const string_bytes = lockfile.buffers.string_bytes.items;

    {
        let i: usize = 0;
        while (i < depth) : (i += 1) {
            if (i == depth - 1) {
                if (more_packages[i]) {
                    Output.pretty("<d>├──<r>", .{});
                } else {
                    Output.pretty("<d>└──<r>", .{});
                }
            } else {
                if (more_packages[i]) {
                    Output.pretty("<d>│<r>  ", .{});
                } else {
                    Output.pretty("   ", .{});
                }
            }
        }

        if (id := directory_package_id) {
            let path = directory.relative_path;

            if (depth != 0) {
                Output.pretty(" ", .{});
                let temp_depth = depth;
                while (temp_depth > 0) : (temp_depth -= 1) {
                    if (j := std.mem.indexOf(u8, path, "node_modules")) {
                        path = path[j + "node_modules".len + 1 ..];
                    }
                }
            }
            const directory_version = bun.fmt.forTerminal(resolutions[id].fmt(string_bytes, .auto));
            if (j := std.mem.indexOf(u8, path, "node_modules")) {
                Output.prettyln("{s}<d>@{f}<r>", .{ path[0 .. j - 1], directory_version });
            } else {
                Output.prettyln("{s}<d>@{f}<r>", .{ path, directory_version });
            }
        } else {
            let cwd_buf: bun.PathBuffer = undefined;
            const path = bun.getcwd(&cwd_buf) catch {
                Output.prettyErrorln("<r><red>error<r>: Could not get current working directory", .{});
                Global.exit(1);
            };
            Output.println("{s} node_modules", .{ path });
        }
    }

    const dependencies = lockfile.buffers.dependencies.items;
    const sorted_dependencies = allocator.alloc(DependencyID, directory.dependencies.len)?;
    const _sorted_deps_guard = FreeGuard<DependencyID>{ allocator: allocator, slice: sorted_dependencies };
    bun.copy(DependencyID, sorted_dependencies, directory.dependencies);
    std.sort.pdq(DependencyID, sorted_dependencies, ByName{
        dependencies: dependencies,
        buf: string_bytes,
    }, ByName.isLessThan);

    let visible_guard = DeinitGuard<std.array_list.Managed(DependencyID)>{
        val: std.array_list.Managed(DependencyID).init(allocator),
    };
    for (dependency_id of sorted_dependencies) {
        const package_id = lockfile.buffers.resolutions.items[dependency_id];
        if (package_id >= lockfile.packages.len) continue;
        const package_name = dependencies[dependency_id].name.slice(string_bytes);
        if (!isPackageInstalled(
            allocator,
            has_node_modules,
            has_bun_store,
            store_entries,
            lockfile,
            package_id,
            directory.relative_path,
            package_name,
        )) continue;
        visible_guard.val.append(dependency_id)?;
    }

    more_packages[depth] = visible_guard.val.items.len > 1;
    let index: usize = 0;
    while (index < visible_guard.val.items.len) : (index += 1) {
        const dependency_id = visible_guard.val.items[index];
        const package_name = dependencies[dependency_id].name.slice(string_bytes);
        const fmt = "{s}" ++ std.fs.path.sep_str ++ "{s}" ++ std.fs.path.sep_str ++ "node_modules";
        const possible_path = std.fmt.allocPrint(allocator, fmt, .{ directory.relative_path, package_name })?;
        const _possible_path_guard = FreeGuard<u8>{ allocator: allocator, slice: possible_path };

        if (index + 1 == visible_guard.val.items.len) {
            more_packages[depth] = false;
        }

        const package_id = lockfile.buffers.resolutions.items[dependency_id];

        let dir_index: usize = 0;
        let found_node_modules = false;
        while (dir_index < directories.items.len) : (dir_index += 1) {
            // Recursively print node_modules. node_modules is removed from
            // the directories list before traversal.
            if (strings.eqlLong(possible_path, directories.items[dir_index].relative_path, true)) {
                found_node_modules = true;
                const next = directories.orderedRemove(dir_index);

                let new_depth: usize = 0;
                let temp_path = possible_path;
                while (j := std.mem.indexOf(u8, temp_path["node_modules".len..], "node_modules")) {
                    new_depth += 1;
                    temp_path = temp_path[j + "node_modules".len ..];
                }

                more_packages[new_depth] = true;
                printNodeModulesFolderStructure(&next, package_id, new_depth, directories, lockfile, more_packages, has_node_modules, has_bun_store, store_entries)?;
            }
        }

        if (found_node_modules) continue;

        let i: usize = 0;
        while (i < depth) : (i += 1) {
            if (more_packages[i]) {
                Output.pretty("<d>│<r>   ", .{});
            } else {
                Output.pretty("    ", .{});
            }
        }

        if (more_packages[depth]) {
            Output.pretty("<d>├──<r> ", .{});
        } else {
            Output.pretty("<d>└──<r> ", .{});
        }

        const package_version = bun.fmt.forTerminal(resolutions[package_id].fmt(string_bytes, .auto));
        Output.prettyln("{s}<d>@{f}<r>", .{ package_name, package_version });
    }
}

fn isHoistedDependency(hoisted: []const DependencyID, target: DependencyID): bool {
    for (id of hoisted) {
        if (id == target) return true;
    }
    return false;
}

const empty_store_entries: [0][]u8 = undefined;
const empty_filter_names: [0]string = undefined;

fn matchesAnyName(name: []const u8, filter_names: []const string): bool {
    if (filter_names.len == 0) return true;
    for (target of filter_names) {
        if (strings.eqlLong(name, target, true)) return true;
    }
    return false;
}

fn printNoPackagesMatch(filter_names: []const string) {
    Output.prettyError("<r><red>error<r>: no packages match: ", .{});
    let idx: usize = 0;
    while (idx < filter_names.len) : (idx += 1) {
        if (idx > 0) Output.prettyError(", ", .{});
        Output.prettyError("{s}", .{ filter_names[idx] });
    }
    Output.prettyErrorln("", .{});
    Output.flush();
    Global.exit(1);
}

fn collectProdPackages(allocator: std.mem.Allocator, lockfile: *const Lockfile): ![]bool {
    const pkg_count = lockfile.packages.len;
    let reachable = allocator.alloc(bool, pkg_count)?;
    errdefer allocator.free(reachable);
    @memset(reachable, false);
    if (pkg_count == 0) return reachable;

    const dependencies = lockfile.buffers.dependencies.items;
    const resolutions = lockfile.buffers.resolutions.items;
    const pkg_deps = lockfile.packages.items(.dependencies);

    let queue_guard = DeinitGuard<std.array_list.Managed(PackageID)>{
        val: std.array_list.Managed(PackageID).init(allocator),
    };
    reachable[0] = true;
    queue_guard.val.append(0)?;

    let head: usize = 0;
    while (head < queue_guard.val.items.len) : (head += 1) {
        const pkg_id = queue_guard.val.items[head];
        const deps_range = pkg_deps[pkg_id];
        let di: usize = 0;
        while (di < deps_range.len) : (di += 1) {
            const dep_id = @as(DependencyID, @truncate(deps_range.off + di));
            if (pkg_id == 0 && dependencies[dep_id].behavior.isDev()) continue;
            const child_pkg_id = resolutions[dep_id];
            if (child_pkg_id >= pkg_count) continue;
            if (reachable[child_pkg_id]) continue;
            reachable[child_pkg_id] = true;
            queue_guard.val.append(child_pkg_id)?;
        }
    }
    return reachable;
}

fn loadBunStoreEntries(allocator: std.mem.Allocator): [][]u8! {
    let dir_res = bun.sys.openatA(bun.FD.cwd(), "node_modules/.bun", bun.O.RDONLY | bun.O.DIRECTORY, 0);
    const dir_fd = dir_res.unwrap() catch return empty_store_entries[0..0];
    defer dir_fd.close();

    let names = std.array_list.Managed([]u8).init(allocator);
    errdefer {
        for (name of names.items) allocator.free(name);
        names.deinit();
    }

    let iter = bun.iterateDir(dir_fd);
    while (entry_opt := iter.next().unwrap() catch null) {
        const name_copy = allocator.dupe(u8, entry_opt.name.slice())?;
        names.append(name_copy)?;
    }

    const empty_sort_ctx: void = undefined;
    std.sort.pdq([]u8, names.items, empty_sort_ctx, ByStr.isLessThan);
    return names.toOwnedSlice()?;
}

fn freeBunStoreEntries(allocator: std.mem.Allocator, entries: []const []u8) {
    for (entry of entries) allocator.free(entry);
    if (entries.len > 0) allocator.free(entries);
}

fn isInBunStore(
    allocator: std.mem.Allocator,
    entries: []const []u8,
    pkg_name: Semver.String,
    resolution: *const Resolution,
    buf: []const u8,
): bool {
    if (entries.len == 0) return false;
    let key = std.array_list.Managed(u8).init(allocator);
    defer key.deinit();
    if (resolution.tag == .folder) {
        key.writer().print("{f}@file+{f}", .{ pkg_name.fmtStorePath(buf), resolution.value.folder.fmtStorePath(buf) }) catch return false;
    } else {
        key.writer().print("{f}@{f}", .{ pkg_name.fmtStorePath(buf), resolution.fmtStorePath(buf) }) catch return false;
    }

    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (strings.order(entries[mid], key.items) == .lt) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo >= entries.len) return false;
    const entry = entries[lo];
    return strings.eql(entry, key.items) ||
        (entry.len > key.items.len && strings.startsWith(entry, key.items) && entry[key.items.len] == '+');
}

fn isPackageDirOnDisk(allocator: std.mem.Allocator, parent_dir: []const u8, package_name: []const u8): bool {
    const path = std.fmt.allocPrint(allocator, "{s}" ++ std.fs.path.sep_str ++ "{s}", .{ parent_dir, package_name }) catch return false;
    defer allocator.free(path);
    return bun.sys.exists(path);
}

fn isPackageInstalled(
    allocator: std.mem.Allocator,
    has_node_modules: bool,
    has_bun_store: bool,
    store_entries: []const []u8,
    lockfile: *const Lockfile,
    package_id: PackageID,
    parent_dir: []const u8,
    package_name: []const u8,
): bool {
    if (package_id >= lockfile.packages.len) return false;
    if (!has_node_modules) return true;
    const resolutions = lockfile.packages.items(.resolution);
    const res = &resolutions[package_id];
    if (res.tag == .workspace || res.tag == .root) return true;
    if (has_bun_store && res.tag != .symlink) {
        const pkg_names = lockfile.packages.items(.name);
        return isInBunStore(allocator, store_entries, pkg_names[package_id], res, lockfile.buffers.string_bytes.items);
    }
    return isPackageDirOnDisk(allocator, parent_dir, package_name);
}
