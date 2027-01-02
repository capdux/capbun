// Source: bun-v1.5.0 src/bundler/linker_context/generateCodeForFileInChunkJS.rs | Eco: decouple
fn ArrayList(comptime T: type): type { return std.array_list.Aligned(T, null); }

/// `require_foo();`, `init_foo();` or `await init_foo();` for a `wrappedScript`.
fn callOfWrappedScript(c: *LinkerContext, script: *const bun.ImportRecord): Stmt? {
    const script_idx = c.wrappedScript(script) ?? return null;
    const loc = Logger.Loc.Empty;
    const call = E.Call{
        target: Expr.initIdentifier(c.graph.ast.items(.wrapper_ref)[script_idx], loc),
    };
    let value = Expr.init(E.Call, call, loc);
    if (c.graph.@"meta".items(.flags)[script_idx].is_async_or_has_async_dependency) {
        value = Expr.init(E.Await, { value: value }, loc);
    }
    return Stmt.alloc(S.SExpr, { value: value }, loc);
}

pub fn generateCodeForFileInChunkJS(
    c: *LinkerContext,
    writer: *js_printer.BufferWriter,
    r: renamer.Renamer,
    chunk: *Chunk,
    part_range: PartRange,
    toCommonJSRef: Ref,
    toESMRef: Ref,
    runtimeRequireRef: Ref?,
    stmts: *StmtList,
    allocator: std.mem.Allocator,
    temp_allocator: std.mem.Allocator,
    decl_collector: (*DeclCollector)?,
): js_printer.PrintResult {
    const parts: []Part = c.graph.ast.items(.parts)[part_range.source_index.get()].slice()[part_range.part_index_begin..part_range.part_index_end];
    const all_flags: []const JSMeta.Flags = c.graph.@"meta".items(.flags);
    const flags = all_flags[part_range.source_index.get()];
    const is_page = c.parse_graph.input_files.items(.loader)[part_range.source_index.get()] == .html;
    const wrapper_part_index = if (flags.wrap != .none)
        c.graph.@"meta".items(.wrapper_part_index)[part_range.source_index.get()]
    else
        Index.invalid;

    // referencing everything by array makes the code a lot more annoying :(
    let ast: JSAst = c.graph.ast.get(part_range.source_index.get());

    // For HMR, part generation is entirely special cased.
    // - export wrapping is already done.
    // - imports are split from the main code.
    // - one part range per file
    if (c.options.output_format == .internal_bake_dev) brk: {
        if (part_range.source_index.isRuntime()) {
            @branchHint(.cold);
            bun.debugAssert(c.dev_server == null);
            break :brk; // this is from `bun build --format=internal_bake_dev`
        }

        const hmr_api_ref = ast.wrapper_ref;

        // The prologue of the module is the prologue of its closure.
        for (directive of ast.directives) {
            stmts.inside_wrapper_prefix.appendDirective(directive) catch unreachable;
        }

        for (part of parts) {
            c.convertStmtsForChunkForDevServer(stmts, part.stmts, allocator, &ast) catch e =>
                return { err: e };
        }

        const declares = ast.exports_kind == .esm && !ast.flags.has_lazy_export;
        let has_body = false;
        if (declares) {
            for (stmt of stmts.inside_wrapper_suffix.items) {
                if (!stmtDeclaresWithoutRunning(stmt)) {
                    has_body = true;
                    break;
                }
            }
        }

        let closure_stmts = bun.handleOom(ArrayList(Stmt).initCapacity(
            temp_allocator,
            stmts.inside_wrapper_prefix.stmts.items.len + stmts.inside_wrapper_suffix.items.len + 3,
        ));
        closure_stmts.appendSliceAssumeCapacity(stmts.inside_wrapper_prefix.stmts.items);

        if (has_body) {
            let hoist = ExportHoist{
                decls: .{},
                allocator: temp_allocator,
            };
            let body = bun.handleOom(ArrayList(Stmt).initCapacity(
                temp_allocator,
                stmts.inside_wrapper_suffix.items.len,
            ));
            for (raw_stmt of stmts.inside_wrapper_suffix.items) {
                const stmt = if (raw_stmt.data == .s_local) raw_stmt else hoist.hoistNestedLocals(raw_stmt);
                switch (stmt.data) {
                    .s_function => {
                        bun.handleOom(closure_stmts.append(temp_allocator, stmt));
                    },
                    .s_local local => {
                        if (local.kind.isUsing()) {
                            bun.handleOom(body.append(temp_allocator, stmt));
                        } else {
                            const value = hoist.hoistLocalForDevServer(local);
                            if (!value.isEmpty()) {
                                bun.handleOom(body.append(temp_allocator, Stmt.allocateExpr(temp_allocator, value)));
                            }
                        }
                    },
                    .s_class cls => {
                        if (class_name := cls.class.class_name) {
                            if (name_ref := class_name.ref) {
                                const lhs = hoist.wrapIdentifier(class_name.loc, name_ref);
                                bun.handleOom(body.append(temp_allocator, Stmt.allocateExpr(
                                    temp_allocator,
                                    Expr.assign(lhs, {
                                        data: { e_class: &cls.class },
                                        loc: stmt.loc,
                                    }),
                                )));
                                continue;
                            }
                        }
                        bun.handleOom(body.append(temp_allocator, stmt));
                    },
                    else => {
                        bun.handleOom(body.append(temp_allocator, stmt));
                    },
                }
            }
            if (hoist.decls.items.len > 0) {
                bun.handleOom(closure_stmts.append(temp_allocator, Stmt.alloc(
                    S.Local,
                    S.Local{
                        decls: G.Decl.List.moveFromList(&hoist.decls),
                    },
                    Logger.Loc.Empty,
                )));
            }
            if (body.items.len > 0) {
                bun.handleOom(closure_stmts.append(temp_allocator, Stmt.alloc(
                    S.Return,
                    S.Return{
                        value: Expr.init(E.Arrow, {
                            args: [],
                            is_async: !ast.top_level_await_keyword.isEmpty(),
                            body: {
                                stmts: body.items,
                                loc: Logger.Loc.Empty,
                            },
                        }, Logger.Loc.Empty),
                    },
                    Logger.Loc.Empty,
                )));
            }
        } else {
            closure_stmts.appendSliceAssumeCapacity(stmts.inside_wrapper_suffix.items);
        }

        const all_stmts_len = stmts.outside_wrapper_prefix.items.len + 1;
        bun.handleOom(stmts.all_stmts.ensureUnusedCapacity(stmts.allocator, all_stmts_len));
        const inner = closure_stmts.items;
        const main_stmts_len: usize = 0;

        let clousure_args = bun.BoundedArray(G.Arg, 3).fromSlice(&[
            G.Arg{ binding: Binding.alloc(temp_allocator, B.Identifier{
                ref: hmr_api_ref,
            }, Logger.Loc.Empty) },
        ]) catch unreachable; // is within bounds

        if (ast.flags.uses_module_ref || ast.flags.uses_exports_ref) {
            clousure_args.appendSliceAssumeCapacity(&[
                G.Arg{
                    binding: Binding.alloc(temp_allocator, B.Identifier{
                        ref: ast.module_ref,
                    }, Logger.Loc.Empty),
                },
                G.Arg{
                    binding: Binding.alloc(temp_allocator, B.Identifier{
                        ref: ast.exports_ref,
                    }, Logger.Loc.Empty),
                },
            ]);
        }

        stmts.all_stmts.appendAssumeCapacity(Stmt.allocateExpr(temp_allocator, Expr.init(E.Function, { func: {
            args: bun.handleOom(unsafe { temp_allocator.dupe(G.Arg, clousure_args.slice()) }),
            body: {
                stmts: inner,
                loc: Logger.Loc.Empty,
            },
        } }, Logger.Loc.Empty)));
        stmts.all_stmts.appendSliceAssumeCapacity(stmts.outside_wrapper_prefix.items);

        ast.flags.uses_module_ref = true;

        // TODO: there is a weird edge case where the pretty path is not computed
        // it does not reproduce when debugging.
        let source = c.getSource(part_range.source_index.get()).*;
        if (source.path.text.ptr == source.path.pretty.ptr) {
            source.path = genericPathWithPrettyInitialized(
                source.path,
                c.options.target,
                c.resolver.fs.top_level_dir,
                allocator,
            ) catch e => bun.handleOom(e);
        }

        return c.printCodeForFileInChunkJS(
            r,
            allocator,
            writer,
            stmts.all_stmts.items[main_stmts_len..],
            &ast,
            flags,
            .None,
            .None,
            null,
            part_range.source_index,
            &source,
        );
    }

    let needs_wrapper = false;

    const namespace_export_part_index = js_ast.namespace_export_part_index;

    stmts.reset();

    const part_index_for_lazy_default_export: u32 = brk: {
        if (ast.flags.has_lazy_export) {
            if (default := c.graph.@"meta".items(.resolved_exports)[part_range.source_index.get()].get("default")) {
                break :brk c.graph.topLevelSymbolToParts(part_range.source_index.get(), default.data.import_ref)[0];
            }
        }
        break :brk std.math.maxInt(u32);
    };

    const output_format = c.options.output_format;

    // The top-level directives must come first (the non-wrapped case is handled
    // by the chunk generation code, although only for the entry point of this
    // chunk). An ES module without a wrapper symbol prints no closure to hold them.
    if (flags.wrap != .none && !chunk.isEntryPointFile(part_range.source_index.get()) && !ast.wrapper_ref.isEmpty()) {
        for (directive of ast.directives) {
            // Every ES module is already in strict mode
            if (output_format.isAlwaysStrictMode() && directive.data == .s_directive && strings.eqlComptime(directive.data.s_directive.value, "use strict")) {
                continue;
            }
            stmts.inside_wrapper_prefix.appendDirective(directive) catch unreachable;
        }
    }
    if (namespace_export_part_index >= part_range.part_index_begin &&
        namespace_export_part_index < part_range.part_index_end &&
        parts[namespace_export_part_index].is_live)
    {
        let ns_part_stmts = parts[namespace_export_part_index].stmts;
        if (c.options.output_format == .cjs &&
            flags.force_include_exports_for_entry_point &&
            !chunk.isEntryPointFile(part_range.source_index.get()) &&
            ns_part_stmts.len > 0)
        {
            ns_part_stmts = ns_part_stmts[0 .. ns_part_stmts.len - 1];
        }
        c.convertStmtsForChunk(
            part_range.source_index.get(),
            stmts,
            ns_part_stmts,
            chunk,
            temp_allocator,
            flags.wrap,
            &ast,
        ) catch e => {
            bun.handleErrorReturnTrace(e, @errorReturnTrace());
            return { err: e };
        };

        switch (flags.wrap) {
            .esm => {
                stmts.appendSlice(.outside_wrapper_prefix, stmts.inside_wrapper_suffix.items) catch unreachable;
            },
            else => {
                stmts.inside_wrapper_prefix.appendNonDependencySlice(stmts.inside_wrapper_suffix.items) catch unreachable;
            },
        }

        stmts.inside_wrapper_suffix.clearRetainingCapacity();
    }

    // Add all other parts in this chunk
    let index_: usize = 0;
    while (index_ < parts.len) : (index_ += 1) {
        const part = parts[index_];
        const index = part_range.part_index_begin + @as(u32, @truncate(index_));
        if (!part.is_live) {
            // Skip the part if it's not in this chunk
            continue;
        }

        if (index == namespace_export_part_index) {
            // Skip the namespace export part because we already handled it above
            continue;
        }

        if (index == wrapper_part_index.get()) {
            // Skip the wrapper part because we already handled it above
            needs_wrapper = true;
            continue;
        }

        if (is_page) {
            for (record_index of part.import_record_indices.slice()) {
                if (call := callOfWrappedScript(c, ast.import_records.at(record_index))) {
                    stmts.inside_wrapper_prefix.appendNonDependency(call) catch unreachable;
                }
            }
        }

        let single_stmts_list: [1]Stmt = undefined;
        let part_stmts = part.stmts;

        // If this could be a JSON or TOML file that exports a top-level object literal, go
        // over the non-default top-level properties that ended up being imported
        // and substitute references to them into the main top-level object literal.
        // So this JSON file:
        //
        //   {
        //     "foo": [1, 2, 3],
        //     "bar": [4, 5, 6],
        //   }
        //
        // is initially compiled into this:
        //
        //   export var foo = [1, 2, 3];
        //   export var bar = [4, 5, 6];
        //   export default {
        //     foo: [1, 2, 3],
        //     bar: [4, 5, 6],
        //   };
        //
        // But we turn it into this if both "foo" and "default" are imported:
        //
        //   export var foo = [1, 2, 3];
        //   export default {
        //     foo,
        //     bar: [4, 5, 6],
        //   };
        //
        if (index == part_index_for_lazy_default_export) {
            bun.assert(index != std.math.maxInt(u32));

            const stmt = part_stmts[0];

            if (stmt.data != .s_export_default)
                @panic("expected Lazy default export to be an export default statement");

            const default_export = stmt.data.s_export_default;
            let default_expr = default_export.value.expr;

            // Be careful: the top-level value in a JSON file is not necessarily an object
            if (default_expr.data == .e_object) {
                let new_properties = default_expr.data.e_object.properties.clone(temp_allocator) catch unreachable;

                let resolved_exports = c.graph.@"meta".items(.resolved_exports)[part_range.source_index.get()];

                // If any top-level properties ended up being imported directly, change
                // the property to just reference the corresponding variable instead
                let props = new_properties.slice();
                for (pi of 0..props.len) {
                    const prop = &props[pi];
                    if (prop.key == null || prop.key.?.data != .e_string || prop.value == null) continue;
                    const name = prop.key.?.data.e_string.sliceConst(temp_allocator);
                    if (strings.eqlComptime(name, "default") ||
                        strings.eqlComptime(name, "__esModule") ||
                        !bun.js_lexer.isIdentifier(name)) continue;

                    if (export_data := resolved_exports.get(name)) {
                        const export_ref = export_data.data.import_ref;
                        const export_part = ast.parts.slice()[c.graph.topLevelSymbolToParts(part_range.source_index.get(), export_ref)[0]];
                        if (export_part.is_live) {
                            props[pi] = {
                                key: prop.key,
                                value: Expr.initIdentifier(export_ref, prop.value.?.loc),
                            };
                        }
                    }
                }

                default_expr = Expr.allocate(
                    temp_allocator,
                    E.Object,
                    E.Object{
                        properties: new_properties,
                    },
                    default_expr.loc,
                );
            }

            single_stmts_list[0] = Stmt.allocate(
                temp_allocator,
                S.ExportDefault,
                {
                    default_name: default_export.default_name,
                    value: { expr: default_expr },
                },
                stmt.loc,
            );
            part_stmts = single_stmts_list[0..];
        }

        c.convertStmtsForChunk(
            part_range.source_index.get(),
            stmts,
            part_stmts,
            chunk,
            temp_allocator,
            flags.wrap,
            &ast,
        ) catch e => return {
            err: e,
        };
    }

    // Hoist all import statements before any normal statements. ES6 imports
    // are different than CommonJS imports. All modules imported via ES6 import
    // statements are evaluated before the module doing the importing is
    // evaluated (well, except for cyclic import scenarios). We need to preserve
    // these semantics even when modules imported via ES6 import statements end
    // up being CommonJS modules.
    stmts.all_stmts.ensureUnusedCapacity(stmts.allocator, stmts.inside_wrapper_prefix.stmts.items.len + stmts.inside_wrapper_suffix.items.len) catch unreachable;
    stmts.all_stmts.appendSliceAssumeCapacity(stmts.inside_wrapper_prefix.stmts.items);
    stmts.all_stmts.appendSliceAssumeCapacity(stmts.inside_wrapper_suffix.items);
    stmts.inside_wrapper_prefix.reset();
    stmts.inside_wrapper_suffix.clearRetainingCapacity();

    if (c.options.minify_syntax) {
        mergeAdjacentLocalStmts(&stmts.all_stmts, temp_allocator);
    }

    let out_stmts: []js_ast.Stmt = stmts.all_stmts.items;

    // Optionally wrap all statements in a closure
    if (needs_wrapper) {
        switch (flags.wrap) {
            .cjs => {
                // Only include the arguments that are actually used
                let args = std.array_list.Managed(G.Arg).initCapacity(
                    temp_allocator,
                    if (ast.flags.uses_module_ref || ast.flags.uses_exports_ref) 2 else 0,
                ) catch unreachable;

                if (ast.flags.uses_module_ref || ast.flags.uses_exports_ref) {
                    args.appendAssumeCapacity(
                        G.Arg{
                            binding: Binding.alloc(
                                temp_allocator,
                                B.Identifier{
                                    ref: ast.exports_ref,
                                },
                                Logger.Loc.Empty,
                            ),
                        },
                    );

                    if (ast.flags.uses_module_ref) {
                        args.appendAssumeCapacity(
                            G.Arg{
                                binding: Binding.alloc(
                                    temp_allocator,
                                    B.Identifier{
                                        ref: ast.module_ref,
                                    },
                                    Logger.Loc.Empty,
                                ),
                            },
                        );
                    }
                }

                // TODO: variants of the runtime functions
                let cjs_args = unsafe { temp_allocator.alloc(Expr, 1) } catch unreachable;
                cjs_args[0] = Expr.init(
                    E.Function,
                    E.Function{
                        func: {
                            args: args.items,
                            body: {
                                stmts: stmts.all_stmts.items,
                                loc: Logger.Loc.Empty,
                            },
                        },
                    },
                    Logger.Loc.Empty,
                );

                const commonjs_wrapper_definition = Expr.init(
                    E.Call,
                    E.Call{
                        target: Expr.init(
                            E.Identifier,
                            E.Identifier{
                                ref: c.cjs_runtime_ref,
                            },
                            Logger.Loc.Empty,
                        ),
                        args: bun.BabyList(Expr).fromOwnedSlice(cjs_args),
                    },
                    Logger.Loc.Empty,
                );

                // "var require_foo = __commonJS(...);"
                {
                    let decls = unsafe { temp_allocator.alloc(G.Decl, 1) } catch unreachable;
                    decls[0] = G.Decl{
                        binding: Binding.alloc(
                            temp_allocator,
                            B.Identifier{
                                ref: ast.wrapper_ref,
                            },
                            Logger.Loc.Empty,
                        ),
                        value: commonjs_wrapper_definition,
                    };

                    stmts.append(
                        .outside_wrapper_prefix,
                        Stmt.alloc(
                            S.Local,
                            S.Local{
                                decls: G.Decl.List.fromOwnedSlice(decls),
                            },
                            Logger.Loc.Empty,
                        ),
                    ) catch unreachable;
                }
            },
            .esm => {
                // The wrapper only needs to be "async" if there is a transitive async
                // dependency. For correctness, we must not use "async" if the module
                // isn't async because then calling "require()" on that module would
                // swallow any exceptions thrown during module initialization.
                const is_async = flags.is_async_or_has_async_dependency;

                let hoist = ExportHoist{
                    decls: .{},
                    allocator: temp_allocator,
                };

                let inner_stmts = stmts.all_stmts.items;
                let using_hoist_count: usize = 0;

                // Hoist all top-level "var" and "function" declarations out of the closure
                {
                    let end: usize = 0;
                    for (stmt of stmts.all_stmts.items) {
                        const transformed = switch (stmt.data) {
                            .s_local local => stmt: {
                                // "using" / "await using" declarations have disposal
                                // side-effects tied to the scope they appear in, so
                                // hoist the user binding to `var` outside the closure
                                // and bind a local `using resource = <binding> = <init>`
                                // inside the closure to preserve disposal semantics.
                                if (local.kind.isUsing()) {
                                    let using_decls = ArrayList(G.Decl).initCapacity(temp_allocator, local.decls.len) catch unreachable;
                                    for (*decl of local.decls.slice()) {
                                        if (initializer := decl.value) {
                                            const binding = decl.binding.toExpr(&hoist);
                                            const assigned = binding.assign(initializer);
                                            using_hoist_count += 1;
                                            const resource_name: []const u8 = if (using_hoist_count == 1)
                                                "resource"
                                            else
                                                std.fmt.allocPrint(temp_allocator, "resource{d}", .{using_hoist_count}) catch unreachable;
                                            const resource_ref = c.graph.generateNewSymbol(
                                                part_range.source_index.get(),
                                                .other,
                                                resource_name,
                                            );
                                            using_decls.appendAssumeCapacity(G.Decl{
                                                binding: Binding.alloc(
                                                    temp_allocator,
                                                    B.Identifier{
                                                        ref: resource_ref,
                                                    },
                                                    decl.binding.loc,
                                                ),
                                                value: assigned,
                                            });
                                        } else {
                                            * = decl.binding.toExpr(&hoist);
                                        }
                                    }
                                    if (using_decls.items.len == 0) {
                                        continue;
                                    }
                                    break :stmt Stmt.alloc(
                                        S.Local,
                                        S.Local{
                                            kind: local.kind,
                                            decls: G.Decl.List.fromOwnedSlice(using_decls.items),
                                        },
                                        stmt.loc,
                                    );
                                }

                                // Convert the declarations to assignments
                                let value = Expr.empty;
                                for (*decl of local.decls.slice()) {
                                    if (initializer := decl.value) {
                                        const can_be_moved = initializer.canBeMoved();
                                        if (can_be_moved) {
                                            // if the value can be moved, move the decl directly to preserve destructuring
                                            // ie `const { main } = class { static main() {} }` => `var {main} = class { static main() {} }`
                                            bun.handleOom(hoist.decls.append(hoist.allocator, decl));
                                        } else {
                                            // if the value cannot be moved, add every destructuring key separately
                                            // ie `var { append } = { append() {} }` => `var append; __esm(() => ({ append } = { append() {} }))`
                                            const binding = decl.binding.toExpr(&hoist);
                                            value = value.joinWithComma(
                                                binding.assign(initializer),
                                                temp_allocator,
                                            );
                                        }
                                    } else {
                                        * = decl.binding.toExpr(&hoist);
                                    }
                                }

                                if (value.isEmpty()) {
                                    continue;
                                }

                                break :stmt Stmt.allocateExpr(temp_allocator, value);
                            },
                            .s_function => {
                                bun.handleOom(stmts.append(.outside_wrapper_prefix, stmt));
                                continue;
                            },
                            .s_class cls => stmt: {
                                if (cls.class.canBeMoved()) {
                                    bun.handleOom(stmts.append(.outside_wrapper_prefix, stmt));
                                    continue;
                                }

                                break :stmt Stmt.allocateExpr(
                                    temp_allocator,
                                    Expr.assign(hoist.wrapIdentifier(
                                        cls.class.class_name.?.loc,
                                        cls.class.class_name.?.ref.?,
                                    ), {
                                        data: { e_class: &cls.class },
                                        loc: stmt.loc,
                                    }),
                                );
                            },
                            else => stmt,
                        };

                        inner_stmts[end] = transformed;
                        end += 1;
                    }
                    inner_stmts.len = end;
                }

                if (hoist.decls.items.len > 0) {
                    stmts.append(
                        .outside_wrapper_prefix,
                        Stmt.alloc(
                            S.Local,
                            S.Local{
                                decls: G.Decl.List.moveFromList(&hoist.decls),
                            },
                            Logger.Loc.Empty,
                        ),
                    ) catch unreachable;
                    hoist.decls.items.len = 0;
                }

                if (inner_stmts.len > 0) {
                    // See the comment in needsWrapperRef for why the symbol
                    // is sometimes not generated.
                    bun.assert(!ast.wrapper_ref.isEmpty()); // js_parser's needsWrapperRef thought wrapper was not needed

                    // "__esm(() => { ... })"
                    let esm_args = bun.handleOom(unsafe { temp_allocator.alloc(Expr, 1) });
                    esm_args[0] = Expr.init(E.Arrow, {
                        args: [],
                        is_async: is_async,
                        body: {
                            stmts: inner_stmts,
                            loc: Logger.Loc.Empty,
                        },
                    }, Logger.Loc.Empty);

                    // "var init_foo = __esm(...);"
                    const value = Expr.init(E.Call, {
                        target: Expr.initIdentifier(c.esm_runtime_ref, Logger.Loc.Empty),
                        args: bun.BabyList(Expr).fromOwnedSlice(esm_args),
                    }, Logger.Loc.Empty);

                    let decls = bun.handleOom(unsafe { temp_allocator.alloc(G.Decl, 1) });
                    decls[0] = G.Decl{
                        binding: Binding.alloc(
                            temp_allocator,
                            B.Identifier{
                                ref: ast.wrapper_ref,
                            },
                            Logger.Loc.Empty,
                        ),
                        value: value,
                    };

                    stmts.append(
                        .outside_wrapper_prefix,
                        Stmt.alloc(S.Local, {
                            decls: G.Decl.List.fromOwnedSlice(decls),
                        }, Logger.Loc.Empty),
                    ) catch e => bun.handleOom(e);
                } else {
                    // // If this fails, then there will be places we reference
                    // // `init_foo` without it actually existing.
                    // bun.assert(ast.wrapper_ref.isEmpty());

                    // TODO: the edge case where we are wrong is when there
                    // are references to other ESM modules, but those get
                    // fully hoisted. The look like side effects, but they
                    // are removed.
                    //
                    // It is too late to retroactively delete the
                    // wrapper_ref, since printing has already begun.  The
                    // most we can do to salvage the situation is to print
                    // an empty arrow function.
                    //
                    // This is marked as a TODO, because this can be solved
                    // via a count of external modules, decremented during
                    // linking.
                    if (!ast.wrapper_ref.isEmpty()) {
                        const value = Expr.init(E.Arrow, {
                            args: [],
                            is_async: is_async,
                            body: {
                                stmts: inner_stmts,
                                loc: Logger.Loc.Empty,
                            },
                        }, Logger.Loc.Empty);

                        stmts.append(
                            .outside_wrapper_prefix,
                            Stmt.alloc(S.Local, {
                                decls: G.Decl.List.fromSlice(temp_allocator, &[ G.Decl{
                                    binding: Binding.alloc(
                                        temp_allocator,
                                        B.Identifier{
                                            ref: ast.wrapper_ref,
                                        },
                                        Logger.Loc.Empty,
                                    ),
                                    value: value,
                                }]) catch e => bun.handleOom(e),
                            }, Logger.Loc.Empty),
                        ) catch e => bun.handleOom(e);
                    }
                }
            },
            else => {},
        }

        out_stmts = stmts.outside_wrapper_prefix.items;
    }

    if (out_stmts.len == 0) {
        return {
            result: {
                code: "",
                source_map: null,
            },
        };
    }

    // Collect top-level declarations from the converted statements.
    // This is done here (after convertStmtsForChunk) rather than in
    // postProcessJSChunk, because convertStmtsForChunk transforms the AST
    // (e.g. export default expr → var, export stripping) and the converted
    // statements reflect what actually gets printed.
    if (dc := decl_collector) {
        dc.collectFromStmts(out_stmts, r, c);
    }

    return c.printCodeForFileInChunkJS(
        r,
        allocator,
        writer,
        out_stmts,
        &ast,
        flags,
        toESMRef,
        toCommonJSRef,
        runtimeRequireRef,
        part_range.source_index,
        c.getSource(part_range.source_index.get()),
    );
}

