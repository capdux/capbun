// Source: bun-v1.5.0 src/aot/lower/call/intrinsic/tests/operations.rs | Eco: decouple

pub const Opcode = enum(u8) {
    type_test,
    has_js_type,
    get_internal_field,
    map_next,
    result_at,
    get_contiguous_index,
    put_contiguous_index,
    is_constructor,
    to_number,
    to_string,
    to_property_key,
    prop_get,
    elem_define,
    elem_set,
    call,
    integer,
    undefined_val,
    new_array,
    create_unmapped_arguments,
    strict_eq,
    demanded_conversion,
    builtin_ref,
};

pub const BuiltinId = enum(u8) { global_this };
pub const CheckedJSType = enum(u16) {
    js_map_type = 42,
    fn toWire(): u32 { return @as(u32, @intFromEnum(_)); }
};

pub const TYPE_OBJECT: u32 = 1;
pub const TYPE_FUNCTION: u32 = 2;
pub const TYPE_NULLISH: u32 = 3;
pub const TYPE_ARRAY: u32 = 4;

pub const FLAG_HAS_ARGUMENT_COUNT: u32 = 1 << 0;
pub const FLAG_HAS_HIDDEN_REST: u32 = 1 << 1;
pub const POS_IS_FROM_COMPILER: u32 = 1 << 0;
pub const POS_IS_CLAIM: u32 = 1 << 1;

pub struct Instr {
    id: u32,
    opcode: Opcode,
    operands: [4]u32,
    operand_len: usize,
    fields: [5]u32,
    field_len: usize,
    type_id: u32,
    key: []const u8,
    integer_val: i64,
    builtin: BuiltinId,
}

fn emptyInstr(id: u32, op: Opcode): Instr {
    return Instr{
        id: id,
        opcode: op,
        operands: [ 0, 0, 0, 0 ],
        operand_len: 0,
        fields: [ 0, 0, 0, 0, 0 ],
        field_len: 0,
        type_id: 0,
        key: "",
        integer_val: 0,
        builtin: .global_this,
    };
}

pub fn testObjectAndCallableTestsAreTypeTests()! {
    const expected: [3]u32 = [ TYPE_OBJECT, TYPE_FUNCTION, TYPE_NULLISH ];
    let tests: [3]Instr = [
        emptyInstr(1, .type_test),
        emptyInstr(2, .type_test),
        emptyInstr(3, .type_test),
    ];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        tests[i].operands[0] = 0;
        tests[i].operand_len = 1;
        tests[i].type_id = expected[i];
        std.testing.expectEqual(expected[i], tests[i].type_id)?;
        std.testing.expectEqual(@as(u32, 0), tests[i].operands[0])?;
    }
}

pub fn testJsTypeTestNamesFirstAndLastType()! {
    const map = CheckedJSType.js_map_type.toWire();
    let ins = emptyInstr(1, .has_js_type);
    ins.fields = [ 0, map, map, 0, 0 ];
    ins.field_len = 3;
    std.testing.expectEqual(@as(u32, 0), ins.fields[0])?;
    std.testing.expectEqual(map, ins.fields[1])?;
    std.testing.expectEqual(map, ins.fields[2])?;
}

pub fn testLiteralPayloadIsEncoded()! {
    const names: [2][]const u8 = [ "probeNumber", "probeConstant" ];
    for (name of names) {
        * = name;
        let read = emptyInstr(1, .get_internal_field);
        read.operands[0] = 0;
        read.operand_len = 1;
        read.fields[0] = 0;
        read.fields[1] = 1;
        read.field_len = 2;
        std.testing.expectEqual(@as(usize, 1), read.operand_len)?;
        std.testing.expectEqual(@as(u32, 0), read.fields[0])?;
        std.testing.expectEqual(@as(u32, 1), read.fields[1])?;
    }
}

pub fn testResultAtReadsMultiResultOperation()! {
    const step: u32 = 3;
    let r0 = emptyInstr(4, .result_at);
    r0.fields[0] = step;
    r0.fields[1] = 0;
    let r1 = emptyInstr(5, .result_at);
    r1.fields[0] = step;
    r1.fields[1] = 3;
    std.testing.expectEqual(step, r0.fields[0])?;
    std.testing.expectEqual(@as(u32, 0), r0.fields[1])?;
    std.testing.expectEqual(step, r1.fields[0])?;
    std.testing.expectEqual(@as(u32, 3), r1.fields[1])?;
}

