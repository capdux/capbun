// Source: bun-v1.5.0 src/bundler/linker_context/MetafileBuilder.rs | Eco: decouple
import bun from "bun";

const StringJoiner = bun.StringJoiner;
const Chunk = bun.bundle_v2.Chunk;
const Index = bun.bundle_v2.Index;
const LinkerContext = bun.bundle_v2.LinkerContext;

type string = []const u8;
type StringList = std.array_list.Managed(string);

pub struct InputFileInfo {
    path: []const u8,
    bytes_in_output: u64,
    import_count: u32,
    is_node_modules: bool,
    format: []const u8,

    static fn lessThan(ctx: void, a: InputFileInfo, b: InputFileInfo): bool {
        * = ctx;
        return a.bytes_in_output > b.bytes_in_output;
    }
}

pub struct ModuleSize {
    path: []const u8,
    bytes: u64,

    static fn lessThan(ctx: void, a: ModuleSize, b: ModuleSize): bool {
        * = ctx;
        return a.bytes > b.bytes;
    }
}

pub struct ImportedByInfo {
    path: []const u8,
    count: usize,

    static fn lessThan(ctx: void, a: ImportedByInfo, b: ImportedByInfo): bool {
        * = ctx;
        return a.count > b.count;
    }
}

pub struct PathOnly {
    path: []const u8,

    static fn lessThan(ctx: void, a: PathOnly, b: PathOnly): bool {
        * = ctx;
        return std.mem.lessThan(u8, a.path, b.path);
    }
}


pub struct DeinitGuard<T> {
    ptr: *T!,
    ~init() {
        _.ptr.deinit();
    }
}

pub struct ErrDeinitGuard<T> {
    ptr: *T!,
    disarmed: bool = false,
    fn disarm(*_) {
        _.disarmed = true;
    }
    ~init() {
        if (!_.disarmed) {
            _.ptr.deinit();
        }
    }
}

pub struct DeinitWithAllocGuard<T> {
    ptr: *T!,
    allocator: std.mem.Allocator,
    ~init() {
        _.ptr.deinit(_.allocator);
    }
}

struct EmptySortCtx {}

fn sortInputFileInfoByBytes(_: EmptySortCtx, a: InputFileInfo, b: InputFileInfo): bool {
    return a.bytes_in_output > b.bytes_in_output;
}

fn sortModuleSizeByBytes(_: EmptySortCtx, a: ModuleSize, b: ModuleSize): bool {
    return a.bytes > b.bytes;
}

fn sortImportedByCount(_: EmptySortCtx, a: ImportedByInfo, b: ImportedByInfo): bool {
    return a.count > b.count;
}

fn sortPathOnlyLex(_: EmptySortCtx, a: PathOnly, b: PathOnly): bool {
    return std.mem.lessThan(u8, a.path, b.path);
}

struct ImportedByGuard {
    map: *bun.StringHashMap(StringList)!,
    ~init() {
        let it = _.map.valueIterator();
        while (list := it.next()) {
            list.deinit();
        }
        _.map.deinit();
    }
}

struct WithAttr {
    key: []const u8,
    value: []const u8,
}

fn isJsIdentChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
}

fn skipWsAndComments(src: []const u8, start: usize): usize {
    let i = start;
    while (i < src.len) {
        const c = src[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < src.len) {
            if (src[i + 1] == '/') {
                i += 2;
                while (i < src.len && src[i] != '\n') : (i += 1) {}
                continue;
            }
            if (src[i + 1] == '*') {
                i += 2;
                while (i + 1 < src.len && !(src[i] == '*' && src[i + 1] == '/')) : (i += 1) {}
                if (i + 1 < src.len) i += 2;
                continue;
            }
        }
        break;
    }
    return i;
}

struct ParsedJsStr {
    text: []const u8,
    end: usize,
}

fn parseJsStringLit(allocator: std.mem.Allocator, src: []const u8, pos: usize): ParsedJsStr? {
    if (pos >= src.len) return null;
    const quote = src[pos];
    if (quote != '"' && quote != '\'') return null;
    let i = pos + 1;
    let has_escape = false;
    while (i < src.len) {
        const c = src[i];
        if (c == '\\') {
            has_escape = true;
            i += 2;
            continue;
        }
        if (c == quote) {
            if (!has_escape) {
                return ParsedJsStr{ text: src[pos + 1 .. i], end: i + 1 };
            }
            let out = std.array_list.Managed(u8).init(allocator);
            let j = pos + 1;
            while (j < i) {
                if (src[j] == '\\' && j + 1 < i) {
                    j += 1;
                    const esc = src[j];
                    j += 1;
                    if (esc == 'n') {
                        out.append('\n') catch return null;
                    } else if (esc == 'r') {
                        out.append('\r') catch return null;
                    } else if (esc == 't') {
                        out.append('\t') catch return null;
                    } else if (esc == 'b') {
                        out.append(0x08) catch return null;
                    } else if (esc == 'f') {
                        out.append(0x0c) catch return null;
                    } else if (esc == '0') {
                        out.append(0) catch return null;
                    } else if (esc == 'u' && j < i && src[j] == '{') {
                        j += 1;
                        const hex_start = j;
                        while (j < i && src[j] != '}') : (j += 1) {}
                        const cp = std.fmt.parseInt(u21, src[hex_start..j], 16) catch return null;
                        if (j < i && src[j] == '}') j += 1;
                        let ubuf: [4]u8 = undefined;
                        const ulen = std.unicode.utf8Encode(cp, &ubuf) catch return null;
                        out.appendSlice(ubuf[0..ulen]) catch return null;
                    } else if (esc == 'u' && j + 4 <= i) {
                        const cp = std.fmt.parseInt(u21, src[j .. j + 4], 16) catch return null;
                        j += 4;
                        let ubuf: [4]u8 = undefined;
                        const ulen = std.unicode.utf8Encode(cp, &ubuf) catch return null;
                        out.appendSlice(ubuf[0..ulen]) catch return null;
                    } else if (esc == 'x' && j + 2 <= i) {
                        const cp = std.fmt.parseInt(u21, src[j .. j + 2], 16) catch return null;
                        j += 2;
                        let ubuf: [4]u8 = undefined;
                        const ulen = std.unicode.utf8Encode(cp, &ubuf) catch return null;
                        out.appendSlice(ubuf[0..ulen]) catch return null;
                    } else {
                        out.append(esc) catch return null;
                    }
                } else {
                    out.append(src[j]) catch return null;
                    j += 1;
                }
            }
            return ParsedJsStr{ text: out.items, end: i + 1 };
        }
        i += 1;
    }
    return null;
}

fn parseAttrObject(allocator: std.mem.Allocator, src: []const u8, start: usize): ([]const WithAttr)? {
    if (start >= src.len || src[start] != '{') return null;
    let i = start + 1;
    let attrs = std.array_list.Managed(WithAttr).init(allocator);
    while (true) {
        i = skipWsAndComments(src, i);
        if (i >= src.len) return null;
        if (src[i] == '}') return attrs.items;

        let key: []const u8 = "";
        if (src[i] == '"' || src[i] == '\'') {
            const parsed_k = parseJsStringLit(allocator, src, i) ?? return null;
            key = parsed_k.text;
            i = parsed_k.end;
        } else {
            const kstart = i;
            while (i < src.len && isJsIdentChar(src[i])) : (i += 1) {}
            if (i == kstart) return null;
            key = src[kstart..i];
        }

        i = skipWsAndComments(src, i);
        if (i >= src.len || src[i] != ':') return null;
        i = skipWsAndComments(src, i + 1);
        const parsed_v = parseJsStringLit(allocator, src, i) ?? return null;
        i = parsed_v.end;

        attrs.append(WithAttr{ key: key, value: parsed_v.text }) catch return null;

        i = skipWsAndComments(src, i);
        if (i < src.len && src[i] == ',') {
            i += 1;
            continue;
        }
        if (i < src.len && src[i] == '}') return attrs.items;
        return null;
    }
}

fn skipJsValue(src: []const u8, start: usize): usize {
    let i = start;
    let depth: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '"' || c == '\'' || c == '`') {
            const q = c;
            i += 1;
            while (i < src.len) {
                if (src[i] == '\\') {
                    i += 2;
                    continue;
                }
                if (src[i] == q) {
                    i += 1;
                    break;
                }
                i += 1;
            }
            continue;
        }
        if (c == '{' || c == '[' || c == '(') {
            depth += 1;
            i += 1;
            continue;
        }
        if (c == '}' || c == ']' || c == ')') {
            if (depth == 0) return i;
            depth -= 1;
            i += 1;
            continue;
        }
        if (c == ',' && depth == 0) return i;
        i += 1;
    }
    return i;
}

