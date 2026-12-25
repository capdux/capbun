// Source: bun-v1.5.0 src/aot/load/format_grid.rs | Eco: decouple

pub const PATH: []const u8 = "/project/a.ts";

pub enum Loader: u8 { Js, Jsx, Ts, Tsx }
pub enum ExportsKind: u8 { None, Esm, Cjs }
pub enum ModuleFormat: u8 { EsModule, CommonJs }
pub enum DeclaredModuleType: u8 { Unknown, CommonJs, Module }
pub enum JsxMode: u8 { Classic, Automatic }
pub enum JsDocComments: u8 { Ignored, Parsed }
pub type Platforms = u8;
pub const PLATFORM_LINUX: Platforms = 1;

pub struct ParserFeatures {
    top_level_await: bool = true,
    no_macros: bool = true,
    inlining: bool = true,
    minify_syntax: bool = true,
    trim_unused_imports: bool = true,
    commonjs_at_runtime: bool = true,
    lower_using: bool = false,
    ascii_only: bool = true,
}

pub struct ParserOptions {
    loader: Loader = .Ts,
    tree_shaking: bool = true,
    warn_about_unbundled_modules: bool = false,
    features: ParserFeatures = ParserFeatures{},
}

pub struct Define {
    omit_unused_global_calls: bool = true,
    static fn with_pure_globals(omit: bool): Define { return Define{ omit_unused_global_calls: omit }; }
}

pub struct FoldOptions { minifies_syntax: bool = false }
pub struct FoldInputs { platform: Platforms = PLATFORM_LINUX, runs_in_place: bool = false, minifies_syntax: bool = false }

pub struct CompileParseOptions {
    path: []const u8,
    experimental_decorators: bool = false,
    every_file_is_a_module: bool = false,
    jsdoc: JsDocComments = .Ignored,
    accepts_legacy_octal: bool = false,
    ignores_pure_comments: bool = false,
}

pub struct FileInputs {
    declared_module_type: DeclaredModuleType = .Unknown,
    import_meta_main: bool? = null,
    is_library: bool = false,
    jsx: JsxMode = .Classic,
    own_name: []const u8 = "",
}

pub struct OperandSpec { prelude: []const u8, operand: []const u8 }
pub struct WrapperPair { before: []const u8, behind: []const u8 }
pub struct BuildVariant { name: []const u8, runs_in_place: bool, minifies_syntax: bool }

pub struct PartingsResult {
    refused: usize,
    partings: std.array_list.Managed(std.array_list.Managed(u8)),

    static fn init(allocator: std.mem.Allocator): PartingsResult {
        return PartingsResult{
            refused: 0,
            partings: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
        };
    }

    ~init() {
        for (*p of _.partings.items) p.deinit();
        _.partings.deinit();
    }
}

pub const OPERANDS: [43]OperandSpec = [
    OperandSpec{ prelude: "", operand: "null" },
    OperandSpec{ prelude: "", operand: "undefined" },
    OperandSpec{ prelude: "", operand: "true" },
    OperandSpec{ prelude: "", operand: "false" },
    OperandSpec{ prelude: "", operand: "0" },
    OperandSpec{ prelude: "", operand: "(-0)" },
    OperandSpec{ prelude: "", operand: "1" },
    OperandSpec{ prelude: "", operand: "1.5" },
    OperandSpec{ prelude: "", operand: "NaN" },
    OperandSpec{ prelude: "", operand: "Infinity" },
    OperandSpec{ prelude: "", operand: "\"\"" },
    OperandSpec{ prelude: "", operand: "\"a\"" },
    OperandSpec{ prelude: "", operand: "\"1\"" },
    OperandSpec{ prelude: "", operand: "(\"1\" + \"2\")" },
    OperandSpec{ prelude: "", operand: "`a`" },
    OperandSpec{ prelude: "", operand: "`${1}`" },
    OperandSpec{ prelude: "", operand: "0n" },
    OperandSpec{ prelude: "", operand: "1n" },
    OperandSpec{ prelude: "", operand: "/a/" },
    OperandSpec{ prelude: "", operand: "[]" },
    OperandSpec{ prelude: "", operand: "[1]" },
    OperandSpec{ prelude: "", operand: "({})" },
    OperandSpec{ prelude: "", operand: "({ a: 1 })" },
    OperandSpec{ prelude: "", operand: "(function () {})" },
    OperandSpec{ prelude: "", operand: "(() => 1)" },
    OperandSpec{ prelude: "", operand: "(class {})" },
    OperandSpec{ prelude: "", operand: "new Object()" },
    OperandSpec{ prelude: "", operand: "new Set()" },
    OperandSpec{ prelude: "", operand: "Math" },
    OperandSpec{ prelude: "", operand: "Math.PI" },
    OperandSpec{ prelude: "", operand: "globalThis" },
    OperandSpec{ prelude: "", operand: "unknown" },
    OperandSpec{ prelude: "", operand: "typeof unknown" },
    OperandSpec{ prelude: "", operand: "void 0" },
    OperandSpec{ prelude: "", operand: "import.meta.url" },
    OperandSpec{ prelude: "", operand: "import.meta.hot" },
    OperandSpec{ prelude: "", operand: "import.meta.main" },
    OperandSpec{ prelude: "", operand: "process.env.NODE_ENV" },
    OperandSpec{ prelude: "enum Level { Low = 1 } ", operand: "Level.Low" },
    OperandSpec{ prelude: "enum Word { One = \"one\" } ", operand: "Word.One" },
    OperandSpec{ prelude: "const LIMIT = 1; ", operand: "LIMIT" },
    OperandSpec{ prelude: "const NAME = \"a\"; ", operand: "NAME" },
    OperandSpec{ prelude: "import { feature } from \"bun:bundle\"; ", operand: "feature(\"X\")" },
];

