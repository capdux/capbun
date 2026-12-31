// Source: bun-v1.5.0 src/install/yarn_berry.rs | Eco: bun-only
import std from "std";
import bun from "bun";
import Dependency from "./dependency.zig";
import { Bin } from "./bin.zig";
import { Integrity } from "./integrity.zig";
import { Resolution } from "./resolution.zig";
import Semver from "../semver/semver.zig";
import Install from "./install.zig";
import Lockfile from "./lockfile.zig";

type string = []const u8;
type Allocator = std.mem.Allocator;
type String = Semver.String;
type PackageID = Install.PackageID;
type LoadResult = Lockfile.LoadResult;
type Environment = bun.Environment;
type JSON = bun.json;
type logger = bun.logger;
type strings = bun.strings;
const stringHash = String.Builder.stringHash;

pub struct DeinitGuard<T> {
    target: *T!,
    ~init() {
        unsafe { _.target.deinit(); }
    }
}

pub struct CloseGuard<T> {
    target: *T!,
    ~init() {
        unsafe { _.target.close(); }
    }
}

pub struct FreeGuard<T> {
    allocator: Allocator,
    slice: T,
    ~init() {
        unsafe { _.allocator.free(_.slice); }
    }
}

pub enum DepKind {
    prod,
    dev,
    optional,
    peer,
}

pub struct BerryDep {
    name: string,
    range: string,
    kind: DepKind,
}

pub struct BerryEntry {
    specs: []string,
    version: string,
    resolution: string,
    deps: std.array_list.Managed(BerryDep),
    peer_deps: std.array_list.Managed(BerryDep),
    is_workspace: bool,
    package_id: PackageID,
}

pub struct BerryEntriesGuard {
    allocator: Allocator,
    list: *std.array_list.Managed(BerryEntry)!,
    ~init() {
        for (*entry of _.list.items) {
            unsafe { _.allocator.free(entry.specs); }
            entry.deps.deinit();
            entry.peer_deps.deinit();
        }
        _.list.deinit();
    }
}

fn fail(manager: *Install.PackageManager, comptime fmt: string, args: auto): anyerror {
    if (manager.options.log_level != .silent) {
        bun.Output.errGeneric(fmt, args);
    }
    return error.InvalidYarnBerryLockfile;
}

fn parseMetadataVersion(data: string): i64? {
    let in_meta = false;
    let it = std.mem.splitScalar(u8, data, '\n');
    while (raw := it.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;
        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}
        if (indent == 0 && strings.endsWithComptime(trimmed, ":")) {
            if (in_meta) return null;
            if (strings.eqlComptime(trimmed, "__metadata:")) {
                in_meta = true;
                continue;
            }
        }
        if (in_meta && strings.hasPrefixComptime(trimmed, "version:")) {
            const val = unquote(trimmed["version:".len..]);
            return std.fmt.parseInt(i64, val, 10) catch null;
        }
    }
    return null;
}

fn hasMetadataVersion(data: string): bool {
    return parseMetadataVersion(data) != null;
}

pub fn isBerryLockfile(data: string): bool {
    let it = std.mem.splitScalar(u8, data, '\n');
    while (raw := it.next()) {
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len == 0 || line[0] == '#') continue;
        return strings.eqlComptime(line, "__metadata:");
    }
    return false;
}

fn redactUrlPassword(allocator: Allocator, s: string): string {
    if (scheme := std.mem.indexOf(u8, s, "://")) {
        const after_scheme = scheme + 3;
        const rest = s[after_scheme..];
        const slash = std.mem.indexOfScalar(u8, rest, '/') ?? rest.len;
        const auth = rest[0..slash];
        if (at := std.mem.lastIndexOfScalar(u8, auth, '@')) {
            return std.fmt.allocPrint(allocator, "{s}***{s}", .{ s[0..after_scheme], rest[at..] }) catch s;
        }
    }
    return s;
}

fn findKeyColon(s: string): usize? {
    let in_quote: u8 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (in_quote != 0) {
            if (ch == '\\' && i + 1 < s.len) {
                i += 1;
            } else if (ch == in_quote) {
                in_quote = 0;
            }
        } else if (ch == '"' || ch == '\'') {
            in_quote = ch;
        } else if (ch == ':') {
            return i;
        }
    }
    return null;
}

fn unquote(s: string): string {
    const t = std.mem.trim(u8, s, " \t\r");
    if (t.len >= 2 && t[0] == '"' && t[t.len - 1] == '"') {
        return t[1 .. t.len - 1];
    }
    return t;
}

fn isNpmAlias(range: string): bool {
    if (!strings.hasPrefixComptime(range, "npm:")) return false;
    const inner = range[4..];
    const start: usize = if (inner.len > 0 && inner[0] == '@') 1 else 0;
    return std.mem.indexOfScalar(u8, inner[start..], '@') != null;
}

fn normalizeRangeForKey(range: string): string {
    if (strings.hasPrefixComptime(range, "npm:") && !isNpmAlias(range)) {
        return range[4..];
    }
    return range;
}

fn splitDescriptor(spec: string): [2]string {
    const start: usize = if (spec.len > 0 && spec[0] == '@') 1 else 0;
    if (rel := std.mem.indexOfScalar(u8, spec[start..], '@')) {
        const at = start + rel;
        return [spec[0..at], normalizeRangeForKey(spec[at + 1 ..])];
    }
    return [spec, ""];
}

pub struct MultiPatch {
    pkg_key: string,
    count: usize,
    first_file: string,
}

pub struct RootDepMatch {
    pid: PackageID,
    range: string,
}

pub struct RegState {
    default_reg: string = "",
    has_default: bool = false,
}

