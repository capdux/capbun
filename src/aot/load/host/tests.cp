// Source: bun-v1.5.0 src/aot/load/host/tests.rs | Eco: decouple

const MAIN: []const u8 = "/project/main.ts";
const TEMPLATE: []const u8 = "/project/hello.tmpl";
const DATA: []const u8 = "/project/a.data";
const NEVER_LOADED: []const u8 = "/project/never.ts";
const DEFERRED_TEMPLATE: []const u8 = "/project/deferred.tmpl";
const WITHOUT_PLUGIN: []const u8 = "/project/without-plugin.vue";
const PROSE_WITHOUT_PLUGIN: []const u8 = "/project/prose-without-plugin";
const PROGRAM_WITHOUT_PLUGIN: []const u8 = "/project/program-without-plugin";
const CLAIMED: []const u8 = "/project/claimed.ts";
const VIRTUAL_CONFIG: []const u8 = "config";
const VIRTUAL_DATA: []const u8 = "data";
const TYPESCRIPT_TEXT: []const u8 = "export const n: number = 1;";
const ERASED: []const u8 = "/project/erased.tsx";
const ERASED_TEXT: []const u8 = "export const n = 1;";
const ASSET: []const u8 = "/project/logo.png";
const DEFERRED_ASSET: []const u8 = "/project/deferred.png";
const ASSET_FROM_PLUGIN: []const u8 = "smaller";
const PAGE: []const u8 = "/project/page.html";
const DEFERRED_BUNDLE: []const u8 = "/project/deferred-bundle.js";
const STILL_DEFERRED: []const u8 = "/project/still-deferred.ts";
const STILL_DEFERRED_ASSET: []const u8 = "/project/still-deferred.png";
const HOST_VALUE_MODULE: []const u8 = "bun:sqlite-host-value";
const REACT_COMPILER_DECL_PATH: []const u8 = "/$bun/react-compiler.d.ts";
const REACT_COMPILER_DECLS: []const u8 = "declare function _c(size: number): any[];";
const PAGE_NOT_NAMED_AS_ONE: []const u8 = "throw new Error('HTML import must end with .html');";
const BUNDLED_COMMONJS_TEXT: []const u8 =
    "// @bun @bun-cjs\n(function(exports, require, module, __filename, __dirname) {module.exports = 1;})";

pub const RuntimeModule = enum(u32) {
    node_fs = 1,
    node_util = 2,
    bun_mod = 3,
    bun_wrap = 4,
    bun_jsc = 5,

    fn registryId(): u32 {
        return @intFromEnum(_);
    }
};

pub const Loader = enum(u8) {
    js = 0,
    ts = 1,
    tsx = 2,
    json = 3,
    toml = 4,
    text = 5,
    file = 6,
    html = 7,
    sqlite = 8,
    sqlite_embedded = 9,
};

pub const ScriptKind = enum(u8) {
    js = 0,
    ts = 1,
    tsx = 2,
};

pub const FileKind = enum(u8) {
    code_js = 0,
    code_ts = 1,
    code_tsx = 2,
    declaration = 3,
    data_kind = 4,
};

pub const SourceKind = enum(u8) {
    program = 0,
    data = 1,
};

pub const SourceOrigin = enum(u8) {
    disk = 0,
    plugin = 1,
};

pub const CodeImportKind = enum(u8) {
    entry_point = 0,
    import_kind = 1,
    require_kind = 2,
};

pub const CodeImportForm = enum(u8) {
    static_form = 0,
    dynamic_form = 1,
};

pub const ExternalKind = enum(u8) {
    uncompiled_code = 0,
    host_value = 1,
};

pub const HostResolutionKind = enum(u8) {
    unclaimed = 0,
    erased = 1,
    path = 2,
    module = 3,
    external = 4,
};

pub struct HostResolution {
    kind: HostResolutionKind,
    text: []const u8 = "",
    module_id: u32 = 0,
    ext_kind: ExternalKind = .uncompiled_code,

    static fn unclaimed(): HostResolution {
        return HostResolution{ kind: .unclaimed };
    }

    static fn erased(): HostResolution {
        return HostResolution{ kind: .erased };
    }

    static fn pathRes(p: []const u8): HostResolution {
        return HostResolution{ kind: .path, text: p };
    }

    static fn moduleById(m: RuntimeModule): HostResolution {
        return HostResolution{ kind: .module, module_id: m.registryId() };
    }

    static fn uncompiledCode(spec: []const u8): HostResolution {
        return HostResolution{ kind: .external, text: spec, ext_kind: .uncompiled_code };
    }

    static fn hostValue(spec: []const u8): HostResolution {
        return HostResolution{ kind: .external, text: spec, ext_kind: .host_value };
    }

    fn eql(other: HostResolution): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .unclaimed, .erased => true,
            .path => std.mem.eql(u8, _.text, other.text),
            .module => _.module_id == other.module_id,
            .external => _.ext_kind == other.ext_kind && std.mem.eql(u8, _.text, other.text),
        };
    }
}

pub const HostLoaderKind = union(enum) {
    by_name: void,
    named: Loader,

    fn eql(other: HostLoaderKind): bool {
        return switch (_) {
            .by_name => switch (other) {
                .by_name => true,
                .named => false,
            },
            .named => |a| switch (other) {
                .by_name => false,
                .named => |b| a == b,
            },
        };
    }
};

pub struct HostLoader {
    raw: u16,

    fn eql(other: HostLoader): bool {
        return _.raw == other.raw;
    }
}

const BY_NAME: HostLoader = HostLoader{ raw: 0 };

fn toHostLoader(loader: Loader): HostLoader {
    return HostLoader{ raw: (@intFromEnum(loader) as u16) + 1 };
}

fn hostLoaderKind(hl: HostLoader): HostLoaderKind? {
    if (hl.raw == 0) return .by_name;
    if (hl.raw >= 1 && hl.raw <= 10) {
        const l: Loader = @enumFromInt((hl.raw - 1) as u8);
        return HostLoaderKind{ named: l };
    }
    return null;
}

pub const CodeReadKind = enum(u8) {
    text = 0,
    deferred = 1,
};

pub struct CodeRead {
    kind: CodeReadKind,
    text: []const u8 = "",
}

pub const DiagnosticCode = enum(u32) {
    macros_disabled = 100020,
    unsupported_option = 100040,
    toml_notice = 100050,
};

pub struct PluginModuleName {
    namespace: []const u8,
    path: []const u8,

    fn eql(other: PluginModuleName): bool {
        return std.mem.eql(u8, _.namespace, other.namespace) && std.mem.eql(u8, _.path, other.path);
    }
}

pub struct ParsedSource {
    kind: SourceKind,
    loader: Loader,
    plugin_module: PluginModuleName? = null,
    has_web_assembly: bool = false,
    byte_count: usize = 0,
    parse_failure: ([]const u8)? = null,
}

pub struct ParsedCode {
    file_kind: FileKind,
    is_js: bool,
    has_errors: bool,
    has_module_syntax: bool,
    diagnostics_count: usize,
    first_syntax_code: u32?,
    fn_count: usize,
    body_stmt_count: usize,
    source_len: usize,
    has_deferred_host_value: bool,
    source: ParsedSource,
}

pub struct InMemFile {
    path: []const u8,
    text: []const u8,
}

pub struct HostOptions {
    runs_tests: bool = false,
    runs_in_place: bool = false,
    root: []const u8 = "/project",
}

pub struct DeferredResult {
    path: []const u8,
    text: []const u8,
}

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn endsWith(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

fn startsWith(s: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, s, prefix);
}

fn isHostPath(path: []const u8): bool {
    return startsWith(path, "/$bun/");
}

fn loaderByName(path: []const u8): Loader {
    if (endsWith(path, ".ts") || endsWith(path, ".mts") || endsWith(path, ".cts")) return .ts;
    if (endsWith(path, ".tsx") || endsWith(path, ".vue")) return .tsx;
    if (endsWith(path, ".js") || endsWith(path, ".mjs") || endsWith(path, ".cjs")) return .js;
    if (endsWith(path, ".json")) return .json;
    if (endsWith(path, ".toml")) return .toml;
    if (endsWith(path, ".txt")) return .text;
    if (endsWith(path, ".html")) return .html;
    return .file;
}

pub struct LoadHostFixture {
    allocator: std.mem.Allocator,
    opts: HostOptions,
    files: std.array_list.Managed(InMemFile),
    calls: std.array_list.Managed([]const u8),
    str_bufs: std.array_list.Managed(std.array_list.Managed(u8)),
    looked_for: std.array_list.Managed([]const u8),
    messages: std.array_list.Managed([]const u8),
    unreadable: std.array_list.Managed([]const u8),
    deferred_pending: std.array_list.Managed([]const u8),
    bg_reads: std.array_list.Managed([]const u8),
    plugin_sources: std.StringHashMap(Loader),
    erased_typed_in_place: std.StringHashMap(HostLoader),
    name_checks: usize,

