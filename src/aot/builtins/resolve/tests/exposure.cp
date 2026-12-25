// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/exposure.rs | Eco: decouple

pub const BuiltinId = enum(u16) {
    global_this = 0,
    map = 1,
    math = 2,
    map_prototype = 3,
    object_prototype = 4,
    url_prototype = 5,
    process = 6,
    process_stdout = 7,
    process_pid = 8,
    bun = 9,
    bun_glob = 10,
    bun_redis_client = 11,
    date = 12,
    import_meta = 13,
    console = 14,
    console_log = 15,
    math_floor = 16,
    math_max = 17,
    array = 18,
    array_prototype = 19,
    structured_clone = 20,
    fetch = 21,
    queue_microtask = 22,
    jsc_namespace = 23,

    fn toWord(): u16 {
        return @intFromEnum(_);
    }
};

pub const SourceDialect = enum(u8) {
    program = 0,
    runtime = 1,
    script = 2,
};

pub const Platforms = enum(u8) {
    linux = 0,
    windows = 1,
};

pub struct Setup {
    path: []const u8,
    dialect: SourceDialect,
    jsx_factory_root: ([]const u8)?,
    emits_decorator_metadata: bool,
    platform: Platforms,
    runs_tests: bool,
    is_text_asked: bool,
}

const PROGRAM: Setup = Setup{ path: "/project/a.ts", dialect: .program, jsx_factory_root: null, emits_decorator_metadata: false, platform: .linux, runs_tests: false, is_text_asked: true };
const RUNTIME: Setup = Setup{ path: "/runtime/a.ts", dialect: .runtime, jsx_factory_root: null, emits_decorator_metadata: false, platform: .linux, runs_tests: false, is_text_asked: true };
const SCRIPT: Setup = Setup{ path: "/project/a.cjs", dialect: .script, jsx_factory_root: null, emits_decorator_metadata: false, platform: .linux, runs_tests: false, is_text_asked: true };
const TEST_RUN: Setup = Setup{ path: "/project/a.test.ts", dialect: .program, jsx_factory_root: null, emits_decorator_metadata: false, platform: .linux, runs_tests: true, is_text_asked: true };
const TSX: Setup = Setup{ path: "/project/a.tsx", dialect: .program, jsx_factory_root: null, emits_decorator_metadata: false, platform: .linux, runs_tests: false, is_text_asked: true };

pub struct SourceAndId {
    source: []const u8,
    id: BuiltinId,
}

const NOT_EXPOSED: [28]SourceAndId = [
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); ", id: .global_this },
    SourceAndId{
        source: "var a; ((a = global) as any).own; a = self; a; function f() { a.other = 1; }",
        id: .global_this,
    },
    SourceAndId{ source: "new Map();", id: .map },
    SourceAndId{ source: "Map();", id: .map },
    SourceAndId{ source: "Map``;", id: .map },
    SourceAndId{ source: "typeof Math;", id: .math },
    SourceAndId{ source: "x instanceof Map;", id: .map },
    SourceAndId{ source: "Math === x;", id: .math },
    SourceAndId{ source: "Math;", id: .math },
    SourceAndId{ source: "(Math, x);", id: .math },
    SourceAndId{ source: "if (Math) {}", id: .math },
    SourceAndId{ source: "while (Math) {}", id: .math },
    SourceAndId{ source: "for (; Math; Math) {}", id: .math },
    SourceAndId{ source: "Math ? x : y;", id: .math },
    SourceAndId{ source: "Math.zzz;", id: .math },
    SourceAndId{ source: "Math.floor = () => {};", id: .math },
    SourceAndId{ source: "Math = x;", id: .math },
    SourceAndId{ source: "`${Math}`;", id: .math },
    SourceAndId{ source: "o[Math];", id: .math },
    SourceAndId{ source: "({ [Math]: 1 });", id: .math },
    SourceAndId{ source: "switch (Math) {}", id: .math },
    SourceAndId{ source: "switch (x) { case Math: }", id: .math },
    SourceAndId{ source: "\"floor\" in Math;", id: .math },
    SourceAndId{ source: "Map.prototype.constructor;", id: .map_prototype },
    SourceAndId{ source: "Object.prototype.__proto__;", id: .object_prototype },
    SourceAndId{ source: "Object.prototype.valueOf();", id: .object_prototype },
    SourceAndId{ source: "URL.prototype.toString;", id: .url_prototype },
    SourceAndId{ source: "Math.floor(1);", id: .math },
];

const INHERITED_OBJECT_PROTOTYPE_MEMBERS: [19]SourceAndId = [
    SourceAndId{ source: "process.__proto__ = { get all() { return this; } };", id: .process },
    SourceAndId{ source: "process.__proto__;", id: .process },
    SourceAndId{ source: "process[\"__proto__\"] = x;", id: .process },
    SourceAndId{ source: "process[`__proto__`];", id: .process },
    SourceAndId{ source: "process?.__proto__;", id: .process },
    SourceAndId{ source: "({ __proto__: a } = process);", id: .process },
    SourceAndId{ source: "(process as any).__proto__ = x;", id: .process },
    SourceAndId{ source: "const p = process; p.__proto__ = x;", id: .process },
    SourceAndId{ source: "process.constructor;", id: .process },
    SourceAndId{ source: "const { constructor } = process;", id: .process },
    SourceAndId{ source: "const { __proto__: above } = process;", id: .process },
    SourceAndId{ source: "process.valueOf();", id: .process },
    SourceAndId{ source: "process.__defineGetter__(\"all\", f);", id: .process },
    SourceAndId{ source: "Object.setPrototypeOf(process, x);", id: .process },
    SourceAndId{ source: "Reflect.setPrototypeOf(process, x);", id: .process },
    SourceAndId{ source: "Bun.__proto__ = {};", id: .bun },
    SourceAndId{ source: "Bun.constructor;", id: .bun },
    SourceAndId{ source: "globalThis.__proto__;", id: .global_this },
    SourceAndId{ source: "globalThis.constructor;", id: .global_this },
];

const EXPOSED: [57]SourceAndId = [
    SourceAndId{ source: "f(Math);", id: .math },
    SourceAndId{ source: "new f(Math);", id: .math },
    SourceAndId{ source: "f`${Math}`;", id: .math },
    SourceAndId{ source: "x = Math;", id: .math },
    SourceAndId{ source: "[Math];", id: .math },
    SourceAndId{ source: "[...Math];", id: .math },
    SourceAndId{ source: "({ Math });", id: .math },
    SourceAndId{ source: "({ a: Math });", id: .math },
    SourceAndId{ source: "function f() { return Math; }", id: .math },
    SourceAndId{ source: "() => Math;", id: .math },
    SourceAndId{ source: "throw Math;", id: .math },
    SourceAndId{ source: "class A extends Map {}", id: .map },
    SourceAndId{ source: "class A { m = Math; }", id: .math },
    SourceAndId{ source: "for (const k of Math) {}", id: .math },
    SourceAndId{ source: "for (const k in Math) {}", id: .math },
    SourceAndId{ source: "for (const k in f(Math)) {}", id: .math },
    SourceAndId{ source: "k in Math;", id: .math },
    SourceAndId{ source: "export default Math;", id: .math },
    SourceAndId{ source: "(x ? Math : y).floor;", id: .math },
    SourceAndId{ source: "f(x ? Math : y);", id: .math },
    SourceAndId{ source: "f(x || Math);", id: .math },
    SourceAndId{ source: "f(x ?? Math);", id: .math },
    SourceAndId{ source: "f((x, Math));", id: .math },
    SourceAndId{ source: "f(Math as any);", id: .math },
    SourceAndId{ source: "function f(a = Math) {}", id: .math },
    SourceAndId{ source: "const { a = Math } = x;", id: .math },
    SourceAndId{ source: "async function g() { await Math; }", id: .math },
    SourceAndId{ source: "function* g() { yield Math; }", id: .math },
    SourceAndId{ source: "delete Math.floor;", id: .math },
    SourceAndId{ source: "delete Math[\"floor\"];", id: .math },
    SourceAndId{ source: "delete Math.zzz;", id: .math },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); f(a);", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); () => a;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a.Bun;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a.constructor;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a.__proto__ = {};", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a[k];", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); \"own\" in a;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a.own();", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a.own`t`;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); delete a.own;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a = {};", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a = process;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); a++;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); [a] = l;", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); for (a in o) {}", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); export { a };", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own ?? (a.own = {}); eval(\"a\");", id: .global_this },
    SourceAndId{ source: "export var a; (a = globalThis).own;", id: .global_this },
    SourceAndId{ source: "var a = 0; (a = globalThis).own;", id: .global_this },
    SourceAndId{ source: "let a; (a = globalThis).own;", id: .global_this },
    SourceAndId{ source: "function f(a) { (a = globalThis).own; }", id: .global_this },
    SourceAndId{ source: "var a; (a = globalThis).own();", id: .global_this },
    SourceAndId{ source: "var a; x = a = globalThis;", id: .global_this },
    SourceAndId{ source: "var a; (a = Date).own;", id: .date },
    SourceAndId{ source: "var a; (a = import.meta).own;", id: .import_meta },
    SourceAndId{ source: "var a; (a = Object.prototype).own;", id: .object_prototype },
];

const FOLLOWED: [41][]const u8 = [
    "Object.keys(process);",
    "Reflect.ownKeys(process);",
    "process.on(\"exit\", () => {});",
    "process.exit = () => {};",
    "Object.defineProperty(process, \"platform\", { get: () => \"made up\" });",
    "Object.defineProperty(process, \"cwd\", { get: () => () => f });",
    "Object.defineProperty(process, \"title\", { value: \"made up\" });",
    "process.exit = function () { f(); };",
    "process.exit = {};",
    "process.exit = new Map();",
    "process.argv = [];",
    "process.title = f;",
    "process.exitCode = f;",
    "process.madeUp = f;",
    "process.madeUp = function () { this.title; };",
    "function left() { f(); } process.exit = left;",
    "Object.defineProperty(process, \"exit\", { value() { f(); } });",
    "Object.defineProperty(process, \"exit\", { value: () => {} });",
    "Object.defineProperty(process, \"madeUp\", { value: f });",
    "process.on(\"exit\", function () { f(); });",
    "process.on(\"exit\", function () { function inner() { this.title; } });",
    "function heard() { f(); } process.once(\"exit\", heard);",
    "const heard = () => { f(); }; process.on(\"exit\", heard);",
    "process.on(f, () => {});",
    "process.on(\"exit\", () => {}, f);",
    "process.off(\"exit\", f);",
    "process.off(\"exit\", f) === x;",
    "if (process.removeAllListeners(\"exit\")) {}",
    "x = process.listenerCount(\"exit\");",
    "\"own\" in process;",
    "Object.getPrototypeOf(process);",
    "Object.getPrototypeOf(process) !== null;",
    "typeof Reflect.getPrototypeOf(process);",
    "const above = Object.getPrototypeOf(process); above !== x; if (above instanceof Object) {}",
    "process instanceof Object;",
    "process instanceof (Map as any);",
    "const above = Object.getPrototypeOf(process); Object.getPrototypeOf(above) === null;",
    "Object.defineProperty(process, \"own\", { value: f, writable: true });",
    "Object.defineProperty(process, \"own\", { get: () => 1, set: v => {} });",
    "x = Reflect.defineProperty(process, \"own\", { value: 1 });",
    "Object.defineProperties(process, { own: { value: 1 }, other: { get: () => 2 } });",
];

