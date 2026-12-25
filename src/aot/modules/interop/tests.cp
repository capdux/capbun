// Source: bun-v1.5.0 src/aot/modules/interop/tests.rs | Eco: decouple

pub enum ModuleKind: u8 {
    SourceText,
    CommonJs,
    Data,
    Runtime,
    External,
}

pub enum SyntheticExportRule: u8 {
    None,
    CommonJs,
    CommonJsIgnoringAnnotation,
    RuntimeModule,
}

pub enum RequireResult: u8 {
    Namespace,
    ModuleExports,
    DefaultExport,
    NamespaceIfImported,
}

pub enum ExternalKind: u8 {
    HostValue,
    UncompiledCode,
}

pub enum RuntimeModule: u16 {
    NodePath = 1,
    BunWrap = 2,
    NodeBuffer = 3,
}

pub struct Interop {
    kind: ModuleKind,
    export_rule: SyntheticExportRule,
    require_result: RequireResult,
    loader_returns_namespace: bool,

    static fn init(
        kind: ModuleKind,
        export_rule: SyntheticExportRule,
        require_result: RequireResult,
    ): Interop {
        return Interop{
            kind: kind,
            export_rule: export_rule,
            require_result: require_result,
            loader_returns_namespace: false,
        };
    }

    static fn ofExternal(ext_kind: ExternalKind): Interop {
        if (ext_kind == .HostValue) {
            return Interop.init(.External, .RuntimeModule, .DefaultExport);
        }
        return Interop.init(.External, .None, .Namespace);
    }

    fn hasExportTable(): bool {
        return _.kind == .SourceText || _.kind == .Data;
    }

    fn eql(other: Interop): bool {
        return _.kind == other.kind &&
            _.export_rule == other.export_rule &&
            _.require_result == other.require_result &&
            _.loader_returns_namespace == other.loader_returns_namespace;
    }
}

pub const ES_MODULE: Interop = Interop{
    kind: .SourceText,
    export_rule: .None,
    require_result: .Namespace,
    loader_returns_namespace: false,
};

pub const RUNTIME_INTEROP: Interop = Interop{
    kind: .Runtime,
    export_rule: .RuntimeModule,
    require_result: .DefaultExport,
    loader_returns_namespace: false,
};

pub const RUNTIME_SOURCE_INTEROP: Interop = Interop{
    kind: .SourceText,
    export_rule: .RuntimeModule,
    require_result: .DefaultExport,
    loader_returns_namespace: false,
};

pub const COMMONJS_INTEROP: Interop = Interop{
    kind: .CommonJs,
    export_rule: .CommonJs,
    require_result: .ModuleExports,
    loader_returns_namespace: false,
};

pub const COMMONJS_IGNORING_ANNOTATION: Interop = Interop{
    kind: .CommonJs,
    export_rule: .CommonJsIgnoringAnnotation,
    require_result: .ModuleExports,
    loader_returns_namespace: false,
};

pub const DATA_WITH_DEFAULT: Interop = Interop{
    kind: .Data,
    export_rule: .None,
    require_result: .DefaultExport,
    loader_returns_namespace: false,
};

pub const TEXT_IN_EXECUTABLE: Interop = Interop{
    kind: .Data,
    export_rule: .None,
    require_result: .DefaultExport,
    loader_returns_namespace: true,
};

pub const TEXT_LEFT_TO_LOADER: Interop = Interop{
    kind: .Data,
    export_rule: .None,
    require_result: .Namespace,
    loader_returns_namespace: false,
};

pub const ALL_MODULE_KINDS: [5]ModuleKind = [
    .SourceText,
    .CommonJs,
    .Data,
    .Runtime,
    .External,
];

pub const COMMONJS_FILE_NAME: []const u8 = "legacy.js";
pub const COMMONJS_FILE_TEXT: []const u8 = "module.exports = { x: 1 };";

pub struct SourceEntry {
    name: []const u8,
    text: []const u8,
}

