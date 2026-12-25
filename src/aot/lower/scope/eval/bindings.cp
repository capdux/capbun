// Source: bun-v1.5.0 src/aot/lower/scope/eval/bindings.rs | Eco: decouple

import ir_gen from "../../../ir/generated.cp";
import ir_ids from "../../../ir/ids.cp";
import ir_keys from "../../../ir/keys.cp";
import class_plan from "../../class/plan.cp";

pub const EvalBinding = ir_gen.EvalBinding;
pub const EvalBindingKind = ir_gen.EvalBindingKind;
pub const EvalScopeFlags = ir_gen.EvalScopeFlags;
pub const HomeObjectKind = ir_gen.HomeObjectKind;
pub const ClassSlot = ir_keys.ClassSlot;
pub const VariableKey = ir_keys.VariableKey;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;

pub const Atom = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const MemberId = u32;

pub struct ScopeDepth {
    scope: ScopeId,
    depth: u32,
}

pub struct ScopeOperand {
    scope: ScopeId,
    operand: u32,
}

pub struct UnitOperand {
    unit: u64,
    operand: u32,
}

pub struct TokenOperand {
    slot: ClassSlot,
    operand: u32?,
}

pub struct EvalContext {
    flags: EvalScopeFlags,
    this_scope: ScopeId?,
    cls_id: ClassId?,
}

pub struct FileEvalBindings {
    bindings: std.array_list.Managed(EvalBinding),
    handed_over: std.array_list.Managed(SymbolId),

    ~init() {
        _.bindings.deinit();
        _.handed_over.deinit();
    }
}

pub struct CollectedEvalBindings {
    bindings: std.array_list.Managed(EvalBinding),
    operands: std.array_list.Managed(ValueId),

    ~init() {
        _.bindings.deinit();
        _.operands.deinit();
    }
}

struct EvalRecord {
    context: EvalContext,
    file_declares_arguments: bool,
    entered_from_parameters: std.array_list.Managed(ScopeId),
    bindings: std.array_list.Managed(EvalBinding),
    operands: std.array_list.Managed(ValueId),
    environments: std.array_list.Managed(ScopeOperand),
    arguments_objects: std.array_list.Managed(UnitOperand),

    static fn init(allocator: std.mem.Allocator, context: EvalContext, file_declares_arguments: bool): EvalRecord {
        return EvalRecord{
            context: context,
            file_declares_arguments: file_declares_arguments,
            entered_from_parameters: std.array_list.Managed(ScopeId).init(allocator),
            bindings: std.array_list.Managed(EvalBinding).init(allocator),
            operands: std.array_list.Managed(ValueId).init(allocator),
            environments: std.array_list.Managed(ScopeOperand).init(allocator),
            arguments_objects: std.array_list.Managed(UnitOperand).init(allocator),
        };
    }

    ~init() {
        _.entered_from_parameters.deinit();
        _.bindings.deinit();
        _.operands.deinit();
        _.environments.deinit();
        _.arguments_objects.deinit();
    }

    fn compute_parameter_depth(file: auto, is_symbol: bool, sym_or_unit: u64, scope: ScopeId, depth: u32): u32 {
        const variables = file.encode_eval_variables_slot(scope);
        const is_outside = contains_scope(_.entered_from_parameters.items, scope)
            || (file.scopes.placement_encoded(variables) != null
                && file.bound.is_outside_body_variables_encoded(is_symbol, sym_or_unit));
        return depth + @as(u32, if (is_outside) 1 else 0);
    }

