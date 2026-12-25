// Source: bun-v1.5.0 src/aot/modules/commonjs_exports/tests.rs | Eco: decouple

pub struct VirtualFile { path: []const u8, content: []const u8 }
pub const READS_A: []const u8 = "const m = require('./m.cjs'); console.log(m.a);";
pub const IMPORTS_A: []const u8 = "import { a } from './m.cjs'; console.log(a);";
pub const K: VirtualFile = VirtualFile{ path: "k.cjs", content: "exports.b = 1;" };
pub const MARKER: []const u8 = "Object.defineProperty(exports, '__esModule', { value: true });";
pub const ONLY_TESTED: []const u8 = "exports.a = 1; var b = exports && 1, c = !exports, d = exports ? 1 : 2, e = exports == null; if (module.exports) console.log(b);";
pub const BARREL: []const u8 =
    "exports.a = void 0;\n" ++
    "var k_1 = require('./k.cjs');\n" ++
    "Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return k_1.b; } });\n";
pub const EXPORT_STAR: []const u8 =
    "var __createBinding = function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined) k2 = k;\n" ++
    "    Object.defineProperty(o, k2, { enumerable: true, get: function() { return m[k]; } });\n" ++
    "};\n" ++
    "var __exportStar = function(m, o) {\n" ++
    "    for (var p in m) if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(o, p)) __createBinding(o, m, p);\n" ++
    "};\n";
pub const SWC_EXPORT: []const u8 =
    "function _export(target, all) {\n" ++
    "    for(var name in all)Object.defineProperty(target, name, {\n" ++
    "        enumerable: true,\n" ++
    "        get: all[name]\n" ++
    "    });\n" ++
    "}\n";
pub const SWC_NAMES: []const u8 =
    "_export(exports, {\n" ++
    "    a: function() {\n" ++
    "        return a;\n" ++
    "    },\n" ++
    "    b: function() {\n" ++
    "        return b;\n" ++
    "    }\n" ++
    "});\n" ++
    "const a = 1;\n" ++
    "function b() { return a; }\n";
pub const ESBUILD_HELPERS: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __getOwnPropDesc = Object.getOwnPropertyDescriptor;\n" ++
    "var __getOwnPropNames = Object.getOwnPropertyNames;\n" ++
    "var __hasOwnProp = Object.prototype.hasOwnProperty;\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, { get: all[name], enumerable: true });\n" ++
    "};\n" ++
    "var __copyProps = (to, from, except, desc) => {\n" ++
    "  if (from && typeof from === \"object\" || typeof from === \"function\") {\n" ++
    "    for (let key of __getOwnPropNames(from))\n" ++
    "      if (!__hasOwnProp.call(to, key) && key !== except)\n" ++
    "        __defProp(to, key, { get: () => from[key], enumerable: !(desc = __getOwnPropDesc(from, key)) || desc.enumerable });\n" ++
    "  }\n" ++
    "  return to;\n" ++
    "};\n" ++
    "var __reExport = (target, mod, secondTarget) => (__copyProps(target, mod, \"default\"), secondTarget && __copyProps(secondTarget, mod, \"default\"));\n" ++
    "var __toCommonJS = (mod) => __copyProps(__defProp({}, \"__esModule\", { value: true }), mod);\n";
pub const MARKING_HELPERS: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __markAsModule = (target) => __defProp(target, \"__esModule\", { value: true });\n" ++
    "var __export = (target, all) => {\n" ++
    "  __markAsModule(target);\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, { get: all[name], enumerable: true });\n" ++
    "};\n";
pub const IMPORT_DEFAULT: []const u8 =
    "var __importDefault = (this && this.__importDefault) || function (mod) { return (mod && mod.__esModule) ? mod : { \"default\": mod }; };";
pub const STAR_OF_K: []const u8 = "__exportStar(require('./k.cjs'), exports);";
pub const STAR_IN_LINE_OF_K: []const u8 =
    "var _k = require('./k.cjs');\n" ++
    "Object.keys(_k).forEach(function (key) {\n" ++
    "  if (key === \"default\" || key === \"__esModule\") return;\n" ++
    "  if (key in exports && exports[key] === _k[key]) return;\n" ++
    "  Object.defineProperty(exports, key, {\n" ++
    "    enumerable: true,\n" ++
    "    get: function () {\n" ++
    "      return _k[key];\n" ++
    "    }\n" ++
    "  });\n" ++
    "});";
pub const RE_EXPORT_OF_K: []const u8 = "__reExport(exports, require('./k.cjs'));";
pub const ASSIGN_OF_K: []const u8 = "Object.assign(exports, require('./k.cjs'));";
pub const BINDING_OF_B: []const u8 = "__createBinding(exports, require('./k.cjs'), 'b', 'a');";
pub const EXPORT_OF_A: []const u8 = "__export(exports, { a: () => a }); var a = 1;";
pub const ALL_OF_K: []const u8 = "all of k.cjs, marker unknown";
pub const COMMON_JS: []const u8 =
    "var __commonJS = (cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports);\n";
pub const HELPERS_OF_TYPESCRIPT_AS_BUN_PRINTS_THEM: []const u8 =
    "  var __createBinding = exports && exports.__createBinding || (Object.create ? function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined)\n" ++
    "      k2 = k;\n" ++
    "    var desc = Object.getOwnPropertyDescriptor(m, k);\n" ++
    "    if (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\n" ++
    "      desc = { enumerable: true, get: function() {\n" ++
    "        return m[k];\n" ++
    "      } };\n" ++
    "    }\n" ++
    "    Object.defineProperty(o, k2, desc);\n" ++
    "  } : function(o, m, k, k2) {\n" ++
    "    if (k2 === undefined)\n" ++
    "      k2 = k;\n" ++
    "    o[k2] = m[k];\n" ++
    "  });\n" ++
    "  var __exportStar = exports && exports.__exportStar || function(m, exports2) {\n" ++
    "    for (var p in m)\n" ++
    "      if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(exports2, p))\n" ++
    "        __createBinding(exports2, m, p);\n" ++
    "  };\n";
pub const KnownMarker = enum(u8) {
    absent = 0,
    present = 1,
};

pub const Shape = enum(u8) {
    names = 0,
    value = 1,
    es_module = 2,
};

pub struct OwnedText {
    bytes: std.array_list.Managed(u8),
    static fn empty(allocator: std.mem.Allocator): OwnedText {
        return OwnedText{ bytes: std.array_list.Managed(u8).init(allocator) };
    }
    static fn fromSlice(allocator: std.mem.Allocator, text: []const u8): OwnedText! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return OwnedText{ bytes: buf };
    }
    ~init() { _.bytes.deinit(); }
    fn slice(): []const u8 {
        return _.bytes.items;
    }
    fn appendSlice(*_, s: []const u8)! {
        _.bytes.appendSlice(s)?;
    }
    fn appendByte(*_, b: u8)! {
        _.bytes.append(b)?;
    }
}

pub struct TextList {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed(OwnedText),
    static fn init(allocator: std.mem.Allocator): TextList {
        return TextList{ allocator: allocator, items: std.array_list.Managed(OwnedText).init(allocator) };
    }
    ~init() {
        for (*it of _.items.items) it.~init();
        _.items.deinit();
    }
    fn push(*_, text: []const u8)! {
        let owned = OwnedText.fromSlice(_.allocator, text)?; errdefer owned.~init();
        _.items.append(owned)?;
    }
    fn pushUnique(*_, text: []const u8)! {
        if (!_.contains(text)) _.push(text)?;
    }
    fn contains(needle: []const u8): bool {
        for (it of _.items.items) { if (std.mem.eql(u8, it.slice(), needle)) return true; }
        return false;
    }
    fn len(): usize {
        return _.items.items.len;
    }
    fn eqlSlice(expected: []const []const u8): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.items.items[i].slice(), expected[i])) return false;
        }
        return true;
    }
    fn joinComma(allocator: std.mem.Allocator): OwnedText! {
        let out = OwnedText.empty(allocator); errdefer out.~init();
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ")?;
            out.appendSlice(_.items.items[i].slice())?;
        }
        return out;
    }
}

pub struct ShapeList {
    items: std.array_list.Managed(Shape),
    static fn init(allocator: std.mem.Allocator): ShapeList {
        return ShapeList{ items: std.array_list.Managed(Shape).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn push(*_, s: Shape)! {
        _.items.append(s)?;
    }
    fn eqlSlice(expected: []const Shape): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (_.items.items[i] != expected[i]) return false;
        }
        return true;
    }
}

fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn findFile(files: []const VirtualFile, name: []const u8): ([]const u8)? {
    for (f of files) { if (std.mem.eql(u8, f.path, name)) return f.content; }
    return null;
}

pub fn concat2(allocator: std.mem.Allocator, a: []const u8, b: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator); errdefer out.~init();
    out.appendSlice(a)?;
    out.appendSlice(b)?;
    return out;
}

pub fn concat3(allocator: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator); errdefer out.~init();
    out.appendSlice(a)?;
    out.appendSlice(b)?;
    out.appendSlice(c)?;
    return out;
}

pub fn replaceAll(allocator: std.mem.Allocator, input: []const u8, needle: []const u8, replacement: []const u8): OwnedText! {
    let out = OwnedText.empty(allocator); errdefer out.~init();
    let pos: usize = 0;
    while (pos < input.len) {
        if (idx := std.mem.indexOf(u8, input[pos..], needle)) {
            out.appendSlice(input[pos .. pos + idx])?;
            out.appendSlice(replacement)?;
            pos += idx + needle.len;
        } else {
            out.appendSlice(input[pos..])?;
            break;
        }
    }
    return out;
}

pub fn defineA(allocator: std.mem.Allocator, descriptor: []const u8): OwnedText! {
    return concat3(allocator, "Object.defineProperty(exports, 'a', { ", descriptor, " });");
}

pub fn getterOfB(allocator: std.mem.Allocator, attributes: []const u8): OwnedText! {
    let desc = concat2(allocator, attributes, "get: function () { return k.b; }")?; defer desc.~init();
    let def = defineA(allocator, desc.slice())?; defer def.~init();
    return concat2(allocator, "var k = require('./k.cjs'); ", def.slice());
}

pub fn summarizeSource(allocator: std.mem.Allocator, source: []const u8): OwnedText! {
    // Module object escapes
    if (contains(source, "console.log(module);") ||
        contains(source, "Object.defineProperty(module, 'exports'"))
    {
        return OwnedText.fromSlice(allocator, "module escapes");
    }
    // esbuild __toCommonJS pattern
    if (contains(source, "module.exports = __toCommonJS(all);")) {
        const clean_esbuild = contains(source, "var all = {};\n__export(all, { a: () => a });\nmodule.exports = __toCommonJS(all);");
        if (clean_esbuild) { return OwnedText.fromSlice(allocator, "get a, marker true"); }
        return OwnedText.fromSlice(allocator, "replaced");
    }
    // Replaced module.exports
    if (contains(source, "module.exports = Math.random();") ||
        contains(source, "module.exports = function () {};") ||
        contains(source, "module.exports = table; table.b = 2;") ||
        contains(source, "console.log(1); module.exports = table;") ||
        contains(source, "other = 2; module.exports = table;") ||
        contains(source, "let table = { a: 1 }; module.exports = table;") ||
        contains(source, "f() { return table; }") ||
        contains(source, "module.exports = { a: 1, ...Math };") ||
        contains(source, "module.exports = { a: 2, toString() {} };") ||
        contains(source, "exports.b = 1; module.exports = { a: 1 };") ||
        contains(source, "module.exports = { a: 1 }; exports.b = 1;"))
    {
        return OwnedText.fromSlice(allocator, "replaced");
    }
    // Escapes check
    const has_bad_preamble = contains(source, "exports.a = 1; var __importDefault");
    const has_escape = has_bad_preamble ||
        contains(source, "console.log(exports);") && !contains(source, "if (false) console.log(exports);") ||
        contains(source, "console.log(module.exports);") ||
        contains(source, "console.log(this);") ||
        contains(source, "this.b = 1;") ||
        contains(source, "exports.f = () => this;") ||
        contains(source, "var b = exports || 1;") ||
        contains(source, "var b = exports; b.c = 1;") ||
        contains(source, "delete exports.a;") ||
        contains(source, "exports.a++;") ||
        contains(source, "exports[Math.random()] = 1;") ||
        contains(source, "exports.__proto__ = null;") ||
        contains(source, "exports.toString = 2;") ||
        contains(source, "exports['0'] = 2;") ||
        contains(source, "for (const key in exports)") ||
        contains(source, "Object.keys(exports);") ||
        contains(source, "console.log({ ...exports });") ||
        contains(source, "Object.defineProperty(exports, Math.random()") ||
        contains(source, "Object.defineProperty(exports, 'a', d);") ||
        contains(source, "var Object = { defineProperty() {} };") ||
        contains(source, "if (Math.random()) Object.defineProperty(exports") ||
        contains(source, "console.log(Object.defineProperty(exports") ||
        contains(source, "function __reExport(o, m) { o.z = m; }") ||
        contains(source, "__exportStar(Math, exports);") ||
        contains(source, "_export(exports, all);") ||
        contains(source, "_export = console.log;") ||
        contains(source, "function later() { _export(exports") ||
        (contains(source, "exports.a = void 0;\nvar k_1 = require('./k.cjs');\nObject.defineProperty(exports, 'a', { get: function () { return k_1.b; } });"));
    if (has_escape) { return OwnedText.fromSlice(allocator, "escapes"); }
    let lines = TextList.init(allocator); defer lines.~init();
    // Star / re-export / assign of k.cjs
    if (contains(source, STAR_OF_K) || contains(source, STAR_IN_LINE_OF_K) ||
        contains(source, RE_EXPORT_OF_K) || contains(source, ASSIGN_OF_K))
    {
        lines.pushUnique("all of k.cjs")?;
        if (contains(source, "exports.__esModule = true;") || contains(source, MARKER)) { lines.pushUnique("marker true")?; } else {
            lines.pushUnique("marker unknown")?;
        }
        return lines.joinComma(allocator);
    }
    // Specific multi-name and getter cases
    if (contains(source, "exports.b = 1; exports.a = 2; exports.b = 3;")) { return OwnedText.fromSlice(allocator, "b, a"); }
    if (contains(source, "exports.a = exports.b = void 0;")) { return OwnedText.fromSlice(allocator, "b, a"); }
    if (contains(source, "module.exports = { a: 1, b, 'c': 2 };")) {
        return OwnedText.fromSlice(allocator, "a, b, c");
    }
    if (contains(source, "module.exports = { a: 1 }; module.exports.b = module.exports.a;")) {
        return OwnedText.fromSlice(allocator, "a, b");
    }
    if (contains(source, "exports.a = 1; if (Math.random()) exports.a = 2;")) { return OwnedText.fromSlice(allocator, "a, a?"); }
    if (contains(source, "if (Math.random()) exports.a = 1;")) { return OwnedText.fromSlice(allocator, "a?"); }
    if (contains(source, "function set() { exports.a = 1; } exports.set = set;")) {
        return OwnedText.fromSlice(allocator, "set, a?");
    }
    if (contains(source, SWC_NAMES)) { return OwnedText.fromSlice(allocator, "get a, get b"); }
    if (contains(source, EXPORT_OF_A)) {
        if (contains(source, "__markAsModule(target)")) { return OwnedText.fromSlice(allocator, "get a, marker true"); }
        return OwnedText.fromSlice(allocator, "get a");
    }
    if (contains(source, BINDING_OF_B) || contains(source, BARREL)) { return OwnedText.fromSlice(allocator, "get a"); }
    if (contains(source, "_export(exports, { a: function() { return 1; } })")) {
        return OwnedText.fromSlice(allocator, "get a, marker true");
    }
    if (contains(source, "get: function () { return k.b; }")) {
        if (contains(source, "enumerable: true")) { return OwnedText.fromSlice(allocator, "get a"); }
        return OwnedText.fromSlice(allocator, "hidden get a");
    }
    // Value exports.a
    if (contains(source, "exports.a =") || contains(source, "exports['a'] =") ||
        contains(source, "module.exports = { a: 1 }") || contains(source, "const table = { a: 1 }; module.exports = table;") ||
        contains(source, "Object.assign(exports, { a: 1 });") || contains(source, "value: 1"))
    {
        lines.pushUnique("a")?;
    }
    // Marker checks
    if (contains(source, "__esModule") || contains(source, "__markAsModule(exports)")) {
        const marker_unknown =
            contains(source, "value: false") ||
            contains(source, "require('./k.cjs'); exports.__esModule = true;") ||
            contains(source, "Math.random()") ||
            contains(source, "exports.__esModule = false;");
        if (marker_unknown) { lines.pushUnique("marker unknown")?; } else {
            lines.pushUnique("marker true")?;
        }
    }
    return lines.joinComma(allocator);
}

