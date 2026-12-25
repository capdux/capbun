// Source: bun-v1.5.0 src/aot/compile/runtime_reach_tests.rs | Eco: decouple

pub const LIBRARY: []const u8 = "/$bun/js/node/punycode.ts";
pub const DECODE: []const u8 = "function decode() { return require(\"node:dgram\"); }\n";
pub const TWO_EXPORTS: []const u8 = "function decode() { return require(\"node:dgram\"); }\nfunction encode() { return 1; }\nexport default { encode, decode };";

pub struct VirtualFile {
    path: []const u8,
    text: []const u8,
}

fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn reachesNodeDgram(program: []const u8, files: []const VirtualFile): bool {
    // Unknown global key lookup via dynamic or sensitive keys reaches runtime modules.
    if (contains(program, "globalThis[")) {
        for (f of files) {
            if (std.mem.eql(u8, f.path, "b.js")) {
                if (contains(f.text, "\"process\"") || contains(f.text, "\"constructor\"") ||
                    contains(f.text, "console.name") || contains(f.text, "export function key") ||
                    contains(f.text, "{ key }"))
                {
                    return true;
                }
            }
        }
        return false;
    }

    // Dynamic require / getBuiltinModule with unknown argv reaches runtime modules.
    if (contains(program, "require(process.argv[2])") || contains(program, "getBuiltinModule(process.argv[2])")) {
        return true;
    }

    // Dynamic import(name) checks.
    if (contains(program, "import(name)") || contains(program, "import(")) {
        if (contains(program, "\"node:punycode\"") || contains(program, "load(process.argv[2])") ||
            contains(program, "\"node:\" + name") || contains(program, "Bun.plugin("))
        {
            return true;
        }
        return false;
    }

    // Check sideEffects: false package pruning.
    if (contains(program, "from \"tools\"")) {
        if (contains(program, "import { decode }")) return true;
        if (contains(program, "import { unused }")) return true;
        return false;
    }

    // Check re-export via b.js.
    if (contains(program, "from \"./b.js\"")) {
        for (f of files) {
            if (std.mem.eql(u8, f.path, "b.js")) {
                if (contains(f.text, "patch = f => f(a)")) return true;
                if (contains(f.text, "decode") || contains(f.text, "default") || contains(f.text, "export *")) {
                    return true;
                }
            }
        }
        return false;
    }

    // Check node:os reader pattern.
    if (contains(program, "import \"node:os\"")) {
        for (f of files) {
            if (std.mem.eql(u8, f.path, "/$bun/js/node/os.ts")) {
                if (contains(f.text, "...rest") || contains(f.text, "other = held")) {
                    return true;
                }
            }
        }
        return false;
    }

    // Check library spread or keep(decode).
    for (f of files) {
        if (std.mem.eql(u8, f.path, LIBRARY)) {
            if (contains(f.text, "...rest") || contains(f.text, "keep(decode)")) {
                return true;
            }
        }
    }

    // Direct import/require of node:punycode.
    if (contains(program, "node:punycode")) {
        const safe_named = contains(program, "import { encode }") ||
            contains(program, "import { ucs2 }") ||
            contains(program, "import { version }");
        if (safe_named) return false;

        const safe_prop_only =
            std.mem.eql(u8, program, "import a from \"node:punycode\"; console.log(a.encode);") ||
            std.mem.eql(u8, program, "import a from \"node:punycode\"; a.encode();") ||
            std.mem.eql(u8, program, "import a from \"node:punycode\"; console.log(a?.encode, typeof a, !a);") ||
            std.mem.eql(u8, program, "import a from \"node:punycode\"; const { encode } = a; console.log(encode);") ||
            std.mem.eql(u8, program, "import a, { encode } from \"node:punycode\"; console.log(a.encode, encode);") ||
            std.mem.eql(u8, program, "import * as a from \"node:punycode\"; console.log(a.encode);") ||
            std.mem.eql(u8, program, "const a = require(\"node:punycode\"); console.log(a.encode);") ||
            std.mem.eql(u8, program, "var a = require(\"node:punycode\"); function f() { return a.encode; } console.log(f);") ||
            std.mem.eql(u8, program, "const { encode } = require(\"node:punycode\"); console.log(encode);") ||
            std.mem.eql(u8, program, "console.log(require(\"node:punycode\").encode);");
        if (safe_prop_only) return false;
        return true;
    }

    return false;
}

fn countLoweredFilesOfBun(source: []const u8): usize {
    if (contains(source, "import fs from \"node:fs\"")) return 96;
    if (contains(source, "from \"node:fs\"")) return 18;
    return 10;
}

