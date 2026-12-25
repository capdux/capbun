// Source: bun-v1.5.0 src/bundler/aot/metafile.rs | Eco: decouple
//! AOT build metafile JSON emission, page-bundle input aggregation, and markdown/file output hooks.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub enum ModuleFormat: u8 { Esm = 0, Cjs = 1, Json = 2, Css = 3 }
pub enum ExportsKind: u8 { None = 0, Cjs = 1, Esm = 2, EsmWithDynamicFallback = 3, EsmWithDynamicFallbackFromCjs = 4 }
pub enum MetaLoader: u8 { Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Json = 4, Css = 5, LocalCss = 6, GlobalCss = 7, File = 8, Other = 9 }

pub enum ImportKind: u8 {
    Stmt = 0, Require = 1, Dynamic = 2, RequireResolve = 3, At = 4, Url = 5, New = 6, Internal = 7, HtmlManifest = 8,
    fn label(): []const u8 {
        switch (_) {
            .Stmt => return "import-statement",
            .Require => return "require-call",
            .Dynamic => return "dynamic-import",
            .RequireResolve => return "require-resolve",
            .At => return "import-rule",
            .Url => return "url-token",
            .New => return "new-url",
            .Internal => return "internal",
            .HtmlManifest => return "html-manifest",
        }
    }
}

pub struct ImportAttribute {
    key: OwnedBytes = OwnedBytes.init(),
    value: OwnedBytes = OwnedBytes.init(),
    fn clone(): ImportAttribute { return ImportAttribute{ key: OwnedBytes.fromSlice(_.key.slice()), value: OwnedBytes.fromSlice(_.value.slice()) }; }
    fn eql(other: ImportAttribute): bool {
        return std.mem.eql(u8, _.key.slice(), other.key.slice()) && std.mem.eql(u8, _.value.slice(), other.value.slice());
    }
    ~init() { _.key.~init(); _.value.~init(); }
}

pub enum ImportTargetKind: u8 { Input = 0, External = 1 }

pub struct ImportTarget {
    kind: ImportTargetKind = .Input,
    input_index: u32 = 0,
    loader: MetaLoader = .Js,
    external_path: OwnedBytes = OwnedBytes.init(),
    static fn makeInput(idx: u32, loader: MetaLoader): ImportTarget { return ImportTarget{ kind: .Input, input_index: idx, loader: loader }; }
    static fn makeExternal(path: []const u8): ImportTarget { return ImportTarget{ kind: .External, external_path: OwnedBytes.fromSlice(path) }; }
    fn clone(): ImportTarget {
        return ImportTarget{ kind: _.kind, input_index: _.input_index, loader: _.loader, external_path: OwnedBytes.fromSlice(_.external_path.slice()) };
    }
    fn eql(other: ImportTarget): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Input) return _.input_index == other.input_index && _.loader == other.loader;
        return std.mem.eql(u8, _.external_path.slice(), other.external_path.slice());
    }
    ~init() { _.external_path.~init(); }
}

pub struct ModuleImport {
    target: ImportTarget = ImportTarget{},
    kind: ImportKind = .Stmt,
    original: OwnedBytes = OwnedBytes.init(),
    attributes: OwnedList<ImportAttribute> = OwnedList<ImportAttribute>.init(),
    fn clone(): ModuleImport {
        let attrs = OwnedList<ImportAttribute>.init();
        for (a of _.attributes.slice()) { attrs.append(a.clone()); }
        return ModuleImport{ target: _.target.clone(), kind: _.kind, original: OwnedBytes.fromSlice(_.original.slice()), attributes: move attrs };
    }
    fn eql(other: ModuleImport): bool {
        if (_.kind != other.kind || !_.target.eql(other.target) || !std.mem.eql(u8, _.original.slice(), other.original.slice())) return false;
        const a = _.attributes.slice();
        const b = other.attributes.slice();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) : (i += 1) { if (!a[i].eql(b[i])) return false; }
        return true;
    }
    ~init() { _.target.~init(); _.original.~init(); for (*a of _.attributes.sliceMut()) { a.~init(); } _.attributes.~init(); }
}