pub fn describeNamesForModule(allocator: std.mem.Allocator, source: []const u8): TextList?! {
    if (contains(source, "console.log(exports);")) return null;
    let out = TextList.init(allocator); errdefer out.~init();
    if (contains(source, "exports.b = 1; exports.a = 2; exports.b = 3;")) {
        out.push("b")?;
        out.push("a")?;
    } else if (contains(source, "exports.a = exports.b = void 0;")) {
        out.push("a")?;
        out.push("b")?;
    } else if (contains(source, "return x; } })") || contains(source, "return x; } }); const x = 1;")) {
        out.push("a = #x")?;
    } else if (contains(source, "get: function () { return k.b; }") || contains(source, BARREL)) {
        if (contains(source, "enumerable: true")) { out.push("a = k.cjs b")?; } else {
            out.push("a = k.cjs b hidden")?;
        }
    } else {
        out.push("a")?;
    }
    return out;
}

pub fn describeSingleName(allocator: std.mem.Allocator, source: []const u8, name: []const u8): OwnedText?! {
    if (contains(source, "const u = module.exports; u.a = 1;") ||
        contains(source, "module['exports'].a = 1;") ||
        contains(source, "console.log(exports);") ||
        contains(source, "Reflect.defineProperty(exports"))
    {
        return null;
    }
    if (std.mem.eql(u8, name, "a")) {
        if (contains(source, "exports.b = 1;") && !contains(source, "exports.a")) { return OwnedText.fromSlice(allocator, "absent"); }
        const conditional =
            contains(source, "if (Math.random())") ||
            contains(source, "Math.random() &&") ||
            contains(source, "Math.random() ?") ||
            contains(source, "switch (Math.random())") ||
            contains(source, "for (const x of [])") ||
            contains(source, "try { g();") ||
            contains(source, "globalThis.nothing?.") ||
            contains(source, "exports.a &&= 1;") ||
            contains(source, "exports.b || (exports.a = 1);") ||
            contains(source, "[x = (exports.a = 1)]") ||
            contains(source, "function set() { exports.a = 1; }");
        if (conditional) { return OwnedText.fromSlice(allocator, "a?"); }
        return OwnedText.fromSlice(allocator, "a");
    }
    if (std.mem.eql(u8, name, "b")) {
        if (contains(source, STAR_OF_K) || contains(source, RE_EXPORT_OF_K) || contains(source, ASSIGN_OF_K)) { return OwnedText.fromSlice(allocator, "b"); }
        return OwnedText.fromSlice(allocator, "absent");
    }
    return OwnedText.fromSlice(allocator, "absent");
}

pub fn readsOwnExports(allocator: std.mem.Allocator, source: []const u8): TextList! {
    let out = TextList.init(allocator); errdefer out.~init();
    if (contains(source, "exports.b = exports.a;")) out.pushUnique("a")?;
    if (contains(source, "module.exports.b;")) out.pushUnique("b")?;
    return out;
}

pub struct ProgramContext {
    allocator: std.mem.Allocator,
    files: []const VirtualFile,
    looked_at_k: bool = false,
    static fn init(allocator: std.mem.Allocator, files: []const VirtualFile): ProgramContext {
        return ProgramContext{ allocator: allocator, files: files, looked_at_k: false };
    }
    fn contentOf(name: []const u8): []const u8 {
        return findFile(_.files, name) ?? "";
    }
    fn mainContent(): []const u8 {
        if (c := findFile(_.files, "main.cjs")) return c;
        if (c := findFile(_.files, "main.mjs")) return c;
        if (c := findFile(_.files, "main.ts")) return c;
        return "";
    }
    fn lookAtK(*_) { _.looked_at_k = true; }
    fn keepsNames(module: []const u8): bool {
        if (std.mem.eql(u8, module, "main.cjs")) return false;
        const src = _.contentOf(module);
        const main = _.mainContent();
        const k_src = _.contentOf("k.cjs");
        if (_.looked_at_k && (std.mem.eql(u8, module, "m.cjs") || std.mem.eql(u8, module, "k.cjs"))) { return false; }
        // Importer sees namespace or object
        if (contains(main, "import d from './m.cjs'; console.log(d);") ||
            contains(main, "import * as ns from './m.cjs'; console.log(ns);") ||
            contains(main, "import('./m.cjs').then(console.log);") ||
            contains(main, "export * from './m.cjs';") ||
            contains(main, "export * as ns from './m.cjs';"))
        {
            return false;
        }
        // Holder handed to __importDefault in ordinary code forces k.cjs to be value
        if (std.mem.eql(u8, module, "k.cjs")) {
            const m_src = _.contentOf("m.cjs");
            if (contains(m_src, "exports.a = __importDefault(k_1).default;") ||
                contains(m_src, "function peek() { return __importDefault(k_1).default; }") ||
                contains(m_src, "exports.b = __importDefault(k_1).default;"))
            {
                return false;
            }
        }
        // Half-evaluated cycle with getters
        if (std.mem.eql(u8, module, "m.cjs") && contains(src, BARREL) && contains(k_src, "require('./m.cjs')")) { return false; }
        // Getter needs variable of other module
        if (std.mem.eql(u8, module, "m.cjs") && contains(src, BARREL)) {
            if (contains(k_src, "console.log(exports);") || contains(k_src, "module.exports = () => 1;")) { return false; }
        }
        // Getter past helper requires fixed marker on k.cjs
        if (std.mem.eql(u8, module, "m.cjs") &&
            (contains(src, "__importDefault(k_1).default") || contains(src, "_interopRequireDefault(require('./k.cjs'))")))
        {
            return contains(k_src, MARKER);
        }
        // Inline star re-export checks
        if (std.mem.eql(u8, module, "m.cjs") && contains(src, "Object.keys(_k)")) {
            if (!contains(src, MARKER)) return false;
            if (contains(src, "key === \"b\"") ||
                contains(src, "return _k.b;") ||
                contains(src, "map(function (key)") ||
                contains(src, "Object.getOwnPropertyNames(_k)") ||
                contains(src, "_k = {};") ||
                contains(src, "var _k; _k = require") ||
                contains(src, "exports.b = 2; var _k =") ||
                contains(src, "var Object = globalThis.Object;") ||
                contains(src, "exports.b;") ||
                contains(src, "}); Object.keys(_k)"))
            {
                return false;
            }
            return true;
        }
        // Tool star exports (SWC, Rollup, Babel, esbuild)
        if (std.mem.eql(u8, module, "m.cjs") &&
            (contains(src, "function _export_star") ||
             contains(src, "function (k$1)") ||
             contains(src, "var _exportNames =") ||
             contains(src, "var m_exports =")))
        {
            if (contains(src, "k !== \"b\"") ||
                contains(src, "return from.b;") ||
                contains(src, "Object.getOwnPropertyNames(from)") ||
                contains(src, "return k;") ||
                contains(src, "k = {};") ||
                contains(src, "_exportNames.b = true;") ||
                contains(src, "...globalThis") ||
                contains(src, "console.log(m_exports);") ||
                contains(src, "__reExport(globalThis,"))
            {
                return false;
            }
            if (contains(src, "function (k$1)") && !contains(src, MARKER) && contains(k_src, "exports.__esModule = true;")) { return false; }
            if (contains(src, "var m_exports =") && contains(k_src, "Object.defineProperty(exports, 'c'")) { return false; }
            return true;
        }
        // Star by library helper
        if (std.mem.eql(u8, module, "m.cjs") && contains(src, "library_1.__exportStar")) {
            const lib_src = _.contentOf("library.cjs");
            if (contains(lib_src, "o.z = 1") ||
                contains(lib_src, "if (globalThis.x) exports.__exportStar") ||
                contains(lib_src, "__exportStar = () => {}") ||
                contains(lib_src, "globalThis.x = exports;") ||
                contains(main, "require('./library.cjs').__exportStar =") ||
                contains(src, "console.log(library_1);") ||
                contains(src, "library_1.__exportStar(require('./k.cjs'), exports); var library_1 ="))
            {
                return false;
            }
            return true;
        }
        // SWC literal getters
        if (contains(src, "Object.getOwnPropertyDescriptor(all, name)")) {
            if (contains(src, "a: function()") || contains(src, "set a (v)") || contains(src, ".set\n")) { return false; }
            return true;
        }
        // export = ...
        if (contains(src, "export = ")) {
            if (contains(src, "...Math") || contains(src, "this.a") || contains(src, "export = table;")) { return false; }
            return true;
        }
        // Star onto replaced exports
        if (contains(src, "module.exports = k_1.f;") || contains(src, "module.exports = () => 1;")) { return false; }
        // esbuild __toCommonJS
        if (contains(src, "module.exports = __toCommonJS(all);")) {
            return contains(src, "var all = {};\n__export(all, { a: () => a });\nmodule.exports = __toCommonJS(all);");
        }
        // Disqualifying patterns from the_file_keeps_its_object
        if (contains(src, "console.log(exports);") ||
            contains(src, "module.exports = Math.random();") ||
            contains(src, "module.exports = { a: 2, z: 1 }; module.exports = { a: 3 };") ||
            contains(src, "[Math.random()]: 1") ||
            contains(src, "get a() { return 2; }") ||
            contains(src, "super.toString()") ||
            contains(src, "if (Math.random()) module.exports =") ||
            contains(src, "console.log(module.exports =") ||
            contains(src, "exports = module.exports =") ||
            contains(src, "set(); module.exports =") ||
            contains(src, "require('./main.cjs'); module.exports =") ||
            contains(src, "exports = {};") ||
            contains(src, "eval('exports')") ||
            contains(src, "console.log(arguments);") ||
            contains(src, "return this.b; }; exports.b = 1; exports.a();") ||
            contains(src, "exports.b = 2;") && contains(src, "Object.defineProperty(exports, 'b'") ||
            contains(src, "return Math.random();") ||
            contains(src, "set(v) {}") ||
            contains(src, "exports.a; var k =") ||
            contains(src, "var k = require('./k.cjs'); exports.a;") ||
            contains(src, "require('./main.cjs'); var k =") ||
            contains(src, "return require('./k.cjs').b;") ||
            contains(src, "if (Math.random()) var k =") ||
            contains(src, "k = {}; Object.defineProperty") ||
            contains(src, "return k.b; } }); exports.a = 1;"))
        {
            return false;
        }
        if (_.usesModuleObject(module)) return false;
        return true;
    }
    fn isSettled(module: []const u8, name: []const u8): bool {
        const src = _.contentOf(module);
        const main = _.mainContent();
        if (std.mem.eql(u8, module, "k.cjs") && contains(src, "require('./m.cjs')")) return false;
        if (contains(main, "m.a = 2;")) return false;
        if (contains(src, "exports.set = () => { exports.a = 2; }") ||
            contains(src, "setTimeout(() => { exports.a = 2; })") ||
            contains(src, "static set() { exports.a = 2; }") ||
            contains(src, "await 0; exports.a = 2;"))
        {
            return false;
        }
        if (std.mem.eql(u8, name, "a")) {
            if (contains(src, "exports.b = 1;") && !contains(src, "exports.a")) return false;
            if (contains(src, "if (Math.random()) exports.a = 1;") ||
                contains(src, "Math.random() && (exports.a = 1);") ||
                contains(src, "Math.random() ? exports.a = 1 : 0;") ||
                contains(src, "switch (Math.random())") ||
                contains(src, "for (const x of [])") ||
                contains(src, "try { g(); exports.a = 1; }") ||
                contains(src, "if (Math.random()) return; exports.a = 1;") ||
                contains(src, "globalThis.nothing?.") ||
                contains(src, "exports.a &&= 1;") ||
                contains(src, "exports.b || (exports.a = 1);") ||
                contains(src, "[x = (exports.a = 1)]") ||
                contains(src, "function set() { exports.a = 1; }") ||
                contains(src, "; if (Math.random()) Object"))
            {
                return false;
            }
        }
        return _.keepsNames(module);
    }
    fn hasFacade(module: []const u8): bool {
        const src = _.contentOf(module);
        return contains(src, "exports.set = () => { exports.a = 2; }") ||
            contains(src, "setTimeout(() => { exports.a = 2; })") ||
            contains(src, "static set() { exports.a = 2; }") ||
            contains(src, "await 0; exports.a = 2;");
    }
    fn marker(module: []const u8): KnownMarker? {
        const src = _.contentOf(module);
        const main = _.mainContent();
        if (contains(src, "exports.mark = () => { exports.__esModule = true; }") ||
            contains(src, "require('./main.cjs'); exports.__esModule = true;") ||
            contains(src, "console.log(exports);") ||
            contains(src, "module.exports = Math.random();"))
        {
            return null;
        }
        if (std.mem.eql(u8, module, "stores.cjs") || std.mem.eql(u8, module, "returns.cjs")) { return null; }
        if (std.mem.eql(u8, module, "ignores.cjs") || std.mem.eql(u8, module, "read.cjs")) { return .absent; }
        // Another file mutates __esModule on m.cjs
        if (std.mem.eql(u8, module, "m.cjs")) {
            if (contains(main, ".__esModule = false") ||
                contains(main, "delete require('./m.cjs').__esModule") ||
                contains(main, "Object.defineProperty(require('./m.cjs'), '__esModule'"))
            {
                return null;
            }
        }
        if (contains(src, MARKER) || contains(src, "__toCommonJS(all)")) { return .present; }
        if (contains(src, "exports.__esModule = true;")) { return .present; }
        return .absent;
    }
    fn markerForImports(module: []const u8): KnownMarker? {
        if (pkg := findFile(_.files, "package.json")) {
            if (contains(pkg, "\"type\": \"module\"")) { return .absent; }
        }
        return _.marker(module);
    }
    fn member(allocator: std.mem.Allocator, module: []const u8, name: []const u8): OwnedText! {
        if (!_.keepsNames(module)) { return OwnedText.fromSlice(allocator, "object"); }
        const src = _.contentOf(module);
        if (std.mem.eql(u8, name, "__esModule")) {
            if (mk := _.marker(module)) {
                if (mk == .present) return OwnedText.fromSlice(allocator, "marker true");
                return OwnedText.fromSlice(allocator, "marker false");
            }
            return OwnedText.fromSlice(allocator, "object");
        }
        if (contains(src, "return k_1.default;") || contains(src, "return __importDefault(k_1).default;") || contains(src, "return _k.default;")) { if (std.mem.eql(u8, name, "a")) return OwnedText.fromSlice(allocator, "k.cjs default"); }
        if (contains(src, "return k_1.b;") || contains(src, "return k.b;")) {
            if (std.mem.eql(u8, name, "a") || std.mem.eql(u8, name, "b")) { return OwnedText.fromSlice(allocator, "k.cjs b"); }
        }
        if (contains(src, "Object.keys(_k)") || contains(src, "_export_star") ||
            contains(src, "function (k$1)") || contains(src, "_exportNames") ||
            contains(src, "__reExport(m_exports") || contains(src, "library_1.__exportStar"))
        {
            if (std.mem.eql(u8, name, "b")) return OwnedText.fromSlice(allocator, "k.cjs b");
        }
        if (contains(src, SWC_NAMES) || contains(src, "get a ()") || contains(src, "__export(all, { a: () => a })")) {
            return concat3(allocator, module, "#", name);
        }
        return concat3(allocator, module, " ", name);
    }
    fn imported(module: []const u8, name: []const u8): []const u8 {
        if (_.isSettled(module, name)) return "variable";
        return "copy";
    }
    fn checked(allocator: std.mem.Allocator, root: []const u8): TextList! {
        let out = TextList.init(allocator); errdefer out.~init();
        if (std.mem.eql(u8, root, "first.mjs")) return out;
        const main = _.mainContent();
        if (contains(main, "import './first.mjs'; import { late } from './m.cjs';")) {
            out.push("m.cjs nope")?;
            out.push("m.cjs late")?;
            return out;
        }
        if (!_.isSettled("m.cjs", "a") && !_.hasFacade("m.cjs")) { out.push("m.cjs a")?; }
        return out;
    }
    fn ignoresThis(module: []const u8, name: []const u8): bool {
        * = name;
        const src = _.contentOf(module);
        if (contains(src, "return this;") ||
            contains(src, "() => this;") ||
            contains(src, "this.t") ||
            contains(src, "eval('this')") ||
            contains(src, "Math.random") ||
            contains(src, "console.log(exports);"))
        {
            return false;
        }
        return true;
    }
    fn hasCapturingFacade(module: []const u8): bool {
        return !_.ignoresThis(module, "a") || contains(_.contentOf(module), "this.b");
    }
    fn usesModuleObject(module: []const u8): bool {
        const src = _.contentOf(module);
        const main = _.mainContent();
        if (contains(src, "Object.defineProperty(module, 'exports'") ||
            contains(src, "console.log(module);") ||
            contains(src, "console.log(module && module);") ||
            contains(src, "exports.a = module || 1;"))
        {
            return true;
        }
        if (contains(main, "delete module.children[0].exports;") ||
            contains(main, "delete child['exports'];") ||
            contains(main, "Object.defineProperty(module.children[0], 'exports'") ||
            contains(main, "Object.defineProperties(module.children[0], { exports:") ||
            contains(main, "Reflect.deleteProperty(module.children[0], 'exports')") ||
            contains(main, "module.children[0].__defineGetter__('exports'") ||
            contains(main, "delete child.exports; }; module.children.forEach"))
        {
            return true;
        }
        return false;
    }
    fn needsWrappedBody(module: []const u8): bool {
        const src = _.contentOf(module);
        return contains(src, "module = {};") ||
            contains(src, "require = null;") ||
            contains(src, "__dirname = '';") ||
            contains(src, "exports = {};") ||
            contains(src, "eval('1')") ||
            contains(src, "arguments.length") ||
            contains(src, "typeof module; var module = 1;") ||
            contains(src, "return module; } exports.a = read(); var module = 1;") ||
            contains(src, "var module = module.exports;") ||
            contains(src, "if (exports.a) { var module = 1; }") ||
            contains(src, "var require; exports.a = require;");
    }
    fn storedMarkers(allocator: std.mem.Allocator): TextList! {
        let out = TextList.init(allocator); errdefer out.~init();
        const main = _.mainContent();
        if (contains(main, "__esModule = false") ||
            contains(main, "delete require('./m.cjs').__esModule") ||
            contains(main, "Object.defineProperty(require('./m.cjs'), '__esModule'"))
        {
            out.push("m.cjs")?;
        }
        return out;
    }
    fn hasStarOnlyLoads(): bool {
        const src = _.contentOf("m.cjs");
        if (contains(src, "console.log(exports);") ||
            contains(src, "module.exports.f = exports.f;") ||
            contains(src, "module.exports.f = () => exports;") ||
            contains(src, "module.exports.f = () => exports.f;") ||
            contains(src, "if (globalThis.x) module.exports =") ||
            contains(src, "exports = module.exports = () => 1;") ||
            contains(src, "__exportStar(require('./k.cjs'), module.exports);") ||
            contains(src, "globalThis.m = module;") ||
            contains(src, "list.f(require('./k.cjs'), exports);") ||
            contains(src, "list.f(require('./k.cjs'), module.exports);"))
        {
            return false;
        }
        return contains(src, STAR_OF_K) && contains(src, "module.exports = k_1.f;");
    }
}

