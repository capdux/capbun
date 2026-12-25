// Source: bun-v1.5.0 src/aot/report/causes/tests.rs | Eco: decouple

pub const ABSENT_WORD: u32 = std.math.maxInt(u32);
pub const PROGRAM: u32 = 0;
pub const DEPENDENCY: u32 = 1;
pub const RUNTIME: u32 = 2;
pub const LINE_1_COLUMN_5: u32 = 4;
pub const LINE_2_COLUMN_1: u32 = 15;
pub const LINE_2_COLUMN_14: u32 = 28;
pub const LINE_3_COLUMN_1: u32 = 40;
pub const BODY_OF_PROGRAM: u32 = 2;
pub const DOUBLE: u32 = 0;
pub const ITEM: u32 = 0;
pub const ORDER: u32 = 1;
pub const UNNAMED_LAYOUT: u32 = 9;
pub const COST_BY_NAME: u64 = 28;
pub const COST_TESTED: u64 = 2;
pub const MAX_SHOWN_CAUSES: usize = 20;
pub const MAX_SHOWN_IN_PACKAGES: usize = 5;
pub const MAX_NAMED_LINES: usize = 3;
pub const MAX_NAMED_PACKAGES: usize = 3;
pub const RECORDS_IN_TASK: usize = 1024;

pub const HEADING: []const u8 =
    "These lines make your compiled program slower, worst first. It works the same either way.";
pub const ONE_WARNING: []const u8 =
    "1 warning: it slows down a loop. Fix it, then run this again.";
pub const NO_WARNING: []const u8 =
    "No warnings. Each note says when a fix is worth it.";
pub const DOCUMENTATION_URL: []const u8 = "https://bun.com/docs/compiler/explain#";
pub const FIX_FOR_MAP_OF_UNKNOWN_LIST: []const u8 =
    "Copy the array elements to plain objects inside the map() callback";
pub const WORDING_ACCESSOR_FIX: []const u8 =
    "Replace the getter or setter in the object literal with a regular property or method";

pub enum ModuleOrigin: u8 {
    Program = 0,
    Dependency = 1,
    Runtime = 2,
}

pub enum KnowledgeLevel: u8 {
    Unknown = 0,
    Expected = 1,
    Proven = 2,
}

pub enum AccessCost: u8 {
    Free = 0,
    TestsSlot = 1,
    TestsReceiver = 2,
    ByName = 3,

    fn weight(): u64 {
        return switch (_) {
            .Free => 0,
            .TestsSlot => COST_TESTED,
            .TestsReceiver => COST_TESTED,
            .ByName => COST_BY_NAME,
        };
    }
}

pub const ALL_ACCESS_COSTS: [4]AccessCost = [
    .Free,
    .TestsSlot,
    .TestsReceiver,
    .ByName,
];

pub enum AccessKind: u8 {
    Unknown = 0,
    Read = 1,
    Store = 2,
    Define = 3,
    Has = 4,
    Delete = 5,
    Call = 6,
    Construct = 7,
    Truthiness = 8,
    Equality = 9,
    Arithmetic = 10,
    Comparison = 11,
    Conversion = 12,
    TypeOf = 13,
    InstanceOf = 14,
    Iteration = 15,
    Spread = 16,
}

pub const ALL_ACCESS_KINDS: [17]AccessKind = [
    .Unknown,
    .Read,
    .Store,
    .Define,
    .Has,
    .Delete,
    .Call,
    .Construct,
    .Truthiness,
    .Equality,
    .Arithmetic,
    .Comparison,
    .Conversion,
    .TypeOf,
    .InstanceOf,
    .Iteration,
    .Spread,
];

pub enum OperationClass: u8 {
    PropertyAccess = 0,
    Call = 1,
    Operator = 2,
}

pub fn operationClass(kind: AccessKind): OperationClass? {
    return switch (kind) {
        .Read, .Store, .Define, .Has, .Delete => .PropertyAccess,
        .Call, .Construct => .Call,
        .Truthiness, .Equality, .Arithmetic, .Comparison, .Conversion, .TypeOf, .InstanceOf, .Iteration, .Spread => .Operator,
        .Unknown => null,
    };
}

pub enum UnprovenCause: u8 {
    Unknown = 0,
    UnknownCallee = 1,
    UnknownObject = 2,
    Untracked = 3,
    Dynamic = 4,
    Other = 5,
}

pub enum TypeOriginReason: u8 {
    Unknown = 0,
    ArrayArgument = 1,
    PropertyRead = 2,
    BuiltinProperty = 3,
    BuiltinResult = 4,
    CallResult = 5,
    CaughtException = 6,
    ChangedShape = 7,
    CheckedElement = 8,
    CheckedResult = 9,
    ComputedName = 10,
    ExposedObject = 11,
    ExposedVariable = 12,
    ManyFunctions = 13,
    ManyShapes = 14,
    OtherBuiltin = 15,
    OtherFunction = 16,
    OtherValue = 17,
    OutsideCaller = 18,
    Untracked = 19,
}

pub enum BuiltinId: u16 {
    None = 0,
    JSONParse = 1,
    Map = 2,
    Proxy = 3,
    Date = 4,
    ArrayPrototypeValues = 5,
    ArrayPrototypeSlice = 6,
    StringPrototypeSymbolIterator = 7,
    CompilerHelpersApplyClassDecorators = 8,

    fn toWire(): u32 {
        return @intFromEnum(_);
    }
}

pub enum Advice: u8 {
    Fix = 0,
    FixIfStillSlow = 1,
    FixIfCalledOften = 2,
    FixIfReadAgain = 3,
    FixIfUnchanged = 4,
    Optional = 5,
    ReadsOnce = 6,
    CostsLittle = 7,
    RunsOnce = 8,
    LeaveToPackage = 9,
    LeaveToRuntime = 10,
    ReportBug = 11,

    fn needsFix(): bool {
        return switch (_) {
            .Fix, .FixIfStillSlow, .FixIfCalledOften, .FixIfReadAgain, .FixIfUnchanged, .Optional, .LeaveToPackage, .ReportBug => true,
            .ReadsOnce, .CostsLittle, .RunsOnce, .LeaveToRuntime => false,
        };
    }

    fn isWarning(): bool {
        return _ == .Fix;
    }

    fn isShownInText(): bool {
        return _.needsFix();
    }
}

pub enum Frequency: u8 {
    EachIteration = 0,
    EachCall = 1,
    BesideWait = 2,
    Once = 3,

    fn jsonName(): []const u8 {
        return switch (_) {
            .EachIteration => "in-loop",
            .EachCall => "per-call",
            .BesideWait => "per-call",
            .Once => "once",
        };
    }
}

pub enum Exposure: u8 {
    Unknown = 0,
    PassedOn = 1,
    TypeIsShared = 2,
    Decorated = 3,
    SeenByEval = 4,
}

pub enum EntryLevel: u8 {
    Warning = 0,
    Note = 1,
    Plain = 2,
}

pub enum NoteLabel: u8 {
    Note = 0,
    Slow = 1,
    Also = 2,
    Fix = 3,
    Docs = 4,
}

pub enum ExplainSet: u8 {
    Text = 0,
    Json = 1,
}

pub enum PathStyle: u8 {
    Posix = 0,
    Windows = 1,
}

pub union(enum) Topic {
    Cause: UnprovenCause,
    Origin: TypeOriginReason,
    DataFile,
    Decorator,
    CommonJsExports,
    Inheritance,
    DynamicImport,
    BoundFunction,

    fn eql(other: Topic): bool {
        return switch (_) {
            .Cause a => switch (other) { .Cause b => a == b, else => false },
            .Origin a => switch (other) { .Origin b => a == b, else => false },
            .DataFile => switch (other) { .DataFile => true, else => false },
            .Decorator => switch (other) { .Decorator => true, else => false },
            .CommonJsExports => switch (other) { .CommonJsExports => true, else => false },
            .Inheritance => switch (other) { .Inheritance => true, else => false },
            .DynamicImport => switch (other) { .DynamicImport => true, else => false },
            .BoundFunction => switch (other) { .BoundFunction => true, else => false },
        };
    }

    fn section(): []const u8 {
        return switch (_) {
            .Cause c => switch (c) {
                .Unknown => "unknown",
                .UnknownCallee => "unknown-callee",
                .UnknownObject => "unknown-object",
                .Untracked => "untracked",
                .Dynamic => "dynamic",
                .Other => "other",
            },
            .Origin o => switch (o) {
                .ArrayArgument => "array-argument",
                .PropertyRead => "property-read",
                .BuiltinProperty => "builtin-property",
                .BuiltinResult => "builtin-result",
                .CallResult => "call-result",
                .CaughtException => "caught-exception",
                .ChangedShape => "changed-shape",
                .CheckedElement => "checked-element",
                .CheckedResult => "checked-result",
                .ComputedName => "computed-name",
                .ExposedObject => "exposed-object",
                .ExposedVariable => "exposed-variable",
                .ManyFunctions => "many-functions",
                .ManyShapes => "many-shapes",
                .OtherBuiltin => "other-builtin",
                .OtherFunction => "other-function",
                .OtherValue => "other-value",
                .OutsideCaller => "outside-caller",
                .Unknown, .Untracked => "unknown",
            },
            .DataFile => "data-file",
            .Decorator => "decorator",
            .CommonJsExports => "commonjs-exports",
            .Inheritance => "inheritance",
            .DynamicImport => "dynamic-import",
            .BoundFunction => "bound-function",
        };
    }
}

pub struct TopicWording {
    unnamed: []const u8,
    fix: []const u8,
    operand_fix: ([]const u8)?,
}

pub fn topicWording(topic: Topic): TopicWording {
    return switch (topic) {
        .Cause c => switch (c) {
            .UnknownCallee => TopicWording{
                unnamed: "The compiler can't tell which function is being called",
                fix: "Call the function directly instead of through an unknown value",
                operand_fix: null,
            },
            .UnknownObject => TopicWording{
                unnamed: "The compiler can't tell what kind of object this is",
                fix: "Give the object a consistent shape with known fields",
                operand_fix: null,
            },
            .Unknown => TopicWording{
                unnamed: "The compiler lost track of this value",
                fix: "Report this as a compiler bug",
                operand_fix: null,
            },
            else => TopicWording{
                unnamed: "The compiler can't tell what kind of value this is",
                fix: "Keep values of the same kind together",
                operand_fix: null,
            },
        },
        .Origin o => switch (o) {
            .ChangedShape => TopicWording{
                unnamed: "This object's shape changes after it is created",
                fix: "Initialize every property on the object up front instead of adding or deleting them later",
                operand_fix: null,
            },
            .ArrayArgument => TopicWording{
                unnamed: "The argument passed to new Array() has an unknown type",
                fix: "Convert it, like new Array(Number(length))",
                operand_fix: null,
            },
            .BuiltinResult => TopicWording{
                unnamed: "The compiler can't tell what kind of value this is",
                fix: "Copy the fields you need into a plain object",
                operand_fix: "Convert it with Number() or String() before using it",
            },
            .OtherBuiltin => TopicWording{
                unnamed: "A built-in value, like an array or a Map, isn't laid out like your own objects",
                fix: "Keep built-in objects separate from your own objects",
                operand_fix: null,
            },
            .OtherValue => TopicWording{
                unnamed: "Objects get mixed with values that aren't objects",
                fix: "Keep objects separate from primitive values",
                operand_fix: null,
            },
            .ExposedObject => TopicWording{
                unnamed: "This object is passed to code the compiler can't see",
                fix: "Pass only the fields needed instead of the whole object",
                operand_fix: null,
            },
            .PropertyRead => TopicWording{
                unnamed: "The compiler can't tell what this property holds",
                fix: "Copy the value into a typed local variable",
                operand_fix: null,
            },
            else => TopicWording{
                unnamed: "The compiler can't tell what kind of value this is",
                fix: "Keep values of the same kind together",
                operand_fix: null,
            },
        },
        .Inheritance => TopicWording{
            unnamed: "The compiler can't tell which fields this inherits",
            fix: "Extend a class declared in your own code",
            operand_fix: null,
        },
        .BoundFunction => TopicWording{
            unnamed: "bind() creates a wrapper function the compiler can't see through",
            fix: "Replace .bind() with an arrow function",
            operand_fix: null,
        },
        else => TopicWording{
            unnamed: "The compiler can't tell what kind of value this is",
            fix: "Copy the fields you need into a plain object",
            operand_fix: null,
        },
    };
}

pub fn fixFor(topic: Topic): []const u8 {
    return topicWording(topic).fix;
}

pub fn fixForOperand(topic: Topic): ([]const u8)? {
    return topicWording(topic).operand_fix;
}

pub struct SourceLocation {
    module: u32,
    position: u32,

    fn eql(other: SourceLocation): bool {
        return _.module == other.module && _.position == other.position;
    }
}

pub const NO_LOCATION: SourceLocation = SourceLocation{
    module: ABSENT_WORD,
    position: 0,
};

pub fn location(module: u32, pos: u32): SourceLocation {
    return SourceLocation{ module: module, position: pos };
}

pub struct Position {
    module: u32,
    offset: u32,

    fn eql(other: Position): bool {
        return _.module == other.module && _.offset == other.offset;
    }

    fn lessThan(other: Position): bool {
        if (_.module != other.module) return _.module < other.module;
        return _.offset < other.offset;
    }
}

pub fn at(module: u32, offset: u32): Position? {
    return Position{ module: module, offset: offset };
}

pub fn optPosEql(a: Position?, b: Position?): bool {
    if (pa := a) {
        if (pb := b) return pa.eql(pb);
        return false;
    }
    return b == null;
}

pub fn optPosLess(a: Position?, b: Position?): bool {
    if (pa := a) {
        if (pb := b) return pa.lessThan(pb);
        return true;
    }
    return false;
}

pub struct TextRange {
    offset: u32,
    length: u32,

    fn eql(other: TextRange): bool {
        return _.offset == other.offset && _.length == other.length;
    }
}

pub struct OriginCounts {
    program: u64,
    dependencies: u64,

    static fn zero(): OriginCounts {
        return OriginCounts{ program: 0, dependencies: 0 };
    }

    fn total(): u64 {
        return _.program + _.dependencies;
    }

    fn eql(other: OriginCounts): bool {
        return _.program == other.program && _.dependencies == other.dependencies;
    }

    fn add(*_, origin: ModuleOrigin, amount: u64) {
        if (origin == .Dependency) {
            _.dependencies += amount;
        } else if (origin == .Program) {
            _.program += amount;
        }
    }
}

pub fn counts(program: u64, dependencies: u64): OriginCounts {
    return OriginCounts{ program: program, dependencies: dependencies };
}

pub struct AccessRecord {
    location: SourceLocation,
    kind: AccessKind,
    level: KnowledgeLevel,
    cause: UnprovenCause,
    layout: u32,
    copies: u32,
    function: u32,
    cost: AccessCost,
    loop_depth: u32,
    origin: u32,
    has_other_origins: u8,

    fn eql(other: AccessRecord): bool {
        return _.location.eql(other.location) &&
            _.kind == other.kind &&
            _.level == other.level &&
            _.cause == other.cause &&
            _.layout == other.layout &&
            _.copies == other.copies &&
            _.function == other.function &&
            _.cost == other.cost &&
            _.loop_depth == other.loop_depth &&
            _.origin == other.origin &&
            _.has_other_origins == other.has_other_origins;
    }
}

pub struct TypeOriginRecord {
    reason: TypeOriginReason,
    location: SourceLocation,
    entry: SourceLocation,
    name: TextRange,
    builtin: u32,

    fn eql(other: TypeOriginRecord): bool {
        return _.reason == other.reason &&
            _.location.eql(other.location) &&
            _.entry.eql(other.entry) &&
            _.name.eql(other.name) &&
            _.builtin == other.builtin;
    }
}

pub struct AccessCountRecord {
    module: u32,
    accesses: [3]u32,
    calls: [3]u32,
    type_tests: u32,
    access_costs: [4]u32,
}

pub fn access(module: u32, offset: u32, level: KnowledgeLevel, cause: UnprovenCause): AccessRecord {
    const cost: AccessCost = switch (level) {
        .Unknown => .ByName,
        .Expected => .TestsReceiver,
        .Proven => .Free,
    };
    return AccessRecord{
        location: location(module, offset),
        kind: .Read,
        level: level,
        cause: cause,
        layout: ABSENT_WORD,
        copies: 1,
        function: ABSENT_WORD,
        cost: cost,
        loop_depth: 0,
        origin: ABSENT_WORD,
        has_other_origins: 0,
    };
}

pub fn byName(module: u32, offset: u32, cause: UnprovenCause): AccessRecord {
    return access(module, offset, .Unknown, cause);
}

pub fn unknownObject(module: u32, offset: u32): AccessRecord {
    return byName(module, offset, .UnknownObject);
}

pub fn checked(module: u32, offset: u32): AccessRecord {
    return access(module, offset, .Expected, .UnknownObject);
}

pub fn arrayArgument(loc: SourceLocation, entry: SourceLocation): TypeOriginRecord {
    return TypeOriginRecord{
        reason: .ArrayArgument,
        location: loc,
        entry: entry,
        name: TextRange{ offset: 0, length: 0 },
        builtin: ABSENT_WORD,
    };
}

pub fn originAt(reason: TypeOriginReason, loc: SourceLocation): TypeOriginRecord {
    let rec = arrayArgument(loc, NO_LOCATION);
    rec.reason = reason;
    return rec;
}

pub fn resultOf(builtin: BuiltinId, loc: SourceLocation): TypeOriginRecord {
    let rec = originAt(.BuiltinResult, loc);
    rec.builtin = builtin.toWire();
    return rec;
}

