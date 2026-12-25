// Source: bun-v1.5.0 src/aot/load/host.rs | Eco: decouple

import builtin from "builtin";

pub type CallId = u32; pub type ExprId = u32; pub type StmtId = u32; pub type Atom = u32;
pub type Loader = u8; pub type HostLoader = u16; pub type HostModuleId = u32;
pub type Platforms = u32;

pub const LOADER_JS: Loader = 1; pub const LOADER_JSX: Loader = 2; pub const LOADER_TS: Loader = 3;
pub const LOADER_TSX: Loader = 4; pub const LOADER_JSON: Loader = 5; pub const LOADER_FILE: Loader = 6;
pub const LOADER_TEXT: Loader = 7; pub const LOADER_TOML: Loader = 8; pub const LOADER_YAML: Loader = 9;
pub const LOADER_WASM: Loader = 10; pub const LOADER_HTML: Loader = 11; pub const LOADER_NAPI: Loader = 12;
pub const LOADER_SQLITE: Loader = 13; pub const LOADER_SQLITE_EMBEDDED: Loader = 14;
pub const LOADER_MD: Loader = 15; pub const LOADER_BUNSH: Loader = 16;

pub const BY_NAME: HostLoader = 0;
pub const HOST_ROOT: []const u8 = "/$bun/";
pub const FOLDER_OF_DATABASE: []const u8 = "bun:sqlite:db/";
pub const IMPORT_PHASE_TARGET: []const u8 = "%phase-target";
pub const COMPILER_DECLARATIONS_PATH: []const u8 = "/$bun/compiler.d.ts";
pub const COMPILER_DECLARATIONS_TEXT: []const u8 = "declare namespace Bun {}\n";
pub const REACT_COMPILER_DECL_PATH: []const u8 = "/$bun/react-compiler.d.ts";
pub const REACT_COMPILER_DECL_TEXT: []const u8 = "declare module 'react/compiler-runtime' { export function c(size: number): any[]; }\n";
pub const OTHER_NAMES_OF_TEST_RUNNER_PATH: []const u8 = "/$bun/test-runner-names.d.ts";
pub const OTHER_NAMES_OF_TEST_RUNNER_TEXT: []const u8 = "declare const describe: any; declare const test: any; declare const expect: any;\n";
pub const GLOBALS_OF_TEST_RUNNER: []const u8 = "/$bun/test-runner-globals.d.ts";
pub const GLOBALS_THAT_NOTHING_DECLARES_PATH: []const u8 = "/$bun/globals-undeclared.d.ts";
pub const GLOBALS_THAT_NOTHING_DECLARES_TEXT: []const u8 = "declare var __dirname: string; declare var __filename: string;\n";
pub const RUNTIME_TYPE_ROOT: []const u8 = "/$bun/types";

pub const BUNDLE_MODULE: []const u8 = "bun:bundle";
pub const EMPTY_MODULE: []const u8 = "export {};";
pub const JSON_PARSE_ERROR: []const u8 = "JSON Parse error: Unable to parse JSON string";
pub const JSON_PARSE_ERROR_FOR_BLANK_TEXT: []const u8 = "JSON Parse error: Unexpected EOF";
pub const PAGE_NOT_NAMED_AS_ONE: []const u8 = "export default undefined;\nthrow new Error(\"bun test --aot imports an HTML page only from a file that is named as one, like page.html\");\n";

pub const EXTENSIONS_OF_ENTRY_POINT_SOURCES: [7][]const u8 = [ "ts", "tsx", "jsx", "mjs", "mts", "cjs", "cts" ];
pub const ALL_DATA_TYPES: [8][]const u8 = [ "json", "jsonc", "json5", "toml", "yaml", "xml", "text", "file" ];

pub enum CaseSensitivity: u8 { Sensitive, Insensitive }
pub enum CodeGenerationFromStrings: u8 { Allowed, Strict }
pub enum ModuleFormat: u8 { Esm, Cjs, Unknown }
pub enum ModuleDetection: u8 { Auto, Force }
pub enum ExternalKind: u8 { UncompiledCode, HostValue }
pub enum CodeImportKind: u8 { EntryPoint, Import, Require }
pub enum CodeImportForm: u8 { Static, Dynamic, ResolveOnly, Macro, WrittenByHost, Guess }
pub enum ImportPhase: u8 { Evaluation, Defer, Source }
pub enum TreeChange: u8 { Unchanged, Changed, ChangedAndUnfinished }
pub enum SourceKind: u8 { Program, Data, Virtual }
pub enum PathStyle: u8 { Posix, Windows }
pub enum LanguageMembers: u8 { AskedOfText, LeftToUnseenCode }
pub enum DiagnosticKind: u8 { Syntax, Js, EarlyError, Other }
pub enum ScriptKind: u8 {
    Js, Jsx, Ts, Tsx,
    fn is_javascript(): bool { return _ == .Js || _ == .Jsx; }
    fn differs_from_name(path: []const u8): bool {
        if (std.mem.endsWith(u8, path, ".ts") || std.mem.endsWith(u8, path, ".mts") || std.mem.endsWith(u8, path, ".cts")) return _ != .Ts;
        if (std.mem.endsWith(u8, path, ".tsx")) return _ != .Tsx;
        if (std.mem.endsWith(u8, path, ".jsx")) return _ != .Jsx;
        if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".cjs")) return _ != .Js;
        return true;
    }
}

pub enum ServedBy: u8 { PluginModule, Declarations, RuntimeTypes, Disk }
pub enum ModuleTextKind: u8 { Text, Deferred, Missing, Failed }
pub enum FileStamp: u8 { Immutable, Mutable }

pub struct TextRange { start: usize = 0, end: usize = 0 }
pub struct ByteRange { start: u32 = 0, end: u32 = 0 }
pub struct DiagnosticItem { kind: DiagnosticKind = .Other, code: u32 = 0, start: u32 = 0, message: []const u8 = "" }

fn dup_bytes(allocator: std.mem.Allocator, s: []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(s)?;
    return out;
}

pub fn parent_directory(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) return path[0..idx];
    return "";
}

pub fn basename_of(path: []const u8): []const u8 {
    if (idx := std.mem.lastIndexOfScalar(u8, path, '/')) return path[idx + 1 ..];
    return path;
}

pub fn extension_of(path: []const u8): []const u8 {
    const base = basename_of(path);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        if (dot > 0) return base[dot..];
    }
    return "";
}

pub fn is_host_path(path: []const u8): bool {
    return path.len >= HOST_ROOT.len && path[1] == HOST_ROOT[1] && std.mem.startsWith(u8, path, HOST_ROOT);
}

pub fn is_declaration_file_name(path: []const u8): bool {
    return std.mem.endsWith(u8, path, ".d.ts") || std.mem.endsWith(u8, path, ".d.mts") || std.mem.endsWith(u8, path, ".d.cts");
}

pub fn is_bundled_path(path: []const u8): bool {
    return std.mem.startsWith(u8, path, "/$bun/lib/");
}

pub fn is_url_with_text(name: []const u8): bool {
    return std.mem.startsWith(u8, name, "data:") || std.mem.startsWith(u8, name, "blob:");
}

pub fn is_all_whitespace(text: []const u8): bool {
    for (b of text) { if (!std.ascii.isWhitespace(b)) return false; }
    return true;
}

pub fn is_short_blank_text(text: []const u8): bool {
    return text.len <= 16 && is_all_whitespace(text);
}

pub fn appears_to_be_binary(contents: []const u8): bool {
    const check_len = @min(contents.len, 8000);
    let i: usize = 0;
    while (i < check_len) : (i += 1) {
        if (contents[i] == 0) return true;
    }
    return false;
}

pub fn is_regular_file(path: []const u8): bool {
    if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return false;
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .file;
}

pub fn is_directory_on_disk(path: []const u8): bool {
    if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return false;
    const st = std.fs.cwd().statFile(path) catch return false;
    return st.kind == .directory;
}

pub fn script_kind_of(loader: Loader): ScriptKind? {
    return switch (loader) {
        LOADER_JS => .Js,
        LOADER_JSX => .Jsx,
        LOADER_TS => .Ts,
        LOADER_TSX => .Tsx,
        else => null,
    };
}

pub fn gives_data(loader: Loader): bool {
    return loader == LOADER_JSON || loader == LOADER_TEXT || loader == LOADER_TOML ||
        loader == LOADER_YAML || loader == LOADER_FILE || loader == LOADER_MD;
}

pub fn parses_text_as_data(loader: Loader): bool {
    return loader == LOADER_JSON || loader == LOADER_TOML || loader == LOADER_YAML || loader == LOADER_TEXT;
}

pub fn loader_reads_raw_bytes(loader: Loader): bool {
    return loader == LOADER_FILE || loader == LOADER_WASM || loader == LOADER_SQLITE || loader == LOADER_SQLITE_EMBEDDED;
}

pub fn loader_name_str(loader: Loader): []const u8 {
    return switch (loader) {
        LOADER_JS => "js", LOADER_JSX => "jsx", LOADER_TS => "ts", LOADER_TSX => "tsx",
        LOADER_JSON => "json", LOADER_FILE => "file", LOADER_TEXT => "text", LOADER_TOML => "toml",
        LOADER_YAML => "yaml", LOADER_WASM => "wasm", LOADER_HTML => "html", LOADER_NAPI => "napi",
        LOADER_SQLITE => "sqlite", LOADER_SQLITE_EMBEDDED => "sqlite", LOADER_MD => "md", LOADER_BUNSH => "sh",
        else => "file",
    };
}

pub fn loader_from_type_attribute(attr: []const u8): Loader? {
    if (std.mem.eql(u8, attr, "json") || std.mem.eql(u8, attr, "jsonc") || std.mem.eql(u8, attr, "json5")) return LOADER_JSON;
    if (std.mem.eql(u8, attr, "text")) return LOADER_TEXT;
    if (std.mem.eql(u8, attr, "file")) return LOADER_FILE;
    if (std.mem.eql(u8, attr, "toml")) return LOADER_TOML;
    if (std.mem.eql(u8, attr, "yaml")) return LOADER_YAML;
    if (std.mem.eql(u8, attr, "wasm")) return LOADER_WASM;
    if (std.mem.eql(u8, attr, "html")) return LOADER_HTML;
    if (std.mem.eql(u8, attr, "sqlite")) return LOADER_SQLITE;
    if (std.mem.eql(u8, attr, "md")) return LOADER_MD;
    if (std.mem.eql(u8, attr, "js")) return LOADER_JS;
    if (std.mem.eql(u8, attr, "jsx")) return LOADER_JSX;
    if (std.mem.eql(u8, attr, "ts")) return LOADER_TS;
    if (std.mem.eql(u8, attr, "tsx")) return LOADER_TSX;
    return null;
}

pub fn loader_by_name(path: []const u8): Loader {
    if (std.mem.endsWith(u8, path, ".ts") || std.mem.endsWith(u8, path, ".mts") || std.mem.endsWith(u8, path, ".cts")) return LOADER_TS;
    if (std.mem.endsWith(u8, path, ".tsx")) return LOADER_TSX;
    if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs") || std.mem.endsWith(u8, path, ".cjs")) return LOADER_JS;
    if (std.mem.endsWith(u8, path, ".jsx")) return LOADER_JSX;
    if (std.mem.endsWith(u8, path, ".json") || std.mem.endsWith(u8, path, ".jsonc")) return LOADER_JSON;
    if (std.mem.endsWith(u8, path, ".txt")) return LOADER_TEXT;
    if (std.mem.endsWith(u8, path, ".toml")) return LOADER_TOML;
    if (std.mem.endsWith(u8, path, ".yaml") || std.mem.endsWith(u8, path, ".yml")) return LOADER_YAML;
    if (std.mem.endsWith(u8, path, ".wasm")) return LOADER_WASM;
    if (std.mem.endsWith(u8, path, ".html") || std.mem.endsWith(u8, path, ".htm")) return LOADER_HTML;
    if (std.mem.endsWith(u8, path, ".node")) return LOADER_NAPI;
    if (std.mem.endsWith(u8, path, ".md")) return LOADER_MD;
    if (std.mem.endsWith(u8, path, ".sh")) return LOADER_BUNSH;
    return LOADER_FILE;
}

