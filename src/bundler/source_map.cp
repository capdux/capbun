// Source: bun-v1.5.0 src/bundler/source_map.rs | Eco: decouple
//! Joins the mappings of each printed file into the source map of an output file.

import ism from "./input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;
pub type InputSourceMap = ism.InputSourceMap;

pub struct LineColumnOffset { lines: i32 = 0, columns: i32 = 0 }
pub struct SourceMapShift { before_column: i32 = 0, after_column: i32 = 0 }
pub struct SourceIndexEntry { source_index: u32 = 0, sources_pos: i32 = 0 }
pub struct CssMapping { generated_offset: usize = 0, original_line: u32 = 0, original_column: u32 = 0 }
pub enum CommentSyntax: u8 { Js = 0, Css = 1 }

pub enum SourceMapOption: u8 {
    None = 0, Linked = 1, Inline = 2, External = 3,
    fn hasExternalFiles(): bool { return _ == .Linked || _ == .External; }
}

pub struct LineColumnOffsetOptional {
    has_value: bool = false, value: LineColumnOffset = LineColumnOffset{},
    static fn some(offset: LineColumnOffset): LineColumnOffsetOptional { return LineColumnOffsetOptional{ has_value: true, value: offset }; }
    fn reset(*_) { _.value = LineColumnOffset{ lines: 0, columns: 0 }; }
    fn advance(*_, code: []const u8) {
        if (!_.has_value) return;
        for (b of code) { if (b == '\n') { _.value.lines += 1; _.value.columns = 0; } else { _.value.columns += 1; } }
    }
}

pub struct SourceMapState {
    generated_line: i32 = 0, generated_column: i32 = 0, source_index: i32 = 0,
    original_line: i32 = 0, original_column: i32 = 0, original_name: i32 = 0,
}

pub struct ChunkNames { first_name_offset: usize = 0, last_index: i32 = 0, count: i32 = 0, quoted: []const u8 = "" }

pub struct SourceMapChunk {
    buffer: OwnedBytes, names: ChunkNames? = null, end_state: SourceMapState = SourceMapState{}, final_generated_column: i32 = 0,
    static fn init(): SourceMapChunk { return SourceMapChunk{ buffer: OwnedBytes.init() }; }
    ~init() { _.buffer.~init(); }
}

/// Owned assembled source map pieces with optional split for post-hoc line shifts.
pub struct SourceMapPieces {
    prefix: OwnedBytes, mappings: OwnedBytes, suffix: OwnedBytes,
    contents_offset: usize = 0, omitted_contents: OwnedList<u32>,
    static fn init(): SourceMapPieces {
        return SourceMapPieces{
            prefix: OwnedBytes.init(), mappings: OwnedBytes.init(), suffix: OwnedBytes.init(),
            omitted_contents: OwnedList<u32>.init(),
        };
    }
    fn finalize(shifts: []const SourceMapShift): OwnedBytes {
        let out = OwnedBytes.init();
        out.reserve(_.prefix.len() + _.mappings.len() + _.suffix.len());
        out.appendSlice(_.prefix.slice());
        * = shifts.len;
        out.appendSlice(_.mappings.slice());
        out.appendSlice(_.suffix.slice());
        return move out;
    }
    ~init() { _.prefix.~init(); _.mappings.~init(); _.suffix.~init(); _.omitted_contents.~init(); }
}

pub struct CompileResultForSourceMap {
    generated_offset: LineColumnOffset = LineColumnOffset{}, chunk_index: usize? = null, source_index: u32 = 0,
}

pub struct DataForSourceMap {
    path_text: []const u8 = "", path_pretty: []const u8 = "", is_file: bool = true,
    quoted_contents: ([]const u8)? = null, input_source_map: (*const InputSourceMap)? = null,
}

pub type DataForSourceMapFn = *const fn (*!?, u32) DataForSourceMap;

