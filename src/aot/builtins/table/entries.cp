// Source: bun-v1.5.0 src/aot/builtins/table/entries.rs | Eco: standalone

import ids from "./ids.cp";
import ir from "../../ir/mod.cp";

pub const BuiltinClass = ids.BuiltinClass;
pub const BuiltinId = ids.BuiltinId;
pub const BuiltinName = ids.BuiltinName;
pub const RuntimeFunction = ids.RuntimeFunction;
pub const RuntimeModule = ids.RuntimeModule;
pub const ContentsSlot = ir.ContentsSlot;

pub enum BuiltinKind: u8 {
    Namespace,
    Constructor,
    Function,
    Prototype,
    Method,
    Accessor,
    DataProperty,
    Constant,
    NativeBinding,
}

pub enum Origin: u8 {
    Engine,
    Host,
}

pub enum Scope: u8 {
    Realm,
    Module,
}

pub enum Mutability: u8 {
    ChangesOnItsOwn = 0,
    ConstantUnlessWritten = 1,
    AlwaysLocked = 2,
}

pub union(enum) Prototype {
    Unknown,
    Null,
    Builtin: BuiltinId,
}

pub struct Platforms {
    raw: u8 = 0,

    static const DARWIN: Platforms = Platforms{ raw: 1 << 0 };
    static const LINUX: Platforms = Platforms{ raw: 1 << 1 };
    static const WINDOWS: Platforms = Platforms{ raw: 1 << 2 };
    static const FREEBSD: Platforms = Platforms{ raw: 1 << 3 };
    static const ANDROID: Platforms = Platforms{ raw: 1 << 4 };

    static fn all(): Platforms { return Platforms{ raw: 0b11111 }; }
    static fn empty(): Platforms { return Platforms{ raw: 0 }; }
    fn bits(): u8 { return _.raw; }
    fn contains(other: Platforms): bool { return (_.raw & other.raw) == other.raw; }
    fn union_with(other: Platforms): Platforms { return Platforms{ raw: _.raw | other.raw }; }
}

pub struct BuiltinFlags {
    raw: u16 = 0,

    static const LISTS_ALL_MEMBERS: BuiltinFlags = BuiltinFlags{ raw: 1 << 0 };
    static const IS_GLOBAL_OBJECT: BuiltinFlags = BuiltinFlags{ raw: 1 << 1 };
    static const IS_LOCKED_OBJECT: BuiltinFlags = BuiltinFlags{ raw: 1 << 2 };
    static const REQUIRES_HOLDER_AS_THIS: BuiltinFlags = BuiltinFlags{ raw: 1 << 3 };
    static const IS_DETERMINISTIC: BuiltinFlags = BuiltinFlags{ raw: 1 << 4 };
    static const HAS_PRIVATE_ALIAS: BuiltinFlags = BuiltinFlags{ raw: 1 << 5 };
    static const IS_OWN_PROPERTY_OF_INSTANCES: BuiltinFlags = BuiltinFlags{ raw: 1 << 6 };
    static const IS_LAZILY_CREATED: BuiltinFlags = BuiltinFlags{ raw: 1 << 7 };
    static const STARTS_INSTANCE: BuiltinFlags = BuiltinFlags{ raw: 1 << 8 };
    static const LOADS_MODULE_BY_NAME: BuiltinFlags = BuiltinFlags{ raw: 1 << 9 };
    static const EVALUATES_TEXT: BuiltinFlags = BuiltinFlags{ raw: 1 << 10 };
    static const RUNS_UNSEEN_CODE: BuiltinFlags = BuiltinFlags{ raw: 1 << 11 };
    static const IS_COMPILER_HELPER: BuiltinFlags = BuiltinFlags{ raw: 1 << 12 };
    static const IS_DEFAULT_EXPORT: BuiltinFlags = BuiltinFlags{ raw: 1 << 13 };
    static const HAS_LOCKED_MEMBERS: BuiltinFlags = BuiltinFlags{ raw: 1 << 14 };
    static const IS_CLOSED_TO_OTHER_NAMES: BuiltinFlags = BuiltinFlags{ raw: 1 << 15 };

    static fn empty(): BuiltinFlags { return BuiltinFlags{ raw: 0 }; }
    fn bits(): u16 { return _.raw; }
    fn contains(other: BuiltinFlags): bool { return (_.raw & other.raw) == other.raw; }
    fn union_with(other: BuiltinFlags): BuiltinFlags { return BuiltinFlags{ raw: _.raw | other.raw }; }
}

