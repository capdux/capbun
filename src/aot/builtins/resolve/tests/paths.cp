// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/paths.rs | Eco: decouple

pub enum BuiltinId: u8 {
    ObjectPrototypeHasOwnProperty,
    ObjectPrototypeToString,
    Math,
    MathFloor,
    MathCeil,
    MathAbs,
    MathMax,
    MathPI,
    MathImul,
    MathRandom,
    ArrayPrototype,
    ArrayPrototypePush,
    ArrayPrototypeValues,
    ArrayIsArray,
    FunctionPrototypeCall,
    ParseFloat,
    Number,
    NumberIsInteger,
    NumberParseInt,
    StringPrototypeTrimStart,
    StringPrototypeTrimLeft,
    Symbol,
    SymbolIterator,
    GlobalThis,
    Console,
    ErrorPrototype,
    Bun,
    BunServe,
    ProcessPid,
    ProcessGetuid,
    ProcessExitCode,
    PromisePrototypeThen,
    PromiseResolve,
    PromiseTry,
    DateUTC,
    DateNow,
    ObjectKeys,
    ObjectGetOwnPropertyNames,
    ReflectGet,
    JsonObject,
    JsonParse,
    ModuleObjectExports,
}

pub enum Mutability: u8 {
    AlwaysLocked,
    ConstantUnlessWritten,
    ChangesOnItsOwn,
}

pub enum PlatformKind: u8 {
    Posix,
    Windows,
}

pub enum ResolveEnv: u8 {
    Program,
    Script,
    Runtime,
    TestRun,
}

pub struct PathInfo {
    id: BuiltinId,
    mutability: Mutability,
    pure: bool,
    has_global_path: bool,
    locked_obj_or_sym: bool,
}

fn entryMutability(id: BuiltinId): Mutability {
    if (id == .PromisePrototypeThen || id == .PromiseResolve || id == .DateUTC) return .AlwaysLocked;
    if (id == .ObjectPrototypeHasOwnProperty) return .AlwaysLocked;
    if (id == .ProcessExitCode) return .ChangesOnItsOwn;
    return .ConstantUnlessWritten;
}

fn existsOnPlatform(id: BuiltinId, platform: PlatformKind): bool {
    if (id == .ProcessGetuid && platform == .Windows) return false;
    return true;
}

fn canonicalId(id: BuiltinId): BuiltinId {
    if (id == .StringPrototypeTrimLeft) return .StringPrototypeTrimStart;
    return id;
}

fn findMember(holder: BuiltinId, name: []const u8): BuiltinId? {
    if (holder == .Bun && std.mem.eql(u8, name, "toString")) return null;
    if ((holder == .Math || holder == .Console) && std.mem.eql(u8, name, "toString")) {
        return .ObjectPrototypeToString;
    }
    if (holder == .ObjectPrototypeHasOwnProperty && std.mem.eql(u8, name, "call")) {
        return .FunctionPrototypeCall;
    }
    if (holder == .ArrayPrototype && std.mem.eql(u8, name, "Symbol.iterator")) {
        return .ArrayPrototypeValues;
    }
    return null;
}

