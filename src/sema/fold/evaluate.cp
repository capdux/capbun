// Source: bun-v1.5.0 src/sema/fold/evaluate.rs | Eco: standalone
//! Compile-time ECMAScript constant evaluator for unary, binary, template, and relational ops.

pub type Atom = u32;
pub const KNOWN_UNDEFINED: Atom = 1;
pub const KNOWN_OBJECT: Atom = 2;
pub const KNOWN_BOOLEAN: Atom = 3;
pub const KNOWN_NUMBER: Atom = 4;
pub const KNOWN_STRING: Atom = 5;
pub const KNOWN_BIGINT: Atom = 6;
pub const F64_MANTISSA_DIGITS: u32 = 53;
pub const MAX_EXACT_INTEGER: u64 = @as(u64, 1) << 53;
pub const MAX_EXACT_INTEGER_F64: f64 = 9007199254740992.0;
pub const UINT32_MODULUS: f64 = 4294967296.0;

pub enum UnOp: u8 { Void, Plus, Minus, BitNot, Not, Typeof, Delete, PreInc, PreDec, PostInc, PostDec }
pub enum BinOp: u8 {
    Add, Sub, Mul, Div, Rem, Pow, Shl, Shr, UShr, BitAnd, BitOr, BitXor,
    Lt, Le, Gt, Ge, EqEq, NotEq, EqEqEq, NotEqEq, In, Instanceof, And, Or, Nullish, Comma,
}
pub enum Ordering: u8 { Less, Equal, Greater }

pub enum RelPred: u8 {
    Lt, Le, Gt, Ge,
    fn accepts(ord: Ordering): bool {
        return switch (_) {
            .Lt => ord == .Less,
            .Le => ord == .Less || ord == .Equal,
            .Gt => ord == .Greater,
            .Ge => ord == .Greater || ord == .Equal,
        };
    }
}

pub union(enum) Constant { Undefined: void, Null: void, Boolean: bool, Number: f64, String: Atom, BigInt: Atom }
pub struct ScratchString { index: u32 = 0 }
pub union(enum) Primitive { Constant: Constant, ScratchString: ScratchString }

pub union(enum) Value {
    Unknown: void,
    Known: Primitive,

    static fn fromConstant(constant: Constant): Value { return Value{ Known: Primitive{ Constant: constant } }; }
    static fn boolean(value: bool): Value { return Value.fromConstant(Constant{ Boolean: value }); }
    static fn number(num: f64): Value { return Value.fromConstant(Constant{ Number: canonicalizeNan(num) }); }
    static fn string(text: Atom): Value { return Value.fromConstant(Constant{ String: text }); }

    fn isNumber(): bool {
        return switch (_) {
            .Known => |p| switch (p) {
                .Constant => |c| switch (c) { .Number => true, else => false },
                else => false,
            },
            .Unknown => false,
        };
    }

    fn isBooleanOrFiniteNumber(): bool {
        return switch (_) {
            .Known => |p| switch (p) {
                .Constant => |c| switch (c) {
                    .Number => |n| std.math.isFinite(n),
                    .Boolean => true,
                    else => false,
                },
                else => false,
            },
            .Unknown => false,
        };
    }

    fn isFiniteNumber(): bool {
        return switch (_) {
            .Known => |p| switch (p) {
                .Constant => |c| switch (c) { .Number => |n| std.math.isFinite(n), else => false },
                else => false,
            },
            .Unknown => false,
        };
    }

    fn isNan(): bool {
        return switch (_) {
            .Known => |p| switch (p) {
                .Constant => |c| switch (c) { .Number => |n| std.math.isNan(n), else => false },
                else => false,
            },
            .Unknown => false,
        };
    }
}

pub union(enum) Operand {
    Undefined: void, Null: void, Boolean: bool, Number: f64, String: []const u8, BigInt: []const u8,
}

