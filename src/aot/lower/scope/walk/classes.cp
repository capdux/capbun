// Source: bun-v1.5.0 src/aot/lower/scope/walk/classes.rs | Eco: decouple

import ir_keys from "../../../ir/keys.cp";
import walk_mod from "../walk.cp";

pub const ClassSlot = ir_keys.ClassSlot;
pub const FunctionKey = ir_keys.FunctionKey;
pub const Access = walk_mod.Access;
pub const WalkContext = walk_mod.WalkContext;
pub const WalkTask = walk_mod.WalkTask;
pub const WalkedFunctionId = walk_mod.WalkedFunctionId;
pub const MemberFnPair = walk_mod.MemberFnPair;
pub const ScopeSlotPair = walk_mod.ScopeSlotPair;
pub const ClassId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;
pub const FnId = u32;

fn has_slot(sorted_slots: []const ClassSlot, slot: ClassSlot): bool {
    for (item of sorted_slots) {
        if (item.eql(slot)) return true;
    }
    return false;
}

fn contains_member(sorted: []const MemberId, target: MemberId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] < target) {
            lo = mid + 1;
        } else if (sorted[mid] > target) {
            hi = mid;
        } else {
            return true;
        }
    }
    return false;
}

fn slot_initialization(walker: auto, scope: ScopeId, slot: ClassSlot): WalkTask {
    return WalkTask{ InitializeSlot: ScopeSlotPair{ scope: scope, slot: walker.encode_class_scope_slot(slot) } };
}

fn function_of_field(
    in_ctor_assigned: []const MemberId,
    in_ctor_defined: []const MemberId,
    constructor: WalkedFunctionId,
    instance_initializer: WalkedFunctionId,
    member: MemberId,
): WalkedFunctionId {
    if (contains_member(in_ctor_assigned, member) || contains_member(in_ctor_defined, member)) {
        return constructor;
    }
    return instance_initializer;
}

