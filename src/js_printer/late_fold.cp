// Source: bun-v1.5.0 src/js_printer/late_fold.rs | Eco: decouple
//! Inlines what is only known after linking, and folds the operators around it.
//!
//! This runs after tree shaking. `do_step5` has dropped the uses of a constant and the calls of an
//! empty or identity function, so each of those must be replaced here. Chunks share the AST: nothing is mutated.

import kv from "../ast/known_value.cp";

pub const Loc = kv.Loc;
pub const Ref = kv.Ref;
pub const StackCheck = kv.StackCheck;
pub const OpCode = kv.OpCode;

pub enum OptionalChain { start, continuation }
pub enum Equality { unknown, equal, not_equal }
pub enum SymbolKind { unbound, class_sym, constant, other }

pub struct ExprFlag { static const PARENT_WAS_UNARY_OR_BINARY_OR_IF_TEST: u16 = 1 << 0; static const EXPR_RESULT_IS_UNUSED: u16 = 1 << 1; }
pub struct ExprFlagSet {
    bits: u16 = 0,
    fn contains(mask: u16): bool { return (_.bits & mask) == mask; }
    fn remove(*_, mask: u16): bool { const had = (_.bits & mask) == mask; _.bits &= ~mask; return had; }
}
pub struct SymbolInfo {
    kind: SymbolKind = .other, has_link: bool = false, is_empty_function: bool = false,
    is_identity_function: bool = false, can_inline_imported_const: bool = false, calls_are_kept: bool = false,
}
pub struct EString {
    bytes: []const u8 = "", is_utf8: bool = true, has_next: bool = false,
    fn eqlComptime(other: []const u8): bool { return _.is_utf8 && std.mem.eql(u8, _.bytes, other); }
    fn shallowClone(): EString { return EString{ bytes: _.bytes, is_utf8: _.is_utf8, has_next: false }; }
}
pub struct EIdentifier { ref_: Ref = Ref{} }
pub struct EImportIdentifier { ref_: Ref = Ref{} }
pub struct EDot { target: Expr, name: []const u8 = "", name_loc: Loc = Loc.EMPTY, optional_chain: OptionalChain? = null, is_import_property_use: bool = false }
pub struct EIndex { target: Expr, index: Expr, optional_chain: OptionalChain? = null, is_import_property_use: bool = false }
pub struct ECall { target: Expr, args: []const Expr = [] }
pub struct ESpread { value: Expr }
pub struct EUnary { op: OpCode, value: Expr }
pub struct EBinary { op: OpCode, left: Expr, right: Expr }
pub struct EIf { test: Expr, yes: Expr, no: Expr }
pub struct EInlinedEnum { value: Expr, comment: []const u8 = "" }
pub union(enum) TemplateContents { cooked: EString, raw: []const u8 }
pub struct TemplatePart { value: Expr, tail_loc: Loc = Loc.EMPTY, tail: TemplateContents }
pub struct ETemplate { tag: Expr? = null, head: TemplateContents, parts: []const TemplatePart = [] }

pub union(enum) ExprData {
    e_empty: void, e_undefined: void, e_boolean: bool, e_number: f64, e_string: *const EString!,
    e_identifier: EIdentifier, e_import_identifier: EImportIdentifier, e_dot: *const EDot!,
    e_index: *const EIndex!, e_call: *const ECall!, e_spread: *const ESpread!, e_unary: *const EUnary!,
    e_binary: *const EBinary!, e_if: *const EIf!, e_template: *const ETemplate!,
    e_inlined_enum: *const EInlinedEnum!, e_anonymous_named: void, e_other: void,

    fn toNumber(): f64? {
        switch (_) {
            .e_number n => return n,
            .e_boolean b => return if (b) 1.0 else 0.0,
            .e_undefined => return std.math.nan(f64),
            else => return null,
        }
    }
    fn asEString(): (*const EString!)? {
        switch (_) { .e_string s => return s, else => return null }
    }
}

pub struct Expr {
    data: ExprData = .e_empty,
    loc: Loc = Loc.EMPTY,
    static const EMPTY: Expr = Expr{ data: .e_empty, loc: Loc.EMPTY };