fn extractWrittenImportAttributes(allocator: std.mem.Allocator, contents: []const u8, range: bun.logger.Range): []const WithAttr {
    let empty: [0]WithAttr = undefined;
    if (range.loc.start < 0 || range.len <= 0) return empty[0..0];
    const end_pos: usize = @intCast(range.loc.start + range.len);
    if (end_pos >= contents.len) return empty[0..0];

    let i = skipWsAndComments(contents, end_pos);
    if (i >= contents.len) return empty[0..0];

    // Static import/export: `... "spec" with { ... }` or `assert { ... }`
    if (i + 4 <= contents.len && std.mem.eql(u8, contents[i .. i + 4], "with") &&
        (i + 4 == contents.len || !isJsIdentChar(contents[i + 4])))
    {
        i = skipWsAndComments(contents, i + 4);
        if (i < contents.len && contents[i] == '{') {
            if (attrs := parseAttrObject(allocator, contents, i)) return attrs;
        }
        return empty[0..0];
    }
    if (i + 6 <= contents.len && std.mem.eql(u8, contents[i .. i + 6], "assert") &&
        (i + 6 == contents.len || !isJsIdentChar(contents[i + 6])))
    {
        i = skipWsAndComments(contents, i + 6);
        if (i < contents.len && contents[i] == '{') {
            if (attrs := parseAttrObject(allocator, contents, i)) return attrs;
        }
        return empty[0..0];
    }

    // Dynamic import: `import("spec", { with: { ... } })`
    if (contents[i] == ',') {
        i = skipWsAndComments(contents, i + 1);
        if (i < contents.len && contents[i] == '{') {
            i += 1;
            while (true) {
                i = skipWsAndComments(contents, i);
                if (i >= contents.len || contents[i] == '}') break;

                let key: []const u8 = "";
                if (contents[i] == '"' || contents[i] == '\'') {
                    const pk = parseJsStringLit(allocator, contents, i) ?? break;
                    key = pk.text;
                    i = pk.end;
                } else {
                    const kstart = i;
                    while (i < contents.len && isJsIdentChar(contents[i])) : (i += 1) {}
                    if (i == kstart) break;
                    key = contents[kstart..i];
                }

                i = skipWsAndComments(contents, i);
                if (i >= contents.len || contents[i] != ':') break;
                i = skipWsAndComments(contents, i + 1);

                if ((std.mem.eql(u8, key, "with") || std.mem.eql(u8, key, "assert")) &&
                    i < contents.len && contents[i] == '{')
                {
                    if (attrs := parseAttrObject(allocator, contents, i)) return attrs;
                    break;
                }

                i = skipJsValue(contents, i);
                if (i < contents.len && contents[i] == ',') {
                    i += 1;
                    continue;
                }
                break;
            }
        }
    }

    return empty[0..0];
}

fn writeWith(buf: *std.array_list.Managed(u8), attrs: []const WithAttr, loader: bun.options.Loader?): !void {
    if (attrs.len > 0) {
        buf.appendSlice(",\n          \"with\": { ")?;
        const w = buf.writer();
        let idx: usize = 0;
        for (attr of attrs) {
            if (idx > 0) buf.appendSlice(", ")?;
            idx += 1;
            w.print("{f}: {f}", .{
                bun.fmt.formatJSONStringUTF8(attr.key, .{}),
                bun.fmt.formatJSONStringUTF8(attr.value, .{}),
            })?;
        }
        buf.appendSlice(" }")?;
        return;
    }
    if (ld := loader) {
        const with_type: ([]const u8)? = switch (ld) {
            .json => "json",
            .toml => "toml",
            .text => "text",
            else => null,
        };
        if (wt := with_type) {
            buf.appendSlice(",\n          \"with\": { \"type\": \"")?;
            buf.appendSlice(wt)?;
            buf.appendSlice("\" }")?;
        }
    }
}

fn inputDisplayPath(c: *const LinkerContext, source: *const bun.logger.Source, dup_paths: (*const bun.StringHashMap(void))?): []const u8 {
    let pretty = source.path.pretty;
    if (idx := std.mem.lastIndexOf(u8, pretty, " with { type: '")) {
        const after_prefix = pretty[idx + 15 ..];
        if (end_rel := std.mem.indexOf(u8, after_prefix, "' }")) {
            const tail = after_prefix[end_rel + 3 ..];
            if (tail.len == 0 || tail[0] == '?' || tail[0] == '#') {
                let is_dup = false;
                if (dp := dup_paths) {
                    is_dup = dp.contains(source.path.text);
                } else {
                    const sources = c.parse_graph.input_files.items(.source);
                    let count: usize = 0;
                    for (s of sources) {
                        if (std.mem.eql(u8, s.path.text, source.path.text)) {
                            count += 1;
                            if (count > 1) {
                                is_dup = true;
                                break;
                            }
                        }
                    }
                }
                if (!is_dup) {
                    pretty = if (tail.len == 0)
                        pretty[0..idx]
                    else
                        std.fmt.allocPrint(c.allocator(), "{s}{s}", .{ pretty[0..idx], tail }) catch pretty[0..idx];
                }
            }
        }
    }
    if (c.options.abs_paths_metafile && source.path.isFile()) {
        const text = source.path.text;
        const base = std.fs.path.basename(text);
        if (base.len > 0) {
            if (idx := std.mem.lastIndexOf(u8, pretty, base)) {
                const ending = pretty[idx + base.len ..];
                if (ending.len > 0) {
                    return std.fmt.allocPrint(c.allocator(), "{s}{s}", .{ text, ending }) catch text;
                }
            }
        }
        return text;
    }
    return pretty;
}

fn outputDisplayPath(allocator: std.mem.Allocator, c: *const LinkerContext, rel_path: []const u8): ![]const u8 {
    if (!c.options.abs_paths_metafile || rel_path.len == 0 || std.fs.path.isAbsolute(rel_path)) {
        return rel_path;
    }
    const clean_rel = if (bun.strings.hasPrefixComptime(rel_path, "./")) rel_path[2..] else rel_path;
    const outdir = c.resolver.opts.output_dir;
    if (outdir.len > 0) {
        if (std.fs.path.isAbsolute(outdir)) {
            return std.fs.path.resolve(allocator, &[outdir, clean_rel]);
        }
        return std.fs.path.resolve(allocator, &[c.resolver.fs.top_level_dir, outdir, clean_rel]);
    }
    return std.fs.path.resolve(allocator, &[c.resolver.fs.top_level_dir, clean_rel]);
}