pub fn visit_class(allocator: std.mem.Allocator, walker: auto, cls_id: ClassId, context: WalkContext)! {
    const hir = walker.hir;
    const bound = walker.bound;
    if (hir.classAt(cls_id).flags.is_ambient()) {
        return;
    }
    const scope = bound.class_scope[cls_id];
    const inner_name = bound.inner_class_symbol(cls_id);
    let slots = walker.collect_sorted_class_slots(allocator, cls_id)?;
    defer slots.deinit();

    let source_constructor: FnId? = null;
    for (member of hir.classAt(cls_id).members.iter()) {
        if (hir.runtime_member_kind(member) == .Constructor && walker.is_live_function(hir.memberAt(member).func)) {
            source_constructor = hir.memberAt(member).func;
            break;
        }
    }

    const file_id = walker.input.file;
    const creator = context.function;
    const constructor = if (fn_id := source_constructor)
        walker.declare_function(fn_id, creator).?
    else
        walker.add_function(FunctionKey.implicitConstructor(file_id, cls_id), creator);

    walker.hold_run_of_test_file(constructor);
    const instance_initializer = walker.add_function(FunctionKey.instanceInitializer(file_id, cls_id), constructor);
    const static_initializer = walker.add_function(FunctionKey.staticInitializer(file_id, cls_id), creator);

    walker.enter_scope(bound.symbol_scope(inner_name), context);
    walker.enter_scope(scope, context);
    for (binding of walker.metadata_bindings_of(cls_id)) {
        walker.note_binding_is_looked_at(binding);
        walker.record_binding_use(context, binding, Access.Read);
    }

    const in_ctor = walker.find_fields_evaluated_in_constructor(cls_id);
    for (m of in_ctor.assigned) {
        walker.fields_evaluated_in_constructors.put(m, {}) catch {};
    }

    for (slot of slots.items) {
        var_users: {
            let u0: WalkedFunctionId? = null;
            let u1: WalkedFunctionId? = null;
            switch (slot) {
                .ClassToken, .TokenOfMorePrivateNames => {
                    u0 = instance_initializer;
                }
                .ComputedKey member => {
                    if (bound.is_field_assigned_behind_class(member)) {
                        u0 = creator;
                    } else {
                        u0 = function_of_field(in_ctor.assigned, in_ctor.defined, constructor, instance_initializer, member);
                        u1 = static_initializer;
                    }
                }
                .DecoratorState => {
                    u0 = instance_initializer;
                    u1 = static_initializer;
                }
                .ClassObject, .StaticField => {
                    u1 = static_initializer;
                }
                .PrivateMethod => {}
            }
            if (user := u0) walker.record_class_slot_use(user, scope, slot);
            if (user := u1) walker.record_class_slot_use(user, scope, slot);
            break :var_users;
        }
    }

    const first_store = u32(walker.walk.symbol_stores.items.len);
    const decorators = walker.class_decorators_of(cls_id);
    const is_decorated = decorators.len > 0;
    for (entry of decorators) {
        walker.push_task(WalkTask{ Expression: entry.expression }, context);
    }
    const ext_arr: [1]u32 = [hir.classAt(cls_id).extends];
    walker.push_expressions(ext_arr[0..1], context);
    if (has_slot(slots.items, ClassSlot.ClassToken)) {
        walker.push_task(slot_initialization(walker, scope, ClassSlot.ClassToken), context);
    }
    for (slot of slots.items) {
        switch (slot) {
            .TokenOfMorePrivateNames => {
                walker.push_task(slot_initialization(walker, scope, slot), context);
            }
            else => {}
        }
    }
    walker.push_task(WalkTask{ MarkCreated: constructor }, context);
    walker.push_task(WalkTask{ MarkCreated: instance_initializer }, context);
    if (fn_id := source_constructor) {
        const top_scope = bound.fns[fn_id].scope;
        walker.record_this_slot_use(constructor, top_scope);
        const inner = walker.enter_unit(constructor, top_scope);
        walker.push_function_code(fn_id, inner);
    }
    walker.push_task(slot_initialization(walker, scope, ClassSlot.ClassObject), context);
    push_members(walker, cls_id, in_ctor.assigned, in_ctor.defined, constructor, instance_initializer, slots.items, context)?;
    walker.push_initialization(inner_name, context);
    if (own_sym := bound.own_binding_of_decorated_class(inner_name)) {
        walker.push_initialization(own_sym, context);
    }
    for (slot of slots.items) {
        switch (slot) {
            .PrivateMethod member => {
                if (walker.has_member_decorators(member)) {
                    walker.push_task(slot_initialization(walker, scope, slot), context);
                }
            }
            .ClassObject, .ClassToken, .ComputedKey, .StaticField, .DecoratorState, .TokenOfMorePrivateNames => {}
        }
    }
    walker.push_task(WalkTask{ MarkCreated: static_initializer }, context);
    for (member of hir.classAt(cls_id).members.iter()) {
        const node = hir.memberAt(member);
        if (node.flags.is_ambient()) continue;
        switch (node.kind) {
            .Property => {
                if (!node.flags.is_static()) continue;
                if (bound.is_field_assigned_behind_class(member)) {
                    push_field_assigned_behind_class(walker, member, context)?;
                } else {
                    push_field_initializer(walker, member, static_initializer)?;
                }
            }
            .StaticBlock => walker.visit_function(node.func, static_initializer),
            .Method, .Getter, .Setter, .Constructor, .CallSignature, .ConstructSignature, .IndexSignature => {}
        }
    }
    if (is_decorated) {
        walker.push_task(WalkTask{ EndDecoratedClass: first_store }, context);
    }
}

fn is_made_first(walker: auto, slots: []const ClassSlot, member: MemberId): bool {
    const hir = walker.hir;
    const node = hir.memberAt(member);
    const is_method = switch (hir.runtime_member_kind(member)) {
        .Method, .Getter, .Setter => true,
        else => false,
    };
    return is_method
        && !node.flags.is_ambient()
        && !walker.has_member_decorators(member)
        && has_slot(slots, ClassSlot.privateMethod(member));
}

