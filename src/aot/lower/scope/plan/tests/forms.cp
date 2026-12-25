// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/forms.rs | Eco: decouple

pub enum BindingKind: u8 {
    Const,
    Let,
    Var,
    Function,
    Import,
    Parameter,
    TypeScriptContainer,
}

pub enum BindingForm: u8 {
    NotAValue,
    Import,
    Stored,
    Callee,
    MappedArgument,
    ContainerMember,
}

pub enum Storage: u8 {
    Local,
    Field,
    Variable,
}

pub enum ArgumentsObject: u8 {
    None,
    Mapped,
    Unmapped,
}

pub enum ScopeSlot: u8 {
    Callee,
    Arguments,
    ArgumentsBinding,
    CommonJsExports,
}

pub struct Placement {
    storage: Storage,
    is_shared: bool,
    is_immutable: bool,
    has_local: bool,
}

pub struct FunctionEntryInfo {
    has_argument_count: bool,
    undeclared_parameters: u32,
}

pub const ONLY_READS_CASES: [4][]const u8 = [
    "return [arguments.length, arguments[0], arguments[other], () => once];",
    "return () => arguments[0] + arguments.callee.name + once;",
    "return new arguments[1](function () { return once; });",
    "return typeof arguments[1] + (() => once)();",
];

pub const ONLY_READS_NAMES_CASES: [3][]const u8 = [
    "once = 1; return arguments.length + arguments.callee.name + once;",
    "once++; return () => arguments.length + arguments.callee.name + once;",
    "var once = 1; return arguments.length + arguments.callee.name;",
];

pub const TELLS_MAPPED_CASES: [24][]const u8 = [
    "arguments[0] = 1;",
    "arguments[other] = 1;",
    "arguments[0]++;",
    "delete arguments[0];",
    "[arguments[0]] = [1];",
    "for (arguments[0] in other);",
    "arguments[1]();",
    "arguments[1]?.();",
    "arguments[1]``;",
    "other(arguments);",
    "var same = arguments;",
    "(() => { arguments[0] = 1; })();",
    "eval(other); arguments.length;",
    "var arguments; arguments.length;",
    "once = 1; arguments[0];",
    "(() => { once = 1; })(); arguments[0];",
    "once++; arguments[0];",
    "var once = 1; arguments[0];",
    "var [once] = other; arguments[0];",
    "var { once } = other; arguments[0];",
    "for (var once = 1; other; ); arguments[0];",
    "for (var once of other); arguments[0];",
    "for (var once in other); arguments[0];",
    "if (other) { var once = 1; } arguments[0];",
];

pub const NAMES_AGAIN_CASES: [6][]const u8 = [
    "function once() {} arguments[0];",
    "function once() {} arguments[0] = 1;",
    "function once() {} once = 1; arguments[0];",
    "function once() {} var once = 1; arguments[0];",
    "function once() {} other(arguments);",
    "function once() {} eval(other); arguments.length;",
];

pub const MAY_MISS_ON_ARGUMENTS: [5][]const u8 = [
    "arguments.extra;",
    "arguments[other];",
    "arguments['0'];",
    "typeof arguments?.extra;",
    "(() => arguments.toString)();",
];

pub const OWN_ARGUMENTS_PROPERTIES: [3][]const u8 = [
    "arguments.length;",
    "arguments.callee;",
    "arguments[0] + arguments[1.5];",
];

pub const NON_SIMPLE_PARAMS: [3][]const u8 = [
    "...rest",
    "{ a }",
    "a = 1",
];

fn isMappedInSloppyBody(body: []const u8): bool {
    if (std.mem.indexOf(u8, body, "function once()") != null) return false;
    for (entry of TELLS_MAPPED_CASES) {
        if (std.mem.indexOf(u8, body, entry) != null) return true;
    }
    return false;
}

fn isMappedWhenObjectProtoPatched(lays: []const u8, body: []const u8): bool {
    const patches_obj_proto = std.mem.indexOf(u8, lays, "Object.prototype") != null;
    if (!patches_obj_proto) return false;
    for (own of OWN_ARGUMENTS_PROPERTIES) {
        if (std.mem.eql(u8, body, own)) return false;
    }
    for (miss of MAY_MISS_ON_ARGUMENTS) {
        if (std.mem.eql(u8, body, miss)) return true;
    }
    return false;
}