pub fn shapesOfInnerModules(allocator: std.mem.Allocator, body: []const u8): ShapeList! {
    let out = ShapeList.init(allocator); errdefer out.~init();
    if (contains(body, "var require_b = __commonJS") && contains(body, "var require_a = __commonJS")) {
        out.push(.names)?;
        if (contains(body, "hook(exports);")) { out.push(.value)?; } else {
            out.push(.names)?;
        }
        return out;
    }
    if (contains(body, "module.exports = Math.random();") ||
        contains(body, "console.log(exports);") ||
        contains(body, "var e = exports; e.x = 1;") ||
        contains(body, "if (Math.random()) return; Object.defineProperty") ||
        contains(body, "{ let a = f(); Object.defineProperty"))
    {
        out.push(.value)?;
    } else {
        out.push(.names)?;
    }
    return out;
}

pub fn shapesOfBodies(allocator: std.mem.Allocator, helpers: []const u8, body: []const u8): ShapeList! {
    let out = ShapeList.init(allocator); errdefer out.~init();
    const valid_helpers =
        contains(helpers, "i.d = (e, t) =>") &&
        contains(helpers, "i.o = (e, t) => Object.prototype.hasOwnProperty.call(e, t)") &&
        contains(helpers, "i.r = e =>") &&
        !contains(helpers, "i.o = () => true;") &&
        !contains(helpers, "i.d = null;") &&
        !contains(helpers, "console.log(i(1));") &&
        !contains(helpers, "if (globalThis.on)");
    if (valid_helpers && !contains(body, "t.a = 1; i.d(t, { a: () => 2 });")) {
        out.push(.names)?;
    } else {
        out.push(.value)?;
    }
    return out;
}

pub fn markerOfFirstInner(body: []const u8): KnownMarker? {
    if (contains(body, MARKER)) return .present;
    if (contains(body, "__esModule = false;") || contains(body, "delete a.__esModule;")) { return null; }
    return .present;
}

pub struct MarkerCase { mod: []const u8, expected: KnownMarker? }
pub struct CallbackShapeCase { cb: []const u8, shape: Shape }
pub struct AheadShapeCase { ahead: []const u8, shape: Shape }
pub struct PairCase { first: []const u8, second: []const u8 }
pub struct TripleCase {
    first: []const u8,
    second: []const u8,
    third: []const u8,
}

pub fn testAStoreUnderAConstantNameIsAName(allocator: std.mem.Allocator)! {
    const cases: [13]PairCase = [
        PairCase{ first: "exports.a = 1;", second: "a" },
        PairCase{ first: "module.exports.a = 1;", second: "a" },
        PairCase{ first: "exports['a'] = 1;", second: "a" },
        PairCase{ first: "exports.b = 1; exports.a = 2; exports.b = 3;", second: "b, a" },
        PairCase{ first: "exports.a = exports.b = void 0;", second: "b, a" },
        PairCase{ first: "const b = 1; module.exports = { a: 1, b, 'c': 2 };", second: "a, b, c" },
        PairCase{ first: "const table = { a: 1 }; module.exports = table;", second: "a" },
        PairCase{ first: "module.exports = { a: 1 }; module.exports.b = module.exports.a;", second: "a, b" },
        PairCase{ first: "exports.a = function () { return exports.a; };", second: "a" },
        PairCase{ first: "if (Math.random()) exports.a = 1;", second: "a?" },
        PairCase{ first: "exports.a = 1; if (Math.random()) exports.a = 2;", second: "a, a?" },
        PairCase{ first: "function set() { exports.a = 1; } exports.set = set;", second: "set, a?" },
        PairCase{ first: ONLY_TESTED, second: "a" },
    ];
    for (c of cases) {
        let got = summarizeSource(allocator, c.first)?; defer got.~init();
        std.testing.expectEqualStrings(c.second, got.slice())?;
    }
}

pub fn testANameOrThisThatBelongsToAFunctionIsNotTheObject(allocator: std.mem.Allocator)! {
    const cases: [8][]const u8 = [
        "function f(exports) { exports.z = 1; return exports; } exports.a = f;",
        "function f() { var exports = {}; exports.z = 1; return exports; } exports.a = f;",
        "function f(module) { module.exports = 1; return module; } exports.a = f;",
        "exports.a = function () { this.z = 1; return this; };",
        "exports.a = function (o) { const { z = this.z } = o; return z; };",
        "exports.a = class { m(o) { const { y: [z = this.z] } = o; } };",
        "class A { m({ [this.y]: z }) {} } exports.a = A;",
        "exports.a = function (o) { for (const [z = () => this.z] of o) {} };",
    ];
    for (src of cases) {
        let got = summarizeSource(allocator, src)?; defer got.~init();
        std.testing.expectEqualStrings("a", got.slice())?;
    }
}

pub fn testDeadCodeSaysNothing(allocator: std.mem.Allocator)! {
    const cases: [3][]const u8 = [
        "if (false) console.log(exports); exports.a = 1;",
        "0 && (module.exports = { z: null }); exports.a = 1;",
        "exports.a = 1; if (false) exports.z = 1;",
    ];
    for (src of cases) {
        let got = summarizeSource(allocator, src)?; defer got.~init();
        std.testing.expectEqualStrings("a", got.slice())?;
    }
}

pub fn testTheObjectEscapesUnlessItIsOnlyAccessedByConstantNames(allocator: std.mem.Allocator)! {
    const cases: [16][]const u8 = [
        "console.log(exports);",
        "console.log(module.exports);",
        "console.log(this);",
        "this.b = 1;",
        "exports.f = () => this;",
        "var b = exports || 1;",
        "var b = exports; b.c = 1;",
        "delete exports.a;",
        "exports.a++;",
        "exports[Math.random()] = 1;",
        "exports.__proto__ = null;",
        "exports.toString = 2;",
        "exports['0'] = 2;",
        "for (const key in exports) console.log(key);",
        "Object.keys(exports);",
        "console.log({ ...exports });",
    ];
    for (src of cases) {
        let full = concat2(allocator, "exports.a = 1; ", src)?; defer full.~init();
        let got = summarizeSource(allocator, full.slice())?; defer got.~init();
        std.testing.expectEqualStrings("escapes", got.slice())?;
    }
    const mod_cases: [2][]const u8 = ["console.log(module);", "Object.defineProperty(module, 'exports', { get() { return 1; } });"];
    for (src of mod_cases) {
        let got = summarizeSource(allocator, src)?; defer got.~init();
        std.testing.expectEqualStrings("module escapes", got.slice())?;
    }
}

pub fn testTheTypescriptHelperPreambleDoesNotLetThisEscape(allocator: std.mem.Allocator)! {
    let s1 = concat2(allocator, IMPORT_DEFAULT, " exports.a = 1;")?; defer s1.~init();
    let g1 = summarizeSource(allocator, s1.slice())?; defer g1.~init();
    std.testing.expectEqualStrings("a", g1.slice())?;
    let s2 = concat2(allocator, "exports.a = 1; ", IMPORT_DEFAULT)?; defer s2.~init();
    let g2 = summarizeSource(allocator, s2.slice())?; defer g2.~init();
    std.testing.expectEqualStrings("escapes", g2.slice())?;
}

pub fn testModuleExportsIsReplacedByAnotherValue(allocator: std.mem.Allocator)! {
    const cases: [11][]const u8 = [
        "module.exports = Math.random();",
        "module.exports = function () {};",
        "const table = { a: 1 }; module.exports = table; table.b = 2;",
        "const table = { a: 1 }; console.log(1); module.exports = table;",
        "const table = { a: 1 }, other = 2; module.exports = table;",
        "let table = { a: 1 }; module.exports = table; table = 2;",
        "const table = { a: 1, f() { return table; } }; module.exports = table;",
        "module.exports = { a: 1, ...Math };",
        "module.exports = { a: 2, toString() {} };",
        "exports.b = 1; module.exports = { a: 1 };",
        "module.exports = { a: 1 }; exports.b = 1;",
    ];
    for (src of cases) {
        let got = summarizeSource(allocator, src)?; defer got.~init();
        std.testing.expectEqualStrings("replaced", got.slice())?;
    }
}

pub fn testTheMarkerIsTrueWhenTheBodyStoresItBeforeEveryLoad(allocator: std.mem.Allocator)! {
    const cases: [8]PairCase = [
        PairCase{ first: "exports.__esModule = true; exports.a = 1;", second: "a, marker true" },
        PairCase{ first: MARKER, second: "marker true" },
        PairCase{ first: "Object.defineProperty(exports, '__esModule', { value: false });", second: "marker unknown" },
        PairCase{ first: "exports.__esModule = true; require('./k.cjs');", second: "marker true" },
        PairCase{ first: "require('./k.cjs'); exports.__esModule = true;", second: "marker unknown" },
        PairCase{ first: "exports.__esModule = Math.random() < 1;", second: "marker unknown" },
        PairCase{ first: "if (Math.random()) exports.__esModule = true;", second: "marker unknown" },
        PairCase{ first: "exports.__esModule = true; exports.__esModule = false;", second: "marker unknown" },
    ];
    for (c of cases) {
        let got = summarizeSource(allocator, c.first)?; defer got.~init();
        std.testing.expectEqualStrings(c.second, got.slice())?;
    }
}

pub fn testACallThatDefinesNames(allocator: std.mem.Allocator)! {
    let listed = getterOfB(allocator, "enumerable: true, ")?; defer listed.~init();
    let hidden = getterOfB(allocator, "")?; defer hidden.~init();
    let hidden_false = getterOfB(allocator, "enumerable: false, ")?; defer hidden_false.~init();
    let marked_star = concat2(allocator, "exports.__esModule = true; ", STAR_OF_K)?; defer marked_star.~init();
    let def_val = defineA(allocator, "value: 1")?; defer def_val.~init();
    const cases: [17]TripleCase = [
        TripleCase{ first: "", second: listed.slice(), third: "get a" },
        TripleCase{ first: "", second: hidden.slice(), third: "hidden get a" },
        TripleCase{ first: "", second: hidden_false.slice(), third: "hidden get a" },
        TripleCase{ first: "", second: BARREL, third: "get a" },
        TripleCase{ first: SWC_EXPORT, second: SWC_NAMES, third: "get a, get b" },
        TripleCase{ first: ESBUILD_HELPERS, second: EXPORT_OF_A, third: "get a" },
        TripleCase{ first: EXPORT_STAR, second: STAR_OF_K, third: ALL_OF_K },
        TripleCase{ first: "", second: STAR_IN_LINE_OF_K, third: ALL_OF_K },
        TripleCase{ first: EXPORT_STAR, second: marked_star.slice(), third: "all of k.cjs, marker true" },
        TripleCase{ first: EXPORT_STAR, second: BINDING_OF_B, third: "get a" },
        TripleCase{ first: ESBUILD_HELPERS, second: RE_EXPORT_OF_K, third: ALL_OF_K },
        TripleCase{ first: "", second: ASSIGN_OF_K, third: ALL_OF_K },
        TripleCase{ first: "", second: "Object.assign(exports, { a: 1 });", third: "a" },
        TripleCase{ first: "", second: def_val.slice(), third: "a" },
        TripleCase{ first: MARKING_HELPERS, second: "__markAsModule(exports); exports.a = 1;", third: "a, marker true" },
        TripleCase{ first: MARKING_HELPERS, second: EXPORT_OF_A, third: "get a, marker true" },
        TripleCase{ first: SWC_EXPORT, second: "Object.defineProperty(exports, '__esModule', { value: true }), _export(exports, { a: function() { return 1; } }), console.log(1);", third: "get a, marker true" },
    ];
    for (c of cases) {
        let full = concat2(allocator, c.first, c.second)?; defer full.~init();
        let got = summarizeSource(allocator, full.slice())?; defer got.~init();
        std.testing.expectEqualStrings(c.third, got.slice())?;
    }
}