fn push_members(
    walker: auto,
    cls_id: ClassId,
    in_ctor_assigned: []const MemberId,
    in_ctor_defined: []const MemberId,
    constructor: WalkedFunctionId,
    instance_initializer: WalkedFunctionId,
    slots: []const ClassSlot,
    context: WalkContext,
)! {
    const hir = walker.hir;
    const scope = walker.bound.class_scope[cls_id];
    const has_token = has_slot(slots, ClassSlot.ClassToken);

    for (member of hir.classAt(cls_id).members.iter()) {
        if (is_made_first(walker, slots, member)) {
            walker.visit_function(hir.memberAt(member).func, context.function);
            const slot = ClassSlot.privateMethod(member);
            walker.push_task(slot_initialization(walker, scope, slot), context);
        }
    }
    for (member of hir.classAt(cls_id).members.iter()) {
        const node = hir.memberAt(member);
        const key = hir.runtime_member_key(member);
        switch (key) {
            .Computed expression => {
                const expr_arr: [1]u32 = [expression];
                walker.push_expressions(expr_arr[0..1], context);
            }
            else => {}
        }
        const key_slot = ClassSlot.computedKey(member);
        if (has_slot(slots, key_slot)) {
            walker.push_task(slot_initialization(walker, scope, key_slot), context);
        }
        if (node.flags.is_ambient()) continue;
        const is_decorated = walker.has_member_decorators(member);
        switch (hir.runtime_member_kind(member)) {
            .Method, .Getter, .Setter => {
                if (!is_made_first(walker, slots, member)) {
                    walker.visit_function(node.func, context.function);
                }
            }
            .Property => {
                if (!node.flags.is_static()) {
                    const target_fn = function_of_field(in_ctor_assigned, in_ctor_defined, constructor, instance_initializer, member);
                    push_field_initializer(walker, member, target_fn)?;
                }
            }
            else => continue,
        }
        const is_private = switch (key) {
            .Private => true,
            else => false,
        };
        if ((is_decorated && is_private) || walker.is_auto_accessor(member)) {
            add_accessor_functions(walker, member, scope, has_token, context);
        }
    }
}

fn push_field_initializer(walker: auto, member: MemberId, function: WalkedFunctionId)! {
    const initializer = walker.hir.memberAt(member).init;
    const scope_opt = walker.bound.field_initializer_scope(member);
    if (scope_opt == null) {
        std.debug.assert(initializer.is_none());
        return;
    }
    const ctx = walker.enter_unit(function, scope_opt.?);
    walker.walk.function_of_field.append(MemberFnPair{ member: member, function: function })?;
    const arr: [1]u32 = [initializer];
    walker.push_expressions(arr[0..1], ctx);
}

fn push_field_assigned_behind_class(walker: auto, member: MemberId, around_class: WalkContext)! {
    const scope = walker.bound.field_initializer_scope(member).?;
    std.debug.assert(walker.lexical_owners[scope] == around_class.lexical_scope);
    walker.enter_scope(scope, around_class);
    walker.walk.function_of_field.append(MemberFnPair{ member: member, function: around_class.function })?;
    const arr: [1]u32 = [walker.hir.memberAt(member).init];
    walker.push_expressions(arr[0..1], around_class);
}

fn add_accessor_functions(
    walker: auto,
    member: MemberId,
    scope: ScopeId,
    has_token: bool,
    context: WalkContext,
) {
    const file_id = walker.input.file;
    const is_static = walker.hir.memberAt(member).flags.is_static();
    const is_private = switch (walker.hir.runtime_member_key(member)) {
        .Private => true,
        else => false,
    };
    let brand: ClassSlot? = null;
    if (is_static) {
        brand = ClassSlot.ClassObject;
    } else if (has_token) {
        const cls_opt = walker.bound.member_class(member);
        if (cls_id := cls_opt) {
            if (first := walker.find_first_of_more_private_names(cls_id, member)) {
                brand = ClassSlot.tokenOfMorePrivateNames(first);
            } else {
                brand = ClassSlot.ClassToken;
            }
        } else {
            brand = ClassSlot.ClassToken;
        }
    }
    const storage: ClassSlot? = if (walker.has_private_static_storage(member))
        ClassSlot.staticField(member)
    else
        null;

    const getter_id = walker.add_function(FunctionKey.accessorGetter(file_id, member), context.function);
    walker.push_task(WalkTask{ MarkCreated: getter_id }, context);
    if (b := brand) walker.record_class_slot_use(getter_id, scope, b);
    if (s := storage) walker.record_class_slot_use(getter_id, scope, s);

    const setter_id = walker.add_function(FunctionKey.accessorSetter(file_id, member), context.function);
    walker.push_task(WalkTask{ MarkCreated: setter_id }, context);
    if (b := brand) walker.record_class_slot_use(setter_id, scope, b);
    if (s := storage) walker.record_class_slot_use(setter_id, scope, s);

    if (is_private) {
        const test_id = walker.add_function(FunctionKey.privateNameTest(file_id, member), context.function);
        walker.push_task(WalkTask{ MarkCreated: test_id }, context);
        if (b := brand) walker.record_class_slot_use(test_id, scope, b);
        if (s := storage) walker.record_class_slot_use(test_id, scope, s);
    }
}
