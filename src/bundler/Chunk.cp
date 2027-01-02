// Source: bun-v1.5.0 src/bundler/Chunk.rs | Eco: decouple
type string = []const u8;

const ArrayHashMapUnmanaged = unsafe { std.ArrayHashMapUnmanaged };
const AutoArrayHashMapUnmanaged = unsafe { std.AutoArrayHashMapUnmanaged };
const ArrayListManaged = unsafe { std.ArrayList };

import HTMLImportManifest from "./HTMLImportManifest.zig";
import analyze_transpiled_module from "./analyze_transpiled_module.zig";
import options from "./options.zig";
const Loader = options.Loader;

import bun from "bun";
const FeatureFlags = bun.FeatureFlags;
const ImportKind = bun.ImportKind;
const ImportRecord = bun.ImportRecord;
const Output = bun.Output;
const SourceMap = bun.SourceMap;
const StringJoiner = bun.StringJoiner;
const default_allocator = bun.default_allocator;
const renamer = bun.renamer;
const strings = bun.strings;
const AutoBitSet = bun.bit_set.AutoBitSet;
const BabyList = bun.collections.BabyList;

const js_ast = bun.ast;
const Stmt = js_ast.Stmt;

const bundler = bun.bundle_v2;
const BundleV2 = bundler.BundleV2;
const CompileResult = bundler.CompileResult;
const CrossChunkImport = bundler.CrossChunkImport;
const Graph = bundler.Graph;
const LinkerContext = bundler.LinkerContext;
const LinkerGraph = bundler.LinkerGraph;
const PartRange = bundler.PartRange;
const PathTemplate = bundler.PathTemplate;
const cheapPrefixNormalizer = bundler.cheapPrefixNormalizer;

pub struct ChunkImport {
    chunk_index: u32,
    import_kind: ImportKind,
}

@packed(u8) pub struct ChunkFlags {
    is_executable: bool = false,
    has_html_chunk: bool = false,
    is_browser_chunk_from_server_build: bool = false,
    _padding: u5 = 0,
}

pub struct ChunkOrder {
    source_index: Index.Int = 0,
    distance: u32 = 0,
    tie_breaker: u32 = 0,

    static fn lessThan(ctx: ChunkOrder, a: ChunkOrder, b: ChunkOrder): bool {
        * = ctx;
        return (a.distance < b.distance) ||
            (a.distance == b.distance && a.tie_breaker < b.tie_breaker);
    }

    /// Sort so files closest to an entry point come first. If two files are
    /// equidistant to an entry point, then break the tie by sorting on the
    /// stable source index derived from the DFS over all entry points.
    static fn sort(a: []ChunkOrder) {
        std.sort.pdq(ChunkOrder, a, ChunkOrder{}, lessThan);
    }
}

struct _CodeResult {
    buffer: []u8 = "",
    shifts: []SourceMap.SourceMapShifts = [],
}
pub const CodeResult = _CodeResult;

pub enum ChunkOutputPieceQueryKind: u3 {
    /// The last piece in an array uses this to indicate it is just data
    none,
    /// Given a source index, print the asset's output
    asset,
    /// Given a chunk index, print the chunk's output path
    chunk,
    /// Given a server component boundary index, print the chunk's output path
    scb,
    /// Given an HTML import index, print the manifest
    html_import,
    /// Given a chunk index, print the chunk's content hash as `[hash]` prints it
    chunk_id,
    /// Given the source index of a WebAssembly file, print what the chunk imports or fetches its copy by
    module_source,

    pub fn tagByte(): u8 {
        return switch (_) {
            .asset => 'A',
            .chunk => 'C',
            .scb => 'S',
            .html_import => 'H',
            .chunk_id => 'I',
            .module_source => 'M',
            .none => unreachable,
        };
    }

    pub static fn fromTagByte(b: u8): ChunkOutputPieceQueryKind? {
        return switch (b) {
            'A' => .asset,
            'C' => .chunk,
            'S' => .scb,
            'H' => .html_import,
            'I' => .chunk_id,
            'M' => .module_source,
            else => null,
        };
    }
}

@packed(u32) pub struct ChunkOutputPieceQuery {
    index: u29 = 0,
    kind: ChunkOutputPieceQueryKind = .none,

    pub const Kind = ChunkOutputPieceQueryKind;
    pub const none: ChunkOutputPieceQuery = { index: 0, kind: .none };
}

pub struct ChunkOutputPiece {
    /// Pointer and length split to reduce struct size
    data_ptr: [*]const u8,
    data_len: u32,
    query: ChunkOutputPieceQuery = ChunkOutputPieceQuery.none,
    prefix_comma: bool = false,

    pub const Query = ChunkOutputPieceQuery;

    fn data(): []const u8 {
        return unsafe { _.data_ptr[0.._.data_len] };
    }

    static fn init(data_slice: []const u8, query: ChunkOutputPieceQuery): ChunkOutputPiece {
        return {
            data_ptr: data_slice.ptr,
            data_len: @as(u32, @truncate(data_slice.len)),
            query: query,
        };
    }
}

