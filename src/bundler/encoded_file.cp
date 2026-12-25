// Source: bun-v1.5.0 src/bundler/encoded_file.rs | Eco: decouple
//! The loaders that do not look into a file: `base64`, `dataurl`, `binary`, `empty` and `copy`.
import input_source_map from "./input_source_map.cp";

pub const OwnedBytes = input_source_map.OwnedBytes;
pub const FROM_BASE64: []const u8 = "Uint8Array.fromBase64";
pub const MIME_OTHER: []const u8 = "application/octet-stream";
pub const MIME_TEXT: []const u8 = "text/plain";
pub err EncodedFileError { ParserError }

pub enum ByteOrderMark: u8 { Kept = 0, Converted = 1 }
pub enum Format: u8 { Esm = 0, Cjs = 1, Iife = 2, InternalBakeDev = 3 }
pub enum Target: u8 { Browser = 0, Bun = 1, Node = 2, fn isBun(): bool { return _ == .Bun; } }
pub enum Loader: u8 {
    Base64 = 0, Dataurl = 1, Binary = 2, Empty = 3, Copy = 4, Other = 5,
    fn readsRawBytes(): bool { return _ == .Base64 || _ == .Dataurl || _ == .Binary || _ == .Copy; }
}
pub enum ExprKind: u8 { Object = 0, Undefined = 1, String = 2 }

pub struct BundleOptions { output_format: Format = .Esm, target: Target = .Browser, is_standalone_html: bool = false }
pub struct SourceInput { path_text: []const u8 = "", ignored_suffix: []const u8 = "", contents: []const u8 = "" }

pub struct BundledAst {
    expr_kind: ExprKind = .Undefined, expr_text: OwnedBytes, url_for_css: OwnedBytes,
    helper_call: []const u8 = "", standalone_css_url: bool = false,
    static fn init(): BundledAst { return BundledAst{ expr_kind: .Undefined, expr_text: OwnedBytes.init(), url_for_css: OwnedBytes.init() }; }
    ~init() { _.expr_text.~init(); _.url_for_css.~init(); }
}

pub const MimeLookupFn = *const fn (*!?, []const u8) ([]const u8)?;
pub const EncodeDataUrlFn = *const fn (*!?, []const u8, []const u8, *OwnedBytes) void;
pub const AddErrorFn = *const fn (*!?, []const u8) void;
pub const LazyAstFn = *const fn (*!?, ExprKind, []const u8, []const u8) bool;
pub const AddUrlForCssFn = *const fn (*!?, *BundledAst) void;

pub struct EncodeHooks {
    ctx: *!? = null, mime_by_ext_fn: MimeLookupFn? = null, mime_sniff_fn: MimeLookupFn? = null,
    encode_data_url_fn: EncodeDataUrlFn? = null,
}
pub struct AstHooks {
    ctx: *!? = null, encode: EncodeHooks = EncodeHooks{},
    add_error_fn: AddErrorFn? = null, lazy_ast_fn: LazyAstFn? = null, add_url_for_css_fn: AddUrlForCssFn? = null,
}

pub fn byteOrderMark(loader: Loader): ByteOrderMark { return if (loader.readsRawBytes()) .Kept else .Converted; }

fn extWithoutLeadingDot(path: []const u8): []const u8 {
    const ext = std.fs.path.extension(path);
    return if (ext.len > 0 && ext[0] == '.') ext[1..] else ext;
}

fn isBinaryDataByte(byte: u8): bool {
    return switch (byte) { 0x00..=0x08, 0x0B, 0x0E..=0x1A, 0x1C..=0x1F => true, else => false };
}

pub fn guessMimeType(path: []const u8, contents: []const u8, hooks: EncodeHooks): OwnedBytes {
    let mime: ([]const u8)? = null;
    if (by_ext := hooks.mime_by_ext_fn) { mime = by_ext(hooks.ctx, extWithoutLeadingDot(path)); }
    if (mime == null) { if (sniff := hooks.mime_sniff_fn) { mime = sniff(hooks.ctx, contents); } }
    let resolved: []const u8 = MIME_TEXT;
    if (m := mime) {
        resolved = m;
    } else {
        const limit = @min(contents.len, @as(usize, 512));
        let has_bin = false;
        for (b of contents[0..limit]) { if (isBinaryDataByte(b)) { has_bin = true; break; } }
        resolved = if (has_bin) MIME_OTHER else MIME_TEXT;
    }
    let out = OwnedBytes.fromSlice(resolved);
    // The default of a data URL is US-ASCII.
    if (std.mem.startsWith(u8, resolved, "text/") && std.mem.indexOfScalar(u8, resolved, ';') == null) {
        out.appendSlice(";charset=utf-8");
    }
    return move out;
}

fn encodeBase64Into(out: *OwnedBytes, contents: []const u8) {
    out.reserve(std.base64.standard.Encoder.calcSize(contents.len));
    let chunk: [1024]u8 = undefined;
    let i: usize = 0;
    while (i < contents.len) {
        const take = @min(contents.len - i, @as(usize, 768));
        out.appendSlice(std.base64.standard.Encoder.encode(chunk[0..], contents[i..i + take]));
        i += take;
    }
}

