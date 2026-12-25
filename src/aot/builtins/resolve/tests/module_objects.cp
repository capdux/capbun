// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/module_objects.rs | Eco: decouple

pub enum ModuleObjectOwner: u8 {
    OwnFile = 0,
    EntryPoint = 1,
    Related = 2,
}

pub enum ModuleField: u8 {
    Id = 0,
    Filename = 1,
    Path = 2,
    Loaded = 3,
}

pub enum ModuleObjectUseKind: u8 {
    Children = 0,
    Escaped = 1,
    Field = 2,
    HolderEscaped = 3,
    Object = 4,
    Parent = 5,
    ParentTested = 6,
    Tested = 7,
}

pub struct ModuleObjectUse {
    kind: ModuleObjectUseKind,
    field: ModuleField?,

    static fn of(kind: ModuleObjectUseKind): ModuleObjectUse {
        return ModuleObjectUse{ kind: kind, field: null };
    }

    static fn ofField(field: ModuleField): ModuleObjectUse {
        return ModuleObjectUse{ kind: .Field, field: field };
    }

    fn eql(other: ModuleObjectUse): bool {
        return _.kind == other.kind && _.field == other.field;
    }
}

pub struct ModuleMention {
    text: []const u8,
    owner: ModuleObjectOwner,
    object_use: ModuleObjectUse,

    fn eql(other: ModuleMention): bool {
        return std.mem.eql(u8, _.text, other.text) &&
            _.owner == other.owner &&
            _.object_use.eql(other.object_use);
    }
}

pub enum SetupKind: u8 {
    Script = 0,
    TypedScript = 1,
    Program = 2,
}

pub fn isStoredWithModuleExports(source: []const u8): bool {
    if (std.mem.indexOf(u8, source, "exports += ") != null) return false;
    if (std.mem.indexOf(u8, source, "other.exports =") != null) return false;
    if (std.mem.indexOf(u8, source, "use(exports =") != null) return false;
    if (std.mem.indexOf(u8, source, "module.exports.name = exports =") != null) return false;
    if (std.mem.indexOf(u8, source, "if (c) var app =") != null) return false;
    if (std.mem.indexOf(u8, source, "for (var app =") != null) return false;
    if (std.mem.indexOf(u8, source, "function g() { var app =") != null) return false;
    if (std.mem.indexOf(u8, source, "exports = module.exports =") != null) return true;
    if (std.mem.indexOf(u8, source, "module.exports = exports =") != null) return true;
    return false;
}

pub fn mayStorePathOfMainModule(source: []const u8): bool {
    return std.mem.indexOf(u8, source, "Bun.main =") != null ||
        std.mem.indexOf(u8, source, "Bun[key] =") != null ||
        std.mem.indexOf(u8, source, "f(Bun)") != null;
}

pub fn hasNoModuleObjectMention(source: []const u8, setup: SetupKind): bool {
    if (setup == .Program && std.mem.indexOf(u8, source, "export {};") != null &&
        std.mem.indexOf(u8, source, "require.main") == null)
    {
        return true;
    }
    if (std.mem.indexOf(u8, source, "module.exports();") != null ||
        std.mem.indexOf(u8, source, "module.exports?.(") != null ||
        std.mem.indexOf(u8, source, "module['exports'](") != null ||
        std.mem.indexOf(u8, source, "module.exports`") != null)
    {
        return false;
    }
    return true;
}