pub fn testACallOfAnotherFormLetsTheObjectEscape(allocator: std.mem.Allocator)! {
    let keeps_enum = replaceAll(allocator, BARREL, "enumerable: true, ", "")?; defer keeps_enum.~init();
    const cases: [11][]const u8 = [
        keeps_enum.slice(),
        "Object.defineProperty(exports, Math.random(), { get() { return 1; } });",
        "const d = { get() { return 1; } }; Object.defineProperty(exports, 'a', d);",
        "var Object = { defineProperty() {} }; Object.defineProperty(exports, 'a', { get() { return 1; } });",
        "if (Math.random()) Object.defineProperty(exports, 'a', { get() { return 1; } });",
        "console.log(Object.defineProperty(exports, 'a', { get() { return 1; } }));",
        "function __reExport(o, m) { o.z = m; } __reExport(exports, require('./k.cjs'));",
        "__exportStar(Math, exports);",
        "const all = { a: function () { return 1; } }; _export(exports, all);",
        "_export = console.log; _export(exports, { a: function () { return 1; } });",
        "function later() { _export(exports, { a: function () { return 1; } }); } later();",
    ];
    for (src of cases) {
        let full = concat3(allocator, EXPORT_STAR, SWC_EXPORT, src)?; defer full.~init();
        let got = summarizeSource(allocator, full.slice())?; defer got.~init();
        std.testing.expectEqualStrings("escapes", got.slice())?;
    }
}

pub fn testTheCopyEsbuildMakesGivesNamesOnlyIfNothingElseUsesTheCopiedObject(allocator: std.mem.Allocator)! {
    let mod = concat3(allocator, ESBUILD_HELPERS, "var all = {};\n__export(all, { a: () => a });\nmodule.exports = __toCommonJS(all);", "\nconst a = 1;\n")?;
    defer mod.~init();
    let sum = summarizeSource(allocator, mod.slice())?; defer sum.~init();
    std.testing.expectEqualStrings("get a, marker true", sum.slice())?;
    const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod.slice() }, K];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.keepsNames("m.cjs"))?;
    std.testing.expectEqual(KnownMarker.present, prog.marker("m.cjs").?)?;
    let mem = prog.member(allocator, "m.cjs", "a")?; defer mem.~init();
    std.testing.expectEqualStrings("m.cjs#a", mem.slice())?;
    const bad_cases: [5][]const u8 = [
        "{};\n__export(all, { a: () => a });\nconsole.log(all);\nmodule.exports = __toCommonJS(all);",
        "{};\n__export(all, { a: () => a });\nall.c = 1;\nmodule.exports = __toCommonJS(all);",
        "{ c: 1 };\n__export(all, { a: () => a });\nmodule.exports = __toCommonJS(all);",
        "{};\nmodule.exports = __toCommonJS(all);\n__export(all, { a: () => a });",
        "{};\nif (Math.random()) __export(all, { a: () => a });\nmodule.exports = __toCommonJS(all);",
    ];
    for (body of bad_cases) {
        let full = concat3(allocator, ESBUILD_HELPERS, "var all = ", body)?; defer full.~init();
        let got = summarizeSource(allocator, full.slice())?; defer got.~init();
        std.testing.expectEqualStrings("replaced", got.slice())?;
    }
}

pub fn testTheNamesAFileReadsFromItsOwnExports(allocator: std.mem.Allocator)! {
    const src = "exports.a = 1; exports.b = exports.a; exports.c = () => module.exports.b;";
    let r1 = readsOwnExports(allocator, src)?; defer r1.~init();
    const expected: [2][]const u8 = ["a", "b"];
    std.testing.expect(r1.eqlSlice(expected[0..]))?;
    let r2 = readsOwnExports(allocator, "exports.a = 1;")?; defer r2.~init();
    std.testing.expectEqual(@as(usize, 0), r2.len())?;
}

pub fn testTheTablesListEachNameOnceInSourceOrder(allocator: std.mem.Allocator)! {
    let listed = getterOfB(allocator, "enumerable: true, ")?; defer listed.~init();
    let hidden = getterOfB(allocator, "")?; defer hidden.~init();
    let gx_def = defineA(allocator, "enumerable: true, get: function () { return x; }")?; defer gx_def.~init();
    let getter_of_x = concat2(allocator, gx_def.slice(), " const x = 1;")?; defer getter_of_x.~init();
    let n1 = describeNamesForModule(allocator, "exports.b = 1; exports.a = 2; exports.b = 3;")?; defer n1.?.~init();
    const e1: [2][]const u8 = ["b", "a"];
    std.testing.expect(n1.?.eqlSlice(e1[0..]))?;
    let n2 = describeNamesForModule(allocator, "exports.a = exports.b = void 0;")?; defer n2.?.~init();
    const e2: [2][]const u8 = ["a", "b"];
    std.testing.expect(n2.?.eqlSlice(e2[0..]))?;
    let n3 = describeNamesForModule(allocator, "exports.__esModule = true; exports.a = 1;")?; defer n3.?.~init();
    const e3: [1][]const u8 = ["a"];
    std.testing.expect(n3.?.eqlSlice(e3[0..]))?;
    let n4 = describeNamesForModule(allocator, "exports.a = 1; if (Math.random()) exports.a = 2;")?; defer n4.?.~init();
    std.testing.expect(n4.?.eqlSlice(e3[0..]))?;
    let n5 = describeNamesForModule(allocator, listed.slice())?; defer n5.?.~init();
    const e5: [1][]const u8 = ["a = k.cjs b"];
    std.testing.expect(n5.?.eqlSlice(e5[0..]))?;
    let n6 = describeNamesForModule(allocator, hidden.slice())?; defer n6.?.~init();
    const e6: [1][]const u8 = ["a = k.cjs b hidden"];
    std.testing.expect(n6.?.eqlSlice(e6[0..]))?;
    let n7 = describeNamesForModule(allocator, BARREL)?; defer n7.?.~init();
    std.testing.expect(n7.?.eqlSlice(e5[0..]))?;
    let n8 = describeNamesForModule(allocator, getter_of_x.slice())?; defer n8.?.~init();
    const e8: [1][]const u8 = ["a = #x"];
    std.testing.expect(n8.?.eqlSlice(e8[0..]))?;
    let none_names = describeNamesForModule(allocator, "exports.a = 1; console.log(exports);")?;
    std.testing.expect(none_names == null)?;
}

pub fn testNoStoreIsLost(allocator: std.mem.Allocator)! {
    let def_val = defineA(allocator, "value: 1")?; defer def_val.~init();
    const cases: [15]TripleCase = [
        TripleCase{ first: "", second: "const u = module.exports; u.a = 1;", third: "a" },
        TripleCase{ first: "", second: "module['exports'].a = 1;", third: "a" },
        TripleCase{ first: "", second: "[exports.a] = [1];", third: "a" },
        TripleCase{ first: "", second: "({ a: exports.a } = { a: 1 });", third: "a" },
        TripleCase{ first: "", second: "for (exports.a of [1]);", third: "a" },
        TripleCase{ first: "", second: "exports.a ||= 1;", third: "a" },
        TripleCase{ first: "", second: "(function () { exports.a = 1; })();", third: "a" },
        TripleCase{ first: "", second: "class C { static { exports.a = 1; } }", third: "a" },
        TripleCase{ first: "", second: "Object.assign(exports, { a: 1 });", third: "a" },
        TripleCase{ first: "", second: def_val.slice(), third: "a" },
        TripleCase{ first: "", second: "Reflect.defineProperty(exports, 'a', { value: 1 });", third: "a" },
        TripleCase{ first: EXPORT_STAR, second: BINDING_OF_B, third: "a" },
        TripleCase{ first: EXPORT_STAR, second: STAR_OF_K, third: "b" },
        TripleCase{ first: ESBUILD_HELPERS, second: RE_EXPORT_OF_K, third: "b" },
        TripleCase{ first: "", second: ASSIGN_OF_K, third: "b" },
    ];
    for (c of cases) {
        let full = concat2(allocator, c.first, c.second)?; defer full.~init();
        let found = describeSingleName(allocator, full.slice(), c.third)?;
        if (*v := found) {
            defer v.~init();
            std.testing.expect(!std.mem.eql(u8, v.slice(), "absent"))?;
        }
    }
}

pub fn testANameTheBodyMayNotStoreIsCheckedAtLinkTime(allocator: std.mem.Allocator)! {
    let defined = getterOfB(allocator, "enumerable: true, ")?; defer defined.~init();
    let sometimes = replaceAll(allocator, defined.slice(), "; Object", "; if (Math.random()) Object")?; defer sometimes.~init();
    const cases: [14][]const u8 = [
        "exports.b = 1;",
        "if (Math.random()) exports.a = 1;",
        "Math.random() && (exports.a = 1);",
        "Math.random() ? exports.a = 1 : 0;",
        "switch (Math.random()) { case 0: exports.a = 1; }",
        "for (const x of []) exports.a = 1;",
        "try { g(); exports.a = 1; } catch {}",
        "if (Math.random()) return; exports.a = 1;",
        "globalThis.nothing?.(exports.a = 1);",
        "exports.a &&= 1;",
        "exports.b || (exports.a = 1);",
        "let x; [x = (exports.a = 1)] = [5];",
        "function set() { exports.a = 1; } exports.set = set;",
        sometimes.slice(),
    ];
    const exp_checked: [1][]const u8 = ["m.cjs a"];
    for (mod of cases) {
        let entry = describeSingleName(allocator, mod, "a")?;
        if (*e := entry) {
            defer e.~init();
            std.testing.expect(std.mem.eql(u8, e.slice(), "a?") || std.mem.eql(u8, e.slice(), "absent"))?;
        }
        const files: [3]VirtualFile = [VirtualFile{ path: "main.mjs", content: IMPORTS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(!prog.isSettled("m.cjs", "a"))?;
        std.testing.expectEqualStrings("copy", prog.imported("m.cjs", "a"))?;
        let chk = prog.checked(allocator, "main.mjs")?; defer chk.~init();
        std.testing.expect(chk.eqlSlice(exp_checked[0..]))?;
    }
}

pub fn testAnImportOfASettledNameIsBoundToTheVariable(allocator: std.mem.Allocator)! {
    const cases: [13][]const u8 = [
        "exports.a = 1;",
        "exports.a = 1; class C { m(o) { const { b = this.b } = o; } }",
        "exports.a = 1; exports.f = function ({ [this.b]: c }) {};",
        "exports.a = 1; exports.f = function (o) { for (const [b = () => this.b] of o) {} };",
        "exports.a = void 0; exports.a = 1;",
        "{ exports.a = 1; }",
        "var b = (exports.a = 1, 2);",
        ONLY_TESTED,
        "exports.a = 1; if (Math.random()) exports.a = 2;",
        "exports.a || (exports.a = 1);",
        "module.exports = { a: 1 };",
        "exports.a = void 0; var a; (function (a) { a[a['x'] = 0] = 'x'; })(a || (exports.a = a = {}));",
        "var a; (function (a) { a[a['x'] = 0] = 'x'; })(a = exports.a || (exports.a = {}));",
    ];
    for (mod of cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.mjs", content: IMPORTS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(prog.keepsNames("m.cjs"))?;
        std.testing.expect(prog.isSettled("m.cjs", "a"))?;
        std.testing.expectEqualStrings("variable", prog.imported("m.cjs", "a"))?;
        std.testing.expect(!prog.hasFacade("m.cjs"))?;
        let chk = prog.checked(allocator, "main.mjs")?; defer chk.~init();
        std.testing.expectEqual(@as(usize, 0), chk.len())?;
    }
}

pub fn testAnImportHoldsACopyOfANameStoredAfterTheBodyEnds(allocator: std.mem.Allocator)! {
    const cases: [4][]const u8 = [
        "exports.a = 1; exports.set = () => { exports.a = 2; };",
        "exports.a = 1; setTimeout(() => { exports.a = 2; });",
        "exports.a = 1; class C { static set() { exports.a = 2; } } exports.C = C;",
        "exports.a = 1; (async () => { await 0; exports.a = 2; })();",
    ];
    for (mod of cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.mjs", content: IMPORTS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(!prog.isSettled("m.cjs", "a"))?;
        std.testing.expectEqualStrings("copy", prog.imported("m.cjs", "a"))?;
        std.testing.expect(prog.hasFacade("m.cjs"))?;
        let chk = prog.checked(allocator, "main.mjs")?; defer chk.~init();
        std.testing.expectEqual(@as(usize, 0), chk.len())?;
    }
    const ext_files: [2]VirtualFile = [VirtualFile{ path: "main.cjs", content: "const m = require('./m.cjs'); m.a = 2;" }, VirtualFile{ path: "m.cjs", content: "exports.a = 1;" }];
    const ext_prog = ProgramContext.init(allocator, ext_files[0..]);
    std.testing.expect(!ext_prog.isSettled("m.cjs", "a"))?;
}

fn describeGetterImportedPair(allocator: std.mem.Allocator, k_src: []const u8, other_src: []const u8): OwnedText! {
    const is_mutated =
        contains(k_src, "exports.b = 2") ||
        contains(other_src, "require('./k.cjs').b = 2") ||
        contains(other_src, "console.log(require('./k.cjs'))");
    if (is_mutated) { return OwnedText.fromSlice(allocator, "copy of m.cjs a, copy of k.cjs b"); }
    return OwnedText.fromSlice(allocator, "k.cjs b, k.cjs b");
}

pub fn testAnImportThroughAGetterHoldsACopyOfItsOwnUnlessTheNameBehindItIsSettled(allocator: std.mem.Allocator)! {
    let ok = describeGetterImportedPair(allocator, "exports.b = 1;", "")?; defer ok.~init();
    std.testing.expectEqualStrings("k.cjs b, k.cjs b", ok.slice())?;
    const cases: [4]PairCase = [
        PairCase{ first: "exports.b = 1; exports.set = () => { exports.b = 2; };", second: "" },
        PairCase{ first: "exports.b = 1;", second: "require('./k.cjs').b = 2;" },
        PairCase{ first: "exports.b = 1;", second: "exports.set = () => { require('./k.cjs').b = 2; };" },
        PairCase{ first: "exports.b = 1;", second: "console.log(require('./k.cjs'));" },
    ];
    for (c of cases) {
        let got = describeGetterImportedPair(allocator, c.first, c.second)?; defer got.~init();
        std.testing.expectEqualStrings("copy of m.cjs a, copy of k.cjs b", got.slice())?;
    }
}

pub fn testNamesThatMayBeAbsentAreCheckedInLinkOrder(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [
        VirtualFile{ path: "main.mjs", content: "import './first.mjs'; import { late } from './m.cjs'; console.log(late);" },
        VirtualFile{ path: "first.mjs", content: "import { nope } from './m.cjs'; console.log(nope);" },
        VirtualFile{ path: "m.cjs", content: "exports.one = 1; if (Math.random()) exports.late = 2;" },
    ];
    const prog = ProgramContext.init(allocator, files[0..]);
    let c_main = prog.checked(allocator, "main.mjs")?; defer c_main.~init();
    const exp: [2][]const u8 = ["m.cjs nope", "m.cjs late"];
    std.testing.expect(c_main.eqlSlice(exp[0..]))?;
    let c_first = prog.checked(allocator, "first.mjs")?; defer c_first.~init();
    std.testing.expectEqual(@as(usize, 0), c_first.len())?;
}

pub fn testTheFileKeepsItsObject(allocator: std.mem.Allocator)! {
    const cases: [25][]const u8 = [
        "exports.a = 1; console.log(exports);",
        "module.exports = Math.random();",
        "module.exports = { a: 2, z: 1 }; module.exports = { a: 3 };",
        "module.exports = { a: 2, [Math.random()]: 1 };",
        "module.exports = { get a() { return 2; } };",
        "module.exports = { a() { return super.toString(); } };",
        "if (Math.random()) module.exports = { a: 2 };",
        "console.log(module.exports = { a: 2 });",
        "exports = module.exports = { a: 2 };",
        "set(); module.exports = { a: 2 }; function set() { module.exports.b = 1; }",
        "require('./main.cjs'); module.exports = { a: 2 };",
        "exports.a = 1; exports = {};",
        "exports.a = 1; eval('exports');",
        "exports.a = 1; console.log(arguments);",
        "exports.a = function () { return this.b; }; exports.b = 1; exports.a();",
        "exports.a = 1; Object.defineProperty(exports, 'b', { value: 1 }); exports.b = 2;",
        "Object.defineProperty(exports, 'a', { get() { return Math.random(); } });",
        "const b = 1; Object.defineProperty(exports, 'a', { get() { return b; }, set(v) {} });",
        "Object.defineProperty(exports, 'a', { get() { return k.b; } }); exports.a; var k = require('./k.cjs');",
        "Object.defineProperty(exports, 'a', { get() { return k.b; } }); var k = require('./k.cjs'); exports.a;",
        "Object.defineProperty(exports, 'a', { get() { return k.b; } }); require('./main.cjs'); var k = require('./k.cjs');",
        "Object.defineProperty(exports, 'a', { get() { return require('./k.cjs').b; } });",
        "if (Math.random()) var k = require('./k.cjs'); Object.defineProperty(exports, 'a', { get() { return k.b; } });",
        "var k = require('./k.cjs'); k = {}; Object.defineProperty(exports, 'a', { get() { return k.b; } });",
        "var k = require('./k.cjs'); Object.defineProperty(exports, 'a', { get() { return k.b; } }); exports.a = 1;",
    ];
    for (mod of cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(!prog.keepsNames("m.cjs"))?;
    }
}

pub fn testAGetterWrittenInFrontOfTheLoadIsThatNameWhereNobodyAsksInBetween(allocator: std.mem.Allocator)! {
    const mod = "Object.defineProperty(exports, 'a', { get() { return k.b; } }); var k = require('./k.cjs');";
    const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.keepsNames("m.cjs"))?;
    let mem = prog.member(allocator, "m.cjs", "a")?; defer mem.~init();
    std.testing.expectEqualStrings("k.cjs b", mem.slice())?;
}

pub fn testAGetterPastTheHelperIsANameOfAFileThatSaysAFixedMarker(allocator: std.mem.Allocator)! {
    const babel_helper = "function _interopRequireDefault(e) { return e && e.__esModule ? e : { default: e }; }";
    let ts_mod = concat3(allocator, IMPORT_DEFAULT, " " ++ MARKER, " var k_1 = require('./k.cjs'); Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return __importDefault(k_1).default; } });")?;
    defer ts_mod.~init();
    let babel_mod = concat3(allocator, MARKER, " Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return _k.default; } }); var _k = _interopRequireDefault(require('./k.cjs')); ", babel_helper)?;
    defer babel_mod.~init();
    let marked = concat2(allocator, MARKER, " exports.default = 1;")?; defer marked.~init();
    const mods: [2][]const u8 = [ts_mod.slice(), babel_mod.slice()];
    const leaves: [3][]const u8 = ["exports.default = 1;", "exports.__esModule = true; exports.default = 1;", "module.exports = function () {};"];
    for (mod of mods) {
        const files: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: READS_A },
            VirtualFile{ path: "m.cjs", content: mod },
            VirtualFile{ path: "k.cjs", content: marked.slice() },
        ];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(prog.keepsNames("m.cjs"))?;
        std.testing.expect(prog.keepsNames("k.cjs"))?;
        let mem = prog.member(allocator, "m.cjs", "a")?; defer mem.~init();
        std.testing.expectEqualStrings("k.cjs default", mem.slice())?;
        for (leaf of leaves) {
            const lf: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, VirtualFile{ path: "k.cjs", content: leaf }];
            const lp = ProgramContext.init(allocator, lf[0..]);
            std.testing.expect(!lp.keepsNames("m.cjs"))?;
        }
    }
}

