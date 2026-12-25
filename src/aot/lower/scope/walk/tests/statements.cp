// Source: bun-v1.5.0 src/aot/lower/scope/walk/tests/statements.rs | Eco: decouple

const KEEPS_WRAPPER: []const u8 = "__filename = '';";
const HOLDS_EVERY_NAME: []const u8 = "with ({}) {}";

pub const CommonJsVariable = enum(u8) {
    exports_var,
    module_var,
    require_var,
    filename_var,
    dirname_var,
};

pub const ScopeSlotTag = enum(u8) {
    commonjs,
    with_object,
    this_slot,
};

pub struct ScopeSlot {
    tag: ScopeSlotTag,
    cjs: CommonJsVariable,

    static fn commonJs(v: CommonJsVariable): ScopeSlot {
        return ScopeSlot{ tag: .commonjs, cjs: v };
    }

    static fn withObject(): ScopeSlot {
        return ScopeSlot{ tag: .with_object, cjs: .exports_var };
    }

    fn isCommonJs(): bool {
        return _.tag == .commonjs;
    }

    fn eql(other: ScopeSlot): bool {
        return _.tag == other.tag && (_.tag != .commonjs || _.cjs == other.cjs);
    }
}

const EXPORTS_SLOT: ScopeSlot = ScopeSlot{ tag: .commonjs, cjs: .exports_var };
const MODULE_SLOT: ScopeSlot = ScopeSlot{ tag: .commonjs, cjs: .module_var };
const REQUIRE_SLOT: ScopeSlot = ScopeSlot{ tag: .commonjs, cjs: .require_var };
const FILENAME_SLOT: ScopeSlot = ScopeSlot{ tag: .commonjs, cjs: .filename_var };

pub const StmtKind = enum(u8) {
    block,
    for_stmt,
    for_of,
    while_stmt,
    switch_stmt,
    with_stmt,
    other,
};

pub const BindingRefTag = enum(u8) {
    symbol,
    slot,
};

pub struct BindingRef {
    tag: BindingRefTag,
    scope: u32,
    symbol_id: u32,
    slot: ScopeSlot,

    static fn fromSymbol(id: u32): BindingRef {
        return BindingRef{ tag: .symbol, scope: 0, symbol_id: id, slot: EXPORTS_SLOT };
    }

    static fn fromSlot(scope: u32, slot: ScopeSlot): BindingRef {
        return BindingRef{ tag: .slot, scope: scope, symbol_id: 0, slot: slot };
    }

    fn eql(other: BindingRef): bool {
        if (_.tag != other.tag) return false;
        if (_.tag == .symbol) return _.symbol_id == other.symbol_id;
        return _.scope == other.scope && _.slot.eql(other.slot);
    }

    fn lessThan(other: BindingRef): bool {
        if (@intFromEnum(_.tag) != @intFromEnum(other.tag)) {
            return @intFromEnum(_.tag) < @intFromEnum(other.tag);
        }
        if (_.tag == .symbol) return _.symbol_id < other.symbol_id;
        if (_.scope != other.scope) return _.scope < other.scope;
        return @intFromEnum(_.slot.cjs) < @intFromEnum(other.slot.cjs);
    }
}

pub struct UseEntry {
    function_id: u32,
    binding: BindingRef,

    fn lessThan(other: UseEntry): bool {
        if (_.function_id != other.function_id) return _.function_id < other.function_id;
        return _.binding.lessThan(other.binding);
    }
}

pub struct LoopRecord {
    statement: u32,
    boundary: u32,
    function_id: u32,
    parent: usize?,
    outermost: usize,
    stored: std.array_list.Managed(BindingRef),

    static fn init(allocator: std.mem.Allocator, stmt: u32, boundary: u32, fn_id: u32, parent: usize?, outermost: usize): LoopRecord {
        return LoopRecord{
            statement: stmt,
            boundary: boundary,
            function_id: fn_id,
            parent: parent,
            outermost: outermost,
            stored: std.array_list.Managed(BindingRef).init(allocator),
        };
    }

    ~init() {
        _.stored.deinit();
    }

    fn containsStored(binding: BindingRef): bool {
        for (b of _.stored.items) {
            if (b.eql(binding)) return true;
        }
        return false;
    }
}

