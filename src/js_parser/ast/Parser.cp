pub enum ImportMetaGlobMode {
    leave_as_written,
    expand,
    expand_and_record,
}

pub struct ParserOptions {
    jsx: options.JSX.Pragma,
    ts: bool = false,
    keep_names: bool = true,
    ignore_dce_annotations: bool = false,
    keep_directives: bool = false,
    preserve_unused_imports_ts: bool = false,
    use_define_for_class_fields: bool = false,
    suppress_warnings_about_weird_code: bool = true,
    filepath_hash_for_hmr: u32 = 0,
    features: RuntimeFeatures = {},

    tree_shaking: bool = false,
    bundle: bool = false,
    code_splitting: bool = false,
    package_version: string = "",

    macro_context: *MacroContextType() = undefined,

    warn_about_unbundled_modules: bool = true,

    allow_unresolved: *const options.AllowUnresolved = &options.AllowUnresolved.default,

    module_type: options.ModuleType = .unknown,
    output_format: options.Format = .esm,
    legal_comments: options.LegalComments = .marked_inline,
    magic_comments: bool = false,

    transform_only: bool = false,

    /// Used for inlining the state of import.meta.main during visiting
    import_meta_main_value: bool? = null,
    lower_import_meta_main_for_node_js: bool = false,
    import_meta_glob: ImportMetaGlobMode = .leave_as_written,

    /// When using react fast refresh or server components, the framework is
    /// able to customize what import sources are used.
    framework: (*bun.bake.Framework)? = null,

    /// REPL mode: transforms code for interactive evaluation
    /// - Wraps lone object literals `{...}` in parentheses
    /// - Hoists variable declarations for REPL persistence
    /// - Wraps last expression in { value: expr } for result capture
    /// - Wraps code with await in async IIFE
    repl_mode: bool = false,

    fn hashForRuntimeTranspiler(hasher: *std.hash.Wyhash, did_use_jsx: bool) {
        bun.assert(!_.bundle);

        if (did_use_jsx) {
            if (_.jsx.parse) {
                _.jsx.hashForRuntimeTranspiler(hasher);
                // this holds the values for the jsx optimizaiton flags, which have both been removed
                // as the optimizations break newer versions of react, see https://github.com/oven-sh/bun/issues/11025
                const jsx_optimizations: [2]bool = [ false, false ];
                hasher.update(std.mem.asBytes(&jsx_optimizations));
            } else {
                hasher.update("NO_JSX");
            }
        }

        if (_.ts) {
            hasher.update("TS");
        } else {
            hasher.update("NO_TS");
        }

        if (_.ignore_dce_annotations) {
            hasher.update("no_dce");
        }

        _.features.hashForRuntimeTranspiler(hasher);
    }

    fn hashTestFeaturesForRuntimeTranspiler(hasher: *std.hash.Wyhash) {
        _.features.hashTestFeaturesForRuntimeTranspiler(hasher);
    }

    // Used to determine if `joinWithComma` should be called in `visitStmts`. We do this
    // to avoid changing line numbers too much to make source mapping more readable
    fn runtimeMergeAdjacentExpressionStatements(): bool {
        return _.bundle;
    }

    static fn init(jsx: options.JSX.Pragma, loader: options.Loader): ParserOptions {
        let opts = ParserOptions{
            ts: loader.isTypeScript(),
            jsx: jsx,
        };
        opts.jsx.parse = loader.isJSX();
        return opts;
    }
}

struct StmtAndPart {
    stmt: Stmt,
    part_idx: usize,
}

@packed struct PragmaState {
    seen_cjs: bool = false,
    seen_bytecode: bool = false,
}

pub struct Parser {
    pub const Options = ParserOptions;

    options: Options,
    lexer: js_lexer.Lexer,
    log: *logger.Log,
    source: *const logger.Source,
    define: *Define,
    allocator: Allocator,

    fn scanImports(*_, scan_pass: *ScanPassResult)! {
        if (_.options.ts && _.options.jsx.parse) {
            return _._scanImports(TSXImportScanner, scan_pass)?;
        } else if (_.options.ts) {
            return _._scanImports(TypeScriptImportScanner, scan_pass)?;
        } else if (_.options.jsx.parse) {
            return _._scanImports(JSXImportScanner, scan_pass)?;
        } else {
            return _._scanImports(JavaScriptImportScanner, scan_pass)?;
        }
    }

    fn _scanImports(*_, comptime ParserType: type, scan_pass: *ScanPassResult)! {
        let p: ParserType = undefined;

        ParserType.init(_.allocator, _.log, _.source, _.define, _.lexer, _.options, &p)?;
        p.import_records = &scan_pass.import_records;
        p.named_imports = &scan_pass.named_imports;

        // The problem with our scan pass approach is type-only imports.
        // We don't have accurate symbol counts.
        // So we don't have a good way to distinguish between a type-only import and not.
        if (comptime ParserType.parser_features.typescript) {
            p.parse_pass_symbol_uses = &scan_pass.used_symbols;
        }

        // Parse the file in the first pass, but do not bind symbols
        let opts = ParseStatementOptions{ is_module_scope: true };

        // Parsing seems to take around 2x as much time as visiting.
        // Which makes sense.
        // June 4: "Parsing took: 18028000"
        // June 4: "Rest of this took: 8003000"
        * = p.parseStmtsUpTo(js_lexer.T.t_end_of_file, &opts) catch e => {
            if (e == error.StackOverflow) {
                // The lexer location won't be totally accurate, but it's kind of helpful.
                p.log.addError(p.source, p.lexer.loc(), "Maximum call stack size exceeded")?;
                return;
            }
            return e;
        };

        //
        if (comptime ParserType.parser_features.typescript) {
            for (*import_record of scan_pass.import_records.items) {
                // Mark everything as unused
                // Except:
                // - export * as ns from 'foo';
                // - export * from 'foo';
                // - import 'foo';
                // - import("foo")
                // - require("foo")
                import_record.flags.is_unused = import_record.flags.is_unused ||
                    (import_record.kind == .stmt &&
                        !import_record.flags.was_originally_bare_import &&
                        !import_record.flags.calls_runtime_re_export_fn);
            }

            let iter = scan_pass.used_symbols.iterator();
            while (entry := iter.next()) {
                const val = entry.value_ptr;
                if (val.used) {
                    scan_pass.import_records.items[val.import_record_index].flags.is_unused = false;
                }
            }
        }

        // Symbol use counts are unavailable
        // So we say "did we parse any JSX?"
        // if yes, just automatically add the import so that .bun knows to include the file.
        if (_.options.jsx.parse && p.needs_jsx_import) {
            * = p.addImportRecord(
                .require,
                logger.Loc{ start: 0 },
                p.options.jsx.importSource(),
            );
            // Ensure we have both classic and automatic
            // This is to handle cases where they use fragments in the automatic runtime
            * = p.addImportRecord(
                .require,
                logger.Loc{ start: 0 },
                p.options.jsx.classic_import_source,
            );
        }

        scan_pass.approximate_newline_count = p.lexer.approximate_newline_count;
    }

    fn toLazyExportAST(*_, expr: Expr, comptime runtime_api_call: []const u8, symbols: Symbol.List): js_ast.Result! {
        let p: JavaScriptParser = undefined;
        JavaScriptParser.init(_.allocator, _.log, _.source, _.define, _.lexer, _.options, &p)?;
        const _lexer_guard = DeinitGuard<js_lexer.Lexer>{ ptr: &p.lexer };

        p.lexer.track_comments = _.options.features.minify_identifiers;
        // Instead of doing "should_fold_typescript_constant_expressions or features.minify_syntax"
        // Let's enable this flag file-wide
        if (p.options.features.minify_syntax ||
            p.options.features.inlining)
        {
            p.should_fold_typescript_constant_expressions = true;
        }

        // If we added to `p.symbols` it's going to fuck up all the indices
        // in the `symbols` array.
        bun.assert(p.symbols.items.len == 0);
        let symbols_ = symbols;
        p.symbols = symbols_.moveToListManaged(p.allocator);

        p.prepareForVisitPass()?;

        let final_expr = expr;

        // Optionally call a runtime API function to transform the expression
        if (runtime_api_call.len > 0) {
            let args = p.allocator.alloc(Expr, 1)?;
            args[0] = expr;
            final_expr = p.callRuntime(expr.loc, runtime_api_call, args);
        }

        const ns_export_part = js_ast.Part{
            can_be_removed_if_unused: true,
        };

        let stmts = p.allocator.alloc(js_ast.Stmt, 1)?;
        stmts[0] = Stmt{
            data: {
                s_lazy_export: brk: {
                    const data = p.allocator.create(Expr.Data)?;
                    data.* = final_expr.data;
                    break :brk data;
                },
            },
            loc: expr.loc,
        };
        const part = js_ast.Part{
            stmts: stmts,
            symbol_uses: p.symbol_uses,
        };
        p.symbol_uses = {};
        let parts = ListManaged(js_ast.Part).initCapacity(p.allocator, 2)?;
        parts.appendSliceAssumeCapacity(&.{ ns_export_part, part });

        const exports_kind: js_ast.ExportsKind = brk: {
            if (expr.data == .e_undefined) {
                if (strings.eqlComptime(_.source.path.name.ext, ".cjs")) break :brk .cjs;
                if (strings.eqlComptime(_.source.path.name.ext, ".mjs")) break :brk .esm;
            }
            break :brk .none;
        };
        return { ast: p.toAST(&parts, exports_kind, .none, "", stmts[0..0])? };
    }