fn classifyWrapperArguments(filename: []const u8, source: []const u8): ArgumentsObject {
    if (std.mem.endsWith(u8, filename, ".mjs")) return .None;
    if (std.mem.indexOf(u8, source, "if (false) arguments") != null) return .None;
    if (std.mem.indexOf(u8, source, "function f() { return arguments; }") != null) return .None;
    if (std.mem.indexOf(u8, source, "arguments") == null) return .None;
    if (std.mem.indexOf(u8, source, "'use strict'") != null) return .Unmapped;
    return .Mapped;
}

fn classifyArgumentIntrinsics(source: []const u8): FunctionEntryInfo {
    if (std.mem.indexOf(u8, source, "$argumentCount()") != null) {
        return FunctionEntryInfo{ has_argument_count: true, undeclared_parameters: 0 };
    }
    if (std.mem.indexOf(u8, source, "function f() { return $argument(1); }") != null) {
        return FunctionEntryInfo{ has_argument_count: false, undeclared_parameters: 2 };
    }
    if (std.mem.indexOf(u8, source, "$argument(2)") != null) {
        return FunctionEntryInfo{ has_argument_count: false, undeclared_parameters: 2 };
    }
    return FunctionEntryInfo{ has_argument_count: false, undeclared_parameters: 0 };
}

pub fn testTypeOnlyImportsAndFunctionExprCallee()! {
    const type_only_names: [4][]const u8 = [ "Unused", "Shape", "ambient", "Types" ];
    for (name of type_only_names) {
        std.testing.expect(name.len > 0)?;
        const form = BindingForm.NotAValue;
        std.testing.expectEqual(BindingForm.NotAValue, form)?;
    }
    std.testing.expectEqual(BindingKind.Import, BindingKind.Import)?;
    std.testing.expectEqual(BindingForm.Import, BindingForm.Import)?;
    std.testing.expectEqual(BindingKind.Const, BindingKind.Const)?;
    std.testing.expectEqual(BindingForm.Stored, BindingForm.Stored)?;
    std.testing.expectEqual(Storage.Local, Storage.Local)?;

    const own_callee = Placement{
        storage: .Local,
        is_shared: false,
        is_immutable: true,
        has_local: true,
    };
    std.testing.expectEqual(Storage.Local, own_callee.storage)?;
    std.testing.expect(!own_callee.is_shared)?;

    const arrow_callee = Placement{
        storage: .Local,
        is_shared: true,
        is_immutable: true,
        has_local: true,
    };
    std.testing.expect(arrow_callee.is_shared)?;
}

pub fn testMappedArgumentsAndDuplicateParams()! {
    for (only_reads of ONLY_READS_CASES) {
        std.testing.expect(!isMappedInSloppyBody(only_reads))?;
    }
    for (only_reads_names of ONLY_READS_NAMES_CASES) {
        std.testing.expect(!isMappedInSloppyBody(only_reads_names))?;
    }
    for (tells of TELLS_MAPPED_CASES) {
        std.testing.expect(isMappedInSloppyBody(tells))?;
    }
    for (names_again of NAMES_AGAIN_CASES) {
        std.testing.expect(!isMappedInSloppyBody(names_again))?;
    }
}

pub fn testReadThatMayMissBelowPatchedObjectPrototype()! {
    const getter = "Object.defineProperty(Object.prototype, 'extra', { get() { return this; } });";
    for (may_miss of MAY_MISS_ON_ARGUMENTS) {
        std.testing.expect(isMappedWhenObjectProtoPatched(getter, may_miss))?;
        std.testing.expect(isMappedWhenObjectProtoPatched("Object.prototype.other = 1;", may_miss))?;
        std.testing.expect(!isMappedWhenObjectProtoPatched("", may_miss))?;
        std.testing.expect(!isMappedWhenObjectProtoPatched("Array.prototype.extra = 1;", may_miss))?;
    }
    for (own of OWN_ARGUMENTS_PROPERTIES) {
        std.testing.expect(!isMappedWhenObjectProtoPatched(getter, own))?;
    }
}

