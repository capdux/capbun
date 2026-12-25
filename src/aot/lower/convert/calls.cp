// Source: bun-v1.5.0 src/aot/lower/convert/calls.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import shape_table from "../types/shape_table.cp";

pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const IllTypedCause = ir_generated.IllTypedCause;
pub const CheckerTypeId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub union(enum) CalledSignature {
    AsDeclared: FunctionRef?,
    Instantiated: bool,
}

pub struct CallResult {
    position: DeclaredType,
    signature: CalledSignature,
}

pub struct FoundParameter {
    index: usize,
    rest_offset: usize?,
}

pub fn find_parameter_index(parameters: auto, index: usize): FoundParameter? {
    if (parameters.len == 0) return null;
    const last_idx = parameters.len - 1;
    if (index < last_idx) {
        if (!parameters[index].is_rest) {
            return FoundParameter{ index: index, rest_offset: null };
        }
        return null;
    }
    if (!parameters[last_idx].is_rest) {
        if (index == last_idx) {
            return FoundParameter{ index: last_idx, rest_offset: null };
        }
        return null;
    }
    return FoundParameter{
        index: last_idx,
        rest_offset: index - last_idx,
    };
}

fn find_result_through_written_receiver(file: auto, call: ExprId): CheckerTypeId? {
    const site_id = switch (file.hir.exprAt(call).kind) {
        .Call s => s,
        else => return null,
    };
    const callee = file.hir.callAt(site_id).callee;
    if (file.hir.member_key(callee) == null) return null;
    const method_opt = file.find_written_type(callee);
    if (method_opt == null) return null;
    const shape = file.queries.type_shape(method_opt.?) catch return null;
    const signatures = switch (shape.kind) {
        .Function sigs => sigs,
        else => return null,
    };
    const signature_opt = file.queries.only_signature(signatures);
    if (signature_opt == null) return null;
    const sig_shape = file.queries.signature(signature_opt.?);
    const decl_opt = sig_shape.declaration;
    if (decl_opt == null) return null;
    const declared = file.queries.function_signature(decl_opt.?);
    const written = sig_shape.result.written;
    const is_instantiated = !sig_shape.has_type_parameters && !written.eql(declared.result.written);
    if (is_instantiated) {
        return written.written();
    }
    return null;
}

fn create_call_result_position(file: auto, result: auto): DeclaredType {
    const position = file.create_position(result);
    return position.without_int32_promise();
}

fn find_int32_result(file: auto, declaration: FunctionRef): CallResult? {
    if (!file.queries.is_int32_written()) {
        return null;
    }
    const written = file.queries.written_result(declaration);
    const ty_opt = written.written();
    if (ty_opt == null) return null;
    const ty = ty_opt.?;
    if (!shape_table.lists_int32(file, ty)) {
        return null;
    }
    const pos = create_call_result_position(file, file.make_ok_position_types(written, ty));
    return CallResult{
        position: pos,
        signature: CalledSignature{ AsDeclared: declaration },
    };
}

fn find_call_result(file: auto, call: ExprId): CallResult? {
    if (!file.is_checked()) {
        return null;
    }
    if (only_fn := file.queries.only_declaration_called(call)) {
        if (file.classify_call_result(only_fn) == IllTypedCause.None) {
            return find_int32_result(file, only_fn);
        }
    }
    const target_opt = file.queries.resolved_call(call) catch return null;
    if (target_opt == null) return null;
    let target = target_opt.?;
    const cause = file.classify_call_result(target.declaration);
    if (cause == IllTypedCause.None) {
        if (decl := target.declaration) {
            return find_int32_result(file, decl);
        }
        return null;
    }

    let is_instantiated = false;
    if (declaration := target.declaration) {
        const called = file.queries.signature_result(target.signature);
        is_instantiated = !called.eql(file.queries.function_result(declaration));
    }

    const written_with_receiver = find_result_through_written_receiver(file, call);
    const written_ty_opt: CheckerTypeId? = if (written_with_receiver != null)
        written_with_receiver
    else
        target.result.written.written();
    const signature: CalledSignature = if (is_instantiated) blk: {
        let is_unwritten = false;
        if (w_ty := written_ty_opt) {
            is_unwritten = !target.result.checked_equals(w_ty);
        }
        break :blk CalledSignature{ Instantiated: is_unwritten };
    } else CalledSignature{ AsDeclared: target.declaration };

    if (w_ty := written_with_receiver) {
        target.result.written = file.make_written_type(w_ty);
    } else if (is_instantiated) {
        target.result.written = file.unwritten_type();
    }
    return CallResult{
        position: create_call_result_position(file, target.result),
        signature: signature,
    };
}

