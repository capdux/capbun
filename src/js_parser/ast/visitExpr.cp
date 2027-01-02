pub fn VisitExpr(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);
        const allow_macros = P.allow_macros;
        const BinaryExpressionVisitor = P.BinaryExpressionVisitor;
        const jsx_transform_type = P.jsx_transform_type;
        const only_scan_imports_and_do_not_visit = P.only_scan_imports_and_do_not_visit;

        // public for JSNode.JSXWriter usage
        static fn visitExpr(p: *P, expr: Expr): Expr {
            if (only_scan_imports_and_do_not_visit) {
                @compileError("only_scan_imports_and_do_not_visit must not run this.");
            }

            // hopefully this gets tailed
            return p.visitExprInOut(expr, {});
        }

        static fn visitExprInOut(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            if (expr_in.assign_target != .none && !p.isValidAssignmentTarget(expr)) {
                p.log.addError(p.source, expr.loc, "Invalid assignment target") catch unreachable;
            }

            switch (std.meta.activeTag(expr.data)) {
                inline else => |tag| {
                    const tag_name = @tagName(tag);
                    if (comptime @hasDecl(visitors, tag_name)) {
                        return @field(visitors, tag_name)(p, expr, expr_in);
                    }
                    return expr;
                },
            }
        }

        const visitors = VisitExprVisitors(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);
    };
}

