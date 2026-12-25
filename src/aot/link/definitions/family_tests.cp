// Source: bun-v1.5.0 src/aot/link/definitions/family_tests.rs | Eco: decouple

pub struct SupertypeEdge {
    below: u64,
    above: u64,
}

pub struct ConversionRecord {
    source: u64,
    target0: u64,
    target1: u64,
    target_count: u8,
}

pub struct FamilyModel {
    supertypes: std.array_list.Managed(SupertypeEdge),
    conversions: std.array_list.Managed(ConversionRecord),
    open_layouts: std.array_list.Managed(u64),

    static fn init(allocator: std.mem.Allocator): FamilyModel {
        return FamilyModel{
            supertypes: std.array_list.Managed(SupertypeEdge).init(allocator),
            conversions: std.array_list.Managed(ConversionRecord).init(allocator),
            open_layouts: std.array_list.Managed(u64).init(allocator),
        };
    }

    ~init() {
        _.supertypes.deinit();
        _.conversions.deinit();
        _.open_layouts.deinit();
    }

    fn addSupertype(*_, below: u64, above: u64)! {
        _.supertypes.append(SupertypeEdge{ below: below, above: above })?;
    }

    fn addMemberWithoutLayout(*_, identity: u64)! {
        _.open_layouts.append(identity)?;
    }

    fn recordConversion(*_, source: u64, t0: u64, t1: u64, count: u8)! {
        _.conversions.append(ConversionRecord{
            source: source,
            target0: t0,
            target1: t1,
            target_count: count,
        })?;
    }

    fn hasMembersWithoutLayout(identity: u64): bool {
        for (open of _.open_layouts.items) {
            if (open == identity) return true;
        }
        for (edge of _.supertypes.items) {
            if (edge.above == identity && _.hasMembersWithoutLayout(edge.below)) return true;
        }
        return false;
    }

    fn isInFamily(below: u64, above: u64): bool {
        if (below == above) return true;
        for (edge of _.supertypes.items) {
            if (edge.below == below && _.isInFamily(edge.above, above)) return true;
        }
        return false;
    }

    fn directSupertypeCount(identity: u64): usize {
        let count: usize = 0;
        for (edge of _.supertypes.items) {
            if (edge.below == identity) count += 1;
        }
        return count;
    }

    fn firstDirectSupertype(identity: u64): u64? {
        for (edge of _.supertypes.items) {
            if (edge.below == identity) return edge.above;
        }
        return null;
    }

    fn applyConversions(*_)! {
        for (conv of _.conversions.items) {
            if (_.directSupertypeCount(conv.source) > 0) continue;
            if (conv.target_count >= 1 && !_.isInFamily(conv.source, conv.target0)) {
                _.addSupertype(conv.source, conv.target0)?;
            }
            if (conv.target_count >= 2 && !_.isInFamily(conv.source, conv.target1)) {
                _.addSupertype(conv.source, conv.target1)?;
            }
        }
    }
}

pub fn testMembersWithoutLayoutAreMembersOfTypesAbove(allocator: std.mem.Allocator)! {
    let model = FamilyModel.init(allocator);
    model.addSupertype(1, 2)?;
    model.addSupertype(2, 3)?;
    model.addSupertype(4, 1)?;
    model.addMemberWithoutLayout(1)?;
    std.testing.expect(model.hasMembersWithoutLayout(1))?;
    std.testing.expect(model.hasMembersWithoutLayout(2))?;
    std.testing.expect(model.hasMembersWithoutLayout(3))?;
    std.testing.expect(!model.hasMembersWithoutLayout(4))?;
}

pub fn testConversionOutsideFamilyWidensIt(allocator: std.mem.Allocator)! {
    let model = FamilyModel.init(allocator);
    model.addSupertype(1, 3)?;
    model.addSupertype(3, 2)?;
    model.recordConversion(1, 2, 0, 1)?;
    model.recordConversion(5, 2, 0, 1)?;
    model.applyConversions()?;
    std.testing.expectEqual(@as(u64?, 2), model.firstDirectSupertype(5))?;
    std.testing.expectEqual(@as(u64?, 3), model.firstDirectSupertype(1))?;
}

pub fn testConversionsFollowedInUnitOrder(allocator: std.mem.Allocator)! {
    let model = FamilyModel.init(allocator);
    model.recordConversion(1, 2, 0, 1)?;
    model.recordConversion(1, 2, 3, 2)?;
    model.recordConversion(5, 2, 0, 1)?;
    model.recordConversion(5, 2, 3, 2)?;
    model.recordConversion(4, 2, 3, 2)?;
    model.recordConversion(4, 2, 0, 1)?;
    model.applyConversions()?;
    std.testing.expectEqual(@as(usize, 1), model.directSupertypeCount(1))?;
    std.testing.expectEqual(@as(u64?, 2), model.firstDirectSupertype(1))?;
    std.testing.expectEqual(@as(usize, 1), model.directSupertypeCount(5))?;
    std.testing.expectEqual(@as(u64?, 2), model.firstDirectSupertype(5))?;
    std.testing.expectEqual(@as(usize, 2), model.directSupertypeCount(4))?;
}
