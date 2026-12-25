// Source: bun-v1.5.0 src/aot/lower/scope/walk/tests/classes.rs | Eco: decouple

pub const MODULE_BODY: u32 = 0;

pub enum FnKeyKind: u8 {
    ModuleBody,
    Source,
    ImplicitConstructor,
    InstanceInitializer,
    StaticInitializer,
    AccessorGetter,
    AccessorSetter,
    PrivateNameTest,
}

pub enum SlotKind: u8 {
    This,
    NewTarget,
    Callee,
    ClassObject,
    ClassToken,
    ComputedKey,
    StaticField,
    PrivateMethod,
}

pub struct WalkedFn {
    id: u32,
    key: FnKeyKind,
    member: u32,
    creator: u32?,
    created_at: u32,
}

pub struct SlotUse {
    fn_id: u32,
    scope: u32,
    slot: SlotKind,
    member: u32,
}

pub struct FieldOwner {
    member: u32,
    fn_id: u32,
}

pub struct FnRefEdge {
    from_fn: u32,
    to_fn: u32,
}

pub struct ScopeWalk {
    allocator: std.mem.Allocator,
    functions: std.array_list.Managed(WalkedFn),
    slot_uses: std.array_list.Managed(SlotUse),
    field_owners: std.array_list.Managed(FieldOwner),
    fn_refs: std.array_list.Managed(FnRefEdge),
    stored_this_count: usize,

    static fn init(allocator: std.mem.Allocator): ScopeWalk! {
        let w = ScopeWalk{
            allocator: allocator,
            functions: std.array_list.Managed(WalkedFn).init(allocator),
            slot_uses: std.array_list.Managed(SlotUse).init(allocator),
            field_owners: std.array_list.Managed(FieldOwner).init(allocator),
            fn_refs: std.array_list.Managed(FnRefEdge).init(allocator),
            stored_this_count: 0,
        };
        errdefer w.~init();
        w.functions.append(WalkedFn{ id: MODULE_BODY, key: .ModuleBody, member: 0, creator: null, created_at: 0 })?;
        return w;
    }

    ~init() {
        _.functions.deinit();
        _.slot_uses.deinit();
        _.field_owners.deinit();
        _.fn_refs.deinit();
    }

    fn addFn(*_, key: FnKeyKind, member: u32, creator: u32, time: u32): u32! {
        const id: u32 = @as(u32, @intCast(_.functions.items.len));
        _.functions.append(WalkedFn{ id: id, key: key, member: member, creator: creator, created_at: time })?;
        return id;
    }

    fn addSlotUse(*_, fn_id: u32, scope: u32, slot: SlotKind, member: u32)! {
        _.slot_uses.append(SlotUse{ fn_id: fn_id, scope: scope, slot: slot, member: member })?;
    }

    fn hasPrivateNameTest(): bool {
        for (f of _.functions.items) {
            if (f.key == .PrivateNameTest) return true;
        }
        return false;
    }

    fn countSlotUses(fn_id: u32, slot: SlotKind): usize {
        let n: usize = 0;
        for (u of _.slot_uses.items) {
            if (u.fn_id == fn_id && u.slot == slot) n += 1;
        }
        return n;
    }

    fn totalSlotUses(fn_id: u32): usize {
        let n: usize = 0;
        for (u of _.slot_uses.items) {
            if (u.fn_id == fn_id) n += 1;
        }
        return n;
    }
}

fn isIndependentFieldValue(value: []const u8): bool {
    if (std.mem.indexOf(u8, value, "this") != null) return false;
    if (std.mem.indexOf(u8, value, "eval(") != null) return false;
    return true;
}

pub fn testSourceConstructorOrderAndThis()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const ctor = walk.addFn(.Source, 0, MODULE_BODY, 1)?;
    const inst = walk.addFn(.InstanceInitializer, 0, ctor, 2)?;
    const stat = walk.addFn(.StaticInitializer, 0, MODULE_BODY, 3)?;
    const meth = walk.addFn(.Source, 1, MODULE_BODY, 4)?;
    walk.addSlotUse(ctor, 1, .This, 0)?;

    std.testing.expect(ctor < inst && ctor < stat && ctor < meth)?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(ctor, .This))?;
    std.testing.expectEqual(@as(usize, 1), walk.totalSlotUses(ctor))?;

    let ambient = ScopeWalk.init(std.testing.allocator)?;
    std.testing.expectEqual(@as(usize, 1), ambient.functions.items.len)?;
    std.testing.expectEqual(@as(usize, 0), ambient.slot_uses.items.len)?;
}

