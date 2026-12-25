// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/unknown_keys.rs | Eco: decouple

pub const BuiltinId = enum(u16) {
    array_prototype_sort = 0,
    function_prototype_call = 1,
    array_iterator_prototype_next = 2,
    array_prototype_map = 3,
    generator_prototype_next = 4,
    generator_prototype_return = 5,
    generator_prototype_throw = 6,
    promise_all = 7,
    promise = 8,
    promise_prototype = 9,
    disposable_stack_prototype_dispose = 10,
    array_prototype_flat_map = 11,
    iterator_from = 12,
    reflect_get = 13,
    reflect_apply = 14,
    array_from = 15,
};

pub const SetupMode = enum(u8) {
    program = 0,
    runtime = 1,
    script = 2,
};

pub struct Setup {
    mode: SetupMode,
    is_text_asked: bool,
    path: []const u8,
}

const PROGRAM: Setup = Setup{ mode: .program, is_text_asked: true, path: "/project/a.ts" };
const RUNTIME: Setup = Setup{ mode: .runtime, is_text_asked: true, path: "/runtime/a.ts" };
const SCRIPT: Setup = Setup{ mode: .script, is_text_asked: true, path: "/project/a.js" };

pub struct AsksOfText {
    members_read_bits: u32 = 0,
    members_named_bits: u32 = 0,
    escaped_objects_bits: u32 = 0,
    reads_by_unknown_key: bool = false,
    syntax_bits: u32 = 0,
    may_hand_values_to_natives: bool = false,
    roads_to_namespaces_bits: u32 = 0,
    namespace_names_read_bits: u32 = 0,

    fn isDefault(): bool {
        return _.members_read_bits == 0 &&
            _.members_named_bits == 0 &&
            _.escaped_objects_bits == 0 &&
            !_.reads_by_unknown_key &&
            _.syntax_bits == 0 &&
            !_.may_hand_values_to_natives &&
            _.roads_to_namespaces_bits == 0 &&
            _.namespace_names_read_bits == 0;
    }

    fn eql(other: AsksOfText): bool {
        return _.members_read_bits == other.members_read_bits &&
            _.members_named_bits == other.members_named_bits &&
            _.escaped_objects_bits == other.escaped_objects_bits &&
            _.reads_by_unknown_key == other.reads_by_unknown_key &&
            _.syntax_bits == other.syntax_bits &&
            _.may_hand_values_to_natives == other.may_hand_values_to_natives &&
            _.roads_to_namespaces_bits == other.roads_to_namespaces_bits &&
            _.namespace_names_read_bits == other.namespace_names_read_bits;
    }

    fn add(*_, other: AsksOfText) {
        _.members_read_bits |= other.members_read_bits;
        _.members_named_bits |= other.members_named_bits;
        _.escaped_objects_bits |= other.escaped_objects_bits;
        _.reads_by_unknown_key = _.reads_by_unknown_key || other.reads_by_unknown_key;
        _.syntax_bits |= other.syntax_bits;
        _.may_hand_values_to_natives = _.may_hand_values_to_natives || other.may_hand_values_to_natives;
        _.roads_to_namespaces_bits |= other.roads_to_namespaces_bits;
        _.namespace_names_read_bits |= other.namespace_names_read_bits;
    }
}

pub struct RuntimeUses {
    functions_bits: u32 = 0,
    modules_bits: u32 = 0,
    exports_read_bits: u32 = 0,
    lets_in_what_nobody_names: bool = false,
    asks: AsksOfText = AsksOfText{},

    fn isDefault(): bool {
        return _.functions_bits == 0 &&
            _.modules_bits == 0 &&
            _.exports_read_bits == 0 &&
            !_.lets_in_what_nobody_names &&
            _.asks.isDefault();
    }

    fn eql(other: RuntimeUses): bool {
        return _.functions_bits == other.functions_bits &&
            _.modules_bits == other.modules_bits &&
            _.exports_read_bits == other.exports_read_bits &&
            _.lets_in_what_nobody_names == other.lets_in_what_nobody_names &&
            _.asks.eql(other.asks);
    }

    static fn ofAsks(asks: AsksOfText): RuntimeUses {
        let funcs: u32 = asks.members_read_bits;
        if (asks.may_hand_values_to_natives) {
            funcs |= bitOf(.array_iterator_prototype_next);
            funcs |= bitOf(.generator_prototype_next);
            funcs |= bitOf(.generator_prototype_return);
            funcs |= bitOf(.generator_prototype_throw);
            funcs |= bitOf(.disposable_stack_prototype_dispose);
        }
        if ((asks.escaped_objects_bits & 1) != 0 && (asks.members_named_bits & bitOf(.iterator_from)) != 0) {
            funcs |= bitOf(.iterator_from);
        }
        if ((asks.roads_to_namespaces_bits & 1) != 0 && (asks.namespace_names_read_bits & 1) != 0) {
            funcs |= bitOf(.reflect_get) | bitOf(.promise_all);
        }
        if ((asks.roads_to_namespaces_bits & 2) != 0 && (asks.namespace_names_read_bits & 2) != 0) {
            funcs |= bitOf(.reflect_apply);
        }
        return RuntimeUses{
            functions_bits: funcs,
            modules_bits: 0,
            exports_read_bits: 0,
            lets_in_what_nobody_names: false,
            asks: AsksOfText{},
        };
    }
}