    fn parse(*_): js_ast.Result! {
        if (comptime Environment.isWasm) {
            _.options.ts = true;
            _.options.jsx.parse = true;
            return _._parse(TSXParser)?;
        }

        if (_.options.ts && _.options.jsx.parse) {
            return _._parse(TSXParser)?;
        } else if (_.options.ts) {
            return _._parse(TypeScriptParser)?;
        } else if (_.options.jsx.parse) {
            return _._parse(JSXParser)?;
        } else {
            return _._parse(JavaScriptParser)?;
        }
    }

    fn analyze(*_, context: *!, callback: *const fn (*!, *TSXParser, []js_ast.Part) anyerror!void)! {
        _.source.checkParseableLen(_.log, "File")?;
        let p: TSXParser = undefined;
        TSXParser.init(_.allocator, _.log, _.source, _.define, _.lexer, _.options, &p)?;

        const _lexer_guard = DeinitGuard<js_lexer.Lexer>{ ptr: &p.lexer };

        // Consume a leading hashbang comment
        let hashbang: string = "";
        if (p.lexer.token == .t_hashbang) {
            hashbang = p.lexer.identifier;
            p.lexer.next()?;
        }

        // Parse the file in the first pass, but do not bind symbols
        let opts = ParseStatementOptions{ is_module_scope: true };
        let parse_tracer = bun.perf.trace("JSParser.parse");

        const stmts = p.parseStmtsUpTo(js_lexer.T.t_end_of_file, &opts) catch e => {
            if (comptime Environment.isWasm) {
                Output.print("JSParser.parse: caught error {s} at location: {d}\n", .{ @errorName(e), p.lexer.loc().start });
                p.log.print(Output.writer()) catch {};
            }
            return e;
        };

        parse_tracer.end();

        if (_.log.errors > 0) {
            if (comptime Environment.isWasm) {
                // If the logger is backed by console.log, every print appends a newline.
                // so buffering is kind of mandatory here
                const WriterType = std.Io.GenericWriter(FakeWriter, anyerror, FakeWriter.writeAll);
                const writer: WriterType = {
                    context: FakeWriter{},
                };
                let buffered_writer = bun.deprecated.bufferedWriter(writer);
                const actual = buffered_writer.writer();
                for (msg of _.log.msgs.items) {
                    let m: logger.Msg = msg;
                    m.writeFormat(actual, true) catch {};
                }
                buffered_writer.flush() catch {};
            }
            return error.SyntaxError;
        }

        let visit_tracer = bun.perf.trace("JSParser.visit");
        p.prepareForVisitPass()?;

        let parts = ListManaged(js_ast.Part).init(p.allocator);
        const _parts_guard = DeinitGuard<ListManaged(js_ast.Part)>{ ptr: &parts };

        p.appendPart(&parts, stmts)?;
        visit_tracer.end();

        const analyze_tracer = bun.perf.trace("JSParser.analyze");
        callback(context, &p, parts.items)?;
        analyze_tracer.end();
    }