pub struct SourceMapOptions {
    chunk_abs_dir: []const u8 = "", sources_are_urls: bool = false, debug_id: u64? = null,
    can_have_shifts: bool = false, omit_contents: bool = false,
    fn sourceForFile(abs_path: []const u8): OwnedBytes {
        let rel = portableRelativePath(_.chunk_abs_dir, abs_path);
        if (!_.sources_are_urls) {
            return move rel;
        } else {
            let out = OwnedBytes.init();
            appendPercentEncodedUrl(*out, rel.slice());
            return move out;
        }
    }
}

const VLQ_BASE64: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

pub fn encodeVlq(value: i32, out: *OwnedBytes) {
    let vlq: u32 = if (value < 0) ((@as(u32, @intCast(-value)) << 1) | 1) else (@as(u32, @intCast(value)) << 1);
    while (true) {
        let digit = vlq & 31;
        vlq >>= 5;
        if (vlq != 0) digit |= 32;
        out.push(VLQ_BASE64[digit]);
        if (vlq == 0) break;
    }
}

fn decodeVlq(data: []const u8, pos: *usize): i32? {
    let result: u32 = 0;
    let shift: u5 = 0;
    while (pos.* < data.len) {
        const b = data[pos.*];
        pos.* += 1;
        if (digit_val := std.mem.indexOfScalar(u8, VLQ_BASE64, b)) {
            const d = @as(u32, @intCast(digit_val));
            result |= (d & 31) << shift;
            if ((d & 32) == 0) {
                const mag = @as(i32, @intCast(result >> 1));
                return if ((result & 1) != 0) -mag else mag;
            }
            if (shift <= 25) shift += 5;
        } else return null;
    }
    return null;
}

fn appendNullMapping(out: *OwnedBytes, prev: SourceMapState, start: SourceMapState) {
    let lines = start.generated_line;
    if (lines > 0) {
        while (lines > 0) : (lines -= 1) { out.push(';'); }
        encodeVlq(start.generated_column, out);
    } else {
        if (out.len() > 0 && out.slice()[out.len() - 1] != ';' && out.slice()[out.len() - 1] != '"') out.push(',');
        encodeVlq(start.generated_column - prev.generated_column, out);
    }
}

fn appendSourceMapChunk(out: *OwnedBytes, prev: SourceMapState, start: SourceMapState, head: []const u8) {
    if (head.len == 0) return;
    let lines = start.generated_line;
    if (lines > 0) {
        while (lines > 0) : (lines -= 1) { out.push(';'); }
    } else if (out.len() > 0 && out.slice()[out.len() - 1] != ';' && out.slice()[out.len() - 1] != '"') {
        out.push(',');
    }
    if (head[0] == ';') { out.appendSlice(head); return; }
    let pos: usize = 0;
    const gen_col = decodeVlq(head, *pos) ?? 0;
    const src_idx = decodeVlq(head, *pos) ?? 0;
    const orig_line = decodeVlq(head, *pos) ?? 0;
    const orig_col = decodeVlq(head, *pos) ?? 0;
    const col_delta = if (start.generated_line == 0) (start.generated_column + gen_col) - prev.generated_column else start.generated_column + gen_col;
    encodeVlq(col_delta, out);
    encodeVlq((start.source_index + src_idx) - prev.source_index, out);
    encodeVlq(orig_line - prev.original_line, out);
    encodeVlq(orig_col - prev.original_column, out);
    out.appendSlice(head[pos..]);
}

pub fn formatDebugId(id: u64, out: *OwnedBytes) {
    const hex = "0123456789ABCDEF";
    let shift: u6 = 60;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        if (i == 8 || i == 12) out.push('-');
        out.push(hex[@as(usize, @intCast((id >> shift) & 0xF))]);
        if (shift >= 4) shift -= 4;
    }
    out.appendSlice("-4000-8000-000000000000");
}

fn appendJsonQuoted(out: *OwnedBytes, text: []const u8) { out.push('"'); escapeContents(text, out); out.push('"'); }

fn portableRelativePath(base: []const u8, abs_path: []const u8): OwnedBytes {
    let out = OwnedBytes.init();
    let rel = abs_path;
    if (base.len > 0 && abs_path.len >= base.len && std.mem.eql(u8, abs_path[0..base.len], base)) {
        rel = abs_path[base.len..];
        if (rel.len > 0 && (rel[0] == '/' || rel[0] == '\\')) rel = rel[1..];
    }
    for (b of rel) { out.push(if (b == '\\') '/' else b); }
    return move out;
}

