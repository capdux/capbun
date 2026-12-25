// Source: bun-v1.5.0 src/aot/report/wording.rs | Eco: decouple

import levels from "./levels.cp";
import guards from "./guards.cp";
import used_features from "../engine/used_features.cp";

pub const AccessColumn = levels.AccessColumn;
pub const AccessCost = levels.AccessCost;
pub const KnowledgeLevel = levels.KnowledgeLevel;
pub const TypeTestFailure = guards.TypeTestFailure;
pub const UnseenCodeCause = used_features.UnseenCodeCause;

pub const DOCUMENTATION_URL: []const u8 = "https://bun.com/docs/compiler/explain#";

pub struct AllocationEscapeReason {
    bits: u32,

    static fn empty(): AllocationEscapeReason {
        return AllocationEscapeReason{ bits: 0 };
    }

    static fn returned(): AllocationEscapeReason {
        return AllocationEscapeReason{ bits: 1 << 0 };
    }

    static fn thrown(): AllocationEscapeReason {
        return AllocationEscapeReason{ bits: 1 << 1 };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: AllocationEscapeReason): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn bitor(other: AllocationEscapeReason): AllocationEscapeReason {
        return AllocationEscapeReason{ bits: _.bits | other.bits };
    }
}

pub struct EscapeReasonEntry {
    reason: AllocationEscapeReason,
    sentence: []const u8,
}

pub const ESCAPE_REASONS: [2]EscapeReasonEntry = [
    EscapeReasonEntry{
        reason: AllocationEscapeReason{ bits: 1 << 0 },
        sentence: "it is returned",
    },
    EscapeReasonEntry{
        reason: AllocationEscapeReason{ bits: 1 << 1 },
        sentence: "it is thrown",
    },
];

pub enum AllocationHeapCause: u8 {
    None = 0,
    NotTracked = 1,
    Escapes = 2,
    LiveAcrossSuspension = 3,
    RetainedAcrossIterations = 4,
}

pub enum CodeForm: u8 {
    Open = 0,
    Closed = 1,
    Generic = 2,
}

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

pub enum UnprovenCause: u8 {
    Unknown = 0,
    UnknownObject = 1,
    UnknownCallee = 2,
    Untracked = 3,
}

pub enum TypeOriginReason: u8 {
    Unknown = 0,
    Untracked = 1,
    BuiltinResult = 2,
    CallResult = 3,
    PropertyRead = 4,
    OutsideCaller = 5,
    ExposedObject = 6,
    ExposedVariable = 7,
    CaughtException = 8,
    OtherValue = 9,
    ArrayArgument = 10,
    OtherBuiltin = 11,
    OtherFunction = 12,
    ManyShapes = 13,
    ManyFunctions = 14,
    ChangedShape = 15,
    MissingField = 16,
    CheckedElement = 17,
    CheckedResult = 18,
    CheckedKeys = 19,
    StaticField = 20,
    BuiltinProperty = 21,
    ComputedName = 22,
}

/// What an entry is about. Each has a message, a fix and a section in the documentation.
pub union(enum) Topic {
    Cause: UnprovenCause,
    Origin: TypeOriginReason,
    /// `super()` reads the `__proto__` of a class.
    Inheritance: void,
    DynamicImport: void,
    BoundFunction: void,
    DataFile: void,
    CommonJsExports: void,
    Decorator: void,
}

pub struct NamedFrame {
    before: []const u8,
    after: []const u8,
}

pub struct Wording {
    /// What stands in front of a name and behind it.
    named: NamedFrame?,
    unnamed: []const u8,
    fix: []const u8,

    fn message(allocator: std.mem.Allocator, name: []const u8): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        let wrote_named = false;
        if (frame := _.named) {
            if (name.len > 0) {
                out.appendSlice(frame.before)?;
                out.appendSlice(name)?;
                out.appendSlice(frame.after)?;
                wrote_named = true;
            }
        }
        if (!wrote_named) {
            out.appendSlice(_.unnamed)?;
        }
        return move out;
    }
}

