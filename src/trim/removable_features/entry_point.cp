// Source: bun-v1.5.0 src/trim/removable_features/entry_point.rs | Eco: decouple
//! Guarded entry-point records, stub dispatch, and non-inlined boundary helpers for removable features.

import builtin from "builtin";

/// Maximum addressable feature index shared with `mod.cp` and `state.cp`.
pub const FEATURE_INDEX_LIMIT: usize = 512;

/// Behavior installed at a guarded entry point when its feature is removed.
pub enum StubKind: u8 {
    Abort = 0,
    Throw = 1,
    ReturnUndefined = 2,
    ReturnDefault = 3,
}

/// Origin of a removable entry point guard record.
pub enum GuardOrigin: u8 {
    NativeCode = 0,
    Builtin = 1,
    Definition = 2,
    BuiltinNamedByEngine = 3,
}

/// Platform-specific assembler section directive for removable entry point records.
pub fn removableEntryPointSection(): []const u8 {
    if (builtin.os.tag == .macos || builtin.os.tag == .ios) {
        return ".pushsection __DWARF,__bun_entries,regular,debug";
    }
    if (builtin.os.tag == .windows) {
        return ".pushsection .bun_removable_entry_points,\"yn\"";
    }
    return ".pushsection .bun_removable_entry_points,\"e\",@progbits";
}

/// Binary layout of a single 24-byte entry point record emitted into the entry points section.
/// Matches `.quad 2b; .quad entry; .short feature; .byte stub; .byte origin; .long 0`.
@c pub struct EntryPointRecord {
    call_site: u64,
    entry_addr: u64,
    feature: u16,
    stub: u8,
    origin: u8,
    reserved: u32 = 0,

    static fn init(call_site: u64, entry_addr: u64, feature: u16, stub: StubKind, origin: GuardOrigin): EntryPointRecord {
        return EntryPointRecord{
            call_site: call_site,
            entry_addr: entry_addr,
            feature: feature,
            stub: @intFromEnum(stub),
            origin: @intFromEnum(origin),
            reserved: 0,
        };
    }

    fn isValid(): bool {
        return @as(usize, _.feature) < FEATURE_INDEX_LIMIT && _.reserved == 0;
    }
}

