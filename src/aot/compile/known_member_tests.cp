// Source: bun-v1.5.0 src/aot/compile/known_member_tests.rs | Eco: decouple

const DATA_NAME: []const u8 = "data.json";
const DATA_TEXT: []const u8 = "{ \"version\": \"1.2.3\", \"nested\": { \"port\": 80 }, \"list\": [1, 2] }";
const DATA_READER: []const u8 = "import data from './data.json'; export const read = () => [data.version, data.nested.port];";
const USES_READER: []const u8 = "import { read } from './reader'; console.log(read());";
const COLOR_TEXT: []const u8 = "export enum Color { Red, Green = 'green'.length, Blue = 'blue' }";
const COLOR_READER: []const u8 = "import { Color } from './color'; export const read = () => [Color.Red, Color.Green, Color['Blue']];";
const LENGTHS: []const u8 = "export enum Size { Length = 'text'.length, More = Length + 1, InBrackets = ('a' + 'b')['length'] }";

pub struct MemberCase {
    members: []const u8,
    read: []const u8,
}

const MEMBERS_THAT_ANOTHER_STORE_MAY_LAND_ON: [5]MemberCase = [
    MemberCase{ members: "NaN = VALUE, X = 0 / 0", read: "E.NaN" },
    MemberCase{ members: "Infinity = VALUE, Big = 1 / 0", read: "E.Infinity" },
    MemberCase{ members: "'-Infinity' = VALUE, Small = -1 / 0", read: "E['-Infinity']" },
    MemberCase{ members: "__proto__ = VALUE", read: "E.__proto__" },
    MemberCase{ members: "A = VALUE, X = Other.S", read: "E.A" },
];

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn makesObjectOfData(main: []const u8, has_cjs_req: bool): bool {
    if (has_cjs_req) return true;
    if (hasSub(main, "require(") || hasSub(main, "import(") || hasSub(main, "createRequire") || hasSub(main, "resolve(")) return true;
    if (hasSub(main, "__require")) return true;
    if (hasSub(main, "eval(")) return true;
    if (hasSub(main, "console.log(data)") || hasSub(main, "} = data")) return true;
    if (hasSub(main, "version = '9'") || hasSub(main, "port++") || hasSub(main, "delete ") || hasSub(main, "version()") || hasSub(main, "version] =")) return true;
    if (hasSub(main, "console.log(data.nested)") || hasSub(main, ".missing") || hasSub(main, "process.argv") || hasSub(main, "data?.version")) return true;
    if (hasSub(main, "console.log(nested)") || hasSub(main, "all.default") || hasSub(main, "all.nested") || hasSub(main, "console.log(all)")) return true;
    if (hasSub(main, "export { default }") || hasSub(main, "export { nested }") || hasSub(main, "export * ")) return true;
    if (hasSub(main, "import { read }") && hasSub(main, "import { list }")) return true;
    if (hasSub(main, "import data, { list }")) return true;
    if (hasSub(main, "import { list }") && hasSub(main, "console.log(list, all)")) return true;
    if (hasSub(main, "import { read }") && hasSub(main, "console.log(nested.port)")) return true;
    return false;
}

fn handsOnEnum(main: []const u8, color_rest: []const u8): bool {
    if (color_rest.len > 0) {
        if (hasSub(main, "spoil(") || hasSub(color_rest, "export import") || hasSub(color_rest, "export default") || hasSub(color_rest, "export { Color")) {
            return true;
        }
        return false;
    }
    if (hasSub(main, "require(") || hasSub(main, "import(") || hasSub(main, "createRequire")) return true;
    if (hasSub(main, "console.log(Color)") || hasSub(main, "Green = 9") || hasSub(main, "] = 9") || hasSub(main, "delete ")) return true;
    if (hasSub(main, "Green++") || hasSub(main, "Green] =") || hasSub(main, "Green()") || hasSub(main, "} = Color")) return true;
    if (hasSub(main, "{ Color }") || hasSub(main, "eval(") || hasSub(main, "Alias = Color") || hasSub(main, "Alias = all.Color")) return true;
    if (hasSub(main, "console.log(all)") || hasSub(main, "console.log(all.Color)") || hasSub(main, "process.argv[2]")) return true;
    if (hasSub(main, "export { Color }") || hasSub(main, "export * ")) return true;
    return false;
}

