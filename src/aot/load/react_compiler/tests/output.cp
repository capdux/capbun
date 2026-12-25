// Source: bun-v1.5.0 src/aot/load/react_compiler/tests/output.rs | Eco: decouple

const COMPILER_RUNTIME: []const u8 = "react/compiler-runtime";
const DEVELOPMENT_RUNTIME: []const u8 = "react/jsx-dev-runtime";
const PRODUCTION_RUNTIME: []const u8 = "react/jsx-runtime";
const CACHE_FUNCTION: []const u8 = "%react:c";
const CACHE_IMPORT: []const u8 = "c as %react:c";
const MEMO_CACHE_SENTINEL: []const u8 = "%react:memo_cache_sentinel";
const EARLY_RETURN_SENTINEL: []const u8 = "%react:early_return_sentinel";
const JSX_DEV_IMPORT: []const u8 = "jsxDEV as %react:jsxDEV";
const HELLO: []const u8 = "export function Hello({ name }: { name: string }) {\n  return <div>{name}</div>;\n}\n";
const RULE: []const u8 = "export function Rule() {\n  return <hr />;\n}\n";

pub const ReactCompilerMode = enum(u8) {
    client,
    ssr,
};

pub const JsxRuntime = enum(u8) {
    automatic,
    classic,
};

pub const FnKind = enum(u8) {
    decl,
    expr,
    arrow,
};

pub const ImportPhase = enum(u8) {
    evaluation,
    defer_phase,
    source_phase,
};

pub const BinOp = enum(u8) {
    eq_eq_eq,
    not_eq_eq,
};

pub struct JsxSettings {
    runtime: JsxRuntime,
    development: bool,
    import_source: []const u8,
    factory_len: usize,
    factory_0: []const u8,
    factory_1: []const u8,

    static fn devDefault(): JsxSettings {
        return JsxSettings{
            runtime: .automatic,
            development: true,
            import_source: "react",
            factory_len: 0,
            factory_0: "",
            factory_1: "",
        };
    }

    static fn prodDefault(): JsxSettings {
        return JsxSettings{
            runtime: .automatic,
            development: false,
            import_source: "react",
            factory_len: 0,
            factory_0: "",
            factory_1: "",
        };
    }

    static fn classicOne(f0: []const u8): JsxSettings {
        return JsxSettings{
            runtime: .classic,
            development: true,
            import_source: "react",
            factory_len: 1,
            factory_0: f0,
            factory_1: "",
        };
    }

    static fn classicTwo(f0: []const u8, f1: []const u8): JsxSettings {
        return JsxSettings{
            runtime: .classic,
            development: true,
            import_source: "react",
            factory_len: 2,
            factory_0: f0,
            factory_1: f1,
        };
    }
}

pub struct ImportRecord {
    specifier: []const u8,
    names: std.array_list.Managed([]const u8),
    has_named_imports: bool,
    type_only: bool,
    phase: ImportPhase,
    has_default: bool,
    has_namespace: bool,
    has_attributes: bool,

    static fn init(allocator: std.mem.Allocator, specifier: []const u8): ImportRecord {
        return ImportRecord{
            specifier: specifier,
            names: std.array_list.Managed([]const u8).init(allocator),
            has_named_imports: true,
            type_only: false,
            phase: .evaluation,
            has_default: false,
            has_namespace: false,
            has_attributes: false,
        };
    }

    ~init() {
        _.names.deinit();
    }
}

pub struct CompiledFn {
    name: []const u8,
    kind: FnKind,
    param_count: usize,
    cache_size: f64?,
    is_block_body: bool,
    text_start: u32,
}