/// Without that, the cause of the operation says everything that is known.
pub fn saysMoreThanCause(reason: TypeOriginReason): bool {
    return switch (reason) {
        .Unknown, .Untracked => false,
        else => true,
    };
}

pub fn topicCode(topic: Topic): []const u8 {
    return switch (topic) {
        .Cause => |cause| causeCode(cause),
        .Origin => |reason| originCode(reason),
        .Inheritance => "inheritance",
        .DynamicImport => "dynamic-import",
        .BoundFunction => "bound-function",
        .DataFile => "data-file",
        .CommonJsExports => "commonjs-exports",
        .Decorator => "decorator",
    };
}

pub fn topicWording(topic: Topic): Wording {
    return switch (topic) {
        .Cause => |cause| causeWording(cause),
        .Origin => |reason| originWording(reason),
        .Inheritance => Wording{
            named: null,
            unnamed: "The compiler can't tell which fields this inherits",
            fix: "Hold an object of the parent class in a field instead of extending it. For an error class, leave it",
        },
        .DynamicImport => Wording{
            named: null,
            unnamed: "The compiler can't tell what this module exports, because it's loaded at run time",
            fix: "If you know the path, use a static import",
        },
        .BoundFunction => Wording{
            named: null,
            unnamed: "The compiler can't follow a function or an object through bind()",
            fix: "If this binds a function, write an arrow function, like value => object.method(value)",
        },
        .DataFile => Wording{
            named: null,
            unnamed: "The compiler can't tell what this file holds",
            fix: originWording(.BuiltinResult).fix,
        },
        .CommonJsExports => Wording{
            named: null,
            unnamed: "Code that the compiler can't see can change what this CommonJS file exports",
            fix: "Make it an ES module, with export in place of module.exports",
        },
        .Decorator => Wording{
            named: null,
            unnamed: "A decorator can replace or change this class, so the compiler can't rely on its members",
            fix: "Move the fields and methods that this code uses to a class without decorators",
        },
    };
}

fn causeWording(cause: UnprovenCause): Wording {
    return switch (cause) {
        .Unknown => Wording{
            named: null,
            unnamed: "The compiler took a slow path here and recorded no reason",
            fix: "This is a bug in Bun. Report it at https://github.com/oven-sh/bun/issues",
        },
        .UnknownObject => Wording{
            named: null,
            unnamed: "The compiler can't tell what kind of object this is",
            fix: "Follow the object back to where it comes from. Copy data from outside with { id: Number(value.id) }, fill arrays with push(), and don't mix instances of a class with literals",
        },
        .UnknownCallee => Wording{
            named: null,
            unnamed: "The compiler can't tell which function gets called",
            fix: "If it's one of yours, call it by its name, with a static import if it's in another file",
        },
        .Untracked => Wording{
            named: null,
            unnamed: "The compiler can't tell the type of a value that's used here",
            fix: "Check its type first, like typeof value === \"number\", or convert it once, where you get it. For a Date, use getTime()",
        },
    };
}