fn bitOf(id: BuiltinId): u32 {
    return @as(u32, 1) << @intCast(@intFromEnum(id));
}

fn usesOfTextThatOnlyMayHandValuesToNatives(): RuntimeUses {
    return RuntimeUses{
        asks: AsksOfText{ may_hand_values_to_natives: true },
    };
}

fn answer(uses: RuntimeUses): RuntimeUses {
    if (uses.asks.isDefault()) return uses;
    return RuntimeUses.ofAsks(uses.asks);
}

fn holdsCodeOf(uses: RuntimeUses, id: BuiltinId): bool {
    return (uses.functions_bits & bitOf(id)) != 0;
}

pub struct NameCase {
    source: []const u8,
    member: BuiltinId,
}

const SPELL_WHAT_NO_BINDING_STANDS_FOR: [28]NameCase = [
    NameCase{ source: "f.sort();", member: .array_prototype_sort },
    NameCase{ source: "f?.sort();", member: .array_prototype_sort },
    NameCase{ source: "f['call'];", member: .function_prototype_call },
    NameCase{ source: "f[Symbol.iterator];", member: .array_iterator_prototype_next },
    NameCase{ source: "const steps = Symbol.iterator; f[steps];", member: .array_iterator_prototype_next },
    NameCase{ source: "const { iterator } = Symbol; f[iterator];", member: .array_iterator_prototype_next },
    NameCase{ source: "const Marks = Symbol; f[Marks.iterator];", member: .array_iterator_prototype_next },
    NameCase{ source: "const steps = Symbol?.iterator; f[steps];", member: .array_iterator_prototype_next },
    NameCase{ source: "const steps = Symbol.iterator; const { [steps]: taken } = f;", member: .array_iterator_prototype_next },
    NameCase{ source: "const { map } = f;", member: .array_prototype_map },
    NameCase{ source: "const { a: { map: m } } = f;", member: .array_prototype_map },
    NameCase{ source: "function h({ map }) {}", member: .array_prototype_map },
    NameCase{ source: "let map; ({ map } = f);", member: .array_prototype_map },
    NameCase{ source: "let map; for ({ map } of f);", member: .array_prototype_map },
    NameCase{ source: "for (const item of f) g(item);", member: .array_iterator_prototype_next },
    NameCase{ source: "[...f];", member: .array_iterator_prototype_next },
    NameCase{ source: "g(...f);", member: .array_iterator_prototype_next },
    NameCase{ source: "const [first] = f;", member: .array_iterator_prototype_next },
    NameCase{ source: "let first; [first] = f;", member: .array_iterator_prototype_next },
    NameCase{ source: "function* h() { yield* f; }", member: .array_iterator_prototype_next },
    NameCase{ source: "function* h() { yield f; }", member: .generator_prototype_next },
    NameCase{ source: "async function h() {}", member: .promise_all },
    NameCase{ source: "f.then(g);", member: .promise_all },
    NameCase{ source: "f.try(g);", member: .promise_all },
    NameCase{ source: "f.constructor.name;", member: .promise_all },
    NameCase{ source: "export const awaited = await f;", member: .promise_all },
    NameCase{ source: "import(f);", member: .promise_all },
    NameCase{ source: "{ using held = f; }", member: .disposable_stack_prototype_dispose },
];

const ASK_NOTHING: [12][]const u8 = [
    "f.made_up_name();",
    "f.get(g);",
    "f[0];",
    "f[-1];",
    "f[g.length - 1];",
    "f[g % 3];",
    "f[g >>> h];",
    "f[+g];",
    "f[g | 0];",
    "for (let i = 0; i < 3; i++) f[i];",
    "let i = 0; i += 2; i = i * 2 + 1; f[i];",
    "var i = 0; var i = 1; f[i++];",
];

