// Source: bun-v1.5.0 src/ast/simplify.rs | Eco: decouple
//! Shorter expressions with the same meaning.
//! Nothing here mutates its input: the uses of an inlined constant share its node, and chunks share the files they print.

import kv from "./known_value.cp";

pub const Loc = kv.Loc;
pub const Ref = kv.Ref;
pub const StackCheck = kv.StackCheck;
pub const OpCode = kv.OpCode;
pub const PrimitiveType = kv.PrimitiveType;
pub const Known = kv.Known;
pub const SpecialKind = kv.SpecialKind;

pub enum OptionalChain { start, continuation }
pub enum CallUnwrap { never, if_unused, if_unused_and_to_string_safe }
pub enum CallKind { normal, direct_eval, indirect_eval, drops_this }
pub enum PropertyKind { normal, get, set, spread }

pub struct UnaryFlags {
    bits: u8 = 0,
    static const EMPTY: UnaryFlags = UnaryFlags{ bits: 0 };
    static const WAS_ORIGINALLY_TYPEOF_IDENTIFIER: u8 = 1;
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
    fn eql(other: UnaryFlags): bool { return _.bits == other.bits; }
}
pub struct PropertyFlags {
    bits: u8 = 0,
    static const EMPTY: PropertyFlags = PropertyFlags{ bits: 0 };
    static const IS_COMPUTED: u8 = 1;
    static const IS_METHOD: u8 = 2;
    fn contains(mask: u8): bool { return (_.bits & mask) == mask; }
}
pub struct EString {
    bytes: []const u8 = "",
    is_utf8: bool = true,
    fn isPresent(): bool { return _.bytes.len > 0; }
    fn isBlank(): bool { return _.bytes.len == 0; }
    fn len(): usize { return _.bytes.len; }
    fn eqlBytes(other: []const u8): bool { return std.mem.eql(u8, _.bytes, other); }
}
pub struct EBigInt { value: []const u8 }
pub struct EIdentifier { ref_: Ref = Ref{}, must_keep_due_to_with_stmt: bool = false, can_be_removed_if_unused: bool = false }
pub struct EUnary { op: OpCode, value: Expr, flags: UnaryFlags = UnaryFlags.EMPTY }
pub struct EBinary { op: OpCode, left: Expr, right: Expr }
pub struct EIf { test: Expr, yes: Expr, no: Expr }
pub struct ESpread { value: Expr }
pub struct EInlinedEnum { value: Expr }
pub struct EArray { items: []const Expr = [], is_single_line: bool = false }
pub struct EDot { target: Expr, name: []const u8 = "", optional_chain: OptionalChain? = null, can_be_removed_if_unused: bool = false, is_import_property_use: bool = false }
pub struct EIndex { target: Expr, index: Expr, optional_chain: OptionalChain? = null, is_import_property_use: bool = false }
pub struct ECall { target: Expr, args: []const Expr = [], optional_chain: OptionalChain? = null, kind: CallKind = .normal, can_be_unwrapped_if_unused: CallUnwrap = .never }
pub struct ENew { target: Expr, args: []const Expr = [], can_be_unwrapped_if_unused: CallUnwrap = .never }
pub struct EFunction { has_args: bool = false, has_stmts: bool = false }
pub struct EArrow { has_args: bool = false, has_stmts: bool = false }
pub struct Property { kind: PropertyKind = .normal, flags: PropertyFlags = PropertyFlags.EMPTY, key: Expr? = null, value: Expr? = null }
pub struct EObject { properties: []const Property = [] }
pub struct TemplateTag { expr: Expr, can_be_unwrapped_if_unused: bool = false }
pub struct TemplatePart { value: Expr, tail: EString = EString{} }
pub struct ETemplate { tag: TemplateTag? = null, head: EString = EString{}, parts: []const TemplatePart = [] }

pub union(enum) ExprData {
    e_null: void, e_undefined: void, e_missing: void, e_this: void, e_import_meta: void,
    e_boolean: bool, e_branch_boolean: bool, e_number: f64, e_big_int: EBigInt,
    e_string: *const EString!, e_reg_exp: void, e_function: *const EFunction!, e_arrow: *const EArrow!,
    e_object: *const EObject!, e_array: *const EArray!, e_class: void, e_identifier: EIdentifier,
    e_private_identifier: void, e_dot: *const EDot!, e_index: *const EIndex!,
    e_unary: *const EUnary!, e_binary: *const EBinary!, e_if: *const EIf!,
    e_call: *const ECall!, e_new: *const ENew!, e_spread: *const ESpread!,
    e_template: *const ETemplate!, e_inlined_enum: *const EInlinedEnum!, e_special: SpecialKind, e_other: void,

    fn isSafeToString(): bool {
        switch (_) {
            .e_null, .e_undefined, .e_boolean, .e_branch_boolean, .e_number, .e_string, .e_big_int => return true,
            else => return false,
        }
    }
    fn extractNumericValue(): f64? {
        switch (_) {
            .e_number => |v| return v,
            else => return null,
        }
    }
    fn knownPrimitive(): PrimitiveType {
        switch (_) {
            .e_null => return .null_val,
            .e_undefined => return .undefined_val,
            .e_boolean, .e_branch_boolean => return .boolean,
            .e_number => return .number,
            .e_string => return .string_val,
            .e_big_int => return .bigint,
            .e_unary => |u| {
                switch (unsafe { u.*.op }) {
                    .un_void => return .undefined_val,
                    .un_typeof => return .string_val,
                    .un_not => return .boolean,
                    .un_pos => return .number,
                    else => return .unknown,
                }
            }
            .e_binary => |b| {
                switch (unsafe { b.*.op }) {
                    .bin_strict_eq, .bin_strict_ne, .bin_loose_eq, .bin_loose_ne, .bin_lt, .bin_gt, .bin_le, .bin_ge => return .boolean,
                    .bin_sub, .bin_mul, .bin_div, .bin_rem, .bin_pow, .bin_shl, .bin_shr, .bin_ushr, .bin_bitwise_and, .bin_bitwise_or, .bin_bitwise_xor => return .number,
                    else => return .unknown,
                }
            }
            else => return .unknown,
        }
    }
}

pub struct Expr {
    data: ExprData,
    loc: Loc = Loc.EMPTY,
    static fn init(data: ExprData, loc: Loc): Expr { return Expr{ data: data, loc: loc }; }
    fn isPrimitiveLiteral(): bool {
        switch (_.data) {
            .e_null, .e_undefined, .e_boolean, .e_branch_boolean, .e_number, .e_string, .e_big_int => return true,
            else => return false,
        }
    }
    fn unwrapInlined(): Expr {
        let cur = _;
        while (true) {
            switch (cur.data) {
                .e_inlined_enum => |e| cur = unsafe { e.*.value },
                else => return cur,
            }
        }
    }
}