fn parseYarnRc(
    manager: *Install.PackageManager,
    scratch: Allocator,
    rc_data: string,
    rc_filename: string,
    catalog_map: *bun.StringHashMap(string),
    reg_state: *RegState,
    yarn_scope_registries: *bun.StringHashMap(string),
    load_catalogs: bool,
    check_pkg_ext: bool,
)! {
    let in_catalog = false;
    let in_catalogs = false;
    let in_npm_scopes = false;
    let in_pkg_ext = false;
    let in_ext_deps = false;
    let cur_cat: string = "";
    let cur_scope: string = "";
    let cur_ext_key: string = "";
    let rc_it = std.mem.splitScalar(u8, rc_data, '\n');
    while (raw := rc_it.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;
        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}
        if (indent == 0) {
            in_catalog = strings.eqlComptime(trimmed, "catalog:");
            in_catalogs = strings.eqlComptime(trimmed, "catalogs:");
            in_npm_scopes = strings.eqlComptime(trimmed, "npmScopes:");
            in_pkg_ext = strings.eqlComptime(trimmed, "packageExtensions:");
            in_ext_deps = false;
            cur_cat = "";
            cur_scope = "";
            cur_ext_key = "";
            if (!in_catalog && !in_catalogs && !in_npm_scopes && !in_pkg_ext) {
                if (colon := findKeyColon(trimmed)) {
                    const k = unquote(trimmed[0..colon]);
                    const v_raw = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    if ((strings.hasPrefixComptime(v_raw, "[") && !strings.endsWithComptime(v_raw, "]")) ||
                        (strings.hasPrefixComptime(v_raw, "{") && !strings.endsWithComptime(v_raw, "}")))
                    {
                        return fail(manager, "{s} is not valid YAML", .{rc_filename});
                    }
                    const v = unquote(v_raw);
                    if (strings.eqlComptime(k, "npmRegistryServer") && !reg_state.has_default) {
                        reg_state.default_reg = v;
                        reg_state.has_default = true;
                    }
                }
            }
        } else if (load_catalogs && in_catalog && indent == 2) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                const ck = std.fmt.allocPrint(scratch, "\x00{s}", .{k})?;
                catalog_map.put(ck, v)?;
            }
        } else if (load_catalogs && in_catalogs && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            cur_cat = unquote(trimmed[0 .. trimmed.len - 1]);
        } else if (load_catalogs && in_catalogs && indent == 4 && cur_cat.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                const ck = std.fmt.allocPrint(scratch, "{s}\x00{s}", .{ cur_cat, k })?;
                catalog_map.put(ck, v)?;
            }
        } else if (in_npm_scopes && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            cur_scope = unquote(trimmed[0 .. trimmed.len - 1]);
        } else if (in_npm_scopes && indent == 4 && cur_scope.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const k = unquote(trimmed[0..colon]);
                const v = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(k, "npmRegistryServer") && !yarn_scope_registries.contains(cur_scope)) {
                    yarn_scope_registries.put(cur_scope, v)?;
                }
            }
        } else if (check_pkg_ext && in_pkg_ext && indent == 2 && strings.endsWithComptime(trimmed, ":")) {
            cur_ext_key = unquote(trimmed[0 .. trimmed.len - 1]);
            in_ext_deps = false;
        } else if (check_pkg_ext && in_pkg_ext && indent == 4 && cur_ext_key.len > 0) {
            in_ext_deps = strings.eqlComptime(trimmed, "dependencies:") ||
                strings.eqlComptime(trimmed, "optionalDependencies:") ||
                strings.eqlComptime(trimmed, "peerDependencies:");
        } else if (check_pkg_ext && in_pkg_ext && in_ext_deps && indent == 6 && cur_ext_key.len > 0) {
            if (colon := findKeyColon(trimmed)) {
                const v = std.mem.trim(u8, unquote(trimmed[colon + 1 ..]), &std.ascii.whitespace);
                if (v.len == 0 ||
                    strings.hasPrefixComptime(v, "file:") ||
                    strings.hasPrefixComptime(v, "link:") ||
                    strings.hasPrefixComptime(v, "workspace:") ||
                    strings.hasPrefixComptime(v, "catalog:") ||
                    strings.hasPrefixComptime(v, "./") ||
                    strings.hasPrefixComptime(v, "../") ||
                    strings.hasPrefixComptime(v, "/"))
                {
                    return fail(
                        manager,
                        "packageExtensions \"{s}\" in {s}: expected a version, a tag, a git repository or a tarball URL for every dependency",
                        .{ cur_ext_key, rc_filename },
                    );
                }
            }
        }
    }
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn percentDecode(allocator: Allocator, s: string): string {
    if (std.mem.indexOfScalar(u8, s, '%') == null) return s;
    let out = std.array_list.Managed(u8).init(allocator);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '%' && i + 2 < s.len) {
            if (hi := hexVal(s[i + 1])) {
                if (lo := hexVal(s[i + 2])) {
                    out.append((hi << 4) | lo) catch return s;
                    i += 3;
                    continue;
                }
            }
        }
        out.append(s[i]) catch return s;
        i += 1;
    }
    return out.items;
}

fn isPatchPathOutside(rel: string): bool {
    if (rel.len == 0 || rel[0] == '/') return true;
    if (strings.eqlComptime(rel, "..")) return true;
    if (strings.hasPrefixComptime(rel, "../")) return true;
    if (strings.containsComptime(rel, "/../")) return true;
    if (strings.endsWithComptime(rel, "/..")) return true;
    return false;
}

fn parseBerryEntries(allocator: Allocator, data: string): !std.array_list.Managed(BerryEntry) {
    let entries = std.array_list.Managed(BerryEntry).init(allocator);
    let specs_buf = std.array_list.Managed(string).init(allocator);
    defer specs_buf.deinit();

    let in_metadata = false;
    let has_metadata_version = false;
    let in_deps = false;
    let in_peers = false;
    let current_idx: usize? = null;

    let lines = std.mem.splitScalar(u8, data, '\n');
    while (raw := lines.next()) {
        const line = std.mem.trimRight(u8, raw, "\r");
        const trimmed = std.mem.trim(u8, line, " \t");
        if (trimmed.len == 0 || trimmed[0] == '#') continue;

        let indent: usize = 0;
        while (indent < line.len && line[indent] == ' ') : (indent += 1) {}

        if (indent == 0 && strings.endsWithComptime(trimmed, ":")) {
            in_deps = false;
            in_peers = false;
            const header = unquote(trimmed[0 .. trimmed.len - 1]);
            if (strings.eqlComptime(header, "__metadata")) {
                in_metadata = true;
                current_idx = null;
                continue;
            }
            in_metadata = false;
            specs_buf.clearRetainingCapacity();
            let spec_it = std.mem.splitSequence(u8, header, ", ");
            while (sp := spec_it.next()) {
                specs_buf.append(unquote(sp))?;
            }
            const specs_copy = unsafe { allocator.dupe(string, specs_buf.items) }?;
            entries.append(BerryEntry{
                specs: specs_copy,
                version: "",
                resolution: "",
                deps: std.array_list.Managed(BerryDep).init(allocator),
                peer_deps: std.array_list.Managed(BerryDep).init(allocator),
                is_workspace: false,
                package_id: Install.invalid_package_id,
            })?;
            current_idx = entries.items.len - 1;
            continue;
        }

        if (in_metadata) {
            if (strings.hasPrefixComptime(trimmed, "version:")) {
                has_metadata_version = true;
            }
            continue;
        }
        const idx = current_idx ?? continue;
        let entry = unsafe { &entries.items[idx] };

        if (indent == 2) {
            in_deps = false;
            in_peers = false;
            if (strings.eqlComptime(trimmed, "dependencies:")) {
                in_deps = true;
            } else if (strings.eqlComptime(trimmed, "peerDependencies:")) {
                in_peers = true;
            } else if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                const key = std.mem.trim(u8, trimmed[0..colon], " \t");
                const val = unquote(trimmed[colon + 1 ..]);
                if (strings.eqlComptime(key, "version")) {
                    entry.version = val;
                } else if (strings.eqlComptime(key, "resolution")) {
                    entry.resolution = val;
                    if (strings.containsComptime(val, "@workspace:")) {
                        entry.is_workspace = true;
                    }
                }
            }
        } else if (indent == 4 && (in_deps || in_peers)) {
            if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                const dep_name = unquote(trimmed[0..colon]);
                const dep_range = normalizeRangeForKey(unquote(trimmed[colon + 1 ..]));
                if (in_deps) {
                    entry.deps.append(BerryDep{ name: dep_name, range: dep_range, kind: .prod })?;
                } else {
                    entry.peer_deps.append(BerryDep{ name: dep_name, range: dep_range, kind: .peer })?;
                }
            }
        }
    }
    if (in_metadata && !has_metadata_version) {
        * = has_metadata_version;
    }
    return entries;
}

fn upsertRootDep(list: *std.array_list.Managed(BerryDep), name: string, range: string, kind: DepKind)! {
    for (*existing of list.items) {
        if (strings.eql(existing.name, name)) {
            if (kind == .optional) {
                existing.range = range;
                existing.kind = .optional;
            }
            return;
        }
    }
    list.append(BerryDep{ name: name, range: range, kind: kind })?;
}