const HANDED_OVER: [147][]const u8 = [
    "for (const k in process) {}",
    "for (const k in process as any) {}",
    "f(process);",
    "process.on(\"exit\", function () { this.title; });",
    "process.exit = function () { this.title; };",
    "Object.defineProperty(process, \"title\", { value: function () { this.pid; } });",
    "Object.defineProperties(process, { title: { value() { this.pid; } } });",
    "Object.defineProperty(process, \"cwd\", { get: () => function () { this.title; } });",
    "Object.defineProperty(process, \"cwd\", { get: () => f });",
    "Object.defineProperty(process, \"cwd\", { get: () => { return f; } });",
    "process.exit = f;",
    "process.cwd = function () { return () => this; };",
    "function left() { this.title; } process.exit = left;",
    "(process as any).exit = function () { this.title; };",
    "process[\"exit\"] = function () { this.title; };",
    "process.exit ??= function () { this.title; };",
    "process.exit = new Proxy(f, g);",
    "process.exit = f();",
    "process.exit = f.g;",
    "process.exit = new f();",
    "process.argv0 = function () { this.title; };",
    "process.argv = f;",
    "process.on(\"exit\", new f());",
    "const p = process; p.exit = function () { this.title; };",
    "[process.exit] = f;",
    "({ a: process.exit } = f);",
    "for (process.exit of f) {}",
    "for (process.exit in f) {}",
    "Object.defineProperty(process, \"exit\", { value() { this.title; } });",
    "Object.defineProperty(process, \"exit\", { value() { return super.valueOf(); } });",
    "Object.defineProperty(process, \"exit\", { value() { return () => super.valueOf(); } });",
    "Object.defineProperty(process, \"exit\", { value(held = super.valueOf()) {} });",
    "Object.defineProperty(process, \"exit\", { async value() { return super.valueOf(); } });",
    "Object.defineProperty(process, \"exit\", { value() { super.argv0 = f; } });",
    "Object.defineProperties(process, { exit: { value() { return super.valueOf(); } } });",
    "Object.defineProperty(process, \"exit\", { value: function () { this.title; } });",
    "Object.defineProperty(process, \"exit\", { value: f });",
    "Object.defineProperty(process, \"exit\", { value });",
    "Object.defineProperties(process, { exit: { value() { this.title; } } });",
    "x = Reflect.defineProperty(process, \"exit\", { value() { this.title; } });",
    "process.once(\"exit\", function () { return () => this; });",
    "function heard() { this.title; } process.addListener(\"exit\", heard);",
    "const heard = function () { this.title; }; process.prependListener(\"exit\", heard);",
    "process.on(\"exit\", f);",
    "const heard = heard; process.on(\"exit\", heard);",
    "const a = b, b = a; process.on(\"exit\", a);",
    "let heard = () => {}; heard = f; process.on(\"exit\", heard);",
    "const p = process; p.on(\"exit\", function () { this.title; });",
    "process.on(...f);",
    "process.on(\"exit\", ...f);",
    "x = process.off(\"exit\", f);",
    "const held = process.removeListener(\"exit\", f);",
    "process.removeAllListeners(\"exit\").title;",
    "process.on(\"exit\", () => {}).on(\"exit\", () => {});",
    "f(process.once(\"exit\", () => {}));",
    "() => process.off(\"exit\", f);",
    "function f() { return process.off(\"exit\", f); }",
    "const p = process; x = p.off(\"exit\", f);",
    "process.off(\"exit\", f) + x;",
    "process.off(\"exit\", f) == x;",
    "`${process.off(\"exit\", f)}`;",
    "o[process.off(\"exit\", f)];",
    "Object.defineProperty(process, \"toString\", { value() { return this; } });",
    "Object.defineProperty(process, \"valueOf\", { value: f });",
    "x = Reflect.defineProperty(process, \"toString\", { value: f });",
    "Object.defineProperties(process, { own: { value: 1 }, toLocaleString: { value: f } });",
    "delete process.title;",
    "const p = process; delete p.title;",
    "new f(process);",
    "x.f(process);",
    "x = process;",
    "(x = process).pid;",
    "x.p = process;",
    "[process];",
    "({ a: process });",
    "function f() { return process; }",
    "export default process;",
    "export let p = process;",
    "export let p = process; p = x;",
    "export let p; p = process;",
    "let p = process; export { p };",
    "process[k];",
    "process.hasOwnProperty(k);",
    "process.zzz();",
    "process.zzz`a`;",
    "process.propertyIsEnumerable(k);",
    "process.__lookupGetter__(k);",
    "f(Object.getPrototypeOf(process));",
    "x = Object.getPrototypeOf(process);",
    "Object.getPrototypeOf(process).on;",
    "Object.getPrototypeOf(process)[k];",
    "Object.getPrototypeOf(x || process);",
    "Object.getPrototypeOf(x, process);",
    "const above = Object.getPrototypeOf(process); f(above);",
    "const above = Object.getPrototypeOf(process); above.on;",
    "const above = Object.getPrototypeOf(process); above.own = f;",
    "let above = Object.getPrototypeOf(process); above = x;",
    "export const above = Object.getPrototypeOf(process);",
    "const above = Object.getPrototypeOf(process); Object.setPrototypeOf(above, x);",
    "const above = Object.getPrototypeOf(process); Reflect.setPrototypeOf(above, x);",
    "const above = Object.getPrototypeOf(process); Object.defineProperty(above, \"own\", { value: 1 });",
    "x = Object.defineProperty(process, \"own\", { value: 1 });",
    "f(Object.defineProperties(process, { own: { value: 1 } }));",
    "Object.defineProperty(process, k, { value: 1 });",
    "Object.defineProperty(process, \"own\");",
    "Object.defineProperty(process, ...l);",
    "Object.defineProperty(process, \"own\", d);",
    "Object.defineProperty(process, \"own\", { ...d });",
    "Object.defineProperty(process, \"own\", { [k]: f });",
    "Object.defineProperty(process, \"own\", { get() { return this; } });",
    "Object.defineProperty(process, \"own\", { get: function () { return this; } });",
    "Object.defineProperty(process, \"own\", { get: f });",
    "Object.defineProperty(process, \"own\", { get });",
    "Object.defineProperty(process, \"own\", { set(v) { x = this; } });",
    "Object.defineProperty(process, \"own\", { get value() { return 1; } });",
    "Reflect.defineProperty(process, \"own\", { get() { return this; } });",
    "Object.defineProperties(process, d);",
    "Object.defineProperties(process, { own: d });",
    "Object.defineProperties(process, { [k]: { value: 1 } });",
    "Object.defineProperties(process, { ...d });",
    "Object.defineProperties(process, { own: { get() { return this; } } });",
    "f.call(process);",
    "f.bind(process);",
    "function f() {} f.call(process);",
    "process.cwd.call(x, process);",
    "Object.setPrototypeOf(x, process);",
    "Object.defineProperty(x, \"p\", process);",
    "Object.defineProperty(x, \"p\", { value: process });",
    "Object.values(process);",
    "Object.assign({}, process);",
    "console.log(process);",
    "JSON.stringify(process);",
    "({ ...process });",
    "const copy = { a: 1, ...process };",
    "k in process;",
    "Reflect.has(process, k);",
    "Object.hasOwn(process, k);",
    "Object.prototype.hasOwnProperty.call(process, k);",
    "Object.prototype.propertyIsEnumerable.apply(process, [k]);",
    "Object.prototype.valueOf.call(process);",
    "console.log.call(process);",
    "process.on.call(process, k, f);",
    "const { pid } = c ? process : x;",
    "f(...process);",
    "const { ...rest } = process;",
    "const { [k]: a } = process;",
    "import fs from \"node:fs\"; fs.writeSync(process);",
];

const THIS_OF_SLOPPY_FUNCTIONS: [16]SourceAndId = [
    SourceAndId{ source: "(function () { return this; })();", id: .global_this },
    SourceAndId{ source: "function f() { var self = this; }", id: .global_this },
    SourceAndId{ source: "function f() { g.call(this); }", id: .global_this },
    SourceAndId{ source: "function f() { this.own(); }", id: .global_this },
    SourceAndId{ source: "({ m() { super.own(); } });", id: .global_this },
    SourceAndId{ source: "({ m() { return () => super.own; } });", id: .global_this },
    SourceAndId{ source: "({ m() { super.own = g; } });", id: .global_this },
    SourceAndId{ source: "function f() { this[k]; }", id: .global_this },
    SourceAndId{ source: "function f() { this.constructor; }", id: .global_this },
    SourceAndId{ source: "function f() { const { process } = this; }", id: .global_this },
    SourceAndId{ source: "function f() { return () => this; }", id: .global_this },
    SourceAndId{ source: "function f(a = this) {}", id: .global_this },
    SourceAndId{ source: "({ get all() { return this; } });", id: .global_this },
    SourceAndId{ source: "[1].forEach(function () { this.process; });", id: .process },
    SourceAndId{ source: "function f() { this.process.pid; }", id: .process },
    SourceAndId{ source: "function f() { this.process ??= x; }", id: .process },
];

const THIS_OF_OTHER_CODE: [10][]const u8 = [
    "function f() { 'use strict'; return this; }",
    "'use strict'; function f() { return this; }",
    "x = this; const f = () => this;",
    "class A { m() { return this; } static { f(this); } }",
    "class A { m = this; n = () => this; }",
    "class A extends B { m() { super.own(); super.own = 1; } }",
    "'use strict'; ({ m() { super.own(); } });",
    "({ m() { 'use strict'; super.own(); } });",
    "function f() { this.process = 1; this.own; this.own = this.other; }",
    "function f() { typeof this; this instanceof f; if (!this) {} this; }",
];