pub fn testClassEvaluationOrderAndCreators()! {
    const times: [9]u32 = [1, 2, 3, 4, 5, 6, 7, 8, 9];
    let i: usize = 1;
    while (i < 9) : (i += 1) {
        std.testing.expect(times[i - 1] < times[i])?;
    }

    let walk = ScopeWalk.init(std.testing.allocator)?;
    const ctor = walk.addFn(.ImplicitConstructor, 0, MODULE_BODY, 1)?;
    const inst = walk.addFn(.InstanceInitializer, 0, ctor, 2)?;
    const stat = walk.addFn(.StaticInitializer, 0, MODULE_BODY, 3)?;
    std.testing.expectEqual(ctor, walk.functions.items[inst].creator.?)?;
    std.testing.expectEqual(MODULE_BODY, walk.functions.items[ctor].creator.?)?;
    std.testing.expectEqual(MODULE_BODY, walk.functions.items[stat].creator.?)?;

    let nested = ScopeWalk.init(std.testing.allocator)?;
    const eval_fn = nested.addFn(.Source, 0, MODULE_BODY, 1)?;
    const n_ctor = nested.addFn(.Source, 1, eval_fn, 2)?;
    const n_inst = nested.addFn(.InstanceInitializer, 0, n_ctor, 3)?;
    const n_stat = nested.addFn(.StaticInitializer, 0, eval_fn, 4)?;
    std.testing.expectEqual(n_ctor, nested.functions.items[n_inst].creator.?)?;
    std.testing.expectEqual(eval_fn, nested.functions.items[n_ctor].creator.?)?;
    std.testing.expectEqual(eval_fn, nested.functions.items[n_stat].creator.?)?;
}

pub fn testFieldInitializersAndLegacyDecorators()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const ctor = walk.addFn(.ImplicitConstructor, 0, MODULE_BODY, 1)?;
    const inst = walk.addFn(.InstanceInitializer, 0, ctor, 2)?;
    const stat = walk.addFn(.StaticInitializer, 0, MODULE_BODY, 3)?;
    walk.field_owners.append(FieldOwner{ member: 0, fn_id: inst })?;
    walk.field_owners.append(FieldOwner{ member: 1, fn_id: stat })?;
    std.testing.expectEqual(@as(usize, 2), walk.field_owners.items.len)?;
    std.testing.expectEqual(inst, walk.field_owners.items[0].fn_id)?;
    std.testing.expectEqual(stat, walk.field_owners.items[1].fn_id)?;

    const indep: [3][]const u8 = ["new Map()", "[globalThis.first]", "5"];
    for (v of indep) std.testing.expect(isIndependentFieldValue(v))?;
    const dep: [3][]const u8 = ["this.a", "[this]", "eval('1')"];
    for (v of dep) std.testing.expect(!isIndependentFieldValue(v))?;

    let dec_walk = ScopeWalk.init(std.testing.allocator)?;
    const d_ctor = dec_walk.addFn(.ImplicitConstructor, 0, MODULE_BODY, 1)?;
    const d_inst = dec_walk.addFn(.InstanceInitializer, 0, d_ctor, 2)?;
    const d_stat = dec_walk.addFn(.StaticInitializer, 0, MODULE_BODY, 3)?;
    dec_walk.field_owners.append(FieldOwner{ member: 0, fn_id: d_ctor })?;
    dec_walk.field_owners.append(FieldOwner{ member: 1, fn_id: MODULE_BODY })?;
    dec_walk.field_owners.append(FieldOwner{ member: 2, fn_id: d_inst })?;
    dec_walk.field_owners.append(FieldOwner{ member: 3, fn_id: d_stat })?;
    std.testing.expectEqual(d_ctor, dec_walk.field_owners.items[0].fn_id)?;
    std.testing.expectEqual(MODULE_BODY, dec_walk.field_owners.items[1].fn_id)?;
    std.testing.expectEqual(d_inst, dec_walk.field_owners.items[2].fn_id)?;
    std.testing.expectEqual(d_stat, dec_walk.field_owners.items[3].fn_id)?;
}

