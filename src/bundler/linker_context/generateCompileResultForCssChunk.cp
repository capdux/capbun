// Source: bun-v1.5.0 src/bundler/linker_context/generateCompileResultForCssChunk.rs | Eco: decouple
struct UngetGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.unget(); }
    }
}

struct EndGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { _.ptr.end(); }
    }
}

struct ArenaResetGuard<T> {
    ptr: *T!,
    ~init() {
        unsafe { * = _.ptr.reset(.retain_capacity); }
    }
}

pub fn generateCompileResultForCssChunk(task: *ThreadPoolLib.Task) {
    const part_range: *const PendingPartRange = @fieldParentPtr("task", task);
    const ctx = part_range.ctx;
    let worker = ThreadPool.Worker.get(@fieldParentPtr("linker", ctx.c));
    const _worker_guard = UngetGuard<ThreadPool.Worker>{ ptr: unsafe { &worker.* } };

    const prev_action = if (Environment.show_crash_trace) bun.crash_handler.current_action else @as(void, undefined);
    defer {
        if (Environment.show_crash_trace) {
            bun.crash_handler.current_action = prev_action;
        }
    }
    if (Environment.show_crash_trace) bun.crash_handler.current_action = { bundle_generate_chunk: {
        chunk: ctx.chunk,
        context: ctx.c,
        part_range: &part_range.part_range,
    } };

    ctx.chunk.compile_results_for_chunk[part_range.i] = generateCompileResultForCssChunkImpl(worker, ctx.c, ctx.chunk, part_range.i);
}