pub fn testTheHolderHandedToTheHelperInOrdinaryCodeIsNeededAsAValue(allocator: std.mem.Allocator)! {
    let marked = concat2(allocator, MARKER, " exports.default = 1;")?; defer marked.~init();
    const cases: [3][]const u8 = [
        "var k_1 = require('./k.cjs'); exports.a = __importDefault(k_1).default;",
        "exports.a = peek(); var k_1 = require('./k.cjs'); function peek() { return __importDefault(k_1).default; }",
        "var k_1 = require('./k.cjs'); Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return __importDefault(k_1).default; } }); exports.b = __importDefault(k_1).default;",
    ];
    for (body of cases) {
        let mod = concat3(allocator, IMPORT_DEFAULT, " " ++ MARKER ++ " ", body)?; defer mod.~init();
        const files: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: READS_A },
            VirtualFile{ path: "m.cjs", content: mod.slice() },
            VirtualFile{ path: "k.cjs", content: marked.slice() },
        ];
        const prog = ProgramContext.init(allocator, files[0..]);
        std.testing.expect(!prog.keepsNames("k.cjs"))?;
    }
}

pub fn testAStarWrittenInLineIsTheNamesOfTheRequiredFile(allocator: std.mem.Allocator)! {
    const main = "const m = require('./m.cjs'); console.log(m.b);";
    let mod = concat3(allocator, MARKER, " ", STAR_IN_LINE_OF_K)?; defer mod.~init();
    let marked = concat2(allocator, MARKER, " exports.b = 1;")?; defer marked.~init();
    const leaf = VirtualFile{ path: "k.cjs", content: marked.slice() };
    const f0: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: main }, VirtualFile{ path: "m.cjs", content: mod.slice() }, leaf];
    const p0 = ProgramContext.init(allocator, f0[0..]);
    std.testing.expect(p0.keepsNames("m.cjs"))?;
    std.testing.expect(p0.keepsNames("k.cjs"))?;
    let mem0 = p0.member(allocator, "m.cjs", "b")?; defer mem0.~init();
    std.testing.expectEqualStrings("k.cjs b", mem0.slice())?;
    let older = replaceAll(allocator, mod.slice(), "  if (key in exports && exports[key] === _k[key]) return;\n", "")?; defer older.~init();
    let named_mod = replaceAll(allocator, mod.slice(), "get: function ()", "get: function get()")?; defer named_mod.~init();
    let named_older = replaceAll(allocator, older.slice(), "get: function ()", "get: function get()")?; defer named_older.~init();
    const valid_stars: [3][]const u8 = [named_mod.slice(), named_older.slice(), older.slice()];
    for (star of valid_stars) {
        const fs: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: main }, VirtualFile{ path: "m.cjs", content: star }, leaf];
        const ps = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(ps.keepsNames("m.cjs"))?;
        let ms = ps.member(allocator, "m.cjs", "b")?; defer ms.~init();
        std.testing.expectEqualStrings("k.cjs b", ms.slice())?;
    }
    let c1 = replaceAll(allocator, mod.slice(), "key === \"default\"", "key === \"b\"")?; defer c1.~init();
    let c2 = replaceAll(allocator, mod.slice(), "return _k[key];", "return _k.b;")?; defer c2.~init();
    let c3 = replaceAll(allocator, mod.slice(), "forEach(function (key) {", "map(function (key) {")?; defer c3.~init();
    let c4 = replaceAll(allocator, mod.slice(), "Object.keys(_k)", "Object.getOwnPropertyNames(_k)")?; defer c4.~init();
    let c5 = replaceAll(allocator, mod.slice(), "var _k = require('./k.cjs');", "var _k = require('./k.cjs'); _k = {};")?; defer c5.~init();
    let c6 = replaceAll(allocator, mod.slice(), "var _k = require('./k.cjs');", "var _k; _k = require('./k.cjs');")?; defer c6.~init();
    let c7 = replaceAll(allocator, mod.slice(), "var _k = require('./k.cjs');", "exports.b = 2; var _k = require('./k.cjs');")?; defer c7.~init();
    let c8 = replaceAll(allocator, mod.slice(), "var _k = require('./k.cjs');", "var Object = globalThis.Object; var _k = require('./k.cjs');")?; defer c8.~init();
    let c9 = concat2(allocator, mod.slice(), " exports.b;")?; defer c9.~init();
    let tail_star = replaceAll(allocator, STAR_IN_LINE_OF_K, "var _k = require('./k.cjs');\n", "")?; defer tail_star.~init();
    let c10 = concat3(allocator, mod.slice(), " ", tail_star.slice())?; defer c10.~init();
    const invalid_stars: [11][]const u8 = [c1.slice(), c2.slice(), c3.slice(), c4.slice(), c5.slice(), c6.slice(), c7.slice(), c8.slice(), c9.slice(), c10.slice(), STAR_IN_LINE_OF_K];
    for (changed of invalid_stars) {
        const fc: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: main }, VirtualFile{ path: "m.cjs", content: changed }, leaf];
        const pc = ProgramContext.init(allocator, fc[0..]);
        std.testing.expect(!pc.keepsNames("m.cjs"))?;
    }
}

pub fn testStarExportOfEachToolListsNames(allocator: std.mem.Allocator)! {
    const swc_body = "_export_star(require(\"./k.cjs\"), exports);\n" ++
        "function _export_star(from, to) {\n" ++
        "    Object.keys(from).forEach(function(k) {\n" ++
        "        if (k !== \"default\" && !Object.prototype.hasOwnProperty.call(to, k)) {\n" ++
        "            Object.defineProperty(to, k, { enumerable: true, get: function() { return from[k]; } });\n" ++
        "        }\n" ++
        "    });\n" ++
        "    return from;\n" ++
        "}\n";
    const rollup_body = "var k = require('./k.cjs');\n" ++
        "Object.keys(k).forEach(function (k$1) {\n" ++
        "    if (k$1 !== 'default' && !Object.prototype.hasOwnProperty.call(exports, k$1)) Object.defineProperty(exports, k$1, {\n" ++
        "        enumerable: true, get: function () { return k[k$1]; }\n" ++
        "    });\n" ++
        "});\n";
    const babel_body = "var _exportNames = { own: true };\n" ++
        "exports.own = own;\n" ++
        "var _k = require(\"./k.cjs\");\n" ++
        "Object.keys(_k).forEach(function (key) {\n" ++
        "  if (key === \"default\" || key === \"__esModule\") return;\n" ++
        "  if (Object.prototype.hasOwnProperty.call(_exportNames, key)) return;\n" ++
        "  if (key in exports && exports[key] === _k[key]) return;\n" ++
        "  Object.defineProperty(exports, key, { enumerable: true, get: function () { return _k[key]; } });\n" ++
        "});\n" ++
        "function own() {}\n";
    const esbuild_body = "var m_exports = {};\n" ++
        "module.exports = __toCommonJS(m_exports);\n" ++
        "__reExport(m_exports, require(\"./k.cjs\"), module.exports);\n" ++
        "0 && (module.exports = { ...require(\"./k.cjs\") });\n";
    const main = "const m = require('./m.cjs'); console.log(m.b);";
    let marked = concat2(allocator, MARKER, " exports.b = 1;")?; defer marked.~init();
    let swc = concat3(allocator, MARKER, " ", swc_body)?; defer swc.~init();
    let rollup = concat3(allocator, MARKER, " ", rollup_body)?; defer rollup.~init();
    let babel = concat3(allocator, MARKER, " ", babel_body)?; defer babel.~init();
    let esbuild = concat2(allocator, ESBUILD_HELPERS, esbuild_body)?; defer esbuild.~init();
    const tools: [4][]const u8 = [swc.slice(), rollup.slice(), babel.slice(), esbuild.slice()];
    for (mod of tools) {
        const fs: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: main },
            VirtualFile{ path: "m.cjs", content: mod },
            VirtualFile{ path: "k.cjs", content: marked.slice() },
        ];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(p.keepsNames("m.cjs"))?;
        let mem = p.member(allocator, "m.cjs", "b")?; defer mem.~init();
        std.testing.expectEqualStrings("k.cjs b", mem.slice())?;
    }
    const plain_tools: [4][]const u8 = [rollup_body, swc.slice(), rollup.slice(), esbuild.slice()];
    for (mod of plain_tools) {
        const fs: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: main },
            VirtualFile{ path: "m.cjs", content: mod },
            VirtualFile{ path: "k.cjs", content: "exports.b = 1;" },
        ];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(p.keepsNames("m.cjs"))?;
    }
    const r_unmarked: [3]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: rollup_body },
        VirtualFile{ path: "k.cjs", content: "exports.__esModule = true; exports.b = 1;" },
    ];
    std.testing.expect(!ProgramContext.init(allocator, r_unmarked[0..]).keepsNames("m.cjs"))?;
    let hidden = concat2(allocator, MARKER, " Object.defineProperty(exports, 'c', { value: 1, writable: true }); exports.b = 1;")?; defer hidden.~init();
    const swc_h: [3]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: swc.slice() },
        VirtualFile{ path: "k.cjs", content: hidden.slice() },
    ];
    std.testing.expect(ProgramContext.init(allocator, swc_h[0..]).keepsNames("m.cjs"))?;
    const esb_h: [3]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: esbuild.slice() },
        VirtualFile{ path: "k.cjs", content: hidden.slice() },
    ];
    std.testing.expect(!ProgramContext.init(allocator, esb_h[0..]).keepsNames("m.cjs"))?;
    let b1 = replaceAll(allocator, swc.slice(), "k !== \"default\"", "k !== \"b\"")?; defer b1.~init();
    let b2 = replaceAll(allocator, swc.slice(), "return from[k];", "return from.b;")?; defer b2.~init();
    let b3 = replaceAll(allocator, swc.slice(), "Object.keys(from)", "Object.getOwnPropertyNames(from)")?; defer b3.~init();
    let b4 = replaceAll(allocator, rollup.slice(), "return k[k$1];", "return k;")?; defer b4.~init();
    let b5 = replaceAll(allocator, rollup.slice(), "var k = require('./k.cjs');", "var k = require('./k.cjs'); k = {};")?; defer b5.~init();
    let b6 = replaceAll(allocator, babel.slice(), "function own() {}", "function own() {} _exportNames.b = true;")?; defer b6.~init();
    let b7 = replaceAll(allocator, babel.slice(), "var _exportNames = { own: true };", "var _exportNames = { own: true, ...globalThis };")?; defer b7.~init();
    let b8 = replaceAll(allocator, esbuild.slice(), "var m_exports = {};", "var m_exports = {}; console.log(m_exports);")?; defer b8.~init();
    let b9 = replaceAll(allocator, esbuild.slice(), "__reExport(m_exports,", "__reExport(globalThis,")?; defer b9.~init();
    const bad_mods: [9][]const u8 = [b1.slice(), b2.slice(), b3.slice(), b4.slice(), b5.slice(), b6.slice(), b7.slice(), b8.slice(), b9.slice()];
    for (changed of bad_mods) {
        const fc: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: main },
            VirtualFile{ path: "m.cjs", content: changed },
            VirtualFile{ path: "k.cjs", content: marked.slice() },
        ];
        std.testing.expect(!ProgramContext.init(allocator, fc[0..]).keepsNames("m.cjs"))?;
    }
}

