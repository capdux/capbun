// Source: bun-v1.5.0 src/aot/lower/call/array_makers.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const ValueId = ir_ids.ValueId;
pub const ExprId = u32;
pub const ParamId = u32;

pub struct FilledArray {
    array: ExprId,
    length: ExprId,
    value: ExprId,
}

pub struct FreshArrayMethod {
    receiver: ExprId,
    method: BuiltinId,
}

pub fn find_written_length(file: auto, items: ExprId): ExprId? {
    const hir = file.hir;
    const properties = switch (hir.exprAt(items).kind) {
        .Object props => props,
        else => return null,
    };
    let iter = properties.iter();
    const first_prop = iter.next();
    if (first_prop == null) return null;
    const property = hir.propAt(first_prop.?);
    const is_value = switch (property.kind) {
        .Init, .Shorthand => true,
        else => false,
    };
    const is_length = switch (property.key) {
        .Name name => name == file.known_length_atom(),
        else => false,
    };
    if (iter.next() == null && is_value && is_length) {
        return property.value;
    }
    return null;
}

pub fn find_array_of_length(file: auto, expression: ExprId, written_ops: auto): ExprId? {
    const hir = file.hir;
    const site_id = switch (hir.exprAt(expression).kind) {
        .Call s => s,
        .New s => s,
        else => return null,
    };
    const site = hir.callAt(site_id);
    const is_no_chain = switch (site.chain) {
        .No => true,
        else => false,
    };
    const locked = written_ops.find_locked_builtin(file, site.callee);
    if (!is_no_chain || locked == null || locked.? != BuiltinId.Array) {
        return null;
    }
    return file.find_only_argument(site);
}

pub fn position_of_array_call(file: auto, expression: ExprId): u32 {
    return switch (file.hir.exprAt(expression).kind) {
        .Call site => file.call_position(file.hir.callAt(site)),
        else => file.construct_position(expression),
    };
}

pub fn find_method_of_fresh_array(file: auto, site: auto, builtin_table: auto): FreshArrayMethod? {
    const dot = switch (file.hir.exprAt(site.callee).kind) {
        .Dot d => d,
        else => return null,
    };
    const dot_no_chain = switch (dot.chain) { .No => true, else => false };
    if (!dot_no_chain) return null;
    const receiver = dot.obj;
    const is_made_here = switch (file.hir.exprAt(receiver).kind) { .Call, .New => true, else => false };
    const site_no_chain = switch (site.chain) { .No => true, else => false };
    if (!is_made_here || !site_no_chain) return null;
    const name_opt = file.inputs.builtin_names.get(dot.name);
    if (name_opt == null) return null;
    const method = switch (builtin_table.member(BuiltinId.ArrayPrototype, name_opt.?)) {
        .Found m => m,
        else => return null,
    };
    if (!file.is_fixed_method(method)) return null;
    return FreshArrayMethod{ receiver: receiver, method: builtin_table.canonical_id(method) };
}

pub fn find_filled_array(file: auto, site: auto, written_ops: auto, builtin_table: auto): FilledArray? {
    const fresh = find_method_of_fresh_array(file, site, builtin_table);
    if (fresh == null) return null;
    const info = fresh.?;
    if (info.method != BuiltinId.ArrayPrototypeFill) return null;
    const length_opt = find_array_of_length(file, info.receiver, written_ops);
    if (length_opt == null) return null;
    const value_opt = file.find_only_argument(site);
    if (value_opt == null) return null;
    return FilledArray{ array: info.receiver, length: length_opt.?, value: value_opt.? };
}

pub fn takes_at_most_two_parameters(file: auto, mapper: ExprId): bool {
    const hir = file.hir;
    const fn_id = switch (hir.exprAt(mapper).kind) {
        .Fn f => f,
        else => return false,
    };
    const func_data = hir.fnAt(fn_id);
    if (func_data.kind != .Arrow || func_data.params.len > 2) return false;
    let iter = func_data.params.iter();
    while (param := iter.next()) {
        if (hir.paramAt(param).flags.is_rest()) return false;
    }
    return true;
}

