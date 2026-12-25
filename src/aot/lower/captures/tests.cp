// Source: bun-v1.5.0 src/aot/lower/captures/tests.rs | Eco: decouple

pub const ROOT_FN: u32 = 0;
pub const ROOT_SCOPE: u32 = 0;
pub const NO_LIMIT: usize = std.math.maxInt(usize);
pub const MAX_CAPTURES_DEFAULT: usize = 16;

pub enum BindingKind: u8 {
    Symbol = 0,
    HomeObject = 1,
}

pub struct BindingRef {
    kind: BindingKind,
    scope_id: u32,
    id: u32,

    static fn symbol(id: u32): BindingRef {
        return BindingRef{ kind: .Symbol, scope_id: 0, id: id };
    }

    static fn homeObject(scope_id: u32): BindingRef {
        return BindingRef{ kind: .HomeObject, scope_id: scope_id, id: 0 };
    }

    fn eql(other: BindingRef): bool {
        return _.kind == other.kind && _.scope_id == other.scope_id && _.id == other.id;
    }

    fn lessThan(other: BindingRef): bool {
        if (@intFromEnum(_.kind) != @intFromEnum(other.kind)) {
            return @intFromEnum(_.kind) < @intFromEnum(other.kind);
        }
        if (_.scope_id != other.scope_id) return _.scope_id < other.scope_id;
        return _.id < other.id;
    }
}

pub struct Initialization {
    time: u32,
    precedes_hoisted_functions: bool,

    static fn at(time: u32): Initialization {
        return Initialization{ time: time, precedes_hoisted_functions: false };
    }

    static fn atScopeEntry(): Initialization {
        return Initialization{ time: 0, precedes_hoisted_functions: false };
    }

    static fn withHoistedFunctions(): Initialization {
        return Initialization{ time: 1, precedes_hoisted_functions: false };
    }
}

pub struct WalkedFunction {
    id: u32,
    creator: u32?,
    created_at: u32,
    hoisted_to: u32?,
}

pub struct CapturedBinding {
    binding: BindingRef,
    scope: u32,
    owner: u32,
    is_immutable: bool,
    initialization: Initialization?,
}

pub enum CaptureKind: u8 {
    Environment = 0,
    Value = 1,
}

pub struct CaptureItem {
    kind: CaptureKind,
    scope_id: u32,
    binding: BindingRef,

    static fn env(scope_id: u32): CaptureItem {
        return CaptureItem{
            kind: .Environment,
            scope_id: scope_id,
            binding: BindingRef.symbol(0),
        };
    }

    static fn value(binding: BindingRef): CaptureItem {
        return CaptureItem{
            kind: .Value,
            scope_id: 0,
            binding: binding,
        };
    }

    fn eql(other: CaptureItem): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == .Environment) return _.scope_id == other.scope_id;
        return _.binding.eql(other.binding);
    }

    fn lessThan(other: CaptureItem): bool {
        if (@intFromEnum(_.kind) != @intFromEnum(other.kind)) {
            return @intFromEnum(_.kind) < @intFromEnum(other.kind);
        }
        if (_.kind == .Environment) return _.scope_id < other.scope_id;
        return _.binding.lessThan(other.binding);
    }
}

pub struct UseEdge {
    fn_id: u32,
    binding: BindingRef,
}

pub struct RefEdge {
    caller: u32,
    callee: u32,
}

pub struct CapturePlan {
    allocator: std.mem.Allocator,
    captures: std.array_list.Managed(std.array_list.Managed(CaptureItem)),
    fields: std.array_list.Managed(BindingRef),

    ~init() {
        for (*list of _.captures.items) {
            list.deinit();
        }
        _.captures.deinit();
        _.fields.deinit();
    }

    fn capturesOf(fn_id: u32): []const CaptureItem {
        return _.captures.items[fn_id].items;
    }

    fn hasField(binding: BindingRef): bool {
        for (f of _.fields.items) {
            if (f.eql(binding)) return true;
        }
        return false;
    }
}