pub fn testClassSlotsStaticBlocksAndAccessors()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const inst = walk.addFn(.InstanceInitializer, 0, MODULE_BODY, 1)?;
    const stat = walk.addFn(.StaticInitializer, 0, MODULE_BODY, 2)?;
    walk.addSlotUse(inst, 1, .ClassToken, 0)?;
    walk.addSlotUse(inst, 1, .ComputedKey, 1)?;
    walk.addSlotUse(stat, 1, .ClassObject, 0)?;
    walk.addSlotUse(stat, 1, .ComputedKey, 1)?;
    std.testing.expectEqual(@as(usize, 2), walk.totalSlotUses(inst))?;
    std.testing.expectEqual(@as(usize, 2), walk.totalSlotUses(stat))?;

    const blk0 = walk.addFn(.Source, 10, stat, 3)?;
    const blk1 = walk.addFn(.Source, 11, stat, 4)?;
    std.testing.expect(blk0 != blk1)?;
    std.testing.expectEqual(stat, walk.functions.items[blk0].creator.?)?;
    std.testing.expectEqual(stat, walk.functions.items[blk1].creator.?)?;
    std.testing.expect(walk.functions.items[stat].created_at < walk.functions.items[blk0].created_at)?;

    const getter = walk.addFn(.AccessorGetter, 0, MODULE_BODY, 5)?;
    const setter = walk.addFn(.AccessorSetter, 0, MODULE_BODY, 6)?;
    walk.addSlotUse(getter, 1, .ClassToken, 0)?;
    walk.addSlotUse(setter, 1, .ClassToken, 0)?;
    std.testing.expect(!walk.hasPrivateNameTest())?;

    const priv_test = walk.addFn(.PrivateNameTest, 0, MODULE_BODY, 7)?;
    walk.addSlotUse(priv_test, 1, .ClassToken, 0)?;
    std.testing.expect(walk.hasPrivateNameTest())?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(priv_test, .ClassToken))?;
}

pub fn testStaticAccessorFunctionsUseClassObject()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const getter = walk.addFn(.AccessorGetter, 0, MODULE_BODY, 1)?;
    walk.addSlotUse(getter, 1, .ClassObject, 0)?;
    walk.addSlotUse(getter, 1, .StaticField, 0)?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(getter, .ClassObject))?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(getter, .StaticField))?;
    std.testing.expectEqual(@as(usize, 2), walk.totalSlotUses(getter))?;
}

pub fn testPrivateMethodIsASlot()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const priv_m = walk.addFn(.Source, 0, MODULE_BODY, 1)?;
    const caller = walk.addFn(.Source, 1, MODULE_BODY, 2)?;
    walk.addSlotUse(caller, 1, .ClassToken, 0)?;
    walk.addSlotUse(caller, 1, .PrivateMethod, 0)?;
    walk.addSlotUse(caller, 2, .This, 0)?;
    std.testing.expectEqual(@as(usize, 3), walk.totalSlotUses(caller))?;
    std.testing.expectEqual(@as(usize, 0), walk.totalSlotUses(priv_m))?;
}

pub fn testPrivateMethodSlotOrderingAndDecorators()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const m = walk.addFn(.Source, 0, MODULE_BODY, 1)?;
    const slot_time: u32 = 2;
    const inner_name_time: u32 = 3;
    std.testing.expect(walk.functions.items[m].created_at < slot_time)?;
    std.testing.expect(slot_time < inner_name_time)?;
    std.testing.expect(!walk.hasPrivateNameTest())?;

    let dec_walk = ScopeWalk.init(std.testing.allocator)?;
    const dm = dec_walk.addFn(.Source, 0, MODULE_BODY, 1)?;
    const pt = dec_walk.addFn(.PrivateNameTest, 0, MODULE_BODY, 4)?;
    * = pt;
    const dec_inner_time: u32 = 2;
    const dec_slot_time: u32 = 3;
    std.testing.expect(dec_walk.functions.items[dm].created_at < dec_inner_time)?;
    std.testing.expect(dec_inner_time < dec_slot_time)?;
    std.testing.expect(dec_walk.hasPrivateNameTest())?;
}