pub struct ByteBuf {
    ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn init(): ByteBuf { return ByteBuf{}; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; return ""; }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 32 else _.cap_val * 2;
        while (new_cap < needed) new_cap *= 2;
        unsafe {
            const mem = if (p := _.ptr)
                std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM")
            else
                std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }

    fn extendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(data.len);
        unsafe { std.mem.copyForwards(u8, _.ptr.?[_.len_val..(_.len_val + data.len)], data); }
        _.len_val += data.len;
    }

    ~init() {
        if (_.cap_val > 0) { if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } } }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub struct ScratchEntry { ptr: ([*]u8!)? = null, len_val: usize = 0, cap_val: usize = 0 }

pub struct ScratchStrings {
    ptr: ([*]ScratchEntry!)? = null, len_val: usize = 0, cap_val: usize = 0,

    static fn init(): ScratchStrings { return ScratchStrings{}; }

    fn push(*_, move buf: ByteBuf): u32 {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr)
                    std.heap.c_allocator.realloc(p[0.._.cap_val], new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.alloc(ScratchEntry, new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        const entry = ScratchEntry{ ptr: buf.ptr, len_val: buf.len_val, cap_val: buf.cap_val };
        let b = move buf;
        b.ptr = null; b.len_val = 0; b.cap_val = 0;
        const idx = u32(_.len_val);
        unsafe { _.ptr.?[_.len_val] = entry; }
        _.len_val += 1;
        return idx;
    }

    fn get(index: u32): []const u8 {
        const idx = usize(index);
        if (idx >= _.len_val) return "";
        if (p := _.ptr) {
            const entry = unsafe { p[idx] };
            if (ep := entry.ptr) return unsafe { ep[0..entry.len_val] };
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                const entry = unsafe { p[i] };
                if (entry.cap_val > 0) {
                    if (ep := entry.ptr) { unsafe { std.heap.c_allocator.free(ep[0..entry.cap_val]); } }
                }
            }
            if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); } }
        }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub const AtomsBytesFn = *const fn (*const void!, Atom) []const u8;
pub const AtomsInternFn = *const fn (*const void!, []const u8) Atom;
pub const NumberToStringFn = *const fn (f64, []u8) usize;
pub const JsStringToNumberFn = *const fn ([]const u8) f64;
pub const PushWtf8Fn = *const fn (*ByteBuf, []const u8) void;

pub struct EvaluatorHost {
    atoms_ctx: *const void!,
    atoms_bytes: AtomsBytesFn,
    atoms_intern: AtomsInternFn,
    number_to_string: NumberToStringFn? = null,
    js_string_to_number: JsStringToNumberFn? = null,
    push_wtf8: PushWtf8Fn? = null,
}

pub struct Evaluator {
    host: EvaluatorHost,
    max_string_bytes: usize = 0,
    max_pattern_bytes: usize = 0,
    over_limit_count: u32 = 0,
    scratch_strings: ScratchStrings = ScratchStrings{},

    static fn init(host: EvaluatorHost, max_string_bytes: usize): Evaluator {
        return Evaluator{
            host: host,
            max_string_bytes: max_string_bytes,
            max_pattern_bytes: max_string_bytes,
            over_limit_count: 0,
            scratch_strings: ScratchStrings.init(),
        };
    }

    fn setMaxPatternBytes(*_, max_pattern_bytes: usize) {
        _.max_pattern_bytes = if (max_pattern_bytes > _.max_string_bytes) max_pattern_bytes else _.max_string_bytes;
    }

    fn maxStringBytes(): usize { return _.max_string_bytes; }
    fn maxPatternBytes(): usize { return _.max_pattern_bytes; }
    fn overLimitCount(): u32 { return _.over_limit_count; }
    fn noteOverLimit(*_) { _.over_limit_count +|= 1; }

    fn toConstant(primitive: Primitive): Constant {
        return switch (primitive) {
            .Constant => |c| c,
            .ScratchString => |s| Constant{ String: _.host.atoms_intern(_.host.atoms_ctx, _.scratch_strings.get(s.index)) },
        };
    }