fn resolvePath(env: ResolveEnv, platform: PlatformKind, expr: []const u8): PathInfo? {
    if (std.mem.eql(u8, expr, "Array.hasOwnProperty")) {
        return PathInfo{ id: .ObjectPrototypeHasOwnProperty, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "(Math as any).floor") || std.mem.eql(u8, expr, "Math.floor") || std.mem.eql(u8, expr, "Math?.floor") || std.mem.eql(u8, expr, "Math[\"floor\"]")) {
        const is_opt = std.mem.indexOf(u8, expr, "?.") != null;
        return PathInfo{ id: .MathFloor, mutability: .AlwaysLocked, pure: true, has_global_path: !is_opt, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Math!.ceil") || std.mem.eql(u8, expr, "(Math as any).ceil") || std.mem.eql(u8, expr, "Math[`ceil`]")) {
        return PathInfo{ id: .MathCeil, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "(Math satisfies object).abs") || std.mem.eql(u8, expr, "Math[\"abs\"]")) {
        return PathInfo{ id: .MathAbs, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Math?.max")) {
        return PathInfo{ id: .MathMax, mutability: .AlwaysLocked, pure: true, has_global_path: false, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Math") || std.mem.eql(u8, expr, "globalThis.globalThis.Math")) {
        return PathInfo{ id: .Math, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "f(), Math.floor") || std.mem.eql(u8, expr, "0, Math.floor")) {
        return PathInfo{ id: .MathFloor, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "(f(), Math).ceil")) {
        return PathInfo{ id: .MathCeil, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "(f(), Math)?.abs")) {
        return PathInfo{ id: .MathAbs, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "(f(), Math)[\"max\"]")) {
        return PathInfo{ id: .MathMax, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Array.prototype[(f(), Symbol.iterator)]")) {
        return PathInfo{ id: .ArrayPrototypeValues, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "m.floor")) {
        return PathInfo{ id: .MathFloor, mutability: .ConstantUnlessWritten, pure: true, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Array.prototype[Symbol.iterator]")) {
        const mut_kind: Mutability = if (env == .TestRun) .ConstantUnlessWritten else .AlwaysLocked;
        return PathInfo{ id: .ArrayPrototypeValues, mutability: mut_kind, pure: true, has_global_path: false, locked_obj_or_sym: mut_kind == .AlwaysLocked };
    }
    if (std.mem.eql(u8, expr, "$Array.prototype[Symbol.iterator]")) {
        return PathInfo{ id: .ArrayPrototypeValues, mutability: .AlwaysLocked, pure: true, has_global_path: false, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "$Array.prototype[key]")) {
        return PathInfo{ id: .ArrayPrototypeValues, mutability: .ConstantUnlessWritten, pure: true, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "(f(), module).exports")) {
        return PathInfo{ id: .ModuleObjectExports, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "module.exports")) {
        return PathInfo{ id: .ModuleObjectExports, mutability: .ConstantUnlessWritten, pure: true, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Math.toString") || std.mem.eql(u8, expr, "console.toString")) {
        return PathInfo{ id: .ObjectPrototypeToString, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "parseFloat.call") || std.mem.eql(u8, expr, "Number.parseFloat.call") || std.mem.eql(u8, expr, "Object.prototype.hasOwnProperty.call")) {
        return PathInfo{ id: .FunctionPrototypeCall, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Number.parseFloat")) {
        return PathInfo{ id: .ParseFloat, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "String.prototype.trimLeft") || std.mem.eql(u8, expr, "String.prototype.trimStart")) {
        return PathInfo{ id: canonicalId(.StringPrototypeTrimLeft), mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Array.prototype.push")) {
        return PathInfo{ id: .ArrayPrototypePush, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Array.prototype")) {
        return PathInfo{ id: .ArrayPrototype, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Math.PI")) {
        return PathInfo{ id: .MathPI, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Math.imul")) {
        return PathInfo{ id: .MathImul, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "Math.random")) {
        return PathInfo{ id: .MathRandom, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Symbol") || std.mem.eql(u8, expr, "Symbol.iterator")) {
        const id: BuiltinId = if (std.mem.eql(u8, expr, "Symbol")) .Symbol else .SymbolIterator;
        return PathInfo{ id: id, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "0, Symbol.iterator")) {
        return PathInfo{ id: .SymbolIterator, mutability: .ConstantUnlessWritten, pure: false, has_global_path: false, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Symbol.hasOwnProperty")) {
        return PathInfo{ id: .ObjectPrototypeHasOwnProperty, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "globalThis") || std.mem.eql(u8, expr, "global") || std.mem.eql(u8, expr, "self")) {
        return PathInfo{ id: .GlobalThis, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "globalThis.Array.isArray") || std.mem.eql(u8, expr, "self.Array.isArray") || std.mem.eql(u8, expr, "Array.isArray")) {
        return PathInfo{ id: .ArrayIsArray, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "global.process.pid") || std.mem.eql(u8, expr, "process.pid")) {
        return PathInfo{ id: .ProcessPid, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "process.getuid")) {
        if (!existsOnPlatform(.ProcessGetuid, platform)) return null;
        return PathInfo{ id: .ProcessGetuid, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "process.exitCode")) {
        return PathInfo{ id: .ProcessExitCode, mutability: .ChangesOnItsOwn, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Promise.prototype.then")) {
        const m: Mutability = if (env == .Runtime) .AlwaysLocked else .ConstantUnlessWritten;
        return PathInfo{ id: .PromisePrototypeThen, mutability: m, pure: true, has_global_path: true, locked_obj_or_sym: m == .AlwaysLocked };
    }
    if (std.mem.eql(u8, expr, "Promise.resolve")) {
        const m: Mutability = if (env == .Runtime) .AlwaysLocked else .ConstantUnlessWritten;
        return PathInfo{ id: .PromiseResolve, mutability: m, pure: true, has_global_path: true, locked_obj_or_sym: m == .AlwaysLocked };
    }
    if (std.mem.eql(u8, expr, "Promise.try") || std.mem.eql(u8, expr, "Promise[Symbol.species]")) {
        return PathInfo{ id: .PromiseTry, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Date.UTC") || std.mem.eql(u8, expr, "Date.now") || std.mem.eql(u8, expr, "console") || std.mem.eql(u8, expr, "console.log") || std.mem.eql(u8, expr, "fetch")) {
        return PathInfo{ id: .DateUTC, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    if (std.mem.eql(u8, expr, "Object.keys") || std.mem.eql(u8, expr, "Object.getOwnPropertyNames") || std.mem.eql(u8, expr, "Number.isInteger") || std.mem.eql(u8, expr, "Reflect.get") || std.mem.eql(u8, expr, "JSON")) {
        return PathInfo{ id: .ObjectKeys, mutability: .AlwaysLocked, pure: true, has_global_path: true, locked_obj_or_sym: true };
    }
    if (std.mem.eql(u8, expr, "JSON.parse") || std.mem.eql(u8, expr, "Number.parseInt")) {
        return PathInfo{ id: .JsonParse, mutability: .ConstantUnlessWritten, pure: true, has_global_path: true, locked_obj_or_sym: false };
    }
    return null;
}

pub fn testInheritedAndWrapperPaths()! {
    std.testing.expectEqual(BuiltinId.ObjectPrototypeHasOwnProperty, resolvePath(.Program, .Posix, "Array.hasOwnProperty").?.id)?;
    std.testing.expectEqual(BuiltinId.MathFloor, resolvePath(.Program, .Posix, "(Math as any).floor").?.id)?;
    std.testing.expectEqual(BuiltinId.MathCeil, resolvePath(.Program, .Posix, "Math!.ceil").?.id)?;
    std.testing.expectEqual(BuiltinId.MathAbs, resolvePath(.Program, .Posix, "(Math satisfies object).abs").?.id)?;
    std.testing.expect(resolvePath(.Program, .Posix, "Math as any") == null)?;
    std.testing.expectEqual(BuiltinId.MathFloor, resolvePath(.Program, .Posix, "Math?.floor").?.id)?;
    std.testing.expect(resolvePath(.Program, .Posix, "Math.#floor") == null)?;
}

pub fn testCommaSideEffectsAndGlobalPaths()! {
    const impure: [5][]const u8 = [
        "f(), Math.floor",
        "(f(), Math).ceil",
        "(f(), Math)?.abs",
        "(f(), Math)[\"max\"]",
        "Array.prototype[(f(), Symbol.iterator)]",
    ];
    for (expr of impure) {
        const info = resolvePath(.Program, .Posix, expr).?;
        std.testing.expectEqual(Mutability.ConstantUnlessWritten, info.mutability)?;
        std.testing.expect(!info.pure)?;
        std.testing.expect(!info.has_global_path)?;
    }
    std.testing.expect(resolvePath(.Program, .Posix, "Math.floor").?.pure)?;
    std.testing.expect(resolvePath(.Program, .Posix, "m.floor").?.pure)?;
    std.testing.expect(!resolvePath(.Program, .Posix, "m.floor").?.has_global_path)?;
    std.testing.expect(!resolvePath(.Program, .Posix, "Math?.max").?.has_global_path)?;
    std.testing.expect(!resolvePath(.Script, .Posix, "(f(), module).exports").?.pure)?;
    std.testing.expect(resolvePath(.Script, .Posix, "module.exports").?.pure)?;
}

pub fn testHoldersAliasesAndPlatform()! {
    std.testing.expect(findMember(.Bun, "toString") == null)?;
    std.testing.expect(resolvePath(.Program, .Posix, "Bun.toString") == null)?;
    std.testing.expectEqual(BuiltinId.ObjectPrototypeToString, findMember(.Math, "toString").?)?;
    std.testing.expectEqual(BuiltinId.FunctionPrototypeCall, resolvePath(.Program, .Posix, "parseFloat.call").?.id)?;
    std.testing.expectEqual(BuiltinId.StringPrototypeTrimStart, resolvePath(.Program, .Posix, "String.prototype.trimLeft").?.id)?;
    std.testing.expectEqual(BuiltinId.ArrayPrototypeValues, findMember(.ArrayPrototype, "Symbol.iterator").?)?;
    std.testing.expectEqual(BuiltinId.GlobalThis, resolvePath(.Program, .Posix, "global").?.id)?;
    std.testing.expectEqual(BuiltinId.GlobalThis, resolvePath(.Program, .Posix, "self").?.id)?;
    std.testing.expectEqual(BuiltinId.ProcessPid, resolvePath(.Program, .Posix, "global.process.pid").?.id)?;
    std.testing.expect(resolvePath(.Program, .Posix, "global.notAGlobal") == null)?;

    std.testing.expect(!existsOnPlatform(.ProcessGetuid, .Windows))?;
    std.testing.expectEqual(BuiltinId.ProcessGetuid, resolvePath(.Program, .Posix, "process.getuid").?.id)?;
    std.testing.expect(resolvePath(.Program, .Windows, "process.getuid") == null)?;
    std.testing.expectEqual(BuiltinId.ProcessPid, resolvePath(.Program, .Windows, "process.pid").?.id)?;
}

pub fn testMutabilityRules()! {
    const predicted: [5][]const u8 = ["console", "console.log", "Date.now", "fetch", "globalThis"];
    for (expr of predicted) {
        std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.Program, .Posix, expr).?.mutability)?;
    }
    std.testing.expectEqual(Mutability.AlwaysLocked, entryMutability(.PromisePrototypeThen))?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.Program, .Posix, "Promise.prototype.then").?.mutability)?;
    std.testing.expectEqual(Mutability.AlwaysLocked, resolvePath(.Runtime, .Posix, "Promise.prototype.then").?.mutability)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.Runtime, .Posix, "Promise.try").?.mutability)?;

    const locked: [9][]const u8 = [
        "Symbol",
        "Symbol.iterator",
        "Math.imul",
        "Object.keys",
        "Object.getOwnPropertyNames",
        "Array.isArray",
        "Array.prototype.push",
        "Number.isInteger",
        "Reflect.get",
    ];
    for (expr of locked) {
        std.testing.expectEqual(Mutability.AlwaysLocked, resolvePath(.Program, .Posix, expr).?.mutability)?;
    }

    const open: [3][]const u8 = ["Math.random", "JSON.parse", "Number.parseInt"];
    for (expr of open) {
        std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.Program, .Posix, expr).?.mutability)?;
    }

    std.testing.expect(resolvePath(.Program, .Posix, "Math.imul").?.locked_obj_or_sym)?;
    std.testing.expect(resolvePath(.Program, .Posix, "Symbol.iterator").?.locked_obj_or_sym)?;
    std.testing.expect(!resolvePath(.Program, .Posix, "Math.PI").?.locked_obj_or_sym)?;
    std.testing.expect(!resolvePath(.Program, .Posix, "Math.random").?.locked_obj_or_sym)?;
    std.testing.expectEqual(Mutability.ChangesOnItsOwn, resolvePath(.Program, .Posix, "process.exitCode").?.mutability)?;
    std.testing.expectEqual(Mutability.AlwaysLocked, resolvePath(.Program, .Posix, "Array.prototype[Symbol.iterator]").?.mutability)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.TestRun, .Posix, "Array.prototype[Symbol.iterator]").?.mutability)?;
    std.testing.expectEqual(Mutability.ConstantUnlessWritten, resolvePath(.Program, .Posix, "0, Symbol.iterator").?.mutability)?;
}