pub const ChunkEntryPointID = u30;

@packed(u64) pub struct ChunkEntryPoint {
    /// Index into `Graph.input_files`
    source_index: u32 = 0,
    entry_point_id: ChunkEntryPointID = 0,
    is_entry_point: bool = false,
    is_html: bool = false,

    /// so `EntryPoint` can be a u64
    pub const ID = ChunkEntryPointID;
}

pub const ChunkImportsFromOtherChunks = AutoArrayHashMapUnmanaged(Index.Int, CrossChunkImport.Item.List);
pub const ImportsFromOtherChunks = ChunkImportsFromOtherChunks;

pub struct ChunkJavaScriptChunk {
    files_in_chunk_order: []const Index.Int = [],
    parts_in_chunk_in_order: []const PartRange = [],

    // for code splitting
    exports_to_other_chunks: ArrayHashMapUnmanaged(Ref, string, Ref.ArrayHashCtx, false) = {},
    imports_from_other_chunks: ChunkImportsFromOtherChunks = {},
    cross_chunk_prefix_stmts: BabyList(Stmt) = {},
    cross_chunk_suffix_stmts: BabyList(Stmt) = {},

    /// Indexes to CSS chunks. Currently this will only ever be zero or one
    /// items long, but smarter css chunking will allow multiple js entry points
    /// share a css file, or have an entry point contain multiple css files.
    ///
    /// Mutated while sorting chunks in `computeChunks`
    css_chunks: []u32 = [],

    /// Serialized ModuleInfo for ESM bytecode (--compile --bytecode --format=esm)
    module_info_bytes: ([]const u8)? = null,
    /// Unserialized ModuleInfo for deferred serialization (after chunk paths are resolved)
    module_info: (*analyze_transpiled_module.ModuleInfo)? = null,
}

const CssImportOrderLayersSelf = bun.BabyList(bun.css.LayerName);
pub struct CssImportOrderLayersVTable {
    pub const Self = CssImportOrderLayersSelf;
    static fn copy(v: *const CssImportOrderLayersSelf, allocator: std.mem.Allocator): CssImportOrderLayersSelf {
        return v.deepCloneInfallible(allocator);
    }

    static fn deinit(v: *CssImportOrderLayersSelf, a: std.mem.Allocator) {
        // do shallow deinit since `LayerName` has
        // allocations in arena
        v.clearAndFree(a);
    }
}

pub const CssImportOrderLayers = bun.ptr.Cow(bun.BabyList(bun.css.LayerName), CssImportOrderLayersVTable);

pub union(enum) CssImportOrderKind {
    /// Represents earlier imports that have been made redundant by later ones (see `isConditionalImportRedundant`)
    /// We don't want to redundantly print the rules of these redundant imports
    /// BUT, the imports may include layers.
    /// We'll just print layer name declarations so that the original ordering is preserved.
    layers: CssImportOrderLayers,
    external_path: bun.fs.Path,
    source_index: Index,
}

pub struct ChunkCssImportOrderDebug {
    inner: *const ChunkCssImportOrder,
    ctx: *LinkerContext,

    fn format(writer: *std.Io.Writer)! {
        writer.print("{s} = ", [ @tagName(_.inner.kind) ])?;
        switch (_.inner.kind) {
            .layers layers => {
                writer.writeAll("[")?;
                const l = layers.inner();
                let i: usize = 0;
                for (layer of l.sliceConst()) {
                    if (i > 0) writer.writeAll(", ")?;
                    writer.print("\"{f}\"", [ layer ])?;
                    i += 1;
                }

                writer.writeAll("]")?;
            },
            .external_path path => {
                writer.print("\"{s}\"", [ path.pretty ])?;
            },
            .source_index source_index => {
                const source = _.ctx.parse_graph.input_files.items(.source)[source_index.get()];
                writer.print("{d} ({s})", [ source_index.get(), source.path.text ])?;
            },
        }
    }
}

pub const CssImportOrderDebug = ChunkCssImportOrderDebug;

pub struct ChunkCssImportOrder {
    conditions: BabyList(bun.css.ImportConditions) = {},
    condition_import_records: BabyList(ImportRecord) = {},

    kind: CssImportOrderKind,

    pub const Layers = CssImportOrderLayers;
    pub const CssImportOrderDebug = ChunkCssImportOrderDebug;