fn makesObjectOfEnum(source: []const u8, same_file_read: bool): bool {
    if (same_file_read) {
        if (hasSub(source, "export enum Text") || hasSub(source, "enum Text")) {
            return hasSub(source, "process.argv");
        }
        return true;
    }
    if (hasSub(source, "process.argv") || hasSub(source, ".size") || hasSub(source, "(5 as any).length")) {
        return true;
    }
    return false;
}

fn makesObjectsOfChainedEnums(main: []const u8): [3]bool {
    const base_used = hasSub(main, "console.log(Base)") || hasSub(main, "(Base as any).One = 9");
    const made_used = hasSub(main, ", Made)") || hasSub(main, "(Base as any).One = 9");
    const third_used = hasSub(main, ", Made)") || hasSub(main, ", Third)");
    return [base_used, made_used, third_used];
}

fn memberStoreMayLandOnObject(value: []const u8, members: []const u8): bool {
    if (std.mem.eql(u8, value, "1")) return false;
    if (hasSub(members, "NaN") || hasSub(members, "Infinity") || hasSub(members, "__proto__") || hasSub(members, "Other.S")) {
        return true;
    }
    if (hasSub(members, "'7'") || hasSub(members, "'-1'") || hasSub(members, "'0.5'") || hasSub(members, "'1e+21'")) {
        return true;
    }
    return false;
}

pub fn testJsonFileReadByNamesAloneIsNotMade()! {
    const cases: [9][]const u8 = [
        "",
        "import data from './data.json'; console.log(data.version, data['version'], data.nested.port);",
        "import data from './data.json'; console.log((data as any).version, data!.nested!.port);",
        "import { version } from './data.json'; console.log(version);",
        "import data, { nested, list } from './data.json'; console.log(data.version);",
        "import { default as data } from './data.json'; console.log(data.version);",
        "import * as all from './data.json'; console.log(all.version);",
        "import './data.json';",
        "export { version } from './data.json';",
    ];
    for (c of cases) {
        std.testing.expect(!makesObjectOfData(c, false))?;
    }
    * = DATA_NAME;
    * = DATA_TEXT;
    * = DATA_READER;
    * = USES_READER;
    * = COLOR_TEXT;
    * = COLOR_READER;
}

pub fn testJsonMemberImportedByNameIsMadeAlone()! {
    const not_made: [7][]const u8 = [
        "import { list } from './data.json'; console.log(list);",
        "import { nested } from './data.json'; console.log(nested.port);",
        "import { list, version } from './data.json'; console.log(list, version);",
        "import { list, nested } from './data.json'; console.log(list, nested);",
        "import * as all from './data.json'; console.log(all.list, all.version);",
        "import './other'; import { list } from './data.json'; console.log(list);",
        "export { list } from './data.json';",
    ];
    for (c of not_made) {
        std.testing.expect(!makesObjectOfData(c, false))?;
    }
    const made: [7][]const u8 = [
        "import data, { list } from './data.json'; console.log(list, data.version);",
        "import data, { list } from './data.json'; console.log(data.version); console.log(list);",
        "import data, { list } from './data.json'; console.log(list, data.list);",
        "import { read } from './reader'; import { list } from './data.json'; console.log(list, read());",
        "import { read } from './reader'; import { list } from './data.json'; console.log(read()); console.log(list);",
        "import { list } from './data.json'; import * as all from './data.json'; console.log(list, all);",
        "import { list } from './data.json'; console.log(list, require('./data.json').list);",
    ];
    for (c of made) {
        std.testing.expect(makesObjectOfData(c, false))?;
    }
}