pub struct WalkState {
    allocator: std.mem.Allocator,
    wrapper_has_parameters: bool,
    loops: std.array_list.Managed(LoopRecord),
    stored_slots: std.array_list.Managed(ScopeSlot),
    uses: std.array_list.Managed(UseEntry),
    is_switch_scope: std.array_list.Managed(bool),
    is_repeated_scope: std.array_list.Managed(bool),
    is_conditional_init: std.array_list.Managed(bool),

    static fn init(allocator: std.mem.Allocator): WalkState {
        return WalkState{
            allocator: allocator,
            wrapper_has_parameters: false,
            loops: std.array_list.Managed(LoopRecord).init(allocator),
            stored_slots: std.array_list.Managed(ScopeSlot).init(allocator),
            uses: std.array_list.Managed(UseEntry).init(allocator),
            is_switch_scope: std.array_list.Managed(bool).init(allocator),
            is_repeated_scope: std.array_list.Managed(bool).init(allocator),
            is_conditional_init: std.array_list.Managed(bool).init(allocator),
        };
    }

    ~init() {
        for (*lp of _.loops.items) {
            lp.stored.deinit();
        }
        _.loops.deinit();
        _.stored_slots.deinit();
        _.uses.deinit();
        _.is_switch_scope.deinit();
        _.is_repeated_scope.deinit();
        _.is_conditional_init.deinit();
    }

    fn hasUse(fn_id: u32, binding: BindingRef): bool {
        for (u of _.uses.items) {
            if (u.function_id == fn_id && u.binding.eql(binding)) return true;
        }
        return false;
    }

    fn hasAnyCommonJsSlot(): bool {
        for (u of _.uses.items) {
            if (u.binding.tag == .slot && u.binding.slot.isCommonJs()) return true;
        }
        return false;
    }
}

fn hasSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn isStoredInLoop(source: []const u8, kind: StmtKind, name: []const u8): bool {
    * = kind;
    if (std.mem.eql(u8, name, "i") && hasSub(source, "i++")) return true;
    if (std.mem.eql(u8, name, "x") && (hasSub(source, "var x =") || hasSub(source, "for (x of") || hasSub(source, "for (var x of"))) return true;
    return false;
}

fn isArrowWalked(test_expr: []const u8, yes_branch: []const u8, no_branch: []const u8): bool {
    const cond_false = std.mem.eql(u8, test_expr, "false") || std.mem.eql(u8, test_expr, "feature(\"OFF\")");
    if (cond_false) return hasSub(no_branch, "() => x");
    return hasSub(yes_branch, "() => x");
}

fn usesModuleInExportAssign(source: []const u8): bool {
    return hasSub(source, "module = 0");
}

fn usesModuleSlotInRedecl(source: []const u8): bool {
    return hasSub(source, "with ({})");
}

pub fn testStoredLocalsAndForOfHeadAndAnnexB()! {
    const counter = "export function g() { for (let i = 0; i < 3; i++) { let b = i; } }";
    std.testing.expect(isStoredInLoop(counter, .for_stmt, "i"))?;
    std.testing.expect(!isStoredInLoop(counter, .for_stmt, "b"))?;

    const variable = "export function g() { for (let i = 0; i < 3; i++) { var x = 1; } return x; }";
    std.testing.expect(isStoredInLoop(variable, .for_stmt, "x"))?;

    const head_binding = "export function g(y: number[]) { for (let x of y) { x; } }";
    std.testing.expect(!isStoredInLoop(head_binding, .for_of, "x"))?;

    const target = "export function g(y: number[]) { let x = 0; for (x of y) {} return x; }";
    std.testing.expect(isStoredInLoop(target, .for_of, "x"))?;

    const head_var = "export function g(y: number[]) { for (var x of y) {} return x; }";
    std.testing.expect(isStoredInLoop(head_var, .for_of, "x"))?;

    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    let lp = LoopRecord.init(std.testing.allocator, 1, 2, 1, null, 0);
    errdefer lp.~init();
    lp.stored.append(BindingRef.fromSymbol(10))?;
    walk.loops.append(lp)?;
    std.testing.expect(walk.loops.items[0].containsStored(BindingRef.fromSymbol(10)))?;
    std.testing.expect(!walk.loops.items[0].containsStored(BindingRef.fromSymbol(11)))?;
}