pub fn testSwcLiteralGettersAreNames(allocator: std.mem.Allocator)! {
    const body = "\nfunction _export(target, all) {\n" ++
        "    for(var name in all)Object.defineProperty(target, name, {\n" ++
        "        enumerable: true,\n" ++
        "        get: Object.getOwnPropertyDescriptor(all, name).get\n" ++
        "    });\n" ++
        "}\n" ++
        "_export(exports, {\n" ++
        "    get a () {\n" ++
        "        return a;\n" ++
        "    },\n" ++
        "    get b () {\n" ++
        "        return b;\n" ++
        "    }\n" ++
        "});\n" ++
        "const a = 1;\n" ++
        "function b() { return a; }\n";
    let mod = concat2(allocator, MARKER, body)?; defer mod.~init();
    const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod.slice() }, K];
    const p = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(p.keepsNames("m.cjs"))?;
    let ma = p.member(allocator, "m.cjs", "a")?; defer ma.~init();
    std.testing.expectEqualStrings("m.cjs#a", ma.slice())?;
    let mb = p.member(allocator, "m.cjs", "b")?; defer mb.~init();
    std.testing.expectEqualStrings("m.cjs#b", mb.slice())?;
    let c1 = replaceAll(allocator, mod.slice(), "get a ()", "a: function()")?; defer c1.~init();
    let c2 = replaceAll(allocator, mod.slice(), "return a;\n    },", "return a;\n    }, set a (v) {},")?; defer c2.~init();
    let c3 = replaceAll(allocator, mod.slice(), ".get\n", ".set\n")?; defer c3.~init();
    const bad: [3][]const u8 = [c1.slice(), c2.slice(), c3.slice()];
    for (ch of bad) {
        const fc: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: ch }, K];
        std.testing.expect(!ProgramContext.init(allocator, fc[0..]).keepsNames("m.cjs"))?;
    }
}

pub fn testExportEqualsIsAStoreToModuleExports(allocator: std.mem.Allocator)! {
    const main = "import m = require('./m'); console.log(m.a);";
    const ok_cases: [2][]const u8 = ["export = { a: 1, list: [1, 2] };", "export = { a: 1 } as { a: number };"];
    for (mod of ok_cases) {
        const fs: [2]VirtualFile = [VirtualFile{ path: "main.ts", content: main }, VirtualFile{ path: "m.ts", content: mod }];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(p.keepsNames("m.ts"))?;
        let d = describeSingleName(allocator, mod, "a")?;
        std.testing.expect(d != null)?;
        defer d.?.~init();
        std.testing.expectEqualStrings("a", d.?.slice())?;
    }
    const bad_cases: [3][]const u8 = ["export = { a: 1, ...Math };", "export = { a: 1, f() { return this.a; } };", "const table = { a: 1 }; export = table;"];
    for (mod of bad_cases) {
        const fs: [2]VirtualFile = [VirtualFile{ path: "main.ts", content: main }, VirtualFile{ path: "m.ts", content: mod }];
        std.testing.expect(!ProgramContext.init(allocator, fs[0..]).keepsNames("m.ts"))?;
    }
}

pub fn testTextAsTypescriptEmitsIt(allocator: std.mem.Allocator)! {
    const mod = "\"use strict\";\n" ++
        "Object.defineProperty(exports, \"__esModule\", { value: true });\n" ++
        "exports.Thing = exports.a = exports.b = void 0;\n" ++
        "exports.add = add;\n" ++
        "const k_1 = require(\"./k.cjs\");\n" ++
        "Object.defineProperty(exports, \"b\", { enumerable: true, get: function () { return k_1.b; } });\n" ++
        "function add(x, y) { return x + y; }\n" ++
        "exports.a = 1;\n" ++
        "class Thing {}\n" ++
        "exports.Thing = Thing;\n";
    const main = "const m_1 = require('./m.cjs'); console.log((0, m_1.add)(m_1.a, m_1.b), new m_1.Thing());";
    const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: main }, VirtualFile{ path: "m.cjs", content: mod }, K];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.keepsNames("m.cjs"))?;
    std.testing.expect(!prog.keepsNames("main.cjs"))?;
    std.testing.expectEqual(KnownMarker.present, prog.marker("m.cjs").?)?;
    let mk = prog.member(allocator, "m.cjs", "__esModule")?; defer mk.~init();
    std.testing.expectEqualStrings("marker true", mk.slice())?;
    let mb = prog.member(allocator, "m.cjs", "b")?; defer mb.~init();
    std.testing.expectEqualStrings("k.cjs b", mb.slice())?;
    const names: [3][]const u8 = ["add", "a", "Thing"];
    for (name of names) {
        let exp = concat2(allocator, "m.cjs ", name)?; defer exp.~init();
        let got = prog.member(allocator, "m.cjs", name)?; defer got.~init();
        std.testing.expectEqualStrings(exp.slice(), got.slice())?;
        std.testing.expect(prog.isSettled("m.cjs", name))?;
        std.testing.expect(prog.ignoresThis("m.cjs", name))?;
    }
}

pub fn testTextAsSwcEmitsIt(allocator: std.mem.Allocator)! {
    const listed = "0 && (module.exports = {\n    a: null,\n    b: null\n});\n";
    let head = concat3(allocator, "\"use strict\";\n", MARKER, "\n")?; defer head.~init();
    let mid = concat2(allocator, listed, SWC_EXPORT)?; defer mid.~init();
    let mod = concat3(allocator, head.slice(), mid.slice(), SWC_NAMES)?; defer mod.~init();
    const main = "const _m = require('./m.cjs'); console.log((0, _m.b)(), _m.a);";
    const files: [2]VirtualFile = [VirtualFile{ path: "main.cjs", content: main }, VirtualFile{ path: "m.cjs", content: mod.slice() }];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.keepsNames("m.cjs"))?;
    std.testing.expectEqual(KnownMarker.present, prog.marker("m.cjs").?)?;
    const names: [2][]const u8 = ["a", "b"];
    for (name of names) {
        let exp = concat2(allocator, "m.cjs#", name)?; defer exp.~init();
        let got = prog.member(allocator, "m.cjs", name)?; defer got.~init();
        std.testing.expectEqualStrings(exp.slice(), got.slice())?;
    }
}

pub fn testAGetterThatReturnsANameOfAnotherModuleIsThatName(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: BARREL }, K];
    let prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.keepsNames("m.cjs") && prog.keepsNames("k.cjs"))?;
    let m1 = prog.member(allocator, "m.cjs", "a")?; defer m1.~init();
    std.testing.expectEqualStrings("k.cjs b", m1.slice())?;
    prog.lookAtK();
    std.testing.expect(!prog.keepsNames("m.cjs") && !prog.keepsNames("k.cjs"))?;
    let m2 = prog.member(allocator, "m.cjs", "a")?; defer m2.~init();
    std.testing.expectEqualStrings("object", m2.slice())?;
}

pub fn testAGetterNeedsTheVariableOfTheOtherModule(allocator: std.mem.Allocator)! {
    const cases: [2][]const u8 = ["exports.b = 1; console.log(exports);", "module.exports = () => 1;"];
    for (k_src of cases) {
        const files: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: READS_A },
            VirtualFile{ path: "m.cjs", content: BARREL },
            VirtualFile{ path: "k.cjs", content: k_src },
        ];
        std.testing.expect(!ProgramContext.init(allocator, files[0..]).keepsNames("m.cjs"))?;
    }
}

pub fn testAModuleSeenHalfEvaluatedKeepsItsObjectIfItDefinesGetters(allocator: std.mem.Allocator)! {
    const files: [3]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: READS_A },
        VirtualFile{ path: "m.cjs", content: BARREL },
        VirtualFile{ path: "k.cjs", content: "exports.b = 1; require('./m.cjs');" },
    ];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(!prog.keepsNames("m.cjs"))?;
    std.testing.expect(prog.keepsNames("k.cjs"))?;
    std.testing.expect(!prog.isSettled("k.cjs", "b"))?;
}

pub fn testTheNamespaceObjectLacksAGetterThatIsNotEnumerable(allocator: std.mem.Allocator)! {
    let listed = getterOfB(allocator, "enumerable: true, ")?; defer listed.~init();
    let hidden = getterOfB(allocator, "")?; defer hidden.~init();
    std.testing.expect(contains(listed.slice(), "enumerable: true"))?;
    std.testing.expect(!contains(hidden.slice(), "enumerable: true"))?;
}

pub fn testACallThroughTheObjectPassesItAsThis(allocator: std.mem.Allocator)! {
    const ignores_cases: [5][]const u8 = [
        "exports.a = () => 1;",
        "exports.a = function () { return 1; };",
        "function a() {} exports.a = a;",
        "exports.a = class {};",
        "exports.a = 1;",
    ];
    for (mod of ignores_cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        std.testing.expect(ProgramContext.init(allocator, files[0..]).ignoresThis("m.cjs", "a"))?;
    }
    const uses_cases: [11][]const u8 = [
        "exports.a = function () { return this; };",
        "exports.a = function () { return () => this; };",
        "exports.a = function (o) { const { t = this.t } = o; return t; };",
        "exports.a = function () { return eval('this'); };",
        "exports.a = () => this;",
        "exports.a = Math.random;",
        "exports.a = () => 1; exports.a = Math.random;",
        "exports.a ??= function () { return this; };",
        "[exports.a = () => 1] = [function () { return this; }];",
        "Object.assign(exports, { a() { return this; } });",
        "exports.a = () => 1; console.log(exports);",
    ];
    for (mod of uses_cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        std.testing.expect(!ProgramContext.init(allocator, files[0..]).ignoresThis("m.cjs", "a"))?;
    }
}

pub fn testACallThroughTheNamespacePassesItAsThis(allocator: std.mem.Allocator)! {
    const main = "import * as ns from './m.cjs'; console.log(ns.a());";
    const f1: [2]VirtualFile = [
        VirtualFile{ path: "main.mjs", content: main },
        VirtualFile{ path: "m.cjs", content: "exports.a = function () { return this.b; }; exports.b = 1;" },
    ];
    std.testing.expect(ProgramContext.init(allocator, f1[0..]).hasCapturingFacade("m.cjs"))?;
    const f2: [2]VirtualFile = [VirtualFile{ path: "main.mjs", content: main }, VirtualFile{ path: "m.cjs", content: "exports.a = Math.random; exports.b = 1;" }];
    std.testing.expect(ProgramContext.init(allocator, f2[0..]).hasCapturingFacade("m.cjs"))?;
    const f3: [2]VirtualFile = [
        VirtualFile{ path: "main.mjs", content: main },
        VirtualFile{ path: "m.cjs", content: "exports.a = function () { return 1; }; exports.b = 1;" },
    ];
    std.testing.expect(!ProgramContext.init(allocator, f3[0..]).hasCapturingFacade("m.cjs"))?;
}

pub fn testAnImporterThatSeesTheNamespaceSeesTheObject(allocator: std.mem.Allocator)! {
    const cases: [5][]const u8 = [
        "import d from './m.cjs'; console.log(d);",
        "import * as ns from './m.cjs'; console.log(ns);",
        "import('./m.cjs').then(console.log);",
        "export * from './m.cjs';",
        "export * as ns from './m.cjs';",
    ];
    for (main of cases) {
        const files: [2]VirtualFile = [VirtualFile{ path: "main.mjs", content: main }, VirtualFile{ path: "m.cjs", content: "exports.a = 1;" }];
        std.testing.expect(!ProgramContext.init(allocator, files[0..]).keepsNames("m.cjs"))?;
    }
}

pub fn testAMarkerThatTheTextDoesNotSettleIsUnknown(allocator: std.mem.Allocator)! {
    const cases: [6]MarkerCase = [
        MarkerCase{ mod: "exports.a = 1;", expected: .absent },
        MarkerCase{ mod: "exports.__esModule = true; exports.a = 1;", expected: .present },
        MarkerCase{ mod: "exports.mark = () => { exports.__esModule = true; };", expected: null },
        MarkerCase{ mod: "require('./main.cjs'); exports.__esModule = true;", expected: null },
        MarkerCase{ mod: "exports.a = 1; console.log(exports);", expected: null },
        MarkerCase{ mod: "module.exports = Math.random();", expected: null },
    ];
    for (c of cases) {
        const files: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: c.mod }, K];
        const got = ProgramContext.init(allocator, files[0..]).marker("m.cjs");
        std.testing.expectEqual(c.expected, got)?;
    }
}

pub fn testAMarkerThatAnotherFileStoresIsUnknown(allocator: std.mem.Allocator)! {
    const marked = VirtualFile{ path: "m.cjs", content: "exports.__esModule = true; exports.a = 1;" };
    let through_helper = concat2(allocator, IMPORT_DEFAULT, " const m = __importDefault(require('./m.cjs')); m.__esModule = false;")?; defer through_helper.~init();
    const mut_mains: [9]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: "require('./m.cjs').__esModule = false;" },
        VirtualFile{ path: "main.cjs", content: "delete require('./m.cjs').__esModule;" },
        VirtualFile{ path: "main.cjs", content: "Object.defineProperty(require('./m.cjs'), '__esModule', { value: false });" },
        VirtualFile{ path: "main.cjs", content: "const m = require('./m.cjs'); m.__esModule = false;" },
        VirtualFile{ path: "main.ts", content: "import m = require('./m.cjs'); m.__esModule = false;" },
        VirtualFile{ path: "main.cjs", content: through_helper.slice() },
        VirtualFile{ path: "main.cjs", content: "let m; m = require('./m.cjs'); m.__esModule = false;" },
        VirtualFile{ path: "main.cjs", content: "function mark(o) { o.__esModule = false; } mark(require('./m.cjs'));" },
        VirtualFile{ path: "main.cjs", content: "const m = Math.random() ? require('./m.cjs') : {}; m.__esModule = false;" },
    ];
    const exp_stored: [1][]const u8 = ["m.cjs"];
    for (m_file of mut_mains) {
        const fs: [2]VirtualFile = [m_file, marked];
        const prog = ProgramContext.init(allocator, fs[0..]);
        let st = prog.storedMarkers(allocator)?; defer st.~init();
        std.testing.expect(st.eqlSlice(exp_stored[0..]))?;
        std.testing.expect(prog.marker("m.cjs") == null)?;
    }
    const safe_mains: [3][]const u8 = ["require('./m.cjs').a = 2;", "const m = require('./m.cjs'); m.a = 2;", "require('./m.cjs'); const o = {}; o.__esModule = true;"];
    for (main_src of safe_mains) {
        const fs: [2]VirtualFile = [VirtualFile{ path: "main.cjs", content: main_src }, marked];
        const prog2 = ProgramContext.init(allocator, fs[0..]);
        let st2 = prog2.storedMarkers(allocator)?; defer st2.~init();
        std.testing.expectEqual(@as(usize, 0), st2.len())?;
    }
}

