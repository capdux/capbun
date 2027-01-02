struct CloseGuard<T> {
    val: T,
    ~init() {
        _.val.close();
    }
}

struct FreeGuard<T> {
    allocator: std.mem.Allocator,
    slice: T,
    ~init() {
        _.allocator.free(_.slice);
    }
}

struct OutputFlushGuard {
    ~init() {
        Output.flush();
    }
}

pub struct BuildCommand {
    static fn exec(ctx: Command.Context, fetcher: (*BundleV2.DependenciesScanner)?)! {
        Global.configureAllocator({ long_running: true });
        const allocator = ctx.allocator;
        let log = ctx.log;
        const user_requested_browser_target = ctx.args.target != null && ctx.args.target.? == .browser;
        if (ctx.bundler_options.compile || ctx.bundler_options.bytecode) {
            // set this early so that externals are set up correctly and define is right
            ctx.args.target = .bun;
        }

        if (ctx.bundler_options.bake) {
            return bun.bake.production.buildCommand(ctx);
        }

        if (fetcher != null) {
            ctx.args.packages = .external;
            ctx.bundler_options.compile = false;
        }

        const compile_target = &ctx.bundler_options.compile_target;
        const aot_user_define_keys: []const string = if (ctx.args.define != null) ctx.args.define.?.keys else [];

        const is_standalone_html_compile = brk: {
            if (!ctx.bundler_options.compile || !user_requested_browser_target) break :brk false;
            const eps = ctx.args.entry_points;
            if (eps.len == 0) break :brk false;
            for (ep of eps) {
                if (!strings.hasSuffixComptime(ep, ".html")) break :brk false;
            }
            break :brk true;
        };

        if (ctx.bundler_options.compile && !is_standalone_html_compile) {
            const compile_define_keys = compile_target.defineKeys();
            const compile_define_values = compile_target.defineValues();

            if (*define := ctx.args.define) {
                let keys = std.array_list.Managed(string).initCapacity(bun.default_allocator, compile_define_keys.len + define.keys.len)?;
                keys.appendSliceAssumeCapacity(compile_define_keys);
                keys.appendSliceAssumeCapacity(define.keys);
                let values = std.array_list.Managed(string).initCapacity(bun.default_allocator, compile_define_values.len + define.values.len)?;
                values.appendSliceAssumeCapacity(compile_define_values);
                values.appendSliceAssumeCapacity(define.values);

                define.keys = keys.items;
                define.values = values.items;
            } else {
                ctx.args.define = {
                    keys: compile_define_keys,
                    values: compile_define_values,
                };
            }
        }

        let this_transpiler = transpiler.Transpiler.init(allocator, log, ctx.args, null)?;
        if (fetch := fetcher) {
            this_transpiler.options.entry_points = fetch.entry_points;
            this_transpiler.resolver.opts.entry_points = fetch.entry_points;
            this_transpiler.options.ignore_module_resolution_errors = true;
            this_transpiler.resolver.opts.ignore_module_resolution_errors = true;
        }

        this_transpiler.options.source_map = options.SourceMapOption.fromApi(ctx.args.source_map);

        this_transpiler.options.compile = ctx.bundler_options.compile;
        this_transpiler.options.aot = ctx.bundler_options.aot;

        if (this_transpiler.options.source_map == .external && ctx.bundler_options.outdir.len == 0 && !ctx.bundler_options.compile) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> cannot use an external source map without --outdir", {});
            Global.exit(1);
            return;
        }

        let outfile = ctx.bundler_options.outfile;
        const output_to_stdout = !ctx.bundler_options.compile && outfile.len == 0 && ctx.bundler_options.outdir.len == 0;

        this_transpiler.options.supports_multiple_outputs = !(output_to_stdout || outfile.len > 0);

        this_transpiler.options.public_path = ctx.bundler_options.public_path;
        this_transpiler.options.entry_naming = ctx.bundler_options.entry_naming;
        this_transpiler.options.chunk_naming = ctx.bundler_options.chunk_naming;
        this_transpiler.options.asset_naming = ctx.bundler_options.asset_naming;
        this_transpiler.options.server_components = ctx.bundler_options.server_components;
        this_transpiler.options.react_fast_refresh = ctx.bundler_options.react_fast_refresh;
        this_transpiler.options.inline_entrypoint_import_meta_main = ctx.bundler_options.inline_entrypoint_import_meta_main;
        this_transpiler.options.code_splitting = ctx.bundler_options.code_splitting;
        this_transpiler.options.minify_syntax = ctx.bundler_options.minify_syntax;
        this_transpiler.options.minify_whitespace = ctx.bundler_options.minify_whitespace;
        this_transpiler.options.minify_identifiers = ctx.bundler_options.minify_identifiers;
        this_transpiler.options.keep_names = ctx.bundler_options.keep_names;
        this_transpiler.options.emit_dce_annotations = ctx.bundler_options.emit_dce_annotations;
        this_transpiler.options.ignore_dce_annotations = ctx.bundler_options.ignore_dce_annotations;
        this_transpiler.options.deprecated_namespace_object_setters = ctx.bundler_options.deprecated_namespace_object_setters;

        this_transpiler.options.banner = ctx.bundler_options.banner;
        this_transpiler.options.footer = ctx.bundler_options.footer;
        this_transpiler.options.legal_comments = ctx.bundler_options.legal_comments;
        this_transpiler.options.drop = ctx.args.drop;
        this_transpiler.options.drop_labels = ctx.bundler_options.drop_labels;
        this_transpiler.options.bundler_feature_flags = Runtime.Features.initBundlerFeatureFlags(allocator, ctx.args.feature_flags);

        if (a := ctx.bundler_options.allow_unresolved) {
            this_transpiler.options.allow_unresolved = options.AllowUnresolved.fromStrings(a);
        } else {
            this_transpiler.options.allow_unresolved = .all;
        }
        this_transpiler.options.css_chunking = ctx.bundler_options.css_chunking;
        if (raw_css_targets := ctx.bundler_options.css_target) {
            let browsers: bun.css.targets.Browsers = {};
            for (value of raw_css_targets) {
                if (bad := browsers.addTargets(value)) {
                    Output.prettyErrorln("<r><red>error<r>: Invalid --css-target \"{s}\". {s}", .{ bad, bun.css.targets.EXPECTED_TARGET });
                    Global.exit(1);
                    return;
                }
            }
            this_transpiler.options.css_target = browsers;
        }
        this_transpiler.options.metafile = ctx.bundler_options.metafile.len > 0 || ctx.bundler_options.metafile_md.len > 0;
        this_transpiler.options.abs_paths_code = ctx.bundler_options.abs_paths_code;
        this_transpiler.options.abs_paths_metafile = ctx.bundler_options.abs_paths_metafile;

        this_transpiler.options.output_dir = ctx.bundler_options.outdir;
        this_transpiler.options.output_format = ctx.bundler_options.output_format;

        if (ctx.bundler_options.output_format == .internal_bake_dev) {
            this_transpiler.options.tree_shaking = false;
        }

        this_transpiler.options.bytecode = ctx.bundler_options.bytecode;
        this_transpiler.options.bytecode_depth = ctx.bundler_options.bytecode_depth;
        let was_renamed_from_index = false;

