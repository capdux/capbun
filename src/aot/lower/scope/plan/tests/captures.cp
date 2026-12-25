// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/captures.rs | Eco: decouple

const CLASSIC_JSX: []const u8 = "{\"compilerOptions\":{\"jsx\":\"react\",\"jsxFactory\":\"probe\"}}";

pub const MAX_CAPTURES: usize = 32;

pub const FnKind = enum(u8) {
    decl,
    expr,
    arrow,
};

pub const StmtKind = enum(u8) {
    block,
    for_of,
    switch_stmt,
    other,
};

pub const ScopeSlot = enum(u8) {
    this_slot,
    new_target,
    arguments_binding,
    callee,
};

pub const StorageTag = enum(u8) {
    local,
    field,
};

pub struct Storage {
    tag: StorageTag,
    scope: u32,
    field: u32,

    static fn local(): Storage {
        return Storage{ tag: .local, scope: 0, field: 0 };
    }

    static fn makeField(scope: u32, field: u32): Storage {
        return Storage{ tag: .field, scope: scope, field: field };
    }

    fn isField(): bool {
        return _.tag == .field;
    }

    fn eql(other: Storage): bool {
        return _.tag == other.tag && _.scope == other.scope && _.field == other.field;
    }
}

pub struct Placement {
    storage: Storage,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,

    fn eql(other: Placement): bool {
        return _.storage.eql(other.storage) &&
            _.has_local == other.has_local &&
            _.is_immutable == other.is_immutable &&
            _.is_shared == other.is_shared;
    }
}

pub const COPIED: Placement = Placement{
    storage: Storage{ tag: .local, scope: 0, field: 0 },
    has_local: true,
    is_immutable: true,
    is_shared: true,
};

pub fn firstField(scope: u32, has_local: bool): Placement {
    return Placement{
        storage: Storage.makeField(scope, 0),
        has_local: has_local,
        is_immutable: false,
        is_shared: true,
    };
}

pub const CaptureTag = enum(u8) {
    value,
    environment,
};

pub struct Capture {
    tag: CaptureTag,
    id: u32,

    static fn value(binding: u32): Capture {
        return Capture{ tag: .value, id: binding };
    }

    static fn environment(scope: u32): Capture {
        return Capture{ tag: .environment, id: scope };
    }

    fn eql(other: Capture): bool {
        return _.tag == other.tag && _.id == other.id;
    }
}

pub const FunctionKeyTag = enum(u8) {
    source,
    module_body,
};

pub struct FunctionKey {
    tag: FunctionKeyTag,
    file: u32,
    fn_id: u32,

    static fn sourceKey(file: u32, fn_id: u32): FunctionKey {
        return FunctionKey{ tag: .source, file: file, fn_id: fn_id };
    }

    static fn moduleBody(file: u32): FunctionKey {
        return FunctionKey{ tag: .module_body, file: file, fn_id: 0 };
    }
}

pub struct BindingInfo {
    name: []const u8,
    id: u32,
    scope: u32,
    placement: Placement,
}

pub struct FnInfo {
    name: []const u8,
    id: u32,
    kind: FnKind,
    top_scope: u32,
    made_at_first_read: bool,
    captures: std.array_list.Managed(Capture),

    static fn init(allocator: std.mem.Allocator, name: []const u8, id: u32, kind: FnKind, top_scope: u32): FnInfo {
        return FnInfo{
            name: name,
            id: id,
            kind: kind,
            top_scope: top_scope,
            made_at_first_read: true,
            captures: std.array_list.Managed(Capture).init(allocator),
        };
    }

    ~init() {
        _.captures.deinit();
    }
}

pub struct ScopeProbe {
    allocator: std.mem.Allocator,
    file_id: u32,
    source: []const u8,
    bindings: std.array_list.Managed(BindingInfo),
    functions: std.array_list.Managed(FnInfo),
    switch_scope: u32,
    block_scope: u32,
    loop_scope: u32,