fn checkPackageRegistry(
    manager: *Install.PackageManager,
    scratch: Allocator,
    pkg_name: string,
    yarn_default_registry: string?,
    yarn_scope_registries: *const bun.StringHashMap(string),
)! {
    if (pkg_name.len == 0) return;
    let scope: string = "";
    if (pkg_name[0] == '@') {
        if (slash := std.mem.indexOfScalar(u8, pkg_name, '/')) {
            scope = pkg_name[1..slash];
        }
    }
    let yarn_reg_opt: string? = null;
    if (scope.len > 0) {
        if (sr := yarn_scope_registries.get(scope)) {
            yarn_reg_opt = sr;
        } else if (strings.eqlComptime(scope, "jsr")) {
            yarn_reg_opt = "https://npm.jsr.io";
        }
    }
    if (yarn_reg_opt == null) {
        yarn_reg_opt = yarn_default_registry;
    }
    const yarn_reg = yarn_reg_opt ?? return;
    if (strings.containsComptime(yarn_reg, "${")) {
        return fail(manager, "yarn's registry for \"{s}\" uses an environment variable (\"{s}\"); bun cannot tell if it is the registry bun is configured with", .{ pkg_name, yarn_reg });
    }
    const bun_reg = manager.scopeForPackageName(pkg_name).url.href;
    if (!strings.eql(strings.withoutTrailingSlash(yarn_reg), strings.withoutTrailingSlash(bun_reg))) {
        return fail(
            manager,
            "yarn fetches \"{s}\" from {s} and bun is configured to fetch it from {s}; add the registry to bunfig.toml or .npmrc",
            .{ pkg_name, redactUrlPassword(scratch, yarn_reg), redactUrlPassword(scratch, bun_reg) },
        );
    }
}

fn matchesWorkspacePatterns(patterns: []const string, ws_path: string): bool {
    let rel = strings.withoutTrailingSlash(ws_path);
    if (strings.hasPrefixComptime(rel, "./")) rel = rel[2..];
    let matched = false;
    for (pat_raw of patterns) {
        const is_neg = pat_raw.len > 0 && pat_raw[0] == '!';
        let pat = strings.withoutTrailingSlash(if (is_neg) pat_raw[1..] else pat_raw);
        if (strings.hasPrefixComptime(pat, "./")) pat = pat[2..];
        if (strings.eql(pat, rel) || bun.glob.match(pat, rel) == .match) {
            matched = !is_neg;
        }
    }
    return matched;
}

fn mergePatchedDependenciesJSON(allocator: Allocator, contents: string, seen_patches: *const bun.StringHashMap(string)): string? {
    if (seen_patches.count() == 0) return null;
    // Collect entries not already present in contents
    let to_add = std.array_list.Managed([2]string).init(allocator);
    defer to_add.deinit();
    let it = seen_patches.iterator();
    while (kv := it.next()) {
        const quoted_key = std.fmt.allocPrint(allocator, "\"{s}\"", .{kv.key_ptr.*}) catch return null;
        if (existing_idx := std.mem.indexOf(u8, contents, quoted_key)) {
            * = existing_idx;
            continue;
        }
        to_add.append([kv.key_ptr.*, kv.value_ptr.*]) catch return null;
    }
    if (to_add.items.len == 0) return null;

    let out = std.array_list.Managed(u8).init(allocator);
    if (pd_idx := std.mem.indexOf(u8, contents, "\"patchedDependencies\"")) {
        const after_key = contents[pd_idx + "\"patchedDependencies\"".len ..];
        const open_rel = std.mem.indexOfScalar(u8, after_key, '{') ?? return null;
        const open_idx = pd_idx + "\"patchedDependencies\"".len + open_rel;
        let depth: usize = 0;
        let close_idx: usize = 0;
        let ci: usize = open_idx;
        while (ci < contents.len) : (ci += 1) {
            if (contents[ci] == '{') {
                depth += 1;
            } else if (contents[ci] == '}') {
                if (depth == 1) {
                    close_idx = ci;
                    break;
                }
                depth -= 1;
            }
        }
        if (close_idx == 0) return null;
        let trim_end = close_idx;
        while (trim_end > open_idx + 1 && (contents[trim_end - 1] == ' ' || contents[trim_end - 1] == '\t' || contents[trim_end - 1] == '\r' || contents[trim_end - 1] == '\n')) : (trim_end -= 1) {}
        const needs_comma = trim_end > open_idx + 1 && contents[trim_end - 1] != ',';
        out.appendSlice(contents[0..trim_end]) catch return null;
        if (needs_comma) out.append(',') catch return null;
        for (pair of to_add.items) {
            out.appendSlice("\n    \"") catch return null;
            out.appendSlice(pair[0]) catch return null;
            out.appendSlice("\": \"") catch return null;
            out.appendSlice(pair[1]) catch return null;
            out.append('"') catch return null;
            if (!std.mem.eql(u8, pair[0], to_add.items[to_add.items.len - 1][0])) {
                out.append(',') catch return null;
            }
        }
        out.appendSlice("\n  ") catch return null;
        out.appendSlice(contents[close_idx..]) catch return null;
        return out.items;
    }

    // Find the closing '}' of the top-level JSON object
    let close_idx = contents.len;
    while (close_idx > 0) : (close_idx -= 1) {
        if (contents[close_idx - 1] == '}') {
            close_idx -= 1;
            break;
        }
    }
    if (close_idx == 0) return null;
    let trim_end = close_idx;
    while (trim_end > 0 && (contents[trim_end - 1] == ' ' || contents[trim_end - 1] == '\t' || contents[trim_end - 1] == '\r' || contents[trim_end - 1] == '\n')) : (trim_end -= 1) {}
    const needs_comma = trim_end > 0 && contents[trim_end - 1] != '{' && contents[trim_end - 1] != ',';

    out.appendSlice(contents[0..trim_end]) catch return null;
    if (needs_comma) out.append(',') catch return null;
    out.appendSlice("\n  \"patchedDependencies\": {") catch return null;
    let first = true;
    for (pair of to_add.items) {
        if (!first) out.append(',') catch return null;
        first = false;
        out.appendSlice("\n    \"") catch return null;
        out.appendSlice(pair[0]) catch return null;
        out.appendSlice("\": \"") catch return null;
        out.appendSlice(pair[1]) catch return null;
        out.append('"') catch return null;
    }
    out.appendSlice("\n  }\n") catch return null;
    out.appendSlice(contents[close_idx..]) catch return null;
    return out.items;
}

fn rewriteNonAliasNpmRanges(allocator: Allocator, contents: string): string? {
    let out = std.array_list.Managed(u8).init(allocator);
    let changed = false;
    let i: usize = 0;
    while (i < contents.len) {
        if (contents[i] == '"') {
            // Only rewrite values (preceded by ':' and optional whitespace)
            let j = i;
            while (j > 0 && (contents[j - 1] == ' ' || contents[j - 1] == '\t')) : (j -= 1) {}
            if (j > 0 && contents[j - 1] == ':') {
                const start_val = i + 1;
                if (end_rel := std.mem.indexOfScalar(u8, contents[start_val..], '"')) {
                    const val = contents[start_val .. start_val + end_rel];
                    if (strings.hasPrefixComptime(val, "npm:") && !isNpmAlias(val)) {
                        out.append('"') catch return null;
                        out.appendSlice(val[4..]) catch return null;
                        out.append('"') catch return null;
                        i = start_val + end_rel + 1;
                        changed = true;
                        continue;
                    }
                    if (strings.hasPrefixComptime(val, "portal:")) {
                        out.appendSlice("\"file:") catch return null;
                        out.appendSlice(val["portal:".len..]) catch return null;
                        out.append('"') catch return null;
                        i = start_val + end_rel + 1;
                        changed = true;
                        continue;
                    }
                    if (strings.hasPrefixComptime(val, "link:")) {
                        const rest = val["link:".len..];
                        if (rest.len > 0 && rest[0] != '.' && rest[0] != '/') {
                            out.appendSlice("\"link:./") catch return null;
                            out.appendSlice(rest) catch return null;
                            out.append('"') catch return null;
                            i = start_val + end_rel + 1;
                            changed = true;
                            continue;
                        }
                    }
                    if (strings.hasPrefixComptime(val, "patch:")) {
                        if (hash_idx := std.mem.indexOfScalar(u8, val, '#')) {
                            const src_raw = val["patch:".len..hash_idx];
                            const src_dec = percentDecode(allocator, src_raw);
                            const sp = splitDescriptor(src_dec);
                            if (sp[1].len > 0) {
                                const new_rng = normalizeRangeForKey(sp[1]);
                                out.append('"') catch return null;
                                out.appendSlice(new_rng) catch return null;
                                out.append('"') catch return null;
                                i = start_val + end_rel + 1;
                                changed = true;
                                continue;
                            }
                        }
                    }
                }
            }
        }
        out.append(contents[i]) catch return null;
        i += 1;
    }
    if (!changed) {
        out.deinit();
        return null;
    }
    return out.items;
}