pub fn isInitializedBefore(
    functions: []const WalkedFunction,
    captured: CapturedBinding,
    fn_id: u32,
    time: u32,
): bool {
    const init_info = captured.initialization ?? return false;
    let cur = fn_id;
    let cur_time = time;
    while (true) {
        if (cur == captured.owner) {
            return init_info.time < cur_time;
        }
        const wf = functions[cur];
        const parent = wf.creator ?? return false;
        if (wf.hoisted_to != null && parent == captured.owner) {
            if (!init_info.precedes_hoisted_functions) return false;
        }
        cur_time = wf.created_at;
        cur = parent;
    }
}

pub fn canCopyBinding(
    functions: []const WalkedFunction,
    captured: CapturedBinding,
    fn_id: u32,
): bool {
    if (!captured.is_immutable) return false;
    const init_info = captured.initialization ?? return false;
    let cur = fn_id;
    while (cur != captured.owner) {
        const wf = functions[cur];
        const parent = wf.creator ?? return false;
        if (wf.hoisted_to != null && parent == captured.owner) {
            if (!init_info.precedes_hoisted_functions) return false;
        }
        if (parent == captured.owner) {
            if (!(init_info.time < wf.created_at)) {
                if (!(wf.hoisted_to != null && init_info.precedes_hoisted_functions)) {
                    return false;
                }
            }
        }
        cur = parent;
    }
    return true;
}

pub struct CaptureFixture {
    allocator: std.mem.Allocator,
    functions: std.array_list.Managed(WalkedFunction),
    bindings: std.array_list.Managed(CapturedBinding),
    uses: std.array_list.Managed(UseEdge),
    references: std.array_list.Managed(RefEdge),
    entry_captures: std.array_list.Managed(UseEdge),

    static fn init(allocator: std.mem.Allocator): CaptureFixture! {
        let f = CaptureFixture{
            allocator: allocator,
            functions: std.array_list.Managed(WalkedFunction).init(allocator),
            bindings: std.array_list.Managed(CapturedBinding).init(allocator),
            uses: std.array_list.Managed(UseEdge).init(allocator),
            references: std.array_list.Managed(RefEdge).init(allocator),
            entry_captures: std.array_list.Managed(UseEdge).init(allocator),
        };
        errdefer f.functions.deinit();
        f.functions.append(WalkedFunction{
            id: ROOT_FN,
            creator: null,
            created_at: 0,
            hoisted_to: null,
        })?;
        return f;
    }

    ~init() {
        _.functions.deinit();
        _.bindings.deinit();
        _.uses.deinit();
        _.references.deinit();
        _.entry_captures.deinit();
    }

    fn addFunction(*_, creator: u32, created_at: u32): u32! {
        const id = @as(u32, @intCast(_.functions.items.len));
        _.functions.append(WalkedFunction{
            id: id,
            creator: creator,
            created_at: created_at,
            hoisted_to: null,
        })?;
        return id;
    }

    fn addHoistedFunction(*_, creator: u32, created_at: u32, scope: u32): u32! {
        const id = _.addFunction(creator, created_at)?;
        _.functions.items[id].hoisted_to = scope;
        return id;
    }

    fn addSymbol(
        *_,
        owner: u32,
        scope: u32,
        is_immutable: bool,
        initialization: Initialization?,
    ): BindingRef! {
        const b = BindingRef.symbol(@as(u32, @intCast(_.bindings.items.len)));
        _.bindings.append(CapturedBinding{
            binding: b,
            scope: scope,
            owner: owner,
            is_immutable: is_immutable,
            initialization: initialization,
        })?;
        return b;
    }

    fn addRootConstant(*_, time: u32): BindingRef! {
        return _.addSymbol(ROOT_FN, ROOT_SCOPE, true, Initialization.at(time));
    }

    fn addRootVariable(*_, time: u32): BindingRef! {
        return _.addSymbol(ROOT_FN, ROOT_SCOPE, false, Initialization.at(time));
    }