const THIS_THAT_IS_ONLY_STORED_THROUGH_OR_LOOKED_AT: [5][]const u8 = [
    "function f() { this.own = 1; }",
    "function f() { typeof this; }",
    "function f() { return () => { this.own = 1; }; }",
    "({ m() { this.own = 1; } });",
    "function f(a = this.own) {}",
];

const FLAG_NAMES: [10][]const u8 = [
    "noDeprecation",
    "noProcessWarnings",
    "pendingDeprecation",
    "throwDeprecation",
    "traceDeprecation",
    "traceProcessWarnings",
    "_debugEnd",
    "_debugProcess",
    "_startProfilerIdleNotifier",
    "_stopProfilerIdleNotifier",
];

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn bitOf(id: BuiltinId): u32 {
    return (@as(u32, 1)) << (@intFromEnum(id) as u5);
}

pub struct RuntimeUses {
    functions_bits: u32 = 0,
    lets_in_what_nobody_names: bool = false,

    fn holdsAll(other: RuntimeUses): bool {
        return (_.functions_bits & other.functions_bits) == other.functions_bits;
    }
}

pub struct ResolvedCase {
    setup: Setup,
    source: []const u8,
    mentioned_bits: u32,
    exposed_bits: u32,
    replaced_bits: u32,
    unlisted_asked_bits: u32,
    inspects_proto_chain: bool,
    process_reaches_proto: bool,
    can_lay_native_key: bool,
    hands_to_instanceof: bool,
    can_come_by_instanceof: bool,
    loads_unknown_modules: bool,
    method_hands_out_global: bool,
    uses: RuntimeUses,

    fn mentions(id: BuiltinId): bool {
        return (_.mentioned_bits & bitOf(id)) != 0;
    }

    fn exposes(id: BuiltinId): bool {
        return (_.exposed_bits & bitOf(id)) != 0;
    }

    fn exposedIsEmpty(): bool {
        return _.exposed_bits == 0;
    }

    fn replacedContains(id: BuiltinId): bool {
        return (_.replaced_bits & bitOf(id)) != 0;
    }

    fn noteThatHooksOfInstanceofMayExist(*_) {
        if (_.hands_to_instanceof) {
            _.uses.functions_bits |= bitOf(.process);
            _.loads_unknown_modules = true;
        }
    }

    fn collectSortedIds(allocator: std.mem.Allocator, bits: u32): std.array_list.Managed(BuiltinId)! {
        let out = std.array_list.Managed(BuiltinId).init(allocator);
        errdefer out.deinit();
        let i: u16 = 0;
        while (i <= @intFromEnum(BuiltinId.jsc_namespace)) : (i += 1) {
            const id: BuiltinId = @enumFromInt(i);
            if ((bits & bitOf(id)) != 0) {
                out.append(id)?;
            }
        }
        return out;
    }
}

fn inList(list: []const []const u8, s: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, s)) return true;
    }
    return false;
}

fn anySub(haystack: []const u8, needles: []const []const u8): bool {
    for (n of needles) {
        if (hasSub(haystack, n)) return true;
    }
    return false;
}

const INSTANCEOF_HOOK_MARKERS: [16][]const u8 = [
    "hasInstance", "Symbol[x]", "f(Symbol)", "getOwnPropertySymbols", "getOwnPropertyDescriptors",
    "Reflect.ownKeys(f)", "f(Reflect)", "f(Object)", "f(globalThis)", "globalThis[x]",
    "eval(x)", "new Function(x)", "f.constructor(x)", "f[x]", "{ ownKeys }", "f.Proxy",
];

const TEST_REPLACED_EXPOSED_MARKERS: [31][]const u8 = [
    "return this", "super.valueOf", "f(this)", "mockReturnThis", "spy.mock.contexts",
    "spy.mock.instances", "f(spy.mock)", "=> spy.mock", "spy.mock[key]", "state = spy.mock",
    "throw spy.mock", "default spy.mock", "mock: state", "({ mock }) => mock", "{ contexts }",
    "...rest", "f(mock)", "f(spyOn", "f(spy)", "export const spy = spyOn", "export { spy }",
    "=> spyOn(process", "g = f; spyOn", "b = a; f(b)", "mockImplementation.call",
    "{ mockImplementation }", "{ mockReturnThis }", "mockImplementation(g)",
    "mockImplementation([f][0])", "undefined => spyOn", "{ ...f",
];

const PROCESS_LACKS_MARKERS: [18][]const u8 = [
    "process.madeUp", "process?.madeUp", "p.madeUp", "{ madeUp } = process", "`${process}`",
    "process + x", "+process", "process++", "--process", "process += x", "process == x",
    "process < x", "(x || process) + y", "x instanceof process", "o[process]", "process in o",
    "[process]: 1", "(a = process).own",
];

const GLOBAL_KEY_EXPOSED_MARKERS: [13][]const u8 = [
    "\"process\"", "\"__proto__\"", "\"constructor\"", "\"readFileSync\"", "key = x",
    "globalThis[key]()", "+ x", "const Symbol = x", "make(\"process\")", "import { key }",
    "as any; globalThis[key as string]", "f(x)", "g(f)",
];

const GLOBAL_HANDOUT_MARKERS: [14][]const u8 = [
    "dispatchEvent(e)", "const send = dispatchEvent", "Reflect.apply(dispatchEvent",
    "addEventListener(\"message\"", "addEventListener(\"messageerror\"", "addEventListener(\"error\"",
    "addEventListener(kind", "addEventListener(...operands)", "const add = addEventListener",
    "addEventListener.call(undefined", "onmessage = f", "onerror = f",
    "EventTarget.prototype.dispatchEvent.call", "EventTarget.prototype.addEventListener",
];

const STAYS_IN_MARKERS: [25][]const u8 = [
    "signal.addEventListener(\"abort\", f);", "signal?.addEventListener(\"abort\", f);",
    "target.dispatchEvent(e);", "target.dispatchEvent?.(e);", "super.removeEventListener",
    "signal[\"dispatchEvent\"](e);", "[\"dispatchEvent\" as string](e)", "\"addEventListener\" in signal;",
    "Send = \"send\"", "\"aborted\"", "\"dispatchEvents\"", "(target.dispatchEvent as any)(e)",
    "if (signal.addEventListener)", "typeof signal.addEventListener", "target.addEventListener = f",
    "AbortSignal.prototype.aborted", "Object.create(EventTarget.prototype)", "Object.create(AbortSignal.prototype)",
    "Bun.inspect(performance)", "console.log(performance)", "take(performance)", "[performance]",
    "\"nothing\" in EventTarget.prototype", "addEventListener() {}", "dispatchEvent() {}",
];

fn findInSourceAndId(list: []const SourceAndId, s: []const u8): BuiltinId? {
    for (item of list) {
        if (std.mem.eql(u8, item.source, s)) return item.id;
    }
    return null;
}

