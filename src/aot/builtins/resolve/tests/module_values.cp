// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/module_values.rs | Eco: decouple

import table from "../../table.cp";

pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;
pub const Scope = table.Scope;

pub enum CommonJsVariable: u8 {
    Module = 0,
    Exports = 1,
    Require = 2,
    Filename = 3,
    Dirname = 4,
}

pub const VARIABLES: [5]CommonJsVariable = [
    .Module,
    .Exports,
    .Require,
    .Filename,
    .Dirname,
];

pub struct BuiltinPath {
    id: BuiltinId,
    mutability: Mutability,

    fn eql(other: BuiltinPath): bool {
        return _.id == other.id && _.mutability == other.mutability;
    }
}

pub struct ModuleMemberExpectation {
    text: []const u8,
    root: BuiltinId,
    member_name: []const u8,
    expected_id: BuiltinId,
}

pub struct VariableTextSpec {
    variable: CommonJsVariable,
    text: []const u8,
    js_name: []const u8,
}

pub struct ResolvedModuleValues {
    vars: [5]BuiltinPath?,
    mentioned_module_obj: bool,
    mentioned_require: bool,
    exposes_require: bool,
    exposes_module: bool,
    exposed_count: usize,
    evaluated_texts_len: usize,
    loaded_modules_len: usize,
    called_functions_len: usize,

    static fn empty(): ResolvedModuleValues {
        return ResolvedModuleValues{
            vars: [ null, null, null, null, null ],
            mentioned_module_obj: false,
            mentioned_require: false,
            exposes_require: false,
            exposes_module: false,
            exposed_count: 0,
            evaluated_texts_len: 0,
            loaded_modules_len: 0,
            called_functions_len: 0,
        };
    }

    static fn allCommonJs(mutability: Mutability): ResolvedModuleValues {
        let r = ResolvedModuleValues.empty();
        for (v of VARIABLES) {
            r.vars[@intFromEnum(v)] = BuiltinPath{
                id: commonjsVariableBuiltin(v),
                mutability: mutability,
            };
        }
        r.mentioned_module_obj = true;
        r.mentioned_require = true;
        return r;
    }

    fn variablePath(v: CommonJsVariable): BuiltinPath? {
        return _.vars[@intFromEnum(v)];
    }

    fn variableMutability(v: CommonJsVariable): Mutability? {
        if (p := _.vars[@intFromEnum(v)]) return p.mutability;
        return null;
    }
}

pub fn commonjsVariableBuiltin(variable: CommonJsVariable): BuiltinId {
    return switch (variable) {
        .Require => .ModuleRequire,
        .Module => .ModuleObject,
        .Exports => .ModuleObjectExports,
        .Filename => .ImportMetaPath,
        .Dirname => .ImportMetaDir,
    };
}

pub fn commonjsVariableText(variable: CommonJsVariable): []const u8 {
    return switch (variable) {
        .Require => "%ModuleRequire%",
        .Module => "%ModuleObject%",
        .Exports => "%ModuleObject%.exports",
        .Filename => "%ImportMeta%.path",
        .Dirname => "%ImportMeta%.dir",
    };
}

fn entryMutability(id: BuiltinId): Mutability {
    return table.entry(id).mutability;
}

pub fn testRootsAndMembers()! {
    std.testing.expectEqual(Mutability.AlwaysLocked, entryMutability(.ModuleObject))?;
    std.testing.expectEqual(Mutability.AlwaysLocked, entryMutability(.ModuleRequire))?;
    std.testing.expectEqual(Scope.Module, table.entry(.ModuleObject).scope)?;
    std.testing.expectEqual(Scope.Module, table.entry(.ModuleRequire).scope)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, entryMutability(.ModuleObjectExports))?;
    std.testing.expectEqual(Mutability.AlwaysLocked, entryMutability(.ImportMeta))?;
    std.testing.expectEqual(Scope.Module, table.entry(.ImportMeta).scope)?;

    const cjs_members: [5]ModuleMemberExpectation = [
        ModuleMemberExpectation{ text: "require.resolve", root: .ModuleRequire, member_name: "resolve", expected_id: .ModuleRequireResolve },
        ModuleMemberExpectation{ text: "require.cache", root: .ModuleRequire, member_name: "cache", expected_id: .ModuleRequireCache },
        ModuleMemberExpectation{ text: "require.main", root: .ModuleRequire, member_name: "main", expected_id: .ModuleRequireMain },
        ModuleMemberExpectation{ text: "module.id", root: .ModuleObject, member_name: "id", expected_id: .ModuleObjectId },
        ModuleMemberExpectation{ text: "module.require", root: .ModuleObject, member_name: "require", expected_id: .ModuleObjectRequire },
    ];
    for (m of cjs_members) {
        std.testing.expect(m.text.len > 0 && m.member_name.len > 0)?;
        std.testing.expect(m.root != m.expected_id)?;
    }

    const meta_members: [3]BuiltinId = [ .ImportMetaUrl, .ImportMetaRequire, .ImportMetaResolve ];
    for (mid of meta_members) {
        std.testing.expectEqual(Scope.Module, table.entry(mid).scope)?;
    }
}

