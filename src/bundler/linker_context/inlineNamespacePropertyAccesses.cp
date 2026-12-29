import bun from "bun";

const Logger = bun.logger;
const Index = bun.bundle_v2.Index;
const Part = bun.bundle_v2.Part;
const RefImportData = bun.bundle_v2.RefImportData;
const ResolvedExports = bun.bundle_v2.ResolvedExports;
const LinkerContext = bun.bundle_v2.LinkerContext;
const js_ast = bun.bundle_v2.js_ast;
const Ref = js_ast.Ref;

const NsInlineTarget = struct {
    target_id: Index.Int,
    re_exports: []const js_ast.Dependency,
};

const PartRefKey = struct {
    part_index: u32,
    ns_ref: Ref,
};

const NsPropInliner = struct {
    client: *LinkerContext,
    source_id: Index.Int,
    part_index: u32 = 0,
    symbol_uses: *Part.SymbolUseMap = undefined,
    ns_targets: *const std.AutoArrayHashMap(Ref, NsInlineTarget),
    resolved_exports: []ResolvedExports,
    imports_to_bind: []RefImportData,
    named_imports: []js_ast.Ast.NamedImports,
    inlined_items: *std.AutoArrayHashMap(Ref, bun.StringArrayHashMap(Ref)),
    changed_ns_refs: *std.AutoArrayHashMap(Ref, void),
    un_inlined_ns_uses: *std.AutoArrayHashMap(PartRefKey, void),
    stack_check: bun.StackCheck,

    fn visitStmts(*_, stmts: []js_ast.Stmt) {
        let i: usize = 0;
        while (i < stmts.len) : (i += 1) {
            _.visitStmt(&stmts[i]);
        }
    }

    fn visitExprSlice(*_, exprs: []js_ast.Expr) {
        let i: usize = 0;
        while (i < exprs.len) : (i += 1) {
            _.visitExpr(&exprs[i], false);
        }
    }

    fn visitProps(*_, props: []js_ast.G.Property) {
        let i: usize = 0;
        while (i < props.len) : (i += 1) {
            if (props[i].key != null) _.visitExpr(&props[i].key.?, false);
            if (props[i].value != null) _.visitExpr(&props[i].value.?, false);
            if (props[i].initializer != null) _.visitExpr(&props[i].initializer.?, false);
        }
    }

    fn visitArgs(*_, args: []js_ast.G.Arg) {
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (args[i].default != null) _.visitExpr(&args[i].default.?, false);
        }
    }

    fn visitStmt(*_, stmt: *js_ast.Stmt) {
        if (!_.stack_check.isSafeToRecurse()) return;
        switch (stmt.data) {
            .s_block blk => _.visitStmts(blk.stmts),
            .s_do_while dw => {
                _.visitStmt(&dw.body);
                _.visitExpr(&dw.test_, false);
            },
            .s_for f => {
                if (f.init != null) _.visitStmt(&f.init.?);
                if (f.test_ != null) _.visitExpr(&f.test_.?, false);
                if (f.update != null) _.visitExpr(&f.update.?, false);
                _.visitStmt(&f.body);
            },
            .s_for_in fi => {
                _.visitStmt(&fi.init);
                _.visitExpr(&fi.value, false);
                _.visitStmt(&fi.body);
            },
            .s_for_of fo => {
                _.visitStmt(&fo.init);
                _.visitExpr(&fo.value, false);
                _.visitStmt(&fo.body);
            },
            .s_if i => {
                _.visitExpr(&i.test_, false);
                _.visitStmt(&i.yes);
                if (i.no != null) _.visitStmt(&i.no.?);
            },
            .s_label l => _.visitStmt(&l.stmt),
            .s_local l => {
                if (_.tryRewriteAwaitImportDestructuring(stmt, l)) {
                    return;
                }
                const decls = l.decls.slice();
                let i: usize = 0;
                while (i < decls.len) : (i += 1) {
                    if (decls[i].value != null) _.visitExpr(&decls[i].value.?, false);
                }
            },
            .s_return r => {
                if (r.value != null) _.visitExpr(&r.value.?, false);
            },
            .s_switch sw => {
                _.visitExpr(&sw.test_, false);
                let i: usize = 0;
                while (i < sw.cases.len) : (i += 1) {
                    if (sw.cases[i].value != null) _.visitExpr(&sw.cases[i].value.?, false);
                    _.visitStmts(sw.cases[i].body);
                }
            },
            .s_throw t => _.visitExpr(&t.value, false),
            .s_try t => {
                _.visitStmts(t.body);
                if (t.catch_ != null) _.visitStmts(t.catch_.?.body);
                if (t.finally != null) _.visitStmts(t.finally.?.stmts);
            },
            .s_while w => {
                _.visitExpr(&w.test_, false);
                _.visitStmt(&w.body);
            },
            .s_with w => {
                _.visitExpr(&w.value, false);
                _.visitStmt(&w.body);
            },
            .s_expr e => _.visitExpr(&e.value, false),
            .s_export_default ed => {
                switch (ed.value) {
                    .expr => _.visitExpr(&ed.value.expr, false),
                    .stmt => _.visitStmt(&ed.value.stmt),
                }
            },
            .s_export_equals ee => _.visitExpr(&ee.value, false),
            .s_function f => _.visitFn(&f.func),
            .s_class c => _.visitClass(&c.@"class"),
            else => {},
        }
    }

    fn visitFn(*_, f: *js_ast.G.Fn) {
        _.visitArgs(f.args);
        _.visitStmts(f.body.stmts);
    }

    fn visitClass(*_, c: *js_ast.G.Class) {
        if (c.extends != null) _.visitExpr(&c.extends.?, false);
        _.visitProps(c.properties);
    }

    fn visitExpr(*_, expr: *js_ast.Expr, is_protected: bool) {
        if (!_.stack_check.isSafeToRecurse()) return;
        switch (expr.data) {
            .e_array arr => _.visitExprSlice(arr.items.slice()),
            .e_unary un => {
                const protect = un.op == .un_delete || un.op == .un_pre_inc || un.op == .un_pre_dec || un.op == .un_post_inc || un.op == .un_post_dec;
                _.visitExpr(&un.value, protect);
            },
            .e_binary bin => {
                const is_assign = @intFromEnum(bin.op) >= @intFromEnum(js_ast.Op.Code.bin_assign);
                _.visitExpr(&bin.left, is_assign);
                _.visitExpr(&bin.right, false);
            },
            .e_class c => _.visitClass(c),
            .e_new n => {
                _.visitExpr(&n.target, false);
                _.visitExprSlice(n.args.slice());
            },
            .e_function f => _.visitFn(&f.func),
            .e_call c => {
                _.visitExpr(&c.target, false);
                _.visitExprSlice(c.args.slice());
            },
            .e_dot d => {
                if (!is_protected && d.optional_chain == null && d.target.data == .e_import_identifier) {
                    const ns_ref = d.target.data.e_import_identifier.ref;
                    if (ns_target := _.ns_targets.get(ns_ref)) {
                        _.tryInlineProp(expr, ns_ref, ns_target, d.name, d.name_loc);
                        return;
                    }
                }
                _.visitExpr(&d.target, false);
            },
            .e_index idx => {
                _.visitExpr(&idx.index, false);
                if (!is_protected && idx.optional_chain == null && idx.target.data == .e_import_identifier && idx.index.data == .e_string) {
                    const str = idx.index.data.e_string;
                    if (!str.is_utf16) {
                        const ns_ref = idx.target.data.e_import_identifier.ref;
                        if (ns_target := _.ns_targets.get(ns_ref)) {
                            _.tryInlineProp(expr, ns_ref, ns_target, str.data, idx.index.loc);
                            return;
                        }
                    }
                }
                _.visitExpr(&idx.target, false);
            },
            .e_import_identifier id => {
                if (_.ns_targets.contains(id.ref)) {
                    _.un_inlined_ns_uses.put(.{ part_index: _.part_index, ns_ref: id.ref }, undefined) catch unreachable;
                }
            },
            .e_arrow arr => {
                _.visitArgs(arr.args);
                _.visitStmts(arr.body.stmts);
            },
            .e_jsx_element jsx => {
                if (jsx.tag != null) _.visitExpr(&jsx.tag.?, false);
                _.visitProps(jsx.properties.slice());
                _.visitExprSlice(jsx.children.slice());
            },
            .e_object obj => _.visitProps(obj.properties.slice()),
            .e_spread sp => _.visitExpr(&sp.value, false),
            .e_template tpl => {
                if (tpl.tag != null) _.visitExpr(&tpl.tag.?, false);
                let i: usize = 0;
                while (i < tpl.parts.len) : (i += 1) {
                    _.visitExpr(&tpl.parts[i].value, false);
                }
            },
            .e_await aw => _.visitExpr(&aw.value, false),
            .e_yield y => {
                if (y.value != null) _.visitExpr(&y.value.?, false);
            },
            .e_if i => {
                _.visitExpr(&i.test_, false);
                _.visitExpr(&i.yes, false);
                _.visitExpr(&i.no, false);
            },
            else => {},
        }
    }

    fn tryRewriteAwaitImportDestructuring(*_, stmt: *js_ast.Stmt, l: *js_ast.S.Local): bool {
        if ((l.kind != .k_const && l.kind != .k_var) || l.decls.len != 1) return false;
        const decl = l.decls.slice()[0];
        if (decl.binding.data != .b_object || decl.value == null) return false;
        const init_val = decl.value.?;
        if (init_val.data != .e_await) return false;
        const inner = init_val.data.e_await.value;
        if (inner.data != .e_import) return false;
        const imp = inner.data.e_import;
        if (imp.isImportRecordNull()) return false;
        const records = _.client.graph.ast.items(.import_records)[_.source_id];
        if (imp.import_record_index >= records.len) return false;
        const rec = records.at(imp.import_record_index);
        if (rec.kind != .dynamic || !rec.source_index.isValid()) return false;
        const target_id = rec.source_index.get();
        if (target_id >= _.resolved_exports.len) return false;
        const target_exports_kind = _.client.graph.ast.items(.exports_kind)[target_id];
        const target_flags = _.client.graph.meta.items(.flags)[target_id];
        const target_export_stars = _.client.graph.ast.items(.export_star_import_records)[target_id];
        if (target_exports_kind != .esm || target_flags.wrap == .cjs || target_export_stars.len != 0) return false;

        const props = decl.binding.data.b_object.properties;
        if (props.len == 0) return false;
        for (prop of props) {
            if (prop.flags.contains(.is_spread) || prop.flags.contains(.is_computed) || prop.default_value != null) return false;
            if (prop.key.data != .e_string || prop.key.data.e_string.is_utf16) return false;
            if (prop.value.data != .b_identifier) return false;
            const local_ref = prop.value.data.b_identifier.ref;
            if (sym := _.client.graph.symbols.get(local_ref)) {
                if (sym.has_been_assigned_to) return false;
            }
            if (_.resolved_exports[target_id].get(prop.key.data.e_string.data) == null) return false;
        }

        const allocator = _.client.allocator();
        for (prop of props) {
            const prop_name = prop.key.data.e_string.data;
            const local_ref = prop.value.data.b_identifier.ref;
            const exp = _.resolved_exports[target_id].get(prop_name).?;
            let final_source = exp.data.source_index;
            let final_ref = exp.data.import_ref;
            if (imp_data := _.imports_to_bind[final_source.get()].get(final_ref)) {
                final_source = imp_data.data.source_index;
                final_ref = imp_data.data.import_ref;
            }
            * = _.client.graph.symbols.merge(local_ref, final_ref);
            if (target_id < _.client.graph.meta.len) {
                const use_gop = _.symbol_uses.getOrPut(allocator, final_ref) catch unreachable;
                if (use_gop.found_existing) {
                    use_gop.value_ptr.count_estimate += 1;
                } else {
                    use_gop.value_ptr.* = .{ count_estimate: 1 };
                }
            }
        }
        stmt.data = .{ .s_expr = js_ast.Stmt.Data.Store.append(js_ast.S.SExpr, .{ .value = init_val }) };
        const target_exports_ref = _.client.graph.ast.items(.exports_ref)[target_id];
        if (target_exports_ref.isValid()) {
            if (u := _.symbol_uses.getPtr(target_exports_ref)) {
                if (u.count_estimate > 1) {
                    u.count_estimate -= 1;
                } else {
                    * = _.symbol_uses.swapRemove(target_exports_ref);
                }
            }
            let still_used = false;
            const src_parts = _.client.graph.ast.items(.parts)[_.source_id].slice();
            let pi: u32 = 1;
            while (pi < src_parts.len) : (pi += 1) {
                if (u2 := src_parts[pi].symbol_uses.get(target_exports_ref)) {
                    if (u2.count_estimate > 0) {
                        still_used = true;
                        break;
                    }
                }
            }
            if (!still_used) {
                * = _.imports_to_bind[_.source_id].swapRemove(target_exports_ref);
            }
        }
        return true;
    }

    fn tryInlineProp(*_, expr: *js_ast.Expr, ns_ref: Ref, ns_target: NsInlineTarget, prop_name: string, loc: Logger.Loc) {
        if (exp := _.resolved_exports[ns_target.target_id].get(prop_name)) {
            let final_source = exp.data.source_index;
            let final_ref = exp.data.import_ref;
            let extra_re_exports: []const js_ast.Dependency = [];
            if (imp := _.imports_to_bind[final_source.get()].get(final_ref)) {
                final_source = imp.data.source_index;
                final_ref = imp.data.import_ref;
                extra_re_exports = imp.re_exports.slice();
            }

            const allocator = _.client.allocator();
            const map_gop = _.inlined_items.getOrPut(ns_ref) catch unreachable;
            if (!map_gop.found_existing) {
                map_gop.value_ptr.* = bun.StringArrayHashMap(Ref).init(allocator);
            }
            const prop_gop = map_gop.value_ptr.getOrPut(prop_name) catch unreachable;
            let new_ref: Ref = undefined;
            if (prop_gop.found_existing) {
                new_ref = prop_gop.value_ptr.*;
            } else {
                new_ref = _.client.graph.generateNewSymbol(_.source_id, .@"import", prop_name);
                _.client.graph.symbols.get(new_ref).?.import_item_status = .generated;
                prop_gop.value_ptr.* = new_ref;

                let deps = std.array_list.Managed(js_ast.Dependency).initCapacity(allocator, ns_target.re_exports.len + extra_re_exports.len) catch unreachable;
                deps.appendSliceAssumeCapacity(ns_target.re_exports);
                deps.appendSliceAssumeCapacity(extra_re_exports);

                _.imports_to_bind[_.source_id].put(allocator, new_ref, .{
                    .re_exports = bun.BabyList(js_ast.Dependency).fromOwnedSlice(deps.items),
                    .data = .{
                        .source_index = final_source,
                        .import_ref = final_ref,
                    },
                }) catch unreachable;

                const import_record_index = if (ni := _.named_imports[_.source_id].get(ns_ref)) ni.import_record_index else 0;
                _.named_imports[_.source_id].put(allocator, new_ref, .{
                    .alias = prop_name,
                    .alias_loc = loc,
                    .namespace_ref = ns_ref,
                    .import_record_index = import_record_index,
                }) catch unreachable;
            }

            if (ni_ptr := _.named_imports[_.source_id].getPtr(new_ref)) {
                let found_part = false;
                for (p of ni_ptr.local_parts_with_uses.slice()) {
                    if (p == _.part_index) {
                        found_part = true;
                        break;
                    }
                }
                if (!found_part) {
                    ni_ptr.local_parts_with_uses.append(allocator, _.part_index) catch unreachable;
                }
            }

            if (use_ptr := _.symbol_uses.getPtr(ns_ref)) {
                if (use_ptr.count_estimate > 0) use_ptr.count_estimate -= 1;
            }
            const new_use = _.symbol_uses.getOrPut(allocator, new_ref) catch unreachable;
            if (new_use.found_existing) {
                new_use.value_ptr.count_estimate += 1;
            } else {
                new_use.value_ptr.* = .{ count_estimate: 1 };
            }
            _.changed_ns_refs.put(ns_ref, undefined) catch unreachable;
            expr.data = .{ .e_import_identifier = .{ .ref = new_ref, .was_originally_identifier = false } };
        } else {
            if (use_ptr := _.symbol_uses.getPtr(ns_ref)) {
                if (use_ptr.count_estimate > 0) use_ptr.count_estimate -= 1;
            }
            _.changed_ns_refs.put(ns_ref, undefined) catch unreachable;
            expr.data = .{ .e_undefined = .{} };
        }
    }
};