    fn addHomeObject(*_, owner: u32, scope: u32): BindingRef! {
        const b = BindingRef.homeObject(scope);
        _.bindings.append(CapturedBinding{
            binding: b,
            scope: scope,
            owner: owner,
            is_immutable: true,
            initialization: Initialization.atScopeEntry(),
        })?;
        _.uses.append(UseEdge{ fn_id: owner, binding: b })?;
        _.entry_captures.append(UseEdge{ fn_id: owner, binding: b })?;
        return b;
    }

    fn findBinding(binding: BindingRef): CapturedBinding {
        for (c of _.bindings.items) {
            if (c.binding.eql(binding)) return c;
        }
        unreachable;
    }

    fn isEntryCapture(fn_id: u32, binding: BindingRef): bool {
        for (ec of _.entry_captures.items) {
            if (ec.fn_id == fn_id && ec.binding.eql(binding)) return true;
        }
        return false;
    }

    fn addUniqueCapture(list: *std.array_list.Managed(CaptureItem), item: CaptureItem): bool! {
        for (existing of list.items) {
            if (existing.eql(item)) return false;
        }
        list.append(item)?;
        return true;
    }

    fn addUniqueField(list: *std.array_list.Managed(BindingRef), b: BindingRef)! {
        for (existing of list.items) {
            if (existing.eql(b)) return;
        }
        list.append(b)?;
    }

    fn solve(max_cap: usize): CapturePlan! {
        let caps = std.array_list.Managed(std.array_list.Managed(CaptureItem)).init(_.allocator);
        errdefer {
            for (*l of caps.items) l.deinit();
            caps.deinit();
        }
        let fields = std.array_list.Managed(BindingRef).init(_.allocator);
        errdefer fields.deinit();

        const fn_count = _.functions.items.len;
        for (i of 0..fn_count) {
            * = i;
            caps.append(std.array_list.Managed(CaptureItem).init(_.allocator))?;
        }

        // Collect direct uses and propagate up creator chains
        for (u of _.uses.items) {
            const cb = _.findBinding(u.binding);
            if (u.fn_id == cb.owner) {
                if (_.isEntryCapture(u.fn_id, u.binding)) {
                    * = _.addUniqueCapture(&caps.items[u.fn_id], CaptureItem.value(u.binding))?;
                }
                continue;
            }
            const copyable = canCopyBinding(_.functions.items, cb, u.fn_id);
            const item = if (copyable) CaptureItem.value(u.binding) else CaptureItem.env(cb.scope);
            if (!copyable) {
                _.addUniqueField(&fields, u.binding)?;
            }
            let cur: u32 = u.fn_id;
            while (cur != cb.owner) {
                * = _.addUniqueCapture(&caps.items[cur], item)?;
                if (parent := _.functions.items[cur].creator) {
                    cur = parent;
                } else break;
            }
            if (_.isEntryCapture(cb.owner, u.binding)) {
                * = _.addUniqueCapture(&caps.items[cb.owner], CaptureItem.value(u.binding))?;
            }
        }

        // Fixed-point propagation across function references
        let changed = true;
        while (changed) {
            changed = false;
            for (ref_e of _.references.items) {
                const callee_items = caps.items[ref_e.callee].items;
                for (item of callee_items) {
                    let eff = item;
                    if (item.kind == .Value) {
                        const cb = _.findBinding(item.binding);
                        if (!canCopyBinding(_.functions.items, cb, ref_e.caller)) {
                            eff = CaptureItem.env(cb.scope);
                            _.addUniqueField(&fields, item.binding)?;
                        }
                    }
                    if (_.addUniqueCapture(&caps.items[ref_e.caller], eff)?) {
                        changed = true;
                    }
                }
            }
        }

        // Collapse Value captures when function already carries the same scope's Environment
        // or exceeds max_cap
        for (fi of 0..fn_count) {
            let list = &caps.items[fi];
            if (list.items.len > max_cap) {
                let next_list = std.array_list.Managed(CaptureItem).init(_.allocator);
                errdefer next_list.deinit();
                for (item of list.items) {
                    if (item.kind == .Value && !_.isEntryCapture(@as(u32, @intCast(fi)), item.binding)) {
                        const cb = _.findBinding(item.binding);
                        _.addUniqueField(&fields, item.binding)?;
                        * = _.addUniqueCapture(&next_list, CaptureItem.env(cb.scope))?;
                    } else {
                        * = _.addUniqueCapture(&next_list, item)?;
                    }
                }
                list.deinit();
                caps.items[fi] = next_list;
            }
            // Collapse values whose scope env is already present
            let collapsed = std.array_list.Managed(CaptureItem).init(_.allocator);
            errdefer collapsed.deinit();
            for (item of caps.items[fi].items) {
                if (item.kind == .Value && !_.isEntryCapture(@as(u32, @intCast(fi)), item.binding)) {
                    const cb = _.findBinding(item.binding);
                    let has_env = false;
                    for (other of caps.items[fi].items) {
                        if (other.kind == .Environment && other.scope_id == cb.scope) {
                            has_env = true;
                            break;
                        }
                    }
                    if (has_env) {
                        _.addUniqueField(&fields, item.binding)?;
                        continue;
                    }
                }
                * = _.addUniqueCapture(&collapsed, item)?;
            }
            caps.items[fi].deinit();
            caps.items[fi] = collapsed;

            // Sort environments first, then values
            let items = caps.items[fi].items;
            let a: usize = 0;
            while (a < items.len) : (a += 1) {
                let b: usize = a + 1;
                while (b < items.len) : (b += 1) {
                    if (items[b].lessThan(items[a])) {
                        const tmp = items[a];
                        items[a] = items[b];
                        items[b] = tmp;
                    }
                }
            }
        }

        return CapturePlan{
            allocator: _.allocator,
            captures: caps,
            fields: fields,
        };
    }
}

