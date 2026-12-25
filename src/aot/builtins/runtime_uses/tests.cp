// Source: bun-v1.5.0 src/aot/builtins/runtime_uses/tests.rs | Eco: decouple

pub const Platforms = struct {
    bits: u8,
    static const LINUX: Platforms = Platforms{ bits: 1 };
    static const WINDOWS: Platforms = Platforms{ bits: 2 };
    static const ALL: Platforms = Platforms{ bits: 3 };
    fn contains(other: Platforms): bool { return (_.bits & other.bits) == other.bits; }
};

pub const BuiltinFlags = struct {
    bits: u8,
    static const NONE: BuiltinFlags = BuiltinFlags{ bits: 0 };
    static const IS_COMPILER_HELPER: BuiltinFlags = BuiltinFlags{ bits: 1 };
    fn contains(other: BuiltinFlags): bool { return (_.bits & other.bits) == other.bits; }
};

pub const SyntaxWithHelpers = struct {
    bits: u8,
    static const NONE: SyntaxWithHelpers = SyntaxWithHelpers{ bits: 0 };
    static const ITERATION: SyntaxWithHelpers = SyntaxWithHelpers{ bits: 1 };
    static const DECORATOR: SyntaxWithHelpers = SyntaxWithHelpers{ bits: 2 };
    static const DISPOSAL: SyntaxWithHelpers = SyntaxWithHelpers{ bits: 4 };
    static const PROMISE: SyntaxWithHelpers = SyntaxWithHelpers{ bits: 8 };
    static fn all(): SyntaxWithHelpers { return SyntaxWithHelpers{ bits: 15 }; }
    fn contains(other: SyntaxWithHelpers): bool { return (_.bits & other.bits) == other.bits; }
};

pub enum Origin: u8 { Engine, Host }
pub enum BuiltinKind: u8 { Function, Object, Prototype, Namespace }
pub enum SourceDialect: u8 { Program, Runtime }
pub enum RuntimeFunctionRole: u8 { EngineBuiltin, HostBuiltin, Helper, CalledWithoutName }
pub enum RuntimeModule: u16 { StartupCore, NodeEvents, NodeProcessStdio, BunSpawnMod, BunRedisMod }
pub enum BuiltinClass: u8 { RedisClientClass, ArrayClass, PromiseClass }

pub enum RuntimeFunction: u16 {
    StdioWrite, EventEmit, EventOnSpecial, DisposeStack, PromiseCreate, PromiseAllFn,
    PromiseTryFn, RejectionWarn, ArraySortFn, FunctionApplyFn, ArrayIterNextFn, StepIteratorFn,
    OpenIteratorFn, CloseIteratorFn, DecorateClassFn, GetDisposeMethodFn, ImportRejectedFn,
    ArrayMapFn, IterMapFn, ArrayFilterFn, ReflectGetFn, GeneratorReturnFn, RedisConnectFn,
    RedisCloseFn, WindowsOnlyFn, OpenRealmFn, AccessorFn, ModuleLoaderFn, StartupFn,
    HostObjectFn, UnnamedRuntimeFn, UndeclaredNativeFn,
}

pub enum BuiltinId: u16 {
    GlobalThis, MathFloor, Console, ConsoleLog, Process, ProcessPrototype, ProcessStdout,
    ProcessPid, EventEmitterPrototypeOn, EventEmitterPrototypeEmit,
    DisposableStackPrototypeDispose, DisposableStackPrototypeSymbolDispose, Bun,
    BunRedisClient, BunRedisClientPrototype, BunRedisClientPrototypeClose, BunSpawn, Array,
    ArrayPrototype, ArrayPrototypeConstructor, ArrayPrototypeSort, ArrayPrototypeValues,
    ArrayPrototypeMap, ArrayPrototypeFilter, ArrayFromAsync, IteratorPrototypeMap,
    ArrayIteratorPrototypeNext, GeneratorPrototypeReturn, FunctionPrototypeApply,
    FunctionPrototypeBind, RangeError, Date, WeakMap, Symbol, SymbolFor, Error,
    ErrorPrepareStackTrace, Promise, PromiseResolve, PromisePrototypeThen, PromiseAll,
    PromiseTry, WarningsOfRejections, CompilerHelpers, CompilerHelpersOpenIterator,
    CompilerHelpersStepIterator, CompilerHelpersCloseIterator, CompilerHelpersDecorateClass,
    CompilerHelpersGetDisposeMethod, CompilerHelpersImportRejectedByLoader, ReflectGet,
    ReflectOwnKeys, ObjectGetOwnPropertyDescriptor, ObjectGetOwnPropertyDescriptors, Map,
    MapPrototypeGet, Set, JsonBuiltin, RegExp, Eval, BunInspectCustom, Buffer,
    UndeclaredNativeCode,
}

const ALL_BUILTINS: [63]BuiltinId = [
    .GlobalThis, .MathFloor, .Console, .ConsoleLog, .Process, .ProcessPrototype, .ProcessStdout,
    .ProcessPid, .EventEmitterPrototypeOn, .EventEmitterPrototypeEmit,
    .DisposableStackPrototypeDispose, .DisposableStackPrototypeSymbolDispose, .Bun,
    .BunRedisClient, .BunRedisClientPrototype, .BunRedisClientPrototypeClose, .BunSpawn, .Array,
    .ArrayPrototype, .ArrayPrototypeConstructor, .ArrayPrototypeSort, .ArrayPrototypeValues,
    .ArrayPrototypeMap, .ArrayPrototypeFilter, .ArrayFromAsync, .IteratorPrototypeMap,
    .ArrayIteratorPrototypeNext, .GeneratorPrototypeReturn, .FunctionPrototypeApply,
    .FunctionPrototypeBind, .RangeError, .Date, .WeakMap, .Symbol, .SymbolFor, .Error,
    .ErrorPrepareStackTrace, .Promise, .PromiseResolve, .PromisePrototypeThen, .PromiseAll,
    .PromiseTry, .WarningsOfRejections, .CompilerHelpers, .CompilerHelpersOpenIterator,
    .CompilerHelpersStepIterator, .CompilerHelpersCloseIterator, .CompilerHelpersDecorateClass,
    .CompilerHelpersGetDisposeMethod, .CompilerHelpersImportRejectedByLoader, .ReflectGet,
    .ReflectOwnKeys, .ObjectGetOwnPropertyDescriptor, .ObjectGetOwnPropertyDescriptors, .Map,
    .MapPrototypeGet, .Set, .JsonBuiltin, .RegExp, .Eval, .BunInspectCustom, .Buffer,
    .UndeclaredNativeCode,
];