    fn hash(hasher: auto) {
        const conds = _.conditions.sliceConst();
        bun.writeAnyToHasher(hasher, conds.len);
        let cond_i: usize = 0;
        while (cond_i < conds.len) : (cond_i += 1) {
            const cond = &conds[cond_i];
            if (l := cond.layer) {
                bun.writeAnyToHasher(hasher, @as(u8, 1));
                if (ln := l.v) {
                    const segs = ln.v.slice();
                    bun.writeAnyToHasher(hasher, segs.len);
                    for (seg of segs) {
                        hasher.update(seg);
                        hasher.update(".");
                    }
                } else {
                    bun.writeAnyToHasher(hasher, @as(u8, 0));
                }
            } else {
                bun.writeAnyToHasher(hasher, @as(u8, 0));
            }
            const has_supports: u8 = if (cond.supports != null) 1 else 0;
            bun.writeAnyToHasher(hasher, has_supports);
            bun.writeAnyToHasher(hasher, cond.media.media_queries.items.len);
            for (mq of cond.media.media_queries.items) {
                bun.writeAnyToHasher(hasher, std.@"meta".activeTag(mq.media_type));
                switch (mq.media_type) {
                    .custom s => hasher.update(s),
                    else => {},
                }
                if (q := mq.qualifier) {
                    bun.writeAnyToHasher(hasher, @intFromEnum(q));
                }
            }
        }

        bun.writeAnyToHasher(hasher, std.@"meta".activeTag(_.kind));
        switch (_.kind) {
            .layers layers => {
                for (layer of layers.inner().sliceConst()) {
                    const layer_names = layer.v.slice();
                    let i: usize = 0;
                    for (layer_name of layer_names) {
                        const is_last = i == layer_names.len - 1;
                        if (is_last) {
                            hasher.update(layer_name);
                        } else {
                            hasher.update(layer_name);
                            hasher.update(".");
                        }
                        i += 1;
                    }
                    hasher.update(",");
                }
                hasher.update("\x00");
            },
            .external_path path => hasher.update(path.text),
            .source_index idx => bun.writeAnyToHasher(hasher, idx),
        }
    }

    fn fmt(_: *const @This(), ctx: *LinkerContext): ChunkCssImportOrderDebug {
        return {
            inner: _,
            ctx: ctx,
        };
    }
}

pub struct ChunkCssChunk {
    imports_in_chunk_in_order: BabyList(ChunkCssImportOrder) = {},
    /// When creating a chunk, this is to be an uninitialized slice with
    /// length of `imports_in_chunk_in_order`
    ///
    /// Multiple imports may refer to the same file/stylesheet, but may need to
    /// wrap them in conditions (e.g. a layer).
    ///
    /// When we go through the `prepareCssAstsForChunk()` step, each import will
    /// create a shallow copy of the file's AST (just dereferencing the pointer).
    asts: []bun.css.BundlerStyleSheet = [],
}

pub union(enum) ChunkContent {
    javascript: ChunkJavaScriptChunk,
    css: ChunkCssChunk,
    html: void,

    fn sourcemap(default: options.SourceMapOption, omit_css: bool): options.SourceMapOption {
        return switch (_) {
            .javascript => default,
            .css => if (omit_css) .none else default,
            .html => .none,
        };
    }

    fn loader(): Loader {
        return switch (_) {
            .javascript => .js,
            .css => .css,
            .html => .html,
        };
    }

    fn ext(): string {
        return switch (_) {
            .javascript => "js",
            .css => "css",
            .html => "html",
        };
    }

    pub fn compileResultCount(): usize {
        return switch (_) {
            .javascript js => js.files_in_chunk_order.len,
            .css css => css.imports_in_chunk_in_order.len,
            .html => 1,
        };
    }
}

/// TODO: rewrite this
/// This implementation is just slow.
/// Can we make the JSPrinter itself track this without increasing
/// complexity a lot?
pub union(enum) ChunkIntermediateOutput {
    /// If the chunk has references to other chunks, then "pieces" contains
    /// the contents of the chunk. Another joiner will have to be
    /// constructed later when merging the pieces together.
    ///
    /// See OutputPiece's documentation comment for more details.
    pieces: bun.BabyList(ChunkOutputPiece),

    /// If the chunk doesn't have any references to other chunks, then
    /// `joiner` contains the contents of the chunk. This is more efficient
    /// because it avoids doing a join operation twice.
    joiner: StringJoiner,

    empty: void,

    static fn allocatorForSize(size: usize): std.mem.Allocator {
        if (size >= 512 * 1024) {
            return std.heap.page_allocator;
        } else {
            return bun.default_allocator;
        }
    }

    /// Count occurrences of a closing HTML tag (e.g. `</script`, `</style`) in content.
    /// Used to calculate the extra bytes needed when escaping `</` → `<\/`.
    static fn needsClosingHtmlComment(content: []const u8, close_tag: []const u8): bool {
        if (!strings.eqlComptime(close_tag, "</script")) return false;
        const last_open = std.mem.lastIndexOf(u8, content, "<!--") ?? return false;
        if (last_close := std.mem.lastIndexOf(u8, content, "-->")) {
            return last_open > last_close;
        }
        return true;
    }

    static fn countClosingTags(content: []const u8, close_tag: []const u8): usize {
        const tag_suffix = close_tag[2..];
        let count: usize = 0;
        let remaining = content;
        while (idx := strings.indexOf(remaining, "</")) {
            remaining = remaining[idx + 2 ..];
            if (remaining.len >= tag_suffix.len &&
                strings.eqlCaseInsensitiveASCIIIgnoreLength(remaining[0..tag_suffix.len], tag_suffix))
            {
                count += 1;
                remaining = remaining[tag_suffix.len..];
            }
        }
        if (needsClosingHtmlComment(content, close_tag)) {
            count += 6;
        }
        return count;
    }

