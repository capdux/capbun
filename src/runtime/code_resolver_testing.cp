// Source: bun-v1.5.0 src/runtime/code_resolver_testing.rs | Eco: bun-only

//! Code resolver test harness for `describeCodeGraph` and `resolveComputedSpecifier`.

import std from "std";
import bun from "bun";
import defines from "../bundler/defines.cp";
import js_runtime from "../js_parser/runtime.cp";

const jsc = bun.jsc;
const logger = bun.logger;
const js_parser = bun.js_parser;
const ast = bun.ast;

const Allocator = std.mem.Allocator;

struct PathAlias {
    key: []const u8,
    targets: []const []const u8,
}

struct TsConfigInfo {
    dir: []const u8,
    valid: bool = true,
    has_files: bool = false,
    files: []const []const u8 = [],
    has_include: bool = false,
    include: []const []const u8 = [],
    allow_js: bool = false,
    jsx: []const u8 = "",
    jsx_import_source: []const u8 = "",
    base_url: []const u8 = "",
    paths: []const PathAlias = [],
}

struct SiteEntry {
    specifier: ([]const u8)?,
    kind: []const u8,
    answer: []const u8,
    external_kind: ([]const u8)? = null,
}

struct FileNode {
    path: []const u8,
    role: []const u8,
    is_library: bool = false,
    is_compiled: bool = false,
    is_in_types_program: bool = true,
    is_aot_source: bool = false,
    code_parsed: bool = false,
    type_parsed: bool = false,
    type_edges: std.array_list.Managed([]const u8),
    code_edges: std.array_list.Managed([]const u8),
    sites: std.array_list.Managed(SiteEntry),
    module_format: ([]const u8)? = null,
}

struct UnresolvedEntry {
    index: usize,
    failure: []const u8,
}

struct ExportsMatch {
    target: []const u8,
    used_aot: bool,
}

struct ResolvedTarget {
    path: []const u8,
    is_aot_source: bool = false,
}

struct PkgCopyEntry {
    key: []const u8,
    path: []const u8,
}

struct DirTsConfigEntry {
    dir: []const u8,
    info: (*TsConfigInfo)?,
}

struct TypeImportSpec {
    specifier: []const u8,
    is_require: bool = false,
}

struct CodeGraphCtx {
    vm: *jsc.VirtualMachine,
    arena: Allocator,
    working_dir: []const u8,
    conditions: []const []const u8,
    root_tsconfig: (*TsConfigInfo)? = null,
    default_allow_js: bool = true,
    build_jsx_development: bool = true,
    nodes: std.array_list.Managed(*FileNode),
    node_map: std.StringHashMap(usize),
    host_modules: std.array_list.Managed([]const u8),
    pkg_copies: std.array_list.Managed(PkgCopyEntry),
    tsconfig_cache: std.array_list.Managed(DirTsConfigEntry),
    code_queue: std.array_list.Managed(usize),
    type_queue: std.array_list.Managed(usize),

    fn findNodeIndex(path: []const u8): usize? {
        return _.node_map.get(path);
    }

    fn getOrCreateNode(*_, path: []const u8, is_aot_source: bool): !usize {
        if (idx := _.node_map.get(path)) {
            if (is_aot_source) {
                _.nodes.items[idx].is_aot_source = true;
            }
            return idx;
        }
        const duped = _.arena.dupe(u8, path)?;
        const node = unsafe { _.arena.create(FileNode)? };
        node.* = FileNode{
            path: duped,
            role: roleForPath(duped),
            is_library: false,
            is_compiled: false,
            is_in_types_program: true,
            is_aot_source: is_aot_source,
            code_parsed: false,
            type_parsed: false,
            type_edges: std.array_list.Managed([]const u8).init(_.arena),
            code_edges: std.array_list.Managed([]const u8).init(_.arena),
            sites: std.array_list.Managed(SiteEntry).init(_.arena),
            module_format: null,
        };
        const idx = _.nodes.items.len;
        _.nodes.append(node)?;
        _.node_map.put(duped, idx)?;
        return idx;
    }

    fn enqueueCode(*_, path: []const u8, is_aot_source: bool): !usize {
        const idx = _.getOrCreateNode(path, is_aot_source)?;
        const node = _.nodes.items[idx];
        if (!isTypesOnlyPath(node.path) && !node.is_library) {
            if (!node.is_compiled) {
                node.is_compiled = true;
                node.module_format = moduleFormatForPath(node.path);
                _.code_queue.append(idx)?;
            }
        }
        if (!node.type_parsed) {
            _.type_queue.append(idx)?;
        }
        return idx;
    }

    fn enqueueType(*_, path: []const u8, is_aot_source: bool): !usize {
        const idx = _.getOrCreateNode(path, is_aot_source)?;
        const node = _.nodes.items[idx];
        if (!node.type_parsed) {
            _.type_queue.append(idx)?;
        }
        return idx;
    }

    fn addHostModule(*_, name: []const u8)! {
        if (!containsSlice(_.host_modules.items, name)) {
            const duped = _.arena.dupe(u8, name)?;
            _.host_modules.append(duped)?;
        }
    }

    fn dedupePkgCopy(*_, pkg_name: []const u8, pkg_version: []const u8, rel_subpath: []const u8, target_path: []const u8): ![]const u8 {
        if (!isTypesOnlyPath(target_path) || pkg_name.len == 0 || pkg_version.len == 0) {
            return target_path;
        }
        const key = std.fmt.allocPrint(_.arena, "{s}\x00{s}\x00{s}", .{ pkg_name, pkg_version, rel_subpath })?;
        for (entry of _.pkg_copies.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                return entry.path;
            }
        }
        const duped_target = _.arena.dupe(u8, target_path)?;
        _.pkg_copies.append(PkgCopyEntry{ key: key, path: duped_target })?;
        return duped_target;
    }

    fn governingTsConfig(*_, file_dir: []const u8): (*TsConfigInfo)? {
        for (entry of _.tsconfig_cache.items) {
            if (std.mem.eql(u8, entry.dir, file_dir)) {
                return entry.info;
            }
        }
        let cur: []const u8 = file_dir;
        let found: (*TsConfigInfo)? = null;
        while (true) {
            const join_parts: [2][]const u8 = [ cur, "tsconfig.json" ];
            const candidate = std.fs.path.join(_.arena, join_parts[0..2]) catch break;
            if (isExistingFile(candidate)) {
                const parsed = parseTsConfigFile(_.arena, candidate);
                if (info := parsed) {
                    if (info.valid) {
                        found = info;
                        break;
                    }
                }
                // Broken tsconfig in dependency falls back to root_tsconfig.
                found = _.root_tsconfig;
                break;
            }
            if (std.mem.eql(u8, cur, _.working_dir)) break;
            const parent = std.fs.path.dirname(cur) ?? break;
            if (std.mem.eql(u8, parent, cur)) break;
            if (_.working_dir.len > 0 && !std.mem.startsWith(u8, parent, _.working_dir)) break;
            cur = parent;
        }
        if (found == null) {
            found = _.root_tsconfig;
        }
        const dir_duped = _.arena.dupe(u8, file_dir) catch file_dir;
        _.tsconfig_cache.append(DirTsConfigEntry{ dir: dir_duped, info: found }) catch {};
        return found;
    }
}

fn hasSuffix(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

fn loaderForPath(path: []const u8): bun.options.Loader {
    if (hasSuffix(path, ".tsx")) return .tsx;
    if (hasSuffix(path, ".ts") || hasSuffix(path, ".mts") || hasSuffix(path, ".cts")) return .ts;
    if (hasSuffix(path, ".jsx")) return .jsx;
    if (hasSuffix(path, ".json")) return .json;
    if (hasSuffix(path, ".js") || hasSuffix(path, ".mjs") || hasSuffix(path, ".cjs")) return .js;
    return .jsx;
}

fn isTypesOnlyPath(path: []const u8): bool {
    return hasSuffix(path, ".d.ts") || hasSuffix(path, ".d.mts") || hasSuffix(path, ".d.cts");
}

fn isTypeScriptSourcePath(path: []const u8): bool {
    if (isTypesOnlyPath(path)) return false;
    return hasSuffix(path, ".ts") || hasSuffix(path, ".tsx") || hasSuffix(path, ".mts") || hasSuffix(path, ".cts");
}

fn isJsSourcePath(path: []const u8): bool {
    return hasSuffix(path, ".js") || hasSuffix(path, ".jsx") || hasSuffix(path, ".mjs") || hasSuffix(path, ".cjs");
}

fn roleForPath(path: []const u8): []const u8 {
    if (isTypesOnlyPath(path)) return "TypesOnly";
    if (isTypeScriptSourcePath(path)) return "Checked";
    return "Inferred";
}

fn moduleFormatForPath(path: []const u8): []const u8 {
    if (hasSuffix(path, ".cjs") || hasSuffix(path, ".cts")) return "CommonJs";
    return "Esm";
}

fn isExistingFile(path: []const u8): bool {
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .file;
}

fn isExistingDir(path: []const u8): bool {
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .directory;
}

fn canonicalPath(arena: Allocator, path: []const u8): ![]const u8 {
    const resolved = std.fs.cwd().realpathAlloc(arena, path) catch {
        return arena.dupe(u8, path);
    };
    return resolved;
}

fn appendJsonString(out: *std.array_list.Managed(u8), text: []const u8)! {
    out.append('"')?;
    for (ch of text) {
        switch (ch) {
            '"' => out.appendSlice("\\\"")?,
            '\\' => out.appendSlice("\\\\")?,
            '\n' => out.appendSlice("\\n")?,
            '\r' => out.appendSlice("\\r")?,
            '\t' => out.appendSlice("\\t")?,
            else => {
                if (ch < 0x20) {
                    const hex = "0123456789abcdef";
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(ch >> 4) & 0xF], hex[ch & 0xF] ];
                    out.appendSlice(esc[0..6])?;
                } else {
                    out.append(ch)?;
                }
            },
        }
    }
    out.append('"')?;
}