fn appendPercentEncodedUrl(out: *OwnedBytes, path: []const u8) {
    const hex = "0123456789ABCDEF";
    for (b of path) {
        if (b == ' ' || b == '%' || b == '#' || b == '?') {
            out.push('%'); out.push(hex[b >> 4]); out.push(hex[b & 0xF]);
        } else out.push(b);
    }
}

pub struct CompileResultsForSourceMap {
    results: OwnedList<CompileResultForSourceMap>, chunks: OwnedList<SourceMapChunk>,
    static fn init(): CompileResultsForSourceMap {
        return CompileResultsForSourceMap{
            results: OwnedList<CompileResultForSourceMap>.init(), chunks: OwnedList<SourceMapChunk>.init(),
        };
    }

    /// Records that `code` starts at `prev_offset`, and moves `prev_offset` past it.
    fn push(*_, prev_offset: *LineColumnOffsetOptional, code: []const u8, chunk_opt: SourceMapChunk?, source_index: u32) {
        if (!prev_offset.has_value) return;
        const generated_offset = prev_offset.value;
        const cur = _.results.slice();
        const follows_mapping = cur.len > 0 && cur[cur.len - 1].chunk_index != null;
        if (chunk_opt != null || (follows_mapping && code.len > 0)) {
            let chunk_idx: usize? = null;
            if (chunk := chunk_opt) { chunk_idx = _.chunks.len(); _.chunks.append(move chunk); }
            _.results.append(CompileResultForSourceMap{
                generated_offset: generated_offset, chunk_index: chunk_idx, source_index: source_index,
            });
            prev_offset.reset();
        }
        if (chunk_opt == null) prev_offset.advance(code);
    }

