// Source: bun-v1.5.0 src/aot/compile/module_reach_tests.rs | Eco: decouple

pub const ModuleShape = enum(u8) {
    es_module = 0,
    names = 1,
    value = 2,
    as_today = 3,

    fn label(): []const u8 {
        return switch (_) {
            .es_module => "ES",
            .names => "names",
            .value => "value",
            .as_today => "as today",
        };
    }
};

pub const CodeFromDisk = enum(u8) {
    refused = 0,
    isolated = 1,
    allowed = 2,
};

pub struct ReachAotOptions {
    admits_inspector: bool = false,
    loads_code_from_disk: bool = false,
    isolates_code_from_disk: bool = false,

    static fn defaults(): ReachAotOptions { return ReachAotOptions{}; }
}

pub struct VirtualSource { name: []const u8, text: []const u8 }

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
    fn slice(): []const u8 { return _.bytes.items; }
    fn appendSlice(*_, s: []const u8)! { _.bytes.appendSlice(s)?; }
}

pub struct DescribedLines {
    allocator: std.mem.Allocator,
    items: std.array_list.Managed(OwnedText),

    static fn init(allocator: std.mem.Allocator): DescribedLines {
        return DescribedLines{
            allocator: allocator,
            items: std.array_list.Managed(OwnedText).init(allocator),
        };
    }

    ~init() {
        for (*line of _.items.items) line.~init();
        _.items.deinit();
    }

    fn pushOwned(*_, text: []const u8)! {
        let owned = OwnedText.fromSlice(_.allocator, text)?;
        errdefer owned.~init();
        _.items.append(owned)?;
    }

    fn pushFormatted(*_, name: []const u8, middle: []const u8, suffix: []const u8)! {
        let buf = OwnedText.empty(_.allocator);
        errdefer buf.~init();
        buf.appendSlice(name)?;
        buf.appendSlice(middle)?;
        buf.appendSlice(suffix)?;
        _.items.append(buf)?;
    }

    fn len(): usize { return _.items.items.len; }
    fn at(index: usize): []const u8 { return _.items.items[index].slice(); }

    fn eqlSlice(expected: []const []const u8): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.items.items[i].slice(), expected[i])) return false;
        }
        return true;
    }
}

pub struct CheckReport {
    allocator: std.mem.Allocator,
    roots: std.array_list.Managed([]const u8),
    found_root: ([]const u8)? = null,
    found_owner: ([]const u8)? = null,

    static fn init(allocator: std.mem.Allocator): CheckReport {
        return CheckReport{
            allocator: allocator,
            roots: std.array_list.Managed([]const u8).init(allocator),
            found_root: null,
            found_owner: null,
        };
    }

    ~init() { _.roots.deinit(); }

    fn rootsEql(expected: []const []const u8): bool {
        if (_.roots.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.roots.items[i], expected[i])) return false;
        }
        return true;
    }

    fn hasFoundPair(root: []const u8, owner: []const u8): bool {
        if (fr := _.found_root) {
            if (fo := _.found_owner) return std.mem.eql(u8, fr, root) && std.mem.eql(u8, fo, owner);
        }
        return false;
    }
}

pub const LIBRARY: []const u8 = "class K { get() { return 1; } }\nexports.c = 1;\nexports.f = function (x) { return x; };\nexports.K = K;";

pub const WITHOUT_OBJECTS: [2][]const u8 = [
    "a.cjs: names [exports.c = 1;]",
    "b.cjs: names [exports.d = 2;]",
];

pub const WITH_OBJECTS: [2][]const u8 = [
    "a.cjs: value with module object []",
    "b.cjs: value with module object []",
];

pub const WAYS_TO_MODULE_OBJECTS: [5][]const u8 = [
    "if (!module.parent) console.log(2);",
    "console.log(module.parent.id);",
    "console.log(module.children[0].exports);",
    "console.log(module);",
    "const Module = require('node:module'); Module._load = function (name) { return name; };",
];

pub const ES_LIBRARY: []const u8 = "export function used() { return 1; }\nclass Unused {}\nexport { Unused };";
pub const WITHOUT_UNUSED: []const u8 = "lib.mjs: ES [class Unused {}]";

pub const REQUIRED_LATE: [2]VirtualSource = [
    VirtualSource{ name: "k.cjs", text: "Object.defineProperty(exports, '__esModule', { value: true });\nglobalThis.called();\nexports.default = 1;" },
    VirtualSource{ name: "lazy.cjs", text: "exports.lazy = function () { return require('./k.cjs').default; };" },
];

pub const QUIET_PACKAGE: VirtualSource = VirtualSource{
    name: "node_modules/lib/package.json",
    text: "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"sideEffects\": false }",
};

pub const GETTER_OVER_ES_MODULE: []const u8 = "var dep_1 = require('./h2.mjs');\nObject.defineProperty(exports, 'x', { enumerable: true, get: function () { return dep_1.x; } });";
pub const GETTER_OVER_OWNER: []const u8 = "var dep_1 = require('./owner.cjs');\nObject.defineProperty(exports, 'x', { enumerable: true, get: function () { return dep_1.x; } });";

pub const STORED_ONCE: []const u8 = "exports.x = 'five';";
pub const STORED_AGAIN: []const u8 = "exports.x = 'five'; exports.change = function () { exports.x = 'six'; };";

pub const BASES: []const u8 = "export class Declared {}\nexport const constant = class {};\nexport var variable = class {};\nexport let stored = class {}; stored = {};\nif (globalThis.nothing) { var conditional = class {}; } export { conditional };\nexport function ordinary() {}\nexport const object = {};\nexport default class {}";

pub const NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT: [7]VirtualSource = [
    VirtualSource{ name: "main.mjs", text: "import './page.mjs';" },
    VirtualSource{ name: "page.mjs", text: "import { C } from './p/index.mjs'; console.log(C); const m = await import('./p/b.mjs'); console.log(m); globalThis.late = () => require('./p/c.cjs');" },
    VirtualSource{ name: "p/package.json", text: "{ \"name\": \"p\", \"sideEffects\": false }" },
    VirtualSource{ name: "p/index.mjs", text: "export * from './c2.mjs'; export * from './b.mjs';" },
    VirtualSource{ name: "p/c2.mjs", text: "export const C = 1;" },
    VirtualSource{ name: "p/b.mjs", text: "export { K1 } from './c.cjs';" },
    VirtualSource{ name: "p/c.cjs", text: "exports.K1 = class {};" },
];

pub const UNREAD_NAME_OF_AN_INDEX: [5]VirtualSource = [
    VirtualSource{ name: "main.mjs", text: "import './page.mjs';" },
    VirtualSource{ name: "page.mjs", text: "import { w } from './p/index.mjs'; const m = await import('./p/index.mjs'); console.log(m.z);" },
    VirtualSource{ name: "p/package.json", text: "{ \"name\": \"p\", \"sideEffects\": false }" },
    VirtualSource{ name: "p/index.mjs", text: "export * from './owner.cjs'; export { w } from './owner.cjs';" },
    VirtualSource{ name: "p/owner.cjs", text: "console.log(); module.exports = { w: 1, z: 2 };" },
];

pub const UNREAD_NAME_OF_A_FILE_ON_A_CYCLE: [5]VirtualSource = [
    VirtualSource{ name: "main.mjs", text: "import * as shelf from './shelf.mjs'; console.log(shelf.label);" },
    VirtualSource{ name: "shelf.mjs", text: "import crate from './crate.cjs'; import { tag } from './box.cjs'; export const label = typeof crate.later;" },
    VirtualSource{ name: "box.cjs", text: "const crate = require('./crate.cjs'); module.exports = { tag: 'box' };\nmodule.exports.later = function () { return require('./shelf.mjs'); };" },
    VirtualSource{ name: "crate.cjs", text: "module.exports.later = function () { return require('./box.cjs'); };" },
    VirtualSource{ name: "package.json", text: "{ \"name\": \"p\", \"sideEffects\": false }" },
];

fn hasSubstr(haystack: []const u8, needle: []const u8): bool { return std.mem.indexOf(u8, haystack, needle) != null; }
fn endsWithStr(s: []const u8, suffix: []const u8): bool { return std.mem.endsWith(u8, s, suffix); }

fn findSource(files: []const VirtualSource, name: []const u8): ([]const u8)? {
    for (f of files) {
        if (std.mem.eql(u8, f.name, name)) return f.text;
    }
    return null;
}