fn containsSlice(list: []const []const u8, needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

fn stringLessThan(_: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn argToUtf8(global: *jsc.JSGlobalObject, args: []const jsc.JSValue, idx: usize, allocator: Allocator): bun.JSError![]const u8 {
    if (idx >= args.len) return "";
    const val = args[idx];
    if (val.isUndefinedOrNull()) return "";
    const bstr = val.toBunString(global)?;
    defer bstr.deref();
    const slice = bstr.toUTF8(bun.default_allocator);
    defer slice.deinit();
    return allocator.dupe(u8, slice.slice()) catch return global.throwOutOfMemory();
}

fn parseTsConfigFile(arena: Allocator, path: []const u8): (*TsConfigInfo)? {
    const contents = std.fs.cwd().readFileAlloc(arena, path, 4 * 1024 * 1024) catch return null;
    const dir = std.fs.path.dirname(path) ?? ".";
    const info = unsafe { arena.create(TsConfigInfo) catch return null };
    info.* = TsConfigInfo{
        dir: arena.dupe(u8, dir) catch return null,
        valid: true,
    };

    const parsed = std.json.parseFromSlice(std.json.Value, arena, contents, .{ .ignore_unknown_fields = true }) catch {
        info.valid = false;
        return info;
    };
    if (parsed.value != .object) {
        info.valid = false;
        return info;
    }
    const root_obj = parsed.value.object;

    if (ext_val := root_obj.get("extends")) {
        if (ext_val == .string) {
            const ext_str = ext_val.string;
            const join_parts: [2][]const u8 = [ info.dir, ext_str ];
            const ext_path = std.fs.path.resolve(arena, join_parts[0..2]) catch {
                info.valid = false;
                return info;
            };
            if (!isExistingFile(ext_path)) {
                info.valid = false;
                return info;
            }
        }
    }

    if (files_val := root_obj.get("files")) {
        if (files_val == .array) {
            info.has_files = true;
            let list = std.array_list.Managed([]const u8).init(arena);
            for (item of files_val.array.items) {
                if (item == .string) {
                    const parts: [2][]const u8 = [ info.dir, item.string ];
                    const resolved = std.fs.path.resolve(arena, parts[0..2]) catch continue;
                    list.append(resolved) catch {};
                }
            }
            info.files = list.items;
        }
    }

    if (inc_val := root_obj.get("include")) {
        if (inc_val == .array) {
            info.has_include = true;
            let list = std.array_list.Managed([]const u8).init(arena);
            for (item of inc_val.array.items) {
                if (item == .string) {
                    const duped = arena.dupe(u8, item.string) catch continue;
                    list.append(duped) catch {};
                }
            }
            info.include = list.items;
        }
    }

    if (co_val := root_obj.get("compilerOptions")) {
        if (co_val == .object) {
            const co = co_val.object;
            if (aj := co.get("allowJs")) {
                if (aj == .bool) info.allow_js = aj.bool;
            }
            if (jx := co.get("jsx")) {
                if (jx == .string) info.jsx = arena.dupe(u8, jx.string) catch "";
            }
            if (jis := co.get("jsxImportSource")) {
                if (jis == .string) info.jsx_import_source = arena.dupe(u8, jis.string) catch "";
            }
            if (bu := co.get("baseUrl")) {
                if (bu == .string) info.base_url = arena.dupe(u8, bu.string) catch "";
            }
            if (pv := co.get("paths")) {
                if (pv == .object) {
                    let aliases = std.array_list.Managed(PathAlias).init(arena);
                    let it = pv.object.iterator();
                    while (kv := it.next()) {
                        if (kv.value_ptr.* == .array) {
                            let targets = std.array_list.Managed([]const u8).init(arena);
                            for (t of kv.value_ptr.*.array.items) {
                                if (t == .string) {
                                    const td = arena.dupe(u8, t.string) catch continue;
                                    targets.append(td) catch {};
                                }
                            }
                            const kd = arena.dupe(u8, kv.key_ptr.*) catch continue;
                            aliases.append(PathAlias{ key: kd, targets: targets.items }) catch {};
                        }
                    }
                    info.paths = aliases.items;
                }
            }
        }
    }

    return info;
}

fn collectDirSourceFiles(arena: Allocator, dir_path: []const u8, include_js: bool, out: *std.array_list.Managed([]const u8))! {
    const dir_opt = std.fs.openDirAbsolute(dir_path, .{ .iterate = true }) catch return;
    let dir_handle = dir_opt;
    defer dir_handle.close();

    let subdirs = std.array_list.Managed([]const u8).init(arena);
    let files = std.array_list.Managed([]const u8).init(arena);

    let it = dir_handle.iterate();
    while (entry := (it.next() catch null)) {
        if (std.mem.eql(u8, entry.name, "node_modules") || std.mem.startsWith(u8, entry.name, ".")) {
            continue;
        }
        const parts: [2][]const u8 = [ dir_path, entry.name ];
        const full = std.fs.path.join(arena, parts[0..2])?;
        if (entry.kind == .directory) {
            subdirs.append(full)?;
        } else if (entry.kind == .file) {
            if (isTypesOnlyPath(full) || isTypeScriptSourcePath(full) || (include_js && isJsSourcePath(full))) {
                files.append(full)?;
            }
        }
    }

    const empty_sort_ctx: void = undefined;
    std.sort.pdq([]const u8, files.items, empty_sort_ctx, stringLessThan);
    std.sort.pdq([]const u8, subdirs.items, empty_sort_ctx, stringLessThan);

    for (f of files.items) {
        const canon = canonicalPath(arena, f)?;
        if (!containsSlice(out.items, canon)) {
            out.append(canon)?;
        }
    }
    for (sd of subdirs.items) {
        collectDirSourceFiles(arena, sd, include_js, out)?;
    }
}

fn collectTsConfigRootFiles(arena: Allocator, tc: *const TsConfigInfo, out: *std.array_list.Managed([]const u8))! {
    if (tc.has_files) {
        for (f of tc.files) {
            if (isExistingFile(f)) {
                const canon = canonicalPath(arena, f)?;
                if (!containsSlice(out.items, canon)) {
                    out.append(canon)?;
                }
            }
        }
    }
    if (tc.has_include) {
        for (inc of tc.include) {
            let clean = inc;
            if (std.mem.endsWith(u8, clean, "/**/*")) {
                clean = clean[0 .. clean.len - 5];
            } else if (std.mem.endsWith(u8, clean, "/*")) {
                clean = clean[0 .. clean.len - 2];
            }
            const parts: [2][]const u8 = [ tc.dir, clean ];
            const target = std.fs.path.resolve(arena, parts[0..2])?;
            if (isExistingDir(target)) {
                collectDirSourceFiles(arena, target, tc.allow_js, out)?;
            } else if (isExistingFile(target)) {
                const canon = canonicalPath(arena, target)?;
                if (!containsSlice(out.items, canon)) {
                    out.append(canon)?;
                }
            }
        }
    }
    if (!tc.has_files && !tc.has_include) {
        collectDirSourceFiles(arena, tc.dir, tc.allow_js, out)?;
    }
}

fn tryResolveFileWithExts(arena: Allocator, base_path: []const u8, for_types: bool, allow_js: bool): ([]const u8)? {
    if (isExistingFile(base_path)) {
        if (!for_types || isTypesOnlyPath(base_path) || isTypeScriptSourcePath(base_path) || allow_js) {
            return canonicalPath(arena, base_path) catch null;
        }
    }

    if (for_types) {
        // Map .js -> .ts/.tsx/.d.ts, .mjs -> .mts/.d.mts, .cjs -> .cts/.d.cts
        if (hasSuffix(base_path, ".js")) {
            const stem = base_path[0 .. base_path.len - 3];
            const ts_exts: [3][]const u8 = [ ".ts", ".tsx", ".d.ts" ];
            for (ext of ts_exts) {
                const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ stem, ext }) catch continue;
                if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
            }
            if (allow_js && isExistingFile(base_path)) return canonicalPath(arena, base_path) catch null;
            return null;
        }
        if (hasSuffix(base_path, ".mjs")) {
            const stem = base_path[0 .. base_path.len - 4];
            const mts_exts: [2][]const u8 = [ ".mts", ".d.mts" ];
            for (ext of mts_exts) {
                const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ stem, ext }) catch continue;
                if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
            }
            if (allow_js && isExistingFile(base_path)) return canonicalPath(arena, base_path) catch null;
            return null;
        }
        if (hasSuffix(base_path, ".cjs")) {
            const stem = base_path[0 .. base_path.len - 4];
            const cts_exts: [2][]const u8 = [ ".cts", ".d.cts" ];
            for (ext of cts_exts) {
                const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ stem, ext }) catch continue;
                if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
            }
            if (allow_js && isExistingFile(base_path)) return canonicalPath(arena, base_path) catch null;
            return null;
        }
        const type_exts: [8][]const u8 = [ ".ts", ".tsx", ".d.ts", ".mts", ".cts", "/index.ts", "/index.tsx", "/index.d.ts" ];
        for (ext of type_exts) {
            const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ base_path, ext }) catch continue;
            if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
        }
        if (allow_js) {
            const js_exts: [6][]const u8 = [ ".js", ".jsx", ".mjs", ".cjs", "/index.js", "/index.jsx" ];
            for (ext of js_exts) {
                const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ base_path, ext }) catch continue;
                if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
            }
        }
        return null;
    }

    const code_exts: [12][]const u8 = [
        ".tsx", ".ts", ".jsx", ".js", ".mjs", ".cjs", ".json",
        "/index.tsx", "/index.ts", "/index.jsx", "/index.js", "/index.json",
    ];
    for (ext of code_exts) {
        const cand = std.fmt.allocPrint(arena, "{s}{s}", .{ base_path, ext }) catch continue;
        if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
    }
    return null;
}