fn originWording(reason: TypeOriginReason): Wording {
    return switch (reason) {
        .Unknown, .Untracked => causeWording(.Untracked),
        .BuiltinResult, .CallResult => Wording{
            named: NamedFrame{ before: "The compiler can't tell what ", after: " returns" },
            unnamed: "The compiler can't tell what kind of value this is",
            fix: "Copy what you need into an object of your own, like { id: Number(value.id) } or an instance of your class. For a list, push a copy of each item into a new array",
        },
        .PropertyRead => Wording{
            named: NamedFrame{ before: "The compiler can't tell what ", after: " holds" },
            unnamed: "The compiler can't tell what kind of value is read here",
            fix: "If it doesn't change, read it once and convert it there, like Number(value) or String(value). For a list, push each converted item into a new array",
        },
        .OutsideCaller => Wording{
            named: NamedFrame{ before: "Code that the compiler can't see calls ", after: ", so its arguments can be anything" },
            unnamed: "Code that the compiler can't see calls this function, so its arguments can be anything",
            fix: "Read what you need from the arguments once, at the start of the function, and convert it, like Number(value). If bind() gets the function, write an arrow function there",
        },
        .ExposedObject => Wording{
            named: NamedFrame{ before: "Code that the compiler can't see can change the fields of ", after: " objects" },
            unnamed: "Code that the compiler can't see can change the fields of these objects",
            fix: "Pass on only the values that are needed, like { id: user.id }, not the object or a spread of it. Don't cast parsed data to this type. If eval() is what sees it, read the fields before the loop",
        },
        .ExposedVariable => Wording{
            named: NamedFrame{ before: "Code that the compiler can't see, like eval(), can assign anything to ", after: "" },
            unnamed: "Code that the compiler can't see, like eval(), can assign anything to this variable",
            fix: "Make it a const",
        },
        .CaughtException => Wording{
            named: null,
            unnamed: "A caught error can be anything",
            fix: "Keep it apart from your own objects, in a variable or a list of its own",
        },
        .OtherValue => Wording{
            named: NamedFrame{ before: "Objects get mixed with values that aren't objects in ", after: "" },
            unnamed: "Objects get mixed with values that aren't objects",
            fix: "Use null for an empty value, and keep other values in a variable or a field of their own. Copy parsed data into an object of your own first",
        },
        .ArrayArgument => Wording{
            named: NamedFrame{ before: "", after: " may not be a number, so new Array() may store it as an element" },
            unnamed: "This may not be a number, so new Array() may store it as an element",
            fix: "Convert it, like new Array(Number(length))",
        },
        .OtherBuiltin => Wording{
            named: null,
            unnamed: "A built-in value, like an array or a Map, isn't laid out like your own objects",
            fix: "Keep it in a variable or a field of its own. Don't mix it with your own objects or add fields to it",
        },
        .OtherFunction => Wording{
            named: NamedFrame{ before: "The function ", after: " gets mixed with objects" },
            unnamed: "This function gets mixed with objects",
            fix: "Keep it apart from your objects, in a variable or a field of its own",
        },
        .ManyShapes => Wording{
            named: NamedFrame{ before: "Too many kinds of objects come together in ", after: "" },
            unnamed: "Too many kinds of objects come together here",
            fix: "Give them one class, or keep them apart",
        },
        .ManyFunctions => Wording{
            named: null,
            unnamed: "More than one function can be called here",
            fix: "Call each function by its name, for example in a switch",
        },
        .ChangedShape => Wording{
            named: NamedFrame{ before: "This can add, delete or redefine properties of ", after: " objects" },
            unnamed: "This can add, delete or redefine properties",
            fix: "Declare every property up front and assign them one by one. To clear one, assign undefined",
        },
        .MissingField => Wording{
            named: null,
            unnamed: "The object may not have this field yet",
            fix: "Set the field on every path of the constructor, or in every object literal",
        },
        .CheckedElement => Wording{
            named: null,
            unnamed: "The compiler can't prove that this element exists",
            fix: "Fill the array with push(), and loop over it with for...of or from 0 to its length",
        },
        .CheckedResult => Wording{
            named: NamedFrame{ before: "In rare cases, ", after: " can return anything" },
            unnamed: "In rare cases, this call can return anything",
            fix: "Write it out with a loop, an index or plain assignments",
        },
        .CheckedKeys => Wording{
            named: null,
            unnamed: "The object may have more properties than its type says",
            fix: "Name the properties one by one, like { x: point.x, y: point.y }",
        },
        .StaticField => Wording{
            named: null,
            unnamed: "A static field is added to its class when the class is created",
            fix: "Declare the class once, at the top level of a file",
        },
        .ComputedName => Wording{
            named: null,
            unnamed: "The name of this property is only known at run time",
            fix: "Use a Map, or an array if the keys are small integers",
        },
        .BuiltinProperty => Wording{
            named: null,
            unnamed: "This is a built-in value, so the compiler can't speed up access to its properties",
            fix: "If the result is the same on each iteration, read it before the loop. Otherwise leave it",
        },
    };
}