fn find_objects_expected_of_call(file: auto, call: ExprId): TypeId? {
    if (!file.is_checked()) return null;
    const is_call = switch (file.hir.exprAt(call).kind) {
        .Call => true,
        else => false,
    };
    if (!is_call) return null;

    let read = call;
    let is_read_like_an_object = false;
    while (true) {
        switch (file.bound.parent_of_expr(read)) {
            .VarInit => {
                is_read_like_an_object = true;
                break;
            }
            .Expr parent => {
                switch (file.hir.exprAt(parent).kind) {
                    .Dot d => {
                        is_read_like_an_object = d.obj == read;
                        break;
                    }
                    .Index idx => {
                        is_read_like_an_object = idx.obj == read;
                        break;
                    }
                    .NonNull, .Await => {
                        read = parent;
                    }
                    else => break,
                }
            }
            else => break,
        }
    }
    if (!is_read_like_an_object) {
        return null;
    }
    const checked = file.queries.expression_type(call);
    const expected = file.create_position(file.make_unwritten_position_types(checked)).ty;
    if (file.fragment.types.get(expected).layouts.len != 0) {
        return expected;
    }
    return null;
}

pub fn find_position_of_returned_call(file: auto, call: ExprId): DeclaredType {
    const result_opt = find_call_result(file, call);
    if (result_opt == null) {
        return DeclaredType.untyped();
    }
    const result = result_opt.?;
    const position = result.position;
    return switch (result.signature) {
        .Instantiated is_unwritten => if (is_unwritten)
            DeclaredType.expected_from(position)
        else
            position,
        .AsDeclared => position,
    };
}

fn find_parameter_int32_position(
    file: auto,
    shape_params: auto,
    declared_params: auto,
    index: usize,
): DeclaredType? {
    const found_opt = find_parameter_index(shape_params, index);
    if (found_opt == null) return null;
    const found = found_opt.?;
    const param = shape_params[found.index];
    const types = if (place := found.rest_offset)
        file.extract_rest_parameter_types(param.types, place)
    else
        param.types;

    const decl_found_opt = find_parameter_index(declared_params, index);
    const declared_written = if (df := decl_found_opt) blk: {
        const dp = declared_params[df.index];
        break :blk if (place := df.rest_offset)
            file.extract_rest_parameter_types(dp.types, place).written
        else
            dp.types.written;
    } else file.unwritten_type();

    const is_optional = index < shape_params.len && shape_params[index].is_optional;
    return find_int32_position(file, types, declared_written, is_optional);
}

fn passes_no_int32(file: auto, callee: FunctionRef, start_index: usize, end_index: usize): bool {
    if (!file.queries.is_int32_written()) {
        return true;
    }
    const parameters = file.queries.written_parameters(callee);
    let idx = start_index;
    while (idx < end_index) : (idx += 1) {
        const found_opt = find_parameter_index(parameters, idx);
        if (found_opt == null) continue;
        const found = found_opt.?;
        const parameter = parameters[found.index];
        const written_opt: CheckerTypeId? = if (place := found.rest_offset) blk: {
            if (list_ty := parameter.written.written()) {
                break :blk file.find_element_type(list_ty, place);
            }
            break :blk null;
        } else parameter.written.written();
        if (written := written_opt) {
            if (shape_table.lists_int32(file, written)) {
                return false;
            }
        }
    }
    return true;
}

pub fn find_int32_position(
    file: auto,
    types: auto,
    declared: auto,
    is_optional: bool,
): DeclaredType? {
    const written_opt = declared.written();
    if (written_opt == null) return null;
    if (!shape_table.lists_int32(file, written_opt.?)) {
        return null;
    }
    const created = file.create_position(types);
    if (is_optional) {
        return file.add_undefined(created);
    }
    return created;
}