    fn add_symbol(*_, func: auto, symbol: SymbolId, depth_in: u32)! {
        const bound = func.file.bound;
        const declared_as = bound.binding_kind(symbol);
        let depth = depth_in;
        switch (declared_as) {
            .Let => depth -= 1,
            .Const => depth -= 1,
            .Class => depth -= 1,
            .Parameter => {
                const scope = bound.symbol_scope(symbol);
                depth = _.compute_parameter_depth(func.file, true, @as(u64, symbol), scope, depth);
            }
            else => {}
        }
        const name = func.file.intern_atom(find_spelled_name(func.file, symbol));
        const binding = create_binding(compute_binding_kind(declared_as), name, depth);
        switch (func.file.scopes.form(symbol)) {
            .Stored => _.add_stored(func, binding, func.file.encode_symbol_binding(symbol))?,
            .Callee c => {
                const scope = bound.fns[@as(usize, c.function)].scope;
                _.add_stored(func, binding, func.file.encode_callee_slot(scope))?;
            }
            .MappedArgument m => _.add_mapped_argument(func, binding, m.unit, m.index)?,
            .Import => _.add_import(func, binding, symbol, name)?,
            .ContainerMember => {}
            .NotAValue => {}
        }
    }

    fn add_mapped_argument(*_, func: auto, binding_in: EvalBinding, unit: auto, index: u32)! {
        const unit_key = func.file.encode_code_unit(unit);
        let operand: u32 = 0;
        if (found := find_unit_operand(_.arguments_objects.items, unit_key)) {
            operand = found;
        } else {
            const arguments = func.get_arguments_object(unit);
            operand = _.add_value_operand(arguments)?;
            _.arguments_objects.append(UnitOperand{ unit: unit_key, operand: operand })?;
        }
        let binding = binding_in;
        binding.kind = .MappedArgument;
        binding.field = index;
        binding.operand = operand;
        _.bindings.append(binding)?;
    }

    fn add_import(*_, func: auto, binding: EvalBinding, symbol: SymbolId, name: StringId)! {
        const file = func.file;
        const imp = file.inputs.modules.import_binding(file.file, symbol);
        switch (imp) {
            .Variable variable => {
                if (file.may_be_answered_by_mock(symbol) || file.inputs.modules.has_instances(variable.file)) {
                    const value = func.get_import(symbol);
                    _.add_value(binding, value)?;
                } else {
                    _.add_variable(func, binding, VariableKey.symbol(variable.file, variable.id))?;
                }
            }
            .Synthetic export_id => {
                if (!is_filled_by_loader(file, export_id)) {
                    const value = func.emit_import_binding(imp, name);
                    _.add_value(binding, value)?;
                } else {
                    _.add_variable(func, binding, VariableKey.synthetic_export(export_id))?;
                }
            }
            .CapturedBuiltin cb => _.add_variable(func, binding, VariableKey.synthetic_export(cb.export_id))?,
            .BuiltinMember => _.add_variable(func, binding, file.imported_copy_key(symbol))?,
            .Unbound => {}
            .Unused => {}
            .Local => {}
            else => {
                const value = func.emit_import_binding(imp, name);
                _.add_value(binding, value)?;
            }
        }
    }

    fn add_scope_bindings(*_, allocator: std.mem.Allocator, func: auto, scope: ScopeId, depth: u32, prev_kind: auto)! {
        if (!contains_scope(_.entered_from_parameters.items, scope)) {
            const binding = create_binding(.EvalVariables, null, depth);
            _.add_stored(func, binding, func.file.encode_eval_variables_slot(scope))?;
        }
        const param_binding = create_binding(.EvalVariables, null, depth + 2);
        _.add_stored(func, param_binding, func.file.encode_param_eval_variables_slot(scope))?;
        if (this_sc := _.context.this_scope) {
            if (this_sc == scope) {
                _.add_owner_bindings(func, scope, depth)?;
            }
        }
        switch (func.file.bound.scopes[@as(usize, scope)].kind) {
            .With => {
                const binding = create_binding(.WithObject, null, depth);
                _.add_stored(func, binding, func.file.encode_with_object_slot(scope))?;
            }
            .Class cls_id => {
                if (prev_kind != .BaseExpression) {
                    _.add_class_bindings(allocator, func, cls_id, depth)?;
                }
            }
            .File => _.add_commonjs_bindings(func, depth)?,
            else => {}
        }
    }

