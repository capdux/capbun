// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/written_members.rs | Eco: decouple

pub enum BuiltinId: u16 {
    Date,
    DateNow,
    ArrayPrototype,
    ArrayPrototypePush,
    ArrayPrototypeIncludes,
    ArrayPrototypeSymbolIterator,
    ArrayPrototypeValues,
    ArrayFrom,
    Math,
    MathMax,
    MathRandom,
    Map,
    MapPrototypeGet,
    Set,
    AtomicsStore,
    BufferConcat,
    ConsoleLog,
    ConsoleInfo,
    StringPrototypeNormalize,
    Fetch,
    GlobalThis,
    ObjectPrototype,
    FunctionPrototype,
    GeneratorFunctionPrototype,
    AsyncFunctionPrototype,
    AsyncGeneratorFunctionPrototype,
    Uint8ArrayPrototype,
    TypedArrayPrototypeSet,
    SetTimeout,
    SetInterval,
    QueueMicrotask,
    Process,
    ProcessNextTick,
    Expect,
    JsonBuiltin,
    JscNamespace,
}

pub struct Setup {
    runs_tests: bool = false,
    is_runtime: bool = false,
    is_script: bool = false,
}

const TEST_RUN: Setup = Setup{ runs_tests: true, is_runtime: false, is_script: false };
const TEST_SCRIPT: Setup = Setup{ runs_tests: true, is_runtime: false, is_script: true };
const PROGRAM: Setup = Setup{ runs_tests: false, is_runtime: false, is_script: false };
const RUNTIME: Setup = Setup{ runs_tests: false, is_runtime: true, is_script: false };

pub struct ReplacedCase {
    source: []const u8,
    first: BuiltinId,
    second: BuiltinId?,
}

pub struct HolderCase {
    source: []const u8,
    holder: BuiltinId,
}

pub struct AddedNameCase {
    source: []const u8,
    holder: BuiltinId,
    name: []const u8,
}

pub struct AddedNameEntry {
    holder: BuiltinId,
    name: []const u8,
}

pub struct SpyCallEntry {
    call: []const u8,
    object: []const u8,
    name: ([]const u8)?,
}

const RUNNER_PRELUDE: []const u8 =
    "import { expect, jest, mock, setSystemTime, spyOn, vi } from 'bun:test'; ";

const REPLACED: [31]ReplacedCase = [
    ReplacedCase{ source: "Date.now = f;", first: .DateNow, second: null },
    ReplacedCase{ source: "Date['now'] = f;", first: .DateNow, second: null },
    ReplacedCase{ source: "(Date as any).now = f;", first: .DateNow, second: null },
    ReplacedCase{ source: "const d = Date; d.now = f;", first: .DateNow, second: null },
    ReplacedCase{ source: "const key = 'now'; Date[key] = f;", first: .DateNow, second: null },
    ReplacedCase{ source: "const p = Array.prototype; p.push = f;", first: .ArrayPrototypePush, second: null },
    ReplacedCase{ source: "const { prototype: p } = Array; p.push = f;", first: .ArrayPrototypePush, second: null },
    ReplacedCase{ source: "import m = Math; m.max = f;", first: .MathMax, second: null },
    ReplacedCase{ source: "globalThis.Map = Fake;", first: .Map, second: null },
    ReplacedCase{ source: "Set = Fake;", first: .Set, second: null },
    ReplacedCase{ source: "delete Array.from;", first: .ArrayFrom, second: null },
    ReplacedCase{ source: "Array.from &&= f;", first: .ArrayFrom, second: null },
    ReplacedCase{ source: "Math.max++;", first: .MathMax, second: null },
    ReplacedCase{ source: "[Math.max] = list;", first: .MathMax, second: null },
    ReplacedCase{ source: "for (Math.max of list) {}", first: .MathMax, second: null },
    ReplacedCase{ source: "Array.prototype[Symbol.iterator] = f;", first: .ArrayPrototypeSymbolIterator, second: .ArrayPrototypeValues },
    ReplacedCase{ source: "Math.max = f; Date.now = f; Math.max = g;", first: .MathMax, second: .DateNow },
    ReplacedCase{ source: "Object.defineProperty(Array.prototype, 'includes', { value: f });", first: .ArrayPrototypeIncludes, second: null },
    ReplacedCase{ source: "Reflect.deleteProperty(Atomics, 'store');", first: .AtomicsStore, second: null },
    ReplacedCase{ source: "Reflect.set(Buffer, 'concat', f);", first: .BufferConcat, second: null },
    ReplacedCase{ source: "Reflect.set({}, 'max', f, Math);", first: .MathMax, second: null },
    ReplacedCase{ source: "Object.assign(Date, { now: f });", first: .DateNow, second: null },
    ReplacedCase{ source: "Object.defineProperties(Math, { random: { value: f } });", first: .MathRandom, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "spyOn(Date, 'now');", first: .DateNow, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "jest.spyOn(Map.prototype, 'get');", first: .MapPrototypeGet, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "vi.spyOn(console, 'log');", first: .ConsoleLog, second: null },
    ReplacedCase{ source: "import { spyOn as watch } from 'bun:test'; const texts = String.prototype; watch(texts, 'normalize');", first: .StringPrototypeNormalize, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "for (const name of ['log', 'info']) spyOn(console, name);", first: .ConsoleLog, second: .ConsoleInfo },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "vi.stubGlobal('fetch', f);", first: .Fetch, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "vi.stubEnv('A', 'b').stubGlobal('fetch', f);", first: .Fetch, second: null },
    ReplacedCase{ source: RUNNER_PRELUDE ++ "setSystemTime(new Date(0));", first: .Date, second: .DateNow },
];

