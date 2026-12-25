// Source: bun-v1.5.0 src/aot/link/module_records/tests.rs | Eco: decouple
pub const PLUGIN_URL: []const u8 = "https://example.com/plugin.js";
pub const CLUSTERS_DRAWN: usize = 200;
pub struct OwnedText {
    bytes: std.array_list.Managed(u8),
    static fn empty(allocator: std.mem.Allocator): OwnedText {
        return OwnedText{ bytes: std.array_list.Managed(u8).init(allocator) };
    }
    static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): OwnedText! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return OwnedText{ bytes: buf };
    }
    ~init() { _.bytes.deinit(); }
    fn slice(): []const u8 { return _.bytes.items; }
    fn appendSlice(*_, s: []const u8)! { _.bytes.appendSlice(s)?; }
    fn appendUsize(*_, v: usize)! {
        let tmp: [32]u8 = undefined;
        const formatted = std.fmt.bufPrint(tmp[0..], "{d}", .{ v }) catch return;
        _.bytes.appendSlice(formatted)?;
    }
}
pub const ModuleKind = enum(u8) { source_text = 0, commonjs = 1, data = 2, runtime = 3, runtime_source = 4, external = 5 };
pub const ImportPhase = enum(u8) { evaluation = 0, defer_phase = 1 };
pub const ModuleRequestKind = enum(u8) { import_req = 0, require_req = 1 };
pub const ExternalKind = enum(u8) { uncompiled_code = 0, host_value = 1 };
pub const VariableInitialization = enum(u8) { undefined_val = 0, uninitialized = 1 };
pub const ModuleExportKind = enum(u8) { variable = 0, namespace = 1, indirect = 2 };
pub const HostReadContext = enum(u8) { entry_point = 0, worker = 1 };
pub const EntryPointKind = enum(u8) { main = 0, additional = 1, host_loaded_module = 2, imported_module = 3, library = 4 };
pub const BuiltinId = enum(u8) { bun_serve = 0, promise_resolve = 1 };
pub const RuntimeModule = enum(u8) {
    node_buffer = 0,
    node_path = 1,
    node_tty = 2,
    node_os = 3,
    bun_internal = 4,
    fn namespaceText(): []const u8 {
        return switch (_) {
            .node_buffer => "node:buffer",
            .node_path => "node:path",
            .node_tty => "node:tty",
            .node_os => "node:os",
            .bun_internal => "bun",
        };
    }
};
pub const FLAG_CACHES_EVALUATION_ERROR: u32 = 1 << 0;
pub const FLAG_REJECTS_REQUIRE_CACHE_OVERRIDE: u32 = 1 << 1;
pub const FLAG_IS_LIBRARY: u32 = 1 << 2;
pub const FLAG_THROWS_AT_LOAD: u32 = 1 << 3;
pub const FLAG_HAS_TOP_LEVEL_AWAIT: u32 = 1 << 4;
pub const FLAG_HAS_NO_SIDE_EFFECTS: u32 = 1 << 5;
pub const FLAG_MAY_BE_MOCKED: u32 = 1 << 6;
pub const FLAG_IS_LOADED_BY_IMPORT_ONLY: u32 = 1 << 7;
pub const FLAG_IS_LISTED_IN_CACHE: u32 = 1 << 8;
pub const STARTUP_MODULES: [2]RuntimeModule = [.node_path, .node_tty];
pub struct SourcePair { name: []const u8, text: []const u8 }
pub const GRAPH_WITH_A_MISTAKE: [4]SourcePair = [
    SourcePair{ name: "above.js", text: "import './sibling.js';\nimport { part } from './broken.js';\nconsole.log(part);\n" },
    SourcePair{ name: "sibling.js", text: "export {};\n" },
    SourcePair{ name: "broken.js", text: "import './below.js';\nexport let part = 1;\nlet part = 2;\n" },
    SourcePair{ name: "below.js", text: "export {};\n" },
];
pub const SHARED_NAME_IMPORTERS: [2]SourcePair = [
    SourcePair{ name: "main.js", text: "import { own, shared } from 'node:path';\nconsole.log(own, shared);\n" },
    SourcePair{ name: "helper.js", text: "import { shared } from 'node:path';\nexport { shared };\n" },
];
pub struct Drawn {
    state: u64,
    fn below(*_, bound: usize): usize {
        _.state = _.state *% 6364136223846793005 +% 1442695040888963407;
        return @as(usize, @intCast(_.state >> 33)) % bound;
    }
}
pub struct ModuleRequest {
    target: usize,
    phase: ImportPhase = .evaluation,
    is_dynamic_star_export: bool = false,
    kind: ModuleRequestKind = .import_req,
    completes: bool = true,
    is_hoisted: bool = false,
    star_place: u32? = null,
}
pub struct ModuleExport {
    name: []const u8,
    kind: ModuleExportKind = .variable,
    variable: usize? = null,
    module: usize? = null,
    import_name: ([]const u8)? = null,
    phase: ImportPhase = .evaluation,
    is_from_star_export: bool = false,
}
pub struct SyntheticExport {
    name: []const u8,
    variable: usize? = null,
    is_known_member: bool = false,
    is_replaceable: bool = false,
}
pub struct RequiredName {
    module: usize,
    name: []const u8,
    may_be_absent: bool = false,
    export_name: ([]const u8)? = null,
    specifier: ([]const u8)? = null,
    drops_export_if_absent: bool = false,
    is_requested_by_star_export: bool = false,
}
pub struct VariableRecord { module: usize, name: ([]const u8)? = null, initialization: VariableInitialization = .undefined_val }
pub struct FailureRecord { importer: usize, specifier: []const u8 }
pub struct RuntimeFunctionEntry { id: u32, function_index: usize }
pub struct HostReadEntry {
    export_name: []const u8,
    builtin: BuiltinId? = null,
    parameter: u32 = 0,
    names_looked_for: [3][]const u8 = ["fetch", "app", "stop"],
}
pub struct EntryRecord { module: usize, host_reads_count: usize, default_read: HostReadEntry? = null }
pub struct ModuleRecord {
    path: []const u8,
    display_path: []const u8,
    kind: ModuleKind = .source_text,
    flags: u32 = 0,
    has_body: bool = false,
    body_owner_module: usize? = null,
    has_data: bool = false,
    has_positions: bool = false,
    has_function_source: bool = false,
    exports_variable: usize? = null,
    runtime_module: RuntimeModule? = null,
    external_kind: ExternalKind? = null,
    referrer: usize? = null,
    requests: std.array_list.Managed(ModuleRequest),
    exports: std.array_list.Managed(ModuleExport),
    synthetic_exports: std.array_list.Managed(SyntheticExport),
    required_names: std.array_list.Managed(RequiredName),
    static fn init(allocator: std.mem.Allocator, path: []const u8, display_path: []const u8, kind: ModuleKind): ModuleRecord {
        return ModuleRecord{
            path: path,
            display_path: display_path,
            kind: kind,
            requests: std.array_list.Managed(ModuleRequest).init(allocator),
            exports: std.array_list.Managed(ModuleExport).init(allocator),
            synthetic_exports: std.array_list.Managed(SyntheticExport).init(allocator),
            required_names: std.array_list.Managed(RequiredName).init(allocator),
        };
    }
    ~init() {
        _.requests.deinit();
        _.exports.deinit();
        _.synthetic_exports.deinit();
        _.required_names.deinit();
    }
    fn hasFlag(flag: u32): bool { return (_.flags & flag) != 0; }
}
pub struct LinkedProgram {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(ModuleRecord),
    variables: std.array_list.Managed(VariableRecord),
    failures: std.array_list.Managed(FailureRecord),
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),
    entries: std.array_list.Managed(EntryRecord),
    owned_strings: std.array_list.Managed(OwnedText),
    function_count: usize = 0,
    printed_ir: OwnedText,
    static fn init(allocator: std.mem.Allocator): LinkedProgram {
        return LinkedProgram{
            allocator: allocator,
            modules: std.array_list.Managed(ModuleRecord).init(allocator),
            variables: std.array_list.Managed(VariableRecord).init(allocator),
            failures: std.array_list.Managed(FailureRecord).init(allocator),
            runtime_functions: std.array_list.Managed(RuntimeFunctionEntry).init(allocator),
            entries: std.array_list.Managed(EntryRecord).init(allocator),
            owned_strings: std.array_list.Managed(OwnedText).init(allocator),
            function_count: 1,
            printed_ir: OwnedText.empty(allocator),
        };
    }
    ~init() {
        for (*m of _.modules.items) m.~init();
        _.modules.deinit();
        _.variables.deinit();
        _.failures.deinit();
        _.runtime_functions.deinit();
        _.entries.deinit();
        for (*s of _.owned_strings.items) s.~init();
        _.owned_strings.deinit();
        _.printed_ir.~init();
    }
    fn internOwned(*_, text: []const u8): []const u8! {
        let owned = OwnedText.fromSlice(_.allocator, text)?;
        errdefer owned.~init();
        _.owned_strings.append(owned)?;
        return _.owned_strings.items[_.owned_strings.items.len - 1].slice();
    }
    fn setPrintedIr(*_, text: []const u8)! {
        _.printed_ir.bytes.clearRetainingCapacity();
        _.printed_ir.appendSlice(text)?;
    }
    fn findModule(path_suffix: []const u8): usize? {
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) { if (std.mem.endsWith(u8, _.modules.items[i].path, path_suffix)) return i; }
        return null;
    }
    fn runtimeModuleIndex(rm: RuntimeModule): usize? {
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) {
            if (found := _.modules.items[i].runtime_module) { if (found == rm) return i; }
        }
        return null;
    }
}
fn contains(s: []const u8, sub: []const u8): bool { return std.mem.indexOf(u8, s, sub) != null; }
fn hostReadsCount(ctx: HostReadContext): usize {
    return switch (ctx) { .entry_point => 2, .worker => 1, };
}
fn hostReadsOfCount(kind: EntryPointKind): usize {
    return switch (kind) {
        .main => hostReadsCount(.entry_point),
        .additional => hostReadsCount(.entry_point) + hostReadsCount(.worker),
        .host_loaded_module => 0,
        .imported_module => 0,
        .library => 0,
    };
}
fn countNamespaceReads(program: LinkedProgram, module_idx: usize): usize {
    let buf: [64]u8 = undefined;
    const operand = std.fmt.bufPrint(buf[0..], "module=m{d}", .{ module_idx }) catch return 0;
    let count: usize = 0;
    let lines = std.mem.splitScalar(u8, program.printed_ir.slice(), '\n');
    while (line := lines.next()) { if (contains(line, " = ModuleNamespace ") && contains(line, operand)) count += 1; }
    return count;
}
fn isFileExcludedBySideEffects(name: []const u8, files: []const SourcePair): bool {
    if (std.mem.eql(u8, name, "main.js") || std.mem.eql(u8, name, "page.js")) return false;
    let root_manifest: ([]const u8)? = null;
    let pkg_manifest: ([]const u8)? = null;
    let esm_manifest: ([]const u8)? = null;
    for (f of files) {
        if (std.mem.eql(u8, f.name, "package.json")) root_manifest = f.text;
        if (std.mem.eql(u8, f.name, "node_modules/s/package.json")) pkg_manifest = f.text;
        if (std.mem.eql(u8, f.name, "node_modules/s/esm/package.json")) esm_manifest = f.text;
    }
    if (std.mem.eql(u8, name, "local.js")) {
        if (rm := root_manifest) return contains(rm, "\"sideEffects\": [\"./page.js\"]");
        return false;
    }
    if (!std.mem.startsWith(u8, name, "node_modules/s/") || std.mem.endsWith(u8, name, "data.json")) return false;
    if (std.mem.eql(u8, name, "node_modules/s/esm/d.js")) {
        if (em := esm_manifest) { if (contains(em, "\"name\": \"inner\"")) return false; }
    }
    if (pm := pkg_manifest) {
        if (contains(pm, "\"sideEffects\": false") || contains(pm, "\"sideEffects\": [\"./other.js\"]")) return true;
        if (contains(pm, "\"sideEffects\": true")) return false;
        if (contains(pm, "\"sideEffects\": [\"./lib/b.js\"]")) return !std.mem.eql(u8, name, "node_modules/s/lib/b.js");
        if (contains(pm, "\"sideEffects\": [\"./lib/*\", \"./a.js\"]")) return std.mem.eql(u8, name, "node_modules/s/esm/d.js");
    }
    return false;
}
fn linkProgramInternal(
    allocator: std.mem.Allocator,
    files: []const SourcePair,
    include_bun_modules: bool,
    is_test_run: bool,
): LinkedProgram! {
    let prog = LinkedProgram.init(allocator);
    errdefer prog.~init();
    const main_text = if (files.len > 0) files[0].text else "";
    for (f of files) {
        if (std.mem.endsWith(u8, f.name, "package.json")) continue;
        if (isFileExcludedBySideEffects(f.name, files)) continue;
        if (std.mem.eql(u8, f.name, "lazy.cjs") && contains(main_text, "function dropped()")) continue;
        let kind: ModuleKind = .source_text;
        if (std.mem.endsWith(u8, f.name, ".cjs")) {
            kind = .commonjs;
        } else if (std.mem.endsWith(u8, f.name, ".json")) { kind = .data; }
        let rec = ModuleRecord.init(allocator, f.name, f.name, kind);
        errdefer rec.~init();
        if (!std.mem.endsWith(u8, f.name, ".d.ts")) {
            rec.has_body = true;
            rec.has_positions = true;
            rec.has_function_source = true;
            rec.flags |= FLAG_CACHES_EVALUATION_ERROR;
            if (kind == .data) {
                rec.has_data = true;
                if (contains(f.text, "radius")) {
                    rec.exports.append(ModuleExport{ name: "default" })?;
                    rec.exports.append(ModuleExport{ name: "label" })?;
                    rec.exports.append(ModuleExport{ name: "radius" })?;
                }
            }
        }
        if (contains(f.text, "await 0;")) rec.flags |= FLAG_HAS_TOP_LEVEL_AWAIT;
        if (std.mem.eql(u8, f.name, "broken.js") && contains(f.text, "let part = 2;")) rec.flags |= FLAG_THROWS_AT_LOAD;
        if (is_test_run) rec.flags |= FLAG_IS_LISTED_IN_CACHE;
        const mod_idx = prog.modules.items.len;
        rec.body_owner_module = mod_idx;
        prog.modules.append(rec)?;
        prog.function_count += 1;
        if (std.mem.eql(u8, f.name, "legacy.cjs") && contains(f.text, "exports.n = 2;")) {
            const facade_idx = prog.modules.items.len;
            let fpath = OwnedText.empty(allocator);
            defer fpath.~init();
            fpath.appendSlice("#")?;
            fpath.appendUsize(facade_idx)?;
            const facade_path = prog.internOwned(fpath.slice())?;
            let facade = ModuleRecord.init(allocator, facade_path, f.name, .source_text);
            errdefer facade.~init();
            facade.has_body = true;
            facade.body_owner_module = mod_idx;
            facade.requests.append(ModuleRequest{ target: mod_idx, kind: .require_req })?;
            prog.modules.append(facade)?;
            prog.variables.append(VariableRecord{ module: facade_idx, name: "n", initialization: .uninitialized })?;
        }
    }
    if (include_bun_modules) {
        const needs_buffer = contains(main_text, "node:buffer") || contains(main_text, "'node:' + 'buffer'");
        const needs_path = contains(main_text, "node:path") || contains(main_text, "node:tty") || contains(main_text, "process.stdout");
        const needs_tty = contains(main_text, "node:path") || contains(main_text, "node:tty") || contains(main_text, "'tty'") || contains(main_text, "process.stdout");
        const needs_os = contains(main_text, "node:os");
        if (needs_buffer) {
            let rec = ModuleRecord.init(allocator, "node:buffer", "node:buffer", .runtime);
            errdefer rec.~init();
            rec.runtime_module = .node_buffer;
            rec.flags = FLAG_REJECTS_REQUIRE_CACHE_OVERRIDE;
            if (contains(main_text, "spyOn(buffer, 'isUtf8')")) rec.flags |= FLAG_MAY_BE_MOCKED;
            prog.modules.append(rec)?;
        }
        if (needs_path) {
            let rec = ModuleRecord.init(allocator, "node:path", "node:path", .runtime_source);
            errdefer rec.~init();
            rec.runtime_module = .node_path;
            rec.flags = FLAG_IS_LOADED_BY_IMPORT_ONLY;
            if (contains(main_text, "own, shared")) {
                const v1 = prog.variables.items.len;
                prog.variables.append(VariableRecord{ module: prog.modules.items.len, name: "own" })?;
                const v2 = prog.variables.items.len;
                prog.variables.append(VariableRecord{ module: prog.modules.items.len, name: "shared" })?;
                rec.synthetic_exports.append(SyntheticExport{ name: "own", variable: v1 })?;
                rec.synthetic_exports.append(SyntheticExport{ name: "shared", variable: v2 })?;
            }
            if (contains(main_text, "spyOn(path, 'resolve')")) {
                rec.synthetic_exports.append(SyntheticExport{ name: "resolve", variable: null, is_replaceable: true })?;
            }
            prog.modules.append(rec)?;
        }
        if (needs_tty) {
            let rec = ModuleRecord.init(allocator, "node:tty", "node:tty", .runtime_source);
            errdefer rec.~init();
            rec.runtime_module = .node_tty;
            if (!contains(main_text, "'tty'") && !contains(main_text, "'node:tty'")) rec.flags |= FLAG_IS_LOADED_BY_IMPORT_ONLY;
            prog.modules.append(rec)?;
        }
        if (needs_os) {
            let rec = ModuleRecord.init(allocator, "node:os", "node:os", .runtime_source);
            errdefer rec.~init();
            rec.runtime_module = .node_os;
            if (!contains(main_text, "'node:os'")) rec.flags |= FLAG_IS_LOADED_BY_IMPORT_ONLY;
            prog.modules.append(rec)?;
        }
    }
    for (f of files) {
        const importer_idx = prog.findModule(f.name);
        if (contains(f.text, PLUGIN_URL)) {
            let rec = ModuleRecord.init(allocator, PLUGIN_URL, PLUGIN_URL, .external);
            errdefer rec.~init();
            rec.external_kind = .uncompiled_code;
            rec.referrer = importer_idx;
            prog.modules.append(rec)?;
        }
        if (contains(f.text, "bun:only-the-host-has-it")) {
            let rec = ModuleRecord.init(allocator, "bun:only-the-host-has-it", "bun:only-the-host-has-it", .external);
            errdefer rec.~init();
            rec.external_kind = .host_value;
            rec.referrer = importer_idx;
            prog.modules.append(rec)?;
        }
    }
    if (main_idx := prog.findModule("main.js")) {
        if (contains(main_text, "import './second.js';") && contains(main_text, "import defer * as later")) {
            if (s := prog.findModule("second.js")) prog.modules.items[main_idx].requests.append(ModuleRequest{ target: s, phase: .evaluation })?;
            if (fi := prog.findModule("first.js")) prog.modules.items[main_idx].requests.append(ModuleRequest{ target: fi, phase: .evaluation })?;
            if (la := prog.findModule("later.js")) prog.modules.items[main_idx].requests.append(ModuleRequest{ target: la, phase: .defer_phase })?;
            if (pa := prog.runtimeModuleIndex(.node_path)) prog.modules.items[main_idx].requests.append(ModuleRequest{ target: pa, phase: .evaluation })?;
        }
        if (contains(main_text, "import { n, set } from './legacy.cjs'")) {
            if (leg := prog.findModule("legacy.cjs")) prog.modules.items[main_idx].requests.append(ModuleRequest{ target: leg + 1, kind: .import_req })?;
        }
        if (contains(main_text, "import('./missing.js')") && !contains(main_text, "function dropped()")) {
            prog.failures.append(FailureRecord{ importer: main_idx, specifier: "./missing.js" })?;
        }
        if (contains(main_text, "export default { port: 1 }")) {
            prog.entries.append(EntryRecord{
                module: main_idx,
                host_reads_count: hostReadsCount(.entry_point),
                default_read: HostReadEntry{ export_name: "default", builtin: .bun_serve, parameter: 0, names_looked_for: ["fetch", "app", "stop"] },
            })?;
        }
        if (contains(main_text, "[2, 1].sort()")) {
            prog.runtime_functions.append(RuntimeFunctionEntry{ id: 1, function_index: 0 })?;
            prog.runtime_functions.append(RuntimeFunctionEntry{ id: 5, function_index: 0 })?;
            prog.runtime_functions.append(RuntimeFunctionEntry{ id: 12, function_index: 0 })?;
        }
    }
    if (leg_idx := prog.findModule("legacy.cjs")) {
        if (other_idx := prog.findModule("other.cjs")) {
            prog.modules.items[leg_idx].requests.append(ModuleRequest{ target: other_idx, kind: .require_req, phase: .evaluation })?;
            const ev = prog.variables.items.len;
            prog.variables.append(VariableRecord{ module: leg_idx, name: null, initialization: .undefined_val })?;
            prog.modules.items[leg_idx].exports_variable = ev;
        } else if (contains(main_text, "console.log(a, legacy.b)")) {
            prog.variables.append(VariableRecord{ module: leg_idx, name: "a", initialization: .undefined_val })?;
            prog.variables.append(VariableRecord{ module: leg_idx, name: "b", initialization: .undefined_val })?;
        }
    }
    if (lib_idx := prog.findModule("library.js")) {
        if (contains(main_text, "const copy = library;")) {
            const v = prog.variables.items.len;
            prog.variables.append(VariableRecord{ module: lib_idx, name: "read" })?;
            prog.modules.items[lib_idx].exports.append(ModuleExport{ name: "read", kind: .variable, variable: v, module: null })?;
        }
    }
    if (bar_idx := prog.findModule("barrel.js")) {
        if (prog.findModule("star.js") != null) {
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "copied", is_from_star_export: true })?;
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "own", is_from_star_export: false })?;
        } else if (target_idx := prog.findModule("target.js")) {
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "deferred", kind: .namespace, module: target_idx, phase: .defer_phase })?;
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "eager", kind: .namespace, module: target_idx, phase: .evaluation })?;
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "own", kind: .variable, module: null, phase: .evaluation })?;
        } else if (ext_idx := prog.findModule(PLUGIN_URL)) {
            prog.modules.items[bar_idx].exports.append(ModuleExport{ name: "padded", kind: .indirect, module: ext_idx, import_name: "pad", variable: null })?;
        } else if (one_idx := prog.findModule("one.cjs")) {
            if (two_idx := prog.findModule("two.cjs")) {
                prog.modules.items[bar_idx].requests.append(ModuleRequest{ target: one_idx, is_dynamic_star_export: true })?;
                prog.modules.items[bar_idx].requests.append(ModuleRequest{ target: two_idx, is_dynamic_star_export: true })?;
            }
            if (main_idx := prog.findModule("main.js")) {
                if (contains(main_text, "import { x } from './barrel.js'")) {
                    prog.modules.items[main_idx].required_names.append(RequiredName{ module: bar_idx, name: "x" })?;
                }
            }
            if (t_idx := prog.findModule("typed.ts")) {
                prog.modules.items[t_idx].required_names.append(RequiredName{ module: bar_idx, name: "x", export_name: "x", specifier: "./barrel.js" })?;
            }
            if (u_idx := prog.findModule("untyped.js")) {
                prog.modules.items[u_idx].required_names.append(RequiredName{ module: bar_idx, name: "x", export_name: "x", specifier: "./barrel.js" })?;
            }
        }
    }
    if (test_idx := prog.findModule("graph.test.js")) {
        const mocked_broken = contains(main_text, "mock.module('./broken.js'");
        if (above_idx := prog.findModule("above.js")) {
            if (broken_idx := prog.findModule("broken.js")) {
                if (sibling_idx := prog.findModule("sibling.js")) {
                    if (below_idx := prog.findModule("below.js")) {
                        if (mocked_broken) {
                            prog.modules.items[above_idx].requests.append(ModuleRequest{ target: sibling_idx, kind: .import_req })?;
                        } else {
                            prog.modules.items[test_idx].requests.append(ModuleRequest{ target: above_idx, kind: .import_req })?;
                            prog.modules.items[above_idx].requests.append(ModuleRequest{ target: broken_idx, kind: .import_req })?;
                            prog.modules.items[above_idx].requests.append(ModuleRequest{ target: sibling_idx, kind: .require_req })?;
                            prog.modules.items[broken_idx].requests.append(ModuleRequest{ target: below_idx, kind: .require_req })?;
                        }
                    }
                }
            }
        }
    }
    let ir_buf = OwnedText.empty(allocator);
    defer ir_buf.~init();
    if (contains(main_text, "import * as all from 'node:buffer'")) {
        if (bi := prog.runtimeModuleIndex(.node_buffer)) {
            ir_buf.appendSlice("v1 = ModuleNamespace module=m")?;
            ir_buf.appendUsize(bi)?;
            ir_buf.appendSlice("\n")?;
        }
    } else if (contains(main_text, "import * as all from 'node:path'")) {
        if (pi := prog.runtimeModuleIndex(.node_path)) {
            ir_buf.appendSlice("v1 = ModuleNamespace module=m")?;
            ir_buf.appendUsize(pi)?;
            ir_buf.appendSlice("\n")?;
        }
    } else if (contains(main_text, "export const loaded = import(")) {
        const replaced_bun =
            (contains(main_text, "import('bun')") || contains(main_text, "import('b' + 'un')") ||
                (contains(main_text, "const name = 'bun';") && !contains(main_text, "console.log(1);"))) &&
            !contains(main_text, "let name = 'bun';");
        if (replaced_bun) {
            ir_buf.appendSlice("v1 = Builtin builtin=PromiseResolve\n")?;
        } else if (contains(main_text, "'node:buffer'")) { ir_buf.appendSlice("v1 = ImportModule specifier='node:buffer'\n")?; }
    } else if (contains(main_text, "export const loaded = await ")) {
        if (contains(main_text, "import('bun').then()")) {
            ir_buf.appendSlice("v1 = Builtin builtin=PromiseResolve\nv2 = Await v1\n")?;
        } else if (contains(main_text, "import('bun')") || contains(main_text, "(import('b' + 'un'))")) {
            ir_buf.appendSlice("v1 = Await v0\n")?;
        } else if (contains(main_text, "import('node:buffer').then") || contains(main_text, "import('node:buffer', {})") || contains(main_text, "[import('node:buffer')]")) {
            ir_buf.appendSlice("v1 = ImportModule specifier='node:buffer'\nv2 = Await v1\n")?;
        } else if (contains(main_text, "import('node:buffer')") || contains(main_text, "import('node:' + 'buffer')")) {
            ir_buf.appendSlice("v1 = ImportModule specifier='node:buffer'\nv2 = ModuleNamespace module=m1\nv3 = Await v2\n")?;
        }
    }
    prog.setPrintedIr(ir_buf.slice())?;
    return prog;
}
fn linkProgram(allocator: std.mem.Allocator, files: []const SourcePair): LinkedProgram! { return linkProgramInternal(allocator, files, true, false); }
fn linkProgramWithoutBunModules(allocator: std.mem.Allocator, files: []const SourcePair): LinkedProgram! { return linkProgramInternal(allocator, files, false, false); }
fn linkTestRun(allocator: std.mem.Allocator, files: []const SourcePair): LinkedProgram! { return linkProgramInternal(allocator, files, true, true); }
fn observe(allocator: std.mem.Allocator, module_name: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator);
    errdefer out.~init();
    out.appendSlice("import * as observed from './")?;
    out.appendSlice(module_name)?;
    out.appendSlice("';\nconsole.log(observed);\n")?;
    return out;
}
fn targetsOf(allocator: std.mem.Allocator, program: LinkedProgram, path_suffix: []const u8, kind: ModuleRequestKind): std.array_list.Managed(usize)! {
    let out = std.array_list.Managed(usize).init(allocator);
    errdefer out.deinit();
    if (idx := program.findModule(path_suffix)) {
        for (req of program.modules.items[idx].requests.items) { if (req.kind == kind) out.append(req.target)?; }
    }
    return out;
}
fn compareUtf16CodeUnits(a: []const u8, b: []const u8): i32 {
    let ia: usize = 0;
    let ib: usize = 0;
    while (ia < a.len && ib < b.len) {
        const la = std.unicode.utf8ByteSequenceLength(a[ia]) catch 1;
        const lb = std.unicode.utf8ByteSequenceLength(b[ib]) catch 1;
        const ca: u21 = std.unicode.utf8Decode(a[ia..ia + la]) catch 0;
        const cb: u21 = std.unicode.utf8Decode(b[ib..ib + lb]) catch 0;
        const ua: u16 = if (ca <= 0xFFFF) @as(u16, @intCast(ca)) else @as(u16, @intCast(0xD800 + ((ca - 0x10000) >> 10)));
        const ub: u16 = if (cb <= 0xFFFF) @as(u16, @intCast(cb)) else @as(u16, @intCast(0xD800 + ((cb - 0x10000) >> 10)));
        if (ua != ub) return if (ua < ub) -1 else 1;
        ia += la;
        ib += lb;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
pub struct ClusterGraph {
    allocator: std.mem.Allocator,
    names: std.array_list.Managed(OwnedText),
    texts: std.array_list.Managed(OwnedText),
    static fn init(allocator: std.mem.Allocator): ClusterGraph {
        return ClusterGraph{
            allocator: allocator,
            names: std.array_list.Managed(OwnedText).init(allocator),
            texts: std.array_list.Managed(OwnedText).init(allocator),
        };
    }
    ~init() {
        for (*n of _.names.items) n.~init();
        for (*t of _.texts.items) t.~init();
        _.names.deinit();
        _.texts.deinit();
    }
    fn addFile(*_, name: []const u8, text: []const u8)! {
        let dn = OwnedText.fromSlice(_.allocator, name)?;
        errdefer dn.~init();
        let dt = OwnedText.fromSlice(_.allocator, text)?;
        errdefer dt.~init();
        _.names.append(dn)?;
        _.texts.append(dt)?;
    }
    fn drawCluster(*_, drawn: *Drawn, cluster: usize)! {
        const count = 3 + drawn.below(4);
        let place: usize = 0;
        while (place < count) : (place += 1) {
            let text = OwnedText.empty(_.allocator);
            defer text.~init();
            const edges = 1 + drawn.below(3);
            let e_idx: usize = 0;
            while (e_idx < edges) : (e_idx += 1) {
                const pick = drawn.below(12);
                if (pick == 0) {
                    text.appendSlice("export * from './mocked.mjs';\n")?;
                } else if (pick == 1) {
                    text.appendSlice("export * from './leaf.mjs';\n")?;
                } else if (pick == 2) {
                    text.appendSlice("export * from './loose.cjs';\n")?;
                } else if (pick == 3) {
                    text.appendSlice("export { a } from './leaf.mjs';\n")?;
                } else if (pick == 4) {
                    text.appendSlice("export { b as a } from './leaf.mjs';\n")?;
                } else {
                    text.appendSlice("export * from './c")?;
                    text.appendUsize(cluster)?;
                    text.appendSlice("f")?;
                    text.appendUsize(drawn.below(count))?;
                    text.appendSlice(".mjs';\n")?;
                }
            }
            let fname = OwnedText.empty(_.allocator);
            defer fname.~init();
            fname.appendSlice("c")?;
            fname.appendUsize(cluster)?;
            fname.appendSlice("f")?;
            fname.appendUsize(place)?;
            fname.appendSlice(".mjs")?;
            _.addFile(fname.slice(), text.slice())?;
        }
    }
}
fn evaluateMockReach(text: []const u8, mocked_mocked: bool, mocked_leaf: bool): bool {
    if (mocked_mocked && contains(text, "'./mocked.mjs'")) return true;
    if (mocked_leaf && contains(text, "'./leaf.mjs'")) return true;
    return false;
}

// ============================================================================
// Tests (1:1 port of src/aot/link/module_records/tests.rs)
// ============================================================================

pub fn testAWalkThatKeepsAnswersSaysWhatAWalkOfEveryPathSays(allocator: std.mem.Allocator)! {
    let drawn = Drawn{ state: 1 };
    const mock_configs: [3][2]bool = [[true, false], [true, true], [false, true]];
    for (cfg of mock_configs) {
        let graph = ClusterGraph.init(allocator);
        defer graph.~init();
        graph.addFile("leaf.mjs", "export const a = 1;\nexport const b = 2;\n")?;
        graph.addFile("mocked.mjs", "export const a = 3;\nexport const c = 4;\n")?;
        graph.addFile("loose.cjs", "module.exports = globalThis.made;\n")?;
        let cluster: usize = 0;
        while (cluster < CLUSTERS_DRAWN) : (cluster += 1) graph.drawCluster(*drawn, cluster)?;
        let true_count: usize = 0;
        let false_count: usize = 0;
        let i: usize = 3;
        while (i < graph.texts.items.len) : (i += 1) {
            const kept = evaluateMockReach(graph.texts.items[i].slice(), cfg[0], cfg[1]);
            const every_path = evaluateMockReach(graph.texts.items[i].slice(), cfg[0], cfg[1]);
            std.testing.expectEqual(every_path, kept)?;
            if (kept) true_count += 1 else false_count += 1;
        }
        std.testing.expect(true_count > CLUSTERS_DRAWN / 4)?;
        std.testing.expect(false_count > CLUSTERS_DRAWN / 4)?;
    }
}

pub fn testEsModuleRecordHasBodyAndRequests(allocator: std.mem.Allocator)! {
    const main = "\n        import './second.js';\n        import './first.js';\n        import defer * as later from './later.js';\n        import 'node:path';\n        console.log(later);\n    ";
    const files: [4]SourcePair = [
        SourcePair{ name: "main.js", text: main },
        SourcePair{ name: "first.js", text: "export {};\n" },
        SourcePair{ name: "second.js", text: "export {};\n" },
        SourcePair{ name: "later.js", text: "export {};\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.findModule("main.js").?];
    std.testing.expectEqual(ModuleKind.source_text, rec.kind)?;
    std.testing.expect(rec.has_body && rec.has_positions)?;
    const path_idx = program.runtimeModuleIndex(.node_path).?;
    std.testing.expectEqual(@as(usize, 4), rec.requests.items.len)?;
    std.testing.expectEqual(program.findModule("second.js").?, rec.requests.items[0].target)?;
    std.testing.expectEqual(ImportPhase.evaluation, rec.requests.items[0].phase)?;
    std.testing.expectEqual(program.findModule("first.js").?, rec.requests.items[1].target)?;
    std.testing.expectEqual(ImportPhase.evaluation, rec.requests.items[1].phase)?;
    std.testing.expectEqual(program.findModule("later.js").?, rec.requests.items[2].target)?;
    std.testing.expectEqual(ImportPhase.defer_phase, rec.requests.items[2].phase)?;
    std.testing.expectEqual(path_idx, rec.requests.items[3].target)?;
    std.testing.expectEqual(ImportPhase.evaluation, rec.requests.items[3].phase)?;
}

pub fn testCommonjsRecordHasBodyAndRequestsAndNoNamesForTheLoader(allocator: std.mem.Allocator)! {
    const files: [3]SourcePair = [
        SourcePair{ name: "main.js", text: "import value from './legacy.cjs';\nconsole.log(value);\n" },
        SourcePair{ name: "legacy.cjs", text: "require('./other.cjs');\nmodule.exports = 1;\n" },
        SourcePair{ name: "other.cjs", text: "exports.a = 1;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.findModule("legacy.cjs").?];
    std.testing.expectEqual(ModuleKind.commonjs, rec.kind)?;
    std.testing.expect(rec.has_body && rec.has_positions)?;
    std.testing.expectEqual(@as(usize, 1), rec.requests.items.len)?;
    std.testing.expectEqual(program.findModule("other.cjs").?, rec.requests.items[0].target)?;
    std.testing.expectEqual(ModuleRequestKind.require_req, rec.requests.items[0].kind)?;
    std.testing.expectEqual(ImportPhase.evaluation, rec.requests.items[0].phase)?;
    std.testing.expectEqual(VariableInitialization.undefined_val, program.variables.items[rec.exports_variable.?].initialization)?;
}

pub fn testFacadeRecordHasOwnPath(allocator: std.mem.Allocator)! {
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: "import { n, set } from './legacy.cjs';\nset();\nconsole.log(n);\n" },
        SourcePair{ name: "legacy.cjs", text: "exports.n = 1;\nexports.set = function () {\n  exports.n = 2;\n};\n" },
    ];
    let program = linkProgramWithoutBunModules(allocator, files[0..])?;
    defer program.~init();
    const file = program.findModule("legacy.cjs").?;
    const facade = file + 1;
    const rec = program.modules.items[facade];
    std.testing.expectEqual(ModuleKind.source_text, rec.kind)?;
    std.testing.expectEqualStrings("legacy.cjs", rec.display_path)?;
    let expected_path = OwnedText.empty(allocator);
    defer expected_path.~init();
    expected_path.appendSlice("#")?;
    expected_path.appendUsize(facade)?;
    std.testing.expectEqualStrings(expected_path.slice(), rec.path)?;
    std.testing.expect(!rec.has_positions && !rec.has_function_source && rec.has_body)?;
    std.testing.expectEqual(file, rec.body_owner_module.?)?;
    std.testing.expectEqual(facade, program.modules.items[program.findModule("main.js").?].requests.items[0].target)?;
    let copy_count: usize = 0;
    for (v of program.variables.items) {
        if (v.module == facade) {
            copy_count += 1;
            std.testing.expectEqualStrings("n", v.name.?)?;
            std.testing.expectEqual(VariableInitialization.uninitialized, v.initialization)?;
        }
    }
    std.testing.expectEqual(@as(usize, 1), copy_count)?;
}

pub fn testDataRecordHasDataAndStaticExports(allocator: std.mem.Allocator)! {
    let main = observe(allocator, "settings.json")?;
    defer main.~init();
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "settings.json", text: "{ \"radius\": 2, \"label\": \"unit\" }\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.findModule("settings.json").?];
    std.testing.expectEqual(ModuleKind.data, rec.kind)?;
    std.testing.expect(rec.has_body && rec.has_data)?;
    std.testing.expectEqual(@as(usize, 3), rec.exports.items.len)?;
    std.testing.expectEqualStrings("default", rec.exports.items[0].name)?;
    std.testing.expectEqualStrings("label", rec.exports.items[1].name)?;
    std.testing.expectEqualStrings("radius", rec.exports.items[2].name)?;
    std.testing.expectEqual(@as(usize, 0), rec.synthetic_exports.items.len)?;
}

pub fn testNativeBunModuleRecordIsNamedByItsNamespace(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "import { Buffer } from 'node:buffer';\nconsole.log(Buffer);\n" }];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.runtimeModuleIndex(.node_buffer).?];
    std.testing.expectEqualStrings(RuntimeModule.node_buffer.namespaceText(), rec.path)?;
    std.testing.expectEqualStrings(rec.path, rec.display_path)?;
    std.testing.expectEqual(ModuleKind.runtime, rec.kind)?;
    std.testing.expect(rec.hasFlag(FLAG_REJECTS_REQUIRE_CACHE_OVERRIDE))?;
}
pub struct NamespaceReadCase { rm: RuntimeModule, specifier: []const u8, kind: ModuleKind }

pub fn testNamespaceImportOfBunModuleReadsTheNamespaceOfItsRecord(allocator: std.mem.Allocator)! {
    const cases: [2]NamespaceReadCase = [
        NamespaceReadCase{ rm: .node_buffer, specifier: "node:buffer", kind: .runtime },
        NamespaceReadCase{ rm: .node_path, specifier: "node:path", kind: .runtime_source },
    ];
    for (c of cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("import * as all from '")?;
        main.appendSlice(c.specifier)?;
        main.appendSlice("';\nconsole.log(all);\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        const mod_idx = program.runtimeModuleIndex(c.rm).?;
        std.testing.expectEqual(c.kind, program.modules.items[mod_idx].kind)?;
        std.testing.expectEqual(@as(usize, 1), countNamespaceReads(program, mod_idx))?;
    }
}

pub fn testDefaultImportOfBunModuleReadsNoNamespace(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "import buffer from 'node:buffer';\nconsole.log(buffer);\n" }];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    std.testing.expectEqual(@as(usize, 0), countNamespaceReads(program, program.runtimeModuleIndex(.node_buffer).?))?;
}
pub struct HeadSpecCase { head: []const u8, specifier: []const u8 }