pub const UNARY = [ "!", "-", "+", "~", "typeof ", "void ", "!!" ];

pub const BINARY = [
    "==", "!=", "===", "!==", "<", "<=", ">", ">=", "+", "-", "*", "/", "%", "**",
    "&", "|", "^", "<<", ">>", ">>>", "&&", "||", "??", ",", "in", "instanceof",
];

pub const EXPRESSIONS = [
    "\"abc\".length", "\"abc\"?.length", "\"abc\"[0]", "\"abc\"?.[0]", "\"abc\"[\"length\"]", "\"abc\".at(0)", "\"abc\".charAt(0)", "\"abc\".charCodeAt(0)",
    "\"abc\".codePointAt(0)", "\"abc\".concat(\"d\")", "\"abc\".endsWith(\"c\")", "\"abc\".includes(\"b\")", "\"abc\".indexOf(\"b\")", "\"abc\".lastIndexOf(\"b\")",
    "\"abc\".localeCompare(\"b\")", "\"abc\".normalize()", "\"abc\".padEnd(4)", "\"abc\".padStart(4)", "\"abc\".repeat(2)", "\"abc\".replace(\"a\", \"b\")",
    "\"abc\".replaceAll(\"a\", \"b\")", "\"abc\".slice(1)", "\"abc\".split(\"b\")", "\"abc\".startsWith(\"a\")", "\"abc\".substring(1)", "\"abc\".substr(1)",
    "\"abc\".toLowerCase()", "\"abc\".toUpperCase()", "\"abc\".toString()", "\"abc\".trim()", "\"abc\".trimEnd()", "\"abc\".trimStart()", "\"abc\".valueOf()",
    "(1).toString()", "(1.5).toFixed(1)", "(1).valueOf()", "(255).toString(16)", "[1, 2].length", "[1, 2]?.length", "[1, 2][0]", "[1, 2].join()", "[1, 2].includes(1)",
    "[1, 2].indexOf(1)", "[1, 2].at(0)", "[1, 2].concat([3])", "[1, 2].slice(1)", "[].concat(1)", "({ a: 1 }).a", "({ a: 1 })?.a", "({ a: 1 })[\"a\"]", "({ a: 1 }).b",
    "Math.floor(1.5)", "Math.max(1, 2)", "Math.abs(-1)", "Number(\"1\")", "Number(1)", "String(1)", "String(\"a\")", "Boolean(0)", "Boolean(1)", "parseInt(\"1\")",
    "parseFloat(\"1.5\")", "isNaN(1)", "Number.isInteger(1)", "Object.keys({})", "Array.isArray([])", "JSON.stringify(1)", "Symbol.iterator", "BigInt(1)", "Symbol()",
    "Object(1)", "Array(1)", "new String(\"a\")", "new Number(1)", "new Boolean(false)", "typeof null", "typeof 1", "typeof \"a\"", "typeof (() => 1)", "typeof Math",
    "typeof require", "typeof module", "typeof exports", "typeof __filename", "typeof import.meta", "typeof process", "typeof Bun", "typeof window", "typeof document",
    "typeof globalThis", "process.platform", "process.arch", "process.browser", "process.versions.bun", "process.isBun", "Bun.version", "import.meta.env",
    "import.meta.dirname", "import.meta.path", "import.meta.require", "1 ? 2 : 0", "0 ? 2 : 0", "unknown ? 1 : 2", "unknown ? 0 : 0", "(unknown, 1)", "(1, unknown)",
    "[unknown]", "({ a: unknown })", "`${unknown}`", "`a${1}b`", "`${\"a\"}${\"b\"}`", "\"a\" + 1", "1 + \"a\"", "\"a\" + null", "\"a\" + undefined", "\"a\" + true",
    "\"a\" + 1n", "\"a\" + [] ", "\"\" + /a/", "\"a\" + {}", "1 + 1 + \"a\"", "\"a\" + 1 + 1", "\"a\" + \"b\" + \"c\"", "+\"1\"", "+(\"1\" + \"2\")", "-\"1\"", "~\"1\"",
    "+[]", "+{}", "+null", "+undefined", "+true", "+\"\"", "+\" 1 \"", "+\"0x10\"", "+\"1e3\"", "+1n", "new Object", "new Array", "new Set", "\"\" + \"a\".constructor",
    "\"\" + /a/.constructor", "\"a\".constructor + \"\"", "\"x\" + 1 + /a/", "1 + /a/", "1 + /a/ + \"x\"", "/a/ + /b/", "/a/g + \"x\"", "/a/ + \"x\" + /b/",
    "\"é\" + /a/", "\"\" + /é/", "\"abc\".charCodeAt(1)", "\"abc\".charCodeAt(3)", "\"abc\".charCodeAt(-1)", "\"abc\".charCodeAt(0.5)", "\"abc\".charCodeAt()",
    "\"abc\".charCodeAt(0, 1)", "\"abc\"?.charCodeAt(0)", "\"abc\".charCodeAt?.(0)", "\"abc\"[\"charCodeAt\"](0)", "(\"ab\" + \"c\").charCodeAt(0)",
    "(\"ab\" + \"c\").charCodeAt(2)", "\"\\0\".charCodeAt(0)", "\"é\".charCodeAt(0)", "\"aé\".charCodeAt(0)", "`abc`.charCodeAt(0)", "\"abc\".charCodeAt(\"0\")",
    "\"abc\".charCodeAt(-0)", "2 ** -1", "10 ** 30", "2 ** 0.5", "(-8) ** (1 / 3)", "1e-200 ** 2", "1e200 ** 2", "(-0) ** -1", "(-0) ** 3", "0 ** -1", "(-Infinity) ** 3",
    "(-Infinity) ** -3", "0.5 ** Infinity", "0.5 ** -Infinity", "2 ** -Infinity", "(-2) ** Infinity", "(-1) ** Infinity", "1 ** NaN", "NaN ** 0",
    "\"\" + typeof unknown + \"\"", "\"\" + `${unknown}`", "\"\" + (typeof unknown)", "\"\" + !unknown", "\"\" + String(unknown)", "\"a\" + typeof unknown",
    "import.meta.hot.data", "import.meta.hot.accept", "import.meta.hot?.accept", "import.meta?.hot", "import.meta[\"hot\"]", "typeof import.meta.hot",
    "import.meta.hot === undefined", "import.meta.hot == null", "import.meta.hot ?? 1", "import.meta.hot || 0", "import.meta.hot.decline", "import.meta.hot.dispose",
    "import.meta.hot.prune", "import.meta.hot.invalidate", "import.meta.hot.on", "import.meta.hot.off", "import.meta.hot.send", "import.meta.hot.accept()",
    "import.meta.hot.decline()", "import.meta.hot.dispose()", "import.meta.hot.prune()", "import.meta.hot.invalidate()", "import.meta.hot.on()", "import.meta.hot.off()",
    "import.meta.hot.send()", "import.meta.hot.accept(unknown)", "import.meta.hot.accept(() => {})", "import.meta.hot.data.x", "import.meta.hot.data === undefined",
    "typeof import.meta.hot.data", "typeof import.meta.hot.accept", "!import.meta.hot.accept", "import.meta.hot.accept ?? 1", "import.meta.hot.accept === undefined",
    "import.meta.hot.unknown", "import.meta.hot[\"accept\"]", "import.meta.hot[\"data\"]", "import.meta.hot?.accept()", "import.meta.hot.accept?.()",
    "import.meta.hot.on(\"x\", unknown)", "import.meta.hot[\"dispose\"]", "import.meta.hot[\"on\"]", "import.meta[\"hot\"]", "import.meta[\"hot\"].data",
    "import.meta[\"hot\"][\"data\"]", "import.meta.hot?.[\"data\"]", "import.meta.hot?.[\"accept\"]", "import.meta.hot[`data`]", "import.meta.hot[\"da\" + \"ta\"]",
];