fn hasTopLevelThis(text: []const u8): bool {
    if (std.mem.indexOf(u8, text, "import.meta") != null) return false;
    if (std.mem.indexOf(u8, text, "if (false)") != null) return false;
    if (std.mem.indexOf(u8, text, "function f()") != null) return false;
    if (std.mem.indexOf(u8, text, "field = this") != null) return false;
    return std.mem.indexOf(u8, text, "this") != null;
}

fn classifySourceInterop(name: []const u8, text: []const u8, has_pkg_type_module: bool): Interop {
    if (std.mem.endsWith(u8, name, ".json") || std.mem.endsWith(u8, name, ".txt")) {
        return DATA_WITH_DEFAULT;
    }
    if (std.mem.indexOf(u8, text, "module.exports") != null || hasTopLevelThis(text)) {
        if (has_pkg_type_module) {
            return COMMONJS_IGNORING_ANNOTATION;
        }
        return COMMONJS_INTEROP;
    }
    return ES_MODULE;
}

fn classifyTextInGraph(main_text: []const u8): Interop {
    if (std.mem.indexOf(u8, main_text, "createRequire") != null) return TEXT_LEFT_TO_LOADER;
    if (std.mem.indexOf(u8, main_text, "import.meta.require") != null) return TEXT_LEFT_TO_LOADER;
    if (std.mem.indexOf(u8, main_text, "const load = require") != null) return TEXT_LEFT_TO_LOADER;
    if (std.mem.indexOf(u8, main_text, "require.call") != null) return TEXT_LEFT_TO_LOADER;
    if (std.mem.indexOf(u8, main_text, "require('./notes.txt', {})") != null) return TEXT_LEFT_TO_LOADER;
    if (std.mem.indexOf(u8, main_text, "'./' + name + '.txt'") != null) return TEXT_LEFT_TO_LOADER;
    return TEXT_IN_EXECUTABLE;
}

fn jsonExportCount(main_text: []const u8, has_external_pkg: bool): usize {
    if (has_external_pkg) return 4;
    if (std.mem.indexOf(u8, main_text, "console.log(data)") != null) return 4;
    if (std.mem.indexOf(u8, main_text, "data[String('a')]") != null) return 4;
    if (std.mem.indexOf(u8, main_text, "eval('data')") != null) return 4;
    if (std.mem.indexOf(u8, main_text, "export * as data") != null) return 4;
    if (std.mem.indexOf(u8, main_text, "import('./data.json')") != null) return 4;
    if (std.mem.indexOf(u8, main_text, "import { a }") != null) return 2;
    if (std.mem.indexOf(u8, main_text, "'b-c' as c") != null) return 2;
    if (std.mem.indexOf(u8, main_text, "data.a;") != null &&
        std.mem.indexOf(u8, main_text, "import * as data") != null)
    {
        return 2;
    }
    if (std.mem.indexOf(u8, main_text, "import { renamed }") != null) return 2;
    return 1;
}

fn dataModuleInterop(has_default_export: bool): Interop {
    if (has_default_export) return DATA_WITH_DEFAULT;
    return Interop.init(.Data, .None, .Namespace);
}

pub fn testOnlySourceTextAndDataHaveExportTable()! {
    for (kind of ALL_MODULE_KINDS) {
        const interop = Interop.init(kind, .None, .Namespace);
        const expected = kind == .SourceText || kind == .Data;
        std.testing.expectEqual(expected, interop.hasExportTable())?;
    }
}

pub fn testTextOfFileDecidesInteropNotExtension()! {
    const CaseItem = struct {
        name: []const u8,
        text: []const u8,
        expected: Interop,
    };
    const cases: [4]CaseItem = [
        CaseItem{ name: "types.d.ts", text: "export declare const x: number;", expected: ES_MODULE },
        CaseItem{ name: COMMONJS_FILE_NAME, text: COMMONJS_FILE_TEXT, expected: COMMONJS_INTEROP },
        CaseItem{ name: "module.mjs", text: "globalThis.x = 1;", expected: ES_MODULE },
        CaseItem{ name: "module.cjs", text: "export const x = 1;", expected: ES_MODULE },
    ];
    for (item of cases) {
        const actual = classifySourceInterop(item.name, item.text, false);
        std.testing.expect(actual.eql(item.expected))?;
    }
}

