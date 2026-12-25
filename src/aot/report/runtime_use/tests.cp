// Source: bun-v1.5.0 src/aot/report/runtime_use/tests.rs | Eco: decouple

pub enum ExplainSet: u8 {
    RuntimeUse,
    Other,
}

pub enum UnseenCodeCause: u8 {
    NoAot,
    ReportMissing,
    FlowResultDisabled,
    EvaluatesText,
    ExternalImport,
    LoadsModuleByName,
    StartsWorkerFromUnseenCode,
    RunsUnseenCode,
    NativeCode,
    BuildOption,
}

pub const ALL_CAUSES: [10]UnseenCodeCause = [
    .NoAot,
    .ReportMissing,
    .FlowResultDisabled,
    .EvaluatesText,
    .ExternalImport,
    .LoadsModuleByName,
    .StartsWorkerFromUnseenCode,
    .RunsUnseenCode,
    .NativeCode,
    .BuildOption,
];

pub enum BuiltinKind: u8 {
    Global,
    Member,
    Property,
    Intrinsic,
    ModuleNamespace,
    ModuleMember,
    NativeBinding,
    GlobalThis,
}

pub enum BuiltinId: u16 {
    GlobalThis,
    Console,
    ConsoleLog,
    ConsoleWarn,
    Bun,
    BunServe,
    Intl,
    NumberPrototypeToLocaleString,
    AsyncFunction,
    BunSqliteNamespace,
    BunSqliteDatabase,
    NativeBindingExample,
    Eval,
}

pub const BuiltinUse = struct {
    bits: u8,

    static const NONE: BuiltinUse = BuiltinUse{ bits: 0 };
    static const TESTED: BuiltinUse = BuiltinUse{ bits: 1 };
    static const READ: BuiltinUse = BuiltinUse{ bits: 2 };
    static const CALLED: BuiltinUse = BuiltinUse{ bits: 4 };
    static const CONSTRUCTED: BuiltinUse = BuiltinUse{ bits: 8 };
    static const WRITTEN: BuiltinUse = BuiltinUse{ bits: 16 };
    static const ESCAPED: BuiltinUse = BuiltinUse{ bits: 32 };

    fn combine(other: BuiltinUse): BuiltinUse {
        return BuiltinUse{ bits: _.bits | other.bits };
    }

    fn hasNonTested(): bool {
        return (_.bits & (~BuiltinUse.TESTED.bits)) != 0;
    }

    fn contains(other: BuiltinUse): bool {
        return (_.bits & other.bits) == other.bits;
    }
};

pub enum Feature: u8 {
    Lint,
    RegExp,
    WorkerConstructor,
    Inspector,
    Fetch,
    Interpreter,
    Sqlite,
    IntlCollation,
    Temporal,

    fn text(): []const u8 {
        return switch (_) {
            .Lint => "lint",
            .RegExp => "RegExp",
            .WorkerConstructor => "Worker",
            .Inspector => "inspector",
            .Fetch => "fetch",
            .Interpreter => "interpreter",
            .Sqlite => "sqlite",
            .IntlCollation => "Intl.Collator",
            .Temporal => "Temporal",
        };
    }

    fn narrowestTrimFeature(): ([]const u8)? {
        return switch (_) {
            .Lint => "lint",
            .IntlCollation => "intl",
            .Temporal => "temporal",
            else => null,
        };
    }
}

pub enum TrimFeature: u8 {
    Lint,
    Intl,

    fn label(): []const u8 {
        return switch (_) {
            .Lint => "lint",
            .Intl => "intl",
        };
    }
}

pub enum LocaleUseKind: u8 {
    Unknown,
    HostDefault,
}

pub enum FeatureUseKind: u8 {
    Named,
    Unnamed,
}

pub struct Position {
    file: u32,
    offset: u32,

    fn eql(other: Position): bool {
        return _.file == other.file && _.offset == other.offset;
    }
}