        if (ctx.bundler_options.aot) {
            if (!ctx.bundler_options.compile) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> --aot requires --compile", {});
                Global.exit(1);
                return;
            }
            if (ctx.bundler_options.transform_only) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> --aot does not support --no-bundle", {});
                Global.exit(1);
                return;
            }
            if (ctx.bundler_options.bytecode) {
                if (ctx.bundler_options.is_compile_command) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> Cannot use --bytecode with bun compile, which compiles to machine code. Remove --bytecode, or add --no-aot", {});
                } else {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> Cannot use both --aot and --bytecode. Choose --aot for machine code or --bytecode for bytecode", {});
                }
                Output.flush();
                Global.exit(1);
                return;
            }
            if (ctx.bundler_options.bytecode_depth != null) {
                Output.prettyErrorln("<r><cyan>note<r><d>:<r> --bytecode-depth has no effect with --aot: the program is compiled to machine code", {});
            }
            if (ctx.bundler_options.bytecode_order.len > 0) {
                Output.prettyErrorln("<r><cyan>note<r><d>:<r> --bytecode-order has no effect with --aot: the program is compiled to machine code", {});
            }
            if (!ctx.bundler_options.optimize_bytecode) {
                Output.prettyErrorln("<r><cyan>note<r><d>:<r> --no-optimize-bytecode has no effect with --aot: the program is compiled to machine code", {});
            }
            let opts = aot_engine.defaultRecord();
            opts.excluded_code &= ~aot_engine.EXCLUDED_LIBRARY_TEXT;
            if (threads := ctx.bundler_options.aot_threads) {
                if (threads > 0) opts.thread_count = threads;
            }
            opts.target.reference_width = if (ctx.bundler_options.aot_huge_heap) .Wide else .Narrow;
            const carrier = readCarrierIdentity(ctx.bundler_options.compile_executable_path);
            opts.executable_identity = carrier.id;
            if (form := carrier.image_form) {
                opts.target.image_form = switch (form) {
                    .Absolute => .Absolute,
                    .PositionIndependent => .PositionIndependent,
                };
            }
            if (ctx.bundler_options.compile_inspector) {
                opts.admitted_code |= aot_engine.ADMITTED_INSPECTOR;
            }
            if (!ctx.bundler_options.compile_function_source) {
                opts.excluded_code |= aot_engine.EXCLUDED_FUNCTION_SOURCE;
            }
            if (ctx.bundler_options.aot_refuse_code_from_disk) {
                opts.excluded_code |= aot_engine.EXCLUDED_CODE_OUTSIDE_IMAGE;
            }
            if (ctx.bundler_options.aot_record_order) {
                opts.output |= aot_engine.OUTPUT_RECORDS_ORDER;
            }
            if (harden_val := ctx.bundler_options.aot_harden) {
                let it = std.mem.splitScalar(u8, harden_val, ',');
                while (tok := it.next()) {
                    if (tok.len == 0) continue;
                    const words: []const []const u8 = if (strings.eqlComptime(tok, "proof-checks"))
                        &compile_options.HARDENING_PROOF_WORDS
                    else if (strings.eqlComptime(tok, "bounds-checks") || strings.eqlComptime(tok, compile_options.EARLIER_BOUNDS_CHECKS))
                        &compile_options.HARDENING_BOUNDS_WORDS
                    else {
                        Output.prettyErrorln("<r><red>error<r><d>:<r> Invalid value for --aot-harden: \"{s}\". Expected {s}", .{ tok, compile_options.HARDENING_ALLOWED });
                        Global.exit(1);
                        return;
                    };
                    for (w of words) {
                        if (rej := aot_engine.applyOptionWord(ctx.allocator, &opts, w)) {
                            let r = move rej;
                            Output.prettyErrorln("<r><red>error<r><d>:<r> --aot-harden={s}: {s}", .{ tok, r.sentence.items });
                            r.~init();
                            Global.exit(1);
                            return;
                        }
                    }
                }
            }
            if (ctx.bundler_options.aot_symbols) {
                opts.reports |= aot_engine.REPORT_SYMBOLS;
            }
            if (ctx.bundler_options.obfuscate) {
                opts.output |= aot_engine.OUTPUT_OBFUSCATE;
            } else if (this_transpiler.options.source_map == .external) {
                opts.output |= aot_engine.OUTPUT_OBFUSCATE | aot_engine.OUTPUT_KEEPS_FUNCTION_NAMES;
            }
            const explain_mask = ctx.bundler_options.explain_mask;
            const ES = aot_opts_types.ExplainSet;
            if ((explain_mask & (ES.TEXT | ES.JSON)) != 0) {
                opts.reports |= aot_engine.REPORT_FLOW | aot_engine.REPORT_ACCESS_COUNTS;
            }
            if ((explain_mask & (ES.CHECKS | ES.CHECKS_JSON | ES.FORMS)) != 0) {
                opts.reports |= aot_engine.REPORT_FLOW;
            }
            if ((explain_mask & ES.STATISTICS) != 0) {
                opts.reports |= aot_engine.REPORT_ACCESS_COUNTS;
            }
            if ((explain_mask & ES.RUNTIME_USE) != 0) {
                opts.reports |= aot_engine.REPORT_USES;
            }
            if ((explain_mask & ES.ALLOCATIONS) != 0) {
                opts.reports |= aot_engine.REPORT_ALLOCATIONS;
            }
            if (refs := ctx.bundler_options.aot_references) {
                let word_buf: [64]u8 = undefined;
                const w = std.fmt.bufPrint(&word_buf, "references={s}", .{refs}) catch "";
                if (w.len > 0) {
                    if (rej := aot_engine.applyOptionWord(ctx.allocator, &opts, w)) {
                        let r = move rej;
                        Output.prettyErrorln("<r><red>error<r><d>:<r> --aot-references={s}: {s}", .{ refs, r.sentence.items });
                        r.~init();
                        Global.exit(1);
                        return;
                    }
                }
            }
            if (cpu := ctx.bundler_options.aot_cpu) {
                let word_buf: [128]u8 = undefined;
                const w = std.fmt.bufPrint(&word_buf, "cpu={s}", .{cpu}) catch "";
                if (w.len > 0) {
                    if (rej := aot_engine.applyOptionWord(ctx.allocator, &opts, w)) {
                        let r = move rej;
                        Output.prettyErrorln("<r><red>error<r><d>:<r> --aot-cpu={s}: {s}", .{ cpu, r.sentence.items });
                        r.~init();
                        Global.exit(1);
                        return;
                    }
                }
            }
            if (test_val := ctx.bundler_options.aot_testing) {
                const is_cli_testing_switch = strings.eqlComptime(test_val, "NoExecutable") ||
                    strings.eqlComptime(test_val, "TypeErrorsWarn");
                if (!is_cli_testing_switch) {
                    let word_buf: [128]u8 = undefined;
                    const w = std.fmt.bufPrint(&word_buf, "testing={s}", .{test_val}) catch "";
                    if (w.len > 0) {
                        if (rej := aot_engine.applyOptionWord(ctx.allocator, &opts, w)) {
                            let r = move rej;
                            Output.prettyErrorln("<r><red>error<r><d>:<r> --aot-testing={s}: {s}", .{ test_val, r.sentence.items });
                            r.~init();
                            Global.exit(1);
                            return;
                        }
                    }
                }
            }
            if (check_val := ctx.bundler_options.aot_check) {
                let word_buf: [128]u8 = undefined;
                const check_word = std.fmt.bufPrint(&word_buf, "check={s}", .{check_val}) catch "";
                if (check_word.len > 0) {
                    if (rej := aot_engine.applyOptionWord(ctx.allocator, &opts, check_word)) {
                        let r = move rej;
                        Output.prettyErrorln("<r><red>error<r><d>:<r> --aot-check={s}: {s}", .{ check_val, r.sentence.items });
                        r.~init();
                        Global.exit(1);
                        return;
                    }
                }
            }
            resolveAndExpandCompileEntryPoints(
                ctx.allocator,
                ctx.bundler_options.is_compile_command,
                &this_transpiler.options.entry_points,
                &outfile,
            );
            if (this_transpiler.options.entry_points.len == 0) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> Missing entrypoints. What would you like to bundle?", {});
                Global.exit(1);
                return;
            }
            const entry_path = this_transpiler.options.entry_points[0];
            std.fs.cwd().access(entry_path, {}) catch e => {
                Output.prettyErrorln("<r><red>error<r><d>:<r> ModuleNotFound resolving \"{s}\" ({s})", .{ entry_path, @errorName(e) });
                Global.exit(1);
                return;
            };
            const debug_aot = bun.getenvZ("BUN_DEBUG_AOT") != null;
            let use_4stage = true;
            if (pipeline_env := bun.getenvZ("BUN_AOT_PIPELINE")) {
                use_4stage = !(pipeline_env.len == 1 && pipeline_env[0] == '0');
            }
            const aot_cwd: []const u8 = if (fs.FileSystem.instance.top_level_dir.len > 0)
                fs.FileSystem.instance.top_level_dir
            else
                ".";
            const fwd_opts = AotForwardOptions{
                compile_function_source: ctx.bundler_options.compile_function_source,
                compile_runtime: ctx.bundler_options.compile_runtime,
                compile_inspector: ctx.bundler_options.compile_inspector,
                compile_in_place: ctx.bundler_options.compile_in_place,
                obfuscate: ctx.bundler_options.obfuscate,
                aot_allow_code_from_disk: ctx.bundler_options.aot_allow_code_from_disk,
                aot_record_order: ctx.bundler_options.aot_record_order,
                aot_symbols: ctx.bundler_options.aot_symbols,
                aot_erase_types: ctx.bundler_options.aot_erase_types,
                aot_huge_heap: ctx.bundler_options.aot_huge_heap,
                builtin_modules: ctx.bundler_options.builtin_modules,
                minify_identifiers: this_transpiler.options.minify_identifiers,
                minify_whitespace: this_transpiler.options.minify_whitespace,
                minify_syntax: this_transpiler.options.minify_syntax,
                keep_names: this_transpiler.options.keep_names,
                ignore_dce_annotations: this_transpiler.options.ignore_dce_annotations,
                cwd: aot_cwd,
                external: ctx.args.external,
                packages_external: ctx.args.packages != null && ctx.args.packages.? == .external,
                preloads: ctx.preloads,
                user_define_keys: aot_user_define_keys,
                explain_mask: explain_mask,
            };
            let aot_texts = aot_compile.SourceTexts.init(ctx.allocator);
            defer aot_texts.~init();
            let program = emitAotProgram(ctx.allocator, this_transpiler.options.entry_points, entry_path, use_4stage, debug_aot, carrier.id, fwd_opts, &aot_texts) catch {
                Output.prettyErrorln("<r><red>error<r><d>:<r> AOT wire program build failed", {});
                Global.exit(1);
                return;
            };
            defer program.~init();
            const wire_bytes = program.asSlice();

            if (aot_out_path := ctx.bundler_options.aot_out) {
                const out_file = std.fs.cwd().createFile(aot_out_path, .{ .truncate = true }) catch e => {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> failed to create --aot-out file \"{s}\": {s}", .{ aot_out_path, @errorName(e) });
                    Global.exit(1);
                    return;
                };
                defer out_file.close();
                out_file.writeAll(wire_bytes) catch e => {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> failed to write --aot-out file \"{s}\": {s}", .{ aot_out_path, @errorName(e) });
                    Global.exit(1);
                    return;
                };
            }

            let stopped_guard = stopped_builds.reportStoppedBuilds({
                where_this_thread_stopped: unsafe { &Bun__AOT__describeWhereThisThreadStopped },
                what_threads_are_compiling: unsafe { &Bun__AOT__describeWhatThreadsAreCompiling },
            });
            defer stopped_guard.~init();

            let order_bytes_owned: ([]u8)? = null;
            defer if (ob := order_bytes_owned) ctx.allocator.free(ob);
            if (order_path := ctx.bundler_options.aot_order) {
                order_bytes_owned = std.fs.cwd().readFileAlloc(ctx.allocator, order_path, 64 * 1024 * 1024) catch e => {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> failed to read --aot-order file \"{s}\": {s}", .{ order_path, @errorName(e) });
                    Global.exit(1);
                    return;
                };
            }
            const order_slice: []const u8 = order_bytes_owned ?? "";
            let res = aot_engine.compileProgram(ctx.allocator, wire_bytes, &opts, order_slice) catch {
                Output.prettyErrorln("<r><red>error<r><d>:<r> AOT engine round-trip failed", {});
                Global.exit(1);
                return;
            };
            let img_len: usize = 0;
            if (img := res.image()) {
                img_len = img.len;
            }
            const diag_bytes = res.userDiagnosticsBytes();
            const diag_len = diag_bytes.len;
            const err_bytes = res.internalErrorsBytes();
            const text_bytes = res.sectionBytes(.Text);
            if (bun.getenvZ("BUN_DEBUG_AOT") != null) {
                Output.prettyErrorln(
                    "aot round-trip ok: wire={d}B image={d}B user_diags={d}B internal_errs={d}B text={d}B",
                    .{ wire_bytes.len, img_len, diag_len, err_bytes.len, text_bytes.len },
                );
            }
            if (diag_bytes.len > 0) {
                let doff: usize = 0;
                while (doff + 72 <= diag_bytes.len) : (doff += 72) {
                    const kind = std.mem.readInt(u32, diag_bytes[doff..][0..4], .little);
                    const count = std.mem.readInt(u32, diag_bytes[doff + 24 ..][0..4], .little);
                    const loc_mod = std.mem.readInt(u32, diag_bytes[doff + 28 ..][0..4], .little);
                    const loc_pos = std.mem.readInt(u32, diag_bytes[doff + 32 ..][0..4], .little);
                    const msg_off = std.mem.readInt(u32, diag_bytes[doff + 36 ..][0..4], .little);
                    const msg_len = std.mem.readInt(u32, diag_bytes[doff + 40 ..][0..4], .little);
                    const msg_end = @as(usize, msg_off) +| @as(usize, msg_len);
                    const msg_text = if (msg_end <= text_bytes.len) text_bytes[@as(usize, msg_off)..msg_end] else "";
                    const kname = aotUserDiagName(kind);
                    if (msg_text.len > 0) {
                        if (loc_mod != std.math.maxInt(u32)) {
                            if (aotUserDiagIsError(kind)) {
                                Output.prettyErrorln("<r><red>error<r><d>:<r> [{s}] {s} (mod={d} pos={d})", .{ kname, msg_text, loc_mod, loc_pos });
                            } else {
                                Output.prettyErrorln("<r><yellow>warn<r><d>:<r> [{s}] {s} (mod={d} pos={d})", .{ kname, msg_text, loc_mod, loc_pos });
                            }
                        } else {
                            if (aotUserDiagIsError(kind)) {
                                Output.prettyErrorln("<r><red>error<r><d>:<r> [{s}] {s}", .{ kname, msg_text });
                            } else {
                                Output.prettyErrorln("<r><yellow>warn<r><d>:<r> [{s}] {s}", .{ kname, msg_text });
                            }
                        }
                    } else if (loc_mod != std.math.maxInt(u32)) {
                        if (aotUserDiagIsError(kind)) {
                            Output.prettyErrorln("<r><red>error<r><d>:<r> [{s}] count={d} (mod={d} pos={d})", .{ kname, count, loc_mod, loc_pos });
                        } else {
                            Output.prettyErrorln("<r><yellow>warn<r><d>:<r> [{s}] count={d} (mod={d} pos={d})", .{ kname, count, loc_mod, loc_pos });
                        }
                    } else {
                        if (aotUserDiagIsError(kind)) {
                            Output.prettyErrorln("<r><red>error<r><d>:<r> [{s}] count={d}", .{ kname, count });
                        } else {
                            Output.prettyErrorln("<r><yellow>warn<r><d>:<r> [{s}] count={d}", .{ kname, count });
                        }
                    }
                }
                Output.flush();
            }
            if (err_bytes.len > 0 || img_len == 0) {
                let off: usize = 0;
                let rec_idx: usize = 0;
                while (off + 44 <= err_bytes.len) : (off += 44) {
                    const kind = std.mem.readInt(u32, err_bytes[off..][0..4], .little);
                    const func_id = std.mem.readInt(u32, err_bytes[off + 4 ..][0..4], .little);
                    const blk_id = std.mem.readInt(u32, err_bytes[off + 8 ..][0..4], .little);
                    const val_id = std.mem.readInt(u32, err_bytes[off + 12 ..][0..4], .little);
                    const layout_id = std.mem.readInt(u32, err_bytes[off + 16 ..][0..4], .little);
                    const limit_id = std.mem.readInt(u32, err_bytes[off + 20 ..][0..4], .little);
                    const count = std.mem.readInt(u32, err_bytes[off + 24 ..][0..4], .little);
                    const loc_mod = std.mem.readInt(u32, err_bytes[off + 28 ..][0..4], .little);
                    const loc_pos = std.mem.readInt(u32, err_bytes[off + 32 ..][0..4], .little);
                    const msg_off = std.mem.readInt(u32, err_bytes[off + 36 ..][0..4], .little);
                    const msg_len = std.mem.readInt(u32, err_bytes[off + 40 ..][0..4], .little);
                    const msg_end = @as(usize, msg_off) +| @as(usize, msg_len);
                    const msg_text = if (msg_end <= text_bytes.len) text_bytes[@as(usize, msg_off)..msg_end] else "";
                    Output.prettyErrorln("error: aot internal_err[{d}]: kind={d} fn={d} blk={d} val={d} layout={d} limit={d} count={d} loc=({d},{d}) msg=\"{s}\"", .{ rec_idx, kind, func_id, blk_id, val_id, layout_id, limit_id, count, loc_mod, loc_pos, msg_text });
                    rec_idx += 1;
                }
                if (err_bytes.len == 0 && img_len == 0) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> AOT engine produced an empty image", {});
                }
                if (bun.getenvZ("BUN_DEBUG_AOT") != null) {
                    if (err_bytes.len > 0) {
                        const dump_len = @min(err_bytes.len, @as(usize, 128));
                        let hex_buf: [256]u8 = undefined;
                        let asc_buf: [128]u8 = undefined;
                        const hex_chars = "0123456789abcdef";
                        let i: usize = 0;
                        while (i < dump_len) : (i += 1) {
                            const b = err_bytes[i];
                            hex_buf[i * 2] = hex_chars[b >> 4];
                            hex_buf[i * 2 + 1] = hex_chars[b & 0x0F];
                            asc_buf[i] = if (b >= 32 && b < 127) b else '.';
                        }
                        Output.prettyErrorln("aot internal_errs hex[{d}]: {s} | ascii: {s}", .{ dump_len, hex_buf[0 .. dump_len * 2], asc_buf[0..dump_len] });
                    }
                    if (text_bytes.len > 0) Output.prettyErrorln("aot text[{d}]: {s}", .{ @min(text_bytes.len, @as(usize, 512)), text_bytes[0..@min(text_bytes.len, @as(usize, 512))] });
                }
            }
            const skip_executable = if (t := ctx.bundler_options.aot_testing) strings.eqlComptime(t, "NoExecutable") else false;
            let embed_ok = false;
            if (err_bytes.len == 0 && img_len > 0) {
                if (skip_executable) {
                    embed_ok = true;
                } else if (img := res.image()) {
                    const asks_for_this_bun = ctx.bundler_options.compile_executable_path == null &&
                        compile_target.os == bun.Environment.os &&
                        compile_target.arch == bun.Environment.arch;
                    const has_launcher = ctx.bundler_options.compile_runtime && asks_for_this_bun && aot_embed.writesProgramAlone();
                    if (has_launcher || !ctx.bundler_options.compile_runtime) {
                        let eff_outfile: []const u8 = outfile;
                        let eff_outfile_owned: ([]u8)? = null;
                        defer if (eo := eff_outfile_owned) ctx.allocator.free(eo);
                        if (!ctx.bundler_options.compile_runtime && (eff_outfile.len == 0 || strings.eqlComptime(eff_outfile, "."))) {
                            const base = std.fs.path.basename(entry_path);
                            const ext = std.fs.path.extension(base);
                            let stem = if (ext.len > 0) base[0 .. base.len - ext.len] else base;
                            if (strings.eqlComptime(stem, "index") && eff_outfile.len == 0) {
                                if (dir_p := std.fs.path.dirname(entry_path)) {
                                    const dir_base = std.fs.path.basename(dir_p);
                                    if (dir_base.len > 0 && !strings.eqlComptime(dir_base, ".") && !strings.eqlComptime(dir_base, "..")) {
                                        stem = dir_base;
                                    }
                                }
                            }
                            if (stem.len == 0) stem = "index";
                            eff_outfile_owned = std.fmt.allocPrint(ctx.allocator, "{s}.aot", .{stem}) catch null;
                            if (eo := eff_outfile_owned) eff_outfile = eo;
                        }
                        embed_ok = aot_embed.writeProgramFile(ctx.allocator, img, eff_outfile, entry_path, has_launcher);
                        if (embed_ok && !ctx.bundler_options.compile_runtime) {
                            printProgramFileRunWith(ctx.allocator, eff_outfile);
                        }
                    } else {
                        embed_ok = aot_embed.embedIntoExecutable(
                            ctx.allocator,
                            img,
                            outfile,
                            entry_path,
                            ctx.bundler_options.windows,
                            compile_target,
                            ctx.bundler_options.compile_executable_path,
                            if (ctx.bundler_options.aot_symbols) res.symbols() else "",
                        );
                    }
                }
            }
            if (embed_ok) {
                if (check_val := ctx.bundler_options.aot_check) {
                    Output.prettyln("Built with developer options: --aot-check={s}", .{check_val});
                    Output.flush();
                }
            }
            if (explain_mask != 0 && err_bytes.len == 0 && img_len > 0) {
                emitExplainReports(ctx.allocator, explain_mask, &res, &aot_texts);
            }
            res.~init();
            Global.exit(if (embed_ok) 0 else 1);
            return;
        }

        if (ctx.bundler_options.compile) {
            if (ctx.bundler_options.transform_only) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> --compile does not support --no-bundle", {});
                Global.exit(1);
                return;
            }

            // Check if all entrypoints are HTML files for standalone HTML mode
            const has_all_html_entrypoints = brk: {
                if (this_transpiler.options.entry_points.len == 0) break :brk false;
                for (entry_point of this_transpiler.options.entry_points) {
                    if (!strings.hasSuffixComptime(entry_point, ".html")) break :brk false;
                }
                break :brk true;
            };

            if (user_requested_browser_target && has_all_html_entrypoints) {
                // --compile --target=browser with all HTML entrypoints: produce self-contained HTML
                ctx.args.target = .browser;
                if (ctx.bundler_options.code_splitting) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> cannot use --compile --target browser with --splitting", {});
                    Global.exit(1);
                    return;
                }
                if (ctx.bundler_options.compile_assets.len > 0) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> cannot use --compile --target browser with --asset", {});
                    Global.exit(1);
                    return;
                }

                this_transpiler.options.compile_to_standalone_html = true;
                // This is not a bun executable compile - clear compile flags
                this_transpiler.options.compile = false;
                ctx.bundler_options.compile = false;

                if (ctx.bundler_options.outdir.len == 0 && outfile.len == 0) {
                    outfile = std.fs.path.basename(this_transpiler.options.entry_points[0]);
                }

                this_transpiler.options.supports_multiple_outputs = ctx.bundler_options.outdir.len > 0;
            } else {
                // Standard --compile: produce standalone bun executable
                if (ctx.bundler_options.outdir.len > 0) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> cannot use --compile with --outdir", {});
                    Global.exit(1);
                    return;
                }

                const base_public_path = bun.StandaloneModuleGraph.targetBasePublicPath(compile_target.os, "root/");

                this_transpiler.options.public_path = base_public_path;

                if (outfile.len == 0) {
                    outfile = std.fs.path.basename(this_transpiler.options.entry_points[0]);
                    const ext = std.fs.path.extension(outfile);
                    if (ext.len > 0) {
                        outfile = outfile[0 .. outfile.len - ext.len];
                    }

                    if (strings.eqlComptime(outfile, "index")) {
                        outfile = std.fs.path.basename(std.fs.path.dirname(this_transpiler.options.entry_points[0]) ?? "index");
                        was_renamed_from_index = !strings.eqlComptime(outfile, "index");
                    }

                    if (strings.eqlComptime(outfile, "bun")) {
                        outfile = std.fs.path.basename(std.fs.path.dirname(this_transpiler.options.entry_points[0]) ?? "bun");
                    }
                }

                // If argv[0] is "bun" or "bunx", we don't check if the binary is standalone
                if (strings.eqlComptime(outfile, "bun") || strings.eqlComptime(outfile, "bunx")) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> cannot use --compile with an output file named 'bun' because bun won't realize it's a standalone executable. Please choose a different name for --outfile", {});
                    Global.exit(1);
                    return;
                }

                const raw_outfile = if (outfile.len == 0 || strings.eqlComptime(outfile, ".") || strings.eqlComptime(outfile, "..") || strings.eqlComptime(outfile, "../"))
                    "index"
                else
                    outfile;
                this_transpiler.options.compile_entry_point_name = bun.path.basename(raw_outfile);
            }
        }

        if (ctx.bundler_options.transform_only) {
            // Check if any entry point is an HTML file
            for (entry_point of this_transpiler.options.entry_points) {
                if (strings.hasSuffixComptime(entry_point, ".html")) {
                    Output.prettyErrorln("<r><red>error<r><d>:<r> HTML imports are only supported when bundling", {});
                    Global.exit(1);
                    return;
                }
            }
        }

        if (ctx.bundler_options.outdir.len == 0 && !ctx.bundler_options.compile && fetcher == null) {
            if (this_transpiler.options.entry_points.len > 1) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> Must use <b>--outdir<r> when specifying more than one entry point.", {});
                Global.exit(1);
                return;
            }
            if (this_transpiler.options.code_splitting) {
                Output.prettyErrorln("<r><red>error<r><d>:<r> Must use <b>--outdir<r> when code splitting is enabled", {});
                Global.exit(1);
                return;
            }
        }

        let src_root_dir_buf: bun.PathBuffer = undefined;
        const src_root_dir: string = brk1: {
            const path = brk2: {
                if (ctx.bundler_options.root_dir.len > 0) {
                    break :brk2 ctx.bundler_options.root_dir;
                }

                if (this_transpiler.options.entry_points.len == 1) {
                    break :brk2 std.fs.path.dirname(this_transpiler.options.entry_points[0]) ?? ".";
                }

                break :brk2 resolve_path.getIfExistsLongestCommonPath(this_transpiler.options.entry_points) ?? ".";
            };

            let dir = bun.FD.fromStdDir(bun.openDirForPath(&(std.posix.toPosixPath(path)?)) catch e => {
                const err_name = if (e == error.FileNotFound) "ENOENT" else if (e == error.NotDir) "ENOTDIR" else if (e == error.AccessDenied) "EACCES" else @errorName(e);
                Output.prettyErrorln("<r><red>error<r><d>:<r> could not open the root directory {f}: {s}", .{ bun.fmt.quote(path), err_name });
                Global.exit(1);
            });
            const _dir_guard = CloseGuard<@TypeOf(dir)>{ val: dir };
            * = _dir_guard;

            break :brk1 dir.getFdPath(&src_root_dir_buf) catch e => {
                Output.prettyErrorln("<r><red>{s}<r> resolving root directory {f}", .{ @errorName(e), bun.fmt.quote(path) });
                Global.exit(1);
            };
        };

        this_transpiler.options.root_dir = src_root_dir;
        this_transpiler.options.code_splitting = ctx.bundler_options.code_splitting;
        this_transpiler.options.transform_only = ctx.bundler_options.transform_only;

        this_transpiler.options.env.behavior = ctx.bundler_options.env_behavior;
        this_transpiler.options.env.prefix = ctx.bundler_options.env_prefix;

        const requested_node_env: transpiler.RequestedNodeEnv = if (ctx.bundler_options.development)
            .development
        else if (ctx.bundler_options.production)
            .production
        else
            .production_by_default;
        this_transpiler.setNodeEnvOfProcess(requested_node_env)?;

        this_transpiler.configureDefines() catch e => {
            if (log.msgs.items.len > 0) {
                log.print(Output.errorWriter()) catch {};
            } else {
                Output.errorWriter().print("error: {s}\n", .{@errorName(e)}) catch {};
            }
            Output.flush();
            exitOrWatch(1, ctx.debug.hot_reload == .watch);
        };
        this_transpiler.configureLinker();

        if (this_transpiler.options.react_fast_refresh && this_transpiler.options.production) {
            Output.errGeneric("--react-fast-refresh requires --development", {});
            Global.exit(1);
        }

        if (!this_transpiler.options.production && this_transpiler.options.force_node_env == .development) {
            this_transpiler.options.conditions.appendSlice(&.{"development"})?;
        }

        this_transpiler.resolver.opts = this_transpiler.options;
        this_transpiler.resolver.env_loader = this_transpiler.env;

        // Whatever tsconfig.json says: React's production build has no `jsxDEV`.
        if (this_transpiler.buildsForProduction()) {
            this_transpiler.options.jsx.development = false;
            this_transpiler.resolver.opts.jsx.development = false;
        }

        switch (ctx.debug.macros) {
            .disable => {
                this_transpiler.options.no_macros = true;
            },
            .map => |macros| {
                this_transpiler.options.macro_remap = macros;
            },
            .unspecified => {},
        }

        let client_transpiler: transpiler.Transpiler = undefined;
        if (this_transpiler.options.server_components) {
            client_transpiler = transpiler.Transpiler.init(allocator, log, ctx.args, null)?;
            client_transpiler.options = this_transpiler.options;
            client_transpiler.options.target = .browser;
            client_transpiler.options.server_components = true;
            client_transpiler.options.conditions = this_transpiler.options.conditions.clone()?;
            this_transpiler.options.conditions.appendSlice(&.{"react-server"})?;
            this_transpiler.options.react_fast_refresh = false;
            this_transpiler.options.minify_syntax = true;
            client_transpiler.options.minify_syntax = true;
            let define_data: options.defines.UserDefines? = null;
            if (user_defines := ctx.args.define) {
                define_data = options.Define.Data.fromInput(options.stringHashMapFromArrays(
                    options.defines.RawDefines,
                    allocator,
                    user_defines.keys.len + 4,
                    user_defines.keys,
                    user_defines.values,
                )?, ctx.args.drop, log, allocator)?;
            }
            client_transpiler.options.define = options.Define.init(
                allocator,
                define_data,
                null,
                this_transpiler.options.define.drop_debugger,
                this_transpiler.options.dead_code_elimination && this_transpiler.options.minify_syntax,
            )?;

            bun.bake.addImportMetaDefines(allocator, this_transpiler.options.define, .development, .server)?;
            bun.bake.addImportMetaDefines(allocator, client_transpiler.options.define, .development, .client)?;

            this_transpiler.resolver.opts = this_transpiler.options;
            this_transpiler.resolver.env_loader = this_transpiler.env;
            client_transpiler.resolver.opts = client_transpiler.options;
            client_transpiler.resolver.env_loader = client_transpiler.env;
        }

        // var env_loader = this_transpiler.env;

        if (ctx.debug.dump_environment_variables) {
            this_transpiler.dumpEnvironmentVariables();
            return;
        }

        let reachable_file_count: usize = 0;
        let minify_duration: u64 = 0;
        let input_code_length: u64 = 0;

        let output_files: []options.OutputFile = brk: {
            if (ctx.bundler_options.transform_only) {
                this_transpiler.options.import_path_format = .relative;
                this_transpiler.options.allow_runtime = false;
                this_transpiler.resolver.opts.allow_runtime = false;

                // TODO: refactor this .transform function
                const result = this_transpiler.transform(
                    ctx.allocator,
                    ctx.log,
                    ctx.args,
                )?;

                if (log.hasErrors()) {
                    log.print(Output.errorWriter())?;

                    if (result.errors.len > 0 || result.output_files.len == 0) {
                        Output.flush();
                        exitOrWatch(1, ctx.debug.hot_reload == .watch);
                        unreachable;
                    }
                }

                if (ctx.bundler_options.metafile.len > 0 || ctx.bundler_options.metafile_md.len > 0) {
                    let mf = std.array_list.Managed(u8).init(allocator);
                    defer mf.deinit();
                    const w = mf.writer();
                    const abs_mf = ctx.bundler_options.abs_paths_metafile;
                    let cwd_buf: bun.PathBuffer = undefined;
                    const cwd = bun.getcwd(&cwd_buf) catch "";

                    let src_contents_list = std.array_list.Managed([]const u8).init(allocator);
                    defer src_contents_list.deinit();
                    for (f of result.output_files) {
                        const read_bytes: ([]const u8)? = if (f.src_path.text.len > 0)
                            std.fs.cwd().readFileAlloc(allocator, f.src_path.text, 64 * 1024 * 1024) catch null
                        else
                            null;
                        const contents = read_bytes ?? (if (f.value == .buffer) f.value.buffer.bytes else "");
                        src_contents_list.append(contents)?;
                    }

                    w.writeAll("{\n  \"inputs\": {")?;
                    let first_in = true;
                    let fi_in: usize = 0;
                    for (f of result.output_files) {
                        const contents = src_contents_list.items[fi_in];
                        fi_in += 1;
                        const in_path = if (abs_mf) f.src_path.text else f.src_path.pretty;
                        if (in_path.len == 0) continue;
                        if (!first_in) w.writeAll(",")?;
                        first_in = false;
                        const in_bytes = if (contents.len > 0) contents.len else f.size;
                        w.print("\n    {f}: {{\n      \"bytes\": {d},\n      \"imports\": []\n    }}", .{
                            bun.fmt.formatJSONStringUTF8(in_path, .{}),
                            in_bytes,
                        })?;
                    }
                    w.writeAll("\n  },\n  \"outputs\": {")?;
                    let first_out = true;
                    let fi_out: usize = 0;
                    for (f of result.output_files) {
                        const contents = src_contents_list.items[fi_out];
                        fi_out += 1;
                        const in_path = if (abs_mf) f.src_path.text else f.src_path.pretty;
                        const raw_dest = if (f.dest_path.len > 0) f.dest_path else std.fs.path.basename(in_path);
                        const out_path = if (abs_mf && !std.fs.path.isAbsolute(raw_dest)) brk_p: {
                            const clean = if (bun.strings.hasPrefixComptime(raw_dest, "./")) raw_dest[2..] else raw_dest;
                            const outdir = ctx.bundler_options.outdir;
                            if (outdir.len > 0) {
                                if (std.fs.path.isAbsolute(outdir)) {
                                    break :brk_p std.fs.path.resolve(allocator, &[outdir, clean])?;
                                }
                                break :brk_p std.fs.path.resolve(allocator, &[cwd, outdir, clean])?;
                            }
                            break :brk_p std.fs.path.resolve(allocator, &[cwd, clean])?;
                        } else raw_dest;
                        if (!first_out) w.writeAll(",")?;
                        first_out = false;
                        w.print("\n    {f}: {{\n      \"bytes\": {d},\n      \"inputs\": {{", .{
                            bun.fmt.formatJSONStringUTF8(out_path, .{}),
                            f.size,
                        })?;
                        if (in_path.len > 0) {
                            w.print("\n        {f}: {{\n          \"bytesInOutput\": {d}\n        }}\n      ", .{
                                bun.fmt.formatJSONStringUTF8(in_path, .{}),
                                f.size,
                            })?;
                        }

                        // Collect external imports and exports for --no-bundle output
                        let ext_imp_paths = std.array_list.Managed([]const u8).init(allocator);
                        defer ext_imp_paths.deinit();
                        let ext_imp_kinds = std.array_list.Managed([]const u8).init(allocator);
                        defer ext_imp_kinds.deinit();
                        let parsed_exports = std.array_list.Managed([]const u8).init(allocator);
                        defer parsed_exports.deinit();

                        if (f.loader.isJavaScriptLike() && contents.len > 0) {
                            let parse_log = bun.logger.Log.init(allocator);
                            defer parse_log.deinit();
                            const src = bun.logger.Source.initPathString(f.src_path.text, contents);
                            let jsx_opts = this_transpiler.options.jsx;
                            jsx_opts.parse = f.loader.isJSX();
                            let parse_opts = bun.js_parser.Parser.Options.init(jsx_opts, f.loader);
                            parse_opts.transform_only = true;
                            parse_opts.features.no_macros = true;
                            if (parsed_opt := this_transpiler.resolver.caches.js.parse(allocator, parse_opts, this_transpiler.options.define, &parse_log, &src) catch null) {
                                switch (parsed_opt) {
                                    .ast => |ast| {
                                        for (rec of ast.import_records.slice()) {
                                            const is_ext = !rec.source_index.isValid() &&
                                                !rec.flags.is_unused &&
                                                !rec.flags.is_internal &&
                                                !rec.flags.imports_chunk &&
                                                !rec.path.is_disabled &&
                                                rec.kind != .internal;
                                            if (is_ext) {
                                                ext_imp_paths.append(rec.path.text)?;
                                                ext_imp_kinds.append(if (rec.kind == .at_conditional) "import-rule" else rec.kind.label())?;
                                            }
                                        }
                                        for (exp_name of ast.named_exports.keys()) {
                                            parsed_exports.append(exp_name)?;
                                        }
                                    },
                                    else => {},
                                }
                            }
                        } else if (f.loader.isCSS() && contents.len > 0) {
                            let css_log = bun.logger.Log.init(allocator);
                            defer css_log.deinit();
                            const css_opts = bun.css.ParserOptions.default(allocator, &css_log);
                            const css_parsed = bun.css.StyleSheet(bun.css.DefaultAtRule).parse(allocator, contents, css_opts, null, bun.bundle_v2.Index.init(0));
                            switch (css_parsed) {
                                .result => |pair| {
                                    const sheet = pair[0];
                                    for (rule of sheet.rules.v.items) {
                                        switch (rule) {
                                            .@"import" => |imp_rule| {
                                                ext_imp_paths.append(imp_rule.url)?;
                                                ext_imp_kinds.append("import-rule")?;
                                            },
                                            else => {},
                                        }
                                    }
                                },
                                .err => {},
                            }
                        }

                        w.writeAll("},\n      \"imports\": [")?;
                        let imp_i: usize = 0;
                        while (imp_i < ext_imp_paths.items.len) : (imp_i += 1) {
                            if (imp_i > 0) w.writeAll(",")?;
                            w.print("\n        {{\n          \"path\": {f},\n          \"kind\": {f},\n          \"external\": true\n        }}", .{
                                bun.fmt.formatJSONStringUTF8(ext_imp_paths.items[imp_i], .{}),
                                bun.fmt.formatJSONStringUTF8(ext_imp_kinds.items[imp_i], .{}),
                            })?;
                        }
                        if (ext_imp_paths.items.len > 0) {
                            w.writeAll("\n      ")?;
                        }
                        w.writeAll("],\n      \"exports\": [")?;
                        const final_exports = if (f.exports.names.len > 0) f.exports.names else parsed_exports.items;
                        let first_exp = true;
                        for (exp of final_exports) {
                            if (!first_exp) w.writeAll(",")?;
                            first_exp = false;
                            w.print("\n        {f}", .{bun.fmt.formatJSONStringUTF8(exp, .{})})?;
                        }
                        if (!first_exp) {
                            w.writeAll("\n      ")?;
                        }
                        w.writeAll("]")?;
                        if (in_path.len > 0) {
                            w.print(",\n      \"entryPoint\": {f}", .{bun.fmt.formatJSONStringUTF8(in_path, .{})})?;
                        }
                        w.writeAll("\n    }")?;
                    }
                    w.writeAll("\n  }\n}\n")?;
                    const metafile_json = mf.items;
                    if (ctx.bundler_options.metafile.len > 0) {
                        const file_res = bun.sys.File.makeOpen(ctx.bundler_options.metafile, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664);
                        if (file_res == .err) {
                            Output.err(file_res.err, "could not open metafile {f}", .{bun.fmt.quote(ctx.bundler_options.metafile)});
                            exitOrWatch(1, ctx.debug.hot_reload == .watch);
                        }
                        const file = file_res.result;
                        const _file_guard = CloseGuard<@TypeOf(file)>{ val: file };
                        * = _file_guard;
                        switch (file.writeAll(metafile_json)) {
                            .result => {},
                            .err => |e| {
                                Output.err(e, "could not write metafile {f}", .{bun.fmt.quote(ctx.bundler_options.metafile)});
                                exitOrWatch(1, ctx.debug.hot_reload == .watch);
                                unreachable;
                            },
                        }
                    }
                    if (ctx.bundler_options.metafile_md.len > 0) {
                        const metafile_md = MetafileBuilder.generateMarkdown(allocator, metafile_json) catch e => blk: {
                            Output.warn("Failed to generate markdown metafile: {s}", .{@errorName(e)});
                            break :blk null;
                        };
                        if (md_content := metafile_md) {
                            const _md_guard = FreeGuard<@TypeOf(md_content)>{ allocator: allocator, slice: md_content };
                            * = _md_guard;
                            const file_res = bun.sys.File.makeOpen(ctx.bundler_options.metafile_md, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664);
                            if (file_res == .err) {
                                Output.err(file_res.err, "could not open metafile-md {f}", .{bun.fmt.quote(ctx.bundler_options.metafile_md)});
                                exitOrWatch(1, ctx.debug.hot_reload == .watch);
                            }
                            const file = file_res.result;
                            const _file_guard = CloseGuard<@TypeOf(file)>{ val: file };
                            * = _file_guard;
                            switch (file.writeAll(md_content)) {
                                .result => {},
                                .err => |e| {
                                    Output.err(e, "could not write metafile-md {f}", .{bun.fmt.quote(ctx.bundler_options.metafile_md)});
                                    exitOrWatch(1, ctx.debug.hot_reload == .watch);
                                    unreachable;
                                },
                            }
                        }
                    }
                }

                break :brk result.output_files;
            }

            if (ctx.bundler_options.outdir.len == 0 && outfile.len > 0 && !ctx.bundler_options.compile) {
                this_transpiler.options.entry_naming = std.fmt.allocPrint(allocator, "./{s}", .{
                    std.fs.path.basename(outfile),
                })?;
                if (dir := std.fs.path.dirname(outfile))
                    ctx.bundler_options.outdir = dir;
                this_transpiler.resolver.opts.entry_naming = this_transpiler.options.entry_naming;
            }

            const build_result = BundleV2.generateFromCLI(
                &this_transpiler,
                allocator,
                bun.jsc.AnyEventLoop.init(ctx.allocator),
                ctx.debug.hot_reload == .watch,
                &reachable_file_count,
                &minify_duration,
                &input_code_length,
                fetcher,
            ) catch e => {
                if (log.msgs.items.len > 0) {
                    log.print(Output.errorWriter())?;
                } else {
                    Output.errorWriter().print("error: {s}", .{@errorName(e)})?;
                }

                Output.flush();
                exitOrWatch(1, ctx.debug.hot_reload == .watch);
            };

            // Write metafile if requested
            if (metafile_json := build_result.metafile) {
                if (ctx.bundler_options.metafile.len > 0) {
                    // Use makeOpen which auto-creates parent directories on failure
                    const file_res = bun.sys.File.makeOpen(ctx.bundler_options.metafile, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664);
                    if (file_res == .err) {
                        Output.err(file_res.err, "could not open metafile {f}", .{bun.fmt.quote(ctx.bundler_options.metafile)});
                        exitOrWatch(1, ctx.debug.hot_reload == .watch);
                    }
                    const file = file_res.result;
                    const _file_guard = CloseGuard<@TypeOf(file)>{ val: file };
                    * = _file_guard;

                    switch (file.writeAll(metafile_json)) {
                        .result => {},
                        .err => |e| {
                            Output.err(e, "could not write metafile {f}", .{bun.fmt.quote(ctx.bundler_options.metafile)});
                            exitOrWatch(1, ctx.debug.hot_reload == .watch);
                            unreachable;
                        },
                    }
                }

                // Write markdown metafile if requested
                if (ctx.bundler_options.metafile_md.len > 0) {
                    const metafile_md = MetafileBuilder.generateMarkdown(allocator, metafile_json) catch e => blk: {
                        Output.warn("Failed to generate markdown metafile: {s}", .{@errorName(e)});
                        break :blk null;
                    };
                    if (md_content := metafile_md) {
                        const _md_guard = FreeGuard<@TypeOf(md_content)>{ allocator: allocator, slice: md_content };
                        * = _md_guard;
                        const file_res = bun.sys.File.makeOpen(ctx.bundler_options.metafile_md, bun.O.WRONLY | bun.O.CREAT | bun.O.TRUNC, 0o664);
                        if (file_res == .err) {
                            Output.err(file_res.err, "could not open metafile-md {f}", .{bun.fmt.quote(ctx.bundler_options.metafile_md)});
                            exitOrWatch(1, ctx.debug.hot_reload == .watch);
                        }
                        const file = file_res.result;
                        const _file_guard = CloseGuard<@TypeOf(file)>{ val: file };
                        * = _file_guard;

                        switch (file.writeAll(md_content)) {
                            .result => {},
                            .err => |e| {
                                Output.err(e, "could not write metafile-md {f}", .{bun.fmt.quote(ctx.bundler_options.metafile_md)});
                                exitOrWatch(1, ctx.debug.hot_reload == .watch);
                                unreachable;
                            },
                        }
                    }
                }
            }

            break :brk build_result.output_files.items;
        };
        const bundled_end = std.time.nanoTimestamp();

        let had_err = false;
        dump: {
            const _flush_guard = OutputFlushGuard{};
            * = _flush_guard;
            let writer = Output.writerBuffered();
            let output_dir = this_transpiler.options.output_dir;

            const will_be_one_file =
                // --outdir is not supported with --compile
                // but you can still use --outfile
                // in which case, we should set the output dir to the dirname of the outfile
                // https://github.com/oven-sh/bun/issues/8697
                ctx.bundler_options.compile ||
                (output_files.len == 1 && output_files[0].value == .buffer);

            if (output_dir.len == 0 && outfile.len > 0 && will_be_one_file) {
                if (d := std.fs.path.dirname(outfile)) {
                    output_dir = d;
                } else {
                    output_dir = ".";
                }
                if (ctx.bundler_options.compile) {
                    // If the first output file happens to be a client-side chunk imported server-side
                    // then don't rename it to something else, since an HTML
                    // import manifest might depend on the file path being the
                    // one we think it should be.
                    for (*f of output_files) {
                        if (f.output_kind == .@"entry-point" && (f.side ?? .server) == .server) {
                            f.dest_path = std.fs.path.basename(outfile);
                            break;
                        }
                    }
                } else {
                    output_files[0].dest_path = std.fs.path.basename(outfile);
                }
            }

            let compile_assets_files = std.array_list.Managed(options.OutputFile).init(bun.default_allocator);
            defer compile_assets_files.deinit();
            if (ctx.bundler_options.compile && ctx.bundler_options.compile_assets.len > 0) {
                bun.handleOom(compile_assets_files.appendSlice(output_files));
                const effective_outfile = if (outfile.len == 0 || strings.eqlComptime(outfile, ".") || strings.eqlComptime(outfile, "..") || strings.eqlComptime(outfile, "../"))
                    "index"
                else
                    outfile;
                if (err_msg := collectCompileAssets(
                    bun.default_allocator,
                    ctx.bundler_options.compile_assets,
                    effective_outfile,
                    &compile_assets_files,
                )) {
                    Output.errGeneric("{s}", .{err_msg});
                    unsafe { bun.default_allocator.free(err_msg); }
                    exitOrWatch(1, ctx.debug.hot_reload == .watch);
                    unreachable;
                }
                output_files = compile_assets_files.items;
            }

            if (!ctx.bundler_options.compile) {
                if (outfile.len == 0 && output_files.len == 1 && ctx.bundler_options.outdir.len == 0) {
                    // if --no-bundle is passed, it won't have an output dir
                    if (output_files[0].value == .buffer)
                        writer.writeAll(output_files[0].value.buffer.bytes)?;
                    break :dump;
                }
            }

            let root_path = output_dir;
            if (root_path.len == 0 && ctx.args.entry_points.len == 1) {
                if (d := std.fs.path.dirname(ctx.args.entry_points[0])) {
                    root_path = d;
                } else {
                    root_path = ".";
                }
            }

            const root_dir = if (root_path.len == 0 || strings.eqlComptime(root_path, "."))
                std.fs.cwd()
            else
                std.fs.cwd().makeOpenPath(root_path, {}) catch e => {
                    Output.err(e, "could not open output directory {f}", .{bun.fmt.quote(root_path)});
                    exitOrWatch(1, ctx.debug.hot_reload == .watch);
                    unreachable;
                };

            let all_paths = ctx.allocator.alloc(string, output_files.len)?;
            let max_path_len: usize = 0;
            for (i of 0..output_files.len) {
                all_paths[i] = output_files[i].dest_path;
            }

            const from_path = if (this_transpiler.options.transform_only) "" else resolve_path.longestCommonPath(all_paths);

            let size_padding: usize = 0;

            for (*f of output_files) {
                max_path_len = @max(
                    @max(from_path.len, f.dest_path.len) + 2 - from_path.len,
                    max_path_len,
                );
                size_padding = @max(size_padding, std.fmt.count("{f}", .{bun.fmt.size(f.size, {})}));
            }

            if (ctx.bundler_options.compile) {
                printSummary(
                    bundled_end,
                    minify_duration,
                    this_transpiler.options.minify_identifiers || this_transpiler.options.minify_whitespace || this_transpiler.options.minify_syntax,
                    input_code_length,
                    reachable_file_count,
                    output_files,
                );

                Output.flush();

                const is_cross_compile = !compile_target.isDefault();

                if (outfile.len == 0 || strings.eqlComptime(outfile, ".") || strings.eqlComptime(outfile, "..") || strings.eqlComptime(outfile, "../")) {
                    outfile = "index";
                }

                if (compile_target.os == .windows && !strings.hasSuffixComptime(outfile, ".exe")) {
                    outfile = std.fmt.allocPrint(allocator, "{s}.exe", .{outfile})?;
                } else if (was_renamed_from_index && !bun.strings.eqlComptime(outfile, "index")) {
                    // If we're going to fail due to EISDIR, we should instead pick a different name.
                    if (bun.sys.directoryExistsAt(bun.FD.fromStdDir(root_dir), outfile).asValue() ?? false) {
                        outfile = "index";
                    }
                }

                const result = bun.StandaloneModuleGraph.toExecutable(
                    compile_target,
                    allocator,
                    output_files,
                    root_dir,
                    this_transpiler.options.public_path,
                    outfile,
                    this_transpiler.env,
                    this_transpiler.options.output_format,
                    ctx.bundler_options.windows,
                    ctx.bundler_options.compile_exec_argv ?? "",
                    ctx.bundler_options.compile_executable_path,
                    {
                        disable_default_env_files: !ctx.bundler_options.compile_autoload_dotenv,
                        disable_autoload_bunfig: !ctx.bundler_options.compile_autoload_bunfig,
                        disable_autoload_tsconfig: !ctx.bundler_options.compile_autoload_tsconfig,
                        disable_autoload_package_json: !ctx.bundler_options.compile_autoload_package_json,
                    },
                    { jit_policy: ctx.bundler_options.compile_jit_policy },
                ) catch e => {
                    Output.printErrorln("failed to create executable: {s}", .{@errorName(e)});
                    Global.exit(1);
                };

                if (result != .success) {
                    Output.printErrorln("{s}", .{result.err.slice()});
                    Global.exit(1);
                }

                // Write external sourcemap files next to the compiled executable.
                // With --splitting, there can be multiple .map files (one per chunk).
                if (this_transpiler.options.source_map == .external) {
                    for (*f of output_files) {
                        if (f.output_kind == .sourcemap && f.value == .buffer) {
                            const sourcemap_bytes = f.value.buffer.bytes;
                            if (sourcemap_bytes.len == 0) continue;

                            // Use the sourcemap's own dest_path basename if available,
                            // otherwise fall back to {outfile}.map
                            const map_basename = if (f.dest_path.len > 0)
                                bun.path.basename(f.dest_path)
                            else brk: {
                                const exe_base = bun.path.basename(outfile);
                                break :brk if (compile_target.os == .windows && !strings.hasSuffixComptime(exe_base, ".exe"))
                                    std.fmt.allocPrint(allocator, "{s}.exe.map", .{exe_base})?
                                else
                                    std.fmt.allocPrint(allocator, "{s}.map", .{exe_base})?;
                            };

                            // root_dir already points to the outfile's parent directory,
                            // so use map_basename (not a path with directory components)
                            // to avoid writing to a doubled directory path.
                            let pathbuf: bun.PathBuffer = undefined;
                            switch (bun.jsc.Node.fs.NodeFS.writeFileWithPathBuffer(
                                &pathbuf,
                                {
                                    data: { buffer: {
                                        buffer: {
                                            ptr: unsafe { @constCast(sourcemap_bytes.ptr) },
                                            len: @as(u32, @truncate(sourcemap_bytes.len)),
                                            byte_len: @as(u32, @truncate(sourcemap_bytes.len)),
                                        },
                                    } },
                                    encoding: .buffer,
                                    dirfd: .fromStdDir(root_dir),
                                    file: { path: {
                                        string: bun.PathString.init(map_basename),
                                    } },
                                },
                            )) {
                                .err => |e| {
                                    Output.err(e, "failed to write sourcemap file '{s}'", .{map_basename});
                                    had_err = true;
                                },
                                .result => {},
                            }
                        }
                    }
                }

                const compiled_elapsed = @divTrunc(@as(i64, @truncate(std.time.nanoTimestamp() - bundled_end)), @as(i64, std.time.ns_per_ms));
                const compiled_elapsed_digit_count: isize = switch (compiled_elapsed) {
                    0...9 => 3,
                    10...99 => 2,
                    100...999 => 1,
                    1000...9999 => 0,
                    else => 0,
                };
                const padding_buf = "                ";
                const padding_ = padding_buf[0..@as(usize, i32(compiled_elapsed_digit_count))];
                Output.pretty("{s}", .{padding_});

                Output.printElapsedStdoutTrim(@as(f64, @floatFromInt(compiled_elapsed)));

                Output.pretty(" <green>compile<r>  <b><blue>{s}{s}<r>", .{
                    outfile,
                    if (compile_target.os == .windows && !strings.hasSuffixComptime(outfile, ".exe")) ".exe" else "",
                });

                if (is_cross_compile) {
                    Output.pretty(" <r><d>{f}<r>\n", .{compile_target});
                } else {
                    Output.pretty("\n", {});
                }

                break :dump;
            }

            if (log.errors == 0) {
                if (this_transpiler.options.transform_only) {
                    Output.prettyln("<green>Transpiled file in {d}ms<r>", .{
                        @divFloor(std.time.nanoTimestamp() - bun.cli.start_time, std.time.ns_per_ms),
                    });
                } else {
                    Output.prettyln("<green>Bundled {d} module{s} in {d}ms<r>", .{
                        reachable_file_count,
                        if (reachable_file_count == 1) "" else "s",
                        @divFloor(std.time.nanoTimestamp() - bun.cli.start_time, std.time.ns_per_ms),
                    });
                }
                Output.prettyln("\n", {});
                Output.flush();
            }

            for (*f of output_files) {
                size_padding = @max(size_padding, std.fmt.count("{f}", .{bun.fmt.size(f.size, {})}));
            }

            for (*f of output_files) {
                f.writeToDisk(root_dir, from_path) catch e => {
                    Output.err(e, "failed to write file '{f}'", .{bun.fmt.quote(f.dest_path)});
                    had_err = true;
                    continue;
                };

                bun.debugAssert(!std.fs.path.isAbsolute(f.dest_path));

                const rel_path = bun.strings.trimPrefixComptime(u8, f.dest_path, "./");

                // Print summary
                const padding_count = @max(2, @max(rel_path.len, max_path_len) - rel_path.len);
                writer.splatByteAll(' ', 2)?;

                if (Output.enable_ansi_colors_stdout) writer.writeAll(switch (f.output_kind) {
                    .@"entry-point" => Output.prettyFmt("<blue>", true),
                    .chunk => Output.prettyFmt("<cyan>", true),
                    .asset => Output.prettyFmt("<magenta>", true),
                    .sourcemap => Output.prettyFmt("<d>", true),
                    .bytecode => Output.prettyFmt("<d>", true),
                    .module_info => Output.prettyFmt("<d>", true),
                    .@"metafile-json", .@"metafile-markdown" => Output.prettyFmt("<green>", true),
                })?;

                writer.writeAll(rel_path)?;
                if (Output.enable_ansi_colors_stdout) {
                    // highlight big files
                    const warn_threshold: usize = switch (f.output_kind) {
                        .@"entry-point", .chunk => @as(usize, 128 * 1024),
                        .asset => @as(usize, 16 * 1024 * 1024),
                        else => std.math.maxInt(usize),
                    };
                    if (f.size > warn_threshold) {
                        writer.writeAll(Output.prettyFmt("<yellow>", true))?;
                    } else {
                        writer.writeAll("\x1b[0m")?;
                    }
                }

                writer.splatByteAll(' ', padding_count)?;
                writer.print("{f}  ", .{bun.fmt.size(f.size, {})})?;
                writer.splatByteAll(' ', size_padding - std.fmt.count("{f}", .{bun.fmt.size(f.size, {})}))?;

                if (Output.enable_ansi_colors_stdout) {
                    writer.writeAll("\x1b[2m")?;
                }
                writer.print("({s})", .{switch (f.output_kind) {
                    .@"entry-point" => "entry point",
                    .chunk => "chunk",
                    .asset => "asset",
                    .sourcemap => "source map",
                    .bytecode => "bytecode",
                    .module_info => "module info",
                    .@"metafile-json" => "metafile json",
                    .@"metafile-markdown" => "metafile markdown",
                }})?;
                if (Output.enable_ansi_colors_stdout)
                    writer.writeAll("\x1b[0m")?;
                writer.writeAll("\n")?;
            }

            Output.prettyln("\n", {});
        }

        log.print(Output.errorWriter())?;
        exitOrWatch(if (had_err) 1 else 0, ctx.debug.hot_reload == .watch);
    }
}