    fn isEmpty(): bool { switch (_.data) { .e_empty => return true, else => return false } }
    fn isAnonymousNamed(): bool { switch (_.data) { .e_anonymous_named => return true, else => return false } }
    fn isString(): bool { switch (_.data) { .e_string => return true, else => return false } }
    fn unwrapInlined(): Expr { switch (_.data) { .e_inlined_enum e => return unsafe { e.value }, else => return _ } }
}

pub union(enum) StmtData { s_expr: Expr, s_other: void }
pub struct Stmt { data: StmtData = .s_other, loc: Loc = Loc.EMPTY }
pub union(enum) InlinedEnumValueDecoded { number: f64, str: *const EString! }

/// Owned growable typed buffer with deterministic RAII `~init()`.
pub struct OwnedBuf<T> {
    ptr: [*]T! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): OwnedBuf<T> { return OwnedBuf<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; } }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T { return if (_.len_val == 0) [] else unsafe { _.ptr[0.._.len_val] }; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    fn reserve(*_, add: usize) {
        const needed = _.len_val + add;
        if (needed <= _.cap_val) return;
        let next_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(T, next_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], next_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
        }
        _.cap_val = next_cap;
    }
    fn push(*_, item: T) { _.reserve(1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn pop(*_): T? { if (_.len_val == 0) return null; _.len_val -= 1; return unsafe { _.ptr[_.len_val] }; }
    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(items.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + items.len], items); }
        _.len_val += items.len;
    }
}

struct AllocBlock { ptr: [*]u8!, len: usize }

/// Owned bump store for newly folded AST nodes with deterministic RAII `~init()`.
pub struct FoldStore {
    blocks: OwnedBuf<AllocBlock>,
    static fn init(): FoldStore { return FoldStore{ blocks: OwnedBuf<AllocBlock>.init() }; }
    ~init() {
        let i: usize = 0;
        while (i < _.blocks.len()) : (i += 1) { const blk = unsafe { _.blocks.ptr[i] }; unsafe { std.heap.c_allocator.free(blk.ptr[0..blk.len]); } }
    }
    fn allocNode(*_, comptime T: type, val: T): *const T! {
        let mem = unsafe { std.heap.c_allocator.alloc(T, 1) catch @panic("OOM") };
        mem[0] = val;
        _.blocks.push(AllocBlock{ ptr: unsafe { @as([*]u8!, @ptrCast(mem.ptr)) }, len: @sizeOf(T) });
        return unsafe { @as(*const T!, &mem[0]) };
    }
    fn allocSlice(*_, comptime T: type, items: []const T): []const T {
        if (items.len == 0) return [];
        const mem = unsafe { std.heap.c_allocator.alloc(T, items.len) catch @panic("OOM") };
        unsafe { @memcpy(mem, items); }
        _.blocks.push(AllocBlock{ ptr: unsafe { @as([*]u8!, @ptrCast(mem.ptr)) }, len: items.len * @sizeOf(T) });
        return mem;
    }
}

pub fn referencedSymbol(expr: Expr): Ref? {
    switch (expr.data) { .e_identifier id => return id.ref_, .e_import_identifier id => return id.ref_, else => return null }
}
pub fn mayBeImportedName(index: Expr): bool {
    switch (index.data) { .e_dot, .e_import_identifier => return true, else => return false }
}
pub fn approximatePrintedIntCharCount(int_value: f64): f64 {
    return 1.0 + @max(0.0, @floor(@log10(@abs(int_value)))) + (if (int_value < 0.0) 1.0 else 0.0);
}
fn areIntegersUpTo(left: f64, right: f64, max_val: f64): bool {
    return left == @trunc(left) && @abs(left) <= max_val && right == @trunc(right) && @abs(right) <= max_val;
}
fn isNotLonger(left: f64, right: f64, result: f64, op_len: usize): bool {
    return approximatePrintedIntCharCount(result) <= approximatePrintedIntCharCount(left) + f64(op_len) + approximatePrintedIntCharCount(right);
}