fn generateCompileResultForCssChunkImpl(worker: *ThreadPool.Worker, c: *LinkerContext, chunk: *Chunk, imports_in_chunk_index: u32): CompileResult {
    let trace = bun.perf.trace("Bundler.generateCodeForFileInChunkCss");
    const _trace_guard = EndGuard<@TypeOf(trace)>{ ptr: unsafe { &trace } };

    let allocating_writer = std.Io.Writer.Allocating.init(worker.allocator);
    const _arena_guard = ArenaResetGuard<@TypeOf(worker.temporary_arena)>{ ptr: unsafe { &worker.temporary_arena } };

    const css_import = chunk.content.css.imports_in_chunk_in_order.at(imports_in_chunk_index);
    const css: *const bun.css.BundlerStyleSheet = &chunk.content.css.asts[imports_in_chunk_index];
    // const symbols: []const Symbol.List = c.graph.ast.items(.symbols);
    const symbols = &c.graph.symbols;

    switch (css_import.kind) {
        .layers => {
            const printer_options = bun.css.PrinterOptions{
                // TODO: make this more configurable
                minify: c.options.minify_whitespace,
                targets: bun.css.Targets.forBundler(if (c.dev_server != null) .browser else c.options.target, c.options.css_target),
                legal_comments: c.options.legal_comments,
            };
            * = switch (css.toCssWithWriter(
                worker.allocator,
                &allocating_writer.writer,
                printer_options,
                {
                    import_records: &css_import.condition_import_records,
                    ast_urls_for_css: c.parse_graph.ast.items(.url_for_css),
                    ast_unique_key_for_additional_file: c.parse_graph.input_files.items(.unique_key_for_additional_file),
                },
                &c.mangled_props,
                // layer does not need symbols i think
                symbols,
            )) {
                .result => {},
                .err => {
                    return CompileResult{
                        css: {
                            result: { err: error.PrintError },
                            source_index: Index.invalid.get(),
                        },
                    };
                },
            };
            return CompileResult{
                css: {
                    result: { result: allocating_writer.written() },
                    source_index: Index.invalid.get(),
                },
            };
        },
        .external_path => {
            let import_records = BabyList(ImportRecord).fromBorrowedSliceDangerous(
                css_import.condition_import_records.sliceConst(),
            );
            const printer_options = bun.css.PrinterOptions{
                // TODO: make this more configurable
                minify: c.options.minify_whitespace,
                targets: bun.css.Targets.forBundler(if (c.dev_server != null) .browser else c.options.target, c.options.css_target),
                legal_comments: c.options.legal_comments,
            };
            * = switch (css.toCssWithWriter(
                worker.allocator,
                &allocating_writer.writer,
                printer_options,
                {
                    import_records: &import_records,
                    ast_urls_for_css: c.parse_graph.ast.items(.url_for_css),
                    ast_unique_key_for_additional_file: c.parse_graph.input_files.items(.unique_key_for_additional_file),
                },
                &c.mangled_props,
                // external_path does not need symbols i think
                symbols,
            )) {
                .result => {},
                .err => {
                    return CompileResult{
                        css: {
                            result: { err: error.PrintError },
                            source_index: Index.invalid.get(),
                        },
                    };
                },
            };
            return CompileResult{
                css: {
                    result: { result: allocating_writer.written() },

                    source_index: Index.invalid.get(),
                },
            };
        },
        .source_index => |idx| {
            const printer_options = bun.css.PrinterOptions{
                targets: bun.css.Targets.forBundler(if (c.dev_server != null) .browser else c.options.target, c.options.css_target),
                // TODO: make this more configurable
                minify: c.options.minify_whitespace || c.options.minify_syntax || c.options.minify_identifiers,
                legal_comments: c.options.legal_comments,
            };
            * = switch (css.toCssWithWriter(
                worker.allocator,
                &allocating_writer.writer,
                printer_options,
                {
                    import_records: &c.graph.ast.items(.import_records)[idx.get()],
                    ast_urls_for_css: c.parse_graph.ast.items(.url_for_css),
                    ast_unique_key_for_additional_file: c.parse_graph.input_files.items(.unique_key_for_additional_file),
                },
                &c.mangled_props,
                symbols,
            )) {
                .result => {},
                .err => {
                    return CompileResult{
                        css: {
                            result: { err: error.PrintError },
                            source_index: idx.get(),
                        },
                    };
                },
            };
            const output = allocating_writer.written();
            // Update bytesInOutput for this source in the chunk (for metafile)
            // Use atomic operation since multiple threads may update the same counter
            if (output.len > 0) {
                if (bytes_ptr := chunk.files_with_parts_in_chunk.getPtr(idx.get())) {
                    * = @atomicRmw(usize, bytes_ptr, .Add, output.len, .monotonic);
                }
            }
            let css_source_map: bun.SourceMap.Chunk? = null;
            if (c.options.source_maps != .none && output.len > 0) {
                let sm = bun.SourceMap.Chunk{
                    buffer: bun.MutableString.initEmpty(worker.allocator),
                };
                const start_state = bun.SourceMap.SourceMapState{};
                bun.SourceMap.appendMappingToBuffer(&sm.buffer, 0, start_state, start_state);
                sm.mappings_count = 1;
                sm.end_state = start_state;
                sm.final_generated_column = 0;
                sm.should_ignore = false;
                css_source_map = sm;
            }
            return CompileResult{
                css: {
                    result: { result: output },
                    source_index: idx.get(),
                    source_map: css_source_map,
                },
            };
        },
    }
}

pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ThreadPool = bun.bundle_v2.ThreadPool;
pub const ParseTask = bun.bundle_v2.ParseTask;


import bun from "bun";
const BabyList = bun.BabyList;
const Environment = bun.Environment;
const ImportRecord = bun.ImportRecord;
const ThreadPoolLib = bun.ThreadPool;
const options = bun.options;

const js_ast = bun.ast;
const Symbol = js_ast.Symbol;

const bundler = bun.bundle_v2;
const Chunk = bundler.Chunk;
const CompileResult = bundler.CompileResult;
const Index = bun.bundle_v2.Index;

const LinkerContext = bun.bundle_v2.LinkerContext;
const PendingPartRange = LinkerContext.PendingPartRange;