pub const CONSTRUCTORS = [
    "WeakSet", "WeakMap", "Date", "Set", "Map", "Headers", "Response", "TextEncoder", "TextDecoder",
    "Error", "TypeError", "AggregateError", "Array", "Object", "Function", "RegExp", "Promise", "Unknown",
];

pub const ARGUMENTS = [
    "", "null", "undefined", "void 0", "[]", "[1]", "[[1, 2]]", "[{}]", "{}", "{ a: 1 }", "0", "1",
    "\"a\"", "true", "1n", "unknown", "typeof unknown", "!unknown", "`a${unknown}`", "-unknown",
    "1, 2", "1, ...unknown", "...unknown", "null, 1",
];

pub const EVIDENCE = [
    "exports.a = 1;", "module;", "exports;", "typeof module;", "typeof exports;", "require(\"./x\");", "require;", "typeof require;", "require.main;",
    "require.resolve(\"./x\");", "require.cache;", "module.require(\"./x\");", "module.require(unknown);", "module[\"require\"](\"./x\");", "module.require?.(\"./x\");",
    "module?.require(\"./x\");", "module.require;", "module.require.resolve(\"./x\");", "__filename;", "__dirname;", "console.log(__filename);", "console.log(module);", "console.log(exports);",
    "console.log(require);", "console.log(this);", "this.a = 1;", "return;", "import.meta.url;", "console.log(import.meta.url);", "console.log(import.meta);", "await 0;",
    "import(\"./x\");", "module.exports;", "module.id;", "delete module.exports;", "module = 1;", "exports = 1;", "require = 1;", "var module;", "var exports = 1;",
    "let a = module;", "function module() {}", "arguments;", "console.log(arguments);", "eval(\"module\");", "with (unknown) module;", "new.target;",
];