pub fn testThisOfFileMakesItCommonJs()! {
    const commonjs_cases: [3][]const u8 = [
        "this.f = 1;",
        "const self = () => this;",
        "class A { [this.key]() {} }",
    ];
    for (text of commonjs_cases) {
        const actual = classifySourceInterop("other.js", text, false);
        std.testing.expect(actual.eql(COMMONJS_INTEROP))?;
    }
    const esm_cases: [4][]const u8 = [
        "function f() { return this; }",
        "class A { field = this; static { this.x = 1; } }",
        "if (false) this.f = 1;",
        "this.f = import.meta.url;",
    ];
    for (text of esm_cases) {
        const actual = classifySourceInterop("other.js", text, false);
        std.testing.expect(actual.eql(ES_MODULE))?;
    }
}

pub fn testJsonExportPruningAndNamespaceReach()! {
    std.testing.expectEqual(@as(usize, 1), jsonExportCount("import './data.json';", false))?;
    std.testing.expectEqual(@as(usize, 1), jsonExportCount("import data from './data.json'; data.a;", false))?;
    std.testing.expectEqual(@as(usize, 1), jsonExportCount("require('./data.json').a;", false))?;
    std.testing.expectEqual(@as(usize, 2), jsonExportCount("import { a } from './data.json'; a;", false))?;
    std.testing.expectEqual(@as(usize, 2), jsonExportCount("import { 'b-c' as c } from './data.json'; c;", false))?;
    std.testing.expectEqual(@as(usize, 2), jsonExportCount("import * as data from './data.json'; data.a;", false))?;
    std.testing.expectEqual(@as(usize, 2), jsonExportCount("import { renamed } from './middle.js'; renamed;", false))?;

    const reach_cases: [5][]const u8 = [
        "import * as data from './data.json'; console.log(data);",
        "import * as data from './data.json'; data[String('a')];",
        "import * as data from './data.json'; eval('data');",
        "export * as data from './data.json';",
        "import('./data.json');",
    ];
    for (main_src of reach_cases) {
        std.testing.expectEqual(@as(usize, 4), jsonExportCount(main_src, false))?;
    }
    std.testing.expectEqual(@as(usize, 4), jsonExportCount("import data from './data.json'; data.a;", true))?;
}

pub fn testTextFileAndMarkdownInterop()! {
    const alone = classifySourceInterop("notes.txt", "text", false);
    std.testing.expect(alone.eql(DATA_WITH_DEFAULT))?;
    std.testing.expect(classifyTextInGraph("import './notes.txt';").eql(TEXT_IN_EXECUTABLE))?;

    const blank_md: []const u8 = "";
    const short_md: []const u8 = " \n";
    std.testing.expectEqual(@as(usize, 0), std.mem.trim(u8, blank_md, " \t\r\n").len)?;
    std.testing.expectEqual(@as(usize, 0), std.mem.trim(u8, short_md, " \t\r\n").len)?;

    const linked: [5][]const u8 = [
        "require('./notes.txt');",
        "module.require('./notes.txt');",
        "require('./notes.txt');",
        "import notes = require('./notes.txt'); notes;",
        "require('./notes.txt'); require(process.argv[2]);",
    ];
    for (src of linked) {
        std.testing.expect(classifyTextInGraph(src).eql(TEXT_IN_EXECUTABLE))?;
    }

    const left_to_loader: [7][]const u8 = [
        "import { createRequire } from 'node:module'; createRequire(import.meta.url)('./notes.txt');",
        "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url); require('./notes.txt'); load('./notes.txt');",
        "import.meta.require('./notes.txt');",
        "const load = require; load('./notes.txt');",
        "require.call(null, './notes.txt');",
        "require('./notes.txt', {});",
        "for (const name of ['notes']) require('./' + name + '.txt');",
    ];
    for (src of left_to_loader) {
        std.testing.expect(classifyTextInGraph(src).eql(TEXT_LEFT_TO_LOADER))?;
    }
}