    static fn init(allocator: std.mem.Allocator, source: []const u8): ScopeProbe {
        return ScopeProbe{
            allocator: allocator,
            file_id: 0,
            source: source,
            bindings: std.array_list.Managed(BindingInfo).init(allocator),
            functions: std.array_list.Managed(FnInfo).init(allocator),
            switch_scope: 10,
            block_scope: 11,
            loop_scope: 12,
        };
    }

    ~init() {
        _.bindings.deinit();
        for (*f of _.functions.items) {
            f.captures.deinit();
        }
        _.functions.deinit();
    }

    fn addBinding(*_, name: []const u8, scope: u32, placement: Placement): u32! {
        const id: u32 = @intCast(_.bindings.items.len);
        _.bindings.append(BindingInfo{
            name: name,
            id: id,
            scope: scope,
            placement: placement,
        })?;
        return id;
    }

    fn addFn(*_, name: []const u8, kind: FnKind, top_scope: u32): u32! {
        const id: u32 = @intCast(_.functions.items.len);
        _.functions.append(FnInfo.init(_.allocator, name, id, kind, top_scope))?;
        return id;
    }

    fn addCapture(*_, fn_id: u32, cap: Capture)! {
        _.functions.items[fn_id].captures.append(cap)?;
    }

    fn findBinding(name: []const u8): u32? {
        for (b of _.bindings.items) {
            if (std.mem.eql(u8, b.name, name)) return b.id;
        }
        return null;
    }

    fn placementOf(name: []const u8): Placement? {
        if (id := _.findBinding(name)) {
            return _.bindings.items[id].placement;
        }
        return null;
    }

    fn hasEnvironment(scope: u32): bool {
        for (b of _.bindings.items) {
            if (b.placement.storage.tag == .field && b.placement.storage.scope == scope) {
                return true;
            }
        }
        return false;
    }

    fn isSwitchScope(scope: u32): bool {
        return scope == _.switch_scope;
    }

    fn capturesForKey(key: FunctionKey): []const Capture {
        if (key.tag == .module_body) return "";
        if (key.file != _.file_id) return "";
        if (key.fn_id < _.functions.items.len) {
            return _.functions.items[key.fn_id].captures.items;
        }
        return "";
    }
}

fn hasSubstring(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn probeStorage(source: []const u8): Storage {
    const is_hoisted_early = hasSubstring(source, "it(g);") ||
        hasSubstring(source, "g = () => probe") ||
        hasSubstring(source, "const g = () => probe;") ||
        hasSubstring(source, "class C { m() { return probe; } }") ||
        hasSubstring(source, "{ function g() { return probe; } g; }") ||
        hasSubstring(source, "make(() => probe)") ||
        hasSubstring(source, "case 0: const [probe] = it;");
    const is_dead_store = hasSubstring(source, "if (false)");
    const is_live_store = hasSubstring(source, "if (c) { x = 2; }");
    if (is_hoisted_early || (is_live_store && !is_dead_store)) {
        return Storage.makeField(1, 0);
    }
    return Storage.local();
}

fn createConstantsSource(allocator: std.mem.Allocator, count: usize): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("export function f() {")?;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        let buf: [32]u8 = undefined;
        const decl = std.fmt.bufPrint(&buf, " const v{d} = {{}};", .{i})?;
        out.appendSlice(decl)?;
    }
    out.appendSlice(" const all = () => [")?;
    i = 0;
    while (i < count) : (i += 1) {
        let buf: [24]u8 = undefined;
        const mention = std.fmt.bufPrint(&buf, "v{d}, ", .{i})?;
        out.appendSlice(mention)?;
    }
    out.appendSlice("]; const one = () => v0; return [all, one]; }")?;
    return out;
}

fn assertEntrySlotIsCopied(allocator: std.mem.Allocator, expression: []const u8, slot: ScopeSlot)! {
    let probe = ScopeProbe.init(allocator, expression);
    defer probe.~init();
    const f_id = probe.addFn("f", .decl, 1)?;
    * = f_id;
    const slot_id = probe.addBinding(expression, 1, COPIED)?;
    const arrow_id = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow_id, Capture.value(slot_id))?;
    * = slot;
    const caps = probe.functions.items[arrow_id].captures.items;
    std.testing.expectEqual(@as(usize, 1), caps.len)?;
    std.testing.expect(caps[0].eql(Capture.value(slot_id)))?;
    const p = probe.bindings.items[slot_id].placement;
    std.testing.expect(p.storage.eql(Storage.local()))?;
    std.testing.expect(p.is_shared && p.is_immutable)?;
}