pub const PLACES: [23]WrapperPair = [
    WrapperPair{ before: "", behind: "" }, WrapperPair{ before: "if (false) { ", behind: " }" },
    WrapperPair{ before: "if (true) {} else { ", behind: " }" }, WrapperPair{ before: "if (0 + 0) { ", behind: " }" },
    WrapperPair{ before: "if (unknown) { ", behind: " }" }, WrapperPair{ before: "false && (() => { ", behind: " })();" },
    WrapperPair{ before: "function unused() { ", behind: " }" }, WrapperPair{ before: "(() => { ", behind: " });" },
    WrapperPair{ before: "unknown(() => { ", behind: " });" }, WrapperPair{ before: "while (false) { ", behind: " }" },
    WrapperPair{ before: "for (;;) { break; ", behind: " }" }, WrapperPair{ before: "try {} catch { ", behind: " }" },
    WrapperPair{ before: "label: { break label; ", behind: " }" }, WrapperPair{ before: "switch (1) { case 2: ", behind: " }" },
    WrapperPair{ before: "class Unused { m() { ", behind: " } }" }, WrapperPair{ before: "class Unused { static { ", behind: " } }" },
    WrapperPair{ before: "export {}; ", behind: "" }, WrapperPair{ before: "import \"./y\"; ", behind: "" },
    WrapperPair{ before: "import.meta.url; ", behind: "" }, WrapperPair{ before: "console.log(import.meta.url); ", behind: "" },
    WrapperPair{ before: "\"use strict\"; ", behind: "" }, WrapperPair{ before: "await 0; ", behind: "" },
    WrapperPair{ before: "export default 1; if (false) { ", behind: " }" },
];

pub const CONDITIONS = [
    "if (false) module.exports = 1;", "if (0 + 0) module.exports = 1;", "const OFF = false; if (OFF) module.exports = 1;",
    "const OFF = false; unknown(); if (OFF) module.exports = 1;", "let OFF = false; if (OFF) module.exports = 1;", "var OFF = false; if (OFF) module.exports = 1;",
    "const OFF = 0 + 0; if (OFF) module.exports = 1;", "const A = 1, OFF = false; if (OFF) module.exports = 1;",
    "const OFF = false; const ON = !OFF; if (ON) {} else module.exports = 1;", "enum Level { Low = 0 } if (Level.Low) module.exports = 1;",
    "const enum Level { Low = 0 } if (Level.Low) module.exports = 1;", "if (\"abc\".charCodeAt(0)) {} else module.exports = 1;",
    "if (new Object()) {} else module.exports = 1;", "if (import.meta.hot) module.exports = 1;", "if (typeof unknown) {} else module.exports = 1;",
    "if (void unknown) module.exports = 1;", "if (1.5 ** 1.5) {} else module.exports = 1;", "if (\"\" + /a/) {} else module.exports = 1;",
    "false && (module.exports = 1);", "true || (module.exports = 1);", "null ?? 1 ?? (module.exports = 1);", "false ? (module.exports = 1) : 0;", "Math, module;",
    "new Set([module]);", "{ const unused = 1; typeof module; }", "typeof module;", "return; module.exports = 1;", "throw 1; module.exports = 1;",
    "if (true) return; module.exports = 1;", "if (unknown) return; else return; module.exports = 1;", "for (;;) {} module.exports = 1;",
    "while (true) {} module.exports = 1;", "do { break; } while (module);", "switch (1) { case 1: break; default: module.exports = 1; }",
    "switch (1) { case 2: module.exports = 1; }", "try { throw 1; module.exports = 1; } catch {}",
];