    fn generateSourceMap(data_ctx: *!?, data_fn: DataForSourceMapFn, options: SourceMapOptions): SourceMapPieces {
        let index_map = OwnedList<SourceIndexEntry>.init();
        let files = OwnedList<u32>.init();
        let sources_buf = OwnedBytes.init();
        let source_count: i32 = 0;

        for (result of _.results.slice()) {
            if (result.chunk_index == null) continue;
            let found = false;
            for (entry of index_map.slice()) { if (entry.source_index == result.source_index) { found = true; break; } }
            if (found) continue;
            index_map.append(SourceIndexEntry{ source_index: result.source_index, sources_pos: source_count });
            files.append(result.source_index);
            const data = data_fn(data_ctx, result.source_index);
            if (input_map := data.input_source_map) {
                for (src of input_map.sources.slice()) {
                    if (source_count > 0) sources_buf.appendSlice(", ");
                    if (src.location_kind == .File) {
                        const rel = options.sourceForFile(src.location.slice());
                        appendJsonQuoted(*sources_buf, rel.slice());
                    } else appendJsonQuoted(*sources_buf, src.location.slice());
                    source_count += 1;
                }
            } else {
                if (source_count > 0) sources_buf.appendSlice(", ");
                if (data.is_file) {
                    const rel = options.sourceForFile(data.path_text);
                    appendJsonQuoted(*sources_buf, rel.slice());
                } else appendJsonQuoted(*sources_buf, data.path_pretty);
                source_count += 1;
            }
        }

        let out = OwnedBytes.init();
        out.appendSlice("{\n  \"version\": 3,\n  \"sources\": [");
        out.appendSlice(sources_buf.slice());
        out.appendSlice("],\n  \"sourcesContent\": [");
        let pieces = SourceMapPieces.init();
        pieces.contents_offset = out.len();
        if (options.omit_contents) {
            for (f of files.slice()) { pieces.omitted_contents.append(f); }
        } else pushContents(*out, files.slice(), data_ctx, data_fn);
        out.appendSlice("\n  ],\n  \"mappings\": \"");

        const mappings_start = out.len();
        let prev_end_state = SourceMapState{};
        let prev_column_offset: i32 = 0;
        let prev_original_name: i32 = 0;
        let total_names: i32 = 0;
        const chunks = _.chunks.slice();
        for (result of _.results.slice()) {
            let sources_index: i32 = 0;
            for (entry of index_map.slice()) { if (entry.source_index == result.source_index) { sources_index = entry.sources_pos; break; } }
            let start_state = SourceMapState{
                source_index: sources_index, generated_line: result.generated_offset.lines, generated_column: result.generated_offset.columns,
            };
            if (start_state.generated_line == 0) start_state.generated_column += prev_column_offset;
            if (chunk_idx := result.chunk_index) {
                const chunk = chunks[chunk_idx];
                const mappings = chunk.buffer.slice();
                const before_name = if (n := chunk.names) n.first_name_offset else mappings.len;
                const clamped = @min(before_name, mappings.len);
                appendSourceMapChunk(*out, prev_end_state, start_state, mappings[0..clamped]);
                if (names := chunk.names) {
                    if (clamped < mappings.len) {
                        encodeVlq(total_names - prev_original_name, *out);
                        out.appendSlice(mappings[clamped + 1..]);
                        prev_original_name = total_names + names.last_index;
                        total_names += names.count;
                    }
                }
                prev_end_state = chunk.end_state;
                prev_end_state.source_index += start_state.source_index;
                prev_column_offset = chunk.final_generated_column;
                if (prev_end_state.generated_line == 0) {
                    prev_end_state.generated_column += start_state.generated_column;
                    prev_column_offset += start_state.generated_column;
                }
            } else {
                appendNullMapping(*out, prev_end_state, start_state);
                prev_end_state.generated_column = start_state.generated_column;
                prev_column_offset = start_state.generated_column;
            }
        }
        const mappings_end = out.len();

        if (id := options.debug_id) { out.appendSlice("\",\n  \"debugId\": \""); formatDebugId(id, *out); }
        out.appendSlice("\",\n  \"names\": [");
        let name_i: usize = 0;
        for (result of _.results.slice()) {
            if (chunk_idx := result.chunk_index) {
                if (names := chunks[chunk_idx].names) {
                    if (name_i != 0) out.appendSlice(", ");
                    out.appendSlice(names.quoted);
                    name_i += 1;
                }
            }
        }
        out.appendSlice("]\n}");

        if (options.can_have_shifts) {
            const full = out.slice();
            pieces.prefix = OwnedBytes.fromSlice(full[0..mappings_start]);
            pieces.mappings = OwnedBytes.fromSlice(full[mappings_start..mappings_end]);
            pieces.suffix = OwnedBytes.fromSlice(full[mappings_end..]);
        } else pieces.prefix = move out;
        return move pieces;
    }

    ~init() { for (*c of _.chunks.sliceMut()) { c.~init(); } _.chunks.~init(); _.results.~init(); }
}

/// For a JSON string. Code has an escape every few bytes, too close for a search and a copy each.
pub fn escapeContents(text_in: []const u8, out: *OwnedBytes) {
    const EACH: u64 = 0x0101_0101_0101_0101;
    const HIGH: u64 = 0x8080_8080_8080_8080;
    const SPACE: u64 = 0x2020_2020_2020_2020;
    let text = text_in;
    while (text.len > 0) {
        while (text.len >= 8) {
            const bytes = std.mem.readInt(u64, text[0..8], .little);
            const eq_quote = (bytes ^ (EACH * '"')) -% EACH;
            const eq_slash = (bytes ^ (EACH * '\\')) -% EACH;
            const below_space = bytes -% SPACE;
            // A borrow can only set wrong bits after the first right one.
            const special = (bytes | below_space | eq_quote | eq_slash) & HIGH;
            if (special != 0) {
                const plain = @as(usize, @ctz(special)) / 8;
                out.appendSlice(text[0..plain]);
                text = text[plain..];
                break;
            }
            out.appendSlice(text[0..8]);
            text = text[8..];
        }
        if (text.len == 0) break;
        const b = text[0];
        if (b == '\n') { out.appendSlice("\\n"); text = text[1..]; continue; }
        if (b == '\r') { out.appendSlice("\\r"); text = text[1..]; continue; }
        if (b == '\t') { out.appendSlice("\\t"); text = text[1..]; continue; }
        if (b == '"' || b == '\\') { out.push('\\'); out.push(b); text = text[1..]; continue; }
        if (b < 0x20) {
            const hex = "0123456789abcdef";
            out.appendSlice("\\u00"); out.push(hex[b >> 4]); out.push(hex[b & 0xF]);
            text = text[1..];
            continue;
        }
        out.push(b);
        text = text[1..];
    }
}