    static fn init(allocator: std.mem.Allocator, opts: HostOptions, entries: []const InMemFile): LoadHostFixture! {
        let f = LoadHostFixture{
            allocator: allocator,
            opts: opts,
            files: std.array_list.Managed(InMemFile).init(allocator),
            calls: std.array_list.Managed([]const u8).init(allocator),
            str_bufs: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            looked_for: std.array_list.Managed([]const u8).init(allocator),
            messages: std.array_list.Managed([]const u8).init(allocator),
            unreadable: std.array_list.Managed([]const u8).init(allocator),
            deferred_pending: std.array_list.Managed([]const u8).init(allocator),
            bg_reads: std.array_list.Managed([]const u8).init(allocator),
            plugin_sources: std.StringHashMap(Loader).init(allocator),
            erased_typed_in_place: std.StringHashMap(HostLoader).init(allocator),
            name_checks: 0,
        };
        errdefer f.~init();
        for (e of entries) {
            f.files.append(e)?;
        }
        return f;
    }

    ~init() {
        for (*s of _.str_bufs.items) {
            s.deinit();
        }
        _.str_bufs.deinit();
        _.files.deinit();
        _.calls.deinit();
        _.looked_for.deinit();
        _.messages.deinit();
        _.unreadable.deinit();
        _.deferred_pending.deinit();
        _.bg_reads.deinit();
        _.plugin_sources.deinit();
        _.erased_typed_in_place.deinit();
    }

    fn allocBufStr(*_, a: []const u8, sep: []const u8, b: []const u8): []const u8! {
        let buf = std.array_list.Managed(u8).init(_.allocator);
        errdefer buf.deinit();
        buf.appendSlice(a)?;
        buf.appendSlice(sep)?;
        buf.appendSlice(b)?;
        const slice = buf.items;
        _.str_bufs.append(buf)?;
        return slice;
    }

    fn recordCall(*_, method: []const u8, arg: []const u8)! {
        const s = _.allocBufStr(method, " ", arg)?;
        _.calls.append(s)?;
    }

    fn recordMessage(*_, msg: []const u8)! {
        _.messages.append(msg)?;
    }

    fn findInMem(path: []const u8): ([]const u8)? {
        for (e of _.files.items) {
            if (std.mem.eql(u8, e.path, path)) return e.text;
        }
        return null;
    }

    fn hasLoadPlugin(path: []const u8): bool {
        return !std.mem.eql(u8, path, WITHOUT_PLUGIN) &&
            !std.mem.eql(u8, path, PROSE_WITHOUT_PLUGIN) &&
            !std.mem.eql(u8, path, PROGRAM_WITHOUT_PLUGIN);
    }

    fn resolveRuntimeModule(specifier: []const u8): HostResolution {
        if (std.mem.eql(u8, specifier, "fs") || std.mem.eql(u8, specifier, "node:fs")) {
            return HostResolution.moduleById(.node_fs);
        }
        if (std.mem.eql(u8, specifier, "util") || std.mem.eql(u8, specifier, "node:util")) {
            return HostResolution.moduleById(.node_util);
        }
        if (std.mem.eql(u8, specifier, "bun")) return HostResolution.moduleById(.bun_mod);
        if (std.mem.eql(u8, specifier, "bun:wrap")) return HostResolution.moduleById(.bun_wrap);
        if (std.mem.eql(u8, specifier, "bun:jsc")) return HostResolution.moduleById(.bun_jsc);
        if (std.mem.eql(u8, specifier, HOST_VALUE_MODULE)) {
            return HostResolution.hostValue(HOST_VALUE_MODULE);
        }
        return HostResolution.unclaimed();
    }