pub const BODIES: [22]WrapperPair = [
    WrapperPair{ before: "function used() { ", behind: " } used();" }, WrapperPair{ before: "function unused() { ", behind: " }" },
    WrapperPair{ before: "unknown(() => { ", behind: " });" }, WrapperPair{ before: "unknown(function () { ", behind: " });" },
    WrapperPair{ before: "unknown(async () => { ", behind: " });" }, WrapperPair{ before: "unknown(function* () { ", behind: " });" },
    WrapperPair{ before: "class Used { m() { ", behind: " } } unknown(Used);" }, WrapperPair{ before: "class Used { static { ", behind: " } }" },
    WrapperPair{ before: "class Used { constructor() { ", behind: " } } new Used();" }, WrapperPair{ before: "unknown({ m() { ", behind: " } });" },
    WrapperPair{ before: "unknown({ get a() { ", behind: " } });" }, WrapperPair{ before: "{ ", behind: " }" },
    WrapperPair{ before: "if (unknown) { ", behind: " }" }, WrapperPair{ before: "for (const a of unknown) { ", behind: " }" },
    WrapperPair{ before: "while (unknown) { ", behind: " }" }, WrapperPair{ before: "try { ", behind: " } catch {}" },
    WrapperPair{ before: "try {} finally { ", behind: " }" }, WrapperPair{ before: "label: { ", behind: " }" },
    WrapperPair{ before: "switch (unknown) { case 1: { ", behind: " } }" }, WrapperPair{ before: "namespace N { ", behind: " }" },
    WrapperPair{ before: "function outer() { function inner() { ", behind: " } inner(); } outer();" },
    WrapperPair{ before: "function outer() { { ", behind: " } } outer();" },
];