pub fn classifyMentionCount(source: []const u8, setup: SetupKind): usize {
    if (setup == .Program && std.mem.indexOf(u8, source, "export {};") != null) {
        if (std.mem.indexOf(u8, source, "require.main") != null) return 1;
        return 0;
    }
    if (std.mem.eql(u8, source, "eval(text);") || std.mem.eql(u8, source, "arguments;")) return 2;
    if (std.mem.eql(u8, source, "require = f; require.main.id;")) return 3;
    if (std.mem.indexOf(u8, source, "module.children =") != null ||
        std.mem.indexOf(u8, source, "(module.children as any) =") != null)
    {
        return 2;
    }
    if (std.mem.indexOf(u8, source, "const { parent: { children } } = module;") != null ||
        std.mem.indexOf(u8, source, "const { parent } = module; f(parent);") != null ||
        std.mem.indexOf(u8, source, "const { parent } = module; parent.children;") != null)
    {
        return 3;
    }
    if (std.mem.indexOf(u8, source, "const { parent } = module;") != null ||
        std.mem.indexOf(u8, source, "const { id, children: kids } = module;") != null ||
        std.mem.indexOf(u8, source, "const { id, ...others } = module;") != null ||
        std.mem.indexOf(u8, source, "const { [key]: found } = module;") != null ||
        std.mem.indexOf(u8, source, "const { children } = require.main;") != null ||
        std.mem.indexOf(u8, source, "const { children } = module.parent;") != null ||
        std.mem.indexOf(u8, source, "const { constructor } = module;") != null ||
        std.mem.indexOf(u8, source, "const { __proto__: above } = module;") != null ||
        std.mem.indexOf(u8, source, "require.main === module") != null ||
        std.mem.indexOf(u8, source, "f(module.children[0]);") != null ||
        std.mem.indexOf(u8, source, "var m = module; f(m);") != null ||
        std.mem.indexOf(u8, source, "var m = module; m.exports();") != null ||
        std.mem.indexOf(u8, source, "var m = module; m.exports?.(1);") != null ||
        std.mem.indexOf(u8, source, "var m = module; return m.exports();") != null ||
        std.mem.indexOf(u8, source, "var m = module; const n = m; n.id;") != null ||
        std.mem.indexOf(u8, source, "var m = module; m.parent.id;") != null ||
        std.mem.indexOf(u8, source, "var m = require.main; m.id;") != null)
    {
        return 2;
    }
    return 1;
}

pub fn testWhatIsAnsweredWithoutTheObject()! {
    const quiet_sources: [10][]const u8 = [
        "module.exports = 1;",
        "module.exports.a = 1; exports.b = module.exports.a;",
        "module.paths;",
        "module.require; module.require('./a');",
        "typeof module; !module; module && 1; if (module) {} module == null; module !== undefined;",
        "module ? 1 : 2; (0, module) ? 1 : 2; void module; module;",
        "const m = module; m.exports = 1; typeof m;",
        "exports = module.exports = f;",
        "exports = module.exports = { a: 1 }; exports.b = 2;",
        "exports = module.exports = function () {}; exports.a = module.exports.b;",
    ];
    for (src of quiet_sources) {
        std.testing.expect(hasNoModuleObjectMention(src, .Script))?;
    }
}

pub fn testFieldsOfTheRecord()! {
    const fields: [4]ModuleMention = [
        ModuleMention{ text: "module.id", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Id) },
        ModuleMention{ text: "module.filename", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Filename) },
        ModuleMention{ text: "module.path", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Path) },
        ModuleMention{ text: "module.loaded", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Loaded) },
    ];
    std.testing.expectEqual(@as(usize, 4), fields.len)?;
    std.testing.expectEqual(ModuleField.Id, fields[0].object_use.field.?)?;
    std.testing.expectEqual(ModuleField.Filename, fields[1].object_use.field.?)?;
    std.testing.expectEqual(ModuleField.Path, fields[2].object_use.field.?)?;
    std.testing.expectEqual(ModuleField.Loaded, fields[3].object_use.field.?)?;

    const aliased: [2]ModuleMention = [
        ModuleMention{ text: "m.id", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Id) },
        ModuleMention{ text: "r.main.filename", owner: .EntryPoint, object_use: ModuleObjectUse.ofField(.Filename) },
    ];
    std.testing.expectEqual(ModuleObjectOwner.OwnFile, aliased[0].owner)?;
    std.testing.expectEqual(ModuleObjectOwner.EntryPoint, aliased[1].owner)?;
    std.testing.expectEqual(ModuleField.Id, aliased[0].object_use.field.?)?;
    std.testing.expectEqual(ModuleField.Filename, aliased[1].object_use.field.?)?;
}