fn VisitExprVisitors(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);
        const allow_macros = P.allow_macros;
        const BinaryExpressionVisitor = P.BinaryExpressionVisitor;
        const jsx_transform_type = P.jsx_transform_type;
        const only_scan_imports_and_do_not_visit = P.only_scan_imports_and_do_not_visit;
        static fn e_new_target(unused_p: *P, expr: Expr, unused_in: ExprIn): Expr {
            // this error is not necessary and it is causing breakages
            // if (!p.fn_only_data_visit.is_new_target_allowed) {
            //     p.log.addRangeError(p.source, target.range, "Cannot use \"new.target\" here") catch unreachable;
            // }
            return expr;
        }
        static fn e_string(unused_p: *P, expr: Expr, unused_in: ExprIn): Expr {
            // If you're using this, you're probably not using 0-prefixed legacy octal notation
            // if e.LegacyOctalLoc.Start > 0 {
            return expr;
        }
        static fn e_number(unused_p: *P, expr: Expr, unused_in: ExprIn): Expr {
            // idc about legacy octal loc
            return expr;
        }
        static fn e_this(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            if (exp := p.valueForThis(expr.loc)) {
                return exp;
            }

            //                 // Capture "this" inside arrow functions that will be lowered into normal
            // // function expressions for older language environments
            // if p.fnOrArrowDataVisit.isArrow && p.options.unsupportedJSFeatures.Has(compat.Arrow) && p.fnOnlyDataVisit.isThisNested {
            //     return js_ast.Expr{Loc: expr.Loc, Data: &js_ast.EIdentifier{Ref: p.captureThis()}}, exprOut{}
            // }
            return expr;
        }
        static fn markUnboundGlobalUsed(p: *P, sym_ref: Ref, loc: logger.Loc) {
            if (!p.options.features.inject_jest_globals) return;
            if (!sym_ref.isValid()) return;
            const sym = p.symbols.items[sym_ref.innerIndex()];
            if (sym.kind != .unbound) return;
            const hash = Scope.getMemberHash(sym.original_name);
            const hashed = bun.StringHashMapContext.Prehashed{
                value: hash,
                input: sym.original_name,
            };
            if (member := p.module_scope.members.getPtrAdapted(sym.original_name, hashed)) {
                if (member.ref.eql(sym_ref) && member.loc.isEmpty()) {
                    member.loc = if (!loc.isEmpty()) loc else logger.Loc{ start: 0 };
                }
            }
        }

        static fn markDefineResultUsed(p: *P, val: Expr, loc: logger.Loc): Expr {
            if (val.data == .e_identifier) {
                markUnboundGlobalUsed(p, val.data.e_identifier.ref, loc);
            }
            return val;
        }

        static fn e_import_meta(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            // TODO: delete import.meta might not work
            const is_delete_target = p.delete_target == .e_import_meta;

            if (meta_defines := p.define.dots.get("meta")) {
                for (define of meta_defines) {
                    // TODO: clean up how we do define matches
                    if (p.isDotDefineMatch(expr, define.parts)) {
                        // Substitute user-specified defines
                        return markDefineResultUsed(p, p.valueForDefine(expr.loc, expr_in.assign_target, is_delete_target, &define.data), expr.loc);
                    }
                }
            }

            return expr;
        }
        static fn e_spread(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const exp = expr.data.e_spread;
            exp.value = p.visitExpr(exp.value);
            return expr;
        }
        static fn e_identifier(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            if (p.is_revisit_for_substitution) {
                return expr;
            }
            let e_ = expr.data.e_identifier;
            const is_delete_target = std.meta.activeTag(p.delete_target) == .e_identifier && e_.ref.eql(p.delete_target.e_identifier.ref);

            const name = p.loadNameFromRef(e_.ref);
            if (p.isStrictMode() && js_lexer.StrictModeReservedWords.has(name)) {
                p.markStrictModeFeature(.reserved_word, js_lexer.rangeOfIdentifier(p.source, expr.loc), name) catch unreachable;
            }

            const result = p.findSymbol(expr.loc, name) catch unreachable;

            e_.must_keep_due_to_with_stmt = result.is_inside_with_scope;
            e_.ref = result.ref;

            // Handle assigning to a constant
            if (expr_in.assign_target != .none) {
                if (p.symbols.items[result.ref.innerIndex()].kind == .constant) { // TODO: silence this for runtime transpiler
                    const r = js_lexer.rangeOfIdentifier(p.source, expr.loc);
                    let notes = p.allocator.alloc(logger.Data, 1) catch unreachable;
                    notes[0] = logger.Data{
                        text: std.fmt.allocPrint(p.allocator, "The symbol \"{s}\" was declared a constant here:", .{name}) catch unreachable,
                        location: logger.Location.initOrNull(p.source, js_lexer.rangeOfIdentifier(p.source, result.declare_loc.?)),
                    };

                    const is_error = p.const_values.contains(result.ref) || p.options.bundle;
                    if (is_error) {
                        p.log.addRangeErrorFmtWithNotes(
                            p.source,
                            r,
                            p.allocator,
                            notes,
                            "Cannot assign to \"{s}\" because it is a constant",
                            .{name},
                        ) catch unreachable;
                    } else {
                        p.log.addRangeErrorFmtWithNotes(
                            p.source,
                            r,
                            p.allocator,
                            notes,
                            "This assignment will throw because \"{s}\" is a constant",
                            .{name},
                        ) catch unreachable;
                    }
                } else if (p.exports_ref.eql(e_.ref)) {
                    // Assigning to `exports` in a CommonJS module must be tracked to undo the
                    // `module.exports` -> `exports` optimization.
                    p.commonjs_module_exports_assigned_deoptimized = true;
                }

                let assign_ref = result.ref;
                while (true) {
                    let sym = &p.symbols.items[assign_ref.innerIndex()];
                    sym.has_been_assigned_to = true;
                    if (sym.link.isNull()) break;
                    assign_ref = sym.link;
                }
            }

            let original_name: string? = null;

            // Substitute user-specified defines for unbound symbols
            if (p.symbols.items[e_.ref.innerIndex()].kind == .unbound && !result.is_inside_with_scope && !is_delete_target) {
                if (def := p.define.forIdentifier(name)) {
                    if (!def.valueless()) {
                        const newvalue = p.valueForDefine(expr.loc, expr_in.assign_target, is_delete_target, def);

                        // Don't substitute an identifier for a non-identifier if this is an
                        // assignment target, since it'll cause a syntax error
                        if (std.meta.activeTag(newvalue.data) == .e_identifier || expr_in.assign_target == .none) {
                            p.ignoreUsage(e_.ref);
                            return markDefineResultUsed(p, newvalue, expr.loc);
                        }

                        original_name = def.original_name();
                    }

                    // Copy the side effect flags over in case this expression is unused
                    if (def.can_be_removed_if_unused()) {
                        e_.can_be_removed_if_unused = true;
                    }
                    if (def.call_can_be_unwrapped_if_unused() == .if_unused && !p.options.ignore_dce_annotations) {
                        e_.call_can_be_unwrapped_if_unused = true;
                    }

                    // If the user passed --drop=console, drop all property accesses to console.
                    if (def.method_call_must_be_replaced_with_undefined() && expr_in.property_access_for_method_call_maybe_should_replace_with_undefined && expr_in.assign_target == .none) {
                        p.method_call_must_be_replaced_with_undefined = true;
                    }
                }

                // Substitute uncalled "require" for the require target
                if (p.require_ref.eql(e_.ref) && !p.isSourceRuntime()) {
                    // mark a reference to __require only if this is not about to be used for a call target
                    if (!(p.call_target == .e_identifier &&
                        expr.data.e_identifier.ref.eql(p.call_target.e_identifier.ref)) &&
                        p.options.features.allow_runtime)
                    {
                        p.recordUsageOfRuntimeRequire();
                    }

                    return p.valueForRequire(expr.loc);
                }
            }

            markUnboundGlobalUsed(p, e_.ref, expr.loc);

            return p.handleIdentifier(expr.loc, e_, original_name, IdentifierOpts{
                assign_target: expr_in.assign_target,
                is_delete_target: is_delete_target,
                is_call_target: std.meta.activeTag(p.call_target) == .e_identifier && expr.data.e_identifier.ref.eql(p.call_target.e_identifier.ref),
                was_originally_identifier: true,
                is_property_access_target: expr_in.is_property_access_target,
            });
        }
        static fn e_jsx_element(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_jsx_element;
            switch (comptime jsx_transform_type) {
                .react => {
                    const tag: Expr = tagger: {
                        if (_tag := e_.tag) {
                            break :tagger p.visitExpr(_tag);
                        } else {
                            if (p.options.jsx.runtime == .classic) {
                                break :tagger p.jsxStringsToMemberExpression(expr.loc, p.options.jsx.fragment) catch unreachable;
                            }

                            break :tagger p.jsxImport(.Fragment, expr.loc);
                        }
                    };

                    const all_props: []G.Property = e_.properties.slice();
                    for (*property of all_props) {
                        if (property.kind != .spread) {
                            property.key = p.visitExpr(property.key.?);
                        }

                        if (property.value != null) {
                            property.value = p.visitExpr(property.value.?);
                        }

                        if (property.initializer != null) {
                            property.initializer = p.visitExpr(property.initializer.?);
                        }
                    }

                    const runtime = if (p.options.jsx.runtime == .automatic) options.JSX.Runtime.automatic else options.JSX.Runtime.classic;
                    const is_key_after_spread = e_.flags.contains(.is_key_after_spread);
                    const children_count = e_.children.len;

                    // TODO: maybe we should split these into two different AST Nodes
                    // That would reduce the amount of allocations a little
                    if (runtime == .classic || is_key_after_spread) {
                        // Arguments to createElement()
                        let args = bun.BabyList(Expr).initCapacity(
                            p.allocator,
                            2 + children_count,
                        ) catch e => bun.handleOom(e);
                        args.appendAssumeCapacity(tag);

                        const num_props = e_.properties.len;
                        if (num_props > 0) {
                            const props = p.allocator.alloc(G.Property, num_props) catch unreachable;
                            bun.copy(G.Property, props, e_.properties.slice());
                            args.appendAssumeCapacity(p.newExpr(
                                E.Object{ properties: G.Property.List.fromOwnedSlice(props) },
                                expr.loc,
                            ));
                        } else {
                            args.appendAssumeCapacity(p.newExpr(E.Null{}, expr.loc));
                        }

                        const children_elements = e_.children.slice()[0..children_count];
                        for (child of children_elements) {
                            const arg = p.visitExpr(child);
                            if (arg.data != .e_missing) {
                                args.appendAssumeCapacity(arg);
                            }
                        }

                        const target = p.jsxStringsToMemberExpression(expr.loc, p.options.jsx.factory) catch unreachable;

                        // Call createElement()
                        return p.newExpr(E.Call{
                            target: if (runtime == .classic) target else p.jsxImport(.createElement, expr.loc),
                            args: args,
                            // Enable tree shaking
                            can_be_unwrapped_if_unused: if (!p.options.ignore_dce_annotations && !p.options.jsx.side_effects) .if_unused else .never,
                            close_paren_loc: e_.close_tag_loc,
                        }, expr.loc);
                    }
                    // function jsxDEV(type, config, maybeKey, source, self) {
                    else if (runtime == .automatic) {
                        // --- These must be done in all cases --
                        const allocator = p.allocator;
                        let props = &e_.properties;

                        const maybe_key_value: ExprNodeIndex? =
                            if (e_.key_prop_index > -1) props.orderedRemove(@as(usize, @intCast(e_.key_prop_index))).value else null;

                        // arguments needs to be like
                        // {
                        //    ...props,
                        //    children: [el1, el2]
                        // }

                        {
                            let last_child: u32 = 0;
                            const children = e_.children.slice()[0..children_count];
                            for (child of children) {
                                e_.children.ptr[last_child] = p.visitExpr(child);
                                // if tree-shaking removes the element, we must also remove it here.
                                last_child += @as(u32, i32(@intFromBool(e_.children.ptr[last_child].data != .e_missing)));
                            }
                            e_.children.len = last_child;
                        }

                        const children_key = Expr{ data: jsxChildrenKeyData, loc: expr.loc };

                        // Optimization: if the only non-child prop is a spread object
                        // we can just pass the object as the first argument
                        // this goes as deep as there are spreads
                        // <div {{...{...{...{...foo}}}}} />
                        // ->
                        // <div {{...foo}} />
                        // jsx("div", {...foo})
                        let spread_cloned = false;
                        let props_list: G.Property.List = .{};
                        while (props.len == 1 && props.at(0).kind == .spread && props.at(0).value.?.data == .e_object) {
                            props = &props.at(0).value.?.data.e_object.properties;
                            spread_cloned = true;
                        }

                        // Typescript defines static jsx as children.len > 1 or single spread
                        // https://github.com/microsoft/TypeScript/blob/d4fbc9b57d9aa7d02faac9b1e9bb7b37c687f6e9/src/compiler/transformers/jsx.ts#L340
                        const is_static_jsx = e_.children.len > 1 || (e_.children.len == 1 && e_.children.ptr[0].data == .e_spread);

                        if (spread_cloned) {
                            const extra: usize = if (is_static_jsx || e_.children.len == 1) 1 else 0;
                            const buf = allocator.alloc(G.Property, props.len + extra) catch e => bun.handleOom(e);
                            bun.copy(G.Property, buf[0..props.len], props.slice());
                            props_list = G.Property.List.fromOwnedSlice(buf[0..props.len]);
                            props_list.cap = @as(u32, @truncate(buf.len));
                            props = &props_list;
                        }

                        if (is_static_jsx) {
                            props.append(allocator, G.Property{
                                key: children_key,
                                value: p.newExpr(E.Array{
                                    items: e_.children,
                                    is_single_line: e_.children.len < 2,
                                }, e_.close_tag_loc),
                            }) catch e => bun.handleOom(e);
                        } else if (e_.children.len == 1) {
                            props.append(allocator, G.Property{
                                key: children_key,
                                value: e_.children.ptr[0],
                            }) catch e => bun.handleOom(e);
                        }

                        // Either:
                        // jsxDEV(type, arguments, key, isStaticChildren, source, self)
                        // jsx(type, arguments, key)
                        const args = p.allocator.alloc(Expr, if (p.options.jsx.development) @as(usize, 6) else @as(usize, 2) + @as(usize, @intFromBool(maybe_key_value != null))) catch unreachable;
                        args[0] = tag;

                        args[1] = p.newExpr(E.Object{
                            properties: props.*,
                        }, expr.loc);

                        if (key := maybe_key_value) {
                            args[2] = key;
                        } else if (p.options.jsx.development) {
                            // if (maybeKey !== undefined)
                            const undef: E.Undefined = {};
                            args[2] = Expr{
                                loc: expr.loc,
                                data: {
                                    e_undefined: undef,
                                },
                            };
                        }

                        if (p.options.jsx.development) {
                            // is the return type of the first child an array?
                            // It's dynamic
                            // Else, it's static
                            args[3] = Expr{
                                loc: expr.loc,
                                data: {
                                    e_boolean: {
                                        value: is_static_jsx,
                                    },
                                },
                            };

                            args[4] = p.newExpr(E.Undefined{}, expr.loc);
                            args[5] = Expr{ data: Prefill.Data.This, loc: expr.loc };
                        }

                        return p.newExpr(E.Call{
                            target: p.jsxImportAutomatic(expr.loc, is_static_jsx),
                            args: ExprNodeList.fromOwnedSlice(args),
                            // Enable tree shaking
                            can_be_unwrapped_if_unused: if (!p.options.ignore_dce_annotations && !p.options.jsx.side_effects) .if_unused else .never,
                            was_jsx_element: true,
                            close_paren_loc: e_.close_tag_loc,
                        }, expr.loc);
                    } else {
                        unreachable;
                    }
                },
                else => unreachable,
            }
            return expr;
        }
        static fn e_template(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_template;
            if (tag := e_.tag) {
                e_.tag = p.visitExpr(tag);
            }

            // Visit the interpolation values before the macro dispatch below: its
            // early-return paths (dead code, macros disabled, node_modules, macro
            // failure) replace the whole expression without visiting the parts,
            // which would leave the scopes recorded during the parse pass for any
            // arrows/functions inside them unconsumed and trip "Scope mismatch
            // while visiting" on the next scope push. Mirrors e_call, which visits
            // its arguments before macro handling.
            for (*part of e_.parts) {
                part.value = p.visitExpr(part.value);
            }

            if (tag := e_.tag) {
                if (comptime allow_macros) {
                    const sym_ref = switch (tag.data) {
                        .e_import_identifier => |ident| ident.ref,
                        .e_dot => |dot| if (dot.target.data == .e_identifier) dot.target.data.e_identifier.ref else null,
                        else => null,
                    };

                    if (sym_ref != null && !p.options.features.is_macro_runtime) {
                        if (macro_ref_data := p.@"macro".refs.get(sym_ref.?)) {
                            p.ignoreUsage(sym_ref.?);
                            if (p.is_control_flow_dead) {
                                return p.newExpr(E.Undefined{}, tag.loc);
                            }

                            // this ordering incase someone wants to use a macro in a node_module conditionally
                            if (p.options.features.no_macros) {
                                p.log.addError(p.source, tag.loc, "Macros are disabled") catch unreachable;
                                return p.newExpr(E.Undefined{}, tag.loc);
                            }

                            if (p.source.path.isNodeModule()) {
                                p.log.addError(p.source, expr.loc, "For security reasons, macros cannot be run from node_modules.") catch unreachable;
                                return p.newExpr(E.Undefined{}, expr.loc);
                            }

                            p.log.addError(p.source, expr.loc, "template literal macro invocations are not supported") catch unreachable;
                            return p.newExpr(E.Undefined{}, expr.loc);
                        }
                    }
                }
            }

            if (call := callTagWithRawStrings(p, expr)) {
                return call;
            }

            // When mangling, inline string values into the template literal. Note that
            // it may no longer be a template literal after this point (it may turn into
            // a plain string literal instead).
            if (p.should_fold_typescript_constant_expressions || p.options.features.inlining) {
                return e_.fold(p.allocator, expr.loc);
            }
            return expr;
        }
        static fn hasClosingScriptTag(raw: []const u8): bool {
            let remaining = raw;
            while (idx := strings.indexOf(remaining, "</")) {
                remaining = remaining[idx + 2 ..];
                if (remaining.len >= 6 && strings.eqlCaseInsensitiveASCIIIgnoreLength(remaining[0..6], "script")) {
                    return true;
                }
            }
            return false;
        }
        static fn escapeClosingScriptTag(allocator: std.mem.Allocator, raw: []const u8): []const u8 {
            let count: usize = 0;
            let remaining = raw;
            while (idx := strings.indexOf(remaining, "</")) {
                remaining = remaining[idx + 2 ..];
                if (remaining.len >= 6 && strings.eqlCaseInsensitiveASCIIIgnoreLength(remaining[0..6], "script")) {
                    count += 1;
                    remaining = remaining[6..];
                }
            }
            if (count == 0) return raw;
            let out = bun.handleOom(allocator.alloc(u8, raw.len + count));
            let dst: usize = 0;
            remaining = raw;
            while (idx := strings.indexOf(remaining, "</")) {
                @memcpy(out[dst..][0..idx], remaining[0..idx]);
                dst += idx;
                remaining = remaining[idx + 2 ..];
                if (remaining.len >= 6 && strings.eqlCaseInsensitiveASCIIIgnoreLength(remaining[0..6], "script")) {
                    out[dst] = '<';
                    out[dst + 1] = '\\';
                    out[dst + 2] = '/';
                    dst += 3;
                    @memcpy(out[dst..][0..6], remaining[0..6]);
                    dst += 6;
                    remaining = remaining[6..];
                } else {
                    out[dst] = '<';
                    out[dst + 1] = '/';
                    dst += 2;
                }
            }
            @memcpy(out[dst..][0..remaining.len], remaining);
            return out;
        }
        static fn callTagWithRawStrings(p: *P, expr: Expr): Expr? {
            const ascii_only = p.options.features.ascii_only;
            const inline_script = p.options.features.inline_script;
            if ((!ascii_only && !inline_script) || !p.options.features.allow_runtime) return null;
            const e_ = expr.data.e_template;
            const tag = e_.tag ?? return null;
            const head_raw = e_.head.raw;
            let is_escaped = (ascii_only && !strings.isAllASCII(head_raw)) || (inline_script && hasClosingScriptTag(head_raw));
            if (!is_escaped) {
                for (part of e_.parts) {
                    const tail_raw = part.tail.raw;
                    if ((ascii_only && !strings.isAllASCII(tail_raw)) || (inline_script && hasClosingScriptTag(tail_raw))) {
                        is_escaped = true;
                        break;
                    }
                }
            }
            if (!is_escaped) return null;

            if (inline_script) {
                e_.head = { raw: escapeClosingScriptTag(p.allocator, head_raw) };
            }

            const count = e_.parts.len + 1;
            let raw = bun.handleOom(p.allocator.alloc(Expr, count));
            let args = bun.handleOom(p.allocator.alloc(Expr, count));
            raw[0] = p.newExpr(E.String.init(head_raw), expr.loc);
            args[0] = expr;
            let idx: usize = 0;
            while (idx < e_.parts.len) : (idx += 1) {
                const part = e_.parts[idx];
                const tail_raw = part.tail.raw;
                raw[idx + 1] = p.newExpr(E.String.init(tail_raw), part.tail_loc);
                if (inline_script) {
                    e_.parts[idx].tail = { raw: escapeClosingScriptTag(p.allocator, tail_raw) };
                }
                args[idx + 1] = part.value;
                e_.parts[idx].value = p.newExpr(E.Number{ value: 0.0 }, part.value.loc);
            }
            let raw_args = bun.handleOom(p.allocator.alloc(Expr, 1));
            raw_args[0] = p.newExpr(E.Array{ items: ExprNodeList.fromOwnedSlice(raw) }, expr.loc);
            e_.tag = p.callRuntime(expr.loc, "__rawTemplate", raw_args);
            return p.newExpr(E.Call{
                target: tag,
                args: ExprNodeList.fromOwnedSlice(args),
            }, expr.loc);
        }
        static fn e_binary(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_binary;

            // The handling of binary expressions is convoluted because we're using
            // iteration on the heap instead of recursion on the call stack to avoid
            // stack overflow for deeply-nested ASTs.
            let v = BinaryExpressionVisitor{
                e: e_,
                loc: expr.loc,
                @"in": expr_in,
                left_in: ExprIn{},
            };

            // Everything uses a single stack to reduce allocation overhead. This stack
            // should almost always be very small, and almost all visits should reuse
            // existing memory without allocating anything.
            const stack_bottom = p.binary_expression_stack.items.len;

            let current = Expr{ data: { e_binary: e_ }, loc: v.loc };

            // Iterate down into the AST along the left node of the binary operation.
            // Continue iterating until we encounter something that's not a binary node.

            while (true) {
                if (out := v.checkAndPrepare(p)) {
                    current = out;
                    break;
                }

                // Grab the arguments to our nested "visitExprInOut" call for the left
                // node. We only care about deeply-nested left nodes because most binary
                // operators in JavaScript are left-associative and the problematic edge
                // cases we're trying to avoid crashing on have lots of left-associative
                // binary operators chained together without parentheses (e.g. "1+2+...").
                const left = v.e.left;
                const left_in = v.left_in;

                const left_binary: (*E.Binary)? = if (left.data == .e_binary) left.data.e_binary else null;

                // Stop iterating if iteration doesn't apply to the left node. This checks
                // the assignment target because "visitExprInOut" has additional behavior
                // in that case that we don't want to miss (before the top-level "switch"
                // statement).
                if (left_binary == null || left_in.assign_target != .none) {
                    v.e.left = p.visitExprInOut(left, left_in);
                    current = v.visitRightAndFinish(p);
                    break;
                }

                // Note that we only append to the stack (and therefore allocate memory
                // on the heap) when there are nested binary expressions. A single binary
                // expression doesn't add anything to the stack.
                bun.handleOom(p.binary_expression_stack.append(v));
                v = BinaryExpressionVisitor{
                    e: left_binary.?,
                    loc: left.loc,
                    @"in": left_in,
                    left_in: {},
                };
            }

            // Process all binary operations from the deepest-visited node back toward
            // our original top-level binary operation.
            while (p.binary_expression_stack.items.len > stack_bottom) {
                v = p.binary_expression_stack.pop().?;
                v.e.left = current;
                current = v.visitRightAndFinish(p);
            }

            return current;
        }
        static fn e_index(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_index;
            const is_call_target = p.call_target == .e_index && expr.data.e_index == p.call_target.e_index;
            const is_template_tag = p.template_tag == .e_index && expr.data.e_index == p.template_tag.e_index;
            const is_delete_target = p.delete_target == .e_index && expr.data.e_index == p.delete_target.e_index;

            // "a['b']" => "a.b"
            if (p.options.features.minify_syntax &&
                e_.index.data == .e_string &&
                e_.index.data.e_string.isUTF8() &&
                e_.index.data.e_string.isIdentifier(p.allocator))
            {
                const dot = p.newExpr(
                    E.Dot{
                        name: e_.index.data.e_string.slice(p.allocator),
                        name_loc: e_.index.loc,
                        target: e_.target,
                        optional_chain: e_.optional_chain,
                    },
                    expr.loc,
                );

                if (is_call_target) {
                    p.call_target = dot.data;
                }

                if (is_template_tag) {
                    p.template_tag = dot.data;
                }

                if (is_delete_target) {
                    p.delete_target = dot.data;
                }

                return p.visitExprInOut(dot, expr_in);
            }

            const is_string_index = e_.index.data == .e_string;
            const is_static_index = is_string_index && e_.index.data.e_string.isUTF8();
            if (is_static_index) {
                const idx_name = e_.index.data.e_string.slice(p.allocator);
                if (parts := p.define.dots.get(idx_name)) {
                    for (*define of parts) {
                        if (p.isDotDefineMatchTop(expr, define.parts)) {
                            if (expr_in.assign_target == .none) {
                                if (!define.data.valueless()) {
                                    return markDefineResultUsed(p, p.valueForDefine(expr.loc, expr_in.assign_target, is_delete_target, &define.data), expr.loc);
                                }
                                if (define.data.method_call_must_be_replaced_with_undefined() && expr_in.property_access_for_method_call_maybe_should_replace_with_undefined) {
                                    p.method_call_must_be_replaced_with_undefined = true;
                                }
                            } else if (!define.data.valueless() && !p.source.path.isNodeModule()) {
                                const val_tag = std.meta.activeTag(define.data.value);
                                if (val_tag != .e_identifier && val_tag != .e_dot && val_tag != .e_import_identifier) {
                                    const joined = std.mem.join(p.allocator, ".", define.parts) catch unreachable;
                                    p.log.addRangeWarningFmt(
                                        p.source,
                                        js_lexer.rangeOfIdentifier(p.source, expr.loc),
                                        p.allocator,
                                        "Suspicious assignment to defined constant \"{s}\"",
                                        .{joined},
                                    ) catch unreachable;
                                }
                            }
                            break;
                        }
                    }
                }
            }
            const is_call_apply_bind = is_call_target && is_static_index &&
                (strings.eqlComptime(e_.index.data.e_string.slice(p.allocator), "call") ||
                    strings.eqlComptime(e_.index.data.e_string.slice(p.allocator), "apply") ||
                    strings.eqlComptime(e_.index.data.e_string.slice(p.allocator), "bind"));
            const saved_call_target = p.call_target;
            if (is_call_apply_bind) {
                p.call_target = e_.target.data;
            }
            defer p.call_target = saved_call_target;

            const target_visited = p.visitExprInOut(e_.target, ExprIn{
                has_chain_parent: e_.optional_chain == .continuation,
                is_property_access_target: !is_delete_target,
                property_access_for_method_call_maybe_should_replace_with_undefined: expr_in.property_access_for_method_call_maybe_should_replace_with_undefined && (is_call_target || is_string_index),
            });
            e_.target = target_visited;

            switch (e_.index.data) {
                .e_private_identifier => |_private| {
                    let priv_id = _private;
                    const name = p.loadNameFromRef(priv_id.ref);
                    const result = p.findSymbol(e_.index.loc, name) catch unreachable;
                    priv_id.ref = result.ref;

                    // Unlike regular identifiers, there are no unbound private identifiers
                    const kind: Symbol.Kind = p.symbols.items[result.ref.innerIndex()].kind;
                    let r: logger.Range = undefined;
                    if (!Symbol.isKindPrivate(kind)) {
                        r = logger.Range{ loc: e_.index.loc, len: @as(i32, i32(name.len)) };
                        p.log.addRangeErrorFmt(p.source, r, p.allocator, "Private name \"{s}\" must be declared in an enclosing class", .{name}) catch unreachable;
                    } else {
                        if (expr_in.assign_target != .none && (kind == .private_method || kind == .private_static_method)) {
                            r = logger.Range{ loc: e_.index.loc, len: @as(i32, i32(name.len)) };
                            p.log.addRangeWarningFmt(p.source, r, p.allocator, "Writing to read-only method \"{s}\" will throw", .{name}) catch unreachable;
                        } else if (expr_in.assign_target != .none && (kind == .private_get || kind == .private_static_get)) {
                            r = logger.Range{ loc: e_.index.loc, len: @as(i32, i32(name.len)) };
                            p.log.addRangeWarningFmt(p.source, r, p.allocator, "Writing to getter-only property \"{s}\" will throw", .{name}) catch unreachable;
                        } else if (expr_in.assign_target != .replace && (kind == .private_set || kind == .private_static_set)) {
                            r = logger.Range{ loc: e_.index.loc, len: @as(i32, i32(name.len)) };
                            p.log.addRangeWarningFmt(p.source, r, p.allocator, "Reading from setter-only property \"{s}\" will throw", .{name}) catch unreachable;
                        }
                    }

                    e_.index = { data: { e_private_identifier: priv_id }, loc: e_.index.loc };
                },
                else => {
                    const index = p.visitExpr(e_.index);
                    e_.index = index;

                    if (p.method_call_must_be_replaced_with_undefined && !is_string_index) {
                        if (parts := p.define.dots.get("asyncIterator")) {
                            for (*define of parts) {
                                if (p.isDotDefineMatchTop(e_.index, define.parts)) {
                                    p.method_call_must_be_replaced_with_undefined = false;
                                    break;
                                }
                            }
                        }
                    }

                    const unwrapped = e_.index.unwrapInlined();
                    if (unwrapped.data == .e_string &&
                        unwrapped.data.e_string.isUTF8())
                    {
                        unwrapped.data.e_string.resolveRopeIfNeeded(p.allocator);
                        // "a['b' + '']" => "a.b"
                        // "enum A { B = 'b' }; a[A.B]" => "a.b"
                        if (p.options.features.minify_syntax &&
                            unwrapped.data.e_string.isIdentifier(p.allocator))
                        {
                            const dot = p.newExpr(
                                E.Dot{
                                    name: unwrapped.data.e_string.slice(p.allocator),
                                    name_loc: unwrapped.loc,
                                    target: e_.target,
                                    optional_chain: e_.optional_chain,
                                },
                                expr.loc,
                            );

                            if (is_call_target) {
                                p.call_target = dot.data;
                            }

                            if (is_template_tag) {
                                p.template_tag = dot.data;
                            }

                            if (is_delete_target) {
                                p.delete_target = dot.data;
                            }

                            // don't call visitExprInOut on `dot` because we've already visited `target` above!
                            return dot;
                        }

                        // Handle property rewrites to ensure things
                        // like .e_import_identifier tracking works
                        // Reminder that this can only be done after
                        // `target` is visited.
                        if (e_.optional_chain == null) {
                            if (rewrite := p.maybeRewritePropertyAccess(
                                expr.loc,
                                e_.target,
                                unwrapped.data.e_string.data,
                                unwrapped.loc,
                                {
                                    is_call_target: is_call_target,
                                    // .is_template_tag = is_template_tag,
                                    is_delete_target: is_delete_target,
                                    assign_target: expr_in.assign_target,
                                    is_property_access_target: expr_in.is_property_access_target,
                                },
                            )) {
                                return rewrite;
                            }
                        }
                    }
                },
            }

            const target = e_.target.unwrapInlined();
            const index = e_.index.unwrapInlined();

            // `[x][0] = v` writes into the temporary, not `x`.
            if (p.options.features.minify_syntax && expr_in.assign_target == .none) {
                if (number := index.data.@"as"(.e_number)) {
                    if (number.value >= 0 &&
                        number.value < @as(f64, @as(comptime_float, std.math.maxInt(usize))) &&
                        @mod(number.value, 1) == 0)
                    {
                        // "foo"[2] -> "o"
                        if (str := target.data.@"as"(.e_string)) {
                            if (str.isUTF8()) {
                                const literal = str.slice(p.allocator);
                                const num: usize = index.data.e_number.toUsize();
                                if (Environment.allow_assert) {
                                    bun.assert(bun.strings.isAllASCII(literal));
                                }
                                if (num < literal.len) {
                                    return p.newExpr(E.String{ data: literal[num .. num + 1] }, expr.loc);
                                }
                            }
                        } else if (array := target.data.@"as"(.e_array)) {
                            const int: usize = @intFromFloat(number.value);
                            // [x][0] -> x
                            // ['a', 'b', 'c'][1] -> 'b'
                            const inlined_opt: Expr? = if (array.items.len == 1 && int == 0)
                                target.data.e_array.items.at(0).*
                            else if (int < array.items.len && p.exprCanBeRemovedIfUnused(&target))
                                target.data.e_array.items.at(int).*
                            else
                                null;
                            if (inlined := inlined_opt) {
                                // ['a', , 'c'][1] -> undefined
                                if (inlined.data == .e_missing) return p.newExpr(E.Undefined{}, inlined.loc);
                                if (inlined.canBeInlinedFromPropertyAccess()) {
                                    // "[obj.m][0]()" => "(0, obj.m)()"
                                    if (is_call_target && inlined.hasValueForThisInCall()) {
                                        return Expr.joinWithComma(
                                            p.newExpr(E.Number{ value: 0 }, expr.loc),
                                            inlined,
                                            p.allocator,
                                        );
                                    }
                                    return inlined;
                                }
                            }
                        }
                    }
                }
            }

            // Create an error for assigning to an import namespace when bundling. Even
            // though this is a run-time error, we make it a compile-time error when
            // bundling because scope hoisting means these will no longer be run-time
            // errors.
            if (p.options.bundle &&
                (expr_in.assign_target != .none || is_delete_target) &&
                std.meta.activeTag(e_.target.data) == .e_identifier &&
                p.symbols.items[e_.target.data.e_identifier.ref.innerIndex()].kind == .@"import")
            {
                const r = js_lexer.rangeOfIdentifier(p.source, e_.target.loc);
                p.log.addRangeErrorFmt(
                    p.source,
                    r,
                    p.allocator,
                    "Cannot assign to property on import \"{s}\"",
                    .{p.symbols.items[e_.target.data.e_identifier.ref.innerIndex()].original_name},
                ) catch unreachable;
            }

            return p.newExpr(e_, expr.loc);
        }
        static fn e_unary(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_unary;
            switch (e_.op) {
                .un_typeof => {
                    const id_before = e_.value.data == .e_identifier;
                    e_.value = p.visitExprInOut(e_.value, ExprIn{ assign_target: e_.op.unaryAssignTarget() });
                    const id_after = e_.value.data == .e_identifier;

                    // The expression "typeof (0, x)" must not become "typeof x" if "x"
                    // is unbound because that could suppress a ReferenceError from "x"
                    if (!id_before && id_after && p.symbols.items[e_.value.data.e_identifier.ref.innerIndex()].kind == .unbound) {
                        e_.value = Expr.joinWithComma(
                            Expr{ loc: e_.value.loc, data: Prefill.Data.Zero },
                            e_.value,
                            p.allocator,
                        );
                    }

                    if (e_.value.data == .e_require_call_target) {
                        p.ignoreUsageOfRuntimeRequire();
                        return p.newExpr(E.String{ data: "function" }, expr.loc);
                    }

                    if (typeof := SideEffects.typeof(e_.value.data)) {
                        return p.newExpr(E.String{ data: typeof }, expr.loc);
                    }
                },
                .un_delete => {
                    const was_identifier = e_.value.data == .e_identifier;
                    const old_delete_target = p.delete_target;
                    p.delete_target = e_.value.data;
                    defer p.delete_target = old_delete_target;
                    e_.value = p.visitExprInOut(e_.value, ExprIn{ has_chain_parent: true });
                    // A member of a namespace has become a property access
                    if (was_identifier && e_.value.data != .e_dot) {
                        p.markStrictModeFeature(.delete_bare_name, js_lexer.rangeOfIdentifier(p.source, e_.value.loc), "") catch unreachable;
                    }
                    if (e_.value.data == .e_undefined) {
                        return p.newExpr(E.Boolean{ value: true }, expr.loc);
                    }
                },
                else => {
                    e_.value = p.visitExprInOut(e_.value, ExprIn{ assign_target: e_.op.unaryAssignTarget() });

                    // Post-process the unary expression
                    switch (e_.op) {
                        .un_not => {
                            if (p.options.features.minify_syntax)
                                e_.value = SideEffects.simplifyBoolean(p, e_.value);

                            const side_effects = SideEffects.toBoolean(p, e_.value.data);
                            if (side_effects.ok && (side_effects.side_effects == .no_side_effects || p.exprCanBeRemovedIfUnused(&e_.value))) {
                                return p.newExpr(E.Boolean{ value: !side_effects.value }, expr.loc);
                            }

                            if (p.options.features.minify_syntax) {
                                if (exp := e_.value.maybeSimplifyNot(p.allocator)) {
                                    return exp;
                                }
                                if (e_.value.data == .e_import_meta_main) {
                                    e_.value.data.e_import_meta_main.inverted = !e_.value.data.e_import_meta_main.inverted;
                                    return e_.value;
                                }
                            }
                        },
                        .un_cpl => {
                            if (p.should_fold_typescript_constant_expressions) {
                                if (value := SideEffects.toNumber(e_.value.data)) {
                                    return p.newExpr(E.Number{
                                        value: @floatFromInt(~floatToInt32(value)),
                                    }, expr.loc);
                                }
                            }
                        },
                        .un_void => {
                            if (p.exprCanBeRemovedIfUnused(&e_.value)) {
                                return p.newExpr(E.Undefined{}, e_.value.loc);
                            }
                        },
                        .un_pos => {
                            if (num := SideEffects.toNumber(e_.value.data)) {
                                return p.newExpr(E.Number{ value: num }, expr.loc);
                            }
                        },
                        .un_neg => {
                            if (num := SideEffects.toNumber(e_.value.data)) {
                                return p.newExpr(E.Number{ value: -num }, expr.loc);
                            }
                        },

                        ////////////////////////////////////////////////////////////////////////////////

                        .un_pre_dec => {
                            // TODO: private fields
                        },
                        .un_pre_inc => {
                            // TODO: private fields
                        },
                        .un_post_dec => {
                            // TODO: private fields
                        },
                        .un_post_inc => {
                            // TODO: private fields
                        },
                        else => {},
                    }

                    if (p.options.features.minify_syntax) {
                        // "-(a, b)" => "a, -b"
                        if (switch (e_.op) {
                            .un_delete, .un_typeof => false,
                            else => true,
                        }) {
                            switch (e_.value.data) {
                                .e_binary => |comma| {
                                    if (comma.op == .bin_comma) {
                                        return Expr.joinWithComma(
                                            comma.left,
                                            p.newExpr(
                                                E.Unary{
                                                    op: e_.op,
                                                    value: comma.right,
                                                    flags: e_.flags,
                                                },
                                                comma.right.loc,
                                            ),
                                            p.allocator,
                                        );
                                    }
                                },
                                else => {},
                            }
                        }
                    }
                },
            }
            return expr;
        }
        static fn e_dot(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_dot;
            const is_delete_target = std.meta.activeTag(p.delete_target) == .e_dot && expr.data.e_dot == p.delete_target.e_dot;
            const is_call_target = std.meta.activeTag(p.call_target) == .e_dot && expr.data.e_dot == p.call_target.e_dot;

            if (parts := p.define.dots.get(e_.name)) {
                for (*define of parts) {
                    if (p.isDotDefineMatchTop(expr, define.parts)) {
                        if (expr_in.assign_target == .none) {
                            // Substitute user-specified defines
                            if (!define.data.valueless()) {
                                return markDefineResultUsed(p, p.valueForDefine(expr.loc, expr_in.assign_target, is_delete_target, &define.data), expr.loc);
                            }

                            if (define.data.method_call_must_be_replaced_with_undefined() && expr_in.property_access_for_method_call_maybe_should_replace_with_undefined) {
                                p.method_call_must_be_replaced_with_undefined = true;
                            }
                        } else if (!define.data.valueless() && !p.source.path.isNodeModule()) {
                            const val_tag = std.meta.activeTag(define.data.value);
                            if (val_tag != .e_identifier && val_tag != .e_dot && val_tag != .e_import_identifier) {
                                const joined = std.mem.join(p.allocator, ".", define.parts) catch unreachable;
                                p.log.addRangeWarningFmt(
                                    p.source,
                                    js_lexer.rangeOfIdentifier(p.source, expr.loc),
                                    p.allocator,
                                    "Suspicious assignment to defined constant \"{s}\"",
                                    .{joined},
                                ) catch unreachable;
                            }
                        }

                        // Copy the side effect flags over in case this expression is unused
                        if (define.data.can_be_removed_if_unused()) {
                            e_.can_be_removed_if_unused = true;
                        }

                        if (define.data.call_can_be_unwrapped_if_unused() != .never && !p.options.ignore_dce_annotations) {
                            e_.call_can_be_unwrapped_if_unused = define.data.call_can_be_unwrapped_if_unused();
                        }

                        break;
                    }
                }
            }

            // Track ".then().catch()" chains
            if (is_call_target && std.meta.activeTag(p.then_catch_chain.next_target) == .e_dot && p.then_catch_chain.next_target.e_dot == expr.data.e_dot) {
                if (strings.eqlComptime(e_.name, "catch")) {
                    p.then_catch_chain = ThenCatchChain{
                        next_target: e_.target.data,
                        has_catch: true,
                    };
                } else if (strings.eqlComptime(e_.name, "then")) {
                    p.then_catch_chain = ThenCatchChain{
                        next_target: e_.target.data,
                        has_catch: p.then_catch_chain.has_catch || p.then_catch_chain.has_multiple_args,
                    };
                }
            }

            const saved_call_target = p.call_target;
            if (is_call_target && (strings.eqlComptime(e_.name, "call") || strings.eqlComptime(e_.name, "apply") || strings.eqlComptime(e_.name, "bind"))) {
                p.call_target = e_.target.data;
            }
            defer p.call_target = saved_call_target;

            e_.target = p.visitExprInOut(e_.target, {
                property_access_for_method_call_maybe_should_replace_with_undefined: expr_in.property_access_for_method_call_maybe_should_replace_with_undefined,
                is_property_access_target: !is_delete_target,
            });

            // 'require.resolve' -> .e_require_resolve_call_target
            if (e_.target.data == .e_require_call_target &&
                strings.eqlComptime(e_.name, "resolve"))
            {
                // we do not need to call p.recordUsageOfRuntimeRequire(); because `require`
                // was not a call target. even if the call target is `require.resolve`, it should be set.
                return {
                    data: {
                        e_require_resolve_call_target: undefined,
                    },
                    loc: expr.loc,
                };
            }

            if (e_.optional_chain == null) {
                if (_expr := p.maybeRewritePropertyAccess(
                    expr.loc,
                    e_.target,
                    e_.name,
                    e_.name_loc,
                    {
                        is_call_target: is_call_target,
                        assign_target: expr_in.assign_target,
                        is_delete_target: is_delete_target,
                        is_property_access_target: expr_in.is_property_access_target,
                        // .is_template_tag = p.template_tag != null,
                    },
                )) {
                    return _expr;
                }

                if (comptime allow_macros) {
                    if (!p.options.features.is_macro_runtime) {
                        if (p.macro_call_count > 0 && e_.target.data == .e_object && e_.target.data.e_object.was_originally_macro) {
                            if (obj := e_.target.get(e_.name)) {
                                return obj;
                            }
                        }
                    }
                }
            }
            return expr;
        }
        static fn e_if(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_if;
            const is_call_target = @as(Expr.Data, p.call_target) == .e_if && expr.data.e_if == p.call_target.e_if;

            const prev_in_branch = p.in_branch_condition;
            p.in_branch_condition = true;
            e_.test_ = p.visitExpr(e_.test_);
            p.in_branch_condition = prev_in_branch;

            e_.test_ = SideEffects.simplifyBoolean(p, e_.test_);

            const side_effects = SideEffects.toBoolean(p, e_.test_.data);

            if (!side_effects.ok) {
                e_.yes = p.visitExpr(e_.yes);
                e_.no = p.visitExpr(e_.no);
            } else {
                // Mark the control flow as dead if the branch is never taken
                if (side_effects.value) {
                    // "true ? live : dead"
                    e_.yes = p.visitExpr(e_.yes);
                    const old = p.is_control_flow_dead;
                    p.is_control_flow_dead = true;
                    e_.no = p.visitExpr(e_.no);
                    p.is_control_flow_dead = old;

                    if (side_effects.side_effects == .could_have_side_effects) {
                        return Expr.joinWithComma(SideEffects.simplifyUnusedExpr(p, e_.test_) ?? p.newExpr(E.Missing{}, e_.test_.loc), e_.yes, p.allocator);
                    }

                    // "(1 ? fn : 2)()" => "fn()"
                    // "(1 ? this.fn : 2)" => "this.fn"
                    // "(1 ? this.fn : 2)()" => "(0, this.fn)()"
                    if (is_call_target && e_.yes.hasValueForThisInCall()) {
                        return p.newExpr(E.Number{ value: 0 }, e_.test_.loc).joinWithComma(e_.yes, p.allocator);
                    }

                    return e_.yes;
                } else {
                    // "false ? dead : live"
                    const old = p.is_control_flow_dead;
                    p.is_control_flow_dead = true;
                    e_.yes = p.visitExpr(e_.yes);
                    p.is_control_flow_dead = old;
                    e_.no = p.visitExpr(e_.no);

                    // "(a, false) ? b : c" => "a, c"
                    if (side_effects.side_effects == .could_have_side_effects) {
                        return Expr.joinWithComma(SideEffects.simplifyUnusedExpr(p, e_.test_) ?? p.newExpr(E.Missing{}, e_.test_.loc), e_.no, p.allocator);
                    }

                    // "(1 ? fn : 2)()" => "fn()"
                    // "(1 ? this.fn : 2)" => "this.fn"
                    // "(1 ? this.fn : 2)()" => "(0, this.fn)()"
                    if (is_call_target && e_.no.hasValueForThisInCall()) {
                        return p.newExpr(E.Number{ value: 0 }, e_.test_.loc).joinWithComma(e_.no, p.allocator);
                    }
                    return e_.no;
                }
            }
            return expr;
        }
        static fn e_await(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_await;
            p.await_target = e_.value.data;
            e_.value = p.visitExpr(e_.value);
            return expr;
        }
        static fn e_yield(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_yield;
            if (val := e_.value) {
                e_.value = p.visitExpr(val);
            }
            return expr;
        }
        static fn e_array(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_array;
            if (expr_in.assign_target != .none) {
                p.maybeCommaSpreadError(e_.comma_after_spread);
            }
            const items = e_.items.slice();
            let spread_item_count: usize = 0;
            for (*item of items) {
                switch (item.data) {
                    .e_missing => {},
                    .e_spread => |spread| {
                        spread.value = p.visitExprInOut(spread.value, ExprIn{ assign_target: expr_in.assign_target });

                        spread_item_count += if (spread.value.data == .e_array)
                            @as(usize, spread.value.data.e_array.items.len)
                        else
                            0;
                    },
                    .e_binary => |e2| {
                        if (expr_in.assign_target != .none && e2.op == .bin_assign) {
                            const was_anonymous_named_expr = e2.right.isAnonymousNamed();
                            // Propagate name for anonymous decorated class expressions
                            if (was_anonymous_named_expr && e2.right.data == .e_class &&
                                e2.right.data.e_class.should_lower_standard_decorators &&
                                std.meta.activeTag(e2.left.data) == .e_identifier)
                            {
                                p.decorator_class_name = p.loadNameFromRef(e2.left.data.e_identifier.ref);
                            }
                            e2.left = p.visitExprInOut(e2.left, ExprIn{ assign_target: .replace });
                            e2.right = p.visitExpr(e2.right);
                            p.decorator_class_name = null;

                            if (std.meta.activeTag(e2.left.data) == .e_identifier) {
                                e2.right = p.maybeKeepExprSymbolName(
                                    e2.right,
                                    p.symbols.items[e2.left.data.e_identifier.ref.innerIndex()].original_name,
                                    was_anonymous_named_expr,
                                );
                            }
                        } else {
                            item = p.visitExprInOut(item, ExprIn{ assign_target: expr_in.assign_target });
                        }
                    },
                    else => {
                        item = p.visitExprInOut(item, ExprIn{ assign_target: expr_in.assign_target });
                    },
                }
            }

            // "[1, ...[2, 3], 4]" => "[1, 2, 3, 4]"
            if (p.options.features.minify_syntax && spread_item_count > 0 && expr_in.assign_target == .none) {
                e_.items = e_.inlineSpreadOfArrayLiterals(p.allocator, spread_item_count) catch e_.items;
            }
            return expr;
        }
        static fn e_object(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_object;
            if (expr_in.assign_target != .none) {
                p.maybeCommaSpreadError(e_.comma_after_spread);
            }

            let has_spread = false;
            let has_proto = false;
            for (*property of e_.properties.slice()) {
                if (property.kind != .spread) {
                    property.key = p.visitExpr(property.key ?? Output.panic("Expected property key", {}));
                    const key = property.key.?;
                    // Forbid duplicate "__proto__" properties according to the specification
                    if (!property.flags.contains(.is_computed) &&
                        !property.flags.contains(.was_shorthand) &&
                        !property.flags.contains(.is_method) &&
                        expr_in.assign_target == .none &&
                        key.data.isStringValue() &&
                        key.data.e_string.eqlComptime("__proto__"))
                    {
                        if (has_proto) {
                            const r = js_lexer.rangeOfIdentifier(p.source, key.loc);
                            p.log.addRangeError(p.source, r, "Cannot specify the \"__proto__\" property more than once per object") catch unreachable;
                        }
                        has_proto = true;
                    }
                } else {
                    has_spread = true;
                }

                // Extract the initializer for expressions like "({ a: b = c } = d)"
                if (expr_in.assign_target != .none && property.initializer == null && property.value != null) {
                    switch (property.value.?.data) {
                        .e_binary => |bin| {
                            if (bin.op == .bin_assign) {
                                property.initializer = bin.right;
                                property.value = bin.left;
                            }
                        },
                        else => {},
                    }
                }

                if (property.value != null) {
                    // Propagate name from property key for decorated anonymous class expressions
                    // e.g., { Foo: @dec class {} } should give the class .name = "Foo"
                    if (expr_in.assign_target == .none &&
                        property.value.?.data == .e_class &&
                        property.value.?.data.e_class.should_lower_standard_decorators &&
                        property.value.?.data.e_class.class_name == null &&
                        property.key != null &&
                        property.key.?.data == .e_string)
                    {
                        p.decorator_class_name = property.key.?.data.e_string.string(p.allocator) catch null;
                    }
                    property.value = p.visitExprInOut(property.value.?, ExprIn{ assign_target: expr_in.assign_target });
                    p.decorator_class_name = null;
                }

                if (property.initializer != null) {
                    const was_anonymous_named_expr = property.initializer.?.isAnonymousNamed();
                    if (was_anonymous_named_expr && property.initializer.?.data == .e_class &&
                        property.initializer.?.data.e_class.should_lower_standard_decorators)
                    {
                        if (val := property.value) {
                            if (std.meta.activeTag(val.data) == .e_identifier) {
                                p.decorator_class_name = p.loadNameFromRef(val.data.e_identifier.ref);
                            }
                        }
                    }
                    property.initializer = p.visitExpr(property.initializer.?);
                    p.decorator_class_name = null;

                    if (val := property.value) {
                        if (std.meta.activeTag(val.data) == .e_identifier) {
                            property.initializer = p.maybeKeepExprSymbolName(
                                property.initializer ?? unreachable,
                                p.symbols.items[val.data.e_identifier.ref.innerIndex()].original_name,
                                was_anonymous_named_expr,
                            );
                        }
                    }
                }
            }
            return expr;
        }
        static fn e_import(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_import;
            // We want to forcefully fold constants inside of imports
            // even when minification is disabled, so that if we have an
            // import based on a string template, it does not cause a
            // bundle error. This is especially relevant for bundling NAPI
            // modules with 'bun build --compile':
            //
            // const binding = await import(`./${process.platform}-${process.arch}.node`);
            //
            const prev_should_fold_typescript_constant_expressions = true;
            defer p.should_fold_typescript_constant_expressions = prev_should_fold_typescript_constant_expressions;
            p.should_fold_typescript_constant_expressions = true;

            e_.expr = p.visitExpr(e_.expr);
            e_.options = p.visitExpr(e_.options);

            // Import transposition is able to duplicate the options structure, so
            // only perform it if the expression is side effect free.
            //
            // TODO: make this more like esbuild by emitting warnings that explain
            // why this import was not analyzed. (see esbuild 'unsupported-dynamic-import')
            if (p.exprCanBeRemovedIfUnused(&e_.options)) {
                let is_await_target = false;
                if (await_target := p.await_target) {
                    is_await_target = await_target == .e_import && await_target.e_import == e_;
                }
                const state = TransposeState{
                    is_await_target: is_await_target,

                    is_then_catch_target: p.then_catch_chain.has_catch &&
                        p.then_catch_chain.next_target == .e_import &&
                        expr.data.e_import == p.then_catch_chain.next_target.e_import,

                    import_options: e_.options,

                    loc: expr.loc,
                    import_loader: e_.importRecordLoader(),
                };

                return p.import_transposer.maybeTransposeIf(e_.expr, &state);
            }
            return expr;
        }
        static fn e_call(p: *P, expr: Expr, expr_in: ExprIn): Expr {
            const e_ = expr.data.e_call;
            p.call_target = e_.target.data;

            p.then_catch_chain = ThenCatchChain{
                next_target: e_.target.data,
                has_multiple_args: e_.args.len >= 2,
                has_catch: std.meta.activeTag(p.then_catch_chain.next_target) == .e_call && p.then_catch_chain.next_target.e_call == expr.data.e_call && p.then_catch_chain.has_catch,
            };

            const target_was_identifier_before_visit = e_.target.data == .e_identifier;
            e_.target = p.visitExprInOut(e_.target, {
                has_chain_parent: e_.optional_chain == .continuation,
                property_access_for_method_call_maybe_should_replace_with_undefined: true,
            });

            // Copy the call side effect flag over if this is a known target
            switch (e_.target.data) {
                .e_identifier => |ident| {
                    if (ident.call_can_be_unwrapped_if_unused && e_.can_be_unwrapped_if_unused == .never)
                        e_.can_be_unwrapped_if_unused = .if_unused;

                    // Detect if this is a direct eval. Note that "(1 ? eval : 0)(x)" will
                    // become "eval(x)" after we visit the target due to dead code elimination,
                    // but that doesn't mean it should become a direct eval.
                    //
                    // Note that "eval?.(x)" is considered an indirect eval. There was debate
                    // about this after everyone implemented it as a direct eval, but the
                    // language committee said it was indirect and everyone had to change it:
                    // https://github.com/tc39/ecma262/issues/2062.
                    if (e_.optional_chain == null &&
                        target_was_identifier_before_visit &&
                        strings.eqlComptime(
                            p.symbols.items[e_.target.data.e_identifier.ref.inner_index].original_name,
                            "eval",
                        ))
                    {
                        e_.is_direct_eval = true;

                        // Pessimistically assume that if this looks like a CommonJS module
                        // (e.g. no "export" keywords), a direct call to "eval" means that
                        // code could potentially access "module" or "exports".
                        if (p.options.bundle && !p.is_file_considered_to_have_esm_exports) {
                            p.recordUsage(p.module_ref);
                            p.recordUsage(p.exports_ref);
                        }

                        let scope_iter: (*js_ast.Scope)? = p.current_scope;
                        while (scope := scope_iter) : (scope_iter = scope.parent) {
                            scope.contains_direct_eval = true;
                        }

                        // TODO: Log a build note for this like esbuild does
                    }
                },
                .e_dot => |dot| {
                    if (dot.call_can_be_unwrapped_if_unused != .never && e_.can_be_unwrapped_if_unused == .never) {
                        e_.can_be_unwrapped_if_unused = dot.call_can_be_unwrapped_if_unused;
                    }
                },
                else => {},
            }

            const is_macro_ref: bool = if (comptime allow_macros) brk: {
                const possible_macro_ref = switch (e_.target.data) {
                    .e_import_identifier => |ident| ident.ref,
                    .e_dot => |dot| if (dot.target.data == .e_identifier)
                        dot.target.data.e_identifier.ref
                    else
                        null,
                    else => null,
                };

                break :brk possible_macro_ref != null && p.@"macro".refs.contains(possible_macro_ref.?);
            } else false;

            {
                const old_ce = p.options.ignore_dce_annotations;
                defer p.options.ignore_dce_annotations = old_ce;
                const old_should_fold_typescript_constant_expressions = p.should_fold_typescript_constant_expressions;
                defer p.should_fold_typescript_constant_expressions = old_should_fold_typescript_constant_expressions;
                const old_is_control_flow_dead = p.is_control_flow_dead;

                // We want to forcefully fold constants inside of
                // certain calls even when minification is disabled, so
                // that if we have an import based on a string template,
                // it does not cause a bundle error. This is relevant for
                // macros, as they require constant known values, but also
                // for `require` and `require.resolve`, as they go through
                // the module resolver.
                if (is_macro_ref ||
                    e_.target.data == .e_require_call_target ||
                    e_.target.data == .e_require_resolve_call_target)
                {
                    p.options.ignore_dce_annotations = true;
                    p.should_fold_typescript_constant_expressions = true;
                }

                // When a value is targeted by `--drop`, it will be removed.
                // The HMR APIs in `import.meta.hot` are implicitly dropped when HMR is disabled.
                let method_call_should_be_replaced_with_undefined = p.method_call_must_be_replaced_with_undefined;
                if (method_call_should_be_replaced_with_undefined) {
                    p.method_call_must_be_replaced_with_undefined = false;
                    switch (e_.target.data) {
                        // If we're removing this call, don't count any arguments as symbol uses
                        .e_index, .e_dot, .e_identifier => {
                            p.is_control_flow_dead = true;
                        },
                        // Special case from `import.meta.hot.*` functions.
                        .e_undefined => {
                            p.is_control_flow_dead = true;
                        },
                        else => {
                            method_call_should_be_replaced_with_undefined = false;
                        },
                    }
                }

                // Handle `Object.keys(import.meta.glob(...))` without emitting imports
                if (p.options.import_meta_glob != .leave_as_written &&
                    e_.optional_chain == null &&
                    e_.args.len == 1 &&
                    p.isObjectKeysTarget(e_.target) &&
                    e_.args.slice()[0].data == .e_call &&
                    e_.args.slice()[0].data.e_call.optional_chain == null &&
                    p.isImportMetaGlobTarget(e_.args.slice()[0].data.e_call.target))
                {
                    const inner_call = e_.args.slice()[0];
                    if (result := p.maybeReplaceImportMetaGlobCall(inner_call.data.e_call, inner_call.loc, true)) {
                        e_.args.ptr[0] = result;
                        return expr;
                    }
                }

                const start_arg_i: usize = if (p.options.features.inject_jest_globals && p.visitImportInMockPath(e_)) 1 else 0;
                let arg_i: usize = start_arg_i;
                while (arg_i < e_.args.len) : (arg_i += 1) {
                    e_.args.ptr[arg_i] = p.visitExpr(e_.args.ptr[arg_i]);
                }

                if (method_call_should_be_replaced_with_undefined) {
                    p.is_control_flow_dead = old_is_control_flow_dead;
                    const is_bind_drop = switch (e_.target.data) {
                        .e_dot dot => strings.eqlComptime(dot.name, "bind"),
                        .e_index idx => idx.index.data == .e_string && idx.index.data.e_string.isUTF8() && strings.eqlComptime(idx.index.data.e_string.slice(p.allocator), "bind"),
                        else => false,
                    };
                    let is_direct_bind_drop = false;
                    if (is_bind_drop) {
                        if (parts := p.define.dots.get("bind")) {
                            for (*define of parts) {
                                if (p.isDotDefineMatchTop(e_.target, define.parts)) {
                                    is_direct_bind_drop = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (is_bind_drop && !is_direct_bind_drop) {
                        return p.newExpr(E.Arrow{ args: [], body: G.FnBody{ loc: expr.loc, stmts: [] } }, expr.loc);
                    }
                    return { data: { e_undefined: {} }, loc: expr.loc };
                }
            }

            // Handle `feature("FLAG_NAME")` calls from `import { feature } from "bun:bundle"`
            // Check if the bundler_feature_flag_ref is set before calling the function
            // to avoid stack memory usage from copying values back and forth.
            if (p.bundler_feature_flag_ref.isValid()) {
                if (result := maybeReplaceBundlerFeatureCall(p, e_, expr.loc)) {
                    return result;
                }
            }

            // Handle `import.meta.glob(...)` calls
            if (p.options.import_meta_glob != .leave_as_written && e_.optional_chain == null) {
                if (result := p.maybeReplaceImportMetaGlobCall(e_, expr.loc, false)) {
                    return result;
                }
            }

            if (e_.target.data == .e_require_call_target) {
                e_.can_be_unwrapped_if_unused = .never;

                // Heuristic: omit warnings inside try/catch blocks because presumably
                // the try/catch statement is there to handle the potential run-time
                // error from the unbundled require() call failing.
                if (e_.args.len == 1) {
                    const first = e_.args.slice()[0];
                    const state = TransposeState{
                        is_require_immediately_assigned_to_decl: expr_in.is_immediately_assigned_to_decl &&
                            first.data == .e_string,
                        loc: expr.loc,
                    };
                    switch (first.data) {
                        .e_string => {
                            // require(FOO) => require(FOO)
                            return p.transposeRequire(first, &state);
                        },
                        .e_if => {
                            // require(FOO  ? '123' : '456') => FOO ? require('123') : require('456')
                            // This makes static analysis later easier
                            return p.require_transposer.transposeKnownToBeIf(first, &state);
                        },
                        else => {},
                    }
                }

                // Ignore calls to require() if the control flow is provably
                // dead here. We don't want to spend time scanning the required files
                // if they will never be used.
                if (p.is_control_flow_dead) {
                    return p.newExpr(E.Null{}, expr.loc);
                }

                if (p.options.warn_about_unbundled_modules) {
                    const r = js_lexer.rangeOfIdentifier(p.source, e_.target.loc);
                    p.log.addRangeDebug(p.source, r, "This call to \"require\" will not be bundled because it has multiple arguments") catch unreachable;
                }

                if (e_.args.len >= 1) {
                    bun.handleOom(p.checkDynamicSpecifier(e_.args.slice()[0], e_.target.loc, "require()"));
                }

                if (p.options.features.allow_runtime) {
                    p.recordUsageOfRuntimeRequire();
                }

                return expr;
            } else if (e_.target.data == .e_require_resolve_call_target) {
                // Ignore calls to require.resolve() if the control flow is provably
                // dead here. We don't want to spend time scanning the required files
                // if they will never be used.
                if (p.is_control_flow_dead) {
                    return p.newExpr(E.Null{}, expr.loc);
                }

                if (e_.args.len == 1) {
                    const first = e_.args.slice()[0];
                    switch (first.data) {
                        .e_string => {
                            // require.resolve(FOO) => require.resolve(FOO)
                            // (this will register dependencies)
                            return p.transposeRequireResolveKnownString(first, expr.loc);
                        },
                        .e_if => {
                            // require.resolve(FOO  ? '123' : '456')
                            //  =>
                            // FOO ? require.resolve('123') : require.resolve('456')
                            // This makes static analysis later easier
                            return p.require_resolve_transposer.transposeKnownToBeIf(first, e_.target);
                        },
                        else => {},
                    }
                }

                if (e_.args.len >= 1) {
                    bun.handleOom(p.checkDynamicSpecifier(e_.args.slice()[0], e_.target.loc, "require.resolve()"));
                }

                return expr;
            } else if (special := e_.target.data.@"as"(.e_special))
                switch (special) {
                    .hot_accept => {
                        p.handleImportMetaHotAcceptCall(e_);
                        // After validating that the import.meta.hot
                        // code is correct, discard the entire
                        // expression in production.
                        if (!p.options.features.hot_module_reloading)
                            return { data: .e_undefined, loc: expr.loc };
                    },
                    else => {},
                };

            if (comptime allow_macros) {
                if (is_macro_ref && !p.options.features.is_macro_runtime) {
                    const sym_ref = switch (e_.target.data) {
                        .e_import_identifier => |ident| ident.ref,
                        .e_dot => |dot| dot.target.data.e_identifier.ref,
                        else => unreachable,
                    };

                    const macro_ref_data = p.@"macro".refs.get(sym_ref).?;
                    p.ignoreUsage(sym_ref);
                    if (p.is_control_flow_dead) {
                        return p.newExpr(E.Undefined{}, e_.target.loc);
                    }

                    if (p.options.features.no_macros) {
                        p.log.addError(p.source, expr.loc, "Macros are disabled") catch unreachable;
                        return p.newExpr(E.Undefined{}, expr.loc);
                    }

                    if (p.source.path.isNodeModule()) {
                        p.log.addError(p.source, expr.loc, "For security reasons, macros cannot be run from node_modules.") catch unreachable;
                        return p.newExpr(E.Undefined{}, expr.loc);
                    }

                    const name = macro_ref_data.name ?? e_.target.data.e_dot.name;
                    const record = &p.import_records.items[macro_ref_data.import_record_id];
                    const copied = Expr{ loc: expr.loc, data: { e_call: e_ } };
                    const start_error_count = p.log.msgs.items.len;
                    p.macro_call_count += 1;
                    const macro_result = p.options.macro_context.call(
                        record.path.text,
                        p.source.path.sourceDir(),
                        p.log,
                        p.source,
                        record.range,
                        copied,
                        name,
                    ) catch e => {
                        if (e == error.MacroFailed) {
                            if (p.log.msgs.items.len == start_error_count) {
                                p.log.addError(p.source, expr.loc, "macro threw exception") catch unreachable;
                            }
                        } else {
                            p.log.addErrorFmt(p.source, expr.loc, p.allocator, "The macro failed: {s}", .{@errorName(e)}) catch unreachable;
                        }
                        return expr;
                    };

                    if (macro_result.data != .e_call) {
                        return p.visitExpr(macro_result);
                    }
                }
            }

            // In fast refresh, any function call that looks like a hook (/^use[A-Z]/) is a
            // hook, even if it is not the value of `SExpr` or `SLocal`. It can be anywhere
            // in the function call. This makes sense for some weird situations with `useCallback`,
            // where it is not assigned to a variable.
            //
            // When we see a hook call, we need to hash it, and then mark a flag so that if
            // it is assigned to a variable, that variable also get's hashed.
            if (p.options.features.react_fast_refresh || p.options.features.server_components.isServerSide()) try_record_hook: {
                const original_name = switch (e_.target.data) {
                    inline .e_identifier, .e_import_identifier, .e_commonjs_export_identifier => |id| p.symbols.items[id.ref.innerIndex()].original_name,
                    .e_dot => |dot| dot.name,
                    else => break :try_record_hook,
                };
                if (!ReactRefresh.isHookName(original_name)) break :try_record_hook;
                if (p.options.features.react_fast_refresh) {
                    p.handleReactRefreshHookCall(e_, original_name);
                } else if (
                // If we're here it means we're in server component.
                // Error if the user is using the `useState` hook as it
                // is disallowed in server components.
                //
                // We're also specifically checking that the target is
                // `.e_import_identifier`.
                //
                // Why? Because we *don't* want to check for uses of
                // `useState` _inside_ React, and we know React uses
                // commonjs so it will never be `.e_import_identifier`.
                check_for_usestate: {
                    if (e_.target.data == .e_import_identifier) break :check_for_usestate true;
                    // Also check for `React.useState(...)`
                    if (e_.target.data == .e_dot && e_.target.data.e_dot.target.data == .e_import_identifier) {
                        const id = e_.target.data.e_dot.target.data.e_import_identifier;
                        const name = p.symbols.items[id.ref.innerIndex()].original_name;
                        break :check_for_usestate bun.strings.eqlComptime(name, "React");
                    }
                    break :check_for_usestate false;
                }) {
                    bun.assert(p.options.features.server_components.isServerSide());
                    if (!bun.strings.startsWith(p.source.path.pretty, "node_modules") &&
                        bun.strings.eqlComptime(original_name, "useState"))
                    {
                        p.log.addError(
                            p.source,
                            expr.loc,
                            std.fmt.allocPrint(
                                p.allocator,
                                "\"useState\" is not available in a server component. If you need interactivity, consider converting part of this to a Client Component (by adding `\"use client\";` to the top of the file).",
                                {},
                            ) catch e => bun.handleOom(e),
                        ) catch e => bun.handleOom(e);
                    }
                }
            }

            // Implement constant folding for 'string'.charCodeAt(n)
            if (e_.args.len == 1) {
                if (dot := e_.target.data.@"as"(.e_dot)) {
                    if (dot.target.data == .e_string &&
                        bun.strings.eqlComptime(dot.name, "charCodeAt"))
                    {
                        const e_str = dot.target.data.e_string;
                        const arg1 = e_.args.at(0).unwrapInlined();
                        if (arg1.data == .e_number) {
                            const float = arg1.data.e_number.value;
                            if (e_str.isUTF8()) {
                                const str = e_str.data;
                                if (e_str.next == null &&
                                    bun.strings.isAllASCII(str) &&
                                    @mod(float, 1) == 0 &&
                                    float < @as(f64, @floatFromInt(str.len)) &&
                                    float >= 0)
                                {
                                    const idx: usize = @intFromFloat(float);
                                    const char = str[idx];
                                    if (char < 0x80) {
                                        return p.newExpr(E.Number{
                                            value: @floatFromInt(char),
                                        }, expr.loc);
                                    }
                                }
                            } else {
                                const str16 = e_str.slice16();
                                if (@mod(float, 1) == 0 &&
                                    float < @as(f64, @floatFromInt(str16.len)) &&
                                    float >= 0)
                                {
                                    const idx: usize = @intFromFloat(float);
                                    const char = str16[idx];
                                    if (char < 0x80) {
                                        return p.newExpr(E.Number{
                                            value: @floatFromInt(char),
                                        }, expr.loc);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            return expr;
        }
        static fn e_new(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_new;
            e_.target = p.visitExpr(e_.target);

            for (i of 0..e_.args.len) {
                e_.args.ptr[i] = p.visitExpr(e_.args.ptr[i]);
            }

            if (p.options.features.minify_syntax) {
                if (minified := KnownGlobal.minifyGlobalConstructor(p.allocator, e_, p.symbols.items, expr.loc, p.options.features.minify_whitespace)) {
                    return minified;
                }
            }
            return expr;
        }
        static fn e_arrow(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_arrow;
            if (p.is_revisit_for_substitution) {
                return expr;
            }

            const old_fn_or_arrow_data = std.mem.toBytes(p.fn_or_arrow_data_visit);
            p.fn_or_arrow_data_visit = FnOrArrowDataVisit{
                is_arrow: true,
                is_async: e_.is_async,
            };

            // Mark if we're inside an async arrow function. This value should be true
            // even if we're inside multiple arrow functions and the closest inclosing
            // arrow function isn't async, as long as at least one enclosing arrow
            // function within the current enclosing function is async.
            const old_inside_async_arrow_fn = p.fn_only_data_visit.is_inside_async_arrow_fn;
            p.fn_only_data_visit.is_inside_async_arrow_fn = e_.is_async || p.fn_only_data_visit.is_inside_async_arrow_fn;

            p.pushScopeForVisitPass(.function_args, expr.loc) catch unreachable;
            const dupe = p.allocator.dupe(Stmt, e_.body.stmts) catch unreachable;

            p.visitArgs(e_.args, VisitArgsOpts{
                has_rest_arg: e_.has_rest_arg,
                body: dupe,
                is_unique_formal_parameters: true,
            });
            p.pushScopeForVisitPass(.function_body, e_.body.loc) catch unreachable;

            let react_hook_data: ReactRefresh.HookContext? = null;
            const prev = p.react_refresh.hook_ctx_storage;
            defer p.react_refresh.hook_ctx_storage = prev;
            p.react_refresh.hook_ctx_storage = &react_hook_data;

            let stmts_list = ListManaged(Stmt).fromOwnedSlice(p.allocator, dupe);
            let temp_opts = PrependTempRefsOpts{ kind: .fn_body };
            p.visitStmtsAndPrependTempRefs(&stmts_list, &temp_opts) catch unreachable;
            p.allocator.free(e_.body.stmts);
            e_.body.stmts = stmts_list.items;
            p.popScope();
            p.popScope();

            p.fn_only_data_visit.is_inside_async_arrow_fn = old_inside_async_arrow_fn;
            p.fn_or_arrow_data_visit = std.mem.bytesToValue(@TypeOf(p.fn_or_arrow_data_visit), &old_fn_or_arrow_data);

            if (react_hook_data != null) try_mark_hook: {
                const hook = &react_hook_data.?;
                if (p.nearest_stmt_list == null) break :try_mark_hook;
                const stmts = p.nearest_stmt_list.?;
                bun.handleOom(stmts.append(p.getReactRefreshHookSignalDecl(hook.signature_cb)));

                p.handleReactRefreshPostVisitFunctionBody(&stmts_list, hook);
                e_.body.stmts = stmts_list.items;

                return p.getReactRefreshHookSignalInit(hook, expr);
            }
            return expr;
        }
        static fn e_function(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_function;
            if (p.is_revisit_for_substitution) {
                return expr;
            }

            let react_hook_data: ReactRefresh.HookContext? = null;
            const prev = p.react_refresh.hook_ctx_storage;
            defer p.react_refresh.hook_ctx_storage = prev;
            // A method cannot be wrapped in a call. Like react-refresh/babel, ignore its hook calls.
            const is_method = e_.func.flags.contains(.is_unique_formal_parameters);
            p.react_refresh.hook_ctx_storage = if (is_method) null else &react_hook_data;

            e_.func = p.visitFunc(e_.func, expr.loc);

            // Remove unused function names when minifying (only when bundling is enabled)
            // unless --keep-names is specified
            if (p.options.features.minify_syntax && p.options.bundle &&
                !p.options.features.minify_keep_names &&
                !p.current_scope.contains_direct_eval &&
                e_.func.name != null &&
                e_.func.name.?.ref != null &&
                p.symbols.items[e_.func.name.?.ref.?.innerIndex()].use_count_estimate == 0)
            {
                e_.func.name = null;
            }

            let final_expr = expr;

            if (react_hook_data != null) try_mark_hook: {
                const hook = &react_hook_data.?;
                if (p.nearest_stmt_list == null) break :try_mark_hook;
                const stmts = p.nearest_stmt_list.?;
                bun.handleOom(stmts.append(p.getReactRefreshHookSignalDecl(hook.signature_cb)));
                final_expr = p.getReactRefreshHookSignalInit(hook, expr);
                break :try_mark_hook;
            }

            if (name := e_.func.name) {
                final_expr = p.keepExprSymbolName(final_expr, p.symbols.items[name.ref.?.innerIndex()].original_name);
            }

            return final_expr;
        }
        static fn e_class(p: *P, expr: Expr, unused_in: ExprIn): Expr {
            const e_ = expr.data.e_class;
            if (p.is_revisit_for_substitution) {
                return expr;
            }

            // Save name from assignment context before visiting (nested visits may overwrite it)
            const decorator_name_from_context = p.decorator_class_name;
            const decorator_name_expr_from_context = p.decorator_class_name_expr;
            p.decorator_class_name = null;
            p.decorator_class_name_expr = null;
            const was_anon_class = e_.class_name == null;

            const prev_class_temps = p.pending_class_temp_refs;
            const prev_ctor_scope = p.last_ctor_scope;
            p.pending_class_temp_refs = {};
            p.last_ctor_scope = null;
            defer {
                p.pending_class_temp_refs.deinit(p.allocator);
                p.pending_class_temp_refs = prev_class_temps;
                p.last_ctor_scope = prev_ctor_scope;
            }

            * = p.visitClass(expr.loc, e_, Ref.None);

            // Only `lower_class` removes decorated `declare` and `abstract` fields, and it only runs for
            // class statements. Remove them here because the printer can't print them.
            if (comptime parser_feature__typescript) {
                if (e_.has_decorators) {
                    const properties = e_.properties;
                    let end: usize = 0;
                    for (prop of properties) {
                        if (prop.kind == .declare || prop.kind == .abstract) {
                            continue;
                        }
                        properties[end] = prop;
                        end += 1;
                    }
                    e_.properties = properties[0..end];
                }
            }

            // Lower standard decorators for class expressions
            if (e_.should_lower_standard_decorators) {
                const lowered_std = p.lowerStandardDecoratorsExpr(e_, expr.loc, decorator_name_from_context, decorator_name_expr_from_context);
                if (p.pending_class_temp_refs.items.len > 0) {
                    return p.wrapClassExprWithTemps(lowered_std, p.pending_class_temp_refs.items, decorator_name_from_context, false, expr.loc);
                }
                return lowered_std;
            }

            // Remove unused class names when minifying (only when bundling is enabled)
            // unless --keep-names is specified
            if (p.options.features.minify_syntax && p.options.bundle &&
                !p.options.features.minify_keep_names &&
                !p.current_scope.contains_direct_eval &&
                e_.class_name != null &&
                e_.class_name.?.ref != null &&
                p.symbols.items[e_.class_name.?.ref.?.innerIndex()].use_count_estimate == 0)
            {
                e_.class_name = null;
            }

            if (p.pending_class_temp_refs.items.len > 0) {
                return p.wrapClassExprWithTemps(expr, p.pending_class_temp_refs.items, decorator_name_from_context, was_anon_class, expr.loc);
            }

            return expr;
        }

        /// Handles `feature("FLAG_NAME")` calls from `import { feature } from "bun:bundle"`.
        /// This enables statically analyzable dead-code elimination through feature gating.
        ///
        /// When a feature flag is enabled via `--feature=FLAG_NAME`, `feature("FLAG_NAME")`
        /// is replaced with `true`, otherwise it's replaced with `false`. This allows
        /// bundlers to eliminate dead code branches at build time.
        ///
        /// Returns the replacement expression if this is a feature() call, or null otherwise.
        /// Note: Caller must check `p.bundler_feature_flag_ref.isValid()` before calling.
        static fn maybeReplaceBundlerFeatureCall(p: *P, e_: *E.Call, loc: logger.Loc): Expr? {
            // Check if the target is the `feature` function from "bun:bundle"
            // It could be e_identifier (for unbound) or e_import_identifier (for imports)
            const target_ref: Ref? = switch (e_.target.data) {
                .e_identifier => |ident| ident.ref,
                .e_import_identifier => |ident| ident.ref,
                else => null,
            };

            if (target_ref == null || !target_ref.?.eql(p.bundler_feature_flag_ref)) {
                return null;
            }

            // If control flow is dead, just return false without validation errors
            if (p.is_control_flow_dead) {
                return p.newExpr(E.Boolean{ value: false }, loc);
            }

            // Validate: exactly one argument required
            if (e_.args.len != 1) {
                p.log.addError(p.source, loc, "feature() requires exactly one string argument") catch unreachable;
                return p.newExpr(E.Boolean{ value: false }, loc);
            }

            const arg = e_.args.slice()[0];

            // Validate: argument must be a string literal
            if (arg.data != .e_string) {
                p.log.addError(p.source, arg.loc, "feature() argument must be a string literal") catch unreachable;
                return p.newExpr(E.Boolean{ value: false }, loc);
            }

            // Check if the feature flag is enabled
            // Use the underlying string data directly without allocation.
            // Feature flag names should be ASCII identifiers, so UTF-16 is unexpected.
            const flag_string = arg.data.e_string;
            if (flag_string.is_utf16) {
                p.log.addError(p.source, arg.loc, "feature() flag name must be an ASCII string") catch unreachable;
                return p.newExpr(E.Boolean{ value: false }, loc);
            }

            // feature() can only be used directly in an if statement or ternary condition
            if (!p.in_branch_condition) {
                p.log.addError(p.source, loc, "feature() from \"bun:bundle\" can only be used directly in an if statement or ternary condition") catch unreachable;
                return p.newExpr(E.Boolean{ value: false }, loc);
            }

            const is_enabled = p.options.features.bundler_feature_flags.map.contains(flag_string.data);
            return { data: { e_branch_boolean: { value: is_enabled } }, loc: loc };
        }
    };
}

let jsxChildrenKeyData = Expr.Data{ e_string: &@field(Prefill.String, "Children") };

type string = []const u8;

import bun from "bun";
const Environment = bun.Environment;
const Output = bun.Output;
const assert = bun.assert;
const js_lexer = bun.js_lexer;
const logger = bun.logger;
const strings = bun.strings;

const js_ast = bun.ast;
const B = js_ast.B;
const E = js_ast.E;
const Expr = js_ast.Expr;
const ExprNodeIndex = js_ast.ExprNodeIndex;
const ExprNodeList = js_ast.ExprNodeList;
const Scope = js_ast.Scope;
const Stmt = js_ast.Stmt;
const Symbol = js_ast.Symbol;

const G = js_ast.G;
const Property = G.Property;

const js_parser = bun.js_parser;
const ExprIn = js_parser.ExprIn;
const FnOrArrowDataVisit = js_parser.FnOrArrowDataVisit;
const IdentifierOpts = js_parser.IdentifierOpts;
const JSXTransformType = js_parser.JSXTransformType;
const KnownGlobal = js_parser.KnownGlobal;
const Prefill = js_parser.Prefill;
const PrependTempRefsOpts = js_parser.PrependTempRefsOpts;
const ReactRefresh = js_parser.ReactRefresh;
const Ref = js_parser.Ref;
const SideEffects = js_parser.SideEffects;
const ThenCatchChain = js_parser.ThenCatchChain;
const TransposeState = js_parser.TransposeState;
const VisitArgsOpts = js_parser.VisitArgsOpts;
const floatToInt32 = js_parser.floatToInt32;
const options = js_parser.options;

const List = std.ArrayListUnmanaged;
const ListManaged = std.array_list.Managed;