fn exitOrWatch(code: u8, watch: bool): noreturn {
    if (watch) {
        // the watcher thread will exit the process
        std.Thread.sleep(std.math.maxInt(u64) - 1);
    }
    Global.exit(code);
}

fn printSummary(bundled_end: i128, minify_duration: u64, minified: bool, input_code_length: usize, reachable_file_count: usize, output_files: []const options.OutputFile) {
    const padding_buf = "                ";

    const bundle_until_now = @divTrunc(@as(i64, @truncate(bundled_end - bun.cli.start_time)), @as(i64, std.time.ns_per_ms));

    const bundle_elapsed = if (minified)
        bundle_until_now - @as(i64, @intCast(minify_duration))
    else
        bundle_until_now;

    const minified_digit_count: usize = switch (minify_duration) {
        0...9 => 3,
        10...99 => 2,
        100...999 => 1,
        1000...9999 => 0,
        else => 0,
    };
    if (minified) {
        Output.pretty("{s}", .{padding_buf[0..minified_digit_count]});
        Output.printElapsedStdoutTrim(@as(f64, @floatFromInt(minify_duration)));
        const output_size = brk: {
            let total_size: u64 = 0;
            for (*f of output_files) {
                if (f.loader == .js) {
                    total_size += f.size_without_sourcemap;
                }
            }

            break :brk total_size;
        };
        // this isn't an exact size
        // we may inject sourcemaps or comments or import paths
        const delta: i64 = @as(i64, @intCast(@as(i65, @intCast(input_code_length)) - @as(i65, @intCast(output_size))));
        if (delta > 1024) {
            Output.prettyln(
                "  <green>minify<r>  -{f} <d>(estimate)<r>",
                .{
                    bun.fmt.size(@as(usize, @intCast(delta)), {}),
                },
            );
        } else if (-delta > 1024) {
            Output.prettyln(
                "  <b>minify<r>   +{f} <d>(estimate)<r>",
                .{
                    bun.fmt.size(@as(usize, i32(-delta)), {}),
                },
            );
        } else {
            Output.prettyln("  <b>minify<r>", {});
        }
    }

    const bundle_elapsed_digit_count: usize = switch (bundle_elapsed) {
        0...9 => 3,
        10...99 => 2,
        100...999 => 1,
        1000...9999 => 0,
        else => 0,
    };

    Output.pretty("{s}", .{padding_buf[0..@as(usize, i32(bundle_elapsed_digit_count))]});
    Output.printElapsedStdoutTrim(@as(f64, @floatFromInt(bundle_elapsed)));
    Output.prettyln(
        "  <green>bundle<r>  {d} modules",
        .{
            reachable_file_count,
        },
    );
}

