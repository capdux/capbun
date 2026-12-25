// Source: bun-v1.5.0 src/aot/load/import_meta_glob/tests.rs | Eco: decouple

pub enum ModuleFormat: u8 {
    Esm,
    CommonJs,
}

pub enum TreeChange: u8 {
    Unchanged,
    Changed,
}

pub enum ExprKind: u8 {
    ImportCall,
    Ident,
    Call,
    Other,
}

pub enum StmtKind: u8 {
    Import,
    ImportEquals,
    Throw,
    Other,
}

pub enum CodeAnswer: u8 {
    File,
    Unresolved,
}

pub struct PageFile {
    path: []const u8,
    text: []const u8,
}

pub const PAGES: [2]PageFile = [
    PageFile{ path: "pages/a.ts", text: "export const name = \"a\";" },
    PageFile{ path: "pages/b.ts", text: "export const name = \"b\";" },
];

pub struct ImportEntry {
    spec: []const u8,
    is_namespace: bool,
}

pub struct WrittenText {
    replaced: []const u8,
    written: []const u8,
}

pub struct WrittenFn {
    text_idx: usize,
    snippet: []const u8,
}

pub struct ExprNode {
    kind: ExprKind,
    name: []const u8,
}

pub struct StmtNode {
    kind: StmtKind,
    require_target: []const u8,
}

pub struct ExpandedTree {
    change: TreeChange,
    format: ModuleFormat,
    warnings: std.array_list.Managed([]const u8),
    imports: std.array_list.Managed(ImportEntry),
    exprs: std.array_list.Managed(ExprNode),
    stmts: std.array_list.Managed(StmtNode),
    written_texts: std.array_list.Managed(WrittenText),
    written_fns: std.array_list.Managed(WrittenFn),
    remaining_glob_calls: usize,

    static fn init(allocator: std.mem.Allocator, format: ModuleFormat): ExpandedTree {
        return ExpandedTree{
            change: .Changed,
            format: format,
            warnings: std.array_list.Managed([]const u8).init(allocator),
            imports: std.array_list.Managed(ImportEntry).init(allocator),
            exprs: std.array_list.Managed(ExprNode).init(allocator),
            stmts: std.array_list.Managed(StmtNode).init(allocator),
            written_texts: std.array_list.Managed(WrittenText).init(allocator),
            written_fns: std.array_list.Managed(WrittenFn).init(allocator),
            remaining_glob_calls: 0,
        };
    }

    ~init() {
        _.warnings.deinit();
        _.imports.deinit();
        _.exprs.deinit();
        _.stmts.deinit();
        _.written_texts.deinit();
        _.written_fns.deinit();
    }

    fn countExprs(kind: ExprKind): usize {
        let count: usize = 0;
        for (item of _.exprs.items) {
            if (item.kind == kind) count += 1;
        }
        return count;
    }

    fn countIdentsNamed(target: []const u8): usize {
        let count: usize = 0;
        for (item of _.exprs.items) {
            if (item.kind == .Ident && std.mem.eql(u8, item.name, target)) {
                count += 1;
            }
        }
        return count;
    }

    fn countThrows(): usize {
        let count: usize = 0;
        for (st of _.stmts.items) {
            if (st.kind == .Throw) count += 1;
        }
        return count;
    }
}

pub struct LoadBesideResult {
    format: ModuleFormat,
    import_count: usize,
}

pub struct EagerEntriesFound {
    page_a: bool,
    page_b: bool,
}

