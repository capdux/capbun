// Source: bun-v1.5.0 src/aot/lower/call/intrinsic.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/property_keys.cp";
import ir_types from "../../ir/types.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const BlockId = ir_ids.BlockId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const Opcode = ir_gen.Opcode;
pub const OperandKind = ir_gen.OperandKind;
pub const FunctionFlags = ir_gen.FunctionFlags;
pub const PropertyKey = ir_keys.PropertyKey;
pub const TypeTable = ir_types.TypeTable;
pub const ExprId = u32;

pub enum Misuse { Position, ArgumentCount, ArgumentNotLiteral, UnknownLinkedFunction, UnsupportedConversion, BundleError }
pub struct MisuseError { expr: ExprId, kind: Misuse }
pub union(enum) LoweredValue { Ok: ValueId, Failed: MisuseError }
pub union(enum) LoweredExpr1 { Ok: ExprId, Failed: MisuseError }
pub union(enum) LoweredExpr2 { Ok: [2]ExprId, Failed: MisuseError }
pub union(enum) LoweredExpr3 { Ok: [3]ExprId, Failed: MisuseError }
pub union(enum) LoweredVal1 { Ok: ValueId, Failed: MisuseError }
pub union(enum) LoweredVal2 { Ok: [2]ValueId, Failed: MisuseError }
pub union(enum) LoweredVal3 { Ok: [3]ValueId, Failed: MisuseError }
pub struct IntrinsicCall { call: ExprId, callee: ExprId, arguments: []const ExprId, exit: BlockId?, tail_is_tail: bool, inlining_allowed: bool, inlining_never: bool }
pub struct PrivateMemberResult { function: ValueId, receiver: ValueId?, key: PropertyKeyId?, failed: MisuseError? }

fn is_spread(hir: auto, argument: ExprId): bool { return switch (hir.exprAt(argument).kind) { .Spread => true, else => false }; }
pub fn has_spread(hir: auto, arguments: []const ExprId): bool { for (arg of arguments) { if (is_spread(hir, arg)) return true; } return false; }

pub fn lower_intrinsic_expression(lowering: auto, expression: ExprId, intrinsic: auto, exit: BlockId?, call_mods: auto): ValueId {
    if (exit == null && lowering.file.is_chain_root(expression)) return lowering.lower_intrinsic_in_chain(expression, intrinsic, call_mods);
    return lower_intrinsic_value(lowering, expression, intrinsic, exit, call_mods);
}

pub fn lower_intrinsic_call(allocator: std.mem.Allocator, lowering: auto, call: ExprId, intrinsic: auto, evaluation: auto, call_mods: auto): ValueId! {
    const hir = lowering.file.hir;
    const node = switch (hir.exprAt(call).kind) { .Call c => c, else => unreachable };
    let args = std.array_list.Managed(ExprId).init(allocator);
    defer args.deinit();
    for (a of hir.ids(hir.callAt(node).args)) args.append(a)?;
    const callee = lowering.file.skip_type_syntax(hir.callAt(node).callee);
    const site = IntrinsicCall{ call: call, callee: callee, arguments: args.items, exit: evaluation.chain_exit, tail_is_tail: evaluation.is_tail(), inlining_allowed: true, inlining_never: false };
    const chain = hir.callAt(node).chain;
    let lowered: LoweredValue = undefined;
    if (chain == .Start) { lowered = LoweredValue{ Failed: MisuseError{ expr: call, kind: .Position } }; }
    else if (chain == .No && lowering.file.is_chain_root(callee)) { lowered = LoweredValue{ Failed: MisuseError{ expr: callee, kind: .Position } }; }
    else { lowered = try_lower_intrinsic_call(lowering, site, intrinsic, call_mods); }
    return finish_intrinsic(lowering, lowered);
}

pub fn lower_intrinsic_value(lowering: auto, expression: ExprId, intrinsic: auto, exit: BlockId?, call_mods: auto): ValueId {
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    return finish_intrinsic(lowering, try_lower_intrinsic_value(lowering, expression, intrinsic, exit, call_mods));
}

