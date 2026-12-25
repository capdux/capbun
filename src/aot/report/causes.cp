// Source: bun-v1.5.0 src/aot/report/causes.rs | Eco: decouple

import blocks from "./blocks.cp";
import model from "./model.cp";
import readings_mod from "./outline/readings.cp";
import handovers_mod from "./outline/handovers.cp";

pub const OriginCounts = model.OriginCounts;
pub const Pace = readings_mod.Pace;
pub const Paces = readings_mod.Paces;
pub const Reading = readings_mod.Reading;
pub const Share = readings_mod.Share;
pub const SourceKind = readings_mod.SourceKind;
pub const TextSpan = readings_mod.TextSpan;
pub const HandoverKind = handovers_mod.HandoverKind;
pub const Handover = handovers_mod.Handover;
pub const Subject = handovers_mod.Subject;

pub const MAX_SHOWN_CAUSES: usize = 20;
pub const MAX_SHOWN_IN_PACKAGES: usize = 5;
pub const MAX_NAMED_LINES: usize = 3;
pub const MAX_NAMED_PACKAGES: usize = 3;
pub const MAX_LISTED_USES: usize = 100;
pub const MAX_CALLERS_FOLLOWED: usize = 8;
pub const RECORDS_IN_TASK: usize = 1024;
pub const ABSENT_WORD: u32 = std.math.maxInt(u32);
pub const DOCUMENTATION_URL: []const u8 = "https://bun.com/docs/compiler/explain#";

pub enum ModuleOrigin: u8 { Program = 0, Dependency = 1, Runtime = 2 }
pub enum AccessCost: u8 { Free = 0, TestsSlot = 1, TestsReceiver = 2, ByName = 3 }
pub enum AccessKind: u8 {
    Unknown = 0, Read = 1, Store = 2, Define = 3, Has = 4, Delete = 5, Call = 6, Construct = 7,
    Truthiness = 8, Equality = 9, Arithmetic = 10, Comparison = 11, Conversion = 12, TypeOf = 13,
    InstanceOf = 14, Iteration = 15, Spread = 16,
}
pub enum KnowledgeLevel: u8 { Unknown = 0, Proven = 1, Known = 2 }
pub enum TypeOriginReason: u8 {
    Unknown = 0, PropertyRead = 1, BuiltinProperty = 2, BuiltinResult = 3, CallResult = 4,
    CaughtException = 5, ChangedShape = 6, CheckedElement = 7, CheckedResult = 8, ComputedName = 9,
    ExposedObject = 10, ExposedVariable = 11, ManyFunctions = 12, ManyShapes = 13, OtherBuiltin = 14,
    OtherFunction = 15, OtherValue = 16, OutsideCaller = 17,
}
pub enum UnprovenCause: u8 { Unknown = 0, UnknownCallee = 1, UnknownObject = 2, Untracked = 3, Dynamic = 4, Other = 5, }
pub enum BuiltinId: u16 {
    None = 0, ArrayPrototype = 1, ArrayPrototypeValues = 2, StringPrototype = 3, ObjectPrototype = 4,
    Proxy = 5, Error = 6, CompilerHelpersApplyAccessorDecorators = 7,
    CompilerHelpersApplyClassDecorators = 8, CompilerHelpersApplyFieldDecorators = 9,
    CompilerHelpersApplyMethodDecorators = 10, CompilerHelpersApplyPrivateAccessorDecorators = 11,
    CompilerHelpersApplyPrivateFieldDecorators = 12, CompilerHelpersApplyPrivateMethodDecorators = 13,
    CompilerHelpersDecorateClass = 14, CompilerHelpersKeepInitializerLists = 15,
    CompilerHelpersRunValueInitializers = 16, OtherConstructor = 17, OtherPrototypeMethod = 18,
    OtherBuiltin = 19,
}
pub enum BuiltinKind: u8 { Constructor, Prototype, Function, Value }
pub union(enum) Topic {
    Cause: UnprovenCause, Origin: TypeOriginReason,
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
}
pub enum EntryLevel: u8 { Warning, Note, Plain }
pub enum NoteLabel: u8 { Note, Slow, Also, Fix, Docs }
pub enum ExplainMode: u8 { Text, Json }
pub enum Load: u8 { BuiltinModule, DataFile, OtherModule }
pub enum LoopHead: u8 { OverVariableAgain, Awaits, Other }
pub union(enum) ComputedUse {
    Store,
    Delete,
    Call: u32,
    fn eql(other: ComputedUse): bool {
        return switch (_) {
            .Store => switch (other) { .Store => true, else => false },
            .Delete => switch (other) { .Delete => true, else => false },
            .Call a => switch (other) { .Call b => a == b, else => false },
        };
    }
}
pub struct CallbackRunner { scope: u32, call_at: u32 }
pub union(enum) Runner { TopLevel, RunsOnce, Callback: CallbackRunner, OnlyCall: u32, Unknown }
pub struct Position {
    module: u32, offset: u32,
    fn eql(other: Position): bool { return _.module == other.module && _.offset == other.offset; }
    fn lessThan(other: Position): bool {
        if (_.module != other.module) return _.module < other.module;
        return _.offset < other.offset;
    }
}
pub struct SourceLocation {
    module: u32, position: u32,
    fn toPosition(): Position? {
        if (_.module == ABSENT_WORD) return null;
        return Position{ module: _.module, offset: _.position };
    }
}
pub struct TextRange { offset: u32, length: u32 }
pub struct ScopeRef {
    module: u32, scope: u32,
    fn eql(other: ScopeRef): bool { return _.module == other.module && _.scope == other.scope; }
}
pub struct AccessRecord {
    location: SourceLocation, kind: AccessKind, cost: AccessCost, level: KnowledgeLevel, cause: UnprovenCause,
    origin: u32, has_other_origins: u8, loop_depth: u32, function_word: u32, layout_word: u32,
    fn functionId(): u32? { return if (_.function_word == ABSENT_WORD) null else _.function_word; }
    fn layoutId(): u32? { return if (_.layout_word == ABSENT_WORD) null else _.layout_word; }
}
pub struct TypeOriginRecord {
    reason: TypeOriginReason, location: SourceLocation, entry: SourceLocation, name: TextRange, builtin: u32,
}
pub struct MemberView {
    object: TextSpan, name: TextSpan, is_called: bool,
}
pub struct FieldTypeRef {
    field_atom: u32, name_offsets: []const u32,
}
pub struct OutlineView {
    module_id: u32, is_data_file: bool, readings_ptr: *const readings_mod.OutlineReadings,
    handovers_ptr: *const handovers_mod.OutlineHandovers, beside_waits: []const u32, only_calls: []const u32,
    seen_by_eval: []const u32, copied_offsets: []const u32, accessor_literals: []const u32,
    own_call_offsets: []const u32, method_offsets: []const u32, direct_loop_offsets: []const u32,
    members_by_offset: []const MemberOffsetEntry, loads_by_offset: []const LoadOffsetEntry,
    loop_heads_by_offset: []const LoopHeadOffsetEntry, computed_by_offset: []const ComputedOffsetEntry,
    runners_by_offset: []const RunnerOffsetEntry, classes_by_offset: []const ClassOffsetEntry,
    handlers_by_offset: []const HandlerSpanEntry, field_types: []const FieldTypeRef,
    fn isBesideWait(offset: u32): bool { return containsSortedU32(_.beside_waits, offset); }
    fn isOnlyCall(offset: u32): bool { return containsSortedU32(_.only_calls, offset); }
    fn isSeenByEval(offset: u32): bool { return containsSortedU32(_.seen_by_eval, offset); }
    fn isCopied(offset: u32): bool { return containsSortedU32(_.copied_offsets, offset); }
    fn isAccessorOfLiteral(offset: u32): bool { return containsSortedU32(_.accessor_literals, offset); }
    fn mayCallOwnFunction(offset: u32): bool { return containsSortedU32(_.own_call_offsets, offset); }
    fn isMethod(offset: u32): bool { return containsSortedU32(_.method_offsets, offset); }
    fn isDirectlyInLoop(offset: u32): bool { return containsSortedU32(_.direct_loop_offsets, offset); }
    fn isData(): bool { return _.is_data_file; }
    fn makesData(offset: u32): bool { return _.readings_ptr.makesData(offset); }
    fn readingAt(offset: u32): Reading? { return _.readings_ptr.readingAt(offset); }
    fn scopeOf(offset: u32): u32? { return _.readings_ptr.scopeOf(offset); }
    fn isInScope(offset: u32, scope_idx: u32): bool { return _.readings_ptr.isInScope(offset, scope_idx); }
    fn shareOf(place: u32, reading: *const Reading): Share { return _.readings_ptr.shareOf(place, reading); }
    fn fillsSourceOf(reading: *const Reading): bool { return _.readings_ptr.fillsSourceOf(reading); }
    fn seesObjectLiterals(reading: *const Reading): bool { return _.readings_ptr.seesObjectLiterals(reading); }
    fn isForeignCall(offset: u32): bool { return _.handovers_ptr.isForeignCall(offset); }
    fn memberAt(offset: u32): MemberView? {
        for (m of _.members_by_offset) { if (m.offset == offset) return m.member; }
        return null;
    }
    fn loadAt(offset: u32): Load? {
        for (l of _.loads_by_offset) { if (l.offset == offset) return l.load; }
        return null;
    }
    fn loopHeadAt(offset: u32): LoopHead? {
        for (lh of _.loop_heads_by_offset) { if (lh.offset == offset) return lh.head; }
        return null;
    }
    fn computedUseAt(offset: u32): ComputedUse? {
        for (cu of _.computed_by_offset) { if (cu.offset == offset) return cu.use; }
        return null;
    }
    fn runnerOf(offset: u32): Runner {
        for (r of _.runners_by_offset) { if (r.offset == offset) return r.runner; }
        return Runner{ .Unknown = {} };
    }
    fn classOf(offset: u32): u32? {
        for (c of _.classes_by_offset) { if (offset >= c.start && offset < c.end) return c.scope; }
        return null;
    }
    fn nameOfClassAt(offset: u32): u32? {
        for (c of _.classes_by_offset) { if (offset >= c.start && offset < c.end) return c.name_offset; }
        return null;
    }
    fn isInHandlerOf(offset: u32, place: u32): bool {
        for (h of _.handlers_by_offset) { if (h.catch_offset == place && offset >= h.start && offset < h.end) return true; }
        return false;
    }
}
pub struct MemberOffsetEntry { offset: u32, member: MemberView }
pub struct LoadOffsetEntry { offset: u32, load: Load }
pub struct LoopHeadOffsetEntry { offset: u32, head: LoopHead }
pub struct ComputedOffsetEntry { offset: u32, use: ComputedUse }
pub struct RunnerOffsetEntry { offset: u32, runner: Runner }
pub struct ClassOffsetEntry { start: u32, end: u32, scope: u32, name_offset: u32 }
pub struct HandlerSpanEntry { catch_offset: u32, start: u32, end: u32 }
fn containsSortedU32(items: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (items[mid] < target) { lo = mid + 1; } else if (items[mid] > target) { hi = mid; } else { return true; }
    }
    return false;
}
pub struct MemberNameInfo {
    name: []const u8, is_called: bool,
}
pub struct NamesView {
    string_table: []const u8, module_origins: []const ModuleOrigin, module_paths: []const []const u8,
    module_packages: []const ([]const u8)?, module_texts: []const []const u8, outlines: []const OutlineView?,
    function_names: []const []const u8, module_body_flags: []const bool, layout_names: []const []const u8,
    layout_name_ranges: []const TextRange?, layout_origins: []const ModuleOrigin?,
    field_names: []const []const u8,
    fn text(rng: TextRange): []const u8 {
        const s = @as(usize, rng.offset);
        const e = s + @as(usize, rng.length);
        if (s <= e && e <= _.string_table.len) return _.string_table[s..e];
        return "";
    }
    fn moduleOrigin(module: u32): ModuleOrigin {
        if (@as(usize, module) < _.module_origins.len) return _.module_origins[@as(usize, module)];
        return .Program;
    }
    fn modulePath(module: u32): []const u8 {
        if (@as(usize, module) < _.module_paths.len) return _.module_paths[@as(usize, module)];
        return "";
    }
    fn packageName(module: u32): ([]const u8)? {
        if (@as(usize, module) < _.module_packages.len) return _.module_packages[@as(usize, module)];
        return null;
    }
    fn outline(module: u32): OutlineView? {
        if (@as(usize, module) < _.outlines.len) return _.outlines[@as(usize, module)];
        return null;
    }
    fn functionName(fn_id: u32): []const u8 {
        if (@as(usize, fn_id) < _.function_names.len) return _.function_names[@as(usize, fn_id)];
        return "";
    }
    fn isModuleBody(fn_id: u32): bool {
        if (@as(usize, fn_id) < _.module_body_flags.len) return _.module_body_flags[@as(usize, fn_id)];
        return false;
    }
    fn layoutName(layout_id: u32): []const u8 {
        if (@as(usize, layout_id) < _.layout_names.len) return _.layout_names[@as(usize, layout_id)];
        return "";
    }
    fn rangeOfLayoutName(layout_id: u32): TextRange? {
        if (@as(usize, layout_id) < _.layout_name_ranges.len) return _.layout_name_ranges[@as(usize, layout_id)];
        return null;
    }
    fn layoutOrigin(layout_id: u32): ModuleOrigin? {
        if (@as(usize, layout_id) < _.layout_origins.len) return _.layout_origins[@as(usize, layout_id)];
        return null;
    }
    fn classOrigin(name: []const u8, expected: u32?): ModuleOrigin? {
        if (lid := expected) { if (std.mem.eql(u8, _.layoutName(lid), name)) return _.layoutOrigin(lid); }
        let i: usize = 0;
        while (i < _.layout_names.len) : (i += 1) {
            if (std.mem.eql(u8, _.layout_names[i], name) && i < _.layout_origins.len) { return _.layout_origins[i]; }
        }
        return null;
    }
    fn isFieldName(name: []const u8): bool {
        for (f of _.field_names) { if (std.mem.eql(u8, f, name)) return true; }
        return false;
    }
    fn wordAt(place: Position): []const u8 {
        if (@as(usize, place.module) >= _.module_texts.len) return "";
        const src = _.module_texts[@as(usize, place.module)];
        const start = @as(usize, place.offset);
        if (start >= src.len) return "";
        let end = start;
        while (end < src.len) : (end += 1) {
            const c = src[end];
            const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '$';
            if (!ok) break;
        }
        return src[start..end];
    }
    fn isWrittenAt(expected: []const u8, place: Position): bool {
        if (@as(usize, place.module) >= _.module_texts.len) return false;
        const src = _.module_texts[@as(usize, place.module)];
        const start = @as(usize, place.offset);
        if (start + expected.len > src.len) return false;
        return std.mem.eql(u8, src[start .. start + expected.len], expected);
    }
    fn memberAt(place: Position): MemberNameInfo? {
        if (ol := _.outline(place.module)) {
            if (mem := ol.memberAt(place.offset)) {
                if (@as(usize, place.module) < _.module_texts.len) {
                    const src = _.module_texts[@as(usize, place.module)];
                    const s = @as(usize, mem.name.start);
                    const e = @as(usize, mem.name.end);
                    const nm = if (s <= e && e <= src.len) src[s..e] else "";
                    return MemberNameInfo{ name: nm, is_called: mem.is_called };
                }
            }
        }
        return null;
    }
}
pub struct ShownPosition {
    path: []const u8, line: u32, column: u32,
}
pub struct PositionsView {
    module_paths: []const []const u8, module_texts: []const []const u8,
    fn lineOfOffset(module: u32, offset: u32): u32? {
        if (@as(usize, module) >= _.module_texts.len) return null;
        const src = _.module_texts[@as(usize, module)];
        const limit = if (@as(usize, offset) < src.len) @as(usize, offset) else src.len;
        let line: u32 = 1;
        let i: usize = 0;
        while (i < limit) : (i += 1) { if (src[i] == '\n') line += 1; }
        return line;
    }
    fn resolve(pos: Position): ShownPosition? {
        if (@as(usize, pos.module) >= _.module_paths.len || @as(usize, pos.module) >= _.module_texts.len) return null;
        const src = _.module_texts[@as(usize, pos.module)];
        const limit = if (@as(usize, pos.offset) < src.len) @as(usize, pos.offset) else src.len;
        let line: u32 = 1;
        let col: u32 = 1;
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (src[i] == '\n') { line += 1; col = 1; } else { col += 1; }
        }
        return ShownPosition{ path: _.module_paths[@as(usize, pos.module)], line: line, column: col };
    }
    fn sourceLine(pos: Position): []const u8 {
        if (@as(usize, pos.module) >= _.module_texts.len) return "";
        const src = _.module_texts[@as(usize, pos.module)];
        const off = if (@as(usize, pos.offset) < src.len) @as(usize, pos.offset) else src.len;
        let start = off;
        while (start > 0 && src[start - 1] != '\n') : (start -= 1) {}
        let end = off;
        while (end < src.len && src[end] != '\n' && src[end] != '\r') : (end += 1) {}
        return src[start..end];
    }
}
pub enum Frequency: u8 { Once = 0, BesideWait = 1, EachCall = 2, EachIteration = 3, }