    static fn findRuntimeModules(allocator: std.mem.Allocator, prefix: []const u8, suffix: []const u8): std.array_list.Managed(HostResolution)! {
        let out = std.array_list.Managed(HostResolution).init(allocator);
        errdefer out.deinit();
        if (prefix.len == 0 && suffix.len == 0) return out;
        if (startsWith(prefix, "internal/") || startsWith(prefix, "./")) return out;
        const spellings: [4][]const u8 = ["fs", "node:fs", "util", "node:util"];
        const mods: [4]RuntimeModule = [.node_fs, .node_fs, .node_util, .node_util];
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (startsWith(spellings[i], prefix) && endsWith(spellings[i], suffix)) {
                const res = HostResolution.moduleById(mods[i]);
                let seen = false;
                for (existing of out.items) {
                    if (existing.eql(res)) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) out.append(res)?;
            }
        }
        return out;
    }

    fn resolveCode(*_, specifier: []const u8, importer: []const u8): HostResolution! {
        const is_entry = importer.len == 0;
        if (!is_entry) {
            if (std.mem.eql(u8, specifier, "bun:bundle")) return HostResolution.erased();
            const rt = _.resolveRuntimeModule(specifier);
            if (rt.kind != .unclaimed) return rt;
            if (_.opts.runs_tests && std.mem.indexOfScalar(u8, specifier, '?') != null) {
                return HostResolution.uncompiledCode(specifier);
            }
        }
        if (startsWith(specifier, "file:///$bunfs/root/")) {
            const rel = specifier["file:///$bunfs/root/".len..];
            const native = _.allocBufStr(_.opts.root, "/", rel)?;
            _.looked_for.append(native)?;
            return HostResolution.unclaimed();
        }
        _.recordCall("resolve", specifier)?;
        if (std.mem.eql(u8, specifier, "fs") ||
            std.mem.eql(u8, specifier, "./lib") ||
            std.mem.eql(u8, specifier, "claimed-package"))
        {
            return HostResolution.pathRes(CLAIMED);
        }
        if (std.mem.eql(u8, specifier, "virtual:config")) {
            return HostResolution.pathRes("/$bun/plugin/v/config");
        }
        if (std.mem.eql(u8, specifier, "virtual:data")) {
            return HostResolution.pathRes("/$bun/plugin/v/data");
        }
        if (std.mem.eql(u8, specifier, "./outside") || std.mem.eql(u8, specifier, "outside.ts")) {
            return HostResolution.uncompiledCode("renamed-outside");
        }
        if (!is_entry && (std.mem.eql(u8, specifier, "react") || startsWith(specifier, "react/"))) {
            return HostResolution.uncompiledCode(specifier);
        }
        return HostResolution.unclaimed();
    }

    fn loaderOf(*_, path: []const u8, type_attr: ([]const u8)?, embed_attr: ([]const u8)?): HostLoader! {
        if (ta := type_attr) {
            if (std.mem.eql(u8, ta, "macro")) {
                _.recordMessage("TS100020: Macros are disabled")?;
                return BY_NAME;
            }
            if (std.mem.eql(u8, ta, "text")) return toHostLoader(.text);
            if (std.mem.eql(u8, ta, "ts")) return toHostLoader(.ts);
            if (std.mem.eql(u8, ta, "json")) return toHostLoader(.json);
            if (std.mem.eql(u8, ta, "html")) return toHostLoader(.html);
            if (std.mem.eql(u8, ta, "sqlite")) {
                if (emb := embed_attr) {
                    if (std.mem.eql(u8, emb, "true")) return toHostLoader(.sqlite_embedded);
                }
                return toHostLoader(.sqlite);
            }
            return BY_NAME;
        }
        if (endsWith(path, ".vue") || endsWith(path, "/with.dots.in-its-name")) {
            return toHostLoader(.tsx);
        }
        if (endsWith(path, "/tool")) {
            if (txt := _.findInMem(path)) {
                if (hasSub(txt, "\xEF\xBF\xBD")) return toHostLoader(.file);
            }
        }
        return BY_NAME;
    }

    fn scriptKind(path: []const u8): ScriptKind? {
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH)) return null;
        if (endsWith(path, "/tool")) {
            if (txt := _.findInMem(path)) {
                if (hasSub(txt, "\xEF\xBF\xBD")) return null;
            }
            return .tsx;
        }
        if (std.mem.eql(u8, path, WITHOUT_PLUGIN)) return .tsx;
        if (loader := _.plugin_sources.get(path)) {
            return switch (loader) {
                .ts => .ts,
                .tsx => .tsx,
                .js => null,
                else => null,
            };
        }
        return null;
    }

    fn loaderOfCodeInPlaceOfTypedFile(path: []const u8): HostLoader? {
        return _.erased_typed_in_place.get(path);
    }

    fn isFile(path: []const u8): bool {
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH)) return true;
        if (std.mem.eql(u8, path, "/$bun/plugin/v/config") || std.mem.eql(u8, path, "/$bun/plugin/v/data")) return true;
        if (startsWith(path, "/$bun/")) return false;
        return _.findInMem(path) != null;
    }

    fn isDir(path: []const u8): bool {
        if (startsWith(path, "/$bun/")) return false;
        const prefix_len = path.len;
        for (f of _.files.items) {
            if (f.path.len > prefix_len + 1 && startsWith(f.path, path) && f.path[prefix_len] == '/') {
                return true;
            }
        }
        return false;
    }

    fn isPluginSource(path: []const u8): bool {
        return _.plugin_sources.get(path) != null;
    }

    fn leavesToRunTime(path: []const u8): bool {
        return _.opts.runs_tests && endsWith(path, ".html");
    }

    fn leavesTypeToRunTime(ty: []const u8): bool {
        return _.opts.runs_tests && std.mem.eql(u8, ty, "html");
    }

    fn readCode(*_, path: []const u8): CodeRead! {
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH)) {
            return CodeRead{ kind: .text, text: REACT_COMPILER_DECLS };
        }
        if (std.mem.eql(u8, path, NEVER_LOADED) ||
            std.mem.eql(u8, path, DEFERRED_TEMPLATE) ||
            std.mem.eql(u8, path, DEFERRED_ASSET) ||
            std.mem.eql(u8, path, DEFERRED_BUNDLE) ||
            std.mem.eql(u8, path, STILL_DEFERRED) ||
            std.mem.eql(u8, path, STILL_DEFERRED_ASSET))
        {
            _.recordCall("load", path)?;
            _.deferred_pending.append(path)?;
            return CodeRead{ kind: .deferred };
        }
        if (std.mem.eql(u8, path, "/project/failed.ts")) {
            _.recordCall("load", path)?;
            _.recordMessage("the plugin failed")?;
            return CodeRead{ kind: .text, text: "" };
        }
        if (std.mem.eql(u8, path, TEMPLATE) || std.mem.eql(u8, path, "/$bun/plugin/v/config")) {
            const p = if (std.mem.eql(u8, path, TEMPLATE)) TEMPLATE else VIRTUAL_CONFIG;
            _.recordCall("load", p)?;
            _.plugin_sources.put(path, .ts)?;
            return CodeRead{ kind: .text, text: TYPESCRIPT_TEXT };
        }
        if (std.mem.eql(u8, path, DATA) || std.mem.eql(u8, path, "/$bun/plugin/v/data")) {
            const p = if (std.mem.eql(u8, path, DATA)) DATA else VIRTUAL_DATA;
            _.recordCall("load", p)?;
            _.plugin_sources.put(path, .json)?;
            return CodeRead{ kind: .text, text: "{\"a\":1}" };
        }
        if (std.mem.eql(u8, path, ERASED) || std.mem.eql(u8, path, "/project/erased.js")) {
            _.recordCall("load", path)?;
            _.plugin_sources.put(path, .js)?;
            if (std.mem.eql(u8, path, ERASED)) {
                _.erased_typed_in_place.put(path, toHostLoader(.js))?;
            }
            return CodeRead{ kind: .text, text: ERASED_TEXT };
        }
        if (txt := _.findInMem(path)) {
            return CodeRead{ kind: .text, text: txt };
        }
        _.unreadable.append(path)?;
        return CodeRead{ kind: .text, text: "" };
    }

    fn readSource(*_, path: []const u8): []const u8! {
        if (std.mem.eql(u8, path, "/bundled:///libs/lib.es5.d.ts")) {
            return "interface Object {}";
        }
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH)) {
            return REACT_COMPILER_DECLS;
        }
        if (std.mem.eql(u8, path, ERASED)) {
            if (txt := _.findInMem(path)) return txt;
        }
        if (_.plugin_sources.get(path) != null) {
            if (std.mem.eql(u8, path, TEMPLATE) || std.mem.eql(u8, path, "/$bun/plugin/v/config")) {
                return TYPESCRIPT_TEXT;
            }
            if (std.mem.eql(u8, path, "/project/erased.js")) return ERASED_TEXT;
        }
        if (txt := _.findInMem(path)) return txt;
        if (std.mem.eql(u8, path, NEVER_LOADED)) return "";
        _.unreadable.append(path)?;
        return "";
    }

    fn finishDeferredReads(*_, allocator: std.mem.Allocator): std.array_list.Managed(DeferredResult)! {
        let out = std.array_list.Managed(DeferredResult).init(allocator);
        errdefer out.deinit();
        for (p of _.deferred_pending.items) {
            if (std.mem.eql(u8, p, NEVER_LOADED)) {
                _.unreadable.append(p)?;
            } else if (std.mem.eql(u8, p, DEFERRED_TEMPLATE)) {
                _.plugin_sources.put(p, .ts)?;
                out.append(DeferredResult{ path: p, text: TYPESCRIPT_TEXT })?;
            } else if (std.mem.eql(u8, p, DEFERRED_BUNDLE)) {
                _.plugin_sources.put(p, .js)?;
                out.append(DeferredResult{ path: p, text: BUNDLED_COMMONJS_TEXT })?;
            } else if (std.mem.eql(u8, p, STILL_DEFERRED)) {
                const msg = _.allocBufStr("TS100040: ", p, " still defers")?;
                _.recordMessage(msg)?;
            }
        }
        _.deferred_pending.clearRetainingCapacity();
        return out;
    }

    fn startBackgroundReads(*_, paths: []const []const u8): bool! {
        for (p of paths) {
            let exists = false;
            for (cur of _.bg_reads.items) {
                if (std.mem.eql(u8, cur, p)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) _.bg_reads.append(p)?;
        }
        return true;
    }

    fn finishBackgroundReads(*_)! {
        _.name_checks += 1;
        for (p of _.bg_reads.items) {
            _.recordCall("load", p)?;
            if (std.mem.eql(u8, p, ASSET) || std.mem.eql(u8, p, DEFERRED_ASSET)) {
                const emb = _.allocBufStr(p, " = ", ASSET_FROM_PLUGIN)?;
                _.recordCall("set_embedded_contents", emb)?;
            } else if (std.mem.eql(u8, p, STILL_DEFERRED_ASSET)) {
                const msg = _.allocBufStr("TS100040: ", p, " still defers")?;
                _.recordMessage(msg)?;
            } else if (std.mem.eql(u8, p, TEMPLATE) || std.mem.eql(u8, p, DEFERRED_TEMPLATE)) {
                const msg = _.allocBufStr("TS100040: ", p, " needs --loader .tmpl:ts")?;
                _.recordMessage(msg)?;
            } else if (txt := _.findInMem(p)) {
                const emb = _.allocBufStr(p, " = ", txt)?;
                _.recordCall("set_embedded_contents", emb)?;
            } else {
                _.unreadable.append(p)?;
            }
        }
        _.bg_reads.clearRetainingCapacity();
    }

    fn parseCode(*_, path: []const u8, host_loader: HostLoader, text_opt: ([]const u8)?): ParsedCode! {
        let text: []const u8 = "";
        if (t := text_opt) {
            text = t;
        } else {
            const cr = _.readCode(path)?;
            text = cr.text;
        }

        let loader: Loader = loaderByName(path);
        if (hlk := hostLoaderKind(host_loader)) {
            switch (hlk) {
                .by_name => {
                    if (pl := _.plugin_sources.get(path)) {
                        loader = pl;
                    }
                },
                .named => |l| {
                    loader = l;
                },
            }
        } else {
            let num_buf: [64]u8 = undefined;
            const head = std.fmt.bufPrint(&num_buf, "internal: unknown host loader {d} for ", .{host_loader.raw}) catch "internal: unknown host loader ";
            const msg = _.allocBufStr(head, "", path)?;
            _.recordMessage(msg)?;
        }

        let pm: PluginModuleName? = null;
        if (std.mem.eql(u8, path, "/$bun/plugin/v/config")) {
            pm = PluginModuleName{ namespace: "v", path: VIRTUAL_CONFIG };
        } else if (std.mem.eql(u8, path, "/$bun/plugin/v/data")) {
            pm = PluginModuleName{ namespace: "v", path: VIRTUAL_DATA };
        }

        if (loader == .toml) {
            _.recordMessage("TS100050: toml data module")?;
        }

        if (loader == .html) {
            if (_.opts.runs_tests && !endsWith(path, ".html")) {
                return ParsedCode{
                    file_kind: .code_js,
                    is_js: true,
                    has_errors: false,
                    has_module_syntax: true,
                    diagnostics_count: 0,
                    first_syntax_code: null,
                    fn_count: 0,
                    body_stmt_count: 1,
                    source_len: PAGE_NOT_NAMED_AS_ONE.len,
                    has_deferred_host_value: false,
                    source: ParsedSource{
                        kind: .program,
                        loader: .js,
                        byte_count: text.len,
                    },
                };
            }
            if (_.opts.runs_in_place && !_.opts.runs_tests) {
                const msg = _.allocBufStr("TS100040: html in place unsupported: ", path, "")?;
                _.recordMessage(msg)?;
            }
            return ParsedCode{
                file_kind: .data_kind,
                is_js: false,
                has_errors: false,
                has_module_syntax: false,
                diagnostics_count: 0,
                first_syntax_code: null,
                fn_count: 0,
                body_stmt_count: 0,
                source_len: text.len,
                has_deferred_host_value: !_.opts.runs_in_place,
                source: ParsedSource{
                    kind: .data,
                    loader: .html,
                    byte_count: text.len,
                },
            };
        }

        if (loader == .json || loader == .toml || loader == .text || loader == .file) {
            if (std.mem.eql(u8, path, DATA) || std.mem.eql(u8, path, "/$bun/plugin/v/data")) {
                const p = if (std.mem.eql(u8, path, DATA)) DATA else VIRTUAL_DATA;
                _.recordCall("parse_data", p)?;
            }
            let pf: ([]const u8)? = null;
            if (loader == .json) {
                if (std.mem.eql(u8, text, " \n")) {
                    pf = "JSON Parse error: Unexpected EOF";
                } else if (_.opts.runs_tests && !endsWith(path, "tsconfig.json")) {
                    if (hasSub(text, "0x10") || hasSub(text, "} {") || hasSub(text, "'a'")) {
                        pf = "JSON Parse error: Unable to parse JSON string";
                    }
                }
            }
            return ParsedCode{
                file_kind: .data_kind,
                is_js: false,
                has_errors: false,
                has_module_syntax: false,
                diagnostics_count: 0,
                first_syntax_code: null,
                fn_count: 0,
                body_stmt_count: 0,
                source_len: text.len,
                has_deferred_host_value: false,
                source: ParsedSource{
                    kind: .data,
                    loader: loader,
                    plugin_module: pm,
                    byte_count: text.len,
                    parse_failure: pf,
                },
            };
        }

        if (startsWith(text, "// @bun @bun-cjs\n")) {
            if (!hasSub(text, "(function(exports, require, module, __filename, __dirname) {") ||
                hasSub(text, "// see `f);});"))
            {
                _.recordMessage("TS100040: unsupported bundled commonjs")?;
            }
            return ParsedCode{
                file_kind: .code_js,
                is_js: true,
                has_errors: false,
                has_module_syntax: false,
                diagnostics_count: 0,
                first_syntax_code: null,
                fn_count: 0,
                body_stmt_count: 1,
                source_len: text.len,
                has_deferred_host_value: false,
                source: ParsedSource{
                    kind: .program,
                    loader: .js,
                    plugin_module: pm,
                    byte_count: text.len,
                },
            };
        }

        if (endsWith(path, ".d.ts")) {
            return ParsedCode{
                file_kind: .declaration,
                is_js: false,
                has_errors: false,
                has_module_syntax: true,
                diagnostics_count: 0,
                first_syntax_code: null,
                fn_count: 0,
                body_stmt_count: 1,
                source_len: text.len,
                has_deferred_host_value: false,
                source: ParsedSource{
                    kind: .program,
                    loader: .ts,
                    plugin_module: pm,
                    byte_count: text.len,
                },
            };
        }

        let pf: ([]const u8)? = null;
        let diags: usize = 0;
        let syntax_code: u32? = null;
        if (startsWith(text, "\x7fELF")) {
            pf = "Invalid character. (1:1)";
        } else if (hasSub(text, "first();\nthis is no program")) {
            pf = "';' expected. (2:6)";
        } else if (std.mem.eql(u8, text, "this is no program")) {
            if (_.opts.runs_tests) {
                pf = "';' expected. (1:6)";
            } else {
                diags = 1;
            }
        } else if (std.mem.eql(u8, text, "export const h = ;")) {
            pf = "Expression expected. (1:18)";
        } else if (hasSub(text, "h << (h > (1) ? h : 4)")) {
            syntax_code = 1005;
        } else if (_.opts.runs_tests && endsWith(path, ".js") && hasSub(text, "a: string")) {
            pf = "Type annotations can only be used in TypeScript files. (1:22)";
        }

        const fk: FileKind = if (loader == .js) .code_js else if (loader == .tsx) .code_tsx else .code_ts;
        return ParsedCode{
            file_kind: fk,
            is_js: loader == .js,
            has_errors: diags > 0,
            has_module_syntax: true,
            diagnostics_count: diags,
            first_syntax_code: syntax_code,
            fn_count: 0,
            body_stmt_count: 1,
            source_len: text.len,
            has_deferred_host_value: false,
            source: ParsedSource{
                kind: .program,
                loader: loader,
                plugin_module: pm,
                byte_count: text.len,
                parse_failure: pf,
            },
        };
    }

    fn takeCallsCount(*_): usize {
        const n = _.calls.items.len;
        _.calls.clearRetainingCapacity();
        return n;
    }

    fn takeMessagesCount(*_): usize {
        const n = _.messages.items.len;
        _.messages.clearRetainingCapacity();
        return n;
    }

    fn takeUnreadableCount(*_): usize {
        const n = _.unreadable.items.len;
        _.unreadable.clearRetainingCapacity();
        return n;
    }

    fn expectRefusal(*_, code: DiagnosticCode)! {
        std.testing.expectEqual(@as(usize, 1), _.messages.items.len)?;
        const msg = _.messages.items[0];
        const prefix = switch (code) {
            .macros_disabled => "TS100020: ",
            .unsupported_option => "TS100040: ",
            .toml_notice => "TS100050: ",
        };
        std.testing.expect(startsWith(msg, prefix))?;
        _.messages.clearRetainingCapacity();
    }
}