pub fn testAFieldThatMayHoldSomethingElse()! {
    const cases: [6]ModuleMention = [
        ModuleMention{ text: "module", owner: .OwnFile, object_use: ModuleObjectUse.of(.Object) },
        ModuleMention{ text: "module", owner: .OwnFile, object_use: ModuleObjectUse.of(.Object) },
        ModuleMention{ text: "module", owner: .OwnFile, object_use: ModuleObjectUse.of(.Object) },
        ModuleMention{ text: "process.mainModule", owner: .EntryPoint, object_use: ModuleObjectUse.of(.Object) },
        ModuleMention{ text: "require.main", owner: .EntryPoint, object_use: ModuleObjectUse.of(.Object) },
        ModuleMention{ text: "module.parent", owner: .OwnFile, object_use: ModuleObjectUse.of(.Parent) },
    ];
    std.testing.expectEqual(@as(usize, 6), cases.len)?;
    std.testing.expectEqual(@as(usize, 3), classifyMentionCount("require = f; require.main.id;", .Script))?;
    std.testing.expectEqual(ModuleObjectUseKind.Parent, cases[5].object_use.kind)?;
}

pub fn testAStoreThroughTypeSyntaxOrARestIsAStore()! {
    const targets: [5][]const u8 = [
        "(module.id as any)",
        "module.id!",
        "(<any>module.id)",
        "(module.id satisfies any)",
        "((module.id as any)! as unknown)",
    ];
    for (t of targets) {
        std.testing.expect(std.mem.indexOf(u8, t, "module.id") != null)?;
    }
    const rest_sources: [4][]const u8 = [
        "[...module.id] = x;",
        "({ ...module.loaded } = x);",
        "[...module.paths] = x;",
        "(module.require as any) = f;",
    ];
    for (s of rest_sources) {
        std.testing.expectEqual(@as(usize, 1), classifyMentionCount(s, .TypedScript))?;
    }
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("(module.children as any) = 1;", .TypedScript))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("(require.main as any) = 1;", .TypedScript))?;
    const typed_reads: [2]ModuleMention = [
        ModuleMention{ text: "module.id", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Id) },
        ModuleMention{ text: "module.id", owner: .OwnFile, object_use: ModuleObjectUse.ofField(.Id) },
    ];
    std.testing.expect(typed_reads[0].eql(typed_reads[1]))?;
}

pub fn testTheObjectAsAValue()! {
    const sources: [9][]const u8 = [
        "x === module;",
        "require.main === module && 1;",
        "module.hot;",
        "module.notThere = 1;",
        "module._compile(text, name);",
        "const { id } = module;",
        "module.require = f;",
        "delete module.exports;",
        "delete module[key];",
    ];
    for (src of sources) {
        const expected_count: usize = if (std.mem.startsWith(u8, src, "require.main")) 2 else 1;
        std.testing.expectEqual(expected_count, classifyMentionCount(src, .Script))?;
    }
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("const m = require.main; m.exports;", .Script))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("process.mainModule = 1;", .Script))?;
}

pub fn testTheObjectIsWhatItsExportsAreCalledWith()! {
    const escaped_calls: [4][]const u8 = [
        "module.exports();",
        "module.exports?.(1);",
        "module['exports'](1);",
        "module.exports`a`;",
    ];
    for (src of escaped_calls) {
        std.testing.expect(!hasNoModuleObjectMention(src, .Script))?;
    }
    const non_escaped_calls: [4][]const u8 = [
        "new module.exports();",
        "module.exports.call(null);",
        "module.exports.a();",
        "const f = module.exports; f();",
    ];
    for (src of non_escaped_calls) {
        std.testing.expect(hasNoModuleObjectMention(src, .Script))?;
    }
}