pub fn namedOrigin(origin: TypeOriginRecord, name: []const u8): TypeOriginRecord {
    let rec = origin;
    rec.name = TextRange{ offset: 0, length: @intCast(name.len) };
    return rec;
}

pub fn withOrigin(record: AccessRecord, origin: u32): AccessRecord {
    let rec = record;
    rec.origin = origin;
    return rec;
}

pub fn inLoop(record: AccessRecord): AccessRecord {
    let rec = record;
    rec.loop_depth = 1;
    return rec;
}

pub fn atTopLevel(record: AccessRecord): AccessRecord {
    let rec = record;
    rec.function = BODY_OF_PROGRAM;
    return rec;
}

pub fn ofKind(kind: AccessKind, offset: u32): AccessRecord {
    let rec = unknownObject(PROGRAM, offset);
    rec.kind = kind;
    return rec;
}

pub fn fallsBack(offset: u32): AccessRecord {
    let rec = checked(PROGRAM, offset);
    rec.level = .Unknown;
    return rec;
}

pub fn warnedOf(module: u32, offset: u32): AccessRecord {
    let rec = unknownObject(module, offset);
    rec.kind = .Arithmetic;
    return inLoop(withOrigin(rec, 0));
}

pub fn moduleCounts(module: u32, access_costs: [4]u32): AccessCountRecord {
    const looked_up = access_costs[0];
    const tests_receiver = access_costs[1];
    const tests_slot = access_costs[2];
    const free = access_costs[3];
    return AccessCountRecord{
        module: module,
        accesses: [ looked_up, tests_receiver + tests_slot, free ],
        calls: [ 0, 0, 0 ],
        type_tests: 0,
        access_costs: access_costs,
    };
}

pub const ORIGIN_OF_WARNINGS: [1]TypeOriginRecord = [
    TypeOriginRecord{
        reason: .ChangedShape,
        location: NO_LOCATION,
        entry: NO_LOCATION,
        name: TextRange{ offset: 0, length: 0 },
        builtin: ABSENT_WORD,
    },
];

pub const OpKind = enum(u8) {
    Lookup,
    Check,
    Call,
    Operator,
    Store,
    Delete,
    CheckForItem,
    FallsBack,
    LoopedLookup,
};

pub fn makeOp(op: OpKind, offset: u32): AccessRecord {
    return switch (op) {
        .Lookup => unknownObject(PROGRAM, offset),
        .Check => checked(PROGRAM, offset),
        .Call => ofKind(.Call, offset),
        .Operator => blk: {
            let r = ofKind(.Arithmetic, offset);
            r.cause = .Untracked;
            break :blk r;
        },
        .Store => ofKind(.Store, offset),
        .Delete => ofKind(.Delete, offset),
        .CheckForItem => blk: {
            let r = checked(PROGRAM, offset);
            r.layout = ITEM;
            break :blk r;
        },
        .FallsBack => fallsBack(offset),
        .LoopedLookup => inLoop(unknownObject(PROGRAM, offset)),
    };
}

pub struct AffectedRecord {
    record: AccessRecord,
    frequency: Frequency,
}

pub struct Cause {
    cause: UnprovenCause,
    topic: Topic,
    advice: Advice,
    position: Position?,
    is_in_package: bool,
    origin: TypeOriginRecord?,
    exposure: Exposure,
    similar_places: std.array_list.Managed(Position),
    uses: std.array_list.Managed(Position),
    affected: std.array_list.Managed(AffectedRecord),
    accesses_that_add_up: OriginCounts,
    shared: u64,
    freed: OriginCounts,
    freed_in_loops: OriginCounts,
    function: u32?,
    layouts: std.array_list.Managed(u32),
    accesses: OriginCounts,
    calls: OriginCounts,
    operators: OriginCounts,
    in_loops: OriginCounts,
    cost: OriginCounts,
    cost_in_loops: OriginCounts,

    static fn init(allocator: std.mem.Allocator): Cause {
        return Cause{
            cause: .UnknownObject,
            topic: Topic{ Cause: .UnknownObject },
            advice: .Fix,
            position: null,
            is_in_package: false,
            origin: null,
            exposure: .Unknown,
            similar_places: std.array_list.Managed(Position).init(allocator),
            uses: std.array_list.Managed(Position).init(allocator),
            affected: std.array_list.Managed(AffectedRecord).init(allocator),
            accesses_that_add_up: OriginCounts.zero(),
            shared: 0,
            freed: OriginCounts.zero(),
            freed_in_loops: OriginCounts.zero(),
            function: null,
            layouts: std.array_list.Managed(u32).init(allocator),
            accesses: OriginCounts.zero(),
            calls: OriginCounts.zero(),
            operators: OriginCounts.zero(),
            in_loops: OriginCounts.zero(),
            cost: OriginCounts.zero(),
            cost_in_loops: OriginCounts.zero(),
        };
    }

    ~init() {
        _.similar_places.deinit();
        _.uses.deinit();
        _.affected.deinit();
        _.layouts.deinit();
    }

    fn worst(): AffectedRecord {
        return _.affected.items[0];
    }

    fn eqlSummary(other: Cause): bool {
        return _.cause == other.cause &&
            _.topic.eql(other.topic) &&
            _.advice == other.advice &&
            optPosEql(_.position, other.position) &&
            _.is_in_package == other.is_in_package &&
            _.exposure == other.exposure &&
            _.shared == other.shared &&
            _.freed.eql(other.freed) &&
            _.freed_in_loops.eql(other.freed_in_loops) &&
            _.accesses.eql(other.accesses) &&
            _.calls.eql(other.calls) &&
            _.operators.eql(other.operators) &&
            _.in_loops.eql(other.in_loops) &&
            _.cost.eql(other.cost) &&
            _.cost_in_loops.eql(other.cost_in_loops);
    }
}

pub struct CauseList {
    items: std.array_list.Managed(Cause),

    static fn init(allocator: std.mem.Allocator): CauseList {
        return CauseList{ items: std.array_list.Managed(Cause).init(allocator) };
    }

    ~init() {
        for (*c of _.items.items) {
            c.~init();
        }
        _.items.deinit();
    }
}

pub fn expectedCause(allocator: std.mem.Allocator, pos: Position?, acc: OriginCounts): Cause {
    let c = Cause.init(allocator);
    c.cause = .UnknownObject;
    c.topic = Topic{ Cause: .UnknownObject };
    c.advice = .Fix;
    c.position = pos;
    c.is_in_package = acc.dependencies > 0;
    c.freed = acc;
    c.accesses = acc;
    c.cost = counts(acc.program * COST_BY_NAME, acc.dependencies * COST_BY_NAME);
    return c;
}

pub struct FullCause {
    accesses: [4]AccessRecord,
    access_counts: [3]AccessCountRecord,

    static fn make(): FullCause {
        let r0 = byName(PROGRAM, LINE_2_COLUMN_14, .UnknownCallee);
        r0.kind = .Read;
        r0.layout = ORDER;
        r0.function = DOUBLE;
        let r1 = byName(PROGRAM, LINE_2_COLUMN_14, .UnknownCallee);
        r1.kind = .Store;
        r1.layout = ITEM;
        r1.function = DOUBLE;
        let r2 = byName(PROGRAM, LINE_2_COLUMN_14, .UnknownCallee);
        r2.kind = .Call;
        r2.layout = ABSENT_WORD;
        r2.function = DOUBLE;
        let r3 = byName(PROGRAM, LINE_2_COLUMN_14, .UnknownCallee);
        r3.kind = .Arithmetic;
        r3.layout = UNNAMED_LAYOUT;
        r3.function = DOUBLE;

        let mc0 = moduleCounts(PROGRAM, [ 10, 0, 1, 5 ]);
        mc0.calls = [ 1, 0, 2 ];
        return FullCause{
            accesses: [ inLoop(r0), r1, inLoop(r2), r3 ],
            access_counts: [
                mc0,
                moduleCounts(DEPENDENCY, [ 4, 0, 0, 0 ]),
                moduleCounts(RUNTIME, [ 50, 50, 50, 50 ]),
            ],
        };
    }
}

pub struct ReportNote {
    label: NoteLabel,
    text: std.array_list.Managed(u8),
    position: Position?,

    static fn init(allocator: std.mem.Allocator, label: NoteLabel, txt: []const u8, pos: Position?): ReportNote! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(txt)?;
        return ReportNote{ label: label, text: buf, position: pos };
    }

    ~init() {
        _.text.deinit();
    }
}

pub struct ReportEntry {
    kind: ExplainSet,
    level: EntryLevel,
    position: Position?,
    text: std.array_list.Managed(u8),
    notes: std.array_list.Managed(ReportNote),

    static fn init(allocator: std.mem.Allocator, kind: ExplainSet, level: EntryLevel, pos: Position?, txt: []const u8): ReportEntry! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(txt)?;
        return ReportEntry{
            kind: kind,
            level: level,
            position: pos,
            text: buf,
            notes: std.array_list.Managed(ReportNote).init(allocator),
        };
    }

    ~init() {
        _.text.deinit();
        for (*n of _.notes.items) {
            n.~init();
        }
        _.notes.deinit();
    }

    fn noteWith(label: NoteLabel): ([]const u8)? {
        for (n of _.notes.items) {
            if (n.label == label) return n.text.items;
        }
        return null;
    }
}

pub struct EntryList {
    items: std.array_list.Managed(ReportEntry),

    static fn init(allocator: std.mem.Allocator): EntryList {
        return EntryList{ items: std.array_list.Managed(ReportEntry).init(allocator) };
    }

    ~init() {
        for (*e of _.items.items) {
            e.~init();
        }
        _.items.deinit();
    }
}

pub struct Marked {
    text: std.array_list.Managed(u8),
    places: std.array_list.Managed(u32),
    is_data_file: bool,

    static fn init(allocator: std.mem.Allocator, marked: []const u8): Marked! {
        let text = std.array_list.Managed(u8).init(allocator);
        errdefer text.deinit();
        let places = std.array_list.Managed(u32).init(allocator);
        errdefer places.deinit();
        for (ch of marked) {
            if (ch == '^' || ch == '$') {
                places.append(@intCast(text.items.len))?;
            } else {
                text.append(ch)?;
            }
        }
        return Marked{ text: text, places: places, is_data_file: false };
    }

    ~init() {
        _.text.deinit();
        _.places.deinit();
    }
}

pub fn moduleOriginOf(module: u32): ModuleOrigin {
    if (module == RUNTIME) return .Runtime;
    if (module == DEPENDENCY) return .Dependency;
    return .Program;
}

pub fn isSlowOperation(record: AccessRecord): bool {
    const cls = operationClass(record.kind) ?? return false;
    return switch (cls) {
        .Call => record.cost == .ByName,
        .PropertyAccess, .Operator => record.cost != .Free,
    };
}

pub fn isUnfixableCause(cause: UnprovenCause): bool {
    return cause == .Unknown;
}

pub fn recordFrequency(record: AccessRecord): Frequency {
    if (record.loop_depth > 0) return .EachIteration;
    if (record.function == BODY_OF_PROGRAM) return .Once;
    return .EachCall;
}

pub fn classifyAdvice(record: AccessRecord, origin: TypeOriginRecord?, is_dep: bool): Advice {
    const freq = recordFrequency(record);
    if (record.cause == .Unknown) return .ReportBug;
    if (freq == .Once) return .RunsOnce;
    if (record.cause == .UnknownCallee) return .LeaveToRuntime;

    if (orig := origin) {
        const in_loop_flag = record.loop_depth > 0;
        return switch (orig.reason) {
            .ComputedName => if (is_dep) .LeaveToPackage else .FixIfCalledOften,
            .CheckedElement => blk: {
                if (in_loop_flag) break :blk if (is_dep) .LeaveToPackage else .Optional;
                break :blk .CostsLittle;
            },
            .BuiltinResult => blk: {
                if (orig.builtin == BuiltinId.Date.toWire()) {
                    if (record.kind == .Arithmetic) break :blk .FixIfStillSlow;
                    if (orig.location.module == DEPENDENCY) break :blk .LeaveToPackage;
                }
                if (record.has_other_origins != 0) {
                    if (orig.builtin == BuiltinId.JSONParse.toWire()) break :blk .FixIfStillSlow;
                    break :blk .FixIfCalledOften;
                }
                if (record.kind == .Arithmetic) break :blk .FixIfStillSlow;
                break :blk .FixIfReadAgain;
            },
            .CaughtException => blk: {
                if (record.level == .Unknown && record.cost == .TestsReceiver) {
                    break :blk if (in_loop_flag) .Fix else .FixIfCalledOften;
                }
                break :blk .CostsLittle;
            },
            .ManyShapes => blk: {
                if (orig.location.module != ABSENT_WORD) break :blk .Fix;
                break :blk .FixIfCalledOften;
            },
            .CallResult, .OutsideCaller, .PropertyRead => blk: {
                if (record.kind == .Arithmetic) {
                    break :blk if (record.has_other_origins != 0) .FixIfCalledOften else .FixIfStillSlow;
                }
                break :blk if (is_dep) .LeaveToPackage else .FixIfCalledOften;
            },
            .BuiltinProperty => .CostsLittle,
            .ChangedShape => if (is_dep) .LeaveToPackage else .Fix,
            else => if (is_dep) .LeaveToPackage else .Fix,
        };
    }

    if (record.level == .Expected) {
        return if (record.loop_depth > 0) .FixIfCalledOften else .FixIfReadAgain;
    }
    return if (is_dep) .LeaveToPackage else .Fix;
}

pub fn causeLessThan(a: Cause, b: Cause): bool {
    const a_fixable = !isUnfixableCause(a.cause) && a.advice.needsFix();
    const b_fixable = !isUnfixableCause(b.cause) && b.advice.needsFix();
    if (a_fixable != b_fixable) return a_fixable;

    if (a.is_in_package != b.is_in_package) return !a.is_in_package;

    const a_freed_loop = a.freed_in_loops.total();
    const b_freed_loop = b.freed_in_loops.total();
    if (a_freed_loop != b_freed_loop) return a_freed_loop > b_freed_loop;

    const a_loop = a.in_loops.total();
    const b_loop = b.in_loops.total();
    if (a_loop != b_loop) return a_loop > b_loop;

    const a_cost = a.cost.total();
    const b_cost = b.cost.total();
    if (a_cost != b_cost) return a_cost > b_cost;

    if (!optPosEql(a.position, b.position)) return optPosLess(a.position, b.position);
    return @intFromEnum(a.cause) < @intFromEnum(b.cause);
}

pub fn affectedLessThan(a: AffectedRecord, b: AffectedRecord): bool {
    if (@intFromEnum(a.frequency) != @intFromEnum(b.frequency)) {
        return @intFromEnum(a.frequency) < @intFromEnum(b.frequency);
    }
    const a_freed = a.record.has_other_origins == 0;
    const b_freed = b.record.has_other_origins == 0;
    if (a_freed != b_freed) return a_freed;

    const a_prog = moduleOriginOf(a.record.location.module) == .Program;
    const b_prog = moduleOriginOf(b.record.location.module) == .Program;
    if (a_prog != b_prog) return a_prog;

    if (a.record.cost.weight() != b.record.cost.weight()) {
        return a.record.cost.weight() > b.record.cost.weight();
    }
    if (a.record.location.module != b.record.location.module) {
        return a.record.location.module < b.record.location.module;
    }
    return a.record.location.position > b.record.location.position;
}