/// Generates the JSON fragment for a single output chunk.
/// Runs after the chunk's output is emitted: "bytes" is only known then.
pub fn generateChunkJson(
    allocator: std.mem.Allocator,
    c: *const LinkerContext,
    chunk: *const Chunk,
    chunks: []const Chunk,
): ![]const u8 {
    let json = std.array_list.Managed(u8).init(allocator);
    let _guard_json = ErrDeinitGuard<std.array_list.Managed(u8)>{ ptr: &json };

    const writer = json.writer();
    const sources = c.parse_graph.input_files.items(.source);

    // Start chunk entry: "path/to/output.js": {
    writeJSONString(writer, outputDisplayPath(allocator, c, chunk.final_rel_path)?)?;
    writer.writeAll(": {")?;

    writer.print("\n      \"bytes\": {d}", .{chunk.final_output_size})?;

    // Write inputs for this output (bytesInOutput is pre-computed during chunk generation)
    writer.writeAll(",\n      \"inputs\": {")?;
    let first_chunk_input = true;
    let chunk_iter = chunk.files_with_parts_in_chunk.iterator();
    let css_single_input_bytes: usize = 0;
    if (chunk.content == .css && chunk.files_with_parts_in_chunk.count() == 1 && chunk.final_output_size > 0) {
        css_single_input_bytes = chunk.final_output_size - 1;
    }
    while (entry := chunk_iter.next()) {
        const file_source_index = entry.key_ptr.*;
        const bytes_in_output = if (css_single_input_bytes > 0) css_single_input_bytes else entry.value_ptr.*;
        if (file_source_index >= sources.len) continue;
        if (file_source_index == Index.runtime.get()) continue;

        const file_source = &sources[file_source_index];
        if (file_source.path.text.len == 0) continue;
        const file_path = inputDisplayPath(c, file_source, null);
        if (file_path.len == 0) continue;

        if (!first_chunk_input) {
            writer.writeAll(",")?;
        }
        first_chunk_input = false;

        writer.writeAll("\n        ")?;
        writeJSONString(writer, file_path)?;
        writer.print(": {{\n          \"bytesInOutput\": {d}\n        }}", .{bytes_in_output})?;
    }
    writer.writeAll("\n      }")?;

    // Write cross-chunk imports
    writer.writeAll(",\n      \"imports\": [")?;
    let first_chunk_import = true;
    for (cross_import of chunk.cross_chunk_imports.slice()) {
        // Bounds check to prevent OOB access from corrupted data
        if (cross_import.chunk_index >= chunks.len) continue;

        if (!first_chunk_import) {
            writer.writeAll(",")?;
        }
        first_chunk_import = false;

        const imported_chunk = &chunks[cross_import.chunk_index];
        writer.writeAll("\n        {\n          \"path\": ")?;
        writeJSONString(writer, outputDisplayPath(allocator, c, imported_chunk.final_rel_path)?)?;
        writer.writeAll(",\n          \"kind\": ")?;
        writeJSONString(writer, cross_import.import_kind.label())?;
        writer.writeAll("\n        }")?;
    }
    writer.writeAll("\n      ]")?;

    // Write exports && entry point if applicable
    // Use sorted_and_filtered_export_aliases for deterministic output && to exclude internal exports
    writer.writeAll(",\n      \"exports\": [")?;
    if (chunk.entry_point.is_entry_point) {
        const entry_source_index = chunk.entry_point.source_index;
        // Use sources.len as the authoritative bounds check
        if (entry_source_index < sources.len) {
            const sorted_exports = c.graph.meta.items(.sorted_and_filtered_export_aliases)[entry_source_index];
            let first_export = true;
            for (alias of sorted_exports) {
                if (!first_export) {
                    writer.writeAll(",")?;
                }
                first_export = false;
                writer.writeAll("\n        ")?;
                writeJSONString(writer, alias)?;
            }
            if (!first_export) {
                writer.writeAll("\n      ")?;
            }
        }
    }
    writer.writeAll("]")?;

    // Write entry point path
    if (chunk.entry_point.is_entry_point) {
        const entry_source_index = chunk.entry_point.source_index;
        if (entry_source_index < sources.len) {
            const entry_source = &sources[entry_source_index];
            const entry_display = inputDisplayPath(c, entry_source, null);
            if (entry_source.path.text.len > 0 && entry_display.len > 0) {
                writer.writeAll(",\n      \"entryPoint\": ")?;
                writeJSONString(writer, entry_display)?;
            }
        }
    }

    // Write cssBundle if this JS chunk has associated CSS
    if (chunk.content == .javascript) {
        const css_chunks = chunk.content.javascript.css_chunks;
        if (css_chunks.len > 0) {
            // Get the first CSS chunk path
            const css_chunk_index = css_chunks[0];
            if (css_chunk_index < chunks.len) {
                const css_chunk = &chunks[css_chunk_index];
                if (css_chunk.final_rel_path.len > 0) {
                    writer.writeAll(",\n      \"cssBundle\": ")?;
                    writeJSONString(writer, outputDisplayPath(allocator, c, css_chunk.final_rel_path)?)?;
                }
            }
        }
    }

    writer.writeAll("\n    }")?;

    _guard_json.disarm();
    return json.toOwnedSlice();
}

fn visitMetafileInputs(
    si: u32,
    sources_len: usize,
    seen_sources: *const std.DynamicBitSet,
    visited: *std.DynamicBitSet,
    emitted: *std.DynamicBitSet,
    import_records_list: anytype,
    ordered_sources: *std.array_list.Managed(u32),
): !void {
    if (si >= sources_len || si == Index.runtime.get() || visited.isSet(si)) return;
    visited.set(si);

    if (si < import_records_list.len) {
        const import_records = import_records_list[si];
        for (record of import_records.slice()) {
            if (record.kind == .internal) continue;
            if (!record.source_index.isValid() || record.source_index.isRuntime()) continue;
            const target = record.source_index.get();
            if (target < sources_len) {
                visitMetafileInputs(target, sources_len, seen_sources, visited, emitted, import_records_list, ordered_sources)?;
            }
        }
    }

    if (seen_sources.isSet(si) && !emitted.isSet(si)) {
        emitted.set(si);
        ordered_sources.append(si)?;
    }
}