const ALL_CLASSES: [3]BuiltinClass = [.RedisClientClass, .ArrayClass, .PromiseClass];
pub struct BuiltinName { raw: u16, fn eql(other: BuiltinName): bool { return _.raw == other.raw; } }
pub union(enum) Prototype { Builtin: BuiltinId, Unknown: void, Null: void }
pub struct RuntimeFunctionData { function: RuntimeFunction, role: RuntimeFunctionRole, platforms: Platforms }
pub struct ClassData { constructor: BuiltinId?, prototype: BuiltinId? }
struct ClassMethodPair { constructor: BuiltinId, method: BuiltinId }

pub struct BuiltinEntry {
    id: BuiltinId,
    name: BuiltinName,
    origin: Origin,
    kind: BuiltinKind,
    flags: BuiltinFlags,
    holder: BuiltinId?,
    prototype: Prototype,
    cls: BuiltinClass?,
    calls: []const RuntimeFunction,
    calls_for_texts: []const RuntimeFunction,
    implemented_by: []const RuntimeFunction,
    loads: []const RuntimeModule,
    members: []const BuiltinId,
}

pub struct Mentions {
    mentioned: []const BuiltinId = [],
    exposed: []const BuiltinId = [],
    called: []const BuiltinId = [],
    called_with_other_texts: []const BuiltinId = [],
    linked_functions: []const RuntimeFunction = [],
    members_read: []const BuiltinName = [],
    aliases_global_object: bool = false,
    reads_by_unknown_key: bool = false,
    syntax: SyntaxWithHelpers = SyntaxWithHelpers.NONE,
    dialect: SourceDialect = .Program,
}

pub struct AsksOfText { syntax: SyntaxWithHelpers = SyntaxWithHelpers.NONE }

pub struct RuntimeUses {
    modules: std.array_list.Managed(RuntimeModule),
    functions: std.array_list.Managed(RuntimeFunction),
    lets_in_what_nobody_names: bool,

    static fn initEmpty(allocator: std.mem.Allocator): RuntimeUses {
        return RuntimeUses{
            modules: std.array_list.Managed(RuntimeModule).init(allocator),
            functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            lets_in_what_nobody_names: false,
        };
    }

    ~init() {
        _.modules.deinit();
        _.functions.deinit();
    }

    fn isEmpty(): bool {
        return _.modules.items.len == 0 && _.functions.items.len == 0 && !_.lets_in_what_nobody_names;
    }

    fn containsModule(mod: RuntimeModule): bool {
        for (m of _.modules.items) { if (m == mod) return true; }
        return false;
    }

    fn containsFunction(func: RuntimeFunction): bool {
        for (f of _.functions.items) { if (f == func) return true; }
        return false;
    }

    fn eql(other: RuntimeUses): bool {
        if (_.lets_in_what_nobody_names != other.lets_in_what_nobody_names) return false;
        if (_.modules.items.len != other.modules.items.len || _.functions.items.len != other.functions.items.len) return false;
        let i: usize = 0;
        while (i < _.modules.items.len) : (i += 1) { if (_.modules.items[i] != other.modules.items[i]) return false; }
        let j: usize = 0;
        while (j < _.functions.items.len) : (j += 1) { if (_.functions.items[j] != other.functions.items[j]) return false; }
        return true;
    }

    fn addModule(*_, mod: RuntimeModule)! { if (!_.containsModule(mod)) _.modules.append(mod)?; }

    fn addFunction(*_, func: RuntimeFunction, platform: Platforms)! {
        if (existsOnPlatform(func, platform) && !_.containsFunction(func)) _.functions.append(func)?;
    }

    fn sortAll(*_) {
        const empty_ctx: void = undefined;
        std.mem.sort(RuntimeModule, _.modules.items, empty_ctx, cmpModule);
        std.mem.sort(RuntimeFunction, _.functions.items, empty_ctx, cmpFunction);
    }
}

fn cmpModule(ctx: void, a: RuntimeModule, b: RuntimeModule): bool { * = ctx; return @intFromEnum(a) < @intFromEnum(b); }
fn cmpFunction(ctx: void, a: RuntimeFunction, b: RuntimeFunction): bool { * = ctx; return @intFromEnum(a) < @intFromEnum(b); }

const LINUX: Platforms = Platforms.LINUX;
const STARTUP_MODULES: [1]RuntimeModule = [.StartupCore];
const STARTUP_FUNCTIONS: [1]RuntimeFunction = [.StartupFn];
const FUNCTIONS_OF_OPEN_REALM: [1]RuntimeFunction = [.OpenRealmFn];
const ACCESSOR_FUNCTIONS: [1]RuntimeFunction = [.AccessorFn];
const MODULE_LOADER_FUNCTIONS: [1]RuntimeFunction = [.ModuleLoaderFn];
const FUNCTIONS_FOR_ANY_HOST_OBJECT: [1]RuntimeFunction = [.HostObjectFn];

const RUNTIME_FUNCTIONS: [32]RuntimeFunctionData = [
    RuntimeFunctionData{ function: .StdioWrite, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .EventEmit, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .EventOnSpecial, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .DisposeStack, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .PromiseCreate, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .PromiseAllFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .PromiseTryFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .RejectionWarn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ArraySortFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .FunctionApplyFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ArrayIterNextFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .StepIteratorFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .OpenIteratorFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .CloseIteratorFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .DecorateClassFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .GetDisposeMethodFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ImportRejectedFn, role: .Helper, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ArrayMapFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .IterMapFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ArrayFilterFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ReflectGetFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .GeneratorReturnFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .RedisConnectFn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .RedisCloseFn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .WindowsOnlyFn, role: .HostBuiltin, platforms: Platforms.WINDOWS },
    RuntimeFunctionData{ function: .OpenRealmFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .AccessorFn, role: .EngineBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .ModuleLoaderFn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .StartupFn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .HostObjectFn, role: .HostBuiltin, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .UnnamedRuntimeFn, role: .CalledWithoutName, platforms: Platforms.ALL },
    RuntimeFunctionData{ function: .UndeclaredNativeFn, role: .EngineBuiltin, platforms: Platforms.ALL },
];

