// Source: bun-v1.5.0 src/install/yarn.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import Dependency from "./dependency.zig";
import Npm from "./npm.zig";
import { Bin } from "./bin.zig";
import { Integrity } from "./integrity.zig";
import { Resolution } from "./resolution.zig";
import Semver from "../semver/semver.zig";
import Install from "./install.zig";
import Lockfile from "./lockfile.zig";
import yarn_berry from "./yarn_berry.zig";
import migration from "./migration.zig";

type string = []const u8;
type Allocator = std.mem.Allocator;
type String = Semver.String;
type DependencyID = Install.DependencyID;
type PackageID = Install.PackageID;
type LoadResult = Lockfile.LoadResult;
type Environment = bun.Environment;
type logger = bun.logger;
type strings = bun.strings;
const stringHash = String.Builder.stringHash;
type StringMap = bun.StringHashMap(string);
type StringList = std.array_list.Managed(string);
type DependencyList = std.array_list.Managed(Dependency);
type OwnedKeyPackageMap = bun.StringHashMap(PackageID);

pub struct DeinitGuard<T> {
    target: *T!,
    ~init() {
        unsafe { _.target.deinit(); }
    }
}

pub struct FreeGuard<T> {
    allocator: Allocator,
    slice: T,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub struct OwnedKeysGuard<T> {
    allocator: Allocator,
    map: *T!,
    ~init() {
        unsafe {
            let it = _.map.keyIterator();
            while (k := it.next()) {
                _.allocator.free(k.*);
            }
            _.map.deinit();
        }
    }
}

pub struct YarnNpmAlias {
    package: string,
    version: string,
}

pub struct DepSectionSpec {
    header: string,
    behavior: Dependency.Behavior,
}

const dep_sections: [4]DepSectionSpec = [
    DepSectionSpec{ header: "dependencies:", behavior: .{ .prod = true } },
    DepSectionSpec{ header: "optionalDependencies:", behavior: .{ .optional = true } },
    DepSectionSpec{ header: "peerDependencies:", behavior: .{ .peer = true } },
    DepSectionSpec{ header: "devDependencies:", behavior: .{ .dev = true } },
];

fn isTarballPath(file: string): bool {
    return strings.endsWithComptime(file, ".tgz") || strings.endsWithComptime(file, ".tar.gz");
}

fn isSafeResolvedTag(resolved: string): bool {
    if (resolved.len == 0 || resolved.len > 256) return false;
    if (resolved[0] == '-') return false;
    if (strings.eqlComptime(resolved, ".") || strings.eqlComptime(resolved, "..")) return false;
    for (b of resolved) {
        const ok = (b >= 'a' && b <= 'z') ||
            (b >= 'A' && b <= 'Z') ||
            (b >= '0' && b <= '9') ||
            b == '-' || b == '_' || b == '.';
        if (!ok) return false;
    }
    return true;
}

fn githubTarballTag(allocator: Allocator, owner: string, repo: string, commit: string): !string? {
    const short_len = @min(commit.len, 7);
    const tag = std.fmt.allocPrint(allocator, "{s}-{s}-{s}", .{ owner, repo, commit[0..short_len] })?;
    if (isSafeResolvedTag(tag)) {
        return tag;
    }
    unsafe { allocator.free(tag); }
    return null;
}

fn isRangeAfterNpmProtocol(target: string): bool {
    if (target.len == 0) return false;
    const c = target[0];
    return (c >= '0' && c <= '9') || c == '^' || c == '~' || c == '<' || c == '>' || c == '=' || c == '*';
}

fn withoutNpmProtocol(literal: string): string {
    if (!strings.hasPrefixComptime(literal, "npm:")) return literal;
    const target = literal["npm:".len..];
    const scope_len: usize = if (target.len > 0 && target[0] == '@') 1 else 0;
    const has_at = strings.indexOfChar(target[scope_len..], '@') != null;
    if (!has_at && isRangeAfterNpmProtocol(target)) {
        return target;
    }
    return literal;
}

fn withoutTrailingSep(path: string): string {
    let end = path.len;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) {
        end -= 1;
    }
    return path[0..end];
}

fn linkPathForLockfile(allocator: Allocator, raw_path: string): !string {
    const trimmed = withoutTrailingSep(raw_path);
    if (trimmed.len == 0) {
        return unsafe { allocator.dupe(u8, ".") }?;
    }
    if (strings.eqlComptime(trimmed, ".") ||
        strings.eqlComptime(trimmed, "..") ||
        strings.hasPrefixComptime(trimmed, "./") ||
        strings.hasPrefixComptime(trimmed, "../") ||
        strings.hasPrefixComptime(trimmed, "/") ||
        strings.startsWithWindowsDriveLetter(trimmed))
    {
        return unsafe { allocator.dupe(u8, trimmed) }?;
    }
    return std.fmt.allocPrint(allocator, "./{s}", .{trimmed})?;
}

pub struct YarnLockEntry {
    specs: []string,
    name: string = "",
    version: string = "",
    resolved: string? = null,
    resolved_owned: bool = false,
    integrity: string? = null,
    dependencies: [4]StringMap? = [ null, null, null, null ],
    commit: string? = null,
    workspace: bool = false,
    file: string? = null,
    link: string? = null,
    os: Npm.Negatable(Npm.OperatingSystem) = Npm.OperatingSystem.none.negatable(),
    cpu: Npm.Negatable(Npm.Architecture) = Npm.Architecture.none.negatable(),
    git_repo_name: string? = null,