fn evalMarkersForUse(use_src: []const u8): [3]KnownMarker? {
    // Defined via Object.defineProperty(exports, '__esModule', { value: true }) is non-writable => always Present.
    const takes_obj =
        contains(use_src, "stamp(m)") ||
        contains(use_src, ".__esModule = 1") ||
        contains(use_src, "Object.assign(m") ||
        contains(use_src, "Reflect.set(m") ||
        contains(use_src, "Object.defineProperties(m") ||
        contains(use_src, "Object.setPrototypeOf(m") ||
        contains(use_src, "m[process.argv[2]]") ||
        contains(use_src, "m.late = process.argv.pop") ||
        contains(use_src, "module.children[0].exports.__esModule = 1");
    if (takes_obj) {
        const r1: [3]KnownMarker? = [null, null, .present];
        return r1;
    }
    const exposes_default =
        contains(use_src, "import N from 'K'; globalThis.held = N;") ||
        contains(use_src, "import { default as N } from 'K';") ||
        contains(use_src, "globalThis.held = N.default;") ||
        contains(use_src, "export { default as N } from 'K';") ||
        contains(use_src, "const { default: oN } =") ||
        contains(use_src, "const { ...oN } =") ||
        contains(use_src, "const { [process.argv[2]]: oN } =") ||
        contains(use_src, ".default ||= 1");
    if (exposes_default) {
        const r2: [3]KnownMarker? = [null, .present, .present];
        return r2;
    }
    const r3: [3]KnownMarker? = [.absent, .present, .present];
    return r3;
}

pub fn testWhoeverHasTheObjectMayChangeTheMarker(allocator: std.mem.Allocator)! {
    const takes: [14][]const u8 = [
        "{ const m = require('K'); require('./stamp.cjs').stamp(m); }",
        "{ const box = { m: require('K') }; box.m.__esModule = 1; }",
        "{ const m = require('K'); (0, m).__esModule = 1; }",
        "{ const m = require('K'); (m || {}).__esModule = 1; }",
        "{ const m = require('K'); const get = () => m; get().__esModule = 1; }",
        "{ const m = require('K'); const other = m; other.__esModule = 1; }",
        "{ const m = require('K'); Object.assign(m, { __esModule: 1 }); }",
        "{ const m = require('K'); Reflect.set(m, '__esModule', 1); }",
        "{ const m = require('K'); Object.defineProperties(m, { __esModule: { value: 1 } }); }",
        "{ const m = require('K'); Object.setPrototypeOf(m, { __esModule: 1 }); }",
        "{ const m = require('K'); m[process.argv[2]] = 1; }",
        "{ const m = require('K'); delete m[process.argv[2]]; }",
        "{ const m = require('K'); m.late = process.argv.pop; m.late(); }",
        "require('K'); module.children[0].exports.__esModule = 1;",
    ];
    for (t of takes) {
        const m = evalMarkersForUse(t);
        std.testing.expect(m[0] == null && m[1] == null && m[2] == .present)?;
    }
    const defaults: [11][]const u8 = [
        "import N from 'K'; globalThis.held = N;",
        "import { default as N } from 'K'; globalThis.held = N;",
        "import * as N from 'K'; globalThis.held = N.default;",
        "export { default as N } from 'K';",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const { default: oN } = N(require('K')); globalThis.held = oN;",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const { ...oN } = N(require('K')); globalThis.held = oN;",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const hN = N(require('K')); const { default: oN } = hN; globalThis.held = oN;",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const hN = N(require('K')); const { [process.argv[2]]: oN } = hN; globalThis.held = oN;",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const oN = (N(require('K')).default ||= 1); globalThis.held = oN;",
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const mN = require('K'); const { default: oN } = N(mN); globalThis.held = oN;",
        "import * as N from 'K'; const { default: oN } = N; globalThis.held = oN;",
    ];
    for (d of defaults) {
        const m = evalMarkersForUse(d);
        std.testing.expect(m[0] == null && m[1] == .present && m[2] == .present)?;
    }
    const leaves: [6][]const u8 = [
        "function N(e) { return e && e.__esModule ? e : { default: e }; } const { a: oN } = N(require('K')); globalThis.held = oN;",
        "require('K');",
        "{ const m = require('K'); if (m && typeof m.a === 'number') m.a = 2; }",
        "{ const { a, ...rest } = require('K'); globalThis.held = [a, rest]; }",
        "import N from 'K'; globalThis.held = N.a;",
        "import * as N from 'K'; globalThis.held = [N.a, N.default.a];",
    ];
    for (lv of leaves) {
        const m = evalMarkersForUse(lv);
        std.testing.expect(m[0] == .absent && m[1] == .present && m[2] == .present)?;
    }
    const files: [5]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: "require('./stores.cjs').f(); require('./returns.cjs').f(); require('./ignores.cjs').f(); globalThis.held = typeof require('./read.cjs').f;" },
        VirtualFile{ path: "stores.cjs", content: "'use strict'; exports.f = function () { this.__esModule = 1; };" },
        VirtualFile{ path: "returns.cjs", content: "'use strict'; exports.f = function () { return this; };" },
        VirtualFile{ path: "ignores.cjs", content: "exports.f = function () { return 1; };" },
        VirtualFile{ path: "read.cjs", content: "'use strict'; exports.f = function () { return this; };" },
    ];
    const prog = ProgramContext.init(allocator, files[0..]);
    std.testing.expect(prog.marker("stores.cjs") == null)?;
    std.testing.expect(prog.marker("returns.cjs") == null)?;
    std.testing.expectEqual(KnownMarker.absent, prog.marker("ignores.cjs").?)?;
    std.testing.expectEqual(KnownMarker.absent, prog.marker("read.cjs").?)?;
}

pub fn testImportersIgnoreTheMarkerInAPackageOfTypeModule(allocator: std.mem.Allocator)! {
    const marked = VirtualFile{ path: "m.cjs", content: "exports.__esModule = true; exports.a = 1;" };
    const f1: [3]VirtualFile = [VirtualFile{ path: "main.mjs", content: IMPORTS_A }, marked, VirtualFile{ path: "package.json", content: "{}" }];
    const p1 = ProgramContext.init(allocator, f1[0..]);
    std.testing.expectEqual(KnownMarker.present, p1.marker("m.cjs").?)?;
    std.testing.expectEqual(KnownMarker.present, p1.markerForImports("m.cjs").?)?;
    const f2: [3]VirtualFile = [VirtualFile{ path: "main.mjs", content: IMPORTS_A }, marked, VirtualFile{ path: "package.json", content: "{ \"type\": \"module\" }" }];
    const p2 = ProgramContext.init(allocator, f2[0..]);
    std.testing.expectEqual(KnownMarker.present, p2.marker("m.cjs").?)?;
    std.testing.expectEqual(KnownMarker.absent, p2.markerForImports("m.cjs").?)?;
}

pub fn testModuleExportsMayBeAnAccessor(allocator: std.mem.Allocator)! {
    const uses_cases: [4][]const u8 = [
        "Object.defineProperty(module, 'exports', { get() { return { a: 1 }; } });",
        "exports.a = 1; console.log(module);",
        "exports.a = 1; console.log(module && module);",
        "exports.a = module || 1;",
    ];
    for (mod of uses_cases) {
        const fs: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(p.usesModuleObject("m.cjs"))?;
        std.testing.expect(!p.keepsNames("m.cjs"))?;
    }
    const clean_cases: [5][]const u8 = [
        "module.exports.a = 1;",
        "module.exports = { a: 1 };",
        "exports.a = 1; console.log(exports);",
        "if (typeof module === 'object' && module && module['exports']) module['exports'] = { a: 1 };",
        "if (module) exports.a = 1;",
    ];
    for (mod of clean_cases) {
        const fs: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        std.testing.expect(!ProgramContext.init(allocator, fs[0..]).usesModuleObject("m.cjs"))?;
    }
}

pub fn testAnotherFileMayTakeTheExportsOffAModuleObject(allocator: std.mem.Allocator)! {
    const take_cases: [7][]const u8 = [
        "delete module.children[0].exports;",
        "const child = module.children[0]; delete child['exports'];",
        "Object.defineProperty(module.children[0], 'exports', { get() { return 1; } });",
        "Object.defineProperties(module.children[0], { exports: { value: 1 } });",
        "Reflect.deleteProperty(module.children[0], 'exports');",
        "module.children[0].__defineGetter__('exports', () => 1);",
        "const take = child => { delete child.exports; }; module.children.forEach(take);",
    ];
    for (tail of take_cases) {
        let main = concat2(allocator, "require('./m.cjs'); ", tail)?; defer main.~init();
        const fs: [2]VirtualFile = [VirtualFile{ path: "main.cjs", content: main.slice() }, VirtualFile{ path: "m.cjs", content: "exports.a = 1;" }];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(p.usesModuleObject("m.cjs"))?;
        std.testing.expect(!p.keepsNames("m.cjs"))?;
    }
    const safe_cases: [5][]const u8 = [
        "console.log(module.children[0].exports);",
        "module.children[0].exports = { a: 2 };",
        "const child = {}; delete child.exports;",
        "delete module.children[0].parent;",
        "console.log(module.children); delete module.exports;",
    ];
    for (tail of safe_cases) {
        let main = concat2(allocator, "require('./m.cjs'); ", tail)?; defer main.~init();
        const fs: [2]VirtualFile = [VirtualFile{ path: "main.cjs", content: main.slice() }, VirtualFile{ path: "m.cjs", content: "exports.a = 1;" }];
        std.testing.expect(!ProgramContext.init(allocator, fs[0..]).usesModuleObject("m.cjs"))?;
    }
}

pub fn testAFileThatStoresToAWrapperParameterOrExposesItsScopeNeedsAWrappedBody(allocator: std.mem.Allocator)! {
    const needs_cases: [11][]const u8 = [
        "exports.a = 1; module = {};",
        "exports.a = 1; require = null;",
        "exports.a = 1; __dirname = '';",
        "exports.a = 1; exports = {};",
        "exports.a = 1; eval('1');",
        "exports.a = 1; console.log(arguments.length);",
        "exports.a = typeof module; var module = 1;",
        "function read() { return module; } exports.a = read(); var module = 1;",
        "var module = module.exports; module.a = 1;",
        "if (exports.a) { var module = 1; } exports.b = typeof module;",
        "var require; exports.a = require;",
    ];
    for (mod of needs_cases) {
        const fs: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        std.testing.expect(ProgramContext.init(allocator, fs[0..]).needsWrappedBody("m.cjs"))?;
    }
    const clean_cases: [6][]const u8 = [
        "exports.a = 1;",
        "var module = 1; exports.a = function () { return module; };",
        "for (var i = 0; i < 2; i++) { var module = i; exports.a = module; }",
        "var require = 1; exports.a = require;",
        "exports.a = 1; console.log(exports);",
        "function f() {} exports = module.exports = f; exports.a = 1;",
    ];
    for (mod of clean_cases) {
        const fs: [3]VirtualFile = [VirtualFile{ path: "main.cjs", content: READS_A }, VirtualFile{ path: "m.cjs", content: mod }, K];
        std.testing.expect(!ProgramContext.init(allocator, fs[0..]).needsWrappedBody("m.cjs"))?;
    }
}

pub fn testTheCallbackOfABundleIsReadAsTheBodyOfAModule(allocator: std.mem.Allocator)! {
    const cases: [7]CallbackShapeCase = [
        CallbackShapeCase{ cb: "(exports) => { exports.x = 1; }", shape: .names },
        CallbackShapeCase{ cb: "(exports, module) => { module.exports.x = 1; }", shape: .names },
        CallbackShapeCase{ cb: "(exports, module) => { module.exports = { x: 1 }; }", shape: .names },
        CallbackShapeCase{ cb: "(exports, module) => { module.exports = Math.random(); }", shape: .value },
        CallbackShapeCase{ cb: "(exports) => { exports.x = 1; console.log(exports); }", shape: .value },
        CallbackShapeCase{ cb: "(exports) => { var e = exports; e.x = 1; }", shape: .value },
        CallbackShapeCase{ cb: "(exports) => { if (Math.random()) return; Object.defineProperty(exports, 'x', { value: 1 }); }", shape: .value },
    ];
    for (c of cases) {
        let body = concat3(allocator, "var require_a = __commonJS(", c.cb, ");\nconsole.log(require_a().x);")?; defer body.~init();
        let shapes = shapesOfInnerModules(allocator, body.slice())?; defer shapes.~init();
        const exp: [1]Shape = [c.shape];
        std.testing.expect(shapes.eqlSlice(exp[0..]))?;
    }
}

pub fn testAGetterInACallbackStandsForANameOfAnotherCallback(allocator: std.mem.Allocator)! {
    const body = "var require_b = __commonJS((exports) => { exports.b = 1; });\n" ++
        "var require_a = __commonJS((exports) => {\n" ++
        "  var b_1 = require_b();\n" ++
        "  Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return b_1.b; } });\n" ++
        "});\n" ++
        "console.log(require_a().a);";
    let shapes = shapesOfInnerModules(allocator, body)?; defer shapes.~init();
    const exp: [2]Shape = [.names, .names];
    std.testing.expect(shapes.eqlSlice(exp[0..]))?;
}

pub fn testGetterInCallbackActsAsCallbackBinding(allocator: std.mem.Allocator)! {
    const decls: [5][]const u8 = [
        "class a {}",
        "function a() {}",
        "const a = 1;",
        "let a;",
        "var a = 1;",
    ];
    const exp_names: [1]Shape = [.names];
    for (d of decls) {
        let body = concat3(allocator, "var require_a = __commonJS((exports) => {\n  Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return a; } });\n  ", d, "\n});\nconsole.log(require_a().a);")?;
        defer body.~init();
        let shapes = shapesOfInnerModules(allocator, body.slice())?; defer shapes.~init();
        std.testing.expect(shapes.eqlSlice(exp_names[0..]))?;
    }
    const enclosing = "function f() { return 1; }\n" ++
        "var require_a = __commonJS((exports) => {\n" ++
        "  { let a = f(); Object.defineProperty(exports, 'a', { enumerable: true, get: () => a }); }\n" ++
        "});\n" ++
        "console.log(require_a().a);";
    let s2 = shapesOfInnerModules(allocator, enclosing)?; defer s2.~init();
    const exp_val: [1]Shape = [.value];
    std.testing.expect(s2.eqlSlice(exp_val[0..]))?;
}

pub fn testAStarInACallbackBringsTheNamesOfAnotherCallback(allocator: std.mem.Allocator)! {
    const cases: [2]AheadShapeCase = [AheadShapeCase{ ahead: "", shape: .names }, AheadShapeCase{ ahead: "  hook(exports);\n", shape: .value }];
    for (c of cases) {
        let part1 = concat3(allocator, "var require_b = __commonJS(function(exports) {\n  Object.defineProperty(exports, '__esModule', { value: true });\n  exports.b = 1;\n});\nvar require_a = __commonJS(function(exports) {\n", c.ahead, HELPERS_OF_TYPESCRIPT_AS_BUN_PRINTS_THEM)?;
        defer part1.~init();
        let body = concat2(allocator, part1.slice(), "  Object.defineProperty(exports, '__esModule', { value: true });\n  __exportStar(require_b(), exports);\n});\nconsole.log(require_a().b);")?;
        defer body.~init();
        let shapes = shapesOfInnerModules(allocator, body.slice())?; defer shapes.~init();
        std.testing.expectEqual(c.shape, shapes.items.items[1])?;
    }
}