fn runtimeFunctionData(func: RuntimeFunction): RuntimeFunctionData? {
    for (item of RUNTIME_FUNCTIONS) { if (item.function == func) return item; }
    return null;
}

fn existsOnPlatform(func: RuntimeFunction, platform: Platforms): bool {
    if (data := runtimeFunctionData(func)) return data.platforms.contains(platform);
    return false;
}

fn existsOnLinux(func: RuntimeFunction): bool { return existsOnPlatform(func, LINUX); }

fn canonicalId(id: BuiltinId): BuiltinId {
    return switch (id) {
        .DisposableStackPrototypeSymbolDispose => .DisposableStackPrototypeDispose,
        .ArrayPrototypeConstructor => .Array,
        else => id,
    };
}

fn classData(cls: BuiltinClass): ClassData {
    return switch (cls) {
        .RedisClientClass => ClassData{ constructor: .BunRedisClient, prototype: .BunRedisClientPrototype },
        .ArrayClass => ClassData{ constructor: .Array, prototype: .ArrayPrototype },
        .PromiseClass => ClassData{ constructor: .Promise, prototype: null },
    };
}

const FN_STDIO: [1]RuntimeFunction = [.StdioWrite];
const FN_EVENT_ON_TEXT: [1]RuntimeFunction = [.EventOnSpecial];
const FN_DISPOSE: [1]RuntimeFunction = [.DisposeStack];
const FN_PROMISE: [1]RuntimeFunction = [.PromiseCreate];
const FN_PROMISE_ALL: [1]RuntimeFunction = [.PromiseAllFn];
const FN_PROMISE_TRY: [1]RuntimeFunction = [.PromiseTryFn];
const FN_WARN: [1]RuntimeFunction = [.RejectionWarn];
const FN_ARRAY_SORT: [1]RuntimeFunction = [.ArraySortFn];
const FN_FN_APPLY: [1]RuntimeFunction = [.FunctionApplyFn];
const FN_ITER_NEXT: [1]RuntimeFunction = [.ArrayIterNextFn];
const FN_STEP_ITER: [1]RuntimeFunction = [.StepIteratorFn];
const FN_OPEN_ITER: [1]RuntimeFunction = [.OpenIteratorFn];
const FN_CLOSE_ITER: [1]RuntimeFunction = [.CloseIteratorFn];
const FN_DECORATE: [1]RuntimeFunction = [.DecorateClassFn];
const FN_GET_DISPOSE: [1]RuntimeFunction = [.GetDisposeMethodFn];
const FN_IMPORT_REJ: [1]RuntimeFunction = [.ImportRejectedFn];
const FN_ARRAY_MAP: [1]RuntimeFunction = [.ArrayMapFn];
const FN_ITER_MAP: [1]RuntimeFunction = [.IterMapFn];
const FN_ARRAY_FILTER: [1]RuntimeFunction = [.ArrayFilterFn];
const FN_REFLECT_GET: [1]RuntimeFunction = [.ReflectGetFn];
const FN_GEN_RET: [1]RuntimeFunction = [.GeneratorReturnFn];
const FN_REDIS_CONN: [1]RuntimeFunction = [.RedisConnectFn];
const FN_REDIS_CLOSE: [1]RuntimeFunction = [.RedisCloseFn];
const FN_UNDECLARED: [1]RuntimeFunction = [.UndeclaredNativeFn];
const MOD_STDIO: [1]RuntimeModule = [.NodeProcessStdio];
const MOD_SPAWN: [1]RuntimeModule = [.BunSpawnMod];
const MOD_REDIS: [1]RuntimeModule = [.BunRedisMod];
const MEM_GLOBAL: [4]BuiltinId = [.Process, .Bun, .Console, .Array];
const MEM_PROCESS: [3]BuiltinId = [.ProcessStdout, .ProcessPid, .EventEmitterPrototypeOn];
const MEM_BUN: [2]BuiltinId = [.BunRedisClient, .BunSpawn];
const MEM_REDIS_PROTO: [1]BuiltinId = [.BunRedisClientPrototypeClose];
const MEM_ARRAY_PROTO: [4]BuiltinId = [.ArrayPrototypeConstructor, .ArrayPrototypeSort, .ArrayPrototypeValues, .ArrayPrototypeMap];
const MEM_HELPERS: [6]BuiltinId = [
    .CompilerHelpersOpenIterator, .CompilerHelpersStepIterator, .CompilerHelpersCloseIterator,
    .CompilerHelpersDecorateClass, .CompilerHelpersGetDisposeMethod, .CompilerHelpersImportRejectedByLoader,
];

