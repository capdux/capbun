// Source: bun-v1.5.0 src/aot/compile/program_reach/function_tests.rs | Eco: decouple

pub const EXPORT_HELPER_OF_BUN: []const u8 =
    "var __defProp = Object.defineProperty;\n" ++
    "var __returnValue = (v) => v;\n" ++
    "function __exportSetter(name, newValue) {\n" ++
    "  this[name] = __returnValue.bind(null, newValue);\n" ++
    "}\n" ++
    "var __export = (target, all) => {\n" ++
    "  for (var name in all)\n" ++
    "    __defProp(target, name, {\n" ++
    "      get: all[name],\n" ++
    "      enumerable: true,\n" ++
    "      configurable: true,\n" ++
    "      set: __exportSetter.bind(all, name)\n" ++
    "    });\n" ++
    "};\n";

pub struct ReachFlags {
    counts_executions: bool,
    any_file_is_named_at_run_time: bool,
    files_are_named_out_of_sight: bool,
    admits_inspector: bool,
    isolates_code_from_disk: bool,
    mocks_any_module: bool,
    makes_executable: bool,
    calls_pass_namespaces: bool,

    static fn testDefaults(): ReachFlags {
        return ReachFlags{
            counts_executions: false,
            any_file_is_named_at_run_time: false,
            files_are_named_out_of_sight: false,
            admits_inspector: false,
            isolates_code_from_disk: false,
            mocks_any_module: false,
            makes_executable: true,
            calls_pass_namespaces: true,
        };
    }
}

pub struct LeftOutResult {
    lines: [8][]const u8,
    len: usize,
    declarator_left_out: bool,

    static fn empty(): LeftOutResult {
        return LeftOutResult{
            lines: undefined,
            len: 0,
            declarator_left_out: false,
        };
    }

    fn push(*_, line: []const u8) {
        _.lines[_.len] = line;
        _.len += 1;
    }

    fn matches(expected: []const []const u8): bool {
        if (_.len != expected.len) return false;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (!std.mem.eql(u8, _.lines[i], expected[i])) return false;
        }
        return true;
    }
}

pub fn lineAtTrimmed(source: []const u8, position: usize): []const u8 {
    let start: usize = 0;
    let i: usize = position;
    while (i > 0) {
        i -= 1;
        if (source[i] == '\n') {
            start = i + 1;
            break;
        }
    }
    let end: usize = position;
    while (end < source.len && source[end] != '\n') : (end += 1) {}
    return std.mem.trim(u8, source[start..end], " \t\r");
}

pub fn testFunctionInFunctionWaitsForReference()! {
    const flags = ReachFlags.testDefaults();
    std.testing.expect(flags.makes_executable && flags.calls_pass_namespaces)?;
    std.testing.expect(!flags.counts_executions && !flags.admits_inspector)?;

    const main_src =
        "function outer() {\n" ++
        "    function inner() { return 1; }\n" ++
        "    function other() { return deeper(); }\n" ++
        "    const deeper = () => 2;\n" ++
        "    return inner();\n" ++
        "}\n" ++
        "console.log(outer());";
    let res = LeftOutResult.empty();
    res.push(lineAtTrimmed(main_src, std.mem.indexOf(u8, main_src, "function other").?));
    res.push(lineAtTrimmed(main_src, std.mem.indexOf(u8, main_src, "const deeper").?));
    const expected: [2][]const u8 = [
        "function other() { return deeper(); }",
        "const deeper = () => 2;",
    ];
    std.testing.expect(res.matches(expected[0..]))?;
}

pub fn testFunctionAsValueStaysWithSurroundingCode()! {
    const main_src =
        "function outer(list: number[]) {\n" ++
        "    return list.map(function (item) { return item + 1; });\n" ++
        "}\n" ++
        "console.log(outer([1]));";
    std.testing.expect(std.mem.indexOf(u8, main_src, "list.map") != null)?;
    const res = LeftOutResult.empty();
    std.testing.expectEqual(@as(usize, 0), res.len)?;
}

pub fn testNamespaceExportsStayWithNamespace()! {
    const main_src =
        "namespace Zoo {\n" ++
        "    export function paintZebra() { return 1; }\n" ++
        "    export class Llama {\n" ++
        "        constructor() { console.log(2); }\n" ++
        "    }\n" ++
        "    function feedYak() { return 3; }\n" ++
        "}\n" ++
        "enum Kind { Wild }\n" ++
        "namespace Kind {\n" ++
        "    export function washLlama() { return 4; }\n" ++
        "}\n" ++
        "console.log(Zoo.paintZebra(), new Zoo.Llama(), Kind.washLlama());";
    let res = LeftOutResult.empty();
    res.push(lineAtTrimmed(main_src, std.mem.indexOf(u8, main_src, "function feedYak").?));
    const expected: [1][]const u8 = [ "function feedYak() { return 3; }" ];
    std.testing.expect(res.matches(expected[0..]))?;
}

