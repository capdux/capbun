// Source: bun-v1.5.0 src/runtime/code_resolver_testing.rs | Eco: bun-only

//! Code resolver test harness for `describeCodeGraph` and `resolveComputedSpecifier`.

import std from "std";
import bun from "bun";

const jsc = bun.jsc;
const logger = bun.logger;
const js_parser = bun.js_parser;
const ast = bun.ast;

const Allocator = std.mem.Allocator;

fn hasSuffix(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

fn loaderForPath(path: []const u8): bun.options.Loader {
    if (hasSuffix(path, ".tsx")) return .tsx;
    if (hasSuffix(path, ".ts") || hasSuffix(path, ".mts") || hasSuffix(path, ".cts")) return .ts;
    if (hasSuffix(path, ".jsx")) return .jsx;
    if (hasSuffix(path, ".json")) return .json;
    return .js;
}

fn isTypesOnlyPath(path: []const u8): bool {
    return hasSuffix(path, ".d.ts") || hasSuffix(path, ".d.mts") || hasSuffix(path, ".d.cts");
}

fn roleForPath(path: []const u8): []const u8 {
    if (isTypesOnlyPath(path)) return "TypesOnly";
    if (hasSuffix(path, ".ts") || hasSuffix(path, ".tsx") || hasSuffix(path, ".mts") || hasSuffix(path, ".cts")) {
        return "Checked";
    }
    return "Inferred";
}

fn moduleFormatForPath(path: []const u8): []const u8 {
    if (hasSuffix(path, ".cjs") || hasSuffix(path, ".cts")) return "CommonJs";
    return "Esm";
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

fn resolveSiteAnswer(
    vm: *jsc.VirtualMachine,
    arena: Allocator,
    file_dir: []const u8,
    spec: []const u8,
    resolve_kind: bun.ImportKind,
    host_modules: *std.array_list.Managed([]const u8),
    code_edges: *std.array_list.Managed([]const u8),
    queue: *std.array_list.Managed([]const u8),
): ![]const u8 {
    if (alias := jsc.ModuleLoader.HardcodedModule.Alias.get(spec, .bun, .{})) {
        if (!containsSlice(host_modules.items, alias.path)) {
            host_modules.append(alias.path)?;
        }
        return std.fmt.allocPrint(arena, "builtin:{s}", .{ alias.path });
    }

    const resolved = vm.transpiler.resolver.resolve(file_dir, spec, resolve_kind) catch e => {
        if (e == error.ModuleNotFound && vm.transpiler.resolver.last_esm_failure_reason.len > 0) {
            return std.fmt.allocPrint(arena, "not found ({s})", .{ vm.transpiler.resolver.last_esm_failure_reason });
        }
        return std.fmt.allocPrint(arena, "not found ({s})", .{ @errorName(e) });
    };

    if (p := resolved.pathConst()) {
        const is_node_ns = std.mem.eql(u8, p.namespace, "node");
        const is_bun_ns = std.mem.eql(u8, p.namespace, "bun");
        const has_builtin_prefix = std.mem.startsWith(u8, p.text, "node:") || std.mem.startsWith(u8, p.text, "bun:");
        const ext_alias = if (resolved.flags.is_external) jsc.ModuleLoader.HardcodedModule.Alias.get(p.text, .bun, .{}) else null;
        if (is_node_ns || is_bun_ns || has_builtin_prefix || ext_alias != null) {
            const builtin_name = if (has_builtin_prefix)
                arena.dupe(u8, p.text)?
            else if (is_node_ns)
                std.fmt.allocPrint(arena, "node:{s}", .{ p.text })?
            else if (is_bun_ns)
                std.fmt.allocPrint(arena, "bun:{s}", .{ p.text })?
            else if (a := ext_alias)
                arena.dupe(u8, a.path)?
            else
                arena.dupe(u8, p.text)?;
            if (!containsSlice(host_modules.items, builtin_name)) {
                host_modules.append(builtin_name)?;
            }
            return std.fmt.allocPrint(arena, "builtin:{s}", .{ builtin_name });
        }
        const target = arena.dupe(u8, p.text)?;
        if (!containsSlice(code_edges.items, target)) {
            code_edges.append(target)?;
        }
        if (!containsSlice(queue.items, target)) {
            queue.append(target)?;
        }
        return target;
    }

    return "not found (ModuleNotFound)";
}

pub fn jsDescribeCodeGraph(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    const entry_points_arg = argToUtf8(global, args, 0, arena)?;
    const _conditions_arg = argToUtf8(global, args, 1, arena)?;
    * = _conditions_arg;
    const _defines_arg = argToUtf8(global, args, 3, arena)?;
    * = _defines_arg;
    const _features_arg = argToUtf8(global, args, 4, arena)?;
    * = _features_arg;
    const _working_dir_arg = argToUtf8(global, args, 5, arena)?;
    * = _working_dir_arg;

    const vm = global.bunVM();

    let ast_memory_allocator = unsafe { arena.create(ast.ASTMemoryAllocator) catch return global.throwOutOfMemory() };
    const ast_scope = ast_memory_allocator.enter(arena);
    defer ast_scope.exit();

    if (vm.transpiler.macro_context == null) {
        vm.transpiler.macro_context = ast.Macro.MacroContext.init(&vm.transpiler);
    }
    const define = bun.options.Define.init(arena, null, null, false, false) catch return global.throwOutOfMemory();

    let queue = std.array_list.Managed([]const u8).init(arena);
    let entry_points = std.array_list.Managed([]const u8).init(arena);
    let compiled_files = std.array_list.Managed([]const u8).init(arena);
    let host_modules = std.array_list.Managed([]const u8).init(arena);
    let diagnostics = std.array_list.Managed([]const u8).init(arena);

    let ep_it = std.mem.splitScalar(u8, entry_points_arg, '\n');
    while (line := ep_it.next()) {
        if (line.len == 0) continue;
        const duped = arena.dupe(u8, line) catch return global.throwOutOfMemory();
        entry_points.append(duped) catch return global.throwOutOfMemory();
        if (!containsSlice(queue.items, duped)) {
            queue.append(duped) catch return global.throwOutOfMemory();
        }
    }

    let files_json = std.array_list.Managed(u8).init(arena);
    files_json.append('[') catch return global.throwOutOfMemory();

    let q_idx: usize = 0;
    let first_file = true;
    while (q_idx < queue.items.len) : (q_idx += 1) {
        const file_path = queue.items[q_idx];
        const contents = std.fs.cwd().readFileAlloc(arena, file_path, 64 * 1024 * 1024) catch continue;

        const role = roleForPath(file_path);
        const is_compiled = !isTypesOnlyPath(file_path);
        if (is_compiled && !containsSlice(compiled_files.items, file_path)) {
            compiled_files.append(file_path) catch return global.throwOutOfMemory();
        }

        let code_edges = std.array_list.Managed([]const u8).init(arena);
        let sites_json = std.array_list.Managed(u8).init(arena);
        sites_json.append('[') catch return global.throwOutOfMemory();

        const loader = loaderForPath(file_path);
        if (loader != .json) {
            ast_memory_allocator.reset();
            const source = logger.Source.initPathString(file_path, contents);
            let opts = js_parser.Parser.Options.init(.{}, loader);
            opts.features.no_macros = true;
            opts.features.trim_unused_imports = false;
            opts.transform_only = true;
            opts.suppress_warnings_about_weird_code = true;
            opts.macro_context = &vm.transpiler.macro_context.?;
            let log = logger.Log.init(arena);
            const parser_opt = js_parser.Parser.init(opts, &log, &source, define, arena) catch null;
            if (parser_init := parser_opt) {
                let parser_val = parser_init;
                const parse_opt = parser_val.parse() catch null;
                if (parse_res := parse_opt) {
                    if (parse_res == .ast) {
                        const file_dir = std.fs.path.dirname(file_path) ?? ".";
                        let first_site = true;
                        for (rec of parse_res.ast.import_records.slice()) {
                            if (rec.flags.is_internal) continue;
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
                                else => {
                                    continue;
                                },
                            }

                            const spec = rec.path.text;
                            const answer = resolveSiteAnswer(
                                vm,
                                arena,
                                file_dir,
                                spec,
                                resolve_kind,
                                &host_modules,
                                &code_edges,
                                &queue,
                            ) catch return global.throwOutOfMemory();

                            if (!first_site) sites_json.append(',') catch return global.throwOutOfMemory();
                            first_site = false;
                            sites_json.appendSlice("{\"specifier\":") catch return global.throwOutOfMemory();
                            appendJsonString(&sites_json, spec) catch return global.throwOutOfMemory();
                            sites_json.appendSlice(",\"kind\":") catch return global.throwOutOfMemory();
                            appendJsonString(&sites_json, kind_str) catch return global.throwOutOfMemory();
                            sites_json.appendSlice(",\"answer\":") catch return global.throwOutOfMemory();
                            appendJsonString(&sites_json, answer) catch return global.throwOutOfMemory();
                            sites_json.appendSlice(",\"externalKind\":null}") catch return global.throwOutOfMemory();
                        }
                    }
                }
            }
        }
        sites_json.append(']') catch return global.throwOutOfMemory();

        if (!first_file) files_json.append(',') catch return global.throwOutOfMemory();
        first_file = false;
        files_json.appendSlice("{\"path\":") catch return global.throwOutOfMemory();
        appendJsonString(&files_json, file_path) catch return global.throwOutOfMemory();
        files_json.appendSlice(",\"role\":") catch return global.throwOutOfMemory();
        appendJsonString(&files_json, role) catch return global.throwOutOfMemory();
        files_json.appendSlice(",\"isLibrary\":false,\"isCompiled\":") catch return global.throwOutOfMemory();
        files_json.appendSlice(if (is_compiled) "true" else "false") catch return global.throwOutOfMemory();
        files_json.appendSlice(",\"isInTypesProgram\":true,\"typeEdges\":[],\"codeEdges\":[") catch return global.throwOutOfMemory();
        let edge_idx: usize = 0;
        while (edge_idx < code_edges.items.len) : (edge_idx += 1) {
            if (edge_idx > 0) files_json.append(',') catch return global.throwOutOfMemory();
            appendJsonString(&files_json, code_edges.items[edge_idx]) catch return global.throwOutOfMemory();
        }
        files_json.appendSlice("],\"loader\":0,\"moduleFormat\":") catch return global.throwOutOfMemory();
        appendJsonString(&files_json, moduleFormatForPath(file_path)) catch return global.throwOutOfMemory();
        files_json.appendSlice(",\"sites\":") catch return global.throwOutOfMemory();
        files_json.appendSlice(sites_json.items) catch return global.throwOutOfMemory();
        files_json.appendSlice(",\"impliedAnswers\":[],\"isAotSource\":false}") catch return global.throwOutOfMemory();
    }
    files_json.append(']') catch return global.throwOutOfMemory();

    let out = std.array_list.Managed(u8).init(arena);
    out.appendSlice("{\"files\":") catch return global.throwOutOfMemory();
    out.appendSlice(files_json.items) catch return global.throwOutOfMemory();
    out.appendSlice(",\"entryPoints\":[") catch return global.throwOutOfMemory();
    let i: usize = 0;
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
    while (i < host_modules.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, host_modules.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("],\"unresolvedEntryPoints\":[],\"diagnostics\":[") catch return global.throwOutOfMemory();
    i = 0;
    while (i < diagnostics.items.len) : (i += 1) {
        if (i > 0) out.append(',') catch return global.throwOutOfMemory();
        appendJsonString(&out, diagnostics.items[i]) catch return global.throwOutOfMemory();
    }
    out.appendSlice("]}") catch return global.throwOutOfMemory();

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