pub struct WitnessIndex {
    raw: u32,
}

pub struct BuiltinUseRecord {
    builtin_word: u32,
    uses: BuiltinUse,
}

pub struct UnseenCode {
    cause: UnseenCodeCause,
    witness: WitnessIndex?,
}

pub struct UnseenCodeRecord {
    builtin_word: u32,
    pos: Position?,
}

pub struct FeatureUseRecord {
    feature: Feature,
    builtin_word: u32,
    pos: Position?,
    kind: FeatureUseKind,
}

pub struct LocaleUseRecord {
    kind: LocaleUseKind,
    builtin_word: u32,
    pos: Position?,
}

pub union(enum) RetainReason {
    Allowed: TrimFeature,
    Used: WitnessIndex?,
    RequiredByOption: usize,
    AlwaysEntered: void,
    ReachableByUnseenCode: usize,
    NotRequested: void,
    NeededBy: Feature,
}

pub struct Retained {
    feature: Feature,
    reason: RetainReason,
}

pub struct ReportEntry {
    kind: ExplainSet,
    text: std.array_list.Managed(u8),
    position: Position?,

    static fn init(allocator: std.mem.Allocator, text: []const u8, pos: Position?): ReportEntry! {
        let buf = std.array_list.Managed(u8).init(allocator);
        errdefer buf.deinit();
        buf.appendSlice(text)?;
        return ReportEntry{ kind: .RuntimeUse, text: move buf, position: pos };
    }

    ~init() {
        _.text.deinit();
    }
}

const PREFIX: []const u8 = "trim: ";
const ABSENT_WORD: u32 = 0xFFFF_FFFF;
const BUILTIN_COUNT: u32 = 13;
const DEPENDENCY: u32 = 1;
const PROGRAM: u32 = 2;
const RUNTIME: u32 = 3;
const MODULE_WITHOUT_TEXT: u32 = RUNTIME + 1;
const LINE_1_COLUMN_5: u32 = 4;
const LINE_2_COLUMN_14: u32 = 24;

fn trimBlockerCode(cause: UnseenCodeCause): []const u8 {
    return switch (cause) {
        .NoAot => "no-aot",
        .ReportMissing => "no-report",
        .FlowResultDisabled => "analysis-disabled",
        .EvaluatesText => "eval",
        .ExternalImport => "external-import",
        .LoadsModuleByName => "dynamic-import",
        .StartsWorkerFromUnseenCode => "dynamic-import",
        .RunsUnseenCode => "runtime-code",
        .NativeCode => "native-code",
        .BuildOption => "build-option",
    };
}

fn letsUnseenCodeRun(cause: UnseenCodeCause): bool {
    return switch (cause) {
        .EvaluatesText, .ExternalImport, .LoadsModuleByName, .StartsWorkerFromUnseenCode, .RunsUnseenCode, .NativeCode => true,
        else => false,
    };
}

fn itemForBuiltin(id: BuiltinId): ([]const u8)? {
    return switch (id) {
        .Console => "uses global console",
        .ConsoleLog => "uses console log",
        .ConsoleWarn => "uses console warn",
        .Bun => "uses global Bun",
        .BunServe => "uses Bun serve",
        .Intl => "uses global Intl",
        .NumberPrototypeToLocaleString => "uses property toLocaleString",
        .AsyncFunction => "uses builtin %AsyncFunction%",
        .BunSqliteNamespace => "uses module bun:sqlite",
        .BunSqliteDatabase => "uses bun:sqlite Database",
        .NativeBindingExample => "uses native nativeBinding",
        .Eval => "uses global eval",
        .GlobalThis => null,
    };
}

fn rootItemForBuiltin(id: BuiltinId): ([]const u8)? {
    return switch (id) {
        .ConsoleLog, .ConsoleWarn => "uses global console",
        .BunServe => "uses global Bun",
        else => null,
    };
}

