// Source: bun-v1.5.0 src/aot/lower/class/definition.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const MethodKind = ir_gen.MethodKind;
pub const ClassSlot = ir_keys.ClassSlot;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const LayoutId = ir_ids.LayoutId;
pub const ClassId = u32;
pub const ScopeId = u32;
pub const MemberId = u32;
pub const Atom = u32;

pub struct ClassScopes {
    name_scope: ScopeId?,
    class_scope: ScopeId,
}

pub struct HeritageValues {
    parent: ValueId,
    prototype_parent: ValueId,
}

pub struct OuterBinding {
    binding: u64,
    name: Atom,
}

pub struct ClassHead {
    cls_id: ClassId,
    layout: LayoutId,
    value: ValueId,
}

pub fn lower_class_expression(func: auto, cls_id: ClassId, given_name: auto): ValueId {
    return evaluate_class(func, cls_id, given_name, null);
}

pub fn lower_class_declaration(func: auto, cls_id: ClassId) {
    const binding = func.file.bound.declared_class_binding(cls_id);
    const name = func.file.hir.classAt(cls_id).name;
    if (name.is_some()) {
        * = evaluate_class(func, cls_id, null, OuterBinding{ binding: binding, name: name });
        return;
    }
    const default_name = if (export_name := func.file.default_export_name())
        func.file.make_constant_given_name(func.file.text_key(export_name))
    else
        null;
    * = evaluate_class(func, cls_id, default_name, OuterBinding{ binding: binding, name: func.file.known_default_atom() });
}

fn enter_class_scopes(func: auto, cls_id: ClassId): ClassScopes {
    const bound = func.file.bound;
    const class_scope = bound.class_scope[cls_id];
    const inner_opt = bound.inner_class_symbol(cls_id).some();
    let name_scope: ScopeId? = null;
    if (inner := inner_opt) {
        const sym_scope = bound.symbol_scope(inner);
        if (sym_scope != class_scope) {
            name_scope = sym_scope;
        }
    }
    if (scope := name_scope) {
        func.enter_scope(scope);
    }
    func.enter_scope(class_scope);
    return ClassScopes{ name_scope: name_scope, class_scope: class_scope };
}

fn leave_class_scopes(func: auto, scopes: ClassScopes) {
    func.leave_scope(scopes.class_scope);
    if (scope := scopes.name_scope) {
        func.leave_scope(scope);
    }
}

fn resolve_heritage(func: auto, cls_id: ClassId): HeritageValues? {
    const hir = func.file.hir;
    const ext_opt = hir.classAt(cls_id).extends.some();
    if (ext_opt == null) return null;
    const ext_expr = ext_opt.?;
    const value = func.lower_expression(ext_expr);
    func.set_position(hir.start_of(ext_expr));
    return HeritageValues{
        parent: value,
        prototype_parent: func.builder.resolve_heritage(value),
    };
}

pub fn lower_checks_of_left_out_class(allocator: std.mem.Allocator, func: auto, cls_id: ClassId)! {
    const hir = func.file.hir;
    const file_id = func.file.file;
    const left_out = func.file.inputs.library_functions.left_out_declarations();
    const checks_heritage = left_out.is_heritage_check_kept(file_id, cls_id);
    let converted = std.array_list.Managed(MemberId).init(allocator);
    defer converted.deinit();
    for (member of hir.classAt(cls_id).members.iter()) {
        if (left_out.is_key_conversion_kept(file_id, member)) {
            converted.append(member)?;
        }
    }
    if (!checks_heritage && converted.items.len == 0) {
        return;
    }
    const scopes = enter_class_scopes(func, cls_id);
    if (checks_heritage) {
        * = resolve_heritage(func, cls_id);
    }
    for (member of converted.items) {
        * = func.lower_property_name(hir.runtime_member_key(member));
    }
    leave_class_scopes(func, scopes);
}

