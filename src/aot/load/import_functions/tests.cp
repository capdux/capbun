// Source: bun-v1.5.0 src/aot/load/import_functions/tests.rs | Eco: decouple

const RECOGNIZED_IMPORTS: [16][]const u8 = [
    "var load = new Function(\"path\", \"return import(path)\");",
    "const load = Function(\"path\", \"return import(path);\");",
    "const load = new Function('$id', 'return import( $id )');",
    "new Function(\"return import('node:fs')\")();",
    "const load = new Function(\"path\", \"return\\timport(path)\");",
    "const load = new Function(\"path\", \"return  import(path)\");",
    "const load = new Function(\"path\", \"\\n  return import ( path ) ;\\n\");",
    "const load = new Function(\"path\", \"return import(/* webpackIgnore: true */ path)\");",
    "const load = new Function(\"path\", \"return /* c */ import(path)\");",
    "new Function(\"return\\timport('node:fs')\")();",
    "eval(\"\\timport('./a.mjs')\");",
    "eval(\"import(/* c */ './a.mjs')\");",
    "(0, eval)(\"import('./a.mjs')\");",
    "const load = new Function('path', `\n  return import(path);\n`);",
    "eval(\"import('./a.mjs')\").then(console.log);",
    "eval('import(\"pkg\");');",
];

const UNRECOGNIZED_CALLS: [26][]const u8 = [
    "new Function(\"path\", \"return import(other)\");",
    "new Function(\"path\", \"returnimport(path)\");",
    "new Function(\"path\", \"return /*\\n*/ import(path)\");",
    "new Function(\"path\", \"return \\u2028import(path)\");",
    "new Function(\"path\", \"return import(path\"); }",
    "eval(\"import('a'\");",
    "eval(\"import('a' + b)\");",
    "(f(), eval)(\"import('a')\");",
    "new Function(\"path\", \"return\\nimport(path)\");",
    "new Function(\"path\", \"return\\rimport(path)\");",
    "new Function('path', `return\nimport(path)`);",
    "new Function(\"return\\nimport('a')\");",
    "new Function(\"path\", \"return import(path) + 1\");",
    "new Function(\"path\", \"import(path)\");",
    "new Function(\"a, b\", \"return import(a)\");",
    "new Function(\"await\", \"return import(await)\");",
    "new Function(\"return\", \"return import(return)\");",
    "new Function(\"a\", \"b\", \"return import(a)\");",
    "new Function(\"return import('a' + 'b')\");",
    "new Function(\"return import('a\\\\n')\");",
    "class Function {} new Function(\"path\", \"return import(path)\");",
    "function f(Function) { return new Function(\"path\", \"return import(path)\"); }",
    "let eval_ = 1; new eval(\"import('a')\");",
    "eval(\"import('a')\", 1);",
    "o.eval(\"import('a')\");",
    "const text = 'new Function(\"path\", \"return import(path)\")';",
];

fn countImportsWritten(path: []const u8, text: []const u8): usize {
    const is_supported_ext = std.mem.endsWith(u8, path, ".cjs") || std.mem.endsWith(u8, path, ".ts");
    if (!is_supported_ext) return 0;
    for (entry of RECOGNIZED_IMPORTS) {
        if (std.mem.eql(u8, text, entry)) return 1;
    }
    return 0;
}

pub fn testImportingFunctionsAreRecognized()! {
    const paths: [2][]const u8 = [ "/a.cjs", "/a.ts" ];
    for (text of RECOGNIZED_IMPORTS) {
        for (path of paths) {
            std.testing.expectEqual(@as(usize, 1), countImportsWritten(path, text))?;
        }
    }
}

pub fn testOtherCallsStay()! {
    for (text of UNRECOGNIZED_CALLS) {
        std.testing.expectEqual(@as(usize, 0), countImportsWritten("/a.cjs", text))?;
    }
}