pub fn to_host_loader(loader: Loader, path: []const u8): HostLoader {
    if (loader == loader_by_name(path)) return BY_NAME;
    return u16(loader) + 1;
}

pub fn to_host_loader_of_attribute(loader: Loader): HostLoader {
    return u16(loader) + 1;
}

pub fn is_taken_by_written_type(default_loader: Loader, written: Loader): bool {
    return written != default_loader && (written == LOADER_TEXT || written == LOADER_FILE || written == LOADER_JSON);
}

pub fn count_folders(path: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, path, '/');
    while (seg := it.next()) { if (seg.len > 0) count += 1; }
    return count;
}

pub fn count_levels_above(rel_path: []const u8): usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, rel_path, '/');
    while (seg := it.next()) {
        if (std.mem.eql(u8, seg, "..")) count += 1 else if (seg.len > 0 && !std.mem.eql(u8, seg, ".")) break;
    }
    return count;
}

pub fn count_highest_level_on_way(way: []const u8): usize {
    let depth: usize = 0;
    let highest: usize = 0;
    let it = std.mem.splitScalar(u8, way, '/');
    while (seg := it.next()) {
        if (std.mem.eql(u8, seg, "..") || std.mem.eql(u8, seg, "_.._")) {
            depth += 1;
            if (depth > highest) highest = depth;
        } else if (seg.len > 0 && !std.mem.eql(u8, seg, ".")) {
            if (depth > 0) depth -= 1;
        }
    }
    return highest;
}

pub fn is_bundled_commonjs(text: []const u8): bool {
    return std.mem.startsWith(u8, text, "// @bun @bun-cjs");
}

pub fn find_transpiled_mark(text: []const u8): usize? {
    return std.mem.indexOf(u8, text, "// @bun");
}

pub fn is_taken_by_json_parse(text: []const u8): bool {
    const trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (trimmed.len == 0) return false;
    const c = trimmed[0];
    return c == '{' || c == '[' || c == '"' || c == 't' || c == 'f' || c == 'n' || c == '-' || (c >= '0' && c <= '9');
}

pub fn has_vite_suffix(query: []const u8): bool {
    return std.mem.eql(u8, query, "?raw") || std.mem.eql(u8, query, "?url") ||
        std.mem.eql(u8, query, "?inline") || std.mem.eql(u8, query, "?worker");
}

pub fn find_worker_constructor(query: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, query, "?worker")) return "Worker";
    if (std.mem.eql(u8, query, "?sharedworker")) return "SharedWorker";
    return null;
}

pub fn normalize_path_alloc(allocator: std.mem.Allocator, base: []const u8, rel: []const u8): std.array_list.Managed(u8)! {
    let segs = std.array_list.Managed([]const u8).init(allocator);
    defer segs.deinit();
    const is_abs = rel.len > 0 && rel[0] == '/';
    if (!is_abs) {
        let it1 = std.mem.splitScalar(u8, base, '/');
        while (s := it1.next()) { if (s.len > 0 && !std.mem.eql(u8, s, ".")) segs.append(s)?; }
    }
    let it2 = std.mem.splitScalar(u8, rel, '/');
    while (s := it2.next()) {
        if (s.len == 0 || std.mem.eql(u8, s, ".")) continue;
        if (std.mem.eql(u8, s, "..")) { if (segs.items.len > 0) * = segs.pop(); } else segs.append(s)?;
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (is_abs || (base.len > 0 && base[0] == '/')) out.append('/')?;
    let i: usize = 0;
    while (i < segs.items.len) : (i += 1) { if (i > 0) out.append('/')?; out.appendSlice(segs.items[i])?; }
    return out;
}

pub fn to_path_case(allocator: std.mem.Allocator, path: []const u8, cs: CaseSensitivity): std.array_list.Managed(u8)! {
    if (cs == .Insensitive) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        for (b of path) out.append(std.ascii.toLower(b))?;
        return out;
    }
    return dup_bytes(allocator, path);
}

pub fn compute_relative_path(allocator: std.mem.Allocator, base: []const u8, target: []const u8): (std.array_list.Managed(u8)?)! {
    let b_segs = std.array_list.Managed([]const u8).init(allocator); defer b_segs.deinit();
    let t_segs = std.array_list.Managed([]const u8).init(allocator); defer t_segs.deinit();
    let it1 = std.mem.splitScalar(u8, base, '/');
    while (s := it1.next()) { if (s.len > 0) b_segs.append(s)?; }
    let it2 = std.mem.splitScalar(u8, target, '/');
    while (s := it2.next()) { if (s.len > 0) t_segs.append(s)?; }
    let common: usize = 0;
    while (common < b_segs.items.len && common < t_segs.items.len) : (common += 1) {
        if (!std.mem.eql(u8, b_segs.items[common], t_segs.items[common])) break;
    }
    let out = std.array_list.Managed(u8).init(allocator); errdefer out.deinit();
    let first = true;
    let ups = b_segs.items.len - common;
    let i: usize = 0;
    while (i < ups) : (i += 1) { if (!first) out.append('/')?; first = false; out.appendSlice("..")?; }
    let j = common;
    while (j < t_segs.items.len) : (j += 1) { if (!first) out.append('/')?; first = false; out.appendSlice(t_segs.items[j])?; }
    if (out.items.len == 0) out.append('.')?;
    return out;
}

pub fn describe_parse_failure(allocator: std.mem.Allocator, diagnostics: []const DiagnosticItem, text: []const u8): (std.array_list.Managed(u8)?)! {
    let first_opt: DiagnosticItem? = null;
    for (d of diagnostics) { if (d.kind == .Syntax) { first_opt = d; break; } }
    if (first_opt == null) {
        for (d of diagnostics) { if (d.kind == .Js) { first_opt = d; break; } }
    }
    const first = first_opt ?? return null;
    const limit = @min(text.len, usize(first.start));
    let line: usize = 1;
    let last_nl: usize = 0;
    let has_nl = false;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (text[i] == '\n') { line += 1; last_nl = i; has_nl = true; }
    }
    const col: usize = if (has_nl) (limit - last_nl) else (limit + 1);
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(if (first.message.len > 0) first.message else "Syntax error")?;
    let buf: [64]u8 = undefined;
    const loc_str = std.fmt.bufPrint(&buf, " ({d}:{d})", .{ line, col }) catch "";
    out.appendSlice(loc_str)?;
    return out;
}

pub struct FileLeftOutByPattern {
    folder_of_text: std.array_list.Managed(u8),
    start: std.array_list.Managed(u8),
    end: std.array_list.Managed(u8),
    begins_with_dot: bool,
    needs_extension: bool,
    path: std.array_list.Managed(u8),

    static fn init_copy(
        allocator: std.mem.Allocator,
        folder: []const u8, start: []const u8, end: []const u8,
        begins_with_dot: bool, needs_extension: bool, path: []const u8,
    ): FileLeftOutByPattern! {
        let f = dup_bytes(allocator, folder)?; errdefer f.deinit();
        let s = dup_bytes(allocator, start)?; errdefer s.deinit();
        let e = dup_bytes(allocator, end)?; errdefer e.deinit();
        let p = dup_bytes(allocator, path)?; errdefer p.deinit();
        return FileLeftOutByPattern{
            folder_of_text: f, start: s, end: e,
            begins_with_dot: begins_with_dot, needs_extension: needs_extension, path: p,
        };
    }

    static fn clone_from(allocator: std.mem.Allocator, src: FileLeftOutByPattern): FileLeftOutByPattern! {
        return FileLeftOutByPattern.init_copy(allocator, src.folder_of_text.items, src.start.items, src.end.items, src.begins_with_dot, src.needs_extension, src.path.items);
    }

    fn written_at(): [3][]const u8 {
        return [ _.folder_of_text.items, _.start.items, _.end.items ];
    }

    fn eql(other: FileLeftOutByPattern): bool {
        return _.begins_with_dot == other.begins_with_dot && _.needs_extension == other.needs_extension &&
            std.mem.eql(u8, _.folder_of_text.items, other.folder_of_text.items) &&
            std.mem.eql(u8, _.start.items, other.start.items) &&
            std.mem.eql(u8, _.end.items, other.end.items) &&
            std.mem.eql(u8, _.path.items, other.path.items);
    }

    ~init() { _.folder_of_text.deinit(); _.start.deinit(); _.end.deinit(); _.path.deinit(); }
}

pub struct FileTakenByType {
    folder_of_text: std.array_list.Managed(u8),
    start: std.array_list.Managed(u8),
    end: std.array_list.Managed(u8),
    written_type: std.array_list.Managed(u8),
    path: std.array_list.Managed(u8),

    static fn init_copy(
        allocator: std.mem.Allocator,
        folder: []const u8, start: []const u8, end: []const u8,
        written_type: []const u8, path: []const u8,
    ): FileTakenByType! {
        let f = dup_bytes(allocator, folder)?; errdefer f.deinit();
        let s = dup_bytes(allocator, start)?; errdefer s.deinit();
        let e = dup_bytes(allocator, end)?; errdefer e.deinit();
        let w = dup_bytes(allocator, written_type)?; errdefer w.deinit();
        let p = dup_bytes(allocator, path)?; errdefer p.deinit();
        return FileTakenByType{ folder_of_text: f, start: s, end: e, written_type: w, path: p };
    }

    static fn clone_from(allocator: std.mem.Allocator, src: FileTakenByType): FileTakenByType! {
        return FileTakenByType.init_copy(allocator, src.folder_of_text.items, src.start.items, src.end.items, src.written_type.items, src.path.items);
    }

    fn written_at(): [4][]const u8 {
        return [ _.folder_of_text.items, _.start.items, _.end.items, _.written_type.items ];
    }

    fn eql(other: FileTakenByType): bool {
        return std.mem.eql(u8, _.folder_of_text.items, other.folder_of_text.items) &&
            std.mem.eql(u8, _.start.items, other.start.items) &&
            std.mem.eql(u8, _.end.items, other.end.items) &&
            std.mem.eql(u8, _.written_type.items, other.written_type.items) &&
            std.mem.eql(u8, _.path.items, other.path.items);
    }

    ~init() { _.folder_of_text.deinit(); _.start.deinit(); _.end.deinit(); _.written_type.deinit(); _.path.deinit(); }
}

pub struct ResolveWhoseFoldersBringNothing {
    file: std.array_list.Managed(u8),
    written_at: ExprId,
    found_by_search_that_goes_on_above: std.array_list.Managed(u8),
    is_found_in_listed_folders_alone: bool,

    static fn clone_from(allocator: std.mem.Allocator, src: ResolveWhoseFoldersBringNothing): ResolveWhoseFoldersBringNothing! {
        let f = dup_bytes(allocator, src.file.items)?; errdefer f.deinit();
        let found = dup_bytes(allocator, src.found_by_search_that_goes_on_above.items)?; errdefer found.deinit();
        return ResolveWhoseFoldersBringNothing{
            file: f, written_at: src.written_at,
            found_by_search_that_goes_on_above: found,
            is_found_in_listed_folders_alone: src.is_found_in_listed_folders_alone,
        };
    }

    fn eql(other: ResolveWhoseFoldersBringNothing): bool {
        return _.written_at == other.written_at &&
            _.is_found_in_listed_folders_alone == other.is_found_in_listed_folders_alone &&
            std.mem.eql(u8, _.file.items, other.file.items) &&
            std.mem.eql(u8, _.found_by_search_that_goes_on_above.items, other.found_by_search_that_goes_on_above.items);
    }

    ~init() { _.file.deinit(); _.found_by_search_that_goes_on_above.deinit(); }
}