pub const STATEMENTS = [
    "(module);", "module, 1;", "1, module;", "Math, module;", "unknown, module;", "import.meta.url, module;", "import.meta, module;", "[module];", "[1, module];",
    "({ a: module });", "({ module });", "({ [module]: 1 });", "void module;", "!module;", "!!module;", "-module;", "+module;", "~module;", "module + 1;",
    "module === 1;", "module == 1;", "module !== module;", "module < 1;", "module in {};", "module instanceof Object;", "`${module}`;", "`a`, module;", "module?.x;",
    "module.x;", "module[\"x\"];", "module?.[\"x\"];", "delete module.x;", "1 ? module : 0;", "0 ? module : 0;", "unknown ? module : 0;", "module ? 1 : 2;",
    "module && 1;", "module || 1;", "module ?? 1;", "true || module;", "false && module;", "null ?? module;", "1 ?? module;", "true && module;", "false || module;",
    "unknown && module;", "{ module; }", "{ const unused = 1; typeof module; }", "{ let unused = 1; typeof module; }", "{ const unused = module; }",
    "{ let unused = module; }", "{ var unused = module; }", "var unused = module;", "let unused = module;", "const unused = module;",
    "function unused() { return module; }", "(function () { module; });", "(() => module);", "(class { m() { module; } });", "(class { static a = module; });",
    "(class { a = module; });", "(class { [module]() {} });", "(class extends module {});", "label: module;", "if (module) {}", "if (module) {} else {}", "if (module);",
    "if (typeof module) {}", "if (unknown) module;", "if (unknown) {} else module;", "if (true) {} else module;", "if (false) module;", "if (false) { module; } else {}",
    "while (false) module;", "for (; false; ) module;", "for (; false; module) {}", "for (module; false; ) {}", "do {} while (false && module);",
    "for (const a of []) module;", "for (const a in {}) module;", "switch (1) { case module: }", "switch (module) {}", "try {} finally { module; }",
    "try { module; } catch {}", "function f() { return; module; }", "function f() { throw 1; module; }", "function f() { if (true) return; module; }",
    "new Set([module]);", "new Set(module);", "new Map([[1, module]]);", "new WeakSet([module]);", "new WeakMap([[module, 1]]);", "new Object(module);",
    "new Array(module);", "new Date(module);", "new Error(module);", "new RegExp(module);", "new String(module);", "new Number(module);", "new Boolean(module);",
    "new Promise(module);", "new Unknown(module);", "Object(module);", "Boolean(module);", "String(module);", "Number(module);", "Symbol(module);", "Array(module);",
    "BigInt(module);", "Array.isArray(module);", "Object.keys(module);", "Object.is(module, 1);", "Math.abs(module);", "JSON.stringify(module);", "isNaN(module);",
    "unknown(module);", "/* @__PURE__ */ unknown(module);", "/* @__PURE__ */ new Unknown(module);", "(() => {})(module);", "(function () {})(module);",
    "module satisfies unknown;", "module as unknown;", "module!;", "<unknown>module;", "enum Unused { A = module as any }", "namespace Unused { module; }",
    "namespace Unused { export const a = module; }", "declare const unused: typeof module;", "type Unused = typeof module;", "let unused: typeof module;",
    "function unused(a = module) {}", "function unused({ a = module }) {}", "const { a = module } = {};", "const [a = module] = [];", "let a; a = module;",
    "let a; a ||= module;", "let a; [a = module] = [];", "this;", "typeof this;", "Math.PI, module;", "Math.floor, module;", "Math.unknown, module;",
    "Object.keys, module;", "JSON.parse, module;", "JSON, module;", "Object, module;", "globalThis, module;", "process, module;", "Bun, module;", "console, module;",
    "console.log, module;", "undefined, module;", "NaN, module;", "Symbol.iterator, module;", "Math[\"PI\"], module;", "Math?.PI, module;",
    "const Math = 1; Math, module;", "function f(Math) { Math, module; }", "import.meta.dirname, module;", "import.meta.unknown, module;",
    "import.meta.url.length, module;", "import.meta?.url, module;", "import.meta[\"url\"], module;", "import.meta.hot, module;", "import.meta.main, module;",
    "import.meta.env.X, module;", "{ const unused = 1; module; }", "{ const unused = \"a\"; typeof module; }", "{ const unused = 1, other = 2; typeof module; }",
    "{ const unused = 1; const other = unused; typeof module; }", "{ const unused = 1; unused; typeof module; }", "{ const unused = 1; (() => unused); typeof module; }",
    "{ const unused = unknown; typeof module; }", "{ const unused = 1n; typeof module; }", "{ const unused = \"a\" + \"b\"; typeof module; }",
    "{ const unused = [1]; typeof module; }", "{ const { unused } = {}; typeof module; }", "{ typeof module; const unused = 1; }",
    "{ let first = 1; const unused = 1; typeof module; }", "{ var unused = 1; typeof module; }", "{ { const unused = 1; } typeof module; }",
    "if (unknown) { const unused = 1; typeof module; }", "if (true) { const unused = 1; typeof module; }", "{ const unused = 1; eval(\"unused\"); typeof module; }",
    "{ using unused = null; typeof module; }", "{ const unused = void 0; typeof module; }", "{ const unused = null; typeof module; }",
    "{ const unused = -1; typeof module; }", "{ const unused = !0; typeof module; }", "{ const unused = 1 + 1; typeof module; }",
    "{ const unused = `a`; typeof module; }", "{ enum Unused { A } typeof module; }", "{ function unused() {} typeof module; }", "{ class Unused {} typeof module; }",
    "import { feature } from \"bun:bundle\"; if (feature(\"X\")) { require(\"./extra.cjs\"); }",
    "import { feature } from \"bun:bundle\"; const OFF = false; if (OFF) require(\"./extra.cjs\");",
    "import { feature } from \"bun:bundle\"; feature(\"X\") && require(\"./extra.cjs\");",
    "import { feature } from \"bun:bundle\"; feature(\"X\") ? require(\"./extra.cjs\") : 0;",
    "import { feature } from \"bun:bundle\"; if (!feature(\"X\")) {} else module.exports = 1;",
    "import { feature as flag } from \"bun:bundle\"; if (flag(\"X\")) module.exports = 1;", "import { feature } from \"bun:bundle\"; typeof feature; module.exports = 1;",
    "import { feature } from \"bun:bundle\"; module.exports = 1;", "import { feature } from \"bun:bundle\"; import \"./other\"; if (feature(\"X\")) module.exports = 1;",
    "import { feature } from \"bun:bundle\"; export const a = feature(\"X\") ? 1 : 2;", "import.meta.hot.accept(module);", "import.meta.hot.dispose(() => module);",
    "import.meta.hot.accept(() => { module.exports = 1; });", "import.meta.hot.data, module;", "import.meta.hot.accept, module;", "import.meta.hot.accept(), module;",
    "import.meta.hot.data.x = module;", "import.meta.hot.unknown(module);", "if (import.meta.hot) import.meta.hot.accept(module);",
    "import.meta.hot && import.meta.hot.accept(module);", "import.meta.hot?.accept(module);", "for (var module of []) {}", "for (var exports in {}) {}",
    "for (var module = 1; false; ) {}", "for (var module; false; ) {}", "{ var { module } = {}; }", "{ var [exports] = []; }", "{ var { a: { module } } = { a: {} }; }",
    "{ var require; }", "{ var require = 1; }", "{ var __filename; }", "{ var module, other; }", "{ var other, exports; }", "{ let module; }", "{ const exports = 1; }",
    "{ function module() {} }", "{ class module {} }", "function f() { { var module; } }", "(() => { { var exports = 1; } });", "namespace N { { var module = 1; } }",
    "{ declare var module: any; }", "declare var module: any;", "var module; { var module; }", "{ { var module; } }", "if (false) { { var module; } }",
    "try { var module; } catch {}", "try {} finally { var exports; }", "do { var module; } while (false);", "if (unknown) var module;", "label: var exports;",
    "export {}; { var module; }", "import \"./y\"; { var module; }", "while (unknown) var module;", "do var module; while (unknown);", "label: var module;",
    "with (unknown) var module;", "for (;;) var module;", "for (const a of unknown) var module;", "for (const a in unknown) var module;",
    "if (unknown) {} else var module;", "if (unknown) if (unknown) var module;", "if (unknown) label: var module;", "{ var module; } var module;",
    "{ var module; } { var module; }", "function module() {} { var module; }", "{ var module; } function module() {}", "if (false) var module; { var module; }",
    "{ var module; } if (unknown) var module;", "if (unknown) { var module; } else { var module; }", "{ var [module] = []; }", "{ var { module } = {}; }",
    "{ var { a: module } = {}; }", "{ var { a: [module] } = { a: [] }; }", "{ var [...module] = []; }", "{ var { ...module } = {}; }", "{ var other, module; }",
    "switch (unknown) { default: var module; }", "try {} finally { var module; }", "{ var exports; } var module;", "var exports; { var module; }", "{ let module; }",
    "{ const module = 1; }", "{ function module() {} }", "{ class module {} }", "{ var module; module; }", "var module; { var module; module; }",
    "var module; { module; }", "{ var module = 1; }", "var module = 1; { var module = 2; }", "{ var require; }", "{ var __filename; }",
    "if (false) { var module; } { var module; }", "{ var module; } if (false) { var module; }", "class module {} ", "let module; { var other; }",
    "import.meta.hot[\"accept\"]();", "import.meta.hot[\"accept\"](() => module);", "import.meta.hot[\"dispose\"](module);", "import.meta[\"hot\"].accept(() => module);",
    "import.meta[\"hot\"][\"accept\"](() => module);", "import.meta.hot?.[\"accept\"](() => module);", "import.meta.hot[\"unknown\"], module;",
    "{ { var module; } var module; }", "{ var module; { var module; } }", "if (false) { var module; } { var module; module; }", "if (false) { var module; } module;",
    "if (false) { var module; } { module; }", "{ var module; } module;", "{ var module; } { module; }", "{ var module; } { var module; module; }",
    "if (false) { var module; } else { var module; }", "var module; { var module; (() => module)(); }",
    "var module; { var module; function f() { return module; } f(); }", "var module; { var module; } module;", "var module; { { module; } var module; }",
    "var module; for (var module = 1; module; ) break;", "for (var module = 1; module; ) break;", "if (false) { var module; } for (var module = 1; module; ) break;",
    "var module; label: var module;", "label: var module = module;", "var module; switch (unknown) { case 1: var module; case 2: module; }",
    "switch (unknown) { case 1: var module; case 2: module; }", "if (false) { var module; } switch (unknown) { case 1: var module; case 2: module; }",
    "var module; try { var module; module; } catch {}", "var module; try {} catch { var module; module; }", "var module; with (unknown) { var module; module; }",
    "var exports; { var exports; exports; }", "if (false) { var exports; } { var exports; }", "if (false) { var exports; } { var module; }",
    "function module() {} { var module; module; }", "function module() {} module;", "{ var module; } function module() {} module;",
    "var module; { var module; } { module; }", "var module; if (unknown) { var module; module; } else { module; }", "{ var module; typeof module; }",
    "var module; { var module; typeof module; }", "var module; { var module; module = 1; }", "{ var module; module = 1; }",
    "if (false) { var module; } { var module; module = 1; }", "function f(Object) { if (new Object()) {} else module.exports = 1; } f(unknown);",
    "const Set = unknown; new Set(), module;", "class Array {} new Array(1, 2), module;", "let Math = unknown; Math.PI, module;",
];