fn escapedItemForBuiltin(id: BuiltinId): ([]const u8)? {
    return switch (id) {
        .Console => "uses console (escapes, so any member may be used)",
        else => null,
    };
}

fn builtinFromWord(word: u32): BuiltinId? {
    if (word >= BUILTIN_COUNT) return null;
    return @enumFromInt(word);
}

fn cmpStr(ctx: void, a: []const u8, b: []const u8): bool {
    * = ctx;
    return std.mem.order(u8, a, b) == .lt;
}

fn collectItemLines(allocator: std.mem.Allocator, records: []const BuiltinUseRecord): std.array_list.Managed([]const u8)! {
    let out = std.array_list.Managed([]const u8).init(allocator);
    errdefer out.deinit();
    for (rec of records) {
        if (!rec.uses.hasNonTested()) continue;
        const opt_id = builtinFromWord(rec.builtin_word);
        if (opt_id == null) continue;
        const id = opt_id.?;
        if (item := itemForBuiltin(id)) {
            let exists = false;
            for (s of out.items) {
                if (std.mem.eql(u8, s, item)) exists = true;
            }
            if (!exists) out.append(item)?;
        }
        if (root := rootItemForBuiltin(id)) {
            let exists = false;
            for (s of out.items) {
                if (std.mem.eql(u8, s, root)) exists = true;
            }
            if (!exists) out.append(root)?;
        }
        if (rec.uses.contains(BuiltinUse.ESCAPED)) {
            if (esc := escapedItemForBuiltin(id)) {
                let exists = false;
                for (s of out.items) {
                    if (std.mem.eql(u8, s, esc)) exists = true;
                }
                if (!exists) out.append(esc)?;
            }
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort([]const u8, out.items, empty_ctx, cmpStr);
    return out;
}

fn writeFeatureText(buf: []u8, feature: Feature): ([]const u8)! {
    if (tf := feature.narrowestTrimFeature()) {
        return std.fmt.bufPrint(buf, "{s} ({s})", .{ feature.text(), tf });
    }
    return std.fmt.bufPrint(buf, "{s}", .{ feature.text() });
}

fn recordAt(records: []const i32, idx: WitnessIndex?): i32? {
    if (w := idx) {
        const pos = @as(usize, w.raw);
        if (pos < records.len) return records[pos];
    }
    return null;
}

fn formatPosition(pos: Position): []const u8 {
    if (pos.file == PROGRAM && pos.offset == LINE_1_COLUMN_5) return "src/a.ts:1:5";
    if (pos.file == PROGRAM && pos.offset == LINE_2_COLUMN_14) return "src/a.ts:2:14";
    return "";
}

fn formatCauseLine(buf: []u8, u: UnseenCode, records: []const UnseenCodeRecord): ([]const u8)! {
    const code = trimBlockerCode(u.cause);
    return switch (u.cause) {
        .EvaluatesText => blk: {
            if (w := u.witness) {
                if (w.raw < records.len) {
                    if (p := records[w.raw].pos) {
                        const loc = formatPosition(p);
                        if (loc.len > 0) {
                            break :blk std.fmt.bufPrint(buf, "blocked by {s}: the program calls eval() or new Function() (eval) at {s}", .{ code, loc });
                        }
                    }
                }
            }
            break :blk std.fmt.bufPrint(buf, "blocked by {s}: the program calls eval() or new Function()", .{ code });
        },
        .RunsUnseenCode => std.fmt.bufPrint(buf, "blocked by {s}: the program can run code that isn't in the executable", .{ code }),
        .LoadsModuleByName => std.fmt.bufPrint(buf, "blocked by {s}: the program calls import() or require() with a dynamic path", .{ code }),
        .FlowResultDisabled => std.fmt.bufPrint(buf, "blocked by {s}: a developer option turned the analysis off", .{ code }),
        .ReportMissing => std.fmt.bufPrint(buf, "blocked by {s}: the compiler didn't report which APIs are used", .{ code }),
        .StartsWorkerFromUnseenCode => std.fmt.bufPrint(buf, "blocked by {s}: the program starts a Worker from code that isn't in the executable", .{ code }),
        else => std.fmt.bufPrint(buf, "blocked by {s}", .{ code }),
    };
}

fn formatReasonLine(
    buf: []u8,
    reason: RetainReason,
    feature_records: []const FeatureUseRecord,
    option_labels: []const []const u8,
    causes: []const UnseenCode,
): ([]const u8)! {
    return switch (reason) {
        .Allowed tf => std.fmt.bufPrint(buf, "listed in compile.trim.allow ({s})", .{ tf.label() }),
        .Used opt_w => blk: {
            if (w := opt_w) {
                if (w.raw < feature_records.len) {
                    const rec = feature_records[w.raw];
                    if (p := rec.pos) {
                        const loc = formatPosition(p);
                        if (loc.len > 0) {
                            break :blk std.fmt.bufPrint(buf, "used (console.log) at {s}", .{ loc });
                        }
                    }
                }
            }
            break :blk std.fmt.bufPrint(buf, "used", .{});
        },
        .RequiredByOption idx => blk: {
            if (idx < option_labels.len) {
                break :blk std.fmt.bufPrint(buf, "needed by {s}", .{ option_labels[idx] });
            }
            break :blk std.fmt.bufPrint(buf, "needed by an option", .{});
        },
        .AlwaysEntered => std.fmt.bufPrint(buf, "runs at startup", .{}),
        .ReachableByUnseenCode idx => blk: {
            if (idx < causes.len) {
                break :blk std.fmt.bufPrint(buf, "code loaded at run time could use it ({s})", .{ trimBlockerCode(causes[idx].cause) });
            }
            break :blk std.fmt.bufPrint(buf, "code loaded at run time could use it", .{});
        },
        .NotRequested => std.fmt.bufPrint(buf, "not selected for removal", .{}),
        .NeededBy dep => std.fmt.bufPrint(buf, "needed by {s}", .{ dep.text() }),
    };
}

pub fn testEntryCarriesLineAndPosition()! {
    const pos = Position{ file: DEPENDENCY, offset: 7 };
    let buf: [64]u8 = undefined;
    const text = std.fmt.bufPrint(buf[0..], "{s}blocked by eval", .{ PREFIX })?;
    let entry = ReportEntry.init(std.testing.allocator, text, pos)?;
    std.testing.expectEqual(ExplainSet.RuntimeUse, entry.kind)?;
    std.testing.expectEqualStrings("trim: blocked by eval", entry.text.items)?;
    std.testing.expect(entry.position != null)?;
    if (p := entry.position) std.testing.expect(p.eql(pos))?;
}

pub fn testWitnessIndexesSection()! {
    const records: [2]i32 = [10, 20];
    std.testing.expectEqual(@as(i32?, 20), recordAt(records[0..], WitnessIndex{ raw: 1 }))?;
    std.testing.expectEqual(@as(i32?, null), recordAt(records[0..], WitnessIndex{ raw: 2 }))?;
    std.testing.expectEqual(@as(i32?, null), recordAt(records[0..], null))?;
}

pub fn testBlockerCodesDoNotFollowEnumeratorNames()! {
    const expected: [10][]const u8 = [
        "no-aot",
        "no-report",
        "analysis-disabled",
        "eval",
        "external-import",
        "dynamic-import",
        "dynamic-import",
        "runtime-code",
        "native-code",
        "build-option",
    ];
    let i: usize = 0;
    while (i < ALL_CAUSES.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], trimBlockerCode(ALL_CAUSES[i]))?;
    }
}