pub struct ModuleLoad {
    module: RuntimeModule,
    exports_read: ([]const string)?,
}

pub struct StartupLoad {
    module: RuntimeModule,
    exports_read: ([]const string)?,
}

pub struct BuiltinEntry {
    kind: BuiltinKind,
    origin: Origin,
    scope: Scope,
    mutability: Mutability,
    platforms: Platforms,
    flags: BuiltinFlags,
    is_added_at_first_read: bool,
    holder: BuiltinId?,
    name: BuiltinName,
    prototype: Prototype,
    @"class": BuiltinClass?,
    module: RuntimeModule?,
    same_object_as: BuiltinId?,
    first_member: u16,
    member_count: u16,
    dependencies: u16,
}

pub struct CallsForTexts {
    argument: u8,
    texts: []const BuiltinName,
    calls: []const RuntimeFunction,
}

pub struct IntegerOperand {
    least: i64,
    most: i64,
    may_be_left_out: bool,
}

pub struct PrimitivesFurtherOperand {
    @"null": bool,
    boolean: bool,
    number: bool,
    str: bool,
}

pub union(enum) WrittenOperand {
    Function,
    Integer: IntegerOperand,
    Any,
    AnyFurther,
    PrimitivesFurther: PrimitivesFurtherOperand,
}

pub struct QuietCall {
    operands: []const WrittenOperand,
    answers_primitive: bool,
}

pub struct Dependencies {
    loads: []const ModuleLoad,
    calls: []const RuntimeFunction,
    calls_for_texts: []const CallsForTexts,
    calls_where_call_runs_other_code: []const RuntimeFunction,
    calls_that_run_no_other_code: []const QuietCall,
    implemented_by: []const RuntimeFunction,
    guessed: []const RuntimeFunction,
}

pub struct TypeName {
    path: []const string,
    is_view: bool,
    type_arguments: []const ContentsSlot?,
}

pub struct ClassData {
    parent: BuiltinClass?,
    constructor: BuiltinId?,
    prototype: BuiltinId?,
    has_instance_test: bool,
    contents: []const ContentsSlot,
    type_names: []const TypeName,
}

pub struct ModuleFlags {
    raw: u8 = 0,

    static const HAS_SOURCE: ModuleFlags = ModuleFlags{ raw: 1 << 0 };
    static const HAS_OPEN_NAMESPACE: ModuleFlags = ModuleFlags{ raw: 1 << 1 };
    static const LISTS_ALL_EXPORTS: ModuleFlags = ModuleFlags{ raw: 1 << 2 };
    static const IS_ES_MODULE: ModuleFlags = ModuleFlags{ raw: 1 << 3 };
    static const IS_PUBLIC: ModuleFlags = ModuleFlags{ raw: 1 << 4 };

    static fn empty(): ModuleFlags { return ModuleFlags{ raw: 0 }; }
    fn bits(): u8 { return _.raw; }
    fn contains(other: ModuleFlags): bool { return (_.raw & other.raw) == other.raw; }
    fn union_with(other: ModuleFlags): ModuleFlags { return ModuleFlags{ raw: _.raw | other.raw }; }
}

pub struct ModuleData {
    namespace: BuiltinId,
    specifier: string,
    flags: ModuleFlags,
    exports_holding_module_object: []const BuiltinName,
    exports_held_by_namespace: []const BuiltinName,
}

pub enum RuntimeFunctionRole: u8 {
    EngineBuiltin,
    HostBuiltin,
    CompilerFunction,
    Model,
}

pub struct RuntimeFunctionData {
    function: RuntimeFunction,
    role: RuntimeFunctionRole,
    file: string,
    export_name: string,
    platforms: Platforms,
}

pub enum HostReadContext: u8 {
    EntryPoint,
    Worker,
    Preload,
    Plugin,
    TestFile,
}

pub struct HostReadPassedTo {
    builtin: BuiltinId,
    argument: u8,
}

pub union(enum) HostReadUse {
    Inspected,
    Called,
    PassedTo: HostReadPassedTo,
}

pub struct HostRead {
    context: HostReadContext,
    export_name: BuiltinName,
    read_use: HostReadUse,
    names_looked_for: []const BuiltinName,
}