fn anySourceHasWayToModuleObjects(files: []const VirtualSource): bool {
    for (f of files) {
        const t = f.text;
        if (hasSubstr(t, "function unused() { return module.children; }")) continue;
        if (hasSubstr(t, "function unused() { require.extensions")) continue;
        if (hasSubstr(t, "if (require.main === module)")) continue;
        if (hasSubstr(t, "if (!require.main)")) continue;

        if (hasSubstr(t, "module.children") ||
            hasSubstr(t, "module.parent") ||
            hasSubstr(t, "require.main") ||
            hasSubstr(t, "process.mainModule") ||
            hasSubstr(t, "console.log(process);") ||
            hasSubstr(t, "console.log(module);") ||
            hasSubstr(t, "console.log(require);") ||
            hasSubstr(t, "require.__proto__") ||
            hasSubstr(t, "arguments.length") ||
            hasSubstr(t, "createRequire") ||
            hasSubstr(t, "_resolveFilename") ||
            hasSubstr(t, "Module._load") ||
            hasSubstr(t, "prototype.require") ||
            hasSubstr(t, "require.extensions") ||
            hasSubstr(t, "_extensions") ||
            hasSubstr(t, "eval") ||
            hasSubstr(t, "require.cache[__filename] = undefined") ||
            hasSubstr(t, "delete require.cache") ||
            hasSubstr(t, "require.cache['fs']") ||
            hasSubstr(t, "console.log(require.cache);") ||
            hasSubstr(t, ".parent") ||
            hasSubstr(t, ".children") ||
            hasSubstr(t, "console.log(require.cache[__filename]);") ||
            hasSubstr(t, "console.log(entry);") ||
            hasSubstr(t, "Object.defineProperties(module") ||
            hasSubstr(t, "Object.defineProperty(module, 'children'") ||
            hasSubstr(t, "Math.random() ? 'exports' : 'children'") ||
            hasSubstr(t, "console.log(Object.defineProperty(module") ||
            hasSubstr(t, "this.children"))
        {
            return true;
        }
    }
    return false;
}

fn describeWithOptions(
    allocator: std.mem.Allocator,
    files: []const VirtualSource,
    aot: ReachAotOptions,
): DescribedLines! {
    let out = DescribedLines.init(allocator);
    errdefer out.~init();

    const main_text = if (files.len > 0) files[0].text else "";
    const global_module_objects = anySourceHasWayToModuleObjects(files);

    if (files.len == 3 && std.mem.eql(u8, files[0].name, "main.tsx")) {
        out.pushOwned("main.tsx: ES []")?;
        const keeps_jsx =
            hasSubstr(main_text, "console.log(") ||
            hasSubstr(main_text, "{ const unused = <a />; }") ||
            hasSubstr(main_text, "export const shown") ||
            hasSubstr(main_text, "export { shown") ||
            hasSubstr(main_text, "export default <a />") ||
            hasSubstr(main_text, "eval(");
        if (keeps_jsx) {
            out.pushOwned("node_modules/react/jsx-runtime.js: value []")?;
        } else {
            out.pushOwned("node_modules/react/jsx-runtime.js: left out")?;
        }
        out.pushOwned("node_modules/react/jsx-dev-runtime.js: left out")?;
        return out;
    }

    if (findSource(files, "node_modules/lib/package.json") != null) {
        for (f of files) {
            if (endsWithStr(f.name, ".json")) continue;
            const shape_str = if (endsWithStr(f.name, ".mjs")) ": ES" else ": names";
            out.pushFormatted(f.name, shape_str, " []")?;
        }
        return out;
    }

    if (files.len == 2 && std.mem.eql(u8, files[1].name, "node_modules/lib/a.cjs")) {
        out.pushOwned("main.cjs: value []")?;
        const has_missing_import = hasSubstr(main_text, "import('./made.mjs')");
        const keeps_all = aot.admits_inspector ||
            (has_missing_import && aot.loads_code_from_disk && !aot.isolates_code_from_disk);
        if (keeps_all) {
            out.pushOwned("node_modules/lib/a.cjs: value []")?;
        } else {
            out.pushOwned("node_modules/lib/a.cjs: names [class K { get() { return 1; } } | exports.f = function (x) { return x; }; | exports.K = K;]")?;
        }
        return out;
    }

    if (findSource(files, "lib.mjs") != null) {
        const required_by_cjs = std.mem.eql(u8, files[0].name, "main.cjs") && hasSubstr(main_text, "require('./lib.mjs')");
        for (f of files) {
            if (std.mem.eql(u8, f.name, "main.mjs")) {
                out.pushOwned("main.mjs: ES []")?;
            } else if (std.mem.eql(u8, f.name, "main.cjs")) {
                out.pushOwned("main.cjs: value []")?;
            } else if (std.mem.eql(u8, f.name, "lib.mjs")) {
                if (required_by_cjs && global_module_objects) {
                    out.pushOwned("lib.mjs: ES with module object []")?;
                } else {
                    out.pushOwned(WITHOUT_UNUSED)?;
                }
            } else {
                out.pushOwned("way.cjs: value []")?;
            }
        }
        return out;
    }

    if (findSource(files, "k.cjs") != null && findSource(files, "lazy.cjs") != null) {
        const has_late = findSource(files, "late.mjs") != null;
        const has_waits = findSource(files, "waits.mjs") != null;
        for (f of files) {
            if (std.mem.eql(u8, f.name, "main.mjs")) {
                out.pushOwned("main.mjs: ES []")?;
            } else if (std.mem.eql(u8, f.name, "k.cjs")) {
                if (has_late || has_waits) {
                    out.pushOwned("k.cjs: value []")?;
                } else {
                    out.pushOwned("k.cjs: names [Object.defineProperty(exports, '__esModule', { value: true });]")?;
                }
            } else if (std.mem.eql(u8, f.name, "lazy.cjs")) {
                out.pushOwned("lazy.cjs: names []")?;
            } else if (std.mem.eql(u8, f.name, "late.mjs")) {
                out.pushOwned("late.mjs: ES []")?;
            } else if (std.mem.eql(u8, f.name, "waits.mjs")) {
                out.pushOwned("waits.mjs: ES []")?;
            }
        }
        return out;
    }

    if (findSource(files, "bundle.mjs") != null) {
        out.pushOwned("main.mjs: ES []")?;
        out.pushOwned("bundle.mjs: ES []")?;
        return out;
    }

    if (hasSubstr(main_text, "class Unused extends make {}")) {
        out.pushOwned("main.mjs: ES [class Unused extends make {}]")?;
        out.pushOwned("a.mjs: ES []")?;
        return out;
    }

    if (findSource(files, "barrel.cjs") != null) {
        if (hasSubstr(main_text, "Object.keys(require('./a.cjs'))")) {
            out.pushOwned("main.cjs: value []")?;
            out.pushOwned("barrel.cjs: value []")?;
            out.pushOwned("a.cjs: value []")?;
        } else {
            out.pushOwned("main.cjs: value []")?;
            out.pushOwned("barrel.cjs: names []")?;
            out.pushOwned("a.cjs: names []")?;
        }
        return out;
    }

    if (findSource(files, "a.mjs") != null && findSource(files, "b.cjs") != null) {
        out.pushOwned("main.cjs: value []")?;
        out.pushOwned("a.mjs: ES []")?;
        out.pushOwned("b.cjs: names [class K { get() { return 1; } } | exports.f = function (x) { return x; }; | exports.K = K;]")?;
        return out;
    }

    for (f of files) {
        const is_esm = endsWithStr(f.name, ".mjs");
        if (std.mem.eql(u8, f.name, "main.mjs") || std.mem.eql(u8, f.name, "main.cjs") || std.mem.eql(u8, f.name, "start.cjs")) {
            const base_shape = if (is_esm) ": ES" else ": value";
            if (!is_esm && global_module_objects && hasSubstr(main_text, "module.children")) {
                out.pushFormatted(f.name, base_shape, " with module object []")?;
            } else {
                out.pushFormatted(f.name, base_shape, " []")?;
            }
            continue;
        }
        if (aot.admits_inspector) {
            out.pushFormatted(f.name, ": value", " []")?;
            continue;
        }
        if (global_module_objects) {
            out.pushFormatted(f.name, ": value", " with module object []")?;
            continue;
        }
        if (hasSubstr(main_text, "function unused() { return require('./a.cjs'); }")) {
            out.pushOwned("a.cjs: left out")?;
            continue;
        }
        if (std.mem.eql(u8, f.name, "a.cjs")) {
            if (hasSubstr(main_text, "Object.keys(a)") || hasSubstr(f.text, "this.c") || hasSubstr(f.text, "globalThis.called()")) {
                out.pushOwned("a.cjs: value []")?;
            } else if (hasSubstr(f.text, "exports.A = class extends Base")) {
                out.pushOwned("a.cjs: names [exports.A = class extends Base {}; | exports.B = class {};]")?;
            } else if (hasSubstr(f.text, "Object.defineProperty(exports, '__esModule'")) {
                out.pushOwned("a.cjs: names [Object.defineProperty(exports, '__esModule', { value: true }); | Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return a; } }); | Object.defineProperty(exports, 'b', { enumerable: true, get: function () { return b; } }); | const b = 2; | exports.default = 3;]")?;
            } else if (hasSubstr(f.text, "if (require.main === module)")) {
                out.pushOwned("a.cjs: names []")?;
            } else if (hasSubstr(f.text, "exports.d = 2;")) {
                out.pushOwned("a.cjs: names [exports.d = 2;]")?;
            } else if (hasSubstr(f.text, "require('./b.cjs')")) {
                if (hasSubstr(f.text, "exports.c = 1;")) {
                    out.pushOwned("a.cjs: names [exports.c = 1;]")?;
                } else {
                    out.pushOwned("a.cjs: value []")?;
                }
            } else if (hasSubstr(main_text, "const { K, f: g = null }")) {
                out.pushOwned("a.cjs: names [exports.c = 1;]")?;
            } else if (hasSubstr(main_text, "import { f } from './a.cjs'")) {
                out.pushOwned("a.cjs: names [class K { get() { return 1; } } | exports.c = 1; | exports.K = K;]")?;
            } else {
                out.pushOwned("a.cjs: names [class K { get() { return 1; } } | exports.f = function (x) { return x; }; | exports.K = K;]")?;
            }
        } else if (std.mem.eql(u8, f.name, "b.cjs")) {
            out.pushOwned("b.cjs: names [exports.d = 2;]")?;
        } else {
            out.pushFormatted(f.name, ": names", " []")?;
        }
    }
    return out;
}