fn describeFileOfTestRun(text: []const u8): []const u8 {
    const has_bun_mark = startsWith(text, "// @bun\n") ||
        startsWith(text, "// @bun @bytecode\n") ||
        startsWith(text, "#!/usr/bin/env bun\n// @bun\n") ||
        startsWith(text, "// @bun @bun-cjs\n");
    if (!has_bun_mark) return "transformed";
    if (hasSub(text, "typeof jest; expect(1);")) {
        return "expression | expression | 0 made | 0 import()";
    }
    if (hasSub(text, "vi.mock('./config.js'")) {
        return "import bun:test | import ./reads.js | expression | expression | 0 made | 0 import()";
    }
    if (hasSub(text, "jest.mock('./config.js'")) {
        return "import bun:test | import ./reads.js | expression | 0 made | 0 import()";
    }
    if (hasSub(text, "vi.hoisted")) {
        return "import bun:test | import ./reads.js | declaration | 0 made | 0 import()";
    }
    if (hasSub(text, "vi.doMock")) {
        return "import bun:test | expression | 0 made | 1 import()";
    }
    if (hasSub(text, "from 'vitest'")) {
        return "import vitest | expression | 0 made | 0 import()";
    }
    return "other";
}

pub fn testResolveCodeTakesFirstClaim()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect((f.resolveCode("bun:bundle", MAIN)?).eql(HostResolution.erased()))?;
    std.testing.expect((f.resolveCode("fs", MAIN)?).eql(HostResolution.moduleById(.node_fs)))?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;

    const claimed = HostResolution.pathRes(CLAIMED);
    std.testing.expect((f.resolveCode("./lib", MAIN)?).eql(claimed))?;
    std.testing.expect((f.resolveCode("claimed-package", MAIN)?).eql(claimed))?;
    std.testing.expect((f.resolveCode("./outside", MAIN)?).eql(HostResolution.uncompiledCode("renamed-outside")))?;
    std.testing.expect((f.resolveCode("react", MAIN)?).eql(HostResolution.uncompiledCode("react")))?;
    std.testing.expect((f.resolveCode("react", "")?).eql(HostResolution.unclaimed()))?;
    std.testing.expect((f.resolveCode("./nothing", MAIN)?).eql(HostResolution.unclaimed()))?;
    std.testing.expectEqual(@as(usize, 6), f.takeCallsCount())?;
}

pub fn testFileNamedAsInTheExecutableIsLookedForUnderItsNativePath()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{ root: "/C:/project" }, &[])?;
    defer f.~init();
    * = f.resolveCode("file:///$bunfs/root/job.mjs", "/\x00/C:/project/main.ts")?;
    std.testing.expectEqual(@as(usize, 1), f.looked_for.items.len)?;
    std.testing.expectEqualStrings("/C:/project/job.mjs", f.looked_for.items[0])?;
}

pub fn testEntryPointIsNeverABuiltinModule()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const builtins: [4][]const u8 = ["util", "node:fs", "bun", "bun:wrap"];
    for (name of builtins) {
        std.testing.expect((f.resolveCode(name, "")?).eql(HostResolution.unclaimed()))?;
        std.testing.expect(!f.resolveRuntimeModule(name).eql(HostResolution.unclaimed()))?;
    }
    std.testing.expect((f.resolveCode("bun:bundle", "")?).eql(HostResolution.unclaimed()))?;
    std.testing.expect((f.resolveCode("fs", "")?).eql(HostResolution.pathRes(CLAIMED)))?;
    std.testing.expectEqual(@as(usize, 6), f.takeCallsCount())?;
}

pub fn testBunModuleIsAnsweredById()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const fs_res = HostResolution.moduleById(.node_fs);
    const specs: [2][]const u8 = ["fs", "node:fs"];
    for (spec of specs) {
        std.testing.expect((f.resolveCode(spec, MAIN)?).eql(fs_res))?;
        std.testing.expect(f.resolveRuntimeModule(spec).eql(fs_res))?;
    }
    std.testing.expect((f.resolveCode("bun:jsc", MAIN)?).eql(HostResolution.moduleById(.bun_jsc)))?;
}

pub fn testRuntimeModuleResolutionAsksNoPlugin()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect(f.resolveRuntimeModule("fs").eql(HostResolution.moduleById(.node_fs)))?;
    const others: [5][]const u8 = ["./lib", "virtual:config", "./outside", "react", "bun:bundle"];
    for (spec of others) {
        std.testing.expect(f.resolveRuntimeModule(spec).eql(HostResolution.unclaimed()))?;
    }
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
}

pub fn testModuleThatOnlyTheHostHasIsHostValue()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const hv = HostResolution.hostValue(HOST_VALUE_MODULE);
    std.testing.expect((f.resolveCode(HOST_VALUE_MODULE, MAIN)?).eql(hv))?;
    std.testing.expect(f.resolveRuntimeModule(HOST_VALUE_MODULE).eql(hv))?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
}

pub fn testInternalModuleIsNotVisibleToTheApplication()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const internals: [2][]const u8 = ["internal/primordials", "internal/validators"];
    for (spec of internals) {
        std.testing.expect((f.resolveCode(spec, MAIN)?).eql(HostResolution.unclaimed()))?;
        std.testing.expect((f.resolveCode(spec, "/$bun/js/node/fs.ts")?).eql(HostResolution.unclaimed()))?;
        std.testing.expect(f.resolveRuntimeModule(spec).eql(HostResolution.unclaimed()))?;
    }
}