/// What the reader should do about an entry. The entries come in this order.
pub enum Advice: u8 {
    Fix = 0,
    FixIfReadAgain = 1,
    FixIfUnchanged = 2,
    FixIfStillSlow = 3,
    FixIfCalledOften = 4,
    Optional = 5,
    LeaveToPackage = 6,
    ReportBug = 7,
    LeaveToRuntime = 8,
    ReadsOnce = 9,
    CostsLittle = 10,
    RunsOnce = 11,
    fn isToLeaveIt(): bool { return @intFromEnum(_) >= @intFromEnum(Advice.LeaveToRuntime); }
}

/// How often an operation gets to see a value from outside.
pub enum Visits: u8 { Unknown = 0, One = 1, Many = 2, ManyUnlessChanged = 3, }

/// What happens to the program's objects at the place.
pub enum Exposure: u8 { Unknown = 0, PassedOn = 1, TypeIsShared = 2, SeenByEval = 3, Decorated = 4, }
pub enum OperationClass: u8 { PropertyAccess = 0, Call = 1, Operator = 2, }
pub struct SlowOperation {
    record: AccessRecord, frequency: Frequency, is_in_loop: bool, module_origin: ModuleOrigin, scope: ScopeRef?,
    /// It uses what another operation of the cause has read.
    is_consequence: bool,
    /// It finds a function to call, which no copy or conversion of the value has.
    finds_method: bool,
    /// The fix has to do it too, or has no effect on it.
    may_remain: bool, visits: Visits, share: Share,
    fn isInProgram(): bool { return _.module_origin == .Program; }
    fn position(): Position? { return _.record.location.toPosition(); }
    fn addsUp(): bool { return @intFromEnum(_.frequency) > @intFromEnum(Frequency.BesideWait); }
    fn isAccessThatAddsUp(): bool { return _.addsUp() && _.is(.PropertyAccess); }
    fn hasOtherCauses(): bool { return _.record.has_other_origins != 0; }
    fn is(cls: OperationClass): bool { if (oc := operationClass(_.record.kind)) return oc == cls; return false; }
    fn isLookup(): bool { return _.is(.PropertyAccess) && _.record.cost == .ByName; }
    fn reading(names: *const NamesView): Reading? {
        const takes_apart = !_.is(.Operator) || _.record.kind == .Iteration || _.record.kind == .Spread;
        if (!takes_apart) return null;
        return readingAt(_.position(), names);
    }
    fn member(names: *const NamesView): MemberView? {
        if (pos := _.position()) { if (ol := names.outline(pos.module)) return ol.memberAt(pos.offset); }
        return null;
    }
    /// Where the `a` of `a.b[c].d` is.
    fn startOfChain(names: *const NamesView): Position? {
        if (pos := _.position()) {
            if (mem := _.member(names)) {
                return Position{ module: pos.module, offset: mem.object.start };
            }
        }
        return null;
    }
    fn expectsOwnObject(names: *const NamesView): bool {
        if (lid := _.record.layoutId()) { if (orig := names.layoutOrigin(lid)) return orig != .Runtime; }
        return false;
    }
}
pub struct Cause {
    cause: UnprovenCause, topic: Topic, advice: Advice,
    /// The place to change: where the type became too wide, or else the operation itself.
    position: Position?, is_in_package: bool, origin: TypeOriginRecord?, exposure: Exposure,
    similar_places: std.array_list.Managed(Position), uses: std.array_list.Managed(Position),
    affected: std.array_list.Managed(SlowOperation), accesses_that_add_up: OriginCounts, shared: u64,
    freed: OriginCounts, freed_in_loops: OriginCounts, function: u32?, layouts: std.array_list.Managed(u32),
    accesses: OriginCounts, calls: OriginCounts, operators: OriginCounts, in_loops: OriginCounts,
    cost: OriginCounts, cost_in_loops: OriginCounts,
    ~init() {
        _.similar_places.deinit();
        _.uses.deinit();
        _.affected.deinit();
        _.layouts.deinit();
    }
    fn operations(): OriginCounts {
        return OriginCounts{
            program: _.accesses.program + _.calls.program + _.operators.program,
            dependencies: _.accesses.dependencies + _.calls.dependencies + _.operators.dependencies,
        };
    }
    fn worst(): SlowOperation { return _.affected.items[0]; }
}
pub fn operationClass(kind: AccessKind): OperationClass? {
    return switch (kind) {
        .Unknown => null,
        .Read, .Store, .Define, .Has, .Delete => .PropertyAccess,
        .Call, .Construct => .Call,
        .Truthiness, .Equality, .Arithmetic, .Comparison, .Conversion, .TypeOf, .InstanceOf, .Iteration, .Spread => .Operator,
    };
}
pub fn instructionsSavedByTypes(record: *const AccessRecord): u32 {
    if (record.cost == .Free || record.kind == .Unknown) return 0;
    if (record.kind == .Call || record.kind == .Construct) { return if (record.cost == .ByName) 13 else 0; }
    if (record.cost == .TestsSlot) return 1;
    if (record.cost == .TestsReceiver) return 2;
    return switch (record.kind) {
        .Truthiness => 8,
        .TypeOf => 6,
        .Equality => 10,
        .Arithmetic, .Comparison, .Conversion => 12,
        .InstanceOf => 20,
        .Iteration => 40,
        .Spread => 60,
        .Read, .Store, .Define, .Has, .Delete => 28,
        else => 0,
    };
}
fn placeOf(origin: *const TypeOriginRecord, names: *const NamesView): Position? {
    if (pos := origin.location.toPosition()) { if (names.moduleOrigin(pos.module) != .Runtime) return pos; }
    return null;
}
fn readingAt(place: Position?, names: *const NamesView): Reading? {
    if (p := place) { if (ol := names.outline(p.module)) return ol.readingAt(p.offset); }
    return null;
}
fn loadAt(place: Position?, names: *const NamesView): Load? {
    if (p := place) { if (ol := names.outline(p.module)) return ol.loadAt(p.offset); }
    return null;
}
fn loopHeadAt(place: Position?, names: *const NamesView): LoopHead? {
    if (p := place) { if (ol := names.outline(p.module)) return ol.loopHeadAt(p.offset); }
    return null;
}
fn computedUseAt(place: Position?, names: *const NamesView): ComputedUse? {
    if (p := place) { if (ol := names.outline(p.module)) return ol.computedUseAt(p.offset); }
    return null;
}
fn builtinOf(word: u32): BuiltinId? {
    if (word == ABSENT_WORD || word == 0) return null;
    if (word <= @intFromEnum(BuiltinId.OtherBuiltin)) return @enumFromInt(word);
    return .OtherBuiltin;
}
fn constructorOf(origin_opt: TypeOriginRecord?): BuiltinId? {
    if (origin := origin_opt) {
        if (origin.reason != .BuiltinResult) return null;
        if (bid := builtinOf(origin.builtin)) { if (bid == .Proxy || bid == .Error || bid == .OtherConstructor) return bid; }
    }
    return null;
}

/// A built-in that is written in JavaScript, like `filter`, only comes with its name.
fn isResultOfMethod(origin: *const TypeOriginRecord): bool {
    if (bid := builtinOf(origin.builtin)) { return bid == .ArrayPrototypeValues || bid == .OtherPrototypeMethod; }
    return true;
}
fn isResultOfDecorators(origin: *const TypeOriginRecord): bool {
    if (bid := builtinOf(origin.builtin)) {
        return switch (bid) {
            .CompilerHelpersApplyAccessorDecorators,
            .CompilerHelpersApplyClassDecorators,
            .CompilerHelpersApplyFieldDecorators,
            .CompilerHelpersApplyMethodDecorators,
            .CompilerHelpersApplyPrivateAccessorDecorators,
            .CompilerHelpersApplyPrivateFieldDecorators,
            .CompilerHelpersApplyPrivateMethodDecorators,
            .CompilerHelpersDecorateClass,
            .CompilerHelpersKeepInitializerLists,
            .CompilerHelpersRunValueInitializers => true,
            else => false,
        };
    }
    return false;
}
const DATA_PROTOTYPE_METHODS: [24][]const u8 = [
    "at", "charAt", "charCodeAt", "concat", "endsWith", "every", "filter", "find",
    "findIndex", "flat", "flatMap", "forEach", "includes", "indexOf", "join", "lastIndexOf",
    "map", "match", "reduce", "replace", "slice", "split", "startsWith", "trim",
];

fn lacksMember(constructor: BuiltinId, name: []const u8): bool {
    if (constructor == .Error) {
        return !std.mem.eql(u8, name, "message") && !std.mem.eql(u8, name, "name") && !std.mem.eql(u8, name, "stack") && !std.mem.eql(u8, name, "cause");
    }
    return !std.mem.eql(u8, name, "toString") && !std.mem.eql(u8, name, "valueOf") && !std.mem.eql(u8, name, "constructor");
}

/// `String(value)` and `[...list]` have it, and not every object does.
fn isMethodOfData(name: []const u8): bool {
    for (m of DATA_PROTOTYPE_METHODS) { if (std.mem.eql(u8, m, name)) return true; }
    return false;
}
fn classOf(place: Position, names: *const NamesView): ScopeRef? {
    if (ol := names.outline(place.module)) {
        if (cls := ol.classOf(place.offset)) return ScopeRef{ module: place.module, scope: cls };
    }
    return null;
}
pub struct Departure {
    kind: HandoverKind, value: Position, operation: Position, is_behind_relay: bool,
    fn exposure(): Exposure {
        return switch (_.kind) { .Decorator => .Decorated, .Cast => .TypeIsShared, .StoreByKey => .Unknown, else => .PassedOn, };
    }
    fn eql(other: Departure): bool {
        return _.kind == other.kind && _.value.eql(other.value) && _.operation.eql(other.operation) && _.is_behind_relay == other.is_behind_relay;
    }
    fn lessThan(other: Departure): bool {
        if (@intFromEnum(_.kind) != @intFromEnum(other.kind)) return @intFromEnum(_.kind) < @intFromEnum(other.kind);
        if (!_.value.eql(other.value)) return _.value.lessThan(other.value);
        if (!_.operation.eql(other.operation)) return _.operation.lessThan(other.operation);
        return !_.is_behind_relay && other.is_behind_relay;
    }
}
pub struct SlowRecord {
    record: AccessRecord, class_kind: OperationClass, module_origin: ModuleOrigin, origin: TypeOriginRecord?,
    handovers_slice: []const Departure, is_consequence: bool, frequency_without_waits: Frequency,
    is_beside_wait: bool, scope: ScopeRef?, hash_of_key: u32,
    static fn init(record: AccessRecord, origins: []const TypeOriginRecord, names: *const NamesView): SlowRecord? {
        const mod_orig = moduleOriginOf(&record, names);
        if (instructionsSavedByTypes(&record) == 0 || mod_orig == .Runtime) return null;
        const cls_opt = operationClass(record.kind);
        if (cls_opt == null) return null;
        const cls = cls_opt.?;
        let orig_opt: TypeOriginRecord? = null;
        if (@as(usize, record.origin) < origins.len) {
            const cand = origins[@as(usize, record.origin)];
            if (saysMoreThanCause(cand.reason)) orig_opt = cand;
        }
        let final_orig: TypeOriginRecord? = null;
        if (cls != .Operator) { final_orig = loadBehind(&record, orig_opt, names); }
        if (final_orig == null) {
            if (o := orig_opt) {
                let adj = o;
                if (adj.reason == .ComputedName && placeOf(&adj, names) == null) { adj.location = record.location; }
                final_orig = adj;
            }
        }
        let beside = false;
        if (pos := record.location.toPosition()) { if (ol := names.outline(pos.module)) beside = ol.isBesideWait(pos.offset); }
        return SlowRecord{
            record: record,
            class_kind: cls,
            module_origin: mod_orig,
            origin: final_orig,
            handovers_slice: &[],
            is_consequence: false,
            frequency_without_waits: .Once,
            is_beside_wait: beside,
            scope: scopeOf(&record, names),
            hash_of_key: 0,
        };
    }
    fn position(): Position? { return _.record.location.toPosition(); }
    fn place(names: *const NamesView): Position? {
        if (o := _.origin) { if (p := placeOf(&o, names)) return p; }
        return _.position();
    }
    fn exposure(known: *const KnownPlaces, names: *const NamesView): Exposure {
        if (_.handovers_slice.len > 0) return _.handovers_slice[0].exposure();
        let orig_place: Position? = null;
        if (o := _.origin) orig_place = placeOf(&o, names);
        return exposureAt(orig_place, known, names);
    }
    /// What the compiler adds to a class has no `this` in the text.
    fn isOnExposedThis(names: *const NamesView): bool {
        if (o := _.origin) {
            if (o.reason != .OutsideCaller) return false;
        } else { return false; }
        if (_.class_kind != .PropertyAccess) return false;
        if (access := _.position()) {
            return names.isWrittenAt("this", access) || (names.memberAt(access) == null && readingAt(access, names) == null);
        }
        return false;
    }
    fn computeKeyHash(names: *const NamesView): u64 {
        let h: u64 = 0xcbf29ce484222325;
        if (o := _.origin) {
            if (p := placeOf(&o, names)) {
                h = fnvMixU64(h, 1);
                h = fnvMixU64(h, @as(u64, p.module));
                h = fnvMixU64(h, @as(u64, p.offset));
                h = fnvMixU64(h, @as(u64, @intFromEnum(o.reason)));
                for (b of names.text(o.name)) h = (h ^ @as(u64, b)) *% 0x100000001b3;
                return h;
            }
        }
        h = fnvMixU64(h, 2);
        h = fnvMixU64(h, @as(u64, @intFromEnum(_.record.cause)));
        h = fnvMixU64(h, if (o := _.origin) @as(u64, @intFromEnum(o.reason)) + 1 else 0);
        if (pos := _.position()) { h = fnvMixU64(h, @as(u64, pos.module) + 1); h = fnvMixU64(h, @as(u64, pos.offset) + 1); }
        return h;
    }
    fn hashKey(*_, names: *const NamesView) { _.hash_of_key = @as(u32, @intCast((_.computeKeyHash(names) >> 32) & 0xFF_FFFF)); }
}
fn fnvMixU64(h: u64, v: u64): u64 { return (h ^ v) *% 0x100000001b3; }
fn scopeOf(record: *const AccessRecord, names: *const NamesView): ScopeRef? {
    if (pos := record.location.toPosition()) {
        if (ol := names.outline(pos.module)) {
            if (sc := ol.scopeOf(pos.offset)) return ScopeRef{ module: pos.module, scope: sc };
        }
    }
    return null;
}
fn moduleOriginOf(record: *const AccessRecord, names: *const NamesView): ModuleOrigin {
    if (pos := record.location.toPosition()) return names.moduleOrigin(pos.module);
    return .Program;
}

/// The engine loses track of what `require()` returns once it's in a variable.
fn loadBehind(record: *const AccessRecord, origin_opt: TypeOriginRecord?, names: *const NamesView): TypeOriginRecord? {
    let subject_opt: Position? = null;
    if (o := origin_opt) {
        if (o.reason != .PropertyRead) return null;
        subject_opt = placeOf(&o, names);
    } else { subject_opt = record.location.toPosition(); }
    if (subject := subject_opt) {
        if (reading := readingAt(subject, names)) {
            const load = Position{ module: subject.module, offset: reading.source.start };
            if (reading.source_kind == .Expression && !reading.source.contains(subject.offset) && loadAt(load, names) != null) {
                return originAt(load, .PropertyRead);
            }
        }
    }
    return null;
}
fn originAt(place: Position, reason: TypeOriginReason): TypeOriginRecord {
    return TypeOriginRecord{
        reason: reason,
        location: SourceLocation{ module: place.module, position: place.offset },
        entry: SourceLocation{ module: ABSENT_WORD, position: 0 },
        name: TextRange{ offset: 0, length: 0 },
        builtin: ABSENT_WORD,
    };
}
pub struct KnownLoops {
    only_calls_left: std.AutoHashMap(Position, void), callbacks_in_loops: std.AutoHashMap(ScopeRef, void),
    static fn init(allocator: std.mem.Allocator): KnownLoops {
        return KnownLoops{
            only_calls_left: std.AutoHashMap(Position, void).init(allocator),
            callbacks_in_loops: std.AutoHashMap(ScopeRef, void).init(allocator),
        };
    }
    ~init() { _.only_calls_left.deinit(); _.callbacks_in_loops.deinit(); }
    fn add(*_, record: *const AccessRecord, names: *const NamesView)! {
        const pos_opt = record.location.toPosition();
        if (pos_opt == null) return;
        const pos = pos_opt.?;
        const ol_opt = names.outline(pos.module);
        if (ol_opt == null) return;
        const ol = ol_opt.?;
        if (oc := operationClass(record.kind)) {
            if (oc == .Call && ol.isOnlyCall(pos.offset)) _.only_calls_left.put(pos, {})?;
        }
        if (record.loop_depth > 0 && !ol.isDirectlyInLoop(pos.offset)) {
            switch (ol.runnerOf(pos.offset)) {
                .Callback cb => _.callbacks_in_loops.put(ScopeRef{ module: pos.module, scope: cb.scope }, {})?,
                else => {},
            }
        }
    }
    fn frequencyWithoutWaits(record: *const AccessRecord, names: *const NamesView): Frequency {
        if (record.loop_depth > 0) return .EachIteration;
        if (fid := record.functionId()) { if (names.isModuleBody(fid)) return .Once; }
        const pos_opt = record.location.toPosition();
        if (pos_opt == null) return .EachCall;
        let place = pos_opt.?;
        const ol_opt = names.outline(place.module);
        if (ol_opt == null) return .EachCall;
        const ol = ol_opt.?;
        let callers: usize = 0;
        while (callers < MAX_CALLERS_FOLLOWED) : (callers += 1) {
            switch (ol.runnerOf(place.offset)) {
                .TopLevel => { if (callers == 0) break; return .Once; },
                .RunsOnce => return .Once,
                .Callback cb => {
                    if (!_.callbacks_in_loops.contains(ScopeRef{ module: place.module, scope: cb.scope })) { return .EachIteration; }
                    place.offset = cb.call_at;
                },
                .OnlyCall off => {
                    if (_.only_calls_left.contains(Position{ module: place.module, offset: off })) break;
                    place.offset = off;
                },
                .Unknown => break,
            }
        }
        return .EachCall;
    }
}