/// For the operators that `fold_binary_operator` has.
pub fn shouldFoldBinaryOperatorWhenMinifying(binary: EBinary): bool {
    const left = switch (binary.left.data) { .e_number n => n, else => return true };
    const right = switch (binary.right.data) { .e_number n => n, else => return true };
    const shift: u5 = @truncate(@as(u32, @bitCast(kv.toInt32(right))));
    switch (binary.op) {
        .bin_shr, .bin_bitwise_and, .bin_bitwise_or, .bin_bitwise_xor,
        .bin_lt, .bin_gt, .bin_le, .bin_ge => return true,
        .bin_add, .bin_sub => return areIntegersUpTo(left, right, 4294967295.0),
        .bin_mul => return areIntegersUpTo(left, right, 255.0),
        .bin_div => return right == 0.0,
        .bin_shl => return isNotLonger(left, right, f64(kv.toInt32(left) << shift), 2),
        .bin_ushr => return isNotLonger(left, right, f64(@as(u32, @bitCast(kv.toInt32(left))) >> shift), 3),
        else => return false,
    }
}

/// Decoupled callbacks to host printer / AST services.
pub struct LateFoldHost {
    ctx: *!,
    has_const_values: bool = false,
    const_values_empty: bool = true,
    follow_symbol_fn: *const fn (*!, Ref) Ref,
    get_symbol_fn: *const fn (*!, Ref) SymbolInfo?,
    get_const_value_fn: *const fn (*!, Ref) Expr?,
    get_imported_enum_fn: *const fn (*!, Expr, []const u8) InlinedEnumValueDecoded?,
    import_ref_fn: *const fn (*!, Expr) Ref?,
    is_identifier_fn: *const fn ([]const u8) bool,
    simplify_unused_expr_fn: *const fn (*!, Expr) Expr?,
    simplify_unused_args_fn: *const fn (*!, []const Expr) Expr?,
    is_nested_too_deep_fn: *const fn (Expr) bool,
    constant_truthiness_fn: *const fn (Expr, StackCheck) bool?,
    eql_fn: *const fn (*!, ExprData, ExprData, bool) Equality,
    fold_string_add_fn: *const fn (*!, Expr, Expr) Expr?,
    fold_logical_fn: *const fn (EBinary, StackCheck) Expr?,
    fold_binary_fn: *const fn (*!, Loc, EBinary) Expr?,
    fold_template_fn: *const fn (*!, ETemplate, Loc) Expr,
}

struct BinaryChainItem { node: *const EBinary!, loc: Loc }

pub struct LateFoldPrinter {
    host: LateFoldHost,
    store: FoldStore,
    stack_check: StackCheck = StackCheck{},
    stack_overflowed: bool = false,

    static fn init(host: LateFoldHost): LateFoldPrinter {
        return LateFoldPrinter{ host: host, store: FoldStore.init(), stack_check: StackCheck{}, stack_overflowed: false };
    }
    ~init() { _.store.~init(); }

    fn foldsLate(): bool { return _.host.has_const_values; }

    fn needsLateFold(expr: Expr, flags: *ExprFlagSet): bool {
        const had_parent = flags.remove(ExprFlag.PARENT_WAS_UNARY_OR_BINARY_OR_IF_TEST);
        const is_foldable = switch (expr.data) { .e_unary, .e_binary, .e_if, .e_template => true, else => false };
        return !(had_parent && is_foldable) && _.mayFold(expr);
    }

    /// A quick way to tell that `tryLateFold` finds nothing, as it does for nearly every expression.
    fn mayFold(root: Expr): bool {
        let cur = root;
        while (true) {
            switch (cur.data) {
                .e_identifier id => return _.mayBeImportedConst(id.ref_),
                .e_import_identifier id => return _.mayBeImportedConst(id.ref_),
                .e_dot e => return unsafe { e.is_import_property_use },
                .e_index e => {
                    if (unsafe { e.is_import_property_use }) return true;
                    const idx = unsafe { e.index };
                    if (mayBeImportedName(idx)) cur = idx else return false;
                },
                .e_call e => {
                    if (ref_ := referencedSymbol(unsafe { e.target })) {
                        if (sym := _.host.get_symbol_fn(_.host.ctx, ref_)) {
                            return sym.has_link || sym.is_empty_function || sym.is_identity_function;
                        }
                    }
                    return false;
                },
                .e_unary e => cur = unsafe { e.value },
                .e_if e => cur = unsafe { e.test },
                .e_binary, .e_template => return _.mayFoldOperands(cur),
                else => return false,
            }
        }
    }

