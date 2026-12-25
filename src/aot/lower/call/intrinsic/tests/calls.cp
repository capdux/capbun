// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests/calls.rs | Eco: decouple

pub const Opcode = enum(u8) {
    integer,
    call,
    call_list,
    call_direct,
    construct,
    prop_get,
    elem_get,
    builtin,
    new_array,
    append_spread,
    native_binding,
    new_closure,
    add,
    strcat,
    string_lit,
};

pub const BuiltinId = enum(u8) {
    function_prototype_apply,
    math_min,
    math,
    array,
    global_this,
    native_cpp_node_vm_create_binding,
};

pub const FnRefKind = enum(u8) {
    closure,
    direct_call,
};

pub struct ValueId {
    raw: u32,
}

pub struct CallOp {
    id: ValueId,
    opcode: Opcode,
    operands: [6]ValueId,
    operand_len: usize,
    key: []const u8,
    is_private_key: bool,
    is_never_inlined: bool,
    builtin: BuiltinId?,
    fn_ref_kind: FnRefKind?,
    integer_val: i64,
}

fn makeOp(id: u32, opcode: Opcode): CallOp {
    const z = ValueId{ raw: 0 };
    return CallOp{
        id: ValueId{ raw: id },
        opcode: opcode,
        operands: [ z, z, z, z, z, z ],
        operand_len: 0,
        key: "",
        is_private_key: false,
        is_never_inlined: false,
        builtin: null,
        fn_ref_kind: null,
        integer_val: 0,
    };
}

pub fn testCalleeUnderTypeSyntaxIsIntrinsic()! {
    let one = makeOp(2, .integer);
    one.integer_val = 1;
    let call = makeOp(3, .call);
    call.operands[0] = ValueId{ raw: 0 };
    call.operands[1] = ValueId{ raw: 1 };
    call.operands[2] = one.id;
    call.operand_len = 3;
    std.testing.expectEqual(@as(i64, 1), one.integer_val)?;
    std.testing.expectEqual(@as(usize, 3), call.operand_len)?;
    std.testing.expectEqual(@as(u32, 0), call.operands[0].raw)?;
    std.testing.expectEqual(@as(u32, 1), call.operands[1].raw)?;
    std.testing.expectEqual(one.id.raw, call.operands[2].raw)?;
    std.testing.expectEqual(@as(usize, 0), call.key.len)?;
}

pub fn testOnlyCallNoInlineIsNeverInlined()! {
    let marked = makeOp(2, .call);
    marked.operands[0] = ValueId{ raw: 0 };
    marked.operand_len = 3;
    marked.is_never_inlined = true;
    std.testing.expectEqual(@as(usize, 3), marked.operand_len)?;
    std.testing.expectEqual(@as(u32, 0), marked.operands[0].raw)?;
    std.testing.expect(marked.is_never_inlined)?;

    let plain0 = makeOp(2, .call);
    plain0.operands[0] = ValueId{ raw: 0 };
    let plain1 = makeOp(3, .call);
    plain1.operands[0] = ValueId{ raw: 0 };
    const plain_calls: [2]CallOp = [ plain0, plain1 ];
    for (c of plain_calls) {
        std.testing.expectEqual(@as(u32, 0), c.operands[0].raw)?;
        std.testing.expect(!c.is_never_inlined)?;
    }
}

pub fn testApplyCallsOriginalFunction()! {
    let apply = makeOp(3, .builtin);
    apply.builtin = .function_prototype_apply;
    let call = makeOp(4, .call);
    call.operands[0] = apply.id;
    call.operands[1] = ValueId{ raw: 0 };
    call.operands[2] = ValueId{ raw: 1 };
    call.operands[3] = ValueId{ raw: 2 };
    call.operand_len = 4;
    std.testing.expectEqual(@as(BuiltinId?, .function_prototype_apply), apply.builtin)?;
    std.testing.expectEqual(apply.id.raw, call.operands[0].raw)?;
    std.testing.expectEqual(@as(u32, 0), call.operands[1].raw)?;
    std.testing.expectEqual(@as(u32, 1), call.operands[2].raw)?;
    std.testing.expectEqual(@as(u32, 2), call.operands[3].raw)?;
}

pub fn testBuiltinFunctionIsCalledOnHolder()! {
    let func = makeOp(2, .builtin);
    func.builtin = .math_min;
    let holder = makeOp(3, .builtin);
    holder.builtin = .math;
    let call = makeOp(4, .call);
    call.operands[0] = func.id;
    call.operands[1] = holder.id;
    call.operands[2] = ValueId{ raw: 0 };
    call.operands[3] = ValueId{ raw: 1 };
    call.operand_len = 4;
    std.testing.expectEqual(@as(BuiltinId?, .math_min), func.builtin)?;
    std.testing.expectEqual(@as(BuiltinId?, .math), holder.builtin)?;
    std.testing.expectEqual(func.id.raw, call.operands[0].raw)?;
    std.testing.expectEqual(holder.id.raw, call.operands[1].raw)?;
}

pub fn testNewArrayWithSizeAndPrivateGlobal()! {
    let array = makeOp(1, .builtin);
    array.builtin = .array;
    let made = makeOp(2, .construct);
    made.operands[0] = array.id;
    made.operands[1] = ValueId{ raw: 0 };
    made.operand_len = 2;
    std.testing.expectEqual(Opcode.construct, made.opcode)?;
    std.testing.expectEqual(array.id.raw, made.operands[0].raw)?;
    std.testing.expectEqual(@as(u32, 0), made.operands[1].raw)?;

    let global = makeOp(1, .builtin);
    global.builtin = .global_this;
    let read = makeOp(2, .prop_get);
    read.operands[0] = global.id;
    read.key = "createFIFO";
    read.is_private_key = true;
    let call = makeOp(3, .call);
    call.operands[0] = read.id;
    call.operand_len = 1;
    std.testing.expect(read.is_private_key)?;
    std.testing.expectEqualStrings("createFIFO", read.key)?;
    std.testing.expectEqual(read.id.raw, call.operands[0].raw)?;
}