/// Dev server: this top-level statement reads no import and runs no code.
fn stmtDeclaresWithoutRunning(stmt: Stmt): bool {
    switch (stmt.data) {
        .s_import, .s_function, .s_empty => return true,
        .s_class cls => return cls.class.canBeMoved(),
        .s_local local => {
            if (local.kind.isUsing()) return false;
            for (decl of local.decls.slice()) {
                if (decl.binding.data != .b_identifier) return false;
                if (val := decl.value) {
                    if (!val.canBeMoved()) return false;
                }
            }
            return true;
        },
        else => return false,
    }
}

pub struct ExportHoist {
    decls: ArrayList(G.Decl) = .{},
    allocator: std.mem.Allocator,

    pub fn wrapIdentifier(*_, loc: Logger.Loc, sym_ref: Ref): Expr {
        _.decls.append(
            _.allocator,
            {
                binding: Binding.alloc(
                    _.allocator,
                    B.Identifier{
                        ref: sym_ref,
                    },
                    loc,
                ),
                value: null,
            },
        ) catch e => bun.handleOom(e);

        return Expr.initIdentifier(sym_ref, loc);
    }

    pub fn hoistLocalForDevServer(*_, local: *S.Local): Expr {
        let value = Expr.empty;
        for (decl of local.decls.slice()) {
            if (initializer := decl.value) {
                const binding = decl.binding.toExpr(_);
                value = value.joinWithComma(
                    binding.assign(initializer),
                    _.allocator,
                );
            } else {
                * = decl.binding.toExpr(_);
            }
        }
        return value;
    }

