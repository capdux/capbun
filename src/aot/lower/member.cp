// Source: bun-v1.5.0 src/aot/lower/member.rs | Eco: decouple

pub import key_mod from "./member/key.cp";
pub import reference_mod from "./member/reference.cp";

import parameters_mod from "./parameters.cp";
import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_types from "../ir/types.cp";

pub const find_function_name = key_mod.find_function_name;
pub const Holder = reference_mod.Holder;
pub const KeyConversion = reference_mod.KeyConversion;
pub const Reference = reference_mod.Reference;

pub const BuiltinId = builtins_id.BuiltinId;
pub const BlockFrequency = ir_gen.BlockFrequency;
pub const ECMAMode = ir_gen.ECMAMode;
pub const ModuleKind = ir_gen.ModuleKind;
pub const BlockId = ir_ids.BlockId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;

pub const Atom = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const MemberId = u32;
pub const SymbolId = u32;

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct KeyOperands {
    computed: ValueId?,
    constant: PropertyKeyId?,
}

pub struct ValuePair {
    first: ValueId,
    second: ValueId,
}

pub struct MemberOperands {
    base: ValueId,
    name: PropertyName,
}

pub union(enum) PropertyName {
    Constant: PropertyKeyId,
    Computed: ValueId,

    fn key_operands(): KeyOperands {
        return switch (_) {
            .Constant key => KeyOperands{ computed: null, constant: key },
            .Computed value => KeyOperands{ computed: value, constant: null },
        };
    }

    fn eql(other: PropertyName): bool {
        return switch (_) {
            .Constant a => switch (other) {
                .Constant b => a.to_word() == b.to_word(),
                .Computed => false,
            },
            .Computed a => switch (other) {
                .Computed b => a.to_word() == b.to_word(),
                .Constant => false,
            },
        };
    }
}

pub struct GivenName {
    name: PropertyName,
    is_under_computed_key: bool,
    written_name: Atom?,
    name_that_key_spells: StringId?,

    static fn from_name(name: PropertyName): GivenName {
        return GivenName{
            name: name,
            is_under_computed_key: false,
            written_name: null,
            name_that_key_spells: null,
        };
    }

    static fn under_property(property: auto, name: PropertyName): GivenName {
        const is_literal_in_brackets = property.name_kind == .ComputedString
            || property.name_kind == .ComputedNumber;
        const is_computed = is_literal_in_brackets || property.key == .Computed;
        let given = GivenName.from_name(name);
        given.is_under_computed_key = is_computed;
        return given;
    }

    static fn under_member(member: auto, name: PropertyName): GivenName {
        let given = GivenName.from_name(name);
        given.is_under_computed_key = member.flags.isComputedName();
        return given;
    }

    static fn of_binding(written: Atom, shown: PropertyName): GivenName {
        let given = GivenName.from_name(shown);
        given.written_name = written;
        return given;
    }
}

pub fn name_under_property(
    lowering: auto,
    property: auto,
    key: auto,
    name: PropertyName,
): GivenName {
    return with_name_that_key_spells(lowering, GivenName.under_property(property, name), key);
}

pub fn name_under_member(
    lowering: auto,
    member: MemberId,
    name: PropertyName,
): GivenName {
    const key = lowering.file.hir.runtime_member_key(member);
    const given = GivenName.under_member(lowering.file.hir.memberAt(member), name);
    return with_name_that_key_spells(lowering, given, key);
}

fn with_name_that_key_spells(lowering: auto, given_in: GivenName, key: auto): GivenName {
    let given = given_in;
    switch (given.name) {
        .Computed => given.name_that_key_spells = lowering.file.find_name_that_key_spells(key),
        .Constant => given.name_that_key_spells = null,
    }
    return given;
}

fn resolve_access(lowering: auto, name: PropertyName): PropertyName {
    return switch (name) {
        .Constant key => lowering.normalize_access_key(key),
        .Computed => name,
    };
}

pub fn emit_get(lowering: auto, object: ValueId, name: PropertyName): ValueId {
    return switch (resolve_access(lowering, name)) {
        .Constant key => blk: {
            const modules = lowering.file.inputs.modules;
            const reader = lowering.file.file;
            if (modules.kind(reader) != ModuleKind.RuntimeSource && !modules.is_library(reader)) {
                lowering.file.fragment.note_read(key);
            }
            break :blk lowering.builder.prop_get(object, key, false, false);
        },
        .Computed property => lowering.builder.elem_get(object, property),
    };
}

pub fn emit_set(lowering: auto, object: ValueId, name: PropertyName, value: ValueId) {
    const mode = lowering.mode();
    emit_set_in_mode(lowering, object, name, value, mode);
}

pub fn emit_set_in_mode(
    lowering: auto,
    object: ValueId,
    name: PropertyName,
    value: ValueId,
    mode: ECMAMode,
) {
    emit_set_inside(lowering, object, name, value, mode, null);
}

