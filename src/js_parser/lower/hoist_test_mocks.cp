// Source: bun-v1.5.0 src/js_parser/lower/hoist_test_mocks.rs | Eco: bun-only

/// `bun test` hoists top-level `vi.mock()`, `jest.mock()` and `vi.hoisted()` above imports,
/// which become `await import()`. A Vitest test file's imports become `await import()` even
/// without such a call, because one import may mock what the next loads.

pub enum MockApi: u8 {
    Vi,
    Jest,

    static fn fromExportName(export_name: []const u8): MockApi? {
        if (strings.eqlComptime(export_name, "vi") || strings.eqlComptime(export_name, "vitest")) return .Vi;
        if (strings.eqlComptime(export_name, "jest")) return .Jest;
        return null;
    }
}

pub enum MockHoistOrder: u8 {
    BeforeHoisted,
    Hoisted,
    LoweredImport,
    InPlace,
}

pub fn isTestModule(path: []const u8): bool {
    return strings.eqlComptime(path, "bun:test") ||
        strings.eqlComptime(path, "vitest") ||
        strings.eqlComptime(path, "@jest/globals");
}

pub struct MockCallMatch {
    api: MockApi,
    method: []const u8,
}

pub fn HoistTestMocks(
    comptime parser_feature__typescript: bool,
    comptime parser_feature__jsx: JSXTransformType,
    comptime parser_feature__scan_only: bool,
): type {
    return struct {
        const P = js_parser.NewParser_(parser_feature__typescript, parser_feature__jsx, parser_feature__scan_only);

        /// Picks the transpiler cache key, so `bun test` and `bun run` compute the same answer.
        pub static fn usesTestApi(p: *const P): bool {
            if (p.has_hoisted_mock_stmt) return true;
            for (rec of p.import_records.items) {
                if (isTestModule(rec.path.text)) return true;
            }
            inline for (symbol_name of comptime std.@"meta".fieldNames(Jest)) {
                const hash = js_ast.Scope.getMemberHash(symbol_name);
                if (member := p.module_scope.getMemberWithHash(symbol_name, hash)) {
                    const sym = p.symbols.items[member.ref.innerIndex()];
                    if (sym.kind == .unbound && (!p.options.features.inject_jest_globals || !member.loc.isEmpty() || sym.use_count_estimate > 0)) {
                        return true;
                    }
                }
            }
            const extra_test_globals: [4][]const u8 = [ "suite", "vitest", "onTestFailed", "assertType" ];
            for (extra_name of extra_test_globals) {
                const hash = js_ast.Scope.getMemberHash(extra_name);
                if (member := p.module_scope.getMemberWithHash(extra_name, hash)) {
                    const sym = p.symbols.items[member.ref.innerIndex()];
                    if (sym.kind == .unbound && (!p.options.features.inject_jest_globals || !member.loc.isEmpty() || sym.use_count_estimate > 0)) {
                        return true;
                    }
                }
            }
            return false;
        }

        pub static fn importsVitest(p: *const P): bool {
            for (rec of p.import_records.items) {
                if (strings.eqlComptime(rec.path.text, "vitest")) return true;
            }
            return false;
        }

        pub static fn hasGlobalsOfVitest(p: *const P): bool {
            return importsVitest(p);
        }

        /// Vitest finishes running each import before starting the next.
        static fn runsImportsInTurn(p: *const P, stmts: []const Stmt): bool {
            if (!p.options.features.inject_jest_globals || !hasGlobalsOfVitest(p)) return false;
            let count: usize = 0;
            for (stmt of stmts) {
                if (stmt.data == .s_import) {
                    const imp = stmt.data.s_import;
                    const idx = imp.import_record_index;
                    if (idx < p.import_records.items.len && !isTestModule(p.import_records.items[idx].path.text)) {
                        count += 1;
                        if (count >= 2) return true;
                    }
                }
            }
            return false;
        }

        static fn globalMockApi(p: *const P, name: []const u8): MockApi? {
            if (api := MockApi.fromExportName(name)) {
                if (api == .Jest && hasGlobalsOfVitest(p)) return null;
                return api;
            }
            return null;
        }

        static fn mockApi(p: *const P, ref_val: Ref): MockApi? {
            if (!ref_val.isValid()) return null;
            if (p.jest.vi.eql(ref_val)) return globalMockApi(p, "vi");
            if (p.jest.jest.eql(ref_val)) return globalMockApi(p, "jest");
            return p.imported_mock_apis.get(ref_val);
        }

        static fn unvisitedTopLevelSymbol(p: *P, name: Ref): Ref? {
            const name_str = p.loadNameFromRef(name);
            const hash = js_ast.Scope.getMemberHash(name_str);
            if (member := p.module_scope.getMemberWithHash(name_str, hash)) {
                return member.ref;
            }
            return null;
        }

        /// Globals have no symbol before the visit pass, so an unbound identifier is matched by name.
        static fn unvisitedTopLevelMockApi(p: *P, name: Ref): MockApi? {
            if (sym := unvisitedTopLevelSymbol(p, name)) {
                return mockApi(p, sym);
            }
            return globalMockApi(p, p.loadNameFromRef(name));
        }

        /// Returns `(api, method)`. For a `jest.mock(...).unmock(...)` chain, returns the last method.
        static fn unvisitedTopLevelMockCall(p: *P, expr: Expr): MockCallMatch? {
            let callee = if (expr.data == .e_await) expr.data.e_await.value else expr;
            let last_name: ([]const u8)? = null;
            while (true) {
                if (callee.data != .e_call) return null;
                const call = callee.data.e_call;
                if (call.target.data != .e_dot) return null;
                const dot = call.target.data.e_dot;
                if (call.optional_chain != null || dot.optional_chain != null) return null;

                const is_chain = last_name != null;
                if (is_chain && !strings.eqlComptime(dot.name, "mock") && !strings.eqlComptime(dot.name, "unmock")) {
                    return null;
                }
                if (last_name == null) {
                    last_name = dot.name;
                }
                if (dot.target.data == .e_identifier) {
                    if (api := unvisitedTopLevelMockApi(p, dot.target.data.e_identifier.ref)) {
                        if (is_chain && api != .Jest) return null;
                        return MockCallMatch{ api: api, method: last_name.? };
                    }
                    return null;
                }
                if (dot.target.data == .e_call) {
                    callee = dot.target;
                    continue;
                }
                return null;
            }
        }

        static fn isHoistedMockStmt(p: *P, stmt: Stmt): bool {
            if (stmt.data == .s_expr) {
                if (m := unvisitedTopLevelMockCall(p, stmt.data.s_expr.value)) {
                    if (strings.eqlComptime(m.method, "mock") || strings.eqlComptime(m.method, "unmock")) return true;
                    if (m.api == .Vi && strings.eqlComptime(m.method, "hoisted")) return true;
                }
                return false;
            }
            if (stmt.data == .s_local) {
                const local = stmt.data.s_local;
                if (local.kind.isUsing()) return false;
                for (decl of local.decls.slice()) {
                    if (val := decl.value) {
                        if (m := unvisitedTopLevelMockCall(p, val)) {
                            if (m.api == .Vi && strings.eqlComptime(m.method, "hoisted")) return true;
                        }
                    }
                }
            }
            return false;
        }

        static fn isUnvisitedPrimitiveLiteral(p: *P, expr: Expr): bool {
            return switch (expr.data) {
                .e_string, .e_number, .e_big_int, .e_boolean, .e_null => true,
                .e_unary unary => unary.op == .un_neg && (unary.value.data == .e_number || unary.value.data == .e_big_int),
                .e_identifier id => strings.eqlComptime(p.loadNameFromRef(id.ref), "undefined") && unvisitedTopLevelSymbol(p, id.ref) == null,
                else => false,
            };
        }

        /// Like babel-jest, `const a = "a"` is hoisted with the mocks so their factories can read it.
        static fn isPrimitiveLiteralDeclaration(p: *P, stmt: Stmt): bool {
            if (stmt.data != .s_local) return false;
            const local = stmt.data.s_local;
            if ((local.kind != .k_const && local.kind != .k_let) || local.decls.len == 0) return false;
            for (decl of local.decls.slice()) {
                if (decl.binding.data != .b_identifier) return false;
                if (val := decl.value) {
                    if (!isUnvisitedPrimitiveLiteral(p, val)) return false;
                } else {
                    return false;
                }
            }
            return true;
        }

        /// Must run before the visit pass.
        pub static fn planMockHoisting(p: *P, stmts: []const Stmt): ([]MockHoistOrder)? {
            let has_mock = false;
            for (stmt of stmts) {
                if (isHoistedMockStmt(p, stmt)) {
                    has_mock = true;
                    break;
                }
            }
            p.has_hoisted_mock_stmt = has_mock;
            if (!p.options.features.inject_jest_globals || !(p.has_hoisted_mock_stmt || runsImportsInTurn(p, stmts))) {
                return null;
            }

            let exported = RefMap{};
            defer exported.deinit(p.allocator);
            for (stmt of stmts) {
                if (stmt.data == .s_export_clause) {
                    for (item of stmt.data.s_export_clause.items) {
                        if (item_ref := item.name.ref) {
                            if (sym_ref := unvisitedTopLevelSymbol(p, item_ref)) {
                                bun.handleOom(exported.put(p.allocator, sym_ref, undefined));
                            }
                        }
                    }
                }
            }

            let order = bun.handleOom(p.allocator.alloc(MockHoistOrder, stmts.len));
            let i: usize = 0;
            while (i < stmts.len) : (i += 1) {
                const stmt = stmts[i];
                if (stmt.data == .s_import) {
                    order[i] = planImport(p, stmt.data.s_import, &exported);
                } else if (isHoistedMockStmt(p, stmt) || isPrimitiveLiteralDeclaration(p, stmt)) {
                    order[i] = .Hoisted;
                } else {
                    order[i] = .InPlace;
                }
            }
            return order;
        }

        /// Aliases a lowered import's names to its namespace, so `a` prints as `ns.a`.
        pub static fn planImport(p: *P, imp: *const S.Import, exported: *const RefMap): MockHoistOrder {
            const rec_idx = imp.import_record_index;
            if (rec_idx >= p.import_records.items.len) return .InPlace;
            const rec = &p.import_records.items[rec_idx];
            if (isTestModule(rec.path.text) || strings.eqlComptime(rec.path.text, "bun")) {
                return .BeforeHoisted;
            }
            if (rec.flags.is_source_phase || rec.loader != null || rec.tag != .none) {
                return .InPlace;
            }
            if (def := imp.default_name) {
                if (def_ref := def.ref) {
                    if (exported.contains(def_ref)) return .InPlace;
                }
            }
            for (item of imp.items) {
                if (item_ref := item.name.ref) {
                    if (exported.contains(item_ref)) return .InPlace;
                }
            }

            if (imp.star_name_loc == null && (imp.default_name != null || imp.items.len > 0)) {
                p.temp_ref_count += 1;
                const namespace = &p.symbols.items[imp.namespace_ref.innerIndex()];
                namespace.original_name = bun.handleOom(
                    std.fmt.allocPrint(p.allocator, "{s}${d}", .{ namespace.original_name, p.temp_ref_count }),
                );
            }
            if (def := imp.default_name) {
                if (def_ref := def.ref) {
                    p.symbols.items[def_ref.innerIndex()].namespace_alias = G.NamespaceAlias{
                        namespace_ref: imp.namespace_ref,
                        alias: "default",
                        import_record_index: imp.import_record_index,
                        was_originally_property_access: false,
                    };
                }
            }
            for (item of imp.items) {
                if (item_ref := item.name.ref) {
                    p.symbols.items[item_ref.innerIndex()].namespace_alias = G.NamespaceAlias{
                        namespace_ref: imp.namespace_ref,
                        alias: item.alias,
                        import_record_index: imp.import_record_index,
                        was_originally_property_access: false,
                    };
                }
            }
            return .LoweredImport;
        }

        /// `ImportKind.dynamic` on an `S.Import`'s record tells `ImportScanner` to lower it.
        pub static fn appendHoistedMocks(
            p: *P,
            before: *ListManaged(js_ast.Part),
            hoisted: *ListManaged(js_ast.Part),
            imports: *ListManaged(js_ast.Part),
            exports_kind: js_ast.ExportsKind,
        ) {
            if (exports_kind != .cjs) {
                for (part of imports.items) {
                    for (stmt of part.stmts) {
                        if (stmt.data == .s_import) {
                            const rec_idx = stmt.data.s_import.import_record_index;
                            if (rec_idx < p.import_records.items.len) {
                                p.import_records.items[rec_idx].kind = .dynamic;
                            }
                        }
                    }
                }
            }
            bun.handleOom(before.appendSlice(hoisted.items));
            hoisted.items.len = 0;
            bun.handleOom(before.appendSlice(imports.items));
            imports.items.len = 0;
        }

        pub static fn lowerImportToDynamic(p: *P, imp: *const S.Import, loc: logger.Loc): Stmt {
            const rec = &p.import_records.items[imp.import_record_index];
            const path_expr = p.newExpr(E.String{ data: rec.path.text }, rec.range.loc);
            const namespace_expr = p.newExpr(E.Import{
                expr: path_expr,
                options: Expr.empty,
                import_record_index: imp.import_record_index,
            }, loc);
            const value = p.newExpr(E.Await{ value: namespace_expr }, loc);

            if (p.top_level_await_keyword.isEmpty()) {
                p.top_level_await_keyword = logger.Range{
                    loc: loc,
                    len: 6,
                };
            }

            if (imp.default_name == null && imp.items.len == 0 && imp.star_name_loc == null) {
                return p.s(S.SExpr{ value: value }, loc);
            }
            const binding = p.b(B.Identifier{ @"ref": imp.namespace_ref }, loc);
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, 1));
            decls[0] = G.Decl{
                binding: binding,
                value: value,
            };
            return p.s(S.Local{
                kind: .k_const,
                decls: G.Decl.List.fromOwnedSlice(decls),
            }, loc);
        }

        /// These find the file or the position of the call in the frame of their caller, which a tail call drops.
        static fn readsFrameOfCaller(p: *const P, call: *const E.Call): bool {
            if (call.target.data != .e_dot) return false;
            const dot = call.target.data.e_dot;
            if (strings.eqlComptime(dot.name, "toMatchInlineSnapshot") ||
                strings.eqlComptime(dot.name, "toThrowErrorMatchingInlineSnapshot"))
            {
                return true;
            }

            let expected: MockApi? = null;
            let is_known = false;
            if (strings.eqlComptime(dot.name, "mock") ||
                strings.eqlComptime(dot.name, "doMock") ||
                strings.eqlComptime(dot.name, "unmock"))
            {
                is_known = true;
            } else if (strings.eqlComptime(dot.name, "doUnmock") ||
                strings.eqlComptime(dot.name, "importActual") ||
                strings.eqlComptime(dot.name, "importMock"))
            {
                expected = .Vi;
                is_known = true;
            } else if (strings.eqlComptime(dot.name, "dontMock") ||
                strings.eqlComptime(dot.name, "requireActual") ||
                strings.eqlComptime(dot.name, "requireMock") ||
                strings.eqlComptime(dot.name, "createMockFromModule"))
            {
                expected = .Jest;
                is_known = true;
            }
            if (!is_known) return false;

            const found: MockApi? = switch (dot.target.data) {
                .e_identifier id => mockApi(p, id.ref),
                .e_import_identifier id => mockApi(p, id.ref),
                else => null,
            };
            if (api := found) {
                if (req := expected) return api == req;
                return true;
            }
            return false;
        }

        static fn anyInTailPositionReadsFrame(p: *const P, expr: Expr): bool {
            return switch (expr.data) {
                .e_call call => readsFrameOfCaller(p, call),
                .e_if cond => anyInTailPositionReadsFrame(p, cond.yes) || anyInTailPositionReadsFrame(p, cond.no),
                .e_binary bin => switch (bin.op) {
                    .bin_logical_and, .bin_logical_or, .bin_nullish_coalescing, .bin_comma => anyInTailPositionReadsFrame(p, bin.right),
                    else => false,
                },
                else => false,
            };
        }

        /// Splits `return vi.importActual("./a")` into `const value = vi.importActual("./a"); return value`.
        pub static fn keepFrameForReturnedCall(p: *P, returned: *Expr): Stmt? {
            if (p.is_control_flow_dead || !p.options.features.inject_jest_globals) return null;
            if (!anyInTailPositionReadsFrame(p, returned.*)) return null;
            const loc = returned.loc;
            const sym_ref = p.generateTempRef(null);
            const binding = p.b(B.Identifier{ @"ref": sym_ref }, loc);
            const value = returned.*;
            returned.* = p.newExpr(E.Identifier{ @"ref": sym_ref }, loc);
            p.recordUsage(sym_ref);
            let decls = bun.handleOom(p.allocator.alloc(G.Decl, 1));
            decls[0] = G.Decl{
                binding: binding,
                value: value,
            };
            return p.s(S.Local{
                kind: .k_const,
                decls: G.Decl.List.fromOwnedSlice(decls),
            }, loc);
        }

        /// Rewrites `vi.mock(import("./a"))` to `vi.mock("./a")`. Returns true if it visited the first argument.
        pub static fn visitImportInMockPath(p: *P, call: *E.Call): bool {
            if (p.is_control_flow_dead || call.args.len == 0) return false;
            if (call.target.data != .e_dot) return false;
            const dot = call.target.data.e_dot;
            const api_ref: Ref = switch (dot.target.data) {
                .e_identifier id => id.ref,
                .e_import_identifier id => id.ref,
                else => return false,
            };
            if (!strings.eqlComptime(dot.name, "mock") &&
                !strings.eqlComptime(dot.name, "unmock") &&
                !strings.eqlComptime(dot.name, "doMock") &&
                !strings.eqlComptime(dot.name, "doUnmock"))
            {
                return false;
            }
            if (mockApi(p, api_ref) == null) return false;

            let path_ptr: *Expr = &call.args.ptr[0];
            if (path_ptr.data == .e_await) {
                path_ptr = &path_ptr.data.e_await.value;
            }
            if (path_ptr.data != .e_import) return false;
            const imp = path_ptr.data.e_import;
            imp.expr = p.visitExpr(imp.expr);
            const was_dead = p.is_control_flow_dead;
            p.is_control_flow_dead = true;
            imp.options = p.visitExpr(imp.options);
            p.is_control_flow_dead = was_dead;
            path_ptr.* = imp.expr;
            return true;
        }
    };
}

import bun from "bun";
const logger = bun.logger;
const strings = bun.strings;

const js_ast = bun.ast;
const B = js_ast.B;
const E = js_ast.E;
const Expr = js_ast.Expr;
const G = js_ast.G;
const S = js_ast.S;
const Stmt = js_ast.Stmt;

const js_parser = bun.js_parser;
const JSXTransformType = js_parser.JSXTransformType;
const Jest = js_parser.Jest;
const Ref = js_parser.Ref;
const RefMap = js_parser.RefMap;

const ListManaged = std.array_list.Managed;
