// Source: bun-v1.5.0 src/aot/lower/private_names.rs | Eco: decouple

pub import access_mod from "./private_names/access.cp";
pub import resolve_mod from "./private_names/resolve.cp";

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_ssa from "../ir/ssa.cp";
import ir_types from "../ir/types.cp";
import kh_pstate from "../known_helpers/private_state.cp";
import layouts_mod from "./layouts.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const BlockId = ir_ids.BlockId;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const PrivateStatePart = ir_keys.PrivateStatePart;
pub const Edge = ir_ssa.Edge;
pub const TypeTable = ir_types.TypeTable;
pub const PrivateStateKind = kh_pstate.PrivateStateKind;

pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const PrivateNameId = u32;
pub const SymbolId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct InstanceHolder {
    layout: LayoutId,
    field: u32,
}

pub union(enum) PrivateHolder {
    Instance: InstanceHolder,
    ClassObject,
}

pub struct PrivateMembers {
    field: MemberId? = null,
    method: MemberId? = null,
    getter: MemberId? = null,
    setter: MemberId? = null,
}

pub struct PrivateBinding {
    cls: ClassId,
    members: PrivateMembers,
    holder: PrivateHolder,
    is_decorated: bool,
}

pub struct StoredValue {
    cls: ClassId,
    member: MemberId,
    holder: PrivateHolder,
    written: PrivateNameId?,
}

pub struct StateField {
    kind: PrivateStateKind,
    layout: LayoutId,
    field: u32,
}

pub struct PrivateStateAccess {
    state: SymbolId,
    collection: ValueId,
    object: ValueId,
}

pub fn emit_private_get(lowering: auto, object: ValueId, access: ExprId): ValueId {
    lowering.report_at_member(access);
    if (name := lowering.file.bound.private_name_of_reference(access)) {
        return lowering.emit_name_get(object, name);
    }
    return lowering.emit_error(RuntimeErrorKind.UnresolvableReference);
}

pub fn emit_private_set(
    lowering: auto,
    object: ValueId,
    access: ExprId,
    value: ValueId,
    source: ExprId?,
) {
    lowering.report_at_member(access);
    if (name := lowering.file.bound.private_name_of_reference(access)) {
        lowering.emit_name_set(object, name, value, source);
    } else {
        * = lowering.emit_error(RuntimeErrorKind.UnresolvableReference);
    }
}

fn continue_if_type(
    lowering: auto,
    value: ValueId,
    tested: TypeId,
    otherwise: BlockId,
): ValueId {
    const split = lowering.split_on_type(value, tested);
    lowering.builder.switch_to(split.not_taken);
    lowering.jump(otherwise);
    lowering.builder.switch_to(split.taken);
    return split.taken_value;
}

fn continue_if_recorded(
    lowering: auto,
    access: PrivateStateAccess,
    otherwise: BlockId,
) {
    const collection = continue_if_type(lowering, access.collection, TypeTable.OBJECT, otherwise);
    const recorded = lowering.get_private_state_slot(access.state, PrivateStatePart.Collection);
    const is_recorded = lowering.builder.strict_eq(collection, recorded);
    lowering.emit_guard(is_recorded, otherwise);
}

pub fn emit_entry_of_collection(
    lowering: auto,
    access: PrivateStateAccess,
    value: ValueId?,
) {
    const method_id = if (value != null) BuiltinId.WeakMapPrototypeSet else BuiltinId.WeakSetPrototypeAdd;
    const method = lowering.emit_locked_builtin(method_id);
    if (val := value) {
        const args: [2]ValueId = [access.object, val];
        * = lowering.emit_call(method, access.collection, args[0..]);
    } else {
        const args: [1]ValueId = [access.object];
        * = lowering.emit_call(method, access.collection, args[0..]);
    }
}

pub fn record_state_creation(
    lowering: auto,
    creation: ExprId,
    ctor: ValueId,
    collection: ValueId,
) {
    const states_opt = find_states(lowering.file);
    if (states_opt == null) {
        return;
    }
    const created_opt = states_opt.?.created_by(creation);
    if (created_opt == null) {
        return;
    }
    const created = created_opt.?;
    const state_opt = resolve_state(lowering.file, created.symbol);
    if (state_opt == null) {
        return;
    }
    const state = state_opt.?;
    const done = lowering.create_block();
    const builtin_id = switch (state.kind) {
        .Field => BuiltinId.WeakMap,
        .Brand => BuiltinId.WeakSet,
    };
    const builtin = lowering.emit_builtin_itself(builtin_id);
    const is_builtin = lowering.builder.strict_eq(ctor, builtin);
    lowering.emit_guard(is_builtin, done);
    const part = PrivateStatePart.Collection;
    const recorded = lowering.get_private_state_slot(created.symbol, part);
    * = continue_if_type(lowering, recorded, TypeTable.UNDEFINED, done);
    const token = lowering.builder.new_class_token(state.layout);
    lowering.set_private_state_slot(created.symbol, PrivateStatePart.Token, token);
    lowering.set_private_state_slot(created.symbol, part, collection);
    lowering.jump(done);
    lowering.continue_in(done);
}