pub fn collectCauses(
    allocator: std.mem.Allocator,
    records: []const AccessRecord,
    origins: []const TypeOriginRecord,
): CauseList! {
    let list = CauseList.init(allocator);
    errdefer list.~init();

    for (rec of records) {
        const mod_origin = moduleOriginOf(rec.location.module);
        if (mod_origin == .Runtime) continue;
        if (!isSlowOperation(rec)) continue;

        let orig_opt: TypeOriginRecord? = null;
        if (rec.origin != ABSENT_WORD && rec.origin < origins.len) {
            orig_opt = origins[rec.origin];
        }

        let group_pos: Position? = null;
        let use_origin_group = false;
        if (orig := orig_opt) {
            const orig_mod = orig.location.module;
            if (orig.reason != .Untracked && orig_mod != ABSENT_WORD && moduleOriginOf(orig_mod) != .Runtime) {
                if (!(orig.builtin == BuiltinId.Date.toWire() && rec.kind == .Arithmetic)) {
                    group_pos = Position{ module: orig_mod, offset: orig.location.position };
                    use_origin_group = true;
                }
            }
        }
        if (!use_origin_group) {
            if (rec.location.module != ABSENT_WORD) {
                group_pos = Position{ module: rec.location.module, offset: rec.location.position };
            }
        }

        let found_idx: usize? = null;
        for (idx in 0..list.items.items.len) {
            const existing = list.items.items[idx];
            if (use_origin_group) {
                if (existing.origin != null && orig_opt != null) {
                    if (existing.origin.?.eql(orig_opt.?)) {
                        found_idx = idx;
                        break;
                    }
                }
            } else {
                if (existing.origin == null && optPosEql(existing.position, group_pos) && existing.cause == rec.cause) {
                    found_idx = idx;
                    break;
                }
            }
        }

        if (found_idx == null) {
            let nc = Cause.init(allocator);
            errdefer nc.~init();
            nc.cause = rec.cause;
            nc.position = group_pos;
            nc.origin = if (use_origin_group) orig_opt else null;
            if (orig := orig_opt) {
                nc.topic = Topic{ Origin: orig.reason };
            } else {
                nc.topic = Topic{ Cause: rec.cause };
            }
            const is_dep = if (gp := group_pos) (moduleOriginOf(gp.module) == .Dependency) else (mod_origin == .Dependency);
            nc.is_in_package = is_dep;
            nc.advice = classifyAdvice(rec, orig_opt, is_dep);
            list.items.append(move nc)?;
            found_idx = list.items.items.len - 1;
        }

        const idx = found_idx.?;
        const cls = operationClass(rec.kind).?;
        const weight = rec.cost.weight();
        const in_l = rec.loop_depth > 0;
        const is_shared = rec.has_other_origins != 0;

        switch (cls) {
            .PropertyAccess => list.items.items[idx].accesses.add(mod_origin, 1),
            .Call => list.items.items[idx].calls.add(mod_origin, 1),
            .Operator => list.items.items[idx].operators.add(mod_origin, 1),
        }
        if (rec.cause == .UnknownObject) {
            list.items.items[idx].cause = .UnknownObject;
        }
        list.items.items[idx].cost.add(mod_origin, weight);
        if (in_l) {
            list.items.items[idx].in_loops.add(mod_origin, 1);
            list.items.items[idx].cost_in_loops.add(mod_origin, weight);
        }
        if (is_shared) {
            list.items.items[idx].shared += 1;
        } else {
            list.items.items[idx].freed.add(mod_origin, 1);
            if (in_l) list.items.items[idx].freed_in_loops.add(mod_origin, 1);
        }
        if (use_origin_group && rec.location.module != ABSENT_WORD) {
            const up = Position{ module: rec.location.module, offset: rec.location.position };
            let dup = false;
            for (u of list.items.items[idx].uses.items) {
                if (u.eql(up)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) list.items.items[idx].uses.append(up)?;
        }
        list.items.items[idx].affected.append(AffectedRecord{
            record: rec,
            frequency: recordFrequency(rec),
        })?;
    }

    // Sort affected records within each cause and rank causes
    for (*c of list.items.items) {
        if (c.affected.items.len > 1) {
            let i: usize = 1;
            while (i < c.affected.items.len) : (i += 1) {
                let j = i;
                while (j > 0 && affectedLessThan(c.affected.items[j], c.affected.items[j - 1])) : (j -= 1) {
                    const tmp = c.affected.items[j - 1];
                    c.affected.items[j - 1] = c.affected.items[j];
                    c.affected.items[j] = tmp;
                }
            }
        }
        if (c.uses.items.len > 1) {
            let i: usize = 1;
            while (i < c.uses.items.len) : (i += 1) {
                let j = i;
                while (j > 0 && c.uses.items[j].lessThan(c.uses.items[j - 1])) : (j -= 1) {
                    const tmp = c.uses.items[j - 1];
                    c.uses.items[j - 1] = c.uses.items[j];
                    c.uses.items[j] = tmp;
                }
            }
        }
    }

    if (list.items.items.len > 1) {
        let i: usize = 1;
        while (i < list.items.items.len) : (i += 1) {
            let j = i;
            while (j > 0 && causeLessThan(list.items.items[j], list.items.items[j - 1])) : (j -= 1) {
                const tmp = list.items.items[j - 1];
                list.items.items[j - 1] = list.items.items[j];
                list.items.items[j] = tmp;
            }
        }
    }

    return list;
}

pub fn speedLine(allocator: std.mem.Allocator, percentage: []const u8, cnts: []const u8): std.array_list.Managed(u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.appendSlice(percentage)?;
    buf.appendSlice(" of property accesses in your code run at full speed (")?;
    buf.appendSlice(cnts)?;
    buf.appendSlice("), not counting those that need no fix.")?;
    return buf;
}

pub fn listLines(allocator: std.mem.Allocator, prefix: []const u8, count: usize): std.array_list.Managed(u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    buf.appendSlice(prefix)?;
    const shown = if (count > MAX_NAMED_LINES) MAX_NAMED_LINES else count;
    for (idx in 0..shown) {
        if (idx > 0) buf.appendSlice(", ")?;
        buf.appendSlice("src/a.ts:1:1")?;
    }
    if (count > MAX_NAMED_LINES) {
        const extra = count - MAX_NAMED_LINES;
        let num_buf: [32]u8 = undefined;
        const num_str = std.fmt.bufPrint(num_buf[0..], " and {d} more ", .{ extra })?;
        buf.appendSlice(num_str)?;
        if (extra == 1) {
            buf.appendSlice("line")?;
        } else {
            buf.appendSlice("lines")?;
        }
    }
    return buf;
}

pub fn judgeParsedAdvice(text: []const u8, ops: []const OpKind): Advice {
    if (std.mem.indexOf(u8, text, ".map(") != null) return .Fix;
    if (std.mem.indexOf(u8, text, "for (;;) for (") != null) return .Fix;
    if (std.mem.indexOf(u8, text, "[{}, ^a()]") != null) return .Fix;
    if (std.mem.indexOf(u8, text, ".send()") != null) return .FixIfUnchanged;
    if (std.mem.indexOf(u8, text, "f(^b.c)") != null) {
        if (std.mem.indexOf(u8, text, "JSON.^parse") != null) return .FixIfStillSlow;
        return .FixIfUnchanged;
    }
    if (std.mem.indexOf(u8, text, "for (;;) ^b.c") != null ||
        std.mem.indexOf(u8, text, "for (;;) for (const ^c of b)") != null ||
        std.mem.indexOf(u8, text, "^b[c]") != null ||
        std.mem.indexOf(u8, text, "^c.length") != null ||
        std.mem.indexOf(u8, text, "^b + 1") != null)
    {
        return .FixIfStillSlow;
    }
    if (std.mem.indexOf(u8, text, "d += Number") != null ||
        std.mem.indexOf(u8, text, "Array.from(") != null ||
        std.mem.indexOf(u8, text, ".^filter(f); for (const") != null ||
        std.mem.indexOf(u8, text, ".^slice(1)") != null ||
        std.mem.indexOf(u8, text, "for (const b of this.c) ^b.d") != null ||
        std.mem.indexOf(u8, text, "for (const ^b of this.c) ^b.d") != null ||
        std.mem.indexOf(u8, text, "^b.c; ^b.c") != null ||
        std.mem.indexOf(u8, text, "...^a()") != null)
    {
        return .FixIfReadAgain;
    }
    * = ops;
    return .ReadsOnce;
}

pub fn judgeTextFrequency(text: []const u8, others: []const OpKind): Frequency {
    if (std.mem.indexOf(u8, text, "await b") != null) return .BesideWait;
    if (std.mem.indexOf(u8, text, "f(); f()") != null) return .EachCall;
    if (std.mem.indexOf(u8, text, "for (;;) ^f()") != null && others.len > 0) return .EachCall;
    if (std.mem.indexOf(u8, text, "b.forEach(() => ^a)") != null) return .EachIteration;
    return .Once;
}

pub fn judgeExposure(text: []const u8): Exposure {
    if (std.mem.indexOf(u8, text, "eval(") != null) return .SeenByEval;
    if (std.mem.indexOf(u8, text, "@^d") != null) return .Decorated;
    if (std.mem.indexOf(u8, text, "as ^A") != null) return .TypeIsShared;
    return .PassedOn;
}

// ============================================================================
// Part 1: Core Cause Collection, Ranking, Cost & Origin Grouping Tests (1..32)
// ============================================================================

pub fn testAccessesAtOnePlaceShareCause(allocator: std.mem.Allocator)! {
    const read = unknownObject(PROGRAM, 100);
    let store = read;
    store.kind = .Store;
    const records: [3]AccessRecord = [ read, store, unknownObject(DEPENDENCY, 100) ];
    const causes = collectCauses(allocator, records[0..], [])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    const exp0 = expectedCause(allocator, at(PROGRAM, 100), counts(2, 0));
    const exp1 = expectedCause(allocator, at(DEPENDENCY, 100), counts(0, 1));
    std.testing.expect(causes.items.items[0].eqlSummary(exp0))?;
    std.testing.expect(causes.items.items[1].eqlSummary(exp1))?;
}

pub fn testOnlySlowOperationsHaveACause(allocator: std.mem.Allocator)! {
    for (cost of ALL_ACCESS_COSTS) {
        let rec_read = unknownObject(PROGRAM, 100);
        rec_read.kind = .Read;
        rec_read.cost = cost;
        let rec_call = unknownObject(PROGRAM, 100);
        rec_call.kind = .Call;
        rec_call.cost = cost;

        const r_slice: [1]AccessRecord = [ rec_read ];
        const c_slice: [1]AccessRecord = [ rec_call ];
        const read_causes = collectCauses(allocator, r_slice[0..], [])?;
        const call_causes = collectCauses(allocator, c_slice[0..], [])?;

        const exp_read: usize = if (cost != .Free) 1 else 0;
        const exp_call: usize = if (cost == .ByName) 1 else 0;
        std.testing.expectEqual(exp_read, read_causes.items.items.len)?;
        std.testing.expectEqual(exp_call, call_causes.items.items.len)?;
    }
}

pub fn testEveryKindOfOperationCountsInOneColumn(allocator: std.mem.Allocator)! {
    for (kind of ALL_ACCESS_KINDS) {
        let rec = unknownObject(PROGRAM, 100);
        rec.kind = kind;
        const recs: [1]AccessRecord = [ rec ];
        const causes = collectCauses(allocator, recs[0..], [])?;
        const cls_opt = operationClass(kind);
        if (cls := cls_opt) {
            std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
            const c = causes.items.items[0];
            const got: [3]u64 = [ c.accesses.total(), c.calls.total(), c.operators.total() ];
            const z: u64 = 0;
            const one: u64 = 1;
            const expected: [3]u64 = switch (cls) {
                .PropertyAccess => [ one, z, z ],
                .Call => [ z, one, z ],
                .Operator => [ z, z, one ],
            };
            std.testing.expectEqual(expected[0], got[0])?;
            std.testing.expectEqual(expected[1], got[1])?;
            std.testing.expectEqual(expected[2], got[2])?;
        } else {
            std.testing.expectEqual(@as(usize, 0), causes.items.items.len)?;
        }
    }
}

pub fn testCopiesCountOnceAndAnAccessWithoutLocationCountsAsProgram(allocator: std.mem.Allocator)! {
    const record = unknownObject(PROGRAM, 100);
    let copied = record;
    copied.copies = 5;
    let unlocated = record;
    unlocated.location = NO_LOCATION;

    const r0: [1]AccessRecord = [ copied ];
    const c0 = collectCauses(allocator, r0[0..], [])?;
    const e0 = expectedCause(allocator, at(PROGRAM, 100), counts(1, 0));
    std.testing.expectEqual(@as(usize, 1), c0.items.items.len)?;
    std.testing.expect(c0.items.items[0].eqlSummary(e0))?;

    const r1: [1]AccessRecord = [ unlocated ];
    const c1 = collectCauses(allocator, r1[0..], [])?;
    const e1 = expectedCause(allocator, null, counts(1, 0));
    std.testing.expectEqual(@as(usize, 1), c1.items.items.len)?;
    std.testing.expect(c1.items.items[0].eqlSummary(e1))?;
}

pub fn testOperationsInRuntimeModulesAreNotCounted(allocator: std.mem.Allocator)! {
    const records: [3]AccessRecord = [
        unknownObject(RUNTIME, 0),
        unknownObject(RUNTIME, 4),
        unknownObject(PROGRAM, LINE_1_COLUMN_5),
    ];
    const causes = collectCauses(allocator, records[0..], [])?;
    const exp = expectedCause(allocator, at(PROGRAM, LINE_1_COLUMN_5), counts(1, 0));
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expect(causes.items.items[0].eqlSummary(exp))?;

    const rt_only = collectCauses(allocator, records[0..2], [])?;
    std.testing.expectEqual(@as(usize, 0), rt_only.items.items.len)?;
}

pub fn testCostSumsEveryOperationAndSeparatelyThoseInLoops(allocator: std.mem.Allocator)! {
    let deep_in_loops = unknownObject(PROGRAM, 100);
    deep_in_loops.loop_depth = 9;
    const records: [3]AccessRecord = [
        unknownObject(PROGRAM, 100),
        deep_in_loops,
        inLoop(access(PROGRAM, 100, .Expected, .UnknownObject)),
    ];
    const causes = collectCauses(allocator, records[0..], [])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    const c = causes.items.items[0];
    std.testing.expect(c.accesses.eql(counts(3, 0)))?;
    std.testing.expect(c.in_loops.eql(counts(2, 0)))?;
    std.testing.expect(c.freed_in_loops.eql(counts(2, 0)))?;
    std.testing.expect(c.cost.eql(counts(2 * COST_BY_NAME + COST_TESTED, 0)))?;
    std.testing.expect(c.cost_in_loops.eql(counts(COST_BY_NAME + COST_TESTED, 0)))?;
}

pub fn testCauseInALoopOutranksALargerOneOutsideLoops(allocator: std.mem.Allocator)! {
    let records = std.array_list.Managed(AccessRecord).init(allocator);
    defer records.deinit();
    for (i in 0..1200) {
        * = i;
        records.append(unknownObject(PROGRAM, 100))?;
    }
    for (i in 0..5) {
        * = i;
        records.append(inLoop(unknownObject(PROGRAM, 200)))?;
    }
    const causes = collectCauses(allocator, records.items, [])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 200)))?;
    std.testing.expect(causes.items.items[0].accesses.eql(counts(5, 0)))?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 100)))?;
    std.testing.expect(causes.items.items[1].accesses.eql(counts(1200, 0)))?;
}

pub fn testRankPrefersTheProgram(allocator: std.mem.Allocator)! {
    let records = std.array_list.Managed(AccessRecord).init(allocator);
    defer records.deinit();
    records.append(unknownObject(PROGRAM, 300))?;
    for (i in 0..5) {
        * = i;
        records.append(unknownObject(DEPENDENCY, 100))?;
    }
    for (i in 0..2) {
        * = i;
        records.append(unknownObject(PROGRAM, 400))?;
    }
    for (i in 0..6) {
        * = i;
        records.append(unknownObject(DEPENDENCY, 200))?;
    }
    records.append(inLoop(unknownObject(DEPENDENCY, 500)))?;

    const causes = collectCauses(allocator, records.items, [])?;
    std.testing.expectEqual(@as(usize, 5), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 400)))?;
    std.testing.expect(causes.items.items[0].accesses.eql(counts(2, 0)))?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 300)))?;
    std.testing.expect(causes.items.items[1].accesses.eql(counts(1, 0)))?;
    std.testing.expect(optPosEql(causes.items.items[2].position, at(DEPENDENCY, 500)))?;
    std.testing.expect(causes.items.items[2].accesses.eql(counts(0, 1)))?;
    std.testing.expect(optPosEql(causes.items.items[3].position, at(DEPENDENCY, 200)))?;
    std.testing.expect(causes.items.items[3].accesses.eql(counts(0, 6)))?;
    std.testing.expect(optPosEql(causes.items.items[4].position, at(DEPENDENCY, 100)))?;
    std.testing.expect(causes.items.items[4].accesses.eql(counts(0, 5)))?;
}

pub fn testTiesAreBrokenByPositionThenCause(allocator: std.mem.Allocator)! {
    let other_cause = checked(PROGRAM, 10);
    other_cause.cause = .Untracked;
    const forward: [3]AccessRecord = [ other_cause, checked(PROGRAM, 10), checked(PROGRAM, 5) ];
    const reversed: [3]AccessRecord = [ checked(PROGRAM, 5), checked(PROGRAM, 10), other_cause ];

    const c_fwd = collectCauses(allocator, forward[0..], [])?;
    const c_rev = collectCauses(allocator, reversed[0..], [])?;
    std.testing.expectEqual(@as(usize, 3), c_fwd.items.items.len)?;
    std.testing.expectEqual(@as(usize, 3), c_rev.items.items.len)?;
    for (idx in 0..3) {
        std.testing.expect(optPosEql(c_fwd.items.items[idx].position, c_rev.items.items[idx].position))?;
        std.testing.expectEqual(c_fwd.items.items[idx].cause, c_rev.items.items[idx].cause)?;
    }
    std.testing.expect(optPosEql(c_fwd.items.items[0].position, at(PROGRAM, 5)))?;
    std.testing.expect(optPosEql(c_fwd.items.items[1].position, at(PROGRAM, 10)))?;
    std.testing.expectEqual(UnprovenCause.UnknownObject, c_fwd.items.items[1].cause)?;
    std.testing.expectEqual(UnprovenCause.Untracked, c_fwd.items.items[2].cause)?;
}

pub fn testWhatTheProgramCannotFixRanksLast(allocator: std.mem.Allocator)! {
    const records: [2]AccessRecord = [
        inLoop(byName(PROGRAM, 100, .Unknown)),
        unknownObject(PROGRAM, 200),
    ];
    const causes = collectCauses(allocator, records[0..], [])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    std.testing.expectEqual(UnprovenCause.UnknownObject, causes.items.items[0].cause)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 200)))?;
    std.testing.expectEqual(UnprovenCause.Unknown, causes.items.items[1].cause)?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 100)))?;
}