    fn mayFoldOperands(root: Expr): bool {
        if (!_.stack_check.isSafeToRecurse()) return true;
        let cur = root;
        while (true) {
            switch (cur.data) {
                .e_binary e => {
                    if (_.mayFold(unsafe { e.right })) return true;
                    cur = unsafe { e.left };
                },
                .e_template e => {
                    if (unsafe { e.tag != null }) return false;
                    for (part of unsafe { e.parts }) if (_.mayFold(part.value)) return true;
                    return false;
                },
                else => return _.mayFold(cur),
            }
        }
    }

    fn mayBeImportedConst(ref_: Ref): bool {
        if (!_.host.has_const_values || _.host.const_values_empty) return false;
        if (sym := _.host.get_symbol_fn(_.host.ctx, ref_)) return sym.can_inline_imported_const;
        return false;
    }

    fn joinWithComma(*_, left: Expr, right: Expr): Expr {
        if (left.isEmpty()) return right;
        if (right.isEmpty()) return left;
        const bin = _.store.allocNode(EBinary, EBinary{ op: .bin_comma, left: left, right: right });
        return Expr{ data: .{ .e_binary = bin }, loc: left.loc };
    }

    /// What `print_expr` prints in place of `expr`.
    fn lateFoldWithFlags(*_, expr: Expr, flags: ExprFlagSet): Expr {
        if (flags.contains(ExprFlag.EXPR_RESULT_IS_UNUSED)) return _.lateFold(_.lateFoldUnused(expr) ?? Expr{ data: .e_undefined, loc: expr.loc });
        return _.lateFold(expr);
    }
    fn lateFold(*_, expr: Expr): Expr {
        if (!_.foldsLate() || !_.mayFold(expr)) return expr;
        return _.tryLateFold(expr) ?? expr;
    }
    /// Like `lateFold` for a value that is not used. `null` if nothing is left of it.
    fn lateFoldUnused(*_, expr: Expr): Expr? {
        if (_.foldsLate() && _.mayFold(expr)) { if (folded := _.tryLateFold(expr)) return _.host.simplify_unused_expr_fn(_.host.ctx, folded); }
        return expr;
    }
    /// Whether a statement list can leave `stmt` out.
    fn canOmitStatement(*_, stmt: Stmt): bool {
        if (!_.foldsLate()) return false;
        switch (stmt.data) { .s_expr val => return _.lateFoldUnused(val) == null, else => return false }
    }

    /// The plain key that a computed key turns into.
    fn lateFoldKey(*_, key: Expr): Expr? {
        const is_dot = switch (key.data) { .e_dot => true, else => false };
        if (!_.foldsLate() && !is_dot) return null;
        const raw = _.tryLateFold(key);
        if (raw == null) return null;
        const folded = raw.?.unwrapInlined();
        switch (folded.data) {
            .e_number => return folded,
            // These mean something else without the brackets.
            .e_string s => {
                const name = unsafe { s.* };
                if (!name.eqlComptime("__proto__") && !name.eqlComptime("constructor")
                    && !name.eqlComptime("#constructor") && !name.eqlComptime("prototype")) return folded;
                return null;
            },
            else => return null,
        }
    }

    fn importedConstValue(expr: Expr): Expr? {
        if (!_.host.has_const_values) return null;
        const ref_opt = referencedSymbol(expr);
        if (ref_opt == null) return null;
        const ref_ = ref_opt.?;
        if (!_.mayBeImportedConst(ref_)) return null;
        const val_opt = _.host.get_const_value_fn(_.host.ctx, _.host.follow_symbol_fn(_.host.ctx, ref_));
        if (val_opt == null) return null;
        return Expr{ data: val_opt.?.data, loc: expr.loc };
    }