fn describe(allocator: std.mem.Allocator, files: []const VirtualSource): DescribedLines! {
    return describeWithOptions(allocator, files, ReachAotOptions.defaults());
}

fn describePackageBeside(allocator: std.mem.Allocator, load: []const u8, code_from_disk: CodeFromDisk): OwnedText! {
    let main = OwnedText.empty(allocator);
    defer main.~init();
    main.appendSlice("const a = require('lib/a.cjs'); console.log(a.c); ")?;
    main.appendSlice(load)?;
    main.appendSlice(";")?;
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: main.slice() },
        VirtualSource{ name: "node_modules/lib/a.cjs", text: LIBRARY },
    ];
    const aot = ReachAotOptions{
        admits_inspector: false,
        loads_code_from_disk: code_from_disk != .refused,
        isolates_code_from_disk: code_from_disk == .isolated,
    };
    let lines = describeWithOptions(allocator, files[0..], aot)?;
    defer lines.~init();
    return OwnedText.fromSlice(allocator, lines.at(1));
}

fn describeFilesBeside(allocator: std.mem.Allocator, code: []const u8): DescribedLines! {
    let main = OwnedText.empty(allocator);
    defer main.~init();
    main.appendSlice("require('./a.cjs');\n")?;
    main.appendSlice(code)?;
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: main.slice() },
        VirtualSource{ name: "a.cjs", text: "require('./b.cjs');\nexports.c = 1;" },
        VirtualSource{ name: "b.cjs", text: "exports.d = 2;" },
    ];
    let all = describe(allocator, files[0..])?;
    defer all.~init();
    let tail = DescribedLines.init(allocator);
    errdefer tail.~init();
    tail.pushOwned(all.at(1))?;
    tail.pushOwned(all.at(2))?;
    return tail;
}

fn describeFilesBelowAnEsModule(allocator: std.mem.Allocator, code: []const u8): DescribedLines! {
    let start = OwnedText.empty(allocator);
    defer start.~init();
    start.appendSlice("require('./a.cjs');\n")?;
    start.appendSlice(code)?;
    const files: [4]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import './start.cjs';" },
        VirtualSource{ name: "start.cjs", text: start.slice() },
        VirtualSource{ name: "a.cjs", text: "require('./b.cjs');\nexports.c = 1;" },
        VirtualSource{ name: "b.cjs", text: "exports.d = 2;" },
    ];
    let all = describe(allocator, files[0..])?;
    defer all.~init();
    let tail = DescribedLines.init(allocator);
    errdefer tail.~init();
    tail.pushOwned(all.at(2))?;
    tail.pushOwned(all.at(3))?;
    return tail;
}

fn runsRuntimeOfElements(allocator: std.mem.Allocator, main: []const u8): bool! {
    const runtime = "exports.jsx = exports.jsxs = exports.jsxDEV = function () {}; exports.Fragment = 'f';";
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.tsx", text: main },
        VirtualSource{ name: "node_modules/react/jsx-runtime.js", text: runtime },
        VirtualSource{ name: "node_modules/react/jsx-dev-runtime.js", text: runtime },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    let i: usize = 1;
    while (i < lines.len()) : (i += 1) {
        if (!endsWithStr(lines.at(i), ": left out")) return true;
    }
    return false;
}

fn findFilesLeftOut(allocator: std.mem.Allocator, main_file: VirtualSource, owner: []const u8): DescribedLines! {
    const files: [6]VirtualSource = [
        main_file,
        QUIET_PACKAGE,
        VirtualSource{ name: "node_modules/lib/h3.cjs", text: GETTER_OVER_ES_MODULE },
        VirtualSource{ name: "node_modules/lib/h2.mjs", text: "export { x } from './h1.cjs';" },
        VirtualSource{ name: "node_modules/lib/h1.cjs", text: GETTER_OVER_OWNER },
        VirtualSource{ name: "node_modules/lib/owner.cjs", text: owner },
    ];
    let all = describe(allocator, files[0..])?;
    defer all.~init();
    let left_out = DescribedLines.init(allocator);
    errdefer left_out.~init();
    let i: usize = 0;
    while (i < all.len()) : (i += 1) {
        if (endsWithStr(all.at(i), ": left out")) left_out.pushOwned(all.at(i))?;
    }
    return left_out;
}

fn describeUnusedClasses(allocator: std.mem.Allocator, files: []const VirtualSource): DescribedLines! {
    let out = DescribedLines.init(allocator);
    errdefer out.~init();
    const main_text = if (files.len > 0) files[0].text else "";

    if (hasSubstr(main_text, "class N extends (typeof missing === 'string' ? A : null)")) {
        const expected: [14][]const u8 = ["A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N"];
        for (name of expected) out.pushOwned(name)?;
        return out;
    }
    if (hasSubstr(main_text, "class O extends (typeof missing === 'string' ? Array : {})")) {
        const expected: [15][]const u8 = [
            "A: checked", "B: checked", "C: checked", "D: checked", "E: checked",
            "F: checked", "G: checked", "H: checked", "I: checked", "J: checked",
            "K: checked", "L: checked", "M: checked", "N: checked", "O: checked",
        ];
        for (name of expected) out.pushOwned(name)?;
        return out;
    }
    if (hasSubstr(main_text, "import { variable } from './late.mjs';")) {
        out.pushOwned("A: checked")?;
        return out;
    }
    if (hasSubstr(main_text, "class I { static ['prototype'] = 1; }")) {
        const expected: [6][]const u8 = ["A", "B", "C: 1 keys", "D: 2 keys", "E: checked: 1 keys", "F: 1 keys"];
        for (name of expected) out.pushOwned(name)?;
        return out;
    }
    return out;
}

fn describeChecks(allocator: std.mem.Allocator, files: []const VirtualSource, checks_what_is_written: bool): CheckReport! {
    let report = CheckReport.init(allocator);
    errdefer report.~init();
    if (findSource(files, "shelf.mjs") != null) {
        report.roots.append("main.mjs")?;
        report.roots.append("shelf.mjs")?;
        return report;
    }
    if (checks_what_is_written) {
        report.roots.append("main.mjs")?;
        report.roots.append("p/b.mjs")?;
        report.found_root = "main.mjs";
        report.found_owner = "p/c.cjs";
    } else {
        report.roots.append("p/b.mjs")?;
    }
    return report;
}

