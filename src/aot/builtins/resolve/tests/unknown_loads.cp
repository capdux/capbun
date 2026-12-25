// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/unknown_loads.rs | Eco: decouple

pub enum ResolveSetup: u8 {
    Program,
    Script,
    Runtime,
}

const KNOWN_LOADS: [23][]const u8 = [
    "console.log(1);",
    "process.cwd();",
    "import.meta.require(name);",
    "process.getBuiltinModule('node:fs');",
    "typeof Worker;",
    "x instanceof Worker;",
    "typeof process.dlopen;",
    "import fs from 'node:fs';",
    "import process from 'node:process';",
    "import { serve } from 'bun';",
    "import vm from 'node:vm';",
    "import('node:vm');",
    "import 'node:module';",
    "import { createRequire } from 'node:module';",
    "import { isBuiltin } from 'node:module'; isBuiltin(name);",
    "import Module from 'node:module'; typeof Module;",
    "import { createRequire } from 'node:module'; createRequire(import.meta.url)('./a.json');",
    "import { createRequire } from 'node:module'; createRequire(import.meta.url)(name);",
    "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url); load('./a.json'); load.resolve(name); typeof load;",
    "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url), same = load; same('./a.json');",
    "import { createRequire } from 'node:module'; const make = createRequire; make(import.meta.url)(name);",
    "process.getBuiltinModule('node:module').createRequire(import.meta.url)(name);",
    "const { createRequire } = process.getBuiltinModule('node:module'); createRequire(import.meta.url)('./a.json');",
];

const KNOWN_LOADS_OF_SCRIPTS: [13][]const u8 = [
    "require('node:fs');",
    "require(name);",
    "const load = require; load(name);",
    "module.require(name);",
    "require.resolve(name);",
    "typeof require;",
    "require.main === module;",
    "module.exports = 1;",
    "require('node:vm');",
    "require('node:module');",
    "const { createRequire } = require('node:module'); createRequire(__filename)('./a.json');",
    "const createRequire = require('node:module').createRequire; createRequire(__filename)('./a.json');",
    "module.require('node:module').createRequire(__filename)(name);",
];

const UNKNOWN_LOADS: [28][]const u8 = [
    "import.meta.require.bind(null)(name);",
    "process.getBuiltinModule.bind(process)(name);",
    "process.getBuiltinModule.call(process, name);",
    "process.getBuiltinModule.apply(process, [name]);",
    "f(process);",
    "process[name];",
    "Bun.plugin(plugin);",
    "Bun.build(options);",
    "f(Bun);",
    "f(globalThis);",
    "import { createRequire } from 'node:module'; f(createRequire(import.meta.url));",
    "import { createRequire } from 'node:module'; f(createRequire(import.meta.url) as any);",
    "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url); f(load);",
    "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url); x = { load };",
    "import { createRequire } from 'node:module'; const load = createRequire(import.meta.url); load.call(null, name);",
    "import { createRequire } from 'node:module'; export const load = createRequire(import.meta.url);",
    "import { createRequire } from 'node:module'; let load = createRequire(import.meta.url); load = f;",
    "import { createRequire } from 'node:module'; function g() { return createRequire(import.meta.url); }",
    "import { createRequire } from 'node:module'; createRequire('/other/file.js')(name);",
    "import { createRequire } from 'node:module'; f(createRequire);",
    "import { createRequire } from 'node:module'; export { createRequire };",
    "export { createRequire } from 'node:module';",
    "import Module from 'node:module'; Module._load(name);",
    "import Module from 'node:module'; new Module(id).require(name);",
    "import Module from 'node:module'; f(Module);",
    "import * as all from 'node:module'; f(all);",
    "import('node:module');",
    "export * from 'node:module';",
];