    fn unary(op: UnOp, operand_val: Value): Value {
        if (op == .Void) return Value.fromConstant(Constant{ Undefined: {} });
        const prim = switch (operand_val) {
            .Known => |p| p,
            .Unknown => return Value{ Unknown: {} },
        };
        return switch (op) {
            .Plus => _.unaryNumeric(prim, 0),
            .Minus => _.unaryNumeric(prim, 1),
            .BitNot => _.unaryNumeric(prim, 2),
            .Not => Value.boolean(!_.toBoolean(prim)),
            .Typeof => Value.string(typeOf(_.operand(prim))),
            else => Value{ Unknown: {} },
        };
    }

    fn binary(*_, op: BinOp, left_val: Value, right_val: Value): Value {
        const left_p = switch (left_val) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
        const right_p = switch (right_val) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
        if (op == .Add) {
            const pair: [2]Value = [ left_val, right_val ];
            return _.addAll(pair[0..2]);
        }
        const left = _.operand(left_p);
        const right = _.operand(right_p);
        return switch (op) {
            .Lt => evaluateRelational(left, right, .Lt, _.host.js_string_to_number),
            .Le => evaluateRelational(left, right, .Le, _.host.js_string_to_number),
            .Gt => evaluateRelational(left, right, .Gt, _.host.js_string_to_number),
            .Ge => evaluateRelational(left, right, .Ge, _.host.js_string_to_number),
            .EqEq => evaluateLooseEquality(left, right, _.host.js_string_to_number),
            .NotEq => _.unary(.Not, evaluateLooseEquality(left, right, _.host.js_string_to_number)),
            .EqEqEq => Value.boolean(isStrictlyEqual(left, right)),
            .NotEqEq => Value.boolean(!isStrictlyEqual(left, right)),
            .In, .Instanceof, .And, .Or, .Nullish, .Comma => Value{ Unknown: {} },
            else => evaluateNumericOperands(op, left, right, _.host.js_string_to_number),
        };
    }

    fn toBoolean(primitive: Primitive): bool {
        return switch (_.operand(primitive)) {
            .Undefined, .Null => false,
            .Boolean => |v| v,
            .Number => |n| n != 0.0 && !std.math.isNan(n),
            .String => |text| text.len > 0,
            .BigInt => |digits| !std.mem.eql(u8, digits, "0"),
        };
    }

    fn isPowerTruthy(base_val: Value, exponent_val: Value): bool? {
        const base_p = switch (base_val) { .Known => |p| p, .Unknown => return null };
        const exp_p = switch (exponent_val) { .Known => |p| p, .Unknown => return null };
        const base_n = switch (_.operand(base_p)) { .Number => |n| n, else => return null };
        const exp_n = switch (_.operand(exp_p)) { .Number => |n| n, else => return null };
        if (std.math.isNan(base_n)) return false;
        const power_of_two = exp_n * @log2(@abs(base_n));
        if (power_of_two > -1000.0) return true;
        if (power_of_two < -1100.0) return false;
        return null;
    }

    fn isNullish(primitive: Primitive): bool {
        return switch (_.operand(primitive)) { .Undefined, .Null => true, else => false };
    }

    fn isString(primitive: Primitive): bool { return isStringOperand(_.operand(primitive)); }

    fn isAscii(primitive: Primitive): bool {
        return switch (_.operand(primitive)) { .String => |text| isAsciiSlice(text), else => true };
    }

    fn pushText(text: *ByteBuf, primitive: Primitive) {
        pushString(text, _.operand(primitive), _.host.number_to_string, _.host.push_wtf8);
    }

    fn concatenate(*_, texts: []const Atom, values: []const Value): Value {
        return _.concatenateWithin(_.max_string_bytes, texts, values);
    }

