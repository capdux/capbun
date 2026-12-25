// Source: bun-v1.5.0 src/aot/diagnostics/int32_flows.rs | Eco: standalone

import engine_records from "../engine/records.cp";

pub const SourceLocation = engine_records.SourceLocation;

const INT32_RANGE: []const u8 = "an int32 is a whole number from -2147483648 to 2147483647";
const ANY_NUMBER: []const u8 =
    "it is a 'number', which can have a fraction, be out of range, or be NaN or -0";
const ADVICE: []const u8 = " Write '| 0' to make it one.";
const NO_NUMBER: []const u8 = "it is not a number";
const ADVICE_AT_SPREAD: []const u8 =
    " If it is a spread argument, pass its elements as separate arguments.";

pub enum Int32ProofFailure: u32 {
    Unknown = 0,
    OutOfRange = 1,
    AnyNumber = 2,
    Untyped = 3,
    NotANumber = 4,
    NegativeZero = 5,
    Fraction = 6,
    Product = 7,
    Quotient = 8,
    NegatedZero = 9,
    Remainder = 10,
    Power = 11,
    WorkLimit = 12,

    static fn fromWire(word: u32): Int32ProofFailure? {
        return switch (word) {
            0 => .Unknown,
            1 => .OutOfRange,
            2 => .AnyNumber,
            3 => .Untyped,
            4 => .NotANumber,
            5 => .NegativeZero,
            6 => .Fraction,
            7 => .Product,
            8 => .Quotient,
            9 => .NegatedZero,
            10 => .Remainder,
            11 => .Power,
            12 => .WorkLimit,
            else => null,
        };
    }

    fn toWire(): u32 { return @intFromEnum(_); }
}

pub const ALL_PROOF_FAILURES: [13]Int32ProofFailure = [
    .Unknown, .OutOfRange, .AnyNumber, .Untyped, .NotANumber, .NegativeZero,
    .Fraction, .Product, .Quotient, .NegatedZero, .Remainder, .Power, .WorkLimit,
];

pub enum UserDiagnosticKind: u16 {
    UnprovenInt32 = 0,
    ConstantNotInt32 = 1,
    UnprovenDependencyInt32 = 2,
    InvalidRegExpLiteral = 3,
    RegExpPatternNotConstant = 4,
    NonConstantImportPath = 5,
    NonConstantModuleName = 6,
    RequirePassedToUnseenCode = 7,
}

pub struct UserDiagnosticRecord {
    kind: UserDiagnosticKind,
    function: u32,
    block: u32,
    value: u32,
    layout: u32,
    count: u32,
    location: SourceLocation,
    message_offset: u32,
    message_length: u32,
    origin: SourceLocation,
    minimum: f64,
    maximum: f64,
}

pub struct ExpressionFlow {
    start: u32,
    text: std.array_list.Managed(u8),
    advice: std.array_list.Managed(u8),
    is_any: bool,

    ~init() {
        _.text.deinit();
        _.advice.deinit();
    }
}

pub union(enum) Int32FlowValue {
    Expression: ExpressionFlow,
    PatternTarget: std.array_list.Managed(u8),
    SpreadArgument: void,
}

pub struct Int32Flow {
    file: u32,
    position: u32,
    subject: std.array_list.Managed(u8),
    value: Int32FlowValue,

    ~init() {
        _.subject.deinit();
        switch (_.value) {
            .Expression => |*expr| expr.~init(),
            .PatternTarget => |*target| target.deinit(),
            .SpreadArgument => {},
        }
    }
}

pub struct WrittenInt32Message {
    message: std.array_list.Managed(u8),
    shown_offset: u32?,

    ~init() { _.message.deinit(); }
}

struct Bounds {
    minimum: i64,
    maximum: i64,
}

fn boundsOf(record: UserDiagnosticRecord): Bounds {
    return Bounds{
        minimum: @as(i64, @intFromFloat(record.minimum)),
        maximum: @as(i64, @intFromFloat(record.maximum)),
    };
}

fn isConstant(record: UserDiagnosticRecord, failure: Int32ProofFailure): bool {
    const b = boundsOf(record);
    return record.kind == .ConstantNotInt32
        || (failure == .OutOfRange && b.minimum == b.maximum);
}

fn describeConstant(failure: Int32ProofFailure): []const u8 {
    return switch (failure) {
        .NotANumber => "it is NaN",
        .NegativeZero => "it is -0",
        .Fraction => "it has a fraction",
        else => INT32_RANGE,
    };
}