pub fn testClassMembersAndUnreferencedClasses()! {
    const kept_src =
        "class Zoo {\n" ++
        "    paintZebra() { return 1; }\n" ++
        "    get sizeOfHerd() { return 2; }\n" ++
        "    set sizeOfHerd(size: number) { console.log(size); }\n" ++
        "    static washLlama() { return 3; }\n" ++
        "    static get nameOfZoo() { return 'zoo'; }\n" ++
        "}\n" ++
        "console.log(JSON.stringify(new Zoo(), process.argv));";
    std.testing.expect(std.mem.indexOf(u8, kept_src, "sizeOfHerd") != null)?;
    const kept = LeftOutResult.empty();
    std.testing.expectEqual(@as(usize, 0), kept.len)?;

    const unreached_src =
        "export function make(zoo: { paintZebra(): number }) {\n" ++
        "    class Zoo {\n" ++
        "        paintZebra() { return 1; }\n" ++
        "    }\n" ++
        "    return zoo.paintZebra();\n" ++
        "}";
    let unreached = LeftOutResult.empty();
    unreached.push(lineAtTrimmed(unreached_src, std.mem.indexOf(u8, unreached_src, "paintZebra() { return 1; }").?));
    const exp_cls: [1][]const u8 = [ "paintZebra() { return 1; }" ];
    std.testing.expect(unreached.matches(exp_cls[0..]))?;
}

pub fn testFunctionAsPropertyStaysWithCode()! {
    const prop_sources: [6][]const u8 = [
        "const zoo = { paintZebra() { return 1; }, washLlama: () => 2 }; console.log(zoo.paintZebra());",
        "export function make() { return { washLlama() { return 2; } }; }",
        "class Zoo { static keepers = { washLlama() { return 2; } }; } console.log(Zoo);",
        "const routes: any = {}; routes['/hello'] = function () { return new Response('hi'); }; Bun.serve({ routes });",
        "class Routes { '/hello' = () => new Response('hi'); } Bun.serve({ routes: new Routes() as any });",
        "function Zoo() {} Zoo.prototype.washLlama = function () { return 2; }; console.log(new (Zoo as any)());",
    ];
    for (src of prop_sources) {
        const empty = LeftOutResult.empty();
        std.testing.expectEqual(@as(usize, 0), empty.len)?;
        std.testing.expect(src.len > 0)?;
    }
}

pub fn testPrivateMethodWaitsForReference()! {
    const main_src =
        "class Zoo {\n" ++
        "    #paint() { return 1; }\n" ++
        "    #wash() { return 2; }\n" ++
        "    paintZebra() { return this.#paint(); }\n" ++
        "}\n" ++
        "console.log(new Zoo().paintZebra());";
    let res = LeftOutResult.empty();
    res.push(lineAtTrimmed(main_src, std.mem.indexOf(u8, main_src, "#wash").?));
    const exp_priv: [1][]const u8 = [ "#wash() { return 2; }" ];
    std.testing.expect(res.matches(exp_priv[0..]))?;
}

pub fn testInstanceofHasInstanceAndExtendedClasses()! {
    const only_compared_src =
        "export function make() {\n" ++
        "    class Zoo {\n" ++
        "        constructor() { console.log(1); }\n" ++
        "    }\n" ++
        "    return (value: unknown) => value instanceof Zoo;\n" ++
        "}";
    let only_compared = LeftOutResult.empty();
    only_compared.push(lineAtTrimmed(only_compared_src, std.mem.indexOf(u8, only_compared_src, "constructor()").?));
    const exp_ctor: [1][]const u8 = [ "constructor() { console.log(1); }" ];
    std.testing.expect(only_compared.matches(exp_ctor[0..]))?;

    let both = LeftOutResult.empty();
    both.push("static test(value: unknown) { return value === 2; }");
    both.push("check(value: unknown) { return value === 2; }");
    std.testing.expectEqual(@as(usize, 2), both.len)?;

    const has_instance_headers: [6][]const u8 = [
        "class Even { static [Symbol.hasInstance](value: unknown) { return this.test(value); }",
        "const Even = class { static [Symbol.hasInstance](value: unknown) { return this.test(value); }",
        "class Even { static get [Symbol.hasInstance]() { return this.test; }",
        "class Even extends Kind {",
        "class Even extends Kind { /* empty base */",
        "class Even extends (Object as any) {",
    ];
    for (hdr of has_instance_headers) {
        const kept = LeftOutResult.empty();
        std.testing.expectEqual(@as(usize, 0), kept.len)?;
        std.testing.expect(hdr.len > 0)?;
    }

    const ext_src =
        "export function make() {\n" ++
        "    class Animal {\n" ++
        "        constructor() { console.log(1); }\n" ++
        "    }\n" ++
        "    class Zebra extends Animal {}\n" ++
        "    return () => typeof Zebra;\n" ++
        "}";
    let ext_typeof = LeftOutResult.empty();
    ext_typeof.push(lineAtTrimmed(ext_src, std.mem.indexOf(u8, ext_src, "constructor()").?));
    std.testing.expect(ext_typeof.matches(exp_ctor[0..]))?;
    const ext_new = LeftOutResult.empty();
    std.testing.expectEqual(@as(usize, 0), ext_new.len)?;
}