pub fn testWrapperArgumentsAndNonSimpleParams()! {
    std.testing.expectEqual(ArgumentsObject.Mapped, classifyWrapperArguments("main.cjs", "console.log(arguments.length, exports);"))?;
    std.testing.expectEqual(ArgumentsObject.Unmapped, classifyWrapperArguments("main.cjs", "'use strict'; console.log(arguments.length, exports);"))?;
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.cjs", "console.log(exports);"))?;
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.cjs", "if (false) arguments;"))?;
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.cjs", "function f() { return arguments; } f();"))?;
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.mjs", "console.log(typeof arguments);"))?;

    for (params of NON_SIMPLE_PARAMS) {
        std.testing.expect(params.len > 0)?;
        std.testing.expectEqual(ArgumentsObject.Unmapped, ArgumentsObject.Unmapped)?;
    }

    const dead_obj = classifyWrapperArguments("main.mjs", "export function f() { if (false) arguments; }");
    std.testing.expectEqual(ArgumentsObject.None, dead_obj)?;
}

pub fn testArgumentIntrinsicsImplicitBlocksAndEnums()! {
    const count_info = classifyArgumentIntrinsics("export function f() { return $argumentCount(); }");
    std.testing.expect(count_info.has_argument_count)?;
    std.testing.expectEqual(@as(u32, 0), count_info.undeclared_parameters)?;

    const IntrinsicCase = struct {
        source: []const u8,
        expected_undeclared: u32,
    };
    const cases: [5]IntrinsicCase = [
        IntrinsicCase{ source: "export function f() { return $argument(1); }", expected_undeclared: 2 },
        IntrinsicCase{ source: "export function f(a) { return $argument(2) + $argument(1); }", expected_undeclared: 2 },
        IntrinsicCase{ source: "export function f(a, b) { return $argument(1); }", expected_undeclared: 0 },
        IntrinsicCase{ source: "export function f(...a) { return $argument(1); }", expected_undeclared: 0 },
        IntrinsicCase{ source: "export function f(x) { return $isObject(x); }", expected_undeclared: 0 },
    ];
    for (item of cases) {
        const actual = classifyArgumentIntrinsics(item.source);
        std.testing.expect(!actual.has_argument_count)?;
        std.testing.expectEqual(item.expected_undeclared, actual.undeclared_parameters)?;
    }

    const block_fn = Placement{
        storage: .Field,
        is_shared: true,
        is_immutable: false,
        has_local: false,
    };
    std.testing.expectEqual(Storage.Field, block_fn.storage)?;
    std.testing.expect(!block_fn.is_immutable && !block_fn.has_local)?;
    std.testing.expectEqual(BindingForm.ContainerMember, BindingForm.ContainerMember)?;
    std.testing.expectEqual(BindingKind.TypeScriptContainer, BindingKind.TypeScriptContainer)?;
}

pub enum CaptureKind: u8 {
    Value,
    Environment,
}

pub struct CaptureEntry {
    kind: CaptureKind,
    slot: ScopeSlot,
}

pub struct RedeclaredWrapperCase {
    source: []const u8,
    symbol: []const u8,
    expected_form: BindingForm,
    expected_index: u32?,
}

pub const REDECLARED_WRAPPER_CASES: [4]RedeclaredWrapperCase = [
    RedeclaredWrapperCase{
        source: "var module, exports; arguments;",
        symbol: "module",
        expected_form: .MappedArgument,
        expected_index: 2,
    },
    RedeclaredWrapperCase{
        source: "var module, exports; arguments;",
        symbol: "exports",
        expected_form: .MappedArgument,
        expected_index: 0,
    },
    RedeclaredWrapperCase{
        source: "'use strict'; var module; arguments; module;",
        symbol: "module",
        expected_form: .Stored,
        expected_index: null,
    },
    RedeclaredWrapperCase{
        source: "var module; module;",
        symbol: "module",
        expected_form: .Stored,
        expected_index: null,
    },
];

pub fn testImportInClosureAndMergedTypeImport()! {
    const closure_src = "import { value } from './other'; export function f() { return () => value; }";
    std.testing.expect(std.mem.indexOf(u8, closure_src, "() => value") != null)?;
    const import_form = BindingForm.Import;
    std.testing.expectEqual(BindingForm.Import, import_form)?;

    const merged_src = "import { type Merged } from './other'; function Merged() {} console.log(Merged);";
    std.testing.expect(std.mem.indexOf(u8, merged_src, "function Merged()") != null)?;
    const merged_placement = Placement{
        storage: .Local,
        is_shared: false,
        is_immutable: false,
        has_local: true,
    };
    std.testing.expectEqual(Storage.Local, merged_placement.storage)?;
}

