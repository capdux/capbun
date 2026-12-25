// Source: bun-v1.5.0 src/bundler/no_bundle.rs | Eco: decouple
//! Post-processing for `bun build --no-bundle`: framing, legal comments, source maps, and metafile.
import input_source_map from "./input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const OwnedList = input_source_map.OwnedList;
pub const InputSourceMap = input_source_map.InputSourceMap;
pub const SourceInput = input_source_map.SourceInput;
pub const TextRange = input_source_map.TextRange;
pub const LoadHooks = input_source_map.LoadHooks;

pub err NoBundleError { SourceMapError, MetafileError, OutOfMemory }

pub enum Loader: u8 {
    Js = 0, Ts = 1, Css = 2, Json = 3, File = 4,
    fn isCss(): bool { return _ == .Css; }
    fn canHaveSourceMap(): bool { return _ == .Js || _ == .Ts; }
}
pub enum ImportKind: u8 { Stmt = 0, Require = 1, At = 2, Url = 3 }
pub enum SourceMapOption: u8 { None = 0, Inline = 1, Linked = 2, External = 3 }
pub enum LegalCommentsOption: u8 { None = 0, Inline = 1, Eof = 2, Linked = 3, External = 4 }
pub enum OutputKind: u8 { EntryPoint = 0, Chunk = 1, Asset = 2, Sourcemap = 3 }
pub enum CommentSyntax: u8 { Js = 0, Css = 1 }

pub struct BundleOptions {
    metafile: bool = false, input_sourcemaps: bool = true, source_map_debug_id: bool = false,
    source_map: SourceMapOption = .None, legal_comments: LegalCommentsOption = .Eof,
    banner: []const u8 = "", footer: []const u8 = "", public_path: []const u8 = "",
    destination_dir: ([]const u8)? = null, metafile_output_dir: ([]const u8)? = null, cwd: []const u8 = "",
}

pub struct LineColumnOffset {
    lines: u32 = 0, columns: u32 = 0,
    fn advance(*_, text: []const u8) {
        for (b of text) { if (b == '\n') { _.lines += 1; _.columns = 0; } else { _.columns += 1; } }
    }
}

pub struct SourceMapChunk { vlq: OwnedBytes, should_ignore: bool = false, ~init() { _.vlq.~init(); } }
pub struct ImportEntry { path: OwnedBytes, kind: ImportKind = .Stmt, is_external: bool = true, ~init() { _.path.~init(); } }
pub struct ImportRecordInput { path: []const u8, kind: ImportKind, is_external: bool }
pub struct ExtractedLegalComments {
    end_of_file: OwnedBytes, external: OwnedBytes,
    static fn init(): ExtractedLegalComments { return ExtractedLegalComments{ end_of_file: OwnedBytes.init(), external: OwnedBytes.init() }; }
    ~init() { _.end_of_file.~init(); _.external.~init(); }
}

/// Metadata that outlives the syntax tree of a single unbundled file.
pub struct FileInfo {
    input_bytes: usize = 0, hashbang: OwnedBytes, legal_comments: ExtractedLegalComments,
    imports: OwnedList<ImportEntry>, exports: OwnedList<OwnedBytes>, quoted_contents: OwnedBytes,
    has_input_source_map: bool = false, input_source_map_val: InputSourceMap,
    has_source_map_chunk: bool = false, source_map_chunk_val: SourceMapChunk,

    static fn initEmpty(): FileInfo {
        return FileInfo{
            hashbang: OwnedBytes.init(), legal_comments: ExtractedLegalComments.init(),
            imports: OwnedList<ImportEntry>.init(), exports: OwnedList<OwnedBytes>.init(),
            quoted_contents: OwnedBytes.init(), input_source_map_val: InputSourceMap.init(),
            source_map_chunk_val: SourceMapChunk{ vlq: OwnedBytes.init() },
        };
    }

    fn onSourceMapChunk(*_, move chunk: SourceMapChunk) {
        _.source_map_chunk_val.~init();
        if (!chunk.should_ignore) { _.source_map_chunk_val = move chunk; _.has_source_map_chunk = true; }
        else { _.source_map_chunk_val = SourceMapChunk{ vlq: OwnedBytes.init() }; _.has_source_map_chunk = false; }
    }

    fn inputSourceMap(*_): (*const InputSourceMap)? { return if (_.has_input_source_map) &_.input_source_map_val else null; }

    static fn initBase(
        options: BundleOptions, hooks: LoadHooks, source: SourceInput, loader: Loader,
        import_records: []const ImportRecordInput, source_map_comment: TextRange?,
    ): FileInfo {
        let info = FileInfo.initEmpty();
        info.input_bytes = source.contents.len;
        if (options.metafile) {
            for (rec of import_records) {
                if (rec.is_external) info.imports.append(ImportEntry{ path: OwnedBytes.fromSlice(rec.path), kind: rec.kind });
            }
        }
        if (options.source_map != .None && (loader.canHaveSourceMap() || loader.isCss())) {
            quoteForJson(source.contents, &info.quoted_contents);
            if (options.input_sourcemaps) {
                if (comment := source_map_comment) {
                    const loaded = input_source_map.load(source, comment, hooks) catch |e| blk: {
                        input_source_map.warnAboutInvalidMap(hooks, source.is_dependency, comment.loc, @errorName(e));
                        break :blk null;
                    };
                    if (m := loaded) {
                        info.input_source_map_val.~init(); info.input_source_map_val = move m; info.has_input_source_map = true;
                    }
                }
            }
        }
        return move info;
    }