pub struct ExprPair { left: Expr, right: Expr }
pub struct NullCheck { target: Expr, is_null: bool }
struct LinkResult { target: Expr, chain: OptionalChain? }

/// Owned growable typed buffer with deterministic RAII `~init()`.
pub struct OwnedBuf<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn init(): OwnedBuf<T> { return OwnedBuf<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T { return if (_.len_val == 0) [] else unsafe { _.ptr[0.._.len_val] }; }
    fn reserve(*_, add: usize) {
        const needed = _.len_val + add;
        if (needed <= _.cap_val) return;
        let cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (cap < needed) cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(T, cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], cap) catch @panic("OOM");
            _.ptr = mem.ptr;
        }
        _.cap_val = cap;
    }
    fn push(*_, item: T) { _.reserve(1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr[_.len_val] };
    }
    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + items.len], items); }
        _.len_val += items.len;
    }
}

struct AllocRecord { ptr: [*]u8!, len: usize }

/// Owned bump/block store for newly allocated AST nodes with deterministic RAII `~init()`.
pub struct AstStore {
    blocks: OwnedBuf<AllocRecord>,
    static fn init(): AstStore { return AstStore{ blocks: OwnedBuf<AllocRecord>.init() }; }
    ~init() {
        let i: usize = 0;
        while (i < _.blocks.len()) : (i += 1) {
            const rec = unsafe { _.blocks.ptr[i] };
            unsafe { std.heap.c_allocator.free(rec.ptr[0..rec.len]); }
        }
    }
    fn track(*_, ptr: [*]u8!, byte_len: usize) { _.blocks.push(AllocRecord{ ptr: ptr, len: byte_len }); }
    fn allocNode(*_, comptime T: type, val: T): *const T! {
        unsafe {
            let mem = std.heap.c_allocator.alloc(T, 1) catch @panic("OOM");
            mem[0] = val;
            _.track(@ptrCast(mem.ptr), @sizeOf(T));
            return &mem[0];
        }
    }
    fn allocSlice(*_, comptime T: type, items: []const T): []const T {
        if (items.len == 0) return [];
        unsafe {
            const mem = std.heap.c_allocator.alloc(T, items.len) catch @panic("OOM");
            @memcpy(mem, items);
            _.track(@ptrCast(mem.ptr), items.len * @sizeOf(T));
            return mem;
        }
    }
}

pub const IsUnboundFn = *const fn (*!?, Ref) bool;
pub const EndsScriptFn = *const fn (*!?, ECall) bool;
pub const ExprPredFn = *const fn (*!?, Expr) bool;
pub struct HelperCallbacks {
    user_ctx: *!? = null,
    is_unbound: IsUnboundFn? = null,
    must_keep_read: IsUnboundFn? = null,
    ends_script: EndsScriptFn? = null,
    awaits_inlining: ExprPredFn? = null,
    can_be_removed_if_unused: ExprPredFn? = null,
}
pub struct HelperContext {
    store: *AstStore!,
    stack_check: StackCheck = StackCheck{},
    should_mangle_flag: bool = true,
    callbacks: HelperCallbacks = HelperCallbacks{},
    fn stackCheck(): StackCheck { return _.stack_check; }
    fn shouldMangle(): bool { return _.should_mangle_flag; }
    fn isUnbound(ref_: Ref): bool { if (f := _.callbacks.is_unbound) return f(_.callbacks.user_ctx, ref_); return false; }
    fn mustKeepRead(ref_: Ref): bool { if (f := _.callbacks.must_keep_read) return f(_.callbacks.user_ctx, ref_); return _.isUnbound(ref_); }
    fn endsScript(call: ECall): bool { if (f := _.callbacks.ends_script) return f(_.callbacks.user_ctx, call); return false; }
    fn awaitsInlining(expr: Expr): bool { if (f := _.callbacks.awaits_inlining) return f(_.callbacks.user_ctx, expr); return false; }
    fn canBeRemovedIfUnused(*_, expr: Expr): bool { if (f := _.callbacks.can_be_removed_if_unused) return f(_.callbacks.user_ctx, expr); return false; }
}

fn evalToBoolean(data: ExprData, stack_check: StackCheck): Known? {
    if (!stack_check.isSafeToRecurse()) return null;
    const next_sc = stack_check.next();
    switch (data) {
        .e_null, .e_undefined => return Known.constant(false),
        .e_boolean => |v| return Known.constant(v),
        .e_branch_boolean => |v| return Known.constant(v),
        .e_number => |v| return Known.constant(v != 0.0 && !std.math.isNan(v)),
        .e_big_int => |b| {
            let is_zero = b.value.len > 0;
            for (c of b.value) {
                if (c == '0' || c == '+' || c == '-' || c == '_') continue;
                if (c >= '1' && c <= '9') { is_zero = false; break; }
                return null;
            }
            return Known.constant(!is_zero);
        }
        .e_string => |s| return Known.constant(unsafe { s.*.isPresent() }),
        .e_function, .e_arrow, .e_reg_exp => return Known.constant(true),
        .e_object, .e_array, .e_class => return Known.withSideEffects(true),
        .e_unary => |u| {
            const un = unsafe { u.* };
            if (un.op == .un_void) return Known.withSideEffects(false);
            if (un.op == .un_typeof) return Known.withSideEffects(true);
            if (un.op == .un_not) {
                if (k := evalToBoolean(un.value.data, next_sc)) return Known{ value: !k.value, could_have_side_effects: k.could_have_side_effects };
            }
            return null;
        }
        .e_binary => |b| {
            const bin = unsafe { b.* };
            switch (bin.op) {
                .bin_logical_or => { if (k := evalToBoolean(bin.right.data, next_sc)) { if (k.value) return Known.withSideEffects(true); } return null; }
                .bin_logical_and => { if (k := evalToBoolean(bin.right.data, next_sc)) { if (!k.value) return Known.withSideEffects(false); } return null; }
                .bin_comma => { if (k := evalToBoolean(bin.right.data, next_sc)) return Known.withSideEffects(k.value); return null; }
                .bin_gt, .bin_lt, .bin_le, .bin_ge => {
                    const lv = bin.left.data.extractNumericValue() ?? return null;
                    const rv = bin.right.data.extractNumericValue() ?? return null;
                    if (!std.math.isFinite(lv) || !std.math.isFinite(rv)) return null;
                    const res = switch (bin.op) { .bin_gt => lv > rv, .bin_lt => lv < rv, .bin_le => lv <= rv, .bin_ge => lv >= rv, else => false };
                    return Known.constant(res);
                }
                else => return null,
            }
        }
        .e_inlined_enum => |e| return evalToBoolean(unsafe { e.*.value.data }, next_sc),
        .e_special => |sp| {
            if (sp == .hot_accept || sp == .hot_accept_visited || sp == .hot_enabled) return Known.constant(true);
            return if (sp == .hot_disabled) Known.constant(false) else null;
        }
        else => return null,
    }
}