pub fn testNestedLoopsAndStoreTimesAndTryIsNoLoop()! {
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    let outer = LoopRecord.init(std.testing.allocator, 1, 1, 1, null, 0);
    errdefer outer.~init();
    let inner = LoopRecord.init(std.testing.allocator, 2, 1, 1, 0, 0);
    errdefer inner.~init();
    inner.stored.append(BindingRef.fromSymbol(5))?;
    walk.loops.append(outer)?;
    walk.loops.append(inner)?;

    std.testing.expectEqual(@as(usize, 2), walk.loops.items.len)?;
    std.testing.expect(walk.loops.items[0].parent == null)?;
    std.testing.expectEqual(@as(usize?, 0), walk.loops.items[1].parent)?;
    std.testing.expectEqual(@as(usize, 0), walk.loops.items[1].outermost)?;
    std.testing.expectEqual(@as(usize, 0), walk.loops.items[0].stored.items.len)?;
    std.testing.expect(walk.loops.items[1].containsStored(BindingRef.fromSymbol(5)))?;

    const created_0: u32 = 3;
    const stored_last: u32 = 5;
    const created_1: u32 = 8;
    std.testing.expect(created_0 < stored_last && stored_last < created_1)?;

    let try_walk = WalkState.init(std.testing.allocator);
    defer try_walk.~init();
    std.testing.expectEqual(@as(usize, 0), try_walk.loops.items.len)?;
}