/// What one record says about the places of others.
pub struct KnownPlaces {
    calls_of_unseen_parents: std.AutoHashMap(Position, void),
    classes_with_unseen_parent: std.AutoHashMap(ScopeRef, void), names_of_heirs: std.StringHashMap(void),
    calls_of_builtin_methods: std.AutoHashMap(Position, void),
    computed_calls_on_known_objects: std.AutoHashMap(Position, void), loops: KnownLoops,
    calls_of_unseen_code: std.AutoHashMap(Position, void),
    calls_on_exposed_objects: std.AutoHashMap(Position, void),
    stores_by_name: std.AutoHashMap(Position, TypeOriginReason?),
    changes_of_shapes: std.AutoHashMap(Position, ([]const u8)?),
    static fn init(allocator: std.mem.Allocator): KnownPlaces {
        return KnownPlaces{
            calls_of_unseen_parents: std.AutoHashMap(Position, void).init(allocator),
            classes_with_unseen_parent: std.AutoHashMap(ScopeRef, void).init(allocator),
            names_of_heirs: std.StringHashMap(void).init(allocator),
            calls_of_builtin_methods: std.AutoHashMap(Position, void).init(allocator),
            computed_calls_on_known_objects: std.AutoHashMap(Position, void).init(allocator),
            loops: KnownLoops.init(allocator),
            calls_of_unseen_code: std.AutoHashMap(Position, void).init(allocator),
            calls_on_exposed_objects: std.AutoHashMap(Position, void).init(allocator),
            stores_by_name: std.AutoHashMap(Position, TypeOriginReason?).init(allocator),
            changes_of_shapes: std.AutoHashMap(Position, ([]const u8)?).init(allocator),
        };
    }
    ~init() {
        _.calls_of_unseen_parents.deinit();
        _.classes_with_unseen_parent.deinit();
        _.names_of_heirs.deinit();
        _.calls_of_builtin_methods.deinit();
        _.computed_calls_on_known_objects.deinit();
        _.loops.~init();
        _.calls_of_unseen_code.deinit();
        _.calls_on_exposed_objects.deinit();
        _.stores_by_name.deinit();
        _.changes_of_shapes.deinit();
    }
    fn add(*_, slow: *const SlowRecord, names: *const NamesView)! {
        if (slow.module_origin == .Program) {
            const reason: TypeOriginReason? = if (o := slow.origin) o.reason else null;
            if ((slow.record.kind == .Call || slow.record.kind == .Construct) &&
                (reason == null || reason.? != .ManyFunctions))
            {
                if (pos := slow.position()) _.calls_of_unseen_code.put(pos, {})?;
            } else if (slow.record.kind == .Store && slow.record.cost == .ByName) {
                if (pos := slow.position()) _.stores_by_name.put(pos, reason)?;
            }
            let changes_shape = slow.record.kind == .Delete;
            if (!changes_shape && slow.record.kind == .Store) {
                if (cu := computedUseAt(slow.position(), names)) changes_shape = cu.eql(ComputedUse{ .Store = {} });
            }
            if (changes_shape && slow.record.cost == .ByName) {
                if (pos := slow.position()) {
                    const cls: ([]const u8)? = if (lid := slow.record.layoutId()) names.layoutName(lid) else null;
                    _.changes_of_shapes.put(pos, cls)?;
                }
            }
        }
        const orig_opt = slow.origin;
        const place_opt = slow.place(names);
        if (orig_opt == null || place_opt == null) return;
        const origin = orig_opt.?;
        const place = place_opt.?;
        const name = names.text(origin.name);
        if (origin.reason == .PropertyRead && std.mem.eql(u8, name, "__proto__")) {
            let is_written = false;
            if (mem := names.memberAt(place)) is_written = std.mem.eql(u8, mem.name, name);
            if (!is_written) {
                _.calls_of_unseen_parents.put(place, {})?;
                if (cls := classOf(place, names)) _.classes_with_unseen_parent.put(cls, {})?;
                if (slow.class_kind == .Call) {
                    if (fid := slow.record.functionId()) _.names_of_heirs.put(names.functionName(fid), {})?;
                }
            }
        } else if (origin.reason == .BuiltinProperty) {
            if (ol := names.outline(place.module)) {
                if (mem := ol.memberAt(place.offset)) {
                    _.calls_of_builtin_methods.put(Position{ module: place.module, offset: mem.name.start }, {})?;
                }
            }
        } else if (origin.reason == .ExposedObject) {
            if (access := slow.position()) {
                if (ol := names.outline(access.module)) {
                    if (mem := ol.memberAt(access.offset)) {
                        if (mem.is_called && !ol.isForeignCall(mem.name.start)) {
                            _.calls_on_exposed_objects.put(Position{ module: access.module, offset: mem.name.start }, {})?;
                        }
                    }
                }
            }
            if (cu := computedUseAt(place, names)) {
                switch (cu) {
                    .Call obj_off => {
                        if (pos := slow.position()) {
                            if (pos.eql(Position{ module: place.module, offset: obj_off })) {
                                _.computed_calls_on_known_objects.put(place, {})?;
                            }
                        }
                    },
                    else => {},
                }
            }
        }
    }
    fn isInHeir(place: Position?, names: *const NamesView): bool {
        if (p := place) { if (cls := classOf(p, names)) return _.classes_with_unseen_parent.contains(cls); }
        return false;
    }
}