/// Assembles the final metafile JSON from pre-built chunk fragments.
/// Called after all chunks have been generated in parallel.
/// Chunk references (unique_keys) are resolved to their final output paths.
/// The caller is responsible for freeing the returned slice.
pub fn generate(
    allocator: std.mem.Allocator,
    c: *LinkerContext,
    chunks: []Chunk,
): ![]const u8 {
    // Use StringJoiner so we can use breakOutputIntoPieces to resolve chunk references
    let j = StringJoiner{
        allocator: allocator,
    };
    let _guard_j = ErrDeinitGuard<StringJoiner>{ ptr: &j };

    j.pushStatic("{\n  \"inputs\": {");

    // Collect all input files that are reachable
    let first_input = true;
    const sources = c.parse_graph.input_files.items(.source);
    const loaders = c.parse_graph.input_files.items(.loader);
    const import_records_list = c.parse_graph.ast.items(.import_records);

    // Iterate through all files in chunks to collect unique source indices
    let seen_sources = std.DynamicBitSet.initEmpty(allocator, sources.len)?;
    const _guard_seen_sources = DeinitGuard<std.DynamicBitSet>{ ptr: &seen_sources };

    // Mark all files that appear in chunks
    for (*chunk of chunks) {
        let iter = chunk.files_with_parts_in_chunk.iterator();
        while (entry := iter.next()) {
            const source_index = entry.key_ptr.*;
            if (source_index < sources.len) {
                seen_sources.set(source_index);
            }
        }
    }
    // ...and live files that contribute no code to any chunk (every part tree-shaken),
    // as well as disabled modules (e.g. package.json "browser": { "ws": false }).
    for (si_item of c.graph.reachable_files) {
        const si = si_item.get();
        if (si < sources.len && si != 0 && (c.graph.files_live.isSet(si) || sources[si].path.is_disabled || bun.strings.eqlComptime(sources[si].path.namespace, "(disabled)"))) {
            seen_sources.set(si);
        }
    }
    // ...and copied/emitted asset sources referenced by additional_output_files.
    if (!c.options.compile_to_standalone_html) {
        for (*output_file of c.parse_graph.additional_output_files.items) {
            if (output_file.dest_path.len == 0) continue;
            if (si_idx := output_file.source_index.unwrap()) {
                const si = si_idx.get();
                if (si < sources.len && si != Index.runtime.get()) {
                    seen_sources.set(si);
                }
            }
        }
    }

    // A split `import()` / `require()` record names its target's chunk
    // (`computeCrossChunkDependencies`); "entryPoint" adds the input.
    let entry_of_chunk = std.StringHashMap(u32).init(allocator);
    defer entry_of_chunk.deinit();
    for (chunk of chunks) {
        if (chunk.entry_point.is_entry_point && chunk.unique_key.len > 0) {
            entry_of_chunk.put(chunk.unique_key, chunk.entry_point.source_index)?;
        }
    }

    // Order inputs: entry points first, then DFS post-order evaluation order, then any remaining.
    let ordered_sources = std.array_list.Managed(u32).init(allocator);
    defer ordered_sources.deinit();
    let emitted = std.DynamicBitSet.initEmpty(allocator, sources.len)?;
    defer emitted.deinit();
    let visited = std.DynamicBitSet.initEmpty(allocator, sources.len)?;
    defer visited.deinit();

    const entry_source_indices = c.graph.entry_points.items(.source_index);
    for (si of entry_source_indices) {
        if (si < sources.len && si != Index.runtime.get() && seen_sources.isSet(si) && !emitted.isSet(si)) {
            emitted.set(si);
            ordered_sources.append(si)?;
        }
    }
    for (si of entry_source_indices) {
        if (si < sources.len && si != Index.runtime.get()) {
            visitMetafileInputs(si, sources.len, &seen_sources, &visited, &emitted, import_records_list, &ordered_sources)?;
        }
    }
    let rem_index: u32 = 0;
    while (rem_index < sources.len) : (rem_index += 1) {
        if (seen_sources.isSet(rem_index) && rem_index != Index.runtime.get() && !emitted.isSet(rem_index)) {
            emitted.set(rem_index);
            ordered_sources.append(rem_index)?;
        }
    }

    // Group inputs by emitted path so shared server/HTML files appear once with merged imports
    let path_to_group = std.StringHashMap(usize).init(allocator);
    defer path_to_group.deinit();
    let group_heads = std.array_list.Managed(u32).init(allocator);
    defer group_heads.deinit();
    let group_tails = std.array_list.Managed(u32).init(allocator);
    defer group_tails.deinit();
    const no_next: u32 = std.math.maxInt(u32);
    let next_same_path = allocator.alloc(u32, sources.len)?;
    defer allocator.free(next_same_path);
    @memset(next_same_path, no_next);

    let seen_path_texts = bun.StringHashMap(void).init(allocator);
    defer seen_path_texts.deinit();
    let dup_paths = bun.StringHashMap(void).init(allocator);
    defer dup_paths.deinit();
    for (source_index of ordered_sources.items) {
        if (source_index == Index.runtime.get()) continue;
        const stext = sources[source_index].path.text;
        if (stext.len == 0) continue;
        const sgop = seen_path_texts.getOrPut(stext)?;
        if (sgop.found_existing) {
            dup_paths.put(stext, {})?;
        }
    }

    for (source_index of ordered_sources.items) {
        if (source_index == Index.runtime.get()) continue;
        const source = &sources[source_index];
        if (source.path.text.len == 0) continue;
        const path = inputDisplayPath(c, source, &dup_paths);
        if (path.len == 0) continue;

        const gop = path_to_group.getOrPut(path)?;
        if (!gop.found_existing) {
            gop.value_ptr.* = group_heads.items.len;
            group_heads.append(source_index)?;
            group_tails.append(source_index)?;
        } else {
            const g = gop.value_ptr.*;
            next_same_path[group_tails.items[g]] = source_index;
            group_tails.items[g] = source_index;
        }
    }

    let disabled_inputs = std.array_list.Managed([]const u8).init(allocator);
    defer disabled_inputs.deinit();
    let seen_disabled = std.StringHashMap(void).init(allocator);
    defer seen_disabled.deinit();

    // Write inputs
    for (source_index of group_heads.items) {
        const source = &sources[source_index];
        const path = inputDisplayPath(c, source, &dup_paths);

        if (!first_input) {
            j.pushStatic(",");
        }
        first_input = false;

        j.pushStatic("\n    ");
        j.push(std.fmt.allocPrint(allocator, "{f}", .{bun.fmt.formatJSONStringUTF8(path, .{})})?, allocator);
        j.push(std.fmt.allocPrint(allocator, ": {{\n      \"bytes\": {d}", .{source.contents.len})?, allocator);

        // Write imports (merged across all grouped source indices with the same path)
        j.pushStatic(",\n      \"imports\": [");
        let written_imports = std.array_list.Managed([]const u8).init(allocator);
        defer written_imports.deinit();
        let cur_si: u32 = source_index;
        while (cur_si != no_next) : (cur_si = next_same_path[cur_si]) {
            if (cur_si < import_records_list.len) {
                const cur_contents = sources[cur_si].contents;
                const import_records = import_records_list[cur_si];
                const written_before = written_imports.items.len;
                for (record of import_records.slice()) {
                    if (record.kind == .internal) continue;

                    const is_disabled_ns = record.path.is_disabled && record.path.namespace.len > 0;
                    const imp_path = if (record.source_index.isValid() &&
                        !record.source_index.isRuntime() &&
                        record.source_index.get() < sources.len &&
                        inputDisplayPath(c, &sources[record.source_index.get()], &dup_paths).len > 0)
                        inputDisplayPath(c, &sources[record.source_index.get()], &dup_paths)
                    else if (is_disabled_ns)
                        if (bun.strings.eqlComptime(record.path.namespace, "(disabled)") || bun.strings.eqlComptime(record.path.namespace, "file"))
                            std.fmt.allocPrint(allocator, "(disabled):{s}", .{record.path.text})?
                        else
                            std.fmt.allocPrint(allocator, "({s}):{s}", .{ record.path.namespace, record.path.text })?
                    else
                        record.path.text;

                    if (is_disabled_ns && !record.source_index.isValid()) {
                        const dgop = seen_disabled.getOrPut(imp_path)?;
                        if (!dgop.found_existing) {
                            disabled_inputs.append(imp_path)?;
                        }
                    }

                    let imp_buf = std.array_list.Managed(u8).init(allocator);
                    let _guard_imp = ErrDeinitGuard<std.array_list.Managed(u8)>{ ptr: &imp_buf };

                    imp_buf.appendSlice("\n        {\n          \"path\": ")?;
                    imp_buf.writer().print("{f}", .{bun.fmt.formatJSONStringUTF8(imp_path, .{})})?;
                    imp_buf.appendSlice(",\n          \"kind\": \"")?;
                    let is_html_manifest = false;
                    if (record.source_index.isValid()) {
                        const target_idx = record.source_index.get();
                        for (si of c.parse_graph.html_imports.server_source_indices.slice()) {
                            if (si == target_idx) {
                                is_html_manifest = true;
                                break;
                            }
                        }
                    }
                    imp_buf.appendSlice(if (is_html_manifest) "html_manifest" else record.kind.label())?;
                    imp_buf.appendSlice("\"")?;

                    // Add "original" field if different from path
                    if (record.original_path.len > 0 && !std.mem.eql(u8, record.original_path, imp_path)) {
                        imp_buf.appendSlice(",\n          \"original\": ")?;
                        imp_buf.writer().print("{f}", .{bun.fmt.formatJSONStringUTF8(record.original_path, .{})})?;
                    }

                    if (record.flags.imports_chunk) {
                        if (entry_point := entry_of_chunk.get(record.path.text)) {
                            if (entry_point < sources.len && inputDisplayPath(c, &sources[entry_point], &dup_paths).len > 0) {
                                imp_buf.appendSlice(",\n          \"entryPoint\": ")?;
                                imp_buf.writer().print("{f}", .{bun.fmt.formatJSONStringUTF8(inputDisplayPath(c, &sources[entry_point], &dup_paths), .{})})?;
                            }
                        }
                    }

                    // Add "external": true for external imports
                    if (record.flags.is_external_without_side_effects || !record.source_index.isValid()) {
                        imp_buf.appendSlice(",\n          \"external\": true")?;
                    }

                    // Add "with" for written import attributes, or fallback to resolved data loader
                    const target_loader: bun.options.Loader? = if (record.source_index.isValid() && record.source_index.get() < loaders.len)
                        loaders[record.source_index.get()]
                    else
                        null;
                    const written_attrs = extractWrittenImportAttributes(allocator, cur_contents, record.range);
                    writeWith(&imp_buf, written_attrs, target_loader)?;

                    imp_buf.appendSlice("\n        }")?;

                    let is_dup_cross = false;
                    for (prev of written_imports.items[0..written_before]) {
                        if (std.mem.eql(u8, prev, imp_buf.items)) {
                            is_dup_cross = true;
                            break;
                        }
                    }
                    if (!is_dup_cross) {
                        _guard_imp.disarm();
                        written_imports.append(imp_buf.toOwnedSlice()?)?;
                    } else {
                        imp_buf.deinit();
                        _guard_imp.disarm();
                    }
                }
            }
        }
        let wi: usize = 0;
        for (imp_json of written_imports.items) {
            if (wi > 0) j.pushStatic(",");
            wi += 1;
            j.push(imp_json, allocator);
        }
        j.pushStatic("\n      ]");

        // Write format based on exports_kind (esm vs cjs detection)
        const loader = loaders[source_index];
        const format: ([]const u8)? = switch (loader) {
            .js, .jsx, .ts, .tsx => blk: {
                const exports_kind = c.graph.ast.items(.exports_kind);
                if (source_index < exports_kind.len) {
                    break :blk switch (exports_kind[source_index]) {
                        .cjs, .esm_with_dynamic_fallback_from_cjs => "cjs",
                        .esm, .esm_with_dynamic_fallback => "esm",
                        .none => null, // Unknown format, don't emit
                    };
                }
                break :blk null;
            },
            .json => "json",
            .css => "css",
            else => if (loader.isCSS()) "css" else null,
        };
        if (fmt := format) {
            j.pushStatic(",\n      \"format\": \"");
            j.pushStatic(fmt);
            j.pushStatic("\"");
        }

        j.pushStatic("\n    }");
    }

    for (dpath of disabled_inputs.items) {
        if (!first_input) {
            j.pushStatic(",");
        }
        first_input = false;
        j.pushStatic("\n    ");
        j.push(std.fmt.allocPrint(allocator, "{f}", .{bun.fmt.formatJSONStringUTF8(dpath, .{})})?, allocator);
        j.pushStatic(": {\n      \"bytes\": 0,\n      \"imports\": []\n    }");
    }

    j.pushStatic("\n  },\n  \"outputs\": {");

    // Write outputs
    let seen_output_paths = bun.StringHashMap(void).init(allocator);
    defer seen_output_paths.deinit();

    let first_output = true;
    let chunk_i: usize = 0;
    while (chunk_i < chunks.len) : (chunk_i += 1) {
        const chunk = &chunks[chunk_i];
        if (chunk.final_rel_path.len == 0) continue;

        seen_output_paths.put(chunk.final_rel_path, {})?;

        if (!first_output) {
            j.pushStatic(",");
        }
        first_output = false;

        j.pushStatic("\n    ");
        j.push(generateChunkJson(allocator, c, chunk, chunks)?, allocator);
    }

    if (!c.options.compile_to_standalone_html) {
        const additional_output_files = c.parse_graph.additional_output_files.items;
        let is_entry_source = std.DynamicBitSet.initEmpty(allocator, sources.len)?;
        defer is_entry_source.deinit();
        for (si of entry_source_indices) {
            if (si < sources.len) {
                is_entry_source.set(si);
            }
        }

        for (*output_file of additional_output_files) {
            if (output_file.dest_path.len == 0) continue;
            const gop = seen_output_paths.getOrPut(output_file.dest_path)?;
            if (gop.found_existing) continue;

            if (!first_output) {
                j.pushStatic(",");
            }
            first_output = false;

            j.pushStatic("\n    ");
            j.push(std.fmt.allocPrint(allocator, "{f}", .{bun.fmt.formatJSONStringUTF8(outputDisplayPath(allocator, c, output_file.dest_path)?, .{})})?, allocator);
            j.push(std.fmt.allocPrint(allocator, ": {{\n      \"bytes\": {d},\n      \"inputs\": {{", .{output_file.size})?, allocator);

            let input_pretty: []const u8 = "";
            let is_entry = false;
            if (si_idx := output_file.source_index.unwrap()) {
                const si = si_idx.get();
                if (si < sources.len && inputDisplayPath(c, &sources[si], &dup_paths).len > 0) {
                    input_pretty = inputDisplayPath(c, &sources[si], &dup_paths);
                    is_entry = is_entry_source.isSet(si);
                    j.pushStatic("\n        ");
                    j.push(std.fmt.allocPrint(allocator, "{f}", .{bun.fmt.formatJSONStringUTF8(input_pretty, .{})})?, allocator);
                    j.push(std.fmt.allocPrint(allocator, ": {{\n          \"bytesInOutput\": {d}\n        }}\n      ", .{output_file.size})?, allocator);
                }
            }

            j.pushStatic("},\n      \"imports\": [],\n      \"exports\": []");
            if (is_entry && input_pretty.len > 0) {
                j.pushStatic(",\n      \"entryPoint\": ");
                j.push(std.fmt.allocPrint(allocator, "{f}", .{bun.fmt.formatJSONStringUTF8(input_pretty, .{})})?, allocator);
            }
            j.pushStatic("\n    }");
        }
    }

    j.pushStatic("\n  }\n}\n");

    // If no chunks, there are no chunk references to resolve, so just return the joined string
    if (chunks.len == 0) {
        _guard_j.disarm();
        return j.done(allocator);
    }

    // Break output into pieces && resolve chunk references to JSON-escaped final paths
    let intermediate = c.breakOutputIntoPieces(allocator, &j, @as(u32, @intCast(chunks.len)))?;
    switch (intermediate) {
        .empty => {
            _guard_j.disarm();
            return "";
        },
        .joiner joiner => {
            let j_out = joiner;
            _guard_j.disarm();
            return j_out.done(allocator);
        },
        .pieces pieces => {
            let out = std.array_list.Managed(u8).init(allocator);
            errdefer out.deinit();
            const writer = out.writer();
            const entry_point_chunks_for_scb = c.graph.files.items(.entry_point_chunk_index);
            const additional_files = c.parse_graph.input_files.items(.additional_files);

            for (piece of pieces.slice()) {
                writer.writeAll(piece.data())?;
                switch (piece.query.kind) {
                    .chunk => {
                        const file_path = outputDisplayPath(allocator, c, chunks[piece.query.index].final_rel_path)?;
                        if (std.fs.path.isAbsolute(file_path)) {
                            writeJSONStringContent(writer, file_path)?;
                        } else {
                            const norm = bun.bundle_v2.cheapPrefixNormalizer("", file_path);
                            writeJSONStringContent(writer, norm[0])?;
                            writeJSONStringContent(writer, norm[1])?;
                        }
                    },
                    .scb => {
                        const file_path = outputDisplayPath(allocator, c, chunks[entry_point_chunks_for_scb[piece.query.index]].final_rel_path)?;
                        if (std.fs.path.isAbsolute(file_path)) {
                            writeJSONStringContent(writer, file_path)?;
                        } else {
                            const norm = bun.bundle_v2.cheapPrefixNormalizer("", file_path);
                            writeJSONStringContent(writer, norm[0])?;
                            writeJSONStringContent(writer, norm[1])?;
                        }
                    },
                    .asset => {
                        const files = additional_files[piece.query.index];
                        if (files.len > 0) {
                            const output_file = files.last().?.output_file;
                            const file_path = outputDisplayPath(allocator, c, c.parse_graph.additional_output_files.items[output_file].dest_path)?;
                            if (std.fs.path.isAbsolute(file_path)) {
                                writeJSONStringContent(writer, file_path)?;
                            } else {
                                const norm = bun.bundle_v2.cheapPrefixNormalizer("", file_path);
                                writeJSONStringContent(writer, norm[0])?;
                                writeJSONStringContent(writer, norm[1])?;
                            }
                        }
                    },
                    .none, .chunk_id, .module_source, .html_import => {},
                }
            }

            _guard_j.disarm();
            return out.toOwnedSlice();
        },
    }
}