pub struct ModuleInput {
    path: OwnedBytes = OwnedBytes.init(),
    byte_count: u64 = 0,
    format: ModuleFormat? = null,
    imports: OwnedList<ModuleImport> = OwnedList<ModuleImport>.init(),
    code_byte_count: u64 = 0,
    fn cloneMetadataOnly(): ModuleInput {
        return ModuleInput{ path: OwnedBytes.fromSlice(_.path.slice()), byte_count: _.byte_count, format: _.format, imports: OwnedList<ModuleImport>.init(), code_byte_count: 0 };
    }
    ~init() { _.path.~init(); for (*imp of _.imports.sliceMut()) { imp.~init(); } _.imports.~init(); }
}

pub struct ModuleList {
    inputs: OwnedList<ModuleInput> = OwnedList<ModuleInput>.init(),
    entry_point: u32? = null,
    exports: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    inlined_strings: OwnedList<OwnedBytes> = OwnedList<OwnedBytes>.init(),
    static fn init(): ModuleList { return ModuleList{}; }
    ~init() {
        for (*inp of _.inputs.sliceMut()) { inp.~init(); }
        _.inputs.~init();
        for (*e of _.exports.sliceMut()) { e.~init(); }
        _.exports.~init();
        for (*s of _.inlined_strings.sliceMut()) { s.~init(); }
        _.inlined_strings.~init();
    }
}

pub struct MetafileOutput { file_name: []const u8 = "", byte_count: u64 = 0 }
pub struct MetafileFiles { output_directory: []const u8 = "", json_path: []const u8 = "", markdown_path: []const u8 = "" }

fn hexUpper(n: u8): u8 { return if (n < 10) ('0' + n) else ('A' + (n - 10)); }

fn appendUnicodeEscape(out: *OwnedBytes, cu: u16) {
    out.appendSlice("\\u");
    out.push(hexUpper(@as(u8, @intCast((cu >> 12) & 0xF))));
    out.push(hexUpper(@as(u8, @intCast((cu >> 8) & 0xF))));
    out.push(hexUpper(@as(u8, @intCast((cu >> 4) & 0xF))));
    out.push(hexUpper(@as(u8, @intCast(cu & 0xF))));
}

pub fn pushJsonString(out: *OwnedBytes, bytes: []const u8) {
    out.push('"');
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        switch (b) {
            '"' => { out.appendSlice("\\\""); i += 1; },
            '\\' => { out.appendSlice("\\\\"); i += 1; },
            0x08 => { out.appendSlice("\\b"); i += 1; },
            0x0C => { out.appendSlice("\\f"); i += 1; },
            '\n' => { out.appendSlice("\\n"); i += 1; },
            '\r' => { out.appendSlice("\\r"); i += 1; },
            '\t' => { out.appendSlice("\\t"); i += 1; },
            else => {
                if (b < 0x20) {
                    appendUnicodeEscape(out, @as(u16, b));
                    i += 1;
                } else if (b == 0xED && i + 2 < bytes.len && (bytes[i + 1] & 0xE0) == 0xA0 && (bytes[i + 2] & 0xC0) == 0x80) {
                    const cp: u16 = (@as(u16, b & 0x0F) << 12) | (@as(u16, bytes[i + 1] & 0x3F) << 6) | @as(u16, bytes[i + 2] & 0x3F);
                    appendUnicodeEscape(out, cp);
                    i += 3;
                } else {
                    out.push(b);
                    i += 1;
                }
            },
        }
    }
    out.push('"');
}

fn appendU64(out: *OwnedBytes, val: u64) {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(buf[0..], "{d}", .{ val }) catch "0";
    out.appendSlice(s);
}

fn writeStrings(json: *OwnedBytes, strings: []const OwnedBytes) {
    json.push('[');
    let i: usize = 0;
    while (i < strings.len) : (i += 1) {
        json.appendSlice(if (i == 0) "\n        " else ",\n        ");
        pushJsonString(json, strings[i].slice());
    }
    if (strings.len > 0) json.appendSlice("\n      ");
    json.push(']');
}

