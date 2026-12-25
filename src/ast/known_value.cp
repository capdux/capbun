// Source: bun-v1.5.0 src/ast/known_value.rs | Eco: decouple
//! What is known about the value of an expression before it runs.
//! Nothing here mutates its input, so it can be called after the parser has finished.

pub struct Loc { start: i32 = -1, static const EMPTY: Loc = Loc{ start: -1 }; }
pub struct Ref { inner_index: u32 = 0, source_index: u32 = 0, fn eql(other: Ref): bool { return _.inner_index == other.inner_index && _.source_index == other.source_index; } }

pub struct StackCheck {
    depth: u32 = 0,
    limit: u32 = 1024,
    fn isSafeToRecurse(): bool { return _.depth < _.limit; }
    fn next(): StackCheck { return StackCheck{ depth: _.depth + 1, limit: _.limit }; }
}

pub enum OpCode {
    un_void, un_typeof, un_not, un_neg, un_pos, un_cpl, un_other,
    bin_comma, bin_assign, bin_logical_and, bin_logical_or, bin_nullish_coalescing,
    bin_logical_and_assign, bin_logical_or_assign, bin_nullish_coalescing_assign,
    bin_strict_eq, bin_strict_ne, bin_loose_eq, bin_loose_ne,
    bin_lt, bin_gt, bin_le, bin_ge,
    bin_add, bin_sub, bin_mul, bin_div, bin_rem, bin_pow,
    bin_shl, bin_shr, bin_ushr, bin_bitwise_and, bin_bitwise_or, bin_bitwise_xor, bin_other,
}

pub enum PrimitiveType { unknown, mixed, null_val, undefined_val, boolean, number, string_val, bigint }
pub enum SpecialKind { module_exports, resolved_specifier_string, inlined_macro_result, hot_data, hot_accept, hot_accept_visited, hot_enabled, hot_disabled }

pub struct Known {
    value: bool,
    could_have_side_effects: bool,

    static fn constant(value: bool): Known { return Known{ value: value, could_have_side_effects: false }; }
    static fn withSideEffects(value: bool): Known { return Known{ value: value, could_have_side_effects: true }; }
    fn withoutSideEffects(): bool? { return if (!_.could_have_side_effects) _.value else null; }
}

pub struct UnaryNode { op: OpCode, value: *const Expr! }
pub struct BinaryNode { op: OpCode, left: *const Expr!, right: *const Expr! }
pub struct StringNode { bytes: []const u8, is_utf8: bool = true, fn isPresent(): bool { return _.bytes.len > 0; } }
pub struct BigIntNode { value: []const u8 }

pub union(enum) ExprData {
    e_null: void,
    e_undefined: void,
    e_boolean: bool,
    e_branch_boolean: bool,
    e_number: f64,
    e_big_int: BigIntNode,
    e_string: StringNode,
    e_reg_exp: void,
    e_function: void,
    e_arrow: void,
    e_object: void,
    e_array: void,
    e_class: void,
    e_unary: UnaryNode,
    e_binary: BinaryNode,
    e_inlined_enum: *const Expr!,
    e_special: SpecialKind,
    e_other: void,

    fn toFiniteNumber(): f64? {
        switch (_) {
            .e_number => |v| return if (std.math.isFinite(v)) v else null,
            else => return null,
        }
    }

    fn extractStringValue(): StringNode? {
        switch (_) {
            .e_string => |s| return s,
            else => return null,
        }
    }
}

pub struct Expr {
    data: ExprData,
    loc: Loc = Loc.EMPTY,

    static fn init(data: ExprData, loc: Loc): Expr { return Expr{ data: data, loc: loc }; }
}

fn bigIntIsZero(digits: []const u8): bool? {
    if (digits.len == 0) return null;
    for (c of digits) {
        if (c == '0' || c == '+' || c == '-' || c == '_') continue;
        if (c >= '1' && c <= '9') return false;
        return null;
    }
    return true;
}