fn normalizeResolutionKey(scratch: Allocator, key: string): !string {
    const start: usize = if (key.len > 0 && key[0] == '@') 1 else 0;
    if (rel := std.mem.indexOfScalar(u8, key[start..], '/')) {
        const slash = start + rel;
        const p_parts = splitDescriptor(key[0..slash]);
        const d_parts = splitDescriptor(key[slash + 1 ..]);
        const p_norm = if (p_parts[1].len > 0)
            std.fmt.allocPrint(scratch, "{s}@{s}", .{ p_parts[0], p_parts[1] })?
        else
            p_parts[0];
        const d_norm = if (d_parts[1].len > 0)
            std.fmt.allocPrint(scratch, "{s}@{s}", .{ d_parts[0], d_parts[1] })?
        else
            d_parts[0];
        return std.fmt.allocPrint(scratch, "{s}/{s}", .{ p_norm, d_norm });
    }
    const parts = splitDescriptor(key);
    if (parts[1].len > 0) {
        return std.fmt.allocPrint(scratch, "{s}@{s}", .{ parts[0], parts[1] });
    }
    return parts[0];
}

fn lookupResolution(
    scratch: Allocator,
    map: *const bun.StringHashMap(string),
    parent_name: string,
    parent_range: string,
    dep_name: string,
    dep_range: string,
): !string? {
    if (parent_name.len > 0) {
        if (parent_range.len > 0 && dep_range.len > 0) {
            const k = std.fmt.allocPrint(scratch, "{s}@{s}/{s}@{s}", .{ parent_name, parent_range, dep_name, dep_range })?;
            if (v := map.get(k)) return v;
        }
        if (parent_range.len > 0) {
            const k = std.fmt.allocPrint(scratch, "{s}@{s}/{s}", .{ parent_name, parent_range, dep_name })?;
            if (v := map.get(k)) return v;
        }
        if (dep_range.len > 0) {
            const k = std.fmt.allocPrint(scratch, "{s}/{s}@{s}", .{ parent_name, dep_name, dep_range })?;
            if (v := map.get(k)) return v;
        }
        const k = std.fmt.allocPrint(scratch, "{s}/{s}", .{ parent_name, dep_name })?;
        if (v := map.get(k)) return v;
    }
    if (dep_range.len > 0) {
        const k = std.fmt.allocPrint(scratch, "{s}@{s}", .{ dep_name, dep_range })?;
        if (v := map.get(k)) return v;
    }
    return map.get(dep_name);
}

fn isRootWorkspace(entry: BerryEntry): bool {
    return strings.endsWithComptime(entry.resolution, "@workspace:.");
}