    fn _parse(*_, comptime ParserType: type): js_ast.Result! {
        _.source.checkParseableLen(_.log, "File")?;
        const prev_action = bun.crash_handler.current_action;
        defer bun.crash_handler.current_action = prev_action;
        bun.crash_handler.current_action = { parse: _.source.path.text };

        let p: ParserType = undefined;
        const orig_error_count = _.log.errors;
        ParserType.init(_.allocator, _.log, _.source, _.define, _.lexer, _.options, &p)?;
        p.lexer.track_comments = _.options.features.minify_identifiers || _.options.legal_comments.isExtracted() || _.options.magic_comments;
        defer p.trivia.~init();

        if (p.options.features.hot_module_reloading) {
            bun.assert(!p.options.tree_shaking);
        }

        // Instead of doing "should_fold_typescript_constant_expressions or features.minify_syntax"
        // Let's enable this flag file-wide
        if (p.options.features.minify_syntax ||
            p.options.features.inlining)
        {
            p.should_fold_typescript_constant_expressions = true;
        }

        const _lexer_guard = DeinitGuard<js_lexer.Lexer>{ ptr: &p.lexer };

        let binary_expression_stack_heap = std.heap.stackFallback(42 * @sizeOf(ParserType.BinaryExpressionVisitor), bun.default_allocator);
        p.binary_expression_stack = std.array_list.Managed(ParserType.BinaryExpressionVisitor).initCapacity(
            binary_expression_stack_heap.get(),
            41, // one less in case of unlikely alignment between the stack buffer and reality
        ) catch unreachable; // stack allocation cannot fail
        const _bin_expr_guard = ClearAndFreeGuard<std.array_list.Managed(ParserType.BinaryExpressionVisitor)>{ ptr: &p.binary_expression_stack };

        let binary_expression_simplify_stack_heap = std.heap.stackFallback(48 * @sizeOf(SideEffects.BinaryExpressionSimplifyVisitor), bun.default_allocator);
        p.binary_expression_simplify_stack = std.array_list.Managed(SideEffects.BinaryExpressionSimplifyVisitor).initCapacity(
            binary_expression_simplify_stack_heap.get(),
            47,
        ) catch unreachable; // stack allocation cannot fail
        const _bin_expr_simplify_guard = ClearAndFreeGuard<std.array_list.Managed(SideEffects.BinaryExpressionSimplifyVisitor)>{ ptr: &p.binary_expression_simplify_stack };

        if (Environment.allow_assert) {
            unsafe {
                bun.assert(binary_expression_stack_heap.fixed_buffer_allocator.ownsPtr(@ptrCast(p.binary_expression_stack.items)));
                bun.assert(binary_expression_simplify_stack_heap.fixed_buffer_allocator.ownsPtr(@ptrCast(p.binary_expression_simplify_stack.items)));
            }
        }

        // defer {
        //     if (p.allocated_names_pool) |pool| {
        //         pool.data = p.allocated_names;
        //         pool.release();
        //         p.allocated_names_pool = null;
        //     }
        // }

        // Consume a leading hashbang comment
        let hashbang: string = "";
        if (p.lexer.token == .t_hashbang) {
            hashbang = p.lexer.identifier;
            p.lexer.next()?;
        }

        // Detect a leading "// @bun" pragma
        if (_.options.features.dont_bundle_twice) {
            if (pragma := _.hasBunPragma(hashbang.len > 0)) {
                return js_ast.Result{
                    already_bundled: pragma,
                };
            }
        }

        // We must check the cache only after we've consumed the hashbang and leading // @bun pragma
        // We don't want to ever put files with `// @bun` into this cache, as that would be wasteful.
        if (comptime Environment.isNative && bun.FeatureFlags.runtime_transpiler_cache) {
            const runtime_transpiler_cache: (*bun.jsc.RuntimeTranspilerCache)? = p.options.features.runtime_transpiler_cache;
            if (cache := runtime_transpiler_cache) {
                if (cache.get(p.source, &p.options, p.define, p.options.jsx.parse && (!p.source.path.isNodeModule() || p.source.path.isJSXFile()))) {
                    return js_ast.Result{
                        cached: undefined,
                    };
                }
            }
        }

        // Parse the file in the first pass, but do not bind symbols
        let opts = ParseStatementOptions{ is_module_scope: true };
        let parse_tracer = bun.perf.trace("JSParser.parse");

        // Parsing seems to take around 2x as much time as visiting.
        // Which makes sense.
        // June 4: "Parsing took: 18028000"
        // June 4: "Rest of this took: 8003000"
        const parsed_stmts = p.parseStmtsUpTo(js_lexer.T.t_end_of_file, &opts) catch e => {
            parse_tracer.end();
            if (e == error.StackOverflow) {
                // The lexer location won't be totally accurate, but it's kind of helpful.
                p.log.addError(p.source, p.lexer.loc(), "Maximum call stack size exceeded")?;

                // Return a SyntaxError so that we reuse existing code for handling errors.
                return error.SyntaxError;
            }

            return e;
        };

        parse_tracer.end();

        // Halt parsing right here if there were any errors
        // This fixes various conditions that would cause crashes due to the AST being in an invalid state while visiting
        // In a number of situations, we continue to parsing despite errors so that we can report more errors to the user
        //   Example where NOT halting causes a crash: A TS enum with a number literal as a member name
        //     https://discord.com/channels/876711213126520882/876711213126520885/1039325382488371280
        if (_.log.errors > orig_error_count) {
            return error.SyntaxError;
        }

        // `keep_directives` leaves each directive where it is written.
        const split_res = if (p.options.keep_directives)
            SplitDirectivePrologueResult{ directives: parsed_stmts[0..0], stmts: parsed_stmts }
        else
            splitDirectivePrologue(p.allocator, parsed_stmts);
        const directives = split_res.directives;
        const stmts = split_res.stmts;

        bun.crash_handler.current_action = { visit: _.source.path.text };

        let visit_tracer = bun.perf.trace("JSParser.visit");
        p.prepareForVisitPass()?;

        let before = ListManaged(js_ast.Part).init(p.allocator);
        const _before_guard = DeinitGuard<ListManaged(js_ast.Part)>{ ptr: &before };
        let hoisted_mocks = ListManaged(js_ast.Part).init(p.allocator);
        const _hoisted_mocks_guard = DeinitGuard<ListManaged(js_ast.Part)>{ ptr: &hoisted_mocks };
        let imports_after_hoisted_mocks = ListManaged(js_ast.Part).init(p.allocator);
        const _imports_after_hoisted_mocks_guard = DeinitGuard<ListManaged(js_ast.Part)>{ ptr: &imports_after_hoisted_mocks };
        let after = ListManaged(js_ast.Part).init(p.allocator);
        const _after_guard = DeinitGuard<ListManaged(js_ast.Part)>{ ptr: &after };
        let parts = ListManaged(js_ast.Part).init(p.allocator);

        if (p.options.bundle) {
            // The bundler requires a part for generated module wrappers. This
            // part must be at the start as it is referred to by index.
            bun.handleOom(before.append(js_ast.Part{}));
        }

        // --inspect-brk
        if (p.options.features.set_breakpoint_on_first_line) {
            let debugger_stmts = p.allocator.alloc(Stmt, 1)?;
            debugger_stmts[0] = Stmt{
                data: { s_debugger: {} },
                loc: logger.Loc.Empty,
            };
            before.append(
                js_ast.Part{
                    stmts: debugger_stmts,
                },
            ) catch e => bun.handleOom(e);
        }

        // When "using" declarations appear at the top level, we change all TDZ
        // variables in the top-level scope into "var" so that they aren't harmed
        // when they are moved into the try/catch statement that lowering will
        // generate.
        //
        // This is necessary because exported function declarations must be hoisted
        // outside of the try/catch statement because they can be evaluated before
        // this module is evaluated due to ESM cross-file function hoisting. And
        // these function bodies might reference anything else in this scope, which
        // must still work when those things are moved inside a try/catch statement.
        //
        // Before:
        //
        //   using foo = get()
        //   export function fn() {
        //     return [foo, new Bar]
        //   }
        //   class Bar {}
        //
        // After ("fn" is hoisted, "Bar" is converted to "var"):
        //
        //   export function fn() {
        //     return [foo, new Bar]
        //   }
        //   try {
        //     var foo = get();
        //     var Bar = class {};
        //   } catch (_) {
        //     ...
        //   } finally {
        //     ...
        //   }
        //
        // This is also necessary because other code might be appended to the code
        // that we're processing and expect to be able to access top-level variables.
        p.will_wrap_module_in_try_catch_for_using = p.shouldLowerUsingDeclarations(stmts);

        // Bind symbols in a second pass over the AST. I started off doing this in a
        // single pass, but it turns out it's pretty much impossible to do this
        // correctly while handling arrow functions because of the grammar
        // ambiguities.
        //
        // Note that top-level lowered "using" declarations disable tree-shaking
        // because we only do tree-shaking on top-level statements and lowering
        // a top-level "using" declaration moves all top-level statements into a
        // nested scope.
        if (!p.options.tree_shaking || p.will_wrap_module_in_try_catch_for_using) {
            // When tree shaking is disabled, everything comes in a single part
            p.appendPart(&parts, stmts)?;
        } else {
            const asks_uses_test_api = Environment.isDebug || p.options.features.runtime_transpiler_cache != null;
            const mock_hoist_order = if (p.options.features.inject_jest_globals || asks_uses_test_api)
                p.planMockHoisting(stmts)
            else
                null;

            // Preprocess TypeScript enums to improve code generation. Otherwise
            // uses of an enum before that enum has been declared won't be inlined:
            //
            //   console.log(Foo.FOO) // We want "FOO" to be inlined here
            //   const enum Foo { FOO = 0 }
            //
            // The TypeScript compiler itself contains code with this pattern, so
            // it's important to implement this optimization.

            let preprocessed_enums: std.ArrayListUnmanaged([]js_ast.Part) = {};
            let preprocessed_enum_i: usize = 0;
            if (p.scopes_in_order_for_enum.count() > 0) {
                for (*stmt of stmts) {
                    if (stmt.data == .s_enum) {
                        const old_scopes_in_order = p.scope_order_to_visit;
                        defer p.scope_order_to_visit = old_scopes_in_order;

                        p.scope_order_to_visit = p.scopes_in_order_for_enum.get(stmt.loc).?;

                        let enum_parts = ListManaged(js_ast.Part).init(p.allocator);
                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.appendAssumeCapacity(stmt);
                        p.appendPart(&enum_parts, sliced.items)?;
                        preprocessed_enums.append(p.allocator, enum_parts.items)?;
                    }
                }
            }

            // When tree shaking is enabled, each top-level statement is potentially a separate part.
            let stmt_i: usize = 0;
            while (stmt_i < stmts.len) : (stmt_i += 1) {
                const stmt = stmts[stmt_i];
                if (order := mock_hoist_order) {
                    const moved_parts: (*ListManaged(js_ast.Part))? = switch (order[stmt_i]) {
                        .BeforeHoisted => &before,
                        .Hoisted => &hoisted_mocks,
                        .LoweredImport => &imports_after_hoisted_mocks,
                        .InPlace => null,
                    };
                    if (dst := moved_parts) {
                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.items.len = 1;
                        sliced.items[0] = stmt;
                        p.appendPart(dst, sliced.items)?;
                        continue;
                    }
                }
                switch (stmt.data) {
                    .s_local local => {
                        if (local.decls.len > 1) {
                            for (decl of local.decls.slice()) {
                                let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                                sliced.items.len = 1;
                                let _local = local.*;
                                _local.decls = .initOne(p.allocator, decl)?;
                                sliced.items[0] = p.s(_local, stmt.loc);
                                p.appendPart(&parts, sliced.items)?;
                            }
                        } else {
                            let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                            sliced.items.len = 1;
                            sliced.items[0] = stmt;
                            p.appendPart(&parts, sliced.items)?;
                        }
                    },
                    .s_import, .s_export_from, .s_export_star => {
                        const parts_list = if (p.options.bundle)
                            // Move imports (and import-like exports) to the top of the file to
                            // ensure that if they are converted to a require() call, the effects
                            // will take place before any other statements are evaluated.
                            &before
                        else
                            // If we aren't doing any format conversion, just keep these statements
                            // inline where they were. Exports are sorted so order doesn't matter:
                            // https://262.ecma-international.org/6.0/#sec-module-namespace-exotic-objects.
                            // However, this is likely an aesthetic issue that some people will
                            // complain about. In addition, there are code transformation tools
                            // such as TypeScript and Babel with bugs where the order of exports
                            // in the file is incorrectly preserved instead of sorted, so preserving
                            // the order of exports ourselves here may be preferable.
                            &parts;

                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.items.len = 1;
                        sliced.items[0] = stmt;
                        p.appendPart(parts_list, sliced.items)?;
                    },

                    .s_class cls => {
                        // Move class export statements to the top of the file if we can
                        // This automatically resolves some cyclical import issues
                        // https://github.com/kysely-org/kysely/issues/412
                        const should_move = !p.options.bundle && cls.class.canBeMoved();

                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.items.len = 1;
                        sliced.items[0] = stmt;
                        p.appendPart(&parts, sliced.items)?;

                        if (should_move) {
                            before.append(parts.getLast()) catch unreachable;
                            parts.items.len -= 1;
                        }
                    },
                    .s_export_default value => {
                        // We move export default statements when we can
                        // This automatically resolves some cyclical import issues in packages like luxon
                        // https://github.com/oven-sh/bun/issues/1961
                        const should_move = !p.options.bundle && value.canBeMoved();
                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.items.len = 1;
                        sliced.items[0] = stmt;
                        p.appendPart(&parts, sliced.items)?;

                        if (should_move) {
                            before.append(parts.getLast()) catch unreachable;
                            parts.items.len -= 1;
                        }
                    },
                    .s_enum => {
                        parts.appendSlice(preprocessed_enums.items[preprocessed_enum_i])?;
                        preprocessed_enum_i += 1;

                        const enum_scope_count = p.scopes_in_order_for_enum.get(stmt.loc).?.len;
                        p.scope_order_to_visit = p.scope_order_to_visit[enum_scope_count..];
                    },
                    else => {
                        let sliced = ListManaged(Stmt).initCapacity(p.allocator, 1)?;
                        sliced.appendAssumeCapacity(stmt);
                        p.appendPart(&parts, sliced.items)?;
                    },
                }
            }
        }

        visit_tracer.end();

        // If there were errors while visiting, also halt here
        if (_.log.errors > orig_error_count) {
            return error.SyntaxError;
        }

        let postvisit_tracer = bun.perf.trace("JSParser.postvisit");
        const _postvisit_guard = EndGuard<@TypeOf(postvisit_tracer)>{ ptr: &postvisit_tracer };

        let uses_dirname = p.symbols.items[p.dirname_ref.innerIndex()].use_count_estimate > 0;
        let uses_filename = p.symbols.items[p.filename_ref.innerIndex()].use_count_estimate > 0;

        // Handle dirname and filename at bundle-time
        // We always inject it at the top of the module
        //
        // This inlines
        //
        //    var __dirname = "foo/bar"
        //    var __filename = "foo/bar/baz.js"
        //
        if (p.options.bundle || !p.options.features.commonjs_at_runtime) {
            if (uses_dirname || uses_filename) {
                const count = @as(usize, @intFromBool(uses_dirname)) + @as(usize, @intFromBool(uses_filename));
                let declared_symbols = DeclaredSymbol.List.initCapacity(p.allocator, count) catch unreachable;
                let decls = p.allocator.alloc(G.Decl, count) catch unreachable;
                if (uses_dirname) {
                    decls[0] = {
                        binding: p.b(B.Identifier{ ref: p.dirname_ref }, logger.Loc.Empty),
                        value: p.newExpr(
                            E.String{
                                data: p.source.path.name.dir,
                            },
                            logger.Loc.Empty,
                        ),
                    };
                    declared_symbols.appendAssumeCapacity({ ref: p.dirname_ref, is_top_level: true });
                }
                if (uses_filename) {
                    decls[@as(usize, @intFromBool(uses_dirname))] = {
                        binding: p.b(B.Identifier{ ref: p.filename_ref }, logger.Loc.Empty),
                        value: p.newExpr(
                            E.String{
                                data: p.source.path.text,
                            },
                            logger.Loc.Empty,
                        ),
                    };
                    declared_symbols.appendAssumeCapacity({ ref: p.filename_ref, is_top_level: true });
                }

                let part_stmts = p.allocator.alloc(Stmt, 1) catch unreachable;
                part_stmts[0] = p.s(S.Local{
                    kind: .k_var,
                    decls: Decl.List.fromOwnedSlice(decls),
                }, logger.Loc.Empty);
                before.append(js_ast.Part{
                    stmts: part_stmts,
                    declared_symbols: declared_symbols,
                    tag: .dirname_filename,
                }) catch unreachable;
                uses_dirname = false;
                uses_filename = false;
            }
        }

        // This is a workaround for broken module environment checks in packages like lodash-es
        // https://github.com/lodash/lodash/issues/5660
        let force_esm = false;

        if (p.shouldUnwrapCommonJSToESM()) {
            if (p.imports_to_convert_from_require.items.len > 0) {
                const all_stmts = p.allocator.alloc(Stmt, p.imports_to_convert_from_require.items.len) catch unreachable;
                before.ensureUnusedCapacity(p.imports_to_convert_from_require.items.len) catch unreachable;

                let remaining_stmts = all_stmts;

                for (deferred_import of p.imports_to_convert_from_require.items) {
                    let import_part_stmts = remaining_stmts[0..1];
                    remaining_stmts = remaining_stmts[1..];

                    bun.handleOom(p.module_scope.generated.append(p.allocator, deferred_import.namespace.ref.?));

                    import_part_stmts[0] = Stmt.alloc(
                        S.Import,
                        S.Import{
                            star_name_loc: deferred_import.namespace.loc,
                            import_record_index: deferred_import.import_record_id,
                            namespace_ref: deferred_import.namespace.ref.?,
                        },
                        deferred_import.namespace.loc,
                    );
                    let declared_symbols = DeclaredSymbol.List.initCapacity(p.allocator, 1) catch unreachable;
                    declared_symbols.appendAssumeCapacity({ ref: deferred_import.namespace.ref.?, is_top_level: true });
                    before.appendAssumeCapacity({
                        stmts: import_part_stmts,
                        declared_symbols: declared_symbols,
                        tag: .import_to_convert_from_require,
                        // This part has a single symbol, so it may be removed if unused.
                        can_be_removed_if_unused: true,
                    });
                }
                bun.assert(remaining_stmts.len == 0);
            }

            if (p.commonjs_named_exports.count() > 0) {
                const export_refs = p.commonjs_named_exports.values();
                const export_names = p.commonjs_named_exports.keys();

                break_optimize: {
                    if (!p.commonjs_named_exports_deoptimized) {
                        let needs_decl_count: usize = 0;
                        for (*export_ref of export_refs) {
                            needs_decl_count += @as(usize, @intFromBool(export_ref.needs_decl));
                        }
                        // This is a workaround for packages which have broken ESM checks
                        // If they never actually assign to exports.foo, only check for it
                        // and the package specifies type "module"
                        // and the package uses ESM syntax
                        // We should just say
                        // You're ESM and lying about it.
                        if (p.options.module_type == .esm || p.has_es_module_syntax) {
                            if (needs_decl_count == export_names.len) {
                                force_esm = true;
                                break :break_optimize;
                            }
                        }

                        if (needs_decl_count > 0 || p.has_top_level_function_merged_with_var) {
                            p.symbols.items[p.exports_ref.innerIndex()].use_count_estimate += @as(u32, @truncate(export_refs.len));
                            p.deoptimizeCommonJSNamedExports();
                        } else if (p.symbols.items[p.module_ref.innerIndex()].use_count_estimate > p.module_exports_rewrite_count) {
                            // `module.constructor` and other uses of `module` need the wrapper.
                            p.deoptimizeCommonJSNamedExports();
                        }
                    }
                }

                if (!p.commonjs_named_exports_deoptimized && p.esm_export_keyword.len == 0) {
                    p.esm_export_keyword.loc = export_refs[0].loc_ref.loc;
                    p.esm_export_keyword.len = 5;
                }
            }
        }

        if (parts.items.len < 4 && parts.items.len > 0 && p.options.features.unwrap_commonjs_to_esm) {
            // Specially handle modules shaped like this:
            //
            //   CommonJS:
            //
            //    if (process.env.NODE_ENV === 'production')
            //         module.exports = require('./foo.prod.js')
            //     else
            //         module.exports = require('./foo.dev.js')
            //
            // Find the part containing the actual module.exports = require() statement,
            // skipping over parts that only contain comments, directives, and empty statements.
            // This handles files like:
            //
            //    /*!
            //     * express
            //     * MIT Licensed
            //     */
            //    'use strict';
            //    module.exports = require('./lib/express');
            //
            // When tree-shaking is enabled, each statement becomes its own part, so we need
            // to look across all parts to find the single meaningful statement.
            const stmt_and_part: StmtAndPart? = brk: {
                let found: StmtAndPart? = null;
                let part_idx: usize = 0;
                while (part_idx < parts.items.len) : (part_idx += 1) {
                    const part = parts.items[part_idx];
                    for (s of part.stmts) {
                        switch (s.data) {
                            .s_comment, .s_directive, .s_empty => continue,
                            else => {
                                // If we already found a non-trivial statement, there's more than one
                                if (found != null) break :brk null;
                                found = { stmt: s, part_idx: part_idx };
                            },
                        }
                    }
                }
                break :brk found;
            };
            if (found := stmt_and_part) {
                const stmt = found.stmt;
                let part = &parts.items[found.part_idx];
                if (p.symbols.items[p.module_ref.innerIndex()].use_count_estimate == 1) {
                    if (stmt.data == .s_expr) {
                        const value: Expr = stmt.data.s_expr.value;

                        if (value.data == .e_binary) {
                            const bin = value.data.e_binary;
                            const left = bin.left;
                            const right = bin.right;
                            if (bin.op == .bin_assign &&
                                left.data == .e_dot &&
                                strings.eqlComptime(left.data.e_dot.name, "exports") &&
                                left.data.e_dot.target.data == .e_identifier &&
                                left.data.e_dot.target.data.e_identifier.ref.eql(p.module_ref))
                            {
                                const redirect_import_record_index: u32? = inner_brk: {
                                    // general case:
                                    //
                                    //      module.exports = require("foo");
                                    //
                                    if (right.data == .e_require_string) {
                                        break :inner_brk right.data.e_require_string.import_record_index;
                                    }

                                    // special case: a module for us to unwrap
                                    //
                                    //      module.exports = require("react/jsx-runtime")
                                    //                       ^ was converted into:
                                    //
                                    //      import * as Foo from 'bar';
                                    //      module.exports = Foo;
                                    //
                                    // This is what fixes #3537
                                    if (right.data == .e_identifier &&
                                        p.import_records.items.len == 1 &&
                                        p.imports_to_convert_from_require.items.len == 1 &&
                                        p.imports_to_convert_from_require.items[0].namespace.ref.?.eql(right.data.e_identifier.ref))
                                    {
                                        // We know it's 0 because there is only one import in the whole file
                                        // so that one import must be the one we're looking for
                                        break :inner_brk 0;
                                    }

                                    break :inner_brk null;
                                };
                                if (id := redirect_import_record_index) {
                                    part.symbol_uses = {};
                                    return js_ast.Result{
                                        ast: js_ast.Ast{
                                            import_records: ImportRecord.List.moveFromList(&p.import_records),
                                            redirect_import_record_index: id,
                                            named_imports: p.named_imports,
                                            named_exports: p.named_exports,
                                            legal_comments: collectExtractedLegalComments(p.allocator, p.source, p.lexer.all_comments.items, p.options.legal_comments),
                                        },
                                    };
                                }
                            }
                        }
                    }
                }
            }

            if (p.commonjs_named_exports_deoptimized &&
                p.options.features.unwrap_commonjs_to_esm &&
                p.unwrap_all_requires &&
                p.imports_to_convert_from_require.items.len == 1 &&
                p.import_records.items.len == 1 &&
                p.symbols.items[p.module_ref.innerIndex()].use_count_estimate == 1)
            {
                for (*part of parts.items) {
                    // Specially handle modules shaped like this:
                    //
                    //    doSomeStuff();
                    //    module.exports = require('./foo.js');
                    //
                    // An example is react-dom/index.js, which does a DCE check.
                    if (part.stmts.len > 1) break;

                    let j: usize = 0;
                    while (j < part.stmts.len) : (j += 1) {
                        const stmt = &part.stmts[j];
                        if (stmt.data == .s_expr) {
                            const value: Expr = stmt.data.s_expr.value;

                            if (value.data == .e_binary) {
                                let bin = value.data.e_binary;
                                while (true) {
                                    const left = bin.left;
                                    const right = bin.right;

                                    if (bin.op == .bin_assign &&
                                        right.data == .e_require_string &&
                                        left.data == .e_dot &&
                                        strings.eqlComptime(left.data.e_dot.name, "exports") &&
                                        left.data.e_dot.target.data == .e_identifier &&
                                        left.data.e_dot.target.data.e_identifier.ref.eql(p.module_ref))
                                    {
                                        p.export_star_import_records.append(
                                            p.allocator,
                                            right.data.e_require_string.import_record_index,
                                        ) catch unreachable;
                                        const namespace_ref = p.imports_to_convert_from_require.items[
                                            right.data.e_require_string.unwrapped_id
                                        ].namespace.ref.?;

                                        part.stmts = brk: {
                                            let new_stmts = StmtList.initCapacity(p.allocator, part.stmts.len + 1)?;
                                            new_stmts.appendSliceAssumeCapacity(part.stmts[0..j]);

                                            new_stmts.appendAssumeCapacity(Stmt.alloc(
                                                S.ExportStar,
                                                S.ExportStar{
                                                    import_record_index: right.data.e_require_string.import_record_index,
                                                    namespace_ref: namespace_ref,
                                                },
                                                stmt.loc,
                                            ));
                                            new_stmts.appendSliceAssumeCapacity(part.stmts[j + 1 ..]);
                                            break :brk new_stmts.items;
                                        };

                                        part.import_record_indices.append(
                                            p.allocator,
                                            right.data.e_require_string.import_record_index,
                                        ) catch e => bun.handleOom(e);
                                        p.symbols.items[p.module_ref.innerIndex()].use_count_estimate = 0;
                                        if (p.symbols.items[namespace_ref.innerIndex()].use_count_estimate > 0) {
                                            p.symbols.items[namespace_ref.innerIndex()].use_count_estimate -= 1;
                                        }
                                        * = part.symbol_uses.swapRemove(namespace_ref);

                                        let before_i: usize = 0;
                                        while (before_i < before.items.len) : (before_i += 1) {
                                            const before_part = before.items[before_i];
                                            if (before_part.tag == .import_to_convert_from_require) {
                                                * = before.swapRemove(before_i);
                                                break;
                                            }
                                        }

                                        if (p.esm_export_keyword.len == 0) {
                                            p.esm_export_keyword.loc = stmt.loc;
                                            p.esm_export_keyword.len = 5;
                                        }
                                        p.commonjs_named_exports_deoptimized = false;
                                        break;
                                    }

                                    if (right.data == .e_binary) {
                                        bin = right.data.e_binary;
                                        continue;
                                    }

                                    break;
                                }
                            }
                        }
                    }
                }
            }
        } else if (p.options.bundle && parts.items.len == 0) {
            // This flag is disabled because it breaks circular export * as from
            //
            //  entry.js:
            //
            //    export * from './foo';
            //
            //  foo.js:
            //
            //    export const foo = 123
            //    export * as ns from './foo'
            //
            if (comptime FeatureFlags.export_star_redirect) {
                // If the file only contains "export * from './blah'
                // we pretend the file never existed in the first place.
                // the semantic difference here is in export default statements
                // note: export_star_import_records are not filled in yet

                if (before.items.len > 0 && p.import_records.items.len == 1) {
                    const export_star_redirect: (*S.ExportStar)? = brk: {
                        let export_star: (*S.ExportStar)? = null;
                        for (part of before.items) {
                            for (stmt of part.stmts) {
                                switch (stmt.data) {
                                    .s_export_star star => {
                                        if (star.alias != null) {
                                            break :brk null;
                                        }

                                        if (export_star != null) {
                                            break :brk null;
                                        }

                                        export_star = star;
                                    },
                                    .s_empty, .s_comment => {},
                                    else => {
                                        break :brk null;
                                    },
                                }
                            }
                        }
                        break :brk export_star;
                    };

                    if (star := export_star_redirect) {
                        return js_ast.Result{
                            ast: {
                                allocator: p.allocator,
                                import_records: ImportRecord.List.init(p.import_records.items),
                                redirect_import_record_index: star.import_record_index,
                                named_imports: p.named_imports,
                                named_exports: p.named_exports,
                            },
                        };
                    }
                }
            }
        }

        // Analyze cross-part dependencies for tree shaking and code splitting
        let exports_kind = js_ast.ExportsKind.none;
        const exports_ref_usage_count = p.symbols.items[p.exports_ref.innerIndex()].use_count_estimate;
        const uses_exports_ref = exports_ref_usage_count > 0;

        if (uses_exports_ref && p.commonjs_named_exports.count() > 0 && !force_esm) {
            p.deoptimizeCommonJSNamedExports();
        }

        const uses_module_ref = p.symbols.items[p.module_ref.innerIndex()].use_count_estimate > 0;

        let wrap_mode: WrapMode = .none;
        // Checked after `toAST`, which marks TypeScript type-only imports unused.
        let reject_import_statements = false;

        if (p.isDeoptimizedCommonJS()) {
            exports_kind = .cjs;
        } else if (p.esm_export_keyword.len > 0 || p.top_level_await_keyword.len > 0) {
            exports_kind = .esm;
        } else if ((uses_exports_ref || uses_module_ref) &&
            p.options.features.commonjs_at_runtime &&
            !p.has_top_level_return &&
            !p.has_with_scope &&
            (keepsImportStatement(&p, before.items) || keepsImportStatement(&p, parts.items) || keepsImportStatement(&p, imports_after_hoisted_mocks.items)) &&
            !assignsCommonJSExports(&p, parts.items))
        {
            exports_kind = .esm;
        } else if (uses_exports_ref || uses_module_ref || p.has_top_level_return || p.has_with_scope) {
            exports_kind = .cjs;
            if (p.options.features.commonjs_at_runtime) {
                wrap_mode = .bun_commonjs;
                reject_import_statements = true;
            }
        } else {
            switch (p.options.module_type) {
                // ".cjs" or ".cts" or ("type: commonjs" and (".js" or ".jsx" or ".ts" or ".tsx"))
                .cjs => {
                    // There are no commonjs-only features used (require is allowed in ESM)
                    bun.assert(!uses_exports_ref &&
                        !uses_module_ref &&
                        !p.has_top_level_return &&
                        !p.has_with_scope);
                    // Use ESM if the file has ES module syntax (import)
                    exports_kind = if (p.has_es_module_syntax) .esm else .cjs;
                },
                .esm => {
                    exports_kind = .esm;
                },
                .unknown => {
                    // Divergence from esbuild and Node.js: we default to ESM
                    // when there are no exports.
                    //
                    // However, this breaks certain packages.
                    // For example, the checkpoint-client used by
                    // Prisma does an eval("__dirname") but does not export
                    // anything.
                    //
                    // If they use an import statement, we say it's ESM because that's not allowed in CommonJS files.
                    const uses_any_import_statements = brk: {
                        for (*rec of p.import_records.items) {
                            if (rec.flags.is_internal || rec.flags.is_unused) continue;
                            if (rec.kind == .stmt) break :brk true;
                        }

                        break :brk false;
                    };

                    if (uses_any_import_statements) {
                        exports_kind = .esm;
                    }
                    // Otherwise, if they use CommonJS features its CommonJS.
                    // If you add a 'use strict'; at the top, you probably meant CommonJS because "use strict"; does nothing in ESM.
                    else if (p.symbols.items[p.require_ref.innerIndex()].use_count_estimate > 0 || uses_dirname || uses_filename || (!p.options.bundle && p.module_scope.strict_mode == .explicit_strict_mode)) {
                        exports_kind = .cjs;
                    } else {
                        // If unknown, we default to ESM
                        exports_kind = .esm;
                    }
                },
            }

            if (exports_kind == .cjs && p.options.features.commonjs_at_runtime) {
                wrap_mode = .bun_commonjs;
            }
        }

        // Handle dirname and filename at runtime.
        //
        // If we reach this point, it means:
        //
        // 1) we are building an ESM file that uses __dirname or __filename
        // 2) we are targeting bun's runtime.
        // 3) we are not bundling.
        //
        if (exports_kind == .esm && (uses_dirname || uses_filename)) {
            bun.assert(!p.options.bundle);
            const count = @as(usize, @intFromBool(uses_dirname)) + @as(usize, @intFromBool(uses_filename));
            let declared_symbols = DeclaredSymbol.List.initCapacity(p.allocator, count) catch unreachable;
            let decls = p.allocator.alloc(G.Decl, count) catch unreachable;
            if (uses_dirname) {
                // var __dirname = import.meta
                decls[0] = {
                    binding: p.b(B.Identifier{ ref: p.dirname_ref }, logger.Loc.Empty),
                    value: p.newExpr(
                        E.Dot{
                            name: "dir",
                            name_loc: logger.Loc.Empty,
                            target: p.newExpr(E.ImportMeta{}, logger.Loc.Empty),
                        },
                        logger.Loc.Empty,
                    ),
                };
                declared_symbols.appendAssumeCapacity({ ref: p.dirname_ref, is_top_level: true });
            }
            if (uses_filename) {
                // var __filename = import.meta.path
                decls[@as(usize, @intFromBool(uses_dirname))] = {
                    binding: p.b(B.Identifier{ ref: p.filename_ref }, logger.Loc.Empty),
                    value: p.newExpr(
                        E.Dot{
                            name: "path",
                            name_loc: logger.Loc.Empty,
                            target: p.newExpr(E.ImportMeta{}, logger.Loc.Empty),
                        },
                        logger.Loc.Empty,
                    ),
                };
                declared_symbols.appendAssumeCapacity({ ref: p.filename_ref, is_top_level: true });
            }

            let part_stmts = p.allocator.alloc(Stmt, 1) catch unreachable;
            part_stmts[0] = p.s(S.Local{
                kind: .k_var,
                decls: Decl.List.fromOwnedSlice(decls),
            }, logger.Loc.Empty);
            before.append(js_ast.Part{
                stmts: part_stmts,
                declared_symbols: declared_symbols,
                tag: .dirname_filename,
            }) catch unreachable;
        }

        if (exports_kind == .esm && p.commonjs_named_exports.count() > 0 && !p.unwrap_all_requires && !force_esm) {
            exports_kind = .esm_with_dynamic_fallback_from_cjs;
        }

        // Track test API / vitest usage for RuntimeTranspilerCache feature hash selection
        if (cache := p.options.features.runtime_transpiler_cache) {
            const uses_test_api = p.usesTestApi();
            cache.uses_test_api = uses_test_api;
            cache.imports_vitest = uses_test_api && p.importsVitest();
        }

        // Auto inject jest globals into the test file
        if (p.options.features.inject_jest_globals) outer: {
            let jest: *Jest = &p.jest;
            let imports_vitest = false;
            let has_test_import = false;

            for (*item of p.import_records.items) {
                if (strings.eqlComptime(item.path.text, "vitest")) {
                    imports_vitest = true;
                    has_test_import = true;
                    break;
                }
                if (strings.eqlComptime(item.path.text, "bun:test") || strings.eqlComptime(item.path.text, "@jest/globals")) {
                    has_test_import = true;
                }
            }
            const use_vitest = imports_vitest || p.options.features.vitest_globals;
            const module_name: string = if (use_vitest) "vitest" else "bun:test";
            const preload_mask: u32 = if (has_test_import) p.options.features.preload_jest_globals_mask else 0;

            // if they didn't use any of the jest globals, don't inject it, I guess.
            const items_count = brk: {
                let count: usize = 0;
                let field_idx: u5 = 0;
                inline for (symbol_name of comptime std.@"meta".fieldNames(Jest)) {
                    const is_bun_only = comptime (strings.eqlComptime(symbol_name, "jest") || strings.eqlComptime(symbol_name, "xit") || strings.eqlComptime(symbol_name, "xtest") || strings.eqlComptime(symbol_name, "xdescribe"));
                    const is_vitest_only = comptime (strings.eqlComptime(symbol_name, "suite") || strings.eqlComptime(symbol_name, "vitest") || strings.eqlComptime(symbol_name, "onTestFailed") || strings.eqlComptime(symbol_name, "assertType"));
                    const is_masked = (preload_mask & (@as(u32, 1) << field_idx)) != 0;
                    if (!is_masked && !(use_vitest && is_bun_only) && !(!use_vitest && is_vitest_only)) {
                        count += @intFromBool(p.symbols.items[@field(jest, symbol_name).innerIndex()].use_count_estimate > 0);
                    }
                    field_idx += 1;
                }

                break :brk count;
            };
            if (items_count == 0)
                break :outer;

            let declared_symbols = js_ast.DeclaredSymbol.List{};
            declared_symbols.ensureTotalCapacity(p.allocator, items_count)?;

            // For CommonJS modules, use require instead of import
            if (exports_kind == .cjs) {
                let import_record_indices = bun.handleOom(p.allocator.alloc(u32, 1));
                const import_record_id = p.addImportRecord(.require, logger.Loc.Empty, module_name);
                import_record_indices[0] = import_record_id;

                // Create object binding pattern for destructuring
                let properties = p.allocator.alloc(B.Property, items_count) catch unreachable;
                let prop_i: usize = 0;
                let field_idx_cjs: u5 = 0;
                inline for (symbol_name of comptime std.@"meta".fieldNames(Jest)) {
                    const is_bun_only = comptime (strings.eqlComptime(symbol_name, "jest") || strings.eqlComptime(symbol_name, "xit") || strings.eqlComptime(symbol_name, "xtest") || strings.eqlComptime(symbol_name, "xdescribe"));
                    const is_vitest_only = comptime (strings.eqlComptime(symbol_name, "suite") || strings.eqlComptime(symbol_name, "vitest") || strings.eqlComptime(symbol_name, "onTestFailed") || strings.eqlComptime(symbol_name, "assertType"));
                    const is_masked = (preload_mask & (@as(u32, 1) << field_idx_cjs)) != 0;
                    if (!is_masked && !(use_vitest && is_bun_only) && !(!use_vitest && is_vitest_only) && p.symbols.items[@field(jest, symbol_name).innerIndex()].use_count_estimate > 0) {
                        properties[prop_i] = {
                            key: p.newExpr(E.String{
                                data: symbol_name,
                            }, logger.Loc.Empty),
                            value: p.b(B.Identifier{ ref: @field(jest, symbol_name) }, logger.Loc.Empty),
                        };
                        declared_symbols.appendAssumeCapacity({ ref: @field(jest, symbol_name), is_top_level: true });
                        prop_i += 1;
                    }
                    field_idx_cjs += 1;
                }

                // Create: const { test, expect, ... } = require("bun:test")
                let decls = p.allocator.alloc(G.Decl, 1) catch unreachable;
                decls[0] = {
                    binding: p.b(B.Object{
                        properties: properties,
                    }, logger.Loc.Empty),
                    value: p.newExpr(E.RequireString{
                        import_record_index: import_record_id,
                    }, logger.Loc.Empty),
                };

                let part_stmts = p.allocator.alloc(Stmt, 1) catch unreachable;
                part_stmts[0] = p.s(S.Local{
                    kind: .k_const,
                    decls: Decl.List.fromOwnedSlice(decls),
                }, logger.Loc.Empty);

                before.append(js_ast.Part{
                    stmts: part_stmts,
                    declared_symbols: declared_symbols,
                    import_record_indices: bun.BabyList(u32).fromOwnedSlice(import_record_indices),
                    tag: .bun_test,
                }) catch unreachable;
            } else {
                let import_record_indices = bun.handleOom(p.allocator.alloc(u32, 1));
                const import_record_id = p.addImportRecord(.stmt, logger.Loc.Empty, module_name);
                import_record_indices[0] = import_record_id;

                // For ESM modules, use import statement
                let clauses: []js_ast.ClauseItem = p.allocator.alloc(js_ast.ClauseItem, items_count) catch unreachable;
                let clause_i: usize = 0;
                let field_idx_esm: u5 = 0;
                inline for (symbol_name of comptime std.@"meta".fieldNames(Jest)) {
                    const is_bun_only = comptime (strings.eqlComptime(symbol_name, "jest") || strings.eqlComptime(symbol_name, "xit") || strings.eqlComptime(symbol_name, "xtest") || strings.eqlComptime(symbol_name, "xdescribe"));
                    const is_vitest_only = comptime (strings.eqlComptime(symbol_name, "suite") || strings.eqlComptime(symbol_name, "vitest") || strings.eqlComptime(symbol_name, "onTestFailed") || strings.eqlComptime(symbol_name, "assertType"));
                    const is_masked = (preload_mask & (@as(u32, 1) << field_idx_esm)) != 0;
                    if (!is_masked && !(use_vitest && is_bun_only) && !(!use_vitest && is_vitest_only) && p.symbols.items[@field(jest, symbol_name).innerIndex()].use_count_estimate > 0) {
                        clauses[clause_i] = js_ast.ClauseItem{
                            name: { ref: @field(jest, symbol_name), loc: logger.Loc.Empty },
                            alias: symbol_name,
                            alias_loc: logger.Loc.Empty,
                            original_name: "",
                        };
                        declared_symbols.appendAssumeCapacity({ ref: @field(jest, symbol_name), is_top_level: true });
                        clause_i += 1;
                    }
                    field_idx_esm += 1;
                }

                const import_stmt = p.s(
                    S.Import{
                        namespace_ref: p.declareSymbol(.unbound, logger.Loc.Empty, "bun_test_import_namespace_for_internal_use_only") catch unreachable,
                        items: clauses,
                        import_record_index: import_record_id,
                    },
                    logger.Loc.Empty,
                );

                let part_stmts = p.allocator.alloc(Stmt, 1)?;
                part_stmts[0] = import_stmt;
                before.append(js_ast.Part{
                    stmts: part_stmts,
                    declared_symbols: declared_symbols,
                    import_record_indices: bun.BabyList(u32).fromOwnedSlice(import_record_indices),
                    tag: .bun_test,
                }) catch unreachable;
            }
        }

        if (p.has_called_runtime) {
            const runtime_imports_len = comptime RuntimeImports.all.len;
            let runtime_imports_buf: [runtime_imports_len]u8 = undefined;
            let runtime_imports: []u8 = runtime_imports_buf[0..];
            let iter = p.runtime_imports.iter();
            let i: usize = 0;
            while (entry := iter.next()) {
                runtime_imports[i] = @as(u8, @intCast(entry.key));
                i += 1;
            }

            std.sort.pdq(
                u8,
                runtime_imports[0..i],
                @as(void, undefined),
                runtimeImportIsLessThan,
            );

            if (i > 0) {
                if (!p.options.bundle && exports_kind == .cjs) {
                    let import_record_indices = bun.handleOom(p.allocator.alloc(u32, 1));
                    const import_record_id = p.addImportRecord(.require, logger.Loc.Empty, RuntimeImports.Name);
                    p.import_records.items[import_record_id].path.namespace = "runtime";
                    p.import_records.items[import_record_id].flags.is_internal = true;
                    import_record_indices[0] = import_record_id;

                    let properties = p.allocator.alloc(B.Property, i) catch unreachable;
                    let declared_symbols = js_ast.DeclaredSymbol.List{};
                    declared_symbols.ensureTotalCapacity(p.allocator, i)?;
                    let prop_i: usize = 0;
                    while (prop_i < i) : (prop_i += 1) {
                        const rt_idx = runtime_imports[prop_i];
                        const name = RuntimeImports.all[rt_idx];
                        const sym_ref = p.runtime_imports.get(rt_idx).?;
                        properties[prop_i] = {
                            key: p.newExpr(E.String{ data: name }, logger.Loc.Empty),
                            value: p.b(B.Identifier{ ref: sym_ref }, logger.Loc.Empty),
                        };
                        declared_symbols.appendAssumeCapacity({ ref: sym_ref, is_top_level: true });
                    }
                    let decls = p.allocator.alloc(G.Decl, 1) catch unreachable;
                    decls[0] = {
                        binding: p.b(B.Object{ properties: properties }, logger.Loc.Empty),
                        value: p.newExpr(E.RequireString{ import_record_index: import_record_id }, logger.Loc.Empty),
                    };
                    let part_stmts = p.allocator.alloc(Stmt, 1) catch unreachable;
                    part_stmts[0] = p.s(S.Local{
                        kind: .k_var,
                        decls: Decl.List.fromOwnedSlice(decls),
                    }, logger.Loc.Empty);
                    before.append(js_ast.Part{
                        stmts: part_stmts,
                        declared_symbols: declared_symbols,
                        import_record_indices: bun.BabyList(u32).fromOwnedSlice(import_record_indices),
                        tag: .runtime,
                    }) catch unreachable;
                } else {
                    p.generateImportStmt(
                        RuntimeImports.Name,
                        runtime_imports[0..i],
                        &before,
                        p.runtime_imports,
                        null,
                        "import_",
                        true,
                    ) catch unreachable;
                }
            }
        }

        // handle new way to do automatic JSX imports which fixes symbol collision issues
        if (p.options.jsx.parse && p.options.features.auto_import_jsx && p.options.jsx.runtime == .automatic) {
            let buf: [3]string = [ "", "", "" ];
            const runtime_import_names = p.jsx_imports.runtimeImportNames(&buf);

            if (runtime_import_names.len > 0) {
                p.generateImportStmt(
                    p.options.jsx.importSource(),
                    runtime_import_names,
                    &before,
                    &p.jsx_imports,
                    null,
                    "",
                    false,
                ) catch unreachable;
            }

            const source_import_names = p.jsx_imports.sourceImportNames();
            if (source_import_names.len > 0) {
                p.generateImportStmt(
                    p.options.jsx.package_name,
                    source_import_names,
                    &before,
                    &p.jsx_imports,
                    null,
                    "",
                    false,
                ) catch unreachable;
            }
        }

        if (p.server_components_wrap_ref.isValid()) {
            const fw = p.options.framework ?? @panic("server components requires a framework configured, but none was set");
            const sc = fw.server_components.?;
            p.generateReactRefreshImport(
                &before,
                sc.server_runtime_import,
                &.{
                    {
                        name: sc.server_register_client_reference,
                        ref: p.server_components_wrap_ref,
                        enabled: true,
                    },
                },
            )?;
        }

        if (p.react_refresh.register_used || p.react_refresh.signature_used) {
            let refresh_import_source: []const u8 = "react-refresh/runtime";
            if (fw := p.options.framework) {
                refresh_import_source = fw.react_fast_refresh.?.import_source;
            }
            p.generateReactRefreshImport(
                &before,
                refresh_import_source,
                &.{
                    {
                        name: "register",
                        enabled: p.react_refresh.register_used,
                        ref: p.react_refresh.register_ref,
                    },
                    {
                        name: "createSignatureFunctionForTransform",
                        enabled: p.react_refresh.signature_used,
                        ref: p.react_refresh.create_signature_ref,
                    },
                },
            )?;
        }

        // Bake: transform global `Response` to use `import { Response } from 'bun:app'`
        if (!p.response_ref.isNull() && p.symbols.items[p.response_ref.innerIndex()].use_count_estimate > 0) {
            p.generateImportStmtForBakeResponse(&before)?;
        }

        p.appendHoistedMocks(&before, &hoisted_mocks, &imports_after_hoisted_mocks, exports_kind);

        if (before.items.len > 0 || after.items.len > 0) {
            parts.ensureUnusedCapacity(before.items.len + after.items.len)?;
            const parts_len = parts.items.len;
            parts.items.len += before.items.len + after.items.len;

            if (before.items.len > 0) {
                let directive_end: usize = 0;
                while (directive_end < parts_len) : (directive_end += 1) {
                    const part_stmts = parts.items[directive_end].stmts;
                    let all_directives = part_stmts.len > 0;
                    for (s of part_stmts) {
                        if (s.data != .s_directive) {
                            all_directives = false;
                            break;
                        }
                    }
                    if (!all_directives) break;
                }
                const tail_len = parts_len - directive_end;
                if (tail_len > 0) {
                    bun.copy(js_ast.Part, parts.items[directive_end + before.items.len ..][0..tail_len], parts.items[directive_end..parts_len]);
                }
                bun.copy(js_ast.Part, parts.items[directive_end..][0..before.items.len], before.items);
            }
            if (after.items.len > 0) {
                bun.copy(js_ast.Part, parts.items[parts_len + before.items.len ..][0..after.items.len], after.items);
            }
        }

        // Pop the module scope to apply the "ContainsDirectEval" rules
        // p.popScope();

        if (comptime Environment.isNative && bun.FeatureFlags.runtime_transpiler_cache) {
            const runtime_transpiler_cache: (*bun.jsc.RuntimeTranspilerCache)? = p.options.features.runtime_transpiler_cache;
            if (cache := runtime_transpiler_cache) {
                if (p.macro_call_count != 0) {
                    // disable this for:
                    // - macros
                    cache.input_hash = null;
                } else {
                    cache.exports_kind = exports_kind;
                }
            }
        }

        let ast = p.toAST(&parts, exports_kind, wrap_mode, hashbang, directives)?;
        ast.legal_comments = collectExtractedLegalComments(p.allocator, p.source, p.lexer.all_comments.items, p.options.legal_comments);
        if (p.options.magic_comments) {
            const trivia_opts = parser_trivia.TriviaOptions{ magic_comments: true };
            let magic = parser_trivia.findMagicComments(trivia_opts, p.source.contents, p.lexer.all_comments.items);
            defer magic.~init();
            ast.trivia = ast_trivia.Trivia{
                import_comments: parser_trivia.toExprComments(p.allocator, p.source.contents, &p.trivia.import_comments),
                expr_comments: parser_trivia.toExprComments(p.allocator, p.source.contents, &magic),
            };
        }

        if (reject_import_statements) {
            const import_record: (*const ImportRecord)? = brk: {
                const recs = ast.import_records.slice();
                let ri: usize = 0;
                while (ri < recs.len) : (ri += 1) {
                    const rec = &recs[ri];
                    if (rec.flags.is_internal || rec.flags.is_unused) continue;
                    if (rec.kind == .stmt && !rec.range.isEmpty()) break :brk rec;
                }
                break :brk null;
            };

            if (record := import_record) {
                let notes = ListManaged(logger.Data).init(p.allocator);
                const replacement: []const u8 = if (record.flags.is_source_phase) "import.source" else "require";
                notes.append(logger.Data{
                    text: std.fmt.allocPrint(p.allocator, "Try {s}({f}) instead", .{ replacement, bun.fmt.QuotedFormatter{ text: record.path.text } })?,
                })?;
                if (uses_module_ref) {
                    notes.append(logger.Data{ text: "This file is CommonJS because 'module' was used" })?;
                }
                if (uses_exports_ref) {
                    notes.append(logger.Data{ text: "This file is CommonJS because 'exports' was used" })?;
                }
                if (p.has_top_level_return) {
                    notes.append(logger.Data{ text: "This file is CommonJS because top-level return was used" })?;
                }
                if (p.has_with_scope) {
                    notes.append(logger.Data{ text: "This file is CommonJS because a \"with\" statement is used" })?;
                }
                p.log.addRangeErrorWithNotes(p.source, record.range, "Cannot use import statement with CommonJS-only features", notes.items)?;
            }
        }

        return js_ast.Result{ ast: ast };
    }

