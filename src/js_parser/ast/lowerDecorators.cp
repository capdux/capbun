/// Lowering for TC39 standard ES decorators.
/// Extracted from P.zig to reduce duplication via shared helpers.
struct PrivateLoweredInfo {
    storage_ref: Ref,
    method_fn_ref: Ref? = null,
    getter_fn_ref: Ref? = null,
    setter_fn_ref: Ref? = null,
    accessor_desc_ref: Ref? = null,
}

const PrivateLoweredMap = std.AutoHashMapUnmanaged(u32, PrivateLoweredInfo);

struct StdDecModeExpr {
    cls: *G.Class,
    loc: logger.Loc,
    name_from_context: ([]const u8)? = null,
}

union(enum) StdDecMode {
    stmt: void,
    expr: StdDecModeExpr,
}

struct FieldInitEntry {
    prop: Property,
    is_private: bool,
    is_accessor: bool,
    is_decorated: bool = true,
}

enum StaticElementKind {
    block,
    field_or_accessor,
}

struct StaticElement {
    kind: StaticElementKind,
    index: usize,
}

struct RewriteReplaceRef {
    old: Ref,
    new_ref: Ref,
}

struct RewriteReplaceThis {
    sym_ref: Ref,
    loc: logger.Loc,
}

union(enum) RewriteKind {
    replace_ref: RewriteReplaceRef,
    replace_this: RewriteReplaceThis,
}