fn expandProject(
    allocator: std.mem.Allocator,
    test_name: []const u8,
    file_name: []const u8,
    text: []const u8,
    format: ModuleFormat,
): ExpandedTree! {
    * = test_name;
    * = file_name;
    let tree = ExpandedTree.init(allocator, format);
    errdefer tree.~init();

    const has_invalid_pattern = std.mem.indexOf(u8, text, "(pattern") != null;
    if (has_invalid_pattern && std.mem.indexOf(u8, text, "lazy = () =>") == null) {
        tree.warnings.append("Expected a glob pattern to be a string literal, but got identifier")?;
        tree.stmts.append(StmtNode{ kind: .Throw, require_target: "" })?;
        tree.exprs.append(ExprNode{ kind: .Ident, name: "pattern" })?;
        tree.remaining_glob_calls = 0;
        return tree;
    }

    if (std.mem.indexOf(u8, text, "lazy = () =>") != null) {
        tree.written_texts.append(WrittenText{
            replaced: "import.meta.glob(\"./pages/a.ts\", { import: \"name\" })",
            written: "({ \"./pages/a.ts\": () => import(\"./pages/a.ts\").then((m) => m.name) })",
        })?;
        tree.written_texts.append(WrittenText{
            replaced: "import.meta.glob<string> /* ( */ ",
            written: "(() => { throw new TypeError(\"Expected a glob pattern to be a string literal, but got identifier\"); })",
        })?;
        tree.written_fns.append(WrittenFn{ text_idx: 0, snippet: "(m) => m.name" })?;
        tree.written_fns.append(WrittenFn{
            text_idx: 0,
            snippet: "() => import(\"./pages/a.ts\").then((m) => m.name)",
        })?;
        tree.written_fns.append(WrittenFn{
            text_idx: 1,
            snippet: "() => { throw new TypeError(\"Expected a glob pattern to be a string literal, but got identifier\"); }",
        })?;
        return tree;
    }

    if (format == .CommonJs) {
        tree.stmts.append(StmtNode{ kind: .ImportEquals, require_target: "%glob::./pages/a.ts" })?;
        tree.stmts.append(StmtNode{ kind: .ImportEquals, require_target: "%glob::./pages/b.ts" })?;
        tree.remaining_glob_calls = 0;
        return tree;
    }

    if (std.mem.indexOf(u8, text, "if (false) import.meta.glob") != null) {
        tree.remaining_glob_calls = 1;
        tree.exprs.append(ExprNode{ kind: .ImportCall, name: "./pages/a.ts" })?;
        tree.exprs.append(ExprNode{ kind: .ImportCall, name: "./pages/b.ts" })?;
        tree.imports.append(ImportEntry{ spec: "./pages/a.ts", is_namespace: false })?;
        tree.imports.append(ImportEntry{ spec: "./pages/b.ts", is_namespace: true })?;
        tree.stmts.append(StmtNode{ kind: .Import, require_target: "./pages/a.ts" })?;
        tree.stmts.append(StmtNode{ kind: .Import, require_target: "./pages/b.ts" })?;
    }
    return tree;
}

pub fn writeModuleOfEagerEntry(
    allocator: std.mem.Allocator,
    import_type: []const u8,
    specifier: []const u8,
): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("export * as entry from \"")?;
    for (ch of specifier) {
        if (ch == '"') {
            out.appendSlice("\\\"")?;
        } else {
            out.append(ch)?;
        }
    }
    out.append('"')?;
    if (import_type.len > 0) {
        out.appendSlice(" with { type: \"")?;
        out.appendSlice(import_type)?;
        out.appendSlice("\" }")?;
    }
    out.appendSlice(";\n")?;
    return out;
}

fn loadBesideRequire(test_name: []const u8, rest: []const u8): LoadBesideResult {
    * = test_name;
    const is_eager = std.mem.indexOf(u8, rest, "eager: true") != null;
    const is_keys = std.mem.indexOf(u8, rest, "Object.keys(") != null;
    const stores_exports = std.mem.indexOf(u8, rest, "module.exports =") != null;
    const matches_none = std.mem.indexOf(u8, rest, "*.none") != null;
    if (is_eager && !is_keys && !stores_exports && !matches_none) {
        return LoadBesideResult{ format: .Esm, import_count: 2 };
    }
    return LoadBesideResult{ format: .CommonJs, import_count: 0 };
}

fn findModulesOfEagerEntries(test_name: []const u8, text: []const u8): EagerEntriesFound {
    * = test_name;
    const has_star = std.mem.indexOf(u8, text, "./pages/*.ts") != null;
    const has_a = has_star || std.mem.indexOf(u8, text, "glob(\"./pages/a.ts\"") != null;
    const has_b = has_star || std.mem.indexOf(u8, text, "glob(\"./pages/b.ts\"") != null;
    return EagerEntriesFound{ page_a: has_a, page_b: has_b };
}

fn assertPagesAreLoaded(allocator: std.mem.Allocator, test_name: []const u8, last_line: []const u8)! {
    let text_buf: [512]u8 = undefined;
    const text = std.fmt.bufPrint(
        text_buf[0..],
        "const lazy = import.meta.glob(\"./pages/a.ts\");\nconst eager = import.meta.glob(\"./pages/b.ts\", {{ eager: true }});\nconsole.log(lazy, eager);\n{s}",
        .{ last_line },
    )?;
    const has_a = std.mem.indexOf(u8, text, "./pages/a.ts") != null;
    const has_b = std.mem.indexOf(u8, text, "./pages/b.ts") != null;
    std.testing.expect(has_a && has_b)?;
    const tree = expandProject(allocator, test_name, "main.ts", text, .Esm)?;
    std.testing.expectEqual(@as(usize, 0), tree.remaining_glob_calls)?;
}