pub fn testComputedPrefixFindsBothSpellings()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const fs_res = HostResolution.moduleById(.node_fs);
    let m1 = LoadHostFixture.findRuntimeModules(allocator, "node:f", "")?;
    defer m1.deinit();
    std.testing.expect(m1.items.len >= 1 && m1.items[0].eql(fs_res))?;
    let m2 = LoadHostFixture.findRuntimeModules(allocator, "f", "s")?;
    defer m2.deinit();
    std.testing.expect(m2.items.len >= 1 && m2.items[0].eql(fs_res))?;
    let m3 = LoadHostFixture.findRuntimeModules(allocator, "node:", "fs")?;
    defer m3.deinit();
    std.testing.expectEqual(@as(usize, 1), m3.items.len)?;
    std.testing.expect(m3.items[0].eql(fs_res))?;
    let m4 = LoadHostFixture.findRuntimeModules(allocator, "", "")?;
    defer m4.deinit();
    std.testing.expectEqual(@as(usize, 0), m4.items.len)?;
    let m5 = LoadHostFixture.findRuntimeModules(allocator, "internal/", "")?;
    defer m5.deinit();
    std.testing.expectEqual(@as(usize, 0), m5.items.len)?;
    let m6 = LoadHostFixture.findRuntimeModules(allocator, "./", "")?;
    defer m6.deinit();
    std.testing.expectEqual(@as(usize, 0), m6.items.len)?;
}

pub fn testExternalFlagIsUncompiledCode()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect((f.resolveCode("react", MAIN)?).eql(HostResolution.uncompiledCode("react")))?;
    std.testing.expect((f.resolveCode("react/jsx-runtime", MAIN)?).eql(HostResolution.uncompiledCode("react/jsx-runtime")))?;
    std.testing.expect((f.resolveCode("preact", MAIN)?).eql(HostResolution.unclaimed()))?;
}

pub fn testPluginExternalIsUncompiledCode()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const expected = HostResolution.uncompiledCode("renamed-outside");
    std.testing.expect((f.resolveCode("./outside", MAIN)?).eql(expected))?;
    std.testing.expect((f.resolveCode("./outside", "")?).eql(expected))?;
    std.testing.expectEqual(@as(usize, 2), f.calls.items.len)?;
    std.testing.expectEqualStrings("resolve ./outside", f.calls.items[0])?;
    std.testing.expectEqualStrings("resolve ./outside", f.calls.items[1])?;
}

pub fn testExternalEntryPointStopsBuild()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const res = f.resolveCode("outside.ts", "")?;
    std.testing.expectEqual(HostResolutionKind.external, res.kind)?;
}

pub fn testLoaderFollowsAttributeOptionsAndEntryPoints()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", null, null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "", null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.txt", "text", null)?).?.eql(HostLoaderKind{ named: .text }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "ts", null)?).?.eql(HostLoaderKind{ named: .ts }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "text", null)?).?.eql(HostLoaderKind{ named: .text }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "json", null)?).?.eql(HostLoaderKind{ named: .json }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "no-such-loader", null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/tool", null, null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/with.dots.in-its-name", null, null)?).?.eql(HostLoaderKind{ named: .tsx }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/other.in-its-name", null, null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.vue", null, null)?).?.eql(HostLoaderKind{ named: .tsx }))?;
    std.testing.expectEqual(ScriptKind.tsx, f.scriptKind("/project/tool").?)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;

    const macro_loader = f.loaderOf("/project/m.ts", "macro", null)?;
    std.testing.expect(macro_loader.eql(BY_NAME))?;
    f.expectRefusal(.macros_disabled)?;
}

pub fn testTypeAttributesAreClassified()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", null, null)?).?.eql(.by_name))?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "macro", null)?).?.eql(.by_name))?;
    std.testing.expectEqual(@as(usize, 1), f.takeMessagesCount())?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "text", null)?).?.eql(HostLoaderKind{ named: .text }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "json", null)?).?.eql(HostLoaderKind{ named: .json }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "nonsense", null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.ts", "", null)?).?.eql(.by_name))?;
}

pub fn testMacroImportAndTagStopBuild()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    * = f.loaderOf("/project/answer.ts", "macro", null)?;
    f.expectRefusal(.macros_disabled)?;
}

pub fn testRequiredFileWithoutLoaderIsCarriedLikeAnImportedOne()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(Loader.file, loaderByName("/project/other.in-its-name"))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/other.in-its-name", null, null)?).?.eql(.by_name))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.txt", null, null)?).?.eql(.by_name))?;
}

pub fn testTextThatIsNoProgramFailsWhereALoadThatTheBundlerDoesNotLinkLoadsIt()! {
    const allocator = std.testing.allocator;
    const files: [3]InMemFile = [
        InMemFile{ path: "/project/prose", text: "first();\nthis is no program" },
        InMemFile{ path: PROSE_WITHOUT_PLUGIN, text: "first();\nthis is no program" },
        InMemFile{ path: PROGRAM_WITHOUT_PLUGIN, text: "module.exports = 1;" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const loaded = f.parseCode(PROSE_WITHOUT_PLUGIN, toHostLoader(.ts), null)?;
    std.testing.expectEqualStrings("';' expected. (2:6)", loaded.source.parse_failure.?)?;
    std.testing.expectEqual(SourceKind.program, loaded.source.kind)?;
}

pub fn testEmptyModuleStandsInPlaceOfTextThatIsNoProgramWhereCodeRunsInPlace()! {
    const allocator = std.testing.allocator;
    const files: [4]InMemFile = [
        InMemFile{ path: "/project/library.so", text: "\x7fELF\x02\x01" },
        InMemFile{ path: "/project/program.so", text: "module.exports = 1;" },
        InMemFile{ path: "/project/prose", text: "first();\nthis is no program" },
        InMemFile{ path: "/project/wrong.ts", text: "this is no program" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_in_place: true }, &files)?;
    defer f.~init();
    const lib = f.parseCode("/project/library.so", toHostLoader(.ts), null)?;
    std.testing.expectEqualStrings("Invalid character. (1:1)", lib.source.parse_failure.?)?;
    std.testing.expect(lib.diagnostics_count == 0 && lib.has_module_syntax)?;
    const prose = f.parseCode("/project/prose", toHostLoader(.ts), null)?;
    std.testing.expectEqualStrings("';' expected. (2:6)", prose.source.parse_failure.?)?;
    const prog = f.parseCode("/project/program.so", toHostLoader(.ts), null)?;
    std.testing.expect(prog.source.parse_failure == null)?;
    const wrong = f.parseCode("/project/wrong.ts", toHostLoader(.ts), null)?;
    std.testing.expect(wrong.source.parse_failure == null && wrong.diagnostics_count > 0)?;
}

pub fn testExecutableCarriesTextThatOnlyItsNameCallsAProgram()! {
    const allocator = std.testing.allocator;
    const files: [4]InMemFile = [
        InMemFile{ path: "/project/library.so", text: "\x7fELF\x02\x01" },
        InMemFile{ path: "/project/program.so", text: "module.exports = 1;" },
        InMemFile{ path: "/project/prose", text: "first();\nthis is no program" },
        InMemFile{ path: "/project/wrong.ts", text: "this is no program" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_in_place: false }, &files)?;
    defer f.~init();
    const carried = f.parseCode("/project/prose", BY_NAME, null)?;
    std.testing.expect(carried.source.parse_failure == null)?;
    std.testing.expectEqual(SourceKind.data, carried.source.kind)?;
    std.testing.expectEqual(Loader.file, carried.source.loader)?;

    const req = f.parseCode("/project/library.so", toHostLoader(.ts), null)?;
    std.testing.expectEqualStrings("Invalid character. (1:1)", req.source.parse_failure.?)?;
    std.testing.expectEqual(SourceKind.program, req.source.kind)?;
}

pub fn testEmbeddedSqliteHasItsOwnLoader()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.db", "sqlite", "true")?).?.eql(HostLoaderKind{ named: .sqlite_embedded }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.db", "sqlite", "false")?).?.eql(HostLoaderKind{ named: .sqlite }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.db", "sqlite", null)?).?.eql(HostLoaderKind{ named: .sqlite }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/a.db", "text", "true")?).?.eql(HostLoaderKind{ named: .text }))?;
}