    fn concatenateWithin(*_, max_bytes: usize, texts: []const Atom, values: []const Value): Value {
        if (texts.len == 0) return Value{ Unknown: {} };
        const first = texts[0];
        const rest = texts[1..];
        if (rest.len != values.len) return Value{ Unknown: {} };
        if (rest.len == 0) return Value.string(first);
        let text = ByteBuf.init();
        _.pushText(*text, Primitive{ Constant: Constant{ String: first } });
        if (text.len() > max_bytes) { _.noteOverLimit(); return Value{ Unknown: {} }; }
        let i: usize = 0;
        while (i < values.len) : (i += 1) {
            const part = switch (values[i]) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
            _.pushText(*text, part);
            if (text.len() > max_bytes) { _.noteOverLimit(); return Value{ Unknown: {} }; }
            _.pushText(*text, Primitive{ Constant: Constant{ String: rest[i] } });
            if (text.len() > max_bytes) { _.noteOverLimit(); return Value{ Unknown: {} }; }
        }
        const index = _.scratch_strings.push(move text);
        return Value{ Known: Primitive{ ScratchString: ScratchString{ index: index } } };
    }

    fn addAll(*_, addends: []const Value): Value {
        return _.addAllWithin(_.max_string_bytes, addends);
    }

    fn addAllWithin(*_, max_bytes: usize, addends: []const Value): Value {
        if (addends.len == 0) return Value{ Unknown: {} };
        let sum = addends[0];
        let i: usize = 1;
        while (i < addends.len) : (i += 1) {
            const left_p = switch (sum) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
            const right_p = switch (addends[i]) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
            const left = _.operand(left_p);
            const right = _.operand(right_p);
            if (isStringOperand(left) || isStringOperand(right)) return _.joinFrom(max_bytes, sum, addends[i..]);
            sum = evaluateNumericOperands(.Add, left, right, _.host.js_string_to_number);
        }
        return sum;
    }

    fn joinFrom(*_, max_bytes: usize, first: Value, rest: []const Value): Value {
        let text = ByteBuf.init();
        const first_p = switch (first) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
        _.pushText(*text, first_p);
        if (text.len() > max_bytes) { _.noteOverLimit(); return Value{ Unknown: {} }; }
        for (part_val of rest) {
            const part = switch (part_val) { .Known => |p| p, .Unknown => return Value{ Unknown: {} } };
            _.pushText(*text, part);
            if (text.len() > max_bytes) { _.noteOverLimit(); return Value{ Unknown: {} }; }
        }
        const index = _.scratch_strings.push(move text);
        return Value{ Known: Primitive{ ScratchString: ScratchString{ index: index } } };
    }

    fn isComputedByBunRun(op: BinOp, left_p: Primitive, right_p: Primitive): bool {
        const left = _.operand(left_p);
        const right = _.operand(right_p);
        return switch (op) {
            .EqEq, .NotEq, .EqEqEq, .NotEqEq => isEqComputedByBunRun(op, left, right),
            .Add => switch (left) {
                .Number => switch (right) {
                    .Number => true,
                    .String => _.isAscii(left_p) && _.isAscii(right_p),
                    else => false,
                },
                .String => |ls| switch (right) {
                    .String => if (ls.len == 0) true else _.isAscii(left_p) && _.isAscii(right_p),
                    else => _.isAscii(left_p) && _.isAscii(right_p),
                },
                else => switch (right) {
                    .String => _.isAscii(left_p) && _.isAscii(right_p),
                    else => false,
                },
            },
            .Sub, .Mul, .Div, .Rem, .Pow, .Shl, .Shr, .UShr, .BitAnd, .BitOr, .BitXor => switch (left) {
                .Number => switch (right) { .Number => true, else => false },
                else => false,
            },
            .Lt, .Le, .Gt, .Ge => switch (left) {
                .Number => |ln| switch (right) {
                    .Number => |rn| !std.math.isNan(ln) && !std.math.isNan(rn)
                        && (std.math.isInf(ln) || std.math.isInf(rn)
                            || (@abs(ln) < MAX_EXACT_INTEGER_F64 && @abs(rn) < MAX_EXACT_INTEGER_F64)),
                    else => false,
                },
                .String => switch (right) { .String => true, else => false },
                else => false,
            },
            .In, .Instanceof, .And, .Or, .Nullish, .Comma => true,
        };
    }