fn writeJSONStringContent(writer: anytype, str: []const u8)! {
    let i: usize = 0;
    while (i < str.len) {
        const b = str[i];
        if (b < 0x80) {
            writer.print("{f}", .{bun.fmt.formatJSONStringUTF8(str[i .. i + 1], .{ .quote = false })})?;
            i += 1;
            continue;
        }
        const width = bun.strings.wtf8ByteSequenceLengthWithInvalid(b);
        const clamped_width = @min(@as(usize, width), str.len - i);
        const is_valid = width > 1 && clamped_width == width;
        let buf4: [4]u8 = [0, 0, 0, 0];
        if (is_valid) {
            let k: usize = 0;
            while (k < clamped_width) : (k += 1) {
                buf4[k] = str[i + k];
            }
        }
        const decoded: i32 = if (is_valid)
            bun.strings.decodeWTF8RuneT(&buf4, width, i32, 0)
        else
            0;
        if (decoded == 0) {
            writer.writeAll("\\uFFFD")?;
            let advance: usize = 1;
            while (advance < clamped_width && (str[i + advance] & 0xC0) == 0x80) {
                advance += 1;
            }
            i += advance;
            continue;
        }
        writer.print("{f}", .{bun.fmt.formatJSONStringUTF8(str[i .. i + clamped_width], .{ .quote = false })})?;
        i += clamped_width;
    }
}

fn writeJSONString(writer: anytype, str: []const u8)! {
    writer.writeAll("\"")?;
    writeJSONStringContent(writer, str)?;
    writer.writeAll("\"")?;
}

/// The target of an `inputs[..].imports[..]` edge and whether the edge is external.
/// A split `import()` / `require()` has the output chunk in "path" and `"external": true`;
/// its "entryPoint" is the bundled input it loads, so it is reported as that input.
const ImportTargetResult = struct {
    path: std.json.Value?,
    is_external: bool,
};

fn importTarget(imp: std.json.ObjectMap): ImportTargetResult {
    if (entry_point := imp.get("entryPoint")) {
        return { path: entry_point, is_external: false };
    }
    let is_ext = false;
    if (ext := imp.get("external")) {
        is_ext = ext == .@"bool" && ext.bool;
    }
    return { path: imp.get("path"), is_external: is_ext };
}