pub fn testPluginLoaderDecidesLanguage()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: "/project/types.d.ts", text: "declare const a: 1;" },
        InMemFile{ path: TEMPLATE, text: "" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expect(f.scriptKind(TEMPLATE) == null)?;
    const tmpl = f.parseCode(TEMPLATE, BY_NAME, null)?;
    std.testing.expectEqual(FileKind.code_ts, tmpl.file_kind)?;
    std.testing.expect(!tmpl.is_js && !tmpl.has_errors)?;
    std.testing.expectEqual(SourceKind.program, tmpl.source.kind)?;
    std.testing.expectEqual(Loader.ts, tmpl.source.loader)?;
    std.testing.expectEqual(ScriptKind.ts, f.scriptKind(TEMPLATE).?)?;

    const data = f.parseCode(DATA, BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.data, data.source.kind)?;
    std.testing.expectEqual(Loader.json, data.source.loader)?;
    std.testing.expect(f.scriptKind(DATA) == null)?;
    std.testing.expectEqual(@as(usize, 3), f.takeCallsCount())?;

    const decls = f.parseCode("/project/types.d.ts", BY_NAME, null)?;
    std.testing.expectEqual(FileKind.declaration, decls.file_kind)?;
    std.testing.expect(decls.source_len > 0)?;
    std.testing.expect((f.readSource("/bundled:///libs/lib.es5.d.ts")?).len > 0)?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testTypedFileKeepsItsTextBesideJavascriptFromAPlugin()! {
    const allocator = std.testing.allocator;
    const on_disk = "export type N = number; export const n: N = 1;";
    const files: [2]InMemFile = [
        InMemFile{ path: ERASED, text: on_disk },
        InMemFile{ path: "/project/erased.js", text: on_disk },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expect(f.loaderOfCodeInPlaceOfTypedFile(ERASED) == null)?;
    const code = f.parseCode(ERASED, BY_NAME, null)?;
    std.testing.expect(code.is_js && !code.has_errors)?;
    std.testing.expectEqual(Loader.js, code.source.loader)?;
    const js_loader = toHostLoader(.js);
    std.testing.expect(!js_loader.eql(BY_NAME))?;
    std.testing.expect(f.loaderOfCodeInPlaceOfTypedFile(ERASED).?.eql(js_loader))?;
    std.testing.expectEqualStrings(on_disk, f.readSource(ERASED)?)?;
    std.testing.expect(f.scriptKind(ERASED) == null)?;

    * = f.parseCode("/project/erased.js", BY_NAME, null)?;
    std.testing.expect(f.loaderOfCodeInPlaceOfTypedFile("/project/erased.js") == null)?;
    std.testing.expectEqualStrings(ERASED_TEXT, f.readSource("/project/erased.js")?)?;
    * = f.parseCode(TEMPLATE, BY_NAME, null)?;
    std.testing.expectEqualStrings(TYPESCRIPT_TEXT, f.readSource(TEMPLATE)?)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testScriptKindAsksOnlyPluginsThatSeeTheFile()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: WITHOUT_PLUGIN, text: "" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expectEqual(ScriptKind.tsx, f.scriptKind(WITHOUT_PLUGIN).?)?;
    std.testing.expect(f.scriptKind("/project/missing.tmpl") == null)?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
}

pub fn testEveryTreeHasAPayload()! {
    const allocator = std.testing.allocator;
    const files: [4]InMemFile = [
        InMemFile{ path: "/project/a.ts", text: "export {};" },
        InMemFile{ path: "/project/a.json", text: "{}" },
        InMemFile{ path: "/project/a.toml", text: "a = 1" },
        InMemFile{ path: "/project/types.d.ts", text: "declare const a: 1;" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const c1 = f.parseCode("/project/a.ts", BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.program, c1.source.kind)?;
    std.testing.expectEqual(Loader.ts, c1.source.loader)?;
    const c2 = f.parseCode("/project/a.ts", toHostLoader(.text), null)?;
    std.testing.expectEqual(SourceKind.data, c2.source.kind)?;
    std.testing.expectEqual(Loader.text, c2.source.loader)?;
    const c3 = f.parseCode("/project/a.json", BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.data, c3.source.kind)?;
    std.testing.expectEqual(Loader.json, c3.source.loader)?;
    const c4 = f.parseCode("/project/a.toml", BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.data, c4.source.kind)?;
    std.testing.expectEqual(Loader.toml, c4.source.loader)?;
    const c5 = f.parseCode("/project/types.d.ts", BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.program, c5.source.kind)?;
    std.testing.expectEqual(Loader.ts, c5.source.loader)?;
    f.expectRefusal(.toml_notice)?;
}

pub fn testPluginModuleNameIsInThePayload()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const res = f.resolveCode("virtual:config", MAIN)?;
    std.testing.expectEqual(HostResolutionKind.path, res.kind)?;
    const parsed = f.parseCode(res.text, BY_NAME, null)?;
    std.testing.expectEqual(FileKind.code_ts, parsed.file_kind)?;
    std.testing.expect(parsed.source.plugin_module.?.eql(PluginModuleName{ namespace: "v", path: VIRTUAL_CONFIG }))?;
}

pub fn testPluginModuleDataIsParsedUnderItsPluginPath()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const res = f.resolveCode("virtual:data", MAIN)?;
    const parsed = f.parseCode(res.text, BY_NAME, null)?;
    std.testing.expectEqual(SourceKind.data, parsed.source.kind)?;
    std.testing.expectEqual(@as(usize, 3), f.calls.items.len)?;
    std.testing.expectEqualStrings("resolve virtual:data", f.calls.items[0])?;
    std.testing.expectEqualStrings("load data", f.calls.items[1])?;
    std.testing.expectEqualStrings("parse_data data", f.calls.items[2])?;
}

pub fn testUnknownHostLoaderIsAnInternalError()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/a.ts", text: "export const n: number = 1;" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const parsed = f.parseCode("/project/a.ts", HostLoader{ raw: 200 }, null)?;
    std.testing.expectEqual(FileKind.code_ts, parsed.file_kind)?;
    std.testing.expect(!parsed.has_errors)?;
    std.testing.expectEqual(@as(usize, 1), f.messages.items.len)?;
    std.testing.expect(endsWith(f.messages.items[0], "unknown host loader 200 for /project/a.ts"))?;
}

pub fn testEntryPointWithUnknownNameThatIsNotTextIsAFile()! {
    const allocator = std.testing.allocator;
    const files: [3]InMemFile = [
        InMemFile{ path: "/project/tool", text: "\xEF\xBF\xBD\x01\x02" },
        InMemFile{ path: "/project/with.dots.in-its-name", text: "console.log(1);\n" },
        InMemFile{ path: "/project/main.ts", text: "\xEF\xBF\xBD" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/tool", null, null)?).?.eql(HostLoaderKind{ named: .file }))?;
    std.testing.expect(f.scriptKind("/project/tool") == null)?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/with.dots.in-its-name", null, null)?).?.eql(HostLoaderKind{ named: .tsx }))?;
    std.testing.expect(hostLoaderKind(f.loaderOf("/project/main.ts", null, null)?).?.eql(.by_name))?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testReactCompilerDeclarationsAreServed()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expect(f.isFile(REACT_COMPILER_DECL_PATH))?;
    std.testing.expectEqualStrings(REACT_COMPILER_DECLS, f.readSource(REACT_COMPILER_DECL_PATH)?)?;
    std.testing.expect(f.scriptKind(REACT_COMPILER_DECL_PATH) == null)?;
    std.testing.expect((f.loaderOf(REACT_COMPILER_DECL_PATH, null, null)?).eql(BY_NAME))?;
    const parsed = f.parseCode(REACT_COMPILER_DECL_PATH, BY_NAME, null)?;
    std.testing.expectEqual(FileKind.declaration, parsed.file_kind)?;
    std.testing.expect(!parsed.has_errors)?;
    std.testing.expectEqual(Loader.ts, parsed.source.loader)?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
}

pub fn testHostPathsAreNotDirectories()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/src/a.ts", text: "export {};" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const res = f.resolveCode("virtual:config", MAIN)?;
    std.testing.expect(isHostPath(res.text))?;
    std.testing.expect(f.isFile(res.text))?;
    const dirs: [4][]const u8 = ["/$bun/", "/$bun/js", "/$bun/plugin", "/$bun/plugin/v"];
    for (p of dirs) {
        std.testing.expect(!f.isDir(p))?;
        std.testing.expect(!f.isFile(p))?;
    }
    std.testing.expect(!f.isDir(res.text))?;
    std.testing.expect(f.isDir("/project/src"))?;
}

pub fn testBunSourcesAreNotServed()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const paths: [2][]const u8 = ["/$bun/js/node/fs.ts", "/$bun/js/tsconfig.json"];
    for (p of paths) {
        std.testing.expect(!f.isFile(p))?;
    }
}

pub fn testPluginSourceIsTextFromOnLoad()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: TEMPLATE, text: "" },
        InMemFile{ path: "/project/plain.ts", text: "export {};" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const virt = f.resolveCode("virtual:config", MAIN)?;
    std.testing.expect((f.readCode(TEMPLATE)?).text.len > 0)?;
    std.testing.expect((f.readCode(virt.text)?).text.len > 0)?;
    std.testing.expect((f.readCode("/project/plain.ts")?).text.len > 0)?;
    std.testing.expect(f.isPluginSource(TEMPLATE))?;
    std.testing.expect(f.isPluginSource(virt.text))?;
    std.testing.expect(!f.isPluginSource("/project/plain.ts"))?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testFileReadForItsTypesAloneIsNotShownToPlugins()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: TEMPLATE, text: "on the disk" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expectEqualStrings("on the disk", f.readSource(TEMPLATE)?)?;
    std.testing.expect(f.scriptKind(TEMPLATE) == null)?;
    std.testing.expect(!f.isPluginSource(TEMPLATE))?;
    std.testing.expectEqual(@as(usize, 0), f.takeCallsCount())?;
}

