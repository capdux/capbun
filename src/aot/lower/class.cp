// Source: bun-v1.5.0 src/aot/lower/class.rs | Eco: decouple

pub import accessors from "./class/accessors.cp";
pub import constructor from "./class/constructor.cp";
pub import definition from "./class/definition.cp";
pub import fields from "./class/fields.cp";
pub import members from "./class/members.cp";
pub import plan from "./class/plan.cp";
pub import slots from "./class/slots.cp";

import decorators_mod from "./decorators.cp";
import member_mod from "./member.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";

pub const Decoration = decorators_mod.Decoration;
pub const PropertyName = member_mod.PropertyName;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const ClassSlot = ir_keys.ClassSlot;
pub const LayoutKey = ir_keys.LayoutKey;

pub const AccessorFunction = accessors.AccessorFunction;
pub const declare_accessor_function = accessors.declare_accessor_function;
pub const declare_constructor_of_class = constructor.declare_constructor_of_class;
pub const static_field_position = fields.static_field_position;
pub const declare_initializer = fields.declare_initializer;
pub const is_called_by_evaluated_text = fields.is_called_by_evaluated_text;
pub const brand_is_of_methods = plan.brand_is_of_methods;
pub const class_slots = plan.class_slots;
pub const decorators_of = plan.decorators_of;
pub const find_fields_evaluated_in_constructor = plan.find_fields_evaluated_in_constructor;
pub const find_fields_under_signed_members = plan.find_fields_under_signed_members;
pub const find_first_of_more_private_names = plan.find_first_of_more_private_names;
pub const find_keys_that_hold_decorators = plan.find_keys_that_hold_decorators;
pub const find_what_is_printed_for_each_object = plan.find_what_is_printed_for_each_object;
pub const has_decorators = plan.has_decorators;
pub const has_instance_brand = plan.has_instance_brand;
pub const has_private_static_storage = plan.has_private_static_storage;
pub const is_auto_accessor = plan.is_auto_accessor;
pub const is_declaration_only = plan.is_declaration_only;
pub const is_decorated_private_name = plan.is_decorated_private_name;
pub const is_derived_class = plan.is_derived_class;
pub const is_filled_by_decorators = plan.is_filled_by_decorators;
pub const is_printed_as_getter_and_setter = plan.is_printed_as_getter_and_setter;
pub const list_more_private_names = plan.list_more_private_names;
pub const runtime_members = plan.runtime_members;

pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ParamId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;

pub struct ClassRef {
    file: FileId,
    cls: ClassId,
}

pub enum ClassTransform {
    None,
    Standard,
    Legacy,
}

pub union(enum) PrintedConstructor {
    None,
    Written: FnId,
    Made,
}

pub struct PrintedForEachObject {
    ctor: PrintedConstructor,
    stands_at_statement: bool,
    fields_given_a_value: std.array_list.Managed(MemberId),

    static fn init(allocator: std.mem.Allocator, ctor: PrintedConstructor, stands_at_statement: bool): PrintedForEachObject {
        return PrintedForEachObject{
            ctor: ctor,
            stands_at_statement: stands_at_statement,
            fields_given_a_value: std.array_list.Managed(MemberId).init(allocator),
        };
    }

    ~init() {
        _.fields_given_a_value.deinit();
    }
}

pub struct KeyThatHoldsDecorators {
    member: MemberId,
    members_without_a_key: std.array_list.Managed(MemberId),
    lists: usize,
    stands_behind_text_of_class: bool,

    fn shows_place_of_class(): bool {
        return _.lists > 1 || !_.stands_behind_text_of_class;
    }

    ~init() {
        _.members_without_a_key.deinit();
    }
}

pub enum FieldSemantics {
    Define,
    Assign,
}

pub union(enum) InjectionPoint {
    Start,
    AfterSuperCall: ExprId,
    AfterEachSuperCall,
}

pub enum InitializerCall {
    AtThisBinding,
    AtInjectionPoint,
}

pub union(enum) FieldValue {
    Undefined,
    Initializer,
    Decorated: u32,
}

pub struct FieldElement {
    member: MemberId,
    value: FieldValue,
}