pub fn operandsOf(expr: Expr, op: OpCode): ExprPair? {
    switch (expr.data) {
        .e_binary => |b| { const e = unsafe { b.* }; return if (e.op == op) ExprPair{ left: e.left, right: e.right } else null; }
        else => return null,
    }
}
pub fn operandOf(expr: Expr, op: OpCode): Expr? {
    switch (expr.data) {
        .e_unary => |u| { const e = unsafe { u.* }; return if (e.op == op) e.value else null; }
        else => return null,
    }
}

pub fn binary(store: *AstStore, op: OpCode, left: Expr, right: Expr): Expr {
    return Expr.init(ExprData{ e_binary: store.allocNode(EBinary, EBinary{ op: op, left: left, right: right }) }, left.loc);
}
pub fn unary(store: *AstStore, op: OpCode, value: Expr, loc: Loc): Expr {
    return Expr.init(ExprData{ e_unary: store.allocNode(EUnary, EUnary{ op: op, value: value, flags: UnaryFlags.EMPTY }) }, loc);
}
pub fn exprNot(store: *AstStore, expr: Expr): Expr { return unary(store, .un_not, expr, expr.loc); }
pub fn joinWithLeftAssociativeOp(store: *AstStore, op: OpCode, left: Expr, right: Expr): Expr {
    if (pair := operandsOf(right, op)) {
        const merged_left = joinWithLeftAssociativeOp(store, op, left, pair.left);
        return joinWithLeftAssociativeOp(store, op, merged_left, pair.right);
    }
    return binary(store, op, left, right);
}
pub fn joinWithAnd(store: *AstStore, left: Expr, right: Expr): Expr { return joinWithLeftAssociativeOp(store, .bin_logical_and, left, right); }
pub fn joinWithOr(store: *AstStore, left: Expr, right: Expr): Expr { return joinWithLeftAssociativeOp(store, .bin_logical_or, left, right); }
fn joinWithComma(store: *AstStore, left: Expr?, right: Expr?): Expr? {
    if (l := left) { return if (r := right) binary(store, .bin_comma, l, r) else l; }
    return right;
}

/// Whether simplifying `before` gave the same node back.
fn isUnchanged(before: Expr, after: Expr): bool {
    const tag_a = std.meta.activeTag(before.data);
    const tag_b = std.meta.activeTag(after.data);
    if (tag_a != tag_b) return false;
    switch (before.data) {
        .e_array => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_array) },
        .e_binary => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_binary) },
        .e_call => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_call) },
        .e_if => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_if) },
        .e_new => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_new) },
        .e_object => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_object) },
        .e_string => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_string) },
        .e_template => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_template) },
        .e_unary => |a| return unsafe { @intFromPtr(a) == @intFromPtr(after.data.e_unary) },
        else => return true,
    }
}

fn withOperands(store: *AstStore, expr: Expr, e: EBinary, left: Expr, right: Expr): Expr {
    if (isUnchanged(e.left, left) && isUnchanged(e.right, right)) return expr;
    return Expr.init(ExprData{ e_binary: store.allocNode(EBinary, EBinary{ op: e.op, left: left, right: right }) }, expr.loc);
}
fn withBranches(store: *AstStore, expr: Expr, e: EIf, yes: Expr, no: Expr): Expr {
    if (isUnchanged(e.yes, yes) && isUnchanged(e.no, no)) return expr;
    return Expr.init(ExprData{ e_if: store.allocNode(EIf, EIf{ test: e.test, yes: yes, no: no }) }, expr.loc);
}

fn constantBoolean(expr: Expr, stack_check: StackCheck): bool? {
    const inner = operandOf(expr, .un_not) ?? expr;
    switch (inner.data) {
        .e_binary => |b| {
            const e = unsafe { b.* };
            if (e.op == .bin_logical_and || e.op == .bin_logical_or) return null;
        }
        else => {}
    }
    if (known := evalToBoolean(expr.data, stack_check)) return known.withoutSideEffects();
    return null;
}

/// Simplifies an expression of which only the truthiness is used.
pub fn simplifyBooleanExpr(ctx: *HelperContext, expr: Expr): Expr {
    const stack_check = ctx.stackCheck();
    if (!stack_check.isSafeToRecurse()) return expr;
    const store = unsafe { ctx.store };

    switch (expr.data) {
        .e_unary => |u| {
            const e = unsafe { u.* };
            if (e.op == .un_not) {
                // "!!a" => "a"
                if (val := operandOf(e.value, .un_not)) return simplifyBooleanExpr(ctx, val);
                const val = simplifyBooleanExpr(ctx, e.value);
                if (!isUnchanged(e.value, val)) return unary(store, .un_not, val, expr.loc);
                return expr;
            }
        }
        .e_binary => |b| {
            const e = unsafe { b.* };
            if (e.op == .bin_logical_and || e.op == .bin_logical_or) {
                const want = e.op == .bin_logical_and;
                if (c := constantBoolean(e.right, stack_check)) {
                    if (c == want) return simplifyBooleanExpr(ctx, e.left);
                }
                if (ctx.shouldMangle()) {
                    const left = simplifyBooleanExpr(ctx, e.left);
                    const right = simplifyBooleanExpr(ctx, e.right);
                    if (c := constantBoolean(right, stack_check)) {
                        if (c == want) return left;
                    }
                    return withOperands(store, expr, e, left, right);
                }
                return expr;
            }
            if (!ctx.shouldMangle()) return expr;
            if (num := e.right.data.extractNumericValue()) {
                if (num == 0.0 && isInt32OrUint32(e.left, stack_check)) {
                    switch (e.op) {
                        .bin_strict_ne, .bin_loose_ne => return e.left,
                        .bin_strict_eq, .bin_loose_eq => return exprNot(store, e.left),
                        else => {}
                    }
                }
            }
            return expr;
        }
        .e_if => |if_ptr| {
            if (!ctx.shouldMangle() || isNestedTooDeep(expr)) return expr;
            const e = unsafe { if_ptr.* };
            const yes = simplifyBooleanExpr(ctx, e.yes);
            const no = simplifyBooleanExpr(ctx, e.no);
            const cy = constantBoolean(yes, stack_check);
            const cn = constantBoolean(no, stack_check);
            if (y := cy) {
                return if (y) joinWithOr(store, e.test, no) else joinWithAnd(store, exprNot(store, e.test), no);
            }
            if (n := cn) {
                return if (n) joinWithOr(store, exprNot(store, e.test), yes) else joinWithAnd(store, e.test, yes);
            }
            return withBranches(store, expr, e, yes, no);
        }
        .e_number => |v| {
            if (!ctx.shouldMangle() || v == 0.0 || v == 1.0) return expr;
        }
        else => {
            if (!ctx.shouldMangle()) return expr;
        }
    }

    if (known := evalToBoolean(expr.data, stack_check)) {
        if (known.withoutSideEffects() != null || ctx.canBeRemovedIfUnused(expr)) {
            return Expr.init(ExprData{ e_boolean: known.value }, expr.loc);
        }
    }
    return expr;
}