    fn operand(primitive: Primitive): Operand {
        return switch (primitive) {
            .Constant => |c| switch (c) {
                .Undefined => Operand{ Undefined: {} },
                .Null => Operand{ Null: {} },
                .Boolean => |v| Operand{ Boolean: v },
                .Number => |n| Operand{ Number: n },
                .String => |text| Operand{ String: _.host.atoms_bytes(_.host.atoms_ctx, text) },
                .BigInt => |digits| Operand{ BigInt: _.host.atoms_bytes(_.host.atoms_ctx, digits) },
            },
            .ScratchString => |s| Operand{ String: _.scratch_strings.get(s.index) },
        };
    }

    fn unaryNumeric(prim: Primitive, kind: u8): Value {
        if (num := toNumber(_.operand(prim), _.host.js_string_to_number)) {
            if (kind == 0) return Value.number(num);
            if (kind == 1) return Value.number(-num);
            return Value.number(f64(~toInt32(num)));
        }
        return Value{ Unknown: {} };
    }

    ~init() { _.scratch_strings.~init(); }
}

fn isEqComputedByBunRun(op: BinOp, left: Operand, right: Operand): bool {
    const left_nullish = switch (left) { .Undefined, .Null => true, else => false };
    const right_nullish = switch (right) { .Undefined, .Null => true, else => false };
    if (left_nullish || right_nullish) return true;
    return switch (left) {
        .Boolean, .Number => switch (right) { .Boolean, .Number => true, else => false },
        .String => |text| switch (right) {
            .String => true,
            .Number => |num| (op == .EqEqEq || op == .NotEqEq)
                || (num == 0.0 && (text.len == 0 || std.mem.eql(u8, text, "0")))
                || (num == 1.0 && std.mem.eql(u8, text, "1")),
            else => false,
        },
        .BigInt => switch (right) { .BigInt => true, else => false },
        else => false,
    };
}

pub fn evaluateNumeric(op: BinOp, left: f64, right: f64): f64? {
    const result: f64 = switch (op) {
        .Add => left + right,
        .Sub => left - right,
        .Mul => left * right,
        .Div => left / right,
        .Rem => @rem(left, right),
        .Pow => {
            if (p := exponentiate(left, right)) return canonicalizeNan(p);
            return null;
        },
        .Shl => f64(toInt32(left) << u5(toUint32(right) & 31)),
        .Shr => f64(toInt32(left) >> u5(toUint32(right) & 31)),
        .UShr => f64(toUint32(left) >> u5(toUint32(right) & 31)),
        .BitAnd => f64(toInt32(left) & toInt32(right)),
        .BitOr => f64(toInt32(left) | toInt32(right)),
        .BitXor => f64(toInt32(left) ^ toInt32(right)),
        else => return null,
    };
    return canonicalizeNan(result);
}

pub fn toInt32(num: f64): i32 { return @bitCast(toUint32(num)); }

pub fn toUint32(num: f64): u32 {
    if (!std.math.isFinite(num)) return 0;
    const truncated = @trunc(num);
    let rem = @rem(truncated, UINT32_MODULUS);
    if (rem < 0.0) rem += UINT32_MODULUS;
    if (rem >= UINT32_MODULUS || rem < 0.0) return 0;
    return @as(u32, @intFromFloat(rem));
}

pub fn canonicalizeNan(num: f64): f64 {
    return if (std.math.isNan(num)) std.math.nan(f64) else num;
}

fn toNumber(op: Operand, parse_fn: JsStringToNumberFn?): f64? {
    return switch (op) {
        .Undefined => std.math.nan(f64),
        .Null => 0.0,
        .Boolean => |v| if (v) 1.0 else 0.0,
        .Number => |n| n,
        .String => |text| stringToNumber(text, parse_fn),
        .BigInt => null,
    };
}