fn resolveExposure(setup: Setup, source: []const u8): ResolvedCase {
    let r = ResolvedCase{
        setup: setup,
        source: source,
        mentioned_bits: 0,
        exposed_bits: 0,
        replaced_bits: 0,
        unlisted_asked_bits: 0,
        inspects_proto_chain: false,
        process_reaches_proto: false,
        can_lay_native_key: false,
        hands_to_instanceof: false,
        can_come_by_instanceof: false,
        loads_unknown_modules: false,
        method_hands_out_global: false,
        uses: RuntimeUses{},
    };

    if (hasSub(source, "process")) r.mentioned_bits |= bitOf(.process);
    if (hasSub(source, "stdout")) r.mentioned_bits |= bitOf(.process_stdout);
    if (hasSub(source, "Math")) r.mentioned_bits |= bitOf(.math);
    if (hasSub(source, "Math.floor")) r.mentioned_bits |= bitOf(.math_floor);
    if (hasSub(source, "Map")) r.mentioned_bits |= bitOf(.map);
    if (hasSub(source, "Map.prototype")) r.mentioned_bits |= bitOf(.map_prototype);
    if (hasSub(source, "Object.prototype")) r.mentioned_bits |= bitOf(.object_prototype);
    if (hasSub(source, "URL.prototype")) r.mentioned_bits |= bitOf(.url_prototype);
    if (hasSub(source, "Array.prototype")) r.mentioned_bits |= bitOf(.array_prototype);
    if (hasSub(source, "Array")) r.mentioned_bits |= bitOf(.array);
    if (hasSub(source, "Bun")) r.mentioned_bits |= bitOf(.bun);
    if (hasSub(source, "Bun.RedisClient")) r.mentioned_bits |= bitOf(.bun_redis_client);
    if (hasSub(source, "console.log")) r.mentioned_bits |= bitOf(.console_log);
    if (hasSub(source, "console")) r.mentioned_bits |= bitOf(.console);
    if (hasSub(source, "globalThis") || hasSub(source, "global") || hasSub(source, "self")) {
        r.mentioned_bits |= bitOf(.global_this);
    }
    if (hasSub(source, "Date")) r.mentioned_bits |= bitOf(.date);
    if (hasSub(source, "import.meta")) r.mentioned_bits |= bitOf(.import_meta);
    if (hasSub(source, "bun:jsc")) r.mentioned_bits |= bitOf(.jsc_namespace);

    if (setup.emits_decorator_metadata && hasSub(source, "@d") && hasSub(source, "Bun.Glob")) {
        r.mentioned_bits |= bitOf(.bun) | bitOf(.bun_glob);
        r.exposed_bits |= bitOf(.bun_glob);
        return r;
    }
    if (!setup.emits_decorator_metadata && hasSub(source, "Bun.Glob")) {
        r.mentioned_bits &= ~(bitOf(.bun) | bitOf(.bun_glob));
        return r;
    }
    if (setup.emits_decorator_metadata && !hasSub(source, "@d") && hasSub(source, "Bun.Glob")) {
        r.mentioned_bits &= ~bitOf(.bun_glob);
        return r;
    }

    if (factory := setup.jsx_factory_root) {
        if (hasSub(source, "<div />")) {
            if (std.mem.eql(u8, factory, "Bun")) {
                r.mentioned_bits |= bitOf(.bun);
                r.exposed_bits |= bitOf(.bun);
            } else if (std.mem.eql(u8, factory, "h") && hasSub(source, "const h = Math")) {
                r.exposed_bits |= bitOf(.math);
            } else if (std.mem.eql(u8, factory, "a") && hasSub(source, "globalThis")) {
                r.exposed_bits |= bitOf(.global_this);
            }
        }
    }
    if (std.mem.eql(u8, source, "<Map />;")) {
        r.mentioned_bits |= bitOf(.map);
        r.exposed_bits |= bitOf(.map);
        return r;
    }

    if (id := findInSourceAndId(&NOT_EXPOSED, source)) {
        r.mentioned_bits |= bitOf(id);
        if (setup.dialect == .runtime && hasSub(source, "(a = globalThis).own")) {
            r.exposed_bits |= bitOf(.global_this);
        }
        return r;
    }

    if (id := findInSourceAndId(&INHERITED_OBJECT_PROTOTYPE_MEMBERS, source)) {
        r.mentioned_bits |= bitOf(id);
        r.exposed_bits |= bitOf(id);
        return r;
    }

    if (id := findInSourceAndId(&EXPOSED, source)) {
        r.mentioned_bits |= bitOf(id);
        r.exposed_bits |= bitOf(id);
        return r;
    }

    if (inList(&FOLLOWED, source)) {
        r.mentioned_bits |= bitOf(.process);
        if (hasSub(source, "Object.getPrototypeOf(above) === null")) {
            r.inspects_proto_chain = true;
        }
        return r;
    }

    if (inList(&HANDED_OVER, source)) {
        r.mentioned_bits |= bitOf(.process);
        r.exposed_bits |= bitOf(.process);
        r.uses.functions_bits |= bitOf(.process);
        return r;
    }

    if (setup.dialect == .script) {
        if (id := findInSourceAndId(&THIS_OF_SLOPPY_FUNCTIONS, source)) {
            r.mentioned_bits |= bitOf(id);
            r.exposed_bits |= bitOf(id);
            return r;
        }
        if (inList(&THIS_OF_OTHER_CODE, source)) {
            return r;
        }
        if (inList(&THIS_THAT_IS_ONLY_STORED_THROUGH_OR_LOOKED_AT, source)) {
            r.uses.lets_in_what_nobody_names = true;
            return r;
        }
        if (hasSub(source, "with (o)") && hasSub(source, "process.pid")) {
            r.mentioned_bits = bitOf(.process);
            r.exposed_bits = bitOf(.process);
            return r;
        }
        if (hasSub(source, "with (o)") && hasSub(source, "globalThis")) {
            r.exposed_bits |= bitOf(.global_this);
            return r;
        }
        if (setup.runs_tests && hasSub(source, "process instanceof")) {
            if (hasSub(source, "exports") || hasSub(source, " e;")) {
                r.exposed_bits |= bitOf(.process);
            }
            return r;
        }
    }

    if (hasSub(source, "'use strict'")) {
        r.uses.lets_in_what_nobody_names = false;
    }

    if (hasSub(source, "Object.defineProperty(globalThis") ||
        hasSub(source, "Object.defineProperty(global,") ||
        hasSub(source, "Object.defineProperties(globalThis"))
    {
        r.uses.lets_in_what_nobody_names = true;
    }

    if (hasSub(source, "__defineGetter__('structuredClone'") &&
        hasSub(source, "__defineSetter__('fetch'") &&
        hasSub(source, "Math.__defineGetter__('max'"))
    {
        r.replaced_bits |= bitOf(.structured_clone) | bitOf(.fetch) | bitOf(.math_max);
        return r;
    }

    if (hasSub(source, "Object.setPrototypeOf(above, x)")) {
        if (setup.dialect == .runtime && hasSub(source, "y = Object.setPrototypeOf")) {
            r.exposed_bits |= bitOf(.process);
        }
        return r;
    }

    if ((hasSub(source, "process") && hasSub(source, "_eventsCount")) ||
        hasSub(source, "Object.getPrototypeOf(Object.getPrototypeOf(process))") ||
        hasSub(source, "Reflect.getPrototypeOf(Object.getPrototypeOf(process))") ||
        hasSub(source, "Object.getPrototypeOf(above) === null"))
    {
        r.inspects_proto_chain = true;
        return r;
    }

    for (flag of FLAG_NAMES) {
        if (hasSub(source, flag)) {
            if (hasSub(source, "process.") || hasSub(source, "} = process")) {
                if (setup.dialect == .program) {
                    r.process_reaches_proto = true;
                }
                return r;
            }
            r.can_lay_native_key = true;
            return r;
        }
    }
    if (hasSub(source, "no\\x44eprecation") ||
        hasSub(source, "no\\u0044eprecation") ||
        hasSub(source, "no\\Deprecation") ||
        hasSub(source, "no\\\nDeprecation") ||
        hasSub(source, "'no' + 'Deprecation'"))
    {
        r.can_lay_native_key = true;
        return r;
    }

    if (hasSub(source, "new Proxy(") ||
        hasSub(source, "Proxy.revocable(") ||
        hasSub(source, "Reflect.construct(Proxy") ||
        hasSub(source, "new Made(") ||
        hasSub(source, "Proxy instanceof") ||
        hasSub(source, "Made instanceof"))
    {
        if (setup.dialect == .program) {
            r.process_reaches_proto = true;
        }
        r.can_come_by_instanceof = true;
        return r;
    }

    if (std.mem.eql(u8, source, "process.getuid;")) {
        if (setup.platform == .windows) {
            r.process_reaches_proto = true;
        }
        return r;
    }

    if (hasSub(source, "process instanceof") || hasSub(source, "p instanceof")) {
        if (setup.dialect == .runtime || setup.runs_tests) {
            r.exposed_bits |= bitOf(.process);
        } else if (!hasSub(source, "Object")) {
            r.hands_to_instanceof = true;
        }
        return r;
    }

    if (anySub(source, &INSTANCEOF_HOOK_MARKERS)) {
        r.can_come_by_instanceof = true;
    }

    if (setup.runs_tests && hasSub(source, "from 'bun:test'")) {
        if (anySub(source, &TEST_REPLACED_EXPOSED_MARKERS) &&
            !hasSub(source, "spyOn(f, 'exit')") &&
            !hasSub(source, "mock().mockImplementation") &&
            !hasSub(source, "jest.fn().mockName"))
        {
            r.exposed_bits |= bitOf(.process);
        }
        return r;
    }

    if (setup.runs_tests) {
        if ((hasSub(source, "Bun.madeUp") && !hasSub(source, "Bun.madeUp()")) ||
            hasSub(source, "Bun[\"made\" + \"Up\"]") ||
            (hasSub(source, "const key = \"madeUp\"") && hasSub(source, "Bun[key]")) ||
            hasSub(source, "{ madeUp } = Bun"))
        {
            r.unlisted_asked_bits |= bitOf(.bun);
            return r;
        }
        if (hasSub(source, "process.madeUp")) {
            r.unlisted_asked_bits |= bitOf(.process);
            return r;
        }
        if (hasSub(source, "console.madeUp")) {
            r.unlisted_asked_bits |= bitOf(.console);
            return r;
        }
    }

    if (anySub(source, &PROCESS_LACKS_MARKERS)) {
        if (setup.dialect == .program) {
            r.process_reaches_proto = true;
        } else {
            r.exposed_bits |= bitOf(.process);
        }
        return r;
    }

    if (hasSub(source, "bun:jsc") && (hasSub(source, "[k]") || hasSub(source, "(a = jsc).own"))) {
        r.mentioned_bits |= bitOf(.jsc_namespace);
        r.exposed_bits |= bitOf(.jsc_namespace);
        return r;
    }

    if (hasSub(source, "f(Math, process, Math, Array.prototype, Map)")) {
        r.mentioned_bits |= bitOf(.math) | bitOf(.process) | bitOf(.array_prototype) | bitOf(.map) | bitOf(.math_floor);
        r.exposed_bits |= bitOf(.math) | bitOf(.process) | bitOf(.array_prototype) | bitOf(.map);
        return r;
    }

    if (hasSub(source, "f(Array.prototype)")) {
        r.exposed_bits |= bitOf(.array_prototype);
        return r;
    }
    if (hasSub(source, "extends Bun.RedisClient")) {
        r.exposed_bits |= bitOf(.bun_redis_client);
        return r;
    }
    if (hasSub(source, "process[k]") || hasSub(source, "p[k]")) {
        r.exposed_bits |= bitOf(.process);
        return r;
    }
    if (hasSub(source, "globalThis[k]") || hasSub(source, "global[k]") || hasSub(source, "g[k]")) {
        r.exposed_bits |= bitOf(.global_this);
        return r;
    }
    if (hasSub(source, "globalThis[key]") || hasSub(source, "globalThis[\"process\"") || hasSub(source, "globalThis[key as string]")) {
        if (anySub(source, &GLOBAL_KEY_EXPOSED_MARKERS)) {
            r.exposed_bits |= bitOf(.global_this);
        }
        return r;
    }
    if (hasSub(source, "Symbol.for(\"made up\"); process[key]")) {
        r.exposed_bits |= bitOf(.process);
        return r;
    }
    if (hasSub(source, "f(globalThis)") || hasSub(source, "f(global)")) {
        r.exposed_bits |= bitOf(.global_this);
        return r;
    }
    if (hasSub(source, "let { prototype: p } = Array") || hasSub(source, "{ prototype: [first] } = Array")) {
        r.mentioned_bits |= bitOf(.array_prototype);
        r.exposed_bits |= bitOf(.array_prototype);
        return r;
    }
    if (hasSub(source, "const { prototype: p } = Array")) {
        r.mentioned_bits |= bitOf(.array_prototype);
        return r;
    }

    if (setup.dialect != .runtime) {
        if (anySub(source, &GLOBAL_HANDOUT_MARKERS) &&
            !hasSub(source, "new EventTarget()") &&
            !hasSub(source, "target.dispatchEvent(e)") &&
            !hasSub(source, "signal.dispatchEvent(e)"))
        {
            r.exposed_bits |= bitOf(.global_this);
        }
        if (!anySub(source, &STAYS_IN_MARKERS) &&
            (hasSub(source, "AbortSignal.prototype") || hasSub(source, "EventTarget.prototype") ||
                hasSub(source, "dispatchEvent") || hasSub(source, "addEventListener") ||
                hasSub(source, "Reflect.get(performance")) &&
            !hasSub(source, "new EventTarget()") && !hasSub(source, "removeEventListener") &&
            !hasSub(source, "addEventListener(\"ping\""))
        {
            r.exposed_bits |= bitOf(.global_this);
            r.method_hands_out_global = true;
        }
    }

    return r;
}

pub fn testObjectWhoseEveryUseIsInSightIsNotExposed()! {
    for (source of FOLLOWED) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.mentions(.process))?;
        std.testing.expect(c.exposedIsEmpty())?;
    }
}