fn isInt32OrUint32(expr: Expr, stack_check: StackCheck): bool {
    let left: Expr = undefined;
    let right: Expr = undefined;
    switch (expr.data) {
        .e_binary => |b| {
            const e = unsafe { b.* };
            if (e.op == .bin_ushr) return true;
            if (e.op == .bin_logical_and || e.op == .bin_logical_or) {
                left = e.left;
                right = e.right;
            } else {
                return false;
            }
        }
        .e_if => |i| {
            const e = unsafe { i.* };
            left = e.yes;
            right = e.no;
        }
        else => return false,
    }
    return stack_check.isSafeToRecurse()
        && isInt32OrUint32(right, stack_check.next())
        && isInt32OrUint32(left, stack_check.next());
}

/// The side effects of an expression whose value is not used, if it has any.
pub fn simplifyUnusedExpr(ctx: *HelperContext, expr: Expr): Expr? {
    if (!ctx.stackCheck().isSafeToRecurse()) return expr;
    const store = unsafe { ctx.store };

    switch (expr.data) {
        .e_null, .e_undefined, .e_missing, .e_boolean, .e_branch_boolean, .e_number,
        .e_big_int, .e_string, .e_reg_exp, .e_function, .e_arrow, .e_import_meta, .e_inlined_enum => return null,

        .e_this => return if (ctx.canBeRemovedIfUnused(expr)) null else expr,
        .e_dot => |d| return if (unsafe { d.*.can_be_removed_if_unused }) null else expr,
        .e_identifier => |e| {
            if (!e.must_keep_due_to_with_stmt && (e.can_be_removed_if_unused || !ctx.mustKeepRead(e.ref_))) {
                return null;
            }
            return expr;
        }
        .e_template => |t| {
            const e = unsafe { t.* };
            if (e.tag == null && ctx.shouldMangle()) return simplifyUnusedTemplate(ctx, e);
            if (tag := e.tag) {
                if (tag.can_be_unwrapped_if_unused) {
                    let result: Expr? = null;
                    for (part of e.parts) {
                        result = joinWithComma(store, result, simplifyUnusedExpr(ctx, part.value));
                    }
                    return result;
                }
            }
            return expr;
        }
        .e_array => |a| {
            const e = unsafe { a.* };
            let has_spread = false;
            for (item of e.items) {
                if (isSpread(item)) { has_spread = true; break; }
            }
            if (!has_spread) return simplifyUnusedArgs(ctx, e.items);

            let items = OwnedBuf<Expr>.init();
            for (item of e.items) {
                switch (item.data) {
                    .e_missing => {}
                    else => {
                        if (ctx.shouldMangle()) {
                            if (kept := simplifyUnusedExpr(ctx, item)) items.push(kept);
                        } else {
                            items.push(item);
                        }
                    }
                }
            }
            let same = items.len() == e.items.len;
            if (same) {
                let idx: usize = 0;
                while (idx < items.len()) : (idx += 1) {
                    if (!isUnchanged(e.items[idx], items.slice()[idx])) { same = false; break; }
                }
            }
            if (same) return expr;
            const copied = store.allocSlice(Expr, items.slice());
            const node = store.allocNode(EArray, EArray{ items: copied, is_single_line: e.is_single_line });
            return Expr.init(ExprData{ e_array: node }, expr.loc);
        }
        .e_object => |o| return simplifyUnusedObject(ctx, expr, unsafe { o.* }),
        .e_if => |i| {
            const e = unsafe { i.* };
            const yes = simplifyUnusedExpr(ctx, e.yes);
            const no = simplifyUnusedExpr(ctx, e.no);
            if (yes == null && no == null) return simplifyUnusedExpr(ctx, e.test);
            if (yes == null) return joinWithOr(store, e.test, no.?);
            if (no == null) return joinWithAnd(store, e.test, yes.?);
            return withBranches(store, expr, e, yes.?, no.?);
        }
        .e_unary => |u| {
            const e = unsafe { u.* };
            if (e.op == .un_typeof && std.meta.activeTag(e.value.data) == .e_identifier
                && e.flags.contains(UnaryFlags.WAS_ORIGINALLY_TYPEOF_IDENTIFIER)) {
                return null;
            }
            if (e.op == .un_neg && std.meta.activeTag(e.value.data) == .e_big_int && ctx.shouldMangle()) {
                return null;
            }
            if (e.op == .un_void || e.op == .un_not || e.op == .un_typeof) {
                return simplifyUnusedExpr(ctx, e.value);
            }
            return expr;
        }
        .e_binary => |b| return simplifyUnusedBinary(ctx, expr, unsafe { b.* }),
        .e_call => |c| {
            const e = unsafe { c.* };
            if (canUnwrap(e.can_be_unwrapped_if_unused, e.args)) return simplifyUnusedArgs(ctx, e.args);
            if (ctx.shouldMangle() && e.args.len == 0) {
                switch (e.target.data) {
                    .e_function => |f| {
                        const fn_node = unsafe { f.* };
                        if (!fn_node.has_args && !fn_node.has_stmts) {
                            return if (ctx.endsScript(e)) expr else null;
                        }
                    }
                    .e_arrow => |f| {
                        const arrow_node = unsafe { f.* };
                        if (!arrow_node.has_args && !arrow_node.has_stmts) {
                            return if (ctx.endsScript(e)) expr else null;
                        }
                    }
                    else => {}
                }
            }
            return expr;
        }
        .e_new => |n| {
            const e = unsafe { n.* };
            if (canUnwrap(e.can_be_unwrapped_if_unused, e.args)) return simplifyUnusedArgs(ctx, e.args);
            return expr;
        }
        else => return expr,
    }
}

fn canUnwrap(unwrap: CallUnwrap, args: []const Expr): bool {
    return switch (unwrap) {
        .never => false,
        .if_unused => true,
        .if_unused_and_to_string_safe => args.len == 0 || args[0].data.isSafeToString(),
    };
}
fn isSpread(expr: Expr): bool { return std.meta.activeTag(expr.data) == .e_spread; }

pub fn simplifyUnusedArgs(ctx: *HelperContext, args: []const Expr): Expr? {
    const store = unsafe { ctx.store };
    let result: Expr? = null;
    for (arg of args) {
        let effects: Expr? = null;
        if (isSpread(arg)) {
            const single = [arg];
            const items = store.allocSlice(Expr, single[0..]);
            const node = store.allocNode(EArray, EArray{ items: items, is_single_line: true });
            effects = Expr.init(ExprData{ e_array: node }, arg.loc);
        } else {
            effects = simplifyUnusedExpr(ctx, arg);
        }
        result = joinWithComma(store, result, effects);
    }
    return result;
}