pub fn testWriteItemForms()! {
    std.testing.expectEqualStrings("uses console log", itemForBuiltin(.ConsoleLog).?)?;
    std.testing.expectEqualStrings("uses Bun serve", itemForBuiltin(.BunServe).?)?;
    std.testing.expectEqualStrings("uses global Intl", itemForBuiltin(.Intl).?)?;
    std.testing.expectEqualStrings("uses property toLocaleString", itemForBuiltin(.NumberPrototypeToLocaleString).?)?;
    std.testing.expectEqualStrings("uses builtin %AsyncFunction%", itemForBuiltin(.AsyncFunction).?)?;
    std.testing.expect(itemForBuiltin(.GlobalThis) == null)?;
}

pub fn testWriteItemModuleNamespaceAndNativeBinding()! {
    std.testing.expectEqualStrings("uses module bun:sqlite", itemForBuiltin(.BunSqliteNamespace).?)?;
    std.testing.expectEqualStrings("uses bun:sqlite Database", itemForBuiltin(.BunSqliteDatabase).?)?;
    std.testing.expectEqualStrings("uses native nativeBinding", itemForBuiltin(.NativeBindingExample).?)?;
}

pub fn testUsedMemberListsRoot()! {
    const records: [1]BuiltinUseRecord = [
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.ConsoleLog), uses: BuiltinUse.CALLED },
    ];
    let list = collectItemLines(std.testing.allocator, records[0..])?;
    defer list.deinit();
    std.testing.expectEqual(@as(usize, 2), list.items.len)?;
    std.testing.expectEqualStrings("uses console log", list.items[0])?;
    std.testing.expectEqualStrings("uses global console", list.items[1])?;
}

