// Source: bun-v1.5.0 src/aot/lower/decorators/plan.rs | Eco: decouple

pub const ClassId = u32;
pub const MemberId = u32;
pub struct ValueInitializers { value: u32, extra: u32 }
pub enum DecoratedKind: u8 { Method, Getter, Setter, Accessor, Field }
pub enum DecorationGroup: u8 { StaticMethod, InstanceMethod, StaticField, InstanceField }
pub enum ClassSide: u8 { Instance, Static }
pub type InitializerLists = std.AutoHashMap(MemberId, ValueInitializers);

pub struct Decoration {
    member: MemberId, kind: DecoratedKind, side: ClassSide,
    is_private: bool, initializers: ValueInitializers?,

    fn group(): DecorationGroup {
        return switch (_.kind) {
            .Method, .Getter, .Setter => if (_.side == .Static) .StaticMethod else .InstanceMethod,
            .Accessor, .Field => if (_.side == .Static) .StaticField else .InstanceField,
        };
    }
}

fn lessThanDecorationGroup(ctx: void, a: Decoration, b: Decoration): bool {
    * = ctx; return @intFromEnum(a.group()) < @intFromEnum(b.group());
}

pub fn plan_decorations(allocator: std.mem.Allocator, hir: auto, cls_id: ClassId, plan: auto, class_mod: auto): InitializerLists! {
    let decorations = std.array_list.Managed(Decoration).init(allocator);
    errdefer decorations.deinit();
    for (member of class_mod.runtime_members(hir, cls_id)) {
        if (item := create_decoration(hir, member, class_mod)) decorations.append(item)?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(Decoration, decorations.items, empty_ctx, lessThanDecorationGroup);
    let next: u32 = 0;
    let has_instance_methods = false;
    for (item of decorations.items) {
        if (item.group() == .InstanceMethod) { has_instance_methods = true; break; }
    }
    if (has_instance_methods) { plan.instance_method_initializers = next; next += 1; }
    let lists = InitializerLists.init(allocator);
    errdefer lists.deinit();
    for (*item of decorations.items) {
        switch (item.kind) {
            .Accessor, .Field => {
                const initializers = ValueInitializers{ value: next, extra: next + 1 };
                next += 2;
                item.initializers = initializers;
                lists.put(item.member, initializers)?;
            }
            .Method, .Getter, .Setter => {}
        }
    }
    plan.initializer_list_count = next;
    plan.decorations = move decorations;
    return lists;
}

fn create_decoration(hir: auto, member: MemberId, class_mod: auto): Decoration? {
    const node = hir.memberAt(member);
    if (!class_mod.has_decorators(hir, node.modifiers)) return null;
    const is_private = switch (hir.runtime_member_key(member)) {
        .Private => true,
        .None, .Name, .Computed => false,
    };
    const kind: DecoratedKind = switch (hir.runtime_member_kind(member)) {
        .Method => .Method,
        .Getter => .Getter,
        .Setter => .Setter,
        .Property => if (class_mod.is_auto_accessor(hir, member)) .Accessor else .Field,
        else => return null,
    };
    return Decoration{
        member: member, kind: kind,
        side: if (node.flags.contains(.STATIC)) .Static else .Instance,
        is_private: is_private, initializers: null,
    };
}