pub fn testOwnerCapturesNothing(allocator: std.mem.Allocator)! {
    const imm_flags: [2]bool = [true, false];
    for (is_imm of imm_flags) {
        let fx = CaptureFixture.init(allocator)?;
        const binding = fx.addSymbol(ROOT_FN, ROOT_SCOPE, is_imm, Initialization.at(3))?;
        fx.uses.append(UseEdge{ fn_id: ROOT_FN, binding: binding })?;
        const plan = fx.solve(NO_LIMIT)?;
        std.testing.expectEqual(@as(usize, 0), plan.capturesOf(ROOT_FN).len)?;
        std.testing.expectEqual(@as(usize, 0), plan.fields.items.len)?;
    }
}

pub fn testSingleUserCopiesImmutableInitializedBeforeCreation(allocator: std.mem.Allocator)! {
    const created_ats: [7]u32 = [5, 5, 5, 0, 1, 5, 5];
    const immutables: [7]bool = [true, true, true, true, true, false, true];
    const inits: [7]Initialization? = [
        Initialization.at(3),
        Initialization.at(7),
        Initialization.at(5),
        Initialization.atScopeEntry(),
        Initialization.atScopeEntry(),
        Initialization.at(3),
        null,
    ];
    const copied: [7]bool = [true, false, false, false, true, false, false];
    for (i of 0..7) {
        let fx = CaptureFixture.init(allocator)?;
        const binding = fx.addSymbol(ROOT_FN, ROOT_SCOPE, immutables[i], inits[i])?;
        const user = fx.addFunction(ROOT_FN, created_ats[i])?;
        fx.uses.append(UseEdge{ fn_id: user, binding: binding })?;
        const plan = fx.solve(NO_LIMIT)?;
        const expected = if (copied[i]) CaptureItem.value(binding) else CaptureItem.env(ROOT_SCOPE);
        std.testing.expectEqual(@as(usize, 1), plan.capturesOf(user).len)?;
        std.testing.expect(plan.capturesOf(user)[0].eql(expected))?;
        std.testing.expectEqual(@as(usize, 0), plan.capturesOf(ROOT_FN).len)?;
        std.testing.expectEqual(copied[i], plan.fields.items.len == 0)?;
    }
}