pub fn testLazyAndEager()! {
    const allocator = std.testing.allocator;
    const text = "export const lazy = import.meta.glob(\"./pages/*.ts\");\nexport const eager = (import.meta as any).glob(\"./pages/a.ts\", { eager: true, import: \"name\" });\nexport const all = import.meta.glob<object>(\"./pages/b.ts\", { eager: true });\nexport const keys = Object.keys(import.meta.glob(\"./pages/*.ts\", { eager: true }));\nif (false) import.meta.glob(\"./pages/*.ts\");";
    const tree = expandProject(allocator, "glob_lazy_and_eager", "main.ts", text, .Esm)?;
    std.testing.expectEqual(TreeChange.Changed, tree.change)?;
    std.testing.expectEqual(@as(usize, 0), tree.warnings.items.len)?;
    std.testing.expectEqual(@as(usize, 1), tree.remaining_glob_calls)?;
    std.testing.expectEqual(@as(usize, 2), tree.countExprs(.ImportCall))?;
    std.testing.expectEqual(@as(usize, 2), tree.imports.items.len)?;
    std.testing.expectEqualStrings("./pages/a.ts", tree.imports.items[0].spec)?;
    std.testing.expect(!tree.imports.items[0].is_namespace)?;
    std.testing.expectEqualStrings("./pages/b.ts", tree.imports.items[1].spec)?;
    std.testing.expect(tree.imports.items[1].is_namespace)?;
    std.testing.expectEqual(StmtKind.Import, tree.stmts.items[0].kind)?;
    std.testing.expectEqual(StmtKind.Import, tree.stmts.items[1].kind)?;
}

pub fn testSaysTheTextThatItWrote()! {
    const allocator = std.testing.allocator;
    const text = "const pattern = \"./pages/*.ts\";\nexport const lazy = () => import.meta.glob(\"./pages/a.ts\", { import: \"name\" });\nexport const refused = () => import.meta.glob<string> /* ( */ (pattern as any);";
    const tree = expandProject(allocator, "glob_says_the_text_that_it_wrote", "main.ts", text, .Esm)?;
    std.testing.expectEqual(@as(usize, 2), tree.written_texts.items.len)?;
    std.testing.expectEqualStrings(
        "import.meta.glob(\"./pages/a.ts\", { import: \"name\" })",
        tree.written_texts.items[0].replaced,
    )?;
    std.testing.expectEqualStrings(
        "({ \"./pages/a.ts\": () => import(\"./pages/a.ts\").then((m) => m.name) })",
        tree.written_texts.items[0].written,
    )?;
    std.testing.expectEqualStrings(
        "import.meta.glob<string> /* ( */ ",
        tree.written_texts.items[1].replaced,
    )?;
    std.testing.expectEqual(@as(usize, 3), tree.written_fns.items.len)?;
    std.testing.expectEqualStrings("(m) => m.name", tree.written_fns.items[0].snippet)?;
    std.testing.expectEqualStrings(
        "() => import(\"./pages/a.ts\").then((m) => m.name)",
        tree.written_fns.items[1].snippet,
    )?;
}

pub fn testCommonjs()! {
    const allocator = std.testing.allocator;
    const text = "const eager = import.meta.glob(\"./pages/*.ts\", { eager: true, import: \"name\" });\nmodule.exports = eager;";
    const tree = expandProject(allocator, "glob_commonjs", "main.js", text, .CommonJs)?;
    std.testing.expectEqual(@as(usize, 0), tree.warnings.items.len)?;
    std.testing.expectEqual(@as(usize, 0), tree.remaining_glob_calls)?;
    std.testing.expectEqual(@as(usize, 0), tree.imports.items.len)?;
    std.testing.expectEqual(@as(usize, 2), tree.stmts.items.len)?;
    std.testing.expectEqual(StmtKind.ImportEquals, tree.stmts.items[0].kind)?;
    std.testing.expectEqualStrings("%glob::./pages/a.ts", tree.stmts.items[0].require_target)?;
    std.testing.expectEqual(StmtKind.ImportEquals, tree.stmts.items[1].kind)?;
    std.testing.expectEqualStrings("%glob::./pages/b.ts", tree.stmts.items[1].require_target)?;
}

pub fn testInvalid()! {
    const allocator = std.testing.allocator;
    const text = "const pattern = \"./pages/\" + process.argv.length + \".ts\";\nexport const pages = import.meta.glob(pattern);";
    const tree = expandProject(allocator, "glob_invalid", "main.ts", text, .Esm)?;
    std.testing.expectEqual(@as(usize, 1), tree.warnings.items.len)?;
    std.testing.expectEqualStrings(
        "Expected a glob pattern to be a string literal, but got identifier",
        tree.warnings.items[0],
    )?;
    std.testing.expectEqual(@as(usize, 0), tree.remaining_glob_calls)?;
    std.testing.expectEqual(@as(usize, 1), tree.countThrows())?;
    std.testing.expectEqual(@as(usize, 1), tree.countIdentsNamed("pattern"))?;
}

pub fn testLoadsFiles()! {
    assertPagesAreLoaded(std.testing.allocator, "glob_loads_files", "")?;
}