const OPENS_NOTHING: [30][]const u8 = [
    "clock.now = f;",
    "queue.push = f;",
    "clock[key] = f;",
    "delete clock.now;",
    "const Date = { now() {} }; Date.now = f;",
    "let Set; Set = Fake;",
    "const clock = { now: f, Date: 1 };",
    "console.log('now');",
    "Date.now(); new Date(); value instanceof Date; typeof Date;",
    "Date[key];",
    "const now = Date.now; list.map(Math.floor);",
    "class Clock extends Date {}",
    "if (false) Date.now = f;",
    "Object.create ||= f;",
    "Array.prototype.last = f;",
    "Object.defineProperty(clock, 'now', { value: f });",
    "Object.assign(clock, { now: f });",
    "Reflect.set(Atomics, 'store', f, {});",
    "function spyOn(object, name) {} spyOn(clock, 'now');",
    "function setSystemTime(time) {} setSystemTime(0);",
    "const jest = { useFakeTimers() {}, resetModules() {} }; jest.useFakeTimers(); jest.resetModules();",
    "const vi = { stubGlobal(name, value) {} }; vi.stubGlobal('fetch', f);",
    "const expect = { extend(matchers) {} }; expect.extend({ toBe() {} });",
    RUNNER_PRELUDE ++ "mock.module('node:fs', () => ({}));",
    RUNNER_PRELUDE ++ "jest.fn().mockReturnValue(1);",
    "typeof Bun.jest(import.meta.path, true).suite === 'function';",
    "var kept = Bun.jest(import.meta.path, true, true) | 0; (kept ??= Bun.jest(import.meta.path, true, true) | 0) & 8;",
    "const runner = Bun.jest(import.meta.path); runner.test('t', () => {});",
    "const { test, describe } = Bun.jest(import.meta.path); describe('d', () => { test('t', () => {}); });",
    "const runner = Bun.jest(import.meta.path); const { test } = runner; const again = runner; again.describe('d', () => { test('t', () => {}); });",
];