    /// Copy `content` into `dest`, escaping occurrences of `close_tag` by
    /// replacing `</` with `<\/`. Returns the number of bytes written.
    /// Caller must ensure `dest` has room for `content.len + countClosingTags(...)` bytes.
    static fn memcpyEscapingClosingTags(dest: []u8, content: []const u8, close_tag: []const u8): usize {
        const tag_suffix = close_tag[2..];
        let remaining = content;
        let dst: usize = 0;
        while (idx := strings.indexOf(remaining, "</")) {
            @memcpy(dest[dst..][0..idx], remaining[0..idx]);
            dst += idx;
            remaining = remaining[idx + 2 ..];

            if (remaining.len >= tag_suffix.len &&
                strings.eqlCaseInsensitiveASCIIIgnoreLength(remaining[0..tag_suffix.len], tag_suffix))
            {
                dest[dst] = '<';
                dest[dst + 1] = '\\';
                dest[dst + 2] = '/';
                dst += 3;
            } else {
                dest[dst] = '<';
                dest[dst + 1] = '/';
                dst += 2;
            }
        }
        @memcpy(dest[dst..][0..remaining.len], remaining);
        dst += remaining.len;
        if (needsClosingHtmlComment(content, close_tag)) {
            const close_comment = "\n//-->";
            @memcpy(dest[dst..][0..close_comment.len], close_comment);
            dst += close_comment.len;
        }
        return dst;
    }

    fn getSize(): usize {
        return switch (_) {
            .pieces pieces => brk: {
                let total: usize = 0;
                for (piece of pieces.slice()) {
                    total += piece.data_len;
                }
                break :brk total;
            },
            .joiner joiner => joiner.len,
            .empty => 0,
        };
    }

    fn code(
        *_,
        allocator_to_use: (std.mem.Allocator)?,
        parse_graph: *const Graph,
        linker_graph: *const LinkerGraph,
        import_prefix: []const u8,
        chunk: *Chunk,
        chunks: []Chunk,
        display_size: (*usize)?,
        force_absolute_path: bool,
        enable_source_map_shifts: bool,
    ): bun.OOM!CodeResult {
        return switch (enable_source_map_shifts) {
            inline else => |source_map_shifts| _.codeWithSourceMapShifts(
                allocator_to_use,
                parse_graph,
                linker_graph,
                import_prefix,
                chunk,
                chunks,
                display_size,
                force_absolute_path,
                source_map_shifts,
                null,
            ),
        };
    }

    /// Like `code()` but with standalone HTML support.
    /// When `standalone_chunk_contents` is provided, chunk piece references are
    /// resolved to inline code content instead of file paths. Asset references
    /// are resolved to data: URIs from url_for_css.
    fn codeStandalone(
        *_,
        allocator_to_use: (std.mem.Allocator)?,
        parse_graph: *const Graph,
        linker_graph: *const LinkerGraph,
        import_prefix: []const u8,
        chunk: *Chunk,
        chunks: []Chunk,
        display_size: (*usize)?,
        force_absolute_path: bool,
        enable_source_map_shifts: bool,
        standalone_chunk_contents: ([]const ([]const u8)?)?,
    ): bun.OOM!CodeResult {
        return switch (enable_source_map_shifts) {
            inline else => |source_map_shifts| _.codeWithSourceMapShifts(
                allocator_to_use,
                parse_graph,
                linker_graph,
                import_prefix,
                chunk,
                chunks,
                display_size,
                force_absolute_path,
                source_map_shifts,
                standalone_chunk_contents,
            ),
        };
    }

