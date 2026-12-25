// Source: bun-v1.5.0 src/aot/lower/scope/variables.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_types from "../../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const Variable = ir_gen.Variable;
pub const VariableFlags = ir_gen.VariableFlags;
pub const VariableInitialization = ir_gen.VariableInitialization;
pub const VariableId = ir_ids.VariableId;
pub const FunctionId = ir_ids.FunctionId;
pub const ClassSlot = ir_keys.ClassSlot;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;
pub const Type = ir_types.Type;
pub const TypeTable = ir_types.TypeTable;
pub const SymbolId = u32;
pub const Atom = u32;
pub const BindingRef = u64;

pub fn ensure_variable(file: auto, key: VariableKey): VariableId {
    const id = file.fragment.declare_variable(key);
    const home_opt = key.home_file();
    if (home_opt == null || home_opt.? != file.file || file.fragment.is_variable_defined(id)) {
        return id;
    }
    let variable = build_variable(file, key);
    variable.place = place_in_source_of(file, key);
    const is_defined_reentrantly = file.fragment.is_variable_defined(id);
    if (!is_defined_reentrantly) {
        file.fragment.define_variable(id, variable);
    }
    return id;
}

fn build_variable(file: auto, key: VariableKey): Variable {
    return switch (key) {
        .Symbol symbol => {
            if (file.bound.is_import_binding(symbol.id)) {
                let v = create_untyped_variable(file, file.bound.symbol(symbol.id).name);
                v.flags = VariableFlags.IS_IMMUTABLE;
                return v;
            }
            return create_symbol_variable(file, symbol.id);
        }
        .ClassSlot info => create_class_slot_variable(file, info.class_ref, info.slot),
        .ModulePath info => create_untyped_variable(file, info.variable.name()),
        .PrivateState info => file.create_private_state_variable(info.part),
        .AddedStatic property => {
            const cls_ref = file.class_with_added_static(property.id);
            let v = create_untyped_variable(file, file.bound.symbol(property.id).name);
            v.initialization = VariableInitialization.Uninitialized;
            v.owner = file.class_layout(cls_ref);
            return v;
        }
        .ModuleExports => create_untyped_variable(file, file.known_exports_atom()),
        .MockOf => {
            let declared = DeclaredType.untyped();
            declared.ty = file.fragment.types.union_types(declared.ty, TypeTable.ABSENT);
            let flags = VariableFlags.IS_REPLACEABLE | VariableFlags.HOLDS_MOCK;
            if (file.inputs.modules.originals_beside_mocks_may_run()) {
                flags |= VariableFlags.ORIGINAL_MAY_RUN;
            }
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.declared = declared;
            v.initialization = VariableInitialization.Uninitialized;
            v.flags = flags;
            return v;
        }
        .InstantiationState => {
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.flags = if (file.inputs.modules.has_instances(file.file))
                (VariableFlags.IS_REPLACEABLE | VariableFlags.GUARDS_INSTANCE)
            else
                VariableFlags.default();
            return v;
        }
        .EvaluationMark => {
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.flags = VariableFlags.MARKS_EVALUATION;
            return v;
        }
        .EnvironmentMadeAhead => {
            const scope = file.file_scope();
            const layout = file.environment_layout(scope);
            const ty = file.fragment.types.intern(Type.environment(layout));
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.declared = DeclaredType.from_compiler(ty);
            v.initialization = VariableInitialization.Uninitialized;
            return v;
        }
        .InstanceOf => {
            const layout = file.instance_layout();
            const ty = file.fragment.types.intern(Type.environment(layout));
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.declared = DeclaredType.from_compiler(ty);
            v.initialization = VariableInitialization.Uninitialized;
            v.flags = VariableFlags.HOLDS_INSTANCE;
            return v;
        }
        .InstanceAllocator file_id => {
            const allocation = file.reference_function(FunctionKey.instantiation(file_id));
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.initialization = VariableInitialization.Function;
            v.function = allocation;
            v.flags = VariableFlags.IS_REPLACEABLE | VariableFlags.ALLOCATES_INSTANCE;
            return v;
        }
        .PrototypeMaker variable => {
            const maker = file.declare_prototype_maker(variable.id);
            const ty = file.fragment.types.intern(Type.function(maker));
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.declared = DeclaredType.from_compiler(ty);
            v.initialization = VariableInitialization.Function;
            v.function = maker;
            v.flags = VariableFlags.IS_IMMUTABLE;
            return v;
        }
        .HasSeveralInstances => {
            let v = create_untyped_variable(file, file.known_default_atom());
            v.name = null;
            v.flags = VariableFlags.IS_REPLACEABLE | VariableFlags.HAS_SEVERAL_INSTANCES;
            return v;
        }
        .RequiredAnswer, .RequiresMadeForOwnFile, .RequiresMadeForOtherFolders, .RequiresMadeForPaths => {
            let declared = DeclaredType.untyped();
            declared.ty = file.fragment.types.union_types(declared.ty, TypeTable.ABSENT);
            let v = create_untyped_variable(file, file.known_default_atom());
            v.declared = declared;
            v.initialization = VariableInitialization.Uninitialized;
            return v;
        }
        .InnerModuleExports callback => {
            const mod_id = file.fragment.declare_inner_module(callback.file, callback.function);
            let v = create_untyped_variable(file, file.known_exports_atom());
            v.module = mod_id;
            return v;
        }
        .SyntheticExport, .Copy, .MockOfRuntimeModule => unreachable,
    };
}