type string = []const u8;

pub struct AotForwardOptions {
    compile_function_source: bool = true;
    compile_runtime: bool = true;
    compile_inspector: bool = false;
    compile_in_place: bool = false;
    obfuscate: bool = false;
    aot_allow_code_from_disk: bool = false;
    aot_record_order: bool = false;
    aot_symbols: bool = false;
    aot_erase_types: bool = false;
    aot_huge_heap: bool = false;
    counts_executions: bool = false;
    builtin_modules: bool = true;
    minify_identifiers: bool = false;
    minify_whitespace: bool = false;
    minify_syntax: bool = false;
    keep_names: bool = false;
    ignore_dce_annotations: bool = false;
    cwd: []const u8 = ".";
    external: []const []const u8 = [];
    packages_external: bool = false;
    preloads: []const []const u8 = [];
    user_define_keys: []const []const u8 = [];
    runs_tests: bool = false;
    entry_points_run_again: bool = false;
    runs_in_several_realms: bool = false;
    test_files: []const []const u8 = [];
    explain_mask: u16 = 0;
}

fn aotUserDiagMessage(kind: u32): []const u8 {
    return switch (kind) {
        0 => "a diagnostic without a kind was reported",
        1 => "the program exceeds a compiler limit",
        2 => "invalid regular expression literal",
        3 => "the value is declared 'int32', but it might not be an int32",
        4 => "the value is declared 'int32', but the constant is not an int32",
        5 => "the compiler can't prove every 'int32' that a dependency declares, so it tests them when the program runs",
        6 => "this assignment always throws: built-in objects are read-only in a compiled executable",
        7 => "this assignment throws if it runs: built-in objects are read-only in a compiled executable",
        8 => "this assignment has no effect: built-in objects are read-only in a compiled executable",
        9 => "this assignment fails if it makes a read-only property of a function that a class already extends: built-in objects are read-only in a compiled executable",
        10 => "the compiler can't read the property name here. This assignment throws if the name is an existing member, or one that compiled code relies on being absent: a compiled executable keeps both as they are on built-in objects",
        11 => "this import path isn't a constant, so it throws at run time if the file isn't in the executable. Add the file as an entry point, or build with --aot-allow-code-from-disk",
        12 => "this call loads a module whose name isn't a constant, so it throws at run time if the module isn't in the executable. Import the module by name, or build with --aot-allow-code-from-disk",
        13 => "the program passes require() to code that the compiler can't read, like the text given to vm.runInNewContext(). There it throws for a file that isn't in the executable. Add the file as an entry point, or build with --aot-allow-code-from-disk",
        14 => "a spy may replace the export, and the compiler didn't find that spy when it loaded the program. Code that imports it may keep calling the original, or the spy may be refused",
        15 => "a test may add a property to a built-in object, and the compiler didn't find that when it loaded the program. The object takes no new property, so adding it throws",
        16 => "function needs a stack frame over the limit",
        17 => "the program has too many property names",
        18 => "the program has too many functions",
        19 => "the regular expression runs in the interpreter",
        20 => "the pattern of this regular expression isn't a constant, so it may be compiled when the program runs",
        21 => "the WebAssembly module runs in the interpreter, as it does under 'bun run': Bun has no WebAssembly compiler for the target CPU",
        22 => "the WebAssembly module is not valid, so there is nothing to compile. Making a WebAssembly.Module of it throws a CompileError at run time",
        23 => "the compiled code of the WebAssembly module is too large",
        24 => "the compiler can't compile a function of the WebAssembly module",
        25 => "the WebAssembly module can't run: this build of Bun has no WebAssembly",
        26 => "--aot-order: the program has none of the functions that the order files list. Nothing is placed by them",
        else => aotUserDiagName(kind),
    };
}

fn aotUserDiagName(kind: u32): []const u8 {
    return switch (kind) {
        0 => "Unknown",
        1 => "LimitExceeded",
        2 => "InvalidRegExpLiteral",
        3 => "UnprovenInt32",
        4 => "ConstantNotInt32",
        5 => "UnprovenDependencyInt32",
        6 => "LockedBuiltinWriteAlwaysRuns",
        7 => "LockedBuiltinWriteMayRun",
        8 => "LockedBuiltinWriteIsIgnored",
        9 => "InheritedValueIsMadeReadOnly",
        10 => "LockedBuiltinWriteWithUnknownKey",
        11 => "NonConstantImportPath",
        12 => "NonConstantModuleName",
        13 => "RequirePassedToUnseenCode",
        14 => "UndetectedExportSpy",
        15 => "UndetectedBuiltinAddition",
        16 => "FrameTooLarge",
        17 => "TooManyIdentifiers",
        18 => "TooManyFunctions",
        19 => "RegExpWithoutCode",
        20 => "RegExpPatternNotConstant",
        21 => "WasmUnsupportedCPU",
        22 => "WasmInvalidModule",
        23 => "WasmCodeTooLarge",
        24 => "WasmFunctionNotCompiled",
        25 => "WasmDisabledInBuild",
        26 => "UnmatchedOrderFiles",
        else => "UserDiagnostic",
    };
}

fn aotUserDiagCode(kind: u32): u32 {
    return switch (kind) {
        3 => 100031,
        4 => 100032,
        5 => 100066,
        6, 7, 8, 9, 10 => 100014,
        11, 12, 13 => 100064,
        14, 15 => 100083,
        19, 20, 21, 22, 23, 24, 25, 26 => 100058,
        else => 100057,
    };
}

fn aotUserDiagIsLoadByUnknownName(kind: u32): bool {
    return kind == 11 || kind == 12 || kind == 13;
}

pub fn printAotUserDiagnostics(res: auto, texts: *const aot_compile.SourceTexts, cwd: []const u8, runs_tests: bool) {
    const diag_bytes = res.userDiagnosticsBytes();
    if (diag_bytes.len == 0) return;
    const text_bytes = res.sectionBytes(.Text);
    let doff: usize = 0;
    while (doff + 72 <= diag_bytes.len) : (doff += 72) {
        const kind = std.mem.readInt(u32, diag_bytes[doff..][0..4], .little);
        if (runs_tests && aotUserDiagIsLoadByUnknownName(kind)) continue;
        const loc_mod = std.mem.readInt(u32, diag_bytes[doff + 28 ..][0..4], .little);
        const loc_pos = std.mem.readInt(u32, diag_bytes[doff + 32 ..][0..4], .little);
        const msg_off = std.mem.readInt(u32, diag_bytes[doff + 36 ..][0..4], .little);
        const msg_len = std.mem.readInt(u32, diag_bytes[doff + 40 ..][0..4], .little);
        const msg_end = @as(usize, msg_off) +| @as(usize, msg_len);
        const msg_text = if (msg_end <= text_bytes.len) text_bytes[@as(usize, msg_off)..msg_end] else "";
        const code = aotUserDiagCode(kind);
        const body: []const u8 = if (msg_text.len > 0) msg_text else aotUserDiagMessage(kind);
        if (aotUserDiagIsError(kind)) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> TS{d}: {s}", .{ code, body });
        } else {
            Output.prettyErrorln("<r><yellow>warn<r><d>:<r> TS{d}: {s}", .{ code, body });
        }
        if (loc_mod != std.math.maxInt(u32)) {
            if (pos := resolveSourcePosFromTexts(texts, cwd, loc_mod, loc_pos)) {
                Output.prettyErrorln("{s}:{d}:{d}", .{ pos.path, pos.line, pos.column });
            }
        }
    }
    Output.flush();
}

fn aotUserDiagIsError(kind: u32): bool {
    return switch (kind) {
        0, 1, 2, 3, 4, 6, 16, 17, 18, 23, 24 => true,
        else => false,
    };
}

struct AotResolveState {
    resolver: *resolver_mod.Resolver!,
    externals: *const aot_options.Externals!,
}

fn aotMatchesExternals(externals: *const aot_options.Externals!, spec: []const u8): bool {
    const ext = unsafe { externals };
    if (ext.are_all_packages) {
        if (!std.mem.startsWith(u8, spec, "./") && !std.mem.startsWith(u8, spec, "../") && !std.mem.startsWith(u8, spec, "/")) {
            return true;
        }
    }
    for (pkg of ext.packages.items) {
        const p = pkg.items;
        if (std.mem.eql(u8, spec, p)) return true;
        if (spec.len > p.len && std.mem.startsWith(u8, spec, p) && spec[p.len] == '/') return true;
    }
    for (ep of ext.paths.items) {
        if (std.mem.eql(u8, spec, ep.items)) return true;
    }
    for (pat of ext.patterns.items) {
        const pre = pat.first.items;
        const suf = pat.second.items;
        if (spec.len >= pre.len + suf.len && std.mem.startsWith(u8, spec, pre) && std.mem.endsWith(u8, spec, suf)) {
            return true;
        }
    }
    return false;
}

fn aotResolveModuleCallback(
    ctx: *!?,
    allocator: std.mem.Allocator,
    importer: []const u8,
    specifier: []const u8,
): ([]u8)? {
    if (specifier.len == 0) return null;
    if (std.mem.startsWith(u8, specifier, "bun:") || std.mem.startsWith(u8, specifier, "node:") || std.mem.eql(u8, specifier, "bun")) {
        return null;
    }
    const raw_ctx = ctx ?? return null;
    const state: *AotResolveState! = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    if (aotMatchesExternals(unsafe { state.externals }, specifier)) return null;
    const source_dir = std.fs.path.dirname(importer) ?? ".";
    const res = unsafe {
        state.resolver.resolve(source_dir, specifier, .stmt) catch (
            state.resolver.resolve(source_dir, specifier, .require) catch return null
        )
    };
    if (res.flags.is_external) return null;
    if (p := res.pathConst()) {
        if (!p.isFile() || p.text.len == 0) return null;
        return allocator.dupe(u8, p.text) catch null;
    }
    return null;
}

pub fn emitProgramVia4Stage(allocator: std.mem.Allocator, entry_points: []const []const u8, debug_aot: bool, carrier_id: [16]u8, fwd: AotForwardOptions): aot_compile.ProgramBytes! {
    return emitProgramVia4StageWithTexts(allocator, entry_points, debug_aot, carrier_id, fwd, null);
}

pub fn emitProgramVia4StageWithTexts(allocator: std.mem.Allocator, entry_points: []const []const u8, debug_aot: bool, carrier_id: [16]u8, fwd: AotForwardOptions, out_texts: (*aot_compile.SourceTexts)?): aot_compile.ProgramBytes! {
    return emitProgramVia4StageWithTextsAndError(allocator, entry_points, debug_aot, carrier_id, fwd, out_texts, null);
}

pub fn emitProgramVia4StageWithError(allocator: std.mem.Allocator, entry_points: []const []const u8, debug_aot: bool, carrier_id: [16]u8, fwd: AotForwardOptions, out_error: (*std.array_list.Managed(u8))?): aot_compile.ProgramBytes! {
    return emitProgramVia4StageWithTextsAndError(allocator, entry_points, debug_aot, carrier_id, fwd, null, out_error);
}