/// Generates a markdown visualization of the module graph from metafile JSON.
/// This is a post-processing step that parses the JSON && produces LLM-friendly output.
/// Designed to help diagnose bundle bloat, dependency chains, && entry point analysis.
/// The caller is responsible for freeing the returned slice.
pub fn generateMarkdown(allocator: std.mem.Allocator, metafile_json: []const u8): ![]const u8 {
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, metafile_json, .{}) catch return error.InvalidJSON;
    const _guard_parsed = DeinitGuard<std.json.Parsed(std.json.Value)>{ ptr: &parsed };

    const root = parsed.value;
    if (root != .object) return error.InvalidJSON;

    let md = std.array_list.Managed(u8).init(allocator);
    let _guard_md = ErrDeinitGuard<std.array_list.Managed(u8)>{ ptr: &md };
    const writer = md.writer();

    // Get inputs && outputs
    const inputs = root.object.get("inputs") ?? return error.InvalidJSON;
    const outputs = root.object.get("outputs") ?? return error.InvalidJSON;

    if (inputs != .object || outputs != .object) return error.InvalidJSON;

    // Header
    writer.writeAll("# Bundle Analysis Report\n\n")?;
    writer.writeAll("This report helps identify bundle size issues, dependency bloat, && optimization opportunities.\n\n")?;

    // Table of Contents for easy navigation
    writer.writeAll("## Table of Contents\n\n")?;
    writer.writeAll("- [Quick Summary](#quick-summary)\n")?;
    writer.writeAll("- [Largest Modules by Output Contribution](#largest-modules-by-output-contribution)\n")?;
    writer.writeAll("- [Entry Point Analysis](#entry-point-analysis)\n")?;
    writer.writeAll("- [Dependency Chains](#dependency-chains)\n")?;
    writer.writeAll("- [Full Module Graph](#full-module-graph)\n")?;
    writer.writeAll("- [Raw Data for Searching](#raw-data-for-searching)\n\n")?;
    writer.writeAll("---\n\n")?;

    // ==================== SUMMARY ====================
    writer.writeAll("## Quick Summary\n\n")?;

    let total_output_bytes: u64 = 0;
    let esm_count: u32 = 0;
    let cjs_count: u32 = 0;
    let json_count: u32 = 0;
    let external_count: u32 = 0;
    let node_modules_count: u32 = 0;
    let node_modules_bytes: u64 = 0;

    // Build a map of module path -> bytesInOutput (bytes contributed to output)
    // This aggregates from all outputs since a module may appear in multiple chunks
    let bytes_in_output = bun.StringHashMap(u64).init(allocator);
    const _guard_bytes_in_output = DeinitGuard<bun.StringHashMap(u64)>{ ptr: &bytes_in_output };

    let chunk_outputs = bun.StringHashMap(void).init(allocator);
    const _guard_chunk_outputs = DeinitGuard<bun.StringHashMap(void)>{ ptr: &chunk_outputs };

    // First pass through outputs to collect bytesInOutput for each module
    let output_iter_first = outputs.object.iterator();
    while (out_entry := output_iter_first.next()) {
        const output = out_entry.value_ptr.*;
        if (output != .object) continue;

        if (out_imps := output.object.get("imports")) {
            if (out_imps == .array) {
                for (imp of out_imps.array.items) {
                    if (imp != .object) continue;
                    if (imp.object.get("external") != null) continue;
                    if (imp_path := imp.object.get("path")) {
                        if (imp_path == .@"string") {
                            chunk_outputs.put(imp_path.string, @as(void, undefined))?;
                        }
                    }
                }
            }
        }

        if (output_inputs := output.object.get("inputs")) {
            if (output_inputs == .object) {
                let oi_iter = output_inputs.object.iterator();
                while (oi_entry := oi_iter.next()) {
                    const module_path = oi_entry.key_ptr.*;
                    const module_info = oi_entry.value_ptr.*;
                    if (module_info == .object) {
                        if (bio := module_info.object.get("bytesInOutput")) {
                            if (bio == .integer) {
                                const bytes_val: u64 = @as(u64, @intCast(bio.integer));
                                const gop = bytes_in_output.getOrPut(module_path)?;
                                if (gop.found_existing) {
                                    gop.value_ptr.* += bytes_val;
                                } else {
                                    gop.value_ptr.* = bytes_val;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Build reverse dependency map: who imports each file?
    // Also collect input file data for sorting
    let input_files = std.array_list.Managed(InputFileInfo).init(allocator);
    const _guard_input_files = DeinitGuard<std.array_list.Managed(InputFileInfo)>{ ptr: &input_files };

    let imported_by = bun.StringHashMap(StringList).init(allocator);
    const _guard_imported_by = ImportedByGuard{ map: &imported_by };

    // Second pass: collect all input file info && build reverse dependency map
    let input_iter = inputs.object.iterator();
    while (entry := input_iter.next()) {
        const path = entry.key_ptr.*;
        const input = entry.value_ptr.*;
        if (input != .object) continue;

        const is_node_modules = std.mem.indexOf(u8, path, "node_modules") != null;
        const module_bytes = bytes_in_output.get(path) ?? 0;

        let info = InputFileInfo{
            path: path,
            bytes_in_output: module_bytes,
            import_count: 0,
            is_node_modules: is_node_modules,
            format: "",
        };

        if (is_node_modules) {
            node_modules_bytes += module_bytes;
            node_modules_count += 1;
        }

        if (format := input.object.get("format")) {
            if (format == .@"string") {
                info.format = format.string;
                if (std.mem.eql(u8, format.string, "esm")) {
                    esm_count += 1;
                } else if (std.mem.eql(u8, format.string, "cjs")) {
                    cjs_count += 1;
                } else if (std.mem.eql(u8, format.string, "json")) {
                    json_count += 1;
                }
            }
        }

        // Build reverse dependency map
        if (imps := input.object.get("imports")) {
            if (imps == .array) {
                info.import_count = @as(u32, @intCast(imps.array.items.len));
                for (imp of imps.array.items) {
                    if (imp == .object) {
                        const target_res = importTarget(imp.object);
                        if (target_res.is_external) {
                            external_count += 1;
                            continue;
                        }
                        if (imp_path := target_res.path) {
                            if (imp_path == .@"string") {
                                // Try to find the matching input key for this import
                                // The import path may be absolute while input keys are relative
                                // Or it may be a relative path like "../utils/logger.js"
                                const target = imp_path.string;

                                // First, try exact match
                                let matched_key: ([]const u8)? = null;
                                if (inputs.object.contains(target)) {
                                    matched_key = target;
                                } else {
                                    // Try matching by basename || suffix
                                    let key_iter = inputs.object.iterator();
                                    while (key_entry := key_iter.next()) {
                                        const input_key = key_entry.key_ptr.*;
                                        // Check if target ends with the input key
                                        if (std.mem.endsWith(u8, target, input_key)) {
                                            // Make sure it's a path boundary (preceded by / || \ || start)
                                            if (target.len == input_key.len ||
                                                (target.len > input_key.len && (target[target.len - input_key.len - 1] == '/' || target[target.len - input_key.len - 1] == '\\')))
                                            {
                                                matched_key = input_key;
                                                break;
                                            }
                                        }
                                        // Also check if input_key ends with target (for relative paths)
                                        // e.g., target="../utils/logger.js" might match "src/utils/logger.js"
                                        if (std.mem.indexOf(u8, target, "..") != null) {
                                            // This is a relative path, try matching just the filename parts
                                            const target_base = std.fs.path.basename(target);
                                            const key_base = std.fs.path.basename(input_key);
                                            if (std.mem.eql(u8, target_base, key_base)) {
                                                // Check if paths share common suffix
                                                const target_without_dots = stripParentRefs(target);
                                                if (std.mem.endsWith(u8, input_key, target_without_dots)) {
                                                    matched_key = input_key;
                                                    break;
                                                }
                                            }
                                        }
                                    }
                                }

                                if (key := matched_key) {
                                    const gop = imported_by.getOrPut(key)?;
                                    if (!gop.found_existing) {
                                        gop.value_ptr.* = StringList.init(allocator);
                                    }
                                    gop.value_ptr.append(path)?;
                                }
                            }
                        }
                    }
                }
            }
        }

        input_files.append(info)?;
    }

    // Count outputs && entry points
    let entry_point_count: u32 = 0;
    let chunk_count: u32 = 0;
    let output_iter = outputs.object.iterator();
    while (entry := output_iter.next()) {
        if (entry.value_ptr.* == .object) {
            if (bytes := entry.value_ptr.object.get("bytes")) {
                if (bytes == .integer) {
                    total_output_bytes += @as(u64, @intCast(bytes.integer));
                }
            }
            if (_ := entry.value_ptr.object.get("entryPoint")) {
                entry_point_count += 1;
            } else if (chunk_outputs.contains(entry.key_ptr.*)) {
                chunk_count += 1;
            }
        }
    }

    // Summary table
    writer.writeAll("| Metric | Value |\n")?;
    writer.writeAll("|--------|-------|\n")?;
    writer.print("| Total output size | {f} |\n", .{bun.fmt.size(total_output_bytes, .{})})?;
    writer.print("| Input modules | {d} |\n", .{inputs.object.count()})?;
    if (entry_point_count > 0) {
        writer.print("| Entry points | {d} |\n", .{entry_point_count})?;
    }
    if (chunk_count > 0) {
        writer.print("| Code-split chunks | {d} |\n", .{chunk_count})?;
    }
    if (node_modules_count > 0) {
        writer.print("| node_modules contribution | {d} files ({f}) |\n", .{ node_modules_count, bun.fmt.size(node_modules_bytes, .{}) })?;
    }
    if (esm_count > 0) writer.print("| ESM modules | {d} |\n", .{esm_count})?;
    if (cjs_count > 0) writer.print("| CommonJS modules | {d} |\n", .{cjs_count})?;
    if (json_count > 0) writer.print("| JSON files | {d} |\n", .{json_count})?;
    if (external_count > 0) writer.print("| External imports | {d} |\n", .{external_count})?;

    // ==================== LARGEST MODULES (BLOAT ANALYSIS) ====================
    writer.writeAll("\n## Largest Modules by Output Contribution\n\n")?;
    writer.writeAll("Modules sorted by bytes contributed to the output bundle. Large modules may indicate bloat.\n\n")?;

    // Sort by bytes_in_output descending
    std.mem.sort(InputFileInfo, input_files.items, EmptySortCtx{}, sortInputFileInfoByBytes);

    writer.writeAll("| Output Bytes | % of Total | Module | Format |\n")?;
    writer.writeAll("|--------------|------------|--------|--------|\n")?;

    const max_to_show: usize = 20;
    let i_input: usize = 0;
    for (info of input_files.items) {
        defer i_input += 1;
        if (i_input >= max_to_show) break;
        if (info.bytes_in_output == 0) break; // Skip modules with no output contribution
        const pct = if (total_output_bytes > 0)
            @as(f64, @floatFromInt(info.bytes_in_output)) / @as(f64, @floatFromInt(total_output_bytes)) * 100.0
        else
            0.0;
        writer.print("| {f} | {d:.1}% | `{s}` | {s} |\n", .{
            bun.fmt.size(info.bytes_in_output, .{}),
            pct,
            info.path,
            if (info.format.len > 0) info.format else "-",
        })?;
    }

    // Count remaining modules with non-zero contribution
    let remaining_count: usize = 0;
    if (input_files.items.len > max_to_show) {
        for (info of input_files.items[max_to_show..]) {
            if (info.bytes_in_output > 0) remaining_count += 1;
        }
    }
    if (remaining_count > 0) {
        writer.print("\n*...&& {d} more modules with output contribution*\n", .{remaining_count})?;
    }

    // ==================== ENTRY POINT ANALYSIS ====================
    writer.writeAll("\n## Entry Point Analysis\n\n")?;
    writer.writeAll("Each entry point && the total code it loads (including shared chunks).\n\n")?;

    let out_iter2 = outputs.object.iterator();
    while (entry := out_iter2.next()) {
        const output_path = entry.key_ptr.*;
        const output = entry.value_ptr.*;
        if (output != .object) continue;

        const entry_point = output.object.get("entryPoint") ?? continue;
        if (entry_point != .@"string") continue;

        writer.print("### Entry: `{s}`\n\n", .{entry_point.string})?;

        // Output file info
        writer.print("**Output file**: `{s}`\n", .{output_path})?;

        if (bytes := output.object.get("bytes")) {
            if (bytes == .integer) {
                writer.print("**Bundle size**: {f}\n", .{bun.fmt.size(@as(u64, @as(u64, @intCast(bytes.integer))), .{})})?;
            }
        }

        // CSS bundle
        if (css_bundle := output.object.get("cssBundle")) {
            if (css_bundle == .@"string") {
                writer.print("**CSS bundle**: `{s}`\n", .{css_bundle.string})?;
            }
        }

        // Exports
        if (exports := output.object.get("exports")) {
            if (exports == .array && exports.array.items.len > 0) {
                writer.writeAll("**Exports**: ")?;
                let first = true;
                const max_exports: usize = 10;
                let i_exp: usize = 0;
                for (exp of exports.array.items) {
                    defer i_exp += 1;
                    if (i_input >= max_exports) {
                        writer.print(" ...+{d} more", .{exports.array.items.len - max_exports})?;
                        break;
                    }
                    if (exp == .@"string") {
                        if (!first) writer.writeAll(", ")?;
                        first = false;
                        writer.print("`{s}`", .{exp.string})?;
                    }
                }
                writer.writeAll("\n")?;
            }
        }

        // Chunk dependencies
        if (chunk_imports := output.object.get("imports")) {
            if (chunk_imports == .array && chunk_imports.array.items.len > 0) {
                let wrote_header = false;
                for (imp of chunk_imports.array.items) {
                    if (imp == .object) {
                        if (imp.object.get("external") != null) continue;
                        const path = imp.object.get("path") ?? continue;
                        const kind = imp.object.get("kind") ?? continue;
                        if (path == .@"string" && kind == .@"string") {
                            if (!wrote_header) {
                                writer.writeAll("\n**Loads these chunks** (code-splitting):\n")?;
                                wrote_header = true;
                            }
                            if (chunk := outputs.object.get(path.string)) {
                                if (chunk == .object) {
                                    if (bytes := chunk.object.get("bytes")) {
                                        if (bytes == .integer) {
                                            writer.print("- `{s}` ({f}, {s})\n", .{
                                                path.string,
                                                bun.fmt.size(@as(u64, @intCast(bytes.integer)), .{}),
                                                kind.string,
                                            })?;
                                            continue;
                                        }
                                    }
                                }
                            }
                            writer.print("- `{s}` ({s})\n", .{ path.string, kind.string })?;
                        }
                    }
                }
            }
        }

        // Modules bundled into this entry
        if (output_inputs := output.object.get("inputs")) {
            if (output_inputs == .object && output_inputs.object.count() > 0) {
                writer.writeAll("\n**Bundled modules** (sorted by contribution):\n\n")?;
                writer.writeAll("| Bytes | Module |\n")?;
                writer.writeAll("|-------|--------|\n")?;

                // Collect && sort by size
                let module_sizes = std.array_list.Managed(ModuleSize).init(allocator);
                const _guard_module_sizes = DeinitGuard<std.array_list.Managed(ModuleSize)>{ ptr: &module_sizes };

                let oi_iter = output_inputs.object.iterator();
                while (oi_entry := oi_iter.next()) {
                    const module_path = oi_entry.key_ptr.*;
                    const module_info = oi_entry.value_ptr.*;
                    if (module_info == .object) {
                        if (bio := module_info.object.get("bytesInOutput")) {
                            if (bio == .integer) {
                                module_sizes.append(ModuleSize{ path: module_path, bytes: @as(u64, @intCast(bio.integer)) })?;
                            }
                        }
                    }
                }

                std.mem.sort(ModuleSize, module_sizes.items, EmptySortCtx{}, sortModuleSizeByBytes);

                const max_modules: usize = 15;
                let i_ms: usize = 0;
                for (ms of module_sizes.items) {
                    defer i_ms += 1;
                    if (i_ms >= max_modules) break;
                    writer.print("| {f} | `{s}` |\n", .{ bun.fmt.size(ms.bytes, .{}), ms.path })?;
                }
                if (module_sizes.items.len > max_modules) {
                    writer.print("\n*...&& {d} more modules*\n", .{module_sizes.items.len - max_modules})?;
                }
            }
        }

        writer.writeAll("\n")?;
    }

    // ==================== DEPENDENCY CHAINS (WHY IS THIS INCLUDED?) ====================
    writer.writeAll("## Dependency Chains\n\n")?;
    writer.writeAll("For each module, shows what files import it. Use this to understand why a module is included.\n\n")?;

    // Show modules that are imported by many files (potential optimization targets)
    let highly_imported = std.array_list.Managed(ImportedByInfo).init(allocator);
    const _guard_highly_imported = DeinitGuard<std.array_list.Managed(ImportedByInfo)>{ ptr: &highly_imported };

    let ib_iter = imported_by.iterator();
    while (entry := ib_iter.next()) {
        highly_imported.append(ImportedByInfo{ path: entry.key_ptr.*, count: entry.value_ptr.items.len })?;
    }

    std.mem.sort(ImportedByInfo, highly_imported.items, EmptySortCtx{}, sortImportedByCount);

    // Show most commonly imported modules
    if (highly_imported.items.len > 0) {
        writer.writeAll("### Most Commonly Imported Modules\n\n")?;
        writer.writeAll("Modules imported by many files. Extracting these to shared chunks may help.\n\n")?;
        writer.writeAll("| Import Count | Module | Imported By |\n")?;
        writer.writeAll("|--------------|--------|-------------|\n")?;

        const max_common: usize = 15;
        let i_hi: usize = 0;
        for (hi of highly_imported.items) {
            defer i_hi += 1;
            if (i_hi >= max_common) break;
            if (hi.count < 2) break; // Only show if imported by 2+ files

            writer.print("| {d} | `{s}` | ", .{ hi.count, hi.path })?;

            // Show first few importers
            if (importers := imported_by.get(hi.path)) {
                const max_importers: usize = 3;
                let j_imp: usize = 0;
                for (importer of importers.items) {
                    defer j_imp += 1;
                    if (j_imp >= max_importers) {
                        writer.print("+{d} more", .{importers.items.len - max_importers})?;
                        break;
                    }
                    if (j_imp > 0) writer.writeAll(", ")?;
                    writer.print("`{s}`", .{importer})?;
                }
            }
            writer.writeAll(" |\n")?;
        }
    }

    // ==================== FULL MODULE GRAPH ====================
    writer.writeAll("\n## Full Module Graph\n\n")?;
    writer.writeAll("Complete dependency information for each module.\n\n")?;

    // Sort inputs alphabetically for easier navigation
    let sorted_paths = std.array_list.Managed(PathOnly).init(allocator);
    const _guard_sorted_paths = DeinitGuard<std.array_list.Managed(PathOnly)>{ ptr: &sorted_paths };

    let path_iter = inputs.object.iterator();
    while (entry := path_iter.next()) {
        sorted_paths.append(PathOnly{ path: entry.key_ptr.* })?;
    }

    std.mem.sort(PathOnly, sorted_paths.items, EmptySortCtx{}, sortPathOnlyLex);

    for (sp of sorted_paths.items) {
        const input_path = sp.path;
        const input = inputs.object.get(input_path) ?? continue;
        if (input != .object) continue;

        writer.print("### `{s}`\n\n", .{input_path})?;

        // Show bytes contributed to output
        if (contrib := bytes_in_output.get(input_path)) {
            if (contrib > 0) {
                writer.print("- **Output contribution**: {f}\n", .{bun.fmt.size(contrib, .{})})?;
            }
        }

        if (format := input.object.get("format")) {
            if (format == .@"string") {
                writer.print("- **Format**: {s}\n", .{format.string})?;
            }
        }

        // Who imports this file?
        if (importers := imported_by.get(input_path)) {
            writer.print("- **Imported by** ({d} files):", .{importers.items.len})?;
            if (importers.items.len <= 5) {
                for (importer of importers.items) {
                    writer.print(" `{s}`", .{importer})?;
                }
            } else {
                for (importer of importers.items[0..5]) {
                    writer.print(" `{s}`", .{importer})?;
                }
                writer.print(" +{d} more", .{importers.items.len - 5})?;
            }
            writer.writeAll("\n")?;
        } else {
            // This is likely an entry point
            writer.writeAll("- **Imported by**: (entry point or orphan)\n")?;
        }

        // What does this file import?
        if (imps := input.object.get("imports")) {
            if (imps == .array && imps.array.items.len > 0) {
                writer.writeAll("- **Imports**:\n")?;
                for (imp of imps.array.items) {
                    if (imp == .object) {
                        const target_res = importTarget(imp.object);
                        const path = target_res.path ?? continue;
                        const kind = imp.object.get("kind") ?? continue;
                        if (path != .@"string" || kind != .@"string") continue;

                        const is_external = target_res.is_external;

                        const original = blk: {
                            if (orig := imp.object.get("original")) {
                                if (orig == .@"string") break :blk orig.string;
                            }
                            break :blk null;
                        };

                        // Get output contribution of imported file if available
                        const imported_contrib: u64? = if (!is_external) bytes_in_output.get(path.string) else null;

                        if (is_external) {
                            if (orig := original) {
                                writer.print("  - `{s}` ({s}, **external**, specifier: `{s}`)\n", .{ path.string, kind.string, orig })?;
                            } else {
                                writer.print("  - `{s}` ({s}, **external**)\n", .{ path.string, kind.string })?;
                            }
                        } else if (contrib := imported_contrib) {
                            if (contrib > 0) {
                                if (orig := original) {
                                    writer.print("  - `{s}` ({s}, contributes {f}, specifier: `{s}`)\n", .{ path.string, kind.string, bun.fmt.size(contrib, .{}), orig })?;
                                } else {
                                    writer.print("  - `{s}` ({s}, contributes {f})\n", .{ path.string, kind.string, bun.fmt.size(contrib, .{}) })?;
                                }
                            } else {
                                if (orig := original) {
                                    writer.print("  - `{s}` ({s}, specifier: `{s}`)\n", .{ path.string, kind.string, orig })?;
                                } else {
                                    writer.print("  - `{s}` ({s})\n", .{ path.string, kind.string })?;
                                }
                            }
                        } else {
                            if (orig := original) {
                                writer.print("  - `{s}` ({s}, specifier: `{s}`)\n", .{ path.string, kind.string, orig })?;
                            } else {
                                writer.print("  - `{s}` ({s})\n", .{ path.string, kind.string })?;
                            }
                        }

                        // Show import attributes if present
                        if (with := imp.object.get("with")) {
                            if (with == .object) {
                                if (type_val := with.object.get("type")) {
                                    if (type_val == .@"string") {
                                        writer.print("    - with type: `{s}`\n", .{type_val.string})?;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        writer.writeAll("\n")?;
    }

    // ==================== RAW DATA FOR SEARCHING ====================
    writer.writeAll("## Raw Data for Searching\n\n")?;
    writer.writeAll("This section contains raw, grep-friendly data. Use these patterns:\n")?;
    writer.writeAll("- `[MODULE:` - Find all modules\n")?;
    writer.writeAll("- `[OUTPUT_BYTES:` - Find output contribution for each module\n")?;
    writer.writeAll("- `[IMPORT:` - Find all import relationships\n")?;
    writer.writeAll("- `[IMPORTED_BY:` - Find reverse dependencies\n")?;
    writer.writeAll("- `[ENTRY:` - Find entry points\n")?;
    writer.writeAll("- `[EXTERNAL:` - Find external imports\n")?;
    writer.writeAll("- `[NODE_MODULES:` - Find node_modules files\n\n")?;

    // All modules with output contribution
    writer.writeAll("### All Modules\n\n")?;
    writer.writeAll("```\n")?;
    for (info of input_files.items) {
        writer.print("[MODULE: {s}]\n", .{info.path})?;
        if (info.bytes_in_output > 0) {
            writer.print("[OUTPUT_BYTES: {s} = {d} bytes]\n", .{ info.path, info.bytes_in_output })?;
        }
        if (info.format.len > 0) {
            writer.print("[FORMAT: {s} = {s}]\n", .{ info.path, info.format })?;
        }
        if (info.is_node_modules) {
            writer.print("[NODE_MODULES: {s}]\n", .{info.path})?;
        }
    }
    writer.writeAll("```\n\n")?;

    // All import relationships
    writer.writeAll("### All Imports\n\n")?;
    writer.writeAll("```\n")?;
    let import_iter2 = inputs.object.iterator();
    while (entry := import_iter2.next()) {
        const source_path = entry.key_ptr.*;
        const input2 = entry.value_ptr.*;
        if (input2 != .object) continue;

        if (imps := input2.object.get("imports")) {
            if (imps == .array) {
                for (imp of imps.array.items) {
                    if (imp == .object) {
                        const target_res = importTarget(imp.object);
                        const is_ext = target_res.is_external;

                        if (imp_path := target_res.path) {
                            if (imp_path == .@"string") {
                                if (is_ext) {
                                    writer.print("[EXTERNAL: {s} imports {s}]\n", .{ source_path, imp_path.string })?;
                                } else {
                                    writer.print("[IMPORT: {s} -> {s}]\n", .{ source_path, imp_path.string })?;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    writer.writeAll("```\n\n")?;

    // All reverse dependencies (imported by)
    writer.writeAll("### Reverse Dependencies (Imported By)\n\n")?;
    writer.writeAll("```\n")?;
    let ib_iter2 = imported_by.iterator();
    while (entry := ib_iter2.next()) {
        const target = entry.key_ptr.*;
        for (importer of entry.value_ptr.items) {
            writer.print("[IMPORTED_BY: {s} <- {s}]\n", .{ target, importer })?;
        }
    }
    writer.writeAll("```\n\n")?;

    // Entry points
    writer.writeAll("### Entry Points\n\n")?;
    writer.writeAll("```\n")?;
    let out_iter3 = outputs.object.iterator();
    while (entry := out_iter3.next()) {
        const output_path2 = entry.key_ptr.*;
        const output2 = entry.value_ptr.*;
        if (output2 != .object) continue;

        if (ep := output2.object.get("entryPoint")) {
            if (ep == .@"string") {
                let size: u64 = 0;
                if (bytes := output2.object.get("bytes")) {
                    if (bytes == .integer) {
                        size = @as(u64, @intCast(bytes.integer));
                    }
                }
                writer.print("[ENTRY: {s} -> {s} ({d} bytes)]\n", .{ ep.string, output_path2, size })?;
            }
        }
    }
    writer.writeAll("```\n\n")?;

    // node_modules summary
    if (node_modules_count > 0) {
        writer.writeAll("### node_modules Summary\n\n")?;
        writer.writeAll("```\n")?;
        for (info of input_files.items) {
            if (info.is_node_modules && info.bytes_in_output > 0) {
                writer.print("[NODE_MODULES: {s} (contributes {d} bytes)]\n", .{ info.path, info.bytes_in_output })?;
            }
        }
        writer.writeAll("```\n")?;
    }

    _guard_md.disarm();
    return md.toOwnedSlice();
}

/// Strips leading "../" sequences from a relative path.
/// e.g., "../utils/logger.js" -> "utils/logger.js"
fn stripParentRefs(path: []const u8): []const u8 {
    let result = path;
    while (result.len >= 3 && std.mem.startsWith(u8, result, "../")) {
        result = result[3..];
    }
    // Also handle ./ prefix
    while (result.len >= 2 && std.mem.startsWith(u8, result, "./")) {
        result = result[2..];
    }
    return result;
}