fn matchTsConfigPaths(arena: Allocator, tc: *const TsConfigInfo, spec: []const u8, for_types: bool, allow_js: bool): ([]const u8)? {
    if (tc.paths.len == 0) return null;
    const base_dir = if (tc.base_url.len > 0) brk: {
        const bp: [2][]const u8 = [ tc.dir, tc.base_url ];
        break :brk std.fs.path.resolve(arena, bp[0..2]) catch tc.dir;
    } else tc.dir;

    for (alias of tc.paths) {
        if (star_idx := std.mem.indexOfScalar(u8, alias.key, '*')) {
            const prefix = alias.key[0..star_idx];
            const suffix = alias.key[star_idx + 1 ..];
            if (spec.len >= prefix.len + suffix.len && std.mem.startsWith(u8, spec, prefix) && std.mem.endsWith(u8, spec, suffix)) {
                const matched = spec[prefix.len .. spec.len - suffix.len];
                for (target of alias.targets) {
                    const expanded = if (t_star := std.mem.indexOfScalar(u8, target, '*'))
                        std.fmt.allocPrint(arena, "{s}{s}{s}", .{ target[0..t_star], matched, target[t_star + 1 ..] }) catch continue
                    else
                        target;
                    const parts: [2][]const u8 = [ base_dir, expanded ];
                    const abs = std.fs.path.resolve(arena, parts[0..2]) catch continue;
                    if (res := tryResolveFileWithExts(arena, abs, for_types, allow_js)) {
                        return res;
                    }
                }
            }
        } else if (std.mem.eql(u8, alias.key, spec)) {
            for (target of alias.targets) {
                const parts: [2][]const u8 = [ base_dir, target ];
                const abs = std.fs.path.resolve(arena, parts[0..2]) catch continue;
                if (res := tryResolveFileWithExts(arena, abs, for_types, allow_js)) {
                    return res;
                }
            }
        }
    }
    return null;
}

fn siblingDeclarationForJs(arena: Allocator, js_path: []const u8): ([]const u8)? {
    if (hasSuffix(js_path, ".mjs")) {
        const cand = std.fmt.allocPrint(arena, "{s}.d.mts", .{ js_path[0 .. js_path.len - 4] }) catch return null;
        if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
    } else if (hasSuffix(js_path, ".cjs")) {
        const cand = std.fmt.allocPrint(arena, "{s}.d.cts", .{ js_path[0 .. js_path.len - 4] }) catch return null;
        if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
    } else if (hasSuffix(js_path, ".js")) {
        const cand = std.fmt.allocPrint(arena, "{s}.d.ts", .{ js_path[0 .. js_path.len - 3] }) catch return null;
        if (isExistingFile(cand)) return canonicalPath(arena, cand) catch null;
    }
    return null;
}

fn substituteStar(arena: Allocator, template: []const u8, matched: []const u8): []const u8 {
    if (star_idx := std.mem.indexOfScalar(u8, template, '*')) {
        return std.fmt.allocPrint(arena, "{s}{s}{s}", .{ template[0..star_idx], matched, template[star_idx + 1 ..] }) catch template;
    }
    return template;
}

fn resolveExportsValueForAot(
    arena: Allocator,
    val: std.json.Value,
    kind_cond: []const u8,
    custom_conds: []const []const u8,
    matched_star: []const u8,
): ExportsMatch? {
    if (val == .string) {
        return ExportsMatch{
            target: substituteStar(arena, val.string, matched_star),
            used_aot: false,
        };
    }
    if (val != .object) return null;
    const obj = val.object;

    if (aot_val := obj.get("aot")) {
        if (aot_val == .string) {
            return ExportsMatch{
                target: substituteStar(arena, aot_val.string, matched_star),
                used_aot: true,
            };
        }
        if (sub := resolveExportsValueForAot(arena, aot_val, kind_cond, custom_conds, matched_star)) {
            return ExportsMatch{ target: sub.target, used_aot: true };
        }
    }

    let it = obj.iterator();
    while (kv := it.next()) {
        const k = kv.key_ptr.*;
        if (std.mem.eql(u8, k, "types") || std.mem.eql(u8, k, "aot")) continue;
        const allowed = std.mem.eql(u8, k, kind_cond) ||
            std.mem.eql(u8, k, "bun") ||
            std.mem.eql(u8, k, "node") ||
            std.mem.eql(u8, k, "default") ||
            containsSlice(custom_conds, k);
        if (!allowed) continue;
        if (sub := resolveExportsValueForAot(arena, kv.value_ptr.*, kind_cond, custom_conds, matched_star)) {
            if (sub.used_aot) return sub;
        }
    }
    return null;
}

fn resolveExportsValueWithConds(
    arena: Allocator,
    val: std.json.Value,
    active_conds: []const []const u8,
    matched_star: []const u8,
): ([]const u8)? {
    if (val == .string) {
        return substituteStar(arena, val.string, matched_star);
    }
    if (val != .object) return null;
    let it = val.object.iterator();
    while (kv := it.next()) {
        if (containsSlice(active_conds, kv.key_ptr.*)) {
            if (res := resolveExportsValueWithConds(arena, kv.value_ptr.*, active_conds, matched_star)) {
                return res;
            }
        }
    }
    return null;
}

fn lookupExportsSubpath(
    exports_val: std.json.Value,
    subpath: []const u8,
    matched_star_out: *[]const u8,
): std.json.Value? {
    matched_star_out.* = "";
    if (exports_val == .string) {
        if (std.mem.eql(u8, subpath, ".")) return exports_val;
        return null;
    }
    if (exports_val != .object) return null;
    const obj = exports_val.object;

    // Check if object is a condition map (keys don't start with ".")
    let has_dot_keys = false;
    let check_it = obj.iterator();
    while (kv := check_it.next()) {
        if (std.mem.startsWith(u8, kv.key_ptr.*, ".")) {
            has_dot_keys = true;
            break;
        }
    }
    if (!has_dot_keys) {
        if (std.mem.eql(u8, subpath, ".")) return exports_val;
        return null;
    }

    if (exact := obj.get(subpath)) {
        return exact;
    }

    let it = obj.iterator();
    while (kv := it.next()) {
        const k = kv.key_ptr.*;
        if (star_idx := std.mem.indexOfScalar(u8, k, '*')) {
            const prefix = k[0..star_idx];
            const suffix = k[star_idx + 1 ..];
            if (subpath.len >= prefix.len + suffix.len &&
                std.mem.startsWith(u8, subpath, prefix) &&
                std.mem.endsWith(u8, subpath, suffix))
            {
                matched_star_out.* = subpath[prefix.len .. subpath.len - suffix.len];
                return kv.value_ptr.*;
            }
        }
    }
    return null;
}

fn splitPackageSpecifier(spec: []const u8, pkg_name_out: *[]const u8, subpath_out: *[]const u8): bool {
    if (spec.len == 0 || spec[0] == '.' || spec[0] == '/' || spec[0] == '#') return false;
    if (spec[0] == '@') {
        const first_slash = std.mem.indexOfScalar(u8, spec, '/') ?? return false;
        const rest = spec[first_slash + 1 ..];
        if (second_slash := std.mem.indexOfScalar(u8, rest, '/')) {
            pkg_name_out.* = spec[0 .. first_slash + 1 + second_slash];
            subpath_out.* = rest[second_slash + 1 ..];
        } else {
            pkg_name_out.* = spec;
            subpath_out.* = "";
        }
        return true;
    }
    if (slash := std.mem.indexOfScalar(u8, spec, '/')) {
        pkg_name_out.* = spec[0..slash];
        subpath_out.* = spec[slash + 1 ..];
    } else {
        pkg_name_out.* = spec;
        subpath_out.* = "";
    }
    return true;
}

fn findPackageDir(arena: Allocator, start_dir: []const u8, pkg_name: []const u8): ([]const u8)? {
    let cur = start_dir;
    while (true) {
        const parts: [3][]const u8 = [ cur, "node_modules", pkg_name ];
        const cand = std.fs.path.join(arena, parts[0..3]) catch return null;
        if (isExistingDir(cand)) return cand;
        const parent = std.fs.path.dirname(cur) ?? return null;
        if (std.mem.eql(u8, parent, cur)) return null;
        cur = parent;
    }
}

fn findNearestPackageJson(arena: Allocator, start_dir: []const u8): ([]const u8)? {
    let cur = start_dir;
    while (true) {
        const parts: [2][]const u8 = [ cur, "package.json" ];
        const cand = std.fs.path.join(arena, parts[0..2]) catch return null;
        if (isExistingFile(cand)) return cand;
        const parent = std.fs.path.dirname(cur) ?? return null;
        if (std.mem.eql(u8, parent, cur)) return null;
        cur = parent;
    }
}

fn tryResolvePackageImportsHash(
    ctx: *CodeGraphCtx,
    file_dir: []const u8,
    spec: []const u8,
    kind_cond: []const u8,
    for_types: bool,
): ResolvedTarget? {
    const pkg_json_path = findNearestPackageJson(ctx.arena, file_dir) ?? return null;
    const pkg_dir = std.fs.path.dirname(pkg_json_path) ?? return null;
    const contents = std.fs.cwd().readFileAlloc(ctx.arena, pkg_json_path, 4 * 1024 * 1024) catch return null;
    const parsed = std.json.parseFromSlice(std.json.Value, ctx.arena, contents, .{ .ignore_unknown_fields = true }) catch return null;
    if (parsed.value != .object) return null;
    const imports_val = parsed.value.object.get("imports") ?? return null;
    if (imports_val != .object) return null;
    const entry_val = imports_val.object.get(spec) ?? return null;

    if (aot_match := resolveExportsValueForAot(ctx.arena, entry_val, kind_cond, ctx.conditions, "")) {
        if (aot_match.used_aot) {
            if (std.mem.startsWith(u8, aot_match.target, "./")) {
                const parts: [2][]const u8 = [ pkg_dir, aot_match.target ];
                const abs = std.fs.path.resolve(ctx.arena, parts[0..2]) catch return null;
                if (isExistingFile(abs)) {
                    const canon = canonicalPath(ctx.arena, abs) catch return null;
                    return ResolvedTarget{ path: canon, is_aot_source: true };
                }
            }
        }
    }

    if (for_types) {
        let conds = std.array_list.Managed([]const u8).init(ctx.arena);
        conds.append("types") catch return null;
        for (c of ctx.conditions) conds.append(c) catch {};
        conds.append(kind_cond) catch {};
        conds.append("default") catch {};
        if (target := resolveExportsValueWithConds(ctx.arena, entry_val, conds.items, "")) {
            if (std.mem.startsWith(u8, target, "./")) {
                const parts: [2][]const u8 = [ pkg_dir, target ];
                const abs = std.fs.path.resolve(ctx.arena, parts[0..2]) catch return null;
                if (res := tryResolveFileWithExts(ctx.arena, abs, true, ctx.default_allow_js)) {
                    return ResolvedTarget{ path: res, is_aot_source: false };
                }
            }
        }
        return null;
    }

    // For code: check if target is a builtin module or an uninstalled bare package (for PackageNotFound)
    let code_conds = std.array_list.Managed([]const u8).init(ctx.arena);
    for (c of ctx.conditions) code_conds.append(c) catch {};
    code_conds.append("bun") catch {};
    code_conds.append(kind_cond) catch {};
    code_conds.append("node") catch {};
    code_conds.append("default") catch {};
    if (target := resolveExportsValueWithConds(ctx.arena, entry_val, code_conds.items, "")) {
        if (alias := jsc.ModuleLoader.HardcodedModule.Alias.get(target, .bun, .{})) {
            ctx.addHostModule(alias.path) catch {};
            const ans = std.fmt.allocPrint(ctx.arena, "builtin:{s}", .{ alias.path }) catch return null;
            return ResolvedTarget{ path: ans, is_aot_source: false };
        }
        if (std.mem.startsWith(u8, target, "node:") || std.mem.startsWith(u8, target, "bun:")) {
            return ResolvedTarget{ path: "not found (BuiltinModuleNotFound)", is_aot_source: false };
        }
        if (!std.mem.startsWith(u8, target, "./") && !std.mem.startsWith(u8, target, "../") && !std.mem.startsWith(u8, target, "/")) {
            let pname: []const u8 = "";
            let psub: []const u8 = "";
            if (splitPackageSpecifier(target, &pname, &psub)) {
                if (findPackageDir(ctx.arena, pkg_dir, pname) == null) {
                    if (psub.len == 0 && !std.mem.startsWith(u8, pname, "@")) {
                        return ResolvedTarget{ path: "not found (PackageNotFound)", is_aot_source: false };
                    }
                    return ResolvedTarget{ path: "not found (ModuleNotFound)", is_aot_source: false };
                }
            }
        }
    }
    return null;
}