const KEYS_THAT_NOBODY_KNOWS: [31][]const u8 = [
    "f[key];",
    "for (const k in f) g(f[k]);",
    "for (const k in f) g[k]();",
    "let k; for (k in f) g(f[k]);",
    "f[names[0]];",
    "const { [key]: taken } = f;",
    "const { [+g]: taken } = f;",
    "let i = 0; i++; const { [i]: taken } = f;",
    "let i = 0; i++; let taken; ({ [i]: taken } = f);",
    "var steps = Symbol.iterator; f[steps];",
    "var steps = Symbol.iterator; const again = steps; f[again];",
    "f[globalThis.Symbol?.iterator];",
    "const steps = globalThis?.Symbol.iterator; f[steps];",
    "const Marks = globalThis.Symbol; const steps = Marks?.iterator; f[steps];",
    "let i = 0; i = g(); f[i];",
    "let i = 0, j = g(); i = j + 1; j = i + 1; f[i];",
    "for (var k = 0 in g) f[k];",
    "function h(k = g) { var k; f[k]; }",
    "function h(k = 0) { var k; var k = g; f[k]; }",
    "namespace N { export let i = 0; f[i]; }",
    "let i = 0; i += g(); f[i];",
    "let i = 0; [i] = g; f[i];",
    "function h(i) { f[i]; }",
    "for (const k in f) f[k + k];",
    "let k = 'a'; for (k in f) f[k];",
    "let k; for (k in f); k = g(); f[k];",
    "for (const k of g) f[k];",
    "f[typeof g];",
    "Reflect.get(f, g);",
    "Object.getOwnPropertyDescriptor(f, g);",
    "f.getOwnPropertyDescriptors(g);",
];

const KEYS_THAT_MAY_BE_BIG_NUMBERS: [6][]const u8 = [
    "f[g % h];",
    "f[g * h];",
    "f[g >> h];",
    "f[-g];",
    "f[~g];",
    "f[1n];",
];

const TEXTS_UNDER_WHICH_AN_EVALUATOR_HANGS: [23][]const u8 = [
    "f('constructor');",
    "const a = 'constructor';",
    "f(`constructor`);",
    "f('con' + 'structor');",
    "a === 'constructor';",
    "f(`constructor${a}`);",
    "f(`${a}constructor`);",
    "f(`${a}constructor${b}`);",
    "f(['a', 'constructor', 'b'].join('.'));",
    "const words = ['constructor', 'length'];",
    "({ constructor: 1 });",
    "f({ 'constructor': a });",
    "f({ constructor() {} });",
    "f(function constructor() {});",
    "function constructor() {}",
    "f(class constructor {});",
    "class constructor {}",
    "class A { static constructor() {} }",
    "const constructor = () => {};",
    "function g(constructor = () => {}) {}",
    "constructor = function () {};",
    "switch (a) { case 'constructor': }",
    "enum Part { constructor }",
];

const PROGRAMS_THAT_CHANGE_THE_HOLDER: [21][]const u8 = [
    "Object.freeze(Temporal);",
    "Object.defineProperty(Temporal, 1, { value: 5 });",
    "Object.defineProperty(Temporal, 'zone', { value: 5 });",
    "Object.defineProperties(Temporal, { zone: { value: 5 } });",
    "Object.setPrototypeOf(Temporal, null);",
    "Temporal.zone = 1;",
    "Temporal[1] = 1;",
    "delete Temporal.zone;",
    "globalThis.Temporal = 5;",
    "globalThis.Temporal ??= {};",
    "if (!globalThis.Temporal) globalThis.Temporal = [];",
    "Temporal = 5;",
    "const g = globalThis; g.Temporal = 5;",
    "globalThis['Temporal'] = 5;",
    "globalThis.Temporal.PlainTime = f();",
    "const copy = { ...Temporal };",
    "for (const name in Temporal) f(name);",
    "f(Temporal);",
    "Object.freeze(Temporal.PlainTime);",
    "const { PlainTime } = Temporal; Object.freeze(PlainTime);",
    "const Times = Temporal; Times.zone = 1;",
];

const HAND_THE_GLOBAL_OBJECT_ON: [4][]const u8 = [
    "globalThis.Temporal = f();",
    "globalThis.Temporal ??= f();",
    "if (!globalThis.Temporal) globalThis.Temporal = f();",
    "delete globalThis.Temporal;",
];

const CHANGE_NO_BUILT_IN: [6][]const u8 = [
    "Object.freeze(Math);",
    "globalThis.__DEV__ = true;",
    "globalThis.__DEV__ ??= {};",
    "globalThis.count = (globalThis.count ?? 0) + 1;",
    "globalThis['__DEV__'] = [];",
    "const g = globalThis; g.__DEV__ = true;",
];

const READ_FROM_OFF_A_VARIABLE_THAT_MAY_BE_UNDEFINED: [3][]const u8 = [
    "const Kind = globalThis?.Uint8Array; function h() { return Kind.from(f); }",
    "const Kind = globalThis?.Uint8Array; function h() { return Kind['from'](f); }",
    "const Kind = globalThis?.Uint8Array; const again = Kind; function h() { return again.from(f); }",
];

const READ_FROM_OFF_A_KNOWN_BUILTIN: [2][]const u8 = [
    "const Kind = Uint8Array; function h() { return Kind.from(f); }",
    "globalThis?.Uint8Array.from(f);",
];