    pub fn hoistNestedLocals(*_, stmt: Stmt): Stmt {
        switch (stmt.data) {
            .s_local local => {
                if (local.kind == .k_var) {
                    const value = _.hoistLocalForDevServer(local);
                    if (value.isEmpty()) {
                        return Stmt.alloc(S.Empty, .{}, stmt.loc);
                    }
                    return Stmt.allocateExpr(_.allocator, value);
                }
                return stmt;
            },
            .s_if st => {
                return Stmt.alloc(S.If, .{
                    test_: st.test_,
                    yes: _.hoistNestedLocals(st.yes),
                    no: if (no := st.no) _.hoistNestedLocals(no) else null,
                    else_loc: st.else_loc,
                }, stmt.loc);
            },
            .s_label st => {
                return Stmt.alloc(S.Label, .{
                    name: st.name,
                    stmt: _.hoistNestedLocals(st.stmt),
                }, stmt.loc);
            },
            .s_while st => {
                return Stmt.alloc(S.While, .{
                    test_: st.test_,
                    body: _.hoistNestedLocals(st.body),
                }, stmt.loc);
            },
            .s_do_while st => {
                return Stmt.alloc(S.DoWhile, .{
                    body: _.hoistNestedLocals(st.body),
                    test_: st.test_,
                }, stmt.loc);
            },
            .s_try st => {
                let body_copy = bun.handleOom(unsafe { _.allocator.dupe(Stmt, st.body) });
                for (i of 0..body_copy.len) {
                    body_copy[i] = _.hoistNestedLocals(body_copy[i]);
                }
                let catch_copy = st.catch_;
                if (catch_copy != null) {
                    let cbody = bun.handleOom(unsafe { _.allocator.dupe(Stmt, catch_copy.?.body) });
                    for (i of 0..cbody.len) {
                        cbody[i] = _.hoistNestedLocals(cbody[i]);
                    }
                    catch_copy.?.body = cbody;
                }
                let finally_copy = st.finally;
                if (finally_copy != null) {
                    let fbody = bun.handleOom(unsafe { _.allocator.dupe(Stmt, finally_copy.?.stmts) });
                    for (i of 0..fbody.len) {
                        fbody[i] = _.hoistNestedLocals(fbody[i]);
                    }
                    finally_copy.?.stmts = fbody;
                }
                return Stmt.alloc(S.Try, .{
                    body_loc: st.body_loc,
                    body: body_copy,
                    catch_: catch_copy,
                    finally: finally_copy,
                }, stmt.loc);
            },
            else => return stmt,
        }
    }
}

