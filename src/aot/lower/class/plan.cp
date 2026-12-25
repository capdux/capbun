// Source: bun-v1.5.0 src/aot/lower/class/plan.rs | Eco: decouple

import ir_keys from "../../ir/keys.cp";

pub const ClassSlot = ir_keys.ClassSlot;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ModifierId = u32;
pub const ParamId = u32;
pub const FileId = u32;

/// A layout has room for 4,095 fields. The members behind the first few thousand keep what is private in layouts of their own.
const MEMBERS_PER_LAYOUT: u32 = 4000;

pub enum ClassTransform { None, Legacy, Standard }
pub enum FieldSemantics { Define, Assign }
pub enum InitializerCall { AtThisBinding, AtInjectionPoint }

pub union(enum) InjectionPoint {
    Start: void,
    AfterSuperCall: ExprId,
    AfterEachSuperCall: void,
    fn is_after_each(): bool { switch (_.*) { .AfterEachSuperCall => return true, else => return false } }
}

pub union(enum) FieldValue {
    Undefined: void,
    Initializer: void,
    Decorated: u32,
    fn is_undefined(): bool { switch (_.*) { .Undefined => return true, else => return false } }
    fn is_initializer(): bool { switch (_.*) { .Initializer => return true, else => return false } }
}

pub struct FieldElementData { member: MemberId, value: FieldValue }
pub struct DecorationEntry { member: MemberId, is_instance: bool }

pub union(enum) ClassElement {
    Brand: void,
    ParameterPropertyField: ParamId,
    Field: FieldElementData,
    AccessorStorage: FieldElementData,
    AssignedField: MemberId,
    RunInitializers: u32,
    StaticBlock: MemberId,
    fn is_brand(): bool { switch (_.*) { .Brand => return true, else => return false } }
    fn is_assigned(): bool { switch (_.*) { .AssignedField => return true, else => return false } }
    fn is_defined_field(): bool {
        switch (_.*) { .ParameterPropertyField => return true, .AccessorStorage => return true, .Field => return true, else => return false }
    }
}

pub struct ClassPlan {
    transform: ClassTransform,
    field_semantics: FieldSemantics,
    constructor: FnId?,
    injection_point: InjectionPoint,
    initializer_call: InitializerCall,
    parameter_properties: std.array_list.Managed(ParamId),
    this_binding_elements: std.array_list.Managed(ClassElement),
    instance_elements: std.array_list.Managed(ClassElement),
    injected_elements: std.array_list.Managed(ClassElement),
    static_elements: std.array_list.Managed(ClassElement),
    elements_behind_class: std.array_list.Managed(ClassElement),
    decorations: std.array_list.Managed(DecorationEntry),
    instance_method_initializers: u32?,
    initializer_list_count: u32,