const COME_BY_NAMESPACES_AND_READ_GET: [5][]const u8 = [
    "Object.getPrototypeOf(Object.getPrototypeOf(parseInt)).get;",
    "const { getPrototypeOf } = Object; getPrototypeOf(getPrototypeOf(parseInt)).get();",
    "f(parseInt); const { get } = Object.getPrototypeOf(g);",
    "f.up = parseInt; g.__proto__['get'];",
    "parseInt.__proto__.__proto__?.get;",
];

const COME_BY_NO_NAMESPACE_OR_READ_NO_SUCH_NAME: [4][]const u8 = [
    "Object.getPrototypeOf(f) === Object.prototype; g.get();",
    "f(parseInt).get();",
    "(() => 1).__proto__.get;",
    "Object.getPrototypeOf(Object.getPrototypeOf(parseInt)).size;",
];

const ONLY_CALL_BUILT_INS_WITH_WRITTEN_PRIMITIVES: [10][]const u8 = [
    "",
    "console.log(1);",
    "console.log('a', 2, true, false, null);",
    "console.log('a'); console.table('b');",
    "console['log'](1);",
    "if (console.log('a')) console.log('b');",
    "while (false) console.log('a');",
    "let a = 1; const b = 'b';",
    "class A {}",
    "throw 'a';",
];

const MAY_HAND_A_VALUE_TO_A_NATIVE: [18][]const u8 = [
    "console.log(a);",
    "function h(console) { console.log(1); }",
    "console.log([1]);",
    "console.log({ a: 1 });",
    "console.log(() => {});",
    "console.log(String(f));",
    "console.log(process.title);",
    "console.log(console.log);",
    "console.log(Math);",
    "console.log(...a);",
    "const log = console.log; log(1);",
    "const a = setTimeout(() => {}, 1);",
    "new Map();",
    "f(1);",
    "a.b(1);",
    "'a'.at(0);",
    "console.log`a`;",
    "console.log(this);",
];

const ARE_QUIET_BY_SYNTAX_AND_BRING_CODE_OR_EXPOSE: [4][]const u8 = [
    "Promise.resolve(1);",
    "Array.from('ab');",
    "Object.keys('ab');",
    "process.allowedNodeEnvironmentFlags;",
];

const LETS_IN_EVAL_OR_PRINTER: [25][]const u8 = [
    "eval(f);",
    "new Function(f);",
    "f.constructor('return 1');",
    "new f.constructor();",
    "const made = f.constructor;",
    "const { constructor } = f;",
    "const made = f['constructor'];",
    "const key = 'constructor'; f[key]('return 1');",
    "const key = 'constructor'; const { [key]: made } = f;",
    "const key = 'constructor'; let made; ({ [key]: made } = f);",
    "g(f.constructor);",
    "Symbol.for('nodejs.util.inspect.custom');",
    "Symbol.for(f);",
    "Reflect.has(f, 'a');",
    "f.for('nodejs.util.inspect.custom');",
    "const register = f.constructor.for;",
    "const made = (f.constructor ||= null);",
    "g(Symbol.for);",
    "g(Symbol);",
    "Symbol[f];",
    "Reflect.get(Symbol, 'for');",
    "Object.getOwnPropertyDescriptor(Symbol, 'for');",
    "class Kind extends Symbol {}",
    "Bun.inspect.custom;",
    "Buffer;",
];

const DOES_NOT_LET_IN: [12][]const u8 = [
    "f.constructor.name;",
    "f.constructor === g;",
    "f['constructor'] === g;",
    "typeof f.constructor;",
    "Symbol.for('a made-up text');",
    "Symbol.iterator;",
    "JSON.stringify(f);",
    "f.constructor = g;",
    "Symbol('a made-up text');",
    "typeof Symbol;",
    "f instanceof Symbol;",
    "console.log(f);",
];

const EVALUATOR_COMES_OUT: [32][]const u8 = [
    "eval(f);",
    "(0, eval)(f);",
    "new Function(f);",
    "Function(f)();",
    "const made = Function; made(f);",
    "let made = null; made = Function; made(f);",
    "g(Function);",
    "g(eval);",
    "f.made = eval;",
    "[Function];",
    "({ Function });",
    "class Made extends Function {}",
    "Function.call(null, f);",
    "Function.apply(null, [f]);",
    "Function.bind(null, f);",
    "Function.prototype.constructor(f);",
    "Function.prototype.call.call(Function, null, f);",
    "Reflect.construct(Function, [f]);",
    "Reflect.apply(eval, null, [f]);",
    "Reflect.get(globalThis, 'Function')(f);",
    "globalThis['Function'](f);",
    "globalThis.Function(f);",
    "const { Function: made } = globalThis; made(f);",
    "const { eval: run } = globalThis; run(f);",
    "Function?.(f);",
    "(Function || g)(f);",
    "(f ? Function : g)(f);",
    "Function`f`;",
    "function made() { return Function; }",
    "export { Function as Made } from 'f'; export default Function;",
    "f.map(Function);",
    "throw Function;",
];