    fn add_owner_bindings(*_, func: auto, scope: ScopeId, depth: u32)! {
        const flags = _.context.flags;
        const owner = func.file.bound.code_unit(scope);
        const args_depth = _.compute_parameter_depth(func.file, false, func.file.encode_code_unit(owner), scope, depth);
        _.add_arguments_binding(func, owner, args_depth)?;
        const new_target = func.file.encode_new_target_slot(scope);
        if (has_location(func.file, new_target)) {
            _.add_stored(func, create_binding(.NewTarget, null, depth), new_target)?;
        }
        const this_slot = func.file.encode_this_slot(scope);
        if (flags.is_in_derived_constructor() || has_location(func.file, this_slot)) {
            let binding = create_binding(.This, null, depth);
            if (flags.is_in_derived_constructor()) {
                if (cls_id := _.context.cls_id) {
                    if (parts := func.get_super_call_parts(cls_id, scope)) {
                        binding.function = _.add_value_operand(parts.constructor)?;
                        if (init_fn := parts.initializer) {
                            binding.setter = _.add_value_operand(init_fn)?;
                        }
                    }
                }
            }
            _.add_stored(func, binding, this_slot)?;
        }
        if (flags.allows_super_property()) {
            const binding = create_binding(.HomeObject, null, depth);
            const home = func.get_home_object();
            const home_val = switch (home.kind) {
                .Object => home.value,
                .ClassPrototype => func.builder.prop_get(home.value, func.file.atom_key(func.file.known_prototype()), false, false),
            };
            _.add_value(binding, home_val)?;
        }
    }

    fn add_arguments_binding(*_, func: auto, owner: auto, depth: u32)! {
        const file = func.file;
        switch (file.scopes.arguments_object(owner)) {
            .Unmapped => {
                const name = file.intern_atom(file.known_arguments());
                const binding = create_binding(.Arguments, name, depth);
                _.add_stored(func, binding, file.code_unit_arguments_binding_slot(owner))?;
            }
            .Mapped => {
                const name = file.intern_atom(file.known_arguments());
                const binding = create_binding(.Arguments, name, depth);
                _.add_stored(func, binding, file.code_unit_arguments_binding_slot(owner))?;
            }
            .None => {}
        }
    }

    fn add_class_bindings(*_, allocator: std.mem.Allocator, func: auto, cls_id: ClassId, depth: u32)! {
        const bound = func.file.bound;
        const scope = bound.class_scope[@as(usize, cls_id)];
        const stored_class_object = func.file.encode_class_slot(scope, ClassSlot{ .ClassObject = undefined });
        const allows_super_call = _.context.cls_id != null
            && _.context.cls_id.? == cls_id
            && _.context.flags.allows_super_call();
        let has_static_name = false;
        let has_instance_name = false;
        for (entry of bound.private_names_of_class(cls_id)) {
            if (entry.name.side == .Static) has_static_name = true;
            if (entry.name.side == .Instance) has_instance_name = true;
        }
        if (allows_super_call || has_static_name) {
            _.add_stored(func, create_binding(.ClassObject, null, depth), stored_class_object)?;
        }
        const stored_token = func.file.encode_class_slot(scope, ClassSlot{ .ClassToken = undefined });
        const token: u32? = if (has_instance_name) _.add_stored_operand(func, stored_token)? else null;
        const class_object: u32? = if (has_static_name) _.add_stored_operand(func, stored_class_object)? else null;
        let tokens = std.array_list.Managed(TokenOperand).init(allocator);
        defer tokens.deinit();
        tokens.append(TokenOperand{ slot: ClassSlot{ .ClassToken = undefined }, operand: token })?;
        let more = class_plan.list_more_private_names(allocator, func.file.hir, cls_id)?;
        defer more.deinit();
        for (first of more.items) {
            const slot = ClassSlot{ .TokenOfMorePrivateNames = first };
            const tok = _.add_stored_operand(func, func.file.encode_class_slot(scope, slot))?;
            tokens.append(TokenOperand{ slot: slot, operand: tok })?;
        }
        for (entry of bound.private_names_of_class(cls_id)) {
            const file = func.file;
            const resolved = file.resolve_private_name(entry.id);
            const text = file.intern_bytes(file.written_name(file.queries.atom_bytes(entry.name.name)));
            let binding = create_binding(.PrivateName, text, depth);
            switch (resolved.holder) {
                .Instance inst => {
                    const slot = file.token_slot(inst.layout);
                    binding.layout = inst.layout;
                    binding.field = inst.field;
                    binding.operand = find_token_operand(tokens.items, slot);
                }
                .ClassObject => {
                    binding.operand = class_object;
                }
            }
            _.add_private_name(func, binding, resolved, scope)?;
        }
    }