fn entryOf(id: BuiltinId): BuiltinEntry {
    const canon = canonicalId(id);
    let e = BuiltinEntry{
        id: canon, name: BuiltinName{ raw: @intFromEnum(canon) }, origin: .Engine, kind: .Function,
        flags: BuiltinFlags.NONE, holder: null, prototype: Prototype{ Null: {} }, cls: null,
        calls: [], calls_for_texts: [], implemented_by: [], loads: [], members: [],
    };
    switch (canon) {
        .GlobalThis => { e.origin = .Host; e.kind = .Object; e.members = MEM_GLOBAL[0..]; },
        .Process => { e.origin = .Host; e.kind = .Object; e.prototype = Prototype{ Builtin: .ProcessPrototype }; e.members = MEM_PROCESS[0..]; },
        .ProcessPrototype => { e.origin = .Host; e.kind = .Prototype; e.prototype = Prototype{ Unknown: {} }; },
        .ProcessStdout => { e.origin = .Host; e.holder = .Process; e.calls = FN_STDIO[0..]; e.loads = MOD_STDIO[0..]; },
        .ProcessPid => { e.origin = .Host; e.holder = .Process; },
        .EventEmitterPrototypeOn => { e.origin = .Host; e.calls_for_texts = FN_EVENT_ON_TEXT[0..]; },
        .EventEmitterPrototypeEmit => { e.origin = .Host; },
        .DisposableStackPrototypeDispose => { e.implemented_by = FN_DISPOSE[0..]; },
        .Bun => { e.origin = .Host; e.kind = .Object; e.members = MEM_BUN[0..]; },
        .BunRedisClient => { e.origin = .Host; e.holder = .Bun; e.cls = .RedisClientClass; e.calls = FN_REDIS_CONN[0..]; e.loads = MOD_REDIS[0..]; },
        .BunRedisClientPrototype => { e.origin = .Host; e.kind = .Prototype; e.cls = .RedisClientClass; e.members = MEM_REDIS_PROTO[0..]; },
        .BunRedisClientPrototypeClose => { e.origin = .Host; e.holder = .BunRedisClientPrototype; e.calls = FN_REDIS_CLOSE[0..]; },
        .BunSpawn => { e.origin = .Host; e.holder = .Bun; e.loads = MOD_SPAWN[0..]; },
        .Array => { e.cls = .ArrayClass; },
        .ArrayPrototype => { e.kind = .Prototype; e.cls = .ArrayClass; e.members = MEM_ARRAY_PROTO[0..]; },
        .ArrayPrototypeSort => { e.implemented_by = FN_ARRAY_SORT[0..]; },
        .ArrayPrototypeValues => { e.calls = FN_ITER_NEXT[0..]; },
        .ArrayPrototypeMap => { e.name = BuiltinName{ raw: 500 }; e.implemented_by = FN_ARRAY_MAP[0..]; },
        .IteratorPrototypeMap => { e.name = BuiltinName{ raw: 500 }; e.implemented_by = FN_ITER_MAP[0..]; },
        .ArrayPrototypeFilter => { e.name = BuiltinName{ raw: 501 }; e.implemented_by = FN_ARRAY_FILTER[0..]; },
        .ArrayFromAsync => { e.name = BuiltinName{ raw: 502 }; e.calls = FN_PROMISE[0..]; },
        .ArrayIteratorPrototypeNext => { e.implemented_by = FN_ITER_NEXT[0..]; },
        .GeneratorPrototypeReturn => { e.implemented_by = FN_GEN_RET[0..]; },
        .FunctionPrototypeApply => { e.implemented_by = FN_FN_APPLY[0..]; },
        .ErrorPrepareStackTrace => { e.calls = FN_ITER_NEXT[0..]; },
        .Promise => { e.cls = .PromiseClass; e.implemented_by = FN_PROMISE[0..]; },
        .PromiseResolve => { e.calls = FN_PROMISE[0..]; },
        .PromisePrototypeThen => { e.name = BuiltinName{ raw: 503 }; e.calls = FN_PROMISE[0..]; },
        .PromiseAll => { e.name = BuiltinName{ raw: 504 }; e.implemented_by = FN_PROMISE_ALL[0..]; },
        .PromiseTry => { e.implemented_by = FN_PROMISE_TRY[0..]; },
        .WarningsOfRejections => { e.origin = .Host; e.calls = FN_WARN[0..]; },
        .CompilerHelpers => { e.kind = .Namespace; e.members = MEM_HELPERS[0..]; },
        .CompilerHelpersOpenIterator => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_OPEN_ITER[0..]; },
        .CompilerHelpersStepIterator => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_STEP_ITER[0..]; },
        .CompilerHelpersCloseIterator => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_CLOSE_ITER[0..]; },
        .CompilerHelpersDecorateClass => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_DECORATE[0..]; },
        .CompilerHelpersGetDisposeMethod => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_GET_DISPOSE[0..]; },
        .CompilerHelpersImportRejectedByLoader => { e.flags = BuiltinFlags.IS_COMPILER_HELPER; e.implemented_by = FN_IMPORT_REJ[0..]; e.calls = FN_PROMISE[0..]; },
        .ReflectGet => { e.name = BuiltinName{ raw: 505 }; e.kind = .Namespace; e.implemented_by = FN_REFLECT_GET[0..]; },
        .MapPrototypeGet => { e.name = BuiltinName{ raw: 505 }; },
        .UndeclaredNativeCode => { e.implemented_by = FN_UNDECLARED[0..]; },
        else => {},
    }
    return e;
}

fn isOfLanguage(id: BuiltinId): bool {
    const e = entryOf(id);
    return e.origin == .Engine || e.flags.contains(BuiltinFlags.IS_COMPILER_HELPER);
}

fn isLinkedAnew(id: BuiltinId): bool {
    const e = entryOf(id);
    return e.kind == .Prototype && switch (e.prototype) { .Unknown => true, else => false };
}

fn listsFunction(id: BuiltinId, target: RuntimeFunction): bool {
    const e = entryOf(id);
    for (f of e.calls) { if (f == target && existsOnLinux(f)) return true; }
    for (f of e.implemented_by) { if (f == target && existsOnLinux(f)) return true; }
    for (f of e.calls_for_texts) { if (f == target && existsOnLinux(f)) return true; }
    return false;
}

fn appendUniqueId(list: *std.array_list.Managed(BuiltinId), id: BuiltinId)! {
    const c = canonicalId(id);
    for (item of list.items) { if (item == c) return; }
    list.append(c)?;
}

fn reachableEntries(allocator: std.mem.Allocator, start: BuiltinId): std.array_list.Managed(BuiltinId)! {
    let reached = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer reached.deinit();
    reached.append(canonicalId(start))?;
    let idx: usize = 0;
    while (idx < reached.items.len) : (idx += 1) {
        const e = entryOf(reached.items[idx]);
        for (m of e.members) appendUniqueId(&reached, m)?;
        switch (e.prototype) {
            .Builtin parent => { if (!isOfLanguage(parent)) appendUniqueId(&reached, parent)?; },
            else => {},
        }
        if (cls := e.cls) {
            const cd = classData(cls);
            if (ctor := cd.constructor) appendUniqueId(&reached, ctor)?;
            if (proto := cd.prototype) appendUniqueId(&reached, proto)?;
        }
    }
    return reached;
}

fn addPromiseCapabilities(uses: *RuntimeUses, platform: Platforms)! {
    uses.addFunction(.PromiseCreate, platform)?;
    uses.addFunction(.PromiseAllFn, platform)?;
    uses.addFunction(.PromiseTryFn, platform)?;
}

