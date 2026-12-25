// Source: bun-v1.5.0 src/aot/lower/call/intrinsic_call.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";

pub const BlockId = ir_ids.BlockId;
pub const FunctionId = ir_ids.FunctionId;
pub const ValueId = ir_ids.ValueId;
pub const IteratorCompletion = ir_gen.IteratorCompletion;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const BuiltinId = builtins_id.BuiltinId;
pub const BuiltinName = builtins_id.BuiltinName;
pub const RuntimeFunction = builtins_id.RuntimeFunction;
pub const Conversion = builtins_table.Conversion;
pub const ErrorKind = builtins_table.ErrorKind;
pub const ExprId = u32;

pub enum PromiseStatus { Pending, Fulfilled, Rejected }
pub enum MisuseKind { Position, ArgumentNotLiteral, ArgumentCount, UnsupportedConversion, UnknownLinkedFunction }
pub struct MisuseError { expr: ExprId, kind: MisuseKind }
pub union(enum) LoweredValue { Ok: ValueId, Failed: MisuseError }
pub union(enum) LoweredFunction { Ok: FunctionId, Failed: MisuseError }

pub struct SmallValueBuf {
    items: [16]ValueId,
    len: usize,

    static fn init(): SmallValueBuf { return SmallValueBuf{ items: undefined, len: 0 }; }
    fn push(*_, val: ValueId) {
        if (_.len < _.items.len) { _.items[_.len] = val; _.len += 1; }
    }
    fn slice(): []const ValueId { return _.items[0.._.len]; }
}

fn position_of_call(func: auto, site: auto): u32 { return func.file.hir.exprAt(site.call).pos; }

pub fn lower_call_with_rest(func: auto, site: auto, callee: auto, rest: []const ExprId): ValueId {
    const arguments = func.lower_argument_slice(rest);
    func.set_position(position_of_call(func, site));
    return func.emit_call_at(callee, arguments, site.options);
}

fn lower_call_with_this(func: auto, site: auto, function_val: ValueId, arguments: []const ExprId, callee_mod: auto): LoweredValue {
    let receiver: ValueId? = null;
    let rest: []const ExprId = arguments;
    if (arguments.len > 0) {
        switch (func.lower_intrinsic_argument(arguments[0])) {
            .Ok v => { receiver = v; rest = arguments[1..]; }
            .Failed fail => return LoweredValue{ Failed: fail },
        }
    }
    const callee = callee_mod.without_key(function_val, receiver, null);
    return LoweredValue{ Ok: lower_call_with_rest(func, site, callee, rest) };
}

pub fn lower_function_call(func: auto, site: auto, callee_mod: auto): LoweredValue {
    if (member := func.file.hir.member_key(site.callee)) {
        const function_val = func.lower_member_base(site.callee, member[0], site.exit);
        return lower_call_with_this(func, site, function_val, site.arguments, callee_mod);
    }
    if (site.arguments.len == 0) return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
    const function_val = switch (func.lower_intrinsic_argument(site.arguments[0])) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    return lower_call_with_this(func, site, function_val, site.arguments[1..], callee_mod);
}

pub fn lower_function_apply(func: auto, site: auto, callee_mod: auto): LoweredValue {
    const member_opt = func.file.hir.member_key(site.callee);
    if (member_opt == null) return LoweredValue{ Failed: MisuseError{ expr: site.callee, kind: .Position } };
    const function_val = func.lower_member_base(site.callee, member_opt.?[0], site.exit);
    const apply_fn = func.emit_builtin_itself(BuiltinId.FunctionPrototypeApply);
    const callee = callee_mod.without_key(apply_fn, function_val, null);
    let updated_site = site;
    updated_site.options.inlining = .InPlace;
    return LoweredValue{ Ok: lower_call_with_rest(func, updated_site, callee, updated_site.arguments) };
}

pub fn lower_builtin_function_call(func: auto, site: auto, builtin_id: BuiltinId, callee_mod: auto): ValueId {
    const function_val = func.emit_builtin_itself(builtin_id);
    let receiver: ValueId? = null;
    if (h := builtins_table.entry(builtin_id).holder) { receiver = func.emit_builtin_itself(h); }
    const callee = callee_mod.without_key(function_val, receiver, null);
    return lower_call_with_rest(func, site, callee, site.arguments);
}