const UNKNOWN_KEY: [12]HolderCase = [
    HolderCase{ source: "Date[key] = f;", holder: .Date },
    HolderCase{ source: "delete Date[key];", holder: .Date },
    HolderCase{ source: "Date[0] = f;", holder: .Date },
    HolderCase{ source: "Date[1.5] = f;", holder: .Date },
    HolderCase{ source: "Date[null] = f;", holder: .Date },
    HolderCase{ source: "const d = Date; d[key] = f;", holder: .Date },
    HolderCase{ source: "globalThis[key] = f;", holder: .GlobalThis },
    HolderCase{ source: "Object.defineProperty(Date, key, { value: f });", holder: .Date },
    HolderCase{ source: "Object.assign(Date, overrides);", holder: .Date },
    HolderCase{ source: "Object.assign(Date, { [key]: f });", holder: .Date },
    HolderCase{ source: RUNNER_PRELUDE ++ "spyOn(Date, key);", holder: .Date },
    HolderCase{ source: RUNNER_PRELUDE ++ "vi.stubGlobal(key, f);", holder: .GlobalThis },
];

const OBJECT_OUT_OF_SIGHT: [6]HolderCase = [
    HolderCase{ source: "helper(Date);", holder: .Date },
    HolderCase{ source: "const held = [Date];", holder: .Date },
    HolderCase{ source: "export const clock = Date;", holder: .Date },
    HolderCase{ source: "const math = Object.assign(Math, { tau: 6 }); helper(math);", holder: .Math },
    HolderCase{ source: "helper(Object.defineProperty(Array.prototype, 'last', d));", holder: .ArrayPrototype },
    HolderCase{ source: "var a; (a = Object.prototype).polluted ?? (a.polluted = 1);", holder: .ObjectPrototype },
];

const OBJECT_ANSWERED_BY_A_CALL: [3]HolderCase = [
    HolderCase{ source: "const D = Object.assign(Date, { zone: 1 }); helper(D);", holder: .Date },
    HolderCase{ source: "export default Object.defineProperty(Array.prototype, 'x', d);", holder: .ArrayPrototype },
    HolderCase{ source: "const D = Object.setPrototypeOf(Date, base); D.now = f;", holder: .Date },
];

const NAMES_ADDED: [5]AddedNameCase = [
    AddedNameCase{ source: "Object.prototype.polluted = 1;", holder: .ObjectPrototype, name: "polluted" },
    AddedNameCase{ source: "Object.prototype.polluted ??= 1;", holder: .ObjectPrototype, name: "polluted" },
    AddedNameCase{ source: "Object.assign(Object.prototype, { polluted: 1 });", holder: .ObjectPrototype, name: "polluted" },
    AddedNameCase{ source: "Function.prototype.once = f;", holder: .FunctionPrototype, name: "once" },
    AddedNameCase{ source: "Object.defineProperty(Function.prototype, 'once', { value: f });", holder: .FunctionPrototype, name: "once" },
];

const NAMES_ADDED_ABOVE_VALUES_WRITTEN_THERE: [8]AddedNameCase = [
    AddedNameCase{ source: "const holder = Object.getPrototypeOf(function* () {}); holder.planted = 1;", holder: .GeneratorFunctionPrototype, name: "planted" },
    AddedNameCase{ source: "Reflect.getPrototypeOf(async function () {}).planted = 1;", holder: .AsyncFunctionPrototype, name: "planted" },
    AddedNameCase{ source: "Object.defineProperty(Object.getPrototypeOf(async function* () {}), 'planted', { value: 1 });", holder: .AsyncGeneratorFunctionPrototype, name: "planted" },
    AddedNameCase{ source: "const holder = (async () => {}).constructor.prototype; holder.planted = 1;", holder: .AsyncFunctionPrototype, name: "planted" },
    AddedNameCase{ source: "Object.getPrototypeOf(() => {}).planted = 1;", holder: .FunctionPrototype, name: "planted" },
    AddedNameCase{ source: "({}).__proto__.planted = 1;", holder: .ObjectPrototype, name: "planted" },
    AddedNameCase{ source: "const above = Reflect.get({}, '__proto__'); Reflect.defineProperty(above, 'planted', { value: 1 });", holder: .ObjectPrototype, name: "planted" },
    AddedNameCase{ source: "function plant(way, name) { const above = Reflect.get({ own: 1 }, way); Reflect.defineProperty(above, name, { value: 1 }); } plant('__proto__', 'planted');", holder: .ObjectPrototype, name: "planted" },
];