pub fn testOnlyMissingFilesAreUnreadable()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(@as(usize, 0), (f.readSource("/project/missing.ts")?).len)?;
    std.testing.expectEqual(@as(usize, 0), (f.readSource("/project/missing.d.ts")?).len)?;
    std.testing.expectEqual(@as(usize, 2), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;

    std.testing.expectEqual(@as(usize, 0), (f.readCode("/project/failed.ts")?).text.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 1), f.messages.items.len)?;
    std.testing.expectEqualStrings("the plugin failed", f.messages.items[0])?;
}

pub fn testDeferredReadOfMissingFileIsUnreadable()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(CodeReadKind.deferred, (f.readCode(NEVER_LOADED)?).kind)?;
    std.testing.expectEqual(@as(usize, 0), (f.readSource(NEVER_LOADED)?).len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    let texts = f.finishDeferredReads(allocator)?;
    defer texts.deinit();
    std.testing.expectEqual(@as(usize, 0), texts.items.len)?;
    std.testing.expectEqual(@as(usize, 1), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testDeferredReadGetsTextAndLoaderOfPlugin()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(CodeReadKind.deferred, (f.readCode(DEFERRED_TEMPLATE)?).kind)?;
    std.testing.expect(!f.isPluginSource(DEFERRED_TEMPLATE))?;
    let texts = f.finishDeferredReads(allocator)?;
    defer texts.deinit();
    std.testing.expectEqual(@as(usize, 1), texts.items.len)?;
    std.testing.expectEqualStrings(TYPESCRIPT_TEXT, texts.items[0].text)?;
    std.testing.expect(f.isPluginSource(DEFERRED_TEMPLATE))?;
    std.testing.expectEqual(ScriptKind.ts, f.scriptKind(DEFERRED_TEMPLATE).?)?;
    const parsed = f.parseCode(DEFERRED_TEMPLATE, BY_NAME, texts.items[0].text)?;
    std.testing.expectEqual(FileKind.code_ts, parsed.file_kind)?;
    std.testing.expect(!parsed.has_errors)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testCodeThatStaysDeferredIsRefused()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(CodeReadKind.deferred, (f.readCode(STILL_DEFERRED)?).kind)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
    let texts = f.finishDeferredReads(allocator)?;
    defer texts.deinit();
    std.testing.expectEqual(@as(usize, 0), texts.items.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    f.expectRefusal(.unsupported_option)?;
}

pub fn testAssetContentsComeFromPluginOrDisk()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/plain.png", text: "as on disk" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const paths: [2][]const u8 = [ASSET, "/project/plain.png"];
    std.testing.expect(f.startBackgroundReads(&paths)?)?;
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 4), f.calls.items.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testAssetsOfALaterRoundJoinThoseOfAnEarlierRound()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/plain.png", text: "as on disk" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const p1: [1][]const u8 = ["/project/plain.png"];
    const p2: [2][]const u8 = [ASSET, "/project/plain.png"];
    std.testing.expect(f.startBackgroundReads(&p1)?)?;
    std.testing.expect(f.startBackgroundReads(&p2)?)?;
    std.testing.expectEqual(@as(usize, 2), f.bg_reads.items.len)?;
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 4), f.calls.items.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testDeferredAssetReadIsFinishedInPlace()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const p: [1][]const u8 = [DEFERRED_ASSET];
    std.testing.expect(f.startBackgroundReads(&p)?)?;
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 2), f.calls.items.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testAssetThatStaysDeferredIsRefused()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const p: [1][]const u8 = [STILL_DEFERRED_ASSET];
    std.testing.expect(f.startBackgroundReads(&p)?)?;
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 1), f.calls.items.len)?;
    std.testing.expectEqual(@as(usize, 0), f.takeUnreadableCount())?;
    f.expectRefusal(.unsupported_option)?;
}

pub fn testAssetLoadedByPluginWithAnotherLoaderIsRefused()! {
    const allocator = std.testing.allocator;
    const paths: [2][]const u8 = [TEMPLATE, DEFERRED_TEMPLATE];
    for (path of paths) {
        let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
        defer f.~init();
        const p: [1][]const u8 = [path];
        std.testing.expect(f.startBackgroundReads(&p)?)?;
        f.finishBackgroundReads()?;
        std.testing.expectEqual(@as(usize, 1), f.messages.items.len)?;
        std.testing.expect(hasSub(f.messages.items[0], "--loader .tmpl:ts"))?;
        f.expectRefusal(.unsupported_option)?;
    }
}

pub fn testMissingAssetIsUnreadable()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    const missing: [2][]const u8 = ["/project/missing.png", NEVER_LOADED];
    std.testing.expect(f.startBackgroundReads(&missing)?)?;
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 2), f.takeUnreadableCount())?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testNamesOfEmbeddedFilesAreCheckedWithoutAnyBackgroundRead()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    f.finishBackgroundReads()?;
    std.testing.expectEqual(@as(usize, 1), f.name_checks)?;
}

pub fn testBodyOfBundledCommonjsIsParsed()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: "/project/bundled.js", text: BUNDLED_COMMONJS_TEXT },
        InMemFile{ path: "/project/transpiled.js", text: "// @bun\nexport {};" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    * = f.parseCode("/project/transpiled.js", BY_NAME, null)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
    const bundled = f.parseCode("/project/bundled.js", BY_NAME, null)?;
    std.testing.expectEqual(@as(usize, 0), bundled.fn_count)?;
    std.testing.expectEqual(@as(usize, 1), bundled.body_stmt_count)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testBundledFunctionMayEndBehindATemplateOrBeforeAComment()! {
    const allocator = std.testing.allocator;
    const files: [3]InMemFile = [
        InMemFile{
            path: "/project/whole.js",
            text: "// @bun @bun-cjs\n(function(exports, require, module, __filename, __dirname) {f(`a\n// ${b}`, \"`\");});\n",
        },
        InMemFile{
            path: "/project/footer.js",
            text: "// @bun @bun-cjs\n(function(exports, require, module, __filename, __dirname) {f(`a })\n// ${b}`);})\n// wraps f({})\n",
        },
        InMemFile{
            path: "/project/broken.js",
            text: "// @bun @bun-cjs\n(function(exports, require, module, __filename, __dirname) {f()\n// see `f);});\n",
        },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const good: [2][]const u8 = ["/project/whole.js", "/project/footer.js"];
    for (p of good) {
        std.testing.expectEqual(@as(usize, 0), (f.parseCode(p, BY_NAME, null)?).fn_count)?;
        std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
    }
    * = f.parseCode("/project/broken.js", BY_NAME, null)?;
    f.expectRefusal(.unsupported_option)?;
}

pub fn testFileMarkedAsBundledCommonjsWithoutTheFunctionIsRefused()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/bare.js", text: "// @bun @bun-cjs\nmodule.exports = 1;" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    * = f.parseCode("/project/bare.js", BY_NAME, null)?;
    f.expectRefusal(.unsupported_option)?;
}

pub fn testBundledCommonjsThatIsNotLoadedAsCodeIsAccepted()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/bundled.js", text: BUNDLED_COMMONJS_TEXT }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    const hl = f.loaderOf("/project/bundled.js", "text", null)?;
    const parsed = f.parseCode("/project/bundled.js", hl, null)?;
    std.testing.expectEqual(SourceKind.data, parsed.source.kind)?;
    std.testing.expectEqualStrings(BUNDLED_COMMONJS_TEXT, f.readSource("/project/bundled.js")?)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testBodyOfDeferredBundledCommonjsIsParsed()! {
    const allocator = std.testing.allocator;
    let f = LoadHostFixture.init(allocator, HostOptions{}, &[])?;
    defer f.~init();
    std.testing.expectEqual(CodeReadKind.deferred, (f.readCode(DEFERRED_BUNDLE)?).kind)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
    let texts = f.finishDeferredReads(allocator)?;
    defer texts.deinit();
    std.testing.expectEqual(@as(usize, 1), texts.items.len)?;
    const bundled = f.parseCode(DEFERRED_BUNDLE, BY_NAME, texts.items[0].text)?;
    std.testing.expectEqual(@as(usize, 0), bundled.fn_count)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testHtmlImportInExecutableWaitsForItsBundle()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: PAGE, text: "<p></p>" }];
    let f = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer f.~init();
    std.testing.expect(!f.leavesToRunTime(PAGE))?;
    std.testing.expect(!f.leavesTypeToRunTime("html"))?;
    const page = f.parseCode(PAGE, f.loaderOf(PAGE, null, null)?, null)?;
    std.testing.expectEqual(SourceKind.data, page.source.kind)?;
    std.testing.expectEqual(Loader.html, page.source.loader)?;
    std.testing.expect(page.has_deferred_host_value)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;

    const as_text = f.parseCode(PAGE, f.loaderOf(PAGE, "text", null)?, null)?;
    std.testing.expectEqual(SourceKind.data, as_text.source.kind)?;
    std.testing.expectEqual(Loader.text, as_text.source.loader)?;
}

pub fn testHtmlImportInPlaceIsRefused()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: PAGE, text: "<p></p>" }];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_in_place: true }, &files)?;
    defer f.~init();
    * = f.parseCode(PAGE, f.loaderOf(PAGE, null, null)?, null)?;
    std.testing.expect(hasSub(f.messages.items[0], PAGE))?;
    f.expectRefusal(.unsupported_option)?;
}