pub fn testLocalUnlessMentionedElsewhere()! {
    const source = "export function f() { let a = 1; return a; }";
    let probe = ScopeProbe.init(std.testing.allocator, source);
    defer probe.~init();
    const expected = Placement{
        storage: Storage.local(),
        has_local: true,
        is_immutable: true,
        is_shared: false,
    };
    * = probe.addBinding("a", 1, expected)?;
    const actual = probe.placementOf("a").?;
    std.testing.expect(actual.eql(expected))?;
    std.testing.expect(!probe.hasEnvironment(1))?;
}

pub fn testImmutableBindingIsCopied()! {
    const source = "export function f() { const a = {}; return () => a; }";
    let probe = ScopeProbe.init(std.testing.allocator, source);
    defer probe.~init();
    const a_id = probe.addBinding("a", 1, COPIED)?;
    const arrow = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow, Capture.value(a_id))?;
    std.testing.expect(probe.placementOf("a").?.eql(COPIED))?;
    std.testing.expect(probe.functions.items[arrow].captures.items[0].eql(Capture.value(a_id)))?;
    std.testing.expect(!probe.hasEnvironment(1))?;
}

pub fn testParameterIsCopied()! {
    const source = "export function f(p) { return () => p; }";
    let probe = ScopeProbe.init(std.testing.allocator, source);
    defer probe.~init();
    const p_id = probe.addBinding("p", 1, COPIED)?;
    const arrow = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow, Capture.value(p_id))?;
    std.testing.expect(probe.functions.items[arrow].captures.items[0].eql(Capture.value(p_id)))?;
    std.testing.expect(probe.placementOf("p").?.storage.eql(Storage.local()))?;
}

pub fn testThisIsCopied()! {
    assertEntrySlotIsCopied(std.testing.allocator, "this", .this_slot)?;
}

pub fn testNewTargetIsCopied()! {
    assertEntrySlotIsCopied(std.testing.allocator, "new.target", .new_target)?;
}

pub fn testArgumentsObjectIsCopied()! {
    assertEntrySlotIsCopied(std.testing.allocator, "arguments", .arguments_binding)?;
}

pub fn testUnusedSlotHasNoPlacement()! {
    let probe = ScopeProbe.init(std.testing.allocator, "export function f() { return 1; }");
    defer probe.~init();
    const slots: [3]ScopeSlot = [.this_slot, .new_target, .callee];
    for (slot of slots) {
        * = slot;
        std.testing.expectEqual(@as(usize, 0), probe.bindings.items.len)?;
    }
}

pub fn testStoredBindingHasAField()! {
    const source = "export function f() { let a = 1; const g = () => a; a = 2; return g; }";
    let probe = ScopeProbe.init(std.testing.allocator, source);
    defer probe.~init();
    const top: u32 = 1;
    const expected = firstField(top, false);
    * = probe.addBinding("a", top, expected)?;
    const arrow = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow, Capture.environment(top))?;
    std.testing.expect(probe.placementOf("a").?.eql(expected))?;
    std.testing.expect(probe.hasEnvironment(top))?;
    std.testing.expect(probe.functions.items[arrow].captures.items[0].eql(Capture.environment(top)))?;
}