pub fn is_evaluated_without_effect(file: auto, expression: ExprId): bool {
    return switch (file.hir.exprAt(expression).kind) {
        .Null, .True, .False, .Number, .String, .BigInt, .Fn => true,
        else => false,
    };
}

fn emit_maker_at(
    lowering: auto,
    call: ExprId,
    maker: BuiltinId,
    receiver_val: ValueId?,
    operands: []const ValueId,
    tail: auto,
    call_helpers: auto,
): ValueId {
    const site = call_helpers.call_site(lowering.file, call);
    lowering.set_position(lowering.file.call_position(site));
    const callee = lowering.emit_builtin_itself(maker);
    const made = call_helpers.emit_call(lowering, callee, receiver_val, operands);
    if (!tail.is_yes()) {
        lowering.set_position(lowering.file.hir.exprAt(call).pos);
        return lowering.claim_call_result(call, made);
    }
    const cast_pos = lowering.file.find_position_of_returned_call(call);
    return lowering.return_call_in_tail_position_with_cast(made, cast_pos, tail.casts(), false);
}

fn lower_only_argument(lowering: auto, call: ExprId, argument: ExprId): ValueId {
    let arguments: [1]ValueId = [lowering.lower_expression(argument)];
    lowering.convert_arguments(call, arguments[0..]);
    return arguments[0];
}

fn lower_checked_length(lowering: auto, array: ExprId, length: ExprId): ValueId {
    const lowered_len = lower_only_argument(lowering, array, length);
    lowering.set_position(position_of_array_call(lowering.file, array));
    const args: [1]ValueId = [lowered_len];
    return lowering.emit_builtin_call(BuiltinId.CompilerHelpersCheckedArrayLength, args[0..]);
}

pub fn lower_array_from(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    site: auto,
    tail: auto,
    call_helpers: auto,
    written_ops: auto,
): (ValueId?)! {
    const hir = lowering.file.hir;
    let arguments = std.array_list.Managed(ExprId).init(allocator);
    defer arguments.deinit();
    for (arg of hir.ids(site.args)) {
        arguments.append(arg)?;
    }
    if (call_helpers.has_spread(hir, arguments.items)) return null;
    if (arguments.items.len == 0 || arguments.items.len > 2) return null;
    const items = arguments.items[0];
    const mapper_opt: ExprId? = if (arguments.items.len == 2) arguments.items[1] else null;

    const length_opt = find_written_length(lowering.file, items);
    if (length_opt == null) {
        if (mapper := mapper_opt) {
            return lower_mapped_copy_by_array_from(lowering, call, items, mapper, tail, call_helpers);
        }
        return lower_copy_by_array_from(lowering, call, items, tail, call_helpers, written_ops);
    }

    lowering.emit_locked_builtin(BuiltinId.ArrayFrom);
    const length_val = lowering.lower_expression(length_opt.?);
    if (mapper_opt == null) {
        const operands: [1]ValueId = [length_val];
        return emit_maker_at(lowering, call, BuiltinId.CompilerHelpersArrayOfUndefined, null, operands[0..], tail, call_helpers);
    }
    const mapper = mapper_opt.?;
    const is_written_as_function = switch (hir.exprAt(mapper).kind) { .Fn => true, else => false };
    let written: [2]ValueId = [lowering.builder.emit_undefined(), lowering.lower_expression(mapper)];
    lowering.convert_arguments(call, written[0..]);
    if (is_written_as_function) {
        const operands: [2]ValueId = [length_val, written[1]];
        return emit_maker_at(lowering, call, BuiltinId.CompilerHelpersArrayFromLength, null, operands[0..], tail, call_helpers);
    }

    const split = lowering.split_on_undefined(written[1]);
    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();

    lowering.builder.switch_to(split.taken);
    const undef_operands: [1]ValueId = [length_val];
    const made_undef = emit_maker_at(lowering, call, BuiltinId.CompilerHelpersArrayOfUndefined, null, undef_operands[0..], tail, call_helpers);
    lowering.builder.write_variable(result, made_undef);
    lowering.jump(join);

    lowering.builder.switch_to(split.not_taken);
    const mapped_operands: [2]ValueId = [length_val, split.not_taken_value];
    const made_mapped = emit_maker_at(lowering, call, BuiltinId.CompilerHelpersArrayFromLength, null, mapped_operands[0..], tail, call_helpers);
    lowering.builder.write_variable(result, made_mapped);
    lowering.jump(join);

    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

fn emit_copy_by_spread(lowering: auto, call: ExprId, items: ExprId, value: ValueId): ValueId {
    lowering.set_position(lowering.file.hir.exprAt(items).pos);
    let empty_holes: [0]u32 = undefined;
    let empty_vals: [0]ValueId = undefined;
    const copy = lowering.builder.new_array(lowering.file.anything_type_id(), empty_holes[0..0], empty_vals[0..0]);
    lowering.builder.append_spread(copy, value);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, copy);
}