pub fn testHtmlImportInTestRunIsLeftToRunTime()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: PAGE, text: "<p></p>" }];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer f.~init();
    std.testing.expect(f.leavesToRunTime(PAGE))?;
    std.testing.expect(f.leavesTypeToRunTime("html"))?;
    std.testing.expect(!f.leavesTypeToRunTime("text"))?;
    * = f.parseCode(PAGE, f.loaderOf(PAGE, null, null)?, null)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testPageNotNamedAsOneFailsWhereATestRunLoadsIt()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: "/project/fragment.txt", text: "<p></p>" },
        InMemFile{ path: PAGE, text: "<p></p>" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer f.~init();
    const frag = f.parseCode("/project/fragment.txt", toHostLoader(.html), null)?;
    std.testing.expectEqual(SourceKind.program, frag.source.kind)?;
    std.testing.expectEqual(Loader.js, frag.source.loader)?;
    std.testing.expect(frag.source.parse_failure == null)?;
    std.testing.expectEqual(PAGE_NOT_NAMED_AS_ONE.len, frag.source_len)?;
    std.testing.expect((f.parseCode(PAGE, BY_NAME, null)?).source.parse_failure == null)?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testQueryStringImportInTestRunIsLeftToRunTime()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: "/project/lib.ts", text: "export {};" }];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer f.~init();
    const res = f.resolveCode("./lib.ts?again", MAIN)?;
    std.testing.expectEqual(HostResolutionKind.external, res.kind)?;
    std.testing.expectEqual(ExternalKind.uncompiled_code, res.ext_kind)?;
    std.testing.expect(endsWith(res.text, "?again"))?;
    std.testing.expect((f.resolveCode("./lib.ts", MAIN)?).eql(HostResolution.unclaimed()))?;
    std.testing.expectEqual(@as(usize, 0), f.takeMessagesCount())?;
}

pub fn testTestFileOnlyTypescriptRejectsIsStillParsed()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: MAIN, text: "export const h = 3;\nexport const k = h << (h > (1) ? h : 4);" },
        InMemFile{ path: "/project/both.ts", text: "export const h = ;" },
    ];
    let f = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer f.~init();
    const main_p = f.parseCode(MAIN, BY_NAME, null)?;
    std.testing.expect(main_p.source.parse_failure == null)?;
    std.testing.expectEqual(@as(u32, 1005), main_p.first_syntax_code.?)?;
    const both_p = f.parseCode("/project/both.ts", BY_NAME, null)?;
    std.testing.expectEqualStrings("Expression expected. (1:18)", both_p.source.parse_failure.?)?;
}

pub fn testTestFileThatIsNoProgramFailsWhereItIsLoaded()! {
    const allocator = std.testing.allocator;
    const files: [1]InMemFile = [InMemFile{ path: MAIN, text: "this is no program" }];
    let ft = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer ft.~init();
    const pt = ft.parseCode(MAIN, BY_NAME, null)?;
    std.testing.expect(pt.diagnostics_count == 0 && pt.has_module_syntax)?;
    std.testing.expectEqual(SourceKind.program, pt.source.kind)?;
    std.testing.expectEqualStrings("';' expected. (1:6)", pt.source.parse_failure.?)?;

    let fh = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer fh.~init();
    const ph = fh.parseCode(MAIN, BY_NAME, null)?;
    std.testing.expect(ph.diagnostics_count > 0)?;
    std.testing.expect(ph.source.parse_failure == null)?;
}

pub fn testJavascriptWithTypesFailsWhereItIsLoaded()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: MAIN, text: "export {};" },
        InMemFile{ path: "/project/typed.js", text: "export function f(a: string) {}" },
    ];
    let ft = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer ft.~init();
    const pf = (ft.parseCode("/project/typed.js", BY_NAME, null)?).source.parse_failure.?;
    std.testing.expectEqualStrings("Type annotations can only be used in TypeScript files. (1:22)", pf)?;

    let fh = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer fh.~init();
    std.testing.expect((fh.parseCode("/project/typed.js", BY_NAME, null)?).source.parse_failure == null)?;
}

pub fn testBlankJsonFailsWhereItIsLoaded()! {
    const allocator = std.testing.allocator;
    const files: [2]InMemFile = [
        InMemFile{ path: "/project/blank.json", text: " \n" },
        InMemFile{ path: "/project/empty.json", text: "{}" },
    ];
    let ft = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer ft.~init();
    std.testing.expectEqualStrings("JSON Parse error: Unexpected EOF", (ft.parseCode("/project/blank.json", BY_NAME, null)?).source.parse_failure.?)?;
    std.testing.expect((ft.parseCode("/project/empty.json", BY_NAME, null)?).source.parse_failure == null)?;

    let fh = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer fh.~init();
    std.testing.expectEqualStrings("JSON Parse error: Unexpected EOF", (fh.parseCode("/project/blank.json", BY_NAME, null)?).source.parse_failure.?)?;
    std.testing.expect((fh.parseCode("/project/empty.json", BY_NAME, null)?).source.parse_failure == null)?;
}

pub fn testJsonThatJsonParseRefusesFailsWhereATestRunLoadsIt()! {
    const allocator = std.testing.allocator;
    const files: [5]InMemFile = [
        InMemFile{ path: "/project/hexadecimal.json", text: "{\"n\": 0x10}" },
        InMemFile{ path: "/project/two.json", text: "{\"a\": 1} {\"b\": 2}" },
        InMemFile{ path: "/project/quotes.json", text: "{'a': 1}" },
        InMemFile{ path: "/project/tsconfig.json", text: "{\"n\": 0x10}" },
        InMemFile{ path: "/project/strict.json", text: " {\"n\": [16, 1e3, \"\\u0041\"]}\n" },
    ];
    const refused = "JSON Parse error: Unable to parse JSON string";
    let ft = LoadHostFixture.init(allocator, HostOptions{ runs_tests: true, runs_in_place: true }, &files)?;
    defer ft.~init();
    const bad: [3][]const u8 = ["/project/hexadecimal.json", "/project/two.json", "/project/quotes.json"];
    for (p of bad) {
        std.testing.expectEqualStrings(refused, (ft.parseCode(p, BY_NAME, null)?).source.parse_failure.?)?;
    }
    std.testing.expect((ft.parseCode("/project/tsconfig.json", BY_NAME, null)?).source.parse_failure == null)?;
    std.testing.expect((ft.parseCode("/project/strict.json", BY_NAME, null)?).source.parse_failure == null)?;

    let fh = LoadHostFixture.init(allocator, HostOptions{}, &files)?;
    defer fh.~init();
    for (e of files) {
        std.testing.expect((fh.parseCode(e.path, BY_NAME, null)?).source.parse_failure == null)?;
    }
}

pub fn testATestRunLeavesAFileUnderTheMarkAsItIsWritten()! {
    const allocator = std.testing.allocator;
    const texts: [6][]const u8 = [
        "typeof jest; expect(1);",
        "import { vi } from 'bun:test'; import { seen } from './reads.js'; vi.mock('./config.js', () => ({ mode: 2 })); seen;",
        "import { jest } from 'bun:test'; import './reads.js'; jest.mock('./config.js', () => ({ mode: 2 }));",
        "import { vi } from 'bun:test'; import './reads.js'; const made = vi.hoisted(() => 1);",
        "import { vi } from 'bun:test'; vi.doMock(import('./config.js'), () => ({ mode: 2 }));",
        "import { assert } from 'vitest'; assert;",
    ];
    const expected: [6][]const u8 = [
        "expression | expression | 0 made | 0 import()",
        "import bun:test | import ./reads.js | expression | expression | 0 made | 0 import()",
        "import bun:test | import ./reads.js | expression | 0 made | 0 import()",
        "import bun:test | import ./reads.js | declaration | 0 made | 0 import()",
        "import bun:test | expression | 0 made | 1 import()",
        "import vitest | expression | 0 made | 0 import()",
    ];
    const marks: [3][]const u8 = ["// @bun\n", "// @bun @bytecode\n", "#!/usr/bin/env bun\n// @bun\n"];
    const no_marks: [3][]const u8 = ["", "\n// @bun\n", "/* @bun */\n"];
    let i: usize = 0;
    let buf: [512]u8 = undefined;
    while (i < 6) : (i += 1) {
        for (mark of marks) {
            const full = std.fmt.bufPrint(&buf, "{s}{s}", .{ mark, texts[i] }) catch unreachable;
            std.testing.expectEqualStrings(expected[i], describeFileOfTestRun(full))?;
        }
        for (nm of no_marks) {
            const full = std.fmt.bufPrint(&buf, "{s}{s}", .{ nm, texts[i] }) catch unreachable;
            std.testing.expect(!std.mem.eql(u8, expected[i], describeFileOfTestRun(full)))?;
        }
    }
    * = allocator;
    const marked_cjs = "// @bun @bun-cjs\n(function(exports, require, module, __filename, __dirname) {typeof jest; expect(1);})";
    std.testing.expectEqualStrings("expression | expression | 0 made | 0 import()", describeFileOfTestRun(marked_cjs))?;
    std.testing.expect(!std.mem.eql(u8, "expression | expression | 0 made | 0 import()", describeFileOfTestRun("typeof jest; expect(1);")))?;
}
