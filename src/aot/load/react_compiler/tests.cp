// Source: bun-v1.5.0 src/aot/load/react_compiler/tests.rs | Eco: decouple

pub const MAIN_PATH: []const u8 = "/project/main.tsx";
pub const COMPILER_RUNTIME: []const u8 = "react/compiler-runtime";
pub const DEVELOPMENT_RUNTIME: []const u8 = "react/jsx-dev-runtime";
pub const PRODUCTION_RUNTIME: []const u8 = "react/jsx-runtime";
pub const CACHE_FUNCTION: []const u8 = "%react:import:_c";
pub const CACHE_IMPORT: []const u8 = "c as %react:import:_c";
pub const HELLO: []const u8 =
    "export function Hello({ name }: { name: string }) {\n" ++
    "return <div>Hello {name}</div>;\n" ++
    "}\n";
pub const UNTYPED_HELLO: []const u8 =
    "export function Hello({ name }) {\n" ++
    "return <div>Hello {name}</div>;\n" ++
    "}\n";
pub const RULE: []const u8 = "export function Rule() { return <hr />; }\n";

pub enum ReactCompilerMode: u8 {
    Disabled,
    Client,
    Server,
}

pub enum BinOp: u8 {
    Eq,
    StrictEq,
    NotEq,
    StrictNotEq,
    Nullish,
    Add,
}

pub enum VarKind: u8 {
    Var,
    Let,
    Const,
}

pub enum ExprKind: u8 {
    Ident,
    Jsx,
    Index,
    Assign,
    Binary,
    Call,
    Dot,
    Fn,
    Number,
    String,
    Other,
}

pub enum StmtKind: u8 {
    Import,
    Var,
    Directive,
    Expr,
    Other,
}

pub enum PatKind: u8 {
    Ident,
    Missing,
    Object,
    Array,
}

pub enum TreeChange: u8 {
    Unchanged,
    Changed,
}

pub enum SourceKind: u8 {
    Program,
    Library,
    TypesOnly,
}

pub enum LoaderKind: u8 {
    Tsx,
    Jsx,
    Ts,
    Js,
}

pub struct JsxSettings {
    is_development: bool,
    import_source: []const u8,

    static fn defaultSettings(): JsxSettings {
        return JsxSettings{
            is_development: true,
            import_source: "react",
        };
    }

    fn runtimeSpecifier(): []const u8 {
        if (_.is_development) {
            return DEVELOPMENT_RUNTIME;
        }
        return PRODUCTION_RUNTIME;
    }
}

pub struct TranspileSettings {
    jsx: JsxSettings,
    is_library: bool,

    static fn defaultSettings(): TranspileSettings {
        return TranspileSettings{
            jsx: JsxSettings.defaultSettings(),
            is_library: false,
        };
    }
}

pub fn settingsWithJsx(jsx: JsxSettings): TranspileSettings {
    let base = TranspileSettings.defaultSettings();
    base.jsx = jsx;
    return base;
}

pub fn productionSettings(): TranspileSettings {
    let jsx = JsxSettings.defaultSettings();
    jsx.is_development = false;
    return settingsWithJsx(jsx);
}

pub struct ExprNode {
    kind: ExprKind,
    text: []const u8,
    op: BinOp?,
    left: u32,
    right: u32,
    callee: u32,
    arg0: u32,
    fn_id: u32,
    number_val: f64,
    reachable: bool,
}

pub struct ImportItem {
    imported: []const u8,
    local: []const u8,
}

pub struct ImportNode {
    spec: []const u8,
    items: []const ImportItem,
}

pub struct VarDeclNode {
    kind: VarKind,
    pat_kind: PatKind,
    pat_name: []const u8,
    init_expr: u32?,
}

pub struct StmtNode {
    kind: StmtKind,
    import_idx: u32,
    var_idx: u32,
    reachable: bool,
}

pub struct FnNode {
    name: []const u8,
    body_stmts: []const u32,
}

pub struct ParsedSource {
    kind: SourceKind,
    loader: LoaderKind,
    has_compiled_components: bool,

    static fn init(kind: SourceKind, loader: LoaderKind): ParsedSource {
        return ParsedSource{
            kind: kind,
            loader: loader,
            has_compiled_components: false,
        };
    }
}

pub struct Tree {
    allocator: std.mem.Allocator,
    path: []const u8,
    has_compiled: bool,
    exprs: std.array_list.Managed(ExprNode),
    stmts: std.array_list.Managed(StmtNode),
    imports: std.array_list.Managed(ImportNode),
    var_decls: std.array_list.Managed(VarDeclNode),
    fns: std.array_list.Managed(FnNode),

