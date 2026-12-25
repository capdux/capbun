// Source: bun-v1.5.0 src/aot/lower/member/reference.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const NullishAccess = ir_gen.NullishAccess;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const VariableId = ir_ids.VariableId;
pub const TypeTable = ir_types.TypeTable;
pub const ExprId = u32;
pub const Atom = u32;
pub const PropertyName = u64;
pub const IdentifierTarget = u64;

pub struct Holder {
    value: ValueId,
    member: StringId?,
}

pub struct IdentifierRef {
    target: IdentifierTarget,
    identifier: ExprId,
}

pub struct PropertyRef {
    object: ValueId,
    name: PropertyName,
    access: ExprId?,
}

pub struct SuperRef {
    base: ValueId,
    name: PropertyName,
}

pub struct PrivateRef {
    object: ValueId,
    access: ExprId,
}

pub struct ModuleVariableRef {
    variable: VariableId,
    holder: Holder?,
}

pub struct DiscardedRef {
    holder: Holder?,
}

pub union(enum) Reference {
    Identifier: IdentifierRef,
    FreeName: Atom,
    Property: PropertyRef,
    Super: SuperRef,
    Private: PrivateRef,
    ModuleVariable: ModuleVariableRef,
    Discarded: DiscardedRef,
    Invalid,
}

pub enum KeyConversion {
    AtAccess,
    Once,
}

pub fn lower_reference(func: auto, raw_target: ExprId, conversion: KeyConversion): Reference {
    const hir = func.file.hir;
    const target = func.file.skip_type_syntax(raw_target);
    func.set_position(hir.exprAt(target).pos);

    switch (func.file.decisions().decision(target)) {
        .GlobalPath path => {
            const member = func.lower_global_path_holder(path);
            if (object := member.holder) {
                return Reference{
                    Property: PropertyRef{
                        object: object,
                        name: func.file.constant_property_name(func.file.atom_key(member.name)),
                        access: null,
                    },
                };
            }
            return Reference{ FreeName: member.name };
        }
        else => {}
    }

    return switch (hir.exprAt(target).kind) {
        .Ident => Reference{
            Identifier: IdentifierRef{
                target: func.resolve_identifier_target(target),
                identifier: target,
            },
        },
        .Dot info => if (info.chain == .No)
            lower_member_reference(func, target, conversion)
        else
            emit_invalid_reference(func, target),
        .Index info => if (info.chain == .No)
            lower_member_reference(func, target, conversion)
        else
            emit_invalid_reference(func, target),
        else => emit_invalid_reference(func, target),
    };
}

fn emit_invalid_reference(func: auto, target: ExprId): Reference {
    func.lower_expression_for_effect(target);
    func.set_position(func.file.hir.exprAt(target).pos);
    func.emit_throw_runtime_error(RuntimeErrorKind.UnresolvableReference, null);
    return Reference.Invalid;
}

fn convert_key(func: auto, object: ValueId, name: PropertyName, conversion: KeyConversion): PropertyName {
    if (conversion == KeyConversion.AtAccess) {
        return name;
    }
    func.builder.require_object_coercible(object, NullishAccess.Update, null);
    const key_val = switch (func.file.decode_property_name(name)) {
        .Computed k => k,
        .Constant => return name,
    };
    const result = func.builder.create_variable(null);
    const join = func.create_block();
    const split = func.split_on_type(key_val, TypeTable.OBJECT);

    func.builder.switch_to(split.taken);
    const converted = func.builder.to_property_key(split.taken_value);
    func.builder.write_variable(result, converted);
    func.jump(join);

    func.builder.switch_to(split.not_taken);
    func.builder.write_variable(result, split.not_taken_value);
    func.jump(join);

    func.continue_in(join);
    return func.file.computed_property_name(func.builder.read_variable(result));
}