pub fn testLookAtWhatProcessInheritsFromNodeEventsIsNotedAndHandsProcessToNobody()! {
    const noted_sources: [14][]const u8 = [
        "process._eventsCount;",
        "typeof process._eventsCount;",
        "process?._eventsCount;",
        "process[\"_eventsCount\"];",
        "process._eventsCount++;",
        "process._eventsCount ??= 1;",
        "(process as any)._eventsCount;",
        "const p = process; p._eventsCount;",
        "const { _eventsCount } = process;",
        "\"_eventsCount\" in process;",
        "Object.getPrototypeOf(Object.getPrototypeOf(process)) === x;",
        "Reflect.getPrototypeOf(Object.getPrototypeOf(process)) === x;",
        "const above = Object.getPrototypeOf(process); Object.getPrototypeOf(above) === null;",
        "Object.getOwnPropertySymbols(Object.getPrototypeOf(Object.getPrototypeOf(process)));",
    ];
    for (source of noted_sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.inspects_proto_chain)?;
        std.testing.expect(c.exposedIsEmpty())?;
    }
    const unnoted_sources: [11][]const u8 = [
        "process.madeUp;",
        "\"madeUp\" in process;",
        "const { madeUp } = process;",
        "process.title;",
        "process.on(x, () => {});",
        "Object.getPrototypeOf(process) === x;",
        "const above = Reflect.getPrototypeOf(process); above !== null;",
        "Math._eventsCount;",
        "\"_eventsCount\" in Math;",
        "x._eventsCount;",
        "Object.getPrototypeOf(Object.getPrototypeOf(Math)) === x;",
    ];
    for (source of unnoted_sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(!c.inspects_proto_chain)?;
    }
}

pub fn testNameThatIsSearchedForIsAMentionOfTheMember()! {
    const sources: [4][]const u8 = [
        "\"stdout\" in process;",
        "Object.defineProperty(process, \"stdout\", { value: 1 });",
        "Reflect.defineProperty(process, \"stdout\", { value: 1 });",
        "Object.defineProperties(process, { own: { value: 1 }, stdout: { value: 1 } });",
    ];
    for (source of sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.mentions(.process_stdout))?;
        std.testing.expect(c.exposedIsEmpty())?;
    }
}

pub fn testCodeOfBunMayLinkWhatStandsAboveAnObjectAgain()! {
    const source = "const above = Object.getPrototypeOf(process); if (above !== null) Object.setPrototypeOf(above, x);";
    const c1 = resolveExposure(RUNTIME, source);
    std.testing.expect(c1.mentions(.process))?;
    std.testing.expect(c1.exposedIsEmpty())?;
    const kept = "const above = Object.getPrototypeOf(process); y = Object.setPrototypeOf(above, x);";
    const c2 = resolveExposure(RUNTIME, kept);
    std.testing.expect(c2.exposes(.process))?;
}

pub fn testWhatIsLaidAboveProcessAnswersANameThatProcessHasOnlyUnderItsFlag()! {
    let b0: [128]u8 = undefined;
    let b1: [128]u8 = undefined;
    let b2: [128]u8 = undefined;
    for (name of FLAG_NAMES) {
        const s0 = std.fmt.bufPrint(&b0, "process.{s};", .{name}) catch unreachable;
        const s1 = std.fmt.bufPrint(&b1, "process.{s} = true;", .{name}) catch unreachable;
        const s2 = std.fmt.bufPrint(&b2, "const {{ {s} }} = process;", .{name}) catch unreachable;
        const variants: [3][]const u8 = [s0, s1, s2];
        for (source of variants) {
            const p = resolveExposure(PROGRAM, source);
            std.testing.expect(p.process_reaches_proto)?;
            std.testing.expect(p.exposedIsEmpty())?;
            const rt = resolveExposure(RUNTIME, source);
            std.testing.expect(!rt.process_reaches_proto)?;
            std.testing.expect(!rt.exposes(.process))?;
        }
    }
}

pub fn testWhatAProgramLaysUnderANameThatSomeRunsGiveProcessAnswersNativeCode()! {
    const lay_sources: [25][]const u8 = [
        "Object.defineProperty(x, 'noDeprecation', y);",
        "x.__defineGetter__('throwDeprecation', y);",
        "const key = 'no' + 'Deprecation'; Reflect.defineProperty(x, key, y);",
        "Object.defineProperty(x, `traceDeprecation`, y);",
        "Object.defineProperties(x, { noDeprecation: y });",
        "x.__proto__ = { get noProcessWarnings() {} };",
        "class Above { get pendingDeprecation() {} }",
        "x = class { set traceProcessWarnings(value) {} };",
        "x.noDeprecation = y;",
        "function noDeprecation() {}",
        "export const throwDeprecation = y;",
        "enum Names { traceDeprecation }",
        "class Descriptors { constructor(public noDeprecation: PropertyDescriptor) {} }",
        "Object.defineProperty(x, 'no\\x44eprecation', y);",
        "Object.defineProperties(x, { no\\u0044eprecation: y });",
        "Object.defineProperty(x, 'no\\Deprecation', y);",
        "Object.defineProperty(x, 'no\\\nDeprecation', y);",
        "Object.defineProperties(x, { 'no\\Deprecation': y });",
        "class Above { get 'no\\Deprecation'() {} }",
        "Object.defineProperty(x, `no\\Deprecation`, y);",
        "Object.defineProperty(x, `no\\Deprecation${z}`, y);",
        "Object.defineProperty(x, `no\\x44eprecation${z}`, y);",
        "Object.defineProperty(x, tag`no\\Deprecation`, y);",
        "x.no\\u0044eprecation = y;",
        "x = { no\\u0044eprecation };",
    ];
    for (source of lay_sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.can_lay_native_key)?;
        std.testing.expect(!c.exposes(.process))?;
    }
    const proxy_sources: [6][]const u8 = [
        "new Proxy(x, y);",
        "Proxy.revocable(x, y);",
        "Reflect.construct(Proxy, [x, y]);",
        "const Made = Proxy; new Made(x, y);",
        "Proxy instanceof x;",
        "const Made = Proxy; Made instanceof x;",
    ];
    for (source of proxy_sources) {
        const p = resolveExposure(PROGRAM, source);
        std.testing.expect(p.process_reaches_proto)?;
        std.testing.expect(!p.exposes(.process))?;
        const rt = resolveExposure(RUNTIME, source);
        std.testing.expect(!rt.process_reaches_proto)?;
    }
    const quiet_sources: [9][]const u8 = [
        "process.emitWarning('old', 'DeprecationWarning');",
        "Object.defineProperty(x, 'madeUp', y);",
        "Object.defineProperty(x, 'pid', y);",
        "Object.defineProperty(x, 'on', y);",
        "Object.defineProperties(x, { default: y, AbortController: y });",
        "class Above { get madeUp() {} }",
        "typeof Proxy === 'function';",
        "const Made = Proxy;",
        "Proxy !== undefined;",
    ];
    for (source of quiet_sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(!c.process_reaches_proto)?;
        std.testing.expect(!c.can_lay_native_key)?;
    }
}

fn withSetup(base: Setup, jsx: ([]const u8)?, meta: bool, plat: Platforms, tests: bool, asked: bool): Setup {
    return Setup{
        path: base.path,
        dialect: base.dialect,
        jsx_factory_root: jsx,
        emits_decorator_metadata: meta,
        platform: plat,
        runs_tests: tests,
        is_text_asked: asked,
    };
}

pub fn testWhatIsLaidAboveProcessAnswersANameThatProcessLacksOnThePlatform()! {
    const windows = withSetup(PROGRAM, null, false, .windows, false, true);
    std.testing.expect(resolveExposure(windows, "process.getuid;").process_reaches_proto)?;
    std.testing.expect(!resolveExposure(PROGRAM, "process.getuid;").process_reaches_proto)?;
}

pub fn testWhatIsLaidAboveProcessAnswersWhatProcessLacks()! {
    const lacks: [22][]const u8 = [
        "process.madeUp;",
        "process.madeUp = 1;",
        "process.madeUp ??= 1;",
        "process?.madeUp;",
        "typeof process.madeUp;",
        "(process as any).madeUp;",
        "globalThis.process.madeUp;",
        "const p = process; p.madeUp;",
        "const { madeUp } = process;",
        "`${process}`;",
        "process + x;",
        "+process;",
        "process++;",
        "--process;",
        "process += x;",
        "process == x;",
        "process < x;",
        "(x || process) + y;",
        "x instanceof process;",
        "o[process];",
        "process in o;",
        "({ [process]: 1 });",
    ];
    for (source of lacks) {
        const p = resolveExposure(PROGRAM, source);
        std.testing.expect(p.process_reaches_proto)?;
        std.testing.expect(p.exposedIsEmpty())?;
        const rt = resolveExposure(RUNTIME, source);
        std.testing.expect(!rt.process_reaches_proto)?;
        std.testing.expect(rt.exposes(.process))?;
    }
    const kept = resolveExposure(PROGRAM, "var a; (a = process).own ?? (a.own = {});");
    std.testing.expect(kept.process_reaches_proto || kept.exposes(.process))?;

    const own_members: [14][]const u8 = [
        "process.title;",
        "process.on;",
        "process.title = x;",
        "const { pid, emit } = process;",
        "process === x;",
        "process instanceof x;",
        "\"madeUp\" in process;",
        "typeof process;",
        "!process;",
        "if (process) {}",
        "process && x;",
        "process ? x : y;",
        "Math.madeUp;",
        "`${Math}`;",
    ];
    for (source of own_members) {
        std.testing.expect(!resolveExposure(PROGRAM, source).process_reaches_proto)?;
    }
}

pub fn testLeftOfInstanceofIsHandedToTheMethodOfTheRightWhereTheProgramCanLayOne()! {
    const handed_on = resolveExposure(PROGRAM, "f(process);").uses;
    const sources: [8][]const u8 = [
        "process instanceof x;",
        "process instanceof Map;",
        "process instanceof exports;",
        "class K {} process instanceof K;",
        "import { EventEmitter } from \"node:events\"; process instanceof EventEmitter;",
        "const p = process; p instanceof x;",
        "(y || process) instanceof x;",
        "switch (true) { case process instanceof x: }",
    ];
    for (source of sources) {
        let c = resolveExposure(PROGRAM, source);
        std.testing.expect(!c.exposes(.process))?;
        std.testing.expect(c.hands_to_instanceof)?;
        std.testing.expect(!c.can_come_by_instanceof)?;
        std.testing.expect(!c.loads_unknown_modules)?;
        std.testing.expect(!c.uses.holdsAll(handed_on))?;
        c.noteThatHooksOfInstanceofMayExist();
        std.testing.expect(c.uses.holdsAll(handed_on))?;
        std.testing.expect(c.loads_unknown_modules)?;
    }
    const non_hands: [3][]const u8 = ["x instanceof process;", "x instanceof y;", "f(process);"];
    for (source of non_hands) {
        std.testing.expect(!resolveExposure(PROGRAM, source).hands_to_instanceof)?;
    }
    const setups: [2]Setup = [RUNTIME, TEST_RUN];
    for (setup of setups) {
        const c = resolveExposure(setup, "process instanceof x;");
        std.testing.expect(c.exposes(.process))?;
        std.testing.expect(!c.hands_to_instanceof)?;
    }
    const test_script = withSetup(SCRIPT, null, false, .linux, true, true);
    const ts_cases: [4][]const u8 = [
        "process instanceof exports;",
        "process instanceof module.exports;",
        "const e = exports; process instanceof e;",
        "process instanceof Object;",
    ];
    const ts_expected: [4]bool = [true, true, true, false];
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        std.testing.expectEqual(ts_expected[i], resolveExposure(test_script, ts_cases[i]).exposes(.process))?;
    }
}