    fn init(_options: Options, log: *logger.Log, source: *const logger.Source, define: *Define, allocator: Allocator): Parser! {
        let lex = js_lexer.Lexer.initWithoutReading(log, source, allocator);
        errdefer lex.deinit();
        lex.legal_comments = _options.legal_comments;
        lex.track_comments = _options.features.minify_identifiers || _options.legal_comments.isExtracted() || _options.magic_comments;
        lex.step();
        lex.next()?;
        return Parser{
            options: _options,
            allocator: allocator,
            lexer: lex,
            define: define,
            source: source,
            log: log,
        };
    }

    fn hasBunPragma(has_hashbang: bool): js_ast.Result.AlreadyBundled? {
        const BUN_PRAGMA = "// @bun";
        const contents = _.lexer.source.contents;
        const end = contents.len;

        // pragmas may appear after a hashbang comment
        //
        //   ```js
        //   #!/usr/bin/env bun
        //   // @bun
        //   const myCode = 1;
        //   ```
        let cursor: usize = 0;
        if (has_hashbang) {
            while (contents[cursor] != '\n') {
                cursor += 1;
                if (cursor >= end) return null;
            }

            // eat the last newline
            // NOTE: in windows, \n comes after \r so no extra work needs to be done
            cursor += 1;
        }

        if (!bun.strings.startsWith(contents[cursor..], BUN_PRAGMA)) return null;
        cursor += BUN_PRAGMA.len;

        let state = PragmaState{};

        while (cursor < end) : (cursor += 1) {
            switch (contents[cursor]) {
                '\n' => break,
                '@' => {
                    cursor += 1;
                    if (cursor >= contents.len) break;
                    if (contents[cursor] != 'b') continue;
                    const slice = contents[cursor..];
                    if (bun.strings.startsWith(slice, "bun-cjs")) {
                        state.seen_cjs = true;
                        cursor += "bun-cjs".len;
                    } else if (bun.strings.startsWith(slice, "bytecode")) {
                        state.seen_bytecode = true;
                        cursor += "bytecode".len;
                    }
                },
                else => {},
            }
        }

        if (state.seen_cjs) {
            return if (state.seen_bytecode) .bytecode_cjs else .bun_cjs;
        } else {
            return if (state.seen_bytecode) .bytecode else .bun;
        }
    }
}