fn appendFailureDescription(
    out: *std.array_list.Managed(u8),
    record: UserDiagnosticRecord,
    failure: Int32ProofFailure,
)! {
    switch (failure) {
        .OutOfRange => {
            const b = boundsOf(record);
            let buf: [96]u8 = undefined;
            const s = std.fmt.bufPrint(&buf, "it can be anything from {d} to {d}", .{ b.minimum, b.maximum }) catch "";
            out.appendSlice(s)?;
        },
        .Product => out.appendSlice("a product can be too large to be exact, and it can be -0")?,
        .Quotient => out.appendSlice("a division can produce a fraction")?,
        .NegatedZero => out.appendSlice("the negative of 0 is -0, which is not an int32")?,
        .Remainder => out.appendSlice("a remainder can be -0 or NaN")?,
        .Power => out.appendSlice("a power can be out of range or have a fraction")?,
        .Unknown => out.appendSlice(NO_NUMBER)?,
        else => out.appendSlice(ANY_NUMBER)?,
    }
}

fn adviceFor(failure: Int32ProofFailure): []const u8 {
    return if (failure == .Unknown) ADVICE_AT_SPREAD else ADVICE;
}

fn failureOf(record: UserDiagnosticRecord): Int32ProofFailure {
    return Int32ProofFailure.fromWire(record.count) ?? .AnyNumber;
}

fn isUntyped(failure: Int32ProofFailure): bool {
    return failure == .AnyNumber || failure == .Untyped;
}

fn writeMessageWithoutFlow(
    allocator: std.mem.Allocator,
    record: UserDiagnosticRecord,
): std.array_list.Managed(u8)! {
    const failure = failureOf(record);
    let out = std.array_list.Managed(u8).init(allocator);
    if (isConstant(record, failure)) {
        out.appendSlice("The value is declared 'int32', but it is not an int32: ")?;
        out.appendSlice(describeConstant(failure))?;
        out.append('.')?;
    } else {
        out.appendSlice("The value is declared 'int32', but it might not be an int32: ")?;
        appendFailureDescription(*out, record, failure)?;
        out.append('.')?;
        out.appendSlice(adviceFor(failure))?;
    }
    return move out;
}

fn writeMessage(
    allocator: std.mem.Allocator,
    record: UserDiagnosticRecord,
    flow: Int32Flow,
): std.array_list.Managed(u8)! {
    const failure = failureOf(record);
    let message = std.array_list.Managed(u8).init(allocator);
    message.appendSlice(flow.subject.items)?;
    message.appendSlice(" is declared 'int32', but ")?;
    switch (flow.value) {
        .Expression => |expr| {
            if (isConstant(record, failure)) {
                message.append('\'')?;
                message.appendSlice(expr.text.items)?;
                message.appendSlice("' is not an int32: ")?;
                message.appendSlice(describeConstant(failure))?;
                message.append('.')?;
            } else {
                message.append('\'')?;
                message.appendSlice(expr.text.items)?;
                message.appendSlice("' might not be an int32: ")?;
                if (expr.is_any && isUntyped(failure)) {
                    message.appendSlice("its type is 'any'")?;
                } else {
                    appendFailureDescription(*message, record, failure)?;
                }
                message.appendSlice(". Write '")?;
                message.appendSlice(expr.advice.items)?;
                message.appendSlice("'.")?;
            }
        },
        .PatternTarget => |target| {
            message.appendSlice("the value assigned to '")?;
            message.appendSlice(target.items)?;
            message.appendSlice("' might not be an int32: a value assigned by destructuring, or by a 'for...of' or 'for...in' loop, cannot be checked. Assign it to a 'number' variable first, then convert that with '| 0'.")?;
        },
        .SpreadArgument => {
            message.appendSlice("the value passed by this spread might not be an int32: the elements of a spread argument cannot be checked. Pass it as a separate argument.")?;
        },
    }
    return move message;
}

pub fn writeInt32Message(
    allocator: std.mem.Allocator,
    record: UserDiagnosticRecord,
    flow: Int32Flow?,
): WrittenInt32Message?! {
    const is_int32_error = record.kind == .UnprovenInt32 || record.kind == .ConstantNotInt32;
    if (!is_int32_error) return null;
    let shown: u32? = null;
    if (f := flow) {
        switch (f.value) {
            .Expression => |expr| shown = expr.start,
            .PatternTarget, .SpreadArgument => {},
        }
        const msg = writeMessage(allocator, record, f)?;
        return WrittenInt32Message{ message: move msg, shown_offset: shown };
    }
    const msg = writeMessageWithoutFlow(allocator, record)?;
    return WrittenInt32Message{ message: move msg, shown_offset: null };
}

pub fn makeTestRecord(kind: UserDiagnosticKind, failure: Int32ProofFailure): UserDiagnosticRecord {
    return UserDiagnosticRecord{
        kind: kind,
        function: engine_records.ABSENT_WORD,
        block: engine_records.ABSENT_WORD,
        value: engine_records.ABSENT_WORD,
        layout: engine_records.ABSENT_WORD,
        count: failure.toWire(),
        location: SourceLocation{ module: 0, position: 4 },
        message_offset: 0,
        message_length: 0,
        origin: SourceLocation{ module: engine_records.ABSENT_WORD, position: 0 },
        minimum: -4294967296.0,
        maximum: 4294967294.0,
    };
}