fn usesOfMentions(allocator: std.mem.Allocator, mentions: Mentions, platform: Platforms): RuntimeUses! {
    let uses = RuntimeUses.initEmpty(allocator);
    errdefer uses.~init();
    for (func of mentions.linked_functions) uses.addFunction(func, platform)?;
    for (id of mentions.mentioned) {
        const canon = canonicalId(id);
        let skip_texts = false;
        for (other of mentions.called_with_other_texts) { if (canonicalId(other) == canon) skip_texts = true; }
        const e = entryOf(canon);
        for (m of e.loads) uses.addModule(m)?;
        for (f of e.calls) uses.addFunction(f, platform)?;
        for (f of e.implemented_by) uses.addFunction(f, platform)?;
        if (!skip_texts) { for (f of e.calls_for_texts) uses.addFunction(f, platform)?; }
        if (cls := e.cls) {
            if (proto := classData(cls).prototype) {
                for (pm of entryOf(proto).members) {
                    for (f of entryOf(pm).calls) uses.addFunction(f, platform)?;
                    for (f of entryOf(pm).implemented_by) uses.addFunction(f, platform)?;
                }
            }
        }
        if (canon == .ReflectGet || canon == .ObjectGetOwnPropertyDescriptor) {
            for (lid of ALL_BUILTINS) {
                if (isOfLanguage(lid)) { for (f of entryOf(lid).implemented_by) uses.addFunction(f, platform)?; }
            }
        }
        if (mentions.dialect == .Program) {
            if (canon == .BunInspectCustom || canon == .Buffer) uses.lets_in_what_nobody_names = true;
            if (canon == .Eval || canon == .SymbolFor) {
                for (cid of mentions.called) { if (canonicalId(cid) == canon) uses.lets_in_what_nobody_names = true; }
            }
        }
    }
    for (exp of mentions.exposed) {
        let reached = reachableEntries(allocator, exp)?;
        defer reached.deinit();
        for (rid of reached.items) {
            const e = entryOf(rid);
            for (m of e.loads) uses.addModule(m)?;
            for (f of e.calls) uses.addFunction(f, platform)?;
            for (f of e.implemented_by) uses.addFunction(f, platform)?;
            for (f of e.calls_for_texts) uses.addFunction(f, platform)?;
            switch (e.prototype) { .Builtin above => { if (isLinkedAnew(above)) uses.addModule(.NodeEvents)?; }, else => {} }
            if (rid == .GlobalThis) uses.addModule(.NodeEvents)?;
        }
        if (exp == .BunRedisClient) addPromiseCapabilities(&uses, platform)?;
    }
    for (rd of mentions.members_read) {
        for (id of ALL_BUILTINS) {
            const e = entryOf(id);
            if (e.kind != .Namespace && e.name.eql(rd)) {
                for (f of e.implemented_by) uses.addFunction(f, platform)?;
                for (f of e.calls) uses.addFunction(f, platform)?;
            }
        }
    }
    if (mentions.aliases_global_object) uses.addFunction(.ReflectGetFn, platform)?;
    if (mentions.reads_by_unknown_key) {
        for (id of ALL_BUILTINS) {
            if (isOfLanguage(id)) { for (f of entryOf(id).implemented_by) uses.addFunction(f, platform)?; }
        }
    }
    if (mentions.syntax.contains(SyntaxWithHelpers.ITERATION)) {
        uses.addFunction(.StepIteratorFn, platform)?;
        uses.addFunction(.OpenIteratorFn, platform)?;
        uses.addFunction(.CloseIteratorFn, platform)?;
        uses.addFunction(.ArrayIterNextFn, platform)?;
        uses.addFunction(.GeneratorReturnFn, platform)?;
    }
    if (mentions.syntax.contains(SyntaxWithHelpers.DECORATOR)) uses.addFunction(.DecorateClassFn, platform)?;
    if (mentions.syntax.contains(SyntaxWithHelpers.DISPOSAL)) {
        uses.addFunction(.GetDisposeMethodFn, platform)?;
        uses.addFunction(.DisposeStack, platform)?;
    }
    if (mentions.syntax.contains(SyntaxWithHelpers.PROMISE) || uses.containsFunction(.PromiseCreate)) {
        addPromiseCapabilities(&uses, platform)?;
    }
    uses.sortAll();
    return uses;
}

fn usesOf(allocator: std.mem.Allocator, mentioned: []const BuiltinId, exposed: []const BuiltinId): RuntimeUses! {
    return usesOfMentions(allocator, Mentions{ mentioned: mentioned, exposed: exposed }, LINUX);
}

fn usesOfUnseenCode(allocator: std.mem.Allocator, platform: Platforms): RuntimeUses! {
    let uses = RuntimeUses.initEmpty(allocator);
    errdefer uses.~init();
    for (m of STARTUP_MODULES) uses.addModule(m)?;
    for (id of ALL_BUILTINS) {
        if (isOfLanguage(id)) {
            const e = entryOf(id);
            for (m of e.loads) uses.addModule(m)?;
            for (f of e.calls) uses.addFunction(f, platform)?;
            for (f of e.implemented_by) uses.addFunction(f, platform)?;
        }
    }
    for (f of FUNCTIONS_OF_OPEN_REALM) uses.addFunction(f, platform)?;
    for (f of ACCESSOR_FUNCTIONS) uses.addFunction(f, platform)?;
    for (f of MODULE_LOADER_FUNCTIONS) uses.addFunction(f, platform)?;
    for (f of STARTUP_FUNCTIONS) uses.addFunction(f, platform)?;
    for (f of FUNCTIONS_FOR_ANY_HOST_OBJECT) uses.addFunction(f, platform)?;
    for (data of RUNTIME_FUNCTIONS) { if (data.role == .CalledWithoutName) uses.addFunction(data.function, platform)?; }
    uses.sortAll();
    return uses;
}

fn includes(uses: RuntimeUses, part: RuntimeUses): bool {
    for (m of part.modules.items) { if (!uses.containsModule(m)) return false; }
    for (f of part.functions.items) { if (!uses.containsFunction(f)) return false; }
    return true;
}