pub struct UnreachedFile {
    path: std.array_list.Managed(u8),
    display_path: std.array_list.Managed(u8),
    kind: SourceKind,
    loader: Loader,
    byte_count: usize,
    loads: std.array_list.Managed(std.array_list.Managed(u8)),
    asked_for_by: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn clone_from(allocator: std.mem.Allocator, src: UnreachedFile): UnreachedFile! {
        let p = dup_bytes(allocator, src.path.items)?; errdefer p.deinit();
        let dp = dup_bytes(allocator, src.display_path.items)?; errdefer dp.deinit();
        let loads = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        errdefer { for (*l of loads.items) l.deinit(); loads.deinit(); }
        for (l of src.loads.items) loads.append(dup_bytes(allocator, l.items)?)?;
        let asked = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
        errdefer { for (*a of asked.items) a.deinit(); asked.deinit(); }
        for (a of src.asked_for_by.items) asked.append(dup_bytes(allocator, a.items)?)?;
        return UnreachedFile{
            path: p, display_path: dp, kind: src.kind, loader: src.loader,
            byte_count: src.byte_count, loads: loads, asked_for_by: asked,
        };
    }

    ~init() {
        _.path.deinit(); _.display_path.deinit();
        for (*l of _.loads.items) l.deinit(); _.loads.deinit();
        for (*a of _.asked_for_by.items) a.deinit(); _.asked_for_by.deinit();
    }
}

pub struct FileSizeEntry { path: std.array_list.Managed(u8), size: u64, ~init() { _.path.deinit(); } }
pub struct ModuleReadFiles {
    module: std.array_list.Managed(u8),
    files: std.array_list.Managed(FileSizeEntry),
    ~init() { _.module.deinit(); for (*f of _.files.items) f.~init(); _.files.deinit(); }
}

pub struct ValueSourceEntry {
    user: std.array_list.Managed(u8),
    sources: std.array_list.Managed(std.array_list.Managed(u8)),
    ~init() { _.user.deinit(); for (*s of _.sources.items) s.deinit(); _.sources.deinit(); }
}

pub struct PathSizeEntry { path: std.array_list.Managed(u8), size: usize, ~init() { _.path.deinit(); } }
pub struct PathLevelEntry { path: std.array_list.Managed(u8), level: usize, ~init() { _.path.deinit(); } }
pub struct PathBoolEntry { path: std.array_list.Managed(u8), value: bool, ~init() { _.path.deinit(); } }
pub struct PathPair { key: std.array_list.Managed(u8), target: std.array_list.Managed(u8), ~init() { _.key.deinit(); _.target.deinit(); } }
pub struct ExtraExt { ext: std.array_list.Managed(u8), kind: ScriptKind, ~init() { _.ext.deinit(); } }
pub struct LoaderOverride { ext: []const u8, loader: Loader }
pub struct InMemoryFile { path: []const u8, contents: []const u8 }
pub struct EntryText { name: []const u8, contents: []const u8, loader: Loader }
pub struct PluginModuleName { namespace: std.array_list.Managed(u8), path: std.array_list.Managed(u8), ~init() { _.namespace.deinit(); _.path.deinit(); } }
pub struct FileWithQuery { file: std.array_list.Managed(u8), query: std.array_list.Managed(u8), ~init() { _.file.deinit(); _.query.deinit(); } }

pub struct QueryModuleEntry {
    full_path: std.array_list.Managed(u8),
    file: std.array_list.Managed(u8),
    query: std.array_list.Managed(u8),
    text_override: std.array_list.Managed(u8)?,
    phase_target: std.array_list.Managed(u8)?,
    is_phase: bool,

    ~init() {
        _.full_path.deinit(); _.file.deinit(); _.query.deinit();
        if (*t := _.text_override) t.deinit();
        if (*pt := _.phase_target) pt.deinit();
    }
}

pub struct ModulesWithQueries {
    allocator: std.mem.Allocator,
    entries: std.array_list.Managed(QueryModuleEntry),

    static fn init(allocator: std.mem.Allocator): ModulesWithQueries {
        return ModulesWithQueries{ allocator: allocator, entries: std.array_list.Managed(QueryModuleEntry).init(allocator) };
    }

    fn find_index(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) { if (std.mem.eql(u8, _.entries.items[i].full_path.items, path)) return i; }
        return null;
    }

    fn file_behind(path: []const u8): []const u8 {
        if (idx := _.find_index(path)) return _.entries.items[idx].file.items;
        return path;
    }

    fn text_in_place_of_file(path: []const u8): ([]const u8)? {
        if (idx := _.find_index(path)) {
            if (t := _.entries.items[idx].text_override) return t.items;
        }
        return null;
    }

    fn target_of_phase(path: []const u8): ([]const u8)? {
        if (idx := _.find_index(path)) {
            if (pt := _.entries.items[idx].phase_target) return pt.items;
        }
        return null;
    }

    fn is_module_of_phase(path: []const u8): bool {
        if (idx := _.find_index(path)) return _.entries.items[idx].is_phase;
        return false;
    }

    fn add(*_, path: []const u8, query: []const u8): std.array_list.Managed(u8)! {
        let full = dup_bytes(_.allocator, path)?; errdefer full.deinit();
        full.appendSlice(query)?;
        if (_.find_index(full.items) == null) {
            _.entries.append(QueryModuleEntry{
                full_path: dup_bytes(_.allocator, full.items)?,
                file: dup_bytes(_.allocator, path)?,
                query: dup_bytes(_.allocator, query)?,
                text_override: null, phase_target: null, is_phase: false,
            })?;
        }
        return full;
    }

    fn add_module_of_phase(*_, file: []const u8, name: []const u8, text: []const u8, target: ([]const u8)?): std.array_list.Managed(u8)! {
        let full = dup_bytes(_.allocator, file)?; errdefer full.deinit();
        full.append('?')?; full.appendSlice(name)?;
        if (_.find_index(full.items) == null) {
            const pt_opt: std.array_list.Managed(u8)? = if (t := target) dup_bytes(_.allocator, t)? else null;
            _.entries.append(QueryModuleEntry{
                full_path: dup_bytes(_.allocator, full.items)?,
                file: dup_bytes(_.allocator, file)?,
                query: dup_bytes(_.allocator, name)?,
                text_override: dup_bytes(_.allocator, text)?,
                phase_target: pt_opt, is_phase: true,
            })?;
        }
        return full;
    }

    fn find_text(importer_file: []const u8, specifier: []const u8): (std.array_list.Managed(u8)?)! {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.file.items, importer_file) && std.mem.eql(u8, e.query.items, specifier) && e.text_override != null) {
                return dup_bytes(_.allocator, e.full_path.items)?;
            }
        }
        return null;
    }

    ~init() { for (*e of _.entries.items) e.~init(); _.entries.deinit(); }
}

pub struct StoredPluginModule {
    path: std.array_list.Managed(u8),
    namespace: std.array_list.Managed(u8),
    provider_path: std.array_list.Managed(u8),
    text: std.array_list.Managed(u8),
    loader: Loader,
    from_plugin: bool,
    is_entry_text: bool,
    is_deferred: bool,

    ~init() { _.path.deinit(); _.namespace.deinit(); _.provider_path.deinit(); _.text.deinit(); }
}

pub struct PluginModulesState {
    allocator: std.mem.Allocator,
    modules: std.array_list.Managed(StoredPluginModule),
    failed_loads: std.array_list.Managed(PathPair),
    holds_failures: bool,
    has_resolve_plugins_flag: bool,
    has_load_plugins_flag: bool,
    next_id: u32,

    static fn init(allocator: std.mem.Allocator): PluginModulesState {
        return PluginModulesState{
            allocator: allocator,
            modules: std.array_list.Managed(StoredPluginModule).init(allocator),
            failed_loads: std.array_list.Managed(PathPair).init(allocator),
            holds_failures: false, has_resolve_plugins_flag: false, has_load_plugins_flag: false, next_id: 1,
        };
    }

    fn find_index(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) { if (std.mem.eql(u8, _.modules.items[i].path.items, path)) return i; }
        return null;
    }

    fn loader_of_entry_text(path: []const u8): Loader? {
        if (idx := _.find_index(path)) {
            if (_.modules.items[idx].is_entry_text) return _.modules.items[idx].loader;
        }
        return null;
    }

    fn name_of_entry_text(path: []const u8): ([]const u8)? {
        if (idx := _.find_index(path)) {
            if (_.modules.items[idx].is_entry_text) return _.modules.items[idx].provider_path.items;
        }
        return null;
    }

    fn add_entry_text(*_, text: EntryText, levels: usize?): std.array_list.Managed(u8)! {
        let path = std.array_list.Managed(u8).init(_.allocator);
        errdefer path.deinit();
        let buf: [64]u8 = undefined;
        const id = _.next_id;
        _.next_id += 1;
        const suffix = if (lv := levels)
            (std.fmt.bufPrint(&buf, "/$bun/levels/{d}/entry-{d}", .{ lv, id }) catch "/$bun/entry")
        else
            (std.fmt.bufPrint(&buf, "/$bun/entry-{d}", .{ id }) catch "/$bun/entry");
        path.appendSlice(suffix)?;
        _.modules.append(StoredPluginModule{
            path: dup_bytes(_.allocator, path.items)?,
            namespace: dup_bytes(_.allocator, "entry")?,
            provider_path: dup_bytes(_.allocator, text.name)?,
            text: dup_bytes(_.allocator, text.contents)?,
            loader: text.loader, from_plugin: false, is_entry_text: true, is_deferred: false,
        })?;
        return path;
    }

    fn add_database(*_, specifier: []const u8): std.array_list.Managed(u8)! {
        let path = dup_bytes(_.allocator, "/$bun/db/")?; errdefer path.deinit();
        path.appendSlice(specifier)?;
        if (_.find_index(path.items) == null) {
            _.modules.append(StoredPluginModule{
                path: dup_bytes(_.allocator, path.items)?,
                namespace: dup_bytes(_.allocator, "sqlite")?,
                provider_path: dup_bytes(_.allocator, specifier)?,
                text: dup_bytes(_.allocator, "")?,
                loader: LOADER_SQLITE_EMBEDDED, from_plugin: false, is_entry_text: false, is_deferred: false,
            })?;
        }
        return path;
    }

    fn was_read(path: []const u8): bool { return _.find_index(path) != null; }

    fn plugin_loader(path: []const u8): Loader? {
        if (idx := _.find_index(path)) {
            if (_.modules.items[idx].from_plugin) return _.modules.items[idx].loader;
        }
        return null;
    }

    fn is_virtual(path: []const u8): bool {
        return _.find_index(path) != null && is_host_path(path);
    }

    fn provider_path(path: []const u8): []const u8 {
        if (idx := _.find_index(path)) return _.modules.items[idx].provider_path.items;
        return path;
    }

    ~init() {
        for (*m of _.modules.items) m.~init(); _.modules.deinit();
        for (*fl of _.failed_loads.items) fl.~init(); _.failed_loads.deinit();
    }
}

pub struct PathOptions {
    module_prefix: []const u8 = "/$bunfs/root/",
    root_directory: []const u8 = "/project",
    entry_point_names: []const []const u8 = "",
    entry_point_file_names: []const []const u8 = "",
}

pub struct AotOptions {
    runs_in_place: bool = false,
    runs_tests: bool = false,
    checks_only: bool = false,
    counts_executions: bool = false,
    loads_code_from_disk: bool = false,
    runs_in_several_realms: bool = false,
    embeds_function_source: bool = true,
    hides_names_flag: bool = false,
    code_generation_from_strings: CodeGenerationFromStrings = .Allowed,
    other_products: []const []const u8 = "",

    fn hides_names(): bool { return _.hides_names_flag; }
}