fn typeOf(op: Operand): Atom {
    return switch (op) {
        .Undefined => KNOWN_UNDEFINED,
        .Null => KNOWN_OBJECT,
        .Boolean => KNOWN_BOOLEAN,
        .Number => KNOWN_NUMBER,
        .String => KNOWN_STRING,
        .BigInt => KNOWN_BIGINT,
    };
}

fn pushString(text: *ByteBuf, op: Operand, num_fn: NumberToStringFn?, wtf8_fn: PushWtf8Fn?) {
    switch (op) {
        .Undefined => text.extendSlice("undefined"),
        .Null => text.extendSlice("null"),
        .Boolean => |v| text.extendSlice(if (v) "true" else "false"),
        .Number => |n| {
            let buf: [64]u8 = undefined;
            if (f := num_fn) {
                text.extendSlice(buf[0..f(n, buf[0..64])]);
            } else {
                const formatted = std.fmt.bufPrint(buf[0..64], "{d}", .{ n }) catch "";
                text.extendSlice(formatted);
            }
        },
        .String => |part| { if (f := wtf8_fn) { f(text, part); } else { text.extendSlice(part); } },
        .BigInt => |part| { if (f := wtf8_fn) { f(text, part); } else { text.extendSlice(part); } },
    }
}

fn evaluateNumericOperands(op: BinOp, left: Operand, right: Operand, parse_fn: JsStringToNumberFn?): Value {
    if (l := toNumber(left, parse_fn)) {
        if (r := toNumber(right, parse_fn)) {
            if (res := evaluateNumeric(op, l, r)) return Value.number(res);
        }
    }
    return Value{ Unknown: {} };
}

fn compareBytes(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return .Less;
        if (a[i] > b[i]) return .Greater;
    }
    if (a.len < b.len) return .Less;
    if (a.len > b.len) return .Greater;
    return .Equal;
}

fn evaluateRelational(left: Operand, right: Operand, pred: RelPred, parse_fn: JsStringToNumberFn?): Value {
    switch (left) {
        .String => |ls| switch (right) {
            .String => |rs| {
                if (isAsciiSlice(ls) && isAsciiSlice(rs)) return Value.boolean(pred.accepts(compareBytes(ls, rs)));
                return Value{ Unknown: {} };
            },
            else => {},
        },
        else => {},
    }
    if (l := toNumber(left, parse_fn)) {
        if (r := toNumber(right, parse_fn)) {
            if (std.math.isNan(l) || std.math.isNan(r)) return Value.boolean(false);
            const ord: Ordering = if (l < r) .Less else if (l > r) .Greater else .Equal;
            return Value.boolean(pred.accepts(ord));
        }
    }
    return Value{ Unknown: {} };
}

fn evaluateLooseEquality(left: Operand, right: Operand, parse_fn: JsStringToNumberFn?): Value {
    const left_nullish = switch (left) { .Undefined, .Null => true, else => false };
    const right_nullish = switch (right) { .Undefined, .Null => true, else => false };
    if (left_nullish && right_nullish) return Value.boolean(true);
    if (left_nullish || right_nullish) return Value.boolean(false);
    switch (left) {
        .String => |ls| switch (right) {
            .String => |rs| return Value.boolean(std.mem.eql(u8, ls, rs)),
            .BigInt => return Value{ Unknown: {} },
            else => {},
        },
        .BigInt => |lb| switch (right) {
            .BigInt => |rb| return Value.boolean(std.mem.eql(u8, lb, rb)),
            else => return Value{ Unknown: {} },
        },
        else => switch (right) { .BigInt => return Value{ Unknown: {} }, else => {} },
    }
    if (l := toNumber(left, parse_fn)) {
        if (r := toNumber(right, parse_fn)) return Value.boolean(l == r);
    }
    return Value{ Unknown: {} };
}

fn isStringOperand(op: Operand): bool {
    return switch (op) { .String => true, else => false };
}