    static fn init(allocator: std.mem.Allocator, transform: ClassTransform, field_semantics: FieldSemantics, constructor: FnId?): ClassPlan {
        return ClassPlan{
            transform: transform, field_semantics: field_semantics, constructor: constructor,
            injection_point: InjectionPoint{ .Start = undefined }, initializer_call: .AtThisBinding,
            parameter_properties: std.array_list.Managed(ParamId).init(allocator),
            this_binding_elements: std.array_list.Managed(ClassElement).init(allocator),
            instance_elements: std.array_list.Managed(ClassElement).init(allocator),
            injected_elements: std.array_list.Managed(ClassElement).init(allocator),
            static_elements: std.array_list.Managed(ClassElement).init(allocator),
            elements_behind_class: std.array_list.Managed(ClassElement).init(allocator),
            decorations: std.array_list.Managed(DecorationEntry).init(allocator),
            instance_method_initializers: null, initializer_list_count: 0,
        };
    }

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

pub struct FieldsInConstructor {
    assigned: std.array_list.Managed(MemberId),
    defined: std.array_list.Managed(MemberId),
    ~init() { _.assigned.deinit(); _.defined.deinit(); }
}

pub union(enum) PrintedConstructor {
    None: void,
    Made: void,
    Written: FnId,
    fn is_made(): bool { switch (_.*) { .Made => return true, else => return false } }
}

pub struct PrintedForEachObject {
    constructor: PrintedConstructor,
    stands_at_statement: bool,
    fields_given_a_value: std.array_list.Managed(MemberId),
    ~init() { _.fields_given_a_value.deinit(); }
}

pub struct KeyThatHoldsDecorators {
    member: MemberId,
    lists: usize,
    members_without_a_key: std.array_list.Managed(MemberId),
    stands_behind_text_of_class: bool,
    ~init() { _.members_without_a_key.deinit(); }
}

pub struct KeyDecoratorList {
    items: std.array_list.Managed(KeyThatHoldsDecorators),
    static fn init(allocator: std.mem.Allocator): KeyDecoratorList {
        return KeyDecoratorList{ items: std.array_list.Managed(KeyThatHoldsDecorators).init(allocator) };
    }
    ~init() { for (*item of _.items.items) item.~init(); _.items.deinit(); }
}

pub fn has_decorators(hir: auto, modifiers: auto): bool {
    for (modifier of modifiers.iter()) {
        switch (hir.modifierAt(modifier).kind) {
            .Decorator => return true,
            .Keyword => {}
        }
    }
    return false;
}

pub fn is_filled_by_decorators(hir: auto, slot: ClassSlot): bool {
    switch (slot) { .PrivateMethod member => return has_decorators(hir, hir.memberAt(member).modifiers), else => return false }
}

pub fn is_declaration_only(hir: auto, member: MemberId): bool {
    const node = hir.memberAt(member);
    const is_legacy = hir.has_typescript_semantics() && hir.legacy_decorators;
    const is_private = switch (node.key) { .Private => true, else => false };
    return node.flags.is_ambient_or_abstract() && (is_legacy || is_private || !hir.has_runtime_member(member));
}

pub fn is_auto_accessor(hir: auto, member: MemberId): bool {
    const node = hir.memberAt(member);
    return node.kind == .Property && node.flags.is_accessor();
}

pub fn is_derived_class(hir: auto, cls_id: ClassId): bool { return hir.classAt(cls_id).extends.is_some(); }

pub fn has_private_static_storage(hir: auto, member: MemberId): bool {
    const node = hir.memberAt(member);
    if (node.kind != .Property || !node.flags.is_static() || is_declaration_only(hir, member)) return false;
    if (node.flags.is_accessor()) return true;
    switch (hir.runtime_member_key(member)) { .Private => return true, else => return false }
}

pub fn find_first_of_more_private_names(hir: auto, cls_id: ClassId, member: MemberId): MemberId? {
    const start = hir.classAt(cls_id).members.start;
    const place = member - start;
    if (place >= MEMBERS_PER_LAYOUT) return start + place - (place % MEMBERS_PER_LAYOUT);
    return null;
}

pub fn list_more_private_names(allocator: std.mem.Allocator, hir: auto, cls_id: ClassId): std.array_list.Managed(MemberId)! {
    let firsts = std.array_list.Managed(MemberId).init(allocator);
    errdefer firsts.deinit();
    let idx: usize = 0;
    for (member of hir.classAt(cls_id).members.iter()) {
        if (idx >= @as(usize, MEMBERS_PER_LAYOUT)) {
            const node = hir.memberAt(member);
            const is_priv = switch (hir.runtime_member_key(member)) { .Private => true, else => false };
            if (node.kind == .Property && !node.flags.is_static() && hir.has_runtime_member(member)
                && !is_declaration_only(hir, member) && (node.flags.is_accessor() || is_priv))
            {
                if (first := find_first_of_more_private_names(hir, cls_id, member)) {
                    if (firsts.items.len == 0 || firsts.items[firsts.items.len - 1] != first) firsts.append(first)?;
                }
            }
        }
        idx += 1;
    }
    return firsts;
}

pub fn brand_is_of_methods(hir: auto, bound: auto, cls_id: ClassId): bool {
    if (bound.runtime.is_computed()) {
        for (entry of bound.private_names_of_class(cls_id)) {
            if (entry.name.side == .Instance) {
                const is_field = switch (entry.name.members) { .Field => true, else => false };
                if (!is_field) return true;
            }
        }
    }
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        const node = hir.memberAt(member);
        if (is_auto_accessor(hir, member) && !node.flags.is_static() && !is_declaration_only(hir, member)) return true;
    }
    return false;
}