/// What the engine's place of an exposed object says. It isn't always the line that is to blame.
fn exposureAt(place: Position?, known: *const KnownPlaces, names: *const NamesView): Exposure {
    if (p := place) {
        if (ol := names.outline(p.module)) {
            if (ol.isSeenByEval(p.offset)) return .SeenByEval;
            if (ol.isForeignCall(p.offset)) {
                const keeps_it = isMethodOfData(names.wordAt(p)) && !known.calls_of_unseen_code.contains(p);
                if (!keeps_it) return .PassedOn;
            }
        }
    }
    return .Unknown;
}
struct DepartureSortCtx {}
fn departureLess(_ctx: DepartureSortCtx, a: Departure, b: Departure): bool { return a.lessThan(b); }
struct PositionSortCtx {}
fn positionLess(_ctx: PositionSortCtx, a: Position, b: Position): bool { return a.lessThan(b); }
struct U32SortCtx {}
fn u32Less(_ctx: U32SortCtx, a: u32, b: u32): bool { return a < b; }
fn sortAndDedupDepartures(list: *std.array_list.Managed(Departure)) {
    if (list.items.len <= 1) return;
    std.sort.pdq(Departure, list.items, DepartureSortCtx{}, departureLess);
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (!list.items[r].eql(list.items[w - 1])) { list.items[w] = list.items[r]; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}
fn sortAndDedupPositions(list: *std.array_list.Managed(Position)) {
    if (list.items.len <= 1) return;
    std.sort.pdq(Position, list.items, PositionSortCtx{}, positionLess);
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (!list.items[r].eql(list.items[w - 1])) { list.items[w] = list.items[r]; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}
fn sortAndDedupU32(list: *std.array_list.Managed(u32)) {
    if (list.items.len <= 1) return;
    std.sort.pdq(u32, list.items, U32SortCtx{}, u32Less);
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) {
        if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    }
    list.shrinkRetainingCapacity(w);
}

/// Where the program gives its objects away.
pub struct HandoversIndex {
    allocator: std.mem.Allocator, by_type: std.StringHashMap(std.array_list.Managed(Departure)),
    types_by_field: std.StringHashMap(std.array_list.Managed([]const u8)),
    of_literals_by_field: std.StringHashMap(std.array_list.Managed(Departure)),
    of_arrays: std.AutoHashMap(Position, std.array_list.Managed(Departure)),
    calls_that_change_shapes: std.AutoHashMap(Position, void),
    static fn init(allocator: std.mem.Allocator, known: *const KnownPlaces, names: *const NamesView): HandoversIndex! {
        let types_of_fields = std.AutoHashMap(u32, std.array_list.Managed([]const u8)).init(allocator);
        defer {
            let it = types_of_fields.valueIterator();
            while (lst := it.next()) lst.deinit();
            types_of_fields.deinit();
        }
        let mi: usize = 0;
        while (mi < names.outlines.len) : (mi += 1) {
            if (ol := names.outlines[mi]) {
                if (names.moduleOrigin(@as(u32, @intCast(mi))) != .Program) continue;
                for (ft of ol.field_types) {
                    if (existing := types_of_fields.getPtr(ft.field_atom)) {
                        let same = existing.items.len == ft.name_offsets.len;
                        if (same) {
                            let k: usize = 0;
                            while (k < ft.name_offsets.len) : (k += 1) {
                                const w = names.wordAt(Position{ module: @as(u32, @intCast(mi)), offset: ft.name_offsets[k] });
                                if (!std.mem.eql(u8, existing.items[k], w)) { same = false; break; }
                            }
                        }
                        if (!same) existing.clearRetainingCapacity();
                    } else {
                        let lst = std.array_list.Managed([]const u8).init(allocator);
                        errdefer lst.deinit();
                        for (off of ft.name_offsets) {
                            lst.append(names.wordAt(Position{ module: @as(u32, @intCast(mi)), offset: off }))?;
                        }
                        types_of_fields.put(ft.field_atom, move lst)?;
                    }
                }
            }
        }
        let hi = HandoversIndex{
            allocator: allocator,
            by_type: std.StringHashMap(std.array_list.Managed(Departure)).init(allocator),
            types_by_field: std.StringHashMap(std.array_list.Managed([]const u8)).init(allocator),
            of_literals_by_field: std.StringHashMap(std.array_list.Managed(Departure)).init(allocator),
            of_arrays: std.AutoHashMap(Position, std.array_list.Managed(Departure)).init(allocator),
            calls_that_change_shapes: std.AutoHashMap(Position, void).init(allocator),
        };
        errdefer hi.~init();
        mi = 0;
        while (mi < names.outlines.len) : (mi += 1) {
            if (ol := names.outlines[mi]) {
                const mod_id = @as(u32, @intCast(mi));
                if (names.moduleOrigin(mod_id) != .Program) continue;
                for (c_off of ol.handovers_ptr.calls_that_change_shapes.items) {
                    hi.calls_that_change_shapes.put(Position{ module: mod_id, offset: c_off }, {})?;
                }
                let of_literals = std.AutoHashMap(u32, std.array_list.Managed(Departure)).init(allocator);
                defer {
                    let it = of_literals.valueIterator();
                    while (lst := it.next()) lst.deinit();
                    of_literals.deinit();
                }
                for (ho of ol.handovers_ptr.handovers.items) {
                    const op_mod = ho.to.module_of_operation ?? mod_id;
                    const operation = Position{ module: op_mod, offset: ho.to.operation_at };
                    if (known.calls_on_exposed_objects.contains(operation)) continue;
                    let kind = ho.to.kind;
                    if (known.calls_of_unseen_code.contains(operation)) {
                        kind = .Call;
                    } else if (kind == .Call) {
                        continue;
                    } else if (kind == .Store) {
                        if (st_reason := known.stores_by_name.get(operation)) {
                            if (r := st_reason) {
                                if (r == .ComputedName) {
                                    kind = .StoreByKey;
                                } else {
                                    let is_lit = false;
                                    if (rd := readingAt(operation, names)) is_lit = (rd.source_kind == .ObjectLiteral);
                                    if (is_lit) continue;
                                    kind = .Store;
                                }
                            } else {
                                let is_lit = false;
                                if (rd := readingAt(operation, names)) is_lit = (rd.source_kind == .ObjectLiteral);
                                if (is_lit) continue;
                                kind = .Store;
                            }
                        } else { continue; }
                    }
                    const dep = Departure{
                        kind: kind,
                        value: Position{ module: mod_id, offset: ho.at },
                        operation: operation,
                        is_behind_relay: ho.to.is_behind_relay,
                    };
                    switch (ho.subject) {
                        .TypeNamedAt name_off => {
                            const w = names.wordAt(Position{ module: mod_id, offset: name_off });
                            appendStrDep(allocator, *hi.by_type, w, dep)?;
                        },
                        .Field atom => {
                            if (tlist := types_of_fields.get(atom.raw)) {
                                for (tname of tlist.items) appendStrDep(allocator, *hi.by_type, tname, dep)?;
                            }
                        },
                        .ObjectLiteralAt start_off => {
                            if (existing := of_literals.getPtr(start_off)) {
                                existing.append(dep)?;
                            } else {
                                let lst = std.array_list.Managed(Departure).init(allocator);
                                errdefer lst.deinit();
                                lst.append(dep)?;
                                of_literals.put(start_off, move lst)?;
                            }
                        },
                        .ArrayLiteralAt start_off => {
                            const key = Position{ module: mod_id, offset: start_off };
                            if (existing := hi.of_arrays.getPtr(key)) {
                                existing.append(dep)?;
                            } else {
                                let lst = std.array_list.Managed(Departure).init(allocator);
                                errdefer lst.deinit();
                                lst.append(dep)?;
                                hi.of_arrays.put(key, move lst)?;
                            }
                        },
                    }
                }
                let lit_it = of_literals.iterator();
                while (entry := lit_it.next()) {
                    let deps = entry.value_ptr;
                    std.sort.pdq(Departure, deps.items, DepartureSortCtx{}, departureLess);
                    if (deps.items.len > MAX_LISTED_USES) deps.shrinkRetainingCapacity(MAX_LISTED_USES);
                    const fslice = ol.handovers_ptr.fieldsOfLiteralSlice(entry.key_ptr.*);
                    for (fp of fslice) {
                        const fw = names.wordAt(Position{ module: mod_id, offset: fp.second });
                        for (d of deps.items) appendStrDep(allocator, *hi.of_literals_by_field, fw, d)?;
                    }
                }
            }
        }
        mi = 0;
        while (mi < names.outlines.len) : (mi += 1) {
            if (ol := names.outlines[mi]) {
                const mod_id = @as(u32, @intCast(mi));
                if (names.moduleOrigin(mod_id) != .Program) continue;
                for (pair of ol.handovers_ptr.fields_of_types.items) {
                    const holder_w = names.wordAt(Position{ module: mod_id, offset: pair.first });
                    if (hi.by_type.contains(holder_w)) {
                        const field_w = names.wordAt(Position{ module: mod_id, offset: pair.second });
                        if (existing := hi.types_by_field.getPtr(field_w)) {
                            existing.append(holder_w)?;
                        } else {
                            let lst = std.array_list.Managed([]const u8).init(allocator);
                            errdefer lst.deinit();
                            lst.append(holder_w)?;
                            hi.types_by_field.put(field_w, move lst)?;
                        }
                    }
                }
            }
        }
        dedupMapDepartures(allocator, *hi.by_type)?;
        dedupMapDepartures(allocator, *hi.of_literals_by_field)?;
        return move hi;
    }
    ~init() {
        let it1 = _.by_type.valueIterator();
        while (lst := it1.next()) lst.deinit();
        _.by_type.deinit();
        let it2 = _.types_by_field.valueIterator();
        while (lst := it2.next()) lst.deinit();
        _.types_by_field.deinit();
        let it3 = _.of_literals_by_field.valueIterator();
        while (lst := it3.next()) lst.deinit();
        _.of_literals_by_field.deinit();
        let it4 = _.of_arrays.valueIterator();
        while (lst := it4.next()) lst.deinit();
        _.of_arrays.deinit();
        _.calls_that_change_shapes.deinit();
    }
    fn ofObjects(cls: []const u8, access: Position, names: *const NamesView): ([]const Departure)? {
        if (cls.len > 0) { if (lst := _.by_type.get(cls)) return lst.items; return null; }
        if (mem := names.memberAt(access)) {
            if (tlist := _.types_by_field.get(mem.name)) {
                if (tlist.items.len == 1) { if (lst := _.by_type.get(tlist.items[0])) return lst.items; }
                return null;
            }
            if (lst := _.of_literals_by_field.get(mem.name)) return lst.items;
        }
        return null;
    }
    fn place(slow: *SlowRecord, known: *const KnownPlaces, names: *const NamesView) {
        const acc_opt = slow.position();
        if (acc_opt == null) return;
        const access = acc_opt.?;
        let name_range = TextRange{ offset: 0, length: 0 };
        let handovers: []const Departure = &[];
        if (orig := slow.origin) {
            if (orig.reason == .ExposedObject) {
                const name = names.text(orig.name);
                const pl = placeOf(&orig, names);
                const cu_pos = pl ?? access;
                const is_to_move = exposureAt(pl, known, names) == .Unknown &&
                    computedUseAt(cu_pos, names) == null &&
                    loadAt(pl, names) == null &&
                    !known.names_of_heirs.contains(name);
                if (!is_to_move) return;
                const ho_opt = _.ofObjects(name, access, names);
                if (ho_opt == null) return;
                name_range = orig.name;
                handovers = ho_opt.?;
            } else if (isResultOfDecorators(&orig) || slow.isOnExposedThis(names)) {
                const pl_opt = placeOf(&orig, names);
                if (pl_opt == null) return;
                const pl = pl_opt.?;
                const ol_opt = names.outline(pl.module);
                if (ol_opt == null) return;
                const off_opt = ol_opt.?.nameOfClassAt(pl.offset);
                if (off_opt == null) return;
                const w = names.wordAt(Position{ module: pl.module, offset: off_opt.? });
                const lst_opt = _.by_type.get(w);
                if (lst_opt == null) return;
                const all = lst_opt.?.items;
                let dec_end: usize = 0;
                while (dec_end < all.len && all[dec_end].kind == .Decorator) : (dec_end += 1) {}
                name_range = orig.name;
                handovers = all[0..dec_end];
            } else { return; }
        } else if (slow.record.level == .Proven) {
            const lid_opt = slow.record.layoutId();
            if (lid_opt == null) return;
            const nr_opt = names.rangeOfLayoutName(lid_opt.?);
            if (nr_opt == null) return;
            const nr = nr_opt.?;
            const ho_opt = _.ofObjects(names.text(nr), access, names);
            if (ho_opt == null) return;
            const all = ho_opt.?;
            let cast_end: usize = 0;
            while (cast_end < all.len && @intFromEnum(all[cast_end].kind) <= @intFromEnum(HandoverKind.Cast)) : (cast_end += 1) {}
            name_range = nr;
            handovers = all[0..cast_end];
        } else { return; }
        if (handovers.len == 0) return;
        const first = handovers[0];
        if (first.kind == .Decorator) {
            slow.origin = originAt(first.value, .ExposedObject);
        } else if (first.kind == .StoreByKey) {
            slow.origin = originAt(first.operation, .ComputedName);
        } else {
            let rec = originAt(first.value, .ExposedObject);
            rec.name = name_range;
            slow.origin = rec;
        }
        slow.handovers_slice = handovers;
    }
    /// The engine names one of the places that have the same effect.
    fn placesLike(
        allocator: std.mem.Allocator,
        slow: *const SlowRecord,
        known: *const KnownPlaces,
        names: *const NamesView,
    ): std.array_list.Managed(Position)! {
        let places = std.array_list.Managed(Position).init(allocator);
        errdefer places.deinit();
        if (slow.handovers_slice.len > 0) {
            const first = slow.handovers_slice[0];
            const first_exp = first.exposure();
            let seen = std.AutoHashMap(Position, void).init(allocator);
            defer seen.deinit();
            seen.put(first.value, {})?;
            let i: usize = 1;
            while (i < slow.handovers_slice.len) : (i += 1) {
                const it = slow.handovers_slice[i];
                if (it.kind != .Decorator && it.exposure() == first_exp && !seen.contains(it.value)) {
                    seen.put(it.value, {})?;
                    places.append(it.value)?;
                }
            }
        } else if (orig := slow.origin) {
            if (pl := placeOf(&orig, names)) {
                if (acc := slow.position()) {
                    const cls = names.text(orig.name);
                    const empty_deps: [0]Departure = undefined;
                    const deps: []const Departure = _.ofObjects(cls, acc, names) ?? empty_deps[0..0];
                    if (orig.reason == .ExposedObject) {
                        const exp = slow.exposure(known, names);
                        for (it of deps) { if (!it.operation.eql(pl) && it.exposure() == exp) places.append(it.value)?; }
                    } else if (orig.reason == .ChangedShape) {
                        let may_be_any = cls.len == 0;
                        if (found := known.changes_of_shapes.get(pl)) may_be_any = (found == null);
                        let cit = known.changes_of_shapes.iterator();
                        while (entry := cit.next()) {
                            const other = entry.value_ptr.*;
                            const is_like = if (o := other) (cls.len > 0 && std.mem.eql(u8, o, cls)) else may_be_any;
                            if (is_like && !entry.key_ptr.eql(pl)) places.append(entry.key_ptr.*)?;
                        }
                        if (may_be_any) {
                            let kit = _.calls_that_change_shapes.keyIterator();
                            while (kp := kit.next()) { if (!kp.eql(pl)) places.append(kp.*)?; }
                        }
                        for (it of deps) {
                            if (!it.operation.eql(pl) && _.calls_that_change_shapes.contains(it.operation)) {
                                places.append(it.operation)?;
                            }
                        }
                    }
                    sortAndDedupPositions(*places);
                }
            }
        }
        return move places;
    }
}
fn appendStrDep(allocator: std.mem.Allocator, map: *std.StringHashMap(std.array_list.Managed(Departure)), key: []const u8, dep: Departure)! {
    if (existing := map.getPtr(key)) {
        existing.append(dep)?;
    } else {
        let lst = std.array_list.Managed(Departure).init(allocator);
        errdefer lst.deinit();
        lst.append(dep)?;
        map.put(key, move lst)?;
    }
}
fn dedupMapDepartures(allocator: std.mem.Allocator, map: *std.StringHashMap(std.array_list.Managed(Departure)))! {
    let it = map.valueIterator();
    while (deps := it.next()) {
        let direct = std.AutoHashMap(Position, void).init(allocator);
        defer direct.deinit();
        for (d of deps.items) {
            if (!d.is_behind_relay) direct.put(d.operation, {})?;
        }
        let w: usize = 0;
        for (d of deps.items) {
            if (!d.is_behind_relay || !direct.contains(d.operation)) { deps.items[w] = d; w += 1; }
        }
        deps.shrinkRetainingCapacity(w);
        sortAndDedupDepartures(deps);
    }
}

/// What an exposed object or array holds is unknown for the same reason, which the engine doesn't say.
pub struct ReadsOfExposedObjects {
    by_read: std.AutoHashMap(Position, SlowRecord), by_place: std.AutoHashMap(Position, SlowRecord),
    static fn init(allocator: std.mem.Allocator): ReadsOfExposedObjects {
        return ReadsOfExposedObjects{
            by_read: std.AutoHashMap(Position, SlowRecord).init(allocator),
            by_place: std.AutoHashMap(Position, SlowRecord).init(allocator),
        };
    }
    ~init() { _.by_read.deinit(); _.by_place.deinit(); }
    fn add(*_, slow: *const SlowRecord, known: *const KnownPlaces, names: *const NamesView)! {
        if (orig := slow.origin) {
            if (orig.reason != .ChangedShape && orig.reason != .ExposedObject) return;
            if (pl := placeOf(&orig, names)) {
                if (slow.record.kind == .Read &&
                    names.moduleOrigin(pl.module) == .Program &&
                    (orig.reason == .ChangedShape || slow.exposure(known, names) != .Unknown))
                {
                    if (pos := slow.position()) {
                        _.by_read.put(pos, slow.*)?;
                        if (!_.by_place.contains(pl)) _.by_place.put(pl, slow.*)?;
                    }
                }
            }
        }
    }
    fn adopt(slow: *SlowRecord, handovers: *const HandoversIndex, names: *const NamesView) {
        const orig_opt = slow.origin;
        if (orig_opt == null) return;
        const orig = orig_opt.?;
        const pl_opt = placeOf(&orig, names);
        if (pl_opt == null) return;
        const pl = pl_opt.?;
        let found: SlowRecord? = null;
        if (orig.reason == .PropertyRead) {
            found = _.by_read.get(pl);
        } else if (orig.reason == .BuiltinResult) {
            if (bid := builtinOf(orig.builtin)) {
                if (bid == .ArrayPrototypeValues) {
                    if (rd := readingAt(pl, names)) {
                        if (deps := handovers.of_arrays.get(Position{ module: pl.module, offset: rd.source.start })) {
                            for (d of deps.items) {
                                if (r := _.by_place.get(d.value)) { found = r; break; }
                                if (r := _.by_place.get(d.operation)) { found = r; break; }
                            }
                        }
                    }
                }
            }
        }
        if (read := found) {
            slow.origin = read.origin;
            slow.handovers_slice = read.handovers_slice;
            slow.is_consequence = true;
        }
    }
}
pub struct Wording {
    message_prefix: []const u8, fix: []const u8,
    fn formatMessage(allocator: std.mem.Allocator, name: []const u8): std.array_list.Managed(u8)! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.message_prefix)?;
        if (name.len > 0) { out.append(' ')?; out.appendSlice(name)?; }
        return move out;
    }
}
pub const WORDING_OF_ACCESSOR_IN_LITERAL: Wording = Wording{
    message_prefix: "Accessor in object literal changes shape",
    fix: "Use a plain data property instead of a getter or setter in the object literal",
};
pub const WORDING_OF_SHARED_TYPE: Wording = Wording{
    message_prefix: "Type is shared with code outside the compiler's view",
    fix: "Keep an internal type separate from values parsed or cast from outside",
};
pub const FIX_WHERE_OBJECTS_ARE_PASSED_ON: []const u8 = "Pass a plain copy or only the fields needed instead of exposing the object";
pub const FIX_WHERE_EVAL_SEES_OBJECTS: []const u8 = "Remove eval() or avoid referencing this object in the same scope";
pub const FIX_FOR_MAP_OF_UNKNOWN_LIST: []const u8 = "Convert the input array before calling map()";