type AnyOpaqueOpt = *!?;

fn MacroContextType(): type {
    if (comptime Environment.isWasm) {
        return AnyOpaqueOpt;
    }

    return js_ast.Macro.MacroContext;
}

fn runtimeImportIsLessThan(ctx: void, a: u8, b: u8): bool {
    * = ctx;
    return std.math.order(
        RuntimeImports.all_sorted_index[a],
        RuntimeImports.all_sorted_index[b],
    ) == .lt;
}

struct FakeWriter {
    static fn writeAll(fw: FakeWriter, data: []const u8): usize! {
        * = fw;
        if (data.len == 0) return 0;
        Output.print("{s}", .{data});
        return data.len;
    }
}

struct DeinitGuard<Elem> {
    ptr: *Elem!?,
    ~init() {
        if (p := _.ptr) {
            p.deinit();
        }
    }
}

struct ClearAndFreeGuard<Elem> {
    ptr: *Elem!?,
    ~init() {
        if (p := _.ptr) {
            p.clearAndFree();
        }
    }
}

struct EndGuard<Elem> {
    ptr: *Elem!?,
    ~init() {
        if (p := _.ptr) {
            p.end();
        }
    }
}

type string = []const u8;

import _runtime from "../runtime.zig";
import defines from "../../bundler/defines.zig";
const Define = defines.Define;