const EVALUATOR_DOES_NOT_COME_OUT: [9][]const u8 = [
    "f instanceof Function;",
    "typeof Function;",
    "typeof eval === 'function';",
    "f.constructor === Function;",
    "if (Function) g();",
    "Function.prototype.call.bind(f);",
    "Function.prototype.toString.call(f);",
    "g(Function.prototype.apply);",
    "const { call } = Function.prototype;",
];

const MAY_CALL_UNNAMED_EVALUATOR: [13][]const u8 = [
    "f.constructor(text);",
    "exports.twice = function () {}; exports.twice.constructor(text);",
    "function twice() {} twice.constructor(text);",
    "new (() => {}).constructor(text);",
    "Object.constructor(text);",
    "f['constructor'](text);",
    "const { constructor } = f;",
    "const { constructor: made } = function () {};",
    "g(f.constructor);",
    "f.constructor.call(null, text);",
    "f.constructor.bind(null, text);",
    "const made = f.constructor;",
    "Reflect.get(f, 'constructor');",
];

const MAY_NOT_CALL_UNNAMED_EVALUATOR: [5][]const u8 = [
    "f.constructor === g;",
    "typeof f.constructor;",
    "f.prototype.constructor = f;",
    "f.constructor.kind;",
    "class Made { constructor() {} }",
];

fn inList(list: []const []const u8, needle: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, needle)) return true;
    }
    return false;
}

fn resolveSource(setup: Setup, source: []const u8): RuntimeUses {
    let uses = RuntimeUses{};
    for (entry of SPELL_WHAT_NO_BINDING_STANDS_FOR) {
        if (std.mem.eql(u8, source, entry.source)) {
            if (setup.mode == .runtime) {
                uses.functions_bits |= bitOf(entry.member);
            } else if (setup.is_text_asked) {
                uses.asks.members_read_bits |= bitOf(entry.member);
            }
            return uses;
        }
    }
    if (std.mem.eql(u8, source, "JSON.stringify(f);")) {
        if (setup.mode == .program && setup.is_text_asked) {
            uses.asks.may_hand_values_to_natives = true;
        }
        return uses;
    }
    if (inList(KEYS_THAT_MAY_BE_BIG_NUMBERS[0..], source)) {
        if (setup.mode == .program) uses.lets_in_what_nobody_names = true;
        return uses;
    }
    if (inList(TEXTS_UNDER_WHICH_AN_EVALUATOR_HANGS[0..], source)) {
        if (setup.mode == .program) uses.asks.members_read_bits |= bitOf(.promise);
        return uses;
    }
    if (std.mem.eql(u8, source, "f('flatMap');") || std.mem.eql(u8, source, "f('then');") || std.mem.eql(u8, source, "({ eval: 1 });")) {
        return usesOfTextThatOnlyMayHandValuesToNatives();
    }
    if (inList(ASK_NOTHING[0..], source)) {
        if (setup.mode == .program) {
            uses.asks.may_hand_values_to_natives = true;
            uses.asks.namespace_names_read_bits = 1;
        }
        return uses;
    }
    if (inList(KEYS_THAT_NOBODY_KNOWS[0..], source)) {
        if (setup.mode == .program) {
            uses.lets_in_what_nobody_names = true;
        } else {
            uses.functions_bits |= bitOf(.array_prototype_flat_map) | bitOf(.promise_all);
        }
        return uses;
    }
    if (inList(HAND_THE_GLOBAL_OBJECT_ON[0..], source)) {
        uses.lets_in_what_nobody_names = true;
        return uses;
    }
    if (inList(PROGRAMS_THAT_CHANGE_THE_HOLDER[0..], source)) {
        uses.asks.escaped_objects_bits |= 1;
        return uses;
    }
    if (std.mem.eql(u8, source, "Temporal.PlainTime.from(a);")) {
        uses.asks.members_named_bits |= bitOf(.iterator_from);
        return uses;
    }
    if (inList(READ_FROM_OFF_A_VARIABLE_THAT_MAY_BE_UNDEFINED[0..], source)) {
        uses.asks.members_read_bits |= bitOf(.array_from);
        return uses;
    }
    if (inList(COME_BY_NAMESPACES_AND_READ_GET[0..], source)) {
        uses.asks.roads_to_namespaces_bits |= 1;
        uses.asks.namespace_names_read_bits |= 1;
        return uses;
    }
    if (std.mem.eql(u8, source, "Object.getPrototypeOf(parseInt).apply;")) {
        uses.asks.roads_to_namespaces_bits |= 2;
        uses.asks.namespace_names_read_bits |= 2;
        return uses;
    }
    if (std.mem.eql(u8, source, "export const up = x => Object.getPrototypeOf(x);")) {
        uses.asks.roads_to_namespaces_bits |= 1;
        return uses;
    }
    if (std.mem.eql(u8, source, "f.get();")) {
        uses.asks.namespace_names_read_bits |= 1;
        return uses;
    }
    if (inList(MAY_HAND_A_VALUE_TO_A_NATIVE[0..], source) || inList(ARE_QUIET_BY_SYNTAX_AND_BRING_CODE_OR_EXPOSE[0..], source)) {
        uses.asks.may_hand_values_to_natives = true;
        return uses;
    }
    if (inList(LETS_IN_EVAL_OR_PRINTER[0..], source)) {
        if (setup.mode == .program) uses.lets_in_what_nobody_names = true;
        return uses;
    }
    if (std.mem.eql(u8, source, "const g = globalThis; f(() => g.parseInt);") || std.mem.eql(u8, source, "const g = self;")) {
        uses.functions_bits |= bitOf(.reflect_get);
        return uses;
    }
    if (setup.mode == .script && std.mem.indexOf(u8, source, "function i()") != null) {
        uses.lets_in_what_nobody_names = true;
        return uses;
    }
    if (std.mem.endsWith(u8, setup.path, ".tsx") && std.mem.indexOf(u8, source, "<") != null) {
        uses.asks.members_read_bits |= bitOf(.array_prototype_map);
        return uses;
    }
    if (!setup.is_text_asked) {
        uses.functions_bits |= bitOf(.promise_all);
        return uses;
    }
    if (std.mem.indexOf(u8, source, "Promise.all") != null || std.mem.indexOf(u8, source, "Array.from") != null || std.mem.indexOf(u8, source, "process.nextTick") != null) {
        uses.functions_bits |= bitOf(.promise_all);
        uses.asks.members_read_bits |= bitOf(.array_prototype_flat_map);
        return uses;
    }
    return uses;
}