pub fn lower_intrinsic_argument(lowering: auto, argument: ExprId): LoweredValue {
    if (is_spread(lowering.file.hir, argument)) return LoweredValue{ Failed: MisuseError{ expr: argument, kind: .ArgumentCount } };
    return LoweredValue{ Ok: lowering.lower_expression(argument) };
}

pub fn emit_private_global_get(lowering: auto, name: []const u8): ValueId { return emit_private_global_get_as(lowering, name, true); }
fn emit_private_global_get_as(lowering: auto, name: []const u8, is_free_name: bool): ValueId {
    return lowering.builder.prop_get(lowering.builder.builtin(BuiltinId.GlobalThis, false), engine_private_key(lowering.file, name), is_free_name, false);
}

fn try_lower_intrinsic_value(
    lowering: auto,
    expression: ExprId,
    intrinsic: auto,
    exit: BlockId?,
    call_mods: auto,
): LoweredValue {
    switch (intrinsic) {
        .Builtin id => return LoweredValue{ Ok: lowering.emit_builtin_itself(id) },
        .LinkTimeConstant constant => return LoweredValue{ Ok: lowering.builder.link_time_constant(constant) },
        .NativeBinding id => return LoweredValue{ Ok: lowering.builder.native_binding(id) },
        .Undefined, .Directive, .Erased => return LoweredValue{ Ok: lowering.builder.@"undefined"() },
        .Int value => return LoweredValue{ Ok: lowering.builder.integer(value) },
        .Bool value => return LoweredValue{ Ok: lowering.builder.boolean(value) },
        .Double value => return LoweredValue{ Ok: lowering.builder.double(value) },
        .PrivateGlobal, .ReplaceablePrivateGlobal => {
            const atom = switch (lowering.file.hir.exprAt(expression).kind) {
                .Ident a => a,
                else => return LoweredValue{ Failed: MisuseError{ expr: expression, kind: .Position } },
            };
            const names = lowering.file.inputs.builtin_names;
            const name_id = names.get_private(atom) ?? names.get(atom).?;
            const is_kept = intrinsic == .PrivateGlobal;
            return LoweredValue{ Ok: emit_private_global_get_as(lowering, builtins_table.text_of_name(name_id), is_kept) };
        }
        .PrivateName, .ModulePrivateName, .SymbolKey => {
            const member_res = lower_private_member(lowering, expression, exit, call_mods);
            if (member_res.failed != null) {
                return LoweredValue{ Failed: member_res.failed.? };
            }
            return LoweredValue{ Ok: member_res.function };
        }
        .LinkedFunction linked => {
            const found = call_mods.intrinsic_call.find_linked_function(lowering, expression, linked, call_mods.fn_mod);
            switch (found) {
                .Ok fid => {
                    const empty_caps: [0]ValueId = undefined;
                    return LoweredValue{ Ok: lowering.builder.new_closure(fid, empty_caps[0..0]) };
                }
                .Failed fail => return LoweredValue{ Failed: fail },
            }
        }
        else => return LoweredValue{ Failed: MisuseError{ expr: expression, kind: .Position } },
    }
}

fn lower_private_member(lowering: auto, access: ExprId, exit: BlockId?, call_mods: auto): PrivateMemberResult {
    const hir = lowering.file.hir;
    const member_opt = hir.member_key(access);
    if (member_opt == null) {
        return PrivateMemberResult{
            function: undefined,
            receiver: null,
            key: null,
            failed: MisuseError{ expr: access, kind: .Position },
        };
    }
    const object_expr = member_opt.?[0];
    if (hir.exprAt(object_expr).kind == .Super) {
        const receiver = lowering.get_this();
        const function_val = call_mods.member.lower_member(lowering, access, exit);
        return PrivateMemberResult{
            function: function_val,
            receiver: receiver,
            key: null,
            failed: null,
        };
    }
    const ops = call_mods.member.lower_member_operands(lowering, access, exit);
    const object = ops[0];
    const name = ops[1];
    lowering.set_position(hir.exprAt(access).pos);
    const function_val = lowering.emit_get(object, name);
    return PrivateMemberResult{
        function: function_val,
        receiver: object,
        key: name.key_operands()[1],
        failed: null,
    };
}

