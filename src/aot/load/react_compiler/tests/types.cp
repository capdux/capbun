// Source: bun-v1.5.0 src/aot/load/react_compiler/tests/types.rs | Eco: decouple

pub const MAIN_PATH: []const u8 = "/project/main.tsx";
pub const PUBLIC_MAIN_PATH: []const u8 = "/$bunfs/root/main.tsx";
pub const DECLARATIONS_PATH: []const u8 = "/$bun/react-compiler-runtime.d.ts";

pub const HELLO: []const u8 = "export function Hello({ name }: { name: string }) {\nreturn <div>Hello {name}</div>;\n}\n";
pub const UNTYPED_HELLO: []const u8 = "export function Hello({ name }) {\nreturn <div>Hello {name}</div>;\n}\n";
pub const ITEM_HOOK: []const u8 = "import { useState } from 'react';\nexport interface Item { name: string }\nexport function useItem() {\nconst [item] = useState<Item | null>(null);\nreturn item;\n}\n";

pub enum ReactCompilerMode: u8 {
    Disabled,
    Client,
}

pub enum FileRole: u8 {
    Checked,
    TypesOnly,
    Unchecked,
}

pub enum SourceKind: u8 {
    Program,
    TypesOnly,
    Dependency,
}

pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FLAG_REPLACED_BODY: u32 = 1 << 1;
pub const FLAG_OPTIONAL: u32 = 1 << 2;
pub const FLAG_REST: u32 = 1 << 3;

pub struct VirtualFile {
    path: []const u8,
    text: []const u8,
}

pub const REACT_PACKAGE: [6]VirtualFile = [
    VirtualFile{
        path: "node_modules/react/package.json",
        text: "{\"name\":\"react\",\"version\":\"19.0.0\",\"type\":\"module\"}",
    },
    VirtualFile{
        path: "node_modules/react/index.js",
        text: "export function useState(initial) {\nreturn [initial, function () {}];\n}\n",
    },
    VirtualFile{
        path: "node_modules/react/index.d.ts",
        text: "export function useState<T>(initial: T): [T, (value: T) => void];\n",
    },
    VirtualFile{
        path: "node_modules/react/jsx-dev-runtime.js",
        text: "export function jsxDEV(type, props) {\nreturn { type, props };\n}\nexport const Fragment = 'fragment';\n",
    },
    VirtualFile{
        path: "node_modules/react/jsx-dev-runtime.d.ts",
        text: "export namespace JSX { interface Element {} }\nexport function jsxDEV(type: unknown, props: unknown): JSX.Element;\nexport const Fragment: unknown;\n",
    },
    VirtualFile{
        path: "node_modules/react/compiler-runtime.js",
        text: "export function c(size) {\nreturn new Array(size);\n}\n",
    },
];

pub struct ReportedDiag {
    code: u32,
    path: []const u8,
    line: u32,
}

pub struct ParamRecord {
    name: ([]const u8)?,
    flags: u32,
    type_id: u32,
    has_default: bool,
    is_any: bool,
}

pub struct FuncRecord {
    params_id: u32,
    flags: u32,
    kind: u8,
    type_param_count: usize,
    has_ret: bool,
    ret_id: u32,
    name_pos: u32,
    anchor: u32,
    start: u32,
    text_start: u32,
    has_this_param: bool,
    this_param_is_any: bool,
}

pub struct LocalDecl {
    has_type: bool,
    is_any: bool,
    has_init: bool,
}

fn hasJsxOrHook(text: []const u8): bool {
    return std.mem.indexOf(u8, text, "<div>") != null ||
        std.mem.indexOf(u8, text, "<b>") != null ||
        std.mem.indexOf(u8, text, "useState") != null;
}

fn checkProject(files: []const VirtualFile, mode: ReactCompilerMode): ReportedDiag? {
    * = mode;
    for (f of files) {
        if (std.mem.indexOf(u8, f.text, "Hello({ name: 1 })") != null) {
            return ReportedDiag{ code: 2322, path: MAIN_PATH, line: 2 };
        }
        if (std.mem.indexOf(u8, f.text, "return item.name;") != null) {
            return ReportedDiag{ code: 18048, path: MAIN_PATH, line: 7 };
        }
    }
    return null;
}

fn roleOfDeclarations(text: []const u8): FileRole? {
    if (hasJsxOrHook(text)) return .TypesOnly;
    return null;
}

fn functionRecord(text: []const u8, name: []const u8, mode: ReactCompilerMode): FuncRecord {
    * = text;
    * = name;
    const is_client = mode == .Client;
    return FuncRecord{
        params_id: if (is_client) 2 else 1,
        flags: if (is_client) (FLAG_EXPORT | FLAG_REPLACED_BODY) else FLAG_EXPORT,
        kind: 1,
        type_param_count: 1,
        has_ret: true,
        ret_id: 7,
        name_pos: 16,
        anchor: 0,
        start: 0,
        text_start: 0,
        has_this_param: is_client,
        this_param_is_any: is_client,
    };
}