fn tryResolvePackageExportsCode(
    ctx: *CodeGraphCtx,
    file_dir: []const u8,
    spec: []const u8,
    kind_cond: []const u8,
): ResolvedTarget? {
    let pkg_name: []const u8 = "";
    let subpath_raw: []const u8 = "";
    if (!splitPackageSpecifier(spec, &pkg_name, &subpath_raw)) return null;
    const pkg_dir = findPackageDir(ctx.arena, file_dir, pkg_name) ?? return null;
    const pj_parts: [2][]const u8 = [ pkg_dir, "package.json" ];
    const pj_path = std.fs.path.join(ctx.arena, pj_parts[0..2]) catch return null;
    const contents = std.fs.cwd().readFileAlloc(ctx.arena, pj_path, 4 * 1024 * 1024) catch return null;
    const parsed = std.json.parseFromSlice(std.json.Value, ctx.arena, contents, .{ .ignore_unknown_fields = true }) catch return null;
    if (parsed.value != .object) return null;
    const exports_val = parsed.value.object.get("exports") ?? return null;

    const subpath = if (subpath_raw.len == 0) "." else std.fmt.allocPrint(ctx.arena, "./{s}", .{ subpath_raw }) catch return null;
    let matched_star: []const u8 = "";
    const sub_val = lookupExportsSubpath(exports_val, subpath, &matched_star) ?? return null;

    // 1. Check aot condition first
    if (aot_match := resolveExportsValueForAot(ctx.arena, sub_val, kind_cond, ctx.conditions, matched_star)) {
        if (aot_match.used_aot && std.mem.startsWith(u8, aot_match.target, "./")) {
            const parts: [2][]const u8 = [ pkg_dir, aot_match.target ];
            const abs = std.fs.path.resolve(ctx.arena, parts[0..2]) catch return null;
            if (isExistingFile(abs)) {
                const canon = canonicalPath(ctx.arena, abs) catch return null;
                return ResolvedTarget{ path: canon, is_aot_source: true };
            }
        }
    }

    // 2. Check custom conditions if any were provided
    if (ctx.conditions.len > 0) {
        let conds = std.array_list.Managed([]const u8).init(ctx.arena);
        for (c of ctx.conditions) conds.append(c) catch {};
        conds.append("bun") catch {};
        conds.append(kind_cond) catch {};
        conds.append("node") catch {};
        conds.append("default") catch {};
        if (target := resolveExportsValueWithConds(ctx.arena, sub_val, conds.items, matched_star)) {
            if (std.mem.startsWith(u8, target, "./")) {
                const parts: [2][]const u8 = [ pkg_dir, target ];
                const abs = std.fs.path.resolve(ctx.arena, parts[0..2]) catch return null;
                if (isExistingFile(abs)) {
                    const canon = canonicalPath(ctx.arena, abs) catch return null;
                    return ResolvedTarget{ path: canon, is_aot_source: false };
                }
            }
        }
    }

    return null;
}