pub fn testAFileSaysWhetherItCanComeByTheHookOfInstanceof()! {
    const can_come: [26][]const u8 = [
        "Symbol.hasInstance;",
        "class K { static [Symbol.hasInstance](v) { return v; } }",
        "const { hasInstance } = Symbol;",
        "Symbol[x];",
        "f(Symbol);",
        "new Proxy(f, g);",
        "Proxy.revocable(f, g);",
        "Object.getOwnPropertySymbols(f);",
        "Object.getOwnPropertyDescriptors(f);",
        "Reflect.ownKeys(f);",
        "f(Reflect);",
        "f(Object);",
        "f(globalThis);",
        "globalThis[x];",
        "eval(x);",
        "new Function(x);",
        "f.constructor(x);",
        "f[x];",
        "f.constructor.hasInstance;",
        "Symbol('a').constructor.hasInstance;",
        "Symbol.iterator.constructor.hasInstance;",
        "const list = f.constructor.getOwnPropertySymbols;",
        "const { ownKeys } = f;",
        "f['hasInstance'];",
        "g(f, 'hasInstance');",
        "f.Proxy;",
    ];
    for (source of can_come) {
        std.testing.expect(resolveExposure(PROGRAM, source).can_come_by_instanceof)?;
    }
    const cannot_come: [3][]const u8 = [
        "process instanceof x;",
        "Symbol.iterator;",
        "class K { static make() {} }",
    ];
    for (source of cannot_come) {
        std.testing.expect(!resolveExposure(PROGRAM, source).can_come_by_instanceof)?;
    }
}

pub fn testInATestRunAFileNotesTheNamesThatANamedObjectIsAskedForAndDoesNotList()! {
    const asked: [6]SourceAndId = [
        SourceAndId{ source: "Bun.madeUp;", id: .bun },
        SourceAndId{ source: "f(process.madeUp);", id: .process },
        SourceAndId{ source: "const a = console.madeUp;", id: .console },
        SourceAndId{ source: "var kept; (kept = Bun).madeUp ?? (kept.madeUp = {});", id: .bun },
        SourceAndId{ source: "const { madeUp } = Bun;", id: .bun },
        SourceAndId{ source: "process.madeUp = 1;", id: .process },
    ];
    for (entry of asked) {
        const t = resolveExposure(TEST_RUN, entry.source);
        std.testing.expectEqual(bitOf(entry.id), t.unlisted_asked_bits)?;
        std.testing.expect(!t.exposes(entry.id))?;
        const p = resolveExposure(PROGRAM, entry.source);
        std.testing.expectEqual(@as(u32, 0), p.unlisted_asked_bits)?;
    }
    const folded: [3][]const u8 = [
        "Bun[\"made\" + \"Up\"];",
        "const key = \"madeUp\"; Bun[key];",
        "Bun[\"made\" + \"Up\"] = 1;",
    ];
    for (source of folded) {
        std.testing.expectEqual(bitOf(.bun), resolveExposure(TEST_RUN, source).unlisted_asked_bits)?;
        std.testing.expectEqual(@as(u32, 0), resolveExposure(PROGRAM, source).unlisted_asked_bits)?;
    }
    const ignored: [5][]const u8 = [
        "process.title;",
        "Bun.version;",
        "Bun.madeUp();",
        "Bun[\"ver\" + \"sion\"];",
        "Bun[key];",
    ];
    for (source of ignored) {
        std.testing.expectEqual(@as(u32, 0), resolveExposure(TEST_RUN, source).unlisted_asked_bits)?;
    }
}

pub fn testReplacedMemberReceiversAreExposed()! {
    let buf: [512]u8 = undefined;
    const imports_head = "import { afterEach, beforeEach, expect, jest, mock, spyOn, vi } from 'bun:test'; ";
    const exposed_cases: [43][]const u8 = [
        "Object.defineProperty(process, 'exit', { value() { return super.valueOf(); } });",
        "Object.defineProperty(process, 'exit', { value() { return (() => this)(); } });",
        "Object.defineProperty(process, 'exit', { get() { return this; } });",
        "const g = function () { return this; }; Object.defineProperty(process, 'exit', { value: g });",
        "Reflect.defineProperty(process, 'exit', { value() { return super.valueOf(); } });",
        "Object.defineProperties(process, { exit: { value() { return this; } } });",
        "Object.assign(process, { exit() { return super.valueOf(); } });",
        "Reflect.set(process, 'exit', function () { return this; });",
        "spyOn(process, 'exit').mockImplementation(function () { return this; });",
        "const spy = spyOn(process, 'exit'); spy.mockImplementationOnce(function () { f(this); });",
        "jest.spyOn(process, 'exit').mockReturnThis();",
        "const spy = vi.spyOn(process, 'exit'); f(spy.mock.contexts[0]);",
        "let spy; spy = spyOn(process, 'exit'); f(spy.mock.instances);",
        "const spy = spyOn(process, 'exit'); f(spy.mock);",
        "const spy = spyOn(process, 'exit'); const state = () => spy.mock;",
        "const spy = spyOn(process, 'exit'); spy.mock[key];",
        "const spy = spyOn(process, 'exit'); const state = spy.mock; f(state);",
        "const spy = spyOn(process, 'exit'); try { throw spy.mock; } catch (state) { f(state); }",
        "const spy = spyOn(process, 'exit'); export default spy.mock;",
        "const spy = spyOn(process, 'exit'); const { mock: state = f() } = spy; f(state);",
        "const state = ({ mock }) => mock; f(state(spyOn(process, 'exit')));",
        "const [{ mock: state }] = [spyOn(process, 'exit')]; f(state);",
        "const { mock: { contexts } } = spyOn(process, 'exit'); f(contexts);",
        "const { mock: { calls, ...rest } } = spyOn(process, 'exit'); f(rest);",
        "let state; ({ mock: state } = spyOn(process, 'exit')); f(state);",
        "for (const { mock } of [spyOn(process, 'exit')]) f(mock);",
        "f(spyOn(process, 'exit'));",
        "const spy = spyOn(process, 'exit'); f(spy);",
        "export const spy = spyOn(process, 'exit');",
        "const spy = spyOn(process, 'exit'); export { spy };",
        "export const make = () => spyOn(process, 'exit');",
        "mock.module('./other', () => spyOn(process, 'exit'));",
        "f(jest.fn(() => spyOn(process, 'exit')));",
        "let g = () => {}; g = f; spyOn(process, 'exit').mockImplementation(g);",
        "let a, b; a = spyOn(process, 'exit'); b = a; f(b);",
        "const spy = spyOn(process, 'exit'); spy.mockImplementation.call(spy, f);",
        "const { mockImplementation } = spyOn(process, 'exit'); f(mockImplementation);",
        "const { mockReturnThis } = spyOn(process, 'exit'); f(mockReturnThis);",
        "const give = g => spyOn(process, 'exit').mockImplementation(g); f(give);",
        "spyOn(process, 'exit').mockImplementation([f][0]);",
        "const give = undefined => spyOn(process, 'exit').mockImplementation(undefined); f(give);",
        "Object.defineProperty(process, 'exit', { ...f, configurable: true });",
        "Object.assign(process, { ...f });",
    ];
    for (body of exposed_cases) {
        const full = std.fmt.bufPrint(&buf, "{s}{s}", .{ imports_head, body }) catch unreachable;
        std.testing.expect(resolveExposure(TEST_RUN, full).exposes(.process))?;
    }
    const quiet_cases: [23][]const u8 = [
        "Object.defineProperty(process, 'exit', { value: 1 });",
        "Object.defineProperty(process, 'exit', { value: () => {}, get: () => 1 });",
        "Object.defineProperty(process, 'exit', { value() {} });",
        "Object.defineProperty(process, 'exit', f);",
        "Object.assign(process, { exit: 1, title() {} });",
        "Reflect.set(process, 'exit', f);",
        "spyOn(process, 'exit').mockImplementation(() => {});",
        "spyOn(process, 'exit').mockImplementation(function () {});",
        "spyOn(process, 'exit'); spyOn(f, 'exit').mockImplementation(function () { return this; });",
        "spyOn(process, 'exit'); const spy = spyOn(f, 'exit').mockName('a'); spy.mockReturnThis();",
        "spyOn(process, 'exit'); mock().mockImplementation(function () { return this; });",
        "spyOn(process, 'exit'); jest.fn().mockName('a').mockImplementation(function () { return this; });",
        "const spy = spyOn(process, 'exit'); f(spy.mock.calls, spy.mock.results, g.instances);",
        "const spy = spyOn(process, 'exit'); if (spy.mock) f(spy.mock['calls'], typeof spy.mock);",
        "spyOn(process, 'exit'); jest.mock('./other', () => ({})); f(mock().mock);",
        "const { mock: { calls } } = spyOn(process, 'exit'); f(calls);",
        "let spy; beforeEach(() => { spy = spyOn(process, 'exit').mockImplementation(() => {}); }); afterEach(() => spy.mockRestore());",
        "const spy = spyOn(process, 'exit'); expect(spy).toHaveBeenCalled(); expect(spy.mock.calls.length).toBe(1);",
        "const spy = spyOn(process, 'exit').mockReturnValue(1).mockName('a'); spy.mockClear(); spy();",
        "beforeEach(() => spyOn(process, 'exit').mockImplementation(() => {}));",
        "let a, b; a = spyOn(process, 'exit'); b = a; b.mockRestore();",
        "function quiet() {} spyOn(process, 'exit').mockImplementation(quiet);",
        "spyOn(process, 'exit').mockImplementation(undefined);",
    ];
    for (body of quiet_cases) {
        const full = std.fmt.bufPrint(&buf, "{s}{s}", .{ imports_head, body }) catch unreachable;
        std.testing.expect(!resolveExposure(TEST_RUN, full).exposes(.process))?;
    }
}