pub fn get_reference(func: auto, reference: Reference): ValueId {
    return switch (reference) {
        .Identifier info => func.get_identifier_target(info.target),
        .FreeName name => func.emit_free_name_get(name, false),
        .Property info => {
            if (access := info.access) {
                return func.emit_member_read(access, info.object, info.name);
            }
            return func.emit_get(info.object, info.name);
        }
        .Super info => {
            const receiver = func.get_this();
            const operands = func.file.key_operands(info.name);
            return func.builder.super_get(info.base, receiver, operands.computed, operands.constant);
        }
        .Private info => func.emit_private_get(info.object, info.access),
        .ModuleVariable info => {
            func.test_holder(info.holder, NullishAccess.Read);
            return func.builder.get_module_variable(info.variable);
        }
        .Discarded info => {
            func.test_holder(info.holder, NullishAccess.Read);
            return func.builder.emit_undefined();
        }
        .Invalid => func.builder.emit_undefined(),
    };
}

pub fn put_reference(func: auto, reference: Reference, value: ValueId, source: ExprId?): ValueId {
    switch (reference) {
        .Identifier info => {
            func.set_identifier_target(info.target, value, source);
            if (func.find_tested_local(info.identifier) != null) {
                return func.read_stored_identifier(info.identifier);
            }
        }
        .FreeName name => {
            func.emit_free_name_set(name, value);
        }
        .Property info => {
            if (access := info.access) {
                const converted = func.convert_to_member(access, value, source);
                func.report_at_member(access);
                func.emit_set(info.object, info.name, converted);
                return converted;
            }
            func.emit_set(info.object, info.name, value);
        }
        .Super info => {
            const receiver = func.get_this();
            const operands = func.file.key_operands(info.name);
            const mode = func.mode();
            func.builder.super_set(mode, info.base, receiver, value, operands.computed, operands.constant);
        }
        .Private info => {
            func.emit_private_set(info.object, info.access, value, source);
        }
        .ModuleVariable info => {
            func.test_holder(info.holder, NullishAccess.Write);
            func.builder.put_module_variable(info.variable, value);
        }
        .Discarded info => {
            func.test_holder(info.holder, NullishAccess.Write);
        }
        .Invalid => {}
    }
    return value;
}

fn lower_member_reference(func: auto, target: ExprId, conversion: KeyConversion): Reference {
    const hir = func.file.hir;
    const pair_opt = hir.member_key(target);
    if (pair_opt == null) unreachable;
    const pair = pair_opt.?;
    const object = pair.object;
    const member = pair.key;

    switch (member) {
        .PrivateName => {
            const obj_val = func.lower_expression(object);
            return Reference{ Private: PrivateRef{ object: obj_val, access: target } };
        }
        else => {}
    }

    if (export_ref := func.lower_export_reference(target)) {
        func.set_position(hir.exprAt(target).pos);
        return export_ref;
    }

    const is_dot = switch (hir.exprAt(target).kind) {
        .Dot => true,
        else => false,
    };
    const is_printed_as_template = is_dot
        && hir.is_written_in_brackets(target)
        && hir.text[hir.name_pos(target)] == '`'
        && !func.file.inputs.options.removable.minifies_syntax();

    const effective_conv: KeyConversion = switch (member) {
        .Name => if (is_printed_as_template) conversion else .AtAccess,
        .PrivateName => .AtAccess,
        .Computed key => if (func.file.is_printed_as_number_or_text(key)) .AtAccess else conversion,
    };

    const is_super = switch (hir.exprAt(object).kind) {
        .Super => true,
        else => false,
    };
    if (is_super) {
        * = func.get_this();
        const home = func.get_home_object();
        const base = func.builder.get_super_base(home.kind, home.object);
        const raw_name = func.lower_member_key(member);
        func.set_position(hir.exprAt(target).pos);
        const name = convert_key(func, base, raw_name, effective_conv);
        return Reference{ Super: SuperRef{ base: base, name: name } };
    }

    const ops = func.lower_member_operands(target, null);
    func.set_position(hir.exprAt(target).pos);
    const name = convert_key(func, ops.object, ops.name, effective_conv);
    return Reference{
        Property: PropertyRef{
            object: ops.object,
            name: name,
            access: target,
        },
    };
}