pub fn emit_state_test(lowering: auto, access: PrivateStateAccess): ValueId {
    const state_opt = resolve_state(lowering.file, access.state);
    if (state_opt == null) {
        return lowering.builder.boolean(false);
    }
    const state = state_opt.?;
    const has_builtin = switch (state.kind) {
        .Field => BuiltinId.WeakMapPrototypeHas,
        .Brand => BuiltinId.WeakSetPrototypeHas,
    };
    lowering.file.inputs.fixed_builtins.note(has_builtin);
    const result = lowering.builder.create_variable(null);
    const done = lowering.create_block();
    const is_missing = lowering.builder.boolean(false);
    lowering.builder.write_variable(result, is_missing);
    continue_if_recorded(lowering, access, done);
    const object = continue_if_type(lowering, access.object, TypeTable.OBJECT, done);
    const token = lowering.get_private_state_slot(access.state, PrivateStatePart.Token);
    const has_entry = lowering.builder.private_has(object, token, state.layout, state.field);
    lowering.builder.write_variable(result, has_entry);
    lowering.jump(done);
    lowering.continue_in(done);
    return lowering.builder.read_variable(result);
}

pub fn emit_state_get(lowering: auto, access: PrivateStateAccess): ValueId {
    const state_opt = resolve_state(lowering.file, access.state);
    if (state_opt == null) {
        return lowering.builder.@"undefined"();
    }
    const state = state_opt.?;
    lowering.file.inputs.fixed_builtins.note(BuiltinId.WeakMapPrototypeGet);
    const token = lowering.get_private_state_slot(access.state, PrivateStatePart.Token);
    return lowering.builder.private_get(access.object, token, state.layout, state.field);
}

pub fn emit_state_set(lowering: auto, access: PrivateStateAccess, value: ValueId) {
    const state_opt = resolve_state(lowering.file, access.state);
    if (state_opt == null) {
        return;
    }
    const state = state_opt.?;
    lowering.file.inputs.fixed_builtins.note(BuiltinId.WeakMapPrototypeSet);
    const token = lowering.get_private_state_slot(access.state, PrivateStatePart.Token);
    lowering.builder.private_set(access.object, token, state.layout, state.field, value);
}

/// Adds state to an object that has none, or lets the helper throw on the slow path.
pub fn emit_state_addition(
    lowering: auto,
    access: PrivateStateAccess,
    value: ValueId?,
    slow_path: BlockId,
) {
    const state_opt = resolve_state(lowering.file, access.state);
    if (state_opt == null) {
        const never = lowering.builder.boolean(false);
        lowering.emit_guard(never, slow_path);
        return;
    }
    const state = state_opt.?;
    const fixed = lowering.file.inputs.fixed_builtins;
    switch (state.kind) {
        .Field => {
            fixed.note(BuiltinId.WeakMapPrototypeHas);
            fixed.note(BuiltinId.WeakMapPrototypeSet);
        }
        .Brand => {
            fixed.note(BuiltinId.WeakSetPrototypeHas);
            fixed.note(BuiltinId.WeakSetPrototypeAdd);
        }
    }
    continue_if_recorded(lowering, access, slow_path);
    const object = continue_if_type(lowering, access.object, TypeTable.OBJECT, slow_path);
    const token = lowering.get_private_state_slot(access.state, PrivateStatePart.Token);
    const has_entry = lowering.builder.private_has(object, token, state.layout, state.field);
    const repeated = lowering.create_block();
    const insert = lowering.create_block();
    lowering.builder.branch(has_entry, Edge.to(repeated), Edge.to(insert));

    // The helper finds the entry in the collection and throws.
    lowering.continue_in(repeated);
    emit_entry_of_collection(lowering, access, value);
    lowering.jump(slow_path);

    lowering.continue_in(insert);
    const stored = value ?? lowering.builder.boolean(true);
    lowering.builder.private_define(object, token, state.layout, state.field, stored);
}

pub fn emit_state_definition(
    lowering: auto,
    access: PrivateStateAccess,
    value: ValueId?,
) {
    const state_opt = resolve_state(lowering.file, access.state);
    if (state_opt == null) {
        emit_entry_of_collection(lowering, access, value);
        return;
    }
    const state = state_opt.?;
    const in_collection = lowering.create_block();
    const done = lowering.create_block();
    continue_if_recorded(lowering, access, in_collection);
    const token = lowering.get_private_state_slot(access.state, PrivateStatePart.Token);
    const stored = value ?? lowering.builder.boolean(true);
    lowering.builder.private_define(access.object, token, state.layout, state.field, stored);
    lowering.jump(done);

    lowering.continue_in(in_collection);
    emit_entry_of_collection(lowering, access, value);
    lowering.jump(done);

    lowering.continue_in(done);
}

fn find_states(file: auto): @TypeOf(file.inputs.known_helpers.private_states(file.queries.files(), file.inputs.modules, file.file)) {
    const inputs = file.inputs;
    const files = file.queries.files();
    return inputs.known_helpers.private_states(files, inputs.modules, file.file);
}

pub fn resolve_state(file: auto, state: SymbolId): StateField? {
    const states_opt = find_states(file);
    if (states_opt == null) {
        return null;
    }
    const found_opt = states_opt.?.state(state);
    if (found_opt == null) {
        return null;
    }
    const found = found_opt.?;
    let layout: LayoutId = undefined;
    switch (found.owner) {
        .Class cls => layout = file.own_class_layout(cls),
        .Function func => {
            const fn_layout = file.constructor_function_layout(FunctionRef{
                file: file.file,
                function: func,
            });
            if (fn_layout == null) {
                return null;
            }
            layout = fn_layout.?;
        }
    }
    const key = layouts_mod.private_state_key(file, layout, file.file, state);
    const field_opt = layouts_mod.find_field(file, layout, key);
    if (field_opt == null) {
        return null;
    }
    return StateField{
        kind: found.kind,
        layout: layout,
        field: field_opt.?,
    };
}