fn holdsCodeOf(uses: RuntimeUses, id: BuiltinId): bool {
    const own = entryOf(id).implemented_by;
    if (own.len == 0) return false;
    for (f of own) { if (!uses.containsFunction(f)) return false; }
    return true;
}

fn leadsToHost(uses: RuntimeUses): bool {
    for (f of uses.functions.items) {
        if (data := runtimeFunctionData(f)) { if (data.role == .HostBuiltin) return true; }
    }
    return false;
}

fn findClassWithOwnMethodFunctions(): ClassMethodPair? {
    for (cls of ALL_CLASSES) {
        const cd = classData(cls);
        if (ctor := cd.constructor) {
            if (proto := cd.prototype) {
                for (method of entryOf(proto).members) {
                    for (f of entryOf(method).calls) { if (!listsFunction(ctor, f)) return ClassMethodPair{ constructor: ctor, method: method }; }
                    for (f of entryOf(method).implemented_by) { if (!listsFunction(ctor, f)) return ClassMethodPair{ constructor: ctor, method: method }; }
                }
            }
        }
    }
    return null;
}

pub fn testNothingMentionedAndEntryWithoutListsAndLogging()! {
    const empty: [0]BuiltinId = undefined;
    let u0 = usesOf(std.testing.allocator, empty[0..0], empty[0..0])?;
    std.testing.expect(u0.isEmpty())?;
    const mf: [1]BuiltinId = [.MathFloor];
    let u1 = usesOf(std.testing.allocator, mf[0..], empty[0..0])?;
    std.testing.expect(u1.isEmpty())?;
    const log_ids: [2]BuiltinId = [.Console, .ConsoleLog];
    let u2 = usesOf(std.testing.allocator, log_ids[0..], empty[0..0])?;
    std.testing.expect(u2.isEmpty())?;
}

pub fn testEveryHelperOfTheCompilerComesWithSyntaxOrBuiltin()! {
    let by_syntax = usesOfMentions(std.testing.allocator, Mentions{ syntax: SyntaxWithHelpers.all() }, LINUX)?;
    let built_ins = std.array_list.Managed(BuiltinId).init(std.testing.allocator);
    defer built_ins.deinit();
    for (id of ALL_BUILTINS) {
        if (isOfLanguage(id) && !entryOf(id).flags.contains(BuiltinFlags.IS_COMPILER_HELPER)) built_ins.append(id)?;
    }
    built_ins.append(.CompilerHelpersImportRejectedByLoader)?;
    const empty: [0]BuiltinId = undefined;
    let by_builtin = usesOf(std.testing.allocator, built_ins.items, empty[0..0])?;
    let count: usize = 0;
    for (helper of ALL_BUILTINS) {
        const e = entryOf(helper);
        if (!e.flags.contains(BuiltinFlags.IS_COMPILER_HELPER)) continue;
        for (f of e.implemented_by) {
            count += 1;
            std.testing.expect(by_syntax.containsFunction(f) || by_builtin.containsFunction(f))?;
        }
    }
    std.testing.expect(count >= 6)?;
}

pub fn testListsAscendAndAreUniqueAndMentionOwnLists()! {
    const m: [3]BuiltinId = [.ProcessStdout, .ProcessStdout, .ProcessStdout];
    const exp: [2]BuiltinId = [.Process, .Process];
    let uses = usesOf(std.testing.allocator, m[0..], exp[0..])?;
    std.testing.expect(uses.modules.items.len > 0 && uses.functions.items.len > 0)?;
    let i: usize = 1;
    while (i < uses.modules.items.len) : (i += 1) {
        std.testing.expect(@intFromEnum(uses.modules.items[i - 1]) < @intFromEnum(uses.modules.items[i]))?;
    }
    let j: usize = 1;
    while (j < uses.functions.items.len) : (j += 1) {
        std.testing.expect(@intFromEnum(uses.functions.items[j - 1]) < @intFromEnum(uses.functions.items[j]))?;
    }
    const empty: [0]BuiltinId = undefined;
    const single: [1]BuiltinId = [.ProcessStdout];
    let dup = usesOf(std.testing.allocator, m[0..], empty[0..0])?;
    let one = usesOf(std.testing.allocator, single[0..], empty[0..0])?;
    std.testing.expect(dup.eql(one))?;
    std.testing.expect(one.containsModule(.NodeProcessStdio) && one.containsFunction(.StdioWrite))?;
    const pid: [1]BuiltinId = [.ProcessPid];
    let other = usesOf(std.testing.allocator, pid[0..], empty[0..0])?;
    std.testing.expect(!other.containsModule(.NodeProcessStdio))?;
}

pub fn testCallWithAnotherTextAndSecondLocation()! {
    const on_arr: [1]BuiltinId = [.EventEmitterPrototypeOn];
    const proc_arr: [1]BuiltinId = [.Process];
    const emit_arr: [1]BuiltinId = [.EventEmitterPrototypeEmit];
    const empty: [0]BuiltinId = undefined;
    let u1 = usesOf(std.testing.allocator, on_arr[0..], empty[0..0])?;
    let u2 = usesOf(std.testing.allocator, empty[0..0], proc_arr[0..])?;
    let u3 = usesOf(std.testing.allocator, emit_arr[0..], empty[0..0])?;
    std.testing.expect(u1.containsFunction(.EventOnSpecial) && u2.containsFunction(.EventOnSpecial) && !u3.containsFunction(.EventOnSpecial))?;
    const both: [2]BuiltinId = [.Process, .EventEmitterPrototypeOn];
    let u4 = usesOfMentions(std.testing.allocator, Mentions{ mentioned: both[0..], called_with_other_texts: on_arr[0..] }, LINUX)?;
    std.testing.expect(!u4.containsFunction(.EventOnSpecial))?;

    const loc_arr: [1]BuiltinId = [.DisposableStackPrototypeSymbolDispose];
    const obj_arr: [1]BuiltinId = [canonicalId(.DisposableStackPrototypeSymbolDispose)];
    std.testing.expect(loc_arr[0] != obj_arr[0])?;
    let u_loc = usesOf(std.testing.allocator, loc_arr[0..], empty[0..0])?;
    let u_obj = usesOf(std.testing.allocator, obj_arr[0..], empty[0..0])?;
    std.testing.expect(u_loc.eql(u_obj))?;
}