    /// `null` if nothing changes.
    fn tryLateFold(*_, expr: Expr): Expr? {
        if (!_.stack_check.isSafeToRecurse()) {
            _.stack_overflowed = true;
            return null;
        }
        let folded_opt: Expr? = null;
        switch (expr.data) {
            .e_identifier, .e_import_identifier => folded_opt = _.importedConstValue(expr),
            .e_dot e => {
                const dot = unsafe { e.* };
                if (dot.is_import_property_use && dot.optional_chain == null) {
                    folded_opt = _.importedEnumValue(dot.target, dot.name, expr.loc);
                }
            },
            .e_index e => folded_opt = _.lateFoldIndex(unsafe { e.* }, expr.loc),
            .e_template e => {
                const tmpl = unsafe { e.* };
                if (tmpl.tag == null) folded_opt = _.lateFoldTemplate(tmpl, expr.loc);
            },
            .e_call e => folded_opt = _.inlineCall(unsafe { e.* }, expr.loc),
            .e_unary e => folded_opt = _.lateFoldUnary(unsafe { e.* }, expr.loc),
            .e_binary => folded_opt = _.lateFoldBinaryChain(expr),
            .e_if e => {
                const node = unsafe { e.* };
                if (test_expr := _.tryLateFold(node.test)) {
                    if (truth := _.constantTruthiness(test_expr)) {
                        folded_opt = if (truth) _.lateFold(node.yes) else _.lateFold(node.no);
                    } else {
                        const new_if = _.store.allocNode(EIf, EIf{ test: test_expr, yes: node.yes, no: node.no });
                        folded_opt = Expr{ data: .{ .e_if = new_if }, loc: expr.loc };
                    }
                }
            },
            else => {},
        }
        if (folded_opt == null) return null;
        const folded = folded_opt.?;
        // "a = id(() => {})" does not name the function.
        if (folded.isAnonymousNamed()) {
            return _.joinWithComma(Expr{ data: .{ .e_number = 0.0 }, loc: expr.loc }, folded);
        }
        return folded;
    }

    fn constantTruthiness(expr: Expr): bool? { return _.host.constant_truthiness_fn(expr, _.stack_check); }

    fn importedEnumValue(*_, target: Expr, name: []const u8, loc: Loc): Expr? {
        const dec_opt = _.host.get_imported_enum_fn(_.host.ctx, target, name);
        if (dec_opt == null) return null;
        const data: ExprData = switch (dec_opt.?) {
            .number v => .{ .e_number = v },
            .str s => .{ .e_string = s },
        };
        const value = Expr{ data: data, loc: loc };
        if (std.mem.indexOf(u8, name, "*/") != null) return value;
        const node = _.store.allocNode(EInlinedEnum, EInlinedEnum{ value: value, comment: name });
        return Expr{ data: .{ .e_inlined_enum = node }, loc: loc };
    }

    fn extractPlainName(index: Expr): ([]const u8)? {
        const s_opt = index.unwrapInlined().data.asEString();
        if (s_opt == null) return null;
        const s = unsafe { s_opt.?.* };
        if (s.is_utf8 && !s.has_next) return s.bytes;
        return null;
    }

    fn lateFoldIndex(*_, e: EIndex, loc: Loc): Expr? {
        if (_.host.import_ref_fn(_.host.ctx, e.target) != null) {
            if (!e.is_import_property_use || e.optional_chain != null) return null;
            const name_opt = _.extractPlainName(e.index);
            if (name_opt == null) return null;
            return _.importedEnumValue(e.target, name_opt.?, loc);
        }
        // "a[E.b]" => "a.b"
        if (!mayBeImportedName(e.index)) return null;
        const folded_idx = _.tryLateFold(e.index);
        if (folded_idx == null) return null;
        const name_opt = _.extractPlainName(folded_idx.?);
        if (name_opt == null) return null;
        const name = name_opt.?;
        if (!_.host.is_identifier_fn(name)) return null;
        const dot = _.store.allocNode(EDot, EDot{
            target: e.target, name: name, name_loc: e.index.loc,
            optional_chain: e.optional_chain, is_import_property_use: false,
        });
        return Expr{ data: .{ .e_dot = dot }, loc: loc };
    }

    fn unsharedTemplateText(text: TemplateContents): TemplateContents {
        switch (text) {
            .cooked c => return .{ .cooked = c.shallowClone() },
            .raw r => return .{ .raw = r },
        }
    }