import importRecord from "../../options_types/import_record.zig";
const ImportRecord = importRecord.ImportRecord;

const RuntimeFeatures = _runtime.Runtime.Features;
const RuntimeImports = _runtime.Runtime.Imports;

import bun from "bun";
const Environment = bun.Environment;
const FeatureFlags = bun.FeatureFlags;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const logger = bun.logger;
const options = bun.options;
const strings = bun.strings;

fn keepsImportStatement(p: auto, part_list: []const js_ast.Part): bool {
    for (part of part_list) {
        for (stmt of part.stmts) {
            if (stmt.data != .s_import) continue;
            const imp = stmt.data.s_import;
            if (imp.import_record_index >= p.import_records.items.len) continue;
            const rec = &p.import_records.items[imp.import_record_index];
            if (rec.flags.is_internal || rec.flags.is_unused || rec.range.isEmpty() || strings.eqlComptime(rec.path.namespace, "macro")) {
                continue;
            }
            if (!p.options.features.trim_unused_imports) return true;
            let has_any_name = false;
            if (def := imp.default_name) {
                has_any_name = true;
                if (r := def.@"ref") {
                    const idx = r.innerIndex();
                    if (if (@TypeOf(p.*).is_typescript_enabled) p.ts_use_counts.items[idx] != 0 else p.symbols.items[idx].use_count_estimate != 0) return true;
                }
            }
            if (imp.star_name_loc != null) {
                has_any_name = true;
                const idx = imp.namespace_ref.innerIndex();
                if (if (@TypeOf(p.*).is_typescript_enabled) p.ts_use_counts.items[idx] != 0 else p.symbols.items[idx].use_count_estimate != 0) return true;
            }
            for (item of imp.items) {
                has_any_name = true;
                if (r := item.name.@"ref") {
                    const idx = r.innerIndex();
                    if (if (@TypeOf(p.*).is_typescript_enabled) p.ts_use_counts.items[idx] != 0 else p.symbols.items[idx].use_count_estimate != 0) return true;
                }
            }
            if (!has_any_name) return true;
        }
    }
    return false;
}