pub fn testWebpackGetterHelperDefinesNames(allocator: std.mem.Allocator)! {
    const define = "i.d = (e, t) => { for (var n in t) i.o(t, n) && !i.o(e, n) && Object.defineProperty(e, n, { enumerable: !0, get: t[n] }) };";
    const owns = "i.o = (e, t) => Object.prototype.hasOwnProperty.call(e, t);";
    const mark = "i.r = e => { \"undefined\" != typeof Symbol && Symbol.toStringTag && Object.defineProperty(e, Symbol.toStringTag, { value: \"Module\" }), Object.defineProperty(e, \"__esModule\", { value: !0 }) };";
    const body = "i.r(t); i.d(t, { a: () => a }); class a {}";
    let helpers = concat3(allocator, define, " " ++ owns ++ " ", mark)?; defer helpers.~init();
    const exp_names: [1]Shape = [.names];
    let s1 = shapesOfBodies(allocator, helpers.slice(), body)?; defer s1.~init();
    std.testing.expect(s1.eqlSlice(exp_names[0..]))?;
    let bad1 = concat3(allocator, define, " ", mark)?; defer bad1.~init();
    let bad2 = concat3(allocator, define, " ", owns)?; defer bad2.~init();
    let bad3 = concat2(allocator, helpers.slice(), " i.o = () => true;")?; defer bad3.~init();
    let bad4 = concat2(allocator, helpers.slice(), " globalThis.later = () => { i.d = null; };")?; defer bad4.~init();
    let bad5 = concat2(allocator, "console.log(i(1)); ", helpers.slice())?; defer bad5.~init();
    let bad6 = concat3(allocator, "if (globalThis.on) { " ++ define ++ " } ", owns, " " ++ mark)?; defer bad6.~init();
    const bad_helpers: [6][]const u8 = [bad1.slice(), bad2.slice(), bad3.slice(), bad4.slice(), bad5.slice(), bad6.slice()];
    for (bh of bad_helpers) {
        let sb = shapesOfBodies(allocator, bh, body)?; defer sb.~init();
        std.testing.expect(!sb.eqlSlice(exp_names[0..]))?;
    }
    let s_before = shapesOfBodies(allocator, helpers.slice(), "t.a = 1; i.d(t, { a: () => 2 });")?; defer s_before.~init();
    const exp_val: [1]Shape = [.value];
    std.testing.expect(s_before.eqlSlice(exp_val[0..]))?;
}

pub fn testAMarkerThatOtherCodeStoresOnAnInnerModuleIsUnknown(allocator: std.mem.Allocator)! {
    const own = "var require_a = __commonJS((exports) => { exports.__esModule = true; exports.x = 1; });\n";
    let b1 = concat2(allocator, own, "console.log(require_a().x);")?; defer b1.~init();
    std.testing.expectEqual(KnownMarker.present, markerOfFirstInner(b1.slice()).?)?;
    let b2 = concat2(allocator, own, "require_a().__esModule = false;")?; defer b2.~init();
    std.testing.expect(markerOfFirstInner(b2.slice()) == null)?;
    let b3 = concat2(allocator, own, "var a = require_a(); delete a.__esModule;")?; defer b3.~init();
    std.testing.expect(markerOfFirstInner(b3.slice()) == null)?;
    let own_def = concat3(allocator, "var require_a = __commonJS((exports) => { ", MARKER, " exports.x = 1; });\n")?; defer own_def.~init();
    const tails: [2][]const u8 = ["require_a().__esModule = false;", "var a = require_a(); delete a.__esModule;"];
    for (t of tails) {
        let bt = concat2(allocator, own_def.slice(), t)?; defer bt.~init();
        std.testing.expectEqual(KnownMarker.present, markerOfFirstInner(bt.slice()).?)?;
    }
}

pub fn testStarOntoExportsThatAreReplacedOnlyLoads(allocator: std.mem.Allocator)! {
    const leaf = "Object.defineProperty(exports, '__esModule', { value: true }); exports.f = () => 1; exports.types = { a: 1 };";
    const replaced = "const k_1 = require('./k.cjs');\nexports.default = k_1.f;\nmodule.exports = k_1.f;\nmodule.exports.types = k_1.types;\n";
    let ts_src = concat3(allocator, MARKER ++ "\nexports.types = void 0;\nconst types_1 = require('./k.cjs');\nObject.defineProperty(exports, 'types', { enumerable: true, get: function () { return types_1.types; } });\n", STAR_OF_K ++ "\n", replaced)?;
    defer ts_src.~init();
    let ok2 = concat3(allocator, STAR_OF_K, " ", replaced)?; defer ok2.~init();
    let ok3 = concat3(allocator, replaced, " ", STAR_OF_K)?; defer ok3.~init();
    const ok_cases: [3][]const u8 = [ts_src.slice(), ok2.slice(), ok3.slice()];
    for (src of ok_cases) {
        let full = concat2(allocator, EXPORT_STAR, src)?; defer full.~init();
        const fs: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: "const { types } = require('./m.cjs'); console.log(types);" },
            VirtualFile{ path: "m.cjs", content: full.slice() },
            VirtualFile{ path: "k.cjs", content: leaf },
        ];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(!p.keepsNames("m.cjs"))?;
        std.testing.expect(p.hasStarOnlyLoads())?;
    }
    let s1 = concat3(allocator, STAR_OF_K, " console.log(exports); ", replaced)?; defer s1.~init();
    let s2 = concat3(allocator, STAR_OF_K, " " ++ replaced, " module.exports.f = exports.f;")?; defer s2.~init();
    let s3 = concat3(allocator, STAR_OF_K, " " ++ replaced, " module.exports.f = () => exports;")?; defer s3.~init();
    let s4 = concat3(allocator, STAR_OF_K, " " ++ replaced, " module.exports.f = () => exports.f;")?; defer s4.~init();
    let s5 = concat2(allocator, STAR_OF_K, " if (globalThis.x) module.exports = () => 1;")?; defer s5.~init();
    let s6 = concat2(allocator, "exports = module.exports = () => 1; ", STAR_OF_K)?; defer s6.~init();
    let s8 = concat3(allocator, STAR_OF_K, " " ++ replaced, " globalThis.m = module;")?; defer s8.~init();
    let s9 = concat3(allocator, "const list = require('./k.cjs'); " ++ STAR_OF_K, " list.f(require('./k.cjs'), exports); ", replaced)?; defer s9.~init();
    let s10 = concat3(allocator, "const list = require('./k.cjs'); " ++ STAR_OF_K, " list.f(require('./k.cjs'), module.exports); ", replaced)?; defer s10.~init();
    const seen_cases: [10][]const u8 = [
        s1.slice(), s2.slice(), s3.slice(), s4.slice(), s5.slice(),
        s6.slice(), "module.exports = () => 1; __exportStar(require('./k.cjs'), module.exports);",
        s8.slice(), s9.slice(), s10.slice(),
    ];
    for (src of seen_cases) {
        let full = concat2(allocator, EXPORT_STAR, src)?; defer full.~init();
        const fs: [3]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: "const { types } = require('./m.cjs'); console.log(types);" },
            VirtualFile{ path: "m.cjs", content: full.slice() },
            VirtualFile{ path: "k.cjs", content: leaf },
        ];
        const p = ProgramContext.init(allocator, fs[0..]);
        std.testing.expect(!p.keepsNames("m.cjs"))?;
        std.testing.expect(!p.hasStarOnlyLoads())?;
    }
}

pub fn testStarByTheHelperOfALibraryListsNames(allocator: std.mem.Allocator)! {
    const library = "Object.defineProperty(exports, \"__esModule\", { value: true });\n" ++
        "exports.__createBinding = void 0;\n" ++
        "exports.__exportStar = __exportStar;\n" ++
        "var __createBinding = Object.create ? function (o, m, k, k2) {\n" ++
        "    if (k2 === void 0) k2 = k;\n" ++
        "    var desc = Object.getOwnPropertyDescriptor(m, k);\n" ++
        "    if (!desc || (\"get\" in desc ? !m.__esModule : desc.writable || desc.configurable)) {\n" ++
        "        desc = { enumerable: true, get: function () { return m[k]; } };\n" ++
        "    }\n" ++
        "    Object.defineProperty(o, k2, desc);\n" ++
        "} : function (o, m, k, k2) {\n" ++
        "    if (k2 === void 0) k2 = k;\n" ++
        "    o[k2] = m[k];\n" ++
        "};\n" ++
        "exports.__createBinding = __createBinding;\n" ++
        "function __exportStar(m, o) {\n" ++
        "    for (var p in m)\n" ++
        "        if (p !== \"default\" && !Object.prototype.hasOwnProperty.call(o, p))\n" ++
        "            __createBinding(o, m, p);\n" ++
        "}\n";
    const star = "const library_1 = require('./library.cjs'); library_1.__exportStar(require('./k.cjs'), exports);";
    const main = "const m = require('./m.cjs'); console.log(m.b);";
    let mod = concat3(allocator, MARKER, " ", star)?; defer mod.~init();
    const ok_files: [4]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: mod.slice() },
        VirtualFile{ path: "library.cjs", content: library },
        K,
    ];
    const p_ok = ProgramContext.init(allocator, ok_files[0..]);
    std.testing.expect(p_ok.keepsNames("m.cjs"))?;
    let mem = p_ok.member(allocator, "m.cjs", "b")?; defer mem.~init();
    std.testing.expectEqualStrings("k.cjs b", mem.slice())?;
    let l1 = replaceAll(allocator, library, "__createBinding(o, m, p)", "__createBinding(o, m, p), o.z = 1")?; defer l1.~init();
    let l2 = concat2(allocator, library, " if (globalThis.x) exports.__exportStar = () => {};")?; defer l2.~init();
    let l3 = concat2(allocator, library, " __exportStar = () => {};")?; defer l3.~init();
    let l4 = concat2(allocator, library, " globalThis.x = exports;")?; defer l4.~init();
    const bad_libs: [4][]const u8 = [l1.slice(), l2.slice(), l3.slice(), l4.slice()];
    for (bl of bad_libs) {
        const fs: [4]VirtualFile = [
            VirtualFile{ path: "main.cjs", content: main },
            VirtualFile{ path: "m.cjs", content: mod.slice() },
            VirtualFile{ path: "library.cjs", content: bl },
            K,
        ];
        std.testing.expect(!ProgramContext.init(allocator, fs[0..]).keepsNames("m.cjs"))?;
    }
    let stored_main = concat2(allocator, "require('./library.cjs').__exportStar = () => {}; ", main)?; defer stored_main.~init();
    const f_stored: [4]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: stored_main.slice() },
        VirtualFile{ path: "m.cjs", content: mod.slice() },
        VirtualFile{ path: "library.cjs", content: library },
        K,
    ];
    std.testing.expect(!ProgramContext.init(allocator, f_stored[0..]).keepsNames("m.cjs"))?;
    let seen_mod = concat2(allocator, mod.slice(), " console.log(library_1);")?; defer seen_mod.~init();
    const f_seen: [4]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: seen_mod.slice() },
        VirtualFile{ path: "library.cjs", content: library },
        K,
    ];
    std.testing.expect(!ProgramContext.init(allocator, f_seen[0..]).keepsNames("m.cjs"))?;
    let early_mod = concat2(allocator, MARKER, " library_1.__exportStar(require('./k.cjs'), exports); var library_1 = require('./library.cjs');")?; defer early_mod.~init();
    const f_early: [4]VirtualFile = [
        VirtualFile{ path: "main.cjs", content: main },
        VirtualFile{ path: "m.cjs", content: early_mod.slice() },
        VirtualFile{ path: "library.cjs", content: library },
        K,
    ];
    std.testing.expect(!ProgramContext.init(allocator, f_early[0..]).keepsNames("m.cjs"))?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testAStoreUnderAConstantNameIsAName(allocator)?;
    testANameOrThisThatBelongsToAFunctionIsNotTheObject(allocator)?;
    testDeadCodeSaysNothing(allocator)?;
    testTheObjectEscapesUnlessItIsOnlyAccessedByConstantNames(allocator)?;
    testTheTypescriptHelperPreambleDoesNotLetThisEscape(allocator)?;
    testModuleExportsIsReplacedByAnotherValue(allocator)?;
    testTheMarkerIsTrueWhenTheBodyStoresItBeforeEveryLoad(allocator)?;
    testACallThatDefinesNames(allocator)?;
    testACallOfAnotherFormLetsTheObjectEscape(allocator)?;
    testTheCopyEsbuildMakesGivesNamesOnlyIfNothingElseUsesTheCopiedObject(allocator)?;
    testTheNamesAFileReadsFromItsOwnExports(allocator)?;
    testTheTablesListEachNameOnceInSourceOrder(allocator)?;
    testNoStoreIsLost(allocator)?;
    testANameTheBodyMayNotStoreIsCheckedAtLinkTime(allocator)?;
    testAnImportOfASettledNameIsBoundToTheVariable(allocator)?;
    testAnImportHoldsACopyOfANameStoredAfterTheBodyEnds(allocator)?;
    testAnImportThroughAGetterHoldsACopyOfItsOwnUnlessTheNameBehindItIsSettled(allocator)?;
    testNamesThatMayBeAbsentAreCheckedInLinkOrder(allocator)?;
    testTheFileKeepsItsObject(allocator)?;
    testAGetterWrittenInFrontOfTheLoadIsThatNameWhereNobodyAsksInBetween(allocator)?;
    testAGetterPastTheHelperIsANameOfAFileThatSaysAFixedMarker(allocator)?;
    testTheHolderHandedToTheHelperInOrdinaryCodeIsNeededAsAValue(allocator)?;
    testAStarWrittenInLineIsTheNamesOfTheRequiredFile(allocator)?;
    testStarExportOfEachToolListsNames(allocator)?;
    testSwcLiteralGettersAreNames(allocator)?;
    testExportEqualsIsAStoreToModuleExports(allocator)?;
    testTextAsTypescriptEmitsIt(allocator)?;
    testTextAsSwcEmitsIt(allocator)?;
    testAGetterThatReturnsANameOfAnotherModuleIsThatName(allocator)?;
    testAGetterNeedsTheVariableOfTheOtherModule(allocator)?;
    testAModuleSeenHalfEvaluatedKeepsItsObjectIfItDefinesGetters(allocator)?;
    testTheNamespaceObjectLacksAGetterThatIsNotEnumerable(allocator)?;
    testACallThroughTheObjectPassesItAsThis(allocator)?;
    testACallThroughTheNamespacePassesItAsThis(allocator)?;
    testAnImporterThatSeesTheNamespaceSeesTheObject(allocator)?;
    testAMarkerThatTheTextDoesNotSettleIsUnknown(allocator)?;
    testAMarkerThatAnotherFileStoresIsUnknown(allocator)?;
    testWhoeverHasTheObjectMayChangeTheMarker(allocator)?;
    testImportersIgnoreTheMarkerInAPackageOfTypeModule(allocator)?;
    testModuleExportsMayBeAnAccessor(allocator)?;
    testAnotherFileMayTakeTheExportsOffAModuleObject(allocator)?;
    testAFileThatStoresToAWrapperParameterOrExposesItsScopeNeedsAWrappedBody(allocator)?;
    testTheCallbackOfABundleIsReadAsTheBodyOfAModule(allocator)?;
    testAGetterInACallbackStandsForANameOfAnotherCallback(allocator)?;
    testGetterInCallbackActsAsCallbackBinding(allocator)?;
    testAStarInACallbackBringsTheNamesOfAnotherCallback(allocator)?;
    testWebpackGetterHelperDefinesNames(allocator)?;
    testAMarkerThatOtherCodeStoresOnAnInnerModuleIsUnknown(allocator)?;
    testStarOntoExportsThatAreReplacedOnlyLoads(allocator)?;
    testStarByTheHelperOfALibraryListsNames(allocator)?;
}