pub union(enum) ClassElement {
    Brand,
    ParameterPropertyField: ParamId,
    Field: FieldElement,
    AssignedField: MemberId,
    AccessorStorage: FieldElement,
    RunInitializers: u32,
    StaticBlock: MemberId,
}

pub struct ClassPlan {
    transform: ClassTransform,
    field_semantics: FieldSemantics,
    ctor: FnId?,
    injection_point: InjectionPoint,
    initializer_call: InitializerCall,
    parameter_properties: std.array_list.Managed(ParamId),
    this_binding_elements: std.array_list.Managed(ClassElement),
    instance_elements: std.array_list.Managed(ClassElement),
    injected_elements: std.array_list.Managed(ClassElement),
    static_elements: std.array_list.Managed(ClassElement),
    elements_behind_class: std.array_list.Managed(ClassElement),
    decorations: std.array_list.Managed(Decoration),
    instance_method_initializers: u32?,
    initializer_list_count: u32,

    ~init() {
        _.parameter_properties.deinit();
        _.this_binding_elements.deinit();
        _.instance_elements.deinit();
        _.injected_elements.deinit();
        _.static_elements.deinit();
        _.elements_behind_class.deinit();
        _.decorations.deinit();
    }
}

pub struct StoreAtBirth {
    statement: StmtId,
    member: MemberId,
    target: ExprId,
    value: ExprId,
}

pub struct AllocatedFields {
    stores: std.array_list.Managed(StoreAtBirth),
    evaluated_first: std.array_list.Managed(MemberId),
    holds_itself: bool,

    ~init() {
        _.stores.deinit();
        _.evaluated_first.deinit();
    }
}

pub struct FieldsInConstructor {
    assigned: std.array_list.Managed(MemberId),
    defined: std.array_list.Managed(MemberId),

    ~init() {
        _.assigned.deinit();
        _.defined.deinit();
    }
}

pub struct PendingBirth {
    prototype: ValueId,
    scope: ScopeId,
}

pub union(enum) ObjectAtBirth {
    Allocated: ValueId,
    Pending: PendingBirth,
}

pub struct PropValuePair {
    name: PropertyName,
    value: ValueId,
}

pub struct MemberValuePair {
    member: MemberId,
    value: ValueId,
}

pub struct MemberNamePair {
    member: MemberId,
    name: PropertyName,
}

pub struct Birth {
    cls: ClassId,
    object: ObjectAtBirth,
    parameter_properties: std.array_list.Managed(PropValuePair),
    stores: std.array_list.Managed(StoreAtBirth),
    values: std.array_list.Managed(ValueId),
    evaluated_first: std.array_list.Managed(MemberValuePair),

    ~init() {
        _.parameter_properties.deinit();
        _.stores.deinit();
        _.values.deinit();
        _.evaluated_first.deinit();
    }
}

pub struct ClassEvaluation {
    cls: ClassId,
    layout: LayoutId,
    class_object: ValueId,
    heritage: ValueId?,
    name: StringId,
    class_decorators: ValueId?,
    member_decorators: std.array_list.Managed(MemberValuePair),
    member_names: std.array_list.Managed(MemberNamePair),
    unconverted_keys: std.array_list.Managed(MemberValuePair),

    ~init() {
        _.member_decorators.deinit();
        _.member_names.deinit();
        _.unconverted_keys.deinit();
    }
}

pub struct ClassState {
    plans: std.AutoHashMap(ClassId, ClassPlan),
    constant_keys: std.AutoHashMap(MemberId, PropertyKeyId),
    entries_of_members: std.AutoHashMap(ClassId, std.AutoHashMap(MemberId, u32)),
    fields_under_signed_members: std.array_list.Managed(MemberId),

    static fn init(allocator: std.mem.Allocator, signed_members: []const MemberId): ClassState! {
        let list = std.array_list.Managed(MemberId).init(allocator);
        list.appendSlice(signed_members)?;
        return ClassState{
            plans: std.AutoHashMap(ClassId, ClassPlan).init(allocator),
            constant_keys: std.AutoHashMap(MemberId, PropertyKeyId).init(allocator),
            entries_of_members: std.AutoHashMap(ClassId, std.AutoHashMap(MemberId, u32)).init(allocator),
            fields_under_signed_members: list,
        };
    }