pub const FIX_WHERE_OBJECTS_ARE_PASSED_ON: []const u8 = "Pass on only the values that are needed, like { id: user.id }, not the object or a spread of it";
pub const FIX_WHERE_EVAL_SEES_OBJECTS: []const u8 = "eval() sees this variable. Read the fields before the loop";
pub const FIX_FOR_MAP_OF_UNKNOWN_LIST: []const u8 = "Fill a new array with push() in place of this map(), so that the compiler knows it's an array";

pub const WORDING_OF_SHARED_TYPE: Wording = Wording{
    named: NamedFrame{
        before: "Data from outside gets the type ",
        after: ", so the compiler can't trust the fields of your own objects",
    },
    unnamed: "Data from outside gets the type of your own objects, so the compiler can't trust their fields",
    fix: "Type it as any or unknown, and copy what you need into an object of your own, like { id: Number(value.id) } or an instance of your class",
};

pub const WORDING_OF_ACCESSOR_IN_LITERAL: Wording = Wording{
    named: null,
    unnamed: "A getter or a setter in an object literal has no fixed place in the object",
    fix: "Use a class, or a plain property",
};

/// An operator needs the type of its operand, not an object of a known kind.
pub fn fixForOperand(topic: Topic): ([]const u8)? {
    const matches_operand = switch (topic) {
        .DataFile => true,
        .Origin => |reason| switch (reason) {
            .BuiltinResult, .CallResult, .PropertyRead => true,
            else => false,
        },
        else => false,
    };
    if (matches_operand) {
        return "Convert the value once, where you get it, like Number(value) or String(value). For a list, push each converted item into a new array";
    }
    return null;
}

/// The fix gains little, doesn't always apply, or makes the code worse to read.
pub fn isOptional(topic: Topic): bool {
    return switch (topic) {
        .Inheritance, .DynamicImport => true,
        .Origin => |reason| switch (reason) {
            .BuiltinProperty,
            .CheckedElement,
            .CheckedKeys,
            .CheckedResult,
            .ManyFunctions,
            .StaticField,
            => true,
            else => false,
        },
        else => false,
    };
}

/// The fix has to read the value too.
pub fn comesFromOutside(topic: Topic): bool {
    return switch (topic) {
        .DataFile => true,
        .Cause => |cause| cause == .UnknownObject,
        .Origin => |reason| switch (reason) {
            .BuiltinResult, .CallResult, .OutsideCaller, .PropertyRead => true,
            else => false,
        },
        else => false,
    };
}

pub fn entryPointSentence(reason: TypeOriginReason): []const u8 {
    return switch (reason) {
        .ArrayArgument => "It's passed to new Array() here",
        else => "It ends up among objects here",
    };
}

pub fn operationSubject(kind: AccessKind): []const u8 {
    return switch (kind) {
        .Unknown => "This operation",
        .Read => "This read",
        .Store, .Define => "This write",
        .Has => "This 'in' check",
        .Delete => "This delete",
        .Call, .Construct => "This call",
        .Truthiness => "This condition",
        .Equality, .Comparison => "This comparison",
        .Arithmetic => "This operator",
        .Conversion => "This conversion",
        .TypeOf => "This typeof",
        .InstanceOf => "This instanceof",
        .Iteration => "This loop",
        .Spread => "This spread",
    };
}

pub fn extraWork(kind: AccessKind, cost: AccessCost): []const u8 {
    switch (cost) {
        .Free, .TestsSlot, .TestsReceiver => return "needs an extra check",
        .ByName => {},
    }
    return switch (kind) {
        .Read, .Store, .Define, .Has, .Delete => "does a slow lookup",
        .Call, .Construct => "has to find out which function to run",
        .Iteration, .Spread => "has to find out how to iterate",
        .Unknown,
        .Truthiness,
        .Equality,
        .Arithmetic,
        .Comparison,
        .Conversion,
        .TypeOf,
        .InstanceOf,
        => "has to find out which types it got",
    };
}

