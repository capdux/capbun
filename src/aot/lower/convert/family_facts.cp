// Source: bun-v1.5.0 src/aot/lower/convert/family_facts.rs | Eco: decouple
import ir_ids from "../../ir/ids.cp";
pub const LayoutId = ir_ids.LayoutId; pub const TypeId = ir_ids.TypeId; pub const CheckerTypeId = u32;
pub struct TypePair { source: TypeId, target: TypeId }
pub struct CheckerTypePair { source: CheckerTypeId, target: CheckerTypeId }
fn lessThanLayoutId(ctx: void, a: LayoutId, b: LayoutId): bool { * = ctx; return a.raw < b.raw; }

pub struct FamilyFacts {
    layouts_with_members_without_layout: std.array_list.Managed(LayoutId),
    conversions: std.array_list.Managed(TypePair),
    seen_conversions: std.AutoHashMap(TypePair, void),
    seen_member_flows: std.AutoHashMap(CheckerTypePair, void),
    static fn init(allocator: std.mem.Allocator): FamilyFacts {
        return FamilyFacts{
            layouts_with_members_without_layout: std.array_list.Managed(LayoutId).init(allocator),
            conversions: std.array_list.Managed(TypePair).init(allocator),
            seen_conversions: std.AutoHashMap(TypePair, void).init(allocator),
            seen_member_flows: std.AutoHashMap(CheckerTypePair, void).init(allocator),
        };
    }
    ~init() {
        _.layouts_with_members_without_layout.deinit(); _.conversions.deinit();
        _.seen_conversions.deinit(); _.seen_member_flows.deinit();
    }
    fn record_conversion(*_, source: TypeId, target: TypeId)! {
        if (source.raw != target.raw) {
            const pair = TypePair{ source: source, target: target };
            const gop = _.seen_conversions.getOrPut(pair)?;
            if (!gop.found_existing) _.conversions.append(pair)?;
        }
    }
    fn begins_member_flow(*_, source: CheckerTypeId, target: CheckerTypeId): bool! {
        const gop = _.seen_member_flows.getOrPut(CheckerTypePair{ source: source, target: target })?;
        return !gop.found_existing;
    }
    fn add_member_without_layout(*_, layout: LayoutId)! { _.layouts_with_members_without_layout.append(layout)?; }
    fn finish(*_) {
        const empty_ctx: void = undefined;
        std.mem.sort(LayoutId, _.layouts_with_members_without_layout.items, empty_ctx, lessThanLayoutId);
        let write: usize = 0;
        for (item of _.layouts_with_members_without_layout.items) {
            if (write == 0 || _.layouts_with_members_without_layout.items[write - 1].raw != item.raw) {
                _.layouts_with_members_without_layout.items[write] = item; write += 1;
            }
        }
        _.layouts_with_members_without_layout.shrinkRetainingCapacity(write);
        _.seen_conversions.clearAndFree(); _.seen_member_flows.clearAndFree();
    }
}