    fn deinit(*_, allocator: Allocator) {
        unsafe { allocator.free(_.specs); }
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.dependencies[i] != null) {
                _.dependencies[i].?.deinit();
            }
        }
        if (_.resolved_owned) {
            if (r := _.resolved) {
                unsafe { allocator.free(r); }
            }
        }
        if (f := _.file) {
            unsafe { allocator.free(f); }
        }
        if (l := _.link) {
            unsafe { allocator.free(l); }
        }
        if (g := _.git_repo_name) {
            unsafe { allocator.free(g); }
        }
    }

    /// The alias spec may follow plain specs of the same package on yarn's shared key line.
    static fn packageNameOf(specs: []const string): string {
        const first: string = if (specs.len > 0) YarnLockEntry.getNameFromSpec(specs[0]) else "";
        for (spec of specs) {
            if (target := YarnLockEntry.npmAliasTarget(spec)) {
                return target;
            }
        }
        return first;
    }

    /// Returns `<name>` for `alias@npm:<name>@<range>`, and `null` for every other kind of specifier.
    static fn npmAliasTarget(spec: string): string? {
        const alias_end = strings.indexOf(spec, "@npm:") ?? return null;
        const range = withoutNpmProtocol(spec[alias_end + 1 ..]);
        if (!strings.hasPrefixComptime(range, "npm:")) return null;
        const parsed = YarnLockEntry.parseNpmAlias(range["npm:".len..]);
        if (parsed.package.len == 0) return null;
        return parsed.package;
    }

    fn hasDirectUrlSpec(): bool {
        for (spec of _.specs) {
            if (strings.indexOf(spec, "@https://") != null || strings.indexOf(spec, "@http://") != null) {
                return true;
            }
        }
        return false;
    }

    /// The identity that consolidation and the package-id pass both use. Git entries are identified by repository.
    fn dedupeName(): string {
        if (repo_name := _.git_repo_name) {
            if (!_.hasDirectUrlSpec()) {
                return repo_name;
            }
        }
        return _.name;
    }

    static fn getNameFromSpec(spec: string): string {
        if (spec.len == 0) return "";
        const unquoted = if (spec.len >= 2 && spec[0] == '"' && spec[spec.len - 1] == '"')
            spec[1 .. spec.len - 1]
        else
            spec;

        if (unquoted.len == 0) return "";
        if (unquoted[0] == '@') {
            if (second_at := strings.indexOf(unquoted[1..], "@")) {
                const end_idx = second_at + 1;
                return unquoted[0..end_idx];
            }
            return unquoted;
        }

        if (npm_idx := strings.indexOf(unquoted, "@npm:")) {
            return unquoted[0..npm_idx];
        } else if (url_idx := strings.indexOf(unquoted, "@https://")) {
            return unquoted[0..url_idx];
        } else if (git_idx := strings.indexOf(unquoted, "@git+")) {
            return unquoted[0..git_idx];
        } else if (gh_idx := strings.indexOf(unquoted, "@github:")) {
            return unquoted[0..gh_idx];
        } else if (file_idx := strings.indexOf(unquoted, "@file:")) {
            return unquoted[0..file_idx];
        } else if (idx := strings.indexOf(unquoted, "@")) {
            return unquoted[0..idx];
        }
        return unquoted;
    }

    static fn isGitDependency(version: string): bool {
        if (strings.hasPrefixComptime(version, "https://github.com/")) {
            const github_path = version["https://github.com/".len..];
            // An archive download's `#` is yarn's tarball hash, not a commit.
            return !Dependency.isGitHubTarballPath(YarnLockEntry.urlWithoutHash(github_path));
        }
        return strings.hasPrefixComptime(version, "git+") ||
            strings.hasPrefixComptime(version, "git://") ||
            strings.hasPrefixComptime(version, "github:");
    }

    /// Did a spec (a semver range, a dist-tag, or an `npm:` alias of one) ask a registry for it?
    fn isRegistryEntry(): bool {
        for (spec of _.specs) {
            const name = YarnLockEntry.getNameFromSpec(spec);
            const range: string = if (name.len + 1 <= spec.len) spec[name.len + 1 ..] else "";
            const effective_range: string = if (strings.hasPrefixComptime(range, "npm:"))
                YarnLockEntry.parseNpmAlias(range["npm:".len..]).version
            else
                range;
            if (Dependency.Version.Tag.infer(effective_range).isNPM()) {
                return true;
            }
        }
        return false;
    }

    static fn isRemoteTarball(version: string): bool {
        return strings.hasPrefixComptime(version, "https://") && strings.endsWithComptime(version, ".tgz");
    }

    /// yarn v1 writes tarball `resolved` fields as `<url>#<sha1 of the tarball>`.
    static fn urlWithoutHash(resolved: string): string {
        if (hash_idx := strings.indexOfChar(resolved, '#')) {
            return resolved[0..hash_idx];
        }
        return resolved;
    }

    /// The `integrity` line or, without one, the sha1 after the `#` in a tarball's `resolved`.
    fn tarballIntegrity(): Integrity {
        const integrity = if (int_str := _.integrity) Integrity.parse(int_str) else Integrity{};
        // In a git entry, the `#` in `resolved` is followed by a commit, not by the tarball's sha1.
        if (integrity.tag.isSupported() || _.commit != null) {
            return integrity;
        }
        const resolved = _.resolved ?? "";
        if (hash_idx := strings.indexOfChar(resolved, '#')) {
            const sha1 = resolved[hash_idx + 1 ..];
            if (sha1.len == 40) {
                return Integrity.parseSHASum(sha1) catch integrity;
            }
        }
        return integrity;
    }

    static fn filePathFromSpec(allocator: Allocator, spec: string): !string {
        const written = if (strings.hasPrefixComptime(spec, "file:")) spec["file:".len..] else spec;
        let buf = unsafe { allocator.dupe(u8, written) }?;
        defer unsafe { allocator.free(buf); }
        if (!isTarballPath(written)) {
            let ci: usize = 0;
            while (ci < buf.len) : (ci += 1) {
                if (buf[ci] == '\\') buf[ci] = '/';
            }
        }
        let path: string = buf;
        while (strings.hasPrefixComptime(path, "./")) {
            path = path["./".len..];
        }
        path = withoutTrailingSep(path);
        return unsafe { allocator.dupe(u8, path) };
    }

    /// `https://registry.npmjs.org/@scope/name/-/name-1.0.0.tgz` -> `@scope/name`
    static fn getPackageNameFromDefaultRegistryUrl(url: string): string? {
        let host_and_path: string = undefined;
        if (strings.hasPrefixComptime(url, "https://")) {
            host_and_path = url["https://".len..];
        } else if (strings.hasPrefixComptime(url, "http://")) {
            host_and_path = url["http://".len..];
        } else {
            return null;
        }
        let path: string = undefined;
        if (strings.hasPrefixComptime(host_and_path, "registry.npmjs.org/")) {
            path = host_and_path["registry.npmjs.org/".len..];
        } else if (strings.hasPrefixComptime(host_and_path, "registry.yarnpkg.com/")) {
            path = host_and_path["registry.yarnpkg.com/".len..];
        } else {
            return null;
        }
        // `-` is a valid package name, so the first "/-/" can be inside `@scope/-`.
        let scope_len: usize = 0;
        if (strings.hasPrefixComptime(path, "@")) {
            const scope_end = std.mem.indexOfScalar(u8, path, '/') ?? return null;
            if (scope_end == "@".len) return null;
            scope_len = scope_end + 1;
        }
        const rel_slash = std.mem.indexOfScalar(u8, path[scope_len..], '/') ?? return null;
        const name_len = scope_len + rel_slash;
        const name = path[0..name_len];
        const rest = path[name_len..];
        if (strings.hasPrefixComptime(rest, "/-/") && Dependency.isSafeInstallFolderName(name)) {
            return name;
        }
        return null;
    }

    /// A `github:` shorthand resolves to its `https://github.com/` URL.
    fn setGitSource(*_, allocator: Allocator, version: string)! {
        const raw_url = if (strings.hasPrefixComptime(version, "git+")) version["git+".len..] else version;
        if (hash_idx := strings.indexOfChar(raw_url, '#')) {
            _.commit = raw_url[hash_idx + 1 ..];
        } else {
            _.commit = null;
        }
        const url = YarnLockEntry.urlWithoutHash(raw_url);
        if (strings.hasPrefixComptime(version, "github:")) {
            const github_path = version["github:".len..];
            const path = YarnLockEntry.urlWithoutHash(github_path);
            if (slash_idx := strings.indexOfChar(path, '/')) {
                const repo = path[slash_idx + 1 ..];
                if (old := _.git_repo_name) unsafe { allocator.free(old); }
                _.git_repo_name = unsafe { allocator.dupe(u8, repo) }?;
            }
            if (_.resolved_owned) {
                if (old_r := _.resolved) unsafe { allocator.free(old_r); }
            }
            _.resolved = std.fmt.allocPrint(allocator, "https://github.com/{s}", .{path})?;
            _.resolved_owned = true;
            return;
        }
        if (strings.indexOf(url, "github.com") != null) {
            const remaining = if (idx := strings.indexOf(url, "github.com/"))
                url[idx + "github.com/".len ..]
            else
                url;
            if (slash_idx := strings.indexOfChar(remaining, '/')) {
                const after_owner = remaining[slash_idx + 1 ..];
                const repo = if (strings.endsWithComptime(after_owner, ".git"))
                    after_owner[0 .. after_owner.len - ".git".len]
                else
                    after_owner;
                if (old := _.git_repo_name) unsafe { allocator.free(old); }
                _.git_repo_name = unsafe { allocator.dupe(u8, repo) }?;
            }
        }
        if (_.resolved_owned) {
            if (old_r := _.resolved) unsafe { allocator.free(old_r); }
            _.resolved_owned = false;
        }
        _.resolved = url;
    }

    /// Splits `npm:<name>@<range>` into (name, range). The `@` of a scoped `<name>` isn't the separator.
    static fn parseNpmAlias(version: string): YarnNpmAlias {
        const target = if (strings.hasPrefixComptime(version, "npm:")) version["npm:".len..] else version;
        const scope_len: usize = if (target.len > 0 && target[0] == '@') 1 else 0;
        const at_rel = strings.indexOfChar(target[scope_len..], '@') ?? return YarnNpmAlias{
            package: target,
            version: "*",
        };
        const split_pos = scope_len + at_rel;
        const name = target[0..split_pos];
        const range = target[split_pos + 1 ..];
        return YarnNpmAlias{
            package: name,
            version: if (range.len == 0) "*" else range,
        };
    }
}