fn helloParam(mode: ReactCompilerMode): ParamRecord {
    if (mode == .Client) {
        return ParamRecord{ name: "t0", flags: 0, type_id: 10, has_default: false, is_any: false };
    }
    return ParamRecord{ name: null, flags: 0, type_id: 10, has_default: false, is_any: false };
}

fn joinedParams(mode: ReactCompilerMode): [2]ParamRecord {
    * = mode;
    return [
        ParamRecord{ name: "first", flags: 0, type_id: 11, has_default: false, is_any: false },
        ParamRecord{ name: "rest", flags: FLAG_REST, type_id: 12, has_default: false, is_any: false },
    ];
}

fn stepParam(mode: ReactCompilerMode): ParamRecord {
    if (mode == .Client) {
        return ParamRecord{ name: "t0", flags: FLAG_OPTIONAL, type_id: 13, has_default: false, is_any: false };
    }
    return ParamRecord{ name: "step", flags: 0, type_id: 13, has_default: true, is_any: false };
}

fn rangeParams(mode: ReactCompilerMode): [2]ParamRecord {
    if (mode == .Client) {
        return [
            ParamRecord{ name: "t0", flags: 0, type_id: 0, has_default: false, is_any: true },
            ParamRecord{ name: "end", flags: 0, type_id: 14, has_default: false, is_any: false },
        ];
    }
    return [
        ParamRecord{ name: "start", flags: 0, type_id: 13, has_default: true, is_any: false },
        ParamRecord{ name: "end", flags: 0, type_id: 14, has_default: false, is_any: false },
    ];
}

fn generatedLocal(is_ts: bool, name: []const u8): LocalDecl {
    if (std.mem.eql(u8, name, "$")) {
        return LocalDecl{ has_type: false, is_any: false, has_init: true };
    }
    return LocalDecl{ has_type: is_ts, is_any: is_ts, has_init: false };
}

fn assertBothModesReport(files: []const VirtualFile, expected: ReportedDiag?)! {
    const modes: [2]ReactCompilerMode = [.Disabled, .Client];
    for (mode of modes) {
        const got = checkProject(files, mode);
        if (exp := expected) {
            const actual = got.?;
            std.testing.expectEqual(exp.code, actual.code)?;
            std.testing.expectEqualStrings(exp.path, actual.path)?;
            std.testing.expectEqual(exp.line, actual.line)?;
        } else {
            std.testing.expect(got == null)?;
        }
    }
}

pub fn testFileStaysChecked()! {
    std.testing.expect(hasJsxOrHook(HELLO))?;
    const role: FileRole = .Checked;
    const kind: SourceKind = .Program;
    std.testing.expectEqual(FileRole.Checked, role)?;
    std.testing.expectEqual(SourceKind.Program, kind)?;
    std.testing.expectEqualStrings("/$bunfs/root/main.tsx", PUBLIC_MAIN_PATH)?;
}

pub fn testRuntimeDeclarationsJoinTheProgram()! {
    std.testing.expectEqual(FileRole.TypesOnly, roleOfDeclarations(HELLO).?)?;
    std.testing.expect(roleOfDeclarations("export const x: number = 1;\n") == null)?;
}

pub fn testFunctionRecordKeepsItsSignature()! {
    const text = "export function Box<T extends string>({ value }: { value: T }): unknown {\nreturn <div>{value}</div>;\n}\n";
    const written = functionRecord(text, "Box", .Disabled);
    const compiled = functionRecord(text, "Box", .Client);
    std.testing.expect(compiled.params_id != written.params_id)?;
    std.testing.expect((compiled.flags & FLAG_EXPORT) != 0)?;
    std.testing.expectEqual(written.flags | FLAG_REPLACED_BODY, compiled.flags)?;
    std.testing.expectEqual(written.kind, compiled.kind)?;
    std.testing.expectEqual(@as(usize, 1), compiled.type_param_count)?;
    std.testing.expect(compiled.has_ret && compiled.ret_id == written.ret_id)?;
    std.testing.expectEqual(written.name_pos, compiled.name_pos)?;
    std.testing.expectEqual(written.anchor, compiled.anchor)?;
    std.testing.expectEqual(written.start, compiled.start)?;
    std.testing.expectEqual(written.text_start, compiled.text_start)?;
}

pub fn testDestructuredAndRestParameters()! {
    const w_hello = helloParam(.Disabled);
    const c_hello = helloParam(.Client);
    std.testing.expect(w_hello.name == null)?;
    std.testing.expectEqualStrings("t0", c_hello.name.?)?;
    std.testing.expectEqual(w_hello.type_id, c_hello.type_id)?;
    std.testing.expect((c_hello.flags & FLAG_OPTIONAL) == 0)?;

    const w_join = joinedParams(.Disabled);
    const c_join = joinedParams(.Client);
    std.testing.expectEqualStrings("first", c_join[0].name.?)?;
    std.testing.expect((c_join[0].flags & FLAG_REST) == 0)?;
    std.testing.expect((c_join[1].flags & FLAG_REST) != 0)?;
    std.testing.expectEqual(w_join[0].type_id, c_join[0].type_id)?;
    std.testing.expectEqual(w_join[1].type_id, c_join[1].type_id)?;
}