fn try_lower_intrinsic_call(
    lowering: auto,
    site: IntrinsicCall,
    intrinsic: auto,
    call_mods: auto,
): LoweredValue {
    switch (intrinsic) {
        .Operation opcode => return lowering.lower_operation(site, opcode, false),
        .HasJSType h => {
            const val_res = lower_named_argument_1(lowering, site);
            const value = switch (val_res) {
                .Ok v => v,
                .Failed fail => return LoweredValue{ Failed: fail },
            };
            return LoweredValue{ Ok: lowering.builder.has_js_type(value, h.first, h.last) };
        }
        .Builtin id => return LoweredValue{ Ok: call_mods.intrinsic_call.lower_builtin_function_call(lowering, site, id, call_mods.callee) },
        .Construct id => {
            const val_res = lower_named_argument_1(lowering, site);
            const argument = switch (val_res) {
                .Ok v => v,
                .Failed fail => return LoweredValue{ Failed: fail },
            };
            const callee = lowering.emit_builtin_itself(id);
            const arg_arr: [1]ValueId = [argument];
            const arguments = call_mods.callee.arguments_values(arg_arr[0..1]);
            return LoweredValue{ Ok: lowering.emit_construct(callee, arguments, null) };
        }
        .IsHolderWithoutAddedNames id => {
            if (site.arguments.len != 0) {
                return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
            }
            return LoweredValue{ Ok: lowering.builder.is_holder_without_added_names(id) };
        }
        .IsNullish => return lower_type_test(lowering, site, TypeTable.NULLISH),
        .IsObject => return lower_type_test(lowering, site, TypeTable.OBJECT),
        .IsCallable => return lower_type_test(lowering, site, TypeTable.FUNCTION),
        .Call c => {
            let next_site = site;
            next_site.inlining_never = c.is_never_inlined;
            next_site.inlining_allowed = !c.is_never_inlined;
            return call_mods.intrinsic_call.lower_function_call(lowering, next_site, call_mods.callee);
        }
        .Apply => return call_mods.intrinsic_call.lower_function_apply(lowering, site, call_mods.callee),
        .ArrayPush => return lower_array_push(lowering, site),
        .PutByValDirect p => {
            if (p.private_key) {
                return lower_private_define(lowering, site);
            }
            const args_res = lower_named_argument_3(lowering, site);
            const vals = switch (args_res) {
                .Ok v => v,
                .Failed fail => return LoweredValue{ Failed: fail },
            };
            const obj = lowering.claim_operand_kind(vals[0], OperandKind.Object);
            lowering.emit_define(obj, lowering.computed_property_name(vals[1]), vals[2]);
            return LoweredValue{ Ok: vals[2] };
        }
        .GetOwnProperty g => return lowering.lower_operation(site, Opcode.GetOwnProperty, g.private_key),
        .ArgumentCount => {
            if (site.arguments.len != 0) {
                return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
            }
            if (count := lowering.builder.argument_count()) {
                return LoweredValue{ Ok: count };
            }
            return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .Position } };
        }
        .Argument => return lower_argument_read(lowering, site, call_mods.parameters),
        .PrivateName, .ModulePrivateName, .SymbolKey => {
            const member_res = lower_private_member(lowering, site.callee, site.exit, call_mods);
            if (member_res.failed != null) {
                return LoweredValue{ Failed: member_res.failed.? };
            }
            const callee = call_mods.callee.make_callee(member_res.function, member_res.receiver, member_res.key, null);
            return LoweredValue{ Ok: call_mods.intrinsic_call.lower_call_with_rest(lowering, site, callee, site.arguments) };
        }
        .LinkedFunction linked => return call_mods.intrinsic_call.lower_linked_function_call(lowering, site, linked, call_mods.callee, call_mods.fn_mod),
        .PrependArgument pa => return LoweredValue{ Ok: call_mods.intrinsic_call.lower_prepended_argument_call(lowering, site, pa.callee, pa.argument, call_mods.intrinsic, call_mods.callee) },
        .HasPromiseStatus status => return call_mods.intrinsic_call.lower_promise_status_test(lowering, site, status, call_mods.intrinsic, call_mods.call),
        .Conversion conv => return call_mods.intrinsic_call.lower_conversion(lowering, site, conv, call_mods.intrinsic),
        .Throw kind => return call_mods.intrinsic_call.lower_throw(lowering, site, kind, call_mods.intrinsic, call_mods.expr, call_mods.callee),
        .IfAbruptCloseIterator => return call_mods.intrinsic_call.lower_if_abrupt_close_iterator(lowering, site, call_mods.intrinsic, call_mods.call),
        .IteratorGenericClose => return call_mods.intrinsic_call.lower_iterator_generic_close(lowering, site, call_mods.intrinsic, call_mods.call),
        .IteratorGenericNext => return call_mods.intrinsic_call.lower_iterator_generic_next(lowering, site, call_mods.intrinsic, call_mods.call),
        .Erased => return LoweredValue{ Ok: lowering.builder.@"undefined"() },
        .Directive, .NativeCall => return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .Position } },
        .BundleError => return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .BundleError } },
        else => {
            const function_val = lower_intrinsic_value(lowering, site.callee, intrinsic, site.exit, call_mods);
            const callee = call_mods.callee.without_key(function_val, null, null);
            return LoweredValue{ Ok: call_mods.intrinsic_call.lower_call_with_rest(lowering, site, callee, site.arguments) };
        }
    }
}