    fn lateFoldTemplate(*_, e: ETemplate, loc: Loc): Expr? {
        let values = OwnedBuf<Expr?>.init();
        let any_folded = false;
        for (part of e.parts) {
            const folded = _.tryLateFold(part.value);
            if (folded != null) any_folded = true;
            values.push(folded);
        }
        if (!any_folded) return null;

        let new_parts = OwnedBuf<TemplatePart>.init();
        let i: usize = 0;
        while (i < e.parts.len) : (i += 1) {
            const part = e.parts[i];
            const val = unsafe { values.ptr[i] } ?? part.value;
            new_parts.push(TemplatePart{
                value: _.unshared(val), tail_loc: part.tail_loc, tail: _.unsharedTemplateText(part.tail),
            });
        }
        const tmpl = ETemplate{
            tag: null, parts: _.store.allocSlice(TemplatePart, new_parts.slice()), head: _.unsharedTemplateText(e.head),
        };
        return _.host.fold_template_fn(_.host.ctx, tmpl, loc);
    }

    /// Comparing and joining strings links and flattens ropes in place.
    fn unshared(*_, expr: Expr): Expr {
        switch (expr.unwrapInlined().data) {
            .e_string s => {
                const cloned = _.store.allocNode(EString, unsafe { s.shallowClone() });
                return Expr{ data: .{ .e_string = cloned }, loc: expr.loc };
            },
            else => return expr,
        }
    }

    fn inlineCall(*_, call: ECall, loc: Loc): Expr? {
        const ref_opt = referencedSymbol(call.target);
        if (ref_opt == null) return null;
        const ref_ = ref_opt.?;
        const direct_opt = _.host.get_symbol_fn(_.host.ctx, ref_);
        if (direct_opt == null || direct_opt.?.calls_are_kept) return null;
        const callee_opt = _.host.get_symbol_fn(_.host.ctx, _.host.follow_symbol_fn(_.host.ctx, ref_));
        if (callee_opt == null) return null;
        const callee = callee_opt.?;

        if (callee.is_empty_function) {
            let args = OwnedBuf<Expr>.init();
            let has_deep = false;
            let has_spread = false;
            for (arg of call.args) {
                const folded = _.lateFold(arg);
                if (_.host.is_nested_too_deep_fn(folded)) has_deep = true;
                switch (folded.data) { .e_spread => has_spread = true, else => {} }
                args.push(folded);
            }
            const undef = Expr{ data: .e_undefined, loc: loc };
            // Each call of "f(a, f(b, f(c)))" would go through the ones inside it again.
            if (has_deep && !has_spread) {
                let effects = Expr.EMPTY;
                for (a of args.slice()) effects = _.joinWithComma(effects, a);
                return _.joinWithComma(effects, undef);
            }
            if (effects := _.host.simplify_unused_args_fn(_.host.ctx, args.slice())) {
                return _.joinWithComma(_.lateFold(effects), undef);
            }
            return undef;
        }
        if (callee.is_identity_function) {
            if (call.args.len != 1) return null;
            switch (call.args[0].data) { .e_spread => return null, else => {} }
            return _.lateFold(call.args[0]);
        }
        return null;
    }

    fn lateFoldUnary(*_, e: EUnary, loc: Loc): Expr? {
        const val_opt = _.tryLateFold(e.value);
        if (val_opt == null) return null;
        const value = val_opt.?;
        let folded: Expr? = null;
        switch (e.op) {
            .un_pos => { if (n := value.data.toNumber()) folded = Expr{ data: .{ .e_number = n }, loc: loc }; },
            .un_neg => { if (n := value.data.toNumber()) folded = Expr{ data: .{ .e_number = -n }, loc: loc }; },
            .un_cpl => { if (n := value.data.toNumber()) folded = Expr{ data: .{ .e_number = f64(~kv.toInt32(n)) }, loc: loc }; },
            .un_not => { if (t := _.constantTruthiness(value)) folded = Expr{ data: .{ .e_boolean = !t }, loc: loc }; },
            else => {},
        }
        if (f := folded) return f;
        const node = _.store.allocNode(EUnary, EUnary{ op: e.op, value: value });
        return Expr{ data: .{ .e_unary = node }, loc: loc };
    }