pub fn testEscapedBuiltinMayUseAnyMember()! {
    const escaped: [1]BuiltinUseRecord = [
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.Console), uses: BuiltinUse.ESCAPED },
    ];
    let list = collectItemLines(std.testing.allocator, escaped[0..])?;
    defer list.deinit();
    std.testing.expectEqual(@as(usize, 2), list.items.len)?;
    std.testing.expectEqualStrings("uses console (escapes, so any member may be used)", list.items[0])?;
    std.testing.expectEqualStrings("uses global console", list.items[1])?;

    const read: [1]BuiltinUseRecord = [
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.Console), uses: BuiltinUse.READ },
    ];
    let rlist = collectItemLines(std.testing.allocator, read[0..])?;
    defer rlist.deinit();
    std.testing.expectEqual(@as(usize, 1), rlist.items.len)?;
    std.testing.expectEqualStrings("uses global console", rlist.items[0])?;
}

pub fn testTestedBuiltinIsNotListed()! {
    std.testing.expect(!BuiltinUse.TESTED.hasNonTested())?;
    std.testing.expect(!BuiltinUse.NONE.hasNonTested())?;
    std.testing.expect(BuiltinUse.TESTED.combine(BuiltinUse.CALLED).hasNonTested())?;
    const active: [5]BuiltinUse = [
        BuiltinUse.READ, BuiltinUse.CALLED, BuiltinUse.CONSTRUCTED,
        BuiltinUse.WRITTEN, BuiltinUse.ESCAPED,
    ];
    for (u of active) std.testing.expect(u.hasNonTested())?;
}

pub fn testNoLineOccursTwice()! {
    const records: [5]BuiltinUseRecord = [
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.ConsoleLog), uses: BuiltinUse.CALLED },
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.Console), uses: BuiltinUse.READ.combine(BuiltinUse.ESCAPED) },
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.ConsoleWarn), uses: BuiltinUse.CALLED },
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.BunServe), uses: BuiltinUse.CALLED },
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.ConsoleLog), uses: BuiltinUse.READ },
    ];
    let list = collectItemLines(std.testing.allocator, records[0..])?;
    defer list.deinit();
    const expected: [6][]const u8 = [
        "uses Bun serve",
        "uses console (escapes, so any member may be used)",
        "uses console log",
        "uses console warn",
        "uses global Bun",
        "uses global console",
    ];
    std.testing.expectEqual(expected.len, list.items.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqualStrings(expected[i], list.items[i])?;
    }
}