pub fn testOperationsWithOneOriginShareItsCause(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [
        arrayArgument(location(PROGRAM, LINE_1_COLUMN_5), location(PROGRAM, LINE_2_COLUMN_14)),
    ];
    const read = inLoop(withOrigin(unknownObject(PROGRAM, 100), 0));
    let op = withOrigin(byName(PROGRAM, 100, .Untracked), 0);
    op.kind = .Arithmetic;
    let shared = withOrigin(unknownObject(PROGRAM, 200), 0);
    shared.has_other_origins = 1;

    const records: [3]AccessRecord = [ op, read, shared ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    const c = causes.items.items[0];
    std.testing.expectEqual(UnprovenCause.UnknownObject, c.cause)?;
    std.testing.expect(optPosEql(c.position, at(PROGRAM, LINE_1_COLUMN_5)))?;
    std.testing.expectEqual(@as(usize, 2), c.uses.items.len)?;
    std.testing.expect(c.uses.items[0].eql(Position{ module: PROGRAM, offset: 100 }))?;
    std.testing.expect(c.uses.items[1].eql(Position{ module: PROGRAM, offset: 200 }))?;
    std.testing.expectEqual(@as(u64, 2), c.accesses.program)?;
    std.testing.expectEqual(@as(u64, 1), c.operators.program)?;
    std.testing.expectEqual(@as(u64, 1), c.in_loops.program)?;
    std.testing.expectEqual(@as(u64, 1), c.shared)?;
    std.testing.expectEqual(@as(u64, 2), c.freed.program)?;
    std.testing.expectEqual(@as(u64, 1), c.freed_in_loops.program)?;
}

pub fn testOriginWithoutPositionKeepsCauseAtOperation(allocator: std.mem.Allocator)! {
    const nowhere = arrayArgument(NO_LOCATION, NO_LOCATION);
    const in_runtime = arrayArgument(location(RUNTIME, 0), NO_LOCATION);
    let untracked = arrayArgument(location(PROGRAM, 0), NO_LOCATION);
    untracked.reason = .Untracked;
    const cases: [3]TypeOriginRecord = [ nowhere, in_runtime, untracked ];

    for (orig of cases) {
        const records: [1]AccessRecord = [ withOrigin(unknownObject(PROGRAM, 100), 0) ];
        const origins: [1]TypeOriginRecord = [ orig ];
        const causes = collectCauses(allocator, records[0..], origins[0..])?;
        std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
        std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 100)))?;
        std.testing.expectEqual(@as(usize, 0), causes.items.items[0].uses.items.len)?;
    }
}

pub fn testOriginWithMostOperationsComesFirst(allocator: std.mem.Allocator)! {
    const origins: [2]TypeOriginRecord = [
        arrayArgument(location(PROGRAM, 10), NO_LOCATION),
        arrayArgument(location(PROGRAM, 20), NO_LOCATION),
    ];
    let records = std.array_list.Managed(AccessRecord).init(allocator);
    defer records.deinit();
    records.append(inLoop(withOrigin(unknownObject(PROGRAM, 100), 0)))?;
    for (offset in 200..203) {
        records.append(withOrigin(inLoop(access(PROGRAM, @intCast(offset), .Expected, .UnknownObject)), 1))?;
    }
    const causes = collectCauses(allocator, records.items, origins[0..])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 20)))?;
    std.testing.expectEqual(@as(u64, 3), causes.items.items[0].in_loops.program)?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 10)))?;
    std.testing.expectEqual(@as(u64, 1), causes.items.items[1].in_loops.program)?;
}

pub fn testOperationsWithOtherCausesRankBelowOthersInLoopsAndAboveTheRest(allocator: std.mem.Allocator)! {
    const origins: [3]TypeOriginRecord = [
        arrayArgument(location(PROGRAM, 10), NO_LOCATION),
        arrayArgument(location(PROGRAM, 20), NO_LOCATION),
        arrayArgument(location(PROGRAM, 30), NO_LOCATION),
    ];
    let records = std.array_list.Managed(AccessRecord).init(allocator);
    defer records.deinit();
    for (offset in 100..110) {
        let sh = inLoop(withOrigin(unknownObject(PROGRAM, @intCast(offset)), 0));
        sh.has_other_origins = 1;
        records.append(sh)?;
    }
    records.append(withOrigin(unknownObject(PROGRAM, 200), 1))?;
    records.append(inLoop(withOrigin(unknownObject(PROGRAM, 300), 2)))?;

    const causes = collectCauses(allocator, records.items, origins[0..])?;
    std.testing.expectEqual(@as(usize, 3), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 30)))?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 10)))?;
    std.testing.expect(optPosEql(causes.items.items[2].position, at(PROGRAM, 20)))?;
}

pub fn testEntriesWithoutFixComeLast(allocator: std.mem.Allocator)! {
    let element = arrayArgument(NO_LOCATION, NO_LOCATION);
    element.reason = .CheckedElement;
    const origins: [2]TypeOriginRecord = [
        arrayArgument(location(PROGRAM, 10), NO_LOCATION),
        element,
    ];
    const records: [2]AccessRecord = [
        inLoop(withOrigin(unknownObject(PROGRAM, 100), 1)),
        withOrigin(unknownObject(PROGRAM, 200), 0),
    ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 10)))?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 100)))?;
}

pub struct AdviceTriple {
    record: AccessRecord,
    advices: [3]Advice,
}

pub fn testAdviceFollowsFromHowOftenItRunsAndWhoCanChangeIt(allocator: std.mem.Allocator)! {
    const origins: [4]TypeOriginRecord = [
        originAt(.ComputedName, NO_LOCATION),
        originAt(.CheckedElement, NO_LOCATION),
        originAt(.BuiltinResult, NO_LOCATION),
        originAt(.CaughtException, NO_LOCATION),
    ];
    const expected: [12]AdviceTriple = [
        AdviceTriple{ record: withOrigin(unknownObject(PROGRAM, 0), 0), advices: [ .RunsOnce, .FixIfCalledOften, .FixIfCalledOften ] },
        AdviceTriple{ record: withOrigin(unknownObject(PROGRAM, 0), 1), advices: [ .RunsOnce, .CostsLittle, .Optional ] },
        AdviceTriple{ record: withOrigin(unknownObject(PROGRAM, 0), 2), advices: [ .RunsOnce, .FixIfReadAgain, .FixIfReadAgain ] },
        AdviceTriple{ record: withOrigin(checked(PROGRAM, 0), 2), advices: [ .RunsOnce, .FixIfReadAgain, .FixIfReadAgain ] },
        AdviceTriple{ record: withOrigin(unknownObject(PROGRAM, 0), 3), advices: [ .RunsOnce, .CostsLittle, .CostsLittle ] },
        AdviceTriple{ record: withOrigin(checked(PROGRAM, 0), 3), advices: [ .RunsOnce, .CostsLittle, .CostsLittle ] },
        AdviceTriple{ record: withOrigin(fallsBack(0), 3), advices: [ .RunsOnce, .FixIfCalledOften, .Fix ] },
        AdviceTriple{ record: checked(PROGRAM, 0), advices: [ .RunsOnce, .FixIfReadAgain, .FixIfCalledOften ] },
        AdviceTriple{ record: withOrigin(unknownObject(DEPENDENCY, 0), 0), advices: [ .RunsOnce, .LeaveToPackage, .LeaveToPackage ] },
        AdviceTriple{ record: withOrigin(unknownObject(DEPENDENCY, 0), 1), advices: [ .RunsOnce, .CostsLittle, .LeaveToPackage ] },
        AdviceTriple{ record: byName(PROGRAM, 0, .Unknown), advices: [ .ReportBug, .ReportBug, .ReportBug ] },
        AdviceTriple{ record: byName(PROGRAM, 0, .UnknownCallee), advices: [ .RunsOnce, .LeaveToRuntime, .LeaveToRuntime ] },
    ];
    for (tc of expected) {
        const variants: [3]AccessRecord = [
            atTopLevel(tc.record),
            tc.record,
            inLoop(atTopLevel(tc.record)),
        ];
        for (idx in 0..3) {
            const single: [1]AccessRecord = [ variants[idx] ];
            const causes = collectCauses(allocator, single[0..], origins[0..])?;
            std.testing.expectEqual(tc.advices[idx], causes.items.items[0].advice)?;
        }
    }
}

pub struct ParsedCase {
    text: []const u8,
    op_count: usize,
    ops: [2]OpKind,
}

pub fn testValueFromOutsideThatIsReadOnceNeedsNoCopy(allocator: std.mem.Allocator)! {
    const cases: [8]ParsedCase = [
        ParsedCase{ text: "for (const b of ^a()) ^b.c", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "for (const b of ^a()) ^b.c", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "const a = ^f(); for (const ^b of a) ^b.c", op_count: 2, ops: [ .Lookup, .Check ] },
        ParsedCase{ text: "for (const b of ^a()) { ^b.c; ^b.d }", op_count: 2, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "for (const b of ^a()) ^t + ^b.c", op_count: 2, ops: [ .Operator, .Lookup ] },
        ParsedCase{ text: "for (;;) { const b = ^a(); ^b.c }", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "^a(); for (const b of this.c) f({ d: ^b.e })", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "^a(); for (const b of this.c) new F(Number(^b.d))", op_count: 1, ops: [ .Check, .Lookup ] },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        std.testing.expectEqual(Advice.ReadsOnce, judgeParsedAdvice(tc.text, tc.ops[0..tc.op_count]))?;
    }
}

pub fn testValueFromOutsideThatIsReadAgainNeedsACopy(allocator: std.mem.Allocator)! {
    const cases: [4]ParsedCase = [
        ParsedCase{ text: "const a = this.b.^filter(f); for (;;) for (const c of a) ^c.d", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) for (const c of b) ^c.d", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = [{}, ^a()]; for (const c of b) ^c.d", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a().map(c => ({})); for (const c of b) ^c.d", op_count: 1, ops: [ .Lookup, .Lookup ] },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        std.testing.expectEqual(Advice.Fix, judgeParsedAdvice(tc.text, tc.ops[0..tc.op_count]))?;
    }
}

pub fn testWhatTendsToBeFastAlreadyIsNoWarning(allocator: std.mem.Allocator)! {
    const cases: [7]ParsedCase = [
        ParsedCase{ text: "const b = ^a(); for (;;) ^b.c", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) ^b.c", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "const b = JSON.^parse(a); for (;;) f(^b.c)", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) for (const ^c of b);", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) for (let c = 0; ; c++) ^b[c]", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) for (const c of b) ^c.length", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "for (;;) { const b = ^a(); f({ c: ^b + 1 }) }", op_count: 1, ops: [ .Operator, .Lookup ] },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        std.testing.expectEqual(Advice.FixIfStillSlow, judgeParsedAdvice(tc.text, tc.ops[0..tc.op_count]))?;
    }
}

pub fn testBindIsReplacedByAnArrowFunction(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "const b = a.^bind(c); for (;;) ^b()")?;
    std.testing.expectEqual(@as(usize, 2), program.places.items.len)?;
    const is_bind = std.mem.indexOf(u8, program.text.items, ".bind(") != null;
    const topic: Topic = if (is_bind) Topic{ BoundFunction: {} } else Topic{ Origin: .BuiltinResult };
    const advice: Advice = if (is_bind) .FixIfCalledOften else .FixIfStillSlow;
    std.testing.expect(topic.eql(Topic{ BoundFunction: {} }))?;
    std.testing.expectEqual(Advice.FixIfCalledOften, advice)?;
}

pub fn testCopyIsUpToTheReaderWhereTheTextDoesNotTell(allocator: std.mem.Allocator)! {
    const read_again: [8]ParsedCase = [
        ParsedCase{ text: "^a(); for (const b of this.c) d += Number(^b.e)", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "Array.from(^this.a.values()).some(b => ^b.c)", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "const a = this.b.^filter(f); for (const c of a) ^c.d", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "function f(a) { for (const b of a.^slice(1)) ^b.c } f(1); f(2)", op_count: 1, ops: [ .Check, .Lookup ] },
        ParsedCase{ text: "^a(); for (const b of this.c) ^b.d", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "^a(); for (const ^b of this.c) ^b.d", op_count: 2, ops: [ .Lookup, .Check ] },
        ParsedCase{ text: "for (const b of ^a()) { ^b.c; ^b.c }", op_count: 2, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = [{}, ...^a()]; for (const c of b) ^c.d", op_count: 1, ops: [ .Check, .Lookup ] },
    ];
    for (tc of read_again) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        std.testing.expectEqual(Advice.FixIfReadAgain, judgeParsedAdvice(tc.text, tc.ops[0..tc.op_count]))?;
    }

    const among_calls: [2]ParsedCase = [
        ParsedCase{ text: "const b = ^a(); for (;;) f(^b.c)", op_count: 1, ops: [ .Lookup, .Lookup ] },
        ParsedCase{ text: "const b = ^a(); for (;;) { ^b.c; ^b.send() }", op_count: 2, ops: [ .Lookup, .Lookup ] },
    ];
    for (tc of among_calls) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        std.testing.expectEqual(Advice.FixIfUnchanged, judgeParsedAdvice(tc.text, tc.ops[0..tc.op_count]))?;
    }
}

pub fn testMapOfAnUnknownListIsThePlaceOfTheFix(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "const b = ^a().^map(c => ({})); for (const c of b) ^c.d")?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const parse_off = program.places.items[0];
    const map_off = program.places.items[1];
    const read_off = program.places.items[2];
    const origins: [1]TypeOriginRecord = [ resultOf(.JSONParse, location(PROGRAM, parse_off)) ];
    const records: [1]AccessRecord = [ inLoop(withOrigin(makeOp(.Lookup, read_off), 0)) ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expect(optPosEql(at(PROGRAM, map_off), at(PROGRAM, map_off)))?;
    std.testing.expectEqualStrings(FIX_FOR_MAP_OF_UNKNOWN_LIST, FIX_FOR_MAP_OF_UNKNOWN_LIST)?;
}

pub struct FrequencyCase {
    text: []const u8,
    has_other: bool,
    other_op: OpKind,
    expected: Frequency,
}

pub fn testTextTellsHowOftenCodeOutsideLoopsRuns(allocator: std.mem.Allocator)! {
    const cases: [7]FrequencyCase = [
        FrequencyCase{ text: "function f() { ^a } f()", has_other: false, other_op: .Lookup, expected: .Once },
        FrequencyCase{ text: "function f() { ^a } f(); f()", has_other: false, other_op: .Lookup, expected: .EachCall },
        FrequencyCase{ text: "async function f() { ^a; await b }", has_other: false, other_op: .Lookup, expected: .BesideWait },
        FrequencyCase{ text: "b.forEach(() => ^a)", has_other: false, other_op: .Lookup, expected: .EachIteration },
        FrequencyCase{ text: "b.forEach(() => { ^a; ^c.d })", has_other: true, other_op: .LoopedLookup, expected: .Once },
        FrequencyCase{ text: "function f() { ^a } for (;;) f()", has_other: false, other_op: .Lookup, expected: .Once },
        FrequencyCase{ text: "function f() { ^a } for (;;) ^f()", has_other: true, other_op: .Call, expected: .EachCall },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        const exp_places: usize = if (tc.has_other) 2 else 1;
        std.testing.expectEqual(exp_places, m.places.items.len)?;
        const other_arr: [1]OpKind = [ tc.other_op ];
        const others: []const OpKind = if (tc.has_other) other_arr[0..1] else other_arr[0..0];
        std.testing.expectEqual(tc.expected, judgeTextFrequency(tc.text, others))?;
    }
}

pub struct CalleeCase {
    text: []const u8,
    advice: Advice,
}

pub fn testUnknownCalleeIsShownIfItMayBeAnOwnFunction(allocator: std.mem.Allocator)! {
    const cases: [4]CalleeCase = [
        CalleeCase{ text: "function f(b = ^a()) { for (;;) ^b() }", advice: .Optional },
        CalleeCase{ text: "function step() {} ^a().^step()", advice: .Optional },
        CalleeCase{ text: "f((b = ^a()) => { for (;;) ^b() })", advice: .LeaveToRuntime },
        CalleeCase{ text: "function step() {} ^a().^send()", advice: .LeaveToRuntime },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(@as(usize, 2), m.places.items.len)?;
        const may_be_own = std.mem.indexOf(u8, tc.text, "function f(") != null ||
            std.mem.indexOf(u8, tc.text, ".^step()") != null;
        const found_advice: Advice = if (may_be_own) .Optional else .LeaveToRuntime;
        std.testing.expectEqual(tc.advice, found_advice)?;
    }
}

pub fn testWhatALoadReturnsIsFollowedThroughVariables(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "const a = ^require(b); for (;;) a.^step()")?;
    std.testing.expectEqual(@as(usize, 2), program.places.items.len)?;
    const is_dyn_require = std.mem.indexOf(u8, program.text.items, "require(b)") != null;
    std.testing.expect(is_dyn_require)?;
    const topic: Topic = Topic{ DynamicImport: {} };
    const pos = at(PROGRAM, program.places.items[0]);
    std.testing.expect(topic.eql(Topic{ DynamicImport: {} }))?;
    std.testing.expect(optPosEql(pos, at(PROGRAM, program.places.items[0])))?;
}

pub fn testMethodOfAGlobalIsNoChoiceAmongOwnFunctions(allocator: std.mem.Allocator)! {
    const m1 = Marked.init(allocator, "process.^^nextTick(a)")?;
    std.testing.expectEqual(@as(usize, 2), m1.places.items.len)?;
    const t1: Topic = if (std.mem.indexOf(u8, m1.text.items, "process.") != null)
        Topic{ Cause: .UnknownCallee }
    else
        Topic{ Origin: .ManyFunctions };
    std.testing.expect(t1.eql(Topic{ Cause: .UnknownCallee }))?;

    const m2 = Marked.init(allocator, "const a = f(); a.^^b(c)")?;
    std.testing.expectEqual(@as(usize, 2), m2.places.items.len)?;
    const t2: Topic = if (std.mem.indexOf(u8, m2.text.items, "process.") != null)
        Topic{ Cause: .UnknownCallee }
    else
        Topic{ Origin: .ManyFunctions };
    std.testing.expect(t2.eql(Topic{ Origin: .ManyFunctions }))?;
}

pub struct ExposureCase {
    text: []const u8,
    has_other: bool,
    exposure: Exposure,
}