pub fn is_commonjs_to_bun_run(text: []const u8, define: *const Define): bool? {
    * = define;
    if (std.mem.indexOf(u8, text, "export ") != null || std.mem.indexOf(u8, text, "import ") != null) return false;
    if (std.mem.indexOf(u8, text, "module.exports") != null || std.mem.indexOf(u8, text, "exports.") != null) return true;
    return false;
}

pub fn is_commonjs_to_build(text: []const u8, fold: *const FoldInputs): bool {
    * = fold;
    const def = Define.with_pure_globals(true);
    return is_commonjs_to_bun_run(text, &def) ?? false;
}

fn push_if_cells(
    allocator: std.mem.Allocator,
    cells: *std.array_list.Managed(std.array_list.Managed(u8)),
    prelude: []const u8,
    expr: []const u8,
)! {
    let c1 = std.array_list.Managed(u8).init(allocator);
    errdefer c1.deinit();
    c1.appendSlice(prelude)?;
    c1.appendSlice("if (")?;
    c1.appendSlice(expr)?;
    c1.appendSlice(") module.exports = 1;")?;
    cells.append(c1)?;

    let c2 = std.array_list.Managed(u8).init(allocator);
    errdefer c2.deinit();
    c2.appendSlice(prelude)?;
    c2.appendSlice("if (")?;
    c2.appendSlice(expr)?;
    c2.appendSlice(") {} else module.exports = 1;")?;
    cells.append(c2)?;
}