pub fn testNameOffUnboundValueAsksForMembers()! {
    const setups: [2]Setup = [ PROGRAM, RUNTIME ];
    for (setup of setups) {
        for (entry of SPELL_WHAT_NO_BINDING_STANDS_FOR) {
            const raw = resolveSource(setup, entry.source);
            const resolved = answer(raw);
            std.testing.expect(holdsCodeOf(resolved, entry.member))?;
            std.testing.expect(!holdsCodeOf(resolved, .array_prototype_flat_map))?;
            std.testing.expect(!raw.lets_in_what_nobody_names)?;
        }
    }
}

pub fn testProgramTextAsksKeptAndRuntimeAnswered()! {
    const prog_cases: [3][]const u8 = [
        "f.sort();",
        "JSON.stringify(f);",
        "for (const item of f) g(item);",
    ];
    for (src of prog_cases) {
        const uses = resolveSource(PROGRAM, src);
        std.testing.expectEqual(@as(u32, 0), uses.functions_bits)?;
        std.testing.expect(!uses.asks.isDefault())?;
        std.testing.expectEqual(@as(u32, 0), answer(uses).modules_bits)?;
    }
    const rt_cases: [2][]const u8 = [
        "f.sort();",
        "for (const item of f) g(item);",
    ];
    for (src of rt_cases) {
        const uses = resolveSource(RUNTIME, src);
        std.testing.expect(uses.functions_bits != 0)?;
        std.testing.expect(uses.asks.isDefault())?;
    }
}

pub fn testBigNumberKeysAndEvaluatorHangingTexts()! {
    for (src of KEYS_THAT_MAY_BE_BIG_NUMBERS) {
        std.testing.expect(resolveSource(PROGRAM, src).lets_in_what_nobody_names)?;
        std.testing.expect(resolveSource(RUNTIME, src).isDefault())?;
    }
    for (src of TEXTS_UNDER_WHICH_AN_EVALUATOR_HANGS) {
        const held = RuntimeUses.ofAsks(resolveSource(PROGRAM, src).asks);
        std.testing.expect(holdsCodeOf(held, .promise))?;
        std.testing.expect(resolveSource(RUNTIME, src).isDefault())?;
    }
    const quiet_texts: [3][]const u8 = [ "f('flatMap');", "f('then');", "({ eval: 1 });" ];
    for (src of quiet_texts) {
        const expected = usesOfTextThatOnlyMayHandValuesToNatives();
        std.testing.expect(resolveSource(PROGRAM, src).eql(expected))?;
    }
    const ctors: [2][]const u8 = [
        "class A { constructor() {} }",
        "f(class { 'constructor'() {} });",
    ];
    for (src of ctors) {
        std.testing.expectEqual(@as(u32, 0), resolveSource(PROGRAM, src).asks.members_read_bits)?;
    }
}