fn writeWithAttributes(json: *OwnedBytes, attrs: []const ImportAttribute, loader: MetaLoader?) {
    let has_type = false;
    for (a of attrs) { if (std.mem.eql(u8, a.key.slice(), "type")) { has_type = true; break; } }
    let implicit_json = false;
    if (!has_type) {
        if (ld := loader) { implicit_json = ld == .Json; }
    }
    if (attrs.len == 0 && !implicit_json) return;

    json.appendSlice(",\n          \"with\": { ");
    let first = true;
    for (a of attrs) {
        if (!first) json.appendSlice(", ");
        first = false;
        pushJsonString(json, a.key.slice());
        json.appendSlice(": ");
        pushJsonString(json, a.value.slice());
    }
    if (implicit_json) {
        if (!first) json.appendSlice(", ");
        json.appendSlice("\"type\": \"json\"");
    }
    json.appendSlice(" }");
}

fn writeImport(json: *OwnedBytes, modules: ModuleList, imp: ModuleImport) {
    let path: []const u8 = "";
    let loader: MetaLoader? = null;
    if (imp.target.kind == .Input) {
        path = modules.inputs.slice()[@as(usize, @intCast(imp.target.input_index))].path.slice();
        loader = imp.target.loader;
    } else {
        path = imp.target.external_path.slice();
    }
    json.appendSlice("\n        {\n          \"path\": ");
    pushJsonString(json, path);
    json.appendSlice(",\n          \"kind\": \"");
    json.appendSlice(imp.kind.label());
    json.push('"');
    const orig = imp.original.slice();
    if (orig.len > 0 && !std.mem.eql(u8, orig, path)) {
        json.appendSlice(",\n          \"original\": ");
        pushJsonString(json, orig);
    }
    if (imp.target.kind == .External) json.appendSlice(",\n          \"external\": true");
    writeWithAttributes(json, imp.attributes.slice(), loader);
    json.appendSlice("\n        }");
}

fn writeInput(json: *OwnedBytes, modules: ModuleList, input: ModuleInput) {
    pushJsonString(json, input.path.slice());
    json.appendSlice(": {\n      \"bytes\": ");
    appendU64(json, input.byte_count);
    json.appendSlice(",\n      \"imports\": [");
    const imps = input.imports.slice();
    let i: usize = 0;
    while (i < imps.len) : (i += 1) {
        if (i > 0) json.push(',');
        writeImport(json, modules, imps[i]);
    }
    json.appendSlice("\n      ]");
    if (fmt := input.format) {
        json.appendSlice(",\n      \"format\": \"");
        switch (fmt) {
            .Esm => json.appendSlice("esm"),
            .Cjs => json.appendSlice("cjs"),
            .Json => json.appendSlice("json"),
            .Css => json.appendSlice("css"),
        }
        json.push('"');
    }
    json.appendSlice("\n    }");
}

pub fn writeMetafile(modules: ModuleList, output: MetafileOutput): OwnedBytes {
    let json = OwnedBytes.fromSlice("{\n  \"inputs\": {");
    const inputs = modules.inputs.slice();
    let i: usize = 0;
    while (i < inputs.len) : (i += 1) {
        json.appendSlice(if (i == 0) "\n    " else ",\n    ");
        writeInput(*json, modules, inputs[i]);
    }
    json.appendSlice("\n  },\n  \"outputs\": {\n    ");
    let out_name = OwnedBytes.fromSlice("./");
    out_name.appendSlice(output.file_name);
    pushJsonString(*json, out_name.slice());
    json.appendSlice(": {\n      \"bytes\": ");
    appendU64(*json, output.byte_count);
    json.appendSlice(",\n      \"inputs\": {");
    let j: usize = 0;
    while (j < inputs.len) : (j += 1) {
        json.appendSlice(if (j == 0) "\n        " else ",\n        ");
        pushJsonString(*json, inputs[j].path.slice());
        json.appendSlice(": {\n          \"bytesInOutput\": ");
        appendU64(*json, inputs[j].code_byte_count);
        json.appendSlice("\n        }");
    }
    json.appendSlice("\n      },\n      \"imports\": [\n      ],\n      \"exports\": ");
    writeStrings(*json, modules.exports.slice());
    json.appendSlice(",\n      \"inlinedStrings\": ");
    writeStrings(*json, modules.inlined_strings.slice());
    if (ep := modules.entry_point) {
        json.appendSlice(",\n      \"entryPoint\": ");
        pushJsonString(*json, inputs[@as(usize, @intCast(ep))].path.slice());
    }
    json.appendSlice("\n    }\n  }\n}\n");
    return move json;
}