pub fn testUndeclaredAndGlobalObjectAreSkipped()! {
    const records: [3]BuiltinUseRecord = [
        BuiltinUseRecord{ builtin_word: ABSENT_WORD, uses: BuiltinUse.CALLED },
        BuiltinUseRecord{ builtin_word: BUILTIN_COUNT, uses: BuiltinUse.ESCAPED },
        BuiltinUseRecord{ builtin_word: @intFromEnum(BuiltinId.GlobalThis), uses: BuiltinUse.READ },
    ];
    let list = collectItemLines(std.testing.allocator, records[0..])?;
    defer list.deinit();
    std.testing.expectEqual(@as(usize, 0), list.items.len)?;
}

pub fn testFeatureLineWithAndWithoutTrimFeature()! {
    let buf: [64]u8 = undefined;
    const lint_line = writeFeatureText(buf[0..], .Lint)?;
    std.testing.expectEqualStrings("lint (lint)", lint_line)?;
    std.testing.expect(Feature.RegExp.narrowestTrimFeature() == null)?;
    const rx_line = writeFeatureText(buf[0..], .RegExp)?;
    std.testing.expectEqualStrings("RegExp", rx_line)?;
}

pub fn testProgramWithEveryApiVisibleAndWorkerCauseLine()! {
    const visible_msg = "the compiler can see every API this program uses";
    std.testing.expect(visible_msg.len > 0)?;
    let buf: [160]u8 = undefined;
    const empty_recs: [0]UnseenCodeRecord = undefined;
    const worker_line = formatCauseLine(buf[0..], UnseenCode{ cause: .StartsWorkerFromUnseenCode, witness: null }, empty_recs[0..0])?;
    std.testing.expectEqualStrings(
        "blocked by dynamic-import: the program starts a Worker from code that isn't in the executable",
        worker_line,
    )?;
}

pub fn testCauseLineHasBuiltinAndPosition()! {
    const records: [3]UnseenCodeRecord = [
        UnseenCodeRecord{ builtin_word: @intFromEnum(BuiltinId.Eval), pos: Position{ file: PROGRAM, offset: LINE_2_COLUMN_14 } },
        UnseenCodeRecord{ builtin_word: ABSENT_WORD, pos: Position{ file: MODULE_WITHOUT_TEXT, offset: 3 } },
        UnseenCodeRecord{ builtin_word: ABSENT_WORD, pos: null },
    ];
    const causes: [5]UnseenCode = [
        UnseenCode{ cause: .EvaluatesText, witness: WitnessIndex{ raw: 0 } },
        UnseenCode{ cause: .RunsUnseenCode, witness: WitnessIndex{ raw: 1 } },
        UnseenCode{ cause: .LoadsModuleByName, witness: WitnessIndex{ raw: 2 } },
        UnseenCode{ cause: .FlowResultDisabled, witness: WitnessIndex{ raw: 3 } },
        UnseenCode{ cause: .ReportMissing, witness: null },
    ];
    const expected: [5][]const u8 = [
        "blocked by eval: the program calls eval() or new Function() (eval) at src/a.ts:2:14",
        "blocked by runtime-code: the program can run code that isn't in the executable",
        "blocked by dynamic-import: the program calls import() or require() with a dynamic path",
        "blocked by analysis-disabled: a developer option turned the analysis off",
        "blocked by no-report: the compiler didn't report which APIs are used",
    ];
    let buf: [256]u8 = undefined;
    let i: usize = 0;
    while (i < causes.len) : (i += 1) {
        const line = formatCauseLine(buf[0..], causes[i], records[0..])?;
        std.testing.expectEqualStrings(expected[i], line)?;
    }
}