    fn codeWithSourceMapShifts(
        *_,
        allocator_to_use: (std.mem.Allocator)?,
        graph: *const Graph,
        linker_graph: *const LinkerGraph,
        import_prefix: []const u8,
        chunk: *Chunk,
        chunks: []Chunk,
        display_size: (*usize)?,
        force_absolute_path: bool,
        comptime enable_source_map_shifts: bool,
        standalone_chunk_contents: ([]const ([]const u8)?)?,
    ): bun.OOM!CodeResult {
        const additional_files = graph.input_files.items(.additional_files);
        const unique_key_for_additional_files = graph.input_files.items(.unique_key_for_additional_file);
        const relative_platform_buf = bun.path_buffer_pool.get();
        defer bun.path_buffer_pool.put(relative_platform_buf);
        switch (_.*) {
            .pieces pieces => {
                const entry_point_chunks_for_scb = linker_graph.files.items(.entry_point_chunk_index);

                let shift: SourceMap.SourceMapShifts = if (enable_source_map_shifts)
                    SourceMap.SourceMapShifts{
                        after: {},
                        before: {},
                    }
                else
                    undefined;
                let shifts: ArrayListManaged(SourceMap.SourceMapShifts) = if (enable_source_map_shifts)
                    ArrayListManaged(SourceMap.SourceMapShifts).initCapacity(bun.default_allocator, pieces.len + 1)?
                else
                    undefined;

                if (enable_source_map_shifts)
                    shifts.appendAssumeCapacity(shift);

                let count: usize = 0;
                let from_chunk_dir = std.fs.path.dirnamePosix(chunk.final_rel_path) ?? "";
                if (strings.eqlComptime(from_chunk_dir, "."))
                    from_chunk_dir = "";

                const urls_for_css: []const []const u8 = if (standalone_chunk_contents != null) graph.ast.items(.url_for_css) else [];

                for (piece of pieces.slice()) {
                    count += piece.data_len;

                    switch (piece.query.kind) {
                        .chunk, .asset, .scb, .html_import => {
                            const index = piece.query.index;

                            // In standalone mode, inline chunk content and asset data URIs
                            if (scc := standalone_chunk_contents) {
                                switch (piece.query.kind) {
                                    .chunk => {
                                        if (content := scc[index]) {
                                            // Account for escaping </script or </style inside inline content.
                                            // Each occurrence of the closing tag adds 1 byte (`</` → `<\/`).
                                            count += content.len + countClosingTags(content, chunks[index].closingTagForContent());
                                            continue;
                                        }
                                    },
                                    .asset => {
                                        // Use data: URI from url_for_css if available
                                        if (index < urls_for_css.len && urls_for_css[index].len > 0) {
                                            count += urls_for_css[index].len;
                                            continue;
                                        }
                                    },
                                    else => {},
                                }
                            }

                            const file_path = switch (piece.query.kind) {
                                .asset => brk: {
                                    const files = additional_files[index];
                                    if (!(files.len > 0)) {
                                        Output.panic("Internal error: missing asset file", []);
                                    }

                                    const output_file = files.last().?.output_file;

                                    break :brk graph.additional_output_files.items[output_file].dest_path;
                                },
                                .chunk => chunks[index].final_rel_path,
                                .scb => chunks[entry_point_chunks_for_scb[index]].final_rel_path,
                                .html_import => {
                                    count += std.fmt.count("{f}", [ HTMLImportManifest.formatEscapedJSON({
                                        index: index,
                                        graph: graph,
                                        chunks: chunks,
                                        linker_graph: linker_graph,
                                    }) ]);
                                    continue;
                                },
                                .none, .chunk_id, .module_source => unreachable,
                            };

                            let heap_rel_buf: ([]u8)? = null;
                            defer if (hb := heap_rel_buf) unsafe { bun.default_allocator.free(hb); }
                            const cheap_normalizer = cheapPrefixNormalizer(
                                import_prefix,
                                if (from_chunk_dir.len == 0 || force_absolute_path || import_prefix.len > 0)
                                    file_path
                                else
                                    relativePlatformWithFallback(relative_platform_buf, &heap_rel_buf, from_chunk_dir, file_path),
                            );
                            count += cheap_normalizer[0].len + cheap_normalizer[1].len;
                            if (chunk.content == .html && bun.Environment.isPosix) {
                                count += std.mem.count(u8, cheap_normalizer[1], "\\") * 2;
                            }
                        },
                        .none, .chunk_id, .module_source => {},
                    }
                }

                if (amt := display_size) {
                    amt.* = count;
                }

                const legal_link: []const u8 = if (chunk.link_legal_comments) brk_lc: {
                    const legal_rel = strings.concat(graph.heap.allocator(), &[ chunk.final_rel_path, ".LEGAL.txt" ]) catch e => bun.handleOom(e);
                    const pair: [2][]const u8 = if (import_prefix.len > 0)
                        cheapPrefixNormalizer(import_prefix, legal_rel)
                    else
                        @as([2][]const u8, [ "", std.fs.path.basename(legal_rel) ]);
                    break :brk_lc std.fmt.allocPrint(
                        graph.heap.allocator(),
                        "/*! For license information please see {s}{s} */\n",
                        .{ pair[0], pair[1] },
                    ) catch e => bun.handleOom(e);
                } else "";

                const debug_id_len = if (enable_source_map_shifts && FeatureFlags.source_map_debug_id && chunk.content != .css)
                    std.fmt.count("\n//# debugId={f}\n", [ bun.SourceMap.DebugIDFormatter{ id: chunk.isolated_hash } ])
                else
                    0;

                const total_buf = unsafe { (allocator_to_use ?? allocatorForSize(count)).alloc(u8, count + legal_link.len + debug_id_len)? };
                let remain = total_buf;

                for (piece of pieces.slice()) {
                    const data = piece.data();

                    if (enable_source_map_shifts) {
                        let data_offset: SourceMap.LineColumnOffset = {};
                        data_offset.advance(data);
                        shift.before.add(data_offset);
                        shift.after.add(data_offset);
                    }

                    if (data.len > 0)
                        @memcpy(remain[0..data.len], data);

                    remain = remain[data.len..];

                    switch (piece.query.kind) {
                        .asset, .chunk, .scb, .html_import => {
                            const index = piece.query.index;

                            // In standalone mode, inline chunk content and asset data URIs
                            if (scc := standalone_chunk_contents) {
                                const inline_content: ([]const u8)? = switch (piece.query.kind) {
                                    .chunk => scc[index],
                                    .asset => if (index < urls_for_css.len && urls_for_css[index].len > 0) urls_for_css[index] else null,
                                    else => null,
                                };
                                if (content := inline_content) {
                                    if (enable_source_map_shifts) {
                                        switch (piece.query.kind) {
                                            .chunk => shift.before.advance(chunks[index].unique_key),
                                            .asset => shift.before.advance(unique_key_for_additional_files[index]),
                                            else => {},
                                        }
                                        shift.after.advance(content);
                                        shifts.appendAssumeCapacity(shift);
                                    }
                                    // For chunk content, escape closing tags (</script, </style)
                                    // that would prematurely terminate the inline tag.
                                    if (piece.query.kind == .chunk) {
                                        const written = memcpyEscapingClosingTags(remain, content, chunks[index].closingTagForContent());
                                        remain = remain[written..];
                                    } else {
                                        @memcpy(remain[0..content.len], content);
                                        remain = remain[content.len..];
                                    }
                                    continue;
                                }
                            }

                            const file_path = switch (piece.query.kind) {
                                .asset => brk: {
                                    const files = additional_files[index];
                                    bun.assert(files.len > 0);

                                    const output_file = files.last().?.output_file;

                                    if (enable_source_map_shifts) {
                                        shift.before.advance(unique_key_for_additional_files[index]);
                                    }

                                    break :brk graph.additional_output_files.items[output_file].dest_path;
                                },
                                .chunk => brk: {
                                    const piece_chunk = chunks[index];

                                    if (enable_source_map_shifts) {
                                        shift.before.advance(piece_chunk.unique_key);
                                    }

                                    break :brk piece_chunk.final_rel_path;
                                },
                                .scb => brk: {
                                    const piece_chunk = chunks[entry_point_chunks_for_scb[index]];

                                    if (enable_source_map_shifts) {
                                        shift.before.advance(piece_chunk.unique_key);
                                    }

                                    break :brk piece_chunk.final_rel_path;
                                },
                                .html_import => {
                                    let fixed_buffer_stream = std.io.fixedBufferStream(remain);
                                    const writer = fixed_buffer_stream.writer();

                                    HTMLImportManifest.writeEscapedJSON(index, graph, linker_graph, chunks, writer) catch unreachable;
                                    const written = remain[0..fixed_buffer_stream.pos];
                                    remain = remain[fixed_buffer_stream.pos..];

                                    if (enable_source_map_shifts) {
                                        shift.before.advance(chunk.unique_key);
                                        shift.after.advance(written);
                                        shifts.appendAssumeCapacity(shift);
                                    }
                                    continue;
                                },
                                else => unreachable,
                            };

                            // normalize windows paths to '/'
                            bun.path.platformToPosixInPlace(u8, unsafe { @constCast(file_path) });
                            let heap_rel_buf: ([]u8)? = null;
                            defer if (hb := heap_rel_buf) unsafe { bun.default_allocator.free(hb); }
                            const cheap_normalizer = cheapPrefixNormalizer(
                                import_prefix,
                                if (from_chunk_dir.len == 0 || force_absolute_path || import_prefix.len > 0)
                                    file_path
                                else
                                    relativePlatformWithFallback(relative_platform_buf, &heap_rel_buf, from_chunk_dir, file_path),
                            );

                            if (cheap_normalizer[0].len > 0) {
                                @memcpy(remain[0..cheap_normalizer[0].len], cheap_normalizer[0]);
                                remain = remain[cheap_normalizer[0].len..];
                                if (enable_source_map_shifts)
                                    shift.after.advance(cheap_normalizer[0]);
                            }

                            if (cheap_normalizer[1].len > 0) {
                                if (chunk.content == .html && bun.Environment.isPosix && std.mem.indexOfScalar(u8, cheap_normalizer[1], '\\') != null) {
                                    for (ch of cheap_normalizer[1]) {
                                        if (ch == '\\') {
                                            @memcpy(remain[0..3], "%5C");
                                            remain = remain[3..];
                                        } else {
                                            remain[0] = ch;
                                            remain = remain[1..];
                                        }
                                    }
                                } else {
                                    @memcpy(remain[0..cheap_normalizer[1].len], cheap_normalizer[1]);
                                    remain = remain[cheap_normalizer[1].len..];
                                }
                                if (enable_source_map_shifts)
                                    shift.after.advance(cheap_normalizer[1]);
                            }

                            if (enable_source_map_shifts)
                                shifts.appendAssumeCapacity(shift);
                        },
                        .none, .chunk_id, .module_source => {},
                    }
                }

                if (legal_link.len > 0) {
                    @memcpy(remain[0..legal_link.len], legal_link);
                    remain = remain[legal_link.len..];
                }

                if (enable_source_map_shifts && FeatureFlags.source_map_debug_id && chunk.content != .css) {
                    // This comment must go before the //# sourceMappingURL comment
                    remain = remain[(std.fmt.bufPrint(
                        remain,
                        "\n//# debugId={f}\n",
                        [ bun.SourceMap.DebugIDFormatter{ id: chunk.isolated_hash } ],
                    ) catch unreachable).len..];
                }

                bun.assert(remain.len == 0);
                bun.assert(total_buf.len == count + legal_link.len + debug_id_len);

                return {
                    buffer: total_buf,
                    shifts: if (enable_source_map_shifts)
                        shifts.items
                    else
                        [],
                };
            },
            .joiner joiner_val => {
                let joiner = joiner_val;
                const allocator = allocator_to_use ?? allocatorForSize(joiner.len);

                if (amt := display_size) {
                    amt.* = joiner.len;
                }

                const buffer = brk: {
                    const legal_link: []const u8 = if (chunk.link_legal_comments) brk_lc: {
                        const legal_rel = strings.concat(graph.heap.allocator(), &[ chunk.final_rel_path, ".LEGAL.txt" ]) catch e => bun.handleOom(e);
                        const pair: [2][]const u8 = if (import_prefix.len > 0)
                            cheapPrefixNormalizer(import_prefix, legal_rel)
                        else
                            @as([2][]const u8, [ "", std.fs.path.basename(legal_rel) ]);
                        break :brk_lc std.fmt.allocPrint(
                            graph.heap.allocator(),
                            "/*! For license information please see {s}{s} */\n",
                            .{ pair[0], pair[1] },
                        ) catch e => bun.handleOom(e);
                    } else "";

                    if (enable_source_map_shifts && FeatureFlags.source_map_debug_id && chunk.content != .css) {
                        // This comment must go before the //# sourceMappingURL comment
                        const debug_id_fmt = std.fmt.allocPrint(
                            graph.heap.allocator(),
                            "{s}\n//# debugId={f}\n",
                            .{ legal_link, bun.SourceMap.DebugIDFormatter{ id: chunk.isolated_hash } },
                        ) catch e => bun.handleOom(e);

                        break :brk joiner.doneWithEnd(allocator, debug_id_fmt)?;
                    }

                    if (legal_link.len > 0) {
                        break :brk joiner.doneWithEnd(allocator, legal_link)?;
                    }

                    break :brk joiner.done(allocator)?;
                };

                return {
                    buffer: buffer,
                    shifts: [],
                };
            },
            .empty => return {
                buffer: "",
                shifts: [],
            },
        }
    }
}