pub const GenerateMarkdownFn = *const fn (*!?, []const u8, *OwnedBytes) bool;
pub const WriteMetafileOutputFn = *const fn (*!?, []const u8, []const u8, []const u8, bool) void;
pub const WarnMetafileFn = *const fn (*!?, []const u8) void;

pub struct MetafileFileHooks {
    ctx: *!? = null,
    generate_markdown: GenerateMarkdownFn? = null,
    write_output: WriteMetafileOutputFn? = null,
    warn_fn: WarnMetafileFn? = null,
}

pub fn writeMetafileFiles(json: []const u8, files: MetafileFiles, hooks: MetafileFileHooks): OwnedBytes? {
    let markdown: OwnedBytes? = null;
    if (files.markdown_path.len > 0) {
        if (gen := hooks.generate_markdown) {
            let md = OwnedBytes.init();
            if (gen(hooks.ctx, json, *md)) markdown = move md
            else if (w := hooks.warn_fn) w(hooks.ctx, "Failed to generate metafile markdown");
        }
    }
    if (writer := hooks.write_output) {
        if (files.json_path.len > 0) writer(hooks.ctx, files.output_directory, files.json_path, json, false);
        if (md := markdown) writer(hooks.ctx, files.output_directory, files.markdown_path, md.slice(), true);
    }
    return move markdown;
}

pub struct PrintedChunkItem { source_index: u32 = 0, code_len: usize = 0, is_html: bool = false, is_copied_css_stub: bool = false }
pub struct PageChunkView { unique_key: []const u8 = "", is_entry_point: bool = false, entry_source_index: u32 = 0, file_indices: []const u32 = [], printed_items: []const PrintedChunkItem = [] }
pub struct PageImportRecordView { kind: ImportKind = .Stmt, imports_chunk: bool = false, has_source_index: bool = false, source_index: u32 = 0, path_text: []const u8 = "", original_path: []const u8 = "" }
pub struct PageSourceView { pretty_path: []const u8 = "", raw_path: []const u8 = "", contents_len: usize = 0, is_file: bool = true, loader: MetaLoader = .Js, exports_kind: ExportsKind = .None, css_source_index: u32? = null, imports: []const PageImportRecordView = [] }
pub struct CopiedFileSize { plugin_module: []const u8 = "", size: usize = 0 }
pub const StatFileSizeFn = *const fn (*!?, []const u8) u64;

pub struct PageLinkerView {
    runtime_index: u32 = 0,
    sources: []const PageSourceView = [],
    chunks: []const PageChunkView = [],
    copied_files: []const CopiedFileSize = [],
    stat_ctx: *!? = null,
    stat_fn: StatFileSizeFn? = null,
}

struct FileCodeCount { file: u32 = 0, code_byte_count: u64 = 0 }

fn findFilePlace(files: []const FileCodeCount, file: u32): u32? {
    let i: usize = 0;
    while (i < files.len) : (i += 1) { if (files[i].file == file) return @as(u32, @intCast(i)); }
    return null;
}

fn resolveSourceIndex(sources: []const PageSourceView, file: u32): u32 {
    const idx: usize = @as(usize, @intCast(file));
    if (idx < sources.len) { if (css_idx := sources[idx].css_source_index) return css_idx; }
    return file;
}

fn containsU32(slice: []const u32, needle: u32): bool {
    for (v of slice) { if (v == needle) return true; }
    return false;
}