fn lower_copy_by_array_from(lowering: auto, call: ExprId, items: ExprId, tail: auto, call_helpers: auto, written_ops: auto): ValueId {
    lowering.emit_locked_builtin(BuiltinId.ArrayFrom);
    const made = lowering.file.skip_type_syntax(items);
    const constructed: BuiltinId? = switch (lowering.file.hir.exprAt(made).kind) {
        .New site => written_ops.find_locked_builtin(lowering.file, lowering.file.hir.callAt(site).callee),
        else => null,
    };
    const iterator_opt: BuiltinId? = if (c := constructed) switch (c) {
        .Set => BuiltinId.SetPrototypeSymbolIterator,
        .Map => BuiltinId.MapPrototypeSymbolIterator,
        else => null,
    } else null;
    const is_new_collection = if (it := iterator_opt) lowering.file.is_fixed_method(it) else false;
    let value = lowering.lower_expression(items);
    if (is_new_collection || lowering.is_only_mention_of_arguments(items)) {
        return emit_copy_by_spread(lowering, call, items, value);
    }

    lowering.set_position(lowering.file.hir.exprAt(items).pos);
    const is_pristine = lowering.builder.is_pristine_array(value);
    const taken = lowering.create_block();
    const not_taken = lowering.create_block();
    lowering.builder.branch_to(is_pristine, taken, not_taken);
    lowering.builder.seal(taken);
    lowering.builder.seal(not_taken);

    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();

    lowering.builder.switch_to(taken);
    lowering.builder.write_variable(result, emit_copy_by_spread(lowering, call, items, value));
    lowering.jump(join);

    lowering.builder.switch_to(not_taken);
    if (lowering.file.is_fixed_method(BuiltinId.StringPrototypeSymbolIterator)) {
        const split = lowering.split_on_string(value);
        lowering.builder.switch_to(split.taken);
        lowering.builder.write_variable(result, emit_copy_by_spread(lowering, call, items, split.taken_value));
        lowering.jump(join);
        lowering.builder.switch_to(split.not_taken);
        value = split.not_taken_value;
    }

    const array_ctor = lowering.emit_builtin_itself(BuiltinId.Array);
    const args: [1]ValueId = [value];
    const fallback = emit_maker_at(lowering, call, BuiltinId.ArrayFrom, array_ctor, args[0..], tail, call_helpers);
    lowering.builder.write_variable(result, fallback);
    lowering.jump(join);

    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

fn lower_mapped_copy_by_array_from(lowering: auto, call: ExprId, items: ExprId, mapper: ExprId, tail: auto, call_helpers: auto): ValueId? {
    const is_fn = switch (lowering.file.hir.exprAt(mapper).kind) { .Fn => true, else => false };
    if (!is_fn) return null;
    lowering.emit_locked_builtin(BuiltinId.ArrayFrom);
    let written: [2]ValueId = [lowering.lower_expression(items), lowering.lower_expression(mapper)];
    lowering.convert_arguments(call, written[0..]);
    lowering.set_position(lowering.file.hir.exprAt(items).pos);
    const is_pristine = lowering.builder.is_pristine_array(written[0]);
    const taken = lowering.create_block();
    const not_taken = lowering.create_block();
    lowering.builder.branch_to(is_pristine, taken, not_taken);
    lowering.builder.seal(not_taken);

    let otherwise = not_taken;
    if (lowering.file.is_fixed_method(BuiltinId.StringPrototypeSymbolIterator)) {
        lowering.builder.switch_to(not_taken);
        const is_text = lowering.builder.type_test_string(written[0]);
        otherwise = lowering.create_block();
        lowering.builder.branch_to(is_text, taken, otherwise);
        lowering.builder.seal(otherwise);
    }
    lowering.builder.seal(taken);

    const result = lowering.builder.create_variable(null);
    const join = lowering.create_block();

    lowering.builder.switch_to(taken);
    const made_list = emit_maker_at(lowering, call, BuiltinId.CompilerHelpersArrayFromList, null, written[0..], tail, call_helpers);
    lowering.builder.write_variable(result, made_list);
    lowering.jump(join);

    lowering.builder.switch_to(otherwise);
    const array_ctor = lowering.emit_builtin_itself(BuiltinId.Array);
    const made_fallback = emit_maker_at(lowering, call, BuiltinId.ArrayFrom, array_ctor, written[0..], tail, call_helpers);
    lowering.builder.write_variable(result, made_fallback);
    lowering.jump(join);

    lowering.continue_in(join);
    return lowering.builder.read_variable(result);
}

fn lower_filled_array(lowering: auto, call: ExprId, site: auto, written_ops: auto, builtin_table: auto): ValueId? {
    const filled_opt = find_filled_array(lowering.file, site, written_ops, builtin_table);
    if (filled_opt == null) return null;
    const filled = filled_opt.?;
    const length_val = if (is_evaluated_without_effect(lowering.file, filled.value))
        lower_only_argument(lowering, filled.array, filled.length)
    else
        lower_checked_length(lowering, filled.array, filled.length);
    const value = lower_only_argument(lowering, call, filled.value);
    lowering.set_position(position_of_array_call(lowering.file, filled.array));
    const args: [2]ValueId = [length_val, value];
    const made = lowering.emit_builtin_call(BuiltinId.CompilerHelpersFilledArray, args[0..]);
    lowering.set_position(lowering.file.hir.exprAt(call).pos);
    return lowering.claim_call_result(call, made);
}

fn lower_mapped_filled_array(lowering: auto, call: ExprId, site: auto, tail: auto, call_helpers: auto, written_ops: auto, builtin_table: auto): ValueId? {
    const file = lowering.file;
    const fresh_opt = find_method_of_fresh_array(file, site, builtin_table);
    if (fresh_opt == null) return null;
    const fresh = fresh_opt.?;
    const fill_site_id = switch (file.hir.exprAt(fresh.receiver).kind) { .Call c => c, else => return null };
    if (fresh.method != BuiltinId.ArrayPrototypeMap) return null;
    const filled_opt = find_filled_array(file, file.hir.callAt(fill_site_id), written_ops, builtin_table);
    if (filled_opt == null) return null;
    const filled = filled_opt.?;
    const mapper_opt = file.find_only_argument(site);
    if (mapper_opt == null) return null;
    const mapper = mapper_opt.?;
    if (!takes_at_most_two_parameters(file, mapper)) return null;

    const length_val = lower_checked_length(lowering, filled.array, filled.length);
    const value = lower_only_argument(lowering, fresh.receiver, filled.value);
    const mapper_val = lower_only_argument(lowering, call, mapper);
    const operands: [3]ValueId = [length_val, value, mapper_val];
    return emit_maker_at(lowering, call, BuiltinId.CompilerHelpersMappedFilledArray, null, operands[0..], tail, call_helpers);
}

pub fn try_lower_method_call(lowering: auto, call: ExprId, site: auto, tail: auto, call_helpers: auto, written_ops: auto, builtin_table: auto): ValueId? {
    if (filled := lower_filled_array(lowering, call, site, written_ops, builtin_table)) {
        return filled;
    }
    return lower_mapped_filled_array(lowering, call, site, tail, call_helpers, written_ops, builtin_table);
}