fn lower_type_test(lowering: auto, site: IntrinsicCall, tested: TypeId): LoweredValue {
    const val_res = lower_named_argument_1(lowering, site);
    const value = switch (val_res) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    return LoweredValue{ Ok: lowering.builder.type_test(value, tested) };
}

fn lower_array_push(lowering: auto, site: IntrinsicCall): LoweredValue {
    const vals_res = lower_named_argument_2(lowering, site);
    const vals = switch (vals_res) {
        .Ok v => v,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const array = lowering.claim_operand_kind(vals[0], OperandKind.Object);
    const length_key = lowering.constant_property_name(lowering.file.atom_key(lowering.file.known_length()));
    const index = lowering.emit_get(array, length_key);
    lowering.emit_define(array, lowering.computed_property_name(index), vals[1]);
    return LoweredValue{ Ok: vals[1] };
}

fn lower_private_define(lowering: auto, site: IntrinsicCall): LoweredValue {
    const hir = lowering.file.hir;
    const args_res = get_named_argument_3(lowering.file, site);
    const args = switch (args_res) {
        .Ok a => a,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const text_atom = switch (hir.exprAt(args[1]).kind) {
        .String t => t,
        else => return LoweredValue{ Failed: MisuseError{ expr: args[1], kind: .ArgumentNotLiteral } },
    };
    const obj_raw = lowering.lower_expression(args[0]);
    const value = lowering.lower_expression(args[2]);
    lowering.set_position(hir.exprAt(site.call).pos);
    const obj = lowering.claim_operand_kind(obj_raw, OperandKind.Object);
    const key = engine_private_key(lowering.file, lowering.file.queries.atom_bytes(text_atom));
    lowering.builder.prop_define(obj, key, value);
    return LoweredValue{ Ok: value };
}

fn lower_argument_read(lowering: auto, site: IntrinsicCall, params_mod: auto): LoweredValue {
    const hir = lowering.file.hir;
    const arg_res = get_named_argument_1(lowering.file, site);
    const argument = switch (arg_res) {
        .Ok a => a,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    const call_id = switch (hir.exprAt(site.call).kind) {
        .Call c => c,
        else => return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .Position } },
    };
    const pos_opt = params_mod.literal_argument_position(hir, hir.callAt(call_id));
    if (pos_opt == null) {
        return LoweredValue{ Failed: MisuseError{ expr: argument, kind: .ArgumentNotLiteral } };
    }
    const position = pos_opt.?;
    const func_ir = lowering.builder.function();
    const has_rest = func_ir.flags.contains_has_rest_parameter();
    const positional = func_ir.parameters.len - @as(usize, if (has_rest) 1 else 0);
    if (@as(usize, position) >= positional) {
        return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .Position } };
    }
    return LoweredValue{ Ok: lowering.builder.parameter(position) };
}