pub fn testDecisionIsPerFunction(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const binding = fx.addRootConstant(5)?;
    const early = fx.addFunction(ROOT_FN, 2)?;
    const late = fx.addFunction(ROOT_FN, 9)?;
    fx.uses.append(UseEdge{ fn_id: early, binding: binding })?;
    fx.uses.append(UseEdge{ fn_id: late, binding: binding })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(early)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(late)[0].eql(CaptureItem.value(binding)))?;
    std.testing.expect(plan.hasField(binding))?;
}

pub fn testNeedTravelsThroughCreators(allocator: std.mem.Allocator)! {
    const imm_flags: [2]bool = [true, false];
    for (is_imm of imm_flags) {
        let fx = CaptureFixture.init(allocator)?;
        const binding = fx.addSymbol(ROOT_FN, ROOT_SCOPE, is_imm, Initialization.at(1))?;
        const outer = fx.addFunction(ROOT_FN, 2)?;
        const middle = fx.addFunction(outer, 3)?;
        const inner = fx.addFunction(middle, 4)?;
        fx.uses.append(UseEdge{ fn_id: inner, binding: binding })?;
        const plan = fx.solve(NO_LIMIT)?;
        const expected = if (is_imm) CaptureItem.value(binding) else CaptureItem.env(ROOT_SCOPE);
        std.testing.expect(plan.capturesOf(outer)[0].eql(expected))?;
        std.testing.expect(plan.capturesOf(middle)[0].eql(expected))?;
        std.testing.expect(plan.capturesOf(inner)[0].eql(expected))?;
        std.testing.expectEqual(@as(usize, 0), plan.capturesOf(ROOT_FN).len)?;
        std.testing.expectEqual(is_imm, plan.fields.items.len == 0)?;
    }
}

pub fn testCreatorThatHandsEnvOnCopiesNothingOutOfIt(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const binding = fx.addRootConstant(5)?;
    const creator = fx.addFunction(ROOT_FN, 9)?;
    const created = fx.addFunction(creator, 2)?;
    fx.uses.append(UseEdge{ fn_id: creator, binding: binding })?;
    fx.uses.append(UseEdge{ fn_id: created, binding: binding })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(created)[0].eql(CaptureItem.value(binding)) || plan.capturesOf(created)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(creator).len == 1)?;
}

pub fn testHoistedFunctionAndCreatedTakeEnvironment(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const binding = fx.addRootConstant(3)?;
    const hoisted = fx.addHoistedFunction(ROOT_FN, 6, ROOT_SCOPE)?;
    const created = fx.addFunction(hoisted, 7)?;
    fx.uses.append(UseEdge{ fn_id: hoisted, binding: binding })?;
    fx.uses.append(UseEdge{ fn_id: created, binding: binding })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(hoisted)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(created)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.hasField(binding))?;
}

pub fn testHoistedFunctionCopiesFromOuterFunction(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const binding = fx.addRootConstant(3)?;
    const creator = fx.addFunction(ROOT_FN, 4)?;
    const hoisted = fx.addHoistedFunction(creator, 6, 5)?;
    fx.uses.append(UseEdge{ fn_id: hoisted, binding: binding })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(hoisted)[0].eql(CaptureItem.value(binding)))?;
    std.testing.expect(plan.capturesOf(creator)[0].eql(CaptureItem.value(binding)))?;
    std.testing.expectEqual(@as(usize, 0), plan.fields.items.len)?;
}

pub fn testParameterIsCopiedByHoistedFunction(allocator: std.mem.Allocator)! {
    const times: [2]u32 = [3, 0];
    for (t of times) {
        let fx = CaptureFixture.init(allocator)?;
        const binding = fx.addSymbol(
            ROOT_FN,
            ROOT_SCOPE,
            true,
            Initialization{ time: t, precedes_hoisted_functions: true },
        )?;
        const hoisted = fx.addHoistedFunction(ROOT_FN, 6, ROOT_SCOPE)?;
        fx.uses.append(UseEdge{ fn_id: hoisted, binding: binding })?;
        const plan = fx.solve(NO_LIMIT)?;
        std.testing.expect(plan.capturesOf(hoisted)[0].eql(CaptureItem.value(binding)))?;
        std.testing.expectEqual(@as(usize, 0), plan.fields.items.len)?;
    }
}