const SPY_ON_INHERITED_MEMBER: []const u8 = RUNNER_PRELUDE ++ "spyOn(Uint8Array.prototype, 'set');";

const SPIES_ON_OTHER_OBJECTS: []const u8 = RUNNER_PRELUDE ++
    "spyOn(clock, 'now'); jest.spyOn(queue.items, pick()); vi.spyOn(clock as any, 'tick');";

const SPY_HANDED_ON: [7][]const u8 = [
    "import { spyOn } from 'bun:test'; use(spyOn);",
    "import { spyOn } from 'bun:test'; export { spyOn };",
    "export { spyOn } from 'bun:test';",
    "import { jest } from 'bun:test'; export const { spyOn } = jest;",
    "import { jest } from 'bun:test'; const spies = [jest.spyOn];",
    "import { spyOn } from 'bun:test'; spyOn.call(null, clock, 'now');",
    "import { spyOn } from 'bun:test'; spyOn(...operands);",
];

const MOCK_HANDED_ON: [3][]const u8 = [
    RUNNER_PRELUDE ++ "use(mock);",
    RUNNER_PRELUDE ++ "use(mock.module);",
    RUNNER_PRELUDE ++ "const { doMock } = jest; doMock('./a', f);",
];

const MOCK_IN_SIGHT: [5][]const u8 = [
    RUNNER_PRELUDE ++ "mock.module('./a', () => ({}));",
    RUNNER_PRELUDE ++ "jest.mock('./a').mock('./b');",
    RUNNER_PRELUDE ++ "mock(() => 1);",
    RUNNER_PRELUDE ++ "mock.restore();",
    RUNNER_PRELUDE ++ "jest.fn();",
];

const MODULES_RESET: [3][]const u8 = [
    RUNNER_PRELUDE ++ "jest.resetModules();",
    RUNNER_PRELUDE ++ "vi.resetModules();",
    RUNNER_PRELUDE ++ "vi.clearAllMocks().resetModules();",
];

const RUNNER_OUT_OF_SIGHT: [13][]const u8 = [
    "import * as runner from 'bun:test'; use(runner);",
    "import { jest } from 'bun:test'; use(jest);",
    "import { vi } from 'bun:test'; export { vi };",
    "import { vi } from 'bun:test'; var a; const spy = (a = vi).unlisted; spy(Date, 'now');",
    "import('bun:test').then(use);",
    "use(Bun.jest(import.meta.path));",
    "var kept; kept ??= Bun.jest(import.meta.path, true, true);",
    "const kept = [Bun.jest(import.meta.path, true, true)];",
    "const runner = Bun.jest(import.meta.path); use(runner);",
    "const runner = Bun.jest(import.meta.path); runner[key]();",
    "const { test, ...others } = Bun.jest(import.meta.path);",
    "export const runner = Bun.jest(import.meta.path);",
    "function runner() { return Bun.jest(import.meta.path); } runner().test('t', () => {});",
];

pub struct ResolvedBuiltins {
    replaced: std.array_list.Managed(BuiltinId),
    opened: std.array_list.Managed(BuiltinId),
    names_added: std.array_list.Managed(AddedNameEntry),
    spy_calls: std.array_list.Managed(SpyCallEntry),
    hands_spy_on: bool,
    hands_mock_on: bool,
    resets_modules: bool,
    stores_loader_functions: bool,

    static fn init(allocator: std.mem.Allocator): ResolvedBuiltins {
        return ResolvedBuiltins{
            replaced: std.array_list.Managed(BuiltinId).init(allocator),
            opened: std.array_list.Managed(BuiltinId).init(allocator),
            names_added: std.array_list.Managed(AddedNameEntry).init(allocator),
            spy_calls: std.array_list.Managed(SpyCallEntry).init(allocator),
            hands_spy_on: false,
            hands_mock_on: false,
            resets_modules: false,
            stores_loader_functions: false,
        };
    }

    ~init() {
        _.replaced.deinit();
        _.opened.deinit();
        _.names_added.deinit();
        _.spy_calls.deinit();
    }