    /// Iterates, because "a + b + c" nests to the left without a limit.
    fn lateFoldBinaryChain(*_, root: Expr): Expr? {
        let chain = OwnedBuf<BinaryChainItem>.init();
        let cur = root;
        while (true) {
            switch (cur.data) {
                .e_binary e => { chain.push(BinaryChainItem{ node: e, loc: cur.loc }); cur = unsafe { e.left }; },
                else => break,
            }
        }
        let left = _.tryLateFold(cur);
        let left_is_unshared = false;
        while (item := chain.pop()) {
            const e = unsafe { item.node.* };
            const right = _.tryLateFold(e.right);
            if (left != null || right != null) {
                const binary = EBinary{ op: e.op, left: left ?? e.left, right: right ?? e.right };
                const folded = _.lateFoldBinary(binary, left_is_unshared, item.loc);
                left_is_unshared = folded != null && e.op == .bin_add;
                if (f := folded) left = f else {
                    const node = _.store.allocNode(EBinary, binary);
                    left = Expr{ data: .{ .e_binary = node }, loc: item.loc };
                }
            }
        }
        return left;
    }

    fn lateFoldBinary(*_, e: EBinary, left_is_unshared: bool, loc: Loc): Expr? {
        switch (e.op) {
            .bin_comma => {
                // In "a, b, c" only "b" is newly unused.
                let head = Expr.EMPTY;
                let unused = e.left;
                switch (e.left.data) {
                    .e_binary left_bin => {
                        if (unsafe { left_bin.op == .bin_comma }) {
                            head = unsafe { left_bin.left };
                            unused = unsafe { left_bin.right };
                        }
                    },
                    else => {},
                }
                const effects = _.lateFold(_.host.simplify_unused_expr_fn(_.host.ctx, unused) ?? Expr.EMPTY);
                return _.joinWithComma(_.joinWithComma(head, effects), e.right);
            },
            .bin_loose_eq, .bin_loose_ne, .bin_strict_eq, .bin_strict_ne => {
                const is_strict = e.op == .bin_strict_eq || e.op == .bin_strict_ne;
                const eq = _.host.eql_fn(_.host.ctx, _.unshared(e.left).data, _.unshared(e.right).data, is_strict);
                const is_equal = switch (eq) { .equal => true, .not_equal => false, .unknown => return null };
                const is_eq_op = e.op == .bin_loose_eq || e.op == .bin_strict_eq;
                return Expr{ data: .{ .e_boolean = is_equal == is_eq_op }, loc: loc };
            },
            .bin_add => {
                if (e.left.unwrapInlined().isString() && e.right.unwrapInlined().isString()) {
                    const left = if (left_is_unshared) e.left else _.unshared(e.left);
                    return _.host.fold_string_add_fn(_.host.ctx, left, _.unshared(e.right));
                }
                if (logical := _.host.fold_logical_fn(e, _.stack_check)) return logical;
                if (shouldFoldBinaryOperatorWhenMinifying(e)) return _.host.fold_binary_fn(_.host.ctx, loc, e);
                return null;
            },
            else => {
                if (logical := _.host.fold_logical_fn(e, _.stack_check)) return logical;
                if (shouldFoldBinaryOperatorWhenMinifying(e)) return _.host.fold_binary_fn(_.host.ctx, loc, e);
                return null;
            },
        }
    }

    // --- HelperContext & EqlParser parity ---
    fn isUnbound(ref_: Ref): bool {
        if (sym := _.host.get_symbol_fn(_.host.ctx, _.host.follow_symbol_fn(_.host.ctx, ref_))) return sym.kind == .unbound;
        return true;
    }
    /// "empty(a)" throws above "let a".
    fn mustKeepRead(ref_: Ref): bool {
        if (_.isUnbound(ref_)) return true;
        if (sym := _.host.get_symbol_fn(_.host.ctx, ref_)) {
            return sym.kind == .class_sym || sym.kind == .constant || sym.kind == .other;
        }
        return false;
    }
    fn canBeRemovedIfUnused(*_, expr: Expr): bool { * = expr; return false; }
    fn shouldMangle(): bool { return true; }
    fn moduleRef(): Ref { return Ref{}; }
}