fn resolveSiteAnswer(
    ctx: *CodeGraphCtx,
    file_dir: []const u8,
    importer_is_aot: bool,
    spec: []const u8,
    resolve_kind: bun.ImportKind,
    code_edges: *std.array_list.Managed([]const u8),
): ![]const u8 {
    // 1. External URLs
    if (std.mem.startsWith(u8, spec, "https://") ||
        std.mem.startsWith(u8, spec, "http://") ||
        std.mem.startsWith(u8, spec, "//") ||
        std.mem.startsWith(u8, spec, "data:"))
    {
        return "external";
    }

    // 2. Query strings in relative specifiers
    if ((std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../")) &&
        std.mem.indexOfScalar(u8, spec, '?') != null)
    {
        return "not found (QueryString)";
    }

    // 3. Builtin modules (node:*, bun:*, bare aliases)
    if (alias := jsc.ModuleLoader.HardcodedModule.Alias.get(spec, .bun, .{})) {
        ctx.addHostModule(alias.path)?;
        return std.fmt.allocPrint(ctx.arena, "builtin:{s}", .{ alias.path });
    }
    if (std.mem.startsWith(u8, spec, "node:") || std.mem.startsWith(u8, spec, "bun:")) {
        return "not found (BuiltinModuleNotFound)";
    }

    const kind_cond: []const u8 = if (resolve_kind == .require || resolve_kind == .require_resolve) "require" else "import";

    // 4. package.json "imports" (#...) for aot / builtin / missing bare pkg
    if (std.mem.startsWith(u8, spec, "#")) {
        if (hash_res := tryResolvePackageImportsHash(ctx, file_dir, spec, kind_cond, false)) {
            if (std.mem.startsWith(u8, hash_res.path, "builtin:") || std.mem.startsWith(u8, hash_res.path, "not found (")) {
                return hash_res.path;
            }
            if (!containsSlice(code_edges.items, hash_res.path)) {
                code_edges.append(hash_res.path)?;
            }
            * = ctx.enqueueCode(hash_res.path, hash_res.is_aot_source)?;
            return hash_res.path;
        }
    }

    // 5. Governing tsconfig paths
    if (tc := ctx.governingTsConfig(file_dir)) {
        if (aliased := matchTsConfigPaths(ctx.arena, tc, spec, false, true)) {
            if (!containsSlice(code_edges.items, aliased)) {
                code_edges.append(aliased)?;
            }
            * = ctx.enqueueCode(aliased, importer_is_aot)?;
            return aliased;
        }
    }

    // 6. Relative .mjs/.js/.cjs from an isAotSource file prefers .mts/.ts/.cts beside it
    if (importer_is_aot && (std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../"))) {
        const parts: [2][]const u8 = [ file_dir, spec ];
        if (abs := std.fs.path.resolve(ctx.arena, parts[0..2]) catch null) {
            if (hasSuffix(abs, ".mjs")) {
                const cand = std.fmt.allocPrint(ctx.arena, "{s}.mts", .{ abs[0 .. abs.len - 4] }) catch "";
                if (cand.len > 0 && isExistingFile(cand)) {
                    const canon = canonicalPath(ctx.arena, cand)?;
                    if (!containsSlice(code_edges.items, canon)) code_edges.append(canon)?;
                    * = ctx.enqueueCode(canon, true)?;
                    return canon;
                }
            } else if (hasSuffix(abs, ".js")) {
                const cand = std.fmt.allocPrint(ctx.arena, "{s}.ts", .{ abs[0 .. abs.len - 3] }) catch "";
                if (cand.len > 0 && isExistingFile(cand)) {
                    const canon = canonicalPath(ctx.arena, cand)?;
                    if (!containsSlice(code_edges.items, canon)) code_edges.append(canon)?;
                    * = ctx.enqueueCode(canon, true)?;
                    return canon;
                }
            }
        }
    }

    // 7. Package exports with "aot" or custom conditions
    if (pkg_res := tryResolvePackageExportsCode(ctx, file_dir, spec, kind_cond)) {
        if (!containsSlice(code_edges.items, pkg_res.path)) {
            code_edges.append(pkg_res.path)?;
        }
        * = ctx.enqueueCode(pkg_res.path, pkg_res.is_aot_source)?;
        return pkg_res.path;
    }

    // 8. Standard Bun runtime resolver (preserves all ESM failure codes for failed-imports.test.ts)
    const resolved = ctx.vm.transpiler.resolver.resolve(file_dir, spec, resolve_kind) catch e => {
        if (e == error.ModuleNotFound) {
            if (ctx.vm.transpiler.resolver.last_esm_failure_reason.len > 0) {
                return std.fmt.allocPrint(ctx.arena, "not found ({s})", .{ ctx.vm.transpiler.resolver.last_esm_failure_reason });
            }
            if (spec.len > 0 && spec[0] != '.' && spec[0] != '/' && spec[0] != '#' && spec[0] != '@' && std.mem.indexOfScalar(u8, spec, '/') == null) {
                return "not found (PackageNotFound)";
            }
        }
        return std.fmt.allocPrint(ctx.arena, "not found ({s})", .{ @errorName(e) });
    };

    if (p := resolved.pathConst()) {
        const is_node_ns = std.mem.eql(u8, p.namespace, "node");
        const is_bun_ns = std.mem.eql(u8, p.namespace, "bun");
        const has_builtin_prefix = std.mem.startsWith(u8, p.text, "node:") || std.mem.startsWith(u8, p.text, "bun:");
        const ext_alias = if (resolved.flags.is_external) jsc.ModuleLoader.HardcodedModule.Alias.get(p.text, .bun, .{}) else null;
        if (is_node_ns || is_bun_ns || has_builtin_prefix || ext_alias != null) {
            const builtin_name = if (has_builtin_prefix)
                ctx.arena.dupe(u8, p.text)?
            else if (is_node_ns)
                std.fmt.allocPrint(ctx.arena, "node:{s}", .{ p.text })?
            else if (is_bun_ns)
                std.fmt.allocPrint(ctx.arena, "bun:{s}", .{ p.text })?
            else if (a := ext_alias)
                ctx.arena.dupe(u8, a.path)?
            else
                ctx.arena.dupe(u8, p.text)?;
            ctx.addHostModule(builtin_name)?;
            return std.fmt.allocPrint(ctx.arena, "builtin:{s}", .{ builtin_name });
        }
        const target = canonicalPath(ctx.arena, p.text)?;
        const target_is_aot = importer_is_aot && (std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../"));
        if (!containsSlice(code_edges.items, target)) {
            code_edges.append(target)?;
        }
        * = ctx.enqueueCode(target, target_is_aot)?;
        return target;
    }

    return "not found (ModuleNotFound)";
}

fn resolveTypeEdge(
    ctx: *CodeGraphCtx,
    file_dir: []const u8,
    importer_is_aot: bool,
    spec: []const u8,
    is_require: bool,
): ResolvedTarget? {
    if (spec.len == 0) return null;
    if (std.mem.startsWith(u8, spec, "node:") ||
        std.mem.startsWith(u8, spec, "bun:") ||
        std.mem.startsWith(u8, spec, "https://") ||
        std.mem.startsWith(u8, spec, "http://") ||
        std.mem.startsWith(u8, spec, "//") ||
        std.mem.startsWith(u8, spec, "data:"))
    {
        return null;
    }
    if (jsc.ModuleLoader.HardcodedModule.Alias.get(spec, .bun, .{}) != null) {
        return null;
    }

    const tc = ctx.governingTsConfig(file_dir);
    const allow_js = if (t := tc) t.allow_js else ctx.default_allow_js;
    const kind_cond: []const u8 = if (is_require) "require" else "import";

    // 1. package.json "imports" (#...)
    if (std.mem.startsWith(u8, spec, "#")) {
        return tryResolvePackageImportsHash(ctx, file_dir, spec, kind_cond, true);
    }

    // 2. Governing tsconfig paths
    if (t := tc) {
        if (aliased := matchTsConfigPaths(ctx.arena, t, spec, true, allow_js)) {
            return ResolvedTarget{ path: aliased, is_aot_source: importer_is_aot };
        }
    }

    // 3. Relative or absolute specifier
    if (std.mem.startsWith(u8, spec, "./") || std.mem.startsWith(u8, spec, "../") || spec[0] == '/') {
        if (std.mem.indexOfScalar(u8, spec, '?') != null) return null;
        const parts: [2][]const u8 = [ file_dir, spec ];
        const abs = std.fs.path.resolve(ctx.arena, parts[0..2]) catch return null;
        if (res := tryResolveFileWithExts(ctx.arena, abs, true, allow_js)) {
            return ResolvedTarget{ path: res, is_aot_source: importer_is_aot };
        }
        return null;
    }

    // 4. Bare package specifier
    let pkg_name: []const u8 = "";
    let subpath_raw: []const u8 = "";
    if (!splitPackageSpecifier(spec, &pkg_name, &subpath_raw)) return null;

    if (pkg_dir := findPackageDir(ctx.arena, file_dir, pkg_name)) {
        const pj_parts: [2][]const u8 = [ pkg_dir, "package.json" ];
        const pj_path = std.fs.path.join(ctx.arena, pj_parts[0..2]) catch return null;
        let pkg_version: []const u8 = "";
        if (isExistingFile(pj_path)) {
            const contents = std.fs.cwd().readFileAlloc(ctx.arena, pj_path, 4 * 1024 * 1024) catch "";
            if (parsed := std.json.parseFromSlice(std.json.Value, ctx.arena, contents, .{ .ignore_unknown_fields = true }) catch null) {
                if (parsed.value == .object) {
                    const obj = parsed.value.object;
                    if (v := obj.get("version")) {
                        if (v == .string) pkg_version = v.string;
                    }
                    if (exports_val := obj.get("exports")) {
                        const subpath = if (subpath_raw.len == 0) "." else std.fmt.allocPrint(ctx.arena, "./{s}", .{ subpath_raw }) catch return null;
                        let matched_star: []const u8 = "";
                        if (sub_val := lookupExportsSubpath(exports_val, subpath, &matched_star)) {
                            // 4a. Check "aot" condition first!
                            if (aot_match := resolveExportsValueForAot(ctx.arena, sub_val, kind_cond, ctx.conditions, matched_star)) {
                                if (aot_match.used_aot && std.mem.startsWith(u8, aot_match.target, "./")) {
                                    const tparts: [2][]const u8 = [ pkg_dir, aot_match.target ];
                                    const abs = std.fs.path.resolve(ctx.arena, tparts[0..2]) catch return null;
                                    if (isExistingFile(abs)) {
                                        const canon = canonicalPath(ctx.arena, abs) catch return null;
                                        if (isJsSourcePath(canon)) {
                                            if (sib := siblingDeclarationForJs(ctx.arena, canon)) {
                                                const deduped = ctx.dedupePkgCopy(pkg_name, pkg_version, sib, sib) catch sib;
                                                return ResolvedTarget{ path: deduped, is_aot_source: false };
                                            }
                                        }
                                        return ResolvedTarget{ path: canon, is_aot_source: true };
                                    }
                                }
                            }
                            // 4b. Standard TS exports conditions: types + custom_conditions + kind_cond + default (NOT bun!)
                            let conds = std.array_list.Managed([]const u8).init(ctx.arena);
                            conds.append("types") catch return null;
                            for (c of ctx.conditions) conds.append(c) catch {};
                            conds.append(kind_cond) catch {};
                            conds.append("default") catch {};
                            if (target := resolveExportsValueWithConds(ctx.arena, sub_val, conds.items, matched_star)) {
                                if (std.mem.startsWith(u8, target, "./")) {
                                    const tparts: [2][]const u8 = [ pkg_dir, target ];
                                    const abs = std.fs.path.resolve(ctx.arena, tparts[0..2]) catch return null;
                                    if (res := tryResolveFileWithExts(ctx.arena, abs, true, allow_js)) {
                                        const rel_sub = if (std.mem.startsWith(u8, res, pkg_dir)) res[pkg_dir.len..] else res;
                                        const deduped = ctx.dedupePkgCopy(pkg_name, pkg_version, rel_sub, res) catch res;
                                        return ResolvedTarget{ path: deduped, is_aot_source: false };
                                    }
                                }
                            }
                            return null;
                        }
                    }

                    // 4c. Non-exports package: check "types" / "typings" for root subpath
                    if (subpath_raw.len == 0) {
                        const types_field = obj.get("types") ?? obj.get("typings");
                        if (tf := types_field) {
                            if (tf == .string) {
                                const tparts: [2][]const u8 = [ pkg_dir, tf.string ];
                                const abs = std.fs.path.resolve(ctx.arena, tparts[0..2]) catch return null;
                                if (res := tryResolveFileWithExts(ctx.arena, abs, true, false)) {
                                    const rel_sub = if (std.mem.startsWith(u8, res, pkg_dir)) res[pkg_dir.len..] else res;
                                    const deduped = ctx.dedupePkgCopy(pkg_name, pkg_version, rel_sub, res) catch res;
                                    return ResolvedTarget{ path: deduped, is_aot_source: false };
                                }
                            }
                        }
                        if (mf := obj.get("main")) {
                            if (mf == .string) {
                                const mparts: [2][]const u8 = [ pkg_dir, mf.string ];
                                const abs = std.fs.path.resolve(ctx.arena, mparts[0..2]) catch return null;
                                if (sib := siblingDeclarationForJs(ctx.arena, abs)) {
                                    const rel_sub = if (std.mem.startsWith(u8, sib, pkg_dir)) sib[pkg_dir.len..] else sib;
                                    const deduped = ctx.dedupePkgCopy(pkg_name, pkg_version, rel_sub, sib) catch sib;
                                    return ResolvedTarget{ path: deduped, is_aot_source: false };
                                }
                            }
                        }
                    } else {
                        const sparts: [2][]const u8 = [ pkg_dir, subpath_raw ];
                        const abs = std.fs.path.resolve(ctx.arena, sparts[0..2]) catch return null;
                        if (res := tryResolveFileWithExts(ctx.arena, abs, true, allow_js)) {
                            const rel_sub = if (std.mem.startsWith(u8, res, pkg_dir)) res[pkg_dir.len..] else res;
                            const deduped = ctx.dedupePkgCopy(pkg_name, pkg_version, rel_sub, res) catch res;
                            return ResolvedTarget{ path: deduped, is_aot_source: false };
                        }
                    }
                }
            }
        }
    }

    // 4d. Check node_modules/@types/<pkg_name>
    if (pkg_name.len > 0 && !std.mem.startsWith(u8, pkg_name, "@")) {
        const at_types_name = std.fmt.allocPrint(ctx.arena, "@types/{s}", .{ pkg_name }) catch return null;
        if (types_dir := findPackageDir(ctx.arena, file_dir, at_types_name)) {
            const tpj_parts: [2][]const u8 = [ types_dir, "package.json" ];
            const tpj_path = std.fs.path.join(ctx.arena, tpj_parts[0..2]) catch return null;
            if (isExistingFile(tpj_path)) {
                const contents = std.fs.cwd().readFileAlloc(ctx.arena, tpj_path, 4 * 1024 * 1024) catch "";
                if (parsed := std.json.parseFromSlice(std.json.Value, ctx.arena, contents, .{ .ignore_unknown_fields = true }) catch null) {
                    if (parsed.value == .object) {
                        const types_field = parsed.value.object.get("types") ?? parsed.value.object.get("typings");
                        if (tf := types_field) {
                            if (tf == .string) {
                                const tparts: [2][]const u8 = [ types_dir, tf.string ];
                                const abs = std.fs.path.resolve(ctx.arena, tparts[0..2]) catch return null;
                                if (isExistingFile(abs)) {
                                    const canon = canonicalPath(ctx.arena, abs) catch return null;
                                    return ResolvedTarget{ path: canon, is_aot_source: false };
                                }
                            }
                        }
                    }
                }
            }
            const idx_parts: [2][]const u8 = [ types_dir, "index.d.ts" ];
            const idx_path = std.fs.path.join(ctx.arena, idx_parts[0..2]) catch return null;
            if (isExistingFile(idx_path)) {
                const canon = canonicalPath(ctx.arena, idx_path) catch return null;
                return ResolvedTarget{ path: canon, is_aot_source: false };
            }
        }
    }

    return null;
}

fn isIdentChar(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '$';
}

fn skipWsAndComments(src: []const u8, pos_in: usize): usize {
    let i = pos_in;
    while (i < src.len) {
        const c = src[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '/') {
            i += 2;
            while (i < src.len && src[i] != '\n') i += 1;
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len && !(src[i] == '*' && src[i + 1] == '/')) i += 1;
            if (i + 1 < src.len) i += 2;
            continue;
        }
        break;
    }
    return i;
}

fn readQuotedString(src: []const u8, pos: usize, end_out: *usize): ([]const u8)? {
    if (pos >= src.len) return null;
    const quote = src[pos];
    if (quote != '"' && quote != '\'') return null;
    let i = pos + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' && i + 1 < src.len) {
            i += 1;
            continue;
        }
        if (src[i] == quote) {
            end_out.* = i + 1;
            return src[pos + 1 .. i];
        }
    }
    return null;
}

