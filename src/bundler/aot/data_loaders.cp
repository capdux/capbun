// Source: bun-v1.5.0 src/bundler/aot/data_loaders.rs | Eco: decouple
//! Data loader dispatch (JSON/JSONC/JSON5/TOML/YAML/XML/Text/Markdown/CSS/Assets/SQLite/HTML) for AOT.

import ism from "../input_source_map.cp";
import dv from "./data_values.cp";
import css_mod from "./css_modules.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type Atom = dv.Atom;
pub type Interner = dv.Interner;
pub type DataArena = dv.DataArena;
pub type DataValue = dv.DataValue;
pub type DataProperty = dv.DataProperty;
pub type DataLog = dv.DataLog;
pub type ExprStore = dv.ExprStore;

pub const REPLACEMENT_CHARACTER: []const u8 = "\xEF\xBF\xBD";
pub const FILE_NAMESPACE: []const u8 = "file";

pub err DataFailure { InvalidText, Build }

pub enum StructuredFormat: u8 { Json = 0, Jsonc = 1, Json5 = 2, Toml = 3, Yaml = 4, Xml = 5 }
pub enum DatabasePlace: u8 { Executable = 0, Disk = 1, WorkingDirectory = 2 }

pub enum DataLoader: u8 {
    Json = 0, Jsonc = 1, Json5 = 2, Toml = 3, Yaml = 4, Xml = 5,
    Text = 6, Md = 7, Dataurl = 8, Base64 = 9, Binary = 10, Copy = 11, Bunsh = 12,
    Css = 13, LocalCss = 14, GlobalCss = 15, Empty = 16, File = 17, Wasm = 18,
    Napi = 19, SqliteEmbedded = 20, Sqlite = 21, Html = 22,
    Js = 23, Jsx = 24, Ts = 25, Tsx = 26,
}

pub struct SourceFile {
    namespace: []const u8 = FILE_NAMESPACE,
    path: []const u8 = "",
    contents: []const u8 = "",
    loader: DataLoader = .Json,
}

pub enum DataModuleKind: u8 {
    Value = 0, MarkedDefault = 1, Bytes = 2, FileInPlace = 3,
    EmbeddedFile = 4, NativeAddon = 5, Database = 6, Page = 7,
}

pub struct DataModule {
    kind: DataModuleKind = .Page,
    default_val: DataValue = DataValue.makeUndefined(),
    exports_keys: bool = false,
    atom: Atom = 0,
    place: DatabasePlace = .Executable,

    static fn makeValue(val: DataValue, exports_keys: bool): DataModule {
        return DataModule{ kind: .Value, default_val: val, exports_keys: exports_keys };
    }
    static fn makeMarkedDefault(val: DataValue): DataModule {
        return DataModule{ kind: .MarkedDefault, default_val: val };
    }
    static fn makeBytes(b64: Atom): DataModule {
        return DataModule{ kind: .Bytes, atom: b64 };
    }
    static fn makeFileInPlace(val: DataValue): DataModule {
        return DataModule{ kind: .FileInPlace, default_val: val };
    }
    static fn makeEmbeddedFile(path_atom: Atom): DataModule {
        return DataModule{ kind: .EmbeddedFile, atom: path_atom };
    }
    static fn makeNativeAddon(path_atom: Atom): DataModule {
        return DataModule{ kind: .NativeAddon, atom: path_atom };
    }
    static fn makeDatabase(path_atom: Atom, place: DatabasePlace): DataModule {
        return DataModule{ kind: .Database, atom: path_atom, place: place };
    }
    static fn makePage(): DataModule {
        return DataModule{ kind: .Page };
    }
}

pub fn dataModuleEql(arena: DataArena, a: DataModule, b: DataModule): bool {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
        .Value => return a.exports_keys == b.exports_keys && dv.dataValueEql(arena, a.default_val, b.default_val),
        .MarkedDefault, .FileInPlace => return dv.dataValueEql(arena, a.default_val, b.default_val),
        .Bytes, .EmbeddedFile, .NativeAddon => return a.atom == b.atom,
        .Database => return a.atom == b.atom && a.place == b.place,
        .Page => return true,
    }
}