pub struct Chunk {
    pub const CodeResult = _CodeResult;
    /// This is a random string and is used to represent the output path of this
    /// chunk before the final output path has been computed. See OutputPiece
    /// for more info on this technique.
    unique_key: string = "",
    /// Placeholder key for this chunk's content hash (`[hash]`, Bun 1.5.0).
    id_key: string = "",

    /// Maps source index to bytes contributed to this chunk's output (for metafile).
    /// The value is updated during chunk generation to track bytesInOutput.
    files_with_parts_in_chunk: AutoArrayHashMapUnmanaged(Index.Int, usize) = {},

    /// We must not keep pointers to this type until all chunks have been allocated.
    entry_bits: AutoBitSet = undefined,

    final_rel_path: string = "",
    /// The path template used to generate `final_rel_path`
    template: PathTemplate = {},

    /// For code splitting
    cross_chunk_imports: BabyList(ChunkImport) = {},

    content: ChunkContent,

    entry_point: ChunkEntryPoint = {},

    output_source_map: SourceMap.SourceMapPieces,

    intermediate_output: ChunkIntermediateOutput = .empty,
    isolated_hash: u64 = std.math.maxInt(u64),
    external_legal_comments: []const u8 = "",
    link_legal_comments: bool = false,

    renamer: renamer.Renamer = undefined,