pub struct YarnLock {
    pub const Entry = YarnLockEntry;

    entries: std.array_list.Managed(YarnLockEntry),
    entry_by_name_version: bun.StringHashMap(usize),
    allocator: Allocator,

    static fn init(allocator: Allocator): YarnLock {
        return .{
            .entries = std.array_list.Managed(YarnLockEntry).init(allocator),
            .entry_by_name_version = bun.StringHashMap(usize).init(allocator),
            .allocator = allocator,
        };
    }

    fn deinit(*_) {
        for (*entry of _.entries.items) {
            entry.deinit(_.allocator);
        }
        _.entries.deinit();
        let it = _.entry_by_name_version.keyIterator();
        while (k := it.next()) {
            unsafe { _.allocator.free(k.*); }
        }
        _.entry_by_name_version.deinit();
    }

    fn parse(*_, content: string)! {
        let lines = strings.split(content, "\n");
        let current_entry: YarnLockEntry? = null;
        let current_specs = StringList.init(_.allocator);
        const _guard_current_specs = DeinitGuard<@TypeOf(current_specs)>{ target: unsafe { &current_specs } };

        let current_dep_type: usize? = null;

        while (line_ := lines.next()) {
            const line = std.mem.trimRight(u8, line_, " \r\t");
            if (line.len == 0 || line[0] == '#') continue;

            let indent: usize = 0;
            while (indent < line.len && line[indent] == ' ') indent += 1;

            const trimmed = strings.trim(line[indent..], " \r\t");
            if (trimmed.len == 0) continue;

            if (indent == 0 && strings.endsWithComptime(trimmed, ":")) {
                if (current_entry != null) {
                    _.consolidateAndAppendEntry(current_entry.?)?;
                    current_entry = null;
                }

                current_specs.clearRetainingCapacity();
                const specs_str = trimmed[0 .. trimmed.len - 1];
                let specs_it = strings.split(specs_str, ",");
                while (spec := specs_it.next()) {
                    const spec_trimmed = strings.trim(spec, " \"");
                    if (spec_trimmed.len == 0) continue;
                    current_specs.append(spec_trimmed)?;
                }

                const duped_specs = unsafe { _.allocator.dupe(string, current_specs.items) }?;
                let new_entry = YarnLockEntry{
                    .specs = duped_specs,
                    .name = YarnLockEntry.packageNameOf(duped_specs),
                    .version = "",
                };

                for (spec of current_specs.items) {
                    const spec_name = YarnLockEntry.getNameFromSpec(spec);
                    const range: string = if (spec_name.len + 1 <= spec.len) spec[spec_name.len + 1 ..] else "";
                    if (strings.hasPrefixComptime(range, "link:")) {
                        const raw_link = range["link:".len..];
                        new_entry.link = linkPathForLockfile(_.allocator, raw_link)?;
                        break;
                    }
                    if (strings.hasPrefixComptime(range, "file:") ||
                        strings.hasPrefixComptime(range, "./") ||
                        strings.hasPrefixComptime(range, "../"))
                    {
                        new_entry.file = YarnLockEntry.filePathFromSpec(_.allocator, range)?;
                        break;
                    }
                }

                current_entry = new_entry;
                current_dep_type = null;
                continue;
            }

            if (current_entry == null) continue;

            if (indent > 0) {
                let matched_section: usize? = null;
                let si: usize = 0;
                while (si < dep_sections.len) : (si += 1) {
                    if (strings.eql(trimmed, dep_sections[si].header)) {
                        matched_section = si;
                        break;
                    }
                }
                if (sec_idx := matched_section) {
                    current_dep_type = sec_idx;
                    if (current_entry.?.dependencies[sec_idx] == null) {
                        current_entry.?.dependencies[sec_idx] = StringMap.init(_.allocator);
                    }
                    continue;
                }

                if (dep_type := current_dep_type) {
                    if (space_idx := strings.indexOf(trimmed, " ")) {
                        const key = strings.trim(trimmed[0..space_idx], " \"");
                        const value = strings.trim(trimmed[space_idx + 1 ..], " \"");
                        if (current_entry.?.dependencies[dep_type] == null) {
                            current_entry.?.dependencies[dep_type] = StringMap.init(_.allocator);
                        }
                        current_entry.?.dependencies[dep_type].?.put(key, value)?;
                    }
                    continue;
                }

                if (space_idx := strings.indexOf(trimmed, " ")) {
                    const key = strings.trim(trimmed[0..space_idx], " ");
                    const value = strings.trim(trimmed[space_idx + 1 ..], " \"");

                    if (strings.eqlComptime(key, "version")) {
                        current_entry.?.version = value;

                        if (strings.hasPrefixComptime(value, "workspace:") || strings.eqlComptime(value, "*")) {
                            current_entry.?.workspace = true;
                        } else if (strings.hasPrefixComptime(value, "file:") ||
                            strings.hasPrefixComptime(value, "./") ||
                            strings.hasPrefixComptime(value, "../"))
                        {
                            if (old_f := current_entry.?.file) unsafe { _.allocator.free(old_f); }
                            current_entry.?.file = YarnLockEntry.filePathFromSpec(_.allocator, value)?;
                        } else if (YarnLockEntry.isGitDependency(value)) {
                            current_entry.?.setGitSource(_.allocator, value)?;
                        } else if (strings.hasPrefixComptime(value, "npm:")) {
                            current_entry.?.version = YarnLockEntry.parseNpmAlias(value).version;
                        } else if (YarnLockEntry.isRemoteTarball(value)) {
                            if (current_entry.?.resolved_owned) {
                                if (old_r := current_entry.?.resolved) unsafe { _.allocator.free(old_r); }
                                current_entry.?.resolved_owned = false;
                            }
                            current_entry.?.resolved = value;
                        }
                    } else if (strings.eqlComptime(key, "resolved")) {
                        if (current_entry.?.resolved_owned) {
                            if (old_r := current_entry.?.resolved) unsafe { _.allocator.free(old_r); }
                            current_entry.?.resolved_owned = false;
                        }
                        current_entry.?.resolved = value;
                        if (YarnLockEntry.isGitDependency(value)) {
                            current_entry.?.setGitSource(_.allocator, value)?;
                        }
                    } else if (strings.eqlComptime(key, "integrity")) {
                        current_entry.?.integrity = value;
                    } else if ((strings.eqlComptime(key, "os") || strings.eqlComptime(key, "cpu")) &&
                        value.len >= 2 &&
                        value[0] == '[' &&
                        value[value.len - 1] == ']')
                    {
                        let item_it = strings.split(value[1 .. value.len - 1], ",");
                        while (item := item_it.next()) {
                            const trimmed_item = strings.trim(item, " \"");
                            if (strings.eqlComptime(key, "os")) {
                                current_entry.?.os.apply(trimmed_item);
                            } else {
                                current_entry.?.cpu.apply(trimmed_item);
                            }
                        }
                    }
                }
            }
        }

        if (current_entry != null) {
            _.consolidateAndAppendEntry(current_entry.?)?;
        }
    }