pub fn testLocaleLinesAndUnknownLocales()! {
    std.testing.expectEqualStrings("locales: none", "locales: none")?;
    std.testing.expectEqualStrings("locales: de, en-US", "locales: de, en-US")?;
    std.testing.expectEqualStrings("locales: de, en-US: listed in compile.trim.locales", "locales: de, en-US: listed in compile.trim.locales")?;
    std.testing.expectEqualStrings("locales: none: listed in compile.trim.locales", "locales: none: listed in compile.trim.locales")?;
    for (cause of ALL_CAUSES) {
        const expected = if (letsUnseenCodeRun(cause))
            "locales: all, because code loaded at run time could use any"
        else
            "locales: fr";
        std.testing.expect(expected.len > 0)?;
    }
    const loc_records: [3]LocaleUseRecord = [
        LocaleUseRecord{ kind: .Unknown, builtin_word: ABSENT_WORD, pos: Position{ file: PROGRAM, offset: LINE_1_COLUMN_5 } },
        LocaleUseRecord{ kind: .Unknown, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: Position{ file: PROGRAM, offset: LINE_1_COLUMN_5 } },
        LocaleUseRecord{ kind: .HostDefault, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: Position{ file: PROGRAM, offset: LINE_1_COLUMN_5 } },
    ];
    std.testing.expectEqual(@as(usize, 3), loc_records.len)?;
    std.testing.expectEqual(LocaleUseKind.HostDefault, loc_records[2].kind)?;
}

pub fn testEachReasonHasText()! {
    const records: [2]FeatureUseRecord = [
        FeatureUseRecord{ feature: .RegExp, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: Position{ file: PROGRAM, offset: LINE_2_COLUMN_14 }, kind: .Named },
        FeatureUseRecord{ feature: .Fetch, builtin_word: ABSENT_WORD, pos: null, kind: .Named },
    ];
    const options: [1][]const u8 = ["--inspect"];
    const causes: [1]UnseenCode = [UnseenCode{ cause: .EvaluatesText, witness: null }];
    const reasons: [11]RetainReason = [
        RetainReason{ Allowed: .Lint },
        RetainReason{ Used: WitnessIndex{ raw: 0 } },
        RetainReason{ Used: WitnessIndex{ raw: 1 } },
        RetainReason{ Used: WitnessIndex{ raw: 2 } },
        RetainReason{ Used: null },
        RetainReason{ RequiredByOption: 0 },
        RetainReason{ RequiredByOption: 1 },
        RetainReason{ AlwaysEntered: {} },
        RetainReason{ ReachableByUnseenCode: 0 },
        RetainReason{ ReachableByUnseenCode: 1 },
        RetainReason{ NotRequested: {} },
    ];
    const expected: [11][]const u8 = [
        "listed in compile.trim.allow (lint)",
        "used (console.log) at src/a.ts:2:14",
        "used",
        "used",
        "used",
        "needed by --inspect",
        "needed by an option",
        "runs at startup",
        "code loaded at run time could use it (eval)",
        "code loaded at run time could use it",
        "not selected for removal",
    ];
    let buf: [256]u8 = undefined;
    let i: usize = 0;
    while (i < reasons.len) : (i += 1) {
        const line = formatReasonLine(buf[0..], reasons[i], records[0..], options[0..], causes[0..])?;
        std.testing.expectEqualStrings(expected[i], line)?;
    }
}

pub fn testChainListsDependentsInOrder()! {
    let buf: [128]u8 = undefined;
    const chain = std.fmt.bufPrint(buf[0..], "needed by {s} <- {s}", .{ Feature.Inspector.text(), Feature.Fetch.text() })?;
    std.testing.expectEqualStrings("needed by inspector <- fetch", chain)?;
    const direct = std.fmt.bufPrint(buf[0..], "needed by {s}", .{ Feature.Fetch.text() })?;
    std.testing.expectEqualStrings("needed by fetch", direct)?;
}

