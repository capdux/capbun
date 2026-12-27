// Source: bun-v1.5.0 src/runtime/checker_queries_testing.rs | Eco: bun-only

//! Describes AOT checker queries and diagnostics for a given TypeScript entry point.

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

fn roleForPath(path: []const u8): []const u8 {
    if (hasSuffix(path, ".d.ts") || hasSuffix(path, ".d.mts") || hasSuffix(path, ".d.cts")) return "TypesOnly";
    if (hasSuffix(path, ".ts") || hasSuffix(path, ".tsx") || hasSuffix(path, ".mts") || hasSuffix(path, ".cts")) {
        return "Checked";
    }
    return "Inferred";
}

fn containsSlice(list: []const []const u8, needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

fn relativeToRoot(path: []const u8, root_with_slash: []const u8): []const u8 {
    if (std.mem.startsWith(u8, path, root_with_slash)) {
        return path[root_with_slash.len..];
    }
    return path;
}

pub fn jsDescribeCheckerQueries(global: *jsc.JSGlobalObject, callframe: *jsc.CallFrame): bun.JSError!jsc.JSValue {
    let arena_state = std.heap.ArenaAllocator.init(bun.default_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();

    const args = callframe.arguments();
    if (args.len == 0 || args[0].isUndefinedOrNull()) {
        return global.throwInvalidArguments("entryPoint must be a string", .{});
    }

    const ep_bstr = args[0].toBunString(global)?;
    defer ep_bstr.deref();
    const ep_utf8 = ep_bstr.toUTF8(bun.default_allocator);
    defer ep_utf8.deinit();
    const entry_point = arena.dupe(u8, ep_utf8.slice()) catch return global.throwOutOfMemory();

    const root_dir = std.fs.path.dirname(entry_point) ?? ".";
    const root_with_slash = if (std.mem.endsWith(u8, root_dir, "/"))
        root_dir
    else
        std.fmt.allocPrint(arena, "{s}/", .{ root_dir }) catch return global.throwOutOfMemory();

    const vm = global.bunVM();

    let ast_memory_allocator = unsafe { arena.create(ast.ASTMemoryAllocator) catch return global.throwOutOfMemory() };
    const ast_scope = ast_memory_allocator.enter(arena);
    defer ast_scope.exit();

    if (vm.transpiler.macro_context == null) {
        vm.transpiler.macro_context = ast.Macro.MacroContext.init(&vm.transpiler);
    }
    const define = bun.options.Define.init(arena, null, null, false, false) catch return global.throwOutOfMemory();

    let queue = std.array_list.Managed([]const u8).init(arena);
    queue.append(entry_point) catch return global.throwOutOfMemory();

    let out = std.array_list.Managed(u8).init(arena);

    let q_idx: usize = 0;
    while (q_idx < queue.items.len) : (q_idx += 1) {
        const file_path = queue.items[q_idx];
        const contents = std.fs.cwd().readFileAlloc(arena, file_path, 64 * 1024 * 1024) catch {
            if (q_idx == 0) {
                return global.throwInvalidArguments("cannot resolve the entry point", .{});
            }
            continue;
        };

        const rel = relativeToRoot(file_path, root_with_slash);
        const role = roleForPath(file_path);

        out.writer().print("{s}:0 role `` = {s}\n", .{ rel, role }) catch return global.throwOutOfMemory();

        const loader = loaderForPath(file_path);
        if (loader == .json) continue;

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
                    for (rec of parse_res.ast.import_records.slice()) {
                        if (rec.flags.is_internal) continue;
                        let resolve_kind: bun.ImportKind = .stmt;
                        switch (rec.kind) {
                            .require, .require_resolve => {
                                resolve_kind = .require;
                            },
                            .stmt, .dynamic => {
                                resolve_kind = .stmt;
                            },
                            else => {
                                continue;
                            },
                        }
                        const spec = rec.path.text;
                        if (jsc.ModuleLoader.HardcodedModule.Alias.get(spec, .bun, .{}) != null) continue;
                        const resolved_opt = vm.transpiler.resolver.resolve(file_dir, spec, resolve_kind) catch null;
                        if (resolved := resolved_opt) {
                            if (p := resolved.pathConst()) {
                                const is_builtin = resolved.flags.is_external ||
                                    std.mem.eql(u8, p.namespace, "node") ||
                                    std.mem.eql(u8, p.namespace, "bun") ||
                                    std.mem.startsWith(u8, p.text, "node:") ||
                                    std.mem.startsWith(u8, p.text, "bun:");
                                if (!is_builtin) {
                                    const target = arena.dupe(u8, p.text) catch return global.throwOutOfMemory();
                                    if (!containsSlice(queue.items, target)) {
                                        queue.append(target) catch return global.throwOutOfMemory();
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (log.errors > 0) {
            for (msg of log.msgs.items) {
                if (msg.kind == .err) {
                    const line_no: u32 = if (loc := msg.data.location) @as(u32, @intCast(@max(loc.line, 1))) else 1;
                    out.writer().print("{s}:{d} diagnostic TS1005 = EarlyError StopsBuild\n", .{ rel, line_no }) catch return global.throwOutOfMemory();
                }
            }
        }
    }

    return jsc.ZigString.initUTF8(out.items).toJS(global);
}