fn isComputedProp(prop: Property): bool { return prop.flags.contains(PropertyFlags.IS_COMPUTED); }

fn simplifyUnusedObject(ctx: *HelperContext, expr: Expr, e: EObject): Expr? {
    const store = unsafe { ctx.store };
    let must_keep_obj = false;
    for (prop of e.properties) {
        const computed_non_prim = isComputedProp(prop) && (prop.key == null || !prop.key.?.isPrimitiveLiteral());
        if (prop.kind == .spread || computed_non_prim) {
            must_keep_obj = true;
            break;
        }
    }

    if (must_keep_obj) {
        let is_changed = false;
        let properties = OwnedBuf<Property>.init();
        for (prop of e.properties) {
            if (prop.kind == .spread || (isComputedProp(prop) && prop.value != null && isZero(prop.value.?))) {
                properties.push(prop);
                continue;
            }
            if (original := prop.value) {
                const value = simplifyUnusedExpr(ctx, original);
                const unchanged = if (v := value) isUnchanged(original, v) else false;
                if (!unchanged) is_changed = true;
                if (value == null) {
                    if (isComputedProp(prop)) {
                        properties.push(Property{
                            kind: .normal,
                            flags: PropertyFlags{ bits: PropertyFlags.IS_COMPUTED },
                            key: prop.key,
                            value: Expr.init(ExprData{ e_number: 0.0 }, original.loc),
                        });
                    }
                } else {
                    properties.push(Property{ kind: prop.kind, flags: prop.flags, key: prop.key, value: value });
                }
            } else {
                is_changed = true;
            }
        }
        if (!is_changed) return expr;
        const copied = store.allocSlice(Property, properties.slice());
        const node = store.allocNode(EObject, EObject{ properties: copied });
        return Expr.init(ExprData{ e_object: node }, expr.loc);
    }

    let result: Expr? = null;
    for (prop of e.properties) {
        if (val := prop.value) {
            result = joinWithComma(store, result, simplifyUnusedExpr(ctx, val));
        }
    }
    return result;
}

fn isZero(expr: Expr): bool { switch (expr.data) { .e_number => |v| return v == 0.0, else => return false } }
fn isPrimitive(expr: Expr): bool { return expr.data.knownPrimitive() != .unknown; }

fn simplifyUnusedBinary(ctx: *HelperContext, expr: Expr, e: EBinary): Expr? {
    const store = unsafe { ctx.store };
    switch (e.op) {
        .bin_strict_eq, .bin_strict_ne, .bin_comma => return simplifyUnusedCommaChain(ctx, expr),
        .bin_loose_eq, .bin_loose_ne, .bin_lt, .bin_gt, .bin_le, .bin_ge => {
            if (isPrimitive(e.left) && isPrimitive(e.right)) {
                const pair = [e.left, e.right];
                return simplifyUnusedArgs(ctx, pair[0..]);
            }
            if ((e.op == .bin_loose_eq || e.op == .bin_loose_ne)
                && std.meta.activeTag(e.right.data) == .e_number && !isZero(e.right)) {
                const right = Expr.init(ExprData{ e_number: 0.0 }, e.right.loc);
                const node = store.allocNode(EBinary, EBinary{ op: e.op, left: e.left, right: right });
                return Expr.init(ExprData{ e_binary: node }, expr.loc);
            }
            return expr;
        }
        .bin_logical_and, .bin_logical_or, .bin_nullish_coalescing => {
            const right_opt = simplifyUnusedExpr(ctx, e.right);
            if (right_opt == null) return simplifyUnusedExpr(ctx, e.left);
            const right = right_opt.?;

            if (ctx.shouldMangle() && e.op != .bin_nullish_coalescing) {
                const left = simplifyBooleanExpr(ctx, e.left);
                if (nc := nullCheck(left)) {
                    if (nc.is_null == (e.op == .bin_logical_or) && variableOf(nc.target) != null) {
                        if (chain := tryToInsertOptionalChain(ctx.*, nc.target, right)) return chain;
                    }
                }
                return withOperands(store, expr, e, left, right);
            }
            return withOperands(store, expr, e, e.left, right);
        }
        .bin_add => {
            if (ctx.shouldMangle()) {
                return simplifyUnusedStringAdditionChain(store, expr, ctx.stackCheck()) ?? expr;
            }
            return expr;
        }
        else => return expr,
    }
}

struct CommaFrame { expr: Expr, node: EBinary }

/// A loop, because these chains get too long for the stack.
fn simplifyUnusedCommaChain(ctx: *HelperContext, expr_in: Expr): Expr? {
    const store = unsafe { ctx.store };
    let chain = OwnedBuf<CommaFrame>.init();
    let expr = expr_in;
    while (true) {
        switch (expr.data) {
            .e_binary => |b| {
                const e = unsafe { b.* };
                if (e.op == .bin_strict_eq || e.op == .bin_strict_ne || e.op == .bin_comma) {
                    chain.push(CommaFrame{ expr: expr, node: e });
                    expr = e.left;
                } else {
                    break;
                }
            }
            else => break,
        }
    }

    let result = simplifyUnusedExpr(ctx, expr);
    while (frame := chain.pop()) {
        const right_res = simplifyUnusedExpr(ctx, frame.node.right);
        if (result != null && right_res != null && frame.node.op == .bin_comma) {
            result = withOperands(store, frame.expr, frame.node, result.?, right_res.?);
        } else {
            result = joinWithComma(store, result, right_res);
        }
    }
    return result;
}

/// "`a${b}c${+d}`" => "`${b}`, +d"
fn simplifyUnusedTemplate(ctx: *HelperContext, e: ETemplate): Expr? {
    const store = unsafe { ctx.store };
    let result: Expr? = null;
    let i: usize = 0;
    while (i < e.parts.len) {
        const first = e.parts[i];
        if (isPrimitive(first.value)) {
            result = joinWithComma(store, result, simplifyUnusedExpr(ctx, first.value));
            i += 1;
        } else {
            let run_end: usize = i + 1;
            while (run_end < e.parts.len && !isPrimitive(e.parts[run_end].value)) run_end += 1;
            let parts_buf = OwnedBuf<TemplatePart>.init();
            parts_buf.reserve(run_end - i);
            let k: usize = i;
            while (k < run_end) : (k += 1) {
                parts_buf.push(TemplatePart{ value: e.parts[k].value, tail: EString{} });
            }
            const parts = store.allocSlice(TemplatePart, parts_buf.slice());
            const node = store.allocNode(ETemplate, ETemplate{ tag: e.tag, head: EString{}, parts: parts });
            result = joinWithComma(store, result, Expr.init(ExprData{ e_template: node }, first.value.loc));
            i = run_end;
        }
    }
    return result;
}