fn pushContents(out: *OwnedBytes, files: []const u32, data_ctx: *!?, data_fn: DataForSourceMapFn) {
    let first = true;
    for (source_index of files) {
        const data = data_fn(data_ctx, source_index);
        if (map := data.input_source_map) {
            for (src of map.sources.slice()) {
                out.appendSlice(if (first) "\n    " else ",\n    ");
                first = false;
                out.appendSlice(if (src.has_quoted_contents) src.quoted_contents.slice() else "null");
            }
        } else {
            out.appendSlice(if (first) "\n    " else ",\n    ");
            first = false;
            if (quoted := data.quoted_contents) out.appendSlice(quoted) else out.appendSlice("null");
        }
    }
}

pub fn cssSourceMapChunk(code: []const u8, mappings: []const CssMapping): SourceMapChunk? {
    if (mappings.len == 0) return null;
    let chunk = SourceMapChunk.init();
    let prev_line: i32 = 0; let prev_col: i32 = 0;
    let prev_orig_line: i32 = 0; let prev_orig_col: i32 = 0;
    let prev_offset: usize = 0; let gen_line: i32 = 0; let gen_col: i32 = 0;
    let wrote_any = false;
    for (m of mappings) {
        if (m.generated_offset >= code.len) continue;
        while (prev_offset < m.generated_offset) : (prev_offset += 1) {
            if (code[prev_offset] == '\n') { gen_line += 1; gen_col = 0; } else { gen_col += 1; }
        }
        if (gen_line > prev_line) {
            while (prev_line < gen_line) : (prev_line += 1) { chunk.buffer.push(';'); }
            prev_col = 0;
        } else if (wrote_any) chunk.buffer.push(',');
        encodeVlq(gen_col - prev_col, *chunk.buffer);
        encodeVlq(0, *chunk.buffer);
        const ol = @as(i32, @intCast(m.original_line));
        const oc = @as(i32, @intCast(m.original_column));
        encodeVlq(ol - prev_orig_line, *chunk.buffer);
        encodeVlq(oc - prev_orig_col, *chunk.buffer);
        prev_col = gen_col; prev_orig_line = ol; prev_orig_col = oc;
        wrote_any = true;
    }
    if (!wrote_any) return null;
    chunk.end_state = SourceMapState{ generated_line: gen_line, generated_column: gen_col, original_line: prev_orig_line, original_column: prev_orig_col };
    chunk.final_generated_column = gen_col;
    return move chunk;
}

/// How an output file refers to a file that is named after it, such as its source map.
pub struct SidecarLink {
    url_buf: OwnedBytes,
    static fn init(public_path: []const u8, final_rel_path: []const u8): SidecarLink {
        if (public_path.len == 0) return SidecarLink.fromParts("", std.fs.path.basename(final_rel_path));
        let path = final_rel_path;
        if (public_path[public_path.len - 1] == '/' && path.len > 0 && path[0] == '/') path = path[1..];
        return SidecarLink.fromParts(public_path, path);
    }
    /// `prefix` is a URL already.
    static fn fromParts(prefix: []const u8, path: []const u8): SidecarLink {
        let out = OwnedBytes.fromSlice(prefix);
        appendPercentEncodedUrl(*out, path);
        return SidecarLink{ url_buf: move out };
    }
    /// Without the extension of the other file.
    fn url(): []const u8 { return _.url_buf.slice(); }
    ~init() { _.url_buf.~init(); }
}