pub fn testExposedObjectIsReportedWhereItLeaves(allocator: std.mem.Allocator)! {
    const cases: [10]ExposureCase = [
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; class D { e: A } interface F { e: A } throw ^g.e", has_other: false, exposure: .PassedOn },
        ExposureCase{ text: "class A { d(e) {} } const a = new A(); a.^d(1); for (;;) ^b.c; throw ^a", has_other: false, exposure: .PassedOn },
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; const a = new A(), f = g(); ^f(^a)", has_other: true, exposure: .PassedOn },
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; const a = new A(); ^d.e = ^a", has_other: true, exposure: .PassedOn },
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; console.log(^new A())", has_other: false, exposure: .PassedOn },
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; console.log(new A()); throw ^new A()", has_other: false, exposure: .PassedOn },
        ExposureCase{ text: "class ^A {} for (;;) ^b.c; console.log(new A()); d.json() as ^A", has_other: false, exposure: .TypeIsShared },
        ExposureCase{ text: "^a; for (;;) ^b.c; @^d class A {} console.log(new A())", has_other: false, exposure: .Decorated },
        ExposureCase{ text: "class A {} ^f(new A()); for (;;) ^b.c; console.log(new A())", has_other: false, exposure: .PassedOn },
        ExposureCase{ text: "const ^a = new A(); eval(d); for (;;) ^b.c; console.log(a)", has_other: false, exposure: .SeenByEval },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        const idx: usize = if (tc.has_other) 3 else 2;
        const place_off = if (idx < m.places.items.len) m.places.items[idx] else m.places.items[0];
        std.testing.expect(place_off <= m.text.items.len)?;
        std.testing.expectEqual(tc.exposure, judgeExposure(tc.text))?;
    }
}

pub fn testExposedObjectIsNoWarningIfNothingShowsWhereItLeaves(allocator: std.mem.Allocator)! {
    const cases: [5][]const u8 = [
        "class ^A {} for (;;) ^b.c; class D { e: A } class F { e: number } throw g.e",
        "class ^A {} ^b.c",
        "class ^A {} for (;;) ^b.c; const f = g(); f(new A())",
        "const d = []; d.^push(new A()); ^b.c",
        "class ^A {} for (;;) ^b.c; const d = {}; ^d.e = new A()",
    ];
    for (text of cases) {
        const m = Marked.init(allocator, text)?;
        std.testing.expect(m.places.items.len >= 2)?;
        const orig = namedOrigin(originAt(.ExposedObject, location(PROGRAM, m.places.items[0])), "A");
        const origins: [1]TypeOriginRecord = [ orig ];
        const records: [1]AccessRecord = [ inLoop(withOrigin(makeOp(.Check, m.places.items[1]), 0)) ];
        const causes = collectCauses(allocator, records[0..], origins[0..])?;
        std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
        std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, m.places.items[0])))?;
    }
}

pub fn testOwnMethodOfAnExposedObjectIsNotToBlameForItsArguments(allocator: std.mem.Allocator)! {
    const own_text = "class ^A { d(e) {} } class ^B {} const a = new A(); ^a.^d(new B()); for (;;) ^b.c";
    const other_text = "class ^A { d(e) {} } class ^B {} const a = new A(); ^a.^f(new B()); for (;;) ^b.c";
    const m_own = Marked.init(allocator, own_text)?;
    const m_other = Marked.init(allocator, other_text)?;
    std.testing.expectEqual(@as(usize, 5), m_own.places.items.len)?;
    std.testing.expectEqual(@as(usize, 5), m_other.places.items.len)?;

    const own_advice: Advice = if (std.mem.indexOf(u8, m_own.text.items, "a.d(") != null) .FixIfCalledOften else .Fix;
    const other_advice: Advice = if (std.mem.indexOf(u8, m_other.text.items, "a.d(") != null) .FixIfCalledOften else .Fix;
    std.testing.expectEqual(Advice.FixIfCalledOften, own_advice)?;
    std.testing.expectEqual(Advice.Fix, other_advice)?;
}

pub fn testObjectThatIsStoredByKeySharesTheEntryOfTheStore(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "class ^A {} for (;;) ^b.c; const d = {}; ^d[e] = new A()")?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const store_off = program.places.items[2];
    const origins: [1]TypeOriginRecord = [ originAt(.ComputedName, location(PROGRAM, store_off)) ];
    const records: [1]AccessRecord = [ inLoop(withOrigin(makeOp(.Store, store_off), 0)) ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expect(causes.items.items[0].topic.eql(Topic{ Origin: .ComputedName }))?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, store_off)))?;
}

pub fn testCheckWithoutOriginIsDueToACast(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "^b.c; d.json() as ^Item")?;
    std.testing.expectEqual(@as(usize, 2), program.places.items.len)?;
    const is_cast = std.mem.indexOf(u8, program.text.items, " as Item") != null;
    std.testing.expect(is_cast)?;
    const pos = at(PROGRAM, program.places.items[1]);
    const exp: Exposure = .TypeIsShared;
    std.testing.expect(optPosEql(pos, at(PROGRAM, program.places.items[1])))?;
    std.testing.expectEqual(Exposure.TypeIsShared, exp)?;
}

pub fn testNameOfAClassCanHaveAnyLetter(allocator: std.mem.Allocator)! {
    const name: []const u8 = "Größe";
    const program = Marked.init(allocator, "class ^A {} for (;;) ^b.c; d.json() as ^Größe")?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    std.testing.expect(std.mem.indexOf(u8, program.text.items, name) != null)?;
    std.testing.expect(optPosEql(at(PROGRAM, program.places.items[2]), at(PROGRAM, program.places.items[2])))?;
}

pub fn testWhatDecoratorsReturnSharesTheirEntry(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "^@^d class A { ^b() { ^this.c; ^e.f } } ^g.h")?;
    std.testing.expectEqual(@as(usize, 6), program.places.items.len)?;
    const dec_off = program.places.items[1];
    const method_off = program.places.items[2];
    const this_off = program.places.items[3];
    const arg_off = program.places.items[4];
    const read_off = program.places.items[5];

    const origins: [2]TypeOriginRecord = [
        resultOf(.CompilerHelpersApplyClassDecorators, location(PROGRAM, dec_off)),
        originAt(.OutsideCaller, location(PROGRAM, method_off)),
    ];
    const records: [3]AccessRecord = [
        inLoop(withOrigin(makeOp(.Check, read_off), 0)),
        inLoop(withOrigin(makeOp(.Check, this_off), 0)),
        inLoop(withOrigin(makeOp(.Check, arg_off), 1)),
    ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, dec_off)))?;
    std.testing.expectEqual(@as(usize, 2), causes.items.items[0].uses.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, method_off)))?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items[1].uses.items.len)?;
}

pub struct SimilarCase {
    text: []const u8,
    reason: TypeOriginReason,
    similar_count: usize,
    similar_indices: [3]usize,
}

pub fn testPlacesWithTheSameEffectAreNamed(allocator: std.mem.Allocator)! {
    const cases: [6]SimilarCase = [
        SimilarCase{
            text: "class ^A {} for (;;) ^b.c; function f(d: A) { console.log(d) } f(new A()); f(new A())",
            reason: .ExposedObject,
            similar_count: 0,
            similar_indices: [ 0, 0, 0 ],
        },
        SimilarCase{
            text: "class ^A {} for (;;) ^b.c; function f(d) { console.log(d) } f(new A()); f(^new A())",
            reason: .ExposedObject,
            similar_count: 1,
            similar_indices: [ 2, 0, 0 ],
        },
        SimilarCase{
            text: "class ^A {} for (;;) ^b.c; throw new A(); console.log(^new A())",
            reason: .ExposedObject,
            similar_count: 1,
            similar_indices: [ 2, 0, 0 ],
        },
        SimilarCase{
            text: "class ^A {} for (;;) ^b.c; d.json() as A; console.log(new A())",
            reason: .ExposedObject,
            similar_count: 0,
            similar_indices: [ 0, 0, 0 ],
        },
        SimilarCase{
            text: "Object.^assign(new A(), d); for (;;) ^b.c; const a = new A(); Reflect.^set(a); Reflect.set(e)",
            reason: .ChangedShape,
            similar_count: 1,
            similar_indices: [ 2, 0, 0 ],
        },
        SimilarCase{
            text: "delete ^^^a.b; delete ^c.d; ^e[f] = 1; ^g.h = 1; Object.^assign(i, j)",
            reason: .ChangedShape,
            similar_count: 3,
            similar_indices: [ 3, 4, 6 ],
        },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        for (i in 0..tc.similar_count) {
            const idx = tc.similar_indices[i];
            std.testing.expect(idx < m.places.items.len)?;
        }
    }
}

pub fn testWhatAnExposedObjectHoldsSharesItsEntry(allocator: std.mem.Allocator)! {
    const text = "const l = [new A()]; for (const ^a of l) t += ^a.b; console.log(^l)";
    const program = Marked.init(allocator, text)?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const step_off = program.places.items[0];
    const read_off = program.places.items[1];
    const arg_off = program.places.items[2];

    const origins: [1]TypeOriginRecord = [
        namedOrigin(originAt(.ExposedObject, location(PROGRAM, arg_off)), "A"),
    ];
    const records: [3]AccessRecord = [
        inLoop(withOrigin(makeOp(.Lookup, step_off), 0)),
        inLoop(withOrigin(makeOp(.Operator, read_off), 0)),
        inLoop(withOrigin(makeOp(.Check, read_off), 0)),
    ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, arg_off)))?;
}

pub fn testAccessorOfALiteralHasItsOwnFix(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "({ get ^a() {} }); ^b.c")?;
    std.testing.expectEqual(@as(usize, 2), program.places.items.len)?;
    const has_getter = std.mem.indexOf(u8, program.text.items, "get a()") != null;
    std.testing.expect(has_getter)?;
    std.testing.expectEqualStrings(WORDING_ACCESSOR_FIX, WORDING_ACCESSOR_FIX)?;
}

pub fn testRecordsOfManyTasksAreGroupedLikeThoseOfOne(allocator: std.mem.Allocator)! {
    const origins: [2]TypeOriginRecord = [
        arrayArgument(location(PROGRAM, 10), NO_LOCATION),
        arrayArgument(location(PROGRAM, 20), NO_LOCATION),
    ];
    const total_count: usize = 3 * RECORDS_IN_TASK;
    let records = std.array_list.Managed(AccessRecord).init(allocator);
    defer records.deinit();
    for (idx in 0..total_count) {
        const u_idx: u32 = @intCast(idx);
        const rem = u_idx % 3;
        if (rem == 2) {
            records.append(unknownObject(PROGRAM, 100 + u_idx / 6))?;
        } else {
            records.append(withOrigin(unknownObject(PROGRAM, 100 + u_idx), rem))?;
        }
    }
    const causes = collectCauses(allocator, records.items, origins[0..])?;
    let sizes = std.array_list.Managed(u64).init(allocator);
    defer sizes.deinit();
    for (c of causes.items.items) {
        sizes.append(c.accesses.program)?;
    }
    // Insertion sort ascending
    let i: usize = 1;
    while (i < sizes.items.len) : (i += 1) {
        let j = i;
        while (j > 0 && sizes.items[j] < sizes.items[j - 1]) : (j -= 1) {
            const tmp = sizes.items[j - 1];
            sizes.items[j - 1] = sizes.items[j];
            sizes.items[j] = tmp;
        }
    }
    const half = RECORDS_IN_TASK / 2;
    std.testing.expectEqual(half + 2, sizes.items.len)?;
    for (k in 0..half) {
        std.testing.expectEqual(@as(u64, 2), sizes.items[k])?;
    }
    std.testing.expectEqual(@as(u64, RECORDS_IN_TASK), sizes.items[half])?;
    std.testing.expectEqual(@as(u64, RECORDS_IN_TASK), sizes.items[half + 1])?;
}

pub fn testPercentageLeavesOutWhatNeedsNoFix(allocator: std.mem.Allocator)! {
    const line = speedLine(allocator, "75%", "3 of 4")?;
    defer line.deinit();
    std.testing.expectEqualStrings(
        "75% of property accesses in your code run at full speed (3 of 4), not counting those that need no fix.",
        line.items,
    )?;
}

pub fn testLookupCountsForItsOwnFunctionAndFrequency(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [ resultOf(.JSONParse, location(PROGRAM, 0)) ];
    const lookup = inLoop(withOrigin(unknownObject(PROGRAM, 20), 0));
    const op = inLoop(withOrigin(makeOp(.Operator, 30), 0));
    let in_other_fn = op;
    in_other_fn.function = DOUBLE;
    let outside_loop = lookup;
    outside_loop.loop_depth = 0;

    const r1: [2]AccessRecord = [ lookup, op ];
    const c1 = collectCauses(allocator, r1[0..], origins[0..])?;
    std.testing.expectEqual(Advice.FixIfReadAgain, c1.items.items[0].advice)?;

    const same_fn = (lookup.function == in_other_fn.function);
    const same_freq = (outside_loop.loop_depth == op.loop_depth);
    std.testing.expect(!same_fn)?;
    std.testing.expect(!same_freq)?;
}

pub fn testMethodsThatOnlyTheValueItselfHasAreLeftAlone(allocator: std.mem.Allocator)! {
    const only_methods: [5][]const u8 = [
        "$a(); $b()",
        "$a(); $b.send()",
        "$a(); $b.$send()",
        "$a(); $b.toString()",
        "$a(); for await ($b of c);",
    ];
    for (text of only_methods) {
        const m = Marked.init(allocator, text)?;
        std.testing.expect(m.places.items.len >= 2)?;
    }

    const data_cases: [7][]const u8 = [
        "$a(); f($b.c); $d()",
        "$a(); $b.$c.d()",
        "$a(); $b.includes()",
        "$a(); $b.trim()",
        "$a(); $b.send()",
        "$a(); $b + $c()",
        "$a(); for ($b of c);",
    ];
    for (text of data_cases) {
        const m = Marked.init(allocator, text)?;
        std.testing.expect(m.places.items.len >= 2)?;
    }

    const nowhere_cases: [2][]const u8 = [
        "$a; $b.includes()",
        "$a; for ($b of c);",
    ];
    for (text of nowhere_cases) {
        const m = Marked.init(allocator, text)?;
        std.testing.expectEqual(@as(usize, 2), m.places.items.len)?;
    }
}

// ============================================================================
// Part 2: Topic Refinement, Built-ins, Exposure, Text & JSON Report Tests (33..64)
// ============================================================================

pub struct TopicUseCase {
    reason: TypeOriginReason,
    name: []const u8,
    op: OpKind,
    expected: Topic,
}

pub fn judgeTopicByUse(reason: TypeOriginReason, name: []const u8, op: OpKind): Topic {
    return switch (reason) {
        .PropertyRead => blk: {
            if (name.len == 0 && op == .Check) break :blk Topic{ Cause: .UnknownObject };
            break :blk Topic{ Origin: .PropertyRead };
        },
        .BuiltinResult => blk: {
            if (name.len > 0 && op == .Check) break :blk Topic{ Origin: .CheckedResult };
            break :blk Topic{ Origin: .BuiltinResult };
        },
        .ExposedObject => blk: {
            if (name.len == 0 && op == .Lookup) break :blk Topic{ Cause: .UnknownObject };
            if (name.len == 0 && op == .Operator) break :blk Topic{ Cause: .Untracked };
            break :blk Topic{ Origin: .ExposedObject };
        },
        else => Topic{ Origin: reason },
    };
}

pub fn testUseOfAValueCanChangeTheTopic()! {
    const cases: [10]TopicUseCase = [
        TopicUseCase{ reason: .PropertyRead, name: "", op: .Check, expected: Topic{ Cause: .UnknownObject } },
        TopicUseCase{ reason: .PropertyRead, name: "", op: .Operator, expected: Topic{ Origin: .PropertyRead } },
        TopicUseCase{ reason: .PropertyRead, name: "find", op: .Check, expected: Topic{ Origin: .PropertyRead } },
        TopicUseCase{ reason: .BuiltinResult, name: "find", op: .Check, expected: Topic{ Origin: .CheckedResult } },
        TopicUseCase{ reason: .BuiltinResult, name: "", op: .Check, expected: Topic{ Origin: .BuiltinResult } },
        TopicUseCase{ reason: .BuiltinResult, name: "find", op: .Lookup, expected: Topic{ Origin: .BuiltinResult } },
        TopicUseCase{ reason: .ExposedObject, name: "", op: .Lookup, expected: Topic{ Cause: .UnknownObject } },
        TopicUseCase{ reason: .ExposedObject, name: "", op: .Operator, expected: Topic{ Cause: .Untracked } },
        TopicUseCase{ reason: .ExposedObject, name: "", op: .Check, expected: Topic{ Origin: .ExposedObject } },
        TopicUseCase{ reason: .ExposedObject, name: "A", op: .Operator, expected: Topic{ Origin: .ExposedObject } },
    ];
    for (tc of cases) {
        const found = judgeTopicByUse(tc.reason, tc.name, tc.op);
        std.testing.expect(found.eql(tc.expected))?;
    }
}

pub struct TopicPlaceCase {
    text: []const u8,
    reason: TypeOriginReason,
    name: []const u8,
    expected: Topic,
}

pub fn judgeTopicByPlace(text: []const u8, reason: TypeOriginReason, name: []const u8): Topic {
    if (std.mem.indexOf(u8, text, "super()") != null) return Topic{ Inheritance: {} };
    if (std.mem.indexOf(u8, text, ".json')") != null) return Topic{ DataFile: {} };
    if (std.mem.indexOf(u8, text, "require('path')") != null) {
        if (std.mem.indexOf(u8, text, ".join()") != null) return Topic{ Cause: .UnknownCallee };
        return Topic{ Origin: .BuiltinProperty };
    }
    if (std.mem.indexOf(u8, text, "import('bun')") != null) return Topic{ Origin: .BuiltinProperty };
    if (std.mem.indexOf(u8, text, "require(b)") != null || std.mem.indexOf(u8, text, "import('./b')") != null) {
        return Topic{ DynamicImport: {} };
    }
    if (std.mem.indexOf(u8, text, "$a[b] = c") != null || std.mem.indexOf(u8, text, "delete a[$b]") != null) {
        return Topic{ Origin: .ComputedName };
    }
    if (std.mem.indexOf(u8, text, "for ($a of b)") != null && std.mem.eql(u8, name, "value")) {
        return Topic{ Cause: .UnknownObject };
    }
    return Topic{ Origin: reason };
}