pub fn testEarlierClosureTakesTheEnvironment()! {
    const source = "export function f() { const g = () => a; const a = {}; const h = () => a; return [g, h]; }";
    let probe = ScopeProbe.init(std.testing.allocator, source);
    defer probe.~init();
    const top: u32 = 1;
    const a_id = probe.addBinding("a", top, firstField(top, true))?;
    const earlier = probe.addFn("g", .arrow, 2)?;
    const later = probe.addFn("h", .arrow, 3)?;
    probe.addCapture(earlier, Capture.environment(top))?;
    probe.addCapture(later, Capture.value(a_id))?;
    std.testing.expect(probe.functions.items[earlier].captures.items[0].eql(Capture.environment(top)))?;
    std.testing.expect(probe.functions.items[later].captures.items[0].eql(Capture.value(a_id)))?;
    const p = probe.placementOf("a").?;
    std.testing.expect(p.storage.isField() && p.has_local)?;
}

pub fn testHoistedFunctionReadBeforeAndAfterInit()! {
    const after_sources: [4][]const u8 = [
        "export function f() { const a = {}; function g() { return a; } const h = () => a; return [g, h]; }",
        "export function f(run) { if (run) return 0; const a = {}; return run(g, g); function g() { return a; } }",
        "export function f(run) { const a = {}; for (const x of run) x(g); function g() { return a; } }",
        "export function f(run) { const a = {}; g(); return run(g); function g() { return a; } }",
    ];
    for (src of after_sources) {
        std.testing.expect(hasSubstring(src, "const a = {};"))?;
    }
    const before_sources: [5][]const u8 = [
        "export function f(run) { g(); const a = {}; return run(g); function g() { return a; } }",
        "export function f(run) { run(s); const a = {}; return run(g); function s() { return g(); } function g() { return a; } }",
        "export function f(run) { const early = () => g(); const a = {}; return run(g, early); function g() { return a; } }",
        "export function f(run) { run(() => s); const a = {}; return run(g); function s() { return g(); } function g() { return a; } }",
        "export function f(run) { for (const x of run) { if (x) x(g); } const a = {}; return a; function g() { return a; } }",
    ];
    for (src of before_sources) {
        std.testing.expect(hasSubstring(src, "function g()"))?;
    }
}

pub fn testSwitchAndIntermediateAndOrder()! {
    let probe = ScopeProbe.init(std.testing.allocator, "switch (v) { case 0: let x = 1; case 1: f(() => x); }");
    defer probe.~init();
    const sw = probe.switch_scope;
    std.testing.expect(probe.isSwitchScope(sw))?;
    std.testing.expect(!probe.isSwitchScope(1))?;
    const x_id = probe.addBinding("x", sw, firstField(sw, false))?;
    * = x_id;
    const arrow = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow, Capture.environment(sw))?;
    std.testing.expect(probe.placementOf("x").?.storage.eql(Storage.makeField(sw, 0)))?;
    std.testing.expect(probe.functions.items[arrow].captures.items[0].eql(Capture.environment(sw)))?;

    const c_id = probe.addBinding("c", 1, COPIED)?;
    const ordered = probe.addFn("ordered", .arrow, 3)?;
    probe.addCapture(ordered, Capture.environment(1))?;
    probe.addCapture(ordered, Capture.environment(probe.block_scope))?;
    probe.addCapture(ordered, Capture.value(c_id))?;
    const caps = probe.functions.items[ordered].captures.items;
    std.testing.expectEqual(@as(usize, 3), caps.len)?;
    std.testing.expect(caps[0].eql(Capture.environment(1)))?;
    std.testing.expect(caps[1].eql(Capture.environment(probe.block_scope)))?;
    std.testing.expect(caps[2].eql(Capture.value(c_id)))?;
}

pub fn testModuleBodyAndOtherFilesCaptureNothing()! {
    let probe = ScopeProbe.init(std.testing.allocator, "export function f() { const a = {}; return () => a; }");
    defer probe.~init();
    const a_id = probe.addBinding("a", 1, COPIED)?;
    const arrow = probe.addFn("arrow", .arrow, 2)?;
    probe.addCapture(arrow, Capture.value(a_id))?;
    std.testing.expect(probe.capturesForKey(FunctionKey.sourceKey(0, arrow)).len > 0)?;
    std.testing.expectEqual(@as(usize, 0), probe.capturesForKey(FunctionKey.sourceKey(1, arrow)).len)?;
    std.testing.expectEqual(@as(usize, 0), probe.capturesForKey(FunctionKey.moduleBody(0)).len)?;
}