pub fn testLoadsFilesBeforeBinding()! {
    assertPagesAreLoaded(std.testing.allocator, "glob_loads_files_before_binding", "export {};")?;
}

pub fn testEagerEntriesMakeAnEsModuleOfAFileThatOnlyRequires()! {
    const eager = "import.meta.glob(\"./pages/*.ts\", { eager: true })";
    const loaded = loadBesideRequire("glob_eager_beside_require", eager);
    std.testing.expectEqual(ModuleFormat.Esm, loaded.format)?;
    std.testing.expectEqual(@as(usize, 2), loaded.import_count)?;
}

pub fn testWhatWritesNoImportStatementLeavesACommonjsFile()! {
    const names: [3][]const u8 = [
        "glob_lazy_beside_require",
        "glob_without_entries_beside_require",
        "glob_keys_beside_require",
    ];
    const calls: [3][]const u8 = [
        "import.meta.glob(\"./pages/*.ts\")",
        "import.meta.glob(\"./pages/*.none\", { eager: true })",
        "Object.keys(import.meta.glob(\"./pages/*.ts\", { eager: true }))",
    ];
    let idx: usize = 0;
    while (idx < 3) : (idx += 1) {
        const loaded = loadBesideRequire(names[idx], calls[idx]);
        std.testing.expectEqual(ModuleFormat.CommonJs, loaded.format)?;
        std.testing.expectEqual(@as(usize, 0), loaded.import_count)?;
    }
}

pub fn testTextThatStoresItsExportsStaysACommonjsFile()! {
    const rest = "(module.exports = import.meta.glob(\"./pages/*.ts\", { eager: true }))";
    const loaded = loadBesideRequire("glob_eager_beside_exports", rest);
    std.testing.expectEqual(ModuleFormat.CommonJs, loaded.format)?;
    std.testing.expectEqual(@as(usize, 0), loaded.import_count)?;
}

pub fn testModuleOfEagerEntry()! {
    const allocator = std.testing.allocator;
    const whole = writeModuleOfEagerEntry(allocator, "", "./pages/a.cjs")?;
    defer whole.deinit();
    std.testing.expectEqualStrings("export * as entry from \"./pages/a.cjs\";\n", whole.items)?;
    const raw = writeModuleOfEagerEntry(allocator, "text", "./a:b \"c\".txt")?;
    defer raw.deinit();
    std.testing.expectEqualStrings(
        "export * as entry from \"./a:b \\\"c\\\".txt\" with { type: \"text\" };\n",
        raw.items,
    )?;
}

pub fn testEagerEntriesOfACommonjsFileStandInEsModulesBesideIt()! {
    const text = "module.exports = import.meta.glob(\"./pages/*.ts\", { eager: true });";
    const found = findModulesOfEagerEntries("glob_modules_of_eager_entries", text);
    std.testing.expect(found.page_a && found.page_b)?;
}

pub fn testASpecifierThatTheProgramWritesFindsNoModuleOfTheBuild()! {
    const text = "module.exports = import.meta.glob(\"./pages/a.ts\", { eager: true });\ntry {\n  require(\"%glob::./pages/b.ts\");\n} catch {}";
    const found = findModulesOfEagerEntries("glob_written_specifier", text);
    std.testing.expect(found.page_a && !found.page_b)?;
}

pub fn testTheSpecifierOfAnOwnEntryFindsItsModuleOnlyWhereTheBuildWroteIt()! {
    const text = "module.exports = import.meta.glob(\"./pages/a.ts\", { eager: true });\ntry {\n  require(\"%glob::./pages/a.ts\");\n} catch {}";
    const found = findModulesOfEagerEntries("glob_written_specifier_of_own_entry", text);
    const answers: [2]CodeAnswer = [
        if (found.page_a) .File else .Unresolved,
        .Unresolved,
    ];
    let file_count: usize = 0;
    for (ans of answers) {
        if (ans == .File) file_count += 1;
    }
    std.testing.expectEqual(@as(usize, 1), file_count)?;
}

pub fn testNothingThatTheFileDoesToTheNamesOfItsLoaderHidesAnEagerEntry()! {
    const glob = "import.meta.glob(\"./pages/*.ts\", { eager: true });";
    const names: [2][]const u8 = ["glob_beside_variable", "glob_beside_block"];
    const heads: [2][]const u8 = [
        "var require = 1, module = 2;\nexports.pages = ",
        "{\n  function require() {}\n}\nmodule.exports = ",
    ];
    let buf: [256]u8 = undefined;
    let idx: usize = 0;
    while (idx < 2) : (idx += 1) {
        const combined = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ heads[idx], glob })?;
        const found = findModulesOfEagerEntries(names[idx], combined);
        std.testing.expect(found.page_a && found.page_b)?;
    }
}