/// `null` unless this adds strings.
fn simplifyUnusedStringAdditionChain(store: *AstStore, expr: Expr, stack_check: StackCheck): Expr? {
    switch (expr.data) {
        .e_string => |s| {
            if (unsafe { s.*.isBlank() }) return expr;
            const empty_str = store.allocNode(EString, EString{});
            return Expr.init(ExprData{ e_string: empty_str }, expr.loc);
        }
        .e_binary => |b| {
            const e = unsafe { b.* };
            if (e.op != .bin_add || !stack_check.isSafeToRecurse()) return null;
            const left = simplifyUnusedStringAdditionChain(store, e.left, stack_check.next());
            const right_is_str = std.meta.activeTag(e.right.data) == .e_string;
            if (l := left) {
                if (right_is_str) return l;
                return withOperands(store, expr, e, l, e.right);
            }
            if (right_is_str) {
                if (r := simplifyUnusedStringAdditionChain(store, e.right, stack_check.next())) {
                    return withOperands(store, expr, e, e.left, r);
                }
            }
            return null;
        }
        else => return null,
    }
}

fn variableOf(expr: Expr): Ref? {
    switch (expr.data) {
        .e_identifier => |id| return if (!id.must_keep_due_to_with_stmt) id.ref_ else null,
        else => return null,
    }
}
fn isSameVariable(a: Expr, b: Expr): bool {
    if (ra := variableOf(a)) { if (rb := variableOf(b)) return ra.eql(rb); }
    return false;
}
fn nullCheck(expr: Expr): NullCheck? {
    switch (expr.data) {
        .e_binary => |b| {
            const e = unsafe { b.* };
            if ((e.op == .bin_loose_eq || e.op == .bin_loose_ne) && std.meta.activeTag(e.right.data) == .e_null) {
                return NullCheck{ target: e.left, is_null: e.op == .bin_loose_eq };
            }
            return null;
        }
        else => return null,
    }
}

/// The rules for a binary operator whose operands are not both constant.
pub fn mangleBinaryExpr(store: *AstStore, expr: Expr, e: EBinary): Expr {
    let op = e.op;
    let left = e.left;
    let right = e.right;

    switch (op) {
        .bin_comma => return expr,
        .bin_loose_eq, .bin_loose_ne, .bin_strict_eq, .bin_strict_ne => {
            if (canChangeStrictToLoose(left.data, right.data)) {
                const is_equal = op == .bin_loose_eq || op == .bin_strict_eq;
                switch (right.data) {
                    .e_boolean => |val| return if (val == is_equal) left else exprNot(store, left),
                    else => {}
                }
                op = if (is_equal) .bin_loose_eq else .bin_loose_ne;
            }
        }
        .bin_logical_and, .bin_logical_or, .bin_nullish_coalescing => {
            if (operandsOf(right, op) != null) {
                return joinWithLeftAssociativeOp(store, op, left, right);
            }
            if (op == .bin_logical_or) {
                if (pair := isBinaryNullAndUndefined(left, right, .bin_strict_eq)) {
                    op = .bin_loose_eq;
                    left = pair.left;
                    right = pair.right;
                }
            } else if (op == .bin_logical_and) {
                if (pair := isBinaryNullAndUndefined(left, right, .bin_strict_ne)) {
                    op = .bin_loose_ne;
                    left = pair.left;
                    right = pair.right;
                }
            }
        }
        else => {}
    }

    // "(a, b) + c" => "a, b + c"
    if (pair := operandsOf(left, .bin_comma)) {
        return binary(store, .bin_comma, pair.left, binary(store, op, pair.right, right));
    }

    if (op == e.op) return expr;
    const node = store.allocNode(EBinary, EBinary{ op: op, left: left, right: right });
    return Expr.init(ExprData{ e_binary: node }, expr.loc);
}

fn isBinaryNullAndUndefined(left: Expr, right: Expr, op: OpCode): ExprPair? {
    const a = operandsOf(left, op) ?? return null;
    const b = operandsOf(right, op) ?? return null;
    if (!isSameVariable(a.left, b.left)) return null;
    const ta = std.meta.activeTag(a.right.data);
    const tb = std.meta.activeTag(b.right.data);
    if (ta == .e_null && tb == .e_undefined) return a;
    if (ta == .e_undefined && tb == .e_null) return b;
    return null;
}

pub fn canChangeStrictToLoose(left: ExprData, right: ExprData): bool {
    const r = right.knownPrimitive();
    return r != .unknown && r != .mixed && left.knownPrimitive() == r;
}

pub fn valuesLookTheSame(ctx: HelperContext, left: Expr, right: Expr): bool {
    if (!ctx.stackCheck().isSafeToRecurse()) return false;
    const ldata = left.unwrapInlined().data;
    const rdata = right.unwrapInlined().data;
    if (std.meta.activeTag(ldata) != std.meta.activeTag(rdata)) return false;
    const next_ctx = HelperContext{ store: ctx.store, stack_check: ctx.stack_check.next(), should_mangle_flag: ctx.should_mangle_flag, callbacks: ctx.callbacks };
    switch (ldata) {
        .e_identifier => |a| return a.ref_.eql(rdata.e_identifier.ref_),
        .e_dot => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_dot.* };
            return a.optional_chain == b.optional_chain && a.can_be_removed_if_unused == b.can_be_removed_if_unused
                && std.mem.eql(u8, a.name, b.name) && valuesLookTheSame(next_ctx, a.target, b.target);
        }
        .e_index => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_index.* };
            return a.optional_chain == b.optional_chain && valuesLookTheSame(next_ctx, a.index, b.index) && valuesLookTheSame(next_ctx, a.target, b.target);
        }
        .e_if => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_if.* };
            return valuesLookTheSame(next_ctx, a.test, b.test) && valuesLookTheSame(next_ctx, a.yes, b.yes) && valuesLookTheSame(next_ctx, a.no, b.no);
        }
        .e_unary => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_unary.* };
            return a.op == b.op && a.flags.eql(b.flags) && valuesLookTheSame(next_ctx, a.value, b.value);
        }
        .e_binary => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_binary.* };
            return a.op == b.op && valuesLookTheSame(next_ctx, a.right, b.right) && valuesLookTheSame(next_ctx, a.left, b.left);
        }
        .e_call => |ap| return callsLookTheSame(next_ctx, unsafe { ap.* }, unsafe { rdata.e_call.* }, 0),
        .e_null, .e_undefined => return true,
        .e_boolean => |a| return a == rdata.e_boolean,
        .e_number => |a| return @as(u64, @bitCast(a)) == @as(u64, @bitCast(rdata.e_number)),
        .e_big_int => |a| return std.mem.eql(u8, a.value, rdata.e_big_int.value),
        .e_string => |ap| {
            const a = unsafe { ap.* };
            const b = unsafe { rdata.e_string.* };
            return a.len() == b.len() && a.is_utf8 == b.is_utf8 && std.mem.eql(u8, a.bytes, b.bytes);
        }
        else => return false,
    }
}