fn collectTypeImportSpecifiers(arena: Allocator, src: []const u8): !std.array_list.Managed(TypeImportSpec) {
    let out = std.array_list.Managed(TypeImportSpec).init(arena);
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        // Skip comments
        if (c == '/' && i + 1 < src.len && src[i + 1] == '/') {
            i += 2;
            while (i < src.len && src[i] != '\n') i += 1;
            continue;
        }
        if (c == '/' && i + 1 < src.len && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < src.len && !(src[i] == '*' && src[i + 1] == '/')) i += 1;
            if (i + 1 < src.len) i += 2;
            continue;
        }
        // Skip string literals
        if (c == '"' || c == '\'' || c == '`') {
            const q = c;
            i += 1;
            while (i < src.len) : (i += 1) {
                if (src[i] == '\\' && i + 1 < src.len) {
                    i += 1;
                    continue;
                }
                if (src[i] == q) {
                    i += 1;
                    break;
                }
            }
            continue;
        }

        // Check keywords "import", "export", "require" at identifier boundaries
        const prev_ok = (i == 0) || (!isIdentChar(src[i - 1]) && src[i - 1] != '.');
        if (prev_ok && std.mem.startsWith(u8, src[i..], "import") && (i + 6 >= src.len || !isIdentChar(src[i + 6]))) {
            let j = skipWsAndComments(src, i + 6);
            // Case 1: import "spec"
            let next_pos: usize = 0;
            if (lit := readQuotedString(src, j, &next_pos)) {
                out.append(TypeImportSpec{ specifier: lit, is_require: false })?;
                i = next_pos;
                continue;
            }
            // Case 2: import("spec")
            if (j < src.len && src[j] == '(') {
                const k = skipWsAndComments(src, j + 1);
                if (lit := readQuotedString(src, k, &next_pos)) {
                    out.append(TypeImportSpec{ specifier: lit, is_require: false })?;
                    i = next_pos;
                    continue;
                }
            }
            // Case 3: import ... from "spec"
            let scan = j;
            let matched_from = false;
            while (scan < src.len && src[scan] != ';' && src[scan] != '\n') {
                if (scan > j && !isIdentChar(src[scan - 1]) && std.mem.startsWith(u8, src[scan..], "from") &&
                    (scan + 4 >= src.len || !isIdentChar(src[scan + 4])))
                {
                    const k = skipWsAndComments(src, scan + 4);
                    if (lit := readQuotedString(src, k, &next_pos)) {
                        out.append(TypeImportSpec{ specifier: lit, is_require: false })?;
                        i = next_pos;
                        matched_from = true;
                        break;
                    }
                }
                scan += 1;
            }
            if (matched_from) continue;
            i += 6;
            continue;
        }

        if (prev_ok && std.mem.startsWith(u8, src[i..], "export") && (i + 6 >= src.len || !isIdentChar(src[i + 6]))) {
            let scan = skipWsAndComments(src, i + 6);
            let next_pos: usize = 0;
            let matched_from = false;
            while (scan < src.len && src[scan] != ';' && src[scan] != '\n') {
                if (scan > i + 6 && !isIdentChar(src[scan - 1]) && std.mem.startsWith(u8, src[scan..], "from") &&
                    (scan + 4 >= src.len || !isIdentChar(src[scan + 4])))
                {
                    const k = skipWsAndComments(src, scan + 4);
                    if (lit := readQuotedString(src, k, &next_pos)) {
                        out.append(TypeImportSpec{ specifier: lit, is_require: false })?;
                        i = next_pos;
                        matched_from = true;
                        break;
                    }
                }
                scan += 1;
            }
            if (matched_from) continue;
            i += 6;
            continue;
        }

        i += 1;
    }
    return out;
}

fn isJsxImportRecordUsed(parsed_ast: *const ast.Ast, rec_idx: u32): bool {
    const parts = parsed_ast.parts.slice();
    const symbols = parsed_ast.symbols.slice();
    let found_part = false;
    for (part of parts) {
        if (part.tag != .jsx_import) continue;
        let matches_rec = false;
        for (ri of part.import_record_indices.slice()) {
            if (ri == rec_idx) {
                matches_rec = true;
                break;
            }
        }
        if (!matches_rec) continue;
        found_part = true;
        for (sym_ref of part.declared_symbols.refs()) {
            const sym_idx = sym_ref.innerIndex();
            if (sym_idx < symbols.len && symbols[sym_idx].use_count_estimate > 0) {
                return true;
            }
        }
    }
    return !found_part;
}

fn dedupeSiblingDeclaration(ctx: *CodeGraphCtx, js_path: []const u8, sib: []const u8): []const u8 {
    const js_dir = std.fs.path.dirname(js_path) ?? return sib;
    const pj_path = findNearestPackageJson(ctx.arena, js_dir) ?? return sib;
    const pkg_dir = std.fs.path.dirname(pj_path) ?? return sib;
    const contents = std.fs.cwd().readFileAlloc(ctx.arena, pj_path, 4 * 1024 * 1024) catch return sib;
    const parsed = std.json.parseFromSlice(std.json.Value, ctx.arena, contents, .{ .ignore_unknown_fields = true }) catch return sib;
    if (parsed.value != .object) return sib;
    const obj = parsed.value.object;
    let pkg_name: []const u8 = "";
    let pkg_version: []const u8 = "";
    if (n := obj.get("name")) {
        if (n == .string) pkg_name = n.string;
    }
    if (v := obj.get("version")) {
        if (v == .string) pkg_version = v.string;
    }
    if (pkg_name.len == 0 || pkg_version.len == 0) return sib;
    const rel_sub = if (std.mem.startsWith(u8, sib, pkg_dir)) sib[pkg_dir.len..] else sib;
    return ctx.dedupePkgCopy(pkg_name, pkg_version, rel_sub, sib) catch sib;
}

fn configureJsxForFile(ctx: *CodeGraphCtx, file_dir: []const u8, loader: bun.options.Loader): bun.options.JSX.Pragma {
    let pragma = bun.options.JSX.Pragma{};
    pragma.development = ctx.build_jsx_development;
    pragma.parse = loader.isJSX();
    if (!loader.isJSX()) return pragma;

    if (tc := ctx.governingTsConfig(file_dir)) {
        if (std.mem.eql(u8, tc.jsx, "react") || std.mem.eql(u8, tc.jsx, "classic")) {
            pragma.runtime = .classic;
        } else {
            pragma.runtime = .automatic;
        }
        if (tc.jsx_import_source.len > 0) {
            pragma.package_name = tc.jsx_import_source;
            bun.options.JSX.Pragma.setImportSource(&pragma, ctx.arena);
        }
    }
    return pragma;
}

fn buildDefineFromArg(arena: Allocator, defines_arg: []const u8): !*defines.Define {
    if (defines_arg.len == 0) {
        return defines.Define.init(arena, null, null, false, false);
    }
    let raw = defines.RawDefines.init(arena);
    let it = std.mem.splitScalar(u8, defines_arg, '\n');
    while (line := it.next()) {
        if (line.len == 0) continue;
        if (eq_idx := std.mem.indexOfScalar(u8, line, '=')) {
            const key = line[0..eq_idx];
            const val = line[eq_idx + 1 ..];
            const js_val = if (std.mem.eql(u8, val, "true") || std.mem.eql(u8, val, "false"))
                val
            else brk: {
                let q = std.array_list.Managed(u8).init(arena);
                appendJsonString(&q, val)?;
                break :brk q.items;
            };
            raw.put(key, js_val)?;
        }
    }
    let define_log = logger.Log.init(arena);
    let empty_drop: [0][]const u8 = undefined;
    const user_defines = defines.DefineData.fromInput(raw, empty_drop[0..0], &define_log, arena) catch {
        return defines.Define.init(arena, null, null, false, false);
    };
    return defines.Define.init(arena, user_defines, null, false, false);
}

fn dfsCompiledFiles(
    ctx: *const CodeGraphCtx,
    node_idx: usize,
    visited: []bool,
    out: *std.array_list.Managed([]const u8),
)! {
    if (visited[node_idx]) return;
    visited[node_idx] = true;
    const node = ctx.nodes.items[node_idx];
    for (edge_path of node.code_edges.items) {
        if (child_idx := ctx.findNodeIndex(edge_path)) {
            dfsCompiledFiles(ctx, child_idx, visited, out)?;
        }
    }
    if (node.is_compiled && !isTypesOnlyPath(node.path) && !node.is_library) {
        out.append(node.path)?;
    }
}