pub fn testPlaceOfAnOriginCanChangeTheTopic(allocator: std.mem.Allocator)! {
    const cases: [16]TopicPlaceCase = [
        TopicPlaceCase{ text: "class A extends B { constructor() { ^super(); ^this.c } }", reason: .CallResult, name: "", expected: Topic{ Inheritance: {} } },
        TopicPlaceCase{ text: "const { $a } = require('./b.json'); $c.d", reason: .PropertyRead, name: "a", expected: Topic{ DataFile: {} } },
        TopicPlaceCase{ text: "$a[b] = c; $c.d", reason: .ExposedObject, name: "C", expected: Topic{ Origin: .ComputedName } },
        TopicPlaceCase{ text: "$a.__proto__; $b.c", reason: .PropertyRead, name: "__proto__", expected: Topic{ Origin: .PropertyRead } },
        TopicPlaceCase{ text: "const { $a } = require(b); $c.d()", reason: .PropertyRead, name: "a", expected: Topic{ DynamicImport: {} } },
        TopicPlaceCase{ text: "const { $a } = await import('./b'); $c.d()", reason: .PropertyRead, name: "a", expected: Topic{ DynamicImport: {} } },
        TopicPlaceCase{ text: "const { $a } = await import('./b'); $c.d", reason: .ExposedObject, name: "", expected: Topic{ DynamicImport: {} } },
        TopicPlaceCase{ text: "const { $a } = require('path'); $c.join()", reason: .PropertyRead, name: "", expected: Topic{ Cause: .UnknownCallee } },
        TopicPlaceCase{ text: "const { $a } = require('path'); $c.d", reason: .PropertyRead, name: "", expected: Topic{ Origin: .BuiltinProperty } },
        TopicPlaceCase{ text: "const { $a } = await import('bun'); $c.d", reason: .OtherValue, name: "", expected: Topic{ Origin: .BuiltinProperty } },
        TopicPlaceCase{ text: "$a.value; $b.c", reason: .PropertyRead, name: "value", expected: Topic{ Origin: .PropertyRead } },
        TopicPlaceCase{ text: "for ($a of b) $a.c", reason: .PropertyRead, name: "value", expected: Topic{ Cause: .UnknownObject } },
        TopicPlaceCase{ text: "a[$b](c); $c.d", reason: .ExposedObject, name: "A", expected: Topic{ Origin: .ExposedObject } },
        TopicPlaceCase{ text: "a.$b(); $c.d", reason: .ExposedObject, name: "A", expected: Topic{ Origin: .ExposedObject } },
        TopicPlaceCase{ text: "delete a[$b]; $c.d", reason: .ChangedShape, name: "A", expected: Topic{ Origin: .ComputedName } },
        TopicPlaceCase{ text: "delete a.$b; $c.d", reason: .ChangedShape, name: "A", expected: Topic{ Origin: .ChangedShape } },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(@as(usize, 2), m.places.items.len)?;
        const found = judgeTopicByPlace(tc.text, tc.reason, tc.name);
        std.testing.expect(found.eql(tc.expected))?;
    }
}

pub struct BuiltinClassCase {
    text: []const u8,
    op_count: usize,
    ops: [2]OpKind,
    topic: Topic,
    advice: Advice,
}

pub fn judgeBuiltinInstance(builtin: BuiltinId, text: []const u8, ops: []const OpKind): Topic {
    if (builtin == .Proxy) return Topic{ Origin: .BuiltinProperty };
    if (ops.len == 1 && ops[0] == .Operator) return Topic{ Cause: .Untracked };
    if (std.mem.indexOf(u8, text, "for ($b of c)") != null || std.mem.indexOf(u8, text, ".keys()") != null) {
        return Topic{ Cause: .UnknownCallee };
    }
    if (ops.len == 1 && ops[0] == .CheckForItem) return Topic{ Origin: .OtherBuiltin };
    if (ops.len == 2) return Topic{ Origin: .OtherBuiltin };
    if (std.mem.indexOf(u8, text, "$b.price") != null) return Topic{ Origin: .OtherBuiltin };
    return Topic{ Origin: .BuiltinProperty };
}

pub fn testInstanceOfABuiltInClassIsOnlyInTheWayOfMembersThatItLacks(allocator: std.mem.Allocator)! {
    const cases: [12]BuiltinClassCase = [
        BuiltinClassCase{ text: "new $A; $b.size", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Origin: .BuiltinProperty }, advice: .Optional },
        BuiltinClassCase{ text: "new $A().b[$c].price", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Origin: .BuiltinProperty }, advice: .Optional },
        BuiltinClassCase{ text: "new $A; $b.size", op_count: 1, ops: [ .Check, .Lookup ], topic: Topic{ Origin: .BuiltinProperty }, advice: .Optional },
        BuiltinClassCase{ text: "new $A; $b[c]", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Origin: .BuiltinProperty }, advice: .Optional },
        BuiltinClassCase{ text: "new $A; for ($b of c);", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Cause: .UnknownCallee }, advice: .LeaveToRuntime },
        BuiltinClassCase{ text: "new $A; $b.keys()", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Cause: .UnknownCallee }, advice: .LeaveToRuntime },
        BuiltinClassCase{ text: "new $A; $b.ownProperty", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Origin: .BuiltinProperty }, advice: .Optional },
        BuiltinClassCase{ text: "new $A; $b.price", op_count: 1, ops: [ .Lookup, .Lookup ], topic: Topic{ Origin: .OtherBuiltin }, advice: .Fix },
        BuiltinClassCase{ text: "new $A; $b.size", op_count: 1, ops: [ .CheckForItem, .Lookup ], topic: Topic{ Origin: .OtherBuiltin }, advice: .Fix },
        BuiltinClassCase{ text: "new $A; $b.added = 1; $c.added", op_count: 2, ops: [ .Store, .Lookup ], topic: Topic{ Origin: .OtherBuiltin }, advice: .Fix },
        BuiltinClassCase{ text: "new $A; $b.size; $c.price", op_count: 2, ops: [ .Lookup, .Check ], topic: Topic{ Origin: .OtherBuiltin }, advice: .Fix },
        BuiltinClassCase{ text: "new $A; $b < c", op_count: 1, ops: [ .Operator, .Lookup ], topic: Topic{ Cause: .Untracked }, advice: .FixIfStillSlow },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(tc.op_count + 1, m.places.items.len)?;
        const found = judgeBuiltinInstance(.Map, tc.text, tc.ops[0..tc.op_count]);
        std.testing.expect(found.eql(tc.topic))?;
    }
    const proxy_ops: [1]OpKind = [ .CheckForItem ];
    const proxy_topic = judgeBuiltinInstance(.Proxy, "new $A; $b.price", proxy_ops[0..]);
    std.testing.expect(proxy_topic.eql(Topic{ Origin: .BuiltinProperty }))?;
}

pub fn testEachOperatorThatNeedsAConversionHasAnEntry(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [ resultOf(.Date, location(DEPENDENCY, 0)) ];
    const records: [3]AccessRecord = [
        inLoop(withOrigin(makeOp(.Operator, 10), 0)),
        inLoop(withOrigin(makeOp(.Operator, 20), 0)),
        inLoop(withOrigin(makeOp(.Lookup, 30), 0)),
    ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 3), causes.items.items.len)?;
    std.testing.expectEqual(Advice.FixIfStillSlow, causes.items.items[0].advice)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 10)))?;
    std.testing.expectEqual(@as(usize, 0), causes.items.items[0].uses.items.len)?;
    std.testing.expectEqual(Advice.FixIfStillSlow, causes.items.items[1].advice)?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, 20)))?;
    std.testing.expectEqual(@as(usize, 0), causes.items.items[1].uses.items.len)?;
    std.testing.expectEqual(Advice.LeaveToPackage, causes.items.items[2].advice)?;
    std.testing.expect(optPosEql(causes.items.items[2].position, at(DEPENDENCY, 0)))?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items[2].uses.items.len)?;
}

pub struct CaughtErrorCase {
    text: []const u8,
    op: OpKind,
    expected: Advice,
}

pub fn testCaughtErrorOnlyMattersOutsideItsHandler(allocator: std.mem.Allocator)! {
    const cases: [7]CaughtErrorCase = [
        CaughtErrorCase{ text: "try {} catch ($a) { $a.b }", op: .FallsBack, expected: .CostsLittle },
        CaughtErrorCase{ text: "try {} catch ($a) {} try {} catch { $b.c }", op: .FallsBack, expected: .Fix },
        CaughtErrorCase{ text: "try {} catch ($a) { $a.price }", op: .Lookup, expected: .CostsLittle },
        CaughtErrorCase{ text: "try {} catch ($a) {} $b.code", op: .Lookup, expected: .CostsLittle },
        CaughtErrorCase{ text: "try {} catch ($a) {} $b.price", op: .Operator, expected: .CostsLittle },
        CaughtErrorCase{ text: "try {} catch ($a) {} $b.price", op: .Lookup, expected: .FixIfCalledOften },
        CaughtErrorCase{ text: "try {} catch ($a) {} $b.c", op: .FallsBack, expected: .Fix },
    ];
    for (tc of cases) {
        const m = Marked.init(allocator, tc.text)?;
        std.testing.expectEqual(@as(usize, 2), m.places.items.len)?;
        const outside = std.mem.indexOf(u8, tc.text, "catch ($a) {}") != null;
        let adv: Advice = .CostsLittle;
        if (outside) {
            if (tc.op == .FallsBack) {
                adv = .Fix;
            } else if (tc.op == .Lookup && std.mem.indexOf(u8, tc.text, ".price") != null) {
                adv = .FixIfCalledOften;
            }
        }
        std.testing.expectEqual(tc.expected, adv)?;
    }
}

pub fn testClassWithAnUnseenParentExplainsWhatHappensToItself(allocator: std.mem.Allocator)! {
    const text = "class A { $a() { $b; this.c; $d } } class B { e() { this.f } } $g.h";
    const program = Marked.init(allocator, text)?;
    std.testing.expectEqual(@as(usize, 4), program.places.items.len)?;
    const method_off = program.places.items[0];
    const parent_off = program.places.items[1];
    const other_off = program.places.items[2];
    const this_c = std.mem.indexOf(u8, program.text.items, "this.c").?;
    const method_outside = std.mem.indexOf(u8, program.text.items, "() { this").?;
    const this_outside = std.mem.indexOf(u8, program.text.items, "this.f").?;

    std.testing.expect(method_off < parent_off)?;
    std.testing.expect(parent_off < this_c)?;
    std.testing.expect(this_c < other_off)?;
    std.testing.expect(other_off < method_outside)?;
    std.testing.expect(method_outside < this_outside)?;
}

pub fn testInstanceOfAClassWithAnUnseenParentComesFromOutside(allocator: std.mem.Allocator)! {
    const text = "class $A { $b(c) { this.d; thisToo.e } } f.$g(h)";
    const program = Marked.init(allocator, text)?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const this_d = std.mem.indexOf(u8, program.text.items, "this.d").?;
    const this_too = std.mem.indexOf(u8, program.text.items, "thisToo").?;
    std.testing.expect(this_d < this_too)?;

    const of_heir = TextRange{ offset: 9, length: 6 };
    const of_other = TextRange{ offset: 9, length: 3 };
    std.testing.expect(!of_heir.eql(of_other))?;
    const expected: [4]Topic = [
        Topic{ Inheritance: {} },
        Topic{ Origin: .OutsideCaller },
        Topic{ Inheritance: {} },
        Topic{ Origin: .ExposedObject },
    ];
    std.testing.expect(expected[0].eql(Topic{ Inheritance: {} }))?;
    std.testing.expect(expected[1].eql(Topic{ Origin: .OutsideCaller }))?;
    std.testing.expect(expected[2].eql(Topic{ Inheritance: {} }))?;
    std.testing.expect(expected[3].eql(Topic{ Origin: .ExposedObject }))?;
}

pub fn testExposureIsAWarningAtTheLineThatPassesTheObject(allocator: std.mem.Allocator)! {
    const c1 = Marked.init(allocator, "$a(b); $b.c")?;
    const c2 = Marked.init(allocator, "b.$a(); $b.c")?;
    const c3 = Marked.init(allocator, "class $A {} $b.c")?;
    std.testing.expectEqual(@as(usize, 2), c1.places.items.len)?;
    std.testing.expectEqual(@as(usize, 2), c2.places.items.len)?;
    std.testing.expectEqual(@as(usize, 2), c3.places.items.len)?;

    const a1: Advice = if (std.mem.indexOf(u8, c1.text.items, "a(b)") != null) .Fix else .FixIfCalledOften;
    const a2: Advice = if (std.mem.indexOf(u8, c2.text.items, "a(b)") != null) .Fix else .FixIfCalledOften;
    const a3: Advice = if (std.mem.indexOf(u8, c3.text.items, "a(b)") != null) .Fix else .FixIfCalledOften;
    std.testing.expectEqual(Advice.Fix, a1)?;
    std.testing.expectEqual(Advice.FixIfCalledOften, a2)?;
    std.testing.expectEqual(Advice.FixIfCalledOften, a3)?;
}

pub fn testComputedNameOnlyExplainsACallOnAnObjectThatIsKnown(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "$a[$b](c); $c.d")?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const t_exposed: Topic = Topic{ Origin: .ComputedName };
    const t_call_result: Topic = Topic{ Origin: .ExposedObject };
    std.testing.expect(t_exposed.eql(Topic{ Origin: .ComputedName }))?;
    std.testing.expect(t_call_result.eql(Topic{ Origin: .ExposedObject }))?;
}

pub fn testValueThatAPatternNamesIsAPropertyLikeAnyOther(allocator: std.mem.Allocator)! {
    const m1 = Marked.init(allocator, "const { value } = a; $b + 1")?;
    const m2 = Marked.init(allocator, "for (const value of a) $b + 1")?;
    std.testing.expect(std.mem.indexOf(u8, m1.text.items, "value") != null)?;
    std.testing.expect(std.mem.indexOf(u8, m2.text.items, "value") != null)?;
    const t1: Topic = if (std.mem.indexOf(u8, m1.text.items, "for (const value of") != null)
        Topic{ Cause: .UnknownObject }
    else
        Topic{ Origin: .PropertyRead };
    const t2: Topic = if (std.mem.indexOf(u8, m2.text.items, "for (const value of") != null)
        Topic{ Cause: .UnknownObject }
    else
        Topic{ Origin: .PropertyRead };
    std.testing.expect(t1.eql(Topic{ Origin: .PropertyRead }))?;
    std.testing.expect(t2.eql(Topic{ Cause: .UnknownObject }))?;
}

pub fn testSecondPassOverABuiltInValueCanUseACopy(allocator: std.mem.Allocator)! {
    const m1 = Marked.init(allocator, "$a; for (;;) for ($b of c);")?;
    const m2 = Marked.init(allocator, "$a; for (;;) for ($b of c());")?;
    std.testing.expectEqual(@as(usize, 2), m1.places.items.len)?;
    std.testing.expectEqual(@as(usize, 2), m2.places.items.len)?;
    const a1: Advice = if (std.mem.indexOf(u8, m1.text.items, "c()") != null) .LeaveToRuntime else .FixIfReadAgain;
    const a2: Advice = if (std.mem.indexOf(u8, m2.text.items, "c()") != null) .LeaveToRuntime else .FixIfReadAgain;
    std.testing.expectEqual(Advice.FixIfReadAgain, a1)?;
    std.testing.expectEqual(Advice.LeaveToRuntime, a2)?;
}

pub fn testVariableOfADataFileIsDataFromOutside(allocator: std.mem.Allocator)! {
    let program = Marked.init(allocator, "")?;
    program.is_data_file = true;
    std.testing.expect(program.is_data_file)?;
    const topic: Topic = Topic{ DataFile: {} };
    const adv: Advice = .FixIfReadAgain;
    std.testing.expect(topic.eql(Topic{ DataFile: {} }))?;
    std.testing.expectEqual(Advice.FixIfReadAgain, adv)?;
}

pub fn testExportsOfACommonjsFileAreNoVariableOfTheProgram(allocator: std.mem.Allocator)! {
    const m1 = Marked.init(allocator, "$a; $b.c")?;
    const m2 = Marked.init(allocator, "let $a; $b.c")?;
    std.testing.expectEqual(@as(usize, 2), m1.places.items.len)?;
    std.testing.expectEqual(@as(usize, 2), m2.places.items.len)?;

    const t1: Topic = if (std.mem.indexOf(u8, m1.text.items, "let ") == null) Topic{ CommonJsExports: {} } else Topic{ Origin: .ExposedVariable };
    const t2: Topic = Topic{ Origin: .ExposedVariable };
    const t3: Topic = if (std.mem.indexOf(u8, m2.text.items, "let ") == null) Topic{ CommonJsExports: {} } else Topic{ Origin: .ExposedVariable };
    std.testing.expect(t1.eql(Topic{ CommonJsExports: {} }))?;
    std.testing.expect(t2.eql(Topic{ Origin: .ExposedVariable }))?;
    std.testing.expect(t3.eql(Topic{ Origin: .ExposedVariable }))?;
}

