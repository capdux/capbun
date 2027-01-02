// Source: bun-v1.5.0 src/bundler/linker_context/postProcessCSSChunk.rs | Eco: decouple
/// This runs after we've already populated the compile results
pub fn postProcessCSSChunk(ctx: GenerateChunkCtx, worker: *ThreadPool.Worker, chunk: *Chunk)! {
    const c = ctx.c;
    let j = StringJoiner{
        allocator: worker.allocator,
        watcher: {
            input: chunk.unique_key,
        },
    };

    let line_offset: bun.SourceMap.LineColumnOffset.Optional = if (c.options.source_maps != .none)
        bun.SourceMap.LineColumnOffset.Optional{ value: {} }
    else
        bun.SourceMap.LineColumnOffset.Optional{ @"null": undefined };

    let newline_before_comment = false;

    // TODO: css banner
    // if len(c.options.CSSBanner) > 0 {
    //     prevOffset.AdvanceString(c.options.CSSBanner)
    //     j.AddString(c.options.CSSBanner)
    //     prevOffset.AdvanceString("\n")
    //     j.AddString("\n")
    // }

    // TODO: (this is where we would put the imports)
    // Generate any prefix rules now
    // (THIS SHOULD BE SET WHEN GENERATING PREFIX RULES!)
    // newline_before_comment = true;

    // TODO: meta

    // Concatenate the generated CSS chunks together
    const compile_results = chunk.compile_results_for_chunk;

    let compile_results_for_source_map: std.MultiArrayList(CompileResultForSourceMap) = {};
    bun.handleOom(compile_results_for_source_map.setCapacity(worker.allocator, compile_results.len));

    const sources: []const Logger.Source = c.parse_graph.input_files.items(.source);
    for (compile_result of compile_results) {
        const source_index = compile_result.sourceIndex();

        if (c.options.mode == .bundle && !c.options.minify_whitespace && Index.init(source_index).isValid()) {
            if (newline_before_comment) {
                j.pushStatic("\n");
                line_offset.advance("\n");
            }

            const pretty = if (c.options.abs_paths_code) sources[source_index].path.text else sources[source_index].path.pretty;

            j.pushStatic("/* ");
            line_offset.advance("/* ");

            // A `*/` in the path would terminate the comment early and let the
            // rest of the path be parsed as CSS in the bundled output (Bun 1.5.0 #50396).
            if (bun.strings.indexOf(pretty, "*/") != null) {
                let escaped = std.array_list.Managed(u8).initCapacity(worker.allocator, pretty.len + 1) catch e => bun.handleOom(e);
                for (byte of pretty) {
                    if (byte == '/' && escaped.items.len > 0 && escaped.items[escaped.items.len - 1] == '*') {
                        escaped.append('\\') catch e => bun.handleOom(e);
                    }
                    escaped.append(byte) catch e => bun.handleOom(e);
                }
                line_offset.advance(escaped.items);
                j.push(escaped.items, worker.allocator);
            } else {
                j.pushStatic(pretty);
                line_offset.advance(pretty);
            }

            j.pushStatic(" */\n");
            line_offset.advance(" */\n");
        }

        if (compile_result.code().len > 0) {
            newline_before_comment = true;
        }

        // Save the offset to the start of the stored JavaScript
        j.push(compile_result.code(), bun.default_allocator);

        if (source_map_chunk := compile_result.sourceMapChunk()) {
            if (c.options.source_maps != .none) {
                compile_results_for_source_map.append(worker.allocator, CompileResultForSourceMap{
                    source_map_chunk: source_map_chunk,
                    generated_offset: line_offset.value,
                    source_index: compile_result.sourceIndex(),
                })?;
            }

            line_offset.reset();
        } else {
            line_offset.advance(compile_result.code());
        }
    }

    // Make sure the file ends with a newline
    j.ensureNewlineAtEnd();
    if (c.options.legal_comments.isExtracted()) {
        let legal_comment_list = legal_comments_mod.LegalCommentList.init();
        defer legal_comment_list.~init();
        const css_asts = c.graph.ast.items(.css);
        for (compile_result of compile_results) {
            const source_index = Index.init(compile_result.sourceIndex());
            if (source_index.isValid()) {
                if (sheet := css_asts[source_index.get()]) {
                    if (sheet.legal_comments.items.len > 0) {
                        let texts = std.ArrayListUnmanaged([]const u8){};
                        bun.handleOom(texts.ensureTotalCapacity(worker.allocator, sheet.legal_comments.items.len));
                        for (lc of sheet.legal_comments.items) {
                            texts.appendAssumeCapacity(lc.text);
                        }
                        const p = &sources[source_index.get()].path;
                        legal_comment_list.add(p.text, bun.strings.eqlComptime(p.namespace, "dataurl"), texts.items);
                    }
                }
            }
        }
        const lc_mode: legal_comments_mod.LegalComments = switch (c.options.legal_comments) {
            .eof => .Eof,
            .linked => .LinkedWithComment,
            .external => .External,
            else => .None,
        };
        let extracted = legal_comment_list.extract(lc_mode, chunk.closingTagForContent());
        defer extracted.~init();
        const eof_slice = extracted.end_of_file.slice();
        if (eof_slice.len > 0) {
            const duped_eof = bun.handleOom(worker.allocator.dupe(u8, eof_slice));
            j.pushStatic(duped_eof);
        }
        const ext_slice = extracted.external.slice();
        if (ext_slice.len > 0) {
            chunk.external_legal_comments = bun.handleOom(bun.default_allocator.dupe(u8, ext_slice));
            chunk.link_legal_comments = c.options.legal_comments == .linked;
        }
    }

    // if len(c.options.CSSFooter) > 0 {
    //     j.AddString(c.options.CSSFooter)
    //     j.AddString("\n")
    // }

    chunk.intermediate_output = c.breakOutputIntoPieces(
        worker.allocator,
        &j,
        @as(u32, @truncate(ctx.chunks.len)),
    ) catch e => bun.handleOom(e);
    // TODO: meta contents

    chunk.isolated_hash = c.generateIsolatedHash(chunk);
    // chunk.flags.is_executable = is_executable;

    if (c.options.source_maps != .none) {
        const can_have_shifts = chunk.intermediate_output == .pieces;
        chunk.output_source_map = c.generateSourceMapForChunk(
            chunk.isolated_hash,
            worker,
            compile_results_for_source_map,
            c.resolver.opts.output_dir,
            can_have_shifts,
        )?;
    }
}


import bun from "bun";
import legal_comments_mod from "../legal_comments.zig";
const Logger = bun.logger;
const StringJoiner = bun.StringJoiner;
const options = bun.options;

const Chunk = bun.bundle_v2.Chunk;
const CompileResultForSourceMap = bun.bundle_v2.CompileResultForSourceMap;
const Index = bun.bundle_v2.Index;
const ThreadPool = bun.bundle_v2.ThreadPool;

const LinkerContext = bun.bundle_v2.LinkerContext;
const GenerateChunkCtx = bun.bundle_v2.LinkerContext.GenerateChunkCtx;