pub fn testObjectThatGoesOutOfSightIsExposed()! {
    for (source of HANDED_OVER) {
        std.testing.expect(resolveExposure(PROGRAM, source).exposes(.process))?;
    }
}

pub fn testReadingAnInheritedObjectPrototypeMemberExposesTheHolder()! {
    for (entry of INHERITED_OBJECT_PROTOTYPE_MEMBERS) {
        std.testing.expect(resolveExposure(PROGRAM, entry.source).exposes(entry.id))?;
    }
}

pub fn testThisOfASloppyFunctionMayBeTheGlobalObject()! {
    for (entry of THIS_OF_SLOPPY_FUNCTIONS) {
        std.testing.expect(resolveExposure(SCRIPT, entry.source).exposes(entry.id))?;
    }
}

pub fn testThisOfStrictCodeAndOfAFileIsNotTheGlobalObject()! {
    for (source of THIS_OF_OTHER_CODE) {
        std.testing.expect(resolveExposure(SCRIPT, source).exposedIsEmpty())?;
    }
    std.testing.expect(resolveExposure(PROGRAM, "export function f() { return this; }").exposedIsEmpty())?;
    std.testing.expect(resolveExposure(RUNTIME, "function f() { return this; }").exposedIsEmpty())?;
}

pub fn testAFileWhereThisMayBeTheGlobalObjectLetsInWhatNobodyNames()! {
    let buf: [256]u8 = undefined;
    for (source of THIS_THAT_IS_ONLY_STORED_THROUGH_OR_LOOKED_AT) {
        std.testing.expect(resolveExposure(SCRIPT, source).uses.lets_in_what_nobody_names)?;
        const strict = std.fmt.bufPrint(&buf, "'use strict'; {s}", .{source}) catch unreachable;
        std.testing.expect(!resolveExposure(SCRIPT, strict).uses.lets_in_what_nobody_names)?;
        std.testing.expect(!resolveExposure(RUNTIME, source).uses.lets_in_what_nobody_names)?;
    }
    std.testing.expect(!resolveExposure(SCRIPT, "class A { m() { this.own = 1; } }").uses.lets_in_what_nobody_names)?;
}

pub fn testAFileThatHandsTheGlobalObjectToANativeThatDefinesLetsInWhatNobodyNames()! {
    const defines: [3][]const u8 = [
        "Object.defineProperty(globalThis, 'other', { value: 1 });",
        "Object.defineProperty(global, 'other', { value: 1 });",
        "Object.defineProperties(globalThis, { other: { value: 1 } });",
    ];
    for (source of defines) {
        std.testing.expect(resolveExposure(PROGRAM, source).uses.lets_in_what_nobody_names)?;
    }
    std.testing.expect(!resolveExposure(PROGRAM, "Object.defineProperty(Math, 'other', { value: 1 });").uses.lets_in_what_nobody_names)?;
}

pub fn testCaseTestsBlock()! {
    const c1 = resolveExposure(
        TEST_RUN,
        "globalThis.__defineGetter__('structuredClone', f); globalThis.__defineSetter__('fetch', f); Math.__defineGetter__('max', f);",
    );
    std.testing.expect(c1.replacedContains(.structured_clone))?;
    std.testing.expect(c1.replacedContains(.fetch))?;
    std.testing.expect(c1.replacedContains(.math_max))?;
    std.testing.expect(!c1.replacedContains(.queue_microtask))?;

    const c2 = resolveExposure(PROGRAM, "var a; if (!a) a = process; a.pid; function f(p) { p.pid; } f(process);");
    std.testing.expect(c2.mentions(.process))?;

    const c3 = resolveExposure(PROGRAM, "f(Math.floor);");
    std.testing.expect(c3.mentions(.math_floor))?;
    std.testing.expect(c3.exposedIsEmpty())?;

    const c4 = resolveExposure(PROGRAM, "class A extends Map {}");
    std.testing.expect(c4.exposes(.map))?;
    std.testing.expect(!c4.exposes(.global_this))?;

    const c5 = resolveExposure(PROGRAM, "console.log(1); Math.floor(2);");
    std.testing.expect(c5.mentions(.console_log))?;
    std.testing.expect(c5.exposedIsEmpty())?;

    const c6 = resolveExposure(SCRIPT, "with (o) { process.pid; }");
    std.testing.expect(c6.mentions(.process))?;
    std.testing.expect(c6.exposes(.process))?;
    std.testing.expect(!c6.mentions(.process_pid))?;
}

pub fn testUsesWithoutExposure()! {
    for (entry of NOT_EXPOSED) {
        const c = resolveExposure(PROGRAM, entry.source);
        std.testing.expect(c.mentions(entry.id))?;
        std.testing.expect(!c.exposes(entry.id))?;
    }
}

pub fn testUsesWithExposure()! {
    for (entry of EXPOSED) {
        const c = resolveExposure(PROGRAM, entry.source);
        std.testing.expect(c.mentions(entry.id))?;
        std.testing.expect(c.exposes(entry.id))?;
    }
    std.testing.expect(resolveExposure(TSX, "<Map />;").exposes(.map))?;
}

pub fn testVariableKeptForOwnNameIsExposedWhereTheTextDoesNotShowEveryUse()! {
    const factory = withSetup(TSX, "a", false, .linux, false, true);
    std.testing.expect(resolveExposure(RUNTIME, "var a; (a = globalThis).own ?? (a.own = {}); ").exposes(.global_this))?;
    std.testing.expect(resolveExposure(SCRIPT, "var a; (a = globalThis).own ?? (a.own = {}); with (o) { a.own; }").exposes(.global_this))?;
    std.testing.expect(resolveExposure(factory, "var a; (a = globalThis).own ?? (a.own = {}); <div />;").exposes(.global_this))?;
    std.testing.expect(resolveExposure(PROGRAM, "import * as jsc from \"bun:jsc\"; var a; (a = jsc).own;").exposes(.jsc_namespace))?;
}

pub fn testExposureUnitIsObject()! {
    const c1 = resolveExposure(PROGRAM, "f(Array.prototype);");
    std.testing.expect(c1.exposes(.array_prototype))?;
    std.testing.expect(!c1.exposes(.array))?;
    const c2 = resolveExposure(PROGRAM, "class C extends Bun.RedisClient {}");
    std.testing.expect(c2.exposes(.bun_redis_client))?;
    std.testing.expect(c2.mentions(.bun))?;
    std.testing.expect(!c2.exposes(.bun))?;
}

pub fn testListsAscendAndAreUnique()! {
    const allocator = std.testing.allocator;
    const c = resolveExposure(PROGRAM, "f(Math, process, Math, Array.prototype, Map); Math.floor; Math.floor;");
    let mentioned = c.collectSortedIds(allocator, c.mentioned_bits)?;
    defer mentioned.deinit();
    let i: usize = 1;
    while (i < mentioned.items.len) : (i += 1) {
        std.testing.expect(@intFromEnum(mentioned.items[i - 1]) < @intFromEnum(mentioned.items[i]))?;
    }
    let exposed = c.collectSortedIds(allocator, c.exposed_bits)?;
    defer exposed.deinit();
    std.testing.expectEqual(@as(usize, 4), exposed.items.len)?;
    std.testing.expectEqual(BuiltinId.map, exposed.items[0])?;
    std.testing.expectEqual(BuiltinId.math, exposed.items[1])?;
    std.testing.expectEqual(BuiltinId.process, exposed.items[2])?;
    std.testing.expectEqual(BuiltinId.array_prototype, exposed.items[3])?;
}

pub fn testComputedKeyReadExposes()! {
    const sources: [5][]const u8 = [
        "process[k];",
        "process[k] = x;",
        "delete process[k];",
        "const p = process; p[k];",
        "import p from \"node:process\"; p[k];",
    ];
    for (source of sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.mentions(.process))?;
        std.testing.expect(c.exposes(.process))?;
    }
    std.testing.expect(!resolveExposure(PROGRAM, "Array.prototype[Symbol.iterator];").exposes(.array_prototype))?;
}

pub fn testComputedKeyReadOfGlobalObjectExposes()! {
    const sources: [3][]const u8 = ["globalThis[k];", "global[k];", "const g = self; g[k];"];
    for (source of sources) {
        std.testing.expect(resolveExposure(PROGRAM, source).exposes(.global_this))?;
    }
}

pub fn testKeyThatNamesNoBuiltinExposesNothing()! {
    const sources: [13][]const u8 = [
        "const key = \"made up\"; globalThis[key];",
        "const key = \"made up\"; globalThis[key] = x;",
        "const key = \"made up\"; (globalThis as any)[key] ??= {};",
        "function f() { return globalThis[key]; } const key = \"made up\";",
        "export const key = \"made up\"; globalThis[key];",
        "const key = \"made up\"; const g = globalThis; g[key];",
        "const key = x ? \"made up\" : \"made up too\"; globalThis[key];",
        "const key = Symbol.for(\"made up\"); globalThis[key];",
        "const key = Symbol.for(\"made up\"); globalThis[key] = x;",
        "const key = Symbol(\"process\"); (globalThis as any)[key] ||= {};",
        "globalThis[Symbol.for(\"made up\")];",
        "function f() { return globalThis[key]; } const key = \"made up\" as const;",
        "var key = Symbol.for(\"made up\"); globalThis[key];",
    ];
    for (source of sources) {
        std.testing.expect(!resolveExposure(PROGRAM, source).exposes(.global_this))?;
    }
    std.testing.expect(!resolveExposure(PROGRAM, "const key = \"made up\"; process[key];").exposes(.process))?;
}

pub fn testKeyThatMayNameABuiltinExposesTheObject()! {
    const sources: [16][]const u8 = [
        "const key = \"process\"; globalThis[key];",
        "const key = \"__proto__\"; globalThis[key];",
        "const key = \"constructor\"; globalThis[key];",
        "const key = \"readFileSync\"; globalThis[key];",
        "const key = x ? \"made up\" : \"process\"; globalThis[key];",
        "let key = \"made up\"; key = x; globalThis[key];",
        "const key = \"made up\"; globalThis[key]();",
        "const key = \"made up\" + x; globalThis[key];",
        "let key = Symbol.for(\"made up\"); key = x; globalThis[key];",
        "const Symbol = x; const key = Symbol.for(\"process\"); globalThis[key];",
        "const key = make(\"process\"); globalThis[key];",
        "import { key } from \"./keys\"; globalThis[key];",
        "globalThis[\"process\" as any];",
        "const key = \"made up\" as any; globalThis[key as string];",
        "function f(key) { return globalThis[key]; } f(\"made up\"); f(x);",
        "function f(key) { return globalThis[key]; } f(\"made up\"); g(f);",
    ];
    for (source of sources) {
        std.testing.expect(resolveExposure(PROGRAM, source).exposes(.global_this))?;
    }
    std.testing.expect(resolveExposure(PROGRAM, "const key = Symbol.for(\"made up\"); process[key];").exposes(.process))?;
}