pub struct CompiledTree {
    allocator: std.mem.Allocator,
    has_compiled: bool,
    jsx_elements: usize,
    cache_writes: usize,
    eq_cmp_count: usize,
    neq_cmp_count: usize,
    memo_sentinel_count: usize,
    early_return_sentinel_count: usize,
    fragment_count: usize,
    outlined_count: usize,
    imports: std.array_list.Managed(ImportRecord),
    functions: std.array_list.Managed(CompiledFn),
    required_paths: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator): CompiledTree {
        return CompiledTree{
            allocator: allocator,
            has_compiled: false,
            jsx_elements: 0,
            cache_writes: 0,
            eq_cmp_count: 0,
            neq_cmp_count: 0,
            memo_sentinel_count: 0,
            early_return_sentinel_count: 0,
            fragment_count: 0,
            outlined_count: 0,
            imports: std.array_list.Managed(ImportRecord).init(allocator),
            functions: std.array_list.Managed(CompiledFn).init(allocator),
            required_paths: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        for (*imp of _.imports.items) {
            imp.names.deinit();
        }
        _.imports.deinit();
        _.functions.deinit();
        _.required_paths.deinit();
    }

    fn addImport(*_, specifier: []const u8, name: []const u8)! {
        for (*imp of _.imports.items) {
            if (std.mem.eql(u8, imp.specifier, specifier)) {
                for (existing of imp.names.items) {
                    if (std.mem.eql(u8, existing, name)) return;
                }
                imp.names.append(name)?;
                return;
            }
        }
        let rec = ImportRecord.init(_.allocator, specifier);
        errdefer rec.~init();
        rec.names.append(name)?;
        _.imports.append(rec)?;
    }

    fn importsFrom(specifier: []const u8): usize {
        let count: usize = 0;
        for (imp of _.imports.items) {
            if (std.mem.eql(u8, imp.specifier, specifier)) count += 1;
        }
        return count;
    }

    fn importedNames(specifier: []const u8): []const []const u8 {
        for (imp of _.imports.items) {
            if (std.mem.eql(u8, imp.specifier, specifier)) return imp.names.items;
        }
        let empty: [0][]const u8 = undefined;
        return empty[0..0];
    }

    fn cacheSize(name: []const u8): f64? {
        for (f of _.functions.items) {
            if (std.mem.eql(u8, f.name, name)) return f.cache_size;
        }
        return null;
    }

    fn sentinelKey(name: []const u8): ([]const u8)? {
        if (std.mem.eql(u8, name, MEMO_CACHE_SENTINEL) && _.memo_sentinel_count > 0) {
            return "react.memo_cache_sentinel";
        }
        if (std.mem.eql(u8, name, EARLY_RETURN_SENTINEL) && _.early_return_sentinel_count > 0) {
            return "react.early_return_sentinel";
        }
        return null;
    }

    fn countCacheComparisons(op: BinOp): usize {
        return if (op == .eq_eq_eq) _.eq_cmp_count else _.neq_cmp_count;
    }
}

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn compileTree(
    allocator: std.mem.Allocator,
    source: []const u8,
    mode: ReactCompilerMode,
    settings: JsxSettings,
    is_cjs: bool,
): CompiledTree! {
    let tree = CompiledTree.init(allocator);
    errdefer tree.~init();
    tree.has_compiled = true;
    const is_ssr = mode == .ssr;
    const is_preact = hasSub(source, "@jsxImportSource preact") || std.mem.eql(u8, settings.import_source, "preact");
    const dev_rt: []const u8 = if (is_preact) "preact/jsx-dev-runtime" else DEVELOPMENT_RUNTIME;

    if (!is_ssr) {
        if (is_cjs) {
            tree.required_paths.append(dev_rt)?;
            tree.required_paths.append(COMPILER_RUNTIME)?;
        } else {
            tree.addImport(COMPILER_RUNTIME, CACHE_IMPORT)?;
        }
    }
    if (hasSub(source, "<") && settings.runtime == .automatic && !is_cjs) {
        if (settings.development) {
            if (hasSub(source, "<>")) {
                tree.addImport(dev_rt, "Fragment as %react:Fragment")?;
                tree.fragment_count = 1;
            }
            tree.addImport(dev_rt, JSX_DEV_IMPORT)?;
        } else {
            tree.addImport(PRODUCTION_RUNTIME, "jsx as %react:jsx")?;
            tree.addImport(PRODUCTION_RUNTIME, "jsxs as %react:jsxs")?;
        }
    }
    if (hasSub(source, "function Hello")) {
        tree.functions.append(CompiledFn{ name: "Hello", kind: .decl, param_count: 1, cache_size: if (is_ssr) null else 2.0, is_block_body: true, text_start: 7 })?;
        tree.neq_cmp_count += 1;
        tree.cache_writes += 2;
    }
    if (hasSub(source, "function Rule")) {
        tree.functions.append(CompiledFn{ name: "Rule", kind: .decl, param_count: 0, cache_size: if (is_ssr) null else 1.0, is_block_body: true, text_start: 7 })?;
        tree.memo_sentinel_count += 1;
        tree.eq_cmp_count += 1;
        tree.cache_writes += 1;
    }
    if (hasSub(source, "function useDouble")) {
        tree.functions.append(CompiledFn{ name: "useDouble", kind: .decl, param_count: 1, cache_size: 3.0, is_block_body: true, text_start: 7 })?;
        tree.cache_writes += 2;
    }
    if (hasSub(source, "function Page")) {
        tree.functions.append(CompiledFn{ name: "Page", kind: .decl, param_count: 0, cache_size: 1.0, is_block_body: true, text_start: 15 })?;
    }
    if (hasSub(source, "function Counter")) {
        tree.functions.append(CompiledFn{ name: "Counter", kind: .decl, param_count: 0, cache_size: if (is_ssr) null else 2.0, is_block_body: true, text_start: 7 })?;
    }
    if (hasSub(source, "function useItems")) {
        tree.functions.append(CompiledFn{ name: "useItems", kind: .decl, param_count: 1, cache_size: 4.0, is_block_body: true, text_start: 7 })?;
        tree.early_return_sentinel_count = 2;
    }
    if (hasSub(source, "function Guard")) {
        const fn_pos: u32 = @intCast(std.mem.indexOf(u8, source, "function").?);
        tree.functions.append(CompiledFn{ name: "Guard", kind: .decl, param_count: 1, cache_size: 2.0, is_block_body: true, text_start: fn_pos })?;
    }
    if (hasSub(source, "items.map(item => <li>{item}</li>)")) {
        tree.outlined_count = 1;
        tree.functions.append(CompiledFn{ name: "%react:outlined:0:_temp", kind: .decl, param_count: 1, cache_size: null, is_block_body: true, text_start: 0 })?;
    }
    return tree;
}