pub fn has_instance_brand(hir: auto, bound: auto, cls_id: ClassId): bool {
    if (bound.runtime.is_computed()) {
        for (entry of bound.private_names_of_class(cls_id)) { if (entry.name.side == .Instance) return true; }
    }
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        const node = hir.memberAt(member);
        if (is_auto_accessor(hir, member) && !node.flags.is_static() && !is_declaration_only(hir, member)) return true;
    }
    return false;
}

pub fn is_decorated_private_name(hir: auto, transform: ClassTransform, name: auto): bool {
    if (transform != .Standard) return false;
    switch (name.members) {
        .Field member => return has_decorators(hir, hir.memberAt(member).modifiers),
        .Method member => return has_decorators(hir, hir.memberAt(member).modifiers),
        .AutoAccessor member => return has_decorators(hir, hir.memberAt(member).modifiers),
        .Accessor acc => {
            if (g := acc.getter) { if (has_decorators(hir, hir.memberAt(g).modifiers)) return true; }
            if (s := acc.setter) { if (has_decorators(hir, hir.memberAt(s).modifiers)) return true; }
            return false;
        }
    }
}

fn has_decorated_private_name(hir: auto, bound: auto, transform: ClassTransform, member: MemberId): bool {
    if (name := bound.private_name_of_member(member)) return is_decorated_private_name(hir, transform, bound.private_name(name));
    return false;
}

fn compute_class_transform(hir: auto, bound: auto, cls_id: ClassId, decorators_mod: auto): ClassTransform {
    if (hir.has_typescript_semantics() && hir.legacy_decorators) {
        switch (bound.class_owner[@as(usize, cls_id)]) {
            .Stmt => return if (decorators_mod.has_legacy_decorators(hir, cls_id)) .Legacy else .None,
            .Expr => return .None,
        }
    }
    if (has_decorators(hir, hir.classAt(cls_id).modifiers)) return .Standard;
    for (member of hir.classAt(cls_id).members.iter()) {
        if (hir.has_runtime_member(member) && has_decorators(hir, hir.memberAt(member).modifiers)) return .Standard;
    }
    return .None;
}

fn has_computed_field_key(hir: auto, member: MemberId): bool {
    const node = hir.memberAt(member);
    if (node.kind != .Property || is_declaration_only(hir, member)) return false;
    switch (hir.runtime_member_key(member)) { .Computed => return true, else => return false }
}

pub fn find_fields_under_signed_members(
    allocator: std.mem.Allocator,
    members: auto,
    file: FileId,
): std.array_list.Managed(MemberId)! {
    let found = std.array_list.Managed(MemberId).init(allocator);
    errdefer found.deinit();
    const hir = members.files.hir(file);
    if (hir.enums.len == 0) return found;
    let cls_idx: u32 = 0;
    while (cls_idx < @as(u32, @intCast(hir.classes.len))) : (cls_idx += 1) {
        for (member of hir.classAt(cls_idx).members.iter()) {
            if (!hir.has_runtime_member(member)) continue;
            switch (hir.runtime_member_key(member)) {
                .Computed key => {
                    if (members.find_signed_member_in_place(file, key) != null) {
                        found.append(member)?;
                    }
                }
                else => {}
            }
        }
    }
    return found;
}

fn has_key_folded_by_bun_run(hir: auto, compiled: auto, member: MemberId): bool {
    const key: ExprId = switch (hir.runtime_member_key(member)) {
        .Computed k => k,
        else => return false,
    };
    const decisions = compiled.analysis.decisions;
    const unwrapped = hir.skip_type_assertions(key);
    if (compiled.settings.bun_run_assigns_class_fields) {
        return decisions.is_string_or_number_under_minify_syntax(hir, unwrapped);
    }
    return decisions.is_string_or_number_in_bun_run(hir, unwrapped);
}

