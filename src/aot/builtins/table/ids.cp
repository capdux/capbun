// Source: bun-v1.5.0 src/aot/builtins/table/ids.rs | Eco: standalone

pub const CODEGEN_IDS_FILE: string = "aot_builtin_ids.rs";

pub const NAME_COUNT: usize = 0;
pub const BUILTIN_COUNT: usize = 26;
pub const CLASS_COUNT: usize = 1;
pub const MODULE_COUNT: usize = 1;
pub const CHECKED_JS_TYPE_COUNT: usize = 1;
pub const LINK_TIME_CONSTANT_COUNT: usize = 1;

pub struct BuiltinName {
    raw: u32 = 0,
    static const COUNT: u32 = @intCast(NAME_COUNT);
    fn to_wire(): u32 { return _.raw; }
    static fn from_wire(word: u32): BuiltinName? { return if (word < BuiltinName.COUNT) BuiltinName{ raw: word } else null; }
    fn eql(other: BuiltinName): bool { return _.raw == other.raw; }
    fn cmp(other: BuiltinName): std.math.Order { return std.math.order(_.raw, other.raw); }
}

pub struct RuntimeFunction {
    raw: u32 = 0,
    fn to_wire(): u32 { return _.raw; }
    fn eql(other: RuntimeFunction): bool { return _.raw == other.raw; }
    fn cmp(other: RuntimeFunction): std.math.Order { return std.math.order(_.raw, other.raw); }
}

pub enum BuiltinId: u32 {
    GlobalThis = 0, Bun = 1, BunTestJestResetModules = 2, BunTestViResetModules = 3,
    BunTestVitestViResetModules = 4, BunTestMock = 5, BunTestJestUseFakeTimers = 6,
    BunTestViUseFakeTimers = 7, BunTestVitestViUseFakeTimers = 8, BunTestViStubGlobal = 9,
    BunTestVitestViStubGlobal = 10, Expect = 11, ExpectPrototype = 12, ExpectStaticPrototype = 13,
    FunctionPrototype = 14, ObjectSetPrototypeOf = 15, ReflectSetPrototypeOf = 16, ObjectCreate = 17,
    NodeUtilInherits = 18, PrivateGlobalsToClass = 19, ObjectAssign = 20, ObjectDefineProperty = 21,
    ReflectDefineProperty = 22, ObjectDefineProperties = 23, FunctionPrototypeCall = 24,
    FunctionPrototypeApply = 25,

    const COUNT: u32 = @intCast(BUILTIN_COUNT);
    const ALL: [26]BuiltinId = [
        .GlobalThis, .Bun, .BunTestJestResetModules, .BunTestViResetModules,
        .BunTestVitestViResetModules, .BunTestMock, .BunTestJestUseFakeTimers,
        .BunTestViUseFakeTimers, .BunTestVitestViUseFakeTimers, .BunTestViStubGlobal,
        .BunTestVitestViStubGlobal, .Expect, .ExpectPrototype, .ExpectStaticPrototype,
        .FunctionPrototype, .ObjectSetPrototypeOf, .ReflectSetPrototypeOf, .ObjectCreate,
        .NodeUtilInherits, .PrivateGlobalsToClass, .ObjectAssign, .ObjectDefineProperty,
        .ReflectDefineProperty, .ObjectDefineProperties, .FunctionPrototypeCall,
        .FunctionPrototypeApply,
    ];

    fn to_wire(): u32 { return @intFromEnum(_); }
    fn index(): usize { return usize(@intFromEnum(_)); }
    fn token_name(): string { return BUILTIN_TOKENS[_.index()]; }
    static fn default(): BuiltinId { return BuiltinId.ALL[0]; }
    static fn from_wire(word: u32): BuiltinId? {
        const all_ids = BuiltinId.ALL;
        return if (usize(word) < all_ids.len) all_ids[usize(word)] else null;
    }
    static fn from_name(target: string): BuiltinId? { return binarySearchByToken(BuiltinId, BUILTINS_BY_TOKEN[0..], target); }
}