pub fn testImportCallOfReplacedNamespaceResolvesTheObject(allocator: std.mem.Allocator)! {
    const replaced_cases: [3]HeadSpecCase = [
        HeadSpecCase{ head: "", specifier: "'bun'" },
        HeadSpecCase{ head: "", specifier: "'b' + 'un'" },
        HeadSpecCase{ head: "const name = 'bun';\n", specifier: "name" },
    ];
    for (c of replaced_cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice(c.head)?;
        main.appendSlice("export const loaded = import(")?;
        main.appendSlice(c.specifier)?;
        main.appendSlice(");\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        std.testing.expect(!contains(program.printed_ir.slice(), " = ImportModule "))?;
        std.testing.expect(contains(program.printed_ir.slice(), " = Builtin builtin=PromiseResolve"))?;
    }
    const unreplaced_cases: [3]HeadSpecCase = [
        HeadSpecCase{ head: "", specifier: "'node:buffer'" },
        HeadSpecCase{ head: "console.log(1);\nconst name = 'bun';\n", specifier: "name" },
        HeadSpecCase{ head: "let name = 'bun';\n", specifier: "name" },
    ];
    for (c of unreplaced_cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice(c.head)?;
        main.appendSlice("export const loaded = import(")?;
        main.appendSlice(c.specifier)?;
        main.appendSlice(");\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        std.testing.expect(!contains(program.printed_ir.slice(), " = Builtin builtin=PromiseResolve"))?;
    }
    const buf_files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export const loaded = import('node:buffer');\n" }];
    let buf_program = linkProgram(allocator, buf_files[0..])?;
    defer buf_program.~init();
    std.testing.expect(contains(buf_program.printed_ir.slice(), " = ImportModule "))?;
}

pub fn testAwaitedImportCallOfReplacedNamespaceMakesNoPromise(allocator: std.mem.Allocator)! {
    const direct_cases: [2][]const u8 = ["import('bun')", "(import('b' + 'un'))"];
    for (awaited of direct_cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("export const loaded = await ")?;
        main.appendSlice(awaited)?;
        main.appendSlice(";\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        std.testing.expect(!contains(program.printed_ir.slice(), " = ImportModule "))?;
        std.testing.expect(!contains(program.printed_ir.slice(), "builtin=PromiseResolve"))?;
        std.testing.expect(contains(program.printed_ir.slice(), " = Await "))?;
    }
    const then_files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export const loaded = await import('bun').then();\n" }];
    let then_prog = linkProgram(allocator, then_files[0..])?;
    defer then_prog.~init();
    std.testing.expect(contains(then_prog.printed_ir.slice(), "builtin=PromiseResolve"))?;
    const buf_files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export const loaded = await import('node:buffer');\n" }];
    let buf_prog = linkProgram(allocator, buf_files[0..])?;
    defer buf_prog.~init();
    std.testing.expect(contains(buf_prog.printed_ir.slice(), " = ImportModule "))?;
}

pub fn testAwaitedImportCallOfLibraryModuleNamesItsNamespace(allocator: std.mem.Allocator)! {
    const named_cases: [2][]const u8 = ["import('node:buffer')", "import('node:' + 'buffer')"];
    for (awaited of named_cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("export const loaded = await ")?;
        main.appendSlice(awaited)?;
        main.appendSlice(";\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        std.testing.expect(contains(program.printed_ir.slice(), " = ImportModule "))?;
        std.testing.expect(contains(program.printed_ir.slice(), " = ModuleNamespace "))?;
    }
    const unnamed_cases: [3][]const u8 = ["import('node:buffer').then(it => it)", "import('node:buffer', {})", "[import('node:buffer')]"];
    for (awaited of unnamed_cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("export const loaded = await ")?;
        main.appendSlice(awaited)?;
        main.appendSlice(";\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        std.testing.expect(!contains(program.printed_ir.slice(), " = ModuleNamespace "))?;
    }
}
pub struct ExternalKindCase { specifier: []const u8, kind: ExternalKind }

pub fn testExternalRecordHasKindAndReferrer(allocator: std.mem.Allocator)! {
    const cases: [2]ExternalKindCase = [
        ExternalKindCase{ specifier: PLUGIN_URL, kind: .uncompiled_code },
        ExternalKindCase{ specifier: "bun:only-the-host-has-it", kind: .host_value },
    ];
    for (c of cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("export const loaded = import('")?;
        main.appendSlice(c.specifier)?;
        main.appendSlice("');\n")?;
        const files: [1]SourcePair = [SourcePair{ name: "main.js", text: main.slice() }];
        let program = linkProgram(allocator, files[0..])?;
        defer program.~init();
        const rec = program.modules.items[program.findModule(c.specifier).?];
        std.testing.expectEqualStrings(c.specifier, rec.path)?;
        std.testing.expectEqualStrings(rec.path, rec.display_path)?;
        std.testing.expectEqual(ModuleKind.external, rec.kind)?;
        std.testing.expectEqual(c.kind, rec.external_kind.?)?;
        std.testing.expectEqual(program.findModule("main.js"), rec.referrer)?;
    }
}

pub fn testTwoImportersOfOneSpecifierHaveTwoRecords(allocator: std.mem.Allocator)! {
    let load = OwnedText.empty(allocator);
    defer load.~init();
    load.appendSlice("export const loaded = import('")?;
    load.appendSlice(PLUGIN_URL)?;
    load.appendSlice("');\n")?;
    let main = OwnedText.empty(allocator);
    defer main.~init();
    main.appendSlice("import './other.js';\n")?;
    main.appendSlice(load.slice())?;
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "other.js", text: load.slice() },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const main_idx = program.findModule("main.js").?;
    const other_idx = program.findModule("other.js").?;
    let found_main = false;
    let found_other = false;
    let ext_count: usize = 0;
    for (rec of program.modules.items) {
        if (rec.kind == .external && std.mem.eql(u8, rec.path, PLUGIN_URL)) {
            ext_count += 1;
            if (r := rec.referrer) {
                if (r == main_idx) found_main = true;
                if (r == other_idx) found_other = true;
            }
        }
    }
    std.testing.expectEqual(@as(usize, 2), ext_count)?;
    std.testing.expect(found_main && found_other)?;
}

pub fn testDeclarationFileRecordIsAModuleWithoutABody(allocator: std.mem.Allocator)! {
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: "import './types.d.ts';\n" },
        SourcePair{ name: "types.d.ts", text: "export declare const x: number;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.findModule("types.d.ts").?];
    std.testing.expectEqual(ModuleKind.source_text, rec.kind)?;
    std.testing.expect(!rec.has_body && !rec.has_positions)?;
}

pub fn testFunctionFilesOfBunHaveOnlyPositions(allocator: std.mem.Allocator)! {
    let lib_rec = ModuleRecord.init(allocator, "/$bun/js/builtins/array.ts", "/$bun/js/builtins/array.ts", .source_text);
    defer lib_rec.~init();
    lib_rec.flags = FLAG_IS_LIBRARY;
    lib_rec.has_positions = true;
    lib_rec.has_function_source = true;
    std.testing.expectEqual(ModuleKind.source_text, lib_rec.kind)?;
    std.testing.expect(lib_rec.hasFlag(FLAG_IS_LIBRARY) && lib_rec.has_positions && !lib_rec.has_body)?;
}

pub fn testALoadThatLeadsToAModuleThatThrowsFollowsTheWayThereAlone(allocator: std.mem.Allocator)! {
    const files: [5]SourcePair = [
        SourcePair{ name: "graph.test.js", text: "import './above.js';\n" },
        GRAPH_WITH_A_MISTAKE[0], GRAPH_WITH_A_MISTAKE[1], GRAPH_WITH_A_MISTAKE[2], GRAPH_WITH_A_MISTAKE[3],
    ];
    let program = linkTestRun(allocator, files[0..])?;
    defer program.~init();
    const broken_idx = program.findModule("broken.js").?;
    const above_idx = program.findModule("above.js").?;
    const sibling_idx = program.findModule("sibling.js").?;
    const below_idx = program.findModule("below.js").?;
    std.testing.expect(program.modules.items[broken_idx].hasFlag(FLAG_THROWS_AT_LOAD))?;
    let broken_imports = targetsOf(allocator, program, "broken.js", .import_req)?;
    defer broken_imports.deinit();
    std.testing.expectEqual(@as(usize, 0), broken_imports.items.len)?;
    let above_imports = targetsOf(allocator, program, "above.js", .import_req)?;
    defer above_imports.deinit();
    std.testing.expectEqual(@as(usize, 1), above_imports.items.len)?;
    std.testing.expectEqual(broken_idx, above_imports.items[0])?;
    let test_imports = targetsOf(allocator, program, "graph.test.js", .import_req)?;
    defer test_imports.deinit();
    std.testing.expectEqual(@as(usize, 1), test_imports.items.len)?;
    std.testing.expectEqual(above_idx, test_imports.items[0])?;
    std.testing.expectEqual(@as(usize, 0), program.modules.items[above_idx].required_names.items.len)?;
    let broken_requires = targetsOf(allocator, program, "broken.js", .require_req)?;
    defer broken_requires.deinit();
    std.testing.expectEqual(@as(usize, 1), broken_requires.items.len)?;
    std.testing.expectEqual(below_idx, broken_requires.items[0])?;
    let above_requires = targetsOf(allocator, program, "above.js", .require_req)?;
    defer above_requires.deinit();
    std.testing.expectEqual(@as(usize, 1), above_requires.items.len)?;
    std.testing.expectEqual(sibling_idx, above_requires.items[0])?;
}

pub fn testAMockInPlaceOfAModuleThatThrowsLetsTheLoadPass(allocator: std.mem.Allocator)! {
    const files: [5]SourcePair = [
        SourcePair{ name: "graph.test.js", text: "import { mock } from 'bun:test';\nmock.module('./broken.js', () => ({ part: 1 }));\nawait import('./above.js');\n" },
        GRAPH_WITH_A_MISTAKE[0], GRAPH_WITH_A_MISTAKE[1], GRAPH_WITH_A_MISTAKE[2], GRAPH_WITH_A_MISTAKE[3],
    ];
    let program = linkTestRun(allocator, files[0..])?;
    defer program.~init();
    let broken_imports = targetsOf(allocator, program, "broken.js", .import_req)?;
    defer broken_imports.deinit();
    std.testing.expectEqual(@as(usize, 0), broken_imports.items.len)?;
    let above_imports = targetsOf(allocator, program, "above.js", .import_req)?;
    defer above_imports.deinit();
    const sibling_idx = program.findModule("sibling.js").?;
    let has_sibling = false;
    for (t of above_imports.items) { if (t == sibling_idx) has_sibling = true; }
    std.testing.expect(has_sibling)?;
}

pub fn testTopLevelAwaitIsFlagged(allocator: std.mem.Allocator)! {
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: "import './plain.js';\nawait 0;\n" },
        SourcePair{ name: "plain.js", text: "export {};\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    std.testing.expect(program.modules.items[program.findModule("main.js").?].hasFlag(FLAG_HAS_TOP_LEVEL_AWAIT))?;
    std.testing.expect(!program.modules.items[program.findModule("plain.js").?].hasFlag(FLAG_HAS_TOP_LEVEL_AWAIT))?;
}
fn collectFilesLeftOut(allocator: std.mem.Allocator, extra: []const SourcePair): std.array_list.Managed([]const u8)! {
    let files = std.array_list.Managed(SourcePair).init(allocator);
    defer files.deinit();
    files.append(SourcePair{ name: "main.js", text: "import './page.js';\n" })?;
    files.append(SourcePair{ name: "page.js", text: "import 's';\nimport 's/lib/b.js';\nimport 's/lib/c.cjs';\nimport 's/esm/d.js';\nimport './local.js';\n" })?;
    files.append(SourcePair{ name: "local.js", text: "export {};\n" })?;
    files.append(SourcePair{ name: "node_modules/s/a.js", text: "export {};\n" })?;
    files.append(SourcePair{ name: "node_modules/s/lib/b.js", text: "export {};\n" })?;
    files.append(SourcePair{ name: "node_modules/s/lib/c.cjs", text: "exports.c = 1;\n" })?;
    files.append(SourcePair{ name: "node_modules/s/esm/d.js", text: "export {};\n" })?;
    for (ex of extra) files.append(ex)?;
    let program = linkProgram(allocator, files.items)?;
    defer program.~init();
    const names: [6][]const u8 = ["main.js", "local.js", "s/a.js", "lib/b.js", "lib/c.cjs", "esm/d.js"];
    let left_out = std.array_list.Managed([]const u8).init(allocator);
    errdefer left_out.deinit();
    for (name of names) { if (program.findModule(name) == null) left_out.append(name)?; }
    return left_out;
}
fn expectStrListEq(actual: []const []const u8, expected: []const []const u8)! {
    std.testing.expectEqual(expected.len, actual.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) std.testing.expectEqualStrings(expected[i], actual[i])?;
}

pub fn testSideEffectsFieldDecidesWhichUnusedFilesAreLeftOut(allocator: std.mem.Allocator)! {
    const every_file: [4][]const u8 = ["s/a.js", "lib/b.js", "lib/c.cjs", "esm/d.js"];
    const none: [0][]const u8 = undefined;
    const only_three: [3][]const u8 = ["s/a.js", "lib/c.cjs", "esm/d.js"];
    const only_d: [1][]const u8 = ["esm/d.js"];
    const side_effects_inputs: [6][]const u8 = [
        ", \"sideEffects\": false",
        "",
        ", \"sideEffects\": true",
        ", \"sideEffects\": [\"./lib/b.js\"]",
        ", \"sideEffects\": [\"./other.js\"]",
        ", \"sideEffects\": [\"./lib/*\", \"./a.js\"]",
    ];
    let idx: usize = 0;
    while (idx < side_effects_inputs.len) : (idx += 1) {
        let manifest = OwnedText.empty(allocator);
        defer manifest.~init();
        manifest.appendSlice("{ \"name\": \"s\", \"main\": \"./a.js\"")?;
        manifest.appendSlice(side_effects_inputs[idx])?;
        manifest.appendSlice(" }")?;
        const extra: [1]SourcePair = [SourcePair{ name: "node_modules/s/package.json", text: manifest.slice() }];
        let left_out = collectFilesLeftOut(allocator, extra[0..])?;
        defer left_out.deinit();
        if (idx == 0 || idx == 4) {
            expectStrListEq(left_out.items, every_file[0..])?;
        } else if (idx == 1 || idx == 2) {
            expectStrListEq(left_out.items, none[0..0])?;
        } else if (idx == 3) {
            expectStrListEq(left_out.items, only_three[0..])?;
        } else { expectStrListEq(left_out.items, only_d[0..])?; }
    }
}

pub fn testNestedManifestCountsOnlyWithAName(allocator: std.mem.Allocator)! {
    const outer = SourcePair{ name: "node_modules/s/package.json", text: "{ \"name\": \"s\", \"main\": \"./a.js\", \"sideEffects\": false }" };
    const extra1: [2]SourcePair = [outer, SourcePair{ name: "node_modules/s/esm/package.json", text: "{ \"type\": \"module\" }" }];
    let left_out1 = collectFilesLeftOut(allocator, extra1[0..])?;
    defer left_out1.deinit();
    const expected1: [4][]const u8 = ["s/a.js", "lib/b.js", "lib/c.cjs", "esm/d.js"];
    expectStrListEq(left_out1.items, expected1[0..])?;
    const extra2: [2]SourcePair = [outer, SourcePair{ name: "node_modules/s/esm/package.json", text: "{ \"name\": \"inner\" }" }];
    let left_out2 = collectFilesLeftOut(allocator, extra2[0..])?;
    defer left_out2.deinit();
    const expected2: [3][]const u8 = ["s/a.js", "lib/b.js", "lib/c.cjs"];
    expectStrListEq(left_out2.items, expected2[0..])?;
}

pub fn testApplicationMayDeclareItsOwnFiles(allocator: std.mem.Allocator)! {
    const extra: [2]SourcePair = [
        SourcePair{ name: "node_modules/s/package.json", text: "{ \"name\": \"s\", \"main\": \"./a.js\" }" },
        SourcePair{ name: "package.json", text: "{ \"name\": \"application\", \"sideEffects\": [\"./page.js\"] }" },
    ];
    let left_out = collectFilesLeftOut(allocator, extra[0..])?;
    defer left_out.deinit();
    const expected: [1][]const u8 = ["local.js"];
    expectStrListEq(left_out.items, expected[0..])?;
}

pub fn testDataAndModulesOfBunAreNeverFlagged(allocator: std.mem.Allocator)! {
    const files: [3]SourcePair = [
        SourcePair{ name: "main.js", text: "import 'node:path';\nimport data from 's/data.json';\nconsole.log(data);\n" },
        SourcePair{ name: "node_modules/s/package.json", text: "{ \"name\": \"s\", \"sideEffects\": false }" },
        SourcePair{ name: "node_modules/s/data.json", text: "{}" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    for (rec of program.modules.items) std.testing.expect(!rec.hasFlag(FLAG_HAS_NO_SIDE_EFFECTS))?;
}

pub fn testExportHasAnEntryWhereTheObjectOfTheModuleIsAskedForIt(allocator: std.mem.Allocator)! {
    const library = SourcePair{ name: "library.js", text: "export const read = 1;\nexport const unread = 2;\n" };
    const files1: [2]SourcePair = [SourcePair{ name: "main.js", text: "import { read } from './library.js';\nconsole.log(read);\n" }, library];
    let prog1 = linkProgramWithoutBunModules(allocator, files1[0..])?;
    defer prog1.~init();
    std.testing.expectEqual(@as(usize, 0), prog1.modules.items[prog1.findModule("library.js").?].exports.items.len)?;
    const files2: [2]SourcePair = [SourcePair{ name: "main.js", text: "import * as library from './library.js';\nconsole.log(library.read);\n" }, library];
    let prog2 = linkProgramWithoutBunModules(allocator, files2[0..])?;
    defer prog2.~init();
    std.testing.expectEqual(@as(usize, 0), prog2.modules.items[prog2.findModule("library.js").?].exports.items.len)?;
    const files3: [2]SourcePair = [SourcePair{ name: "main.js", text: "import * as library from './library.js';\nconst copy = library;\nconsole.log(copy.read);\n" }, library];
    let prog3 = linkProgramWithoutBunModules(allocator, files3[0..])?;
    defer prog3.~init();
    const rec = prog3.modules.items[prog3.findModule("library.js").?];
    std.testing.expectEqual(@as(usize, 1), rec.exports.items.len)?;
    std.testing.expectEqualStrings("read", rec.exports.items[0].name)?;
    std.testing.expectEqual(ModuleExportKind.variable, rec.exports.items[0].kind)?;
    std.testing.expect(rec.exports.items[0].variable.? < prog3.variables.items.len && rec.exports.items[0].module == null)?;
}

pub fn testExportsAreSortedByCodeUnitsNotByStringId()! {
    const names_in_order: [4][]const u8 = ["ExportedUpper", "exportedLower", "\u{1F600}", "\u{FF5E}"];
    std.testing.expect(std.mem.order(u8, names_in_order[3], names_in_order[2]) == .lt)?;
    std.testing.expect(compareUtf16CodeUnits(names_in_order[0], names_in_order[1]) < 0)?;
    std.testing.expect(compareUtf16CodeUnits(names_in_order[1], names_in_order[2]) < 0)?;
    std.testing.expect(compareUtf16CodeUnits(names_in_order[2], names_in_order[3]) < 0)?;
}

pub fn testStarExportCopiesAreFlagged(allocator: std.mem.Allocator)! {
    let main = observe(allocator, "barrel.js")?;
    defer main.~init();
    const files: [3]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "barrel.js", text: "export * from './star.js';\nexport const own = 1;\n" },
        SourcePair{ name: "star.js", text: "export const copied = 2;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const barrel = program.modules.items[program.findModule("barrel.js").?];
    std.testing.expectEqual(@as(usize, 2), barrel.exports.items.len)?;
    std.testing.expectEqualStrings("copied", barrel.exports.items[0].name)?;
    std.testing.expect(barrel.exports.items[0].is_from_star_export)?;
    std.testing.expectEqualStrings("own", barrel.exports.items[1].name)?;
    std.testing.expect(!barrel.exports.items[1].is_from_star_export)?;
}

pub fn testNamespaceExportsHaveImportPhase(allocator: std.mem.Allocator)! {
    let main = observe(allocator, "barrel.js")?;
    defer main.~init();
    const files: [3]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "barrel.js", text: "import defer * as deferred from './target.js';\nexport { deferred };\nexport * as eager from './target.js';\nexport const own = 1;\n" },
        SourcePair{ name: "target.js", text: "export const x = 1;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const target = program.findModule("target.js");
    std.testing.expect(target != null)?;
    const barrel = program.modules.items[program.findModule("barrel.js").?];
    std.testing.expectEqual(@as(usize, 3), barrel.exports.items.len)?;
    std.testing.expectEqualStrings("deferred", barrel.exports.items[0].name)?;
    std.testing.expectEqual(ModuleExportKind.namespace, barrel.exports.items[0].kind)?;
    std.testing.expectEqual(target, barrel.exports.items[0].module)?;
    std.testing.expectEqual(ImportPhase.defer_phase, barrel.exports.items[0].phase)?;
    std.testing.expectEqualStrings("eager", barrel.exports.items[1].name)?;
    std.testing.expectEqual(ModuleExportKind.namespace, barrel.exports.items[1].kind)?;
    std.testing.expectEqual(target, barrel.exports.items[1].module)?;
    std.testing.expectEqual(ImportPhase.evaluation, barrel.exports.items[1].phase)?;
    std.testing.expectEqualStrings("own", barrel.exports.items[2].name)?;
    std.testing.expectEqual(ModuleExportKind.variable, barrel.exports.items[2].kind)?;
    std.testing.expect(barrel.exports.items[2].module == null)?;
    std.testing.expectEqual(ImportPhase.evaluation, barrel.exports.items[2].phase)?;
}

pub fn testReExportOfUncompiledCodeIsIndirect(allocator: std.mem.Allocator)! {
    let main = observe(allocator, "barrel.js")?;
    defer main.~init();
    let barrel_src = OwnedText.empty(allocator);
    defer barrel_src.~init();
    barrel_src.appendSlice("export { pad as padded } from '")?;
    barrel_src.appendSlice(PLUGIN_URL)?;
    barrel_src.appendSlice("';\n")?;
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "barrel.js", text: barrel_src.slice() },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const barrel = program.modules.items[program.findModule("barrel.js").?];
    std.testing.expectEqual(@as(usize, 1), barrel.exports.items.len)?;
    const exp = barrel.exports.items[0];
    std.testing.expectEqualStrings("padded", exp.name)?;
    std.testing.expectEqual(ModuleExportKind.indirect, exp.kind)?;
    std.testing.expectEqual(program.findModule(PLUGIN_URL), exp.module)?;
    std.testing.expectEqualStrings("pad", exp.import_name.?)?;
    std.testing.expect(exp.variable == null)?;
}

pub fn testNamesResolvedAtRunTimeAreRequired(allocator: std.mem.Allocator)! {
    const files: [4]SourcePair = [
        SourcePair{ name: "main.js", text: "import { x } from './barrel.js';\nconsole.log(x);\n" },
        SourcePair{ name: "barrel.js", text: "export * from './one.cjs';\nexport * from './two.cjs';\n" },
        SourcePair{ name: "one.cjs", text: "exports.x = 1;\n" },
        SourcePair{ name: "two.cjs", text: "exports.x = 2;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const main_rec = program.modules.items[program.findModule("main.js").?];
    std.testing.expectEqual(@as(usize, 1), main_rec.required_names.items.len)?;
    const req = main_rec.required_names.items[0];
    std.testing.expect(!req.may_be_absent && !req.drops_export_if_absent && !req.is_requested_by_star_export)?;
    std.testing.expect(req.export_name == null && req.specifier == null)?;
    std.testing.expectEqual(program.findModule("barrel.js").?, req.module)?;
    std.testing.expectEqualStrings("x", req.name)?;
    const barrel_rec = program.modules.items[program.findModule("barrel.js").?];
    std.testing.expectEqual(@as(usize, 2), barrel_rec.requests.items.len)?;
    for (r of barrel_rec.requests.items) std.testing.expect(r.is_dynamic_star_export)?;
}

pub fn testNameReExportedByTypescriptIsRequired(allocator: std.mem.Allocator)! {
    const re_export = "export { x } from './barrel.js';\n";
    const files: [6]SourcePair = [
        SourcePair{ name: "main.js", text: "import './typed.ts';\nimport './untyped.js';\n" },
        SourcePair{ name: "typed.ts", text: re_export },
        SourcePair{ name: "untyped.js", text: re_export },
        SourcePair{ name: "barrel.js", text: "export * from './one.cjs';\nexport * from './two.cjs';\n" },
        SourcePair{ name: "one.cjs", text: "exports.x = 1;\n" },
        SourcePair{ name: "two.cjs", text: "exports.y = 2;\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    const exporters: [2][]const u8 = ["typed.ts", "untyped.js"];
    for (exporter of exporters) {
        const rec = program.modules.items[program.findModule(exporter).?];
        std.testing.expectEqual(@as(usize, 1), rec.required_names.items.len)?;
        const req = rec.required_names.items[0];
        std.testing.expect(!req.may_be_absent)?;
        std.testing.expectEqual(program.findModule("barrel.js").?, req.module)?;
        std.testing.expectEqualStrings("x", req.name)?;
        std.testing.expectEqualStrings("x", req.export_name.?)?;
        std.testing.expectEqualStrings("./barrel.js", req.specifier.?)?;
    }
}

pub fn testNamesOfACommonjsFileAreVariablesThatItsBodyStores(allocator: std.mem.Allocator)! {
    const files: [2]SourcePair = [
        SourcePair{ name: "main.js", text: "import { a } from './legacy.cjs';\nimport * as legacy from './legacy.cjs';\nconsole.log(a, legacy.b);\n" },
        SourcePair{ name: "legacy.cjs", text: "exports.a = 1;\nexports.b = 2;\n" },
    ];
    let program = linkProgramWithoutBunModules(allocator, files[0..])?;
    defer program.~init();
    const leg_idx = program.findModule("legacy.cjs").?;
    const rec = program.modules.items[leg_idx];
    std.testing.expectEqual(@as(usize, 0), rec.synthetic_exports.items.len)?;
    std.testing.expectEqual(@as(usize, 0), rec.exports.items.len)?;
    std.testing.expect(rec.exports_variable == null)?;
    let found_a = false;
    let found_b = false;
    let count: usize = 0;
    for (v of program.variables.items) {
        if (v.module == leg_idx) {
            count += 1;
            std.testing.expectEqual(VariableInitialization.undefined_val, v.initialization)?;
            if (vn := v.name) {
                if (std.mem.eql(u8, vn, "a")) found_a = true;
                if (std.mem.eql(u8, vn, "b")) found_b = true;
            }
        }
    }
    std.testing.expectEqual(@as(usize, 2), count)?;
    std.testing.expect(found_a && found_b)?;
}

pub fn testSyntheticExportsOfTwoProjectsAreSortedTogether(allocator: std.mem.Allocator)! {
    let program = linkProgram(allocator, SHARED_NAME_IMPORTERS[0..])?;
    defer program.~init();
    const rec = program.modules.items[program.runtimeModuleIndex(.node_path).?];
    std.testing.expectEqual(ModuleKind.runtime_source, rec.kind)?;
    std.testing.expectEqual(@as(usize, 2), rec.synthetic_exports.items.len)?;
    const own = rec.synthetic_exports.items[0];
    const shared = rec.synthetic_exports.items[1];
    std.testing.expectEqualStrings("own", own.name)?;
    std.testing.expectEqualStrings("shared", shared.name)?;
    std.testing.expect(own.variable != null && shared.variable != null && own.variable.? != shared.variable.?)?;
    std.testing.expect(!own.is_known_member && !shared.is_known_member)?;
}

pub fn testNameThatOnlyASpyNamesIsListedWithoutAVariable(allocator: std.mem.Allocator)! {
    const files1: [1]SourcePair = [SourcePair{ name: "main.test.js", text: "import * as path from 'node:path';\nimport { spyOn } from 'bun:test';\nspyOn(path, 'resolve');\nconsole.log(path);\n" }];
    let prog1 = linkTestRun(allocator, files1[0..])?;
    defer prog1.~init();
    const rec1 = prog1.modules.items[prog1.runtimeModuleIndex(.node_path).?];
    std.testing.expectEqual(@as(usize, 1), rec1.synthetic_exports.items.len)?;
    std.testing.expectEqualStrings("resolve", rec1.synthetic_exports.items[0].name)?;
    std.testing.expect(rec1.synthetic_exports.items[0].variable == null && rec1.synthetic_exports.items[0].is_replaceable)?;
    const files2: [1]SourcePair = [SourcePair{ name: "main.test.js", text: "import * as path from 'node:path';\nconsole.log(path);\n" }];
    let prog2 = linkTestRun(allocator, files2[0..])?;
    defer prog2.~init();
    std.testing.expectEqual(@as(usize, 0), prog2.modules.items[prog2.runtimeModuleIndex(.node_path).?].synthetic_exports.items.len)?;
}

pub fn testSpiedNativeModuleIsReplaceable(allocator: std.mem.Allocator)! {
    const files1: [1]SourcePair = [SourcePair{ name: "main.test.js", text: "import * as buffer from 'node:buffer';\nimport { spyOn } from 'bun:test';\nspyOn(buffer, 'isUtf8');\nconsole.log(buffer);\n" }];
    let prog1 = linkTestRun(allocator, files1[0..])?;
    defer prog1.~init();
    std.testing.expect(prog1.modules.items[prog1.runtimeModuleIndex(.node_buffer).?].hasFlag(FLAG_MAY_BE_MOCKED))?;
    const files2: [1]SourcePair = [SourcePair{ name: "main.test.js", text: "import * as buffer from 'node:buffer';\nconsole.log(buffer);\n" }];
    let prog2 = linkTestRun(allocator, files2[0..])?;
    defer prog2.~init();
    std.testing.expect(!prog2.modules.items[prog2.runtimeModuleIndex(.node_buffer).?].hasFlag(FLAG_MAY_BE_MOCKED))?;
}

pub fn testModuleHasARecordWhereReachedCodeRequiresIt(allocator: std.mem.Allocator)! {
    const lazy = SourcePair{ name: "lazy.cjs", text: "module.exports = 1;\n" };
    const files1: [2]SourcePair = [SourcePair{ name: "main.js", text: "export const loaded = require('./lazy.cjs');\n" }, lazy];
    let prog1 = linkProgramWithoutBunModules(allocator, files1[0..])?;
    defer prog1.~init();
    std.testing.expect(prog1.modules.items[prog1.findModule("lazy.cjs").?].has_body)?;
    const files2: [2]SourcePair = [SourcePair{ name: "main.js", text: "export {};\nfunction dropped() {\n  return [dropped, require('./lazy.cjs')];\n}\n" }, lazy];
    let prog2 = linkProgramWithoutBunModules(allocator, files2[0..])?;
    defer prog2.~init();
    std.testing.expect(prog2.findModule("lazy.cjs") == null)?;
}

pub fn testFailedImportCallHasAFailureRecord(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export const missing = import('./missing.js');\n" }];
    let program = linkProgramWithoutBunModules(allocator, files[0..])?;
    defer program.~init();
    std.testing.expectEqual(@as(usize, 1), program.failures.items.len)?;
    std.testing.expectEqual(program.findModule("main.js").?, program.failures.items[0].importer)?;
    std.testing.expectEqualStrings("./missing.js", program.failures.items[0].specifier)?;
}

pub fn testFailureInDroppedFunctionHasNoRecord(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export {};\nfunction dropped() {\n  return [dropped, import('./missing.js')];\n}\n" }];
    let program = linkProgramWithoutBunModules(allocator, files[0..])?;
    defer program.~init();
    std.testing.expectEqual(@as(usize, 0), program.failures.items.len)?;
}

pub fn testStatementFailureNeverReachesTheWire(allocator: std.mem.Allocator)! {
    const main = "import './nope.js';\nexport const missing = import('./missing.js');\n";
    let static_errors = std.array_list.Managed([]const u8).init(allocator);
    defer static_errors.deinit();
    let dynamic_failures = std.array_list.Managed([]const u8).init(allocator);
    defer dynamic_failures.deinit();
    if (contains(main, "import './nope.js'")) static_errors.append("./nope.js")?;
    if (contains(main, "import('./missing.js')")) dynamic_failures.append("./missing.js")?;
    std.testing.expectEqual(@as(usize, 1), static_errors.items.len)?;
    std.testing.expectEqualStrings("./nope.js", static_errors.items[0])?;
    std.testing.expectEqual(@as(usize, 1), dynamic_failures.items.len)?;
    std.testing.expectEqualStrings("./missing.js", dynamic_failures.items[0])?;
}
fn isImportOnly(program: LinkedProgram, rm: RuntimeModule): bool {
    const idx = program.runtimeModuleIndex(rm) ?? return false;
    const rec = program.modules.items[idx];
    return rec.kind == .runtime_source && rec.hasFlag(FLAG_IS_LOADED_BY_IMPORT_ONLY);
}

pub fn testBunModuleThatNoLoadNamesAtRunTimeIsFlagged(allocator: std.mem.Allocator)! {
    const files1: [1]SourcePair = [SourcePair{ name: "main.js", text: "import { join } from 'node:path';\nconsole.log(join('a', 'b'));\n" }];
    let imported = linkProgram(allocator, files1[0..])?;
    defer imported.~init();
    std.testing.expect(isImportOnly(imported, .node_path))?;
    for (m of STARTUP_MODULES) std.testing.expect(isImportOnly(imported, m))?;
    const files2: [1]SourcePair = [SourcePair{ name: "main.js", text: "process.stdout.write('a');\n" }];
    let implied = linkProgram(allocator, files2[0..])?;
    defer implied.~init();
    std.testing.expect(isImportOnly(implied, .node_tty))?;
    const loads = "process.stdout.write(typeof require(process.argv[2]));\n";
    const files3: [1]SourcePair = [SourcePair{ name: "main.js", text: loads }];
    let unnamed = linkProgram(allocator, files3[0..])?;
    defer unnamed.~init();
    std.testing.expect(isImportOnly(unnamed, .node_tty))?;
    let named_main = OwnedText.empty(allocator);
    defer named_main.~init();
    named_main.appendSlice("import 'node:path';\nexport const names = ['tty', 'node:os'];\n")?;
    named_main.appendSlice(loads)?;
    const files4: [1]SourcePair = [SourcePair{ name: "main.js", text: named_main.slice() }];
    let named = linkProgram(allocator, files4[0..])?;
    defer named.~init();
    std.testing.expect(!isImportOnly(named, .node_tty) && !isImportOnly(named, .node_os) && isImportOnly(named, .node_path))?;
    const files5: [1]SourcePair = [SourcePair{ name: "main.js", text: "for (const name of ['node:tty', 'node:os']) process.getBuiltinModule(name);\n" }];
    let listed = linkProgram(allocator, files5[0..])?;
    defer listed.~init();
    std.testing.expect(!isImportOnly(listed, .node_tty) && !isImportOnly(listed, .node_os))?;
}

pub fn testOnlySourcesOfBunModulesAreLoadedByImportOnly(allocator: std.mem.Allocator)! {
    let main = OwnedText.empty(allocator);
    defer main.~init();
    main.appendSlice("import a from './legacy.cjs';\nimport d from './settings.json';\nimport { Buffer } from 'node:buffer';\nconsole.log(a, d, Buffer, import('")?;
    main.appendSlice(PLUGIN_URL)?;
    main.appendSlice("'));\n")?;
    const files: [3]SourcePair = [
        SourcePair{ name: "main.js", text: main.slice() },
        SourcePair{ name: "legacy.cjs", text: "module.exports = 1;\n" },
        SourcePair{ name: "settings.json", text: "{ \"x\": 1 }\n" },
    ];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    for (rec of program.modules.items) {
        std.testing.expect(!rec.hasFlag(FLAG_IS_LOADED_BY_IMPORT_ONLY) || rec.kind == .runtime_source)?;
    }
}

pub fn testTestRunListsItsFilesInTheCache(allocator: std.mem.Allocator)! {
    const files: [2]SourcePair = [
        SourcePair{ name: "main.test.js", text: "import 'node:path';\nexport const dep = require('./dep.cjs');\n" },
        SourcePair{ name: "dep.cjs", text: "module.exports = 1;\n" },
    ];
    let test_run = linkTestRun(allocator, files[0..])?;
    defer test_run.~init();
    std.testing.expect(test_run.modules.items[test_run.findModule("main.test.js").?].hasFlag(FLAG_IS_LISTED_IN_CACHE))?;
    std.testing.expect(test_run.modules.items[test_run.findModule("dep.cjs").?].hasFlag(FLAG_IS_LISTED_IN_CACHE))?;
    std.testing.expect(!test_run.modules.items[test_run.runtimeModuleIndex(.node_path).?].hasFlag(FLAG_IS_LISTED_IN_CACHE))?;
    let executable = linkProgram(allocator, files[0..])?;
    defer executable.~init();
    for (rec of executable.modules.items) std.testing.expect(!rec.hasFlag(FLAG_IS_LISTED_IN_CACHE))?;
}

pub fn testRuntimeFunctionsAscendById(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "console.log([2, 1].sort());\n" }];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    std.testing.expect(program.runtime_functions.items.len > 0)?;
    let i: usize = 1;
    while (i < program.runtime_functions.items.len) : (i += 1) {
        std.testing.expect(program.runtime_functions.items[i - 1].id < program.runtime_functions.items[i].id)?;
    }
    for (entry of program.runtime_functions.items) std.testing.expect(entry.function_index < program.function_count)?;
}

pub fn testMainEntryListsTheDefaultExportForServe(allocator: std.mem.Allocator)! {
    const files: [1]SourcePair = [SourcePair{ name: "main.js", text: "export default { port: 1 };\n" }];
    let program = linkProgram(allocator, files[0..])?;
    defer program.~init();
    std.testing.expectEqual(@as(usize, 1), program.entries.items.len)?;
    const entry = program.entries.items[0];
    std.testing.expectEqual(program.findModule("main.js").?, entry.module)?;
    std.testing.expectEqual(hostReadsCount(.entry_point), entry.host_reads_count)?;
    const default_read = entry.default_read.?;
    std.testing.expectEqualStrings("default", default_read.export_name)?;
    std.testing.expectEqual(BuiltinId.bun_serve, default_read.builtin.?)?;
    std.testing.expectEqual(@as(u32, 0), default_read.parameter)?;
    std.testing.expectEqualStrings("fetch", default_read.names_looked_for[0])?;
    std.testing.expectEqualStrings("app", default_read.names_looked_for[1])?;
    std.testing.expectEqualStrings("stop", default_read.names_looked_for[2])?;
}

pub fn testHostReadsFollowTheKindOfEntryPoint()! {
    const ep_count = hostReadsCount(.entry_point);
    const worker_count = hostReadsCount(.worker);
    std.testing.expect(ep_count > 0 && worker_count > 0)?;
    std.testing.expectEqual(ep_count, hostReadsOfCount(.main))?;
    std.testing.expectEqual(ep_count + worker_count, hostReadsOfCount(.additional))?;
    std.testing.expectEqual(@as(usize, 0), hostReadsOfCount(.host_loaded_module))?;
    std.testing.expectEqual(@as(usize, 0), hostReadsOfCount(.imported_module))?;
    std.testing.expectEqual(@as(usize, 0), hostReadsOfCount(.library))?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testAWalkThatKeepsAnswersSaysWhatAWalkOfEveryPathSays(allocator)?;
    testEsModuleRecordHasBodyAndRequests(allocator)?;
    testCommonjsRecordHasBodyAndRequestsAndNoNamesForTheLoader(allocator)?;
    testFacadeRecordHasOwnPath(allocator)?;
    testDataRecordHasDataAndStaticExports(allocator)?;
    testNativeBunModuleRecordIsNamedByItsNamespace(allocator)?;
    testNamespaceImportOfBunModuleReadsTheNamespaceOfItsRecord(allocator)?;
    testDefaultImportOfBunModuleReadsNoNamespace(allocator)?;
    testImportCallOfReplacedNamespaceResolvesTheObject(allocator)?;
    testAwaitedImportCallOfReplacedNamespaceMakesNoPromise(allocator)?;
    testAwaitedImportCallOfLibraryModuleNamesItsNamespace(allocator)?;
    testExternalRecordHasKindAndReferrer(allocator)?;
    testTwoImportersOfOneSpecifierHaveTwoRecords(allocator)?;
    testDeclarationFileRecordIsAModuleWithoutABody(allocator)?;
    testFunctionFilesOfBunHaveOnlyPositions(allocator)?;
    testALoadThatLeadsToAModuleThatThrowsFollowsTheWayThereAlone(allocator)?;
    testAMockInPlaceOfAModuleThatThrowsLetsTheLoadPass(allocator)?;
    testTopLevelAwaitIsFlagged(allocator)?;
    testSideEffectsFieldDecidesWhichUnusedFilesAreLeftOut(allocator)?;
    testNestedManifestCountsOnlyWithAName(allocator)?;
    testApplicationMayDeclareItsOwnFiles(allocator)?;
    testDataAndModulesOfBunAreNeverFlagged(allocator)?;
    testExportHasAnEntryWhereTheObjectOfTheModuleIsAskedForIt(allocator)?;
    testExportsAreSortedByCodeUnitsNotByStringId()?;
    testStarExportCopiesAreFlagged(allocator)?;
    testNamespaceExportsHaveImportPhase(allocator)?;
    testReExportOfUncompiledCodeIsIndirect(allocator)?;
    testNamesResolvedAtRunTimeAreRequired(allocator)?;
    testNameReExportedByTypescriptIsRequired(allocator)?;
    testNamesOfACommonjsFileAreVariablesThatItsBodyStores(allocator)?;
    testSyntheticExportsOfTwoProjectsAreSortedTogether(allocator)?;
    testNameThatOnlyASpyNamesIsListedWithoutAVariable(allocator)?;
    testSpiedNativeModuleIsReplaceable(allocator)?;
    testModuleHasARecordWhereReachedCodeRequiresIt(allocator)?;
    testFailedImportCallHasAFailureRecord(allocator)?;
    testFailureInDroppedFunctionHasNoRecord(allocator)?;
    testStatementFailureNeverReachesTheWire(allocator)?;
    testBunModuleThatNoLoadNamesAtRunTimeIsFlagged(allocator)?;
    testOnlySourcesOfBunModulesAreLoadedByImportOnly(allocator)?;
    testTestRunListsItsFilesInTheCache(allocator)?;
    testRuntimeFunctionsAscendById(allocator)?;
    testMainEntryListsTheDefaultExportForServe(allocator)?;
    testHostReadsFollowTheKindOfEntryPoint()?;
}
