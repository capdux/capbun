// Source: bun-v1.5.0 src/aot/lower/call/intrinsic_operation.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_types from "../../ir/types.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const EntryField = ir_gen.EntryField;
pub const IllTypedCause = ir_gen.IllTypedCause;
pub const MAX_TRACKED_INTEGER = ir_gen.MAX_TRACKED_INTEGER;
pub const OperandKind = ir_gen.OperandKind;
pub const PayloadKind = ir_gen.PayloadKind;
pub const Opcode = ir_gen.Opcode;
pub const ABSENT_WORD = ir_ids.ABSENT_WORD;
pub const TypeId = ir_ids.TypeId;
pub const ValueId = ir_ids.ValueId;
pub const Type = ir_types.Type;
pub const TypeTable = ir_types.TypeTable;
pub const Primitives = ir_types.Primitives;
pub const ExprId = u32;
pub const Atom = u32;

const MAX_SAFE_INTEGER: f64 = 9007199254740991.0;

pub enum MisuseKind {
    Position,
    ArgumentNotLiteral,
    ArgumentCount,
}

pub struct MisuseError {
    expr: ExprId,
    kind: MisuseKind,
}

pub union(enum) LoweredValue {
    Ok: ValueId,
    Failed: MisuseError,
}

union(enum) FieldValue {
    Operand: struct { value: ValueId, kind: OperandKind },
    Absent,
    Words: struct { bits: u64, count: u32 },
}

struct FieldValueBuf {
    items: [16]FieldValue,
    len: usize,

    fn push(*_, item: FieldValue) {
        if (_.len < _.items.len) {
            _.items[_.len] = item;
            _.len += 1;
        }
    }

    fn slice(): []const FieldValue {
        return _.items[0.._.len];
    }
}

union(enum) LoweredFields {
    Ok: FieldValueBuf,
    Failed: MisuseError,
}

pub fn lower_operation(func: auto, site: auto, opcode: Opcode, private_key: bool): LoweredValue {
    const fields_opt = opcode.simple_fields();
    if (fields_opt == null) {
        return LoweredValue{ Failed: MisuseError{ expr: site.call, kind: .Position } };
    }
    const lowered = lower_field_values(func, site, fields_opt.?, private_key);
    const values = switch (lowered) {
        .Ok buf => buf,
        .Failed fail => return LoweredValue{ Failed: fail },
    };
    func.set_position(func.file.hir.exprAt(site.call).pos);
    let words: [32]u32 = undefined;
    let word_len: usize = 0;
    for (val of values.slice()) {
        switch (val) {
            .Operand info => {
                words[word_len] = claim_operand_kind(func, info.value, info.kind).to_word();
                word_len += 1;
            }
            .Absent => {
                words[word_len] = ABSENT_WORD;
                word_len += 1;
            }
            .Words info => {
                const lo = u32(info.bits & 0xFFFF_FFFF);
                const hi = u32((info.bits >> 32) & 0xFFFF_FFFF);
                if (info.count >= 1) {
                    words[word_len] = lo;
                    word_len += 1;
                }
                if (info.count >= 2) {
                    words[word_len] = hi;
                    word_len += 1;
                }
            }
        }
    }
    const emitted = func.builder.emit(opcode, words[0..word_len]);
    if (opcode.has_result()) {
        return LoweredValue{ Ok: emitted };
    }
    return LoweredValue{ Ok: func.builder.emit_undefined() };
}