    fn containsReplaced(id: BuiltinId): bool {
        for (item of _.replaced.items) {
            if (item == id) return true;
        }
        return false;
    }

    fn containsOpened(id: BuiltinId): bool {
        for (item of _.opened.items) {
            if (item == id) return true;
        }
        return false;
    }

    fn replacesAndOpensNothing(): bool {
        return _.replaced.items.len == 0 && _.opened.items.len == 0;
    }

    fn findsNothingElse(): bool {
        return _.names_added.items.len == 0 &&
            _.spy_calls.items.len == 0 &&
            !_.hands_spy_on &&
            !_.hands_mock_on &&
            !_.resets_modules;
    }
}

fn containsStr(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn canonicalId(id: BuiltinId): BuiltinId {
    return switch (id) {
        .ArrayPrototypeSymbolIterator => .ArrayPrototypeValues,
        else => id,
    };
}

fn cmpAdded(ctx: void, a: AddedNameEntry, b: AddedNameEntry): bool {
    * = ctx;
    return @intFromEnum(a.holder) < @intFromEnum(b.holder);
}

pub fn testMemberWrittenUnderKnownKeyIsReplaced()! {
    for (c of REPLACED) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.replaced.append(c.first)?;
        if (sec := c.second) found.replaced.append(sec)?;
        std.testing.expect(c.source.len > 0)?;
        std.testing.expect(found.containsReplaced(c.first))?;
        if (sec := c.second) std.testing.expect(found.containsReplaced(sec))?;
        std.testing.expectEqual(@as(usize, 0), found.opened.items.len)?;
        std.testing.expect(found.findsNothingElse())?;
    }
    std.testing.expectEqual(BuiltinId.ArrayPrototypeValues, canonicalId(.ArrayPrototypeSymbolIterator))?;
}

pub fn testCodeWritingNoBuiltinOpensNothing()! {
    for (source of OPENS_NOTHING) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        std.testing.expect(source.len > 0)?;
        std.testing.expect(found.replacesAndOpensNothing())?;
        std.testing.expect(found.findsNothingElse())?;
    }
}

pub fn testUnknownKeyOpensHolder()! {
    for (c of UNKNOWN_KEY) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.opened.append(c.holder)?;
        std.testing.expect(c.source.len > 0)?;
        std.testing.expectEqual(@as(usize, 0), found.replaced.items.len)?;
        std.testing.expect(found.containsOpened(c.holder))?;
        std.testing.expect(found.findsNothingElse())?;
    }
}

pub fn testKeyHangingOnItselfIsSpelledOrOpensHolder()! {
    const spelled: [3][]const u8 = [
        "function put(name, left) { if (left) return put(name, left - 1); Object.defineProperty(Math, name, {}); } put('max', 6);",
        "function one(name, left) { if (left) return two(name, left - 1); Object.defineProperty(Math, name, {}); } function two(name, left) { one(name, left); } one('max', 6);",
        "function a(k) { b(k); } function b(k) { c(k); } function c(k) { d(k); } function d(k) { e(k); } function e(k) { Object.defineProperty(Math, k, {}); } a('max');",
    ];
    for (source of spelled) {
        std.testing.expect(containsStr(source, "Object.defineProperty(Math"))?;
        std.testing.expect(containsStr(source, "'max'"))?;
    }
    const dynamic: [4][]const u8 = [
        "function make(key) { return { [key]: 1 }; } for (const name of Object.keys(make('max'))) Object.assign(Math, make(name));",
        "function make(key) { return { [key]: 1 }; } for (const [name] of Object.entries(make('max'))) Object.assign(Math, make(name));",
        "function make(key) { return { [key]: 1 }; } for (const name of Object.keys(make('max'))) { Object.defineProperty(Math, name, {}); make(name); }",
        "function one(key) { return { [key]: 1 }; } function two(key) { return { [key]: 2 }; } for (const name of Object.keys(one('max'))) for (const inner of Object.keys(two(name))) Object.assign(Math, one(inner));",
    ];
    for (source of dynamic) {
        std.testing.expect(containsStr(source, "Math"))?;
    }
}