pub fn saysMoreThanCause(reason: TypeOriginReason): bool { return reason != .Unknown; }
pub fn comesFromOutside(topic: Topic): bool {
    return switch (topic) {
        .DataFile, .DynamicImport => true,
        .Origin r => r == .PropertyRead || r == .CallResult || r == .BuiltinResult || r == .OutsideCaller || r == .OtherValue,
        else => false,
    };
}
pub fn isOptional(topic: Topic): bool {
    return switch (topic) { .Origin r => r == .CheckedElement || r == .CheckedResult || r == .ManyShapes, .BoundFunction => true, else => false, };
}
pub fn causeCode(c: UnprovenCause): []const u8 {
    return switch (c) {
        .Unknown => "unknown",
        .UnknownCallee => "unknown-callee",
        .UnknownObject => "unknown-object",
        .Untracked => "untracked",
        .Dynamic => "dynamic",
        .Other => "other",
    };
}
pub fn originCode(r: TypeOriginReason): []const u8 {
    return switch (r) {
        .Unknown => "",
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
    };
}
pub fn topicCode(topic: Topic): []const u8 {
    return switch (topic) {
        .Cause c => causeCode(c),
        .Origin r => originCode(r),
        .DataFile => "data-file",
        .Decorator => "decorator",
        .CommonJsExports => "commonjs-exports",
        .Inheritance => "inheritance",
        .DynamicImport => "dynamic-import",
        .BoundFunction => "bound-function",
    };
}
pub fn topicWording(topic: Topic): Wording {
    return switch (topic) {
        .DataFile => Wording{ message_prefix: "Value comes from a data file", fix: "Copy the fields you need into a typed object once" },
        .Decorator => Wording{ message_prefix: "Class is modified by a decorator", fix: "Avoid mutating the class shape inside the decorator" },
        .CommonJsExports => Wording{ message_prefix: "CommonJS exports can be mutated externally", fix: "Use ES module exports instead of module.exports" },
        .Inheritance => Wording{ message_prefix: "Class extends a dynamic or unseen base class", fix: "Extend a statically known class or use composition" },
        .DynamicImport => Wording{ message_prefix: "Value comes from a dynamic import", fix: "Use a static import when the module path is known" },
        .BoundFunction => Wording{ message_prefix: "Function created with .bind()", fix: "Use an arrow function instead of .bind()" },
        .Origin r => switch (r) {
            .ComputedName => Wording{ message_prefix: "Dynamic property key", fix: "Use a Map or fixed property names" },
            .ExposedObject => Wording{ message_prefix: "Object escapes to unseen code", fix: "Keep the object local or pass only needed fields" },
            .ChangedShape => Wording{ message_prefix: "Object shape changes dynamically", fix: "Initialize all fields in the constructor or literal" },
            .CaughtException => Wording{ message_prefix: "Value comes from a caught exception", fix: "Narrow the error with instanceof before reading fields" },
            .ManyShapes => Wording{ message_prefix: "Value can have several different object shapes", fix: "Use a consistent object shape across branches" },
            else => Wording{ message_prefix: "Type could not be narrowed statically", fix: "Add a narrower type or copy into a typed object" },
        },
        .Cause c => switch (c) {
            .Unknown => Wording{ message_prefix: "Compiler did not record a cause", fix: "Report this at https://github.com/oven-sh/bun/issues" },
            .UnknownCallee => Wording{ message_prefix: "Callee function is not statically known", fix: "Call a statically known function directly" },
            .UnknownObject => Wording{ message_prefix: "Object type is unknown here", fix: "Narrow or copy the object into a known shape" },
            else => Wording{ message_prefix: "Value type is not tracked here", fix: "Narrow the value type before using it" },
        },
    };
}
pub fn fixForOperand(topic: Topic): ([]const u8)? {
    return switch (topic) { .Cause c => if (c == .Untracked) "Convert the operand to a number or string once before the loop" else null, else => null, };
}
pub fn entryPointSentence(reason: TypeOriginReason): []const u8 {
    return switch (reason) {
        .PropertyRead => "The value enters from this property read",
        .CallResult => "The value enters from this function call",
        .BuiltinResult => "The value enters from this built-in call",
        else => "The value enters here",
    };
}
pub fn operationSubject(kind: AccessKind): []const u8 {
    return switch (kind) {
        .Read => "Property read",
        .Store => "Property write",
        .Define => "Property definition",
        .Has => "Property check",
        .Delete => "Property delete",
        .Call => "Call",
        .Construct => "Construction",
        .Iteration => "Iteration",
        .Spread => "Spread",
        else => "Operation",
    };
}
pub fn extraWork(kind: AccessKind, cost: AccessCost): []const u8 {
    if (cost == .TestsSlot) return "checks the slot";
    if (cost == .TestsReceiver) return "checks the receiver";
    return switch (kind) { .Call, .Construct => "dispatches dynamically", .Iteration, .Spread => "uses generic iteration", else => "looks up by name", };
}
pub fn topicOf(cause: *const Cause, known: *const KnownPlaces, names: *const NamesView): Topic {
    if (cause.origin == null) return Topic{ .Cause = cause.cause };
    const origin = cause.origin.?;
    const name = names.text(origin.name);
    const place = placeOf(&origin, names);
    if (p := place) {
        if (ol := names.outline(p.module)) {
            if (ol.isData()) return Topic{ .DataFile = {} };
        }
    }
    if (cause.exposure == .Decorated) return Topic{ .Decorator = {} };
    const in_unseen_parents = if (p := place) known.calls_of_unseen_parents.contains(p) else false;
    const in_builtin_methods = if (p := place) known.calls_of_builtin_methods.contains(p) else false;
    const in_computed_calls = if (p := place) known.computed_calls_on_known_objects.contains(p) else false;
    const is_in_heir = known.isInHeir(place, names);
    const is_on_global = if (rd := readingAt(place, names)) rd.source_kind == .Global else false;
    switch (origin.reason) {
        .ExposedVariable => {
            if (std.mem.eql(u8, name, "exports")) {
                if (p := place) { if (p.offset == 0) return Topic{ .CommonJsExports = {} }; }
            }
            if (ld := loadAt(place, names)) {
                if (ld == .BuiltinModule) return Topic{ .Origin = .BuiltinProperty };
            }
        },
        .CallResult => {
            if (in_unseen_parents) return Topic{ .Inheritance = {} };
            if (p := place) { if (names.isWrittenAt("super", p)) return Topic{ .Inheritance = {} }; }
            if (origin.entry.toPosition() != null) return Topic{ .Origin = .OtherValue };
        },
        .OtherFunction => {
            if (in_unseen_parents) return Topic{ .Inheritance = {} };
            if (p := place) {
                if (ol := names.outline(p.module)) {
                    if (ol.isMethod(p.offset) && is_in_heir) return Topic{ .Inheritance = {} };
                }
            }
        },
        .PropertyRead => {
            if (in_unseen_parents) return Topic{ .Inheritance = {} };
            if (ld := loadAt(place, names)) {
                return switch (ld) {
                    .BuiltinModule => Topic{ .Origin = .BuiltinProperty },
                    .DataFile => Topic{ .DataFile = {} },
                    .OtherModule => Topic{ .DynamicImport = {} },
                };
            }
            if (std.mem.eql(u8, name, "value")) {
                let is_written = false;
                if (p := place) {
                    if (mem := names.memberAt(p)) { if (std.mem.eql(u8, mem.name, name)) is_written = true; }
                    if (!is_written && names.isWrittenAt(name, p) && loopHeadAt(place, names) == null) is_written = true;
                }
                if (!is_written) return Topic{ .Cause = .UnknownObject };
            }
            if (origin.entry.toPosition() != null) return Topic{ .Origin = .OtherValue };
        },
        .OtherValue => {
            if (p := place) { if (names.isWrittenAt("this", p) && is_in_heir) return Topic{ .Inheritance = {} }; }
            if (ld := loadAt(place, names)) {
                return switch (ld) {
                    .BuiltinModule => Topic{ .Origin = .BuiltinProperty },
                    .DataFile => Topic{ .DataFile = {} },
                    .OtherModule => Topic{ .DynamicImport = {} },
                };
            }
            if (place == null) return Topic{ .Cause = cause.cause };
        },
        .ExposedObject => {
            if (name.len > 0 && known.names_of_heirs.contains(name)) return Topic{ .Inheritance = {} };
            if (ld := loadAt(place, names)) {
                return switch (ld) {
                    .BuiltinModule => Topic{ .Origin = .BuiltinProperty },
                    .DataFile => Topic{ .DataFile = {} },
                    .OtherModule => Topic{ .DynamicImport = {} },
                };
            }
            if (cu := computedUseAt(cause.position, names)) {
                if (cu.eql(ComputedUse{ .Delete = {} }) || cu.eql(ComputedUse{ .Store = {} })) return Topic{ .Origin = .ComputedName };
            }
            if (in_computed_calls) return Topic{ .Origin = .ComputedName };
        },
        .ManyFunctions => {
            if (in_builtin_methods || is_on_global) return Topic{ .Cause = .UnknownCallee };
        },
        .BuiltinProperty => {
            if (lh := loopHeadAt(cause.position, names)) {
                if (lh == .OverVariableAgain) return Topic{ .Cause = .UnknownObject };
            }
        },
        .ChangedShape => {
            if (cu := computedUseAt(cause.position, names)) {
                if (cu.eql(ComputedUse{ .Delete = {} })) return Topic{ .Origin = .ComputedName };
            }
            if (in_computed_calls) return Topic{ .Origin = .ComputedName };
        },
        .BuiltinResult => {
            if (origin.entry.toPosition() != null) return Topic{ .Origin = .OtherValue };
            if (constructorOf(cause.origin) != null) return Topic{ .Origin = .OtherBuiltin };
        },
        else => {},
    }
    return Topic{ .Origin = origin.reason };
}
fn findsMethod(operation: *const SlowOperation, topic: Topic, names: *const NamesView): bool {
    if (operation.is(.Call)) return true;
    if (!operation.isLookup()) return false;
    const pos = operation.position();
    if (lh := loopHeadAt(pos, names)) {
        const is_bi = switch (topic) { .Origin r => r == .BuiltinProperty || r == .OtherBuiltin, else => false };
        if (lh == .Awaits || is_bi) return true;
    }
    if (p := pos) {
        if (mem := names.memberAt(p)) {
            const on_this = names.isWrittenAt("this", p);
            if (mem.is_called && (!comesFromOutside(topic) || !isMethodOfData(mem.name) || on_this)) return true;
        }
    }
    return false;
}
struct PaceShare {
    pace: Pace, share: Share,
}
fn paceAndShare(operation: *const SlowOperation, cause: *const Cause, names: *const NamesView): PaceShare? {
    const rd_opt = operation.reading(names);
    const pos_opt = operation.position();
    if (rd_opt == null || pos_opt == null) return null;
    const reading = rd_opt.?;
    const pos = pos_opt.?;
    let place: Position? = null;
    if (orig := cause.origin) place = placeOf(&orig, names);
    let nearby: u32? = null;
    if (pl := place) { if (pl.module == pos.module) nearby = pl.offset; }
    const has_unseen_caller = cause.topic.eql(Topic{ .Origin = .OutsideCaller });
    const depth = operation.record.loop_depth;
    if (cb := reading.in_callback) {
        if (has_unseen_caller && nearby != null && nearby.? == cb.call_at) {
            return PaceShare{ pace: cb.paces.atDepth(depth), share: Share{ .All = {} } };
        }
    }
    if (nl := reading.in_new_list) {
        if (off := nearby) {
            if (nl.call_range.contains(off) && (reading.source_kind == .Argument || !reading.source.contains(off))) {
                return PaceShare{ pace: nl.paces.atDepth(depth), share: Share{ .ManyAmongOthers = {} } };
            }
        }
    }
    const ol_opt = names.outline(pos.module);
    if (ol_opt == null) return null;
    const outline = ol_opt.?;
    let share: Share = Share{ .Unknown = {} };
    if (reading.source_kind == .Import && cause.topic.eql(Topic{ .DataFile = {} })) {
        share = Share{ .All = {} };
    } else if (reading.source_kind == .ArgumentOfCallback && (has_unseen_caller || place == null)) {
        share = Share{ .All = {} };
    } else if (reading.source_kind == .Argument && has_unseen_caller) {
        let in_exposed = if (off := nearby) reading.source.contains(off) else false;
        if (!in_exposed) {
            if (fid := operation.record.functionId()) {
                const fname = names.functionName(fid);
                if (fname.len > 0) {
                    if (orig := cause.origin) { if (std.mem.eql(u8, names.text(orig.name), fname)) in_exposed = true; }
                }
            }
        }
        share = if (in_exposed) Share{ .All = {} } else Share{ .Unknown = {} };
    } else if (reading.source_kind == .Argument || reading.source_kind == .Import || reading.source_kind == .Unknown || nearby == null) {
        share = Share{ .Unknown = {} };
    } else {
        const off = nearby.?;
        if (outline.loopHeadAt(off) != null) {
            let is_from_step = false;
            if (r2 := outline.readingAt(off)) is_from_step = r2.source.eql(reading.source);
            share = if (is_from_step && !outline.fillsSourceOf(&reading)) Share{ .All = {} } else Share{ .Unknown = {} };
        } else { share = outline.shareOf(off, &reading); }
    }
    return PaceShare{ pace: reading.paces.atDepth(depth), share: share };
}
fn isPlainData(operation: *const SlowOperation, cause: *const Cause, names: *const NamesView): bool {
    if (cause.topic.eql(Topic{ .DataFile = {} })) return true;
    if (p := cause.position) {
        if (ol := names.outline(p.module)) { if (ol.makesData(p.offset)) return true; }
    }
    if (rd := operation.reading(names)) return rd.source_kind == .Data;
    return false;
}
fn isInCallback(operation: *const SlowOperation, call: Position?, names: *const NamesView): bool {
    if (operation.record.loop_depth != 0) return false;
    if (pos := operation.position()) {
        if (ol := names.outline(pos.module)) {
            switch (ol.runnerOf(pos.offset)) {
                .Callback cb => { if (c := call) return c.module == pos.module && c.offset == cb.call_at; return true; },
                else => {},
            }
        }
    }
    return false;
}
fn isMadeBeside(operation: *const SlowOperation, place: Position?, names: *const NamesView): bool {
    if (sc := operation.scope) {
        if (p := place) {
            if (p.module == sc.module) { if (ol := names.outline(p.module)) return ol.isInScope(p.offset, sc.scope); }
        }
    }
    return false;
}
fn handlesData(operation: *const SlowOperation, names: *const NamesView): bool {
    if (!operation.finds_method) return true;
    if (loopHeadAt(operation.position(), names) != null) return true;
    if (operation.is(.Call)) { if (pos := operation.position()) return isMethodOfData(names.wordAt(pos)); }
    return false;
}
struct PathKey { module: u32, path: u64 }
struct OpContextKey { fn_word: u32, has_scope: bool, scope_mod: u32, scope_id: u32 }
struct FreqOpContextKey { freq: u8, fn_word: u32, has_scope: bool, scope_mod: u32, scope_id: u32 }
fn opContextKey(op: *const SlowOperation): OpContextKey {
    return OpContextKey{
        fn_word: op.record.function_word,
        has_scope: op.scope != null,
        scope_mod: if (sc := op.scope) sc.module else 0,
        scope_id: if (sc := op.scope) sc.scope else 0,
    };
}
fn freqOpContextKey(op: *const SlowOperation): FreqOpContextKey {
    return FreqOpContextKey{
        freq: @intFromEnum(op.frequency),
        fn_word: op.record.function_word,
        has_scope: op.scope != null,
        scope_mod: if (sc := op.scope) sc.module else 0,
        scope_id: if (sc := op.scope) sc.scope else 0,
    };
}
fn countVisits(allocator: std.mem.Allocator, cause: *Cause, names: *const NamesView)! {
    let is_data = true;
    for (op of cause.affected.items) {
        if (!handlesData(&op, names)) { is_data = false; break; }
    }
    const is_result = !cause.topic.eql(Topic{ .Origin = .PropertyRead });
    const has_unseen_caller = cause.topic.eql(Topic{ .Origin = .OutsideCaller });
    let taken = std.AutoHashMap(PathKey, void).init(allocator);
    defer taken.deinit();
    let taken_twice = std.AutoHashMap(PathKey, void).init(allocator);
    defer taken_twice.deinit();
    for (op of cause.affected.items) {
        if (!op.isAccessThatAddsUp()) continue;
        if (pos := op.position()) {
            if (rd := op.reading(names)) {
                const pk = PathKey{ module: pos.module, path: rd.path };
                if (taken.contains(pk)) { taken_twice.put(pk, {})?; } else { taken.put(pk, {})?; }
            }
        }
    }
    let idx: usize = 0;
    while (idx < cause.affected.items.len) : (idx += 1) {
        const op = cause.affected.items[idx];
        const ps = paceAndShare(&op, cause, names) ?? PaceShare{ pace: .Unknown, share: Share{ .Unknown = {} } };
        const stays = switch (ps.pace) {
            .EachPass => is_data,
            .EachPassAmongCalls => is_data && isPlainData(&op, cause, names),
            .EachCall => is_data && !op.is_in_loop && isPlainData(&op, cause, names),
            .Once, .Unknown => false,
        };
        const is_new = is_result && isMadeBeside(&op, cause.position, names);
        let is_alone = true;
        if (pos := op.position()) {
            if (rd := op.reading(names)) {
                if (taken_twice.contains(PathKey{ module: pos.module, path: rd.path })) is_alone = false;
            }
        }
        let is_copy = false;
        if (op.is(.PropertyAccess)) {
            if (pos := op.position()) { if (ol := names.outline(pos.module)) is_copy = ol.isCopied(pos.offset); }
        }
        const is_one_or_only = switch (ps.share) { .OneAmongOthers, .OnlyTheList => true, else => false };
        const is_all = switch (ps.share) { .All => true, else => false };
        const is_many_among = switch (ps.share) { .ManyAmongOthers => true, else => false };
        let visits: Visits = .Unknown;
        if (!handlesData(&op, names)) {
            visits = .Unknown;
        } else if (stays && !is_new) {
            visits = .Many;
        } else if (is_one_or_only && !op.hasOtherCauses()) {
            visits = .Many;
        } else if (ps.pace == .EachPassAmongCalls && is_all && !is_new) {
            visits = .ManyUnlessChanged;
        } else if (ps.pace == .Once && is_all && is_alone) {
            visits = .One;
        } else if ((ps.pace == .Once || ps.pace == .Unknown) && is_copy) { visits = .One; }
        const has_to_copy_often = (ps.pace == .Once && is_all) || is_many_among || (has_unseen_caller && isInCallback(&op, cause.position, names));
        cause.affected.items[idx].visits = visits;
        cause.affected.items[idx].share = ps.share;
        cause.affected.items[idx].may_remain = switch (visits) {
            .Many => false,
            .One, .ManyUnlessChanged => true,
            .Unknown => op.may_remain || has_to_copy_often,
        };
    }
    let with_repeated_lookup = std.AutoHashMap(OpContextKey, void).init(allocator);
    defer with_repeated_lookup.deinit();
    for (op of cause.affected.items) {
        if (op.isLookup() && op.visits != .One) with_repeated_lookup.put(opContextKey(&op), {})?;
    }
    for (*op of cause.affected.items) {
        if (op.is(.Operator) && op.may_remain && !with_repeated_lookup.contains(opContextKey(op))) { op.visits = .One; }
    }
    let has_non_one = false;
    for (op of cause.affected.items) {
        if (op.addsUp() && op.visits != .One) { has_non_one = true; break; }
    }
    if (has_non_one) {
        let w: usize = 0;
        for (op of cause.affected.items) {
            if (op.visits != .One) { cause.affected.items[w] = op; w += 1; }
        }
        cause.affected.shrinkRetainingCapacity(w);
    }
}
fn markFirstReads(allocator: std.mem.Allocator, cause: *Cause, names: *const NamesView)! {
    let with_lookup = std.AutoHashMap(FreqOpContextKey, void).init(allocator);
    defer with_lookup.deinit();
    let with_step = std.AutoHashMap(FreqOpContextKey, void).init(allocator);
    defer with_step.deinit();
    let chains_with_lookup = std.AutoHashMap(Position, void).init(allocator);
    defer chains_with_lookup.deinit();
    for (op of cause.affected.items) {
        if (!op.isLookup()) continue;
        const key = freqOpContextKey(&op);
        with_lookup.put(key, {})?;
        if (loopHeadAt(op.position(), names) != null) with_step.put(key, {})?;
        if (ch := op.startOfChain(names)) chains_with_lookup.put(ch, {})?;
    }
    for (*op of cause.affected.items) {
        if (op.is(.PropertyAccess)) {
            let in_chain = false;
            if (ch := op.startOfChain(names)) in_chain = chains_with_lookup.contains(ch);
            op.may_remain = op.isLookup() || isMadeBeside(op, cause.position, names) || with_step.contains(freqOpContextKey(op)) || in_chain;
        } else { op.may_remain = with_lookup.contains(freqOpContextKey(op)); }
    }
}
fn memberName(operation: *const SlowOperation, names: *const NamesView): ([]const u8)? {
    if (pos := operation.position()) {
        if (mem := names.memberAt(pos)) { if (mem.name.len > 0) return mem.name; }
    }
    return null;
}
fn mayRemain(operation: *const SlowOperation, cause: *const Cause, stored: *const std.StringHashMap(void), names: *const NamesView): bool {
    let place: Position? = null;
    if (p := cause.position) {
        if (op_pos := operation.position()) { if (p.module == op_pos.module) place = p; }
    }
    if (ctor := constructorOf(cause.origin)) {
        if (!operation.is(.PropertyAccess)) return false;
        if (mem := operation.member(names)) {
            if (p := place) { if (mem.object.contains(p.offset)) return true; }
        }
        const takes_place = ctor != .Proxy && operation.expectsOwnObject(names);
        let is_foreign = false;
        if (nm := memberName(operation, names)) {
            is_foreign = (names.isFieldName(nm) || stored.contains(nm)) && lacksMember(ctor, nm);
        }
        return !takes_place && !is_foreign;
    }
    if (!cause.topic.eql(Topic{ .Origin = .CaughtException })) return false;
    if (op_pos := operation.position()) {
        if (p := place) {
            if (ol := names.outline(op_pos.module)) { if (ol.isInHandlerOf(op_pos.offset, p.offset)) return true; }
        }
    }
    if (operation.record.cost == .ByName) {
        let is_foreign = false;
        if (nm := memberName(operation, names)) {
            is_foreign = (names.isFieldName(nm) || stored.contains(nm)) && lacksMember(.Error, nm);
        }
        return !(operation.isLookup() && is_foreign);
    }
    return operation.record.level != .Unknown;
}
struct AffectedSortCtx {
    topic: Topic, names: *const NamesView,
}
fn affectedLess(ctx: AffectedSortCtx, a: SlowOperation, b: SlowOperation): bool {
    if (@intFromEnum(a.frequency) != @intFromEnum(b.frequency)) return @intFromEnum(a.frequency) > @intFromEnum(b.frequency);
    if (a.isInProgram() != b.isInProgram()) return a.isInProgram();
    if (a.is_consequence != b.is_consequence) return !a.is_consequence;
    if (a.is(.Call) != b.is(.Call)) return !a.is(.Call);
    if (a.finds_method != b.finds_method) return !a.finds_method;
    if (a.may_remain != b.may_remain) return !a.may_remain;
    if (a.hasOtherCauses() != b.hasOtherCauses()) return !a.hasOtherCauses();
    const a_nc = comesFromOutside(ctx.topic) && !a.may_remain && a.expectsOwnObject(ctx.names);
    const b_nc = comesFromOutside(ctx.topic) && !b.may_remain && b.expectsOwnObject(ctx.names);
    if (a_nc != b_nc) return a_nc;
    const a_saved = instructionsSavedByTypes(&a.record);
    const b_saved = instructionsSavedByTypes(&b.record);
    if (a_saved != b_saved) return a_saved > b_saved;
    const ap = a.position();
    const bp = b.position();
    if (ap != null && bp != null) return bp.?.lessThan(ap.?);
    return ap != null && bp == null;
}
fn rankAffected(allocator: std.mem.Allocator, cause: *Cause, names: *const NamesView)! {
    let any_in_reach = false;
    for (op of cause.affected.items) {
        const in_reach = op.isInProgram() || (!cause.is_in_package && !op.hasOtherCauses());
        if (in_reach && op.addsUp()) { any_in_reach = true; break; }
    }
    if (any_in_reach) {
        let w: usize = 0;
        let dep_accesses: u64 = 0;
        for (op of cause.affected.items) {
            const in_reach = op.isInProgram() || (!cause.is_in_package && !op.hasOtherCauses());
            if (in_reach) {
                cause.affected.items[w] = op;
                w += 1;
            } else if (op.isAccessThatAddsUp()) { dep_accesses += 1; }
        }
        cause.affected.shrinkRetainingCapacity(w);
        cause.accesses_that_add_up.dependencies = dep_accesses;
    }
    let stored = std.StringHashMap(void).init(allocator);
    defer stored.deinit();
    const is_builtin_obj = constructorOf(cause.origin) != null || cause.topic.eql(Topic{ .Origin = .CaughtException });
    if (is_builtin_obj) {
        for (op of cause.affected.items) {
            if (op.record.kind == .Store) {
                if (nm := memberName(&op, names)) stored.put(nm, {})?;
            }
        }
    }
    let idx: usize = 0;
    while (idx < cause.affected.items.len) : (idx += 1) {
        const op = cause.affected.items[idx];
        cause.affected.items[idx].finds_method = findsMethod(&op, cause.topic, names);
        cause.affected.items[idx].may_remain = mayRemain(&op, cause, &stored, names);
    }
    if (comesFromOutside(cause.topic)) { markFirstReads(allocator, cause, names)?; countVisits(allocator, cause, names)?; }
    if (cause.topic.eql(Topic{ .Origin = .CheckedElement })) {
        for (*op of cause.affected.items) {
            if (rd := op.reading(names)) {
                if (rd.source_kind == .Data && rd.paces.atDepth(op.record.loop_depth) == .Once) op.visits = .One;
            }
        }
    }
    std.sort.pdq(SlowOperation, cause.affected.items, AffectedSortCtx{ topic: cause.topic, names: names }, affectedLess);
}
fn mostFrequent(ranked: []const SlowOperation): []const SlowOperation {
    if (ranked.len == 0) return ranked;
    const freq = ranked[0].frequency;
    let end: usize = 1;
    while (end < ranked.len && ranked[end].frequency == freq) : (end += 1) {}
    return ranked[0..end];
}
fn onlyCallMethods(operations: []const SlowOperation): bool {
    for (op of operations) { if (!op.finds_method) return false; }
    return true;
}
fn passOverMethodCalls(cause: *Cause) {
    const calls = mostFrequent(cause.affected.items);
    if (calls.len >= cause.affected.items.len) return;
    const reads = mostFrequent(cause.affected.items[calls.len..]);
    if (reads.len > 0 && reads[0].addsUp() && onlyCallMethods(calls) && !onlyCallMethods(reads)) {
        const rem = cause.affected.items.len - calls.len;
        let i: usize = 0;
        while (i < rem) : (i += 1) cause.affected.items[i] = cause.affected.items[calls.len + i];
        cause.affected.shrinkRetainingCapacity(rem);
    }
}
pub fn topicByUse(cause: *const Cause, known: *const KnownPlaces, names: *const NamesView): Topic {
    const worst = cause.worst();
    const is_access = worst.is(.PropertyAccess);
    const is_operator = worst.is(.Operator);
    const is_named = if (orig := cause.origin) names.text(orig.name).len > 0 else false;
    const is_placed = if (orig := cause.origin) placeOf(&orig, names) != null else false;
    const is_constructed = constructorOf(cause.origin) != null;
    const uses_this = if (p := worst.position()) names.isWrittenAt("this", p) else false;
    const may_be_runtime = switch (cause.topic) {
        .Origin r => if (r == .BuiltinProperty) true else if (r == .ExposedObject) !is_placed else (is_constructed || comesFromOutside(cause.topic)),
        else => is_constructed || comesFromOutside(cause.topic),
    };
    let is_bind = false;
    if (p := cause.position) {
        if (p.offset > 0) is_bind = names.isWrittenAt(".bind", Position{ module: p.module, offset: p.offset - 1 });
    }
    const is_bind_topic = cause.topic.eql(Topic{ .Cause = .UnknownCallee }) ||
        cause.topic.eql(Topic{ .Origin = .BuiltinResult }) ||
        cause.topic.eql(Topic{ .Origin = .ExposedObject }) ||
        cause.topic.eql(Topic{ .Origin = .OutsideCaller });
    if (is_bind_topic && !cause.is_in_package && is_bind) return Topic{ .BoundFunction = {} };
    if (may_be_runtime && onlyCallMethods(mostFrequent(cause.affected.items))) return Topic{ .Cause = .UnknownCallee };
    if (cause.topic.eql(Topic{ .Origin = .OutsideCaller }) && uses_this && known.isInHeir(cause.position, names)) return Topic{ .Inheritance = {} };
    if (cause.topic.eql(Topic{ .Origin = .OtherBuiltin }) && is_constructed && is_operator) return Topic{ .Cause = .Untracked };
    if (cause.topic.eql(Topic{ .Origin = .ExposedObject }) && !is_named && is_operator) return Topic{ .Cause = .Untracked };
    if (cause.topic.eql(Topic{ .Origin = .OtherBuiltin }) && worst.may_remain) return Topic{ .Origin = .BuiltinProperty };
    if (cause.topic.eql(Topic{ .Origin = .PropertyRead }) && !is_named && is_access) return Topic{ .Cause = .UnknownObject };
    if (cause.topic.eql(Topic{ .Origin = .ExposedObject }) && !is_named && worst.isLookup()) return Topic{ .Cause = .UnknownObject };
    if (cause.topic.eql(Topic{ .Origin = .BuiltinResult }) && is_named && is_access && !worst.isLookup()) return Topic{ .Origin = .CheckedResult };
    return cause.topic;
}
fn classOrigin(cause: *const Cause, names: *const NamesView): ModuleOrigin? {
    if (orig := cause.origin) return names.classOrigin(names.text(orig.name), cause.worst().record.layoutId());
    return null;
}
fn isPassedToPackage(cause: *const Cause, names: *const NamesView): bool {
    if (!cause.is_in_package) return false;
    const worst = cause.worst();
    if (!worst.isInProgram()) return false;
    if (orig := cause.origin) {
        if (orig.reason != .ChangedShape && orig.reason != .ExposedObject) return false;
    } else { return false; }
    if (co := classOrigin(cause, names)) { if (co == .Program) return true; }
    if (pos := worst.position()) {
        if (ol := names.outline(pos.module)) { if (rd := worst.reading(names)) return ol.seesObjectLiterals(&rd); }
    }
    return false;
}
fn fixIsAGuess(cause: *const Cause, names: *const NamesView): bool {
    const worst = cause.worst();
    let place: Position? = null;
    if (orig := cause.origin) place = placeOf(&orig, names);
    const is_by_key = worst.is(.PropertyAccess) && memberName(&worst, names) == null;
    switch (cause.topic) {
        .Cause c => { if (c == .UnknownObject) return true; },
        .Origin r => switch (r) {
            .ComputedName => { if (is_by_key) return true; },
            .ManyShapes => return place == null,
            .ExposedObject => { if (cause.exposure == .Unknown) return true; },
            .CaughtException => { if (worst.isLookup()) return true; },
            .CallResult, .OutsideCaller, .PropertyRead => return worst.hasOtherCauses(),
            .BuiltinResult => {
                if (orig := cause.origin) { if (isResultOfMethod(&orig)) return worst.hasOtherCauses(); }
            },
            else => {},
        },
        else => {},
    }
    return !worst.isInProgram() && worst.hasOtherCauses();
}
fn mayCallOwnFunction(cause: *const Cause, names: *const NamesView): bool {
    for (op of mostFrequent(cause.affected.items)) {
        if (op.isInProgram() && op.is(.Call)) {
            if (pos := op.position()) {
                if (ol := names.outline(pos.module)) { if (ol.mayCallOwnFunction(pos.offset)) return true; }
            }
        }
    }
    return false;
}
fn adviceInLoop(cause: *const Cause, names: *const NamesView): Advice {
    const worst = cause.worst();
    const is_from_outside = comesFromOutside(cause.topic);
    if (cause.topic.eql(Topic{ .Cause = .Untracked }) || (is_from_outside && cause.cause == .Untracked)) { return .FixIfStillSlow; }
    const is_one_or_only = switch (worst.share) { .OneAmongOthers, .OnlyTheList => true, else => false };
    if (!is_from_outside ||
        (worst.is(.Operator) && !cause.topic.eql(Topic{ .Origin = .OutsideCaller })) ||
        is_one_or_only)
    { return .Fix; }
    let pace: Pace? = null;
    if (rd := worst.reading(names)) pace = rd.paces.atDepth(worst.record.loop_depth);
    let reads_again = false;
    for (op of mostFrequent(cause.affected.items)) {
        if (op.visits == .Many) {
            if (rd := op.reading(names)) {
                if (rd.paces.steps_through_again) {
                    if (nm := memberName(&op, names)) {
                        if (!std.mem.eql(u8, nm, "length")) { reads_again = true; break; }
                    }
                }
            }
        }
    }
    const is_all = switch (worst.share) { .All => true, else => false };
    if (worst.visits == .Many) {
        if (!is_all && pace != null && pace.? == .EachPassAmongCalls) return .FixIfUnchanged;
        if (reads_again) return .Fix;
        if (cause.topic.eql(Topic{ .Origin = .PropertyRead })) return .Fix;
        return .FixIfStillSlow;
    }
    return .FixIfReadAgain;
}
pub fn adviceFor(cause: *const Cause, names: *const NamesView): Advice {
    const topic = cause.topic;
    const worst = cause.worst();
    const is_callee = topic.eql(Topic{ .Cause = .UnknownCallee });
    const is_error = topic.eql(Topic{ .Origin = .CaughtException });
    const reads_outside = comesFromOutside(topic) && worst.is(.PropertyAccess);
    const is_rt_class = topic.eql(Topic{ .Origin = .ExposedObject }) && classOrigin(cause, names) == .Runtime;
    const can_be_copied = (worst.isInProgram() && comesFromOutside(topic)) || isPassedToPackage(cause, names);
    if (topic.eql(Topic{ .Cause = .Unknown })) return .ReportBug;
    if (worst.frequency == .Once) return .RunsOnce;
    if (worst.frequency == .BesideWait) return .CostsLittle;
    if (topic.eql(Topic{ .BoundFunction = {} })) return .FixIfCalledOften;
    if (worst.visits == .One) return .ReadsOnce;
    if (worst.frequency == .EachIteration && is_callee && mayCallOwnFunction(cause, names)) return .Optional;
    if (is_callee || is_rt_class) return .LeaveToRuntime;
    if (is_error && worst.may_remain) return .CostsLittle;
    if (worst.frequency == .EachCall && isOptional(topic)) return .CostsLittle;
    if (cause.is_in_package && !can_be_copied) return .LeaveToPackage;
    if (isOptional(topic)) return .Optional;
    if (worst.visits == .ManyUnlessChanged) return .FixIfUnchanged;
    if (worst.may_remain) return .FixIfReadAgain;
    if (worst.frequency == .EachCall && reads_outside && worst.visits != .Many) return .FixIfReadAgain;
    if (worst.frequency == .EachCall) return .FixIfCalledOften;
    if (fixIsAGuess(cause, names)) return .FixIfCalledOften;
    return adviceInLoop(cause, names);
}
fn addOriginCount(counts: *OriginCounts, origin: ModuleOrigin, amount: u64) {
    if (origin == .Program) { counts.program += amount; } else if (origin == .Dependency) { counts.dependencies += amount; }
}
pub fn causeOf(
    allocator: std.mem.Allocator, group: []const SlowRecord, known: *const KnownPlaces,
    handovers: *const HandoversIndex, names: *const NamesView,
): Cause! {
    const first = group[0];
    const place = first.place(names);
    const is_in_pkg = if (p := place) names.moduleOrigin(p.module) == .Dependency else false;
    let sim = handovers.placesLike(allocator, &first, known, names)?;
    errdefer sim.deinit();
    let cause = Cause{
        cause: first.record.cause,
        topic: Topic{ .Cause = first.record.cause },
        advice: .RunsOnce,
        position: place,
        is_in_package: is_in_pkg,
        origin: first.origin,
        exposure: first.exposure(known, names),
        similar_places: move sim,
        uses: std.array_list.Managed(Position).init(allocator),
        affected: std.array_list.Managed(SlowOperation).init(allocator),
        accesses_that_add_up: OriginCounts{ program: 0, dependencies: 0 },
        shared: 0,
        freed: OriginCounts{ program: 0, dependencies: 0 },
        freed_in_loops: OriginCounts{ program: 0, dependencies: 0 },
        function: first.record.functionId(),
        layouts: std.array_list.Managed(u32).init(allocator),
        accesses: OriginCounts{ program: 0, dependencies: 0 },
        calls: OriginCounts{ program: 0, dependencies: 0 },
        operators: OriginCounts{ program: 0, dependencies: 0 },
        in_loops: OriginCounts{ program: 0, dependencies: 0 },
        cost: OriginCounts{ program: 0, dependencies: 0 },
        cost_in_loops: OriginCounts{ program: 0, dependencies: 0 },
    };
    errdefer cause.~init();
    for (slow of group) {
        if (@intFromEnum(slow.record.cause) < @intFromEnum(cause.cause)) cause.cause = slow.record.cause;
        switch (slow.class_kind) {
            .PropertyAccess => addOriginCount(*cause.accesses, slow.module_origin, 1),
            .Call => addOriginCount(*cause.calls, slow.module_origin, 1),
            .Operator => addOriginCount(*cause.operators, slow.module_origin, 1),
        }
        const saved = @as(u64, instructionsSavedByTypes(&slow.record));
        addOriginCount(*cause.cost, slow.module_origin, saved);
        const freq = slow.frequency_without_waits;
        const is_in_loop = freq == .EachIteration;
        if (is_in_loop) {
            addOriginCount(*cause.in_loops, slow.module_origin, 1);
            addOriginCount(*cause.cost_in_loops, slow.module_origin, saved);
        }
        if (slow.origin != null && slow.record.has_other_origins != 0) {
            cause.shared += 1;
        } else {
            addOriginCount(*cause.freed, slow.module_origin, 1);
            if (is_in_loop) addOriginCount(*cause.freed_in_loops, slow.module_origin, 1);
        }
        if (lid := slow.record.layoutId()) cause.layouts.append(lid)?;
        if (pos := slow.position()) {
            const same_as_place = if (p := place) p.eql(pos) else false;
            if (!same_as_place) cause.uses.append(pos)?;
        }
        cause.affected.append(SlowOperation{
            record: slow.record,
            frequency: if (slow.is_beside_wait && freq != .Once) .BesideWait else freq,
            is_in_loop: is_in_loop,
            module_origin: slow.module_origin,
            scope: slow.scope,
            is_consequence: slow.is_consequence,
            finds_method: false,
            may_remain: false,
            visits: .Unknown,
            share: Share{ .Unknown = {} },
        })?;
    }
    sortAndDedupU32(*cause.layouts);
    sortAndDedupPositions(*cause.uses);
    cause.topic = topicOf(&cause, known, names);
    rankAffected(allocator, *cause, names)?;
    if (comesFromOutside(cause.topic)) passOverMethodCalls(*cause);
    cause.topic = topicByUse(&cause, known, names);
    cause.advice = adviceFor(&cause, names);
    for (op of cause.affected.items) { if (op.isAccessThatAddsUp()) addOriginCount(*cause.accesses_that_add_up, op.module_origin, 1); }
    return move cause;
}
pub fn collectCauses(
    allocator: std.mem.Allocator, records: []const AccessRecord, origins: []const TypeOriginRecord,
    names: *const NamesView,
): std.array_list.Managed(Cause)! {
    let known = KnownPlaces.init(allocator);
    defer known.~init();
    let slow_records = std.array_list.Managed(SlowRecord).init(allocator);
    defer slow_records.deinit();
    for (rec of records) {
        known.loops.add(&rec, names)?;
        if (sr := SlowRecord.init(rec, origins, names)) { known.add(&sr, names)?; slow_records.append(sr)?; }
    }
    let handovers = HandoversIndex.init(allocator, &known, names)?;
    defer handovers.~init();
    for (*sr of slow_records.items) {
        handovers.place(sr, &known, names);
        sr.frequency_without_waits = known.loops.frequencyWithoutWaits(&sr.record, names);
    }
    let reads = ReadsOfExposedObjects.init(allocator);
    defer reads.~init();
    for (sr of slow_records.items) reads.add(&sr, &known, names)?;
    for (*sr of slow_records.items) { reads.adopt(sr, &handovers, names); sr.hashKey(names); }
    let with_origin = std.AutoHashMap(u64, std.array_list.Managed(SlowRecord)).init(allocator);
    defer {
        let it = with_origin.valueIterator();
        while (g := it.next()) g.deinit();
        with_origin.deinit();
    }
    let rest_map = std.AutoHashMap(u64, std.array_list.Managed(SlowRecord)).init(allocator);
    defer {
        let it = rest_map.valueIterator();
        while (g := it.next()) g.deinit();
        rest_map.deinit();
    }
    for (sr of slow_records.items) {
        const kh = sr.computeKeyHash(names);
        if (sr.origin != null) {
            appendSlowGroup(allocator, *with_origin, kh, sr)?;
        } else { appendSlowGroup(allocator, *rest_map, kh, sr)?; }
    }
    let causes = std.array_list.Managed(Cause).init(allocator);
    errdefer { for (*c of causes.items) c.~init(); causes.deinit(); }
    let wit = with_origin.valueIterator();
    while (grp := wit.next()) {
        let c = causeOf(allocator, grp.items, &known, &handovers, names)?;
        if (!c.topic.eql(Topic{ .Cause = .Untracked })) {
            causes.append(move c)?;
        } else {
            c.~init();
            for (sr of grp.items) {
                let adj = sr;
                if (adj.class_kind == .Operator) adj.origin = null;
                adj.hashKey(names);
                appendSlowGroup(allocator, *rest_map, adj.computeKeyHash(names), adj)?;
            }
        }
    }
    let rit = rest_map.valueIterator();
    while (grp := rit.next()) { let c = causeOf(allocator, grp.items, &known, &handovers, names)?; causes.append(move c)?; }
    return move causes;
}
fn appendSlowGroup(allocator: std.mem.Allocator, map: *std.AutoHashMap(u64, std.array_list.Managed(SlowRecord)), key: u64, sr: SlowRecord)! {
    if (existing := map.getPtr(key)) {
        existing.append(sr)?;
    } else {
        let lst = std.array_list.Managed(SlowRecord).init(allocator);
        errdefer lst.deinit();
        lst.append(sr)?;
        map.put(key, move lst)?;
    }
}
struct CauseRankCtx {
    causes: []const Cause, names: *const NamesView,
}
fn causeIndexLess(ctx: CauseRankCtx, ai: usize, bi: usize): bool {
    const a = ctx.causes[ai];
    const b = ctx.causes[bi];
    if (@intFromEnum(a.advice) != @intFromEnum(b.advice)) return @intFromEnum(a.advice) < @intFromEnum(b.advice);
    if (a.freed_in_loops.program != b.freed_in_loops.program) return a.freed_in_loops.program > b.freed_in_loops.program;
    if (a.freed.program != b.freed.program) return a.freed.program > b.freed.program;
    if (a.in_loops.program != b.in_loops.program) return a.in_loops.program > b.in_loops.program;
    const aops = a.operations();
    const bops = b.operations();
    if (aops.program != bops.program) return aops.program > bops.program;
    if (a.cost_in_loops.program != b.cost_in_loops.program) return a.cost_in_loops.program > b.cost_in_loops.program;
    if (a.cost.program != b.cost.program) return a.cost.program > b.cost.program;
    if (a.freed_in_loops.dependencies != b.freed_in_loops.dependencies) return a.freed_in_loops.dependencies > b.freed_in_loops.dependencies;
    if (a.freed.dependencies != b.freed.dependencies) return a.freed.dependencies > b.freed.dependencies;
    if (aops.dependencies != bops.dependencies) return aops.dependencies > bops.dependencies;
    if (a.cost.dependencies != b.cost.dependencies) return a.cost.dependencies > b.cost.dependencies;
    if ((a.position == null) != (b.position == null)) return a.position != null;
    if (a.position != null && b.position != null && !a.position.?.eql(b.position.?)) return a.position.?.lessThan(b.position.?);
    if (@intFromEnum(a.cause) != @intFromEnum(b.cause)) return @intFromEnum(a.cause) < @intFromEnum(b.cause);
    return ai < bi;
}
pub fn rankCauseIndices(
    allocator: std.mem.Allocator, causes: []const Cause, only_with_fix: bool, names: *const NamesView,
): std.array_list.Managed(usize)! {
    let out = std.array_list.Managed(usize).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < causes.len) : (i += 1) { if (!only_with_fix || !causes[i].advice.isToLeaveIt()) out.append(i)?; }
    std.sort.pdq(usize, out.items, CauseRankCtx{ causes: causes, names: names }, causeIndexLess);
    return move out;
}
pub struct ReportNote {
    label: NoteLabel, text: std.array_list.Managed(u8), position: Position?,
    ~init() { _.text.deinit(); }
}
pub struct ReportEntry {
    mode: ExplainMode, level: EntryLevel, text: std.array_list.Managed(u8), position: Position?,
    notes: std.array_list.Managed(ReportNote),
    static fn initLine(allocator: std.mem.Allocator, mode: ExplainMode, move text: std.array_list.Managed(u8)): ReportEntry {
        return ReportEntry{ mode: mode, level: .Plain, text: move text, position: null, notes: std.array_list.Managed(ReportNote).init(allocator), };
    }
    static fn initAt(allocator: std.mem.Allocator, mode: ExplainMode, level: EntryLevel, move text: std.array_list.Managed(u8), pos: Position?): ReportEntry {
        return ReportEntry{ mode: mode, level: level, text: move text, position: pos, notes: std.array_list.Managed(ReportNote).init(allocator), };
    }
    fn addNote(*_, label: NoteLabel, move text: std.array_list.Managed(u8), pos: Position?)! {
        _.notes.append(ReportNote{ label: label, text: move text, position: pos })?;
    }
    ~init() {
        _.text.deinit();
        for (*n of _.notes.items) n.~init();
        _.notes.deinit();
    }
}
fn functionName(cause: *const Cause, names: *const NamesView): []const u8 {
    if (cause.uses.items.len > 0) return "";
    if (fid := cause.function) return names.functionName(fid);
    return "";
}
fn typeNames(allocator: std.mem.Allocator, cause: *const Cause, names: *const NamesView): std.array_list.Managed([]const u8)! {
    let seen = std.StringHashMap(void).init(allocator);
    defer seen.deinit();
    let out = std.array_list.Managed([]const u8).init(allocator);
    errdefer out.deinit();
    for (lid of cause.layouts.items) {
        const nm = names.layoutName(lid);
        if (nm.len > 0 && !seen.contains(nm)) {
            seen.put(nm, {})?;
            out.append(nm)?;
        }
    }
    return move out;
}
fn originName(allocator: std.mem.Allocator, origin: *const TypeOriginRecord, names: *const NamesView): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    if (builtinOf(origin.builtin) == null) {
        const nm = names.text(origin.name);
        let is_written = false;
        if (p := origin.location.toPosition()) is_written = names.isWrittenAt(nm, p);
        const is_helper = (origin.reason == .BuiltinResult || origin.reason == .CheckedResult) && !is_written;
        if (nm.len > 0 && !is_helper) {
            out.append('\'')?;
            out.appendSlice(nm)?;
            out.append('\'')?;
        }
    }
    return move out;
}
fn wordingOf(cause: *const Cause, names: *const NamesView): Wording {
    const general = topicWording(cause.topic);
    if (cause.topic.eql(Topic{ .Origin = .ChangedShape })) {
        if (p := cause.position) {
            if (ol := names.outline(p.module)) { if (ol.isAccessorOfLiteral(p.offset)) return WORDING_OF_ACCESSOR_IN_LITERAL; }
        }
    }
    if (!cause.topic.eql(Topic{ .Origin = .ExposedObject })) return general;
    return switch (cause.exposure) {
        .Unknown, .Decorated => general,
        .PassedOn => Wording{ message_prefix: general.message_prefix, fix: FIX_WHERE_OBJECTS_ARE_PASSED_ON },
        .SeenByEval => Wording{ message_prefix: general.message_prefix, fix: FIX_WHERE_EVAL_SEES_OBJECTS },
        .TypeIsShared => WORDING_OF_SHARED_TYPE,
    };
}
fn messageOf(allocator: std.mem.Allocator, cause: *const Cause, names: *const NamesView): std.array_list.Managed(u8)! {
    let name_buf = std.array_list.Managed(u8).init(allocator);
    defer name_buf.deinit();
    if (orig := cause.origin) {
        if (cause.topic.eql(Topic{ .Origin = orig.reason })) { name_buf.~init(); name_buf = originName(allocator, &orig, names)?; }
    }
    return wordingOf(cause, names).formatMessage(allocator, name_buf.items);
}
fn mapOfUnknownList(cause: *const Cause): Position? {
    const worst = cause.worst();
    switch (worst.share) {
        .OnlyTheList off => {
            if (pos := worst.position()) return Position{ module: pos.module, offset: off };
        },
        else => {},
    }
    return null;
}
fn pathBasename(path: []const u8): []const u8 {
    let idx = path.len;
    while (idx > 0) { idx -= 1; if (path[idx] == '/' || path[idx] == '\\') return path[idx + 1 ..]; }
    return path;
}
fn packageOf(cause: *const Cause, names: *const NamesView): []const u8 {
    if (p := cause.position) { if (pkg := names.packageName(p.module)) return pkg; return pathBasename(names.modulePath(p.module)); }
    return "";
}
fn isReadByKey(cause: *const Cause, names: *const NamesView): bool {
    if (orig := cause.origin) {
        if (orig.reason != .PropertyRead) return false;
    } else { return false; }
    if (!comesFromOutside(cause.topic)) return false;
    if (p := cause.position) { if (mem := names.memberAt(p)) return mem.name.len == 0; }
    return false;
}
pub fn fixOf(allocator: std.mem.Allocator, cause: *const Cause, names: *const NamesView): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    let fix = wordingOf(cause, names).fix;
    if (mapOfUnknownList(cause) != null) {
        fix = FIX_FOR_MAP_OF_UNKNOWN_LIST;
    } else if (fop := fixForOperand(cause.topic)) { if (cause.worst().is(.Operator)) fix = fop; }
    const pkg = packageOf(cause, names);
    let cond: []const u8 = "";
    let done = false;
    switch (cause.advice) {
        .RunsOnce => { out.appendSlice("Nothing to fix. This runs once")?; done = true; },
        .CostsLittle => {
            if (cause.worst().frequency == .BesideWait) {
                out.appendSlice("Nothing to fix. It costs little next to the await or the I/O there")?;
            } else { out.appendSlice("Nothing to fix. It costs little here")?; }
            done = true;
        },
        .ReadsOnce => { out.appendSlice("Nothing to fix. This uses each value once, and so would a copy")?; done = true; },
        .LeaveToRuntime => {
            if (!cause.topic.eql(Topic{ .Cause = .UnknownCallee })) {
                out.appendSlice("Nothing to fix. The class belongs to Bun")?;
                done = true;
            } else { cond = "Nothing to fix if the function belongs to Bun or Node.js. "; }
        },
        .ReportBug => { out.appendSlice(fix)?; done = true; },
        .LeaveToPackage => {
            out.appendSlice("Only the author of '")?;
            out.appendSlice(pkg)?;
            out.appendSlice("' can change this. ")?;
            out.appendSlice(fix)?;
            done = true;
        },
        .Fix => {},
        .FixIfReadAgain => { cond = "Only worth it if you read each value more than once. "; },
        .FixIfUnchanged => {
            if (!cause.topic.eql(Topic{ .Origin = .PropertyRead })) { cond = "Only if it doesn't change while the loop runs. "; }
        },
        .FixIfStillSlow => {
            cond = if (cause.worst().is(.Operator)) "If these are 32-bit integers, it's fast already. A conversion takes time too, so measure it. " else "This may be fast already, so measure it. ";
        },
        .FixIfCalledOften => { cond = "Only worth it if this code runs a lot. "; },
        .Optional => { cond = "Optional, and only worth it if this loop runs a lot. "; },
    }
    if (!done) {
        if (isPassedToPackage(cause, names)) {
            out.appendSlice(cond)?;
            out.appendSlice("Pass '")?;
            out.appendSlice(pkg)?;
            out.appendSlice("' only the values that it needs, like { id: user.id }, not the object")?;
        } else {
            out.appendSlice(cond)?;
            out.appendSlice(fix)?;
            if (isReadByKey(cause, names)) { out.appendSlice(". If the key is a name and not an index, a Map can be faster")?; }
            if (cause.is_in_package) {
                out.appendSlice(". This line is in the package '")?;
                out.appendSlice(pkg)?;
                out.appendSlice("', so do that where your code gets the value")?;
            }
        }
    }
    return move out;
}
fn documentationUrl(allocator: std.mem.Allocator, cause: *const Cause): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(DOCUMENTATION_URL)?;
    out.appendSlice(topicCode(cause.topic))?;
    return move out;
}
fn levelOf(cause: *const Cause): EntryLevel { return if (cause.advice == .Fix) .Warning else .Note; }
fn slowdownOf(allocator: std.mem.Allocator, op: *const SlowOperation, names: *const NamesView): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(operationSubject(op.record.kind))?;
    out.append(' ')?;
    out.appendSlice(extraWork(op.record.kind, op.record.cost))?;
    if (op.frequency == .Once) {
        out.appendSlice(" once")?;
    } else if (op.is_in_loop) {
        out.appendSlice(" on every iteration of a loop")?;
    } else {
        const fname = if (fid := op.record.functionId()) names.functionName(fid) else "";
        if (fname.len == 0) {
            out.appendSlice(" every time this code runs")?;
        } else {
            out.appendSlice(" on every call of ")?;
            out.appendSlice(fname)?;
            out.appendSlice("()")?;
        }
    }
    return move out;
}
struct LineKey { module: u32, line: u32 }
fn lineOf(pos: Position, positions: *const PositionsView): LineKey {
    const ln = positions.lineOfOffset(pos.module, pos.offset) ?? pos.offset;
    return LineKey{ module: pos.module, line: ln };
}
fn writeShownPosition(out: *std.array_list.Managed(u8), shown: ShownPosition?)! {
    if (s := shown) {
        let buf: [32]u8 = undefined;
        out.appendSlice(s.path)?;
        out.appendSlice(std.fmt.bufPrint(&buf, ":{d}:{d}", .{ s.line, s.column }) catch unreachable)?;
    }
}
fn writeCount(out: *std.array_list.Managed(u8), count: u64)! {
    let buf: [32]u8 = undefined;
    out.appendSlice(std.fmt.bufPrint(&buf, "{d}", .{count}) catch unreachable)?;
}
fn writeCounted(out: *std.array_list.Managed(u8), count: u64, one: []const u8, many: []const u8)! {
    writeCount(out, count)?;
    out.append(' ')?;
    out.appendSlice(if (count == 1) one else many)?;
}
struct FreqPos { freq: Frequency, pos: Position }
struct FreqPosSortCtx {}
fn freqPosLess(_ctx: FreqPosSortCtx, a: FreqPos, b: FreqPos): bool {
    if (@intFromEnum(a.freq) != @intFromEnum(b.freq)) return @intFromEnum(a.freq) > @intFromEnum(b.freq);
    return a.pos.lessThan(b.pos);
}
fn otherSlowLines(allocator: std.mem.Allocator, cause: *const Cause, positions: *const PositionsView): std.array_list.Managed(Position)! {
    let places = std.array_list.Managed(FreqPos).init(allocator);
    defer places.deinit();
    for (op of cause.affected.items) {
        if (op.addsUp()) {
            if (p := op.position()) places.append(FreqPos{ freq: op.frequency, pos: p })?;
        }
    }
    std.sort.pdq(FreqPos, places.items, FreqPosSortCtx{}, freqPosLess);
    let seen = std.AutoHashMap(LineKey, void).init(allocator);
    defer seen.deinit();
    if (p := cause.position) seen.put(lineOf(p, positions), {})?;
    if (p := cause.worst().position()) seen.put(lineOf(p, positions), {})?;
    let named = std.array_list.Managed(Position).init(allocator);
    errdefer named.deinit();
    for (fp of places.items) {
        const lk = lineOf(fp.pos, positions);
        if (!seen.contains(lk)) {
            seen.put(lk, {})?;
            if (positions.resolve(fp.pos) != null) named.append(fp.pos)?;
        }
    }
    return move named;
}
fn similarLines(allocator: std.mem.Allocator, cause: *const Cause, positions: *const PositionsView): std.array_list.Managed(Position)! {
    let seen = std.AutoHashMap(LineKey, void).init(allocator);
    defer seen.deinit();
    if (p := cause.position) seen.put(lineOf(p, positions), {})?;
    let out = std.array_list.Managed(Position).init(allocator);
    errdefer out.deinit();
    for (pos of cause.similar_places.items) {
        const lk = lineOf(pos, positions);
        if (!seen.contains(lk)) {
            seen.put(lk, {})?;
            out.append(pos)?;
        }
    }
    return move out;
}
fn listLines(
    allocator: std.mem.Allocator, initial_sep: []const u8, lines: []const Position,
    positions: *const PositionsView,
): std.array_list.Managed(u8)! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    let sep = initial_sep;
    const shown_len = if (lines.len < MAX_NAMED_LINES) lines.len else MAX_NAMED_LINES;
    let i: usize = 0;
    while (i < shown_len) : (i += 1) {
        text.appendSlice(sep)?;
        writeShownPosition(*text, positions.resolve(lines[i]))?;
        sep = ", ";
    }
    if (lines.len > shown_len) {
        text.appendSlice(" and ")?;
        writeCounted(*text, @as(u64, lines.len - shown_len), "more line", "more lines")?;
    }
    return move text;
}
pub fn textEntry(allocator: std.mem.Allocator, cause: *const Cause, names: *const NamesView, positions: *const PositionsView): ReportEntry! {
    let msg = messageOf(allocator, cause, names)?;
    let entry = ReportEntry.initAt(allocator, .Text, levelOf(cause), move msg, cause.position);
    errdefer entry.~init();
    if (orig := cause.origin) {
        if (ep := orig.entry.toPosition()) {
            const same = if (cp := cause.position) cp.eql(ep) else false;
            if (names.moduleOrigin(ep.module) != .Runtime && !same) {
                let st = std.array_list.Managed(u8).init(allocator);
                errdefer st.deinit();
                st.appendSlice(entryPointSentence(orig.reason))?;
                entry.addNote(.Note, move st, ep)?;
            }
        }
    }
    const worst = cause.worst();
    let elsewhere: Position? = null;
    if (wp := worst.position()) { const same = if (cp := cause.position) cp.eql(wp) else false; if (!same) elsewhere = wp; }
    let sd = slowdownOf(allocator, &worst, names)?;
    entry.addNote(.Slow, move sd, elsewhere)?;
    let other_lines = otherSlowLines(allocator, cause, positions)?;
    defer other_lines.deinit();
    if (other_lines.items.len > 0) {
        let lt = listLines(allocator, "Slows down ", other_lines.items, positions)?;
        entry.addNote(.Also, move lt, null)?;
    }
    let fix = fixOf(allocator, cause, names)?;
    let map_pos: Position? = null;
    if (mp := mapOfUnknownList(cause)) { const same = if (cp := cause.position) cp.eql(mp) else false; if (!same) map_pos = mp; }
    entry.addNote(.Fix, move fix, map_pos)?;
    let sim_lines = similarLines(allocator, cause, positions)?;
    defer sim_lines.deinit();
    if (sim_lines.items.len > 0) {
        let lt = listLines(allocator, "It may take the same fix at ", sim_lines.items, positions)?;
        entry.addNote(.Note, move lt, null)?;
    }
    if (worst.hasOtherCauses() && !cause.topic.eql(Topic{ .Origin = .ManyShapes })) {
        let nt = std.array_list.Managed(u8).init(allocator);
        errdefer nt.deinit();
        nt.appendSlice("Other values of unknown type get there too, so it may take more than this fix")?;
        entry.addNote(.Note, move nt, null)?;
    }
    let url = documentationUrl(allocator, cause)?;
    entry.addNote(.Docs, move url, null)?;
    return move entry;
}
pub fn accessesWithoutFix(causes: []const Cause): OriginCounts {
    let counts = OriginCounts{ program: 0, dependencies: 0 };
    for (cause of causes) {
        const to_fix = if (cause.advice.isToLeaveIt()) OriginCounts{ program: 0, dependencies: 0 } else cause.accesses_that_add_up;
        counts.program += cause.accesses.program -| to_fix.program;
        counts.dependencies += cause.accesses.dependencies -| to_fix.dependencies;
    }
    return counts;
}
fn appendJsonEscaped(out: *std.array_list.Managed(u8), s: []const u8)! {
    out.append('"')?;
    for (b of s) {
        if (b == '"') { out.appendSlice("\\\"")?; } else if (b == '\\') { out.appendSlice("\\\\")?; } else if (b == '\n') { out.appendSlice("\\n")?; } else if (b == '\r') { out.appendSlice("\\r")?; } else if (b == '\t') { out.appendSlice("\\t")?; } else { out.append(b)?; }
    }
    out.append('"')?;
}
fn appendJsonFieldStr(out: *std.array_list.Managed(u8), first: bool, key: []const u8, val: []const u8)! {
    if (!first) out.append(',')?;
    appendJsonEscaped(out, key)?;
    out.append(':')?;
    appendJsonEscaped(out, val)?;
}
fn appendJsonFieldNum(out: *std.array_list.Managed(u8), first: bool, key: []const u8, val: u64)! {
    if (!first) out.append(',')?;
    appendJsonEscaped(out, key)?;
    out.append(':')?;
    writeCount(out, val)?;
}
fn appendJsonFieldBool(out: *std.array_list.Managed(u8), first: bool, key: []const u8, val: bool)! {
    if (!first) out.append(',')?;
    appendJsonEscaped(out, key)?;
    out.appendSlice(if (val) ":true" else ":false")?;
}
pub fn jsonEntry(
    allocator: std.mem.Allocator, cause: *const Cause, rank_num: usize, names: *const NamesView,
    positions: *const PositionsView,
): ReportEntry! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.append('{')?;
    appendJsonFieldNum(*out, true, "rank", @as(u64, rank_num))?;
    appendJsonFieldStr(*out, false, "level", if (levelOf(cause) == .Warning) "warn" else "note")?;
    const worst = cause.worst();
    const runs = if (worst.frequency == .Once) "once" else if (worst.is_in_loop) "in-loop" else "per-call";
    appendJsonFieldStr(*out, false, "runs", runs)?;
    appendJsonFieldStr(*out, false, "reason", causeCode(cause.cause))?;
    if (p := cause.position) {
        if (shown := positions.resolve(p)) {
            appendJsonFieldStr(*out, false, "file", shown.path)?;
            appendJsonFieldNum(*out, false, "line", @as(u64, shown.line))?;
            appendJsonFieldNum(*out, false, "column", @as(u64, shown.column))?;
        }
    }
    appendJsonFieldBool(*out, false, "inDependency", cause.operations().program == 0)?;
    const src_line = if (p := cause.position) positions.sourceLine(p) else "";
    appendJsonFieldStr(*out, false, "source", src_line)?;
    let msg = messageOf(allocator, cause, names)?;
    defer msg.deinit();
    appendJsonFieldStr(*out, false, "message", msg.items)?;
    let fix = fixOf(allocator, cause, names)?;
    defer fix.deinit();
    appendJsonFieldStr(*out, false, "fix", fix.items)?;
    let url = documentationUrl(allocator, cause)?;
    defer url.deinit();
    appendJsonFieldStr(*out, false, "url", url.items)?;
    const why = if (orig := cause.origin) originCode(orig.reason) else "";
    appendJsonFieldStr(*out, false, "why", why)?;
    appendJsonFieldNum(*out, false, "accesses", cause.accesses.program)?;
    appendJsonFieldNum(*out, false, "dependencyAccesses", cause.accesses.dependencies)?;
    appendJsonFieldNum(*out, false, "calls", cause.calls.program + cause.calls.dependencies)?;
    appendJsonFieldNum(*out, false, "operators", cause.operators.program + cause.operators.dependencies)?;
    appendJsonFieldNum(*out, false, "inLoops", cause.in_loops.program + cause.in_loops.dependencies)?;
    appendJsonFieldNum(*out, false, "withOtherCauses", cause.shared)?;
    appendJsonFieldStr(*out, false, "function", functionName(cause, names))?;
    out.appendSlice(",\"types\":[")?;
    let tnames = typeNames(allocator, cause, names)?;
    defer tnames.deinit();
    let ti: usize = 0;
    while (ti < tnames.items.len) : (ti += 1) { if (ti > 0) out.append(',')?; appendJsonEscaped(*out, tnames.items[ti])?; }
    out.appendSlice("]}")?;
    return ReportEntry.initAt(allocator, .Json, .Plain, move out, cause.position);
}
pub struct PackageCount {
    name: []const u8, count: u64,
}
struct PkgCountSortCtx {}
fn pkgCountLess(_ctx: PkgCountSortCtx, a: PackageCount, b: PackageCount): bool {
    if (a.count != b.count) return a.count > b.count;
    return std.mem.order(u8, a.name, b.name) == .lt;
}
pub struct Listing {
    shown: std.array_list.Managed(usize), warnings: u64, hidden_warnings: u64, hidden_notes: u64,
    hidden_by_package: std.StringHashMap(u64), without_fix: u64,
    ~init() { _.shown.deinit(); _.hidden_by_package.deinit(); }
}
struct LineTopicKey { module: u32, line: u32, topic_hash: u64 }
fn hashStr(s: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    for (b of s) h = (h ^ @as(u64, b)) *% 0x100000001b3;
    return h;
}
pub fn listCauses(allocator: std.mem.Allocator, causes: []const Cause, names: *const NamesView, positions: *const PositionsView): Listing! {
    let with_fix = rankCauseIndices(allocator, causes, true, names)?;
    defer with_fix.deinit();
    let listing = Listing{
        shown: std.array_list.Managed(usize).init(allocator),
        warnings: 0,
        hidden_warnings: 0,
        hidden_notes: 0,
        hidden_by_package: std.StringHashMap(u64).init(allocator),
        without_fix: @as(u64, causes.len - with_fix.items.len),
    };
    errdefer listing.~init();
    let lines = std.AutoHashMap(LineKey, void).init(allocator);
    defer lines.deinit();
    let topics = std.AutoHashMap(LineTopicKey, void).init(allocator);
    defer topics.deinit();
    let places = std.AutoHashMap(Position, void).init(allocator);
    defer places.deinit();
    let shown_in_packages: usize = 0;
    for (ci of with_fix.items) {
        const cause = causes[ci];
        if (cause.advice == .Fix) listing.warnings += 1;
        const has_room = listing.shown.items.len < MAX_SHOWN_CAUSES;
        let says_more = true;
        if (pos := cause.position) {
            const lk = lineOf(pos, positions);
            const is_new_line = !lines.contains(lk);
            lines.put(lk, {})?;
            const ltk = LineTopicKey{ module: lk.module, line: lk.line, topic_hash: hashStr(topicCode(cause.topic)) };
            const is_new_topic = !topics.contains(ltk);
            topics.put(ltk, {})?;
            const is_new_place = !places.contains(pos);
            places.put(pos, {})?;
            if (cause.advice == .Fix) {
                says_more = is_new_place && (is_new_topic || cause.uses.items.len > 0);
            } else if (cause.advice == .ReportBug) {
                says_more = is_new_topic;
            } else { says_more = is_new_line; }
        }
        if (cause.advice == .LeaveToPackage) {
            if (has_room && shown_in_packages < MAX_SHOWN_IN_PACKAGES && says_more) {
                shown_in_packages += 1;
                listing.shown.append(ci)?;
            } else {
                const pkg = packageOf(&cause, names);
                listing.hidden_by_package.put(pkg, (listing.hidden_by_package.get(pkg) ?? 0) + 1)?;
            }
        } else if (has_room && says_more) {
            listing.shown.append(ci)?;
        } else if (cause.advice == .Fix) {
            listing.hidden_warnings += 1;
        } else { listing.hidden_notes += 1; }
    }
    return move listing;
}
pub fn writePackages(allocator: std.mem.Allocator, out: *std.array_list.Managed(u8), counts: *const std.StringHashMap(u64))! {
    let pkgs = std.array_list.Managed(PackageCount).init(allocator);
    defer pkgs.deinit();
    let it = counts.iterator();
    while (entry := it.next()) {
        pkgs.append(PackageCount{ name: entry.key_ptr.*, count: entry.value_ptr.* })?;
    }
    std.sort.pdq(PackageCount, pkgs.items, PkgCountSortCtx{}, pkgCountLess);
    let sep: []const u8 = " (";
    const limit = if (pkgs.items.len < MAX_NAMED_PACKAGES) pkgs.items.len else MAX_NAMED_PACKAGES;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        out.appendSlice(sep)?;
        out.appendSlice(pkgs.items[i].name)?;
        out.append(' ')?;
        writeCount(out, pkgs.items[i].count)?;
        sep = ", ";
    }
    if (pkgs.items.len > MAX_NAMED_PACKAGES) {
        out.appendSlice(" and ")?;
        writeCount(out, @as(u64, pkgs.items.len - MAX_NAMED_PACKAGES))?;
        out.appendSlice(" more")?;
    }
    out.append(')')?;
}
pub fn writeHiddenCounts(allocator: std.mem.Allocator, out: *std.array_list.Managed(u8), listing: *const Listing)! {
    let in_packages: u64 = 0;
    let it = listing.hidden_by_package.valueIterator();
    while (v := it.next()) in_packages += v.*;
    const in_program = listing.hidden_warnings + listing.hidden_notes;
    if (in_program + in_packages + listing.without_fix == 0) return;
    let sep: []const u8 = "Not shown: ";
    if (listing.hidden_warnings > 0) {
        out.appendSlice(sep)?;
        writeCounted(out, listing.hidden_warnings, "more warning", "more warnings")?;
        sep = ", ";
    }
    if (listing.hidden_notes > 0) {
        out.appendSlice(sep)?;
        writeCounted(out, listing.hidden_notes, "more note", "more notes")?;
        sep = ", ";
    }
    if (in_packages > 0) {
        out.appendSlice(sep)?;
        writeCounted(out, in_packages, "place in a package", "places in packages")?;
        writePackages(allocator, out, &listing.hidden_by_package)?;
        sep = ", ";
    }
    if (listing.without_fix > 0) {
        out.appendSlice(sep)?;
        writeCounted(out, listing.without_fix, "place that needs no fix", "places that need no fix")?;
    }
    out.appendSlice(". --explain=json lists everything.\n")?;
}
pub fn writeNextStep(
    out: *std.array_list.Managed(u8), listing: *const Listing, causes: []const Cause, total_not_free: u64,
    positions: *const PositionsView,
)! {
    if (listing.shown.items.len == 0) {
        if (listing.without_fix > 0) {
            out.appendSlice("Nothing to fix. The slower code runs once, reads each value once, costs little or belongs to Bun.")?;
        } else if (total_not_free > 0) {
            out.appendSlice("The compiler recorded no reason for the slower accesses. This is a bug in Bun. Report it at https://github.com/oven-sh/bun/issues")?;
        } else { out.appendSlice("Nothing to fix. The compiler found no slow code.")?; }
        return;
    }
    if (listing.warnings == 0) {
        out.appendSlice("No warnings. Each note says when a fix is worth it.")?;
    } else if (listing.warnings == 1) {
        out.appendSlice("1 warning: it slows down a loop. Fix it, then run this again.")?;
    } else {
        writeCount(out, listing.warnings)?;
        out.appendSlice(" warnings: they slow down loops. Start with ")?;
        const first = causes[listing.shown.items[0]];
        let wrote_pos = false;
        if (p := first.position) {
            if (shown := positions.resolve(p)) { writeShownPosition(out, shown)?; wrote_pos = true; }
        }
        if (!wrote_pos) out.appendSlice("the first")?;
        out.appendSlice(", then run this again.")?;
    }
}
pub fn collectText(
    allocator: std.mem.Allocator, causes: []const Cause, total_not_free: u64, names: *const NamesView,
    positions: *const PositionsView, out: *std.array_list.Managed(ReportEntry),
)! {
    let listing = listCauses(allocator, causes, names, positions)?;
    defer listing.~init();
    if (listing.shown.items.len > 0) {
        let heading = std.array_list.Managed(u8).init(allocator);
        errdefer heading.deinit();
        heading.appendSlice("These lines make your compiled program slower, worst first. It works the same either way.")?;
        out.append(ReportEntry.initLine(allocator, .Text, move heading))?;
    }
    for (ci of listing.shown.items) { let entry = textEntry(allocator, &causes[ci], names, positions)?; out.append(move entry)?; }
    let closing = std.array_list.Managed(u8).init(allocator);
    errdefer closing.deinit();
    writeHiddenCounts(allocator, *closing, &listing)?;
    writeNextStep(*closing, &listing, causes, total_not_free, positions)?;
    out.append(ReportEntry.initLine(allocator, .Text, move closing))?;
}
pub fn collectJson(
    allocator: std.mem.Allocator, causes: []const Cause, names: *const NamesView, positions: *const PositionsView,
    out: *std.array_list.Managed(ReportEntry),
)! {
    let ranked = rankCauseIndices(allocator, causes, false, names)?;
    defer ranked.deinit();
    let idx: usize = 0;
    while (idx < ranked.items.len) : (idx += 1) {
        let entry = jsonEntry(allocator, &causes[ranked.items[idx]], idx + 1, names, positions)?;
        out.append(move entry)?;
    }
}