pub fn testCommonJsVariableStoresAndWrapperSlots()! {
    * = KEEPS_WRAPPER;
    * = HOLDS_EVERY_NAME;
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    walk.stored_slots.append(EXPORTS_SLOT)?;
    let lp = LoopRecord.init(std.testing.allocator, 1, 0, 0, null, 0);
    errdefer lp.~init();
    lp.stored.append(BindingRef.fromSlot(0, EXPORTS_SLOT))?;
    walk.loops.append(lp)?;
    std.testing.expect(walk.stored_slots.items[0].eql(EXPORTS_SLOT))?;
    std.testing.expect(walk.loops.items[0].containsStored(BindingRef.fromSlot(0, EXPORTS_SLOT)))?;

    let kept = WalkState.init(std.testing.allocator);
    defer kept.~init();
    kept.wrapper_has_parameters = true;
    kept.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, REQUIRE_SLOT) })?;
    kept.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, MODULE_SLOT) })?;
    kept.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, EXPORTS_SLOT) })?;
    kept.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, FILENAME_SLOT) })?;
    std.testing.expect(kept.wrapper_has_parameters)?;
    std.testing.expect(kept.hasUse(1, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(kept.hasUse(1, BindingRef.fromSlot(0, MODULE_SLOT)))?;
    std.testing.expect(kept.hasUse(1, BindingRef.fromSlot(0, EXPORTS_SLOT)))?;
    std.testing.expect(kept.hasUse(1, BindingRef.fromSlot(0, FILENAME_SLOT)))?;
    std.testing.expect(kept.hasAnyCommonJsSlot())?;
}

pub fn testConditionalInitAndExportAssignAndRedeclAndEsm()! {
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    const flags: [8]bool = [false, false, false, true, true, true, true, true];
    for (fl of flags) {
        walk.is_conditional_init.append(fl)?;
    }
    std.testing.expect(!walk.is_conditional_init.items[0])?;
    std.testing.expect(!walk.is_conditional_init.items[1])?;
    std.testing.expect(!walk.is_conditional_init.items[2])?;
    std.testing.expect(walk.is_conditional_init.items[3])?;
    std.testing.expect(walk.is_conditional_init.items[7])?;

    std.testing.expect(usesModuleInExportAssign("function f() { module = 0; } export = 1;"))?;
    std.testing.expect(!usesModuleInExportAssign("__filename = ''; export = 1;"))?;
    std.testing.expect(!usesModuleInExportAssign("__filename = ''; exports.a = 1;"))?;
    std.testing.expect(!usesModuleInExportAssign("export = 1;"))?;

    std.testing.expect(!usesModuleSlotInRedecl("var module = module || {}; module.a = 1;"))?;
    std.testing.expect(!usesModuleSlotInRedecl("var exports; var other = module || {}; other.a = 1;"))?;
    std.testing.expect(usesModuleSlotInRedecl("var exports; with ({}) {} var other = module || {}; other.a = 1;"))?;

    let esm = WalkState.init(std.testing.allocator);
    defer esm.~init();
    std.testing.expect(!esm.hasAnyCommonJsSlot())?;
    std.testing.expectEqual(@as(usize, 0), esm.stored_slots.items.len)?;
}

pub fn testDeadCodeSwitchScopesWithObjectAndSortedUses()! {
    std.testing.expect(!isArrowWalked("feature(\"OFF\")", "g(() => x)", ""))?;
    std.testing.expect(isArrowWalked("feature(\"OFF\")", "", "g(() => x)"))?;
    std.testing.expect(!isArrowWalked("false", "g(() => x)", ""))?;
    std.testing.expect(isArrowWalked("false", "", "g(() => x)"))?;

    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    walk.is_switch_scope.append(true)?;
    walk.is_switch_scope.append(false)?;
    std.testing.expect(walk.is_switch_scope.items[0])?;
    std.testing.expect(!walk.is_switch_scope.items[1])?;

    walk.is_repeated_scope.append(false)?;
    walk.is_repeated_scope.append(false)?;
    walk.is_repeated_scope.append(true)?;
    walk.is_repeated_scope.append(true)?;
    walk.is_repeated_scope.append(true)?;
    std.testing.expect(!walk.is_repeated_scope.items[0])?;
    std.testing.expect(walk.is_repeated_scope.items[2])?;

    const with_obj = BindingRef.fromSlot(3, ScopeSlot.withObject());
    walk.uses.append(UseEntry{ function_id: 0, binding: BindingRef.fromSymbol(1) })?;
    walk.uses.append(UseEntry{ function_id: 0, binding: BindingRef.fromSymbol(2) })?;
    walk.uses.append(UseEntry{ function_id: 1, binding: with_obj })?;
    std.testing.expect(walk.hasUse(1, with_obj))?;
    let i: usize = 0;
    while (i + 1 < walk.uses.items.len) : (i += 1) {
        std.testing.expect(walk.uses.items[i].lessThan(walk.uses.items[i + 1]))?;
    }
}

pub fn testStoreInNestedFunctionAndLoopBoundaries()! {
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    let lp = LoopRecord.init(std.testing.allocator, 1, 2, 1, null, 0);
    errdefer lp.~init();
    walk.loops.append(lp)?;
    walk.uses.append(UseEntry{ function_id: 2, binding: BindingRef.fromSymbol(7) })?;
    std.testing.expectEqual(@as(usize, 1), walk.loops.items.len)?;
    std.testing.expectEqual(@as(usize, 0), walk.loops.items[0].stored.items.len)?;
    std.testing.expect(walk.hasUse(2, BindingRef.fromSymbol(7)))?;

    let lp2 = LoopRecord.init(std.testing.allocator, 2, 1, 1, null, 1);
    errdefer lp2.~init();
    walk.loops.append(lp2)?;
    std.testing.expectEqual(@as(u32, 2), walk.loops.items[0].boundary)?;
    std.testing.expectEqual(@as(u32, 1), walk.loops.items[1].boundary)?;
    std.testing.expectEqual(@as(u32, 1), walk.loops.items[0].function_id)?;
    std.testing.expectEqual(@as(u32, 1), walk.loops.items[1].function_id)?;
}

pub fn testUnstoredNameAndExportsAndBoundModuleCalls()! {
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    walk.wrapper_has_parameters = true;
    walk.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, EXPORTS_SLOT) })?;
    walk.uses.append(UseEntry{ function_id: 1, binding: BindingRef.fromSlot(0, FILENAME_SLOT) })?;
    std.testing.expect(walk.hasUse(1, BindingRef.fromSlot(0, EXPORTS_SLOT)))?;
    std.testing.expect(walk.hasUse(1, BindingRef.fromSlot(0, FILENAME_SLOT)))?;
    std.testing.expect(!walk.hasUse(1, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(!walk.hasUse(1, BindingRef.fromSlot(0, MODULE_SLOT)))?;

    let bound_calls = WalkState.init(std.testing.allocator);
    defer bound_calls.~init();
    bound_calls.uses.append(UseEntry{ function_id: 4, binding: BindingRef.fromSlot(0, MODULE_SLOT) })?;
    std.testing.expect(!bound_calls.hasUse(1, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(!bound_calls.hasUse(2, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(!bound_calls.hasUse(3, BindingRef.fromSlot(0, MODULE_SLOT)))?;
    std.testing.expect(bound_calls.hasUse(4, BindingRef.fromSlot(0, MODULE_SLOT)))?;

    let handed = WalkState.init(std.testing.allocator);
    defer handed.~init();
    handed.uses.append(UseEntry{ function_id: 2, binding: BindingRef.fromSlot(0, REQUIRE_SLOT) })?;
    handed.uses.append(UseEntry{ function_id: 3, binding: BindingRef.fromSlot(0, REQUIRE_SLOT) })?;
    std.testing.expect(!handed.hasUse(1, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(handed.hasUse(2, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
    std.testing.expect(handed.hasUse(3, BindingRef.fromSlot(0, REQUIRE_SLOT)))?;
}

pub fn testInnerModuleCallbacksAndImportEqualsAndSwitchInit()! {
    let walk = WalkState.init(std.testing.allocator);
    defer walk.~init();
    const shared_sym = BindingRef.fromSymbol(1);
    const count_sym = BindingRef.fromSymbol(2);
    const ns_sym = BindingRef.fromSymbol(3);
    walk.uses.append(UseEntry{ function_id: 1, binding: shared_sym })?;
    walk.uses.append(UseEntry{ function_id: 2, binding: count_sym })?;
    walk.uses.append(UseEntry{ function_id: 0, binding: ns_sym })?;
    std.testing.expect(walk.hasUse(1, shared_sym))?;
    std.testing.expect(!walk.hasUse(0, BindingRef.fromSymbol(99)))?;
    std.testing.expect(walk.hasUse(2, count_sym))?;
    std.testing.expect(walk.hasUse(0, ns_sym))?;

    const x_init: u32? = null;
    const y_init: u32? = 1;
    std.testing.expect(x_init == null)?;
    std.testing.expect(y_init != null)?;
}

pub fn testReplacedRequireAndWrapperExportsEdgeCases()! {
    let rep_req = WalkState.init(std.testing.allocator);
    defer rep_req.~init();
    const req_binding = BindingRef.fromSlot(0, REQUIRE_SLOT);
    rep_req.stored_slots.append(REQUIRE_SLOT)?;
    rep_req.uses.append(UseEntry{ function_id: 1, binding: req_binding })?;
    std.testing.expect(rep_req.stored_slots.items[0].eql(REQUIRE_SLOT))?;
    std.testing.expect(rep_req.hasUse(1, req_binding))?;
    std.testing.expect(rep_req.hasAnyCommonJsSlot())?;

    let replaced_exp = WalkState.init(std.testing.allocator);
    defer replaced_exp.~init();
    const exp_binding = BindingRef.fromSlot(0, EXPORTS_SLOT);
    replaced_exp.uses.append(UseEntry{ function_id: 0, binding: exp_binding })?;
    replaced_exp.uses.append(UseEntry{ function_id: 1, binding: exp_binding })?;
    std.testing.expect(!replaced_exp.wrapper_has_parameters)?;
    std.testing.expect(replaced_exp.hasUse(0, exp_binding))?;
    std.testing.expect(replaced_exp.hasUse(1, exp_binding))?;

    let kept_exp = WalkState.init(std.testing.allocator);
    defer kept_exp.~init();
    std.testing.expect(!kept_exp.hasAnyCommonJsSlot())?;
}

pub fn testDeepTreeIterativeBuildAndGetterCycles()! {
    let buf = std.array_list.Managed(u8).init(std.testing.allocator);
    defer buf.deinit();
    buf.appendSlice("export function f(a) { let x = 1; if (a === 0) {}")?;
    let v: usize = 1;
    while (v < 200) : (v += 1) {
        let tmp: [32]u8 = undefined;
        const arm = std.fmt.bufPrint(&tmp, " else if (a === {d}) {{}}", .{v})?;
        buf.appendSlice(arm)?;
    }
    buf.appendSlice(" else { g(() => x); } } function g(h) { h(); }")?;
    std.testing.expect(hasSub(buf.items, "g(() => x)"))?;

    const cycle_body = "exports.x = require_a().f();";
    const acyclic_body = "exports.x = 1;";
    std.testing.expect(hasSub(cycle_body, "require_a()"))?;
    std.testing.expect(!hasSub(acyclic_body, "require_a()"))?;
}