pub struct LoadOptions {
    project_root: []const u8 = "/project",
    runs_tests_flag: bool = false,
    loaders: []const LoaderOverride = "",
    externals: []const []const u8 = "",
    in_memory_files: []const InMemoryFile = "",
    entry_texts: []const EntryText = "",

    fn runs_tests(): bool { return _.runs_tests_flag; }
}

pub struct CodeHostOptions {
    working_directory: []const u8 = "/project",
    preserves_symlinks: bool = false,
    prefers_module_field: bool = false,
}

pub struct HostOptions {
    aot: AotOptions = AotOptions{},
    load: LoadOptions = LoadOptions{},
    code: CodeHostOptions = CodeHostOptions{},
    paths: PathOptions = PathOptions{},
    entry_points: []const []const u8 = "",
    lists_modules: bool = false,
    ignores_pure_annotations: bool = false,
}

pub struct RuntimeModuleEntry {
    specifier: []const u8,
    id: HostModuleId,
    is_host_value: bool = false,
    has_source: bool = false,
    replaced_by_object: bool = false,
}

pub union(enum) HostResolution {
    Unclaimed: void,
    Erased: void,
    Module: HostModuleId,
    Path: std.array_list.Managed(u8),
    External: ExternalResolution,

    ~init() {
        switch (_) {
            .Path *p => p.deinit(),
            .External *ex => ex.specifier.deinit(),
            else => {},
        }
    }
}

pub struct ExternalResolution {
    specifier: std.array_list.Managed(u8),
    kind: ExternalKind,
}

pub struct CodeRequest {
    specifier: []const u8,
    importer: []const u8,
    directory: []const u8,
    kind: CodeImportKind,
    form: CodeImportForm,
}

pub struct FileSearch {
    directory: []const u8,
    specifier: []const u8,
    kind: CodeImportKind,
    prefers_module_field: bool,
}

pub union(enum) FoundCode {
    File: FoundFileInfo,
    External: std.array_list.Managed(u8),
    NotFound: void,

    ~init() {
        switch (_) {
            .File *f => f.path.deinit(),
            .External *e => e.deinit(),
            .NotFound => {},
        }
    }
}

pub struct FoundFileInfo {
    path: std.array_list.Managed(u8),
    links_followed: bool,
    has_side_effects: bool,
}

pub struct LoaderRequest {
    path: []const u8,
    kind: CodeImportKind,
    is_linked_by_bundler: bool,
    type_attribute: ([]const u8)?,
    embed_attribute: ([]const u8)?,
}

pub struct ComputedCodeSite {
    folder: []const u8,
    type_attribute: ([]const u8)?,
}

pub struct ComputedCodeRequest {
    site: ComputedCodeSite,
    prefix: []const u8,
    suffix: []const u8,
}

pub struct PhaseRequest {
    importer: []const u8,
    specifier: []const u8,
    phase: ImportPhase,
    target_path: ([]const u8)?,
    host_module: HostModuleId?,
    is_external: bool,
    is_erased_or_not_found: bool,
    type_attribute: ([]const u8)?,
    embed_attribute: ([]const u8)?,
}

pub struct CodeRead {
    kind: ModuleTextKind,
    text: std.array_list.Managed(u8),

    ~init() { _.text.deinit(); }
}

pub struct ParsedSource {
    kind: SourceKind,
    loader: Loader,
    plugin_module: PluginModuleName?,
    file_with_query: FileWithQuery?,
    parse_failure: std.array_list.Managed(u8)?,
    is_language_assumed: bool,
    depends_on_more_than_source: bool,
    byte_count: usize,
    diagnostics: std.array_list.Managed(std.array_list.Managed(u8)),
    manual_mocks: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator, kind: SourceKind, loader: Loader): ParsedSource {
        return ParsedSource{
            kind: kind, loader: loader, plugin_module: null, file_with_query: null,
            parse_failure: null, is_language_assumed: false, depends_on_more_than_source: false,
            byte_count: 0,
            diagnostics: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            manual_mocks: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        if (*pm := _.plugin_module) pm.~init();
        if (*fq := _.file_with_query) fq.~init();
        if (*pf := _.parse_failure) pf.deinit();
        for (*d of _.diagnostics.items) d.deinit(); _.diagnostics.deinit();
        for (*m of _.manual_mocks.items) m.deinit(); _.manual_mocks.deinit();
    }
}

pub struct ParsedCodeResult {
    text: std.array_list.Managed(u8),
    source: ParsedSource,
    check_directive: bool?,

    ~init() { _.text.deinit(); _.source.~init(); }
}

pub struct DirEntries {
    files: std.array_list.Managed(std.array_list.Managed(u8)),
    directories: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): DirEntries {
        return DirEntries{
            files: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            directories: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*f of _.files.items) f.deinit(); _.files.deinit();
        for (*d of _.directories.items) d.deinit(); _.directories.deinit();
    }
}

pub struct PathAtRunTimeResult {
    ok_path: std.array_list.Managed(u8)?,
    err_range: TextRange?,

    ~init() { if (*p := _.ok_path) p.deinit(); }
}

pub struct FinishedFileInfo {
    path: []const u8,
    reaches_module_cache: bool = false,
    loses_sight_of_module_cache: bool = false,
    resets_modules: bool = false,
    may_store_path_of_main_module: bool = false,
    asks_for_unseen_code: bool = false,
    starts_workers_flag: bool = false,
    mentions_evaluator: bool = false,
    exposes_global_object: bool = false,
    scanned_modules: []const HostModuleId = "",
}

pub fn loader_named_by_path(overrides: []const LoaderOverride, path: []const u8): Loader? {
    for (ov of overrides) {
        if (std.mem.endsWith(u8, path, ov.ext)) return ov.loader;
    }
    const ext = extension_of(path);
    if (ext.len == 0) return null;
    const by_nm = loader_by_name(path);
    return if (by_nm != LOADER_FILE) by_nm else null;
}

pub fn loader_by_path(overrides: []const LoaderOverride, path: []const u8, kind: CodeImportKind): Loader {
    if (ov := loader_named_by_path(overrides, path)) return ov;
    if (kind == .EntryPoint) return LOADER_TSX;
    return loader_by_name(path);
}

pub fn is_external_specifier(externals: []const []const u8, specifier: []const u8): bool {
    for (ext of externals) {
        if (std.mem.eql(u8, ext, "*") || std.mem.eql(u8, ext, specifier)) return true;
        if (std.mem.endsWith(u8, ext, "/*")) {
            const prefix = ext[0 .. ext.len - 1];
            if (std.mem.startsWith(u8, specifier, prefix)) return true;
        }
    }
    return false;
}

pub fn compute_program_path(
    allocator: std.mem.Allocator,
    runs_in_place: bool,
    paths: PathOptions,
    levels: usize,
    native_path: []const u8,
    entry_index: usize?,
): std.array_list.Managed(u8)! {
    if (runs_in_place) return dup_bytes(allocator, native_path);
    if (idx := entry_index) {
        if (idx < paths.entry_point_names.len) {
            let out = dup_bytes(allocator, paths.module_prefix)?; errdefer out.deinit();
            out.appendSlice(paths.entry_point_names[idx])?;
            return out;
        }
    }
    let rel_opt = compute_relative_path(allocator, paths.root_directory, native_path)?;
    let out = dup_bytes(allocator, paths.module_prefix)?; errdefer out.deinit();
    if (levels > 0) {
        let i: usize = 0;
        while (i < levels) : (i += 1) out.appendSlice("_.._/")?;
    }
    if (rel := rel_opt) {
        out.appendSlice(rel.items)?;
        let dr = rel; dr.deinit();
    } else {
        out.appendSlice(basename_of(native_path))?;
    }
    return out;
}