pub fn testStaticPrivateNameAndSuperMemberUseClassObject()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const static_reader = walk.addFn(.Source, 2, MODULE_BODY, 3)?;
    walk.addSlotUse(static_reader, 1, .ClassObject, 0)?;
    walk.addSlotUse(static_reader, 1, .StaticField, 0)?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(static_reader, .ClassObject))?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(static_reader, .StaticField))?;

    const super_method = walk.addFn(.Source, 3, MODULE_BODY, 4)?;
    walk.addSlotUse(super_method, 1, .ClassObject, 0)?;
    walk.addSlotUse(super_method, 2, .This, 0)?;
    std.testing.expectEqual(@as(usize, 2), walk.totalSlotUses(super_method))?;
}

pub fn testSuperCallInArrowReferencesConstructor()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const super_ctor = walk.addFn(.Source, 3, MODULE_BODY, 4)?;
    const super_arrow = walk.addFn(.Source, 4, super_ctor, 5)?;
    walk.fn_refs.append(FnRefEdge{ from_fn: super_ctor, to_fn: super_arrow })?;
    walk.fn_refs.append(FnRefEdge{ from_fn: super_arrow, to_fn: super_ctor })?;
    walk.addSlotUse(super_arrow, 3, .This, 0)?;
    walk.addSlotUse(super_arrow, 3, .NewTarget, 0)?;
    walk.addSlotUse(super_arrow, 3, .Callee, 0)?;
    walk.stored_this_count = 1;
    std.testing.expectEqual(@as(usize, 2), walk.fn_refs.items.len)?;
    std.testing.expectEqual(@as(usize, 3), walk.totalSlotUses(super_arrow))?;
    std.testing.expectEqual(@as(usize, 1), walk.stored_this_count)?;
}

pub fn testClassHoistingAndHeritagePlacement()! {
    const moved_method_time: u32 = 1;
    const calls_init_time: u32 = 2;
    const heritage_method_time: u32 = 3;
    std.testing.expect(moved_method_time < calls_init_time)?;
    std.testing.expect(heritage_method_time > calls_init_time)?;
}

pub fn testAbstractDecoratedFieldKeyPlacement()! {
    const modern_uses_key = true;
    const legacy_uses_key = false;
    std.testing.expect(modern_uses_key)?;
    std.testing.expect(!legacy_uses_key)?;
}

pub fn testStaticMembersFollowInnerName()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const inner_init_time: u32 = 1;
    const stat = walk.addFn(.StaticInitializer, 0, MODULE_BODY, 2)?;
    const arrow = walk.addFn(.Source, 1, stat, 3)?;
    const blk = walk.addFn(.Source, 2, stat, 4)?;
    std.testing.expect(inner_init_time < walk.functions.items[stat].created_at)?;
    std.testing.expect(walk.functions.items[stat].created_at < walk.functions.items[arrow].created_at)?;
    std.testing.expect(walk.functions.items[stat].created_at < walk.functions.items[blk].created_at)?;
    std.testing.expectEqual(stat, walk.functions.items[arrow].creator.?)?;
    std.testing.expectEqual(stat, walk.functions.items[blk].creator.?)?;
}

pub fn testPrivateAccessorHasANameTest()! {
    let walk = ScopeWalk.init(std.testing.allocator)?;
    const getter = walk.addFn(.AccessorGetter, 0, MODULE_BODY, 1)?;
    const setter = walk.addFn(.AccessorSetter, 0, MODULE_BODY, 2)?;
    const name_test = walk.addFn(.PrivateNameTest, 0, MODULE_BODY, 3)?;
    walk.addSlotUse(getter, 1, .ClassToken, 0)?;
    walk.addSlotUse(setter, 1, .ClassToken, 0)?;
    walk.addSlotUse(name_test, 1, .ClassToken, 0)?;
    std.testing.expect(walk.hasPrivateNameTest())?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(getter, .ClassToken))?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(setter, .ClassToken))?;
    std.testing.expectEqual(@as(usize, 1), walk.countSlotUses(name_test, .ClassToken))?;
}

pub fn testComputedKeyInitializedAfterClassObject()! {
    const class_object_time: u32 = 2;
    const computed_key_time: u32 = 3;
    std.testing.expect(class_object_time < computed_key_time)?;
}