pub fn encode(loader: Loader, path: []const u8, contents: []const u8, hooks: EncodeHooks): OwnedBytes {
    let out = OwnedBytes.init();
    if (loader == .Dataurl) {
        let mime = guessMimeType(path, contents, hooks);
        if (enc_fn := hooks.encode_data_url_fn) {
            enc_fn(hooks.ctx, mime.slice(), contents, *out);
        } else {
            out.appendSlice("data:"); out.appendSlice(mime.slice()); out.appendSlice(";base64,");
            encodeBase64Into(*out, contents);
        }
    } else {
        encodeBase64Into(*out, contents);
    }
    return move out;
}

/// What a data URL keeps of the ignored suffix: a query would become a part of the data.
pub fn fragment(ignored_suffix: []const u8): []const u8 {
    if (at := std.mem.indexOfScalar(u8, ignored_suffix, '#')) { return ignored_suffix[at..]; }
    return "";
}

pub fn getAst(options: BundleOptions, source: SourceInput, loader: Loader, hooks: AstHooks): BundledAst!EncodedFileError {
    const is_dev_server = options.output_format == .InternalBakeDev;
    let ast = BundledAst.init();
    if (loader == .Empty) {
        ast.expr_kind = .Object; ast.url_for_css.appendSlice("data:,");
    } else if (loader == .Copy && is_dev_server) {
        if (err_fn := hooks.add_error_fn) { err_fn(hooks.ctx, "The development server does not support the \"copy\" loader"); }
        return error.ParserError;
    } else if (loader == .Copy) {
        ast.expr_kind = .Undefined;
    } else if (loader == .Dataurl) {
        let url = encode(loader, source.path_text, source.contents, hooks.encode);
        ast.expr_kind = .String;
        ast.expr_text.appendSlice(url.slice()); ast.expr_text.appendSlice(fragment(source.ignored_suffix));
        // The CSS printer adds the fragment itself.
        ast.url_for_css.appendSlice(url.slice());
    } else {
        let mime = if (loader == .Binary) OwnedBytes.fromSlice(MIME_OTHER)
            else guessMimeType(source.path_text, source.contents, hooks.encode);
        let b64 = encode(loader, source.path_text, source.contents, hooks.encode);
        ast.expr_kind = .String; ast.expr_text.appendSlice(b64.slice());
        ast.url_for_css.appendSlice("data:"); ast.url_for_css.appendSlice(mime.slice());
        ast.url_for_css.appendSlice(";base64,"); ast.url_for_css.appendSlice(b64.slice());
    }
    // Elsewhere the method can be missing, and `generate_code_for_lazy_export` calls `__toBinary`.
    ast.helper_call = if (loader == .Binary && (options.target.isBun() || is_dev_server)) FROM_BASE64 else "";
    if (lazy_fn := hooks.lazy_ast_fn) {
        if (!lazy_fn(hooks.ctx, ast.expr_kind, ast.expr_text.slice(), ast.helper_call)) return error.ParserError;
    }
    if (loader == .Copy && options.is_standalone_html) {
        ast.standalone_css_url = true;
        if (add_url := hooks.add_url_for_css_fn) { add_url(hooks.ctx, *ast); }
    }
    return move ast;
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8) {
    out.push('"');
    for (b of raw) {
        switch (b) {
            '"' => out.appendSlice("\\\""), '\\' => out.appendSlice("\\\\"),
            '\n' => out.appendSlice("\\n"), '\r' => out.appendSlice("\\r"), '\t' => out.appendSlice("\\t"),
            else => out.push(b),
        }
    }
    out.push('"');
}

/// The output of `--no-bundle`.
pub fn transform(loader: Loader, target: Target, path: []const u8, contents: []const u8, hooks: EncodeHooks): OwnedBytes {
    if (loader == .Empty) return OwnedBytes.init();
    let encoded = encode(loader, path, contents, hooks);
    let out = OwnedBytes.init();
    if (loader == .Binary && target.isBun()) {
        out.appendSlice("export default "); out.appendSlice(FROM_BASE64); out.push('(');
        appendJsonQuoted(*out, encoded.slice()); out.appendSlice(");\n");
    } else if (loader == .Binary) {
        out.appendSlice("export default ((base64) => {\n  if (Uint8Array.fromBase64) return Uint8Array.fromBase64(base64);\n");
        out.appendSlice("  var text = atob(base64), bytes = new Uint8Array(text.length);\n");
        out.appendSlice("  for (var i = 0; i < text.length; i++) bytes[i] = text.charCodeAt(i);\n  return bytes;\n})(");
        appendJsonQuoted(*out, encoded.slice()); out.appendSlice(");\n");
    } else {
        out.appendSlice("export default "); appendJsonQuoted(*out, encoded.slice()); out.appendSlice(";\n");
    }
    return move out;
}