fn callsLookTheSame(ctx: HelperContext, a: ECall, b: ECall, ignored_args: usize): bool {
    if (a.optional_chain != b.optional_chain || a.kind != b.kind || a.can_be_unwrapped_if_unused != b.can_be_unwrapped_if_unused
        || a.args.len != b.args.len || !valuesLookTheSame(ctx, a.target, b.target)) return false;
    let i: usize = ignored_args;
    while (i < a.args.len) : (i += 1) { if (!valuesLookTheSame(ctx, a.args[i], b.args[i])) return false; }
    return true;
}

pub fn isOptionalChain(expr: Expr): bool {
    switch (expr.data) {
        .e_dot => |e| return unsafe { e.*.optional_chain != null },
        .e_index => |e| return unsafe { e.*.optional_chain != null },
        .e_call => |e| return unsafe { e.*.optional_chain != null },
        else => return false,
    }
}

fn linkOptionalChain(ctx: HelperContext, test: Expr, target: Expr, chain: OptionalChain?): LinkResult? {
    if (valuesLookTheSame(ctx, test, target)) return LinkResult{ target: target, chain: .start };
    if (chain == null && isOptionalChain(target)) return null;
    const next_ctx = HelperContext{ store: ctx.store, stack_check: ctx.stack_check.next(), should_mangle_flag: ctx.should_mangle_flag, callbacks: ctx.callbacks };
    const next_target = tryToInsertOptionalChain(next_ctx, test, target) ?? return null;
    return LinkResult{ target: next_target, chain: chain ?? .continuation };
}

/// "a.b.c" => "a?.b.c" if `test` is "a"
fn tryToInsertOptionalChain(ctx: HelperContext, test: Expr, expr: Expr): Expr? {
    if (!ctx.stackCheck().isSafeToRecurse()) return null;
    const store = unsafe { ctx.store };

    switch (expr.data) {
        .e_dot => |dp| {
            const e = unsafe { dp.* };
            if (e.is_import_property_use) return null;
            const res = linkOptionalChain(ctx, test, e.target, e.optional_chain) ?? return null;
            const node = store.allocNode(EDot, EDot{
                target: res.target, name: e.name, optional_chain: res.chain,
                can_be_removed_if_unused: e.can_be_removed_if_unused, is_import_property_use: e.is_import_property_use,
            });
            return Expr.init(ExprData{ e_dot: node }, expr.loc);
        }
        .e_index => |ip| {
            const e = unsafe { ip.* };
            if (e.is_import_property_use || std.meta.activeTag(e.index.data) == .e_private_identifier) return null;
            const res = linkOptionalChain(ctx, test, e.target, e.optional_chain) ?? return null;
            const node = store.allocNode(EIndex, EIndex{
                target: res.target, index: e.index, optional_chain: res.chain, is_import_property_use: e.is_import_property_use,
            });
            return Expr.init(ExprData{ e_index: node }, expr.loc);
        }
        .e_call => |cp| {
            const e = unsafe { cp.* };
            if (e.kind == .direct_eval || e.kind == .drops_this || e.can_be_unwrapped_if_unused != .never) return null;
            const res = linkOptionalChain(ctx, test, e.target, e.optional_chain) ?? return null;
            const args = store.allocSlice(Expr, e.args);
            const node = store.allocNode(ECall, ECall{
                target: res.target, args: args, optional_chain: res.chain,
                kind: e.kind, can_be_unwrapped_if_unused: e.can_be_unwrapped_if_unused,
            });
            return Expr.init(ExprData{ e_call: node }, expr.loc);
        }
        else => return null,
    }
}

pub const MAX_NESTING: usize = 128;
fn isTooDeep(expr: Expr, depth: usize): bool {
    switch (expr.data) {
        .e_if => |ip| { if (depth == MAX_NESTING) return true; const e = unsafe { ip.* }; return isTooDeep(e.no, depth + 1) || isTooDeep(e.yes, depth + 1) || isTooDeep(e.test, depth + 1); }
        .e_binary => |bp| { if (depth == MAX_NESTING) return true; const e = unsafe { bp.* }; return isTooDeep(e.left, depth + 1) || isTooDeep(e.right, depth + 1); }
        else => return false,
    }
}
pub fn isNestedTooDeep(expr: Expr): bool { return isTooDeep(expr, 0); }
fn makeIf(store: *AstStore, loc: Loc, test: Expr, yes: Expr, no: Expr): Expr {
    return Expr.init(ExprData{ e_if: store.allocNode(EIf, EIf{ test: test, yes: yes, no: no }) }, loc);
}