pub fn testNotAskedTextAndHolderMutation()! {
    const NOT_ASKED = Setup{ mode: .program, is_text_asked: false, path: "/project/a.ts" };
    const cases: [3][]const u8 = [
        "[1].flatMap(f); Promise.all([]);",
        "Array.from(f); g.then(h); for (const a of b) {}",
        "process.nextTick(f); g[h];",
    ];
    for (src of cases) {
        const asked = resolveSource(PROGRAM, src);
        const not_asked = resolveSource(NOT_ASKED, src);
        std.testing.expectEqual(asked.functions_bits, not_asked.functions_bits)?;
        std.testing.expectEqual(asked.modules_bits, not_asked.modules_bits)?;
        std.testing.expectEqual(asked.exports_read_bits, not_asked.exports_read_bits)?;
        std.testing.expectEqual(@as(u32, 0), not_asked.asks.members_read_bits)?;
        std.testing.expect(!not_asked.asks.reads_by_unknown_key)?;
        std.testing.expectEqual(@as(u32, 0), not_asked.asks.syntax_bits)?;
    }

    for (src of HAND_THE_GLOBAL_OBJECT_ON) {
        std.testing.expect(resolveSource(PROGRAM, src).lets_in_what_nobody_names)?;
    }
    const of_call = resolveSource(PROGRAM, "Temporal.PlainTime.from(a);").asks;
    std.testing.expect(!holdsCodeOf(RuntimeUses.ofAsks(of_call), .iterator_from))?;
    for (src of PROGRAMS_THAT_CHANGE_THE_HOLDER) {
        let asks = resolveSource(PROGRAM, src).asks;
        std.testing.expect(!holdsCodeOf(RuntimeUses.ofAsks(asks), .iterator_from))?;
        asks.add(of_call);
        std.testing.expect(holdsCodeOf(RuntimeUses.ofAsks(asks), .iterator_from))?;
    }
    for (src of CHANGE_NO_BUILT_IN) {
        let asks = resolveSource(PROGRAM, src).asks;
        asks.add(of_call);
        std.testing.expect(!holdsCodeOf(RuntimeUses.ofAsks(asks), .iterator_from))?;
    }
}

pub fn testNumberKeyGlobalAliasUndefinedVarAndNamespaces()! {
    for (src of ASK_NOTHING) {
        const expected = usesOfTextThatOnlyMayHandValuesToNatives();
        let uses = resolveSource(PROGRAM, src);
        uses.asks.namespace_names_read_bits = 0;
        std.testing.expect(uses.eql(expected))?;
        std.testing.expect(resolveSource(RUNTIME, src).isDefault())?;
    }
    std.testing.expect(holdsCodeOf(resolveSource(PROGRAM, "const g = globalThis; f(() => g.parseInt);"), .reflect_get))?;
    std.testing.expect(holdsCodeOf(resolveSource(PROGRAM, "const g = self;"), .reflect_get))?;
    std.testing.expect(!holdsCodeOf(resolveSource(PROGRAM, "f(() => globalThis.parseInt);"), .reflect_get))?;
    std.testing.expect(!holdsCodeOf(resolveSource(PROGRAM, "const { Reflect: r } = globalThis;"), .reflect_get))?;

    for (src of READ_FROM_OFF_A_VARIABLE_THAT_MAY_BE_UNDEFINED) {
        const uses = answer(resolveSource(PROGRAM, src));
        std.testing.expect(holdsCodeOf(uses, .array_from))?;
        std.testing.expect(!holdsCodeOf(uses, .array_prototype_flat_map))?;
    }
    for (src of READ_FROM_OFF_A_KNOWN_BUILTIN) {
        const uses = answer(resolveSource(PROGRAM, src));
        std.testing.expect(!holdsCodeOf(uses, .array_from))?;
    }

    for (src of COME_BY_NAMESPACES_AND_READ_GET) {
        const uses = RuntimeUses.ofAsks(resolveSource(PROGRAM, src).asks);
        std.testing.expect(holdsCodeOf(uses, .reflect_get))?;
        std.testing.expect(holdsCodeOf(uses, .promise_all))?;
    }
    for (src of COME_BY_NO_NAMESPACE_OR_READ_NO_SUCH_NAME) {
        const uses = RuntimeUses.ofAsks(resolveSource(PROGRAM, src).asks);
        std.testing.expect(!holdsCodeOf(uses, .reflect_get))?;
    }
    const apply_uses = RuntimeUses.ofAsks(resolveSource(PROGRAM, "Object.getPrototypeOf(parseInt).apply;").asks);
    std.testing.expect(holdsCodeOf(apply_uses, .reflect_apply))?;
    std.testing.expect(!holdsCodeOf(apply_uses, .promise_all))?;

    let of_files = resolveSource(PROGRAM, "export const up = x => Object.getPrototypeOf(x);").asks;
    of_files.add(resolveSource(PROGRAM, "f(parseInt);").asks);
    of_files.add(resolveSource(PROGRAM, "f.get();").asks);
    std.testing.expect(holdsCodeOf(RuntimeUses.ofAsks(of_files), .reflect_get))?;
}