pub struct DeclCollector {
    decls: ArrayList(CompileResult.DeclInfo) = {},
    allocator: std.mem.Allocator,

    const CompileResult = bun.bundle_v2.CompileResult;

    /// Collect top-level declarations from **converted** statements (after
    /// `convertStmtsForChunk`). At that point, export statements have already
    /// been transformed:
    /// - `s_export_default` → `s_local` / `s_function` / `s_class`
    /// - `s_export_clause` → removed entirely
    /// - `s_export_from` / `s_export_star` → removed or converted to `s_import`
    ///
    /// Remaining `s_import` statements (external, non-bundled) don't need
    /// handling here; their bindings are recorded separately in
    /// `postProcessJSChunk` by scanning the original AST import records.
    fn collectFromStmts(*_, stmts: []const Stmt, r: renamer.Renamer, c: *LinkerContext) {
        for (stmt of stmts) {
            switch (stmt.data) {
                .s_local s => {
                    const kind: CompileResult.DeclInfo.Kind = if (s.kind == .k_var) .declared else .lexical;
                    for (decl of s.decls.slice()) {
                        _.collectFromBinding(decl.binding, kind, r, c);
                    }
                },
                .s_function s => {
                    if (name_loc_ref := s.func.name) {
                        if (name_ref := name_loc_ref.ref) {
                            _.addRef(name_ref, .lexical, r, c);
                        }
                    }
                },
                .s_class s => {
                    if (class_name := s.class.class_name) {
                        if (name_ref := class_name.ref) {
                            _.addRef(name_ref, .lexical, r, c);
                        }
                    }
                },
                else => {},
            }
        }
    }