pub fn LowerDecorators(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);

        // ── Expression builder helpers ───────────────────────

        /// recordUsage + E.Identifier in one call.
        static fn useRef(p: *P, sym_ref: Ref, l: logger.Loc): Expr {
            p.recordUsage(sym_ref);
            return p.newExpr(E.Identifier{ ref: sym_ref }, l);
        }

        /// Allocate args + callRuntime in one call.
        static fn callRt(p: *P, l: logger.Loc, comptime name: []const u8, args: []const Expr): Expr {
            const a = bun.handleOom(p.allocator.alloc(Expr, args.len));
            @memcpy(a, args);
            return p.callRuntime(l, name, a);
        }

        /// newSymbol + scope.generated.append without temp mangling (for binding names).
        static fn newExactSym(p: *P, kind: Symbol.Kind, name: []const u8): Ref {
            const sym_ref = p.newSymbol(kind, name) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, sym_ref));
            return sym_ref;
        }

        /// newSymbol + scope.generated.append in one call.
        static fn newSym(p: *P, kind: Symbol.Kind, name: []const u8): Ref {
            const final_name = if (kind == .other && !std.mem.eql(u8, name, "v")) brk: {
                const id = g_temp_counter;
                g_temp_counter += 1;
                let buf = std.fmt.allocPrint(p.allocator, "{s}_{d}", .{ name, id }) catch unreachable;
                let i: usize = 0;
                while (i < buf.len) : (i += 1) {
                    const c = buf[i];
                    const is_ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
                    if (!is_ok) {
                        buf[i] = '_';
                    }
                }
                break :brk buf;
            } else name;
            const sym_ref = p.newSymbol(kind, final_name) catch unreachable;
            bun.handleOom(p.current_scope.generated.append(p.allocator, sym_ref));
            return sym_ref;
        }

        /// Temp var symbol declared in `prefix_stmts` during Phase 5 rewrite.
        static fn newTempSym(p: *P, name: []const u8, l: logger.Loc): Ref {
            const unique = std.fmt.allocPrint(p.allocator, "{s}{d}", .{ name, g_temp_counter }) catch unreachable;
            g_temp_counter += 1;
            const sym_ref = newSym(p, .other, unique);
            if (temps := g_rewrite_temps) {
                temps.append(varDecl(p, sym_ref, null, l)) catch unreachable;
            }
            return sym_ref;
        }

        /// Single block-scoped let declaration statement.
        static fn varDecl(p: *P, sym_ref: Ref, value: Expr?, l: logger.Loc): Stmt {
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, 1));
            decls[0] = { binding: p.b(B.Identifier{ ref: sym_ref }, l), value: value };
            return p.s(S.Local{ kind: .k_let, decls: Decl.List.fromOwnedSlice(decls) }, l);
        }

        /// Two-variable block-scoped let declaration statement.
        static fn varDecl2(p: *P, r1: Ref, v1: Expr?, r2: Ref, v2: Expr?, l: logger.Loc): Stmt {
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, 2));
            decls[0] = { binding: p.b(B.Identifier{ ref: r1 }, l), value: v1 };
            decls[1] = { binding: p.b(B.Identifier{ ref: r2 }, l), value: v2 };
            return p.s(S.Local{ kind: .k_let, decls: Decl.List.fromOwnedSlice(decls) }, l);
        }

        /// recordUsage + Expr.assign.
        static fn assignTo(p: *P, sym_ref: Ref, value: Expr, l: logger.Loc): Expr {
            p.recordUsage(sym_ref);
            return Expr.assign(p.newExpr(E.Identifier{ ref: sym_ref }, l), value);
        }

        /// new WeakMap() expression.
        static fn newWeakMapExpr(p: *P, l: logger.Loc): Expr {
            return p.newExpr(E.New{
                target: p.newExpr(E.Identifier{ ref: (p.findSymbol(l, "WeakMap") catch unreachable).ref }, l),
                args: ExprNodeList.empty,
                close_parens_loc: l,
            }, l);
        }

        /// new WeakSet() expression.
        static fn newWeakSetExpr(p: *P, l: logger.Loc): Expr {
            return p.newExpr(E.New{
                target: p.newExpr(E.Identifier{ ref: (p.findSymbol(l, "WeakSet") catch unreachable).ref }, l),
                args: ExprNodeList.empty,
                close_parens_loc: l,
            }, l);
        }

        /// Create a static block property from a single expression.
        static fn makeStaticBlock(p: *P, expr: Expr, l: logger.Loc): Property {
            const stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
            stmts[0] = p.s(S.SExpr{ value: expr }, l);
            const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
            sb.* = { loc: l, stmts: bun.BabyList(Stmt).fromOwnedSlice(stmts) };
            return { kind: .class_static_block, class_static_block: sb };
        }

        /// Build property access: target.name or target[key].
        static fn memberTarget(p: *P, target_expr: Expr, prop: Property): Expr {
            const key_expr = prop.key.?;
            if (prop.flags.contains(.is_computed) || key_expr.data == .e_number) {
                return p.newExpr(E.Index{ target: target_expr, index: key_expr }, key_expr.loc);
            } else if (key_expr.data == .e_string && key_expr.data.e_string.isUTF8()) {
                return p.newExpr(E.Dot{
                    target: target_expr,
                    name: key_expr.data.e_string.data,
                    name_loc: key_expr.loc,
                }, key_expr.loc);
            } else {
                return p.newExpr(E.Index{ target: target_expr, index: key_expr }, key_expr.loc);
            }
        }

        /// Build __publicField(target, key, value) (uses Object.defineProperty semantics).
        static fn defineDataFieldExpr(p: *P, target_expr: Expr, key_expr: Expr, value_expr: Expr, l: logger.Loc): Expr {
            return callRt(p, l, "__publicField", &[target_expr, key_expr, value_expr]);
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

        /// Wrap anonymous function/class initializers with __name(init, key).
        static fn maybeNameInitializer(p: *P, init_val: Expr, key_expr: Expr, l: logger.Loc): Expr {
            const is_anon = switch (init_val.data) {
                .e_arrow => true,
                .e_function func => func.func.name == null,
                .e_class cls => cls.class_name == null,
                else => false,
            };
            if (!is_anon) return init_val;
            const name_expr: Expr = if (key_expr.data == .e_private_identifier)
                p.newExpr(E.String{ data: p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name }, l)
            else
                key_expr;
            return callRt(p, l, "__name", &[init_val, name_expr]);
        }

        static fn initFlag(idx: usize): f64 {
            return @floatFromInt((4 + 2 * idx) << 1);
        }

        static fn extraInitFlag(idx: usize): f64 {
            return @floatFromInt(((5 + 2 * idx) << 1) | 1);
        }

        /// Emit __privateAdd for a given storage ref. Appends to constructor or static blocks.
        static fn emitPrivateAdd(
            p: *P,
            is_static: bool,
            storage_ref: Ref,
            value: Expr?,
            loc: logger.Loc,
            constructor_inject: *ListManaged(Stmt),
            static_blocks: *ListManaged(Property),
        ) {
            const target = p.newExpr(E.This{}, loc);
            if (v := value) {
                const call = callRt(p, loc, "__privateAdd", &[ target, useRef(p, storage_ref, loc), v ]);
                if (is_static) {
                    static_blocks.append(makeStaticBlock(p, call, loc)) catch unreachable;
                } else {
                    constructor_inject.append(p.s(S.SExpr{ value: call }, loc)) catch unreachable;
                }
            } else {
                const call = callRt(p, loc, "__privateAdd", &[ target, useRef(p, storage_ref, loc) ]);
                if (is_static) {
                    static_blocks.append(makeStaticBlock(p, call, loc)) catch unreachable;
                } else {
                    constructor_inject.append(p.s(S.SExpr{ value: call }, loc)) catch unreachable;
                }
            }
        }

        /// Get the method kind code (1=method, 2=getter, 3=setter).
        static fn methodKind(prop: *const Property): u8 {
            return switch (prop.kind) {
                .get => 2,
                .set => 3,
                else => 1,
            };
        }

        /// Get fn variable suffix for a given kind code.
        static fn fnSuffix(k: u8): []const u8 {
            return if (k == 2) "_get" else if (k == 3) "_set" else "_fn";
        }

        // ── Generic tree rewriter ────────────────────────────

        static fn rewriteExpr(p: *P, expr: *Expr, kind: RewriteKind) {
            switch (kind) {
                .replace_ref => |r| {
                    if (expr.data == .e_identifier && expr.data.e_identifier.ref.eql(r.old)) {
                        p.recordUsage(r.new_ref);
                        expr.data = { e_identifier: { ref: r.new_ref } };
                        return;
                    }
                },
                .replace_this => |r| {
                    if (expr.data == .e_this) {
                        expr.* = useRef(p, r.sym_ref, r.loc);
                        return;
                    }
                },
            }
            switch (expr.data) {
                .e_binary => |e| {
                    rewriteExpr(p, &e.left, kind);
                    rewriteExpr(p, &e.right, kind);
                },
                .e_call => |e| {
                    rewriteExpr(p, &e.target, kind);
                    const call_args = e.args.slice();
                    for (idx of 0..call_args.len) rewriteExpr(p, &call_args[@as(usize, @intCast(idx))], kind);
                },
                .e_new => |e| {
                    rewriteExpr(p, &e.target, kind);
                    const new_args = e.args.slice();
                    for (idx of 0..new_args.len) rewriteExpr(p, &new_args[@as(usize, @intCast(idx))], kind);
                },
                .e_index => |e| {
                    rewriteExpr(p, &e.target, kind);
                    rewriteExpr(p, &e.index, kind);
                },
                .e_dot => |e| rewriteExpr(p, &e.target, kind),
                .e_spread => |e| rewriteExpr(p, &e.value, kind),
                .e_unary => |e| rewriteExpr(p, &e.value, kind),
                .e_if => |e| {
                    rewriteExpr(p, &e.test_, kind);
                    rewriteExpr(p, &e.yes, kind);
                    rewriteExpr(p, &e.no, kind);
                },
                .e_array => |e| {
                    const items = e.items.slice();
                    for (idx of 0..items.len) rewriteExpr(p, &items[idx], kind);
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) rewriteExpr(p, &prop.key.?, kind);
                        if (prop.value != null) rewriteExpr(p, &prop.value.?, kind);
                        if (prop.initializer != null) rewriteExpr(p, &prop.initializer.?, kind);
                    }
                },
                .e_template => |e| {
                    if (e.tag != null) rewriteExpr(p, &e.tag.?, kind);
                    for (*part of e.parts) rewriteExpr(p, &part.value, kind);
                },
                .e_arrow => |e| {
                    for (*arg of e.args) {
                        rewriteBinding(p, &arg.binding, kind);
                        if (arg.default != null) rewriteExpr(p, &arg.default.?, kind);
                    }
                    rewriteStmts(p, e.body.stmts, kind);
                },
                .e_function => |e| {
                    switch (kind) {
                        .replace_this => {},
                        .replace_ref => {
                            if (e.func.body.stmts.len > 0)
                                rewriteStmts(p, e.func.body.stmts, kind);
                        },
                    }
                },
                .e_class => |e| {
                    if (e.extends != null) rewriteExpr(p, &e.extends.?, kind);
                    for (*prop of e.properties) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) rewriteExpr(p, &prop.key.?, kind);
                        if (kind == .replace_ref) {
                            if (prop.value != null) rewriteExpr(p, &prop.value.?, kind);
                            if (prop.initializer != null) rewriteExpr(p, &prop.initializer.?, kind);
                            if (sb := prop.class_static_block) rewriteStmts(p, sb.stmts.slice(), kind);
                        }
                    }
                },
                else => {},
            }
        }

        static fn exprHasSuper(expr: Expr): bool {
            return switch (expr.data) {
                .e_super => true,
                .e_binary => |e| exprHasSuper(e.left) || exprHasSuper(e.right),
                .e_call => |e| blk: {
                    if (exprHasSuper(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasSuper(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_new => |e| blk: {
                    if (exprHasSuper(e.target)) break :blk true;
                    for (arg of e.args.slice()) {
                        if (exprHasSuper(arg)) break :blk true;
                    }
                    break :blk false;
                },
                .e_index => |e| exprHasSuper(e.target) || exprHasSuper(e.index),
                .e_dot => |e| exprHasSuper(e.target),
                .e_spread => |e| exprHasSuper(e.value),
                .e_unary => |e| exprHasSuper(e.value),
                .e_if => |e| exprHasSuper(e.test_) || exprHasSuper(e.yes) || exprHasSuper(e.no),
                .e_array => |e| blk: {
                    for (item of e.items.slice()) {
                        if (exprHasSuper(item)) break :blk true;
                    }
                    break :blk false;
                },
                .e_object => |e| blk: {
                    for (prop of e.properties.slice()) {
                        if (prop.value != null && exprHasSuper(prop.value.?)) break :blk true;
                        if (prop.initializer != null && exprHasSuper(prop.initializer.?)) break :blk true;
                    }
                    break :blk false;
                },
                .e_template => |e| blk: {
                    if (e.tag != null && exprHasSuper(e.tag.?)) break :blk true;
                    for (part of e.parts) {
                        if (exprHasSuper(part.value)) break :blk true;
                    }
                    break :blk false;
                },
                .e_arrow => |e| stmtsHaveSuper(e.body.stmts),
                .e_function => false,
                .e_class => false,
                else => false,
            };
        }

        static fn stmtHasSuper(st: Stmt): bool {
            return switch (st.data) {
                .s_expr => |d| exprHasSuper(d.value),
                .s_local => |d| blk: {
                    for (decl of d.decls.slice()) {
                        if (decl.value != null && exprHasSuper(decl.value.?)) break :blk true;
                    }
                    break :blk false;
                },
                .s_return => |d| d.value != null && exprHasSuper(d.value.?),
                .s_throw => |d| exprHasSuper(d.value),
                .s_if => |d| exprHasSuper(d.test_) || stmtHasSuper(d.yes) || (d.no != null && stmtHasSuper(d.no.?)),
                .s_block => |d| stmtsHaveSuper(d.stmts),
                .s_for => |d| (d.init != null && stmtHasSuper(d.init.?)) ||
                    (d.test_ != null && exprHasSuper(d.test_.?)) ||
                    (d.update != null && exprHasSuper(d.update.?)) ||
                    stmtHasSuper(d.body),
                .s_for_in => |d| stmtHasSuper(d.init) || exprHasSuper(d.value) || stmtHasSuper(d.body),
                .s_for_of => |d| stmtHasSuper(d.init) || exprHasSuper(d.value) || stmtHasSuper(d.body),
                .s_while => |d| exprHasSuper(d.test_) || stmtHasSuper(d.body),
                .s_do_while => |d| exprHasSuper(d.test_) || stmtHasSuper(d.body),
                .s_switch => |d| blk: {
                    if (exprHasSuper(d.test_)) break :blk true;
                    for (c of d.cases) {
                        if (c.value != null && exprHasSuper(c.value.?)) break :blk true;
                        if (stmtsHaveSuper(c.body)) break :blk true;
                    }
                    break :blk false;
                },
                .s_try => |d| stmtsHaveSuper(d.body) ||
                    (d.catch_ != null && stmtsHaveSuper(d.catch_.?.body)) ||
                    (d.finally != null && stmtsHaveSuper(d.finally.?.stmts)),
                .s_label => |d| stmtHasSuper(d.stmt),
                .s_with => |d| exprHasSuper(d.value) || stmtHasSuper(d.body),
                else => false,
            };
        }

        static fn stmtsHaveSuper(stmts: []const Stmt): bool {
            for (st of stmts) {
                if (stmtHasSuper(st)) return true;
            }
            return false;
        }

        static fn rewriteBinding(p: *P, binding: *js_ast.Binding, kind: RewriteKind) {
            switch (binding.data) {
                .b_array => |arr| {
                    for (*item of arr.items) {
                        if (item.default_value != null) rewriteExpr(p, &item.default_value.?, kind);
                        rewriteBinding(p, &item.binding, kind);
                    }
                },
                .b_object => |obj| {
                    for (*prop of obj.properties) {
                        if (prop.flags.contains(.is_computed)) {
                            rewriteExpr(p, &prop.key, kind);
                        }
                        if (prop.default_value != null) rewriteExpr(p, &prop.default_value.?, kind);
                        rewriteBinding(p, &prop.value, kind);
                    }
                },
                else => {},
            }
        }

        static fn rewriteStmts(p: *P, stmts: []Stmt, kind: RewriteKind) {
            for (*cur_stmt of stmts) {
                switch (cur_stmt.data) {
                    .s_expr => |sexpr| {
                        let val = sexpr.value;
                        rewriteExpr(p, &val, kind);
                        cur_stmt = p.s(S.SExpr{
                            value: val,
                            does_not_affect_tree_shaking: sexpr.does_not_affect_tree_shaking,
                        }, cur_stmt.loc);
                    },
                    .s_local => |local| {
                        for (*decl of local.decls.slice()) {
                            rewriteBinding(p, &decl.binding, kind);
                            if (decl.value != null) rewriteExpr(p, &decl.value.?, kind);
                        }
                    },
                    .s_return => |ret| {
                        if (ret.value != null) rewriteExpr(p, &ret.value.?, kind);
                    },
                    .s_throw => |data| rewriteExpr(p, &data.value, kind),
                    .s_if => |data| {
                        rewriteExpr(p, &data.test_, kind);
                        rewriteStmts(p, (&data.yes)[0..1], kind);
                        if (data.no != null) rewriteStmts(p, (&data.no.?)[0..1], kind);
                    },
                    .s_block => |data| rewriteStmts(p, data.stmts, kind),
                    .s_for => |data| {
                        if (data.init != null) rewriteStmts(p, (&data.init.?)[0..1], kind);
                        if (data.test_ != null) rewriteExpr(p, &data.test_.?, kind);
                        if (data.update != null) rewriteExpr(p, &data.update.?, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    .s_for_in => |data| {
                        rewriteExpr(p, &data.value, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    .s_for_of => |data| {
                        rewriteExpr(p, &data.value, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    .s_while => |data| {
                        rewriteExpr(p, &data.test_, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    .s_do_while => |data| {
                        rewriteExpr(p, &data.test_, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    .s_switch => |data| {
                        rewriteExpr(p, &data.test_, kind);
                        for (*case of data.cases) {
                            if (case.value != null) rewriteExpr(p, &case.value.?, kind);
                            rewriteStmts(p, case.body, kind);
                        }
                    },
                    .s_try => |data| {
                        rewriteStmts(p, data.body, kind);
                        if (c := data.catch_) rewriteStmts(p, c.body, kind);
                        if (f := data.finally) rewriteStmts(p, f.stmts, kind);
                    },
                    .s_label => |data| rewriteStmts(p, (&data.stmt)[0..1], kind),
                    .s_with => |data| {
                        rewriteExpr(p, &data.value, kind);
                        rewriteStmts(p, (&data.body)[0..1], kind);
                    },
                    else => {},
                }
            }
        }

        // ── Private access rewriting ─────────────────────────

        static fn privateGetExpr(p: *P, obj: Expr, info: PrivateLoweredInfo, l: logger.Loc): Expr {
            if (desc_ref := info.accessor_desc_ref) {
                return callRt(p, l, "__privateGet", &[
                    obj,
                    useRef(p, info.storage_ref, l),
                    p.newExpr(E.Dot{ target: useRef(p, desc_ref, l), name: "get", name_loc: l }, l),
                ]);
            } else if (fn_ref := info.getter_fn_ref) {
                return callRt(p, l, "__privateGet", &[ obj, useRef(p, info.storage_ref, l), useRef(p, fn_ref, l) ]);
            } else if (fn_ref := info.method_fn_ref) {
                return callRt(p, l, "__privateMethod", &[ obj, useRef(p, info.storage_ref, l), useRef(p, fn_ref, l) ]);
            } else {
                return callRt(p, l, "__privateGet", &[ obj, useRef(p, info.storage_ref, l) ]);
            }
        }

        static fn privateSetExpr(p: *P, obj: Expr, info: PrivateLoweredInfo, val: Expr, l: logger.Loc): Expr {
            if (desc_ref := info.accessor_desc_ref) {
                return callRt(p, l, "__privateSet", &[
                    obj,
                    useRef(p, info.storage_ref, l),
                    val,
                    p.newExpr(E.Dot{ target: useRef(p, desc_ref, l), name: "set", name_loc: l }, l),
                ]);
            } else if (fn_ref := info.setter_fn_ref) {
                return callRt(p, l, "__privateSet", &[ obj, useRef(p, info.storage_ref, l), val, useRef(p, fn_ref, l) ]);
            } else {
                return callRt(p, l, "__privateSet", &[ obj, useRef(p, info.storage_ref, l), val ]);
            }
        }

        static fn matchPrivateInfo(target_expr: Expr, map: *const PrivateLoweredMap): PrivateLoweredInfo? {
            if (target_expr.data != .e_index) return null;
            if (target_expr.data.e_index.index.data != .e_private_identifier) return null;
            return map.get(target_expr.data.e_index.index.data.e_private_identifier.ref.innerIndex());
        }

        static fn clonePrivateObj(p: *P, obj: Expr, obj_tmp: Ref?, l: logger.Loc): Expr {
            if (tmp := obj_tmp) return useRef(p, tmp, l);
            if (obj.data == .e_identifier) return useRef(p, obj.data.e_identifier.ref, l);
            return obj;
        }

        static fn compoundAssignOp(op: Op.Code): Op.Code? {
            return switch (op) {
                .bin_add_assign => .bin_add,
                .bin_sub_assign => .bin_sub,
                .bin_mul_assign => .bin_mul,
                .bin_div_assign => .bin_div,
                .bin_rem_assign => .bin_rem,
                .bin_pow_assign => .bin_pow,
                .bin_shl_assign => .bin_shl,
                .bin_shr_assign => .bin_shr,
                .bin_u_shr_assign => .bin_u_shr,
                .bin_bitwise_or_assign => .bin_bitwise_or,
                .bin_bitwise_and_assign => .bin_bitwise_and,
                .bin_bitwise_xor_assign => .bin_bitwise_xor,
                else => null,
            };
        }

        static fn logicalAssignOp(op: Op.Code): Op.Code? {
            return switch (op) {
                .bin_logical_and_assign => .bin_logical_and,
                .bin_logical_or_assign => .bin_logical_or,
                .bin_nullish_coalescing_assign => .bin_nullish_coalescing,
                else => null,
            };
        }

        static fn hasPrivateDestructuringTarget(target: Expr, map: *const PrivateLoweredMap): bool {
            switch (target.data) {
                .e_index => return matchPrivateInfo(target, map) != null,
                .e_spread => |e| return hasPrivateDestructuringTarget(e.value, map),
                .e_binary => |e| {
                    return e.op == .bin_assign && hasPrivateDestructuringTarget(e.left, map);
                },
                .e_array => |e| {
                    for (item of e.items.slice()) {
                        if (hasPrivateDestructuringTarget(item, map)) return true;
                    }
                    return false;
                },
                .e_object => |e| {
                    for (prop of e.properties.slice()) {
                        if (val := prop.value) {
                            if (hasPrivateDestructuringTarget(val, map)) return true;
                        }
                    }
                    return false;
                },
                else => return false,
            }
        }

        static fn rewritePrivateDestructuringTarget(
            p: *P,
            target: *Expr,
            writes: *ListManaged(Expr),
            map: *const PrivateLoweredMap,
        ) {
            if (info := matchPrivateInfo(target.*, map)) {
                const l = target.loc;
                rewritePrivateAccessesInExpr(p, &target.data.e_index.target, map);
                const tmp = newTempSym(p, "_t", l);
                writes.append(privateSetExpr(p, target.data.e_index.target, info, useRef(p, tmp, l), l)) catch unreachable;
                target.* = useRef(p, tmp, l);
                return;
            }
            switch (target.data) {
                .e_spread => |e| rewritePrivateDestructuringTarget(p, &e.value, writes, map),
                .e_binary => |e| {
                    if (e.op == .bin_assign) {
                        rewritePrivateDestructuringTarget(p, &e.left, writes, map);
                        rewritePrivateAccessesInExpr(p, &e.right, map);
                        return;
                    }
                    rewritePrivateAccessesInExpr(p, target, map);
                },
                .e_array => |e| {
                    for (idx of 0..e.items.len) {
                        rewritePrivateDestructuringTarget(p, &e.items.slice()[idx], writes, map);
                    }
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.flags.contains(.is_computed) && prop.key != null) {
                            rewritePrivateAccessesInExpr(p, &prop.key.?, map);
                        }
                        if (prop.value != null) {
                            rewritePrivateDestructuringTarget(p, &prop.value.?, writes, map);
                        }
                        if (prop.initializer != null) {
                            rewritePrivateAccessesInExpr(p, &prop.initializer.?, map);
                        }
                    }
                },
                else => rewritePrivateAccessesInExpr(p, target, map),
            }
        }

        static fn rewritePrivateDestructuringAssign(
            p: *P,
            lhs: Expr,
            rhs: Expr,
            map: *const PrivateLoweredMap,
            l: logger.Loc,
        ): Expr {
            let writes = ListManaged(Expr).init(p.allocator);
            let lhs_copy = lhs;
            rewritePrivateDestructuringTarget(p, &lhs_copy, &writes, map);
            const rhs_tmp = newTempSym(p, "_r", l);
            let res = Expr.joinWithComma(
                assignTo(p, rhs_tmp, rhs, l),
                Expr.assign(lhs_copy, useRef(p, rhs_tmp, l)),
                p.allocator,
            );
            for (w of writes.items) {
                res = Expr.joinWithComma(res, w, p.allocator);
            }
            return Expr.joinWithComma(res, useRef(p, rhs_tmp, l), p.allocator);
        }

        /// Keep an extracted private method/getter/setter in the class body as a
        /// temporary public method so `super` retains its [[HomeObject]], then
        /// capture and delete it in a static block.
        static fn capturePrivateMethodWithSuper(
            p: *P,
            prop: *const Property,
            is_static: bool,
            nk: u8,
            priv_name_no_hash: []const u8,
            loc: logger.Loc,
            prefix_stmts: *ListManaged(Stmt),
            new_properties: *ListManaged(Property),
            static_private_add_blocks: *ListManaged(Property),
            target_ref_opt: Ref?,
        ): Expr {
            const prefix: []const u8 = if (nk == 2) "@get #" else if (nk == 3) "@set #" else "@#";
            const tmp_key = std.fmt.allocPrint(p.allocator, "{s}{s}", .{ prefix, priv_name_no_hash }) catch unreachable;
            const tmp_ref = if (tr := target_ref_opt) tr else brk: {
                const src_name = std.fmt.allocPrint(p.allocator, "_{s}_src{d}", .{ priv_name_no_hash, g_temp_counter }) catch unreachable;
                g_temp_counter += 1;
                const r = newSym(p, .other, src_name);
                prefix_stmts.append(varDecl(p, r, null, loc)) catch unreachable;
                break :brk r;
            };

            let pub_prop = prop.*;
            pub_prop.ts_decorators = {};
            pub_prop.key = p.newExpr(E.String{ data: tmp_key }, loc);
            pub_prop.kind = .normal;
            pub_prop.flags.insert(.is_method);
            new_properties.append(pub_prop) catch unreachable;

            const holder_1 = if (is_static)
                p.newExpr(E.This{}, loc)
            else
                p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
            const member_1 = p.newExpr(E.Index{
                target: holder_1,
                index: p.newExpr(E.String{ data: tmp_key }, loc),
            }, loc);

            const holder_2 = if (is_static)
                p.newExpr(E.This{}, loc)
            else
                p.newExpr(E.Dot{ target: p.newExpr(E.This{}, loc), name: "prototype", name_loc: loc }, loc);
            const member_2 = p.newExpr(E.Index{
                target: holder_2,
                index: p.newExpr(E.String{ data: tmp_key }, loc),
            }, loc);

            let block_stmts = bun.handleOom(p.allocator.alloc(Stmt, 2));
            block_stmts[0] = p.s(S.SExpr{ value: assignTo(p, tmp_ref, member_1, loc) }, loc);
            block_stmts[1] = p.s(S.SExpr{ value: p.newExpr(E.Unary{
                op: .un_delete,
                value: member_2,
                flags: { was_originally_delete_of_identifier_or_property_access: true },
            }, loc) }, loc);
            const sb = p.allocator.create(G.ClassStaticBlock) catch unreachable;
            sb.* = { loc: loc, stmts: bun.BabyList(Stmt).fromOwnedSlice(block_stmts) };
            static_private_add_blocks.append({
                kind: .class_static_block,
                flags: Flags.Property.init({ is_static: true }),
                class_static_block: sb,
            }) catch unreachable;

            return useRef(p, tmp_ref, loc);
        }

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

        static fn rewritePrivateAccessesInExpr(p: *P, expr: *Expr, map: *const PrivateLoweredMap) {
            switch (expr.data) {
                .e_index => |e| {
                    rewritePrivateAccessesInExpr(p, &e.target, map);
                    if (e.index.data == .e_private_identifier) {
                        if (info := map.get(e.index.data.e_private_identifier.ref.innerIndex())) {
                            if (e.optional_chain != null) {
                                const l = expr.loc;
                                const obj = e.target;
                                const tmp = newTempSym(p, "_a", l);
                                const setup = assignTo(p, tmp, obj, l);
                                const eq_null = p.newExpr(E.Binary{ op: .bin_loose_eq, left: setup, right: p.newExpr(E.Null{}, l) }, l);
                                const get_expr = privateGetExpr(p, useRef(p, tmp, l), info, l);
                                expr.* = p.newExpr(E.If{ test_: eq_null, yes: p.newExpr(E.Undefined{}, l), no: get_expr }, l);
                                return;
                            }
                            expr.* = privateGetExpr(p, e.target, info, expr.loc);
                            return;
                        }
                    }
                    rewritePrivateAccessesInExpr(p, &e.index, map);
                },
                .e_binary => |e| {
                    if (e.op == .bin_assign) {
                        if (info := matchPrivateInfo(e.left, map)) {
                            rewritePrivateAccessesInExpr(p, &e.left.data.e_index.target, map);
                            rewritePrivateAccessesInExpr(p, &e.right, map);
                            expr.* = privateSetExpr(p, e.left.data.e_index.target, info, e.right, expr.loc);
                            return;
                        }
                        if (e.left.data == .e_array || e.left.data == .e_object) {
                            if (hasPrivateDestructuringTarget(e.left, map)) {
                                rewritePrivateAccessesInExpr(p, &e.right, map);
                                expr.* = rewritePrivateDestructuringAssign(p, e.left, e.right, map, expr.loc);
                                return;
                            }
                        }
                    }
                    if (bin_op := compoundAssignOp(e.op)) {
                        if (info := matchPrivateInfo(e.left, map)) {
                            const l = expr.loc;
                            rewritePrivateAccessesInExpr(p, &e.left.data.e_index.target, map);
                            rewritePrivateAccessesInExpr(p, &e.right, map);
                            const obj = e.left.data.e_index.target;
                            let obj_tmp: Ref? = null;
                            let obj_setup: Expr? = null;
                            if (obj.data != .e_this && obj.data != .e_identifier) {
                                const tmp = newTempSym(p, "_a", l);
                                obj_tmp = tmp;
                                obj_setup = assignTo(p, tmp, obj, l);
                            }
                            const cur = privateGetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, l);
                            const next_val = p.newExpr(E.Binary{ op: bin_op, left: cur, right: e.right }, l);
                            let res = privateSetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, next_val, l);
                            if (setup := obj_setup) res = Expr.joinWithComma(setup, res, p.allocator);
                            expr.* = res;
                            return;
                        }
                    }
                    if (log_op := logicalAssignOp(e.op)) {
                        if (info := matchPrivateInfo(e.left, map)) {
                            const l = expr.loc;
                            rewritePrivateAccessesInExpr(p, &e.left.data.e_index.target, map);
                            rewritePrivateAccessesInExpr(p, &e.right, map);
                            const obj = e.left.data.e_index.target;
                            let obj_tmp: Ref? = null;
                            let obj_setup: Expr? = null;
                            if (obj.data != .e_this && obj.data != .e_identifier) {
                                const tmp = newTempSym(p, "_a", l);
                                obj_tmp = tmp;
                                obj_setup = assignTo(p, tmp, obj, l);
                            }
                            const cur = privateGetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, l);
                            const set_expr = privateSetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, e.right, l);
                            let res = p.newExpr(E.Binary{ op: log_op, left: cur, right: set_expr }, l);
                            if (setup := obj_setup) res = Expr.joinWithComma(setup, res, p.allocator);
                            expr.* = res;
                            return;
                        }
                    }
                    if (e.op == .bin_in && e.left.data == .e_private_identifier) {
                        if (info := map.get(e.left.data.e_private_identifier.ref.innerIndex())) {
                            rewritePrivateAccessesInExpr(p, &e.right, map);
                            expr.* = callRt(p, expr.loc, "__privateIn", &[
                                useRef(p, info.storage_ref, expr.loc),
                                e.right,
                            ]);
                            return;
                        }
                    }
                    rewritePrivateAccessesInExpr(p, &e.left, map);
                    rewritePrivateAccessesInExpr(p, &e.right, map);
                },
                .e_call => |e| {
                    if (e.target.data == .e_index) {
                        if (e.target.data.e_index.index.data == .e_private_identifier) {
                            if (info := map.get(e.target.data.e_index.index.data.e_private_identifier.ref.innerIndex())) {
                                const l = expr.loc;
                                const is_opt_idx = e.target.data.e_index.optional_chain != null;
                                const is_opt_call = e.optional_chain != null;
                                rewritePrivateAccessesInExpr(p, &e.target.data.e_index.target, map);
                                const obj_expr = e.target.data.e_index.target;
                                let obj_tmp: Ref? = null;
                                if (is_opt_idx || is_opt_call || (obj_expr.data != .e_this && obj_expr.data != .e_identifier)) {
                                    obj_tmp = newTempSym(p, "_a", l);
                                }
                                const obj_ref = clonePrivateObj(p, obj_expr, obj_tmp, l);
                                const private_access = privateGetExpr(p, obj_ref, info, l);
                                const orig_args = e.args.slice();
                                const new_args = bun.handleOom(p.allocator.alloc(Expr, 1 + orig_args.len));
                                new_args[0] = clonePrivateObj(p, obj_expr, obj_tmp, l);
                                let ai: usize = 0;
                                while (ai < orig_args.len) : (ai += 1) {
                                    const arg = &orig_args[ai];
                                    rewritePrivateAccessesInExpr(p, arg, map);
                                    new_args[1 + ai] = arg.*;
                                }
                                if (is_opt_idx) {
                                    const eq_null = p.newExpr(E.Binary{
                                        op: .bin_loose_eq,
                                        left: assignTo(p, obj_tmp.?, obj_expr, l),
                                        right: p.newExpr(E.Null{}, l),
                                    }, l);
                                    const call_target = p.newExpr(E.Dot{ target: private_access, name: "call", name_loc: l }, l);
                                    const do_call = p.newExpr(E.Call{ target: call_target, args: ExprNodeList.fromOwnedSlice(new_args) }, l);
                                    expr.* = p.newExpr(E.If{ test_: eq_null, yes: p.newExpr(E.Undefined{}, l), no: do_call }, l);
                                    return;
                                }
                                if (is_opt_call) {
                                    const fn_tmp = newTempSym(p, "_b", l);
                                    const obj_setup = assignTo(p, obj_tmp.?, obj_expr, l);
                                    const fn_eq_null = p.newExpr(E.Binary{
                                        op: .bin_loose_eq,
                                        left: assignTo(p, fn_tmp, private_access, l),
                                        right: p.newExpr(E.Null{}, l),
                                    }, l);
                                    const call_target = p.newExpr(E.Dot{ target: useRef(p, fn_tmp, l), name: "call", name_loc: l }, l);
                                    const do_call = p.newExpr(E.Call{ target: call_target, args: ExprNodeList.fromOwnedSlice(new_args) }, l);
                                    const cond = p.newExpr(E.If{ test_: fn_eq_null, yes: p.newExpr(E.Undefined{}, l), no: do_call }, l);
                                    expr.* = Expr.joinWithComma(obj_setup, cond, p.allocator);
                                    return;
                                }
                                const call_target = p.newExpr(E.Dot{ target: private_access, name: "call", name_loc: l }, l);
                                let call_expr = p.newExpr(E.Call{ target: call_target, args: ExprNodeList.fromOwnedSlice(new_args) }, l);
                                if (tmp := obj_tmp) {
                                    call_expr = Expr.joinWithComma(assignTo(p, tmp, obj_expr, l), call_expr, p.allocator);
                                }
                                expr.* = call_expr;
                                return;
                            }
                        }
                    }
                    rewritePrivateAccessesInExpr(p, &e.target, map);
                    for (idx of 0..e.args.len) rewritePrivateAccessesInExpr(p, &e.args.slice()[idx], map);
                },
                .e_unary => |e| {
                    if (e.op == .un_pre_inc || e.op == .un_pre_dec || e.op == .un_post_inc || e.op == .un_post_dec) {
                        if (info := matchPrivateInfo(e.value, map)) {
                            const l = expr.loc;
                            rewritePrivateAccessesInExpr(p, &e.value.data.e_index.target, map);
                            const obj = e.value.data.e_index.target;
                            let obj_tmp: Ref? = null;
                            let obj_setup: Expr? = null;
                            if (obj.data != .e_this && obj.data != .e_identifier) {
                                const tmp = newTempSym(p, "_a", l);
                                obj_tmp = tmp;
                                obj_setup = assignTo(p, tmp, obj, l);
                            }
                            const bin_op: Op.Code = if (e.op == .un_pre_inc || e.op == .un_post_inc) .bin_add else .bin_sub;
                            const one = p.newExpr(E.Number{ value: 1 }, l);
                            const one_bi = p.newExpr(E.BigInt{ value: "1" }, l);
                            const val_tmp = newTempSym(p, "_b", l);
                            const raw_get = privateGetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, l);
                            const is_bi = p.newExpr(E.Binary{
                                op: .bin_strict_eq,
                                left: p.newExpr(E.Unary{ op: .un_typeof, value: useRef(p, val_tmp, l) }, l),
                                right: p.newExpr(E.String{ data: "bigint" }, l),
                            }, l);
                            const old_val = p.newExpr(E.If{
                                test_: is_bi,
                                yes: useRef(p, val_tmp, l),
                                no: p.newExpr(E.Unary{ op: .un_pos, value: useRef(p, val_tmp, l) }, l),
                            }, l);
                            const next_val = p.newExpr(E.If{
                                test_: p.newExpr(E.Binary{
                                    op: .bin_strict_eq,
                                    left: p.newExpr(E.Unary{ op: .un_typeof, value: useRef(p, val_tmp, l) }, l),
                                    right: p.newExpr(E.String{ data: "bigint" }, l),
                                }, l),
                                yes: p.newExpr(E.Binary{ op: bin_op, left: useRef(p, val_tmp, l), right: one_bi }, l),
                                no: p.newExpr(E.Binary{ op: bin_op, left: p.newExpr(E.Unary{ op: .un_pos, value: useRef(p, val_tmp, l) }, l), right: one }, l),
                            }, l);
                            const save = assignTo(p, val_tmp, raw_get, l);
                            const set_expr = privateSetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, next_val, l);
                            let res: Expr = undefined;
                            if (e.op == .un_post_inc || e.op == .un_post_dec) {
                                res = Expr.joinWithComma(
                                    Expr.joinWithComma(save, set_expr, p.allocator),
                                    old_val,
                                    p.allocator,
                                );
                            } else {
                                res = Expr.joinWithComma(save, set_expr, p.allocator);
                            }
                            if (setup := obj_setup) res = Expr.joinWithComma(setup, res, p.allocator);
                            expr.* = res;
                            return;
                        }
                    }
                    rewritePrivateAccessesInExpr(p, &e.value, map);
                },
                .e_dot => |e| {
                    rewritePrivateAccessesInExpr(p, &e.target, map);
                    if (e.optional_chain == .continuation && e.target.data == .e_if && e.target.data.e_if.yes.data == .e_undefined) {
                        const if_node = e.target.data.e_if;
                        const inner_dot = p.newExpr(E.Dot{ target: if_node.no, name: e.name, name_loc: e.name_loc }, expr.loc);
                        expr.* = p.newExpr(E.If{ test_: if_node.test_, yes: if_node.yes, no: inner_dot }, expr.loc);
                    }
                },
                .e_spread => |e| rewritePrivateAccessesInExpr(p, &e.value, map),
                .e_if => |e| {
                    rewritePrivateAccessesInExpr(p, &e.test_, map);
                    rewritePrivateAccessesInExpr(p, &e.yes, map);
                    rewritePrivateAccessesInExpr(p, &e.no, map);
                },
                .e_await => |e| rewritePrivateAccessesInExpr(p, &e.value, map),
                .e_yield => |e| {
                    if (e.value != null) rewritePrivateAccessesInExpr(p, &e.value.?, map);
                },
                .e_new => |e| {
                    rewritePrivateAccessesInExpr(p, &e.target, map);
                    for (idx of 0..e.args.len) rewritePrivateAccessesInExpr(p, &e.args.slice()[idx], map);
                },
                .e_array => |e| {
                    for (idx of 0..e.items.len) rewritePrivateAccessesInExpr(p, &e.items.slice()[idx], map);
                },
                .e_object => |e| {
                    for (*prop of e.properties.slice()) {
                        if (prop.key != null) rewritePrivateAccessesInExpr(p, &prop.key.?, map);
                        if (prop.value != null) rewritePrivateAccessesInExpr(p, &prop.value.?, map);
                        if (prop.initializer != null) rewritePrivateAccessesInExpr(p, &prop.initializer.?, map);
                    }
                },
                .e_template => |e| {
                    if (e.tag != null) {
                        if (info := matchPrivateInfo(e.tag.?, map)) {
                            const l = e.tag.?.loc;
                            rewritePrivateAccessesInExpr(p, &e.tag.?.data.e_index.target, map);
                            const obj = e.tag.?.data.e_index.target;
                            let obj_tmp: Ref? = null;
                            let obj_setup: Expr? = null;
                            if (obj.data != .e_this && obj.data != .e_identifier) {
                                const tmp = newTempSym(p, "_a", l);
                                obj_tmp = tmp;
                                obj_setup = assignTo(p, tmp, obj, l);
                            }
                            const fn_expr = privateGetExpr(p, clonePrivateObj(p, obj, obj_tmp, l), info, l);
                            const bind_dot = p.newExpr(E.Dot{ target: fn_expr, name: "bind", name_loc: l }, l);
                            const bind_args = bun.handleOom(p.allocator.alloc(Expr, 1));
                            bind_args[0] = clonePrivateObj(p, obj, obj_tmp, l);
                            let bound = p.newExpr(E.Call{ target: bind_dot, args: ExprNodeList.fromOwnedSlice(bind_args) }, l);
                            if (setup := obj_setup) bound = Expr.joinWithComma(setup, bound, p.allocator);
                            e.tag.? = bound;
                        } else {
                            rewritePrivateAccessesInExpr(p, &e.tag.?, map);
                        }
                    }
                    for (*part of e.parts) rewritePrivateAccessesInExpr(p, &part.value, map);
                },
                .e_class => |e| rewritePrivateAccessesInClass(p, e, map),
                .e_function => |e| {
                    rewritePrivateAccessesInArgs(p, e.func.args, map);
                    rewritePrivateAccessesInStmts(p, e.func.body.stmts, map);
                },
                .e_arrow => |e| {
                    rewritePrivateAccessesInArgs(p, e.args, map);
                    rewritePrivateAccessesInStmts(p, e.body.stmts, map);
                },
                else => {},
            }
        }

        static fn rewritePrivateAccessesInBinding(p: *P, binding: *js_ast.Binding, map: *const PrivateLoweredMap) {
            switch (binding.data) {
                .b_array => |arr| {
                    for (*item of arr.items) {
                        if (item.default_value != null) rewritePrivateAccessesInExpr(p, &item.default_value.?, map);
                        rewritePrivateAccessesInBinding(p, &item.binding, map);
                    }
                },
                .b_object => |obj| {
                    for (*prop of obj.properties) {
                        if (prop.flags.contains(.is_computed)) {
                            rewritePrivateAccessesInExpr(p, &prop.key, map);
                        }
                        if (prop.default_value != null) rewritePrivateAccessesInExpr(p, &prop.default_value.?, map);
                        rewritePrivateAccessesInBinding(p, &prop.value, map);
                    }
                },
                else => {},
            }
        }

        static fn rewritePrivateAccessesInArgs(p: *P, args: []G.Arg, map: *const PrivateLoweredMap) {
            for (*arg of args) {
                rewritePrivateAccessesInBinding(p, &arg.binding, map);
                if (arg.default != null) rewritePrivateAccessesInExpr(p, &arg.default.?, map);
            }
        }

        static fn rewritePrivateAccessesInClass(p: *P, cls: *G.Class, map: *const PrivateLoweredMap) {
            if (cls.extends != null) rewritePrivateAccessesInExpr(p, &cls.extends.?, map);
            for (*prop of cls.properties) {
                if (prop.flags.contains(.is_computed) && prop.key != null) {
                    rewritePrivateAccessesInExpr(p, &prop.key.?, map);
                }
                if (prop.value != null) rewritePrivateAccessesInExpr(p, &prop.value.?, map);
                if (prop.initializer != null) rewritePrivateAccessesInExpr(p, &prop.initializer.?, map);
                if (sb := prop.class_static_block) {
                    rewritePrivateAccessesInStmts(p, sb.stmts.slice(), map);
                }
            }
        }

        static fn rewritePrivateAccessesInStmts(p: *P, stmts: []Stmt, map: *const PrivateLoweredMap) {
            for (*stmt_item of stmts) {
                switch (stmt_item.data) {
                    .s_expr => |data| rewritePrivateAccessesInExpr(p, &data.value, map),
                    .s_return => |data| {
                        if (data.value != null) rewritePrivateAccessesInExpr(p, &data.value.?, map);
                    },
                    .s_throw => |data| rewritePrivateAccessesInExpr(p, &data.value, map),
                    .s_local => |data| {
                        for (*decl of data.decls.slice()) {
                            rewritePrivateAccessesInBinding(p, &decl.binding, map);
                            if (decl.value != null) rewritePrivateAccessesInExpr(p, &decl.value.?, map);
                        }
                    },
                    .s_if => |data| {
                        rewritePrivateAccessesInExpr(p, &data.test_, map);
                        rewritePrivateAccessesInStmts(p, (&data.yes)[0..1], map);
                        if (data.no != null) rewritePrivateAccessesInStmts(p, (&data.no.?)[0..1], map);
                    },
                    .s_block => |data| rewritePrivateAccessesInStmts(p, data.stmts, map),
                    .s_for => |data| {
                        if (data.init != null) rewritePrivateAccessesInStmts(p, (&data.init.?)[0..1], map);
                        if (data.test_ != null) rewritePrivateAccessesInExpr(p, &data.test_.?, map);
                        if (data.update != null) rewritePrivateAccessesInExpr(p, &data.update.?, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                    },
                    .s_for_in => |data| {
                        rewritePrivateAccessesInExpr(p, &data.value, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                        if (data.init.data == .s_expr) {
                            if (info := matchPrivateInfo(data.init.data.s_expr.value, map)) {
                                const l = data.init.loc;
                                rewritePrivateAccessesInExpr(p, &data.init.data.s_expr.value.data.e_index.target, map);
                                const tmp = newSym(p, .other, "_v");
                                const assign_stmt = p.s(S.SExpr{
                                    value: privateSetExpr(p, data.init.data.s_expr.value.data.e_index.target, info, useRef(p, tmp, l), l),
                                }, l);
                                const body_stmts = bun.handleOom(p.allocator.alloc(Stmt, 2));
                                body_stmts[0] = assign_stmt;
                                body_stmts[1] = data.body;
                                data.init = varDecl(p, tmp, null, l);
                                data.body = p.s(S.Block{ stmts: body_stmts }, l);
                            }
                        }
                    },
                    .s_for_of => |data| {
                        rewritePrivateAccessesInExpr(p, &data.value, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                        if (data.init.data == .s_expr) {
                            if (info := matchPrivateInfo(data.init.data.s_expr.value, map)) {
                                const l = data.init.loc;
                                rewritePrivateAccessesInExpr(p, &data.init.data.s_expr.value.data.e_index.target, map);
                                const tmp = newSym(p, .other, "_v");
                                const assign_stmt = p.s(S.SExpr{
                                    value: privateSetExpr(p, data.init.data.s_expr.value.data.e_index.target, info, useRef(p, tmp, l), l),
                                }, l);
                                const body_stmts = bun.handleOom(p.allocator.alloc(Stmt, 2));
                                body_stmts[0] = assign_stmt;
                                body_stmts[1] = data.body;
                                data.init = varDecl(p, tmp, null, l);
                                data.body = p.s(S.Block{ stmts: body_stmts }, l);
                            }
                        }
                    },
                    .s_while => |data| {
                        rewritePrivateAccessesInExpr(p, &data.test_, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                    },
                    .s_do_while => |data| {
                        rewritePrivateAccessesInExpr(p, &data.test_, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                    },
                    .s_switch => |data| {
                        rewritePrivateAccessesInExpr(p, &data.test_, map);
                        for (*case of data.cases) {
                            if (case.value != null) rewritePrivateAccessesInExpr(p, &case.value.?, map);
                            rewritePrivateAccessesInStmts(p, case.body, map);
                        }
                    },
                    .s_try => |data| {
                        rewritePrivateAccessesInStmts(p, data.body, map);
                        if (c := data.catch_) rewritePrivateAccessesInStmts(p, c.body, map);
                        if (f := data.finally) rewritePrivateAccessesInStmts(p, f.stmts, map);
                    },
                    .s_label => |data| rewritePrivateAccessesInStmts(p, (&data.stmt)[0..1], map),
                    .s_with => |data| {
                        rewritePrivateAccessesInExpr(p, &data.value, map);
                        rewritePrivateAccessesInStmts(p, (&data.body)[0..1], map);
                    },
                    .s_function => |data| {
                        rewritePrivateAccessesInArgs(p, data.func.args, map);
                        rewritePrivateAccessesInStmts(p, data.func.body.stmts, map);
                    },
                    .s_class => |data| rewritePrivateAccessesInClass(p, &data.class, map),
                    else => {},
                }
            }
        }

        // ── Public API ───────────────────────────────────────

        static fn lowerStandardDecoratorsStmt(p: *P, stmt: Stmt): []Stmt {
            const m: StdDecMode = .stmt;
            return lowerImpl(p, stmt, m);
        }

        static fn lowerStandardDecoratorsExpr(p: *P, cls: *G.Class, l: logger.Loc, name_from_context: ([]const u8)?): Expr {
            const result = lowerImpl(p, Stmt.empty(), { expr: {
                cls: cls,
                loc: l,
                name_from_context: name_from_context,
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

            // ── Phase 1: Setup ───────────────────────────────
            let class_name_ref: Ref = undefined;
            let class_name_loc: logger.Loc = undefined;
            let expr_class_ref: Ref? = null;
            let expr_class_is_anonymous = false;
            let expr_var_decls = ListManaged(G.Decl).init(p.allocator);

            if (is_expr) {
                expr_class_ref = newSym(p, .other, "_class");
                expr_var_decls.append({ binding: p.b(B.Identifier{ ref: expr_class_ref.? }, loc) }) catch unreachable;
                if (cn := cls.class_name) {
                    class_name_ref = cn.ref.?;
                    class_name_loc = cn.loc;
                } else {
                    class_name_ref = expr_class_ref.?;
                    class_name_loc = loc;
                    expr_class_is_anonymous = true;
                    if (name := name_from_context) {
                        if (canBeClassBindingName(name)) {
                            cls.class_name = { ref: newExactSym(p, .other, name), loc: loc };
                        }
                    }
                }
            } else {
                class_name_ref = cls.class_name.?.ref.?;
                class_name_loc = cls.class_name.?.loc;
            }

            let inner_class_ref: Ref = class_name_ref;
            if (!is_expr) {
                const cns = p.symbols.items[class_name_ref.innerIndex()].original_name;
                inner_class_ref = newExactSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{cns}) catch unreachable);
            }

            const class_decorators = cls.ts_decorators;
            cls.ts_decorators = {};

            const init_ref = newSym(p, .other, "_init");
            if (is_expr) {
                expr_var_decls.append({ binding: p.b(B.Identifier{ ref: init_ref }, loc) }) catch unreachable;
            }

            let base_ref: Ref? = null;
            if (cls.@"extends" != null) {
                base_ref = newSym(p, .other, "_base");
                if (is_expr) {
                    expr_var_decls.append({ binding: p.b(B.Identifier{ ref: base_ref.? }, loc) }) catch unreachable;
                }
            }

            // ── Phase 2: Pre-evaluate decorators/keys ────────
            let dec_counter: usize = 0;
            let class_dec_ref: Ref? = null;
            let class_dec_stmt: Stmt = Stmt.empty();
            let class_dec_assign_expr: Expr? = null;
            if (class_decorators.len > 0) {
                dec_counter += 1;
                class_dec_ref = newSym(p, .other, "_dec");
                const arr = p.newExpr(E.Array{ items: class_decorators }, loc);
                if (is_expr) {
                    expr_var_decls.append({ binding: p.b(B.Identifier{ ref: class_dec_ref.? }, loc) }) catch unreachable;
                    class_dec_assign_expr = assignTo(p, class_dec_ref.?, arr, loc);
                } else {
                    class_dec_stmt = varDecl(p, class_dec_ref.?, arr, loc);
                }
            }

            let prop_dec_refs: std.AutoHashMapUnmanaged(usize, Ref) = .{};
            let computed_key_refs: std.AutoHashMapUnmanaged(usize, Ref) = {};
            let pre_eval_stmts = ListManaged(Stmt).init(p.allocator);
            let computed_key_counter: usize = 0;

            // Pre-scan: determine if all private members or non-decorated instance fields need lowering
            let lower_all_private = false;
            let lower_all_instance_fields = false;
            {
                let has_any_private = false;
                let has_any_decorated = class_decorators.len > 0;
                for (cprop of cls.properties) {
                    if (cprop.kind == .class_static_block) continue;
                    if (!cprop.flags.contains(.is_static) && !cprop.flags.contains(.is_method) &&
                        (cprop.ts_decorators.len > 0 || cprop.kind == .auto_accessor))
                    {
                        lower_all_instance_fields = true;
                    }
                    if (cprop.ts_decorators.len > 0) {
                        has_any_decorated = true;
                        if (cprop.key != null && cprop.key.?.data == .e_private_identifier) {
                            lower_all_private = true;
                        }
                    }
                    if (cprop.kind == .auto_accessor) {
                        has_any_decorated = true;
                    }
                    if (cprop.key != null && cprop.key.?.data == .e_private_identifier) {
                        has_any_private = true;
                    }
                }
                if (!lower_all_private && has_any_private && has_any_decorated)
                    lower_all_private = true;
                if (lower_all_private)
                    lower_all_instance_fields = true;
            }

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
                    const dec_ref = newSym(p, .other, dec_name);
                    prop_dec_refs.put(p.allocator, prop_idx, dec_ref) catch unreachable;
                    if (is_expr) {
                        expr_var_decls.append({ binding: p.b(B.Identifier{ ref: dec_ref }, loc) }) catch unreachable;
                    }
                    pre_eval_stmts.append(varDecl(p, dec_ref, p.newExpr(E.Array{ items: prop.ts_decorators }, loc), loc)) catch unreachable;
                }
                if (prop.flags.contains(.is_computed) && prop.key != null) {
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
                    const captured_key = captureComputedKeyExpr(p, prop.key.?, loc);
                    pre_eval_stmts.append(varDecl(p, key_ref, captured_key, loc)) catch unreachable;
                    prop.key = useRef(p, key_ref, prop.key.?.loc);
                }
            }

            // Replace class name refs in pre-eval expressions for inner binding
            {
                const replacement_ref = if (is_expr) (expr_class_ref ?? class_name_ref) else inner_class_ref;
                if (!replacement_ref.eql(class_name_ref)) {
                    const rk: RewriteKind = { replace_ref: { old: class_name_ref, new_ref: replacement_ref } };
                    for (*pre_stmt of pre_eval_stmts.items) {
                        if (pre_stmt.data == .s_local) {
                            for (*decl of pre_stmt.data.s_local.decls.slice()) {
                                if (decl.value != null) rewriteExpr(p, &decl.value.?, rk);
                            }
                        }
                    }
                }
            }

            // For named class expressions: swap to expr_class_ref for suffix ops
            let original_class_name_for_decorator: ([]const u8)? = null;
            let orig_named_class_ref: Ref? = null;
            if (is_expr && !expr_class_is_anonymous && expr_class_ref != null) {
                orig_named_class_ref = class_name_ref;
                original_class_name_for_decorator = p.symbols.items[class_name_ref.innerIndex()].original_name;
                class_name_ref = expr_class_ref.?;
                class_name_loc = loc;
            }

            // ── Phase 3: __decoratorStart + base decls ───────
            const init_start_expr: Expr = brk: {
                let base_expr = p.newExpr(E.Undefined{}, loc);
                if (br := base_ref) {
                    base_expr = p.newExpr(E.Identifier{ ref: br }, loc);
                }
                break :brk callRt(p, loc, "__decoratorStart", &[base_expr]);
            };

            let base_decl_stmt: Stmt = Stmt.empty();
            if (!is_expr) {
                if (br := base_ref) base_decl_stmt = varDecl(p, br, cls.@"extends", loc);
            }

            const base_assign_expr: Expr? = if (is_expr && base_ref != null)
                assignTo(p, base_ref.?, cls.@"extends".?, loc)
            else
                null;

            if (br := base_ref) cls.@"extends" = useRef(p, br, loc);

            const init_decl_stmt: Stmt = if (!is_expr)
                varDecl(p, init_ref, init_start_expr, loc)
            else
                Stmt.empty();

            // ── Phase 4: Property loop ───────────────────────
            let suffix_exprs = ListManaged(Expr).init(p.allocator);
            let constructor_inject_stmts = ListManaged(Stmt).init(p.allocator);
            let new_properties = ListManaged(Property).init(p.allocator);
            let static_non_field_elements = ListManaged(Expr).init(p.allocator);
            let instance_non_field_elements = ListManaged(Expr).init(p.allocator);
            let has_static_private_methods = false;
            let has_instance_private_methods = false;
            let static_field_decorate = ListManaged(Expr).init(p.allocator);
            let instance_field_decorate = ListManaged(Expr).init(p.allocator);
            let static_accessor_count: usize = 0;
            let instance_accessor_count: usize = 0;
            let static_init_entries = ListManaged(FieldInitEntry).init(p.allocator);
            let instance_init_entries = ListManaged(FieldInitEntry).init(p.allocator);
            let static_element_order = ListManaged(StaticElement).init(p.allocator);
            let extracted_static_blocks = ListManaged(*G.ClassStaticBlock).init(p.allocator);
            let prefix_stmts = ListManaged(Stmt).init(p.allocator);
            let private_lowered_map = PrivateLoweredMap{};
            let accessor_storage_counter: usize = 0;
            let emitted_private_adds: std.AutoHashMapUnmanaged(u32, void) = .{};
            let static_private_add_blocks = ListManaged(Property).init(p.allocator);

            prop_idx = 0;
            while (prop_idx < cls.properties.len) : (prop_idx += 1) {
                const prop = &cls.properties[prop_idx];
                if (prop.ts_decorators.len == 0) {
                    // ── Non-decorated property ──
                    if (lower_all_private && prop.key != null &&
                        prop.key.?.data == .e_private_identifier && prop.kind != .class_static_block &&
                        prop.kind != .auto_accessor)
                    {
                        const nk_expr = prop.key.?;
                        const npriv_orig = p.symbols.items[nk_expr.data.e_private_identifier.ref.innerIndex()].original_name;
                        const npriv_inner = nk_expr.data.e_private_identifier.ref.innerIndex();

                        if (prop.flags.contains(.is_method)) {
                            // Non-decorated private method/getter/setter → WeakSet + fn extraction
                            const nk = methodKind(prop);
                            const existing = private_lowered_map.get(npriv_inner);
                            let ws_ref: Ref = undefined;
                            if (ex := existing) {
                                ws_ref = ex.storage_ref;
                            } else {
                                ws_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{npriv_orig[1..]}) catch unreachable);
                            }
                            const fn_nm = std.fmt.allocPrint(p.allocator, "_{s}{s}", .{ npriv_orig[1..], fnSuffix(nk) }) catch unreachable;
                            const fn_ref = newSym(p, .other, fn_nm);

                            let new_info = (existing ?? PrivateLoweredInfo{ storage_ref: ws_ref });
                            if (nk == 1) new_info.method_fn_ref = fn_ref else if (nk == 2) new_info.getter_fn_ref = fn_ref else new_info.setter_fn_ref = fn_ref;
                            private_lowered_map.put(p.allocator, npriv_inner, new_info) catch unreachable;

                            if (existing == null) {
                                prefix_stmts.append(varDecl2(p, ws_ref, newWeakSetExpr(p, loc), fn_ref, null, loc)) catch unreachable;
                            } else {
                                prefix_stmts.append(varDecl(p, fn_ref, null, loc)) catch unreachable;
                            }

                            if (prop.value != null) {
                                * = capturePrivateMethodWithSuper(p, prop, prop.flags.contains(.is_static), nk, npriv_orig[1..], loc, &prefix_stmts, &new_properties, &static_private_add_blocks, fn_ref);
                            } else {
                                prefix_stmts.append(p.s(S.SExpr{
                                    value: assignTo(p, fn_ref, p.newExpr(E.Undefined{}, loc), loc),
                                }, loc)) catch unreachable;
                            }

                            // __privateAdd (once per name)
                            if (!emitted_private_adds.contains(npriv_inner)) {
                                const void_val: void = undefined;
                                emitted_private_adds.put(p.allocator, npriv_inner, void_val) catch unreachable;
                                emitPrivateAdd(p, prop.flags.contains(.is_static), ws_ref, null, loc, &constructor_inject_stmts, &static_private_add_blocks);
                            }
                            continue;
                        } else {
                            // Non-decorated private field → WeakMap
                            const wm_nm = std.fmt.allocPrint(p.allocator, "_{s}", .{npriv_orig[1..]}) catch unreachable;
                            const wm_ref = newSym(p, .other, wm_nm);
                            private_lowered_map.put(p.allocator, npriv_inner, { storage_ref: wm_ref }) catch unreachable;
                            prefix_stmts.append(varDecl(p, wm_ref, newWeakMapExpr(p, loc), loc)) catch unreachable;

                            const init_val = if (iv := prop.initializer) maybeNameInitializer(p, iv, nk_expr, loc) else p.newExpr(E.Undefined{}, loc);
                            if (!prop.flags.contains(.is_static)) {
                                let prop_copy = prop.*;
                                prop_copy.key = useRef(p, wm_ref, loc);
                                prop_copy.initializer = init_val;
                                instance_init_entries.append({
                                    prop: prop_copy,
                                    is_private: true,
                                    is_accessor: false,
                                    is_decorated: false,
                                }) catch unreachable;
                            } else {
                                let sb_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
                                sb_stmts[0] = p.s(S.SExpr{
                                    value: callRt(p, loc, "__privateAdd", &[
                                        p.newExpr(E.This{}, loc),
                                        useRef(p, wm_ref, loc),
                                        init_val,
                                    ]),
                                }, loc);
                                const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
                                sb.* = { loc: loc, stmts: bun.BabyList(Stmt).fromOwnedSlice(sb_stmts) };
                                static_element_order.append({ kind: .block, index: extracted_static_blocks.items.len }) catch unreachable;
                                extracted_static_blocks.append(sb) catch unreachable;
                            }
                            continue;
                        }
                    }
                    // Undecorated auto-accessor → WeakMap + getter/setter
                    if (prop.kind == .auto_accessor) {
                        const accessor_name = brk: {
                            if (prop.key.?.data == .e_string && prop.key.?.data.e_string.isUTF8()) {
                                const name = std.fmt.allocPrint(p.allocator, "_{s}_acc{d}", .{ prop.key.?.data.e_string.data, accessor_storage_counter }) catch unreachable;
                                accessor_storage_counter += 1;
                                break :brk name;
                            }
                            const name = std.fmt.allocPrint(p.allocator, "_accessor_storage{d}", .{accessor_storage_counter}) catch unreachable;
                            accessor_storage_counter += 1;
                            break :brk name;
                        };
                        const wm_ref = newSym(p, .other, accessor_name);
                        if (lower_all_private && prop.key != null && prop.key.?.data == .e_private_identifier) {
                            private_lowered_map.put(
                                p.allocator,
                                prop.key.?.data.e_private_identifier.ref.innerIndex(),
                                { storage_ref: wm_ref },
                            ) catch unreachable;
                        }
                        prefix_stmts.append(varDecl(p, wm_ref, newWeakMapExpr(p, loc), loc)) catch unreachable;

                        // Getter: get foo() { return __privateGet(this, _foo); }
                        let get_body = bun.handleOom(p.allocator.alloc(Stmt, 1));
                        get_body[0] = p.s(S.Return{ value: callRt(p, loc, "__privateGet", &[
                            p.newExpr(E.This{}, loc),
                            useRef(p, wm_ref, loc),
                        ]) }, loc);
                        const get_fn = bun.handleOom(p.allocator.create(G.Fn));
                        get_fn.* = { body: { stmts: get_body, loc: loc } };

                        // Setter: set foo(v) { __privateSet(this, _foo, v); }
                        const setter_param_ref = newSym(p, .other, "v");
                        let set_body = bun.handleOom(p.allocator.alloc(Stmt, 1));
                        set_body[0] = p.s(S.SExpr{ value: callRt(p, loc, "__privateSet", &[
                            p.newExpr(E.This{}, loc),
                            useRef(p, wm_ref, loc),
                            useRef(p, setter_param_ref, loc),
                        ]) }, loc);
                        let setter_fn_args = bun.handleOom(p.allocator.alloc(G.Arg, 1));
                        setter_fn_args[0] = { binding: p.b(B.Identifier{ ref: setter_param_ref }, loc) };
                        const set_fn = bun.handleOom(p.allocator.create(G.Fn));
                        set_fn.* = { args: setter_fn_args, body: { stmts: set_body, loc: loc } };

                        let getter_flags = prop.flags;
                        getter_flags.insert(.is_method);
                        const acc_key: Expr? = if (ck_ref := computed_key_refs.get(prop_idx)) useRef(p, ck_ref, loc) else prop.key;
                        new_properties.append({
                            key: acc_key,
                            value: p.newExpr(E.Function{ func: get_fn.* }, loc),
                            kind: .get,
                            flags: getter_flags,
                        }) catch unreachable;
                        new_properties.append({
                            key: acc_key,
                            value: p.newExpr(E.Function{ func: set_fn.* }, loc),
                            kind: .set,
                            flags: getter_flags,
                        }) catch unreachable;

                        const init_val = if (iv := prop.initializer) maybeNameInitializer(p, iv, acc_key.?, loc) else p.newExpr(E.Undefined{}, loc);
                        if (!prop.flags.contains(.is_static)) {
                            let prop_copy = prop.*;
                            const is_priv = lower_all_private && prop.key != null && prop.key.?.data == .e_private_identifier;
                            if (is_priv) {
                                prop_copy.key = useRef(p, wm_ref, loc);
                            } else {
                                prop_copy.value = useRef(p, wm_ref, loc);
                            }
                            prop_copy.initializer = init_val;
                            instance_init_entries.append({
                                prop: prop_copy,
                                is_private: is_priv,
                                is_accessor: true,
                                is_decorated: false,
                            }) catch unreachable;
                        } else {
                            let sb_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
                            sb_stmts[0] = p.s(S.SExpr{
                                value: callRt(p, loc, "__privateAdd", &[
                                    p.newExpr(E.This{}, loc),
                                    useRef(p, wm_ref, loc),
                                    init_val,
                                ]),
                            }, loc);
                            const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
                            sb.* = { loc: loc, stmts: bun.BabyList(Stmt).fromOwnedSlice(sb_stmts) };
                            static_element_order.append({ kind: .block, index: extracted_static_blocks.items.len }) catch unreachable;
                            extracted_static_blocks.append(sb) catch unreachable;
                        }
                        continue;
                    }
                    // Static blocks → extract to suffix
                    if (prop.kind == .class_static_block) {
                        if (sb := prop.class_static_block) {
                            static_element_order.append({ kind: .block, index: extracted_static_blocks.items.len }) catch unreachable;
                            extracted_static_blocks.append(sb) catch unreachable;
                        }
                        continue;
                    }
                    if (lower_all_instance_fields && prop.kind == .normal && prop.key != null && !prop.flags.contains(.is_method) && !prop.flags.contains(.is_static)) {
                        let prop_copy = prop.*;
                        const init_key = if (ck_ref := computed_key_refs.get(prop_idx)) useRef(p, ck_ref, loc) else prop.key.?;
                        prop_copy.key = init_key;
                        prop_copy.initializer = if (iv := prop.initializer) maybeNameInitializer(p, iv, init_key, loc) else p.newExpr(E.Undefined{}, loc);
                        instance_init_entries.append({
                            prop: prop_copy,
                            is_private: false,
                            is_accessor: false,
                            is_decorated: false,
                        }) catch unreachable;
                        continue;
                    }
                    if (prop.kind == .normal && prop.key != null && !prop.flags.contains(.is_method) && prop.flags.contains(.is_static)) {
                        const init_val = if (iv := prop.initializer) maybeNameInitializer(p, iv, prop.key.?, loc) else p.newExpr(E.Undefined{}, loc);
                        let sb_stmts = bun.handleOom(p.allocator.alloc(Stmt, 1));
                        sb_stmts[0] = p.s(S.SExpr{
                            value: defineDataFieldExpr(p, p.newExpr(E.This{}, loc), prop.key.?, init_val, loc),
                        }, loc);
                        const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
                        sb.* = { loc: loc, stmts: bun.BabyList(Stmt).fromOwnedSlice(sb_stmts) };
                        static_element_order.append({ kind: .block, index: extracted_static_blocks.items.len }) catch unreachable;
                        extracted_static_blocks.append(sb) catch unreachable;
                        continue;
                    }
                    new_properties.append(prop.*) catch unreachable;
                    continue;
                }

                // ── Decorated property ──
                let flags: f64 = 0;
                if (prop.flags.contains(.is_method)) {
                    flags = switch (prop.kind) {
                        .get => 2,
                        .set => 3,
                        else => 1,
                    };
                } else {
                    flags = switch (prop.kind) {
                        .auto_accessor => 4,
                        else => 5,
                    };
                }
                if (prop.flags.contains(.is_static)) flags += 8;
                const is_private = prop.key.?.data == .e_private_identifier;
                if (is_private) flags += 16;

                let decorator_array = p.newExpr(E.Array{ items: prop.ts_decorators }, loc);
                if (dec_ref := prop_dec_refs.get(prop_idx)) {
                    decorator_array = useRef(p, dec_ref, loc);
                }

                const key_expr = prop.key.?;
                const k = @as(u8, @intFromFloat(flags)) & 7;

                let dec_arg_count: usize = 5;
                let private_storage_ref: Ref? = null;
                let private_extra_ref: Ref? = null;
                let private_method_fn_ref: Ref? = null;

                if (is_private) {
                    const private_orig = p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name;
                    const priv_inner = key_expr.data.e_private_identifier.ref.innerIndex();

                    if (k >= 1 && k <= 3) {
                        // Decorated private method/getter/setter → WeakSet
                        const existing = private_lowered_map.get(priv_inner);
                        let ws_ref: Ref = undefined;
                        if (ex := existing) {
                            ws_ref = ex.storage_ref;
                        } else {
                            ws_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{private_orig[1..]}) catch unreachable);
                        }
                        private_storage_ref = ws_ref;
                        const fn_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}{s}", .{ private_orig[1..], fnSuffix(k) }) catch unreachable);
                        private_method_fn_ref = fn_ref;

                        let new_info = (existing ?? PrivateLoweredInfo{ storage_ref: ws_ref });
                        if (k == 1) new_info.method_fn_ref = fn_ref else if (k == 2) new_info.getter_fn_ref = fn_ref else new_info.setter_fn_ref = fn_ref;
                        private_lowered_map.put(p.allocator, priv_inner, new_info) catch unreachable;

                        if (existing == null) {
                            prefix_stmts.append(varDecl2(p, ws_ref, newWeakSetExpr(p, loc), fn_ref, null, loc)) catch unreachable;
                        } else {
                            prefix_stmts.append(varDecl(p, fn_ref, null, loc)) catch unreachable;
                        }
                        dec_arg_count = 6;
                    } else if (k == 5) {
                        // Decorated private field → WeakMap
                        const wm_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{private_orig[1..]}) catch unreachable);
                        private_storage_ref = wm_ref;
                        private_lowered_map.put(p.allocator, priv_inner, { storage_ref: wm_ref }) catch unreachable;
                        prefix_stmts.append(varDecl(p, wm_ref, newWeakMapExpr(p, loc), loc)) catch unreachable;
                        dec_arg_count = 5;
                    } else if (k == 4) {
                        // Decorated private auto-accessor → WeakMap + descriptor
                        const wm_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}", .{private_orig[1..]}) catch unreachable);
                        private_storage_ref = wm_ref;
                        const acc_ref = newSym(p, .other, std.fmt.allocPrint(p.allocator, "_{s}_acc", .{private_orig[1..]}) catch unreachable);
                        private_method_fn_ref = acc_ref;
                        private_lowered_map.put(p.allocator, priv_inner, {
                            storage_ref: wm_ref,
                            accessor_desc_ref: acc_ref,
                        }) catch unreachable;
                        prefix_stmts.append(varDecl2(p, wm_ref, newWeakMapExpr(p, loc), acc_ref, null, loc)) catch unreachable;
                        dec_arg_count = 6;
                    }
                } else if (k == 4) {
                    // Decorated public auto-accessor → WeakMap
                    const accessor_name = brk: {
                        if (key_expr.data == .e_string && key_expr.data.e_string.isUTF8()) {
                            const name = std.fmt.allocPrint(p.allocator, "_{s}_acc{d}", .{ key_expr.data.e_string.data, accessor_storage_counter }) catch unreachable;
                            accessor_storage_counter += 1;
                            break :brk name;
                        }
                        const name = std.fmt.allocPrint(p.allocator, "_accessor_storage{d}", .{accessor_storage_counter}) catch unreachable;
                        accessor_storage_counter += 1;
                        break :brk name;
                    };
                    const wm_ref = newSym(p, .other, accessor_name);
                    private_extra_ref = wm_ref;
                    prefix_stmts.append(varDecl(p, wm_ref, newWeakMapExpr(p, loc), loc)) catch unreachable;
                    dec_arg_count = 6;
                }

                // Build __decorateElement args
                const target_ref = if (is_expr && expr_class_ref != null) expr_class_ref.? else class_name_ref;
                let dec_args = bun.handleOom(p.allocator.alloc(Expr, dec_arg_count));
                dec_args[0] = p.newExpr(E.Identifier{ ref: init_ref }, loc);
                dec_args[1] = p.newExpr(E.Number{ value: flags }, loc);
                dec_args[2] = if (is_private)
                    p.newExpr(E.String{ data: p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name }, loc)
                else
                    key_expr;
                dec_args[3] = decorator_array;

                if (is_private && private_storage_ref != null) {
                    dec_args[4] = useRef(p, private_storage_ref.?, loc);
                    if (dec_arg_count == 6) {
                        if (k >= 1 && k <= 3) {
                            dec_args[5] = if (prop.value != null)
                                capturePrivateMethodWithSuper(p, prop, prop.flags.contains(.is_static), k, p.symbols.items[key_expr.data.e_private_identifier.ref.innerIndex()].original_name[1..], loc, &prefix_stmts, &new_properties, &static_private_add_blocks, null)
                            else
                                p.newExpr(E.Undefined{}, loc);
                        } else if (k == 4) {
                            dec_args[5] = useRef(p, private_storage_ref.?, loc);
                        } else {
                            dec_args[5] = p.newExpr(E.Undefined{}, loc);
                        }
                    }
                } else {
                    p.recordUsage(target_ref);
                    dec_args[4] = p.newExpr(E.Identifier{ ref: target_ref }, class_name_loc);
                    if (dec_arg_count == 6) {
                        if (extra_ref := private_extra_ref) {
                            dec_args[5] = useRef(p, extra_ref, loc);
                        } else {
                            dec_args[5] = p.newExpr(E.Undefined{}, loc);
                        }
                    }
                }

                const raw_element = p.callRuntime(loc, "__decorateElement", dec_args);
                let element = raw_element;
                if (fn_ref := private_method_fn_ref) {
                    element = assignTo(p, fn_ref, raw_element, loc);
                }

                // Categorize the element
                if (k >= 4) {
                    // Field (k=5) or accessor (k=4) — remove from class body
                    let prop_copy = prop.*;
                    prop_copy.ts_decorators = {};
                    if (iv := prop_copy.initializer) {
                        prop_copy.initializer = maybeNameInitializer(p, iv, key_expr, loc);
                    }
                    if (is_private) {
                        if (ps_ref := private_storage_ref)
                            prop_copy.key = p.newExpr(E.Identifier{ ref: ps_ref }, loc);
                    }
                    if (pe_ref := private_extra_ref)
                        prop_copy.value = p.newExpr(E.Identifier{ ref: pe_ref }, loc);

                    const is_accessor = (k == 4);
                    const init_entry = FieldInitEntry{ prop: prop_copy, is_private: is_private, is_accessor: is_accessor };

                    if (prop.flags.contains(.is_static)) {
                        if (is_accessor) {
                            static_non_field_elements.append(element) catch unreachable;
                            static_accessor_count += 1;
                        } else {
                            static_field_decorate.append(element) catch unreachable;
                        }
                        static_element_order.append({ kind: .field_or_accessor, index: static_init_entries.items.len }) catch unreachable;
                        static_init_entries.append(init_entry) catch unreachable;
                    } else {
                        if (is_accessor) {
                            instance_non_field_elements.append(element) catch unreachable;
                            instance_accessor_count += 1;
                        } else {
                            instance_field_decorate.append(element) catch unreachable;
                        }
                        instance_init_entries.append(init_entry) catch unreachable;
                    }
                } else if (is_private && private_storage_ref != null) {
                    // Private method/getter/setter — remove from class body
                    const priv_inner2 = key_expr.data.e_private_identifier.ref.innerIndex();
                    if (!emitted_private_adds.contains(priv_inner2)) {
                        const void_val2: void = undefined;
                        emitted_private_adds.put(p.allocator, priv_inner2, void_val2) catch unreachable;
                        emitPrivateAdd(p, prop.flags.contains(.is_static), private_storage_ref.?, null, loc, &constructor_inject_stmts, &static_private_add_blocks);
                    }
                    if (prop.flags.contains(.is_static)) {
                        static_non_field_elements.append(element) catch unreachable;
                        has_static_private_methods = true;
                    } else {
                        instance_non_field_elements.append(element) catch unreachable;
                        has_instance_private_methods = true;
                    }
                } else {
                    // Public method/getter/setter — keep in class body
                    let new_prop = prop.*;
                    new_prop.ts_decorators = {};
                    new_properties.append(new_prop) catch unreachable;
                    if (prop.flags.contains(.is_static)) {
                        static_non_field_elements.append(element) catch unreachable;
                    } else {
                        instance_non_field_elements.append(element) catch unreachable;
                    }
                }
            }

            // ── Phase 5: Rewrite private accesses ────────────
            if (private_lowered_map.count() > 0) {
                const prev_rewrite_temps = g_rewrite_temps;
                g_rewrite_temps = &prefix_stmts;
                defer { g_rewrite_temps = prev_rewrite_temps; }
                for (*nprop of new_properties.items) {
                    if (nprop.value != null) rewritePrivateAccessesInExpr(p, &nprop.value.?, &private_lowered_map);
                    if (nprop.initializer != null) rewritePrivateAccessesInExpr(p, &nprop.initializer.?, &private_lowered_map);
                    if (sb := nprop.class_static_block)
                        rewritePrivateAccessesInStmts(p, sb.stmts.slice(), &private_lowered_map);
                }
                rewritePrivateAccessesInStmts(p, constructor_inject_stmts.items, &private_lowered_map);
                for (*spb of static_private_add_blocks.items) {
                    if (sb := spb.class_static_block)
                        rewritePrivateAccessesInStmts(p, sb.stmts.slice(), &private_lowered_map);
                }
                for (idx of 0..suffix_exprs.items.len) rewritePrivateAccessesInExpr(p, &suffix_exprs.items[idx], &private_lowered_map);
                for (*entry of instance_init_entries.items) {
                    if (entry.prop.initializer != null) rewritePrivateAccessesInExpr(p, &entry.prop.initializer.?, &private_lowered_map);
                }
                for (*entry of static_init_entries.items) {
                    if (entry.prop.initializer != null) rewritePrivateAccessesInExpr(p, &entry.prop.initializer.?, &private_lowered_map);
                }
                for (sb of extracted_static_blocks.items)
                    rewritePrivateAccessesInStmts(p, sb.stmts.slice(), &private_lowered_map);
                for (idx of 0..static_non_field_elements.items.len) rewritePrivateAccessesInExpr(p, &static_non_field_elements.items[idx], &private_lowered_map);
                for (idx of 0..instance_non_field_elements.items.len) rewritePrivateAccessesInExpr(p, &instance_non_field_elements.items[idx], &private_lowered_map);
                for (idx of 0..static_field_decorate.items.len) rewritePrivateAccessesInExpr(p, &static_field_decorate.items[idx], &private_lowered_map);
                for (idx of 0..instance_field_decorate.items.len) rewritePrivateAccessesInExpr(p, &instance_field_decorate.items[idx], &private_lowered_map);
                rewritePrivateAccessesInStmts(p, pre_eval_stmts.items, &private_lowered_map);
                rewritePrivateAccessesInStmts(p, prefix_stmts.items, &private_lowered_map);
            }

            // ── Phase 6: Emit suffix ─────────────────────────
            const static_field_count = static_field_decorate.items.len;
            const total_accessor_count = static_accessor_count + instance_accessor_count;
            const static_field_base_idx = total_accessor_count;
            const instance_accessor_base_idx = static_accessor_count;
            const instance_field_base_idx = total_accessor_count + static_field_count;

            // 1-4: __decorateElement calls in spec order
            suffix_exprs.appendSlice(static_non_field_elements.items) catch unreachable;
            suffix_exprs.appendSlice(instance_non_field_elements.items) catch unreachable;
            suffix_exprs.appendSlice(static_field_decorate.items) catch unreachable;
            suffix_exprs.appendSlice(instance_field_decorate.items) catch unreachable;

            // 5: Class decorator
            if (class_decorators.len > 0) {
                p.recordUsage(class_name_ref);
                let class_name_str: []const u8 = p.symbols.items[class_name_ref.innerIndex()].original_name;
                if (name := original_class_name_for_decorator) {
                    class_name_str = name;
                } else if (is_expr && expr_class_is_anonymous) {
                    if (nfc := name_from_context) {
                        class_name_str = nfc;
                    } else {
                        class_name_str = "";
                    }
                }

                let cls_dec_args = bun.handleOom(p.allocator.alloc(Expr, 5));
                cls_dec_args[0] = p.newExpr(E.Identifier{ ref: init_ref }, loc);
                cls_dec_args[1] = p.newExpr(E.Number{ value: 0 }, loc);
                cls_dec_args[2] = p.newExpr(E.String{ data: class_name_str }, loc);
                if (cdr := class_dec_ref) {
                    cls_dec_args[3] = useRef(p, cdr, loc);
                } else {
                    cls_dec_args[3] = p.newExpr(E.Array{ items: class_decorators }, loc);
                }
                cls_dec_args[4] = if (is_expr)
                    useRef(p, expr_class_ref.?, loc)
                else
                    p.newExpr(E.Identifier{ ref: class_name_ref }, class_name_loc);

                suffix_exprs.append(assignTo(p, class_name_ref, p.callRuntime(loc, "__decorateElement", cls_dec_args), class_name_loc)) catch unreachable;
            }

            // 6: Static method extra initializers
            if (static_non_field_elements.items.len > 0 || has_static_private_methods) {
                suffix_exprs.append(callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 3 }, loc),
                    useRef(p, class_name_ref, class_name_loc),
                ])) catch unreachable;
            }

            // 7: Static elements in source order
            {
                let s_accessor_idx: usize = 0;
                let s_field_idx: usize = 0;
                for (elem of static_element_order.items) {
                    switch (elem.kind) {
                        .block => {
                            const sb = extracted_static_blocks.items[elem.index];
                            const stmts_slice = sb.stmts.slice();
                            if (stmtsHaveSuper(stmts_slice)) {
                                new_properties.append({
                                    kind: .class_static_block,
                                    flags: Flags.Property.init({ is_static: true }),
                                    class_static_block: sb,
                                }) catch unreachable;
                                continue;
                            }
                            rewriteStmts(p, stmts_slice, { replace_this: { sym_ref: class_name_ref, loc: class_name_loc } });
                            if (old_ref := orig_named_class_ref) {
                                rewriteStmts(p, stmts_slice, { replace_ref: { old: old_ref, new_ref: class_name_ref } });
                            }

                            // Check if all statements are simple expressions
                            const all_exprs = blk: {
                                for (sb_stmt of stmts_slice) {
                                    if (sb_stmt.data != .s_expr) break :blk false;
                                }
                                break :blk true;
                            };

                            if (all_exprs) {
                                for (sb_stmt of stmts_slice) {
                                    suffix_exprs.append(sb_stmt.data.s_expr.value) catch unreachable;
                                }
                            } else {
                                // Wrap in IIFE to preserve non-expression statements
                                const iife_body = p.newExpr(E.Arrow{
                                    body: { loc: loc, stmts: stmts_slice },
                                    is_async: false,
                                }, loc);
                                suffix_exprs.append(p.newExpr(E.Call{
                                    target: iife_body,
                                    args: ExprNodeList.empty,
                                }, loc)) catch unreachable;
                            }
                        },
                        .field_or_accessor => {
                            const entry = static_init_entries.items[elem.index];
                            const field_idx: usize = if (entry.is_accessor) brk: {
                                const idx = s_accessor_idx;
                                s_accessor_idx += 1;
                                break :brk idx;
                            } else brk: {
                                const idx = static_field_base_idx + s_field_idx;
                                s_field_idx += 1;
                                break :brk idx;
                            };

                            const init_has_super = if (init_val := entry.prop.initializer) exprHasSuper(init_val) else false;
                            const target_cls_expr = if (init_has_super)
                                p.newExpr(E.This{}, loc)
                            else
                                useRef(p, class_name_ref, class_name_loc);

                            const run_args_count: usize = if (entry.prop.initializer != null) 4 else 3;
                            const run_args = bun.handleOom(p.allocator.alloc(Expr, run_args_count));
                            run_args[0] = useRef(p, init_ref, loc);
                            run_args[1] = p.newExpr(E.Number{ value: initFlag(field_idx) }, loc);
                            run_args[2] = target_cls_expr;
                            if (init_val := entry.prop.initializer) {
                                let rewritten_init = init_val;
                                if (!init_has_super) {
                                    rewriteExpr(p, &rewritten_init, { replace_this: { sym_ref: class_name_ref, loc: class_name_loc } });
                                    if (old_ref := orig_named_class_ref) {
                                        rewriteExpr(p, &rewritten_init, { replace_ref: { old: old_ref, new_ref: class_name_ref } });
                                    }
                                }
                                run_args[3] = rewritten_init;
                            }
                            const run_init_call = p.callRuntime(loc, "__runInitializers", run_args);

                            const assign_or_add = if (entry.is_accessor || entry.is_private) brk: {
                                const wm_ref_expr = if (entry.is_accessor && !entry.is_private)
                                    entry.prop.value.?
                                else
                                    entry.prop.key.?;
                                break :brk callRt(p, loc, "__privateAdd", &[
                                    target_cls_expr,
                                    wm_ref_expr,
                                    run_init_call,
                                ]);
                            } else brk: {
                                break :brk defineDataFieldExpr(p, target_cls_expr, entry.prop.key.?, run_init_call, loc);
                            };

                            const extra_init_call = callRt(p, loc, "__runInitializers", &[
                                useRef(p, init_ref, loc),
                                p.newExpr(E.Number{ value: extraInitFlag(field_idx) }, loc),
                                target_cls_expr,
                            ]);

                            if (init_has_super) {
                                let block_stmts = bun.handleOom(p.allocator.alloc(Stmt, 2));
                                block_stmts[0] = p.s(S.SExpr{ value: assign_or_add }, loc);
                                block_stmts[1] = p.s(S.SExpr{ value: extra_init_call }, loc);
                                const sb = bun.handleOom(p.allocator.create(G.ClassStaticBlock));
                                sb.* = { loc: loc, stmts: bun.BabyList(Stmt).fromOwnedSlice(block_stmts) };
                                new_properties.append({
                                    kind: .class_static_block,
                                    flags: Flags.Property.init({ is_static: true }),
                                    class_static_block: sb,
                                }) catch unreachable;
                            } else {
                                suffix_exprs.append(assign_or_add) catch unreachable;
                                suffix_exprs.append(extra_init_call) catch unreachable;
                            }
                        },
                    }
                }
            }

            // 8: Class extra initializers
            if (class_decorators.len > 0) {
                suffix_exprs.append(callRt(p, loc, "__runInitializers", &[
                    useRef(p, init_ref, loc),
                    p.newExpr(E.Number{ value: 1 }, loc),
                    useRef(p, class_name_ref, class_name_loc),
                ])) catch unreachable;
            }

            // 9: __decoratorMetadata
            if (class_decorators.len > 0 || prop_dec_refs.count() > 0) {
                suffix_exprs.append(callRt(p, loc, "__decoratorMetadata", &[
                    useRef(p, init_ref, loc),
                    useRef(p, class_name_ref, class_name_loc),
                ])) catch unreachable;
            }

            // ── Phase 7: Constructor injection ───────────────
            if (instance_non_field_elements.items.len > 0 || has_instance_private_methods) {
                constructor_inject_stmts.append(p.s(S.SExpr{
                    value: callRt(p, loc, "__runInitializers", &[
                        useRef(p, init_ref, loc),
                        p.newExpr(E.Number{ value: 5 }, loc),
                        p.newExpr(E.This{}, loc),
                    ]),
                }, loc)) catch unreachable;
            }

            // Instance field/accessor init + extra-init
            {
                let i_accessor_idx: usize = 0;
                let i_field_idx: usize = 0;
                for (entry of instance_init_entries.items) {
                    if (!entry.is_decorated) {
                        const init_val = entry.prop.initializer ?? p.newExpr(E.Undefined{}, loc);
                        if (entry.is_accessor || entry.is_private) {
                            const wm_ref_expr = if (entry.is_accessor && !entry.is_private)
                                entry.prop.value.?
                            else
                                entry.prop.key.?;
                            constructor_inject_stmts.append(p.s(S.SExpr{
                                value: callRt(p, loc, "__privateAdd", &[
                                    p.newExpr(E.This{}, loc),
                                    wm_ref_expr,
                                    init_val,
                                ]),
                            }, loc)) catch unreachable;
                        } else {
                            constructor_inject_stmts.append(p.s(S.SExpr{
                                value: defineDataFieldExpr(p, p.newExpr(E.This{}, loc), entry.prop.key.?, init_val, loc),
                            }, loc)) catch unreachable;
                        }
                        continue;
                    }
                    const field_idx: usize = if (entry.is_accessor) brk: {
                        const idx = instance_accessor_base_idx + i_accessor_idx;
                        i_accessor_idx += 1;
                        break :brk idx;
                    } else brk: {
                        const idx = instance_field_base_idx + i_field_idx;
                        i_field_idx += 1;
                        break :brk idx;
                    };

                    const run_args_count: usize = if (entry.prop.initializer != null) 4 else 3;
                    const run_args = bun.handleOom(p.allocator.alloc(Expr, run_args_count));
                    run_args[0] = useRef(p, init_ref, loc);
                    run_args[1] = p.newExpr(E.Number{ value: initFlag(field_idx) }, loc);
                    run_args[2] = p.newExpr(E.This{}, loc);
                    if (init_val := entry.prop.initializer) run_args[3] = init_val;
                    const run_init_call = p.callRuntime(loc, "__runInitializers", run_args);

                    if (entry.is_accessor || entry.is_private) {
                        const wm_ref_expr = if (entry.is_accessor && !entry.is_private)
                            entry.prop.value.?
                        else
                            entry.prop.key.?;
                        constructor_inject_stmts.append(p.s(S.SExpr{
                            value: callRt(p, loc, "__privateAdd", &[
                                p.newExpr(E.This{}, loc),
                                wm_ref_expr,
                                run_init_call,
                            ]),
                        }, loc)) catch unreachable;
                    } else {
                        constructor_inject_stmts.append(p.s(S.SExpr{
                            value: defineDataFieldExpr(p, p.newExpr(E.This{}, loc), entry.prop.key.?, run_init_call, loc),
                        }, loc)) catch unreachable;
                    }

                    // Extra initializer
                    constructor_inject_stmts.append(p.s(S.SExpr{
                        value: callRt(p, loc, "__runInitializers", &[
                            useRef(p, init_ref, loc),
                            p.newExpr(E.Number{ value: extraInitFlag(field_idx) }, loc),
                            p.newExpr(E.This{}, loc),
                        ]),
                    }, loc)) catch unreachable;
                }
            }

            // Inject into constructor
            if (constructor_inject_stmts.items.len > 0) {
                let found_constructor = false;
                for (*nprop of new_properties.items) {
                    if (nprop.kind == .normal && nprop.flags.contains(.is_method) && !nprop.flags.contains(.is_static) && nprop.key != null &&
                        nprop.key.?.data == .e_string && nprop.key.?.data.e_string.eqlComptime("constructor"))
                    {
                        const func = nprop.value.?.data.e_function;
                        let body_stmts = ListManaged(Stmt).fromOwnedSlice(p.allocator, func.func.body.stmts);
                        let super_index: usize? = null;
                        let index: usize = 0;
                        while (index < body_stmts.items.len) : (index += 1) {
                            const item = body_stmts.items[index];
                            if (item.data != .s_expr) continue;
                            if (item.data.s_expr.value.data != .e_call) continue;
                            if (item.data.s_expr.value.data.e_call.target.data != .e_super) continue;
                            super_index = index;
                            break;
                        }
                        let insert_at: usize = 0;
                        if (j := super_index) {
                            insert_at = j + 1;
                            body_stmts.insertSlice(insert_at, constructor_inject_stmts.items) catch unreachable;
                            func.func.body.stmts = body_stmts.items;
                        } else if (cls.@"extends" != null) {
                            func.func.body.stmts = injectAfterNestedSuperStmts(p, func.func.body.stmts, constructor_inject_stmts.items, loc);
                        } else {
                            body_stmts.insertSlice(insert_at, constructor_inject_stmts.items) catch unreachable;
                            func.func.body.stmts = body_stmts.items;
                        }
                        found_constructor = true;
                        break;
                    }
                }

                if (!found_constructor) {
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

            // Static private __privateAdd blocks at beginning
            if (static_private_add_blocks.items.len > 0) {
                new_properties.insertSlice(0, static_private_add_blocks.items) catch unreachable;
            }

            cls.properties = new_properties.items;
            cls.has_decorators = false;
            cls.should_lower_standard_decorators = false;

            // ── Phase 8: Assemble output ─────────────────────
            if (is_expr) {
                let comma_parts = ListManaged(Expr).init(p.allocator);
                if (cda := class_dec_assign_expr) comma_parts.append(cda) catch unreachable;
                if (ba := base_assign_expr) comma_parts.append(ba) catch unreachable;

                // Convert S.Local decls to comma assignments
                appendDeclsAsAssigns(&comma_parts, &expr_var_decls, pre_eval_stmts.items, p, loc);
                appendDeclsAsAssigns(&comma_parts, &expr_var_decls, prefix_stmts.items, p, loc);

                // _init = __decoratorStart(...)
                comma_parts.append(assignTo(p, init_ref, init_start_expr, loc)) catch unreachable;

                // _class = class { ... }
                comma_parts.append(assignTo(p, expr_class_ref.?, p.newExpr(cls.*, loc), loc)) catch unreachable;

                comma_parts.appendSlice(suffix_exprs.items) catch unreachable;

                // Final value
                const final_ref = if (class_decorators.len > 0) class_name_ref else expr_class_ref.?;
                comma_parts.append(useRef(p, final_ref, loc)) catch unreachable;

                // Build comma chain
                let result = comma_parts.items[0];
                for (part of comma_parts.items[1..]) {
                    result = p.newExpr(E.Binary{
                        op: .bin_comma,
                        left: result,
                        right: part,
                    }, loc);
                }

                // Emit block-scoped let declarations (deduplicated)
                if (expr_var_decls.items.len > 0) {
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
                    const var_decl_stmt = p.s(S.Local{
                        kind: .k_let,
                        decls: Decl.List.fromOwnedSlice(unique_decls.items),
                    }, loc);
                    if (stmt_list := p.nearest_stmt_list) {
                        stmt_list.append(var_decl_stmt) catch unreachable;
                    }
                }

                let out = ListManaged(Stmt).initCapacity(p.allocator, 1) catch unreachable;
                out.appendAssumeCapacity(p.s(S.SExpr{ value: result }, loc));
                return out.items;
            }

            // Statement mode
            let out = ListManaged(Stmt).initCapacity(p.allocator, prefix_stmts.items.len + pre_eval_stmts.items.len + 5 + suffix_exprs.items.len) catch unreachable;
            if (class_dec_stmt.data != .s_empty) out.append(class_dec_stmt) catch unreachable;
            if (base_decl_stmt.data != .s_empty) out.append(base_decl_stmt) catch unreachable;
            out.appendSlice(pre_eval_stmts.items) catch unreachable;
            out.appendSlice(prefix_stmts.items) catch unreachable;
            out.appendAssumeCapacity(init_decl_stmt);
            out.appendAssumeCapacity(stmt);
            for (expr of suffix_exprs.items) {
                out.append(p.s(S.SExpr{ value: expr }, expr.loc)) catch unreachable;
            }
            // Inner class binding: let _Foo = Foo
            if (!inner_class_ref.eql(class_name_ref)) {
                p.recordUsage(class_name_ref);
                let inner_decls = bun.handleOom(p.allocator.alloc(G.Decl, 1));
                inner_decls[0] = {
                    binding: p.b(B.Identifier{ ref: inner_class_ref }, loc),
                    value: p.newExpr(E.Identifier{ ref: class_name_ref }, class_name_loc),
                };
                out.append(p.s(S.Local{
                    kind: .k_let,
                    decls: Decl.List.fromOwnedSlice(inner_decls),
                }, loc)) catch unreachable;
            }

            return out.items;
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
@tls let g_rewrite_temps: (*ListManaged(Stmt))? = null;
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
const isEvalOrArguments = js_parser.isEvalOrArguments;

fn canBeClassBindingName(name: []const u8): bool {
    return js_lexer.isIdentifier(name) &&
        !js_lexer.Keywords.has(name) &&
        !js_lexer.StrictModeReservedWords.has(name) &&
        !std.mem.eql(u8, name, "await") &&
        !isEvalOrArguments(name);
}