fn by_number(one_a_file: u32, number: usize, part: u32): u32 {
    return one_a_file + 16 + 8 * u32(number) + part;
}

fn place_in_source_of(file: auto, key: VariableKey): u32 {
    const one_a_file = file.scopes.number_of_symbols_at_module_level();
    return switch (key) {
        .InnerModuleExports => 0,
        .ModuleExports => one_a_file,
        .MockOf => one_a_file + 1,
        .InstantiationState => one_a_file + 2,
        .EnvironmentMadeAhead => one_a_file + 3,
        .RequiresMadeForOwnFile => one_a_file + 4,
        .RequiresMadeForOtherFolders => one_a_file + 5,
        .InstanceOf => one_a_file + 14,
        .HasSeveralInstances => one_a_file + 13,
        .InstanceAllocator => one_a_file + 15,
        .ModulePath info => one_a_file + 6 + u32(info.variable),
        .RequiresMadeForPaths => one_a_file + 12,
        .EvaluationMark => one_a_file + 11,
        .Symbol symbol => file.scopes.place_at_module_level(symbol.id) ?? by_number(one_a_file, symbol.id, 0),
        .RequiredAnswer holder => by_number(one_a_file, holder.id, 1),
        .PrototypeMaker variable => by_number(one_a_file, variable.id, 2),
        .AddedStatic property => by_number(one_a_file, property.id, 0),
        .PrivateState info => by_number(one_a_file, info.state.id, 2 + u32(info.part)),
        .ClassSlot info => switch (info.slot) {
            .ClassObject => by_number(one_a_file, info.class_ref.class_id, 4),
            .ClassToken => by_number(one_a_file, info.class_ref.class_id, 5),
            .DecoratorState => by_number(one_a_file, info.class_ref.class_id, 6),
            .ComputedKey member, .StaticField member, .PrivateMethod member, .TokenOfMorePrivateNames member =>
                by_number(one_a_file, member, 7),
        },
        .SyntheticExport, .Copy, .MockOfRuntimeModule => unreachable,
    };
}

fn create_untyped_variable(file: auto, name: Atom): Variable {
    let v = Variable.default();
    v.name = file.intern_atom(name);
    v.module = file.module_id();
    v.declared = DeclaredType.untyped();
    v.initialization = VariableInitialization.Undefined;
    return v;
}

pub fn is_export_that_code_fills(file: auto, symbol: SymbolId): bool {
    const placement_opt = file.scopes.placement_symbol(symbol);
    if (placement_opt == null) return false;
    const is_visible = switch (placement_opt.?.storage) {
        .Variable, .Instance => true,
        else => false,
    };
    if (!is_visible) return false;
    const is_initialized = switch (file.bound.initial_state(symbol)) {
        .Initialized => true,
        else => false,
    };
    if (!is_initialized) return false;
    if (file.scopes.initial_function(symbol) != null) return false;
    return file.is_exported_symbol_variable(file.file, symbol);
}

fn create_symbol_variable(file: auto, symbol: SymbolId): Variable {
    const bound = file.bound;
    const binding = file.symbol_binding_ref(symbol);
    const name = file.intern_variable_name(symbol);
    let declared = file.location_position(binding);
    let initialization = VariableInitialization.Undefined;
    let function: FunctionId? = null;
    if (source := file.scopes.initial_function(symbol)) {
        function = file.declare_source_function(source, null);
        initialization = VariableInitialization.Function;
    } else {
        switch (bound.initial_state(symbol)) {
            .Undefined => {
                initialization = VariableInitialization.Undefined;
            }
            .Uninitialized, .Initialized => {
                if (is_export_that_code_fills(file, symbol)) {
                    declared.ty = file.fragment.types.union_types(declared.ty, TypeTable.ABSENT);
                }
                initialization = VariableInitialization.Uninitialized;
            }
        }
    }
    return Variable{
        name: name,
        module: file.module_id(),
        declared: declared,
        initialization: initialization,
        function: function,
        owner: null,
        flags: compute_flags(file, binding),
        place: null,
    };
}

fn create_class_slot_variable(file: auto, cls_ref: auto, slot: ClassSlot): Variable {
    const scope = file.bound.class_scope[cls_ref.class_id];
    const binding = file.class_slot_binding_ref(scope, slot);
    const declared = file.location_position(binding);
    const owner = switch (slot) {
        .StaticField member => if (!file.has_private_static_storage(member))
            file.class_layout(cls_ref)
        else
            null,
        else => null,
    };
    let v = Variable.default();
    v.module = file.module_id();
    v.declared = declared;
    v.initialization = VariableInitialization.Uninitialized;
    v.owner = owner;
    v.flags = compute_flags(file, binding);
    return v;
}

fn compute_flags(file: auto, binding: BindingRef): VariableFlags {
    if (placement := file.scopes.placement(binding)) {
        if (placement.is_immutable) {
            return VariableFlags.IS_IMMUTABLE;
        }
    }
    if (sym := file.binding_ref_symbol(binding)) {
        if (is_replaceable(file, sym)) {
            return VariableFlags.IS_REPLACEABLE;
        }
    }
    return VariableFlags.default();
}

pub fn is_replaceable(file: auto, id: SymbolId): bool {
    return file.inputs.modules.is_replaceable(file.file, id);
}