pub fn migrateYarnBerryLockfile(
    lockfile: *Lockfile,
    manager: *Install.PackageManager,
    allocator: Allocator,
    log: *logger.Log,
    data: string,
    dir: bun.FD,
): !LoadResult {
    const meta_ver = parseMetadataVersion(data) ?? return fail(manager, "yarn.lock is missing __metadata.version", .{});
    if (meta_ver > 10) {
        return fail(manager, "yarn.lock version {d} is not supported", .{meta_ver});
    }

    // Fast YAML / duplicate-key / merge-key / non-mapping / non-scalar dep pre-checks
    {
        let in_meta = false;
        let in_entry = false;
        let in_deps = false;
        let current_header: string = "";
        let seen_res = false;
        let seen_ver = false;
        let seen_deps = false;
        let seen_peers = false;
        let alias_defs: usize = 0;
        let alias_refs: usize = 0;
        let pre_it = std.mem.splitScalar(u8, data, '\n');
        while (raw := pre_it.next()) {
            const line = std.mem.trimRight(u8, raw, "\r");
            const trimmed = std.mem.trim(u8, line, " \t");
            if (trimmed.len == 0 || trimmed[0] == '#') continue;
            if (strings.containsComptime(trimmed, "&a") && strings.containsComptime(trimmed, ":")) {
                alias_defs += 1;
            }
            if (strings.containsComptime(trimmed, "*a")) {
                alias_refs += 1;
            }
            if (strings.hasPrefixComptime(trimmed, "<<:") ||
                strings.eqlComptime(trimmed, "<<") ||
                strings.containsComptime(trimmed, "\"<<\":") ||
                strings.containsComptime(trimmed, "'<<':") ||
                strings.containsComptime(trimmed, "\\x3c\\x3c") ||
                strings.containsComptime(trimmed, "\\x3c\\x3C") ||
                strings.containsComptime(trimmed, "\\x3C\\x3c") ||
                strings.containsComptime(trimmed, "\\x3C\\x3C") ||
                strings.containsComptime(trimmed, "\\u003c\\u003c") ||
                strings.containsComptime(trimmed, "\\u003c\\u003C") ||
                strings.containsComptime(trimmed, "\\u003C\\u003c") ||
                strings.containsComptime(trimmed, "\\u003C\\u003C"))
            {
                return fail(manager, "yarn.lock has a \"{s}\" merge key", .{"<<"});
            }
            let indent: usize = 0;
            while (indent < line.len && line[indent] == ' ') : (indent += 1) {}
            if (indent == 0) {
                in_deps = false;
                seen_res = false;
                seen_ver = false;
                seen_deps = false;
                seen_peers = false;
                if (strings.endsWithComptime(trimmed, ":")) {
                    const hdr = trimmed[0 .. trimmed.len - 1];
                    in_meta = strings.eqlComptime(hdr, "__metadata");
                    in_entry = !in_meta;
                    current_header = unquote(hdr);
                } else if (colon := findKeyColon(trimmed)) {
                    const val_after = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    const key_part = unquote(trimmed[0..colon]);
                    if (val_after.len > 0 && !strings.hasPrefixComptime(val_after, "{") && !strings.hasPrefixComptime(val_after, "[")) {
                        return fail(manager, "yarn.lock entry \"{s}\" is not a mapping", .{key_part});
                    }
                    if ((strings.hasPrefixComptime(val_after, "[") && !strings.endsWithComptime(val_after, "]")) ||
                        (strings.hasPrefixComptime(val_after, "{") && !strings.endsWithComptime(val_after, "}")))
                    {
                        return fail(manager, "yarn.lock is not valid YAML", .{});
                    }
                    return fail(manager, "yarn.lock is not valid YAML", .{});
                } else {
                    return fail(manager, "yarn.lock is not valid YAML", .{});
                }
            } else if (indent == 2 && in_entry) {
                in_deps = false;
                if (strings.eqlComptime(trimmed, "dependencies:")) {
                    if (seen_deps) return fail(manager, "yarn.lock has the key \"dependencies\" more than once in one mapping", .{});
                    seen_deps = true;
                    in_deps = true;
                } else if (strings.eqlComptime(trimmed, "peerDependencies:")) {
                    if (seen_peers) return fail(manager, "yarn.lock has the key \"peerDependencies\" more than once in one mapping", .{});
                    seen_peers = true;
                    in_deps = true;
                } else if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                    const key = unquote(trimmed[0..colon]);
                    if (strings.eqlComptime(key, "resolution")) {
                        if (seen_res) return fail(manager, "yarn.lock has the key \"resolution\" more than once in one mapping", .{});
                        seen_res = true;
                    } else if (strings.eqlComptime(key, "version")) {
                        if (seen_ver) return fail(manager, "yarn.lock has the key \"version\" more than once in one mapping", .{});
                        seen_ver = true;
                    }
                }
            } else if (indent == 4 && in_entry && in_deps) {
                if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                    const val = std.mem.trim(u8, trimmed[colon + 1 ..], " \t");
                    if (val.len == 0 || val[0] == '[' || val[0] == '{') {
                        const header_name = splitDescriptor(current_header)[0];
                        return fail(manager, "yarn.lock entry \"{s}\" has a dependency that is not a string", .{header_name});
                    }
                }
            }
        }
        if (alias_defs > 10 && alias_refs > 10) {
            return fail(manager, "yarn.lock is not valid YAML", .{});
        }
    }

    let entries = parseBerryEntries(allocator, data)?;
    const _guard_entries = BerryEntriesGuard{ allocator: allocator, list: unsafe { &entries } };

    let scratch_arena = std.heap.ArenaAllocator.init(allocator);
    const _guard_arena = DeinitGuard<@TypeOf(scratch_arena)>{ target: unsafe { &scratch_arena } };
    const scratch = scratch_arena.allocator();

    lockfile.initEmpty(allocator);
    Install.initializeStore();
    bun.analytics.Features.yarn_migration += 1;

    let string_buf = lockfile.stringBuf();
    let spec_to_pkg = bun.StringHashMap(PackageID).init(scratch);
    let raw_specs_seen = bun.StringHashMap(void).init(scratch);

    let next_id: u32 = 1;
    let total_deps: u32 = 0;
    for (*entry of entries.items) {
        for (spec of entry.specs) {
            const gop = raw_specs_seen.getOrPut(spec)?;
            if (gop.found_existing) {
                return fail(manager, "yarn.lock has more than one entry for \"{s}\"", .{spec});
            }
        }
        if (entry.resolution.len == 0) {
            const first_spec = if (entry.specs.len > 0) entry.specs[0] else "";
            return fail(manager, "yarn.lock entry \"{s}\" has no resolution", .{first_spec});
        }
        if (isRootWorkspace(entry)) continue;
        entry.package_id = @as(PackageID, @truncate(next_id));
        next_id += 1;
        total_deps += @as(u32, @intCast(entry.deps.items.len + entry.peer_deps.items.len));
        for (spec of entry.specs) {
            const parts = splitDescriptor(spec);
            const norm = std.fmt.allocPrint(scratch, "{s}@{s}", .{ parts[0], parts[1] })?;
            spec_to_pkg.put(norm, entry.package_id)?;
        }
    }

    let has_root_workspace = false;
    for (entry of entries.items) {
        if (isRootWorkspace(entry)) {
            has_root_workspace = true;
        }
        if (strings.containsComptime(entry.resolution, "@exec:")) {
            return fail(manager, "yarn.lock entry \"{s}\" uses a protocol bun does not support", .{entry.resolution});
        }
        if (strings.containsComptime(entry.resolution, "@file:") && strings.containsComptime(entry.resolution, "&locator=") && !strings.containsComptime(entry.resolution, "@workspace:")) {
            return fail(manager, "yarn.lock entry \"{s}\" is a path inside a package that is not a folder of the project", .{entry.resolution});
        }
        if (strings.containsComptime(entry.resolution, "#workspace=") && strings.containsComptime(entry.resolution, "git@")) {
            return fail(manager, "yarn.lock entry \"{s}\" is a package inside a git repository, which bun does not support", .{entry.resolution});
        }
        for (spec of entry.specs) {
            if (strings.containsComptime(spec, "@exec:")) {
                return fail(manager, "yarn.lock entry \"{s}\" uses a protocol bun does not support", .{if (entry.resolution.len > 0) entry.resolution else spec});
            }
        }
    }
    if (!has_root_workspace) {
        return fail(manager, "yarn.lock has no root workspace entry (\"@workspace:.\")", .{});
    }

    let seen_patches = bun.StringHashMap(string).init(scratch);
    {
        let multi_patches = std.array_list.Managed(MultiPatch).init(scratch);

        for (entry of entries.items) {
            const res_parts = splitDescriptor(entry.resolution);
            const range = res_parts[1];
            if (!strings.hasPrefixComptime(range, "patch:")) continue;

            const after_patch = range["patch:".len..];
            const hash_idx = std.mem.indexOfScalar(u8, after_patch, '#') ?? continue;
            const source_decoded = percentDecode(scratch, after_patch[0..hash_idx]);
            const rest = after_patch[hash_idx + 1 ..];
            const meta_idx = std.mem.indexOf(u8, rest, "::") ?? rest.len;
            const files_raw = rest[0..meta_idx];
            const meta = if (meta_idx + 2 < rest.len) rest[meta_idx + 2 ..] else "";

            let patch_ver: string = entry.version;
            let locator_decoded: string = "";
            if (meta.len > 0) {
                let mit = std.mem.splitScalar(u8, meta, '&');
                while (part := mit.next()) {
                    if (strings.hasPrefixComptime(part, "version=") && patch_ver.len == 0) {
                        patch_ver = part["version=".len..];
                    } else if (strings.hasPrefixComptime(part, "locator=")) {
                        locator_decoded = percentDecode(scratch, part["locator=".len..]);
                    }
                }
            }

            const src_parts = splitDescriptor(source_decoded);
            const src_name = src_parts[0];
            if (patch_ver.len == 0) {
                patch_ver = src_parts[1];
            }
            const is_folder_dep = strings.containsComptime(source_decoded, "@portal:") ||
                strings.containsComptime(source_decoded, "@link:") ||
                strings.containsComptime(source_decoded, "@file:");
            const has_non_ws_locator = locator_decoded.len > 0 && !strings.containsComptime(locator_decoded, "@workspace:");

            let user_files = std.array_list.Managed(string).init(scratch);
            let fit = std.mem.splitScalar(u8, files_raw, '&');
            while (raw_frag := fit.next()) {
                const frag = percentDecode(scratch, raw_frag);
                if (strings.hasPrefixComptime(frag, "builtin<") || strings.hasPrefixComptime(frag, "optional!builtin<")) {
                    continue;
                }
                let display = frag;
                if (strings.hasPrefixComptime(frag, "~/")) {
                    display = frag[2..];
                    if (!is_folder_dep && isPatchPathOutside(display)) {
                        return fail(manager, "yarn.lock patch file \"{s}\" is not a file inside the project", .{display});
                    }
                } else {
                    if (!is_folder_dep && has_non_ws_locator) {
                        return fail(manager, "yarn.lock patch file \"{s}\" is not a file inside the project", .{frag});
                    }
                    if (strings.hasPrefixComptime(frag, "./")) {
                        display = frag[2..];
                    }
                    if (!is_folder_dep && isPatchPathOutside(display)) {
                        return fail(manager, "yarn.lock patch file \"{s}\" is not a file inside the project", .{display});
                    }
                }
                user_files.append(display)?;
            }

            if (user_files.items.len == 0) continue;

            if (is_folder_dep) {
                return fail(
                    manager,
                    "yarn.lock patches \"{s}\" with \"{s}\"; bun does not patch packages installed from a project folder",
                    .{ src_name, user_files.items[0] },
                );
            }

            const src_key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ src_parts[0], src_parts[1] })?;
            if (!spec_to_pkg.contains(src_key)) {
                return fail(
                    manager,
                    "yarn.lock patch \"{s}\" patches \"{s}\", which is not in the lockfile",
                    .{ range, source_decoded },
                );
            }

            const pkg_key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ src_name, patch_ver })?;
            if (user_files.items.len > 1) {
                multi_patches.append(MultiPatch{
                    pkg_key: pkg_key,
                    count: user_files.items.len,
                    first_file: user_files.items[0],
                })?;
                continue;
            }

            const single_file = user_files.items[0];
            if (prev := seen_patches.get(pkg_key)) {
                if (!strings.eql(prev, single_file)) {
                    return fail(
                        manager,
                        "yarn.lock patches \"{s}\" with both \"{s}\" and \"{s}\"",
                        .{ pkg_key, prev, single_file },
                    );
                }
            } else {
                seen_patches.put(pkg_key, single_file)?;
            }
        }

        if (multi_patches.items.len == 1) {
            const m = multi_patches.items[0];
            return fail(
                manager,
                "yarn.lock patches \"{s}\" with {d} files (\"{s}\", ...)",
                .{ m.pkg_key, m.count, m.first_file },
            );
        } else if (multi_patches.items.len > 1) {
            let list_buf = std.array_list.Managed(u8).init(scratch);
            let mi: usize = 0;
            while (mi < multi_patches.items.len) : (mi += 1) {
                if (mi > 0) list_buf.appendSlice(", ")?;
                const m = multi_patches.items[mi];
                const part = std.fmt.allocPrint(scratch, "\"{s}\" with {d}", .{ m.pkg_key, m.count })?;
                list_buf.appendSlice(part)?;
            }
            return fail(
                manager,
                "yarn.lock applies several patch files to {d} packages ({s}). bun supports one per package, merge them",
                .{ multi_patches.items.len, list_buf.items },
            );
        }
    }

    let root_deps = std.array_list.Managed(BerryDep).init(scratch);
    let root_name: string = "";
    let root_pkg_json_rewritten: string = "";
    let root_pkg_path: string = "";
    let catalog_map = bun.StringHashMap(string).init(scratch);
    let resolutions_map = bun.StringHashMap(string).init(scratch);
    let workspace_patterns = std.array_list.Managed(string).init(scratch);
    const init_env_reg = manager.env.get("YARN_NPM_REGISTRY_SERVER") ?? "";
    let reg_state = RegState{ default_reg: init_env_reg, has_default: init_env_reg.len > 0 };
    let yarn_scope_registries = bun.StringHashMap(string).init(scratch);

    {
        let pkg_fd = bun.sys.File.openat(dir, "package.json", bun.O.RDONLY, 0).unwrap() catch return error.InvalidPackageJSON;
        const _guard_fd = CloseGuard<@TypeOf(pkg_fd)>{ target: unsafe { &pkg_fd } };
        const contents = pkg_fd.readToEnd(scratch).unwrap() catch return error.InvalidPackageJSON;

        let path_buf: bun.PathBuffer = undefined;
        const pkg_path = bun.getFdPath(pkg_fd.handle, &path_buf) catch return error.InvalidPackageJSON;
        const source = logger.Source.initPathString(pkg_path, contents);
        const parsed = JSON.parsePackageJSONUTF8WithOpts(&source, log, scratch, .{
            is_json: true, allow_comments: true, allow_trailing_commas: true, guess_indentation: true,
        }) catch return error.InvalidPackageJSON;

        if (np := parsed.root.asProperty("name")) {
            if (np.expr.data == .e_string) {
                root_name = np.expr.data.e_string.string(scratch) catch "";
            }
        }
        let cur_contents: string = contents;
        let rewrote_ranges = false;
        let added_patches = false;
        if (rewritten := rewriteNonAliasNpmRanges(allocator, cur_contents)) {
            cur_contents = rewritten;
            rewrote_ranges = true;
        }
        if (patched := mergePatchedDependenciesJSON(allocator, cur_contents, &seen_patches)) {
            cur_contents = patched;
            added_patches = true;
        }
        if (rewrote_ranges || added_patches) {
            lockfile.pending_package_json_writes.append(allocator, Lockfile.PendingPackageJSONWrite{
                rel_path: "package.json",
                bytes: cur_contents,
                rewrote_ranges: rewrote_ranges,
                added_patches: added_patches,
            })?;
        }
        root_pkg_json_rewritten = cur_contents;
        root_pkg_path = pkg_path;
        const section_names: [3]string = ["dependencies", "devDependencies", "optionalDependencies"];
        const section_kinds: [3]DepKind = [.prod, .dev, .optional];
        let si: usize = 0;
        while (si < 3) : (si += 1) {
            if (sec := parsed.root.asProperty(section_names[si])) {
                if (sec.expr.data == .e_object) {
                    for (prop of sec.expr.data.e_object.properties.slice()) {
                        const k = prop.key?.asString(scratch) ?? continue;
                        const v = prop.value?.asString(scratch) ?? continue;
                        root_deps.append(BerryDep{ name: k, range: v, kind: section_kinds[si] })?;
                    }
                }
            }
        }
        if (res_sec := parsed.root.asProperty("resolutions")) {
            if (res_sec.expr.data == .e_object) {
                for (prop of res_sec.expr.data.e_object.properties.slice()) {
                    const k = prop.key?.asString(scratch) ?? continue;
                    const v = prop.value?.asString(scratch) ?? continue;
                    resolutions_map.put(normalizeResolutionKey(scratch, k)?, normalizeRangeForKey(v))?;
                }
            }
        }
        if (ws_sec := parsed.root.asProperty("workspaces")) {
            const ws_arr_opt: (*bun.ast.E.Array)? = switch (ws_sec.expr.data) {
                .e_array => |arr| arr,
                .e_object => |obj| brk_ws: {
                    if (pkgs_prop := obj.get("packages")) {
                        switch (pkgs_prop.data) {
                            .e_array => |arr| break :brk_ws arr,
                            else => break :brk_ws null,
                        }
                    } else break :brk_ws null;
                },
                else => null,
            };
            if (ws_arr := ws_arr_opt) {
                for (item of ws_arr.items.slice()) {
                    if (pat := item.asString(scratch)) {
                        workspace_patterns.append(pat)?;
                    }
                }
            }
        }
    }
    const rc_filename = manager.env.get("YARN_RC_FILENAME") ?? ".yarnrc.yml";
    const rc_filename_z = scratch.dupeZ(u8, rc_filename)?;
    const rc_open = bun.sys.File.openat(dir, rc_filename_z, bun.O.RDONLY, 0);
    if (rc_open == .result) {
        let rc_fd = rc_open.result;
        const _guard_rc = CloseGuard<@TypeOf(rc_fd)>{ target: unsafe { &rc_fd } };
        const rc_data = rc_fd.readToEnd(scratch).unwrap() catch return fail(manager, "could not read {s}", .{rc_filename});
        parseYarnRc(manager, scratch, rc_data, rc_filename, &catalog_map, &reg_state, &yarn_scope_registries, true, true)?;
    } else if (rc_open == .err) {
        const errno = rc_open.err.getErrno();
        if (errno != .NOENT && errno != .NOTDIR) {
            return fail(manager, "could not read {s}", .{rc_filename});
        }
    }
    {
        let rc_dir_buf: bun.PathBuffer = undefined;
        if (dir_path := (bun.getFdPath(dir, &rc_dir_buf) catch null)) {
            let cur_opt = std.fs.path.dirname(dir_path);
            while (cur := cur_opt) {
                const p_parts: [2]string = [cur, rc_filename];
                const rc_path = std.fs.path.joinZ(scratch, &p_parts) catch break;
                const parent_open = bun.sys.File.openat(.cwd(), rc_path, bun.O.RDONLY, 0);
                if (parent_open == .result) {
                    let p_fd = parent_open.result;
                    const _guard_p = CloseGuard<@TypeOf(p_fd)>{ target: unsafe { &p_fd } };
                    if (p_data := (p_fd.readToEnd(scratch).unwrap() catch null)) {
                        parseYarnRc(manager, scratch, p_data, rc_path, &catalog_map, &reg_state, &yarn_scope_registries, false, false)?;
                    }
                }
                const next = std.fs.path.dirname(cur);
                if (next != null && strings.eql(next.?, cur)) break;
                cur_opt = next;
            }
        }
        const home_opt = manager.env.get(if (Environment.isWindows) "USERPROFILE" else "HOME");
        if (home_dir := home_opt) {
            if (home_dir.len > 0) {
                const h_parts: [2]string = [home_dir, rc_filename];
                const home_rc = std.fs.path.joinZ(scratch, &h_parts) catch "";
                if (home_rc.len > 0) {
                    const home_open = bun.sys.File.openat(.cwd(), home_rc, bun.O.RDONLY, 0);
                    if (home_open == .result) {
                        let h_fd = home_open.result;
                        const _guard_h = CloseGuard<@TypeOf(h_fd)>{ target: unsafe { &h_fd } };
                        if (h_data := (h_fd.readToEnd(scratch).unwrap() catch null)) {
                            parseYarnRc(manager, scratch, h_data, home_rc, &catalog_map, &reg_state, &yarn_scope_registries, false, false)?;
                        }
                    }
                }
            }
        }
    }
    const opt_default_reg: string? = if (reg_state.has_default) reg_state.default_reg else null;
    for (d of root_deps.items) {
        checkPackageRegistry(manager, scratch, d.name, opt_default_reg, &yarn_scope_registries)?;
    }
    for (entry of entries.items) {
        if (isRootWorkspace(entry) || entry.is_workspace || entry.package_id == Install.invalid_package_id) continue;
        const pkg_name = if (entry.resolution.len > 0) splitDescriptor(entry.resolution)[0] else if (entry.specs.len > 0) splitDescriptor(entry.specs[0])[0] else "";
        checkPackageRegistry(manager, scratch, pkg_name, opt_default_reg, &yarn_scope_registries)?;
    }
    total_deps += @as(u32, @intCast(root_deps.items.len));

    lockfile.packages.ensureTotalCapacity(allocator, next_id)?;
    lockfile.buffers.dependencies.ensureTotalCapacity(allocator, total_deps)?;
    lockfile.buffers.resolutions.ensureTotalCapacity(allocator, total_deps)?;

    const root_hash = stringHash(root_name);
    lockfile.packages.appendAssumeCapacity(Lockfile.Package{
        name: string_buf.appendWithHash(root_name, root_hash)?,
        name_hash: root_hash,
        resolution: Resolution.init(.{ .root = undefined }),
        dependencies: .{ off: 0, len: 0 },
        resolutions: .{ off: 0, len: 0 },
        @"meta": .{ id: 0, origin: .local },
        bin: Bin.init(),
        scripts: .{},
    });

    for (entry of entries.items) {
        if (isRootWorkspace(entry) || entry.package_id == Install.invalid_package_id) continue;
        const res_parts = if (entry.resolution.len > 0) splitDescriptor(entry.resolution) else splitDescriptor(entry.specs[0]);
        const name = res_parts[0];
        const first_spec = if (entry.specs.len > 0) entry.specs[0] else name;
        if (name.len == 0 || strings.hasPrefixComptime(name, "npm:")) {
            return fail(manager, "yarn.lock entry \"{s}\" has an invalid resolution \"{s}\"", .{ first_spec, entry.resolution });
        }
        const name_hash = stringHash(name);
        if (entry.is_workspace) {
            const ws_prefix = "@workspace:";
            const ws_idx = std.mem.indexOf(u8, entry.resolution, ws_prefix) ?? return fail(manager, "yarn.lock entry \"{s}\" has an invalid resolution \"{s}\"", .{ first_spec, entry.resolution });
            const ws_path = entry.resolution[ws_idx + ws_prefix.len ..];
            if (!matchesWorkspacePatterns(workspace_patterns.items, ws_path)) {
                return fail(manager, "yarn.lock workspace \"{s}\" is not one of the package.json \"workspaces\"", .{ws_path});
            }
            lockfile.packages.appendAssumeCapacity(Lockfile.Package{
                name: string_buf.appendWithHash(name, name_hash)?,
                name_hash: name_hash,
                resolution: Resolution.init(.{ .workspace = string_buf.append(ws_path)? }),
                dependencies: .{},
                resolutions: .{},
                @"meta": .{ id: entry.package_id, origin: .local },
                bin: Bin.init(),
                scripts: .{},
            });
            continue;
        }
        const raw_version = if (entry.version.len > 0) entry.version else res_parts[1];
        const ver_str = string_buf.append(raw_version)?;
        const parsed_ver = Semver.Version.parse(ver_str.sliced(lockfile.buffers.string_bytes.items));
        if (!parsed_ver.valid) {
            const spec_range = if (entry.specs.len > 0) brk: {
                const sp = entry.specs[0];
                const start: usize = if (sp.len > 0 && sp[0] == '@') 1 else 0;
                if (rel := std.mem.indexOfScalar(u8, sp[start..], '@')) {
                    break :brk sp[start + rel + 1 ..];
                }
                break :brk sp;
            } else raw_version;
            return fail(manager, "yarn.lock entry \"{s}\" has an invalid version", .{spec_range});
        }

        lockfile.packages.appendAssumeCapacity(Lockfile.Package{
            name: string_buf.appendWithHash(name, name_hash)?,
            name_hash: name_hash,
            resolution: Resolution.init(.{ npm: .{ url: String{}, version: parsed_ver.version.min() } }),
            dependencies: .{},
            resolutions: .{},
            @"meta": .{ id: entry.package_id, origin: .npm, arch: .all, os: .all, man_dir: String{}, has_install_script: .false, integrity: Integrity{} },
            bin: Bin.init(),
            scripts: .{},
        });
    }

    let pkg_deps = lockfile.packages.items(.dependencies);
    let pkg_res = lockfile.packages.items(.resolutions);

    let workspace_name_to_pid = bun.StringHashMap(PackageID).init(scratch);
    for (entry of entries.items) {
        if (!entry.is_workspace || isRootWorkspace(entry) || entry.package_id == Install.invalid_package_id) continue;
        const ws_name = if (entry.resolution.len > 0) splitDescriptor(entry.resolution)[0] else if (entry.specs.len > 0) splitDescriptor(entry.specs[0])[0] else "";
        if (ws_name.len > 0) {
            workspace_name_to_pid.put(ws_name, entry.package_id)?;
        }
    }

    let root_name_to_pid = bun.StringHashMap(RootDepMatch).init(scratch);
    for (d of root_deps.items) {
        const lookup_range = normalizeRangeForKey(d.range);
        const key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, lookup_range })?;
        if (pid := spec_to_pkg.get(key)) {
            root_name_to_pid.put(d.name, RootDepMatch{ pid: pid, range: lookup_range })?;
        }
    }

    let root_off: u32 = 0;
    for (d of root_deps.items) {
        const lookup_range = normalizeRangeForKey(d.range);
        const key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, lookup_range })?;
        const nh = stringHash(d.name);
        const ns = string_buf.appendWithHash(d.name, nh)?;
        const vs = string_buf.append(lookup_range)?;
        const pv = Dependency.parse(allocator, ns, nh, vs.slice(lockfile.buffers.string_bytes.items), &vs.sliced(lockfile.buffers.string_bytes.items), log, manager) ?? Dependency.Version.zeroed;
        lockfile.buffers.dependencies.appendAssumeCapacity(Dependency{
            name: ns, name_hash: nh, version: pv,
            behavior: .{ prod: d.kind == .prod, dev: d.kind == .dev, optional: d.kind == .optional, peer: d.kind == .peer },
        });
        let dep_pid_opt: PackageID? = null;
        let fallback_range: string? = null;
        if (res_target := lookupResolution(scratch, &resolutions_map, root_name, "", d.name, lookup_range)?) {
            const res_key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, res_target })?;
            dep_pid_opt = spec_to_pkg.get(res_key);
        } else {
            dep_pid_opt = spec_to_pkg.get(key);
            if (dep_pid_opt == null && strings.hasPrefixComptime(d.range, "catalog:")) {
                const cat_name = d.range["catalog:".len..];
                const ck = std.fmt.allocPrint(scratch, "{s}\x00{s}", .{ cat_name, d.name })?;
                if (cat_range := catalog_map.get(ck)) {
                    const cat_key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, normalizeRangeForKey(cat_range) })?;
                    dep_pid_opt = spec_to_pkg.get(cat_key);
                }
            }
            if (dep_pid_opt == null && d.kind != .peer) {
                if (m := root_name_to_pid.get(d.name)) {
                    dep_pid_opt = m.pid;
                    fallback_range = m.range;
                }
            }
        }
        const dep_pid = dep_pid_opt ?? return fail(manager, "yarn.lock missing \"{s}@{s}\", a dependency of \"{s}\"", .{ d.name, redactUrlPassword(scratch, lookup_range), root_name });
        if (ws_pid := workspace_name_to_pid.get(d.name)) {
            if (dep_pid != ws_pid) {
                return fail(
                    manager,
                    "\"{s}\" is a workspace, and yarn.lock pins the root package's \"{s}@{s}\" to a package that is not that workspace; bun installs the workspace in its place",
                    .{ d.name, d.name, redactUrlPassword(scratch, lookup_range) },
                );
            }
        }
        if (yarn_range := fallback_range) {
            const res = lockfile.packages.items(.resolution)[dep_pid];
            if (res.tag == .npm) {
                const q = Semver.Query.parse(scratch, lookup_range, Semver.SlicedString.init(lookup_range, lookup_range)) catch null;
                if (group := q) {
                    if (!group.@"is *"() && !group.satisfies(res.value.npm.version, lookup_range, lockfile.buffers.string_bytes.items)) {
                        return fail(
                            manager,
                            "\"{s}\" is in several dependency groups of \"{s}\": yarn uses \"{s}\" for all, but yarn.lock version does not satisfy \"{s}\"",
                            .{ d.name, root_name, redactUrlPassword(scratch, yarn_range), redactUrlPassword(scratch, lookup_range) },
                        );
                    }
                }
            }
        }
        lockfile.buffers.resolutions.appendAssumeCapacity(dep_pid);
        root_off += 1;
    }
    pkg_deps[0] = .{ off: 0, len: root_off };
    pkg_res[0] = .{ off: 0, len: root_off };

    for (entry of entries.items) {
        if (isRootWorkspace(entry) || entry.package_id == Install.invalid_package_id) continue;
        const off: u32 = @as(u32, @intCast(lockfile.buffers.dependencies.items.len));
        let count: u32 = 0;
        let lists: [2][]const BerryDep = [entry.deps.items, entry.peer_deps.items];
        for (list of lists) {
            for (d of list) {
                const lookup_range = normalizeRangeForKey(d.range);
                const key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, lookup_range })?;
                const nh = stringHash(d.name);
                const ns = string_buf.appendWithHash(d.name, nh)?;
                const vs = string_buf.append(lookup_range)?;
                const pv = Dependency.parse(allocator, ns, nh, vs.slice(lockfile.buffers.string_bytes.items), &vs.sliced(lockfile.buffers.string_bytes.items), log, manager) ?? Dependency.Version.zeroed;
                lockfile.buffers.dependencies.appendAssumeCapacity(Dependency{
                    name: ns, name_hash: nh, version: pv,
                    behavior: .{ prod: d.kind == .prod, peer: d.kind == .peer },
                });
                const entry_parts = if (entry.resolution.len > 0) splitDescriptor(entry.resolution) else if (entry.specs.len > 0) splitDescriptor(entry.specs[0]) else ["", ""];
                const entry_name = entry_parts[0];
                const entry_range = if (entry.specs.len > 0) splitDescriptor(entry.specs[0])[1] else entry_parts[1];
                let entry_pid_opt: PackageID? = null;
                if (res_target := lookupResolution(scratch, &resolutions_map, entry_name, entry_range, d.name, lookup_range)?) {
                    const res_key = std.fmt.allocPrint(scratch, "{s}@{s}", .{ d.name, res_target })?;
                    entry_pid_opt = spec_to_pkg.get(res_key);
                } else {
                    entry_pid_opt = spec_to_pkg.get(key);
                }
                const dep_pid = if (d.kind == .peer)
                    entry_pid_opt ?? Install.invalid_package_id
                else
                    entry_pid_opt ?? return fail(manager, "yarn.lock missing \"{s}@{s}\", a dependency of \"{s}\"", .{ d.name, redactUrlPassword(scratch, lookup_range), entry_name });
                lockfile.buffers.resolutions.appendAssumeCapacity(dep_pid);
                count += 1;
            }
        }
        pkg_deps[entry.package_id] = .{ off: off, len: count };
        pkg_res[entry.package_id] = .{ off: off, len: count };
    }

    lockfile.buffers.trees.append(allocator, Lockfile.Tree{
        id: 0,
        parent: Lockfile.Tree.invalid_id,
        dependency_id: Lockfile.Tree.root_dep_id,
        dependencies: .{ off: 0, len: 0 },
    })?;
    {
        let pit = seen_patches.iterator();
        while (kv := pit.next()) {
            const pk = kv.key_ptr.*;
            const pv = kv.value_ptr.*;
            const ph = stringHash(pk);
            const path_s = string_buf.append(pv)?;
            lockfile.patched_dependencies.put(allocator, ph, Lockfile.PatchedDep{
                path: path_s,
            })?;
        }
    }
    if (resolutions_map.count() > 0 && root_pkg_json_rewritten.len > 0) {
        const src_rw = logger.Source.initPathString(root_pkg_path, root_pkg_json_rewritten);
        const parsed_rw = JSON.parsePackageJSONUTF8WithOpts(&src_rw, log, scratch, .{
            is_json: true, allow_comments: true, allow_trailing_commas: true, guess_indentation: true,
        }) catch return error.InvalidPackageJSON;
        if (parsed_rw.root.asProperty("resolutions") != null) {
            let root_package = lockfile.packages.get(0);
            let sb = lockfile.stringBuilder();
            sb.cap += resolutions_map.count() * 128;
            if (sb.cap > 0) {
                sb.allocate()?;
            }
            lockfile.overrides.parseAppend(manager, lockfile, &root_package, log, &src_rw, parsed_rw.root, &sb)?;
            lockfile.packages.set(0, root_package);
        }
    }
    lockfile.resolve(log)?;
    lockfile.fetchNecessaryPackageMetadataAfterYarnOrPnpmMigration(manager, true)?;
    {
        const pkgs = lockfile.packages.slice();
        const pkg_names = pkgs.items(.name);
        const pkg_name_hashes = pkgs.items(.name_hash);
        let pkg_resolutions = pkgs.items(.resolution);
        let pkg_i: usize = 0;
        while (pkg_i < pkg_names.len) : (pkg_i += 1) {
            if (pkg_resolutions[pkg_i].tag != .npm) continue;
            if (!pkg_resolutions[pkg_i].value.npm.url.isEmpty()) continue;
            const manifest_opt = manager.manifests.byNameHash(
                manager,
                manager.scopeForPackageName(pkg_names[pkg_i].slice(lockfile.buffers.string_bytes.items)),
                pkg_name_hashes[pkg_i],
                .load_from_memory_fallback_to_disk,
                false,
            );
            const manifest = manifest_opt ?? continue;
            const pkg_opt = manifest.findByVersion(pkg_resolutions[pkg_i].value.npm.version);
            const pkg = pkg_opt ?? continue;
            const tarball_url_raw = pkg.package.tarball_url.slice(manifest.string_buf);
            if (tarball_url_raw.len > 0) {
                pkg_resolutions[pkg_i].value.npm.url = string_buf.append(tarball_url_raw)?;
            }
        }
    }
    if (Environment.allow_assert) { lockfile.verifyData()?; }
    lockfile.meta_hash = lockfile.generateMetaHash(false, lockfile.packages.len)?;

    return LoadResult{ ok: .{
        lockfile: lockfile,
        migrated: .yarn,
        loaded_from_binary_lockfile: false,
        serializer_result: .{},
        format: .binary,
    } };
}