fn isStrictlyEqual(left: Operand, right: Operand): bool {
    return switch (left) {
        .Undefined => switch (right) { .Undefined => true, else => false },
        .Null => switch (right) { .Null => true, else => false },
        .Boolean => |lv| switch (right) { .Boolean => |rv| lv == rv, else => false },
        .Number => |ln| switch (right) { .Number => |rn| ln == rn, else => false },
        .String => |ls| switch (right) { .String => |rs| std.mem.eql(u8, ls, rs), else => false },
        .BigInt => |lb| switch (right) { .BigInt => |rb| std.mem.eql(u8, lb, rb), else => false },
    };
}

fn isAsciiSlice(text: []const u8): bool {
    for (b of text) { if (b >= 0x80) return false; }
    return true;
}

fn isJsAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0B || b == 0x0C;
}

fn trimJsAsciiWhitespace(text: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = text.len;
    while (start < end && isJsAsciiWhitespace(text[start])) start += 1;
    while (end > start && isJsAsciiWhitespace(text[end - 1])) end -= 1;
    return text[start..end];
}

fn stringToNumber(text: []const u8, parse_fn: JsStringToNumberFn?): f64? {
    if (!isAsciiSlice(text)) return null;
    const trimmed = trimJsAsciiWhitespace(text);
    let integer_bits: usize = 0;
    if (trimmed.len >= 2 && trimmed[0] == '0') {
        const prefix = trimmed[1];
        const digits_len = trimmed.len - 2;
        if (prefix == 'x' || prefix == 'X') { integer_bits = 4 * digits_len; }
        else if (prefix == 'o' || prefix == 'O') { integer_bits = 3 * digits_len; }
        else if (prefix == 'b' || prefix == 'B') { integer_bits = digits_len; }
    }
    let num: f64 = 0.0;
    if (f := parse_fn) {
        num = f(text);
    } else if (trimmed.len > 0) {
        num = std.fmt.parseFloat(f64, trimmed) catch std.math.nan(f64);
    }
    const is_exact = integer_bits <= usize(F64_MANTISSA_DIGITS);
    if (is_exact || std.math.isNan(num)) return num;
    return null;
}

pub fn isExactPower(base: f64, exponent: f64): bool { return exponentiate(base, exponent) != null; }
fn fractF64(x: f64): f64 { return x - @trunc(x); }

pub fn exponentiate(base: f64, exponent: f64): f64? {
    if (std.math.isNan(exponent)) return std.math.nan(f64);
    if (exponent == 0.0) return 1.0;
    if (std.math.isInf(exponent) && @abs(base) == 1.0) return std.math.nan(f64);
    if (base < 0.0 && std.math.isFinite(base) && std.math.isFinite(exponent) && fractF64(exponent) != 0.0) {
        return std.math.nan(f64);
    }
    const magnitude = @abs(base);
    const is_integer_power = fractF64(base) == 0.0 && fractF64(exponent) == 0.0
        && exponent > 0.0 && std.math.isFinite(exponent) && magnitude <= MAX_EXACT_INTEGER_F64;
    if (!is_integer_power) return null;
    let power: f64 = 0.0;
    if (magnitude <= 1.0) {
        power = magnitude;
    } else if (exponent > f64(F64_MANTISSA_DIGITS)) {
        return null;
    } else {
        const factor = @as(u64, @intFromFloat(magnitude));
        let acc: u64 = 1;
        const steps = @as(u32, @intFromFloat(exponent));
        let i: u32 = 0;
        while (i < steps) : (i += 1) {
            if (factor != 0 && acc > MAX_EXACT_INTEGER / factor) return null;
            const product = acc * factor;
            if (product > MAX_EXACT_INTEGER) return null;
            acc = product;
        }
        power = f64(acc);
    }
    const is_negative = std.math.signbit(base) && @rem(exponent, 2.0) != 0.0;
    return if (is_negative) -power else power;
}