pub fn emitProgramVia4StageWithTextsAndError(allocator: std.mem.Allocator, entry_points: []const []const u8, debug_aot: bool, carrier_id: [16]u8, fwd: AotForwardOptions, out_texts: (*aot_compile.SourceTexts)?, out_error: (*std.array_list.Managed(u8))?): aot_compile.ProgramBytes! {
    let aot_raw = aot_opts_types.AotOptions.init();
    defer aot_raw.~init();
    aot_raw.embeds_function_source = fwd.compile_function_source;
    aot_raw.output = if (fwd.compile_runtime) .WithRuntime else .ProgramFile;
    aot_raw.heap = if (fwd.aot_huge_heap) .Huge else .Standard;
    aot_raw.admits_inspector = fwd.compile_inspector;
    aot_raw.runs_in_place = fwd.compile_in_place;
    aot_raw.obfuscates = fwd.obfuscate;
    aot_raw.loads_code_from_disk = fwd.aot_allow_code_from_disk || fwd.runs_tests;
    aot_raw.only_tests_load_code_from_disk = fwd.runs_tests && !fwd.aot_allow_code_from_disk;
    aot_raw.records_order = fwd.aot_record_order;
    aot_raw.emits_symbols = fwd.aot_symbols;
    aot_raw.omits_builtin_modules = !fwd.builtin_modules;
    aot_raw.erases_types = fwd.aot_erase_types;
    aot_raw.runs_tests = fwd.runs_tests;
    aot_raw.entry_points_run_again = fwd.entry_points_run_again;
    aot_raw.runs_in_several_realms = fwd.runs_in_several_realms;
    aot_raw.counts_executions = fwd.counts_executions;
    aot_raw.explain = aot_opts_types.ExplainSet.fromBits(fwd.explain_mask);
    for (k of fwd.user_define_keys) {
        aot_raw.user_defined_names.pushSlice(k);
    }

    let owned_cwd: ([]u8)? = null;
    defer if (oc := owned_cwd) allocator.free(oc);
    let resolved_cwd: []const u8 = fwd.cwd;
    if (resolved_cwd.len == 0 || std.mem.eql(u8, resolved_cwd, ".")) {
        if (real := std.fs.cwd().realpathAlloc(allocator, ".") catch null) {
            owned_cwd = real;
            resolved_cwd = real;
        }
    }
    const mod_prefix: []const u8 = if (fwd.compile_in_place)
        ""
    else if (bun.Environment.isWindows)
        "B:/~BUN/root/"
    else
        "/$bunfs/root/";

    let ep_list = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    let paths = aot_options.PathOptions.init(allocator, mod_prefix, resolved_cwd)?;
    let load = aot_options.LoadOptions.init(allocator, resolved_cwd)?;
    load.omits_builtin_modules = !fwd.builtin_modules;
    load.externals.are_all_packages = fwd.packages_external;
    if (fwd.runs_tests) {
        load.test_run = aot_options.TestRunOptions{};
        for (tf of fwd.test_files) {
            if (tf.len == 0) continue;
            let tf_buf = std.array_list.Managed(u8).init(allocator);
            tf_buf.appendSlice(tf)?;
            load.test_files.append(move tf_buf)?;
        }
    }
    for (ext of fwd.external) {
        if (ext.len == 0) continue;
        if (star := std.mem.indexOfScalar(u8, ext, '*')) {
            let p1 = std.array_list.Managed(u8).init(allocator);
            p1.appendSlice(ext[0..star])?;
            let p2 = std.array_list.Managed(u8).init(allocator);
            p2.appendSlice(ext[star + 1 ..])?;
            load.externals.patterns.append(aot_options.BytePair{ first: move p1, second: move p2 })?;
        } else if (std.mem.startsWith(u8, ext, "./") || std.mem.startsWith(u8, ext, "../") || std.mem.startsWith(u8, ext, "/")) {
            let p = std.array_list.Managed(u8).init(allocator);
            p.appendSlice(ext)?;
            load.externals.paths.append(move p)?;
        } else {
            let pkg = std.array_list.Managed(u8).init(allocator);
            pkg.appendSlice(ext)?;
            load.externals.packages.append(move pkg)?;
        }
    }
    for (pre of fwd.preloads) {
        if (pre.len == 0) continue;
        let pb = std.array_list.Managed(u8).init(allocator);
        pb.appendSlice(pre)?;
        load.paths_of_preloads.append(move pb)?;
    }
    let compile_opts = aot_options.Options{
        aot: unsafe { &aot_raw },
        executable_identity: aot_options.ExecutableIdentity{ bytes: carrier_id },
        image_form: null,
        entry_points: move ep_list,
        load: move load,
        paths: move paths,
        removable: aot_options.RemovableOptions{
            ignores_pure_annotations: fwd.ignore_dce_annotations,
            is_told_to_minify_syntax: fwd.minify_syntax,
            keeps_names: fwd.keep_names,
        },
        lists_modules: false,
        minifies_identifiers: fwd.minify_identifiers,
        minifies_whitespace: fwd.minify_whitespace,
    };
    defer compile_opts.~init();
    for (ep of entry_points) {
        let resolved_ep_owned: ([]u8)? = null;
        defer if (re := resolved_ep_owned) allocator.free(re);
        let abs_ep: []const u8 = ep;
        if (ep.len > 0 && !std.fs.path.isAbsolute(ep)) {
            if (real := std.fs.cwd().realpathAlloc(allocator, ep) catch null) {
                resolved_ep_owned = real;
                abs_ep = real;
            } else if (resolved_cwd.len > 0) {
                const parts: [2][]const u8 = [ resolved_cwd, ep ];
                if (joined := std.fs.path.resolve(allocator, parts[0..2]) catch null) {
                    resolved_ep_owned = joined;
                    abs_ep = joined;
                }
            }
        }
        let ep_buf = std.array_list.Managed(u8).init(allocator);
        ep_buf.appendSlice(abs_ep)?;
        compile_opts.entry_points.append(move ep_buf)?;

        let name_buf = std.array_list.Managed(u8).init(allocator);
        name_buf.appendSlice(abs_ep)?;
        compile_opts.paths.entry_point_names.append(move name_buf)?;

        let file_buf = std.array_list.Managed(u8).init(allocator);
        file_buf.appendSlice(abs_ep)?;
        compile_opts.paths.entry_point_file_names.append(move file_buf)?;
    }

    let res_log = bun.logger.Log.init(allocator);
    defer res_log.deinit();
    let res_bundle_opts: options.BundleOptions? = null;
    let res_inst: resolver_mod.Resolver? = null;
    defer if (*ri := res_inst) ri.deinit();
    let res_state = AotResolveState{
        resolver: undefined,
        externals: unsafe { &compile_opts.load.externals },
    };
    let mod_resolver: aot_compile.ModuleResolver? = null;
    let fs_dir_z: ([:0]const u8)? = null;
    if (resolved_cwd.len > 0) {
        fs_dir_z = allocator.dupeZ(u8, resolved_cwd) catch null;
    }
    defer if (z := fs_dir_z) allocator.free(z);
    if (res_fs := fs.FileSystem.init(fs_dir_z) catch null) {
        let tx_opts = bun.schema.api.TransformOptions.empty();
        tx_opts.target = .bun;
        tx_opts.external = fwd.external;
        if (fwd.packages_external) tx_opts.packages = .external;
        if (bo := options.BundleOptions.fromApi(allocator, res_fs, &res_log, tx_opts) catch null) {
            res_bundle_opts = bo;
            res_inst = resolver_mod.Resolver.init1(allocator, &res_log, res_fs, res_bundle_opts.?);
            res_state.resolver = unsafe { &res_inst.? };
            mod_resolver = aot_compile.ModuleResolver{
                ctx: unsafe { &res_state },
                resolve_fn: &aotResolveModuleCallback,
            };
        }
    }

    let log = aot_compile.Log.init(allocator);
    defer log.~init();
    let outcome = aot_compile.linkProgramWithResolver(allocator, unsafe { &compile_opts }, &log, mod_resolver);
    switch (outcome) {
        .Failed failed => {
            if (err_buf := out_error) {
                let captured = false;
                for (msg of log.msgs.items) {
                    if (msg.kind == .Err && msg.data.text.items.len > 0) {
                        err_buf.appendSlice(msg.data.text.items) catch {};
                        captured = true;
                        break;
                    }
                }
                if (!captured) {
                    for (msg of log.msgs.items) {
                        if (msg.data.text.items.len > 0) {
                            err_buf.appendSlice(msg.data.text.items) catch {};
                            break;
                        }
                    }
                }
            } else {
                for (msg of log.msgs.items) {
                    const tag: []const u8 = switch (msg.kind) {
                        .Err => "<r><red>error<r><d>:<r>",
                        .Warn => "<r><yellow>warn<r><d>:<r>",
                        .Note => "<r><cyan>note<r><d>:<r>",
                        .Debug, .Verbose => "<r><d>info:<r>",
                    };
                    if (loc := msg.data.location) {
                        if (loc.file.items.len > 0) {
                            Output.prettyErrorln("{s} {s} ({s}:{d}:{d})", .{ tag, msg.data.text.items, loc.file.items, loc.line, loc.column });
                        } else {
                            Output.prettyErrorln("{s} {s}", .{ tag, msg.data.text.items });
                        }
                    } else {
                        Output.prettyErrorln("{s} {s}", .{ tag, msg.data.text.items });
                    }
                    for (note of msg.notes.items) {
                        Output.prettyErrorln("<r><cyan>note<r><d>:<r> {s}", .{note.text.items});
                    }
                }
                if (log.msgs.items.len == 0) {
                    Output.prettyErrorln(
                        "<r><red>error<r><d>:<r> AOT front-end failed at stage {s}{s}",
                        .{ @tagName(failed.stage), if (failed.is_internal_error) " (internal error)" else "" },
                    );
                }
                Output.flush();
            }
            return error.AotLinkFailed;
        },
        .Ok linked_val => {
            let linked = linked_val;
            defer linked.~init();
            const mod_count = linked.program.modules.items.len;
            const fn_count = linked.program.function_count;
            let fe_out = aot_compile.FrontEndOutput.init(allocator);
            defer fe_out.~init();
            fe_out.program = linked.program;
            linked.program = aot_compile.Program.init(allocator);
            fe_out.entry_points = linked.summary.entry_points;
            linked.summary.entry_points = std.array_list.Managed(aot_compile.EntryPointPaths).init(allocator);
            fe_out.folders = linked.summary.folders;
            linked.summary.folders = std.array_list.Managed(aot_compile.FolderPaths).init(allocator);
            fe_out.texts = linked.summary.texts;
            linked.summary.texts = aot_compile.SourceTexts.init(allocator);
            fe_out.modules = linked.summary.modules;
            linked.summary.modules = null;

            let wire = aot_compile.emitWireProgram(allocator, &fe_out)?;
            if (out_t := out_texts) {
                out_t.* = fe_out.texts;
                fe_out.texts = aot_compile.SourceTexts.init(allocator);
            }
            if (debug_aot) {
                Output.prettyErrorln(
                    "pipeline=4stage mods={d} fns={d} wire={d}B",
                    .{ mod_count, fn_count, wire.asSlice().len },
                );
            }
            return move wire;
        },
    }
}

fn emitAotProgram(allocator: std.mem.Allocator, entry_points: []const []const u8, entry_path: []const u8, use_4stage: bool, debug_aot: bool, carrier_id: [16]u8, fwd: AotForwardOptions, out_texts: (*aot_compile.SourceTexts)?): aot_compile.ProgramBytes! {
    if (use_4stage) {
        return emitProgramVia4StageWithTexts(allocator, entry_points, debug_aot, carrier_id, fwd, out_texts);
    }
    return aot_compile.emitProgramFromEntry(allocator, entry_path);
}

struct TrimFeatureWitness {
    builtin_id: u32,
    loc_mod: u32,
    loc_pos: u32,
    is_internal: bool,
}

fn formatWitnessPos(texts: *const aot_compile.SourceTexts, cwd: []const u8, mod_id: u32, byte_off: u32, buf: []u8): []const u8 {
    if (mod_id == std.math.maxInt(u32) || @as(usize, mod_id) >= texts.modules.items.len) return "";
    if (texts.isRuntime(@as(usize, mod_id))) return "";
    const full_path = texts.path(@as(usize, mod_id));
    if (full_path.len == 0) return "";
    let rel_path = full_path;
    if (cwd.len > 0 && full_path.len > cwd.len + 1 && std.mem.startsWith(u8, full_path, cwd) && (full_path[cwd.len] == '/' || full_path[cwd.len] == '\\')) {
        rel_path = full_path[cwd.len + 1 ..];
    }
    if (std.mem.startsWith(u8, rel_path, "./") || std.mem.startsWith(u8, rel_path, ".\\")) {
        rel_path = rel_path[2..];
    }
    const src = texts.modules.items[@as(usize, mod_id)].function_source.items;
    const limit = @min(@as(usize, byte_off), src.len);
    let line: usize = 1;
    let col: usize = 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (src[i] == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
    }
    return std.fmt.bufPrint(buf, " at {s}:{d}:{d}", .{ rel_path, line, col }) catch "";
}

struct UnseenCodeInfo {
    code: []const u8,
    sentence: []const u8,
}

fn unseenCodeInfo(cause: u32): UnseenCodeInfo {
    return switch (cause) {
        1 => UnseenCodeInfo{ code: "eval", sentence: "the program calls eval() or new Function()" },
        2 => UnseenCodeInfo{ code: "external-import", sentence: "the program imports a module that isn't in the executable" },
        3, 8 => UnseenCodeInfo{ code: "dynamic-import", sentence: "the program calls import() or require() with a dynamic path" },
        4 => UnseenCodeInfo{ code: "runtime-code", sentence: "the program can run code that isn't in the executable" },
        5 => UnseenCodeInfo{ code: "build-option", sentence: "a build option allows code that isn't in the executable" },
        6 => UnseenCodeInfo{ code: "analysis-disabled", sentence: "a developer option turned the analysis off" },
        7 => UnseenCodeInfo{ code: "native-code", sentence: "the program loads a native addon or a shared library" },
        else => UnseenCodeInfo{ code: "no-report", sentence: "the compiler didn't report which APIs are used" },
    };
}

fn stringSliceLessThan(_: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == .lt;
}

fn hasGlobSyntax(s: []const u8): bool {
    for (c of s) {
        if (c == '*' || c == '?' || c == '[' || c == '{' || c == '!') return true;
    }
    return false;
}

fn hasPathSep(s: []const u8): bool {
    for (c of s) {
        if (c == '/' || c == '\\') return true;
    }
    return false;
}

fn extractJsonStringField(allocator: std.mem.Allocator, json_bytes: []const u8, field: []const u8): ([]u8)? {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, json_bytes, .{ .ignore_unknown_fields = true }) catch return null;
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const val = parsed.value.object.get(field) ?? return null;
    if (val == .string && val.string.len > 0) {
        return allocator.dupe(u8, val.string) catch null;
    }
    return null;
}

fn extractPackageBinEntry(allocator: std.mem.Allocator, json_bytes: []const u8, wanted_name: ([]const u8)?): ([]u8)? {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, json_bytes, .{ .ignore_unknown_fields = true }) catch return null;
    defer parsed.deinit();
    if (parsed.value != .object) return null;
    const obj = parsed.value.object;
    if (bin_val := obj.get("bin")) {
        if (bin_val == .string && bin_val.string.len > 0) {
            return allocator.dupe(u8, bin_val.string) catch null;
        }
        if (bin_val == .object) {
            if (wn := wanted_name) {
                if (v := bin_val.object.get(wn)) {
                    if (v == .string && v.string.len > 0) return allocator.dupe(u8, v.string) catch null;
                }
            }
            if (pkg_n := obj.get("name")) {
                if (pkg_n == .string) {
                    if (v := bin_val.object.get(pkg_n.string)) {
                        if (v == .string && v.string.len > 0) return allocator.dupe(u8, v.string) catch null;
                    }
                }
            }
            let it = bin_val.object.iterator();
            while (kv := it.next()) {
                if (kv.value_ptr.* == .string && kv.value_ptr.*.string.len > 0) {
                    return allocator.dupe(u8, kv.value_ptr.*.string) catch null;
                }
            }
        }
    }
    if (mod_val := obj.get("module")) {
        if (mod_val == .string && mod_val.string.len > 0) return allocator.dupe(u8, mod_val.string) catch null;
    }
    if (main_val := obj.get("main")) {
        if (main_val == .string && main_val.string.len > 0) return allocator.dupe(u8, main_val.string) catch null;
    }
    return null;
}

fn findDefaultCompileEntry(allocator: std.mem.Allocator): ([]const u8)? {
    if (pkg_bytes := std.fs.cwd().readFileAlloc(allocator, "package.json", 4 * 1024 * 1024) catch null) {
        defer allocator.free(pkg_bytes);
        if (entry := extractPackageBinEntry(allocator, pkg_bytes, null)) {
            if ((std.fs.cwd().access(entry, {}) catch null) != null) {
                return entry;
            }
            allocator.free(entry);
        }
    }
    const candidates: [4][]const u8 = [ "index.ts", "index.tsx", "index.mts", "index.js" ];
    for (c of candidates) {
        if ((std.fs.cwd().access(c, {}) catch null) != null) {
            return c;
        }
    }
    return null;
}

struct ResolvedInstalledBin {
    rel_path: []const u8,
    pkg_name: []const u8,
}

fn resolveInstalledBin(allocator: std.mem.Allocator, name: []const u8): ResolvedInstalledBin? {
    let cwd_buf: [4096]u8 = undefined;
    const cwd = std.process.getCwd(&cwd_buf) catch return null;
    let dir: []const u8 = cwd;
    while (dir.len > 0) {
        const pkg_dir = std.fmt.allocPrint(allocator, "{s}/node_modules/{s}", .{ dir, name }) catch return null;
        defer allocator.free(pkg_dir);
        const pkg_json_path = std.fmt.allocPrint(allocator, "{s}/package.json", .{pkg_dir}) catch return null;
        defer allocator.free(pkg_json_path);
        if (pkg_bytes := std.fs.cwd().readFileAlloc(allocator, pkg_json_path, 4 * 1024 * 1024) catch null) {
            defer allocator.free(pkg_bytes);
            if (bin_rel := extractPackageBinEntry(allocator, pkg_bytes, name)) {
                defer allocator.free(bin_rel);
                const full_bin = std.fmt.allocPrint(allocator, "{s}/{s}", .{ pkg_dir, bun.strings.removeLeadingDotSlash(bin_rel) }) catch return null;
                if ((std.fs.cwd().access(full_bin, {}) catch null) != null) {
                    const rel = std.fs.path.relative(allocator, cwd, full_bin) catch full_bin;
                    const pkg_name = extractJsonStringField(allocator, pkg_bytes, "name") ?? (allocator.dupe(u8, name) catch return null);
                    return ResolvedInstalledBin{ rel_path: rel, pkg_name: pkg_name };
                }
                allocator.free(full_bin);
            }
        }
        const dot_bin = std.fmt.allocPrint(allocator, "{s}/node_modules/.bin/{s}", .{ dir, name }) catch return null;
        defer allocator.free(dot_bin);
        if (real_bin := std.fs.cwd().realpathAlloc(allocator, dot_bin) catch null) {
            const rel = std.fs.path.relative(allocator, cwd, real_bin) catch real_bin;
            const pkg_name = allocator.dupe(u8, name) catch return null;
            return ResolvedInstalledBin{ rel_path: rel, pkg_name: pkg_name };
        }
        const parent = std.fs.path.dirname(dir) ?? break;
        if (std.mem.eql(u8, parent, dir)) break;
        dir = parent;
    }
    return null;
}