pub fn isShortBlankText(contents: []const u8): bool {
    if (contents.len > 32) return false;
    for (b of contents) {
        if (b != ' ' && b != '\n' && b != '\r') return false;
    }
    return true;
}

pub fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/' || path[0] == '\\') return true;
    return path.len >= 3 && ((path[0] >= 'A' && path[0] <= 'Z') || (path[0] >= 'a' && path[0] <= 'z'))
        && path[1] == ':' && (path[2] == '/' || path[2] == '\\');
}

/// Validates UTF-8 and replaces each invalid byte (including truncated sequences) with U+FFFD.
pub fn decodeUtf8Lossy(contents: []const u8): OwnedBytes {
    if (std.unicode.utf8ValidateSlice(contents)) return OwnedBytes.fromSlice(contents);
    let out = OwnedBytes.init();
    out.reserve(contents.len + REPLACEMENT_CHARACTER.len);
    let i: usize = 0;
    while (i < contents.len) {
        const b = contents[i];
        if (b < 0x80) {
            out.push(b);
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
        if (seq_len > 0 && i + seq_len <= contents.len) {
            const sub = contents[i..i + seq_len];
            if ((std.unicode.utf8Decode(sub) catch 0) != 0) {
                out.appendSlice(sub);
                i += seq_len;
                continue;
            }
        }
        out.appendSlice(REPLACEMENT_CHARACTER);
        i += 1;
    }
    return move out;
}

pub fn createStringModule(text: []const u8, atoms: *Interner): DataModule {
    return DataModule.makeValue(DataValue.makeStr(atoms.intern(text)), false);
}

pub const RenderMarkdownFn = *const fn (*!?, []const u8, *OwnedBytes) bool;
pub const EncodeFileFn = *const fn (*!?, DataLoader, []const u8, []const u8, *OwnedBytes) void;
pub const ParseStructuredTreeFn = *const fn (*!?, StructuredFormat, SourceFile, *DataLog, *ExprStore) usize?;
pub const EmbedFileFn = *const fn (*!?, SourceFile, *DataLog, *OwnedBytes) bool;
pub const FileExistsFn = *const fn (*!?, []const u8) bool;
pub const ExportCssModuleFn = *const fn (*!?, SourceFile, *DataArena, *Interner, *DataLog, *DataValue) bool;

pub struct DataLoaderHooks {
    ctx: *!? = null,
    module_prefix: []const u8 = "",
    render_markdown: RenderMarkdownFn? = null,
    encode_file: EncodeFileFn? = null,
    parse_tree: ParseStructuredTreeFn? = null,
    embed_file: EmbedFileFn? = null,
    file_exists: FileExistsFn? = null,
    export_css_module: ExportCssModuleFn? = null,
}

fn logUnsupportedOption(log: *DataLog, detail: []const u8) {
    let msg = OwnedBytes.fromSlice("Unsupported option: ");
    msg.appendSlice(detail);
    log.addError(msg.slice());
}

fn parseStructuredValue(
    hooks: DataLoaderHooks, format: StructuredFormat, file: SourceFile,
    arena: *DataArena, atoms: *Interner, log: *DataLog,
): DataValue!DataFailure {
    const errors_before = log.errors;
    let store = ExprStore.init();
    let root_opt: usize? = null;
    if (parser := hooks.parse_tree) {
        root_opt = parser(hooks.ctx, format, file, log, *store);
    }
    if (root_idx := root_opt) {
        const val = dv.dataValueFromExpr(store, root_idx, arena, atoms) catch |e| {
            dv.reportNotData(log, file.path, "the value", dv.notDataFromError(e));
            return error.Build;
        };
        return val;
    }
    if (log.errors == errors_before) {
        let msg = OwnedBytes.fromSlice("\"");
        msg.appendSlice(file.path);
        msg.appendSlice("\" could not be parsed");
        log.addError(msg.slice());
    }
    return error.InvalidText;
}

fn parseStructured(
    hooks: DataLoaderHooks, format: StructuredFormat, file: SourceFile,
    arena: *DataArena, atoms: *Interner, log: *DataLog,
): DataModule!DataFailure {
    if (isShortBlankText(file.contents)) {
        return DataModule.makeValue(DataValue.makeObject(0, 0), true);
    }
    const val = parseStructuredValue(hooks, format, file, arena, atoms, log)?;
    return DataModule.makeValue(val, true);
}

fn isCssModuleLoader(loader: DataLoader, path: []const u8): bool {
    if (loader == .LocalCss) return true;
    return (loader == .Css || loader == .GlobalCss) && css_mod.isModule(path);
}

fn embedDataFile(hooks: DataLoaderHooks, file: SourceFile, log: *DataLog): OwnedBytes!DataFailure {
    if (ef := hooks.embed_file) {
        let out = OwnedBytes.init();
        if (ef(hooks.ctx, file, log, *out)) return move out;
    }
    return error.Build;
}

pub fn parseData(
    hooks: DataLoaderHooks, file: SourceFile, arena: *DataArena, atoms: *Interner, log: *DataLog,
): DataModule!DataFailure {
    switch (file.loader) {
        .Json => return parseStructured(hooks, .Json, file, arena, atoms, log),
        .Jsonc => return parseStructured(hooks, .Jsonc, file, arena, atoms, log),
        .Json5 => return parseStructured(hooks, .Json5, file, arena, atoms, log),
        .Toml => return parseStructured(hooks, .Toml, file, arena, atoms, log),
        .Yaml => return parseStructured(hooks, .Yaml, file, arena, atoms, log),
        .Xml => return parseStructured(hooks, .Xml, file, arena, atoms, log),
        .Text => {
            const decoded = decodeUtf8Lossy(file.contents);
            return createStringModule(decoded.slice(), atoms);
        },
        .Md => {
            if (rmd := hooks.render_markdown) {
                let html = OwnedBytes.init();
                if (rmd(hooks.ctx, file.contents, *html)) {
                    const lossy = decodeUtf8Lossy(html.slice());
                    return createStringModule(lossy.slice(), atoms);
                }
            }
            log.addError("Failed to render markdown to HTML");
            return error.InvalidText;
        },
        .Dataurl, .Base64 => {
            let encoded = OwnedBytes.init();
            if (enc := hooks.encode_file) enc(hooks.ctx, file.loader, file.path, file.contents, *encoded);
            return createStringModule(encoded.slice(), atoms);
        },
        .Binary => {
            let encoded = OwnedBytes.init();
            if (enc := hooks.encode_file) enc(hooks.ctx, file.loader, file.path, file.contents, *encoded);
            return DataModule.makeBytes(atoms.intern(encoded.slice()));
        },
        .Copy => {
            logUnsupportedOption(log, "the \"copy\" loader");
            return error.Build;
        },
        .Bunsh => return createStringModule("", atoms),
        .Css, .LocalCss, .GlobalCss => {
            if (isCssModuleLoader(file.loader, file.path)) {
                if (cb := hooks.export_css_module) {
                    let obj = DataValue.makeObject(0, 0);
                    if (!cb(hooks.ctx, file, arena, atoms, log, *obj)) return error.Build;
                    return DataModule.makeValue(obj, true);
                }
            }
            return DataModule.makeMarkedDefault(DataValue.makeObject(0, 0));
        },
        .Empty => return DataModule.makeMarkedDefault(DataValue.makeObject(0, 0)),
        .File, .Wasm => {
            const path = embedDataFile(hooks, file, log)?;
            if (hooks.module_prefix.len == 0) {
                return DataModule.makeFileInPlace(DataValue.makeStr(atoms.intern(path.slice())));
            }
            return DataModule.makeEmbeddedFile(atoms.intern(path.slice()));
        },
        .Napi => {
            const path = embedDataFile(hooks, file, log)?;
            return DataModule.makeNativeAddon(atoms.intern(path.slice()));
        },
        .SqliteEmbedded => {
            const path = embedDataFile(hooks, file, log)?;
            return DataModule.makeDatabase(atoms.intern(path.slice()), .Executable);
        },
        .Sqlite => {
            let exists = false;
            if (isAbsolutePath(file.path)) {
                if (fe := hooks.file_exists) exists = fe(hooks.ctx, file.path);
            }
            return DataModule.makeDatabase(
                atoms.intern(file.path),
                if (exists) .Disk else .WorkingDirectory,
            );
        },
        .Html => return DataModule.makePage(),
        .Js, .Jsx, .Ts, .Tsx => {
            logUnsupportedOption(log, "a script loader as data");
            return error.Build;
        },
    }
}

fn testEmbedFile(_: *!?, file: SourceFile, _: *DataLog, out: *OwnedBytes): bool {
    out.appendSlice("/$bunfs/root/");
    out.appendSlice(file.path);
    return true;
}

fn testFileExists(_: *!?, path: []const u8): bool {
    return std.mem.eql(u8, path, "/existing/app.sqlite");
}

fn testRenderMd(_: *!?, src: []const u8, out: *OwnedBytes): bool {
    if (std.mem.eql(u8, src, "# a")) {
        out.appendSlice("<h1>a</h1>\n");
        return true;
    }
    return false;
}

fn testParseTree(_: *!?, format: StructuredFormat, file: SourceFile, _: *DataLog, store: *ExprStore): usize? {
    if (std.mem.eql(u8, file.contents, "{") || std.mem.eql(u8, file.contents, "a = ") || std.mem.eql(u8, file.contents, "a: [")) {
        return null;
    }
    if (std.mem.eql(u8, file.contents, "a: &x\n  b: *x\n")) return null;
    if (std.mem.eql(u8, file.contents, " \n\t") || file.contents.len == 33) return null;
    if (format == .Toml && std.mem.eql(u8, file.contents, "list = [{ at = 07:32:00 }]\n")) {
        const k_at = store.addString("at");
        const v_time = store.addTemporal(.LocalTime, "07:32:00");
        const inner_p = [dv.ExprProp{ has_key: true, key_idx: k_at, has_value: true, value_idx: v_time }];
        const inner_obj = store.addObject(inner_p[0..]);
        const arr_elems = [inner_obj];
        const arr = store.addArray(arr_elems[0..]);
        const k_list = store.addString("list");
        const top_p = [dv.ExprProp{ has_key: true, key_idx: k_list, has_value: true, value_idx: arr }];
        return store.addObject(top_p[0..]);
    }
    if (format == .Xml && std.mem.eql(u8, file.contents, "<a>1</a>")) {
        const k_a = store.addString("a");
        const v_1 = store.addString("1");
        const p = [dv.ExprProp{ has_key: true, key_idx: k_a, has_value: true, value_idx: v_1 }];
        return store.addObject(p[0..]);
    }
    if (std.mem.indexOf(u8, file.contents, "caf\xE9") != null) {
        const k_a = store.addString("a");
        const v_s = store.addString("caf\xE9");
        const p = [dv.ExprProp{ has_key: true, key_idx: k_a, has_value: true, value_idx: v_s }];
        return store.addObject(p[0..]);
    }
    const k_a = store.addString("a");
    const v_1 = store.addNumber(1.0);
    const p = [dv.ExprProp{ has_key: true, key_idx: k_a, has_value: true, value_idx: v_1 }];
    return store.addObject(p[0..]);
}

fn testEncode(_: *!?, loader: DataLoader, _: []const u8, contents: []const u8, out: *OwnedBytes) {
    if (loader == .Dataurl) out.appendSlice("data:application/octet-stream;base64,");
    out.appendSlice(contents);
}

fn expectInvalidText(hooks: DataLoaderHooks, loader: DataLoader, contents: []const u8, arena: *DataArena, atoms: *Interner): bool {
    let log = DataLog{};
    const res = parseData(hooks, SourceFile{ path: "/project/data.bin", contents: contents, loader: loader }, arena, atoms, *log) catch |e| {
        return e == error.InvalidText && log.errors >= 1;
    };
    * = res;
    return false;
}

fn expectBuildError(hooks: DataLoaderHooks, loader: DataLoader, contents: []const u8, arena: *DataArena, atoms: *Interner): bool {
    let log = DataLog{};
    const res = parseData(hooks, SourceFile{ path: "/project/data.bin", contents: contents, loader: loader }, arena, atoms, *log) catch |e| {
        return e == error.Build && log.errors >= 1;
    };
    * = res;
    return false;
}

pub fn verifyDataLoaders(): bool {
    let arena = DataArena.init();
    let atoms = Interner.init();
    let log = DataLog{};
    const hooks = DataLoaderHooks{
        module_prefix: "/$bunfs/root/",
        render_markdown: &testRenderMd,
        encode_file: &testEncode,
        parse_tree: &testParseTree,
        embed_file: &testEmbedFile,
        file_exists: &testFileExists,
    };

    const structured_loaders = [DataLoader.Json, DataLoader.Jsonc, DataLoader.Json5, DataLoader.Toml, DataLoader.Yaml];
    for (ld of structured_loaders) {
        const m = parseData(hooks, SourceFile{ path: "a.dat", contents: "{\"a\":1}", loader: ld }, *arena, *atoms, *log) catch return false;
        if (m.kind != .Value || !m.exports_keys || m.default_val.kind != .Object) return false;
    }

    const m_xml = parseData(hooks, SourceFile{ path: "a.xml", contents: "<a>1</a>", loader: .Xml }, *arena, *atoms, *log) catch return false;
    if (m_xml.kind != .Value || !m_xml.exports_keys) return false;

    const m_ill = parseData(hooks, SourceFile{ path: "i.json", contents: "{\"a\":\"caf\xE9\"}", loader: .Json }, *arena, *atoms, *log) catch return false;
    const ill_props = arena.objectSlice(m_ill.default_val);
    if (ill_props.len != 1 || !std.mem.eql(u8, atoms.bytes(ill_props[0].value.atom_a), "caf\xEF\xBF\xBD")) return false;

    const m_blank = parseData(hooks, SourceFile{ path: "b.json", contents: " \n\r", loader: .Json }, *arena, *atoms, *log) catch return false;
    if (m_blank.kind != .Value || m_blank.default_val.span_len != 0) return false;
    if (!isShortBlankText("                                ")) return false;
    if (isShortBlankText("                                 ")) return false;

    if (!expectInvalidText(hooks, .Json, " \n\t", *arena, *atoms)) return false;
    if (!expectInvalidText(hooks, .Json, "{", *arena, *atoms)) return false;
    if (!expectInvalidText(hooks, .Toml, "a = ", *arena, *atoms)) return false;
    if (!expectInvalidText(hooks, .Yaml, "a: [", *arena, *atoms)) return false;
    if (!expectInvalidText(hooks, .Yaml, "a: &x\n  b: *x\n", *arena, *atoms)) return false;
    if (!expectBuildError(hooks, .Copy, "x", *arena, *atoms)) return false;
    if (!expectBuildError(hooks, .Js, "x", *arena, *atoms)) return false;

    const lossy = decodeUtf8Lossy("a\xE2\x82b\xF0\x9F\x98");
    if (!std.mem.eql(u8, lossy.slice(), "a\xEF\xBF\xBD\xEF\xBF\xBDb\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD")) return false;

    const m_txt = parseData(hooks, SourceFile{ path: "a.txt", contents: "a\xFFb", loader: .Text }, *arena, *atoms, *log) catch return false;
    if (!std.mem.eql(u8, atoms.bytes(m_txt.default_val.atom_a), "a\xEF\xBF\xBDb")) return false;

    const m_md = parseData(hooks, SourceFile{ path: "r.md", contents: "# a", loader: .Md }, *arena, *atoms, *log) catch return false;
    if (!std.mem.eql(u8, atoms.bytes(m_md.default_val.atom_a), "<h1>a</h1>\n")) return false;

    const m_b64 = parseData(hooks, SourceFile{ path: "a.bin", contents: "abc", loader: .Binary }, *arena, *atoms, *log) catch return false;
    if (m_b64.kind != .Bytes || !std.mem.eql(u8, atoms.bytes(m_b64.atom), "abc")) return false;

    const m_css = parseData(hooks, SourceFile{ path: "s.css", contents: ".c{}", loader: .Css }, *arena, *atoms, *log) catch return false;
    if (m_css.kind != .MarkedDefault) return false;

    const m_html = parseData(hooks, SourceFile{ path: "p.html", contents: "<html></html>", loader: .Html }, *arena, *atoms, *log) catch return false;
    if (m_html.kind != .Page) return false;

    const m_bunsh = parseData(hooks, SourceFile{ path: "x.sh", contents: "echo hi", loader: .Bunsh }, *arena, *atoms, *log) catch return false;
    if (!std.mem.eql(u8, atoms.bytes(m_bunsh.default_val.atom_a), "")) return false;

    const m_file = parseData(hooks, SourceFile{ path: "data.bin", contents: "x", loader: .File }, *arena, *atoms, *log) catch return false;
    if (m_file.kind != .EmbeddedFile) return false;

    const m_wasm = parseData(hooks, SourceFile{ path: "m.wasm", contents: "x", loader: .Wasm }, *arena, *atoms, *log) catch return false;
    if (m_wasm.kind != .EmbeddedFile) return false;

    const m_napi = parseData(hooks, SourceFile{ path: "a.node", contents: "x", loader: .Napi }, *arena, *atoms, *log) catch return false;
    if (m_napi.kind != .NativeAddon) return false;

    const m_sq_emb = parseData(hooks, SourceFile{ path: "a.db", contents: "x", loader: .SqliteEmbedded }, *arena, *atoms, *log) catch return false;
    if (m_sq_emb.kind != .Database || m_sq_emb.place != .Executable) return false;

    const m_sq_disk = parseData(hooks, SourceFile{ path: "/existing/app.sqlite", contents: "x", loader: .Sqlite }, *arena, *atoms, *log) catch return false;
    if (m_sq_disk.kind != .Database || m_sq_disk.place != .Disk) return false;

    const m_sq_wd = parseData(hooks, SourceFile{ path: "/missing/app.sqlite", contents: "x", loader: .Sqlite }, *arena, *atoms, *log) catch return false;
    if (m_sq_wd.kind != .Database || m_sq_wd.place != .WorkingDirectory) return false;

    const m_toml = parseData(hooks, SourceFile{ path: "t.toml", contents: "list = [{ at = 07:32:00 }]\n", loader: .Toml }, *arena, *atoms, *log) catch return false;
    if (m_toml.kind != .Value || m_toml.default_val.kind != .Object) return false;

    const toml_props = arena.objectSlice(m_toml.default_val);
    if (toml_props.len != 1 || toml_props[0].value.kind != .Array) return false;
    const toml_items = arena.arraySlice(toml_props[0].value);
    if (toml_items.len != 1 || toml_items[0].kind != .Object) return false;
    const inner_props = arena.objectSlice(toml_items[0]);
    if (inner_props.len != 1 || inner_props[0].value.kind != .Temporal) return false;
    if (!std.mem.eql(u8, atoms.bytes(inner_props[0].value.atom_a), "PlainTime")) return false;
    if (!std.mem.eql(u8, atoms.bytes(inner_props[0].value.atom_b), "07:32:00")) return false;

    const m_dataurl = parseData(hooks, SourceFile{ path: "a.bin", contents: "abc", loader: .Dataurl }, *arena, *atoms, *log) catch return false;
    if (m_dataurl.kind != .Value || m_dataurl.exports_keys) return false;
    if (!std.mem.startsWith(u8, atoms.bytes(m_dataurl.default_val.atom_a), "data:")) return false;

    const in_place_hooks = DataLoaderHooks{
        module_prefix: "",
        embed_file: &testEmbedFile,
    };
    const m_in_place = parseData(in_place_hooks, SourceFile{ path: "data.bin", contents: "x", loader: .File }, *arena, *atoms, *log) catch return false;
    if (m_in_place.kind != .FileInPlace || m_in_place.default_val.kind != .String) return false;

    const m_empty = parseData(hooks, SourceFile{ path: "e.txt", contents: "", loader: .Empty }, *arena, *atoms, *log) catch return false;
    if (m_empty.kind != .MarkedDefault || m_empty.default_val.span_len != 0) return false;

    if (!dataModuleEql(arena, m_html, DataModule.makePage())) return false;
    if (dataModuleEql(arena, m_html, m_css)) return false;

    return true;
}