pub fn write_cells(allocator: std.mem.Allocator): std.array_list.Managed(std.array_list.Managed(u8))! {
    let cells = std.array_list.Managed(std.array_list.Managed(u8)).init(allocator);
    errdefer { for (*c of cells.items) c.deinit(); cells.deinit(); }

    for (stmt of STATEMENTS) {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(stmt)?;
        cells.append(buf)?;
    }
    for (ctor of CONSTRUCTORS) {
        for (args of ARGUMENTS) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice("new ")?;
            buf.appendSlice(ctor)?;
            buf.append('(')?;
            buf.appendSlice(args)?;
            buf.appendSlice("), module;")?;
            cells.append(buf)?;
        }
    }
    for (place of PLACES) {
        for (text of EVIDENCE) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(place.before)?;
            buf.appendSlice(text)?;
            buf.appendSlice(place.behind)?;
            cells.append(buf)?;
        }
    }
    for (body of BODIES) {
        for (cond of CONDITIONS) {
            let buf = std.array_list.Managed(u8).init(allocator);
            errdefer buf.deinit();
            buf.appendSlice(body.before)?;
            buf.appendSlice(cond)?;
            buf.appendSlice(body.behind)?;
            cells.append(buf)?;
        }
    }
    for (expr of EXPRESSIONS) push_if_cells(allocator, *cells, "", expr)?;

    let expr_buf = std.array_list.Managed(u8).init(allocator);
    defer expr_buf.deinit();
    for (ctor of CONSTRUCTORS) {
        for (args of ARGUMENTS) {
            expr_buf.clearRetainingCapacity();
            expr_buf.appendSlice("new ")?;
            expr_buf.appendSlice(ctor)?;
            expr_buf.append('(')?;
            expr_buf.appendSlice(args)?;
            expr_buf.append(')')?;
            push_if_cells(allocator, *cells, "", expr_buf.items)?;
        }
    }
    let pre_buf = std.array_list.Managed(u8).init(allocator);
    defer pre_buf.deinit();
    for (left of OPERANDS) {
        push_if_cells(allocator, *cells, left.prelude, left.operand)?;
        for (op of UNARY) {
            expr_buf.clearRetainingCapacity();
            expr_buf.appendSlice(op)?;
            expr_buf.appendSlice(left.operand)?;
            push_if_cells(allocator, *cells, left.prelude, expr_buf.items)?;
        }
        for (right of OPERANDS) {
            pre_buf.clearRetainingCapacity();
            pre_buf.appendSlice(left.prelude)?;
            if (!std.mem.eql(u8, left.prelude, right.prelude)) pre_buf.appendSlice(right.prelude)?;
            for (op of BINARY) {
                expr_buf.clearRetainingCapacity();
                expr_buf.appendSlice(left.operand)?;
                expr_buf.append(' ')?;
                expr_buf.appendSlice(op)?;
                expr_buf.append(' ')?;
                expr_buf.appendSlice(right.operand)?;
                push_if_cells(allocator, *cells, pre_buf.items, expr_buf.items)?;
            }
        }
    }
    return cells;
}

pub fn find_partings(allocator: std.mem.Allocator, cells: []const std.array_list.Managed(u8)): PartingsResult! {
    const define = Define.with_pure_globals(true);
    const variants: [3]BuildVariant = [
        BuildVariant{ name: "in place", runs_in_place: true, minifies_syntax: false },
        BuildVariant{ name: "executable", runs_in_place: false, minifies_syntax: false },
        BuildVariant{ name: "--minify-syntax", runs_in_place: false, minifies_syntax: true },
    ];
    let result = PartingsResult.init(allocator);
    for (cell of cells) {
        const text = cell.items;
        const maybe_cjs = is_commonjs_to_bun_run(text, &define);
        if (maybe_cjs == null) {
            result.refused += 1;
            continue;
        }
        const is_cjs = maybe_cjs.?;
        for (v of variants) {
            const fold = FoldInputs{ platform: PLATFORM_LINUX, runs_in_place: v.runs_in_place, minifies_syntax: v.minifies_syntax };
            if (is_commonjs_to_build(text, &fold) != is_cjs) {
                const format = if (is_cjs) "CommonJS" else "an ES module";
                let msg = std.array_list.Managed(u8).init(allocator);
                errdefer msg.deinit();
                msg.appendSlice(format)?;
                msg.appendSlice(" to bun run, not to the build (")?;
                msg.appendSlice(v.name)?;
                msg.appendSlice("): ")?;
                msg.appendSlice(text)?;
                result.partings.append(msg)?;
            }
        }
    }
    return result;
}