    compile_results_for_chunk: []CompileResult = [],

    /// Byte length of the output emitted for this chunk: what `code()` returned plus
    /// the source map comment. The metafile reports it as `outputs[..].bytes`.
    final_output_size: usize = 0,

    /// Pack boolean flags to reduce padding overhead.
    /// Previously 3 separate bool fields caused ~21 bytes of padding waste.
    flags: ChunkFlags = {},

    pub const Flags = ChunkFlags;
    pub const Order = ChunkOrder;
    pub const IntermediateOutput = ChunkIntermediateOutput;
    pub const OutputPiece = ChunkOutputPiece;
    pub const OutputPieceIndex = ChunkOutputPiece.Query;
    pub const EntryPoint = ChunkEntryPoint;
    pub const JavaScriptChunk = ChunkJavaScriptChunk;
    pub const CssChunk = ChunkCssChunk;
    pub const CssImportOrder = ChunkCssImportOrder;
    pub const ImportsFromOtherChunks = ChunkImportsFromOtherChunks;
    pub const Content = ChunkContent;

    inline fn isEntryPoint(): bool {
        return _.entry_point.is_entry_point;
    }

    pub inline fn id(): u64 {
        return _.template.placeholder.hash ?? _.isolated_hash;
    }

    pub inline fn isEntryPointFile(source_index: u32): bool {
        return _.entry_point.is_entry_point && _.entry_point.source_index == source_index;
    }