    static fn forJs(
        options: BundleOptions, hooks: LoadHooks, source: SourceInput, loader: Loader, hashbang: []const u8,
        legal_comments: []const []const u8, import_records: []const ImportRecordInput,
        named_exports: []const []const u8, source_map_comment: TextRange?,
    ): FileInfo {
        let info = FileInfo.initBase(options, hooks, source, loader, import_records, source_map_comment);
        info.hashbang = OwnedBytes.fromSlice(hashbang);
        extractLegalComments(options.legal_comments, legal_comments, &info.legal_comments);
        if (options.metafile) { for (alias of named_exports) { info.exports.append(OwnedBytes.fromSlice(alias)); } }
        return move info;
    }

    static fn forCss(
        options: BundleOptions, hooks: LoadHooks, source: SourceInput, legal_comments: []const []const u8,
        import_records: []const ImportRecordInput, at_import_urls: []const []const u8, source_map_comment: TextRange?,
    ): FileInfo {
        let info = FileInfo.initBase(options, hooks, source, .Css, import_records, source_map_comment);
        extractLegalComments(options.legal_comments, legal_comments, &info.legal_comments);
        if (at_import_urls.len > 0) {
            let combined = OwnedList<ImportEntry>.init();
            for (u of at_import_urls) { combined.append(ImportEntry{ path: OwnedBytes.fromSlice(u), kind: .At }); }
            for (existing of info.imports.slice()) {
                combined.append(ImportEntry{ path: OwnedBytes.fromSlice(existing.path.slice()), kind: existing.kind });
            }
            for (*e of info.imports.sliceMut()) { e.~init(); }
            info.imports.~init(); info.imports = move combined;
        }
        return move info;
    }

    ~init() {
        _.hashbang.~init(); _.legal_comments.~init();
        for (*imp of _.imports.sliceMut()) { imp.~init(); } _.imports.~init();
        for (*exp of _.exports.sliceMut()) { exp.~init(); } _.exports.~init();
        _.quoted_contents.~init(); _.input_source_map_val.~init(); _.source_map_chunk_val.~init();
    }
}

pub struct OutputFile {
    src_path: OwnedBytes, dest_path: OwnedBytes, loader: Loader = .Js, output_kind: OutputKind = .EntryPoint,
    size: usize = 0, is_executable: bool = false, is_buffer: bool = true, bytes: OwnedBytes,
    ~init() { _.src_path.~init(); _.dest_path.~init(); _.bytes.~init(); }
}

pub struct MetafileOutputEntry {
    dest_path: OwnedBytes, input_path: OwnedBytes, output_bytes: usize = 0, input_bytes: usize = 0, bytes_in_output: usize = 0,
    ~init() { _.dest_path.~init(); _.input_path.~init(); }
}

pub struct OtherOutputs {
    files: OwnedList<OutputFile>, metafile_entries: OwnedList<MetafileOutputEntry>,
    static fn init(): OtherOutputs {
        return OtherOutputs{ files: OwnedList<OutputFile>.init(), metafile_entries: OwnedList<MetafileOutputEntry>.init() };
    }
    ~init() {
        for (*f of _.files.sliceMut()) { f.~init(); } _.files.~init();
        for (*m of _.metafile_entries.sliceMut()) { m.~init(); } _.metafile_entries.~init();
    }
}

pub type DestPathFn = *const fn (*!?, *const OutputFile, []const u8) OwnedBytes;
pub type GenerateSourceMapFn = *const fn (*!?, LineColumnOffset, []const u8, *const FileInfo, u64, *OwnedBytes) bool;

fn quoteForJson(raw: []const u8, out: *OwnedBytes) {
    out.push('"');
    for (b of raw) {
        switch (b) {
            '"' => out.appendSlice("\\\""), '\\' => out.appendSlice("\\\\"),
            '\n' => out.appendSlice("\\n"), '\r' => out.appendSlice("\\r"),
            '\t' => out.appendSlice("\\t"), else => out.push(b),
        }
    }
    out.push('"');
}

fn extractLegalComments(mode: LegalCommentsOption, comments: []const []const u8, out: *ExtractedLegalComments) {
    if (mode == .None || mode == .Inline) return;
    for (c of comments) { if (mode == .Eof) appendLines(&out.end_of_file, c) else appendLines(&out.external, c); }
}

fn endLine(code: *OwnedBytes) {
    const s = code.slice();
    if (s.len > 0 && s[s.len - 1] != '\n') code.push('\n');
}

fn appendLines(code: *OwnedBytes, lines: []const u8) {
    if (lines.len == 0) return;
    endLine(code); code.appendSlice(lines); endLine(code);
}