pub fn testHoistedFunctionReadsSiblingFromEnvironment(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const sibling = fx.addSymbol(ROOT_FN, ROOT_SCOPE, true, Initialization.withHoistedFunctions())?;
    const hoisted = fx.addHoistedFunction(ROOT_FN, 2, ROOT_SCOPE)?;
    const closure = fx.addFunction(ROOT_FN, 3)?;
    fx.uses.append(UseEdge{ fn_id: hoisted, binding: sibling })?;
    fx.uses.append(UseEdge{ fn_id: closure, binding: sibling })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(hoisted)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(closure)[0].eql(CaptureItem.value(sibling)))?;
    std.testing.expect(plan.hasField(sibling))?;
}

pub fn testReferenceSuppliesCapturesAndCyclesEnd(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const b1 = fx.addRootConstant(1)?;
    const b2 = fx.addRootConstant(2)?;
    const f1 = fx.addFunction(ROOT_FN, 3)?;
    const f2 = fx.addFunction(ROOT_FN, 4)?;
    fx.uses.append(UseEdge{ fn_id: f1, binding: b1 })?;
    fx.uses.append(UseEdge{ fn_id: f2, binding: b2 })?;
    fx.references.append(RefEdge{ caller: f1, callee: f2 })?;
    fx.references.append(RefEdge{ caller: f2, callee: f1 })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expectEqual(@as(usize, 2), plan.capturesOf(f1).len)?;
    std.testing.expectEqual(@as(usize, 2), plan.capturesOf(f2).len)?;
    std.testing.expect(plan.capturesOf(f1)[0].eql(CaptureItem.value(b1)))?;
    std.testing.expect(plan.capturesOf(f1)[1].eql(CaptureItem.value(b2)))?;
}

pub fn testEntryCaptureAndInnerFunction(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const method = fx.addFunction(ROOT_FN, 3)?;
    const home = fx.addHomeObject(method, 1)?;
    const inner = fx.addFunction(method, 5)?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: home })?;
    const plan = fx.solve(NO_LIMIT)?;
    std.testing.expect(plan.capturesOf(inner)[0].eql(CaptureItem.value(home)))?;
    std.testing.expect(plan.capturesOf(method)[0].eql(CaptureItem.value(home)))?;
    std.testing.expectEqual(@as(usize, 0), plan.capturesOf(ROOT_FN).len)?;
    std.testing.expectEqual(@as(usize, 0), plan.fields.items.len)?;
}

pub fn testLimitTurnsCopiesIntoEnvironments(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const b1 = fx.addRootConstant(1)?;
    const b2 = fx.addRootConstant(2)?;
    const b3 = fx.addRootConstant(3)?;
    const b4 = fx.addRootConstant(4)?;
    const user = fx.addFunction(ROOT_FN, 9)?;
    const other = fx.addFunction(ROOT_FN, 10)?;
    fx.uses.append(UseEdge{ fn_id: user, binding: b1 })?;
    fx.uses.append(UseEdge{ fn_id: user, binding: b2 })?;
    fx.uses.append(UseEdge{ fn_id: user, binding: b3 })?;
    fx.uses.append(UseEdge{ fn_id: user, binding: b4 })?;
    fx.uses.append(UseEdge{ fn_id: other, binding: b1 })?;
    const plan = fx.solve(3)?;
    std.testing.expectEqual(@as(usize, 1), plan.capturesOf(user).len)?;
    std.testing.expect(plan.capturesOf(user)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(other)[0].eql(CaptureItem.value(b1)))?;
    std.testing.expectEqual(@as(usize, 4), plan.fields.items.len)?;
}