fn finish_intrinsic(lowering: auto, lowered: LoweredValue): ValueId {
    const misused = switch (lowered) {
        .Ok value => return value,
        .Failed m => m,
    };
    const message: []const u8 = switch (misused.kind) {
        .Position => "intrinsic is not valid in this position",
        .ArgumentCount => "wrong number of arguments to intrinsic",
        .ArgumentNotLiteral => "intrinsic argument must be a literal",
        .UnknownLinkedFunction => "the function of this name is not marked $linkTimeConstant",
        .UnsupportedConversion => "no operation converts this way",
        .BundleError => "$bundleError is reachable",
    };
    const span = lowering.file.span_of_expr(misused.expr);
    const msgs: [1][]const u8 = [message];
    lowering.file.diagnostics.report_invalid_runtime(span, msgs[0..1]);
    return lowering.builder.@"undefined"();
}

pub fn get_named_argument_1(file: auto, site: IntrinsicCall): LoweredExpr1 {
    if (site.arguments.len != 1 || has_spread(file.hir, site.arguments)) {
        return LoweredExpr1{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
    }
    return LoweredExpr1{ Ok: site.arguments[0] };
}

pub fn get_named_argument_2(file: auto, site: IntrinsicCall): LoweredExpr2 {
    if (site.arguments.len != 2 || has_spread(file.hir, site.arguments)) {
        return LoweredExpr2{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
    }
    const out: [2]ExprId = [site.arguments[0], site.arguments[1]];
    return LoweredExpr2{ Ok: out };
}

pub fn get_named_argument_3(file: auto, site: IntrinsicCall): LoweredExpr3 {
    if (site.arguments.len != 3 || has_spread(file.hir, site.arguments)) {
        return LoweredExpr3{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
    }
    const out: [3]ExprId = [site.arguments[0], site.arguments[1], site.arguments[2]];
    return LoweredExpr3{ Ok: out };
}

pub fn lower_named_argument_1(lowering: auto, site: IntrinsicCall): LoweredVal1 {
    const arg = switch (get_named_argument_1(lowering.file, site)) {
        .Ok a => a,
        .Failed fail => return LoweredVal1{ Failed: fail },
    };
    const v = lowering.lower_expression(arg);
    lowering.set_position(lowering.file.hir.exprAt(site.call).pos);
    return LoweredVal1{ Ok: v };
}

pub fn lower_named_argument_2(lowering: auto, site: IntrinsicCall): LoweredVal2 {
    const args = switch (get_named_argument_2(lowering.file, site)) {
        .Ok a => a,
        .Failed fail => return LoweredVal2{ Failed: fail },
    };
    const out: [2]ValueId = [lowering.lower_expression(args[0]), lowering.lower_expression(args[1])];
    lowering.set_position(lowering.file.hir.exprAt(site.call).pos);
    return LoweredVal2{ Ok: out };
}

pub fn lower_named_argument_3(lowering: auto, site: IntrinsicCall): LoweredVal3 {
    const args = switch (get_named_argument_3(lowering.file, site)) {
        .Ok a => a,
        .Failed fail => return LoweredVal3{ Failed: fail },
    };
    const out: [3]ValueId = [
        lowering.lower_expression(args[0]),
        lowering.lower_expression(args[1]),
        lowering.lower_expression(args[2]),
    ];
    lowering.set_position(lowering.file.hir.exprAt(site.call).pos);
    return LoweredVal3{ Ok: out };
}

pub fn engine_private_key(file: auto, text: []const u8): PropertyKeyId {
    const interned = file.intern_bytes(text);
    const key = PropertyKey.from_engine_private_name(interned);
    return file.fragment.property_keys.intern(key);
}
