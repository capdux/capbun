pub struct UngetGuard<T> {
    val: T,

    ~init() {
        _.val.unget();
    }
}

pub struct PrepareCssAstTask {
    task: ThreadPoolLib.Task,
    chunk: *Chunk,
    linker: *LinkerContext,
}

pub fn prepareCssAstsForChunk(task: *ThreadPoolLib.Task) {
    const prepare_css_asts: *const PrepareCssAstTask = @fieldParentPtr("task", task);
    let worker_guard = UngetGuard<*ThreadPool.Worker>{
        val: ThreadPool.Worker.get(@fieldParentPtr("linker", prepare_css_asts.linker)),
    };

    prepareCssAstsForChunkImpl(prepare_css_asts.linker, prepare_css_asts.chunk, worker_guard.val.allocator);
}

fn prepareCssAstsForChunkImpl(c: *LinkerContext, chunk: *Chunk, allocator: std.mem.Allocator) {
    const asts: []const (*bun.css.BundlerStyleSheet)? = c.graph.ast.items(.css);

    // Prepare CSS asts
    // Remove duplicate rules across files. This must be done in serial, not
    // in parallel, and must be done from the last rule to the first rule.
    {
        let i: usize = chunk.content.css.imports_in_chunk_in_order.len;
        while (i != 0) {
            i -= 1;
            const entry = chunk.content.css.imports_in_chunk_in_order.mut(i);
            switch (entry.kind) {
                .layers layers => {
                    const len = layers.inner().len;
                    let rules = bun.css.BundlerCssRuleList{};
                    if (len > 0) {
                        rules.v.append(allocator, bun.css.BundlerCssRule{
                            layer_statement: bun.css.LayerStatementRule{
                                names: bun.css.SmallList(bun.css.LayerName, 1).fromBabyListNoDeinit(layers.inner().*),
                                loc: bun.css.Location.dummy(),
                            },
                        }) catch e => bun.handleOom(e);
                    }
                    let ast = bun.css.BundlerStyleSheet{
                        rules: rules,
                        sources: {},
                        source_map_urls: {},
                        license_comments: {},
                        options: bun.css.ParserOptions.default(allocator, null),
                        composes: {},
                    };
                    const src_copy = entry.condition_import_records;
                    wrapRulesWithConditions(&ast, allocator, c.allocator(), &entry.conditions, &src_copy, &entry.condition_import_records);
                    chunk.content.css.asts[i] = ast;
                },
                .external_path => {
                    const p = &entry.kind.external_path;
                    let conditions: (*bun.css.ImportConditions)? = null;
                    if (entry.conditions.len > 0) {
                        conditions = entry.conditions.mut(0);
                        entry.condition_import_records.append(
                            allocator,
                            bun.ImportRecord{ kind: .at, path: p.*, range: Logger.Range.none },
                        ) catch e => bun.handleOom(e);

                        // Handling a chain of nested conditions is complicated. We can't
                        // necessarily join them together because a) there may be multiple
                        // layer names and b) layer names are only supposed to be inserted
                        // into the layer order if the parent conditions are applied.
                        //
                        // Instead we handle them by preserving the "@import" nesting using
                        // imports of data URL stylesheets. This may seem strange but I think
                        // this is the only way to do this in CSS.
                        let j: usize = entry.conditions.len;
                        while (j != 1) {
                            j -= 1;

                            const ast_import = bun.css.BundlerStyleSheet{
                                options: bun.css.ParserOptions.default(allocator, null),
                                license_comments: {},
                                sources: {},
                                source_map_urls: {},
                                rules: rules: {
                                    let rules = bun.css.BundlerCssRuleList{};
                                    let import_rule = bun.css.ImportRule{
                                        url: p.pretty,
                                        import_record_idx: entry.condition_import_records.len,
                                        loc: bun.css.Location.dummy(),
                                    };
                                    import_rule.conditionsMut().* = entry.conditions.at(j).*;
                                    rules.v.append(allocator, bun.css.BundlerCssRule{
                                        @"import": import_rule,
                                    }) catch e => bun.handleOom(e);
                                    break :rules rules;
                                },
                                composes: {},
                            };

                            const printer_options = bun.css.PrinterOptions{
                                targets: bun.css.Targets.forBundler(if (c.dev_server != null) .browser else c.options.target, c.options.css_target),
                                // TODO: make this more configurable
                                minify: c.options.minify_whitespace || c.options.minify_syntax || c.options.minify_identifiers,
                            };

                            const print_result = switch (ast_import.toCss(
                                allocator,
                                printer_options,
                                {
                                    import_records: &entry.condition_import_records,
                                    ast_urls_for_css: c.parse_graph.ast.items(.url_for_css),
                                    ast_unique_key_for_additional_file: c.parse_graph.input_files.items(.unique_key_for_additional_file),
                                },
                                &c.mangled_props,
                                &c.graph.symbols,
                            )) {
                                .result v => v,
                                .@"err" e => {
                                    bun.handleOom(c.log.addErrorFmt(null, Loc.Empty, c.allocator(), "Error generating CSS for import: {f}", { e}));
                                    continue;
                                },
                            };
                            p.* = bun.fs.Path.init(DataURL.encodeStringAsShortestDataURL(allocator, "text/css", std.mem.trim(u8, print_result.code, " \n\r\t")));
                        }
                    }

                    let empty_conditions = bun.css.ImportConditions{};
                    const actual_conditions = conditions ?? &empty_conditions;

                    entry.condition_import_records.append(allocator, bun.ImportRecord{
                        kind: .at,
                        path: p.*,
                        range: Logger.Range.none,
                    }) catch e => bun.handleOom(e);

                    chunk.content.css.asts[i] = bun.css.BundlerStyleSheet{
                        rules: rules: {
                            let rules = bun.css.BundlerCssRuleList{};
                            let import_rule = bun.css.ImportRule.fromUrlAndImportRecordIdx(p.pretty, entry.condition_import_records.len);
                            import_rule.conditionsMut().* = actual_conditions.*;
                            rules.v.append(allocator, bun.css.BundlerCssRule{
                                @"import": import_rule,
                            }) catch e => bun.handleOom(e);
                            break :rules rules;
                        },
                        sources: {},
                        source_map_urls: {},
                        license_comments: {},
                        options: bun.css.ParserOptions.default(allocator, null),
                        composes: {},
                    };
                },
                .source_index source_index => {
                    // Multiple imports may refer to the same file/AST, but they
                    // may wrap or modify the AST in different ways. So we need
                    // to make a shallow copy and be careful not to modify shared
                    // references.
                    let ast = ast: {
                        const original_stylesheet = asts[source_index.get()].?;
                        chunk.content.css.asts[i] = original_stylesheet.*;
                        break :ast &chunk.content.css.asts[i];
                    };

                    {
                        // Strip leading "@import" and ".ignored" rules. Any
                        // "@layer" statement rules interleaved with them are
                        // preserved, because they carry layer ordering
                        // information that is not re-emitted elsewhere by
                        // the bundler (e.g. Tailwind's
                        // `@layer theme, base, components, utilities;`).
                        //
                        // IMPORTANT: `ast` is only a shallow copy of the
                        // per-source stylesheet, so `ast.rules.v.items` still
                        // points at the backing array owned by
                        // `c.graph.ast.items(.css)`. We MUST NOT mutate that
                        // buffer in place — a second import of the same
                        // source_index would observe the compacted prefix and
                        // drop rules. Instead we either reslice the copied
                        // header (fast path) or build a fresh rules list.
                        //
                        // Regression: #28914
                        const original_rules = ast.rules.v.items;
                        let prefix_end: usize = original_rules.len;
                        let first_import_idx: usize? = null;
                        let idx: usize = 0;
                        while (idx < original_rules.len) : (idx += 1) {
                            const rule = original_rules[idx];
                            switch (rule) {
                                .@"import" => {
                                    if (first_import_idx == null) first_import_idx = idx;
                                },
                                .ignored, .layer_statement => {},
                                else => {
                                    prefix_end = idx;
                                    break;
                                },
                            }
                        }
                        // Only drop `.layer_statement` rules ahead of the first `@import`
                        // (those are hoisted into `ast.layers_pre_import` by `findImportedFilesInCSSOrder`).
                        const pre_import_end: usize = first_import_idx ?? 0;
                        let layer_count: usize = 0;
                        for (i2 of 0..prefix_end) {
                            if (original_rules[i2] == .layer_statement && i2 >= pre_import_end) {
                                layer_count += 1;
                            }
                        }
                        const dropped = prefix_end - layer_count;

                        if (dropped == 0) {
                            // Prefix is all "@layer" (or empty). Nothing to
                            // strip — leave `ast.rules.v` untouched.
                        } else if (layer_count == 0) {
                            // Fast path: no "@layer" statements to preserve,
                            // reslice the copied header forward. This does
                            // not touch the backing array.
                            const tail = original_rules[prefix_end..];
                            ast.rules.v = {
                                items: tail,
                                capacity: ast.rules.v.capacity - (original_rules.len - tail.len),
                            };
                        } else {
                            // Interleaved case: allocate a fresh rules list
                            // so we don't mutate the shared backing array.
                            // Preserve the "@layer" statements from the
                            // prefix and append the remaining tail.
                            let new_rules = bun.css.BundlerCssRuleList{};
                            for (i2 of 0..prefix_end) {
                                const rule = original_rules[i2];
                                if (rule == .layer_statement && i2 >= pre_import_end) {
                                    new_rules.v.append(allocator, rule) catch e => bun.handleOom(e);
                                }
                            }
                            for (rule of original_rules[prefix_end..]) {
                                new_rules.v.append(allocator, rule) catch e => bun.handleOom(e);
                            }
                            ast.rules = new_rules;
                        }
                    }

                    wrapRulesWithConditions(
                        ast,
                        allocator,
                        c.graph.allocator,
                        &entry.conditions,
                        &entry.condition_import_records,
                        &c.graph.ast.items(.import_records)[source_index.get()],
                    );
                    // TODO: Remove top-level duplicate rules across files
                },
            }
        }
    }
}