fn resolveAndExpandCompileEntryPoints(
    allocator: std.mem.Allocator,
    is_compile_command: bool,
    entry_points_ptr: *[]const []const u8,
    outfile_ptr: *[]const u8,
) {
    let eps = entry_points_ptr.*;
    if (is_compile_command) {
        if (eps.len == 0) {
            if (found := findDefaultCompileEntry(allocator)) {
                let single = allocator.alloc([]const u8, 1) catch return;
                single[0] = found;
                entry_points_ptr.* = single;
                eps = single;
            }
        } else if (eps.len == 1) {
            const ep = eps[0];
            const exists = (std.fs.cwd().access(ep, {}) catch null) != null;
            if (!exists && !hasGlobSyntax(ep) && !hasPathSep(ep)) {
                if (resolved := resolveInstalledBin(allocator, ep)) {
                    Output.prettyErrorln("   note  {s} is {s}, from the package {s}", .{ ep, resolved.rel_path, resolved.pkg_name });
                    Output.flush();
                    let single = allocator.alloc([]const u8, 1) catch return;
                    single[0] = resolved.rel_path;
                    entry_points_ptr.* = single;
                    eps = single;
                    if (outfile_ptr.*.len == 0) {
                        outfile_ptr.* = ep;
                    }
                }
            }
        }
    }

    let any_glob = false;
    for (ep of eps) {
        if (hasGlobSyntax(ep) && (std.fs.cwd().access(ep, {}) catch null) == null) {
            any_glob = true;
            break;
        }
    }
    if (!any_glob) return;

    let expanded = std.array_list.Managed([]const u8).init(allocator);
    let walk_arena = bun.ArenaAllocator.init(allocator);
    defer walk_arena.deinit();

    for (ep of eps) {
        if (!hasGlobSyntax(ep) || (std.fs.cwd().access(ep, {}) catch null) != null) {
            expanded.append(ep) catch continue;
            continue;
        }
        let walker = bun.glob.BunGlobWalker{};
        const init_res = walker.initWithCwd(&walk_arena, ep, ".", false, false, false, false, true) catch {
            Output.prettyErrorln("<r><red>error<r><d>:<r> no file matches the entry point \"{s}\"", .{ep});
            Output.flush();
            Global.exit(1);
        };
        if (init_res == .err) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> no file matches the entry point \"{s}\"", .{ep});
            Output.flush();
            Global.exit(1);
        }
        const walk_res = walker.walk() catch {
            Output.prettyErrorln("<r><red>error<r><d>:<r> no file matches the entry point \"{s}\"", .{ep});
            Output.flush();
            Global.exit(1);
        };
        if (walk_res == .err) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> no file matches the entry point \"{s}\"", .{ep});
            Output.flush();
            Global.exit(1);
        }
        let per_pat = std.array_list.Managed([]const u8).init(allocator);
        defer per_pat.deinit();
        for (entry_key of walker.matchedPaths.keys()) {
            const rel = entry_key.toUTF8(allocator).slice();
            if (rel.len > 0) {
                if (dup := allocator.dupe(u8, rel) catch null) {
                    per_pat.append(dup) catch allocator.free(dup);
                }
            }
        }
        if (per_pat.items.len == 0) {
            Output.prettyErrorln("<r><red>error<r><d>:<r> no file matches the entry point \"{s}\"", .{ep});
            Output.flush();
            Global.exit(1);
        }
        const empty_sort_ctx: void = undefined;
        std.mem.sort([]const u8, per_pat.items, empty_sort_ctx, stringSliceLessThan);
        let prev: []const u8 = "";
        for (m of per_pat.items) {
            if (std.mem.eql(u8, m, prev)) continue;
            prev = m;
            expanded.append(m) catch continue;
        }
    }

    if (expanded.items.len > 0) {
        entry_points_ptr.* = expanded.toOwnedSlice() catch expanded.items;
    }
}

fn shellQuotePath(allocator: std.mem.Allocator, p: []const u8): []const u8 {
    let needs_quote = false;
    for (c of p) {
        if (c == ' ' || c == '\'' || c == '"' || c == '$' || c == '`' || c == '\\' || c == '(' || c == ')' || c == '&' || c == ';' || c == '|') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) return p;
    let out = std.array_list.Managed(u8).init(allocator);
    out.append('\'') catch return p;
    for (c of p) {
        if (c == '\'') {
            out.appendSlice("'\\''") catch return p;
        } else {
            out.append(c) catch return p;
        }
    }
    out.append('\'') catch return p;
    return out.toOwnedSlice() catch p;
}

fn printProgramFileRunWith(allocator: std.mem.Allocator, eff_outfile: []const u8) {
    let abs_owned: ([]u8)? = null;
    defer if (ao := abs_owned) allocator.free(ao);
    let abs_path: []const u8 = eff_outfile;
    const trimmed = withoutTrailingSep(eff_outfile);
    if (real := std.fs.cwd().realpathAlloc(allocator, trimmed) catch null) {
        abs_owned = real;
        abs_path = real;
    } else if (!std.fs.path.isAbsolute(trimmed)) {
        let cwd_buf: [4096]u8 = undefined;
        if (cwd := std.process.getCwd(&cwd_buf) catch null) {
            const parts: [2][]const u8 = [ cwd, trimmed ];
            if (resolved := std.fs.path.resolve(allocator, parts[0..2]) catch null) {
                abs_owned = resolved;
                abs_path = resolved;
            }
        }
    }

    let bun_cmd: []const u8 = bun.selfExePath() catch "bun";
    if (comptime bun.Environment.isPosix) {
        if (path_env := bun.getenvZ("PATH")) {
            let self_real_buf: [4096]u8 = undefined;
            const self_real = std.fs.cwd().realpath(bun_cmd, &self_real_buf) catch bun_cmd;
            let it = std.mem.splitScalar(u8, path_env, ':');
            while (dir := it.next()) {
                if (dir.len == 0) continue;
                let cand_buf: [4096]u8 = undefined;
                const cand = std.fmt.bufPrint(&cand_buf, "{s}/bun", .{dir}) catch continue;
                let cand_real_buf: [4096]u8 = undefined;
                if (cand_real := std.fs.cwd().realpath(cand, &cand_real_buf) catch null) {
                    if (std.mem.eql(u8, cand_real, self_real)) {
                        bun_cmd = "bun";
                    }
                    break;
                }
            }
        }
    }

    const quoted_out = shellQuotePath(allocator, abs_path);
    Output.prettyln("   run with  {s} --aot-program-file {s}", .{ bun_cmd, quoted_out });
    Output.flush();
}

fn resolveSourcePosFromTexts(texts: *const aot_compile.SourceTexts, cwd: []const u8, mod_id: u32, byte_off: u32): report_allocations.SourcePos? {
    if (mod_id == std.math.maxInt(u32) || @as(usize, mod_id) >= texts.modules.items.len) return null;
    if (texts.isRuntime(@as(usize, mod_id))) return null;
    const full_path = texts.path(@as(usize, mod_id));
    if (full_path.len == 0) return null;
    let rel_path = full_path;
    if (cwd.len > 0 && full_path.len > cwd.len + 1 && std.mem.startsWith(u8, full_path, cwd) && (full_path[cwd.len] == '/' || full_path[cwd.len] == '\\')) {
        rel_path = full_path[cwd.len + 1 ..];
    }
    if (std.mem.startsWith(u8, rel_path, "./") || std.mem.startsWith(u8, rel_path, ".\\")) {
        rel_path = rel_path[2..];
    }
    const src = texts.modules.items[@as(usize, mod_id)].function_source.items;
    const limit = @min(@as(usize, byte_off), src.len);
    let line: u32 = 1;
    let col: u32 = 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (src[i] == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
    }
    return report_allocations.SourcePos{ path: rel_path, line: line, column: col };
}

fn lookupNameById(bytes: []const u8, stride: usize, text_off_in_rec: usize, target_id: u32, text_buf: []const u8): []const u8 {
    if (target_id == std.math.maxInt(u32)) return "";
    let off: usize = 0;
    while (off + stride <= bytes.len) : (off += stride) {
        const id = std.mem.readInt(u32, bytes[off..][0..4], .little);
        if (id == target_id) {
            const t_off = std.mem.readInt(u32, bytes[off + text_off_in_rec ..][0..4], .little);
            const t_len = std.mem.readInt(u32, bytes[off + text_off_in_rec + 4 ..][0..4], .little);
            const start = @as(usize, t_off);
            const end = start +| @as(usize, t_len);
            if (end <= text_buf.len) return text_buf[start..end];
            return "";
        }
    }
    return "";
}

fn emitExplainGuards(
    allocator: std.mem.Allocator,
    emit_text: bool,
    emit_json: bool,
    res: auto,
    texts: *const aot_compile.SourceTexts,
) {
    let cwd_buf: [4096]u8 = undefined;
    const cwd: []const u8 = std.process.getCwd(&cwd_buf) catch "";
    const raw = res.typeTestsBytes();
    const fn_names_bytes = res.functionNamesBytes();
    const layout_names_bytes = res.layoutNamesBytes();
    const text_bytes = res.sectionBytes(.Text);

    let guards = std.array_list.Managed(report_guards.TypeTestRecord).init(allocator);
    defer guards.deinit();
    let off: usize = 0;
    while (off + 24 <= raw.len) : (off += 24) {
        const loc_mod = std.mem.readInt(u32, raw[off..][0..4], .little);
        const loc_pos = std.mem.readInt(u32, raw[off + 4 ..][0..4], .little);
        const fn_id = std.mem.readInt(u32, raw[off + 8 ..][0..4], .little);
        const fail_raw = std.mem.readInt(u32, raw[off + 12 ..][0..4], .little);
        const copies = std.mem.readInt(u32, raw[off + 16 ..][0..4], .little);
        const layout_id = std.mem.readInt(u32, raw[off + 20 ..][0..4], .little);
        if (loc_mod != std.math.maxInt(u32) && @as(usize, loc_mod) < texts.modules.items.len && texts.isRuntime(@as(usize, loc_mod))) {
            continue;
        }
        const failure: report_guards.TypeTestFailure = if (fail_raw == 0)
            .TakesGenericPath
        else if (fail_raw == 1)
            .Throws
        else
            .ExitsToSlowVersion;
        guards.append(report_guards.TypeTestRecord{
            location: report_guards.SourceLocation{ module: loc_mod, position: loc_pos },
            function: fn_id,
            failure: failure,
            copies: copies,
            layout: layout_id,
        }) catch continue;
    }
    report_guards.sortGuards(guards.items);

    if (emit_text) {
        if (hdr := report_guards.heading(allocator, guards.items.len) catch null) {
            let h = move hdr;
            Output.prettyErrorln("{s}", .{h.text.items});
            h.~init();
        }
        const shown = @min(guards.items.len, report_guards.MAX_SHOWN);
        let i: usize = 0;
        while (i < shown) : (i += 1) {
            const rec = guards.items[i];
            const fname = lookupNameById(fn_names_bytes, 16, 8, rec.function, text_bytes);
            const tname = lookupNameById(layout_names_bytes, 12, 4, rec.layout, text_bytes);
            if (ent := report_guards.textEntry(allocator, rec, fname, tname) catch null) {
                let e = move ent;
                Output.prettyErrorln("note: {s}", .{e.text.items});
                if (pos := resolveSourcePosFromTexts(texts, cwd, rec.location.module, rec.location.position)) {
                    Output.prettyErrorln("   at {s}:{d}:{d}", .{ pos.path, pos.line, pos.column });
                }
                e.~init();
            }
        }
        if (guards.items.len > 0) {
            const hidden = guards.items.len - shown;
            if (cl := report_guards.closing(allocator, hidden) catch null) {
                let c = move cl;
                Output.prettyErrorln("{s}", .{c.text.items});
                c.~init();
            }
        }
        Output.flush();
    }

    if (emit_json) {
        for (rec of guards.items) {
            const fname = lookupNameById(fn_names_bytes, 16, 8, rec.function, text_bytes);
            const tname = lookupNameById(layout_names_bytes, 12, 4, rec.layout, text_bytes);
            const pos_opt = resolveSourcePosFromTexts(texts, cwd, rec.location.module, rec.location.position);
            const fail_str: []const u8 = switch (rec.failure) {
                .TakesGenericPath => "rejoins",
                .Throws => "throws",
                .ExitsToSlowVersion => "leaves",
            };
            if (jw_val := report_json.JsonWriter.object(allocator) catch null) {
                let jw = move jw_val;
                defer jw.~init();
                jw.writeString("aot", "type-check") catch continue;
                jw.writeString("file", if (p := pos_opt) p.path else "") catch continue;
                jw.number("line", if (p := pos_opt) @as(u64, p.line) else 0) catch continue;
                jw.number("col", if (p := pos_opt) @as(u64, p.column) else 0) catch continue;
                jw.writeString("function", fname) catch continue;
                jw.writeString("failure", fail_str) catch continue;
                jw.number("copies", @as(u64, rec.copies)) catch continue;
                jw.writeString("type", tname) catch continue;
                if (line := jw.finish() catch null) {
                    Output.print("{s}\n", .{line.items});
                    line.deinit();
                }
            }
        }
        Output.flush();
    }
}

fn emitExplainForms(allocator: std.mem.Allocator, res: auto) {
    const raw = res.bytesByFormBytes();
    const text_bytes = res.sectionBytes(.Text);
    let recs = std.array_list.Managed(report_code_forms.FormBytesRecord).init(allocator);
    defer recs.deinit();
    let off: usize = 0;
    while (off + 24 <= raw.len) : (off += 24) {
        const op_off = std.mem.readInt(u32, raw[off..][0..4], .little);
        const op_len = std.mem.readInt(u32, raw[off + 4 ..][0..4], .little);
        const form_raw = std.mem.readInt(u32, raw[off + 8 ..][0..4], .little);
        const count = std.mem.readInt(u32, raw[off + 12 ..][0..4], .little);
        const bytes = std.mem.readInt(u64, raw[off + 16 ..][0..8], .little);
        const form: report_code_forms.CodeForm = if (form_raw == 0)
            .Open
        else if (form_raw == 1)
            .Closed
        else
            .Generic;
        recs.append(report_code_forms.FormBytesRecord{
            operation: report_code_forms.TextRange{ offset: op_off, length: op_len },
            form: form,
            count: count,
            bytes: bytes,
        }) catch continue;
    }
    let entries = std.array_list.Managed(report_code_forms.FormEntry).init(allocator);
    defer {
        for (*e of entries.items) e.~init();
        entries.deinit();
    }
    report_code_forms.collect(allocator, recs.items, text_bytes, *entries) catch return;
    for (e of entries.items) {
        Output.prettyErrorln("{s}", .{e.text.items});
    }
    Output.flush();
}

fn emitExplainAllocations(allocator: std.mem.Allocator, res: auto, texts: *const aot_compile.SourceTexts) {
    let cwd_buf: [4096]u8 = undefined;
    const cwd: []const u8 = std.process.getCwd(&cwd_buf) catch "";
    const raw = res.allocationRemarksBytes();
    const text_bytes = res.sectionBytes(.Text);
    let recs = std.array_list.Managed(report_allocations.AllocationRemarkRecord).init(allocator);
    defer recs.deinit();
    let off: usize = 0;
    while (off + 48 <= raw.len) : (off += 48) {
        const loc_mod = std.mem.readInt(u32, raw[off..][0..4], .little);
        const loc_pos = std.mem.readInt(u32, raw[off + 4 ..][0..4], .little);
        const fb_mod = std.mem.readInt(u32, raw[off + 8 ..][0..4], .little);
        const fb_pos = std.mem.readInt(u32, raw[off + 12 ..][0..4], .little);
        const out_raw = std.mem.readInt(u32, raw[off + 16 ..][0..4], .little);
        const copies = std.mem.readInt(u32, raw[off + 20 ..][0..4], .little);
        const op_off = std.mem.readInt(u32, raw[off + 24 ..][0..4], .little);
        const op_len = std.mem.readInt(u32, raw[off + 28 ..][0..4], .little);
        const reasons_bits = std.mem.readInt(u32, raw[off + 32 ..][0..4], .little);
        const fn_id = std.mem.readInt(u32, raw[off + 36 ..][0..4], .little);
        const kind_raw = std.mem.readInt(u32, raw[off + 40 ..][0..4], .little);
        const cause_raw = std.mem.readInt(u32, raw[off + 44 ..][0..4], .little);
        if (loc_mod != std.math.maxInt(u32) && @as(usize, loc_mod) < texts.modules.items.len && texts.isRuntime(@as(usize, loc_mod))) {
            continue;
        }
        const outcome: report_allocations.AllocationOutcome = if (out_raw == 1)
            .Removed
        else if (out_raw == 2)
            .Heap
        else
            .Unknown;
        const kind: report_allocations.AllocationKind = switch (kind_raw) {
            1 => .Array,
            2 => .Closure,
            3 => .RegExp,
            4 => .Promise,
            else => .Object,
        };
        const cause: report_wording.AllocationHeapCause = @enumFromInt(@as(u8, @truncate(cause_raw)));
        recs.append(report_allocations.AllocationRemarkRecord{
            location: report_allocations.SourceLocation{ module: loc_mod, position: loc_pos },
            forced_by: report_allocations.SourceLocation{ module: fb_mod, position: fb_pos },
            outcome: outcome,
            copies: copies,
            forcing_operation: report_allocations.TextRange{ offset: op_off, length: op_len },
            reasons: report_wording.AllocationEscapeReason{ bits: reasons_bits },
            function: fn_id,
            kind: kind,
            cause: cause,
        }) catch continue;
    }
    if (recs.items.len == 0) {
        Output.prettyErrorln("allocations: none", {});
        Output.flush();
        return;
    }
    for (rec of recs.items) {
        const loc = resolveSourcePosFromTexts(texts, cwd, rec.location.module, rec.location.position);
        const fb = resolveSourcePosFromTexts(texts, cwd, rec.forced_by.module, rec.forced_by.position);
        const op_start = @as(usize, rec.forcing_operation.offset);
        const op_end = op_start +| @as(usize, rec.forcing_operation.length);
        const op = if (op_end <= text_bytes.len) text_bytes[op_start..op_end] else "";
        let line = std.array_list.Managed(u8).init(allocator);
        defer line.deinit();
        report_allocations.writeRemarkLine(*line, rec, op, loc, fb) catch continue;
        Output.prettyErrorln("{s}", .{line.items});
    }
    Output.flush();
}