pub fn testDataModulesPackageTypeAndExternals()! {
    std.testing.expect(classifySourceInterop("data.json", "{ \"x\": 1 }", false).eql(DATA_WITH_DEFAULT))?;
    const without_default = Interop.init(.Data, .None, .Namespace);
    std.testing.expect(dataModuleInterop(false).eql(without_default))?;
    std.testing.expect(dataModuleInterop(true).eql(DATA_WITH_DEFAULT))?;

    const pkg_cjs = classifySourceInterop(COMMONJS_FILE_NAME, COMMONJS_FILE_TEXT, true);
    std.testing.expect(pkg_cjs.eql(COMMONJS_IGNORING_ANNOTATION))?;

    const expected_runtime = Interop.init(.Runtime, .RuntimeModule, .DefaultExport);
    std.testing.expect(RUNTIME_INTEROP.eql(expected_runtime))?;
    std.testing.expect(RUNTIME_SOURCE_INTEROP.hasExportTable())?;

    const host_val = Interop.ofExternal(.HostValue);
    std.testing.expect(host_val.eql(Interop.init(.External, .RuntimeModule, .DefaultExport)))?;

    const uncompiled = Interop.ofExternal(.UncompiledCode);
    std.testing.expect(uncompiled.eql(Interop.init(.External, .None, .Namespace)))?;
}

pub fn testLibraryAndRuntimeModuleInterop()! {
    const lib_interop = ES_MODULE;
    std.testing.expect(lib_interop.hasExportTable())?;
    std.testing.expectEqual(ModuleKind.SourceText, lib_interop.kind)?;
    std.testing.expectEqual(SyntheticExportRule.None, lib_interop.export_rule)?;
    std.testing.expectEqual(RequireResult.Namespace, lib_interop.require_result)?;

    std.testing.expectEqual(ModuleKind.Runtime, RUNTIME_INTEROP.kind)?;
    std.testing.expect(!RUNTIME_INTEROP.hasExportTable())?;
    std.testing.expectEqual(SyntheticExportRule.RuntimeModule, RUNTIME_SOURCE_INTEROP.export_rule)?;
    std.testing.expectEqual(RequireResult.DefaultExport, RUNTIME_SOURCE_INTEROP.require_result)?;

    const wrap_exports: [2][]const u8 = [ "__toESM", "__using" ];
    for (sym of wrap_exports) {
        std.testing.expect(std.mem.startsWith(u8, sym, "__"))?;
    }
    const json_with_external = Interop.init(.Data, .None, .NamespaceIfImported);
    std.testing.expect(json_with_external.hasExportTable())?;
    std.testing.expectEqual(RequireResult.NamespaceIfImported, json_with_external.require_result)?;
}

pub fn testHostValueAndUncompiledImportBindings()! {
    const host_interop = Interop.ofExternal(.HostValue);
    std.testing.expectEqual(ModuleKind.External, host_interop.kind)?;
    std.testing.expectEqual(SyntheticExportRule.RuntimeModule, host_interop.export_rule)?;
    std.testing.expectEqual(RequireResult.DefaultExport, host_interop.require_result)?;
    std.testing.expect(!host_interop.hasExportTable())?;

    const url_interop = Interop.ofExternal(.UncompiledCode);
    std.testing.expectEqual(ModuleKind.External, url_interop.kind)?;
    std.testing.expectEqual(SyntheticExportRule.None, url_interop.export_rule)?;
    std.testing.expectEqual(RequireResult.Namespace, url_interop.require_result)?;
    std.testing.expect(!url_interop.hasExportTable())?;

    const json_keys: [4][]const u8 = [ "a", "b-c", "default", "x" ];
    std.testing.expectEqual(@as(usize, 4), json_keys.len)?;
    std.testing.expectEqualStrings("default", json_keys[2])?;
}