pub fn lower_linked_function_call(func: auto, site: auto, linked: RuntimeFunction, callee_mod: auto, fn_mod: auto): LoweredValue {
    const target_fn = switch (find_linked_function(func, site.callee, linked, fn_mod)) {
        .Ok fid => fid,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const arguments = func.lower_argument_slice(site.arguments);
    func.set_position(position_of_call(func, site));
    const is_declared_here = func.file.function_key(target_fn).home_file() == func.file.file;
    switch (arguments) {
        .Values values => {
            if (is_declared_here) {
                const entry_args = fn_mod.make_entry_arguments(null, null, values);
                const call_val = func.emit_direct_call(target_fn, entry_args);
                return LoweredValue{ Ok: func.return_call_in_tail_position(call_val, site.options.tail) };
            }
            const empty_caps: [0]ValueId = undefined;
            const closure = func.builder.new_closure(target_fn, empty_caps[0..0]);
            return LoweredValue{ Ok: func.emit_call_at(callee_mod.without_key(closure, null, null), arguments, site.options) };
        }
        .List => {
            const empty_caps: [0]ValueId = undefined;
            const closure = func.builder.new_closure(target_fn, empty_caps[0..0]);
            return LoweredValue{ Ok: func.emit_call_at(callee_mod.without_key(closure, null, null), arguments, site.options) };
        }
    }
}

pub fn lower_prepended_argument_call(func: auto, site: auto, callee_name: BuiltinName, argument: u32, intrinsic_mod: auto, callee_mod: auto): ValueId {
    const hir = func.file.hir;
    const position = position_of_call(func, site);
    const function_val = func.emit_private_global_get(builtins_table.text_of_name(callee_name));
    const prepended = func.builder.integer(@as(i64, @intCast(argument)));
    const callee = callee_mod.without_key(function_val, null, null);
    if (intrinsic_mod.has_spread(hir, site.arguments)) {
        const prefix: [1]ValueId = [prepended];
        const list = func.lower_argument_list(prefix[0..1], site.arguments, position);
        func.set_position(position);
        return func.emit_call_at(callee, callee_mod.arguments_list(list), site.options);
    }
    let values = SmallValueBuf.init();
    values.push(prepended);
    for (arg_expr of site.arguments) values.push(func.lower_expression(arg_expr));
    func.set_position(position);
    return func.emit_call_at(callee, callee_mod.arguments_values(values.slice()), site.options);
}

pub fn lower_promise_status_test(func: auto, site: auto, status: PromiseStatus, intrinsic_mod: auto, call_mod: auto): LoweredValue {
    const expected_int: i64 = switch (status) { .Pending => 0, .Fulfilled => 1, .Rejected => 2 };
    const function_val = func.emit_private_global_get("peekPromiseStatus");
    const promise_val = switch (intrinsic_mod.lower_named_argument_1(func, site)) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const call_args: [1]ValueId = [promise_val];
    const actual = call_mod.emit_call(func, function_val, null, call_args[0..1]);
    return LoweredValue{ Ok: func.builder.strict_eq(actual, func.builder.integer(expected_int)) };
}

pub fn lower_conversion(func: auto, site: auto, conversion: Conversion, intrinsic_mod: auto): LoweredValue {
    const value = switch (intrinsic_mod.lower_named_argument_1(func, site)) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    switch (conversion) {
        .ToBoolean => return LoweredValue{ Ok: func.builder.to_boolean(value) },
        .ToNumber => return LoweredValue{ Ok: func.builder.to_number(value) },
        .ToNumeric => return LoweredValue{ Ok: func.builder.to_numeric(value) },
        .ToString => return LoweredValue{ Ok: func.builder.to_string(value) },
        .ToPropertyKey => return LoweredValue{ Ok: func.builder.to_property_key(value) },
        .ToObject => return LoweredValue{ Ok: func.builder.to_object(value, null) },
        .ToLength => return LoweredValue{ Ok: func.builder.to_length(value) },
        .ToInt32 => return LoweredValue{ Ok: func.builder.bit_or(value, func.builder.integer(0)) },
        .ToUint32 => return LoweredValue{ Ok: func.builder.ur_shift(value, func.builder.integer(0)) },
        else => return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .UnsupportedConversion } },
    }
}

pub fn emit_iterator_object_close(
    func: auto,
    iterator: ValueId,
    completion: IteratorCompletion,
    call_mod: auto,
) {
    const closed = func.create_block();
    switch (completion) {
        .Normal => {
            const result = emit_return_method_call(func, iterator, closed, call_mod);
            func.builder.require_object(result, RuntimeErrorKind.IteratorResultNotObject);
        }
        .Throw => {
            const handler = func.begin_handler();
            * = emit_return_method_call(func, iterator, closed, call_mod);
            func.end_handler(handler);
            func.jump(closed);
            func.continue_in(handler.block());
            * = func.builder.catch_value();
        }
    }
    func.jump(closed);
    func.continue_in(closed);
}