pub enum BuiltinClass: u32 {
    Object = 0,
    const COUNT: u32 = @intCast(CLASS_COUNT);
    const ALL: [1]BuiltinClass = [ .Object ];
    fn to_wire(): u32 { return @intFromEnum(_); }
    fn index(): usize { return usize(@intFromEnum(_)); }
    fn token_name(): string { return CLASS_TOKENS[_.index()]; }
    static fn default(): BuiltinClass { return BuiltinClass.ALL[0]; }
    static fn from_wire(word: u32): BuiltinClass? { return if (usize(word) < BuiltinClass.ALL.len) BuiltinClass.ALL[usize(word)] else null; }
    static fn from_name(target: string): BuiltinClass? { return binarySearchByToken(BuiltinClass, CLASSES_BY_TOKEN[0..], target); }
}

pub enum RuntimeModule: u32 {
    Bun = 0,
    const COUNT: u32 = @intCast(MODULE_COUNT);
    const ALL: [1]RuntimeModule = [ .Bun ];
    fn to_wire(): u32 { return @intFromEnum(_); }
    fn index(): usize { return usize(@intFromEnum(_)); }
    fn token_name(): string { return MODULE_TOKENS[_.index()]; }
    fn registry_id(): u32 { return _.to_wire(); }
    static fn default(): RuntimeModule { return RuntimeModule.ALL[0]; }
    static fn from_wire(word: u32): RuntimeModule? { return if (usize(word) < RuntimeModule.ALL.len) RuntimeModule.ALL[usize(word)] else null; }
    static fn from_registry_id(id: u32): RuntimeModule? { return RuntimeModule.from_wire(id); }
    static fn from_name(target: string): RuntimeModule? { return binarySearchByToken(RuntimeModule, MODULES_BY_TOKEN[0..], target); }
}

pub enum CheckedJSType: u32 {
    Object = 0,
    const COUNT: u32 = @intCast(CHECKED_JS_TYPE_COUNT);
    const ALL: [1]CheckedJSType = [ .Object ];
    fn to_wire(): u32 { return @intFromEnum(_); }
    static fn default(): CheckedJSType { return CheckedJSType.ALL[0]; }
    static fn from_wire(word: u32): CheckedJSType? { return if (usize(word) < CheckedJSType.ALL.len) CheckedJSType.ALL[usize(word)] else null; }
}

pub enum LinkTimeConstant: u32 {
    Default = 0,
    const COUNT: u32 = @intCast(LINK_TIME_CONSTANT_COUNT);
    const ALL: [1]LinkTimeConstant = [ .Default ];
    fn to_wire(): u32 { return @intFromEnum(_); }
    static fn default(): LinkTimeConstant { return LinkTimeConstant.ALL[0]; }
    static fn from_wire(word: u32): LinkTimeConstant? { return if (usize(word) < LinkTimeConstant.ALL.len) LinkTimeConstant.ALL[usize(word)] else null; }
}

fn binarySearchByToken(comptime T: type, sorted: []const T, target: string): T? {
    let low: usize = 0;
    let high: usize = sorted.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = std.mem.order(u8, sorted[mid].token_name(), target);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return sorted[mid]; }
    }
    return null;
}

pub const BUILTIN_TOKENS: [26]string = [
    "GlobalThis", "Bun", "BunTestJestResetModules", "BunTestViResetModules",
    "BunTestVitestViResetModules", "BunTestMock", "BunTestJestUseFakeTimers",
    "BunTestViUseFakeTimers", "BunTestVitestViUseFakeTimers", "BunTestViStubGlobal",
    "BunTestVitestViStubGlobal", "Expect", "ExpectPrototype", "ExpectStaticPrototype",
    "FunctionPrototype", "ObjectSetPrototypeOf", "ReflectSetPrototypeOf", "ObjectCreate",
    "NodeUtilInherits", "PrivateGlobalsToClass", "ObjectAssign", "ObjectDefineProperty",
    "ReflectDefineProperty", "ObjectDefineProperties", "FunctionPrototypeCall",
    "FunctionPrototypeApply",
];
pub const BUILTINS_BY_TOKEN: [0]BuiltinId = [];
pub const CLASS_TOKENS: [1]string = [ "Object" ];
pub const CLASSES_BY_TOKEN: [1]BuiltinClass = [ .Object ];
pub const MODULE_TOKENS: [1]string = [ "Bun" ];
pub const MODULES_BY_TOKEN: [1]RuntimeModule = [ .Bun ];