fn lower_field_values(func: auto, site: auto, fields: []const EntryField, private_key: bool): LoweredFields {
    let values = FieldValueBuf{ items: undefined, len: 0 };
    let arg_idx: usize = 0;
    for (field of fields) {
        const has_arg = arg_idx < site.arguments.len;
        if (has_arg) {
            const argument = site.arguments[arg_idx];
            arg_idx += 1;
            switch (field) {
                .Operand info => {
                    const lowered_arg = func.lower_intrinsic_argument(argument);
                    switch (lowered_arg) {
                        .Ok val => values.push(FieldValue{ Operand: .{ value: val, kind: info.kind } }),
                        .Failed fail => return LoweredFields{ Failed: fail },
                    }
                }
                .Payload info => {
                    const bits_opt = payload_bits(func, info.kind, private_key, argument);
                    if (bits_opt == null) {
                        return LoweredFields{ Failed: MisuseError{ expr: argument, kind: .ArgumentNotLiteral } };
                    }
                    values.push(FieldValue{ Words: .{ bits: bits_opt.?, count: info.kind.words() } });
                }
            }
        } else {
            const is_opt = switch (field) {
                .Operand info => info.is_optional,
                .Payload info => info.is_optional,
            };
            if (!is_opt) {
                return LoweredFields{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
            }
            values.push(FieldValue.Absent);
        }
    }
    if (arg_idx < site.arguments.len) {
        return LoweredFields{ Failed: MisuseError{ expr: site.call, kind: .ArgumentCount } };
    }
    return LoweredFields{ Ok: values };
}

fn payload_bits(func: auto, kind: PayloadKind, private_key: bool, argument: ExprId): u64? {
    return switch (kind) {
        .String => {
            const text = find_string_literal(func.file, argument);
            if (text == null) return null;
            return u64(func.file.intern_atom(text.?).to_word());
        }
        .PropertyKey => {
            const text = find_string_literal(func.file, argument);
            if (text == null) return null;
            const key = if (!private_key)
                func.file.atom_key(text.?)
            else
                func.file.engine_private_key(func.file.queries.atom_bytes(text.?));
            return u64(key.to_word());
        }
        .UInt32, .Enum, .Flags, .External => {
            const raw = constant_integer(func.file, argument);
            if (raw == null) return null;
            const val = raw.?;
            if (val < 0 || val > 0xFFFF_FFFF) return null;
            const word = u32(val);
            if (word == ABSENT_WORD) return null;
            return u64(word);
        }
        .Bool => {
            const b = constant_boolean(func.file, argument);
            if (b == null) return null;
            return if (b.?) 1 else 0;
        }
        .Int64 => {
            const val = constant_integer(func.file, argument);
            if (val == null) return null;
            return @as(u64, @bitCast(val.?));
        }
        .Double => {
            const num = constant_number(func.file, argument);
            if (num == null) return null;
            return @as(u64, @bitCast(num.?));
        }
        else => null,
    };
}

pub fn claim_operand_kind(func: auto, value: ValueId, kind: OperandKind): ValueId {
    const required = operand_kind_type(*func.file.fragment.types, kind);
    if (required == null) return value;
    const position = DeclaredType.claimed(required.?);
    return func.builder.convert(value, position, IllTypedCause.None);
}

fn find_string_literal(file: auto, literal: ExprId): Atom? {
    return switch (file.hir.exprAt(literal).kind) {
        .String text => text,
        else => null,
    };
}

fn constant_number(file: auto, expression: ExprId): f64? {
    const found = file.find_constant(expression);
    if (found == null) return null;
    return switch (found.?) {
        .Number number => number,
        else => null,
    };
}

fn constant_integer(file: auto, expression: ExprId): i64? {
    const inner = file.skip_type_syntax(expression);
    if (resolved := file.builtins.of_expr(inner)) {
        switch (resolved) {
            .Intrinsic intr => switch (intr) {
                .Int val => return val,
                else => {}
            },
            else => {}
        }
    }
    const num_opt = constant_number(file, expression);
    if (num_opt == null) return null;
    const number = num_opt.?;
    const abs_num = if (number < 0.0) -number else number;
    if (@trunc(number) == number && abs_num <= MAX_SAFE_INTEGER) {
        return @as(i64, @intFromFloat(number));
    }
    return null;
}

fn constant_boolean(file: auto, expression: ExprId): bool? {
    const inner = file.skip_type_syntax(expression);
    if (resolved := file.builtins.of_expr(inner)) {
        switch (resolved) {
            .Intrinsic intr => switch (intr) {
                .Bool val => return val,
                else => {}
            },
            else => {}
        }
    }
    const found = file.find_constant(expression);
    if (found == null) return null;
    return switch (found.?) {
        .Boolean val => val,
        else => null,
    };
}

pub fn operand_kind_type(types: *TypeTable, kind: OperandKind): TypeId? {
    return switch (kind) {
        .Boolean => TypeTable.BOOLEAN,
        .Integer => types.intern(Type.integers(-MAX_TRACKED_INTEGER, MAX_TRACKED_INTEGER)),
        .Number => TypeTable.NUMBER,
        .String => TypeTable.STRING,
        .PropertyKey => types.union_types(TypeTable.STRING, TypeTable.SYMBOL),
        .Object => TypeTable.OBJECT,
        .Callable => TypeTable.FUNCTION,
        .Array => TypeTable.ARRAY,
        else => null,
    };
}