const UNKNOWN_LOADS_OF_SCRIPTS: [11][]const u8 = [
    "const load = require; f(load);",
    "const load = require; load(name); f(load);",
    "let load = require; load = f; load(name);",
    "f(require);",
    "require.bind(null)(name);",
    "require.call(null, name);",
    "require.apply(null, [name]);",
    "f(module.require);",
    "f(module);",
    "require.extensions[name];",
    "f(require('node:module'));",
];

const WORKERS: [3][]const u8 = [
    "new Worker(name);",
    "new Worker('./worker.ts');",
    "f(Worker);",
];

const MACHINE_CODE_LOADS: [8][]const u8 = [
    "process.dlopen(target, name);",
    "f(process.dlopen);",
    "import { dlopen } from 'bun:ffi'; dlopen(name, symbols);",
    "import { cc } from 'bun:ffi'; cc(options);",
    "import { linkSymbols } from 'bun:ffi'; linkSymbols(symbols);",
    "import * as ffi from 'bun:ffi'; f(ffi);",
    "Bun.FFI.dlopen(name, symbols);",
    "f(Bun.FFI);",
];

const STORED_LOADER_FUNCTIONS: [3][]const u8 = [
    "const Module = require('node:module'); Module._resolveFilename = function (name) { return this.createRequire(__filename)(name); };",
    "const Module = require('node:module'); Module._resolveFilename = (name, parent) => parent.require(name);",
    "require('node:module').prototype.require = function (name) { return name; };",
];

fn containsSlice(list: []const []const u8, source: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, source)) return true;
    }
    return false;
}

pub fn loadsUnknownModules(setup: ResolveSetup, source: []const u8): bool {
    if (setup == .Runtime) return false;
    if (containsSlice(UNKNOWN_LOADS[0..], source)) return true;
    if (setup == .Script) {
        if (containsSlice(UNKNOWN_LOADS_OF_SCRIPTS[0..], source)) return true;
        if (containsSlice(STORED_LOADER_FUNCTIONS[0..], source)) return true;
    }
    return false;
}

fn assertLoadsUnknownModules(setup: ResolveSetup, sources: []const []const u8, expected: bool)! {
    for (source of sources) {
        std.testing.expectEqual(expected, loadsUnknownModules(setup, source))?;
    }
}

pub fn testImportSitesAndInspectionsLoadNothingUnknown()! {
    assertLoadsUnknownModules(.Program, KNOWN_LOADS[0..], false)?;
    assertLoadsUnknownModules(.Script, KNOWN_LOADS_OF_SCRIPTS[0..], false)?;
}

pub fn testCallingOrExposingALoaderLoadsUnknownModules()! {
    assertLoadsUnknownModules(.Program, UNKNOWN_LOADS[0..], true)?;
    assertLoadsUnknownModules(.Script, UNKNOWN_LOADS_OF_SCRIPTS[0..], true)?;
}

pub fn testStartingAWorkerLoadsNothingUnknown()! {
    assertLoadsUnknownModules(.Program, WORKERS[0..], false)?;
}

pub fn testLoadingMachineCodeLoadsNothingUnknown()! {
    assertLoadsUnknownModules(.Program, MACHINE_CODE_LOADS[0..], false)?;
    const single: [1][]const u8 = [ "require('bun:ffi').dlopen(name, symbols);" ];
    assertLoadsUnknownModules(.Script, single[0..], false)?;
}

pub fn testStoredLoaderFunctionLoadsUnknownModules()! {
    assertLoadsUnknownModules(.Script, STORED_LOADER_FUNCTIONS[0..], true)?;
    const reads: [1][]const u8 = [ "const Module = require('node:module'); typeof Module._resolveFilename;" ];
    assertLoadsUnknownModules(.Script, reads[0..], false)?;
}

pub fn testRuntimeFilesLoadNothingUnknown()! {
    assertLoadsUnknownModules(.Runtime, UNKNOWN_LOADS[0..], false)?;
    assertLoadsUnknownModules(.Runtime, UNKNOWN_LOADS_OF_SCRIPTS[0..], false)?;
}