fn writeFileNodeJson(out: *std.array_list.Managed(u8), node: *const FileNode)! {
    out.appendSlice("{\"path\":")?;
    appendJsonString(out, node.path)?;
    out.appendSlice(",\"role\":")?;
    appendJsonString(out, node.role)?;
    out.appendSlice(",\"isLibrary\":")?;
    out.appendSlice(if (node.is_library) "true" else "false")?;
    out.appendSlice(",\"isCompiled\":")?;
    out.appendSlice(if (node.is_compiled) "true" else "false")?;
    out.appendSlice(",\"isInTypesProgram\":")?;
    out.appendSlice(if (node.is_in_types_program) "true" else "false")?;

    out.appendSlice(",\"typeEdges\":[")?;
    let i: usize = 0;
    while (i < node.type_edges.items.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        appendJsonString(out, node.type_edges.items[i])?;
    }

    out.appendSlice("],\"codeEdges\":[")?;
    i = 0;
    while (i < node.code_edges.items.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        appendJsonString(out, node.code_edges.items[i])?;
    }

    out.appendSlice("],\"loader\":0,\"moduleFormat\":")?;
    if (mf := node.module_format) {
        appendJsonString(out, mf)?;
    } else {
        out.appendSlice("null")?;
    }

    out.appendSlice(",\"sites\":[")?;
    i = 0;
    while (i < node.sites.items.len) : (i += 1) {
        if (i > 0) out.append(',')?;
        const s = node.sites.items[i];
        out.appendSlice("{\"specifier\":")?;
        if (sp := s.specifier) {
            appendJsonString(out, sp)?;
        } else {
            out.appendSlice("null")?;
        }
        out.appendSlice(",\"kind\":")?;
        appendJsonString(out, s.kind)?;
        out.appendSlice(",\"answer\":")?;
        appendJsonString(out, s.answer)?;
        out.appendSlice(",\"externalKind\":")?;
        if (ek := s.external_kind) {
            appendJsonString(out, ek)?;
        } else {
            out.appendSlice("null")?;
        }
        out.append('}')?;
    }

    out.appendSlice("],\"impliedAnswers\":[],\"isAotSource\":")?;
    out.appendSlice(if (node.is_aot_source) "true" else "false")?;
    out.append('}')?;
}

