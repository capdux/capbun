// Source: bun-v1.5.0 src/aot/lower/convert/flows/members.rs | Eco: decouple

pub const CheckerTypeId = u32;
pub const LayoutId = u32;
pub const TypeId = u32;

pub struct FlowTarget { ty: CheckerTypeId, mapped: TypeId }
pub struct Member { ty: CheckerTypeId, layout: LayoutId }

pub struct MemberList {
    items: std.array_list.Managed(Member),
    static fn init(allocator: std.mem.Allocator): MemberList {
        return MemberList{ items: std.array_list.Managed(Member).init(allocator) };
    }
    ~init() { _.items.deinit(); }
    fn push(*_, item: Member)! { _.items.append(item)?; }
    fn slice(): []const Member { return _.items.items; }
    fn len(): usize { return _.items.items.len; }
    fn is_empty(): bool { return _.items.items.len == 0; }
}

fn contains_type(list: []const CheckerTypeId, needle: CheckerTypeId): bool {
    for (item of list) { if (item == needle) return true; }
    return false;
}

fn collect_members(allocator: std.mem.Allocator, file: auto, root_ty: CheckerTypeId): MemberList! {
    let members = MemberList.init(allocator);
    errdefer members.~init();
    let opened = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer opened.deinit();
    let pending = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer pending.deinit();
    pending.append(root_ty)?;

    while (pending.items.len > 0) {
        const ty = pending.pop().?;
        const shape = file.queries.type_shape(ty) catch continue;
        let layout: LayoutId? = null;
        switch (shape.kind) {
            .Union parts => {
                if (!contains_type(opened.items, ty)) {
                    opened.append(ty)?;
                    for (part of parts) pending.append(part)?;
                }
            }
            .TypeVariable tv => {
                if (!contains_type(opened.items, ty)) {
                    opened.append(ty)?;
                    if (constraint := tv.constraint) pending.append(constraint)?;
                }
            }
            .Class cls_id => layout = file.class_layout(cls_id),
            .ConstructorFunctionInstance func_id => layout = file.declare_constructor_function_layout(func_id),
            .Object => layout = file.object_type_layout(ty),
            .AnyObject => layout = file.module_type_layout(ty),
            .Anything, .Never, .Undefined, .Null, .Boolean, .BooleanLiteral, .Number, .NumberLiteral,
            .NumericEnumMember, .BigInt, .BigIntLiteral, .String, .StringLiteral, .TemplateLiteral,
            .Symbol, .Int32, .Function, .ClassConstructor, .Array, .Tuple, .Builtin, => {}
        }
        if (found_layout := layout) members.push(Member{ ty: ty, layout: found_layout })?;
    }
    return move members;
}

fn has_one_layout(file: auto, ty: TypeId): bool {
    return file.fragment.types.get(ty).layouts.len == 1;
}

fn has_container_member(file: auto, ty: CheckerTypeId, flows_mod: auto): bool {
    const shape = file.queries.type_shape(ty) catch return false;
    switch (shape.kind) {
        .Union members => {
            for (member of members) {
                if (flows_mod.is_container(file, member)) return true;
            }
            return false;
        }
        else => return false,
    }
}

fn is_assignable_without_nullish(file: auto, source: CheckerTypeId, target: CheckerTypeId): bool? {
    const objects = file.queries.without_nullish(source) catch source;
    return file.queries.is_assignable(objects, target) catch null;
}

fn record_pair(file: auto, source: TypeId, target: FlowTarget) {
    file.note_layouts_of_objects(target.mapped);
    file.fragment.family_facts.record_conversion(source, target.mapped);
}

fn union_of_layouts(allocator: std.mem.Allocator, file: auto, members: []const Member): TypeId! {
    let layouts = std.array_list.Managed(TypeId).init(allocator);
    defer layouts.deinit();
    for (member of members) layouts.append(file.fragment.types.intern_layout(member.layout))?;
    return file.fragment.types.union_all(layouts.items);
}

pub fn record_layout_flow(
    allocator: std.mem.Allocator,
    file: auto,
    source: CheckerTypeId,
    mapped: TypeId,
    target: FlowTarget,
    flows_mod: auto,
)! {
    const has_one_target = has_one_layout(file, target.mapped);
    if (has_one_target && has_one_layout(file, mapped)) {
        record_pair(file, mapped, target);
        return;
    }
    if (!file.fragment.family_facts.begins_member_flow(source, target.ty)) return;
    const accepted = is_assignable_without_nullish(file, source, target.ty);
    if (accepted != null && accepted.? && has_one_target && !has_container_member(file, target.ty, flows_mod)) {
        record_pair(file, mapped, target);
        return;
    }
    let sources = collect_members(allocator, file, source)?;
    defer sources.~init();
    let targets = collect_members(allocator, file, target.ty)?;
    defer targets.~init();
    if (sources.is_empty() || targets.is_empty()) {
        record_pair(file, mapped, target);
        return;
    }

    let unmatched = MemberList.init(allocator);
    defer unmatched.~init();
    let refused = MemberList.init(allocator);
    defer refused.~init();

    for (member of sources.slice()) {
        let is_named = false;
        for (candidate of targets.slice()) {
            if (candidate.layout == member.layout) { is_named = true; break; }
        }
        if (is_named) { file.note_layout_of_objects(member.layout); continue; }
        if (file.flows_into_container(member.ty, target.ty)) continue;
        let is_matched = false;
        for (candidate of targets.slice()) {
            if (file.queries.is_assignable(member.ty, candidate.ty) catch false) {
                file.add_conversion(member.layout, candidate.layout);
                is_matched = true;
            }
        }
        if (is_matched) continue;
        let is_accepted = false;
        if (acc := accepted) {
            is_accepted = acc;
        } else {
            is_accepted = file.queries.is_assignable(member.ty, target.ty) catch true;
        }
        if (is_accepted) unmatched.push(member)? else refused.push(member)?;
    }

    if (!unmatched.is_empty()) {
        record_pair(file, union_of_layouts(allocator, file, unmatched.slice())?, target);
    }
    if (refused.len() < sources.len()) return;
    for (member of refused.slice()) {
        for (candidate of targets.slice()) {
            if (file.queries.can_be_asserted(member.ty, candidate.ty) catch true) {
                file.add_conversion(member.layout, candidate.layout);
            }
        }
    }
}