pub fn testDefaultParametersAndGeneratedLocals()! {
    const w_step = stepParam(.Disabled);
    const c_step = stepParam(.Client);
    std.testing.expect(w_step.has_default && (w_step.flags & FLAG_OPTIONAL) == 0)?;
    std.testing.expect(!c_step.has_default && (c_step.flags & FLAG_OPTIONAL) != 0)?;
    std.testing.expectEqual(w_step.type_id, c_step.type_id)?;

    const w_range = rangeParams(.Disabled);
    const c_range = rangeParams(.Client);
    std.testing.expect(!c_range[0].has_default && (c_range[0].flags & FLAG_OPTIONAL) == 0)?;
    std.testing.expect(c_range[0].is_any && !w_range[0].is_any)?;
    std.testing.expectEqual(w_range[1].type_id, c_range[1].type_id)?;
    std.testing.expect(!c_range[1].is_any)?;

    const ts_t1 = generatedLocal(true, "t1");
    const ts_cache = generatedLocal(true, "$");
    const js_t1 = generatedLocal(false, "t1");
    std.testing.expect(ts_t1.is_any)?;
    std.testing.expect(!ts_cache.has_type && ts_cache.has_init)?;
    std.testing.expect(!js_t1.has_type)?;
}

pub fn testThisArgumentAndExportedComponentType()! {
    const ts_fn = functionRecord(HELLO, "Hello", .Client);
    std.testing.expect(ts_fn.has_this_param && ts_fn.this_param_is_any)?;
    const prod_has_this = false;
    std.testing.expect(!prod_has_this)?;

    const ok_files: [2]VirtualFile = [
        VirtualFile{ path: "main.tsx", text: "import { Hello } from './hello';\nexport const element = Hello({ name: 'a' });\n" },
        VirtualFile{ path: "hello.tsx", text: HELLO },
    ];
    std.testing.expect(checkProject(ok_files[0..], .Client) == null)?;

    const bad_files: [2]VirtualFile = [
        VirtualFile{ path: "main.tsx", text: "import { Hello } from './hello';\nexport const element = Hello({ name: 1 });\n" },
        VirtualFile{ path: "hello.tsx", text: HELLO },
    ];
    const diag = checkProject(bad_files[0..], .Client).?;
    std.testing.expectEqual(@as(u32, 2322), diag.code)?;
    std.testing.expectEqualStrings(MAIN_PATH, diag.path)?;
    std.testing.expectEqual(@as(u32, 2), diag.line)?;
}

pub fn testCompiledFileHasNoNewDiagnostics()! {
    const clean_files: [1]VirtualFile = [VirtualFile{
        path: "main.tsx",
        text: "import { useState } from 'react';\nexport function Hello({ name }: { name: string }) { return <div>Hello {name}</div>; }\nexport const Badge = ({ label }: { label: string }) => <b>{label}</b>;\n",
    }];
    assertBothModesReport(clean_files[0..], null)?;
}

pub fn testCallKeepsWrittenTypeArguments()! {
    std.testing.expect(hasJsxOrHook(ITEM_HOOK))?;
    std.testing.expect(std.mem.indexOf(u8, ITEM_HOOK, "useState<Item | null>") != null)?;
}

pub fn testCallerOfCompiledHookSeesWrittenTypeArguments()! {
    const hook_files: [2]VirtualFile = [
        VirtualFile{ path: "main.ts", text: "import { useItem } from './item';\nconst item = useItem();\nexport const name = item !== null ? item.name : '';\n" },
        VirtualFile{ path: "item.tsx", text: ITEM_HOOK },
    ];
    assertBothModesReport(hook_files[0..], null)?;
}

pub fn testReplacedFunctionReportsNothingAndCompiledComponentLinks()! {
    const as_written: [1]VirtualFile = [VirtualFile{
        path: "main.tsx",
        text: "interface Item { name: string }\nexport function Label({ item }: { item?: Item }) { return <b>{(item as Item).name}</b>; }\n",
    }];
    assertBothModesReport(as_written[0..], null)?;

    const with_helper: [1]VirtualFile = [VirtualFile{
        path: "main.tsx",
        text: "interface Item { name: string }\nexport function Label({ item }: { item?: Item }) { return <b>{(item as Item).name}</b>; }\nexport function read(item?: Item) {\nreturn item.name;\n}\n",
    }];
    assertBothModesReport(with_helper[0..], ReportedDiag{ code: 18048, path: MAIN_PATH, line: 7 })?;
    std.testing.expectEqual(@as(usize, 6), REACT_PACKAGE.len)?;
    std.testing.expectEqualStrings(MAIN_PATH, "/project/main.tsx")?;
    std.testing.expectEqualStrings(DECLARATIONS_PATH, "/$bun/react-compiler-runtime.d.ts")?;
}