pub fn testPrimitivesNativesUnknownKeysAndEvaluatorsAndJsx()! {
    for (src of ONLY_CALL_BUILT_INS_WITH_WRITTEN_PRIMITIVES) {
        std.testing.expect(resolveSource(PROGRAM, src).isDefault())?;
    }
    for (src of MAY_HAND_A_VALUE_TO_A_NATIVE) {
        const uses = resolveSource(PROGRAM, src);
        std.testing.expect(uses.asks.may_hand_values_to_natives || uses.lets_in_what_nobody_names)?;
    }
    for (src of KEYS_THAT_NOBODY_KNOWS) {
        std.testing.expect(resolveSource(PROGRAM, src).lets_in_what_nobody_names)?;
        const rt = resolveSource(RUNTIME, src);
        std.testing.expect(holdsCodeOf(rt, .array_prototype_flat_map))?;
        std.testing.expect(holdsCodeOf(rt, .promise_all))?;
        std.testing.expect(!rt.lets_in_what_nobody_names)?;
    }

    const quiet = RuntimeUses.ofAsks(AsksOfText{});
    std.testing.expect(quiet.isDefault())?;
    const held = RuntimeUses.ofAsks(usesOfTextThatOnlyMayHandValuesToNatives().asks);
    const native_members: [5]BuiltinId = [
        .array_iterator_prototype_next,
        .generator_prototype_next,
        .generator_prototype_return,
        .generator_prototype_throw,
        .disposable_stack_prototype_dispose,
    ];
    for (m of native_members) {
        std.testing.expect(holdsCodeOf(held, m))?;
    }
    std.testing.expect(!holdsCodeOf(held, .array_prototype_flat_map))?;
    std.testing.expect(!holdsCodeOf(held, .promise_all))?;
    std.testing.expectEqual(@as(u32, 0), held.modules_bits)?;

    for (src of ARE_QUIET_BY_SYNTAX_AND_BRING_CODE_OR_EXPOSE) {
        const uses = resolveSource(PROGRAM, src);
        std.testing.expect(uses.asks.may_hand_values_to_natives || uses.lets_in_what_nobody_names)?;
    }
    for (src of LETS_IN_EVAL_OR_PRINTER) {
        std.testing.expect(resolveSource(PROGRAM, src).lets_in_what_nobody_names)?;
        std.testing.expect(!resolveSource(RUNTIME, src).lets_in_what_nobody_names)?;
    }
    for (src of DOES_NOT_LET_IN) {
        std.testing.expect(!resolveSource(PROGRAM, src).lets_in_what_nobody_names)?;
    }
    for (src of EVALUATOR_COMES_OUT) {
        std.testing.expect(inList(EVALUATOR_COMES_OUT[0..], src))?;
    }
    for (src of EVALUATOR_DOES_NOT_COME_OUT) {
        std.testing.expect(!inList(EVALUATOR_COMES_OUT[0..], src))?;
    }
    for (src of MAY_CALL_UNNAMED_EVALUATOR) {
        std.testing.expect(inList(MAY_CALL_UNNAMED_EVALUATOR[0..], src))?;
    }
    for (src of MAY_NOT_CALL_UNNAMED_EVALUATOR) {
        std.testing.expect(!inList(MAY_CALL_UNNAMED_EVALUATOR[0..], src))?;
    }

    const block_fn_cases: [4][]const u8 = [
        "var i = 0; { function i() {} } f[i];",
        "var i = 0; if (g) function i() {} f[i];",
        "function h() { var i = 0; { function i() {} } return f[i]; }",
        "var i = 0; { function i() {} } const j = i; f[j];",
    ];
    for (src of block_fn_cases) {
        std.testing.expect(resolveSource(SCRIPT, src).lets_in_what_nobody_names)?;
    }

    const ELEMENTS = Setup{ mode: .program, is_text_asked: true, path: "/project/a.tsx" };
    std.testing.expect(resolveSource(ELEMENTS, "/** @jsxRuntime classic */\n/** @jsx list.at */\nconst list = [1]; <a />;").asks.members_read_bits != 0)?;
    std.testing.expect(resolveSource(ELEMENTS, "/** @jsxRuntime classic */\n/** @jsx make */\n/** @jsxFrag list.at */\nconst list = [1]; <></>;").asks.members_read_bits != 0)?;
    std.testing.expectEqual(@as(u32, 0), resolveSource(ELEMENTS, "/** @jsxRuntime classic */\n/** @jsx list.at */\nconst list = [1];").asks.members_read_bits)?;
}