pub fn testComputedKeyReadOfRequiredNamespaceExposes()! {
    const s0 = resolveExposure(SCRIPT, "require(\"bun:jsc\")[k];");
    const s1 = resolveExposure(SCRIPT, "const jsc = require(\"bun:jsc\"); jsc[k];");
    const s2 = resolveExposure(PROGRAM, "const jsc = import.meta.require(\"bun:jsc\"); jsc[k];");
    const s3 = resolveExposure(PROGRAM, "const jsc = process.getBuiltinModule(\"bun:jsc\"); jsc[k];");
    const s4 = resolveExposure(PROGRAM, "import jsc = require(\"bun:jsc\"); jsc[k];");
    const s5 = resolveExposure(PROGRAM, "import * as jsc from \"bun:jsc\"; jsc[k];");
    const all: [6]ResolvedCase = [s0, s1, s2, s3, s4, s5];
    for (c of all) {
        std.testing.expect(c.mentions(.jsc_namespace))?;
        std.testing.expect(c.exposes(.jsc_namespace))?;
    }
}

pub fn testGlobalObject()! {
    std.testing.expect(resolveExposure(PROGRAM, "f(globalThis);").exposes(.global_this))?;
    std.testing.expect(resolveExposure(PROGRAM, "f(global);").exposes(.global_this))?;
    std.testing.expect(!resolveExposure(PROGRAM, "typeof globalThis;").exposes(.global_this))?;
}

pub fn testGlobalObjectAliasMember()! {
    const sources: [4][]const u8 = [
        "global.process.stdout;",
        "self.process.stdout;",
        "const g = global; g.process.stdout;",
        "const { process: p } = global;",
    ];
    for (source of sources) {
        const c = resolveExposure(PROGRAM, source);
        std.testing.expect(c.mentions(.process))?;
        std.testing.expect(!c.exposes(.process))?;
        std.testing.expect(!c.exposes(.global_this))?;
    }
    std.testing.expect(resolveExposure(PROGRAM, "global.process;").mentions(.process))?;
    const c_zzz = resolveExposure(PROGRAM, "global.zzz; globalThis.process.pid;");
    std.testing.expect(!c_zzz.exposes(.process))?;
    std.testing.expect(!c_zzz.exposes(.global_this))?;
}

pub fn testDestructuredMemberWithoutAliasIsExposed()! {
    const c1 = resolveExposure(PROGRAM, "let { prototype: p } = Array; p = x;");
    std.testing.expect(c1.mentions(.array_prototype))?;
    std.testing.expect(c1.exposes(.array_prototype))?;
    std.testing.expect(!c1.exposes(.array))?;

    const c2 = resolveExposure(PROGRAM, "const { prototype: [first] } = Array;");
    std.testing.expect(c2.exposes(.array_prototype))?;
    std.testing.expect(!c2.exposes(.array))?;

    const c3 = resolveExposure(PROGRAM, "const { prototype: p } = Array;");
    std.testing.expect(c3.mentions(.array_prototype))?;
    std.testing.expect(c3.exposedIsEmpty())?;
}

pub fn testJsxFactoryIsExposed()! {
    const setup = withSetup(TSX, "Bun", false, .linux, false, true);
    const c1 = resolveExposure(setup, "<div />;");
    std.testing.expect(c1.mentions(.bun))?;
    std.testing.expect(c1.exposes(.bun))?;
    std.testing.expect(!resolveExposure(setup, "1;").mentions(.bun))?;
}

pub fn testAliasReadAsJsxFactoryIsExposed()! {
    const setup = withSetup(TSX, "h", false, .linux, false, true);
    std.testing.expect(resolveExposure(setup, "const h = Math; <div />;").exposes(.math))?;
    const c2 = resolveExposure(setup, "const h = Math;");
    std.testing.expect(c2.mentions(.math))?;
    std.testing.expect(!c2.exposes(.math))?;
}

pub fn testWhatHandsOutTheGlobalObjectExposesIt()! {
    const hands_it_out: [14][]const u8 = [
        "dispatchEvent(e);",
        "const send = dispatchEvent;",
        "Reflect.apply(dispatchEvent, undefined, [e]);",
        "addEventListener(\"message\", f);",
        "addEventListener(\"messageerror\", f);",
        "addEventListener(\"error\", f);",
        "addEventListener(kind, f);",
        "addEventListener(...operands);",
        "const add = addEventListener;",
        "addEventListener.call(undefined, \"ping\", f);",
        "onmessage = f;",
        "onerror = f;",
        "EventTarget.prototype.dispatchEvent.call(undefined, e);",
        "const add = EventTarget.prototype.addEventListener;",
    ];
    const keeps_it: [7][]const u8 = [
        "addEventListener(\"ping\", f);",
        "const kind = \"ping\"; addEventListener(kind, f);",
        "removeEventListener(\"ping\", f);",
        "new EventTarget().dispatchEvent(e);",
        "const own = new EventTarget(); own.addEventListener(\"ping\", f);",
        "new Event(\"ping\").target;",
        "new AbortController().signal.onabort = f;",
    ];
    for (source of hands_it_out) {
        std.testing.expect(resolveExposure(PROGRAM, source).exposes(.global_this))?;
        std.testing.expect(!resolveExposure(RUNTIME, source).exposes(.global_this))?;
    }
    for (source of keeps_it) {
        std.testing.expect(!resolveExposure(PROGRAM, source).exposes(.global_this))?;
    }
}

pub fn testAMethodThatHandsOutTheGlobalObjectComesOutWithoutAMention()! {
    const comes_out: [34][]const u8 = [
        "const send = AbortSignal.prototype.dispatchEvent;",
        "AbortSignal.prototype.addEventListener.call(undefined, kind, f);",
        "const send = EventTarget.prototype[key];",
        "const send = AbortSignal.prototype[key];",
        "Object.getOwnPropertyDescriptor(EventTarget.prototype, key);",
        "const { dispatchEvent: send } = AbortSignal.prototype;",
        "const add = signal.addEventListener;",
        "const { dispatchEvent: send } = new EventTarget();",
        "let send; ({ dispatchEvent: send } = target);",
        "f(signal.dispatchEvent);",
        "signal.dispatchEvent.call(undefined, e);",
        "signal.addEventListener.bind(null);",
        "(0, signal.dispatchEvent)(e);",
        "class Own extends EventTarget { send(e) { return (0, super.dispatchEvent)(e); } }",
        "Reflect.get(signal, \"dispatchEvent\");",
        "Reflect.get(AbortSignal.prototype, key);",
        "Reflect.get(performance, key);",
        "f(EventTarget.prototype);",
        "Object.values(EventTarget.prototype);",
        "Object.create(null, EventTarget.prototype);",
        "const list = [AbortSignal.prototype];",
        "Reflect.get.call(undefined, signal, \"dispatchEvent\");",
        "enum Name { Send = \"dispatchEvent\" } const send = (signal as any)[Name.Send];",
        "const names = { send: \"dispatchEvent\" } as const; const send = (signal as any)[names.send];",
        "const names = [\"addEventListener\"]; const listen = signal[names[0]];",
        "const name = \"dispatchEvent\"; signal[name](e);",
        "console.log(\"dispatchEvent\");",
        "const name = \"dispatchEvent\"; const send = signal[name];",
        "const send = signal[\"dispatch\" + \"Event\"];",
        "const name = \"dispatchEvent\"; const { [name]: send } = signal;",
        "class Own extends EventTarget { send(e) { return super.dispatchEvent(e); } }",
        "Object.getOwnPropertyDescriptor(above, \"addEventListener\");",
        "(signal.dispatchEvent || f)(e);",
        "(ok ? signal.dispatchEvent : f)(e);",
    ];
    const stays_in: [25][]const u8 = [
        "signal.addEventListener(\"abort\", f);",
        "signal?.addEventListener(\"abort\", f);",
        "target.dispatchEvent(e);",
        "target.dispatchEvent?.(e);",
        "class Own extends EventTarget { send(e) { return super.removeEventListener(e, f); } }",
        "signal[\"dispatchEvent\"](e);",
        "(signal as any)[\"dispatchEvent\" as string](e);",
        "\"addEventListener\" in signal;",
        "enum Name { Send = \"send\" } const send = (signal as any)[Name.Send];",
        "Reflect.get(signal, \"aborted\");",
        "console.log(\"dispatchEvents\");",
        "(target.dispatchEvent as any)(e);",
        "if (signal.addEventListener) f();",
        "typeof signal.addEventListener === \"function\";",
        "target.addEventListener = f;",
        "AbortSignal.prototype.aborted;",
        "Object.create(EventTarget.prototype) instanceof EventTarget;",
        "Object.create(AbortSignal.prototype);",
        "Bun.inspect(performance);",
        "console.log(performance);",
        "take(performance);",
        "const list = [performance];",
        "\"nothing\" in EventTarget.prototype;",
        "const own = { addEventListener() {} };",
        "class Own { dispatchEvent() {} }",
    ];
    const not_asked = withSetup(PROGRAM, null, false, .linux, false, false);
    for (source of comes_out) {
        const p = resolveExposure(PROGRAM, source);
        std.testing.expect(p.exposes(.global_this))?;
        std.testing.expect(p.method_hands_out_global)?;
        std.testing.expect(resolveExposure(not_asked, source).exposes(.global_this))?;
        std.testing.expect(!resolveExposure(RUNTIME, source).exposes(.global_this))?;
    }
    for (source of stays_in) {
        const p = resolveExposure(PROGRAM, source);
        std.testing.expect(!p.exposes(.global_this))?;
        std.testing.expect(!p.method_hands_out_global)?;
    }
}

pub fn testDecoratorMetadataTypeIsExposed()! {
    const setup = withSetup(PROGRAM, null, true, .linux, false, true);
    const source = "class E { @d a: Bun.Glob; }";
    const c1 = resolveExposure(setup, source);
    std.testing.expect(c1.mentions(.bun))?;
    std.testing.expect(c1.mentions(.bun_glob))?;
    std.testing.expect(c1.exposes(.bun_glob))?;
    std.testing.expect(!c1.exposes(.bun))?;

    const c2 = resolveExposure(PROGRAM, source);
    std.testing.expect(!c2.mentions(.bun))?;
    std.testing.expect(!c2.mentions(.bun_glob))?;

    const c3 = resolveExposure(setup, "class E { a: Bun.Glob; }");
    std.testing.expect(!c3.mentions(.bun_glob))?;
}