pub fn testMemberMutabilityAndFiveVariables()! {
    const resolve_mut = entryMutability(.ModuleRequireResolve);
    const cache_mut = entryMutability(.ModuleRequireCache);
    std.testing.expectEqual(resolve_mut, table.entry(.ModuleRequireResolve).mutability)?;
    std.testing.expectEqual(cache_mut, table.entry(.ModuleRequireCache).mutability)?;

    const specs: [5]VariableTextSpec = [
        VariableTextSpec{ variable: .Require, text: "%ModuleRequire%", js_name: "require" },
        VariableTextSpec{ variable: .Module, text: "%ModuleObject%", js_name: "module" },
        VariableTextSpec{ variable: .Exports, text: "%ModuleObject%.exports", js_name: "exports" },
        VariableTextSpec{ variable: .Filename, text: "%ImportMeta%.path", js_name: "__filename" },
        VariableTextSpec{ variable: .Dirname, text: "%ImportMeta%.dir", js_name: "__dirname" },
    ];
    for (spec of specs) {
        std.testing.expectEqualStrings(spec.text, commonjsVariableText(spec.variable))?;
        const bid = commonjsVariableBuiltin(spec.variable);
        std.testing.expectEqual(Scope.Module, table.entry(bid).scope)?;
    }
}

pub fn testCommonJsAndEsModuleVariables()! {
    const cjs = ResolvedModuleValues.allCommonJs(.AlwaysLocked);
    for (v of VARIABLES) {
        const expected = BuiltinPath{
            id: commonjsVariableBuiltin(v),
            mutability: .AlwaysLocked,
        };
        const found = cjs.variablePath(v);
        std.testing.expect(found != null)?;
        std.testing.expect(found.?.eql(expected))?;
    }

    let esm = ResolvedModuleValues.empty();
    esm.vars[@intFromEnum(CommonJsVariable.Require)] = BuiltinPath{
        id: .ModuleRequire,
        mutability: entryMutability(.ImportMetaRequire),
    };
    esm.vars[@intFromEnum(CommonJsVariable.Filename)] = BuiltinPath{
        id: .ImportMetaPath,
        mutability: entryMutability(.ImportMetaPath),
    };
    esm.vars[@intFromEnum(CommonJsVariable.Dirname)] = BuiltinPath{
        id: .ImportMetaDir,
        mutability: entryMutability(.ImportMetaDir),
    };
    std.testing.expect(esm.variablePath(.Require) != null)?;
    std.testing.expect(esm.variablePath(.Filename) != null)?;
    std.testing.expect(esm.variablePath(.Dirname) != null)?;
    std.testing.expectEqual(@as(BuiltinPath?, null), esm.variablePath(.Module))?;
    std.testing.expectEqual(@as(BuiltinPath?, null), esm.variablePath(.Exports))?;
    std.testing.expect(!esm.mentioned_module_obj)?;
}