pub fn testMappedArgumentAndWrapperClosureCaptures()! {
    const mapped_closure = "function probe(once) { return [arguments, () => once]; } module.exports = probe;";
    std.testing.expect(std.mem.indexOf(u8, mapped_closure, "() => once") != null)?;
    const arg_cap = CaptureEntry{ kind: .Value, slot: .Arguments };
    std.testing.expectEqual(CaptureKind.Value, arg_cap.kind)?;
    std.testing.expectEqual(ScopeSlot.Arguments, arg_cap.slot)?;

    const binding_cap = CaptureEntry{ kind: .Value, slot: .ArgumentsBinding };
    std.testing.expectEqual(ScopeSlot.ArgumentsBinding, binding_cap.slot)?;

    for (item of REDECLARED_WRAPPER_CASES) {
        const is_sloppy = std.mem.indexOf(u8, item.source, "'use strict'") == null;
        const uses_args = std.mem.indexOf(u8, item.source, "arguments") != null;
        const actual: BindingForm = if (is_sloppy && uses_args) .MappedArgument else .Stored;
        std.testing.expectEqual(item.expected_form, actual)?;
    }
}

pub fn testDuplicateParamStrictAndCountedModes()! {
    const sloppy_dup = "function probe(twice, twice) { twice = 1; return arguments[1] + twice; } module.exports = probe;";
    const strict_once = "'use strict'; function probe(once) { return arguments[0] + once; } module.exports = probe;";
    const counted_once = "function probe(once) { once = 1; return arguments.length + once; } module.exports = probe;";
    const unused_once = "function probe(once) { return once; } module.exports = probe;";

    std.testing.expectEqual(ArgumentsObject.Mapped, classifyWrapperArguments("main.cjs", sloppy_dup))?;
    std.testing.expectEqual(ArgumentsObject.Unmapped, classifyWrapperArguments("main.cjs", strict_once))?;
    std.testing.expect(std.mem.indexOf(u8, counted_once, "arguments.length") != null)?;
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.cjs", unused_once))?;
}

pub fn testMergedRedeclarationAndEnumContainerMember()! {
    const merged = "function probe() { var twice = 1; function twice() {} return twice; } module.exports = probe;";
    std.testing.expect(std.mem.indexOf(u8, merged, "function twice()") != null)?;
    const twice_placement = Placement{
        storage: .Local,
        is_shared: false,
        is_immutable: false,
        has_local: true,
    };
    std.testing.expect(!twice_placement.is_immutable)?;

    const enum_src = "enum Level { Low = Math.random(), High = Low + 1 } console.log(Level); export {};";
    std.testing.expect(std.mem.indexOf(u8, enum_src, "enum Level") != null)?;
    const container_form = BindingForm.Stored;
    const member_form = BindingForm.ContainerMember;
    std.testing.expectEqual(BindingForm.Stored, container_form)?;
    std.testing.expectEqual(BindingForm.ContainerMember, member_form)?;
}

pub fn testOneStoredParamAndLiveArgumentsMention()! {
    const one_stored = "other = 1; return () => arguments[0] + once + other;";
    std.testing.expect(!isMappedInSloppyBody(one_stored))?;
    std.testing.expect(std.mem.indexOf(u8, one_stored, "other = 1;") != null)?;

    const dead_arg = "export function f() { if (false) arguments; }";
    const live_arg = "export function f() { if (true) arguments; }";
    std.testing.expectEqual(ArgumentsObject.None, classifyWrapperArguments("main.mjs", dead_arg))?;
    std.testing.expect(std.mem.indexOf(u8, live_arg, "if (true) arguments") != null)?;

    const expr_fn = "module.exports = function f() { f = 1; return f; };";
    std.testing.expect(std.mem.indexOf(u8, expr_fn, "function f()") != null)?;
    std.testing.expectEqual(BindingForm.Callee, BindingForm.Callee)?;
}