fn formatSidecarLink(public_path: []const u8, dest_path: []const u8, suffix: []const u8): OwnedBytes {
    let out = OwnedBytes.init();
    if (public_path.len > 0) {
        out.appendSlice(public_path);
        if (public_path[public_path.len - 1] != '/') out.push('/');
        out.appendSlice(dest_path);
    } else out.appendSlice(std.fs.path.basename(dest_path));
    out.appendSlice(suffix);
    return move out;
}

/// Frames the printed code of `file` with banner/footer, legal comments, source maps, and metafile data.
pub fn postProcess(
    options: BundleOptions, file: *OutputFile, move info: FileInfo,
    dest_path_ctx: *!?, dest_path_fn: DestPathFn, source_map_fn: GenerateSourceMapFn?, others: *OtherOutputs,
)!NoBundleError {
    if (!file.is_buffer) { info.input_bytes = file.size; return addToMetafile(options, file, &info, file.size, others); }
    const is_css = file.loader.isCss();
    const is_js = !is_css;
    const printed = file.bytes.slice();
    let code = OwnedBytes.init();
    if (is_js) {
        if (!std.mem.startsWith(u8, options.banner, "#!")) appendLines(&code, info.hashbang.slice());
        appendLines(&code, options.banner);
        file.is_executable = std.mem.startsWith(u8, code.slice(), "#!");
    }
    let offset = LineColumnOffset{};
    offset.advance(code.slice());
    code.appendSlice(printed);
    appendLines(&code, info.legal_comments.end_of_file.slice());
    if (is_js) appendLines(&code, options.footer);
    file.dest_path.~init();
    file.dest_path = dest_path_fn(dest_path_ctx, file, code.slice());

    let comments = OwnedBytes.init();
    if (info.legal_comments.external.len() > 0) {
        if (options.legal_comments == .Linked) {
            const link = formatSidecarLink(options.public_path, file.dest_path.slice(), ".LEGAL.txt");
            comments.appendSlice("/*! For license information please see ");
            comments.appendSlice(link.slice()); comments.appendSlice(" */");
        }
        let legal_dest = OwnedBytes.fromSlice(file.dest_path.slice());
        legal_dest.appendSlice(".LEGAL.txt");
        others.files.append(OutputFile{
            src_path: OwnedBytes.fromSlice(file.src_path.slice()), dest_path: move legal_dest,
            loader: .File, output_kind: .Asset, size: info.legal_comments.external.len(),
            bytes: OwnedBytes.fromSlice(info.legal_comments.external.slice()),
        });
    }
    const hashed_len = code.len();
    appendLines(&code, comments.slice());

    if (options.source_map != .None) {
        const debug_id: u64 = if (options.source_map_debug_id && is_js) std.hash.Wyhash.hash(0, code.slice()[0..hashed_len]) else 0;
        let map_json = OwnedBytes.init();
        if (gen_fn := source_map_fn) {
            if (!gen_fn(dest_path_ctx, offset, printed, &info, debug_id, &map_json)) return error.SourceMapError;
        }
        const syntax: CommentSyntax = if (is_css) .Css else .Js;
        if (debug_id != 0 || options.source_map != .External) endLine(&code);
        if (options.source_map == .Linked) {
            const link = formatSidecarLink(options.public_path, file.dest_path.slice(), ".map");
            if (syntax == .Css) { code.appendSlice("/*# sourceMappingURL="); code.appendSlice(link.slice()); code.appendSlice(" */\n"); }
            else { code.appendSlice("//# sourceMappingURL="); code.appendSlice(link.slice()); code.push('\n'); }
        }
        if (options.source_map == .Linked || options.source_map == .External) {
            let map_dest = OwnedBytes.fromSlice(file.dest_path.slice());
            map_dest.appendSlice(".map");
            others.files.append(OutputFile{
                src_path: OwnedBytes.fromSlice(file.src_path.slice()), dest_path: move map_dest,
                loader: .Json, output_kind: .Sourcemap, size: map_json.len(), bytes: move map_json,
            });
        }
    }
    file.size = code.len();
    addToMetafile(options, file, &info, printed.len, others)?;
    file.bytes.~init();
    file.bytes = move code;
}

fn addToMetafile(
    options: BundleOptions, file: *const OutputFile, info: *const FileInfo, bytes_in_output: usize, others: *OtherOutputs,
)!NoBundleError {
    if (!options.metafile) return;
    let input_path = OwnedBytes.fromSlice(file.src_path.slice());
    if (options.metafile_output_dir == null && options.cwd.len > 0) {
        const src = file.src_path.slice();
        if (std.mem.startsWith(u8, src, options.cwd) && src.len > options.cwd.len) {
            const start = if (src[options.cwd.len] == '/') options.cwd.len + 1 else options.cwd.len;
            input_path.~init(); input_path = OwnedBytes.fromSlice(src[start..]);
        }
    }
    others.metafile_entries.append(MetafileOutputEntry{
        dest_path: OwnedBytes.fromSlice(file.dest_path.slice()), input_path: move input_path,
        output_bytes: file.size, input_bytes: info.input_bytes, bytes_in_output: bytes_in_output,
    });
}