    fn add_private_name(*_, func: auto, binding_in: EvalBinding, resolved: auto, scope: ScopeId)! {
        let binding = binding_in;
        const depth = binding.depth;
        let kind: EvalBindingKind = .PrivateMethod;
        let fn_pos: u32? = null;
        let setter_pos: u32? = null;
        switch (resolved.members) {
            .AutoAccessor member => {
                if (resolved.is_decorated) {
                    switch (resolved.holder) {
                        .Instance inst => binding.field = func.file.own_fields_brand(inst.layout),
                        .ClassObject => {}
                    }
                    const pair = _.add_private_function(func, .PrivateAccessorPair, scope, member, depth)?;
                    kind = .PrivateAccessor;
                    fn_pos = pair;
                    setter_pos = pair;
                } else {
                    switch (resolved.holder) {
                        .Instance => _.bindings.append(binding)?,
                        .ClassObject => _.add_stored(func, binding, func.file.encode_class_slot(scope, ClassSlot{ .StaticField = member }))?,
                    }
                    return;
                }
            }
            .Field member => {
                switch (resolved.holder) {
                    .Instance => _.bindings.append(binding)?,
                    .ClassObject => _.add_stored(func, binding, func.file.encode_class_slot(scope, ClassSlot{ .StaticField = member }))?,
                }
                return;
            }
            .Method member => {
                kind = .PrivateMethod;
                fn_pos = _.add_private_function(func, .PrivateFunction, scope, member, depth)?;
            }
            .Accessor acc => {
                kind = .PrivateAccessor;
                fn_pos = _.add_private_function(func, .PrivateFunction, scope, acc.getter, depth)?;
                setter_pos = _.add_private_function(func, .PrivateFunction, scope, acc.setter, depth)?;
            }
        }
        const position = @as(u32, @intCast(_.bindings.items.len));
        binding.kind = kind;
        if (f := fn_pos) {
            binding.function = position - f;
        } else {
            binding.function = null;
        }
        if (s := setter_pos) {
            binding.setter = position - s;
        } else {
            binding.setter = null;
        }
        _.bindings.append(binding)?;
    }

    fn add_private_function(
        *_,
        func: auto,
        kind: EvalBindingKind,
        scope: ScopeId,
        member_opt: MemberId?,
        depth: u32,
    ): u32?! {
        if (member_opt == null) return null;
        const stored = func.file.encode_class_slot(scope, ClassSlot{ .PrivateMethod = member_opt.? });
        const position = @as(u32, @intCast(_.bindings.items.len));
        _.add_stored(func, create_binding(kind, null, depth), stored)?;
        if (@as(u32, @intCast(_.bindings.items.len)) > position) return position;
        return null;
    }

    fn add_commonjs_bindings(*_, func: auto, depth: u32)! {
        const file = func.file;
        if (!file.is_commonjs_module()) {
            for (variable of file.commonjs_variables_seen_by_direct_eval()) {
                const name = file.intern_atom(variable.name());
                const binding = create_binding(.Variable, name, depth);
                _.add_variable(func, binding, file.commonjs_path_variable_key(variable))?;
            }
            return;
        }
        if (_.context.this_scope == null && !_.file_declares_arguments) {
            _.add_arguments_binding(func, file.file_code_unit(), depth)?;
        }
        const scope = file.file_scope();
        const args_obj = file.scopes.arguments_object(file.file_code_unit());
        for (variable of file.undeclared_commonjs_wrapper_parameters()) {
            const name = file.intern_atom(variable.name());
            const binding = create_binding(.Variable, name, depth);
            if (args_obj == .Mapped) {
                _.add_mapped_argument(func, binding, file.file_code_unit(), file.commonjs_wrapper_parameter_index(variable))?;
            } else {
                _.add_stored(func, binding, file.encode_commonjs_slot(scope, variable))?;
            }
        }
    }