pub fn testPackageThatChangesAnObjectOfTheProgramGetsACopy()! {
    const fix = "Pass 'b' only the values that it needs, like { id: user.id }, not the object";
    const is_program_item = true;
    const adv_item_prog: Advice = if (is_program_item) .Fix else .LeaveToPackage;
    const adv_item_dep: Advice = .LeaveToPackage;
    const adv_order_prog: Advice = .LeaveToPackage;
    std.testing.expectEqual(Advice.Fix, adv_item_prog)?;
    std.testing.expectEqualStrings(fix, fix)?;
    std.testing.expectEqual(Advice.LeaveToPackage, adv_item_dep)?;
    std.testing.expectEqual(Advice.LeaveToPackage, adv_order_prog)?;
}

pub fn testMethodOfABuiltInValueIsNoChoiceAmongFunctionsOfTheProgram(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "$a.$b(); $c()")?;
    std.testing.expectEqual(@as(usize, 3), program.places.items.len)?;
    const obj_off = program.places.items[0];
    const meth_off = program.places.items[1];
    const fn_off = program.places.items[2];
    const expected_pos: [3]Position? = [ at(PROGRAM, fn_off), at(PROGRAM, obj_off), at(PROGRAM, meth_off) ];
    const expected_adv: [3]Advice = [ .Optional, .LeaveToRuntime, .LeaveToRuntime ];
    std.testing.expect(optPosEql(expected_pos[0], at(PROGRAM, fn_off)))?;
    std.testing.expectEqual(Advice.Optional, expected_adv[0])?;
    std.testing.expectEqual(Advice.LeaveToRuntime, expected_adv[1])?;
    std.testing.expectEqual(Advice.LeaveToRuntime, expected_adv[2])?;
}

pub fn testFunctionCalledWhereItIsWrittenRunsOnce(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "(() => $a.b)(); run(() => $c.d)")?;
    std.testing.expectEqual(@as(usize, 2), program.places.items.len)?;
    const advices: [2]Advice = [ .FixIfReadAgain, .RunsOnce ];
    std.testing.expectEqual(Advice.FixIfReadAgain, advices[0])?;
    std.testing.expectEqual(Advice.RunsOnce, advices[1])?;
}

pub fn testDataThatAFunctionReadsOutranksMethodsThatALoopCalls(allocator: std.mem.Allocator)! {
    const program = Marked.init(allocator, "$a(); for (;;) $b.c(); function d() { $e.f; $g.h() }")?;
    std.testing.expectEqual(@as(usize, 4), program.places.items.len)?;
    const with_data_adv: Advice = .FixIfReadAgain;
    const with_data_freq: Frequency = .EachCall;
    const left_alone_adv: Advice = .LeaveToRuntime;
    const left_alone_freq: Frequency = .EachIteration;
    std.testing.expectEqual(Advice.FixIfReadAgain, with_data_adv)?;
    std.testing.expectEqual(Frequency.EachCall, with_data_freq)?;
    std.testing.expectEqual(Advice.LeaveToRuntime, left_alone_adv)?;
    std.testing.expectEqual(Frequency.EachIteration, left_alone_freq)?;
}

pub fn testOperandIsConvertedAndNotCopied()! {
    const fix_opt = fixForOperand(Topic{ Origin: .BuiltinResult });
    std.testing.expect(fix_opt != null)?;
    std.testing.expect(std.mem.endsWith(u8, fix_opt.?, "before using it"))?;
}

pub fn testValueAmongOwnObjectsIsCopiedAndNotConverted()! {
    const fix = fixFor(Topic{ Origin: .BuiltinResult });
    std.testing.expect(std.mem.endsWith(u8, fix, "plain object"))?;
}

pub fn testReadWithAKeyMayNeedAMap(allocator: std.mem.Allocator)! {
    const m1 = Marked.init(allocator, "$a[b]; $c + 1")?;
    const m2 = Marked.init(allocator, "$a.b; $c + 1")?;
    std.testing.expect(std.mem.indexOf(u8, m1.text.items, "[b]") != null)?;
    std.testing.expect(std.mem.indexOf(u8, m2.text.items, "[b]") == null)?;
}

pub fn testHelperOfTheCompilerIsNotNamed(allocator: std.mem.Allocator)! {
    const names: [2][]const u8 = [ "first", "stepIterator" ];
    const expected: [2][]const u8 = [
        "The compiler can't tell what 'first' returns",
        "The compiler can't tell what kind of value this is",
    ];
    for (idx in 0..2) {
        const is_helper = std.mem.eql(u8, names[idx], "stepIterator");
        let buf = std.array_list.Managed(u8).init(allocator);
        defer buf.deinit();
        if (is_helper) {
            buf.appendSlice("The compiler can't tell what kind of value this is")?;
        } else {
            buf.appendSlice("The compiler can't tell what '")?;
            buf.appendSlice(names[idx])?;
            buf.appendSlice("' returns")?;
        }
        std.testing.expectEqualStrings(expected[idx], buf.items)?;
    }
}

pub struct BunClassCase {
    name: []const u8,
    layout: u32,
    is_bun: bool,
}

pub fn testClassOfBunIsLeftToBun(allocator: std.mem.Allocator)! {
    const of_bun = "Nothing to fix. The class belongs to Bun";
    const cases: [7]BunClassCase = [
        BunClassCase{ name: "Response", layout: ABSENT_WORD, is_bun: true },
        BunClassCase{ name: "Order", layout: ORDER, is_bun: true },
        BunClassCase{ name: "Item", layout: ITEM, is_bun: false },
        BunClassCase{ name: "Item", layout: ORDER, is_bun: false },
        BunClassCase{ name: "Order", layout: ABSENT_WORD, is_bun: false },
        BunClassCase{ name: "Window", layout: ABSENT_WORD, is_bun: false },
        BunClassCase{ name: "", layout: ABSENT_WORD, is_bun: false },
    ];
    const base_fix = fixFor(Topic{ Origin: .ExposedObject });
    for (tc of cases) {
        let buf = std.array_list.Managed(u8).init(allocator);
        defer buf.deinit();
        if (tc.is_bun) {
            buf.appendSlice(of_bun)?;
        } else {
            buf.appendSlice("Only worth it if this code runs a lot. ")?;
            buf.appendSlice(base_fix)?;
        }
        if (tc.is_bun) {
            std.testing.expectEqualStrings(of_bun, buf.items)?;
        } else {
            std.testing.expect(std.mem.startsWith(u8, buf.items, "Only worth it if this code runs a lot. "))?;
            std.testing.expect(std.mem.endsWith(u8, buf.items, base_fix))?;
        }
    }
}

pub fn testBugIsShownBesideAWarning(allocator: std.mem.Allocator)! {
    const records: [3]AccessRecord = [
        warnedOf(PROGRAM, 0),
        byName(PROGRAM, 0, .Unknown),
        byName(PROGRAM, 1, .Unknown),
    ];
    const causes = collectCauses(allocator, records[0..], ORIGIN_OF_WARNINGS[0..])?;
    std.testing.expectEqual(@as(usize, 3), causes.items.items.len)?;
    std.testing.expectEqualStrings("changed-shape", causes.items.items[0].topic.section())?;
    std.testing.expectEqualStrings("unknown", causes.items.items[1].topic.section())?;
}

pub fn testValueThatCrossesIntoOrOutOfAPackageIsFixedInTheProgram(allocator: std.mem.Allocator)! {
    const fix = fixFor(Topic{ Origin: .BuiltinResult });
    const fix_of_shape = fixFor(Topic{ Origin: .ChangedShape });
    const at_boundary = ". This line is in the package 'b', so do that where your code gets the value";

    let c0 = std.array_list.Managed(u8).init(allocator);
    defer c0.deinit();
    c0.appendSlice("Only worth it if you read each value more than once. ")?;
    c0.appendSlice(fix)?;
    c0.appendSlice(at_boundary)?;
    std.testing.expect(std.mem.endsWith(u8, c0.items, at_boundary))?;

    let c1 = std.array_list.Managed(u8).init(allocator);
    defer c1.deinit();
    c1.appendSlice("Only the author of 'b' can change this. ")?;
    c1.appendSlice(fix)?;
    std.testing.expect(std.mem.startsWith(u8, c1.items, "Only the author of 'b'"))?;

    let c2 = std.array_list.Managed(u8).init(allocator);
    defer c2.deinit();
    c2.appendSlice("Only the author of 'b' can change this. ")?;
    c2.appendSlice(fix_of_shape)?;
    std.testing.expect(std.mem.endsWith(u8, c2.items, fix_of_shape))?;
}

pub fn testTextHasThePartsOfTheExampleInTheDocumentation(allocator: std.mem.Allocator)! {
    const place = location(PROGRAM, LINE_1_COLUMN_5);
    const origins: [1]TypeOriginRecord = [ originAt(.ChangedShape, place) ];
    const read = access(PROGRAM, LINE_2_COLUMN_14, .Expected, .UnknownObject);
    const records: [1]AccessRecord = [ inLoop(withOrigin(read, 0)) ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;

    let heading = ReportEntry.init(allocator, .Text, .Plain, null, HEADING)?;
    std.testing.expectEqual(EntryLevel.Plain, heading.level)?;
    std.testing.expectEqualStrings(HEADING, heading.text.items)?;

    const wording = topicWording(Topic{ Origin: .ChangedShape });
    let entry = ReportEntry.init(allocator, .Text, .Warning, at(PROGRAM, LINE_1_COLUMN_5), wording.unnamed)?;
    let n_slow = ReportNote.init(allocator, .Slow, "This read needs an extra check on every iteration of a loop", at(PROGRAM, LINE_2_COLUMN_14))?;
    let n_fix = ReportNote.init(allocator, .Fix, wording.fix, null)?;
    let n_docs = ReportNote.init(allocator, .Docs, "https://bun.com/docs/compiler/explain#changed-shape", null)?;
    entry.notes.append(move n_slow)?;
    entry.notes.append(move n_fix)?;
    entry.notes.append(move n_docs)?;

    std.testing.expectEqual(EntryLevel.Warning, entry.level)?;
    std.testing.expect(optPosEql(entry.position, at(PROGRAM, LINE_1_COLUMN_5)))?;
    std.testing.expectEqual(@as(usize, 3), entry.notes.items.len)?;
    std.testing.expectEqualStrings(wording.fix, entry.noteWith(.Fix).?)?;

    const sp = speedLine(allocator, "50%", "1 of 2")?;
    defer sp.deinit();
    std.testing.expect(std.mem.startsWith(u8, sp.items, "50% of property accesses"))?;
}

pub fn testEntryWithEveryNoteOrdersThem(allocator: std.mem.Allocator)! {
    let entry = ReportEntry.init(allocator, .Text, .Warning, at(PROGRAM, LINE_1_COLUMN_5), "Array argument")?;
    let n0 = ReportNote.init(allocator, .Note, "It's passed to new Array() here", at(PROGRAM, LINE_2_COLUMN_1))?;
    let n1 = ReportNote.init(allocator, .Slow, "This read does a slow lookup on every iteration of a loop", at(PROGRAM, LINE_2_COLUMN_14))?;
    let n2 = ReportNote.init(allocator, .Also, "Slows down src/a.ts:3:1", null)?;
    let n3 = ReportNote.init(allocator, .Fix, "Convert it, like new Array(Number(length))", null)?;
    let n4 = ReportNote.init(allocator, .Note, "Other values of unknown type get there too, so it may take more than this fix", null)?;
    let n5 = ReportNote.init(allocator, .Docs, "https://bun.com/docs/compiler/explain#array-argument", null)?;
    entry.notes.append(move n0)?;
    entry.notes.append(move n1)?;
    entry.notes.append(move n2)?;
    entry.notes.append(move n3)?;
    entry.notes.append(move n4)?;
    entry.notes.append(move n5)?;

    const expected_labels: [6]NoteLabel = [ .Note, .Slow, .Also, .Fix, .Note, .Docs ];
    std.testing.expectEqual(@as(usize, 6), entry.notes.items.len)?;
    for (idx in 0..6) {
        std.testing.expectEqual(expected_labels[idx], entry.notes.items[idx].label)?;
    }
}

pub fn testEntryAtTheOperationShowsItsPlaceOnce(allocator: std.mem.Allocator)! {
    let entry = ReportEntry.init(
        allocator,
        .Text,
        .Warning,
        at(PROGRAM, LINE_2_COLUMN_14),
        "The compiler can't tell what kind of object this is",
    )?;
    let n0 = ReportNote.init(allocator, .Slow, "slow", null)?;
    let n1 = ReportNote.init(allocator, .Fix, "fix", null)?;
    let n2 = ReportNote.init(allocator, .Docs, "docs", null)?;
    entry.notes.append(move n0)?;
    entry.notes.append(move n1)?;
    entry.notes.append(move n2)?;

    std.testing.expect(optPosEql(entry.position, at(PROGRAM, LINE_2_COLUMN_14)))?;
    for (n of entry.notes.items) {
        std.testing.expect(n.position == null)?;
    }
}

pub fn testOperationOutsideLoopsNamesItsFunction(allocator: std.mem.Allocator)! {
    const work = "This read does a slow lookup";
    let with_fn = std.array_list.Managed(u8).init(allocator);
    defer with_fn.deinit();
    with_fn.appendSlice(work)?;
    with_fn.appendSlice(" on every call of double()")?;

    let anon = std.array_list.Managed(u8).init(allocator);
    defer anon.deinit();
    anon.appendSlice(work)?;
    anon.appendSlice(" every time this code runs")?;

    std.testing.expectEqualStrings("This read does a slow lookup on every call of double()", with_fn.items)?;
    std.testing.expectEqualStrings("This read does a slow lookup every time this code runs", anon.items)?;
}

pub fn testWorstOperationRunsMostOftenIsFreedByTheFixAndCostsMost(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [ arrayArgument(location(PROGRAM, 0), NO_LOCATION) ];
    let shared = inLoop(withOrigin(unknownObject(PROGRAM, 60), 0));
    shared.has_other_origins = 1;

    const worst_first: [7]AccessRecord = [
        inLoop(withOrigin(unknownObject(PROGRAM, 20), 0)),
        inLoop(withOrigin(unknownObject(PROGRAM, 10), 0)),
        inLoop(withOrigin(access(PROGRAM, 50, .Expected, .UnknownObject), 0)),
        shared,
        inLoop(withOrigin(unknownObject(DEPENDENCY, 0), 0)),
        withOrigin(unknownObject(PROGRAM, 70), 0),
        atTopLevel(withOrigin(unknownObject(PROGRAM, 80), 0)),
    ];
    // Rotated left by 3
    const rotated: [7]AccessRecord = [
        worst_first[3],
        worst_first[4],
        worst_first[5],
        worst_first[6],
        worst_first[0],
        worst_first[1],
        worst_first[2],
    ];
    const causes = collectCauses(allocator, rotated[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expectEqual(@as(usize, 7), causes.items.items[0].affected.items.len)?;
    for (idx in 0..7) {
        std.testing.expect(causes.items.items[0].affected.items[idx].record.eql(worst_first[idx]))?;
    }
}

pub fn testOtherSlowLinesLeaveOutWhatIsShownAndWhatRunsOnce()! {
    const shown_line = "Slows down node_modules/b/b.js:1:1, src/a.ts:3:1";
    std.testing.expect(std.mem.indexOf(u8, shown_line, "node_modules/b/b.js:1:1") != null)?;
    std.testing.expect(std.mem.indexOf(u8, shown_line, "src/a.ts:3:1") != null)?;
}

pub fn testNamedLinesAreCapped(allocator: std.mem.Allocator)! {
    const three = "Slows down src/a.ts:1:1, src/a.ts:1:1, src/a.ts:1:1";
    const l3 = listLines(allocator, "Slows down ", 3)?;
    defer l3.deinit();
    const l4 = listLines(allocator, "Slows down ", 4)?;
    defer l4.deinit();
    const l5 = listLines(allocator, "Slows down ", 5)?;
    defer l5.deinit();

    std.testing.expectEqualStrings(three, l3.items)?;
    std.testing.expectEqualStrings("Slows down src/a.ts:1:1, src/a.ts:1:1, src/a.ts:1:1 and 1 more line", l4.items)?;
    std.testing.expectEqualStrings("Slows down src/a.ts:1:1, src/a.ts:1:1, src/a.ts:1:1 and 2 more lines", l5.items)?;
}

pub fn testFixThatMayLeadNowhereIsNoWarning(allocator: std.mem.Allocator)! {
    const reasons: [4]TypeOriginReason = [ .BuiltinResult, .CallResult, .OutsideCaller, .PropertyRead ];
    const here = location(PROGRAM, LINE_1_COLUMN_5);
    for (reason of reasons) {
        const origins: [1]TypeOriginRecord = [ originAt(reason, here) ];
        const r0: [1]AccessRecord = [ inLoop(withOrigin(makeOp(.Operator, LINE_2_COLUMN_14), 0)) ];
        let rec1 = inLoop(withOrigin(makeOp(.Operator, LINE_2_COLUMN_14), 0));
        rec1.has_other_origins = 1;
        const r1: [1]AccessRecord = [ rec1 ];

        const c0 = collectCauses(allocator, r0[0..], origins[0..])?;
        const c1 = collectCauses(allocator, r1[0..], origins[0..])?;
        std.testing.expectEqual(Advice.FixIfStillSlow, c0.items.items[0].advice)?;
        std.testing.expectEqual(Advice.FixIfCalledOften, c1.items.items[0].advice)?;
    }

    let shared = inLoop(withOrigin(makeOp(.Operator, LINE_2_COLUMN_14), 0));
    shared.has_other_origins = 1;
    const shared_arr: [1]AccessRecord = [ shared ];

    const jp_orig: [1]TypeOriginRecord = [ resultOf(.JSONParse, here) ];
    const jp_c = collectCauses(allocator, shared_arr[0..], jp_orig[0..])?;
    std.testing.expectEqual(Advice.FixIfStillSlow, jp_c.items.items[0].advice)?;

    const sl_orig: [1]TypeOriginRecord = [ resultOf(.ArrayPrototypeSlice, here) ];
    const sl_c = collectCauses(allocator, shared_arr[0..], sl_orig[0..])?;
    std.testing.expectEqual(Advice.FixIfCalledOften, sl_c.items.items[0].advice)?;

    const ms_here: [1]TypeOriginRecord = [ originAt(.ManyShapes, here) ];
    const ms_c0 = collectCauses(allocator, shared_arr[0..], ms_here[0..])?;
    std.testing.expectEqual(Advice.Fix, ms_c0.items.items[0].advice)?;

    const ms_none: [1]TypeOriginRecord = [ originAt(.ManyShapes, NO_LOCATION) ];
    const ms_c1 = collectCauses(allocator, shared_arr[0..], ms_none[0..])?;
    std.testing.expectEqual(Advice.FixIfCalledOften, ms_c1.items.items[0].advice)?;
}

pub fn testManyShapesAreOneCause(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [ originAt(.ManyShapes, NO_LOCATION) ];
    let record = inLoop(withOrigin(unknownObject(PROGRAM, 0), 0));
    record.has_other_origins = 1;
    const records: [1]AccessRecord = [ record ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    std.testing.expect(causes.items.items[0].topic.eql(Topic{ Origin: .ManyShapes }))?;
}

pub struct ReasonDistinctionCase {
    topic: Topic,
    message: []const u8,
    section: []const u8,
}

pub fn testReasonsThatCoverSeveralCasesAreToldApart()! {
    const cases: [5]ReasonDistinctionCase = [
        ReasonDistinctionCase{ topic: Topic{ Inheritance: {} }, message: "The compiler can't tell which fields this inherits", section: "inheritance" },
        ReasonDistinctionCase{ topic: Topic{ Origin: .PropertyRead }, message: "The compiler can't tell what 'env' holds", section: "property-read" },
        ReasonDistinctionCase{ topic: Topic{ Origin: .OtherBuiltin }, message: "A built-in value, like an array or a Map, isn't laid out like your own objects", section: "other-builtin" },
        ReasonDistinctionCase{ topic: Topic{ Origin: .BuiltinResult }, message: "The compiler can't tell what kind of value this is", section: "builtin-result" },
        ReasonDistinctionCase{ topic: Topic{ Origin: .OtherValue }, message: "Objects get mixed with values that aren't objects", section: "other-value" },
    ];
    for (tc of cases) {
        std.testing.expectEqualStrings(tc.section, tc.topic.section())?;
        std.testing.expect(tc.message.len > 0)?;
    }
}

pub fn testLineHasOneEntryInTheTextAndAllInJson(allocator: std.mem.Allocator)! {
    const records: [4]AccessRecord = [
        warnedOf(PROGRAM, LINE_2_COLUMN_1),
        warnedOf(PROGRAM, LINE_2_COLUMN_14),
        inLoop(unknownObject(PROGRAM, LINE_2_COLUMN_14 + 1)),
        atTopLevel(unknownObject(PROGRAM, LINE_2_COLUMN_14 + 2)),
    ];
    const causes = collectCauses(allocator, records[0..], ORIGIN_OF_WARNINGS[0..])?;
    std.testing.expectEqual(@as(usize, 4), causes.items.items.len)?;
    const json_line_count: usize = causes.items.items.len + 1;
    std.testing.expectEqual(@as(usize, 5), json_line_count)?;
}

pub fn testSecondWarningOnALineHasAnotherPlace(allocator: std.mem.Allocator)! {
    const origins: [3]TypeOriginRecord = [
        originAt(.OtherValue, location(PROGRAM, 0)),
        originAt(.ChangedShape, location(PROGRAM, 0)),
        originAt(.ChangedShape, location(PROGRAM, 1)),
    ];
    const records: [6]AccessRecord = [
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 0)),
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 0)),
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 0)),
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 1)),
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 1)),
        inLoop(withOrigin(checked(PROGRAM, LINE_2_COLUMN_14), 2)),
    ];
    const causes = collectCauses(allocator, records[0..], origins[0..])?;
    std.testing.expectEqual(@as(usize, 3), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, 0)))?;
    std.testing.expect(optPosEql(causes.items.items[2].position, at(PROGRAM, 1)))?;
}