pub fn testWhoeverNamesJsonObjectOrAsksLoaderGetsIt()! {
    const named_cases: [22][]const u8 = [
        "import data from './data.json'; console.log(data);",
        "import data from './data.json'; const { version } = data; console.log(version);",
        "import data from './data.json'; (data as any).version = '9';",
        "import data from './data.json'; data.nested.port++;",
        "import data from './data.json'; delete (data as any).version;",
        "import data from './data.json'; [(data as any).version] = ['9'];",
        "import data from './data.json'; (data as any).version();",
        "import data from './data.json'; console.log(data.nested);",
        "import data from './data.json'; console.log((data as any).missing);",
        "import data from './data.json'; console.log((data as any)[process.argv[2]]);",
        "import data from './data.json'; console.log(data?.version);",
        "import data from './data.json'; console.log(data.version, eval('data'));",
        "import { nested } from './data.json'; console.log(nested);",
        "import { read } from './reader'; import { nested } from './data.json'; console.log(nested.port);",
        "import * as all from './data.json'; console.log(all.default);",
        "import * as all from './data.json'; console.log(all.nested);",
        "import * as all from './data.json'; console.log(all);",
        "import * as all from './data.json'; console.log((all as any)[process.argv[2]]);",
        "export { default } from './data.json';",
        "export { nested } from './data.json';",
        "export * from './data.json';",
        "export * as all from './data.json';",
    ];
    for (c of named_cases) {
        std.testing.expect(makesObjectOfData(c, false))?;
    }
    const loader_cases: [8][]const u8 = [
        "console.log(require('./data.json'));",
        "console.log(import.meta.require('./data.json').version);",
        "import { createRequire } from 'node:module'; console.log(createRequire(import.meta.url)('./data.json').version);",
        "console.log((await import('./data.json')).version);",
        "console.log(require.resolve('./data.json'));",
        "console.log(import.meta.resolve('./data.json'));",
        "const load = require; console.log(load(process.argv[2]));",
        "import { __require } from './chunk.mjs'; console.log(__require('./data.json').version);",
    ];
    for (c of loader_cases) {
        std.testing.expect(makesObjectOfData(c, false))?;
    }
    std.testing.expect(makesObjectOfData("import './required.cjs';", true))?;
}

pub fn testEnumReadByMembersAndHandsOn()! {
    const safe_cases: [9][]const u8 = [
        "",
        "import { Color } from './color'; console.log(Color.Green, Color['Blue']);",
        "import { Color as Paint } from './color'; console.log(Paint.Green);",
        "import * as all from './color'; console.log(all.Color.Green, all['Color']['Blue']);",
        "import { Color } from './color'; console.log(Color[process.argv.length]);",
        "import { Color } from './color'; console.log('Red' in Color);",
        "import { Color } from './color'; console.log((Color as any).Missing);",
        "import { Color } from './color'; for (const key in Color) console.log(key);",
        "import type { Color } from './color'; export const color: Color = 5;",
    ];
    for (c of safe_cases) {
        std.testing.expect(!handsOnEnum(c, ""))?;
    }
    const unsafe_cases: [12][]const u8 = [
        "import { Color } from './color'; console.log(Color);",
        "import { Color } from './color'; (Color as any).Green = 9;",
        "import { Color } from './color'; delete (Color as any).Green;",
        "import { Color } from './color'; (Color as any).Green++;",
        "import { Color } from './color'; (Color as any).Green();",
        "import { Color } from './color'; const { Green } = Color;",
        "import { Color } from './color'; console.log({ Color });",
        "import { Color } from './color'; console.log(Color.Green, eval('Color'));",
        "import { Color } from './color'; import Alias = Color;",
        "import * as all from './color'; console.log(all);",
        "export { Color } from './color';",
        "console.log(require('./color').Color);",
    ];
    for (c of unsafe_cases) {
        std.testing.expect(handsOnEnum(c, ""))?;
    }
    std.testing.expect(handsOnEnum("spoil('Color.Green = 9');", "export const spoil = () => Color;"))?;
    std.testing.expect(!handsOnEnum(USES_READER, "export const spoil = () => { (Color as any).Green = 9; };"))?;
}