    fn add_value_operand(*_, value: ValueId): u32! {
        const operand = @as(u32, @intCast(_.operands.items.len));
        _.operands.append(value)?;
        return operand;
    }

    fn add_stored_operand(*_, func: auto, stored: u64): u32! {
        return _.add_value_operand(func.get_stored_encoded(stored));
    }

    fn add_value(*_, binding_in: EvalBinding, value: ValueId)! {
        let binding = binding_in;
        binding.operand = _.add_value_operand(value)?;
        _.bindings.append(binding)?;
    }

    fn add_variable(*_, func: auto, binding_in: EvalBinding, key: VariableKey)! {
        let binding = binding_in;
        binding.variable = func.file.ensure_variable(key);
        _.bindings.append(binding)?;
    }

    fn add_stored(*_, func: auto, binding_in: EvalBinding, stored: u64)! {
        const placement_opt = func.file.scopes.placement_encoded(stored);
        if (placement_opt == null) return;
        const placement = placement_opt.?;
        switch (placement.storage) {
            .Variable key => _.add_variable(func, binding_in, key)?,
            .Instance inst => {
                const instance = func.get_module_instance();
                const operand = _.add_value_operand(instance)?;
                let binding = binding_in;
                binding.layout = func.file.instance_layout();
                binding.field = inst.field;
                binding.operand = operand;
                _.bindings.append(binding)?;
            }
            .Field fld => {
                if (can_reach_environment(func, fld.scope)) {
                    let operand: u32 = 0;
                    if (found := find_scope_operand(_.environments.items, fld.scope)) {
                        operand = found;
                    } else {
                        const env = func.get_environment(fld.scope);
                        operand = _.add_value_operand(env)?;
                        _.environments.append(ScopeOperand{ scope: fld.scope, operand: operand })?;
                    }
                    let binding = binding_in;
                    binding.layout = func.file.environment_layout(fld.scope);
                    binding.field = fld.field;
                    binding.operand = operand;
                    _.bindings.append(binding)?;
                } else {
                    _.add_value(binding_in, func.get_stored_encoded(stored))?;
                }
            }
            .Local => _.add_value(binding_in, func.get_stored_encoded(stored))?,
        }
    }
}

fn create_binding(kind: EvalBindingKind, name: StringId?, depth: u32): EvalBinding {
    let b = EvalBinding.default();
    b.name = name;
    b.kind = kind;
    b.depth = depth;
    return b;
}

fn compute_binding_kind(kind: auto): EvalBindingKind {
    switch (kind) {
        .Const => return .Constant,
        .ClassInnerName => return .Constant,
        .Import => return .Constant,
        .FunctionName => return .FunctionName,
        .SimpleCatchParameter => return .SimpleCatchParameter,
        else => return .Variable,
    }
}

fn compute_scope_depths(
    allocator: std.mem.Allocator,
    file: auto,
    innermost: ScopeId,
): std.array_list.Managed(ScopeDepth)! {
    let depths = std.array_list.Managed(ScopeDepth).init(allocator);
    errdefer depths.deinit();
    let scope = innermost;
    let depth: u32 = 1;
    while (scope.is_some()) {
        depth = push_scope_depth(file, *depths, scope, depth)?;
        if (ctor_scope := file.find_scope_of_evaluating_constructor(scope)) {
            depth = push_scope_depth(file, *depths, ctor_scope, depth)?;
        }
        scope = file.bound.runtime_parent_scope(file.hir, scope);
    }
    return depths;
}

fn push_scope_depth(
    file: auto,
    depths: *std.array_list.Managed(ScopeDepth),
    scope: ScopeId,
    depth: u32,
): u32! {
    depths.append(ScopeDepth{ scope: scope, depth: depth })?;
    const param_vars = file.encode_param_eval_variables_slot(scope);
    if (file.scopes.placement_encoded(param_vars) != null) {
        return depth + 4;
    }
    return depth + 3;
}