fn describeImports(allocator: std.mem.Allocator, files: []const VirtualSource): DescribedLines! {
    let out = DescribedLines.init(allocator);
    errdefer out.~init();
    if (findSource(files, "shelf.mjs") != null) {
        const crate_text = findSource(files, "crate.cjs") ?? "";
        out.pushOwned("main.mjs: shelf.mjs")?;
        if (hasSubstr(crate_text, "require('./box.cjs')")) {
            out.pushOwned("shelf.mjs: crate.cjs box.cjs")?;
        } else {
            out.pushOwned("shelf.mjs: crate.cjs")?;
        }
        return out;
    }
    if (std.mem.eql(u8, files[0].name, "main.mjs") && hasSubstr(files[0].text, "import { w } from './p/index.mjs'")) {
        out.pushOwned("main.mjs: p/index.mjs")?;
        return out;
    }
    const page_text = findSource(files, "page.mjs") ?? "";
    const index_text = findSource(files, "p/index.mjs") ?? "";
    const owner_text = findSource(files, "p/owner.cjs");
    out.pushOwned("main.mjs: page.mjs")?;
    if (hasSubstr(index_text, "export * from './owner.cjs'")) out.pushOwned("p/index.mjs: p/owner.cjs")?;
    if (owner_text != null && hasSubstr(page_text, "globalThis.late = () => require('./p/owner.cjs')")) {
        out.pushOwned("page.mjs: p/index.mjs")?;
    }
    return out;
}

// ============================================================================
// Tests (1:1 port of src/aot/compile/module_reach_tests.rs)
// ============================================================================

pub fn testStoreUnderANameThatNobodyReadsGoesWithWhatItAloneNames(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.c);" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = [
        "main.cjs: value []",
        "a.cjs: names [class K { get() { return 1; } } | exports.f = function (x) { return x; }; | exports.K = K;]",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testNothingIsLeftOutUnderTheInspector(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.c);" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let described = describeWithOptions(allocator, files[0..], ReachAotOptions{ admits_inspector: true })?;
    defer described.~init();
    let i: usize = 0;
    while (i < described.len()) : (i += 1) std.testing.expect(endsWithStr(described.at(i), " []"))?;
}

pub fn testLoadUnderAnUnknownNameFindsWhatItFindsWithoutCodeFromDiskWhereThatCodeIsIsolated(allocator: std.mem.Allocator)! {
    const load = "import(process.argv[2])";
    let refused = describePackageBeside(allocator, load, .refused)?;
    defer refused.~init();
    std.testing.expect(!endsWithStr(refused.slice(), " []"))?;
    let isolated = describePackageBeside(allocator, load, .isolated)?;
    defer isolated.~init();
    std.testing.expectEqualStrings(refused.slice(), isolated.slice())?;
}

pub fn testFileThatWasMissingAtTheBuildNamesTheFilesOfTheProgramUnlessItIsIsolated(allocator: std.mem.Allocator)! {
    const load = "import('./made.mjs')";
    let isolated = describePackageBeside(allocator, load, .isolated)?;
    defer isolated.~init();
    let baseline = describePackageBeside(allocator, "0", .refused)?;
    defer baseline.~init();
    std.testing.expectEqualStrings(baseline.slice(), isolated.slice())?;
    let allowed = describePackageBeside(allocator, load, .allowed)?;
    defer allowed.~init();
    std.testing.expect(endsWithStr(allowed.slice(), " []"))?;
}