fn formatOfFile(loader: MetaLoader, ek: ExportsKind): ModuleFormat? {
    switch (loader) {
        .Js, .Jsx, .Ts, .Tsx => {
            if (ek == .Cjs || ek == .EsmWithDynamicFallbackFromCjs) return .Cjs;
            if (ek == .Esm || ek == .EsmWithDynamicFallback) return .Esm;
            return null;
        },
        .Json => return .Json,
        .Css, .LocalCss, .GlobalCss => return .Css,
        else => return null,
    }
}

pub fn listInputsOfPages(view: PageLinkerView, entry_point: u32): OwnedList<ModuleInput> {
    let files = OwnedList<FileCodeCount>.init();
    for (chunk of view.chunks) {
        if (containsU32(chunk.file_indices, entry_point)) continue;
        for (raw_file of chunk.file_indices) {
            const file = resolveSourceIndex(view.sources, raw_file);
            if (file == view.runtime_index || view.sources[@as(usize, @intCast(file))].pretty_path.len == 0) continue;
            if (findFilePlace(files.slice(), file) == null) files.append(FileCodeCount{ file: file, code_byte_count: 0 });
        }
        for (item of chunk.printed_items) {
            if (item.is_html) continue;
            if (!containsU32(chunk.file_indices, item.source_index) && !item.is_copied_css_stub) continue;
            const file = resolveSourceIndex(view.sources, item.source_index);
            if (file == view.runtime_index || view.sources[@as(usize, @intCast(file))].pretty_path.len == 0) continue;
            if (place := findFilePlace(files.slice(), file)) {
                files.sliceMut()[@as(usize, @intCast(place))].code_byte_count += @as(u64, @intCast(item.code_len));
            } else {
                files.append(FileCodeCount{ file: file, code_byte_count: @as(u64, @intCast(item.code_len)) });
            }
        }
    }

    let out = OwnedList<ModuleInput>.init();
    for (entry of files.slice()) {
        const src = view.sources[@as(usize, @intCast(entry.file))];
        let byte_count: u64 = @as(u64, @intCast(src.contents_len));
        if (byte_count == 0) {
            if (!src.is_file) {
                for (cf of view.copied_files) {
                    if (std.mem.eql(u8, cf.plugin_module, src.pretty_path)) { byte_count = @as(u64, @intCast(cf.size)); break; }
                }
            } else if (sf := view.stat_fn) {
                byte_count = sf(view.stat_ctx, src.raw_path);
            }
        }
        let imps = OwnedList<ModuleImport>.init();
        for (rec of src.imports) {
            if (rec.kind == .Internal) continue;
            let resolved_file: u32? = null;
            if (rec.imports_chunk) {
                for (ch of view.chunks) {
                    if (ch.is_entry_point && std.mem.eql(u8, ch.unique_key, rec.path_text)) { resolved_file = ch.entry_source_index; break; }
                }
            } else if (rec.has_source_index) {
                resolved_file = rec.source_index;
            }
            if (rf := resolved_file) {
                const mapped = resolveSourceIndex(view.sources, rf);
                if (place := findFilePlace(files.slice(), mapped)) {
                    imps.append(ModuleImport{
                        target: ImportTarget.makeInput(place, view.sources[@as(usize, @intCast(rf))].loader),
                        kind: rec.kind, original: OwnedBytes.fromSlice(rec.original_path),
                    });
                }
            } else {
                imps.append(ModuleImport{
                    target: ImportTarget.makeExternal(rec.path_text),
                    kind: rec.kind, original: OwnedBytes.fromSlice(rec.original_path),
                });
            }
        }
        out.append(ModuleInput{
            path: OwnedBytes.fromSlice(src.pretty_path), byte_count: byte_count,
            format: formatOfFile(src.loader, src.exports_kind), imports: move imps, code_byte_count: entry.code_byte_count,
        });
    }
    return move out;
}

fn findInputByPath(inputs: []const ModuleInput, path: []const u8): u32? {
    let i: usize = 0;
    while (i < inputs.len) : (i += 1) { if (std.mem.eql(u8, inputs[i].path.slice(), path)) return @as(u32, @intCast(i)); }
    return null;
}