pub fn emit_set_inside(
    lowering: auto,
    object: ValueId,
    name: PropertyName,
    value: ValueId,
    mode: ECMAMode,
    function: BuiltinId?,
) {
    switch (resolve_access(lowering, name)) {
        .Constant key => {
            lowering.file.fragment.note_write(key);
            * = lowering.builder.prop_set(object, key, mode, value, function, false);
        }
        .Computed property => {
            * = lowering.builder.elem_set(object, property, mode, value);
        }
    }
}

pub fn emit_define(lowering: auto, object: ValueId, name: PropertyName, value: ValueId) {
    emit_define_inside(lowering, object, name, value, null);
}

pub fn emit_define_inside(
    lowering: auto,
    object: ValueId,
    name: PropertyName,
    value: ValueId,
    function: BuiltinId?,
) {
    switch (resolve_access(lowering, name)) {
        .Constant key => {
            lowering.file.fragment.note_write(key);
            * = lowering.builder.prop_define(object, key, value);
        }
        .Computed property => {
            * = lowering.builder.elem_define(object, property, value, function);
        }
    }
}

pub fn emit_has(lowering: auto, object: ValueId, name: PropertyName): ValueId {
    return switch (resolve_access(lowering, name)) {
        .Constant key => lowering.builder.prop_has(object, key),
        .Computed property => lowering.builder.elem_has(object, property),
    };
}

pub fn emit_delete(lowering: auto, object: ValueId, name: PropertyName): ValueId {
    const mode = lowering.mode();
    return switch (resolve_access(lowering, name)) {
        .Constant key => lowering.builder.prop_delete(object, key, mode, false),
        .Computed property => lowering.builder.elem_delete(object, property, mode),
    };
}

pub fn lower_member_base(
    lowering: auto,
    access: ExprId,
    object: ExprId,
    exit: BlockId?,
): ValueId {
    const raw_base = lowering.lower_chain_base(object, exit);
    const base = lowering.claim_member_read_like_an_object(object, raw_base);
    const kind = lowering.file.hir.exprAt(access).kind;
    let chain: @TypeOf(kind.Dot.chain) = undefined;
    switch (kind) {
        .Dot d => chain = d.chain,
        .Index ix => chain = ix.chain,
        else => unreachable,
    }
    return switch (chain) {
        .Start => blk: {
            std.debug.assert(exit != null);
            break :blk lowering.branch_if_expression_nullish(object, base, exit.?);
        },
        .No, .Continue => base,
    };
}

fn lower_static_member(lowering: auto, access: ExprId): ValueId? {
    if (value := lowering.lower_namespace_member(access)) {
        return value;
    }
    if (value := lowering.lower_export_member(access)) {
        return value;
    }
    if (value := lower_member_of_answer(lowering, access)) {
        return value;
    }
    if (constant := lowering.file.find_data_member_read(access)) {
        return lowering.emit_constant(constant);
    }
    if (value := lowering.lower_data_member(access)) {
        return value;
    }
    const enum_const_opt = lowering.file.find_enum_member_read(access);
    if (enum_const_opt == null) {
        return null;
    }
    if (member := lowering.file.find_member_of_loaded_module(access)) {
        lowering.check_member_root(member);
    }
    const constant = enum_const_opt.?;
    return switch (constant) {
        .Number number => lowering.emit_number(number),
        else => lowering.emit_constant(constant),
    };
}

fn lower_member_of_answer(lowering: auto, access: ExprId): ValueId? {
    const modules = lowering.file.inputs.modules;
    if (modules.answer_member(lowering.file.file, access) == null) {
        return null;
    }
    return lower_member_of_answer_below(lowering, access, null).first;
}