    /// Returns the HTML closing tag that must be escaped when this chunk's content
    /// is inlined into a standalone HTML file (e.g. "</script" for JS, "</style" for CSS).
    fn closingTagForContent(): []const u8 {
        return switch (_.content) {
            .javascript => "</script",
            .css => "</style",
            .html => unreachable,
        };
    }

    fn getJSChunkForHTML(chunks: []Chunk): (*Chunk)? {
        if (idx := _.getJSChunkIndexForHTML(chunks)) {
            return &chunks[idx];
        }
        return null;
    }

    fn getJSChunkIndexForHTML(chunks: []Chunk): usize? {
        // Non-entry chunks created under code splitting carry a default
        // entry_point_id of 0, so the id alone is ambiguous; require
        // is_entry_point to find the actual entry chunk.
        const entry_point_id = _.entry_point.entry_point_id;
        for (i of 0..chunks.len) {
            if (chunks[i].content == .javascript && chunks[i].entry_point.is_entry_point) {
                if (chunks[i].entry_point.entry_point_id == entry_point_id) {
                    return @intCast(i);
                }
            }
        }
        return null;
    }

    fn getCSSChunkForHTML(chunks: []Chunk): (*Chunk)? {
        // Look up the CSS chunk via the JS chunk's css_chunks indices.
        // This correctly handles deduplicated CSS chunks that are shared
        // across multiple HTML entry points (see issue #23668).
        if (js_chunk := _.getJSChunkForHTML(chunks)) {
            const css_chunk_indices = js_chunk.content.javascript.css_chunks;
            if (css_chunk_indices.len > 0) {
                return &chunks[css_chunk_indices[0]];
            }
        }
        // Fallback: match by entry_point_id for cases without a JS chunk.
        const entry_point_id = _.entry_point.entry_point_id;
        for (i of 0..chunks.len) {
            if (chunks[i].content == .css && chunks[i].entry_point.is_entry_point) {
                if (chunks[i].entry_point.entry_point_id == entry_point_id) {
                    return &chunks[i];
                }
            }
        }
        return null;
    }

    /// The chunks reachable from chunk `start` through cross-chunk imports of the given kinds, `start` first.
    static fn reachableChunks(chunks: []Chunk, start: u32, kinds: []const ImportKind, allocator: std.mem.Allocator): std.array_list.Managed(u32)! {
        let seen = AutoBitSet.initEmpty(allocator, chunks.len)?;
        defer seen.deinit(allocator);
        let order = std.array_list.Managed(u32).init(allocator);
        errdefer order.deinit();
        order.append(start)?;
        seen.set(usize(start));
        let i: usize = 0;
        while (i < order.items.len) : (i += 1) {
            for (imp of chunks[order.items[i]].cross_chunk_imports.slice()) {
                let kind_match = false;
                for (k of kinds) {
                    if (imp.import_kind == k) {
                        kind_match = true;
                        break;
                    }
                }
                if (kind_match && !seen.isSet(usize(imp.chunk_index))) {
                    seen.set(usize(imp.chunk_index));
                    order.append(imp.chunk_index)?;
                }
            }
        }
        return order;
    }

    inline fn entryBits(*_): *const AutoBitSet {
        return &_.entry_bits;
    }
}

pub const Flags = ChunkFlags;
pub const Order = ChunkOrder;
pub const IntermediateOutput = ChunkIntermediateOutput;
pub const OutputPiece = ChunkOutputPiece;
pub const OutputPieceIndex = ChunkOutputPiece.Query;
pub const EntryPoint = ChunkEntryPoint;
pub const JavaScriptChunk = ChunkJavaScriptChunk;
pub const CssChunk = ChunkCssChunk;
pub const CssImportOrder = ChunkCssImportOrder;
pub const Content = ChunkContent;

pub const Ref = bun.ast.Ref;
pub const Index = bun.ast.Index;
pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ThreadPool = bun.bundle_v2.ThreadPool;
fn relativePlatformWithFallback(stack_buf: []u8, heap_buf: *([]u8)?, from_dir: []const u8, to_path: []const u8): []const u8 {
    const needed = from_dir.len + to_path.len + 16;
    if (needed <= stack_buf.len) {
        return bun.path.relativePlatformBuf(stack_buf, from_dir, to_path, .posix, false);
    }
    const buf = bun.handleOom(unsafe { bun.default_allocator.alloc(u8, needed) });
    heap_buf.* = buf;
    return bun.path.relativePlatformBuf(buf, from_dir, to_path, .posix, false);
}

pub const ParseTask = bun.bundle_v2.ParseTask;