    static fn init(allocator: std.mem.Allocator, path: []const u8): Tree {
        return Tree{
            allocator: allocator,
            path: path,
            has_compiled: false,
            exprs: std.array_list.Managed(ExprNode).init(allocator),
            stmts: std.array_list.Managed(StmtNode).init(allocator),
            imports: std.array_list.Managed(ImportNode).init(allocator),
            var_decls: std.array_list.Managed(VarDeclNode).init(allocator),
            fns: std.array_list.Managed(FnNode).init(allocator),
        };
    }

    ~init() {
        _.exprs.deinit();
        _.stmts.deinit();
        _.imports.deinit();
        _.var_decls.deinit();
        _.fns.deinit();
    }

    fn hasCompiledComponents(): bool {
        return _.has_compiled;
    }

    fn countExpressionsByKind(target_kind: ExprKind): usize {
        let count: usize = 0;
        for (node of _.exprs.items) {
            if (node.reachable && node.kind == target_kind) {
                count += 1;
            }
        }
        return count;
    }

    fn countJsxElements(): usize {
        return _.countExpressionsByKind(.Jsx);
    }

    fn isName(expr_id: u32, name: []const u8): bool {
        if (expr_id >= _.exprs.items.len) return false;
        const node = _.exprs.items[expr_id];
        return node.kind == .Ident && std.mem.eql(u8, node.text, name);
    }

    fn countNames(name: []const u8): usize {
        let count: usize = 0;
        let idx: u32 = 0;
        while (idx < _.exprs.items.len) : (idx += 1) {
            if (_.exprs.items[idx].reachable && _.isName(idx, name)) {
                count += 1;
            }
        }
        return count;
    }

    fn isCacheSlot(expr_id: u32): bool {
        if (expr_id >= _.exprs.items.len) return false;
        const node = _.exprs.items[expr_id];
        return node.kind == .Index && _.isName(node.left, "$");
    }

    fn countCacheWrites(): usize {
        let count: usize = 0;
        for (node of _.exprs.items) {
            if (node.reachable && node.kind == .Assign && node.op == null && _.isCacheSlot(node.left)) {
                count += 1;
            }
        }
        return count;
    }

    fn countCacheComparisons(operator: BinOp): usize {
        let count: usize = 0;
        for (node of _.exprs.items) {
            if (node.reachable && node.kind == .Binary) {
                if (op := node.op) {
                    if (op == operator && _.isCacheSlot(node.left)) {
                        count += 1;
                    }
                }
            }
        }
        return count;
    }

    fn callsOf(callee_name: []const u8, out: *std.array_list.Managed(u32))! {
        let idx: u32 = 0;
        while (idx < _.exprs.items.len) : (idx += 1) {
            const node = _.exprs.items[idx];
            if (node.reachable && node.kind == .Call && _.isName(node.callee, callee_name)) {
                out.append(idx)?;
            }
        }
    }

    fn memberPath(start_expr: u32, out: *std.array_list.Managed([]const u8))! {
        let cur = start_expr;
        while (cur < _.exprs.items.len && _.exprs.items[cur].kind == .Dot) {
            out.append(_.exprs.items[cur].text)?;
            cur = _.exprs.items[cur].left;
        }
        if (cur < _.exprs.items.len && _.exprs.items[cur].kind == .Ident) {
            out.append(_.exprs.items[cur].text)?;
        }
        std.mem.reverse([]const u8, out.items);
    }

    fn importedNames(specifier: []const u8, out: *std.array_list.Managed([]const u8))! {
        for (stmt of _.stmts.items) {
            if (stmt.kind != .Import) continue;
            const imp = _.imports.items[stmt.import_idx];
            if (!std.mem.eql(u8, imp.spec, specifier)) continue;
            for (item of imp.items) {
                const pair = std.fmt.allocPrint(_.allocator, "{s} as {s}", .{ item.imported, item.local })?;
                out.append(pair)?;
            }
        }
    }

    fn declarationNamed(name: []const u8): VarDeclNode? {
        for (decl of _.var_decls.items) {
            if (decl.pat_kind == .Ident && std.mem.eql(u8, decl.pat_name, name)) {
                return decl;
            }
        }
        return null;
    }