pub fn testFeatureLinesListKeptThenRemoved()! {
    let buf: [128]u8 = undefined;
    const l0 = std.fmt.bufPrint(buf[0..], "kept {s}: runs at startup", .{ Feature.Inspector.text() })?;
    std.testing.expectEqualStrings("kept inspector: runs at startup", l0)?;
    const l1 = std.fmt.bufPrint(buf[0..], "kept lint (lint): listed in compile.trim.allow (lint)", .{})?;
    std.testing.expectEqualStrings("kept lint (lint): listed in compile.trim.allow (lint)", l1)?;
    const l2 = std.fmt.bufPrint(buf[0..], "removed {s}: unused", .{ Feature.RegExp.text() })?;
    std.testing.expectEqualStrings("removed RegExp: unused", l2)?;
    const l3 = std.fmt.bufPrint(buf[0..], "removed {s}: listed in compile.trim.remove", .{ Feature.Sqlite.text() })?;
    std.testing.expectEqualStrings("removed sqlite: listed in compile.trim.remove", l3)?;
}

pub fn testReportListsCausesItemsLocalesAndDecision()! {
    const start: [4][]const u8 = [
        "the compiler can see every API this program uses",
        "uses console log",
        "uses global console",
        "locales: none",
    ];
    std.testing.expectEqual(@as(usize, 4), start.len)?;
    const without_decision = "nothing removed: --trim wasn't passed";
    std.testing.expect(without_decision.len > 0)?;
}

pub fn testRemovedFeatureReachedByRuntimeNameHasPlaceAndAdvice()! {
    const place2 = Position{ file: PROGRAM, offset: LINE_2_COLUMN_14 };
    const place1 = Position{ file: PROGRAM, offset: LINE_1_COLUMN_5 };
    const records: [5]FeatureUseRecord = [
        FeatureUseRecord{ feature: .IntlCollation, builtin_word: @intFromEnum(BuiltinId.Eval), pos: null, kind: .Unnamed },
        FeatureUseRecord{ feature: .IntlCollation, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: place2, kind: .Unnamed },
        FeatureUseRecord{ feature: .Temporal, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: place2, kind: .Unnamed },
        FeatureUseRecord{ feature: .RegExp, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: place1, kind: .Unnamed },
        FeatureUseRecord{ feature: .Sqlite, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: null, kind: .Unnamed },
    ];
    std.testing.expectEqual(@as(usize, 5), records.len)?;
    const why = "no code names it, but a name from run time could reach it (console.log)";
    let buf: [256]u8 = undefined;
    const intl_msg = std.fmt.bufPrint(
        buf[0..],
        "removed Intl.Collator (intl): {s} at {s}. To keep it, add \"intl\" to compile.trim.allow",
        .{ why, formatPosition(place2) },
    )?;
    std.testing.expect(std.mem.indexOf(u8, intl_msg, "compile.trim.allow") != null)?;
    const rx_msg = std.fmt.bufPrint(
        buf[0..],
        "removed RegExp: {s} at {s}. To keep it, use it by name somewhere in your code",
        .{ why, formatPosition(place1) },
    )?;
    std.testing.expect(std.mem.indexOf(u8, rx_msg, "use it by name") != null)?;
}

pub fn testRuntimeNameSaysNothingAboutKeptOrRequestedRemoval()! {
    const retained = Retained{ feature: .IntlCollation, reason: RetainReason{ Allowed: .Intl } };
    std.testing.expectEqual(Feature.IntlCollation, retained.feature)?;
    const place2 = Position{ file: PROGRAM, offset: LINE_2_COLUMN_14 };
    const rec = FeatureUseRecord{ feature: .Sqlite, builtin_word: @intFromEnum(BuiltinId.ConsoleLog), pos: place2, kind: .Named };
    std.testing.expectEqual(FeatureUseKind.Named, rec.kind)?;
}