    ~init() {
        let p_it = _.plans.valueIterator();
        while (plan_ptr := p_it.next()) plan_ptr.~init();
        _.plans.deinit();
        _.constant_keys.deinit();
        let e_it = _.entries_of_members.valueIterator();
        while (sub := e_it.next()) sub.deinit();
        _.entries_of_members.deinit();
        _.fields_under_signed_members.deinit();
    }
}

pub fn count_this_super_and_return(places: []const u32, start: u32, end: u32): usize {
    return partition_point_u32(places, end) - partition_point_u32(places, start);
}

fn partition_point_u32(slice: []const u32, target: u32): usize {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub fn value_of_field_names_object(hir: auto, places: []const u32, member: MemberId): bool {
    const node = hir.memberAt(member);
    return count_this_super_and_return(places, node.name_pos, node.loc.end) != 0;
}

pub fn value_of_field_has_direct_eval(hir: auto, bound: auto, member: MemberId): bool {
    const node = hir.memberAt(member);
    for (entry of bound.runtime.eval_scopes()) {
        const pos = hir.exprAt(entry.expr).pos;
        if (pos >= node.name_pos && pos < node.loc.end) return true;
    }
    return false;
}

pub fn find_this_super_returns(allocator: std.mem.Allocator, hir: auto, bound: auto): std.array_list.Managed(u32)! {
    let places = std.array_list.Managed(u32).init(allocator);
    for (expr of hir.exprs) {
        if (expr.kind == .This || expr.kind == .Super || expr.kind == .Jsx) places.append(expr.pos)?;
    }
    let idx: u32 = 0;
    const stmt_len: u32 = @as(u32, @intCast(hir.stmts.len));
    while (idx < stmt_len) : (idx += 1) {
        const unit = bound.code_unit(bound.scope_of_stmt(idx));
        const is_other_fn = switch (unit) {
            .Function fn_id => hir.runtime_function_kind(fn_id) != .Constructor,
            .File, .FieldInitializer => false,
        };
        if (hir.stmtAt(idx).kind == .Return && !is_other_fn) places.append(hir.stmtAt(idx).loc.pos)?;
    }
    for (entry of bound.runtime.eval_scopes()) places.append(hir.exprAt(entry.expr).pos)?;
    const empty_ctx: void = undefined;
    std.mem.sort(u32, places.items, empty_ctx, comptime std.sort.asc(u32));
    return places;
}

pub fn has_standard_class_decorators(file: auto, cls: ClassId): bool {
    return has_decorators(file.hir, file.hir.classAt(cls).modifiers) && file.class_plan(cls).transform == ClassTransform.Standard;
}

pub fn is_class_named_by_its_declaration(file: auto, value: ExprId): bool {
    return switch (file.hir.exprAt(file.skip_type_syntax(value)).kind) {
        .Class cls => has_standard_class_decorators(file, cls),
        else => false,
    };
}

pub fn own_class(file: auto, cls: ClassId): ClassRef { return ClassRef{ file: file.file, cls: cls }; }
pub fn own_class_layout(file: auto, cls: ClassId): LayoutId { return file.class_layout(own_class(file, cls)); }

pub fn layout_of_private_storage(file: auto, cls: ClassId, member: MemberId): LayoutId {
    if (first := find_first_of_more_private_names(file.hir, cls, member)) {
        return layout_of_more_private_names(file, own_class(file, cls), first);
    }
    return own_class_layout(file, cls);
}

pub fn layout_of_more_private_names(file: auto, cls: ClassRef, first: MemberId): LayoutId {
    return file.fragment.declare_layout(LayoutKey{ MorePrivateNames: .{ class: cls, first: first } });
}

pub fn token_slot(file: auto, layout: LayoutId): ClassSlot {
    return switch (file.fragment.layout_key(layout)) {
        .MorePrivateNames mpn => ClassSlot{ TokenOfMorePrivateNames: mpn.first },
        else => ClassSlot.ClassToken,
    };
}

pub fn find_member_value(comptime T: type, values: []const struct { member: MemberId, value: T }, member: MemberId): T? {
    for (entry of values) { if (entry.member == member) return entry.value; }
    return null;
}