pub struct LoadHost {
    allocator: std.mem.Allocator,
    case_sensitivity: CaseSensitivity,
    options: HostOptions,
    runtime_modules: []const RuntimeModuleEntry,
    plugins: PluginModulesState,
    modules_with_queries: ModulesWithQueries,
    entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    outfile: std.array_list.Managed(u8)?,
    other_products: std.array_list.Managed(std.array_list.Managed(u8)),
    files_left_out_by_patterns: std.array_list.Managed(FileLeftOutByPattern),
    files_taken_by_types: std.array_list.Managed(FileTakenByType),
    sizes_of_embedded_texts: std.array_list.Managed(PathSizeEntry),
    files_read_by_modules: std.array_list.Managed(ModuleReadFiles),
    unreached_files: std.array_list.Managed(UnreachedFile),
    value_sources: std.array_list.Managed(ValueSourceEntry),
    guesses_left_out_set: bool,
    guesses_left_out_file: std.array_list.Managed(u8)?,
    resolves_whose_folders_bring_nothing: std.array_list.Managed(ResolveWhoseFoldersBringNothing),
    found_entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    has_found_entry_points: bool,
    files_of_packages_that_worker_may_start: std.array_list.Managed(std.array_list.Managed(u8)),
    may_store_path_of_main_module: bool,
    may_load_files_again: bool,
    may_start_workers: bool,
    has_file_that_asks_for_what_unseen_code_finds: bool,
    levels_above_root_val: usize,
    levels_of_texts: std.array_list.Managed(PathLevelEntry),
    data_urls_in_program: std.array_list.Managed(std.array_list.Managed(u8)),
    holds_texts_of_levels: bool,
    highest_level_named_val: usize,
    file_lost_with_texts_of_other_levels_val: std.array_list.Managed(u8)?,
    binary_entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)),
    entry_points_that_run_despite_their_names: std.array_list.Managed(std.array_list.Managed(u8)),
    entry_points_by_file: std.array_list.Managed(PathPair),
    extra_extensions: std.array_list.Managed(ExtraExt),
    unreadable: std.array_list.Managed(std.array_list.Managed(u8)),
    background_reads: std.array_list.Managed(std.array_list.Managed(u8)),
    files_asked_whether_code: std.array_list.Managed(PathBoolEntry),
    reads_in_background_after_load: bool,
    refused_messages: std.array_list.Managed(std.array_list.Managed(u8)),
    asset_paths_ignore_contents: bool,

    static fn init(
        allocator: std.mem.Allocator,
        options: HostOptions,
        runtime_modules: []const RuntimeModuleEntry,
        case_sensitivity: CaseSensitivity,
        outfile_opt: ([]const u8)?,
    ): LoadHost! {
        let host = LoadHost{
            allocator: allocator, case_sensitivity: case_sensitivity,
            options: options, runtime_modules: runtime_modules,
            plugins: PluginModulesState.init(allocator),
            modules_with_queries: ModulesWithQueries.init(allocator),
            entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            outfile: null,
            other_products: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            files_left_out_by_patterns: std.array_list.Managed(FileLeftOutByPattern).init(allocator),
            files_taken_by_types: std.array_list.Managed(FileTakenByType).init(allocator),
            sizes_of_embedded_texts: std.array_list.Managed(PathSizeEntry).init(allocator),
            files_read_by_modules: std.array_list.Managed(ModuleReadFiles).init(allocator),
            unreached_files: std.array_list.Managed(UnreachedFile).init(allocator),
            value_sources: std.array_list.Managed(ValueSourceEntry).init(allocator),
            guesses_left_out_set: false, guesses_left_out_file: null,
            resolves_whose_folders_bring_nothing: std.array_list.Managed(ResolveWhoseFoldersBringNothing).init(allocator),
            found_entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            has_found_entry_points: false,
            files_of_packages_that_worker_may_start: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            may_store_path_of_main_module: false, may_load_files_again: false,
            may_start_workers: options.aot.loads_code_from_disk,
            has_file_that_asks_for_what_unseen_code_finds: false,
            levels_above_root_val: 0,
            levels_of_texts: std.array_list.Managed(PathLevelEntry).init(allocator),
            data_urls_in_program: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            holds_texts_of_levels: false, highest_level_named_val: 0,
            file_lost_with_texts_of_other_levels_val: null,
            binary_entry_point_paths: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            entry_points_that_run_despite_their_names: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            entry_points_by_file: std.array_list.Managed(PathPair).init(allocator),
            extra_extensions: std.array_list.Managed(ExtraExt).init(allocator),
            unreadable: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            background_reads: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            files_asked_whether_code: std.array_list.Managed(PathBoolEntry).init(allocator),
            reads_in_background_after_load: false,
            refused_messages: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            asset_paths_ignore_contents: false,
        };
        errdefer host.~init();
        if (out_f := outfile_opt) {
            host.outfile = dup_bytes(allocator, out_f)?;
        }

        for (ep of options.entry_points) {
            let full = normalize_path_alloc(allocator, options.code.working_directory, ep)?;
            let keyed = to_path_case(allocator, full.items, case_sensitivity)?;
            full.deinit();
            host.entry_point_paths.append(keyed)?;
        }
        for (prod of options.aot.other_products) {
            host.other_products.append(dup_bytes(allocator, prod)?)?;
        }
        for (ov of options.load.loaders) {
            if (sk := script_kind_of(ov.loader)) {
                let test_name = dup_bytes(allocator, "x")?; defer test_name.deinit();
                test_name.appendSlice(ov.ext)?;
                if (loader_by_name(test_name.items) == LOADER_FILE) {
                    host.extra_extensions.append(ExtraExt{ ext: dup_bytes(allocator, ov.ext)?, kind: sk })?;
                }
            }
        }
        return host;
    }

    ~init() {
        _.plugins.~init(); _.modules_with_queries.~init();
        for (*p of _.entry_point_paths.items) p.deinit(); _.entry_point_paths.deinit();
        if (*o := _.outfile) o.deinit();
        for (*p of _.other_products.items) p.deinit(); _.other_products.deinit();
        for (*f of _.files_left_out_by_patterns.items) f.~init(); _.files_left_out_by_patterns.deinit();
        for (*f of _.files_taken_by_types.items) f.~init(); _.files_taken_by_types.deinit();
        for (*s of _.sizes_of_embedded_texts.items) s.~init(); _.sizes_of_embedded_texts.deinit();
        for (*m of _.files_read_by_modules.items) m.~init(); _.files_read_by_modules.deinit();
        for (*u of _.unreached_files.items) u.~init(); _.unreached_files.deinit();
        for (*v of _.value_sources.items) v.~init(); _.value_sources.deinit();
        if (*g := _.guesses_left_out_file) g.deinit();
        for (*r of _.resolves_whose_folders_bring_nothing.items) r.~init(); _.resolves_whose_folders_bring_nothing.deinit();
        for (*p of _.found_entry_point_paths.items) p.deinit(); _.found_entry_point_paths.deinit();
        for (*p of _.files_of_packages_that_worker_may_start.items) p.deinit(); _.files_of_packages_that_worker_may_start.deinit();
        for (*l of _.levels_of_texts.items) l.~init(); _.levels_of_texts.deinit();
        for (*u of _.data_urls_in_program.items) u.deinit(); _.data_urls_in_program.deinit();
        if (*fl := _.file_lost_with_texts_of_other_levels_val) fl.deinit();
        for (*p of _.binary_entry_point_paths.items) p.deinit(); _.binary_entry_point_paths.deinit();
        for (*p of _.entry_points_that_run_despite_their_names.items) p.deinit(); _.entry_points_that_run_despite_their_names.deinit();
        for (*p of _.entry_points_by_file.items) p.~init(); _.entry_points_by_file.deinit();
        for (*e of _.extra_extensions.items) e.~init(); _.extra_extensions.deinit();
        for (*u of _.unreadable.items) u.deinit(); _.unreadable.deinit();
        for (*b of _.background_reads.items) b.deinit(); _.background_reads.deinit();
        for (*a of _.files_asked_whether_code.items) a.~init(); _.files_asked_whether_code.deinit();
        for (*m of _.refused_messages.items) m.deinit(); _.refused_messages.deinit();
    }

    pub fn set_reading_in_background_after_load(*_, enable: bool) {
        _.reads_in_background_after_load = enable;
    }

    fn is_same_path(a: []const u8, b: []const u8): bool {
        if (_.case_sensitivity == .Sensitive) return std.mem.eql(u8, a, b);
        return std.ascii.eqlIgnoreCase(a, b);
    }

    fn is_among(list: []const std.array_list.Managed(u8), path: []const u8): bool {
        for (item of list) { if (_.is_same_path(item.items, path)) return true; }
        return false;
    }

    fn is_entry_point(path: []const u8): bool {
        return _.is_among(_.entry_point_paths.items, path) ||
            (_.has_found_entry_points && _.is_among(_.found_entry_point_paths.items, path));
    }

    fn is_background_read(path: []const u8): bool {
        return _.is_among(_.background_reads.items, path);
    }

    fn runs_despite_its_name(path: []const u8): bool {
        return is_declaration_file_name(path) && _.is_among(_.entry_points_that_run_despite_their_names.items, path);
    }

    fn served_by(path: []const u8): ServedBy {
        if (!is_host_path(path)) return .Disk;
        if (_.plugins.is_virtual(path)) return .PluginModule;
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH) ||
            std.mem.eql(u8, path, OTHER_NAMES_OF_TEST_RUNNER_PATH) ||
            std.mem.eql(u8, path, COMPILER_DECLARATIONS_PATH) ||
            std.mem.eql(u8, path, GLOBALS_THAT_NOTHING_DECLARES_PATH)) return .Declarations;
        if (std.mem.startsWith(u8, path, RUNTIME_TYPE_ROOT)) return .RuntimeTypes;
        return .Disk;
    }

    fn declaration_text(path: []const u8): []const u8 {
        if (std.mem.eql(u8, path, REACT_COMPILER_DECL_PATH)) return REACT_COMPILER_DECL_TEXT;
        if (std.mem.eql(u8, path, OTHER_NAMES_OF_TEST_RUNNER_PATH)) return OTHER_NAMES_OF_TEST_RUNNER_TEXT;
        if (std.mem.eql(u8, path, COMPILER_DECLARATIONS_PATH)) return COMPILER_DECLARATIONS_TEXT;
        if (std.mem.eql(u8, path, GLOBALS_THAT_NOTHING_DECLARES_PATH)) return GLOBALS_THAT_NOTHING_DECLARES_TEXT;
        return "";
    }

    fn should_ask_plugins(served: ServedBy, path: []const u8): bool {
        return switch (served) {
            .PluginModule => true,
            .Disk => !is_bundled_path(path) && !is_declaration_file_name(path) && _.default_loader(path) != LOADER_HTML,
            .Declarations, .RuntimeTypes => false,
        };
    }

    pub fn default_loader(path: []const u8): Loader {
        return _.default_loader_for(path, .Import, true);
    }

    pub fn default_loader_for(path: []const u8, kind: CodeImportKind, is_linked_by_bundler: bool): Loader {
        if (ld := _.plugins.loader_of_entry_text(path)) return ld;
        const loaders = _.options.load.loaders;
        if (!_.is_entry_point(path)) {
            const carries = is_linked_by_bundler && !_.options.aot.runs_in_place;
            const eff_kind: CodeImportKind = if (kind == .Require && carries) .Import else kind;
            const ld = loader_by_path(loaders, path, eff_kind);
            if (ld == LOADER_BUNSH && (eff_kind == .Require || _.options.aot.runs_in_place)) return LOADER_FILE;
            return ld;
        }
        if (_.is_among(_.binary_entry_point_paths.items, path)) return LOADER_FILE;
        return loader_by_path(loaders, path, .EntryPoint);
    }

    pub fn plugin_loader(path: []const u8): Loader? {
        if (idx := _.modules_with_queries.find_index(path)) {
            if (_.modules_with_queries.entries.items[idx].text_override != null) return null;
        }
        const file = _.modules_with_queries.file_behind(path);
        return _.plugins.plugin_loader(file);
    }

    fn is_web_assembly_of_plugin(path: []const u8): bool? {
        if (_.options.aot.runs_in_place || !_.is_read_by_plugin(path)) return null;
        const file = _.modules_with_queries.file_behind(path);
        const ld = _.plugin_loader(path) ?? return null;
        return ld == LOADER_WASM || (ld == LOADER_FILE && std.mem.endsWith(u8, file, ".wasm"));
    }

    fn loader_in_place_of_typed_file(path: []const u8): Loader? {
        if (is_host_path(path) || is_declaration_file_name(path)) return null;
        const ld = _.plugin_loader(path) ?? return null;
        const p_sk = script_kind_of(ld) ?? return null;
        const d_sk = script_kind_of(_.default_loader(path)) ?? return null;
        return if (p_sk.is_javascript() && !d_sk.is_javascript()) ld else null;
    }

    pub fn begin_at_text_of_blob(*_, text: EntryText, levels: usize?): (std.array_list.Managed(u8)?)! {
        if (!std.unicode.utf8ValidateSlice(text.contents)) return null;
        let path = _.plugins.add_entry_text(text, levels)?;
        if (lv := levels) {
            _.levels_of_texts.append(PathLevelEntry{ path: dup_bytes(_.allocator, path.items)?, level: lv })?;
            _.holds_texts_of_levels = true;
        }
        return path;
    }

    pub fn begin_at(*_, entry_points: []const []const u8): void! {
        for (*p of _.found_entry_point_paths.items) p.deinit();
        _.found_entry_point_paths.clearRetainingCapacity();
        for (ep of entry_points) {
            let full = normalize_path_alloc(_.allocator, _.options.code.working_directory, ep)?;
            let keyed = to_path_case(_.allocator, full.items, _.case_sensitivity)?;
            full.deinit();
            if (!_.is_among(_.found_entry_point_paths.items, keyed.items)) {
                _.found_entry_point_paths.append(keyed)?;
            } else keyed.deinit();
        }
        _.has_found_entry_points = _.found_entry_point_paths.items.len > 0;
    }

    pub fn note_files_of_packages_that_worker_may_start(*_, files: []const []const u8): void! {
        for (*p of _.files_of_packages_that_worker_may_start.items) p.deinit();
        _.files_of_packages_that_worker_may_start.clearRetainingCapacity();
        for (f of files) {
            let full = normalize_path_alloc(_.allocator, _.options.code.working_directory, f)?;
            let keyed = to_path_case(_.allocator, full.items, _.case_sensitivity)?;
            full.deinit();
            _.files_of_packages_that_worker_may_start.append(keyed)?;
        }
    }

    pub fn hold_failed_loads(*_) { _.plugins.holds_failures = true; }

    pub fn settle_levels_above_root(*_, levels: usize) { _.levels_above_root_val = levels; }
    pub fn levels_above_root(): usize? { return if (_.levels_above_root_val > 0) _.levels_above_root_val else null; }

    pub fn levels_of_text(file: []const u8): usize? {
        if (!_.holds_texts_of_levels) return null;
        for (entry of _.levels_of_texts.items) { if (std.mem.eql(u8, entry.path.items, file)) return entry.level; }
        return null;
    }

    pub fn levels_above_root_seen_from(file: []const u8): usize {
        if (lv := _.levels_of_text(file)) return lv;
        return _.levels_above_root() ?? 0;
    }

    pub fn highest_level_named(): usize { return _.highest_level_named_val; }

    pub fn note_way_named(*_, way: []const u8) {
        const folders = count_folders(_.options.paths.root_directory);
        const highest = @min(count_highest_level_on_way(way), folders + 1);
        if (highest > _.highest_level_named_val) _.highest_level_named_val = highest;
    }

    pub fn note_file_lost_with_texts_of_other_levels(*_, file: []const u8): void! {
        if (*old := _.file_lost_with_texts_of_other_levels_val) old.deinit();
        _.file_lost_with_texts_of_other_levels_val = dup_bytes(_.allocator, file)?;
    }

    pub fn note_resolve_whose_folders_bring_nothing(*_, move resolve: ResolveWhoseFoldersBringNothing): void! {
        for (existing of _.resolves_whose_folders_bring_nothing.items) {
            if (existing.eql(resolve)) { resolve.~init(); return; }
        }
        _.resolves_whose_folders_bring_nothing.append(resolve)?;
    }

    pub fn note_file_read(*_, module: []const u8, file: []const u8, size: usize): void! {
        for (*entry of _.files_read_by_modules.items) {
            if (std.mem.eql(u8, entry.module.items, module)) {
                for (*fe of entry.files.items) {
                    if (std.mem.eql(u8, fe.path.items, file)) { fe.size = u64(size); return; }
                }
                entry.files.append(FileSizeEntry{ path: dup_bytes(_.allocator, file)?, size: u64(size) })?;
                return;
            }
        }
        let files = std.array_list.Managed(FileSizeEntry).init(_.allocator);
        files.append(FileSizeEntry{ path: dup_bytes(_.allocator, file)?, size: u64(size) })?;
        _.files_read_by_modules.append(ModuleReadFiles{ module: dup_bytes(_.allocator, module)?, files: files })?;
    }

    pub fn size_of_embedded_text(path: []const u8): usize {
        for (entry of _.sizes_of_embedded_texts.items) {
            if (std.mem.eql(u8, entry.path.items, path)) return entry.size;
        }
        return 0;
    }

    pub fn display_path_of(path: []const u8): std.array_list.Managed(u8)! {
        if (rel := compute_relative_path(_.allocator, _.options.load.project_root, path)?) return rel;
        return dup_bytes(_.allocator, path);
    }

    pub fn directory_of(path: []const u8): []const u8 {
        return parent_directory(path);
    }

    pub fn find_entry_point_by_file(path: []const u8): (std.array_list.Managed(u8)?)! {
        for (pair of _.entry_points_by_file.items) {
            if (std.mem.eql(u8, pair.key.items, path)) return dup_bytes(_.allocator, pair.target.items)?;
        }
        const ext = extension_of(path);
        let is_src = ext.len == 0;
        if (!is_src && ext.len > 1) {
            for (s of EXTENSIONS_OF_ENTRY_POINT_SOURCES) {
                if (std.ascii.eqlIgnoreCase(ext[1..], s)) { is_src = true; break; }
            }
        }
        if (is_src) {
            let js_path = dup_bytes(_.allocator, path[0 .. path.len - ext.len])?;
            defer js_path.deinit();
            js_path.appendSlice(".js")?;
            for (pair of _.entry_points_by_file.items) {
                if (std.mem.eql(u8, pair.key.items, js_path.items)) return dup_bytes(_.allocator, pair.target.items)?;
            }
        }
        return null;
    }

    pub fn find_path_at_run_time(path: []const u8, levels_opt: usize?): PathAtRunTimeResult! {
        if (is_host_path(path)) return PathAtRunTimeResult{ ok_path: null, err_range: TextRange{ start: 0, end: 0 } };
        let entry_idx: usize? = null;
        if (_.is_among(_.entry_point_paths.items, path)) {
            let i: usize = 0;
            while (i < _.options.entry_points.len) : (i += 1) {
                let full = normalize_path_alloc(_.allocator, _.options.code.working_directory, _.options.entry_points[i])?;
                const eq = _.is_same_path(full.items, path);
                full.deinit();
                if (eq) { entry_idx = i; break; }
            }
        }
        let below_opt: std.array_list.Managed(u8)? = null;
        if (idx := entry_idx) {
            if (idx < _.options.paths.entry_point_names.len) below_opt = dup_bytes(_.allocator, _.options.paths.entry_point_names[idx])?;
        } else {
            below_opt = compute_relative_path(_.allocator, _.options.paths.root_directory, path)?;
        }
        let above_count: usize = 0;
        if (b := below_opt) {
            above_count = count_levels_above(b.items);
            let db = b; db.deinit();
        }
        let levels: usize = 0;
        if (above_count >= 1 && !_.options.aot.runs_in_place) {
            if (lv := levels_opt) {
                levels = lv;
            } else {
                return PathAtRunTimeResult{
                    ok_path: null,
                    err_range: TextRange{ start: above_count, end: count_folders(_.options.paths.root_directory) + 3 },
                };
            }
        }
        const computed = compute_program_path(_.allocator, _.options.aot.runs_in_place, _.options.paths, levels, path, entry_idx)?;
        return PathAtRunTimeResult{ ok_path: computed, err_range: null };
    }

    fn refuse(*_, feature: []const u8): void! {
        _.refused_messages.append(dup_bytes(_.allocator, feature)?)?;
    }

    fn refuse_file(*_, what: []const u8, path: []const u8): void! {
        let msg = dup_bytes(_.allocator, what)?; errdefer msg.deinit();
        msg.appendSlice(": \"")?;
        msg.appendSlice(_.plugins.provider_path(path))?;
        msg.append('"')?;
        _.refused_messages.append(msg)?;
    }

    fn refuse_plugin_answer_for_asset(*_, path: []const u8, loader_opt: Loader?): void! {
        if (loader_opt == null) {
            _.refuse_file("a plugin that still defers a file after every other module has loaded", path)?;
            return;
        }
        const ld = loader_opt.?;
        const shown = _.plugins.provider_path(path);
        const ld_name = loader_name_str(ld);
        const ext = extension_of(shown);
        let msg = dup_bytes(_.allocator, "a plugin that loads \"")?; errdefer msg.deinit();
        msg.appendSlice(shown)?;
        msg.appendSlice("\" with the loader \"")?;
        msg.appendSlice(ld_name)?;
        msg.appendSlice("\" when the build treats the file as an asset")?;
        if (ext.len > 0) {
            msg.appendSlice(". Pass --loader ")?;
            msg.appendSlice(ext)?;
            msg.append(':')?;
            msg.appendSlice(ld_name)?;
        }
        _.refused_messages.append(msg)?;
    }

    fn record_unreadable(*_, path: []const u8): void! {
        _.unreadable.append(dup_bytes(_.allocator, path)?)?;
    }

    fn record_unreadable_asset(*_, path: []const u8): void! {
        _.record_unreadable(path)?;
        if (_.reads_in_background_after_load) {
            let msg = dup_bytes(_.allocator, "Cannot read file \"")?; errdefer msg.deinit();
            msg.appendSlice(_.plugins.provider_path(path))?;
            msg.append('"')?;
            _.refused_messages.append(msg)?;
        }
    }

    pub fn finish_background_reads(*_): void! {
        for (*p of _.background_reads.items) {
            if (idx := _.plugins.find_index(p.items)) {
                const mod = _.plugins.modules.items[idx];
                if (mod.is_deferred) {
                    _.refuse_plugin_answer_for_asset(p.items, null)?;
                } else if (mod.from_plugin && mod.loader != LOADER_FILE) {
                    _.refuse_plugin_answer_for_asset(p.items, mod.loader)?;
                }
            } else if (!is_regular_file(p.items)) {
                _.record_unreadable_asset(p.items)?;
            }
            p.deinit();
        }
        _.background_reads.clearRetainingCapacity();
    }

    fn file_with_query(path: []const u8): (FileWithQuery?)! {
        if (idx := _.modules_with_queries.find_index(path)) {
            const e = _.modules_with_queries.entries.items[idx];
            return FileWithQuery{ file: dup_bytes(_.allocator, e.file.items)?, query: dup_bytes(_.allocator, e.query.items)? };
        }
        return null;
    }

    fn requested_loader(loader: HostLoader, path: []const u8): Loader {
        if (loader == BY_NAME) return loader_by_name(path);
        const raw = loader - 1;
        if (raw <= LOADER_BUNSH) return u8(raw);
        return loader_by_name(path);
    }

    fn runtime_resolution(specifier: []const u8): (HostResolution?)! {
        for (rm of _.runtime_modules) {
            if (std.mem.eql(u8, rm.specifier, specifier)) {
                if (rm.is_host_value) {
                    return HostResolution{ External: ExternalResolution{ specifier: dup_bytes(_.allocator, specifier)?, kind: .HostValue } };
                }
                return HostResolution{ Module: rm.id };
            }
        }
        return null;
    }

    fn is_module_with_source(specifier: []const u8): bool {
        for (rm of _.runtime_modules) {
            if (std.mem.eql(u8, rm.specifier, specifier)) return rm.has_source;
        }
        return false;
    }

    fn is_replaced_by_object(id: HostModuleId): bool {
        for (rm of _.runtime_modules) {
            if (rm.id == id) return rm.replaced_by_object;
        }
        return false;
    }

    fn read_disk_file(path: []const u8): (std.array_list.Managed(u8)?)! {
        for (im of _.options.load.in_memory_files) {
            if (std.mem.eql(u8, im.path, path)) return dup_bytes(_.allocator, im.contents)?;
        }
        if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return null;
        const opened = std.fs.cwd().openFile(path, .{}) catch return null;
        defer opened.close();
        let out = std.array_list.Managed(u8).init(_.allocator);
        errdefer out.deinit();
        let chunk: [4096]u8 = undefined;
        while (true) {
            const n = opened.read(&chunk) catch return null;
            if (n == 0) break;
            out.appendSlice(chunk[0..n])?;
        }
        return out;
    }

    // === Host interface ===

    pub fn take_unreadable(*_): std.array_list.Managed(std.array_list.Managed(u8)) {
        let out = _.unreadable;
        _.unreadable = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        return out;
    }

    pub fn read(path: []const u8): (std.array_list.Managed(u8)?)! {
        if (text := _.modules_with_queries.text_in_place_of_file(path)) return dup_bytes(_.allocator, text)?;
        const file = _.modules_with_queries.file_behind(path);
        switch (_.served_by(file)) {
            .PluginModule => {
                if (idx := _.plugins.find_index(file)) {
                    if (!_.plugins.modules.items[idx].is_deferred) return dup_bytes(_.allocator, _.plugins.modules.items[idx].text.items)?;
                }
                return null;
            }
            .Declarations => return dup_bytes(_.allocator, _.declaration_text(file))?,
            .RuntimeTypes => return dup_bytes(_.allocator, "")?,
            .Disk => return _.read_disk_file(file),
        }
    }

    pub fn file_stamp(path: []const u8): FileStamp? {
        if (_.modules_with_queries.text_in_place_of_file(path) != null) return .Immutable;
        const file = _.modules_with_queries.file_behind(path);
        return switch (_.served_by(file)) {
            .Declarations, .RuntimeTypes => .Immutable,
            .Disk => if (!_.plugins.was_read(file) && !_.is_background_read(file)) .Mutable else null,
            .PluginModule => null,
        };
    }

    pub fn is_file(path: []const u8): bool {
        if (!is_host_path(path)) {
            const file = _.modules_with_queries.file_behind(path);
            if (out_f := _.outfile) { if (_.is_same_path(out_f.items, file)) return false; }
            for (im of _.options.load.in_memory_files) { if (std.mem.eql(u8, im.path, file)) return true; }
            return is_regular_file(file);
        }
        return switch (_.served_by(path)) { .PluginModule, .Declarations, .RuntimeTypes => true, .Disk => false };
    }

    pub fn is_dir(path: []const u8): bool {
        if (is_host_path(path)) return std.mem.eql(u8, path, RUNTIME_TYPE_ROOT);
        return is_directory_on_disk(path);
    }

    pub fn entries(path: []const u8): DirEntries! {
        let out = DirEntries.init(_.allocator);
        errdefer out.~init();
        if (is_host_path(path)) return out;
        if (path.len == 0 || std.mem.indexOfScalar(u8, path, 0) != null) return out;
        const opened = std.fs.cwd().openDir(path, .{ iterate: true }) catch return out;
        let dir = opened;
        defer dir.close();
        const folder = if (std.mem.endsWith(u8, path, "/")) path[0 .. path.len - 1] else path;
        let it = dir.iterate();
        while (true) {
            const ent_opt = it.next() catch break;
            const ent = ent_opt ?? break;
            if (ent.kind == .directory) {
                out.directories.append(dup_bytes(_.allocator, ent.name)?)?;
            } else {
                let is_prod = false;
                if (out_f := _.outfile) {
                    if (_.is_same_path(parent_directory(out_f.items), folder) && _.is_same_path(basename_of(out_f.items), ent.name)) is_prod = true;
                }
                if (!is_prod) {
                    for (prod of _.other_products.items) {
                        if (_.is_same_path(parent_directory(prod.items), folder) && _.is_same_path(basename_of(prod.items), ent.name)) {
                            is_prod = true; break;
                        }
                    }
                }
                if (!is_prod) out.files.append(dup_bytes(_.allocator, ent.name)?)?;
            }
        }
        return out;
    }

    pub fn script_kind(path: []const u8): ScriptKind? {
        switch (_.served_by(path)) { .Declarations, .RuntimeTypes => return null, else => {} }
        if (is_bundled_path(path)) return null;
        if (is_declaration_file_name(path)) return if (_.runs_despite_its_name(path)) .Ts else null;
        const pl = _.plugin_loader(path);
        const ld = if (pl != null && _.loader_in_place_of_typed_file(path) == null) pl.? else _.default_loader(path);
        if (sk := script_kind_of(ld)) {
            if (sk.differs_from_name(path)) return sk;
        }
        return null;
    }

    // === CodeHost interface ===

    pub fn is_evaluated_text(path: []const u8): bool {
        return _.is_among(_.files_of_packages_that_worker_may_start.items, path);
    }

    pub fn resolve_code(*_, req: CodeRequest): HostResolution! {
        const is_import = req.kind != .EntryPoint;
        if (is_import && std.mem.eql(u8, req.specifier, BUNDLE_MODULE)) return .Erased;
        if (std.mem.eql(u8, req.specifier, IMPORT_PHASE_TARGET)) {
            if (pt := _.modules_with_queries.target_of_phase(req.importer)) {
                return HostResolution{ Path: dup_bytes(_.allocator, pt)? };
            }
        }
        if (req.form == .WrittenByHost) {
            if (p := _.modules_with_queries.find_text(_.modules_with_queries.file_behind(req.importer), req.specifier)?) {
                return HostResolution{ Path: p };
            }
        }
        if (is_import && std.mem.startsWith(u8, req.specifier, FOLDER_OF_DATABASE)) {
            const db_name = req.specifier[FOLDER_OF_DATABASE.len..];
            return HostResolution{ Path: _.plugins.add_database(db_name)? };
        }
        if (!is_import) {
            for (et of _.options.load.entry_texts) {
                if (std.mem.eql(u8, et.name, req.specifier)) {
                    return HostResolution{ Path: _.plugins.add_entry_text(et, null)? };
                }
            }
        }
        if (is_import) {
            if (res := _.runtime_resolution(req.specifier)?) {
                if (_.is_module_with_source(req.specifier)) _.has_file_that_asks_for_what_unseen_code_finds = true;
                return res;
            }
        }
        for (im of _.options.load.in_memory_files) {
            if (std.mem.eql(u8, im.path, req.specifier)) {
                return HostResolution{ Path: dup_bytes(_.allocator, im.path)? };
            }
        }
        const is_left = is_import &&
            ((_.options.load.runs_tests() && std.mem.indexOfScalar(u8, req.specifier, '?') != null) ||
             is_external_specifier(_.options.load.externals, req.specifier));
        if (is_left) {
            return HostResolution{ External: ExternalResolution{ specifier: dup_bytes(_.allocator, req.specifier)?, kind: .UncompiledCode } };
        }
        return .Unclaimed;
    }

    pub fn find_code_file(search: FileSearch): FoundCode! {
        const is_rel = search.kind != .EntryPoint &&
            (std.mem.startsWith(u8, search.specifier, "./") || std.mem.startsWith(u8, search.specifier, "../")) &&
            !std.mem.endsWith(u8, search.specifier, "/");
        if (is_rel) {
            let joined = normalize_path_alloc(_.allocator, search.directory, search.specifier)?;
            if (_.is_file(joined.items)) {
                return FoundCode{ File: FoundFileInfo{ path: joined, links_followed: false, has_side_effects: false } };
            }
            if (ep := _.find_entry_point_by_file(joined.items)?) {
                joined.deinit();
                return FoundCode{ File: FoundFileInfo{ path: ep, links_followed: false, has_side_effects: false } };
            }
            joined.deinit();
        }
        return .NotFound;
    }

    pub fn resolve_runtime_module(specifier: []const u8): HostResolution! {
        if (res := _.runtime_resolution(specifier)?) return res;
        return .Unclaimed;
    }

    pub fn is_name_for_transpiler_alone(specifier: []const u8): bool {
        return std.mem.startsWith(u8, specifier, "bun:");
    }

    pub fn is_code(*_, path: []const u8): bool! {
        for (entry of _.files_asked_whether_code.items) {
            if (std.mem.eql(u8, entry.path.items, path)) return entry.value;
        }
        let ok = false;
        if (text := _.read(path)?) {
            ok = std.unicode.utf8ValidateSlice(text.items) && !appears_to_be_binary(text.items);
            let dt = text; dt.deinit();
        }
        _.files_asked_whether_code.append(PathBoolEntry{ path: dup_bytes(_.allocator, path)?, value: ok })?;
        return ok;
    }

    pub fn leaves_to_run_time(path: []const u8): bool {
        return _.options.aot.runs_tests && !_.options.aot.checks_only && _.default_loader(path) == LOADER_HTML;
    }

    pub fn leaves_type_to_run_time(type_attr: []const u8): bool {
        return _.options.aot.runs_tests && !_.options.aot.checks_only && loader_from_type_attribute(type_attr) == LOADER_HTML;
    }

    pub fn leaves_packages_outside(): bool {
        return _.options.load.externals.len > 0 || _.plugins.has_resolve_plugins_flag;
    }

    pub fn is_data_file(path: []const u8, kind: CodeImportKind, type_attr: ([]const u8)?): bool {
        const ld = _.plugin_loader(path) ?? _.default_loader_for(path, kind, true);
        if (is_host_path(path) || _.is_read_by_plugin(path) || !gives_data(ld)) return false;
        if (attr := type_attr) {
            if (written := loader_from_type_attribute(attr)) {
                if (is_taken_by_written_type(ld, written)) return false;
            }
        }
        return true;
    }

    pub fn stands_for_text_that_cannot_be_read(source: ParsedSource): bool {
        return source.parse_failure != null;
    }

    pub fn note_guesses_left_out(*_, file_opt: ([]const u8)?): void! {
        if (!_.guesses_left_out_set) {
            _.guesses_left_out_set = true;
            _.guesses_left_out_file = if (f := file_opt) dup_bytes(_.allocator, f)? else null;
        }
    }

    pub fn notes_unreached_files(): bool { return _.options.lists_modules; }

    pub fn note_unreached_file(
        *_,
        path: []const u8,
        source: ParsedSource,
        loads: []const []const u8,
        asked_for_by: []const []const u8,
    ): void! {
        let dp = std.array_list.Managed(u8).init(_.allocator);
        errdefer dp.deinit();
        if (pm := source.plugin_module) {
            dp.appendSlice(pm.namespace.items)?;
            dp.append(':')?;
            dp.appendSlice(pm.path.items)?;
        } else {
            dp.deinit();
            dp = _.display_path_of(path)?;
        }
        let l_list = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*l of l_list.items) l.deinit(); l_list.deinit(); }
        for (l of loads) l_list.append(dup_bytes(_.allocator, l)?)?;
        let a_list = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*a of a_list.items) a.deinit(); a_list.deinit(); }
        for (a of asked_for_by) a_list.append(dup_bytes(_.allocator, a)?)?;
        _.unreached_files.append(UnreachedFile{
            path: dup_bytes(_.allocator, path)?, display_path: dp,
            kind: source.kind, loader: source.loader, byte_count: source.byte_count,
            loads: l_list, asked_for_by: a_list,
        })?;
    }

    pub fn note_value_source(*_, user: []const u8, source: []const u8): void! {
        for (*vs of _.value_sources.items) {
            if (std.mem.eql(u8, vs.user.items, user)) {
                vs.sources.append(dup_bytes(_.allocator, source)?)?;
                return;
            }
        }
        let srcs = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        srcs.append(dup_bytes(_.allocator, source)?)?;
        _.value_sources.append(ValueSourceEntry{ user: dup_bytes(_.allocator, user)?, sources: srcs })?;
    }

    pub fn note_file_left_out(*_, req: ComputedCodeRequest, path: []const u8, needs_ext: bool): void! {
        const item = FileLeftOutByPattern.init_copy(
            _.allocator, req.site.folder, req.prefix, req.suffix,
            std.mem.startsWith(u8, basename_of(path), "."), needs_ext, path,
        )?;
        for (ex of _.files_left_out_by_patterns.items) { if (ex.eql(item)) { item.~init(); return; } }
        _.files_left_out_by_patterns.append(item)?;
    }

    pub fn note_typed_file(*_, req: ComputedCodeRequest, path: []const u8): void! {
        const wt = req.site.type_attribute ?? return;
        const ld = loader_from_type_attribute(wt) ?? return;
        if (ld != LOADER_TEXT && ld != LOADER_FILE) return;
        const item = FileTakenByType.init_copy(_.allocator, req.site.folder, req.prefix, req.suffix, wt, path)?;
        for (ex of _.files_taken_by_types.items) { if (ex.eql(item)) { item.~init(); return; } }
        _.files_taken_by_types.append(item)?;
    }

    pub fn create_module_of_phase(*_, req: PhaseRequest): (std.array_list.Managed(u8)?)! {
        if (req.is_erased_or_not_found) return null;
        const target = if (req.host_module == null) req.target_path else null;
        const runs_in_place = _.options.aot.runs_in_place;
        let file_on_disk: ([]const u8)? = null;
        if (tp := target) {
            if (!is_host_path(tp)) file_on_disk = tp;
        }
        let is_replaced = false;
        if (hm := req.host_module) {
            is_replaced = _.is_replaced_by_object(hm);
        }

        let text = std.array_list.Managed(u8).init(_.allocator);
        defer text.deinit();
        if (req.phase == .Defer) {
            if (is_replaced) {
                text.appendSlice("export * from \"")?;
            } else {
                text.appendSlice("import defer * as ns from \"")?;
            }
            text.appendSlice(if (target != null) IMPORT_PHASE_TARGET else req.specifier)?;
            text.appendSlice("\";\n")?;
        } else {
            text.appendSlice("export default \"")?;
            text.appendSlice(if (target != null) IMPORT_PHASE_TARGET else req.specifier)?;
            text.appendSlice("\";\n")?;
        }

        const base_file = file_on_disk ?? req.importer;
        let full_base = dup_bytes(_.allocator, _.modules_with_queries.file_behind(base_file))?;
        defer full_base.deinit();
        if (runs_in_place) full_base.appendSlice(".phase")?;

        let h: u64 = 1469598103934665603;
        for (b of text.items) { h ^= b; h *%= 1099511628211; }
        let name_buf: [64]u8 = undefined;
        const phase_name = std.fmt.bufPrint(&name_buf, "%phase:{x}", .{ h }) catch "%phase:0";
        return _.modules_with_queries.add_module_of_phase(full_base.items, phase_name, text.items, target)?;
    }

    pub fn create_file_of_database(*_, specifier: []const u8): (std.array_list.Managed(u8)?)! {
        if (_.options.aot.runs_in_place) return null;
        return _.plugins.add_database(specifier)?;
    }

    pub fn kind_of_file_missing_at_build(): ExternalKind {
        return if (_.options.aot.loads_code_from_disk) .UncompiledCode else .HostValue;
    }

    pub fn holds_modules_with_queries(): bool { return !_.options.load.runs_tests(); }
    pub fn has_loader_at_run_time(): bool { return _.options.load.runs_tests(); }

    pub fn types_asked_where_options_are_unread(path: []const u8): []const []const u8 {
        const hides = !_.options.aot.embeds_function_source || _.options.aot.hides_names();
        const is_code_file = script_kind_of(_.default_loader(path)) != null;
        if (hides && is_code_file) return "";
        return ALL_DATA_TYPES[0..8];
    }

    pub fn add_module_with_query(*_, path: []const u8, query: []const u8, kind: CodeImportKind): (std.array_list.Managed(u8)?)! {
        const is_prog = kind != .Require && script_kind_of(_.default_loader(path)) != null;
        const is_prog_file = _.served_by(path) == .Disk && !is_bundled_path(path) && !is_declaration_file_name(path);
        const is_mod = find_worker_constructor(query) != null || !has_vite_suffix(query);
        if (is_prog && is_prog_file && is_mod) return _.modules_with_queries.add(path, query)?;
        return null;
    }

    pub fn file_of_module(path: []const u8): []const u8 { return _.modules_with_queries.file_behind(path); }

    pub fn is_given_in_memory(path: []const u8): bool {
        for (im of _.options.load.in_memory_files) { if (std.mem.eql(u8, im.path, path)) return true; }
        return false;
    }

    pub fn find_runtime_modules(prefix: []const u8, suffix: []const u8): std.array_list.Managed(HostModuleId)! {
        let out = std.array_list.Managed(HostModuleId).init(_.allocator);
        errdefer out.deinit();
        if (prefix.len == 0 && suffix.len == 0) return out;
        for (rm of _.runtime_modules) {
            if (!rm.is_host_value && std.mem.startsWith(u8, rm.specifier, prefix) && std.mem.endsWith(u8, rm.specifier, suffix)) {
                out.append(rm.id)?;
            }
        }
        return out;
    }

    pub fn declarations_beside_bun_types(are_installed: bool): std.array_list.Managed(std.array_list.Managed(u8))! {
        let files = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        errdefer { for (*f of files.items) f.deinit(); files.deinit(); }
        if (!_.options.load.runs_tests()) return files;
        files.append(dup_bytes(_.allocator, OTHER_NAMES_OF_TEST_RUNNER_PATH)?)?;
        if (!are_installed) files.append(dup_bytes(_.allocator, GLOBALS_OF_TEST_RUNNER)?)?;
        return files;
    }

    pub fn loader_of(*_, req: LoaderRequest): HostLoader! {
        switch (_.served_by(req.path)) { .Declarations, .RuntimeTypes => return BY_NAME, else => {} }
        if (attr := req.type_attribute) {
            if (std.mem.eql(u8, attr, "macro")) {
                _.refuse("macros are disabled in AOT mode")?;
            } else if (chosen_raw := loader_from_type_attribute(attr)) {
                const is_embed = if (ea := req.embed_attribute) std.mem.eql(u8, ea, "true") else false;
                const chosen: Loader = if (chosen_raw == LOADER_SQLITE && is_embed) LOADER_SQLITE_EMBEDDED else chosen_raw;
                return to_host_loader_of_attribute(chosen);
            }
        }
        const ld = _.default_loader_for(req.path, req.kind, req.is_linked_by_bundler);
        const by_nm = to_host_loader(ld, req.path);
        const fails = !req.is_linked_by_bundler && by_nm == BY_NAME && !_.options.aot.runs_in_place &&
            _.served_by(req.path) == .Disk && loader_named_by_path(_.options.load.loaders, req.path) == null &&
            !_.is_read_by_plugin(req.path) && !_.is_code(req.path)?;
        return if (fails) to_host_loader_of_attribute(ld) else by_nm;
    }

    pub fn loads_as_code(path: []const u8, loader: HostLoader): bool {
        return script_kind_of(_.requested_loader(loader, path)) != null;
    }

    pub fn read_code(*_, path: []const u8): CodeRead! {
        if (text := _.modules_with_queries.text_in_place_of_file(path)) {
            return CodeRead{ kind: .Text, text: dup_bytes(_.allocator, text)? };
        }
        const file = _.modules_with_queries.file_behind(path);
        const served = _.served_by(file);
        switch (served) {
            .Declarations => return CodeRead{ kind: .Text, text: dup_bytes(_.allocator, _.declaration_text(file))? },
            .RuntimeTypes => return CodeRead{ kind: .Text, text: dup_bytes(_.allocator, "")? },
            .PluginModule, .Disk => {},
        }
        if (_.should_ask_plugins(served, file)) {
            if (idx := _.plugins.find_index(file)) {
                const mod = _.plugins.modules.items[idx];
                if (mod.is_deferred) return CodeRead{ kind: .Deferred, text: dup_bytes(_.allocator, "")? };
                return CodeRead{ kind: .Text, text: dup_bytes(_.allocator, mod.text.items)? };
            }
        }
        if (disk_bytes := _.read_disk_file(file)?) {
            return CodeRead{ kind: .Text, text: disk_bytes };
        }
        _.record_unreadable(file)?;
        return CodeRead{ kind: .Missing, text: dup_bytes(_.allocator, "")? };
    }

    pub fn is_read_by_plugin(path: []const u8): bool {
        if (_.modules_with_queries.text_in_place_of_file(path) != null) return false;
        const file = _.modules_with_queries.file_behind(path);
        return _.should_ask_plugins(_.served_by(file), file) && _.plugins.has_load_plugins_flag;
    }

    pub fn can_read_in_background(path: []const u8, loader: HostLoader): bool {
        return _.requested_loader(loader, path) == LOADER_FILE && _.asset_paths_ignore_contents;
    }

    pub fn start_background_reads(*_, paths: []const []const u8): bool! {
        for (p of paths) {
            if (!_.is_among(_.background_reads.items, p)) {
                _.background_reads.append(dup_bytes(_.allocator, p)?)?;
            }
        }
        return true;
    }

    pub fn is_plugin_source(path: []const u8): bool { return _.plugin_loader(path) != null; }
    pub fn object_prototype_takes_names(): bool { return _.options.load.runs_tests(); }
    pub fn may_any_file_become_main_module(): bool { return _.may_store_path_of_main_module; }
    pub fn may_start_workers_fn(): bool { return _.may_start_workers; }
    pub fn may_load_files_again_fn(): bool { return _.may_load_files_again; }

    pub fn loader_of_code_in_place_of_typed_file(path: []const u8): HostLoader? {
        const ld = _.loader_in_place_of_typed_file(path) ?? return null;
        const hl = to_host_loader(ld, path);
        return if (hl != BY_NAME) hl else null;
    }

    pub fn loader_of_module_form(path: []const u8): HostLoader? {
        if (_.options.aot.runs_in_several_realms) return null;
        const ld = _.default_loader(path);
        if (script_kind_of(ld) == null) return null;
        return to_host_loader_of_attribute(ld);
    }

    pub fn parse_code(*_, path: []const u8, req_loader: HostLoader, text: []const u8): ParsedCodeResult! {
        const served = _.served_by(path);
        const requested = _.requested_loader(req_loader, path);
        const is_bg = requested == LOADER_FILE && _.is_background_read(path);
        const pl_opt = if (is_bg) null else _.plugin_loader(path);
        const ld: Loader = switch (served) {
            .Declarations, .RuntimeTypes => LOADER_TS,
            .PluginModule, .Disk => pl_opt ?? requested,
        };
        const is_from_plugin = pl_opt != null;
        const load = _.options.load;

        if (script_kind_of(ld) == null) {
            if (ld == LOADER_HTML && !load.runs_tests() && _.options.aot.runs_in_place) {
                _.refuse_file("an import of an HTML page in a program that runs in place", path)?;
            }
            const is_blank_json = ld == LOADER_JSON && !load.runs_tests() && !_.options.aot.runs_in_place && !is_from_plugin && is_all_whitespace(text);
            const is_refused_json = is_blank_json || (load.runs_tests() && ld == LOADER_JSON && !is_taken_by_json_parse(text));
            const is_empty_md = ld == LOADER_MD && !load.runs_tests() && !_.options.aot.runs_in_place && !is_from_plugin && is_short_blank_text(text);

            if (ld == LOADER_TEXT || ld == LOADER_FILE) {
                let updated = false;
                for (*s of _.sizes_of_embedded_texts.items) {
                    if (std.mem.eql(u8, s.path.items, path)) { s.size = @max(s.size, text.len); updated = true; break; }
                }
                if (!updated) _.sizes_of_embedded_texts.append(PathSizeEntry{ path: dup_bytes(_.allocator, path)?, size: text.len })?;
            }

            if (is_refused_json || is_empty_md) {
                let src = ParsedSource.init(_.allocator, .Program, LOADER_JS);
                src.byte_count = text.len;
                src.file_with_query = _.file_with_query(path)?;
                if (is_refused_json) {
                    const msg = if (is_all_whitespace(text)) JSON_PARSE_ERROR_FOR_BLANK_TEXT else JSON_PARSE_ERROR;
                    src.parse_failure = dup_bytes(_.allocator, msg)?;
                }
                return ParsedCodeResult{ text: dup_bytes(_.allocator, EMPTY_MODULE)?, source: src, check_directive: null };
            }

            if (ld == LOADER_HTML && load.runs_tests() && _.default_loader(path) != LOADER_HTML) {
                let src = ParsedSource.init(_.allocator, .Program, LOADER_JS);
                src.byte_count = text.len;
                src.is_language_assumed = true;
                return ParsedCodeResult{ text: dup_bytes(_.allocator, PAGE_NOT_NAMED_AS_ONE)?, source: src, check_directive: null };
            }

            let data_src = ParsedSource.init(_.allocator, .Data, ld);
            data_src.byte_count = text.len;
            data_src.file_with_query = _.file_with_query(path)?;
            return ParsedCodeResult{ text: dup_bytes(_.allocator, text)?, source: data_src, check_directive: null };
        }

        const is_entry_text = _.plugins.loader_of_entry_text(path) != null;
        const is_lang_assumed = is_entry_text || (served == .Disk && !is_from_plugin && loader_named_by_path(load.loaders, path) == null);
        let src = ParsedSource.init(_.allocator, .Program, ld);
        src.byte_count = text.len;
        src.is_language_assumed = is_lang_assumed;
        src.file_with_query = _.file_with_query(path)?;
        const check_dir: bool? = if (_.runs_despite_its_name(path) || _.modules_with_queries.is_module_of_phase(path)) false else null;
        return ParsedCodeResult{ text: dup_bytes(_.allocator, text)?, source: src, check_directive: check_dir };
    }

    pub fn may_copy_factories(source: ParsedSource): bool {
        return source.kind == .Program && !_.options.aot.counts_executions;
    }

    pub fn finish_file(*_, info: FinishedFileInfo, source: *ParsedSource): std.array_list.Managed(HostResolution)! {
        let answers = std.array_list.Managed(HostResolution).init(_.allocator);
        errdefer { for (*a of answers.items) a.~init(); answers.deinit(); }

        if (info.asks_for_unseen_code) _.has_file_that_asks_for_what_unseen_code_finds = true;
        if (_.options.load.runs_tests() && (info.reaches_module_cache || info.loses_sight_of_module_cache || info.resets_modules)) {
            _.may_load_files_again = true;
        }
        if (info.may_store_path_of_main_module) _.may_store_path_of_main_module = true;
        if (info.starts_workers_flag || info.mentions_evaluator || info.exposes_global_object) {
            _.may_start_workers = true;
        }
        for (mod_id of info.scanned_modules) {
            answers.append(HostResolution{ Module: mod_id })?;
        }
        * = source;
        return answers;
    }

    pub fn host_path_style(): PathStyle {
        if (_.options.aot.runs_in_place) {
            return if (builtin.os.tag == .windows) .Windows else .Posix;
        }
        return if (std.mem.indexOfScalar(u8, _.options.paths.module_prefix, '\\') != null) .Windows else .Posix;
    }
}