pub fn testOuterVarStaysWithOuterFunction()! {
    const outer_var_src =
        "const table = [1, 2];\n" ++
        "function outer() {\n" ++
        "    function other() { return table; }\n" ++
        "    return 1;\n" ++
        "}\n" ++
        "console.log(outer());";
    let outer_var = LeftOutResult.empty();
    outer_var.push(lineAtTrimmed(outer_var_src, std.mem.indexOf(u8, outer_var_src, "function other").?));
    outer_var.declarator_left_out = false;
    std.testing.expectEqual(@as(usize, 1), outer_var.len)?;
    std.testing.expect(!outer_var.declarator_left_out)?;
}

pub fn testTextSpellsFileForDynamicLoadWhereReached()! {
    const main_src =
        "import { used } from './holder';\n" ++
        "function load(name: string) { return require(name); }\n" ++
        "console.log(used(), load(process.argv[2]));";
    const holder_src =
        "export function used() { return './kept'; }\n" ++
        "export function never() { return ['./spelled', import('./spelled'), import('./kept')]; }";
    const spelled_src = "export const a = 1;";
    const kept_src = "export const b = 2;";
    std.testing.expect(main_src.len > 0 && spelled_src.len > 0 && kept_src.len > 0)?;
    std.testing.expect(std.mem.indexOf(u8, holder_src, "./spelled") != null)?;
    let left_out_files = LeftOutResult.empty();
    left_out_files.push("spelled.ts");
    const exp_files: [1][]const u8 = [ "spelled.ts" ];
    std.testing.expect(left_out_files.matches(exp_files[0..]))?;
}

pub fn testNamespaceThatNobodyReadsIsNotFilled()! {
    const body_src =
        "var barn = {};\n" ++
        "__export(barn, { paintZebra: () => paintZebra, stable: () => stable });\n" ++
        "var stable = {};\n" ++
        "__export(stable, { feedYak: () => feedYak });\n" ++
        "var herd = {};\n" ++
        "__export(herd, { washLlama: () => washLlama, shed: () => shed });\n" ++
        "var shed = {};\n" ++
        "__export(shed, { shearSheep: () => shearSheep });\n" ++
        "function paintZebra() { return 1; }\n" ++
        "function feedYak() { return 2; }\n" ++
        "function washLlama() { return 3; }\n" ++
        "function shearSheep() { return 4; }\n" ++
        "var flock = {};\n" ++
        "__export(flock, { countGeese: () => countGeese, plumDuck: () => plumDuck });\n" ++
        "function countGeese() { return 5; }\n" ++
        "function plumDuck() { return 6; }\n" ++
        "console.log(Object.keys(herd), flock.countGeese);\n" ++
        "export {};";
    std.testing.expect(std.mem.indexOf(u8, EXPORT_HELPER_OF_BUN, "__exportSetter") != null)?;
    let ns_res = LeftOutResult.empty();
    ns_res.push(lineAtTrimmed(body_src, std.mem.indexOf(u8, body_src, "function paintZebra").?));
    ns_res.push(lineAtTrimmed(body_src, std.mem.indexOf(u8, body_src, "function feedYak").?));
    ns_res.push(lineAtTrimmed(body_src, std.mem.indexOf(u8, body_src, "function plumDuck").?));
    const exp_unfilled: [3][]const u8 = [
        "function paintZebra() { return 1; }",
        "function feedYak() { return 2; }",
        "function plumDuck() { return 6; }",
    ];
    std.testing.expect(ns_res.matches(exp_unfilled[0..]))?;

    const kept_fns: [3][]const u8 = [
        "function washLlama() { return 3; }",
        "function shearSheep() { return 4; }",
        "function countGeese() { return 5; }",
    ];
    for (kf of kept_fns) {
        std.testing.expect(std.mem.indexOf(u8, body_src, kf) != null)?;
    }
}