pub fn toNullOrUndefinedWithSideEffects(data: ExprData, stack_check: StackCheck): Known? {
    switch (data) {
        .e_null, .e_undefined => return Known.constant(true),
        .e_boolean, .e_branch_boolean, .e_number, .e_string, .e_reg_exp, .e_function, .e_arrow, .e_big_int => return Known.constant(false),
        .e_object, .e_array, .e_class => return Known.withSideEffects(false),
        .e_unary => |e| return Known.withSideEffects(e.op == .un_void),
        .e_binary => |e| {
            switch (e.op) {
                .bin_comma => {
                    if (!stack_check.isSafeToRecurse()) return null;
                    const right = unsafe { e.right.* };
                    if (k := toNullOrUndefinedWithSideEffects(right.data, stack_check.next())) {
                        return Known.withSideEffects(k.value);
                    }
                    return null;
                }
                .bin_assign, .bin_logical_and, .bin_logical_or, .bin_nullish_coalescing,
                .bin_logical_and_assign, .bin_logical_or_assign, .bin_nullish_coalescing_assign => return null,
                else => return Known.withSideEffects(false),
            }
        }
        .e_inlined_enum => |inner| {
            if (!stack_check.isSafeToRecurse()) return null;
            return toNullOrUndefinedWithSideEffects(unsafe { inner.*.data }, stack_check.next());
        }
        else => return null,
    }
}

pub fn toBooleanWithSideEffects(data: ExprData, stack_check: StackCheck): Known? {
    if (!stack_check.isSafeToRecurse()) return null;
    const next_sc = stack_check.next();
    switch (data) {
        .e_null, .e_undefined => return Known.constant(false),
        .e_boolean => |v| return Known.constant(v),
        .e_branch_boolean => |v| return Known.constant(v),
        .e_number => |v| return Known.constant(v != 0.0 && !std.math.isNan(v)),
        .e_big_int => |b| {
            if (z := bigIntIsZero(b.value)) return Known.constant(!z);
            return null;
        }
        .e_string => |s| return Known.constant(s.isPresent()),
        .e_function, .e_arrow, .e_reg_exp => return Known.constant(true),
        .e_object, .e_array, .e_class => return Known.withSideEffects(true),
        .e_unary => |e| {
            switch (e.op) {
                .un_void => return Known.withSideEffects(false),
                .un_typeof => return Known.withSideEffects(true),
                .un_not => {
                    if (k := toBooleanWithSideEffects(unsafe { e.value.*.data }, next_sc)) {
                        return Known{ value: !k.value, could_have_side_effects: k.could_have_side_effects };
                    }
                    return null;
                }
                else => return null,
            }
        }
        .e_binary => |e| {
            const ldata = unsafe { e.left.*.data };
            const rdata = unsafe { e.right.*.data };
            switch (e.op) {
                .bin_logical_or => {
                    if (k := toBooleanWithSideEffects(rdata, next_sc)) {
                        if (k.value) return Known.withSideEffects(true);
                    }
                    return null;
                }
                .bin_logical_and => {
                    if (k := toBooleanWithSideEffects(rdata, next_sc)) {
                        if (!k.value) return Known.withSideEffects(false);
                    }
                    return null;
                }
                .bin_comma => {
                    if (k := toBooleanWithSideEffects(rdata, next_sc)) return Known.withSideEffects(k.value);
                    return null;
                }
                .bin_gt, .bin_lt, .bin_le, .bin_ge => {
                    const lv = ldata.toFiniteNumber() ?? return null;
                    const rv = rdata.toFiniteNumber() ?? return null;
                    const res = switch (e.op) {
                        .bin_gt => lv > rv,
                        .bin_lt => lv < rv,
                        .bin_le => lv <= rv,
                        .bin_ge => lv >= rv,
                        else => false,
                    };
                    return Known.constant(res);
                }
                else => return null,
            }
        }
        .e_inlined_enum => |inner| return toBooleanWithSideEffects(unsafe { inner.*.data }, next_sc),
        .e_special => |sp| {
            switch (sp) {
                .hot_accept, .hot_accept_visited, .hot_enabled => return Known.constant(true),
                .hot_disabled => return Known.constant(false),
                else => return null,
            }
        }
        else => return null,
    }
}