fn evaluate_class(func: auto, cls_id: ClassId, given_name: auto, outer: OuterBinding?): ValueId {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const node = hir.classAt(cls_id);
    const plan = func.file.class_plan(cls_id);
    const has_class_decorators = func.file.has_standard_class_decorators(cls_id);
    const class_decorators: ValueId? = if (has_class_decorators) func.emit_decorator_array(node.modifiers) else null;

    const inner = bound.inner_class_symbol(cls_id).some();
    const scopes = enter_class_scopes(func, cls_id);
    const heritage = resolve_heritage(func, cls_id);
    if (func.file.has_instance_brand(cls_id)) {
        const layout = func.file.own_class_layout(cls_id);
        func.set_position(node.start);
        const token = func.builder.new_class_token(layout);
        func.set_class_slot(cls_id, ClassSlot.ClassToken, token);
        for (first of func.file.list_more_private_names(cls_id)) {
            const reference = func.file.own_class(cls_id);
            const extra_layout = func.file.layout_of_more_private_names(reference, first);
            const extra_token = func.builder.new_class_token(extra_layout);
            func.set_class_slot(cls_id, ClassSlot.tokenOfMorePrivateNames(first), extra_token);
        }
    }

    const own_name = if (func.file.shows_own_class_name(cls_id))
        func.file.name_given_by_binding(func.file.class_binding(cls_id), node.name)
    else
        null;
    const base_name = if (own_name != null) own_name else given_name;
    const resolved_name = if (has_class_decorators)
        (if (g := base_name) func.file.name_as_written(g) else null)
    else
        base_name;

    const head = emit_class_head(func, cls_id, plan, resolved_name, heritage);
    const values = func.define_members(head, plan);
    func.set_position(node.start);
    const class_object = func.builder.finish_class(head.value, head.layout);
    const own_sym = if (in_sym := inner) bound.own_binding_of_decorated_class(in_sym) else null;
    std.debug.assert(inner == null || (own_sym != null) == has_class_decorators);
    const own_or_inner = own_sym ?? inner;
    if (sym := own_or_inner) {
        func.initialize_symbol_binding(sym, node.name, class_object);
    }

    const static_name = find_static_name(func.file, resolved_name);
    const eval_name = static_name ?? func.file.intern_bytes("");
    const heritage_parent: ValueId? = if (h := heritage) h.parent else null;
    const evaluation = func.make_class_evaluation(
        cls_id,
        head.layout,
        class_object,
        heritage_parent,
        eval_name,
        class_decorators,
        values,
    );
    const decoration = switch (plan.transform) {
        .Standard => func.emit_standard_decorations(plan, evaluation),
        .None, .Legacy => func.default_standard_decoration_result(),
    };
    func.set_position(node.start);
    if (in_sym := inner) {
        if (has_class_decorators) {
            const decorated = decoration.decorated_class ?? class_object;
            func.initialize_symbol_binding(in_sym, node.name, decorated);
        }
    }
    if (plan.static_elements.len > 0) {
        const initializer = func.file.declare_static_initializer(cls_id);
        func.set_position(node.text_start);
        func.emit_call_on(initializer, class_object);
        func.set_position(node.start);
    }
    const value = emit_class_result(func, plan, evaluation, decoration, outer);
    leave_class_scopes(func, scopes);
    return value;
}

fn emit_class_head(
    func: auto,
    cls_id: ClassId,
    plan: auto,
    given_name: auto,
    heritage: HeritageValues?,
): ClassHead {
    const static_name = find_static_name(func.file, given_name);
    const is_under_computed_key = if (g := given_name) g.is_under_computed_key else false;
    const ctor = func.file.declare_constructor(cls_id, plan, static_name, is_under_computed_key);
    const layout = if (func.file.is_class_of_other_part(cls_id))
        func.file.request_class(cls_id)
    else
        func.file.define_class_layout(cls_id, ctor);

    func.set_position(func.file.hir.classAt(cls_id).start);
    const closure = func.emit_closure(ctor, null);
    if (given := given_name) {
        if (static_name == null && func.file.names_functions_by_keys()) {
            const key = func.emit_name_value(given.name);
            func.builder.set_function_name(closure, key, MethodKind.Method);
        }
    }
    const parent: ValueId? = if (h := heritage) h.parent else null;
    const proto_parent: ValueId? = if (h := heritage) h.prototype_parent else null;
    const value = func.builder.new_class(layout, closure, parent, proto_parent);
    func.set_class_slot(cls_id, ClassSlot.ClassObject, value);
    return ClassHead{
        cls_id: cls_id,
        layout: layout,
        value: value,
    };
}

fn emit_class_result(
    func: auto,
    plan: auto,
    evaluation: auto,
    decoration: auto,
    outer: OuterBinding?,
): ValueId {
    const value = decoration.decorated_class ?? evaluation.class_object;
    if (out := outer) {
        func.initialize_binding(out.binding, out.name, value);
    }
    return switch (plan.transform) {
        .None => value,
        .Standard => {
            if (initializers := decoration.class_initializers) {
                func.emit_initializer_run(initializers, value);
            }
            if (plan.initializer_list_count > 0) {
                func.drop_empty_initializer_lists(evaluation.cls_id);
            }
            return value;
        }
        .Legacy => {
            for (element of plan.elements_behind_class) {
                func.emit_class_element(evaluation.cls_id, element, evaluation.class_object);
            }
            const decorated = func.apply_legacy_decorators(plan, evaluation);
            if (dec_val := decorated) {
                if (out := outer) {
                    func.set_binding(out.binding, out.name, dec_val);
                }
                return dec_val;
            }
            return value;
        }
    };
}

pub fn find_static_name(file: auto, given_name: auto): StringId? {
    if (given := given_name) {
        return switch (given.name) {
            .Constant key => file.find_key_text(key),
            .Computed => null,
        };
    }
    return null;
}