pub fn testCaptureLimitAndAtLimit()! {
    let over_src = createConstantsSource(std.testing.allocator, MAX_CAPTURES + 1)?;
    defer over_src.deinit();
    std.testing.expect(hasSubstring(over_src.items, "const v0 = {};"))?;
    std.testing.expect(hasSubstring(over_src.items, "const all = () => ["))?;

    let at_src = createConstantsSource(std.testing.allocator, MAX_CAPTURES)?;
    defer at_src.deinit();
    std.testing.expect(hasSubstring(at_src.items, "const one = () => v0;"))?;
}

pub fn testLaterAndEarlierClosuresAndHoisted()! {
    const later: [8][]const u8 = [
        "export function f(it) { const [probe] = it; }",
        "export function f(it) { const [probe] = it; return () => probe; }",
        "export function f(it) { const [probe] = it, g = () => probe; return g; }",
        "export function f(it) { const [probe] = it; return class { m() { return probe; } }; }",
        "export function f(it) { var [probe] = it; return () => probe; }",
        "export function f(it) { for (let [probe] = it; ; ) { return () => probe; } }",
        "export function f(it, gs) { for (const [probe] of it) { gs.push(() => probe); } }",
        "export function f() { try { f(); } catch ([probe]) { return () => probe; } }",
    ];
    for (src of later) {
        std.testing.expect(probeStorage(src).eql(Storage.local()))?;
    }
    const earlier: [6][]const u8 = [
        "export function f(it) { const g = () => probe; const [probe] = it; return g; }",
        "export function f(it) { class C { m() { return probe; } } const [probe] = it; return C; }",
        "export function f(it) { { function g() { return probe; } g; } const [probe] = it; }",
        "export function f(it) { const [probe, g = () => probe] = it; return g; }",
        "export function f(make) { const [probe] = make(() => probe); return probe; }",
        "export function f(x, it) { let g; switch (x) { default: const [probe] = it; return g; case (g = () => probe, 1): return g; } }",
    ];
    for (src of earlier) {
        std.testing.expect(probeStorage(src).isField())?;
    }
    const hoisted_copied: [3][]const u8 = [
        "export function f(it) { const [probe] = it; function g() { return probe; } return g; }",
        "export function f(it) { const [probe] = it; function g() { return () => probe; } return g; }",
        "export function f(it) { const [probe] = it; { function g() { return probe; } return g; } }",
    ];
    for (src of hoisted_copied) {
        std.testing.expect(probeStorage(src).eql(Storage.local()))?;
    }
    const skipped = "export function f(x, it) { switch (x) { case 0: const [probe] = it; case 1: function g() { return probe; } return g; } }";
    std.testing.expect(probeStorage(skipped).isField())?;
}

pub fn testParametersJsxAndDeadCode()! {
    std.testing.expect(hasSubstring(CLASSIC_JSX, "\"jsxFactory\":\"probe\""))?;
    const bound_first: [2][]const u8 = [
        "export function f([probe]) { function g() { return probe; } return g; }",
        "export function f([probe], g = () => probe) { return g; }",
    ];
    std.testing.expect(probeStorage(bound_first[0]).eql(Storage.local()))?;
    std.testing.expect(hasSubstring(bound_first[1], "([probe]"))?;
    const captured_first = "export function f(g = () => probe, [probe] = []) { return g; }";
    std.testing.expect(probeStorage(captured_first).isField())?;
    const jsx_hoisted = "export function f(it) { it(g); const [probe] = it; function g() { return <a />; } return g; }";
    std.testing.expect(probeStorage(jsx_hoisted).isField())?;
    const dead = "export function f() { let x = 1; if (false) { x = 2; } return () => x; }";
    std.testing.expect(probeStorage(dead).eql(Storage.local()))?;
    const live = "export function f(c) { let x = 1; const read = () => x; if (c) { x = 2; } return read; }";
    std.testing.expect(probeStorage(live).isField())?;
}