pub fn lower_member_of_answer_below(
    lowering: auto,
    access: ExprId,
    base_opt: ValueId?,
): ValuePair {
    const file = lowering.file;
    const member_opt = file.inputs.modules.answer_member(file.file, access);
    std.debug.assert(member_opt != null);
    const member = member_opt.?;
    const holder = Sym{
        file: file.file,
        id: member.holder,
    };
    const mk_opt = file.hir.member_key(access);
    if (mk_opt == null) {
        unreachable;
    }
    const key = mk_opt.?.key;
    lowering.set_position(file.hir.exprAt(access).pos);
    const variable = file.ensure_variable(VariableKey{ RequiredAnswer: holder });
    const answer = lowering.builder.get_module_variable(variable);
    const result = lowering.builder.create_variable(null);
    const result_on_answer = lowering.builder.create_variable(null);
    const join = lowering.create_block();
    const split = lowering.split_on_type(answer, TypeTable.ABSENT);
    lowering.builder.set_frequency(split.taken, BlockFrequency.Unlikely);
    lowering.builder.switch_to(split.taken);

    let base_val: ValueId = undefined;
    let property: PropertyName = undefined;
    if (b := base_opt) {
        base_val = b;
        property = lowering.lower_member_key(key);
    } else {
        const ops = lower_member_operands(lowering, access, null);
        base_val = ops.base;
        property = ops.name;
    }
    const written = emit_member_read(lowering, access, base_val, property);
    lowering.builder.write_variable(result, written);
    const nothing = lowering.builder.absent();
    lowering.builder.write_variable(result_on_answer, nothing);
    lowering.jump(join);

    lowering.builder.switch_to(split.not_taken);
    let read: ValueId = undefined;
    if (member.name != null) {
        const prop = lowering.lower_member_key(key);
        read = emit_member_read(lowering, access, split.not_taken_value, prop);
    } else {
        read = split.not_taken_value;
    }
    lowering.builder.write_variable(result, read);
    lowering.builder.write_variable(result_on_answer, read);
    lowering.jump(join);
    lowering.continue_in(join);
    return ValuePair{
        first: lowering.builder.read_variable(result),
        second: lowering.builder.read_variable(result_on_answer),
    };
}

pub fn lower_member(lowering: auto, access: ExprId, exit: BlockId?): ValueId {
    const hir = lowering.file.hir;
    const mk_opt = hir.member_key(access);
    if (mk_opt == null) {
        unreachable;
    }
    const mk = mk_opt.?;
    const object = mk.object;
    const member = mk.key;
    if (counted := parameters_mod.find_function_whose_arguments_are_counted(hir, lowering.file.bound, access)) {
        switch (lowering.key) {
            .Source source => {
                if (source.function == counted) {
                    if (count := lowering.builder.argument_count()) {
                        return count;
                    }
                }
            }
            else => {}
        }
    }
    if (member == .PrivateName) {
        const base = lower_member_base(lowering, access, object, exit);
        return lowering.emit_private_get(base, access);
    }
    if (hir.exprAt(object).kind == .Super) {
        * = lowering.get_this();
        const member_ref = lowering.lower_reference(access, KeyConversion.AtAccess);
        lowering.set_position(hir.exprAt(access).pos);
        return lowering.get_reference(&member_ref);
    }
    if (value := lower_static_member(lowering, access)) {
        return value;
    }
    const base = lower_member_base(lowering, access, object, exit);
    const name = lowering.lower_member_key(member);
    return emit_member_read(lowering, access, base, name);
}

pub fn lower_member_operands(lowering: auto, access: ExprId, exit: BlockId?): MemberOperands {
    const mk_opt = lowering.file.hir.member_key(access);
    if (mk_opt == null) {
        unreachable;
    }
    const mk = mk_opt.?;
    const base = lower_member_base(lowering, access, mk.object, exit);
    const name = lowering.lower_member_key(mk.key);
    return MemberOperands{ base: base, name: name };
}

fn warn_of_function_introspection(lowering: auto, access: ExprId) {
    const mk_opt = lowering.file.hir.member_key(access);
    if (mk_opt == null) {
        return;
    }
    const mk = mk_opt.?;
    let name: Atom = 0;
    switch (mk.key) {
        .Name n => name = n,
        else => { return; }
    }
    if (name != lowering.file.known_arguments_atom() && name != lowering.file.known_caller_atom()) {
        return;
    }
    const text = lowering.file.queries.atom_bytes(name);
    const ty_opt = lowering.file.queries.expression_type_opt(mk.object);
    if (ty_opt == null) {
        return;
    }
    const shape_opt = lowering.file.queries.type_shape_opt(ty_opt.?);
    if (shape_opt == null) {
        return;
    }
    if (shape_opt.?.kind == .Function) {
        const span = lowering.file.span_of(.{ Expr: access });
        const parts: [1][]const u8 = [text];
        lowering.file.diagnostics.report_function_introspection(span, parts[0..]);
    }
}

pub fn emit_member_read(
    lowering: auto,
    access: ExprId,
    object: ValueId,
    name: PropertyName,
): ValueId {
    lowering.report_at_member(access);
    const value = emit_get(lowering, object, name);
    lowering.set_position(lowering.file.hir.exprAt(access).pos);
    warn_of_function_introspection(lowering, access);
    return value;
}

pub fn verify_property_name_operands(): bool {
    const key = PropertyKeyId.from_word(7);
    const val = ValueId.from_word(11);
    const c_ops = (PropertyName{ Constant: key }).key_operands();
    const v_ops = (PropertyName{ Computed: val }).key_operands();
    const c_ok = c_ops.computed == null && c_ops.constant != null && c_ops.constant.?.to_word() == 7;
    const v_ok = v_ops.constant == null && v_ops.computed != null && v_ops.computed.?.to_word() == 11;
    return c_ok && v_ok;
}