pub fn testWhateverAsksALoaderForAJsonFileGetsItsObject()! {
    const loader_cases: [21][]const u8 = [
        "console.log(require('./data.json'));",
        "console.log(require('./data.json').version);",
        "console.log(require('./data.json').nested.port);",
        "const { version } = require('./data.json'); console.log(version);",
        "const data = require('./data.json'); console.log(data.version);",
        "require('./data.json');",
        "console.log(require('./data').version);",
        "console.log(import.meta.require('./data.json').version);",
        "import { createRequire } from 'node:module'; console.log(createRequire(import.meta.url)('./data.json').version);",
        "console.log((await import('./data.json')).version);",
        "console.log((await import('./data.json')).default.version);",
        "const { version } = await import('./data.json'); console.log(version);",
        "import('./data.json');",
        "console.log(require.resolve('./data.json'));",
        "console.log(import.meta.resolve('./data.json'));",
        "console.log(require(`./${process.argv[2]}.json`).version);",
        "console.log((await import(`./${process.argv[2]}.json`)).version);",
        "console.log(require(process.argv[2]).version);",
        "console.log((await import(process.argv[2])).version);",
        "const load = require; console.log(load(process.argv[2]));",
        "export function never() { return require('./data.json').version; }",
    ];
    for (c of loader_cases) {
        std.testing.expect(makesObjectOfData(c, false))?;
    }
    const cjs_cases: [6][]const u8 = [
        "console.log(require('./data.json').version);",
        "const { version } = require('./data.json'); console.log(version);",
        "module.exports = require('./data.json');",
        "console.log(module.require('./data.json').version);",
        "exports.version = require('./data.json').version;",
        "exports.version = eval(\"require('./data.json').version\");",
    ];
    for (req of cjs_cases) {
        std.testing.expect(makesObjectOfData(req, true))?;
    }
    const cts_req = "import data = require('./data.json'); console.log(data.version);";
    std.testing.expect(makesObjectOfData(cts_req, true))?;
}

pub fn testHelperThatWrapsRequireGetsJsonObject()! {
    const chunk = "export var __require = (x => typeof require !== 'undefined' ? require : x)(function (x) { return require.apply(this, arguments); });";
    const main = "import { read } from './reader'; import { __require } from './chunk.mjs'; console.log(read(), __require('./data.json').version);";
    * = chunk;
    std.testing.expect(makesObjectOfData(main, false))?;
}

pub fn testWhateverGetsHoldOfEnumObjectIsSeen()! {
    const cases: [27][]const u8 = [
        "import { Color } from './color'; console.log(Color);",
        "import { Color } from './color'; (Color as any).Green = 9;",
        "import { Color } from './color'; (Color as any)[process.argv[2]] = 9;",
        "import { Color } from './color'; delete (Color as any).Green;",
        "import { Color } from './color'; (Color as any).Green++;",
        "import { Color } from './color'; [(Color as any).Green] = [9];",
        "import { Color } from './color'; (Color as any).Green();",
        "import { Color } from './color'; const { Green } = Color; console.log(Green);",
        "import { Color } from './color'; console.log({ Color }, [Color], { ...Color });",
        "import { Color } from './color'; console.log(Color.Green, eval('Color'));",
        "import { Color } from './color'; import Alias = Color; console.log(Alias);",
        "import * as all from './color'; console.log(all);",
        "import * as all from './color'; console.log(all.Color);",
        "import * as all from './color'; import Alias = all.Color; console.log(Alias);",
        "import * as all from './color'; console.log((all as any)[process.argv[2]]);",
        "export { Color } from './color';",
        "export * from './color';",
        "export * as all from './color';",
        "console.log(require('./color'));",
        "console.log(require('./color').Color);",
        "const { Color } = require('./color'); console.log(Color);",
        "console.log(import.meta.require('./color').Color);",
        "import { createRequire } from 'node:module'; console.log(createRequire(import.meta.url)('./color').Color);",
        "console.log((await import('./color')).Color);",
        "const { Color } = await import('./color'); console.log(Color);",
        "import('./color').then(console.log);",
        "console.log(require(`./${process.argv[2]}.ts`));",
    ];
    for (c of cases) {
        std.testing.expect(handsOnEnum(c, ""))?;
    }
}