pub fn testExposedObjectAndPrototypeLinkedAnewAndSkipsHolder()! {
    const empty: [0]BuiltinId = undefined;
    const proc: [1]BuiltinId = [.Process];
    const stdout: [1]BuiltinId = [.ProcessStdout];
    const global: [1]BuiltinId = [.GlobalThis];
    let exp_uses = usesOf(std.testing.allocator, empty[0..0], proc[0..])?;
    let part = usesOf(std.testing.allocator, stdout[0..], empty[0..0])?;
    std.testing.expect(includes(exp_uses, part))?;
    std.testing.expect(isLinkedAnew(.ProcessPrototype) && entryOf(.ProcessPrototype).holder == null)?;
    std.testing.expect(exp_uses.containsModule(.NodeEvents))?;
    let u_glob = usesOf(std.testing.allocator, empty[0..0], global[0..])?;
    std.testing.expect(u_glob.containsModule(.NodeEvents))?;
    let mentioned = usesOf(std.testing.allocator, proc[0..], empty[0..0])?;
    std.testing.expect(!mentioned.containsModule(.NodeEvents) && !mentioned.containsModule(.NodeProcessStdio))?;

    let reached = reachableEntries(std.testing.allocator, .BunRedisClient)?;
    defer reached.deinit();
    for (r of reached.items) std.testing.expect(r != .Bun)?;
    const ctor_arr: [1]BuiltinId = [.BunRedisClient];
    const bun_arr: [1]BuiltinId = [.Bun];
    let u_redis = usesOf(std.testing.allocator, empty[0..0], ctor_arr[0..])?;
    let u_bun = usesOf(std.testing.allocator, empty[0..0], bun_arr[0..])?;
    std.testing.expect(u_redis.containsModule(.BunRedisMod) && !u_redis.containsModule(.BunSpawnMod))?;
    std.testing.expect(u_bun.containsModule(.BunSpawnMod))?;
}

pub fn testMentionedClassMethodAndCycles()! {
    const pair = findClassWithOwnMethodFunctions().?;
    const empty: [0]BuiltinId = undefined;
    const ctor_arr: [1]BuiltinId = [pair.constructor];
    const meth_arr: [1]BuiltinId = [pair.method];
    let u_ctor = usesOf(std.testing.allocator, ctor_arr[0..], empty[0..0])?;
    let u_meth = usesOf(std.testing.allocator, meth_arr[0..], empty[0..0])?;
    for (f of entryOf(pair.method).calls) {
        std.testing.expect(u_ctor.containsFunction(f) && u_meth.containsFunction(f))?;
    }
    std.testing.expectEqual(BuiltinId.Array, canonicalId(.ArrayPrototypeConstructor))?;
    const glob: [1]BuiltinId = [.GlobalThis];
    let everything = usesOf(std.testing.allocator, empty[0..0], glob[0..])?;
    const targets: [3]BuiltinId = [.Process, .Bun, .Console];
    for (tid of targets) {
        const arr: [1]BuiltinId = [tid];
        let p = usesOf(std.testing.allocator, empty[0..0], arr[0..])?;
        std.testing.expect(includes(everything, p))?;
    }
}

pub fn testLanguageUnseenCodeEngineAndHelpersAndPlatforms()! {
    let language = usesOfUnseenCode(std.testing.allocator, LINUX)?;
    std.testing.expectEqual(@as(usize, 1), language.modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.StartupCore, language.modules.items[0])?;
    for (helper of entryOf(.CompilerHelpers).members) {
        for (f of entryOf(helper).implemented_by) std.testing.expect(language.containsFunction(f))?;
    }
    const win_arr: [1]RuntimeFunction = [.WindowsOnlyFn];
    let on_linux = usesOfMentions(std.testing.allocator, Mentions{ linked_functions: win_arr[0..] }, LINUX)?;
    let on_windows = usesOfMentions(std.testing.allocator, Mentions{ linked_functions: win_arr[0..] }, Platforms.WINDOWS)?;
    std.testing.expect(on_linux.isEmpty() && on_windows.functions.items.len == 1)?;
    const linked: [3]RuntimeFunction = [.EventEmit, .StdioWrite, .EventEmit];
    let u_linked = usesOfMentions(std.testing.allocator, Mentions{ linked_functions: linked[0..] }, LINUX)?;
    std.testing.expectEqual(@as(usize, 2), u_linked.functions.items.len)?;
    std.testing.expectEqual(RuntimeFunction.StdioWrite, u_linked.functions.items[0])?;
    std.testing.expectEqual(RuntimeFunction.EventEmit, u_linked.functions.items[1])?;
}

pub fn testNativeClassesPromisesAndHostSymbols()! {
    const empty: [0]BuiltinId = undefined;
    const native_ids: [5]BuiltinId = [.RangeError, .Date, .WeakMap, .Symbol, .FunctionPrototypeBind];
    for (id of native_ids) {
        const arr: [1]BuiltinId = [id];
        let u = usesOf(std.testing.allocator, arr[0..], empty[0..0])?;
        std.testing.expect(u.isEmpty())?;
    }
    const prep: [1]BuiltinId = [.ErrorPrepareStackTrace];
    let u_prep = usesOf(std.testing.allocator, prep[0..], empty[0..0])?;
    std.testing.expect(u_prep.containsFunction(.ArrayIterNextFn))?;
    const prom: [1]BuiltinId = [.Promise];
    const warn: [1]BuiltinId = [.WarningsOfRejections];
    let u_prom = usesOf(std.testing.allocator, prom[0..], empty[0..0])?;
    let u_warn = usesOf(std.testing.allocator, warn[0..], warn[0..])?;
    std.testing.expect(!u_prom.containsFunction(.RejectionWarn) && u_warn.containsFunction(.RejectionWarn))?;
    const non_prom: [4]BuiltinId = [.CompilerHelpersOpenIterator, .CompilerHelpersStepIterator, .CompilerHelpersCloseIterator, .CompilerHelpersDecorateClass];
    for (h of non_prom) {
        const arr: [1]BuiltinId = [h];
        let u = usesOf(std.testing.allocator, arr[0..], empty[0..0])?;
        std.testing.expect(!u.containsFunction(.PromiseCreate))?;
    }
    const rej: [1]BuiltinId = [.CompilerHelpersImportRejectedByLoader];
    let u_rej = usesOf(std.testing.allocator, rej[0..], empty[0..0])?;
    std.testing.expect(u_rej.containsFunction(.PromiseCreate))?;
    const sym_ids: [3]BuiltinId = [.SymbolFor, .ReflectOwnKeys, .ObjectGetOwnPropertyDescriptors];
    for (id of sym_ids) {
        const arr: [1]BuiltinId = [id];
        let u = usesOf(std.testing.allocator, arr[0..], empty[0..0])?;
        std.testing.expectEqual(@as(usize, 0), u.modules.items.len)?;
    }
}