fn emitExplainCauses(
    allocator: std.mem.Allocator,
    emit_text: bool,
    emit_json: bool,
    res: auto,
    texts: *const aot_compile.SourceTexts,
) {
    let cwd_buf: [4096]u8 = undefined;
    const cwd: []const u8 = std.process.getCwd(&cwd_buf) catch "";
    const text_bytes = res.sectionBytes(.Text);
    const accesses_raw = res.accessesBytes();
    const origins_raw = res.typeOriginsBytes();
    const counts_raw = res.accessCountsBytes();
    const fn_names_raw = res.functionNamesBytes();
    const layout_names_raw = res.layoutNamesBytes();

    const mod_count = texts.modules.items.len;
    let mod_origins = allocator.alloc(report_causes.ModuleOrigin, mod_count) catch return;
    defer allocator.free(mod_origins);
    let mod_paths = allocator.alloc([]const u8, mod_count) catch return;
    defer allocator.free(mod_paths);
    let mod_pkgs = allocator.alloc(([]const u8)?, mod_count) catch return;
    defer allocator.free(mod_pkgs);
    let mod_texts = allocator.alloc([]const u8, mod_count) catch return;
    defer allocator.free(mod_texts);
    const OptOutline = std.meta.Child([]report_causes.OutlineView?);
    let mod_outlines = allocator.alloc(OptOutline, mod_count) catch return;
    defer allocator.free(mod_outlines);

    let mi: usize = 0;
    while (mi < mod_count) : (mi += 1) {
        const full_path = texts.path(mi);
        let rel_path = full_path;
        if (cwd.len > 0 && full_path.len > cwd.len + 1 && std.mem.startsWith(u8, full_path, cwd) && (full_path[cwd.len] == '/' || full_path[cwd.len] == '\\')) {
            rel_path = full_path[cwd.len + 1 ..];
        }
        mod_paths[mi] = rel_path;
        mod_texts[mi] = texts.modules.items[mi].function_source.items;
        mod_outlines[mi] = null;
        if (texts.isRuntime(mi)) {
            mod_origins[mi] = .Runtime;
            mod_pkgs[mi] = null;
        } else if (std.mem.indexOf(u8, full_path, "/node_modules/") != null || std.mem.indexOf(u8, full_path, "\\node_modules\\") != null) {
            mod_origins[mi] = .Dependency;
            mod_pkgs[mi] = null;
        } else {
            mod_origins[mi] = .Program;
            mod_pkgs[mi] = null;
        }
    }

    let max_fn_id: usize = 0;
    let foff: usize = 0;
    while (foff + 16 <= fn_names_raw.len) : (foff += 16) {
        const fid = @as(usize, std.mem.readInt(u32, fn_names_raw[foff..][0..4], .little));
        if (fid + 1 > max_fn_id) max_fn_id = fid + 1;
    }
    let fn_names = allocator.alloc([]const u8, max_fn_id) catch return;
    defer allocator.free(fn_names);
    @memset(fn_names, "");
    foff = 0;
    while (foff + 16 <= fn_names_raw.len) : (foff += 16) {
        const fid = @as(usize, std.mem.readInt(u32, fn_names_raw[foff..][0..4], .little));
        const noff = @as(usize, std.mem.readInt(u32, fn_names_raw[foff + 8 ..][0..4], .little));
        const nlen = @as(usize, std.mem.readInt(u32, fn_names_raw[foff + 12 ..][0..4], .little));
        if (fid < fn_names.len && noff +| nlen <= text_bytes.len) {
            fn_names[fid] = text_bytes[noff .. noff + nlen];
        }
    }

    let max_layout_id: usize = 0;
    let loff: usize = 0;
    while (loff + 12 <= layout_names_raw.len) : (loff += 12) {
        const lid = @as(usize, std.mem.readInt(u32, layout_names_raw[loff..][0..4], .little));
        if (lid + 1 > max_layout_id) max_layout_id = lid + 1;
    }
    let layout_names = allocator.alloc([]const u8, max_layout_id) catch return;
    defer allocator.free(layout_names);
    @memset(layout_names, "");
    const OptTextRange = std.meta.Child([]report_causes.TextRange?);
    let layout_ranges = allocator.alloc(OptTextRange, max_layout_id) catch return;
    defer allocator.free(layout_ranges);
    @memset(layout_ranges, null);
    const OptModuleOrigin = std.meta.Child([]report_causes.ModuleOrigin?);
    let layout_origins = allocator.alloc(OptModuleOrigin, max_layout_id) catch return;
    defer allocator.free(layout_origins);
    @memset(layout_origins, null);
    loff = 0;
    while (loff + 12 <= layout_names_raw.len) : (loff += 12) {
        const lid = @as(usize, std.mem.readInt(u32, layout_names_raw[loff..][0..4], .little));
        const noff = std.mem.readInt(u32, layout_names_raw[loff + 4 ..][0..4], .little);
        const nlen = std.mem.readInt(u32, layout_names_raw[loff + 8 ..][0..4], .little);
        if (lid < layout_names.len && @as(usize, noff) +| @as(usize, nlen) <= text_bytes.len) {
            layout_names[lid] = text_bytes[@as(usize, noff) .. @as(usize, noff) + @as(usize, nlen)];
            layout_ranges[lid] = report_causes.TextRange{ offset: noff, length: nlen };
        }
    }

    let empty_bools: [0]bool = undefined;
    let empty_fields: [0][]const u8 = undefined;
    const names = report_causes.NamesView{
        string_table: text_bytes,
        module_origins: mod_origins,
        module_paths: mod_paths,
        module_packages: mod_pkgs,
        module_texts: mod_texts,
        outlines: mod_outlines,
        function_names: fn_names,
        module_body_flags: empty_bools[0..0],
        layout_names: layout_names,
        layout_name_ranges: layout_ranges,
        layout_origins: layout_origins,
        field_names: empty_fields[0..0],
    };
    const positions = report_causes.PositionsView{
        module_paths: mod_paths,
        module_texts: mod_texts,
    };

    let accesses = std.array_list.Managed(report_causes.AccessRecord).init(allocator);
    defer accesses.deinit();
    let aoff: usize = 0;
    while (aoff + 48 <= accesses_raw.len) : (aoff += 48) {
        const loc_mod = std.mem.readInt(u32, accesses_raw[aoff..][0..4], .little);
        const loc_pos = std.mem.readInt(u32, accesses_raw[aoff + 4 ..][0..4], .little);
        const kind_raw = std.mem.readInt(u32, accesses_raw[aoff + 8 ..][0..4], .little);
        const level_raw = std.mem.readInt(u32, accesses_raw[aoff + 12 ..][0..4], .little);
        const cause_raw = std.mem.readInt(u32, accesses_raw[aoff + 16 ..][0..4], .little);
        const layout_w = std.mem.readInt(u32, accesses_raw[aoff + 20 ..][0..4], .little);
        const fn_w = std.mem.readInt(u32, accesses_raw[aoff + 28 ..][0..4], .little);
        const cost_raw = std.mem.readInt(u32, accesses_raw[aoff + 32 ..][0..4], .little);
        const loop_depth = std.mem.readInt(u32, accesses_raw[aoff + 36 ..][0..4], .little);
        const origin_w = std.mem.readInt(u32, accesses_raw[aoff + 40 ..][0..4], .little);
        const has_other = std.mem.readInt(u32, accesses_raw[aoff + 44 ..][0..4], .little);
        accesses.append(report_causes.AccessRecord{
            location: report_causes.SourceLocation{ module: loc_mod, position: loc_pos },
            kind: @enumFromInt(@as(u8, @truncate(kind_raw))),
            cost: @enumFromInt(@as(u8, @truncate(cost_raw))),
            level: @enumFromInt(@as(u8, @truncate(level_raw))),
            cause: @enumFromInt(@as(u8, @truncate(cause_raw))),
            origin: origin_w,
            has_other_origins: @as(u8, @truncate(has_other)),
            loop_depth: loop_depth,
            function_word: fn_w,
            layout_word: layout_w,
        }) catch continue;
    }

    let origins = std.array_list.Managed(report_causes.TypeOriginRecord).init(allocator);
    defer origins.deinit();
    let ooff: usize = 0;
    while (ooff + 32 <= origins_raw.len) : (ooff += 32) {
        const reason_raw = std.mem.readInt(u32, origins_raw[ooff..][0..4], .little);
        const loc_mod = std.mem.readInt(u32, origins_raw[ooff + 4 ..][0..4], .little);
        const loc_pos = std.mem.readInt(u32, origins_raw[ooff + 8 ..][0..4], .little);
        const ent_mod = std.mem.readInt(u32, origins_raw[ooff + 12 ..][0..4], .little);
        const ent_pos = std.mem.readInt(u32, origins_raw[ooff + 16 ..][0..4], .little);
        const name_off = std.mem.readInt(u32, origins_raw[ooff + 20 ..][0..4], .little);
        const name_len = std.mem.readInt(u32, origins_raw[ooff + 24 ..][0..4], .little);
        const builtin_w = std.mem.readInt(u32, origins_raw[ooff + 28 ..][0..4], .little);
        origins.append(report_causes.TypeOriginRecord{
            reason: @enumFromInt(@as(u8, @truncate(reason_raw))),
            location: report_causes.SourceLocation{ module: loc_mod, position: loc_pos },
            entry: report_causes.SourceLocation{ module: ent_mod, position: ent_pos },
            name: report_causes.TextRange{ offset: name_off, length: name_len },
            builtin: builtin_w,
        }) catch continue;
    }

    let prog_totals = report_levels.ProgramTotals.default();
    let coff: usize = 0;
    while (coff + 48 <= counts_raw.len) : (coff += 48) {
        const mod_w = std.mem.readInt(u32, counts_raw[coff..][0..4], .little);
        let acc_arr: [3]u32 = undefined;
        let call_arr: [3]u32 = undefined;
        let cost_arr: [4]u32 = undefined;
        acc_arr[0] = std.mem.readInt(u32, counts_raw[coff + 4 ..][0..4], .little);
        acc_arr[1] = std.mem.readInt(u32, counts_raw[coff + 8 ..][0..4], .little);
        acc_arr[2] = std.mem.readInt(u32, counts_raw[coff + 12 ..][0..4], .little);
        call_arr[0] = std.mem.readInt(u32, counts_raw[coff + 16 ..][0..4], .little);
        call_arr[1] = std.mem.readInt(u32, counts_raw[coff + 20 ..][0..4], .little);
        call_arr[2] = std.mem.readInt(u32, counts_raw[coff + 24 ..][0..4], .little);
        const tt = std.mem.readInt(u32, counts_raw[coff + 28 ..][0..4], .little);
        cost_arr[0] = std.mem.readInt(u32, counts_raw[coff + 32 ..][0..4], .little);
        cost_arr[1] = std.mem.readInt(u32, counts_raw[coff + 36 ..][0..4], .little);
        cost_arr[2] = std.mem.readInt(u32, counts_raw[coff + 40 ..][0..4], .little);
        cost_arr[3] = std.mem.readInt(u32, counts_raw[coff + 44 ..][0..4], .little);
        const rec = report_levels.AccessCountRecord{
            module: mod_w,
            accesses: acc_arr,
            calls: call_arr,
            type_tests: tt,
            access_costs: cost_arr,
        };
        const orig = names.moduleOrigin(mod_w);
        if (orig == .Program) {
            prog_totals.program.addRecord(rec);
        } else if (orig == .Dependency) {
            prog_totals.dependencies.addRecord(rec);
        }
    }

    let causes = report_causes.collectCauses(allocator, accesses.items, origins.items, &names) catch return;
    defer {
        for (*c of causes.items) c.~init();
        causes.deinit();
    }
    const total_not_free = prog_totals.program.access_costs.notFree() + prog_totals.dependencies.access_costs.notFree();

    if (emit_text) {
        let entries = std.array_list.Managed(report_causes.ReportEntry).init(allocator);
        defer {
            for (*e of entries.items) e.~init();
            entries.deinit();
        }
        report_causes.collectText(allocator, causes.items, total_not_free, &names, &positions, *entries) catch return;
        for (ent of entries.items) {
            const prefix: []const u8 = switch (ent.level) {
                .Warning => "warn: ",
                .Note => "note: ",
                .Plain => "",
            };
            Output.prettyErrorln("{s}{s}", .{ prefix, ent.text.items });
            if (p := ent.position) {
                if (shown := positions.resolve(p)) {
                    Output.prettyErrorln("   at {s}:{d}:{d}", .{ shown.path, shown.line, shown.column });
                }
            }
            for (n of ent.notes.items) {
                Output.prettyErrorln("note: {s}", .{n.text.items});
                if (np := n.position) {
                    if (shown := positions.resolve(np)) {
                        Output.prettyErrorln("   at {s}:{d}:{d}", .{ shown.path, shown.line, shown.column });
                    }
                }
            }
        }
        Output.flush();
    }

    if (emit_json) {
        const without_fix = report_causes.accessesWithoutFix(causes.items);
        const pc = prog_totals.program.access_costs;
        const dc = prog_totals.dependencies.access_costs;
        const all_calls = prog_totals.combined().calls;
        Output.print(
            "{{\"accesses\":{{\"byName\":{d},\"tested\":{d},\"free\":{d},\"testedSlotOnly\":{d},\"provenWithoutAnyTest\":{d},\"needNoFix\":{d}}},\"dependencyAccesses\":{{\"byName\":{d},\"tested\":{d},\"free\":{d},\"testedSlotOnly\":{d},\"provenWithoutAnyTest\":{d},\"needNoFix\":{d}}},\"calls\":{{\"unknown\":{d},\"guarded\":{d},\"proven\":{d}}},\"causes\":{d}}}\n",
            .{
                pc.inColumn(.ByName),
                pc.inColumn(.Tested),
                pc.inColumn(.Free),
                pc.get(.TestsSlot),
                prog_totals.program.accesses.typed(),
                without_fix.program,
                dc.inColumn(.ByName),
                dc.inColumn(.Tested),
                dc.inColumn(.Free),
                dc.get(.TestsSlot),
                prog_totals.dependencies.accesses.typed(),
                without_fix.dependencies,
                all_calls.get(.Unknown),
                all_calls.get(.Expected),
                all_calls.get(.Proven),
                causes.items.len,
            },
        );
        let jentries = std.array_list.Managed(report_causes.ReportEntry).init(allocator);
        defer {
            for (*e of jentries.items) e.~init();
            jentries.deinit();
        }
        report_causes.collectJson(allocator, causes.items, &names, &positions, *jentries) catch return;
        for (je of jentries.items) {
            Output.print("{s}\n", .{je.text.items});
        }
        Output.flush();
    }
}

fn emitExplainReports(allocator: std.mem.Allocator, explain_mask: u16, res: auto, texts: *const aot_compile.SourceTexts) {
    const ES = aot_opts_types.ExplainSet;
    const want_text = (explain_mask & ES.TEXT) != 0;
    const want_json = (explain_mask & ES.JSON) != 0;
    if (want_text || want_json) {
        emitExplainCauses(allocator, want_text, want_json, res, texts);
    }
    const want_guards = (explain_mask & ES.CHECKS) != 0;
    const want_guards_json = (explain_mask & ES.CHECKS_JSON) != 0;
    if (want_guards || want_guards_json) {
        emitExplainGuards(allocator, want_guards, want_guards_json, res, texts);
    }
    if ((explain_mask & ES.RUNTIME_USE) != 0) {
        emitExplainTrimReport(allocator, res, texts);
    }
    if ((explain_mask & ES.ALLOCATIONS) != 0) {
        emitExplainAllocations(allocator, res, texts);
    }
    if ((explain_mask & ES.FORMS) != 0) {
        emitExplainForms(allocator, res);
    }
    if ((explain_mask & ES.STATISTICS) != 0) {
        const stats = res.statistics();
        let line_buf: [256]u8 = undefined;
        let sidx: usize = 0;
        while (sidx < stats.len) : (sidx += 1) {
            const line_len = unsafe { Bun__AOT__formatStatisticLine(@as(u32, @intCast(sidx)), stats[sidx], &line_buf, line_buf.len) };
            if (line_len > 0) {
                Output.prettyErrorln("{s}", .{line_buf[0..line_len]});
            }
        }
        Output.flush();
    }
}

fn emitExplainTrimReport(allocator: std.mem.Allocator, res: auto, texts: *const aot_compile.SourceTexts) {
    let cwd_buf: [4096]u8 = undefined;
    const cwd: []const u8 = std.process.getCwd(&cwd_buf) catch "";

    const unseen_bytes = res.unseenCodeBytes();
    const builtins_bytes = res.builtinsUsedBytes();
    const features_bytes = res.featuresUsedBytes();
    const locales_bytes = res.localesUsedBytes();

    let first_blocker_code: []const u8 = "no-report";
    if (unseen_bytes.len == 0) {
        Output.prettyErrorln("aot: trim: the compiler can see every API this program uses", {});
    } else {
        let uoff: usize = 0;
        let bname_buf: [256]u8 = undefined;
        let pos_buf: [512]u8 = undefined;
        while (uoff + 24 <= unseen_bytes.len) : (uoff += 24) {
            const cause = std.mem.readInt(u32, unseen_bytes[uoff..][0..4], .little);
            let builtin_id = std.mem.readInt(u32, unseen_bytes[uoff + 4 ..][0..4], .little);
            const loc_mod = std.mem.readInt(u32, unseen_bytes[uoff + 16 ..][0..4], .little);
            const loc_pos = std.mem.readInt(u32, unseen_bytes[uoff + 20 ..][0..4], .little);
            const info = unseenCodeInfo(cause);
            if (uoff == 0) first_blocker_code = info.code;
            if ((cause == 3 || cause == 8) && builtin_id == std.math.maxInt(u32)) {
                let soff: usize = 0;
                while (soff + 24 <= unseen_bytes.len) : (soff += 24) {
                    const scause = std.mem.readInt(u32, unseen_bytes[soff..][0..4], .little);
                    const sbid = std.mem.readInt(u32, unseen_bytes[soff + 4 ..][0..4], .little);
                    const smod = std.mem.readInt(u32, unseen_bytes[soff + 16 ..][0..4], .little);
                    const spos = std.mem.readInt(u32, unseen_bytes[soff + 20 ..][0..4], .little);
                    if (scause == 1 && sbid != std.math.maxInt(u32) && smod == loc_mod && spos == loc_pos) {
                        builtin_id = sbid;
                        break;
                    }
                }
            }
            const bname_len = if (builtin_id != std.math.maxInt(u32)) unsafe { Bun__AOT__formatBuiltinName(builtin_id, &bname_buf, bname_buf.len) } else 0;
            const pos_str = formatWitnessPos(texts, cwd, loc_mod, loc_pos, &pos_buf);
            if (bname_len > 0) {
                Output.prettyErrorln("aot: trim: blocked by {s}: {s} ({s}){s}", .{ info.code, info.sentence, bname_buf[0..bname_len], pos_str });
            } else {
                Output.prettyErrorln("aot: trim: blocked by {s}: {s}{s}", .{ info.code, info.sentence, pos_str });
            }
        }
    }

    // 2. Builtin uses lines (sorted & deduplicated)
    let use_lines = std.array_list.Managed([]u8).init(allocator);
    defer {
        for (l of use_lines.items) allocator.free(l);
        use_lines.deinit();
    }
    {
        let off: usize = 0;
        let line_buf: [256]u8 = undefined;
        let bname_buf: [256]u8 = undefined;
        while (off + 24 <= builtins_bytes.len) : (off += 24) {
            const builtin_id = std.mem.readInt(u32, builtins_bytes[off..][0..4], .little);
            const uses_mask = std.mem.readInt(u32, builtins_bytes[off + 4 ..][0..4], .little);
            if ((uses_mask & (1 << 7)) != 0 || (uses_mask & ~@as(u32, 1)) == 0) continue;
            const l1 = unsafe { Bun__AOT__formatTrimUsesItem(builtin_id, &line_buf, line_buf.len) };
            if (l1 > 0) {
                if (dup := allocator.dupe(u8, line_buf[0..l1]) catch null) use_lines.append(dup) catch allocator.free(dup);
            }
            const root_id = unsafe { Bun__AOT__builtinRootId(builtin_id) };
            if (root_id != std.math.maxInt(u32) && root_id != builtin_id) {
                const l2 = unsafe { Bun__AOT__formatTrimUsesItem(root_id, &line_buf, line_buf.len) };
                if (l2 > 0) {
                    if (dup := allocator.dupe(u8, line_buf[0..l2]) catch null) use_lines.append(dup) catch allocator.free(dup);
                }
            }
            if ((uses_mask & (1 << 5)) != 0) {
                const bn = unsafe { Bun__AOT__formatBuiltinName(builtin_id, &bname_buf, bname_buf.len) };
                if (bn > 0) {
                    if (esc := std.fmt.allocPrint(allocator, "aot: trim: uses {s} (escapes, so any member may be used)", .{bname_buf[0..bn]}) catch null) {
                        use_lines.append(esc) catch allocator.free(esc);
                    }
                }
            }
        }
        const empty_sort_ctx: void = undefined;
        std.mem.sort([]u8, use_lines.items, empty_sort_ctx, stringSliceLessThan);
        let prev: []const u8 = "";
        for (line of use_lines.items) {
            if (std.mem.eql(u8, line, prev)) continue;
            prev = line;
            Output.prettyErrorln("{s}", .{line});
        }
    }

    // 3. Locale line
    {
        let loff: usize = 0;
        let printed_locale = false;
        let bname_buf: [256]u8 = undefined;
        let pos_buf: [512]u8 = undefined;
        while (loff + 32 <= locales_bytes.len) : (loff += 32) {
            const kind = std.mem.readInt(u32, locales_bytes[loff..][0..4], .little);
            if (kind == 0 || kind == 1) {
                const bid = std.mem.readInt(u32, locales_bytes[loff + 12 ..][0..4], .little);
                const lmod = std.mem.readInt(u32, locales_bytes[loff + 24 ..][0..4], .little);
                const lpos = std.mem.readInt(u32, locales_bytes[loff + 28 ..][0..4], .little);
                const bn = if (bid != std.math.maxInt(u32)) unsafe { Bun__AOT__formatBuiltinName(bid, &bname_buf, bname_buf.len) } else 0;
                const pstr = formatWitnessPos(texts, cwd, lmod, lpos, &pos_buf);
                const reason: []const u8 = if (kind == 1) "a call passes no locale, so the system's applies" else "the locale isn't a constant";
                if (bn > 0) {
                    Output.prettyErrorln("aot: trim: locales: all, because {s} ({s}){s}", .{ reason, bname_buf[0..bn], pstr });
                } else {
                    Output.prettyErrorln("aot: trim: locales: all, because {s}{s}", .{ reason, pstr });
                }
                printed_locale = true;
                break;
            }
        }
        if (!printed_locale) {
            if (unseen_bytes.len > 0) {
                Output.prettyErrorln("aot: trim: locales: all, because code loaded at run time could use any", {});
            } else {
                Output.prettyErrorln("aot: trim: locales: none", {});
            }
        }
    }

    // 4. Kept / Removed feature lines
    {
        let used_witness: [512]TrimFeatureWitness? = @splat(null);
        let foff: usize = 0;
        let bname_buf: [256]u8 = undefined;
        while (foff + 28 <= features_bytes.len) : (foff += 28) {
            const feat = std.mem.readInt(u32, features_bytes[foff..][0..4], .little);
            const bid = std.mem.readInt(u32, features_bytes[foff + 4 ..][0..4], .little);
            const lmod = std.mem.readInt(u32, features_bytes[foff + 16 ..][0..4], .little);
            const lpos = std.mem.readInt(u32, features_bytes[foff + 20 ..][0..4], .little);
            const kind = std.mem.readInt(u32, features_bytes[foff + 24 ..][0..4], .little);
            if (feat >= 512 || kind == 2) continue;
            if (feat == 96 && bid != std.math.maxInt(u32)) continue;
            if ((feat == 142 || feat == 184 || feat == 135 || feat == 136) && kind != 0 && kind != 3) continue;
            const bn = if (bid != std.math.maxInt(u32)) unsafe { Bun__AOT__formatBuiltinName(bid, &bname_buf, bname_buf.len) } else 0;
            const is_internal = bn > 0 && bname_buf[0] == '%';
            const has_loc = lmod != std.math.maxInt(u32) && @as(usize, lmod) < texts.modules.items.len && !texts.isRuntime(@as(usize, lmod));
            if (existing := used_witness[@as(usize, feat)]) {
                const existing_has_loc = existing.loc_mod != std.math.maxInt(u32) && @as(usize, existing.loc_mod) < texts.modules.items.len && !texts.isRuntime(@as(usize, existing.loc_mod));
                if ((existing.is_internal && !is_internal) || (!existing_has_loc && has_loc && (!is_internal || existing.is_internal))) {
                    used_witness[@as(usize, feat)] = TrimFeatureWitness{ builtin_id: bid, loc_mod: lmod, loc_pos: lpos, is_internal: is_internal };
                }
            } else {
                used_witness[@as(usize, feat)] = TrimFeatureWitness{ builtin_id: bid, loc_mod: lmod, loc_pos: lpos, is_internal: is_internal };
            }
        }
        const fcount = unsafe { Bun__AOT__removableFeatureCount() };
        let disp_buf: [256]u8 = undefined;
        let pos_buf: [512]u8 = undefined;
        let fi: usize = 0;
        while (fi < fcount) : (fi += 1) {
            let feat_idx: u16 = 0;
            const dlen = unsafe { Bun__AOT__formatRemovableFeature(fi, &feat_idx, &disp_buf, disp_buf.len) };
            if (dlen == 0 || feat_idx >= 512) continue;
            if (w := used_witness[@as(usize, feat_idx)]) {
                const bn = if (w.builtin_id != std.math.maxInt(u32)) unsafe { Bun__AOT__formatBuiltinName(w.builtin_id, &bname_buf, bname_buf.len) } else 0;
                const pstr = formatWitnessPos(texts, cwd, w.loc_mod, w.loc_pos, &pos_buf);
                if (bn > 0) {
                    Output.prettyErrorln("aot: trim: kept {s}: used ({s}){s}", .{ disp_buf[0..dlen], bname_buf[0..bn], pstr });
                } else {
                    Output.prettyErrorln("aot: trim: kept {s}: used{s}", .{ disp_buf[0..dlen], pstr });
                }
            } else if (unseen_bytes.len > 0) {
                Output.prettyErrorln("aot: trim: kept {s}: code loaded at run time could use it ({s})", .{ disp_buf[0..dlen], first_blocker_code });
            }
        }
        if (unseen_bytes.len == 0) {
            fi = 0;
            while (fi < fcount) : (fi += 1) {
                let feat_idx: u16 = 0;
                const dlen = unsafe { Bun__AOT__formatRemovableFeature(fi, &feat_idx, &disp_buf, disp_buf.len) };
                if (dlen == 0 || feat_idx >= 512) continue;
                if (used_witness[@as(usize, feat_idx)] == null) {
                    Output.prettyErrorln("aot: trim: removed {s}: unused", .{disp_buf[0..dlen]});
                }
            }
        }
    }
    Output.flush();
}