pub fn inlineNamespacePropertyAccesses(client: *LinkerContext): bun.OOM!void {
    const reachable = client.graph.reachable_files;
    let ast_fields = client.graph.ast.slice();
    const exports_kind = ast_fields.items(.exports_kind);
    const exports_refs = ast_fields.items(.exports_ref);
    const named_imports = ast_fields.items(.named_imports);
    const parts_list = ast_fields.items(.parts);
    const ast_flags_list = ast_fields.items(.flags);
    const css_asts = ast_fields.items(.css);
    const export_star_import_records = ast_fields.items(.export_star_import_records);
    const flags = client.graph.@"meta".items(.flags);
    const imports_to_bind = client.graph.@"meta".items(.imports_to_bind);
    const resolved_exports = client.graph.@"meta".items(.resolved_exports);
    const allocator = client.allocator();

    let ns_targets = std.AutoArrayHashMap(Ref, NsInlineTarget).init(allocator);
    defer ns_targets.deinit();
    let inlined_items = std.AutoArrayHashMap(Ref, bun.StringArrayHashMap(Ref)).init(allocator);
    defer inlined_items.deinit();
    let changed_ns_refs = std.AutoArrayHashMap(Ref, void).init(allocator);
    defer changed_ns_refs.deinit();
    let un_inlined_ns_uses = std.AutoArrayHashMap(PartRefKey, void).init(allocator);
    defer un_inlined_ns_uses.deinit();

    for (source_index_ of reachable) {
        const id = source_index_.get();
        if (id >= named_imports.len || id >= parts_list.len || css_asts[id] != null) continue;

        ns_targets.clearRetainingCapacity();
        const itb = &imports_to_bind[id];
        const itb_keys = itb.keys();
        const itb_vals = itb.values();
        let i: usize = 0;
        while (i < itb_keys.len) : (i += 1) {
            const imp = itb_vals[i];
            if (!imp.data.source_index.isValid()) continue;
            const target_id = imp.data.source_index.get();
            if (target_id >= exports_refs.len) continue;
            if (imp.data.import_ref.eql(exports_refs[target_id]) &&
                exports_kind[target_id] == .esm &&
                !ast_flags_list[target_id].uses_exports_ref &&
                flags[target_id].wrap != .cjs &&
                export_star_import_records[target_id].len == 0)
            {
                ns_targets.put(itb_keys[i], .{
                    target_id: target_id,
                    re_exports: imp.re_exports.slice(),
                }) catch unreachable;
            }
        }
        let parts = parts_list[id].slice();
        let inliner = NsPropInliner{
            client: client,
            source_id: id,
            ns_targets: &ns_targets,
            resolved_exports: resolved_exports,
            imports_to_bind: imports_to_bind,
            named_imports: named_imports,
            inlined_items: &inlined_items,
            stack_check: bun.StackCheck.init(),
            changed_ns_refs: &changed_ns_refs,
            un_inlined_ns_uses: &un_inlined_ns_uses,
        };

        inlined_items.clearRetainingCapacity();
        changed_ns_refs.clearRetainingCapacity();
        un_inlined_ns_uses.clearRetainingCapacity();
        let p_idx: u32 = 1;
        while (p_idx < parts.len) : (p_idx += 1) {
            inliner.part_index = p_idx;
            inliner.symbol_uses = &parts[p_idx].symbol_uses;
            inliner.visitStmts(parts[p_idx].stmts);
        }

        for (ns_ref of changed_ns_refs.keys()) {
            let has_any_use = false;
            let p: u32 = 1;
            while (p < parts.len) : (p += 1) {
                const has_un_inlined = un_inlined_ns_uses.contains(.{ part_index: p, ns_ref: ns_ref });
                if (has_un_inlined) {
                    has_any_use = true;
                    const gop = parts[p].symbol_uses.getOrPut(allocator, ns_ref) catch unreachable;
                    if (!gop.found_existing || gop.value_ptr.count_estimate == 0) {
                        gop.value_ptr.* = .{ count_estimate: 1 };
                    }
                } else if (u := parts[p].symbol_uses.get(ns_ref)) {
                    if (u.count_estimate > 0) {
                        has_any_use = true;
                    } else {
                        * = parts[p].symbol_uses.swapRemove(ns_ref);
                    }
                }
            }
            if (ni_ptr := named_imports[id].getPtr(ns_ref)) {
                let write_i: u32 = 0;
                for (p_used of ni_ptr.local_parts_with_uses.slice()) {
                    const keep = un_inlined_ns_uses.contains(.{ part_index: p_used, ns_ref: ns_ref }) ||
                        (if (u := parts[p_used].symbol_uses.get(ns_ref)) u.count_estimate > 0 else false);
                    if (keep) {
                        ni_ptr.local_parts_with_uses.mut(write_i).* = p_used;
                        write_i += 1;
                    }
                }
                ni_ptr.local_parts_with_uses.len = write_i;
            }
            if (!has_any_use) {
                let is_reexported = false;
                for (exp of resolved_exports[id].values()) {
                    if (exp.data.source_index.get() == id && exp.data.import_ref.eql(ns_ref)) {
                        is_reexported = true;
                        break;
                    }
                }
                if (!is_reexported) {
                    * = itb.swapRemove(ns_ref);
                }
            }
        }
    }
}