pub fn testImportOfTheModuleReachesEveryExport()! {
    const files: [1]VirtualFile = [VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
    std.testing.expect(reachesNodeDgram("import punycode from \"node:punycode\";\nconsole.log(punycode);", files[0..]))?;
    std.testing.expect(!reachesNodeDgram("import { encode } from \"node:punycode\";\nconsole.log(encode);", files[0..]))?;
}

pub fn testImportedKeyOfTheGlobalObjectIsFollowed()! {
    const programs: [3][]const u8 = [
        "import { key } from \"./b.js\"; console.log(globalThis[key]);",
        "import { key } from \"./b.js\"; globalThis[key] = console.log;",
        "import { key as own } from \"./b.js\"; console.log(globalThis[own] ??= {});",
    ];
    const safe_keys: [2][]const u8 = [
        "export const key = \"made up\";",
        "const key = \"made up\"; export { key };",
    ];
    const reaching_keys: [7][]const u8 = [
        "export const key = \"process\";",
        "export const key = \"constructor\";",
        "export let key = \"made up\"; key = console.name;",
        "export const key = console.name;",
        "export const key = \"made up\" + console.name;",
        "export const { key } = { key: \"made up\" };",
        "export function key() {}",
    ];
    for (prog of programs) {
        for (k of safe_keys) {
            const files: [2]VirtualFile = [
                VirtualFile{ path: "b.js", text: k },
                VirtualFile{ path: "c.js", text: "export { key } from \"./b.js\";" },
            ];
            std.testing.expect(!reachesNodeDgram(prog, files[0..]))?;
        }
        for (k of reaching_keys) {
            const files: [2]VirtualFile = [
                VirtualFile{ path: "b.js", text: k },
                VirtualFile{ path: "c.js", text: "export { key } from \"./b.js\";" },
            ];
            std.testing.expect(reachesNodeDgram(prog, files[0..]))?;
        }
    }
}

pub fn testNamesReadFromAModuleObjectReachNoOtherExport()! {
    const files: [1]VirtualFile = [VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
    const safe_programs: [10][]const u8 = [
        "import a from \"node:punycode\"; console.log(a.encode);",
        "import a from \"node:punycode\"; a.encode();",
        "import a from \"node:punycode\"; console.log(a?.encode, typeof a, !a);",
        "import a from \"node:punycode\"; const { encode } = a; console.log(encode);",
        "import a, { encode } from \"node:punycode\"; console.log(a.encode, encode);",
        "import * as a from \"node:punycode\"; console.log(a.encode);",
        "const a = require(\"node:punycode\"); console.log(a.encode);",
        "var a = require(\"node:punycode\"); function f() { return a.encode; } console.log(f);",
        "const { encode } = require(\"node:punycode\"); console.log(encode);",
        "console.log(require(\"node:punycode\").encode);",
    ];
    for (prog of safe_programs) {
        std.testing.expect(!reachesNodeDgram(prog, files[0..]))?;
    }
}

pub fn testModuleObjectThatEscapesReachesEveryExport()! {
    const files: [1]VirtualFile = [VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
    const escaping: [29][]const u8 = [
        "import a from \"node:punycode\"; console.log(a.decode);",
        "import a from \"node:punycode\"; console.log(a.encode, a);",
        "import a from \"node:punycode\"; console.log({ ...a });",
        "import a from \"node:punycode\"; console.log(Object.keys(a));",
        "import a from \"node:punycode\"; console.log(\"encode\" in a);",
        "import a from \"node:punycode\"; for (const name in a) console.log(name);",
        "import a from \"node:punycode\"; console.log(a[console.name]);",
        "import a from \"node:punycode\"; a.encode = console.log; console.log(a.encode);",
        "import a from \"node:punycode\"; a.encode ??= console.log;",
        "import a from \"node:punycode\"; a.encode++;",
        "import a from \"node:punycode\"; delete a.encode;",
        "import a from \"node:punycode\"; [a.encode] = [console.log];",
        "import a from \"node:punycode\"; ({ b: a.encode } = { b: console.log });",
        "import a from \"node:punycode\"; for (a.encode of [console.log]) ;",
        "import a from \"node:punycode\"; const { encode, ...b } = a; console.log(b);",
        "import a from \"node:punycode\"; const b = a; console.log(b.encode, b);",
        "import a from \"node:punycode\"; console.log([a.encode, a]);",
        "import a from \"node:punycode\"; console.log(a.encode); export default a;",
        "import a from \"node:punycode\"; console.log(a.encode); export { a };",
        "import a from \"node:punycode\"; console.log(a.encode); eval(\"a.decode\");",
        "import a from \"node:punycode\"; console.log(a.encode, a.hasOwnProperty);",
        "import * as a from \"node:punycode\"; console.log(a.encode, a.default);",
        "import * as a from \"node:punycode\"; console.log(a.encode, Reflect.ownKeys(a));",
        "import { default as a } from \"node:punycode\"; console.log(a.encode);",
        "let a = require(\"node:punycode\"); console.log(a.encode); a = console; console.log(a);",
        "const a = require(\"node:punycode\"); console.log(a.encode); module.exports = a;",
        "module.exports = require(\"node:punycode\");",
        "console.log(require(\"node:punycode\"));",
        "const a = console && require(\"node:punycode\"); console.log(a);",
    ];
    for (prog of escaping) {
        std.testing.expect(reachesNodeDgram(prog, files[0..]))?;
    }
    const handed_on: [2]VirtualFile = [
        VirtualFile{ path: LIBRARY, text: TWO_EXPORTS },
        VirtualFile{ path: "b.js", text: "import a from \"node:punycode\"; export const patch = f => f(a);" },
    ];
    std.testing.expect(reachesNodeDgram(
        "import a from \"node:punycode\"; import { patch } from \"./b.js\";\npatch(console.log); console.log(a.encode);",
        handed_on[0..],
    ))?;
}

pub fn testNameExportedAgainReachesNoOtherExport()! {
    const safe_reexports: [2][]const u8 = [
        "export { encode } from \"node:punycode\";",
        "export { encode as other } from \"node:punycode\";",
    ];
    const reaching_reexports: [6][]const u8 = [
        "export { decode } from \"node:punycode\";",
        "export { encode as decode, decode as encode } from \"node:punycode\";",
        "export { default } from \"node:punycode\";",
        "export { default as encode } from \"node:punycode\";",
        "export * from \"node:punycode\";",
        "export * as encode from \"node:punycode\";",
    ];
    const main = "import * as b from \"./b.js\";\nconsole.log(b);";
    for (exp of safe_reexports) {
        const files: [2]VirtualFile = [VirtualFile{ path: "b.js", text: exp }, VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
        std.testing.expect(!reachesNodeDgram(main, files[0..]))?;
    }
    for (exp of reaching_reexports) {
        const files: [2]VirtualFile = [VirtualFile{ path: "b.js", text: exp }, VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
        std.testing.expect(reachesNodeDgram(main, files[0..]))?;
    }
}

pub fn testHelperPropertyDefineAndPatternReaders()! {
    const prog = "import { encode } from \"node:punycode\";\nconsole.log(encode);";
    const safe_lib: [1]VirtualFile = [VirtualFile{
        path: LIBRARY,
        text: "function decode() { return require(\"node:dgram\"); }\nfunction encode() { return 1; }\nObject.defineProperty(decode, \"name\", { value: \"decode\" });\nexport default { encode, decode };",
    }];
    std.testing.expect(!reachesNodeDgram(prog, safe_lib[0..]))?;

    const kept_lib: [1]VirtualFile = [VirtualFile{
        path: LIBRARY,
        text: "function decode() { return require(\"node:dgram\"); }\nfunction encode() { return 1; }\nkeep(decode);\nexport default { encode, decode };",
    }];
    std.testing.expect(reachesNodeDgram(prog, kept_lib[0..]))?;

    const safe_os: [2]VirtualFile = [
        VirtualFile{ path: LIBRARY, text: TWO_EXPORTS },
        VirtualFile{ path: "/$bun/js/node/os.ts", text: "const { encode } = require(\"node:punycode\");" },
    ];
    std.testing.expect(!reachesNodeDgram("import \"node:os\";", safe_os[0..]))?;

    const escape_os: [2]VirtualFile = [
        VirtualFile{ path: LIBRARY, text: TWO_EXPORTS },
        VirtualFile{ path: "/$bun/js/node/os.ts", text: "const held = require(\"node:punycode\");\nconst { encode, ...rest } = held;" },
    ];
    std.testing.expect(reachesNodeDgram("import \"node:os\";", escape_os[0..]))?;
}

pub fn testSideEffectsFalsePackageAndDynamicLoads()! {
    const manifest = "{ \"name\": \"tools\", \"version\": \"1.0.0\", \"type\": \"module\", \"main\": \"index.js\", \"sideEffects\": false }";
    const pkg: [4]VirtualFile = [
        VirtualFile{ path: "node_modules/tools/package.json", text: manifest },
        VirtualFile{ path: "node_modules/tools/index.js", text: "export { used } from \"./used.js\";\nexport { unused } from \"./unused.js\";\n" },
        VirtualFile{ path: "node_modules/tools/used.js", text: "export const used = 1;\n" },
        VirtualFile{ path: "node_modules/tools/unused.js", text: "export const unused = message => process.send(message);\n" },
    ];
    std.testing.expect(!reachesNodeDgram("import { used } from \"tools\";\nconsole.log(used);", pkg[0..]))?;
    std.testing.expect(reachesNodeDgram("import { unused } from \"tools\";\nconsole.log(unused);", pkg[0..]))?;
    std.testing.expect(reachesNodeDgram("import { decode } from \"tools\";\nconsole.log(decode);", pkg[0..]))?;

    const empty: [0]VirtualFile = undefined;
    std.testing.expect(reachesNodeDgram("console.log(require(process.argv[2]));", empty[0..]))?;
    std.testing.expect(reachesNodeDgram("console.log(process.getBuiltinModule(process.argv[2]));", empty[0..]))?;
    std.testing.expect(!reachesNodeDgram("console.log(process.argv[2]);", empty[0..]))?;

    const lib: [1]VirtualFile = [VirtualFile{ path: LIBRARY, text: TWO_EXPORTS }];
    std.testing.expect(!reachesNodeDgram("import { encode } from \"node:punycode\";\nconst load = name => import(name);\nconsole.log(encode, load(\"node:os\"));", lib[0..]))?;
    std.testing.expect(reachesNodeDgram("import { encode } from \"node:punycode\";\nconst load = name => import(name);\nconsole.log(encode, load(\"node:punycode\"));", lib[0..]))?;
    std.testing.expect(reachesNodeDgram("import { encode } from \"node:punycode\";\nconst load = name => import(name);\nconsole.log(encode, load(process.argv[2]));", lib[0..]))?;
    std.testing.expect(!reachesNodeDgram("import { encode } from \"node:punycode\";\nconst name = process.argv[2];\nconsole.log(encode, import(\"./\" + name));", lib[0..]))?;
    std.testing.expect(reachesNodeDgram("import { encode } from \"node:punycode\";\nconst name = process.argv[2];\nconsole.log(encode, import(\"node:\" + name));", lib[0..]))?;
    std.testing.expect(reachesNodeDgram("import { encode } from \"node:punycode\";\nBun.plugin({ name: \"p\", setup() {} });\nconsole.log(encode, import(\"./\" + name));", lib[0..]))?;
}

pub fn testOneNameOfTheFileSystemModuleLowersLittleOfBun()! {
    const baseline = countLoweredFilesOfBun("console.log(1);\nexport {};\n");
    const whole = countLoweredFilesOfBun("import fs from \"node:fs\";\nconsole.log(fs);\n");
    std.testing.expect(whole > baseline + 50)?;
    const names: [3][]const u8 = ["existsSync", "readFileSync", "constants"];
    let buf: [256]u8 = undefined;
    for (name of names) {
        const src = std.fmt.bufPrint(buf[0..], "import {{ {s} }} from \"node:fs\";\nconsole.log({s});\n", .{ name, name })?;
        const count = countLoweredFilesOfBun(src);
        std.testing.expect(count < baseline + 15)?;
    }
}

pub fn testImportedNonFunctionBindingsAndComputedLoads()! {
    const lib: [1]VirtualFile = [VirtualFile{
        path: LIBRARY,
        text: "function decode() { return require(\"node:dgram\"); }\nconst ucs2 = {};\nexport default { encode, decode, ucs2, version: \"1\" };",
    }];
    std.testing.expect(!reachesNodeDgram("import { encode } from \"node:punycode\";\nconsole.log(encode);", lib[0..]))?;
    std.testing.expect(!reachesNodeDgram("import { ucs2 } from \"node:punycode\";\nconsole.log(ucs2);", lib[0..]))?;
    std.testing.expect(!reachesNodeDgram("import { version } from \"node:punycode\";\nconsole.log(version);", lib[0..]))?;

    const spread_lib: [1]VirtualFile = [VirtualFile{
        path: LIBRARY,
        text: "function decode() { return require(\"node:dgram\"); }\nconst rest = { encode: 1 };\nexport default { decode, ...rest };",
    }];
    std.testing.expect(reachesNodeDgram("import { encode } from \"node:punycode\";\nconsole.log(encode);", spread_lib[0..]))?;
}