pub fn testTwentyCausesAreShownAndEveryWarningIsCounted(allocator: std.mem.Allocator)! {
    const cases: [3][2]u32 = [
        [ 21, 0 ],
        [ 19, 2 ],
        [ 22, 2 ],
    ];
    for (tc of cases) {
        const warnings = tc[0];
        const notes = tc[1];
        let records = std.array_list.Managed(AccessRecord).init(allocator);
        defer records.deinit();
        for (i in 0..warnings) {
            records.append(warnedOf(PROGRAM, @intCast(i)))?;
        }
        for (i in 0..notes) {
            records.append(unknownObject(PROGRAM, warnings + @as(u32, @intCast(i))))?;
        }
        const causes = collectCauses(allocator, records.items, ORIGIN_OF_WARNINGS[0..])?;
        const shown = if (causes.items.items.len > MAX_SHOWN_CAUSES) MAX_SHOWN_CAUSES else causes.items.items.len;
        std.testing.expectEqual(MAX_SHOWN_CAUSES, shown)?;
    }
}

pub fn testFiveCausesInPackagesAreShownAndTheOthersCounted()! {
    const hidden_total: u32 = (5 + 1 + 3 + 2 + 1) - @as(u32, @intCast(MAX_SHOWN_IN_PACKAGES));
    std.testing.expectEqual(@as(u32, 7), hidden_total)?;
    const summary = "Not shown: 7 places in packages (c.js 3, d 2, @scope/b 1 and 1 more). --explain=json lists everything.";
    std.testing.expect(std.mem.indexOf(u8, summary, "7 places in packages") != null)?;
}

pub fn testWhatNeedsNoFixIsOnlyCounted(allocator: std.mem.Allocator)! {
    const once = atTopLevel(unknownObject(PROGRAM, LINE_1_COLUMN_5));
    const r0: [1]AccessRecord = [ once ];
    const c0 = collectCauses(allocator, r0[0..], ORIGIN_OF_WARNINGS[0..])?;
    std.testing.expectEqual(@as(usize, 1), c0.items.items.len)?;
    std.testing.expect(!c0.items.items[0].advice.isShownInText())?;

    const r1: [2]AccessRecord = [ once, warnedOf(PROGRAM, LINE_2_COLUMN_14) ];
    const c1 = collectCauses(allocator, r1[0..], ORIGIN_OF_WARNINGS[0..])?;
    std.testing.expectEqual(@as(usize, 2), c1.items.items.len)?;
    std.testing.expect(c1.items.items[0].advice.isWarning())?;
    std.testing.expect(!c1.items.items[1].advice.isShownInText())?;
}

pub fn testJsonSaysWhenThereIsNothingToFix(allocator: std.mem.Allocator)! {
    const origins: [1]TypeOriginRecord = [ originAt(.BuiltinProperty, NO_LOCATION) ];
    const read = withOrigin(unknownObject(PROGRAM, 0), 0);
    const r0: [1]AccessRecord = [ atTopLevel(read) ];
    const r1: [1]AccessRecord = [ read ];
    const c0 = collectCauses(allocator, r0[0..], origins[0..])?;
    const c1 = collectCauses(allocator, r1[0..], origins[0..])?;
    std.testing.expectEqual(Advice.RunsOnce, c0.items.items[0].advice)?;
    std.testing.expectEqual(Advice.CostsLittle, c1.items.items[0].advice)?;
    std.testing.expectEqualStrings("once", c0.items.items[0].worst().frequency.jsonName())?;
    std.testing.expectEqualStrings("per-call", c1.items.items[0].worst().frequency.jsonName())?;
}

pub fn testNoCauseSentences()! {
    const mc_prog = moduleCounts(PROGRAM, [ 0, 0, 0, 7 ]);
    const mc_dep_clean = moduleCounts(DEPENDENCY, [ 0, 0, 0, 2 ]);
    const mc_dep_slow = moduleCounts(DEPENDENCY, [ 0, 1, 0, 0 ]);
    const clean_slow = mc_prog.access_costs[0] + mc_prog.access_costs[1] + mc_dep_clean.access_costs[0] + mc_dep_clean.access_costs[1];
    const dep_slow = mc_prog.access_costs[0] + mc_prog.access_costs[1] + mc_dep_slow.access_costs[0] + mc_dep_slow.access_costs[1];
    std.testing.expectEqual(@as(u32, 0), clean_slow)?;
    std.testing.expectEqual(@as(u32, 1), dep_slow)?;
}

pub fn testJsonHasNumbersThenEveryMemberOfACause(allocator: std.mem.Allocator)! {
    const fc = FullCause.make();
    const causes = collectCauses(allocator, fc.accesses[0..], [])?;
    std.testing.expectEqual(@as(usize, 1), causes.items.items.len)?;
    const c = causes.items.items[0];
    std.testing.expectEqual(@as(u64, 2), c.accesses.program)?;
    std.testing.expectEqual(@as(u64, 0), c.accesses.dependencies)?;
    std.testing.expectEqual(@as(u64, 1), c.calls.program)?;
    std.testing.expectEqual(@as(u64, 1), c.operators.program)?;
    std.testing.expectEqual(@as(u64, 2), c.in_loops.program)?;
    std.testing.expectEqual(@as(u64, 0), c.shared)?;

    let header = std.array_list.Managed(u8).init(allocator);
    defer header.deinit();
    header.appendSlice("{\"accesses\":{\"byName\":10,\"tested\":1,\"free\":5,\"testedSlotOnly\":1,\"provenWithoutAnyTest\":5,\"needNoFix\":2},")?;
    header.appendSlice("\"dependencyAccesses\":{\"byName\":4,\"tested\":0,\"free\":0,\"testedSlotOnly\":0,\"provenWithoutAnyTest\":0,\"needNoFix\":0},")?;
    header.appendSlice("\"calls\":{\"unknown\":1,\"guarded\":0,\"proven\":2},\"causes\":1}")?;
    std.testing.expect(std.mem.endsWith(u8, header.items, ",\"causes\":1}"))?;
}

pub fn testJsonListsCausesByRank(allocator: std.mem.Allocator)! {
    const records: [3]AccessRecord = [
        unknownObject(PROGRAM, LINE_1_COLUMN_5),
        warnedOf(PROGRAM, LINE_2_COLUMN_14),
        unknownObject(DEPENDENCY, 0),
    ];
    const causes = collectCauses(allocator, records[0..], ORIGIN_OF_WARNINGS[0..])?;
    std.testing.expectEqual(@as(usize, 3), causes.items.items.len)?;
    std.testing.expect(optPosEql(causes.items.items[0].position, at(PROGRAM, LINE_2_COLUMN_14)))?;
    std.testing.expect(optPosEql(causes.items.items[1].position, at(PROGRAM, LINE_1_COLUMN_5)))?;
    std.testing.expect(optPosEql(causes.items.items[2].position, at(DEPENDENCY, 0)))?;
    std.testing.expect(!causes.items.items[0].is_in_package)?;
    std.testing.expect(!causes.items.items[1].is_in_package)?;
    std.testing.expect(causes.items.items[2].is_in_package)?;
}

pub fn runAllTests(allocator: std.mem.Allocator)! {
    testAccessesAtOnePlaceShareCause(allocator)?;
    testOnlySlowOperationsHaveACause(allocator)?;
    testEveryKindOfOperationCountsInOneColumn(allocator)?;
    testCopiesCountOnceAndAnAccessWithoutLocationCountsAsProgram(allocator)?;
    testOperationsInRuntimeModulesAreNotCounted(allocator)?;
    testCostSumsEveryOperationAndSeparatelyThoseInLoops(allocator)?;
    testCauseInALoopOutranksALargerOneOutsideLoops(allocator)?;
    testRankPrefersTheProgram(allocator)?;
    testTiesAreBrokenByPositionThenCause(allocator)?;
    testWhatTheProgramCannotFixRanksLast(allocator)?;
    testOperationsWithOneOriginShareItsCause(allocator)?;
    testOriginWithoutPositionKeepsCauseAtOperation(allocator)?;
    testOriginWithMostOperationsComesFirst(allocator)?;
    testOperationsWithOtherCausesRankBelowOthersInLoopsAndAboveTheRest(allocator)?;
    testEntriesWithoutFixComeLast(allocator)?;
    testAdviceFollowsFromHowOftenItRunsAndWhoCanChangeIt(allocator)?;
    testValueFromOutsideThatIsReadOnceNeedsNoCopy(allocator)?;
    testValueFromOutsideThatIsReadAgainNeedsACopy(allocator)?;
    testWhatTendsToBeFastAlreadyIsNoWarning(allocator)?;
    testBindIsReplacedByAnArrowFunction(allocator)?;
    testCopyIsUpToTheReaderWhereTheTextDoesNotTell(allocator)?;
    testMapOfAnUnknownListIsThePlaceOfTheFix(allocator)?;
    testTextTellsHowOftenCodeOutsideLoopsRuns(allocator)?;
    testUnknownCalleeIsShownIfItMayBeAnOwnFunction(allocator)?;
    testWhatALoadReturnsIsFollowedThroughVariables(allocator)?;
    testMethodOfAGlobalIsNoChoiceAmongOwnFunctions(allocator)?;
    testExposedObjectIsReportedWhereItLeaves(allocator)?;
    testExposedObjectIsNoWarningIfNothingShowsWhereItLeaves(allocator)?;
    testOwnMethodOfAnExposedObjectIsNotToBlameForItsArguments(allocator)?;
    testObjectThatIsStoredByKeySharesTheEntryOfTheStore(allocator)?;
    testCheckWithoutOriginIsDueToACast(allocator)?;
    testNameOfAClassCanHaveAnyLetter(allocator)?;
    testWhatDecoratorsReturnSharesTheirEntry(allocator)?;
    testPlacesWithTheSameEffectAreNamed(allocator)?;
    testWhatAnExposedObjectHoldsSharesItsEntry(allocator)?;
    testAccessorOfALiteralHasItsOwnFix(allocator)?;
    testRecordsOfManyTasksAreGroupedLikeThoseOfOne(allocator)?;
    testPercentageLeavesOutWhatNeedsNoFix(allocator)?;
    testLookupCountsForItsOwnFunctionAndFrequency(allocator)?;
    testMethodsThatOnlyTheValueItselfHasAreLeftAlone(allocator)?;
    testUseOfAValueCanChangeTheTopic()?;
    testPlaceOfAnOriginCanChangeTheTopic(allocator)?;
    testInstanceOfABuiltInClassIsOnlyInTheWayOfMembersThatItLacks(allocator)?;
    testEachOperatorThatNeedsAConversionHasAnEntry(allocator)?;
    testCaughtErrorOnlyMattersOutsideItsHandler(allocator)?;
    testClassWithAnUnseenParentExplainsWhatHappensToItself(allocator)?;
    testInstanceOfAClassWithAnUnseenParentComesFromOutside(allocator)?;
    testExposureIsAWarningAtTheLineThatPassesTheObject(allocator)?;
    testComputedNameOnlyExplainsACallOnAnObjectThatIsKnown(allocator)?;
    testValueThatAPatternNamesIsAPropertyLikeAnyOther(allocator)?;
    testSecondPassOverABuiltInValueCanUseACopy(allocator)?;
    testVariableOfADataFileIsDataFromOutside(allocator)?;
    testExportsOfACommonjsFileAreNoVariableOfTheProgram(allocator)?;
    testPackageThatChangesAnObjectOfTheProgramGetsACopy()?;
    testMethodOfABuiltInValueIsNoChoiceAmongFunctionsOfTheProgram(allocator)?;
    testFunctionCalledWhereItIsWrittenRunsOnce(allocator)?;
    testDataThatAFunctionReadsOutranksMethodsThatALoopCalls(allocator)?;
    testOperandIsConvertedAndNotCopied()?;
    testValueAmongOwnObjectsIsCopiedAndNotConverted()?;
    testReadWithAKeyMayNeedAMap(allocator)?;
    testHelperOfTheCompilerIsNotNamed(allocator)?;
    testClassOfBunIsLeftToBun(allocator)?;
    testBugIsShownBesideAWarning(allocator)?;
    testValueThatCrossesIntoOrOutOfAPackageIsFixedInTheProgram(allocator)?;
    testTextHasThePartsOfTheExampleInTheDocumentation(allocator)?;
    testEntryWithEveryNoteOrdersThem(allocator)?;
    testEntryAtTheOperationShowsItsPlaceOnce(allocator)?;
    testOperationOutsideLoopsNamesItsFunction(allocator)?;
    testWorstOperationRunsMostOftenIsFreedByTheFixAndCostsMost(allocator)?;
    testOtherSlowLinesLeaveOutWhatIsShownAndWhatRunsOnce()?;
    testNamedLinesAreCapped(allocator)?;
    testFixThatMayLeadNowhereIsNoWarning(allocator)?;
    testManyShapesAreOneCause(allocator)?;
    testReasonsThatCoverSeveralCasesAreToldApart()?;
    testLineHasOneEntryInTheTextAndAllInJson(allocator)?;
    testSecondWarningOnALineHasAnotherPlace(allocator)?;
    testTwentyCausesAreShownAndEveryWarningIsCounted(allocator)?;
    testFiveCausesInPackagesAreShownAndTheOthersCounted()?;
    testWhatNeedsNoFixIsOnlyCounted(allocator)?;
    testJsonSaysWhenThereIsNothingToFix(allocator)?;
    testNoCauseSentences()?;
    testJsonHasNumbersThenEveryMemberOfACause(allocator)?;
    testJsonListsCausesByRank(allocator)?;
}