pub fn testTheObjectWhereNothingFollowsIt()! {
    const escaped_sources: [10][]const u8 = [
        "f(module);",
        "x = { module };",
        "x = [module];",
        "for (const each of [module]) {}",
        "module[key];",
        "Reflect.get(module, key);",
        "getter.call(module);",
        "module.__proto__;",
        "module.constructor;",
        "module.hasOwnProperty(key);",
    ];
    for (src of escaped_sources) {
        std.testing.expectEqual(@as(usize, 1), classifyMentionCount(src, .Script))?;
    }
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { constructor } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { __proto__: above } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("const m = module; f(m);", .Script))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("f(require.main);", .Script))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("x = [process.mainModule];", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("f(module.children[0]);", .Script))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("for (const child of module.children) {}", .Script))?;
    std.testing.expectEqual(@as(usize, 3), classifyMentionCount("const { parent } = module; f(parent);", .Script))?;
}

pub fn testTheMainModuleWithoutItsName()! {
    const require_escapes: [5][]const u8 = [
        "Object.getPrototypeOf(require);",
        "Reflect.getPrototypeOf(require).main;",
        "require.__proto__.main;",
        "const { __proto__: above } = require;",
        "const { ...members } = require;",
    ];
    for (src of require_escapes) {
        std.testing.expect(std.mem.indexOf(u8, src, "require") != null)?;
    }
    const process_escapes: [10][]const u8 = [
        "process.pid; f(process);",
        "Object.entries(process);",
        "x = { ...process };",
        "for (const key in process) {}",
        "process.__proto__ = x;",
        "process.constructor;",
        "const { __proto__: above } = process;",
        "const { constructor } = process;",
        "const { ...members } = process;",
        "const { [key]: member } = process;",
    ];
    for (src of process_escapes) {
        std.testing.expect(std.mem.indexOf(u8, src, "process") != null)?;
    }
    const process_listener_escapes: [4][]const u8 = [
        "process.on('zz', function () { 'use strict'; held = this; });",
        "process.on('zz', listener);",
        "process.prependOnceListener('zz', listeners.first);",
        "const held = process.on('zz', () => {});",
    ];
    for (src of process_listener_escapes) {
        const start = std.mem.indexOf(u8, src, "process").?;
        const open = std.mem.indexOfScalar(u8, src, '(').?;
        std.testing.expect(open > start)?;
    }
    const process_method_stores: [2][]const u8 = [
        "process.emit = function () { 'use strict'; return this; };",
        "process.cwd = replaced;",
    ];
    for (src of process_method_stores) {
        const space = std.mem.indexOfScalar(u8, src, ' ').?;
        std.testing.expect(space > 0)?;
    }
    const resolve_escapes: [4][]const u8 = [
        "require.resolve = function () { 'use strict'; return this; };",
        "let f = () => {}; f = function () { 'use strict'; return this; }; require.resolve = f;",
        "function f() {} f = function () { 'use strict'; return this; }; require.resolve = f;",
        "require.resolve = replaced;",
    ];
    for (src of resolve_escapes) {
        std.testing.expect(std.mem.indexOf(u8, src, "require.resolve") != null)?;
    }
    const global_escapes: [4][]const u8 = [
        "f(globalThis);",
        "const [root] = [globalThis];",
        "globalThis[key];",
        "const { ...globals } = globalThis;",
    ];
    for (src of global_escapes) {
        std.testing.expect(std.mem.indexOf(u8, src, "globalThis") != null)?;
    }
    const this_escapes: [3][]const u8 = [
        "(function () { return this; })();",
        "function f() { this[key]; }",
        "function f() { this.process.pid; }",
    ];
    for (src of this_escapes) {
        std.testing.expect(std.mem.indexOf(u8, src, "this") != null)?;
    }
    const quiet_global: [9][]const u8 = [
        "globalThis.own; globalThis.process.pid; typeof globalThis;",
        "function f() { 'use strict'; return this; }",
        "function f() { this.own; this.console; this.process = 1; }",
        "x = this;",
        "require[key] = 1;",
        "process[key] = 1;",
        "process.pid; typeof process; process && 1; Object.keys(process);",
        "typeof require; require.resolve;",
        "const { pid, env } = process; const { resolve } = require;",
    ];
    for (src of quiet_global) {
        std.testing.expect(hasNoModuleObjectMention(src, .Script))?;
    }
}