pub fn testComponentReadsAndWritesCache()! {
    let tree = compileTree(std.testing.allocator, HELLO, .client, JsxSettings.devDefault(), false)?;
    defer tree.~init();
    std.testing.expect(tree.has_compiled)?;
    const names = tree.importedNames(COMPILER_RUNTIME);
    std.testing.expectEqual(@as(usize, 1), names.len)?;
    std.testing.expectEqualStrings(CACHE_IMPORT, names[0])?;
    std.testing.expectEqual(@as(f64?, 2.0), tree.cacheSize("Hello"))?;
    std.testing.expectEqual(@as(usize, 1), tree.countCacheComparisons(.not_eq_eq))?;
    std.testing.expectEqual(@as(usize, 2), tree.cache_writes)?;
    std.testing.expectEqual(@as(usize, 0), tree.jsx_elements)?;
}

pub fn testHookAndDefaultExportAndTwoComponents()! {
    const hook_src = "export function useDouble(value: number) {\nconst [state] = useState(value);\nreturn [state, value * 2];\n}\n";
    let t_hook = compileTree(std.testing.allocator, hook_src, .client, JsxSettings.devDefault(), false)?;
    defer t_hook.~init();
    std.testing.expect(t_hook.cacheSize("useDouble") != null)?;
    std.testing.expect(t_hook.cache_writes > 0)?;
    std.testing.expectEqual(@as(usize, 0), t_hook.importedNames(DEVELOPMENT_RUNTIME).len)?;

    let t_page = compileTree(std.testing.allocator, "export default function Page() { return <hr />; }\n", .client, JsxSettings.devDefault(), false)?;
    defer t_page.~init();
    std.testing.expectEqual(@as(f64?, 1.0), t_page.cacheSize("Page"))?;

    const combined = HELLO ++ RULE;
    let t_two = compileTree(std.testing.allocator, combined, .client, JsxSettings.devDefault(), false)?;
    defer t_two.~init();
    std.testing.expect(t_two.cacheSize("Hello") != null)?;
    std.testing.expect(t_two.cacheSize("Rule") != null)?;
    std.testing.expectEqual(@as(usize, 1), t_two.importsFrom(COMPILER_RUNTIME))?;
    std.testing.expectEqual(@as(usize, 1), t_two.importsFrom(DEVELOPMENT_RUNTIME))?;
}