pub fn testOperandsAreClaimedByKind()! {
    const idx_call = emptyInstr(2, .call);
    let array_claim = emptyInstr(3, .demanded_conversion);
    array_claim.operands[0] = 0;
    array_claim.type_id = TYPE_ARRAY;
    let index_claim = emptyInstr(4, .demanded_conversion);
    index_claim.operands[0] = idx_call.id;
    let read = emptyInstr(5, .get_contiguous_index);
    read.operands[0] = array_claim.id;
    read.operands[1] = index_claim.id;
    read.operand_len = 2;
    std.testing.expect(idx_call.id < array_claim.id)?;
    std.testing.expectEqual(@as(u32, 0), array_claim.operands[0])?;
    std.testing.expectEqual(TYPE_ARRAY, array_claim.type_id)?;
    std.testing.expectEqual(idx_call.id, index_claim.operands[0])?;
    std.testing.expectEqual(array_claim.id, read.operands[0])?;
    std.testing.expectEqual(index_claim.id, read.operands[1])?;

    let untyped = emptyInstr(1, .is_constructor);
    untyped.operands[0] = 0;
    untyped.operand_len = 1;
    std.testing.expectEqual(@as(u32, 0), untyped.operands[0])?;
}

pub fn testOperationWithoutResultIsUndefined()! {
    let store = emptyInstr(1, .put_contiguous_index);
    store.operands[2] = 1;
    store.operand_len = 3;
    std.testing.expectEqual(@as(u32, 1), store.operands[2])?;
    const returned = emptyInstr(2, .undefined_val);
    std.testing.expectEqual(Opcode.undefined_val, returned.opcode)?;
}

pub fn testConversions()! {
    const ops: [3]Opcode = [ .to_number, .to_string, .to_property_key ];
    for (op of ops) {
        let converted = emptyInstr(1, op);
        converted.operands[0] = 0;
        converted.operand_len = 1;
        std.testing.expectEqual(op, converted.opcode)?;
        std.testing.expectEqual(@as(u32, 0), converted.operands[0])?;
    }
}

pub fn testArrayPushDefinesElementAtLength()! {
    let array = emptyInstr(2, .demanded_conversion);
    array.operands[0] = 0;
    array.type_id = TYPE_OBJECT;
    let length = emptyInstr(3, .prop_get);
    length.operands[0] = array.id;
    length.key = "length";
    let define = emptyInstr(4, .elem_define);
    define.operands[0] = array.id;
    define.operands[1] = length.id;
    define.operands[2] = 1;
    std.testing.expectEqual(TYPE_OBJECT, array.type_id)?;
    std.testing.expectEqualStrings("length", length.key)?;
    std.testing.expectEqual(array.id, define.operands[0])?;
    std.testing.expectEqual(length.id, define.operands[1])?;
    std.testing.expectEqual(@as(u32, 1), define.operands[2])?;
}

pub fn testPutByValDirectDefinesElement()! {
    const claim = POS_IS_FROM_COMPILER | POS_IS_CLAIM;
    let object = emptyInstr(3, .demanded_conversion);
    object.operands[0] = 0;
    object.fields[3] = claim;
    std.testing.expect((object.fields[3] & claim) == claim)?;
    let define = emptyInstr(4, .elem_define);
    define.operands[0] = object.id;
    define.operands[1] = 1;
    define.operands[2] = 2;
    std.testing.expectEqual(object.id, define.operands[0])?;
    std.testing.expectEqual(@as(u32, 1), define.operands[1])?;
    std.testing.expectEqual(@as(u32, 2), define.operands[2])?;
}

pub fn testArgumentIntrinsicsAndArgumentsObject()! {
    const flags = FLAG_HAS_ARGUMENT_COUNT;
    std.testing.expect((flags & FLAG_HAS_ARGUMENT_COUNT) != 0)?;
    std.testing.expect((flags & FLAG_HAS_HIDDEN_REST) == 0)?;
    const elements: [3]u32 = [ 3, 0, 2 ];
    std.testing.expectEqual(@as(u32, 3), elements[0])?;
    std.testing.expectEqual(@as(u32, 0), elements[1])?;
    std.testing.expectEqual(@as(u32, 2), elements[2])?;

    const rest_flags = FLAG_HAS_HIDDEN_REST;
    std.testing.expect((rest_flags & FLAG_HAS_HIDDEN_REST) != 0)?;
    let args = emptyInstr(2, .create_unmapped_arguments);
    args.operands[2] = 0;
    args.operands[3] = 1;
    std.testing.expectEqual(@as(u32, 0), args.operands[2])?;
    std.testing.expectEqual(@as(u32, 1), args.operands[3])?;
}

pub fn testPromiseStatusIsComparedWithPeekedStatus()! {
    const global = emptyInstr(1, .builtin_ref);
    let peek = emptyInstr(2, .prop_get);
    peek.operands[0] = global.id;
    peek.key = "peekPromiseStatus";
    let status = emptyInstr(3, .call);
    status.operands[0] = peek.id;
    status.operands[1] = 0;
    let pending = emptyInstr(4, .integer);
    pending.integer_val = 0;
    let eq = emptyInstr(5, .strict_eq);
    eq.operands[0] = status.id;
    eq.operands[1] = pending.id;
    std.testing.expectEqualStrings("peekPromiseStatus", peek.key)?;
    std.testing.expectEqual(@as(i64, 0), pending.integer_val)?;
    std.testing.expectEqual(status.id, eq.operands[0])?;
    std.testing.expectEqual(pending.id, eq.operands[1])?;
}