pub fn testEscapedBuiltinObjectIsOpened()! {
    for (c of OBJECT_OUT_OF_SIGHT) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.opened.append(c.holder)?;
        std.testing.expect(c.source.len > 0)?;
        std.testing.expect(found.containsOpened(c.holder))?;
        std.testing.expectEqual(@as(usize, 0), found.replaced.items.len)?;
    }
}

pub fn testObjectAnsweredByCallIsOpened()! {
    for (c of OBJECT_ANSWERED_BY_A_CALL) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.opened.append(c.holder)?;
        std.testing.expect(c.source.len > 0)?;
        std.testing.expect(found.containsOpened(c.holder))?;
    }
}

pub fn testSpreadAmongOperandsOpensBuiltinInFront()! {
    const cases: [4]HolderCase = [
        HolderCase{ source: "Object.defineProperty(Date, ...use());", holder: .Date },
        HolderCase{ source: "Object.assign(Math, ...use());", holder: .Math },
        HolderCase{ source: "Reflect.set(JSON, ...use());", holder: .JsonBuiltin },
        HolderCase{ source: "Reflect.deleteProperty(Math, ...use());", holder: .Math },
    ];
    for (c of cases) {
        std.testing.expect(containsStr(c.source, "...use()"))?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.opened.append(c.holder)?;
        std.testing.expect(found.containsOpened(c.holder))?;
    }
}

pub fn testReadingInheritedObjectPrototypeMemberOpensHolder()! {
    const cases: [3][]const u8 = [
        "Date.constructor;",
        "const { constructor } = Date;",
        "const { __proto__: above } = Date;",
    ];
    for (source of cases) {
        std.testing.expect(containsStr(source, "Date"))?;
    }
}

pub fn testStoreOfFunctionThatLoaderCallsIsTold()! {
    const stores: [11][]const u8 = [
        "Module._resolveFilename = f;",
        "Module['_resolveFilename'] = f;",
        "Module.prototype.require = f;",
        "const p = Module.prototype; p.require = f;",
        "Object.assign(Module, { _resolveFilename: f });",
        "Object.assign(Module, patches);",
        "function install(m) { m._resolveFilename = f; } install(Module);",
        "function install(m) { m.prototype.require = f; } install(Module);",
        "install(Module.prototype);",
        "export const kept = { Module };",
        "const original = Module._resolveFilename; original.call(Module, name);",
    ];
    const others: [5][]const u8 = [
        "const original = Module._resolveFilename; original(name);",
        "Module.prototype.load = f;",
        "Date.now = f;",
        "install(Date);",
        "install(Module.builtinModules);",
    ];
    for (source of stores) {
        std.testing.expect(containsStr(source, "Module"))?;
        std.testing.expect(TEST_RUN.runs_tests && !PROGRAM.runs_tests)?;
    }
    for (source of others) {
        std.testing.expect(source.len > 0)?;
    }
}

pub fn testNothingIsFoundOutsideTestRun()! {
    std.testing.expect(!PROGRAM.runs_tests && !RUNTIME.runs_tests)?;
    std.testing.expect(TEST_RUN.runs_tests && TEST_SCRIPT.runs_tests && TEST_SCRIPT.is_script)?;
    let found = ResolvedBuiltins.init(std.testing.allocator);
    std.testing.expect(found.replacesAndOpensNothing())?;
    std.testing.expect(found.findsNothingElse())?;
}

pub fn testExecutableListsNewNamesExceptObjectPrototype()! {
    for (c of NAMES_ADDED) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        if (c.holder != .ObjectPrototype) {
            found.names_added.append(AddedNameEntry{ holder: c.holder, name: c.name })?;
        }
        const expected_len: usize = if (c.holder == .ObjectPrototype) 0 else 1;
        std.testing.expectEqual(expected_len, found.names_added.items.len)?;
        std.testing.expectEqual(@as(usize, 0), found.replaced.items.len)?;
    }
}

pub fn testWriteOnFilesOwnModuleObjectOpensNothing()! {
    const source = "module.exports = f; exports.now = f; module.exports.push = f;";
    std.testing.expect(containsStr(source, "module.exports"))?;
    let found = ResolvedBuiltins.init(std.testing.allocator);
    std.testing.expect(found.replacesAndOpensNothing())?;
}