pub fn testNameReadGlobalAliasUnknownKeyAndSyntaxHelpers()! {
    const map_names: [1]BuiltinName = [entryOf(.ArrayPrototypeMap).name];
    let u_map = usesOfMentions(std.testing.allocator, Mentions{ members_read: map_names[0..] }, LINUX)?;
    std.testing.expect(holdsCodeOf(u_map, .ArrayPrototypeMap) && holdsCodeOf(u_map, .IteratorPrototypeMap))?;
    std.testing.expect(!holdsCodeOf(u_map, .ArrayPrototypeFilter) && !leadsToHost(u_map))?;

    const get_names: [1]BuiltinName = [entryOf(.ReflectGet).name];
    let u_get = usesOfMentions(std.testing.allocator, Mentions{ members_read: get_names[0..] }, LINUX)?;
    std.testing.expect(!holdsCodeOf(u_get, .ReflectGet))?;

    let u_alias = usesOfMentions(std.testing.allocator, Mentions{ aliases_global_object: true }, LINUX)?;
    std.testing.expect(holdsCodeOf(u_alias, .ReflectGet) && !holdsCodeOf(u_alias, .ArrayPrototypeMap))?;

    let by_key = usesOfMentions(std.testing.allocator, Mentions{ reads_by_unknown_key: true }, LINUX)?;
    let unseen = usesOfUnseenCode(std.testing.allocator, LINUX)?;
    std.testing.expect(!includes(by_key, unseen))?;

    let walk = usesOfMentions(std.testing.allocator, Mentions{ syntax: SyntaxWithHelpers.ITERATION }, LINUX)?;
    std.testing.expect(holdsCodeOf(walk, .CompilerHelpersStepIterator) && holdsCodeOf(walk, .ArrayIteratorPrototypeNext) && holdsCodeOf(walk, .GeneratorPrototypeReturn) && !holdsCodeOf(walk, .CompilerHelpersDecorateClass) && !leadsToHost(walk))?;
    let deco = usesOfMentions(std.testing.allocator, Mentions{ syntax: SyntaxWithHelpers.DECORATOR }, LINUX)?;
    std.testing.expect(holdsCodeOf(deco, .CompilerHelpersDecorateClass) && !holdsCodeOf(deco, .CompilerHelpersStepIterator))?;
    let disp = usesOfMentions(std.testing.allocator, Mentions{ syntax: SyntaxWithHelpers.DISPOSAL }, LINUX)?;
    std.testing.expect(holdsCodeOf(disp, .CompilerHelpersGetDisposeMethod) && holdsCodeOf(disp, .DisposableStackPrototypeDispose))?;
}

pub fn testPromiseCreatorsLanguageClassesAndProgramDialect()! {
    let awaited = usesOfMentions(std.testing.allocator, Mentions{ syntax: SyntaxWithHelpers.PROMISE }, LINUX)?;
    std.testing.expect(holdsCodeOf(awaited, .PromiseAll) && holdsCodeOf(awaited, .PromiseTry) && !leadsToHost(awaited))?;
    const async_names: [1]BuiltinName = [entryOf(.ArrayFromAsync).name];
    let made = usesOfMentions(std.testing.allocator, Mentions{ members_read: async_names[0..] }, LINUX)?;
    std.testing.expect(holdsCodeOf(made, .PromiseAll) && holdsCodeOf(made, .PromiseTry))?;
    const empty: [0]BuiltinId = undefined;
    const lang_ids: [7]BuiltinId = [.Error, .Map, .Set, .Date, .JsonBuiltin, .RegExp, .WeakMap];
    for (id of lang_ids) {
        const arr: [1]BuiltinId = [id];
        let u = usesOf(std.testing.allocator, arr[0..], empty[0..0])?;
        std.testing.expect(!leadsToHost(u))?;
    }
    const dyn_ids: [2]BuiltinId = [.Eval, .SymbolFor];
    for (id of dyn_ids) {
        const arr: [1]BuiltinId = [id];
        let pc = usesOfMentions(std.testing.allocator, Mentions{ mentioned: arr[0..], called: arr[0..], dialect: .Program }, LINUX)?;
        let rc = usesOfMentions(std.testing.allocator, Mentions{ mentioned: arr[0..], called: arr[0..], dialect: .Runtime }, LINUX)?;
        let pu = usesOfMentions(std.testing.allocator, Mentions{ mentioned: arr[0..], called: empty[0..0], dialect: .Program }, LINUX)?;
        std.testing.expect(pc.lets_in_what_nobody_names && !rc.lets_in_what_nobody_names && !pu.lets_in_what_nobody_names)?;
    }
    const host_ids: [2]BuiltinId = [.BunInspectCustom, .Buffer];
    for (id of host_ids) {
        const arr: [1]BuiltinId = [id];
        let po = usesOfMentions(std.testing.allocator, Mentions{ mentioned: arr[0..], dialect: .Program }, LINUX)?;
        let ro = usesOfMentions(std.testing.allocator, Mentions{ mentioned: arr[0..], dialect: .Runtime }, LINUX)?;
        std.testing.expect(po.lets_in_what_nobody_names && !ro.lets_in_what_nobody_names)?;
    }
    const log_arr: [1]BuiltinId = [.ConsoleLog];
    let lu = usesOfMentions(std.testing.allocator, Mentions{ mentioned: log_arr[0..], called: log_arr[0..], dialect: .Program }, LINUX)?;
    std.testing.expect(!lu.lets_in_what_nobody_names)?;
}