pub fn claim_call_result(
    lowering: auto,
    call: ExprId,
    value: ValueId,
    convert_mod: auto,
): ValueId {
    const result_opt = find_call_result(lowering.file, call);
    if (result_opt == null) {
        if (expected := find_objects_expected_of_call(lowering.file, call)) {
            return convert_mod.expect_type(lowering, value, expected);
        }
        return value;
    }
    const result = result_opt.?;
    return switch (result.signature) {
        .AsDeclared declaration => lowering.convert_read_call_result(value, result.position, declaration),
        .Instantiated => lowering.convert_read_instantiated_call_result(value, result.position),
    };
}

pub fn convert_arguments(
    lowering: auto,
    call: ExprId,
    arguments: []ValueId,
) {
    if (!lowering.file.queries.is_int32_written()) {
        return;
    }
    const hir = lowering.file.hir;
    let site_id: u32 = 0;
    let first_parameter: usize = 0;
    switch (hir.exprAt(call).kind) {
        .Call s => {
            site_id = s;
            first_parameter = 0;
        }
        .New s => {
            site_id = s;
            first_parameter = 0;
        }
        .TaggedTemplate s => {
            site_id = s;
            first_parameter = 1;
        }
        else => { return; }
    }
    const expressions = hir.ids(hir.callAt(site_id).args);
    if (expressions.len + first_parameter != arguments.len) {
        return;
    }
    let arg_slice = arguments[first_parameter..];
    if (callee := lowering.file.queries.only_declaration_called(call)) {
        if (passes_no_int32(lowering.file, callee, 0, arg_slice.len)) {
            return;
        }
    }
    const target_opt = lowering.file.queries.resolved_call(call) catch return;
    if (target_opt == null) return;
    const target = target_opt.?;
    const shape = lowering.file.queries.signature(target.signature);
    const declared_parameters = if (declaration := target.declaration)
        lowering.file.queries.function_signature(declaration).parameters
    else
        shape.parameters;

    let arg_idx: usize = 0;
    while (arg_idx < arg_slice.len) : (arg_idx += 1) {
        const index = first_parameter + arg_idx;
        const expression = expressions[arg_idx];
        const found_opt = find_parameter_int32_position(
            lowering.file,
            shape.parameters,
            declared_parameters,
            index,
        );
        if (found_opt == null) continue;
        const declared = found_opt.?;
        if (callee := target.declaration) {
            const at = hir.exprAt(expression).pos;
            lowering.describe_int32_argument(at, declared, callee, index, expression);
        }
        arg_slice[arg_idx] = lowering.convert_initializer(arg_slice[arg_idx], declared, expression);
    }
}

pub fn convert_argument_list(
    lowering: auto,
    call: ExprId,
    list: ValueId,
    convert_mod: auto,
) {
    if (!lowering.file.queries.is_int32_written()) {
        return;
    }
    const hir = lowering.file.hir;
    let site_id: u32 = 0;
    switch (hir.exprAt(call).kind) {
        .Call s => site_id = s,
        .New s => site_id = s,
        else => { return; }
    }
    const args = hir.ids(hir.callAt(site_id).args);
    let first_spread: usize = 0;
    let spread_expr: ExprId? = null;
    while (first_spread < args.len) : (first_spread += 1) {
        switch (hir.exprAt(args[first_spread]).kind) {
            .Spread => {
                spread_expr = args[first_spread];
                break;
            }
            else => {}
        }
    }
    if (spread_expr == null) return;
    if (callee := lowering.file.queries.only_declaration_called(call)) {
        const count = lowering.file.queries.written_parameters(callee).len;
        if (passes_no_int32(lowering.file, callee, first_spread, count)) {
            return;
        }
    }
    const target_opt = lowering.file.queries.resolved_call(call) catch return;
    if (target_opt == null) return;
    const target = target_opt.?;
    if (target.declaration == null) return;
    const callee = target.declaration.?;
    const parameters = lowering.file.queries.function_signature(callee).parameters;
    const position = hir.exprAt(spread_expr.?).pos;
    let index = first_spread;
    while (index < parameters.len) : (index += 1) {
        const parameter = parameters[index];
        if (parameter.is_rest) {
            return;
        }
        const found_opt = find_int32_position(
            lowering.file,
            parameter.types,
            parameter.types.written,
            parameter.is_optional,
        );
        if (found_opt == null) continue;
        const declared = found_opt.?;
        const call_position = lowering.position();
        lowering.describe_int32_argument(position, declared, callee, index, null);
        lowering.set_position(position);
        * = convert_mod.convert(lowering, list, declared, null);
        lowering.set_position(call_position);
        return;
    }
}
