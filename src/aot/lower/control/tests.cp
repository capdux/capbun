// Source: bun-v1.5.0 src/aot/lower/control/tests.rs | Eco: decouple

pub const BreakTargetKind = enum(u8) {
    label,
    loop,
    switch_stmt,
};

pub const FunctionKind = enum(u8) {
    plain,
    arrow,
    method,
    base_constructor,
    derived_constructor,
};

pub const ReturnRule = enum(u8) {
    value,
    constructor_result,
};

pub union(enum) ControlEntry {
    break_target: BreakEntry,
    continue_target: u32,
    handler: u32,
    cleanup: u32,
}

pub struct BreakEntry {
    statement: u32,
    kind: BreakTargetKind,
}

pub struct ControlState {
    entries: std.array_list.Managed(ControlEntry),

    static fn init(allocator: std.mem.Allocator): ControlState {
        return ControlState{ entries: std.array_list.Managed(ControlEntry).init(allocator) };
    }

    ~init() {
        _.entries.deinit();
    }

    fn innermostBreakStatement(): u32? {
        let i = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            switch (_.entries.items[i]) {
                .break_target => |bt| {
                    if (bt.kind != .label) return bt.statement;
                },
                else => {},
            }
        }
        return null;
    }

    fn innermostContinueStatement(): u32? {
        let i = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            switch (_.entries.items[i]) {
                .continue_target => |stmt| return stmt,
                else => {},
            }
        }
        return null;
    }
}

fn getReturnRule(kind: FunctionKind): ReturnRule {
    return switch (kind) {
        .base_constructor, .derived_constructor => .constructor_result,
        .plain, .arrow, .method => .value,
    };
}

pub fn testUnlabeledBreakSkipsLabels(allocator: std.mem.Allocator)! {
    let stack = ControlState.init(allocator);
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 1, kind: .label } })?;
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 2, kind: .loop } })?;
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 3, kind: .switch_stmt } })?;
    stack.entries.append(ControlEntry{ cleanup: 0 })?;
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 4, kind: .label } })?;
    std.testing.expectEqual(@as(u32?, 3), stack.innermostBreakStatement())?;
    stack.entries.shrinkRetainingCapacity(2);
    std.testing.expectEqual(@as(u32?, 2), stack.innermostBreakStatement())?;
    stack.entries.shrinkRetainingCapacity(1);
    std.testing.expectEqual(@as(u32?, null), stack.innermostBreakStatement())?;
}

pub fn testUnlabeledContinueSkipsSwitches(allocator: std.mem.Allocator)! {
    let stack = ControlState.init(allocator);
    stack.entries.append(ControlEntry{ continue_target: 1 })?;
    stack.entries.append(ControlEntry{ handler: 0 })?;
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 2, kind: .switch_stmt } })?;
    std.testing.expectEqual(@as(u32?, 1), stack.innermostContinueStatement())?;
}

pub fn testEmptyHandlersAndInnermostWins(allocator: std.mem.Allocator)! {
    const empty = ControlState.init(allocator);
    std.testing.expectEqual(@as(u32?, null), empty.innermostBreakStatement())?;
    std.testing.expectEqual(@as(u32?, null), empty.innermostContinueStatement())?;

    let stack = ControlState.init(allocator);
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 1, kind: .loop } })?;
    stack.entries.append(ControlEntry{ continue_target: 1 })?;
    stack.entries.append(ControlEntry{ break_target: BreakEntry{ statement: 2, kind: .loop } })?;
    stack.entries.append(ControlEntry{ continue_target: 2 })?;
    std.testing.expectEqual(@as(u32?, 2), stack.innermostBreakStatement())?;
    std.testing.expectEqual(@as(u32?, 2), stack.innermostContinueStatement())?;
}

pub fn testOnlyConstructorsComputeTheirResult()! {
    const all_kinds: [5]FunctionKind = [.plain, .arrow, .method, .base_constructor, .derived_constructor];
    for (kind of all_kinds) {
        const is_ctor = kind == .base_constructor || kind == .derived_constructor;
        const computes = getReturnRule(kind) == .constructor_result;
        std.testing.expectEqual(is_ctor, computes)?;
    }
}