fn find_functions_entered_from_parameters(
    allocator: std.mem.Allocator,
    hir: auto,
    bound: auto,
    depths: []const ScopeDepth,
    call: ExprId,
): std.array_list.Managed(ScopeId)! {
    let entered = std.array_list.Managed(ScopeId).init(allocator);
    errdefer entered.deinit();
    let prev_kind = bound.block_scope_kind();
    for (entry of depths) {
        const kind = bound.scopes[@as(usize, entry.scope)].kind;
        switch (kind) {
            .Fn function => {
                if (bound.is_among_parameters(hir, function, prev_kind, hir.exprAt(call).pos)) {
                    entered.append(entry.scope)?;
                }
            }
            else => {}
        }
        prev_kind = kind;
    }
    return entered;
}

fn name_private_functions_by_index(bindings: []EvalBinding) {
    let idx: u32 = 0;
    for (*binding of bindings) {
        if (binding.kind == .PrivateMethod || binding.kind == .PrivateAccessor) {
            if (f := binding.function) {
                binding.function = idx - f;
            }
            if (s := binding.setter) {
                binding.setter = idx - s;
            }
        }
        idx += 1;
    }
}

fn has_location(file: auto, stored: u64): bool {
    if (placement := file.scopes.placement_encoded(stored)) {
        return placement.storage != .Local;
    }
    return false;
}

fn is_reached_without_operand(file: auto, symbol: SymbolId): bool {
    switch (file.scopes.form(symbol)) {
        .Stored => {
            if (placement := file.scopes.placement_symbol(symbol)) {
                switch (placement.storage) {
                    .Variable => return true,
                    else => return false,
                }
            }
            return true;
        }
        .Import => {
            switch (file.inputs.modules.import_binding(file.file, symbol)) {
                .Variable variable => {
                    return !file.may_be_answered_by_mock(symbol)
                        && !file.inputs.modules.has_instances(variable.file);
                }
                .Synthetic export_id => return is_filled_by_loader(file, export_id),
                .CapturedBuiltin => return true,
                .BuiltinMember => return true,
                .Unbound => return true,
                .Unused => return true,
                .Local => return true,
                else => return false,
            }
        }
        .ContainerMember => return true,
        .NotAValue => return true,
        .Callee => return false,
        .MappedArgument => return false,
    }
}

pub fn find_spelled_name(file: auto, symbol: SymbolId): Atom {
    const data = file.bound.symbol(symbol);
    if (data.name != file.known_default()) return data.name;
    for (decl_item of data.decls) {
        switch (decl_item) {
            .Fn function => return file.hir.fnAt(function).name,
            .Class cls_id => return file.hir.classAt(cls_id).name,
            else => {}
        }
    }
    return data.name;
}

fn can_reach_environment(func: auto, scope: ScopeId): bool {
    return func.scopes.find_environment(scope) != null
        || func.find_captured_environment(scope) != null;
}

pub fn collect_bindings_of_file(
    allocator: std.mem.Allocator,
    func: auto,
    eval_scope: auto,
): FileEvalBindings! {
    const file_scope = func.file.file_scope();
    const holds_eval_vars = func.file.scopes.placement_encoded(func.file.encode_eval_variables_slot(file_scope)) != null
        || func.file.scopes.placement_encoded(func.file.encode_param_eval_variables_slot(file_scope)) != null;
    let listed_once = std.array_list.Managed(SymbolId).init(allocator);
    defer listed_once.deinit();
    let handed_over = std.array_list.Managed(SymbolId).init(allocator);
    errdefer handed_over.deinit();
    for (symbol of func.file.bound.ids(eval_scope.names_of_file())) {
        if (!holds_eval_vars && is_reached_without_operand(func.file, symbol)) {
            listed_once.append(symbol)?;
        } else {
            handed_over.append(symbol)?;
        }
    }
    let record = EvalRecord.init(
        allocator,
        EvalContext{ flags: EvalScopeFlags.default(), this_scope: null, cls_id: null },
        false,
    );
    defer record.~init();
    record.bindings.ensureTotalCapacity(listed_once.items.len)?;
    for (symbol of listed_once.items) {
        record.add_symbol(func, symbol, 1)?;
    }
    sort_eval_bindings_by_depth(record.bindings.items);
    let out_bindings = record.bindings;
    record.bindings = std.array_list.Managed(EvalBinding).init(allocator);
    return FileEvalBindings{ bindings: out_bindings, handed_over: handed_over };
}