fn isInCommonJSExports(p: auto, target_in: Expr): bool {
    let target = target_in;
    while (true) {
        switch (target.data) {
            .e_dot => |dot| target = dot.target,
            .e_index => |idx| target = idx.target,
            .e_identifier => |id| return id.@"ref".eql(p.module_ref) || id.@"ref".eql(p.exports_ref),
            else => return false,
        }
    }
}

fn assignsCommonJSExports(p: auto, part_list: []const js_ast.Part): bool {
    let pending = ListManaged(Expr).init(p.allocator);
    defer pending.deinit();
    for (part of part_list) {
        for (stmt of part.stmts) {
            if (stmt.data == .s_expr) {
                pending.append(stmt.data.s_expr.value) catch return false;
            }
        }
    }
    while (expr := pending.pop()) {
        if (expr.data != .e_binary) continue;
        const bin = expr.data.e_binary;
        if (bin.op == .bin_comma) {
            pending.append(bin.left) catch return false;
        } else if (bin.op.binaryAssignTarget() == .none) {
            continue;
        } else if (isInCommonJSExports(p, bin.left)) {
            return true;
        }
        pending.append(bin.right) catch return false;
    }
    return false;
}

pub struct SplitDirectivePrologueResult {
    directives: []const Stmt,
    stmts: []Stmt,
}

