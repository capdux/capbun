/// Lowering for TC39 standard ES decorators and `accessor` fields.
/// Keeps `#private` members native inside the class body and places decorator
/// application in a leading `static { ... }` block so fields, static blocks,
/// `super`, `new.target`, and private accesses stay in place.

struct StdDecModeExpr {
    cls: *G.Class,
    loc: logger.Loc,
    name_from_context: ([]const u8)? = null,
    name_expr_from_context: Expr? = null,
}

union(enum) StdDecMode {
    stmt: void,
    expr: StdDecModeExpr,
}

pub fn LowerDecorators(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);

        // ── Expression & symbol helpers ──────────────────────

        static fn useRef(p: *P, sym_ref: Ref, l: logger.Loc): Expr {
            p.recordUsage(sym_ref);
            return p.newExpr(E.Identifier{ ref: sym_ref }, l);
        }

        static fn usePrivate(p: *P, sym_ref: Ref, l: logger.Loc): Expr {
            p.recordUsage(sym_ref);
            return p.newExpr(E.PrivateIdentifier{ ref: sym_ref }, l);
        }

        static fn callRt(p: *P, l: logger.Loc, comptime name: []const u8, args: []const Expr): Expr {
            const a = bun.handleOom(p.allocator.alloc(Expr, args.len));
            @memcpy(a, args);
            return p.callRuntime(l, name, a);
        }

        static fn newExactSym(p: *P, kind: Symbol.Kind, name: []const u8): Ref {
            const sym_ref = p.newSymbol(kind, name) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, sym_ref));
            return sym_ref;
        }

        static fn newSym(p: *P, kind: Symbol.Kind, name: []const u8): Ref {
            const final_name = if (kind == .other && !std.mem.eql(u8, name, "_val") && !std.mem.eql(u8, name, "_obj")) brk: {
                const id = g_temp_counter;
                g_temp_counter += 1;
                let buf = std.fmt.allocPrint(p.allocator, "{s}_{d}", .{ name, id }) catch unreachable;
                let i: usize = 0;
                while (i < buf.len) : (i += 1) {
                    const c = buf[i];
                    const is_ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
                    if (!is_ok) buf[i] = '_';
                }
                break :brk buf;
            } else name;
            const sym_ref = p.newSymbol(kind, final_name) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, sym_ref));
            return sym_ref;
        }

        static fn tempDeclKind(p: *P): S.Local.Kind {
            return if (p.fn_or_arrow_data_visit.is_inside_loop) .k_let else .k_var;
        }

        static fn varDecl(p: *P, sym_ref: Ref, value: Expr?, l: logger.Loc): Stmt {
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, 1));
            decls[0] = { binding: p.b(B.Identifier{ ref: sym_ref }, l), value: value };
            return p.s(S.Local{ kind: tempDeclKind(p), decls: Decl.List.fromOwnedSlice(decls) }, l);
        }

        static fn assignTo(p: *P, sym_ref: Ref, value: Expr, l: logger.Loc): Expr {
            p.recordUsage(sym_ref);
            return Expr.assign(p.newExpr(E.Identifier{ ref: sym_ref }, l), value);
        }

        static fn newWeakMapExpr(p: *P, l: logger.Loc): Expr {
            return p.newExpr(E.New{
                target: p.newExpr(E.Identifier{ ref: (p.findSymbol(l, "WeakMap") catch unreachable).ref }, l),
                args: ExprNodeList.empty,
                close_parens_loc: l,
            }, l);
        }

        static fn makeStaticBlockFromExprs(p: *P, exprs: []const Expr, l: logger.Loc): Property {
            const stmts = bun.handleOom(p.allocator.alloc(Stmt, exprs.len));
            for (i of 0..exprs.len) {
                stmts[i] = p.s(S.SExpr{ value: exprs[i] }, exprs[i].loc);
            }
            const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
            sb.* = { loc: l, stmts: bun.BabyList(Stmt).fromOwnedSlice(stmts) };
            return {
                kind: .class_static_block,
                flags: Flags.Property.init({ is_static: true }),
                class_static_block: sb,
            };
        }

        static fn isSimplePrimitiveKey(key: Expr): bool {
            return switch (key.data) {
                .e_string, .e_number, .e_big_int, .e_boolean, .e_null, .e_undefined => true,
                else => false,
            };
        }

        /// Capture a computed key once as a property key via Reflect.ownKeys({ [key]: 0 })[0].
        static fn captureComputedKeyExpr(p: *P, key: Expr, l: logger.Loc): Expr {
            const refl_ref = p.findSymbol(l, "Reflect") catch return key;
            if (p.symbols.items[refl_ref.ref.innerIndex()].kind != .unbound) return key;
            let props = bun.handleOom(p.allocator.alloc(G.Property, 1));
            props[0] = {
                key: key,
                value: p.newExpr(E.Number{ value: 0 }, l),
                flags: Flags.Property.init({ is_computed: true }),
            };
            const holder = p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, l);
            let args = bun.handleOom(p.allocator.alloc(Expr, 1));
            args[0] = holder;
            const call_expr = p.newExpr(E.Call{
                target: p.newExpr(E.Dot{
                    target: p.newExpr(E.Identifier{ ref: refl_ref.ref }, l),
                    name: "ownKeys",
                    name_loc: l,
                }, l),
                args: ExprNodeList.fromOwnedSlice(args),
            }, l);
            return p.newExpr(E.Index{ target: call_expr, index: p.newExpr(E.Number{ value: 0 }, l) }, l);
        }

        /// Wrap an anonymous function or class with `({ _: 0, [key]: val })[key]`
        /// so JS natively applies SetFunctionName (handling Symbols, numbers,
        /// "__proto__", lone surrogates, and preserving static `name` fields).
        static fn keepNameExpr(p: *P, val: Expr, key_expr: Expr, l: logger.Loc): Expr {
            const name_key: Expr = if (key_expr.data == .e_private_identifier)
                p.newExpr(E.String.initReEncodeUTF8(p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name, p.allocator), l)
            else
                key_expr;
            let props = bun.handleOom(p.allocator.alloc(G.Property, 2));
            props[0] = {
                key: p.newExpr(E.String{ data: "_" }, l),
                value: p.newExpr(E.Number{ value: 0 }, l),
            };
            props[1] = {
                key: name_key,
                value: val,
                flags: Flags.Property.init({ is_computed: true }),
            };
            const obj = p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, l);
            return p.newExpr(E.Index{ target: obj, index: name_key }, l);
        }

        static fn maybeNameInitializer(p: *P, init_val: Expr, key_expr: Expr, l: logger.Loc): Expr {
            const is_anon = switch (init_val.data) {
                .e_arrow => true,
                .e_function func => func.func.name == null,
                .e_class cls => cls.class_name == null,
                else => false,
            };
            if (!is_anon) return init_val;
            return keepNameExpr(p, init_val, key_expr, l);
        }

        static fn propertyNameHint(p: *P, key: Expr): []const u8 {
            if (key.data == .e_string && key.data.e_string.isUTF8()) {
                const s = key.data.e_string.data;
                if (js_lexer.isIdentifier(s)) return s;
            } else if (key.data == .e_private_identifier) {
                const orig = p.symbols.items[key.data.e_private_identifier.ref.innerIndex()].original_name;
                if (orig.len > 1) return orig[1..];
            }
            return "_";
        }

        static fn initFlag(idx: usize): f64 {
            return @floatFromInt((4 + 2 * idx) << 1);
        }

        static fn extraInitFlag(idx: usize): f64 {
            return @floatFromInt(((5 + 2 * idx) << 1) | 1);
        }

        static fn methodKind(prop: *const Property): u8 {
            return switch (prop.kind) {
                .get => 2,
                .set => 3,
                else => 1,
            };
        }

        static fn fnSuffix(k: u8): []const u8 {
            return if (k == 2) "_get" else if (k == 3) "_set" else "_fn";
        }

        static fn joinAllWithComma(p: *P, exprs: []const Expr): Expr {
            let res = exprs[0];
            for (e of exprs[1..]) {
                res = Expr.joinWithComma(res, e, p.allocator);
            }
            return res;
        }

        static fn callOnThis(p: *P, fn_expr: Expr, arg: Expr?, l: logger.Loc): Expr {
            const target = p.newExpr(E.Dot{ target: fn_expr, name: "call", name_loc: l }, l);
            if (a := arg) {
                let args = bun.handleOom(p.allocator.alloc(Expr, 2));
                args[0] = p.newExpr(E.This{}, l);
                args[1] = a;
                return p.newExpr(E.Call{ target: target, args: ExprNodeList.fromOwnedSlice(args) }, l);
            }
            let args = bun.handleOom(p.allocator.alloc(Expr, 1));
            args[0] = p.newExpr(E.This{}, l);
            return p.newExpr(E.Call{ target: target, args: ExprNodeList.fromOwnedSlice(args) }, l);
        }

        /// `{ has: _obj => #x in _obj }` (methods) or
        /// `{ has: _obj => #x in _obj, get: _obj => _obj.#x, set: (_obj, _val) => _obj.#x = _val }` (fields)
        static fn privateAccessObject(p: *P, priv_ref: Ref, is_field: bool, l: logger.Loc): Expr {
            * = l;
            const empty_loc = logger.Loc.Empty;
            const obj_ref = newSym(p, .other, "_obj");
            const in_expr = p.newExpr(E.Binary{
                op: .bin_in,
                left: usePrivate(p, priv_ref, empty_loc),
                right: useRef(p, obj_ref, empty_loc),
            }, empty_loc);
            let has_args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
            has_args[0] = { binding: p.b(B.Identifier{ ref: obj_ref }, empty_loc) };
            let has_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            has_stmts[0] = p.s(S.Return{ value: in_expr }, empty_loc);
            const has_arrow = p.newExpr(E.Arrow{
                args: has_args,
                body: { loc: empty_loc, stmts: has_stmts },
                prefer_expr: true,
            }, empty_loc);

            if (!is_field) {
                let props = bun.handleOom(p.allocator.alloc(G.Property, 1));
                props[0] = { key: p.newExpr(E.String{ data: "has" }, empty_loc), value: has_arrow };
                return p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, empty_loc);
            }

            const get_obj_ref = newSym(p, .other, "_obj");
            const get_expr = p.newExpr(E.Index{
                target: useRef(p, get_obj_ref, empty_loc),
                index: usePrivate(p, priv_ref, empty_loc),
            }, empty_loc);
            let get_args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
            get_args[0] = { binding: p.b(B.Identifier{ ref: get_obj_ref }, empty_loc) };
            let get_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            get_stmts[0] = p.s(S.Return{ value: get_expr }, empty_loc);
            const get_arrow = p.newExpr(E.Arrow{
                args: get_args,
                body: { loc: empty_loc, stmts: get_stmts },
                prefer_expr: true,
            }, empty_loc);

            const set_obj_ref = newSym(p, .other, "_obj");
            const set_val_ref = newSym(p, .other, "_val");
            const set_expr = Expr.assign(
                p.newExpr(E.Index{
                    target: useRef(p, set_obj_ref, empty_loc),
                    index: usePrivate(p, priv_ref, empty_loc),
                }, empty_loc),
                useRef(p, set_val_ref, empty_loc),
            );
            let set_args = bun.handleOom(p.allocator.alloc(G.Arg, 2));
            set_args[0] = { binding: p.b(B.Identifier{ ref: set_obj_ref }, empty_loc) };
            set_args[1] = { binding: p.b(B.Identifier{ ref: set_val_ref }, empty_loc) };
            let set_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            set_stmts[0] = p.s(S.Return{ value: set_expr }, empty_loc);
            const set_arrow = p.newExpr(E.Arrow{
                args: set_args,
                body: { loc: empty_loc, stmts: set_stmts },
                prefer_expr: true,
            }, empty_loc);

            let props = bun.handleOom(p.allocator.alloc(G.Property, 3));
            props[0] = { key: p.newExpr(E.String{ data: "has" }, empty_loc), value: has_arrow };
            props[1] = { key: p.newExpr(E.String{ data: "get" }, empty_loc), value: get_arrow };
            props[2] = { key: p.newExpr(E.String{ data: "set" }, empty_loc), value: set_arrow };
            return p.newExpr(E.Object{ properties: G.Property.List.fromOwnedSlice(props) }, empty_loc);
        }

        /// Allocate a unique native `#<hint>` private field symbol not colliding with
        /// `#constructor` or any existing `#private` member in `used_priv_names`.
        static fn allocNativePrivateField(
            p: *P,
            hint: []const u8,
            is_static: bool,
            used_priv_names: *bun.StringHashMapUnmanaged(void),
            counter: *usize,
            loc: logger.Loc,
        ): Ref {
            let name = std.fmt.allocPrint(p.allocator, "#{s}", .{hint}) catch unreachable;
            while (std.mem.eql(u8, name, "#constructor") || used_priv_names.contains(name)) {
                counter.* += 1;
                name = std.fmt.allocPrint(p.allocator, "#{s}{d}", .{ hint, counter.* }) catch unreachable;
            }
            const void_v: void = undefined;
            used_priv_names.put(p.allocator, name, void_v) catch unreachable;
            const kind: Symbol.Kind = if (is_static) .private_static_field else .private_field;
            const priv_ref = p.newSymbol(kind, name) catch unreachable;
            p.recordDeclaredSymbol(priv_ref) catch unreachable;
            * = loc;
            return priv_ref;
        }

        /// Keep an instance field in the class body, prepending any pending `instance_members`
        /// into its initializer so source order is preserved.
        static fn keepInstanceField(
            p: *P,
            prop_in: Property,
            key_expr: Expr,
            instance_members: *ListManaged(Expr),
            new_properties: *ListManaged(Property),
            loc: logger.Loc,
        ) {
            let prop = prop_in;
            prop.kind = .normal;
            prop.ts_decorators = {};
            if (instance_members.items.len > 0) {
                const init_val = if (iv := prop.initializer)
                    maybeNameInitializer(p, iv, key_expr, loc)
                else
                    p.newExpr(E.Undefined{}, loc);
                instance_members.append(init_val) catch unreachable;
                prop.initializer = joinAllWithComma(p, instance_members.items);
                instance_members.clearRetainingCapacity();
            }
            new_properties.append(prop) catch unreachable;
        }

        /// Emit `get key() { return value; }` with the flags of `like`.
        static fn pushGetter(p: *P, new_properties: *ListManaged(Property), like: Property, key: Expr, ret_val: Expr, l: logger.Loc) {
            let stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            stmts[0] = p.s(S.Return{ value: ret_val }, l);
            let flags = like.flags;
            flags.insert(.is_method);
            new_properties.append({
                key: key,
                value: p.newExpr(E.Function{ func: G.Fn{ body: { loc: l, stmts: stmts } } }, l),
                kind: .get,
                flags: flags,
            }) catch unreachable;
        }

        /// Emit `set key(_val) { body_expr; }` with the flags of `like`.
        static fn pushSetter(p: *P, new_properties: *ListManaged(Property), like: Property, key: Expr, val_ref: Ref, body_expr: Expr, l: logger.Loc) {
            let args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
            args[0] = { binding: p.b(B.Identifier{ ref: val_ref }, l) };
            let stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            stmts[0] = p.s(S.SExpr{ value: body_expr }, l);
            let flags = like.flags;
            flags.insert(.is_method);
            new_properties.append({
                key: key,
                value: p.newExpr(E.Function{ func: G.Fn{ args: args, body: { loc: l, stmts: stmts } } }, l),
                kind: .set,
                flags: flags,
            }) catch unreachable;
        }

        // ── Read-only ref rewriter (for class decorator inner binding) ──

        static fn isAssignOp(op: Op.Code): bool {
            return switch (op) {
                .bin_assign,
                .bin_add_assign,
                .bin_sub_assign,
                .bin_mul_assign,
                .bin_div_assign,
                .bin_rem_assign,
                .bin_pow_assign,
                .bin_shl_assign,
                .bin_shr_assign,
                .bin_u_shr_assign,
                .bin_bitwise_or_assign,
                .bin_bitwise_and_assign,
                .bin_bitwise_xor_assign,
                .bin_logical_and_assign,
                .bin_logical_or_assign,
                .bin_nullish_coalescing_assign,
                => true,
                else => false,
            };
        }

        static fn rewriteReadsTarget(p: *P, expr: *Expr, old_ref: Ref, new_ref: Ref) {
            switch (expr.data) {
                .e_identifier => {}, // direct write target: leave pointing to immutable class binding
                .e_spread => |e| rewriteReadsTarget(p, &e.value, old_ref, new_ref),
                .e_binary => |e| {
                    if (e.op == .bin_assign) {
                        rewriteReadsTarget(p, &e.left, old_ref, new_ref);
                        rewriteReadsInExpr(p, &e.right, old_ref, new_ref);
                    } else {
                        rewriteReadsInExpr(p, expr, old_ref, new_ref);
                    }
                },
                .e_array => |e| {
                    for (idx of 0..e.items.len) rewriteReadsTarget(p, &e.items.slice()[idx], old_ref, new_ref);
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) {
                            rewriteReadsInExpr(p, &prop.key.?, old_ref, new_ref);
                        }
                        if (prop.value != null) {
                            rewriteReadsTarget(p, &prop.value.?, old_ref, new_ref);
                        }
                        if (prop.initializer != null) {
                            rewriteReadsInExpr(p, &prop.initializer.?, old_ref, new_ref);
                        }
                    }
                },
                else => rewriteReadsInExpr(p, expr, old_ref, new_ref),
            }
        }

        static fn rewriteReadsInExpr(p: *P, expr_in: *Expr, old_ref: Ref, new_ref: Ref) {
            let expr = expr_in;
            // Iterative left-spine loop for non-assign binary chains (avoids stack overflow)
            while (expr.data == .e_binary && !isAssignOp(expr.data.e_binary.op)) {
                rewriteReadsInExpr(p, &expr.data.e_binary.right, old_ref, new_ref);
                expr = &expr.data.e_binary.left;
            }
            switch (expr.data) {
                .e_identifier => |id| {
                    if (id.ref.eql(old_ref)) {
                        p.recordUsage(new_ref);
                        expr.data = { e_identifier: { ref: new_ref } };
                    }
                },
                .e_binary => |e| {
                    if (isAssignOp(e.op)) {
                        rewriteReadsTarget(p, &e.left, old_ref, new_ref);
                        rewriteReadsInExpr(p, &e.right, old_ref, new_ref);
                    }
                },
                .e_unary => |e| {
                    if (e.op == .un_pre_inc || e.op == .un_pre_dec || e.op == .un_post_inc || e.op == .un_post_dec) {
                        if (e.value.data == .e_identifier && e.value.data.e_identifier.ref.eql(old_ref)) {
                            return;
                        }
                    }
                    rewriteReadsInExpr(p, &e.value, old_ref, new_ref);
                },
                .e_call => |e| {
                    rewriteReadsInExpr(p, &e.target, old_ref, new_ref);
                    for (idx of 0..e.args.len) rewriteReadsInExpr(p, &e.args.slice()[idx], old_ref, new_ref);
                },
                .e_new => |e| {
                    rewriteReadsInExpr(p, &e.target, old_ref, new_ref);
                    for (idx of 0..e.args.len) rewriteReadsInExpr(p, &e.args.slice()[idx], old_ref, new_ref);
                },
                .e_index => |e| {
                    rewriteReadsInExpr(p, &e.target, old_ref, new_ref);
                    rewriteReadsInExpr(p, &e.index, old_ref, new_ref);
                },
                .e_dot => |e| rewriteReadsInExpr(p, &e.target, old_ref, new_ref),
                .e_spread => |e| rewriteReadsInExpr(p, &e.value, old_ref, new_ref),
                .e_await => |e| rewriteReadsInExpr(p, &e.value, old_ref, new_ref),
                .e_yield => |e| {
                    if (e.value != null) rewriteReadsInExpr(p, &e.value.?, old_ref, new_ref);
                },
                .e_if => |e| {
                    rewriteReadsInExpr(p, &e.test_, old_ref, new_ref);
                    rewriteReadsInExpr(p, &e.yes, old_ref, new_ref);
                    rewriteReadsInExpr(p, &e.no, old_ref, new_ref);
                },
                .e_array => |e| {
                    for (idx of 0..e.items.len) rewriteReadsInExpr(p, &e.items.slice()[idx], old_ref, new_ref);
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) rewriteReadsInExpr(p, &prop.key.?, old_ref, new_ref);
                        if (prop.value != null) rewriteReadsInExpr(p, &prop.value.?, old_ref, new_ref);
                        if (prop.initializer != null) rewriteReadsInExpr(p, &prop.initializer.?, old_ref, new_ref);
                    }
                },
                .e_template => |e| {
                    if (e.tag != null) rewriteReadsInExpr(p, &e.tag.?, old_ref, new_ref);
                    for (*part of e.parts) rewriteReadsInExpr(p, &part.value, old_ref, new_ref);
                },
                .e_arrow => |e| {
                    for (*arg of e.args) {
                        rewriteReadsInBinding(p, &arg.binding, old_ref, new_ref);
                        if (arg.default != null) rewriteReadsInExpr(p, &arg.default.?, old_ref, new_ref);
                    }
                    rewriteReadsInStmts(p, e.body.stmts, old_ref, new_ref);
                },
                .e_function => |e| {
                    for (*arg of e.func.args) {
                        rewriteReadsInBinding(p, &arg.binding, old_ref, new_ref);
                        if (arg.default != null) rewriteReadsInExpr(p, &arg.default.?, old_ref, new_ref);
                    }
                    rewriteReadsInStmts(p, e.func.body.stmts, old_ref, new_ref);
                },
                .e_class => |e| {
                    if (e.@"extends" != null) rewriteReadsInExpr(p, &e.@"extends".?, old_ref, new_ref);
                    for (*prop of e.properties) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) rewriteReadsInExpr(p, &prop.key.?, old_ref, new_ref);
                        if (prop.value != null) rewriteReadsInExpr(p, &prop.value.?, old_ref, new_ref);
                        if (prop.initializer != null) rewriteReadsInExpr(p, &prop.initializer.?, old_ref, new_ref);
                        if (sb := prop.class_static_block) rewriteReadsInStmts(p, sb.stmts.slice(), old_ref, new_ref);
                    }
                },
                else => {},
            }
        }

        static fn rewriteReadsInBinding(p: *P, binding: *js_ast.Binding, old_ref: Ref, new_ref: Ref) {
            switch (binding.data) {
                .b_array => |arr| {
                    for (*item of arr.items) {
                        if (item.default_value != null) rewriteReadsInExpr(p, &item.default_value.?, old_ref, new_ref);
                        rewriteReadsInBinding(p, &item.binding, old_ref, new_ref);
                    }
                },
                .b_object => |obj| {
                    for (*prop of obj.properties) {
                        if (prop.flags.contains(.is_computed)) rewriteReadsInExpr(p, &prop.key, old_ref, new_ref);
                        if (prop.default_value != null) rewriteReadsInExpr(p, &prop.default_value.?, old_ref, new_ref);
                        rewriteReadsInBinding(p, &prop.value, old_ref, new_ref);
                    }
                },
                else => {},
            }
        }

        static fn rewriteReadsInStmts(p: *P, stmts: []Stmt, old_ref: Ref, new_ref: Ref) {
            for (*cur_stmt of stmts) {
                switch (cur_stmt.data) {
                    .s_expr => |d| rewriteReadsInExpr(p, &d.value, old_ref, new_ref),
                    .s_local => |d| {
                        for (*decl of d.decls.slice()) {
                            rewriteReadsInBinding(p, &decl.binding, old_ref, new_ref);
                            if (decl.value != null) rewriteReadsInExpr(p, &decl.value.?, old_ref, new_ref);
                        }
                    },
                    .s_return => |d| {
                        if (d.value != null) rewriteReadsInExpr(p, &d.value.?, old_ref, new_ref);
                    },
                    .s_throw => |d| rewriteReadsInExpr(p, &d.value, old_ref, new_ref),
                    .s_if => |d| {
                        rewriteReadsInExpr(p, &d.test_, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.yes)[0..1], old_ref, new_ref);
                        if (d.no != null) rewriteReadsInStmts(p, (&d.no.?)[0..1], old_ref, new_ref);
                    },
                    .s_block => |d| rewriteReadsInStmts(p, d.stmts, old_ref, new_ref),
                    .s_for => |d| {
                        if (d.init != null) rewriteReadsInStmts(p, (&d.init.?)[0..1], old_ref, new_ref);
                        if (d.test_ != null) rewriteReadsInExpr(p, &d.test_.?, old_ref, new_ref);
                        if (d.update != null) rewriteReadsInExpr(p, &d.update.?, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_for_in => |d| {
                        if (d.init.data == .s_expr) {
                            rewriteReadsTarget(p, &d.init.data.s_expr.value, old_ref, new_ref);
                        } else {
                            rewriteReadsInStmts(p, (&d.init)[0..1], old_ref, new_ref);
                        }
                        rewriteReadsInExpr(p, &d.value, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_for_of => |d| {
                        if (d.init.data == .s_expr) {
                            rewriteReadsTarget(p, &d.init.data.s_expr.value, old_ref, new_ref);
                        } else {
                            rewriteReadsInStmts(p, (&d.init)[0..1], old_ref, new_ref);
                        }
                        rewriteReadsInExpr(p, &d.value, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_while => |d| {
                        rewriteReadsInExpr(p, &d.test_, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_do_while => |d| {
                        rewriteReadsInExpr(p, &d.test_, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_switch => |d| {
                        rewriteReadsInExpr(p, &d.test_, old_ref, new_ref);
                        for (*c of d.cases) {
                            if (c.value != null) rewriteReadsInExpr(p, &c.value.?, old_ref, new_ref);
                            rewriteReadsInStmts(p, c.body, old_ref, new_ref);
                        }
                    },
                    .s_try => |d| {
                        rewriteReadsInStmts(p, d.body, old_ref, new_ref);
                        if (d.catch_ != null) {
                            if (d.catch_.?.binding != null) rewriteReadsInBinding(p, &d.catch_.?.binding.?, old_ref, new_ref);
                            rewriteReadsInStmts(p, d.catch_.?.body, old_ref, new_ref);
                        }
                        if (d.finally != null) rewriteReadsInStmts(p, d.finally.?.stmts, old_ref, new_ref);
                    },
                    .s_label => |d| rewriteReadsInStmts(p, (&d.stmt)[0..1], old_ref, new_ref),
                    .s_with => |d| {
                        rewriteReadsInExpr(p, &d.value, old_ref, new_ref);
                        rewriteReadsInStmts(p, (&d.body)[0..1], old_ref, new_ref);
                    },
                    .s_function => |d| {
                        for (*arg of d.func.args) {
                            rewriteReadsInBinding(p, &arg.binding, old_ref, new_ref);
                            if (arg.default != null) rewriteReadsInExpr(p, &arg.default.?, old_ref, new_ref);
                        }
                        rewriteReadsInStmts(p, d.func.body.stmts, old_ref, new_ref);
                    },
                    .s_class => |d| {
                        if (d.class.@"extends" != null) rewriteReadsInExpr(p, &d.class.@"extends".?, old_ref, new_ref);
                        for (*prop of d.class.properties) {
                            if (prop.flags.contains(.is_computed) && prop.key != null) rewriteReadsInExpr(p, &prop.key.?, old_ref, new_ref);
                            if (prop.value != null) rewriteReadsInExpr(p, &prop.value.?, old_ref, new_ref);
                            if (prop.initializer != null) rewriteReadsInExpr(p, &prop.initializer.?, old_ref, new_ref);
                            if (sb := prop.class_static_block) rewriteReadsInStmts(p, sb.stmts.slice(), old_ref, new_ref);
                        }
                    },
                    else => {},
                }
            }
        }

        // ── new.target → undefined rewriter (for moved constructor initializers) ──

        static fn rewriteNewTargetInExpr(p: *P, expr_in: *Expr) {
            let expr = expr_in;
            while (expr.data == .e_binary) {
                rewriteNewTargetInExpr(p, &expr.data.e_binary.right);
                expr = &expr.data.e_binary.left;
            }
            switch (expr.data) {
                .e_new_target => {
                    expr.* = p.newExpr(E.Undefined{}, expr.loc);
                },
                .e_unary => |e| rewriteNewTargetInExpr(p, &e.value),
                .e_call => |e| {
                    rewriteNewTargetInExpr(p, &e.target);
                    for (idx of 0..e.args.len) rewriteNewTargetInExpr(p, &e.args.slice()[idx]);
                },
                .e_new => |e| {
                    rewriteNewTargetInExpr(p, &e.target);
                    for (idx of 0..e.args.len) rewriteNewTargetInExpr(p, &e.args.slice()[idx]);
                },
                .e_index => |e| {
                    rewriteNewTargetInExpr(p, &e.target);
                    rewriteNewTargetInExpr(p, &e.index);
                },
                .e_dot => |e| rewriteNewTargetInExpr(p, &e.target),
                .e_spread => |e| rewriteNewTargetInExpr(p, &e.value),
                .e_await => |e| rewriteNewTargetInExpr(p, &e.value),
                .e_yield => |e| {
                    if (e.value != null) rewriteNewTargetInExpr(p, &e.value.?);
                },
                .e_if => |e| {
                    rewriteNewTargetInExpr(p, &e.test_);
                    rewriteNewTargetInExpr(p, &e.yes);
                    rewriteNewTargetInExpr(p, &e.no);
                },
                .e_array => |e| {
                    for (idx of 0..e.items.len) rewriteNewTargetInExpr(p, &e.items.slice()[idx]);
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) rewriteNewTargetInExpr(p, &prop.key.?);
                        if (prop.value != null) rewriteNewTargetInExpr(p, &prop.value.?);
                        if (prop.initializer != null) rewriteNewTargetInExpr(p, &prop.initializer.?);
                    }
                },
                .e_template => |e| {
                    if (e.tag != null) rewriteNewTargetInExpr(p, &e.tag.?);
                    for (*part of e.parts) rewriteNewTargetInExpr(p, &part.value);
                },
                .e_arrow => |e| {
                    for (*arg of e.args) {
                        if (arg.default != null) rewriteNewTargetInExpr(p, &arg.default.?);
                    }
                    rewriteNewTargetInStmts(p, e.body.stmts);
                },
                .e_function, .e_class => {},
                else => {},
            }
        }

        static fn rewriteNewTargetInStmts(p: *P, stmts: []Stmt) {
            for (*st of stmts) {
                switch (st.data) {
                    .s_expr => |d| rewriteNewTargetInExpr(p, &d.value),
                    .s_local => |d| {
                        for (*decl of d.decls.slice()) {
                            if (decl.value != null) rewriteNewTargetInExpr(p, &decl.value.?);
                        }
                    },
                    .s_return => |d| {
                        if (d.value != null) rewriteNewTargetInExpr(p, &d.value.?);
                    },
                    .s_throw => |d| rewriteNewTargetInExpr(p, &d.value),
                    .s_if => |d| {
                        rewriteNewTargetInExpr(p, &d.test_);
                        rewriteNewTargetInStmts(p, (&d.yes)[0..1]);
                        if (d.no != null) rewriteNewTargetInStmts(p, (&d.no.?)[0..1]);
                    },
                    .s_block => |d| rewriteNewTargetInStmts(p, d.stmts),
                    .s_for => |d| {
                        if (d.init != null) rewriteNewTargetInStmts(p, (&d.init.?)[0..1]);
                        if (d.test_ != null) rewriteNewTargetInExpr(p, &d.test_.?);
                        if (d.update != null) rewriteNewTargetInExpr(p, &d.update.?);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    .s_for_in => |d| {
                        rewriteNewTargetInExpr(p, &d.value);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    .s_for_of => |d| {
                        rewriteNewTargetInExpr(p, &d.value);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    .s_while => |d| {
                        rewriteNewTargetInExpr(p, &d.test_);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    .s_do_while => |d| {
                        rewriteNewTargetInExpr(p, &d.test_);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    .s_switch => |d| {
                        rewriteNewTargetInExpr(p, &d.test_);
                        for (*c of d.cases) {
                            if (c.value != null) rewriteNewTargetInExpr(p, &c.value.?);
                            rewriteNewTargetInStmts(p, c.body);
                        }
                    },
                    .s_try => |d| {
                        rewriteNewTargetInStmts(p, d.body);
                        if (c := d.catch_) rewriteNewTargetInStmts(p, c.body);
                        if (f := d.finally) rewriteNewTargetInStmts(p, f.stmts);
                    },
                    .s_label => |d| rewriteNewTargetInStmts(p, (&d.stmt)[0..1]),
                    .s_with => |d| {
                        rewriteNewTargetInExpr(p, &d.value);
                        rewriteNewTargetInStmts(p, (&d.body)[0..1]);
                    },
                    else => {},
                }
            }
        }

        // ── Constructor variable shadowing detection ─────────

        static fn collectBindingNames(p: *P, binding: js_ast.Binding, names: *bun.StringHashMapUnmanaged(void)) {
            const void_v: void = undefined;
            switch (binding.data) {
                .b_identifier => |id| {
                    const orig = p.symbols.items[id.ref.innerIndex()].original_name;
                    names.put(p.allocator, orig, void_v) catch unreachable;
                },
                .b_array => |arr| {
                    for (item of arr.items) collectBindingNames(p, item.binding, names);
                },
                .b_object => |obj| {
                    for (prop of obj.properties) collectBindingNames(p, prop.value, names);
                },
                else => {},
            }
        }

        static fn collectStmtDeclaredNames(p: *P, stmts: []const Stmt, names: *bun.StringHashMapUnmanaged(void)) {
            const void_v: void = undefined;
            for (st of stmts) {
                switch (st.data) {
                    .s_local => |d| {
                        for (decl of d.decls.slice()) collectBindingNames(p, decl.binding, names);
                    },
                    .s_function => |d| {
                        if (n := d.func.name) {
                            if (r := n.ref) names.put(p.allocator, p.symbols.items[r.innerIndex()].original_name, void_v) catch unreachable;
                        }
                    },
                    .s_class => |d| {
                        if (n := d.class.class_name) {
                            if (r := n.ref) names.put(p.allocator, p.symbols.items[r.innerIndex()].original_name, void_v) catch unreachable;
                        }
                    },
                    .s_block => |d| collectStmtDeclaredNames(p, d.stmts, names),
                    .s_if => |d| {
                        collectStmtDeclaredNames(p, (&d.yes)[0..1], names);
                        if (no_s := d.no) collectStmtDeclaredNames(p, (&no_s)[0..1], names);
                    },
                    .s_for => |d| {
                        if (init_s := d.init) collectStmtDeclaredNames(p, (&init_s)[0..1], names);
                        collectStmtDeclaredNames(p, (&d.body)[0..1], names);
                    },
                    .s_for_in => |d| {
                        collectStmtDeclaredNames(p, (&d.init)[0..1], names);
                        collectStmtDeclaredNames(p, (&d.body)[0..1], names);
                    },
                    .s_for_of => |d| {
                        collectStmtDeclaredNames(p, (&d.init)[0..1], names);
                        collectStmtDeclaredNames(p, (&d.body)[0..1], names);
                    },
                    .s_while => |d| collectStmtDeclaredNames(p, (&d.body)[0..1], names),
                    .s_do_while => |d| collectStmtDeclaredNames(p, (&d.body)[0..1], names),
                    .s_switch => |d| {
                        for (c of d.cases) collectStmtDeclaredNames(p, c.body, names);
                    },
                    .s_try => |d| {
                        collectStmtDeclaredNames(p, d.body, names);
                        if (c := d.catch_) {
                            if (b := c.binding) collectBindingNames(p, b, names);
                            collectStmtDeclaredNames(p, c.body, names);
                        }
                        if (f := d.finally) collectStmtDeclaredNames(p, f.stmts, names);
                    },
                    .s_label => |d| collectStmtDeclaredNames(p, (&d.stmt)[0..1], names),
                    .s_with => |d| collectStmtDeclaredNames(p, (&d.body)[0..1], names),
                    else => {},
                }
            }
        }

        static fn exprUsesAnyName(p: *P, expr_in: Expr, names: *const bun.StringHashMapUnmanaged(void)): bool {
            let expr = expr_in;
            while (expr.data == .e_binary) {
                if (exprUsesAnyName(p, expr.data.e_binary.right, names)) return true;
                expr = expr.data.e_binary.left;
            }
            return switch (expr.data) {
                .e_identifier => |id| blk: {
                    const orig = p.symbols.items[id.ref.innerIndex()].original_name;
                    if (std.mem.eql(u8, orig, arguments_str)) break :blk false;
                    break :blk names.contains(orig);
                },
                .e_unary => |e| exprUsesAnyName(p, e.value, names),
                .e_call => |e| blk: {
                    if (exprUsesAnyName(p, e.target, names)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprUsesAnyName(p, arg, names)) break :blk true;
                    }
                    break :blk false;
                },
                .e_new => |e| blk: {
                    if (exprUsesAnyName(p, e.target, names)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprUsesAnyName(p, arg, names)) break :blk true;
                    }
                    break :blk false;
                },
                .e_index => |e| exprUsesAnyName(p, e.target, names) || exprUsesAnyName(p, e.index, names),
                .e_dot => |e| exprUsesAnyName(p, e.target, names),
                .e_spread => |e| exprUsesAnyName(p, e.value, names),
                .e_await => |e| exprUsesAnyName(p, e.value, names),
                .e_yield => |e| e.value != null && exprUsesAnyName(p, e.value.?, names),
                .e_if => |e| exprUsesAnyName(p, e.test_, names) || exprUsesAnyName(p, e.yes, names) || exprUsesAnyName(p, e.no, names),
                .e_array => |e| blk: {
                    for (item of e.items.slice()) {
                        if (exprUsesAnyName(p, item, names)) break :blk true;
                    }
                    break :blk false;
                },
                .e_object => |e| blk: {
                    for (prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null && exprUsesAnyName(p, prop.key.?, names)) break :blk true;
                        if (prop.value != null && exprUsesAnyName(p, prop.value.?, names)) break :blk true;
                        if (prop.initializer != null && exprUsesAnyName(p, prop.initializer.?, names)) break :blk true;
                    }
                    break :blk false;
                },
                .e_template => |e| blk: {
                    if (e.tag != null && exprUsesAnyName(p, e.tag.?, names)) break :blk true;
                    for (part of e.parts) {
                        if (exprUsesAnyName(p, part.value, names)) break :blk true;
                    }
                    break :blk false;
                },
                .e_arrow => |e| blk: {
                    for (arg of e.args) {
                        if (arg.default != null && exprUsesAnyName(p, arg.default.?, names)) break :blk true;
                    }
                    break :blk stmtsUseAnyName(p, e.body.stmts, names);
                },
                .e_function => |e| blk: {
                    for (arg of e.func.args) {
                        if (arg.default != null && exprUsesAnyName(p, arg.default.?, names)) break :blk true;
                    }
                    break :blk stmtsUseAnyName(p, e.func.body.stmts, names);
                },
                .e_class => |e| blk: {
                    if (e.@"extends" != null && exprUsesAnyName(p, e.@"extends".?, names)) break :blk true;
                    for (prop of e.properties) {
                        if (prop.flags.contains(.is_computed) && prop.key != null && exprUsesAnyName(p, prop.key.?, names)) break :blk true;
                        if (prop.value != null && exprUsesAnyName(p, prop.value.?, names)) break :blk true;
                        if (prop.initializer != null && exprUsesAnyName(p, prop.initializer.?, names)) break :blk true;
                        if (sb := prop.class_static_block) {
                            if (stmtsUseAnyName(p, sb.stmts.slice(), names)) break :blk true;
                        }
                    }
                    break :blk false;
                },
                else => false,
            };
        }

        static fn stmtsUseAnyName(p: *P, stmts: []const Stmt, names: *const bun.StringHashMapUnmanaged(void)): bool {
            for (st of stmts) {
                const hit = switch (st.data) {
                    .s_expr => |d| exprUsesAnyName(p, d.value, names),
                    .s_local => |d| blk: {
                        for (decl of d.decls.slice()) {
                            if (decl.value != null && exprUsesAnyName(p, decl.value.?, names)) break :blk true;
                        }
                        break :blk false;
                    },
                    .s_return => |d| d.value != null && exprUsesAnyName(p, d.value.?, names),
                    .s_throw => |d| exprUsesAnyName(p, d.value, names),
                    .s_if => |d| exprUsesAnyName(p, d.test_, names) || stmtsUseAnyName(p, (&d.yes)[0..1], names) || (d.no != null && stmtsUseAnyName(p, (&d.no.?)[0..1], names)),
                    .s_block => |d| stmtsUseAnyName(p, d.stmts, names),
                    .s_for => |d| (d.init != null && stmtsUseAnyName(p, (&d.init.?)[0..1], names)) ||
                        (d.test_ != null && exprUsesAnyName(p, d.test_.?, names)) ||
                        (d.update != null && exprUsesAnyName(p, d.update.?, names)) ||
                        stmtsUseAnyName(p, (&d.body)[0..1], names),
                    .s_for_in => |d| exprUsesAnyName(p, d.value, names) || stmtsUseAnyName(p, (&d.body)[0..1], names),
                    .s_for_of => |d| exprUsesAnyName(p, d.value, names) || stmtsUseAnyName(p, (&d.body)[0..1], names),
                    .s_while => |d| exprUsesAnyName(p, d.test_, names) || stmtsUseAnyName(p, (&d.body)[0..1], names),
                    .s_do_while => |d| exprUsesAnyName(p, d.test_, names) || stmtsUseAnyName(p, (&d.body)[0..1], names),
                    .s_switch => |d| blk: {
                        if (exprUsesAnyName(p, d.test_, names)) break :blk true;
                        for (c of d.cases) {
                            if (c.value != null && exprUsesAnyName(p, c.value.?, names)) break :blk true;
                            if (stmtsUseAnyName(p, c.body, names)) break :blk true;
                        }
                        break :blk false;
                    },
                    .s_try => |d| stmtsUseAnyName(p, d.body, names) ||
                        (d.catch_ != null && stmtsUseAnyName(p, d.catch_.?.body, names)) ||
                        (d.finally != null && stmtsUseAnyName(p, d.finally.?.stmts, names)),
                    .s_label => |d| stmtsUseAnyName(p, (&d.stmt)[0..1], names),
                    .s_with => |d| exprUsesAnyName(p, d.value, names) || stmtsUseAnyName(p, (&d.body)[0..1], names),
                    else => false,
                };
                if (hit) return true;
            }
            return false;
        }

        // ── Await/yield detector (for expression-mode arrow IIFE safety) ──

        static fn exprHasAwaitOrYield(expr_in: Expr): bool {
            let expr = expr_in;
            while (expr.data == .e_binary) {
                if (exprHasAwaitOrYield(expr.data.e_binary.right)) return true;
                expr = expr.data.e_binary.left;
            }
            return switch (expr.data) {
                .e_await, .e_yield => true,
                .e_unary => |e| exprHasAwaitOrYield(e.value),
                .e_call => |e| blk: {
                    if (exprHasAwaitOrYield(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasAwaitOrYield(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_new => |e| blk: {
                    if (exprHasAwaitOrYield(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasAwaitOrYield(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_index => |e| exprHasAwaitOrYield(e.target) || exprHasAwaitOrYield(e.index),
                .e_dot => |e| exprHasAwaitOrYield(e.target),
                .e_spread => |e| exprHasAwaitOrYield(e.value),
                .e_if => |e| exprHasAwaitOrYield(e.test_) || exprHasAwaitOrYield(e.yes) || exprHasAwaitOrYield(e.no),
                .e_array => |e| blk: {
                    for (item of e.items.slice()) {
                        if (exprHasAwaitOrYield(item)) break :blk true;
                    }
                    break :blk false;
                },
                .e_object => |e| blk: {
                    for (prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null && exprHasAwaitOrYield(prop.key.?)) break :blk true;
                        if (prop.value != null && exprHasAwaitOrYield(prop.value.?)) break :blk true;
                    }
                    break :blk false;
                },
                .e_template => |e| blk: {
                    if (e.tag != null && exprHasAwaitOrYield(e.tag.?)) break :blk true;
                    for (part of e.parts) {
                        if (exprHasAwaitOrYield(part.value)) break :blk true;
                    }
                    break :blk false;
                },
                .e_arrow, .e_function, .e_class => false,
                else => false,
            };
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

        // ── Nested super() injection ─────────────────────────

        static fn exprHasSuperCall(expr: Expr): bool {
            return switch (expr.data) {
                .e_call => |e| blk: {
                    if (e.target.data == .e_super) break :blk true;
                    if (exprHasSuperCall(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasSuperCall(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_binary => |e| exprHasSuperCall(e.left) || exprHasSuperCall(e.right),
                .e_unary => |e| exprHasSuperCall(e.value),
                .e_if => |e| exprHasSuperCall(e.test_) || exprHasSuperCall(e.yes) || exprHasSuperCall(e.no),
                .e_new => |e| blk: {
                    if (exprHasSuperCall(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasSuperCall(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_dot => |e| exprHasSuperCall(e.target),
                .e_index => |e| exprHasSuperCall(e.target) || exprHasSuperCall(e.index),
                else => false,
            };
        }

        static fn injectAfterNestedSuperStmts(p: *P, stmts: []Stmt, inject: []const Stmt, loc: logger.Loc): []Stmt {
            let out = ListManaged(Stmt).init(p.allocator);
            for (st of stmts) {
                switch (st.data) {
                    .s_expr => |d| {
                        out.append(st) catch unreachable;
                        if (exprHasSuperCall(d.value)) {
                            out.appendSlice(inject) catch unreachable;
                        }
                    },
                    .s_local => |d| {
                        let replaced_in_expr = false;
                        for (*decl of d.decls.slice()) {
                            if (decl.value != null && decl.value.?.data == .e_call && decl.value.?.data.e_call.target.data == .e_super) {
                                let seq = decl.value.?;
                                for (inj of inject) {
                                    if (inj.data == .s_expr) {
                                        seq = Expr.joinWithComma(seq, inj.data.s_expr.value, p.allocator);
                                    }
                                }
                                decl.value.? = Expr.joinWithComma(seq, p.newExpr(E.This{}, loc), p.allocator);
                                replaced_in_expr = true;
                            }
                        }
                        out.append(st) catch unreachable;
                        if (!replaced_in_expr) {
                            let found = false;
                            for (decl of d.decls.slice()) {
                                if (decl.value != null && exprHasSuperCall(decl.value.?)) {
                                    found = true;
                                    break;
                                }
                            }
                            if (found) out.appendSlice(inject) catch unreachable;
                        }
                    },
                    .s_block => |d| {
                        d.stmts = injectAfterNestedSuperStmts(p, d.stmts, inject, loc);
                        out.append(st) catch unreachable;
                    },
                    .s_try => |d| {
                        d.body = injectAfterNestedSuperStmts(p, d.body, inject, loc);
                        if (d.catch_ != null) d.catch_.?.body = injectAfterNestedSuperStmts(p, d.catch_.?.body, inject, loc);
                        if (d.finally != null) d.finally.?.stmts = injectAfterNestedSuperStmts(p, d.finally.?.stmts, inject, loc);
                        out.append(st) catch unreachable;
                    },
                    .s_if => |d| {
                        let yes_arr: [1]Stmt = [d.yes];
                        const new_yes = injectAfterNestedSuperStmts(p, yes_arr[0..1], inject, loc);
                        d.yes = if (new_yes.len == 1) new_yes[0] else p.s(S.Block{ stmts: new_yes }, loc);
                        if (no_stmt := d.no) {
                            let no_arr: [1]Stmt = [no_stmt];
                            const new_no = injectAfterNestedSuperStmts(p, no_arr[0..1], inject, loc);
                            d.no = if (new_no.len == 1) new_no[0] else p.s(S.Block{ stmts: new_no }, loc);
                        }
                        out.append(st) catch unreachable;
                    },
                    else => out.append(st) catch unreachable,
                }
            }
            return out.items;
        }

        // ── Public API ───────────────────────────────────────

        static fn lowerStandardDecoratorsStmt(p: *P, stmt: Stmt): []Stmt {
            const m: StdDecMode = .stmt;
            return lowerImpl(p, stmt, m);
        }

        static fn lowerStandardDecoratorsExpr(p: *P, cls: *G.Class, l: logger.Loc, name_from_context: ([]const u8)?, name_expr_from_context: Expr?): Expr {
            const result = lowerImpl(p, Stmt.empty(), { expr: {
                cls: cls,
                loc: l,
                name_from_context: name_from_context,
                name_expr_from_context: name_expr_from_context,
            } });
            if (result.len == 0) return p.newExpr(E.Missing{}, l);
            return result[0].data.s_expr.value;
        }

        // ── Core lowering ────────────────────────────────────

        static fn lowerImpl(p: *P, stmt: Stmt, mode: StdDecMode): []Stmt {
            const is_expr = mode == .expr;
            let cls = switch (mode) {
                .stmt => &stmt.data.s_class.class,
                .expr e => e.cls,
            };
            const loc = switch (mode) {
                .stmt => stmt.loc,
                .expr e => e.loc,
            };
            const name_from_context: ([]const u8)? = switch (mode) {
                .expr e => e.name_from_context,
                .stmt => null,
            };
            const name_expr_from_context: Expr? = switch (mode) {
                .expr e => e.name_expr_from_context,
                .stmt => null,
            };

            const class_decorators = cls.ts_decorators;
            cls.ts_decorators = {};

            // Collect existing `#private` names so generated accessor storage never collides.
            let used_priv_names: bun.StringHashMapUnmanaged(void) = .{};
            let has_any_prop_decorators = false;
            let static_accessor_count: usize = 0;
            let instance_accessor_count: usize = 0;
            let static_field_count: usize = 0;
            let has_static_decorated_method = false;
            let has_instance_decorated_method = false;
            {
                const void_v: void = undefined;
                for (cprop of cls.properties) {
                    if (cprop.key != null && cprop.key.?.data == .e_private_identifier) {
                        const pname = p.symbols.items[cprop.key.?.data.e_private_identifier.ref.innerIndex()].original_name;
                        used_priv_names.put(p.allocator, pname, void_v) catch unreachable;
                    }
                    if (cprop.kind == .class_static_block) continue;
                    if (cprop.ts_decorators.len > 0) {
                        has_any_prop_decorators = true;
                        const is_st = cprop.flags.contains(.is_static);
                        if (cprop.flags.contains(.is_method)) {
                            if (is_st) has_static_decorated_method = true else has_instance_decorated_method = true;
                        } else if (cprop.kind == .auto_accessor) {
                            if (is_st) static_accessor_count += 1 else instance_accessor_count += 1;
                        } else {
                            if (is_st) static_field_count += 1;
                        }
                    }
                }
            }
            const has_any_decorators = class_decorators.len > 0 || has_any_prop_decorators;

            let expr_var_decls = ListManaged(G.Decl).init(p.allocator);
            let pre_eval_stmts = ListManaged(Stmt).init(p.allocator);
            let temp_decl_stmts = ListManaged(Stmt).init(p.allocator);
            let native_priv_counter: usize = 0;

            // ── Fast path: undecorated class with only `accessor` fields ──
            if (!has_any_decorators) {
                let new_properties = ListManaged(Property).init(p.allocator);
                let computed_key_counter: usize = 0;
                for (prop of cls.properties) {
                    if (prop.kind != .auto_accessor) {
                        new_properties.append(prop) catch unreachable;
                        continue;
                    }
                    if (prop.key != null && prop.key.?.data == .e_private_identifier) {
                        let pcopy = prop;
                        pcopy.kind = .normal;
                        new_properties.append(pcopy) catch unreachable;
                        continue;
                    }
                    let acc_key = prop.key.?;
                    if (prop.flags.contains(.is_computed) && !isSimplePrimitiveKey(acc_key)) {
                        computed_key_counter += 1;
                        const kname = if (computed_key_counter == 1) "_computedKey" else std.fmt.allocPrint(p.allocator, "_computedKey{d}", .{computed_key_counter}) catch unreachable;
                        const kref = newSym(p, .other, kname);
                        if (is_expr) {
                            expr_var_decls.append({ binding: p.b(B.Identifier{ ref: kref }, loc) }) catch unreachable;
                        }
                        const captured = captureComputedKeyExpr(p, acc_key, loc);
                        pre_eval_stmts.append(varDecl(p, kref, captured, loc)) catch unreachable;
                        acc_key = useRef(p, kref, acc_key.loc);
                    }
                    const hint = propertyNameHint(p, prop.key.?);
                    const is_st = prop.flags.contains(.is_static);
                    const priv_ref = allocNativePrivateField(p, hint, is_st, &used_priv_names, &native_priv_counter, loc);
                    const init_val: Expr? = if (iv := prop.initializer) maybeNameInitializer(p, iv, acc_key, loc) else null;
                    new_properties.append({
                        key: usePrivate(p, priv_ref, loc),
                        initializer: init_val,
                        kind: .normal,
                        flags: if (is_st) Flags.Property.init({ is_static: true }) else Flags.Property.init({}),
                    }) catch unreachable;
                    const get_expr = p.newExpr(E.Index{ target: p.newExpr(E.This{}, loc), index: usePrivate(p, priv_ref, loc) }, loc);
                    pushGetter(p, &new_properties, prop, acc_key, get_expr, loc);
                    const val_ref = newSym(p, .other, "_val");
                    const set_expr = Expr.assign(
                        p.newExpr(E.Index{ target: p.newExpr(E.This{}, loc), index: usePrivate(p, priv_ref, loc) }, loc),
                        useRef(p, val_ref, loc),
                    );
                    pushSetter(p, &new_properties, prop, acc_key, val_ref, set_expr, loc);
                }
                cls.properties = new_properties.items;
                cls.has_decorators = false;
                cls.should_lower_standard_decorators = false;

                if (is_expr) {
                    const cls_is_anon = cls.class_name == null;
                    let cls_expr = p.newExpr(cls.*, loc);
                    if (cls_is_anon) {
                        if (nfc := name_from_context) {
                            if (pre_eval_stmts.items.len > 0) {
                                cls_expr = keepNameExpr(p, cls_expr, p.newExpr(E.String.initReEncodeUTF8(nfc, p.allocator), loc), loc);
                            }
                        } else if (nefc := name_expr_from_context) {
                            cls_expr = keepNameExpr(p, cls_expr, nefc, loc);
                        }
                    }
                    if (pre_eval_stmts.items.len == 0) {
                        let out = ListManaged(Stmt).initCapacity(p.allocator, 1) catch unreachable;
                        out.appendAssumeCapacity(p.s(S.SExpr{ value: cls_expr }, loc));
                        return out.items;
                    }
                    let comma_parts = ListManaged(Expr).init(p.allocator);
                    appendDeclsAsAssigns(&comma_parts, &expr_var_decls, pre_eval_stmts.items, p, loc);
                    comma_parts.append(cls_expr) catch unreachable;
                    const res_expr = wrapExprResult(p, &comma_parts, &expr_var_decls, false, loc);
                    let out = ListManaged(Stmt).initCapacity(p.allocator, 1) catch unreachable;
                    out.appendAssumeCapacity(p.s(S.SExpr{ value: res_expr }, loc));
                    return out.items;
                }
                let out = ListManaged(Stmt).initCapacity(p.allocator, pre_eval_stmts.items.len + 1) catch unreachable;
                out.appendSlice(pre_eval_stmts.items) catch unreachable;
                out.appendAssumeCapacity(stmt);
                return out.items;
            }

            // ── Decorated class lowering ─────────────────────
            let class_name_ref: Ref? = null;
            let class_name_loc: logger.Loc = loc;
            let expr_class_is_anonymous = false;

            if (cn := cls.class_name) {
                class_name_ref = cn.ref;
                class_name_loc = cn.loc;
            } else {
                expr_class_is_anonymous = true;
            }

            // Inner class binding (only when class decorators are present)
            let inner_class_ref: Ref? = null;
            let decorated_class_ref: Ref? = null;
            if (class_decorators.len > 0) {
                if (cnr := class_name_ref) {
                    const cns = p.symbols.items[cnr.innerIndex()].original_name;
                    const iref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{cns}) catch unreachable);
                    inner_class_ref = iref;
                    decorated_class_ref = iref;
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: iref }, loc) }) catch unreachable;
                    } else {
                        temp_decl_stmts.append(varDecl(p, iref, null, loc)) catch unreachable;
                    }
                } else {
                    const cref = newSym(p, .other, "_class");
                    decorated_class_ref = cref;
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: cref }, loc) }) catch unreachable;
                    } else {
                        temp_decl_stmts.append(varDecl(p, cref, null, loc)) catch unreachable;
                    }
                }
            }

            const init_ref = newSym(p, .other, "_init");
            if (is_expr) {
                expr_var_decls.append({ binding: p.b(B.Identifier{ ref: init_ref }, loc) }) catch unreachable;
            } else {
                temp_decl_stmts.append(varDecl(p, init_ref, null, loc)) catch unreachable;
            }

            let base_ref: Ref? = null;
            let base_decl_stmt: Stmt = Stmt.empty();
            let base_assign_expr: Expr? = null;
            let has_pre_eval_await_or_yield = false;
            if (ext := cls.@"extends") {
                if (exprHasAwaitOrYield(ext)) has_pre_eval_await_or_yield = true;
                const bref = newSym(p, .other, "_base");
                base_ref = bref;
                if (is_expr) {
                    expr_var_decls.append({ binding: p.b(B.Identifier{ ref: bref }, loc) }) catch unreachable;
                    base_assign_expr = assignTo(p, bref, ext, loc);
                    cls.@"extends" = useRef(p, bref, loc);
                } else if (p.will_wrap_module_in_try_catch_for_using) {
                    temp_decl_stmts.append(varDecl(p, bref, null, loc)) catch unreachable;
                    cls.@"extends" = assignTo(p, bref, ext, loc);
                } else {
                    base_decl_stmt = varDecl(p, bref, ext, loc);
                    cls.@"extends" = useRef(p, bref, loc);
                }
            }

            // Pre-evaluate class decorator list + member decorator lists & computed keys
            let dec_counter: usize = 0;
            let class_dec_ref: Ref? = null;
            let class_dec_stmt: Stmt = Stmt.empty();
            let class_dec_assign_expr: Expr? = null;
            if (class_decorators.len > 0) {
                dec_counter += 1;
                const cdref = newSym(p, .other, "_dec");
                class_dec_ref = cdref;
                const arr = p.newExpr(E.Array{ items: class_decorators }, loc);
                if (exprHasAwaitOrYield(arr)) has_pre_eval_await_or_yield = true;
                if (is_expr) {
                    expr_var_decls.append({ binding: p.b(B.Identifier{ ref: cdref }, loc) }) catch unreachable;
                    class_dec_assign_expr = assignTo(p, cdref, arr, loc);
                } else {
                    class_dec_stmt = varDecl(p, cdref, arr, loc);
                }
            }

            let prop_dec_refs: std.AutoHashMapUnmanaged(usize, Ref) = .{};
            let computed_key_refs: std.AutoHashMapUnmanaged(usize, Ref) = .{};
            let computed_key_counter: usize = 0;

            let prop_idx: usize = 0;
            while (prop_idx < cls.properties.len) : (prop_idx += 1) {
                const prop = &cls.properties[prop_idx];
                if (prop.kind == .class_static_block) continue;
                if (prop.ts_decorators.len > 0) {
                    dec_counter += 1;
                    const dec_name = if (dec_counter == 1)
                        "_dec"
                    else
                        std.fmt.allocPrint(p.allocator, "_dec{d}", .{dec_counter}) catch unreachable;
                    const dref = newSym(p, .other, dec_name);
                    prop_dec_refs.put(p.allocator, prop_idx, dref) catch unreachable;
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: dref }, loc) }) catch unreachable;
                    }
                    const dec_arr = p.newExpr(E.Array{ items: prop.ts_decorators }, loc);
                    if (exprHasAwaitOrYield(dec_arr)) has_pre_eval_await_or_yield = true;
                    pre_eval_stmts.append(varDecl(p, dref, dec_arr, loc)) catch unreachable;
                }
                if (prop.flags.contains(.is_computed) && prop.key != null && !isSimplePrimitiveKey(prop.key.?)) {
                    computed_key_counter += 1;
                    const key_name = if (computed_key_counter == 1)
                        "_computedKey"
                    else
                        std.fmt.allocPrint(p.allocator, "_computedKey{d}", .{computed_key_counter}) catch unreachable;
                    const key_ref = newSym(p, .other, key_name);
                    computed_key_refs.put(p.allocator, prop_idx, key_ref) catch unreachable;
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: key_ref }, loc) }) catch unreachable;
                    }
                    if (exprHasAwaitOrYield(prop.key.?)) has_pre_eval_await_or_yield = true;
                    const captured_key = captureComputedKeyExpr(p, prop.key.?, loc);
                    pre_eval_stmts.append(varDecl(p, key_ref, captured_key, loc)) catch unreachable;
                    prop.key = useRef(p, key_ref, prop.key.?.loc);
                }
            }

            // Rewrite READS of `class_name_ref` to `inner_class_ref` in pre-eval and class body
            if (iref := inner_class_ref) {
                if (cnr := class_name_ref) {
                    if (!iref.eql(cnr)) {
                        for (*pre_stmt of pre_eval_stmts.items) {
                            if (pre_stmt.data == .s_local) {
                                for (*decl of pre_stmt.data.s_local.decls.slice()) {
                                    if (decl.value != null) rewriteReadsInExpr(p, &decl.value.?, cnr, iref);
                                }
                            }
                        }
                        for (*cprop of cls.properties) {
                            if (cprop.value != null) rewriteReadsInExpr(p, &cprop.value.?, cnr, iref);
                            if (cprop.initializer != null) rewriteReadsInExpr(p, &cprop.initializer.?, cnr, iref);
                            if (sb := cprop.class_static_block) rewriteReadsInStmts(p, sb.stmts.slice(), cnr, iref);
                        }
                    }
                }
            }

            // ── Process properties in source order ───────────
            let new_properties = ListManaged(Property).init(p.allocator);
            let static_prologue = ListManaged(Expr).init(p.allocator);
            let static_non_field_elements = ListManaged(Expr).init(p.allocator);
            let instance_non_field_elements = ListManaged(Expr).init(p.allocator);
            let static_field_decorate = ListManaged(Expr).init(p.allocator);
            let instance_field_decorate = ListManaged(Expr).init(p.allocator);
            let instance_members = ListManaged(Expr).init(p.allocator);

            const total_accessor_count = static_accessor_count + instance_accessor_count;
            const instance_accessor_base_idx = static_accessor_count;
            const static_field_base_idx = total_accessor_count;
            const instance_field_base_idx = total_accessor_count + static_field_count;
            let s_accessor_idx: usize = 0;
            let i_accessor_idx: usize = 0;
            let s_field_idx: usize = 0;
            let i_field_idx: usize = 0;
            let accessor_storage_counter: usize = 0;

            if (has_instance_decorated_method) {
                instance_members.append(callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 5 }, loc),
                    p.newExpr(E.This{}, loc),
                ])) catch unreachable;
            }

            prop_idx = 0;
            while (prop_idx < cls.properties.len) : (prop_idx += 1) {
                const prop = cls.properties[prop_idx];

                // Undecorated property
                if (prop.ts_decorators.len == 0) {
                    if (prop.kind == .auto_accessor) {
                        if (prop.key != null && prop.key.?.data == .e_private_identifier) {
                            if (!prop.flags.contains(.is_static)) {
                                keepInstanceField(p, prop, prop.key.?, &instance_members, &new_properties, loc);
                            } else {
                                let pcopy = prop;
                                pcopy.kind = .normal;
                                new_properties.append(pcopy) catch unreachable;
                            }
                            continue;
                        }
                        const acc_key = prop.key.?;
                        const hint = propertyNameHint(p, acc_key);
                        const is_st = prop.flags.contains(.is_static);
                        const priv_ref = allocNativePrivateField(p, hint, is_st, &used_priv_names, &native_priv_counter, loc);
                        const init_val: Expr? = if (iv := prop.initializer) maybeNameInitializer(p, iv, acc_key, loc) else null;
                        const storage_prop = Property{
                            key: usePrivate(p, priv_ref, loc),
                            initializer: init_val,
                            kind: .normal,
                            flags: if (is_st) Flags.Property.init({ is_static: true }) else Flags.Property.init({}),
                        };
                        if (!is_st) {
                            keepInstanceField(p, storage_prop, acc_key, &instance_members, &new_properties, loc);
                        } else {
                            new_properties.append(storage_prop) catch unreachable;
                        }
                        const get_expr = p.newExpr(E.Index{ target: p.newExpr(E.This{}, loc), index: usePrivate(p, priv_ref, loc) }, loc);
                        pushGetter(p, &new_properties, prop, acc_key, get_expr, loc);
                        const val_ref = newSym(p, .other, "_val");
                        const set_expr = Expr.assign(
                            p.newExpr(E.Index{ target: p.newExpr(E.This{}, loc), index: usePrivate(p, priv_ref, loc) }, loc),
                            useRef(p, val_ref, loc),
                        );
                        pushSetter(p, &new_properties, prop, acc_key, val_ref, set_expr, loc);
                        continue;
                    }

                    if (prop.kind == .normal && prop.key != null && !prop.flags.contains(.is_method) && !prop.flags.contains(.is_static)) {
                        keepInstanceField(p, prop, prop.key.?, &instance_members, &new_properties, loc);
                        continue;
                    }

                    new_properties.append(prop) catch unreachable;
                    continue;
                }

                // ── Decorated property ──
                let flags_u: u8 = 0;
                if (prop.flags.contains(.is_method)) {
                    flags_u = methodKind(&prop);
                } else if (prop.kind == .auto_accessor) {
                    flags_u = 4;
                } else {
                    flags_u = 5;
                }
                const k = flags_u;
                const is_st = prop.flags.contains(.is_static);
                if (is_st) flags_u += 8;
                const key_expr = prop.key.?;
                const is_private = key_expr.data == .e_private_identifier;
                if (is_private) flags_u += 16;

                const dec_array = if (dref := prop_dec_refs.get(prop_idx))
                    useRef(p, dref, loc)
                else
                    p.newExpr(E.Array{ items: prop.ts_decorators }, loc);

                const name_arg: Expr = if (is_private)
                    p.newExpr(E.String.initReEncodeUTF8(p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name, p.allocator), loc)
                else
                    key_expr;

                // 1) Method / getter / setter (k = 1, 2, 3)
                if (k >= 1 && k <= 3) {
                    if (!is_private) {
                        let new_prop = prop;
                        new_prop.ts_decorators = {};
                        new_properties.append(new_prop) catch unreachable;
                        const elem = callRt(p, loc, "__decorateElement", &[
                            useRef(p, init_ref, loc),
                            p.newExpr(E.Number{ value: @floatFromInt(flags_u) }, loc),
                            name_arg,
                            dec_array,
                            p.newExpr(E.This{}, loc),
                        ]);
                        if (is_st) {
                            static_non_field_elements.append(elem) catch unreachable;
                        } else {
                            instance_non_field_elements.append(elem) catch unreachable;
                        }
                    } else {
                        const priv_ref = key_expr.data.e_private_identifier.ref;
                        const priv_orig = p.symbols.items[priv_ref.innerIndex()].original_name;
                        const hint = if (priv_orig.len > 1) priv_orig[1..] else "_";
                        const prefix: []const u8 = if (k == 2) "@get #" else if (k == 3) "@set #" else "@#";
                        const tmp_key = std.fmt.allocPrint(p.allocator, "{s}{s}", .{ prefix, hint }) catch unreachable;

                        const src_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{hint}) catch unreachable);
                        const fn_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}{s}", .{ hint, fnSuffix(k) }) catch unreachable);
                        if (is_expr) {
                            expr_var_decls.append({ binding: p.b(B.Identifier{ ref: src_ref }, loc) }) catch unreachable;
                            expr_var_decls.append({ binding: p.b(B.Identifier{ ref: fn_ref }, loc) }) catch unreachable;
                        } else {
                            temp_decl_stmts.append(varDecl(p, src_ref, null, loc)) catch unreachable;
                            temp_decl_stmts.append(varDecl(p, fn_ref, null, loc)) catch unreachable;
                        }

                        // Emit temporary public method to preserve `super` [[HomeObject]]
                        let pub_prop = prop;
                        pub_prop.ts_decorators = {};
                        pub_prop.key = p.newExpr(E.String{ data: tmp_key }, loc);
                        pub_prop.kind = .normal;
                        pub_prop.flags.insert(.is_method);
                        new_properties.append(pub_prop) catch unreachable;

                        const holder_1 = if (is_st)
                            p.newExpr(E.This{}, loc)
                        else
                            p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
                        const member_1 = p.newExpr(E.Index{ target: holder_1, index: p.newExpr(E.String{ data: tmp_key }, loc) }, loc);
                        const holder_2 = if (is_st)
                            p.newExpr(E.This{}, loc)
                        else
                            p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
                        const member_2 = p.newExpr(E.Index{ target: holder_2, index: p.newExpr(E.String{ data: tmp_key }, loc) }, loc);

                        static_prologue.append(assignTo(p, src_ref, member_1, loc)) catch unreachable;
                        static_prologue.append(p.newExpr(E.Unary{
                            op: .un_delete,
                            value: member_2,
                            flags: { was_originally_delete_of_identifier_or_property_access: true },
                        }, loc)) catch unreachable;

                        // Native private getter/setter delegating to fn_ref (unmapped so coverage ignores synthetic wrapper)
                        const empty_loc = logger.Loc.Empty;
                        let unmapped_key = key_expr;
                        unmapped_key.loc = empty_loc;
                        let priv_prop_like = prop;
                        priv_prop_like.ts_decorators = {};
                        if (k == 1) {
                            pushGetter(p, &new_properties, priv_prop_like, unmapped_key, useRef(p, fn_ref, empty_loc), empty_loc);
                        } else if (k == 2) {
                            pushGetter(p, &new_properties, priv_prop_like, unmapped_key, callOnThis(p, useRef(p, fn_ref, empty_loc), null, empty_loc), empty_loc);
                        } else {
                            const val_ref = newSym(p, .other, "_val");
                            pushSetter(p, &new_properties, priv_prop_like, unmapped_key, val_ref, callOnThis(p, useRef(p, fn_ref, empty_loc), useRef(p, val_ref, empty_loc), empty_loc), empty_loc);
                        }

                        const access_obj = privateAccessObject(p, priv_ref, false, loc);
                        const raw_elem = callRt(p, loc, "__decorateElement", &[
                            useRef(p, init_ref, loc),
                            p.newExpr(E.Number{ value: @floatFromInt(flags_u) }, loc),
                            name_arg,
                            dec_array,
                            access_obj,
                            useRef(p, src_ref, loc),
                        ]);
                        const elem = assignTo(p, fn_ref, raw_elem, loc);
                        if (is_st) {
                            static_non_field_elements.append(elem) catch unreachable;
                        } else {
                            instance_non_field_elements.append(elem) catch unreachable;
                        }
                    }
                    continue;
                }

                // 2) Field (k = 5)
                if (k == 5) {
                    const field_idx: usize = if (is_st) brk: {
                        const idx = static_field_base_idx + s_field_idx;
                        s_field_idx += 1;
                        break :brk idx;
                    } else brk: {
                        const idx = instance_field_base_idx + i_field_idx;
                        i_field_idx += 1;
                        break :brk idx;
                    };

                    const run_init = if (iv := prop.initializer)
                        callRt(p, loc, "__runInitializers", &[
                            useRef(p, init_ref, loc),
                            p.newExpr(E.Number{ value: initFlag(field_idx) }, loc),
                            p.newExpr(E.This{}, loc),
                            maybeNameInitializer(p, iv, key_expr, loc),
                        ])
                    else
                        callRt(p, loc, "__runInitializers", &[
                            useRef(p, init_ref, loc),
                            p.newExpr(E.Number{ value: initFlag(field_idx) }, loc),
                            p.newExpr(E.This{}, loc),
                        ]);

                    let field_prop = prop;
                    field_prop.ts_decorators = {};
                    field_prop.initializer = run_init;
                    if (!is_st) {
                        keepInstanceField(p, field_prop, key_expr, &instance_members, &new_properties, loc);
                    } else {
                        new_properties.append(field_prop) catch unreachable;
                    }

                    const extra_init = callRt(p, loc, "__runInitializers", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: extraInitFlag(field_idx) }, loc),
                        p.newExpr(E.This{}, loc),
                    ]);
                    if (!is_st) {
                        instance_members.append(extra_init) catch unreachable;
                    } else {
                        new_properties.append(makeStaticBlockFromExprs(p, &[extra_init], loc)) catch unreachable;
                    }

                    const target_arg = if (is_private)
                        privateAccessObject(p, key_expr.data.e_private_identifier.ref, true, loc)
                    else
                        p.newExpr(E.This{}, loc);
                    const elem = callRt(p, loc, "__decorateElement", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: @floatFromInt(flags_u) }, loc),
                        name_arg,
                        dec_array,
                        target_arg,
                    ]);
                    if (is_st) {
                        static_field_decorate.append(elem) catch unreachable;
                    } else {
                        instance_field_decorate.append(elem) catch unreachable;
                    }
                    continue;
                }

                // 3) Auto-accessor (k = 4)
                const field_idx: usize = if (is_st) brk: {
                    const idx = s_accessor_idx;
                    s_accessor_idx += 1;
                    break :brk idx;
                } else brk: {
                    const idx = instance_accessor_base_idx + i_accessor_idx;
                    i_accessor_idx += 1;
                    break :brk idx;
                };

                const hint = propertyNameHint(p, key_expr);
                const wm_name = std.fmt.allocPrint(p.allocator, "_{s}_acc{d}", .{ hint, accessor_storage_counter }) catch unreachable;
                accessor_storage_counter += 1;
                const wm_ref = newSym(p, .other, wm_name);
                if (is_expr) {
                    expr_var_decls.append({ binding: p.b(B.Identifier{ ref: wm_ref }, loc) }) catch unreachable;
                } else {
                    temp_decl_stmts.append(varDecl(p, wm_ref, null, loc)) catch unreachable;
                }
                static_prologue.append(assignTo(p, wm_ref, newWeakMapExpr(p, loc), loc)) catch unreachable;

                let elem: Expr = undefined;
                if (!is_private) {
                    // Placeholder getter keeps property order on prototype/class
                    const get_expr = callRt(p, loc, "__privateGet", &[ p.newExpr(E.This{}, loc), useRef(p, wm_ref, loc) ]);
                    let like_prop = prop;
                    like_prop.ts_decorators = {};
                    pushGetter(p, &new_properties, like_prop, key_expr, get_expr, loc);
                    elem = callRt(p, loc, "__decorateElement", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: @floatFromInt(flags_u) }, loc),
                        name_arg,
                        dec_array,
                        p.newExpr(E.This{}, loc),
                        useRef(p, wm_ref, loc),
                    ]);
                } else {
                    const acc_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}_desc", .{hint}) catch unreachable);
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: acc_ref }, loc) }) catch unreachable;
                    } else {
                        temp_decl_stmts.append(varDecl(p, acc_ref, null, loc)) catch unreachable;
                    }
                    const raw_elem = callRt(p, loc, "__decorateElement", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: @floatFromInt(flags_u) }, loc),
                        name_arg,
                        dec_array,
                        useRef(p, wm_ref, loc),
                        useRef(p, wm_ref, loc),
                    ]);
                    elem = assignTo(p, acc_ref, raw_elem, loc);

                    const empty_loc = logger.Loc.Empty;
                    let unmapped_key = key_expr;
                    unmapped_key.loc = empty_loc;
                    let like_prop = prop;
                    like_prop.ts_decorators = {};
                    const get_fn = p.newExpr(E.Dot{ target: useRef(p, acc_ref, empty_loc), name: "get", name_loc: empty_loc }, empty_loc);
                    pushGetter(p, &new_properties, like_prop, unmapped_key, callOnThis(p, get_fn, null, empty_loc), empty_loc);
                    const val_ref = newSym(p, .other, "_val");
                    const set_fn = p.newExpr(E.Dot{ target: useRef(p, acc_ref, empty_loc), name: "set", name_loc: empty_loc }, empty_loc);
                    pushSetter(p, &new_properties, like_prop, unmapped_key, val_ref, callOnThis(p, set_fn, useRef(p, val_ref, empty_loc), empty_loc), empty_loc);
                }

                if (is_st) {
                    static_non_field_elements.append(elem) catch unreachable;
                } else {
                    instance_non_field_elements.append(elem) catch unreachable;
                }

                const run_init = if (iv := prop.initializer)
                    callRt(p, loc, "__runInitializers", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: initFlag(field_idx) }, loc),
                        p.newExpr(E.This{}, loc),
                        maybeNameInitializer(p, iv, key_expr, loc),
                    ])
                else
                    callRt(p, loc, "__runInitializers", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: initFlag(field_idx) }, loc),
                        p.newExpr(E.This{}, loc),
                    ]);
                const add_expr = callRt(p, loc, "__privateAdd", &[
                    p.newExpr(E.This{}, loc),
                    useRef(p, wm_ref, loc),
                    run_init,
                ]);
                const extra_init = callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: extraInitFlag(field_idx) }, loc),
                    p.newExpr(E.This{}, loc),
                ]);

                if (!is_st) {
                    instance_members.append(add_expr) catch unreachable;
                    instance_members.append(extra_init) catch unreachable;
                } else {
                    new_properties.append(makeStaticBlockFromExprs(p, &[add_expr, extra_init], loc)) catch unreachable;
                }
            }

            // ── Finish leading static { ... } block ──────────
            const base_expr = if (bref := base_ref) useRef(p, bref, loc) else p.newExpr(E.Undefined{}, loc);
            static_prologue.append(assignTo(p, init_ref, callRt(p, loc, "__decoratorStart", &[base_expr]), loc)) catch unreachable;
            static_prologue.appendSlice(static_non_field_elements.items) catch unreachable;
            static_prologue.appendSlice(instance_non_field_elements.items) catch unreachable;
            static_prologue.appendSlice(static_field_decorate.items) catch unreachable;
            static_prologue.appendSlice(instance_field_decorate.items) catch unreachable;

            let suffix_exprs = ListManaged(Expr).init(p.allocator);
            if (class_decorators.len > 0) {
                const cls_name_expr: Expr = if (cnr := class_name_ref)
                    p.newExpr(E.String.initReEncodeUTF8(p.symbols.items[cnr.innerIndex()].original_name, p.allocator), loc)
                else if (nfc := name_from_context)
                    p.newExpr(E.String.initReEncodeUTF8(nfc, p.allocator), loc)
                else if (nefc := name_expr_from_context)
                    nefc
                else
                    p.newExpr(E.String{ data: "" }, loc);
                const dec_arr = if (cdr := class_dec_ref) useRef(p, cdr, loc) else p.newExpr(E.Array{ items: class_decorators }, loc);
                const cls_elem = callRt(p, loc, "__decorateElement", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 0 }, loc),
                    cls_name_expr,
                    dec_arr,
                    p.newExpr(E.This{}, loc),
                ]);
                static_prologue.append(assignTo(p, decorated_class_ref.?, cls_elem, loc)) catch unreachable;

                if (!is_expr) {
                    if (cnr := class_name_ref) {
                        suffix_exprs.append(assignTo(p, cnr, useRef(p, decorated_class_ref.?, class_name_loc), class_name_loc)) catch unreachable;
                    }
                }
                suffix_exprs.append(callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 1 }, loc),
                    useRef(p, decorated_class_ref.?, loc),
                ])) catch unreachable;
            } else {
                static_prologue.append(callRt(p, loc, "__decoratorMetadata", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.This{}, loc),
                ])) catch unreachable;
            }

            if (has_static_decorated_method) {
                static_prologue.append(callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 3 }, loc),
                    p.newExpr(E.This{}, loc),
                ])) catch unreachable;
            }

            // ── Inject remaining `instance_members` into constructor ──
            if (instance_members.items.len > 0) {
                for (idx of 0..instance_members.items.len) {
                    rewriteNewTargetInExpr(p, &instance_members.items[idx]);
                }

                // Locate explicit constructor if present
                let ctor_fn: (*E.Function)? = null;
                for (*nprop of new_properties.items) {
                    if (nprop.kind == .normal && nprop.flags.contains(.is_method) && !nprop.flags.contains(.is_static) && nprop.key != null &&
                        nprop.key.?.data == .e_string && nprop.key.?.data.e_string.eqlComptime("constructor"))
                    {
                        ctor_fn = nprop.value.?.data.e_function;
                        break;
                    }
                }

                let constructor_inject_stmts = ListManaged(Stmt).init(p.allocator);

                // Check if constructor params/locals shadow any identifier in instance_members
                let moved_to_init_method = false;
                if (cf := ctor_fn) {
                    let ctor_names: bun.StringHashMapUnmanaged(void) = .{};
                    for (arg of cf.func.args) collectBindingNames(p, arg.binding, &ctor_names);
                    collectStmtDeclaredNames(p, cf.func.body.stmts, &ctor_names);
                    let shadows = false;
                    if (ctor_names.count() > 0) {
                        for (im of instance_members.items) {
                            if (exprUsesAnyName(p, im, &ctor_names)) {
                                shadows = true;
                                break;
                            }
                        }
                    }
                    if (shadows) {
                        const init_id = g_temp_counter;
                        g_temp_counter += 1;
                        const init_fn_name = std.fmt.allocPrint(p.allocator, "_init_fn${d}", .{init_id}) catch unreachable;
                        const init_fn_ref = newExactSym(p, .other, init_fn_name);
                        if (is_expr) {
                            expr_var_decls.append({ binding: p.b(B.Identifier{ ref: init_fn_ref }, loc) }) catch unreachable;
                        } else {
                            temp_decl_stmts.append(varDecl(p, init_fn_ref, null, loc)) catch unreachable;
                        }

                        const m_stmts = bun.handleOom(p.allocator.alloc(Stmt, instance_members.items.len));
                        for (i of 0..instance_members.items.len) {
                            m_stmts[i] = p.s(S.SExpr{ value: instance_members.items[i] }, loc);
                        }
                        new_properties.append({
                            key: p.newExpr(E.String{ data: "@init" }, loc),
                            value: p.newExpr(E.Function{ func: G.Fn{ body: { loc: loc, stmts: m_stmts } } }, loc),
                            kind: .normal,
                            flags: Flags.Property.init({ is_method: true }),
                        }) catch unreachable;

                        const proto_1 = p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
                        const mem_1 = p.newExpr(E.Index{ target: proto_1, index: p.newExpr(E.String{ data: "@init" }, loc) }, loc);
                        const proto_2 = p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
                        const mem_2 = p.newExpr(E.Index{ target: proto_2, index: p.newExpr(E.String{ data: "@init" }, loc) }, loc);

                        // Prepend to static_prologue so class decorators can already instantiate
                        static_prologue.insert(0, assignTo(p, init_fn_ref, mem_1, loc)) catch unreachable;
                        static_prologue.insert(1, p.newExpr(E.Unary{
                            op: .un_delete,
                            value: mem_2,
                            flags: { was_originally_delete_of_identifier_or_property_access: true },
                        }, loc)) catch unreachable;

                        constructor_inject_stmts.append(p.s(S.SExpr{
                            value: callOnThis(p, useRef(p, init_fn_ref, loc), null, loc),
                        }, loc)) catch unreachable;
                        moved_to_init_method = true;
                    }
                }

                if (!moved_to_init_method) {
                    for (im of instance_members.items) {
                        constructor_inject_stmts.append(p.s(S.SExpr{ value: im }, loc)) catch unreachable;
                    }
                }

                if (func := ctor_fn) {
                    p.insertStmtsAfterSuperCall(func, cls.@"extends" != null, constructor_inject_stmts.items);
                } else {
                    let ctor_stmts = ListManaged(Stmt).init(p.allocator);
                    if (cls.@"extends" != null) {
                        const target = p.newExpr(E.Super{}, loc);
                        const args_ref = newSym(p, .unbound, arguments_str);
                        const spread = p.newExpr(E.Spread{ value: p.newExpr(E.Identifier{ ref: args_ref }, loc) }, loc);
                        const call_args = bun.handleOom(ExprNodeList.initOne(p.allocator, spread));
                        ctor_stmts.append(
                            p.s(S.SExpr{ value: p.newExpr(E.Call{ target: target, args: call_args }, loc) }, loc),
                        ) catch unreachable;
                    }
                    ctor_stmts.appendSlice(constructor_inject_stmts.items) catch unreachable;
                    new_properties.insert(0, G.Property{
                        flags: Flags.Property.init({ is_method: true }),
                        key: p.newExpr(E.String{ data: "constructor" }, loc),
                        value: p.newExpr(E.Function{ func: G.Fn{
                            name: null,
                            open_parens_loc: logger.Loc.Empty,
                            args: [],
                            body: { loc: loc, stmts: ctor_stmts.items },
                            flags: Flags.Function.init({}),
                        } }, loc),
                    }) catch unreachable;
                }
            }

            // Insert leading static { ... } block at beginning of class body
            if (static_prologue.items.len > 0) {
                new_properties.insert(0, makeStaticBlockFromExprs(p, static_prologue.items, loc)) catch unreachable;
            }

            cls.properties = new_properties.items;
            cls.has_decorators = false;
            cls.should_lower_standard_decorators = false;

            // ── Assemble output ──────────────────────────────
            if (is_expr) {
                let comma_parts = ListManaged(Expr).init(p.allocator);
                if (cda := class_dec_assign_expr) comma_parts.append(cda) catch unreachable;
                if (ba := base_assign_expr) comma_parts.append(ba) catch unreachable;
                appendDeclsAsAssigns(&comma_parts, &expr_var_decls, pre_eval_stmts.items, p, loc);

                let cls_expr = p.newExpr(cls.*, loc);
                if (expr_class_is_anonymous) {
                    if (nfc := name_from_context) {
                        cls_expr = keepNameExpr(p, cls_expr, p.newExpr(E.String.initReEncodeUTF8(nfc, p.allocator), loc), loc);
                    } else if (nefc := name_expr_from_context) {
                        cls_expr = keepNameExpr(p, cls_expr, nefc, loc);
                    }
                }
                comma_parts.append(cls_expr) catch unreachable;
                comma_parts.appendSlice(suffix_exprs.items) catch unreachable;
                if (dref := decorated_class_ref) {
                    comma_parts.append(useRef(p, dref, loc)) catch unreachable;
                }

                const res_expr = wrapExprResult(p, &comma_parts, &expr_var_decls, has_pre_eval_await_or_yield, loc);
                let out = ListManaged(Stmt).initCapacity(p.allocator, 1) catch unreachable;
                out.appendAssumeCapacity(p.s(S.SExpr{ value: res_expr }, loc));
                return out.items;
            }

            // Statement mode
            let out = ListManaged(Stmt).initCapacity(p.allocator, temp_decl_stmts.items.len + pre_eval_stmts.items.len + 4 + suffix_exprs.items.len) catch unreachable;
            out.appendSlice(temp_decl_stmts.items) catch unreachable;
            if (class_dec_stmt.data != .s_empty) out.append(class_dec_stmt) catch unreachable;
            if (base_decl_stmt.data != .s_empty) out.append(base_decl_stmt) catch unreachable;
            out.appendSlice(pre_eval_stmts.items) catch unreachable;
            out.appendAssumeCapacity(stmt);
            for (expr of suffix_exprs.items) {
                out.append(p.s(S.SExpr{ value: expr }, expr.loc)) catch unreachable;
            }
            return out.items;
        }

        static fn wrapExprResult(
            p: *P,
            comma_parts: *ListManaged(Expr),
            expr_var_decls: *ListManaged(G.Decl),
            has_await_or_yield: bool,
            loc: logger.Loc,
        ): Expr {
            let result = comma_parts.items[0];
            for (part of comma_parts.items[1..]) {
                result = p.newExpr(E.Binary{
                    op: .bin_comma,
                    left: result,
                    right: part,
                }, loc);
            }

            if (expr_var_decls.items.len == 0) return result;

            // Deduplicate temp declarations
            let unique_decls = ListManaged(G.Decl).initCapacity(p.allocator, expr_var_decls.items.len) catch unreachable;
            let seen_refs = std.AutoHashMapUnmanaged(u32, void){};
            for (decl of expr_var_decls.items) {
                if (decl.binding.data == .b_identifier) {
                    const r_idx = decl.binding.data.b_identifier.ref.innerIndex();
                    if (seen_refs.contains(r_idx)) continue;
                    const v: void = undefined;
                    seen_refs.put(p.allocator, r_idx, v) catch unreachable;
                }
                unique_decls.append(decl) catch unreachable;
            }

            const can_hoist = scopeHasOwnStmts(p) && !p.fn_or_arrow_data_visit.is_in_loop_head && p.nearest_stmt_list != null;
            if (can_hoist || has_await_or_yield) {
                if (stmt_list := p.nearest_stmt_list) {
                    const var_decl_stmt = p.s(S.Local{
                        kind: tempDeclKind(p),
                        decls: Decl.List.fromOwnedSlice(unique_decls.items),
                    }, loc);
                    stmt_list.append(var_decl_stmt) catch unreachable;
                    return result;
                }
            }

            // Wrap in arrow IIFE `((_init, _dec, ...) => (result))()` so parameter
            // defaults and field initializers get fresh per-evaluation bindings.
            let args = bun.handleOom(p.allocator.alloc(G.Arg, unique_decls.items.len));
            for (i of 0..unique_decls.items.len) {
                args[i] = { binding: unique_decls.items[i].binding };
            }
            let ret_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            ret_stmts[0] = p.s(S.Return{ value: result }, loc);
            const arrow = p.newExpr(E.Arrow{
                args: args,
                body: { loc: loc, stmts: ret_stmts },
                prefer_expr: true,
            }, loc);
            return p.newExpr(E.Call{ target: arrow, args: ExprNodeList.empty }, loc);
        }

        static fn appendDeclsAsAssigns(parts: *ListManaged(Expr), var_decls: *ListManaged(G.Decl), stmts_list: []const Stmt, parser: *P, l: logger.Loc) {
            for (pstmt of stmts_list) {
                if (pstmt.data == .s_expr) {
                    parts.append(pstmt.data.s_expr.value) catch unreachable;
                } else if (pstmt.data == .s_local) {
                    for (decl_item of pstmt.data.s_local.decls.slice()) {
                        const r = decl_item.binding.data.b_identifier.ref;
                        var_decls.append({ binding: parser.b(B.Identifier{ ref: r }, l) }) catch unreachable;
                        if (val := decl_item.value) {
                            parser.recordUsage(r);
                            parts.append(
                                Expr.assign(parser.newExpr(E.Identifier{ ref: r }, l), val),
                            ) catch unreachable;
                        }
                    }
                }
            }
        }
    };
}

const ListManaged = std.array_list.Managed;
@tls let g_temp_counter: usize = 0;

import bun from "bun";
const logger = bun.logger;

const js_ast = bun.ast;
const B = js_ast.B;
const E = js_ast.E;
const Expr = js_ast.Expr;
const ExprNodeList = js_ast.ExprNodeList;
const Flags = js_ast.Flags;
const Op = js_ast.Op;
const S = js_ast.S;
const Stmt = js_ast.Stmt;
const Symbol = js_ast.Symbol;

const G = js_ast.G;
const Arg = G.Arg;
const Decl = G.Decl;
const Property = G.Property;

const js_parser = bun.js_parser;
const js_lexer = bun.js_lexer;
const JSXTransformType = js_parser.JSXTransformType;
const Ref = js_parser.Ref;
const arguments_str = js_parser.arguments_str;
