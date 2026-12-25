// Source: bun-v1.5.0 src/aot/lower/class/constructor.rs | Eco: decouple
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";
import fields_mod from "./fields.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const HomeObjectKind = ir_generated.HomeObjectKind;
pub const RuntimeErrorKind = ir_generated.RuntimeErrorKind;
pub const FunctionId = ir_ids.FunctionId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const TypeTable = ir_types.TypeTable;
pub const FieldSemantics = fields_mod.FieldSemantics;
pub const FieldPropertyName = fields_mod.FieldPropertyName;

pub const Atom = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ParamId = u32;
pub const PrivateNameId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub struct StoreAtBirth {
    statement: StmtId,
    member: MemberId,
    target: ExprId,
    value: ExprId,
}

pub struct MemberValue {
    member: MemberId,
    value: ValueId,
}

pub struct ParamPropValue {
    name: FieldPropertyName,
    value: ValueId,
}

pub struct PendingObject {
    prototype: ValueId,
    scope: ScopeId,
}

pub union(enum) ObjectAtBirth {
    Allocated: ValueId,
    Pending: PendingObject,
}

pub struct Birth {
    class_id: ClassId,
    object: ObjectAtBirth,
    parameter_properties: std.array_list.Managed(ParamPropValue),
    stores: std.array_list.Managed(StoreAtBirth),
    values: std.array_list.Managed(ValueId),
    evaluated_first: std.array_list.Managed(MemberValue),
    ~init() {
        _.parameter_properties.deinit();
        _.stores.deinit();
        _.values.deinit();
        _.evaluated_first.deinit();
    }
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

pub struct SuperCallParts {
    callee: ValueId,
    initializer: ValueId?,
}

pub struct AssignmentTarget {
    target: ExprId,
    value: ExprId,
}

pub struct NameKey {
    is_private: bool,
    atom: Atom,
}

pub struct UnfilledFields {
    named: std.AutoHashMap(Atom, MemberId),
    private_members: std.AutoHashMap(PrivateNameId, MemberId),
    evaluated_first: std.array_list.Managed(MemberId),
    static fn init(allocator: std.mem.Allocator): UnfilledFields {
        return UnfilledFields{
            named: std.AutoHashMap(Atom, MemberId).init(allocator),
            private_members: std.AutoHashMap(PrivateNameId, MemberId).init(allocator),
            evaluated_first: std.array_list.Managed(MemberId).init(allocator),
        };
    }
    ~init() {
        _.named.deinit();
        _.private_members.deinit();
        _.evaluated_first.deinit();
    }
    fn take(*_, hir: auto, bound: auto, target: ExprId): MemberId? {
        const dot = switch (hir.exprAt(target).kind) {
            .Dot d => d,
            else => return null,
        };
        if (dot.chain != .No || hir.exprAt(dot.obj).kind != .This) return null;
        if (priv_name := bound.private_name_of_reference(target)) {
            if (kv := _.private_members.fetchRemove(priv_name)) return kv.value;
            return null;
        }
        if (hir.expr_flags(target).contains(.PRIVATE_NAME)) return null;
        if (kv := _.named.fetchRemove(dot.name)) return kv.value;
        return null;
    }
}

pub fn finish_constructor_header(file: auto, cls_id: ClassId, name: StringId?, header: auto, class_mod: auto)! {
    const hir = file.hir;
    const node = hir.classAt(cls_id);
    if (file.shows_own_class_name(cls_id)) {
        header.name = file.intern_class_name(cls_id);
        header.flags.insert(.HAS_EXPLICIT_NAME);
    } else {
        header.name = name;
        header.flags.remove(.HAS_EXPLICIT_NAME);
    }
    const end: u32 = switch (file.bound.class_owner[cls_id]) {
        .Expr expression => hir.exprAt(expression).end,
        .Stmt statement => hir.stmtAt(statement).loc.end,
    };
    header.source_range = file.written_range(node.text_start, end);
    header.kind = if (class_mod.is_derived_class(hir, cls_id))
        .DerivedConstructor
    else
        .BaseConstructor;
    header.flags.remove(.HAS_THIS);
    header.flags.insert(.HAS_NEW_TARGET);
    header.this_type = DeclaredType.untyped();
    header.results.clearRetainingCapacity();
    header.results.append(DeclaredType.from_compiler(TypeTable.OBJECT))?;
}

pub fn lower_constructor(allocator: std.mem.Allocator, file: auto, function: FunctionId, source: FnId, mods: auto)! {
    const cls_id = get_constructor_class(file.bound, source);
    const plan = file.class_plan(cls_id);
    const is_derived = mods.class_mod.is_derived_class(file.hir, cls_id);
    let lowering = mods.lower.begin_function(file, function);
    lowering.count_function(source);
    if (is_derived) {
        lowering.lower_parameters(source);
        if (plan.injection_point.isStart() && has_injected_steps(&plan)) lowering.emit_throw_runtime_error(.UninitializedThis, null);
    } else {
        let maybe_fields = find_initial_fields(allocator, lowering.file.class_text(), &plan, source, mods)?;
        if (maybe_fields != null) {
            let fields = maybe_fields.?;
            defer fields.~init();
            const object = prepare_birth(&lowering, cls_id, source, fields.holds_itself);
            lowering.set_position(lowering.file.hir.fnAt(source).anchor);
            let first_members = list_values_evaluated_first(allocator, &lowering, &plan, fields.evaluated_first.items)?;
            defer first_members.deinit();
            let first_vals = lower_values_evaluated_first(allocator, &lowering, cls_id, first_members.items)?;
            lowering.lower_parameters(source);
            let stores = fields.stores;
            fields.stores = std.array_list.Managed(StoreAtBirth).init(allocator);
            begin_birth(allocator, &lowering, cls_id, &plan, move stores, move first_vals, object)?;
        } else {
            const this_val = emit_allocation(&lowering, cls_id, mods);
            lowering.set_position(lowering.file.hir.fnAt(source).anchor);
            emit_this_binding_steps(&lowering, cls_id, &plan, this_val);
            lowering.lower_parameters(source);
            emit_injected_steps(&lowering, cls_id, &plan, this_val);
        }
    }
    lowering.lower_function_body(source);
    const scope = lowering.file.bound.fns[source].scope;
    lowering.leave_scope(scope);
    lowering.finish();
}

pub fn lower_implicit_constructor(file: auto, function: FunctionId, cls_id: ClassId, mods: auto) {
    const plan = file.class_plan(cls_id);
    const is_derived = mods.class_mod.is_derived_class(file.hir, cls_id);
    let lowering = mods.lower.begin_function(file, function);
    lowering.count_made_constructor(cls_id);
    const this_val = if (is_derived)
        emit_implicit_super_call(&lowering, cls_id, mods)
    else
        emit_allocation(&lowering, cls_id, mods);
    emit_this_binding_steps(&lowering, cls_id, &plan, this_val);
    emit_injected_steps(&lowering, cls_id, &plan, this_val);
    lowering.builder.return_value(this_val);
    lowering.finish();
}

pub fn declare_constructor_of_class(file: auto, cls_id: ClassId, name: StringId?, is_under_computed_key: bool, mods: auto): FunctionId! {
    const plan = file.class_plan(cls_id);
    return declare_constructor(file, cls_id, &plan, name, is_under_computed_key, mods);
}

pub fn declare_constructor(file: auto, cls_id: ClassId, plan: auto, name: StringId?, is_under_computed_key: bool, mods: auto): FunctionId! {
    let name_flags = FunctionFlags.default();
    if (name != null && is_under_computed_key) name_flags.insert(.IS_NAMED_BY_COMPUTED_KEY);
    if (func_id := plan.constructor) return mods.function_mod.declare_source_function_with_name(file, func_id, name, name_flags);
    const key = FunctionKey{ ImplicitConstructor: file.own_class(cls_id) };
    const position = mods.layouts_mod.class_position(file.hir.classAt(cls_id));
    let header = mods.function_mod.create_header(file, key, .BaseConstructor, position);
    if (mods.class_mod.is_derived_class(file.hir, cls_id)) {
        header.flags.insert(.HAS_REST_PARAMETER);
        header.flags.insert(.TAKES_CALLEE);
        header.flags.remove(.HAS_HIDDEN_REST);
        header.parameters.append(DeclaredType.from_compiler(TypeTable.ARRAY))?;
    }
    finish_constructor_header(file, cls_id, name, &header, mods.class_mod)?;
    header.flags.merge(name_flags);
    return file.declare_function_with_header(key, header);
}

pub fn lower_super_call(allocator: std.mem.Allocator, lowering: auto, call: ExprId, mods: auto): ValueId! {
    const hir = lowering.file.hir;
    const site = switch (hir.exprAt(call).kind) {
        .Call s => s,
        else => unreachable,
    };
    const call_node = hir.callAt(site);
    const position = lowering.file.call_position(call_node);
    const constructor_opt = find_derived_constructor(lowering);
    if (constructor_opt == null) {
        * = lowering.lower_arguments(call_node.args);
        lowering.set_position(position);
        lowering.emit_throw_runtime_error(.UninitializedThis, null);
        return lowering.builder.undefined_val();
    }
    const constructor = constructor_opt.?;
    const cls_id = get_constructor_class(lowering.file.bound, constructor);
    const plan = lowering.file.class_plan(cls_id);
    const layout = lowering.file.own_class_layout(cls_id);
    const constructor_scope = lowering.file.bound.fns[constructor].scope;
    const new_target = lowering.get_new_target();
    const callee = lowering.get_slot(constructor_scope, .Callee);
    const parent = lowering.builder.get_super_base(.Object, callee);
    let constructed: ValueId = undefined;
    switch (lowering.lower_arguments(call_node.args)) {
        .Values values => {
            let mut_vals = values;
            lowering.convert_arguments(call, &mut_vals);
            lowering.set_position(position);
            lowering.quote_if_next_fails(call);
            constructed = lowering.builder.super_construct(layout, parent, new_target, mut_vals.items);
        }
        .List list => {
            lowering.convert_argument_list(call, list);
            lowering.set_position(position);
            lowering.quote_if_next_fails(call);
            constructed = lowering.builder.super_construct_list(layout, parent, new_target, list);
        }
    }
    const this_val = bind_constructed_object(lowering, cls_id, constructed, mods);
    if (plan.injection_point.isAfterSuperCall(call)) {
        let stores_opt = find_stores_after_super(allocator, lowering.file, cls_id, &plan, call, mods)?;
        if (stores_opt != null) {
            emit_fields_after_super(allocator, lowering, cls_id, &plan, move stores_opt.?, this_val, mods)?;
            return this_val;
        }
    }
    emit_this_binding_steps(lowering, cls_id, &plan, this_val);
    if (plan.injection_point.isAfterSuperCall(call) || plan.injection_point.isAfterEachSuperCall()) emit_injected_steps(lowering, cls_id, &plan, this_val);
    return this_val;
}

pub fn get_super_call_parts(lowering: auto, cls_id: ClassId, constructor_scope: ScopeId): SuperCallParts? {
    const plan = lowering.file.class_plan(cls_id);
    if (plan.this_binding_elements.len > 0) return null;
    const callee = lowering.get_slot(constructor_scope, .Callee);
    const is_initialized_at_binding = (plan.initializer_call == .AtThisBinding
        && plan.instance_elements.len > 0);
    let initializer: ValueId? = null;
    if (is_initialized_at_binding) {
        const init_fn = fields_mod.declare_initializer(lowering.file, cls_id, .Instance);
        initializer = lowering.emit_closure(init_fn, null);
    }
    return SuperCallParts{ callee: callee, initializer: initializer };
}

pub fn emit_constructor_result(lowering: auto, value: ValueId): ValueId {
    const is_derived = switch (lowering.builder.function().kind) {
        .BaseConstructor => false,
        .DerivedConstructor => true,
        else => return value,
    };
    if (lowering.builder.is_undefined(value)) return lowering.get_this();
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const split = lowering.split_on_type(value, TypeTable.OBJECT);
    lowering.builder.switch_to(split.taken);
    const taken_args: [1]ValueId = [split.taken_value];
    lowering.jump_with(join, taken_args[0..1]);
    lowering.builder.switch_to(split.not_taken);
    if (is_derived) emit_undefined_result_test(lowering, split.not_taken_value);
    const this_val = lowering.get_this();
    const this_args: [1]ValueId = [this_val];
    lowering.jump_with(join, this_args[0..1]);
    lowering.continue_in(join);
    return result;
}

fn emit_undefined_result_test(lowering: auto, value: ValueId) {
    const split = lowering.split_on_type(value, TypeTable.UNDEFINED);
    lowering.builder.switch_to(split.not_taken);
    const header = lowering.builder.function();
    const class_name: StringId? = if (header.flags.contains(.HAS_EXPLICIT_NAME))
        header.name
    else
        null;
    lowering.emit_throw_runtime_error(.DerivedConstructorResult, class_name);
    lowering.builder.switch_to(split.taken);
}

fn find_derived_constructor(lowering: auto): FnId? {
    const innermost = lowering.innermost_scope();
    const owner = lowering.file.scopes.lexical_owner(innermost);
    switch (lowering.file.bound.code_unit(owner)) {
        .Function function => {
            if (lowering.file.is_derived_constructor(function)) return function;
            return null;
        }
        else => return null,
    }
}

fn emit_allocation(lowering: auto, cls_id: ClassId, mods: auto): ValueId {
    const prototype = emit_construct_prototype(lowering, cls_id);
    const this_val = emit_object_of_class(lowering, cls_id, prototype, mods);
    lowering.bind_this(this_val);
    return this_val;
}

fn emit_construct_prototype(lowering: auto, cls_id: ClassId): ValueId {
    const layout = lowering.file.own_class_layout(cls_id);
    const new_target = lowering.builder.new_target().?;
    return lowering.builder.get_construct_prototype(new_target, layout);
}

fn emit_object_of_class(lowering: auto, cls_id: ClassId, prototype: ValueId, mods: auto): ValueId {
    const layout = lowering.file.own_class_layout(cls_id);
    let empty_fields: [0]u32 = undefined;
    let empty_vals: [0]ValueId = undefined;
    const this_val = lowering.builder.new_object(layout, empty_fields[0..0], prototype, empty_vals[0..0]);
    lowering.file.fragment.note_allocation(layout);
    return convert_constructed_object(lowering, cls_id, this_val, mods);
}

fn convert_constructed_object(lowering: auto, cls_id: ClassId, constructed: ValueId, mods: auto): ValueId {
    const own_cls = lowering.file.own_class(cls_id);
    const position = lowering.file.class_this_type(own_cls, null);
    return mods.convert.convert(lowering, constructed, position, null);
}

fn bind_constructed_object(lowering: auto, cls_id: ClassId, constructed: ValueId, mods: auto): ValueId {
    const this_val = convert_constructed_object(lowering, cls_id, constructed, mods);
    lowering.bind_this(this_val);
    return this_val;
}

fn prepare_birth(lowering: auto, cls_id: ClassId, constructor: FnId, holds_itself: bool): ObjectAtBirth {
    const scope = lowering.file.bound.fns[constructor].scope;
    const placement = lowering.file.scopes.placement(.{ .Slot = .{ .scope = scope, .slot = .This } });
    let non_local = false;
    if (p := placement) non_local = (p.storage != .Local);
    if (holds_itself || non_local) {
        const prototype = emit_construct_prototype(lowering, cls_id);
        let empty_fields: [0]u32 = undefined;
        let empty_vals: [0]ValueId = undefined;
        const layout = lowering.file.own_class_layout(cls_id);
        const obj = lowering.builder.new_object(layout, empty_fields[0..0], prototype, empty_vals[0..0]);
        lowering.file.fragment.note_allocation(layout);
        lowering.bind_this(obj);
        return ObjectAtBirth{ Allocated: obj };
    }
    const prototype = emit_construct_prototype(lowering, cls_id);
    return ObjectAtBirth{ Pending: PendingObject{ prototype: prototype, scope: scope } };
}

fn emit_implicit_super_call(lowering: auto, cls_id: ClassId, mods: auto): ValueId {
    const layout = lowering.file.own_class_layout(cls_id);
    const new_target = lowering.builder.new_target().?;
    const callee = lowering.builder.callee().?;
    const parent = lowering.builder.get_super_base(.Object, callee);
    const list = lowering.builder.parameter(0);
    const this_val = lowering.builder.super_construct_list(layout, parent, new_target, list);
    return bind_constructed_object(lowering, cls_id, this_val, mods);
}

fn begin_birth(
    allocator: std.mem.Allocator,
    lowering: auto,
    cls_id: ClassId,
    plan: auto,
    move stores: std.array_list.Managed(StoreAtBirth),
    move evaluated_first: std.array_list.Managed(MemberValue),
    object: ObjectAtBirth,
)! {
    let param_props = std.array_list.Managed(ParamPropValue).init(allocator);
    errdefer param_props.deinit();
    for (param of plan.parameter_properties) {
        param_props.append(get_parameter_property(lowering, param))?;
    }
    let birth = Birth{
        class_id: cls_id,
        object: object,
        parameter_properties: param_props,
        stores: move stores,
        values: std.array_list.Managed(ValueId).init(allocator),
        evaluated_first: move evaluated_first,
    };
    if (birth.stores.items.len == 0) {
        emit_fields_born_with_stores(allocator, lowering, &birth)?;
        birth.~init();
    } else {
        lowering.birth = move birth;
    }
}

/// A counted build lowers every initializer, also where the constructor stores over its value.
fn list_values_evaluated_first(allocator: std.mem.Allocator, lowering: auto, plan: auto, evaluated_first: []const MemberId): std.array_list.Managed(MemberId)! {
    let out = std.array_list.Managed(MemberId).init(allocator);
    errdefer out.deinit();
    if (!lowering.file.counts_executions()) {
        out.appendSlice(evaluated_first)?;
        return out;
    }
    for (element of plan.instance_elements) {
        switch (element) {
            .Field f => { if (f.value == .Initializer) out.append(f.member)?; }
            else => {}
        }
    }
    return out;
}

fn lower_values_evaluated_first(
    allocator: std.mem.Allocator,
    lowering: auto,
    cls_id: ClassId,
    members: []const MemberId,
): std.array_list.Managed(MemberValue)! {
    let out = std.array_list.Managed(MemberValue).init(allocator);
    errdefer out.deinit();
    const constructor_position = lowering.position();
    lowering.builder.hold_position(true);
    for (member of members) {
        const val = lowering.lower_value_of_defined_field(cls_id, member);
        out.append(MemberValue{ member: member, value: val })?;
    }
    lowering.builder.hold_position(false);
    lowering.set_position(constructor_position);
    return out;
}

pub fn lower_store_at_birth(allocator: std.mem.Allocator, lowering: auto, statement: StmtId, mods: auto): bool! {
    if (lowering.statements_lowered_at_super_call.contains(statement)) return true;
    if (lowering.birth == null) return false;
    const birth_ref = &lowering.birth.?;
    const next_idx = birth_ref.values.items.len;
    if (next_idx >= birth_ref.stores.items.len) return false;
    const store = birth_ref.stores.items[next_idx];
    if (store.statement != statement) return false;
    const cls_id = birth_ref.class_id;
    const object = birth_ref.object;
    lowering.count_statement(statement);
    const val = lower_value_of_store(lowering, cls_id, &store, object, mods);
    lowering.birth.?.values.append(val)?;
    if (lowering.birth.?.values.items.len == lowering.birth.?.stores.items.len) {
        let finished_birth = lowering.birth.?;
        lowering.birth = null;
        defer finished_birth.~init();
        emit_fields_born_with_stores(allocator, lowering, &finished_birth)?;
    }
    return true;
}

fn lower_value_of_store(lowering: auto, cls_id: ClassId, store: *const StoreAtBirth, object: ObjectAtBirth, mods: auto): ValueId {
    const hir = lowering.file.hir;
    const skipped = hir.skip_type_assertions(store.value);
    let val: ValueId = undefined;
    if (hir.exprAt(skipped).kind == .This) {
        switch (object) {
            .Allocated this_val => val = this_val,
            .Pending => val = lowering.lower_expression(store.value),
        }
    } else {
        val = lowering.lower_expression(store.value);
    }
    switch (hir.runtime_member_key(store.member)) {
        .Private => {
            const position = fields_mod.member_field_position(
                lowering.file,
                cls_id,
                store.member,
                mods.class_mod,
                mods.layouts_mod,
            );
            return mods.convert.convert(lowering, val, position, store.value);
        }
        else => return lowering.convert_to_member(store.target, val, store.value),
    }
}

fn emit_fields_after_super(
    allocator: std.mem.Allocator,
    lowering: auto,
    cls_id: ClassId,
    plan: auto,
    move stores: std.array_list.Managed(StoreAtBirth),
    this_val: ValueId,
    mods: auto,
)! {
    const caller_position = lowering.position();
    const layout = lowering.file.own_class_layout(cls_id);
    const instance = lowering.file.fragment.types.intern_layout(layout);
    const test_val = lowering.builder.is_unlocked_instance(this_val, instance);
    const unlocked = lowering.create_block();
    const other = lowering.create_block();
    const join = lowering.create_block();
    lowering.builder.branch(test_val, unlocked, other);
    lowering.builder.seal(unlocked);
    lowering.builder.seal(other);
    lowering.builder.switch_to(unlocked);
    let empty_eval: [0]MemberId = undefined;
    let first = list_values_evaluated_first(allocator, lowering, plan, empty_eval[0..0])?;
    defer first.deinit();
    let evaluated_first = lower_values_evaluated_first(allocator, lowering, cls_id, first.items)?;
    let param_props = std.array_list.Managed(ParamPropValue).init(allocator);
    for (param of plan.parameter_properties) {
        param_props.append(get_parameter_property(lowering, param))?;
    }
    let values = std.array_list.Managed(ValueId).init(allocator);
    for (store of stores.items) {
        lowering.count_statement(store.statement);
        values.append(lower_value_of_store(
            lowering,
            cls_id,
            &store,
            ObjectAtBirth{ Allocated: this_val },
            mods,
        ))?;
    }
    lowering.set_position(caller_position);
    let birth = Birth{
        class_id: cls_id,
        object: ObjectAtBirth{ Allocated: this_val },
        parameter_properties: param_props,
        stores: move stores,
        values: values,
        evaluated_first: evaluated_first,
    };
    defer birth.~init();
    emit_fields_born_with_stores(allocator, lowering, &birth)?;
    lowering.jump(join);
    lowering.builder.switch_to(other);
    for (element of plan.instance_elements) {
        lowering.emit_class_element(cls_id, element, this_val);
    }
    for (param of plan.parameter_properties) {
        emit_parameter_property(lowering, param, this_val);
    }
    for (store of birth.stores.items) {
        lowering.lower_statement(store.statement);
    }
    lowering.jump(join);
    lowering.continue_in(join);
    lowering.set_position(caller_position);
    lowering.statements_lowered_at_super_call.clearRetainingCapacity();
    for (store of birth.stores.items) {
        lowering.statements_lowered_at_super_call.put(store.statement, undefined)?;
    }
}

fn emit_fields_born_with_stores(allocator: std.mem.Allocator, lowering: auto, birth: *const Birth)! {
    const cls_id = birth.class_id;
    const plan = lowering.file.class_plan(cls_id);
    const caller_position = lowering.position();
    let values = std.AutoHashMap(MemberId, ValueId).init(allocator);
    defer values.deinit();
    for (entry of birth.evaluated_first.items) {
        values.put(entry.member, entry.value)?;
    }
    let s_idx: usize = 0;
    while (s_idx < birth.stores.items.len && s_idx < birth.values.items.len) : (s_idx += 1) {
        values.put(birth.stores.items[s_idx].member, birth.values.items[s_idx])?;
    }
    let this_val: ValueId = undefined;
    switch (birth.object) {
        .Allocated allocated => this_val = allocated,
        .Pending pending => {
            lower_literal_fields(lowering, cls_id, &plan, &values)?;
            let empty_fields: [0]u32 = undefined;
            let empty_vals: [0]ValueId = undefined;
            const layout = lowering.file.own_class_layout(cls_id);
            const obj = lowering.builder.new_object(layout, empty_fields[0..0], pending.prototype, empty_vals[0..0]);
            lowering.file.fragment.note_allocation(layout);
            lowering.set_slot(pending.scope, .This, obj);
            this_val = obj;
        }
    }
    let param_idx: usize = 0;
    for (element of plan.instance_elements) {
        switch (element) {
            .ParameterPropertyField => {
                if (param_idx < birth.parameter_properties.items.len) {
                    const pp = birth.parameter_properties.items[param_idx];
                    param_idx += 1;
                    lowering.emit_define(this_val, pp.name, pp.value);
                }
                continue;
            }
            .Field f => {
                if (val := values.get(f.member)) {
                    lowering.emit_field_born_with(cls_id, f.member, val, this_val);
                } else {
                    lowering.emit_class_element(cls_id, element, this_val);
                }
            }
            else => lowering.emit_class_element(cls_id, element, this_val),
        }
    }
    lowering.set_position(caller_position);
}

fn lower_literal_fields(lowering: auto, cls_id: ClassId, plan: auto, values: *std.AutoHashMap(MemberId, ValueId))! {
    const hir = lowering.file.hir;
    for (element of plan.instance_elements) {
        switch (element) {
            .Field f => {
                if (f.value != .Initializer) continue;
                if (!values.contains(f.member) && names_nothing(hir, hir.memberAt(f.member).init)) {
                    const val = lowering.lower_value_of_defined_field(cls_id, f.member);
                    values.put(f.member, val)?;
                }
            }
            else => {}
        }
    }
}

fn get_parameter_property(lowering: auto, parameter: ParamId): ParamPropValue {
    const hir = lowering.file.hir;
    const param_node = hir.paramAt(parameter);
    const pattern = param_node.pat;
    const name = switch (hir.patAt(pattern).kind) {
        .Ident n => n,
        else => unreachable,
    };
    lowering.set_position(param_node.pos);
    const symbol = lowering.file.bound.declared_symbol(.{ .Param = pattern });
    const val = lowering.get_binding(.{ .Symbol = symbol }, name);
    return ParamPropValue{
        name: FieldPropertyName{ Constant: lowering.file.name_key(name) },
        value: val,
    };
}

fn emit_this_binding_steps(lowering: auto, cls_id: ClassId, plan: auto, this_val: ValueId) {
    for (element of plan.this_binding_elements) {
        lowering.emit_class_element(cls_id, element, this_val);
    }
    if (plan.initializer_call == .AtThisBinding) emit_instance_initializer_call(lowering, cls_id, plan, this_val);
}

fn emit_injected_steps(lowering: auto, cls_id: ClassId, plan: auto, this_val: ValueId) {
    if (plan.field_semantics == .Define) {
        for (element of plan.injected_elements) {
            lowering.emit_class_element(cls_id, element, this_val);
        }
    }
    const caller_position = lowering.position();
    for (param of plan.parameter_properties) {
        emit_parameter_property(lowering, param, this_val);
    }
    lowering.set_position(caller_position);
    if (plan.initializer_call == .AtInjectionPoint) emit_instance_initializer_call(lowering, cls_id, plan, this_val);
    if (plan.field_semantics == .Assign) {
        for (element of plan.injected_elements) {
            lowering.emit_class_element(cls_id, element, this_val);
        }
    }
}

fn emit_parameter_property(lowering: auto, parameter: ParamId, this_val: ValueId) {
    const hir = lowering.file.hir;
    const param_node = hir.paramAt(parameter);
    const pattern = param_node.pat;
    switch (hir.patAt(pattern).kind) {
        .Ident name => {
            lowering.set_position(param_node.pos);
            const symbol = lowering.file.bound.declared_symbol(.{ .Param = pattern });
            const val = lowering.get_binding(.{ .Symbol = symbol }, name);
            const key = lowering.file.name_key(name);
            lowering.emit_set(this_val, FieldPropertyName{ Constant: key }, val);
        }
        else => {}
    }
}

fn emit_instance_initializer_call(lowering: auto, cls_id: ClassId, plan: auto, this_val: ValueId) {
    if (plan.instance_elements.len == 0) return;
    const initializer = fields_mod.declare_initializer(lowering.file, cls_id, .Instance);
    lowering.emit_call_on(initializer, this_val);
}

fn names_nothing(hir: auto, expression: ExprId): bool {
    let stack_buf: [64]ExprId = undefined;
    let stack_len: usize = 1;
    stack_buf[0] = expression;
    while (stack_len > 0) {
        stack_len -= 1;
        const next = hir.skip_type_assertions(stack_buf[stack_len]);
        switch (hir.exprAt(next).kind) {
            .Missing, .Null, .True, .False, .Number, .String, .BigInt, .Regex => {}
            .Unary u => { if (u.op != .Minus || hir.exprAt(u.operand).kind != .Number) return false; }
            .Template tmpl => { if (tmpl.exprs.len != 0) return false; }
            .Array elements => {
                for (elem of hir.ids(elements)) {
                    if (stack_len >= stack_buf.len) return false;
                    stack_buf[stack_len] = elem;
                    stack_len += 1;
                }
            }
            .Object properties => {
                let idx: u32 = 0;
                while (idx < properties.len) : (idx += 1) {
                    const prop = hir.propAt(properties.at(idx));
                    const is_named = switch (prop.key) {
                        .Name => true,
                        else => false,
                    };
                    if (prop.kind != .Init || !is_named) return false;
                    if (stack_len >= stack_buf.len) return false;
                    stack_buf[stack_len] = prop.value;
                    stack_len += 1;
                }
            }
            else => return false,
        }
    }
    return true;
}

fn find_unfilled_fields(allocator: std.mem.Allocator, text: auto, plan: auto): (UnfilledFields?)! {
    const hir = text.hir;
    const lays_fields_alone = (plan.transform == .None
        && plan.field_semantics == .Define
        && plan.initializer_call == .AtThisBinding
        && plan.this_binding_elements.len == 0
        && plan.injected_elements.len == 0);
    if (!lays_fields_alone) return null;
    let names = std.AutoHashMap(NameKey, void).init(allocator);
    defer names.deinit();
    let fields = UnfilledFields.init(allocator);
    errdefer fields.~init();
    let has_empty = false;
    let parameter_properties: usize = 0;
    for (element of plan.instance_elements) {
        let key = NameKey{ is_private: false, atom: 0 };
        switch (element) {
            .Brand => continue,
            .ParameterPropertyField parameter => {
                const name = switch (hir.patAt(hir.paramAt(parameter).pat).kind) {
                    .Ident n => n,
                    else => {
                        fields.~init();
                        return null;
                    }
                };
                parameter_properties += 1;
                key = NameKey{ is_private: false, atom: name };
            }
            .Field f => {
                switch (hir.runtime_member_key(f.member)) {
                    .Name n => key = NameKey{ is_private: false, atom: n },
                    .Private n => key = NameKey{ is_private: true, atom: n },
                    else => {
                        fields.~init();
                        return null;
                    }
                }
                switch (f.value) {
                    .Undefined => {}
                    .Initializer => {
                        if (!is_allocated_with_field(text, f.member)) {
                            if (!text.value_of_field_names_object(f.member)) {
                                fields.evaluated_first.append(f.member)?;
                            } else {
                                fields.~init();
                                return null;
                            }
                        }
                    }
                    .Decorated => {
                        fields.~init();
                        return null;
                    }
                }
                has_empty = true;
                if (!key.is_private) {
                    fields.named.put(key.atom, f.member)?;
                } else if (priv_id := text.bound.private_name_of_member(f.member)) {
                    fields.private_members.put(priv_id, f.member)?;
                }
            }
            else => {
                fields.~init();
                return null;
            }
        }
        if (names.contains(key)) {
            fields.~init();
            return null;
        }
        names.put(key, undefined)?;
    }
    if (parameter_properties != plan.parameter_properties.len) {
        fields.~init();
        return null;
    }
    if (!has_empty && parameter_properties == 0) {
        fields.~init();
        return null;
    }
    return fields;
}

fn find_assignment(hir: auto, statement: StmtId): AssignmentTarget? {
    const expr = switch (hir.stmtAt(statement).kind) {
        .Expr e => e,
        else => return null,
    };
    switch (hir.exprAt(expr).kind) {
        .Assign a => {
            if (a.op == null) {
                return AssignmentTarget{ target: a.target, value: a.value };
            }
            return null;
        }
        else => return null,
    }
}

fn is_parameter_or_literal(hir: auto, bound: auto, parameters: []const SymbolId, value: ExprId): bool {
    switch (hir.exprAt(value).kind) {
        .Ident => {
            switch (bound.binding(value)) {
                .Symbol symbol => {
                    for (p of parameters) {
                        if (p == symbol) return true;
                    }
                    return false;
                }
                else => return false,
            }
        }
        .Array, .Object, .Regex => return false,
        else => return names_nothing(hir, value),
    }
}

fn find_stores_after_super(
    allocator: std.mem.Allocator,
    file: auto,
    cls_id: ClassId,
    plan: auto,
    call: ExprId,
    mods: auto,
): (std.array_list.Managed(StoreAtBirth)?)! {
    const hir = file.hir;
    const bound = file.bound;
    const constructor = plan.constructor ?? return null;
    const statements = switch (hir.fnAt(constructor).body) {
        .Block stmts => stmts,
        else => return null,
    };
    const derived = file.own_class(cls_id);
    if (mods.positions.has_int32_promise(file)) return null;
    if (file.find_base_class(derived) == null) return null;
    for (element of plan.instance_elements) {
        switch (element) {
            .Field f => {
                switch (f.value) {
                    .Undefined => {}
                    .Initializer => { if (!names_nothing(hir, hir.memberAt(f.member).init)) return null; }
                    .Decorated => return null,
                }
            }
            else => {}
        }
    }
    let maybe_fields = find_unfilled_fields(allocator, file.class_text(), plan)?;
    if (maybe_fields == null) return null;
    let fields = maybe_fields.?;
    defer fields.~init();
    const parameters = mods.parameters.parameter_symbols(hir, bound, constructor);
    let stores = std.array_list.Managed(StoreAtBirth).init(allocator);
    errdefer stores.deinit();
    let seen_super = false;
    for (statement of hir.ids(statements)) {
        if (!seen_super) {
            switch (hir.stmtAt(statement).kind) {
                .Expr made => { if (made == call) seen_super = true; }
                else => {}
            }
            continue;
        }
        if (file.decisions().is_dead_stmt(statement)) continue;
        const assign = find_assignment(hir, statement) ?? break;
        if (hir.skip_type_assertions(assign.value) != assign.value
            || bound.private_name_of_reference(assign.target) != null
            || !is_parameter_or_literal(hir, bound, parameters, assign.value))
        {
            break;
        }
        const member = fields.take(hir, bound, assign.target) ?? break;
        stores.append(StoreAtBirth{ statement: statement, member: member, target: assign.target, value: assign.value })?;
    }
    if (stores.items.len == 0 && plan.parameter_properties.len == 0) {
        stores.deinit();
        return null;
    }
    return stores;
}

pub fn find_initial_fields(allocator: std.mem.Allocator, text: auto, plan: auto, constructor: FnId, mods: auto): (AllocatedFields?)! {
    const hir = text.hir;
    const bound = text.bound;
    const statements = switch (hir.fnAt(constructor).body) {
        .Block stmts => stmts,
        else => return null,
    };
    let maybe_fields = find_unfilled_fields(allocator, text, plan)?;
    if (maybe_fields == null) return null;
    let fields = maybe_fields.?;
    defer fields.~init();
    let stores = std.array_list.Managed(StoreAtBirth).init(allocator);
    errdefer stores.deinit();
    const stmt_ids = hir.ids(statements);
    const owner = bound.fns[constructor].owner;
    let end_of_head: u32 = 0;
    if (stmt_ids.len > 0) {
        end_of_head = hir.stmtAt(stmt_ids[0]).loc.pos;
    } else {
        switch (owner) {
            .Member member => end_of_head = hir.memberAt(member).loc.end,
            else => {
                stores.deinit();
                return null;
            }
        }
    }
    const head = text.count_this_super_and_return(hir.fnAt(constructor).anchor, end_of_head);
    if (head != 0) {
        stores.deinit();
        return null;
    }
    const parameters = mods.parameters.parameter_symbols(hir, bound, constructor);
    let is_plain_row = bound.has_simple_parameter_list(hir, constructor);
    let holds_itself = false;
    for (statement of stmt_ids) {
        if (text.decisions.is_dead_stmt(statement)) continue;
        const place = hir.stmtAt(statement).loc;
        const named = text.count_this_super_and_return(place.pos, place.end);
        if (named == 0 && mods.dispose.find_resource_declarations(hir, statement) == null) {
            if (holds_itself) break;
            is_plain_row = false;
            continue;
        }
        const assign = find_assignment(hir, statement) ?? break;
        const written = hir.skip_type_assertions(assign.value);
        const is_plain_value = is_parameter_or_literal(hir, bound, parameters, written);
        const stores_itself = (named == 2 && hir.exprAt(written).kind == .This);
        const is_taken = if (stores_itself)
            is_plain_row
        else
            (named == 1 && (is_plain_value || !holds_itself));
        if (!is_taken) break;
        const member = fields.take(hir, bound, assign.target) ?? break;
        if (stores_itself) holds_itself = true;
        if (!stores_itself && !is_plain_value) is_plain_row = false;
        stores.append(StoreAtBirth{ statement: statement, member: member, target: assign.target, value: assign.value })?;
    }
    if (stores.items.len == 0 && plan.parameter_properties.len == 0) {
        stores.deinit();
        return null;
    }
    let eval_first = fields.evaluated_first;
    fields.evaluated_first = std.array_list.Managed(MemberId).init(allocator);
    return AllocatedFields{ stores: move stores, evaluated_first: move eval_first, holds_itself: holds_itself };
}

fn is_allocated_with_field(text: auto, member: MemberId): bool {
    const hir = text.hir;
    const initializer = hir.memberAt(member).init;
    if (names_nothing(hir, initializer)) return true;
    const written = hir.skip_type_assertions(initializer);
    return hir.exprAt(written).kind == .Fn && !text.value_of_field_has_direct_eval(member);
}

fn get_constructor_class(bound: auto, constructor: FnId): ClassId {
    return bound.function_class(constructor).?;
}

fn has_injected_steps(plan: auto): bool {
    return plan.parameter_properties.len > 0
        || plan.injected_elements.len > 0
        || (plan.initializer_call == .AtInjectionPoint && plan.instance_elements.len > 0);
}