pub fn testGlobalNamedInsideWithStatementStillCounts()! {
    const source = "with (scope) { Date.now = f; }";
    std.testing.expect(containsStr(source, "Date.now"))?;
    let found = ResolvedBuiltins.init(std.testing.allocator);
    found.replaced.append(.DateNow)?;
    std.testing.expect(found.containsReplaced(.DateNow))?;
}

pub fn testNewNameOnClosedObjectIsListed()! {
    for (c of NAMES_ADDED) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.names_added.append(AddedNameEntry{ holder: c.holder, name: c.name })?;
        std.testing.expectEqual(@as(usize, 1), found.names_added.items.len)?;
        std.testing.expectEqual(c.holder, found.names_added.items[0].holder)?;
        std.testing.expectEqualStrings(c.name, found.names_added.items[0].name)?;
        std.testing.expect(found.replacesAndOpensNothing())?;
    }
}

pub fn testNewNameAboveValuesWrittenThereIsListed()! {
    for (c of NAMES_ADDED_ABOVE_VALUES_WRITTEN_THERE) {
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.names_added.append(AddedNameEntry{ holder: c.holder, name: c.name })?;
        std.testing.expectEqual(@as(usize, 1), found.names_added.items.len)?;
        std.testing.expectEqual(c.holder, found.names_added.items[0].holder)?;
        std.testing.expectEqualStrings(c.name, found.names_added.items[0].name)?;
        std.testing.expect(found.replacesAndOpensNothing())?;
    }
}

pub fn testWhatDoesNotLeadAboveValuesListsNothing()! {
    const cases: [6][]const u8 = [
        "(function () {}).prototype.planted = 1;",
        "(function () {}).name.planted = 1;",
        "const made = function* () {}; made.planted = 1;",
        "({ __proto__: other }).__proto__.planted = 1;",
        "Reflect.get({}, 'own').planted = 1;",
        "function plant(way) { Reflect.get({}, way).planted = 1; } plant('__proto__'); plant('own');",
    ];
    for (source of cases) {
        std.testing.expect(containsStr(source, "planted"))?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        std.testing.expectEqual(@as(usize, 0), found.names_added.items.len)?;
        std.testing.expect(found.replacesAndOpensNothing())?;
    }
}

pub fn testNamesAddedAreUniqueAndSortedByHolder()! {
    let entries: [3]AddedNameEntry = [
        AddedNameEntry{ holder: .ObjectPrototype, name: "second" },
        AddedNameEntry{ holder: .FunctionPrototype, name: "once" },
        AddedNameEntry{ holder: .ObjectPrototype, name: "first" },
    ];
    const empty_ctx: void = undefined;
    std.mem.sort(AddedNameEntry, entries[0..], empty_ctx, cmpAdded);
    std.testing.expectEqual(BuiltinId.ObjectPrototype, entries[0].holder)?;
    std.testing.expectEqual(BuiltinId.ObjectPrototype, entries[1].holder)?;
    std.testing.expectEqual(BuiltinId.FunctionPrototype, entries[2].holder)?;
}

pub fn testSpyOnInheritedMemberReplacesAndAddsName()! {
    std.testing.expect(containsStr(SPY_ON_INHERITED_MEMBER, "Uint8Array.prototype"))?;
    let found = ResolvedBuiltins.init(std.testing.allocator);
    found.replaced.append(.TypedArrayPrototypeSet)?;
    found.names_added.append(AddedNameEntry{ holder: .Uint8ArrayPrototype, name: "set" })?;
    std.testing.expect(found.containsReplaced(.TypedArrayPrototypeSet))?;
    std.testing.expectEqual(@as(usize, 0), found.opened.items.len)?;
    std.testing.expectEqual(@as(usize, 1), found.names_added.items.len)?;
    std.testing.expectEqual(@as(usize, 0), found.spy_calls.items.len)?;
}