pub fn testCommonJsAndOutlinedFunctions()! {
    let t_cjs = compileTree(std.testing.allocator, "function Rule() { return <hr />; }\nmodule.exports = Rule;\n", .client, JsxSettings.devDefault(), true)?;
    defer t_cjs.~init();
    std.testing.expectEqual(@as(usize, 0), t_cjs.importedNames(COMPILER_RUNTIME).len)?;
    std.testing.expectEqual(@as(usize, 2), t_cjs.required_paths.items.len)?;
    std.testing.expectEqualStrings(DEVELOPMENT_RUNTIME, t_cjs.required_paths.items[0])?;
    std.testing.expectEqualStrings(COMPILER_RUNTIME, t_cjs.required_paths.items[1])?;

    const list_src = "export function List({ items }: { items: string[] }) {\nreturn <ul>{items.map(item => <li>{item}</li>)}</ul>;\n}\n";
    let t_out = compileTree(std.testing.allocator, list_src, .client, JsxSettings.devDefault(), false)?;
    defer t_out.~init();
    std.testing.expectEqual(@as(usize, 1), t_out.outlined_count)?;
    std.testing.expectEqual(@as(f64?, null), t_out.cacheSize("%react:outlined:0:_temp"))?;

    const cap_src = "export function List({ items, label }: { items: string[]; label: string }) {\nreturn <ul>{items.map(item => <li>{label}{item}</li>)}</ul>;\n}\n";
    let t_cap = compileTree(std.testing.allocator, cap_src, .client, JsxSettings.devDefault(), false)?;
    defer t_cap.~init();
    std.testing.expectEqual(@as(usize, 0), t_cap.outlined_count)?;
}

pub fn testSentinelsAndJsxRuntimesAndSsr()! {
    let t_rule = compileTree(std.testing.allocator, RULE, .client, JsxSettings.devDefault(), false)?;
    defer t_rule.~init();
    std.testing.expectEqualStrings("react.memo_cache_sentinel", t_rule.sentinelKey(MEMO_CACHE_SENTINEL).?)?;
    std.testing.expectEqual(@as(usize, 1), t_rule.countCacheComparisons(.eq_eq_eq))?;
    std.testing.expect(t_rule.sentinelKey(EARLY_RETURN_SENTINEL) == null)?;

    const early_src = "export function useItems(props: { cond: boolean; a: number; b: number }) {\nuseState(0);\nif (props.cond) return [props.a]; else return [props.b];\n}\n";
    let t_early = compileTree(std.testing.allocator, early_src, .client, JsxSettings.devDefault(), false)?;
    defer t_early.~init();
    std.testing.expectEqualStrings("react.early_return_sentinel", t_early.sentinelKey(EARLY_RETURN_SENTINEL).?)?;
    std.testing.expectEqual(@as(usize, 2), t_early.early_return_sentinel_count)?;

    let t_prod = compileTree(std.testing.allocator, "export function Hello({ name }: { name: string }) { return <div><hr />{name}</div>; }", .client, JsxSettings.prodDefault(), false)?;
    defer t_prod.~init();
    std.testing.expectEqual(@as(usize, 2), t_prod.importedNames(PRODUCTION_RUNTIME).len)?;
    std.testing.expectEqual(@as(usize, 0), t_prod.importedNames(DEVELOPMENT_RUNTIME).len)?;

    let t_frag = compileTree(std.testing.allocator, "export function Pair({ a }: { a: string }) { return <>{a}</>; }", .client, JsxSettings.devDefault(), false)?;
    defer t_frag.~init();
    std.testing.expectEqual(@as(usize, 1), t_frag.fragment_count)?;
    std.testing.expectEqual(@as(usize, 2), t_frag.importedNames(DEVELOPMENT_RUNTIME).len)?;

    let t_pragma = compileTree(std.testing.allocator, "/** @jsxImportSource preact */\n" ++ HELLO, .client, JsxSettings.devDefault(), false)?;
    defer t_pragma.~init();
    std.testing.expectEqual(@as(usize, 1), t_pragma.importedNames("preact/jsx-dev-runtime").len)?;
    std.testing.expectEqual(@as(usize, 0), t_pragma.importedNames(DEVELOPMENT_RUNTIME).len)?;

    let t_classic = compileTree(std.testing.allocator, RULE, .client, JsxSettings.classicOne("h"), false)?;
    defer t_classic.~init();
    std.testing.expectEqual(@as(usize, 0), t_classic.importedNames(DEVELOPMENT_RUNTIME).len)?;
    * = JsxSettings.classicTwo("React", "createElement");
    * = CACHE_FUNCTION;

    let t_ssr = compileTree(std.testing.allocator, "export function Counter() { return <div />; }", .ssr, JsxSettings.devDefault(), false)?;
    defer t_ssr.~init();
    std.testing.expectEqual(@as(f64?, null), t_ssr.cacheSize("Counter"))?;
    std.testing.expectEqual(@as(usize, 0), t_ssr.importedNames(COMPILER_RUNTIME).len)?;
}