pub fn jsDescribeCodeGraph(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    const entry_points_arg = argToUtf8(global, args, 0, arena)?;
    const conditions_arg = argToUtf8(global, args, 1, arena)?;
    const defines_arg = argToUtf8(global, args, 3, arena)?;
    const features_arg = argToUtf8(global, args, 4, arena)?;
    const working_dir_arg = argToUtf8(global, args, 5, arena)?;

    // Parse conditions
    let cond_list = std.array_list.Managed([]const u8).init(arena);
    let cond_it = std.mem.splitScalar(u8, conditions_arg, '\n');
    while (line := cond_it.next()) {
        if (line.len > 0) cond_list.append(line) catch return global.throwOutOfMemory();
    }

    // Parse features
    let feat_list = std.array_list.Managed([]const u8).init(arena);
    let feat_it = std.mem.splitScalar(u8, features_arg, '\n');
    while (line := feat_it.next()) {
        if (line.len > 0) feat_list.append(line) catch return global.throwOutOfMemory();
    }
    const bundler_feature_flags = js_runtime.Runtime.Features.initBundlerFeatureFlags(arena, feat_list.items);

    // Validate & canonicalize entry points
    let entry_points = std.array_list.Managed([]const u8).init(arena);
    let unresolved = std.array_list.Managed(UnresolvedEntry).init(arena);
    let ep_idx: usize = 0;
    let ep_it = std.mem.splitScalar(u8, entry_points_arg, '\n');
    while (line := ep_it.next()) {
        if (line.len == 0) continue;
        if (!isExistingFile(line)) {
            unresolved.append(UnresolvedEntry{ index: ep_idx, failure: "ModuleNotFound" }) catch return global.throwOutOfMemory();
        } else {
            const canon = canonicalPath(arena, line) catch return global.throwOutOfMemory();
            entry_points.append(canon) catch return global.throwOutOfMemory();
        }
        ep_idx += 1;
    }

    // If any entry point failed to resolve, return failure graph immediately
    if (unresolved.items.len > 0) {
        let fail_out = std.array_list.Managed(u8).init(arena);
        fail_out.appendSlice("{\"files\":[],\"entryPoints\":[],\"compiledFiles\":[],\"hostModules\":[],\"unresolvedEntryPoints\":[") catch return global.throwOutOfMemory();
        let ui: usize = 0;
        while (ui < unresolved.items.len) : (ui += 1) {
            if (ui > 0) fail_out.append(',') catch return global.throwOutOfMemory();
            const u = unresolved.items[ui];
            const entry_str = std.fmt.allocPrint(arena, "{{\"index\":{d},\"failure\":\"{s}\"}}", .{ u.index, u.failure }) catch return global.throwOutOfMemory();
            fail_out.appendSlice(entry_str) catch return global.throwOutOfMemory();
        }
        fail_out.appendSlice("],\"diagnostics\":[]}") catch return global.throwOutOfMemory();
        return jsc.ZigString.initUTF8(fail_out.items).toJS(global);
    }

    const working_dir = if (working_dir_arg.len > 0)
        canonicalPath(arena, working_dir_arg) catch return global.throwOutOfMemory()
    else if (entry_points.items.len > 0)
        std.fs.path.dirname(entry_points.items[0]) ?? "."
    else
        ".";

    const vm = global.bunVM();

    let ast_memory_allocator = unsafe { arena.create(ast.ASTMemoryAllocator) catch return global.throwOutOfMemory() };
    const ast_scope = ast_memory_allocator.enter(arena);
    defer ast_scope.exit();

    if (vm.transpiler.macro_context == null) {
        vm.transpiler.macro_context = ast.Macro.MacroContext.init(&vm.transpiler);
    }
    const define = buildDefineFromArg(arena, defines_arg) catch return global.throwOutOfMemory();

    let ctx = CodeGraphCtx{
        vm: vm,
        arena: arena,
        working_dir: working_dir,
        conditions: cond_list.items,
        root_tsconfig: null,
        default_allow_js: true,
        build_jsx_development: true,
        nodes: std.array_list.Managed(*FileNode).init(arena),
        node_map: std.StringHashMap(usize).init(arena),
        host_modules: std.array_list.Managed([]const u8).init(arena),
        pkg_copies: std.array_list.Managed(PkgCopyEntry).init(arena),
        tsconfig_cache: std.array_list.Managed(DirTsConfigEntry).init(arena),
        code_queue: std.array_list.Managed(usize).init(arena),
        type_queue: std.array_list.Managed(usize).init(arena),
    };

    // Discover root tsconfig.json (at working_dir or walking up from entry_points[0] to working_dir)
    const root_tc_parts: [2][]const u8 = [ working_dir, "tsconfig.json" ];
    const root_tc_path = std.fs.path.join(arena, root_tc_parts[0..2]) catch return global.throwOutOfMemory();
    if (isExistingFile(root_tc_path)) {
        if (parsed_tc := parseTsConfigFile(arena, root_tc_path)) {
            if (parsed_tc.valid) {
                ctx.default_allow_js = parsed_tc.allow_js;
                if (std.mem.eql(u8, parsed_tc.jsx, "react-jsx")) {
                    ctx.build_jsx_development = false;
                }
                ctx.root_tsconfig = parsed_tc;
            }
        }
    }
    if (ctx.root_tsconfig == null && entry_points.items.len > 0) {
        let cur = std.fs.path.dirname(entry_points.items[0]) ?? working_dir;
        while (true) {
            const cand_parts: [2][]const u8 = [ cur, "tsconfig.json" ];
            const cand_path = std.fs.path.join(arena, cand_parts[0..2]) catch break;
            if (isExistingFile(cand_path)) {
                if (parsed_tc := parseTsConfigFile(arena, cand_path)) {
                    if (parsed_tc.valid) {
                        ctx.default_allow_js = parsed_tc.allow_js;
                        ctx.root_tsconfig = parsed_tc;
                    }
                }
                break;
            }
            if (std.mem.eql(u8, cur, working_dir)) break;
            const parent = std.fs.path.dirname(cur) ?? break;
            if (std.mem.eql(u8, parent, cur)) break;
            if (working_dir.len > 0 && !std.mem.startsWith(u8, parent, working_dir)) break;
            cur = parent;
        }
    }

    // Enqueue root tsconfig project files (types program only; not compiled unless reached by code edges)
    if (root_tc := ctx.root_tsconfig) {
        let root_files = std.array_list.Managed([]const u8).init(arena);
        collectTsConfigRootFiles(arena, root_tc, &root_files) catch return global.throwOutOfMemory();
        for (rf of root_files.items) {
            * = ctx.enqueueType(rf, false) catch return global.throwOutOfMemory();
        }
    }

    // Enqueue entry points for code compilation
    let entry_indices = std.array_list.Managed(usize).init(arena);
    for (ep of entry_points.items) {
        const idx = ctx.enqueueCode(ep, false) catch return global.throwOutOfMemory();
        entry_indices.append(idx) catch return global.throwOutOfMemory();
    }

    // Walk code graph + type graph until both queues drain
    let code_cursor: usize = 0;
    let type_cursor: usize = 0;
    while (code_cursor < ctx.code_queue.items.len || type_cursor < ctx.type_queue.items.len) {
        // 1. Drain code queue
        while (code_cursor < ctx.code_queue.items.len) : (code_cursor += 1) {
            const idx = ctx.code_queue.items[code_cursor];
            const node = ctx.nodes.items[idx];
            if (node.code_parsed) continue;
            node.code_parsed = true;

            const contents = std.fs.cwd().readFileAlloc(arena, node.path, 64 * 1024 * 1024) catch continue;
            const loader = loaderForPath(node.path);
            if (loader == .json) continue;

            const file_dir = std.fs.path.dirname(node.path) ?? ".";
            ast_memory_allocator.reset();
            const source = logger.Source.initPathString(node.path, contents);
            const jsx_pragma = configureJsxForFile(&ctx, file_dir, loader);
            let opts = js_parser.Parser.Options.init(jsx_pragma, loader);
            opts.features.no_macros = true;
            opts.features.dead_code_elimination = true;
            opts.features.inlining = true;
            opts.features.trim_unused_imports = loader.isTypeScript();
            opts.features.auto_import_jsx = loader.isJSX();
            opts.features.bundler_feature_flags = bundler_feature_flags;
            opts.transform_only = true;
            opts.suppress_warnings_about_weird_code = true;
            opts.warn_about_unbundled_modules = true;
            opts.macro_context = &vm.transpiler.macro_context.?;
            if (entry_points.items.len == 1) {
                opts.import_meta_main_value = std.mem.eql(u8, node.path, entry_points.items[0]);
            } else {
                opts.import_meta_main_value = null;
            }

            let log = logger.Log.init(arena);
            log.level = .debug;
            const parser_opt = js_parser.Parser.init(opts, &log, &source, define, arena) catch null;
            if (parser_init := parser_opt) {
                let parser_val = parser_init;
                const parse_opt = parser_val.parse() catch null;
                if (parse_res := parse_opt) {
                    if (parse_res == .ast) {
                        const records = parse_res.ast.import_records.slice();

                        // Pass 1: auto-imported JSX runtime records first (range.len == 0)
                        let rec_i: usize = 0;
                        while (rec_i < records.len) : (rec_i += 1) {
                            const rec = records[rec_i];
                            if (rec.flags.is_internal || rec.flags.is_unused) continue;
                            if (rec.range.len != 0) continue;
                            const spec = rec.path.text;
                            if (!hasSuffix(spec, "/jsx-dev-runtime") && !hasSuffix(spec, "/jsx-runtime")) continue;
                            if (!isJsxImportRecordUsed(&parse_res.ast, @as(u32, @intCast(rec_i)))) continue;
                            const answer = resolveSiteAnswer(
                                &ctx,
                                file_dir,
                                node.is_aot_source,
                                spec,
                                .stmt,
                                &node.code_edges,
                            ) catch return global.throwOutOfMemory();
                            node.sites.append(SiteEntry{
                                specifier: arena.dupe(u8, spec) catch return global.throwOutOfMemory(),
                                kind: "import",
                                answer: answer,
                                external_kind: null,
                            }) catch return global.throwOutOfMemory();
                        }

                        // Pass 2: normal import/require records in source order
                        for (rec of records) {
                            if (rec.flags.is_internal || rec.flags.is_unused) continue;
                            const spec = rec.path.text;
                            if (rec.range.len == 0 && (hasSuffix(spec, "/jsx-dev-runtime") || hasSuffix(spec, "/jsx-runtime"))) {
                                continue;
                            }
                            let kind_str: []const u8 = "import";
                            let resolve_kind: bun.ImportKind = .stmt;
                            switch (rec.kind) {
                                .require, .require_resolve => {
                                    kind_str = "require";
                                    resolve_kind = .require;
                                },
                                .stmt, .dynamic => {
                                    kind_str = "import";
                                    resolve_kind = .stmt;
                                },
                                else => continue,
                            }
                            const answer = resolveSiteAnswer(
                                &ctx,
                                file_dir,
                                node.is_aot_source,
                                spec,
                                resolve_kind,
                                &node.code_edges,
                            ) catch return global.throwOutOfMemory();
                            node.sites.append(SiteEntry{
                                specifier: arena.dupe(u8, spec) catch return global.throwOutOfMemory(),
                                kind: kind_str,
                                answer: answer,
                                external_kind: null,
                            }) catch return global.throwOutOfMemory();
                        }

                        // Pass 3: live computed dynamic imports (flagged in log)
                        for (msg of log.msgs.items) {
                            if (std.mem.indexOf(u8, msg.data.text, "argument is not a string literal") != null) {
                                const computed_kind: []const u8 = if (std.mem.indexOf(u8, msg.data.text, "\"require") != null) "require" else "import";
                                node.sites.append(SiteEntry{
                                    specifier: null,
                                    kind: computed_kind,
                                    answer: "computed",
                                    external_kind: null,
                                }) catch return global.throwOutOfMemory();
                            }
                        }
                    }
                }
            }
        }

        // 2. Drain type queue
        while (type_cursor < ctx.type_queue.items.len) : (type_cursor += 1) {
            const idx = ctx.type_queue.items[type_cursor];
            const node = ctx.nodes.items[idx];
            if (node.type_parsed) continue;
            node.type_parsed = true;
            if (node.is_library) continue;

            // Inferred JS file inside node_modules: link sibling .d.ts if present (deduping identical pkg copies)
            if (std.mem.eql(u8, node.role, "Inferred")) {
                if (std.mem.indexOf(u8, node.path, "/node_modules/") != null) {
                    if (sib := siblingDeclarationForJs(arena, node.path)) {
                        const deduped_sib = dedupeSiblingDeclaration(&ctx, node.path, sib);
                        if (!containsSlice(node.type_edges.items, deduped_sib)) {
                            node.type_edges.append(deduped_sib) catch return global.throwOutOfMemory();
                        }
                        * = ctx.enqueueType(deduped_sib, false) catch return global.throwOutOfMemory();
                    }
                }
                continue;
            }

            // Checked or TypesOnly file: scan all type/value imports
            const contents = std.fs.cwd().readFileAlloc(arena, node.path, 64 * 1024 * 1024) catch continue;
            const file_dir = std.fs.path.dirname(node.path) ?? ".";
            const specs = collectTypeImportSpecifiers(arena, contents) catch return global.throwOutOfMemory();
            for (sp of specs.items) {
                if (resolved := resolveTypeEdge(&ctx, file_dir, node.is_aot_source, sp.specifier, sp.is_require)) {
                    if (!containsSlice(node.type_edges.items, resolved.path)) {
                        node.type_edges.append(resolved.path) catch return global.throwOutOfMemory();
                    }
                    * = ctx.enqueueType(resolved.path, resolved.is_aot_source) catch return global.throwOutOfMemory();
                }
            }
        }
    }

    // Compute compiledFiles via post-order DFS over entryPoints -> codeEdges
    let compiled_files = std.array_list.Managed([]const u8).init(arena);
    const visited = arena.alloc(bool, ctx.nodes.items.len) catch return global.throwOutOfMemory();
    @memset(visited, false);
    for (e_idx of entry_indices.items) {
        dfsCompiledFiles(&ctx, e_idx, visited, &compiled_files) catch return global.throwOutOfMemory();
    }

    // Add bundled TypeScript library marker (outside root so paths excludes it, raw.files includes it)
    const lib_node = unsafe { arena.create(FileNode) catch return global.throwOutOfMemory() };
    lib_node.* = FileNode{
        path: "/bundled/lib.esnext.d.ts",
        role: "TypesOnly",
        is_library: true,
        is_compiled: false,
        is_in_types_program: true,
        is_aot_source: false,
        code_parsed: true,
        type_parsed: true,
        type_edges: std.array_list.Managed([]const u8).init(arena),
        code_edges: std.array_list.Managed([]const u8).init(arena),
        sites: std.array_list.Managed(SiteEntry).init(arena),
        module_format: null,
    };
    ctx.nodes.append(lib_node) catch return global.throwOutOfMemory();

    // Serialize JSON response
    let out = std.array_list.Managed(u8).init(arena);
    out.appendSlice("{\"files\":[") catch return global.throwOutOfMemory();
    let i: usize = 0;
    while (i < ctx.nodes.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        writeFileNodeJson(&out, ctx.nodes.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("],\"entryPoints\":[") catch return global.throwOutOfMemory();
    i = 0;
    while (i < entry_points.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, entry_points.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("],\"compiledFiles\":[") catch return global.throwOutOfMemory();
    i = 0;
    while (i < compiled_files.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, compiled_files.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("],\"hostModules\":[") catch return global.throwOutOfMemory();
    i = 0;
    while (i < ctx.host_modules.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, ctx.host_modules.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("],\"unresolvedEntryPoints\":[],\"diagnostics\":[]}") catch return global.throwOutOfMemory();

    return jsc.ZigString.initUTF8(out.items).toJS(global);
}

pub fn jsResolveComputedSpecifier(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    const importer = argToUtf8(global, args, 0, arena)?;
    const prefix = argToUtf8(global, args, 1, arena)?;
    const suffix = argToUtf8(global, args, 2, arena)?;
    const kind_str = argToUtf8(global, args, 3, arena)?;

    if (!std.mem.eql(u8, kind_str, "import") && !std.mem.eql(u8, kind_str, "require")) {
        return global.throwInvalidArguments("kind must be \"import\" or \"require\"", .{});
    }

    const dir_path = std.fs.path.dirname(importer) ?? "";
    if (dir_path.len == 0) {
        return global.throwInvalidArguments("importer is not in a directory", .{});
    }

    let out = std.array_list.Managed(u8).init(arena);
    if (prefix.len == 0 || (!std.mem.startsWith(u8, prefix, "./") && !std.mem.startsWith(u8, prefix, "../"))) {
        out.appendSlice("{\"kind\":\"all\",\"cause\":\"NoConstantPrefix\"}") catch return global.throwOutOfMemory();
        return jsc.ZigString.initUTF8(out.items).toJS(global);
    }

    const prefix_dir = std.fs.path.dirname(prefix) ?? ".";
    const prefix_base = if (std.mem.endsWith(u8, prefix, "/")) "" else std.fs.path.basename(prefix);
    const resolve_parts: [2][]const u8 = [ dir_path, prefix_dir ];
    const search_dir = std.fs.path.resolve(arena, resolve_parts[0..2]) catch return global.throwOutOfMemory();

    let candidates = std.array_list.Managed([]const u8).init(arena);
    const dir_opt = std.fs.openDirAbsolute(search_dir, .{ .iterate = true }) catch null;
    if (dir_val := dir_opt) {
        let dir_handle = dir_val;
        defer dir_handle.close();
        let it = dir_handle.iterate();
        while (entry := (it.next() catch null)) {
            if (entry.kind != .file) continue;
            if (prefix_base.len > 0 && !std.mem.startsWith(u8, entry.name, prefix_base)) continue;
            if (suffix.len > 0 && !std.mem.endsWith(u8, entry.name, suffix)) continue;
            const join_parts: [2][]const u8 = [ search_dir, entry.name ];
            const full = std.fs.path.join(arena, join_parts[0..2]) catch return global.throwOutOfMemory();
            candidates.append(full) catch return global.throwOutOfMemory();
        }
    }

    out.appendSlice("{\"kind\":\"computed\",\"candidates\":[") catch return global.throwOutOfMemory();
    let i: usize = 0;
    while (i < candidates.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, candidates.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("]}") catch return global.throwOutOfMemory();
    return jsc.ZigString.initUTF8(out.items).toJS(global);
}