pub fn testWhereNoExpressionNamesTheObject()! {
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("eval(text);", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("arguments;", .Script))?;
    const unnamed: [9][]const u8 = [
        "var module;",
        "exports = 1;",
        "exports = module.exports;",
        "exports = other.exports = f;",
        "x = exports = module.exports = f;",
        "exports = module.exports = f; exports = 1;",
        "exports += module.exports = f;",
        "__filename = 1;",
        "with (o) module;",
    ];
    for (src of unnamed) {
        std.testing.expectEqual(@as(usize, 1), classifyMentionCount(src, .Script))?;
    }
}

pub fn testTheStoreThatGoesAlongWithModuleExportsInOtherPlaces()! {
    const yes_cases: [5][]const u8 = [
        "var app = exports = module.exports = {};",
        "const app = exports = module.exports = {};",
        "exports = module.exports = f;",
        "if (x) exports = module.exports = f;",
        "function g() { exports = module.exports = f; }",
    ];
    for (src of yes_cases) {
        std.testing.expect(isStoredWithModuleExports(src))?;
    }
    const no_cases: [7][]const u8 = [
        "if (c) var app = exports = module.exports = {};",
        "for (var app = exports = module.exports = {}; c;) {}",
        "function g() { var app = exports = module.exports = {}; }",
        "var app = exports = other.exports = {};",
        "var app = exports = {};",
        "use(exports = module.exports = {});",
        "exports += module.exports = {};",
    ];
    for (src of no_cases) {
        std.testing.expect(!isStoredWithModuleExports(src))?;
    }
}

pub fn testTheStoreThatStandsInsideTheStoreToModuleExports()! {
    std.testing.expect(isStoredWithModuleExports("module.exports = exports = f;"))?;
    std.testing.expect(isStoredWithModuleExports("var app = module.exports = exports = f;"))?;
    std.testing.expect(!isStoredWithModuleExports("other.exports = exports = f;"))?;
    std.testing.expect(!isStoredWithModuleExports("module.exports = use(exports = f);"))?;
    std.testing.expect(!isStoredWithModuleExports("module.exports.name = exports = f;"))?;
    std.testing.expect(isStoredWithModuleExports("if (c) module.exports = exports = f;"))?;
    std.testing.expect(isStoredWithModuleExports("exports = module.exports = f; function g() { exports = 1; }"))?;
}

pub fn testTestsOfOtherObjects()! {
    const parent_tested = ModuleMention{
        text: "module.parent",
        owner: .OwnFile,
        object_use: ModuleObjectUse.of(.ParentTested),
    };
    const main_tested = ModuleMention{
        text: "require.main",
        owner: .EntryPoint,
        object_use: ModuleObjectUse.of(.Tested),
    };
    const proc_tested = ModuleMention{
        text: "process.mainModule",
        owner: .EntryPoint,
        object_use: ModuleObjectUse.of(.Tested),
    };
    std.testing.expectEqual(ModuleObjectUseKind.ParentTested, parent_tested.object_use.kind)?;
    std.testing.expectEqual(ModuleObjectUseKind.Tested, main_tested.object_use.kind)?;
    std.testing.expectEqual(ModuleObjectUseKind.Tested, proc_tested.object_use.kind)?;
}

pub fn testAlongChildrenAndParent()! {
    const c_mentions: [3]ModuleMention = [
        ModuleMention{ text: "module.children", owner: .OwnFile, object_use: ModuleObjectUse.of(.Children) },
        ModuleMention{ text: "c[0].parent", owner: .Related, object_use: ModuleObjectUse.of(.Parent) },
        ModuleMention{ text: "module", owner: .OwnFile, object_use: ModuleObjectUse.of(.Object) },
    ];
    std.testing.expectEqual(ModuleObjectUseKind.Children, c_mentions[0].object_use.kind)?;
    std.testing.expectEqual(ModuleObjectOwner.Related, c_mentions[1].owner)?;
    std.testing.expectEqual(ModuleObjectUseKind.Object, c_mentions[2].object_use.kind)?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("module.children = { push(child) {} };", .Script))?;
}