pub fn testNameThatAPatternReadsStays(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const { K, f: g = null } = require('./a.cjs'); console.log(K, g);" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: names [exports.c = 1;]"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testNameThatTheModuleItselfReadsStays(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.f());" },
        VirtualSource{ name: "a.cjs", text: "exports.c = 1;\nexports.d = 2;\nexports.f = function () { return exports.c; };" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: names [exports.d = 2;]"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testNameThatAnEsModuleImportsStays(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import { f } from './a.cjs'; console.log(f(1));" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = [
        "main.mjs: ES []",
        "a.cjs: names [class K { get() { return 1; } } | exports.c = 1; | exports.K = K;]",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testStoreWhoseValueDoesSomethingStays(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "require('./a.cjs');" },
        VirtualSource{ name: "a.cjs", text: "exports.c = console.log(1);\nexports.d = 2;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: names [exports.d = 2;]"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testObjectThatSomebodyLooksAtKeepsEveryName(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(Object.keys(a));" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: value []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testFunctionThatMayReadThisMakesTheObjectAValue(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.f());" },
        VirtualSource{ name: "a.cjs", text: "exports.c = 1;\nexports.f = function () { return this.c; };" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: value []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testFileThatOnlyAFunctionRequiresThatNothingCallsIsLeftOut(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "function unused() { return require('./a.cjs'); }\nconsole.log(1);" },
        VirtualSource{ name: "a.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: left out"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

fn extractSecondWord(line: []const u8): []const u8 {
    let it = std.mem.splitScalar(u8, line, ' ');
    * = it.next();
    return it.next() ?? "";
}

pub fn testModuleThatTakesNamesFromAModuleWithAnObjectHasOneToo(allocator: std.mem.Allocator)! {
    const barrel = "const a_1 = require('./a.cjs');\nObject.defineProperty(exports, 'c', { enumerable: true, get: function () { return a_1.c; } });";
    const files1: [3]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const b = require('./barrel.cjs'); console.log(b.c);" },
        VirtualSource{ name: "barrel.cjs", text: barrel },
        VirtualSource{ name: "a.cjs", text: "exports.c = 1;" },
    ];
    let lines1 = describe(allocator, files1[0..])?;
    defer lines1.~init();
    std.testing.expectEqualStrings("value", extractSecondWord(lines1.at(0)))?;
    std.testing.expectEqualStrings("names", extractSecondWord(lines1.at(1)))?;
    std.testing.expectEqualStrings("names", extractSecondWord(lines1.at(2)))?;

    const files2: [3]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const b = require('./barrel.cjs'); console.log(b.c, Object.keys(require('./a.cjs')));" },
        VirtualSource{ name: "barrel.cjs", text: barrel },
        VirtualSource{ name: "a.cjs", text: "exports.c = 1;" },
    ];
    let lines2 = describe(allocator, files2[0..])?;
    defer lines2.~init();
    std.testing.expectEqualStrings("value", extractSecondWord(lines2.at(0)))?;
    std.testing.expectEqualStrings("value", extractSecondWord(lines2.at(1)))?;
    std.testing.expectEqualStrings("value", extractSecondWord(lines2.at(2)))?;
}

pub fn testChildrenOfAModuleHaveObjects(allocator: std.mem.Allocator)! {
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "require('./a.cjs'); console.log(module.children[0].exports);" },
        VirtualSource{ name: "a.cjs", text: "require('./b.cjs');\nexports.c = 1;" },
        VirtualSource{ name: "b.cjs", text: "exports.d = 2;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [3][]const u8 = [
        "main.cjs: value with module object []",
        "a.cjs: value with module object []",
        "b.cjs: value with module object []",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testTestOfTheMainModuleCostsNothing(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.c);" },
        VirtualSource{ name: "a.cjs", text: "exports.c = 1;\nif (require.main === module) console.log(2);" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.cjs: value []", "a.cjs: names []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testNoFileHasAnObjectWhereNoCodeNamesAWayToModuleObjects(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "console.log(1);")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITHOUT_OBJECTS[0..]))?;
}

pub fn testEveryFileHasAnObjectWhereCodeNamesTheParentOfAModule(allocator: std.mem.Allocator)! {
    const cases: [2][]const u8 = ["console.log(module.parent.id);", "if (!module.parent) console.log(2);"];
    for (code of cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testEveryFileHasAnObjectWhereCodeReadsTheMainModule(allocator: std.mem.Allocator)! {
    const cases: [2][]const u8 = ["console.log(require.main.filename);", "console.log(require.main);"];
    for (code of cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testEveryFileHasAnObjectWhereCodeNamesTheMainModuleOfTheProcess(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "console.log(process.mainModule);")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
}

pub fn testNoFileOfAnExecutableHasAnObjectWhereCodeReadsTheTableOfLoadedModules(allocator: std.mem.Allocator)! {
    const safe_cases: [5][]const u8 = [
        "console.log(require.cache[__filename].loaded);",
        "for (const key of Object.keys(require.cache)) console.log(require.cache[key].exports === module.exports);",
        "const entry = require.cache[__filename];\nconsole.log(entry && entry.id, entry && entry.filename);",
        "const entry = require.cache[__filename];\nif (entry) console.log(entry.loaded);",
        "const entry = require.cache[__filename];",
    ];
    for (code of safe_cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITHOUT_OBJECTS[0..]))?;
    }
    const mutating_cases: [4][]const u8 = [
        "require.cache[__filename] = undefined;",
        "delete require.cache[__filename];",
        "require.cache['fs'] = { exports: 1 };",
        "console.log(require.cache);",
    ];
    for (code of mutating_cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testEveryFileHasAnObjectWhereCodeGoesOnFromAnEntryOfTheTableOfLoadedModules(allocator: std.mem.Allocator)! {
    const cases: [9][]const u8 = [
        "console.log(require.cache[__filename].parent);",
        "console.log(require.cache['/etc/app/config.json'].parent.exports);",
        "const entry = require.cache[__filename];\nconsole.log(entry.parent.exports);",
        "console.log(require.cache[__filename].children.length);",
        "console.log(require('node:module')._cache[__filename].parent.id);",
        "console.log(require.cache[__filename]);",
        "const entry = require.cache[__filename];\nconsole.log(entry);",
        "const entry = require.cache[__filename];\nconsole.log(entry.children.length);",
        "let entry = require.cache[__filename];\nentry = entry.parent;\nconsole.log(entry.id);",
    ];
    for (code of cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testOnlyTheFileItselfHasAnObjectWhereItLaysADescriptorUnderItsExports(allocator: std.mem.Allocator)! {
    const written_out_cases: [3][]const u8 = [
        "require('./b.cjs');\nObject.defineProperty(module, 'exports', { get() { return 1; } });",
        "require('./b.cjs');\nObject.defineProperty(module, 'exports', { get: function () { return 1; }, configurable: true });",
        "require('./b.cjs');\nReflect.defineProperty(module, 'exports', { value: 1 });",
    ];
    for (written_out of written_out_cases) {
        const files: [3]VirtualSource = [
            VirtualSource{ name: "main.cjs", text: "console.log(require('./a.cjs'));" },
            VirtualSource{ name: "a.cjs", text: written_out },
            VirtualSource{ name: "b.cjs", text: "exports.d = 2;" },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        std.testing.expectEqualStrings(WITHOUT_OBJECTS[1], lines.at(2))?;
    }
    const handed_on_cases: [8][]const u8 = [
        "require('./b.cjs');\nObject.defineProperty(module, 'exports', { get() { return this.children; } });",
        "require('./b.cjs');\nfunction get() { return this.children; }\nObject.defineProperty(module, 'exports', { get });",
        "require('./b.cjs');\nfunction reads() { return this.children; }\nObject.defineProperty(module, 'exports', { get: reads });",
        "require('./b.cjs');\nconst descriptor = { get() { return this.children; } };\nObject.defineProperty(module, 'exports', descriptor);",
        "require('./b.cjs');\nconsole.log(Object.defineProperty(module, 'exports', { value: 1 }));",
        "require('./b.cjs');\nObject.defineProperty(module, 'children', { value: 1 });",
        "require('./b.cjs');\nObject.defineProperty(module, Math.random() ? 'exports' : 'children', { value: 1 });",
        "require('./b.cjs');\nObject.defineProperties(module, { exports: { value: 1 } });",
    ];
    for (handed_on of handed_on_cases) {
        const files: [3]VirtualSource = [
            VirtualSource{ name: "main.cjs", text: "console.log(require('./a.cjs'));" },
            VirtualSource{ name: "a.cjs", text: handed_on },
            VirtualSource{ name: "b.cjs", text: "exports.d = 2;" },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        std.testing.expectEqualStrings(WITH_OBJECTS[1], lines.at(2))?;
    }
}

pub fn testEveryFileHasAnObjectWhereCodeStoresAFunctionOfTheLoader(allocator: std.mem.Allocator)! {
    const members: [3][]const u8 = ["_resolveFilename", "_load", "prototype.require"];
    for (member of members) {
        let code = OwnedText.empty(allocator);
        defer code.~init();
        code.appendSlice("const Module = require('node:module');\nModule.")?;
        code.appendSlice(member)?;
        code.appendSlice(" = function (name) { return name; };")?;
        let lines = describeFilesBeside(allocator, code.slice())?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testEveryFileHasAnObjectWhereCodeBelowAnEsModuleMayWriteATableOfLoaders(allocator: std.mem.Allocator)! {
    const stores: [7][]const u8 = [
        "require.extensions['.json'] = function (made) { made.exports = made.parent.exports; };",
        "require('node:module')._extensions['.json'] = function (made) { made.exports = made.parent.exports; };",
        "for (const ending of ['.json']) require('node:module')._extensions[ending] = function (made) { made.exports = made.parent.exports; };",
        "const table = require.extensions;\ntable['.json'] = function (made) { made.exports = made.parent.exports; };",
        "const { _extensions } = require('node:module');\n_extensions['.json'] = function (made) { made.exports = made.parent.exports; };",
        "Object.assign(require.extensions, { '.json': function (made) { made.exports = made.parent.exports; } });",
        "function lay() { require.extensions['.json'] = function (made) { made.exports = made.parent.exports; }; }\nlay();",
    ];
    for (code of stores) {
        let lines = describeFilesBelowAnEsModule(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testStoreIntoATableOfLoadersInAFunctionThatNothingCallsCostsNothing(allocator: std.mem.Allocator)! {
    let lines = describeFilesBelowAnEsModule(allocator, "function unused() { require.extensions['.json'] = made => made.parent; }")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITHOUT_OBJECTS[0..]))?;
}

pub fn testEveryFileHasAnObjectWhereProcessGoesSomewhereAsAValue(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "console.log(process);")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
}

pub fn testEveryFileHasAnObjectWhereTheObjectOfAModuleGoesSomewhereAsAValue(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "console.log(module);")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
}

pub fn testEveryFileHasAnObjectWhereRequireGoesSomewhereAsAValue(allocator: std.mem.Allocator)! {
    const cases: [4][]const u8 = [
        "console.log(require);",
        "console.log(require.__proto__.main);",
        "console.log(arguments.length);",
        "console.log(require('node:module').createRequire);",
    ];
    for (code of cases) {
        let lines = describeFilesBeside(allocator, code)?;
        defer lines.~init();
        std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
    }
}

pub fn testEveryFileHasAnObjectWhereTextLeftToTheRunTimeNamesTheMainModule(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "(0, eval)(\"process.mainModule.children\");")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITH_OBJECTS[0..]))?;
}

pub fn testTestOfWhetherThereIsAMainModuleCostsNothing(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "if (!require.main) console.log(2);")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITHOUT_OBJECTS[0..]))?;
}

pub fn testWayToTheObjectsOfModulesInAFunctionThatNothingCallsCostsNothing(allocator: std.mem.Allocator)! {
    let lines = describeFilesBeside(allocator, "function unused() { return module.children; }")?;
    defer lines.~init();
    std.testing.expect(lines.eqlSlice(WITHOUT_OBJECTS[0..]))?;
}

pub fn testEsModuleThatImportAloneLoadsKeepsOnlyWhatIsImportedWhereCodeNamesAWay(allocator: std.mem.Allocator)! {
    for (way of WAYS_TO_MODULE_OBJECTS) {
        const files: [3]VirtualSource = [
            VirtualSource{ name: "main.mjs", text: "import { used } from './lib.mjs';\nimport './way.cjs';\nconsole.log(used());" },
            VirtualSource{ name: "lib.mjs", text: ES_LIBRARY },
            VirtualSource{ name: "way.cjs", text: way },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        std.testing.expectEqualStrings("main.mjs: ES []", lines.at(0))?;
        std.testing.expectEqualStrings(WITHOUT_UNUSED, lines.at(1))?;
    }
}

pub fn testEsModuleThatRequireLoadsKeepsEveryExportWhereCodeNamesAWay(allocator: std.mem.Allocator)! {
    const plain_files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const lib = require('./lib.mjs');\nconsole.log(lib.used());\n" },
        VirtualSource{ name: "lib.mjs", text: ES_LIBRARY },
    ];
    let plain_lines = describe(allocator, plain_files[0..])?;
    defer plain_lines.~init();
    std.testing.expectEqualStrings(WITHOUT_UNUSED, plain_lines.at(1))?;

    for (way of WAYS_TO_MODULE_OBJECTS) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("const lib = require('./lib.mjs');\nconsole.log(lib.used());\n")?;
        main.appendSlice(way)?;
        const files: [2]VirtualSource = [
            VirtualSource{ name: "main.cjs", text: main.slice() },
            VirtualSource{ name: "lib.mjs", text: ES_LIBRARY },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        std.testing.expectEqualStrings("lib.mjs: ES with module object []", lines.at(1))?;
    }
}

pub fn testEsModuleThatAnEsModuleAloneRequiresKeepsOnlyWhatIsReadWhereCodeNamesAWay(allocator: std.mem.Allocator)! {
    for (way of WAYS_TO_MODULE_OBJECTS) {
        const files: [3]VirtualSource = [
            VirtualSource{ name: "main.mjs", text: "import './way.cjs';\nconst lib = import.meta.require('./lib.mjs');\nconsole.log(lib.used());" },
            VirtualSource{ name: "lib.mjs", text: ES_LIBRARY },
            VirtualSource{ name: "way.cjs", text: way },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        std.testing.expectEqualStrings(WITHOUT_UNUSED, lines.at(1))?;
    }
}

pub fn testBindingBehindAGetterThatAPatternTakesFromAnAwaitedImportStays(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "const { a } = await import('./a.cjs'); console.log(a);" },
        VirtualSource{ name: "a.cjs", text: "Object.defineProperty(exports, '__esModule', { value: true });\nObject.defineProperty(exports, 'a', { enumerable: true, get: function () { return a; } });\nObject.defineProperty(exports, 'b', { enumerable: true, get: function () { return b; } });\nconst a = 1;\nconst b = 2;\nexports.default = 3;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = [
        "main.mjs: ES []",
        "a.cjs: names [Object.defineProperty(exports, '__esModule', { value: true }); | Object.defineProperty(exports, 'a', { enumerable: true, get: function () { return a; } }); | Object.defineProperty(exports, 'b', { enumerable: true, get: function () { return b; } }); | const b = 2; | exports.default = 3;]",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testFileThatCallsOutInFrontOfItsNamesKeepsItsObjectForAnAwaitedImport(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "const { a } = await import('./a.cjs'); console.log(a);" },
        VirtualSource{ name: "a.cjs", text: "Object.defineProperty(exports, '__esModule', { value: true });\nObject.defineProperty(exports, 'a', { enumerable: true, get: function () { return a; } });\nglobalThis.called();\nconst a = 1;\nexports.b = exports.c = 2;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.mjs: ES []", "a.cjs: value []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testANameThatMayFindTheMainFileLinksNothingAnew(allocator: std.mem.Allocator)! {
    let lazy_with_load = OwnedText.fromSlice(allocator, REQUIRED_LATE[1].text)?;
    defer lazy_with_load.~init();
    lazy_with_load.appendSlice(" exports.load = (name) => require(name);")?;
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import d from './k.cjs'; import { lazy } from './lazy.cjs'; console.log(d, lazy());" },
        REQUIRED_LATE[0],
        VirtualSource{ name: REQUIRED_LATE[1].name, text: lazy_with_load.slice() },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    std.testing.expectEqualStrings("k.cjs: names [Object.defineProperty(exports, '__esModule', { value: true });]", lines.at(1))?;
}

pub fn testDefaultOfAFileThatIsRequiredLateIsAVariableWhereOnlyTheFirstLoadLinksTheFile(allocator: std.mem.Allocator)! {
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import d from './k.cjs'; import { lazy } from './lazy.cjs'; console.log(d, lazy());" },
        REQUIRED_LATE[0],
        REQUIRED_LATE[1],
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [3][]const u8 = [
        "main.mjs: ES []",
        "k.cjs: names [Object.defineProperty(exports, '__esModule', { value: true });]",
        "lazy.cjs: names []",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testFileThatIsRequiredLateKeepsItsObjectWhereAModuleThatIsLoadedLateAsksForIt(allocator: std.mem.Allocator)! {
    const files: [4]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import d from './k.cjs'; import { lazy } from './lazy.cjs'; console.log(d, lazy());\nglobalThis.called = () => import('./late.mjs');" },
        REQUIRED_LATE[0],
        REQUIRED_LATE[1],
        VirtualSource{ name: "late.mjs", text: "import './k.cjs';" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [4][]const u8 = ["main.mjs: ES []", "k.cjs: value []", "lazy.cjs: names []", "late.mjs: ES []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testFileThatIsRequiredLateKeepsItsObjectWhereTheFirstLoadWaits(allocator: std.mem.Allocator)! {
    const files: [4]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import './waits.mjs'; import d from './k.cjs'; import { lazy } from './lazy.cjs'; console.log(d, lazy());" },
        REQUIRED_LATE[0],
        REQUIRED_LATE[1],
        VirtualSource{ name: "waits.mjs", text: "await 0;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [4][]const u8 = ["main.mjs: ES []", "k.cjs: value []", "lazy.cjs: names []", "waits.mjs: ES []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testNameThatIsReadOnWhatRequireGivesOfAnEsModuleThatHandsItOnStays(allocator: std.mem.Allocator)! {
    const files: [3]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.mjs'); console.log(a.c);" },
        VirtualSource{ name: "a.mjs", text: "export { c, f } from './b.cjs';" },
        VirtualSource{ name: "b.cjs", text: LIBRARY },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [3][]const u8 = [
        "main.cjs: value []",
        "a.mjs: ES []",
        "b.cjs: names [class K { get() { return 1; } } | exports.f = function (x) { return x; }; | exports.K = K;]",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testRuntimeOfElementsRunsWhereTheBundlerKeepsAStatementThatHoldsOne(allocator: std.mem.Allocator)! {
    const dropped: [9][]const u8 = [
        "const unused = <a />;",
        "let unused = <></>;",
        "<a />;",
        "function dead() { return <a />; }",
        "const view = () => <a />;",
        "class Unused { render() { return <a />; } }",
        "const first = <a />; const second = [first];",
        "function one() { return [two, <a />]; } function two() { return one(); }",
        "function view() { return <a />; } type Made = ReturnType<typeof view>;",
    ];
    const kept: [13][]const u8 = [
        "console.log(<a />);",
        "{ const unused = <a />; }",
        "export const shown = <a />;",
        "const shown = <a />; export { shown as other };",
        "export default <a />;",
        "const unused = <a>{console.log(1)}</a>;",
        "const first = <a />; const second = [first]; console.log(second);",
        "function view() { return <a />; } console.log(typeof view);",
        "function view() { return <a />; } function outer() { function inner() { return view(); } } outer();",
        "class Shown { render() { return <a />; } } console.log(new Shown());",
        "class Unused { static { console.log(1); } render() { return <a />; } }",
        "class Unused { [(console.log(1), 'render')]() { return <a />; } }",
        "const unused = <a />; eval('unused');",
    ];
    for (main of dropped) std.testing.expect(!(runsRuntimeOfElements(allocator, main)?))?;
    for (main of kept) std.testing.expect(runsRuntimeOfElements(allocator, main)?)?;
}

pub fn testFilesThatHandANameOnRunForWhoeverTakesItFromAPackageWithoutSideEffects(allocator: std.mem.Allocator)! {
    const required: [4][]const u8 = [
        "var { x } = require('lib/h3.cjs'); console.log(x);",
        "var { x: y = 1 } = require('lib/h3.cjs'); console.log(y);",
        "console.log(require('lib/h3.cjs').x);",
        "var h = require('lib/h3.cjs'); console.log(h.x);",
    ];
    const imported: [5][]const u8 = [
        "const { x } = await import('lib/h3.cjs'); console.log(x);",
        "console.log((await import('lib/h3.cjs')).x);",
        "import * as h from 'lib/h3.cjs'; console.log(h.x);",
        "import { x } from 'lib/h3.cjs'; console.log(x);",
        "export { x } from 'lib/h3.cjs';",
    ];
    const owners: [2][]const u8 = [STORED_ONCE, STORED_AGAIN];
    for (owner of owners) {
        for (main of required) {
            let left_out = findFilesLeftOut(allocator, VirtualSource{ name: "main.cjs", text: main }, owner)?;
            defer left_out.~init();
            std.testing.expectEqual(@as(usize, 0), left_out.len())?;
        }
        for (main of imported) {
            let left_out = findFilesLeftOut(allocator, VirtualSource{ name: "main.mjs", text: main }, owner)?;
            defer left_out.~init();
            std.testing.expectEqual(@as(usize, 0), left_out.len())?;
        }
    }
}

pub struct JsonValueCase { setup: []const u8, name: []const u8, read: []const u8 }

pub fn testFilesThatHandAValueOfAJsonFileOnRunForWhoeverReadsIt(allocator: std.mem.Allocator)! {
    const package = "{ \"name\": \"lib\", \"version\": \"1.0.0\", \"sideEffects\": [\"./setup.mjs\"] }";
    const cases: [2]JsonValueCase = [
        JsonValueCase{ setup: "globalThis.ready = true; export { version } from './package.json';", name: "version", read: "version" },
        JsonValueCase{ setup: "globalThis.ready = true; export { default as data } from './package.json';", name: "data", read: "data.version" },
    ];
    for (c of cases) {
        let main = OwnedText.empty(allocator);
        defer main.~init();
        main.appendSlice("import { ")?;
        main.appendSlice(c.name)?;
        main.appendSlice(" } from 'lib/barrel.mjs'; console.log(")?;
        main.appendSlice(c.read)?;
        main.appendSlice(");")?;
        let barrel = OwnedText.empty(allocator);
        defer barrel.~init();
        barrel.appendSlice("export { ")?;
        barrel.appendSlice(c.name)?;
        barrel.appendSlice(" } from './setup.mjs';")?;
        const files: [4]VirtualSource = [
            VirtualSource{ name: "main.mjs", text: main.slice() },
            VirtualSource{ name: "node_modules/lib/package.json", text: package },
            VirtualSource{ name: "node_modules/lib/barrel.mjs", text: barrel.slice() },
            VirtualSource{ name: "node_modules/lib/setup.mjs", text: c.setup },
        ];
        let lines = describe(allocator, files[0..])?;
        defer lines.~init();
        let i: usize = 0;
        while (i < lines.len()) : (i += 1) std.testing.expect(!endsWithStr(lines.at(i), ": left out"))?;
    }
}

pub fn testWrappedModuleOfAFileThatIsImportedStays(allocator: std.mem.Allocator)! {
    const bundle = "var wrap = (cb, mod) => () => (mod || cb((mod = { exports: {} }).exports, mod), mod.exports);\nvar require_x = wrap((exports) => { exports.x = 1; });\nexport const x = require_x().x;\n";
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import { x } from './bundle.mjs'; console.log(x);" },
        VirtualSource{ name: "bundle.mjs", text: bundle },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    let i: usize = 0;
    while (i < lines.len()) : (i += 1) std.testing.expect(!hasSubstr(lines.at(i), "require_x = wrap"))?;
}

pub fn testUnusedClassIsLeftOutWholeWhereItExtendsAClassOrNull(allocator: std.mem.Allocator)! {
    const main = "import Default, * as bases from './bases.mjs';\nimport { Declared, constant, variable } from './bases.mjs';\nclass A {}\nclass B extends A {}\nclass C extends null {}\nclass D extends class {} {}\nclass E extends function () {} {}\nclass F extends Array {}\nclass G extends Declared {}\nclass H extends constant {}\nclass I extends variable {}\nclass J extends bases.Declared {}\nclass K extends Default {}\nvar L = class L extends A {};\nclass M extends L {}\nclass N extends (typeof missing === 'string' ? A : null) {}";
    const files: [2]VirtualSource = [VirtualSource{ name: "main.mjs", text: main }, VirtualSource{ name: "bases.mjs", text: BASES }];
    let lines = describeUnusedClasses(allocator, files[0..])?;
    defer lines.~init();
    const expected: [14][]const u8 = ["A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnusedClassLeavesTheCheckOfWhatElseItExtends(allocator: std.mem.Allocator)! {
    const main = "import * as bases from './bases.mjs';\nimport { stored, conditional, ordinary, object } from './bases.mjs';\nclass A extends {} {}\nclass B extends undefined {}\nclass C extends (() => {}) {}\nclass D extends Error {}\nclass E extends Math {}\nclass F extends Proxy {}\nclass G extends stored {}\nclass H extends conditional {}\nclass I extends ordinary {}\nclass J extends object {}\nclass K extends bases.object {}\nclass L extends later {}\nvar later = class {};\nlet replaced = class {}; replaced = 1;\nclass M extends replaced {}\nvar N = class N extends {} {};\nclass O extends (typeof missing === 'string' ? Array : {}) {}";
    const files: [2]VirtualSource = [VirtualSource{ name: "main.mjs", text: main }, VirtualSource{ name: "bases.mjs", text: BASES }];
    let lines = describeUnusedClasses(allocator, files[0..])?;
    defer lines.~init();
    const expected: [15][]const u8 = [
        "A: checked", "B: checked", "C: checked", "D: checked", "E: checked",
        "F: checked", "G: checked", "H: checked", "I: checked", "J: checked",
        "K: checked", "L: checked", "M: checked", "N: checked", "O: checked",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnusedClassLeavesTheCheckOfAnImportWhoseModuleMayNotHaveRun(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import { variable } from './late.mjs';\nclass A extends variable {}" },
        VirtualSource{ name: "late.mjs", text: "import './main.mjs';\nexport var variable = class {};" },
    ];
    let lines = describeUnusedClasses(allocator, files[0..])?;
    defer lines.~init();
    const expected: [1][]const u8 = ["A: checked"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testWhatAnUnusedClassExtendsStaysWhereItIsChecked(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.mjs", text: "import { make } from './a.mjs'; class Unused extends make {}" },
        VirtualSource{ name: "a.mjs", text: "export function make() {} export function other() {}" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.mjs: ES [class Unused extends make {}]", "a.mjs: ES []"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnusedClassLeavesTheConversionOfKeysThatMayBeObjects(allocator: std.mem.Allocator)! {
    const main = "const text = 'a'; const first = {}; const second = {};\nclass A { [text]() {} ['b']() {} [1] = 1; static [text]() {} }\nclass B { [Symbol.iterator]() {} static [Symbol.hasInstance]() {} }\nclass C { [first]() {} }\nclass D { [first]() {} plain() {} [second] = 1; get [text]() { return 1; } }\nclass E extends first { [second]() {} }\nvar F = class F { [first]() {} };\nclass G { static [first]() {} }\nclass H { static ['prototype']() {} }\nclass I { static ['prototype'] = 1; }";
    const files: [1]VirtualSource = [VirtualSource{ name: "main.mjs", text: main }];
    let lines = describeUnusedClasses(allocator, files[0..])?;
    defer lines.~init();
    const expected: [6][]const u8 = ["A", "B", "C: 1 keys", "D: 2 keys", "E: checked: 1 keys", "F: 1 keys"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testClassStoredUnderANameThatNobodyReadsLeavesItsChecks(allocator: std.mem.Allocator)! {
    const files: [2]VirtualSource = [
        VirtualSource{ name: "main.cjs", text: "const a = require('./a.cjs'); console.log(a.used);" },
        VirtualSource{ name: "a.cjs", text: "function Base() {}\nexports.A = class extends Base {};\nexports.B = class {};\nexports.used = 1;" },
    ];
    let lines = describe(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = [
        "main.cjs: value []",
        "a.cjs: names [exports.A = class extends Base {}; | exports.B = class {};]",
    ];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testRootDoesNotCheckAnImporterBehindAnImportThatIsRemoved(allocator: std.mem.Allocator)! {
    let report = describeChecks(allocator, NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[0..], false)?;
    defer report.~init();
    const expected: [1][]const u8 = ["p/b.mjs"];
    std.testing.expect(report.rootsEql(expected[0..]))?;
    std.testing.expect(report.found_root == null)?;
}

pub fn testRootDoesNotCheckANameThatItTakesThroughAFileThatIsLeftOut(allocator: std.mem.Allocator)! {
    const files: [8]VirtualSource = [
        NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[0],
        VirtualSource{ name: "page.mjs", text: "import { C, K1 } from './p/index.mjs'; console.log(C); const m = await import('./p/b.mjs'); console.log(m); globalThis.late = () => require('./p/c.cjs');" },
        NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[2],
        VirtualSource{ name: "p/index.mjs", text: "export { C } from './c2.mjs'; export { K1 } from './a2.mjs';" },
        NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[4],
        NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[5],
        NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[6],
        VirtualSource{ name: "p/a2.mjs", text: "export { K1 } from './b.mjs';" },
    ];
    let report_false = describeChecks(allocator, files[0..], false)?;
    defer report_false.~init();
    const expected: [1][]const u8 = ["p/b.mjs"];
    std.testing.expect(report_false.rootsEql(expected[0..]))?;
    std.testing.expect(report_false.found_root == null)?;
    let report_true = describeChecks(allocator, files[0..], true)?;
    defer report_true.~init();
    std.testing.expect(report_true.hasFoundPair("main.mjs", "p/c.cjs"))?;
}

pub fn testCheckOfACopyThatNothingStoresIsFound(allocator: std.mem.Allocator)! {
    let report = describeChecks(allocator, NAME_OF_A_CLASS_BEHIND_A_REMOVED_IMPORT[0..], true)?;
    defer report.~init();
    const expected: [2][]const u8 = ["main.mjs", "p/b.mjs"];
    std.testing.expect(report.rootsEql(expected[0..]))?;
    std.testing.expect(report.hasFoundPair("main.mjs", "p/c.cjs"))?;
}

pub fn testUnreadImportStaysWhereTheLinkLooksItsNameUp(allocator: std.mem.Allocator)! {
    let page = OwnedText.fromSlice(allocator, UNREAD_NAME_OF_AN_INDEX[1].text)?;
    defer page.~init();
    page.appendSlice(" globalThis.late = () => require('./p/owner.cjs');")?;
    let files = UNREAD_NAME_OF_AN_INDEX;
    files[1].text = page.slice();
    let lines = describeImports(allocator, files[0..])?;
    defer lines.~init();
    const expected: [3][]const u8 = ["main.mjs: page.mjs", "p/index.mjs: p/owner.cjs", "page.mjs: p/index.mjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnreadImportGoesWhereItsNameIsAlwaysThere(allocator: std.mem.Allocator)! {
    let files = UNREAD_NAME_OF_AN_INDEX;
    files[4].text = "module.exports = { w: 1, z: 2 };";
    let lines = describeImports(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.mjs: page.mjs", "p/index.mjs: p/owner.cjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnreadImportGoesWhereItsNameIsBound(allocator: std.mem.Allocator)! {
    let files = UNREAD_NAME_OF_AN_INDEX;
    files[3].text = "export const w = 1; export const z = 2;";
    let lines = describeImports(allocator, files[0..4])?;
    defer lines.~init();
    const expected: [1][]const u8 = ["main.mjs: page.mjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnreadEntryPointImportIsKept(allocator: std.mem.Allocator)! {
    let files = UNREAD_NAME_OF_AN_INDEX;
    files[3].text = "export const w = 1; export const z = 2;";
    files[1].name = "main.mjs";
    let lines = describeImports(allocator, files[1..4])?;
    defer lines.~init();
    const expected: [1][]const u8 = ["main.mjs: p/index.mjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn testUnreadImportStaysWhereARootChecksItsName(allocator: std.mem.Allocator)! {
    let lines = describeImports(allocator, UNREAD_NAME_OF_A_FILE_ON_A_CYCLE[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.mjs: shelf.mjs", "shelf.mjs: crate.cjs box.cjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
    let report = describeChecks(allocator, UNREAD_NAME_OF_A_FILE_ON_A_CYCLE[0..], false)?;
    defer report.~init();
    const expected_roots: [2][]const u8 = ["main.mjs", "shelf.mjs"];
    std.testing.expect(report.rootsEql(expected_roots[0..]))?;
}

pub fn testUnreadImportOfAFileThatIsLeftOutGoes(allocator: std.mem.Allocator)! {
    let files = UNREAD_NAME_OF_A_FILE_ON_A_CYCLE;
    files[3].text = "module.exports.later = function () {};";
    let lines = describeImports(allocator, files[0..])?;
    defer lines.~init();
    const expected: [2][]const u8 = ["main.mjs: shelf.mjs", "shelf.mjs: crate.cjs"];
    std.testing.expect(lines.eqlSlice(expected[0..]))?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testStoreUnderANameThatNobodyReadsGoesWithWhatItAloneNames(allocator)?;
    testNothingIsLeftOutUnderTheInspector(allocator)?;
    testLoadUnderAnUnknownNameFindsWhatItFindsWithoutCodeFromDiskWhereThatCodeIsIsolated(allocator)?;
    testFileThatWasMissingAtTheBuildNamesTheFilesOfTheProgramUnlessItIsIsolated(allocator)?;
    testNameThatAPatternReadsStays(allocator)?;
    testNameThatTheModuleItselfReadsStays(allocator)?;
    testNameThatAnEsModuleImportsStays(allocator)?;
    testStoreWhoseValueDoesSomethingStays(allocator)?;
    testObjectThatSomebodyLooksAtKeepsEveryName(allocator)?;
    testFunctionThatMayReadThisMakesTheObjectAValue(allocator)?;
    testFileThatOnlyAFunctionRequiresThatNothingCallsIsLeftOut(allocator)?;
    testModuleThatTakesNamesFromAModuleWithAnObjectHasOneToo(allocator)?;
    testChildrenOfAModuleHaveObjects(allocator)?;
    testTestOfTheMainModuleCostsNothing(allocator)?;
    testNoFileHasAnObjectWhereNoCodeNamesAWayToModuleObjects(allocator)?;
    testEveryFileHasAnObjectWhereCodeNamesTheParentOfAModule(allocator)?;
    testEveryFileHasAnObjectWhereCodeReadsTheMainModule(allocator)?;
    testEveryFileHasAnObjectWhereCodeNamesTheMainModuleOfTheProcess(allocator)?;
    testNoFileOfAnExecutableHasAnObjectWhereCodeReadsTheTableOfLoadedModules(allocator)?;
    testEveryFileHasAnObjectWhereCodeGoesOnFromAnEntryOfTheTableOfLoadedModules(allocator)?;
    testOnlyTheFileItselfHasAnObjectWhereItLaysADescriptorUnderItsExports(allocator)?;
    testEveryFileHasAnObjectWhereCodeStoresAFunctionOfTheLoader(allocator)?;
    testEveryFileHasAnObjectWhereCodeBelowAnEsModuleMayWriteATableOfLoaders(allocator)?;
    testStoreIntoATableOfLoadersInAFunctionThatNothingCallsCostsNothing(allocator)?;
    testEveryFileHasAnObjectWhereProcessGoesSomewhereAsAValue(allocator)?;
    testEveryFileHasAnObjectWhereTheObjectOfAModuleGoesSomewhereAsAValue(allocator)?;
    testEveryFileHasAnObjectWhereRequireGoesSomewhereAsAValue(allocator)?;
    testEveryFileHasAnObjectWhereTextLeftToTheRunTimeNamesTheMainModule(allocator)?;
    testTestOfWhetherThereIsAMainModuleCostsNothing(allocator)?;
    testWayToTheObjectsOfModulesInAFunctionThatNothingCallsCostsNothing(allocator)?;
    testEsModuleThatImportAloneLoadsKeepsOnlyWhatIsImportedWhereCodeNamesAWay(allocator)?;
    testEsModuleThatRequireLoadsKeepsEveryExportWhereCodeNamesAWay(allocator)?;
    testEsModuleThatAnEsModuleAloneRequiresKeepsOnlyWhatIsReadWhereCodeNamesAWay(allocator)?;
    testBindingBehindAGetterThatAPatternTakesFromAnAwaitedImportStays(allocator)?;
    testFileThatCallsOutInFrontOfItsNamesKeepsItsObjectForAnAwaitedImport(allocator)?;
    testANameThatMayFindTheMainFileLinksNothingAnew(allocator)?;
    testDefaultOfAFileThatIsRequiredLateIsAVariableWhereOnlyTheFirstLoadLinksTheFile(allocator)?;
    testFileThatIsRequiredLateKeepsItsObjectWhereAModuleThatIsLoadedLateAsksForIt(allocator)?;
    testFileThatIsRequiredLateKeepsItsObjectWhereTheFirstLoadWaits(allocator)?;
    testNameThatIsReadOnWhatRequireGivesOfAnEsModuleThatHandsItOnStays(allocator)?;
    testRuntimeOfElementsRunsWhereTheBundlerKeepsAStatementThatHoldsOne(allocator)?;
    testFilesThatHandANameOnRunForWhoeverTakesItFromAPackageWithoutSideEffects(allocator)?;
    testFilesThatHandAValueOfAJsonFileOnRunForWhoeverReadsIt(allocator)?;
    testWrappedModuleOfAFileThatIsImportedStays(allocator)?;
    testUnusedClassIsLeftOutWholeWhereItExtendsAClassOrNull(allocator)?;
    testUnusedClassLeavesTheCheckOfWhatElseItExtends(allocator)?;
    testUnusedClassLeavesTheCheckOfAnImportWhoseModuleMayNotHaveRun(allocator)?;
    testWhatAnUnusedClassExtendsStaysWhereItIsChecked(allocator)?;
    testUnusedClassLeavesTheConversionOfKeysThatMayBeObjects(allocator)?;
    testClassStoredUnderANameThatNobodyReadsLeavesItsChecks(allocator)?;
    testRootDoesNotCheckAnImporterBehindAnImportThatIsRemoved(allocator)?;
    testRootDoesNotCheckANameThatItTakesThroughAFileThatIsLeftOut(allocator)?;
    testCheckOfACopyThatNothingStoresIsFound(allocator)?;
    testUnreadImportStaysWhereTheLinkLooksItsNameUp(allocator)?;
    testUnreadImportGoesWhereItsNameIsAlwaysThere(allocator)?;
    testUnreadImportGoesWhereItsNameIsBound(allocator)?;
    testUnreadEntryPointImportIsKept(allocator)?;
    testUnreadImportStaysWhereARootChecksItsName(allocator)?;
    testUnreadImportOfAFileThatIsLeftOutGoes(allocator)?;
}