fn find_injection_point(
    allocator: std.mem.Allocator,
    hir: auto,
    cls_id: ClassId,
    constructor: FnId,
): InjectionPoint! {
    if (!is_derived_class(hir, cls_id)) {
        return InjectionPoint{ .Start = undefined };
    }
    const statements = switch (hir.fnAt(constructor).body) {
        .Block s => s,
        else => return InjectionPoint{ .Start = undefined },
    };
    const top_level = hir.find_super_call_statement(constructor);
    let stack = std.array_list.Managed(@TypeOf(hir.stmt_tree_node(0))).init(allocator);
    defer stack.deinit();
    for (it of hir.ids(statements)) {
        if (found := top_level) {
            if (found.stmt == it) break;
        }
        stack.append(hir.stmt_tree_node(it))?;
    }
    while (stack.items.len > 0) {
        const node = stack.pop().?;
        switch (node) {
            .Function function => {
                if (hir.fnAt(function).kind != .Arrow) continue;
            }
            .Expr expression => {
                switch (hir.exprAt(expression).kind) {
                    .Call call => {
                        switch (hir.exprAt(hir.callAt(call).callee).kind) {
                            .Super => return InjectionPoint{ .AfterEachSuperCall = undefined },
                            else => {}
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
        hir.push_children(node, *stack)?;
    }
    if (found := top_level) {
        return InjectionPoint{ .AfterSuperCall = found.call };
    }
    return InjectionPoint{ .Start = undefined };
}

fn create_field_element(hir: auto, member: MemberId, value: FieldValue): ClassElement {
    const data = FieldElementData{ member: member, value: value };
    if (is_auto_accessor(hir, member)) {
        return ClassElement{ .AccessorStorage = data };
    }
    return ClassElement{ .Field = data };
}

fn push_defined_field(
    hir: auto,
    lists: auto,
    elements: *std.array_list.Managed(ClassElement),
    member: MemberId,
)! {
    const init_opt = lists.get(member);
    let value = FieldValue{ .Undefined = undefined };
    if (inits := init_opt) {
        value = FieldValue{ .Decorated = inits.value };
    } else if (hir.memberAt(member).init.is_some()) {
        value = FieldValue{ .Initializer = undefined };
    }
    elements.append(create_field_element(hir, member, value))?;
    if (inits := init_opt) {
        elements.append(ClassElement{ .RunInitializers = inits.extra })?;
    }
}

fn plan_instance_field(hir: auto, lists: auto, member: MemberId, plan: *ClassPlan)! {
    const is_private = switch (hir.runtime_member_key(member)) {
        .Private => true,
        else => false,
    };
    const is_public_accessor = is_auto_accessor(hir, member) && !is_private;
    if (plan.field_semantics == .Define || is_public_accessor) {
        push_defined_field(hir, lists, *plan.instance_elements, member)?;
        return;
    }
    if (is_private) {
        plan.this_binding_elements.append(create_field_element(hir, member, FieldValue{ .Undefined = undefined }))?;
    }
    if (hir.memberAt(member).init.is_some()) {
        plan.instance_elements.append(ClassElement{ .AssignedField = member })?;
    }
}

fn plan_elements(
    hir: auto,
    bound: auto,
    cls_id: ClassId,
    lists: auto,
    declares_param_props: bool,
    plan: *ClassPlan,
)! {
    if (has_instance_brand(hir, bound, cls_id)) {
        plan.instance_elements.append(ClassElement{ .Brand = undefined })?;
    }
    if (initializers := plan.instance_method_initializers) {
        plan.instance_elements.append(ClassElement{ .RunInitializers = initializers })?;
    }
    if (declares_param_props) {
        for (p of plan.parameter_properties.items) {
            plan.instance_elements.append(ClassElement{ .ParameterPropertyField = p })?;
        }
    }
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        const node = hir.memberAt(member);
        switch (node.kind) {
            .StaticBlock => plan.static_elements.append(ClassElement{ .StaticBlock = member })?,
            .Property => {
                if (is_declaration_only(hir, member)) continue;
                if (node.flags.is_static()) {
                    push_defined_field(hir, lists, *plan.static_elements, member)?;
                } else {
                    plan_instance_field(hir, lists, member, plan)?;
                }
            }
            else => {}
        }
    }
}

fn plan_initializer_call(plan: *ClassPlan)! {
    let has_defined_field = false;
    for (el of plan.instance_elements.items) {
        if (el.is_defined_field()) {
            has_defined_field = true;
            break;
        }
    }
    const can_inject = !plan.injection_point.is_after_each();
    const is_at_injection = plan.field_semantics == .Assign
        || (plan.transform == .Standard && !has_defined_field);
    if (!is_at_injection) {
        if (can_inject) {
            let end: usize = 0;
            let idx = plan.instance_elements.items.len;
            while (idx > 0) {
                idx -= 1;
                const el = plan.instance_elements.items[idx];
                const is_run = switch (el) {
                    .RunInitializers => true,
                    else => false,
                };
                if (!el.is_assigned() && !is_run) {
                    end = idx + 1;
                    break;
                }
            }
            plan.injected_elements.appendSlice(plan.instance_elements.items[end..])?;
            plan.instance_elements.items.len = end;
        }
        return;
    }
    plan.initializer_call = .AtInjectionPoint;
    if (plan.instance_elements.items.len > 0 && plan.instance_elements.items[0].is_brand()) {
        * = plan.instance_elements.orderedRemove(0);
        plan.this_binding_elements.insert(0, ClassElement{ .Brand = undefined })?;
    }
    let all_assigned = plan.instance_elements.items.len > 0;
    for (el of plan.instance_elements.items) {
        if (!el.is_assigned()) {
            all_assigned = false;
            break;
        }
    }
    if (plan.field_semantics == .Assign && can_inject && all_assigned) {
        plan.injected_elements.insertSlice(0, plan.instance_elements.items)?;
        plan.instance_elements.clearRetainingCapacity();
        return;
    }
    if (plan.instance_elements.items.len == 0) {
        plan.initializer_call = .AtThisBinding;
        const tmp = plan.instance_elements;
        plan.instance_elements = plan.this_binding_elements;
        plan.this_binding_elements = tmp;
    }
}

pub fn plan_class(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    compiled: auto,
    fields_under_signed_members: []const MemberId,
    cls_id: ClassId,
    decorators_mod: auto,
): ClassPlan! {
    const transform = compute_class_transform(hir, bound, cls_id, decorators_mod);
    let has_accessor = false;
    let keeps_fields = false;
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        if (is_auto_accessor(hir, member) && !is_declaration_only(hir, member)) {
            has_accessor = true;
        }
        if (has_computed_field_key(hir, member)
            && !is_auto_accessor(hir, member)
            && !hir.memberAt(member).flags.is_static()
            && !has_key_folded_by_bun_run(hir, compiled, member)
            && !contains_member(fields_under_signed_members, member))
        {
            keeps_fields = true;
        }
    }
    const is_asked_to_assign = hir.has_typescript_semantics()
        && compiled.settings.use_define_for_class_fields == false
        && transform != .Standard
        && (hir.legacy_decorators || !has_accessor);
    const field_semantics: FieldSemantics = if (is_asked_to_assign && !keeps_fields) .Assign else .Define;
    const ctor_member = hir.find_runtime_constructor(cls_id);
    const ctor_fn: FnId? = if (m := ctor_member) hir.memberAt(m).func else null;
    let plan = ClassPlan.init(allocator, transform, field_semantics, ctor_fn);
    errdefer plan.~init();
    if (constructor := plan.constructor) {
        plan.injection_point = find_injection_point(allocator, hir, cls_id, constructor)?;
        for (p of hir.parameter_properties(constructor)) {
            plan.parameter_properties.append(p)?;
        }
    }
    const declares = !is_asked_to_assign;
    switch (transform) {
        .None => {
            const no_lists = decorators_mod.empty_initializer_lists();
            plan_elements(hir, bound, cls_id, no_lists, declares, *plan)?;
        }
        .Legacy => {
            const no_lists = decorators_mod.empty_initializer_lists();
            plan_elements(hir, bound, cls_id, no_lists, declares, *plan)?;
            decorators_mod.move_decorated_fields(hir, *plan)?;
        }
        .Standard => {
            let lists = decorators_mod.plan_decorations(allocator, hir, cls_id, *plan)?;
            defer lists.~init();
            plan_elements(hir, bound, cls_id, lists, declares, *plan)?;
        }
    }
    plan_initializer_call(*plan)?;
    return plan;
}

fn find_member_slot(hir: auto, bound: auto, transform: ClassTransform, member: MemberId): ClassSlot? {
    switch (hir.memberAt(member).kind) {
        .Property => {
            if (has_computed_field_key(hir, member)) {
                return ClassSlot{ .ComputedKey = member };
            }
            if (is_auto_accessor(hir, member) && has_decorated_private_name(hir, bound, transform, member)) {
                return ClassSlot{ .PrivateMethod = member };
            }
            return null;
        }
        .Method => return private_method_slot(hir, member),
        .Getter => return private_method_slot(hir, member),
        .Setter => return private_method_slot(hir, member),
        else => return null,
    }
}

fn private_method_slot(hir: auto, member: MemberId): ClassSlot? {
    switch (hir.runtime_member_key(member)) {
        .Private => return ClassSlot{ .PrivateMethod = member },
        else => return null,
    }
}

pub fn find_fields_evaluated_in_constructor(
    allocator: std.mem.Allocator, hir: auto, bound: auto, compiled: auto,
    fields_under_signed_members: []const MemberId, cls_id: ClassId,
    decorators_mod: auto, ctor_mod: auto, text_provider: auto,
): FieldsInConstructor! {
    let plan = plan_class(allocator, hir, bound, compiled, fields_under_signed_members, cls_id, decorators_mod)?;
    defer plan.~init();
    let assigned = std.array_list.Managed(MemberId).init(allocator);
    errdefer assigned.deinit();
    for (el of plan.injected_elements.items) {
        switch (el) { .AssignedField member => assigned.append(member)?, else => {} }
    }
    let defined = std.array_list.Managed(MemberId).init(allocator);
    errdefer defined.deinit();
    for (el of plan.instance_elements.items) {
        switch (el) { .Field data => { if (data.value.is_initializer()) defined.append(data.member)?; } else => {} }
    }
    if (defined.items.len > 0) {
        let is_at_birth = false;
        if (constructor := plan.constructor) {
            if (!is_derived_class(hir, cls_id) && ctor_mod.find_initial_fields(text_provider.get(), plan, constructor) != null) is_at_birth = true;
        }
        if (!is_at_birth) defined.clearRetainingCapacity();
    }
    return FieldsInConstructor{ assigned: assigned, defined: defined };
}

pub fn is_printed_as_getter_and_setter(hir: auto, member: MemberId): bool {
    if (!is_auto_accessor(hir, member) || is_declaration_only(hir, member)) return false;
    switch (hir.runtime_member_key(member)) { .Private => return false, else => return true }
}

pub fn find_keys_that_hold_decorators(
    allocator: std.mem.Allocator, hir: auto, cls_id: ClassId, printed: PrintedForEachObject,
): KeyDecoratorList! {
    let keys = KeyDecoratorList.init(allocator);
    errdefer keys.~init();
    let waiting = std.array_list.Managed(MemberId).init(allocator);
    defer waiting.deinit();
    let stands_behind = true;
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        const node = hir.memberAt(member);
        const kind = hir.runtime_member_kind(member);
        const is_static = node.flags.is_static();
        const is_decorated = has_decorators(hir, node.modifiers);
        const is_private = switch (hir.runtime_member_key(member)) { .Private => true, else => false };
        const is_accessor = is_auto_accessor(hir, member) && (is_decorated || !is_private);
        if (is_private) {
            if (is_decorated) waiting.append(member)?;
        } else if (kind != .Constructor && kind != .StaticBlock) {
            let owned_waiting = std.array_list.Managed(MemberId).init(allocator);
            errdefer owned_waiting.deinit();
            owned_waiting.appendSlice(waiting.items)?;
            keys.items.append(KeyThatHoldsDecorators{
                member: member, lists: owned_waiting.items.len + @as(usize, if (is_decorated) 1 else 0),
                members_without_a_key: owned_waiting, stands_behind_text_of_class: stands_behind,
            })?;
            waiting.clearRetainingCapacity();
        }
        if (kind == .Property) {
            if (is_accessor && is_private && !is_static) {}
            else if (is_accessor || (is_static && is_decorated)) { stands_behind = true; }
            else { stands_behind = node.init.is_none() && (is_decorated || contains_member(printed.fields_given_a_value.items, member)); }
        } else {
            stands_behind = false;
        }
    }
    if (keys.items.items.len > 0 && waiting.items.len > 0) {
        const last = *keys.items.items[keys.items.items.len - 1];
        last.lists += waiting.items.len;
        last.members_without_a_key.appendSlice(waiting.items)?;
    }
    let w: usize = 0;
    let r: usize = 0;
    while (r < keys.items.items.len) : (r += 1) {
        if (keys.items.items[r].lists > 0) {
            if (w != r) keys.items.items[w] = keys.items.items[r];
            w += 1;
        } else {
            keys.items.items[r].~init();
        }
    }
    keys.items.items.len = w;
    return keys;
}

pub fn find_what_is_printed_for_each_object(
    allocator: std.mem.Allocator, hir: auto, bound: auto, compiled: auto,
    fields_under_signed_members: []const MemberId, cls_id: ClassId, decorators_mod: auto,
): PrintedForEachObject! {
    let plan = plan_class(allocator, hir, bound, compiled, fields_under_signed_members, cls_id, decorators_mod)?;
    defer plan.~init();
    let fields_given = std.array_list.Managed(MemberId).init(allocator);
    errdefer fields_given.deinit();
    let waits_for_field = false;
    let has_instance_decoration = false;
    for (decoration of plan.decorations.items) {
        if (decoration.is_instance) {
            has_instance_decoration = true;
            if (hir.memberAt(decoration.member).kind != .Property) waits_for_field = true;
        }
    }
    step_printed_elements(hir, plan, plan.instance_elements.items, *waits_for_field, *fields_given)?;
    step_printed_elements(hir, plan, plan.injected_elements.items, *waits_for_field, *fields_given)?;
    let constructor = PrintedConstructor{ .None = undefined };
    if (written := plan.constructor) { constructor = PrintedConstructor{ .Written = written }; }
    else if (waits_for_field) { constructor = PrintedConstructor{ .Made = undefined }; }
    return PrintedForEachObject{
        constructor: constructor,
        stands_at_statement: constructor.is_made() || fields_given.items.len > 0 || has_instance_decoration,
        fields_given_a_value: fields_given,
    };
}

fn step_printed_elements(
    hir: auto, plan: ClassPlan, elements: []const ClassElement,
    waits_for_field: *bool, fields_given: *std.array_list.Managed(MemberId),
)! {
    for (el of elements) {
        switch (el) {
            .Brand => {}
            .StaticBlock => {}
            .RunInitializers inits => {
                if (plan.instance_method_initializers == null || plan.instance_method_initializers.? != inits) waits_for_field.* = true;
            }
            .AssignedField => waits_for_field.* = true,
            .ParameterPropertyField => { if (plan.field_semantics != .Assign) waits_for_field.* = false; }
            .Field data => {
                if (plan.field_semantics != .Assign) {
                    const was = waits_for_field.*;
                    waits_for_field.* = false;
                    if (was && data.value.is_undefined() && !is_printed_as_getter_and_setter(hir, data.member)) fields_given.append(data.member)?;
                }
            }
            .AccessorStorage data => {
                if (plan.field_semantics != .Assign) {
                    const was = waits_for_field.*;
                    waits_for_field.* = false;
                    if (was && data.value.is_undefined() && !is_printed_as_getter_and_setter(hir, data.member)) fields_given.append(data.member)?;
                }
            }
        }
    }
}

pub fn class_slots(
    allocator: std.mem.Allocator, hir: auto, bound: auto, compiled: auto,
    fields_under_signed_members: []const MemberId, cls_id: ClassId, decorators_mod: auto,
): std.array_list.Managed(ClassSlot)! {
    let plan = plan_class(allocator, hir, bound, compiled, fields_under_signed_members, cls_id, decorators_mod)?;
    defer plan.~init();
    let slots = std.array_list.Managed(ClassSlot).init(allocator);
    errdefer slots.deinit();
    slots.append(ClassSlot{ .ClassObject = undefined })?;
    if (has_instance_brand(hir, bound, cls_id)) {
        slots.append(ClassSlot{ .ClassToken = undefined })?;
        let firsts = list_more_private_names(allocator, hir, cls_id)?;
        defer firsts.deinit();
        for (first of firsts.items) slots.append(ClassSlot{ .TokenOfMorePrivateNames = first })?;
    }
    for (member of hir.classAt(cls_id).members.iter()) {
        if (!hir.has_runtime_member(member)) continue;
        if (slot := find_member_slot(hir, bound, plan.transform, member)) slots.append(slot)?;
        if (has_private_static_storage(hir, member)) slots.append(ClassSlot{ .StaticField = member })?;
    }
    if (plan.initializer_list_count > 0) slots.append(ClassSlot{ .DecoratorState = undefined })?;
    return slots;
}

fn contains_member(items: []const MemberId, target: MemberId): bool {
    for (item of items) { if (item == target) return true; }
    return false;
}