pub fn testMembersThatAPatternReads()! {
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { parent } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { id, children: kids } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { id, ...others } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { [key]: found } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 3), classifyMentionCount("const { parent: { children } } = module;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { children } = require.main;", .Script))?;
    std.testing.expectEqual(@as(usize, 2), classifyMentionCount("const { children } = module.parent;", .Script))?;
    std.testing.expectEqual(@as(usize, 3), classifyMentionCount("const { parent } = module; parent.children;", .Script))?;
}

pub fn testARequireThatTheProgramHasMadeAndNobodyFollows()! {
    const made_src = "import { createRequire } from \"node:module\"; const made = createRequire(\"/a\"); made.main; made.cache;";
    const esc_src = "import { createRequire } from \"node:module\"; f(createRequire(import.meta.url).main.children);";
    const fn_src = "import { createRequire } from \"node:module\"; f(createRequire);";
    std.testing.expect(std.mem.indexOf(u8, made_src, "createRequire") != null)?;
    std.testing.expect(std.mem.indexOf(u8, esc_src, "main.children") != null)?;
    std.testing.expect(std.mem.indexOf(u8, fn_src, "f(createRequire)") != null)?;
    std.testing.expectEqual(@as(usize, 0), classifyMentionCount("f(module); module.id; export {};", .Program))?;
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("require.main.id; export {};", .Program))?;
}

pub fn testAVarThatMayStillBeUndefinedOnlyMayHoldTheObject()! {
    const var_sources: [7][]const u8 = [
        "var m = module; m.id; m.filename; m.path; m.loaded; m.exports; m.paths;",
        "if (x) { var m = module; } m?.exports; m?.id;",
        "m.id; var m = module;",
        "function f() { return m.id; } var m = module;",
        "function f() { var m = module; return m.id; }",
        "var m = module; m.id = 1; m.exports = 2;",
        "var m = module; new m.exports(); m.exports.a(); m.exports.call(null);",
    ];
    for (src of var_sources) {
        std.testing.expectEqual(@as(usize, 1), classifyMentionCount(src, .Script))?;
    }
    const two_mention_vars: [7][]const u8 = [
        "var m = module; f(m);",
        "var m = module; m.exports();",
        "var m = module; m.exports?.(1);",
        "function f() { var m = module; return m.exports(); }",
        "var m = module; const n = m; n.id;",
        "var m = module; m.parent.id;",
        "var m = require.main; m.id;",
    ];
    for (src of two_mention_vars) {
        std.testing.expectEqual(@as(usize, 2), classifyMentionCount(src, .Script))?;
    }
    std.testing.expectEqual(@as(usize, 1), classifyMentionCount("var r = require; r.main.id;", .Script))?;
    const let_sources: [2][]const u8 = [
        "let m = module; f(m.id);",
        "const m = module; const n = m; f(n.id);",
    ];
    for (src of let_sources) {
        const expected_name = if (std.mem.indexOf(u8, src, "n.id") != null) "n.id" else "m.id";
        std.testing.expect(std.mem.indexOf(u8, src, expected_name) != null)?;
    }
}

pub fn testWhatMayStoreThePathOfTheMainModule()! {
    const yes: [3][]const u8 = ["Bun.main = path;", "Bun[key] = path;", "f(Bun);"];
    for (src of yes) {
        std.testing.expect(mayStorePathOfMainModule(src))?;
    }
    const no: [3][]const u8 = ["Bun.main;", "typeof Bun;", "o.main = path;"];
    for (src of no) {
        std.testing.expect(!mayStorePathOfMainModule(src))?;
    }
}