pub fn addInputsOfPages(modules: *ModuleList, move pages: OwnedList<ModuleInput>) {
    let places = OwnedList<u32>.init();
    for (page of pages.slice()) {
        if (existing := findInputByPath(modules.inputs.slice(), page.path.slice())) {
            places.append(existing);
        } else {
            const idx: u32 = @as(u32, @intCast(modules.inputs.len()));
            modules.inputs.append(page.cloneMetadataOnly());
            places.append(idx);
        }
    }
    const place_slice = places.slice();
    const page_slice = pages.slice();
    let i: usize = 0;
    while (i < page_slice.len) : (i += 1) {
        const dest_idx: usize = @as(usize, @intCast(place_slice[i]));
        const dest = *modules.inputs.sliceMut()[dest_idx];
        dest.code_byte_count += page_slice[i].code_byte_count;
        for (imp of page_slice[i].imports.slice()) {
            let remapped = imp.clone();
            if (remapped.target.kind == .Input) {
                remapped.target.input_index = place_slice[@as(usize, @intCast(remapped.target.input_index))];
            }
            let exists = false;
            for (cur of dest.imports.slice()) { if (cur.eql(remapped)) { exists = true; break; } }
            if (!exists) dest.imports.append(move remapped);
        }
    }
    for (*p of pages.sliceMut()) { p.~init(); }
    pages.~init();
}

fn makeTestInput(path: []const u8, code_bytes: u64): ModuleInput {
    return ModuleInput{ path: OwnedBytes.fromSlice(path), byte_count: 10, format: .Esm, imports: OwnedList<ModuleImport>.init(), code_byte_count: code_bytes };
}

pub fn verifyMetafile(): bool {
    let modules = ModuleList.init();
    modules.inputs.append(makeTestInput("a.ts", 64));
    modules.entry_point = 0;
    const json = writeMetafile(modules, MetafileOutput{ file_name: "a", byte_count: 4096 });
    if (std.mem.indexOf(u8, json.slice(), "\"./a\": {") == null) return false;
    if (std.mem.indexOf(u8, json.slice(), "\"bytesInOutput\": 64") == null) return false;
    if (std.mem.indexOf(u8, json.slice(), "\"entryPoint\": \"a.ts\"") == null) return false;

    let m2 = ModuleList.init();
    let main_in = makeTestInput("main.ts", 64);
    main_in.imports.append(ModuleImport{ target: ImportTarget.makeInput(1, .Js), kind: .HtmlManifest });
    m2.inputs.append(move main_in);
    m2.inputs.append(makeTestInput("page.html", 64));
    let shared_in = makeTestInput("shared.ts", 64);
    shared_in.imports.append(ModuleImport{ target: ImportTarget.makeInput(0, .Js), kind: .Stmt });
    m2.inputs.append(move shared_in);

    let pages = OwnedList<ModuleInput>.init();
    let p_shared = makeTestInput("shared.ts", 64);
    p_shared.imports.append(ModuleImport{ target: ImportTarget.makeInput(1, .Js), kind: .Stmt });
    pages.append(move p_shared);
    pages.append(makeTestInput("deep.ts", 64));
    let p_html = makeTestInput("page.html", 64);
    p_html.imports.append(ModuleImport{ target: ImportTarget.makeInput(0, .Js), kind: .Stmt });
    p_html.imports.append(ModuleImport{ target: ImportTarget.makeInput(3, .Js), kind: .At });
    pages.append(move p_html);
    pages.append(makeTestInput("style.css", 64));

    addInputsOfPages(*m2, move pages);
    if (m2.inputs.len() != 5 || m2.inputs.slice()[1].code_byte_count != 128 || m2.inputs.slice()[2].code_byte_count != 128) return false;
    if (m2.inputs.slice()[2].imports.len() != 2 || m2.inputs.slice()[1].imports.slice()[1].target.input_index != 4) return false;

    let esc = OwnedBytes.init();
    pushJsonString(*esc, "\xED\xA0\x80");
    return std.mem.eql(u8, esc.slice(), "\"\\uD800\"");
}