pub fn collect_eval_bindings(
    allocator: std.mem.Allocator,
    func: auto,
    call: ExprId,
    eval_scope: auto,
    context: EvalContext,
    names_of_file: []const SymbolId,
): CollectedEvalBindings! {
    const bound = func.file.bound;
    let depths = compute_scope_depths(allocator, func.file, eval_scope.scope)?;
    defer depths.deinit();
    let entered = find_functions_entered_from_parameters(allocator, func.file.hir, bound, depths.items, call)?;
    const file_declares_args = context.this_scope == null
        && func.file.find_name_of_file(eval_scope, func.file.known_arguments()) != null;
    let record = EvalRecord.init(allocator, context, file_declares_args);
    defer record.~init();
    record.entered_from_parameters.deinit();
    record.entered_from_parameters = entered;

    for (symbol of bound.ids(eval_scope.symbols)) {
        if (depth := find_scope_depth(depths.items, bound.symbol_scope(symbol))) {
            record.add_symbol(func, symbol, depth)?;
        }
    }
    for (symbol of names_of_file) {
        if (depth := find_scope_depth(depths.items, bound.symbol_scope(symbol))) {
            record.add_symbol(func, symbol, depth)?;
        }
    }
    for (symbol of bound.ids(eval_scope.constructor_symbols)) {
        if (depth := find_scope_depth(depths.items, bound.symbol_scope(symbol))) {
            record.add_symbol(func, symbol, depth)?;
        }
    }
    let prev_kind = bound.block_scope_kind();
    for (entry of depths.items) {
        record.add_scope_bindings(allocator, func, entry.scope, entry.depth, prev_kind)?;
        prev_kind = bound.scopes[@as(usize, entry.scope)].kind;
    }
    sort_eval_bindings_by_depth(record.bindings.items);
    name_private_functions_by_index(record.bindings.items);
    let out_bindings = record.bindings;
    let out_operands = record.operands;
    record.bindings = std.array_list.Managed(EvalBinding).init(allocator);
    record.operands = std.array_list.Managed(ValueId).init(allocator);
    return CollectedEvalBindings{ bindings: out_bindings, operands: out_operands };
}

fn is_filled_by_loader(file: auto, export_id: auto): bool {
    const modules = file.inputs.modules;
    switch (modules.shape(modules.synthetic_export(export_id).module)) {
        .AsToday => return true,
        .EsModule => return true,
        .Names => return false,
        .Value => return false,
    }
}

fn contains_scope(items: []const ScopeId, target: ScopeId): bool {
    for (s of items) {
        if (s == target) return true;
    }
    return false;
}

fn find_scope_depth(items: []const ScopeDepth, scope: ScopeId): u32? {
    for (it of items) {
        if (it.scope == scope) return it.depth;
    }
    return null;
}

fn find_scope_operand(items: []const ScopeOperand, scope: ScopeId): u32? {
    for (it of items) {
        if (it.scope == scope) return it.operand;
    }
    return null;
}

fn find_unit_operand(items: []const UnitOperand, unit: u64): u32? {
    for (it of items) {
        if (it.unit == unit) return it.operand;
    }
    return null;
}

fn find_token_operand(items: []const TokenOperand, slot: ClassSlot): u32? {
    for (it of items) {
        if (it.slot.eql(slot)) return it.operand;
    }
    return null;
}

fn sort_eval_bindings_by_depth(items: []EvalBinding) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].depth > key.depth) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key;
    }
}