pub struct CarrierInfo {
    id: [16]u8,
    image_form: aot_engine.TargetImageForm?,
}

enum IdentityStatus: u8 {
    Ok = 0,
    NotBun = 1,
    Differs = 2,
}

struct IdentityCtx {
    id: [16]u8 = std.mem.zeroes([16]u8),
    image_form: aot_engine.TargetImageForm? = null,
    status: IdentityStatus = .NotBun,
    diff_msg: std.array_list.Managed(u8),
}

fn readIdentityCb(ctx_ptr: *!?, reader: *exe_file.ImageReader): bool {
    const c: *IdentityCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const id = exe_identity.findFileIdentity(reader) catch {
        unsafe { c.status = .NotBun; }
        return false;
    };
    let desc = exe_identity.readRuntimeDescription(reader) catch {
        unsafe { c.status = .NotBun; }
        return false;
    };
    defer desc.~init();

    const unreadable_msg = "its description of the run time can't be read";
    const rt_host: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'H', 'O' ];
    const rt_engine: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'R', 'T' ];
    const rt_builtin_table: [8]u8 = [ 'B', 'U', 'N', 'A', 'O', 'T', 'T', 'B' ];
    if (host := desc.record(rt_host)) {
        if (rev := exe_identity.HostDescription.revisionIn(host)) {
            const own_rev = bun.Environment.git_sha;
            if (!std.mem.eql(u8, rev, own_rev)) {
                unsafe {
                    c.status = .Differs;
                    bun.handleOom(c.diff_msg.appendSlice("it is revision "));
                    bun.handleOom(c.diff_msg.appendSlice(rev));
                    bun.handleOom(c.diff_msg.appendSlice(" of Bun and this is "));
                    bun.handleOom(c.diff_msg.appendSlice(own_rev));
                }
                return false;
            }
        } else {
            unsafe {
                c.status = .Differs;
                bun.handleOom(c.diff_msg.appendSlice(unreadable_msg));
            }
            return false;
        }
    }

    const engine_opt = desc.record(rt_engine);
    const table_opt = desc.record(rt_builtin_table);
    if (engine_opt == null || table_opt == null) {
        unsafe {
            c.status = .Differs;
            bun.handleOom(c.diff_msg.appendSlice(unreadable_msg));
        }
        return false;
    }

    if (diff := aot_engine.describeDifferenceOfRuntime(default_allocator, engine_opt.?)) {
        let d = move diff;
        defer d.deinit();
        unsafe {
            c.status = .Differs;
            bun.handleOom(c.diff_msg.appendSlice(d.items));
        }
        return false;
    }

    if (diff := aot_engine.describeDifferenceOfRuntime(default_allocator, table_opt.?)) {
        let d = move diff;
        defer d.deinit();
        unsafe {
            c.status = .Differs;
            bun.handleOom(c.diff_msg.appendSlice(d.items));
        }
        return false;
    }

    unsafe {
        c.id = id;
        c.status = .Ok;
    }
    if (tag := desc.imageFormTag()) {
        unsafe { c.image_form = if (tag == 0) .Absolute else .PositionIndependent; }
    }
    return true;
}

pub fn readCarrierIdentity(compile_executable_path: ([]const u8)?): CarrierInfo {
    let pbuf: bun.PathBuffer = undefined;
    let path: [:0]const u8 = "";
    if (custom := compile_executable_path) {
        if (custom.len > 0 && custom.len < pbuf.len) {
            @memcpy(pbuf[0..custom.len], custom);
            pbuf[custom.len] = 0;
            path = pbuf[0..custom.len :0];
        }
    }
    if (path.len == 0) {
        path = bun.selfExePath() catch e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to locate self executable: {s}", .{@errorName(e)});
            Output.flush();
            Global.exit(1);
        };
    }

    const default_target = cli.Cli.CompileTarget{};
    switch (bun.sys.open(path, bun.O.RDONLY | bun.O.CLOEXEC | bun.O.NONBLOCK, 0)) {
        .result fd => fd.close(),
        .err e => {
            Output.prettyErrorln("<r><red>error<r><d>:<r> failed to read executable for '{f}': {f}", .{ &default_target, e });
            Output.flush();
            Global.exit(1);
        },
    }

    let ic = IdentityCtx{ diff_msg: std.array_list.Managed(u8).init(default_allocator) };
    defer ic.diff_msg.deinit();
    const ok = exe_file.withExecutableImage(path, unsafe { @ptrCast(&ic) }, readIdentityCb) catch e => {
        Output.prettyErrorln("<r><red>error<r><d>:<r> failed to read executable for '{f}': {s}", .{ &default_target, @errorName(e) });
        Output.flush();
        Global.exit(1);
    };
    if (!ok) {
        if (ic.status == .NotBun) {
            Output.prettyErrorln(
                "<r><red>error<r><d>:<r> {s} can't run code compiled by this Bun. It isn't a Bun executable, or it's a different version. Use the same version of Bun, built for this platform",
                .{path},
            );
        } else {
            Output.prettyErrorln(
                "<r><red>error<r><d>:<r> {s} can't run code compiled by this Bun: {s}\n<cyan>note<r><d>:<r> use a Bun built from the same sources with the same configuration",
                .{ path, ic.diff_msg.items },
            );
        }
        Output.flush();
        Global.exit(1);
    }
    return CarrierInfo{ id: ic.id, image_form: ic.image_form };
}

import exe_identity from "../exe_format/identity.cp";
import exe_file from "../standalone_graph/executable_file.cp";

import MetafileBuilder from "../bundler/linker_context/MetafileBuilder.zig";
import aot_engine from "../aot/engine.cp";
import aot_compile from "../aot/compile.cp";
import aot_options from "../aot/options.cp";
/// Names are stored as valid UTF-8, so two names that differ only in invalid bytes collide.
pub fn toEmbeddedName(allocator: std.mem.Allocator, name: []const u8): []u8 {
    if (std.unicode.utf8ValidateSlice(name)) {
        return bun.handleOom(allocator.dupe(u8, name));
    }
    let out = bun.handleOom(std.array_list.Managed(u8).initCapacity(allocator, name.len));
    let i: usize = 0;
    while (i < name.len) {
        const b0 = name[i];
        if (b0 < 0x80) {
            bun.handleOom(out.append(b0));
            i += 1;
            continue;
        }
        const seq_len: usize = std.unicode.utf8ByteSequenceLength(b0) catch 0;
        const valid = if (seq_len >= 2 && i + seq_len <= name.len)
            (std.unicode.utf8Decode(name[i .. i + seq_len]) catch null) != null
        else
            false;
        if (valid) {
            bun.handleOom(out.appendSlice(name[i .. i + seq_len]));
            i += seq_len;
        } else {
            bun.handleOom(out.appendSlice("\xEF\xBF\xBD"));
            i += 1;
        }
    }
    return bun.handleOom(out.toOwnedSlice());
}

fn withoutTrailingSep(p: []const u8): []const u8 {
    let end = p.len;
    while (end > 0) {
        const c = p[end - 1];
        if (c == '/' || (comptime bun.Environment.isWindows && c == '\\')) {
            end -= 1;
        } else {
            break;
        }
    }
    return p[0..end];
}

fn failAssetRead(allocator: std.mem.Allocator, asset_path: []const u8, e: bun.sys.Error): []u8 {
    return bun.handleOom(std.fmt.allocPrint(allocator, "failed to read asset {f}: {f}", .{ bun.fmt.quote(asset_path), e }));
}

fn pushCompileAsset(
    allocator: std.mem.Allocator,
    seen: *std.StringHashMap(void),
    out: *std.array_list.Managed(options.OutputFile),
    asset: []const u8,
    raw_dest: []const u8,
    bytes: []u8,
): ([]u8)? {
    const embedded_dest = toEmbeddedName(bun.default_allocator, raw_dest);
    if (seen.contains(embedded_dest)) {
        const msg = bun.handleOom(std.fmt.allocPrint(
            allocator,
            "asset {f} collides with another embedded file at {f}",
            .{ bun.fmt.quote(asset), bun.fmt.quote(embedded_dest) },
        ));
        unsafe { bun.default_allocator.free(embedded_dest); }
        unsafe { bun.default_allocator.free(bytes); }
        return msg;
    }
    const unit: void = undefined;
    bun.handleOom(seen.put(embedded_dest, unit));

    let of = options.OutputFile.zero_value;
    of.loader = .file;
    of.input_loader = .file;
    of.output_kind = .asset;
    of.dest_path = embedded_dest;
    of.size = bytes.len;
    of.size_without_sourcemap = bytes.len;
    of.value = options.OutputFile.Value{
        buffer: options.OutputFile.ValueBuffer{
            allocator: bun.default_allocator,
            bytes: bytes,
        },
    };
    of.side = .client;
    bun.handleOom(out.append(of));
    return null;
}

pub fn collectCompileAssets(
    allocator: std.mem.Allocator,
    assets: []const []const u8,
    outfile: []const u8,
    out: *std.array_list.Managed(options.OutputFile),
): ([]u8)? {
    const entry_name = std.fs.path.basename(outfile);

    let seen = std.StringHashMap(void).init(allocator);
    defer seen.deinit();
    const unit: void = undefined;
    for (f of out.items) {
        if (!f.output_kind.isFileInStandaloneMode()) {
            continue;
        }
        bun.handleOom(seen.put(bun.strings.removeLeadingDotSlash(f.dest_path), unit));
    }

    const cwd = bun.FD.cwd();
    let empty_skip: [0]bun.OSPathSlice = undefined;
    for (asset of assets) {
        const asset_trimmed = withoutTrailingSep(asset);
        const base = std.fs.path.basename(asset_trimmed);
        if (base.len == 0 || strings.eqlComptime(base, ".") || strings.eqlComptime(base, "..")) {
            return failAssetRead(allocator, asset, bun.sys.Error.fromCode(.INVAL, .open));
        }
        if (strings.eqlLong(base, entry_name, true)) {
            return bun.handleOom(std.fmt.allocPrint(
                allocator,
                "asset {f} would embed at the same path as the entry point; use a different outfile",
                .{bun.fmt.quote(asset)},
            ));
        }
        if (std.mem.indexOfScalar(u8, asset_trimmed, 0) != null) {
            return failAssetRead(allocator, asset, bun.sys.Error.fromCode(.NAMETOOLONG, .open));
        }

        const asset_z = bun.handleOom(allocator.dupeZ(u8, asset_trimmed));
        defer unsafe { allocator.free(asset_z); }

        const st = switch (bun.sys.stat(asset_z)) {
            .result s => s,
            .err e => return failAssetRead(allocator, asset, e),
        };

        if (bun.S.ISDIR(st.mode)) {
            const dir_fd = switch (bun.openDirForIteration(cwd, asset_trimmed)) {
                .result d => d,
                .err e => return failAssetRead(allocator, asset, e),
            };
            defer dir_fd.close();

            let walker = bun.handleOom(Walker.walk(dir_fd, allocator, empty_skip[0..0], empty_skip[0..0]));
            defer walker.deinit();
            walker.resolve_unknown_entry_types = true;
            while (true) {
                const entry_opt = switch (walker.next()) {
                    .result opt => opt,
                    .err e => return failAssetRead(allocator, asset, e),
                };
                if (entry_opt == null) break;
                const entry = entry_opt.?;
                if (entry.kind != .file) continue;

                const bytes = switch (bun.sys.File.readFrom(entry.dir, entry.basename, bun.default_allocator)) {
                    .result b => b,
                    .err e => return failAssetRead(allocator, asset, e),
                };

                let rel_buf: bun.PathBuffer = undefined;
                const rel: []const u8 = if (comptime bun.Environment.isWindows)
                    bun.path.platformToPosixBuf(u8, bun.strings.fromUTF16Alloc(allocator, entry.path) catch e => bun.handleOom(e), &rel_buf)
                else
                    entry.path;

                let dest = bun.handleOom(allocator.alloc(u8, base.len + 1 + rel.len));
                defer unsafe { allocator.free(dest); }
                @memcpy(dest[0..base.len], base);
                dest[base.len] = '/';
                @memcpy(dest[base.len + 1 ..], rel);

                if (err_msg := pushCompileAsset(allocator, &seen, out, asset, dest, bytes)) {
                    return err_msg;
                }
            }
        } else if (bun.S.ISREG(st.mode)) {
            const bytes = switch (bun.sys.File.readFrom(cwd, asset_trimmed, bun.default_allocator)) {
                .result b => b,
                .err e => return failAssetRead(allocator, asset, e),
            };
            if (err_msg := pushCompileAsset(allocator, &seen, out, asset, base, bytes)) {
                return err_msg;
            }
        } else {
            return bun.handleOom(std.fmt.allocPrint(
                allocator,
                "asset {f} is not a regular file or directory",
                .{bun.fmt.quote(asset)},
            ));
        }
    }
    return null;
}

import Walker from "../sys/walker_skippable.cp";
import aot_opts_types from "../options_types/aot_options.cp";
import aot_embed from "../aot/embed.cp";
import compile_options from "../runtime/cli/compile_options.cp";
import stopped_builds from "../crash_handler/stopped_builds.cp";
import report_causes from "../aot/report/causes.cp";
import report_guards from "../aot/report/guards.cp";
import report_allocations from "../aot/report/allocations.cp";
import report_code_forms from "../aot/report/code_forms.cp";
import report_json from "../aot/report/json.cp";
import report_wording from "../aot/report/wording.cp";
import report_levels from "../aot/report/levels.cp";

@c {
    fn Bun__AOT__describeWhereThisThreadStopped(buffer: [*]u8!, capacity: usize): usize;
    fn Bun__AOT__describeWhatThreadsAreCompiling(buffer: [*]u8!, capacity: usize): usize;
    fn Bun__AOT__formatTrimUsesLine(
        builtin_id: u32,
        uses_mask: u32,
        out: [*]u8!,
        capacity: usize,
    ): usize;
    fn Bun__AOT__formatBuiltinName(
        builtin_id: u32,
        out: [*]u8!,
        capacity: usize,
    ): usize;
    fn Bun__AOT__builtinRootId(builtin_id: u32): u32;
    fn Bun__AOT__formatTrimUsesItem(
        builtin_id: u32,
        out: [*]u8!,
        capacity: usize,
    ): usize;
    fn Bun__AOT__removableFeatureCount(): usize;
    fn Bun__AOT__formatRemovableFeature(
        idx: usize,
        out_feature_index: *u16!,
        out: [*]u8!,
        capacity: usize,
    ): usize;
    fn Bun__AOT__formatStatisticLine(
        statistic_id: u32,
        count: u64,
        out: [*]u8!,
        capacity: usize,
    ): usize;
}
import fs from "../resolver/fs.zig";
import resolver_mod from "../resolver/resolver.zig";
import options from "../bundler/options.zig";
import resolve_path from "../paths/resolve_path.zig";
import bundle_v2 from "../bundler/bundle_v2.zig";
const BundleV2 = bundle_v2.BundleV2;
import cli from "./cli.zig";
const Command = cli.Command;
import runtime from "../js_parser/runtime.zig";
const Runtime = runtime.Runtime;

import bun from "bun";
const Global = bun.Global;
const Output = bun.Output;
const default_allocator = bun.default_allocator;
const strings = bun.strings;
const transpiler = bun.transpiler;