fn emit_return_method_call(
    func: auto,
    iterator: ValueId,
    if_absent: BlockId,
    call_mod: auto,
): ValueId {
    const text = func.file.intern_bytes("return");
    const key = func.file.text_key(text);
    const method_raw = func.emit_get(iterator, func.constant_property_name(key));
    const method = func.branch_if_nullish(method_raw, if_absent);
    const empty_args: [0]ValueId = undefined;
    return call_mod.emit_call(func, method, iterator, empty_args[0..0]);
}

pub fn find_linked_function(
    lowering: auto,
    identifier: ExprId,
    linked: RuntimeFunction,
    fn_mod: auto,
): LoweredFunction {
    const found_opt = lowering.file.inputs.library_functions.find(linked);
    if (found_opt == null) {
        return LoweredFunction{ Failed: MisuseError{ expr: identifier, kind: .UnknownLinkedFunction } };
    }
    const target = found_opt.?;
    if (target.file == lowering.file.file) {
        return LoweredFunction{ Ok: fn_mod.declare_source_function(lowering.file, target.function, null) };
    }
    const key = lowering.file.source_function_key(target);
    return LoweredFunction{ Ok: lowering.file.reference_function(key) };
}

pub fn lower_throw(
    lowering: auto,
    site: auto,
    kind: ErrorKind,
    intrinsic_mod: auto,
    expr_mod: auto,
    callee_mod: auto,
): LoweredValue {
    const arg_res = intrinsic_mod.get_named_argument_1(lowering.file, site);
    const argument = switch (arg_res) {
        .Ok a => a,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const position = lowering.file.hir.exprAt(site.call).pos;
    const error_kind: ir_gen.ErrorKind = switch (kind) {
        .TypeError => ir_gen.ErrorKind.TypeError,
        .RangeError => ir_gen.ErrorKind.RangeError,
    };
    const ctor_id: BuiltinId = switch (kind) {
        .TypeError => BuiltinId.TypeError,
        .RangeError => BuiltinId.RangeError,
    };
    let handled_string = false;
    if (constant := expr_mod.find_constant(lowering.file, argument)) {
        switch (constant) {
            .String text => {
                const message = lowering.file.intern_atom(text);
                lowering.set_position(position);
                lowering.builder.throw_new_error(error_kind, message);
                lowering.builder.unreachable_op();
                lowering.begin_unreachable_block();
                handled_string = true;
            }
            else => {}
        }
    }
    if (!handled_string) {
        const message = lowering.lower_expression(argument);
        lowering.set_position(position);
        const ctor = lowering.emit_builtin_itself(ctor_id);
        const msg_arr: [1]ValueId = [message];
        const arguments = callee_mod.arguments_values(msg_arr[0..1]);
        const error_obj = lowering.emit_construct(ctor, arguments, null);
        lowering.emit_throw(error_obj);
    }
    return LoweredValue{ Ok: lowering.builder.@"undefined"() };
}

pub fn lower_if_abrupt_close_iterator(
    lowering: auto,
    site: auto,
    intrinsic_mod: auto,
    call_mod: auto,
): LoweredValue {
    const args_res = intrinsic_mod.get_named_argument_2(lowering.file, site);
    const pair = switch (args_res) {
        .Ok p => p,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const position = lowering.file.hir.exprAt(site.call).pos;
    const iterator = lowering.lower_expression(pair[0]);
    const after = lowering.create_block();

    lowering.begin_cleanup(.Cleanup);
    lowering.lower_expression_for_effect(pair[1]);
    lowering.jump(after);

    lowering.set_position(position);
    lowering.end_cleanup_keeping_exception_with_iterator(iterator, call_mod);
    lowering.continue_in(after);
    return LoweredValue{ Ok: lowering.builder.@"undefined"() };
}

pub fn lower_iterator_generic_close(
    lowering: auto,
    site: auto,
    intrinsic_mod: auto,
    call_mod: auto,
): LoweredValue {
    const arg_res = intrinsic_mod.lower_named_argument_1(lowering, site);
    const iterator = switch (arg_res) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    emit_iterator_object_close(lowering, iterator, IteratorCompletion.Normal, call_mod);
    return LoweredValue{ Ok: lowering.builder.@"undefined"() };
}

pub fn lower_iterator_generic_next(
    lowering: auto,
    site: auto,
    intrinsic_mod: auto,
    call_mod: auto,
): LoweredValue {
    const args_res = intrinsic_mod.lower_named_argument_2(lowering, site);
    const pair = switch (args_res) {
        .Ok p => p,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const next_method = pair[0];
    const iterator = pair[1];
    const empty_args: [0]ValueId = undefined;
    const result = call_mod.emit_call(lowering, next_method, iterator, empty_args[0..0]);
    return LoweredValue{ Ok: lowering.builder.require_object(result, RuntimeErrorKind.IteratorResultNotObject) };
}