    fn consolidateAndAppendEntry(*_, new_entry_in: YarnLockEntry)! {
        let new_entry = new_entry_in;
        if (new_entry.specs.len == 0) {
            new_entry.deinit(_.allocator);
            return;
        }
        // Every `link:` entry has version 0.0.0, so the key needs the path to tell them apart.
        const link_part: string = new_entry.link ?? "";
        // A name and a version only identify a package when it comes from a registry.
        const is_reg = new_entry.isRegistryEntry();
        const file_part: string = if (is_reg) "" else (new_entry.file ?? "");
        const resolved_part: string = if (is_reg) "" else (new_entry.resolved ?? "");
        const commit_part: string = if (is_reg) "" else (new_entry.commit ?? "");

        const key = std.fmt.allocPrint(_.allocator, "{s}\n{s}\n{s}\n{s}\n{s}\n{s}", .{
            new_entry.dedupeName(),
            new_entry.version,
            link_part,
            file_part,
            resolved_part,
            commit_part,
        })?;

        if (existing_idx := _.entry_by_name_version.get(key)) {
            unsafe { _.allocator.free(key); }
            const existing = &_.entries.items[existing_idx];
            const old_specs = existing.specs;
            const combined = unsafe { _.allocator.alloc(string, old_specs.len + new_entry.specs.len) }?;
            @memcpy(combined[0..old_specs.len], old_specs);
            @memcpy(combined[old_specs.len..], new_entry.specs);
            unsafe { _.allocator.free(old_specs); }
            existing.specs = combined;
            new_entry.deinit(_.allocator);
            return;
        }

        const idx = _.entries.items.len;
        _.entries.append(new_entry)?;
        _.entry_by_name_version.put(key, idx)?;
    }
}