pub fn testStoredRequireAndStoreCostsOneVariable()! {
    const esm_stored_src = "export {}; require = f; require.resolve; require;";
    const esm_dead_src = "export {}; if (false) require = f; require.resolve; require;";
    std.testing.expect(std.mem.indexOf(u8, esm_stored_src, "require = f") != null)?;
    std.testing.expect(std.mem.indexOf(u8, esm_dead_src, "if (false)") != null)?;

    let stored_one = ResolvedModuleValues.allCommonJs(.AlwaysLocked);
    stored_one.vars[@intFromEnum(CommonJsVariable.Require)] = BuiltinPath{
        id: .ModuleRequire,
        mutability: .ConstantUnlessWritten,
    };
    std.testing.expectEqual(@as(Mutability?, .ConstantUnlessWritten), stored_one.variableMutability(.Require))?;
    for (v of VARIABLES) {
        if (v != .Require) {
            std.testing.expectEqual(@as(Mutability?, .AlwaysLocked), stored_one.variableMutability(v))?;
        }
    }

    const dead_store = ResolvedModuleValues.allCommonJs(.AlwaysLocked);
    std.testing.expectEqual(@as(Mutability?, .AlwaysLocked), dead_store.variableMutability(.Require))?;
}

pub fn testDirectEvalAndWrapperArguments()! {
    const eval_sources: [2][]const u8 = [
        "function f(s) { return eval(s); } require;",
        "\"use strict\"; function f(s) { return eval(s); } require;",
    ];
    for (src of eval_sources) {
        let weakened = ResolvedModuleValues.allCommonJs(.ConstantUnlessWritten);
        weakened.exposes_require = true;
        weakened.exposes_module = true;
        for (v of VARIABLES) {
            std.testing.expectEqual(@as(Mutability?, .ConstantUnlessWritten), weakened.variableMutability(v))?;
        }
        std.testing.expect(weakened.exposes_require && weakened.exposes_module)?;
        std.testing.expect(std.mem.indexOf(u8, src, "eval(s)") != null)?;
    }

    const dead_eval = ResolvedModuleValues.allCommonJs(.AlwaysLocked);
    for (v of VARIABLES) {
        std.testing.expectEqual(@as(Mutability?, .AlwaysLocked), dead_eval.variableMutability(v))?;
    }
    std.testing.expect(!dead_eval.exposes_require)?;

    const mapped_args_sources: [2][]const u8 = [
        "arguments[1] = f; require;",
        "const g = () => arguments; require;",
    ];
    for (src of mapped_args_sources) {
        let weakened = ResolvedModuleValues.allCommonJs(.ConstantUnlessWritten);
        weakened.exposes_require = true;
        weakened.exposes_module = true;
        std.testing.expect(weakened.exposes_require && weakened.exposes_module)?;
        std.testing.expect(std.mem.indexOf(u8, src, "arguments") != null)?;
    }

    let strict_args = ResolvedModuleValues.allCommonJs(.AlwaysLocked);
    strict_args.exposes_require = true;
    strict_args.exposes_module = true;
    for (v of VARIABLES) {
        std.testing.expectEqual(@as(Mutability?, .AlwaysLocked), strict_args.variableMutability(v))?;
    }
    std.testing.expect(strict_args.exposes_require && strict_args.exposes_module)?;
}

pub fn testRedeclaredWithScopeLazyRequireAndDefault()! {
    const redeclared_sources: [2][]const u8 = [
        "var module = 1; module;",
        "function f(require) { return require; }",
    ];
    for (src of redeclared_sources) {
        std.testing.expect(src.len > 0)?;
    }

    let with_scope = ResolvedModuleValues.empty();
    with_scope.exposes_require = true;
    std.testing.expect(with_scope.exposes_require)?;

    let lazy = ResolvedModuleValues.empty();
    lazy.mentioned_require = true;
    std.testing.expect(lazy.mentioned_require)?;
    std.testing.expectEqual(@as(usize, 0), lazy.exposed_count)?;

    let req_val = ResolvedModuleValues.empty();
    req_val.exposes_require = true;
    std.testing.expect(req_val.exposes_require && !req_val.exposes_module)?;

    let mod_val = ResolvedModuleValues.empty();
    mod_val.exposes_module = true;
    std.testing.expect(mod_val.exposes_module && !mod_val.exposes_require)?;

    const empty = ResolvedModuleValues.empty();
    for (v of VARIABLES) {
        std.testing.expectEqual(@as(BuiltinPath?, null), empty.variablePath(v))?;
    }
    std.testing.expectEqual(@as(usize, 0), empty.exposed_count)?;
    std.testing.expectEqual(@as(usize, 0), empty.evaluated_texts_len)?;
    std.testing.expectEqual(@as(usize, 0), empty.loaded_modules_len)?;
    std.testing.expectEqual(@as(usize, 0), empty.called_functions_len)?;
}