pub fn originCode(reason: TypeOriginReason): []const u8 {
    return switch (reason) {
        .Unknown => "",
        .Untracked => "untracked-value",
        .BuiltinResult => "builtin-result",
        .CallResult => "call-result",
        .PropertyRead => "property-read",
        .OutsideCaller => "outside-caller",
        .ExposedObject => "exposed-object",
        .ExposedVariable => "exposed-variable",
        .CaughtException => "caught-exception",
        .OtherValue => "other-value",
        .ArrayArgument => "array-argument",
        .OtherBuiltin => "other-builtin",
        .OtherFunction => "other-function",
        .ManyShapes => "many-shapes",
        .ManyFunctions => "many-functions",
        .ChangedShape => "changed-shape",
        .MissingField => "missing-field",
        .CheckedElement => "checked-element",
        .CheckedResult => "checked-result",
        .CheckedKeys => "checked-keys",
        .StaticField => "static-field",
        .BuiltinProperty => "builtin-property",
        .ComputedName => "computed-name",
    };
}

pub fn heapCauseSentence(cause: AllocationHeapCause): ([]const u8)? {
    return switch (cause) {
        .None => null,
        .NotTracked => "escape analysis doesn't track it",
        .Escapes => "it can outlive the call that creates it",
        .LiveAcrossSuspension => "it is live across an await or a yield",
        .RetainedAcrossIterations => "an object that outlives one loop iteration references it",
    };
}

pub fn unseenCodeSentence(cause: UnseenCodeCause): []const u8 {
    return switch (cause) {
        .ProgramNotCompiled => "the program wasn't built with --aot",
        .ReportMissing => "the compiler didn't report which APIs are used",
        .FlowResultDisabled => "a developer option turned the analysis off",
        .EvaluatesText => "the program calls eval() or new Function()",
        .ImportsUncompiledCode => "the program imports a module that isn't in the executable",
        .LoadsModuleByName, .LoadsCodeByName => "the program calls import() or require() with a dynamic path",
        .RunsUnseenCode => "the program can run code that isn't in the executable",
        .RunsMachineCode => "the program loads a native addon or a shared library",
        .OptionAdmitsCode => "a build option lets the executable load code at run time",
    };
}

pub fn levelLabel(level: KnowledgeLevel): []const u8 {
    return switch (level) {
        .Proven => "proven",
        .Expected => "guarded",
        .Unknown => "unknown",
    };
}

pub fn columnKey(column: AccessColumn): []const u8 {
    return switch (column) {
        .Free => "free",
        .Tested => "tested",
        .ByName => "byName",
    };
}

pub fn formLabel(form: CodeForm): []const u8 {
    return switch (form) {
        .Open => "open",
        .Closed => "closed",
        .Generic => "generic",
    };
}

pub fn causeCode(cause: UnprovenCause): []const u8 {
    return switch (cause) {
        .Unknown => "unknown",
        .UnknownObject => "unknown-object",
        .UnknownCallee => "unknown-callee",
        .Untracked => "lost-track",
    };
}

pub fn failureCode(failure: TypeTestFailure): []const u8 {
    return switch (failure) {
        .TakesGenericPath => "rejoins",
        .Throws => "throws",
        .ExitsToSlowVersion => "leaves",
    };
}

pub fn trimBlockerCode(cause: UnseenCodeCause): []const u8 {
    return switch (cause) {
        .ProgramNotCompiled => "no-aot",
        .ReportMissing => "no-report",
        .FlowResultDisabled => "analysis-disabled",
        .EvaluatesText => "eval",
        .ImportsUncompiledCode => "external-import",
        .LoadsModuleByName, .LoadsCodeByName => "dynamic-import",
        .RunsUnseenCode => "runtime-code",
        .RunsMachineCode => "native-code",
        .OptionAdmitsCode => "build-option",
    };
}