pub fn base64EncodeAppend(out: *OwnedBytes, input: []const u8) {
    let i: usize = 0;
    while (i + 3 <= input.len) : (i += 3) {
        const n = (@as(u32, input[i]) << 16) | (@as(u32, input[i + 1]) << 8) | @as(u32, input[i + 2]);
        out.push(VLQ_BASE64[(n >> 18) & 63]); out.push(VLQ_BASE64[(n >> 12) & 63]);
        out.push(VLQ_BASE64[(n >> 6) & 63]); out.push(VLQ_BASE64[n & 63]);
    }
    const rem = input.len - i;
    if (rem == 1) {
        const n = @as(u32, input[i]) << 16;
        out.push(VLQ_BASE64[(n >> 18) & 63]); out.push(VLQ_BASE64[(n >> 12) & 63]); out.push('='); out.push('=');
    } else if (rem == 2) {
        const n = (@as(u32, input[i]) << 16) | (@as(u32, input[i + 1]) << 8);
        out.push(VLQ_BASE64[(n >> 18) & 63]); out.push(VLQ_BASE64[(n >> 12) & 63]); out.push(VLQ_BASE64[(n >> 6) & 63]); out.push('=');
    }
}

/// Appends the comments that lead from an output file to `source_map`. Returns the contents of the
/// `.map` file, if there is one.
pub fn linkSourceMap(
    code: *OwnedBytes, move source_map: OwnedBytes, option: SourceMapOption,
    link: SidecarLink, debug_id: u64?, syntax: CommentSyntax,
): OwnedBytes? {
    let before = OwnedBytes.init();
    let inlined: []const u8 = "";
    let after: []const u8 = "";
    // This comment must go before the sourceMappingURL comment
    if (id := debug_id) { before.appendSlice("\n//# debugId="); formatDebugId(id, *before); before.push('\n'); }
    if (option == .Linked || option == .Inline) {
        before.appendSlice(if (syntax == .Js) "//" else "/*");
        before.appendSlice("# sourceMappingURL=");
        if (option == .Linked) { before.appendSlice(link.url()); before.appendSlice(".map"); }
        else { before.appendSlice("data:application/json;base64,"); inlined = source_map.slice(); }
        after = if (syntax == .Js) "\n" else " */\n";
    }
    code.reserve(before.len() + ((inlined.len + 2) / 3) * 4 + after.len);
    code.appendSlice(before.slice());
    base64EncodeAppend(code, inlined);
    code.appendSlice(after);
    if (option.hasExternalFiles()) return move source_map;
    return null;
}

pub struct ChunkOutput {
    isolated_hash: u64 = 0, source_map: SourceMapPieces, external_legal_comments: []const u8 = "",
    static fn init(isolated_hash: u64): ChunkOutput { return ChunkOutput{ isolated_hash: isolated_hash, source_map: SourceMapPieces.init() }; }
    fn debugId(enable_debug_id: bool, is_javascript: bool): u64? { return if (enable_debug_id && is_javascript) _.isolated_hash else null; }

    /// Completes what `finishCode` returned for a chunk that goes straight to disk.
    fn sourceMapWithContents(source_map: []const u8, data_ctx: *!?, data_fn: DataForSourceMapFn): OwnedBytes {
        const split_at = @min(_.source_map.contents_offset, source_map.len);
        let out = OwnedBytes.init();
        out.appendSlice(source_map[0..split_at]);
        pushContents(*out, _.source_map.omitted_contents.slice(), data_ctx, data_fn);
        out.appendSlice(source_map[split_at..]);
        return move out;
    }

    /// Ends `code` with the comments that link to other files. Returns the contents of the `.map`
    /// file, if there is one.
    fn finishCode(
        *_, code: *OwnedBytes, shifts: []const SourceMapShift, option: SourceMapOption,
        enable_debug_id: bool, is_javascript: bool, link: SidecarLink,
    ): OwnedBytes? {
        if (_.external_legal_comments.len > 0) code.appendSlice(_.external_legal_comments);
        if (option == .None) return null;
        const finalized = _.source_map.finalize(shifts);
        const syntax: CommentSyntax = if (is_javascript) .Js else .Css;
        return linkSourceMap(code, move finalized, option, link, _.debugId(enable_debug_id, is_javascript), syntax);
    }

    ~init() { _.source_map.~init(); }
}