/// Equivalent of esbuild's js_ast_helpers.ToInt32.
pub fn toInt32(f: f64): i32 {
    if (!std.math.isFinite(f)) return 0;
    const uint_val = @as(u32, @intFromFloat(@mod(@abs(f), 4294967296.0)));
    const int_val = @as(i32, @bitCast(uint_val));
    return if (f < 0.0) @as(i32, 0) -% int_val else int_val;
}

fn compareOrdered(ord: std.math.Order, op: OpCode): bool {
    return switch (op) {
        .bin_lt => ord == .lt,
        .bin_gt => ord == .gt,
        .bin_le => ord == .lt || ord == .eq,
        .bin_ge => ord == .gt || ord == .eq,
        else => false,
    };
}

/// The result of an arithmetic or relational operator on two constants.
pub fn foldBinaryOperator(loc: Loc, e: BinaryNode): Expr? {
    const ldata = unsafe { e.left.*.data };
    const rdata = unsafe { e.right.*.data };
    if (e.op == .bin_lt || e.op == .bin_gt || e.op == .bin_le || e.op == .bin_ge) {
        if (lv := ldata.toFiniteNumber()) {
            if (rv := rdata.toFiniteNumber()) {
                return Expr.init(ExprData{ e_boolean: compareOrdered(std.math.order(lv, rv), e.op) }, loc);
            }
        }
        const ls = ldata.extractStringValue() ?? return null;
        const rs = rdata.extractStringValue() ?? return null;
        if (ls.is_utf8 != rs.is_utf8) return null;
        return Expr.init(ExprData{ e_boolean: compareOrdered(std.mem.order(u8, ls.bytes, rs.bytes), e.op) }, loc);
    }

    const left = ldata.toFiniteNumber() ?? return null;
    const right = rdata.toFiniteNumber() ?? return null;
    const value: f64 = switch (e.op) {
        .bin_add => left + right,
        .bin_sub => left - right,
        .bin_mul => left * right,
        .bin_div => left / right,
        .bin_rem => @rem(left, right),
        .bin_pow => std.math.pow(f64, left, right),
        .bin_shl => @floatFromInt(toInt32(left) << @as(u5, @truncate(@as(u32, @bitCast(toInt32(right)))))),
        .bin_shr => @floatFromInt(toInt32(left) >> @as(u5, @truncate(@as(u32, @bitCast(toInt32(right)))))),
        .bin_ushr => @floatFromInt(@as(u32, @bitCast(toInt32(left))) >> @as(u5, @truncate(@as(u32, @bitCast(toInt32(right)))))),
        .bin_bitwise_and => @floatFromInt(toInt32(left) & toInt32(right)),
        .bin_bitwise_or => @floatFromInt(toInt32(left) | toInt32(right)),
        .bin_bitwise_xor => @floatFromInt(toInt32(left) ^ toInt32(right)),
        else => return null,
    };
    return Expr.init(ExprData{ e_number: value }, loc);
}

/// "false && a" => "false", "null ?? a" => "a".
pub fn foldLogicalOperator(e: BinaryNode, stack_check: StackCheck): Expr? {
    const left_expr = unsafe { e.left.* };
    const right_expr = unsafe { e.right.* };
    let known: Known = undefined;
    let is_short_circuit = false;
    switch (e.op) {
        .bin_logical_or => {
            known = toBooleanWithSideEffects(left_expr.data, stack_check) ?? return null;
            is_short_circuit = true;
        }
        .bin_logical_and => {
            known = toBooleanWithSideEffects(left_expr.data, stack_check) ?? return null;
            is_short_circuit = false;
        }
        .bin_nullish_coalescing => {
            known = toNullOrUndefinedWithSideEffects(left_expr.data, stack_check) ?? return null;
            is_short_circuit = false;
        }
        else => return null,
    }
    if (known.value == is_short_circuit) return left_expr;
    return if (known.withoutSideEffects() != null) right_expr else null;
}