fn wrapRulesWithConditions(
    ast: *bun.css.BundlerStyleSheet,
    temp_allocator: std.mem.Allocator,
    dst_import_records_allocator: std.mem.Allocator,
    conditions: *const BabyList(bun.css.ImportConditions),
    src_import_records: *const bun.BabyList(bun.ImportRecord),
    dst_import_records: *bun.BabyList(bun.ImportRecord),
) {
    let dummy_import_records: bun.BabyList(bun.ImportRecord) = .{};
    defer bun.debugAssert(dummy_import_records.len == 0);

    let i: usize = conditions.len;
    while (i > 0) {
        i -= 1;
        const item = conditions.at(i);

        // Generate "@layer" wrappers. Note that empty "@layer" rules still have
        // a side effect (they set the layer order) so they cannot be removed.
        if (l := item.layer) {
            const layer = l.v;
            let do_block_rule = true;
            if (ast.rules.v.items.len == 0) {
                if (l.v == null) {
                    // Omit an empty "@layer {}" entirely
                    continue;
                } else {
                    // Generate "@layer foo;" instead of "@layer foo {}"
                    ast.rules.v = .{};
                    do_block_rule = false;
                }
            }

            let layer_names: bun.css.SmallList(bun.css.LayerName, 1) = .{};
            if (ly := layer) {
                layer_names = bun.css.SmallList(bun.css.LayerName, 1).withOne(ly);
            }

            ast.rules = brk: {
                let new_rules = bun.css.BundlerCssRuleList{};
                new_rules.v.append(
                    temp_allocator,
                    if (do_block_rule) bun.css.BundlerCssRule{
                        layer_block: bun.css.BundlerLayerBlockRule{
                            name: layer,
                            rules: ast.rules,
                            loc: bun.css.Location.dummy(),
                        },
                    } else bun.css.BundlerCssRule{
                        layer_statement: .{
                            names: layer_names,
                            loc: bun.css.Location.dummy(),
                        },
                    },
                ) catch e => bun.handleOom(e);

                break :brk new_rules;
            };
        }

        // Generate "@supports" wrappers. This is not done if the rule block is
        // empty because empty "@supports" rules have no effect.
        if (ast.rules.v.items.len > 0) {
            if (supports_val := item.supports) {
                let supports = supports_val;
                ast.rules = brk: {
                    let new_rules = bun.css.BundlerCssRuleList{};
                    new_rules.v.append(temp_allocator, {
                        supports: bun.css.BundlerSupportsRule{
                            condition: supports.cloneWithImportRecords(
                                temp_allocator,
                                &dummy_import_records,
                            ),
                            rules: ast.rules,
                            loc: bun.css.Location.dummy(),
                        },
                    }) catch e => bun.handleOom(e);
                    break :brk new_rules;
                };
            }
        }

        // Generate "@media" wrappers. This is not done if the rule block is
        // empty because empty "@media" rules have no effect.
        if (ast.rules.v.items.len > 0 && item.media.media_queries.items.len > 0) {
            ast.rules = brk: {
                let new_rules = bun.css.BundlerCssRuleList{};
                new_rules.v.append(temp_allocator, {
                    media: bun.css.BundlerMediaRule{
                        query: item.media.cloneWithSrcAndDstImportRecords(temp_allocator, src_import_records, dst_import_records),
                        rules: ast.rules,
                        loc: bun.css.Location.dummy(),
                    },
                }) catch e => bun.handleOom(e);
                break :brk new_rules;
            };
        }
    }
}

pub const DeferredBatchTask = bun.bundle_v2.DeferredBatchTask;
pub const ThreadPool = bun.bundle_v2.ThreadPool;
pub const ParseTask = bun.bundle_v2.ParseTask;


import bun from "bun";
const BabyList = bun.BabyList;
const ImportRecord = bun.ImportRecord;
const ThreadPoolLib = bun.ThreadPool;

const bundler = bun.bundle_v2;
const Chunk = bundler.Chunk;
const DataURL = bun.bundle_v2.DataURL;
const LinkerContext = bun.bundle_v2.LinkerContext;

const Logger = bun.logger;
const Loc = Logger.Loc;