/// The shortest way to write "test ? yes : no".
pub fn mangleIfExpr(ctx: *HelperContext, loc: Loc, test_in: Expr, yes_in: Expr, no_in: Expr): Expr {
    const store = unsafe { ctx.store };
    let test = test_in;
    let yes = yes_in;
    let no = no_in;

    if (!ctx.stackCheck().isSafeToRecurse() || isNestedTooDeep(no)) {
        return makeIf(store, loc, test, yes, no);
    }

    // "(a, b) ? c : d" => "a, b ? c : d"
    if (pair := operandsOf(test, .bin_comma)) {
        return binary(store, .bin_comma, pair.left, mangleIfExpr(ctx, pair.right.loc, pair.right, yes, no));
    }

    // "!a ? b : c" => "a ? c : b"
    if (val := operandOf(test, .un_not)) {
        const tmp = yes;
        test = val;
        yes = no;
        no = tmp;
    }

    // "a ? b : b" => "a, b"
    if (valuesLookTheSame(ctx.*, yes, no)) {
        return if (ctx.canBeRemovedIfUnused(test)) yes else binary(store, .bin_comma, test, yes);
    }

    // "a ? true : false" => "!!a", "a ? false : true" => "!a"
    if (std.meta.activeTag(yes.data) == .e_boolean && std.meta.activeTag(no.data) == .e_boolean) {
        const yv = yes.data.e_boolean;
        const nv = no.data.e_boolean;
        if (yv != nv) {
            return if (yv) exprNot(store, exprNot(store, test)) else exprNot(store, test);
        }
    }

    // "a ? a : b" => "a || b", "a ? b : a" => "a && b"
    if (isSameVariable(test, yes)) return joinWithOr(store, test, no);
    if (isSameVariable(test, no)) return joinWithAnd(store, test, yes);

    // "a ? b ? c : d : d" => "a && b ? c : d"
    switch (yes.data) {
        .e_if => |ip| {
            const inner = unsafe { ip.* };
            if (valuesLookTheSame(ctx.*, inner.no, no)) {
                return makeIf(store, loc, joinWithAnd(store, test, inner.test), inner.yes, no);
            }
        }
        else => {}
    }

    // "a ? b : c ? b : d" => "a || c ? b : d"
    switch (no.data) {
        .e_if => |ip| {
            const inner = unsafe { ip.* };
            if (valuesLookTheSame(ctx.*, yes, inner.yes)) {
                return makeIf(store, loc, joinWithOr(store, test, inner.test), yes, inner.no);
            }
        }
        else => {}
    }

    // "a ? c : (b, c)" => "(a || b), c", "a ? c : b && c" => "(a || b) && c"
    switch (no.data) {
        .e_binary => |bp| {
            const inner = unsafe { bp.* };
            if ((inner.op == .bin_comma || inner.op == .bin_logical_and) && valuesLookTheSame(ctx.*, yes, inner.right)) {
                return binary(store, inner.op, joinWithOr(store, test, inner.left), inner.right);
            }
        }
        else => {}
    }

    // "a ? (b, c) : c" => "(a && b), c", "a ? b || c : c" => "(a && b) || c"
    switch (yes.data) {
        .e_binary => |bp| {
            const inner = unsafe { bp.* };
            if ((inner.op == .bin_comma || inner.op == .bin_logical_or) && valuesLookTheSame(ctx.*, inner.right, no)) {
                return binary(store, inner.op, joinWithAnd(store, test, inner.left), inner.right);
            }
        }
        else => {}
    }

    // "a ? b(c, d) : b(e, d)" => "b(a ? c : e, d)"
    if (std.meta.activeTag(yes.data) == .e_call && std.meta.activeTag(no.data) == .e_call) {
        const y = unsafe { yes.data.e_call.* };
        const n = unsafe { no.data.e_call.* };
        if (y.args.len > 0 && n.args.len > 0
            && isSpread(y.args[0]) == isSpread(n.args[0])
            && callsLookTheSame(ctx.*, y, n, 1)
            && ctx.canBeRemovedIfUnused(test)
            && ctx.canBeRemovedIfUnused(y.target)
            && !ctx.awaitsInlining(test)) {
            let first: Expr = undefined;
            if (isSpread(y.args[0]) && isSpread(n.args[0])) {
                const ys = unsafe { y.args[0].data.e_spread.* };
                const ns = unsafe { n.args[0].data.e_spread.* };
                const val = mangleIfExpr(ctx, loc, test, ys.value, ns.value);
                const sp = store.allocNode(ESpread, ESpread{ value: val });
                first = Expr.init(ExprData{ e_spread: sp }, loc);
            } else {
                first = mangleIfExpr(ctx, loc, test, y.args[0], n.args[0]);
            }
            let args_buf = OwnedBuf<Expr>.init();
            args_buf.reserve(y.args.len);
            args_buf.push(first);
            if (y.args.len > 1) args_buf.appendSlice(y.args[1..]);
            const args = store.allocSlice(Expr, args_buf.slice());
            const call_node = store.allocNode(ECall, ECall{
                target: y.target, args: args, optional_chain: y.optional_chain,
                kind: y.kind, can_be_unwrapped_if_unused: y.can_be_unwrapped_if_unused,
            });
            return Expr.init(ExprData{ e_call: call_node }, loc);
        }
    }

    if (nc := nullCheck(test)) {
        if (ctx.canBeRemovedIfUnused(nc.target)) {
            const when_null = if (nc.is_null) yes else no;
            const when_non_null = if (nc.is_null) no else yes;
            if (valuesLookTheSame(ctx.*, nc.target, when_non_null)) {
                return joinWithLeftAssociativeOp(store, .bin_nullish_coalescing, nc.target, when_null);
            }
            if (std.meta.activeTag(when_null.data) == .e_undefined) {
                if (chain := tryToInsertOptionalChain(ctx.*, nc.target, when_non_null)) return chain;
            }
        }
    }

    return makeIf(store, loc, test, yes, no);
}

fn arrayLiteralOfSpread(value: Expr): (*const EArray!)? {
    switch (value.data) {
        .e_spread => |sp| {
            switch (unsafe { sp.*.value.data }) { .e_array => |arr| return arr, else => return null }
        }
        else => return null,
    }
}

/// "[1, ...[2, 3], 4]" => "[1, 2, 3, 4]"
pub fn inlineSpreadsOfArrayLiterals(store: *AstStore, values: []const Expr): ([]const Expr)? {
    let has_any = false;
    for (v of values) {
        if (arrayLiteralOfSpread(v) != null) { has_any = true; break; }
    }
    if (!has_any) return null;

    let result = OwnedBuf<Expr>.init();
    for (v of values) {
        if (arr_ptr := arrayLiteralOfSpread(v)) {
            const arr = unsafe { arr_ptr.* };
            for (item of arr.items) {
                if (std.meta.activeTag(item.data) == .e_missing) {
                    result.push(Expr.init(ExprData{ e_undefined: {} }, item.loc));
                } else {
                    result.push(item);
                }
            }
        } else {
            result.push(v);
        }
    }
    return store.allocSlice(Expr, result.slice());
}

pub fn inlineSpreadsInArguments(store: *AstStore, args: []const Expr): ([]const Expr)? {
    // V8 does not parse a call with 65,535 arguments, but it spreads more than that.
    if (inlined := inlineSpreadsOfArrayLiterals(store, args)) {
        return if (inlined.len < 65000) inlined else null;
    }
    return null;
}

fn canBeInlinedInObjectSpread(prop: Property): bool {
    switch (prop.kind) {
        .spread => return true,
        .normal => {
            if (prop.flags.contains(PropertyFlags.IS_METHOD)) return false;
            if (prop.flags.contains(PropertyFlags.IS_COMPUTED)) return true;
            if (k := prop.key) {
                switch (k.data) {
                    .e_string => |s| return !unsafe { s.*.eqlBytes("__proto__") },
                    else => return true,
                }
            }
            return true;
        }
        else => return false,
    }
}

/// "{a, ...{b, c}, d}" => "{a, b, c, d}"
pub fn mangleObjectSpread(store: *AstStore, properties: []const Property): []const Property {
    let result = OwnedBuf<Property>.init();
    result.reserve(properties.len);
    for (prop of properties) {
        if (prop.kind == .spread) {
            if (val := prop.value) {
                switch (val.data) {
                    .e_boolean, .e_null, .e_undefined, .e_number, .e_big_int, .e_reg_exp, .e_function, .e_arrow => continue,
                    .e_object => |op| {
                        const obj = unsafe { op.* };
                        let all_ok = true;
                        for (inner of obj.properties) {
                            if (!canBeInlinedInObjectSpread(inner)) { all_ok = false; break; }
                        }
                        if (all_ok) {
                            result.appendSlice(obj.properties);
                            continue;
                        }
                    }
                    else => {}
                }
            }
        }
        result.push(prop);
    }
    return store.allocSlice(Property, result.slice());
}