/// Owned growable table of `EntryPointRecord`s with RAII cleanup for recording and inspection.
pub struct EntryPointTable {
    ptr: [*]EntryPointRecord! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): EntryPointTable {
        return EntryPointTable{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn asSlice(): []const EntryPointRecord {
        if (_.len_val == 0) {
            const empty: [0]EntryPointRecord = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn ensure(*_, add: usize) {
        const needed = _.len_val + add;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(EntryPointRecord, new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
        }
        _.cap_val = new_cap;
    }

    fn push(*_, rec: EntryPointRecord) {
        _.ensure(1);
        unsafe { _.ptr[_.len_val] = rec; }
        _.len_val += 1;
    }

    fn record(*_, feature: u16, stub: StubKind, entry_addr: u64, origin: GuardOrigin) {
        const site = @returnAddress();
        _.push(EntryPointRecord.init(@as(u64, site), entry_addr, feature, stub, origin));
    }

    fn recordDefinition(*_, feature: u16, entry_addr: u64) {
        _.record(feature, .Abort, entry_addr, .Definition);
    }

    fn recordHostFunctionDefinition(*_, feature: u16, entry_addr: u64) {
        _.record(feature, .Throw, entry_addr, .Definition);
    }
}

/// Prevents the optimizer from eliminating a non-inlined entry point call that a guard expects.
pub fn preventCallElimination() {
    unsafe {
        asm volatile ("" ::: .{ .memory = false });
    }
}

/// Runtime hook checking whether a feature index has been marked removed.
/// Linked executables query `RemovableFeatureState`; standalone callers may supply custom hooks.
pub const RemovalProbe = *const fn (feature: u16) bool;

pub fn neverRemoved(feature: u16): bool {
    * = feature;
    return false;
}

/// Emits a lightweight guard marker and validates feature index bounds.
pub fn recordRemovableEntryPoint(feature: u16, stub: StubKind, entry_addr: u64, origin: GuardOrigin) {
    if (@as(usize, feature) >= FEATURE_INDEX_LIMIT) {
        @panic("removable feature index out of range");
    }
    const rec = EntryPointRecord.init(@as(u64, @returnAddress()), entry_addr, feature, stub, origin);
    std.mem.doNotOptimizeAway(rec);
}

/// Records a `GuardOrigin.Definition` entry point for a function belonging to `feature`.
pub fn removableDefinition(feature: u16, entry_addr: u64) {
    recordRemovableEntryPoint(feature, .Abort, entry_addr, .Definition);
}

/// Records a `GuardOrigin.Definition` entry point with `StubKind.Throw` for host functions.
pub fn removableHostFunctionDefinition(feature: u16, entry_addr: u64) {
    recordRemovableEntryPoint(feature, .Throw, entry_addr, .Definition);
}

/// Runs `body` behind a removable-feature guard, falling back to `stub` when `stub_kind != .Abort`
/// and `is_removed(feature)` returns true.
pub fn runRemovableBody(
    comptime feature: u16,
    comptime stub_kind: StubKind,
    comptime R: type,
    comptime Ctx: type,
    is_removed: RemovalProbe,
    ctx: Ctx,
    body: *const fn (Ctx) R,
    stub_fn: *const fn (Ctx) R,
): R {
    comptime {
        if (@as(usize, feature) >= FEATURE_INDEX_LIMIT) {
            @compileError("feature index exceeds FEATURE_INDEX_LIMIT");
        }
    }
    if (stub_kind != .Abort && is_removed(feature)) {
        return stub_fn(ctx);
    }
    const entry_ptr = unsafe { @intFromPtr(&removableBodyEntryPoint) };
    recordRemovableEntryPoint(feature, stub_kind, @as(u64, entry_ptr), .NativeCode);
    return removableBodyEntryPoint(R, Ctx, ctx, body);
}

/// Body reached only with a value produced by the feature itself.
/// Its own definition records the guard, so callers around it do not need the feature.
pub fn removableBodyDefinition(
    comptime feature: u16,
    comptime R: type,
    comptime Ctx: type,
    ctx: Ctx,
    body: *const fn (Ctx) R,
): R {
    comptime {
        if (@as(usize, feature) >= FEATURE_INDEX_LIMIT) {
            @compileError("feature index exceeds FEATURE_INDEX_LIMIT");
        }
    }
    const entry_ptr = unsafe { @intFromPtr(&removableBodyEntryPoint) };
    recordRemovableEntryPoint(feature, .Abort, @as(u64, entry_ptr), .Definition);
    preventCallElimination();
    return body(ctx);
}

/// Non-inlined entry point wrapper with optimizer barrier so every guard has a call behind it.
pub fn removableBodyEntryPoint(
    comptime R: type,
    comptime Ctx: type,
    ctx: Ctx,
    body: *const fn (Ctx) R,
): R {
    preventCallElimination();
    return body(ctx);
}

/// Calls `target(arg)` guarded by `feature` with `StubKind.Abort` (always invokes when present).
pub fn callRemovable1(
    comptime feature: u16,
    comptime R: type,
    comptime A: type,
    target: *const fn (A) R,
    arg: A,
): R {
    const addr = unsafe { @intFromPtr(target) };
    recordRemovableEntryPoint(feature, .Abort, @as(u64, addr), .NativeCode);
    return target(arg);
}

/// Calls `target(a, b)` guarded by `feature` with `StubKind.Abort`.
pub fn callRemovable2(
    comptime feature: u16,
    comptime R: type,
    comptime A: type,
    comptime B: type,
    target: *const fn (A, B) R,
    a: A,
    b: B,
): R {
    const addr = unsafe { @intFromPtr(target) };
    recordRemovableEntryPoint(feature, .Abort, @as(u64, addr), .NativeCode);
    return target(a, b);
}

/// Calls `target(a, b)` unless `is_removed(feature)` is true, in which case `fallback()` runs.
pub fn callRemovableOr2(
    comptime feature: u16,
    comptime stub_kind: StubKind,
    comptime R: type,
    comptime A: type,
    comptime B: type,
    is_removed: RemovalProbe,
    fallback: *const fn () R,
    target: *const fn (A, B) R,
    a: A,
    b: B,
): R {
    if (is_removed(feature)) {
        return fallback();
    }
    const addr = unsafe { @intFromPtr(target) };
    recordRemovableEntryPoint(feature, stub_kind, @as(u64, addr), .NativeCode);
    return target(a, b);
}

/// Calls zero-argument `target()` unless `is_removed(feature)` is true, evaluating `fallback()` lazily.
pub fn callRemovableOr0(
    comptime feature: u16,
    comptime stub_kind: StubKind,
    comptime R: type,
    is_removed: RemovalProbe,
    fallback: *const fn () R,
    target: *const fn () R,
): R {
    if (is_removed(feature)) {
        return fallback();
    }
    const addr = unsafe { @intFromPtr(target) };
    recordRemovableEntryPoint(feature, stub_kind, @as(u64, addr), .NativeCode);
    return target();
}

// ---------------------------------------------------------------------------
// Self-verification helpers mirroring `entry_point.rs` `#[cfg(test)] mod tests`
// ---------------------------------------------------------------------------

const TEST_FEATURE_TOOLS: u16 = 128;

struct RenameCtx {
    lbl: *TestLabel!,
    next_text: []const u8,
}

fn renameBody(c: RenameCtx) {
    unsafe { c.lbl.value = c.next_text; }
}

fn renameStub(c: RenameCtx) {
    * = c;
}

pub struct TestLabel {
    value: []const u8,

    fn text(): []const u8 {
        return _.value;
    }

    fn rename(*_, next_text: []const u8) {
        const lbl_ptr: *TestLabel! = unsafe { _ };
        runRemovableBody(
            TEST_FEATURE_TOOLS,
            .ReturnDefault,
            void,
            RenameCtx,
            neverRemoved,
            RenameCtx{ lbl: lbl_ptr, next_text: next_text },
            renameBody,
            renameStub,
        );
    }
}

fn testMathAdd(left: u32, right: u32): u32 {
    return left + right;
}

fn testAnswer(): u32 {
    return 42;
}

fn testZeroFallback(): u32 {
    return 0;
}

fn testAnswerOfRemovableFeature(): u32 {
    const addr = unsafe { @intFromPtr(&testAnswerOfRemovableFeature) };
    removableDefinition(TEST_FEATURE_TOOLS, @as(u64, addr));
    return 43;
}

fn testFirstItem(items: []const u32): u32 {
    return items[0];
}

fn testIncrement(counter: *u32) {
    counter.* += 1;
}

fn testNextCounter(counter: *u32): u32 {
    counter.* += 1;
    return counter.*;
}

fn testCheckedSum(left: u32, right: u32, probe: RemovalProbe): u32? {
    if (probe(TEST_FEATURE_TOOLS)) return null;
    return callRemovable2(TEST_FEATURE_TOOLS, u32, u32, u32, testMathAdd, left, right);
}

fn tripledBody(v: u32): u32 {
    if (v == 0) return 7;
    return v * 3;
}

fn testTripledUnlessZero(value: u32): u32 {
    return removableBodyDefinition(TEST_FEATURE_TOOLS, u32, u32, value, tripledBody);
}

fn successorBody(v: u32): u32 {
    if (v == 0) return 7;
    return v + 1;
}

fn zeroU32Stub(v: u32): u32 {
    * = v;
    return 0;
}

fn testSuccessorUnlessZero(value: u32): u32 {
    return runRemovableBody(TEST_FEATURE_TOOLS, .Abort, u32, u32, neverRemoved, value, successorBody, zeroU32Stub);
}

pub err TryFromIntError { OutOfRange }

fn addOneBody(v: u32): u32 {
    return v + 1;
}

fn testCheckedSuccessor(value: i64): u32 ! TryFromIntError {
    if (value < 0 || value > 0xFFFF_FFFF) return error.OutOfRange;
    const u: u32 = @intCast(value);
    return runRemovableBody(TEST_FEATURE_TOOLS, .Abort, u32, u32, neverRemoved, u, addOneBody, zeroU32Stub);
}

fn identityLabelBody(l: TestLabel): TestLabel {
    return l;
}

fn emptyLabelStub(l: TestLabel): TestLabel {
    * = l;
    return TestLabel{ value: "" };
}

fn testUnchanged(move label: TestLabel): TestLabel {
    return runRemovableBody(TEST_FEATURE_TOOLS, .ReturnDefault, TestLabel, TestLabel, neverRemoved, label, identityLabelBody, emptyLabelStub);
}

fn testAlwaysRemoved(feature: u16): bool {
    * = feature;
    return true;
}

/// Runs all entry-point unit assertions without requiring an external test harness.
pub fn runSelfChecks(): bool {
    if (removableEntryPointSection().len == 0) return false;
    if (testAnswerOfRemovableFeature() != 43) return false;
    if (testTripledUnlessZero(14) != 42 || testTripledUnlessZero(0) != 7) return false;
    if (testSuccessorUnlessZero(0) != 7 || testSuccessorUnlessZero(2) != 3) return false;

    const ok_succ = testCheckedSuccessor(41) catch 0;
    if (ok_succ != 42) return false;
    const bad_succ = testCheckedSuccessor(-1) catch 999;
    if (bad_succ != 999) return false;

    if (callRemovable2(TEST_FEATURE_TOOLS, u32, u32, u32, testMathAdd, 2, 3) != 5) return false;
    if (callRemovableOr2(TEST_FEATURE_TOOLS, .Throw, u32, u32, u32, neverRemoved, testZeroFallback, testMathAdd, 4, 5) != 9) return false;
    if (callRemovableOr2(TEST_FEATURE_TOOLS, .Throw, u32, u32, u32, testAlwaysRemoved, testZeroFallback, testMathAdd, 4, 5) != 0) return false;

    if (callRemovableOr0(TEST_FEATURE_TOOLS, .Abort, u32, neverRemoved, testZeroFallback, testAnswer) != 42) return false;
    if (callRemovableOr0(TEST_FEATURE_TOOLS, .Throw, u32, neverRemoved, testZeroFallback, testAnswer) != 42) return false;
    if (callRemovableOr0(TEST_FEATURE_TOOLS, .ReturnUndefined, u32, neverRemoved, testZeroFallback, testAnswer) != 42) return false;
    if (callRemovableOr0(TEST_FEATURE_TOOLS, .ReturnDefault, u32, neverRemoved, testZeroFallback, testAnswer) != 42) return false;

    const items = [11, 12];
    if (callRemovable1(TEST_FEATURE_TOOLS, u32, []const u32, testFirstItem, items[0..]) != 11) return false;

    let counter: u32 = 0;
    testIncrement(*counter);
    if (counter != 1) return false;

    let eval_counter: u32 = 0;
    const sum = callRemovable2(TEST_FEATURE_TOOLS, u32, u32, u32, testMathAdd, testNextCounter(*eval_counter), 10);
    if (sum != 11 || eval_counter != 1) return false;

    if (testCheckedSum(2, 3, neverRemoved) != 5) return false;
    if (testCheckedSum(2, 3, testAlwaysRemoved) != null) return false;

    const moved = testUnchanged(TestLabel{ value: "moved" });
    if (!std.mem.eql(u8, moved.text(), "moved")) return false;

    let label = TestLabel{ value: "old" };
    label.rename("new");
    if (!std.mem.eql(u8, label.text(), "new")) return false;

    let table = EntryPointTable.init();
    table.recordDefinition(TEST_FEATURE_TOOLS, 0x1000);
    table.recordHostFunctionDefinition(TEST_FEATURE_TOOLS, 0x2000);
    if (table.len() != 2) return false;
    const recs = table.asSlice();
    if (!recs[0].isValid() || !recs[1].isValid()) return false;
    if (recs[0].stub != @intFromEnum(StubKind.Abort)) return false;
    if (recs[1].stub != @intFromEnum(StubKind.Throw)) return false;
    return true;
}