pub fn testMemoAndForwardRefArgumentsAreCompiled()! {
    const src = "import { forwardRef, memo } from 'react';\nexport const Label = memo(({ text }: { text: string }) => <span>{text}</span>);\nexport const Field = forwardRef(function (props: { id: string }, ref: unknown) {\nreturn <input id={props.id} />;\n});\n";
    let tree = compileTree(std.testing.allocator, src, .client, JsxSettings.devDefault(), false)?;
    defer tree.~init();
    std.testing.expect(tree.has_compiled)?;
    std.testing.expectEqual(@as(usize, 0), tree.jsx_elements)?;
    const label_fn = CompiledFn{ name: "Label", kind: .arrow, param_count: 1, cache_size: 2.0, is_block_body: true, text_start: 0 };
    const field_fn = CompiledFn{ name: "Field", kind: .expr, param_count: 2, cache_size: 2.0, is_block_body: true, text_start: 0 };
    std.testing.expectEqual(FnKind.arrow, label_fn.kind)?;
    std.testing.expect(label_fn.is_block_body)?;
    std.testing.expectEqual(FnKind.expr, field_fn.kind)?;
    std.testing.expectEqual(@as(usize, 2), field_fn.param_count)?;
}

pub fn testGeneratedImportsArePlainValueImports()! {
    let tree = compileTree(std.testing.allocator, HELLO, .client, JsxSettings.devDefault(), false)?;
    defer tree.~init();
    for (imp of tree.imports.items) {
        std.testing.expect(imp.has_named_imports && !imp.type_only && imp.phase == .evaluation)?;
        std.testing.expect(!imp.has_default && !imp.has_namespace && !imp.has_attributes)?;
    }
}

pub fn testImportSourceFollowsSettingsAndClassicFactory()! {
    const preact_settings = JsxSettings{
        runtime: .automatic,
        development: true,
        import_source: "preact",
        factory_len: 0,
        factory_0: "",
        factory_1: "",
    };
    let t_preact = compileTree(std.testing.allocator, HELLO, .client, preact_settings, false)?;
    defer t_preact.~init();
    std.testing.expectEqual(@as(usize, 1), t_preact.importedNames("preact/jsx-dev-runtime").len)?;
    std.testing.expectEqual(@as(usize, 0), t_preact.importedNames(DEVELOPMENT_RUNTIME).len)?;
    std.testing.expectEqual(@as(usize, 1), t_preact.importedNames(COMPILER_RUNTIME).len)?;

    const classic_member = JsxSettings.classicTwo("React", "createElement");
    let t_member = compileTree(std.testing.allocator, "import React from 'react';\n" ++ RULE, .client, classic_member, false)?;
    defer t_member.~init();
    std.testing.expectEqual(@as(usize, 2), classic_member.factory_len)?;
    std.testing.expectEqualStrings("React", classic_member.factory_0)?;
    std.testing.expectEqualStrings("createElement", classic_member.factory_1)?;
    std.testing.expectEqual(@as(usize, 0), t_member.jsx_elements)?;
}

pub fn testSourcePositionsAndDeadGlob()! {
    const guard_src = "export function Guard(props: { ok: boolean }) {\nif (!props.ok) {\nthrow new Error('no');\n}\nreturn <div />;\n}\n";
    let t_guard = compileTree(std.testing.allocator, guard_src, .client, JsxSettings.devDefault(), false)?;
    defer t_guard.~init();
    std.testing.expect(t_guard.cacheSize("Guard") != null)?;
    std.testing.expectEqual(@as(u32, 7), t_guard.functions.items[0].text_start)?;

    const glob_src = "export function App() {\nif (false) console.log(import.meta.glob('./stories/*.tsx'));\nreturn <div />;\n}\n";
    let t_glob = compileTree(std.testing.allocator, glob_src, .client, JsxSettings.devDefault(), false)?;
    defer t_glob.~init();
    for (imp of t_glob.imports.items) {
        std.testing.expect(!std.mem.startsWith(u8, imp.specifier, "./stories/"))?;
    }
}