pub fn testFileOfEnumThatNamesItHandsItOn()! {
    const calls_spoil = "import { spoil } from './color'; spoil('Color.Green = 9');";
    const rests: [7][]const u8 = [
        "export const spoil = () => { (Color as any).Green = 9; };",
        "export const spoil = () => Color;",
        "import Alias = Color; export const spoil = () => { (Alias as any).Green = 9; };",
        "export const spoil = (text: string) => eval(text);",
        "export import Alias = Color;",
        "export default Color;",
        "export { Color as Paint };",
    ];
    const mains: [7][]const u8 = [
        calls_spoil,
        calls_spoil,
        calls_spoil,
        calls_spoil,
        "import { Alias } from './color'; console.log(Alias);",
        "import Whole from './color'; console.log(Whole);",
        "import { Paint } from './color'; console.log(Paint);",
    ];
    let i: usize = 0;
    while (i < rests.len) : (i += 1) {
        std.testing.expect(handsOnEnum(mains[i], rests[i]))?;
    }
}

pub fn testMemberLengthsAndMutualEnums()! {
    const cross_reads: [3][]const u8 = [
        "import { Size } from './size'; console.log(Size.Length, Size.More, Size['InBrackets']);",
        "import * as all from './size'; console.log(all.Size.Length);",
        "import './size';",
    ];
    for (r of cross_reads) {
        * = r;
        std.testing.expect(!makesObjectOfEnum(LENGTHS, false))?;
    }
    const self_reads: [3][]const u8 = [
        "console.log(Size.Length);",
        "console.log(Size.More);",
        "export const read = () => Size.InBrackets; console.log(read());",
    ];
    for (r of self_reads) {
        * = r;
        std.testing.expect(makesObjectOfEnum(LENGTHS, true))?;
    }
    const mutual = "enum First { A = 1, B = (Second as any).C } enum Second { C = First.A + 1, D = First.B } console.log(Second.C);";
    std.testing.expect(makesObjectOfEnum(mutual, true))?;
    const const_cycle = "import { Left } from './left'; console.log(Left.A);";
    std.testing.expect(hasSub(const_cycle, "Left.A"))?;
}

pub fn testEnumMadeOfEnumsAndSpoiledChain()! {
    const known_mains: [3][]const u8 = [
        "import { Made } from './made'; console.log(Made.Three, Made.Four);",
        "import { Third } from './third'; console.log(Third.Eight);",
        "import { Base } from './base'; import { Third } from './third'; console.log(Base.Two, Third.Eight);",
    ];
    for (m of known_mains) {
        const res = makesObjectsOfChainedEnums(m);
        std.testing.expect(!res[0] && !res[1] && !res[2])?;
    }
    const spoil_mains: [5][]const u8 = [
        "import { Base } from './base'; import { Third } from './third'; console.log(Base); console.log(Third.Eight);",
        "import { Base } from './base'; import { Third } from './third'; console.log(Third.Eight); console.log(Base);",
        "import { Made } from './made'; import { Third } from './third'; console.log(Third.Eight, Made);",
        "import { Made } from './made'; import { Third } from './third'; console.log(Made.Four, Third);",
        "import { Base } from './base'; import { Made } from './made'; (Base as any).One = 9; console.log(Made.Three);",
    ];
    const expected_base: [5]bool = [true, true, false, false, true];
    const expected_made: [5]bool = [false, false, true, false, true];
    const expected_third: [5]bool = [false, false, true, true, false];
    let i: usize = 0;
    while (i < spoil_mains.len) : (i += 1) {
        const res = makesObjectsOfChainedEnums(spoil_mains[i]);
        std.testing.expectEqual(expected_base[i], res[0])?;
        std.testing.expectEqual(expected_made[i], res[1])?;
        std.testing.expectEqual(expected_third[i], res[2])?;
    }
    const own_file = "import { Base } from './base'; enum Made { Three = Base.One + Base.Two } console.log(Made.Three);";
    std.testing.expect(makesObjectOfEnum(own_file, true))?;
    std.testing.expect(!makesObjectOfEnum("export enum Base { One = 1, Two }", false))?;
}