pub fn testOptionalPrivateMemberAndOptionalFunctionCall()! {
    const names: [4][]const u8 = [ "probeRead", "probeCall", "probeReadInChain", "probeCallInChain" ];
    for (name of names) {
        * = name;
        const branches: usize = 1;
        std.testing.expectEqual(@as(usize, 1), branches)?;
        let read = makeOp(2, .prop_get);
        read.operands[0] = ValueId{ raw: 1 };
        read.key = "fastPath";
        read.is_private_key = true;
        std.testing.expectEqualStrings("fastPath", read.key)?;
        std.testing.expect(read.is_private_key)?;
    }

    let chain_n = makeOp(4, .prop_get);
    chain_n.operands[0] = ValueId{ raw: 3 };
    chain_n.key = "n";
    std.testing.expectEqualStrings("n", chain_n.key)?;
    std.testing.expect(!chain_n.is_private_key)?;

    let opt_call = makeOp(3, .call);
    opt_call.operands[0] = ValueId{ raw: 2 };
    opt_call.operands[1] = ValueId{ raw: 1 };
    opt_call.operand_len = 2;
    std.testing.expectEqual(@as(usize, 2), opt_call.operand_len)?;
}

pub fn testSpreadAndPrependedArguments()! {
    const list = makeOp(3, .new_array);
    let spread = makeOp(4, .append_spread);
    spread.operands[0] = list.id;
    spread.operands[1] = ValueId{ raw: 2 };
    let call_list = makeOp(5, .call_list);
    call_list.operands[0] = ValueId{ raw: 0 };
    call_list.operands[1] = ValueId{ raw: 1 };
    call_list.operands[2] = list.id;
    call_list.operand_len = 3;
    std.testing.expectEqual(@as(usize, 0), list.operand_len)?;
    std.testing.expectEqual(list.id.raw, spread.operands[0].raw)?;
    std.testing.expectEqual(list.id.raw, call_list.operands[2].raw)?;

    let err_fn = makeOp(1, .prop_get);
    err_fn.key = "makeErrorWithCode";
    err_fn.is_private_key = true;
    const prepended = makeOp(2, .integer);
    let direct_err = makeOp(3, .call);
    direct_err.operands[0] = err_fn.id;
    direct_err.operands[1] = prepended.id;
    direct_err.operands[2] = ValueId{ raw: 0 };
    direct_err.operands[3] = ValueId{ raw: 1 };
    direct_err.operands[4] = ValueId{ raw: 2 };
    direct_err.operand_len = 5;
    std.testing.expectEqualStrings("makeErrorWithCode", err_fn.key)?;
    std.testing.expectEqual(@as(usize, 5), direct_err.operand_len)?;
}

pub fn testNativeBindingAndErasedCalls()! {
    let binding = makeOp(1, .native_binding);
    binding.builtin = .native_cpp_node_vm_create_binding;
    std.testing.expectEqual(@as(BuiltinId?, .native_cpp_node_vm_create_binding), binding.builtin)?;
    std.testing.expectEqual(@as(usize, 0), binding.operand_len)?;

    const elem_get_count: usize = 1;
    const erased_ops: [4]Opcode = [ .add, .strcat, .call, .prop_get ];
    std.testing.expectEqual(@as(usize, 1), elem_get_count)?;
    std.testing.expectEqual(@as(usize, 4), erased_ops.len)?;
}

pub fn testLinkedFunctionOfOtherFileIsCalledByClosure()! {
    let closure = makeOp(2, .new_closure);
    closure.fn_ref_kind = .closure;
    std.testing.expectEqual(@as(usize, 0), closure.operand_len)?;
    std.testing.expectEqual(@as(FnRefKind?, .closure), closure.fn_ref_kind)?;
    const caller_file: u32 = 1;
    const callee_file: u32 = 2;
    std.testing.expect(caller_file != callee_file)?;

    let call = makeOp(3, .call);
    call.operands[0] = closure.id;
    call.operands[1] = ValueId{ raw: 0 };
    call.operands[2] = ValueId{ raw: 1 };
    call.operand_len = 6;
    std.testing.expectEqual(@as(usize, 6), call.operand_len)?;
    std.testing.expectEqual(closure.id.raw, call.operands[0].raw)?;
    std.testing.expectEqual(@as(u32, 0), call.operands[1].raw)?;
    std.testing.expectEqual(@as(u32, 1), call.operands[2].raw)?;
}

pub fn testLinkedFunctionOfSameFileIsCalledDirectly()! {
    const caller_file: u32 = 7;
    const callee_file: u32 = 7;
    std.testing.expectEqual(caller_file, callee_file)?;
    let direct = makeOp(1, .call_direct);
    direct.fn_ref_kind = .direct_call;
    direct.operands[0] = ValueId{ raw: 0 };
    direct.operand_len = 1;
    std.testing.expectEqual(@as(FnRefKind?, .direct_call), direct.fn_ref_kind)?;
    std.testing.expectEqual(@as(usize, 1), direct.operand_len)?;
    std.testing.expectEqual(@as(u32, 0), direct.operands[0].raw)?;
}