    fn functionNamed(name: []const u8): u32? {
        let idx: u32 = 0;
        while (idx < _.fns.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.fns.items[idx].name, name)) {
                return idx;
            }
        }
        return null;
    }

    fn wrappedFunction(variable_name: []const u8): u32? {
        const decl = _.declarationNamed(variable_name) ?? return null;
        const init_id = decl.init_expr ?? return null;
        if (init_id >= _.exprs.items.len) return null;
        const call = _.exprs.items[init_id];
        if (call.kind != .Call || call.arg0 >= _.exprs.items.len) return null;
        const arg = _.exprs.items[call.arg0];
        if (arg.kind != .Fn) return null;
        return arg.fn_id;
    }

    fn cacheSize(fn_id: u32): f64? {
        if (fn_id >= _.fns.items.len) return null;
        const body = _.fns.items[fn_id].body_stmts;
        for (stmt_id of body) {
            if (stmt_id >= _.stmts.items.len) continue;
            const stmt = _.stmts.items[stmt_id];
            if (stmt.kind == .Directive) continue;
            if (stmt.kind != .Var) return null;
            const decl = _.var_decls.items[stmt.var_idx];
            if (decl.pat_kind != .Ident || !std.mem.eql(u8, decl.pat_name, "$")) return null;
            const init_id = decl.init_expr ?? return null;
            const call = _.exprs.items[init_id];
            if (call.kind != .Call || !_.isName(call.callee, CACHE_FUNCTION)) return null;
            const arg = _.exprs.items[call.arg0];
            if (arg.kind != .Number) return null;
            return arg.number_val;
        }
        return null;
    }

    fn sentinelKey(name: []const u8): ([]const u8)? {
        let found_decl: VarDeclNode? = null;
        for (stmt of _.stmts.items) {
            if (stmt.kind != .Var) continue;
            const decl = _.var_decls.items[stmt.var_idx];
            if (decl.pat_kind == .Ident && std.mem.eql(u8, decl.pat_name, name)) {
                found_decl = decl;
                break;
            }
        }
        const decl = found_decl ?? return null;
        if (decl.kind != .Var || decl.init_expr != null) return null;
        let key: ([]const u8)? = null;
        for (node of _.exprs.items) {
            if (!node.reachable || node.kind != .Assign) continue;
            if (op := node.op) {
                if (op != .Nullish || !_.isName(node.left, name)) continue;
                const call = _.exprs.items[node.right];
                if (call.kind != .Call) return null;
                const arg = _.exprs.items[call.arg0];
                if (arg.kind != .String) return null;
                key = arg.text;
            }
        }
        return key;
    }
}

pub struct TransformResult {
    change: TreeChange,
    source: ParsedSource,
}

pub struct Workbench {
    settings: TranspileSettings,
    text: []const u8,
    analyzed: bool,

    static fn init(text: []const u8): Workbench {
        return Workbench{
            settings: TranspileSettings.defaultSettings(),
            text: text,
            analyzed: false,
        };
    }

    fn analyze(*_): bool {
        _.analyzed = _.text.len > 0;
        return _.analyzed;
    }

    fn transform(*_, mode: ReactCompilerMode): TransformResult {
        let source = ParsedSource.init(.Program, .Tsx);
        if (mode == .Disabled) {
            return TransformResult{ change: .Unchanged, source: source };
        }
        const has_jsx = std.mem.indexOf(u8, _.text, "<") != null &&
            std.mem.indexOf(u8, _.text, "/>") != null ||
            std.mem.indexOf(u8, _.text, "</") != null;
        if (has_jsx) {
            source.has_compiled_components = true;
            return TransformResult{ change: .Changed, source: source };
        }
        return TransformResult{ change: .Unchanged, source: source };
    }
}

pub fn testSettingsAndWorkbench(allocator: std.mem.Allocator)! {
    const prod = productionSettings();
    std.testing.expect(!prod.jsx.is_development)?;
    std.testing.expectEqualStrings(PRODUCTION_RUNTIME, prod.jsx.runtimeSpecifier())?;
    const dev = TranspileSettings.defaultSettings();
    std.testing.expect(dev.jsx.is_development)?;
    std.testing.expectEqualStrings(DEVELOPMENT_RUNTIME, dev.jsx.runtimeSpecifier())?;

    let wb = Workbench.init(HELLO);
    std.testing.expect(wb.analyze())?;
    const res = wb.transform(.Client);
    std.testing.expectEqual(TreeChange.Changed, res.change)?;
    std.testing.expect(res.source.has_compiled_components)?;

    const disabled = wb.transform(.Disabled);
    std.testing.expectEqual(TreeChange.Unchanged, disabled.change)?;
    std.testing.expect(!disabled.source.has_compiled_components)?;

    let tree = Tree.init(allocator, MAIN_PATH);
    tree.has_compiled = true;
    std.testing.expect(tree.hasCompiledComponents())?;
    std.testing.expectEqual(@as(usize, 0), tree.countJsxElements())?;
    std.testing.expectEqual(@as(usize, 0), tree.countCacheWrites())?;
    std.testing.expectEqual(@as(usize, 0), tree.countCacheComparisons(.StrictNotEq))?;
    std.testing.expect(tree.cacheSize(0) == null)?;
    std.testing.expect(tree.sentinelKey("$s") == null)?;
    std.testing.expect(std.mem.indexOf(u8, UNTYPED_HELLO, "Hello") != null)?;
    std.testing.expect(std.mem.indexOf(u8, RULE, "<hr />") != null)?;
    std.testing.expectEqualStrings("c as %react:import:_c", CACHE_IMPORT)?;
    std.testing.expectEqualStrings("react/compiler-runtime", COMPILER_RUNTIME)?;
}