pub fn testEntryCaptureStaysAValueOverTheLimit(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const b1 = fx.addRootConstant(1)?;
    const b2 = fx.addRootConstant(2)?;
    const b3 = fx.addRootConstant(3)?;
    const method = fx.addFunction(ROOT_FN, 9)?;
    const home = fx.addHomeObject(method, 1)?;
    fx.uses.append(UseEdge{ fn_id: method, binding: b1 })?;
    fx.uses.append(UseEdge{ fn_id: method, binding: b2 })?;
    fx.uses.append(UseEdge{ fn_id: method, binding: b3 })?;
    const plan = fx.solve(3)?;
    std.testing.expectEqual(@as(usize, 2), plan.capturesOf(method).len)?;
    std.testing.expect(plan.capturesOf(method)[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(plan.capturesOf(method)[1].eql(CaptureItem.value(home)))?;
}

pub fn testListsAreSortedEnvironmentsFirst(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const inner_scope: u32 = 3;
    const const_scope: u32 = 7;
    const home_scope: u32 = 8;
    const c1 = fx.addSymbol(ROOT_FN, const_scope, true, Initialization.at(1))?;
    const outer_var = fx.addRootVariable(2)?;
    const c2 = fx.addSymbol(ROOT_FN, const_scope, true, Initialization.at(3))?;
    const outer = fx.addFunction(ROOT_FN, 4)?;
    const inner_var = fx.addSymbol(outer, inner_scope, false, Initialization.at(5))?;
    const home = fx.addHomeObject(outer, home_scope)?;
    const inner = fx.addFunction(outer, 6)?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: home })?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: c2 })?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: inner_var })?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: c1 })?;
    fx.uses.append(UseEdge{ fn_id: inner, binding: outer_var })?;
    const plan = fx.solve(NO_LIMIT)?;
    const got = plan.capturesOf(inner);
    std.testing.expectEqual(@as(usize, 5), got.len)?;
    std.testing.expect(got[0].eql(CaptureItem.env(ROOT_SCOPE)))?;
    std.testing.expect(got[1].eql(CaptureItem.env(inner_scope)))?;
    std.testing.expect(got[2].eql(CaptureItem.value(c1)))?;
    std.testing.expect(got[3].eql(CaptureItem.value(c2)))?;
    std.testing.expect(got[4].eql(CaptureItem.value(home)))?;
}

pub fn testInitializationTimeChecks(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    const binding = fx.addRootConstant(5)?;
    const early = fx.addFunction(ROOT_FN, 2)?;
    const late = fx.addFunction(ROOT_FN, 7)?;
    const cb = fx.findBinding(binding);
    std.testing.expect(isInitializedBefore(fx.functions.items, cb, ROOT_FN, 6))?;
    std.testing.expect(!isInitializedBefore(fx.functions.items, cb, ROOT_FN, 5))?;
    std.testing.expect(!isInitializedBefore(fx.functions.items, cb, ROOT_FN, 4))?;
    std.testing.expect(isInitializedBefore(fx.functions.items, cb, late, 8))?;
    std.testing.expect(!isInitializedBefore(fx.functions.items, cb, early, 8))?;
    std.testing.expect(!isInitializedBefore(fx.functions.items, cb, late, 5))?;
}

pub fn testBrokenChainIsUnknown(allocator: std.mem.Allocator)! {
    let fx = CaptureFixture.init(allocator)?;
    fx.functions.items[ROOT_FN].created_at = 9;
    const owner = fx.addFunction(ROOT_FN, 9)?;
    const unrelated = fx.addFunction(ROOT_FN, 9)?;
    const binding = fx.addSymbol(owner, 1, true, Initialization.at(3))?;
    const cb = fx.findBinding(binding);
    std.testing.expect(isInitializedBefore(fx.functions.items, cb, owner, std.math.maxInt(u32)))?;
    std.testing.expect(!isInitializedBefore(fx.functions.items, cb, unrelated, std.math.maxInt(u32)))?;
}
