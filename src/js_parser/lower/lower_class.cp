// Source: bun-v1.5.0 src/js_parser/lower/lower_class.rs | Eco: bun-only

/// Lowers TypeScript's class features (parameter properties, `useDefineForClassFields: false`,
/// experimental decorators), undecorated `accessor`, `super()` call splitting/shimming, and
/// constructor-shadowing avoidance (`"@init"` method + `static {}` capture/delete).

pub fn LowerClass(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);

        // ====================================================================
        // Temp Symbol & Expression Helpers
        // ====================================================================

        pub static fn newTempRef(p: *P, base_name: []const u8): Ref {
            const id = g_lower_class_temp_counter;
            g_lower_class_temp_counter += 1;
            const sym_name = std.fmt.allocPrint(p.allocator, "{s}_{d}", .{ base_name, id }) catch unreachable;
            const sym_ref = p.newSymbol(.other, sym_name) catch unreachable;
            p.recordDeclaredSymbol(sym_ref) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, sym_ref));
            return sym_ref;
        }

        pub static fn tempDeclKind(p: *P): S.Local.Kind {
            return if (p.fn_or_arrow_data_visit.is_inside_loop) .k_let else .k_var;
        }

        pub static fn makeTempDeclsStmt(p: *P, refs: []const Ref, loc: logger.Loc): Stmt? {
            if (refs.len == 0) return null;
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, refs.len));
            let i: usize = 0;
            while (i < refs.len) : (i += 1) {
                decls[i] = G.Decl{
                    binding: p.b(B.Identifier{ @"ref": refs[i] }, loc),
                    value: null,
                };
            }
            return p.s(S.Local{
                kind: tempDeclKind(p),
                decls: Decl.List.fromOwnedSlice(decls),
            }, loc);
        }

        static fn scopeHasOwnStmts(p: *P): bool {
            let cur: (*js_ast.Scope)? = p.current_scope;
            while (sc := cur) {
                if (sc.kind == .function_args) return false;
                if (sc.kind == .class_body && sc.forbid_arguments) return false;
                if (sc.kind == .entry || sc.kind == .function_body) return true;
                cur = sc.parent;
            }
            return false;
        }

        /// Wrap an anonymous function or class with `({ _: 0, [key]: val })[key]`
        /// so JS natively applies SetFunctionName (and survives a second transpile pass).
        pub static fn keepNameExpr(p: *P, val: Expr, key_expr: Expr, loc: logger.Loc): Expr {
            const name_key: Expr = if (key_expr.data == .e_private_identifier)
                p.newExpr(E.String.initReEncodeUTF8(p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name, p.allocator), loc)
            else
                key_expr;
            let props = bun.handleOom(p.allocator.alloc(G.Property, 2));
            props[0] = G.Property{
                key: p.newExpr(E.String{ data: "_" }, loc),
                value: p.newExpr(E.Number{ value: 0 }, loc),
            };
            props[1] = G.Property{
                key: name_key,
                value: val,
                flags: Flags.Property.init({ is_computed: true }),
            };
            const obj = p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, loc);
            return p.newExpr(E.Index{ target: obj, index: name_key }, loc);
        }

        /// Capture a computed key once as a property key via `Reflect.ownKeys({ [key]: 0 })[0]`
        /// when `Reflect` is unbound in scope.
        pub static fn captureComputedKeyExpr(p: *P, key: Expr, loc: logger.Loc): Expr {
            const refl_res = p.findSymbol(loc, "Reflect") catch return key;
            if (p.symbols.items[refl_res.ref.innerIndex()].kind != .unbound) return key;
            let props = bun.handleOom(p.allocator.alloc(G.Property, 1));
            props[0] = G.Property{
                key: key,
                value: p.newExpr(E.Number{ value: 0 }, loc),
                flags: Flags.Property.init({ is_computed: true }),
            };
            const holder = p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, loc);
            let args = bun.handleOom(p.allocator.alloc(Expr, 1));
            args[0] = holder;
            const own_keys = p.newExpr(E.Call{
                target: p.newExpr(E.Dot{
                    target: p.newExpr(E.Identifier{ @"ref": refl_res.ref }, loc),
                    name: "ownKeys",
                    name_loc: loc,
                }, loc),
                args: ExprNodeList.fromOwnedSlice(args),
            }, loc);
            return p.newExpr(E.Index{ target: own_keys, index: p.newExpr(E.Number{ value: 0 }, loc) }, loc);
        }

        /// Emit temp declarations for a class expression either into `p.nearest_stmt_list`
        /// or by wrapping the class expression in an arrow IIFE `((_init_fn) => (cls_expr))()`.
        pub static fn wrapClassExprWithTemps(
            p: *P,
            cls_expr: Expr,
            temp_refs: []const Ref,
            name_from_context: ([]const u8)?,
            is_anonymous: bool,
            loc: logger.Loc,
        ): Expr {
            if (temp_refs.len == 0) return cls_expr;
            const can_hoist = scopeHasOwnStmts(p) && !p.fn_or_arrow_data_visit.is_in_loop_head && p.nearest_stmt_list != null;
            if (can_hoist) {
                if (stmt_list := p.nearest_stmt_list) {
                    if (decl_stmt := makeTempDeclsStmt(p, temp_refs, loc)) {
                        stmt_list.append(decl_stmt) catch unreachable;
                        return cls_expr;
                    }
                }
            }

            let inner = cls_expr;
            if (is_anonymous) {
                if (nfc := name_from_context) {
                    inner = keepNameExpr(p, inner, p.newExpr(E.String.initReEncodeUTF8(nfc, p.allocator), loc), loc);
                }
            }
            let args = bun.handleOom(p.allocator.alloc(G.Arg, temp_refs.len));
            let i: usize = 0;
            while (i < temp_refs.len) : (i += 1) {
                args[i] = G.Arg{ binding: p.b(B.Identifier{ @"ref": temp_refs[i] }, loc) };
            }
            let ret_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            ret_stmts[0] = p.s(S.Return{ value: inner }, loc);
            const arrow = p.newExpr(E.Arrow{
                args: args,
                body: { loc: loc, stmts: ret_stmts },
                prefer_expr: true,
            }, loc);
            return p.newExpr(E.Call{ target: arrow, args: ExprNodeList.empty }, loc);
        }

        // ====================================================================
        // Constructor Shadowing Detection & `"@init"` Method Extraction
        // ====================================================================

        static fn collectUsedNamesInExpr(p: *P, expr: Expr, names: *ListManaged([]const u8)) {
            switch (expr.data) {
                .e_identifier e_id => {
                    const sym = p.symbols.items[e_id.ref.innerIndex()];
                    names.append(sym.original_name) catch unreachable;
                    if (alias := sym.namespace_alias) {
                        names.append(p.symbols.items[alias.namespace_ref.innerIndex()].original_name) catch unreachable;
                    }
                },
                .e_call e_call => {
                    collectUsedNamesInExpr(p, e_call.target, names);
                    let i: usize = 0;
                    while (i < e_call.args.len) : (i += 1) {
                        collectUsedNamesInExpr(p, e_call.args.ptr[i], names);
                    }
                },
                .e_new e_new => {
                    collectUsedNamesInExpr(p, e_new.target, names);
                    let i: usize = 0;
                    while (i < e_new.args.len) : (i += 1) {
                        collectUsedNamesInExpr(p, e_new.args.ptr[i], names);
                    }
                },
                .e_binary e_bin => {
                    collectUsedNamesInExpr(p, e_bin.left, names);
                    collectUsedNamesInExpr(p, e_bin.right, names);
                },
                .e_unary e_un => {
                    collectUsedNamesInExpr(p, e_un.value, names);
                },
                .e_if e_if => {
                    collectUsedNamesInExpr(p, e_if.test_, names);
                    collectUsedNamesInExpr(p, e_if.yes, names);
                    collectUsedNamesInExpr(p, e_if.no, names);
                },
                .e_dot e_dot => {
                    collectUsedNamesInExpr(p, e_dot.target, names);
                },
                .e_index e_idx => {
                    collectUsedNamesInExpr(p, e_idx.target, names);
                    collectUsedNamesInExpr(p, e_idx.index, names);
                },
                .e_array e_arr => {
                    let i: usize = 0;
                    while (i < e_arr.items.len) : (i += 1) {
                        collectUsedNamesInExpr(p, e_arr.items.ptr[i], names);
                    }
                },
                .e_object e_obj => {
                    let i: usize = 0;
                    while (i < e_obj.properties.len) : (i += 1) {
                        const prop = e_obj.properties.ptr[i];
                        if (prop.flags.contains(.is_computed)) {
                            if (k := prop.key) collectUsedNamesInExpr(p, k, names);
                        }
                        if (v := prop.value) collectUsedNamesInExpr(p, v, names);
                        if (init_v := prop.initializer) collectUsedNamesInExpr(p, init_v, names);
                    }
                },
                .e_spread e_sp => {
                    collectUsedNamesInExpr(p, e_sp.value, names);
                },
                .e_await e_aw => {
                    collectUsedNamesInExpr(p, e_aw.value, names);
                },
                .e_yield e_yd => {
                    if (v := e_yd.value) collectUsedNamesInExpr(p, v, names);
                },
                .e_template e_tpl => {
                    if (tag := e_tpl.tag) collectUsedNamesInExpr(p, tag, names);
                    let i: usize = 0;
                    while (i < e_tpl.parts.len) : (i += 1) {
                        collectUsedNamesInExpr(p, e_tpl.parts[i].value, names);
                    }
                },
                .e_arrow e_arrow => {
                    for (arg of e_arrow.args) {
                        if (def := arg.default) collectUsedNamesInExpr(p, def, names);
                    }
                    collectUsedNamesInStmts(p, e_arrow.body.stmts, names);
                },
                .e_function e_fn => {
                    for (arg of e_fn.func.args) {
                        if (def := arg.default) collectUsedNamesInExpr(p, def, names);
                    }
                    collectUsedNamesInStmts(p, e_fn.func.body.stmts, names);
                },
                .e_class e_cls => {
                    if (ext := e_cls.@"extends") collectUsedNamesInExpr(p, ext, names);
                    for (prop of e_cls.properties) {
                        if (prop.flags.contains(.is_computed)) {
                            if (k := prop.key) collectUsedNamesInExpr(p, k, names);
                        }
                        if (v := prop.value) collectUsedNamesInExpr(p, v, names);
                        if (init_v := prop.initializer) collectUsedNamesInExpr(p, init_v, names);
                        if (sb := prop.class_static_block) collectUsedNamesInStmts(p, sb.stmts.slice(), names);
                    }
                },
                .e_inlined_enum e_enum => {
                    collectUsedNamesInExpr(p, e_enum.value, names);
                },
                else => {},
            }
        }

        static fn collectUsedNamesInStmt(p: *P, stmt: Stmt, names: *ListManaged([]const u8)) {
            switch (stmt.data) {
                .s_block s_blk => collectUsedNamesInStmts(p, s_blk.stmts, names),
                .s_expr s_ex => collectUsedNamesInExpr(p, s_ex.value, names),
                .s_return s_ret => {
                    if (v := s_ret.value) collectUsedNamesInExpr(p, v, names);
                },
                .s_throw s_th => collectUsedNamesInExpr(p, s_th.value, names),
                .s_if s_if => {
                    collectUsedNamesInExpr(p, s_if.test_, names);
                    collectUsedNamesInStmt(p, s_if.yes, names);
                    if (no_s := s_if.no) collectUsedNamesInStmt(p, no_s, names);
                },
                .s_while s_w => {
                    collectUsedNamesInExpr(p, s_w.test_, names);
                    collectUsedNamesInStmt(p, s_w.body, names);
                },
                .s_do_while s_dw => {
                    collectUsedNamesInStmt(p, s_dw.body, names);
                    collectUsedNamesInExpr(p, s_dw.test_, names);
                },
                .s_for s_for => {
                    if (init_s := s_for.init) collectUsedNamesInStmt(p, init_s, names);
                    if (t := s_for.test_) collectUsedNamesInExpr(p, t, names);
                    if (u := s_for.update) collectUsedNamesInExpr(p, u, names);
                    collectUsedNamesInStmt(p, s_for.body, names);
                },
                .s_for_in s_fi => {
                    collectUsedNamesInStmt(p, s_fi.init, names);
                    collectUsedNamesInExpr(p, s_fi.value, names);
                    collectUsedNamesInStmt(p, s_fi.body, names);
                },
                .s_for_of s_fo => {
                    collectUsedNamesInStmt(p, s_fo.init, names);
                    collectUsedNamesInExpr(p, s_fo.value, names);
                    collectUsedNamesInStmt(p, s_fo.body, names);
                },
                .s_local s_loc => {
                    let i: usize = 0;
                    while (i < s_loc.decls.len) : (i += 1) {
                        if (v := s_loc.decls.ptr[i].value) collectUsedNamesInExpr(p, v, names);
                    }
                },
                .s_try s_try => {
                    collectUsedNamesInStmts(p, s_try.body, names);
                    if (c := s_try.catch_) collectUsedNamesInStmts(p, c.body, names);
                    if (f := s_try.finally) collectUsedNamesInStmts(p, f.stmts, names);
                },
                .s_switch s_sw => {
                    collectUsedNamesInExpr(p, s_sw.test_, names);
                    let i: usize = 0;
                    while (i < s_sw.cases.len) : (i += 1) {
                        if (v := s_sw.cases[i].value) collectUsedNamesInExpr(p, v, names);
                        collectUsedNamesInStmts(p, s_sw.cases[i].body, names);
                    }
                },
                else => {},
            }
        }

        static fn collectUsedNamesInStmts(p: *P, stmts: []const Stmt, names: *ListManaged([]const u8)) {
            for (st of stmts) {
                collectUsedNamesInStmt(p, st, names);
            }
        }

        static fn scopeContainsName(scope: *js_ast.Scope, name: []const u8): bool {
            const hash = js_ast.Scope.getMemberHash(name);
            return scope.getMemberWithHash(name, hash) != null;
        }

        static fn bindingContainsName(p: *P, binding: js_ast.Binding, name: []const u8): bool {
            switch (binding.data) {
                .b_identifier id => return std.mem.eql(u8, p.symbols.items[id.ref.innerIndex()].original_name, name),
                .b_array arr => {
                    for (item of arr.items) {
                        if (bindingContainsName(p, item.binding, name)) return true;
                    }
                    return false;
                },
                .b_object obj => {
                    for (prop of obj.properties) {
                        if (bindingContainsName(p, prop.value, name)) return true;
                    }
                    return false;
                },
                else => return false,
            }
        }

        /// Returns true if any identifier referenced by `member_stmts` is shadowed by a parameter
        /// or local variable declared in the constructor (and no renamer will separate them).
        pub static fn ctorShadowsNamesOfMembers(
            p: *P,
            ctor_func: *E.Function,
            ctor_scope: (*js_ast.Scope)?,
            member_stmts: []const Stmt,
        ): bool {
            if (p.options.features.minify_identifiers || p.options.bundle) return false;
            if (member_stmts.len == 0) return false;

            let used_names = ListManaged([]const u8).init(p.allocator);
            defer used_names.deinit();

            for (st of member_stmts) {
                if (st.data == .s_expr && st.data.s_expr.value.data == .e_binary && st.data.s_expr.value.data.e_binary.op == .bin_assign) {
                    const bin = st.data.s_expr.value.data.e_binary;
                    if (bin.left.data == .e_index) {
                        collectUsedNamesInExpr(p, bin.left.data.e_index.index, &used_names);
                    }
                    collectUsedNamesInExpr(p, bin.right, &used_names);
                } else {
                    collectUsedNamesInStmt(p, st, &used_names);
                }
            }

            if (used_names.items.len == 0) return false;

            for (sym_name of used_names.items) {
                // Only a computed key can use `arguments`, and a method has its own too.
                if (std.mem.eql(u8, sym_name, arguments_str)) continue;
                for (arg of ctor_func.func.args) {
                    if (bindingContainsName(p, arg.binding, sym_name)) return true;
                }
                if (args_sc := ctor_scope) {
                    if (scopeContainsName(args_sc, sym_name)) return true;
                    for (child_sc of args_sc.children.slice()) {
                        if (child_sc.kind == .function_body) {
                            if (scopeContainsName(child_sc, sym_name)) return true;
                        }
                    }
                }
            }
            return false;
        }

        /// Moves `member_stmts` into a temporary `"@init"()` method that is captured into `_init_fn`
        /// and deleted from `this.prototype` in a leading `static {}` block, returning `_init_fn.call(this);`.
        pub static fn moveInstanceMembersIntoMethod(
            p: *P,
            cls: *G.Class,
            member_stmts: []const Stmt,
            temp_refs: *ListManaged(Ref),
            loc: logger.Loc,
        ): Stmt {
            const init_fn_ref = newTempRef(p, "_init_fn");
            temp_refs.append(init_fn_ref) catch unreachable;

            const copied_stmts = bun.handleOom(p.allocator.alloc(Stmt, member_stmts.len));
            @memcpy(copied_stmts, member_stmts);

            const init_method = G.Property{
                kind: .normal,
                flags: Flags.Property.init({ is_method: true }),
                key: p.newExpr(E.String{ data: "@init" }, loc),
                value: p.newExpr(E.Function{
                    func: G.Fn{
                        body: { loc: loc, stmts: copied_stmts },
                    },
                }, loc),
            };

            const proto_init_1 = p.newExpr(E.Index{
                target: p.newExpr(E.Dot{
                    target: p.newExpr(std.mem.zeroes(E.This), loc),
                    name: "prototype",
                    name_loc: loc,
                }, loc),
                index: p.newExpr(E.String{ data: "@init" }, loc),
            }, loc);
            const proto_init_2 = p.newExpr(E.Index{
                target: p.newExpr(E.Dot{
                    target: p.newExpr(std.mem.zeroes(E.This), loc),
                    name: "prototype",
                    name_loc: loc,
                }, loc),
                index: p.newExpr(E.String{ data: "@init" }, loc),
            }, loc);

            p.recordUsage(init_fn_ref);
            let sb_stmts = bun.handleOom(p.allocator.alloc(Stmt, 2));
            sb_stmts[0] = Stmt.assign(p.newExpr(E.Identifier{ @"ref": init_fn_ref }, loc), proto_init_1);
            sb_stmts[1] = p.s(S.SExpr{
                value: p.newExpr(E.Unary{
                    op: .un_delete,
                    value: proto_init_2,
                    flags: { was_originally_delete_of_identifier_or_property_access: true },
                }, loc),
            }, loc);
            const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
            sb.* = G.ClassStaticBlock{
                loc: loc,
                stmts: bun.BabyList(Stmt).fromOwnedSlice(sb_stmts),
            };
            const static_blk = G.Property{
                kind: .class_static_block,
                flags: Flags.Property.init({ is_static: true }),
                class_static_block: sb,
            };

            let props = ListManaged(G.Property).initCapacity(p.allocator, cls.properties.len + 2) catch unreachable;
            props.appendAssumeCapacity(static_blk);
            props.appendSliceAssumeCapacity(cls.properties);
            props.appendAssumeCapacity(init_method);
            cls.properties = props.items;

            p.recordUsage(init_fn_ref);
            let call_args = bun.handleOom(p.allocator.alloc(Expr, 1));
            call_args[0] = p.newExpr(std.mem.zeroes(E.This), loc);
            const call_expr = p.newExpr(E.Call{
                target: p.newExpr(E.Dot{
                    target: p.newExpr(E.Identifier{ @"ref": init_fn_ref }, loc),
                    name: "call",
                    name_loc: loc,
                }, loc),
                args: ExprNodeList.fromOwnedSlice(call_args),
            }, loc);
            return p.s(S.SExpr{ value: call_expr }, loc);
        }

        // ====================================================================
        // Super Call Counting, Splitting & Shimming
        // ====================================================================

        pub static fn countSuperCallsInExpr(expr: Expr): usize {
            let count: usize = 0;
            switch (expr.data) {
                .e_call e_call => {
                    if (e_call.target.data == .e_super) {
                        count += 1;
                    } else {
                        count += countSuperCallsInExpr(e_call.target);
                    }
                    let i: usize = 0;
                    while (i < e_call.args.len) : (i += 1) {
                        count += countSuperCallsInExpr(e_call.args.ptr[i]);
                    }
                },
                .e_new e_new => {
                    count += countSuperCallsInExpr(e_new.target);
                    let i: usize = 0;
                    while (i < e_new.args.len) : (i += 1) {
                        count += countSuperCallsInExpr(e_new.args.ptr[i]);
                    }
                },
                .e_binary e_bin => {
                    count += countSuperCallsInExpr(e_bin.left);
                    count += countSuperCallsInExpr(e_bin.right);
                },
                .e_unary e_un => {
                    count += countSuperCallsInExpr(e_un.value);
                },
                .e_if e_if => {
                    count += countSuperCallsInExpr(e_if.test_);
                    count += countSuperCallsInExpr(e_if.yes);
                    count += countSuperCallsInExpr(e_if.no);
                },
                .e_dot e_dot => {
                    count += countSuperCallsInExpr(e_dot.target);
                },
                .e_index e_idx => {
                    count += countSuperCallsInExpr(e_idx.target);
                    count += countSuperCallsInExpr(e_idx.index);
                },
                .e_array e_arr => {
                    let i: usize = 0;
                    while (i < e_arr.items.len) : (i += 1) {
                        count += countSuperCallsInExpr(e_arr.items.ptr[i]);
                    }
                },
                .e_object e_obj => {
                    let i: usize = 0;
                    while (i < e_obj.properties.len) : (i += 1) {
                        const prop = e_obj.properties.ptr[i];
                        if (k := prop.key) count += countSuperCallsInExpr(k);
                        if (v := prop.value) count += countSuperCallsInExpr(v);
                        if (init_v := prop.initializer) count += countSuperCallsInExpr(init_v);
                    }
                },
                .e_class e_cls => {
                    // Computed keys and extends clause evaluate in the outer constructor's scope,
                    // while method bodies and field initializers have their own `super`.
                    if (ext := e_cls.@"extends") count += countSuperCallsInExpr(ext);
                    for (prop of e_cls.properties) {
                        if (prop.flags.contains(.is_computed)) {
                            if (k := prop.key) count += countSuperCallsInExpr(k);
                        }
                    }
                },
                .e_spread e_sp => {
                    count += countSuperCallsInExpr(e_sp.value);
                },
                .e_await e_aw => {
                    count += countSuperCallsInExpr(e_aw.value);
                },
                .e_yield e_yd => {
                    if (v := e_yd.value) count += countSuperCallsInExpr(v);
                },
                .e_template e_tpl => {
                    if (tag := e_tpl.tag) count += countSuperCallsInExpr(tag);
                    let i: usize = 0;
                    while (i < e_tpl.parts.len) : (i += 1) {
                        count += countSuperCallsInExpr(e_tpl.parts[i].value);
                    }
                },
                .e_arrow e_arrow => {
                    for (arg of e_arrow.args) {
                        if (def := arg.default) count += countSuperCallsInExpr(def);
                    }
                    count += countSuperCallsInStmts(e_arrow.body.stmts);
                },
                else => {},
            }
            return count;
        }

        pub static fn countSuperCallsInStmt(stmt: Stmt): usize {
            let count: usize = 0;
            switch (stmt.data) {
                .s_block s_blk => count += countSuperCallsInStmts(s_blk.stmts),
                .s_expr s_ex => count += countSuperCallsInExpr(s_ex.value),
                .s_if s_if => {
                    count += countSuperCallsInExpr(s_if.test_);
                    count += countSuperCallsInStmt(s_if.yes);
                    if (no_s := s_if.no) count += countSuperCallsInStmt(no_s);
                },
                .s_for s_for => {
                    if (init_s := s_for.init) count += countSuperCallsInStmt(init_s);
                    if (t := s_for.test_) count += countSuperCallsInExpr(t);
                    if (u := s_for.update) count += countSuperCallsInExpr(u);
                    count += countSuperCallsInStmt(s_for.body);
                },
                .s_for_in s_fi => {
                    count += countSuperCallsInStmt(s_fi.init);
                    count += countSuperCallsInExpr(s_fi.value);
                    count += countSuperCallsInStmt(s_fi.body);
                },
                .s_for_of s_fo => {
                    count += countSuperCallsInStmt(s_fo.init);
                    count += countSuperCallsInExpr(s_fo.value);
                    count += countSuperCallsInStmt(s_fo.body);
                },
                .s_while s_w => {
                    count += countSuperCallsInExpr(s_w.test_);
                    count += countSuperCallsInStmt(s_w.body);
                },
                .s_do_while s_dw => {
                    count += countSuperCallsInStmt(s_dw.body);
                    count += countSuperCallsInExpr(s_dw.test_);
                },
                .s_with s_wi => {
                    count += countSuperCallsInExpr(s_wi.value);
                    count += countSuperCallsInStmt(s_wi.body);
                },
                .s_label s_lb => count += countSuperCallsInStmt(s_lb.stmt),
                .s_return s_ret => {
                    if (v := s_ret.value) count += countSuperCallsInExpr(v);
                },
                .s_throw s_th => count += countSuperCallsInExpr(s_th.value),
                .s_local s_loc => {
                    let i: usize = 0;
                    while (i < s_loc.decls.len) : (i += 1) {
                        if (v := s_loc.decls.ptr[i].value) count += countSuperCallsInExpr(v);
                    }
                },
                .s_try s_try => {
                    count += countSuperCallsInStmts(s_try.body);
                    if (c := s_try.catch_) count += countSuperCallsInStmts(c.body);
                    if (f := s_try.finally) count += countSuperCallsInStmts(f.stmts);
                },
                .s_switch s_sw => {
                    count += countSuperCallsInExpr(s_sw.test_);
                    let i: usize = 0;
                    while (i < s_sw.cases.len) : (i += 1) {
                        if (v := s_sw.cases[i].value) count += countSuperCallsInExpr(v);
                        count += countSuperCallsInStmts(s_sw.cases[i].body);
                    }
                },
                .s_class s_cls => {
                    if (ext := s_cls.class.@"extends") count += countSuperCallsInExpr(ext);
                    for (prop of s_cls.class.properties) {
                        if (prop.flags.contains(.is_computed)) {
                            if (k := prop.key) count += countSuperCallsInExpr(k);
                        }
                    }
                },
                else => {},
            }
            return count;
        }

        pub static fn countSuperCallsInStmts(stmts: []const Stmt): usize {
            let count: usize = 0;
            for (st of stmts) {
                count += countSuperCallsInStmt(st);
            }
            return count;
        }

        pub static fn replaceSuperCallsInExpr(expr: *Expr, super_ref: Ref, p: *P) {
            switch (expr.data) {
                .e_call e_call => {
                    if (e_call.target.data == .e_super) {
                        p.recordUsage(super_ref);
                        e_call.target = Expr.initIdentifier(super_ref, e_call.target.loc);
                    } else {
                        replaceSuperCallsInExpr(&e_call.target, super_ref, p);
                    }
                    let i: usize = 0;
                    while (i < e_call.args.len) : (i += 1) {
                        replaceSuperCallsInExpr(&e_call.args.ptr[i], super_ref, p);
                    }
                },
                .e_new e_new => {
                    replaceSuperCallsInExpr(&e_new.target, super_ref, p);
                    let i: usize = 0;
                    while (i < e_new.args.len) : (i += 1) {
                        replaceSuperCallsInExpr(&e_new.args.ptr[i], super_ref, p);
                    }
                },
                .e_binary e_bin => {
                    replaceSuperCallsInExpr(&e_bin.left, super_ref, p);
                    replaceSuperCallsInExpr(&e_bin.right, super_ref, p);
                },
                .e_unary e_un => {
                    replaceSuperCallsInExpr(&e_un.value, super_ref, p);
                },
                .e_if e_if => {
                    replaceSuperCallsInExpr(&e_if.test_, super_ref, p);
                    replaceSuperCallsInExpr(&e_if.yes, super_ref, p);
                    replaceSuperCallsInExpr(&e_if.no, super_ref, p);
                },
                .e_dot e_dot => {
                    replaceSuperCallsInExpr(&e_dot.target, super_ref, p);
                },
                .e_index e_idx => {
                    replaceSuperCallsInExpr(&e_idx.target, super_ref, p);
                    replaceSuperCallsInExpr(&e_idx.index, super_ref, p);
                },
                .e_array e_arr => {
                    let i: usize = 0;
                    while (i < e_arr.items.len) : (i += 1) {
                        replaceSuperCallsInExpr(&e_arr.items.ptr[i], super_ref, p);
                    }
                },
                .e_object e_obj => {
                    let i: usize = 0;
                    while (i < e_obj.properties.len) : (i += 1) {
                        const prop = &e_obj.properties.ptr[i];
                        if (prop.key != null) replaceSuperCallsInExpr(&prop.key.?, super_ref, p);
                        if (prop.value != null) replaceSuperCallsInExpr(&prop.value.?, super_ref, p);
                        if (prop.initializer != null) replaceSuperCallsInExpr(&prop.initializer.?, super_ref, p);
                    }
                },
                .e_class e_cls => {
                    if (e_cls.@"extends" != null) replaceSuperCallsInExpr(&e_cls.@"extends".?, super_ref, p);
                    for (*prop of e_cls.properties) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) {
                            replaceSuperCallsInExpr(&prop.key.?, super_ref, p);
                        }
                    }
                },
                .e_spread e_sp => {
                    replaceSuperCallsInExpr(&e_sp.value, super_ref, p);
                },
                .e_await e_aw => {
                    replaceSuperCallsInExpr(&e_aw.value, super_ref, p);
                },
                .e_yield e_yd => {
                    if (e_yd.value != null) replaceSuperCallsInExpr(&e_yd.value.?, super_ref, p);
                },
                .e_template e_tpl => {
                    if (e_tpl.tag != null) replaceSuperCallsInExpr(&e_tpl.tag.?, super_ref, p);
                    let i: usize = 0;
                    while (i < e_tpl.parts.len) : (i += 1) {
                        replaceSuperCallsInExpr(&e_tpl.parts[i].value, super_ref, p);
                    }
                },
                .e_arrow e_arrow => {
                    for (*arg of e_arrow.args) {
                        if (arg.default != null) replaceSuperCallsInExpr(&arg.default.?, super_ref, p);
                    }
                    replaceSuperCallsInStmts(e_arrow.body.stmts, super_ref, p);
                },
                else => {},
            }
        }

        pub static fn replaceSuperCallsInStmt(stmt: *Stmt, super_ref: Ref, p: *P) {
            switch (stmt.data) {
                .s_block s_blk => replaceSuperCallsInStmts(s_blk.stmts, super_ref, p),
                .s_expr s_ex => replaceSuperCallsInExpr(&s_ex.value, super_ref, p),
                .s_if s_if => {
                    replaceSuperCallsInExpr(&s_if.test_, super_ref, p);
                    replaceSuperCallsInStmt(&s_if.yes, super_ref, p);
                    if (s_if.no != null) replaceSuperCallsInStmt(&s_if.no.?, super_ref, p);
                },
                .s_for s_for => {
                    if (s_for.init != null) replaceSuperCallsInStmt(&s_for.init.?, super_ref, p);
                    if (s_for.test_ != null) replaceSuperCallsInExpr(&s_for.test_.?, super_ref, p);
                    if (s_for.update != null) replaceSuperCallsInExpr(&s_for.update.?, super_ref, p);
                    replaceSuperCallsInStmt(&s_for.body, super_ref, p);
                },
                .s_for_in s_fi => {
                    replaceSuperCallsInStmt(&s_fi.init, super_ref, p);
                    replaceSuperCallsInExpr(&s_fi.value, super_ref, p);
                    replaceSuperCallsInStmt(&s_fi.body, super_ref, p);
                },
                .s_for_of s_fo => {
                    replaceSuperCallsInStmt(&s_fo.init, super_ref, p);
                    replaceSuperCallsInExpr(&s_fo.value, super_ref, p);
                    replaceSuperCallsInStmt(&s_fo.body, super_ref, p);
                },
                .s_while s_w => {
                    replaceSuperCallsInExpr(&s_w.test_, super_ref, p);
                    replaceSuperCallsInStmt(&s_w.body, super_ref, p);
                },
                .s_do_while s_dw => {
                    replaceSuperCallsInStmt(&s_dw.body, super_ref, p);
                    replaceSuperCallsInExpr(&s_dw.test_, super_ref, p);
                },
                .s_with s_wi => {
                    replaceSuperCallsInExpr(&s_wi.value, super_ref, p);
                    replaceSuperCallsInStmt(&s_wi.body, super_ref, p);
                },
                .s_label s_lb => replaceSuperCallsInStmt(&s_lb.stmt, super_ref, p),
                .s_return s_ret => {
                    if (s_ret.value != null) replaceSuperCallsInExpr(&s_ret.value.?, super_ref, p);
                },
                .s_throw s_th => replaceSuperCallsInExpr(&s_th.value, super_ref, p),
                .s_local s_loc => {
                    let i: usize = 0;
                    while (i < s_loc.decls.len) : (i += 1) {
                        const decl = &s_loc.decls.ptr[i];
                        if (decl.value != null) replaceSuperCallsInExpr(&decl.value.?, super_ref, p);
                    }
                },
                .s_try s_try => {
                    replaceSuperCallsInStmts(s_try.body, super_ref, p);
                    if (s_try.catch_ != null) replaceSuperCallsInStmts(s_try.catch_.?.body, super_ref, p);
                    if (s_try.finally != null) replaceSuperCallsInStmts(s_try.finally.?.stmts, super_ref, p);
                },
                .s_switch s_sw => {
                    replaceSuperCallsInExpr(&s_sw.test_, super_ref, p);
                    let i: usize = 0;
                    while (i < s_sw.cases.len) : (i += 1) {
                        if (s_sw.cases[i].value != null) replaceSuperCallsInExpr(&s_sw.cases[i].value.?, super_ref, p);
                        replaceSuperCallsInStmts(s_sw.cases[i].body, super_ref, p);
                    }
                },
                .s_class s_cls => {
                    if (s_cls.class.@"extends" != null) replaceSuperCallsInExpr(&s_cls.class.@"extends".?, super_ref, p);
                    for (*prop of s_cls.class.properties) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) {
                            replaceSuperCallsInExpr(&prop.key.?, super_ref, p);
                        }
                    }
                },
                else => {},
            }
        }

        pub static fn replaceSuperCallsInStmts(stmts: []Stmt, super_ref: Ref, p: *P) {
            let i: usize = 0;
            while (i < stmts.len) : (i += 1) {
                replaceSuperCallsInStmt(&stmts[i], super_ref, p);
            }
        }

        static fn joinAllWithComma(p: *P, exprs: []const Expr): Expr {
            if (exprs.len == 0) return p.newExpr(std.mem.zeroes(E.Missing), logger.Loc.Empty);
            let acc = exprs[0];
            for (expr of exprs[1..]) {
                acc = p.newExpr(E.Binary{ op: .bin_comma, left: acc, right: expr }, acc.loc);
            }
            return acc;
        }

        /// Attempts to split a single top-level statement containing a comma-chained `super(...)` call:
        /// e.g. `return a(), super(1), b()` => `a(); super(1); <insert_stmts>; return b();`
        static fn trySplitTopLevelSuperCall(p: *P, body_stmts: *ListManaged(Stmt), insert_stmts: []const Stmt): bool {
            let i: usize = 0;
            while (i < body_stmts.items.len) : (i += 1) {
                let stmt = body_stmts.items[i];
                let expr_ptr: (*Expr)? = null;
                let is_value_used = false;
                let is_s_expr = false;
                let s_for_ptr: (*S.For)? = null;

                switch (stmt.data) {
                    .s_expr s => { expr_ptr = &s.value; is_s_expr = true; },
                    .s_return s => {
                        if (s.value == null) continue;
                        expr_ptr = &s.value.?;
                        is_value_used = true;
                    },
                    .s_throw s => { expr_ptr = &s.value; is_value_used = true; },
                    .s_if s => { expr_ptr = &s.test_; is_value_used = true; },
                    .s_switch s => { expr_ptr = &s.test_; is_value_used = true; },
                    .s_for s => {
                        if (s.init != null && s.init.?.data == .s_expr) {
                            expr_ptr = &s.init.?.data.s_expr.value;
                            s_for_ptr = s;
                        } else continue;
                    },
                    else => continue,
                }

                const target_expr_ptr = expr_ptr.?;
                let before_exprs = ListManaged(Expr).init(p.allocator);
                defer before_exprs.deinit();
                let rest = ListManaged(Expr).init(p.allocator);
                defer rest.deinit();

                let next = target_expr_ptr.*;
                let found_super = false;
                while (true) {
                    if (next.data == .e_binary && next.data.e_binary.op == .bin_comma) {
                        rest.append(next.data.e_binary.right) catch unreachable;
                        next = next.data.e_binary.left;
                        continue;
                    }
                    if (next.data == .e_call && next.data.e_call.target.data == .e_super) {
                        found_super = true;
                        break;
                    }
                    if (rest.items.len > 0) {
                        before_exprs.append(next) catch unreachable;
                        next = rest.pop().?;
                    } else {
                        break;
                    }
                }

                if (!found_super) continue;
                if (rest.items.len == 0 && is_value_used) return false;

                // Reverse `rest` back to evaluation order
                std.mem.reverse(Expr, rest.items);

                let replacement = ListManaged(Stmt).initCapacity(p.allocator, insert_stmts.len + 3) catch unreachable;
                defer replacement.deinit();

                if (before_exprs.items.len > 0) {
                    const before_expr = joinAllWithComma(p, before_exprs.items);
                    replacement.appendAssumeCapacity(p.s(S.SExpr{ value: before_expr }, before_expr.loc));
                }
                replacement.appendAssumeCapacity(p.s(S.SExpr{ value: next }, next.loc));
                replacement.appendSliceAssumeCapacity(insert_stmts);

                if (rest.items.len > 0) {
                    target_expr_ptr.* = joinAllWithComma(p, rest.items);
                    if (is_s_expr) stmt.loc = rest.items[0].loc;
                    replacement.appendAssumeCapacity(stmt);
                } else if (is_s_expr) {
                    // Nothing left after `super()` in expression statement
                } else if (for_node := s_for_ptr) {
                    for_node.init = null;
                    replacement.appendAssumeCapacity(stmt);
                } else {
                    replacement.appendAssumeCapacity(stmt);
                }

                // Replace `body_stmts.items[i]` with `replacement.items`
                let rebuilt = ListManaged(Stmt).initCapacity(p.allocator, body_stmts.items.len - 1 + replacement.items.len) catch unreachable;
                rebuilt.appendSliceAssumeCapacity(body_stmts.items[0..i]);
                rebuilt.appendSliceAssumeCapacity(replacement.items);
                rebuilt.appendSliceAssumeCapacity(body_stmts.items[i + 1..]);
                body_stmts.* = rebuilt;
                return true;
            }
            return false;
        }

        /// Inserts `insert_stmts` into `ctor_func`'s body after directives (when there is no `super()`
        /// call), after a single top-level `super()` call (splitting comma expressions if needed),
        /// or via a `var __super = (...__args) => { super(...__args); <insert_stmts>; return this; }` shim.
        pub static fn insertStmtsAfterSuperCall(
            p: *P,
            ctor_func: *E.Function,
            has_extends: bool,
            insert_stmts: []const Stmt,
        ) {
            if (insert_stmts.len == 0) return;

            let constructor_stmts = ListManaged(Stmt).fromOwnedSlice(p.allocator, ctor_func.func.body.stmts);
            if (!has_extends) {
                let dir_i: usize = 0;
                while (dir_i < constructor_stmts.items.len && constructor_stmts.items[dir_i].data == .s_directive) : (dir_i += 1) {}
                constructor_stmts.insertSlice(dir_i, insert_stmts) catch unreachable;
                ctor_func.func.body.stmts = constructor_stmts.items;
                return;
            }

            const super_call_count = countSuperCallsInStmts(constructor_stmts.items);
            if (super_call_count == 0) {
                let dir_i: usize = 0;
                while (dir_i < constructor_stmts.items.len && constructor_stmts.items[dir_i].data == .s_directive) : (dir_i += 1) {}
                constructor_stmts.insertSlice(dir_i, insert_stmts) catch unreachable;
                ctor_func.func.body.stmts = constructor_stmts.items;
                return;
            }

            if (super_call_count == 1 && trySplitTopLevelSuperCall(p, &constructor_stmts, insert_stmts)) {
                ctor_func.func.body.stmts = constructor_stmts.items;
                return;
            }

            // Multiple or nested `super()` calls: emit `var __super = (...__args) => { super(...__args); ...; return this; }`
            const ctor_loc = ctor_func.func.body.loc;
            const super_ref = p.newSymbol(.other, "__super") catch unreachable;
            p.recordDeclaredSymbol(super_ref) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, super_ref));

            const args_ref = p.newSymbol(.other, "__args") catch unreachable;
            p.recordDeclaredSymbol(args_ref) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, args_ref));
            p.recordUsage(args_ref);

            replaceSuperCallsInStmts(constructor_stmts.items, super_ref, p);

            let shim_stmts = ListManaged(Stmt).initCapacity(p.allocator, insert_stmts.len + 2) catch unreachable;
            const super_target = p.newExpr(std.mem.zeroes(E.Super), ctor_loc);
            const spread_args = p.newExpr(E.Spread{ value: Expr.initIdentifier(args_ref, ctor_loc) }, ctor_loc);
            const super_call_args = bun.handleOom(ExprNodeList.initOne(p.allocator, spread_args));
            shim_stmts.appendAssumeCapacity(p.s(S.SExpr{
                value: p.newExpr(E.Call{ target: super_target, args: super_call_args }, ctor_loc),
            }, ctor_loc));
            shim_stmts.appendSliceAssumeCapacity(insert_stmts);
            shim_stmts.appendAssumeCapacity(p.s(S.Return{
                value: p.newExpr(std.mem.zeroes(E.This), ctor_loc),
            }, ctor_loc));

            let shim_args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
            shim_args[0] = G.Arg{ binding: p.b(B.Identifier{ @"ref": args_ref }, ctor_loc) };

            const shim_arrow = p.newExpr(E.Arrow{
                args: shim_args,
                has_rest_arg: true,
                body: {
                    loc: ctor_loc,
                    stmts: shim_stmts.items,
                },
            }, ctor_loc);

            let shim_decls = ListManaged(G.Decl).initCapacity(p.allocator, 1) catch unreachable;
            shim_decls.appendAssumeCapacity(G.Decl{
                binding: p.b(B.Identifier{ @"ref": super_ref }, ctor_loc),
                value: shim_arrow,
            });
            const shim_local = p.s(S.Local{
                kind: .k_var,
                decls: Decl.List.moveFromList(&shim_decls),
            }, ctor_loc);

            let dir_i: usize = 0;
            while (dir_i < constructor_stmts.items.len && constructor_stmts.items[dir_i].data == .s_directive) : (dir_i += 1) {}
            constructor_stmts.insert(dir_i, shim_local) catch unreachable;
            ctor_func.func.body.stmts = constructor_stmts.items;
        }

        // ====================================================================
        // Class Field & Auto-Accessor Lowering (called from `visitClass`)
        // ====================================================================

        pub static fn hasComputedNonLiteralInstanceField(cls: *const G.Class): bool {
            for (prop of cls.properties) {
                if (prop.kind == .normal && !prop.flags.contains(.is_method) && !prop.flags.contains(.is_static) &&
                    prop.value == null && prop.flags.contains(.is_computed))
                {
                    if (key_expr := prop.key) {
                        if (key_expr.data != .e_string && key_expr.data != .e_number && key_expr.data != .e_big_int) {
                            return true;
                        }
                    } else {
                        return true;
                    }
                }
            }
            return false;
        }

        /// Lowers TypeScript parameter properties, `useDefineForClassFields: false` instance fields,
        /// and undecorated `accessor` fields in source order.
        pub static fn lowerClassBodyInVisit(
            p: *P,
            cls: *G.Class,
            constructor_function: *((*E.Function)?),
            ctor_scope: (*js_ast.Scope)?,
            temp_refs: *ListManaged(Ref),
        ) {
            if (comptime !parser_feature__typescript) return;

            const effective_use_define = p.options.use_define_for_class_fields ||
                cls.should_lower_standard_decorators ||
                hasComputedNonLiteralInstanceField(cls);

            // 1. Collect parameter property assignments (`this.x = x`) and (if `effective_use_define`) field declarations
            let param_assign_stmts = ListManaged(Stmt).init(p.allocator);
            if (constructor := constructor_function.*) {
                let to_add: usize = 0;
                for (arg of constructor.func.args) {
                    to_add += @intFromBool(arg.is_typescript_ctor_field && arg.binding.data == .b_identifier);
                }
                if (to_add > 0) {
                    let class_body = ListManaged(G.Property).fromOwnedSlice(p.allocator, cls.properties);
                    if (effective_use_define) {
                        class_body.ensureUnusedCapacity(to_add) catch unreachable;
                    }
                    let j: usize = 0;
                    for (arg of constructor.func.args) {
                        if (arg.is_typescript_ctor_field) {
                            switch (arg.binding.data) {
                                .b_identifier id => {
                                    const arg_symbol = p.symbols.items[id.ref.innerIndex()];
                                    const name = arg_symbol.original_name;
                                    const arg_ident = p.newExpr(E.Identifier{ @"ref": id.ref }, arg.binding.loc);
                                    param_assign_stmts.append(Stmt.assign(
                                        p.newExpr(E.Dot{
                                            target: p.newExpr(std.mem.zeroes(E.This), arg.binding.loc),
                                            name: name,
                                            name_loc: arg.binding.loc,
                                        }, arg.binding.loc),
                                        arg_ident,
                                    )) catch unreachable;

                                    if (effective_use_define) {
                                        class_body.items.len += 1;
                                        bun.copy(G.Property, class_body.items[j + 1..], class_body.items[j..class_body.items.len - 1]);
                                        const field_symbol_ref = p.declareSymbol(.other, arg.binding.loc, name) catch id.ref;
                                        field_symbol_ref.getSymbol(p.symbols.items).must_not_be_renamed = true;
                                        const field_ident = p.newExpr(E.Identifier{ @"ref": field_symbol_ref }, arg.binding.loc);
                                        class_body.items[j] = G.Property{ key: field_ident };
                                    }
                                    j += 1;
                                },
                                else => {},
                            }
                        }
                    }
                    if (effective_use_define) {
                        cls.properties = class_body.items;
                    }
                }
            }

            // 2. Lower instance fields (when `!effective_use_define`) and undecorated `accessor` fields
            //    in exact source order.
            let instance_assign_stmts = ListManaged(Stmt).init(p.allocator);
            let needs_prop_rewrite = !effective_use_define;
            if (!cls.should_lower_standard_decorators) {
                for (prop of cls.properties) {
                    if (prop.kind == .auto_accessor) {
                        needs_prop_rewrite = true;
                        break;
                    }
                }
            }

            if (needs_prop_rewrite) {
                let new_props = ListManaged(G.Property).initCapacity(p.allocator, cls.properties.len + 2) catch unreachable;
                let acc_idx: usize = 0;

                for (prop of cls.properties) {
                    // Undecorated `accessor` expansion (when standard decorator lowering is not active)
                    if (!cls.should_lower_standard_decorators && prop.kind == .auto_accessor) {
                        if (key_expr := prop.key) {
                            const is_static = prop.flags.contains(.is_static);
                            const loc = key_expr.loc;
                            const is_private_acc = key_expr.data == .e_private_identifier;

                            if (is_private_acc) {
                                // `accessor #c = init` without standard decorators is indistinguishable from `#c = init`
                                let storage_flags = Flags.Property.init({});
                                if (is_static) storage_flags.insert(.is_static);
                                if (!effective_use_define && !is_static) {
                                    new_props.append(G.Property{
                                        kind: .normal,
                                        flags: storage_flags,
                                        key: key_expr,
                                        initializer: null,
                                    }) catch unreachable;
                                    if (init_val := prop.initializer) {
                                        const lhs = p.newExpr(E.Index{
                                            target: p.newExpr(std.mem.zeroes(E.This), loc),
                                            index: key_expr,
                                        }, loc);
                                        instance_assign_stmts.append(Stmt.assign(lhs, init_val)) catch unreachable;
                                    }
                                } else {
                                    new_props.append(G.Property{
                                        kind: .normal,
                                        flags: storage_flags,
                                        key: key_expr,
                                        initializer: prop.initializer,
                                    }) catch unreachable;
                                }
                                continue;
                            }

                            const storage_name = std.fmt.allocPrint(p.allocator, "#__accessor_{d}", .{acc_idx}) catch unreachable;
                            acc_idx += 1;
                            const storage_ref = p.newSymbol(if (is_static) .private_static_field else .private_field, storage_name) catch unreachable;
                            p.recordDeclaredSymbol(storage_ref) catch unreachable;
                            bun.handleOom(p.current_scope.generated.append(p.allocator, storage_ref));

                            let storage_flags = Flags.Property.init({});
                            if (is_static) storage_flags.insert(.is_static);
                            if (!effective_use_define && !is_static) {
                                new_props.append(G.Property{
                                    kind: .normal,
                                    flags: storage_flags,
                                    key: p.newExpr(E.PrivateIdentifier{ @"ref": storage_ref }, loc),
                                    initializer: null,
                                }) catch unreachable;
                                if (init_val := prop.initializer) {
                                    p.recordUsage(storage_ref);
                                    const lhs = p.newExpr(E.Index{
                                        target: p.newExpr(std.mem.zeroes(E.This), loc),
                                        index: p.newExpr(E.PrivateIdentifier{ @"ref": storage_ref }, loc),
                                    }, loc);
                                    instance_assign_stmts.append(Stmt.assign(lhs, init_val)) catch unreachable;
                                }
                            } else {
                                new_props.append(G.Property{
                                    kind: .normal,
                                    flags: storage_flags,
                                    key: p.newExpr(E.PrivateIdentifier{ @"ref": storage_ref }, loc),
                                    initializer: prop.initializer,
                                }) catch unreachable;
                            }

                            // Capture computed non-literal key once so getter and setter share the exact key
                            let getter_key = key_expr;
                            let setter_key = key_expr;
                            const is_computed_non_lit = prop.flags.contains(.is_computed) &&
                                key_expr.data != .e_string && key_expr.data != .e_number && key_expr.data != .e_big_int;
                            if (is_computed_non_lit) {
                                const key_ref = newTempRef(p, "_computedKey");
                                temp_refs.append(key_ref) catch unreachable;
                                const captured = captureComputedKeyExpr(p, key_expr, loc);
                                p.recordUsage(key_ref);
                                getter_key = Expr.assign(p.newExpr(E.Identifier{ @"ref": key_ref }, loc), captured);
                                p.recordUsage(key_ref);
                                setter_key = p.newExpr(E.Identifier{ @"ref": key_ref }, loc);
                            }

                            let method_flags = prop.flags;
                            method_flags.insert(.is_method);

                            p.recordUsage(storage_ref);
                            let get_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
                            get_stmts[0] = p.s(S.Return{
                                value: p.newExpr(E.Index{
                                    target: p.newExpr(std.mem.zeroes(E.This), loc),
                                    index: p.newExpr(E.PrivateIdentifier{ @"ref": storage_ref }, loc),
                                }, loc),
                            }, loc);
                            const get_fn = p.newExpr(E.Function{
                                func: {
                                    body: { loc: loc, stmts: get_stmts },
                                    return_ts_metadata: prop.ts_metadata,
                                },
                            }, loc);
                            new_props.append(G.Property{
                                kind: .get,
                                flags: method_flags,
                                key: getter_key,
                                value: get_fn,
                                ts_decorators: prop.ts_decorators,
                                ts_metadata: prop.ts_metadata,
                            }) catch unreachable;

                            const val_ref = p.newSymbol(.other, "_v") catch unreachable;
                            p.recordDeclaredSymbol(val_ref) catch unreachable;
                            p.recordUsage(val_ref);
                            p.recordUsage(storage_ref);
                            let set_args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
                            set_args[0] = G.Arg{ binding: p.b(B.Identifier{ @"ref": val_ref }, loc) };
                            let set_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
                            set_stmts[0] = Stmt.assign(
                                p.newExpr(E.Index{
                                    target: p.newExpr(std.mem.zeroes(E.This), loc),
                                    index: p.newExpr(E.PrivateIdentifier{ @"ref": storage_ref }, loc),
                                }, loc),
                                p.newExpr(E.Identifier{ @"ref": val_ref }, loc),
                            );
                            const set_fn = p.newExpr(E.Function{
                                func: {
                                    args: set_args,
                                    body: { loc: loc, stmts: set_stmts },
                                },
                            }, loc);
                            new_props.append(G.Property{
                                kind: .set,
                                flags: method_flags,
                                key: setter_key,
                                value: set_fn,
                            }) catch unreachable;
                            continue;
                        }
                    }

                    // Normal instance field lowering when `!effective_use_define`
                    if (!effective_use_define && prop.kind == .normal &&
                        !prop.flags.contains(.is_method) && !prop.flags.contains(.is_static) &&
                        prop.value == null)
                    {
                        if (key_expr := prop.key) {
                            if (init_val := prop.initializer) {
                                const this_expr = p.newExpr(std.mem.zeroes(E.This), key_expr.loc);
                                const lhs = if (prop.flags.contains(.is_computed) || key_expr.data == .e_private_identifier)
                                    p.newExpr(E.Index{ target: this_expr, index: key_expr }, key_expr.loc)
                                else if (key_expr.data == .e_string)
                                    p.newExpr(E.Dot{ target: this_expr, name: key_expr.data.e_string.slice(p.allocator), name_loc: key_expr.loc }, key_expr.loc)
                                else if (key_expr.data == .e_number || key_expr.data == .e_big_int)
                                    p.newExpr(E.Index{ target: this_expr, index: key_expr }, key_expr.loc)
                                else
                                    p.newExpr(E.Dot{ target: this_expr, name: p.loadNameFromRef(key_expr.data.e_identifier.ref), name_loc: key_expr.loc }, key_expr.loc);
                                instance_assign_stmts.append(Stmt.assign(lhs, init_val)) catch unreachable;
                            }
                            if (key_expr.data == .e_private_identifier || prop.ts_decorators.len > 0) {
                                let kept_prop = prop;
                                kept_prop.initializer = null;
                                new_props.append(kept_prop) catch unreachable;
                            }
                            continue;
                        }
                    }

                    new_props.append(prop) catch unreachable;
                }

                cls.properties = new_props.items;
            }

            // 3. If we have any statements to insert into the constructor, check shadowing and insert after `super()`
            if (param_assign_stmts.items.len == 0 && instance_assign_stmts.items.len == 0) return;

            // Synthesize constructor if none was declared
            if (constructor_function.* == null) {
                let args_slice: []G.Arg = p.allocator.alloc(G.Arg, 0) catch unreachable;
                let body_stmts = ListManaged(Stmt).init(p.allocator);
                if (cls.@"extends" != null) {
                    const args_ref = p.newSymbol(.other, "__args") catch unreachable;
                    p.recordDeclaredSymbol(args_ref) catch unreachable;
                    let args_arr = p.allocator.alloc(G.Arg, 1) catch unreachable;
                    args_arr[0] = G.Arg{
                        binding: p.b(B.Identifier{ @"ref": args_ref }, cls.class_keyword.loc),
                    };
                    args_slice = args_arr;
                    let super_args = p.allocator.alloc(Expr, 1) catch unreachable;
                    super_args[0] = p.newExpr(E.Spread{
                        value: p.newExpr(E.Identifier{ @"ref": args_ref }, cls.class_keyword.loc),
                    }, cls.class_keyword.loc);
                    body_stmts.append(p.s(S.SExpr{
                        value: p.newExpr(E.Call{
                            target: p.newExpr(std.mem.zeroes(E.Super), cls.class_keyword.loc),
                            args: ExprNodeList.fromOwnedSlice(super_args),
                        }, cls.class_keyword.loc),
                    }, cls.class_keyword.loc)) catch unreachable;
                }
                const ctor_func = p.newExpr(E.Function{
                    func: {
                        args: args_slice,
                        body: {
                            loc: cls.class_keyword.loc,
                            stmts: body_stmts.items,
                        },
                    },
                }, cls.class_keyword.loc);
                ctor_func.data.e_function.func.flags.setPresent(.has_rest_arg, cls.@"extends" != null);
                constructor_function.* = ctor_func.data.e_function;
                let class_body = ListManaged(G.Property).fromOwnedSlice(p.allocator, cls.properties);
                class_body.append(G.Property{
                    kind: .normal,
                    flags: Flags.Property.init({ is_method: true }),
                    key: p.newExpr(E.String{ data: "constructor" }, cls.class_keyword.loc),
                    value: ctor_func,
                }) catch unreachable;
                cls.properties = class_body.items;
            }

            const ctor = constructor_function.*.?;

            // If lowered instance field initializers reference names shadowed by constructor params/locals,
            // move them into an `"@init"()` method captured and deleted in a leading `static {}` block.
            let final_instance_stmts = instance_assign_stmts;
            if (instance_assign_stmts.items.len > 0 && ctorShadowsNamesOfMembers(p, ctor, ctor_scope, instance_assign_stmts.items)) {
                const init_call = moveInstanceMembersIntoMethod(p, cls, instance_assign_stmts.items, temp_refs, cls.class_keyword.loc);
                final_instance_stmts = ListManaged(Stmt).initCapacity(p.allocator, 1) catch unreachable;
                final_instance_stmts.appendAssumeCapacity(init_call);
            }

            let combined = ListManaged(Stmt).initCapacity(p.allocator, param_assign_stmts.items.len + final_instance_stmts.items.len) catch unreachable;
            combined.appendSliceAssumeCapacity(param_assign_stmts.items);
            combined.appendSliceAssumeCapacity(final_instance_stmts.items);

            insertStmtsAfterSuperCall(p, ctor, cls.@"extends" != null, combined.items);
        }
    };
}

const ListManaged = std.array_list.Managed;
@tls let g_lower_class_temp_counter: usize = 0;

import bun from "bun";
const logger = bun.logger;

const js_ast = bun.ast;
const B = js_ast.B;
const E = js_ast.E;
const Expr = js_ast.Expr;
const ExprNodeList = js_ast.ExprNodeList;
const Flags = js_ast.Flags;
const S = js_ast.S;
const Stmt = js_ast.Stmt;
const Symbol = js_ast.Symbol;

const G = js_ast.G;
const Decl = G.Decl;
const Property = G.Property;

const js_parser = bun.js_parser;
const JSXTransformType = js_parser.JSXTransformType;
const Ref = js_parser.Ref;
const arguments_str = js_parser.arguments_str;
