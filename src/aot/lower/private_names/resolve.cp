// Source: bun-v1.5.0 src/aot/lower/private_names/resolve.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const PrivateNameId = u32;
pub const ClassId = u32;
pub const MemberId = u32;
pub const FieldIndex = u32;
pub const ValueId = ir_ids.ValueId;

pub struct InstanceHolder { layout: LayoutId, field: FieldIndex }
pub union(enum) PrivateHolder { ClassObject, Instance: InstanceHolder }
pub struct PrivateBinding { class_id: ClassId, members: u32, holder: PrivateHolder, is_decorated: bool }
pub struct StoredValue { class_id: ClassId, member: MemberId, holder: PrivateHolder, written: ValueId? }

pub fn resolve_private_name(file: auto, name: PrivateNameId, class_mod: auto, layouts_mod: auto): PrivateBinding {
    const declared = file.bound.private_name(name).*;
    const transform = file.class_plan(declared.class_id).transform;
    const is_decorated = class_mod.is_decorated_private_name(file.hir, transform, &declared);
    let holder: PrivateHolder = .ClassObject;
    if (declared.side != .Static) {
        const layout = switch (declared.members) {
            .Field member => file.layout_of_private_storage(declared.class_id, member),
            .AutoAccessor member => file.layout_of_private_storage(declared.class_id, member),
            .Method, .Accessor => file.own_class_layout(declared.class_id),
        };
        const own = layouts_mod.own_fields(file, layout);
        const field_opt = switch (declared.members) {
            .Field, .AutoAccessor => own.find(layouts_mod.private_key(file, layout, name)),
            .Method, .Accessor => own.brand(),
        };
        const field = field_opt ?? unreachable;
        holder = PrivateHolder{ Instance: InstanceHolder{ layout: layout, field: field } };
    }
    return PrivateBinding{
        class_id: declared.class_id,
        members: @intFromEnum(declared.members),
        holder: holder,
        is_decorated: is_decorated,
    };
}

pub fn resolve_accessor_storage(file: auto, member: MemberId, layouts_mod: auto): StoredValue {
    const cls_id = file.bound.member_class(member) ?? unreachable;
    let holder: PrivateHolder = .ClassObject;
    if (!file.hir.memberAt(member).flags.contains(.STATIC)) {
        const layout = file.layout_of_private_storage(cls_id, member);
        const field_opt = layouts_mod.own_fields(file, layout).find_accessor_storage(member);
        const field = field_opt ?? unreachable;
        holder = PrivateHolder{ Instance: InstanceHolder{ layout: layout, field: field } };
    }
    return StoredValue{ class_id: cls_id, member: member, holder: holder, written: null };
}