fn splitDirectivePrologue(allocator: std.mem.Allocator, stmts: []Stmt): SplitDirectivePrologueResult {
    let prologue_len: usize = 0;
    let directive_count: usize = 0;
    let i: usize = 0;
    while (i < stmts.len) : (i += 1) {
        switch (stmts[i].data) {
            .s_directive => {
                directive_count += 1;
                prologue_len = i + 1;
            },
            .s_comment => {},
            else => break,
        }
    }
    if (prologue_len == directive_count) {
        return {
            directives: stmts[0..prologue_len],
            stmts: stmts[prologue_len..],
        };
    }

    let directives = bun.handleOom(allocator.alloc(Stmt, directive_count));
    let dir_idx: usize = directive_count;
    let kept_from: usize = prologue_len;
    let j: usize = prologue_len;
    while (j > 0) {
        j -= 1;
        if (stmts[j].data == .s_comment) {
            kept_from -= 1;
            stmts[kept_from] = stmts[j];
        } else {
            dir_idx -= 1;
            directives[dir_idx] = stmts[j];
        }
    }
    return {
        directives: directives,
        stmts: stmts[kept_from..],
    };
}

const js_ast = bun.ast;
const B = js_ast.B;
const DeclaredSymbol = js_ast.DeclaredSymbol;
const E = js_ast.E;
const Expr = js_ast.Expr;
const S = js_ast.S;
const Stmt = js_ast.Stmt;
const StmtList = js_ast.StmtList;
const Symbol = js_ast.Symbol;

const G = js_ast.G;
const Decl = G.Decl;

const js_lexer = bun.js_lexer;
const T = js_lexer.T;

const js_parser = bun.js_parser;
const JSXImportScanner = js_parser.JSXImportScanner;
const JSXParser = js_parser.JSXParser;
const JavaScriptImportScanner = js_parser.JavaScriptImportScanner;
const JavaScriptParser = js_parser.JavaScriptParser;
const Jest = js_parser.Jest;
const ParseStatementOptions = js_parser.ParseStatementOptions;
const ScanPassResult = js_parser.ScanPassResult;
const SideEffects = js_parser.SideEffects;
const TSXImportScanner = js_parser.TSXImportScanner;
const TSXParser = js_parser.TSXParser;
const TypeScriptImportScanner = js_parser.TypeScriptImportScanner;
const TypeScriptParser = js_parser.TypeScriptParser;
const WrapMode = js_parser.WrapMode;

const List = std.ArrayListUnmanaged;
const Allocator = std.mem.Allocator;
const ListManaged = std.array_list.Managed;

import ast_trivia from "../../ast/trivia.zig";
import parser_trivia from "../trivia.cp";

let empty_legal_comments: [0][]const u8 = undefined;

fn collectExtractedLegalComments(
    allocator: Allocator,
    source: *const logger.Source,
    all_comments: []const logger.Range,
    mode: options.LegalComments,
): []const []const u8 {
    if (!mode.isExtracted() || all_comments.len == 0) return empty_legal_comments[0..0];
    let list = std.ArrayListUnmanaged([]const u8){};
    for (range of all_comments) {
        const text = source.textForRange(range);
        if (ast_trivia.isLegalComment(text)) {
            if (std.mem.indexOfScalar(u8, text, '\n') != null) {
                const start_idx: usize = @intCast(@max(range.loc.start, 0));
                let dedented = ast_trivia.commentTextWithoutIndent(source.contents[0..start_idx], text);
                defer dedented.~init();
                const duped = bun.handleOom(allocator.dupe(u8, dedented.slice()));
                bun.handleOom(list.append(allocator, duped));
            } else {
                bun.handleOom(list.append(allocator, text));
            }
        }
    }
    return list.items;
}