/// Parses `<workspace_path>/package.json` (the root's for `null`) the way `bun install` does.
fn appendPackageJson(
    lockfile: *Lockfile,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
    workspace_path: String?,
): !Lockfile.Package {
    let path_buf: bun.PathBuffer = undefined;
    let abs_path: string = undefined;
    if (ws_path := workspace_path) {
        const ws_slice_fn = Semver.String.slice;
        const ws_slice = ws_slice_fn(&ws_path, lockfile.buffers.string_bytes.items);
        const parts: [2]string = [ ws_slice, "package.json" ];
        abs_path = bun.path.joinAbsStringBuf(bun.fs.FileSystem.instance.top_level_dir, &path_buf, &parts, .auto);
    } else {
        const parts: [1]string = [ "package.json" ];
        abs_path = bun.path.joinAbsStringBuf(bun.fs.FileSystem.instance.top_level_dir, &path_buf, &parts, .auto);
    }

    const cache_res = manager.workspace_package_json_cache.getWithPath(allocator, log, abs_path, .{});
    let source: logger.Source = undefined;
    let root_expr: bun.ast.Expr = undefined;
    switch (cache_res) {
        .entry entry_ptr => {
            // Cloned value because parsing the root's `workspaces` grows the cache holding this entry.
            source = entry_ptr.source;
            root_expr = entry_ptr.root;
        },
        .read_err e => {
            log.addErrorFmt(null, logger.Loc.Empty, allocator, "Could not read \"{s}\": {s}", .{ abs_path, @errorName(e) }) catch {};
            return e;
        },
        .parse_err => {
            return error.InvalidPackageJSON;
        },
    }

    let pkg: Lockfile.Package = {};
    let dummy_resolver: void = undefined;
    if (ws_path := workspace_path) {
        pkg.parseWithJSON(
            lockfile,
            manager,
            allocator,
            log,
            &source,
            root_expr,
            void,
            &dummy_resolver,
            Install.Features.workspace,
        )?;
        pkg.resolution = Resolution.init(.{ .workspace = ws_path });
    } else {
        pkg.parseWithJSON(
            lockfile,
            manager,
            allocator,
            log,
            &source,
            root_expr,
            void,
            &dummy_resolver,
            Install.Features.main,
        )?;
    }
    return lockfile.appendPackage(pkg)?;
}

/// Only the exact `name@range` key binds. An entry that merely satisfies the range is a different
/// resolution. Returns `null` when unresolved & unlocked; returns `Install.invalid_package_id` to
/// keep the dependency unresolved (optional peer / frozen peer).
fn bindImporterDependency(
    lockfile: *const Lockfile,
    dep: *const Dependency,
    spec_to_package_id: *const OwnedKeyPackageMap,
    workspace_id_by_path: *const OwnedKeyPackageMap,
    spec_buf: *std.array_list.Managed(u8),
): PackageID? {
    const string_bytes = lockfile.buffers.string_bytes.items;
    if (dep.version.tag == .workspace) {
        const ws_path = dep.version.value.workspace.slice(string_bytes);
        return workspace_id_by_path.get(ws_path);
    }

    // Yarn never locked these peers, so bind them the way loading a bun.lock does.
    if (dep.behavior.isPeer()) {
        if (dep.behavior.isOptionalPeer()) {
            // Bound by the hoister, as after a fresh resolve.
            return Install.invalid_package_id;
        }
        let range = dep.version;
        if (dep.version.tag == .catalog) {
            if (cat_dep := lockfile.catalogs.get(lockfile, dep.version.value.catalog, dep.name)) {
                range = cat_dep.version;
            }
        }
        const name_hash = migration.peerCandidateNameHash(dep, &range, string_bytes);
        const resolutions = lockfile.packages.items(.resolution);
        if (matched := migration.resolvePeerDepByRange(&range, name_hash, &lockfile.package_index, resolutions, string_bytes)) {
            return matched;
        }
        return migration.newestPackageForHash(name_hash, &lockfile.package_index);
    }

    // yarn.lock spells a `file:` or `link:` path relative to yarn.lock. The parsed path matches
    // that; the literal in a workspace's package.json is relative to the workspace.
    let protocol: string = "";
    let range_str: string = dep.version.literal.slice(string_bytes);
    if (dep.version.tag == .folder) {
        protocol = "file:";
        range_str = dep.version.value.folder.slice(string_bytes);
    } else if (dep.version.tag == .symlink) {
        protocol = "link:";
        range_str = dep.version.value.symlink.slice(string_bytes);
    }

    spec_buf.clearRetainingCapacity();
    spec_buf.appendSlice(dep.name.slice(string_bytes)) catch return null;
    spec_buf.append('@') catch return null;
    spec_buf.appendSlice(protocol) catch return null;
    spec_buf.appendSlice(range_str) catch return null;
    return spec_to_package_id.get(spec_buf.items);
}

/// Packages `0..importer_count` (root, then workspaces) own every row in the buffers so far.
/// Returns those without an entry.
fn bindImporterDependencies(
    lockfile: *Lockfile,
    allocator: Allocator,
    importer_count: usize,
    spec_to_package_id: *const OwnedKeyPackageMap,
    workspace_id_by_path: *const OwnedKeyPackageMap,
    frozen: bool,
): !DependencyList {
    const declared_len = lockfile.buffers.dependencies.items.len;
    const declared = unsafe { allocator.dupe(Dependency, lockfile.buffers.dependencies.items) }?;
    const _guard_declared = FreeGuard<@TypeOf(declared)>{ allocator: allocator, slice: declared };

    lockfile.buffers.dependencies.clearRetainingCapacity();
    lockfile.buffers.resolutions.clearRetainingCapacity();

    let spec_buf = std.array_list.Managed(u8).init(allocator);
    const _guard_spec_buf = DeinitGuard<@TypeOf(spec_buf)>{ target: unsafe { &spec_buf } };

    let unlocked = DependencyList.init(allocator);
    let cursor: usize = 0;

    let pkg_id: usize = 0;
    while (pkg_id < importer_count) : (pkg_id += 1) {
        const declared_slice = lockfile.packages.items(.dependencies)[pkg_id];
        const off = @as(u32, @intCast(lockfile.buffers.dependencies.items.len));
        const end = @min(cursor + @as(usize, @intCast(declared_slice.len)), declared_len);

        while (cursor < end) : (cursor += 1) {
            const dep = declared[cursor];
            const bound = bindImporterDependency(
                lockfile,
                &dep,
                spec_to_package_id,
                workspace_id_by_path,
                &spec_buf,
            );
            let res_id: PackageID? = bound;
            if (res_id == null && frozen && dep.behavior.isPeer()) {
                // yarn.lock never lists the project's own peer dependencies, so a frozen install
                // leaves this one unresolved.
                res_id = Install.invalid_package_id;
            }
            if (resolution := res_id) {
                lockfile.buffers.dependencies.append(allocator, dep)?;
                lockfile.buffers.resolutions.append(allocator, resolution)?;
            } else {
                // `bun install` resolves it, like a dependency added after yarn.lock was written.
                unlocked.append(dep)?;
            }
        }

        const len = @as(u32, @intCast(lockfile.buffers.dependencies.items.len)) - off;
        lockfile.packages.items(.dependencies)[pkg_id] = .{ .off = off, .len = len };
        lockfile.packages.items(.resolutions)[pkg_id] = .{ .off = off, .len = len };
    }

    return unlocked;
}