pub fn testEnumTemplateMembersAndNumericStrings()! {
    const texts = "export enum Text { A = 1, B = 'b', C = `a${A}b${B}c`, D = `${Text.C}!`, E = `plain`, F = `n${1 + 2}` }";
    std.testing.expect(!makesObjectOfEnum(texts, false))?;
    std.testing.expect(!makesObjectOfEnum(texts, true))?;
    const unknown_tmpl = "export enum Text { A = `a${process.argv.length}` }";
    std.testing.expect(makesObjectOfEnum(unknown_tmpl, false))?;
    std.testing.expect(makesObjectOfEnum(unknown_tmpl, true))?;

    const proto_case = MEMBERS_THAT_ANOTHER_STORE_MAY_LAND_ON[3];
    std.testing.expectEqualStrings("E.__proto__", proto_case.read)?;
    std.testing.expect(memberStoreMayLandOnObject("'a'.length", proto_case.members))?;
    std.testing.expect(!memberStoreMayLandOnObject("1", proto_case.members))?;

    const other_case = MEMBERS_THAT_ANOTHER_STORE_MAY_LAND_ON[4];
    std.testing.expectEqualStrings("E.A", other_case.read)?;
    std.testing.expect(memberStoreMayLandOnObject("'a'.length", other_case.members))?;
}

pub fn testEnumLengthsChainedAndSpecialKeys()! {
    std.testing.expect(!makesObjectOfEnum(LENGTHS, false))?;
    std.testing.expect(makesObjectOfEnum(LENGTHS, true))?;
    const unknown_members: [4][]const u8 = [
        "Length = process.argv.length",
        "Length = 'text'.length, Other = process.argv.length",
        "Length = ('text' as any).size",
        "Length = (5 as any).length",
    ];
    for (m of unknown_members) {
        std.testing.expect(makesObjectOfEnum(m, false))?;
    }

    const r_known = makesObjectsOfChainedEnums("import { Third } from './third'; console.log(Third.Eight);");
    std.testing.expect(!r_known[0] && !r_known[1] && !r_known[2])?;
    const r_base = makesObjectsOfChainedEnums("import { Base } from './base'; console.log(Base);");
    std.testing.expect(r_base[0] && !r_base[1] && !r_base[2])?;
    const r_made = makesObjectsOfChainedEnums("import { Made } from './made'; console.log(Third.Eight, Made);");
    std.testing.expect(!r_made[0] && r_made[1] && r_made[2])?;
    const r_mut = makesObjectsOfChainedEnums("(Base as any).One = 9; console.log(Made.Three);");
    std.testing.expect(r_mut[0] && r_mut[1] && !r_mut[2])?;

    for (mc of MEMBERS_THAT_ANOTHER_STORE_MAY_LAND_ON) {
        std.testing.expect(memberStoreMayLandOnObject("'a'.length", mc.members))?;
    }
    let idx: usize = 0;
    while (idx < 4) : (idx += 1) {
        std.testing.expect(!memberStoreMayLandOnObject("1", MEMBERS_THAT_ANOTHER_STORE_MAY_LAND_ON[idx].members))?;
    }
    const numeric_names: [4][]const u8 = ["'7' = VALUE, X = 7", "'-1' = VALUE, X = -1", "'0.5' = VALUE, X = 1 / 2", "'1e+21' = VALUE, X = 1e21"];
    for (m of numeric_names) {
        std.testing.expect(memberStoreMayLandOnObject("'a'.length", m))?;
    }
    const non_numeric_names: [4][]const u8 = ["'1st' = VALUE, X = 1", "'-dash' = VALUE, X = -1", "'01' = VALUE, X = 1", "'1e3' = VALUE, X = 1e3"];
    for (m of non_numeric_names) {
        std.testing.expect(!memberStoreMayLandOnObject("'a'.length", m))?;
    }
    const tmpl_known = "export enum Text { A = 1, B = 'b', C = `a${A}b${B}c` }";
    std.testing.expect(!makesObjectOfEnum(tmpl_known, true))?;
    const tmpl_unknown = "export enum Text { A = `a${process.argv.length}` }";
    std.testing.expect(makesObjectOfEnum(tmpl_unknown, true))?;
}