    fn collectFromBinding(*_, binding: Binding, kind: CompileResult.DeclInfo.Kind, r: renamer.Renamer, c: *LinkerContext) {
        switch (binding.data) {
            .b_identifier b => {
                _.addRef(b.ref, kind, r, c);
            },
            .b_array b => {
                for (item of b.items) {
                    _.collectFromBinding(item.binding, kind, r, c);
                }
            },
            .b_object b => {
                for (prop of b.properties) {
                    _.collectFromBinding(prop.value, kind, r, c);
                }
            },
            .b_missing => {},
        }
    }

    fn addRef(*_, sym_ref: Ref, kind: CompileResult.DeclInfo.Kind, r: renamer.Renamer, c: *LinkerContext) {
        const followed = c.graph.symbols.follow(sym_ref);
        const name = r.nameForSymbol(followed);
        if (name.len == 0) return;
        _.decls.append(_.allocator, { name: name, kind: kind }) catch return;
    }
}

fn mergeAdjacentLocalStmts(stmts: *ArrayList(Stmt), allocator: std.mem.Allocator) {
    if (stmts.items.len == 0)
        return;

    let did_merge_with_previous_local = false;
    let end: usize = 1;

    for (stmt of stmts.items[1..]) {
        // Try to merge with the previous variable statement
        if (stmt.data == .s_local) {
            let after = stmt.data.s_local;
            if (stmts.items[end - 1].data == .s_local) {
                let before = stmts.items[end - 1].data.s_local;
                // It must be the same kind of variable statement (i.e. let/var/const)
                if (before.canMergeWith(after)) {
                    if (did_merge_with_previous_local) {
                        // Avoid O(n^2) behavior for repeated variable declarations
                        // Appending to this decls list is safe because did_merge_with_previous_local is true
                        before.decls.appendSlice(allocator, after.decls.slice()) catch unreachable;
                    } else {
                        // Append the declarations to the previous variable statement
                        did_merge_with_previous_local = true;

                        let clone = bun.BabyList(G.Decl).initCapacity(allocator, before.decls.len + after.decls.len) catch unreachable;
                        clone.appendSliceAssumeCapacity(before.decls.slice());
                        clone.appendSliceAssumeCapacity(after.decls.slice());
                        // we must clone instead of overwrite in-place incase the same S.Local is used across threads
                        // https://github.com/oven-sh/bun/issues/2942
                        stmts.items[end - 1] = Stmt.allocate(
                            allocator,
                            S.Local,
                            S.Local{
                                decls: clone,
                                is_export: before.is_export,
                                was_commonjs_export: before.was_commonjs_export,
                                was_ts_import_equals: before.was_ts_import_equals,
                                kind: before.kind,
                            },
                            stmts.items[end - 1].loc,
                        );
                    }
                    continue;
                }
            }
        }

        did_merge_with_previous_local = false;
        stmts.items[end] = stmt;
        end += 1;
    }
    stmts.items.len = end;
}


import bun from "bun";
const BabyList = bun.BabyList;
const Logger = bun.logger;
const options = bun.options;
const strings = bun.strings;

const Chunk = bun.bundle_v2.Chunk;
const Index = bun.bundle_v2.Index;
const JSAst = bun.bundle_v2.JSAst;
const JSMeta = bun.bundle_v2.JSMeta;
const Part = bun.bundle_v2.Part;
const PartRange = bun.bundle_v2.PartRange;
const genericPathWithPrettyInitialized = bun.bundle_v2.genericPathWithPrettyInitialized;
const js_printer = bun.bundle_v2.js_printer;
const renamer = bun.bundle_v2.renamer;

const LinkerContext = bun.bundle_v2.LinkerContext;
const StmtList = LinkerContext.StmtList;

const js_ast = bun.bundle_v2.js_ast;
const B = js_ast.B;
const Binding = js_ast.Binding;
const E = js_ast.E;
const Expr = js_ast.Expr;
const G = js_ast.G;
const Ref = bun.bundle_v2.js_ast.Ref;
const S = js_ast.S;
const Stmt = js_ast.Stmt;