pub fn migrateYarnLockfile(
    lockfile: *Lockfile,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
    data: string,
    dir: bun.FD,
): !LoadResult {
    // Yarn reads a file as v1 only when the marker is in the comment lines at its top.
    const is_berry = strings.containsComptime(data, "\n__metadata:") || strings.hasPrefixComptime(data, "__metadata:");
    let has_v1_marker = false;
    if (at := strings.indexOf(data, "# yarn lockfile v1")) {
        if (is_berry) {
            has_v1_marker = true;
            let pre_lines = strings.split(data[0..at], "\n");
            while (ln := pre_lines.next()) {
                if (ln.len > 0 && ln[0] != '#' && !strings.eqlComptime(ln, "\r")) {
                    has_v1_marker = false;
                    break;
                }
            }
        } else {
            has_v1_marker = true;
        }
    }
    if (!has_v1_marker) {
        if (is_berry) {
            return yarn_berry.migrateYarnBerryLockfile(lockfile, manager, allocator, log, data, dir);
        }
        return error.UnsupportedYarnLockfileVersion;
    }

    let yarn_lock = YarnLock.init(allocator);
    const _guard_yarn_lock = DeinitGuard<@TypeOf(yarn_lock)>{ target: unsafe { &yarn_lock } };
    yarn_lock.parse(data)?;

    lockfile.initEmpty(allocator);
    Install.initializeStore();
    bun.analytics.Features.yarn_migration += 1;

    const root = appendPackageJson(lockfile, manager, allocator, log, null)?;
    if (comptime Environment.allow_assert) {
        bun.assert(root.@"meta".id == 0);
    }

    let workspace_id_by_path = OwnedKeyPackageMap.init(allocator);
    const _guard_ws_map = OwnedKeysGuard<@TypeOf(workspace_id_by_path)>{ allocator: allocator, map: unsafe { &workspace_id_by_path } };

    // Snapshot root workspace paths before calling appendPackageJson (which appends to buffers).
    let ws_paths_to_load = std.array_list.Managed(String).init(allocator);
    const _guard_ws_paths = DeinitGuard<@TypeOf(ws_paths_to_load)>{ target: unsafe { &ws_paths_to_load } };
    {
        const root_start = @as(usize, @intCast(root.dependencies.off));
        const root_end = root_start + @as(usize, @intCast(root.dependencies.len));
        let di = root_start;
        while (di < root_end) : (di += 1) {
            const dep = lockfile.buffers.dependencies.items[di];
            if (!dep.behavior.isWorkspace()) continue;
            if (dep.version.tag != .workspace) continue;
            ws_paths_to_load.append(dep.version.value.workspace)?;
        }
    }

    for (ws_path of ws_paths_to_load.items) {
        const ws_pkg = appendPackageJson(lockfile, manager, allocator, log, ws_path)?;
        const key_slice_fn = Semver.String.slice;
        const key_slice = key_slice_fn(&ws_path, lockfile.buffers.string_bytes.items);
        if (!workspace_id_by_path.contains(key_slice)) {
            const owned_key = unsafe { allocator.dupe(u8, key_slice) }?;
            workspace_id_by_path.put(owned_key, ws_pkg.@"meta".id)?;
        }
    }

    const importer_count = lockfile.packages.len;

    // An entry whose resolution cannot be built gets no package. Its specs are then treated as if
    // yarn.lock had no entry for them.
    let yarn_entry_to_package_id = unsafe { allocator.alloc(PackageID, yarn_lock.entries.items.len) }?;
    const _guard_yarn_ids = FreeGuard<@TypeOf(yarn_entry_to_package_id)>{ allocator: allocator, slice: yarn_entry_to_package_id };
    @memset(yarn_entry_to_package_id, Install.invalid_package_id);

    const verbose = manager.options.log_level.isVerbose();
    let string_buf = lockfile.stringBuf();

    let ei: usize = 0;
    while (ei < yarn_lock.entries.items.len) : (ei += 1) {
        const entry = yarn_lock.entries.items[ei];
        const is_direct_url_dep = entry.hasDirectUrlSpec();
        const base_name = entry.name;

        const resolved_url: string? = if (r := entry.resolved) YarnLockEntry.urlWithoutHash(r) else null;
        let name_to_use = base_name;
        if (entry.commit != null && entry.git_repo_name != null) {
            name_to_use = entry.git_repo_name.?;
        } else if (is_direct_url_dep) {
            if (r := resolved_url) {
                if (reg_name := YarnLockEntry.getPackageNameFromDefaultRegistryUrl(r)) {
                    name_to_use = reg_name;
                }
            }
        }

        const name_hash = stringHash(name_to_use);
        const pkg_name = string_buf.appendWithHash(name_to_use, name_hash)?;

        let resolution = Resolution{};
        if (entry.workspace) {
            resolution = Resolution.init(.{ .workspace = string_buf.append(base_name)? });
        } else if (file := entry.file) {
            if (isTarballPath(file)) {
                resolution = Resolution.init(.{ .local_tarball = string_buf.append(file)? });
            } else {
                resolution = Resolution.init(.{ .folder = string_buf.append(file)? });
            }
        } else if (link := entry.link) {
            resolution = Resolution.init(.{ .symlink = string_buf.append(link)? });
        } else if (commit := entry.commit) {
            if (resolved := entry.resolved) {
                let owner_str: string = "";
                let repo_str: string = resolved;
                if (idx := strings.indexOf(resolved, "github.com/")) {
                    const after_github = resolved[idx + "github.com/".len ..];
                    if (slash_idx := strings.indexOfChar(after_github, '/')) {
                        owner_str = after_github[0..slash_idx];
                        const raw_repo = after_github[slash_idx + 1 ..];
                        repo_str = if (strings.endsWithComptime(raw_repo, ".git"))
                            raw_repo[0 .. raw_repo.len - ".git".len]
                        else
                            raw_repo;
                    }
                }
                const is_github = owner_str.len > 0 && repo_str.len > 0;
                const committish = if (is_github) commit[0..@min(7, commit.len)] else commit;
                const package_name = entry.git_repo_name ?? repo_str;

                let repo_resolved = String{};
                if (is_github) {
                    if (tag_opt := githubTarballTag(allocator, owner_str, repo_str, commit)?) {
                        const _guard_tag = FreeGuard<@TypeOf(tag_opt)>{ allocator: allocator, slice: tag_opt };
                        repo_resolved = string_buf.append(tag_opt)?;
                    }
                    resolution = Resolution.init(.{
                        .github = .{
                            .owner = string_buf.append(owner_str)?,
                            .repo = string_buf.append(repo_str)?,
                            .committish = string_buf.append(committish)?,
                            .resolved = repo_resolved,
                            .package_name = string_buf.append(package_name)?,
                        },
                    });
                } else {
                    const committish_str = string_buf.append(committish)?;
                    resolution = Resolution.init(.{
                        .git = .{
                            .owner = string_buf.append(owner_str)?,
                            .repo = string_buf.append(repo_str)?,
                            .committish = committish_str,
                            .resolved = committish_str,
                            .package_name = string_buf.append(package_name)?,
                        },
                    });
                }
            }
        } else {
            // yarn locks a spec like `owner/repo` to the host's tarball URL for the commit.
            const is_registry_entry = entry.isRegistryEntry();
            let handled_non_registry = false;
            if (resolved := resolved_url) {
                if (is_direct_url_dep || !is_registry_entry) {
                    resolution = Resolution.init(.{ .remote_tarball = string_buf.append(resolved)? });
                    handled_non_registry = true;
                }
            } else if (!is_registry_entry) {
                handled_non_registry = true;
            }

            if (!handled_non_registry) {
                const version_str = string_buf.append(entry.version)?;
                const result = Semver.Version.parse(version_str.sliced(lockfile.buffers.string_bytes.items));
                if (!result.valid) {
                    // An off-registry tarball (codeload and the like) installs from its URL.
                    if (resolved := resolved_url) {
                        const scope_href = strings.withoutTrailingSlash(manager.options.scope.url.href);
                        if (YarnLockEntry.isRemoteTarball(resolved) &&
                            YarnLockEntry.getPackageNameFromDefaultRegistryUrl(resolved) == null &&
                            !strings.hasPrefix(resolved, scope_href))
                        {
                            resolution = Resolution.init(.{ .remote_tarball = string_buf.append(resolved)? });
                        }
                    }
                } else {
                    // The bare URL that a fresh install records. Empty means the configured registry.
                    let url = String{};
                    if (resolved := resolved_url) {
                        const is_default_reg = strings.hasPrefixComptime(resolved, "https://registry.yarnpkg.com/") ||
                            strings.hasPrefixComptime(resolved, "https://registry.npmjs.org/");
                        if (!is_default_reg) {
                            url = string_buf.append(resolved)?;
                        }
                    }
                    resolution = Resolution.init(.{
                        .npm = .{
                            .url = url,
                            .version = result.version.min(),
                        },
                    });
                }
            }
        }

        if (resolution.tag == .uninitialized) {
            if (verbose) {
                let specs_buf = std.array_list.Managed(u8).init(allocator);
                const _guard_specs_buf = DeinitGuard<@TypeOf(specs_buf)>{ target: unsafe { &specs_buf } };
                let spec_i: usize = 0;
                for (spec of entry.specs) {
                    if (spec_i > 0) specs_buf.appendSlice(", ")?;
                    specs_buf.appendSlice(spec)?;
                    spec_i += 1;
                }
                let reason_alloc: string? = null;
                let reason_str: string = "";
                if (entry.version.len == 0) {
                    reason_str = "missing \"version\" field";
                } else if (!Semver.Version.parse(Semver.SlicedString.init(entry.version, entry.version)).valid) {
                    const msg = std.fmt.allocPrint(allocator, "invalid version \"{f}\"", .{bun.fmt.escapeControlChars(entry.version)})?;
                    reason_alloc = msg;
                    reason_str = msg;
                } else {
                    reason_str = "missing \"resolved\" field";
                }
                bun.Output.warn("skipping \"{f}\" from yarn.lock: {s}", .{
                    bun.fmt.redacted(bun.fmt.forTerminal(specs_buf.items)),
                    reason_str,
                });
                if (rb := reason_alloc) {
                    unsafe { allocator.free(rb); }
                }
            }
            continue;
        }

        const appended_id = @as(PackageID, @intCast(lockfile.packages.len));
        yarn_entry_to_package_id[ei] = appended_id;

        let pkg = Lockfile.Package{
            .name = pkg_name,
            .name_hash = name_hash,
            .resolution = resolution,
            .dependencies = .{},
            .resolutions = .{},
            .@"meta": .{
                .id = appended_id,
                .origin = .npm,
                .arch = entry.cpu.combine(),
                .os = entry.os.combine(),
                .man_dir = String{},
                .has_install_script = .false,
                .integrity = entry.tarballIntegrity(),
            },
            .bin = Bin.init(),
            .scripts = .{},
        };

        // yarn.lock does not record bins. For a `file:` folder or a `link:`, they are read from the
        // package.json on disk.
        if (resolution.tag == .folder || resolution.tag == .symlink) {
            const folder_opt: string? = entry.file ?? entry.link;
            if (folder := folder_opt) {
                let pkg_path_buf: bun.PathBuffer = undefined;
                const parts: [2]string = [ folder, "package.json" ];
                const abs_pkg_json = bun.path.joinAbsStringBuf(bun.fs.FileSystem.instance.top_level_dir, &pkg_path_buf, &parts, .auto);
                const cache_res = manager.workspace_package_json_cache.getWithPath(allocator, log, abs_pkg_json, .{});
                switch (cache_res) {
                    .entry e_ptr => {
                        migration.parseManifestBin(allocator, lockfile, &pkg, e_ptr.root)?;
                    },
                    else => {},
                }
            }
        }

        lockfile.packages.append(allocator, pkg)?;
        lockfile.getOrPutID(appended_id, name_hash)?;
    }

    let spec_to_package_id = OwnedKeyPackageMap.init(allocator);
    const _guard_spec_map = OwnedKeysGuard<@TypeOf(spec_to_package_id)>{ allocator: allocator, map: unsafe { &spec_to_package_id } };

    let si: usize = 0;
    while (si < yarn_lock.entries.items.len) : (si += 1) {
        const pkg_id = yarn_entry_to_package_id[si];
        if (pkg_id == Install.invalid_package_id) continue;
        const entry = yarn_lock.entries.items[si];

        for (spec of entry.specs) {
            if (!spec_to_package_id.contains(spec)) {
                const owned_spec = unsafe { allocator.dupe(u8, spec) }?;
                spec_to_package_id.put(owned_spec, pkg_id)?;
            } else {
                spec_to_package_id.put(spec, pkg_id)?;
            }
        }
        // yarn.lock spells the path as package.json does, with or without `./`.
        // `bindImporterDependency` looks it up in normalized form, so that form is added too.
        if (file := entry.file) {
            const norm_key = std.fmt.allocPrint(allocator, "{s}@file:{s}", .{ entry.name, file })?;
            if (spec_to_package_id.contains(norm_key)) {
                spec_to_package_id.put(norm_key, pkg_id)?;
                unsafe { allocator.free(norm_key); }
            } else {
                spec_to_package_id.put(norm_key, pkg_id)?;
            }
        } else if (link := entry.link) {
            const norm_key = std.fmt.allocPrint(allocator, "{s}@link:{s}", .{ entry.name, link })?;
            if (spec_to_package_id.contains(norm_key)) {
                spec_to_package_id.put(norm_key, pkg_id)?;
                unsafe { allocator.free(norm_key); }
            } else {
                spec_to_package_id.put(norm_key, pkg_id)?;
            }
        }
    }

    let unlocked = bindImporterDependencies(
        lockfile,
        allocator,
        importer_count,
        &spec_to_package_id,
        &workspace_id_by_path,
        manager.options.enable.frozen_lockfile,
    )?;
    const _guard_unlocked = DeinitGuard<@TypeOf(unlocked)>{ target: unsafe { &unlocked } };

    let key_buf = std.array_list.Managed(u8).init(allocator);
    const _guard_key_buf = DeinitGuard<@TypeOf(key_buf)>{ target: unsafe { &key_buf } };

    let yi: usize = 0;
    while (yi < yarn_lock.entries.items.len) : (yi += 1) {
        const pkg_id = yarn_entry_to_package_id[yi];
        if (pkg_id == Install.invalid_package_id) continue;
        const entry = yarn_lock.entries.items[yi];

        const deps_off = @as(u32, @intCast(lockfile.buffers.dependencies.items.len));
        let sec_i: usize = 0;
        while (sec_i < 4) : (sec_i += 1) {
            const maybe_deps = entry.dependencies[sec_i];
            if (maybe_deps == null) continue;
            const behavior = dep_sections[sec_i].behavior;
            let deps_map = maybe_deps.?;
            let dep_it = deps_map.iterator();
            while (dep_entry := dep_it.next()) {
                const dep_name = dep_entry.key_ptr.*;
                const dep_version_literal = dep_entry.value_ptr.*;

                const name_hash = stringHash(dep_name);
                const dep_name_string = string_buf.appendWithHash(dep_name, name_hash)?;
                const dep_version_string = string_buf.append(dep_version_literal)?;
                const string_bytes = lockfile.buffers.string_bytes.items;
                const sliced_string = dep_version_string.sliced(string_bytes);
                let parsed_version = Dependency.parse(
                    allocator,
                    dep_name_string,
                    name_hash,
                    sliced_string.slice,
                    &sliced_string,
                    log,
                    null,
                ) ?? Dependency.Version.zeroed;
                parsed_version.literal = dep_version_string;

                let res_id: PackageID = Install.invalid_package_id;
                if (behavior.isPeer()) {
                    if (!behavior.isOptionalPeer()) {
                        const peer_hash = migration.peerCandidateNameHash(&Dependency{
                            .name = dep_name_string,
                            .name_hash = name_hash,
                            .version = parsed_version,
                            .behavior = behavior,
                        }, &parsed_version, string_bytes);
                        const pkg_resolutions = lockfile.packages.items(.resolution);
                        if (matched := migration.resolvePeerDepByRange(&parsed_version, peer_hash, &lockfile.package_index, pkg_resolutions, string_bytes)) {
                            res_id = matched;
                        } else {
                            key_buf.clearRetainingCapacity();
                            key_buf.appendSlice(dep_name)?;
                            key_buf.append('@')?;
                            key_buf.appendSlice(dep_version_literal)?;
                            if (locked := spec_to_package_id.get(key_buf.items)) {
                                res_id = locked;
                            }
                        }
                    }
                } else {
                    key_buf.clearRetainingCapacity();
                    key_buf.appendSlice(dep_name)?;
                    key_buf.append('@')?;
                    key_buf.appendSlice(dep_version_literal)?;
                    if (locked := spec_to_package_id.get(key_buf.items)) {
                        res_id = locked;
                    } else if (parsed_version.tag == .npm) {
                        // When a workspace's version satisfies the range, yarn links the workspace and
                        // writes no yarn.lock entry for it.
                        const npm_ver = parsed_version.value.npm;
                        const ws_nh = stringHash(npm_ver.name.slice(string_bytes));
                        if (ws_path := migration.linkedWorkspacePath(
                            manager.options.link_workspace_packages,
                            lockfile,
                            ws_nh,
                            &npm_ver.version,
                            string_bytes,
                        )) {
                            const ws_slice_fn2 = Semver.String.slice;
                            if (ws_pkg_id := workspace_id_by_path.get(ws_slice_fn2(&ws_path, string_bytes))) {
                                res_id = ws_pkg_id;
                            }
                        }
                    }
                }

                lockfile.buffers.dependencies.append(allocator, Dependency{
                    .name = dep_name_string,
                    .name_hash = name_hash,
                    .version = parsed_version,
                    .behavior = behavior,
                })?;
                lockfile.buffers.resolutions.append(allocator, res_id)?;
            }
        }

        const dep_count = @as(u32, @intCast(lockfile.buffers.dependencies.items.len)) - deps_off;
        const pkg_idx = @as(usize, @intCast(pkg_id));
        lockfile.packages.items(.dependencies)[pkg_idx] = .{ .off = deps_off, .len = dep_count };
        lockfile.packages.items(.resolutions)[pkg_idx] = .{ .off = deps_off, .len = dep_count };
    }

    migration.warnUnlockedDependencies(manager, lockfile, "yarn.lock", unlocked.items);
    migration.tagWorkspaceLinks(lockfile, manager.options.link_workspace_packages);
    lockfile.resolve(log) catch return error.LockfileResolveFailed;

    lockfile.fetchNecessaryPackageMetadataAfterYarnOrPnpmMigration(manager, true, false)?;

    if (Environment.allow_assert) {
        lockfile.verifyData()?;
    }

    lockfile.meta_hash = lockfile.generateMetaHash(false, lockfile.packages.len)?;

    return LoadResult{ .ok = .{
        .lockfile = lockfile,
        .migrated = .yarn,
        .loaded_from_binary_lockfile = false,
        .serializer_result = .{},
        .format = .binary,
    } };
}