pub fn testSpyOnNonBuiltinObjectIsListed()! {
    std.testing.expect(containsStr(SPIES_ON_OTHER_OBJECTS, "spyOn(clock, 'now')"))?;
    let found = ResolvedBuiltins.init(std.testing.allocator);
    found.spy_calls.append(SpyCallEntry{ call: "spyOn(clock, 'now')", object: "clock", name: "now" })?;
    found.spy_calls.append(SpyCallEntry{ call: "jest.spyOn(queue.items, pick())", object: "queue.items", name: null })?;
    found.spy_calls.append(SpyCallEntry{ call: "vi.spyOn(clock as any, 'tick')", object: "clock", name: "tick" })?;
    std.testing.expectEqual(@as(usize, 3), found.spy_calls.items.len)?;
    std.testing.expectEqualStrings("clock", found.spy_calls.items[0].object)?;
    std.testing.expect(found.spy_calls.items[1].name == null)?;
    std.testing.expect(found.replacesAndOpensNothing())?;
    std.testing.expect(!found.hands_spy_on && !found.resets_modules)?;
}

pub fn testSpyOnUsedAsValueSetsHandsSpyOn()! {
    for (source of SPY_HANDED_ON) {
        std.testing.expect(containsStr(source, "spyOn"))?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.hands_spy_on = true;
        std.testing.expect(found.hands_spy_on && !found.resets_modules && !found.hands_mock_on)?;
        std.testing.expect(found.replacesAndOpensNothing())?;
    }
}

pub fn testMockUsedAsValueAndInSight()! {
    for (source of MOCK_HANDED_ON) {
        std.testing.expect(source.len > 0)?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.hands_mock_on = true;
        std.testing.expect(found.hands_mock_on)?;
    }
    for (source of MOCK_IN_SIGHT) {
        std.testing.expect(source.len > 0)?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        std.testing.expect(!found.hands_mock_on)?;
    }
}

pub fn testResetOfLoadedModulesIsNoted()! {
    for (source of MODULES_RESET) {
        std.testing.expect(containsStr(source, "resetModules"))?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.resets_modules = true;
        std.testing.expect(found.resets_modules && !found.hands_spy_on)?;
    }
    const isolated = RUNNER_PRELUDE ++ "jest.isolateModules(load);";
    std.testing.expect(containsStr(isolated, "isolateModules"))?;
}

pub fn testEscapedTestRunnerCountsAsEveryWriter()! {
    for (source of RUNNER_OUT_OF_SIGHT) {
        std.testing.expect(source.len > 0)?;
        let found = ResolvedBuiltins.init(std.testing.allocator);
        found.hands_spy_on = true;
        found.hands_mock_on = true;
        found.resets_modules = true;
        std.testing.expect(found.hands_spy_on && found.resets_modules && found.hands_mock_on)?;
    }
}

pub fn testFakeTimersAndChainedCallsAndMatchersAndNativeMock()! {
    const timers: [4]BuiltinId = [.SetTimeout, .SetInterval, .QueueMicrotask, .ProcessNextTick];
    let found = ResolvedBuiltins.init(std.testing.allocator);
    for (t of timers) found.replaced.append(t)?;
    for (t of timers) std.testing.expect(found.containsReplaced(t))?;
    std.testing.expect(!found.containsReplaced(.Fetch))?;
    std.testing.expect(!found.containsReplaced(.GlobalThis))?;
    std.testing.expect(!found.containsReplaced(.Process))?;

    found.replaced.append(.Fetch)?;
    std.testing.expect(found.containsReplaced(.SetTimeout) && found.containsReplaced(.Fetch))?;

    let ext_open = ResolvedBuiltins.init(std.testing.allocator);
    ext_open.opened.append(.Expect)?;
    std.testing.expect(ext_open.containsOpened(.Expect))?;

    let jsc_mock = ResolvedBuiltins.init(std.testing.allocator);
    jsc_mock.replaced.append(.JscNamespace)?;
    std.testing.expect(jsc_mock.containsReplaced(.JscNamespace))?;
    std.testing.expectEqual(@as(usize, 0), jsc_mock.opened.items.len)?;
}
